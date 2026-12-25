"""The input shaper: two live runs of gcode/inputshaper.gcode, stock INPUTSHAPER from a set position, compared apart
from what drifts between stock runs. shaper_gate.sh runs tests/emulator/diff.py and diff.py on copies without it
(--before: X's and Y's stepping on mcu; the sample counts, the CSV names and the fit forks' pids that klippy.log and the
record print). This tool judges each run's record (both sweeps, the fits) and the pair: the fit lines, the saved config
and its backups, the maintenance item and the CSVs' structure exactly; the CSV values against each run's own sample
rate, which the emulator varies from run to run (S1, S2); the sample counts against the run's own accelerometer reads
(S3), within bounds at the run's mcu link and r, failing where they have none; X's and Y's stepping within twice the
stock pair's spread. S1 runs stock's shaper_defs.py from the stock rootfs (K2_ROOTFS). Stage 2,
gcode/inputshaper_cold.gcode from a cold start (shaper_cold_gate.sh): g5_diff.py judges the cold G28 and X's and Y's
motion on --stall-flag copies masked in place (--masked), diff.py those copies' records from the G28's za line on
(--record), and --cold the rest as above, with each run's cold G28 checks in place of the stepping rule.

usage: shaper_diff.py [--cold] <run_a> <run_b>    (exit 1 when they differ, 2 when they cannot be compared)
       shaper_diff.py --before <run> <new_dir>    (the copy the diffs compare: the run without what drifts)
       shaper_diff.py --masked <copy>             (in place: the copy's sample counts, CSV names and fork pids masked)
       shaper_diff.py --record <copy>             (in place: the copy's record from the cold G28's za line on, exit 2
                                                  unless one za line precedes "Testing axis x")
"""
import ast, bisect, csv, functools, json, math, os, re, sys
from collections import namedtuple
from itertools import zip_longest
from pathlib import Path
import cut_pos_diff as cut
from cold_g28_check import answered, board_checks, log_checks, m114_check, pres_checks, said, za_check, zdown_check
from plant_end import plant_end

flow, link = cut.flow, cut.link
MASKS = [(re.compile(r'(shm_size: )\d+(, double bytes count: )\d+'), r'\1<n>\2<n>'),
         (re.compile(r'(calibration_data_[xy]_)\d{8}_\d{6}(\.csv)'), r'\1<wall clock>\2'),
         (re.compile(r'(process id: )\d+'), r'\1<pid>')]  # the record only (shaper_calibrate.py:117, log=False)
SHM = re.compile(r'^// shm_size: (\d+), double bytes count: (\d+)$')
FIT = ('// Fitted shaper ', '// To avoid too much smoothing ', '// Recommended shaper_type_', '// shaper_type_')
SWEEP = [line for axis in 'xy'
         for line in [f'// Testing axis {axis}'] + [f'// Testing frequency {f} Hz' for f in range(20, 121)]]
CSV_NAME = re.compile(r'^calibration_data_([xy])_\d{8}_\d{6}\.csv$')
BACKUP = re.compile(r'^printer-\d{8}_\d{6}\.cfg$')
ROOTFS = Path(os.environ.get('K2_ROOTFS', os.path.expanduser('~/k2-firmware/1.1.8.0/rootfs')))
NFFT = 256  # calc_freq_response's M at fs ~384 (shaper_calibrate.py:207): the CSVs' 129 rows are its rfft bins
FS_POINTS = 4001  # S1's grid over the fs a CSV's bins allow (0.2 Hz at most); the narrowest range seen is 0.0005 Hz
# S3's bounds come from runs of Creality's alone: the window's edges are host-timed and the count's offset is not decoded.
# samples, in-window less nozzle_mcu's reads over the sweep's steps: twice the largest (+1.4 to +12.6 in three runs, so 25).
# Keyed by mcu link and r; without an entry the S3 checks fail.
READS_TOL = {}
# samples received less the capture's last msg_count: the values the stocks' captures show (the same three: -48 in
# five, -40 in one)
RECEIVED = {}
# Twice the largest spread between two of them (r 0.08, both valid by pacer_lag.py): a single pair underlies it, so a
# failure on one alone calls for a third stock run before judging, never a wider tolerance.
MOVING_TOL = 2  # ticks, a direction run's moving time with equal steps: 1
SHAPER = re.compile(r'(\w+)\((\d+\.\d)\)')
BIN, PSD = re.compile(r'\d+\.\d'), re.compile(r'\d\.\d{3}e[+-]\d+')
QUEUE_STEP = re.compile(r'queue_step oid=(\d+) interval=(\d+) count=(\d+) add=(-?\d+)')
RESET_STEP_CLOCK = re.compile(r'reset_step_clock oid=(\d+) clock=(\d+)')
# a cold run's scripts answered: its G28 runs inside INPUTSHAPER's macro (gcode_macro.cfg:809-811), whose result covers
# it, and za_check shows that it probed
COLD_SCRIPTS = ('INPUTSHAPER', 'M114')
STATUS = re.compile(r'lis2dw_status oid=\d+ clock=(\d+) query_ticks=\d+ next_sequence=(\d+) buffered=(\d+) fifo=(\d+) ')
CLOCK_FREQ = re.compile(r"^MCU '(mcu|nozzle_mcu)' config: .*\bCLOCK_FREQ=(\d+)", re.M)
WRAP = 1 << 32  # an MCU's 32-bit clock
# S1's result for one CSV: the reproducing grid points' count, the range between the nearest points either side that
# do not (S2's bounds), and the first and last that do; or 0 and why not
Fit = namedtuple('Fit', 'points lo hi first last why')


def before(run, dst):
    """A copy of the run for the diffs without what drifts: X's and Y's queue_step and set_next_step_dir on mcu, which
    stepping_checks judges, and masked in place, so the lines keep their order, the sample counts and the CSV names
    in klippy.log and the record, and the fit forks' pids in the record."""
    cut.copied(run, dst)
    xy = cut.xy_oids(run)
    lines = (run / 'mcu.txt').read_text(errors='replace').split('\n')
    (dst / 'mcu.txt').write_text('\n'.join(line for line in lines if not (
        line.split(' ', 1)[0] in ('queue_step', 'set_next_step_dir') and flow.oid(line) in xy)))
    masked(dst)


def masked(copy):
    """In place, the lines kept in order: the sample counts and the CSV names in klippy.log and the record, and the fit
    forks' pids in the record."""
    for name, masks in (('klippy.log', MASKS[:2]), ('userland/gcode.jsonl', MASKS)):
        text = (copy / name).read_text(errors='replace')
        for pattern, repl in masks:
            text = pattern.sub(repl, text)
        (copy / name).write_text(text)


def outputs(run):
    return [e['output'] for e in map(json.loads, open(run / 'userland/gcode.jsonl')) if 'output' in e]


def csvs(run):
    """The run's tmp/ CSVs by axis: {axis: [paths]}."""
    found = {}
    for path in (run / 'tmp').glob('*.csv'):
        if m := CSV_NAME.match(path.name):
            found.setdefault(m[1], []).append(path)
    return found


def run_checks(run):
    """One run's record: both sweeps in order, then per axis the samples and calc_freq_response, the fits and the
    recommendation; and one CSV per axis."""
    out = outputs(run)
    sweep = [o for o in out if o.startswith(('// Testing axis ', '// Testing frequency '))]
    count = {p: sum(o.startswith(p) for o in out) for p in
             ('// shm_size: ', '// calc_freq_response return (0)', '// Fitted shaper ')}
    recommended = [o.split(' =')[0] for o in out if o.startswith('// Recommended ')]
    found = {axis: [p.name for p in paths] for axis, paths in sorted(csvs(run).items())}
    return [(f'{run.name}: both sweeps, 101 frequencies each from 20 to 120 Hz in order ({len(sweep)} lines)',
             sweep == SWEEP),
            (f'{run.name}: per axis a sample count and calc_freq_response (0), three fits, then x and y recommended '
             f'({count}, {recommended})',
             list(count.values()) == [2, 2, 6] and recommended == [f'// Recommended shaper_type_{a}' for a in 'xy']),
            (f'{run.name}: one CSV per axis in tmp/ {found}', [len(found.get(a, [])) for a in 'xy'] == [1, 1])]


def fit_checks(a, b):
    lines = [[o for o in outputs(run) if o.startswith(FIT)] for run in (a, b)]
    return [(f'the fit, recommendation and shaper_type lines the same exactly ({len(lines[0])}/{len(lines[1])})',
             lines[0] == lines[1])]


def config_checks(a, b):
    """config_end/ as klippy left it: every file but the backups the same exactly. Each SAVE_CONFIG renames the config
    to printer-<wall clock second>.cfg before writing the new one (configfile.py:529-543), so two in one second leave
    one backup, the first save's output, and two seconds apart leave two, the earlier the config before any save:
    judged by content, never by count."""
    names = [{p.name for p in (run / 'config_end').iterdir() if not BACKUP.match(p.name)} for run in (a, b)]
    same = names[0] == names[1] and all(
        (a / 'config_end' / n).read_bytes() == (b / 'config_end' / n).read_bytes() for n in names[0])
    saves = [len(re.findall(r"SAVE_CONFIG to '", (run / 'klippy.log').read_text(errors='replace'))) for run in (a, b)]
    checks = [(f'config_end/ but the backups the same exactly ({sorted(names[0])})', same),
              (f'SAVE_CONFIG {saves[0]}/{saves[1]} times', saves[0] == saves[1] > 0)]
    for run in (a, b):
        backups = sorted(p for p in (run / 'config_end').iterdir() if BACKUP.match(p.name))
        saved, before = (run / 'config_end/printer.cfg').read_bytes(), (run / 'config/printer.cfg').read_bytes()
        ok = len(backups) in (1, 2) and backups[-1].read_bytes() == saved and (
            len(backups) == 1 or backups[0].read_bytes() == before)
        checks.append((f'{run.name}: {len(backups)} backup(s), the latest the saved printer.cfg, an earlier one the '
                       'config before the first save', ok))
    return checks


def maintenance_checks(a, b):
    items = [json.loads(f.read_text()) if f.exists() else None
             for f in (run / 'userdata/config/maintenance_item.json' for run in (a, b))]
    value = [item and item['calibrate']['shaper_calibrate']['cur_value'] for item in items]
    return [(f'maintenance_item.json present in both and the same exactly, shaper_calibrate {value[0]}/{value[1]}',
             None not in items and items[0] == items[1])]


@functools.cache
def stock():
    """From the stock rootfs: shaper_defs.py's shapers by name and DEFAULT_DAMPING_RATIO, and shaper_calibrate.py's
    MAX_FREQ, MAX_SHAPER_FREQ and TEST_DAMPING_RATIOS."""
    extras, defs = ROOTFS / 'usr/share/klipper/klippy/extras', {}
    try:
        exec((extras / 'shaper_defs.py').read_text(), defs)
        source = (extras / 'shaper_calibrate.py').read_text()
    except OSError as error:
        raise flow.Mismatch(f'no stock shaper sources (K2_ROOTFS): {error}')
    found = dict(re.findall(r'^(MAX_FREQ|MAX_SHAPER_FREQ|TEST_DAMPING_RATIOS) *= *(.+)$', source, re.M))
    if len(found) != 3:
        raise flow.Mismatch(f'shaper_calibrate.py sets {sorted(found)} of MAX_FREQ, MAX_SHAPER_FREQ and '
                            'TEST_DAMPING_RATIOS')
    return ({c.name: c for c in defs['INPUT_SHAPERS']}, defs['DEFAULT_DAMPING_RATIO'],
            {name: ast.literal_eval(value.strip()) for name, value in found.items()})


def tested(cfg, freq):
    """The test_freq fit_shaper printed as freq: np.arange(min_freq, MAX_SHAPER_FREQ, .2) (shaper_calibrate.py:346),
    which numpy fills as start + i * ((start + .2) - start); None if no element prints so."""
    start, top = cfg.min_freq, stock()[2]['MAX_SHAPER_FREQ']
    delta = (start + .2) - start
    return next((start + i * delta for i in range(math.ceil((top - start) / .2))
                 if '%.1f' % (start + i * delta) == freq), None)


def response(shaper, ratio, bins):
    """_estimate_shaper (shaper_calibrate.py:297-309) in plain Python. It prints as numpy does on both builds (armhf
    1.20.1, x86 2.5.4) at all 401 grid points of each of the ten CSVs of five runs."""
    amplitudes, times = shaper
    inv_d = 1. / sum(amplitudes)
    out = []
    for freq in bins:
        omega = 2. * math.pi * freq
        damping, omega_d = ratio * omega, omega * math.sqrt(1. - ratio ** 2)
        w = [a * math.exp(-damping * (times[-1] - t)) for a, t in zip(amplitudes, times)]
        s = sum(wj * math.sin(omega_d * t) for wj, t in zip(w, times))
        c = sum(wj * math.cos(omega_d * t) for wj, t in zip(w, times))
        out.append(math.sqrt(s * s + c * c) * inv_d)
    return out


def printed(fs, shapers):
    """Column by column, a CSV's bins and shaper responses as stock prints them at fs: rfftfreq(NFFT, 1 / fs) below
    MAX_FREQ (shaper_calibrate.py:188, :473), and per shaper fit_shaper's vals, the largest response over
    TEST_DAMPING_RATIOS (:364-367)."""
    _, _, consts = stock()
    step = 1.0 / (NFFT * (1.0 / fs))
    bins = [f for f in (k * step for k in range(NFFT // 2 + 1)) if f < consts['MAX_FREQ']]
    yield ['%.1f' % f for f in bins]
    for shaper in shapers:
        vals = [0.] * len(bins)
        for ratio in consts['TEST_DAMPING_RATIOS']:
            vals = [max(v, r) for v, r in zip(vals, response(shaper, ratio, bins))]
        yield ['%.3f' % v for v in vals]


def fs_fit(path):
    """S1 for one CSV: the fs at which stock's bins and shaper columns print exactly as the CSV does, searched at
    FS_POINTS over the fs its printed bins allow (bin k is k fs / NFFT within 0.05 Hz). A range narrower than the grid
    can fall between points, so a miss fails safe and says how near the nearest point came."""
    shapers_by_name, damping, _ = stock()
    rows = list(csv.reader(open(path)))
    header, body = (rows[0], rows[1:]) if rows else ([], [])
    shapers = []
    for name in header[5:]:
        m = SHAPER.fullmatch(name)
        cfg = shapers_by_name.get(m[1]) if m else None
        freq = tested(cfg, m[2]) if m and cfg else None
        if cfg is None or freq is None:
            return Fit(0, None, None, None, None, f'{name} is no stock shaper fit')
        shapers.append(cfg.init_func(freq, damping))
    bins = [row[0] if row else '' for row in body]
    if len(bins) < 2 or not all(BIN.fullmatch(b) for b in bins):
        return Fit(0, None, None, None, None, 'no bins printed as %.1f')
    want = [bins] + [[row[i] if i < len(row) else '' for row in body] for i in range(5, len(header))]
    lo = max((float(b) - .05) * NFFT / k for k, b in enumerate(bins) if k)
    hi = min((float(b) + .05) * NFFT / k for k, b in enumerate(bins) if k)
    if lo > hi:
        return Fit(0, None, None, None, None, 'no fs prints the bins')
    step = (hi - lo) / (FS_POINTS - 1)
    grid = [lo + i * step for i in range(FS_POINTS - 1)] + [hi]
    hits = [i for i, fs in enumerate(grid) if all(c == w for c, w in zip(printed(fs, shapers), want))]
    if not hits:
        nearest = min(sum(p != w for c, wc in zip(printed(fs, shapers), want) for p, w in zip_longest(c, wc))
                      for fs in grid)
        return Fit(0, None, None, None, None, f'no fs of {FS_POINTS} in {lo:.4f}-{hi:.4f} reproduces them, the nearest '
                   f'leaves {nearest} values apart')
    return Fit(len(hits), grid[max(hits[0] - 1, 0)], grid[min(hits[-1] + 1, FS_POINTS - 1)], grid[hits[0]],
               grid[hits[-1]], '')


def fs_checks(run):
    """S1 per axis, with T = N / fs: the span of the N in-window samples calc_psd's fs was taken over (:204-205)."""
    counts = [int(m[2]) for o in outputs(run) if (m := SHM.match(o))]
    found, checks, fits = csvs(run), [], {}
    for i, axis in enumerate('xy'):
        if len(found.get(axis, [])) != 1:
            continue  # run_checks reports it
        fit = fits[axis] = fs_fit(found[axis][0])
        if not fit.points:
            checks.append((f'{run.name} {axis}: stock bins and shaper columns at one fs: {fit.why}', False))
            continue
        n = (counts[i] - 4) / 32 if i < len(counts) else None
        span = f', T = N / fs {n / fit.last:.4f}-{n / fit.first:.4f} s' if n else ''
        checks.append((f'{run.name} {axis}: stock bins and shaper columns at fs {fit.first:.4f}-{fit.last:.4f} '
                       f'({fit.points} of {FS_POINTS} points){span}', True))
    return checks, fits


def scaled(text, k, fit):
    """A '%.3e' psd value in row k times fs (f + 0.1), as a range over its rounding and the run's fs range."""
    value, half = float(text), 5 * 10. ** (int(text.split('e')[1]) - 4)
    return ((value - half) * fit.lo * (k * fit.lo / NFFT + .1), (value + half) * fit.hi * (k * fit.hi / NFFT + .1))


def csv_checks(a, b, fits):
    """Per axis: the header (the fitted frequencies) and the row count exactly; the psd columns zero in the same rows;
    S2, each non-zero psd value times fs (f + 0.1) the same in both runs as far as '%.3e' and the two runs' fs ranges
    allow: calc_freq_response's _psd scales by 1 / fs (shaper_calibrate.py:178), normalize_to_frequencies divides by
    the bin + 0.1 (:73), and bin k is k fs / NFFT (:188)."""
    found = [csvs(run) for run in (a, b)]
    checks = []
    for axis in 'xy':
        if not all(len(f.get(axis, [])) == 1 for f in found):
            checks.append((f'{axis}: a CSV in both runs', False))
            continue
        ra, rb = (list(csv.reader(open(f[axis][0]))) for f in found)
        checks.append((f'{axis}: header and row count the same exactly ({len(ra) - 1}/{len(rb) - 1} rows)',
                       ra[0] == rb[0] and len(ra) == len(rb)))
        if not checks[-1][1]:
            continue
        fa, fb = (fit.get(axis) for fit in fits)
        zeros, apart = [], {}
        for i, name in enumerate(ra[0][1:5], 1):
            va, vb = ([row[i] if i < len(row) else '' for row in rows] for rows in (ra[1:], rb[1:]))
            if not all(PSD.fullmatch(v) for v in va + vb):
                apart[name] = "not all printed as '%.3e'"
            elif [float(v) == 0 for v in va] != [float(v) == 0 for v in vb]:
                zeros.append(name)
            elif not (fa and fa.points and fb and fb.points):
                apart[name] = 'no fs (S1)'
            elif off := [ra[k + 1][0] for k, (p, q) in enumerate(zip(va, vb)) if float(p) and (
                    (sa := scaled(p, k, fa))[0] > (sb := scaled(q, k, fb))[1] or sb[0] > sa[1])]:
                apart[name] = f"{len(off)} rows, from {off[0]} Hz"
        checks += [(f'{axis}: psd columns zero in the same rows (not: {zeros})', not zeros),
                   (f"{axis}: psd x fs (f + 0.1) the same as far as '%.3e' and the fs ranges allow (apart: {apart})",
                    not apart)]
    return checks


def sweep_steps(lines, oids, freq):
    """Each sweep's first and last X or Y step, in mcu ticks since config: the oids' steps on one line, each stepper's
    clock running from 0 and on from a reset_step_clock's (a homing ends with one at 0, stepper.py:178-184, and the host
    counts the next interval from it, stepcompress.c:567-576), cut where they pause over 0.3 s, the parts over 50 s."""
    clocks, last, reset = [], {}, {}
    for line in lines:
        if (m := RESET_STEP_CLOCK.fullmatch(line)) and m[1] in oids:
            reset[m[1]] = int(m[2])
        elif (m := QUEUE_STEP.fullmatch(line)) and m[1] in oids:
            t, interval, add = last.get(m[1], 0), int(m[2]), int(m[4])
            if m[1] in reset:  # the reset's clock is 32-bit: the step after it unwrapped to the first past the last
                t += (reset.pop(m[1]) + interval - t) % WRAP - interval
            for _ in range(int(m[3])):
                t += interval
                interval += add
                clocks.append(t)
            last[m[1]] = t
    parts = []
    for c in sorted(clocks):
        if parts and c - parts[-1][1] <= 0.3 * freq:
            parts[-1][1] = c
        else:
            parts.append([c, c])
    return [(start, end) for start, end in parts if end - start > 50 * freq]


def captures(run):
    """nozzle_mcu's lis2dw_status replies per capture as (clock, msg_count), msg_count as lis2dw.py:153-176 counts it
    (8 samples a block, 6 bytes a sample, :38-39); a capture starts where the count falls back with next_sequence 0."""
    path, caps = run / 'nozzle_mcu.rx.txt', []
    for line in path.read_text(errors='replace').splitlines() if path.exists() else []:
        if m := STATUS.match(line):
            msg = int(m[2]) * 8 + int(m[3]) // 6 + (int(m[4]) & 0x1f)
            if not caps or (msg < caps[-1][-1][1] and m[2] == '0'):
                caps.append([])
            caps[-1].append((int(m[1]), msg))
    return caps


def reads_between(capture, start, end):
    """The capture's msg_count gained from mcu tick start to end, linear between replies; None unless replies bracket
    both. nozzle_mcu's 32-bit clocks are unwrapped onto mcu's line at the wrap nearest start: both GD32s count from
    one instant of one emulation (query_lis2dw lands 0.645-0.649 s before the first step in three runs)."""
    clocks, offset = [], 0
    for i, (clock, _) in enumerate(capture):
        offset += WRAP if i and clock < capture[i - 1][0] else 0
        clocks.append(clock + offset)
    shift = WRAP * round((start - clocks[0]) / WRAP) if clocks else 0

    def at(t):
        i = bisect.bisect_right(clocks, t - shift)
        if not 0 < i < len(clocks):
            return None
        (c0, m0), (c1, m1) = (clocks[i - 1], capture[i - 1][1]), (clocks[i], capture[i][1])
        return m0 + (m1 - m0) * (t - shift - c0) / (c1 - c0)
    first, last = at(start), at(end)
    return None if first is None or last is None else last - first


def s3_bounds(run):
    """READS_TOL and RECEIVED at the run's mcu link and r, as flow.tolerance gives them (None, the key named, where
    they have none); Mismatch when the link cannot be told."""
    try:
        key = link.link(run)[0], link.ratio(run)
    except link.Unknown as error:
        raise flow.Mismatch(f'{run.name}: link unknown: {error}')
    return flow.tolerance(READS_TOL, key, 'READS_TOL'), flow.tolerance(RECEIVED, key, 'RECEIVED')


def count_checks(run, lines, oids, bounds):
    """S3 per sweep: the in-window samples, (double bytes count - 4) / 32 (adxl345.py:118-151), against nozzle_mcu's
    reads over the sweep's X and Y steps (oids); the samples received, shm_size / 32, against the capture's last
    msg_count; within bounds, the run's s3_bounds, each check failing without its bound."""
    in_window, offsets = bounds
    counts = [tuple(map(int, m.groups())) for o in outputs(run) if (m := SHM.match(o))]
    log = run / 'klippy.log'
    freqs = dict(CLOCK_FREQ.findall(log.read_text(errors='replace') if log.exists() else ''))
    one_clock = len(freqs) == 2 and len(set(freqs.values())) == 1
    sweeps = sweep_steps(lines, oids, int(freqs['mcu'])) if one_clock else None
    caps = captures(run)
    shape = f'sweeps {sweeps and len(sweeps)}, captures {len(caps)}, counts {len(counts)}, clocks {freqs}'
    if not (sweeps and len(sweeps) == len(caps) == len(counts) == 2):
        return [(f'{run.name}: two sweeps on one clock, each with a capture and a count ({shape})', False)]
    checks = []
    for axis, (size, count), (start, end), cap in zip('xy', counts, sweeps, caps):
        reads, n, received = reads_between(cap, start, end), (count - 4) / 32, size / 32
        apart = n - reads if reads is not None and n.is_integer() else None
        checks += [(f'{run.name} {axis}: in-window {n:g} against {reads and round(reads, 1)} read over the sweep\'s '
                    f'steps, {apart and round(apart, 1)} apart ('
                    + (f'at most {in_window[0]}, empirical' if in_window[0] is not None else in_window[1]) + ')',
                    apart is not None and flow.within(in_window, abs(apart))),
                   (f'{run.name} {axis}: {received:g} received less the capture\'s last msg_count {cap[-1][1]}: '
                    f'{received - cap[-1][1]:g} ('
                    + (f'one of {offsets[0]}, empirical' if offsets[0] is not None else offsets[1]) + ')',
                    received.is_integer() and offsets[0] is not None and received - cap[-1][1] in offsets[0])]
    return checks


def stepping_checks(oids, lines):
    """X's and Y's stepping on mcu as filament_flow_diff's direction runs [direction, steps, moving ticks]: the same
    runs and directions, the same steps per run (no homing from a set position), the moving time within MOVING_TOL."""
    runs = [flow.stepper_runs(run_lines) for run_lines in lines]
    checks = []
    for oid in sorted(oids):
        ra, rb = runs[0].get(oid, []), runs[1].get(oid, [])
        steps = [i for i, (p, q) in enumerate(zip(ra, rb)) if p[1] != q[1]]
        moving = max((abs(p[2] - q[2]) for p, q in zip(ra, rb)), default=0)
        checks += [(f'oid {oid}: {len(ra)}/{len(rb)} direction runs, the same directions',
                    [r[0] for r in ra] == [r[0] for r in rb]),
                   (f'oid {oid}: the same steps in every run (runs apart: {steps[:5]})', not steps),
                   (f'oid {oid}: moving time per run at most {moving} ticks apart (<= {MOVING_TOL})',
                    moving <= MOVING_TOL)]
    return checks


def cold_checks(run):
    """One cold run's G28 by cold_g28_check.py's groups, as cut_pos_check.py --cold takes them, with COLD_SCRIPTS
    answered; and the stall flag the race sets, against the run's own plant log (cut_pos_diff.flag_checks)."""
    klippy = (run / 'klippy.log').read_text(errors='replace')
    renode = (run / 'mcu.renode.log').read_text(errors='replace')
    records = [json.loads(line) for line in (run / 'userland/gcode.jsonl').read_text().splitlines()]
    texts = said(klippy)
    groups = (answered(records, COLD_SCRIPTS) + log_checks(klippy) + zdown_check(texts) + pres_checks(run, texts)
              + za_check(texts) + m114_check(records) + plant_end(renode, records) + board_checks(renode))
    checks = [(f'{run.name}: {name}' + (f': {detail}' if detail else ''), ok) for name, ok, detail in groups]
    return checks + cut.flag_checks(run)


def main(a, b, *, cold=False):
    try:
        lines = [flow.after_config(run, 'mcu.txt', 'finalize_config') for run in (a, b)]
        oids = [cut.xy_oids(run) for run in (a, b)]
        (s1_a, fit_a), (s1_b, fit_b) = fs_checks(a), fs_checks(b)
        bounds = [s3_bounds(run) for run in (a, b)]
    except flow.Mismatch as error:
        print(f'cannot compare: {error}')
        return 2
    checks = (run_checks(a) + run_checks(b) + fit_checks(a, b) + config_checks(a, b) + maintenance_checks(a, b)
              + s1_a + s1_b + csv_checks(a, b, (fit_a, fit_b))
              + count_checks(a, lines[0], oids[0], bounds[0]) + count_checks(b, lines[1], oids[1], bounds[1]))
    # after a real homing the race shifts each stepper's step grid by a sub-step (g5_diff.py's D2): the same steps in
    # every run cannot hold, and g5_diff.py judges X's and Y's motion instead
    return flow.verdict(checks + (cold_checks(a) + cold_checks(b) if cold else stepping_checks(oids[0], lines)))


if __name__ == '__main__':
    if sys.argv[1] == '--before':
        before(Path(sys.argv[2]), Path(sys.argv[3]))
    elif sys.argv[1] == '--masked':
        masked(Path(sys.argv[2]))
    elif sys.argv[1] == '--record':
        cut.record_cut(Path(sys.argv[2]), anchor=cut.SWEEP_X)
    elif sys.argv[1] == '--cold':
        sys.exit(main(Path(sys.argv[2]), Path(sys.argv[3]), cold=True))
    else:
        sys.exit(main(Path(sys.argv[1]), Path(sys.argv[2])))
