"""Check renode/BlockPtyTerminal.cs in Renode: relay chunks reach CH32USART with the line rs485_bus.py asks for.

usage: K2_SLOT_HELD=1 python3 tests/emulator/block_pty_selftest.py [renode_dir]   (exit 2 outside
       the slot)
A ch32v30x.repl machine spins on a jump while its USART3 (230400 Bd, receiving) is fed relay chunks
through the terminal's PTY, one write per case, and the USART's Debug log gives the bytes between IDLEs:
two chunks asking for an idle frame, read together as from a late reader, stay two frames; one chunk of
two frames, as from one write of one sender, stays one; bytes outside a frame asking for none follow
a frame without an IDLE between.
Needs Renode (K2_RENODE, default ~/opt/renode-1.17.0/renode).
"""
import os, re, subprocess, sys, tempfile, time, tty
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from renode_stdin import held_stdin

if 'K2_SLOT_HELD' not in os.environ:
    print(f'{Path(__file__).name}: starts Renode; set K2_SLOT_HELD=1 when no other Renode run is on this machine', file=sys.stderr)
    sys.exit(2)

RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
renode_dir = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).with_name('renode')).resolve()
FRAME_A = bytes.fromhex('f78104000e0280')
FRAME_B = bytes.fromhex('f78204000e8209')
STRAY = bytes(3)


def chunk(data, idle=True):
    """A forwarded chunk as rs485_bus.py writes it to a board."""
    return bytes([idle, len(data) & 0xFF, len(data) >> 8]) + data


CASES = [  # (name, one write to the terminal's PTY, bytes between IDLEs)
    ('two chunks asking for idle, read together: two frames', chunk(FRAME_A) + chunk(FRAME_B), [7, 7]),
    ("one chunk of one sender's two frames: contiguous", chunk(FRAME_A + FRAME_B), [14]),
    ('bytes outside a frame asking for no idle: contiguous', chunk(FRAME_A) + chunk(STRAY, False), [10]),
]

with tempfile.TemporaryDirectory() as tmp:
    pty, log = f'{tmp}/usart3.pty', f'{tmp}/renode.log'
    Path(f'{tmp}/test.resc').write_text(
        f'logFile @{log}\npath add @{renode_dir}\nmach create "t"\nmachine LoadPlatformDescription @ch32v30x.repl\n'
        'sysbus WriteDoubleWord 0xF0020000 0x6F\ncpu PC 0xF0020000\n'  # jal zero, 0: spin while time passes
        'sysbus WriteDoubleWord 0x40004808 0x138\nsysbus WriteDoubleWord 0x4000480C 0x2004\n'  # BRR 230400 Bd; UE, RE
        'logLevel 0 sysbus.usart3\ninclude @BlockPtyTerminal.cs\n'
        f'emulation CreateBlockPtyTerminal "term" @{pty}\nconnector Connect sysbus.usart3 term\nstart\n')
    with held_stdin() as (r, w):
        renode = subprocess.Popen([RENODE, '--disable-gui', '--console', '-e', f'include @{tmp}/test.resc'],
                                  stdin=r, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        while not os.path.exists(pty):
            time.sleep(0.2)
        host = os.open(pty, os.O_RDWR | os.O_NOCTTY)
        tty.setraw(host)
        for _, data, _ in CASES:
            os.write(host, data)
            time.sleep(1)
        os.write(w, b'quit\n')
        renode.wait(timeout=60)
    counts = [int(n) for n in re.findall(r'IDLE after (\d+) bytes', Path(log).read_text())]
failed, position = 0, 0
for name, _, want in CASES:
    got = counts[position:position + len(want)]
    position += len(want)
    failed += got != want
    print(f'{"ok  " if got == want else "FAIL"} {name}: IDLE after {got} bytes (want {want})')
if position != len(counts):
    failed += 1
    print(f'FAIL {len(counts)} IDLEs for the {position} the cases expect: {counts}')
sys.exit(failed > 0)
