"""Find the code of Creality's programs that no comparison covers.

    python3 -I tools/decompile/coverage.py                      one line for each program that has tables
    python3 -I tools/decompile/coverage.py [-n ROWS] PROGRAM... the holes too, largest first (40 rows; 0: all)

PROGRAM is a path in the image, usr/bin/master-server, or its last part. Only files are read: the tables in tests/ and the
programs of the user's image (K2_ROOTFS); the tables' own checks say whether they are green.

Creality's own code is .text without libraries and generated code (the rows of a program's files_*.tsv; protobuf-c's code is
found by its assertions), without the C start code and the filler between functions. C++ template code counts as own: it
comes out of the program's sources. Each word of it is counted once, as the first of these that fits:

compared   a func row of a parity table
instance   no row, but a compared function leads to it and its table does not name it: static_parity.py compares it there;
           with the line 'follow vtables' also what a table of virtual functions leads to
left out   a table gives its address and a reason, '# 0x1234: reason', or tests/whole_files.tsv names it as different
whole      the program is compared as one file: tests/whole_files.tsv
named      an extern row gives it a name, and nothing compares it
nobody     nothing mentions it

Exit 0: every program was read; 2: input it cannot read.
"""
from __future__ import annotations

import argparse
import bisect
import os
import re
import sys
from collections import Counter, defaultdict
from collections.abc import Iterator
from dataclasses import dataclass, field
from itertools import groupby, pairwise
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from a32_starts import PADDING, function_starts, section
from ms_files import Table as ObjectTable
from ms_func_match import (
    MAX_ELF, MAX_TSV, Image, InputError, branch_target, is_branch, movw_movt, pc_load, read_input,
)

ROOT = Path(__file__).resolve().parents[2]
ORIGINS = ('own', 'library', 'generated', 'start', 'filler')
COVERS = ('nobody', 'named', 'whole', 'left out', 'instance', 'compared')  # a later one paints over an earlier one
HOLES = ('nobody', 'named')
ENTRY = 24          # of the ELF header: the address where the program starts
WRAPPER = 32        # bytes, at most, of one of the C library's linked-in functions
WRAPPED = re.compile(r'__(?:[fl]?xstat(?:64|at|at64)?|xmknod(?:at)?|cxa_atexit|cxa_at_quick_exit|register_atfork)')
REASON = re.compile(r'# (0x[0-9a-f]+): (.+)')
GENERATED = re.compile(r'(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+\.pb-c\.c')
TAG = re.compile(r'[A-Za-z0-9_./-]+\.(?:c|cpp|h|hpp)(?::[0-9]+)?')
WORDS = re.compile(r'[A-Za-z%][A-Za-z0-9 _%.,:=!\'()\[\]\n-]*')
SECRET = re.compile(r'\S{25}|[A-Za-z0-9-]\.(?:com|cn|net|org|io|cc|top)\b|\d+(?:\.\d+){3}')  # a key or a server: never printed


@dataclass
class Table:
    funcs: list[tuple[int, int]] = field(default_factory=list)
    named: set[int] = field(default_factory=set)       # every address it has a row for
    followed: set[int] = field(default_factory=set)    # its tables of virtual functions, with a 'follow vtables' line


@dataclass
class Rows:
    """What the tables of one program say."""
    folders: set[Path] = field(default_factory=set)
    tables: list[Table] = field(default_factory=list)
    names: dict[int, str] = field(default_factory=dict)
    reasons: dict[int, str] = field(default_factory=dict)


@dataclass(frozen=True)
class Piece:
    start: int
    end: int
    origin: str
    cover: str


def read_text(path: Path) -> str:
    try:
        return read_input(str(path), MAX_TSV).decode()
    except UnicodeDecodeError as error:
        raise InputError(f'{path}: not UTF-8 ({error.reason})') from error


def read_tables(texts: dict[Path, str]) -> dict[str, Rows]:
    """The rows of all parity tables by the program they name; other lists of the folder have no stock line."""
    programs: defaultdict[str, Rows] = defaultdict(Rows)
    for path, text in texts.items():
        lines = [line.split('\t') for line in text.splitlines()]
        stock = next((f[1] for f in lines if f[0] == 'stock' and len(f) == 3), None)
        if stock is None:
            continue
        rows = programs[stock]
        rows.folders.add(path.parent)
        table = Table()
        follow = ['follow', 'vtables'] in lines
        try:
            for f in lines:
                if f[0] == 'func' and len(f) == 4:
                    start = int(f[1], 16)
                    table.funcs.append((start, int(f[2], 16)))
                    table.named.add(start)
                    rows.names[start] = f[3]
                elif f[0] == 'extern' and len(f) == 3:
                    start = int(f[1], 16)
                    table.named.add(start)
                    rows.names.setdefault(start, f[2])
                    if follow and f[2].startswith('vtable for '):
                        table.followed.add(start)
                elif found := REASON.fullmatch('\t'.join(f)):
                    rows.reasons[int(found[1], 16)] = found[2]
        except ValueError as error:
            raise InputError(f'{path}: {error}') from error
        rows.tables.append(table)
    return programs


def object_rows(program: str, folders: set[Path]) -> list[tuple[int, int, str]]:
    """Start, end and origin of the libraries and the generated code, from the list of objects beside the program's tables."""
    lists = {p for folder in folders for p in folder.parent.parent.glob('files_*.tsv')} | \
            {p for folder in folders for p in folder.parent.glob('files_*.tsv')}
    found = []
    for path in sorted(lists):
        if Path(program).name.replace('-', '_') == path.parent.name:
            parts = ObjectTable(read_text(path), str(path)).parts
            ends = [part.start for part in parts[1:]] + [1 << 32]
            found += [(p.start, end, p.kind) for p, end in zip(parts, ends) if p.kind in ORIGINS and p.kind != 'own']
    return found


def whole_files(text: str, what: str) -> dict[str, set[int]]:
    """Each program compared as one file, with the functions that still differ there."""
    found = {}
    for number, line in enumerate(text.splitlines(), 1):
        if line and not line.startswith('#'):
            program, *rest = line.split('\t')
            try:
                found[program] = {int(address, 16) for address in rest[1:]}
            except ValueError as error:
                raise InputError(f'{what}:{number}: {error}') from error
    return found


class Program:
    def __init__(self, image: Image) -> None:
        self.image = image
        self.text = section(image, '.text')
        self.end = self.text.addr + self.text.size // 4 * 4
        self.words = image.words(self.text.addr, self.end - self.text.addr)
        self.starts = function_starts(image)
        self.functions = frozenset(self.starts)
        self.in_tables = self.functions & {a for name in ('.rodata', '.data.rel.ro', '.data') for a in self.pointers(name)}

    def inside(self, address: int) -> bool:
        return self.text.addr <= address < self.end and address % 4 == 0

    def next_start(self, address: int) -> int:
        i = bisect.bisect_right(self.starts, address)
        return self.starts[i] if i < len(self.starts) else self.end

    def leads_to(self, start: int, end: int) -> Iterator[tuple[int, int | None]]:
        """Every address the code calls, jumps to or builds, with the register that gets it (None: a call or jump)."""
        low: dict[int, int] = {}
        for address in range(start, end, 4):
            word = self.words[(address - self.text.addr) // 4]
            if is_branch(word):
                target = branch_target(address, word)
                if not start <= target < end:
                    yield target, None
            elif (load := pc_load(address, word)) is not None and load[2]:
                try:
                    yield int.from_bytes(self.image.read(load[0], load[1]), 'little'), word >> 12 & 15
                except InputError:  # data between functions, read as an instruction
                    continue
            elif (half := movw_movt(word)) is not None:
                if half[0] == 'movw':
                    low[half[1]] = half[2]
                elif half[1] in low:
                    yield half[2] << 16 | low[half[1]], half[1]

    def instances(self, rows: Rows) -> set[int]:
        found: set[int] = set()
        for table in rows.tables:
            seen = {f for address in table.followed for f in self.virtual(address)} - table.named
            todo = [(a, b) for a, b in table.funcs if self.inside(a) and self.inside(b - 4)] + [(f, self.next_start(f)) for f in seen]
            while todo:
                for target, _ in self.leads_to(*todo.pop()):
                    if target in self.functions and target not in table.named and target not in seen:
                        seen.add(target)
                        todo.append((target, self.next_start(target)))
            found |= seen
        return found

    def virtual(self, address: int) -> Iterator[int]:
        """The functions of a table of virtual functions: behind its first two words, up to one that points to no code."""
        while (place := self.image.section_at(address + 8)) and not place.nobits and not place.code:
            word = int.from_bytes(self.image.read(address + 8, 4), 'little')
            place = self.image.section_at(word)
            if place is None or not place.code:
                return
            if word in self.functions:
                yield word
            address += 4

    def pointers(self, name: str) -> list[int]:
        if name not in self.image.by_name:
            return []
        place = section(self.image, name)
        data = self.image.read(place.addr, place.size // 4 * 4)
        return [int.from_bytes(data[i:i + 4], 'little') for i in range(0, len(data), 4)]

    def start_code(self) -> set[int]:
        """What crt1.o, crti.o, crtbegin.o and the C library's static part put into every program."""
        entry = int.from_bytes(self.image.data[ENTRY:ENTRY + 4], 'little')
        found = {a for a in self.pointers('.fini_array') if a in self.functions}
        found |= {a for a in self.pointers('.init_array')
                  if a in self.functions and self.words[(a - self.text.addr) // 4] >> 24 == 0xEA}  # frame_dummy: one jump
        if '.interp' in self.image.by_name and self.inside(entry):  # not a library
            found.add(entry)  # it gives main in r0, and the two functions of the C library in other registers
            found |= {a for a, register in self.leads_to(entry, self.next_start(entry)) if a in self.functions and register}
        if '.init' in self.image.by_name:
            init = section(self.image, '.init')
            found |= {branch_target(init.addr + 4 * i, word) for i, word in enumerate(self.image.words(init.addr, init.size // 4 * 4))
                      if is_branch(word)} & self.functions
        for a in list(found - {entry}):
            found |= {b for b, register in self.leads_to(a, self.next_start(a)) if b in self.functions and register is None}
        for a, b in pairwise([*self.starts, self.end]):
            calls = [self.symbol(t) for t, register in self.leads_to(a, b) if register is None] if b - a <= WRAPPER else []
            if len(calls) == 1 and calls[0] and WRAPPED.fullmatch(calls[0]):
                found.add(a)
        return found

    def symbol(self, address: int) -> str | None:
        """The name of an imported function whose stub lies at address."""
        place = self.image.section_at(address)
        return self.image.stub_symbol(address) if place and place.name == '.plt' and address % 4 == 0 else None

    def generated(self) -> list[tuple[int, int, str]]:
        """protobuf-c's code of one .proto file: from the first function that names it in an assertion to the last, and the
        functions before it that only copy a message's defaults."""
        users: dict[str, list[int]] = defaultdict(list)
        for a, b in pairwise([*self.starts, self.end]):
            for text in self.texts(a, b):
                if GENERATED.fullmatch(text):
                    users[text].append(a)
        spans = []
        for found in users.values():
            first = bisect.bisect_left(self.starts, found[0])
            while first and self.copies_defaults(self.starts[first - 1], self.starts[first]):
                first -= 1
            spans.append((self.starts[first], self.next_start(found[-1]), 'generated'))
        return spans

    def copies_defaults(self, start: int, end: int) -> bool:
        leads = list(self.leads_to(start, end))
        built = [self.image.section_at(target) for target, register in leads if register is not None]
        return bool(built) and all(place is not None and place.name in ('.rodata', '.data') for place in built) \
            and all(register is not None or self.symbol(target) == 'memcpy' for target, register in leads)

    def texts(self, start: int, end: int) -> Iterator[str]:
        for target, register in self.leads_to(start, end):
            place = self.image.section_at(target)
            if register is not None and place and place.name == '.rodata' and (text := self.image.string_at(target, place)):
                yield bytes.fromhex(text).decode()

    def pieces(self, rows: Rows, objects: list[tuple[int, int, str]], different: set[int] | None) -> list[Piece]:
        """The whole .text, cut at each function's start and wherever its origin or what covers it changes. different: the
        functions that the comparison of the whole file names; None: there is none."""
        origins, covers = bytearray(len(self.words)), bytearray(len(self.words))

        def paint(canvas: bytearray, start: int, end: int, value: int) -> None:
            first, last = max(start - self.text.addr, 0) // 4, max(min(end, self.end) - self.text.addr, 0) // 4
            canvas[first:last] = bytes([value]) * max(last - first, 0)

        for start, end, kind in [*self.generated(), *objects]:
            paint(origins, start, end, ORIGINS.index(kind))
        for start in self.start_code():
            paint(origins, start, self.next_start(start), ORIGINS.index('start'))
        rowed = {start for table in rows.tables for start, _ in table.funcs}
        spans = {'named': [(a, self.next_start(a)) for a in (rows.names.keys() & self.functions) - rowed],
                 'whole': [(self.text.addr, self.end)] if different is not None else [],
                 'left out': [(a, self.next_start(a)) for a in rows.reasons.keys() | (different or set())],
                 'instance': [(a, self.next_start(a)) for a in self.instances(rows)],
                 'compared': [span for table in rows.tables for span in table.funcs]}
        for kind in COVERS[1:]:
            for start, end in spans[kind]:
                paint(covers, start, end, COVERS.index(kind))
        found = []
        for start, end in pairwise(sorted({self.text.addr, *self.starts, self.end})):
            first, last = (start - self.text.addr) // 4, (end - self.text.addr) // 4
            at = first
            for (origin, cover), run in groupby(zip(origins[first:last], covers[first:last])):
                until = at + sum(1 for _ in run)
                padding = (at > first or start not in self.functions) and all(word in PADDING for word in self.words[at:until])
                found.append(Piece(self.text.addr + 4 * at, self.text.addr + 4 * until,
                                   'filler' if padding and origin == 0 else ORIGINS[origin], COVERS[cover]))
                at = until
        return found

    @staticmethod
    def holes(pieces: list[Piece]) -> list[Piece]:
        return sorted((p for p in pieces if p.origin == 'own' and p.cover in HOLES), key=lambda p: (p.start - p.end, p.start))

    def content(self, piece: Piece, names: dict[int, str]) -> str:
        """What a reader can know the code by: its name, a text it uses, the calls it makes."""
        said = [names[piece.start]] if piece.start in names else []
        if piece.start in self.pointers('.init_array'):
            said.append('runs before main')
        elif piece.start in self.in_tables:
            said.append('its address is in a table')  # a virtual function, or a callback of a constant struct
        texts = [t for t in self.texts(piece.start, piece.end)
                 if TAG.fullmatch(t) or len(t) > 3 and WORDS.fullmatch(t) and not SECRET.search(t)]
        texts.sort(key=lambda t: TAG.fullmatch(t) is None)
        targets = [target for target, register in self.leads_to(piece.start, piece.end) if register is None]
        calls = [name for t in targets if (name := self.symbol(t) or names.get(t))]
        said += [repr('/'.join(t.split('/')[-2:]) if TAG.fullmatch(t) else t[:60]) for t in dict.fromkeys(texts)][:2]
        said += [f'calls {c[:60]}' for c in dict.fromkeys(calls)][:3 - bool(texts)]
        return '; '.join(said) or '-'


def percent(part: int, whole: int) -> str:
    return f'{100 * part / whole:.1f} %' if whole else '-'


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description='Find the code of a stock program that no comparison covers.')
    parser.add_argument('program', nargs='*')
    parser.add_argument('-n', dest='rows', type=int, default=40, help='holes to print, 0: all')
    args = parser.parse_args(argv)
    rootfs = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
    try:
        programs = read_tables({p: read_text(p) for p in sorted((ROOT / 'tests').rglob('*.tsv'))})
        whole = whole_files(read_text(ROOT / 'tests/whole_files.tsv'), 'tests/whole_files.tsv')
        wanted = []
        for name in args.program or sorted(programs.keys() | whole.keys()):
            fits = [p for p in programs.keys() | whole.keys() if name in (p, Path(p).name)]
            if not fits and not (rootfs / name).is_file():
                raise InputError(f'{name}: no table names it, and the image has no such file')
            wanted += fits or [name]
        print('program\town bytes\t' + '\t'.join(reversed(COVERS)) + '\tcovered\tnot own')
        for name in wanted:
            rows = programs.get(name, Rows())
            program = Program(Image(read_input(str(rootfs / name), MAX_ELF), name))
            pieces = program.pieces(rows, object_rows(name, rows.folders), whole.get(name))
            size: Counter[str] = Counter()
            for piece in pieces:
                size[piece.cover if piece.origin == 'own' else 'not own'] += piece.end - piece.start
            own = sum(size[cover] for cover in COVERS)
            covered = own - sum(size[cover] for cover in (*HOLES, 'left out'))
            print('\t'.join(map(str, (name, own, *(size[cover] for cover in reversed(COVERS)), percent(covered, own), size['not own']))))
            if args.program:
                holes = program.holes(pieces)
                for piece in holes[:args.rows or None]:
                    print(f'  {piece.start:#x}\t{piece.end - piece.start}\t{piece.cover}\t{program.content(piece, rows.names)}')
                if args.rows and len(holes) > args.rows:
                    print(f'  and {len(holes) - args.rows} smaller ones, {sum(p.end - p.start for p in holes[args.rows:])} bytes')
    except InputError as error:
        print(f'coverage: {error}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
