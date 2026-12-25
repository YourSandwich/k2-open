"""Selftest of whole_parity.py on two of stock's programs: each equals itself, and one changed byte in any loaded section is found,
as is a stack that may be executed.

    python3 -I tests/master_server/whole_parity_selftest.py SCRATCH [PROGRAM...]     below K2_ROOTFS; exit 0: all found

display-server has a section larger than 16 MB, which a pattern for six digits once passed over without a word.
"""
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE))
import whole_parity
from static_parity import Elf

SHF_ALLOC, SHT_NOBITS = 2, 8
PT_GNU_STACK, PF_X = 0x6474e551, 1


def compare(program: Path, stock: Path) -> tuple[int, str]:
    done = subprocess.run([sys.executable, '-I', HERE / 'whole_parity.py', program, stock], capture_output=True, text=True, check=False)
    return done.returncode, done.stdout


def missed(stock: Path, copy: Path) -> list[str]:
    """What the comparison does not see: 'itself' when stock differs from stock, else the sections with a changed byte."""
    found = [] if compare(stock, stock)[0] == 0 else ['itself']
    elf = Elf(stock)
    for name, header in zip(elf.names, elf.secs, strict=True):
        _, kind, flags, _, offset, size, *_ = header
        if not flags & SHF_ALLOC or kind == SHT_NOBITS or not size:
            continue
        data = bytearray(elf.data)
        data[offset + size - 1] ^= 1
        copy.write_bytes(data)
        code, lines = compare(copy, stock)
        if code != 1 or not any(line.startswith(f'{name} ') and 'differ' in line for line in lines.splitlines()):
            found.append(name)
    table, = struct.unpack_from('<I', elf.data, 28)
    size, count = struct.unpack_from('<HH', elf.data, 42)
    for header in range(table, table + size * count, size):
        if struct.unpack_from('<I', elf.data, header)[0] == PT_GNU_STACK:
            data = bytearray(elf.data)
            data[header + 24] |= PF_X
            copy.write_bytes(data)
            code, lines = compare(copy, stock)
            if code != 1 or 'segments differ' not in lines:
                found.append('an executable stack')
    return found


def main(argv: list[str]) -> int:
    if not argv:
        print(__doc__, file=sys.stderr)
        return 2
    copy = Path(argv[0]).resolve() / 'changed'
    copy.parent.mkdir(parents=True, exist_ok=True)
    bad = 0
    for name in argv[1:] or ['usr/bin/master-server', 'usr/bin/display-server']:
        found = missed(whole_parity.ROOTFS / name, copy)
        print(f'{name}: ' + (f'not seen: {", ".join(found)}' if found else 'every changed section and an executable stack are seen'))
        bad |= bool(found)
    copy.unlink()
    return bad


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
