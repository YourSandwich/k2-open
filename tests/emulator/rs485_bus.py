"""Multi-drop RS485 bus: klippy's port at <link> joined with device ports, everything recorded.

usage: rs485_bus.py [--ratio r] <link|-> <out> [device | raw:device ...]
Every byte one party sends reaches every other party, never its sender; with '-' there is no klippy
port. A party's frame (F7, then len + 3 bytes) is forwarded once complete, bytes outside a frame at
once, because emulated senders hand a frame over in pieces with gaps no wire has. <out>.bin is what
klippy sent (deterministic), <out>.rx what the devices sent, <out>.log per-read timing, sender and the
termios klippy set (diagnostic), <out>.collisions each read a party sent while another was inside a frame.
A thread of its own writes these (capture.py), so forwarding never waits on the disk. Before klippy's port exists,
relays.txt next to <out> gets '<name> origin <wall s>', the wall time of timing 0. A TERM ends the bus between two
reads; it exits once its capture is written, 3 if capture stopped.
klippy and raw: devices get the bytes as sent. Every other device (a board behind BlockPtyTerminal.cs)
gets each forwarded chunk behind a header: a flag, then the length (16 bits, little endian). The flag
asks for an idle frame before the chunk, as a wire has between two senders' frames, unless the chunk
is bytes outside a frame or follows that device's previous chunk from the same sender within one
frame time of the relay's reads, the closest record of the sender's own timing. With every party paced
to r virtual seconds per host second (--ratio r, default 1), a frame time is FRAME / r of those reads.
"""
import os, pty, select, signal, sys, termios, time, tty
from capture import Capture

HEAD = 0xF7
FRAME = 10 / 230400  # seconds per byte at the bus speed (klippy's B230400, the boards' BRR 0x138)


def advance(state, data):
    """(bytes seen, frame length) of a party's current frame after `data`; (0, 0) outside a frame."""
    seen, total = state
    for byte in data:
        if not seen:
            seen, total = (1, 0) if byte == HEAD else (0, 0)
            continue
        seen += 1
        if seen == 3:
            total = byte + 3  # notes/protocol/msgblock_485.md: a frame is len + 3 bytes
        if total and seen == total:
            seen, total = 0, 0
    return seen, total


args = sys.argv[1:]
ratio = 1.0
if args[:1] == ['--ratio']:
    ratio, args = float(args[1]), args[2:]
if not 0 < ratio <= 1:
    sys.exit('--ratio is in (0, 1]')
link, out, *devices = args
master = slave = None
names, raw = {}, set()
start, origin = time.monotonic(), time.time()
with open(os.path.join(os.path.dirname(out), 'relays.txt'), 'a') as relays:
    relays.write(f'{os.path.basename(out)} origin {origin:.6f}\n')
if link != '-':
    master, slave = pty.openpty()
    os.symlink(os.ttyname(slave), link)
    names[master] = 'klippy'
    raw.add(master)
for arg in devices:
    path = arg.removeprefix('raw:')
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
    tty.setraw(fd)
    names[fd] = os.path.basename(path)
    if path != arg:
        raw.add(fd)
frames = dict.fromkeys(names, (0, 0))
pending = dict.fromkeys(names, b'')
first = dict.fromkeys(names, 0.0)  # read time of a party's first pending byte
last = {}  # device: (sender, read time) of the last chunk it was sent
klippy_read = False
stop, wake = os.pipe()
os.set_blocking(wake, False)
signal.set_wakeup_fd(wake)
signal.signal(signal.SIGTERM, lambda *_: None)
capture = Capture({'sent': (out + '.bin', 'wb', 0), 'received': (out + '.rx', 'wb', 0), 'log': (out + '.log', 'w', 1),
                   'collisions': (out + '.collisions', 'w', 1)})
try:
    while True:
        readable = select.select(list(names) + [stop], [], [])[0]
        if stop in readable:
            break
        for fd in readable:
            data = os.read(fd, 4096)
            now = time.monotonic() - start
            items = []
            if fd == master and not klippy_read:
                klippy_read = True
                items.append(('log', f'termios {termios.tcgetattr(slave)}\n'))
            items += [('sent' if fd == master else 'received', data), ('log', f'{now:.6f} {names[fd]} {data.hex()}\n')]
            busy = [names[other] for other, (seen, _) in frames.items() if seen and other != fd]
            if busy:
                items.append(('collisions',
                              f'{now:.6f} {names[fd]} sent {data.hex()} while {" ".join(busy)} inside a frame\n'))
            capture.put(*items)
            frames[fd] = advance(frames[fd], data)
            if not pending[fd]:
                first[fd] = now
            pending[fd] += data
            ready = len(pending[fd]) - frames[fd][0]
            data, pending[fd] = pending[fd][:ready], pending[fd][ready:]
            if not data:
                continue
            began = first[fd]
            if pending[fd]:
                first[fd] = now
            for other in names:
                if other == fd:
                    continue
                if other in raw:
                    os.write(other, data)
                    continue
                sender, end = last.get(other, (None, 0.0))
                idle = data[0] == HEAD and not (sender == fd and began - end < FRAME / ratio)
                os.write(other, bytes([idle, len(data) & 0xFF, len(data) >> 8]) + data)
                last[other] = fd, now
finally:
    status = capture.close()
sys.exit(status)
