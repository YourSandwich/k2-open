"""Self-test for renode/filament_path.py: the model driven through the box flows of a filament change, each actuator
sequence as the stock CFS image runs it (notes/cfs_feed.decode.md, 3) and each extruder move as the host sends
it (notes/protocol/box_wrapper.md), checked against the stock bounds the acceptance list names.

usage: python3 tests/emulator/filament_path_selftest.py
"""
import math
import os
import socket
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).with_name('renode')))
import cfs_peripherals as cp
import filament_path as fp

DT = 0.001
G = fp.GEOMETRY
PARKED = G['hub_sensor'] - 10  # behind the hub sensor, where a pull-back leaves a front


class Sim:
    """The model, the toolhead's queue of extruder moves, and the firmware's hub speed set open-loop: the image's
    first pulse lands on target at the model's 50 rps full drive."""

    def __init__(self, *fronts):
        self.m = fp.Model([fp.Strand(f) if f is not None else None for f in fronts] + [None] * (4 - len(fronts)))
        self.moves, self.t = [], 0.0

    def hub(self, speed, forward=True):
        # FUN_080110cc: pulse (255 - speed) * 50000 / 255 ns at PSC 0, CAR 5999, 120 MHz; 0 stops with the brake
        cv = min(6000, max(2, int((255 - speed) * 50000 / 255 * 120 / 1000)))
        self.m.hub_pwm(cv, 5999)
        self.m.hub_pins(forward, speed == 0)

    def feeder(self, slot, direction):
        self.m.feeder(slot, *{1: (1, 0), -1: (0, 1), 0: (1, 1)}[direction])

    def move(self, mm, mm_per_s):
        self.moves.append([mm, mm_per_s])

    def run(self, seconds, until=lambda: False, each=None):
        """Steps until `until` holds or `seconds` pass; returns whether it held."""
        end = self.t + seconds
        while self.t < end - 1e-9:
            if until():
                return True
            if self.moves:
                mm, rate = self.moves[0]
                d = math.copysign(min(abs(mm), rate * DT), mm)
                self.m.extrude(d)
                self.moves[0][0] -= d
                if abs(self.moves[0][0]) < 1e-9:
                    self.moves.pop(0)
            self.m.step(DT)
            self.t += DT
            if each:
                each()
        return until()

    def front(self, slot=0):
        return self.m.strands[slot].front(G['rest'])

    def b(self):
        return self.m.active().b


def stall_watch(sim, seconds):
    """Time until the firmware's wheel stall rule fires: 25 consecutive 20 ms passes with < 0.01 mm forward."""
    start, last, passes = sim.t, sim.m.wheel, 0
    while sim.t - start < seconds:
        sim.run(0.02)
        passes = passes + 1 if sim.m.wheel - last < 0.01 else 0
        last = sim.m.wheel
        if passes >= 25:
            return sim.t - start
    return None


def stage0(sim, slot=0):
    """FUN_080044ce: feeder [1] + hub [5] to the hub sensor (7 s), the wheel down 20 mm (2 s), hub [3] for 3.2 s."""
    sim.feeder(slot, 1)
    sim.hub(155)
    t0 = sim.t
    at_hub = sim.run(7.0, lambda: sim.m.hub_sensor(slot))
    sim.run(0.1)  # 10 x 10 ms debounce
    hub_time = sim.t - t0
    w0, t1 = sim.m.wheel, sim.t
    wheel = sim.run(2.0, lambda: sim.m.wheel - w0 >= 20.0)
    wheel_time = sim.t - t1
    sim.feeder(slot, 0)
    sim.hub(200)
    sim.run(3.2)
    return at_hub, hub_time, wheel, wheel_time, sim.t - t0


def stage4_to_pa11(sim):
    t0 = sim.t
    hit = sim.run(25.0, sim.m.pa11)
    return hit, sim.t - t0


def load(reaction=0.02, sim=None, slot=0):
    """Stages 0 and 4, the PA11 hook after `reaction` s, stage 6 and stage 8; returns the sim and the pushes used."""
    sim = sim or Sim(PARKED)
    stage0(sim, slot)
    stage4_to_pa11(sim)
    sim.run(reaction)
    sim.move(5, 1)                                  # extrude_process_stage7: G0 E5 F60
    sim.run(3.0, lambda: sim.m.buffer()[0])         # stage 6 in the stage 4 loop: until full, 10 x 1 ms
    sim.run(0.01)
    sim.hub(0)
    for push in range(1, 7):                        # box_extrude_material_stage8: G0 E9 F180, 1 s, stage 7
        sim.move(9, 3)
        sim.run(1.0)
        w0 = sim.m.wheel
        sim.hub(150)
        sim.run(0.3, lambda: sim.m.wheel - w0 > 3.0)
        sim.hub(0)
        sim.run(30.0, lambda: not sim.moves)        # M400
        sim.run(0.5)
        if not sim.m.buffer()[0]:
            return sim, push
    return sim, None


def follow(sim, seconds, rate, watch=lambda: None):
    """PRINT mode: the hub at [2] from 'empty' until 'full' (cfs_feed.decode.md, 3); returns the longest episode."""
    sim.move(rate * seconds, rate)
    state = {'start': None, 'longest': 0.0}

    def each():
        watch()
        full, empty = sim.m.buffer()
        if empty and state['start'] is None:
            state['start'] = sim.t
            sim.hub(100)
        elif full and state['start'] is not None:
            state['longest'] = max(state['longest'], sim.t - state['start'])
            state['start'] = None
            sim.hub(0)
    sim.run(seconds, each=each)
    return state['longest']


def buffer_retrude(sim):
    """FUN_08004c9a: hub reverse [7] until 'empty' for 10 x 1 ms, at most 5 s."""
    sim.hub(80, forward=False)
    ok = sim.run(5.0, lambda: sim.m.buffer()[1])
    sim.run(0.01)
    sim.hub(0)
    return ok


def unload(sim, slot=0, push=8, final=True):
    """After the cut: move_to_cut's retract and push/pull and the tool change's check_and_extrude(push) (box_end runs
    none: push 0), three BUFFER retrudes each with Tn_Extrude(Tn_retrude -10), a fourth, then G0 E-10 F60 queued and
    the MATERIAL pull-back sent at once, as stock sends them (box_wrapper.py:2984-2988), or the pull-back alone without
    final. Returns whether the four retrudes reached "empty", the cut end and PA11 at the fourth, and the pull-back's
    (ok, seconds)."""
    for mm, rate in ((-2, 6), (7, 6), (-7, 5)) + (((push, 5),) if push else ()):
        sim.move(mm, rate)
    sim.run(30.0, lambda: not sim.moves)
    ok = True
    for _ in range(3):
        ok = ok and buffer_retrude(sim)
        sim.move(-10, 10)
        sim.run(30.0, lambda: not sim.moves)
    ok = ok and buffer_retrude(sim)
    end, made = sim.front(slot), sim.m.pa11()
    if final:
        sim.move(-10, 1)
    return ok, (end, made), material_retrude(sim, slot)


def material_retrude(sim, slot=0):
    """FUN_08004c5a: hub reverse [7], feeder rewind 200 ms later, until the hub sensor reads clear 5 x 20 ms, 40 s."""
    t0 = sim.t
    sim.hub(80, forward=False)
    sim.run(0.2)
    sim.feeder(slot, -1)
    ok = sim.run(39.8, lambda: not sim.m.hub_sensor(slot))
    sim.run(0.1)
    sim.run(0.3)
    sim.hub(0)
    sim.feeder(slot, 0)
    return ok, sim.t - t0


checks = []

sim = Sim(PARKED)
at_hub, hub_time, wheel, wheel_time, total = stage0(sim)
checks.append((f'stage 0: hub sensor in {hub_time:.2f} s of 7 s', at_hub and hub_time < 7.0))
checks.append((f'stage 0: wheel 20 mm in {wheel_time:.2f} s of 2 s', wheel and wheel_time < 2.0))
checks.append((f'stage 0 whole: {total:.2f} s, inside the host 15 s', total < 15.0))
checks.append(('wheel counts fall with forward feed',
               sim.m.wheel > 0 and sim.m.counts() == -int(round(sim.m.wheel / fp.MM_PER_COUNT)) % fp.COUNTS))
hit, t4 = stage4_to_pa11(sim)
checks.append((f'stage 4: PA11 in {t4:.2f} s of 25 s', hit and t4 < 25.0))
window = stall_watch(sim, 10.0) or 0.0
checks.append((f'point 1: wheel stall rule fires {window:.2f} s after PA11, >= 3 x 1.01 s', window >= 3.03))
checks.append(('point 1: hub stalled against the idle gears, no FG', sim.m.rps == 0.0 and sim.b() == G['b_max']))

for reaction in (0.02, 1.01, 2.5, 2.95):
    sim, pushes = load(reaction)
    checks.append((f'point 2: stage 8 leaves "full" in {pushes} of 6 pushes, frame {reaction} s after PA11',
                   pushes is not None))

sim, _ = load()
for rate in (9.58, 7.2):
    longest = follow(sim, 60.0, rate)
    checks.append((f'print follow at {rate} mm/s: longest free episode {longest:.2f} s of 10 s', 0 < longest < 10.0))
checks.append(('print follow: slot A material and hub sensors stay made', sim.m.material(0) and sim.m.hub_sensor(0)))
w0 = sim.m.wheel
follow(sim, 100 / 6.0, 6.0)
checks.append((f'flush: wheel moved {sim.m.wheel - w0:.1f} mm for 100 mm extruded, >= 10', sim.m.wheel - w0 >= 10.0))

sim, _ = load()
follow(sim, 100 / 6.0, 6.0)  # the flush after a load brings the front to the nozzle
sim.run(30.0, lambda: not sim.moves)
gears = G['gears']
sim.m.cut()
checks.append(('cut: the strand ends at the cutter, the piece below stays', abs(sim.front() - G['cutter']) < 1e-6
               and len(sim.m.pieces) == 1))
retrudes, (end, made), (ok, took) = unload(sim)
checks.append(('point 3: four BUFFER retrudes reach "empty" within 5 s each', retrudes))
checks.append((f'point 3: at the fourth BUFFER the cut end is {end - gears:.1f} mm into the gears, PA11 made',
               end > gears and made))
checks.append((f'point 4: MATERIAL pull-back under the final 10 mm in {took:.1f} s of 40 s', ok and took < 40.0))
checks.append(('unload: PA11 clear at the end (else key863)', not sim.m.pa11()))

sim, _ = load()
follow(sim, 100 / 6.0, 6.0)
sim.run(30.0, lambda: not sim.moves)
sim.m.cut()
retrudes, (end, made), (ok, took) = unload(sim, push=0)
checks.append((f'box_end\'s unload (no 8 mm push): four BUFFER retrudes reach "empty", cut end {end - gears:.1f} mm '
               f'into the gears at the fourth, MATERIAL in {took:.1f} s, PA11 clear',
               retrudes and end > gears and made and ok and not sim.m.pa11()))

# pulled back without a cut, the strand holds in the gears: only a cut end slips through
sim, _ = load()
follow(sim, 100 / 6.0, 6.0)
sim.run(30.0, lambda: not sim.moves)
sim.m.cut()
_, _, (ok, took) = unload(sim, final=False)
checks.append((f'interim rule: a cut end in idle gears slips through, MATERIAL in {took:.1f} s', ok and took < 40.0))
sim, _ = load()
follow(sim, 100 / 6.0, 6.0)
sim.run(30.0, lambda: not sim.moves)
sim.m.cut()
front = sim.front()
sim.move(5, 1)
sim.hub(80, forward=False)
sim.run(3.0)
sim.hub(0)
checks.append((f'interim rule: gears pushing hold a cut strand against the hub, front {sim.front() - front:+.1f} mm',
               sim.front() - front > -1.0))
sim = Sim(PARKED, None, PARKED)
load(sim=sim)
follow(sim, 100 / 6.0, 6.0)
sim.run(30.0, lambda: not sim.moves)
sim.m.cut()
flags = [s.cut_end for s in sim.m.strands if s is not None]
short = Sim(PARKED)
stage0(short)
stage4_to_pa11(short)
short.m.cut()
checks.append((f'interim rule: the cut flags only the strand past the cutter: A, parked C {flags}, one short of '
               f'the cutter {short.m.strands[0].cut_end}', flags == [True, False] and not short.m.strands[0].cut_end))
sim, _ = load()
follow(sim, 100 / 6.0, 6.0)
sim.run(30.0, lambda: not sim.moves)
sim.m.cut()
unload(sim, push=0)
load(sim=sim)
head = sim.front()
ok, took = material_retrude(sim)
checks.append((f'interim rule: a cut slot pulled back and reloaded {head - gears:.1f} mm into the gears, short of the '
               f'nozzle, slips on the next pull-back in {took:.1f} s', gears < head < G['nozzle'] and ok))
for name, extra in (('an uncut strand', 0.0), ('a cut strand extruded through the nozzle again', 60.0)):
    sim, _ = load()
    follow(sim, 100 / 6.0, 6.0)
    sim.run(30.0, lambda: not sim.moves)
    if extra:
        sim.m.cut()
        follow(sim, extra / 6.0, 6.0)
        sim.run(30.0, lambda: not sim.moves)
    _, _, (ok, _) = unload(sim, push=0)
    checks.append((f'interim rule: {name} stalls the pull-back against the gears', not ok))

sim, ok, pieces = Sim(PARKED, None, PARKED, PARKED), True, []
for slot in (0, 2, 3):  # the Benchy's slots, each cut and unloaded before the next loads
    others = [(i, s.pos) for i, s in enumerate(sim.m.strands) if s is not None and i != slot]
    load(sim=sim, slot=slot)
    ok = ok and sim.m.active() is sim.m.strands[slot] and others == [(i, sim.m.strands[i].pos) for i, _ in others]
    follow(sim, 100 / 6.0, 6.0)
    sim.run(30.0, lambda: not sim.moves)
    sim.m.cut()
    pieces.append([list(p) for p in sim.m.pieces])
    retrudes, _, (back, _) = unload(sim, slot)
    ok = ok and retrudes and back and sim.m.active() is None and not sim.m.pa11()
checks.append((f'slots A, C, D in turn: each loads with the others still, is cut and unloads, parking off the hub; '
               f'pieces {pieces}', ok and pieces == [[[G['cutter'], G['nozzle']]]] * 3))

sim = Sim(PARKED)
stage0(sim)
stage4_to_pa11(sim)
sim.hub(0)
checks.append(('point 3: BUFFER retrude with a free end times out (0x13)',
               sim.front() < gears and not buffer_retrude(sim)))

sim = Sim(G['feeder'] + 5)
ok = True
for _ in range(3):  # FUN_080055b0 pretension: feeder alone to the hub sensor and back, 10 s each way
    sim.feeder(0, 1)
    ok = ok and sim.run(10.0, lambda: sim.m.hub_sensor(0))
    sim.feeder(0, -1)
    ok = ok and sim.run(10.0, lambda: not sim.m.hub_sensor(0))
sim.feeder(0, 0)
checks.append(('pretension: 3 cycles to the hub sensor and back, 10 s each way', ok))

sim = Sim(PARKED)
sim.feeder(0, 1)
sim.hub(155)
sim.run(7.0, lambda: sim.m.hub_sensor(0))
w0 = sim.m.wheel
sim.run(2.0, lambda: sim.m.wheel - w0 >= 20.0)
sim.feeder(0, 0)
sim.hub(120)
turns0 = sim.m.turns
sim.run(20.0)
checks.append((f'preload: margin estimation feeds {sim.m.wheel:.0f} mm in 20 s, under 1250, no stall',
               sim.m.wheel < 1250 and sim.m.turns - turns0 > 0.99 * 120 * 50 / 255 * 20))
checks.append((f'preload: front {sim.front():.0f} short of the gears {gears:.0f}', sim.front() < gears))
ok, took = material_retrude(sim)
checks.append((f'preload: closing pull-back in {took:.1f} s of 40 s', ok and took < 40.0))

sim = Sim(PARKED, PARKED)
stage0(sim)
sim.feeder(1, 1)
sim.run(5.0)
volts = [sim.m.idet(1) for _ in range(5)]
checks.append(('merge: a second front stops at the hub, its feeder current steady', sim.m.strands[1].pos <= G['hub']
               and max(volts) == min(volts)))
sim.feeder(1, 0)
sim.feeder(0, 1)
sim.run(0.1)
volts = [sim.m.idet(0) for _ in range(12)]
windows = [volts[i:i + 5] for i in range(8)]
checks.append(('feeder current: every 5-sample window spreads >= 0.05 V with one mean (FUN_0800fcdc)',
               all(max(w) - min(w) >= 0.05 for w in windows) and len({round(sum(w), 9) for w in windows}) == 1))
sim.m.strands[0].jam = True
sim.run(0.1)
volts = [sim.m.idet(0) for _ in range(5)]
checks.append(('feeder current: a jammed strand reads steady', max(volts) - min(volts) < 0.05))

sim = Sim()
sim.hub(200)
sim.run(0.5)
edges, level, counts = 0, sim.m.fg(), []
for _ in range(25):  # the 40 ms FG windows of the hub loop (cfs_feed.decode.md, 1)
    start = edges
    for _ in range(40):
        sim.run(DT)
        if level and not sim.m.fg():
            edges += 1
        level = sim.m.fg()
    counts.append(edges - start)
rps = sum(counts) / len(counts) * 1000 / 40 / 6
checks.append((f'FG: firmware rps {rps:.1f} at [3], target {200 * 50 / 255:.1f}', abs(rps - 200 * 50 / 255) < 1.0))

skew = 9.58 * 1.0  # the fastest extrusion of any flow, 1 s of bridge skew
v3 = 200 * G['rps_full'] / 255 * G['mm_per_rev']
overshoot = v3 * 0.01 + v3 * G['tau_brake']  # the 10 ms debounce, then the brake's decay
margins = (G['rest'] - G['empty'], G['full'] - G['rest'], G['empty'], G['b_max'] - G['full'] - overshoot)
checks.append((f'point 6: buffer margins {", ".join(f"{m:.1f}" for m in margins)} mm exceed {skew:.1f} mm of skew',
               min(margins) > skew))

sim, _ = load()
sim.m.strands[0].length = sim.m.strands[0].pos + 40.0  # 40 mm of spool left behind the material sensor
order = []


def watch():
    for name, made in (('material', sim.m.material(0)), ('hub sensor', sim.m.hub_sensor(0)), ('PA11', sim.m.pa11())):
        if not made and name not in order:
            order.append(name)


follow(sim, 300.0, 9.58, watch)
checks.append((f'runout: the tail clears {", ".join(order)} in that order',
               order == ['material', 'hub sensor', 'PA11']))


# the CFS-side glue: the ports and wheel as cfs_healthy builds them, Renode's GPIO ports and scheduler faked


class FakeGpio:
    def __init__(self):
        self.calls = []

    def OnGPIO(self, pin, level):
        self.calls.append((pin, level))


class FakeMachine:
    def __init__(self):
        self.gpio = {'D': FakeGpio(), 'E': FakeGpio()}

    def __getitem__(self, name):
        return self.gpio[name[-1]]


def glue(*fronts):
    cp.healthy('harness-cfs1-000000', 25.0, 40.0, 0x00, 0)
    pending, events = [], []
    machine = FakeMachine()
    model = fp.Model([fp.Strand(f) for f in fronts] + [None] * (4 - len(fronts)))
    cfs = fp.Cfs(machine, model, lambda seconds, fn: pending.append(fn), cp, events.append)

    def run(seconds):
        for _ in range(int(round(seconds / fp.STEP))):
            pending.pop(0)()
    return cfs, machine, events, run


cfs, machine, events, run = glue(PARKED)
cfs.write_d(0x10, 1 << 2)                       # BOP: IN1 of slot A set, IN2 clear: forward
forward = cfs.model.feed[0] == 1
cfs.write_d(0x10, 1 << 3)                       # both set: the stop's brake
brake = cfs.model.feed[0] == 0
cfs.write_d(0x14, 1 << 2)                       # BC: IN1 clear, IN2 set: rewind
checks.append(('glue: port D BOP/BC writes reach feeder A as forward, brake, rewind',
               forward and brake and cfs.model.feed[0] == -1))
cp.write('E', 0x10, 1 << 4)                     # PE4 1: brake
braked = cfs.model.brake
cp.write('E', 0x14, 1 << 4)
cp.write('E', 0x10, 1 << 3)                     # PE4 released, PE3 high: forward
checks.append(('glue: PE3/PE4 latch writes reach the hub as brake, then forward released',
               braked and not cfs.model.brake and cfs.model.forward))
cfs.write_timer(0x2C, 5999)
cfs.write_timer(0x3C, 1294)                     # FUN_080110cc's CV for speed 200
checks.append(('glue: TIMER0 CAR and CH2CV give the drive 1 - CV / (CAR + 1)',
               abs(cfs.model.duty - (1 - 1294 / 6000)) < 1e-9))
cfs.write_d(0x10, 1 << 2)
cfs.write_d(0x14, 1 << 3)                       # feeder A forward again
raw = [cfs.conversion(15) for _ in range(5)]
checks.append(('glue: ADC1 channel 15 is slot A\'s current, raw = V x 4096 / 3.3; other channels 0',
               max(raw) - min(raw) == round(0.08 * 4096 / 3.3) and cfs.conversion(7) == 0))
d0, e0 = len(machine.gpio['D'].calls), len(machine.gpio['E'].calls)
run(2.0)
hub_edges = [c for c in machine.gpio['E'].calls[e0:] if c[0] == 10]
checks.append(('glue: the hub sensor edge reaches PE10 once, low when made', hub_edges == [(10, False)]))
fg = [c for c in machine.gpio['E'].calls[e0:] if c[0] == 11]
checks.append((f'glue: FG toggles PE11 ({len(fg)} edges in 2 s at speed 200)',
               len(fg) > 0 and all(a[1] != b[1] for a, b in zip(fg, fg[1:]))))
cp.wheel.latch()
angle = cp.wheel.regs[3] << 7 | cp.wheel.regs[4] >> 1
checks.append(('glue: the MT6826S latches the model\'s wheel counts through wheel.source',
               angle == cfs.model.counts() and cfs.model.wheel > 0))
cfs.write_d(0x10, 1 << 3)                       # feeder A braked; the hub alone carries the strand to PA11
run(15.0)
pa11 = [e for e in events if e.startswith('pa11')]
checks.append((f'glue: PA11 reported through the log: {pa11}', pa11 == ['pa11 0', 'pa11 1']))
checks.append(('glue: actuator changes and output edges logged, FG left out',
               'feeder 0 1' in events and 'PE10 0' in events and not any(e.startswith('PE11') for e in events)))


# the bridge: the Cfs and Toolhead ends over real localhost sockets, each on its own fake clock, the pair's ahead


class Clock:
    def __init__(self, t):
        self.t = t

    def __call__(self):
        return self.t


def settle():
    time.sleep(0.01)  # loopback delivery


tmp = tempfile.TemporaryDirectory()
port_file = os.path.join(tmp.name, 'bridge.port')
pair_clock, cfs_clock, pair_log, pair_pending, gpio_a = Clock(100.0), Clock(10.0), [], [], FakeGpio()
head = fp.Toolhead(fp.Link(pair_clock, pair_log.append), cp.Port(), gpio_a,
                   lambda seconds, fn: pair_pending.append(fn), pair_log.append)
head.link.advertise(port_file)
cfs, machine, events, run = glue(PARKED)
cfs.link = fp.Link(cfs_clock, events.append, port_file)
extruded = []
cfs.model.extrude = extruded.append


def cfs_at(t):
    cfs_clock.t = t
    settle()
    run(fp.STEP)


def pair_at(t):
    pair_clock.t = t
    settle()
    pair_pending.pop(0)()


def steps(n, forward=True, reset=0x14):
    head.write(0x14 if forward else 0x10, 1 << 4)   # PB4 low forward, high back
    for _ in range(n):
        head.write(0x10, 1 << 5)                     # BOP: PB5 set
        head.write(0x10, 1 << 5)                     # set again: no edge
        head.write(reset, 1 << 5 if reset == 0x14 else 1 << 21)


steps(5)
steps(2, forward=False, reset=0x10)
checks.append((f'bridge: PB5 rising edges count signed by PB4, BC or BOP resets, repeats ignored ({head.steps})',
               head.steps == 3))
cfs_at(10.0)                                         # the CFS end advertises nothing: it finds the pair's port
pair_at(100.0)
first = gpio_a.calls[:]
cfs_at(10.001)                                       # offset 10.001 - 100.0 on the CFS end
got = [cfs.steps]
steps(4)
pair_at(100.5)
cfs_at(10.101)                                       # the CFS behind: dated 10.501 on its clock
got.append(cfs.steps)
steps(2)
pair_at(100.6)
cfs_at(11.001)                                       # the pair behind: dated 10.601
got.append(cfs.steps)
checks.append((f'bridge: the first message fixes each offset; counts apply on receipt, dated ahead or late {got}',
               first == [(11, True)] and got == [3, 7, 9]))
report = dict(zip(*[iter(next(e for e in reversed(events) if e.startswith('link ')).split()[1:])] * 2))
checks.append((f'bridge: the per-second report: lateness -0.4 s ahead, 0.4 s late {report}',
               report['got'] == '9' and report['n'] == '3' and abs(float(report['min']) + 0.4) < 1e-6
               and abs(float(report['max']) - 0.4) < 1e-6 and report['gaps'] == '0'))
steps(3)
pair_at(100.7)
settle()
cfs.link.socket.recvfrom(64)                         # lost
steps(3)
pair_at(100.8)
cfs_at(11.101)
checks.append((f'bridge: a lost count is carried by the next (gaps {cfs.link.gaps}), extruded '
               f'{sum(extruded) / fp.MM_PER_STEP:.0f} steps of 15', cfs.steps == 15 and cfs.link.gaps == 1
               and abs(sum(extruded) - 15 * fp.MM_PER_STEP) < 1e-9))
cfs_clock.t = 11.5
cfs.link.offer(1)                                    # PA11 made at 11.5, dated 101.5 on the pair
pair_at(101.0)
checks.append(('bridge: PA11 from the CFS is set low on receipt while the pair is behind',
               gpio_a.calls[-1] == (11, False) and pair_log[-1].endswith('pa11 1')))
cfs_clock.t = 11.6
cfs.link.offer(0)
settle()
head.link.socket.recvfrom(64)                        # the clear edge lost
seq = cfs.link.seq
cfs_clock.t = 11.62
cfs.link.offer(0)
quiet = cfs.link.seq == seq
cfs_clock.t = 11.66
cfs.link.offer(0)                                    # the heartbeat
pair_at(101.8)
checks.append(('bridge: a lost PA11 edge comes back with the 50 ms heartbeat, no sooner',
               quiet and cfs.link.seq == seq + 1 and gpio_a.calls[-1] == (11, True)))
gone = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
gone.bind(('127.0.0.1', 0))
lone = fp.Link(Clock(0.0), [].append)
lone.peer = gone.getsockname()
gone.close()
t0 = time.monotonic()
lone.offer(1)
lone.offer(2)
nobody = fp.Link(Clock(0.0), [].append, os.path.join(tmp.name, 'none.port'))
nobody.offer(1)
checks.append(('bridge: no listener or no advertised port: nothing raised, nothing waited for',
               lone.receive() == [] and nobody.seq == 0 and time.monotonic() - t0 < 0.1))
probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
probe.bind(('127.0.0.1', 0))
plain = fp.Toolhead(fp.Link(Clock(5.0), [].append), cp.Port(), FakeGpio(), lambda seconds, fn: None, [].append)
plain.link.peer, plain.steps = probe.getsockname(), 42
plain.poll()
settle()
checks.append(('lever: without one the message is the step count alone, as before', probe.recv(64) == b'1 5.000000 42'))
s = cfs.model.strands[0]
s.pos, s.b = G['nozzle'], G['rest']                  # the strand through to the nozzle, as after a load
head.cuts = 0                                        # as lever() sets it
head.cut(101.85)
pair_at(101.9)
cfs_at(11.8)
one = [list(p) for p in cfs.model.pieces]
head.cut(101.95)                                     # a second crossing at the cut just made
pair_at(102.0)
settle()
cfs.link.socket.recvfrom(64)                         # lost
pair_at(102.01)                                      # unchanged: nothing sent before the heartbeat
pair_at(102.06)
cfs_at(12.0)
cuts = [e.split(' at step')[0] for e in events if e.startswith('cut ')]
checks.append((f'lever: a crossing cuts on receipt, a lost one comes with the heartbeat, a second at the cut adds no '
               f'piece {cfs.model.pieces}', one == [[G['cutter'], G['nozzle']]] and cfs.model.pieces == one
               and cuts == ["cut 1, from the cutter's lever", "cut 2, from the cutter's lever"]
               and abs(s.front(G['rest']) - G['cutter']) < 1e-9
               and any(e.startswith('blade crossed at virtual 101.850000 s: cut 1') for e in pair_log)))

failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
