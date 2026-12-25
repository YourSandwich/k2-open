"""const_check.py's rows for the rfd0 reference: functions.tsv and functions_printf.tsv in its 9 columns, their known
texts (named constants) kept, `data` in the args column where tests/firmware/rfd0_compare.py compares the row as data (its
data_of), else `fn`, the other columns `-`.
usage: python3 -I firmware/rfid/const_rows.py [--check] <object>...: prints the rows; with --check, exit 0 when
const_rows.tsv beside this file holds them and 1 when it does not. Exit 2 on bad input.
"""
import pathlib
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2]))
from tests.firmware import rfd0_compare as rfd0

USAGE = "usage: const_rows.py [--check] <object>..."
HERE = pathlib.Path(__file__).resolve().parent
TABLES = (HERE / "functions.tsv", HERE / "functions_printf.tsv")
ROWS = HERE / "const_rows.tsv"
TABLE_HEADER = ["function", "address", "stock_size", "name_source", "known"]
HEADER = "# " + "\t".join(TABLE_HEADER + ["args", "ret", "fills", "stubs"])


def regular(path):
    """The path, refused unless it is a regular file (a FIFO would block the read)."""
    if not pathlib.Path(path).is_file():
        raise rfd0.InputError(f"{path}: not a regular file")
    return str(path)


def rows(paths, tables=TABLES):
    """The rows for these objects, header first; a name in two tables is refused, as rfd0_compare.py refuses it."""
    objects = [rfd0.Object(regular(path)) for path in paths]
    data = rfd0.data_of(objects, rfd0.functions_of(objects))
    lines, seen = [HEADER], set()
    for table in tables:
        for fn, (addr, size), (_, known) in rfd0.read_rows(regular(table), TABLE_HEADER, 2):
            if fn in seen:
                raise rfd0.InputError(f"{fn} is in two function tables")
            seen.add(fn)
            lines.append(f"{fn}\t{addr:#010x}\t{size:#x}\t-\t{known}\t{'data' if fn in data else 'fn'}\t-\t-\t-")
    return lines


def main(argv):
    check = argv[1:2] == ["--check"]
    paths = argv[2:] if check else argv[1:]
    if not paths:
        print(USAGE, file=sys.stderr)
        return 2
    try:
        text = "\n".join(rows(paths)) + "\n"
        if not check:
            sys.stdout.write(text)
            return 0
        committed = pathlib.Path(regular(ROWS)).read_text(encoding="utf-8")
    except (rfd0.InputError, OSError, UnicodeDecodeError) as e:
        print(f"const_rows: {e}", file=sys.stderr)
        return 2
    if committed == text:
        print(f"{ROWS.name} holds the rows of {len(paths)} objects")
        return 0
    changed = sorted({line.split("\t")[0] for line in set(text.splitlines()) ^ set(committed.splitlines())})
    print(f"{ROWS.name} does not hold the rows: {' '.join(changed) or 'their order differs'}")
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
