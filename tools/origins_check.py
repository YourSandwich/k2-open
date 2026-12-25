"""Hold docs/origins.md against the files: where each comes from, and under which licence.

    python3 -I tools/origins_check.py [FOLDER]      (default: this repository)

It complains when no row names a file, when a row names a file that is not there, when the page leaves out a licence text, and when
the first lines of a file name another holder, or another licence than the GPL version 3, and no row for this file does. What the
list of a release leaves out is not looked at, where there is such a list.
Exit 0: in order; 1: complaints; 2: the page cannot be read.
"""
from __future__ import annotations

import re
import subprocess
import sys
import tomllib
from pathlib import Path, PurePosixPath
from typing import NamedTuple

PAGE = 'docs/origins.md'
HEAD = 12  # lines of a file that can hold its notice
BLOCK = re.compile(r'^(?:- .*(?:\n  .*)*|\| .*)$', re.M)  # a point of a list with all its lines, or a row of a table
TICK = re.compile(r'`([^`]+)`')
TOP = 'build.sh', 'README.md', 'CONTRIBUTING.md', 'LICENSE', '.gitignore'
OUTSIDE = '/', 'usr/', 'etc/', 'src/', 'extras/', 'mymodule/', 'chelper/'  # paths in Creality's image or in Klipper's tree
HOLDER = re.compile(r'(?:copyright|\(c\))\W{0,3}(?:\(c\)\W*)?(?:19|20)\d\d|copyright (?:the )?[A-Z]', re.I)
OTHER = re.compile(r'\b(?:MIT|BSD|Apache-2|LGPL|AGPL|EDL|GPL-2|public domain)\b', re.I)
TEXTS = '.md', '.tsv', '.json', '.txt'  # these speak about licences, they carry none


def braces(pattern: str) -> list[str]:
    found = re.search(r'\{([^{}]*)\}', pattern)
    if not found:
        return [pattern]
    return [full for one in found[1].split(',') for full in braces(pattern[:found.start()] + one + pattern[found.end():])]


def fits(path: str, pattern: str) -> bool:
    if pattern.endswith('/'):
        return path.startswith(pattern)
    return PurePosixPath(path).full_match(pattern) if '*' in pattern else path == pattern


def files_of(root: Path) -> list[str]:
    """The files that go out: the tracked ones without what the release leaves out, or all where there is no git."""
    if (root / '.git').exists():
        listed = subprocess.run(['git', '-C', root, 'ls-files', '-z'], capture_output=True, check=True, text=True).stdout.split('\0')
        files = [f for f in listed if f and (root / f).is_file()]
    else:
        files = [str(p.relative_to(root)) for p in root.rglob('*') if p.is_file()]
    tree = root / 'tools' / 'release' / 'tree.toml'
    if tree.is_file():
        groups = tomllib.loads(tree.read_text())['group']
        out = [pattern for group in groups if group['part'] == 'left out' for pattern in group['paths']]
        files = [f for f in files if not any(fits(f, pattern) for pattern in out)]
    return sorted(files)


class Row(NamedTuple):
    line: int
    paths: list[str]
    text: str


def rows_of(page: str) -> list[Row]:
    """What the page says about files: the points of the list at its top, and the rows of its tables."""
    rows = []
    for found in BLOCK.finditer(page):
        number, block = page.count('\n', 0, found.start()) + 1, found[0]
        named = block.split(' | ')[0] if block.startswith('|') else block.split(': ')[0]
        ticks = [path for tick in TICK.findall(named) if ' ' not in tick for path in braces(tick)]
        paths = [path for path in ticks if ('/' in path or path in TOP) and not path.startswith(OUTSIDE)]
        if paths:
            rows.append(Row(number, paths, block))
    return rows


def complaints(root: Path) -> list[str]:
    files, rows, said = files_of(root), rows_of((root / PAGE).read_text()), []
    for row in rows:
        said += [f'{PAGE}:{row.line}: {path} is not here' for path in row.paths if not any(fits(f, path) for f in files)]
    for file in files:
        mine = [row for row in rows if any(fits(file, path) for path in row.paths)]
        if not mine:
            said.append(f'{file}: {PAGE} does not name it')
        elif PurePosixPath(file).name.startswith('LICENSE'):
            if not any(file in row.paths for row in mine):
                said.append(f'{file}: a licence text that {PAGE} does not name')
        elif not file.endswith(TEXTS):
            with (root / file).open('rb') as opened:
                head = b''.join(opened.readline(400) for _ in range(HEAD)).decode('utf-8', 'replace')
            holder, other = HOLDER.search(head), OTHER.search(head)
            if holder and not any('copyright' in row.text.lower() for row in mine):
                said.append(f'{file}: its first lines say "{holder[0]}", and no row for it names a holder')
            if other and not any(other[0].lower() in row.text.lower() for row in mine):
                said.append(f'{file}: its first lines say "{other[0]}", and no row for it does')
    return said


def main() -> int:
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent
    try:
        said = complaints(root)
    except (OSError, UnicodeDecodeError, tomllib.TOMLDecodeError, KeyError) as error:
        print(f'origins_check.py: {error}', file=sys.stderr)
        return 2
    print(*said, f'{len(files_of(root))} files, {len(said)} complaints', sep='\n')
    return bool(said)


if __name__ == '__main__':
    sys.exit(main())
