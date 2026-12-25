"""Write the address of Creality's test server, which stock's wifi-server pings on one setting, into a C header for one
build of ServerMessage.c; the address is not in this repository.

usage: python3 -I programs/services/wifi-server/gen_address.py <stock usr/bin/wifi-server> <out .h>
The program must be 1.1.8.0's (sha256 checked). Prints nothing; exit 0 when written, 2 on bad input.
"""

import hashlib
import re
import sys
from pathlib import Path

SHA256 = '15a9a6143cdbb9c763306782ec24a4f9fd2516a2945c0d8b6b803041a9f382c9'
PLACE, LONGEST = 0xE47C, 64
ADDRESS = re.compile(rb'[0-9.]+:[0-9]+')


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        program = Path(sys.argv[1]).read_bytes()
        if hashlib.sha256(program).hexdigest() != SHA256:
            print(f'gen_address: {sys.argv[1]} is not wifi-server of 1.1.8.0', file=sys.stderr)
            return 2
        address = program[PLACE : PLACE + LONGEST].split(b'\0')[0]
        if ADDRESS.fullmatch(address) is None:
            print(f'gen_address: no address at {PLACE:#x}', file=sys.stderr)
            return 2
        note = '/* Written by gen_address.py from the stock program for one build; never commit it. */\n'
        Path(sys.argv[2]).write_text(f'{note}#define TEST_SERVER "{address.decode()}"\n')
    except OSError as e:
        print(f'gen_address: {e}', file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
