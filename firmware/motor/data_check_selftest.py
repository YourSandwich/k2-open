"""Self-test for data_check.py: objects read at each image's addresses and a C row's at its linked one, changed and
short bytes named, links, app.o's sections and the zero slot, the rows compared, each state rule broken by one row,
the real check of each image against itself (app.o holding none of stock's bytes, and holding them), a live row named
once its stand-in is C, a short count exiting 1, no bytecode, each mutant failing; JUDGED: cases, mutants, own mutants.
usage: python3 firmware/motor/data_check_selftest.py <mot_023 image> <mot_022 image>; exit 0 pass, 1 fail, 2 bad input.
"""
import contextlib
import hashlib
import importlib.util
import io
import pathlib
import shutil
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("data_check.py")
SHARED = ("placement.py", "gen_standins.py", "data.tsv", "data_022.tsv", "functions.tsv", "functions_022.tsv")
BASE, VMA = 0x3000, 0x20000000
SHA_023 = "92ff31301827406519ccad899125aa7895eeaefef240713b5543011bb7675826"
# Per stock image: the flash address its start-up copies .data from, sin_lut's address, its data table, and the line
# for a live row of fn_0e8fe's once that unit is no stand-in.
IMAGES = {SHA_023: (0x1CB7C, 0x1A388, "data.tsv", "STATE FAIL  const_19c60 0x19c60 live: no reader is a stand-in"),
          "67b364a627c1609727a8add8237ed8e602326997af1866b34f88c7412198b3f7": (
              0x1CB8C, 0x1A3B4, "data_022.tsv", "STATE FAIL  const_19ca0 0x19ca0 live: no reader is a stand-in")}
STOCK = bytes(range(0x40))
STOCK_LMA, OUR_LMA = 0x3020, 0x3030
ROWS = [("ro", 0x3008, 4, "C", ()), ("da", VMA + 4, 4, "C", ())]
OURS = bytes(8) + STOCK[8:12] + bytes(0x28) + STOCK[0x24:0x28] + bytes(8)
EQUAL = ["DATA  EQUAL ro 0x3008 0x4", "DATA  EQUAL da 0x20000004 0x4"]
LOAD = ".data           0x0000000020000000     0x2b30 load address 0x000000000001dbb4"
PLACE_HEADER = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant"
# ro's stock bytes linked 8 bytes above its stock address, zeros at it.
MOVED = bytes(0x10) + STOCK[8:12]
LINK_ROWS = [("ro", 0x3008, 4, "C", ()), ("dd", 0x300C, 4, "dead", ("fb",)), ("da", VMA + 4, 4, "C", ())]
LINK_PLACE = (PLACE_HEADER + "\nro\tro\t0x03010\t0x4\t0x4\t0x0\tdata\t-\t23\n"
              "da\tda\t0x20000004\t0x4\t0x4\t0x0\tdata\t-\t23\np1\tfn_b\t0x19a7c\t0x4\t0x4\t0x0\tdata\t-\t23\n")
SECTIONS = [(0, ".rodata.app_standin_b", 0x3000, 8, "app.o"), (1, ".sbss.x", VMA, 4, "app.o"),
            (2, ".bss.y", VMA + 4, 4, "app.o"), (3, ".rodata", 0x3010, 4, "fn_a.o"),
            (4, ".rodata.z", 0x3014, 0, "app.o")]
SLOT = [(0, ".srodata.user1_standin", VMA + 0x10, 0x10, "app.o")]
CMP_ROWS = [("c", 0x3000, 4, "C", ()), ("p", 0x3004, 4, "provided", ("fb",)), ("in", 0x3008, 4, "dead", ("fb",)),
            ("lv", 0x3014, 2, "live", ("fa",)), ("out", 0x300C, 4, "dead", ("fb",)),
            ("pad", 0x3010, 2, "alignment", ())]
PLACE = (f"{PLACE_HEADER}\nfn_a\tf_a\t0x037f2\t0x4\t0x4\t0x0\tstandin\t-\t23\nfn_b\tf_b\t0x037f6\t0x4\t0x4\t0x0\tC\t"
         f"{'0' * 64}\t23\nobj\tobj\t0x19a7c\t0x4\t0x4\t0x0\tdata\t-\t23\n")
# A unit src/relocate_v2.tsv moves is C, linked after stock's read-only data: placed, never a stand-in reader.
PLACE_MOVED = f"fn_c\tf_c\t0x1dbb2\t0x6\t0x4\t0x6\trelocated\t{'0' * 64}\t23\n"
# A unit src/relocate_v2.tsv grows is C at its stock address, over its span: placed, never a stand-in reader.
PLACE_GROWN = f"fn_d\tf_d\t0x037fa\t0x4\t0x6\t0x0\tgrown\t{'0' * 64}\t23\n"
PROV_ROWS = [("p1", 0x19A7C, 4, "provided", ("fn_b",)), ("p2", 0x19A80, 0x10, "provided", ("fn_b",)),
             ("ro", 0x19A90, 4, "C", ())]
PROV_PLACE = "p1\tfn_b\t0x19a7c\t0x14\t{size}\t0x0\tdata\t-\t23\n"
RANGES = [(BASE, BASE + 0x10)]
UNITS, STANDINS = {"fa", "fb"}, {"fa"}
ZEROS = bytes(2) + bytes(range(2, 0x10))
STATE_ROWS = [("pad", BASE, 2, "alignment", ()), ("lv", 0x3002, 6, "live", ("fa", "fb")),
              ("dd", 0x3008, 4, "dead", ("fb",)), ("un", 0x300C, 4, "unread", ()), ("cc", VMA, 8, "C", ())]
STATE_ORDER = ("C", "live", "dead", "unread", "alignment")
TALLY = "STATES C 1 rows 8 B live 1 rows 6 B dead 1 rows 4 B unread 1 rows 4 B alignment 1 rows 2 B FAIL 0"
RAW_023 = [(0x19A7C, 0x19A80), (0x19A80, 0x1C5FC), (0x20002AF8, 0x20002AFC), (0x20002B20, 0x20002B30)]
MUTANTS = {
    "start guard": ('if start >= 0 else b""', 'if True else b""', "below base"),
    "flash at": ("start = address - base if", "start = address - base + 1 if", "equal"),
    "load at": ("else lma + address - vma - base", "else address - vma - base", "equal"),
    "our lma": ("mine = at(ours, base, our_lma,", "mine = at(ours, base, stock_lma,", "equal"),
    "data cut": ("mine[:max(our_end - address, 0)] if address >= vma else mine", "mine", "data end"),
    "linked": ("here = links.get(name, address)", "here = address", "linked"),
    "linked line": ('f" linked 0x{here:x}" if here != address else ""', '""', "linked"),
    "links once": ("if len(placed) != 1:", "if not placed:", "links"),
    "links size": ("if placed[0][1] != size:", "if False:", "links"),
    "links C": ('        if state != "C":\n            continue\n', "", "links"),
    "stock rule": ('        stock.append(f"STOCK app.o({section}) 0x{start:x} {size:#x}")\n', "", "app sections"),
    "no bytes": ("section.startswith(NO_BYTES)", "False", "app sections"),
    "app.o only": ('obj != "app.o" or ', "", "app sections"),
    "empty": ("or not size or", "or", "app sections"),
    "zero check": (" and not any(data)", "", "zero slot"),
    "zero size": ("len(data) == size and ", "", "zero slot"),
    "compare dead": ('row[3] in ("C", "live", "provided") or any(', "True or any(", "compared"),
    "compare span": ("any(lo <= row[1] < hi for lo, hi in spans)", "False", "compared"),
    "compare provided": ('"live", "provided")', '"live")', "compared"),
    "compare live": ('("C", "live",', '("C",', "compared"),
    "counted wired": ("judged = len(found) + counted", "judged = len(found)", "real"),
    "counted states": ("row not in kept and row[3] in COUNTED_STATES)", "row not in kept)", "uncounted"),
    "counted compared": ("row not in kept and ", "", "today"),
    "spans wired": ("checked = compared(rows, spans)", "checked = compared(rows, [])", "today"),
    "links wired": ("gen.DATA_VMA, links(rows, placed))", "gen.DATA_VMA, {})", "moved real"),
    "stock exit": (" + len(stock_lines) + ", " + ", "today"),
    "stock holds": ("if len(theirs) != size:", "if False:", "stock holds"),
    "first diff": ("if a != b), len(mine))", "if a == b), len(mine))", "flash"),
    "ends": ('if off < len(mine) else "ours ends"', 'if True else "ours ends"', "ends"),
    "bad": ("        bad += 1\n", "", "flash"),
    "load once": ("if len(found) != 1:", "if not found:", "load once"),
    "load vma": ("if address != vma:", "if False:", "load vma"),
    "variant": ("if lay is None:", "if False:", "variant"),
    "exit": ("return 1 if bad else 0", "return 0", "real"),
    "table": ("GENERATOR.with_name(lay.data)", "GENERATOR.with_name(lay.table)", "real"),
    "stock lma": ("objects(checked, stock, lay.data_lma,", "objects(checked, stock, lay.data_lma + 4,", "real"),
    "our end": ("(lma, gen.DATA_VMA + size)", "(lma, gen.DATA_VMA)", "real"),
    "bytecode": ("    sys.dont_write_bytecode = True\n", "", "bytecode"),
    "tile gap": ("if address != end:", "if False:", "tile gap"),
    "tile end": ("if end != hi:", "if False:", "tile end"),
    "outside": ('if not inside and state != "C":', "if False:", "outside"),
    "live": ('if state == "live" and not stand:', "if False:", "live"),
    "live real": ('if state == "live" and not stand:', "if False:", "real"),
    "dead stand-in": ("(stand or not readers)", "(not readers)", "dead stand-in"),
    "dead none": ("(stand or not readers)", "(stand)", "dead none"),
    "names readers": ('if state in ("C", "unread", "alignment") and readers:', "if False:", "names readers"),
    "C readers": ('("C", "unread", "alignment")', '("unread", "alignment")', "C readers"),
    "zero": ('if state == "alignment" and any(theirs(address, size)):', "if False:", "zero"),
    "unknown": ("if unknown:", "if False:", "unknown"),
    "standin kind": ('if fields[6] == "standin":', 'if fields[6] != "data":', "standins"),
    "placement header": ("if not lines or lines[0] != header:", "if not lines:", "standins"),
    "placement shape": ("if len(fields) != width or fields[6] not in KINDS:", "if False:", "standins"),
    "relocated kind": ('"group", "relocated", "data"', '"group", "data"', "standins"),
    "grown kind": ('"data", "grown")', '"data")', "grown standins"),
    "ranges shift": ("shift = 0 if lo < lay.data_lma else vma - lay.data_lma", "shift = 0", "ranges"),
    "ranges code": ('if key != "app_text":', "if True:", "ranges"),
    "tally rows": ("count[state][0] += 1", "count[state][0] += 0", "tally"),
    "tally bytes": ("count[state][1] += size", "count[state][1] += 1", "tally"),
    "state exit": ("return lines, bad + len(failed)", "return lines, bad", "real"),
    "units": ("units = {row.name for row in", "units = {row.label for row in", "real"),
    "units refused": ("except (Refused, tool.Refused, ValueError) as e:", "except (Refused, tool.Refused) as e:",
                      "units refused"),
    "shortfall zero": ("given == 0 or judged < given", "judged < given", "count"),
    "shortfall less": ("given == 0 or judged < given", "given == 0", "count"),
    "judged": ("judged = len(found) + counted", "judged = len(rows)", "short count"),
    "count exit": (" + shortfall(given, judged)", "", "short count"),
    "provided stand-in": ('if state == "provided" and stand:', "if False:", "provided stand-in"),
    "provided size": ("elif size != n:", "elif False:", "provided size"),
    "provided nowhere": ("        if size is None:\n", "        if False:\n", "provided size"),
    "provided key": ("placed.get((first, unit))", "placed.get((unit, first))", "provided size"),
    "provided sum": ("(first, n + size)", "(first, size)", "provided size"),
    "provided wired": ("    failed += provider_sizes(rows, placed)\n", "", "provided real"),
}
# The selftest's own count's mutants: each text is split in two literals so that it occurs once in this file.
OWN_MUTANTS = {
    "count zero": ("not given or " "judged < given", "judged < given"),
    "count short": ("not given or " "judged < given", "not given"),
    "count exit": ("1 if problems or " "short else 0", "1 if problems else 0"),
}


def load(path):
    """Import a copy of the tool from path."""
    spec = importlib.util.spec_from_file_location(f"data_check_{abs(hash(path))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sha(data):
    return hashlib.sha256(data).hexdigest()


def changed(data, *offsets):
    out = bytearray(data)
    for offset in offsets:
        out[offset] ^= 0xFF
    return bytes(out)


def refuses(tool, call):
    """Whether call raises the tool's Refused (any other exception counts as not refused)."""
    try:
        call()
    except tool.Refused:
        return True
    except Exception:  # a mutant's crash is a failed case, not a refusal
        return False
    return False


def main_of(tool, stock, out):
    """The tool's exit and printed lines over a stock image file and a build out dir."""
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        rc = tool.main(["data_check.py", str(stock), str(out)])
    return rc, buf.getvalue().splitlines()


def staged(scratch, image, tag, drop=(), spans=()):
    """A stock image file and a build out dir: the image as mot.bin, its .data line and an app.o section per span as
    mot.map, a placement.tsv whose stand-ins read a live row of its table and no dead one, less drop, a data line per
    C row at its address and a provider line per unit of provided rows placing them whole at the first one's address."""
    lma, _, table, _ = IMAGES[sha(image)]
    readers = {"live": set(), "dead": set()}
    first, size, own = {}, {}, []
    for fields in (line.split("\t") for line in (scratch / table).read_text().splitlines()[1:]):
        if fields[3] in readers and fields[4] != "-":
            readers[fields[3]].update(fields[4].split(","))
        if fields[3] == "provided":
            first.setdefault(fields[4], fields[:2])
            size[fields[4]] = size.get(fields[4], 0) + int(fields[2], 16)
        if fields[3] == "C":
            own.append(f"{fields[0]}\t{fields[0]}\t{fields[1]}\t{fields[2]}\t{fields[2]}\t0x0\tdata\t-\t23")
    standins = sorted(readers["live"] - readers["dead"] - set(drop))
    out, stock = scratch / f"{tag}_{lma:x}", scratch / f"{tag}_{lma:x}.bin"
    out.mkdir(exist_ok=True)
    stock.write_bytes(image)
    (out / "mot.map").write_text(f".data           0x0000000020000000     0x2b30 load address {lma:#018x}\n" + "".join(
        f" .rodata.stock_{k} {lo:#018x} {hi - lo:#x} app.o\n" for k, (lo, hi) in enumerate(spans)))
    (out / "mot.bin").write_bytes(image)
    (out / "placement.tsv").write_text("".join(f"{line}\n" for line in [PLACE_HEADER] + [
        f"{unit}\t{unit}\t0x0\t0x0\t0x0\t0x0\tstandin\t-\t23" for unit in standins] + own + [
        f"{first[u][0]}\t{u}\t{first[u][1]}\t{size[u]:#x}\t{size[u]:#x}\t0x0\tdata\t-\t23" for u in sorted(size)]))
    return stock, out


def own_rows(scratch, image):
    """The number of C, live and provided rows in an image's data table: the rows compared when app.o holds no
    bytes."""
    rows = (scratch / IMAGES[sha(image)][2]).read_text().splitlines()[1:]
    return sum(line.split("\t")[3] in ("C", "live", "provided") for line in rows)


def restored(text, unit):
    """A data table's text with each dead row whose readers name unit set live, and the count of those rows."""
    lines, n = text.split("\n"), 0
    for k, line in enumerate(lines):
        fields = line.split("\t")
        if len(fields) == 5 and fields[3] == "dead" and unit in fields[4].split(","):
            fields[3] = "live"
            lines[k] = "\t".join(fields)
            n += 1
    return "\n".join(lines), n


def real(tool, scratch, image, notes):
    """Whether the check of a stock image against itself is equal with every rule kept, then names a changed byte in
    sin_lut and in drv, then a live row of fn_0e8fe's once that unit is no stand-in, its dead rows set live in the
    scratch table first; the last leg's note goes to notes."""
    lma, sin_lut, table, dropped = IMAGES[sha(image)]
    objects, own = len((scratch / table).read_text().splitlines()) - 1, own_rows(scratch, image)
    stock, out = staged(scratch, image, "real")
    rc, lines = main_of(tool, stock, out)
    equal = sum(line.startswith("DATA  EQUAL ") for line in lines)
    if (rc != 0 or equal != own or f"COUNTED {objects - own} rows by their state, app.o holding no bytes of them"
            not in lines or f"JUDGED {objects} rows given, {objects} judged" not in lines
            or not lines[-1].endswith(" DIFF 0") or not lines[-2].endswith(" FAIL 0")):
        return False
    (out / "mot.bin").write_bytes(changed(image, sin_lut + 5 - BASE, lma + 0x968 + 3 - BASE))
    rc, lines = main_of(tool, stock, out)
    if not (rc == 1 and any(line.startswith("DATA  DIFF  sin_lut ") and " at +0x5 " in line for line in lines)
            and any(line.startswith("DATA  DIFF  drv 0x20000968 ") and " at +0x3 " in line for line in lines)):
        return False
    path = scratch / table
    kept = path.read_bytes()
    text, n = restored(kept.decode(), "fn_0e8fe")
    copy = "unchanged" if text.encode() == kept else "changed"
    path.write_bytes(text.encode())
    try:
        stock, out = staged(scratch, image, "real", drop=("fn_0e8fe",))
        rc, lines = main_of(tool, stock, out)
        found = dropped in lines
        notes.append(f"real {sha(image)[:8]}: {n} dead rows of fn_0e8fe set live in the scratch {table} ({copy}), "
                     f"fn_0e8fe dropped: the pinned line {'found' if found else 'missing'}, exit {rc}")
        return rc == 1 and found and lines[-1].endswith(" DIFF 0")
    finally:
        path.write_bytes(kept)


def today(tool, scratch, image):
    """Whether the check of a stock image against itself, app.o holding stock's bytes over each raw range, compares
    every row equal, counts none and names each range's section STOCK, which fails it: exit 1."""
    objects = len((scratch / IMAGES[sha(image)][2]).read_text().splitlines()) - 1
    spans = tool.raw_ranges(tool.placement().generator().LAYOUTS[sha(image)], VMA)
    rc, lines = main_of(tool, *staged(scratch, image, "today", spans=spans))
    equal = sum(line.startswith("DATA  EQUAL ") for line in lines)
    named = sum(line.startswith("STOCK app.o(.rodata.stock_") for line in lines)
    return (rc == 1 and equal == objects and named == len(spans) == 4
            and "COUNTED 0 rows by their state, app.o holding no bytes of them" in lines
            and lines[-1].endswith(" DIFF 0") and lines[-2].endswith(" FAIL 0"))


def moved_real(tool, scratch, image):
    """Whether sin_lut, its bytes linked past the image's end and zeros at its stock address, reads equal at the
    address placement.tsv links it to, that address named."""
    sin_lut = IMAGES[sha(image)][1]
    stock, out = staged(scratch, image, "moved")
    there, lo = BASE + len(image), sin_lut - BASE
    (out / "mot.bin").write_bytes(image[:lo] + bytes(0x1000) + image[lo + 0x1000:] + image[lo:lo + 0x1000])
    place = out / "placement.tsv"
    place.write_text(place.read_text().replace(f"sin_lut\tsin_lut\t{sin_lut:#x}\t", f"sin_lut\tsin_lut\t{there:#x}\t"))
    rc, lines = main_of(tool, stock, out)
    return rc == 0 and f"DATA  EQUAL sin_lut {sin_lut:#x} 0x1000 linked {there:#x}" in lines


def provided_real(tool, scratch, image):
    """Whether a run on mot_023's table names the .rodata of its rows' provider fn_0b288 once placement.tsv places it
    16 bytes long, not its rows' 0x14."""
    stock, out = staged(scratch, image, "provided")
    place = out / "placement.tsv"
    line = PROV_PLACE.replace("p1\tfn_b", "const_19a7c\tfn_0b288")
    place.write_text(place.read_text().replace(line.format(size="0x14"), line.format(size="0x10")))
    rc, lines = main_of(tool, stock, out)
    return rc == 1 and "STATE FAIL  const_19a7c fn_0b288.o(.rodata): 0x10 bytes, its rows 0x14" in lines


def units_refused(tool, scratch, image):
    """Whether the check of mot_023's image ends refused (exit 2) on a functions table units() rejects; the table is put
    back."""
    table = scratch / "functions.tsv"
    good = table.read_bytes()
    table.write_text("unit\taddress\tsize\tobject\n")
    try:
        return main_of(tool, *staged(scratch, image, "units"))[0] == 2
    finally:
        table.write_bytes(good)


def short_count(tool, scratch, image):
    """Whether a run whose comparison judges one row fewer than the image's table gives says so and exits 1, every
    object equal and every rule kept; objects is put back."""
    whole = tool.objects

    def one_fewer(*args):
        lines, bad = whole(*args)
        return lines[1:], bad

    tool.objects = one_fewer
    try:
        rc, lines = main_of(tool, *staged(scratch, image, "short"))
    finally:
        tool.objects = whole
    given = len((scratch / IMAGES[sha(image)][2]).read_text().splitlines()) - 1
    return (rc == 1 and f"JUDGED {given} rows given, {given - 1} judged" in lines and lines[-1].endswith(" DIFF 0")
            and lines[-2].endswith(" FAIL 0"))


def uncounted(tool, scratch, image):
    """Whether a run whose compared rows leave out one C row, which no counted state takes either, judges one row fewer
    than its table gives and exits 1; compared is put back."""
    whole = tool.compared

    def one_c_fewer(rows, spans):
        found = whole(rows, spans)
        first = next(k for k, row in enumerate(found) if row[3] == "C")
        return found[:first] + found[first + 1:]

    tool.compared = one_c_fewer
    try:
        rc, lines = main_of(tool, *staged(scratch, image, "uncounted"))
    finally:
        tool.compared = whole
    given = len((scratch / IMAGES[sha(image)][2]).read_text().splitlines()) - 1
    return rc == 1 and f"JUDGED {given} rows given, {given - 1} judged" in lines


def no_bytecode(tool, scratch):
    """Whether placement() with bytecode writing allowed leaves none beside placement.py; the flag is put back."""
    flag, sys.dont_write_bytecode = sys.dont_write_bytecode, False
    try:
        tool.placement()
    finally:
        sys.dont_write_bytecode = flag
    return not any((scratch / "__pycache__").glob("placement*"))


def cases(tool, scratch, images):
    """The names of the cases tool fails (a case that raises fails), the cases given, the cases judged, and the notes
    the real case wrote."""
    def objects(rows=ROWS, ours=OURS, end=VMA + 0x10, links=None):
        return tool.objects(rows, STOCK, STOCK_LMA, ours, (OUR_LMA, end), BASE, VMA, links or {})

    def zeros(_, n):
        return bytes(n)

    def states(rows=STATE_ROWS, standins=STANDINS, stock=ZEROS):
        return tool.states(rows, RANGES, UNITS, standins, lambda address, n: stock[address - BASE:address - BASE + n])

    def swap(k, row):
        return STATE_ROWS[:k] + [row] + STATE_ROWS[k + 1:]

    def fail(name, address, state, why):
        return [f"STATE FAIL  {name} {address:#x} {state}: {why}"]

    junk_out = scratch / "junk_out"
    junk_out.mkdir()
    (junk_out / "mot.map").write_text(LOAD + "\n")
    (junk_out / "mot.bin").write_bytes(OURS)
    (scratch / "junk.bin").write_bytes(STOCK)
    image_023 = next(image for image in images if sha(image) == SHA_023)
    notes = []
    checks = {
        "equal": lambda: objects() == (EQUAL, 0),
        "flash": lambda: objects(ours=changed(OURS, 9)) == (["DATA  DIFF  ro 0x3008 0x4 at +0x1 ours 0xf6 stock 0x09",
                                                             EQUAL[1]], 1),
        "data": lambda: objects(ours=changed(OURS, 0x36)) == ([EQUAL[0], "DATA  DIFF  da 0x20000004 0x4 at +0x2 ours "
                                                               "0xd9 stock 0x26"], 1),
        "ends": lambda: objects(ours=OURS[:10]) == (["DATA  DIFF  ro 0x3008 0x4 at +0x2 ours ends",
                                                    "DATA  DIFF  da 0x20000004 0x4 at +0x0 ours ends"], 2),
        "data end": lambda: objects(end=VMA + 6) == ([EQUAL[0], "DATA  DIFF  da 0x20000004 0x4 at +0x2 ours ends"], 1),
        "linked": lambda: objects(rows=ROWS[:1], ours=MOVED, links={"ro": 0x3010}) == (
            ["DATA  EQUAL ro 0x3008 0x4 linked 0x3010"], 0) and objects(
            rows=ROWS[:1], ours=changed(MOVED, 0x11), links={"ro": 0x3010}) == (
            ["DATA  DIFF  ro 0x3008 0x4 linked 0x3010 at +0x1 ours 0xf6 stock 0x09"], 1),
        "links": lambda: tool.links(LINK_ROWS, LINK_PLACE) == {"ro": 0x3010, "da": VMA + 4} and all(
            refuses(tool, lambda place=place: tool.links(LINK_ROWS, place)) for place in (
                LINK_PLACE.replace("da\tda\t", "db\tdb\t"),
                LINK_PLACE + "ro\tro\t0x03010\t0x4\t0x4\t0x0\tdata\t-\t23\n",
                LINK_PLACE.replace("ro\tro\t0x03010\t0x4\t", "ro\tro\t0x03010\t0x6\t"))),
        "app sections": lambda: tool.app_sections(SECTIONS, zeros) == (
            ["STOCK app.o(.rodata.app_standin_b) 0x3000 0x8"], [], [(0x3000, 0x3008)]),
        "zero slot": lambda: tool.app_sections(SLOT, zeros) == (
            [], ["ZERO  app.o(.srodata.user1_standin) 0x20000010 0x10"], []) and all(
            tool.app_sections(SLOT, mine) == (["STOCK app.o(.srodata.user1_standin) 0x20000010 0x10"], [],
                                              [(VMA + 0x10, VMA + 0x20)])
            for mine in (lambda _, n: bytes(n - 1) + b"\x01", lambda _, n: bytes(n - 1))),
        "compared": lambda: tool.compared(CMP_ROWS, [(0x3008, 0x300C)]) == CMP_ROWS[:4],
        "stock holds": lambda: refuses(tool, lambda: objects(rows=[("far", 0x303E, 4, "C", ())])),
        "below base": lambda: refuses(tool, lambda: objects(rows=[("low", 0x2FF0, 4, "C", ())])),
        "load once": lambda: tool.data_load(LOAD, VMA) == (0x2B30, 0x1DBB4) and refuses(tool, lambda: tool.data_load(
            "", VMA)) and refuses(tool, lambda: tool.data_load(f"{LOAD}\n{LOAD}", VMA)),
        "load vma": lambda: refuses(tool, lambda: tool.data_load(LOAD, VMA + 0x100)),
        "variant": lambda: main_of(tool, scratch / "junk.bin", junk_out)[0] == 2,
        "states kept": lambda: states() == [],
        "tile gap": lambda: states(rows=STATE_ROWS[:2] + STATE_ROWS[3:]) == [
            "STATE FAIL  un 0x300c: no row holds 0x3008 to 0x300c"],
        "tile end": lambda: states(rows=STATE_ROWS[:3] + STATE_ROWS[4:]) == [
            "STATE FAIL  range 0x3000-0x3010: its rows end at 0x300c"],
        "outside": lambda: states(rows=swap(4, ("cc", VMA, 8, "unread", ()))) == fail(
            "cc", VMA, "unread", "outside the raw ranges and not C"),
        "live": lambda: states(standins=set()) == fail("lv", 0x3002, "live", "no reader is a stand-in")
        == states(rows=swap(1, ("lv", 0x3002, 6, "live", ()))),
        "dead stand-in": lambda: states(rows=swap(2, ("dd", 0x3008, 4, "dead", ("fa",)))) == fail(
            "dd", 0x3008, "dead", "a reader is a stand-in"),
        "dead none": lambda: states(rows=swap(2, ("dd", 0x3008, 4, "dead", ()))) == fail(
            "dd", 0x3008, "dead", "names no reader"),
        "names readers": lambda: states(rows=swap(3, ("un", 0x300C, 4, "unread", ("fb",)))) == fail(
            "un", 0x300C, "unread", "names readers") and states(rows=swap(0, ("pad", BASE, 2, "alignment", ("fb",))))
        == fail("pad", BASE, "alignment", "names readers"),
        "C readers": lambda: states(rows=swap(4, ("cc", VMA, 8, "C", ("fb",)))) == fail(
            "cc", VMA, "C", "names readers"),
        "zero": lambda: states(stock=changed(ZEROS, 1)) == fail("pad", BASE, "alignment",
                                                                 "stock's bytes are not all zero"),
        "unknown": lambda: states(rows=swap(1, ("lv", 0x3002, 6, "live", ("fa", "fz")))) == fail(
            "lv", 0x3002, "live", "fz is no unit of the variant's table"),
        "grown standins": lambda: tool.standin_units(PLACE + PLACE_GROWN, PLACE_HEADER) == {"fn_a"},
        "standins": lambda: tool.standin_units(PLACE, PLACE_HEADER) == {"fn_a"}
        and tool.standin_units(PLACE + PLACE_MOVED, PLACE_HEADER) == {"fn_a"} and all(
            refuses(tool, lambda text=text: tool.standin_units(text, PLACE_HEADER)) for text in (
                PLACE.replace("unit", "unif", 1), PLACE + "fn_c\tf_c\n", PLACE.replace("\tC\t", "\tcode\t"))),
        "ranges": lambda: tool.raw_ranges(tool.placement().generator().LAYOUTS[SHA_023], VMA) == RAW_023,
        "tally": lambda: tool.tally(STATE_ROWS, STATE_ORDER, 0) == TALLY,
        "provided stand-in": lambda: states(rows=swap(1, ("lv", 0x3002, 6, "provided", ("fa",)))) == fail(
            "lv", 0x3002, "provided", "its provider is a stand-in") and states(
            rows=swap(1, ("lv", 0x3002, 6, "provided", ("fb",)))) == [],
        "provided size": lambda: tool.provider_sizes(PROV_ROWS, PLACE + PROV_PLACE.format(size="0x14")) == []
        and tool.provider_sizes(PROV_ROWS, PLACE + PROV_PLACE.format(size="0x10")) == [
            "STATE FAIL  p1 fn_b.o(.rodata): 0x10 bytes, its rows 0x14"]
        and tool.provider_sizes(PROV_ROWS, PLACE) == [
            "STATE FAIL  p1 fn_b.o(.rodata): placement.tsv places it nowhere"],
        "provided real": lambda: provided_real(tool, scratch, image_023),
        "real": lambda: all(real(tool, scratch, image, notes) for image in images),
        "today": lambda: all(today(tool, scratch, image) for image in images),
        "moved real": lambda: moved_real(tool, scratch, image_023),
        "units refused": lambda: units_refused(tool, scratch, image_023),
        "count": lambda: tool.shortfall(0, 0) == 1 and tool.shortfall(2, 1) == 1 and tool.shortfall(2, 2) == 0,
        "short count": lambda: short_count(tool, scratch, image_023),
        "uncounted": lambda: uncounted(tool, scratch, image_023),
        "bytecode": lambda: no_bytecode(tool, scratch),
    }
    failed, judged = [], 0
    for name, passes in checks.items():
        try:
            if not passes():
                failed.append(name)
        except Exception:  # a mutant's crash fails its case
            failed.append(name)
        judged += 1
    return failed, len(checks), judged, notes


def run_copy(source, scratch, name, images):
    """cases() over a copy of the tool's source, run from its own scratch dir with the files it shares."""
    work = scratch / name
    work.mkdir()
    (work / "data_check.py").write_text(source)
    for file in SHARED:
        shutil.copy(TOOL.with_name(file), work / file)
    return cases(load(str(work / "data_check.py")), work, images)


def tally(what, given, judged):
    """'<what> N given, N judged' and 1 when none was given or fewer were judged, else 0."""
    return f"{what} {given} given, {judged} judged", 1 if not given or judged < given else 0


def verdict(problems, counts):
    """The JUDGED line over counts and the exit: 1 on a problem or on a count of zero or short, else 0."""
    short = sum(bad for _, bad in counts)
    return "JUDGED " + "; ".join(text for text, _ in counts), 1 if problems or short else 0


def own_count(tally_of, verdict_of):
    """Whether verdict_of passes full counts and fails a problem, a count of zero and a short count."""
    full = tally_of("cases", 2, 2)
    return (full == ("cases 2 given, 2 judged", 0) and verdict_of([], [full]) == ("JUDGED cases 2 given, 2 judged", 0)
            and verdict_of(["x"], [full])[1] == 1 and verdict_of([], [full, tally_of("mutants", 0, 0)])[1] == 1
            and verdict_of([], [tally_of("mutants", 2, 1)])[1] == 1)


def own_problems(scratch):
    """The own case's and own mutants' problems and the own mutants run: the case passes this file's tally and
    verdict and fails each mutant's copy of this file."""
    problems, ran = ([] if own_count(tally, verdict) else ["selftest fails own count"]), 0
    own = pathlib.Path(__file__).read_text()
    for k, (name, (old, new)) in enumerate(OWN_MUTANTS.items()):
        if own.count(old) != 1:
            problems.append(f"own mutant {name}: {old!r} is not in the selftest once")
            continue
        ran += 1
        copy = scratch / f"own_{k}.py"
        copy.write_text(own.replace(old, new))
        module = load(str(copy))
        if own_count(module.tally, module.verdict):
            problems.append(f"own mutant {name} passes own count")
    return problems, ran


def main(argv):
    if len(argv) != 3:
        print("usage: data_check_selftest.py <mot_023 image> <mot_022 image>", file=sys.stderr)
        return 2
    images = [pathlib.Path(p).read_bytes() for p in argv[1:]]
    if sorted(sha(image) for image in images) != sorted(IMAGES):
        print("data_check_selftest: the arguments are not stock's mot_023 and mot_022 images", file=sys.stderr)
        return 2
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-mot-data-check-selftest-", dir=base))
    problems, notes, given, judged, ran, own_ran = [], [], 0, 0, 0, 0
    try:
        source = TOOL.read_text()
        failed, given, judged, notes = run_copy(source, scratch, "tool", images)
        problems += [f"tool fails {name}" for name in failed]
        for k, (name, (old, new, case)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            ran += 1
            if case not in run_copy(source.replace(old, new), scratch, f"mutant_{k}", images)[0]:
                problems.append(f"mutant {name} passes {case}")
        own, own_ran = own_problems(scratch)
        problems += own
    finally:
        shutil.rmtree(scratch)
    line, rc = verdict(problems, [tally("cases", given, judged), tally("mutants", len(MUTANTS), ran),
                                  tally("own mutants", len(OWN_MUTANTS), own_ran)])
    for note in notes:
        print(note)
    for problem in problems:
        print(problem)
    print(line)
    print("selftest", "FAIL" if rc else "pass", f"({len(MUTANTS)} mutants)")
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv))
