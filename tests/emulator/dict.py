"""Extract the klipper identify dictionary from a firmware image and print its proof.

usage: dict.py <out_dir> <mcu_name>=<image> ...  ->  <out_dir>/<mcu_name>.dict
"""
import hashlib, json, struct, sys, zlib
from pathlib import Path

IDENTIFY_KEYS = {'commands', 'responses', 'config', 'version', 'build_versions'}


def find_dicts(image):
    for off in range(len(image) - 1):
        if image[off] != 0x78 or (image[off] << 8 | image[off + 1]) % 31:
            continue
        z = zlib.decompressobj()
        try:
            data = z.decompress(image[off:])
            ident = json.loads(data)
        except (zlib.error, ValueError):
            continue
        if z.eof and isinstance(ident, dict) and IDENTIFY_KEYS <= ident.keys():
            yield off, len(image) - off - len(z.unused_data), data, ident


def load_address(image, off):
    if image[:4] != b'\x7fELF':
        base = struct.unpack_from('<I', image, 4)[0] & ~0xfff
        return base + off, f'raw image, base {base:#x} (reset vector rounded to 4 KiB)'
    shoff, = struct.unpack_from('<I', image, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', image, 0x2e)
    sections = [struct.unpack_from('<6I', image, shoff + i * shentsize) for i in range(shnum)]
    names = sections[shstrndx][4]
    for name, kind, _, addr, offset, size in sections:
        if addr and kind != 8 and offset <= off < offset + size:
            section = image[names + name:image.index(b'\0', names + name)].decode()
            return addr + off - offset, f'ELF section {section} [{offset:#x}, {offset + size:#x})'
    return None, 'ELF, not inside an allocated section'


def references(image, addr):
    words = [w for w, in struct.iter_unpack('<I', image[:len(image) & ~3])]
    literals = [f'literal {4 * k:#x}' for k, w in enumerate(words) if w == addr]
    # ARM-mode movw/movt pair on one register (how ARMv7 Linux code forms addresses)
    imm16 = lambda w: (w >> 4 & 0xf000) | (w & 0xfff)
    pairs = [f'movw/movt {4 * k:#x}' for k, (lo, hi) in enumerate(zip(words, words[1:]))
             if lo & 0x0ff00000 == 0x03000000 and hi & 0x0ff00000 == 0x03400000
             and (lo ^ hi) & 0xf000 == 0 and imm16(hi) << 16 | imm16(lo) == addr]
    return literals + pairs


out_dir = Path(sys.argv[1])
out_dir.mkdir(parents=True, exist_ok=True)
for arg in sys.argv[2:]:
    name, path = arg.split('=', 1)
    image = Path(path).read_bytes()
    found = list(find_dicts(image))
    print(f'== {name}: {path}\n  image sha256 {hashlib.sha256(image).hexdigest()} size {len(image)}')
    if len(found) != 1:
        sys.exit(f'  expected exactly one identify stream, found {len(found)}')
    off, used, data, ident = found[0]
    addr, where = load_address(image, off)
    config = ident['config']
    stem = Path(path).stem
    print(f'  stream at {off:#x}, {used} B -> {len(data)} B, zlib adler32 ok, sha256 {hashlib.sha256(data).hexdigest()}',
          f'  {where}; load address {addr:#x}' if addr else f'  {where}',
          f'  code references to it: {references(image, addr) if addr else []}',
          f'  version {ident["version"]!r}',
          f'  build_versions {ident["build_versions"]!r}',
          f'  version / build_versions in raw image: {ident["version"].encode() in image} / {ident["build_versions"].encode() in image}',
          f'  MCU {config.get("MCU")} CLOCK_FREQ {config.get("CLOCK_FREQ")} SERIAL_BAUD {config.get("SERIAL_BAUD")}',
          f'  {len(ident["commands"])} commands, {len(ident["responses"])} responses', sep='\n')
    if '-' in stem:
        tag = stem.split('-', 1)[1]
        print(f'  filename tag {tag!r} in raw image: {tag.encode() in image}')
    (out_dir / f'{name}.dict').write_bytes(data)
