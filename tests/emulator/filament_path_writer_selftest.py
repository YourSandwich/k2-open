"""Self-test for renode/filament_path.py's Writer in CPython: a log written by a thread of its own, so its caller never
waits on the file. The file is a FIFO whose pipe the test shrinks to one page and fills first, so the drain's first
write blocks until the test reads:
1. N lines logged while nobody reads: every call returns, where an inline write blocks on the first.
2. Once the test reads, flush() returns, and the FIFO holds the filler, then the N lines in the order logged, each
   stamped by the clock when logged.
3. A child that logs N lines into a full FIFO and leaves its main exits only once its exit's flush has written them
   all: without it the daemon drain dies with the lines queued.

usage: python3 tests/emulator/filament_path_writer_selftest.py
"""
import fcntl
import os
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

RENODE = str(Path(__file__).with_name('renode'))
sys.path.insert(0, RENODE)
import filament_path as fp

N = 2000
BOUND = 60  # s: bounds a failing case only, a correct Writer takes milliseconds
EXPECTED = ''.join('%.6f line %04d\n' % (i, i) for i in range(N)).encode()
CHILD = '''import sys
sys.path.insert(0, sys.argv[1])
import filament_path
ticks = iter(range(int(sys.argv[3])))
log = filament_path.Writer(sys.argv[2], lambda: next(ticks))
for i in range(int(sys.argv[3])):
    log('line %04d' % i)
print('logged', flush=True)
'''


def full_fifo(path):
    """A FIFO at path shrunk to one page and full: its read end (blocking), the filler, the filler's write end."""
    os.mkfifo(path)
    read_end = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
    fill_end = os.open(path, os.O_WRONLY | os.O_NONBLOCK)
    filler = b'\0' * fcntl.fcntl(fill_end, fcntl.F_SETPIPE_SZ, 1)
    assert os.write(fill_end, filler) == len(filler)
    os.set_blocking(read_end, True)
    return read_end, filler, fill_end


def read_all(fd, size):
    """Up to size bytes, fewer once every write end has closed."""
    data = b''
    while len(data) < size:
        chunk = os.read(fd, size - len(data))
        if not chunk:
            break
        data += chunk
    return data


def stamps():
    ticks = iter(range(N))
    return lambda: next(ticks)


def bounded(fn):
    """Whether fn returned within BOUND, run on a thread of its own."""
    thread = threading.Thread(target=fn, daemon=True)
    thread.start()
    thread.join(BOUND)
    return not thread.is_alive()


checks = []
with tempfile.TemporaryDirectory() as scratch:
    path = os.path.join(scratch, 'writer.fifo')
    read_end, filler, _ = full_fifo(path)
    writer = fp.Writer(path, stamps())
    returned = bounded(lambda: [writer('line %04d' % i) for i in range(N)])
    checks.append((f'{N} lines logged while the file blocks: every call returned', returned))
    got = []
    reader = threading.Thread(target=lambda: got.append(read_all(read_end, len(filler) + len(EXPECTED))), daemon=True)
    reader.start()
    flushed = bounded(writer.flush)
    reader.join(BOUND)
    checks.append((f'once read, flush() returned and the FIFO held the filler, then the {N} lines in order as stamped',
                   flushed and got == [filler + EXPECTED]))

    path = os.path.join(scratch, 'exit.fifo')
    read_end, filler, fill_end = full_fifo(path)
    child = subprocess.Popen([sys.executable, '-I', '-c', CHILD, RENODE, path, str(N)], stdout=subprocess.PIPE,
                             text=True)
    said = []
    if not bounded(lambda: said.append(child.stdout.readline())):  # a child blocked in its own write
        child.kill()
    logged = said == ['logged\n']
    os.close(fill_end)  # the child's end is then the last: its exit ends the read
    data = read_all(read_end, len(filler) + len(EXPECTED))
    try:
        child.wait(BOUND)
    except subprocess.TimeoutExpired:
        child.kill()
        child.wait()
    checks.append((f'a child leaving its main with {N} lines queued: its exit wrote them all (exit {child.returncode})',
                   logged and data == filler + EXPECTED and child.returncode == 0))

failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
