"""Stock code a differential's cases reached: the code qemu's in_asm log shows translated inside one function, against
the function's own instructions (a linear Thumb sweep that skips the literal words it loads pc-relative and its
tbb/tbh tables). usage: coverage.py <name> <image> <image base> <function address> <size> <in_asm log>; exit 0 with
one line, 2 on bad input."""
import re
import struct
import sys
from pathlib import Path

REACHED = re.compile(r'^0x([0-9a-f]{8}):')
BYTES = re.compile(r'^OBJD-T: ([0-9a-f]+)$')
SHOWN = 16


def spans(text: str) -> list[tuple[int, int]]:
    """Code qemu translated: a block's start and its OBJD-T bytes, or one instruction's start where it disassembles."""
    found: list[tuple[int, int]] = []
    start, size = -1, 0
    for line in text.splitlines():
        if m := REACHED.match(line):
            if start >= 0:
                found.append((start, max(size, 1)))
            start, size = int(m.group(1), 16), 0
        elif (b := BYTES.match(line)) and start >= 0:
            size += len(b.group(1)) // 2
    if start >= 0:
        found.append((start, max(size, 1)))
    return found


def literal(at: int, h: int, h2: int, wide: bool) -> tuple[int, int] | None:
    """The address and length of the literal a pc-relative ldr or vldr at `at` loads, else None."""
    pc = (at + 4) & ~3
    if not wide and h & 0xf800 == 0x4800:
        return pc + (h & 0xff) * 4, 4
    if wide and h & 0xff7f == 0xf85f:
        return pc + (h2 & 0xfff if h & 0x80 else -(h2 & 0xfff)), 4
    if wide and h & 0xff3f == 0xed1f and h2 & 0x0e00 == 0x0a00:
        return pc + ((h2 & 0xff) * 4 if h & 0x80 else -(h2 & 0xff) * 4), 8 if h2 & 0x100 else 4
    return None


def table(img: bytes, base: int, at: int, h: int, h2: int) -> range:
    """The bytes of the jump table a tbb/tbh [pc, rm] at `at` reads: entries up to the lowest target."""
    if h != 0xe8df or h2 & 0xffe0 != 0xf000:
        return range(0)
    step = 2 if h2 & 0x10 else 1
    start = end = at + 4
    low = 1 << 32
    while end < low and end + step - base <= len(img):
        entry = img[end - base] if step == 1 else struct.unpack_from('<H', img, end - base)[0]
        low = min(low, start + 2 * entry)
        end += step
    return range(start, end + (end & 1))


def sweep(img: bytes, base: int, start: int, size: int) -> list[int]:
    """The function's instruction starts, skipping data its own loads and tables mark."""
    data: set[int] = set()
    starts: list[int] = []
    at = start
    while at < start + size and at + 2 - base <= len(img):
        if at in data:
            at += 2
            continue
        h = struct.unpack_from('<H', img, at - base)[0]
        wide = h >> 11 in (0b11101, 0b11110, 0b11111) and at + 4 - base <= len(img)
        h2 = struct.unpack_from('<H', img, at + 2 - base)[0] if wide else 0
        starts.append(at)
        lit = literal(at, h, h2, wide)
        if lit:
            data.update(range(lit[0], lit[0] + lit[1], 2))
        if wide:
            data.update(a for a in table(img, base, at, h, h2) if a % 2 == 0)
        at += 4 if wide else 2
    return starts


def main() -> int:
    """Print the reached share and the unreached ranges of one function."""
    if len(sys.argv) != 7:
        print(__doc__, file=sys.stderr)
        return 2
    name, image, base_s, start_s, size_s, log = sys.argv[1:7]
    try:
        img = Path(image).read_bytes()
        base, start, size = int(base_s, 0), int(start_s, 0), int(size_s, 0)
        text = Path(log).read_text(errors='replace')
    except (OSError, ValueError) as e:
        print(f'coverage {name}: {e}', file=sys.stderr)
        return 2
    if not 0 <= start - base < len(img) or not 0 < size <= len(img):
        print(f'coverage {name}: {start:#x}+{size:#x} is not in the image', file=sys.stderr)
        return 2
    blocks = spans(text)
    starts = sweep(img, base, start, size)
    reached = {a for a in starts if any(lo <= a < lo + n for lo, n in blocks)}
    ranges: list[list[int]] = []
    for i, a in enumerate(starts):
        if a in reached:
            continue
        if ranges and ranges[-1][1] == starts[i - 1]:
            ranges[-1][1] = a
        else:
            ranges.append([a, a])
    unreached = ', '.join(f'{a:#x}-{b:#x}' if a != b else f'{a:#x}' for a, b in ranges[:SHOWN])
    more = f' and {len(ranges) - SHOWN} more' if len(ranges) > SHOWN else ''
    hit = sum(a in reached for a in starts)
    print(f'coverage {name} {start:#x}+{size:#x}: reached {hit} of {len(starts)} instructions; '
          f'unreached {unreached or "none"}{more}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
