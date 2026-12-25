"""cfs0's RAM-object coverage: every RAM object ours' build defines must have a data row and a RAM data verdict.
usage: python3 -I tests/firmware/fn_diff/ram_cover.py <rows.tsv> <const_check output> <object>...
Found: STT_OBJECT symbols, local or global, in an allocated writable section (.data*, .bss*) or COMMON, over the objects
given (cfs0_ram.sh gives the whole build). Stock's RAM objects ours does not build count apart as pinned rows; stock RAM
with no row is not counted. Exit 0 when something is found, each found object has a data row and an equal or DIFF
verdict and no verdict names another object; 1 otherwise, 2 bad input.
"""
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tests.firmware import rfd0_compare as rfd0

USAGE = "usage: ram_cover.py <rows.tsv> <const_check output> <object>..."
SHF_ALLOC = 0x2
SHN_COMMON = 0xFFF2
RAM = (0x20000000, 0x20007000)  # cfs0's RAM, tests/firmware/fn_diff/cfs0_fn.c's board table
VERDICT = re.compile(r"RAM data (\S+): (equal|DIFF|not judged)")
JUDGED = ("equal", "DIFF")


def ram_objects(obj):
    """The names of obj's RAM objects: data objects in an allocated writable section, or COMMON."""
    rw = SHF_ALLOC | rfd0.SHF_WRITE
    return [sym.name for sym in obj.symbols if sym.kind == rfd0.STT_OBJECT and (
        sym.shndx == SHN_COMMON or (0 < sym.shndx < len(obj.sections) and obj.sections[sym.shndx].flags & rw == rw))]


def data_rows(text):
    """name -> address of each data row in a rows file (tab fields: name, address, ..., args sixth); no case sets."""
    rows = {}
    for line in text.splitlines():
        f = line.split("\t")
        if len(f) < 6 or f[5] != "data" or "#" in f[0]:
            continue
        try:
            rows[f[0]] = int(f[1], 16)
        except ValueError:
            raise rfd0.InputError(f"row {f[0]}: address {f[1]!r} is not hex") from None
    return rows


def verdicts(text):
    """name -> 'equal', 'DIFF' or 'not judged' of each 'RAM data' line of const_check's output."""
    return {m[1]: m[2] for line in text.splitlines() if (m := VERDICT.match(line))}


def cover(found, rows, judged, total):
    """(lines, ok) for found [(object path, name)] against rows {name: address} and judged {name: verdict} over total
    objects: a line per found object short of a row or a verdict and per verdict of a name not found, then the counts;
    ok only when something was found, every found object has both and no verdict names another object."""
    lines, rowed, ruled = [], 0, 0
    for path, name in found:
        short = []
        if name in rows:
            rowed += 1
        else:
            short.append("no data row")
        if judged.get(name) in JUDGED:
            ruled += 1
        else:
            short.append("not judged" if name in judged else "no RAM data line")
        if short:
            lines.append(f"RAM object {name} ({path}): {', '.join(short)}")
    ours = {name for _, name in found}
    over = [f"RAM data {name}: {'judged' if verdict in JUDGED else 'not judged'}, not a RAM object of ours' build"
            for name, verdict in judged.items() if name not in ours]
    pinned = sum(1 for name, addr in rows.items() if RAM[0] <= addr < RAM[1] and name not in ours)
    lines += over
    lines.append(f"RAM objects: {len(found)} found in {len({p for p, _ in found})} of {total} objects, {rowed} with a "
                 f"data row, {ruled} judged; outside ours' build: {pinned} RAM data rows pinned to stock (RT-Thread, "
                 "library and app objects) and stock RAM with no row, not counted")
    return lines, bool(found) and rowed == ruled == len(found) and not over


def main(argv):
    """Print the shortfall and counts lines; return the exit status."""
    if len(argv) < 4:
        raise rfd0.InputError(USAGE)
    rows = data_rows(Path(argv[1]).read_text(encoding="utf-8"))
    judged = verdicts(Path(argv[2]).read_text(encoding="utf-8"))
    objects = [rfd0.Object(p) for p in argv[3:]]
    lines, ok = cover([(o.path, name) for o in objects for name in ram_objects(o)], rows, judged, len(objects))
    print("\n".join(lines))
    return 0 if ok else 1


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (rfd0.InputError, OSError, ValueError) as e:
        print(f"ram_cover: {e}", file=sys.stderr)
        sys.exit(2)
