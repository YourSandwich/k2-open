"""The scene of calc_psd: a made-up vibration test in shared memory, as klippy leaves it there, and what comes back."""
import hashlib
import math
import struct
from pathlib import Path

from stage import Program, note

SHM = Path('/dev/shm')
RESULTS = ('psm_freq', 'psm_px', 'psm_py', 'psm_pz')


def sweep(rate, seconds):
    """Rows of time, x, y, z: x and y swing at a rising frequency with a resonance, z only a little."""
    for n in range(int(rate * seconds)):
        t = n / rate
        frequency = 5 + 60 * t / seconds
        swing = math.sin(math.pi * frequency * t)
        yield t, 9000 * swing / (1 + ((frequency - 42) / 4) ** 2), 4000 * swing / (1 + ((frequency - 31) / 6) ** 2), 9800 + 20 * swing


def samples(rows):
    data = b''.join(struct.pack('<4d', *row) for row in rows)
    return struct.pack('<I', 4 + len(data)) + data


def run(title, data):
    if data is not None:
        (SHM / 'psm_samples').write_bytes(data)
    status, text = Program('/usr/bin/calc_psd').end()
    note(f'== {title}: ended with {status}, printed:\n{text}')
    for path in sorted(SHM.iterdir()):
        values = path.read_bytes()
        numbers = [value for value, in struct.iter_unpack('<d', values[:len(values) // 8 * 8])]
        note(f'{path.name}: {len(values)} bytes, sha256 {hashlib.sha256(values).hexdigest()}, highest {max(numbers, default=None)!r}')


run('no samples', None)
run('empty samples', b'')
(SHM / 'psm_samples').unlink()
run('3200 samples a second', samples(sweep(3200, 2)))
run('400 samples a second, the results of the last run still there', samples(sweep(400, 5)))
for name in RESULTS:
    (SHM / name).unlink()
run('one window alone', samples(sweep(400, 0.64)))
run('a segment without room for the count, as klippy makes it, in whole pages', samples(sweep(1600, 0.64))[:-4])
