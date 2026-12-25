# Differential driver for filament_change, run on the stock interpreter against whichever c_helper.so is
# installed at the stock path. Writes one line per call (both colours and the volume) to the file
# given as argv[1], so two runs can be compared exactly.
#
# This file may be distributed under the terms of the GNU GPLv3 license.

import itertools, random, sys

sys.path.insert(0, '/usr/share/klipper/klippy')
import chelper

ffi, lib = chelper.get_ffi()
ffi.cdef('extern float m_max_flush_volume; int main(void); int fflush(void *stream);')
out = open(sys.argv[1], 'w')
scv, tcv = ffi.new('rgb_t *'), ffi.new('rgb_t *')


def volume(section, src, dst):
    # same call shape as box_wrapper's BoxAction.get_flush_len: rgb_t cdata passed by value
    scv.r, scv.g, scv.b = src
    tcv.r, tcv.g, tcv.b = dst
    out.write(f'{section} {src} {dst} {lib.get_flushing_volume(scv[0], tcv[0])}\n')


steps = (0, 51, 102, 153, 204, 255)
lattice = list(itertools.product(steps, repeat=3))
for src, dst in itertools.product(lattice, repeat=2):
    volume('lattice', src, dst)

corners = list(itertools.product((0, 255), repeat=3))
for src, dst in itertools.product(corners, repeat=2):
    volume('corner', src, dst)

rnd = random.Random(1)
for _ in range(1000):
    c = tuple(rnd.randrange(256) for _ in range(3))
    volume('same', c, c)
    for ch in range(3):
        for d in (-1, 1):
            n = list(c)
            n[ch] = min(255, max(0, n[ch] + d))
            volume('near', c, tuple(n))
            volume('near', tuple(n), c)

for _ in range(1000000):
    volume('random', tuple(rnd.randrange(256) for _ in range(3)), tuple(rnd.randrange(256) for _ in range(3)))

# all-equal channels take RGB2HSV's zero-delta branch (and black its zero-Cmax one): every gray level
grays = [(v, v, v) for v in range(256)]
for src, dst in itertools.product(grays, repeat=2):
    volume('gray', src, dst)
for g in grays:
    for c in lattice:
        volume('gray_lattice', g, c)
        volume('gray_lattice', c, g)

out.write(f'm_max_flush_volume {lib.m_max_flush_volume!r}\n')
out.close()
sys.stdout.flush()
lib.main()
lib.fflush(ffi.NULL)
