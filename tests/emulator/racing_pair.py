"""Compare two live G28 X Y runs on the sensorless x and y boards (K2_BOOT_SENSORLESS) by the racing-pair rule:
between two runs of one setup, host timing moves the stall trigger by up to one board decision, and with it what
klippy derives from the trigger; everything else agrees.

usage: racing_pair.py <run_a> <run_b>   (exit 1 when a sub-rule fails)
- (a) halted positions: each homing approach's stepper_position replies in mcu.rx.txt (stepper_x oid 5, stepper_y
  oid 8, as stock printer.cfg numbers them, paired in reply order) agree within TOL steps. A board decides a stall
  every 140 us, so an approach halts up to a decision earlier or later (seen between stock runs: 0 to 2).
- (b) motor frames: klippy's 06, 0c and 11 frames to 0x81 and 0x82 in rs485.log are the same frames in the same
  order among themselves; where they fall among the motion commands is host time against queued motion and is not
  compared.
- (c) after homing: M114's X and Y in userland/gcode.jsonl agree within TOL steps, since klippy derives the homed
  position from the trigger (seen: Y 3.787 against 3.800); the rest of the reply agrees exactly. The last
  stepper_position is the X slow approach's halt, which (a) judges.
compare_positions(a, b) and compare_frames(a, b) give (a)'s and (b)'s verdicts with their detail, for a gate that
reports them in its own words. stall_flag_condition(run) gives, for a gate comparing the x and y boards' replies, the
stall flag a run's own plant log says those replies carry after homing.
`python3 tests/emulator/racing_pair_selftest.py [<run dir>...]` checks the verdicts and the condition on synthetic runs,
and the condition on each run given against its replies.
"""
import ast, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import diff

TOL = 2
TOL_MM = TOL * 40 / 3200  # rotation_distance 40, 3200 steps per turn (printer.cfg [stepper_x], [stepper_y])
POSITION = re.compile(r'stepper_position oid=(5|8) pos=(-?\d+)$')
M114 = re.compile(r'X:(\S+) Y:(\S+) (.*)$')
# CoreXYPlant's stall lines: x is board 0x81's, read by mcu on PB11, y board 0x82's on PB12
PLANT_STALL = re.compile(r'gpioPortB\.plant: stall ([xy]) (high|low): .*; steps past the X wall -?[\d.]+ / (-?[\d.]+), '
                         r'past the Y wall -?[\d.]+ / (-?[\d.]+) ')
STALL_PINS = {'x': 'PB11', 'y': 'PB12'}
# stepper_x's and stepper_y's endstop trsyncs and the buttons oid, as stock printer.cfg numbers them
X_TRIGGER = re.compile(r'trsync_state oid=7 can_trigger=0 trigger_reason=1 clock=[1-9]')
Y_TRIGGER = re.compile(r'trsync_state oid=10 can_trigger=0 trigger_reason=1 clock=[1-9]')
# the homing approaches: (wall, 0 X or 1 Y; nth at it, 0 fast or 1 slow; its trigger)
APPROACHES = {'y_fast': (1, 0, Y_TRIGGER), 'y_slow': (1, 1, Y_TRIGGER), 'x_fast': (0, 0, X_TRIGGER),
              'x_slow': (0, 1, X_TRIGGER)}
BUTTONS = re.compile(r'buttons_state oid=13 ack_count=\d+ state=(b.*)$')


def positions(run):
    out, pair = [], {}
    for line in (run / 'mcu.rx.txt').read_text(errors='replace').splitlines():
        m = POSITION.match(line)
        if m:
            pair[m[1]] = int(m[2])
            if len(pair) == 2:
                out.append((pair['5'], pair['8']))
                pair = {}
    return out


def frames(run):
    out = []
    for line in (run / 'rs485.log').read_text(errors='replace').splitlines():
        p = line.split()
        if len(p) >= 3 and p[0][:1].isdigit() and p[1] == 'klippy' and p[2][:4] in ('f781', 'f782') \
                and p[2][8:10] in ('06', '0c', '11'):
            out.append(p[2])
    return out


def m114(run):
    for line in (run / 'userland/gcode.jsonl').read_text(errors='replace').splitlines():
        record = json.loads(line)
        if str(record.get('output', '')).startswith('X:'):
            return record['output']


def approach(stalls, wall, n):
    """Each stall line's first high and first low, as (index, commanded steps past the wall), from an approach's
    trigger at one wall (0 X, 1 Y): the nth group of stall highs within 50 commanded steps past it (0 fast, 1 slow)."""
    near = [state == 'high' and 0 < past[wall] < 50 for _, state, past in stalls]
    starts = [i for i, s in enumerate(near) if s and not (i and near[i - 1])]
    first = {}
    for i, (line, state, past) in enumerate(stalls[starts[n]:] if len(starts) > n else []):
        first.setdefault((line, state), (i, past[wall]))
    return first if len(first) == 4 else None


def intermediate(rx, trigger, mask):
    """The mcu.rx.txt indices from a trigger line on whose buttons oid 13 states hold the state between the two
    stall lines' falls (retransmits repeat it), () when both fall within one poll."""
    lines, value = [], None
    for i in range(trigger, len(rx)):
        m = BUTTONS.match(rx[i])
        if not m:
            continue
        states = ast.literal_eval(m[1])
        if value is None:
            changed = [s for s in states if s & mask != mask]
            if not changed:
                continue
            if not changed[0] & mask:
                break
            value = changed[0]
        if value not in states:
            break
        lines.append(i)
        if states[-1] != value:
            break
    return tuple(lines)


def stall_flag_condition(run):
    """The stall flag (STATE bit 0) the x and y boards' replies carry after homing, by the run's own plant log
    (notes/sensorless_homing.md, "The flag after homing: a stock race"). 11 02 freezes each board's flag,
    at 1 when it comes before the X retract's first step. From the X slow approach's trigger in mcu.renode.log (the
    second group of stall highs within 50 commanded steps past the X wall), each line's first low decides its board:
    1 while its commanded steps past the wall are still at least its high's, 0 once the retract has moved back.
    Returns {0x81: (bit, window), 0x82: (bit, window), 'oid13': (stall bit, absent_ok, lines), 'oid13_approaches':
    {'y_fast', 'y_slow', 'x_fast', 'x_slow': (stall bit, absent_ok, lines)}}, 'oid13' being x_slow's:
    - window, the range of diff.frames(rs485.rx) the board's replies carry the bit in: from its homing 11 02 reply
      (its first after its 11 01 reply) to one past its reply to its next 11 01 or 11 03, which the board builds
      before that frame's first evaluation, or to the end. rs485.rx holds no requests, so a lost reply to that frame
      would widen it.
    - per approach, from its trigger (the stall highs as above, the nth group at its wall; its endstop's nth trsync
      trigger in mcu.rx.txt): between the two lows mcu's buttons oid 13 holds the stall bit of the line falling
      second; absent_ok when both fell on the retract, which can bring them within one 2 ms poll (every approach's
      but X slow's always do: 11 02 comes after it); lines, the mcu.rx.txt indices from the trigger on whose states
      hold that intermediate state (retransmits repeat it), () when there is none."""
    stalls = [(m[1], m[2], (float(m[3]), float(m[4]))) for m in map(PLANT_STALL.search,
              (run / 'mcu.renode.log').read_text(errors='replace').splitlines()) if m]
    found = {name: approach(stalls, wall, n) for name, (wall, n, _) in APPROACHES.items()}
    missing = [name for name, first in found.items() if first is None]
    if missing:
        raise ValueError(f'{run}: no {", ".join(missing)} approach with both stall lines high and low in '
                         'mcu.renode.log')
    x = found['x_slow']
    bits = {line: int(x[line, 'low'][1] >= x[line, 'high'][1]) for line in STALL_PINS}

    replies = diff.frames((run / 'rs485.rx').read_bytes())

    def stall_mode_reply(f, addr, modes):
        return len(f) > 5 and f[1] == addr and f[2] == 4 and f[4] == 0x11 and f[5] in modes

    def window(addr):
        homing = next(i for i, f in enumerate(replies) if stall_mode_reply(f, addr, (1,)))
        start = next(i for i in range(homing, len(replies)) if stall_mode_reply(replies[i], addr, (2,)))
        end = next((i + 1 for i in range(start + 1, len(replies)) if stall_mode_reply(replies[i], addr, (1, 3))),
                   len(replies))
        return range(start, end)

    pins = {pin: 1 << int(pos) for pos, pin in re.findall(r'^buttons_add oid=13 pos=(\d+) pin=(PB1[12]) ',
                                                          (run / 'mcu.txt').read_text(errors='replace'), re.M)}
    mask = sum(pins.values())
    rx = (run / 'mcu.rx.txt').read_text(errors='replace').splitlines()

    def expected(first, trigger, n):
        second = max(STALL_PINS, key=lambda line: first[line, 'low'][0])
        on_retract = all(first[line, 'low'][1] < first[line, 'high'][1] for line in STALL_PINS)
        start = [i for i, line in enumerate(rx) if trigger.match(line)][n]
        return pins[STALL_PINS[second]], on_retract, intermediate(rx, start, mask)

    approaches = {name: expected(found[name], trigger, n) for name, (_, n, trigger) in APPROACHES.items()}
    return {0x81: (bits['x'], window(0x81)), 0x82: (bits['y'], window(0x82)), 'oid13': approaches['x_slow'],
            'oid13_approaches': approaches}


def compare_positions(a, b):
    """(a): whether two runs' halted positions agree, as many reports and each within TOL steps; with both runs'
    positions and each pair's spread in steps."""
    pa, pb = positions(a), positions(b)
    spreads = [max(abs(x[0] - y[0]), abs(x[1] - y[1])) for x, y in zip(pa, pb)]
    return len(pa) == len(pb) and all(spread <= TOL for spread in spreads), pa, pb, spreads


def compare_frames(a, b):
    """(b): whether two runs' motor frames are the same in the same order; with both runs' frames and the first
    difference as 'a / b' ('' for the shorter run's missing frame), None when they agree."""
    fa, fb = frames(a), frames(b)
    first = next((f'{x} / {y}' for x, y in zip(fa + [''] * len(fb), fb + [''] * len(fa)) if x != y), None)
    return fa == fb, fa, fb, first


def main():
    a, b = Path(sys.argv[1]), Path(sys.argv[2])
    halted, pa, pb, spreads = compare_positions(a, b)
    print(f'(a) halted positions, {len(pa)} / {len(pb)} reports')
    if len(pa) != len(pb):
        print('  FAIL: different number of reports')
    for i, (x, y, spread) in enumerate(zip(pa, pb, spreads)):
        print(f'  report {i}: {x} / {y}, spread {spread} {"ok" if spread <= TOL else "FAIL"}')
    ordered, fa, fb, first = compare_frames(a, b)
    print(f'(b) motor frames {len(fa)} / {len(fb)}: {"same order" if ordered else "FAIL: differ"}')
    if not ordered:
        print('  first difference:', first)
    ma, mb = m114(a), m114(b)
    xa, xb = M114.match(ma or ''), M114.match(mb or '')
    ok = (xa is not None and xb is not None and all(abs(float(xa[i]) - float(xb[i])) <= TOL_MM + 1e-9 for i in (1, 2))
          and xa[3] == xb[3])
    print(f'(c) after homing: M114 {ma!r} / {mb!r} (X, Y within {TOL_MM} mm): {"ok" if ok else "FAIL"}')
    fail = not (halted and ordered and ok)
    print('FAIL' if fail else 'pass')
    sys.exit(fail)


if __name__ == '__main__':
    main()
