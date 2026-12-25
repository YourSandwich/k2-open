"""Write the bytes of the stock CFS image that cfs0_selftest.c's string cases compare with into a C header for one run.
cfs0_selftest.sh runs it; no byte of the image is in this repository.

usage: python3 -I tests/firmware/fn_diff/cfs0_selftest_stock.py <stock image> <out .h>   (exit 0 written, 2 on bad input)
"""

import hashlib
import sys
from pathlib import Path

IMAGE_SHA256 = '5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea'
# name: file offset and length: the image's last bytes, which no NUL ends, and 256 bytes without a NUL, the last apart
PIECES = {
    'SELFTEST_IMAGE_END': (0x2AE30, 8),
    'SELFTEST_STRCAP_HEAD': (0x2AB6C, 255),
    'SELFTEST_STRCAP_LAST': (0x2AC6B, 1),
}


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        image = Path(sys.argv[1]).read_bytes()
        if hashlib.sha256(image).hexdigest() != IMAGE_SHA256:
            print(f'{sys.argv[1]} is not cfs0_050_G32-cfs0_000_153.bin', file=sys.stderr)
            return 2
        lines = [
            f'#define {name} {" ".join(f'"\\x{b:02x}"' for b in image[at : at + size])}\n'
            for name, (at, size) in PIECES.items()
        ]
        Path(sys.argv[2]).write_text('/* Written from the stock image for one run; never commit it. */\n' + ''.join(lines))
    except OSError as e:
        print(f'cfs0_selftest_stock: {e}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
