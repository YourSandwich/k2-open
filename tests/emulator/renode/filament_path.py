# The CFS filament path as the stock CFS image and the toolhead see it (tests/emulator/filament_path.md). The core knows
# nothing of Renode: inputs set the actuators, step(dt) moves the filament by a fixed step of virtual time, and the
# outputs are read back. Every value in GEOMETRY is a harness input whose reason stands in filament_path.md ("Lengths").
# Runs in Renode's IronPython 2.7 and in CPython 3
# (filament_path_selftest.py).
from __future__ import division

import atexit
import math
import os
import socket
import sys
import threading
import traceback

try:
    import queue
except ImportError:  # IronPython 2.7
    import Queue as queue

if __name__ != 'filament_path':  # included by a Renode script: load as a module, so its hooks can import it
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import filament_path

MM_PER_COUNT = 7.88641e-4  # wheel scale, 0x3a4ebcd3 at 0x0800b8b8 (cfs_feed.decode.md, 2)
COUNTS = 32768             # MT6826 counts per turn (cfs_feed.decode.md, 2)
RIPPLE = (0.04, -0.04, 0.02, -0.02, 0.0)  # feeder current in V around its level, one step per conversion
INF = float('inf')

# positions in mm along a slot's path from its material sensor; the hub grip, the wheel and the buffer sit at the
# merge, 'hub'; speeds in mm/s, times in s, buffer levels in mm of slack
GEOMETRY = dict(feeder=20.0, hub_sensor=150.0, hub=170.0, pa11=1050.0, gears=1210.0, cutter=1243.0, nozzle=1283.0,
                feed_speed=30.0, mm_per_rev=2.0, rps_full=50.0, tau=0.020, tau_brake=0.010,
                empty=12.0, rest=26.0, full=40.0, b_max=66.0, level=1.0)


class Strand(object):
    """A slot's filament. pos is its head as it would lie with the buffer at rest; b the buffer's slack while the
    strand reaches past the hub, else None; length the filament behind the head, the spool included; cut_end whether
    its head is a cut end, from the cutter's split until the head is next extruded through the nozzle."""

    def __init__(self, pos, length=INF):
        self.pos, self.b, self.length, self.jam, self.cut_end = pos, None, length, False, False

    def tail(self):
        return self.pos - self.length

    def front(self, rest):
        return self.pos if self.b is None else self.pos - (self.b - rest)


class Model(object):
    def __init__(self, strands, geometry=GEOMETRY, angle0=0):
        self.g = dict(geometry)
        self.strands = list(strands)  # slots A-D: a Strand or None
        self.pieces = []              # [tail, front] of filament on the toolhead path that no slot holds
        self.feed = [0, 0, 0, 0]      # +1 forward, -1 rewind, 0 stopped
        self.duty, self.forward, self.brake = 0.0, True, True
        self.rps, self.turns, self.stalled = 0.0, 0.0, False
        self.e = 0.0                  # extruder mm since the last step
        self.wheel, self.angle0 = 0.0, angle0
        self.blocked = [False] * 4
        self.ripple = [0] * 4
        self.block_at, self.wheel_slip, self.nozzle_block = INF, False, False  # scenario faults

    # inputs
    def feeder(self, slot, in1, in2):
        # AT8236 IN1/IN2: 10 forward, 01 reverse, 11 brake, 00 coast (cfs_feed.decode.md, Datasheets)
        self.feed[slot] = 1 if (in1, in2) == (1, 0) else -1 if (in1, in2) == (0, 1) else 0

    def hub_pwm(self, cv, car):
        # the MS3791 enable is active low: the drive is the low part of the period (cfs_feed.decode.md, 1)
        self.duty = max(0.0, 1.0 - cv / (car + 1.0))

    def hub_pins(self, forward, brake):
        self.forward, self.brake = forward, brake

    def extrude(self, mm):
        self.e += mm

    def cut(self):
        c, rest = self.g['cutter'], self.g['rest']
        for s in self.strands:
            if s is not None and s.b is not None and s.front(rest) > c:
                cut = s.front(rest) - c
                self.pieces.append([c, c + cut])
                s.pos -= cut
                s.length -= cut
                s.cut_end = True
        for p in list(self.pieces):
            if p[0] < c < p[1]:
                self.pieces.append([c, p[1]])
                p[1] = c

    # outputs
    def material(self, slot):
        s = self.strands[slot]
        return s is not None and s.tail() <= 0.0 <= s.pos

    def hub_sensor(self, slot):
        s = self.strands[slot]
        return s is not None and s.tail() <= self.g['hub_sensor'] <= s.pos

    def pa11(self):
        p, s = self.g['pa11'], self.active()
        return s is not None and s.front(self.g['rest']) >= p or any(t <= p <= f for t, f in self.pieces)

    def buffer(self):
        """(full, empty), each true while its switch is made; both open while no strand reaches past the hub."""
        s = self.active()
        if s is None:
            return False, False
        return s.b >= self.g['full'], s.b <= self.g['empty']

    def fg(self):
        # six falling edges per revolution, the firmware's /6 (cfs_feed.decode.md, 1)
        return int(self.turns * 12) % 2 == 0

    def counts(self):
        # forward feed lowers the reading (cfs_feed.decode.md, 2)
        return (self.angle0 - int(round(self.wheel / MM_PER_COUNT))) % COUNTS

    def idet(self, slot):
        """One conversion of a feeder's current in V: a ripple while it runs, steady while it is blocked."""
        if self.feed[slot] and not self.blocked[slot]:
            self.ripple[slot] = (self.ripple[slot] + 1) % len(RIPPLE)
            return self.g['level'] + RIPPLE[self.ripple[slot]]
        return self.g['level']

    def active(self):
        return next((s for s in self.strands if s is not None and s.b is not None), None)

    # dynamics
    def step(self, dt):
        g = self.g
        if self.brake:
            self.rps *= math.exp(-dt / g['tau_brake'])
        else:
            target = g['rps_full'] * self.duty
            self.rps = target + (self.rps - target) * math.exp(-dt / g['tau'])
        hub = self.rps * g['mm_per_rev'] * dt * (1 if self.forward else -1)
        e, self.e = self.e, 0.0
        if self.nozzle_block:
            e = min(e, 0.0)
        self.stalled = False
        active = self.active()
        front = -INF
        for i, s in enumerate(self.strands):
            self.blocked[i] = False
            if s is None:
                continue
            if s is active:
                e, front = self.move_active(i, s, hub, e)
            else:
                self.move_parked(i, s, active, g['feed_speed'] * dt)
        self.move_pieces(e, front)
        if self.stalled:
            self.rps = 0.0
        self.turns += abs(self.rps) * dt

    def move_parked(self, i, s, active, feed_mm):
        """A strand short of the hub: only its feeder moves it, and only into a free merge."""
        u = self.feed[i] * feed_mm if s.tail() < self.g['feeder'] <= s.pos else 0.0
        if u and s.jam:
            self.blocked[i] = True
            return
        hub = self.g['hub']
        if active is not None and s.pos + u > hub:
            self.blocked[i] = True
            u = max(0.0, hub - s.pos)
        s.pos += u
        if s.pos > hub:
            s.b = self.g['rest']

    def move_active(self, i, s, u, e):
        """The strand past the hub: the hub moves it upstream of the buffer, the gears downstream once they grip it.
        Returns the extruder mm left for pieces (none when the gears held this strand) and the strand's front."""
        g, rest = self.g, self.g['rest']
        if s.tail() >= g['hub']:  # its end has left the hub: the rest is a piece on the toolhead path
            self.pieces.append([s.front(rest) - s.length, s.front(rest)])
            self.strands[i] = None
            return e, -INF
        if s.jam:
            self.stalled = u != 0.0
            self.blocked[i] = self.feed[i] != 0 and s.tail() < g['feeder']
            u = 0.0
        front = s.front(rest)
        if front <= g['gears']:  # a free end: the strand moves as one and the buffer rests, the end staying put
            if u > 0 and front + u > self.block_at:
                u = max(0.0, self.block_at - front)
                self.stalled = True
            s.pos, s.b = front, rest
        else:
            b = s.b + u - e
            if b > g['b_max']:  # nothing can push into a full buffer: the pushing side stalls or slips
                excess = b - g['b_max']
                if u > 0:
                    take = min(u, excess)
                    u, excess = u - take, excess - take
                    self.stalled = True
                e += excess
                b = g['b_max']
            elif b < 0.0:  # the strand is taut: gears pulling slip, a hub pulling back stalls
                # inferred, not measured: a hub pulls a cut strand back through the gears, and only a cut one
                through = s.cut_end and u < 0 and e <= 0
                if e > 0:
                    e = max(0.0, u + s.b)
                if s.b + u - e < 0.0 and not through:
                    u = e - s.b
                    self.stalled = True
                b = 0.0
            s.b = b
        s.pos += u
        if not self.wheel_slip:
            self.wheel += u
        over = s.front(rest) - g['nozzle']
        if over > 0:  # extruded through the nozzle
            s.pos -= over
            s.length -= over
            s.cut_end = False
        if s.pos < g['hub']:  # back behind the hub's grip: parked, only its feeder moves it and the merge is free
            s.b = None
        return (e if front <= g['gears'] else 0.0), s.front(rest)

    def move_pieces(self, e, front):
        """The gears move a piece they hold; a front pushes pieces ahead of it; past the nozzle filament leaves."""
        gears, nozzle = self.g['gears'], self.g['nozzle']
        for p in self.pieces:
            if p[0] < gears < p[1]:
                p[0] += e
                p[1] += e
        for p in sorted(self.pieces):
            if p[0] < front:
                p[1] += front - p[0]
                p[0] = front
            front = max(front, p[1])
        self.pieces = [[t, min(f, nozzle)] for t, f in self.pieces if t < nozzle]


# The CFS side in Renode: the hooks in filament_path.resc call the Cfs object below; schedule(seconds, fn) runs fn after
# that much of the CFS machine's virtual time.
FEEDERS = ((2, 3), (0, 1), (14, 15), (12, 13))  # IN1, IN2 on port D for slots A-D (cfs_feed.decode.md, 1)
CHANNELS = (15, 10, 1, 0)                       # ADC1 channel of each slot's current (cfs_feed.decode.md, 1)
STEP = 0.001
# board printer.cfg [extruder] 127-134: rotation_distance 6.9 over microsteps 16 of stepper.py's default 200 full steps
MM_PER_STEP = 6.9 / 3200
HEARTBEAT = 0.05  # the most a lost bridge message delays its value
cfs = None
head = None


class Cfs(object):
    def __init__(self, machine, model, schedule, ports, log=None):
        self.machine, self.model, self.schedule, self.log = machine, model, schedule, log
        self.port_d = ports.Port()
        self.port_e = ports.ports['E']
        self.pins = ()  # an observer on port E: it drives no pin (cfs_peripherals.Port)
        self.port_e.devices.append(self)
        self.hub = (True, True)
        self.cv, self.car = 0, 0
        ports.wheel.source = model.counts
        self.gpio = dict((name, machine['sysbus.gpioPort' + name]) for name in 'DE')
        self.levels, self.moves, self.pa11 = {}, [], None
        self.link, self.steps, self.cuts = None, 0, 0
        self.publish()
        schedule(STEP, self.step)

    def drive(self, pin):
        return None

    def changed(self):
        # PE3 high is forward, PE4 1 brakes (cfs_feed.decode.md, 1). PE4 is open drain, which Port.level reads as 0
        # once released without a pull-up, so both come from the output latch the image writes.
        hub = (bool(self.port_e.octl >> 3 & 1), bool(self.port_e.octl >> 4 & 1))
        if hub != self.hub:
            self.hub = hub
            self.model.hub_pins(*hub)
            self.note('hub forward %d brake %d' % hub)

    def write_d(self, offset, value):
        self.port_d.write(offset, value)
        octl = self.port_d.octl
        for slot, (in1, in2) in enumerate(FEEDERS):
            feed = self.model.feed[slot]
            self.model.feeder(slot, octl >> in1 & 1, octl >> in2 & 1)
            if self.model.feed[slot] != feed:
                self.note('feeder %d %d' % (slot, self.model.feed[slot]))

    def write_timer(self, offset, value):
        # TIMER0 CH2CV and CAR (GD32F30x TIMERx_CH2CV 0x3C, TIMERx_CAR 0x2C)
        if offset == 0x3C:
            self.cv = value & 0xFFFF
        elif offset == 0x2C:
            self.car = value & 0xFFFF
        else:
            return
        duty = self.model.duty
        self.model.hub_pwm(self.cv, self.car)
        if abs(self.model.duty - duty) > 0.01:
            self.note('hub duty %.3f' % self.model.duty)

    def conversion(self, channel):
        """ADC1's 12-bit result for a channel: the slot's feeder current, raw = V x 4096 / 3.3."""
        if channel not in CHANNELS:
            return 0
        return min(4095, int(round(self.model.idet(CHANNELS.index(channel)) * 4096 / 3.3)))

    def move(self, mm, mm_per_s):
        """An extruder move for the toolhead's stand-in, run at that rate after the queued ones."""
        self.moves.append([mm, mm_per_s])

    def step(self):
        if self.link:
            for value in self.link.receive():
                steps, _, cuts = value.partition('/')
                steps, cuts = int(steps), int(cuts or 0)
                self.model.extrude((steps - self.steps) * MM_PER_STEP)
                self.steps = steps
                while self.cuts < cuts:
                    self.cuts += 1
                    self.model.cut()
                    self.note("cut %d, from the cutter's lever at step %d" % (self.cuts, self.steps))
        if self.moves:
            mm, rate = self.moves[0]
            d = math.copysign(min(abs(mm), rate * STEP), mm)
            self.model.extrude(d)
            self.moves[0][0] -= d
            if abs(self.moves[0][0]) < 1e-9:
                self.moves.pop(0)
        self.model.step(STEP)
        self.publish()
        if self.link:
            self.link.offer(int(self.pa11))
        self.schedule(STEP, self.step)

    def publish(self):
        m = self.model
        full, empty = m.buffer()
        levels = {('E', 11): m.fg(), ('D', 8): not full, ('D', 9): not empty}  # switches pull low when made
        for slot in range(4):
            levels[('D', 7 - slot)] = not m.material(slot)
            levels[('E', 10 - slot)] = not m.hub_sensor(slot)
        for key, level in levels.items():
            if self.levels.get(key) != level:
                self.levels[key] = level
                self.gpio[key[0]].OnGPIO(key[1], level)
                if key != ('E', 11):  # the FG square wave would flood the log
                    self.note('P%s%d %d' % (key[0], key[1], level))
        pa11 = m.pa11()
        if pa11 != self.pa11:
            self.pa11 = pa11
            self.note('pa11 %d' % pa11)

    def note(self, text):
        if self.log:
            self.log(text)


class Link(object):
    """One end of the bridge between the CFS and pair processes (filament_path.md, "Two halves"): UDP on localhost that
    never blocks. A message is 'seq t value', t the sender's virtual time and value the latest of a running count, two
    as 'a/b', or a level. It is applied on receipt, as the receiver's other inputs arrive (RS485 frames, klippy's
    commands): held until its t, it would fall behind them by a lagging receiver's lag. The first message received
    fixes the offset between the two clocks, against which each one's lateness is reported, so a side behind its pacer
    shows."""

    def __init__(self, clock, log, peer_file=None):
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.bind(('127.0.0.1', 0))
        self.socket.setblocking(False)
        self.clock, self.log, self.peer_file = clock, log, peer_file
        self.peer, self.origin = None, None
        self.seq, self.seen, self.sent, self.got, self.sent_at = 0, 0, None, None, -INF
        self.late, self.gaps, self.drops, self.reported_at = [], 0, 0, 0.0

    def advertise(self, path):
        """Writes this end's port for the peer, whole or not at all: the peer may read it at any moment."""
        with open(path + '.tmp', 'w') as f:
            f.write(str(self.socket.getsockname()[1]))
        os.rename(path + '.tmp', path)

    def offer(self, value):
        """Sends value when it changed or a heartbeat is due; only the latest counts, so a lost message costs at most
        HEARTBEAT."""
        now = self.clock()
        if value == self.sent and now - self.sent_at < HEARTBEAT or not self.find_peer():
            return
        self.seq, self.sent, self.sent_at = self.seq + 1, value, now
        try:
            self.socket.sendto(('%d %.6f %s' % (self.seq, now, value)).encode(), self.peer)
        except socket.error:  # it would block: dropped, the next message carries the value
            self.drops += 1

    def find_peer(self):
        if self.peer is None and self.peer_file:
            try:
                with open(self.peer_file) as f:
                    self.peer = ('127.0.0.1', int(f.read()))
            except IOError:  # the peer has not advertised
                pass
        return self.peer is not None

    def receive(self):
        """The values received since the last call, oldest first."""
        now, got = self.clock(), []
        while True:
            try:
                data, address = self.socket.recvfrom(64)
            except socket.error:
                break
            seq, t, value = data.decode().split()
            seq, t = int(seq), float(t)
            if self.origin is None:  # both clocks at the first message, so its lateness is exactly 0
                self.origin, self.seen, self.peer = (t, now), seq - 1, self.peer or address
            self.gaps += seq - self.seen - 1
            self.seen = seq
            self.late.append(now - self.origin[1] - (t - self.origin[0]))
            got.append(value)
        if got:
            self.got = got[-1]
        if now - self.reported_at >= 1.0:
            self.report(now)
        return got

    def report(self, now):
        """Once a second: the values last sent and received, then the arrivals' lateness in s on this clock
        (negative: dated ahead of it, this side behind), the sequence gaps and the dropped sends."""
        late = sorted(self.late)
        if late:
            self.log('link sent %s got %s n %d p50 %.4f min %.4f max %.4f gaps %d drops %d' % (
                self.sent, self.got, len(late), late[len(late) // 2], late[0], late[-1], self.gaps, self.drops))
        self.late, self.reported_at = [], now


class Toolhead(object):
    """The pair side (filament_path.md, "Two halves"): nozzle_mcu's extruder steps go out over the link as one running
    count, with the cutter's lever (lever()) its blade crossings as a second, and the model's PA11 comes back. Without a
    lever cuts stays None and the message is the step count alone."""

    def __init__(self, link, port, gpio_a, schedule, log):
        self.link, self.port, self.gpio_a, self.schedule, self.log = link, port, gpio_a, schedule, log
        self.steps, self.pa11, self.cuts = 0, None, None
        schedule(STEP, self.poll)

    def cut(self, t):
        """CutterLever.BladeCrossed, raised at the time source's sync with every machine stopped: count and log only,
        the next poll sends it."""
        self.cuts += 1
        self.log('blade crossed at virtual %.6f s: cut %d at step %d' % (t, self.cuts, self.steps))

    def write(self, offset, value):
        # a full PB5 pulse per step, PB4 low forward (printer.cfg [extruder] step_pin, dir_pin !nozzle_mcu:PB4)
        before = self.port.octl
        self.port.write(offset, value)
        if self.port.octl & ~before & 1 << 5:
            self.steps += -1 if self.port.octl >> 4 & 1 else 1

    def poll(self):
        for pa11 in self.link.receive():
            if pa11 != self.pa11:
                self.pa11 = pa11
                self.gpio_a.OnGPIO(11, pa11 == '0')  # low with filament
                self.log('pa11 %s' % pa11)
        self.link.offer(self.steps if self.cuts is None else '%d/%d' % (self.steps, self.cuts))
        self.schedule(STEP, self.poll)


def lever(machine):
    """Renode entry point on nozzle_mcu, after toolhead and cutter_lever.resc: each crossing of the lever's blade cuts
    the strand at the cutter in the CFS process, sent over the bridge as a running count."""
    head.cuts = 0
    machine['sysbus.gpioPortB.cutter'].BladeCrossed += head.cut


def renode_clock(machine):
    return lambda: machine.LocalTimeSource.ElapsedVirtualTime.TotalSeconds


def renode_schedule(machine):
    from Antmicro.Renode.Time import TimeInterval

    def schedule(seconds, fn):
        machine.ScheduleAction(TimeInterval.FromMicroseconds(int(round(seconds * 1e6))), lambda _: fn())
    return schedule


class Writer(object):
    """A log file written by a thread of its own, so the machine thread that logs never waits on the file: a write the
    host blocks (dirty-page throttling, btrfs's space reservation, 2.2 s seen on cfs1) would stop that machine and its
    pacer behind it. Each line is stamped when logged and written, then flushed, in that order. flush() returns once
    every line logged so far is written; it runs at this process's exit."""

    def __init__(self, path, clock):
        self.clock, self.lines = clock, queue.Queue()
        thread = threading.Thread(target=self.drain, args=(open(path, 'a'),))
        thread.daemon = True
        thread.start()
        at_exit(self.flush)

    def __call__(self, text):
        self.lines.put('%.6f %s\n' % (self.clock(), text))

    def drain(self, out):
        while True:
            line = self.lines.get()
            try:
                out.write(line)
                out.flush()
            except Exception:  # reported as an inline write's was; a dead drain would hang flush() at exit
                traceback.print_exc()
            self.lines.task_done()

    def flush(self):
        self.lines.join()


def at_exit(fn):
    if sys.platform == 'cli':  # under Renode the process is .NET's: its exit hook is ProcessExit
        from System import AppDomain
        AppDomain.CurrentDomain.ProcessExit += lambda sender, args: fn()
    else:
        atexit.register(fn)


def attach(machine, fronts, log_path=None):
    """Renode entry point: the model on this CFS machine, a slot's strand per front (mm, or None for an empty
    slot); with log_path, PA11 changes go there with the CFS machine's virtual time."""
    global cfs
    import cfs_peripherals
    model = Model([Strand(f) if f is not None else None for f in fronts])
    cfs = Cfs(machine, model, renode_schedule(machine), cfs_peripherals)
    if log_path:
        log_to(log_path)


def log_to(path):
    """From now on every output edge but FG's, PA11 and each actuator change go to path, with the CFS machine's
    virtual time."""
    cfs.log = Writer(path, renode_clock(cfs.machine))


def bridge(port_file):
    """Renode entry point on the CFS machine, after attach: the model's end of the bridge, to the toolhead side that
    advertises its port in port_file."""
    cfs.link = Link(renode_clock(cfs.machine), cfs.note, port_file)


def toolhead(machine, port_file, log_path):
    """Renode entry point on nozzle_mcu (filament_toolhead.resc): the toolhead's end of the bridge, its port
    advertised in port_file; PA11 changes and the link's report go to log_path with nozzle_mcu's virtual time."""
    global head
    import cfs_peripherals
    clock = renode_clock(machine)
    log = Writer(log_path, clock)
    link = Link(clock, log)
    link.advertise(port_file)
    head = Toolhead(link, cfs_peripherals.Port(), machine['sysbus.gpioPortA'], renode_schedule(machine), log)
