"""Two live homing runs of userland/gcode/g28.gcode, from cold (K2_BOOT_SENSORLESS), compared, stock against stock or
ours against stock. diff.py's line-by-line comparison meets host timing in four places; each is taken out of the copies
diff.py compares and judged here by its own rule:
- the X/Y homing race: racing_pair.py (halted positions and M114 X/Y within 2 steps, motor frames in order);
- the stall lines among the main MCU's buttons (stepper_x's and stepper_y's endstop pins, the race at each wall):
  the other buttons' states, stall bits dropped and repeats merged, alike in order;
- the x and y motion after homing (D2): each stepper's reversals from its last stepper_position on. klippy anchors a
  stepper's step grid at the homed position, so the homing race reaches every later position as a sub-step shift of that
  grid and a position may round a step apart. The shift k per stepper is the difference most reversals share, within the
  race's 2 steps and shared by at least half of them. It is not derived from the halts: that would redo klippy's homing
  arithmetic across the Y and the X homing (calc_position, set_position). A reversal within a step of k is unmoved; the
  rest, less k, go through filament_flow_diff.wipe_checks (N5: nozzle_clean's temp_pos translation), all but this
  input's fitted reversals (WIPE_FITS), checked here less the next reversal: N5's own fit check takes absolute
  positions, which carry k. k is whole and the grid shift sub-step, so a moved reversal less k may lie under 2 steps
  from its shift, not N5's 1: a valid pair failing N5 is checked for this first. Each run of equal steps in both runs
  keeps its moving time (N4, as filament_flow_diff takes it): within MOVING_TOL before the first moved reversal and
  AFTER_WIPE_TOL after it, the runs at a moved reversal and the run before each moved block left to N5;
- the wipe's PRES_CHECK: its sample stream (nozzle_mcu.rx.txt resault_prtouch_apax) follows how long the nozzle is
  on the wiper; each channel's PRES_CHECK_INFO min, max and dif within 2 x Noise (scenarios/probe_bed.resc: 30),
  avg and len not compared.
diff.py then compares the copies, its probe windows and za rule included, with temp_pos masked (N5 compares the
offsets) and trsync_start's report_clock masked (when the host starts a homing move).

The input ends after M114 with a tail: BOX_GET_FLUSH_LEN and a MOTOR_SYS_PARAM to the extruder board, each judged by its
own rule over its record outputs (flush_checks, extruder_checks). The copies leave out the tail's traces (cut_tail), so
the rules above stop at M114 whatever the tail's host-timed length (e's 8000 ms timeout is about 100 s of host time at r
0.08). Of what the rest of the machine does meanwhile, diff.py counts the pollers without comparing them and compares
each sequence only up to its common cut. A pair with no tail in either run needs none of this.

usage: g5_diff.py [--mask-caller] <run_a> <run_b>   (exit 1 when they differ; --mask-caller goes to diff.py, for a
.py swap against stock)
"""
import ast, collections, json, math, re, shutil, subprocess, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import filament_flow_diff as flow

TOL = 2
NOISE = 30
# ticks, each twice the largest spread over the fifteen pairs of six stock runs: stepper_x's runs at most a tick apart
# before the wipe and after it, stepper_y's 0 and 1
MOVING_TOL = 2
AFTER_WIPE_TOL = 2
AXES = ('stepper_x', 'stepper_y')
XY_LINE = r'^(?:queue_step|set_next_step_dir|reset_step_clock|stepper_get_position) oid=({})\b'
PRES_CHECK_INFO = re.compile(r'\[PRES_CHECK_INFO_CH(\d+)\]min=(-?\d+), max=(-?\d+), avg=-?\d+, dif=(-?\d+), len=\d+$')
TEMP_POS = re.compile(r'^// temp_pos:(\S+)$')
# the reversals the stocks do not move by translation, over the six stock runs, each as its position less the next
# reversal's, which cancels k: (base, slope) of its least-squares line in steps against the wiping call's offset in mm
WIPE_FITS = {'stepper_x': {11: (-2619.95, 78.218)}}
# steps from that line. Leaving out the lowest or the highest run extrapolates 1.19 or 0.77 mm past the rest, and temp_pos
# lies within 0.26 mm of the runs' span (0.26 to 2.74). A nonlinearity past the span is not covered: such a run prints its
# residual, and one over half the tolerance is reported before the verdict counts.
WIPE_FIT_TOL = 2.5
WIPE_FIT_SPAN = 2.74  # mm: the stocks' highest offset
FLUSH_CMD, EXTRUDER_CMD = 'BOX_GET_FLUSH_LEN ', 'MOTOR_SYS_PARAM EXTRUDER=1 '
# box_wrapper's cmd_get_flush_len and get_flush_len
FLUSH = ('// scv: ', '// tcv: ', '// flush_volume: ', '// flush_len: ')
# the tail's first klippy.log line: BOX_GET_FLUSH_LEN's first output, or stock's key61 or key60 for it (gcode.py:536,
# :273, :342); none of them comes before M114
TAIL_LOG = re.compile(r'\] (?:scv: |warning, the length of "SCV")'
                      r'|(?:Unknown|Internal error on) command:BOX_GET_FLUSH_LEN\b')
INPUT_END = re.compile(r'\[gcode:request_restart:\d+\] Exiting ')  # diff.py's
DATA_SEND = re.compile(r'''^// data_send:(b'(?:[^'\\]|\\.)*'|b"(?:[^"\\]|\\.)*") result:(.*)$''')


def layout(run):
    """Per axis its stepper oid and per mm steps, and the button oid with the stall pins' bit mask."""
    cfg, config = flow.printer_cfg(run), '\n'.join(flow.config_lines(run, 'mcu.txt'))
    steppers = {pin: o for o, pin in re.findall(r'^config_stepper oid=(\d+) step_pin=(\w+)', config, re.M)}
    axes = {axis: (steppers[flow.option(cfg, axis, 'step_pin')],
                   200 * int(flow.option(cfg, axis, 'microsteps')) / float(flow.option(cfg, axis, 'rotation_distance')))
            for axis in AXES}
    stall = {flow.option(cfg, axis, 'endstop_pin').lstrip('^!~') for axis in AXES}
    # buttons_add follows finalize_config
    buttons = [(o, int(pos)) for o, pos, pin in re.findall(r'^buttons_add oid=(\d+) pos=(\d+) pin=(\w+)',
                                                         (run / 'mcu.txt').read_text(errors='replace'), re.M)
               if pin in stall]
    return axes, buttons[0][0], sum(1 << pos for _, pos in buttons)


def copy(run, dst, axes, button):
    shutil.copytree(run, dst, ignore=shutil.ignore_patterns('*.renode.*', '*.pty'))
    xy = re.compile(XY_LINE.format('|'.join(o for o, _ in axes.values())))
    position = re.compile(rf'^stepper_position oid=({"|".join(o for o, _ in axes.values())}) ')
    edits = {'mcu.txt': lambda l: None if xy.match(l) else re.sub(r'report_clock=\d+', 'report_clock=<t>', l),
             'mcu.rx.txt': lambda l: None if position.match(l) or l.startswith(f'buttons_state oid={button} ') else l,
             'nozzle_mcu.rx.txt': lambda l: None if l.startswith('resault_prtouch_apax ') else l,
             'klippy.log': lambda l: flow.OFFSET_LINE[0].sub(flow.OFFSET_LINE[1], l)}
    for name, edit in edits.items():
        lines = (dst / name).read_text(errors='replace').split('\n')
        (dst / name).write_text('\n'.join(e for e in map(edit, lines) if e is not None))
    cut_tail(run, dst)


def requests(run):
    """The record's script requests in order, each as (script, the outputs until the next request)."""
    out = []
    for line in (run / 'userland/gcode.jsonl').read_text().splitlines():
        record = json.loads(line)
        if 'line' in record:
            out.append((record['params']['script'], []))
        elif 'output' in record and out:
            out[-1][1].append(record['output'])
    return out


def outputs(run, command):
    """The outputs of the record's request starting with `command`, or None if the record has none."""
    return next((o for script, o in requests(run) if script.startswith(command)), None)


def cut_tail(run, dst):
    """The copy without the tail's traces: klippy.log from the tail's first line to klippy's exit, nozzle_mcu.txt from
    the tail's transparent_send and nozzle_mcu.rx.txt from its transparent_response (each send has one), extruder.rx
    from the tail's frame. A run without the tail keeps its copy as it is."""
    log = (dst / 'klippy.log').read_text(errors='replace').split('\n')
    start = next((i for i, line in enumerate(log) if TAIL_LOG.search(line)), None)
    if start is not None:
        end = next((i for i in range(start, len(log)) if INPUT_END.search(log[i])), len(log))
        (dst / 'klippy.log').write_text('\n'.join(log[:start] + log[end:]))
    frame = next((m[1] for o in outputs(run, EXTRUDER_CMD) or [] if (m := DATA_SEND.match(o))), None)
    if frame is None:
        return
    tx = (dst / 'nozzle_mcu.txt').read_text(errors='replace').split('\n')
    at = next((i for i, line in enumerate(tx) if line.startswith('transparent_send ') and f' write={frame} ' in line),
              None)
    if at is None:
        return
    sends = sum(line.startswith('transparent_send ') for line in tx[:at])
    rx = (dst / 'nozzle_mcu.rx.txt').read_text(errors='replace').split('\n')
    replies = [i for i, line in enumerate(rx) if line.startswith('transparent_response ')]
    (dst / 'nozzle_mcu.txt').write_text('\n'.join(tx[:at]))
    (dst / 'nozzle_mcu.rx.txt').write_text('\n'.join(rx[:replies[sends]] if len(replies) > sends else rx))
    data = (dst / 'extruder.rx').read_bytes()
    found = data.rfind(ast.literal_eval(frame))
    (dst / 'extruder.rx').write_bytes(data[:found] if found >= 0 else data)


def flush_checks(outs):
    """BOX_GET_FLUSH_LEN's four lines, from a pair's (outputs a, outputs b): each run's in order, and alike exactly."""
    lines = [[o for o in out if o.startswith(FLUSH)] for out in outs]
    return [(f'flush: {len(lines[0])}/{len(lines[1])} of scv, tcv, flush_volume, flush_len, in order, the same exactly',
             all(len(run) == 4 and all(map(str.startswith, run, FLUSH)) for run in lines) and lines[0] == lines[1])]


def extruder_outcome(out):
    """MOTOR_SYS_PARAM to the extruder board: 'answered' (a set:... recv: line), 'timed out' (its transparent_send's
    read empty, motor_control_wrapper.py:699) or 'none'."""
    if any(o.startswith('// set:') for o in out):
        return 'answered'
    result = next((m[2] for o in out if (m := DATA_SEND.match(o))), None)
    return 'timed out' if result and "'read': b''" in result else 'none'


def extruder_checks(outs):
    """MOTOR_SYS_PARAM to the extruder board, from a pair's (outputs a, outputs b): the same outcome; send float_bytes
    alike; answered, set:... recv:... alike. The data_send line's result is not compared: it carries the reply's
    #sent_time and #receive_time."""
    outcome = [extruder_outcome(out) for out in outs]
    picked = [[o for o in out if o.startswith(('// send float_bytes:', '// set:'))] for out in outs]
    return [(f'extruder parameter: {outcome[0]}/{outcome[1]}, send float_bytes and set/recv the same exactly',
             outcome[0] == outcome[1] != 'none' and picked[0] == picked[1] and len(picked[0]) == 1 + (
                 outcome[0] == 'answered'))]


def tail_checks(a, b):
    """The tail's rules, for a pair where either run has it; none for a pair where neither has."""
    flush, extruder = [outputs(run, FLUSH_CMD) for run in (a, b)], [outputs(run, EXTRUDER_CMD) for run in (a, b)]
    if flush == [None, None] and extruder == [None, None]:
        return []
    return flush_checks([out or [] for out in flush]) + extruder_checks([out or [] for out in extruder])


def buttons(run, button, mask):
    """The button oid's states in order, the stall bits dropped and repeats merged."""
    out = []
    for state in re.findall(rf'^buttons_state oid={button} ack_count=\d+ state=(b.*)$',
                            (run / 'mcu.rx.txt').read_text(errors='replace'), re.M):
        for value in ast.literal_eval(state):
            if not out or out[-1] != value & ~mask:
                out.append(value & ~mask)
    return out


def after_homing(run, o):
    """The stepper's direction runs from its last stepper_position on (the last homing's halt), and its position at
    each run's end."""
    tx = (run / 'mcu.txt').read_text(errors='replace').splitlines()
    start = max(i for i, line in enumerate(tx) if line.startswith(f'stepper_get_position oid={o}'))
    base = int(re.findall(rf'^stepper_position oid={o} pos=(-?\d+)', (run / 'mcu.rx.txt').read_text(errors='replace'),
                          re.M)[-1])
    runs = flow.stepper_runs(tx[start + 1:]).get(o, [])
    return runs, [base + p for p in flow.reversals(runs)]


def offsets(run):
    """Each nozzle_clean call's temp_pos as its circles take it: box_wrapper.py:2663 and 2666 format the circles' starts
    with %.2f, which box.cfg puts at whole millimetres (clean_pos_left_x 160, clean_pos_right_x 170)."""
    return [round(float(m[1]), 2) for line in (run / 'userland/gcode.jsonl').read_text().splitlines()
            for m in [TEMP_POS.match(json.loads(line).get('output', ''))] if m]


def fit_checks(axis, pa, pb, wiping):
    """The fitted reversals, each run's against the stock line at its wiping offset, and for a run past WIPE_FIT_SPAN
    the note its residual makes by the verdict."""
    checks, notes = [], []
    for i, (base, slope) in sorted(WIPE_FITS.get(axis, {}).items()):
        off = [p[i] - p[i + 1] - (base + slope * o) if i + 1 < len(p) else math.inf for p, o in zip((pa, pb), wiping)]
        checks.append((f'N5 D2 {axis} reversal {i} less {i + 1}: off the stocks\' line ({slope:.3f} steps/mm) by '
                       f'{off[0]:+.2f} and {off[1]:+.2f} steps (within {WIPE_FIT_TOL})',
                       all(abs(d) <= WIPE_FIT_TOL for d in off)))
        notes += [f'run {name} offset {o:.2f} past the stocks\' {WIPE_FIT_SPAN}: {axis} reversal {i} off by {d:+.2f}'
                  + (f', over {WIPE_FIT_TOL / 2}: report it before this verdict counts' if abs(d) > WIPE_FIT_TOL / 2
                     else '') for name, o, d in zip('ab', wiping, off) if o > WIPE_FIT_SPAN]
    return checks, notes


def axis_checks(axis, per_mm, a, b, ta, tb):
    """D2 for one x/y stepper, given each run's (direction runs, reversals) after homing and its offsets: the
    frame shift k, the unmoved reversals within a step of it, the moved ones through N5 but for the fitted ones, and N4
    on the runs of equal steps."""
    (ra, pa), (rb, pb) = a, b
    near = collections.Counter(y - x for x, y in zip(pa, pb) if abs(y - x) <= TOL)
    k = near.most_common(1)[0][0] if near else 0
    unmoved = [abs(y - x - k) <= 1 for x, y in zip(pa, pb)]
    worst = max((abs(y - x - k) for (x, y), u in zip(zip(pa, pb), unmoved) if u), default=0)
    checks = [(f'D2 {axis}: {len(pa)} against {len(pb)} reversals after homing, frame shift k {k:+d} shared by '
               f'{near[k]} (at least half), {sum(unmoved)} unmoved within {worst} of it',
               len(pa) == len(pb) and 2 * near[k] >= len(pa) > 0)]
    moved = [i for i, u in enumerate(unmoved) if not u]
    wipe = {j for i in moved for j in range(max(i - 1, 0), i + 2)}
    spread = [(i > min(moved, default=len(ra)), abs(x[2] - y[2])) for i, (x, y) in enumerate(zip(ra, rb))
              if x[:2] == y[:2] and i not in wipe]
    early = max((d for later, d in spread if not later), default=0)
    late = max((d for later, d in spread if later), default=0)
    checks.append((f'N4 {axis}: {len(spread)} runs of equal steps, runs {sorted(wipe)} left to N5, moving times at '
                   f'most {early} ticks apart before the wipe (within {MOVING_TOL}) and {late} after it (within '
                   f'{AFTER_WIPE_TOL})', early <= MOVING_TOL and late <= AFTER_WIPE_TOL))
    fitted = WIPE_FITS.get(axis, {})
    shifted = [x if u or i in fitted else y - k for i, (x, y, u) in enumerate(zip(pa, pb, unmoved))] + pb[len(pa):]
    shifts = [(y - x) * per_mm for x, y in zip(ta, tb)]
    wiping = [calls[0] if calls else math.nan for calls in (ta, tb)]
    fits, notes = fit_checks(axis, pa, pb, wiping)
    return checks + flow.wipe_checks(f'D2 {axis}', pa, shifted, shifts, {}, wiping) + fits, notes


def motion_checks(a, b, axes):
    ta, tb = offsets(a), offsets(b)
    checks, notes = [(f'N5 nozzle_clean calls {len(ta)} against {len(tb)}', len(ta) == len(tb))], []
    for axis, (o, per_mm) in axes.items():
        more, noted = axis_checks(axis, per_mm, after_homing(a, o), after_homing(b, o), ta, tb)
        checks += more
        notes += noted
    return checks, notes


def pres_checks(a, b):
    info = [{m[1]: tuple(map(int, m.groups()[1:])) for m in map(PRES_CHECK_INFO.search,
            (run / 'klippy.log').read_text(errors='replace').splitlines()) if m} for run in (a, b)]
    checks = [(f'PRES_CHECK_INFO channels {sorted(info[0])} against {sorted(info[1])}', info[0].keys() == info[1].keys()
               and bool(info[0]))]
    for ch in sorted(info[0].keys() & info[1].keys()):
        off = [abs(x - y) for x, y in zip(info[0][ch], info[1][ch])]
        checks.append((f'PRES_CHECK_INFO CH{ch} min/max/dif {info[0][ch]} against {info[1][ch]}, at most {max(off)} '
                       f'apart (within {2 * NOISE})', max(off) <= 2 * NOISE))
    return checks


def main():
    args = sys.argv[1:]
    flags = args[:1] if args[:1] == ['--mask-caller'] else []
    a, b = map(Path, args[len(flags):])
    axes, button, mask = layout(a)
    racing = subprocess.run([sys.executable, Path(__file__).with_name('racing_pair.py'), a, b], capture_output=True,
                            text=True)
    checks = [(f'racing_pair: {racing.stdout.strip().splitlines()[-1]}', racing.returncode == 0)]
    ba, bb = buttons(a, button, mask), buttons(b, button, mask)
    checks.append((f'buttons oid {button}: {len(ba)} against {len(bb)} states, stall bits 0x{mask:02x} dropped, alike',
                   ba == bb))
    motion, notes = motion_checks(a, b, axes)
    checks += motion + pres_checks(a, b) + tail_checks(a, b)
    with tempfile.TemporaryDirectory() as tmp:
        for run, name in ((a, 'a'), (b, 'b')):
            copy(run, Path(tmp) / name, axes, button)
        compared = subprocess.run([sys.executable, Path(__file__).with_name('diff.py'), *flags, f'{tmp}/a', f'{tmp}/b'],
                                  capture_output=True, text=True)
    print(compared.stdout, end='')
    checks.append(('diff.py on the copies', compared.returncode == 0))
    for name, ok in checks:
        print(f'{"ok  " if ok else "FAIL"} {name}')
    print('; '.join(['FAIL' if not all(ok for _, ok in checks) else 'pass', *notes]))
    sys.exit(0 if all(ok for _, ok in checks) else 1)


if __name__ == '__main__':
    main()
