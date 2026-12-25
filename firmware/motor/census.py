"""Raw references to the units of build.sh's motor app (what reaches a unit's stock address without the linker, so the
unit cannot leave its slot), literal addresses into stock's data rows or .bss in the link's objects, and stock readers a
data row leaves out. usage: census.py [--readers] <stock image> <build out: mot.elf, mot.map, placement.tsv, the objects
mot.map loads>; --readers prints row<TAB>units per data row. Sources: a stand-in's code, app.o's raw data (4-aligned
words, 2-aligned apart, own words apart), each object's code and data words, outside.txt, stock's code. REF, UNIT, RAW,
OUTSIDE, CRAW, KNOWN, STALE, READER, TOTAL. Exit 0 written, no C raw, STALE or READER; 1 written with one; 2 refused."""
import bisect
import collections
import hashlib
import importlib.util
import pathlib
import re
import struct
import sys
import tempfile
from typing import NamedTuple

TOOL = pathlib.Path(__file__)
OUTSIDE = TOOL.with_name("outside.txt")
DEFSYMS = TOOL.with_name("src") / "defsyms.txt"
DEFSYM = re.compile(r"^[A-Za-z_]\w*=([A-Za-z_]\w*|0x[0-9a-f]+)$")
ZERO_SLOT = ".srodata.user1_standin"
OUTSIDE_HEADER = "address\tsize\twhat\tsource"
OUTSIDE_ROW = re.compile(r"^(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t([ -~]+)\t([ -~]+)$")
PLACE_ROW = re.compile(r"^(fn(?:22)?_[0-9a-f]{5})\t\S+\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t0x[0-9a-f]+"
                       r"\t(\w+)\t(?:-|[0-9a-f]{64})\t(?:23|22)$")
KINDS = ("C", "group", "standin", "grown", "relocated")
MAP_OUT = re.compile(r"^(\.\S+)\s+(0x[0-9a-f]+)\s+0x[0-9a-f]+(?:\s+load address (0x[0-9a-f]+))?$")
MAP_RAW = re.compile(r"^ (\.s?(?:ro)?data\S*)\s*(0x[0-9a-f]+)?\s*(0x[0-9a-f]+)?\s*(\S+)?$")
MAP_GP = re.compile(r"^\s+(0x[0-9a-f]+)\s+PROVIDE \(__global_pointer\$ = ")
SECTION_HEAD = re.compile(r"^Disassembly of section (\S+):$", re.M)
CALLS = ("jal", "c.jal")
JUMPS = ("j", "c.j")
REGISTER_CALLS = ("jalr", "c.jalr")
REGISTER_JUMPS = ("jr", "c.jr")
CLASSES = ("call", "jump", "branch", "formed", "data", "unaligned", "outside")
COPIES = ("add", "c.add", "mv", "c.mv")
LOADED = re.compile(r"([A-Za-z0-9_.-]+)\.o")
SHT_PROGBITS, SHT_RELA = 1, 4
SHF_ALLOC, SHF_EXECINSTR, SHF_STRINGS = 0x2, 0x4, 0x20
BSS = "stock_bss"
# The pinned SDK's literals that equal a row's address by chance, by (object, site, value): printed apart, each found.
DAC_BIT = "RCC_APB1Periph_DAC, the SDK's DAC reset bit, is ctrl's start by chance"
KNOWN_CRAW = {("ch32v30x_dac", ".text.DAC_DeInit+0x12", 0x20000000): DAC_BIT,
              ("ch32v30x_dac", ".text.DAC_DeInit+0x20", 0x20000000): DAC_BIT}


def load(name):
    """name.py beside this tool, whose readers the census shares (parity.py's listing rules, placement.py's data
    table, gen_standins.py's layouts); exit 2 when it cannot load."""
    path = TOOL.with_name(f"{name}.py")
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        print(f"REFUSED: {path} is not a module")
        sys.exit(2)
    module = importlib.util.module_from_spec(spec)
    # Importing would leave __pycache__ beside the module, in the source tree.
    sys.dont_write_bytecode = True
    try:
        spec.loader.exec_module(module)
    except OSError as e:
        print(f"REFUSED: {path}: {e.strerror}")
        sys.exit(2)
    return module


parity = load("parity")
place = load("placement")
gen = load("gen_standins")


class Row(NamedTuple):
    """A placed unit: its stock slot (address, span), its code's size and its kind."""
    unit: str
    address: int
    span: int
    size: int
    kind: str


class Ref(NamedTuple):
    unit: str
    target: int
    kind: str
    source: str


def placement(text, table):
    """placement.tsv's unit rows by address (its data rows are data_check.py's), a relocated one at its stock slot,
    refusing another header or shape, a kind not in KINDS, a row off the function table, overlapping spans, and as
    parity.py does a grown row within its span, another kind over it, or a start inside grown code not relocated."""
    lines = text.splitlines()
    if not lines or lines[0] != parity.PLACE_HEADER:
        raise parity.Refused(f"placement.tsv: the first line is not {parity.PLACE_HEADER!r}")
    rows = []
    for n, line in enumerate(lines[1:], 2):
        if parity.DATA_PLACE_ROW.match(line):
            continue
        m = PLACE_ROW.match(line)
        if not m:
            raise parity.Refused(f"placement.tsv line {n}: {line[:80]!r} is not unit, label, address, span, size, ...")
        if m[5] not in KINDS:
            raise parity.Refused(f"placement.tsv line {n}: {m[1]}'s kind {m[5]!r} is not one of {', '.join(KINDS)}")
        linked, stock, span, size = int(m[2], 16), table.get(m[1]), int(m[3], 16), int(m[4], 16)
        if stock is None or m[5] != "relocated" and stock != linked:
            raise parity.Refused(f"placement.tsv line {n}: {m[1]} is not at its table address")
        if m[5] != "relocated" and (m[5] == "grown") != (size > span):
            raise parity.Refused(f"placement.tsv line {n}: {m[1]} is grown within its span, or {m[5]} over it")
        rows.append(Row(m[1], stock, span, size, m[5]))
    if not rows:
        raise parity.Refused("placement.tsv has no row")
    rows.sort(key=lambda r: r.address)
    for a, b in zip(rows, rows[1:]):
        if a.address + a.span > b.address:
            raise parity.Refused(f"placement.tsv: {a.unit}'s span reaches into {b.unit}")
    for g in (r for r in rows if r.kind == "grown"):
        if inside := [r.unit for r in rows if r.kind != "relocated" and g.address < r.address < g.address + g.size]:
            raise parity.Refused(f"placement.tsv: {', '.join(inside)} starts inside {g.unit}'s grown code")
    return rows


def defsyms(text):
    """Refuse a src/defsyms.txt line of another shape than name=symbol, and a numeric one (name=0x...): it pins a
    symbol to a stock address the linker cannot move."""
    for n, line in enumerate(text.splitlines(), 1):
        m = DEFSYM.match(line)
        if not m:
            raise parity.Refused(f"defsyms.txt line {n}: {line[:80]!r} is not name=symbol")
        if m[1].startswith("0x"):
            raise parity.Refused(f"defsyms.txt line {n}: {line[:80]!r} pins a stock address")


def owner(rows, starts, a):
    """The row whose span holds address a, None for an address in no unit."""
    k = bisect.bisect_right(starts, a) - 1
    return rows[k] if k >= 0 and a < rows[k].address + rows[k].span else None


def reach(held, x):
    """(class, address) one instruction reaches: a call, jump or branch target, a register call or jump through an
    address held, or an address an addi completes; None otherwise. held: parity's target() registers."""
    f = [v.strip() for v in x.ops.split(",")]
    if x.mn in REGISTER_CALLS + REGISTER_JUMPS:
        m = parity.MEM.match(f[-1])
        base, offset = (m.group(2), parity.number(m.group(1), 0)) if m else (f[-1], 0)
        dest = held.get(base)
        if dest is None:
            return None
        return ("call" if x.mn in REGISTER_CALLS else "jump"), (dest + offset) & 0xFFFFFFFF
    t = parity.target(held, x.addr, x.mn, x.ops)
    if t is not None and t & parity.JUMP:
        return ("call" if x.mn in CALLS else "jump" if x.mn in JUMPS else "branch"), t & ~parity.JUMP
    if t is not None and x.mn == "addi":
        return "formed", t
    return None


def code_refs(ins, rows, starts):
    """References from each stand-in's code to another unit; ins: a listing's instructions in address order."""
    addrs = [x.addr for x in ins]
    out = []
    for row in rows:
        if row.kind != "standin":
            continue
        held = {}
        for x in ins[bisect.bisect_left(addrs, row.address):bisect.bisect_left(addrs, row.address + row.size)]:
            if x.mn in parity.STORES:
                continue
            hit = reach(held, x)
            if x.mn in CALLS + REGISTER_CALLS:
                for r in parity.CLOBBERED:
                    held.pop(r, None)
            if hit is None:
                continue
            kind, target = hit
            if row.address <= target < row.address + row.span:
                continue
            dest = owner(rows, starts, target)
            if dest is not None:
                out.append(Ref(dest.unit, target, kind, f"{row.unit} 0x{x.addr:x}"))
    return out


def raw_sections(map_lines, at):
    """(section, address, load address, size) of each initialised data input section of app.o, the bytes app.S keeps
    from stock's image, but user1's slot when at(address, size), the image's bytes there, are all zero; the load
    address follows its output section's line."""
    outs = [(i, int(m[2], 16), int(m[3], 16) if m[3] else None)
            for i, m in enumerate(map(MAP_OUT.match, map_lines)) if m]
    heads = [i for i, _, _ in outs]
    found = []
    for i, sec, a, n, member in parity.sections(map_lines, MAP_RAW):
        if member != "app.o":
            continue
        k = bisect.bisect_right(heads, i) - 1
        if k < 0:
            raise parity.Refused(f"mot.map line {i + 1}: {sec} is in no output section")
        _, vma, load = outs[k]
        lma = a if load is None else load + a - vma
        data = at(a, n)
        if sec == ZERO_SLOT and data is not None and not any(data):
            continue
        found.append((sec, a, lma, n))
    return found


def table_rows(text):
    """The data table's rows (placement.py's reader: object, address, size, state, readers), its refusal as the
    census's."""
    try:
        return place.data_table(text)
    except place.Refused as e:
        raise parity.Refused(str(e)) from None


def data_refs(sections, at, rows, starts, table):
    """Words of the raw data sections that hold an address in a unit: own when the word lies in a data table row whose
    one reader is that unit (its base formed only there), else 4-aligned as data, 2-aligned apart. at: the image's byte
    reader; table: the data table's rows in address order."""
    lows = [row[1] for row in table]
    out = []
    for name, address, _, size in sections:
        for a in range(address + address % 2, address + size - 3, 2):
            raw = at(a, 4)
            if raw is None:
                raise parity.Refused(f"{name}: 0x{a:x} is not in mot.elf's segments")
            value = int.from_bytes(raw, "little")
            dest = owner(rows, starts, value)
            if dest is None:
                continue
            k = bisect.bisect_right(lows, a) - 1
            readers = table[k][4] if k >= 0 and a + 4 <= lows[k] + table[k][2] else ()
            kind = "own" if readers == (dest.unit,) else "data" if a % 4 == 0 else "unaligned"
            out.append(Ref(dest.unit, value, kind, f"{name} 0x{a:x}"))
    return out


def global_pointer(map_lines):
    """gp's value from mot.map's __global_pointer$ line, refused when the map has it not once."""
    found = [int(m[1], 16) for m in map(MAP_GP.match, map_lines) if m]
    if len(found) != 1:
        raise parity.Refused(f"mot.map sets __global_pointer$ {len(found)} times, not once")
    return found[0]


def passed_on(mn, f, stock):
    """The registers whose values an instruction hands on: a store's value, a call's arguments, a return's results; a
    jump in C every register forget() drops there, in stock's code a register jump its arguments (a tail call), and a
    spill to the stack and a plain jump nothing."""
    if mn in parity.STORES:
        return () if stock and f[-1].endswith("(sp)") else f[:1]
    if mn == "ret":
        return ("a0", "a1")
    if not stock and mn in JUMPS + REGISTER_JUMPS:
        return parity.CLOBBERED
    return parity.ARGS if mn in CALLS + REGISTER_CALLS + REGISTER_JUMPS else ()


def accessed(held, bare, x, stock):
    """The addresses an instruction forms (addi), loads from or stores to, and each lui value it hands on unused
    (passed_on); held as parity.target keeps it, bare {register: lui value} that nothing read as a base since. An add or
    copy of one held register keeps its value (a base, an unknown index) and its bareness."""
    f = [v.strip() for v in x.ops.split(",")]
    found = [bare[r] for r in passed_on(x.mn, f, stock) if r in bare]
    if x.mn in parity.STORES:
        m = parity.MEM.match(f[-1])
        if not (m and m[2] in held):
            return found
        bare.pop(m[2], None)
        return found + [(held[m[2]] + parity.number(m[1], 0)) & 0xFFFFFFFF]
    if x.mn in COPIES:
        sources = [r for r in (f if x.mn == "c.add" else f[1:]) if r in held]
        bases = [held[r] for r in sources]
        kept = [bare[r] for r in sources if r in bare] if len(sources) == 1 else []
        for r in f:
            bare.pop(r, None)
        held.pop(f[0], None)
        if len(bases) == 1:
            held[f[0]] = bases[0]
        if kept:
            bare[f[0]] = kept[0]
        return found
    used = parity.base(held, x.mn, x.ops)
    if used:
        bare.pop(used[0], None)
    t = parity.target(held, x.addr, x.mn, x.ops)
    if t is not None and t & parity.JUMP:
        return found
    bare.pop(f[0], None)
    if x.mn in ("lui", "c.lui") and t is not None:
        bare[f[0]] = t
    return found if t is None or x.mn in ("lui", "c.lui", "auipc") else found + [t]


def forget(held, x):
    """Drop the caller-saved registers at a call or an unconditional jump (the code after a jump is reached from
    elsewhere); callee-saved registers and gp keep their values."""
    if x.mn in CALLS + REGISTER_CALLS + JUMPS + REGISTER_JUMPS + ("ret",):
        for r in parity.CLOBBERED:
            held.pop(r, None)


def c_units(rows):
    """The units the C raw check must read in the link's objects: every row but a stand-in (C, group, grown and
    relocated)."""
    return [row.unit for row in rows if row.kind != "standin"]


def linked_objects(map_lines):
    """The objects mot.map loads from the build out (its LOAD lines; the toolchain's archives aside) by name, without
    .o, in link order; refused when it loads none or a LOAD line names neither an object of the out nor an archive."""
    loads = [line[5:] for line in map_lines if line.startswith("LOAD ")]
    if odd := [f for f in loads if not (LOADED.fullmatch(f) or f.endswith(".a"))]:
        raise parity.Refused(f"mot.map loads {odd[0]!r}, neither an object of the build out nor an archive")
    found = list(dict.fromkeys(m[1] for m in map(LOADED.fullmatch, loads) if m))
    if not found:
        raise parity.Refused("mot.map loads no object")
    return found


def object_code(unit, text):
    """(unit, section, instructions) per section of an object's listing; each section's addresses start at 0."""
    parts = SECTION_HEAD.split(text)
    return [(unit, name, parity.insns(body, 0, parity.JUMP)) for name, body in zip(parts[1::2], parts[2::2])]


def extent(raw, off, n, where):
    """raw[off:off + n], refused when that leaves raw."""
    if off + n > len(raw):
        raise parity.Refused(f"{where}: a section or table reaches past the file")
    return raw[off:off + n]


def object_data(name, raw):
    """(name, section, words) per allocated section of a 32-bit little-endian ELF object that holds bytes, not code or
    strings: (offset, value) of each 2-aligned word (sys.h keeps packed types 2-aligned) no relocation reaches (one
    patches at most 4 bytes). Refused when a header, table or section leaves the file, or a name is not printable."""
    where = f"{name}.o"
    if raw[:6] != b"\x7fELF\x01\x01":
        raise parity.Refused(f"{where} is no 32-bit little-endian ELF")
    try:
        shoff, = struct.unpack_from("<I", raw, 0x20)
        size, count, strings = struct.unpack_from("<HHH", raw, 0x2E)
        if size < 0x28 or strings >= count:
            raise parity.Refused(f"{where}: section header size {size} or name table {strings} of {count}")
        heads = [struct.unpack_from("<10I", raw, shoff + k * size) for k in range(count)]
        patched = collections.defaultdict(set)
        for _, kind, _, _, off, n, _, info, _, _ in heads:
            if kind == SHT_RELA:
                patched[info].update(o for o, in struct.iter_unpack("<I8x", extent(raw, off, n, where)))
    except struct.error:
        raise parity.Refused(f"{where}: its section headers or relocations leave the file") from None
    names = extent(raw, heads[strings][4], heads[strings][5], where)
    found = []
    for k, (at, kind, flags, _, off, n, *_) in enumerate(heads):
        if kind != SHT_PROGBITS or not flags & SHF_ALLOC or flags & (SHF_EXECINSTR | SHF_STRINGS):
            continue
        end = names.find(b"\0", at)
        label = names[at:end].decode(errors="replace") if end > at else ""
        if not (label and label.isascii() and label.isprintable()):
            raise parity.Refused(f"{where}: section {k}'s name is not printable or runs past its table")
        data, near = extent(raw, off, n, where), patched[k]
        found.append((name, label, [(a, int.from_bytes(data[a:a + 4], "little")) for a in range(0, n - 3, 2)
                                    if not any(o in near for o in range(a - 3, a + 4))]))
    return found


def read_objects(names, out, scratch, elf_time):
    """(code, words, sum) of out/<name>.o per name: object_code() listed from a copy in scratch, object_data(), and the
    sha256 of their 'sha256  name.o' lines in order; refused when one is newer than mot.elf, not what its link read."""
    code, words, lines = [], [], []
    for name in names:
        raw, made = parity.read(out / f"{name}.o")
        if made > elf_time:
            raise parity.Refused(f"{name}.o is newer than mot.elf: not the object its link read")
        copy = pathlib.Path(scratch, f"{name}.o")
        copy.write_bytes(raw)
        code += object_code(name, parity.call("llvm-objdump", "-d", "--triple=riscv32", parity.MATTR, str(copy)))
        words += object_data(name, raw)
        lines.append(f"{hashlib.sha256(raw).hexdigest()}  {name}.o\n")
    return code, words, hashlib.sha256("".join(lines).encode()).hexdigest()[:16]


def row_of(lows, table, at):
    """The name of table's row holding address at, None outside its rows; lows: the rows' starts in order."""
    k = bisect.bisect_right(lows, at) - 1
    return table[k][0] if k >= 0 and at < lows[k] + table[k][2] else None


def c_refs(objects, table, gp):
    """(object, address, row, where) per address an object's code forms, loads from, stores to or hands on from a lui
    inside a row of table; registers as accessed() keeps them, gp's. An object's relocated fields hold zero (RISC-V
    relocations carry their addend), so such an address is a literal, a raw stock address C may not hold."""
    lows = [row[1] for row in table]
    out = []
    for unit, section, ins in objects:
        held, bare = {"gp": gp}, {}
        for x in ins:
            hits = accessed(held, bare, x, False)
            forget(held, x)
            forget(bare, x)
            out += [(unit, at, row, f"{section}+0x{x.addr:x}") for at in hits
                    if (row := row_of(lows, table, at)) is not None]
    return out


def known_craw(craw, known):
    """(the C raw hits known does not name, a KNOWN line per hit it names, a STALE line per entry no hit matches)."""
    rest, lines, seen = [], [], set()
    for o, a, r, w in craw:
        why = known.get((o, w, a))
        if why is None:
            rest.append((o, a, r, w))
        else:
            seen.add((o, w, a))
            lines.append(f"KNOWN {o} 0x{a:x} {r} from {w}: {why}")
    stale = [f"STALE {o} 0x{a:x} from {w}: no C raw hit of this build" for o, w, a in known if (o, w, a) not in seen]
    return rest, lines, stale


def c_data_refs(words, table):
    """(object, address, row, where) per data word of the objects that holds an address inside a row of table."""
    lows = [row[1] for row in table]
    return [(name, value, row, f"{section}+0x{a:x}") for name, section, found in words for a, value in found
            if (row := row_of(lows, table, value)) is not None]


def stock_bss(ins, gp):
    """(start, end) of the .bss stock's start-up clears in WCH's form (addi a0, gp, s; addi a1, gp, e; bgeu a0, a1;
    sw zero, 0x0(a0)), refused when its code clears none."""
    for w, x, y, z in zip(ins, ins[1:], ins[2:], ins[3:]):
        a, b, c, d = (v.ops.replace(" ", "") for v in (w, x, y, z))
        if ((w.mn, x.mn, y.mn, z.mn) == ("addi", "addi", "bgeu", "sw") and a.startswith("a0,gp,")
                and b.startswith("a1,gp,") and c.startswith("a0,a1,") and d == "zero,0x0(a0)"):
            return (gp + parity.number(a[6:], 0)) & 0xFFFFFFFF, (gp + parity.number(b[6:], 0)) & 0xFFFFFFFF
    raise parity.Refused("stock's code clears no .bss (addi a0, gp; addi a1, gp; bgeu a0, a1; sw zero, 0x0(a0))")


def c_domain(table, bss):
    """The rows C may not address raw: the data table's and stock's .bss (start, end) as the row BSS, in address
    order; refused when .bss is empty or a table row reaches into it."""
    lo, hi = bss
    if lo >= hi or any(a < hi and lo < a + n for _, a, n, _, _ in table):
        raise parity.Refused(f"stock's .bss 0x{lo:x}-0x{hi:x} is empty or holds a data table row")
    return sorted([*table, (BSS, lo, hi - lo, "bss", ())], key=lambda row: row[1])


def stock_gp(ins):
    """gp's value as stock's start-up sets it (auipc gp, then addi gp, gp), refused when its code sets none."""
    held = {}
    for x in ins:
        parity.target(held, x.addr, x.mn, x.ops)
        if x.mn == "addi" and x.ops.replace(" ", "").startswith("gp,gp,") and "gp" in held:
            return held["gp"]
    raise parity.Refused("stock's code sets no gp (auipc gp, then addi gp, gp)")


def stock_code(text, table):
    """stock's instructions below its read-only data (the data table's first flash row) and gp from its start-up."""
    ins = parity.insns(text, parity.BASE, min((r[1] for r in table if r[1] < parity.RAM), default=parity.BASE))
    return ins, stock_gp(ins)


def stock_readers(ins, table, gp, units, app_end):
    """{row: {unit: first pc}}: the units whose stock code forms, loads from, stores to or hands on an address inside
    each data table row (accessed()); registers reset at each unit's start, gp from stock's start-up, code past the app
    is no unit's."""
    spans = sorted((a, a + n, name) for name, a, n, _, _ in table)
    lows = [s[0] for s in spans]
    starts = sorted((a, u) for u, a in units.items())
    names = dict(starts)
    found, held, bare = {}, {}, {}
    for x in ins:
        if x.addr in names:
            held, bare = {}, {}
        held.setdefault("gp", gp)
        hits = accessed(held, bare, x, True)
        forget(held, x)
        forget(bare, x)
        j = bisect.bisect_right(starts, (x.addr, "~")) - 1
        for at in hits:
            k = bisect.bisect_right(lows, at) - 1
            if k >= 0 and at < spans[k][1] and j >= 0 and x.addr < app_end:
                found.setdefault(spans[k][2], {}).setdefault(starts[j][1], x.addr)
    return found


def missing_readers(table, found):
    """(row, unit, pc) per unit stock's code reads a non-C row from that the row's readers leave out."""
    return [(name, unit, pc) for name, _, _, state, readers in table if state != "C"
            for unit, pc in sorted(found.get(name, {}).items()) if unit not in readers]


def judged_units(objects, units):
    """(given, judged) for the C raw check: the units whose objects it reads, and those whose object lists code."""
    listed = {unit for unit, _, ins in objects if ins}
    return len(units), sum(1 for unit in units if unit in listed)


def judged_objects(code, words, names):
    """(given, judged) for the C raw check: the objects mot.map loads, and those whose code or data words it read."""
    read = {name for name, _, ins in code if ins} | {name for name, _, found in words if found}
    return len(names), sum(1 for name in names if name in read)


def shortfall(given, judged):
    """1 when a check judged nothing or fewer items than it was given, else 0: a count of zero is never a pass."""
    return 1 if given == 0 or judged < given else 0


def reader_lines(table, found):
    """'row<TAB>unit,unit' per data table row from the scan alone, '-' for a row no unit reads."""
    return [f"{name}\t{','.join(sorted(found.get(name, {}))) or '-'}" for name, *_ in table]


def outside(text, lo, hi, rows):
    """outside.txt's references from outside the image as (refs, lines for ranges in no unit), refusing another header,
    a row of another shape, an address twice, or a range not inside the image [lo, hi)."""
    lines = text.splitlines()
    if not lines or lines[0] != OUTSIDE_HEADER:
        raise parity.Refused(f"outside.txt: the first line is not {OUTSIDE_HEADER!r}")
    refs, alone, seen = [], [], set()
    for n, line in enumerate(lines[1:], 2):
        found = OUTSIDE_ROW.match(line)
        if not found:
            raise parity.Refused(f"outside.txt line {n}: {line[:80]!r} is not address, size, what, source")
        a, size = int(found[1], 16), int(found[2], 16)
        if a in seen:
            raise parity.Refused(f"outside.txt line {n}: 0x{a:x} is listed twice")
        seen.add(a)
        if not (lo <= a and size and a + size <= hi):
            raise parity.Refused(f"outside.txt line {n}: 0x{a:x}+0x{size:x} is not inside the image")
        hits = [r for r in rows if r.address < a + size and a < r.address + r.span]
        refs += [Ref(r.unit, a, "outside", found[3]) for r in hits]
        if not hits:
            alone.append(f"OUTSIDE 0x{a:x} 0x{size:x} {found[3]}: no unit ({found[4]})")
    return refs, alone


def report(rows, refs, sections, alone, table, craw, missing):
    """The REF and UNIT lines per placed unit, the RAW, OUTSIDE, CRAW, READER and TOTAL lines; own words are counted
    apart from the raw references."""
    entries = {a: u for u, a in table.items()}
    mine = collections.defaultdict(list)
    for ref in sorted(refs, key=lambda r: (r.target, r.kind, r.source)):
        mine[ref.unit].append(ref)
    lines, totals, without, owned = [], collections.Counter(), collections.Counter(), 0
    for row in rows:
        found = mine[row.unit]
        raw = [ref for ref in found if ref.kind != "own"]
        lines += [f"REF {ref.unit} {ref.kind} 0x{ref.target:x} "
                  + (f"entry {entries[ref.target]}" if ref.target in entries else "inside") + f" from {ref.source}"
                  for ref in found]
        counts = collections.Counter(ref.kind for ref in raw)
        inside = sum(1 for ref in raw if ref.target not in entries)
        lines.append(f"UNIT {row.unit} {row.kind} 0x{row.address:x} 0x{row.span:x} raw {len(raw)}: "
                     + " ".join(f"{k} {counts[k]}" for k in CLASSES)
                     + f", inside {inside}, own {len(found) - len(raw)}")
        totals.update(counts)
        owned += len(found) - len(raw)
        without[row.kind] += not raw
    lines += [f"RAW {sec} vma 0x{a:x} lma 0x{lma:x} size 0x{n:x}" for sec, a, lma, n in sections] + alone
    lines += [f"CRAW {unit} 0x{a:x} {row} from {where}" for unit, a, row, where in craw]
    lines += [f"READER {row} {unit} from 0x{pc:x}" for row, unit, pc in missing]
    kinds = collections.Counter(row.kind for row in rows)
    lines.append(f"TOTAL units {len(rows)}, without raw references: "
                 + ", ".join(f"{k} {without[k]} of {kinds[k]}" for k in KINDS)
                 + "; references " + " ".join(f"{k} {totals[k]}" for k in CLASSES) + f"; own {owned}"
                 + f"; C raw {len(craw)}; readers missing {len(missing)}")
    return lines


def stock_tables(stock):
    """For stock's image: its data table's bytes and rows, its function table's unit addresses and the app's end."""
    lay = parity.layout(stock)
    data_lay = gen.LAYOUTS.get(hashlib.sha256(stock).hexdigest())
    if data_lay is None:
        raise parity.Refused("gen_standins.py has no layout for the stock image")
    data = parity.read(TOOL.with_name(data_lay.data))[0]
    table = parity.starts(parity.read(TOOL.with_name(lay.table))[0].decode(errors="replace"))
    return data, table_rows(data.decode(errors="replace")), table, data_lay.app[1]


def stock_listing(stock, scratch):
    """stock's image as llvm-objdump lists it, loaded at BASE, through two files in scratch."""
    stock_bin, stock_elf = pathlib.Path(scratch, "stock.bin"), pathlib.Path(scratch, "stock.elf")
    stock_bin.write_bytes(stock)
    parity.call("llvm-objcopy", "-I", "binary", "-O", "elf32-littleriscv", "--strip-all", "--change-section-address",
                f".data=0x{parity.BASE:x}", "--rename-section=.data=.text,alloc,load,contents,code", str(stock_bin),
                str(stock_elf))
    text = parity.call("llvm-objdump", "-d", "--triple=riscv32", parity.MATTR, str(stock_elf))
    parity.check_listing(text, parity.layout(stock).listing)
    return text


def readers(stock_path, out):
    """(reader_lines over stock's image, its shortfall, its JUDGED note), scratch files in out."""
    stock = parity.read(stock_path)[0]
    _, data_table, table, app_end = stock_tables(stock)
    try:
        with tempfile.TemporaryDirectory(prefix="census-", dir=out) as scratch:
            text = stock_listing(stock, scratch)
    except OSError as e:
        raise parity.Refused(f"scratch in {out}: {e.strerror}") from None
    ins, gp = stock_code(text, data_table)
    judged = len(data_table) if ins else 0
    note = f"JUDGED data rows {judged} of {len(data_table)} over {len(ins)} stock instructions"
    lines = reader_lines(data_table, stock_readers(ins, data_table, gp, table, app_end))
    return lines, shortfall(len(data_table), judged), note


def run(stock_path, out):
    elf, elf_time = parity.read(out / "mot.elf")
    link_map, map_time = parity.read(out / "mot.map")
    parity.check_link(elf_time, map_time)
    stock = parity.read(stock_path)[0]
    data, data_table, table, app_end = stock_tables(stock)
    placed = parity.read(out / "placement.tsv")[0]
    rows = placement(placed.decode(errors="replace"), table)
    listed = parity.read(OUTSIDE)[0]
    pinned = parity.read(DEFSYMS)[0]
    defsyms(pinned.decode(errors="replace"))
    units = c_units(rows)
    map_lines = link_map.decode(errors="replace").splitlines()
    names = linked_objects(map_lines)
    try:
        with tempfile.TemporaryDirectory(prefix="census-", dir=out) as scratch:
            ours = pathlib.Path(scratch, "ours.elf")
            ours.write_bytes(elf)
            text = parity.call("llvm-objdump", "-d", "--triple=riscv32", parity.MATTR, str(ours))
            stock_text = stock_listing(stock, scratch)
            code, words, objects_sum = read_objects(names, out, scratch, elf_time)
    except OSError as e:
        raise parity.Refused(f"scratch in {out}: {e.strerror}") from None
    chunks = parity.segments(elf)
    flash = [a + len(d) for a, d in chunks if a < parity.RAM]
    if not flash:
        raise parity.Refused("mot.elf loads nothing below RAM")
    starts = [r.address for r in rows]
    sections = raw_sections(map_lines, parity.reader(chunks))
    ins = parity.insns(text, 0, parity.JUMP)
    refs = code_refs(ins, rows, starts)
    refs += data_refs(sections, parity.reader(chunks), rows, starts, data_table)
    stock_ins, stock_gp_value = stock_code(stock_text, data_table)
    bss = stock_bss(stock_ins, stock_gp_value)
    domain = c_domain(data_table, bss)
    found = c_refs(code, domain, global_pointer(map_lines)) + c_data_refs(words, domain)
    craw, known, stale = known_craw(found, KNOWN_CRAW)
    missing = missing_readers(data_table, stock_readers(stock_ins, data_table, stock_gp_value, table, app_end))
    near, alone = outside(listed.decode(errors="replace"), parity.BASE, max(flash), rows)
    sums = (hashlib.sha256(b).hexdigest()[:16] for b in (elf, link_map, stock, placed, listed, pinned, data))
    stamp = "census elf {} map {} stock {} placement {} outside {} defsyms {} data {}".format(*sums)
    stamp += f" objects {objects_sum} llvm-objdump {parity.version()}"
    c_given, c_judged = judged_units(code, units)
    o_given, o_judged = judged_objects(code, words, names)
    r_given = sum(1 for r in data_table if r[3] != "C")
    r_judged = r_given if stock_ins else 0
    lines = [stamp] + report(rows, refs + near, sections, alone, table, craw, missing)
    lines[-1:-1] = known + stale
    lines.insert(-1, f"JUDGED C units {c_judged} of {c_given}; objects {o_judged} of {o_given}; data rows {r_judged} "
                     f"of {r_given} over {len(stock_ins)} stock instructions; stock .bss 0x{bss[0]:x}-0x{bss[1]:x}")
    bad = shortfall(c_given, c_judged) + shortfall(o_given, o_judged) + shortfall(r_given, r_judged)
    return lines, len(craw) + len(missing) + len(stale) + bad


def main(argv):
    mode = argv[1:2] == ["--readers"]
    if len(argv) != (4 if mode else 3):
        print("usage: census.py [--readers] <stock image> <build out dir>", file=sys.stderr)
        return 2
    try:
        if mode:
            lines, bad, note = readers(pathlib.Path(argv[2]), pathlib.Path(argv[3]))
            print(note, file=sys.stderr)
        else:
            lines, bad = run(pathlib.Path(argv[1]), pathlib.Path(argv[2]))
    except parity.Refused as e:
        print(f"REFUSED: {e}")
        return 2
    print("\n".join(lines))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
