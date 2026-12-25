"""Check the object table of a stock program against the binary and count every source file's functions.

    python3 -I tools/decompile/ms_files.py <elf> <export dir> <files.tsv> [--proof <parity.tsv>]... [--doc <inventory.md>]

Functions are counted from the linker's unwind table (a32_starts.py). The export dir holds K2ExportAll.java's
functions.tsv and strings.tsv of the same binary. Routes that must agree with the table:
tag (a function that names File.c or File.c:123 lies in that file's rows, a header's name says nothing), name (every file name in the raw .rodata has a row),
text (each object's texts lie in one stretch of .rodata, in the order of the objects), header (an object that uses a
shared header opens with its copies of the header's functions and holds no other run of them), init (each static
initialiser ends the own code of one C++ object), proof (a function our parity tables match is counted and lies in the
rows of its file), names (the tables call one address by one name, or the program would not link). With --doc the count
in each row of the document's file table must be the one counted here.
Exit 0: all agree; 1: a disagreement, each printed; 2: input it cannot read.
"""
import argparse
import bisect
import hashlib
import re
import sys
from collections import Counter
from collections.abc import Container
from dataclasses import dataclass
from itertools import pairwise
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from a32_starts import function_starts, section
from ms_func_match import (
    MAX_ELF, MAX_TSV, Image, InputError, movw_movt, pc_load, read_functions, read_input,
)

KINDS = ('own', 'instances', 'generated', 'library')
STARTS = ('tag', 'header', 'init', 'proof', 'match', 'assert', 'constants', 'alignment', 'callers', 'section', 'inferred')
TAG = re.compile(r'([A-Za-z0-9_./-]+\.(?:c|cpp|h|hpp))(?::[0-9]+)?')
RAW_NAME = re.compile(rb'(?<![ -~])([A-Za-z0-9_./-]+\.(?:c|cpp|h|hpp))(?::[0-9]+)?(?=\0)')
ROW = re.compile(r'(0x[0-9a-f]{1,8})\t([ -~]+)\t([a-z]+)\t([a-z]+)')
HEAD = re.compile(r'(helpers|numbers)((?:\t0x[0-9a-f]{1,8})+)')
PROOF = re.compile(r'func\t(0x[0-9a-f]{1,8})\t0x[0-9a-f]{1,8}\t.*')
ADDRESS = re.compile(r'[0-9a-f]{8}')
USER = re.compile(r'0x[0-9a-f]{1,8}')
NAMED = re.compile(r'(?m)^(?:func\t(0x[0-9a-f]{1,8})\t0x[0-9a-f]{1,8}|extern\t(0x[0-9a-f]{1,8}))\t([^\n(]+)')
DOC_ROW = re.compile(r'\| `?([^|`]+?)`? \| ([0-9]+) \|.*')


@dataclass(frozen=True)
class Part:
    start: int
    file: str
    kind: str
    start_by: str


class Table:
    """The object table: rows in address order, each running to the next one's start. Lines before the heading may name:
    helpers, one copy of each function of a header that every object using it has copies of; numbers, addresses of texts
    that the code uses as a number."""

    def __init__(self, text: str, what: str) -> None:
        lines = [line for line in text.split('\n') if line and not line.startswith('#')]
        heads: dict[str, list[int]] = {}
        while lines and (head := HEAD.fullmatch(lines[0])):
            heads[head[1]] = [int(addr, 16) for addr in head[2].split()]
            lines = lines[1:]
        self.helpers, self.numbers = heads.get('helpers', []), heads.get('numbers', [])
        if not lines or lines[0] != 'start\tfile\tkind\tstart_by':
            raise InputError(f'{what}: header is not start, file, kind, start_by')
        self.parts: list[Part] = []
        for line in lines[1:]:
            found = ROW.fullmatch(line)
            if found is None or found[3] not in KINDS or found[4] not in STARTS:
                raise InputError(f'{what}: not an object row: {line!r}')
            self.parts.append(Part(int(found[1], 16), found[2], found[3], found[4]))
        if not self.parts:
            raise InputError(f'{what}: no object row')
        self.starts = [part.start for part in self.parts]
        if any(a >= b for a, b in pairwise(self.starts)):
            raise InputError(f'{what}: starts are not in rising order')

    def at(self, addr: int) -> Part | None:
        i = bisect.bisect_right(self.starts, addr) - 1
        return self.parts[i] if i >= 0 else None

    def started_by(self, how: str) -> set[int]:
        return {part.start for part in self.parts if part.start_by == how}


def read_proof(text: str, what: str, digest: str) -> dict[int, str]:
    """Entry of each matched function to our source file, from a static parity table that names this very binary."""
    found: dict[int, str] = {}
    source = ''
    stock = False
    for line in text.split('\n'):
        fields = line.split('\t')
        if fields[0] == 'stock':
            stock = fields[-1] == digest
        elif fields[0] == 'source' and len(fields) == 2:
            source = fields[1].removeprefix('programs/').partition('/')[2]
        elif row := PROOF.fullmatch(line):
            found[int(row[1], 16)] = source
    if not stock or not found:
        raise InputError(f'{what}: no parity table of this binary')
    return found


def read_texts(strings: str) -> list[tuple[int, list[int], str]]:
    """Address, users and text of each string the program loads; the names of the file's own sections are left out."""
    lines = strings.split('\n')
    if lines[0] != 'address\treferencing_functions\tstring':
        raise InputError('strings.tsv: header is not address, referencing_functions, string')
    rows = (line.split('\t') for line in lines[1:])
    return [(int(f[0], 16), [int(user, 16) for user in f[1].split(',') if USER.fullmatch(user)], f[2])
            for f in rows if len(f) == 3 and ADDRESS.fullmatch(f[0])]


def read_tags(texts: list[tuple[int, list[int], str]]) -> dict[int, set[str]]:
    tags: dict[int, set[str]] = {}
    for _, users, text in texts:
        if found := TAG.fullmatch(text):
            for user in users:
                tags.setdefault(user, set()).add(found[1].removeprefix('/'))
    return tags


def is_header_name(name: str) -> bool:
    return name.endswith(('.h', '.hpp'))


def check_tags(table: Table, tags: dict[int, set[str]]) -> list[str]:
    bad = []
    for entry, names in sorted(tags.items()):
        part = table.at(entry)
        if part is None:
            bad.append(f'tag: {entry:#x} lies before the first object')
        for name in sorted(names):
            fits = part is not None and (is_header_name(name) or part.file == name and part.kind != 'instances')
            if part is not None and not fits:
                bad.append(f'tag: {entry:#x} names {name}, the table has {part.file} ({part.kind})')
    return bad


def check_names(table: Table, image: Image) -> tuple[list[str], set[str]]:
    """File names read from the raw .rodata, without Ghidra: each has a row, and each named row has its name."""
    rodata = section(image, '.rodata')
    names = {m[1].decode('ascii').removeprefix('/') for m in RAW_NAME.finditer(image.read(rodata.addr, rodata.size))}
    sources = {name for name in names if not is_header_name(name)}
    rows = {part.file: part.start_by for part in table.parts if not part.file.startswith('(')}
    bad = [f'name: {name} is in .rodata and has no row' for name in sorted(sources - rows.keys())]
    bad += [f'name: {name} has a row and is not in .rodata' for name in sorted(rows.keys() - sources)
            if rows[name] != 'match']
    return bad, sources


def constants(image: Image, start: int, end: int) -> set[int]:
    """The words a function's code loads from its literals or builds from two halves."""
    words = image.words(start, end - start)
    found = set()
    for i, word in enumerate(words):
        high = movw_movt(word)
        if (load := pc_load(start + 4 * i, word)) is not None and load[2]:
            found.add(int.from_bytes(image.read(load[0], load[1]), 'little'))
        elif i and high is not None and high[0] == 'movt':
            low = movw_movt(words[i - 1])
            if low is not None and low[:2] == ('movw', high[1]):
                found.add(high[2] << 16 | low[2])
    return found


def check_texts(table: Table, image: Image, texts: list[tuple[int, list[int], str]],
                starts: list[int]) -> tuple[list[str], int]:
    """The linker lays the texts out like the code. A text that two objects use says nothing, nor does one reached
    through a table; rows of one file that follow each other are one object."""
    named = {start: constants(image, start, end) for start, end in pairwise(starts)}
    groups = [0]
    for before, part in pairwise(table.parts):
        groups.append(groups[-1] + (part.file != before.file))
    stretch: dict[int, list[int]] = {}
    rodata = section(image, '.rodata')
    for addr, users, _ in texts:
        if not rodata.addr <= addr < rodata.addr + rodata.size:
            continue
        holders = {groups[bisect.bisect_right(table.starts, user) - 1] for user in users if addr in named.get(user, ())}
        if len(holders) == 1:
            stretch.setdefault(holders.pop(), []).append(addr)
    bad = []
    last, before = 0, ''
    for group in sorted(stretch):
        file = table.parts[groups.index(group)].file
        if min(stretch[group]) < last:
            bad.append(f'text: {file} has the text at {min(stretch[group]):#x}, {before} one at {last:#x}')
        if max(stretch[group]) > last:
            last, before = max(stretch[group]), file
    return bad, len(stretch)


def check_header(table: Table, image: Image, starts: list[int]) -> tuple[list[str], int]:
    """No object holds two runs of copies of the header's functions, and one opens each object said to start with it."""
    following = dict(pairwise(starts))
    bad = [f'header: no function at {addr:#x}' for addr in table.helpers if addr not in following]
    if bad:
        return bad, 0
    wanted = {(following[a] - a, image.normal_form(a, following[a] - a).digest) for a in table.helpers}
    sizes = {size for size, _ in wanted}
    copies = {a for a, n in following.items()
              if n - a in sizes and (n - a, image.normal_form(a, n - a).digest) in wanted}
    runs = [starts[0]] if starts[0] in copies else []
    runs += [a for before, a in pairwise(starts) if a in copies and before not in copies]
    holders = Counter(part.file for a in runs if (part := table.at(a)) is not None and part.kind == 'own')
    bad += [f'header: {file} holds {n} runs of copies, a boundary is missing' for file, n in holders.items() if n > 1]
    bad += [f'header: the copies at {a:#x} are in no own code' for a in runs
            if (part := table.at(a)) is None or part.kind in ('instances', 'generated')]
    bad += [f'header: no run of copies opens the object at {a:#x}'
            for a in sorted(table.started_by('header') - set(runs))]
    return bad, len(runs)


def check_proof(table: Table, proven: dict[int, str], sources: Container[str], starts: Container[int]) -> list[str]:
    """A matched function is counted and lies in its file's rows; ours without a stock name is in an untagged object."""
    bad = []
    for entry, source in sorted(proven.items()):
        if entry not in starts:
            bad.append(f'proof: {entry:#x} is matched as a function of {source} and not counted')
        part = table.at(entry)
        want = source if source in sources else '(untagged'
        owned = part is not None and (part.kind in ('own', 'library') or entry in table.started_by('init'))
        if part is None or not owned or not part.file.startswith(want):
            bad.append(f'proof: {entry:#x} is matched as {source}, the table has {part.file if part else "nothing"}')
    return bad


def check_one_name(proofs: dict[str, str]) -> list[str]:
    """Each parity table is compared by itself, so two of them can call a function or a variable by two names."""
    called: dict[int, dict[str, str]] = {}
    for path, text in proofs.items():
        for func, extern, name in NAMED.findall(text):
            called.setdefault(int(func or extern, 16), {}).setdefault(name, path)
    return [f'names: {entry:#x} is ' + ' and '.join(f'{name} in {path}' for name, path in sorted(names.items()))
            for entry, names in sorted(called.items()) if len(names) > 1]


def check_init(table: Table, image: Image) -> tuple[list[str], int]:
    """.init_array: the C start code first, then one thunk per C++ object, right before its instances."""
    array = section(image, '.init_array')
    data = image.read(array.addr, array.size // 4 * 4)
    thunks = {int.from_bytes(data[i:i + 4], 'little') for i in range(4, len(data), 4)}
    rows = {part.start for part in table.parts if part.start_by == 'init' and part.kind == 'instances'}
    bad = [f'init: the static initialiser {e:#x} ends no object' for e in sorted(thunks - rows)]
    bad += [f'init: {e:#x} is no static initialiser' for e in sorted(rows - thunks)]
    return bad, len(thunks)


def counted(table: Table, starts: list[int]) -> dict[tuple[str, str], int]:
    counts: Counter[tuple[str, str]] = Counter()
    for start in starts:
        part = table.at(start)
        if part is not None:
            counts[part.file, part.kind] += 1
    return dict(counts)


def check_doc(doc: str, own: dict[str, int]) -> list[str]:
    """The document's file table: rows `file` | functions | ... under a heading row that starts with 'stock file'."""
    rows: dict[str, int] = {}
    inside = False
    for line in doc.split('\n'):
        if line.startswith('| stock file |'):
            inside = True
        elif not line.startswith('|'):
            inside = False
        elif inside and (found := DOC_ROW.fullmatch(line)):
            if found[1] in rows:
                return [f'doc: {found[1]} has two rows']
            rows[found[1]] = int(found[2])
    bad = [f'doc: {name} is missing' for name in sorted(own.keys() - rows.keys())]
    bad += [f'doc: {name} is no file of the table' for name in sorted(rows.keys() - own.keys())]
    bad += [f'doc: {name} says {rows[name]} functions, counted {own[name]}'
            for name in sorted(rows.keys() & own.keys()) if rows[name] != own[name]]
    return bad


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Check and count a stock program's source files.")
    for name in ('elf', 'export', 'table'):
        parser.add_argument(name)
    parser.add_argument('--proof', action='append', default=[])
    parser.add_argument('--doc')
    args = parser.parse_args(argv)
    try:
        elf = read_input(args.elf, MAX_ELF)
        image = Image(elf, args.elf)
        texts = {}
        for path in [f'{args.export}/functions.tsv', f'{args.export}/strings.tsv', args.table, *args.proof,
                     *filter(None, [args.doc])]:
            try:
                texts[path] = read_input(path, MAX_TSV).decode()
            except UnicodeDecodeError as error:
                raise InputError(f'{path}: not UTF-8 ({error.reason})') from error
        table = Table(texts[args.table], args.table)
        digest = hashlib.sha256(elf).hexdigest()
        proven: dict[int, str] = {}
        for path in args.proof:
            proven |= read_proof(texts[path], path, digest)
        starts = function_starts(image)
        image.entries = frozenset(starts)
        ghidra = {entry for entry, _, _ in read_functions(texts[f'{args.export}/functions.tsv'], 'functions.tsv')}
        used = [row for row in read_texts(texts[f'{args.export}/strings.tsv']) if row[0] not in table.numbers]
        tags = read_tags(used)
        names, sources = check_names(table, image)
        stretches, objects = check_texts(table, image, used, starts)
        header, runs = check_header(table, image, starts)
        init, thunks = check_init(table, image)
    except InputError as error:
        print(f'ms_files: {error}', file=sys.stderr)
        return 2
    counts = counted(table, starts)
    own = {file: n for (file, kind), n in counts.items() if kind == 'own'}
    bad = check_tags(table, tags) + names + stretches + header + init
    bad += check_proof(table, proven, sources, image.entries) + check_one_name({path: texts[path] for path in args.proof})
    bad += [f'count: {part.file} ({part.kind}) holds no function' for part in table.parts
            if (part.file, part.kind) not in counts]
    if args.doc:
        bad += check_doc(texts[args.doc], own)
    print('file\tkind\tfunctions')
    for (file, kind), n in counts.items():
        print(f'{file}\t{kind}\t{n}')
    kinds = Counter[str]()
    for (_, kind), n in counts.items():
        kinds[kind] += n
    print(f'# {len(starts)} functions, Ghidra has {len(ghidra & image.entries)} of them: '
          + ', '.join(f'{kind} {kinds[kind]}' for kind in KINDS))
    print(f'# {len(own)} files with own code; {len(sources)} file names in .rodata, {len(tags)} tagged functions, '
          f'{objects} objects with texts, {len(proven)} matched functions, {runs} header runs, '
          f'{thunks} static initialisers; disagreements {len(bad)}')
    for line in bad:
        print(line, file=sys.stderr)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
