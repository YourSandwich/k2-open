"""Self-test for cut_pos_diff.py's oid 13 rule on synthetic buttons states shaped like two stock runs, STOCK_1 and
STOCK_2 (the x stall line falling second at X fast and X slow, 'b' then 'b`'; none at all): per homing approach, an
intermediate that is its plant log's stall bit is left out of the copy and the later messages renumbered as a run
without it numbers them, one absent where allowed passes, and either otherwise fails and stays raw. Then --record on
synthetic records shaped like a cold calibration's: the record cut at the cold G28's za line, and exit 2, the record
untouched, where no single za line precedes MOTOR_CHECK_CUT_POS's stall mode read (a re-probe, a skipped probe, no
calibration). The same with record_cut anchored at a cold input shaper run's "Testing axis x", on records shaped like a
cold INPUTSHAPER's, its refusal naming that anchor; y's line and a longer one are not it. Last, pair_link on two runs
recorded on one link: at one r it gives the link and r, at different r it exits 2; and interval_checks on the old link
at r 0.08, which INTERVAL_TOL holds, and on the fixed link at 0.08, which has no entry, refused.

usage: python3 tests/emulator_runs/cut_pos_diff_selftest.py
"""
import contextlib, io, json, subprocess, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from cut_pos_diff import SWEEP_X, interval_checks, oid13_between_lows, pair_link, record_cut

TOOL = Path(__file__).with_name('cut_pos_diff.py')

MASK = 0x06  # buttons_add oid=13: PB11 (x) at pos 1, PB12 (y) at pos 2
CLOCK = 'clock clock=1'


def buttons(*states, ack=5):
    return f'buttons_state oid=13 ack_count={ack} state={bytes(states)!r}'


# one stock run's oid 13 from X fast's trigger on, and another's, which reports no intermediate
STOCK_1 = [buttons(0x66, ack=5), buttons(0x62, ack=6), buttons(0x62, 0x60, ack=6), buttons(0x66, ack=8),
           buttons(0x62, ack=9), buttons(0x62, 0x60, ack=9)]
STOCK_2 = [buttons(0x66, ack=5), buttons(0x60, ack=6), buttons(0x66, ack=7), buttons(0x60, ack=8)]
X_SECOND = [CLOCK, buttons(0x62), buttons(0x62, 0x60)]
Y_SECOND = [CLOCK, buttons(0x64), buttons(0x64, 0x60)]
CASES = [  # (name, rx, approaches, the rx it gives, per approach (seen, holds))
    ("x_fast's 0x02 as its plant log gives, y_fast absent as allowed (STOCK_1)", X_SECOND,
     {'x_fast': (0x02, True, (1, 2)), 'y_fast': (0x04, True, ())},
     [CLOCK, None, buttons(0x60)], {'x_fast': ([0x02], True), 'y_fast': ([], True)}),
    ('x_fast absent as allowed (STOCK_2)', [CLOCK, buttons(0x60)], {'x_fast': (0x02, True, ())},
     [CLOCK, buttons(0x60)], {'x_fast': ([], True)}),
    ("x_fast's 0x04 where its plant log gives 0x02: raw, fails", Y_SECOND, {'x_fast': (0x02, True, (1, 2))},
     Y_SECOND, {'x_fast': ([0x04], False)}),
    ('x_slow absent where its plant log requires 0x04: fails', [CLOCK, buttons(0x60)], {'x_slow': (0x04, False, ())},
     [CLOCK, buttons(0x60)], {'x_slow': ([], False)}),
    ("STOCK_1's two intermediates left out: its messages numbered as STOCK_2's", STOCK_1,
     {'x_fast': (0x02, True, (1, 2)), 'x_slow': (0x02, True, (4, 5))},
     [STOCK_2[0], None, STOCK_2[1], STOCK_2[2], None, STOCK_2[3]],
     {'x_fast': ([0x02], True), 'x_slow': ([0x02], True)}),
    ('a message after two left-out states: its ack_count less 2', STOCK_1 + [buttons(0x66, ack=11)],
     {'x_fast': (0x02, True, (1, 2)), 'x_slow': (0x02, True, (4, 5))},
     [STOCK_2[0], None, STOCK_2[1], STOCK_2[2], None, STOCK_2[3], buttons(0x66, ack=9)],
     {'x_fast': ([0x02], True), 'x_slow': ([0x02], True)}),
]

REQUEST = {'t': 62.5, 'line': 7, 'method': 'gcode/script', 'params': {'script': 'CALIBRATE_CUT_POS'}}
WIPE = {'t': 80.1, 'output': '// temp_pos:1.27'}
ZA = {'t': 95.2, 'output': '// za1:306.0 za2:24.0225 z_max:330.0225'}
TAIL = {'t': 95.3, 'output': "// data_send:b'\\x81\\x04\\x00\\x11\\x02' "
                             "recv_result:b'\\xf7\\x81\\x04\\x00\\x11\\x02\\x14'"}
READ = {'t': 96.0, 'output': "// data_send:b'\\x81\\x04\\x00\\x11\\x04' "
                             "recv_result:b'\\xf7\\x81\\x05\\x00\\x11\\x02\\x00\\x18'"}
RESULT = {'t': 140.0, 'result': {}}
SHAPER = {'t': 63.2, 'line': 9, 'method': 'gcode/script', 'params': {'script': 'INPUTSHAPER'}}
TESTING_X = {'t': 123.3, 'output': '// Testing axis x'}
TESTING_Y = {'t': 225.1, 'output': '// Testing axis y'}
RECORDS = [  # (name, the record, exit status, the record after it or the refusal)
    ('one za line: cut at it', [REQUEST, WIPE, ZA, TAIL, READ, RESULT], 0, [REQUEST, TAIL, READ, RESULT]),
    ('a za line after the read does not count', [REQUEST, WIPE, ZA, READ, ZA, RESULT], 0, [REQUEST, READ, ZA, RESULT]),
    ('a re-probe: two za lines before the read', [REQUEST, ZA, WIPE, ZA, READ, RESULT], 2,
     "2 za lines before MOTOR_CHECK_CUT_POS's stall mode read"),
    ('a skipped probe: no za line', [REQUEST, WIPE, TAIL, READ, RESULT], 2,
     "0 za lines before MOTOR_CHECK_CUT_POS's stall mode read"),
    ('no calibration: no stall mode read', [REQUEST, WIPE, ZA, TAIL, RESULT], 2,
     "1 za lines before MOTOR_CHECK_CUT_POS's stall mode read, which the record lacks"),
]
SWEEP_RECORDS = [  # (name, the record, exit status, the record after it or the refusal), cut at SWEEP_X
    ('one za line: cut at it', [SHAPER, WIPE, ZA, TAIL, TESTING_X, TESTING_Y, RESULT], 0,
     [SHAPER, TAIL, TESTING_X, TESTING_Y, RESULT]),
    ('a re-probe: two za lines before the sweep', [SHAPER, ZA, WIPE, ZA, TESTING_X, RESULT], 2,
     '2 za lines before "Testing axis x"'),
    ('a skipped probe: no za line', [SHAPER, WIPE, TAIL, TESTING_X, RESULT], 2, '0 za lines before "Testing axis x"'),
    ("MOTOR_CHECK_CUT_POS's read alone is no sweep", [REQUEST, WIPE, ZA, TAIL, READ, RESULT], 2,
     '1 za lines before "Testing axis x", which the record lacks'),
    ("y's line and a longer one are not x's",
     [SHAPER, WIPE, ZA, TESTING_Y, {'output': '// Testing axis xy'}, RESULT], 2,
     '1 za lines before "Testing axis x", which the record lacks'),
]
LINKS = 'mcu usart2 230769\nnozzle_mcu usart2 230769\n'
PAIRS = [  # (name, run a's r, run b's r, exit status, the link and r or the refusal)
    ('one link at one r: its link and r', 0.08, 0.08, 0, (230769, 0.08)),
    ('one link at different r: refused', 0.08, 0.065, 2, 'different r, 0.08 against 0.065'),
]
TRSYNCS = ''.join(f'trsync_start oid=5 report_clock={c}\n' for c in (1000, 2000, 4000))
INTERVALS = [  # (name, the pair's link and r, exit status, each check's verdict or the refusal)
    ('30769 Bd at r 0.08: its band', (30769, 0.08), 0, [True]),
    ("230769 Bd at r 0.08: no band until a stock pair sets it, refused", (230769, 0.08), 2,
     'no stock pair for the 230769 Bd link at r 0.08: INTERVAL_TOL has 30769 Bd at r 0.08'),
]

failed = 0
for name, rx, approaches, want_rx, want_found in CASES:
    got = oid13_between_lows(rx, approaches, MASK)
    ok = got == (want_rx, want_found)
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}: {got[1]}')
with tempfile.TemporaryDirectory() as tmp:
    for i, (name, events, status, want) in enumerate(RECORDS):
        record = Path(tmp) / str(i) / 'userland/gcode.jsonl'
        record.parent.mkdir(parents=True)
        written = ''.join(json.dumps(event) + '\n' for event in events)
        record.write_text(written)
        cli = subprocess.run([sys.executable, TOOL, '--record', record.parents[1]], capture_output=True, text=True)
        code = cli.returncode
        got = cli.stderr.strip() if code else record.read_text()
        want = f'{i}: {want}' if code else ''.join(json.dumps(event) + '\n' for event in want)
        ok = code == status and got == want and (code == 0 or record.read_text() == written)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} --record, {name}: exit {code} (want {status})'
              + (f': {got}' if code else ''))
    for i, (name, events, status, want) in enumerate(SWEEP_RECORDS):
        copy = Path(tmp) / f'sweep{i}'
        record = copy / 'userland/gcode.jsonl'
        record.parent.mkdir(parents=True)
        written = ''.join(json.dumps(event) + '\n' for event in events)
        record.write_text(written)
        refusal = io.StringIO()
        with contextlib.redirect_stderr(refusal):
            try:
                record_cut(copy, anchor=SWEEP_X)
                code = 0
            except SystemExit as stop:
                code = stop.code
        got = refusal.getvalue().strip() if code else record.read_text()
        want = f'sweep{i}: {want}' if code else ''.join(json.dumps(event) + '\n' for event in want)
        ok = code == status and got == want and (code == 0 or record.read_text() == written)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} record_cut at "Testing axis x", {name}: exit {code} (want {status})'
              + (f': {got}' if code else ''))
    for i, (name, ra, rb, status, want) in enumerate(PAIRS):
        runs = [Path(tmp) / f'pair{i}{side}' for side in 'ab']
        for run, r in zip(runs, (ra, rb)):
            run.mkdir()
            (run / 'command.txt').write_text(f'env -i FAKETIME=+0.0x{r} klippy.py\n')
            (run / 'links.txt').write_text(LINKS)
        refusal = io.StringIO()
        with contextlib.redirect_stderr(refusal):
            try:
                got, code = pair_link(*runs), 0
            except SystemExit as stop:
                got, code = refusal.getvalue().strip(), stop.code
        ok = code == status and got == want
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} pair_link, {name}: exit {code} (want {status}): {got}')
    for i, (name, key, status, want) in enumerate(INTERVALS):
        runs = [Path(tmp) / f'intervals{i}{side}' for side in 'ab']
        for run in runs:
            run.mkdir()
            (run / 'mcu.txt').write_text(TRSYNCS)
        refusal = io.StringIO()
        with contextlib.redirect_stderr(refusal):
            try:
                got, code = [holds for _, holds in interval_checks(*runs, key)], 0
            except SystemExit as stop:
                got, code = refusal.getvalue().strip(), stop.code
        ok = code == status and got == want
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} interval_checks, {name}: exit {code} (want {status}): {got}')
sys.exit(failed > 0)
