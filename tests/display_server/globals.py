"""Work out the second column of programs/display_server/globals.txt: a name for the link that puts each variable at stock's place.

    python3 -I tests/display_server/globals.py programs/display_server/globals.txt

ld places the global variables without a value file by file, and within a file by a hash of their names. Stock's names are unknown, so
the build gives ours a number that leads to stock's order: that of the lines below each file's comment. Run it after a name changed.
"""
import re
import sys
from pathlib import Path

PLACES = 65521  # of ld's table; the names that are known, evdev.c's and LVGL's, stand in stock in this order
TRIES = 2000


def place(name: str) -> int:
    """bfd_hash_hash of binutils, modulo the size of the table."""
    value = 0
    for byte in name.encode():
        value = value + byte + (byte << 17) & 0xFFFFFFFF
        value ^= value >> 2
    value = value + len(name) + (len(name) << 17) & 0xFFFFFFFF
    return (value ^ value >> 2) % PLACES


def main(path: Path) -> None:
    lines, last = [], -1
    for line in path.read_text().splitlines():
        if not line or line.startswith('#'):
            last = -1
            lines.append(line)
            continue
        name = line.split()[0]
        if not re.fullmatch(r'[A-Za-z_]\w*', name):
            sys.exit(f'{path}: not a name: {line!r}')
        found = min((at, f'{name}_{n}') for n in range(TRIES) if (at := place(f'{name}_{n}')) > last)
        last = found[0]
        lines.append(f'{name} {found[1]}')
    path.write_text('\n'.join(lines) + '\n')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(Path(sys.argv[1]))
