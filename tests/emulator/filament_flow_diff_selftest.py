"""Self-test for filament_flow_diff.py's N1 rule (timer_check) on synthetic auto_addr polls: answered runs around the
CFS's busy stages, 35/4/54 in one run and 36/4/54 in the other, as two stock runs can show them. Then the flush
(the flush gate) on synthetic run dirs: the window's cut at its request, its own rule (--flush) and the
listing of its runs of steps. Last, the keyed tolerances: a table's value at the pair's input, mcu link and r, elsewhere
none and the keys it holds named, stage 1 on the lever, stage 2's input and one without stocks included, a stepper
without a MOVING_TOL entry at 0; box_compare and record_compare at a key without them, the keyed check failing, naming
the key, and every other one made; and pair_key naming stage 1 (with a run cut short), stage 1 on the lever, stage 2 and
no input, and refusing runs at two r; stage 1 on the lever's input as gcode/filament_gate.gcode sends it.

usage: python3 tests/emulator/filament_flow_diff_selftest.py
"""
import contextlib, io, json, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import filament_flow_diff as fd

POLL = bytes.fromhex('010300a2')  # ONLINE_CHECK to box 1


def polls(*lengths):
    """Runs of answered (state 0) and unanswered (None) polls, alternating from answered."""
    return [(POLL, None if i % 2 else 0) for i, n in enumerate(lengths) for _ in range(n)]


stock = polls(35, 4, 54)
cases = [('the phase: 35/4/54 against 36/4/54', polls(36, 4, 54), True),
         ('the busy run 2 longer, the total kept', polls(35, 6, 52), False),
         ('the first answered run 2 longer, the total kept', polls(37, 4, 52), False),
         ('an unanswered poll inside an answered run', polls(35, 4, 20, 1, 33), False),
         ('the busy run missing', polls(93), False)]
failed = 0
for name, other, passes in cases:
    for a, b in ((stock, other), (other, stock)):
        check, ok = fd.timer_check('auto_addr', a, b)
        good = ok == passes
        failed += not good
        print(f'{"ok  " if good else "FAIL"} {name}: {"passes" if ok else "fails"} ({check})')


def frame(addr, *payload):
    return bytes([0xF7, addr, len(payload) + 1, *payload, 0])  # the CRC is not checked


def stamp(level='INFO'):
    return f'[{level}] 2026-10-12 08:00:00,000 [root]'


def exchange(caller, request, reply):
    """A box exchange: klippy.log's data_send and send lines, rs485.log's request and reply."""
    cmd = ' '.join(hex(b) for b in request[1:-1])
    return ([f'{stamp()} [{caller}:53] data_send: {cmd}',
             f'{stamp()} [reactor:_check_timers:168] retries = 0, cmd = {cmd}'], [('klippy', request), ('cfs1', reply)])


FLOW = ('box_wrapper:cmd_box_load', frame(0x01, 0xFF, 0x04, 0x00, 0x01), frame(0x01, 0x00, 0x04, 0x00))
BEAT = ('reactor:invoke', frame(0x01, 0xFF, 0x0A), frame(0x01, 0x00, 0x0A, 0x00))  # heartbeat GET_BOX_STATE
RECEIVED = f'{stamp()} [webhooks:process_received:266] webhooks client 1: New connection'
FLUSH_LOG = [f'{stamp("WARNING")} [filament_rack_wrapper:get_material_target_temp:248] failed to obtain consumable '
             'type',
             f'{stamp()} [box_wrapper:check_flush_temp_and_extrude:1092] set target max temp',
             f'{stamp()} [box_wrapper:check_speed_and_extrude:1069] check_and_extrude extrude: 72.0, velocity: 432.0',
             f'{stamp()} [filament_rack_wrapper:save:52] save: color: -1, type: -1']
FLUSH_OUT = ['// hys: flush_length: 140, length_list: [90, 70], temp: 220, max_temp: 220', '// temp_pos:1.25',
             '// temp_pos:2.5']


def write_run(root, name, flush=True, beats=2, log=FLUSH_LOG, outputs=FLUSH_OUT, end=None, flow=False, received=True,
              scripts=('T1A',), around=False, ended=True):
    """A run's record, klippy.log and rs485.log: the scripts' requests, the first with a flow exchange and a heartbeat,
    then, with flush, the flush's request with its outputs and end, its log lines and beats heartbeats (and a flow
    exchange); with around, inside stock's LOAD_MATERIAL_HEATING and LOAD_MATERIAL_END requests, the latter answered
    unless not ended."""
    run = Path(root) / name
    (run / 'userland').mkdir(parents=True)
    events = [{'method': 'gcode/subscribe_output', 'params': {}}, {'result': {}},
              {'method': 'gcode/script', 'params': {'script': scripts[0]}, 'line': 1}, {'output': '// loaded'},
              {'result': {}}]
    events += [e for n, s in enumerate(scripts[1:], 2)
               for e in ({'method': 'gcode/script', 'params': {'script': s}, 'line': n}, {'result': {}})]
    lines, bus = [f'{stamp()} [klippy:main:1] Start printer', RECEIVED, RECEIVED] + [RECEIVED] * (len(scripts) - 1), []
    for x in (FLOW, BEAT):
        text, frames = exchange(*x)
        lines, bus = lines + text, bus + frames
    if flush:
        if around:
            events += [{'method': 'gcode/script', 'params': {'script': 'LOAD_MATERIAL_HEATING'}, 'line': 2},
                       {'result': {}}]
            lines += [RECEIVED]
        events += [{'method': 'gcode/script', 'params': {'script': fd.FLUSH}, 'line': 2}]
        events += [{'output': o} for o in outputs] + [end or {'result': {}}]
        lines += [RECEIVED] * received + log
        for x in [BEAT] * beats + [FLOW] * flow:
            text, frames = exchange(*x)
            lines, bus = lines + text, bus + frames
        if around:
            events += [{'method': 'gcode/script', 'params': {'script': 'LOAD_MATERIAL_END'}, 'line': 2}]
            events += [{'result': {}}] * ended
            lines += [RECEIVED]
    (run / 'userland/gcode.jsonl').write_text(''.join(json.dumps(e) + '\n' for e in events))
    (run / 'klippy.log').write_text('\n'.join(lines) + '\n')
    (run / 'rs485.log').write_text(''.join(f'{i}.0 {party} {data.hex()}\n' for i, (party, data) in enumerate(bus)))
    return run


def report(name, ok, detail):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}: {detail}')


def flush_verdicts(a, b):
    return {name.split(':')[0]: ok for name, ok in fd.flush_checks(a, b)}


with tempfile.TemporaryDirectory() as tmp:
    plain, base = write_run(tmp, 'plain', flush=False), write_run(tmp, 'base')
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        status = fd.flush_main(plain, write_run(tmp, 'plain2', flush=False))
    report('no flush in either: --flush prints nothing, exit 0', status == 0 and not out.getvalue(),
           f'exit {status}, {out.getvalue()!r}')
    cut = [f(base) == f(plain) for f in (fd.record_window, fd.log_window, fd.box_window)]
    report('the cut: a run with the flush has the record, klippy.log and box window of the same run without it',
           all(cut), f'record, log, box {cut}; the box window holds {len(fd.box_window(base))} exchanges')
    # print_diff's parts: box sends by klippy.log's numbering, the window's markers unused
    marks, flushed_part = fd.box_window(base), fd.box_window(base, 'flush')
    unmarked = write_run(tmp, 'unmarked')
    log = (unmarked / 'klippy.log').read_text().splitlines()
    (unmarked / 'klippy.log').write_text(''.join(line + '\n' for line in log if line != RECEIVED))
    report('box sends by number: the markers\' edges give their window, an inner range its slice, an empty range '
           'none', fd.box_window(base, sends=(0, len(marks))) == marks
           and fd.box_window(base, sends=(1, len(marks) + 1)) == marks[1:] + flushed_part[:1]
           and fd.box_window(base, sends=(2, 2)) == [],
           f'{len(marks)} exchanges in the window, {len(flushed_part)} in the flush')
    try:
        unread = 'its window' if fd.box_window(unmarked, sends=(0, len(marks))) == marks else 'another window'
    except fd.Mismatch as error:
        unread = str(error)
    report('box sends by number: a klippy.log without webhooks lines still gives the range', unread == 'its window',
           unread)
    for edges in ((0, len(marks) + len(flushed_part) + 1), (3, 1), (-1, 2)):
        try:
            fd.box_window(base, sends=edges)
            refused = 'no Mismatch'
        except fd.Mismatch as error:
            refused = str(error)
        report(f'box sends {edges}: refused', refused != 'no Mismatch', refused)
    for name, other, failing in [
            ('both with the flush, alike', write_run(tmp, 'same'), set()),
            # the window's heartbeat lines are alike in every run (44 GET_BOX_STATE): the flush's are compared as the
            # window's are, its box rule counting only the flow's own requests
            ('the flush\'s heartbeats 2 against 5', write_run(tmp, 'beats', beats=5), {'flush klippy.log'}),
            ('temp_pos values differ', write_run(tmp, 'offsets', outputs=[FLUSH_OUT[0], '// temp_pos:0.5',
                                                                           '// temp_pos:2.75']), set()),
            ('the hys line differs, [140] against [90, 70]', write_run(tmp, 'hys', outputs=[
                FLUSH_OUT[0].replace('[90, 70]', '[140]'), FLUSH_OUT[1]]), {'flush output'}),
            ('a box request of the flow\'s own inside the flush', write_run(tmp, 'flow', flow=True),
             {'flush box', 'flush klippy.log'}),
            ('extrude_err: answered with no temp_pos and no save line', write_run(tmp, 'short', outputs=FLUSH_OUT[:1],
                                                                               log=FLUSH_LOG[:3]),
             {'flush', 'flush output', 'flush klippy.log'}),
            ('a flush log line differs, velocity 360 against 432.0', write_run(tmp, 'log', log=[
                l.replace('432.0', '360') for l in FLUSH_LOG]), {'flush klippy.log'})]:
        got = {check for check, ok in flush_verdicts(base, other).items() if not ok}
        report(name, got == failing and fd.box_window(other) == fd.box_window(base),
               f'failing {sorted(got)}, want {sorted(failing)}')
    cold = write_run(tmp, 'cold', outputs=FLUSH_OUT[:1], log=FLUSH_LOG[:1], end={'timeout': 600.0})
    state = next(name for name, _ in fd.flush_checks(base, cold) if name.startswith('flush:'))
    report('the heating wait not met: a timeout before "set target max temp" is named as such',
           'cold flush heating wait not met' in state and '600.0 s' in state, state)
    # stock's LOAD_MATERIAL macros around the flush: the window ends at LOAD_MATERIAL_HEATING, and the flush's state
    # takes every request from there, FILAMENT_RACK_FLUSH's own end naming a heating wait not met
    wrapped = write_run(tmp, 'wrapped', around=True)
    cut = [f(wrapped) == f(plain) for f in (fd.record_window, fd.log_window, fd.box_window)]
    failing = {check for check, ok in flush_verdicts(wrapped, write_run(tmp, 'wrapped2', around=True)).items()
               if not ok}
    report("the cut at LOAD_MATERIAL_HEATING: a run with stock's macros around the flush has the record, klippy.log "
           'and box window of the same run without the flush, and a pair of them is alike',
           all(cut) and not failing and fd.flush_cleans(wrapped) == 2, f'record, log, box {cut}; failing {failing}')
    states = [fd.flush_state(*fd.flush_part(run)[:2]) for run in (
        wrapped, write_run(tmp, 'wrapped_cold', around=True, outputs=FLUSH_OUT[:1], log=FLUSH_LOG[:1],
                           end={'timeout': 600.0}), write_run(tmp, 'wrapped_unended', around=True, ended=False))]
    report("the wrapped flush's state: complete; FILAMENT_RACK_FLUSH's timeout after LOAD_MATERIAL_HEATING's answer "
           'named as the heating wait; LOAD_MATERIAL_END unanswered stopped short',
           states[0] == 'complete' and states[1].startswith('flush heating wait not met') and '600.0 s' in states[1]
           and states[2].startswith('stopped short'), f'{states}')
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        status = fd.flush_main(base, write_run(tmp, 'unlogged', received=False))
    report('the flush\'s request without its process_received line: refused, exit 2', status == 2,
           f'exit {status}, {out.getvalue().strip()!r}')
    try:
        fd.flushed(base, plain)
        report('the flush in one run\'s record only: refused', False, 'no Mismatch')
    except fd.Mismatch as error:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = fd.flush_main(base, plain)
        report('the flush in one run\'s record only: refused, exit 2', status == 2, f'{error}; exit {status}')

    # the input: a pair from different inputs is refused, by --flush too, whatever it sends; a run that stopped short
    # sent a prefix of its input
    other = write_run(tmp, 'other', flush=False, scripts=('T1C',))
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        status = fd.flush_main(plain, other)
    report('different inputs, neither with the flush: --flush refuses, exit 2',
           status == 2 and 'different inputs' in out.getvalue(), f'exit {status}, {out.getvalue().strip()!r}')
    try:
        fd.same_input(plain, base)
        report('a run that sent a prefix of the other\'s input: the same input', True, 'T1A against T1A and the flush')
    except fd.Mismatch as error:
        report('a run that sent a prefix of the other\'s input: the same input', False, str(error))
    # N5's stock points: stage 1's input in the window, with or without the flush after it, and no other
    stage1 = write_run(tmp, 'stage1', scripts=tuple(fd.WIPE_STOCK_INPUT))
    stage1_plain = write_run(tmp, 'stage1_plain', flush=False, scripts=tuple(fd.WIPE_STOCK_INPUT))
    stage2 = write_run(tmp, 'stage2', flush=False, scripts=('SET_KINEMATIC_POSITION X=175 Y=200 Z=10',
                                                            *fd.WIPE_STOCK_INPUT[1:]))
    short = write_run(tmp, 'stage1_short', flush=False, scripts=tuple(fd.WIPE_STOCK_INPUT[:3]))
    lever = write_run(tmp, 'stage1_lever', scripts=tuple(fd.INPUTS['stage 1 lever']))
    keyed = [fd.stock_points(x, y) for x, y in ((stage1, stage1), (stage1_plain, stage1_plain), (stage1_plain, short),
                                                (stage2, stage2), (lever, lever))]
    report('N5\'s stock points: stage 1\'s window, with the flush, without it, against a run cut short; not another '
           'start, nor stage 1 on the lever', keyed == [True, True, True, False, False], f'{keyed}')

    # C9's colour route: a line only for an input with a second tool change, which must reach get_flushing_volume
    def changes(name, volume=True):
        run = Path(tmp) / name
        (run / 'userland').mkdir(parents=True)
        events = [{'method': 'gcode/script', 'params': {'script': 'T1A'}}, {'output': '// flush_len: 140'},
                  {'result': {}}, {'method': 'gcode/script', 'params': {'script': 'M400'}}, {'result': {}},
                  {'method': 'gcode/script', 'params': {'script': 'T1C'}}]
        events += [{'output': '// flush_volume: 443, nozzle_volume: 183'}] * volume
        events += [{'output': '// flush_len: 260.833333'}, {'result': {}}]
        (run / 'userland/gcode.jsonl').write_text(''.join(json.dumps(e) + '\n' for e in events))
        return run
    two, missing = changes('two'), changes('missing', volume=False)
    found = [[ok for _, ok in fd.route_checks(x, y)] for x, y in ((plain, plain), (two, two), (two, missing))]
    report('C9\'s colour route: no line for one tool change; T1C after T1A reaching get_flushing_volume; one run not',
           found == [[], [True], [False]], f'{found}')

# the listing's marks: x's two cleans after dwells and the safe-pos move after them, the extruder's steps after
# fan0_en's last switch on
DWELL = fd.diff.DWELL_TICKS
lines = ['set_next_step_dir oid=5 dir=1', f'queue_step oid=5 interval={DWELL} count=4 add=0',
         'set_next_step_dir oid=5 dir=0', 'queue_step oid=5 interval=100 count=4 add=0',
         'queue_digital_out oid=8 clock=1 on_ticks=1', 'queue_digital_out oid=8 clock=2 on_ticks=0',
         'set_next_step_dir oid=6 dir=0', 'queue_step oid=6 interval=100 count=9 add=0',
         'queue_digital_out oid=8 clock=3 on_ticks=1', 'set_next_step_dir oid=6 dir=1',
         'queue_step oid=6 interval=200 count=9 add=0', f'queue_step oid=5 interval={DWELL} count=2 add=0',
         'set_next_step_dir oid=5 dir=1', f'queue_step oid=5 interval={DWELL * 2} count=2 add=0',
         f'queue_step oid=5 interval={DWELL} count=3 add=0']
marks = fd.flush_marks(lines, {'5': 'PB8', '6': 'PB5'}, {'PB8'}, '8', 2)
runs = fd.flush_runs(lines, marks)
report('the listing: x from its 3rd last start after a dwell, END\'s move last, the extruder after fan0_en\'s last '
       'switch on',
       marks == {'5': 11, '6': 10} and runs == {'5': 1, '6': 1} and fd.flush_marks(lines, {'5': 'PB8'}, {'PB8'}, '8',
                                                                                   None) == {},
       f'marks {marks}, runs {runs}')


def looked_up(call):
    """call's value, or the message of the Mismatch it raises."""
    try:
        return call()
    except fd.Mismatch as error:
        return str(error)


STOCKS, FIXED = ('stage 1', 30769, 0.07), ('stage 1', 230769, 0.07)
HELD = 'has stage 1 on 30769 Bd at r 0.07'
with tempfile.TemporaryDirectory() as tmp:
    runs = {}
    for name, r, scripts in (('at_007', 0.07, fd.WIPE_STOCK_INPUT), ('at_0065', 0.065, fd.WIPE_STOCK_INPUT),
                             ('short_007', 0.07, fd.WIPE_STOCK_INPUT[:3]), ('stage2_007', 0.07, fd.INPUTS['stage 2']),
                             ('lever_007', 0.07, fd.INPUTS['stage 1 lever']), ('other_007', 0.07, ['T1C'])):
        runs[name] = run = write_run(tmp, name, flush=False, scripts=tuple(scripts))
        (run / 'command.txt').write_text(f'env -i FAKETIME=+0.0x{r} klippy.py\n')
        (run / 'links.txt').write_text('mcu usart2 30769\nnozzle_mcu usart2 30769\n')
    found = [fd.tolerance(fd.WHEEL_TOL, STOCKS, 'WHEEL_TOL'),
             fd.tolerance(fd.WHEEL_TOL, ('stage 1', 30769, 0.065), 'WHEEL_TOL'),
             fd.tolerance(fd.WHEEL_TOL, ('stage 2', 30769, 0.07), 'WHEEL_TOL'),
             fd.tolerance(fd.WHEEL_TOL, ('stage 1 lever', 30769, 0.07), 'WHEEL_TOL'),
             fd.tolerance(fd.WHEEL_TOL, (None, 30769, 0.07), 'WHEEL_TOL'),
             fd.moving_tolerance('nozzle_mcu.txt', 'PB5', STOCKS), fd.moving_tolerance('nozzle_mcu.txt', 'PB5', FIXED),
             fd.moving_tolerance('mcu.txt', 'PB8', FIXED)]
    keys = [looked_up(lambda: fd.pair_key(runs[a], runs[b])) for a, b in (
        ('at_007', 'at_007'), ('short_007', 'at_007'), ('stage2_007', 'stage2_007'), ('lever_007', 'lever_007'),
        ('other_007', 'other_007'), ('at_007', 'at_0065'))]
report("the keyed tolerances: WHEEL_TOL at the stocks' input, link and r, at r 0.065, on stage 2's input, on stage 1's "
       "on the lever and on one without stocks; the extruder's MOVING_TOL at the stocks' key and on the fixed link; x "
       "without an entry",
       found == [(3.634, 'within 3.634'),
                 (None, f'no WHEEL_TOL for stage 1 on the 30769 Bd link at r 0.065; WHEEL_TOL {HELD}'),
                 (None, f'no WHEEL_TOL for stage 2 on the 30769 Bd link at r 0.07; WHEEL_TOL {HELD}'),
                 (None, f'no WHEEL_TOL for stage 1 lever on the 30769 Bd link at r 0.07; WHEEL_TOL {HELD}'),
                 (None, f'no WHEEL_TOL for an input without stocks on the 30769 Bd link at r 0.07; WHEEL_TOL {HELD}'),
                 (26366, 'within 26366'),
                 (None, f'no MOVING_TOL nozzle_mcu.txt PB5 for stage 1 on the 230769 Bd link at r 0.07; MOVING_TOL '
                        f'nozzle_mcu.txt PB5 {HELD}'), (0, 'within 0')],
       f'{found}')
report("pair_key: stage 1's window, one cut short against it, stage 2's, stage 1's on the lever, another input "
       "(None), and runs at two r",
       keys == [STOCKS, STOCKS, ('stage 2', 30769, 0.07), ('stage 1 lever', 30769, 0.07), (None, 30769, 0.07),
                'different r, 0.07 against 0.065'],
       f'{keys}')
gate = [line for line in (Path(__file__).parent / 'gcode/filament_gate.gcode').read_text().splitlines()
        if line and not line.startswith(';')]
window = gate[:next(i for i, line in enumerate(gate) if line in fd.FLUSH_START)]
report("INPUTS' stage 1 lever: gcode/filament_gate.gcode's requests up to its flush", window == fd.INPUTS['stage 1 lever'],
       f'{window}')
checks = fd.box_compare([], [], FIXED) + fd.record_compare([], [], [], [], FIXED)[0]
report('box_compare and record_compare on the fixed link: N2 and N3 failing on their missing key, the rest made',
       [(name.split(':')[0].split(' (')[0], ok) for name, ok in checks]
       == [('N1 flow', True), ('N2 flow wheel', False), ('record', True),
           ('N3 temperature setpoints [] against []', True), ('N3 temperature reports 0 against 0', False),
           ('N5 nozzle_clean calls 0 against 0', True)]
       and checks[1][0].endswith(f'(no WHEEL_TOL for stage 1 on the 230769 Bd link at r 0.07; WHEEL_TOL {HELD})')
       and checks[4][0].endswith(f'(no REPORT_TOL for stage 1 on the 230769 Bd link at r 0.07; REPORT_TOL {HELD})'),
       f'{checks}')
sys.exit(failed > 0)
