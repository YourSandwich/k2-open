"""Position-independent code in the form the lifter reads: each address that stock's code works out from the program counter becomes
one 'movw' with the whole address, a jump table of branches the 'ldrls pc' of the other programs."""
import re
import struct

SHT_REL, SHF_ALLOC = 9, 2
R_ARM_ABS32, R_ARM_COPY, R_ARM_GLOB_DAT = 2, 20, 21
NEAR = 12     # so many instructions lie at most between the load of a distance and its use


def imports(raw, sections):
    """address -> the name of what the loader puts there: a function's or a variable's address, or a copied variable itself"""
    out = {}
    for s in sections:
        if s[1] != SHT_REL or not s[2] & SHF_ALLOC:
            continue
        symbols = sections[s[6]]
        for at in range(s[4], s[4] + s[5], 8):
            place, info = struct.unpack_from('<II', raw, at)
            name = sections[symbols[6]][4] + struct.unpack_from('<I', raw, symbols[4] + 16 * (info >> 8))[0]
            if info & 0xff in (R_ARM_ABS32, R_ARM_COPY, R_ARM_GLOB_DAT) and raw[name]:
                out[place] = raw[name:raw.index(0, name)].decode()
    return out


def absolute(ins, word, table, size, names):
    """The listing with plain addresses; stock's table of addresses is at table, names is what imports() says. A distance that no
    instruction adds to the program counter is a place in that table."""
    out = dict(ins)
    held = {}    # register -> the distance it was loaded with, and how long ago
    for a in sorted(ins):
        op, arg = ins[a]
        if op == 'push' or op == 'sub' and arg.startswith('sp, sp') and ins.get(a + 4, ('',))[0] == 'push':
            held = {}
        if op == 'addls' and arg.startswith('pc, pc, '):
            out[a] = 'ldrls', f'pc, [{arg[4:]}]'
            continue
        target = arg.split(',')[0]
        held = {r: (v, n + 1) for r, (v, n) in held.items() if n < NEAR}
        if op == 'ldr' and (m := re.fullmatch(r'(\w+), \[pc, #(-?\d+)\]', arg)):
            held[target] = word(a + 8 + int(m[2])), 0
        elif op == 'add' and (m := re.fullmatch(r'(\w+), pc, (\w+)', arg)) and m[2] in held:
            address = held.pop(m[2])[0] + a + 8 & 0xffffffff
            out[a] = 'movw', f'{target}, #{address}'
            continue
        elif op == 'ldr' and (m := re.fullmatch(r'(\w+), \[(\w+), (\w+)\]', arg)) and m[3] in held and held[m[3]][0] < size:
            entry = table + held.pop(m[3])[0]
            out[a] = 'movw', f'{target}, #{entry if entry in names else word(entry)}'
        if op.startswith(('ldr', 'mov', 'add', 'sub')):
            if op != 'ldr' or '[pc' not in arg:
                held.pop(target, None)
    return out


def jump(ins, word, a):
    """Entry a of a jump table: an address, or the branch that stands there."""
    op, arg = ins.get(a, ('', ''))
    return int(arg, 16) if op == 'b' else word(a)
