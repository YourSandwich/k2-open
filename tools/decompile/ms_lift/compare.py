"""Compare an already built object with stock, function by function; what static_parity.py checks, without its build.

    python3 compare.py TABLE OBJECT_DIR [NAME...]     the functions that differ; with names, their listing differences

Exit 0: all the same; 1: some differ.
"""
import difflib
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import paths

sys.path.insert(0, str(paths.ROOT / 'tests/master_server'))
import static_parity


def plain(check, listing, symbol=None):
    """The listing without what only a shift changes: distances of jumps and constants, and the constants behind the code."""
    out = []
    for line in listing:
        call = re.fullmatch(r'bl \+(-?0x[0-9a-f]+)', line)
        if call and symbol:    # a call inside the object
            unit, section, start, _ = check.ours.defs[symbol]
            name = check.ours.at(unit, section, start + int(call[1], 16))
            line = f'bl {check.ours.pretty.get(name, name)}'
        if not re.match(r'(andeq|strdeq|ldrdeq|muleq|ldrheq|strheq|\.word|@)', line):
            out.append(re.sub(r'\[pc, #-?\d+\]', '[pc]', re.sub(r'^(b[a-z]*) \+.*', r'\1', line)))
    return out


def main():
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    check, wanted = static_parity.Check(sys.argv[1]), sys.argv[3:]
    check.read_stock()
    check.objpaths = [Path(sys.argv[2]) / f'{Path(s).stem}.o' for s in check.sources]
    check.ours = static_parity.Ours(check.objpaths)
    symbols = {check.ours.pretty.get(s, s): s for s in check.ours.defs}
    same = 0
    for start, end, name in check.funcs:
        if name not in symbols:
            print(f'{name}: not built')
            continue
        size = check.ours.defs[symbols[name]][3]
        try:
            difference = check.compare(start, symbols[name], min(size, end - start))
        except ValueError as e:    # our initialised data where stock has some without contents
            difference = 0, str(e)
        if difference is None and size == end - start:
            same += 1
        elif not wanted:
            at, what = difference or (min(size, end - start), 'the longer one goes on')
            print(f'{name}: {start:#x} +{at:#x}: {what[:110]} (stock {end - start:#x}, ours {size:#x} bytes)')
        elif name in wanted:
            stock, ours = check.listing(start, end, symbols[name])
            changes = difflib.unified_diff(plain(check, stock), plain(check, ours, symbols[name]), lineterm='', n=2)
            print(f'===== {name}', *list(changes)[2:], sep='\n')
    print(f'{same} of {len(check.funcs)} functions the same')
    return 0 if same == len(check.funcs) else 1


if __name__ == '__main__':
    sys.exit(main())
