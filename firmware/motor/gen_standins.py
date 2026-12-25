"""Write the stand-ins of one motor app build from stock's image. Creality's data values enter this repository only as
C in their natural form (src/data.c), never as stock's files or raw bytes: no image, no .incbin of it, no byte dump
dressed as an array. usage: gen_standins.py <stock image> <out dir>; the image's sha256 picks its layout (1.1.7.0,
mot_023 or mot_022). Writes a <unit>.S per row (assembled for a unit with no C), app_order.txt, app_roots.txt,
variant.txt, app_text.bin (their code; no data range), app_place.ld (each object at its stock address, a C file of
src/groups.txt over its rows), app_sdk.ld, app_moved.ld (moved units last); prints relocate_v2.tsv's acting rows."""
import hashlib
import os
import pathlib
import re
import sys
from typing import NamedTuple

BASE = 0x3000
DATA_VMA = 0x20000000
HEADER = "unit\taddress\tsize\tobject"
PROLOGUE = ["\t.option norvc", "\t.option norelax"]
UNIT = re.compile(r"^fn(\d*)_([0-9a-f]{5})$")
RELOCATE = "relocate_v2.tsv"
RELOCATE_VERSION = "# relocate v2 "
RELOCATE_HEADER = "unit\tvariant\ttarget\tsize\thost\tcovers"
NAME = r"fn(?:22)?_[0-9a-f]{5}"
RELOCATE_ROW = re.compile(rf"^({NAME})\t(23|22)\t(grow|tail)\t[0-9]{{1,9}}\t-\t(-|{NAME}(?:,{NAME})*)$")


class Layout(NamedTuple):
    """One stock image: its MOT_VARIANT, its table (identity: the unit names are its own addresses), the app range the
    table tiles, the labels that are not f<n>_<addr>, the image ranges the stand-ins include, its data table and the
    flash address its start-up copies .data from."""
    variant: str
    table: str
    identity: bool
    app: tuple
    names: dict
    ranges: dict
    data: str
    data_lma: int


class Row(NamedTuple):
    name: str
    label: str
    address: int
    size: int


class Place(NamedTuple):
    """An app object build.sh links: its first unit's name, label and address, the units it holds, their span."""
    name: str
    label: str
    address: int
    span: int
    units: tuple


class Plan(NamedTuple):
    """src/relocate_v2.tsv for one variant: the units it grows and moves (in table order), which act, and its inert
    rows, named."""
    grown: frozenset
    moved: tuple
    inert: tuple


def layout(variant, table, identity, app, names, ro_a, ro_b, data, data_lma):
    def load(vma):
        """The flash address start-up copies .data's byte at vma from."""
        return data_lma + vma - DATA_VMA

    return Layout(variant, table, identity, app, names, {
        "app_text": app,
        "app_ro_a": ro_a,
        "app_ro_b": ro_b,
        "app_sdata": (load(0x20002AF8), load(0x20002AFC)),
        "app_srodata": (load(0x20002B20), load(0x20002B30)),
    }, data, data_lma)


LAYOUTS = {
    "92ff31301827406519ccad899125aa7895eeaefef240713b5543011bb7675826": layout(
        "23", "functions.tsv", True, (0x37F2, 0x10D8E), {"fn_10d2e": "main"},
        (0x19A7C, 0x19A80), (0x19A80, 0x1C5FC), "data.tsv", 0x1CB7C),
    "67b364a627c1609727a8add8237ed8e602326997af1866b34f88c7412198b3f7": layout(
        "22", "functions_022.tsv", False, (0x37F2, 0x10DBA), {"fn_10d2e": "main", "fn22_0554a": "hal_rs485_send_dbuf"},
        (0x19AA8, 0x19AAC), (0x19AAC, 0x1C618), "data_022.tsv", 0x1CB8C),
}


def units(text, lay):
    """The rows of lay's table, which must tile its app range in address order, each name once."""
    lines = text.splitlines()
    if not lines or lines[0] != HEADER:
        raise ValueError(f"{lay.table}: the first line is not {HEADER!r}")
    rows, at, seen = [], lay.app[0], set()
    for n, line in enumerate(lines[1:], 2):
        fields = line.split("\t")
        if len(fields) != 4:
            raise ValueError(f"{lay.table} line {n}: {len(fields)} fields, not 4")
        address, size = int(fields[1], 16), int(fields[2], 16)
        m = UNIT.match(fields[0])
        if (not m or fields[0] in seen or (lay.identity and fields[0] != f"fn_{address:05x}")
                or fields[1] != f"{address:#07x}" or fields[2] != f"{size:#x}" or address != at or size <= 0
                or not fields[3]):
            raise ValueError(f"{lay.table} line {n}: {line!r} is not the unit at {at:#x}")
        rows.append(Row(fields[0], lay.names.get(fields[0], f"f{m[1]}_{int(m[2], 16):x}"), address, size))
        seen.add(fields[0])
        at = address + size
    if at != lay.app[1]:
        raise ValueError(f"{lay.table}: the rows end at {at:#x}, not {lay.app[1]:#x}")
    return rows


def plan(rows, src, variant):
    """src/relocate_v2.tsv's rows of the variant (none without it): a grow row and its covers act when its unit has C,
    a tail row of no grower when its unit has C, the rest is inert; refused: another shape or a second list, a unit off
    the table, twice or in a groups.txt line, a cover no tail row or claimed twice, a cover moved with no C file."""
    for old in ("relocate.txt", "grown.txt"):
        if os.path.lexists(src / old):
            raise ValueError(f"src/{old}: a second list beside src/{RELOCATE}")
    path = src / RELOCATE
    if not path.is_file():
        return Plan(frozenset(), (), ())
    lines = path.read_text().split("\n")
    if len(lines) < 3 or not lines[0].startswith(RELOCATE_VERSION) or lines[1] != RELOCATE_HEADER or lines[-1]:
        raise ValueError(f"{RELOCATE}: not '{RELOCATE_VERSION}...', its header and rows")
    groups = src / "groups.txt"
    fields = [line.split() for line in groups.read_text().splitlines()] if groups.is_file() else []
    heads, members = {f[0] for f in fields if f}, {u for f in fields for u in f[1:]}
    known, grows, tails = {row.name for row in rows}, {}, []
    for n, line in enumerate(lines[2:-1], 3):
        m = RELOCATE_ROW.match(line)
        if not m or (m[3] == "tail") != (m[4] == "-"):
            raise ValueError(f"{RELOCATE} line {n}: {line[:60]!r} is not unit, variant, grow or tail, size, -, covers")
        if m[2] != variant:
            continue
        if m[1] not in known or m[1] in grows or m[1] in tails:
            raise ValueError(f"{RELOCATE} line {n}: {m[1]} is no row of the table or named twice for {variant}")
        if m[1] in members or m[3] == "tail" and m[1] in heads:
            raise ValueError(f"{RELOCATE} line {n}: {m[1]} sits in a groups.txt line")
        if m[3] == "grow":
            grows[m[1]] = m[4].split(",")
        else:
            tails.append(m[1])
    grower = {}
    for unit, covers in grows.items():
        for cover in covers:
            if cover not in tails or cover in grower:
                raise ValueError(f"{RELOCATE}: {unit} grows over {cover}, no tail row of {variant} of its own")
            grower[cover] = unit
    grown = frozenset(u for u in grows if (src / f"{u}.c").is_file())
    away, inert = set(), [f"{u} grow" for u in grows if u not in grown]
    for unit in tails:
        by = grower.get(unit)
        if by is not None and by not in grown:
            inert.append(f"{unit} tail by {by}")
        elif (src / f"{unit}.c").is_file():
            away.add(unit)
        elif by is not None:
            raise ValueError(f"{RELOCATE}: {unit} moves for {by}'s growth but has no C file (a stand-in)")
        else:
            inert.append(f"{unit} tail")
    return Plan(grown, tuple(row.name for row in rows if row.name in away), tuple(inert))


def placed(rows, src, away):
    """The objects build.sh links at stock's addresses for rows, in address order, the moved rows (away) left out: a C
    file holding the units after its own (src/groups.txt: its unit, then the units it holds) is one object over all."""
    rows = [row for row in rows if row.name not in away]
    held = {}
    groups = src / "groups.txt"
    if groups.is_file():
        for line in groups.read_text().splitlines():
            fields = tuple(line.split())
            if fields and (src / f"{fields[0]}.c").is_file():
                held[fields[0]] = fields
    places, k = [], 0
    while k < len(rows):
        names = held.get(rows[k].name, (rows[k].name,))
        part = rows[k:k + len(names)]
        if tuple(row.name for row in part) != names:
            raise ValueError(f"groups.txt: {' '.join(names)} are not consecutive rows of the table")
        places.append(Place(part[0].name, part[0].label, part[0].address, sum(row.size for row in part), names))
        k += len(names)
    return places


def fragment(places, end):
    """app_place.ld, which mot.ld includes: each object's .text.* at its address, then the app's end. An object over its
    span pushes the next one off its address, which placement.py refuses."""
    # ld also lays the code out before relaxing it, larger than linked: MAX keeps that pass from moving the location
    # counter backwards. In an output section a bare number is an offset from its start; ABSOLUTE makes it an address.
    return "".join(f". = MAX(., ABSOLUTE({p.address:#07x}));\n{p.name}.o(.text.*)\n" for p in places) \
        + f". = MAX(., ABSOLUTE({end:#07x}));\n"


def sdk(names):
    """app_sdk.ld, which mot.ld includes after app_place.ld: every other object's .text.*, the moved units' excluded."""
    return f"*(EXCLUDE_FILE({' '.join(f'{name}.o' for name in names)}) .text.*)\n" if names else "*(.text.*)\n"


def tail(names):
    """app_moved.ld, which mot.ld includes after stock's read-only data: the moved units' .text.*, so the library code
    after the app keeps stock's addresses."""
    return "".join(f"{name}.o(.text.*)\n" for name in names)


def standin(section, name, incbin):
    """One stand-in's assembly: name's label over an included image range, in its own section."""
    return "\n".join(PROLOGUE + [f'\t.section {section}, "ax", @progbits', "\t.p2align 1", f"\t.global {name}",
                                 f"{name}:", f"\t.incbin {incbin}"]) + "\n"


def main(argv):
    if len(argv) != 3:
        print("usage: gen_standins.py <stock image> <out dir>", file=sys.stderr)
        return 2
    try:
        image = pathlib.Path(argv[1]).read_bytes()
        lay = LAYOUTS.get(hashlib.sha256(image).hexdigest())
        if lay is None:
            print(f"gen_standins: {argv[1]} is neither mot_023's nor mot_022's image of 1.1.7.0", file=sys.stderr)
            return 2
        rows = units(pathlib.Path(__file__).with_name(lay.table).read_text(), lay)
        out = pathlib.Path(argv[2])
        acting = plan(rows, out / "src", lay.variant)
        places, away = placed(rows, out / "src", acting.moved), acting.moved
        named = f" ({', '.join(acting.inert)})" if acting.inert else ""
        print(f"gen_standins 0{lay.variant}: relocate rows acting: grow {len(acting.grown)}, tail {len(away)}; rows of "
              f"units not in C {len(acting.inert)}{named}, not judged")
        start, end = lay.ranges["app_text"]
        (out / "app_text.bin").write_bytes(image[start - BASE:end - BASE])
        for row in rows:
            (out / f"{row.name}.S").write_text(
                standin(f".text.{row.label}", row.label, f'"app_text.bin", {row.address - lay.app[0]}, {row.size}'))
        (out / "app_order.txt").write_text("".join(f"{row.name}\n" for row in rows))
        (out / "app_roots.txt").write_text("".join(f"{row.label}\n" for row in rows))
        (out / "variant.txt").write_text(f"{lay.variant}\n")
        (out / "app_place.ld").write_text(fragment(places, lay.app[1]))
        (out / "app_sdk.ld").write_text(sdk(away))
        (out / "app_moved.ld").write_text(tail(away))
    except (OSError, ValueError) as e:
        print(f"gen_standins: {e}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
