"""Self-test for pty_relay.py, the test as both klippy and the MCU, its capture files FIFOs nobody reads until the end:
forwarding goes on while the capture blocks, every read is stamped when it happens, a TERM drains the capture whole,
and past capture.py's BOUND the capture stops as a clean prefix, exit status 3, while forwarding loses nothing.

usage: python3 tests/emulator/pty_relay_selftest.py   (also inside the stock rootfs, the relays' own interpreter)
"""
import os, pty, select, signal, subprocess, sys, tempfile, threading, time, tty
from pathlib import Path

RELAY = Path(__file__).with_name('pty_relay.py')
sys.path.insert(0, str(RELAY.parent))
from capture import BOUND

failed = 0


def check(name, ok, detail=''):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}' + (f': {detail}' if detail else ''))


def receive(fd, size, idle=20):
    """size bytes from fd, or what came before it stayed idle for idle s."""
    got = b''
    while len(got) < size and select.select([fd], [], [], idle)[0]:
        got += os.read(fd, size - len(got))
    return got


def drain(root):
    """Readers for the three capture FIFOs, each keeping what it read up to EOF."""
    captured = {}

    def read(name):
        with open(root / name, 'rb') as f:
            captured[name] = f.read()
    threads = [threading.Thread(target=read, args=(name,), daemon=True) for name in ('cap.tx', 'cap.rx', 'cap.log')]
    for thread in threads:
        thread.start()
    return captured, threads


def relay_run(root, case):
    """Start the relay between a PTY the test drives as the MCU and root/link, run case(host, mcu) with the capture
    blocked, 1 s later drain and TERM it: (case's result, relay's exit status, stderr, captured files, unblocking wall
    time)."""
    mcu, device = pty.openpty()
    tty.setraw(mcu)
    for name in ('cap.tx', 'cap.rx', 'cap.log'):
        os.mkfifo(root / name)
    relay = subprocess.Popen([sys.executable, str(RELAY), os.ttyname(device), str(root / 'link'), str(root / 'cap')],
                             stderr=subprocess.PIPE, text=True)
    try:
        deadline = time.monotonic() + 30
        while not (root / 'link').exists() and deadline > time.monotonic():
            time.sleep(0.05)
        host = os.open(root / 'link', os.O_RDWR | os.O_NOCTTY)
        tty.setraw(host)
        result = case(host, mcu)
        time.sleep(1)
        unblocked = time.time()
        captured, threads = drain(root)
        relay.send_signal(signal.SIGTERM)
        status = relay.wait(timeout=120)
        for thread in threads:
            thread.join(timeout=30)
        return result, status, relay.stderr.read(), captured, unblocked
    finally:
        if relay.poll() is None:
            relay.kill()


def log_rows(text):
    return [(float(p[0]), p[1], bytes.fromhex(p[2])) for p in (line.split() for line in text.splitlines())]


def exchange(host, mcu):
    """20 blocks each way, one at a time, each awaited at the other end: the bytes sent each way, or None at the first
    block that did not arrive."""
    sent = {'>': b'', '<': b''}
    for i in range(20):
        for way, src, dst, block in (('>', host, mcu, bytes([i]) * (10 + i)),
                                     ('<', mcu, host, bytes([100 + i]) * (5 + i))):
            os.write(src, block)
            if receive(dst, len(block)) != block:
                return None
            sent[way] += block
    return sent


def flood(host, mcu):
    """BOUND / 2 bytes host to MCU, read at the MCU end as they come: (sent, received). Each read costs its capture
    about three times its size (the bytes and their hex line), so this passes BOUND."""
    payload = bytes(range(256)) * (BOUND // 2 // 256)
    received = []
    reader = threading.Thread(target=lambda: received.append(receive(mcu, len(payload))))
    reader.start()
    view = memoryview(payload)
    while view and select.select([], [host], [], 20)[1]:
        view = view[os.write(host, view[:4096]):]
    reader.join()
    return payload, received[0]


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp) / 'blocked'
    root.mkdir()
    started = time.time()
    sent, status, err, captured, unblocked = relay_run(root, exchange)
    check('forwarding with the capture blocked: 20 blocks each way arrive', sent is not None)
    if sent is not None:
        rows = log_rows(captured.get('cap.log', b'').decode())
        origin = [line.split() for line in (root / 'relays.txt').read_text().splitlines()] \
            if (root / 'relays.txt').exists() else []
        check('relays.txt: one origin line, at the start', len(origin) == 1 and origin[0][:2] == ['cap', 'origin']
              and started - 1 < float(origin[0][2]) < unblocked, str(origin))
        check('drained on TERM: exit 0, .tx and .rx whole', status == 0 and captured.get('cap.tx') == sent['>']
              and captured.get('cap.rx') == sent['<'], f'exit {status} {err.strip()!r}')
        check('the log in its format, matching .tx and .rx',
              all(b''.join(d for _, w, d in rows if w == way) == sent[way] for way in '><'), f'{len(rows)} lines')
        last = float(origin[0][2]) + max(t for t, _, _ in rows) if rows and len(origin) == 1 else None
        check('every read stamped while the capture was blocked, 1 s before it unblocked',
              last is not None and last < unblocked - 0.5, f'last read at {last}, unblocked at {unblocked:.6f}')

    root = Path(tmp) / 'overflow'
    root.mkdir()
    (payload, received), status, err, captured, _ = relay_run(root, flood)
    tx = captured.get('cap.tx', b'')
    rows = log_rows(captured.get('cap.log', b'').decode())
    check(f'past BOUND: all {len(payload)} bytes forwarded', received == payload, f'{len(received)} arrived')
    check('past BOUND: exit 3, the loss reported', status == 3 and 'lost' in err, f'exit {status} {err.strip()!r}')
    check('past BOUND: .tx a clean prefix, the log matching it', 0 < len(tx) < len(payload)
          and tx == payload[:len(tx)] and b''.join(d for _, w, d in rows if w == '>') == tx, f'{len(tx)} captured')
sys.exit(failed > 0)
