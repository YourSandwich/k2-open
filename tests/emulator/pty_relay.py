"""Relay an MCU port through a new raw PTY at <link>, recording both directions.

usage: pty_relay.py <device> <link> <out>
<out>.tx is host to MCU, <out>.rx is MCU to host (raw msgblocks, for parsedump.py);
<out>.log adds per-read timing and direction (diagnostic, wall-clock based), stamped at the read.
The capture is written by a thread of its own (capture.py), so forwarding never waits on the disk. Before the link
exists, relays.txt next to <out> gets '<name> origin <wall s>', the wall time of stamp 0. A TERM ends the relay
between two reads; it exits once its capture is written, 3 if capture stopped.
"""
import os, pty, select, signal, sys, time, tty
from capture import Capture

device, link, out = sys.argv[1:]
dev = os.open(device, os.O_RDWR | os.O_NOCTTY)
tty.setraw(dev)
master, slave = pty.openpty()
tty.setraw(slave)
start, origin = time.monotonic(), time.time()
with open(os.path.join(os.path.dirname(out), 'relays.txt'), 'a') as relays:
    relays.write(f'{os.path.basename(out)} origin {origin:.6f}\n')
os.symlink(os.ttyname(slave), link)
stop, wake = os.pipe()
os.set_blocking(wake, False)
signal.set_wakeup_fd(wake)
signal.signal(signal.SIGTERM, lambda *_: None)
capture = Capture({'>': (out + '.tx', 'wb', 0), '<': (out + '.rx', 'wb', 0), 'log': (out + '.log', 'w', 1)})
try:
    while True:
        ready = select.select([master, dev, stop], [], [])[0]
        if stop in ready:
            break
        for fd in ready:
            data = os.read(fd, 4096)
            now = time.monotonic() - start
            os.write(dev if fd == master else master, data)
            way = '>' if fd == master else '<'
            capture.put((way, data), ('log', f'{now:.6f} {way} {data.hex()}\n'))
finally:
    status = capture.close()
sys.exit(status)
