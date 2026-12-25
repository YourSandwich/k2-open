"""Self-test for sram_fill.py on planted runs and fills: each case states every line the tool must print and its exit;
each mutant, one clause of sram_fill.py dropped, must fail its named case.
usage: python3 tests/emulator/sram_fill_selftest.py
"""
import hashlib, os, random, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = HERE / 'sram_fill.py'
SIZE, RAM_END = 0x20000, 0x5000
BOARDS = ('mot81', 'mot82', 'mot83', 'mot84', 'mote')
FILL = random.Random(7).randbytes(SIZE)  # the fill the planted arms ran on
OTHER = random.Random(8).randbytes(SIZE)


def sha(data):
    return hashlib.sha256(data).hexdigest()


PIN = sha(FILL)
RAN = bytes(range(256)) * (RAM_END // 256) + FILL[RAM_END:]  # a board's dump: its image's RAM below 0x5000, then fill
FIRST_NONZERO = next(i for i, b in enumerate(FILL[RAM_END:]) if b)


def plant(root, dumps=None, copy=FILL, txt: 'str | None' = PIN):
    """Arm A's run dir: the copy, fill.txt naming txt, and each board's dump (RAN unless dumps names it: bytes, None
    for none, or a callable making it at its path)."""
    run = root / 'A'
    (run / 'images').mkdir(parents=True)
    (run / 'images/sram.bin').write_bytes(copy)
    if txt is not None:
        (run / 'fill.txt').write_text(f'sram /elsewhere/runs/A/images/sram.bin {txt}\n')
    for board in BOARDS:
        dump = (dumps or {}).get(board, RAN)
        if callable(dump):
            dump(run / f'sram_{board}.bin')
        elif dump is not None:
            (run / f'sram_{board}.bin').write_bytes(dump)
    return [f'A={run},{PIN}']


def lines(words, copy='PASS'):
    """The tool's whole print for arm A: the copy line, then a line per board from words (PASS, or a FAIL's reason)."""
    out = [f'FILL A copy {PIN} PASS' if copy == 'PASS' else f'FILL A copy FAIL  ({copy})']
    if copy == 'PASS':
        out += [f'FILL A {b} PASS' if words.get(b, 'PASS') == 'PASS' else f'FILL A {b} FAIL  ({words[b]})'
                for b in BOARDS]
    passed = sum(line.endswith(' PASS') for line in out)
    return out + [f'sram_fill: lines {len(out)}, PASS {passed}, FAIL {len(out) - passed}',
                  f'sram_fill exit {0 if passed == len(out) else 1}']


def onto_kept(root):
    (root / 'kept.bin').write_bytes(b'kept')
    return ['make', '--byte', '0x00', str(root / 'kept.bin')]


def kept_lines(root):
    """The refusal's line, while the file still holds what it held."""
    kept = root / 'kept.bin'
    return [f'sram_fill: {kept} not written: [Errno 17] File exists: {str(kept)!r}'] \
        if kept.read_bytes() == b'kept' else ['the file changed']


def absent(root):
    """A run without the knob: its dir holds no copy, no fill.txt and no dump."""
    (root / 'A').mkdir()
    return ['check', f'A={root / "A"},{PIN}']


ZERO = RAN[:RAM_END] + bytes(SIZE - RAM_END)  # a fill zero past 0x5000 alone
NOT_REGULAR = 'sram_mote.bin missing or not a regular file'
CASES = [
    ('applied: the copy at its pin and at fill.txt, every board equal past 0x5000',
     lambda r: ['check', *plant(r)], lines({}), 0),
    ("NOT APPLIED: every dump zero, as Renode's SRAM is assumed to start without the fill",
     lambda r: ['check', *plant(r, {b: bytes(SIZE) for b in BOARDS})],
     lines({b: f'131072 bytes, first difference at 0x{0x20005000 + FIRST_NONZERO:08x}' for b in BOARDS}), 1),
    ('one board written past 0x5000: that board fails at the address',
     lambda r: ['check', *plant(r, {'mot83': RAN[:0x12345] + bytes([RAN[0x12345] ^ 1]) + RAN[0x12346:]})],
     lines({'mot83': '131072 bytes, first difference at 0x20012345'}), 1),
    ('a dump missing', lambda r: ['check', *plant(r, {'mote': None})], lines({'mote': NOT_REGULAR}), 1),
    ('a dump one byte short', lambda r: ['check', *plant(r, {'mote': RAN[:-1]})],
     lines({'mote': '131071 bytes, first difference at 0x2001ffff'}), 1),
    ('a dump one byte long', lambda r: ['check', *plant(r, {'mote': RAN + b'\0'})],
     lines({'mote': 'over 131072 bytes, first difference at 0x20020000'}), 1),
    ('a dump far too long: its size not printed as one byte over', lambda r: ['check', *plant(r, {'mote': RAN * 2})],
     lines({'mote': 'over 131072 bytes, first difference at 0x20020000'}), 1),
    ('a dump a symlink to a good dump, refused',
     lambda r: ['check', *plant(r, {'mote': lambda p: (p.with_name('good.bin').write_bytes(RAN),
                                                        p.symlink_to('good.bin'))})],
     lines({'mote': NOT_REGULAR}), 1),
    ('a dump a FIFO, refused without blocking', lambda r: ['check', *plant(r, {'mote': os.mkfifo})],
     lines({'mote': NOT_REGULAR}), 1),
    ("the copy off fill.txt's sum", lambda r: ['check', plant(r, copy=OTHER)[0].replace(PIN, sha(OTHER))],
     [f'FILL A copy FAIL  (the copy at {sha(OTHER)}, fill.txt names {PIN})', 'sram_fill: lines 1, PASS 0, FAIL 1',
      'sram_fill exit 1'], 1),
    ('the copy and fill.txt agreeing off the pin', lambda r: ['check', *plant(r, copy=OTHER, txt=sha(OTHER))],
     lines({}, copy=f'the copy at {sha(OTHER)}, the pin {PIN}'), 1),
    ('fill.txt missing', lambda r: ['check', *plant(r, txt=None)],
     lines({}, copy="fill.txt missing or not one 'sram <copy> <sha256>' line"), 1),
    ('a fill zero past 0x5000, at its pin and fill.txt: refused, it would pass without its load',
     lambda r: ['check', plant(r, {b: bytes(SIZE) for b in BOARDS}, ZERO, sha(ZERO))[0].replace(PIN, sha(ZERO))],
     ["FILL A copy FAIL  (zero past 0x5000, as Renode's SRAM is assumed to start: no proof of the load)",
      'sram_fill: lines 1, PASS 0, FAIL 1', 'sram_fill exit 1'], 1),
    ('THE KNOB ABSENT: no copy, no fill.txt, no dump', absent,
     lines({}, copy='images/sram.bin missing or not a regular file'), 1),
    ('check without an arm: usage', lambda _: ['check'], None, 2),
    ('an arm without its pin: usage', lambda r: ['check', f'A={r}'], None, 2),
    ('make --byte 0xff: 131072 bytes of 0xff', lambda r: ['make', '--byte', '0xff', str(r / 'ff.bin')],
     lambda r: [f'sram_fill byte 0xff {sha(bytes([0xff]) * SIZE)} {r / "ff.bin"}'], 0),
    ('make --seed 1: random.Random(1) bytes', lambda r: ['make', '--seed', '1', str(r / 's1.bin')],
     lambda r: [f'sram_fill seed 1 {sha(random.Random(1).randbytes(SIZE))} {r / "s1.bin"}'], 0),
    ('make --seed 2: other bytes than seed 1', lambda r: ['make', '--seed', '2', str(r / 's2.bin')],
     lambda r: [f'sram_fill seed 2 {sha(random.Random(2).randbytes(SIZE))} {r / "s2.bin"}'], 0),
    ('make onto an existing file: refused, the file kept', onto_kept, kept_lines, 1),
    ('make --byte 0x100: usage', lambda r: ['make', '--byte', '0x100', str(r / 'x.bin')], None, 2),
]
MUTANTS = [
    ('the dump compared to the fill', 'if past == want:', 'if True:',
     "NOT APPLIED: every dump zero, as Renode's SRAM is assumed to start without the fill"),
    ('only past the images RAM', 'past, want = dump[RAM_END:], copy[RAM_END:]', 'past, want = dump, copy',
     'applied: the copy at its pin and at fill.txt, every board equal past 0x5000'),
    ('the copy held to fill.txt', 'if got != recorded.group(1):', 'if False:', "the copy off fill.txt's sum"),
    ('the copy held to its pin', 'if got != pin:', 'if False:', 'the copy and fill.txt agreeing off the pin'),
    ('no symlink followed', ' | os.O_NOFOLLOW', '', 'a dump a symlink to a good dump, refused'),
    ('a regular file only', 'if stat.S_ISREG(os.fstat(fd).st_mode) else None', 'if True else None',
     'a dump a FIFO, refused without blocking'),
    ('the byte fill', 'bytes([value]) * SIZE', 'bytes(SIZE)', 'make --byte 0xff: 131072 bytes of 0xff'),
    ('the seed', 'random.Random(value)', 'random.Random(1)', 'make --seed 2: other bytes than seed 1'),
    ('never overwritten', "open(args[2], 'xb')", "open(args[2], 'wb')",
     'make onto an existing file: refused, the file kept'),
    ('a zero fill refused', 'if not any(copy[RAM_END:]):', 'if False:',
     'a fill zero past 0x5000, at its pin and fill.txt: refused, it would pass without its load'),
    ('the exit counts every line', "status = 0 if words.count('PASS') == len(words) else 1", 'status = 0',
     'THE KNOB ABSENT: no copy, no fill.txt, no dump'),
    ('an oversize dump not printed by its read', "size = f'{len(dump)}' if len(dump) <= SIZE else f'over {SIZE}'",
     "size = f'{len(dump)}'", 'a dump far too long: its size not printed as one byte over'),
]


def judge(case, tool):
    """The case on tool, in a scratch dir of its own: (passed, what it saw)."""
    _, args, want, status = case
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp).resolve()
        argv = args(root)
        try:
            proc = subprocess.run([sys.executable, '-I', str(tool), *argv], capture_output=True, text=True, timeout=60,
                                  cwd=root)
        except subprocess.TimeoutExpired:
            return False, 'no end within 60 s'
        got = proc.stdout.splitlines()
        want = want(root) if callable(want) else want
        ok = proc.returncode == status and (want is None or got == want) and (want is not None or 'usage:' in got[0])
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
            mutant = Path(tmp) / 'sram_fill.py'
            mutant.write_text(text.replace(old, new))
            passed, seen = judge(next(c for c in CASES if c[0] == name), mutant)
        ok = text.count(old) == 1 and not passed
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} fails under it ({seen})')
    print(f'sram_fill_selftest: {len(CASES)} cases, {len(MUTANTS)} mutants, {failed} failed')
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
