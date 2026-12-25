"""Compare the rfd0 reference's functions with the stock RFID board image, instruction by instruction.

Relocations are resolved, not masked: a call must reach its callee's address in either table, a literal load stock's
value (strings by text, read-only data by its bytes, every other symbol at one stock address across all its sites),
also from another function's pool (armlink's default --merge_litpools, User Guide 6.11, 4.10, 11.90). A push/pop may
pad with another unused low register (rule 2); a name a string gives must be in it. Exit 0 EQUAL, 1 not, 2 bad input.
"""
import hashlib
import struct
import sys
from collections import Counter
from typing import NamedTuple

USAGE = "usage: rfd0_compare.py <image> <functions.tsv> <drivers.tsv> [<functions.tsv or pins.tsv>...] <object>..."
BASE = 0x08003000
IMAGE_SHA256 = "23eeaa282f70afebfe1a1f88d990276e324fad0c4fdc29fe082c6a6809dd43ca"
SHT_PROGBITS, SHT_SYMTAB, SHT_NOBITS, SHT_REL = 1, 2, 8, 9
SHF_WRITE, SHF_STRINGS = 0x1, 0x20
STT_OBJECT, STT_FUNC, STT_SECTION = 1, 2, 3
R_ARM_ABS32, R_ARM_THM_CALL = 2, 10
MAX_DATA_DEPTH = 4
# The function sections between start-up and C library: armlink placed them by name (User Guide 6.11, 3.3).
NAME_ORDER = range(0x08003894, 0x0800741C)


class InputError(Exception):
    pass


class Mismatch(Exception):
    """The function differs from stock; the message says where."""


class Section(NamedTuple):
    name: str
    type: int
    flags: int
    body: bytes


class Symbol(NamedTuple):
    name: str
    value: int
    size: int
    kind: int
    local: bool
    weak: bool
    shndx: int


def unpack(fmt, data, off):
    if off < 0 or off + struct.calcsize(fmt) > len(data):
        raise InputError(f"read of {fmt} at {off:#x} past the end ({len(data):#x})")
    return struct.unpack_from(fmt, data, off)


def cstring(data, off):
    """The NUL-terminated bytes at off, or None when off is outside data or no NUL follows."""
    end = data.find(b"\0", off) if 0 <= off < len(data) else -1
    return data[off:end] if end >= 0 else None


def is_bl(insn):
    hw1, hw2 = struct.unpack("<HH", insn)
    return hw1 & 0xF800 == 0xF000 and hw2 & 0xD000 == 0xD000


def padding_swap(mine, theirs):
    """Rule 2: (ours, stock) when two PUSH {..., lr} or POP {..., pc} differ in one r4-r7 register each, else None.
    Stock's compiler pads 4-argument functions with r4, clang 23 with r7; with identical bodies neither is used."""
    if len(mine) != 2:
        return None
    a, = struct.unpack("<H", mine)
    b, = struct.unpack("<H", theirs)
    ours, stock = a & ~b & 0xF0, b & ~a & 0xF0
    if a & 0xFF00 != b & 0xFF00 or a & 0xFF00 not in (0xB500, 0xBD00) or (a ^ b) & 0x0F:
        return None
    if bin(ours).count("1") != 1 or bin(stock).count("1") != 1:
        return None
    return ours.bit_length() - 1, stock.bit_length() - 1


def bl_target(insn, pc):
    hw1, hw2 = struct.unpack("<HH", insn)
    s = hw1 >> 10 & 1
    i1, i2 = 1 ^ (hw2 >> 13 & 1) ^ s, 1 ^ (hw2 >> 11 & 1) ^ s
    imm = s << 24 | i1 << 23 | i2 << 22 | (hw1 & 0x3FF) << 12 | (hw2 & 0x7FF) << 1
    return pc + 4 + imm - (s << 25)


class Object:
    """A little-endian ELF32 ARM relocatable: its sections, symbols, relocations and code/data mapping symbols."""

    def __init__(self, path):
        self.path = path
        self.stem = path.rsplit("/", 1)[-1].removesuffix(".o")
        data = open(path, "rb").read()
        if data[:6] != b"\x7fELF\x01\x01" or unpack("<HH", data, 0x10) != (1, 40):
            raise InputError(f"{path}: not a little-endian ELF32 ARM relocatable file")
        shoff, = unpack("<I", data, 0x20)
        shentsize, shnum, shstrndx = unpack("<HHH", data, 0x2E)
        if shentsize != 40 or shstrndx >= shnum:
            raise InputError(f"{path}: section header table entry size {shentsize}, string index {shstrndx}/{shnum}")
        headers = [unpack("<10I", data, shoff + k * shentsize) for k in range(shnum)]
        for sh in headers:
            if sh[1] != 8 and sh[4] + sh[5] > len(data):
                raise InputError(f"{path}: a section runs past the end of the file")
        bodies = [b"" if sh[1] == 8 else data[sh[4]:sh[4] + sh[5]] for sh in headers]
        self.sections = [Section(self._name(bodies[shstrndx], sh[0]), sh[1], sh[2], body)
                         for sh, body in zip(headers, bodies)]
        symtabs = [k for k, sh in enumerate(headers) if sh[1] == SHT_SYMTAB]
        if len(symtabs) != 1 or headers[symtabs[0]][6] >= shnum:
            raise InputError(f"{path}: {len(symtabs)} symbol tables")
        strtab = bodies[headers[symtabs[0]][6]]
        symtab = bodies[symtabs[0]]
        self.symbols = []
        for off in range(0, len(symtab) - len(symtab) % 16, 16):
            name, value, size, info, _, shndx = unpack("<IIIBBH", symtab, off)
            self.symbols.append(Symbol(self._name(strtab, name), value, size, info & 0xF, info >> 4 == 0,
                                       info >> 4 == 2, shndx))
        self.relocs = {}
        for sh, body in zip(headers, bodies):
            if sh[1] != SHT_REL:
                continue
            target = self.relocs.setdefault(sh[7], {})
            for off in range(0, len(body) - len(body) % 8, 8):
                where, info = unpack("<II", body, off)
                if info >> 8 >= len(self.symbols):
                    raise InputError(f"{path}: relocation symbol {info >> 8} outside the symbol table")
                target[where] = (info & 0xFF, self.symbols[info >> 8])
        self.mapping = {}
        for sym in self.symbols:
            kind = sym.name[:2]
            if kind in ("$t", "$d") and sym.name[2:3] in ("", ".") and sym.shndx < shnum:
                self.mapping.setdefault(sym.shndx, []).append((sym.value, kind))

    def _name(self, table, off):
        name = cstring(table, off)
        if name is None:
            raise InputError(f"{self.path}: name offset {off:#x} outside its string table")
        return name.decode("ascii", "replace")

    def regions(self, k):
        """Section k's code ranges, its data islands (data with code after it: pools inside a long function) and the
        offset where its tail pool starts, by the mapping symbols; code comes first."""
        marks = sorted(self.mapping.get(k, []))
        if not marks or marks[0] != (0, "$t"):
            raise InputError(f"{self.path}: {self.sections[k].name} does not start with code")
        size = len(self.sections[k].body)
        spans = []
        for (off, kind), end in zip(marks, [m[0] for m in marks[1:]] + [size]):
            if spans and spans[-1][2] == kind:
                spans[-1] = (spans[-1][0], end, kind)
            elif off < end:
                spans.append((off, end, kind))
        tail = spans[-1][0] if spans[-1][2] == "$d" else size
        code = [(start, end) for start, end, kind in spans if kind == "$t"]
        islands = [(start, end) for start, end, kind in spans if kind == "$d" and end <= tail]
        return code, islands, tail


class Comparer:
    def __init__(self, image, table, pins, defined):
        self.image = image
        self.defined = defined
        self.addr = {row[0]: row[1] for row in table}
        if self.addr.keys() & pins.keys():
            raise InputError(f"in both tables: {' '.join(sorted(self.addr.keys() & pins.keys()))}")
        self.addr.update(pins)
        self.learned = {}

    def stock_word(self, address):
        off = address - BASE
        if not 0 <= off <= len(self.image) - 4:
            raise Mismatch(f"stock literal at {address:#x} is outside the image")
        return struct.unpack_from("<I", self.image, off)[0]

    def key(self, obj, sym):
        """The table name of sym: a static one is `<object>:<name>` when the tables pin that object's copy."""
        section = sym.kind == STT_SECTION and 0 < sym.shndx < len(obj.sections)
        name = obj.sections[sym.shndx].name.removeprefix(".text.") if section else sym.name
        return f"{obj.stem}:{name}" if sym.local and f"{obj.stem}:{name}" in self.addr else name

    def learn(self, obj, sym, value, fn):
        key = f"{obj.stem}:{sym.name}" if sym.local else sym.name
        self.learned.setdefault(key, []).append((value, fn))

    def resolve(self, obj, sym, addend, value, fn, depth=0):
        """Check that stock's word value is what our relocation to sym + addend links to."""
        if sym.shndx == 0 and sym.name in self.defined:
            obj, sym = self.defined[sym.name]
        name = self.key(obj, sym)
        if name in self.addr:
            expected = (self.addr[name] + addend) | (sym.kind == STT_FUNC)
            if value != expected:
                raise Mismatch(f"pointer to {name} is {value:#x} in stock, not {expected:#x}")
            return
        sec = self.sections_of(obj, sym)
        if sec is None or sec.flags & SHF_WRITE or sec.name.startswith(".text"):
            self.learn(obj, sym, value - addend, fn)
            return
        start = sym.value + addend
        if sec.flags & SHF_STRINGS:
            ours = cstring(sec.body, start)
            if ours is None:
                raise InputError(f"{obj.path}: no string at {sec.name}+{start:#x}")
            if cstring(self.image, value - BASE) != ours:
                raise Mismatch(f"string {ours[:24]!r} is not at {value:#x} in stock")
            return
        end = sym.value + sym.size if sym.kind == STT_OBJECT and sym.size else len(sec.body)
        self.match_data(obj, sym.shndx, start, end, value, fn, depth + 1)

    @staticmethod
    def sections_of(obj, sym):
        ok = 0 < sym.shndx < len(obj.sections) and obj.sections[sym.shndx].type == SHT_PROGBITS
        return obj.sections[sym.shndx] if ok else None

    def match_data(self, obj, k, start, end, stock_addr, fn, depth):
        sec = obj.sections[k]
        if depth > MAX_DATA_DEPTH or not 0 <= start <= end <= len(sec.body):
            raise InputError(f"{obj.path}: data {sec.name}+{start:#x}..{end:#x} too deep or outside its section")
        off = stock_addr - BASE
        if not 0 <= off <= len(self.image) - (end - start):
            raise Mismatch(f"{sec.name} would sit at {stock_addr:#x}, outside the image")
        relocs = obj.relocs.get(k, {})
        pos = start
        while pos < end:
            if pos in relocs:
                rtype, sym = relocs[pos]
                if rtype != R_ARM_ABS32 or pos + 4 > end:
                    raise InputError(f"{obj.path}: relocation type {rtype} at {sec.name}+{pos:#x}")
                stock = struct.unpack_from("<I", self.image, off + pos - start)[0]
                self.resolve(obj, sym, unpack("<I", sec.body, pos)[0], stock, fn, depth)
                pos += 4
            elif sec.body[pos] != self.image[off + pos - start]:
                raise Mismatch(f"{sec.name}+{pos:#x} differs from stock at {stock_addr + pos - start:#x}")
            else:
                pos += 1

    def island(self, obj, k, fn, addr, size, span, loaded_at):
        """Data inside a function, at stock's same offsets: a word our code loads was checked at its load, any other
        word with a relocation must resolve to stock's word, any other byte must be stock's byte."""
        start, end = span
        if end > size:
            raise Mismatch(f"{start:#x}: stock's function ends at {size:#x}, inside our data")
        body, relocs = obj.sections[k].body, obj.relocs.get(k, {})
        pos = start
        while pos < end:
            if pos in loaded_at:
                pos += 4
            elif pos in relocs:
                rtype, sym = relocs[pos]
                if rtype != R_ARM_ABS32 or pos + 4 > end:
                    raise InputError(f"{fn}: relocation type {rtype} at {pos:#x} in its data")
                self.resolve(obj, sym, unpack("<I", body, pos)[0], self.stock_word(addr + pos), fn)
                pos += 4
            elif body[pos] != self.image[addr - BASE + pos]:
                raise Mismatch(f"{pos:#x}: data byte {body[pos]:#04x}, stock {self.image[addr - BASE + pos]:#04x}")
            else:
                pos += 1

    def function(self, obj, k, fn, addr, size):
        """Compare one function; returns (calls, literals, literals stock keeps in another pool, rule 2 note)."""
        body = obj.sections[k].body
        code, islands, code_end = obj.regions(k)
        relocs = obj.relocs.get(k, {})
        unvisited = {off for off in relocs if any(start <= off < end for start, end in code)}
        calls = literals = moved = 0
        loaded, loaded_at = set(), set()
        padding = None
        for start, end in code:
            off = start
            while off < end:
                hw, = unpack("<H", body, off)
                width = 4 if hw >> 11 in (0x1D, 0x1E, 0x1F) else 2
                if off + width > end:
                    raise InputError(f"{fn}: instruction at {off:#x} runs into data")
                if off + width > size:
                    raise Mismatch(f"{off:#x}: stock's function ends at {size:#x}")
                mine = body[off:off + width]
                theirs = self.image[addr - BASE + off:addr - BASE + off + width]
                if off in relocs:
                    unvisited.discard(off)
                    rtype, sym = relocs[off]
                    if rtype != R_ARM_THM_CALL or width != 4 or not is_bl(mine):
                        raise InputError(f"{fn}+{off:#x}: relocation type {rtype} on code that is not a call")
                    if not is_bl(theirs):
                        raise Mismatch(f"{off:#x}: stock has no call to {sym.name}")
                    target = bl_target(theirs, addr + off)
                    name = self.key(obj, sym)
                    if name in self.addr and target != self.addr[name]:
                        raise Mismatch(f"{off:#x}: the call to {name} reaches {target:#x}, not its table address")
                    if name not in self.addr:
                        self.learn(obj, sym, target, fn)
                    calls += 1
                elif hw & 0xF800 == 0x4800:
                    stock_hw, = struct.unpack("<H", theirs)
                    if stock_hw & 0xFF00 != hw & 0xFF00:
                        raise Mismatch(f"{off:#x}: not the same literal load")
                    ours_at = ((off + 4) & ~3) + (hw & 0xFF) * 4
                    stock_at = ((addr + off + 4) & ~3) + (stock_hw & 0xFF) * 4
                    value = self.stock_word(stock_at)
                    if ours_at in relocs:
                        rtype, sym = relocs[ours_at]
                        if rtype != R_ARM_ABS32:
                            raise InputError(f"{fn}: relocation type {rtype} on the literal at {ours_at:#x}")
                        self.resolve(obj, sym, unpack("<I", body, ours_at)[0], value, fn)
                    elif unpack("<I", body, ours_at)[0] != value:
                        raise Mismatch(f"{off:#x}: stock loads {value:#x}")
                    literals += 1
                    moved += stock_at - addr != ours_at
                    loaded.add(value)
                    loaded_at.add(ours_at)
                elif mine != theirs:
                    swap = padding_swap(mine, theirs)
                    if swap is None or padding not in (None, swap):
                        raise Mismatch(f"{off:#x}: instruction bytes")
                    padding = swap
                off += width
        if unvisited:
            raise InputError(f"{fn}: relocation inside an instruction at {min(unvisited):#x}")
        for span in islands:
            self.island(obj, k, fn, addr, size, span, loaded_at)
        pool = range((code_end + 3) & ~3, size - 3, 4)
        if len(pool) > (len(body) - code_end) // 4:
            raise Mismatch(f"stock's {size:#x} bytes hold more pool words than ours")
        for off in pool:
            word = self.stock_word(addr + off)
            if word not in loaded:
                raise Mismatch(f"{off:#x}: stock pool word {word:#x} is no constant this function loads")
        rule = f"rule 2: pads with r{padding[0]}, stock r{padding[1]}" if padding else "-"
        return calls, literals, moved, rule


def read_rows(path, header, numbers):
    """The rows of a tab-separated table with this header: a unique name, `numbers` hex columns, then text columns."""
    lines = open(path).read().splitlines()
    if not lines or lines[0].split("\t") != header:
        raise InputError(f"{path}: the header is not {' '.join(header)}")
    rows, names = [], set()
    for n, line in enumerate(lines[1:], 2):
        cols = line.split("\t")
        if len(cols) != len(header) or cols[0] in names:
            raise InputError(f"{path}:{n}: expected a new {header[0]} and {len(header) - 1} more columns")
        names.add(cols[0])
        try:
            rows.append((cols[0], [int(c, 16) for c in cols[1:1 + numbers]], cols[1 + numbers:]))
        except ValueError as e:
            raise InputError(f"{path}:{n}: {e}") from None
    return rows


def pin_table(path):
    """A pin table's header starts `name`, `address` (drivers.tsv, ram.tsv); a function table's starts `function`."""
    header = open(path).readline().rstrip("\n").split("\t")
    if header[:2] == ["name", "address"]:
        return True
    if header[:1] == ["function"]:
        return False
    raise InputError(f"{path}: neither a function nor a pin table")


def name_problem(image, fn, source):
    """Why fn's name source does not hold, or None. A string source must hold the name part it claims to give."""
    kind, _, rest = source.partition(":")
    if source in ("ours", "order") or (kind in ("match", "interface") and rest):
        return None
    where, _, given = rest.partition(":")
    if kind != "string" or not given:
        raise InputError(f"{fn}: name source {source!r} is not ours, match:, interface: or string:<address>:<name>")
    try:
        address = int(where, 16)
    except ValueError:
        raise InputError(f"{fn}: name source {source!r} has no hex address") from None
    text = cstring(image, address - BASE)
    if text is None or given.encode() not in text or not fn.startswith(given):
        return f"the string at {address:#x} does not name {fn}"
    return None


def functions_of(objects):
    """Our functions by table name: a section `.text.<fn>`; static copies in several objects as `<object>:<fn>`."""
    found = {}
    for obj in objects:
        for k, sec in enumerate(obj.sections):
            if sec.type == SHT_PROGBITS and sec.name.startswith(".text."):
                found.setdefault(sec.name[len(".text."):], []).append((obj, k))
    ours = {}
    for fn, places in found.items():
        for obj, k in places:
            static = any(s.name == fn and s.shndx == k and s.local for s in obj.symbols)
            if len(places) > 1 and not static:
                raise InputError(f"{fn} defined twice")
            ours[f"{obj.stem}:{fn}" if len(places) > 1 else fn] = (obj, k)
    return ours


def order_breaks(table):
    """Adjacent pairs of names, other than ours, that break armlink's default placement inside NAME_ORDER: input
    sections by name in ASCII order (User Guide 6.11, 3.3, "Default section placement"). One of each pair is wrong."""
    named = sorted((addr, fn) for fn, addr, _, source, _ in table if source != "ours" and addr in NAME_ORDER)
    breaks = {}
    for (_, a), (_, b) in zip(named, named[1:]):
        if a.rpartition(":")[2] > b.rpartition(":")[2]:
            breaks.setdefault(a, f"{a} sorts after {b}: armlink places by name")
            breaks.setdefault(b, f"{a} sorts after {b}: armlink places by name")
    return breaks


def constants_of(objects):
    """Our read-only data sections by table name, `.rodata.<name>` (a const object, or a constant the compiler made
    for a local array's initial value); one in several objects as `<object>:<name>`."""
    found = {}
    for obj in objects:
        for k, sec in enumerate(obj.sections):
            if sec.type == SHT_PROGBITS and sec.name.startswith(".rodata.") and not sec.flags & SHF_WRITE:
                found.setdefault(sec.name[len(".rodata."):], []).append((obj, k))
    return {name if len(places) == 1 else f"{obj.stem}:{name}": (obj, k)
            for name, places in found.items() for obj, k in places}


def data_of(objects, ours):
    """The rows compare() reads as data, by table name: a global read-only object of ours, else a constants_of
    section, as (object, section index, start, length); a name among `ours` (our functions) stays code."""
    found = {name: (obj, k, 0, len(obj.sections[k].body)) for name, (obj, k) in constants_of(objects).items()}
    found.update({sym.name: (obj, sym.shndx, sym.value, sym.size) for obj in objects for sym in obj.symbols
                  if not sym.local and sym.kind == STT_OBJECT and 0 < sym.shndx < len(obj.sections)
                  and not obj.sections[sym.shndx].flags & SHF_WRITE})
    return {name: place for name, place in found.items() if name not in ours}


def compare(image, table, pins, paths):
    objects = [Object(path) for path in paths]
    ours, defined = functions_of(objects), {}
    data = data_of(objects, ours)
    for obj in objects:
        for sym in obj.symbols:
            if sym.local or sym.kind not in (STT_OBJECT, STT_FUNC) or not 0 < sym.shndx < len(obj.sections):
                continue
            if sym.name not in defined or defined[sym.name][1].weak:
                defined[sym.name] = (obj, sym)
    comparer = Comparer(image, table, pins, defined)
    rows = {}
    for fn, addr, size, source, known in table:
        if not 0 <= addr - BASE <= len(image) - size:
            raise InputError(f"{fn}: {addr:#x} + {size:#x} is outside the image")
        if fn in data:
            obj, k, start, length = data[fn]
            row = [fn, addr, hex(length), size, "EQUAL", "-", "-", "-", source, "-", known]
            try:
                if length != size:
                    raise Mismatch(f"{length:#x} bytes, stock {size:#x}")
                comparer.match_data(obj, k, start, start + size, addr, fn, 0)
            except Mismatch as e:
                row[4], row[9] = "DIFF", str(e)
            rows[fn] = row
            continue
        if fn not in ours:
            rows[fn] = [fn, addr, "-", size, "MISSING", "-", "-", "-", source, "-", known]
            continue
        obj, k = ours[fn]
        row = [fn, addr, hex(len(obj.sections[k].body)), size, "EQUAL", "-", "-", "-", source, "-", known]
        try:
            row[5], row[6], row[7], row[9] = comparer.function(obj, k, fn, addr, size)
            problem = name_problem(image, fn, source)
            if problem:
                raise Mismatch(problem)
        except Mismatch as e:
            row[4], row[9] = "DIFF", str(e)
        rows[fn] = row
    for fn, note in order_breaks(table).items():
        rows[fn][4], rows[fn][9] = "DIFF", note if rows[fn][9] == "-" else f"{rows[fn][9]}; {note}"
    single = []
    for key, sites in sorted(comparer.learned.items()):
        values = sorted({value for value, _ in sites})
        if len(values) > 1:
            for _, fn in sites:
                rows[fn][4], rows[fn][9] = "DIFF", f"{key} is at " + " and ".join(f"{v:#x}" for v in values)
        elif len(sites) == 1:
            single.append(f"{key}={values[0]:#x}")
    return list(rows.values()), single


def main(argv):
    extra = next((k for k, a in enumerate(argv[4:]) if not a.endswith(".tsv")), len(argv[4:]))
    tables, paths = argv[2:3] + argv[4:4 + extra], argv[4 + extra:]
    if len(argv) < 5 or not paths or any(a.endswith(".tsv") for a in paths):
        print(USAGE, file=sys.stderr)
        return 2
    try:
        image = open(argv[1], "rb").read()
        if hashlib.sha256(image).hexdigest() != IMAGE_SHA256:
            raise InputError(f"{argv[1]} is not rfd0_010_G21-rfd0_000_010.bin of 1.1.7.0")
        header = ["function", "address", "stock_size", "name_source", "known"]
        pin_tables = [argv[3]] + [path for path in tables[1:] if pin_table(path)]
        table = [(fn, nums[0], nums[1], texts[0], texts[1]) for path in tables if path not in pin_tables
                 for fn, nums, texts in read_rows(path, header, 2)]
        twice = sorted(fn for fn, n in Counter(row[0] for row in table).items() if n > 1)
        if twice:
            raise InputError(f"in two function tables: {' '.join(twice)}")
        pins = {}
        for path in pin_tables:
            for name, nums, _ in read_rows(path, open(path).readline().rstrip("\n").split("\t"), 1):
                if name in pins:
                    raise InputError(f"{name} pinned twice")
                pins[name] = nums[0]
        rows, single = compare(image, table, pins, paths)
    except (InputError, OSError) as e:
        print(f"rfd0_compare: {e}", file=sys.stderr)
        return 2
    print("function\taddress\tours\tstock\tresult\tcalls\tliterals\tmoved\tname\tnote\tknown")
    for fn, addr, size_ours, size, result, calls, literals, moved, source, note, known in rows:
        print(f"{fn}\t{addr:#010x}\t{size_ours}\t{size:#x}\t{result}\t{calls}\t{literals}\t{moved}\t{source}\t{note}"
              f"\t{known}")
    equal = sum(row[4] == "EQUAL" for row in rows)
    print(f"{equal}/{len(rows)} EQUAL")
    print("linked at one site only: " + (" ".join(single) if single else "-"))
    return 0 if equal == len(rows) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
