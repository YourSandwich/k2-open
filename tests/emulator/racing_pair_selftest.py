"""Self-test for racing_pair.py on synthetic runs shaped like a homing run: each case states the exit status it must
give. Then stall_flag_condition on synthetic plant logs, frames and buttons shaped like two more, each case stating the
condition it must give, and on each run dir given: every reply of a board in its window must carry its bit in rs485.rx,
and oid 13's intermediate state in mcu.rx.txt must be the expected stall bit, absent only where allowed.

usage: python3 tests/emulator/racing_pair_selftest.py [<run dir>...]
"""
import ast, json, re, subprocess, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import diff
import racing_pair as rp

RACING_PAIR = Path(__file__).with_name('racing_pair.py')
# (stepper_x, stepper_y) per approach, as mcu.rx.txt replies them: start, Y fast and slow, X fast and slow
HALTED = [(0, 0), (16676, 16676), (16668, 16668), (1490, 30246), (1496, 30240)]
FRAMES = ['f78104000c0b95', 'f78204000c0b95', 'f78104000c05bf', 'f781050006020985', 'f78109000601460000c84252',
          'f781040011011d', 'f782040011011d', 'f7810400110214', 'f7820400110214']
M114_OUT = 'X:342.500 Y:3.787 Z:0.000 E:0.000'


def run(halted=HALTED, frames=FRAMES, m114=M114_OUT):
    rx = ['clock clock=5']
    for x, y in halted:
        rx += [f'stepper_position oid=5 pos={x}', f'stepper_position oid=8 pos={y}', 'clock clock=7']
    # frames not compared: the discovery broadcast, an 0e 02, a board's reply, another board's frame
    bus = ['termios [0, 0]', '47.088101 klippy f7ff04000e0189', '74.832897 klippy f78104000e0280',
           '74.839309 mot81 f78104000e8100', '75.000000 klippy f78304000c0b95',
           *[f'{80 + i}.000000 klippy {frame}' for i, frame in enumerate(frames)]]
    script = [{'t': 63.0, 'line': 7, 'method': 'gcode/script', 'params': {'script': 'M114'}}, {'t': 63.1, 'result': {}}]
    if m114:
        script.insert(1, {'t': 63.05, 'output': m114})
    return {'mcu.rx.txt': rx, 'rs485.log': bus, 'userland/gcode.jsonl': [json.dumps(r) for r in script]}


def bus_changed():
    """run() with every frame time shifted and 0x83's frame changed: neither is compared."""
    files = run()
    files['rs485.log'] = [line.replace('f78304000c0b95', 'f78304000c05bf').replace('.000000 ', '.500000 ')
                          for line in files['rs485.log']]
    return files


def halted_x(approach, steps):
    """HALTED with one approach's stepper_x moved by steps."""
    out = list(HALTED)
    out[approach] = (out[approach][0] + steps, out[approach][1])
    return out


def m114_x(x):
    """M114_OUT with X replaced, asserting the input it edits so a changed base cannot make the case a no-op."""
    assert M114_OUT.count('X:342.500 ') == 1, M114_OUT
    return M114_OUT.replace('X:342.500 ', f'X:{x} ')


CASES = [
    # (name, run b, exit status); run a is run()
    ('identical', run(), 0),
    ('X fast halted 1 step further', run(halted=halted_x(3, 1)), 0),
    ('X fast halted 2 steps further, the tolerance', run(halted=halted_x(3, 2)), 0),
    ('X fast halted 3 steps further', run(halted=halted_x(3, 3)), 1),
    ('Y fast halted 3 steps short', run(halted=[HALTED[0], (16673, 16673), *HALTED[2:]]), 1),
    ('one approach fewer', run(halted=HALTED[:-1]), 1),
    ("frame times shifted, another board's frame changed", bus_changed(), 0),
    ('a compared frame dropped (11 02 to 0x81)', run(frames=[f for f in FRAMES if f != 'f7810400110214']), 1),
    ('two compared frames swapped', run(frames=[*FRAMES[:5], FRAMES[6], FRAMES[5], *FRAMES[7:]]), 1),
    ('M114 X 1 step off', run(m114=m114_x('342.513')), 0),
    ('M114 Y 1 step off', run(m114=M114_OUT.replace('Y:3.787', 'Y:3.800')), 0),
    ('M114 X 3 steps off', run(m114=m114_x('342.538')), 1),
    ('M114 Z differs', run(m114=M114_OUT.replace('Z:0.000', 'Z:0.013')), 1),
    ('no M114 reply', run(m114=''), 1),
    ('X slow halted 2 steps further', run(halted=halted_x(4, 2)), 0),
    ('X slow halted 3 steps further', run(halted=halted_x(4, 3)), 1),
]


SWAPPED = [*FRAMES[:5], FRAMES[6], FRAMES[5], *FRAMES[7:]]
EXTRA = 'f78104000c0b95'
COMPARED = [
    # (name, run b, compare_positions' and compare_frames' results); run a is run()
    ('identical', run(), (True, HALTED, HALTED, [0] * 5), (True, FRAMES, FRAMES, None)),
    ('X fast 2 steps further, the tolerance', run(halted=halted_x(3, 2)),
     (True, HALTED, halted_x(3, 2), [0, 0, 0, 2, 0]), (True, FRAMES, FRAMES, None)),
    ('X fast 3 steps further', run(halted=halted_x(3, 3)), (False, HALTED, halted_x(3, 3), [0, 0, 0, 3, 0]),
     (True, FRAMES, FRAMES, None)),
    ('Y fast 3 steps short', run(halted=[HALTED[0], (16676, 16673), *HALTED[2:]]),
     (False, HALTED, [HALTED[0], (16676, 16673), *HALTED[2:]], [0, 3, 0, 0, 0]), (True, FRAMES, FRAMES, None)),
    ('one approach fewer, the rest alike', run(halted=HALTED[:-1]), (False, HALTED, HALTED[:-1], [0] * 4),
     (True, FRAMES, FRAMES, None)),
    ("frame times shifted, another board's frame changed", bus_changed(), (True, HALTED, HALTED, [0] * 5),
     (True, FRAMES, FRAMES, None)),
    ('two compared frames swapped', run(frames=SWAPPED), (True, HALTED, HALTED, [0] * 5),
     (False, FRAMES, SWAPPED, f'{FRAMES[5]} / {FRAMES[6]}')),
    ('one compared frame more at the end', run(frames=FRAMES + [EXTRA]), (True, HALTED, HALTED, [0] * 5),
     (False, FRAMES, FRAMES + [EXTRA], f' / {EXTRA}')),
]


def written(tmp, files_b):
    for name, files in (('a', run()), ('b', files_b)):
        for file, lines in files.items():
            path = Path(tmp) / name / file
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('\n'.join(lines) + '\n')
    return Path(tmp) / 'a', Path(tmp) / 'b'


def run_pair(files_b):
    with tempfile.TemporaryDirectory() as tmp:
        a, b = written(tmp, files_b)
        return subprocess.run([sys.executable, RACING_PAIR, a, b], capture_output=True, text=True).returncode


def compared(files_b):
    with tempfile.TemporaryDirectory() as tmp:
        a, b = written(tmp, files_b)
        return rp.compare_positions(a, b), rp.compare_frames(a, b)


def stall(line, state, x=-14360.0, y=-788.0):
    """A plant stall line, x and y the commanded steps past each wall (far from both by default)."""
    return (f'[00:00:00.0000]  [INFO] mcu/gpioPortB.plant: stall {line} {state}: carriage 1.0000 1.0000 mm; steps past '
            f'the X wall {x:.1f} / {x:.1f}, past the Y wall {y:.1f} / {y:.1f} (reference / commanded)')


# replies as (address, command, data): a stray byte, the 11 01s, an 11 04 reply (2 data bytes) before the homing
# 11 02, the 11 02s, other frames, 0x81's 11 03 and its next 11 02
REPLIES = [(0x81, 0x11, 1), (0x82, 0x11, 1), (0x81, 0x11, 2, 0), (0x81, 0x11, 2), (0x82, 0x11, 2), (0x83, 0x0c, 0),
           (0x81, 0x0c, 0x0b), (0x82, 0x0c, 0x0b), (0x81, 0x11, 3), (0x81, 0x11, 2), (0x82, 0x06, 0)]
WINDOWS = {0x81: range(4, 10), 0x82: range(5, 12)}
BUTTONS_ADD = ['buttons_add oid=13 pos=0 pin=PA5 pull_up=0', 'buttons_add oid=13 pos=1 pin=PB11 pull_up=0',
               'buttons_add oid=13 pos=2 pin=PB12 pull_up=0']
FALL = [('y', 5.0), ('x', 5.0)]  # an approach's lows on the retract, y first
ON_RETRACT = (FALL, None)
# the mcu.rx.txt lines each approach's intermediate takes in condition_run
LINES = {'y_fast': (3, 4), 'y_slow': (7, 8), 'x_fast': (12, 13), 'x_slow': (16, 17)}


def buttons(*states):
    return [f'buttons_state oid=13 ack_count=8 state={bytes(s)!r}' for s in states]


def after_trigger(value):
    """An approach's two buttons oid 13 lines after its trigger's both-high state: the intermediate value and its
    retransmit with the next state, or for None the next state at once and a line of another kind."""
    return buttons([value], [value, 0x60]) if value else buttons([0x60]) + ['clock clock=5']


def trigger(oid, clock):
    return f'trsync_state oid={oid} can_trigger=0 trigger_reason=1 clock={clock}'


def condition_run(y_fast=ON_RETRACT, y_slow=ON_RETRACT, x_fast=ON_RETRACT, x_slow=ON_RETRACT):
    """A run's plant log, replies and mcu.rx.txt: a start-up glitch far from both walls, then the four approaches,
    each as (its lows as (line, commanded steps past its wall) in order, the intermediate value buttons oid 13
    reports after its trigger or None), or None for an approach the plant log lacks."""
    log = [stall(line, state) for line, state in (('y', 'high'), ('x', 'high'), ('x', 'low'), ('y', 'low'))]
    for spec, wall, high in ((y_fast, 'y', 18.0), (y_slow, 'y', 11.0), (x_fast, 'x', 18.0), (x_slow, 'x', 12.0)):
        if spec:
            log += [stall(line, state, **{wall: past}) for line, state, past in
                    [('x', 'high', high), ('y', 'high', high)] + [(line, 'low', past) for line, past in spec[0]]]
    value = {name: spec[1] if spec else None for name, spec in
             (('y_fast', y_fast), ('y_slow', y_slow), ('x_fast', x_fast), ('x_slow', x_slow))}
    # each fast trigger's zero-clock repeat follows it, as in stock runs; the cutter check's lone PB11 at the end is not
    # the homing's intermediate
    rx = [trigger(10, 500), trigger(10, 0), *buttons([0x66]), *after_trigger(value['y_fast']),
          trigger(10, 700), *buttons([0x66]), *after_trigger(value['y_slow']),
          trigger(7, 1000), trigger(7, 0), *buttons([0x66]), *after_trigger(value['x_fast']),
          trigger(7, 2000), *buttons([0x66]), *after_trigger(value['x_slow']), *buttons([0x62], [0x62, 0x60])]
    return {'mcu.renode.log': '\n'.join(log), 'mcu.txt': '\n'.join(BUTTONS_ADD), 'mcu.rx.txt': '\n'.join(rx),
            'rs485.rx': b'\x00' + b''.join(bytes([0xF7, r[0], len(r) + 1, 0, *r[1:], 0]) for r in REPLIES)}


CONDITIONS = [
    # (name, condition_run's approaches, the bits for 0x81 and 0x82 and the approaches that differ from one whose lines
    # fell on the retract with y first and no intermediate, or None where it must raise ValueError)
    ('11 02 first', {'x_slow': ([('x', 12.0), ('y', 12.0)], 0x64)},
     (1, 1, {'x_slow': (0x04, False, LINES['x_slow'])})),
    ('the retract first', {'x_slow': ([('y', 6.0), ('x', 6.0)], 0x62)},
     (0, 0, {'x_slow': (0x02, True, LINES['x_slow'])})),
    ('the retract first, both lows within one poll', {'x_slow': ([('y', 6.0), ('x', 6.0)], None)}, (0, 0, {})),
    ('11 02 first on 0x81 only, the retract first on 0x82', {'x_slow': ([('x', 12.0), ('y', 6.0)], 0x64)},
     (1, 0, {'x_slow': (0x04, False, LINES['x_slow'])})),
    ('Y slow, both lows within one poll', {'y_slow': ([('y', 6.0), ('x', 6.0)], None)}, (0, 0, {})),
    ('Y slow, y first, intermediate sampled', {'y_slow': (FALL, 0x62)},
     (0, 0, {'y_slow': (0x02, True, LINES['y_slow'])})),
    ('Y slow, x first', {'y_slow': ([('x', 6.0), ('y', 6.0)], 0x64)},
     (0, 0, {'y_slow': (0x04, True, LINES['y_slow'])})),
    ('X fast, y first, intermediate sampled', {'x_fast': (FALL, 0x62)},
     (0, 0, {'x_fast': (0x02, True, LINES['x_fast'])})),
    ('X fast, both lows within one poll', {'x_fast': (FALL, None)}, (0, 0, {})),
    ('Y fast, x first, intermediate sampled', {'y_fast': ([('x', 5.0), ('y', 5.0)], 0x64)},
     (0, 0, {'y_fast': (0x04, True, LINES['y_fast'])})),
    ('no X slow approach', {'x_slow': None}, None),
    ('no Y slow approach', {'y_slow': None}, None),
]


def condition(files):
    with tempfile.TemporaryDirectory() as tmp:
        for name, content in files.items():
            path = Path(tmp) / name
            if isinstance(content, bytes):
                path.write_bytes(content)
            else:
                path.write_text(content + '\n')
        try:
            c = rp.stall_flag_condition(Path(tmp))
        except ValueError:
            return None
        assert c['oid13'] == c['oid13_approaches']['x_slow']
        return c[0x81][0], c[0x82][0], c['oid13_approaches'], c[0x81][1], c[0x82][1]


def check_run(run):
    """stall_flag_condition against the run's replies and buttons, every approach's intermediate included."""
    c = rp.stall_flag_condition(run)
    replies = diff.frames((run / 'rs485.rx').read_bytes())
    carried = {addr: {replies[i][3] & 1 for i in c[addr][1] if replies[i][1] == addr} for addr in (0x81, 0x82)}
    mask = sum(1 << int(pos) for pos in re.findall(r'^buttons_add oid=13 pos=(\d+) pin=PB1[12] ',
                                                     (run / 'mcu.txt').read_text(errors='replace'), re.M))
    rx = (run / 'mcu.rx.txt').read_text(errors='replace').splitlines()
    ok, shown = all(carried[addr] == {c[addr][0]} for addr in carried), []
    for name, (bit, absent_ok, lines) in c['oid13_approaches'].items():
        seen = {s & mask for i in lines for s in ast.literal_eval(rp.BUTTONS.match(rx[i])[1])
                if s & mask not in (0, mask)}
        ok &= seen == {bit} if lines else absent_ok
        shown.append(f'{name} 0x{bit:02x}{" or absent" if absent_ok else ""} seen {sorted(seen) if lines else "none"}')
    print(f'{"ok  " if ok else "FAIL"} {run}: ' + ', '.join(f'0x{addr:02x} bit {c[addr][0]} over frames '
          f'{c[addr][1].start}-{c[addr][1].stop - 1}, its replies {sorted(carried[addr])}' for addr in carried)
          + '; oid 13: ' + ', '.join(shown))
    return ok


failed = 0
for name, files_b, status in CASES:
    code = run_pair(files_b)
    failed += code != status
    print(f'{"ok  " if code == status else "FAIL"} {name}: exit {code} (want {status})')
for name, files_b, want_positions, want_frames in COMPARED:
    got_positions, got_frames = compared(files_b)
    ok = (got_positions, got_frames) == (want_positions, want_frames)
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} compare_positions and compare_frames, {name}: {got_positions[0]} '
          f'{got_positions[3]}, {got_frames[0]} {got_frames[3]!r}')
for name, approaches, want in CONDITIONS:
    got = condition(condition_run(**approaches))
    if want:
        expected = {name: (0x02, True, ()) for name in LINES} | want[2]
        want = (want[0], want[1], expected, WINDOWS[0x81], WINDOWS[0x82])
    failed += got != want
    print(f'{"ok  " if got == want else "FAIL"} stall flag, {name}: {got} (want {want})')
for run in sys.argv[1:]:
    failed += not check_run(Path(run))
sys.exit(failed > 0)
