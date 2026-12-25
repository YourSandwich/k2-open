"""Write placement.tsv, the one table of where each object of a motor build sits: its unit's or data object's stock
address and span, the linked size and the fill up to the next (firmware/README.md); parity.py reads it.
usage: python3 -I firmware/motor/placement.py <staged tree> <build out dir>, after build.sh's link. Exit 0 written; 2
refused: no layout, an object off its stock address or over its span unless relocate_v2.tsv grows it over moved units, a
unit not linked in the app (or after stock's read-only data if moved), an object no unit placed, a C data object named
not once or in RAM off stock, a provided .rodata off its rows, mot.ld's '*(.rodata)' bytes, relocate_v2.tsv refused."""
import bisect
import hashlib
import importlib.util
import os
import pathlib
import re
import stat
import sys

HEADER = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant"
MAX_FILE = 16 << 20
GENERATOR = pathlib.Path(__file__).with_name("gen_standins.py")
SECTION = re.compile(r"^ \.text\S*\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)$")
NAME = re.compile(r"^ \.text\S*$")
WRAPPED = re.compile(r"^\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)$")
DATA_HEADER = "object\taddress\tsize\tstate\treaders"
STATES = ("C", "live", "dead", "unread", "alignment", "provided")
DATA_ROW = re.compile(r"^([A-Za-z_]\w*)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t(" + "|".join(STATES)
                      + r")\t(-|[A-Za-z_]\w*(?:,[A-Za-z_]\w*)*)$")
INPUT = re.compile(r"^ \.\S+\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+\S+$")
INPUT_NAME = re.compile(r"^ \.\S+$")
INPUT_AT = re.compile(r"^ (\.\S+)\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)$")
SYMBOL = re.compile(r"^\s+(0x[0-9a-f]+)\s+([A-Za-z_.$][\w.$]*)$")
CATCH_ALL = " *(.rodata)"
# What ends a script statement's block in mot.map: a blank line, an output section, or the next statement's echo.
BLOCK_END = re.compile(r"^$|^\S|^ (?!\*fill\*)[^ .]")


class Refused(Exception):
    """An input this tool does not place, and why."""


def generator():
    """gen_standins.py, whose tables and groups this check shares; python3 -I leaves its directory off the path."""
    spec = importlib.util.spec_from_file_location("gen_standins", GENERATOR)
    if spec is None or spec.loader is None:
        raise Refused(f"{GENERATOR} is not a module")
    module = importlib.util.module_from_spec(spec)
    # Importing would leave __pycache__ beside the generator, in the source tree build.sh runs this tool from.
    sys.dont_write_bytecode = True
    spec.loader.exec_module(module)
    return module


def read(path):
    """A regular file's bytes, at most MAX_FILE; a FIFO or other special file is refused unread."""
    try:
        with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK), "rb") as f:
            if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
                raise Refused(f"{path} is not a regular file")
            data = f.read(MAX_FILE + 1)
    except OSError as e:
        raise Refused(f"{path}: {e.strerror}") from None
    if len(data) > MAX_FILE:
        raise Refused(f"{path} is over {MAX_FILE} bytes")
    return data


def linked(text, lo, hi):
    """{object: (start, end)} over the non-empty .text input sections mot.map links in [lo, hi); ld puts a long
    section name's address, size and object on the next line."""
    found = {}
    lines = text.splitlines()
    for line, after in zip(lines, lines[1:] + [""]):
        m = SECTION.match(line) or (NAME.match(line) and WRAPPED.match(after))
        if not m:
            continue
        start, size = int(m[1], 16), int(m[2], 16)
        if size and lo <= start < hi:
            a, b = found.get(m[3], (start, start + size))
            found[m[3]] = (min(a, start), max(b, start + size))
    return found


def table(places, found, src, variant, grow, rows, away):
    """placement.tsv's lines: per placed object its unit, label, address, span, linked size, fill, kind (standin, C,
    group, or grown: over its span onto moved rows, away, only) and its C file's sha256."""
    extra = sorted(set(found) - {f"{p.name}.o" for p in places})
    if extra:
        raise Refused(f"{extra[0]}: linked in the app, but no unit placed there")
    lines = [HEADER]
    for p in places:
        obj = f"{p.name}.o"
        if obj not in found:
            raise Refused(f"{p.name}: mot.map links no .text of {obj} in the app")
        start, end = found[obj]
        if start != p.address:
            raise Refused(f"{p.name}: linked at {start:#x}, its stock address is {p.address:#x}")
        if p.name in grow:
            if end - start <= p.span:
                raise Refused(f"{p.name}: relocate_v2.tsv grows it, but {end - start:#x} bytes are not over its span "
                              f"{p.span:#x}")
            kept = [row.name for row in rows if p.address + p.span <= row.address < end and row.name not in away]
            if kept:
                raise Refused(f"{p.name}: grown over {kept[0]}'s stock start, which relocate_v2.tsv does not move")
        elif end - start > p.span:
            raise Refused(f"{p.name}: {end - start:#x} bytes, over its span {p.span:#x}")
        c = src / f"{p.name}.c"
        kind = "grown" if p.name in grow else "group" if len(p.units) > 1 else "C" if c.is_file() else "standin"
        source = hashlib.sha256(read(c)).hexdigest() if kind != "standin" else "-"
        fill = 0 if kind == "grown" else p.span - (end - start)
        lines.append(f"{p.name}\t{p.label}\t{p.address:#07x}\t{p.span:#x}\t{end - start:#x}\t"
                     f"{fill:#x}\t{kind}\t{source}\t{variant}")
    return lines


def relocated(moves, text, lay, src, variant, cover):
    """placement.tsv's lines of the units relocate_v2.tsv moves, each linked after stock's read-only data: its linked
    address, its stock span, its linked size and as fill its span less what a grown object's code covers, cover's
    (start, end) ranges (zero bytes at the end of its stock slot)."""
    # The window's floor is stock's read-only end, which the image no longer holds: a unit linked below it is refused.
    after = linked(text, lay.ranges["app_ro_b"][1], 1 << 32)
    lines = []
    for row in moves:
        obj = f"{row.name}.o"
        if obj not in after:
            raise Refused(f"{row.name}: relocate_v2.tsv moves it, but mot.map links no .text of {obj} after stock's "
                          f"read-only data")
        start, end = after[obj]
        source = hashlib.sha256(read(src / f"{row.name}.c")).hexdigest()
        covered = max((min(hi, row.address + row.size) - row.address for lo, hi in cover if lo < row.address < hi),
                      default=0)
        lines.append(f"{row.name}\t{row.label}\t{start:#07x}\t{row.size:#x}\t{end - start:#x}\t"
                     f"{row.size - covered:#x}\trelocated\t{source}\t{variant}")
    return lines


def data_table(text):
    """(object, address, size, state, readers) of each data table row in address order, readers a tuple of unit names;
    a row of another shape, a repeated or empty object, or one that starts inside the one before is refused."""
    lines = text.splitlines()
    if not lines or lines[0] != DATA_HEADER:
        raise Refused(f"data table: the first line is not {DATA_HEADER!r}")
    rows, seen, end = [], set(), 0
    for n, line in enumerate(lines[1:], 2):
        m = DATA_ROW.match(line)
        if not m:
            raise Refused(f"data table line {n}: {line[:80]!r} is not object, address, size, state, readers")
        address, size = int(m[2], 16), int(m[3], 16)
        if m[1] in seen or not size or address < end:
            raise Refused(f"data table line {n}: {m[1]} is repeated, empty or starts inside the object before")
        seen.add(m[1])
        end = address + size
        readers = tuple(m[5].split(",")) if m[5] != "-" else ()
        if m[4] == "provided" and len(readers) != 1:
            raise Refused(f"data table line {n}: {m[1]} is provided, but names {len(readers)} units, not one")
        rows.append((m[1], address, size, m[4], readers))
    return rows


def inputs(lines):
    """(line number, section, start, size, object) of each input section mot.map lists; ld puts a long section name's
    address, size and object on the next line."""
    found = []
    for k, (line, after) in enumerate(zip(lines, lines[1:] + [""])):
        m = INPUT_AT.match(line)
        if m:
            found.append((k, m[1], int(m[2], 16), int(m[3], 16), m[4]))
            continue
        w = INPUT_NAME.match(line) and WRAPPED.match(after)
        if w:
            found.append((k, line.strip(), int(w[1], 16), int(w[2], 16), w[3]))
    return found


def catch_all(lines, sections):
    """Refused when an input section with bytes sits in mot.ld's '*(.rodata)' block, named by its object: stock's
    read-only data follows that block, so those bytes would move every stock row off its address."""
    echoes = [k for k, line in enumerate(lines) if line == CATCH_ALL]
    if len(echoes) != 1:
        raise Refused(f"mot.map lists '{CATCH_ALL.strip()}' {len(echoes)} times, not once")
    top = echoes[0]
    end = next((k for k in range(top + 1, len(lines)) if BLOCK_END.match(lines[k])), len(lines))
    for k, section, start, size, obj in sections:
        if top < k < end and size:
            raise Refused(f"{obj}: {size:#x} bytes of {section} at {start:#x} in mot.ld's '{CATCH_ALL.strip()}'")


def provided(objects, sections, variant):
    """placement.tsv's line per unit whose object's .rodata provides 'provided' data table rows: those rows follow one
    another and mot.map links that .rodata once, at the first of them, no longer than their total."""
    rows = {}
    for name, address, size, state, readers in objects:
        if state == "provided":
            rows.setdefault(readers[0], []).append((name, address, size))
    lines = []
    for unit, own in rows.items():
        first = end = own[0][1]
        for name, address, size in own:
            if address != end:
                raise Refused(f"{name}: {unit}'s provided rows do not follow one another at {end:#x}")
            end = address + size
        found = [(start, n) for _, section, start, n, obj in sections
                 if section == ".rodata" and obj == f"{unit}.o" and n]
        if len(found) != 1:
            raise Refused(f"{unit}.o(.rodata): mot.map links it {len(found)} times, not once")
        (start, n), span = found[0], end - first
        if start != first:
            raise Refused(f"{unit}.o(.rodata): linked at {start:#x}, its rows start at {first:#x}")
        if n > span:
            raise Refused(f"{unit}.o(.rodata): {n:#x} bytes, over its rows' {span:#x}")
        lines.append(f"{own[0][0]}\t{unit}\t{first:#07x}\t{span:#x}\t{n:#x}\t{span - n:#x}\tdata\t-\t{variant}")
    return lines


def symbols(text):
    """{symbol: its addresses} and the sorted addresses where mot.map puts a symbol or starts or ends an input section;
    ld puts a long section name's address, size and object on the next line."""
    names, edges = {}, set()
    lines = text.splitlines()
    for line, after in zip(lines, lines[1:] + [""]):
        s = SYMBOL.match(line)
        if s:
            names.setdefault(s[2], set()).add(int(s[1], 16))
            edges.add(int(s[1], 16))
        m = INPUT.match(line) or (INPUT_NAME.match(line) and WRAPPED.match(after))
        if m:
            start = int(m[1], 16)
            edges.update((start, start + int(m[2], 16)))
    return names, sorted(edges)


def data_rows(objects, names, edges, variant, ram):
    """placement.tsv's lines for the data table's C objects (stock's bytes have no symbol): each named by mot.map at one
    address, where it is placed (a RAM one at its stock address: RAM keeps stock's layout), and linked up to the next
    edge no further than its span; ram: the address RAM starts at."""
    lines = []
    for name, address, span, state, _ in objects:
        if state != "C":
            continue
        at = sorted(names.get(name, ()))
        if len(at) != 1:
            raise Refused(f"{name}: mot.map names it at {len(at)} addresses, not one")
        if address >= ram and at[0] != address:
            raise Refused(f"{name}: linked at {at[0]:#x}, its stock address in RAM is {address:#x}")
        k = bisect.bisect_right(edges, at[0])
        if k == len(edges):
            raise Refused(f"{name}: mot.map ends nothing after it")
        size = edges[k] - at[0]
        if size > span:
            raise Refused(f"{name}: {size:#x} bytes, over its span {span:#x}")
        lines.append(f"{name}\t{name}\t{at[0]:#07x}\t{span:#x}\t{size:#x}\t{span - size:#x}\tdata\t-\t{variant}")
    return lines


def main(argv):
    if len(argv) != 3:
        print("usage: placement.py <staged tree> <build out dir>", file=sys.stderr)
        return 2
    try:
        tree, out = pathlib.Path(argv[1]), pathlib.Path(argv[2])
        gen = generator()
        variant = read(tree / "variant.txt").decode(errors="replace").strip()
        lays = [lay for lay in gen.LAYOUTS.values() if lay.variant == variant]
        if len(lays) != 1:
            raise Refused(f"variant.txt names {variant[:8]!r}, no layout of gen_standins.py")
        lay = lays[0]
        rows = gen.units(read(GENERATOR.with_name(lay.table)).decode(), lay)
        text = read(out / "mot.map").decode(errors="replace")
        src, found = tree / "src", linked(text, *lay.app)
        acting = gen.plan(rows, src, variant)
        places, grow = gen.placed(rows, src, acting.moved), acting.grown
        moves = [row for row in rows if row.name in acting.moved]
        lines = table(places, found, src, variant, grow, rows, set(acting.moved))
        lines += relocated(moves, text, lay, src, variant, [found[f"{name}.o"] for name in sorted(grow)])
        objects = data_table(read(GENERATOR.with_name(lay.data)).decode(errors="replace"))
        listed = text.splitlines()
        sections = inputs(listed)
        catch_all(listed, sections)
        own = provided(objects, sections, variant)
        lines += data_rows(objects, *symbols(text), variant, gen.DATA_VMA) + own
        (out / "placement.tsv").write_text("".join(f"{line}\n" for line in lines))
    except (Refused, OSError, ValueError) as e:
        print(f"placement: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
