"""What Creality's older linker and its patchelf did to a program and ours does not.

    python3 -I programs/camera/older_linker.py exports FILE...          a --dynamic-list of the globals whose address the code of the objects
                                                                        takes from the table of addresses: that linker exported them. Names
                                                                        that a library among the files has are exported by every linker
    python3 -I programs/camera/older_linker.py names PROGRAM EXPORTS    the loader's names in that linker's order; the folder for libraries
                                                                        is emptied, keeps its place and is called DT_RUNPATH
"""
import struct
import sys
from pathlib import Path

SHT_SYMTAB, SHT_DYNAMIC, SHT_REL, SHT_DYNSYM, SHT_GNU_VERNEED = 2, 6, 9, 11, 0x6ffffffe
DT_NEEDED, DT_RPATH, DT_RUNPATH = 1, 15, 29
R_ARM_GOT_BREL = 26
STB_LOCAL = 0
ET_DYN = 3


def sections_of(data):
    offset, = struct.unpack_from('<I', data, 0x20)
    size, count = struct.unpack_from('<HH', data, 0x2e)
    return [struct.unpack_from('<10I', data, offset + i * size) for i in range(count)]


def exports(files):
    defined, taken, shared = set(), set(), set()
    for data in files:
        sections = sections_of(data)
        library = struct.unpack_from('<H', data, 0x10)[0] == ET_DYN
        table = next(s for s in sections if s[1] == (SHT_DYNSYM if library else SHT_SYMTAB))
        names = sections[table[6]][4]
        symbols = []
        for at in range(table[4], table[4] + table[5], 16):
            name, _, _, info, _, section = struct.unpack_from('<IIIBBH', data, at)
            symbols.append(data[names + name:data.index(0, names + name)].decode())
            if library:
                shared.add(symbols[-1])
            elif info >> 4 != STB_LOCAL and section:
                defined.add(symbols[-1])
        for s in sections:
            if s[1] == SHT_REL and not library:
                infos = (struct.unpack_from('<I', data, at + 4)[0] for at in range(s[4], s[4] + s[5], 8))
                taken.update(symbols[info >> 8] for info in infos if info & 0xff == R_ARM_GOT_BREL)
    return sorted(defined & taken - shared)


def names_in(data, sections, dynamic):
    """Every place in the file that holds an offset in the string table of the loader."""
    symbols = next(s for s in sections if s[1] == SHT_DYNSYM)
    yield from range(symbols[4], symbols[4] + symbols[5], 16)
    for at in range(dynamic[4], dynamic[4] + dynamic[5], 8):
        if struct.unpack_from('<I', data, at)[0] in (DT_NEEDED, DT_RPATH):
            yield at + 4
    for s in sections:
        if s[1] != SHT_GNU_VERNEED:
            continue
        at = s[4]
        for _ in range(s[7]):
            _, names, _, first, following = struct.unpack_from('<HHIII', data, at)
            yield at + 4
            name = at + first
            for _ in range(names):
                yield name + 8
                name += struct.unpack_from('<I', data, name + 12)[0]
            at += following


def as_stock(data, exported):
    """Puts the folder and then the exported names behind the other symbols' names, and empties the folder."""
    sections = sections_of(data)
    dynamic = next(s for s in sections if s[1] == SHT_DYNAMIC)
    symbols = next(s for s in sections if s[1] == SHT_DYNSYM)
    strings, size = sections[dynamic[6]][4:6]
    texts, at = {}, 0
    while at < size:
        texts[at] = bytes(data[strings + at:data.index(0, strings + at) + 1])
        at += len(texts[at])
    entry = next(at for at in range(dynamic[4], dynamic[4] + dynamic[5], 8) if struct.unpack_from('<I', data, at)[0] == DT_RPATH)
    folder, = struct.unpack_from('<I', data, entry + 4)
    named = [struct.unpack_from('<I', data, at)[0] for at in range(symbols[4], symbols[4] + symbols[5], 16)]
    moved = [folder, *(at for at in named if texts.get(at, b'')[:-1].decode() in exported)]
    versions = [at for at in texts if at > max(at for at in named if at not in moved) and at not in moved]
    place, new = {}, 0
    for old in [*(at for at in texts if at not in moved and at not in versions), *moved, *versions]:
        place[old] = new
        data[strings + new:strings + new + len(texts[old])] = texts[old]
        new += len(texts[old])
    for at in names_in(data, sections, dynamic):
        old, = struct.unpack_from('<I', data, at)
        start = max(p for p in texts if p <= old)    # one name can be the end of another
        struct.pack_into('<I', data, at, place[start] + old - start)
    struct.pack_into('<I', data, entry, DT_RUNPATH)
    data[strings + place[folder]] = 0


if __name__ == '__main__':
    match sys.argv[1:]:
        case ['exports', _, *_]:
            if names := exports([Path(p).read_bytes() for p in sys.argv[2:]]):
                print('{', *(f'{name};' for name in names), '};')
        case ['names', path, exported]:
            content = bytearray(Path(path).read_bytes())
            as_stock(content, Path(exported).read_text().replace(';', ' ').split())
            Path(path).write_bytes(content)
        case _:
            raise SystemExit(__doc__)
