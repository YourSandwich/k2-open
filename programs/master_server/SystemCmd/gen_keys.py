"""Write the key and the start value of stock's encrypted-file reader into a C header for one build of SystemCmd.c; no
byte of either is in this repository.

usage: python3 -I programs/master_server/SystemCmd/gen_keys.py <stock usr/bin/master-server> <out .h>
The program must be 1.1.7.0's or 1.1.8.0's (sha256 checked). Prints nothing; exit 0 when written, 2 on bad input.
"""

import hashlib
import sys
from pathlib import Path

# sha256 of the program: file offsets of the two strings SystemCmdAesDecrypt copies its 16 bytes from
PLACES = {
    '150380bbbb2a6ecc2dd304e3a4406b758a6f3f11733424917b4ddb92e001002a': (0x1E98B4, 0x1E98F6),
    'b54803954b106ccf8aa0ced0b6fbee8b995bd7d0da07b64f4a145d9569f3c36e': (0x1F2070, 0x1F20B2),
}
NAMES = 'SYSTEMCMD_AES_KEY', 'SYSTEMCMD_AES_IV'
LONGEST = 128


def strings(program: bytes) -> list[bytes] | None:
    """The two strings, or None when the program is not a known one."""
    places = PLACES.get(hashlib.sha256(program).hexdigest())
    return places and [program[at : at + LONGEST].split(b'\0')[0] for at in places]


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        found = strings(Path(sys.argv[1]).read_bytes())
        if found is None or not all(s.isalnum() for s in found):
            print(f'gen_keys: {sys.argv[1]} is not master-server of 1.1.7.0 or 1.1.8.0', file=sys.stderr)
            return 2
        lines = [f'#define {name} "{s.decode()}"\n' for name, s in zip(NAMES, found, strict=True)]
        note = '/* Written by gen_keys.py from the stock program for one build; never commit it. */\n'
        Path(sys.argv[2]).write_text(note + ''.join(lines))
    except OSError as e:
        print(f'gen_keys: {e}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
