"""Fill in how much of display-server is written: the column "rewritten" of notes/protocol/display_server/INVENTORY.md and
the sentences with the totals there, counted from the tables in tests/display_server/parity/.

    python3 -I tests/display_server/written.py [--check] [ROOT]     --check writes nothing

Exit 0: the page is right (or was made right); 1: --check found it is not; 2: the page or a table does not read as it should.
"""
import re
import sys
from bisect import bisect_right
from pathlib import Path

INVENTORY = 'notes/protocol/display_server/INVENTORY.md'
FILES = 'tests/display_server/files_1.1.8.0.tsv'


class PageError(Exception):
    """A page or table that does not have the form this tool knows."""


def proven(root: Path) -> tuple[set[int], int]:
    """The addresses of all functions with a table, and how many of them come out of programs/master_server/."""
    found, shared = set(), 0
    for table in sorted((root / 'tests/display_server/parity').glob('*/parity.tsv')):
        rows = [line.split('\t') for line in table.read_text().splitlines() if not line.startswith('#')]
        sources = [row[1] for row in rows if row[0] == 'source']
        functions = {int(row[1], 16) for row in rows if row[0] == 'func'}
        if not sources or not functions:
            raise PageError(f'{table}: no source or no function')
        if found & functions:
            raise PageError(f'{table}: {min(found & functions):#x} stands in another table, too')
        found |= functions
        shared += len(functions) if sources[0].startswith('programs/master_server/') else 0
    return found, shared


def by_file(root: Path, functions: set[int]) -> dict[str, int]:
    """file name of stock -> how many of the functions lie in its range"""
    rows = [line.split('\t') for line in (root / FILES).read_text().splitlines() if line.startswith('0x')]
    starts = [int(row[0], 16) for row in rows]
    count: dict[str, int] = {}
    for address in functions:
        at = bisect_right(starts, address) - 1
        if at < 0 or rows[at][2] != 'own':
            raise PageError(f'{address:#x} lies in no file of stock')
        count[rows[at][1]] = count.get(rows[at][1], 0) + 1
    return count


def column(page: str, count: dict[str, int]) -> tuple[str, int]:
    """The page with the column filled in, and the number of functions its rows have together."""
    out, total, left = [], 0, dict(count)
    for line in page.split('\n'):
        cells = line.split(' | ')
        if len(cells) == 6 and cells[1].isdigit():
            name, functions = cells[0].removeprefix('| ').strip('`'), int(cells[1])
            done = left.pop(name, 0)
            if done > functions:
                raise PageError(f'{name}: {done} functions have a table, the page counts {functions}')
            cells[4] = 'none' if not done else 'whole' if done == functions else f'{done} of {functions}'
            total += functions
            line = ' | '.join(cells)
        out.append(line)
    if left:
        raise PageError(f'{INVENTORY} has no row for {", ".join(sorted(left))}')
    return '\n'.join(out), total


def replaced(page: str, name: str, sentence: str, *numbers: int) -> str:
    """The page with the numbers in the sentence, each a # in it. Its lines may break at any blank."""
    pattern = re.escape(sentence).replace(r'\ ', r'\s+').split(r'\#')
    found = re.findall(r'\d+'.join(pattern), page)
    if len(found) != 1:
        raise PageError(f'{name}: the sentence with the total stands there {len(found)} times')
    left = iter(numbers)
    return page.replace(found[0], re.sub(r'\d+', lambda _: str(next(left)), found[0]))


def pages(root: Path) -> dict[str, str]:
    """The text the page must have."""
    functions, shared = proven(root)
    count = by_file(root, functions)
    inventory, total = column((root / INVENTORY).read_text(), count)
    done = len(functions)
    inventory = replaced(inventory, INVENTORY, '# functions (# %) in # files are rewritten, # of them in the files it shares',
                         done, 100 * done // total, len(count), shared)
    inventory = replaced(inventory, INVENTORY, '`tests/display_server/parity/`. # are missing', total - done)
    return {INVENTORY: inventory}


def main() -> int:
    arguments = sys.argv[1:]
    check = '--check' in arguments
    roots = [a for a in arguments if a != '--check']
    if len(roots) > 1 or any(a.startswith('-') for a in roots):
        print(__doc__, file=sys.stderr)
        return 2
    root = Path(roots[0]) if roots else Path(__file__).resolve().parents[2]
    try:
        wanted = pages(root)
    except (PageError, OSError, ValueError, IndexError) as e:
        print(f'written.py: {e}', file=sys.stderr)
        return 2
    stale = [name for name, text in wanted.items() if (root / name).read_text() != text]
    for name in stale:
        print(f'{name}: {"not up to date" if check else "filled in"}')
        if not check:
            (root / name).write_text(wanted[name])
    return 1 if check and stale else 0


if __name__ == '__main__':
    sys.exit(main())
