"""Compares the pictures of the two programs and puts each pair side by side.

usage: pages_compare.py OUT PAGE...    reads OUT/stock/PAGE.raw and OUT/ours/PAGE.raw, writes OUT/PAGE.png; exit 1 if one differs
       pages_compare.py --png PICTURE.raw PICTURE.png    one picture alone
In a PNG: stock's page, ours, and the differing points in white. The pages are turned upright.
"""
import struct, sys, zlib
from pathlib import Path

WIDTH, HEIGHT = 480, 800  # of the panel, which stands on its side: four bytes a point, blue first
GAP = 8


def points(path):
    raw = path.read_bytes()
    if len(raw) != WIDTH * HEIGHT * 4:
        sys.exit(f'{path}: {len(raw)} bytes are no picture')
    return [raw[at + 2:at - 1 if at else None:-1] for at in range(0, len(raw), 4)]


def upright(picture):
    """The rows of the page as one reads it: the panel's right edge is the top."""
    return [[picture[y * WIDTH + x] for y in range(HEIGHT)] for x in reversed(range(WIDTH))]


def png(path, rows):
    def part(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    size = struct.pack('>IIBBBBB', len(rows[0]), len(rows), 8, 2, 0, 0, 0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', size) + part(b'IDAT', zlib.compress(b''.join(b'\0' + b''.join(row) for row in rows))) + part(b'IEND', b''))


def main(out, pages):
    worst = 0
    for page in pages:
        stock, ours = (points(out / side / f'{page}.raw') for side in ('stock', 'ours'))
        differ = [a != b for a, b in zip(stock, ours)]
        marks = [b'\xff\xff\xff' if d else b'\0\0\0' for d in differ]
        between = [b'\x80\x80\x80'] * GAP
        png(out / f'{page}.png', [a + between + b + between + c for a, b, c in zip(*map(upright, (stock, ours, marks)))])
        count, empty = sum(differ), len(set(stock)) == 1
        print(f'{page}: ' + ('stock shows an empty page' if empty else f'{count} of {len(differ)} points differ' if count else 'the same picture'))
        worst |= bool(count or empty)
    return worst


if __name__ == '__main__':
    if sys.argv[1] == '--png':
        sys.exit(png(Path(sys.argv[3]), upright(points(Path(sys.argv[2])))))
    sys.exit(main(Path(sys.argv[1]), sys.argv[2:]))
