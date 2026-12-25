"""Check notes/issues/known.tsv, the list of known issues: its columns and words, and that every place it names exists.

    python3 -I tests/known_issues.py [TABLE]

A place is FILE:LINE in this repository, PAGE.md#heading, or image:FILE:LINE in Creality's files: below usr/share/klipper of the
firmware image, or anywhere in it when FILE starts with a slash. Those are looked up in K2_ROOTFS and only counted without it.
closed:PROGRAM:FILE is a program of Creality's whose source is not in this repository; FILE can be empty.
A line without a place is about something that could be misused: it names the kind and nothing else.
`with` names the issue that this one is told together with, on the page of that one.
Exit 0: all good; 1: what is wrong, one line each; 2: no such table.
"""
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMAGE = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
COLUMNS = ['id', 'part', 'kind', 'hurts', 'what', 'when', 'do', 'sure', 'where', 'mend', 'reborn', 'title', 'with']
HURTS = {word: rank for rank, word in enumerate(('danger', 'print', 'trouble', 'nuisance', 'nothing'))}
WORDS = {'kind': {'bug', 'weakness', 'better', 'feature'},
         'hurts': set(HURTS),
         'sure': {'seen', 'played', 'read'}}
PART_LISTS = 'docs/programs.md', 'docs/klippy_files.md', 'docs/system.tsv'
CODE = re.compile(r'`([^`\n]+)`')
LONGEST = {'what': 300, 'when': 200, 'do': 160, 'mend': 160, 'reborn': 220, 'title': 70}
SECRET = 'Security: '
HEADING = re.compile(r'^#+ +(.*)$', re.MULTILINE)
FUNCTION = re.compile(r'\w\(\)')


def anchor(heading: str) -> str:
    """The name GitHub gives a heading."""
    return re.sub(r'[^\w\- ]', '', re.sub(r'[`*]|\]\([^)]*\)|\[', '', heading).strip().lower()).replace(' ', '-')


def part_names() -> set[str]:
    """The names in code marks on the two pages, and in the columns with names and files of the list of programs."""
    pages = [(ROOT / name).read_text(encoding='utf-8') for name in PART_LISTS]
    columns = [' '.join(row.split('\t')[2:4]) for row in pages[2].splitlines()]
    return {word for text in CODE.findall('\n'.join(pages[:2])) + columns for word in re.split(r'[^\w.-]+', text)}


def place_error(place: str, parts: set[str]) -> str | None:
    """Why a place is not one, None when it is or cannot be looked up."""
    if place.startswith('closed:'):
        program, _, file = place.removeprefix('closed:').partition(':')
        return None if program in parts and not re.search(r':|\.\.', file) else f'no such program: {place}'
    name, _, spot = place.rpartition('#') if '.md#' in place else place.rpartition(':')
    image = name.startswith('image:')
    if image:
        if not IMAGE.is_dir():
            return None
        file = name.removeprefix('image:')
        path = IMAGE / file.lstrip('/') if file.startswith('/') else IMAGE / 'usr/share/klipper' / file
    else:
        path = ROOT / name
    if not name or '..' in path.parts or not path.is_file():
        return f'no such file: {place}'
    text = path.read_text(encoding='utf-8', errors='replace')
    if '.md#' in place:
        return None if spot in map(anchor, HEADING.findall(text)) else f'no such heading: {place}'
    lines = text.split('\n')
    if not spot.isdecimal() or not 0 < int(spot) <= len(lines) or not lines[int(spot) - 1].strip():
        return f'no such line: {place}'
    return None


def line_errors(line: dict[str, str], parts: set[str]) -> list[str]:
    """What is wrong with one issue."""
    wrong = [f'{column}: "{line[column]}" is none of {", ".join(sorted(words))}'
             for column, words in WORDS.items() if line[column] not in words]
    if not re.fullmatch(re.escape(line['part'].removesuffix('.py').removesuffix('.cfg')) + r'-[1-9]\d*', line['id']):
        wrong.append(f'the id is not the part and a number: {line["part"]}')
    if line['part'] not in parts:
        wrong.append(f'no such part on {" or ".join(PART_LISTS)}: {line["part"]}')
    wrong += [f'{column}: longer than {most} characters' for column, most in LONGEST.items() if len(line[column]) > most]
    wrong += [f'{column}: names a function' for column in ('what', 'when', 'do', 'title') if FUNCTION.search(line[column])]
    wrong += [f'{column}: blanks at an end, or a long dash' for column, text in line.items() if text != text.strip() or re.search('[–—]', text)]
    if line['what'].startswith(SECRET) != (not line['where']):
        wrong.append(f'a line without a place starts with "{SECRET}", and only such a line does')
    elif not line['where']:
        wrong += [f'{column}: stays empty in a security line' for column in ('when', 'mend') if line[column]]
    else:
        wrong += [f'{column}: empty' for column in ('what', 'when', 'mend') if not line[column]]
        wrong += filter(None, (place_error(place, parts) for place in line['where'].split(' ')))
    return wrong


def join_error(line: dict[str, str], lines: dict[str, dict[str, str]]) -> str | None:
    """Why an issue cannot be told together with the one it names, None when it can or names none."""
    if not line['with']:
        return None
    other = lines.get(line['with'])
    if other is None or other['with']:
        return f'with: not an issue with a heading of its own: {line["with"]}'
    if HURTS.get(other['hurts'], 0) > HURTS[line['hurts']]:
        return f'with: {line["with"]} hurts less than this one'
    return None


def main() -> int:
    table = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'notes/issues/known.tsv'
    if not table.is_file():
        print(f'no such table: {table}', file=sys.stderr)
        return 2
    head, *rows = [row.split('\t') for row in table.read_text(encoding='utf-8').splitlines() if not row.startswith('#')] or [[]]
    if head != COLUMNS:
        print(f'the columns are not {" ".join(COLUMNS)}')
        return 1
    parts = part_names()
    lines = {row[0]: dict(zip(COLUMNS, row, strict=True)) for row in rows if len(row) == len(COLUMNS)}
    seen: set[str] = set()
    errors, images, missing = 0, 0, 0
    for row in rows:
        if len(row) != len(COLUMNS):
            wrong = [f'{len(row)} columns, not {len(COLUMNS)}']
        else:
            line = dict(zip(COLUMNS, row, strict=True))
            wrong = line_errors(line, parts) + (['this id stands twice'] if row[0] in seen else [])
            if not wrong and (text := join_error(line, lines)):
                wrong.append(text)
            images += line['where'].count('image:')
            missing += not line['do']
        seen.add(row[0])
        errors += len(wrong)
        for text in wrong:
            print(f'{row[0]}: {text}')
    if errors:
        return 1
    unread = '' if IMAGE.is_dir() else f'; {images} places in Creality\'s files not looked up, there is no image'
    unread += f'; {missing} without a word on what one can do' if missing else ''
    print(f'{len(rows)} issues in {len({row[1] for row in rows})} parts, every place exists{unread}')
    return 0 if rows else 1


if __name__ == '__main__':
    sys.exit(main())
