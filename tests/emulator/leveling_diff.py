"""A bed mesh in two live runs, compared where its values follow the probes.
- Stage 1: gcode/leveling_stage1.gcode (G28 Z, Z_TILT_ADJUST WAITTIME=5, prtouch_v3's 9x9 BED_MESH_CALIBRATE).
  leveling_gate.sh runs diff.py on copies without those values
  (--before), which compares the rest line by line.
- Stage 2 (--cold): userland/gcode/leveling_cold.gcode, stock's G29 from a cold start with K2_BOOT_THERMAL.
  leveling_cold_gate.sh runs g5_diff.py on copies without those values and the heaters' PWM and readings
  (--before-log), X's and Y's stepping kept for its D2; this tool judges the values, the heaters' PWM counts and
  config_end/.

usage: leveling_diff.py [--cold] <run_a> <run_b>       (exit 1 when they differ)
       leveling_diff.py --before <run> <new_dir>       (stage 1's copy for diff.py: the run without what this compares)
       leveling_diff.py --before-log <run> <new_dir>   (stage 2's copy for g5_diff.py)
"""
import json
import re
import statistics
import sys
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import filament_flow_diff as flow
import heating
import link

STEP = 0.0025  # mm per stepper_z step (printer.cfg [stepper_z]: 400 steps/mm)
# Tolerances, twice the largest spread between two stock runs valid by pacer_lag.py at r 0.07, and at least two steps
# for a probed height, as ZA_TOLERANCE: a single pair underlies them, so a failure on one alone calls for another stock
# run before judging, never a wider tolerance.
RELATIVE_TOL = 7 * STEP  # a probed height against its run's mean: 3.39 steps apart at most
MEAN_TOL = 5 * STEP  # the runs' means: 2.48 steps apart, z_tilt's adjustments setting the mesh's base height
SINGLE_TOL = RELATIVE_TOL + MEAN_TOL  # one probe-derived height alone: both of the above at once
TILT_TOL = 0.014  # mm: z_tilt's probed heights and adjustments, 2.60 and 2.67 steps apart
RANGE_TOL = 0.006  # mm: z_tilt's probed range, 1.2 steps apart
# G29_TIME's phases by klippy.log stamp: probe (probe_prepare to PRES_BEST), processing (to probe_z), lift (to bst_z), xy (to
# the next probe_prepare). Bounds are ms per point from runs of Creality's, widened by their spread; the total only from
# above. Keyed by mcu link and r: a run at another link or r has no bounds.
LIFT, XY = (468, 455, 468), (700, 701, 700)
STOCK_PHASES = {(30769, 0.07): {'probe': (1488, 1498, 1489), 'processing': (33, 34, 33), 'lift': LIFT, 'xy': XY}}
MESH_TIME_MAX = {(30769, 0.07): 222.323 + 2 * 0.509}  # klippy s
PHASE_FLOOR = 2  # ms
# Stage 2's own come from a cold stock pair: its heat-ups, wipes and mesh at M204 S5000 are not stage 1's. None is
# recorded, so none is set and every cold pair fails on them
COLD_PHASES, COLD_TIME_MAX = {}, {}  # by mcu link and r, as STOCK_PHASES and MESH_TIME_MAX
COLD_HEATER_TOL = {}  # PWM updates per heater, by mcu link and r as filament_flow_diff.HEATER_TOL
MOVING_TOL = 2  # ticks: an X or Y direction run's moving time after the first probe, at most 1 apart
RECORD_STEP = 5  # mm: toolhead.record_z_pos logs a commanded Z only past this from the last one (toolhead.py:396-406)

# a float as Python's %s prints it: near 0 or far from it in exponent form, sometimes without a point (1e-05)
FLOAT = r'-?\d+(?:\.\d+)?(?:e[-+]?\d+)?'
ENTRY = re.compile(r'^\[\w+\] ')  # a log entry's first line; the lines after it without this prefix continue it
STAMP = re.compile(r'^\[\w+\] (\S+ \S+) ')
PREPARE = re.compile(r'\] \[DEBUG\] probe_prepare$')
PRES_BEST = re.compile(r'_move_end:\d+\] \[PRES_BEST_CH0\] best_indx=')
PROBE_AT = re.compile(r'\] probe at ([-\d.]+),([-\d.]+) is z=([-\d.]+)(?: z_compensation=([-\d.]+))?$')
CAN_BRK = re.compile(r'\] probe_z is ([-\d.]+), can_brk is (\w+)$')
BEST = re.compile(rf'\] pos_x = ([-\d.]+) ,pos_y = ([-\d.]+), min_idx: (\d+) bst_z\(bst_z\): ({FLOAT})$')
TILT = re.compile(r'\] Calculating bed tilt with: (.*)$')
RETRIES = re.compile(r'\] Retries: (\d+/\d+) Probed points range: ([-\d.]+) tolerance: (\S+)$')
ADJUST = re.compile(r'\] stepper_z_adjustment:(\S+) stepper_z1_adjustment:(\S+)$')
ADJUSTING = re.compile(r'\] Making the following Z adjustments:$')  # continued by `stepper_z = <mm>` lines
MESH = re.compile(r'\] Mesh Leveling Probed Z positions:$')  # continued by its rows
SAVED = re.compile(r'\[configfile:set:\d+\] save_config: set \[bed_mesh default\] points = $')  # continued by rows
MESH_TIME = re.compile(r'\] \[G29_TIME\] ?Execution time: ([\d.]+) seconds')
RECORD = re.compile(rf'\[toolhead:record_z_pos:\d+\] record_z_pos:({FLOAT})$')
# z_tilt's fit (z_tilt.py:225, mathutil.coordinate_descent): its two probe points both lie on y 175, so the plane's y
# slope and height trade off freely and differ run to run; ADJUST is its result
ILL_CONDITIONED = re.compile(r'\] Calculated bed tilt parameters: |\[mathutil:coordinate_descent:\d+\] ')
TAKEN = {'probe at': PROBE_AT, 'probe_z/can_brk': CAN_BRK, 'bst_z': BEST, 'z_tilt probed points': TILT,
         'z_tilt retries': RETRIES, 'z_tilt adjustments': ADJUST, 'z_tilt adjusting': ADJUSTING, 'mesh output': MESH,
         'saved mesh points': SAVED, 'G29_TIME': MESH_TIME, 'record_z_pos': RECORD,
         'z_tilt fit, ill-conditioned': ILL_CONDITIONED}
# the snapshot's probe-derived heights: the mesh, and the Z the mesh's last lift commanded
SNAPSHOT_HEIGHTS = (('toolhead', 'position'), ('motion_report', 'live_position'))
SAVED_ROWS = re.compile(r'^(#\*# points =\n)((?:#\*# \t.*\n)+)', re.M)  # printer.cfg's saved mesh rows
BACKUP = re.compile(r'^printer-\d{8}_\d{6}\.cfg$')  # the config before a save (configfile.py:529-536)


def entries(run):
    """klippy.log as [first line, continuation lines]."""
    out = []
    for line in (run / 'klippy.log').read_text(errors='replace').split('\n'):
        if ENTRY.match(line) or not out:
            out.append([line, []])
        else:
            out[-1][1].append(line)
    return out


def found(log, pattern):
    return [(m, rest) for first, rest in log if (m := pattern.search(first))]


def numbers(lines):
    """The floats in some lines: a point or an exponent marks one, so stepper_z1's 1 is not."""
    return [float(v) for line in lines for v in re.findall(r'-?\d+(?:\.\d+(?:e[-+]?\d+)?|e[-+]?\d+)', line)]


def xy_oids(run):
    cfg = flow.printer_cfg(run)
    pins = {flow.option(cfg, axis, 'step_pin') for axis in ('stepper_x', 'stepper_y')}
    config = '\n'.join(flow.config_lines(run, 'mcu.txt'))
    return {o for o, pin in re.findall(r'^config_stepper oid=(\d+) step_pin=(\w+)', config, re.M) if pin in pins}


def after_first_probe(lines):
    return lines[next((i for i, line in enumerate(lines) if line.startswith('start_prtouch_step')), len(lines)):]


def without_taken(src, dst):
    """src's klippy.log written as dst's without the probe-derived entries (TAKEN); dst may be src."""
    kept = [[first, *rest] for first, rest in entries(src) if not any(p.search(first) for p in TAKEN.values())]
    (dst / 'klippy.log').write_text('\n'.join(line for entry in kept for line in entry))


def without_values(run, dst):
    """A copy of the run without klippy.log's probe-derived entries and the snapshot's probe-derived heights. Renode's
    FIFOs and the PTY links are not copied."""
    for path in run.rglob('*'):
        if path.is_file() and not path.is_symlink():
            target = dst / path.relative_to(run)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(path.read_bytes())
    without_taken(run, dst)
    status = json.loads((run / 'status-2-disconnect.json').read_text())
    for key in ('mesh_matrix', 'probed_matrix', 'profiles'):
        status['bed_mesh'][key] = None
    status['configfile']['save_config_pending_items'].pop('bed_mesh default', None)
    for section, key in SNAPSHOT_HEIGHTS:
        status[section][key][2] = None
    status['print_stats']['z_pos'] = None
    (dst / 'status-2-disconnect.json').write_text(json.dumps(status, indent=1))


def before(run, dst):
    """Stage 1's copy for diff.py: without_values, and without X's and Y's stepping on mcu after the first probe."""
    without_values(run, dst)
    lines = (run / 'mcu.txt').read_text(errors='replace').split('\n')
    start, xy = len(lines) - len(after_first_probe(lines)), xy_oids(run)
    (dst / 'mcu.txt').write_text('\n'.join(lines[:start] + [line for line in lines[start:] if not (
        line.split(' ', 1)[0] in ('queue_step', 'set_next_step_dir') and flow.oid(line) in xy)]))


def before_log(run, dst):
    """Stage 2's copy for g5_diff.py: without_values, without the heaters' PWM commands and thermistor readings
    (heating.mask) and without the snapshot's heater temperatures. X's and Y's stepping stays for g5_diff.py's D2."""
    without_values(run, dst)
    heating.mask(run, dst)
    path = dst / 'status-2-disconnect.json'
    status = json.loads(path.read_text())
    for heater in heating.HEATERS:
        status[heater]['temperature'] = None
    path.write_text(json.dumps(status, indent=1))


def relative(name, xa, xb):
    """Probed heights against their run's mean within RELATIVE_TOL, the means within MEAN_TOL."""
    if len(xa) != len(xb) or not xa:
        return [(f'{name}: {len(xa)} against {len(xb)} values', False)]
    ma, mb = statistics.fmean(xa), statistics.fmean(xb)
    worst = max(abs((x - ma) - (y - mb)) for x, y in zip(xa, xb))
    return [(f'{name}: {len(xa)} values, each against its run\'s mean at most {worst / STEP:.2f} steps apart (within '
             f'{RELATIVE_TOL / STEP:g}), the means {abs(ma - mb) / STEP:.2f} (within {MEAN_TOL / STEP:g})',
             worst <= RELATIVE_TOL and abs(ma - mb) <= MEAN_TOL)]


def within(name, xa, xb, tolerance):
    worst = max((abs(x - y) for x, y in zip(xa, xb)), default=0)
    return [(f'{name}: {len(xa)} against {len(xb)} values, at most {worst:.6f} apart (within {tolerance:g})',
             len(xa) == len(xb) and worst <= tolerance)]


def records(xa, xb):
    """record_z_pos in order, each pair within SINGLE_TOL; a line in one run only passes when its commanded Z lies
    within SINGLE_TOL of RECORD_STEP from that run's last record, where the other run's stayed under the step."""
    i = j = 0
    last_a = last_b = None
    while i < len(xa) or j < len(xb):
        if i < len(xa) and j < len(xb) and abs(xa[i] - xb[j]) <= SINGLE_TOL:
            last_a, last_b, i, j = xa[i], xb[j], i + 1, j + 1
        elif i < len(xa) and last_a is not None and abs(abs(xa[i] - last_a) - RECORD_STEP) <= SINGLE_TOL:
            last_a, i = xa[i], i + 1
        elif j < len(xb) and last_b is not None and abs(abs(xb[j] - last_b) - RECORD_STEP) <= SINGLE_TOL:
            last_b, j = xb[j], j + 1
        else:
            return [(f'record_z_pos: {len(xa)} against {len(xb)} lines, apart at line {i} against {j}', False)]
    return [(f'record_z_pos: {len(xa)} against {len(xb)} lines, alike or at the {RECORD_STEP} mm step', True)]


def phases(log):
    """Each mesh point's phases in klippy ms."""
    out = {'probe': [], 'processing': [], 'lift': [], 'xy': []}
    at = {}
    for first, _ in log:
        if not (m := STAMP.match(first)):
            continue
        t = datetime.strptime(m[1], '%Y-%m-%d %H:%M:%S,%f').replace(tzinfo=timezone.utc).timestamp() * 1000
        if PREPARE.search(first):
            if 'bst_z' in at:
                out['xy'].append(t - at.pop('bst_z'))
            at['prepare'] = t
        elif PRES_BEST.search(first):
            at['best'] = t
        elif CAN_BRK.search(first) and {'prepare', 'best'} <= at.keys():
            prepare, best = at.pop('prepare'), at.pop('best')
            out['probe'].append(best - prepare)
            out['processing'].append(t - best)
            at['probe_z'] = t
        elif BEST.search(first) and 'probe_z' in at:
            out['lift'].append(t - at.pop('probe_z'))
            at['bst_z'] = t
    return out


def mesh_time(run, log, phases_by_key, ceilings):
    """G29_TIME's total and each phase's per-point median against the bands of the run's mcu link and r."""
    try:
        rate = link.link(run)[0]
    except link.Unknown as e:
        return [(f'{run.name}: no G29_TIME bands for its mcu link: {e}', False)]
    key = rate, link.ratio(run)
    if key not in ceilings or key not in phases_by_key:
        return [(f'{run.name}: no G29_TIME bands for {link.at(key)} (bands for: {link.held(ceilings)})', False)]
    ceiling, bands = ceilings[key], phases_by_key[key]
    total = max((float(m[1]) for m, _ in found(log, MESH_TIME)), default=float('nan'))
    checks = [(f'{run.name}: G29_TIME total {total:g} s, at most {ceiling:.3f} ({rate} Bd)', total <= ceiling)]
    for phase, values in phases(log).items():
        stock = bands[phase]
        spread = max(max(stock) - min(stock), PHASE_FLOOR)
        low, high = min(stock) - spread, max(stock) + spread
        median = statistics.median(values) if values else float('nan')
        checks.append((f'{run.name}: G29 {phase} per point, median {median:g} ms of {len(values)} '
                       f'(within {low}-{high})', low <= median <= high))
    return checks


def log_checks(a, b, phases_by_link, ceilings):
    la, lb = entries(a), entries(b)
    checks = [(f'{name}: {len(found(la, p))} against {len(found(lb, p))} lines', len(found(la, p)) == len(found(lb, p)))
              for name, p in TAKEN.items() if p is not RECORD]
    pa, pb = found(la, PROBE_AT), found(lb, PROBE_AT)
    checks.append(('probe at: the same points and fields', [(m[1], m[2], m[4] is None) for m, _ in pa]
                   == [(m[1], m[2], m[4] is None) for m, _ in pb]))
    checks += relative('probe at z', [float(m[3]) for m, _ in pa], [float(m[3]) for m, _ in pb])
    checks += relative('probe at z_compensation', [float(m[4]) for m, _ in pa if m[4]],
                       [float(m[4]) for m, _ in pb if m[4]])
    ca, cb = found(la, CAN_BRK), found(lb, CAN_BRK)
    checks.append(('can_brk: the same sequence', [m[2] for m, _ in ca] == [m[2] for m, _ in cb]))
    checks += relative('probe_z', [float(m[1]) for m, _ in ca], [float(m[1]) for m, _ in cb])
    ba, bb = found(la, BEST), found(lb, BEST)
    checks.append(('bst_z: the same points and min_idx', [m.group(1, 2, 3) for m, _ in ba]
                   == [m.group(1, 2, 3) for m, _ in bb]))
    checks += relative('bst_z', [float(m[4]) for m, _ in ba], [float(m[4]) for m, _ in bb])
    for name, pattern in (('mesh output', MESH), ('saved mesh points', SAVED)):
        checks += relative(name, *(numbers(line for _, rest in found(log, pattern) for line in rest) for log in (la, lb)))
    ta, tb = (numbers([m[1] for m, _ in found(log, TILT)]) for log in (la, lb))
    checks += within('z_tilt probed x and y', ta[0::3] + ta[1::3], tb[0::3] + tb[1::3], 1e-6)
    checks += within('z_tilt probed heights', ta[2::3], tb[2::3], TILT_TOL)
    da, db = ([float(v) for m, _ in found(log, ADJUST) for v in m.group(1, 2)]
              + numbers(line for _, rest in found(log, ADJUSTING) for line in rest) for log in (la, lb))
    checks += within('z_tilt adjustments', da, db, TILT_TOL)
    ra, rb = found(la, RETRIES), found(lb, RETRIES)
    checks.append(('z_tilt retries and tolerance alike', [m.group(1, 3) for m, _ in ra] == [m.group(1, 3) for m, _ in rb]))
    checks += within('z_tilt range', [float(m[2]) for m, _ in ra], [float(m[2]) for m, _ in rb], RANGE_TOL)
    checks += mesh_time(a, la, phases_by_link, ceilings) + mesh_time(b, lb, phases_by_link, ceilings)
    checks += records(*([float(m[1]) for m, _ in found(log, RECORD)] for log in (la, lb)))
    return checks


def status_checks(a, b):
    sa, sb = (json.loads((run / 'status-2-disconnect.json').read_text()) for run in (a, b))
    checks = []
    # a run shut down before its mesh was saved (x03_3) has no profile and no pending item: each a failure named, its
    # points none in the checks after
    for run, s in ((a, sa), (b, sb)):
        if 'default' not in s['bed_mesh']['profiles']:
            checks.append((f"{run.name}: no bed_mesh profile 'default' in the snapshot", False))
        if 'bed_mesh default' not in s['configfile']['save_config_pending_items']:
            checks.append((f"{run.name}: no pending item 'bed_mesh default' in the snapshot", False))
    for name, get in (('snapshot probed_matrix', lambda s: s['bed_mesh']['probed_matrix']),
                      ('snapshot mesh_matrix', lambda s: s['bed_mesh']['mesh_matrix']),
                      ('snapshot profile points',
                       lambda s: s['bed_mesh']['profiles'].get('default', {'points': []})['points'])):
        ga, gb = get(sa), get(sb)
        checks.append((f'{name}: shape alike', [len(row) for row in ga] == [len(row) for row in gb]))
        checks += relative(name, [v for row in ga for v in row], [v for row in gb for v in row])
    checks += relative('snapshot pending points', *(numbers([s['configfile']['save_config_pending_items'].get(
        'bed_mesh default', {'points': ''})['points']]) for s in (sa, sb)))
    for section, key in SNAPSHOT_HEIGHTS:
        checks += within(f'snapshot {section} {key} z', [sa[section][key][2]], [sb[section][key][2]], SINGLE_TOL)
    for run, s in ((a, sa), (b, sb)):
        recorded = [float(m[1]) for m, _ in found(entries(run), RECORD)]
        checks.append((f'{run.name}: print_stats z_pos is its last record_z_pos',
                       bool(recorded) and abs(s['print_stats']['z_pos'] - recorded[-1]) < 1e-6))
    return checks


def mcu_checks(a, b):
    """X's and Y's direction runs on mcu after the first probe: their steps and directions alike, each run's moving
    time within MOVING_TOL (filament_flow_diff.stepper_runs)."""
    xy = xy_oids(a)
    ra, rb = (flow.stepper_runs(after_first_probe(flow.after_config(run, 'mcu.txt', 'finalize_config')))
              for run in (a, b))
    checks = []
    for o in sorted(xy, key=int):
        xa, xb = ra.get(o, []), rb.get(o, [])
        alike = [x[:2] for x in xa] == [y[:2] for y in xb]
        worst = max((abs(x[2] - y[2]) for x, y in zip(xa, xb)), default=0)
        checks.append((f'mcu oid {o}: {len(xa)} against {len(xb)} direction runs after the first probe, steps alike '
                       f'{alike}, moving times at most {worst} ticks apart (within {MOVING_TOL})',
                       alike and worst <= MOVING_TOL))
    return checks


def heater_tolerance(a, b):
    """COLD_HEATER_TOL at the pair's mcu link and r, and how a check names it; None without one."""
    try:
        key = link.pair(a, b)
    except link.Unknown as e:
        return None, f'no tolerance: {e}'
    if key not in COLD_HEATER_TOL:
        return None, f'no tolerance for {link.at(key)}; COLD_HEATER_TOL has {link.held(COLD_HEATER_TOL)}'
    return COLD_HEATER_TOL[key], f'within {COLD_HEATER_TOL[key]}'


def heater_checks(a, b):
    """N3 as filament_flow_diff takes it: each heater's PWM updates after its MCU's config, by count, within
    heater_tolerance."""
    tolerance, bound = heater_tolerance(a, b)
    checks = []
    for heater in heating.HEATERS:
        mcu, pwm = heating.oids(a, heater, 'heater_pin', 'digital_out')
        counts = [sum(line.startswith('queue_digital_out ') and flow.oid(line) in pwm
                      for line in flow.after_config(run, f'{mcu}.txt', 'finalize_config')) for run in (a, b)]
        checks.append((f'N3 {heater} heater oids {sorted(pwm)}: {counts[0]} against {counts[1]} PWM updates ({bound})',
                       len(pwm) == 1 and tolerance is not None and abs(counts[0] - counts[1]) <= tolerance))
    return checks


def config_end(run):
    """config_end/ but the backups, printer.cfg without its saved mesh rows; and those rows' values."""
    files = {p.name: p.read_text(errors='replace') for p in (run / 'config_end').iterdir() if not BACKUP.match(p.name)}
    saved = files.get('printer.cfg', '')
    files['printer.cfg'] = SAVED_ROWS.sub(r'\1', saved)
    return files, numbers(row for m in SAVED_ROWS.finditer(saved) for row in m[2].splitlines())


def config_checks(a, b):
    """config_end/ as klippy left it: every file but the backups the same exactly, printer.cfg's saved mesh points by
    the relative rule; one CXSAVE_CONFIG and its one backup, the config before it."""
    (fa, pa), (fb, pb) = config_end(a), config_end(b)
    checks = [(f'config_end/ but the backups and the saved mesh points the same exactly ({sorted(fa)})', fa == fb)]
    checks += relative('config_end/printer.cfg saved mesh points', pa, pb)
    for run in (a, b):
        saves = len(re.findall(r"\] SAVE_CONFIG to '", (run / 'klippy.log').read_text(errors='replace')))
        backups = [p for p in (run / 'config_end').iterdir() if BACKUP.match(p.name)]
        checks.append((f'{run.name}: CXSAVE_CONFIG {saves} time(s), {len(backups)} backup(s), the config before it',
                       saves == len(backups) == 1
                       and backups[0].read_bytes() == (run / 'config/printer.cfg').read_bytes()))
    return checks


def main(a, b, cold):
    if cold:
        return flow.verdict(log_checks(a, b, COLD_PHASES, COLD_TIME_MAX) + status_checks(a, b) + heater_checks(a, b)
                            + config_checks(a, b))
    return flow.verdict(log_checks(a, b, STOCK_PHASES, MESH_TIME_MAX) + status_checks(a, b) + mcu_checks(a, b))


if __name__ == '__main__':
    if sys.argv[1] == '--before':
        before(Path(sys.argv[2]), Path(sys.argv[3]))
    elif sys.argv[1] == '--before-log':
        before_log(Path(sys.argv[2]), Path(sys.argv[3]))
    else:
        sys.exit(main(Path(sys.argv[-2]), Path(sys.argv[-1]), sys.argv[1] == '--cold'))
