"""Selftest of tools/image_part.py on a small made-up program: the object has the code, the calls by name, the tables and the start entry,
and input that does not fit is refused."""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / 'tools'))
import image_part
from image_part import InputError, Program

PLT, TEXT, RODATA, EXTAB, INDEX, INIT, BSS = 0x1000, 0x2000, 0x3000, 0x3100, 0x3200, 0x4000, 0x5000


def branch(at, to, always=0xeb): return always << 24 | (to - at - 8) // 4 & 0xffffff
def reach(at, to): return to - at & 0x7fffffff
def words(*values): return struct.pack(f'<{len(values)}I', *values)


# Two functions: the first calls the library's `puts` (second entry of the table) and jumps to `exit`, the second names the variable `stdout`.
CODE = words(branch(TEXT, PLT + 20 + 12), branch(TEXT + 4, PLT + 20, 0xea), branch(TEXT + 8, TEXT), BSS, 0xe12fff1e, 0xe12fff1e)
STRINGS = b'\0exit\0puts\0stdout\0mine\0'
SYMBOLS = bytes(16) + b''.join(struct.pack('<IIIBBH', *row) for row in (
    (1, 0, 0, 0x12, 0, 0), (6, 0, 0, 0x12, 0, 0), (11, BSS, 4, 0x11, 0, 9), (18, TEXT + 12, 8, 0x22, 0, 3)))
SECTIONS = [
    ('.plt', 1, PLT, bytes(20 + 24)), ('.rel.plt', 9, 0, words(0x6000, 1 << 8 | 22, 0x6004, 2 << 8 | 22)), ('.text', 1, TEXT, CODE),
    ('.rel.dyn', 9, 0, words(BSS, 3 << 8 | 20)), ('.dynsym', 11, 0, SYMBOLS), ('.dynstr', 3, 0, STRINGS), ('.rodata', 1, RODATA, b'constant'),
    ('.ARM.extab', 1, EXTAB, words(1, 2, 3, 4)),
    ('.ARM.exidx', image_part.EXIDX, INDEX, words(reach(INDEX, TEXT), reach(INDEX + 4, EXTAB), reach(INDEX + 8, TEXT + 12), reach(INDEX + 12, EXTAB + 8),
                                                 reach(INDEX + 16, TEXT + 20), 1)),
    ('.init_array', 14, INIT, words(TEXT + 12, TEXT + 20)), ('.ARM.attributes', 0x70000003, 0, b'A')]


def program(sections=SECTIONS):
    titles = b'\0' + b''.join(name.encode() + b'\0' for name, *_ in sections) + b'.shstrtab\0'
    body, heads = b'', [bytes(40)]
    for name, kind, address, data in [*sections, ('.shstrtab', 3, 0, titles)]:
        heads.append(struct.pack('<10I', titles.index(b'\0' + name.encode() + b'\0') + 1, kind, 0, address, 52 + len(body), len(data), 0, 0, 4, 0))
        body += data
    head = b'\x7fELF\x01\x01\x01' + bytes(9) + struct.pack('<HHIIIIIHHHHHH', 2, 40, 1, 0, 0, 52 + len(body), 0, 52, 0, 0, 40, len(heads), len(heads) - 1)
    return head + body + b''.join(heads)


def sections_of(raw):
    table, = struct.unpack_from('<I', raw, 32)
    count, names = struct.unpack_from('<HH', raw, 48)
    heads = [struct.unpack_from('<10I', raw, table + 40 * n) for n in range(count)]
    titles = raw[heads[names][4]:]
    return {titles[h[0]:].split(b'\0')[0].decode(): (h, raw[h[4]:h[4] + h[5]]) for h in heads}


def refused(raw, *spans):
    try:
        image_part.take(Program(raw), *spans)
    except InputError:
        return True
    return False


def main() -> int:
    whole = program()
    made = sections_of(image_part.take(Program(whole), (TEXT, TEXT + 20), (RODATA, RODATA + 8), None, (12, 4), [('first', TEXT)]))
    first = sections_of(image_part.take(Program(whole), (TEXT, TEXT + 12), None, None, None))
    table = sections_of(image_part.take(Program(whole), (TEXT, TEXT + 20), got=[('mine', TEXT + 16)]))
    names = made['.strtab'][1]
    symbols = [(names[n:].split(b'\0')[0].decode(), value, info, section) for n, value, _, info, _, section in struct.iter_unpack('<IIIBBH', made['.symtab'][1])]
    code = struct.unpack('<5I', made['.text'][1])
    places = [(at, info & 0xff, symbols[info >> 8][0]) for at, info in struct.iter_unpack('<II', made['.rel.text'][1])]
    long = bytearray(whole)
    struct.pack_into('<I', long, struct.unpack_from('<I', whole, 32)[0] + 40 * len(SECTIONS) + 20, 1 << 20)  # .ARM.attributes
    turned = words(*(reach(INDEX + 4 * n, to) for n, to in enumerate((TEXT, EXTAB + 8, TEXT + 12, EXTAB, TEXT + 20))), 1)
    turned = sections_of(image_part.take(Program(program([(*s[:3], turned) if s[0] == '.ARM.exidx' else s for s in SECTIONS])), (TEXT, TEXT + 20)))
    cases = {
        'calls into libraries by name': places == [(0, 28, 'puts'), (4, 29, 'exit'), (12, 2, 'stdout')] and code[:2] == (0xebfffffe, 0xeafffffe) and code[3] == 0,
        'its own calls as they were': code[2] == branch(TEXT + 8, TEXT) and code[4] == 0xe12fff1e,
        'its own name at its place': ('mine', 12, 0x22, 1) in symbols,
        'a name given to a function': ('first', 0, 0x12, 1) in symbols and refused(whole, (TEXT, TEXT + 20), None, None, None, [('far', TEXT + 20)]),
        'a word that is a place in the offset table': (16, 26, 'mine') in [
            (at, info & 0xff, 'mine') for at, info in struct.iter_unpack('<II', table['.rel.text'][1])] and table['.text'][1][16:20] == bytes(4),
        'constants': made['.rodata'][1] == b'constant',
        'the rows of both functions and their tables': made['.ARM.exidx'][1] == SECTIONS[8][3][:16] and made['.ARM.extab'][1] == words(1, 2, 3, 4),
        'the table ends where the next one begins': first['.ARM.exidx'][1] == SECTIONS[8][3][:8] and first['.ARM.extab'][1] == words(1, 2),
        'tables in another order than their rows': turned['.ARM.extab'][1] == words(1, 2, 3, 4),
        'the rows point to the code': made['.ARM.exidx'][0][6] == 1,
        'only its own start function': made['.init_array'][1] == words(TEXT + 12) and '.init_array' not in first,
        'no executable stack': made['.note.GNU-stack'][0][2] == 0,
        'room for its variables': made['.bss'][0][1] == 8 and made['.bss'][0][5] == 12,
        'addresses outside the code are refused': refused(whole, (TEXT, TEXT + 64), None, None, None) and refused(whole, (TEXT + 2, TEXT + 8), None, None, None),
        'constants outside are refused': refused(whole, (TEXT, TEXT + 20), (RODATA, RODATA + 12), None, None),
        'another kind of file is refused': refused(b'', (0, 0), None, None, None) and refused(whole[:4] + b'\x02' + whole[5:], (TEXT, TEXT + 4), None, None, None),
        'a program without a table of names is refused': refused(program([s for s in SECTIONS if s[0] != '.dynsym']), (TEXT, TEXT + 4), None, None, None),
        'a section behind the end of the file is refused': refused(bytes(long), (TEXT, TEXT + 20), None, None, None),
        'cut files never end in another error': all(refused(whole[:n], (TEXT, TEXT + 20), None, None, None) for n in range(0, len(whole), 7)),
    }
    failed = [name for name, right in cases.items() if not right]
    print(*(f'{name}: not so' for name in failed), f'{len(cases)} cases, {len(failed)} failed', sep='\n')
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
