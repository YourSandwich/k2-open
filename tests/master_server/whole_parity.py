"""Compares a linked program or library with stock's as a whole: kind and loader, the segments with their rights, libraries in order,
imported and exported names with their versions, and every loaded section's place and size, then its words.
usage: python3 -I tests/master_server/whole_parity.py PROGRAM [STOCK]; STOCK below K2_ROOTFS, usr/bin/master-server when
not given. Exit 0 all alike, 1 something differs, 2 no such file.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

ROOTFS = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
SECTION = re.compile(r'^ +\[ *[1-9]\d*\] (.*)', re.M)


def readelf(path, option):
    return subprocess.run(['readelf', '-W', option, str(path)], env={**os.environ, 'LC_ALL': 'C'}, check=True,
                          capture_output=True, text=True).stdout


def facts(path):
    """What must be alike, by its title, as lists of lines."""
    header, dynamic = readelf(path, '-hl'), readelf(path, '-d')
    imported, exported = [], []
    for line in readelf(path, '--dyn-syms').splitlines():
        field = line.split()
        if len(field) < 8 or not field[0].rstrip(':').isdigit():
            continue
        # A name without its version: "@@GLIBC_2.4 (2)" counts the versions of this one file.
        (imported if field[6] == 'UND' else exported).append(' '.join((*field[3:6], field[7])))
    # The rights of the PHDR segment depend on the linker's age, and nothing reads them.
    segments = re.findall(r'^ +(?!PHDR)[A-Z][A-Z_]+ +0x[0-9a-f]+ 0x.*', header, re.M)
    return {'kind': re.findall(r'^ +(?:Type|Machine|Flags): .*|interpreter: .*(?=])', header, re.M),
            'segments': [' '.join(line.split()) for line in segments],
            'libraries': re.findall(r'NEEDED.*\[(.*)\]', dynamic),
            'flags': re.findall(r'\((FLAGS\w*|BIND_NOW|RPATH|RUNPATH)\) +(.*)', dynamic),
            'imported names': sorted(imported), 'exported names': sorted(exported)}


def sections(path):
    """Every loaded section: address, size and bytes; and the names of the others."""
    data, loaded, others = path.read_bytes(), {}, []
    for line in SECTION.findall(readelf(path, '-S')):
        name, kind, *numbers, _, _, _ = line.split()
        address, offset, size = (int(number, 16) for number in numbers[:3])
        if 'A' in ''.join(numbers[4:]):
            loaded[name] = address, size, b'' if kind == 'NOBITS' else data[offset:offset + size]
        else:
            others.append(name)
    return loaded, others


def told(ours, stock):
    """How a section compares: only words at the same place can be compared one by one."""
    (address, size, data), (address_b, size_b, data_b) = stock, ours
    if size != size_b:
        return f'{size_b - size:+d} bytes'
    if data == data_b:
        return 'same bytes' + ('' if address == address_b else ', at another place')
    apart = [address + i for i in range(0, len(data), 4) if data[i:i + 4] != data_b[i:i + 4]]
    return f'{len(apart)} of {(size + 3) // 4} words differ, from {apart[0]:#x}'


def main(program, stock_program):
    differs = False
    stock, ours = facts(stock_program), facts(program)
    for title in stock:
        if stock[title] == ours[title]:
            print(f'same {title}: {len(stock[title])}')
            continue
        differs = True
        lacks = [item for item in stock[title] if item not in ours[title]]
        more = [item for item in ours[title] if item not in stock[title]]
        print(f'{title} differ: {len(lacks)} of {len(stock[title])} missing, {len(more)} that stock has not'
              + ('' if lacks or more else ', another order'))
        for sign, items in (('-', lacks), ('+', more)):
            print(*(f'  {sign} {item}' for item in items), sep='\n', end='\n' if items else '')
    (stock, stock_others), (ours, our_others) = sections(stock_program), sections(program)
    none = (0, 0, b'')
    for name in [*stock, *(name for name in ours if name not in stock)]:
        a, b = stock.get(name, none), ours.get(name, none)
        differs |= a != b
        print(f'{name:16} {a[1]:#9x} {b[1]:#9x} {told(b, a)}')
    print('not loaded, so not compared: stock', *stock_others, '- ours', *our_others)
    return differs


if __name__ == '__main__':
    files = [Path(sys.argv[1]) if sys.argv[1:] else ROOTFS, ROOTFS / (sys.argv[2] if sys.argv[2:] else 'usr/bin/master-server')]
    if len(sys.argv) > 3 or not all(f.is_file() for f in files):
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main(*files))
