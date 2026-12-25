"""Per-function parity of build.sh's motor app with stock mot_023 or mot_022 (firmware/README.md).
usage: python3 -I -B firmware/motor/parity.py <stock image> <build out dir>. BYTES: equal encodings. ADDR: equal shapes,
other numbers explained. DIFF: first difference. PTR: an app code address called or stored differs. MERGE: a PTR lacking
only merged.tsv's sites. ORDER: an order.tsv unit's DIFF, sites reordered; ARITY: arity.tsv's call arguments (unused:
STALE, object changed: UNPROVEN). POOL: BYTES or ADDR, another flash value. FILL: zero after unit code, ending moved
slots, else BAD. Exit 0: DIFF, MERGE, ORDER named, no PTR, POOL, BAD, STALE, UNPROVEN, GROWN short; 1 not; 2 refused."""
import bisect
import collections
import hashlib
import os
import pathlib
import re
import stat
import struct
import subprocess
import sys
import tempfile
from collections.abc import Callable
from typing import NamedTuple

MATTR = "--mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc"
STOCK_SLACK = 0x400
MAX_FILE = 16 << 20
MAP_SKEW_S = 120
JUMP = 1 << 32
BASE = 0x3000
STORES = ("sw", "c.sw", "c.swsp", "sh", "c.sh", "sb", "c.sb", "fsw", "c.fsw", "c.fswsp", "fsd", "c.fsd", "c.fsdsp")
CALLS = ("jal", "c.jal", "jalr", "c.jalr", "jr", "c.jr")
ARGS = tuple(f"a{i}" for i in range(8))
CLOBBERED = ARGS + tuple(f"t{i}" for i in range(7)) + ("ra",)
LOADS = {"lw": 4, "flw": 4, "lh": 2, "lhu": 2, "lb": 1, "lbu": 1}
RAM = 0x20000000
NAMED = pathlib.Path(__file__).with_name("named.txt")
MERGED = pathlib.Path(__file__).with_name("merged.tsv")
MERGED_HEADER = "unit\tvariant\tsite\ttarget\treason"
MERGED_ROW = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\t(23|22)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\tmerged tail$")
ORDERED = pathlib.Path(__file__).with_name("order.tsv")
ORDERED_HEADER = "unit\tvariant\trecord\trecord_sum\tobject_sum"
ORDERED_ROW = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\t(23|22)\t\S+\t[0-9a-f]{64}\t([0-9a-f]{64})$")
LINKS = ("jal", "c.jal", "jalr", "c.jalr")
ARITY = pathlib.Path(__file__).with_name("arity.tsv")
ARITY_HEADER = "unit\tvariant\tours\tstock\tprototype\tname\tregisters\tobject_sum"
ARITY_ROW = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\t(23|22)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)"
                       r"\t(src/[\w-]+\.[ch]|(?:sdk|include)(?:/[\w+-][\w.+-]*)+\.h):([1-9]\d*)"
                       r"\t([A-Za-z_]\w*)\t([0-8])\t([0-9a-f]{64})$")
REGISTER_CALLS = ("jalr", "c.jalr")
DIRECT_CALLS = ("jal", "c.jal")
PARAMETER = re.compile(r"^(?:const )?(?:\w+ ?\*+ ?\w*|(?:u?int(?:8|16|32)_t|size_t)(?: \w+)?)$")

LINE = re.compile(r"^\s+([0-9a-f]+):\s+((?:[0-9a-f]{4} ?){1,2})\s+\t(\S+)\t?(.*)$")
LABEL = re.compile(r"^([0-9a-f]+) <([^>+]+)>:$")
MEM = re.compile(r"^(-?(?:0x[0-9a-f]+|\d+))\((\w+)\)$")
REG = re.compile(r"\b(?:zero|ra|sp|gp|tp|f?[ast]\d+)\b")
MAP_TEXT = re.compile(r"^ (\.text\S*)\s*(0x[0-9a-f]+)?\s*(0x[0-9a-f]+)?\s*(\S+)?$")
MAP_DATA = re.compile(r"^ (\.s?data\S*)\s*(0x[0-9a-f]+)?\s*(0x[0-9a-f]+)?\s*(\S+)?$")
NAME = re.compile(r"^[A-Za-z_]\w*$")
UNIT_OBJ = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\.o$")
ROW = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\t(0x[0-9a-f]+)\t0x[0-9a-f]+\t\S+$")
PLACE_HEADER = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant"
PLACE_ROW = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\t\S+\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)"
                       r"\t(standin|C|group|grown|relocated)\t(?:-|[0-9a-f]{64})\t(?:23|22)$")
DATA_PLACE_ROW = re.compile(r"^[A-Za-z_]\w*\t[A-Za-z_]\w*(?:\t0x[0-9a-f]+){4}\tdata\t-\t(?:23|22)$")
VERSION = re.compile(r"LLVM version (\S+)")
MAP_INPUT = re.compile(r"^ (\.(?:text|s?rodata|s?data|s?bss)\S*)\s*(0x[0-9a-f]+)?\s*(0x[0-9a-f]+)?\s*(\S+)?$")
SECTION = re.compile(r"^\s*\[\s*(\d+)\]\s+(\S+)\s+\S+\s+[0-9a-f]{8}\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)"
                     r"\s+([A-Za-z]*)\s+\d+\s+\d+\s+\d+$")
SYMBOL = re.compile(r"^\s*\d+:\s+([0-9a-f]{8})\s+\d+\s+(\w+)\s+\w+\s+\w+\s+(\d+)\s+(\S+)$")
LEFT_OUT = re.compile(r"^\s*\[\s*0\]\s+NULL\s|^\s*\d+:\s+[0-9a-f]{8}\s+0\s+(?:NOTYPE|FILE)\s+\w+\s+\w+\s+(?:UND|ABS)\b"
                      r"|^[0-9a-f]{8}\s+[0-9a-f]{8}\s+R_RISCV_\w+\s+[0-9a-f]+$")
ROWS_TOLD = re.compile(r"^There are (\d+) section headers|^(?:Symbol table|Relocation section) .* contains (\d+) entries:$",
                       re.M)
RELOC = re.compile(r"^[0-9a-f]{8}\s+[0-9a-f]{8}\s+\S+\s+([0-9a-f]{8})\s+(\S+)\s+([+-])\s+([0-9a-f]+)$")
DATA_TABLES = {"23": "data.tsv", "22": "data_022.tsv"}
DATA_HEADER = "object\taddress\tsize\tstate\treaders"
DATA_ROW = re.compile(r"^([A-Za-z_]\w*)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t\w+\t\S+$")
DATA_KINDS = ("rodata", "srodata", "data", "sdata", "bss", "sbss")
OBJECT_FILE = re.compile(r"^[\w.-]+\.o$")
UPPERS = ("lui", "c.lui", "auipc")


class Refused(Exception):
    """An input this tool does not judge, and why."""


class Insn(NamedTuple):
    addr: int
    enc: str
    mn: str
    ops: str


class Layout(NamedTuple):
    """One stock image: the ranges compared, where its library code starts (addresses from there on may move), its
    function table (unit, stock address, size, object), its variant in merged.tsv, the sum check_listing() wants."""
    ranges: tuple
    libs: int
    table: str
    variant: str
    listing: str


class Section(NamedTuple):
    """An object file's section: SHF_MERGE and SHF_STRINGS and the entry size as llvm-readelf reads its header, its
    bytes, and the offsets in it that a symbol (not the section's own) or a relocation against the section names."""
    merge: bool
    strings: bool
    entsize: int
    data: bytes
    refs: frozenset = frozenset()


class Names(NamedTuple):
    """What one unit's values resolve to: stock's library start, our map's input sections (address, size, section,
    object), stock's data rows (address, size, name), the byte readers (ours, stock) or None, the unit's object, a
    function giving an object's sections by name (None: not readable), relocated units (address, size, stock's)."""
    libs: int
    secs: tuple
    rows: tuple
    words: tuple | None
    unit: str
    objects: Callable[[str], dict | None]
    moved: tuple = ()


class Arity(NamedTuple):
    """An arity.tsv row: the unit, its register call's address in ours and in stock's, the prototype's file under
    firmware/motor, line and declared name, the a-registers that prototype passes, the sum of the object it was read on."""
    unit: str
    ours: int
    stock: int
    path: str
    line: int
    name: str
    registers: int
    object_sum: str


LAYOUTS = {
    "92ff31301827406519ccad899125aa7895eeaefef240713b5543011bb7675826":
        Layout(((0x3442, 0x3692), (0x37F2, 0x10D8E), (0x125E2, 0x12616)), 0x1263E, "functions.tsv", "23",
               "944f07cb0be9fbf33769c460f0d8d90331ab9c0fb9841c87c53e69e80009531e"),
    "67b364a627c1609727a8add8237ed8e602326997af1866b34f88c7412198b3f7":
        Layout(((0x3442, 0x3692), (0x37F2, 0x10DBA), (0x1260E, 0x12642)), 0x1266A, "functions_022.tsv", "22",
               "6e717fc40e25731efab36828e7bb200bbf7adccc6bf16b11454cb3c871c12434"),
}


def number(text, base):
    try:
        return int(text, base)
    except ValueError:
        raise Refused(f"{text!r} is not a number") from None


def read(path):
    """A regular file's bytes (at most MAX_FILE) and its mtime; a FIFO or other special file is refused unread."""
    try:
        with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK), "rb") as f:
            st = os.fstat(f.fileno())
            if not stat.S_ISREG(st.st_mode):
                raise Refused(f"{path} is not a regular file")
            data = f.read(MAX_FILE + 1)
    except OSError as e:
        raise Refused(f"{path}: {e.strerror}") from None
    if len(data) > MAX_FILE:
        raise Refused(f"{path} is over {MAX_FILE} bytes")
    return data, st.st_mtime


def segments(elf):
    """The loadable segments (address, bytes) of a 32-bit little-endian ELF, refusing tables that leave the file."""
    if elf[:6] != b"\x7fELF\x01\x01":
        raise Refused("mot.elf is no 32-bit little-endian ELF")
    out = []
    try:
        phoff, = struct.unpack_from("<I", elf, 0x1C)
        size, count = struct.unpack_from("<HH", elf, 0x2A)
        if size < 0x20:
            raise Refused(f"mot.elf's program header size {size} is below 32")
        for k in range(count):
            kind, off, addr, _, filesz = struct.unpack_from("<5I", elf, phoff + k * size)
            if kind == 1 and filesz:
                if off + filesz > len(elf):
                    raise Refused(f"mot.elf's segment at 0x{addr:x} runs past the file")
                out.append((addr, elf[off:off + filesz]))
    except struct.error:
        raise Refused("mot.elf's program headers run past the file") from None
    return out


def reader(chunks):
    """A function (address, n) -> the n bytes there in chunks of (address, bytes), None outside them."""
    def at(addr, n):
        for base, data in chunks:
            if base <= addr and addr + n <= base + len(data):
                return data[addr - base:addr - base + n]
        return None
    return at


def layout(data):
    lay = LAYOUTS.get(hashlib.sha256(data).hexdigest())
    if lay is None:
        raise Refused("the stock image is neither mot_023's (92ff3130) nor mot_022's (67b364a6)")
    return lay


def check_link(elf_time, map_time):
    if abs(map_time - elf_time) > MAP_SKEW_S:
        raise Refused(f"mot.map is not of the link that wrote mot.elf ({abs(map_time - elf_time):.0f} s apart)")


def check_listing(text, listing):
    """Any LLVM will do that lists the stock image, whose bytes are known, as 23.1.5 and 23.1.7 do; else refused."""
    if hashlib.sha256(text.partition("Disassembly of section")[2].encode()).hexdigest() != listing:
        raise Refused(f"llvm-objdump {version()} lists the stock image in other words than 23.1.5 and 23.1.7 do")


def version():
    m = VERSION.search(call("llvm-objdump", "--version"))
    return m.group(1) if m else "of no version"


def call(*args):
    try:
        done = subprocess.run(args, capture_output=True, check=False)
    except OSError as e:
        raise Refused(f"{args[0]}: {e.strerror}") from None
    if done.returncode != 0:
        raise Refused(f"{args[0]} exit {done.returncode}: {done.stderr.decode(errors='replace').strip()[:300]!r}")
    return done.stdout.decode(errors="replace")


def starts(text):
    """Each unit's stock address from the image's function table, refusing a row of another shape."""
    found = {}
    for n, line in enumerate(text.splitlines()[1:], 2):
        m = ROW.match(line)
        if not m:
            raise Refused(f"function table line {n}: {line[:80]!r} is not unit, address, size, object")
        found[m.group(1)] = int(m.group(2), 16)
    return found


def unit(name, table):
    """The table's unit of a function's object (fn_<address>.o), None for an object that is no unit."""
    m = UNIT_OBJ.match(name.split(":", 1)[0])
    if not m:
        return None
    if m.group(1) not in table:
        raise Refused(f"{name}: its object is no unit of the image's function table")
    return m.group(1)


def anchor(saddrs, address):
    """The index of stock's instruction at address, refusing an address that starts none."""
    k = bisect.bisect_left(saddrs, address)
    if k == len(saddrs) or saddrs[k] != address:
        raise Refused(f"stock has no instruction at 0x{address:x} (the function table's start)")
    return k


def names(text):
    named = set()
    for n, line in enumerate(text.splitlines(), 1):
        if not NAME.match(line):
            raise Refused(f"named.txt line {n}: {line!r} is not a function name")
        named.add(line)
    return named


def merged(text, variant):
    """merged.tsv's rows of a variant, {stock call address: (unit, stock target)}, each a call site GCC merged into a
    shared tail; refused: another header or row shape, a site a variant names twice."""
    lines = text.splitlines()
    if not lines or lines[0] != MERGED_HEADER:
        raise Refused(f"merged.tsv: the first line is not {MERGED_HEADER!r}")
    rows, seen = {}, set()
    for n, line in enumerate(lines[1:], 2):
        m = MERGED_ROW.match(line)
        if not m:
            raise Refused(f"merged.tsv line {n}: {line[:80]!r} is not unit, variant, site, target, 'merged tail'")
        key = (m[2], int(m[3], 16))
        if key in seen:
            raise Refused(f"merged.tsv line {n}: variant {m[2]} names site {m[3]} twice")
        seen.add(key)
        if m[2] == variant:
            rows[key[1]] = (m[1], int(m[4], 16))
    return rows


def ordered(text, variant, merged_units):
    """order.tsv's rows of a variant, {unit: the sum of the object its proof record ran on}; refused: another header
    or row shape, a unit a variant names twice, a unit merged.tsv names (merged_units)."""
    lines = text.splitlines()
    if not lines or lines[0] != ORDERED_HEADER:
        raise Refused(f"order.tsv: the first line is not {ORDERED_HEADER!r}")
    rows = {}
    for n, line in enumerate(lines[1:], 2):
        m = ORDERED_ROW.match(line)
        if not m:
            raise Refused(f"order.tsv line {n}: {line[:80]!r} is not unit, variant, record, record sum, object sum")
        if (m[1], m[2]) in rows:
            raise Refused(f"order.tsv line {n}: variant {m[2]} names {m[1]} twice")
        if m[1] in merged_units:
            raise Refused(f"order.tsv line {n}: {m[1]} is in merged.tsv too")
        rows[m[1], m[2]] = m[3]
    return {u: s for (u, v), s in rows.items() if v == variant}


def proven(rows, sums):
    """The units of ordered()'s rows whose built object has the row's sum; sums: {unit: sha256 or None}."""
    return frozenset(u for u, s in rows.items() if sums.get(u) == s)


def object_sum(path):
    """A built object's sha256, None when the build holds no file there."""
    return hashlib.sha256(read(path)[0]).hexdigest() if path.exists() else None


def arities(text, variant):
    """arity.tsv's rows of a variant as Arity; refused: another header or row shape, a site a variant names twice on
    either side."""
    lines = text.splitlines()
    if not lines or lines[0] != ARITY_HEADER:
        raise Refused(f"arity.tsv: the first line is not {ARITY_HEADER!r}")
    rows, seen = [], set()
    for n, line in enumerate(lines[1:], 2):
        m = ARITY_ROW.match(line)
        if not m:
            raise Refused(f"arity.tsv line {n}: {line[:80]!r} is not unit, variant, ours, stock, prototype, name,"
                          " registers, object sum")
        for side, site in (("ours", m[3]), ("stock", m[4])):
            if (m[2], side, int(site, 16)) in seen:
                raise Refused(f"arity.tsv line {n}: variant {m[2]} names {side} site {site} twice")
            seen.add((m[2], side, int(site, 16)))
        if m[2] == variant:
            rows.append(Arity(m[1], int(m[3], 16), int(m[4], 16), m[5], int(m[6]), m[7], int(m[8]), m[9]))
    return rows


def registers(line, name):
    """The a-registers a one-line prototype declaring name passes: '(void)' none, a pointer or an 8, 16 or 32-bit
    stdint integer one each; None when the line declares no name with its parameter list or a parameter is another
    type (float, double, a struct by value, '...', '()')."""
    m = re.search(rf"(?:\(\s*\*\s*{name}\s*\)|\b{name})\s*\(([^()]*)\)\s*;\s*$", line)
    if not m:
        return None
    parameters = [p.strip() for p in m[1].split(",")]
    if parameters == ["void"]:
        return 0
    return len(parameters) if all(PARAMETER.match(p) for p in parameters) else None


def prototyped(rows, roots):
    """Refused unless each arities() row's prototype line declares its name and passes its registers; roots: the
    directory under which each path prefix (src, sdk, include) is read."""
    for r in rows:
        lines = read(roots[r.path.split("/", 1)[0]] / r.path)[0].decode(errors="replace").splitlines()
        text = lines[r.line - 1] if r.line <= len(lines) else ""
        count = registers(text, r.name)
        if count != r.registers:
            raise Refused(f"arity.tsv: {r.path}:{r.line} {text.strip()[:80]!r} " + (
                f"declares no {r.name} passing only pointers and 8 to 32-bit integers" if count is None
                else f"passes {count} registers, the {r.unit} row {r.registers}"))


def sited(rows, sums):
    """arities()' rows whose built object has the row's sum, by unit; sums: {unit: sha256 or None}."""
    out = {}
    for r in rows:
        if sums.get(r.unit) == r.object_sum:
            out.setdefault(r.unit, []).append(r)
    return out


def callee(x):
    """A direct call's target (jal or c.jal with ra, one operand), else None; x: an Insn or None."""
    return int(x.ops, 16) if x is not None and x.mn in DIRECT_CALLS and re.fullmatch(r"0x[0-9a-f]+", x.ops) else None


def identified(rows, ours, stock, labels, funcs, table, app, words, variant):
    """A CALLEE line per row whose direct call leaves the app range. Refused: one site a direct call, the other not;
    ours not calling the label NAME; stock's not calling NAME's unit's table address (NAME its first function), or
    outside the app range ours' address with equal bytes over NAME's map extent. ours, stock: {address: Insn}."""
    lines = []
    for r in rows:
        t, s = callee(ours.get(r.ours)), callee(stock.get(r.stock))
        if t is None and s is None:
            continue
        where = f"arity.tsv: {r.unit} {variant} {r.ours:#x}/{r.stock:#x} {r.name}:"
        if t is None or s is None:
            raise Refused(f"{where} one site is a direct call, the other is not")
        if labels.get(r.name) != t:
            raise Refused(f"{where} ours calls {t:#x}, not {r.name}")
        entry = next(((n, name) for a, n, name in funcs if a == t), None)
        u = unit(entry[1], table) if entry else None
        if u is not None:
            first = min(a for a, _, name in funcs if unit(name, table) == u)
            if t != first:
                raise Refused(f"{where} {r.name} is not {u}'s first function")
            if s != table[u]:
                raise Refused(f"{where} stock calls {s:#x}, {r.name}'s unit {u} is at {table[u]:#x}")
        elif entry is None or entry[0] <= 0 or app[0] <= t < app[1]:
            raise Refused(f"{where} {r.name} at {t:#x} is in no unit and starts no map extent")
        else:
            mine, theirs = words[0](t, entry[0]), words[1](t, entry[0])
            sums = [hashlib.sha256(b).hexdigest() if b is not None else "-" for b in (mine, theirs)]
            record = f"{r.name} {t:#x} extent {entry[0]:#x} ours {sums[0]} stock {sums[1]}"
            if s != t or mine is None or mine != theirs:
                raise Refused(f"{where} stock calls {s:#x}; {record}")
            lines.append(f"CALLEE {r.unit} {variant} {record}")
    return lines


def data_rows(text):
    """(address, size, name) of each data table row in address order; another header or row shape is refused."""
    lines = text.splitlines()
    if not lines or lines[0] != DATA_HEADER:
        raise Refused(f"data table: the first line is not {DATA_HEADER!r}")
    rows = []
    for n, line in enumerate(lines[1:], 2):
        m = DATA_ROW.match(line)
        if not m:
            raise Refused(f"data table line {n}: {line[:80]!r} is not object, address, size, state, readers")
        rows.append((number(m.group(2), 16), number(m.group(3), 16), m.group(1)))
    return tuple(sorted(rows))


def section_table(text, data, where):
    """{name: Section} from llvm-readelf -S -s -r --wide's text over the object's bytes (section headers first); an
    allocated section reaching past them is refused, and a text with other rows than it announces."""
    heads, names, refs, rows = {}, {}, {}, 0
    for line in text.splitlines():
        rows += any(p.match(line) for p in (SECTION, SYMBOL, RELOC, LEFT_OUT))
        m = SECTION.match(line)
        if m:
            off, size, entsize, flags = int(m.group(3), 16), int(m.group(4), 16), int(m.group(5), 16), m.group(6)
            if "A" in flags and off + size > len(data):
                raise Refused(f"{where}: section {m.group(2)} reaches past the file")
            heads[m.group(2)] = Section("M" in flags, "S" in flags, entsize, data[off:off + size])
            names[m.group(1)] = m.group(2)
            continue
        m = SYMBOL.match(line)
        if m and m.group(2) != "SECTION" and m.group(3) in names:
            refs.setdefault(names[m.group(3)], set()).add(int(m.group(1), 16))
            continue
        m = RELOC.match(line)
        if m and m.group(2) in heads:
            addend = int(m.group(4), 16) if m.group(3) == "+" else -int(m.group(4), 16)
            refs.setdefault(m.group(2), set()).add(int(m.group(1), 16) + addend)
    told = sum(int(a or b) for a, b in ROWS_TOLD.findall(text))
    if rows != told:
        raise Refused(f"{where}: {rows} rows of llvm-readelf's text read, {told} announced")
    return {name: head._replace(refs=frozenset(refs.get(name, ()))) for name, head in heads.items()}


def object_sections(path):
    """section_table() of an object file as llvm-readelf reads its headers, symbols and relocations."""
    return section_table(call("llvm-readelf", "-S", "-s", "-r", "--wide", str(path)), read(path)[0], path)


def no_objects(_name):
    """No object file is read (judge() without run()'s object_reader())."""
    return None


def object_reader(out):
    """A function object -> object_sections() of out/<object>, read once; None for an archive member or other path."""
    cache = {}

    def sections_of(name):
        if name not in cache:
            path = out / name
            cache[name] = object_sections(path) if OBJECT_FILE.match(name) and path.is_file() else None
        return cache[name]
    return sections_of


def insns(text, lo, hi):
    """The instructions of a listing in [lo, hi), which must be in address order."""
    out = []
    for line in text.splitlines():
        m = LINE.match(line)
        if m and lo <= int(m.group(1), 16) < hi:
            enc, mn, ops = m.group(2).replace(" ", ""), m.group(3), re.sub(r"<[^>]*>", "", m.group(4)).strip()
            if mn == "mv" and len(enc) == 8:
                # llvm-objdump prints the 32-bit addi rd, rs, 0 as mv (a %lo of 0); the 16-bit c.mv is another insn.
                mn, ops = "addi", f"{ops}, 0"
            out.append(Insn(int(m.group(1), 16), enc, mn, ops))
    if any(x.addr >= y.addr for x, y in zip(out, out[1:])):
        raise Refused(f"the listing is not in address order in {lo:#x}-{hi:#x}")
    return out


def sections(map_lines, pattern):
    """(line index, section, address, size, object) of each non-empty input section a pattern line names, its address
    and size on the next line where ld wraps a long name; the object is the member inside an archive."""
    for i, line in enumerate(map_lines):
        m = pattern.match(line)
        if not m:
            continue
        sec, a, n, src = m.groups()
        if a is None and i + 1 < len(map_lines):
            g = map_lines[i + 1].split()
            if len(g) >= 3 and g[0].startswith("0x"):
                a, n, src = g[0], g[1], g[2]
        if a and n and number(n, 16):
            yield i, sec, number(a, 16), number(n, 16), src.rsplit("(", 1)[-1].rstrip(")") if src else "?"


def functions(map_lines, labels, lo, hi):
    """(start, size, 'object:name') of each linked .text input section starting in [lo, hi), cut at the next one."""
    found = []
    for i, sec, a, n, member in sections(map_lines, MAP_TEXT):
        # ld's map gives input sections' addresses before relaxation; our listing's labels are the linked symbols. GCC's
        # .text.<x>.<function> sections (.text.startup.main) name the function after the last dot.
        fn = sec[6:].rsplit(".", 1)[-1]
        start = labels.get(fn, a)
        if lo <= start < hi:
            name = f"{member}:{fn or '.text'}"
            if not (name.isascii() and name.isprintable()):
                raise Refused(f"mot.map line {i + 1}: {name!r} is not a printable name")
            found.append((start, n, name))
    if not found:
        raise Refused(f"mot.map links no .text in {lo:#x}-{hi:#x}")
    found.sort()
    return [(a, min(n, b - a), name) for (a, n, name), (b, _, _) in zip(found, found[1:] + [(hi, 0, "")])]


def unit_data(map_lines, table):
    """(objects, bytes) of the initialised .data and .sdata input sections the units link; data_check.py compares the
    bytes at its table's objects with stock's."""
    objects = size = 0
    for _, _, _, n, member in sections(map_lines, MAP_DATA):
        if unit(member, table):
            objects += 1
            size += n
    return objects, size


def base(hi, mn, ops):
    """(register, offset) of the address an addi or a load completes from a register hi holds, else None."""
    f = [v.strip() for v in ops.split(",")]
    if mn == "addi" and len(f) == 3 and f[1] in hi:
        return f[1], number(f[2], 0)
    m = MEM.match(f[-1]) if len(f) == 2 else None
    if m and m.group(2) in hi and (mn[0] == "l" or mn in ("flw", "fld")):
        return m.group(2), number(m.group(1), 0)
    return None


def target(hi, pc, mn, ops):
    """The address an instruction names (a lui or auipc value, an addi or load on one, or a jump/branch target +
    JUMP), keeping hi, the registers that hold such addresses, up to date."""
    f = [v.strip() for v in ops.split(",")]
    v, done = None, base(hi, mn, ops)
    if mn in ("lui", "c.lui") and len(f) == 2:
        v = number(f[1], 16) << 12
    elif mn == "auipc" and len(f) == 2:
        v = (pc + (number(f[1], 16) << 12)) & 0xFFFFFFFF
    elif done is not None:
        v = (hi[done[0]] + done[1]) & 0xFFFFFFFF
    elif (mn in ("jal", "j", "c.jal", "c.j") or mn.startswith(("b", "c.b"))) and f[-1].startswith("0x"):
        return number(f[-1], 16) | JUMP
    if (f[0] in hi) or (mn in ("lui", "c.lui", "auipc", "addi") and v is not None):
        hi.pop(f[0], None)
        if mn in ("lui", "c.lui", "auipc", "addi") and v is not None:
            hi[f[0]] = v
    return v


def positions(mine, theirs):
    """Each side's instruction addresses mapped to their position in it."""
    return {x.addr: k for k, x in enumerate(mine)}, {y.addr: k for k, y in enumerate(theirs)}


def jump_index(index, o, s):
    """(our position, stock's position) of two jump targets in positions()' index, each None outside its function, or
    None unless both are jumps."""
    if o is None or s is None or not o & s & JUMP:
        return None
    return index[0].get(o & ~JUMP), index[1].get(s & ~JUMP)


def holding(spans, address):
    """The spans (start, size, ...) that hold address."""
    return [span for span in spans if span[0] <= address < span[0] + span[1]]


def object_name(section):
    """The object a -fdata-sections section holds (.rodata.sin_lut: sin_lut), else None."""
    parts = section.split(".")
    return parts[2] if len(parts) == 3 and parts[1] in DATA_KINDS else None


def contents(lo, row, names):
    """None when our bytes from lo equal stock's data row (address, size, name), else why not, with the bytes."""
    ours, stock = (names.words[0](lo, row[1]), names.words[1](row[0], row[1])) if names.words else (None, None)
    if ours is None or stock is None:
        return f"contents of {row[2]} unreadable"
    k = next((k for k, (a, b) in enumerate(zip(ours, stock)) if a != b), None)
    if k is None:
        return None
    return f"contents differ in {row[2]} at +0x{k:x}: ours {ours[k:k + 16].hex()} stock {stock[k:k + 16].hex()}"


def entries(section):
    """A mergeable section's entries: its NUL-ended strings (entry size 1), or its pieces of the entry size."""
    if section.strings:
        return [e + b"\0" for e in section.data.split(b"\0")[:-1]] if section.entsize == 1 else []
    n = section.entsize
    return [section.data[k:k + n] for k in range(0, len(section.data) - n + 1, n)] if n else []


def merged_string(o, s, ro, names):
    """None when the NUL-ended string at o in our image (inside the sections holding o) is in stock's image at s in full
    and a whole entry of a string-mergeable section of the unit's own object (an empty one: a 00 there that one of the
    object's symbols or relocations names), else why not."""
    end = max(start + size for start, size, _, _ in ro)
    ours = names.words[0](o, end - o) if names.words else None
    if ours is None or b"\0" not in ours:
        return f"string at 0x{o:x}: no NUL before 0x{end:x}"
    text = ours[:ours.index(b"\0") + 1]
    stock = names.words[1](s, len(text)) if names.words else None
    if stock != text:
        return f"string differs: ours {text.hex()} stock {stock.hex() if stock else 'unreadable'}"
    own_sections = [sec for sec in (names.objects(names.unit) or {}).values() if sec.merge and sec.strings]
    if text == b"\0":
        if any(sec.data[k:k + 1] == b"\0" for sec in own_sections for k in sec.refs):
            return None
        return f"empty string at 0x{o:x}: no literal of {names.unit} names a 00"
    own = [e for sec in own_sections for e in entries(sec)]
    if text in own:
        return None
    if any(text in e for e in own):
        return f"cut entry: {text.hex()} lies inside a longer string of {names.unit}"
    return f"other unit: no string entry of {names.unit} is {text.hex()}"


def merged_row(lo, row, names):
    """None when the unit's own object holds stock's data row as a whole entry of a constant-mergeable section (flags
    read from its header) and our bytes from lo equal the row's, else why not, with the bytes."""
    stock = names.words[1](row[0], row[1]) if names.words else None
    if stock is None:
        return f"contents of {row[2]} unreadable"
    own = [e for sec in (names.objects(names.unit) or {}).values() if sec.merge and not sec.strings
           for e in entries(sec)]
    if stock in own:
        return contents(lo, row, names)
    if any(stock in e for e in own):
        return f"cut entry: {row[2]} {stock.hex()} lies inside a longer entry of {names.unit}"
    return f"other unit: no mergeable entry of {names.unit} is {row[2]} {stock.hex()}"


def merged_value(o, s, lo, row, ro, kinds, names):
    """None when a merge kind of the sections holding o (kinds: the unit's own listed there, else all listed) passes:
    a constant row (merged_row()) or the string at o (merged_string()); else the first reason but 'other unit'."""
    reasons = []
    if not kinds or any(not k.strings for k in kinds):
        reasons.append(merged_row(lo, row, names))
    if any(k.strings for k in kinds):
        reasons.append(merged_string(o, s, ro, names))
    if None in reasons:
        return None
    return next((r for r in reasons if r and not r.startswith("other unit")), reasons[0])


def library(o, s, held, names):
    """None when s is in stock's library code and the one library input section holding o has stock's bytes at the
    same offset, else ''."""
    code = [h for h in held if h[2].startswith(".text") and not UNIT_OBJ.match(h[3])]
    if s < names.libs or len(code) != 1 or names.words is None:
        return ""
    start, size = code[0][0], code[0][1]
    ours, stock = names.words[0](start, size), names.words[1](s - (o - start), size)
    return None if ours is not None and ours == stock else ""


def why(o, s, names):
    """None when a pass class explains two values, else why not ('' for none): a formed value in a relocated unit at
    stock's offset there, the data row holding s named by our input section at the same offset, the row whole in one
    plain read-only section of the unit with equal bytes, a mergeable entry (merged_row()), or library code."""
    if o is None or s is None or bool(o & JUMP) != bool(s & JUMP):
        return ""
    jump, o, s = bool(o & JUMP), o & ~JUMP, s & ~JUMP
    if not jump and any(s - home == o - start for start, _, home in holding(names.moved, o)):
        return None
    held, row = holding(names.secs, o), next(iter(holding(names.rows, s)), None)
    if row is None:
        return library(o, s, held, names)
    lo = o - (s - row[0])
    if any(object_name(sec) == row[2] and start == lo for start, _, sec, _ in held):
        return None
    ro = [h for h in held if h[2].startswith((".rodata", ".srodata"))]
    if not ro:
        return ""
    flags = [(names.objects(h[3]) or {}).get(h[2]) for h in ro]
    merged = [f for f in flags if f is not None and f.merge]
    if len(ro) > 1 or merged:
        own = [f for h, f in zip(ro, flags) if h[3] == names.unit and f is not None and f.merge]
        return merged_value(o, s, lo, row, ro, own or merged, names)
    start, size, _, obj = ro[0]
    if obj != names.unit:
        return f"other unit {obj}"
    if lo < start or lo + row[1] > start + size:
        return f"extent: {row[2]} 0x{row[1]:x} B from 0x{lo:x}, section 0x{start:x} + 0x{size:x}"
    return contents(lo, row, names)


def failures(mine, theirs, names):
    """Each pair our link's shifts do not explain, with why ('' for no class), as found: a jump into its function by
    its position, an upper part (lui, auipc) by the completions target() forms from it while hi holds its value (none:
    by itself), any other pair by equal encodings, an equal value, or why()."""
    hi, index, uppers, out = ({}, {}), positions(mine, theirs), {}, []
    for x, y in zip(mine, theirs):
        done = base(hi[0], x.mn, x.ops), base(hi[1], y.mn, y.ops)
        o, s = target(hi[0], x.addr, x.mn, x.ops), target(hi[1], y.addr, y.mn, y.ops)
        if done[0] and done[1] and (done[0][0], done[1][0]) in uppers:
            uppers[done[0][0], done[1][0]][4] += 1
        pair, upper = jump_index(index, o, s) or (None, None), False
        if pair != (None, None):
            reason = None if pair[0] == pair[1] else ""
        elif x.enc == y.enc or (o is not None and o == s):
            reason = None
        elif x.mn in UPPERS and y.mn in UPPERS and o is not None and s is not None:
            reason, upper = None, True
        else:
            reason = why(o, s, names)
        for key in [k for k, u in uppers.items() if hi[0].get(k[0]) != u[2] or hi[1].get(k[1]) != u[3]]:
            ux, uy, _, _, used = uppers.pop(key)
            if not used:
                out.append((ux, uy, ""))
        if upper:
            uppers[x.ops.split(",")[0].strip(), y.ops.split(",")[0].strip()] = [x, y, o, s, 0]
        if reason is not None:
            out.append((x, y, reason))
    return out + [(ux, uy, "") for ux, uy, _, _, used in uppers.values() if not used]


def unexplained(mine, theirs, names):
    """The first pair failures() finds, with why, else None."""
    return next(iter(failures(mine, theirs, names)), None)


def pointers(seq, lo, hi, libs, millicode, home=None, where=None, kinds=None, arity=None, cut=None):
    """App code addresses that [lo, hi) uses, a moved unit's as stock's (home): word stores of them by destination
    offset; in code order each leaving site's app code target and a0-a7 holding one, its address to where, call or jump
    to kinds, none into millicode; at a jalr or jal arity maps to n only a0..a(n-1), (address, the rest) to cut."""
    moved = home or {}
    where = [] if where is None else where
    kinds = [] if kinds is None else kinds
    arity = arity or {}
    cut = [] if cut is None else cut

    def stock(v):
        return moved.get(v, v)

    held, stores, sites = {}, collections.Counter(), []
    for x in seq:
        f = [v.strip() for v in x.ops.split(",")]
        if x.mn in STORES:
            m = MEM.match(f[1]) if len(f) == 2 else None
            value = stock(held.get(f[0], 0))
            if m and x.mn in ("sw", "c.sw", "c.swsp") and BASE <= value < libs:
                stores[(number(m.group(1), 0), value)] += 1
            continue
        t = target(held, x.addr, x.mn, x.ops)
        dest = t & ~JUMP if t is not None and t & JUMP else None
        if (dest is not None and not lo <= dest < hi) or x.mn in CALLS:
            code = stock(dest) if dest is not None and BASE <= stock(dest) < libs else None
            args = tuple((i, stock(held[r])) for i, r in enumerate(ARGS) if BASE <= stock(held.get(r, 0)) < libs)
            count = arity.get(x.addr) if x.mn in REGISTER_CALLS or callee(x) is not None else None
            if count is not None:
                cut.append((x.addr, tuple(p for p in args if p[0] >= count)))
                args = tuple(p for p in args if p[0] < count)
            if (code is not None or args) and code not in millicode:
                sites.append((code, args))
                where.append(x.addr)
                kinds.append("call" if x.mn in LINKS else "jump")
            for r in CLOBBERED:
                held.pop(r, None)
    return stores, sites


def site(sites, k):
    """Leaving site k of a pointers() result, readable, or '-' past its end."""
    if k >= len(sites):
        return "-"
    code, args = sites[k]
    return " ".join(["-" if code is None else f"{code:#x}"] + [f"a{i}={v:#x}" for i, v in args])


def mismatch(mine, theirs):
    """The first store slot or leaving site where two differing pointers() results differ, readable."""
    (ms, mc), (ts, tc) = mine, theirs
    if ms != ts:
        a, b = (next((f"store {o:#x} {v:#x}" for o, v in sorted(d.elements())), "-") for d in (ms - ts, ts - ms))
        return f"ours {a} | stock {b}"
    k = next(k for k in range(max(len(mc), len(tc))) if k >= len(mc) or k >= len(tc) or mc[k] != tc[k])
    return f"ours site {k} {site(mc, k)} | stock site {k} {site(tc, k)}"


def tails(mine, theirs, where, rows):
    """The named sites [(site, target)] that explain two differing pointers() results, else None: equal stores, each
    named stock site calling its target, stock's sites less ours exactly the named ones, none only ours has, every named
    target still called by ours. where: stock's site addresses; rows: {site: target}, merged()'s of the unit."""
    (ms, mc), (ts, tc) = mine, theirs
    at = dict(zip(where, tc))
    if not rows or ms != ts or any(x not in at or at[x][0] != t for x, t in rows.items()):
        return None
    ours, stock = collections.Counter(mc), collections.Counter(tc)
    if ours - stock or stock - ours != collections.Counter(at[x] for x in rows):
        return None
    if not set(rows.values()) <= {code for code, _ in mc}:
        return None
    return sorted(rows.items())


def reordered(mine, theirs, kinds):
    """The ORDER note of two differing pointers() results with equal stores and the same leaving sites, as (kind, site),
    in another order: the counts and both sequences; else None. kinds: the two results' pointers() kinds."""
    (ms, mc), (ts, tc) = mine, theirs
    ours, stock = list(zip(kinds[0], mc)), list(zip(kinds[1], tc))
    if ms != ts or collections.Counter(ours) != collections.Counter(stock):
        return None

    def listed(kind_of, sites):
        return ", ".join(f"{k} {site(sites, n)}" for n, k in enumerate(kind_of))
    return f"sites {len(mc)} stores {ms.total()} ours {listed(kinds[0], mc)} | stock {listed(kinds[1], tc)}"


def needed(rows, cuts):
    """The rows whose ours site is in cuts[0] and stock site in cuts[1] (the two pointers() results' cut) with other
    pairs left out on each side; equal pairs left out would compare equal without the row."""
    ours, stock = dict(cuts[0]), dict(cuts[1])
    return [r for r in rows if r.ours in ours and r.stock in stock and ours[r.ours] != stock[r.stock]]


def flash_loads(seq):
    """(insn, width, address) of each load below RAM whose address a lui or auipc (and addi) forms in its basic block,
    then the loads only a straight-line walk resolves and those through a table base (an add on a held address).
    Registers drop at a branch target and after a jump, the caller-saved ones after a call."""
    marks = set()
    for x in seq:
        t = target({}, x.addr, x.mn, x.ops)
        if t is not None and t & JUMP:
            marks.add(t & ~JUMP)
    hi, line, tables, found, other, indexed = {}, {}, set(), [], 0, 0
    for x in seq:
        if x.addr in marks:
            hi.clear()
            tables.clear()
        mn = x.mn.removeprefix("c.")
        f = [v.strip() for v in x.ops.split(",")]
        m = MEM.match(f[-1]) if len(f) == 2 else None
        if mn in LOADS and m and m.group(2) in tables:
            indexed += 1
        table = mn == "add" and len(f) == 3 and any(r in hi or r in tables for r in f[1:])
        t, s = target(hi, x.addr, x.mn, x.ops), target(line, x.addr, x.mn, x.ops)
        if mn in LOADS and t is not None and not t & JUMP and t < RAM:
            found.append((x, LOADS[mn], t))
        elif mn in LOADS and s is not None and not s & JUMP and s < RAM:
            other += 1
        if mn not in STORES and not mn.startswith("b") and f[0]:
            tables.discard(f[0])
        if table:
            tables.add(f[0])
        if mn in ("j", "jr", "ret", "mret"):
            hi.clear()
            tables.clear()
        elif mn in ("jal", "jalr"):
            for r in CLOBBERED:
                hi.pop(r, None)
                tables.discard(r)
    return found, other, indexed


def value(raw):
    return "none" if raw is None else f"{int.from_bytes(raw, 'little'):#x}"


def pool(mine, theirs, kind, words):
    """Where the flash values two flash_loads() lists read disagree, readable, or '' when they agree: BYTES and ADDR
    pair the loads one to one in code order, a DIFF compares them as multisets. words: the (ours, stock) readers."""
    va, vb = [words[0](t, w) for _, w, t in mine], [words[1](t, w) for _, w, t in theirs]
    if kind != "DIFF":
        if len(mine) != len(theirs):
            return f"flash loads ours {len(mine)} | stock {len(theirs)}"
        return next((f"ours 0x{x.addr:x} [0x{t:x}] {value(o)} | stock 0x{y.addr:x} [0x{s:x}] {value(v)}"
                     for (x, _, t), (y, _, s), o, v in zip(mine, theirs, va, vb) if o != v), "")
    ca, cb = collections.Counter(va), collections.Counter(vb)
    if ca == cb:
        return ""
    return " | ".join(f"{side} only " + (" ".join(sorted(value(r) for r in c.elements())) or "-")
                      for side, c in (("ours", ca - cb), ("stock", cb - ca)))


def shape(mn, ops):
    return {"c.jal": "jal", "c.j": "j"}.get(mn, mn), re.sub(r"-?0x[0-9a-f]+|-?\b\d+\b", "#", ops)


def renamed(mine, theirs, names):
    """The renaming of ours' registers, one register each way, that makes mine stock's ("r>q" sorted, renamed only),
    else None: each pair one shape, its numbers equal or explained as ADDR's, a jump in the function the same index."""
    if len(mine) != len(theirs):
        return None
    index, failed = positions(mine, theirs), {x.addr for x, _, _ in failures(mine, theirs, names)}
    to, back, hi = {}, {}, ({}, {})
    for x, y in zip(mine, theirs):
        o, s = target(hi[0], x.addr, x.mn, x.ops), target(hi[1], y.addr, y.mn, y.ops)
        a, b = REG.findall(x.ops), REG.findall(y.ops)
        if shape(x.mn, REG.sub("r", x.ops)) != shape(y.mn, REG.sub("r", y.ops)) or len(a) != len(b):
            return None
        if any(to.setdefault(r, q) != q or back.setdefault(q, r) != r for r, q in zip(a, b)):
            return None
        inside = jump_index(index, o, s) or (None, None)
        if inside != (None, None):
            ok = inside[0] == inside[1]
        elif REG.sub("r", x.ops) == REG.sub("r", y.ops):
            ok = True
        else:
            ok = x.addr not in failed
        if not ok:
            return None
    return " ".join(f"{r}>{q}" for r, q in sorted(to.items()) if r != q) or None


def classify(mine, theirs, names):
    """(kind, note) of one function's instructions against as many of stock's; 'relax N', calls compressed on one
    side, is a note and decides nothing; a DIFF's pass class that failed follows its pair in brackets."""
    relax = sum(1 for x, y in zip(mine, theirs) if x.mn in ("jal", "j") and len(x.enc) != len(y.enc))
    whole = len(theirs) == len(mine)
    if whole and all(x.enc == y.enc for x, y in zip(mine, theirs)):
        return "BYTES", ""
    found = unexplained(mine, theirs, names)
    if whole and all(shape(x.mn, x.ops) == shape(y.mn, y.ops) for x, y in zip(mine, theirs)) and found is None:
        return "ADDR", f"relax {relax}" if relax else ""
    x, y, reason = next(((x, y, "") for x, y in zip(mine, theirs) if shape(x.mn, x.ops) != shape(y.mn, y.ops)),
                        found or (mine[-1], None, ""))
    return "DIFF", (f"ours 0x{x.addr:x} {x.mn} {x.ops} | stock " + (f"0x{y.addr:x} {y.mn} {y.ops}" if y else "end")
                    + (f" ({reason})" if reason else ""))


def judge(funcs, ours, stock, named, libs, table, millicode=frozenset(), words=None, bounds=None, home=None,
          merges=None, used=None, names=None, orders=frozenset(), seen=None, arities=None, applied=None):
    """Lines per function (RA after a DIFF renamed() maps), TOTAL; the PTR, POOL, unnamed DIFF, MERGE, ORDER count. A
    unit's stock part ends at its next bound (None: next unit's). words: byte readers; home: pointers()'; names:
    run()'s; merges, orders, arities: merged()'s, proven()'s, sited()'s, what each explains into used, seen, applied."""
    merges, used = merges or {}, {} if used is None else used
    seen = set() if seen is None else seen
    arities, applied = arities or {}, set() if applied is None else applied
    template = names or Names(libs, (), (), words, "", no_objects)
    addrs, saddrs = [x.addr for x in ours], [y.addr for y in stock]
    units = [unit(name, table) for _, _, name in funcs] + [None]
    lines, tally, unnamed = [], {"BYTES": 0, "ADDR": 0, "DIFF": 0, "PTR": 0, "POOL": 0}, 0
    loads = [0, 0, 0]
    i = j = 0
    for k, (a, n, name) in enumerate(funcs):
        # Ours before a unit's first function is the last unit's zero fill (placement.tsv), no function's; stock's part
        # starts at the unit's table address.
        if units[k] and (k == 0 or units[k - 1] != units[k]):
            i = bisect.bisect_left(addrs, a, i)
            if bounds is not None:
                j = anchor(saddrs, table[units[k]])
        end = bisect.bisect_left(addrs, a + n, i)
        nxt = units[k + 1]
        if bounds is not None and units[k] and nxt != units[k]:
            b = bisect.bisect_right(bounds, table[units[k]])
            stop = anchor(saddrs, bounds[b]) if b < len(bounds) else j + end - i
        else:
            stop = anchor(saddrs, table[nxt]) if nxt and nxt != units[k] else j + end - i
        mine, theirs = ours[i:end], stock[j:stop]
        i, j = end, stop
        if not mine:
            continue
        unit_names = template._replace(unit=name.split(":")[0])
        kind, note = classify(mine, theirs, unit_names)
        form = kind
        if kind != "BYTES" and theirs:
            s = theirs[0].addr
            e = stock[stop].addr if stop < len(stock) else s + n
            where, kinds, cuts, declared = [], ([], []), ([], []), arities.get(units[k], ())
            p = pointers(mine, a, a + n, libs, millicode, home, kinds=kinds[0],
                         arity={r.ours: r.registers for r in declared}, cut=cuts[0])
            q = pointers(theirs, s, e, libs, millicode, where=where, kinds=kinds[1],
                         arity={r.stock: r.registers for r in declared}, cut=cuts[1])
            if p != q:
                sites = tails(p, q, where, {x: t for x, (u, t) in merges.items() if u == units[k]})
                order = reordered(p, q, kinds) if form == "DIFF" and units[k] in orders else None
                if sites is not None:
                    kind, note = "MERGE", "merged tail " + " ".join(f"0x{x:x}>0x{t:x}" for x, t in sites)
                    used.update((x, name) for x, _ in sites)
                elif order is not None:
                    kind, note = "ORDER", order
                    seen.add(units[k])
                else:
                    kind, note = "PTR", mismatch(p, q)
            cut_rows = needed(declared, cuts)
            applied.update(cut_rows)
            note = " ".join(filter(None, [note, *(f"arity {r.ours:#x}/{r.stock:#x} {r.registers} {r.path}:{r.line}"
                                                  f" {r.name}" for r in cut_rows)]))
        found, other, indexed = flash_loads(mine)
        loads = [loads[0] + len(found), loads[1] + other, loads[2] + indexed]
        diff = pool(found, flash_loads(theirs)[0], form, words) if words else ""
        if diff and kind in ("DIFF", "PTR", "MERGE", "ORDER"):
            note += f" pool {diff}"
        elif diff:
            kind, note = "POOL", diff
        if kind not in ("MERGE", "ORDER"):
            tally[kind] += 1
        unnamed += kind in ("DIFF", "MERGE", "ORDER") and name.split(":")[-1] not in named
        at = f"0x{theirs[0].addr:x}" if theirs else "end"
        lines.append(f"{kind:5} ours 0x{a:x} stock {at} {len(mine):4} insns {name} {note}")
        ra = renamed(mine, theirs, unit_names) if kind == "DIFF" else None
        if ra:
            lines.append(f"RA    ours 0x{a:x} {name} map {ra}")
    lines.append("TOTAL " + " ".join(f"{k} {v}" for k, v in tally.items()) + f" unnamed DIFF {unnamed}"
                 + " flash loads {} other-block {} table {}".format(*loads))
    return lines, unnamed + tally["PTR"] + tally["POOL"]


def placement(text, table, app_end):
    """(fill rows, moved rows, grown rows) of placement.tsv's code rows: (unit, address, size, fill), (unit, address,
    size, span, fill) and (unit, address, span); refused: another shape, a placed row off its table address, a grown
    one within its span, a fill not span - size (grown: 0, relocated: span less grown code), a start in grown code."""
    lines = text.splitlines()
    if not lines or lines[0] != PLACE_HEADER:
        raise Refused(f"placement.tsv: the first line is not {PLACE_HEADER!r}")
    rows, moved, grown, starts = [], [], [], []
    for n, line in enumerate(lines[1:], 2):
        if DATA_PLACE_ROW.match(line):
            continue
        m = PLACE_ROW.match(line)
        if not m:
            raise Refused(f"placement.tsv line {n}: {line[:80]!r} is not unit, label, address, span, size, fill, ...")
        address, span, size, fill = (int(g, 16) for g in m.group(2, 3, 4, 5))
        if m[6] == "relocated":
            if m[1] not in table or address < app_end:
                raise Refused(f"placement.tsv line {n}: {m[1]} is relocated, but no unit of the table linked after "
                              "the app")
            moved.append((m[1], address, size, span, fill))
            continue
        grows = m[6] == "grown"
        if table.get(m[1]) != address or grows and size <= span or fill != (0 if grows else span - size):
            raise Refused(f"placement.tsv line {n}: {m[1]} is off its table address, grown within its span, or "
                          "its fill is not span - size (0 when grown, the only kind over its span)")
        starts.append((n, m[1], address))
        if grows:
            grown.append((m[1], address, span, size))
        if fill:
            rows.append((m[1], address, size, fill))
    code = [(a, a + size) for _, a, _, size in grown]
    for n, name, address in starts:
        if any(lo < address < hi for lo, hi in code):
            raise Refused(f"placement.tsv line {n}: {name} starts inside a grown unit's code and is not relocated")
    for name, _, _, span, fill in moved:
        start = table[name]
        covered = max((min(hi, start + span) - start for lo, hi in code if lo < start < hi), default=0)
        if fill != span - covered:
            raise Refused(f"placement.tsv: {name}'s fill {fill:#x} is not its span {span:#x} less the {covered:#x} "
                          "bytes grown code covers")
    return rows, moved, [(name, address, span) for name, address, span, _ in grown]


def fills(rows, funcs, at):
    """A FILL line per placement row and the number BAD: a fill is all zero bytes in our image and starts where the
    map ends its unit's code. funcs: functions()' lists, each by address; at: our image's byte reader."""
    ends = {name.split(":", 1)[0]: a + n for a, n, name in funcs}
    lines, bad = [], 0
    for unit_name, address, size, fill in rows:
        start = address + size
        ok = at(start, fill) == bytes(fill) and ends.get(f"{unit_name}.o") == start
        bad += not ok
        lines.append(f"FILL  {unit_name} 0x{start:x} {fill} {'zero' if ok else 'BAD'}")
    return lines, bad


def slots(moved, table, funcs, at):
    """A FILL line per moved unit and the number BAD: the fill ending its stock slot (the slot less what grown code
    covers) is zero bytes in our image and no function of ours starts in it. moved: placement()'s relocated rows;
    funcs: functions()' lists; at: our image's byte reader."""
    starts = [a for a, _, _ in funcs]
    lines, bad = [], 0
    for unit_name, _, _, span, fill in moved:
        fill_at = table[unit_name] + span - fill
        ok = at(fill_at, fill) == bytes(fill) and not any(fill_at <= a < fill_at + fill for a in starts)
        bad += not ok
        lines.append(f"FILL  {unit_name} 0x{fill_at:x} {fill} {'zero' if ok else 'BAD'} relocated")
    return lines, bad


def spans(moved, table):
    """Names.moved of placement()'s relocated rows: (linked address, size, stock address) each."""
    return tuple((a, n, table[u]) for u, a, n, _, _ in moved)


def growth(grown, bounds, units):
    """The GROWN line and its failing count: placement()'s grown rows, each judged when its unit links in the app at
    its stock address (units: the app range's) against a stock part ending at its span (bounds: run()'s)."""
    if not grown:
        return "GROWN given 0 (no grown row in placement.tsv): not judged", 0

    def ends_at_span(address, span):
        b = bisect.bisect_right(bounds, address)
        return b < len(bounds) and bounds[b] == address + span
    judged = sum(u in units and ends_at_span(a, span) for u, a, span in grown)
    return f"GROWN given {len(grown)} judged {judged}", int(judged != len(grown))


def stale(rows, used, variant):
    """A STALE line per merged()'s row no MERGE used, then the MERGES line; and the STALE count. used: judge()'s."""
    lines = [f"STALE {rows[x][0]} {variant} 0x{x:x} 0x{rows[x][1]:x} merged tail"
             for x in sorted(rows.keys() - used.keys())]
    return lines + [f"MERGES {len(set(used.values()))} functions {len(used)} sites, STALE {len(lines)}"], len(lines)


def ordering(rows, sums, seen, variant):
    """An UNPROVEN line per ordered() row whose built object has another sum (sums: {unit: sha256 or None}), a STALE
    line per other row no ORDER used (seen: judge()'s), then the ORDERS line; and the failing count."""
    if not rows:
        return [f"ORDERS given 0 (order.tsv lists no unit for {variant}): not judged"], 0
    good = proven(rows, sums)
    unproven = [f"UNPROVEN {u} {variant} object {sums.get(u) or '-'} row {rows[u]}"
                for u in sorted(rows.keys() - good)]
    stale = [f"STALE {u} {variant} order" for u in sorted(good - seen)]
    passed = len(good & seen)
    judged = passed + len(unproven) + len(stale)
    return unproven + stale + [f"ORDERS given {len(rows)} judged {judged}: ORDER {passed} UNPROVEN {len(unproven)}"
                               f" STALE {len(stale)}"], len(unproven) + len(stale) + (judged != len(rows))


def arity_lines(rows, sums, applied, variant):
    """An UNPROVEN line per arities() row whose built object has another sum (sums: {unit: sha256 or None}), a STALE
    line per other row no site needed (applied: judge()'s), then the ARITY line; and the failing count."""
    if not rows:
        return [f"ARITY given 0 (arity.tsv lists no site for {variant}): not judged"], 0
    good = {r for unit_rows in sited(rows, sums).values() for r in unit_rows}
    unproven = [f"UNPROVEN {r.unit} {variant} arity {r.ours:#x} object {sums.get(r.unit) or '-'} row {r.object_sum}"
                for r in rows if r not in good]
    stale = [f"STALE {r.unit} {variant} arity {r.ours:#x} {r.stock:#x}" for r in rows if r in good and r not in applied]
    passed = len(good & applied)
    judged = passed + len(unproven) + len(stale)
    return unproven + stale + [f"ARITY given {len(rows)} judged {judged}: PASS {passed} UNPROVEN {len(unproven)}"
                               f" STALE {len(stale)}"], len(unproven) + len(stale) + (judged != len(rows))


def run(stock_path, out):
    named = names(read(NAMED)[0].decode(errors="replace"))
    stock = read(stock_path)[0]
    lay = layout(stock)
    table = starts(read(NAMED.with_name(lay.table))[0].decode(errors="replace"))
    merged_text = read(MERGED)[0].decode(errors="replace")
    merges = merged(merged_text, lay.variant)
    orders = ordered(read(ORDERED)[0].decode(errors="replace"), lay.variant,
                     {m[1] for m in map(MERGED_ROW.match, merged_text.splitlines()) if m})
    sites = arities(read(ARITY)[0].decode(errors="replace"), lay.variant)
    # build.sh extracts its pinned SDK and toolchain under OUT and builds into OUT/build/out, the out dir given here.
    tree = out.parent.parent
    prototyped(sites, {"src": NAMED.parent, "sdk": tree, "include": tree / "tc" / "riscv-none-embed"})
    sums = {u: object_sum(out / f"{u}.o") for u in {*orders, *(r.unit for r in sites)}}
    placed, moved, grown = placement(read(out / "placement.tsv")[0].decode(errors="replace"), table, lay.ranges[1][1])
    elf, elf_time = read(out / "mot.elf")
    link_map, map_time = read(out / "mot.map")
    check_link(elf_time, map_time)
    rows = data_rows(read(NAMED.with_name(DATA_TABLES[lay.variant]))[0].decode(errors="replace"))
    try:
        with tempfile.TemporaryDirectory(prefix="parity-", dir=out) as scratch:
            ours_elf, stock_bin, stock_elf = (pathlib.Path(scratch, f) for f in ("ours.elf", "stock.bin", "stock.elf"))
            ours_elf.write_bytes(elf)
            stock_bin.write_bytes(stock)
            call("llvm-objcopy", "-I", "binary", "-O", "elf32-littleriscv", "--strip-all",
                 "--change-section-address", ".data=0x3000", "--rename-section=.data=.text,alloc,load,contents,code",
                 str(stock_bin), str(stock_elf))
            ours_text = call("llvm-objdump", "-d", "--triple=riscv32", MATTR, str(ours_elf))
            stock_text = call("llvm-objdump", "-d", "--triple=riscv32", MATTR, str(stock_elf))
    except OSError as e:
        raise Refused(f"scratch in {out}: {e.strerror}") from None
    check_listing(stock_text, lay.listing)
    labels = {m.group(2): int(m.group(1), 16) for m in map(LABEL.match, ours_text.splitlines()) if m}
    map_lines = link_map.decode(errors="replace").splitlines()
    elf_sum, map_sum = hashlib.sha256(elf).hexdigest(), hashlib.sha256(link_map).hexdigest()
    stock_sum = hashlib.sha256(stock).hexdigest()
    lines = [f"elf {elf_sum[:16]} map {map_sum[:16]} stock {stock_sum[:16]} llvm-objdump {version()}"]
    # Stock's start-up and millicode are ours byte for byte, so our labels name both.
    millicode = frozenset(a for s, a in labels.items() if s.startswith(("__riscv_save_", "__riscv_restore_")))
    words = (reader(segments(elf)), reader([(BASE, stock)]))
    secs = tuple(sorted((a, n, sec, obj) for _, sec, a, n, obj in sections(map_lines, MAP_INPUT)))
    resolve = Names(lay.libs, secs, rows, words, "", object_reader(out), spans(moved, table))
    # A moved unit's code is judged where it links against stock's slot; its address in ours reads as stock's.
    app, home = lay.ranges[1], {address: table[name] for name, address, _, _, _ in moved}
    parts = [(lo, hi, lo, hi) for lo, hi in lay.ranges] + [(a, a + n, *app) for _, a, n, _, _ in moved]
    found = [functions(map_lines, labels, lo, hi) for lo, hi, _, _ in parts]
    bounds = sorted({table[u] for u in (unit(name, table) for funcs in found for _, _, name in funcs) if u})
    unnamed, linked, used, seen, good = 0, [], {}, set(), proven(orders, sums)
    proven_sites, applied = sited(sites, sums), set()
    checked, callee_rows = [r for unit_rows in proven_sites.values() for r in unit_rows], []
    if checked:
        ours_at = {x.addr: x for x in insns(ours_text, 0, JUMP)}
        stock_at = {x.addr: x for x in insns(stock_text, 0, JUMP)}
        callee_rows = identified(checked, ours_at, stock_at, labels, functions(map_lines, labels, BASE, JUMP), table,
                                 app, words, lay.variant)
    for (lo, hi, slo, shi), funcs in zip(parts, found):
        rows, n = judge(funcs, insns(ours_text, lo, hi), insns(stock_text, slo, shi + STOCK_SLACK), named, lay.libs,
                        table, millicode, words, bounds, home, merges, used, resolve, good, seen, proven_sites, applied)
        lines += rows
        unnamed += n
        linked += funcs
    rows, bad = fills(placed, linked, words[0])
    moved_rows, moved_bad = slots(moved, table, linked, words[0])
    lines += rows + moved_rows + [f"FILLS {len(placed)} units {sum(row[3] for row in placed)} bytes, BAD {bad}"]
    grown_line, short = growth(grown, bounds, {unit(name, table) for _, _, name in found[1]})
    lines.append(grown_line)
    unnamed += bad + moved_bad + short
    merge_rows, unused = stale(merges, used, lay.variant)
    order_rows, failed = ordering(orders, sums, seen, lay.variant)
    arity_rows, unneeded = arity_lines(sites, sums, applied, lay.variant)
    lines += merge_rows + order_rows + callee_rows + arity_rows
    unnamed += unused + failed + unneeded
    lines.append("DATA unit .data/.sdata {} objects {} bytes, compared with stock's by data_check.py where its table"
                 " lists them".format(*unit_data(map_lines, table)))
    return lines, unnamed


def main(argv):
    if len(argv) != 3:
        print("usage: parity.py <stock image> <build out dir>", file=sys.stderr)
        return 2
    try:
        lines, unnamed = run(pathlib.Path(argv[1]), pathlib.Path(argv[2]))
    except Refused as e:
        print(f"REFUSED: {e}")
        return 2
    print("\n".join(lines))
    return 1 if unnamed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
