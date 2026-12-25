"""Check docs/system.tsv, the list of every part of a stock image, against the image, and write its tables into the pages.

    python3 tools/decompile/system_census.py <rootfs> [--table docs/system.tsv] [--page docs/programs.md]... [--write] [--draw N]

What must hold: each file of the image lies in exactly one row of the tables 'own' and 'open'; an own row names its programs,
libraries, kernel modules and init scripts by path, never through their package; an open row's version is the one of its first
package; a function count is the one counted here; the rows of the table 'start' are the links of etc/rc.d, in their order; the
page's tables are the ones this file makes, and each linked page exists. --write makes the tables first. --draw prints N random
files with their rows, to be read against the image by hand.

A file pattern is a path in the image with *, ** (also across folders), {a,b}, or pkg:NAME, the files of that package which no
path names. Functions are counted in .text: called addresses, unwind entries, and prologues traced back to the end of the code
before them. That is 6739 for master-server, where another count gave 6784. 'A of B' says that A of the B are Creality's.
In a Go program the functions of its own packages are counted by name.
Exit 0: all hold; 1: a disagreement, each printed; 2: input it cannot read.
"""
import argparse
import os
import random
import re
import sys
from collections import Counter
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from ms_func_match import MAX_ELF, MAX_TSV, Image, InputError, branch_target, read_input

COLUMNS = ('table', 'group', 'part', 'files', 'version', 'does', 'start', 'talks', 'functions', 'licence', 'state', 'need', 'why',
           'page')
TABLES = ('own', 'open', 'start')
STATES = {'proven': 'written and compared', 'unproven': 'written', 'part': 'partly written', 'missing': 'not here',
          'source': 'readable in the image', 'public': 'comes with your Linux', '-': '-'}
SHORT = {'proven': 'written and compared', 'unproven': 'written', 'part': 'partly written', 'missing': 'not here',
         'public': 'comes with your Linux'}
NEEDS = {'must': '**must**', 'comfort': 'comfort', 'dead': 'not needed', '-': '-'}
LISTED = ('must', 'comfort', 'dead')
REPOSITORY = Path(__file__).resolve().parents[2]
PACKAGES = 'usr/lib/opkg/info'
DATA_GROUP = 'Data and assets'  # no program and no board: not in the short list
ELF_KINDS = {1: 'object', 2: 'program', 3: 'library'}
NAMED_KINDS = ('object', 'program', 'library', 'module', 'init')
COUNT = re.compile(r'(?:([0-9]+) of )?([0-9]+)')
RC_LINK = re.compile(r'([SK])([0-9]{2})(.+)')
GO_OWN = re.compile(rb'\0((?:main\.|dev_agent/)[!-~]{1,200})(?=\0)')
GO_MARK = b'.gopclntab\0'
BRACES = re.compile(r'\{([^{}]*)\}')
MARK = re.compile(r'(<!-- table: (counts|numbers|open|start|(?:programs|own) / [^>]+?) -->\n)(.*?)(<!-- end -->)', re.DOTALL)
RETURNS = (0xE12FFF1E, 0xE49DF004)  # bx lr; pop {pc}
FILLERS = (0xE320F000, 0xE1A00000)  # nop; mov r0, r0


@dataclass(frozen=True)
class Row:
    line: int
    table: str
    group: str
    part: str
    files: tuple[str, ...]
    version: str
    does: str
    start: str
    talks: str
    functions: str
    licence: str
    state: str
    need: str
    why: str
    page: str


def expand_braces(pattern: str) -> list[str]:
    found = BRACES.search(pattern)
    if found is None:
        return [pattern]
    return [text for choice in found[1].split(',')
            for text in expand_braces(pattern[:found.start()] + choice + pattern[found.end():])]


def path_matcher(pattern: str) -> re.Pattern[str]:
    parts = re.split(r'(\*\*|\*)', pattern)
    return re.compile(''.join({'**': '.*', '*': '[^/]*'}.get(part, re.escape(part)) for part in parts))


def read_text(path: str) -> str:
    try:
        return read_input(path, MAX_TSV).decode()
    except UnicodeDecodeError as error:
        raise InputError(f'{path}: not UTF-8 ({error.reason})') from error


def read_table(path: str) -> list[Row]:
    lines = read_text(path).split('\n')
    if lines[0].split('\t') != list(COLUMNS):
        raise InputError(f'{path}: header is not {" ".join(COLUMNS)}')
    rows = []
    for number, line in enumerate(lines[1:], 2):
        if not line:
            continue
        cells = line.split('\t')
        if len(cells) != len(COLUMNS) or not all(cells):
            raise InputError(f'{path}:{number}: not {len(COLUMNS)} filled cells')
        table, group, part, files, *rest = cells
        row = Row(number, table, group, part, () if files == '-' else tuple(files.split()), *rest)
        if row.table not in TABLES or row.state not in STATES or row.need not in NEEDS:
            raise InputError(f'{path}:{number}: unknown table, state or need')
        rows.append(row)
    return rows


def kind_of(root: str, path: str) -> str:
    full = os.path.join(root, path)
    try:
        with open(full, 'rb') as file:
            head = file.read(18)
    except OSError as error:
        raise InputError(f'{path}: {error.strerror}') from error
    if path.startswith('etc/init.d/'):
        return 'init'
    if head[:4] == b'\x7fELF' and len(head) == 18:
        return 'module' if path.endswith('.ko') else ELF_KINDS.get(head[16], 'program')
    return 'script' if head[:2] == b'#!' else 'file'


def read_image(root: str) -> dict[str, str]:
    """Every regular file of the image with its kind. Links are left out: what they point at is listed itself."""
    kinds = {}
    for folder, _, names in os.walk(root):
        for name in names:
            full = os.path.join(folder, name)
            if os.path.isfile(full) and not os.path.islink(full):
                path = os.path.relpath(full, root)
                kinds[path] = kind_of(root, path)
    if not kinds:
        raise InputError(f'{root}: no files')
    return kinds


def read_packages(root: str) -> tuple[dict[str, str], dict[str, str]]:
    """The package of each file and the version of each package, from the image's own package data."""
    owner, version = {}, {}
    for listing in sorted(Path(root, PACKAGES).glob('*.list')):
        control = read_text(str(listing.with_suffix('.control')))
        found = re.search(r'^Version: *(\S+)$', control, re.MULTILINE)
        version[listing.stem] = found[1] if found else ''
        owner |= {line.lstrip('/'): listing.stem for line in read_text(str(listing)).splitlines()}
    if not owner:
        raise InputError(f'{root}: no package data in {PACKAGES}')
    return owner, version


def claim(rows: list[Row], kinds: dict[str, str], owner: dict[str, str]) -> tuple[dict[str, list[Row]], list[str]]:
    """The rows of each file. A path claims before a package does."""
    claims: dict[str, list[Row]] = {path: [] for path in kinds}
    bad = []
    by_package: dict[str, list[str]] = {}
    for path in kinds:
        by_package.setdefault(owner.get(path, ''), []).append(path)
    packages = [(row, name[4:]) for row in rows for name in row.files if name.startswith('pkg:')]
    for row in rows:
        for name in row.files:
            if name.startswith('pkg:'):
                continue
            for pattern in expand_braces(name):
                matcher = path_matcher(pattern)
                hits = [pattern] if pattern in kinds else [path for path in kinds if matcher.fullmatch(path)]
                if not hits:
                    bad.append(f'line {row.line}: {pattern} is not in the image')
                for path in hits:
                    claims[path].append(row)
    named = {path for path, holders in claims.items() if holders}
    for row, package in packages:
        if package not in by_package and package not in owner.values():
            bad.append(f'line {row.line}: no package {package} with files')
        for path in by_package.get(package, []):
            if path not in named:
                claims[path].append(row)
                if row.table == 'own' and kinds[path] in NAMED_KINDS:
                    bad.append(f'line {row.line}: the {kinds[path]} {path} is only covered by its package')
    for path, holders in sorted(claims.items()):
        if len(holders) != 1:
            where = ', '.join(str(row.line) for row in holders)
            bad.append(f'{kinds[path]} {path}: ' + (f'in rows {where}' if holders else 'in no row'))
    return claims, bad


def ends_code(word: int) -> bool:
    return (word in RETURNS or word in FILLERS or word & 0xFFFF8000 == 0xE8BD8000 or word >> 24 == 0xEA
            or word >> 28 < 0xE and word >> 24 & 0xF != 0xA)


def is_prologue(word: int) -> bool:
    return word in (0xE52DB004, 0xE52DE004) or word & 0xFFFF4000 == 0xE92D4000


def unwind_starts(image: Image) -> set[int]:
    section = next((s for s in image.sections if s.name == '.ARM.exidx'), None)
    if section is None:
        return set()
    data = image.read(section.addr, section.size // 8 * 8)
    starts = set()
    for offset in range(0, len(data), 8):
        relative = int.from_bytes(data[offset:offset + 4], 'little') & 0x7FFFFFFF
        starts.add((section.addr + offset + (relative ^ 0x40000000) - 0x40000000) & 0xFFFFFFFF)
    return starts


def count_functions(data: bytes, what: str) -> int:
    if GO_MARK in data:
        return len(set(GO_OWN.findall(data)))
    image = Image(data, what)
    text = next((s for s in image.sections if s.name == '.text'), None)
    if text is None:
        raise InputError(f'{what}: no .text')
    words = image.words(text.addr, text.size // 4 * 4)
    calls = {branch_target(text.addr + 4 * i, word) for i, word in enumerate(words)
             if word & 0x0F000000 == 0x0B000000 and word >> 28 != 0xF}
    starts = {addr for addr in calls | unwind_starts(image) if text.addr <= addr < text.addr + 4 * len(words)}
    for i, word in enumerate(words):
        if is_prologue(word):
            while i and text.addr + 4 * i not in starts and not ends_code(words[i - 1]):
                i -= 1
            starts.add(text.addr + 4 * i)
    return len(starts)


def check_counts(root: str, rows: list[Row], claims: dict[str, list[Row]], kinds: dict[str, str]) -> list[str]:
    files: dict[int, list[str]] = {}
    for path, holders in claims.items():
        if kinds[path] in ('program', 'library'):
            for row in holders:
                files.setdefault(row.line, []).append(path)
    bad = []
    for row in rows:
        if row.table != 'own' or row.functions == '-':
            continue
        found = COUNT.fullmatch(row.functions)
        total = sum(count_functions(read_input(os.path.join(root, path), MAX_ELF), path) for path in files.get(row.line, []))
        if found is None or int(found[2]) != total or found[1] and int(found[1]) > total:
            bad.append(f'line {row.line}: {row.part} says {row.functions} functions, counted {total}')
    return bad


def check_versions(rows: list[Row], version: dict[str, str]) -> list[str]:
    bad = []
    for row in rows:
        first = next((name[4:] for name in row.files if name.startswith('pkg:')), None)
        if row.table == 'open' and first in version and row.version != version[first]:
            bad.append(f'line {row.line}: {row.part} says version {row.version}, {first} is {version[first]}')
    return bad


def check_start(root: str, rows: list[Row]) -> list[str]:
    links: dict[str, dict[str, str]] = {'S': {}, 'K': {}}
    order = []
    for name in sorted(os.listdir(os.path.join(root, 'etc/rc.d'))):
        found = RC_LINK.fullmatch(name)
        if found is None:
            return [f'etc/rc.d/{name}: neither a start nor a stop link']
        script = os.path.basename(os.readlink(os.path.join(root, 'etc/rc.d', name)))
        links[found[1]][script] = found[2]
        if found[1] == 'S':
            order.append(script)
    order += [script for script in links['K'] if script not in links['S']]
    want = [(script, ' '.join(kind + links[kind][script] for kind in 'SK' if script in links[kind])) for script in order]
    have = [(row.part, row.start) for row in rows if row.table == 'start']
    missing, extra = Counter(want) - Counter(have), Counter(have) - Counter(want)
    bad = [f'start: {script} {at} has no row' for script, at in missing]
    bad += [f'start: the row {script} {at} is no link of etc/rc.d' for script, at in extra]
    return bad or ([] if want == have else ['start: the rows are not in the order of etc/rc.d'])


def needed(row: Row) -> str:
    return NEEDS[row.need] if row.why == '-' else f'{NEEDS[row.need]}: {row.why}'


def render(rows: Iterable[Row], table: str) -> str:
    if table == 'own':
        head = ('Part', 'What it does', 'Started by', 'Talks to', 'Functions', 'Licence', 'Source here', 'Needed?')
        body = [(row.part, row.does, row.start, row.talks, row.functions, row.licence, STATES[row.state], needed(row))
                for row in rows]
    elif table == 'open':
        head = ('Part', 'Version', 'Licence', 'What it is for here', 'Needed?')
        body = [(row.part, row.version, row.licence, row.does, needed(row)) for row in rows]
    else:
        head = ('Order', 'Script', 'What it does', 'What it really waits for', 'Needed?')
        body = [(row.start, f'`{row.part}`', row.does, row.talks, needed(row)) for row in rows]
    lines = [head, *body]
    return markdown([tuple(cell.replace('|', '\\|') for cell in line) for line in lines])


def list_programs(rows: list[Row], claims: dict[str, list[Row]], kinds: dict[str, str], base: Path) -> list[tuple[Row, str]]:
    """Every program by its own name; libraries, modules and boards by the name of their row. Names link to their page."""
    programs: dict[int, list[str]] = {}
    for path, holders in sorted(claims.items()):
        if kinds[path] == 'program':
            for row in holders:
                programs.setdefault(row.line, []).append(f'`{os.path.basename(path)}`')
    return [(row, name if row.page == '-' else f'[{name}]({os.path.relpath(REPOSITORY / row.page, base)})')
            for row in rows if row.table == 'own' and row.state in SHORT and row.group != DATA_GROUP
            for name in programs.get(row.line, [row.part])]


def markdown(lines: list[tuple[str, ...]]) -> str:
    return ''.join('| ' + ' | '.join(line) + ' |\n' for line in [lines[0], ('---',) * len(lines[0]), *lines[1:]])


def short_tables(programs: list[tuple[Row, str]]) -> dict[str, str]:
    """The blocks every page must hold once, the finished parts first: counts, and programs / <need>. Then numbers, states by need."""
    counts = Counter((row.state, row.need) for row, _ in programs)
    closed, proven = sum(counts[state, 'must'] for state in SHORT if state != 'public'), counts['proven', 'must']
    done = f'all {closed}' if proven == closed else f'{proven} of the {closed}'
    blocks = {'counts': f'A print needs {closed} parts that Creality made: {done} are written and compared.\n'}
    for need in LISTED:
        blocks[f'programs / {need}'] = markdown([('Program or board', 'State', 'What it does')] + [
            (name, SHORT[row.state], row.does) for state in SHORT for row, name in programs if (row.state, row.need) == (state, need)])
    numbers = [(SHORT[state], *(str(counts[state, need]) for need in LISTED)) for state in SHORT if any(counts[state, need] for need in LISTED)]
    return blocks | {'numbers': markdown([('State', *(NEEDS[need] for need in LISTED)), *numbers])}


def fill_page(page: str, rows: list[Row], short: dict[str, str]) -> tuple[str, list[str]]:
    shown: Counter[int] = Counter()
    blocks = Counter(found[2] for found in MARK.finditer(page))
    bad = [f'it holds the block {name} {blocks[name]} times' for name in short if blocks[name] != 1 and name != 'numbers']
    bad += [f'no block {name} is known' for name in blocks if name.startswith('programs') and name not in short]

    def tables(found: re.Match[str]) -> str:
        if found[2] in short:
            return found[1] + short[found[2]] + found[4]
        table, _, group = found[2].partition(' / ')
        chosen = [row for row in rows if row.table == table and group in ('', row.group)]
        shown.update(row.line for row in chosen)
        return found[1] + render(chosen, table) + found[4]

    filled = MARK.sub(tables, page)
    if blocks.keys() - short.keys():  # a page with the short list alone is fine
        bad += [f'line {row.line}, {row.part}, is shown {shown[row.line]} times' for row in rows if shown[row.line] != 1]
    return filled, bad


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description='Check the list of the parts of a stock image.')
    parser.add_argument('rootfs')
    parser.add_argument('--table', default=str(REPOSITORY / 'docs/system.tsv'))
    parser.add_argument('--page', action='append')
    parser.add_argument('--write', action='store_true')
    parser.add_argument('--draw', type=int, default=0)
    args = parser.parse_args(argv)
    try:
        rows = read_table(args.table)
        kinds = read_image(args.rootfs)
        owner, version = read_packages(args.rootfs)
        claims, bad = claim(rows, kinds, owner)
        bad += [f'line {row.line}: no page {row.page}' for row in rows if row.page != '-' and not (REPOSITORY / row.page).exists()]
        bad += check_versions(rows, version) + check_start(args.rootfs, rows) + check_counts(args.rootfs, rows, claims, kinds)
        for path in args.page or [str(REPOSITORY / 'docs/programs.md')]:
            page = read_text(path)
            filled, wrong = fill_page(page, rows, short_tables(list_programs(rows, claims, kinds, Path(path).resolve().parent)))
            if args.write and filled != page:
                Path(path).write_text(filled)
            elif filled != page:
                wrong.append('its tables are not those of the table file, run with --write')
            bad += [f'{os.path.basename(path)}: {text}' for text in wrong]
    except (InputError, OSError) as error:
        print(f'system_census: {error}', file=sys.stderr)
        return 2
    for path in random.sample(sorted(path for path in kinds if kinds[path] != 'file' and not path.startswith(PACKAGES)), args.draw):
        print(f'{path}\t{kinds[path]}\t{owner.get(path, "-")}\t' + '; '.join(f'{r.line} {r.part}' for r in claims[path]))
    counts = Counter(kinds.values())
    print(f'# {len(kinds)} files in {len(rows)} rows: ' + ', '.join(f'{n} {kind}' for kind, n in sorted(counts.items()))
          + f'; disagreements {len(bad)}')
    for line in bad:
        print(line, file=sys.stderr)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
