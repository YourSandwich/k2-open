"""Bench for the filament model on the CFS machine (tests/emulator/filament_path.md): the stock CFS image alone in Renode,
its console read from SEGGER RTT as notes/cfs_peripherals.decode.md (Method, Console) does.

usage: python3 tests/emulator/filament_bench.py smoke <new_run_dir>
smoke: load, then console. Load: cfs_healthy and cfs_filament_a alternately, twice each, 90 virtual s per run, with no
RTT reader, whose watchpoint in main RAM alone slows the CFS; per run the host load before it, the CPU seconds of Renode
per virtual second, and GetTimeSourceInfo after each 30 s. Console: one cfs_filament_a run with the RTT reader, which
types the shell command hardware_init_info at its end.

usage: python3 tests/emulator/filament_bench.py flows <new_run_dir>
flows: the box flows (load, cut, unload) driven into cfs_filament_a as host frames over rs485_bus.py, the bench on
klippy's side of the link, and the toolhead's extruder moves and the cut stood in through Renode's monitor. One timed
run without the RTT reader, every bound taken in the CFS machine's virtual time from the model's event log and a
trace of the CFS's own UART; then a console run with the reader for the image's own lines.

usage: python3 tests/emulator/filament_bench.py lever <new_run_dir>
lever: the timed flows on cfs_filament_a, the bench playing the pair process: its extruder moves reach the model as a
running step count over filament_path's bridge on the host clock, PA11 comes back, and the bench's blade crossing in
move_to_cut's stroke reaches the model as a second running count, as the cutter's lever sends it.

usage: python3 tests/emulator/filament_bench.py box_end <new_run_dir>
box_end: lever with END_PRINT's box_end unload, which has no 8 mm push between the cut and the BUFFER retrudes
(the knife stands 33 mm behind the gears, filament_path.md, "Lengths").

usage: python3 tests/emulator/filament_bench.py slots <new_run_dir>
slots: cfs_filament_acd with the bench as the pair and the lever: the material sensors of A, C and D, then T1C and
T1D each loaded to PA11, cut and unloaded.
"""
import math
import os
import re
import select
import struct
import subprocess
import sys
import threading
import time
import tty

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'renode'))
import filament_path
from cfs_peripherals import crc8
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from renode_stdin import held_stdin

HERE = os.path.dirname(os.path.abspath(__file__))
RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
IMAGE = os.path.join(os.environ.get('K2_ROOTFS', os.path.expanduser('~/k2-firmware/1.1.8.0/rootfs')),
                     'usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin')

# The RTT control block at 0x20005F24: up buffer 0's address, size, WrOff and RdOff at +0x1C to +0x28, down buffer 0's at
# +0x64 to +0x70. The reader advances RdOff as a J-Link host does, or output is dropped once the 1 KB buffer is full.
RTT_READER = '''out, bus = None, None


def start(path, machine):
    global out, bus
    out, bus = open(path, 'a'), machine.SystemBus


def wroff(value):
    base, size, rd = bus.ReadDoubleWord(0x20005F40), bus.ReadDoubleWord(0x20005F44), bus.ReadDoubleWord(0x20005F4C)
    data = []
    while rd != value:
        data.append(chr(bus.ReadByte(base + rd)))
        rd = (rd + 1) % size
    bus.WriteDoubleWord(0x20005F4C, value)
    out.write(''.join(data))
    out.flush()


def send(text):
    base, size, wr = bus.ReadDoubleWord(0x20005F88), bus.ReadDoubleWord(0x20005F8C), bus.ReadDoubleWord(0x20005F90)
    for c in text:
        bus.WriteByte(base + wr, ord(c))
        wr = (wr + 1) % size
    bus.WriteDoubleWord(0x20005F90, wr)
'''


def renode(run_dir, name, scenario, chunks, rtt=False, seconds=30):
    """One run of the image; returns its host load before, Renode's CPU seconds, the per-chunk loads, the RTT text
    and the Python errors in Renode's console."""
    commands = (f'$name="cfs1"; $image=@{IMAGE}; $pty=@{run_dir}/{name}.pty; $log=@{run_dir}/{name}.renode.log; '
                f'$scenario=@{scenario}; include @{HERE}/renode/cfs.resc; ')
    text_path = os.path.join(run_dir, f'{name}.rtt.txt')
    if rtt:
        with open(os.path.join(run_dir, 'rtt_reader.py'), 'w') as f:
            f.write(RTT_READER)
        commands += (f'python "import sys; sys.path.insert(0, \'{run_dir}\'); import rtt_reader; '
                     f'rtt_reader.start(\'{text_path}\', monitor.Machine)"; '
                     'sysbus AddWatchpointHook 0x20005F48 DoubleWord Write '
                     '"import rtt_reader; rtt_reader.wroff(value)"; ')
    commands += f'emulation RunFor "{seconds}"; emulation GetTimeSourceInfo; ' * chunks
    if rtt:
        commands += 'python "rtt_reader.send(\'hardware_init_info\\r\')"; emulation RunFor "2"; '
    load, cpu0 = os.getloadavg()[0], os.times()
    with held_stdin(b'quit\n') as (r, _):
        console = subprocess.run([RENODE, '--disable-gui', '--console', '-e', commands + 'quit'], stdin=r,
                                 capture_output=True, text=True, timeout=chunks * seconds * 20 + 120).stdout
    cpu1 = os.times()
    console = re.sub(r'\x1b\[[0-9;]*m', '', console)
    with open(os.path.join(run_dir, f'{name}.console.txt'), 'w') as f:
        f.write(console)
    clock = lambda s: sum(float(x) * 60 ** i for i, x in enumerate(reversed(s.split(':'))))
    marks = [(0.0, 0.0)] + list(zip([clock(s) for s in re.findall(r'Elapsed Virtual Time: (\S+)', console)],
                                    [clock(s) for s in re.findall(r'Elapsed Host Time: (\S+)', console)]))
    return {'load': load, 'cpu': cpu1.children_user + cpu1.children_system - cpu0.children_user - cpu0.children_system,
            'chunks': [(h1 - h0) / (v1 - v0) for (v0, h0), (v1, h1) in zip(marks, marks[1:])],
            'rtt': open(text_path, errors='replace').read() if rtt and os.path.exists(text_path) else '',
            'errors': [line for line in console.splitlines()
                       if re.search(r'error executing|Traceback|Exception', line)]}


def smoke(run_dir):
    os.makedirs(run_dir)
    scenarios = os.path.join(HERE, 'scenarios')
    cpu = {'healthy': [], 'filament': []}
    for i, name in enumerate(('healthy', 'filament', 'healthy', 'filament')):
        scenario = os.path.join(scenarios, 'cfs_healthy.resc' if name == 'healthy' else 'cfs_filament_a.resc')
        r = renode(run_dir, f'{name}{i}', scenario, 3)
        cpu[name].append(r['cpu'] / 90)
        print(f'{name}: host load {r["load"]:.2f} before, {r["cpu"] / 90:.3f} CPU s per virtual s, load per 30 s '
              f'{", ".join(f"{c:.3f}" for c in r["chunks"])}, Python errors {len(r["errors"])}')
    base, model = sum(cpu['healthy']) / 2, sum(cpu['filament']) / 2
    print(f'model over baseline: {100 * (model / base - 1):+.1f} % CPU per virtual s')
    r = renode(run_dir, 'console', os.path.join(scenarios, 'cfs_filament_a.resc'), 2, rtt=True)
    reply = r['rtt'][r['rtt'].rfind('hardware_init_info'):]
    print(f'console run: Python errors {len(r["errors"])}; hardware_init_info answers:')
    print('  ' + '\n  '.join(line.strip() for line in reply.splitlines()[1:10] if line.strip()))


# The CFS's own UART at virtual time: each byte it reads from or writes to its data register (Renode usart2).
UART_TRACE = """import sys
out, machine = None, None


def start(path, m):
    global out, machine
    out, machine = open(path, 'a'), m


def note(direction, value):
    out.write('%.6f %s %02x\\n' % (machine.LocalTimeSource.ElapsedVirtualTime.TotalSeconds, direction, value & 0xFF))
    out.flush()


def read(offset, value):
    if offset == 0x04:
        note('rx', value)
    return value


def write(offset, value):
    if offset == 0x04:
        note('tx', value)
"""


# TIMER0's channel outputs are wired to PE9, PE11, PE13 and PE14 in stm32f103.repl and the image remaps TIMER0
# fully: while the hub runs, PE9's and PE11's input levels are read every 2 ms and set against the levels the model
# published, to see whether Renode's timer drives the pins of channels the image leaves disabled.
PIN_CHECK = """from Antmicro.Renode.Time import TimeInterval
out, machine, fp, counts, paused = None, None, None, {9: [0, 0], 11: [0, 0]}, [False]


def start(path, m, module):
    global out, machine, fp
    out, machine, fp = open(path, 'a'), m, module
    machine.ScheduleAction(TimeInterval.FromMicroseconds(2000), sample)


def pause(on):
    paused[0] = on


def sample(_):
    cfs = fp.cfs
    if cfs.model.rps > 0 and not paused[0]:
        istat = machine.SystemBus.ReadDoubleWord(0x40011808)
        for pin in (9, 11):
            want = cfs.levels.get(('E', pin))
            got = bool(istat >> pin & 1)
            counts[pin][0] += 1
            if want is not None and got != want:
                counts[pin][1] += 1
                out.write('%.6f PE%d model %d port %d\\n' % (
                    machine.LocalTimeSource.ElapsedVirtualTime.TotalSeconds, pin, want, got))
                out.flush()
    machine.ScheduleAction(TimeInterval.FromMicroseconds(2000), sample)


def summary():
    out.write('samples PE9 %d mismatches %d, PE11 %d mismatches %d\\n' % (
        counts[9][0], counts[9][1], counts[11][0], counts[11][1]))
    out.flush()
"""


def frame(addr, cmd, data=(), state=0xFF):
    """notes/protocol/msgblock_485.md: F7, addr, len, the body, CRC-8/SMBUS over len through the body."""
    head = [len(data) + 3, state, cmd] + list(data)
    return bytes([0xF7, addr] + head + [crc8(head, 0x07, 0)])


class Bench:
    def __init__(self, run_dir, rtt=False, scenario='cfs_filament_a.resc', pair=False):
        self.dir = run_dir
        os.makedirs(run_dir)
        for name, text in (('uart_trace.py', UART_TRACE), ('rtt_reader.py', RTT_READER), ('pin_check.py', PIN_CHECK)):
            with open(os.path.join(run_dir, name), 'w') as f:
                f.write(text)
        p = lambda name: os.path.join(run_dir, name)
        self.pair = None
        if pair:
            self.note = filament_path.Writer(p('pair.log'), time.monotonic)
            self.pair, self.moves, self.pumping = filament_path.Link(time.monotonic, self.note), [], True
            self.cuts = 0
            self.pair.advertise(p('filament_bridge.port'))
        commands = (f'$name="cfs1"; $image=@{IMAGE}; $pty=@{p("cfs1.pty")}; $log=@{p("cfs1.renode.log")}; '
                    f'$scenario=@{HERE}/scenarios/{scenario}; include @{HERE}/renode/cfs.resc; '
                    + (f'python "filament_path.log_to(\'{p("model.log")}\')"; ' if 'filament' in scenario else '')
                    + (f'python "filament_path.bridge(\'{p("filament_bridge.port")}\')"; ' if pair else '') +
                    f'python "import sys; sys.path.insert(0, \'{run_dir}\'); import uart_trace; '
                    f'uart_trace.start(\'{p("uart.log")}\', monitor.Machine)"; '
                    'sysbus SetHookAfterPeripheralRead sysbus.usart2 '
                    '"import uart_trace; value = uart_trace.read(offset, value)"; '
                    'sysbus SetHookBeforePeripheralWrite sysbus.usart2 '
                    '"import uart_trace; uart_trace.write(offset, value)"; ')
        if rtt:
            commands += (f'python "import rtt_reader; rtt_reader.start(\'{p("rtt.txt")}\', monitor.Machine)"; '
                         'sysbus AddWatchpointHook 0x20005F48 DoubleWord Write '
                         '"import rtt_reader; rtt_reader.wroff(value)"; ')
        self.load = os.getloadavg()[0]
        self.renode = subprocess.Popen([RENODE, '--disable-gui', '--console', '-e', commands + 'start'],
                                       stdin=subprocess.PIPE, stdout=open(p('renode.console'), 'w'),
                                       stderr=subprocess.STDOUT, text=True)
        self.wait_file(p('cfs1.pty'))
        self.bus = subprocess.Popen([sys.executable, os.path.join(HERE, 'rs485_bus.py'), p('link'), p('rs485'),
                                     p('cfs1.pty')])
        self.wait_file(p('link'))
        self.link = os.open(p('link'), os.O_RDWR | os.O_NOCTTY)
        tty.setraw(self.link)
        until = time.monotonic() + 120
        while 'receiver armed' not in open(p('cfs1.renode.log'), errors='replace').read():
            assert time.monotonic() < until, 'the image never armed its receiver'
            time.sleep(0.5)
        self.buf = b''
        if pair:
            self.pumper = threading.Thread(target=self.pump)
            self.pumper.start()

    def pump(self):
        """The pair's end of the bridge on the host clock: the queued moves as one running step count every 1 ms,
        PA11 changes from the model to pair.log."""
        mm, t, pa11 = 0.0, time.monotonic(), None
        while self.pumping:
            time.sleep(filament_path.STEP)
            now = time.monotonic()
            dt, t = now - t, now
            if self.moves:
                left, rate = self.moves[0]
                d = math.copysign(min(abs(left), rate * dt), left)
                mm += d
                self.moves[0][0] -= d
                if abs(self.moves[0][0]) < 1e-9:
                    self.moves.pop(0)
            for level in self.pair.receive():
                if level != pa11:
                    pa11 = level
                    self.note(f'pa11 {level}')
            steps = int(round(mm / filament_path.MM_PER_STEP))
            self.pair.offer(f'{steps}/{self.cuts}')

    def cut(self):
        """The lever's blade crossing the filament, as the pair side of a K2_BOOT_CUTTER run counts it."""
        self.cuts += 1
        self.note(f'blade crossed: cut {self.cuts}')

    def wait_file(self, path):
        until = time.monotonic() + 60
        while not os.path.exists(path):
            assert time.monotonic() < until, f'{path} never appeared'
            time.sleep(0.2)

    def monitor(self, command):
        self.renode.stdin.write(command + '\n')
        self.renode.stdin.flush()

    def move(self, mm, rate):
        if self.pair:
            self.moves.append([mm, rate])
        else:
            self.monitor(f'python "filament_path.cfs.move({mm}, {rate})"')

    def request(self, data, timeout=5.0, replies=1):
        """Sends a frame; returns the reply frames that came back within timeout, the first `replies` of them."""
        os.write(self.link, data)
        got, until = [], time.monotonic() + timeout
        while len(got) < replies and time.monotonic() < until:
            if select.select([self.link], [], [], max(0.0, until - time.monotonic()))[0]:
                self.buf += os.read(self.link, 4096)
            while len(self.buf) >= 3 and len(self.buf) >= self.buf[2] + 3:
                if self.buf[0] != 0xF7:
                    self.buf = self.buf[1:]
                    continue
                got.append(self.buf[:self.buf[2] + 3])
                self.buf = self.buf[self.buf[2] + 3:]
        return got

    def box(self, cmd, data=(), timeout=5.0):
        """A box command to address 1; returns (state, data) of its reply, or None."""
        got = self.request(frame(0x01, cmd, data), timeout)
        return (got[0][3], got[0][5:-1]) if got else None

    def events(self):
        return [(float(t), text) for t, text in (line.rstrip('\n').split(' ', 1)
                                                  for line in open(os.path.join(self.dir, 'model.log')))]

    def first(self, text, after=0.0):
        return next((t for t, e in self.events() if e == text and t >= after), None)

    def wait_event(self, text, after, timeout):
        until = time.monotonic() + timeout
        while time.monotonic() < until:
            t = self.first(text, after)
            if t is not None:
                return t
            time.sleep(0.05)
        return None

    def frames(self, direction):
        """(virtual time of the first byte, bytes) of each frame the CFS read ('rx') or sent ('tx')."""
        out, cur = [], None
        for line in open(os.path.join(self.dir, 'uart.log')):
            t, d, b = line.split()
            if d != direction:
                continue
            b = int(b, 16)
            if cur is None:
                if b == 0xF7:
                    cur = [float(t), [b]]
                continue
            cur[1].append(b)
            if len(cur[1]) >= 3 and len(cur[1]) == cur[1][2] + 3:
                out.append((cur[0], bytes(cur[1])))
                cur = None
        return out

    def rx_time(self, data, after=0.0):
        return next((t for t, f in self.frames('rx') if f == data and t >= after), None)

    def tx_time(self, cmd, after):
        return next((t for t, f in self.frames('tx') if f[4] == cmd and t >= after), None)

    def pin_check(self):
        self.monitor(f'python "import pin_check; pin_check.start(\'{os.path.join(self.dir, "pins.log")}\', '
                     'monitor.Machine, filament_path)"')

    def close(self):
        if self.pair:
            self.pumping = False
            self.pumper.join()
            self.note.flush()
        self.monitor('python "import sys; m = sys.modules.get(\'pin_check\'); m and m.out and m.summary()"')
        self.monitor('emulation GetTimeSourceInfo')
        time.sleep(2)
        self.monitor('quit')
        self.renode.wait(timeout=60)
        self.bus.kill()
        console = open(os.path.join(self.dir, 'renode.console'), errors='replace').read()
        cumulative = re.findall(r'Cumulative load: ([0-9.]+)', console)
        errors = [line for line in console.splitlines() if re.search(r'error executing|Traceback|Exception', line)]
        return float(cumulative[-1]) if cumulative else None, errors


def address(b):
    """auto_addr's discovery as the live runs recorded it: GET_SLAVE_INFO to FE, then SET_SLAVE_ADDR 1 by uniid."""
    info = b.request(frame(0xFE, 0xA1, (0xFE, 0xFE), state=0x00), timeout=3.0)
    uniid = info[0][7:19] if info else b'harness-cfs1'
    return info, b.request(frame(0xFE, 0xA0, (0x01,) + tuple(uniid), state=0x00), timeout=1.0, replies=3)


def load(b, checks, slot=0x01):
    """Stages 0 and 4 as the host runs them, then stage 5 polls until PA11; returns PA11's and stage 4's virtual times.
    Every time is taken after the frames already sent, so a second load is not matched to the first. slot is the
    frames' slot byte, A 01, B 02, C 04, D 08 (box_wrapper.md, the box commands)."""
    base = max([t for t, _ in b.frames('rx')] or [0.0])
    s0 = frame(0x01, 0x10, (slot, 0x00, 0x00))
    reply = b.box(0x10, (slot, 0x00, 0x00), timeout=20.0)
    t0 = b.rx_time(s0, base + 1e-6)
    hub = b.first(f'PE{11 - slot.bit_length()} 0', t0 or 0.0)  # slot A's hub sensor on PE10, D's on PE7
    done = b.tx_time(0x10, t0 or 0.0)
    checks.append((f'stage 0 replies {reply and reply[0]} (0); hub sensor {hub - t0:.2f} s of 7 s, reply after '
                   f'{done - t0:.2f} s of the host 15 s (virtual)' if t0 and hub and done else 'stage 0 timed',
                   bool(reply) and reply[0] == 0 and t0 and hub and done and hub - t0 < 7 and done - t0 < 15))
    reply = b.box(0x10, (slot, 0x04, 0x00))
    t4 = b.rx_time(frame(0x01, 0x10, (slot, 0x04, 0x00)), t0 or 0.0)
    checks.append((f'stage 4 replies {reply and reply[0]} (0) at once', bool(reply) and reply[0] == 0))
    states, pa11 = [], None
    while pa11 is None and t4 is not None:
        r = b.box(0x10, (slot, 0x05, 0x00))
        states.append(r and (r[0], round(struct.unpack('>f', bytes(r[1][:4]))[0], 1) if len(r[1]) >= 4 else None))
        pa11 = b.wait_event('pa11 1', t4, 2.0)
        if len(states) > 15:
            break
    checks.append((f'stage 5 polls answer OK with the wheel: {states[:4]}', bool(states)
                   and all(s and s[0] == 0 for s in states)))
    checks.append((f'stage 4 reaches PA11 {pa11 - t4:.2f} s after its frame, of 25 s (virtual)' if pa11 and t4
                   else 'stage 4 reaches PA11', bool(pa11) and pa11 - t4 < 25))
    return pa11, t4


def flows(run_dir, pair=False, push=8):
    for _ in range(120):  # one Renode at a time on the shared host: wait for other runs' Renode binaries
        ps = subprocess.run(['ps', '-eo', 'args'], capture_output=True, text=True).stdout.splitlines()
        if not any(line.split(' ', 1)[0].endswith('/renode') for line in ps):
            break
        time.sleep(30)
    checks = []
    b = Bench(os.path.join(run_dir, 'timed'), pair=pair)
    b.pin_check()
    info, addressed = address(b)
    checks.append((f'auto_addr: GET_SLAVE_INFO answered, SET_SLAVE_ADDR answered {len(addressed)} times',
                   bool(info) and bool(addressed)))
    pa11, t4 = load(b, checks)
    if pa11:
        time.sleep(1.0)
        b.move(5, 1)                                  # extrude_process_stage7: G0 E5 F60, then stage 6
        s6 = frame(0x01, 0x10, (0x01, 0x06, 0x00))
        reply = b.box(0x10, (0x01, 0x06, 0x00), timeout=5.0)
        sent = b.rx_time(s6, pa11)
        checks.append((f'stage 6 {sent - pa11:.2f} s after PA11 (virtual) replies {reply and reply[0]} (0, buffer full)'
                       if sent else 'stage 6 replies', bool(reply) and reply[0] == 0))
        time.sleep(5.0)                               # the toolhead runs G0 E5 before the first G0 E9
        pushes = None
        for push in range(1, 7):                      # box_extrude_material_stage8
            b.move(9, 3)
            time.sleep(1.0)
            r7 = b.box(0x10, (0x01, 0x07, 0x03))
            time.sleep(2.5)                           # the rest of the 3 s move, then M400 and 0.5 s
            buf = b.box(0x05)
            if r7 is None or r7[0] != 0:
                break
            if buf and buf[1][:1] != b'\x01':
                pushes = push
                break
        checks.append((f'stage 8: stage 7 replies 0 and the buffer leaves "full" in {pushes} of 6 pushes',
                       pushes is not None))
    reply = b.box(0x04, (0x01, 0x00))                 # SET_BOX_MODE slot A PRINT
    start = time.monotonic()
    b.move(9.58 * 60, 9.58)
    states = []
    while time.monotonic() - start < 62:
        r = b.box(0x0A)
        states.append(r and r[0])
        time.sleep(4.0)
    since = b.rx_time(frame(0x01, 0x04, (0x01, 0x00))) or 0.0
    window = [e for t, e in b.events() if t >= since]
    empties, starts = window.count('PD9 0'), window.count('hub forward 1 brake 0')
    follows = empties >= 10 and starts >= empties - 1  # about 15 cycles of 28 mm at 9.58 mm/s drawn, 39.2 fed
    checks.append((f'print follow 60 s at 9.58 mm/s: PRINT replies {reply and reply[0]}, GET_BOX_STATE {set(states)}'
                   f' (only 0), {empties} "empty" makes, {starts} hub starts', bool(reply) and reply[0] == 0
                   and set(states) == {0} and follows))
    t_f = b.events()[-1][0]
    b.monitor('python "import pin_check; pin_check.pause(True)"')  # the forced PE9 edges are no pin check sample
    b.monitor('sysbus.gpioPortE OnGPIO 9 false')      # slot B's hub sensor, EXTI line 9 as PD9's "empty"
    time.sleep(0.5)
    b.monitor('sysbus.gpioPortE OnGPIO 9 true')
    time.sleep(1.5)
    b.monitor('python "import pin_check; pin_check.pause(False)"')
    hub_after = [e for t, e in b.events() if t > t_f and e.startswith('hub duty')]
    checks.append((f'AFIO: PE9 edges in PRINT leave the hub alone (no PD9 "empty" IRQ): {hub_after or "no change"}; '
                   'meaningful only while the follow takes its PD9 IRQs', not hub_after and follows))
    reply = b.box(0x04, (0x00, 0x01))                 # SET_BOX_MODE IDLE, as box_retrude_material starts
    if pair:                                          # the blade crosses in move_to_cut's stroke
        b.cut()
    else:
        b.monitor('python "filament_path.cfs.model.cut()"')
    for mm, rate in ((-2, 6), (7, 6), (-7, 5)) + (((push, 5),) if push else ()):  # box_end has no push
        b.move(mm, rate)
    time.sleep(6.0)
    retrudes = []
    for _ in range(4):
        r = b.box(0x11, (0x01, 0x00), timeout=10.0)
        retrudes.append(r and r[0])
        if len(retrudes) < 4:
            b.move(-10, 10)
            time.sleep(1.5)
    checks.append((f'unload: IDLE replies {reply and reply[0]}; four BUFFER retrudes reply {retrudes} (all 0)',
                   bool(reply) and reply[0] == 0 and retrudes == [0, 0, 0, 0]))
    b.move(-10, 1)
    time.sleep(10.5)
    mat = frame(0x01, 0x11, (0x01, 0x01))
    r = b.box(0x11, (0x01, 0x01), timeout=50.0)
    tm = b.rx_time(mat)
    done = b.tx_time(0x11, tm or 0.0)
    clear = b.first('pa11 0', tm or 0.0)
    checks.append((f'unload: MATERIAL retrude replies {r and r[0]} (0) after {done - tm:.1f} s of 40 s (virtual), '
                   f'PA11 clear' if tm and done else 'MATERIAL retrude', bool(r) and r[0] == 0 and tm and done
                   and done - tm < 40 and clear is not None))
    pa11, t4 = load(b, checks)
    err8 = None
    if pa11:
        until = time.monotonic() + 10
        while err8 is None and time.monotonic() < until:
            r = b.box(0x10, (0x01, 0x05, 0x00), timeout=1.0)
            if r and r[0] == 0x0C:
                err8 = next((t for t, f in reversed(b.frames('rx')) if f[4] == 0x10 and f[6] == 0x05), None)
            time.sleep(0.1)
    checks.append((f'window: no stage 6, ERR8 (0x0C) at {err8 - pa11:.2f} s after PA11, >= 3.0 (virtual)'
                   if err8 and pa11 else 'window: ERR8 after PA11', bool(err8) and err8 - pa11 >= 3.0))
    cumulative, errors = b.close()
    checks.append((f'load: cumulative {cumulative} over the timed run, host load {b.load:.2f} at its start; Python '
                   f'errors {len(errors)}', cumulative is not None and cumulative <= 1.05 and not errors))
    pins = open(os.path.join(run_dir, 'timed', 'pins.log')).read().strip().splitlines()
    last = pins[-1] if pins else 'none'
    checks.append((f'TIMER0 remap: PE9/PE11 port levels against the model while the hub ran: {last}',
                   bool(pins) and pins[-1].startswith('samples') and ' mismatches 0,' in pins[-1]
                   and pins[-1].endswith('mismatches 0')))
    if pair:
        model = [e for _, e in b.events()]
        bench = [line.rstrip('\n').split(' ', 1)[1] for line in open(os.path.join(run_dir, 'timed', 'pair.log'))]
        reports = {side: [dict(zip(*[iter(e.split()[1:])] * 2)) for e in lines if e.startswith('link ')]
                   for side, lines in (('model', model), ('bench', bench))}
        got = reports['model'][-1]['got'] if reports['model'] else None
        late = {side: max(float(r['max']) for r in rs) for side, rs in reports.items() if rs}
        gaps = {side: rs[-1]['gaps'] for side, rs in reports.items() if rs}
        checks.append((f'bridge: the model applied the bench\'s last count ({got} of {b.pair.sent}); lateness max '
                       f'{late} s, gaps {gaps}', got == str(b.pair.sent) and len(late) == 2
                       and max(late.values()) < 1.0))
        edges = lambda lines: [e.split()[1] for e in lines if e.startswith('pa11 ')]
        checks.append((f'bridge: PA11 at the bench {edges(bench)} after the model\'s {edges(model)}',
                       edges(bench)[1:] == edges(model)))
        sent = b.rx_time(frame(0x01, 0x11, (0x01, 0x00)))
        cuts = [(t, e) for t, e in b.events() if e.startswith("cut ") and "the cutter's lever" in e]
        checks.append((f'lever: {[e for _, e in cuts]}, the model\'s cut before the first BUFFER retrude',
                       len(cuts) == 1 and bool(sent) and cuts[0][0] < sent))
    else:
        b = Bench(os.path.join(run_dir, 'console'), rtt=True)
        address(b)
        load(b, [])
        b.box(0x10, (0x01, 0x06, 0x00))
        time.sleep(2.0)
        cumulative, errors = b.close()
        text = open(os.path.join(run_dir, 'console', 'rtt.txt'), errors='replace').read()
        lines = [l.strip() for l in text.splitlines() if re.search(r'feed|stage|buffer|block|odometer|hub', l, re.I)]
        checks.append((f'console: no "motor blocked"; feed lines: {lines[:8]}', 'motor blocked' not in text))
    failed = 0
    for name, ok in checks:
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}')
    return failed


def slots(run_dir):
    checks = []
    b = Bench(os.path.join(run_dir, 'timed'), scenario='cfs_filament_acd.resc', pair=True)
    info, addressed = address(b)
    checks.append((f'auto_addr: GET_SLAVE_INFO answered, SET_SLAVE_ADDR answered {len(addressed)} times',
                   bool(info) and bool(addressed)))
    sensors = b.box(0x08, (0x00,))                    # GET_FILAMENT_SENSOR_STATE MATERIAL: bit n for slot A + n
    checks.append((f'material sensors {sensors and sensors[1].hex()}: A, C and D (0d)',
                   bool(sensors) and sensors[1][:1] == b'\x0d'))
    for name, slot in (('T1C', 0x04), ('T1D', 0x08)):
        pa11, _ = load(b, checks, slot)
        time.sleep(1.0)
        b.move(5, 1)                                  # extrude_process_stage7: G0 E5 F60, then stage 6
        reply = b.box(0x10, (slot, 0x06, 0x00), timeout=5.0)
        time.sleep(5.0)
        mode = b.box(0x04, (slot, 0x00))              # SET_BOX_MODE PRINT for the slot, the strand to the nozzle
        b.move(9.58 * 10, 9.58)
        time.sleep(12.0)
        idle = b.box(0x04, (0x00, 0x01))              # SET_BOX_MODE IDLE, as box_retrude_material starts
        b.cut()
        for mm, rate in ((-2, 6), (7, 6), (-7, 5), (8, 5)):
            b.move(mm, rate)
        time.sleep(6.0)
        retrudes = []
        for _ in range(4):
            r = b.box(0x11, (slot, 0x00), timeout=10.0)
            retrudes.append(r and r[0])
            if len(retrudes) < 4:
                b.move(-10, 10)
                time.sleep(1.5)
        b.move(-10, 1)
        time.sleep(10.5)
        r = b.box(0x11, (slot, 0x01), timeout=50.0)
        tm = b.rx_time(frame(0x01, 0x11, (slot, 0x01)))
        clear = b.first('pa11 0', tm or 0.0)
        cuts = [e for _, e in b.events() if e.startswith('cut ')]
        checks.append((f'{name}: PA11 {bool(pa11)}, stage 6 replies {reply and reply[0]}, PRINT {mode and mode[0]}, '
                       f'IDLE {idle and idle[0]}, BUFFER retrudes {retrudes}, MATERIAL {r and r[0]}, PA11 clear '
                       f'{clear is not None}; cuts {cuts}', bool(pa11) and bool(reply) and reply[0] == 0
                       and bool(mode) and mode[0] == 0 and retrudes == [0, 0, 0, 0] and bool(r) and r[0] == 0
                       and clear is not None and len(cuts) == b.cuts))
    cumulative, errors = b.close()
    checks.append((f'load: cumulative {cumulative}, host load {b.load:.2f} at the start; Python errors {len(errors)}',
                   cumulative is not None and not errors))
    failed = 0
    for name, ok in checks:
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}')
    return failed


if __name__ == '__main__':
    mode, run_dir = sys.argv[1:3]
    sys.exit({'smoke': smoke, 'flows': flows, 'lever': lambda d: flows(d, pair=True), 'slots': slots,
              'box_end': lambda d: flows(d, pair=True, push=0)}[mode](os.path.abspath(run_dir)) or 0)
