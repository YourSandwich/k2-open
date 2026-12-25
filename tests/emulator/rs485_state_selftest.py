"""Self-test for rs485_state.py on planted rs485.log texts: each case states both rows' verdicts, the summary line and
the exit; each mutant, one clause of rs485_state.py changed, must fail its named case.
usage: python3 tests/emulator/rs485_state_selftest.py
"""
import os, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = HERE / 'rs485_state.py'


def board(source, *chunks):
    """A board's run as stock's arms log it: 0e 02, 11 02 and a 0c 0b read answered, then the chunks given."""
    a = source[-2:]
    return [f'68.17 klippy f7{a}04000e0280', f'68.18 {source} f7{a}04000e{a}0e', f'69.08 klippy f7{a}0400110214',
            f'69.09 {source} f7{a}0400110214', f'69.65 klippy f7{a}04000c0b95',
            f'69.66 {source} f7{a}0b000c0000000000000000fb',
            *(f'70.{i:02d} {source} {c}' for i, c in enumerate(chunks))]


def log(*boards):
    return '\n'.join(line for b in boards for line in b) + '\n'


# stock's two splits of one reply (g19_stock_moves, 103.149 and 103.581): 1 + 9 and 7 + 3 bytes of LEN 07's 10
SPLITS = ('f7', '8407000639e339e3c7', 'f7840700060000', '964309')
GOOD = log(board('mot83'), board('mot84', *SPLITS))


def verdicts(z='PASS', z1='PASS'):
    count = [[z, z1].count(v) for v in ('PASS', 'FAIL', 'UNREAD')]
    return [f'Z6b z {z}', f'Z6b z1 {z1}', f'rs485_state: rows 2, PASS {count[0]}, FAIL {count[1]}, UNREAD {count[2]}']


def fifo(root):
    os.mkfifo(root / 'rs485.log')


def oversize(root):
    with open(root / 'rs485.log', 'wb') as f:
        f.truncate((64 << 20) + 1)


EARLY = [*board('mot83')[:2], '68.50 mot83 f78304010c0b95', *board('mot83')[2:]]  # STATE 1 between 0e and 11 02
CASES = [  # (name, the log's text or a maker, the lines wanted, the exit)
    ("both boards' replies STATE 0, stock's two splits joined whole", GOOD, verdicts(), 0),
    ('a reply after 11 02 with STATE 1: FAIL', log(board('mot83', 'f78304010c0b95'), board('mot84')),
     verdicts(z='FAIL'), 1),
    ('a STATE 1 before 11 02 only: not judged, PASS', log(EARLY, board('mot84')), verdicts(), 0),
    ('no 11 02 reply: UNREAD', log(board('mot83')[:2], board('mot84')), verdicts(z='UNREAD'), 1),
    ('a chunk starting f7 inside an open frame fills it',
     log(board('mot83', 'f783070006', 'f739e3c7e3'), board('mot84')), verdicts(), 0),
    ('a chunk with no frame open, not starting f7: UNREAD', log(board('mot83', '964309'), board('mot84')),
     verdicts(z='UNREAD'), 1),
    ("bytes past a frame's end: UNREAD", log(board('mot83', 'f78304000c0b95f7'), board('mot84')),
     verdicts(z='UNREAD'), 1),
    ('a frame open at the log end: UNREAD', log(board('mot84'), board('mot83', 'f7830700')), verdicts(z='UNREAD'), 1),
    ('a frame of LEN 0, no STATE byte: UNREAD', log(board('mot83', 'f78300'), board('mot84')), verdicts(z='UNREAD'), 1),
    ('a board line without hex: UNREAD', log(board('mot83', 'f7 83'), board('mot84')), verdicts(z='UNREAD'), 1),
    ("other sources' lines not read", log(board('mot83'), board('mot84'), ['71.00 klippy zz', '71.01 mot81 01']),
     verdicts(), 0),
    ('a FIFO for the log: refused without blocking', fifo, ['rs485_state: LOG: not a regular file'], 2),
    ('a log over 64 MiB: refused', oversize, [f'rs485_state: LOG: over {64 << 20} bytes'], 2),
]
MUTANTS = [
    ('an open frame takes the next chunk first', '        if not frame:\n',
     "        if data[:1] == b'\\xf7' or not frame:\n            frame = bytearray()\n",
     'a chunk starting f7 inside an open frame fills it'),
    ('a chunk with no frame open is stray', "strays.append((number, f'{data.hex()} with no frame open'))", 'pass',
     'a chunk with no frame open, not starting f7: UNREAD'),
    ("bytes past a frame's end are stray", "strays.append((number, f'{bytes(frame[size:]).hex()} past a frame'))",
     'pass', "bytes past a frame's end: UNREAD"),
    ('a frame open at the end is stray', '    if frame:\n        strays', '    if False:\n        strays',
     'a frame open at the log end: UNREAD'),
    ('a frame needs its STATE byte', 'if size < 4:', 'if False:', 'a frame of LEN 0, no STATE byte: UNREAD'),
    ('a line without hex is stray', "strays.append((number, 'no hex chunk'))", 'pass',
     'a board line without hex: UNREAD'),
    ('a frame is LEN + 3 bytes', 'size = frame[2] + 3', 'size = frame[2] + 2',
     "both boards' replies STATE 0, stock's two splits joined whole"),
    ('the anchor is the 11 02 reply', 'f[4] == 0x11 and f[5] == 0x02', 'True',
     'a STATE 1 before 11 02 only: not judged, PASS'),
    ('only replies after the anchor', 'frames[anchor + 1:]', 'frames', 'a STATE 1 before 11 02 only: not judged, PASS'),
    ('the STATE byte judged', 'f[3] != 0', 'False', 'a reply after 11 02 with STATE 1: FAIL'),
    ('a stray makes the row UNREAD', 'if strays or anchor is None:', 'if anchor is None:',
     'a chunk with no frame open, not starting f7: UNREAD'),
    ('no anchor makes the row UNREAD', 'if strays or anchor is None:', 'if strays:', 'no 11 02 reply: UNREAD'),
    ("only the Z boards' lines", 'parts[1] not in BOARDS', 'False', "other sources' lines not read"),
    ('every row counted in the exit', 'passed == len(rows) == 2', 'True', 'a reply after 11 02 with STATE 1: FAIL'),
    ('a regular file only', 'if not stat.S_ISREG(os.fstat(fd).st_mode):', 'if False:',
     'a FIFO for the log: refused without blocking'),
    ('the size cap', 'if len(data) > CAP:', 'if False:', 'a log over 64 MiB: refused'),
]


def judge(case, tool):
    """The case on tool in a scratch dir of its own: (passed, what it saw)."""
    _, text, want, status = case
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp).resolve()
        if callable(text):
            text(root)
        else:
            (root / 'rs485.log').write_text(text)
        try:
            proc = subprocess.run([sys.executable, '-I', str(tool), str(root / 'rs485.log')], capture_output=True,
                                  text=True, timeout=60, cwd=root)
        except subprocess.TimeoutExpired:
            return False, 'failed by its bound: no end within 60 s'
        lines = [g.replace(str(root / 'rs485.log'), 'LOG') for g in proc.stdout.splitlines()]
        got = [g.split(':')[0] if g.startswith('Z6b ') else g for g in lines]
        ok = proc.returncode == status and got == want
        return ok, f'exit {proc.returncode} (want {status}); {got if not ok else "lines as stated"}'


def main():
    failed = 0
    for case in CASES:
        ok, seen = judge(case, TOOL)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {case[0]}: {seen}')
    text = TOOL.read_text()
    for rule, old, new, name in MUTANTS:
        with tempfile.TemporaryDirectory() as tmp:
            mutant = Path(tmp) / 'rs485_state.py'
            mutant.write_text(text.replace(old, new))
            passed, seen = judge(next(c for c in CASES if c[0] == name), mutant)
        ok = text.count(old) == 1 and not passed
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} fails under it ({seen})')
    print(f'rs485_state_selftest: {len(CASES)} cases, {len(MUTANTS)} mutants, {failed} failed')
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
