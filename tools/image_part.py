"""Take one part of a program out of the user's own image, as an object file for the linker.

    python3 -I tools/image_part.py PROGRAM OUT.o --text START-END [--rodata START-END] [--data START-END] [--bss SIZE,ALIGN]
                                   [--name NAME=ADDRESS]... [--got NAME=ADDRESS]...

For a part whose source cannot stand in this repository. The object holds the machine code of these addresses, its constants,
its data, its unwind tables and its entries among the start functions, all as they are in PROGRAM: every address in them is right only when
the part comes to lie where it was, so the linked file has to be compared with PROGRAM afterwards. Calls into libraries become
names again, because the linker makes its table of library functions from them. --name is for a function that the other files call, --got for a
word of the code that is the place of a name in the global offset table.

Exit 0: written; 2: input it cannot read.
"""
from __future__ import annotations

import argparse
import struct
import sys
from collections.abc import Sequence
from pathlib import Path
from typing import NamedTuple

MAX_ELF = 64 << 20
PROGBITS, SYMTAB, STRTAB, NOBITS, REL, DYNSYM, INIT_ARRAY, EXIDX = 1, 2, 3, 8, 9, 11, 14, 0x70000001
WRITE, ALLOC, EXEC, LINK_ORDER = 1, 2, 4, 0x80
R_ABS32, R_COPY, R_JUMP_SLOT, R_GOT, R_CALL, R_JUMP24 = 2, 20, 22, 26, 28, 29
FUNC = 2
PLT_ENTRY = 12
Span = tuple[int, int]


class InputError(Exception):
    """The program is not a file this tool reads, or the addresses do not fit it."""


class Section(NamedTuple):
    kind: int
    address: int
    link: int
    align: int
    data: bytes


class Program:
    """The sections and the library names of a linked 32-bit ARM program."""

    def __init__(self, raw: bytes) -> None:
        if raw[:7] != b'\x7fELF\x01\x01\x01' or len(raw) < 52 or struct.unpack_from('<HH', raw, 16) != (2, 40):
            raise InputError('not a linked 32-bit ARM program')
        table, = struct.unpack_from('<I', raw, 32)
        size, count, names = struct.unpack_from('<HHH', raw, 46)
        if size != 40 or table + size * count > len(raw) or names >= count:
            raise InputError('the table of its sections is damaged')
        heads = [struct.unpack_from('<10I', raw, table + size * n) for n in range(count)]
        if any(h[1] != NOBITS and h[4] + h[5] > len(raw) for h in heads):
            raise InputError('a section ends behind the file')
        sections = [Section(h[1], h[3], h[6], h[8], b'' if h[1] == NOBITS else raw[h[4]:h[4] + h[5]]) for h in heads]
        self.sections = {self.text(sections[names].data, h[0]): s for h, s in zip(heads, sections)}
        for name in '.text', '.plt', '.rel.plt', '.dynsym', '.dynstr', '.ARM.attributes':
            if name not in self.sections:
                raise InputError(f'it has no {name}')
        self.symbols = [
            (self.text(self.sections['.dynstr'].data, name), value, size, info, index)
            for name, value, size, info, _, index in struct.iter_unpack('<IIIBBH', self.whole('.dynsym', 16))
        ]

    @staticmethod
    def text(strings: bytes, start: int) -> str:
        return strings[start:].split(b'\0', 1)[0].decode('ascii', 'replace')

    def whole(self, name: str, row: int) -> bytes:
        data = self.sections[name].data if name in self.sections else b''
        if len(data) % row:
            raise InputError(f'{name} has a broken last row')
        return data

    def part(self, name: str, start: int, end: int) -> bytes:
        section = self.sections.get(name)
        if section is None or not section.address <= start <= end <= section.address + len(section.data):
            raise InputError(f'{start:#x}-{end:#x} is not inside {name}')
        return section.data[start - section.address:end - section.address]

    def library_names(self) -> tuple[dict[int, str], dict[int, str]]:
        """The name behind each entry of the table of library functions, and behind each variable copied out of a library."""
        plt = self.sections['.plt']
        first = plt.address + len(plt.data) - PLT_ENTRY * (len(self.whole('.rel.plt', 8)) // 8)
        calls, copies = {}, {}
        for name, found, kind in ('.rel.plt', calls, R_JUMP_SLOT), ('.rel.dyn', copies, R_COPY):
            for n, (place, info) in enumerate(struct.iter_unpack('<II', self.whole(name, 8))):
                if info & 0xff != kind:
                    continue
                if info >> 8 >= len(self.symbols):
                    raise InputError(f'{name} names a symbol that is not there')
                found[first + PLT_ENTRY * n if kind == R_JUMP_SLOT else place] = self.symbols[info >> 8][0]
        return calls, copies


class Object:
    """An object file in the making: sections in the order they are added, and undefined or defined names."""

    def __init__(self) -> None:
        self.sections: list[tuple[str, int, int, int, int, int, int, bytes]] = []
        self.names: dict[str, tuple[int, int, int, int]] = {}  # name: value, size, info, section

    def add(self, name: str, kind: int, flags: int, align: int, data: bytes, link: int = 0, info: int = 0, size: int | None = None, row: int = 0) -> int:
        self.sections.append((name, kind, flags, align, link, info, row, data if size is None else b'\0' * size))
        return len(self.sections)

    def number(self, name: str) -> int:
        self.names.setdefault(name, (0, 0, 0x10, 0))
        return 1 + list(self.names).index(name)

    def write(self) -> bytes:
        strings, rows = b'\0', [bytes(16)]
        for name, (value, size, info, section) in self.names.items():
            rows.append(struct.pack('<IIIBBH', len(strings), value, size, info, 0, section))
            strings += name.encode() + b'\0'
        symtab = len(self.sections) + 1
        self.add('.symtab', SYMTAB, 0, 4, b''.join(rows), symtab + 1, 1, row=16)
        self.add('.strtab', STRTAB, 0, 1, strings)
        titles = b'\0' + b''.join(s[0].encode() + b'\0' for s in self.sections) + b'.shstrtab\0'
        self.add('.shstrtab', STRTAB, 0, 1, titles)
        body, heads = b'', [bytes(40)]
        for name, kind, flags, align, link, info, row, data in self.sections:
            body += bytes(-(52 + len(body)) % align)
            link = symtab if kind == REL else link
            heads.append(struct.pack('<10I', titles.index(b'\0' + name.encode() + b'\0') + 1, kind, flags, 0, 52 + len(body), len(data), link, info, align, row))
            body += b'' if kind == NOBITS else data
        body += bytes(-len(body) % 4)
        head = b'\x7fELF\x01\x01\x01' + bytes(9) + struct.pack('<HHIIIIIHHHHHH', 1, 40, 1, 0, 0, 52 + len(body), 0x05000000, 52, 0, 0, 40, len(heads), len(heads) - 1)
        return head + body + b''.join(heads)


def calls_by_name(program: Program, start: int, code: bytes, table: dict[int, str], made: Object) -> tuple[bytes, bytes]:
    """The code with each reference to a library as the assembler leaves it, and the linker's list of these places."""
    calls, copies = program.library_names()
    words, places = list(struct.unpack(f'<{len(code) // 4}I', code)), []
    for n, word in enumerate(words):
        if start + 4 * n in table:
            words[n] = 0
            places.append(struct.pack('<II', 4 * n, made.number(table[start + 4 * n]) << 8 | R_GOT))
        elif word >> 25 & 7 == 5 and word >> 28 != 15:
            target = start + 4 * n + 8 + ((word & 0xffffff ^ 0x800000) - 0x800000) * 4
            if target in calls:
                words[n] = word & 0xff000000 | 0xfffffe
                places.append(struct.pack('<II', 4 * n, made.number(calls[target]) << 8 | (R_CALL if word >> 24 == 0xeb else R_JUMP24)))
        elif word in copies:
            words[n] = 0
            places.append(struct.pack('<II', 4 * n, made.number(copies[word]) << 8 | R_ABS32))
    return struct.pack(f'<{len(words)}I', *words), b''.join(places)


def unwind_tables(program: Program, start: int, end: int) -> tuple[bytes, bytes]:
    """The rows of .ARM.exidx for this code, and what they point to in .ARM.extab."""
    if '.ARM.exidx' not in program.sections:
        return b'', b''
    base, rows = program.sections['.ARM.exidx'].address, []
    for n, (function, how) in enumerate(struct.iter_unpack('<II', program.whole('.ARM.exidx', 8))):
        place = base + 8 * n
        reach = lambda at, offset: at + ((offset & 0x7fffffff ^ 0x40000000) - 0x40000000)
        rows.append((n, reach(place, function), None if how == 1 or how >> 31 else reach(place + 4, how)))
    mine = [n for n, function, _ in rows if start <= function < end]
    if not mine:
        return b'', b''
    if mine != list(range(mine[0], mine[-1] + 1)):
        raise InputError('the unwind rows of these addresses do not stand together')
    index = program.part('.ARM.exidx', base + 8 * mine[0], base + 8 * (mine[-1] + 1))
    tables = [table for n, _, table in rows if n in range(mine[0], mine[-1] + 1) and table is not None]
    if not tables:
        return index, b''
    extab = program.sections['.ARM.extab']
    later = [table for n, _, table in rows if n > mine[-1] and table is not None]
    return index, program.part('.ARM.extab', min(tables), min(later) if later else extab.address + len(extab.data))


def take(program: Program, text: Span, rodata: Span | None = None, data: Span | None = None, bss: Span | None = None,
         named: Sequence[tuple[str, int]] = (), got: Sequence[tuple[str, int]] = ()) -> bytes:
    start, end = text
    if start % 4 or end % 4:
        raise InputError('code begins and ends at a multiple of 4')
    for name, value in *named, *got:
        if not start <= value < end or value % 4:
            raise InputError(f'{name} at {value:#x} is not in the code')
    made = Object()
    code, places = calls_by_name(program, start, program.part('.text', start, end), {value: name for name, value in got}, made)
    own = made.add('.text', PROGBITS, ALLOC | EXEC, 4, code)
    for name, value, size, info, _ in program.symbols:
        if info & 15 == FUNC and start <= value < end:
            made.names[name] = (value - start, size, info, own)
    for name, value in named:
        made.names[name] = (value - start, 0, 0x10 | FUNC, own)
    if places:
        made.add('.rel.text', REL, 0, 4, places, info=own, row=8)
    if rodata:
        made.add('.rodata', PROGBITS, ALLOC, 8 if rodata[0] % 8 == 0 else 4, program.part('.rodata', *rodata))
    index, extab = unwind_tables(program, start, end)
    if extab:
        made.add('.ARM.extab', PROGBITS, ALLOC, 4, extab)
    if index:
        made.add('.ARM.exidx', EXIDX, ALLOC | LINK_ORDER, 4, index, own)
    first = [struct.pack('<I', f) for f, in struct.iter_unpack('<I', program.whole('.init_array', 4)) if start <= f < end]
    if first:
        made.add('.init_array', INIT_ARRAY, WRITE | ALLOC, 4, b''.join(first), row=4)
    if data:
        made.add('.data', PROGBITS, WRITE | ALLOC, 4, program.part('.data', *data))
    if bss:
        made.add('.bss', NOBITS, WRITE | ALLOC, bss[1], b'', size=bss[0])
    made.add('.note.GNU-stack', PROGBITS, 0, 1, b'')  # without it the linker makes the program's stack executable
    made.add('.ARM.attributes', 0x70000003, 0, 1, program.sections['.ARM.attributes'].data)
    return made.write()


def two(text: str, sign: str, base: int) -> tuple[int, int]:
    first, _, second = text.partition(sign)
    return int(first, base), int(second, base)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('program', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--text', type=lambda t: two(t, '-', 16), required=True)
    parser.add_argument('--rodata', type=lambda t: two(t, '-', 16))
    parser.add_argument('--data', type=lambda t: two(t, '-', 16))
    parser.add_argument('--bss', type=lambda t: two(t, ',', 10))
    for option in '--name', '--got':
        parser.add_argument(option, type=lambda t: (t.partition('=')[0], int(t.partition('=')[2], 16)), action='append', default=[])
    given = parser.parse_args()
    try:
        if given.program.stat().st_size > MAX_ELF:
            raise InputError('too large')
        made = take(Program(given.program.read_bytes()), given.text, given.rodata, given.data, given.bss, given.name, given.got)
    except (OSError, InputError, struct.error) as error:
        print(f'image_part.py: {given.program}: {error}', file=sys.stderr)
        return 2
    given.out.write_bytes(made)
    return 0


if __name__ == '__main__':
    sys.exit(main())
