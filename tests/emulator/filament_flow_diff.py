"""The filament change of two live runs of gcode/filament_gate.gcode, or of gcode/filament_change.gcode, compared by
structure, where diff.py's line-by-line comparison would compare host timing. filament_gate.sh runs diff.py on copies
cut at the same markers for everything before the window, and checks that the copies hold as much of each source diff.py
compares only up to the shorter run's end.

Two stock runs differ in what a host's timing moves. The rules for these, by the names the output uses:
- N1, requests that timers send to the box: each its own sequence, alike in order, its length and total within one;
- N2, wheel readings follow the moment the wheel is read: the flow's own within WHEEL_TOL, the timer's free;
- N3, temperatures are one heating curve sampled at another phase: setpoints alike, counts within HEATER_TOL and so on;
- N4, step timing: each stepper's runs of steps alike, a run's moving time within MOVING_TOL, dwell gaps left out;
- N5, the nozzle wipe starts up to 3 mm further by the clock (box_wrapper.py:2646, echoed as temp_pos): the X and Y
  reversals may move by each call's offset, to within a step.
Everything else in the window must be equal.

The window starts at content markers, never at times: klippy.log's first `webhooks:process_received` line (one per
API request); in the box frames, the send that klippy.log logs first after it, each send logged once and in order
(checked: exit 2 when the log and rs485.log disagree). It ends the same way where the input's flush starts
(FLUSH_START), in the record, klippy.log and the box frames, and --flush judges the flush. The MCU streams stay whole:
N3/N4/N5 judge the flush's motion with the window's, its runs of steps named apart.

usage: filament_flow_diff.py <run_a> <run_b>   (exit 1 when they differ or a keyed tolerance has no entry at the
                                                 pair's input, mcu link and r, 2 when a run's records do not line
                                                 up, the runs' inputs differ, one run's input alone has the flush, or
                                                 the runs' links or r differ)
       filament_flow_diff.py --before <run> <new_dir>   (the copy diff.py compares: everything before the window)
       filament_flow_diff.py --counts <copy_a> <copy_b>   (exit 1 when the copies differ in length)
       filament_flow_diff.py --flush <run_a> <run_b>   (exit 1 when the flushes differ or one stops short, 2 as above;
                                                         nothing printed for a pair without the flush)
"""
import json
import math
import re
import struct
import sys
from itertools import groupby
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import diff
import filament_live_check as check
import link

WINDOW = re.compile(r'\[webhooks:process_received:\d+\]')
SENT = re.compile(r'\] retries = \d+, cmd = (0x[1-4](?: 0x[0-9a-f]+)+)$')
DATA_SEND = re.compile(r'\[([^\]:]+:[^\]:]+):\d+\] data_send: (0x[1-4](?: 0x[0-9a-f]+)+)$')
BOXES = (0x01, 0x02, 0x03, 0x04)
# the box requests timers send, each its own sequence (N1): ONLINE_CHECK every 2 s (auto_addr), the heartbeat's
# GET_BOX_STATE and every tenth pass GET_REMAIN_LEN (box_wrapper.md, The heartbeat), and stats()'s MEASURING_WHEEL
# GET every 3 s (box_wrapper.decode.g5.md 4154-4162); the rest is the flow's own, in order
TIMERS = {('reactor:invoke', 0x0A): 'heartbeat GET_BOX_STATE', ('reactor:invoke', 0x03): 'heartbeat GET_REMAIN_LEN',
          ('statistics_ext:<listcomp>', 0x0E): 'stats MEASURING_WHEEL'}


# The input's last requests: LOAD_MATERIAL around the module's flush, which raises the limits for the wipes at Y 378 and
# restores them, without the part that skips the flush when the filament is out. Older runs send FILAMENT_RACK_FLUSH
# alone. The window ends where the first of them starts, and --flush judges from there.
FLUSH = 'FILAMENT_RACK_FLUSH'
FLUSH_START = ('LOAD_MATERIAL_HEATING', FLUSH)


def record_events(run):
    return [json.loads(line) for line in (run / 'userland/gcode.jsonl').read_text().splitlines()]


def scripts(events):
    """The script of each gcode/script request among these record events, in order: the run's input as sent."""
    return [e.get('params', {}).get('script') for e in events if e.get('method') == 'gcode/script']


def same_input(a, b):
    """Mismatch when the runs' records send different scripts where both sent one: different inputs, which no rule
    compares. A run that stopped short sent a prefix of its input."""
    sa, sb = (scripts(record_events(run)) for run in (a, b))
    n = next((i for i, (x, y) in enumerate(zip(sa, sb)) if x != y), None)
    if n is not None:
        raise Mismatch(f'different inputs: {a.name}\'s script request {n + 1} is {sa[n]!r}, {b.name}\'s {sb[n]!r}')


def flush_request(events):
    """The flush's first request (FLUSH_START) as (its index in the record, its index among the record's requests,
    each of which klippy.log logs once in order with a webhooks:process_received line), or None."""
    asked = [i for i, e in enumerate(events) if 'method' in e]
    return next(((i, n) for n, i in enumerate(asked) if events[i].get('params', {}).get('script') in FLUSH_START),
                None)


def flush_line(run, lines):
    """The index of the flush request's webhooks:process_received line in klippy.log's lines, len(lines) without the
    flush; Mismatch when klippy.log lacks it."""
    request = flush_request(record_events(run))
    if request is None:
        return len(lines)
    received = [i for i, line in enumerate(lines) if WINDOW.search(line)]
    if request[1] >= len(received):
        raise Mismatch(f'{run.name}: klippy.log logs {len(received)} webhooks:process_received lines, the record\'s '
                       f'flush starts at request {request[1] + 1}')
    return received[request[1]]


def reads_wheel(request):
    """A reply whose data starts with the wheel's reading, a big-endian float: MEASURING_WHEEL GET, and EXTRUDE_PROCESS
    stage 5 (data: slot, stage, extrude)."""
    return request[4] == 0x0E and request[5] == 0x01 or request[4] == 0x10 and request[6] == 0x05


class Mismatch(Exception):
    """A run's records do not line up: the comparison cannot be made."""


def pair_key(a, b):
    """The pair's input (the INPUTS name whose script either run's window sends, as stock_points takes it; None for
    another), mcu link and r (link.pair): the keyed tolerances' key. Mismatch when a run's link cannot be told or the
    runs' links or r differ."""
    try:
        pair = link.pair(a, b)
    except link.Unknown as e:
        raise Mismatch(str(e)) from None
    windows = [scripts(record_window(run)) for run in (a, b)]
    return next((name for name, script in INPUTS.items() if script in windows), None), *pair


def box_window(run, part='window', sends=None):
    """The box exchanges from the window's start to the flush's (part 'window'), or from the flush's start (part
    'flush'), or with sends=(first, end) those of klippy.log's box sends first to end - 1, the window's markers unused:
    (class, request bytes, reply state, reply data, wheel or None)."""
    pairs = check.exchanges(run, BOXES)
    # serial_485 logs data_send as it queues a request and sends from the queue in order, so callers pair with sends
    # first in, first out per request; a send with none waiting is a retry of the last one sent
    queued, last, logged, start, end = {}, {}, [], None, None
    lines = (run / 'klippy.log').read_text(errors='replace').splitlines()
    flush = flush_line(run, lines) if sends is None else None
    for i, line in enumerate(lines):
        if i == flush:
            end = len(logged)
        if sends is None and start is None and WINDOW.search(line):
            start = len(logged)
        elif sent := DATA_SEND.search(line):
            queued.setdefault(sent[2], []).append(sent[1])
        elif sent := SENT.search(line):
            if queued.get(sent[1]):
                last[sent[1]] = queued[sent[1]].pop(0)
            logged.append((sent[1], last.get(sent[1])))
    framed = [' '.join(hex(b) for b in request[1:-1]) for request, _ in pairs]
    if framed != [text for text, _ in logged]:
        raise Mismatch(f'{run.name}: klippy.log logs {len(logged)} sends to the boxes, rs485.log carries {len(framed)} '
                       'frames, not the same sequence')
    if sends is not None:
        start, end = sends
        if not 0 <= start <= end <= len(logged):
            raise Mismatch(f'{run.name}: box sends {start} to {end} asked, klippy.log logs {len(logged)}')
    elif start is None:
        raise Mismatch(f'{run.name}: no webhooks:process_received line, so no flow window')
    end = len(logged) if end is None else end
    out = []
    for (request, reply), (_, caller) in (zip(pairs[start:end], logged[start:end])
                                          if part == 'window' or sends is not None else zip(pairs[end:], logged[end:])):
        function = request[4]
        name = 'auto_addr' if request[3] == 0x00 else TIMERS.get((caller, function), 'flow')
        data = bytes(reply[5:-1]) if reply else None
        wheel = struct.unpack('>f', data[:4])[0] if data and reads_wheel(request) else None
        out.append((name, bytes(request[1:-1]), reply[3] if reply else None, data, wheel))
    return out


def after_config(run, name, end):
    """A decoded MCU stream's lines after its config: tx after finalize_config, rx after the config is_config=1
    reply."""
    lines = diff.read(run, name).splitlines()
    start = next((i for i, line in enumerate(lines) if line.startswith(end)), None)
    if start is None:
        raise Mismatch(f'{run.name}: no {end} line in {name}')
    return lines[start + 1:]


def oid(line):
    match = re.search(r'\boid=(\d+)', line)
    return match[1] if match else None


def config_lines(run, name):
    lines = diff.read(run, name).splitlines()
    return lines[:next((i for i, line in enumerate(lines) if line.startswith('finalize_config')), len(lines))]


def stepper_runs(lines):
    """Per stepper oid: its direction runs as [direction, steps, moving time in MCU ticks]. A run's moving time adds up
    each queue_step's span (count steps at an interval that grows by add after each step) less the interval before a
    first step that comes after a dwell (diff.py's DWELL_TICKS): such a gap is host-timed (N4)."""
    runs, direction = {}, {}
    for line in lines:
        name, fields = line.split(' ', 1)[0], dict(re.findall(r'(\w+)=(-?\d+)', line))
        if name == 'set_next_step_dir' and direction.get(fields['oid']) != fields['dir']:
            direction[fields['oid']] = fields['dir']
            runs.setdefault(fields['oid'], []).append([int(fields['dir']), 0, 0])
        elif name == 'queue_step':
            interval, count, add = int(fields['interval']), int(fields['count']), int(fields['add'])
            run = runs.setdefault(fields['oid'], [[None, 0, 0]])[-1]
            run[1] += count
            gap = interval if interval >= diff.DWELL_TICKS else 0
            run[2] += count * interval + add * count * (count - 1) // 2 - gap
    return runs


# Tolerances in mm: twice the largest spread between two valid runs of Creality's at r 0.07. One pair underlies them, so a
# failure on one alone calls for another such run, never for a wider tolerance. Those that a host's timing can move are
# keyed by input, mcu link and r (pair_key); without an entry the check fails.
WHEEL_TOL = {('stage 1', 30769, 0.07): 3.634}
# ticks: a run's moving time, the extruder's at most 13183 apart, its cause open; every other stepper's 0 apart, x's and
# y's outside their wipe runs (N5)
MOVING_TOL = {('nozzle_mcu.txt', 'PB5'): {('stage 1', 30769, 0.07): 26366}}
# ticks: x's and y's runs after the first moved reversal, which start at an absolute time the offset sets; stock's step
# output follows it, a tick at most between six stock runs (the zigzag at 21000000 flat, or at 21000001 and 20999999)
AFTER_WIPE_TOL = 2
# samples per analog_in oid: twice the spread of three valid stock runs, 964 to 968. The count runs from the first
# sample klippy schedules at config, host-timed, to the capture's end, and an mcu that starts a second earlier adds 3
# samples at the 0.3 s period. Kept as a bound, the values being free: an ADC that stops or doubles still fails
ADC_TOL = {('stage 1', 30769, 0.07): 8}
# PWM updates per heater: the extruder's 111 against 105; stock klippy's heaters.py drives them, not a reimplemented
# module, so they can differ only through the temperature curve's phase (N3)
HEATER_TOL = {('stage 1', 30769, 0.07): 12}
REPORT_TOL = {('stage 1', 30769, 0.07): 1}  # temperature reports, as N3 sets it (47 against 48)
TEMPERATURE = re.compile(r'^B:\S+ /(\S+) T0:\S+ /(\S+)$')
TEMP_POS = re.compile(r'^// temp_pos:(\S+)$')
# N5's stock points: the wiping call's temp_pos as printed (the second: the first is circle=False) and the reversals it
# moves, in six stock runs. Three of them ran under host load, which moves timing, not the planner's geometry
WIPING_CALL = 1
WIPE_STOCK_OFFSETS = (2.578101396560669, 2.7257373332977295, 1.546631097793579, 1.1494016647338867, 1.7853081226348877,
                      1.2316441535949707)
WIPE_STOCK_REVERSALS = {
    ('mcu.txt', 'PB8'): {14: (-19679, -19691, -19596, -19564, -19615, -19571),
                         15: (-18814, -18826, -18732, -18700, -18751, -18706),
                         16: (-19429, -19417, -19511, -19543, -19492, -19537),
                         17: (-18560, -18548, -18643, -18675, -18624, -18668),
                         18: (-19304, -19293, -19384, -19416, -19366, -19410)},
    ('mcu.txt', 'PB10'): {11: (-16938, -16926, -17021, -17053, -17002, -17047),
                          12: (-17029, -17017, -17111, -17143, -17092, -17137),
                          13: (-16160, -16148, -16243, -16275, -16224, -16268),
                          14: (-16891, -16879, -16973, -17005, -16954, -16999),
                          15: (-16548, -16560, -16466, -16434, -16485, -16440),
                          16: (-17279, -17291, -17196, -17164, -17215, -17171),
                          17: (-16414, -16426, -16332, -16300, -16351, -16306)}}
WIPE_FIT_TOL = 1.66  # steps from a stock line: twice the stocks' leave-one-out worst, 0.83 (x's reversal 18)
# the input the stock points were recorded on, from X 150 Y 150 and without the cutter's lever, as its window's script
# requests: a reversal's index and position count from the window's start, so on another input (the ones with the lever
# start at X 175 Y 200, stage 2 loads twice) they would name other motion
WIPE_STOCK_INPUT = ['SET_KINEMATIC_POSITION X=150 Y=150 Z=10', 'M109 S220', 'T1A', 'M109 S220', 'G91', 'G1 E120 F575',
                    'G1 E60 F300', 'G90', 'M400', 'BOX_CUT_MATERIAL', 'BOX_RETRUDE_MATERIAL', 'M400']
# The inputs whose runs set the keyed tables, by the script requests in their windows: a count and a moving time follow
# the input. 'stage 1' is the input without the lever, 'stage 1 lever' that of gcode/filament_gate.gcode, not recorded.
INPUTS = {'stage 1': WIPE_STOCK_INPUT,
          'stage 1 lever': ['SET_KINEMATIC_POSITION X=175 Y=200 Z=10', 'MOTOR_STALL_MODE DATA=2', *WIPE_STOCK_INPUT[1:]],
          'stage 2': ['SET_KINEMATIC_POSITION X=175 Y=200 Z=10', 'MOTOR_STALL_MODE DATA=2', 'M109 S250', 'T1A',
                      'M109 S250', 'G91', 'G1 E120 F575', 'G1 E60 F300', 'G90', 'M400', 'T1C', 'M109 S250', 'G91',
                      'G1 E120 F575', 'G1 E60 F300', 'G90', 'M400', 'BOX_CUT_MATERIAL', 'BOX_RETRUDE_MATERIAL', 'M400']}


def key_text(key, pair_text):
    """A table key as tolerance names it: its mcu link and r in pair_text's form (link.at or link.held), after its
    input where the key has one (this tool's, pair_key; shaper_diff's keys hold only the link and r)."""
    *inputs, rate, r = key
    return ' on '.join([*(i or 'an input without stocks' for i in inputs), pair_text((rate, r))])


def tolerance(table, key, name):
    """A keyed tolerance at a pair's key (key_text) and how a check names it: (value, 'within value'), or without an
    entry (None, the key and the keys the table has), which fails every check using it (within)."""
    if key not in table:
        held = ', '.join(key_text(k, lambda pair: link.held({pair: None})) for k in sorted(table)) or 'none'
        return None, f'no {name} for {key_text(key, link.at)}; {name} has {held}'
    return table[key], f'within {table[key]}'


def moving_tolerance(name, pin, key):
    """N4's tolerance for a stepper's moving time: its MOVING_TOL entry at key (tolerance), 0 for a stepper without
    one."""
    if (name, pin) in MOVING_TOL:
        return tolerance(MOVING_TOL[name, pin], key, f'MOVING_TOL {name} {pin}')
    return 0, 'within 0'


def within(bound, apart):
    """Whether apart lies within a tolerance (tolerance); never without its value."""
    return bound[0] is not None and apart <= bound[0]


def compare_counts(name, a, b, bound):
    return f'{name} {a} against {b} ({bound[1]})', within(bound, abs(a - b))


def runs(items):
    """The items as their runs of equal neighbours, [item, length] in order."""
    return [[item, len(list(group))] for item, group in groupby(items)]


def timer_check(name, sa, sb):
    """N1 for one timer class: its (request, reply state) sequence as runs, the runs alike in order, each run's length
    and the total within one. A timer polling every P puts floor((T2 - p) / P) - floor((T1 - p) / P) polls in a run
    from T1 to T2, less than one off (T2 - T1) / P for any phase p, so runs whose durations agree to well under P
    agree within one: auto_addr's answered polls before the CFS's busy stages number 35 in four stock runs and 36 in
    two. A run whose nozzle_mcu shuts down under host load (key353, "Stepper too far in past") ends its window early and
    is no basis."""
    ra, rb = runs(sa), runs(sb)
    alike = [r for r, _ in ra] == [r for r, _ in rb] and all(abs(x - y) <= 1 for (_, x), (_, y) in zip(ra, rb))
    return (f'N1 {name}: {len(sa)} against {len(sb)}, runs {[n for _, n in ra]} against {[n for _, n in rb]} alike in '
            f'request and state, each within one', alike and abs(len(sa) - len(sb)) <= 1)


def box_checks(a, b, key):
    """box_compare on the two runs' windows."""
    return box_compare(box_window(a), box_window(b), key)


def box_compare(wa, wb, key):
    """N1: each timer class its own sequence of request and reply state (timer_check); the flow's requests in order
    with their states and reply data. N2: the flow's wheel readings within WHEEL_TOL at key, from pair_key.
    A stats() GET's reading is a timer's sample of a moving wheel, so its value is not compared."""
    wheel = tolerance(WHEEL_TOL, key, 'WHEEL_TOL')
    checks = []
    for name in sorted({c for c, *_ in wa + wb} - {'flow'}):
        sa, sb = ([(r, s) for c, r, s, _, _ in w if c == name] for w in (wa, wb))
        checks.append(timer_check(name, sa, sb))
    fa, fb = ([(r, s, d[4:] if w is not None else d, w) for c, r, s, d, w in x if c == 'flow'] for x in (wa, wb))
    same = len(fa) == len(fb) and all(x[:3] == y[:3] for x, y in zip(fa, fb))
    checks.append((f'N1 flow: {len(fa)} against {len(fb)} requests, alike in order, state and reply data', same))
    readings = [(x[3], y[3]) for x, y in zip(fa, fb) if x[3] is not None and y[3] is not None]
    worst = max((abs(x - y) for x, y in readings), default=0.0)
    checks.append((f'N2 flow wheel: {len(readings)} readings, at most {worst:.3f} mm apart ({wheel[1]})',
                   len(fa) == len(fb) and within(wheel, worst)))
    return checks


def printer_cfg(run):
    return (run / 'config/printer.cfg').read_text()


def option(cfg, section, key):
    body = re.search(rf'^\[{re.escape(section)}\]\n(.*?)(?=^\[|\Z)', cfg, re.M | re.S)
    found = body and re.search(rf'^{key}\s*:\s*(\S+)', body[1], re.M)
    return found[1] if found else None


def record_window(run, whole=False):
    """The scripted client's events from the window's first script request to the flush's request, or with whole to
    the record's end."""
    events = record_events(run)
    start = next((i for i, e in enumerate(events) if e.get('method') == 'gcode/script'), None)
    if start is None:
        raise Mismatch(f'{run.name}: no gcode/script request in userland/gcode.jsonl')
    flush = flush_request(events)
    end = flush[0] if flush and not whole else len(events)
    return [{k: v for k, v in e.items() if k != 't'} for e in events[start:end]]


def record_checks(a, b, key):
    """record_compare on the two runs' windows and whole records."""
    return record_compare(record_window(a), record_window(b), record_window(a, whole=True),
                          record_window(b, whole=True), key)


def record_compare(ra, rb, wa, wb, key):
    """The window's requests, replies and output in order; temperature reports (N3) by their setpoints and count
    (REPORT_TOL at key, from pair_key), the nozzle_clean offsets (N5) by count. Returns the checks and each
    run's temp_pos values."""
    reported = tolerance(REPORT_TOL, key, 'REPORT_TOL')
    plain = [[e for e in r if not TEMPERATURE.match(e.get('output', '')) and not TEMP_POS.match(e.get('output', ''))]
             for r in (ra, rb)]
    reports = [[TEMPERATURE.match(e['output']).groups() for e in r if TEMPERATURE.match(e.get('output', ''))]
               for r in (ra, rb)]
    setpoints = [[s for i, s in enumerate(r) if i == 0 or r[i - 1] != s] for r in reports]
    # the flush's calls too: its motion stays in the MCU streams N5 judges (mcu_checks)
    offsets = [[float(TEMP_POS.match(e['output'])[1]) for e in r if TEMP_POS.match(e.get('output', ''))]
               for r in (wa, wb)]
    checks = [(f'record: {len(plain[0])} against {len(plain[1])} requests, replies and outputs alike in order',
               plain[0] == plain[1]),
              (f'N3 temperature setpoints {setpoints[0]} against {setpoints[1]}', setpoints[0] == setpoints[1]),
              compare_counts('N3 temperature reports', len(reports[0]), len(reports[1]), reported),
              (f'N5 nozzle_clean calls {len(offsets[0])} against {len(offsets[1])}',
               len(offsets[0]) == len(offsets[1]))]
    return checks, offsets


# a tool change to a box slot, and get_flushing_volume's line (BoxAction.get_flush_len, box_wrapper.py:2516-2524)
TOOL = re.compile(r'^T[1-4][A-D]$')
VOLUME = re.compile(r'^// flush_volume: -?\d+, nozzle_volume: -?\d+$')


def colour_route(run):
    """Each tool change after the first in the run's record as [script, whether its output has get_flushing_volume's
    line]: C9's third route (MultiColorMeterialBoxWrapper.get_flush_len, box_wrapper.py:3780), which outside a print
    takes the colour the change before saved (:3852). The first change finds none and takes Tn_extrude (:3783-3785)."""
    changes, current = [], None
    for e in record_events(run):
        if 'method' in e:
            current = [e.get('params', {}).get('script'), False]
            changes += [current] if TOOL.match(current[0] or '') else []
        elif current and VOLUME.match(e.get('output', '')):
            current[1] = True
    return changes[1:]


def route_checks(a, b):
    """C9's third route, for an input with more than one tool change: every later change in both runs reaches
    get_flushing_volume. Its lines' values are the record check's."""
    routes = [colour_route(run) for run in (a, b)]
    if not routes[0] and not routes[1]:
        return []
    return [(f'C9 colour route: the changes after the first reach get_flushing_volume: {a.name} {routes[0]}, '
             f'{b.name} {routes[1]}', len(routes[0]) == len(routes[1]) and all(ok for r in routes for _, ok in r))]


def reversals(runs):
    """The stepper's position, in steps, at the end of each direction run."""
    position, out = 0, []
    for direction, steps, _ in runs:
        position += steps if direction == 1 else -steps
        out.append(position)
    return out


def fan0_en(cfg):
    """fan0_en's (mcu, pin) in printer.cfg, or None."""
    body = re.search(r'^\[output_pin fan0_en\]\n(.*?)(?=^\[|\Z)', cfg, re.M | re.S)
    found = body and re.search(r'^pin\s*:\s*(?:(\w+):\s*)?!?(\w+)', body[1], re.M)
    return (found[1] or 'mcu', found[2]) if found else None


def flush_marks(lines, steppers, wiped, enable, cleans):
    """Per stepper oid, the line of its first step in the flush where content marks it (none without the flush): on
    the MCU with fan0_en, its steppers' first step after the last time fan0_en is switched on, by the flush's first
    command (M106 P0 S50, whose SET_PIN macro switches fan0_en on first, gcode_macro.cfg); x's and y's step starting
    the flush's first nozzle_clean, the (cleans + 1)-th last start after a dwell, since each of its cleans follows a
    chunk's extrusion and a 3 s blow and only LOAD_MATERIAL_END's move to the safe position comes after the last one.
    Only the gate's listing uses them."""
    if cleans is None:
        return {}
    marks = {}
    on = [i for i, line in enumerate(lines) if enable and line.startswith(f'queue_digital_out oid={enable} ')
          and ' on_ticks=0' not in line]
    for o, pin in steppers.items():
        steps = [i for i, line in enumerate(lines) if line.startswith(f'queue_step oid={o} ')]
        if pin in wiped:
            starts = [i for i in steps if int(re.search(r'interval=(\d+)', lines[i])[1]) >= diff.DWELL_TICKS]
            if cleans and len(starts) > cleans:
                marks[o] = starts[-cleans - 1]
        elif on:
            marks[o] = next((i for i in steps if i > on[-1]), None)
    return {o: i for o, i in marks.items() if i is not None}


def flush_runs(lines, marks):
    """Per oid in marks, the index of the direction run (stepper_runs) holding its marked step."""
    out, count, direction = {}, {}, {}
    for i, line in enumerate(lines if marks else []):
        o = oid(line)
        if o not in marks:
            continue
        if line.startswith('set_next_step_dir '):
            if direction.get(o) != (d := re.search(r'dir=(\d+)', line)[1]):
                direction[o], count[o] = d, count.get(o, 0) + 1
        elif line.startswith('queue_step '):
            count.setdefault(o, 1)
            if i == marks[o]:
                out[o] = count[o] - 1
    return out


def wipe_fits(name, pin, per_mm):
    """N5's reversals the stocks do not move by translation, those with a stock point more than a step from every line
    of slope ±per_mm: each with its least-squares line through the stock points, position against offset."""
    xs, fits = [round(x, 2) for x in WIPE_STOCK_OFFSETS], {}  # the wipe moves by them rounded (mcu_checks)
    mx = sum(xs) / len(xs)
    for i, ys in WIPE_STOCK_REVERSALS.get((name, pin), {}).items():
        my = sum(ys) / len(ys)
        slope = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sum((x - mx) ** 2 for x in xs)
        rest = [y - (per_mm if slope > 0 else -per_mm) * x for x, y in zip(xs, ys)]
        if max(rest) - min(rest) > 2:
            fits[i] = (my - slope * mx, slope)
    return fits


def wipe_checks(name, pa, pb, shifts, fits, wiping):
    """N5: nozzle_clean shifts its wipe circles by reactor.monotonic() % 3 mm (box_wrapper.py:2646), so a reversal on
    x or y may differ between the runs by its call's offset difference in steps, either sign, to within one step: the
    step a shifted extreme falls on depends on its fraction (the pair's second call: 50 + 1 for 50.9). The moved
    reversals must split, in order, into one block per call, each reversal fitting its call's shift; every other
    reversal is equal. A call may take none: one that does not wipe (circle=False) shifts nothing, and one that should
    wipe but does not loses its circles' reversals, which the equal count catches. Taking all a call fits before the
    next is then exact: a later start leaves the later calls a suffix of what they could take.
    A reversal the stocks do not move by translation (fits, today x's 18: input shaping rounds the corner after the
    right circle by an amount that follows the offset) is left out of the split; each run's position there must lie
    within WIPE_FIT_TOL of the stock line at its wiping call's offset."""
    moved = [y - x for i, (x, y) in enumerate(zip(pa, pb)) if y != x and i not in fits]
    taken = 0
    for shift in shifts:
        while taken < len(moved) and abs(abs(moved[taken]) - abs(shift)) < 1:
            taken += 1
    checks = [(f'N5 {name}: reversals moved by {moved} steps against the calls\' offsets '
               f'{[round(s, 1) for s in shifts]}', len(pa) == len(pb) and taken == len(moved))]
    for i, (base, slope) in sorted(fits.items()):
        off = [p[i] - (base + slope * o) if i < len(p) else math.inf for p, o in zip((pa, pb), wiping)]
        checks.append((f'N5 {name} reversal {i}: off the stocks\' line ({slope:.2f} steps/mm) by {off[0]:+.2f} and '
                       f'{off[1]:+.2f} steps (within {WIPE_FIT_TOL})', all(abs(d) <= WIPE_FIT_TOL for d in off)))
    return checks


def stock_points(a, b):
    """Whether N5's stock lines hold for the pair: they do only on the input they were recorded on, and the pair's
    inputs agree (same_input), so the run that sent more of it decides."""
    return WIPE_STOCK_INPUT in (scripts(record_window(run)) for run in (a, b))


def mcu_checks(a, b, offsets, key, cleans=(None, None)):
    """Each MCU stream after its config, per oid: steppers by their direction runs (N4, N5), heater PWM (N3) and ADC
    samples by count, pollers as diff.py takes them, every other command and reply in order per oid; the keyed
    tolerances at key, from pair_key. cleans, each run's count of the flush's nozzle_clean calls (None
    without the flush), names the flush's runs apart (flush_marks)."""
    adc, heater = tolerance(ADC_TOL, key, 'ADC_TOL'), tolerance(HEATER_TOL, key, 'HEATER_TOL')
    cfg = printer_cfg(a)
    stock_input = stock_points(a, b)
    enable = fan0_en(cfg)
    heaters = {tuple(pin.split(':')) if ':' in pin else ('mcu', pin)
               for pin in re.findall(r'^heater_pin\s*:\s*(\S+)', cfg, re.M)}
    wiped = {option(cfg, axis, 'step_pin') for axis in ('stepper_x', 'stepper_y')}
    per_mm = {pin: 200 * int(option(cfg, axis, 'microsteps')) / float(option(cfg, axis, 'rotation_distance'))
              for axis in ('stepper_x', 'stepper_y') if (pin := option(cfg, axis, 'step_pin'))}
    checks = []
    for mcu in ('mcu', 'nozzle_mcu'):
        config = '\n'.join(config_lines(a, f'{mcu}.txt'))
        steppers = dict(re.findall(r'^config_stepper oid=(\d+) step_pin=(\w+)', config, re.M))
        outputs = re.findall(r'^config_digital_out oid=(\d+) pin=(\w+)', config, re.M)
        heated = {o for o, pin in outputs if (mcu, pin) in heaters}
        for name, end in ((f'{mcu}.txt', 'finalize_config'), (f'{mcu}.rx.txt', 'config is_config=1')):
            la, lb = (after_config(run, name, end) for run in (a, b))
            if name.endswith('.rx.txt'):
                for o in sorted({oid(line) for line in la + lb if line.startswith('analog_in_state ')}, key=int):
                    checks.append(compare_counts(f'N3 {name} analog_in oid {o} samples', *(
                        sum(line.startswith('analog_in_state ') and oid(line) == o for line in lines)
                        for lines in (la, lb)), adc))
            else:
                ra, rb = stepper_runs(la), stepper_runs(lb)
                en = next((o for o, pin in outputs if (mcu, pin) == enable), None)
                begun = [flush_runs(lines, flush_marks(lines, steppers, wiped, en, n))
                         for lines, n in ((la, cleans[0]), (lb, cleans[1]))]
                checks.append((f'{name} stepping oids {sorted(ra, key=int)} against {sorted(rb, key=int)}',
                               set(ra) == set(rb)))
                for o in sorted(set(ra) & set(rb), key=int):
                    pin, xa, xb, wipe, after = steppers[o], ra[o], rb[o], set(), len(ra[o])
                    if pin in wiped:
                        pa, pb = reversals(xa), reversals(xb)
                        # nozzle_clean writes the circle starts as G0 X%.2f from whole-mm positions
                        # (box_wrapper.py:2663, :2666): the wipe moves by temp_pos rounded to 0.01 mm
                        moves = [[round(o, 2) for o in calls] for calls in offsets]
                        shifts = [(y - x) * per_mm[pin] for x, y in zip(*moves)]
                        wiping = [calls[WIPING_CALL] if len(calls) > WIPING_CALL else math.nan for calls in moves]
                        fits = wipe_fits(name, pin, per_mm[pin]) if stock_input else {}
                        checks += wipe_checks(f'{name} {pin}', pa, pb, shifts, fits, wiping)
                        # the runs that start or end at a moved reversal, and the run before each moved block, whose
                        # end junction the lookahead plans against the shifted approach: their times follow temp_pos
                        moved = [i for i, (x, y) in enumerate(zip(pa, pb)) if x != y]
                        wipe = {j for i in moved for j in range(max(i - 1, 0), i + 2)}
                        after = min(moved, default=after)
                    else:
                        checks.append((f'N4 {name} {pin}: {len(xa)} against {len(xb)} direction runs alike',
                                       [x[:2] for x in xa] == [y[:2] for y in xb]))
                    spread = [(i, i > after, abs(x[2] - y[2])) for i, (x, y) in enumerate(zip(xa, xb))
                              if x[:2] == y[:2] and i not in wipe]
                    worst = max((d for _, later, d in spread if not later), default=0)
                    moving = moving_tolerance(name, pin, key)
                    # the flush's runs named apart, so a failure is attributable; the figures and the verdict take all
                    flush = [runs.get(o) for runs in begun]
                    note = '' if flush == [None, None] else f'; the flush from run {flush[0]} against {flush[1]}' + (
                        f', its own at most {max((d for i, _, d in spread if i >= flush[0]), default=0)} ticks apart'
                        if flush[0] is not None and flush[0] == flush[1] else '')
                    if wipe:
                        late = max((d for _, later, d in spread if later), default=0)
                        checks.append((f'N4 {name} {pin}: {len(spread)} runs of equal steps, runs {sorted(wipe)} left '
                                       f'to N5, moving times at most {worst} ticks apart before the wipe '
                                       f'({moving[1]}) and {late} after it (within {AFTER_WIPE_TOL}){note}',
                                       within(moving, worst) and late <= AFTER_WIPE_TOL))
                    else:
                        checks.append((f'N4 {name} {pin}: {len(spread)} runs of equal steps, moving times at most '
                                       f'{worst} ticks apart ({moving[1]}){note}', within(moving, worst)))
                for o in sorted(heated, key=int):
                    checks.append(compare_counts(f'N3 {name} heater oid {o} PWM updates', *(
                        sum(line.startswith('queue_digital_out ') and oid(line) == o for line in lines)
                        for lines in (la, lb)), heater))
            sequences = [{} for _ in (la, lb)]
            pollers = [{} for _ in (la, lb)]
            for lines, seq, polls in zip((la, lb), sequences, pollers):
                for line in lines:
                    poller, command = diff.stream_poller(line), line.split(' ', 1)[0]
                    # compared above: N4/N5 the steppers' motion, N3 the heaters' PWM and the ADC samples
                    if poller == 'analog_in_state' or command in ('queue_step', 'set_next_step_dir') or (
                            command == 'queue_digital_out' and oid(line) in heated):
                        continue
                    if poller:
                        polls.setdefault(poller, set()).add(diff.live_line(line))
                    else:
                        seq.setdefault((line.split(' ', 1)[0], oid(line)), []).append(diff.live_line(line))
            differ = sorted(str(k) for k in set(sequences[0]) | set(sequences[1])
                            if sequences[0].get(k) != sequences[1].get(k))
            checks.append((f'{name}: every other command or reply alike in order per oid, differing {differ}',
                           not differ))
            shapes = sorted(p for p in set(pollers[0]) | set(pollers[1])
                            if p not in diff.REPORTED and pollers[0].get(p) != pollers[1].get(p))
            checks.append((f'{name}: pollers alike in their shapes, differing {shapes}', not shapes))
    return checks


# a wheel reading in klippy.log's protocol lines: N2 compares the flow's from the frames, a stats() GET's is free
WHEEL_LINES = [(re.compile(r'(\[get_measuring_wheel\] data_hex: )\S+(, data:)\S+'), r'\1<wheel>\2<wheel>'),
               (re.compile(r'(measuring_wheel = |\[measuring_wheel\]: )\S+$'), r'\1<wheel>'),
               (re.compile(r'(last_measuring_wheel = )\S+(, current_measuring_wheel = )\S+(, diff = )\S+'),
                r'\1<wheel>\2<wheel>\3<wheel>'),
               # a reply frame carrying a reading: MEASURING_WHEEL (0e) or stage 5 (10), 4 data bytes, then the CRC
               (re.compile(r'((?:params|msg): 0xf7 0x[0-9a-f]+ 0x7 0x[0-9a-f]+ 0x(?:e|10))(?: 0x[0-9a-f]+){5}$'),
                r'\1 <wheel>')]
OFFSET_LINE = (re.compile(r'(temp_pos:)\S+$'), r'\1<offset>')  # N5 compares the offsets


def log_window(run):
    """klippy.log from the window's start to the flush's, per caller: its lines in order, the N2 and N5 values
    masked. Left out, each compared elsewhere: diff.py's log pollers (reported); the filament rack's lines before the
    flush and auto_addr's (diff.py, whole run); the serial worker's box sends and the serial thread's box replies (the
    frames, N1/N2); stats()'s exchanges (N1)."""
    lines = diff.read(run, 'klippy.log').splitlines()
    start = next(i for i, line in enumerate(lines) if WINDOW.search(line))
    return log_groups(lines[start:flush_line(run, lines)], ('filament rack', 'auto_addr', 'box queue'))


def log_groups(lines, left_out):
    """The lines per caller, in order, the N2 and N5 values masked, without the left_out sources and log_window's
    other exclusions."""
    groups = {}
    for line in lines:
        caller = diff.CALLER.match(line)
        source = diff.line_source(line)
        if diff.log_poller(line) or source in left_out or (
                source == 'box' and diff.THREAD_LINE.match(line)) or (
                caller and caller[2].startswith('statistics_ext:<')):
            continue
        key = line
        for pattern, repl in WHEEL_LINES + [OFFSET_LINE]:
            key = pattern.sub(repl, key)
        key = diff.LIVE_LOG_TIMES.sub(lambda m: (m[1] or m[2] or m[3]) + '<t>', key)
        groups.setdefault(caller[2].rsplit(':', 1)[0] if caller else '', []).append(key)
    return groups


def log_checks(a, b):
    """log_compare on the two runs' windows."""
    return log_compare(log_window(a), log_window(b))


def log_compare(ga, gb):
    """The callers' lines (log_groups) alike in order per caller."""
    differ = sorted(c for c in set(ga) | set(gb) if ga.get(c) != gb.get(c))
    return [(f'klippy.log window: {sum(map(len, ga.values()))} against {sum(map(len, gb.values()))} lines in '
             f'{len(set(ga) | set(gb))} callers, alike in order per caller, differing {differ}', not differ)]


def status_checks(a, b):
    """The snapshots taken in the window (klippy's disconnect), temperatures masked (N3), and each slot's last wheel
    reading (N2): a stats() GET's, taken at rest after the unload, yet between -276.592 and -277.198 in four stock
    runs."""
    checks = []
    for name in sorted({p.name for run in (a, b) for p in run.glob('status-*.json')} - {'status-1-ready.json'}):
        sa, sb = (json.loads(diff.read(run, name, diff.LIVE_STATUS_MASKS, 9) or '{}') for run in (a, b))
        for status in (sa, sb):
            for fields in status.values():
                if isinstance(fields, dict) and 'temperature' in fields:
                    fields['temperature'] = '<N3>'
            for slot in status.get('box', {}).values():
                if isinstance(slot, dict) and 'measuring_wheel' in slot:
                    slot['measuring_wheel'] = '<N2>'
        checks.append((f'{name}: alike but for temperatures and wheel readings', sa == sb))
    return checks


def before(run, dst):
    """A copy of the run for diff.py and tests/emulator_runs/diff.py: everything before the window, and the filament
    rack's and auto_addr's records whole; the MCU streams up to their config's end."""
    dst.mkdir()
    (dst / 'userland').mkdir()
    for name in ('command.txt', 'exit_code', 'swaps.txt', 'status-1-ready.json', 'mcu.tx', 'extruder.rx',
                 'rpi.txt', 'rpi.rx.txt', *(p.name for p in run.glob('*.collisions'))):
        if (run / name).exists():
            (dst / name).write_bytes((run / name).read_bytes())
    for mcu in ('mcu', 'nozzle_mcu'):
        for name, end in ((f'{mcu}.txt', 'finalize_config'), (f'{mcu}.rx.txt', 'config is_config=1')):
            lines = (run / name).read_text(errors='replace').split('\n')
            cut = next(i for i, line in enumerate(lines) if line.startswith(end)) + 1
            (dst / name).write_text('\n'.join(lines[:cut]) + '\n')
    lines = (run / 'klippy.log').read_text(errors='replace').split('\n')
    start, flush = next(i for i, line in enumerate(lines) if WINDOW.search(line)), flush_line(run, lines)
    kept = lines[:start] + [line for i, line in enumerate(lines[start:], start) if (source := diff.line_source(line))
                            == 'auto_addr' or source == 'filament rack' and i < flush]
    (dst / 'klippy.log').write_text('\n'.join(kept))
    pairs, sends = check.exchanges(run, BOXES), 0
    for line in lines[:start]:
        sends += bool(SENT.search(line))
    for name, kept_box in (('rs485.bin', sum(q[3] != 0x00 for q, _ in pairs[:sends])),
                           ('rs485.rx', sum(q[3] != 0x00 and r is not None for q, r in pairs[:sends]))):
        out, box = [], 0
        for frame in diff.frames((run / name).read_bytes()):
            if diff.frame_source(frame) == 'box':
                box += 1
                if box > kept_box:
                    continue
            out.append(frame)
        (dst / name).write_bytes(b''.join(out))
    events = (run / 'userland/gcode.jsonl').read_text().splitlines()
    first = next(i for i, e in enumerate(events) if json.loads(e).get('method') == 'gcode/script')
    (dst / 'userland/gcode.jsonl').write_text(''.join(e + '\n' for e in events[:first]))


def copy_counts(run, scaled):
    """How much of a --before copy diff.py compares up to the common cut, split as diff.py splits it: per MCU stream
    its lines, per klippy.log source its main-thread entries, per bus record and source its bytes; pollers left out,
    as diff.py takes them by shape."""
    out = {}
    for name in diff.LIVE_STREAMS:
        lines = [diff.live_line(line) for line in diff.read(run, name).splitlines()]
        if name in diff.PROBE_WINDOWS:
            lines = diff.probe_windows(lines, *diff.PROBE_WINDOWS[name])[0]
        out[name] = sum(diff.stream_poller(line) is None for line in diff.config_marked(lines, scaled))
    main, _ = diff.log_entries(diff.read(run, 'klippy.log').splitlines(), lambda line: line, diff.THREAD_LINE.match)
    main = diff.log_config_marked(main, scaled)
    for _, line in main[:next((i for i, (_, line) in enumerate(main) if diff.INPUT_END.search(line)), len(main))]:
        if not (diff.PROBE_RESULT.search(line) or diff.SWITCH_LINE.search(line) or diff.log_poller(line)):
            name = f'klippy.log {diff.line_source(line)}'.strip()
            out[name] = out.get(name, 0) + 1
    parts = [''] + [part for part, _, _ in diff.SOURCES]
    for name in ('rs485.bin', 'rs485.rx'):
        for part in parts:
            out[f'{name} {part}'.strip()] = len(diff.bus_record(run, name, part))
    out['extruder.rx'] = len(diff.bus_record(run, 'extruder.rx'))
    return out


def count_checks(a, b):
    """Copies cut at the same content markers hold as much of every source in both runs, where diff.py would pass a
    shorter one."""
    scaled = diff.scaled_pair(a, b)
    ca, cb = copy_counts(a, scaled), copy_counts(b, scaled)
    return [(f'before the window, {name}: {ca.get(name, 0)} against {cb.get(name, 0)}', ca.get(name) == cb.get(name))
            for name in sorted(ca.keys() | cb.keys())]


# the flush's traces (filament_rack_wrapper.py:402-477 on the defaults): its chunks, the save closing a complete flush,
# and the line check_flush_temp_and_extrude logs once quickly_wait_heating has returned (box_wrapper.py:1087-1093)
HYS = re.compile(r'^// hys: flush_length: \S+, length_list: \[([^\]]*)\]')
SAVED = re.compile(r'\] save: color: ')
HEATED = re.compile(r'\] set target max temp$')


def flush_part(run):
    """The flush's own traces: its record events from the request on, klippy.log from its process_received line on
    (diff.read's masks), and its box exchanges."""
    events = record_events(run)
    lines = diff.read(run, 'klippy.log').splitlines()
    return events[flush_request(events)[0]:], lines[flush_line(run, lines):], box_window(run, 'flush')


def flush_cleans(run):
    """How many nozzle_clean calls the flush made: its temp_pos outputs."""
    events = record_events(run)
    return sum(bool(TEMP_POS.match(e.get('output', ''))) for e in events[flush_request(events)[0]:])


def flush_state(events, log):
    """'complete', or what stopped the flush short: each of its requests answered with a result, FILAMENT_RACK_FLUSH's
    among them, one hys line, a temp_pos per chunk and the save line."""
    ends = []  # [script, its end or None], one per request, an end belonging to the request before it
    for e in events:
        if 'method' in e:
            ends.append([e.get('params', {}).get('script'), None])
        elif ends and ends[-1][1] is None:
            ends[-1][1] = next(({k: e[k]} for k in ('result', 'error', 'timeout', 'closed') if k in e), None)
    end = next((end for script, end in ends if script == FLUSH), None)
    outputs = [e['output'] for e in events if 'output' in e]
    hys = [m[1] for o in outputs if (m := HYS.match(o))]
    chunks = len(hys[0].split(',')) if hys and hys[0] else 0
    calls = sum(bool(TEMP_POS.match(o)) for o in outputs)
    saved = any(SAVED.search(line) for line in log)
    if (ends and all(e and 'result' in e for _, e in ends) and FLUSH in (s for s, _ in ends) and len(hys) == 1
            and calls == chunks and saved):
        return 'complete'
    if end and 'timeout' in end and not any(HEATED.search(line) for line in log):
        # quickly_wait_heating has no timeout of its own (box_wrapper.py:2323-2332): the client's ends the request
        return (f'flush heating wait not met: no "set target max temp" line before the client\'s {end["timeout"]} s '
                f'timeout (client.py TIMEOUT, or the input\'s ;@timeout)')
    return (f'stopped short: {[(s, e) for s, e in ends]}, {len(hys)} hys lines, {calls} of {chunks} temp_pos, save '
            f'line {saved}')


def flush_checks(a, b):
    """The flush, from a pair whose inputs both have it: each run complete; its output alike exactly but for the
    temp_pos values (N5 takes them); its klippy.log lines per caller alike in order, the filament rack's included; no
    box request of the flow's own. Its motion is mcu_checks', with the window's."""
    (ea, la, xa), (eb, lb, xb) = flush_part(a), flush_part(b)
    states = [flush_state(ea, la), flush_state(eb, lb)]
    outs = [[TEMP_POS.sub('// temp_pos:<offset>', e['output']) for e in events if 'output' in e] for events in (ea, eb)]
    ga, gb = (log_groups(lines, ('auto_addr', 'box queue')) for lines in (la, lb))
    differ = sorted(c for c in set(ga) | set(gb) if ga.get(c) != gb.get(c))
    flow = [sum(name == 'flow' for name, *_ in x) for x in (xa, xb)]
    return [(f'flush: {a.name} {states[0]}; {b.name} {states[1]}', states == ['complete', 'complete']),
            (f'flush output: {len(outs[0])} against {len(outs[1])} lines alike exactly, temp_pos values aside',
             outs[0] == outs[1]),
            (f'flush klippy.log: {sum(map(len, ga.values()))} against {sum(map(len, gb.values()))} lines in '
             f'{len(set(ga) | set(gb))} callers, alike in order per caller, differing {differ}', not differ),
            (f'flush box: {flow[0]} against {flow[1]} requests of the flow\'s own, none expected', flow == [0, 0])]


def flushed(a, b):
    """Whether the pair's input has the flush; Mismatch when only one run's record carries it."""
    has = [flush_request(record_events(run)) is not None for run in (a, b)]
    if has[0] != has[1]:
        raise Mismatch(f'the flush ({" or ".join(FLUSH_START)}) in {(a if has[0] else b).name}\'s record only: '
                       'different inputs')
    return has[0]


def verdict(checks):
    for name, ok in checks:
        print(f'{"ok  " if ok else "FAIL"} {name}')
    return int(not all(ok for _, ok in checks))


def main(a, b):
    try:
        key = pair_key(a, b)
        cleans = [flush_cleans(run) for run in (a, b)] if flushed(a, b) else (None, None)
        same_input(a, b)
        record, offsets = record_checks(a, b, key)
        checks = (box_checks(a, b, key) + record + route_checks(a, b) + mcu_checks(a, b, offsets, key, cleans)
                  + log_checks(a, b) + status_checks(a, b))
    except Mismatch as error:
        print(f'cannot compare: {error}')
        return 2
    return verdict(checks)


def flush_main(a, b):
    """--flush: nothing printed for a pair without the flush, exit 2 when one run alone has it or the inputs differ
    (filament_gate.sh's exit 2 for both)."""
    try:
        has = flushed(a, b)
        same_input(a, b)
        if not has:
            return 0
        print('== the flush: tests/emulator/filament_flow_diff.py --flush')
        return verdict(flush_checks(a, b))
    except Mismatch as error:
        print(f'cannot compare: {error}')
        return 2


if __name__ == '__main__':
    if sys.argv[1] == '--before':
        before(Path(sys.argv[2]), Path(sys.argv[3]))
    elif sys.argv[1] == '--flush':
        sys.exit(flush_main(Path(sys.argv[2]), Path(sys.argv[3])))
    elif sys.argv[1] == '--counts':
        sys.exit(verdict(count_checks(Path(sys.argv[2]), Path(sys.argv[3]))))
    else:
        sys.exit(main(Path(sys.argv[1]), Path(sys.argv[2])))
