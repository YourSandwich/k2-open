"""Self-test of tools/progress.py on a small made-up repository: what it counts, when it calls the README out of date, and lists
it refuses. MUTANTS break one spot of the tool each and must turn at least one case red.
usage: python3 -I tests/tools/progress_selftest.py
"""
import subprocess
import sys
import tempfile
from pathlib import Path

TOOL = Path(__file__).resolve().parents[2] / 'tools/progress.py'
HEAD = ('table', 'group', 'part', 'state', 'need')
KLIPPER, BOARDS, SERVERS, TOOLS, CAMERA = "Klipper: Creality's part", 'Boards', "Creality's services", 'Tools and scripts', 'Camera and AI'
KERNEL = 'Boot chain and kernel'
PICTURES = '`ai_capture`, `capture`, `libai_capture.so`'
ROWS = [
    ('own', KERNEL, '`gt9xxnew_ts.ko`, `tlsc6x.ko`', 'proven', 'comfort'),
    ('own', KLIPPER, '`box_wrapper`', 'proven', 'must'),
    ('own', KLIPPER, '`prtouch_v1_wrapper`', 'missing', 'dead'),
    ('own', BOARDS, 'motor board', 'proven', 'must'),
    ('own', BOARDS, 'CFS-Pro main board `cfs6`', 'part', 'comfort'),
    ('own', SERVERS, '`master-server`', 'proven', 'comfort'),
    ('own', SERVERS, '`display-server`', 'part', 'comfort'),
    ('own', SERVERS, '`Monitor`', 'unproven', 'comfort'),
    ('own', TOOLS, '`mcu_util`', 'proven', 'must'),
    ('own', SERVERS, '`web-server`', 'part', 'comfort'),
    ('own', SERVERS, '`app-server`', 'proven', 'comfort'),
    ('own', SERVERS, '`libcrealitycloud.so`', 'proven', 'comfort'),
    ('own', CAMERA, '`cam_app`', 'proven', 'comfort'),
    ('own', CAMERA, PICTURES, 'proven', 'comfort'),
    ('own', CAMERA, '`webrtc`, `webrtc_local`', 'proven', 'comfort'),
    ('own', CAMERA, '`ai_engine`', 'proven', 'comfort'),
    ('own', CAMERA, '`EMdetection`', 'part', 'comfort'),
    ('own', CAMERA, '`cam_util`', 'proven', 'comfort'),
    ('own', CAMERA, '`auto_uvc.sh`', 'source', 'comfort'),
    ('own', 'Chip vendor (Allwinner)', '`libcedarc.so`', 'missing', 'comfort'),
    ('start', '', 'S99', 'missing', 'must'),
]
LIST = '| File | Functions | a | b | c | How far |\n|---|---|---|---|---|---|\n| `x.c` | {} | - | - | - | {} |\n| `y.c` | 1000 | - | - | - | whole |\n'
TABLES = {
    'web_server/parity/Main.tsv': '# func\nsource\tx.cpp\nfunc\t0x10\t0x20\tmain\nextern\t0x30\tfunc\n',
    'web_server/parity/more/Router.tsv': 'func\t0x20\t0x30\tgo\nfunc\t0x30\t0x40\tstop\n',
    'web_server/parity/more/replay.tsv': 'func\tanother kind of table\n',
    'web_server/open.tsv': 'address\tname\tsource\topen\n0x40\tupload\tx.cpp\tone jump\n0x50\tlist\tx.cpp\tnot written\n',
    'app_server/parity/main.tsv': 'func\t0x10\t0x20\tmain\n',
    'cloud/parity/crc.tsv': 'func\t0x10\t0x20\tcrc\n',
    'camera/parity/cam_app/video.tsv': 'func\t0x10\t0x20\tmain\n',
    'camera/parity/webrtc/main.tsv': 'func\t0x10\t0x20\tmain\nfunc\t0x20\t0x30\tsend\n',
    'camera/parity/webrtc_local/main.tsv': 'func\t0x10\t0x20\tmain\n',
    'camera/parity/cam_util/main.tsv': 'func\t0x10\t0x20\tmain\n',
    'ai/parity/ai_engine.main.tsv': 'func\t0x10\t0x20\tmain\n',
    'ai/open.tsv': 'address\tname\tsource\topen\n0x40\tfit\tx.cpp\tone jump\n',
}
COVERAGE = ('program\town bytes\tcompared\tinstance\tleft out\twhole\tnamed\tnobody\tcovered\tnot own\n'
            'usr/bin/master-server\t1000\t900\t60\t0\t40\t0\t0\t100.0 %\t50\nusr/bin/display-server\t1000\t600\t0\t100\t0\t200\t100\t60.0 %\t50\n'
            'usr/bin/web-server\t1000\t999\t0\t0\t0\t0\t1\t99.9 %\t50\nusr/bin/app-server\t8\t8\t0\t0\t0\t0\t0\t100.0 %\t0\n'
            'usr/lib/libcrealitycloud.so\t8\t4\t0\t4\t0\t0\t0\t50.0 %\t0\nusr/bin/cam_app\t300\t300\t0\t0\t0\t0\t0\t100.0 %\t0\n'
            'usr/bin/ai_capture\t50\t50\t0\t0\t0\t0\t0\t100.0 %\t0\nusr/bin/capture\t50\t0\t0\t0\t0\t50\t0\t0.0 %\t0\n'
            'usr/lib/libai_capture.so\t100\t50\t0\t0\t0\t0\t50\t50.0 %\t0\n'
            'usr/bin/webrtc\t100\t100\t0\t0\t0\t0\t0\t100.0 %\t0\nusr/bin/webrtc_local\t100\t50\t0\t0\t0\t0\t50\t50.0 %\t0\n'
            'usr/bin/ai_engine\t100\t70\t0\t0\t0\t0\t30\t70.0 %\t0\nusr/bin/EMdetection\t100\t10\t10\t0\t0\t0\t80\t20.0 %\t0\n')
README = 'Words.\n<!-- table: progress -->\n{}<!-- end -->\nMore words.\n'
WANTED = [' | 1 of 1 |', ' | 1 of 1 boards |', ' | 0 of 1 |', ' | 2,018 of 2,026 functions, 86 % of the code |', ' | 1 of 1 functions, 50 % of the code |',
          ' | 4 of 4 functions, 78 % of the code |', ' | 1 of 2 functions, 45 % of the code |', ' | 1 of 1 |', ' | 3 of 3 |']
MUTANTS = [
    ("if all(row['state'] == 'missing' for row in mine):", "if any(row['state'] == 'missing' for row in mine):"),
    ("if all(row['state'] == 'missing' for row in mine):", 'if False:'),
    ("r['need'] != 'dead'", 'True'),
    ("{'proven', 'unproven'}, {'missing', 'part'}", "{'proven'}, {'missing', 'part', 'unproven'}"),
    ("if row['table'] == 'own'", 'if True'),
    ("r['group'] not in NOT_CREALITYS", 'True'),
    ("rest = [row for row in rest if not line.belongs(row)]", 'pass'),
    ("'none': 0", "'none': count"),
    ('int(state.split()[0])', 'int(state.split()[2])'),
    ('    if new == old:\n        return 0\n', ''),
    ('if count != 1:', 'if False:'),
    ('        if state is None:\n', '        if False:\n'),
    ("if path.name != 'replay.tsv'", ''),
    ("rglob('*.tsv')", "glob('*.tsv')"),
    ("f'tests/{program}/parity' / folder", "f'tests/{program}/parity'"),
    ("'webrtc', 'webrtc_local'\n", "'webrtc'\n"),
    ('    if rest:\n', '    if False:\n'),
    ('(root, [row])', '(root, rows)'),
    ('(root, mine)) < 100', '(root, mine)) < 101'),
    ('.splitlines()) - 1)', '.splitlines()))'),
    ('equal, equal + still_open(', 'equal, equal + 0 * still_open('),
    ('    if (count == 0) !=', '    if False and (count == 0) !='),
    ("'left out', 'named', 'nobody'", "'named', 'nobody'"),
    ("'left out', 'named', 'nobody'", "'left out', 'nobody'"),
    ("'left out', 'named', 'nobody'", "'left out', 'named'"),
    ('for column in NOT_COMPARED)) // code', 'for column in NOT_COMPARED)) // code + 1'),
    ("sum(int(sizes[name]['own bytes']) for name in programs)", "int(sizes[programs[0]]['own bytes'])"),
    ('    if missing := set(programs) - sizes.keys():', '    if missing := set():'),
    ('    if not code:\n', '    if False:\n'),
]


def without_source(*kept):
    """The rows of a repository without the source of Creality's programs and of the CFS Pro's firmware; `kept` is there all the same."""
    gone = [row for row in ROWS if row[1] in (SERVERS, TOOLS, CAMERA) or 'cfs6' in row[2]]
    return [(*row[:3], 'missing', row[4]) if row in gone and row[3] != 'source' and row[2] not in kept else row for row in ROWS]


def tree(root, rows=ROWS, master=LIST.format(10, 'whole'), display=LIST.format(10, '4 of 10'), readme=README.format(''), tables=TABLES, coverage=COVERAGE):
    (root / 'tools').mkdir(parents=True)
    for name, text in (('master_server', master), ('display_server', display)):
        if text:
            (root / 'notes/protocol' / name).mkdir(parents=True)
            (root / 'notes/protocol' / name / 'INVENTORY.md').write_text(text)
    for name, text in tables.items():
        (root / 'tests' / name).parent.mkdir(parents=True, exist_ok=True)
        (root / 'tests' / name).write_text(text)
    (root / 'docs').mkdir()
    (root / 'docs/system.tsv').write_text('\n'.join('\t'.join(row) for row in (HEAD, *rows)) + '\n')
    if coverage:
        (root / 'docs/coverage.tsv').write_text(coverage)
    (root / 'README.md').write_text(readme)


def failures(source):
    """Names of the cases that do not come out as wanted for this text of the tool."""
    bad = []
    with tempfile.TemporaryDirectory() as scratch:

        def case(name, status, check=lambda root, said: True, again=False, arguments=(), **parts):
            root = Path(scratch) / name.replace(' ', '_')
            tree(root, **parts)
            (root / 'tools/progress.py').write_text(source)
            for _ in range(1 + again):
                run = subprocess.run([sys.executable, '-I', root / 'tools/progress.py', *arguments], capture_output=True, text=True, timeout=30)
                arguments = ('--check',) if again else arguments
            if run.returncode != status or not check(root, run.stdout + run.stderr):
                bad.append(name)

        def counted(root, _):
            rows = [line for line in (root / 'README.md').read_text().splitlines() if line.startswith('| ')][1:]
            return len(rows) == len(WANTED) and all(line.endswith(end) for line, end in zip(rows, WANTED, strict=True))

        def lines(*wanted):
            return lambda root, _: [line.rpartition('](')[2] for line in (root / 'README.md').read_text().splitlines() if line.startswith('| [')] == [*wanted]

        def untouched(root, _):
            return (root / 'README.md').read_text() == README.format('')

        case('counts', 0, counted)
        case('words around the table stay', 0, lambda root, _: (t := (root / 'README.md').read_text()).startswith('Words.\n') and t.endswith('-->\nMore words.\n'))
        case('a second run finds it right', 0, again=True)
        case('check finds it out of date and changes nothing', 1, untouched, arguments=('--check',))
        case('a file not begun counts as none', 0, lambda root, _: '2,014 of 2,026 functions' in (root / 'README.md').read_text(), display=LIST.format(10, 'none'))
        case('a file without a state', 2, lambda _, said: 'x.c' in said, display=LIST.format(10, 'some'))
        case('no marks', 2, lambda _, said: 'marks' in said, readme='Words.\n')
        case('marks twice', 2, lambda _, said: '2 times' in said, readme=README.format('') * 2)
        case('no closed part', 2, untouched, rows=[ROWS[-1]])
        case('no board', 2, lambda _, said: 'firmware' in said, rows=[row for row in ROWS if row[1] != BOARDS])
        case('a part that no line takes', 2, lambda _, said: 'takes `new-server`' in said, rows=[*ROWS, ('own', SERVERS, '`new-server`', 'missing', 'comfort')])
        case('open functions of a part called whole', 2, lambda _, said: 'app_server/open.tsv names 1' in said,
             tables=TABLES | {'app_server/open.tsv': TABLES['ai/open.tsv']})
        case('a part not whole without its open functions', 2, lambda _, said: 'web_server/open.tsv names 0' in said,
             tables={name: text for name, text in TABLES.items() if name != 'web_server/open.tsv'})
        case('a program without a measured size', 2, lambda _, said: 'no line for cam_app' in said, coverage=COVERAGE.replace('/cam_app', '/cam_sub_app'))
        case('a program without code', 2, lambda _, said: 'libcrealitycloud.so no code' in said, coverage=COVERAGE.replace('cloud.so\t8\t4\t0\t4', 'cloud.so\t0\t0\t0\t0'))
        case('a program compared whole needs no share', 0, lambda root, _: '(programs/cloud/) | 1 of 1 functions |' in (root / 'README.md').read_text(),
             coverage=COVERAGE.replace('cloud.so\t8\t4\t0\t4', 'cloud.so\t8\t8\t0\t0'))
        case('a size that is no number', 2, untouched, coverage=COVERAGE.replace('\t300\t', '\tmany\t', 1))
        no_lists = {'master': '', 'display': '', 'tables': {}, 'coverage': ''}
        case('without the source of the programs', 0, lines('klipper/) | 1 of 1 |', 'firmware/) | 1 of 1 boards |', 'programs/touch-drivers/) | 1 of 1 |'),
             rows=without_source(), **no_lists)
        case('one small program is there', 0, lambda root, _: '(programs/) | 1 of 3 |' in (root / 'README.md').read_text(),
             rows=without_source('`mcu_util`'), **no_lists)
        case('an unknown option', 2, untouched, arguments=('--fast',))
    return bad


def main():
    source = TOOL.read_text()
    bad = failures(source)
    survived = []
    for old, new in MUTANTS:
        if source.count(old) != 1:
            survived.append(f'does not apply: {old}')
        elif not failures(source.replace(old, new)):
            survived.append(old)
    print(*(f'FAIL {name}' for name in bad), *(f'SURVIVED {name}' for name in survived), sep='\n', end='\n' if bad or survived else '')
    print(f'progress_selftest: 20 cases, {len(bad)} failed; {len(MUTANTS)} mutants, {len(survived)} survived')
    return bool(bad or survived)


if __name__ == '__main__':
    sys.exit(main())
