"""Self-test for rs485_bus.py with two stand-in devices: delivery, no echo, whole frames, chunk headers, records, a collision,
the paced frame time, forwarding while the capture blocks. A case that writes to a device first waits until the bus has
set its devices raw (started), however long the bus takes to start.

usage: python3 tests/emulator/rs485_bus_selftest.py   (also inside the stock rootfs, the bus's own interpreter)
"""
import os, pty, subprocess, sys, tempfile, threading, time, tty
from pathlib import Path

BUS = Path(__file__).with_name('rs485_bus.py')
REQUEST = bytes.fromhex('f7ff04000e0189')  # stock's motor discovery broadcast (rs485.bin of a live run)
QUERY = bytes.fromhex('f78104000e0280')
REPLY_A = bytes.fromhex('f78104000e8100')
REPLY_B = bytes.fromhex('f78204000e8209')
STRAY = bytes(3)


def chunk(data, idle=True):
    """What a framed device receives for one forwarded chunk."""
    return bytes([idle, len(data) & 0xFF, len(data) >> 8]) + data


def started(bus, out):
    """Until the bus has set every device raw, which flushes a device's pending input: its capture opens <out>.log
    only after that (rs485_bus.py, Capture); False if the bus ended first."""
    while not os.path.exists(f'{out}.log'):
        if bus.poll() is not None:
            return False
        time.sleep(0.05)
    return True


def drain(fd):
    time.sleep(0.3)
    os.set_blocking(fd, False)
    try:
        return os.read(fd, 4096)
    except BlockingIOError:
        return b''


with tempfile.TemporaryDirectory() as tmp:
    ends = [pty.openpty() for _ in range(2)]
    for master, slave in ends:
        tty.setraw(master)
    bus = subprocess.Popen([sys.executable, BUS, f'{tmp}/ttyS5', f'{tmp}/rs485', *(os.ttyname(s) for _, s in ends)])
    while not os.path.exists(f'{tmp}/ttyS5'):
        time.sleep(0.1)
    host = os.open(f'{tmp}/ttyS5', os.O_RDWR | os.O_NOCTTY)
    tty.setraw(host)
    (dev_a, _), (dev_b, _) = ends
    checks, sent, received = [], [], []
    os.write(host, REQUEST)
    sent.append(REQUEST)
    checks += [('request reaches device a', drain(dev_a) == chunk(REQUEST)),
               ('request reaches device b', drain(dev_b) == chunk(REQUEST)), ('no echo to klippy', drain(host) == b'')]
    os.write(dev_a, REPLY_A)
    received.append(REPLY_A)
    checks += [('reply reaches klippy as sent', drain(host) == REPLY_A),
               ('reply reaches device b, idle before it', drain(dev_b) == chunk(REPLY_A)),
               ('no echo to device a', drain(dev_a) == b'')]
    os.write(dev_a, REPLY_A[:3])
    checks += [('a frame in pieces is held back', drain(host) == b'')]
    os.write(dev_b, REPLY_B)
    drain(host)
    drain(dev_a)
    os.write(dev_a, REPLY_A[3:])
    received += [REPLY_A[:3], REPLY_B, REPLY_A[3:]]
    checks += [('then forwarded whole', drain(host) == REPLY_A), ('to the device as one chunk', drain(dev_b) == chunk(REPLY_A))]
    os.write(host, REQUEST)
    os.write(dev_b, REPLY_B)
    sent.append(REQUEST)
    received.append(REPLY_B)
    checks += [('two senders a moment apart: idle before each', drain(dev_a) == chunk(REQUEST) + chunk(REPLY_B))]
    drain(host)
    os.write(host, REQUEST + QUERY)
    sent.append(REQUEST + QUERY)
    checks += [('one write of two frames: one contiguous chunk', drain(dev_a) == chunk(REQUEST + QUERY))]
    drain(dev_b)
    os.write(host, QUERY)
    sent.append(QUERY)
    checks += [('the same sender later: idle before', drain(dev_a) == chunk(QUERY))]
    drain(dev_b)
    os.write(dev_b, STRAY)
    received.append(STRAY)
    checks += [('bytes outside a frame: no idle asked', drain(dev_a) == chunk(STRAY, False)),
               ('and to klippy as sent', drain(host) == STRAY)]
    bus.terminate()
    bus.wait()
    collisions = Path(f'{tmp}/rs485.collisions').read_text().splitlines()
    checks += [('klippy stream recorded as written', Path(f'{tmp}/rs485.bin').read_bytes() == b''.join(sent)),
               ('device stream recorded as written', Path(f'{tmp}/rs485.rx').read_bytes() == b''.join(received)),
               ('one collision, device b inside device a\'s frame',
                len(collisions) == 1 and f'sent {REPLY_B.hex()} while ' in collisions[0])]
with tempfile.TemporaryDirectory() as tmp:
    ends = [pty.openpty() for _ in range(2)]
    for master, slave in ends:
        tty.setraw(master)
    bus = subprocess.Popen([sys.executable, BUS, '-', f'{tmp}/link', os.ttyname(ends[0][1]), 'raw:' + os.ttyname(ends[1][1])])
    (dev_a, _), (dev_b, _) = ends
    started(bus, f'{tmp}/link')
    os.write(dev_a, REQUEST)
    checks += [('without a klippy port: to a raw device as sent', drain(dev_b) == REQUEST), ('and no echo', drain(dev_a) == b'')]
    os.write(dev_b, REPLY_B)
    checks += [('from a raw device: framed for the other', drain(dev_a) == chunk(REPLY_B))]
    bus.terminate()
    bus.wait()
    checks += [('link record as written', Path(f'{tmp}/link.rx').read_bytes() == REQUEST + REPLY_B)]
with tempfile.TemporaryDirectory() as tmp:
    ends = [pty.openpty() for _ in range(2)]
    for master, slave in ends:
        tty.setraw(master)
    # FRAME / 0.00001 is 4.3 s, so one sender's frames 0.3 s apart are back to back
    bus = subprocess.Popen([sys.executable, BUS, '--ratio', '0.00001', '-', f'{tmp}/link', *(os.ttyname(s) for _, s in ends)])
    (dev_a, _), (dev_b, _) = ends
    started(bus, f'{tmp}/link')
    os.write(dev_a, REPLY_A)
    first = drain(dev_b)
    os.write(dev_a, REPLY_A)
    checks += [('paced: the same sender within FRAME / r asks no idle',
                first == chunk(REPLY_A) and drain(dev_b) == chunk(REPLY_A, False))]
    bus.terminate()
    bus.wait()
    checks += [('a ratio outside (0, 1] is refused',
                subprocess.run([sys.executable, BUS, '--ratio', '0', '-', f'{tmp}/x'], capture_output=True, timeout=5).returncode != 0)]
with tempfile.TemporaryDirectory() as tmp:
    ends = [pty.openpty() for _ in range(2)]
    for master, slave in ends:
        tty.setraw(master)
    # a bus 2 s late to set its devices raw, as on a loaded host: what a fixed wait would lose
    bus = subprocess.Popen(['sh', '-c', 'sleep 2 && exec "$@"', 'sh', sys.executable, BUS, '-', f'{tmp}/link',
                            *(os.ttyname(s) for _, s in ends)])
    (dev_a, _), (dev_b, _) = ends
    started(bus, f'{tmp}/link')
    os.write(dev_a, REPLY_A)
    checks += [('a bus slow to start: its first device write still arrives', drain(dev_b) == chunk(REPLY_A))]
    bus.terminate()
    bus.wait()
with tempfile.TemporaryDirectory() as tmp:
    ends = [pty.openpty() for _ in range(2)]
    for master, slave in ends:
        tty.setraw(master)
    records = ('rs485.bin', 'rs485.rx', 'rs485.log', 'rs485.collisions')
    for record in records:
        os.mkfifo(f'{tmp}/{record}')  # nobody reads them until the end: every capture write blocks
    bus = subprocess.Popen([sys.executable, BUS, f'{tmp}/ttyS5', f'{tmp}/rs485', *(os.ttyname(s) for _, s in ends)])
    while not os.path.exists(f'{tmp}/ttyS5'):
        time.sleep(0.1)
    host = os.open(f'{tmp}/ttyS5', os.O_RDWR | os.O_NOCTTY)
    tty.setraw(host)
    (dev_a, _), (dev_b, _) = ends
    os.write(host, REQUEST)
    checks += [('capture blocked: the request reaches device a', drain(dev_a) == chunk(REQUEST))]
    os.write(dev_a, REPLY_A)
    checks += [('capture blocked: the reply reaches klippy', drain(host) == REPLY_A)]
    captured = {}
    readers = [threading.Thread(target=lambda r=record: captured.update({r: Path(f'{tmp}/{r}').read_bytes()}),
                                daemon=True) for record in records]
    for reader in readers:
        reader.start()
    bus.terminate()
    status = bus.wait(timeout=60)
    for reader in readers:
        reader.join(timeout=30)
    origin = Path(f'{tmp}/relays.txt')
    checks += [('then a TERM: exit 0, both streams recorded whole', status == 0
                and captured.get('rs485.bin') == REQUEST and captured.get('rs485.rx') == REPLY_A),
               ("the bus's origin line in relays.txt", origin.exists() and origin.read_text().startswith('rs485 origin '))]
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
