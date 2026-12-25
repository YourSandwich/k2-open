# The printer's side of the RS485 bus inside Renode, on the CFS machine's virtual time: it sends the box commands of
# one load and one unload as klippy does (filament_path.md, "Load", "Unload"), plays the toolhead for the model, and
# records every request and reply with its virtual time. Two runs of one image give the same file to the byte. Runs in
# Renode's IronPython 2.7; firmware/cfs/image/box_check.py starts it and compares the files. GPLv3.
from __future__ import division

import json
import os
import sys

if __name__ != 'box_host':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import box_host

STEP = 0.001                   # the host looks at the bus and the model once per virtual millisecond
BYTE = 10 / 230400.0           # 8N1 on the box's line
START = 5.0                    # after the box's own start-up
SLOT_A = 0x01
MAIN_RAM, RAM_SIZE = 0x20000000, 0x10000
THREAD_CLASS, CLASSES = 1, 16  # entries of the kernel's object table to look at, more than it has
# The console's ring: its buffer, size and write offset (cfs_peripherals.decode.md, Console).
RTT_UP = 0x20005F40
host = None


def frame(addr, cmd, data=(), state=0xFF):
    from cfs_peripherals import crc8
    head = [len(data) + 3, state, cmd] + list(data)
    return [0xF7, addr] + head + [crc8(head, 0x07, 0)]


class Host(object):
    def __init__(self, machine, out_path, objects, seconds, flow):
        import filament_path
        self.machine, self.bus, self.uart = machine, machine.SystemBus, machine['sysbus.usart2']
        self.model = filament_path.cfs
        self.model.log = self.event
        self.clock = filament_path.renode_clock(machine)
        self.schedule = filament_path.renode_schedule(machine)
        self.out, self.objects = open(out_path, 'w'), objects
        self.console, self.console_at = open(out_path + '.rtt.txt', 'w'), 0
        self.end, self.wake, self.waiting = seconds, START, 0
        self.partial, self.exchange = [], None
        self.flow = flow(self)
        self.schedule(STEP, self.step)

    def record(self, **fields):
        self.out.write(json.dumps(fields, sort_keys=True) + '\n')
        self.out.flush()

    def event(self, text):
        self.record(kind='event', t=round(self.clock(), 6), text=text)

    def transmitted(self, value):
        """Each byte the box writes to its data register; a whole frame joins the open exchange."""
        if not self.partial and value != 0xF7:
            return
        if not self.partial:
            self.first = self.clock()
        self.partial.append(value & 0xFF)
        if len(self.partial) >= 3 and len(self.partial) == self.partial[2] + 3:
            data, self.partial = self.partial, []
            reply = {'t': round(self.first, 6), 'bytes': ''.join('%02x' % b for b in data)}
            if self.exchange is None:
                self.record(kind='stray', **reply)
            else:
                self.exchange['replies'].append(reply)
                self.last = data

    def ask(self, name, data, timeout, replies=1):
        """Sends a frame and waits for that many replies or the timeout, as klippy's send_data does."""
        now = self.clock()
        for i, byte in enumerate(data):
            self.schedule(i * BYTE + 1e-6, lambda b=byte: self.uart.WriteChar(b))
        self.last = None
        self.exchange = {'name': name, 'request': ''.join('%02x' % b for b in data), 'replies': [],
                         'sent': round(now + len(data) * BYTE, 6)}
        self.wake, self.waiting = now + timeout, replies

    def read_console(self):
        """The console's new text, read as a bystander: the offsets stay as they are, as on a box with no probe."""
        size, at = int(self.bus.ReadDoubleWord(RTT_UP + 4)), int(self.bus.ReadDoubleWord(RTT_UP + 8))
        if at == self.console_at or not 0 < size <= 0x400 or at >= size:
            return
        base, text = int(self.bus.ReadDoubleWord(RTT_UP)), []
        while self.console_at != at:
            text.append(chr(int(self.bus.ReadByte(base + self.console_at))))
            self.console_at = (self.console_at + 1) % size
        self.console.write(''.join(text))
        self.console.flush()

    def step(self):
        now = self.clock()
        self.read_console()
        if now < START:
            self.schedule(STEP, self.step)
            return
        if self.exchange is not None and len(self.exchange['replies']) >= self.waiting:
            self.wake = now
        if now >= self.wake:
            if self.exchange is not None:
                self.record(kind='exchange', **self.exchange)
                self.exchange = None
            try:
                pause = next(self.flow)  # an ask() in there sets wake itself
            except StopIteration:
                self.finish('done')
                return
            self.wake = max(self.wake, now + pause)
        if now >= self.end:
            self.finish('out of time')
            return
        self.schedule(STEP, self.step)

    def finish(self, how):
        self.system('at the end')
        self.record(kind='end', how=how, t=round(self.clock(), 6))
        self.out.close()
        self.out = open(os.devnull, 'w')

    def system(self, when):
        """The kernel's threads from its own object list, the tick and the interrupt priorities, as the box runs."""
        def word(address):  # .NET's integers are not JSON's
            return int(self.bus.ReadDoubleWord(address))

        def byte(address):
            return int(self.bus.ReadByte(address))

        table = range(self.objects, self.objects + 16 * CLASSES, 16)
        info = next((entry for entry in table if word(entry) == THREAD_CLASS), 0)  # 0: no system, the image was not started
        node, threads = word(info + 4) if info else 0, []
        while node != info + 4 and MAIN_RAM <= node < MAIN_RAM + RAM_SIZE and len(threads) < 32:
            base = node - 12
            name = ''.join(chr(byte(base + i)) for i in range(8)).split('\0')[0]
            threads.append({'name': name, 'stack': word(base + 0x2C), 'priority': byte(base + 0x35),
                            'slice': word(base + 0x50)})
            node = word(node)
        enabled = [n for n in range(60) if word(0xE000E100 + n // 32 * 4) >> n % 32 & 1]
        self.record(kind='system', when=when, threads=sorted(threads, key=lambda t: t['name']),
                    systick_reload=word(0xE000E014), systick_priority=byte(0xE000ED23) >> 4,
                    pendsv_priority=byte(0xE000ED22) >> 4,
                    interrupts=dict((str(n), byte(0xE000E400 + n) >> 4) for n in enabled))


def load_unload(h):
    """One load of slot A, a short print, one unload; each yield is a wait in virtual seconds."""
    def ask(name, *args, **kwargs):
        h.ask(name, *args, **kwargs)
        return 0

    def box(name, cmd, data=(), timeout=5.0):
        h.ask(name, frame(0x01, cmd, data), timeout)
        return 0

    move, model = h.model.move, h.model.model
    yield ask('discover', frame(0xFE, 0xA1, (0xFE, 0xFE), 0x00), 3.0)
    uid = h.last[7:19] if h.last else [0] * 12
    yield ask('set address', frame(0xFE, 0xA0, [0x01] + uid, 0x00), 1.0, replies=3)
    yield ask('online check', frame(0x01, 0xA2, (), 0x00), 1.0)
    for name, cmd, data in (('connect', 0x01, ()), ('version', 0x14, ()), ('hardware', 0x15, ()), ('mode', 0x0C, ()),
                            ('state', 0x0A, ()), ('material', 0x08, (0x00,)), ('connections', 0x08, (0x01,)),
                            ('buffer', 0x05, ()), ('rfid', 0x02, (0x0F,)), ('remaining', 0x03, (0x0F,)),
                            ('idle', 0x04, (0x00, 0x01)), ('tighten off', 0x0F, (0x01,)),
                            ('wheel clean', 0x0E, (0x00,)), ('wheel get', 0x0E, (0x01,)),
                            ('wrong length', 0x05, (0x01,)), ('unknown command', 0x5A, ())):
        yield box(name, cmd, data)
        yield 0.05
    yield box('load stage 0', 0x10, (SLOT_A, 0x00, 0x00), 20.0)
    yield box('load stage 4', 0x10, (SLOT_A, 0x04, 0x00))
    for _ in range(12):
        yield 2.0
        yield box('load stage 5', 0x10, (SLOT_A, 0x05, 0x00))
        if model.pa11():
            break
    yield 0.2
    move(5, 1)
    yield box('load stage 6', 0x10, (SLOT_A, 0x06, 0x00))
    yield 5.0
    for _ in range(6):
        move(9, 3)
        yield 1.0
        yield box('load stage 7', 0x10, (SLOT_A, 0x07, 0x03))
        yield 2.5
        yield box('buffer after push', 0x05)
        if h.last is None or h.last[5] != 0x01:
            break
    yield box('print', 0x04, (SLOT_A, 0x00))
    move(9.58 * 12, 9.58)
    for _ in range(3):
        yield 4.0
        yield box('state in print', 0x0A)
    h.system('in print')  # the buffer switches' interrupts are on only here
    yield box('idle before unload', 0x04, (0x00, 0x01))
    model.cut()
    for mm, rate in ((-2, 6), (7, 6), (-7, 5), (8, 5)):
        move(mm, rate)
    yield 6.0
    for _ in range(4):
        yield box('unload buffer', 0x11, (SLOT_A, 0x00), 10.0)
        move(-10, 10)
        yield 1.5
    yield box('unload material', 0x11, (SLOT_A, 0x01), 50.0)
    yield box('connections after', 0x08, (0x01,))
    yield box('state after', 0x0A)


def boot_only(h):
    """Discovery and the box's state: the shortest proof that an image is up."""
    h.ask('discover', frame(0xFE, 0xA1, (0xFE, 0xFE), 0x00), 3.0)
    yield 0
    uid = h.last[7:19] if h.last else [0] * 12
    h.ask('set address', frame(0xFE, 0xA0, [0x01] + uid, 0x00), 1.0, replies=3)
    yield 0
    h.ask('state', frame(0x01, 0x0A), 2.0)
    yield 0


def start(machine, out_path, objects, seconds, flow):
    """Renode entry point, after the scenario's filament model is attached."""
    global host
    host = Host(machine, out_path, objects, seconds, {'load_unload': load_unload, 'boot': boot_only}[flow])
