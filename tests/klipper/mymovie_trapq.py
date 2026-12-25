# What reaches trapq: stock mymovie and ours, side by side, hand every flushed run of moves to
# chelper's trapq_append_from_moveq exactly as toolhead._process_moves does (toolhead.py:268-316),
# and the moves trapq then holds are read back with trapq_extract_old. Every append result and
# every pulled move must be bit-identical between the two.
#   tests/harness/run.sh tests/klipper/mymovie_trapq.py /cache/cython/mymovie.cpython-39.so
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import hashlib, struct, sys
sys.path.insert(0, '/repo/tests/klipper')
import mymovie_work as work
sys.path.insert(0, work.KLIPPY)
work.quiet_c_stdout()
import chelper
import mymodule.mymovie as stock

ours = work.load_ours(sys.argv[1])
ffi, lib = chelper.get_ffi()
FIELDS = ('print_time', 'move_t', 'start_v', 'accel', 'start_x', 'start_y', 'start_z', 'x_r', 'y_r', 'z_r')


def bits(v):
    return struct.pack('<d', v).hex()


def record(mod):
    out = []
    tqs = [lib.trapq_alloc(), lib.trapq_alloc()]
    pulled = ffi.new('struct pull_move[1000]')
    state = {'print_time': 1., 'cursor': [0., 0.]}

    def on_flush(th, count):
        ret = lib.trapq_append_from_moveq(tqs[0], tqs[1], state['print_time'],
                                          mod.Py_get_moveq_only_data_buffer(), count)
        out.append(f'append {count} -> {bits(ret.extru_last_position)} {bits(ret.next_move_time)}')
        state['print_time'] = ret.next_move_time
        for k, tq in enumerate(tqs):
            lib.trapq_finalize_moves(tq, ret.next_move_time)
            n = lib.trapq_extract_old(tq, pulled, 1000, state['cursor'][k], 1e30)
            for i in range(n - 1, -1, -1):
                out.append(f'  tq{k} ' + ' '.join(bits(getattr(pulled[i], f)) for f in FIELDS))
            if n:
                state['cursor'][k] = pulled[0].print_time + pulled[0].move_t

    th = work.Toolhead(mod, on_flush)
    th.pos = [50., 50., .6, 0.]
    work.path(th, 3)
    work.lines(th, 30)
    work.mesh_path(th, 4)
    th.flush(0)
    for tq in tqs:
        lib.trapq_free(tq)
    return out, th.moves


s, moves = record(stock)
o, _ = record(ours)
pulls = sum(1 for line in s if line.startswith('  tq'))
digest = hashlib.sha256('\n'.join(s).encode()).hexdigest()[:16]
print(f'{moves} moves, {len(s) - pulls} appends, {pulls} trapq moves pulled; digest {digest}')
if s != o:
    first = next(i for i, (a, b) in enumerate(zip(s + [''], o + [''])) if a != b)
    print(f'FAIL at line {first}:\n  stock {s[first] if first < len(s) else "-"}\n  ours  {o[first] if first < len(o) else "-"}')
    sys.exit(1)
print('PASS: every append result and pulled trapq move identical, stock against ours')
