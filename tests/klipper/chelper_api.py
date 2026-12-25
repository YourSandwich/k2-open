# Static API check, run on the stock interpreter with klipper/chelper/src mounted at /src: every function the
# stock headers or cdef declare for a module written here has a Rust export with the same C signature,
# and every numeric macro of those headers is a Rust const with the same value.
#
# This file may be distributed under the terms of the GNU GPLv3 license.

import os, re, sys

sys.path.insert(0, '/usr/share/klipper/klippy')
import chelper

STOCK = '/usr/share/klipper/klippy/chelper'
CDEF = {'serial_485_queue': chelper.defs_serial_485_queue, 'msgblock_485': chelper.defs_serial_485_queue,
        'filament_change': chelper.defs_filament_change}
RUST_TO_C = {'u8': 'uint8_t', 'u32': 'uint32_t', 'c_int': 'int', 'i32': 'int', 'c_char': 'char',
             'f32': 'float', 'f64': 'double', 'c_void': 'void', 'rgb_t': 'rgb_t',
             'serial_485_queue': 'struct serial_485_queue', 'pull_message': 'struct pull_message'}


def c_type(t):
    t = ' '.join(t.replace('*', ' * ').split())
    return t[len('const '):] if t.startswith('const ') and '*' not in t else t


def rust_type(t):
    t = t.strip()
    for prefix, c_prefix in (('*const ', 'const '), ('*mut ', '')):
        if t.startswith(prefix):
            return c_type(c_prefix + rust_type(t[len(prefix):]) + ' *')
    return c_type(RUST_TO_C[t])


def c_prototypes(text):
    found = {}
    for ret, name, params in re.findall(r'([A-Za-z_][\w \*]*?)\s*\b(\w+)\s*\(([^()]*)\)\s*;', text):
        types = [c_type(re.sub(r'\s*\b\w+$', '', p)) for p in params.split(',') if p.strip() not in ('', 'void')]
        found[name] = (c_type(ret), types)
    return found


def rust_exports(text):
    found = {}
    for name, params, ret in re.findall(
            r'#\[unsafe\(no_mangle\)\]\s*pub unsafe extern "C" fn (\w+)\(([^)]*)\)(?:\s*->\s*([^{]+?))?\s*\{', text):
        types = [rust_type(p.split(':', 1)[1]) for p in params.split(',') if p.strip()]
        found[name] = (rust_type(ret) if ret else 'void', types)
    return found


failures = checked = 0
for module in sorted(f[:-3] for f in os.listdir('/src') if f.endswith('.rs') and f != 'lib.rs'):
    rust = open(f'/src/{module}.rs').read()
    header = open(f'{STOCK}/{module}.h').read()
    ours = rust_exports(rust)
    for where, protos in (('header', c_prototypes(header)), ('cdef', c_prototypes(CDEF[module]))):
        for name, sig in protos.items():
            if name.startswith(module) or where == 'header':
                checked += 1
                if ours.get(name) != sig:
                    failures += 1
                    print(f'{module}: {where} {name} {sig} != ours {ours.get(name)}')
    consts = dict(re.findall(r'pub const (\w+): \w+ = (\w+);', rust))
    for name, value in re.findall(r'#define\s+(\w+)\s+\(?(0x[0-9A-Fa-f]+|\d+)\)?\s', header):
        checked += 1
        if name not in consts or int(consts[name], 0) != int(value, 0):
            failures += 1
            print(f'{module}: macro {name} = {value} != ours {consts.get(name)}')
print(f'{checked - failures}/{checked} API items match')
sys.exit(1 if failures else 0)
