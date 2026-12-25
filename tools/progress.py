"""Count how much of Creality's closed software is written, and put the table into README.md.

    python3 -I tools/progress.py [--check]     --check changes nothing

Parts are counted from docs/system.tsv. A line stays out when the source of all its parts is missing here. Functions are counted from a program's list of source files, or from its tables of equal
functions and tests/<program>/open.tsv, which names the others. How much of a program's code they are stands in docs/coverage.tsv,
the output of tools/decompile/coverage.py. Exit 0: the README is right (or was made right); 1: --check found it out of date; 2: a
list does not read as it should.
"""
import csv
import re
import sys
from collections.abc import Callable
from functools import partial
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent
SOURCES = 'notes/protocol/{}/INVENTORY.md'
WRITTEN, OPEN = {'proven', 'unproven'}, {'missing', 'part'}
NOT_CREALITYS = {'Chip vendor (Allwinner)', 'Data and assets', 'Factory, tests and demos'}
TABLE = re.compile(r'(<!-- table: progress -->\n)(.*?)(<!-- end -->)', re.DOTALL)
SMALL = {'`upgrade-server`', '`wifi-server`', '`audio-server`', '`Monitor`', '`device_manager`', '`ubus_call`', '`wipe_data`', '`mdns`',
         '`libfmtlog-wrapper.so`', '`libCrLog.so`', '`cam_util`'}
CFS_PRO, TOUCH = 'CFS-Pro main board `cfs6`', '`gt9xxnew_ts.ko`, `tlsc6x.ko`'
CAMERA = {'`cam_app`', '`cam_sub_app`', '`ai_capture`, `capture`, `libai_capture.so`', '`libshm.so`', '`libdelivery.so`',
          '`webrtc`, `webrtc_local`'}
CAMERA_TABLES = 'cam_app', 'cam_sub_app', 'ai_capture', 'capture', 'libai_capture', 'libshm', 'libdelivery', 'webrtc', 'webrtc_local'
AI = {'`ai_engine`', '`yolo_attention`', '`EMdetection`', '`libncnn_yolov5.so` and its networks'}
COVERAGE = 'docs/coverage.tsv'
NOT_COMPARED = 'left out', 'named', 'nobody'  # of its columns
Rows = list[dict[str, str]]


class ListError(Exception):
    """A list that does not have the form this tool knows."""


def parts(root: Path) -> Rows:
    """The closed parts of Creality's own that a K2 Plus uses."""
    with open(root / 'docs/system.tsv', encoding='utf-8', newline='') as file:
        rows = [row for row in csv.DictReader(file, delimiter='\t', quoting=csv.QUOTE_NONE) if row['table'] == 'own']
    found = [r for r in rows if r['state'] in WRITTEN | OPEN and r['need'] != 'dead' and r['group'] not in NOT_CREALITYS]
    if not found:
        raise ListError('docs/system.tsv names no closed part')
    return found


def whole_parts(_: Path, rows: Rows) -> tuple[int, int]:
    return sum(row['state'] in WRITTEN for row in rows), len(rows)


def by_source_file(program: str, root: Path, _: Rows) -> tuple[int, int]:
    """Written and all functions, from the table of a program's source files."""
    name, written, total = SOURCES.format(program), 0, 0
    for line in (root / name).read_text(encoding='utf-8').splitlines():
        cells = [cell.strip() for cell in line.strip('|').split('|')]
        if len(cells) != 6 or not cells[1].isdigit():
            continue
        count = int(cells[1])
        state = next((c for c in cells[2:] if c in ('whole', 'none') or re.fullmatch(r'\d+ of \d+', c)), None)
        if state is None:
            raise ListError(f'{name}: {cells[0]} does not say how much is written')
        total += count
        written += {'whole': count, 'none': 0}.get(state, int(state.split()[0]) if state[0].isdigit() else 0)
    if not total:
        raise ListError(f'{name} has no table of source files')
    return written, total


def by_table(program: str, root: Path, rows: Rows, folders: tuple[str, ...] = ('',)) -> tuple[int, int]:
    """Equal and all functions of a program: the func lines of its tables in these folders, and with them the lines of its open.tsv."""
    tables = [path for folder in folders for path in (root / f'tests/{program}/parity' / folder).rglob('*.tsv') if path.name != 'replay.tsv']
    equal = sum(line.startswith('func\t') for path in tables for line in path.read_text(encoding='utf-8').splitlines())
    return equal, equal + still_open(root, f'tests/{program}/open.tsv', rows)


def by_server(root: Path, rows: Rows) -> tuple[int, int]:
    """Written and all functions of the servers together."""
    counts = [SERVERS[row['part']](root, [row]) for row in rows]
    return sum(written for written, _ in counts), sum(total for _, total in counts)


def still_open(root: Path, name: str, rows: Rows) -> int:
    """How many functions a list of open ones names; docs/system.tsv has to say the same of the parts."""
    path = root / name
    count = max(0, len(path.read_text(encoding='utf-8').splitlines()) - 1) if path.exists() else 0
    if (count == 0) != all(row['state'] in WRITTEN for row in rows):
        raise ListError(f'{name} names {count} functions, and docs/system.tsv says otherwise')
    return count


def compared_code(root: Path, rows: Rows) -> int:
    """How many percent of the machine code of these programs were compared, rounded down. Libraries in them do not count."""
    head, *lines = (line.split('\t') for line in (root / COVERAGE).read_text(encoding='utf-8').splitlines())
    sizes = {Path(cells[0]).name: dict(zip(head, cells, strict=True)) for cells in lines}
    programs = [name for row in rows for name in re.findall('`([^`]+)`', row['part'])]
    if missing := set(programs) - sizes.keys():
        raise ListError(f'{COVERAGE} has no line for {", ".join(sorted(missing))}')
    code = sum(int(sizes[name]['own bytes']) for name in programs)
    if not code:
        raise ListError(f'{COVERAGE} gives {", ".join(programs)} no code')
    return 100 * (code - sum(int(sizes[name][column]) for name in programs for column in NOT_COMPARED)) // code


class Line(NamedTuple):
    """A line of the table: what it is called and counts in, which parts it takes, how they are counted, and if coverage.tsv has them."""

    label: str
    unit: str
    belongs: Callable[[dict[str, str]], bool]
    count: Callable[[Path, Rows], tuple[int, int]] = whole_parts
    measured: bool = False


SERVERS = {
    '`master-server`': partial(by_source_file, 'master_server'), '`display-server`': partial(by_source_file, 'display_server'),
    '`web-server`': partial(by_table, 'web_server'), '`app-server`': partial(by_table, 'app_server'),
}


def named(*names: str) -> Callable[[dict[str, str]], bool]:
    return lambda row: row['part'] in names


LINES = [
    Line('[Klipper modules, move planner, C library](klipper/)', '', lambda row: row['group'] == "Klipper: Creality's part"),
    Line('[Firmware of the boards and the CFS](firmware/)', ' boards', lambda row: row['group'] == 'Boards' and row['part'] != CFS_PRO),
    Line('[Firmware of the CFS Pro](firmware/cfs_pro/)', '', named(CFS_PRO)),
    Line('[The four servers](programs/): prints, touch screen, network, phone app', ' functions', named(*SERVERS), by_server, True),
    Line('[Cloud library](programs/cloud/)', ' functions', named('`libcrealitycloud.so`'), partial(by_table, 'cloud'), True),
    Line('[Cameras](programs/camera/)', ' functions', named(*CAMERA), partial(by_table, 'camera', folders=CAMERA_TABLES), True),
    Line('[AI checks](programs/ai/), flow and pressure tests', ' functions', named(*AI), partial(by_table, 'ai'), True),
    Line('[Touch panel drivers](programs/touch-drivers/)', '', named(TOUCH)),
    Line('[Small services and tools](programs/)', '', lambda row: row['part'] in SMALL or row['group'] == 'Tools and scripts'),
]


def table(root: Path) -> str:
    rest, lines = parts(root), ['| Part | Rewritten |', '|---|---|']
    for line in LINES:
        mine = [row for row in rest if line.belongs(row)]
        rest = [row for row in rest if not line.belongs(row)]
        if not mine:
            raise ListError(f'docs/system.tsv has nothing for {line.label}')
        if all(row['state'] == 'missing' for row in mine):
            continue
        done, total = line.count(root, mine)
        share = f', {percent} % of the code' if line.measured and (percent := compared_code(root, mine)) < 100 else ''
        lines.append(f'| {line.label} | {done:,} of {total:,}{line.unit}{share} |')
    if rest:
        raise ListError(f'no line of the table takes {rest[0]["part"]}')
    return '\n'.join(lines) + '\n'


def main() -> int:
    arguments = sys.argv[1:]
    if arguments not in ([], ['--check']):
        print(__doc__, file=sys.stderr)
        return 2
    page = ROOT / 'README.md'
    try:
        old = page.read_text(encoding='utf-8')
        new, count = TABLE.subn(lambda m: m[1] + made + m[3], old) if (made := table(ROOT)) else (old, 0)
        if count != 1:
            raise ListError(f'README.md: the marks of the table stand there {count} times')
    except (ListError, OSError, KeyError, ValueError) as error:
        print(f'progress.py: {error}', file=sys.stderr)
        return 2
    if new == old:
        return 0
    if arguments:
        print('README.md: the table is out of date, run python3 -I tools/progress.py')
        return 1
    page.write_text(new, encoding='utf-8')
    return 0


if __name__ == '__main__':
    sys.exit(main())
