"""Compare the motor app's data objects with stock's and check their states (firmware/motor/README.md, "Build and compare"): per data
table row, a C row's bytes where placement.tsv links it, a live or provided row's and any other app.o holds bytes of
at its stock address, against stock's at the row's address (.data's through each load address); the rest are counted
by state. A STOCK line per app.o section with bytes but user1's all-zero slot. usage: python3 -I -B
firmware/motor/data_check.py <stock image> <build out with mot.bin, mot.map, placement.tsv>; exit 0 every object equal,
every rule kept, no STOCK line and every row of a non-empty table judged (compared or counted), 1 not, 2 refused."""
import hashlib
import importlib.util
import pathlib
import re
import sys

PLACEMENT = pathlib.Path(__file__).with_name("placement.py")
LOAD = re.compile(r"^\.data\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+load address (0x[0-9a-f]+)$")
KINDS = ("standin", "C", "group", "relocated", "data", "grown")
# The states whose rows, when app.o holds no bytes of them, are counted by their state rather than compared.
COUNTED_STATES = ("dead", "unread", "alignment")
ZERO_SLOT = ".srodata.user1_standin"
# The toolchain's .bss and .sbss input sections are NOBITS: mot.map gives them a size, the image no bytes.
NO_BYTES = (".bss", ".sbss")


class Refused(Exception):
    """An input this check does not compare, and why."""


def placement():
    """placement.py, whose reader, generator and data table this check shares; python3 -I leaves its directory off the
    path."""
    spec = importlib.util.spec_from_file_location("placement", PLACEMENT)
    if spec is None or spec.loader is None:
        raise ImportError(f"{PLACEMENT} is not a module")
    module = importlib.util.module_from_spec(spec)
    # Importing would leave __pycache__ beside placement.py, in the source tree.
    sys.dont_write_bytecode = True
    spec.loader.exec_module(module)
    return module


def data_load(text, vma):
    """(size, load address) of the .data output section mot.map lays out once, at vma."""
    found = [m for m in map(LOAD.match, text.splitlines()) if m]
    if len(found) != 1:
        raise Refused(f"mot.map lays out .data {len(found)} times, not once")
    address, size, lma = (int(g, 16) for g in found[0].groups())
    if address != vma:
        raise Refused(f"mot.map: our .data runs at {address:#x}, not {vma:#x}")
    return size, lma


def at(image, base, lma, vma, address, size):
    """The bytes an image holds for size bytes at address: flash below vma where it sits, .data's from lma."""
    start = address - base if address < vma else lma + address - vma - base
    return image[start:start + size] if start >= 0 else b""


def ours_at(ours, base, our_data, vma, address, size):
    """Our image's bytes for size bytes at address, .data's from our load address and cut at our .data's end."""
    our_lma, our_end = our_data
    mine = at(ours, base, our_lma, vma, address, size)
    return mine[:max(our_end - address, 0)] if address >= vma else mine


def objects(rows, stock, stock_lma, ours, our_data, base, vma, links):
    """A DATA line per row and the number that differ: our bytes at the address links gives it (its stock address
    when none), .data's cut at our .data's end, against stock's at its stock address, which must hold the whole
    object."""
    lines, bad = [], 0
    for name, address, size, _, _ in rows:
        theirs = at(stock, base, stock_lma, vma, address, size)
        if len(theirs) != size:
            raise Refused(f"{name}: stock's image holds no {size:#x} bytes at {address:#x}")
        here = links.get(name, address)
        mine = ours_at(ours, base, our_data, vma, here, size)
        moved = f" linked 0x{here:x}" if here != address else ""
        off = next((i for i, (a, b) in enumerate(zip(mine, theirs)) if a != b), len(mine))
        if off == size:
            lines.append(f"DATA  EQUAL {name} 0x{address:x} {size:#x}{moved}")
            continue
        bad += 1
        what = f"ours 0x{mine[off]:02x} stock 0x{theirs[off]:02x}" if off < len(mine) else "ours ends"
        lines.append(f"DATA  DIFF  {name} 0x{address:x} {size:#x}{moved} at +0x{off:x} {what}")
    return lines, bad


def links(rows, place):
    """{object: the address placement.tsv's data line links it to} per C row; a C row placed not once, or over
    another span than its size, is refused."""
    found = {}
    for fields in (line.split("\t") for line in place.splitlines()[1:]):
        if fields[6] == "data" and fields[0] == fields[1]:
            found.setdefault(fields[0], []).append((int(fields[2], 16), int(fields[3], 16)))
    linked = {}
    for name, _, size, state, _ in rows:
        if state != "C":
            continue
        placed = found.get(name, [])
        if len(placed) != 1:
            raise Refused(f"{name}: placement.tsv places it {len(placed)} times, not once")
        if placed[0][1] != size:
            raise Refused(f"{name}: placement.tsv places it over {placed[0][1]:#x} bytes, its size {size:#x}")
        linked[name] = placed[0][0]
    return linked


def app_sections(sections, mine):
    """The STOCK and ZERO lines and the (start, end) of each STOCK section, over mot.map's input sections: app.o's with
    bytes, ZERO for user1's slot when mine(start, size), our bytes there, are its size in zeros, else STOCK."""
    stock, zero, spans = [], [], []
    for _, section, start, size, obj in sections:
        if obj != "app.o" or not size or section.startswith(NO_BYTES):
            continue
        data = mine(start, size)
        if section == ZERO_SLOT and len(data) == size and not any(data):
            zero.append(f"ZERO  app.o({section}) 0x{start:x} {size:#x}")
            continue
        stock.append(f"STOCK app.o({section}) 0x{start:x} {size:#x}")
        spans.append((start, start + size))
    return stock, zero, spans


def compared(rows, spans):
    """The rows this check compares: C rows, live ones (a stand-in reads them at their stock address), provided ones,
    and any other that starts in a span of app.o's stock bytes; the rest are counted by their state."""
    return [row for row in rows if row[3] in ("C", "live", "provided") or any(lo <= row[1] < hi for lo, hi in spans)]


def raw_ranges(lay, vma):
    """The ranges of stock's bytes the stand-ins include (all of lay's but the app's code), .data's at the address they
    run at rather than the one start-up copies them from."""
    ranges = []
    for key, (lo, hi) in lay.ranges.items():
        if key != "app_text":
            shift = 0 if lo < lay.data_lma else vma - lay.data_lma
            ranges.append((lo + shift, hi + shift))
    return ranges


def standin_units(text, header):
    """The units placement.tsv places as stand-ins; a table without placement.py's header or with a row of another
    shape is refused."""
    lines = text.splitlines()
    if not lines or lines[0] != header:
        raise Refused(f"placement.tsv: the first line is not {header!r}")
    width, units = header.count("\t") + 1, set()
    for n, line in enumerate(lines[1:], 2):
        fields = line.split("\t")
        if len(fields) != width or fields[6] not in KINDS:
            raise Refused(f"placement.tsv line {n}: {line[:80]!r} is not a placement row")
        if fields[6] == "standin":
            units.add(fields[0])
    return units


def broken(row, inside, units, standins, theirs):
    """Why a row breaks its state's rule, or None; inside: it starts in a raw range; theirs(address, size): stock's
    bytes."""
    _, address, size, state, readers = row
    unknown = [unit for unit in readers if unit not in units]
    if unknown:
        return f"{unknown[0]} is no unit of the variant's table"
    if not inside and state != "C":
        return "outside the raw ranges and not C"
    stand = any(unit in standins for unit in readers)
    if state == "live" and not stand:
        return "no reader is a stand-in"
    if state == "dead" and (stand or not readers):
        return "a reader is a stand-in" if stand else "names no reader"
    if state in ("C", "unread", "alignment") and readers:
        return "names readers"
    if state == "provided" and stand:
        return "its provider is a stand-in"
    if state == "alignment" and any(theirs(address, size)):
        return "stock's bytes are not all zero"
    return None


def states(rows, ranges, units, standins, theirs):
    """A STATE line per broken rule: the rows tile each raw range and are C outside them; a live row has a stand-in
    reader, a dead one readers all C, a provided one a provider in C; C, unread and alignment rows name none; alignment
    is zero bytes in stock's."""
    lines = []
    for lo, hi in ranges:
        end = lo
        for name, address, size, _, _ in (row for row in rows if lo <= row[1] < hi):
            if address != end:
                lines.append(f"STATE FAIL  {name} 0x{address:x}: no row holds 0x{end:x} to 0x{address:x}")
            end = address + size
        if end != hi:
            lines.append(f"STATE FAIL  range 0x{lo:x}-0x{hi:x}: its rows end at 0x{end:x}")
    for row in rows:
        why = broken(row, any(lo <= row[1] < hi for lo, hi in ranges), units, standins, theirs)
        if why:
            lines.append(f"STATE FAIL  {row[0]} 0x{row[1]:x} {row[3]}: {why}")
    return lines


def provider_sizes(rows, place):
    """A STATE line per unit whose provided rows placement.tsv does not place as one .rodata of exactly their size."""
    total = {}
    for name, _, size, state, readers in rows:
        if state == "provided":
            first, n = total.get(readers[0], (name, 0))
            total[readers[0]] = (first, n + size)
    placed = {(f[0], f[1]): int(f[4], 16) for f in (line.split("\t") for line in place.splitlines()[1:])
              if f[6:7] == ["data"]}
    lines = []
    for unit, (first, n) in total.items():
        size = placed.get((first, unit))
        if size is None:
            lines.append(f"STATE FAIL  {first} {unit}.o(.rodata): placement.tsv places it nowhere")
        elif size != n:
            lines.append(f"STATE FAIL  {first} {unit}.o(.rodata): {size:#x} bytes, its rows {n:#x}")
    return lines


def tally(rows, order, failed):
    """The STATES line: per state in order its rows and bytes, then the number of broken rules."""
    count = {state: [0, 0] for state in order}
    for _, _, size, state, _ in rows:
        count[state][0] += 1
        count[state][1] += size
    return "STATES " + " ".join(f"{state} {n} rows {size} B" for state, (n, size) in count.items()) + f" FAIL {failed}"


def shortfall(given, judged):
    """1 when the check compared no row or fewer rows than its table gives, else 0: a count of zero is never a pass."""
    return 1 if given == 0 or judged < given else 0


def run(tool, stock_path, out):
    gen = tool.generator()
    stock = tool.read(stock_path)
    lay = gen.LAYOUTS.get(hashlib.sha256(stock).hexdigest())
    if lay is None:
        raise Refused(f"{stock_path} is neither mot_023's nor mot_022's image of 1.1.7.0")
    rows = tool.data_table(tool.read(tool.GENERATOR.with_name(lay.data)).decode(errors="replace"))
    table = tool.read(tool.GENERATOR.with_name(lay.table)).decode(errors="replace")
    units = {row.name for row in gen.units(table, lay)}
    link_map, ours, place = (tool.read(out / name) for name in ("mot.map", "mot.bin", "placement.tsv"))
    text = link_map.decode(errors="replace")
    size, lma = data_load(text, gen.DATA_VMA)
    sums = (hashlib.sha256(x).hexdigest()[:16] for x in (ours, link_map, place, stock))
    lines = ["bin {} map {} placement {} stock {} table {}".format(*sums, lay.data)]
    placed = place.decode(errors="replace")
    standins, our_data = standin_units(placed, tool.HEADER), (lma, gen.DATA_VMA + size)
    stock_lines, zero_lines, spans = app_sections(
        tool.inputs(text.splitlines()), lambda address, n: ours_at(ours, gen.BASE, our_data, gen.DATA_VMA, address, n))
    checked = compared(rows, spans)
    found, bad = objects(checked, stock, lay.data_lma, ours, our_data, gen.BASE, gen.DATA_VMA, links(rows, placed))
    failed = states(rows, raw_ranges(lay, gen.DATA_VMA), units, standins,
                    lambda address, n: at(stock, gen.BASE, lay.data_lma, gen.DATA_VMA, address, n))
    failed += provider_sizes(rows, placed)
    kept = set(checked)
    given, counted = len(rows), sum(1 for row in rows if row not in kept and row[3] in COUNTED_STATES)
    judged = len(found) + counted
    lines += found + stock_lines + zero_lines + failed + [
        f"COUNTED {counted} rows by their state, app.o holding no bytes of them",
        f"APP.O sections with bytes {len(stock_lines) + len(zero_lines)}: STOCK {len(stock_lines)}, ZERO "
        f"{len(zero_lines)}", f"JUDGED {given} rows given, {judged} judged", tally(rows, tool.STATES, len(failed)),
        f"TOTAL objects {given} bytes {sum(row[2] for row in rows)} DIFF {bad}"]
    return lines, bad + len(failed) + len(stock_lines) + shortfall(given, judged)


def main(argv):
    if len(argv) != 3:
        print("usage: data_check.py <stock image> <build out dir>", file=sys.stderr)
        return 2
    try:
        tool = placement()
    except (ImportError, OSError) as e:
        print(f"REFUSED: {e}")
        return 2
    try:
        lines, bad = run(tool, pathlib.Path(argv[1]), pathlib.Path(argv[2]))
    except (Refused, tool.Refused, ValueError) as e:
        print(f"REFUSED: {e}")
        return 2
    print("\n".join(lines))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
