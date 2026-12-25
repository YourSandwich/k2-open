"""Print the protobuf-c message descriptors of a 32-bit ARM ELF as a .proto-like schema.

Usage: python3 tools/decompile/pbc_schema.py <elf> > <name>.proto.txt
"""
import struct, sys

MESSAGE_MAGIC = 0x28aaeef9
TYPES = ('int32 sint32 sfixed32 int64 sint64 sfixed64 uint32 fixed32 uint64 fixed64 float double '
         'bool enum string bytes message').split()
LABELS = ('required', 'optional', 'repeated', '')

b = open(sys.argv[1], 'rb').read()
phoff, = struct.unpack_from('<I', b, 0x1c)
phentsize, phnum = struct.unpack_from('<HH', b, 0x2a)
headers = [struct.unpack_from('<8I', b, phoff + i * phentsize) for i in range(phnum)]
loads = [(vaddr, offset, filesz) for ptype, offset, vaddr, _, filesz, *_ in headers if ptype == 1]


def off(va):
    for vaddr, offset, filesz in loads:
        if vaddr <= va < vaddr + filesz:
            return va - vaddr + offset


def cstr(va):
    o = off(va)
    return b[o:b.index(b'\0', o)].decode('utf-8', 'replace')


msgs = {}
for vaddr, offset, filesz in loads:
    for o in range(offset, offset + filesz - 60, 4):
        magic, name, _, _, package, _, n_fields, fields = struct.unpack_from('<8I', b, o)
        if magic == MESSAGE_MAGIC:
            msgs[o - offset + vaddr] = cstr(name), package and cstr(package), n_fields, fields

for name, package, n_fields, fields in sorted(msgs.values()):
    print(f'message {name} {{' + (f'  // package {package}' if package else ''))
    for i in range(n_fields):
        fname, fid, label, ftype, _, _, desc = struct.unpack_from('<7I', b, off(fields) + 48 * i)
        t = TYPES[ftype]
        if t in ('message', 'enum'):
            t = msgs[desc][0] if desc in msgs else f'{t}@{desc:#x}'
        print('  ' + ' '.join(filter(None, (LABELS[label], t, cstr(fname), '=', f'{fid};'))))
    print('}')
