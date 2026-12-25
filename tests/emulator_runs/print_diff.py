"""A print: two live runs of print_run.sh (gcode/print_benchy.gcode, the Benchy cut on the seeded config) compared part
by part: the forced leveling, each tool change, the print's X/Y motion and ;@wait_print's outcome. E and Z after the
leveling are reported, not judged.

The parts' edges are content markers, never times. In klippy.log, in this order (print_check.py's constants): the forced
leveling's za lines, as many as its Z homings owe by their state lines (cold_g28_check.zdown_homings: homing.py:411-440,
z_align.py:53, 56, 63, 110; one here, the cold G28's, its G28 Z homing plainly) and as many in both runs, the regional
mesh's points line and its 'Region Levelling is over !!!', then the OK line of each cut, T0's, T3's and END_PRINT's
BOX_END, the first two each followed by a flush line.
The parts: leveling up to the mesh's end, T2 from there (its load cuts nothing), then T0, T3 and END_PRINT, each from
the cut that opens it. The record is cut where klippy.log is, at the output of the first respond_info klippy.log logs
from the edge on, counted by its text: the record also holds outputs klippy.log does not log, M114's for one, and those
go with the next shared output. The box frames are cut after the sends klippy.log logs before the edge
(filament_flow_diff.box_window checks they are rs485.log's frames).
The MCU streams have one edge, the leveling's last probing window. The forced leveling (BED_MESH_CALIBRATE_START_PRINT,
F008_CR0CN240319C13/gcode_macro.cfg:1053-1111) holds the print's only homings: it runs PRINT_PREPARED (:1098, prepare
1), and START_PRINT's G28 block (:508) runs only with prepare 0. Each stream holds as many windows (diff.probe_windows)
as klippy.log has probe_prepare lines, as in every cold leveling and cold G28 run so far.

The leveling is judged as a cold G29 is (leveling_cold_gate.sh): tests/emulator/diff.py and userland/diff.py on copies cut
at its end, g5_diff's checks on the runs. The copy holds every stream diff.py compares:
the MCU streams cut after the last window; rpi's whole (past its config only pollers, which diff.py takes as
aggregates); rs485's records up to the first box or motor frame sent after the leveling, and the extruder link's up to
the first transparent_send after the last window (rs485.log's klippy frames are klippy.log's box sends and the record's
motor data_send outputs, extruder.log's frames are nozzle_mcu.txt's transparent_sends, each in order, and the records
are those logs' bytes: checked); and the run's start (command.txt, exit_code, swaps.txt, status-1-ready.json, mcu.tx,
the collision records). diff.py compares each source only up to the shorter run's end, so a frame past a cut in one
copy alone is not compared. Then, in order: leveling_diff.without_taken (the probe-derived klippy.log entries),
heating.mask (the heaters' PWM and readings) and g5_diff.copy's edits. On the runs: racing_pair's halted positions and
motor frames, its (a) and (b) (its (c) compares the M114 after homing, here a print's end); g5_diff's buttons, motion
(D2 and N5 over the whole print: the cold G28's race shifts every later position by a sub-step, and each wipe starts at
a host-timed offset, klipper/modules/box_wrapper.py:2645-2647) and PRES_CHECK. Each tool change is judged on its part as
filament_flow_diff judges its window: N1 and N2 on its box sends, the record's checks on its events, and per caller its
klippy.log as diff.read gives it, less the API session's lines (diff.API_SESSION: ;@wait_print's polls, host-timed in
number). N2 and N3 take filament_flow_diff's keyed tables at input 'print' and the pair's mcu link and r (print_key),
never at that tool's own inputs (pair_key): a print's parts count other things than its window. N3's reports come only
from M109 and M190 waits, and the box waits for heat in quickly_wait_heating's reactor.pause poll after an M104, which
prints none (klipper/modules/box_wrapper.py:2323-2335); N2's wheel readings come from another slot's load after a retrude, with
the flush and a printing section in the part, where stage 1 loads slot A once. The tables hold no print entry until a
stock pair of prints sets one, so N2 and N3 fail until then. The ledger, printed first, counts what each step leaves out
of each copy, from its files before and after the step, and names the checks still open.

usage: print_diff.py [--mask-caller] <run_a> <run_b> <new_dir>   (writes the copies to <new_dir>/a and <new_dir>/b;
       --mask-caller goes to tests/emulator/diff.py, for a .py swap against stock; exit 1 when the runs differ or
       filament_flow_diff's tables have no print entry at the pair's mcu link and r, 2 when a run's markers or records
       do not line up or the runs' links or r differ, or a run's Z homings cannot be read)
Imported: print_check (CUT_OK, FLUSHES, REGIONAL), cold_g28_check.zdown_homings, cut_pos_diff.ZA, diff (PROBE_WINDOWS,
PROBE_PREPARE, probe_windows, API_SESSION, read), filament_flow_diff (box_window, box_compare, record_compare,
log_groups, log_compare, SENT, Mismatch, verdict, tolerance, WHEEL_TOL, REPORT_TOL, stepper_runs), heating (mask, oids),
link (pair, Unknown), leveling_diff.without_taken, g5_diff (layout, copy, buttons, motion_checks, pres_checks),
racing_pair (compare_positions, compare_frames, TOL).
"""
import ast, bisect, collections, itertools, json, re, subprocess, sys
from pathlib import Path
from cold_g28_check import zdown_homings
from cut_pos_diff import ZA
from print_check import CUT_OK, FLUSHES, REGIONAL

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'emulator'))
import diff
import filament_flow_diff as flow
import g5_diff
import heating
import leveling_diff
import link
import racing_pair

RESPOND = re.compile(r'\[gcode:respond_info:\d+\] (.*)$')
FLUSH = re.compile(r'flush_volume: \S+, flush_len: \S+$')  # FLUSHES' shape (klipper/modules/box_wrapper.py:3766)
AFTER_ZA = ['points', 'leveled'] + ['cut', 'flush'] * len(FLUSHES) + ['cut']
PARTS = ('leveling', 'T2', 'T0', 'T3', 'END_PRINT')
RECORD = 'userland/gcode.jsonl'
WAIT_END = {'print_state', 'timeout', 'stopped', 'closed'}  # what ends ;@wait_print (gcode/client.py)
CHUNK = re.compile(r'^[\d.]+ (\S+) ([0-9a-f]+)$')  # a relay log's line: time, party, the bytes
BYTES = r'''(b'(?:[^'\\]|\\.)*'|b"(?:[^"\\]|\\.)*")'''
DATA_SEND = re.compile(rf'^// data_send:{BYTES}')  # motor_control_wrapper's sends, as the record holds them
WRITE = re.compile(rf'^transparent_send oid=\d+ write={BYTES}')
BOXES, MOTORS = range(0x01, 0x05), range(0x81, 0x85)  # rs485's addresses: the CFS boxes; the x, y, z and z1 boards
WHOLE = ('command.txt', 'exit_code', 'swaps.txt', 'status-1-ready.json', 'mcu.tx', 'rpi.txt', 'rpi.rx.txt')
LEFT_OUT = ('filament rack', 'auto_addr', 'box queue')  # the sources log_groups leaves out, as log_window does
REPORTED = ('stepper_z', 'stepper_z1', 'extruder')
Found = collections.namedtuple('Found', 'content sends total mcu rs485 extruder motor_after events za')


def stream(path):
    """A file's lines, as the copies write them back."""
    lines = path.read_text(errors='replace').split('\n')
    return lines[:-1] if lines[-1] == '' else lines


def marker(line):
    if REGIONAL[2] in line:
        return 'leveled'
    text = m[1] if (m := RESPOND.search(line)) else ''
    return ('za' if ZA.match('// ' + text) else 'points' if text == REGIONAL[0] else 'cut' if text == CUT_OK
            else 'flush' if FLUSH.match(text) else None)


def za_owed(run, log):
    """The za lines klippy.log's Z homings owe (cold_g28_check.zdown_homings); Mismatch when they cannot be read, or
    when it logs no Z homing, as a print's forced leveling holds its homings."""
    homings, fault = zdown_homings('\n'.join(log))
    if fault or not homings:
        raise flow.Mismatch(f'{run.name}: klippy.log: {fault or "no Z homing state line"}')
    return sum(owed for _, _, owed in homings)


def log_edges(run, log, za):
    """The parts' edges in klippy.log, whose markers open with the za lines its Z homings owe: the line after the
    mesh's end, then each cut's OK line."""
    order = ['za'] * za + AFTER_ZA
    found = [(i, name) for i, line in enumerate(log) if (name := marker(line))]
    names = [name for _, name in found]
    if names != order:
        off = [f'{"missing" if names.count(n) < order.count(n) else "extra"} {n} ({names.count(n)} of '
               f'{order.count(n)})' for n in dict.fromkeys(order) if names.count(n) != order.count(n)]
        raise flow.Mismatch(f'{run.name}: klippy.log\'s markers {"; ".join(off) or "out of order"}: {names}')
    return [i + (name == 'leveled') for i, name in found if name in ('leveled', 'cut')]


def record_edges(run, log, edges, events):
    """Each edge in the record: at the output of the first respond_info klippy.log logs from the edge on, by that
    text's occurrence. One follows every edge: the last cut's OK line is the last edge."""
    said, seen = [], {}
    for i, line in enumerate(log):
        if m := RESPOND.search(line):
            seen[m[1]] = seen.get(m[1], 0) + 1
            said.append((i, m[1], seen[m[1]]))
    outputs = {}
    for i, event in enumerate(events):
        outputs.setdefault(str(event.get('output', '')).split('\n')[0], []).append(i)
    out = []
    for edge in edges:
        _, text, k = said[bisect.bisect_left(said, edge, key=lambda s: s[0])]
        at = outputs.get('// ' + text, [])
        if len(at) < k:
            raise flow.Mismatch(f'{run.name}: {RECORD} holds {len(at)} outputs {text!r}, which klippy.log responds {k} '
                                'times up to a part\'s edge')
        out.append(at[k - 1])
    return out


def box_edges(run, log, edges):
    """Each edge in the box frames, the sends klippy.log logs before it, and all its sends: once box_window has
    checked they are rs485.log's frames in order."""
    flow.box_window(run)
    sends = [0]
    for line in log:
        sends.append(sends[-1] + bool(flow.SENT.search(line)))
    return [sends[edge] for edge in edges], sends[-1]


def window_ends(run, log, leveled):
    """Each MCU stream's lines and the line after its leveling's last probing window. A stream must hold as many
    windows as klippy.log has probe_prepare lines. The cut comes from diff.probe_windows itself, on prefixes, so it
    keeps that rule: the nth window's line count is final from the line after its last line on."""
    n, total = (sum(bool(diff.PROBE_PREPARE.search(line)) for line in lines) for lines in (log[:leveled], log))
    if not n:
        raise flow.Mismatch(f'{run.name}: klippy.log has no probe_prepare line before the mesh\'s end')
    out = {}
    for name, spec in diff.PROBE_WINDOWS.items():
        lines = stream(run / name)
        windows = diff.probe_windows(lines, *spec)[1]
        if len(windows) != total:
            raise flow.Mismatch(f'{run.name}: {name} holds {len(windows)} probing windows, klippy.log {total} '
                                'probe_prepare lines')
        out[name] = lines, bisect.bisect_left(range(len(lines) + 1), True, key=lambda k: len(
            w := diff.probe_windows(lines[:k], *spec)[1]) >= n and w[n - 1] == windows[n - 1])
    return out


def chunks(path):
    """A relay log's chunks as (party, bytes)."""
    return [(m[1], bytes.fromhex(m[2])) for line in stream(path) if (m := CHUNK.match(line))]


def frame_starts(chunks, party):
    """party's frames, each with where it starts, (chunk index, offset in it): its chunks joined and split at 0xF7 by
    the length byte, as filament_live_check.exchanges splits them."""
    mine = [(n, chunk) for n, (who, chunk) in enumerate(chunks) if who == party]
    data, ends = b''.join(chunk for _, chunk in mine), list(itertools.accumulate(len(chunk) for _, chunk in mine))
    out, i = [], data.find(0xF7)
    while 0 <= i and i + 2 < len(data) and i + data[i + 2] + 3 <= len(data):
        j = bisect.bisect_right(ends, i)
        out.append(((mine[j][0], i - (ends[j - 1] if j else 0)), data[i:i + data[i + 2] + 3]))
        i = data.find(0xF7, i + data[i + 2] + 3)
    return out


def bytes_before(chunks, cut, parties):
    """The parties' bytes before cut, a (chunk index, offset), or all of them for None."""
    n, k = cut or (len(chunks), 0)
    head = chunks[n][1][:k] if n < len(chunks) and chunks[n][0] in parties else b''
    return b''.join(chunk for who, chunk in chunks[:n] if who in parties) + head


def bus_ends(run, mcu, box_sends, record_edge, events):
    """Where the leveling ends on the buses, each as (chunks, cut or None): rs485 at the first box or motor frame sent
    after it, the extruder link at the first transparent_send after the last window; and the motor frames after it.
    Mismatch unless rs485.log's motor frames are the record's motor sends, extruder.log's frames nozzle_mcu.txt's
    transparent_sends, each in order, and rs485.bin, rs485.rx and extruder.rx those logs' bytes."""
    sent = [(i, data) for i, event in enumerate(events) if (m := DATA_SEND.match(str(event.get('output', ''))))
            and (data := ast.literal_eval(m[1])) and data[0] in MOTORS]
    rs485, extruder = chunks(run / 'rs485.log'), chunks(run / 'extruder.log')
    parties = {who for who, _ in rs485} - {'klippy'}
    for name, data in (('rs485.bin', bytes_before(rs485, None, {'klippy'})),
                       ('rs485.rx', bytes_before(rs485, None, parties)),
                       ('extruder.rx', bytes_before(extruder, None, {who for who, _ in extruder}))):
        if (run / name).read_bytes() != data:
            raise flow.Mismatch(f'{run.name}: {name} is not its relay log\'s bytes')
    motor, box = ([(at, f) for at, f in frame_starts(rs485, 'klippy') if f[1] in to] for to in (MOTORS, BOXES))
    if [f[1:-1] for _, f in motor] != [data for _, data in sent]:
        raise flow.Mismatch(f'{run.name}: the record holds {len(sent)} sends to the motor boards, rs485.log '
                            f'{len(motor)} frames to them, not the same sequence')
    n_motor = sum(i < record_edge for i, _ in sent)
    first = [frames[n][0] for frames, n in ((box, box_sends), (motor, n_motor)) if n < len(frames)]
    nozzle, end = mcu['nozzle_mcu.txt']
    writes = [ast.literal_eval(m[1]) for line in nozzle if (m := WRITE.match(line))]
    host = frame_starts(extruder, 'nozzle_transparent')
    if [f for _, f in host] != writes:
        raise flow.Mismatch(f'{run.name}: nozzle_mcu.txt holds {len(writes)} transparent_sends, extruder.log '
                            f'{len(host)} frames, not the same sequence')
    n_writes = sum(bool(WRITE.match(line)) for line in nozzle[:end])
    return ((rs485, min(first, default=None)), (extruder, host[n_writes][0] if n_writes < len(host) else None),
            len(motor) - n_motor)


def parts(run):
    """A run's streams and their edges as Found: {stream: (lines, edges)} for klippy.log and the record (one edge per
    part after the first), the box sends' edges and total, the MCU streams' (lines, leveling's end), the buses'
    (chunks, leveling's end), the motor frames after the leveling and the record's events; Mismatch when they do not
    line up."""
    log, record = stream(run / 'klippy.log'), stream(run / RECORD)
    events = [json.loads(line) for line in record]
    za = za_owed(run, log)
    edges = log_edges(run, log, za)
    content = {'klippy.log': (log, edges), RECORD: (record, record_edges(run, log, edges, events))}
    sends, total = box_edges(run, log, edges)
    mcu = window_ends(run, log, edges[0])
    return Found(content, sends, total, mcu, *bus_ends(run, mcu, sends[0], content[RECORD][1][0], events), events,
                 za)


def bounds(edges, total, i):
    """Part i's span [lo, hi) in a stream of total items with the parts' edges."""
    return ([0] + edges + [total])[i:i + 2]


def span(name, lo, hi, total):
    return f'{name} {lo + 1}-{hi} of {total}' if hi > lo else f'{name} none of {total}'


def files(path):
    """Every file under path as {its name under path: its lines}."""
    return {str(p.relative_to(path)): stream(p) for p in sorted(path.rglob('*')) if p.is_file()}


def counted(before, after):
    """What a step dropped and masked in a file, from its lines before and after the step, as multisets: a line only
    before was dropped or masked, a line only after is a masked one, so a mask equal to another line counts once."""
    gone, new = (collections.Counter(x) - collections.Counter(y) for x, y in ((before, after), (after, before)))
    return sum(gone.values()) - sum(new.values()), sum(new.values())


def step(name, before, after):
    """A ledger line: what a step dropped and masked in each file, from files() before and after it."""
    rows = [f'{f} {dropped} dropped, {masked} masked' for f in sorted(before.keys() | after.keys())
            for dropped, masked in [counted(before.get(f, []), after.get(f, []))] if dropped or masked]
    return f'{name}: ' + ('; '.join(rows) or 'nothing')


def leveling_copy(run, found, copy):
    """The leveling's copy beyond klippy.log and the record: the MCU streams up to its end, rpi's and the run's start
    whole, rs485's and the extruder link's records up to their cuts; what it keeps of each."""
    kept = []
    for name, (lines, end) in found.mcu.items():
        (copy / name).write_text(''.join(line + '\n' for line in lines[:end]))
        kept.append(span(name, 0, end, len(lines)))
    for path in [run / name for name in WHOLE] + sorted(run.glob('*.collisions')):
        if path.exists():
            (copy / path.name).write_bytes(path.read_bytes())
    (rs485, cut), (extruder, end) = found.rs485, found.extruder
    for name, data in (('rs485.bin', bytes_before(rs485, cut, {'klippy'})),
                       ('rs485.rx', bytes_before(rs485, cut, {who for who, _ in rs485} - {'klippy'})),
                       ('extruder.rx', bytes_before(extruder, end, {who for who, _ in extruder}))):
        (copy / name).write_bytes(data)
        kept.append(f'{name} {len(data)} of {(run / name).stat().st_size} bytes')
    return kept


def write(run, found, dst, axes, button):
    """Each part's copy under dst: klippy.log's and the record's lines, and for the leveling the rest diff.py compares,
    cut into dst/leveling.cut and masked into dst/leveling. The ledger: per part what each copy keeps of each stream,
    the rest being the other parts', then each masking step's drops and masks per file."""
    ledger = []
    for i, part in enumerate(PARTS):
        copy = dst / (part + '.cut' if part == 'leveling' else part)
        (copy / 'userland').mkdir(parents=True)
        kept = []
        for name, (lines, edges) in found.content.items():
            lo, hi = bounds(edges, len(lines), i)
            (copy / name).write_text(''.join(line + '\n' for line in lines[lo:hi]))
            kept.append(span(name, lo, hi, len(lines)))
        lo, hi = bounds(found.sends, found.total, i)
        kept.append(span('box sends', lo, hi, found.total))
        if part == 'leveling':
            kept += leveling_copy(run, found, copy)
        ledger.append(f'{part}: ' + '; '.join(kept))
    cut, final = dst / 'leveling.cut', dst / 'leveling'
    before = files(cut)
    for name, apply, out in (('leveling_diff.without_taken', lambda: leveling_diff.without_taken(cut, cut), cut),
                             ('heating.mask', lambda: heating.mask(run, cut), cut),
                             ('g5_diff.copy', lambda: g5_diff.copy(cut, final, axes, button), final)):
        apply()
        after = files(out)
        ledger.append(step(f'leveling, {name}', before, after))
        before = after
    rest = ', '.join(f'{name} {len(lines) - end}' for name, (lines, end) in found.mcu.items())
    return ledger + [f"motor frames after the leveling: {found.motor_after}, which racing_pair (b) judges with the "
                     "homings'",
                     f"in no copy, the MCU streams after the leveling ({rest} lines): the print's motion, its X/Y "
                     'judged on the runs by g5_diff.motion_checks', reported(run, found)]


def reported(run, found):
    """E and Z after the leveling, reported only: per stepper its direction runs and its steps per direction
    (filament_flow_diff.stepper_runs), those before the stream's first direction apart."""
    runs, rows = {}, []
    for section in REPORTED:
        mcu, oids = heating.oids(run, section, 'step_pin', 'stepper', 'step_pin')
        if mcu not in runs:
            lines, end = found.mcu[f'{mcu}.txt']
            runs[mcu] = flow.stepper_runs(lines[end:])
        mine = [r for oid in sorted(oids) for r in runs[mcu].get(oid, [])]
        steps = {d: sum(n for x, n, _ in mine if x == d) for d in (1, 0, None)}
        rows.append(f'{section} {len(mine)} direction runs, {steps[1]} steps dir 1, {steps[0]} dir 0'
                    + (f', {steps[None]} before a direction' if steps[None] else ''))
    return 'E and Z after the leveling, reported only: ' + '; '.join(rows)


def waited(events):
    """;@wait_print's outcome: what ended it (gcode/client.py; its polls are not recorded)."""
    start = next((i for i, e in enumerate(events) if 'wait_print' in e), len(events))
    return [{key: e[key] for key in sorted(WAIT_END & e.keys())} for e in events[start:] if WAIT_END & e.keys()]


def leveling_checks(out, flags):
    """tests/emulator/diff.py (with flags) and userland/diff.py on the leveling's copies, their output printed."""
    checks = []
    for tool, args in ((HERE.parent / 'emulator/diff.py', flags), (HERE / 'diff.py', [])):
        done = subprocess.run([sys.executable, tool, *args, out / 'a/leveling', out / 'b/leveling'],
                              capture_output=True, text=True)
        print(done.stdout, end='')
        checks.append((f"{tool.parent.name}/diff.py on the leveling's copies", done.returncode == 0))
    return checks


def run_checks(a, b, axes, button, mask):
    """On the runs: racing_pair's (a) and (b), g5_diff's buttons, motion and PRES_CHECK; and motion's notes."""
    halted, pa, pb, spreads = racing_pair.compare_positions(a, b)
    same, fa, fb, first = racing_pair.compare_frames(a, b)
    ba, bb = g5_diff.buttons(a, button, mask), g5_diff.buttons(b, button, mask)
    motion, notes = g5_diff.motion_checks(a, b, axes)
    return [(f'racing_pair (a): {len(pa)} against {len(pb)} halted positions, at most {max(spreads, default=0)} steps '
             f'apart (within {racing_pair.TOL})', halted),
            (f'racing_pair (b): motor frames {len(fa)} against {len(fb)}, the same in order'
             + (f', first apart {first}' if first else ''), same),
            (f'g5_diff buttons oid {button}: {len(ba)} against {len(bb)} states, stall bits 0x{mask:02x} dropped, '
             'alike', ba == bb)] + motion + g5_diff.pres_checks(a, b), notes


def part_checks(a, b, fa, fb, out, key):
    """Each tool change on its part, as filament_flow_diff judges its window: N1 and N2 on its box sends, the record's
    checks on its events, log_compare on its klippy.log per caller (log_groups) as diff.read gives the part's copy, less
    the API session's lines, filament_flow_diff's tolerances at key, the pair's mcu link and r; and per part the
    ledger's line."""
    checks, ledger = [], []
    for i, part in enumerate(PARTS[1:], 1):
        windows, records, groups, left = [], [], [], []
        for run, found, side in ((a, fa, 'a'), (b, fb, 'b')):
            windows.append(flow.box_window(run, sends=tuple(bounds(found.sends, found.total, i))))
            lo, hi = bounds(found.content[RECORD][1], len(found.events), i)
            records.append([{k: v for k, v in event.items() if k != 't'} for event in found.events[lo:hi]])
            lines = diff.read(out / side / part, 'klippy.log').splitlines()
            kept = [line for line in lines if not diff.API_SESSION.match(line)]
            groups.append(flow.log_groups(kept, LEFT_OUT))
            left.append((len(lines) - len(kept), len(kept) - sum(map(len, groups[-1].values()))))
        named = (flow.box_compare(*windows, key) + flow.record_compare(*records, *records, key)[0]
                 + flow.log_compare(*groups))
        checks += [(f'{part}: {name}', ok) for name, ok in named]
        ledger.append(f'{part}: klippy.log less {left[0][0]}/{left[1][0]} API session lines (diff.API_SESSION); '
                      f'log_groups leaves out {left[0][1]}/{left[1][1]} more (pollers, the box queue\'s and serial '
                      "thread's lines, stats(), the filament rack's and auto_addr's)")
    return checks, ledger


def print_key(a, b):
    """A print's key in filament_flow_diff's keyed tables: input 'print' at the pair's mcu link and r (link.pair);
    Mismatch when a run's link cannot be told or the runs' links or r differ."""
    try:
        return ('print', *link.pair(a, b))
    except link.Unknown as e:
        raise flow.Mismatch(str(e)) from None


def open_checks(wheel, report):
    """The checks still open, the ledger's last line; the tolerances at print_key
    (filament_flow_diff.tolerance), or what is missing."""
    wheel_text = f'{wheel[0]} mm' if wheel[0] is not None else f'missing ({wheel[1]})'
    report_text = report[0] if report[0] is not None else f'missing ({report[1]})'
    return ("leveling_diff --cold's log_checks, status_checks, heater_checks and config_checks, until the stock pair "
            'shows whether they apply to a print',
            "filament_flow_diff's constants in the tool changes, until a stock pair: N1's runs within one, "
            f'N2\'s WHEEL_TOL {wheel_text}, N3\'s REPORT_TOL {report_text}',
            "filament_flow_diff.status_checks on the print's end snapshot, whose print_stats durations no mask covers",
            'the filament rack in the tool changes',
            'E and Z after the leveling, reported only')


def main(args):
    flags = args[:1] if args[:1] == ['--mask-caller'] else []
    a, b, out = map(Path, args[len(flags):])
    try:
        found = [parts(run) for run in (a, b)]
        key = print_key(a, b)
    except flow.Mismatch as error:
        print(f'cannot compare: {error}')
        return 2
    axes, button, mask = g5_diff.layout(a)
    for run, name, run_found in zip((a, b), 'ab', found):
        print(f"== {run}: the parts' copies in {out / name}")
        for line in write(run, run_found, out / name, axes, button):
            print(line)
    changes, ledger = part_checks(a, b, found[0], found[1], out, key)
    for line in ledger:
        print(line)
    print('open: ' + '; '.join(open_checks(flow.tolerance(flow.WHEEL_TOL, key, 'WHEEL_TOL'),
                                           flow.tolerance(flow.REPORT_TOL, key, 'REPORT_TOL'))))
    checks, notes = run_checks(a, b, axes, button, mask)
    wa, wb = (waited(run_found.events) for run_found in found)
    code = flow.verdict(leveling_checks(out, flags) + checks + changes
                        + [(f';@wait_print ended alike: {wa} against {wb}', wa == wb and bool(wa)),
                           (f'the Z homings owe as many za lines: {found[0].za} against {found[1].za}',
                            found[0].za == found[1].za)])
    if notes:
        print('; '.join(notes))
    return code


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
