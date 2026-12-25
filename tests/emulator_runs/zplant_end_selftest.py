"""Self-test for zplant_end.py on planted mcu.renode.log texts: each case states every row's verdict, the summary line
and the exit; each mutant, one clause of zplant_end.py changed, must fail its named case.
usage: python3 tests/emulator_runs/zplant_end_selftest.py
"""
import os, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = HERE / 'zplant_end.py'
REFS = ['--bound', '0.007', '--z4', '2']


def line(board='z', edges=120, count=120, skipped=0, held=0, rotor=None, since='1.500000', enable='68.900000',
         after='0.000456', syncs=5000, mode=2):
    """One ZPlant.cs exit line as Renode logs it."""
    rotor = f'{count - held:.4f}' if rotor is None else rotor
    return (f'[19:16:51.5538]  [INFO] mcu/gpioPortB.zplant: {board}: edges {edges}, TIM3 count {count}, '
            f'skipped {skipped}, held {held}, rotor {rotor}, target {count - held}, {since} s since its last edge, '
            f'first enable at {enable} s, |ctrl+0x124| before it 0.000123 rad at 1.000000 s over 6890 syncs, '
            f'after it {after} rad at 70.000000 s over {syncs} syncs, mode {mode}\n')


Z1 = line('z1', edges=118, count=118)
GOOD = line() + Z1


def verdicts(**changed):
    """Every row's 'ROW board VERDICT', all PASS but the changed ones (Z3_z='FAIL', ...), then the summary."""
    rows = [f'{row} {board}' for board in ('z', 'z1') for row in ('Z3', 'Z3b', 'Z3c', 'Z6mode')] + ['Z4 pair']
    got = [f'{row} {changed.get(row.replace(" ", "_"), "PASS")}' for row in rows]
    count = [sum(g.endswith(v) for g in got) for v in ('PASS', 'FAIL', 'UNREAD')]
    return got + [f'zplant_end: rows 9, PASS {count[0]}, FAIL {count[1]}, UNREAD {count[2]}']


def fifo(root):
    os.mkfifo(root / 'mcu.renode.log')


def oversize(root):
    with open(root / 'mcu.renode.log', 'wb') as f:
        f.truncate((256 << 20) + 1)


UNREAD_ALL = {f'{r}_{b}': 'UNREAD' for b in ('z', 'z1') for r in ('Z3', 'Z3b', 'Z3c', 'Z6mode')} | {'Z4_pair': 'UNREAD'}
CASES = [  # (name, the log's text or a maker, the arguments after it, the lines wanted, the exit)
    ('all good, bound 0.007 rad, z4 2: every row PASS', GOOD, REFS, verdicts(), 0),
    ('no references: Z3c and Z4 UNREAD', GOOD, [], verdicts(Z3c_z='UNREAD', Z3c_z1='UNREAD', Z4_pair='UNREAD'), 1),
    ('z lost a step its TIM3 never counted: Z3 FAIL', line(edges=121) + Z1, ['--bound', '0.007', '--z4', '3'],
     verdicts(Z3_z='FAIL'), 1),
    ('z skipped the edge its TIM3 refused: Z3 PASS', line(edges=121, skipped=1) + Z1, ['--bound', '0.007', '--z4', '3'],
     verdicts(), 0),
    ('z still only 0.05 s: Z3b UNREAD', line(since='0.050000') + Z1, REFS, verdicts(Z3b_z='UNREAD'), 1),
    ('z rotor 0.02 step off: Z3b FAIL', line(rotor='120.0200') + Z1, REFS, verdicts(Z3b_z='FAIL'), 1),
    ('z held 5 steps, rotor at count - held: Z3b PASS', line(held=5) + Z1, REFS, verdicts(), 0),
    ('z never enabled: Z3c UNREAD', line(enable='NaN', syncs=0) + Z1, REFS, verdicts(Z3c_z='UNREAD'), 1),
    ('z error 0.0071 rad over the bound 0.007: Z3c FAIL', line(after='0.0071') + Z1, REFS, verdicts(Z3c_z='FAIL'), 1),
    ('z a NaN error read: Z3c FAIL', line(after='NaN') + Z1, REFS, verdicts(Z3c_z='FAIL'), 1),
    ('z rotor printed as no number: Z3b UNREAD', line(rotor='∞') + Z1, REFS, verdicts(Z3b_z='UNREAD'), 1),
    ('z mode 1: Z6mode FAIL', line(mode=1) + Z1, REFS, verdicts(Z6mode_z='FAIL'), 1),
    ('z4 off by one: Z4 FAIL', GOOD, ['--bound', '0.007', '--z4', '3'], verdicts(Z4_pair='FAIL'), 1),
    ('two exit lines for z: its rows and Z4 UNREAD', line() + GOOD, REFS,
     verdicts(Z3_z='UNREAD', Z3b_z='UNREAD', Z3c_z='UNREAD', Z6mode_z='UNREAD', Z4_pair='UNREAD'), 1),
    ('no exit line: every row UNREAD', '', REFS, verdicts(**UNREAD_ALL), 1),
    ('--bound 0.008 rad: refused', GOOD, ['--bound', '0.008'], [], 2),
    ('a FIFO for the log: refused without blocking', fifo, REFS, ['zplant_end: LOG: not a regular file'], 2),
    ('a log over 256 MiB: refused', oversize, REFS, [f'zplant_end: LOG: over {256 << 20} bytes'], 2),
]
MUTANTS = [
    ('edges conserved', 'edges == count + skipped', 'True', 'z lost a step its TIM3 never counted: Z3 FAIL'),
    ('the skipped edges counted', 'edges == count + skipped', 'edges == count',
     'z skipped the edge its TIM3 refused: Z3 PASS'),
    ('judged only once still', 'not since >= STILL', 'False', 'z still only 0.05 s: Z3b UNREAD'),
    ('the rotor near its target', 'err <= NEAR', 'True', 'z rotor 0.02 step off: Z3b FAIL'),
    ('the target less the held steps', 'abs(rotor - (count - held))', 'abs(rotor - count)',
     'z held 5 steps, rotor at count - held: Z3b PASS'),
    ('no first enable, no Z3c', "int(m['syncs']) == 0 or enable is None or math.isnan(enable)", 'False',
     'z never enabled: Z3c UNREAD'),
    ('the error under the bound', 'after <= bound', 'True', 'z error 0.0071 rad over the bound 0.007: Z3c FAIL'),
    ('a NaN read fails', 'after <= bound', 'not after > bound', 'z a NaN error read: Z3c FAIL'),
    ('no number, no Z3b', ' or rotor is None', '', 'z rotor printed as no number: Z3b UNREAD'),
    ('no bound, no Z3c', ' or bound is None', '', 'no references: Z3c and Z4 UNREAD'),
    ('the mode word 2', "int(m['mode']) == 2", 'True', 'z mode 1: Z6mode FAIL'),
    ("z4 the stock arm's figure", 'figure == args.z4', 'True', 'z4 off by one: Z4 FAIL'),
    ('no z4, no Z4', ' or args.z4 is None', '', 'no references: Z3c and Z4 UNREAD'),
    ('one exit line per board', 'len(found) != 1', 'not found', 'two exit lines for z: its rows and Z4 UNREAD'),
    ('every row counted in the exit', 'passed == len(rows) == 9', 'True', 'no references: Z3c and Z4 UNREAD'),
    ('the bound at most 0.007 rad', 'not 0 < value <= MOST', 'False', '--bound 0.008 rad: refused'),
    ('a regular file only', 'if not stat.S_ISREG(os.fstat(fd).st_mode):', 'if False:',
     'a FIFO for the log: refused without blocking'),
    ('the size cap', 'if len(data) > CAP:', 'if False:', 'a log over 256 MiB: refused'),
]


def judge(case, tool):
    """The case on tool in a scratch dir of its own: (passed, what it saw)."""
    _, log, args, want, status = case
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp).resolve()
        if callable(log):
            log(root)
        else:
            (root / 'mcu.renode.log').write_text(log)
        try:
            proc = subprocess.run([sys.executable, '-I', str(tool), str(root / 'mcu.renode.log'), *args],
                                  capture_output=True, text=True, timeout=60, cwd=root)
        except subprocess.TimeoutExpired:
            return False, 'failed by its bound: no end within 60 s'
        lines = [g.replace(str(root / 'mcu.renode.log'), 'LOG') for g in proc.stdout.splitlines()]
        got = [g.split(':')[0] if g.split(' ')[0] in ('Z3', 'Z3b', 'Z3c', 'Z6mode', 'Z4') else g for g in lines]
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
            mutant = Path(tmp) / 'zplant_end.py'
            mutant.write_text(text.replace(old, new))
            passed, seen = judge(next(c for c in CASES if c[0] == name), mutant)
        ok = text.count(old) == 1 and not passed
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} fails under it ({seen})')
    print(f'zplant_end_selftest: {len(CASES)} cases, {len(MUTANTS)} mutants, {failed} failed')
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
