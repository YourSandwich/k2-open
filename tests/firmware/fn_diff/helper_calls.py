"""The helpers of the compared functions, for cfs0.sh's automatic mutants: each file-static function of ours' image that
a named function reaches, straight or through other such functions, by a branch or by an address it loads.
usage: python3 -I tests/firmware/fn_diff/helper_calls.py <objdump -d listing> <llvm-nm -S output> <function>...
prints a line per helper: address, size, name, and the named functions that reach it, comma separated; exit 2 on a named
function the image lacks.
"""
import re
import sys
from bisect import bisect_right
from pathlib import Path

BRANCH = r"(?:b[a-z]{0,3}|cbn?z)(?:\.[nw])?\t(?:r\d+, )?([0-9a-f]+)\b"
USES = re.compile(rf"^ *([0-9a-f]+):\t[^\t]*\t(?:{BRANCH}|\.word\t0x([0-9a-f]+))", re.M)


def functions(sizes):
    """[(address, size, type, name)] of the image's functions, by address."""
    fields = (line.split() for line in sizes.splitlines())
    return sorted((int(f[0], 16), int(f[1], 16), f[2], f[3]) for f in fields if len(f) == 4 and f[2] in "tT")


def helpers(listing, sizes, wanted):
    """[(address, size, name, [wanted functions that reach it])] of the static functions, by address."""
    found = functions(sizes)
    starts = [f[0] for f in found]
    static = {f[0] for f in found if f[2] == "t"}
    calls = {start: set() for start in starts}
    for at, branch, word in USES.findall(listing):
        i = bisect_right(starts, int(at, 16)) - 1
        target = int(branch or word, 16) & ~1
        if i >= 0 and int(at, 16) < starts[i] + found[i][1] and target in static:
            calls[starts[i]].add(target)
    by_name = {f[3]: f[0] for f in found if f[2] == "T"}
    reached = {}
    for name in wanted:
        todo, seen = [by_name[name]], set()
        while todo:
            todo += (new := calls[todo.pop()] - seen)
            seen |= new
        for at in seen:
            reached.setdefault(at, []).append(name)
    return [(at, size, name, reached[at]) for at, size, _, name in found if at in reached]


def main(argv):
    if len(argv) < 4:
        print(__doc__, file=sys.stderr)
        return 2
    listing, sizes = (Path(p).read_text(encoding="utf-8") for p in argv[1:3])
    try:
        for at, size, name, by in helpers(listing, sizes, argv[3:]):
            print(f"{at:#x} {size:#x} {name} {','.join(by)}")
    except KeyError as e:
        print(f"ours has no function {e.args[0]}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
