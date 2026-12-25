"""Print the PyMethodDef entries, interned-string slots and argument-name arrays of a 32-bit ARM
Cython module."""
import struct, sys

METH_FLAGS = {1, 2, 3, 4, 8, 0x80, 0x82, 0x83, 0x84, 0x88}

b = open(sys.argv[1], 'rb').read()
shoff, = struct.unpack_from('<I', b, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', b, 0x2e)
hdrs = [struct.unpack_from('<10I', b, shoff + i * shentsize) for i in range(shnum)]
strtab = hdrs[shstrndx][4]
secs = {b[strtab + h[0]:b.index(b'\0', strtab + h[0])].decode(): h for h in hdrs}


def within(va, name):
    s = secs[name]
    return s[3] <= va < s[3] + s[5]


def cstr(va, n=None):
    off = va - secs['.rodata'][3] + secs['.rodata'][4]
    return b[off:b.index(b'\0', off) if n is None else off + n]


_, _, _, data_va, data_off, data_size, *_ = secs['.data']
slots = {}
for off in range(data_off, data_off + data_size - 20, 4):
    va = off - data_off + data_va
    name, func, flags, _ = struct.unpack_from('<IIiI', b, off)
    if within(name, '.rodata') and within(func, '.text') and flags in METH_FLAGS:
        print(f'mdef {va:#x} {func:#x} {flags:#x} {cstr(name).decode()}')
    p, s, n, enc, is_unicode, is_str, intern = struct.unpack_from('<IIiIbbb', b, off)
    if (within(p, '.bss') or within(p, '.data')) and within(s, '.rodata') and enc == 0 \
            and {is_unicode, is_str, intern} <= {0, 1} and n > 0 and cstr(s, n)[-1] == 0:
        value = cstr(s, n - 1)
        slots[p] = f'{value.decode() if is_unicode or is_str else value!r}'
        print(f'slot {p:#x} {slots[p]}')

# Cython's __pyx_pyargnames: NULL-terminated arrays of slot addresses, one per argument parser.
run = []
for i, word in enumerate(struct.unpack_from(f'<{data_size // 4}I', b, data_off)):
    if word in slots:
        run.append(word)
        continue
    if word == 0 and run:
        print(f'args {data_va + 4 * (i - len(run)):#x} {" ".join(slots[w] for w in run)}')
    run = []
