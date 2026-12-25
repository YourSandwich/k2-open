"""Self-test for ms_files.py on a stock program: the table as it stands passes, and one wrong row at a time is found by
the routes that are there for it, where the others stay silent. The table's folder names the program.

usage: python3 tools/decompile/ms_files_selftest.py <elf> <export dir> <files.tsv> [--proof <parity.tsv>]...
Exit 0: every case passed; 1: a case failed; 2: the table as it stands does not pass.
"""
import contextlib
import io
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import ms_files as tool

CURA = '0x101b54\t(untagged: gcode parser, Cura)\town\theader\n'
# name, text in the table, its replacement, the routes that must object
MASTER_SERVER = [
    ('a file merged into its neighbour', '0x9eba4\tControl/DataTrackingSelfTest.c\town\tcallers\n', '',
     {'tag', 'name', 'proof'}),
    ('two files of the CFS made one', '0x188aa0\t(untagged: materials in the waste bin)\town\tconstants\n', '', {'proof'}),
    ('an untagged object left out', CURA, '', {'header'}),
    ('a boundary in the wrong place', '0xaba00\t', '0xabac8\t', {'header', 'proof'}),
    ('a C++ object without its end', '0x1500f0\t(untagged: material database reader)\tinstances\tinit\n', '', {'init'}),
    ('a boundary past a matched function', '0x103f40\t(untagged: colour distance)', '0x103fd0\t(untagged: colour distance)',
     {'proof'}),
    ('a file no function names', '0x1ae01c\tutils/stl_string.c\t', '0x1ae01c\t(untagged: strings)\t',
     {'name', 'proof'}),
    ('a header function that is none', 'helpers\t0x41938\t', 'helpers\t0x4193c\t', {'header'}),
]
DISPLAY_SERVER = [
    ('a library file merged into its neighbour', '0x1d8848\tlvgl/src/core/lv_event.c\tlibrary\tmatch\n', '',
     {'tag', 'name'}),
    ('an untagged object left out', '0x605e4\t(untagged: screen of the first start, screws)\town\theader\n', '',
     {'header', 'proof'}),
    ('a boundary before a function with texts', '0x1d73f8\tlvgl/src/core/lv_disp.c',
     '0x1d6f80\tlvgl/src/core/lv_disp.c', {'text'}),
    ('a protobuf file under another name', '0x13888\tBase/Proto/DisplayServer.pb-c.c\t', '0x13888\t(untagged)\t',
     {'tag', 'name'}),
]
WEB_SERVER = [
    ('two C++ files made one', '0x73fbc\t(untagged: the token of the live picture)\town\tproof\n', '', {'proof', 'text'}),
    ('a C++ object without its end', '0x2905c\tDataManager/DataParser.cpp\tinstances\tinit\n', '', {'init'}),
    ('a number taken for a text', 'numbers\t0xf4240\n', '', {'tag'}),
]
# cases, and the file whose count the last case changes
PROGRAMS = {'master-server': (MASTER_SERVER, 'UserMain/Main.c'),
            'display-server': (DISPLAY_SERVER, 'UserMain/ARM_Main.c'),
            'web-server': (WEB_SERVER, 'UserMain/Main.cpp')}


def run(argv: list[str]) -> tuple[int, list[str], str]:
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = tool.main(argv)
    return code, err.getvalue().splitlines(), out.getvalue()


def doc_text(counts: str, wrong: str | None) -> str:
    rows = [line.split('\t') for line in counts.splitlines() if '\town\t' in line]
    body = [f'| `{file}` | {int(n) + (file == wrong)} | x |' for file, _, n in rows]
    return '\n'.join(['| stock file | functions | x |', '|---|---|---|', *body, ''])


def main(argv: list[str]) -> int:
    if len(argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    elf, export, table_path, *proof = argv
    cases, counted_file = PROGRAMS[Path(table_path).parent.name.replace('_', '-')]
    table = Path(table_path).read_text(encoding='ascii')
    code, _, counts = run([elf, export, table_path, *proof])
    if code != 0:
        print(f'the table as it stands: exit {code}')
        return 2
    failed = 0
    with tempfile.TemporaryDirectory(dir=Path.home() / '.cache') as scratch:
        changed, doc, moved = (Path(scratch, name) for name in ('files.tsv', 'doc.md', 'parity.tsv'))
        results = []
        for name, old, new, routes in cases:
            if table.count(old) != 1:
                results.append((name, False, 'its row is not in the table once'))
                continue
            changed.write_text(table.replace(old, new), encoding='ascii')
            code, lines, _ = run([elf, export, str(changed), *proof])
            seen = {line.split(':')[0] for line in lines}
            results.append((name, code == 1 and seen == routes, f'exit {code}, routes {sorted(seen)}'))
        for name, wrong, want in (('a right document', None, 0), ('a wrong count in the document', counted_file, 1)):
            doc.write_text(doc_text(counts, wrong), encoding='ascii')
            code, lines, _ = run([elf, export, table_path, *proof, '--doc', str(doc)])
            results.append((name, code == want and len(lines) == want, f'exit {code}, {len(lines)} lines'))
        if proof:
            matched = Path(proof[1]).read_text(encoding='utf-8')
            entry = matched.partition('\nfunc\t')[2].partition('\t')[0]
            later = f'{int(entry, 16) + 4:#x}'
            moved.write_text(matched.replace(f'\nfunc\t{entry}\t', f'\nfunc\t{later}\t', 1), encoding='utf-8')
            code, lines, _ = run([elf, export, table_path, '--proof', str(moved)])
            seen = [line.split(':')[0] for line in lines]
            results.append(('a matched function that starts elsewhere', code == 1 and seen == ['proof'],
                            f'exit {code}, routes {seen}'))
        second = Path(scratch, 'second.tsv')
        text = Path(next(p for p in proof if p != '--proof')).read_text(encoding='utf-8')
        row = next(line for line in text.splitlines() if line.startswith('func\t'))
        second.write_text(text.replace(row, row[:row.rindex('\t')] + '\tAnother'), encoding='utf-8')
        code, lines, _ = run([elf, export, table_path, *proof, '--proof', str(second)])
        results.append(('a function with two names', code == 1 and [line.split(':')[0] for line in lines] == ['names'],
                        f'exit {code}, {len(lines)} lines'))
        for name, passed, detail in results:
            print(f'{"ok  " if passed else "FAIL"} {name}: {detail}')
            failed += not passed
    print(f'{len(results) - failed} of {len(results)} cases passed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
