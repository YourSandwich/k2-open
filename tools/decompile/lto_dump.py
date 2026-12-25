"""Read a closed chelper object's GCC 8.3 LTO bytecode with the reader image and check it.

Relinks the stock object (-flto -fPIC -r) inside localhost/k2-gcc83-lto:c, writing the per-pass
GIMPLE dumps (with source lines) to ~/.cache/k2-open/work/gimple/<name>/, then looks
for every relinked function in stock c_helper.so's .text, with the words at relocation sites
masked. A function found there is the shipped code regenerated from the bytecode; for one that
is not, the closest aligned candidate and its differing word offsets are printed.
-ffunction-sections only places each function in its own section, so references between functions
keep their relocations; an 8-byte aligned literal can still shift by one padding word.

Usage: python3 tools/decompile/lto_dump.py serial_485_queue.o [...]
"""
import os, re, struct, subprocess, sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ROOTFS = os.environ.get('K2_ROOTFS') or os.path.expanduser('~/k2-firmware/1.1.8.0/rootfs')
STOCK = os.path.realpath(os.path.join(ROOTFS, 'usr/share/klipper/klippy/chelper'))
WORK = os.path.expanduser('~/.cache/k2-open/work/gimple')
READER = '''cp /stock/{obj} . && arm-linux-gnueabihf-gcc -flto -fno-use-linker-plugin \
  -flto-partition=none -O2 -fPIC -ffunction-sections -r -nostdlib -fdump-tree-all-lineno -o m.r.o {obj}'''


def sections(b):
    shoff, = struct.unpack_from('<I', b, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', b, 0x2e)
    hdrs = [struct.unpack_from('<10I', b, shoff + i * shentsize) for i in range(shnum)]
    strtab = hdrs[shstrndx][4]
    return [(b[strtab + h[0]:b.index(b'\0', strtab + h[0])].decode(), *h[1:]) for h in hdrs]


def functions(path):
    """Yield (name, code, masked word offsets) for every function symbol of a relocatable object."""
    b = open(path, 'rb').read()
    secs = sections(b)
    sym = next(s for s in secs if s[1] == 2)
    strtab = secs[sym[6]][4]
    for i in range(0, sym[5], 16):
        name, value, size, info, _, shndx = struct.unpack_from('<IIIBBH', b, sym[4] + i)
        if info & 0xf != 2 or not size:
            continue
        sec = secs[shndx]
        rel = next((s for s in secs if s[0] == '.rel' + sec[0]), None)
        offsets = [struct.unpack_from('<I', b, rel[4] + j)[0] for j in range(0, rel[5], 8)] if rel else []
        sites = {r - value for r in offsets if value <= r < value + size}
        yield (b[strtab + name:b.index(b'\0', strtab + name)].decode(),
               b[sec[4] + value:sec[4] + value + size], sites)


def check(obj):
    out = os.path.join(WORK, obj.removesuffix('.o'))
    os.makedirs(out, exist_ok=True)
    subprocess.run(['podman', 'run', '--rm', '-v', f'{out}:/w', '-v', f'{STOCK}:/stock:ro', '-w', '/w',
                    'localhost/k2-gcc83-lto:c', 'sh', '-ec', READER.format(obj=obj)], check=True)
    so = open(os.path.join(STOCK, 'c_helper.so'), 'rb').read()
    text = next(s for s in sections(so) if s[0] == '.text')
    so_va, so_text = text[3], so[text[4]:text[4] + text[5]]
    for name, code, sites in functions(os.path.join(out, 'm.r.o')):
        words = range(0, len(code), 4)
        pattern = b''.join(b'....' if i in sites else re.escape(code[i:i + 4]) for i in words)
        hits = [m.start() for m in re.finditer(pattern, so_text, re.DOTALL) if m.start() % 4 == 0]
        if hits:
            where = ', '.join(hex(so_va + h) for h in hits)
        else:
            def diffs(pos):
                return [i for i in words if i not in sites and so_text[pos + i:pos + i + 4] != code[i:i + 4]]
            best = min(range(0, len(so_text) - len(code), 4), key=lambda p: len(diffs(p)))
            where = f'NOT FOUND; closest {hex(so_va + best)} differs at {[hex(i) for i in diffs(best)]}'
        print(f'{obj} {name}: {len(code)} bytes, {len(sites)} masked words, c_helper.so: {where}')


for obj in sys.argv[1:]:
    check(obj)
