# Workloads shared by the mymovie gates (tests/klipper/mymovie_trapq.py, _heap.py, _perf.py): the calls
# toolhead.py and bed_mesh.py make into mymovie, on stock-shaped buffers, for any module with
# stock's API (stock's mymodule.mymovie or ours loaded beside it).
#
# This file may be distributed under the terms of the GNU GPLv3 license.
import importlib.machinery, importlib.util, math, os, sys, time
import numpy as np

KLIPPY = '/usr/share/klipper/klippy'


def load_ours(path):
    # a second module named mymovie (PyInit_mymovie), so stock's mymodule.mymovie stays loaded beside it
    loader = importlib.machinery.ExtensionFileLoader('mymovie', path)
    module = importlib.util.module_from_spec(importlib.util.spec_from_file_location('mymovie', path, loader=loader))
    loader.exec_module(module)
    return module


def quiet_c_stdout():
    # the module's C prints (set_extruder_info, the splitter) go to fd 1; keep the gate's own output apart
    sys.stdout = os.fdopen(os.dup(1), 'w', buffering=1)
    devnull = os.open(os.devnull, os.O_WRONLY)
    os.dup2(devnull, 1)


class Toolhead:
    """toolhead.py move / simple_move / MoveQueue (:27-80, :443-572) with the board's [printer] and
    [extruder] values (config/F008_CR0CN240319C13/printer.cfg), as tests/klipper/mymovie_drive.py sets them."""
    def __init__(self, mod, on_flush=None):
        self.mod, self.on_flush = mod, on_flush
        self.da = np.array([0.0] * 14, dtype=np.float64)
        mod.Py_set_cur_move_addr(self.da.ctypes.data)
        self.da[0:4] = [30000., 800., 10.**2 * (math.sqrt(2.) - 1.) / 30000., 30000.]
        mod.Py_set_corexykin_info(-10., 352.5, -6.2, 400., -10., 360., 30., 1000.)
        self.heater = np.array([1], dtype=np.int32)
        area = math.pi * (1.75 * .5)**2
        self.info = np.array([self.heater.ctypes.data, 800. * .64 / area, 30000. * .64 / area, 100. / area,
                              .4, 1000., 1.], dtype=np.float64)
        mod.Py_set_extruder_info(self.info.ctypes.data)
        self.queue, self.pos, self.junction_flush = [], [0.] * 4, 2.0
        self.moves, self.t_new, self.t_flush, self.flushes = 0, 0., 0., []

    def move(self, target, speed):
        self.da[4:8], self.da[8:12], self.da[12] = self.pos, target, speed
        self.simple_move(target)

    def simple_move(self, target):
        t = time.process_time()
        m = self.mod.PyMove()
        self.t_new += time.process_time() - t
        self.moves += 1
        status = self.da[13]
        if status == 0.:
            self.pos[:] = list(target)
        elif status == 1.:
            self.pos[3] = target[3]
        else:
            return
        self.queue.append(m)
        if len(self.queue) > 1:
            self.junction_flush -= m.min_move_t
            if self.junction_flush <= 0.:
                self.flush(1)

    def flush(self, lazy=0):
        self.junction_flush = .25
        n = len(self.queue)
        if not n:
            return
        t = time.process_time()
        count = self.mod.Py_move_queue_flush_cal(n, lazy)
        self.t_flush += time.process_time() - t
        self.flushes.append(count)
        if count:
            if self.on_flush:
                self.on_flush(self, count)
            self.mod.Py_move_queue_del(count)
            del self.queue[:count]


def path(th, reps):
    # perimeters, an arc in short segments, retract, z-hop and travel, extrude-only priming
    e = th.pos[3]
    for _ in range(reps):
        for layer in range(2):
            z = .2 + .2 * layer
            th.move([50., 50., z + .4, e], 30.)
            th.move([50., 50., z, e], 30.)
            e += .8
            th.move([50., 50., z, e], 40.)
            for x, y in ((150., 50.), (150., 150.), (50., 150.), (50., 50.)):
                e += 3.3
                th.move([x, y, z, e], 200.)
            for k in range(1, 25):
                a = k * math.pi / 24
                e += .05
                th.move([100. + 30. * math.cos(a), 100. + 30. * math.sin(a), z, e], 120.)
            e -= .8
            th.move([70., 100., z, e], 40.)
            th.move([70., 100., z + .4, e], 30.)
            th.move([200., 200., z + .4, e], 500.)


def lines(th, reps):
    # slicer-split straight lines: 40 collinear 0.5 mm extruding segments, a 0.5 mm step, back
    e, y = th.pos[3], 20.
    for r in range(reps):
        x0, step = (20., .5) if r % 2 == 0 else (40., -.5)
        for k in range(1, 41):
            e += .02
            th.move([x0 + step * k, y, .2, e], 300.)
        y += .5
        e += .02
        th.move([x0 + step * 40, y, .2, e], 300.)


def mesh_path(th, reps):
    # extras/bed_mesh.py BedMesh.move (:245-284) over a 25 x 25 mesh (printer.cfg:357-369),
    # fade 5..50, with a slope steep enough to split
    mod = th.mod
    info = np.array([0.0] * 13, dtype=np.float64)
    count = 25
    matrix = np.full(count * count, 0., dtype=np.float64)
    matrix[0:] = [0.03 * (k // count) - 0.02 * (k % count) + 0.001 * (k % 7) for k in range(count * count)]
    dist = (345. - 5.) / (count - 1)
    info[0:5] = [1234.5, True, 0., 0., 1]
    info[5:13] = [5., count, dist, 5., count, dist, 0., matrix.ctypes.data]
    move_array = np.array([0.0] * 13, dtype=np.float64)
    move_array[9:12] = [5., 50., 45.]
    splitter = mod.PyMoveSplitter(.01, 1.)
    splitter.initialize(info.ctypes.data, .05)
    last = list(th.pos)
    for r in range(reps):
        for newpos, speed in (([40., 25. + r, .2, last[3] + 1.], 150.), ([300., 25. + r, .2, last[3] + 9.], 250.),
                              ([300., 300. - r, 2.2, last[3] + 9.], 300.), ([40., 300. - r, 27.5, last[3] + 9.], 300.),
                              ([40., 25. + r, .4, last[3] + 9.], 300.)):
            factor = mod.Py_get_z_factor(move_array.ctypes.data, newpos[2])
            move_array[0:4], move_array[4:8], move_array[8], move_array[12] = last, newpos, factor, speed
            splitter.build_move(move_array.ctypes.data)
            while True:
                splitter.split_for_loop(move_array.ctypes.data)
                if move_array[4] != 0:
                    break
                th.simple_move(list(move_array[0:4]))
            last = list(newpos)
