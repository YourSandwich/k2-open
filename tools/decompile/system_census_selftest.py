"""Self-test for system_census.py on a small made-up image: the list as it stands passes, and each wrong one is refused by the
check that is there for it, with no other complaint.

usage: python3 tools/decompile/system_census_selftest.py
Exit 0: every case passed; 1: a case failed.
"""
import contextlib
import io
import os
import re
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import system_census as tool

PROGRAM = b'\x7fELF\x01\x01'.ljust(16, b'\0') + b'\x02\x00' + b'.gopclntab\0\0main.main\0\0main.write\0\0fmt.Println\0'
FILES = {'usr/bin/hub': PROGRAM, 'usr/bin/tool': PROGRAM, 'usr/share/hub/a.png': b'png', 'usr/lib/libz.so.1': PROGRAM[:16] + b'\x03\x00',
         'etc/init.d/first': b'#!/bin/sh\n', 'etc/init.d/last': b'#!/bin/sh\n',
         'usr/lib/opkg/info/hub.control': b'Package: hub\nVersion: 7\n',
         'usr/lib/opkg/info/hub.list': b'/usr/bin/hub\n/usr/bin/tool\n/usr/share/hub/a.png\n/etc/init.d/first\n/etc/init.d/last\n',
         'usr/lib/opkg/info/zlib.control': b'Package: zlib\nVersion: 1.2\n', 'usr/lib/opkg/info/zlib.list': b'/usr/lib/libz.so.1\n'}
LINKS = {'etc/rc.d/S10first': '../init.d/first', 'etc/rc.d/S20last': '../init.d/last', 'etc/rc.d/K05last': '../init.d/last'}
ROWS = [  # as in docs/system.tsv, one of each table
    'own\tservices\thub\tusr/bin/{hub,tool} etc/init.d/* pkg:hub\t-\tdoes | it\tS10\t-\t4\tnone\tmissing\tmust\twhy\tREADME.md',
    'open\tupstream\tzlib\tpkg:zlib usr/lib/opkg/**\t1.2\tpacks\t-\t-\t-\tZlib\t-\t-\t-\t-',
    'start\tstart\tfirst\t-\t-\tdoes\tS10\tnothing\t-\t-\t-\tmust\twhy\t-',
    'start\tstart\tlast\t-\t-\tdoes\tS20 K05\tnothing\t-\t-\t-\tdead\twhy\t-',
]
MORE = ''.join(f'own\tservices\t{part}\t-\t-\tdoes\t-\t-\t-\tnone\t{state}\t{need}\twhy\t-\n' for part, state, need in (
    ('kernel', 'public', 'must'), ('demo', 'missing', 'dead'), ('lamp', 'missing', 'comfort'), ('lens', 'proven', 'comfort'),
    ('ready', 'proven', 'must')))
ORDER = {'must': ['ready', 'hub', 'tool', 'kernel'], 'comfort': ['lens', 'lamp'], 'dead': ['demo']}
PAGE = ''.join(f'<!-- table: {name} -->\n<!-- end -->\n' for name in (
    'counts', 'programs / must', 'programs / comfort', 'programs / dead', 'own / services', 'open', 'start'))
# name, text in the table, its replacement, words every complaint holds
CASES = [
    ('a file in no row', ' pkg:hub', '', 'usr/share/hub/a.png: in no row'),
    ('a program in two rows', 'pkg:zlib usr/lib', 'pkg:zlib usr/bin/tool usr/lib', 'usr/bin/tool: in rows'),
    ('a program hidden behind its package', '{hub,tool}', 'hub', 'usr/bin/tool is only covered by its package'),
    ('an init script hidden behind its package', 'etc/init.d/* ', 'etc/init.d/last ', 'etc/init.d/first is only covered by its package'),
    ('a file that is not there', '{hub,tool}', '{hub,tool,gone}', 'usr/bin/gone is not in the image'),
    ('* stays in its folder', 'etc/init.d/* ', 'etc/init.d/* usr/share/* ', 'usr/share/* is not in the image'),
    ('a package that is not there', 'pkg:zlib', 'pkg:zlib pkg:gone', 'no package gone'),
    ('a wrong version', '\t1.2\t', '\t1.3\t', 'says version 1.3'),
    ('a wrong count', '\t4\tnone', '\t5\tnone', 'counted 4'),
    ('more own functions than there are', '\t4\tnone', '\t9 of 4\tnone', 'counted 4'),
    ('a wrong start number', '\tS20 K05\t', '\tS21 K05\t', 'last S2'),
    ('a script of rc.d in no row', '\n' + ROWS[3], '', 'last S20 K05 has no row'),
    ('start rows in the wrong order', '\n'.join(ROWS[2:]), '\n'.join(ROWS[:1:-1]), 'not in the order'),
    ('a linked page that is not there', 'README.md', 'docs/gone.md', 'no page docs/gone.md'),
    ('a row the page does not show', 'own\tservices', 'own\tother', 'is shown 0 times'),
]
UNREADABLE = [('a missing cell', '\tREADME.md', ''), ('an unknown state', '\tmissing\t', '\tperhaps\t'), ('an unknown need', '\tdead\t', '\tnever\t')]


def make_image(root: Path) -> None:
    for name, data in FILES.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    (root / 'etc/rc.d').mkdir()
    for name, target in LINKS.items():
        os.symlink(target, root / name)


def run(root: Path, table: str, page: str, *options: str) -> tuple[int, list[str], str]:
    """Exit code, complaints, and the page afterwards."""
    table_path, page_path = root.parent / 'system.tsv', root.parent / 'SYSTEM.md'
    table_path.write_text(table)
    page_path.write_text(page)
    errors = io.StringIO()
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(errors):
        code = tool.main([str(root), '--table', str(table_path), '--page', str(page_path), *options])
    return code, errors.getvalue().splitlines(), page_path.read_text()


def failures(root: Path) -> list[str]:
    table = '\n'.join(['\t'.join(tool.COLUMNS), *ROWS, ''])
    code, errors, page = run(root, table, PAGE, '--write')
    bad = [] if code == 0 and not errors else [f'the list as it stands: exit {code}, {errors}']
    if 'does \\| it' not in page or page.count('`tool`') != 1:
        bad.append('the page: a cell is not escaped, or a program is missing in the short list')
    if run(root, table, page)[0] != 0:
        bad.append('the written page does not pass')
    code, errors, _ = run(root, table, page.replace('packs', 'unpacks'))
    if code != 1 or len(errors) != 1 or '--write' not in errors[0]:
        bad.append(f'a table changed by hand: exit {code}, {errors}')
    short = run(root, table, PAGE.split('<!-- table: own')[0], '--write')
    if short[0] != 0 or '`hub`' not in short[2]:
        bad.append(f'a page with the short list alone: exit {short[0]}, {short[1]}')
    code, errors, page = run(root, table + MORE, PAGE, '--write')
    if code != 0 or '\nA print needs 3 parts that Creality made: 1 of the 3 are written and compared.\n' not in page:
        bad.append(f'the counts of a mixed list: exit {code}, {errors}')
    for need, names in ORDER.items():
        block = page.split(f'programs / {need} -->\n')[1].split('<!-- end -->')[0]
        if re.findall(r'^\| \[?`?(\w+)`?[] ]', block, re.MULTILINE)[1:] != names:
            bad.append(f'the order of the states under {need}: {block}')
    page = run(root, table.replace('\tmissing\tmust', '\tproven\tmust'), PAGE, '--write')[2]
    if 'A print needs 2 parts that Creality made: all 2 are written and compared.' not in page:
        bad.append('the counts when all are proven')
    for name in ('counts', 'programs / must', 'programs / comfort', 'programs / dead'):
        block = f'<!-- table: {name} -->\n<!-- end -->\n'
        for times in (0, 2):
            code, errors, _ = run(root, table, PAGE.replace(block, block * times), '--write')
            if code != 1 or not errors or not all(f'the block {name} {times} times' in error for error in errors):
                bad.append(f'{name} {times} times in the page: exit {code}, {errors}')
    for name, old, new, words in CASES:
        assert table.count(old) == 1, name
        code, errors, _ = run(root, table.replace(old, new), PAGE, '--write')
        if code != 1 or not errors or not all(words in error for error in errors):
            bad.append(f'{name}: exit {code}, {errors}')
    for name, old, new in UNREADABLE:
        assert table.count(old) == 1, name
        if run(root, table.replace(old, new), PAGE)[0] != 2:
            bad.append(f'{name}: not refused')
    (root / 'usr/bin/hub').write_bytes(PROGRAM[:20])
    if run(root, table, PAGE)[0] != 2:
        bad.append('a cut-off program: not refused')
    return bad


def main() -> int:
    with tempfile.TemporaryDirectory(prefix='system_census_') as scratch:
        root = Path(scratch, 'rootfs')
        make_image(root)
        bad = failures(root)
    for line in bad:
        print(line, file=sys.stderr)
    print(f'system_census_selftest: {len(CASES) + len(UNREADABLE) + 19} cases, {len(bad)} failed')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
