"""Every function start of a stock ARM program, read from the unwind table the linker wrote, without a decompiler.

gcc gives each function a row in .ARM.exidx and the linker merges neighbours whose unwind words are equal. A row that
points into .ARM.extab is therefore one function; the span of any other row is split by following the code: a function
ends where its own branches and literals end, and the next one starts there. Blind spot: inside such a span a jump
forward to a function that nothing calls looks like a jump inside the first one.
"""
from __future__ import annotations

import struct
from itertools import pairwise

from ms_func_match import Image, InputError, Section, adr_target, branch_target, is_branch, pc_load, table_size

LINK = 0x01000000
SELF_CONTAINED = 0x80000000
CANT_UNWIND = 1
PADDING = (0, 0xE1A00000, 0xE320F000)
NO_RETURN = frozenset(('abort', 'exit', '_exit', '__assert_fail', 'pthread_exit', 'longjmp', '__longjmp_chk'))
DOUBLE = 8  # what gcc loads through an address it builds from the pc


def section(image: Image, name: str) -> Section:
    found = next((s for s in image.sections if s.name == name), None)
    if found is None:
        raise InputError(f'{image.what}: no {name}')
    return found


def unwind_rows(image: Image, text: Section) -> list[tuple[int, bool]]:
    """Start and 'surely one function' of each row of .ARM.exidx that lies in .text; code before the first row, and all of
    a library without the table, is one span."""
    if '.ARM.exidx' not in image.by_name:
        return [(text.addr, False)]
    table = section(image, '.ARM.exidx')
    rows = []
    for i, (offset, word) in enumerate(struct.iter_unpack('<II', image.read(table.addr, table.size // 8 * 8))):
        start = (table.addr + 8 * i + ((offset & 0x7FFFFFFF) ^ 0x40000000) - 0x40000000) & 0xFFFFFFFF
        if text.addr <= start < text.addr + text.size:
            rows.append((start, word != CANT_UNWIND and not word & SELF_CONTAINED))
    if not rows or any(a >= b for (a, _), (b, _) in pairwise(rows)):
        raise InputError(f'{image.what}: .ARM.exidx has no rows in rising order')
    return rows if rows[0][0] == text.addr else [(text.addr, False), *rows]


def leaves(word: int) -> bool:
    """An unconditional instruction after which the code does not go on, other than a branch."""
    if word >> 28 != 0xE:
        return False
    loads_pc = word & 0x0C10F000 == 0x0410F000 and word & 0x02000010 != 0x02000010  # bit 4: a division, not a load
    return loads_pc or word & 0x0FFFFFF0 == 0x012FFF10 or word & 0x0E108000 == 0x08108000 \
        or word & 0x0DE0F000 in (0x01A0F000, 0x0080F000)


def code_end(image: Image, start: int, limit: int, called: set[int]) -> int:
    """Address after the last instruction or literal that the function at start reaches below limit."""
    words = image.words(start, limit - start)
    literals: set[int] = set()
    seen: set[int] = set()
    todo = [start]
    while todo:
        addr = todo.pop()
        while start <= addr < limit and addr not in seen and addr not in literals:
            seen.add(addr)
            i = (addr - start) // 4
            word = words[i]
            if (load := pc_load(addr, word)) is not None:
                literals.update(range(load[0] & ~3, load[0] + load[1], 4))
            if (place := adr_target(addr, word)) is not None:
                literals.update(range(place, place + DOUBLE, 4))
            cases = table_size(words[i - 1], word) if i else None
            if cases is not None:
                literals.update(range(addr + 8, addr + 8 + 4 * cases, 4))
                todo.extend(words[i + 2:i + 2 + cases])
            elif is_branch(word):
                target = branch_target(addr, word)
                if not word & LINK and target not in called:
                    todo.append(target)
                if word >> 28 == 0xE and (not word & LINK or no_return(image, target)):
                    break
            elif leaves(word):
                break
            addr += 4
    return max(seen | {a for a in literals if start <= a < limit}) + 4


def no_return(image: Image, target: int) -> bool:
    place = image.section_at(target)
    return place is not None and place.name == '.plt' and image.stub_symbol(target) in NO_RETURN


def function_starts(image: Image) -> list[int]:
    text = section(image, '.text')
    end = text.addr + text.size // 4 * 4
    words = image.words(text.addr, end - text.addr)
    called = {branch_target(text.addr + 4 * i, word) for i, word in enumerate(words) if word >> 24 == 0xEB}
    starts: list[int] = []
    rows = unwind_rows(image, text)
    for (row, single), (limit, _) in pairwise([*rows, (end, True)]):
        if single:
            starts.append(row)
            continue
        addr = row
        while addr < limit:
            if words[(addr - text.addr) // 4] in PADDING:
                addr += 4
                continue
            starts.append(addr)
            addr = code_end(image, addr, limit, called)
    return starts
