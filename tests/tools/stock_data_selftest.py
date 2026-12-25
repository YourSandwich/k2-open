"""Selftest of how tests/display_server/stock_data.py reads programs/texts/: the characters behind a backslash, a table without the folder, and
input that does not fit is refused. It also reads the tables of this repository. No image is needed.

    python3 tests/tools/stock_data_selftest.py
"""
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / 'tests/display_server'))
import stock_data

HEAD = 'name\t' + '\t'.join(f'l{n}' for n in range(stock_data.LANGUAGES))


def line(name, *texts):
    return '\t'.join([name, *texts, *['x'] * (stock_data.LANGUAGES - len(texts))])


def read(folder, names, *lines):
    path = folder / 'texts' / 'made_up.tsv'
    path.parent.mkdir(exist_ok=True)
    path.write_text('\n'.join([HEAD, *lines, '']), encoding='utf-8')
    return stock_data.read_texts(path, set(names))


def refused(*arguments):
    try:
        read(*arguments)
    except stock_data.InputError:
        return True
    return False


def main():
    failed = checks = 0

    def check(what, right):
        nonlocal failed, checks
        checks += 1
        if not right:
            failed += 1
            print('FAILED', what)

    with tempfile.TemporaryDirectory(dir=Path.home() / '.cache') as scratch:
        folder = Path(scratch)
        check('without the folder there is no text', stock_data.read_texts(folder / 'texts' / 'made_up.tsv', {'a'}) == {})
        got = read(folder, 'ab', line('a', r'one\ntwo\tthree\\n', r'25\u202f℃', '确定', ''), line('b', ' "blank" '))
        check('a new line, a tab, a backslash', got['a'][0] == b'one\ntwo\tthree\\n')
        check('a character by its number', got['a'][1] == '25\u202f℃'.encode())
        check('other letters, and no text', got['a'][2:4] == ['确定'.encode(), b''])
        check('blanks and marks stay', got['b'][0] == b' "blank" ')
        check('a table without texts needs no file', stock_data.read_texts(folder / 'texts' / 'none.tsv', set()) == {})
        for what, names, lines in (
                ('a text the table does not name', 'a', [line('a'), line('b')]), ('a name without its text', 'ab', [line('a')]),
                ('a name twice', 'a', [line('a'), line('a')]), ('a language too few', 'a', [line('a').rsplit('\t', 1)[0]]),
                ('a language too many', 'a', [line('a') + '\tx']), ('another letter behind a backslash', 'a', [line('a', r'\x')]),
                ('a backslash at the end', 'a', [line('a', 'x\\')]), ('the end mark inside', 'a', [line('a', r'\u0000')]),
                ('half a character', 'a', [line('a', r'\ud800')]), ('an empty file', 'a', [])):
            check(what, refused(folder, names, *lines))
        (folder / 'texts' / 'made_up.tsv').write_bytes(b'name\n\xff')
        try:
            stock_data.read_texts(folder / 'texts' / 'made_up.tsv', {'a'})
            check('bytes that are no UTF-8', False)
        except stock_data.InputError:
            check('bytes that are no UTF-8', True)
    for table in sorted(ROOT.glob('programs/*/stock_data.tsv')):
        rows = [row for part in stock_data.read_table(table)[2].values() for row in part]
        names = {name for kind, _, name in rows if kind in ('texts', 'array')}
        source = stock_data.read_texts(ROOT / 'programs/texts' / f'{table.parent.name}.tsv', names)
        check(f'the texts of {table.parent.name}', source.keys() == names or not (ROOT / 'programs/texts').exists())
    print(f'{checks} checks, {failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
