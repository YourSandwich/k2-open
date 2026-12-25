# The allocations of the lookahead: stock's move_queue_flush_cal allocates one 24-byte entry per
# delayed move and frees only those the peak reaches, so the rest stay allocated
# (notes/issues/mymovie.md). glibc's mtrace logs every allocation with its caller; this counts the
# 24-byte blocks allocated from inside mymovie, and those never freed, over a fixed workload.
# Ours must give stock's counts.
#   tests/harness/run.sh tests/klipper/mymovie_heap.py stock
#   tests/harness/run.sh tests/klipper/mymovie_heap.py /cache/cython/mymovie.cpython-39.so
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import ctypes, os, re, sys
sys.path.insert(0, '/repo/tests/klipper')
import mymovie_work as work
sys.path.insert(0, work.KLIPPY)
work.quiet_c_stdout()

TRACE = '/root/mymovie.mtrace'
LINE = re.compile(r'@ (\S*)\[0x[0-9a-f]+\] ([+-]) (0x[0-9a-f]+)(?: (0x[0-9a-f]+))?$')

if sys.argv[1] == 'stock':
    import mymodule.mymovie as mod
else:
    mod = work.load_ours(sys.argv[1])
th = work.Toolhead(mod)
libc = ctypes.CDLL(None)
os.environ['MALLOC_TRACE'] = TRACE
libc.mtrace()
work.lines(th, 50)
work.path(th, 2)
th.flush(0)
libc.muntrace()

allocated = freed = 0
live = set()
for line in open(TRACE):
    m = LINE.match(line.strip())
    if not m:
        continue
    caller, op, ptr, size = m.groups()
    if op == '+' and size == '0x18' and 'mymovie' in caller:
        allocated += 1
        live.add(ptr)
    elif op == '-' and ptr in live:
        freed += 1
        live.discard(ptr)
print(f'{th.moves} moves, {len(th.flushes)} flushes: 24-byte blocks from mymovie: '
      f'{allocated} allocated, {freed} freed, {len(live)} never freed')
