"""Annotate Ghidra C from DecompileAll.java: every DAT_<addr> literal-pool word gets its 32-bit value,
the section it points into and, for a .rodata pointer, the C string there.

usage: python3 tools/decompile/elf_pool_annotate.py <elf> <decompiled.c> > <annotated.c>
"""
import re, sys
from elftools.elf.elffile import ELFFile

elf = ELFFile(open(sys.argv[1], 'rb'))
secs = [s for s in elf.iter_sections() if s['sh_addr']]


def section(addr):
    return next((s for s in secs if s['sh_addr'] <= addr < s['sh_addr'] + s['sh_size']), None)


def word(addr):
    s = section(addr)
    if s is None or s['sh_type'] == 'SHT_NOBITS':
        return None
    off = addr - s['sh_addr']
    return int.from_bytes(s.data()[off:off + 4], 'little')


def note(m):
    v = word(int(m.group(1), 16))
    if v is None:
        return m.group(0)
    s = section(v)
    if s is not None and s.name == '.rodata':
        d = s.data()[v - s['sh_addr']:]
        return f'{m.group(0)}/*{v:#x} {d[:d.index(b"\0")].decode("latin1")!r}*/'
    return f'{m.group(0)}/*{v:#x}{" " + s.name if s is not None else ""}*/'


sys.stdout.write(re.sub(r'\bDAT_([0-9a-f]{8})\b', note, open(sys.argv[2]).read()))
