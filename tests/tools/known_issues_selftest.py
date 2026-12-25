"""Self-test of tests/known_issues.py: one good line passes, and each way to spoil it is named.
usage: python3 -I tests/tools/known_issues_selftest.py
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHECK = ROOT / 'tests/known_issues.py'
COLUMNS = ['id', 'part', 'kind', 'hurts', 'what', 'when', 'do', 'sure', 'where', 'mend', 'reborn', 'title', 'with']
GOOD = {'id': 'box_wrapper-1', 'part': 'box_wrapper', 'kind': 'bug', 'hurts': 'print', 'what': 'The print stops.', 'when': 'always',
        'do': 'nothing', 'sure': 'read', 'where': 'tests/known_issues.py:1 notes/issues/README.md#how-sure image:klippy/a.py:2 image:/etc/a:1',
        'mend': 'one test (1 line)', 'reborn': '', 'title': 'The print stops', 'with': ''}
SECRET = GOOD | {'what': 'Security: a length is not checked.', 'when': '', 'where': '', 'mend': ''}
# What is changed in the good line, and a piece of what the check has to say; '' is a line that must pass.
CASES: list[tuple[str, dict[str, str], str]] = [
    ('good', {}, ''),
    ('security line', SECRET, ''),
    ('kind', {'kind': 'fault'}, 'kind: "fault" is none of'),
    ('hurts', {'hurts': ''}, 'hurts: "" is none of'),
    ('sure', {'sure': 'tested'}, 'sure: "tested" is none of'),
    ('id', {'id': 'box-1'}, 'the id is not the part and a number'),
    ('part', {'id': 'nobody-1', 'part': 'nobody'}, 'no such part'),
    ('empty', {'when': ''}, 'when: empty'),
    ('too long', {'what': 'x' * 301}, 'what: longer than 300'),
    ('too long to do', {'do': 'x' * 161}, 'do: longer than 160'),
    ('too long a title', {'title': 'x' * 71}, 'title: longer than 70'),
    ('function to do', {'do': 'call stop()'}, 'do: names a function'),
    ('function', {'what': 'It calls stop() twice.'}, 'what: names a function'),
    ('dash', {'mend': 'one \u2013 two (1 line)'}, 'a long dash'),
    ('no file', {'where': 'nothing.py:1'}, 'no such file: nothing.py:1'),
    ('outside', {'where': '../x:1'}, 'no such file: ../x:1'),
    ('no line', {'where': 'tests/known_issues.py:99999'}, 'no such line'),
    ('empty line', {'where': 'klippy.md:1'}, 'no such file'),
    ('no heading', {'where': 'notes/issues/README.md#nothing'}, 'no such heading'),
    ('image line', {'where': 'image:klippy/a.py:3'}, 'no such line: image:klippy/a.py:3'),
    ('image file', {'where': 'image:/etc/b:1'}, 'no such file: image:/etc/b:1'),
    ('programs that are not here', {'where': 'closed:master-server:Control/A.c closed:keybox:'}, ''),
    ('no such program', {'where': 'closed:nobody:a.c'}, 'no such program: closed:nobody:a.c'),
    ('a line in a program that is not here', {'where': 'closed:keybox:a.c:12'}, 'no such program: closed:keybox:a.c:12'),
    ('secret with a place', SECRET | {'where': 'tests/known_issues.py:1'}, 'starts with "Security: "'),
    ('no place', {'where': ''}, 'starts with "Security: "'),
    ('secret with a way', SECRET | {'when': 'by hand'}, 'when: stays empty in a security line'),
]


def run(folder: Path, text: str, rootfs: Path) -> tuple[int, str]:
    table = folder / 'known.tsv'
    table.write_text(text, encoding='utf-8')
    done = subprocess.run([sys.executable, '-I', CHECK, table], check=False, capture_output=True, text=True,
                          env=os.environ | {'K2_ROOTFS': str(rootfs)})
    return done.returncode, done.stdout + done.stderr


def main() -> int:
    red = 0
    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        rootfs = folder / 'rootfs'
        for file, text in (('usr/share/klipper/klippy/a.py', 'one\ntwo\n'), ('etc/a', 'one\n')):
            path = rootfs / file
            path.parent.mkdir(parents=True)
            path.write_text(text)
        head, good = '\t'.join(COLUMNS), '\t'.join(GOOD.values())
        tables = [(title, f'{head}\n' + '\t'.join((GOOD | change).values()) + '\n', wanted) for title, change, wanted in CASES]
        other = {'id': 'box_wrapper-2', 'with': 'box_wrapper-1'}
        pairs = [('together', {}, other, ''), ('together with nobody', {}, other | {'with': 'box_wrapper-3'}, 'heading of its own: box_wrapper-3'),
                 ('together with itself', {}, other | {'with': 'box_wrapper-2'}, 'heading of its own: box_wrapper-2'),
                 ('together with another part', {}, other | {'id': 'mymovie-1', 'part': 'mymovie'}, ''),
                 ('together with a smaller one', {'hurts': 'nothing'}, other, 'box_wrapper-1 hurts less than this one')]
        joined = [(title, '\n'.join([head, *('\t'.join((GOOD | change).values()) for change in (one, two))]) + '\n', wanted) for title, one, two, wanted in pairs]
        tables += [('columns', good + '\n', 'the columns are not'), ('twice', f'{head}\n{good}\n{good}\n', 'this id stands twice'),
                   ('long line', f'{head}\n{good}\tmore\n', '14 columns, not 13'),
                   ('short line', f'{head}\n' + good.rsplit('\t', 3)[0] + '\n', '10 columns, not 13'),
                   ('last column cut off', f'{head}\n' + good.rsplit('\t', 1)[0] + '\n', '12 columns, not 13'),
                   *joined, ('nothing', head + '\n', '0 issues')]
        for title, text, wanted in tables:
            code, said = run(folder, text, rootfs)
            if (code == 0) != (wanted == '') or wanted not in said:
                red += 1
                print(f'{title}: exit {code}, said: {said.strip()}')
        code, said = run(folder, f'{head}\n{good}\n', folder / 'none')
        if code or '2 places in Creality\'s files not looked up' not in said:
            red += 1
            print(f'without an image: exit {code}, said: {said.strip()}')
        code, said = run(folder, f'{head}\n' + '\t'.join((GOOD | {'do': ''}).values()) + '\n', rootfs)
        if code or '1 without a word on what one can do' not in said:
            red += 1
            print(f'nothing to do: exit {code}, said: {said.strip()}')
    print(f'{len(tables) + 2} cases, {red} red')
    return 1 if red else 0


if __name__ == '__main__':
    sys.exit(main())
