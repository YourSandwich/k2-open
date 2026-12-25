"""Self-test for coverage.py: programs with their tables are covered as they say, and each hole planted in them is found at its
place and with its size.

usage: python3 -I tools/decompile/coverage_selftest.py      exit 0: every case passed; 1: one failed; 2: input it cannot read
"""
import os
import sys
from collections import Counter
from collections.abc import Callable
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import coverage as tool
from ms_func_match import MAX_ELF, Image, InputError, read_input

ROOTFS = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
TESTS = tool.ROOT / 'tests'
LIBRARY = 'usr/lib/libcrealitycloud.so'
CHANGED = 'serverInfo.tsv'
START_CODE = [(0x16aa0, 0x16bec), (0x2eec0, 0x2eed0)]  # crtbeginS.o, and stat() of the C library
TASK_EXIT = 0x184494
Texts = dict[Path, str]
Pieces = list[tool.Piece]


def load(name: str) -> tool.Program:
    return tool.Program(Image(read_input(str(ROOTFS / name), MAX_ELF), name))


def merged(pieces: Pieces) -> list[tuple[int, int]]:
    found: list[tuple[int, int]] = []
    for piece in pieces:
        if found and found[-1][1] == piece.start:
            found[-1] = found[-1][0], piece.end
        else:
            found.append((piece.start, piece.end))
    return found


def planted() -> dict[str, Callable[[], bool]]:
    """Cases on the cloud library, whose tables leave no hole."""
    program = load(LIBRARY)
    texts = {path: tool.read_text(path) for path in sorted((TESTS / 'cloud/parity').glob('*.tsv'))}
    table = TESTS / 'cloud/parity' / CHANGED
    text = texts[table]
    row = next(f for line in text.splitlines() if (f := line.split('\t'))[0] == 'func' and int(f[2], 16) - int(f[1], 16) > 64)
    line, start, end = '\t'.join(row), int(row[1], 16), int(row[2], 16)
    without = text.replace(line + '\n', '')

    def pieces(changed: str, whole: set[int] | None = None, more: Texts | None = None) -> Pieces:
        return program.pieces(tool.read_tables(texts | {table: changed} | (more or {}))[LIBRARY], [], whole)

    def size(found: Pieces) -> Counter[str]:
        count: Counter[str] = Counter()
        for piece in found:
            count[piece.cover if piece.origin == 'own' else piece.origin] += piece.end - piece.start
        return count

    before = size(pieces(text))

    def hole(changed: str, first: int, last: int, cover: str, more: Texts | None = None) -> bool:
        """This hole and no other, and every byte is still counted once."""
        found = pieces(changed, None, more)
        return program.holes(found) == [tool.Piece(first, last, 'own', cover)] and size(found).total() == before.total()

    def moved(changed: str, whole: set[int] | None, cover: str) -> bool:
        """No hole, and the function's bytes went from compared to another class."""
        found = pieces(changed, whole)
        after = size(found)
        return not program.holes(found) and after[cover] - size(pieces(text, whole))[cover] == end - start \
            and before['compared'] - after['compared'] == end - start

    other = {Path('other.tsv'): f'stock\tusr/bin/other\tsum\n{line}\n'}
    return {
        'the tables as they stand leave no hole': lambda: not program.holes(pieces(text)) and before['compared'] > 90_000,
        'the start code': lambda: merged([p for p in pieces(text) if p.origin == 'start']) == START_CODE,
        'a function without a row': lambda: hole(without, start, end, 'nobody'),
        'a row that ends too early': lambda: hole(text.replace(row[2], f'{end - 12:#x}', 1), end - 12, end, 'nobody'),
        'a row that starts too late': lambda: hole(text.replace(row[1], f'{start + 8:#x}', 1), start, start + 8, 'nobody'),
        'a function that only has a name': lambda: hole(text.replace(line, f'extern\t{row[1]}\t{row[3]}'), start, end, 'named'),
        'its row in the table of another program': lambda: hole(without, start, end, 'nobody', other),
        'a function left out with its reason': lambda: moved(f'# {row[1]}: planted\n{without}', None, 'left out'),
        'the hole in a program compared as one file': lambda: moved(without, set(), 'whole'),
        'a function that the whole file finds different': lambda: moved(without, {start}, 'left out'),
    }


def instance() -> bool:
    """A function that another one of its table calls is still compared when its own row is gone, and only then."""
    path = TESTS / 'app_server/parity/aiSetting.tsv'
    text = tool.read_text(path)
    (name, rows), = tool.read_tables({path: text}).items()
    program = load(name)
    spans = {a: b for table in rows.tables for a, b in table.funcs}
    called = next(t for a, b in spans.items() for t, _ in program.leads_to(a, b) if t in spans and t != a)
    line = next(line for line in text.splitlines() if line.startswith(f'func\t{called:#x}\t'))
    without = tool.read_tables({path: text.replace(line + '\n', '')})[name]
    return called not in program.instances(rows) and called in program.instances(without)


def virtual() -> bool:
    """condTask::taskExit(), which nothing calls by name, is compared once its table has the follow line."""
    path = TESTS / 'master_server/parity/MultiColor/materialmanager_parity.tsv'
    text = tool.read_text(path)
    program = load('usr/bin/master-server')
    plain, followed = (program.instances(tool.read_tables({path: t})['usr/bin/master-server']) for t in (text, text + 'follow\tvtables\n'))
    return TASK_EXIT not in plain and followed > plain and TASK_EXIT in followed


def generated() -> bool:
    """protobuf-c's code is found where the lists of objects have it."""
    for name in ('master-server', 'display-server'):
        program = load(f'usr/bin/{name}')
        folder = TESTS / name.replace('-', '_') / 'parity'
        wanted = [row for row in tool.object_rows(f'usr/bin/{name}', {folder / 'any'}) if row[2] == 'generated']
        if not wanted or sorted(program.generated()) != wanted:
            return False
    return True


def main() -> int:
    try:
        cases = planted() | {'a compared function without a row': instance, 'a table of virtual functions': virtual, 'generated code': generated}
        failed = 0
        for name, check in cases.items():
            passed = check()
            print(f'{"ok  " if passed else "FAIL"} {name}')
            failed += not passed
    except InputError as error:
        print(error, file=sys.stderr)
        return 2
    print(f'{len(cases) - failed} of {len(cases)} cases passed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
