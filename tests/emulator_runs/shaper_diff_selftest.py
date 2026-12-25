"""Self-test for shaper_diff.py's S1-S3:
- S1 on shaper_csv/, x's CSVs of two stock runs copied unchanged (sha256 94b13b67d77a18de...,
  9c25391e8f5e183c...), which stock numpy reproduces at fs 383.5978-383.5994 and 384.0330-384.0345 (armhf, the stock
  rootfs): each must reproduce at its range's middle; a bin 0.1 Hz off, a response 0.001 off (one value, as the
  nearest point says), another fitted frequency and an unknown shaper must not;
- S2 on that pair, 1130 ppm apart in fs, and on synthetic pairs 1.6 % apart, where a bin's + 0.1 shows past the
  rounding; a psd value 0.2 % off or zeroed must fail;
- S3 on synthetic sweeps and captures, the capture's 32-bit clock wrapping inside the first sweep, at and one past each
  bound, without captures and with a count that is no whole sample; with a reset_step_clock as a homing leaves one
  (clock 0, the next interval counted from it, here past the wrap) and at another clock, against three stock runs'
  bounds as a synthetic table (shaper_diff's own are empty); s3_bounds at a key the table holds, none at another r or
  with the tables empty, and without them each S3 check failing, naming the key;
- stage 2's wiring: COLD_SCRIPTS answered (INPUTSHAPER's result, not a G28's), --masked masking in place with every
  line kept, and --record cutting a cold INPUTSHAPER's record at its za line.
Needs the stock rootfs (K2_ROOTFS), as shaper_diff.py does.

usage: python3 tests/emulator_runs/shaper_diff_selftest.py
"""
import csv, json, subprocess, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import shaper_diff as sd

TOOL = Path(__file__).with_name('shaper_diff.py')
GOLD = Path(__file__).with_name('shaper_csv')
MIDDLE = {'stock_a_x.csv': 383.5986, 'stock_b_x.csv': 384.03375}


def rows(name):
    return list(csv.reader(open(GOLD / name)))


def written(path, table):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(''.join(','.join(row) + '\n' for row in table))
    return path


def cell(row, col, change):
    def edit(table):
        table[row][col] = change(table[row][col])
    return edit


def header(name):
    def edit(table):
        table[0][5] = name
    return edit


S1 = [  # (name, golden CSV, edit, None to reproduce, else what the reason says)
    ("run a's x as stock wrote it", 'stock_a_x.csv', None, None),
    ("run b's x as stock wrote it", 'stock_b_x.csv', None, None),
    ('a bin 0.1 Hz off (row 60)', 'stock_b_x.csv', cell(61, 0, lambda v: f'{float(v) + .1:.1f}'),
     'no fs prints the bins'),
    ('a zv response 0.001 off (row 40)', 'stock_b_x.csv', cell(41, 5, lambda v: f'{float(v) + .001:.3f}'),
     'leaves 1 values apart'),
    ('zv fitted at 29.2 in the header', 'stock_b_x.csv', header('zv(29.2)'), 'reproduces them'),
    ('an unknown shaper in the header', 'stock_b_x.csv', header('xx(29.0)'), 'xx(29.0) is no stock shaper fit'),
]
# fit_shaper's test_freq per header frequency: np.arange(min_freq, 150., .2)'s element (x86 numpy 2.5.4), not the
# nearest decimal
TESTED = [('zv', '29.0', 28.99999999999997), ('mzv', '30.4', 30.399999999999974), ('ei', '38.2', 38.19999999999997)]


def s1_cases(tmp):
    results = []
    for name, gold, edit, reason in S1:
        table = rows(gold)
        if edit:
            edit(table)
        fit = sd.fs_fit(written(tmp / 's1' / name.replace(' ', '_') / gold, table))
        if reason is None:
            ok = fit.points > 0 and fit.first <= MIDDLE[gold] <= fit.last
            seen = f'fs {fit.first}-{fit.last}, {fit.points} points' if fit.points else fit.why
        else:
            ok, seen = fit.points == 0 and reason in fit.why, fit.why
        results.append((f'S1, {name}: {seen}', ok))
    shapers = sd.stock()[0]
    for name, freq, want in TESTED:
        got = sd.tested(shapers[name], freq)
        results.append((f'S1, {name}({freq}) tested at {got!r}, numpy arange {want!r}', got == want))
    return results


def run_dir(tmp, label, x_table, y_table):
    for axis, table in (('x', x_table), ('y', y_table)):
        written(tmp / label / 'tmp' / f'calibration_data_{axis}_20261106_231722.csv', table)
    return tmp / label


def synthetic(fs_a, fs_b, value, off=0):
    """Two 5-row CSVs, a psd_z and psd_xyz only in row 4: run b's the value that keeps psd x fs (f + 0.1), printed
    '%.3e', moved off units in its last digit."""
    scaled = value * fs_a * (4 * fs_a / 256 + .1) / (fs_b * (4 * fs_b / 256 + .1))
    mantissa, exponent = f'{scaled:.3e}'.split('e')
    b_value = f'{float(mantissa) + off / 1000:.3f}e{exponent}'
    zero = '0.000e+00'

    def table(v):
        return [['freq', 'psd_x', 'psd_y', 'psd_z', 'psd_xyz']] + [
            [f'{1.5 * k:.1f}', zero, zero, v if k == 4 else zero, v if k == 4 else zero] for k in range(5)]
    return table(f'{value:.3e}'), table(b_value)


def fit(fs):
    return sd.Fit(1, fs, fs, fs, fs, '')


def s2_cases(tmp):
    gold = {name: (rows(name), sd.fs_fit(GOLD / name)) for name in MIDDLE}
    p3, p5 = gold['stock_a_x.csv'], gold['stock_b_x.csv']
    z_up = [row[:] for row in p5[0]]
    z_up[61][3] = z_up[61][4] = f'{float(z_up[61][3]) * 1.002:.3e}'
    z_zero = [row[:] for row in p5[0]]
    z_zero[61][3] = '0.000e+00'
    cases = [  # (name, run a's x, run b's x, the two fits, x's S2 checks pass)
        ('the two stock runs as stock wrote them', p3[0], p5[0], (p3[1], p5[1]), True),
        ("a psd_z and psd_xyz value 0.2 % up in run b's row 60", p3[0], z_up, (p3[1], p5[1]), False),
        ("a psd_z value zeroed in run b's row 60", p3[0], z_zero, (p3[1], p5[1]), False),
        ('synthetic, fs 384 and 390, the value scaled by fs (f + 0.1)', *synthetic(384., 390., 9e-30),
         (fit(384.), fit(390.)), True),
        ('synthetic, the same with the value 2 units of its last digit up', *synthetic(384., 390., 9e-30, 2),
         (fit(384.), fit(390.)), False),
    ]
    results = []
    for i, (name, xa, xb, (fa, fb), passes) in enumerate(cases):
        a, b = run_dir(tmp / 's2', f'{i}a', xa, xa), run_dir(tmp / 's2', f'{i}b', xb, xa)
        checks = sd.csv_checks(a, b, ({'x': fa, 'y': fa}, {'x': fb, 'y': fa}))
        x = checks[:3]
        ok = x[0][1] and all(c[1] for c in checks[3:]) and (x[1][1] and x[2][1]) == passes
        results.append((f'S2, {name}: {x[1][0]}; {x[2][0]}', ok))
    return results


FREQ, START = 1000, sd.WRAP - 20000  # ticks a second; sweep 1 starts 20 s before mcu's clock wraps
SWEEPS = [START, START + 100000]


def streams(tmp, label, apart=(0, 0), received=(-48, -40), whole=True, statuses=True, reset=None):
    """A run of two 60 s sweeps of oid 5, a step every 0.1 s, and two captures, 100 samples a second from 5 s before
    each sweep to 5 s after: the in-window counts the sweeps' 6000 reads plus apart, the received the last
    msg_count plus received. reset, (sweep, clock): a reset_step_clock before that sweep's first step, the step's
    interval 32-bit from its clock."""
    run = tmp / 's3' / label
    (run / 'userland').mkdir(parents=True)
    lines, clock = [], 0
    for i, start in enumerate(SWEEPS):
        if reset and reset[0] == i:
            lines.append(f'reset_step_clock oid=5 clock={reset[1]}')
            clock = reset[1]
        lines += [f'queue_step oid=5 interval={(start - clock) % sd.WRAP} count=1 add=0',
                  f'queue_step oid=5 interval={FREQ // 10} count=600 add=0']
        clock = start + 60 * FREQ
    rx = []
    for start in SWEEPS:
        for t in range(start - 5 * FREQ, start + 66 * FREQ, FREQ):
            msg = (t - start + 5 * FREQ) // 10
            rx.append(f'lis2dw_status oid=3 clock={t % sd.WRAP} query_ticks=1 next_sequence={msg // 8} '
                      f'buffered={msg % 8 * 6} fifo=0 limit_count=0')
    (run / 'nozzle_mcu.rx.txt').write_text('\n'.join(rx if statuses else []) + '\n')
    (run / 'klippy.log').write_text(''.join(f"MCU '{m}' config: ADC_MAX=4095 CLOCK_FREQ={FREQ} MCU=x\n"
                                            for m in ('mcu', 'nozzle_mcu')))
    records = [{'output': f'// shm_size: {32 * (7000 + r)}, double bytes count: '
                          f'{4 + 32 * (6000 + a) + (0 if whole else 16)}'} for a, r in zip(apart, received)]
    (run / 'userland/gcode.jsonl').write_text(''.join(json.dumps(r) + '\n' for r in records))
    return run, lines


S3 = [  # (name, streams' keywords, the four checks' outcomes, or None for the one shape check failing)
    ('x 25 apart, y 25 below, received -48 and -40', {'apart': (25, -25)}, [True] * 4),
    ('x 26 apart', {'apart': (26, 0)}, [False, True, True, True]),
    ('y 26 below', {'apart': (0, -26)}, [True, True, False, True]),
    ('x received -56, y -47', {'received': (-56, -47)}, [True, False, True, False]),
    ('x received -32', {'received': (-32, -48)}, [True, False, True, True]),
    ('counts no whole sample', {'whole': False}, [False, True, False, True]),
    ('no captures', {'statuses': False}, None),
    ('a reset_step_clock at 0 before the first sweep', {'reset': (0, 0)}, [True] * 4),
    ('a reset_step_clock at 0 between the sweeps, as after a homing', {'reset': (1, 0)}, [True] * 4),
    ('a reset_step_clock at a clock past the wrap between the sweeps', {'reset': (1, 50000)}, [True] * 4),
]


STOCKS = (230769, 0.08)  # the link and r of three stock runs that are not in shaper_diff's tables
READS, OFFSETS = {STOCKS: 25}, {STOCKS: (-48, -40)}  # those bounds, a synthetic table
FOUND = sd.flow.tolerance(READS, STOCKS, 'READS_TOL'), sd.flow.tolerance(OFFSETS, STOCKS, 'RECEIVED')
ELSEWHERE = (230769, 0.076)
MISSING = sd.flow.tolerance(READS, ELSEWHERE, 'READS_TOL'), sd.flow.tolerance(OFFSETS, ELSEWHERE, 'RECEIVED')
BOUNDS = [  # (name, the run's r on the stocks' link, the tables, its bounds)
    ("at the stocks' r: their bounds", 0.08, (READS, OFFSETS), ((25, 'within 25'), ((-48, -40), 'within (-48, -40)'))),
    ('at r 0.076: none, the key named', 0.076, (READS, OFFSETS),
     ((None, 'no READS_TOL for the 230769 Bd link at r 0.076; READS_TOL has 230769 Bd at r 0.08'),
      (None, 'no RECEIVED for the 230769 Bd link at r 0.076; RECEIVED has 230769 Bd at r 0.08'))),
    ("at the stocks' r with shaper_diff's own tables: none until a stock pair sets them", 0.08,
     (sd.READS_TOL, sd.RECEIVED),
     ((None, 'no READS_TOL for the 230769 Bd link at r 0.08; READS_TOL has none'),
      (None, 'no RECEIVED for the 230769 Bd link at r 0.08; RECEIVED has none'))),
]


def s3_cases(tmp):
    results = []
    for i, (name, keywords, outcomes) in enumerate(S3):
        run, lines = streams(tmp, str(i), **keywords)
        checks = sd.count_checks(run, lines, {'5'}, FOUND)
        ok = ([c[1] for c in checks] == outcomes if outcomes else len(checks) == 1 and not checks[0][1])
        results.append((f'S3, {name}: ' + '; '.join(c[0].split(': ', 1)[1] for c in checks), ok))
    run, lines = streams(tmp, 'elsewhere', apart=(25, -25))
    checks = sd.count_checks(run, lines, {'5'}, MISSING)
    results.append(('S3 without bounds, x 25 apart and y 25 below: '
                    + '; '.join(c[0].split(': ', 1)[1] for c in checks),
                    [c[1] for c in checks] == [False] * 4
                    and all(c[0].endswith(f'({b[1]})') for c, b in zip(checks, MISSING * 2))))
    own = sd.READS_TOL, sd.RECEIVED
    for i, (name, r, tables, want) in enumerate(BOUNDS):
        run = tmp / f'bounds_{i}'
        run.mkdir()
        (run / 'command.txt').write_text(f'env -i FAKETIME=+0.0x{r} klippy.py\n')
        (run / 'links.txt').write_text('mcu usart2 230769\nnozzle_mcu usart2 230769\n')
        sd.READS_TOL, sd.RECEIVED = tables
        got = sd.s3_bounds(run)
        sd.READS_TOL, sd.RECEIVED = own
        results.append((f'S3 bounds, {name}: {got}', got == want))
    return results


def request(script):
    return {'t': 63.2, 'method': 'gcode/script', 'params': {'script': script}}


ANSWERED = [  # (name, the record, INPUTSHAPER's and M114's outcome)
    ('INPUTSHAPER and M114 answered', [request('INPUTSHAPER'), {'result': {}}, request('M114'), {'result': {}}],
     [True, True]),
    ('INPUTSHAPER answered with an error',
     [request('INPUTSHAPER'), {'error': 'Move out of range'}, request('M114'), {'result': {}}], [False, True]),
    ('a G28 answered, no INPUTSHAPER', [request('G28'), {'result': {}}, request('M114'), {'result': {}}],
     [False, True]),
]
# what a cold run prints that drifts: the sample counts and the CSV names in klippy.log and the record, the fit forks'
# pids in the record alone; an X step in mcu.txt
STEP = 'queue_step oid=5 interval=12000 count=600 add=0'
PRINTED = ['shm_size: 1237504, double bytes count: 1228548',
           'Shaper calibration data written to /tmp/calibration_data_x_20261107_015607.csv file',
           'process id: 321, current nice: 0']
MASKED = ['shm_size: <n>, double bytes count: <n>',
          'Shaper calibration data written to /tmp/calibration_data_x_<wall clock>.csv file',
          'process id: <pid>, current nice: 0']
COLD = [request('INPUTSHAPER'), {'output': '// temp_pos:1.66'}, {'output': '// za1:306.0 za2:24.025 z_max:330.025'},
        {'output': '// bed_mesh: Unknown profile [default]'}, {'output': '// Testing axis x'}, {'result': {}}]


def log(lines):
    return ''.join(f'[INFO] 2026-11-07 01:59:41,084 [root] [gcode:respond_info:453] {line}\n' for line in lines)


def jsonl(events):
    return ''.join(json.dumps(event) + '\n' for event in events)


def wiring_cases(tmp):
    results = [(f'COLD_SCRIPTS, {name}: {[c[1] for c in sd.answered(records, sd.COLD_SCRIPTS)]}',
                [c[1] for c in sd.answered(records, sd.COLD_SCRIPTS)] == want) for name, records, want in ANSWERED]
    copy = tmp / 'masked'
    (copy / 'userland').mkdir(parents=True)
    (copy / 'mcu.txt').write_text(STEP + '\n')
    (copy / 'klippy.log').write_text(log(PRINTED))
    (copy / 'userland/gcode.jsonl').write_text(jsonl({'output': '// ' + line} for line in PRINTED))
    code = subprocess.run([sys.executable, TOOL, '--masked', copy], capture_output=True).returncode
    texts = [(copy / name).read_text() for name in ('mcu.txt', 'klippy.log', 'userland/gcode.jsonl')]
    results.append(('--masked: mcu.txt kept, counts and CSV names masked in both, pids in the record alone',
                    code == 0 and texts == [STEP + '\n', log(MASKED[:2] + PRINTED[2:]),
                                            jsonl({'output': '// ' + line} for line in MASKED)]))
    copy = tmp / 'record'
    (copy / 'userland').mkdir(parents=True)
    (copy / 'userland/gcode.jsonl').write_text(jsonl(COLD))
    code = subprocess.run([sys.executable, TOOL, '--record', copy], capture_output=True).returncode
    results.append(("--record: a cold INPUTSHAPER's record from its za line on",
                    code == 0 and (copy / 'userland/gcode.jsonl').read_text() == jsonl(COLD[:1] + COLD[3:])))
    return results


failed = 0
with tempfile.TemporaryDirectory() as root:
    for text, ok in (s1_cases(Path(root)) + s2_cases(Path(root)) + s3_cases(Path(root))
                     + wiring_cases(Path(root))):
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {text}')
sys.exit(failed > 0)
