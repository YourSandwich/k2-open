"""Self-test for g5_diff.py's motion rules (axis_checks: D2, N4, N5 and the fitted reversal) on synthetic stepper_x
runs shaped like two stock runs, each case judged in both orientations: the checks that must fail, none for a pass,
and the note the verdict line must carry.

usage: python3 tests/emulator/g5_diff_selftest.py
"""
import ast, json, shutil, subprocess, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import g5_diff as g

PER_MM = 80
BASE, SLOPE = g.WIPE_FITS['stepper_x'][11]
# reversals the wipe leaves, then the wipe's, moved by the offset each its way (as stepper_x's 7-10 in the stocks);
# 11 is the fitted one, set from 12
UNMOVED = {0: 1000, 1: 9000, 2: 2000, 3: 8000, 4: 3000, 5: 7000, 6: 4000, 12: 7500, 13: 2000, 14: 8000}
MOVED = {7: (6000, -1), 8: (5000, -1), 9: (6100, 1), 10: (5100, 1)}
N4, N5, D2, FIT = 'N4 stepper_x', 'N5 D2 stepper_x', 'D2 stepper_x', 'N5 D2 stepper_x reversal 11 less 12'


def run(offset, k=0, edits=(), slower=()):
    """One run's direction runs and reversals at a wiping offset, its frame k steps along: edits are (reversal, steps)
    pairs moving a reversal, slower (run, ticks) pairs lengthening a run's moving time."""
    rev = [UNMOVED.get(i, 0) + k for i in range(15)]
    for i, (p, sign) in MOVED.items():
        rev[i] = p + k + sign * round(offset * PER_MM)
    rev[11] = rev[12] + round(BASE + SLOPE * offset)
    for i, steps in edits:
        rev[i] += steps
    runs, last, ticks = [], k, dict(slower)
    for i, p in enumerate(rev):
        runs.append([int(p > last), abs(p - last), 10 * abs(p - last) + ticks.get(i, 0)])
        last = p
    return runs, rev


def fewer(runs_rev):
    return runs_rev[0][:-1], runs_rev[1][:-1]


A = (run(0.26), [0.26])
CASES = [
    # (name, run a, run b, the checks that must fail, the note: None, 'noted' or 'held')
    ('identical', A, A, set(), None),
    ('moved by the offset, frame k +1', A, (run(1.77, 1), [1.77]), set(), None),
    ('reversal 11 off by 2 steps', A, (run(1.77, 1, [(11, 2)]), [1.77]), set(), None),
    ('reversal 11 off by 3 steps', A, (run(1.77, 1, [(11, 3)]), [1.77]), {FIT}, None),
    ('reversal 11 off by -3 steps', A, (run(1.77, 1, [(11, -3)]), [1.77]), {FIT}, None),
    ('run 3, before the wipe, 2 ticks slower', A, (run(1.77, 1, slower=[(3, 2)]), [1.77]), set(), None),
    ('run 3, before the wipe, 3 ticks slower', A, (run(1.77, 1, slower=[(3, 3)]), [1.77]), {N4}, None),
    ('run 14, after the wipe, 2 ticks slower', A, (run(1.77, 1, slower=[(14, 2)]), [1.77]), set(), None),
    ('run 14, after the wipe, 3 ticks slower', A, (run(1.77, 1, slower=[(14, 3)]), [1.77]), {N4}, None),
    ('wiped reversal 9 not translating, 2 steps off', A, (run(1.77, 1, [(9, 2)]), [1.77]), {N5}, None),
    ('unmoved reversal 3 two steps off', A, (run(1.77, 1, [(3, 2)]), [1.77]), {N5}, None),
    ('frame k +3', A, (run(1.77, 3), [1.77]), {D2, N5}, None),
    ('a reversal fewer', A, (fewer(run(1.77, 1)), [1.77]), {D2, N5}, None),
    ('no nozzle_clean offset', A, (run(1.77, 1), []), {N5, FIT}, None),
    ('offset 2.90, past the stocks', A, (run(2.90, 1), [2.90]), set(), 'noted'),
    ('offset 2.90, reversal 11 off by 2 steps, over half the tolerance', A, (run(2.90, 1, [(11, 2)]), [2.90]), set(),
     'held'),
]


def judge(a, b):
    """The checks axis_checks fails, by the name before their colon, and the kind of note it makes."""
    checks, notes = g.axis_checks('stepper_x', PER_MM, a[0], b[0], a[1], b[1])
    kind = None if not notes else 'held' if all('report it before' in n for n in notes) else 'noted'
    return {name.split(':')[0] for name, ok in checks if not ok}, kind


# the tail after M114: BOX_GET_FLUSH_LEN's lines and MOTOR_SYS_PARAM's to the extruder board, as the record holds them
FLUSH = ['// scv: [255, 0, 0]', '// tcv: [0, 255, 0]', '// flush_volume: 160, nozzle_volume: 107',
         '// flush_len: 111.250000']
FRAME = r"b'\xf7\x81\x0b\x00\x06\x01\xb3\x00\xc0yD\x12'"
REPLY = r"b'\xf7\x81\x07\x00\x06\x00\x00\xc0yD\x55'"
SEND = r"// send float_bytes:b'\x00\xc0yD'"
RESULT = "// data_send:{} result:{{'oid': 1, 'read': {}, '#name': 'transparent_response', '#sent_time': {}, " \
         "'#receive_time': {}}}"
ANSWERED = [SEND, RESULT.format(FRAME, REPLY, 41.5, 41.6),
            r"// result:b'\xf7\x81\x07\x00\x06\x00\x00\xc0yD'", '// set:179 recv:999.0 success']
TIMED_OUT = [SEND, RESULT.format(FRAME, "b''", 41.5, 49.6)]
TAIL_CASES = [  # (name, the rule, outputs a, outputs b, whether it passes)
    ('flush: alike', g.flush_checks, FLUSH, FLUSH, True),
    ('flush: flush_len changed', g.flush_checks, FLUSH, FLUSH[:3] + ['// flush_len: 111.500000'], False),
    ('flush: nozzle_volume changed', g.flush_checks, FLUSH, FLUSH[:2] + [FLUSH[2].replace('107', '108'), FLUSH[3]],
     False),
    ('flush: tcv missing', g.flush_checks, FLUSH, [FLUSH[0]] + FLUSH[2:], False),
    ('extruder: answered alike, other reply times', g.extruder_checks, ANSWERED,
     [*ANSWERED[:1], ANSWERED[1].replace('41.6', '42.9'), *ANSWERED[2:]], True),
    ('extruder: recv changed', g.extruder_checks, ANSWERED, ANSWERED[:3] + ['// set:179 recv:998.0 success'], False),
    ('extruder: set line missing', g.extruder_checks, ANSWERED, ANSWERED[:3], False),
    ('extruder: both timed out after 8000 ms', g.extruder_checks, TIMED_OUT, TIMED_OUT, True),
    ('extruder: timed out against answered', g.extruder_checks, TIMED_OUT, ANSWERED, False),
]

LOG = '[INFO] 2026-10-12 07:{:02d}:00,000 [root] [{}] {}'
EXITING = LOG.format(59, 'gcode:request_restart:572', 'Exiting (print time 330.0s)')


def tail_run(path, outputs, polls=0, scv=True):
    """A minimal live run up to M114, then the tail with `outputs` from the extruder board (none: no tail) and `polls`
    more get_clock lines on mcu, a stream the tail leaves alone. scv False: BOX_GET_FLUSH_LEN printed its warning."""
    path.mkdir(parents=True)
    tail = outputs is not None
    read = "b''" if outputs is TIMED_OUT else REPLY
    flush = FLUSH if scv else ['// warning, the length of "SCV" is not 6']
    log = [LOG.format(1, 'klippy:_connect:199', 'Serial_485:  Starting serial connect'),
           LOG.format(2, 'gcode:respond_info:453', 'za1:306.0 za2:24.07 z_max:330.07')]
    if tail:
        log += [LOG.format(3, 'gcode:respond_info:453', o[3:]) for o in flush + outputs]
    files = {
        'mcu.tx': b'', 'rs485.bin': b'', 'rs485.rx': b'',
        'mcu.txt': ['config_buttons oid=13 button_count=7', 'get_clock', 'get_clock'] + ['get_clock'] * polls,
        'mcu.rx.txt': ['clock clock=5', 'clock clock=5'] + ['clock clock=5'] * polls,
        'nozzle_mcu.txt': [r"transparent_send oid=1 write=b'\xf7\x81\x04\x00\x11\x02\x14' timeout_ms=50"]
                          + ([f'transparent_send oid=1 write={FRAME} timeout_ms=8000', 'get_clock'] if tail else []),
        'nozzle_mcu.rx.txt': [r"transparent_response oid=1 read=b'\xf7\x81\x04\x00\x11\x02\x14'"]
                             + ([f"transparent_response oid=1 read={read}"] if tail else []),
        'extruder.rx': bytes.fromhex('f78104001102140f') + (ast.literal_eval(FRAME) + ast.literal_eval(read)
                                                            if tail else b''),
        'klippy.log': log + [EXITING],
    }
    for name, content in files.items():
        (path / name).write_bytes(content if isinstance(content, bytes) else ('\n'.join(content) + '\n').encode())
    record = [{'line': 1, 'method': 'gcode/script', 'params': {'script': 'G28'}}, {'result': {}},
              {'line': 2, 'method': 'gcode/script', 'params': {'script': 'M114'}},
              {'output': 'X:175.000 Y:175.000 Z:5.000 E:0.000'}, {'result': {}}]
    if tail:
        record += [{'line': 3, 'method': 'gcode/script',
                    'params': {'script': 'BOX_GET_FLUSH_LEN SCV=FF0000 TCV=00FF00'}},
                   *({'output': o} for o in flush), {'result': {}},
                   {'line': 4, 'method': 'gcode/script', 'params': {
                       'script': 'MOTOR_SYS_PARAM EXTRUDER=1 NUM=1 DATA=1 ID=179 PARAMS=999 PARAMS_TYPE=float'}},
                   *({'output': o} for o in outputs), {'result': {}}]
    (path / 'userland').mkdir()
    (path / 'userland/gcode.jsonl').write_text(''.join(json.dumps(r) + '\n' for r in record))
    return path


def unchanged(run, dst):
    """Whether cut_tail leaves a copy of the run as it was."""
    shutil.copytree(run, dst)
    g.cut_tail(run, dst)
    return all((run / f).read_bytes() == (dst / f).read_bytes() for f in ('klippy.log', 'nozzle_mcu.txt',
                                                                         'nozzle_mcu.rx.txt', 'extruder.rx'))


def copies_compared(tmp, a, b, cut=True):
    """diff.py's exit on copies of two runs, the tail cut out of them (g5_diff.cut_tail) unless cut is False."""
    for run, name in ((a, 'ca'), (b, 'cb')):
        shutil.copytree(run, tmp / name)
        if cut:
            g.cut_tail(run, tmp / name)
    status = subprocess.run([sys.executable, Path(g.__file__).with_name('diff.py'), tmp / 'ca', tmp / 'cb'],
                            capture_output=True).returncode
    shutil.rmtree(tmp / 'ca')
    shutil.rmtree(tmp / 'cb')
    return status


failed = 0
for name, a, b, fails, note in CASES:
    for orientation, pair in (('a, b', (a, b)), ('b, a', (b, a))):
        got = judge(*pair)
        good = got == (fails, note)
        failed += not good
        print(f'{"ok  " if good else "FAIL"} {name} ({orientation}): fails {sorted(got[0])}, note {got[1]} '
              f'(want {sorted(fails)}, {note})')
for name, rule, a, b, passes in TAIL_CASES:
    for orientation, pair in (('a, b', (a, b)), ('b, a', (b, a))):
        got = all(ok for _, ok in rule(pair))
        failed += got != passes
        print(f'{"ok  " if got == passes else "FAIL"} {name} ({orientation}): {"passes" if got else "fails"}')

with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    plain, answered = tail_run(tmp / 'plain', None), tail_run(tmp / 'answered', ANSWERED)
    timed_out = tail_run(tmp / 'timed_out', TIMED_OUT, polls=40)
    warned = tail_run(tmp / 'warned', ANSWERED, scv=False)
    CUT_CASES = [  # (name, whether it holds)
        ('no tail: the copy unchanged', unchanged(plain, tmp / 'same')),
        ("the tail answered against timed out, 40 more of mcu's polls in the second: diff.py passes on the copies",
         copies_compared(tmp, answered, timed_out) == 0),
        ('the same pair without the cut: diff.py fails', copies_compared(tmp, answered, timed_out, cut=False) == 1),
        ('the tail cut against a run without one: diff.py passes', copies_compared(tmp, plain, answered) == 0),
        ("BOX_GET_FLUSH_LEN's warning as the tail's first line: cut there",
         copies_compared(tmp, plain, warned) == 0),
    ]
    for name, holds in CUT_CASES:
        failed += not holds
        print(f'{"ok  " if holds else "FAIL"} {name}')
sys.exit(failed > 0)
