"""Write src/relocate_v2.tsv, a packing plan's placement data: per variant each grown unit (target grow, the units its
bytes cover) and each moved unit (its hole's address, or tail), from the plan record's GROW and PLACE lines, checked
first: its rows give those lines back up to their derived room, the pinned hole targets lie in their holes, and each row
acts in the build (placement.tsv's kinds) or is inert, its unit not in C. usage: python3 -I firmware/motor/relocate_gen.py
[--verify] --hole-targets 023:N --hole-targets 022:N PLAN SCENARIO PLACEMENT_23 PLACEMENT_22 OUT. Exit 0 written
(--verify: OUT is the plan's rows); 1 OUT differs; 2 refused, nothing written."""
import hashlib
import os
import pathlib
import re
import stat
import sys

VERSION = "# relocate v2"
HEADER = "unit\tvariant\ttarget\tsize\thost\tcovers"
PLACE_HEADER = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant"
TABLES = {"23": "functions.tsv", "22": "functions_022.tsv"}
MAX_FILE = 16 << 20
UNIT = r"fn(?:22)?_[0-9a-f]{5}"
SECTION = re.compile(r"^== 0(23|22) (.*)$")
OVER = re.compile(r"^over-span (\d{1,6}): (.*)$")
SIZE = r"(\d{1,9})"
OVER_ITEM = re.compile(rf"({UNIT}) {SIZE}/{SIZE} raw0=(?:True|False) \[[A-Za-z/]+\]")
GROW = re.compile(rf"^GROW ({UNIT}) at (0x[0-9a-f]{{5}}) to {SIZE} B over ({UNIT}(?:, {UNIT})*)$")
PLACE = re.compile(rf"^PLACE ({UNIT}) {SIZE} B -> (?:tail \+{SIZE}|({UNIT}(?: growth rest)?) at (0x[0-9a-f]{{5}}) "
                   r"\(\d+ free, \d+ left\))$")
END = re.compile(rf"^END \d+ \+ tail {SIZE} = \d+ B: (?:under|OVER) \d+ by \d+, stock \d+ [+-]\d+; moved {SIZE} "
                 r"units, holes \d+ \(\d+ B\)$")
INFO = re.compile(r"^(?:combinations \d+; .*|over-span units given \d+, judged \d+)$")
ROW = re.compile(rf"^({UNIT})\t(23|22)\t(grow|tail|0x[0-9a-f]{{5}})\t{SIZE}\t(-|{UNIT}(?: growth rest)?)"
                 rf"\t(-|{UNIT}(?:,{UNIT})*)$")
TABLE_ROW = re.compile(r"^([A-Za-z_]\w*)\t(0x[0-9a-f]+)\t(0x[0-9a-f]+)\t")
HEX = re.compile(r"0x[0-9a-f]+")
PIN = re.compile(r"0(23|22):([0-9]{1,4})")


class Refused(Exception):
    """A plan, table or result this tool refuses, named."""


def read(path):
    """A regular file's ASCII text, at most MAX_FILE bytes; a FIFO or other special file is refused unread."""
    try:
        with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK), "rb") as f:
            if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
                raise Refused(f"{path} is not a regular file")
            data = f.read(MAX_FILE + 1)
    except OSError as e:
        raise Refused(f"{path}: {e.strerror}") from None
    if len(data) > MAX_FILE:
        raise Refused(f"{path} is over {MAX_FILE} bytes")
    try:
        return data.decode("ascii")
    except UnicodeDecodeError:
        raise Refused(f"{path} is not ASCII") from None


def sections(text, scenario):
    """The plan's lines per variant under the one '== 0<variant> <scenario>...' title each."""
    found, current = {}, None
    for line in text.splitlines():
        m = SECTION.match(line)
        if m:
            current = None
            if m[2].startswith(scenario):
                if m[1] in found:
                    raise Refused(f"plan: two 0{m[1]} sections titled {scenario!r}")
                current = found[m[1]] = []
        elif current is not None:
            current.append(line)
    if sorted(found) != ["22", "23"]:
        raise Refused(f"plan: no 023 and 022 section titled {scenario!r}")
    return found


def parse(variant, lines):
    """One section's over-span units {unit: (size, span)}, GROW lines, PLACE lines and END's (tail, moved)."""
    over, grows, places, end = None, [], [], None
    for line in lines:
        body = line[2:] if line.startswith("  ") else ""
        if m := OVER.match(body):
            items = list(OVER_ITEM.finditer(m[2]))
            if over is not None or len(items) != int(m[1]) or ", ".join(x[0] for x in items) != m[2]:
                raise Refused(f"plan 0{variant}: {body[:60]!r} is not one over-span list")
            over = {x[1]: (int(x[2]), int(x[3])) for x in items}
        elif m := GROW.match(body):
            grows.append((body, m[1], int(m[2], 16), int(m[3]), m[4].split(", ")))
        elif m := PLACE.match(body):
            places.append((body, m[1], int(m[2]), m[4], None if m[5] is None else int(m[5], 16)))
        elif m := END.match(body):
            if end is not None:
                raise Refused(f"plan 0{variant}: two END lines")
            end = (int(m[1]), int(m[2]))
        elif not INFO.match(body):
            raise Refused(f"plan 0{variant}: {line[:70]!r} is not a GROW, PLACE or summary line")
    if over is None or end is None:
        raise Refused(f"plan 0{variant}: no over-span list or no END line")
    return over, grows, places, end


def slots(path, variant):
    """Each placed row's stock slot {unit: (address, span, kind)}; a relocated row at its function table address."""
    lines = read(path).splitlines()
    if not lines or lines[0] != PLACE_HEADER:
        raise Refused(f"{path}: header is not {PLACE_HEADER!r}")
    table = {}
    for line in read(pathlib.Path(__file__).with_name(TABLES[variant])).splitlines()[1:]:
        if m := TABLE_ROW.match(line):
            table[m[1]] = int(m[2], 16)
    out = {}
    for n, line in enumerate(lines[1:], 2):
        cols = line.split("\t")
        if len(cols) != 9 or not all(HEX.fullmatch(c) for c in cols[2:4]) or cols[8] != variant or cols[0] in out:
            raise Refused(f"{path} line {n}: not one row of variant {variant}")
        address = table.get(cols[0]) if cols[6] == "relocated" else int(cols[2], 16)
        if address is None:
            raise Refused(f"{path} line {n}: relocated {cols[0]} is in no function table row")
        out[cols[0]] = (address, int(cols[3], 16), cols[6])
    return out


def parts(unit, span, place):
    """The rows inside a unit's planned span past its own slot (one stock function over several rows), tiling it."""
    address, end = place[unit][0], place[unit][0] + place[unit][1]
    inside = sorted((a, s, u) for u, (a, s, _) in place.items() if end <= a < address + span)
    for a, s, u in inside:
        if a != end:
            raise Refused(f"{unit}: {u} at {a:#07x} does not follow at {end:#07x} inside its planned span")
        end = a + s
    if end != address + span:
        raise Refused(f"{unit}: its rows end at {end:#07x}, not at its planned span's end {address + span:#07x}")
    return [u for _, _, u in inside]


def covered(unit, address, size, span, displaced, place):
    """A grown unit's covered rows in address order (its parts, then the displaced followers, each where the last
    ends, the last one needed) and the end of the last."""
    if unit not in place or place[unit][0] != address:
        raise Refused(f"{unit}: GROW at {address:#07x}, its slot is at {place.get(unit, (None,))[0]}")
    end = address + span
    for d in displaced:
        if d not in place or place[d][0] != end:
            raise Refused(f"{unit}: displaced {d} does not follow at {end:#07x}")
        end += place[d][1]
    if end < address + size or end - place[displaced[-1]][1] >= address + size:
        raise Refused(f"{unit}: its {size} B do not end in its last displaced follower {displaced[-1]}")
    return parts(unit, span, place) + list(displaced), end


def rows(variant, over, grows, places, place):
    """The variant's file rows (unit, variant, target, size, host, covers) in plan order, its holes, its grown ranges
    and the rows freed from their slots (covered or parts of a moved unit)."""
    out, holes, grown, released = [], {}, {}, set()
    for _, unit, address, size, displaced in grows:
        if unit not in over:
            raise Refused(f"plan 0{variant}: {unit} grows but is not over its span")
        covers, end = covered(unit, address, size, over[unit][1], displaced, place)
        grown[unit] = (address, address + size)
        released.update(covers)
        holes[f"{unit} growth rest"] = (address + size, end)
        out.append((unit, variant, "grow", size, "-", ",".join(covers)))
    for _, unit, size, host, target in places:
        out.append((unit, variant, "tail" if target is None else f"{target:#07x}", size, host or "-", "-"))
        if unit in over and unit not in released:
            if unit not in place:
                raise Refused(f"plan 0{variant}: {unit} moves but has no row in placement.tsv")
            released.update(parts(unit, over[unit][1], place))
            holes[unit] = (place[unit][0], place[unit][0] + over[unit][1])
    return out, holes, grown, released


def render(text):
    """The file's rows back as plan lines per variant: GROW (its stock address and the covers that move), PLACE."""
    lines = text.split("\n")
    if len(lines) < 3 or not lines[0].startswith(VERSION + " ") or lines[1] != HEADER or lines[-1] != "":
        raise Refused(f"relocate file: not '{VERSION} ...', its header and rows")
    parsed = []
    for n, line in enumerate(lines[2:-1], 3):
        m = ROW.match(line)
        if not m:
            raise Refused(f"relocate file line {n}: {line[:60]!r} is not a row")
        parsed.append((m[1], m[2], m[3], int(m[4]), m[5], [] if m[6] == "-" else m[6].split(",")))
    return parsed


def plan_lines(parsed, variant, starts):
    """One variant's rows as the plan's GROW and PLACE lines (PLACE cut before its derived room)."""
    moved = {u for u, v, t, _, _, _ in parsed if v == variant and t != "grow"}
    out, tail = [], 0
    for unit, v, target, size, host, covers in parsed:
        if v != variant:
            continue
        if target == "grow":
            over = ", ".join(c for c in covers if c in moved)
            out.append(f"GROW {unit} at {starts[unit]:#07x} to {size} B over {over}")
        elif target == "tail":
            out.append(f"PLACE {unit} {size} B -> tail +{tail}")
            tail += size
        else:
            out.append(f"PLACE {unit} {size} B -> {host} at {target}")
    return out


def check(variant, over, grows, places, end, parsed, holes, grown, released, place, pin):
    """The reasons one variant's rows fail the plan (counts, lines given back, targets in their holes, the plan's hole
    targets against pin, a None pin never met) and the hole-target count line."""
    bad = []
    mine = [r for r in parsed if r[1] == variant]
    units = [r[0] for r in mine]
    if len(mine) != len(grows) + len(places):
        bad.append(f"0{variant}: plan lines given {len(grows) + len(places)}, rows judged {len(mine)}")
    judged = [u for u in over if units.count(u) == 1]
    if len(judged) != len(over) or len(set(units)) != len(units):
        bad.append(f"0{variant}: over-span units given {len(over)}, judged {len(judged)} (each once)")
    if end[1] != sum(1 for r in mine if r[2] != "grow"):
        bad.append(f"0{variant}: moved given {end[1]}, judged {sum(1 for r in mine if r[2] != 'grow')}")
    for unit, _, target, _, _, _ in mine:
        if target != "grow" and unit not in over and unit not in released:
            bad.append(f"0{variant}: {unit} moves but is neither over its span nor displaced")
    if sum(r[3] for r in mine if r[2] == "tail") != end[0]:
        bad.append(f"0{variant}: tail rows sum to {sum(r[3] for r in mine if r[2] == 'tail')}, END says {end[0]}")
    want = [g[0] for g in grows] + [p[0].split(" (", 1)[0] for p in places]
    if plan_lines(parsed, variant, {u: place[u][0] for u in place}) != want:
        bad.append(f"0{variant}: the rows do not give the plan's GROW and PLACE lines back")
    taken = sorted((int(t, 16), int(t, 16) + s, u, h) for u, _, t, s, h, _ in mine if t.startswith("0x"))
    staying = [(a, a + s, u) for u, (a, s, k) in place.items()
               if k != "relocated" and u not in units and u not in released]
    targets = sum(1 for p in places if p[4] is not None)
    if targets != pin:
        bad.append(f"0{variant}: hole targets given {targets}, pinned {pin}")
    targets_judged = 0
    for k, (lo, hi, unit, host) in enumerate(taken):
        targets_judged += 1
        room = holes.get(host)
        if room is None or not room[0] <= lo < hi <= room[1]:
            bad.append(f"0{variant}: {unit} at {lo:#07x} is not inside its hole {host} {room}")
        if k and taken[k - 1][1] > lo:
            bad.append(f"0{variant}: {unit} at {lo:#07x} overlaps {taken[k - 1][2]}")
        bad += [f"0{variant}: {unit} at {lo:#07x} lies on staying {u}" for a, b, u in staying if a < hi and lo < b]
        bad += [f"0{variant}: {unit} at {lo:#07x} lies on grown {g}"
                for g, (a, b) in grown.items() if a < hi and lo < b]
    if targets_judged != targets:
        bad.append(f"0{variant}: hole targets given {targets}, judged {targets_judged}")
    if not targets:
        return bad, "hole targets given 0 (no hosted row in this plan): not judged"
    return bad, f"hole targets given {targets}, judged {targets_judged}"


def unhosted(text):
    """text, refused when a row places a unit into a hole (an address target or a host): no tool accepts hosting
    until it is built."""
    for unit, _, target, _, host, _ in render(text):
        if target not in ("grow", "tail") or host != "-":
            raise Refused(f"relocate file: {unit} is placed into a hole (target {target}, host {host}), which no tool "
                          "accepts")
    return text


def acting(variant, parsed, place):
    """One variant's rows by the build's kinds: a grow row acts on a grown unit, a moved row on a relocated one, a row
    on a stand-in or a cover whose grower does not grow is inert, named; the reasons the build disobeys the rows."""
    mine = [r for r in parsed if r[1] == variant]
    grower = {c: r[0] for r in mine if r[2] == "grow" for c in r[5]}
    bad, inert, judged = [], [], 0
    for unit, _, target, _, _, _ in mine:
        kind, by = place.get(unit, (0, 0, "absent"))[2], grower.get(unit)
        idle = by is not None and place.get(by, (0, 0, "absent"))[2] != "grown"
        if kind == ("grown" if target == "grow" else "relocated") and not idle:
            judged += 1
        elif idle and kind != "relocated":
            inert.append(f"{unit} {target} by {by}")
        elif idle:
            bad.append(f"0{variant}: {unit} is moved, but {by} does not grow")
        elif kind == "standin" and by is None:
            inert.append(f"{unit} {target}")
        elif kind == "standin":
            bad.append(f"0{variant}: {unit} moves for {by}'s growth, but the build keeps it a stand-in")
        else:
            bad.append(f"0{variant}: {unit}'s {target} row, but the build places it as {kind}")
    named = f" ({', '.join(inert)})" if inert else ""
    return bad, f"rows acting {judged}; rows of units not in C {len(inert)}{named}, not judged"


def generate(plan, scenario, placements, pins):
    """The file text for the plan's scenario, refused unless every check holds (pins: {variant: hole targets}, a
    variant without one off its pin); and the per-variant counts, hole-target line and acting line."""
    text = read(plan)
    found = sections(text, scenario)
    head = f"{VERSION} from plan sha256 {hashlib.sha256(text.encode('ascii')).hexdigest()}, scenario {scenario!r}"
    per, all_rows = {}, []
    for variant in ("23", "22"):
        over, grows, places, end = parse(variant, found[variant])
        place = slots(placements[variant], variant)
        out, holes, grown, released = rows(variant, over, grows, places, place)
        per[variant] = (over, grows, places, end, holes, grown, released, place)
        all_rows += out
    body = head + "\n" + HEADER + "\n" + "".join("\t".join(str(c) for c in r) + "\n" for r in all_rows)
    parsed = render(body)
    bad, target_lines, acting_lines = [], {}, {}
    for v, (over, grows, places, end, holes, grown, released, place) in per.items():
        reasons, target_lines[v] = check(v, over, grows, places, end, parsed, holes, grown, released, place,
                                         pins.get(v))
        disobeyed, acting_lines[v] = acting(v, parsed, place)
        bad += reasons + disobeyed
    if bad:
        raise Refused("; ".join(bad))
    counts = {v: (len(p[0]), len(p[1]) + len(p[2]), sum(1 for r in parsed if r[1] == v), target_lines[v],
                  acting_lines[v]) for v, p in per.items()}
    return body, counts


def pinned(words):
    """{variant: N} from the four words '--hole-targets 023:N --hole-targets 022:N' in either order (two known
    variants, neither twice, are both)."""
    pins = {}
    for flag, value in zip(words[::2], words[1::2]):
        m = PIN.fullmatch(value)
        if flag != "--hole-targets" or not m or m[1] in pins:
            raise Refused(f"{flag} {value}: not one --hole-targets 023:N and one 022:N")
        pins[m[1]] = int(m[2])
    return pins


def main(argv):
    """Generate and check the file, then write it or, with --verify, compare it; three count lines per variant."""
    verify = argv[1:2] == ["--verify"]
    args = argv[2:] if verify else argv[1:]
    if len(args) != 9:
        print("usage: relocate_gen.py [--verify] --hole-targets 023:N --hole-targets 022:N PLAN SCENARIO PLACEMENT_23 "
              "PLACEMENT_22 OUT", file=sys.stderr)
        return 2
    try:
        pins = pinned(args[:4])
        body, counts = generate(args[4], args[5], {"23": args[6], "22": args[7]}, pins)
        same = verify and unhosted(read(args[8])) == body
    except Refused as e:
        print(f"relocate_gen: {e}", file=sys.stderr)
        return 2
    for v, (over, given, judged, target_line, acting_line) in counts.items():
        print(f"relocate_gen 0{v}: over-span {over}; plan lines given {given}, rows judged {judged}")
        print(f"relocate_gen 0{v}: {target_line}")
        print(f"relocate_gen 0{v}: {acting_line}")
    if verify:
        print(f"relocate_gen: {args[8]} {'equals' if same else 'differs from'} the plan's rows")
        return 0 if same else 1
    pathlib.Path(args[8]).write_text(body)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
