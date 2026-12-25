# Performance: CPU per move spent in mymovie (PyMove() plus Py_move_queue_flush_cal),
# stock against ours, side by side, 9 interleaved runs per workload. Ours passes at no more than
# 1.25 times stock's median. Under qemu-user only the ratio means anything.
#   tests/harness/run.sh tests/klipper/mymovie_perf.py /cache/cython/mymovie.cpython-39.so
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import statistics, sys
sys.path.insert(0, '/repo/tests/klipper')
import mymovie_work as work
sys.path.insert(0, work.KLIPPY)
work.quiet_c_stdout()
import mymodule.mymovie as stock

ours = work.load_ours(sys.argv[1])
LIMIT = 1.25


def core_per_move(mod, workload, reps):
    th = work.Toolhead(mod)
    workload(th, reps)
    th.flush(0)
    return (th.t_new + th.t_flush) / th.moves * 1e6


worst = 0.
for name, workload, reps in (('print path', work.path, 10), ('collinear lines', work.lines, 100),
                             ('bed mesh splits', work.mesh_path, 20)):
    runs = [(core_per_move(stock, workload, reps), core_per_move(ours, workload, reps)) for _ in range(9)]
    s = statistics.median(r[0] for r in runs)
    o = statistics.median(r[1] for r in runs)
    pairs = sorted(r[1] / r[0] for r in runs)
    worst = max(worst, o / s)
    print(f'{name}: stock {s:.2f} us/move, ours {o:.2f} us/move, ratio {o / s:.3f} '
          f'(per-run ratios {pairs[0]:.3f}..{pairs[-1]:.3f})')
print(f'{"PASS" if worst <= LIMIT else "FAIL"}: worst median ratio {worst:.3f}, limit {LIMIT}')
sys.exit(worst > LIMIT)
