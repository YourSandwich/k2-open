"""Stock's protobuf-c messages, and which function packs, unpacks or frees which.

    python3 protobuf.py [-f]     the generated functions with their names (for prepare.sh); -f: every message, its fields
"""
import re
import struct
import sys
from pathlib import Path

MAGIC = struct.pack('<I', 0x28aaeef9)
LABEL = ('required', 'optional', 'repeated', 'none')
TYPE = 'int32 sint32 sfixed32 int64 sint64 sfixed64 uint32 fixed32 uint64 fixed64 float double bool enum string bytes message'.split()


def descriptors(raw, sections, section_name):
    """address -> (message, C name, struct size, [(field, id, label, type, has offset, offset)])"""
    loaded = [s for s in sections if s[1] == 1 and s[2] & 2]

    def word(a):
        return next(struct.unpack_from('<I', raw, s[4] + a - s[3])[0] for s in loaded if s[3] <= a < s[3] + s[5])

    def text(a):
        s = next(s for s in loaded if s[3] <= a < s[3] + s[5])
        return raw[s[4] + a - s[3]:raw.index(0, s[4] + a - s[3])].decode()

    def found(s):
        at = raw.find(MAGIC, s[4], s[4] + s[5])
        while at >= 0:
            yield at - s[4] + s[3]
            at = raw.find(MAGIC, at + 1, s[4] + s[5])
    out = {}
    for s in loaded:
        if section_name(s) not in ('.rodata', '.data', '.data.rel.ro'):
            continue
        for a in found(s):
            if a % 4 == 0 and a < s[3] + s[5] - 60:
                fields = [[word(word(a + 28) + 48 * i + 4 * k) for k in range(6)] for i in range(word(a + 24))]
                out[a] = text(word(a + 4)), text(word(a + 12)), word(a + 20), [(text(f[0]), *f[1:]) for f in fields]
    return out


def generated(lift):
    """address -> name of each function that hands one message's descriptor to protobuf_c_message_*"""
    def stored(a):
        try:
            return lift.word(a)
        except ValueError:    # nothing of the file lies there
            return None
    declared = {k.replace('_', '').lower(): k for k in lift.SYM.protos if '__' in k}
    for a in lift.STARTS:
        message = kind = None
        half = {}
        for x in range(a, min(lift.fend(a), a + 0x100), 4):
            op, arg = lift.INS.get(x, ('', ''))
            value = None
            if (m := re.fullmatch(r'(\w+), #(\d+)', arg)) and op == 'movw':
                half[m[1]] = int(m[2])
            elif m and op == 'movt' and m[1] in half:
                value = half[m[1]] | int(m[2]) << 16
            elif op == 'ldr' and (m := re.search(r'\[pc(?:, #(\d+))?\]', arg)):
                value = lift.word(x + 8 + int(m[1] or 0))
                for y in range(x + 4, x + 20, 4):
                    near = re.fullmatch(r'\w+, r3, #(\d+)', lift.INS.get(y, ('', ''))[1])
                    if near and lift.INS[y][0] in ('sub', 'add') and int(near[1]) < 60:
                        value += int(near[1]) * (-1 if lift.INS[y][0] == 'sub' else 1)
                        break
            elif op in ('b', 'bl') and not kind:
                callee = lift.SYM.plt.get(int(arg, 16), '')
                if callee.startswith('protobuf_c_message_'):
                    kind = callee.removeprefix('protobuf_c_message_')
            if value in lift.PB and not message:
                message = lift.PB[value][1]
            elif not message and x < a + 16 and op == 'ldr' and value and (first := stored(value)) in lift.PB:    # copies the message's initial value
                message, kind = lift.PB[first][1], 'init'
                break
        name = message and kind and declared.get((message + kind).replace('_', '').lower())
        if name:
            yield a, name


def main():
    sys.path.insert(0, str(Path(__file__).parent))
    import lift
    if '-f' in sys.argv:
        for a, (message, c_name, size, fields) in lift.PB.items():
            print(f'{a:#x} {message} {c_name} size={size}')
            for name, number, label, kind, has, offset in fields:
                print(f'    {name} {number} {LABEL[label]} {TYPE[kind]} has@{has} @{offset}')
    else:
        for a, name in generated(lift):
            print(f'{a:#x}\t{name}')


if __name__ == '__main__':
    main()
