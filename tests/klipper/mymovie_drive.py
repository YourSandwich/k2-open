# Runs mymovie's scenarios on Creality's interpreter in its root file system and prints one record each, the same in
# every run:
#
#     tests/harness/run.sh tests/klipper/mymovie_drive.py stock [scenario ...]
#     tests/harness/run.sh tests/klipper/mymovie_drive.py ours <implementation, container path> [scenario ...]
#
# `ours` lays the given .py or .so over mymodule/mymovie.cpython-39.so in the run's throwaway overlay. CPU times go to
# stderr.
# Each scenario has an interpreter of its own: the C++ state belongs to the process, and some stock paths end it. C
# output is unbuffered and so stands at the call that printed it; addresses get names (@addr lines), doubles are
# float.hex().
#
# The toolhead double here follows Klipper's klippy/toolhead.py, Copyright (C) 2016-2021  Kevin O'Connor <kevin@koconnor.net>
# This file may be distributed under the terms of the GNU GPLv3 license.

import ctypes, math, os, re, shutil, signal, struct, subprocess, sys, time, warnings

KLIPPY = '/usr/share/klipper/klippy'
STOCK = f'{KLIPPY}/mymodule/mymovie.cpython-39.so'
OBJ_ADDR = re.compile(r' at 0x[0-9a-f]+')
GETSETS = ('start_pos', 'end_pos', 'axes_d', 'axes_r', 'start_v', 'cruise_v', 'end_v', 'accel_t',
           'cruise_t', 'decel_t', 'accel', 'junction_deviation', 'is_kinematic_move', 'move_d',
           'min_move_t', 'max_start_v2', 'max_cruise_v2', 'delta_v2', 'max_smoothed_v2',
           'smooth_delta_v2')
# Move layout as chelper/trapq.c (move_data_t_in_trapq) reads it through
# Py_get_moveq_only_data_buffer: name, offset, number of doubles (0: a 32-bit int)
LAYOUT = (('start_pos', 0x00, 4), ('end_pos', 0x20, 4), ('start_v', 0x40, 1), ('cruise_v', 0x48, 1),
          ('end_v', 0x50, 1), ('accel_t', 0x58, 1), ('cruise_t', 0x60, 1), ('decel_t', 0x68, 1),
          ('accel', 0x70, 1), ('junction_deviation', 0x78, 1), ('is_kinematic_move', 0x80, 0),
          ('axes_d', 0x88, 4), ('move_d', 0xa8, 1), ('axes_r', 0xb0, 4), ('min_move_t', 0xd0, 1),
          ('max_start_v2', 0xd8, 1), ('max_cruise_v2', 0xe0, 1), ('delta_v2', 0xe8, 1),
          ('max_smoothed_v2', 0xf0, 1), ('smooth_delta_v2', 0xf8, 1))
NEXT = 0x100

SCENARIOS = {}
OBJECTS = {}    # id(object) -> name in the record
ADDRESSES = {}  # address -> name in the record


def scenario(fn):
    SCENARIOS[fn.__name__.replace('__', '/')] = fn
    return fn


# ---- record helpers (child) ----

def out(line):
    print(line, flush=True)


def h(v):
    if isinstance(v, bool):
        return repr(v)
    if id(v) in OBJECTS:
        return OBJECTS[id(v)]
    if isinstance(v, float) or type(v).__name__ in ('float64', 'float32'):
        v = float(v)
        if v in ADDRESSES:
            return ADDRESSES[v]
        return v.hex() if v == v else 'nan:%016x' % struct.unpack('<Q', struct.pack('<d', v))[0]
    if isinstance(v, int) or type(v).__name__ in ('int32', 'int64'):
        return ADDRESSES.get(int(v), repr(int(v)))
    if isinstance(v, (list, tuple)) or type(v).__name__ == 'ndarray':
        return '[' + ', '.join(map(h, v)) + ']'
    return OBJ_ADDR.sub('', repr(v))


def name(obj, label):
    OBJECTS[id(obj)] = label
    return obj


def addr(label, value):
    ADDRESSES[value] = f'<{label}>'
    out(f'@addr {label} {value}')
    return value


def call(label, fn, *args, **kwargs):
    shown = ', '.join([*map(h, args), *(f'{k}={h(v)}' for k, v in kwargs.items())])
    out(f'{label}({shown})')
    try:
        ret = fn(*args, **kwargs)
    except Exception as e:
        out(f'  !! {type(e).__name__}: {OBJ_ADDR.sub("", str(e))}')
        return None
    out(f'  -> {h(ret)}')
    return ret


def getsets(move, indent='  '):
    for g in GETSETS:
        try:
            out(f'{indent}{g} = {h(getattr(move, g))}')
        except Exception as e:
            out(f'{indent}{g} !! {type(e).__name__}: {OBJ_ADDR.sub("", str(e))}')


def raw_move(address):
    vals = {}
    for field, off, n in LAYOUT:
        if n == 0:
            vals[field] = ctypes.c_int32.from_address(address + off).value
        else:
            vals[field] = [ctypes.c_double.from_address(address + off + 8 * i).value for i in range(n)]
            if n == 1:
                vals[field] = vals[field][0]
    return vals, ctypes.c_uint32.from_address(address + NEXT).value


# ---- stock-shaped setup ----

def toolhead_buffer():
    # toolhead.py:96-107; [printer] values of config/F008_CR0CN240319C13/printer.cfg:375-379
    # (velocity 800, accel 30000, accel_to_decel 30000, square corner velocity 10), written as
    # toolhead.py:128-144 and _calc_junction_deviation (:698-706) write them
    _double_array = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]
    double_array = np.array(_double_array, dtype=np.float64)
    double_array_ptr_int = addr('double_array', double_array.ctypes.data)
    call('Py_set_cur_move_addr', mymovie.Py_set_cur_move_addr, double_array_ptr_int)
    double_array[1] = 800.
    double_array[0] = 30000.
    double_array[2] = 10.**2 * (math.sqrt(2.) - 1.) / 30000.
    double_array[3] = min(30000., 30000.)
    return double_array


HOMED = ((-10., 352.5), (-6.2, 400.), (-10., 360.))  # printer.cfg:67-93 position_min/max
UNHOMED = ((1.0, -1.0),) * 3                        # kinematics/corexy.py:34


def kin_limits(limits):
    # kinematics/corexy.py:38-41; max_z_velocity 30, max_z_accel 1000 from printer.cfg:378,380
    call('Py_set_corexykin_info', mymovie.Py_set_corexykin_info, limits[0][0], limits[0][1],
         limits[1][0], limits[1][1], limits[2][0], limits[2][1], 30., 1000.)


def extruder_buffers(can_extrude=1):
    # heater: extras/heaters.py:20-22, [0] = can_extrude (:70, :127)
    _info_array = [0] * 1
    with warnings.catch_warnings():
        warnings.simplefilter('ignore', DeprecationWarning)
        heater = np.array(_info_array, dtype=np.int)
    heater_addr = addr('heater_info', heater.ctypes.data)
    heater[0] = can_extrude
    # extruder: kinematics/extruder.py:184-186, values as :200-231 derive them from [extruder]
    # (printer.cfg:127-136: nozzle 0.4, filament 1.75, cross section 100, only distance 1000)
    # and [printer]; written as :253-259
    _info_array = [0.0] * (7)
    info = np.array(_info_array, dtype=np.float64)
    info_addr = addr('extruder_info', info.ctypes.data)
    nozzle_diameter = 0.4
    filament_area = math.pi * (1.75 * .5)**2
    def_max_extrude_ratio = 4. * nozzle_diameter**2 / filament_area
    info[0] = heater_addr
    info[1] = 800. * def_max_extrude_ratio
    info[2] = 30000. * def_max_extrude_ratio
    info[3] = 100. / filament_area
    info[4] = nozzle_diameter
    info[5] = 1000.0
    info[6] = 1.
    call('Py_set_extruder_info', mymovie.Py_set_extruder_info, info_addr)  # toolhead.py:178-179
    return heater, info


class Toolhead:
    """toolhead.py move (:503-572), simple_move (:443-498) and MoveQueue (:27-80) as they touch
    mymovie; _process_moves (:268-316) reads the queue the way trapq_append_from_moveq does."""
    def __init__(self, da, pos=(0., 0., 0., 0.), verbose=True):
        self.da, self.commanded_pos, self.verbose = da, list(pos), verbose
        self.queue, self.junction_flush, self.n = [], 2.0, 0  # set_flush_time(buffer_time_high), :159
        self.da[4:8] = self.commanded_pos                     # :120-123

    def move(self, newpos, speed):
        self.da[4:8] = self.commanded_pos
        self.da[8:12] = newpos
        self.da[12] = speed
        return self.simple_move(newpos)

    def simple_move(self, newpos):
        self.n += 1
        m = name(mymovie.PyMove(), f'm{self.n}')
        status = self.da[13]
        if self.verbose:
            out(f'm{self.n} = PyMove() target {h(list(newpos))} speed {h(self.da[12])}')
            out(f'  double_array = {h(self.da)}')
            getsets(m, '  m.')
        if status == 0:
            self.commanded_pos[:] = newpos
        elif status == 1:
            self.commanded_pos[3] = newpos[3]
        else:
            return m
        self.add_move(m)
        return m

    def add_move(self, m):
        self.queue.append([m, []])
        if len(self.queue) == 1:
            return
        self.junction_flush -= m.min_move_t
        if self.junction_flush <= 0.:
            self.flush(lazy=True)

    def flush(self, lazy=False):
        self.junction_flush = 0.250
        flush_count = len(self.queue)
        if not flush_count:
            return
        count = mymovie.Py_move_queue_flush_cal(flush_count, lazy)
        out(f'Py_move_queue_flush_cal({flush_count}, {lazy}) -> {h(count)}')
        if count:
            self.process(self.queue[:count])
            out(f'Py_move_queue_del({count}) -> {h(mymovie.Py_move_queue_del(count))}')
            del self.queue[:count]

    def process(self, moves):
        head = mymovie.Py_get_moveq_only_data_buffer()
        for i, (m, _) in enumerate(moves):
            vals, nxt = raw_move(head)
            same = all(h(vals[f]) == h(getattr(m, f)) for f in vals)
            line = ' '.join(h(vals[f]) for f in ('start_v', 'cruise_v', 'end_v', 'accel_t', 'cruise_t', 'decel_t'))
            out(f'  {OBJECTS[id(m)]} raw==getsets {same} v/t {line}')
            if nxt == 0 and i + 1 < len(moves):
                out('  next is NULL inside the flushed run')
            head = nxt


# ---- scenarios ----

@scenario
def convert__doubles():
    f = mymovie.Py_fast_convert_to_int
    for x in (0.0, -0.0, 0.5, -0.5, 0.9999999999999999, 1.5, -1.5, 2.5, -2.5, 123456789.987654321,
              -123456789.987654321, 2.**31 - 0.5, 2.**31, 2.**32, -2.**31 - 1., 2.**52 - 0.5,
              2.**53, 2.**53 + 2., 2.**62, 2.**63 - 1024., 2.**63, -2.**63, -2.**63 - 2048., 1e19,
              -1e19, 1e300, -1e300, 5e-324, math.inf, -math.inf, math.nan, -math.nan,
              # clocksync.py:148/:209 shapes: print_time * mcu_freq
              12.345678 * 300000000., 98765.4321 * 24000000.):
        call('Py_fast_convert_to_int', f, x)


@scenario
def convert__arguments():
    f = mymovie.Py_fast_convert_to_int

    class Floaty:
        def __float__(self):
            return 2.75

    class BadFloat:
        def __float__(self):
            raise ValueError('nope')

    for x in (7, -7, 2**60, 2**80, 2**1100, True, np.float64(3.75), np.int32(9), Floaty(), BadFloat(),
              None, '1.5', b'1', [1.0]):
        call('Py_fast_convert_to_int', f, x)
    call('Py_fast_convert_to_int', f)
    call('Py_fast_convert_to_int', f, 1.0, 2.0)
    call('Py_fast_convert_to_int', f, x=1.0)


@scenario
def monotonic__clock():
    f = mymovie.Py_get_monotonic
    raw = mono = 0
    for _ in range(20):
        r1 = time.clock_gettime(time.CLOCK_MONOTONIC_RAW)
        m1 = time.clock_gettime(time.CLOCK_MONOTONIC)
        v = f()
        m2 = time.clock_gettime(time.CLOCK_MONOTONIC)
        r2 = time.clock_gettime(time.CLOCK_MONOTONIC_RAW)
        raw += r1 <= v <= r2
        mono += m1 <= v <= m2
    out(f'type {type(v).__name__}; within CLOCK_MONOTONIC_RAW brackets {raw}/20, within CLOCK_MONOTONIC brackets {mono}/20')
    vals = [f() for _ in range(2000)]
    out(f'non-decreasing over 2000 calls: {all(a <= b for a, b in zip(vals, vals[1:]))}')
    call('Py_get_monotonic', f, 1)
    call('Py_get_monotonic', f, x=1)


@scenario
def setters__arguments():
    da = toolhead_buffer()
    for v in (0, 2**32 - 1, 2**32, -1, 3.9, True, None, '1'):
        call('Py_set_cur_move_addr', mymovie.Py_set_cur_move_addr, v)
    call('Py_set_cur_move_addr', mymovie.Py_set_cur_move_addr, da.ctypes.data)
    for v in (0, -1, 2**32, 0.5, None):
        call('Py_set_extruder_info', mymovie.Py_set_extruder_info, v)
    f = mymovie.Py_set_corexykin_info
    call('Py_set_corexykin_info', f, 1, 2, 3, 4, 5, 6, 7, 8)
    call('Py_set_corexykin_info', f, -10., 352.5, -6.2, 400., -10., 360., 30., 1000.)
    call('Py_set_corexykin_info', f, x_min=1., x_max=2., y_min=3., y_max=4., z_min=5., z_max=6.,
         max_z_velocity=1.25, max_z_accel=-0.5)
    call('Py_set_corexykin_info', f, 1., 2., 3., 4., 5., 6., 7.)
    call('Py_set_corexykin_info', f, 1., 2., 3., 4., 5., 6., 7., 8., 9.)
    call('Py_set_corexykin_info', f, 1., 2., 3., 4., 5., 6., 7., '8')
    call('Py_set_corexykin_info', f, math.nan, math.inf, -0.0, 1e300, 5e-324, 1e-300, math.nan, math.inf)


@scenario
def pymove__no_buffer():
    out('PyMove() before any Py_set_cur_move_addr')
    mymovie.PyMove()
    out('returned')


@scenario
def pymove__zero_buffer():
    # tests/klipper/mymovie.setup.py: the buffer stock registers, all zeros
    da = toolhead_buffer()
    da[:] = 0.
    m = name(mymovie.PyMove(), 'm')
    out(f'double_array = {h(da)}')
    getsets(m)
    call('Py_set_cur_move_addr', mymovie.Py_set_cur_move_addr, 0)
    call('PyMove', mymovie.PyMove)
    out('returned')


@scenario
def pymove__statuses():
    da = toolhead_buffer()
    kin_limits(HOMED)
    th = Toolhead(da)
    for newpos, speed in (
        ((100., 100., 0., 0.), 300.),          # XY
        ((101., 100.5, 0.2, 0.), 300.),        # XYZ, move_d < 2: Creality z_ratio curve
        ((150., 150., 5., 0.), 300.),          # XYZ, move_d >= 2
        ((150., 150., 5.2, 0.), 30.),          # Z only, move_d < 0.5
        ((150., 150., 15., 0.), 30.),          # Z only, move_d >= 0.5
        ((150., 150., 14.5, 0.), 30.),         # Z only, exactly 0.5
        ((150., 150., 10., 0.), 30.),          # Z down
        ((150., 150., 10., 1e-20), 40.),       # extrude only, |e| < 1e-18: no inverse taken
        ((150., 150., 10., 5.), 40.),          # extrude only
        ((150., 150., 10., 4.), 40.),          # retract only
        ((150., 150., 10., 4.), 40.),          # zero move
        ((150. + 1e-10, 150., 10., 4.), 40.),  # xyz below 1e-9, no e
        ((150. + 1e-10, 150., 10., 5.), 40.),  # xyz below 1e-9 with e
        ((400., 150., 10., 5.), 300.),         # x past max
        ((150., -7., 10., 5.), 300.),          # y below min
        ((150., 150., 361., 5.), 300.),        # z past max
        ((150., 150., -10., 5.), 300.),        # z exactly at min
        ((352.5, 400., 10., 5.), 300.),        # x, y exactly at max
        ((200., 200., 10., 5.), 0.),           # speed 0
        ((210., 200., 10., 5.), 5000.),        # speed above max_velocity
        ((220., 200., 10., 5.), -50.),         # negative speed
        ((230., 200., 10., 5.), math.inf),     # infinite speed
        ((240., 200., 10., 5.), math.nan),     # NaN speed
        ((math.nan, 200., 10., 5.), 100.),     # NaN target x
        ((240., 200., math.nan, 5.), 100.),    # NaN target z
        ((math.inf, 200., 10., 5.), 100.),     # infinite target x
            ((240., 200., 10., math.nan), 100.)):  # NaN e
        th.move(newpos, speed)
    th.commanded_pos[:] = [400., 150., 10., 5.]  # set_position past max on x, then a pure y move
    th.move((400., 160., 10., 5.), 100.)


@scenario
def pymove__unhomed():
    da = toolhead_buffer()
    kin_limits(UNHOMED)
    th = Toolhead(da)
    for newpos in ((10., 0., 0., 0.), (0., 10., 0., 0.), (0., 0., 10., 0.), (0., 0., 0., 3.),
                   (0., 0., 0., 3.)):
        th.move(newpos, 100.)
    kin_limits(((-10., 352.5), UNHOMED[1], (-10., 360.)))
    th.move((10., 0., 0., 3.), 100.)
    th.move((20., 10., 0., 3.), 100.)


@scenario
def pymove__extruder():
    da = toolhead_buffer()
    kin_limits(HOMED)
    heater, info = extruder_buffers(can_extrude=0)
    out(f'heater = {h(heater)} extruder_info = {h(info)}')
    th = Toolhead(da, (100., 100., 1., 0.))
    th.move((110., 100., 1., 0.4), 300.)   # cold: XY with e
    th.move((100., 100., 1., 2.), 40.)     # cold: extrude only
    th.move((100., 100., 1., -1.), 40.)    # cold: retract
    th.move((110., 100., 1., 0.), 300.)    # cold: XY without e
    heater[0] = 1

    def rel(dx, de, speed):  # relative to the commanded position, as G91 would give it
        x, y, z, e = th.commanded_pos
        th.move((x + dx, y, z, e + de), speed)
    rel(0., 5., 40.)        # extrude only within max_e_dist
    rel(0., 1001., 40.)     # extrude only past max_e_dist
    rel(0., -1000., 40.)    # retract of exactly max_e_dist
    rel(10., .4, 300.)      # XY with e, ratio within max_extrude_ratio
    rel(1., 50., 300.)      # overextrude
    rel(.1, 5., 300.)       # over the ratio, but e <= nozzle_diameter * ratio
    rel(10., -1., 300.)     # XY with retract: extrude-only limits
    rel(10., -1001., 300.)  # XY with retract past max_e_dist
    rel(10., math.nan, 300.)  # NaN e with XY
    heater[0] = 0
    th.commanded_pos[3] = 0.  # G92 E0: toolhead.set_position (:384-393) only rewrites the buffer
    rel(200., 1e-17, 300.)  # cold, |axis_r| < 1e-18: no extruder check
    rel(-200., 1e-15, 300.)  # cold, |axis_r| >= 1e-18: -4
    heater[0] = 2
    rel(0., 2., 40.)
    call('Py_set_extruder_info', mymovie.Py_set_extruder_info, 0)
    rel(0., 2000., 40.)


@scenario
def pymove__heater_address_zero():
    da = toolhead_buffer()
    kin_limits(HOMED)
    heater, info = extruder_buffers()
    info[0] = 0.
    th = Toolhead(da)
    th.move((10., 0., 0., 0.), 100.)
    out('extruding move with extruder_info[0] = 0.0')
    th.move((20., 0., 0., 1.), 100.)
    out('returned')


@scenario
def pymove__getsets():
    da = toolhead_buffer()
    kin_limits(HOMED)
    th = Toolhead(da, verbose=False)
    m = th.move((10., 0., 0., 0.), 100.)
    out('status 0 move')
    getsets(m)
    w = name(th.move((10., 0., 0., 0.), 100.), 'w')
    out(f'w: status {h(da[13])} (not queued)')
    for g in GETSETS[4:]:
        for v in (1.5, 7, True, -0.0, math.nan, 2**1100, '1', None, np.float64(0.25)):
            try:
                setattr(w, g, v)
                res = f'-> {h(getattr(w, g))}'
            except Exception as e:
                res = f'!! {type(e).__name__}: {e}'
            out(f'w.{g} = {h(v)} {res}')
        try:
            delattr(w, g)
            out(f'del w.{g} -> {h(getattr(w, g))}')
        except Exception as e:
            out(f'del w.{g} !! {type(e).__name__}: {e}')
    for g in GETSETS[:4]:
        for v in ([1., 2., 3., 4.], (5, 6, 7, 8), np.array([.5, .25, .125, 1.]), [9., 8., 7.],
                  [1., 2., 3., 4., 5.], [11., 12., 'x', 14.], iter([1., 2., 3., 4.]), None, 3.0,
                  'abcd', {0: 1., 1: 2., 2: 3., 3: 4.}):
            try:
                setattr(w, g, v)
                res = f'-> {h(getattr(w, g))}'
            except Exception as e:
                res = f'!! {type(e).__name__}: {e}; now {h(getattr(w, g))}'
            shown = type(v).__name__ if isinstance(v, dict) or hasattr(v, '__next__') else h(v)
            out(f'w.{g} = {shown} {res}')
        try:
            delattr(w, g)
            out(f'del w.{g} -> {h(getattr(w, g))}')
        except Exception as e:
            out(f'del w.{g} !! {type(e).__name__}: {e}')
        read = getattr(w, g)
        read[0] = 99.
        out(f'w.{g} is a fresh list per read: {getattr(w, g) is not getattr(w, g)}; '
            f'writing into a read list changes the move: {getattr(w, g)[0] == 99.}')
    for v in (0, 1, 2, -1, 2**31, 2**40, 1.9, True, None, '1'):
        try:
            w.is_kinematic_move = v
            res = f'-> {h(w.is_kinematic_move)}'
        except Exception as e:
            res = f'!! {type(e).__name__}: {e}'
        out(f'w.is_kinematic_move = {h(v)} {res}')
    try:
        w.new_attribute = 1
        out('w.new_attribute = 1 accepted')
    except Exception as e:
        out(f'w.new_attribute = 1 !! {type(e).__name__}: {e}')


@scenario
def pymove__methods():
    da = toolhead_buffer()
    kin_limits(HOMED)
    extruder_buffers()
    th = Toolhead(da, verbose=False)
    a = name(th.move((10., 0., 0., 0.), 100.), 'a')
    for args, kwargs in (((50., 1000.), {}), ((200., 50000.), {}), ((), {'speed': 20., 'accel': 500.}),
                         ((math.nan, 100.), {}), ((10., math.nan), {}), ((0., 0.), {}), ((-5., -5.), {}),
                         ((10.,), {}), ((1., 2., 3.), {}), (('1', 2.), {}), ((1., 2.), {'speed': 1.})):
        call('a.limit_speed', a.limit_speed, *args, **kwargs)
        out(f'  max_cruise_v2 {h(a.max_cruise_v2)} min_move_t {h(a.min_move_t)} accel {h(a.accel)} '
            f'delta_v2 {h(a.delta_v2)} smooth_delta_v2 {h(a.smooth_delta_v2)}')
    j = ('start_v', 'cruise_v', 'end_v', 'accel_t', 'cruise_t', 'decel_t')
    b = name(th.move((20., 0., 0., 0.), 100.), 'b')
    for args, kwargs in (((0., 10000., 0.), {}), ((100., 10000., 2500.), {}), ((0., 0., 0.), {}),
                         ((-1., 100., 0.), {}), ((0., 1e12, 0.), {}), ((), {'start_v2': 1, 'cruise_v2': 4, 'end_v2': 1}),
                         ((1., 2.), {}), ((math.nan, 1., 1.), {})):
        call('b.set_junction', b.set_junction, *args, **kwargs)
        out('  ' + ' '.join(f'{k} {h(getattr(b, k))}' for k in j))
    for v in (b'Must home axis first', bytearray(b'x'), 'Must home axis first', None, 5):
        call('b.move_error', b.move_error, v)
    call('b.move_error', b.move_error)
    call('b.move_error', b.move_error, b'a', b'b')
    out(f'PyMove has __reduce_cython__ / __setstate_cython__: {hasattr(b, "__reduce_cython__")} / {hasattr(b, "__setstate_cython__")}')
    call('b.__reduce__', b.__reduce__)
    call('b.__reduce_ex__', b.__reduce_ex__, 2)
    call('PyMove', mymovie.PyMove, 1)
    call('PyMove', mymovie.PyMove, x=1)


@scenario
def pymove__calc_junction():
    da = toolhead_buffer()
    kin_limits(HOMED)
    extruder_buffers()
    th = Toolhead(da, (100., 100., 1., 0.), verbose=False)
    fresh = lambda newpos, speed=300.: name(th.move(newpos, speed), f'm{th.n}')
    p = fresh((110., 100., 1., 0.4))
    for newpos, ev2 in (((110., 110., 1., 0.8), 1e9), ((120., 110., 1., 1.2), 1e9), ((130., 110., 1., 1.6), 25.),
                        ((120., 110., 1., 2.0), 1e9), ((121., 111., 1., 2.0), 1e9), ((121., 111., 1., 3.0), 1e9),
                        ((130., 120., 2., 3.4), math.nan), ((131., 120., 2., 3.4), -1.)):
        m = fresh(newpos)
        before = (m.max_start_v2, m.max_smoothed_v2)
        call(f'{OBJECTS[id(m)]}.calc_junction', m.calc_junction, p, ev2)
        out(f'  max_start_v2 {h(before[0])} -> {h(m.max_start_v2)}, max_smoothed_v2 {h(before[1])} -> {h(m.max_smoothed_v2)}')
        p = m
    call('calc_junction', p.calc_junction, prev_move=p, extruder_v2_=4.)
    call('calc_junction', p.calc_junction, 1.0, 4.)
    call('calc_junction', p.calc_junction, p)


@scenario
def pymove__calc_junction_none():
    da = toolhead_buffer()
    kin_limits(HOMED)
    m = name(Toolhead(da, verbose=False).move((10., 0., 0., 0.), 100.), 'm')
    out('m.calc_junction(None, 1.0)')
    call('m.calc_junction', m.calc_junction, None, 1.)
    out(f'max_start_v2 {h(m.max_start_v2)}')


def path(th, extrude=True):
    # a print-like path: perimeter squares, an arc of short segments, travel with retract and
    # z-hop, extrude-only priming; all at the speeds a slicer emits
    e = th.commanded_pos[3]
    for layer in range(2):
        z = 0.2 + 0.2 * layer
        th.move((50., 50., z + 0.4, e), 30.)
        th.move((50., 50., z, e), 30.)
        if extrude:
            e += 0.8
            th.move((50., 50., z, e), 40.)
        for x, y in ((150., 50.), (150., 150.), (50., 150.), (50., 50.)):
            e += 3.3 if extrude else 0.
            th.move((x, y, z, e), 200.)
        for k in range(1, 25):
            a = k * math.pi / 24
            e += 0.05 if extrude else 0.
            th.move((100. + 30. * math.cos(a), 100. + 30. * math.sin(a), z, e), 120.)
        if extrude:
            e -= 0.8
            th.move((70., 100., z, e), 40.)
        th.move((70., 100., z + 0.4, e), 30.)
        th.move((200., 200., z + 0.4, e), 500.)


@scenario
def queue__lookahead():
    da = toolhead_buffer()
    kin_limits(HOMED)
    extruder_buffers()
    th = Toolhead(da, (50., 50., 0.6, 0.), verbose=False)
    path(th)
    th.flush()
    out(f'queue empty: {not th.queue}')


@scenario
def queue__no_extruder():
    da = toolhead_buffer()
    kin_limits(HOMED)
    th = Toolhead(da, (50., 50., 0.6, 0.), verbose=False)
    path(th, extrude=False)
    th.flush()


@scenario
def queue__layout():
    da = toolhead_buffer()
    kin_limits(HOMED)
    extruder_buffers()
    th = Toolhead(da, verbose=False)
    for newpos in ((10., 0., 0., 0.5), (10., 10., 0., 1.), (10., 10., 0., 2.)):
        th.move(newpos, 100.)
    count = call('Py_move_queue_flush_cal', mymovie.Py_move_queue_flush_cal, 3, 0)
    head = mymovie.Py_get_moveq_only_data_buffer()
    for i, (m, _) in enumerate(th.queue):
        vals, nxt = raw_move(head)
        out(f'{OBJECTS[id(m)]} at queue[{i}] (raw struct, offsets of chelper/trapq.c move_data_t_in_trapq):')
        for field, off, n in LAYOUT:
            out(f'  +0x{off:03x} {field} = {h(vals[field])}  getset {h(getattr(m, field))}')
        bytes_80 = bytes((ctypes.c_uint8 * 8).from_address(head + 0x80))
        out(f'  +0x080 bytes {bytes_80.hex()}')
        nxt_name = 'NULL' if nxt == 0 else OBJECTS[id(th.queue[i + 1][0])] if i + 1 < len(th.queue) else 'past the queue'
        out(f'  +0x100 next -> {nxt_name}')
        head = nxt
    out(f'flush_count {h(count)}')


@scenario
def queue__edges():
    da = toolhead_buffer()
    kin_limits(HOMED)
    extruder_buffers()
    th = Toolhead(da, verbose=False)
    for v in (0, 1, -1):
        call('Py_move_queue_flush_cal', mymovie.Py_move_queue_flush_cal, 0, v)
    for v in (0, -1, 5):
        call('Py_move_queue_del', mymovie.Py_move_queue_del, v)
    for k in (1, 2, 3):
        th.move((10. * k, 0., 0., 0.), 100.)
    head = mymovie.Py_get_moveq_only_data_buffer()
    end_x = lambda: h(raw_move(mymovie.Py_get_moveq_only_data_buffer())[0]['end_pos'][0])
    out(f'3 moves queued, head end x {end_x()}')
    for v in (0, 4, -1, 2**31, '1', None):
        call('Py_move_queue_del', mymovie.Py_move_queue_del, v)
        out(f'  head unchanged: {mymovie.Py_get_moveq_only_data_buffer() == head}')
    call('Py_move_queue_del', mymovie.Py_move_queue_del, 1.5)
    out(f'  head end x {end_x()}')
    first = mymovie.Py_get_moveq_only_data_buffer()
    second = raw_move(first)[1]
    for args, kwargs in (((2, 1), {}), ((2, 2.5), {}), ((), {'flush_count': 2, 'lazy': 0}), ((2,), {}),
                         ((2,), {'lazy': 0, 'flush_count': 2}), (('2', 0), {})):
        call('Py_move_queue_flush_cal', mymovie.Py_move_queue_flush_cal, *args, **kwargs)
    call('Py_move_queue_del', mymovie.Py_move_queue_del, 2)
    now = mymovie.Py_get_moveq_only_data_buffer()
    out(f'empty queue: data buffer is the former queue[0]: {now == first}, the former queue[1]: {now == second}')
    call('Py_get_moveq_only_data_buffer', mymovie.Py_get_moveq_only_data_buffer, 1)
    m = name(th.move((50., 0., 0., 0.), 100.), 'm')
    call('Py_move_queue_add', mymovie.Py_move_queue_add, m)
    head = mymovie.Py_get_moveq_only_data_buffer()
    vals, nxt = raw_move(head)
    out(f'  head end x {h(vals["end_pos"][0])}, head.next is head: {nxt == head}')
    out(f'  m after calc_junction against itself: max_start_v2 {h(m.max_start_v2)} max_smoothed_v2 {h(m.max_smoothed_v2)}')
    call('Py_move_queue_add', mymovie.Py_move_queue_add, 1.0)
    call('Py_move_queue_add', mymovie.Py_move_queue_add)


@scenario
def queue__data_buffer_never_used():
    toolhead_buffer()
    out('Py_get_moveq_only_data_buffer() on a queue that never held a move')
    mymovie.Py_get_moveq_only_data_buffer()
    out('returned')


@scenario
def queue__add_none():
    da = toolhead_buffer()
    kin_limits(HOMED)
    Toolhead(da, verbose=False).move((10., 0., 0., 0.), 100.)
    call('Py_move_queue_add', mymovie.Py_move_queue_add, None)
    out('returned')


def zmesh():
    # extras/bed_mesh.py ZMesh.__init__ (:822-889) and _sample_* (:1049-1052) with the bed_mesh
    # section of printer.cfg:357-369: mesh 5..345, probe_count 9, mesh_pps 2, so 25 x 25 points.
    # info_array[0] (the uuid, reactor.monotonic() in stock) is fixed here: no C++ reads it
    _info_array = [0.0] * (12 + 1)
    info = np.array(_info_array, dtype=np.float64)
    addr('zmesh_info', info.ctypes.data)
    info[1] = True
    info[4] = 0
    info[0] = 1234.5
    info[2:4] = [0., 0.]
    count = (9 - 1) * 2 + 9
    matrix = np.full(count * count, 0., dtype=np.float64)
    info[12] = addr('mesh_matrix', matrix.ctypes.data)
    dist = (345. - 5.) / (count - 1)
    info[5:11] = [5., count, dist, 5., count, dist]
    info[11] = 0.0
    rows = [[0.002 * x - 0.003 * y + 0.0001 * ((x * 7 + y * 3) % 11) for x in range(count)] for y in range(count)]
    info[4] = 1
    matrix[0:] = [item for row in rows for item in row]
    return info, matrix, dist


@scenario
def mesh__calc_z():
    info, matrix, dist = zmesh()
    f = mymovie.Py_zmesh_calc_c
    out(f'info = {h(info)}')
    pts = [(5., 5.), (345., 345.), (5. + dist, 5.), (5. + dist / 2, 5. + dist / 3), (100., 200.),
           (344.9, 5.1), (0., 0.), (400., 400.), (-1e9, 1e9), (1e300, -1e300), (math.nan, 100.),
           (100., math.nan), (math.inf, 100.), (-0.0, -0.0), (175., 175.)]
    for x, y in pts:
        call('Py_zmesh_calc_c', f, x, y, info.ctypes.data)
    info[2:4] = [1.5, -2.25]
    info[11] = 0.125
    for x, y in pts[:6]:
        call('Py_zmesh_calc_c', f, x, y, info.ctypes.data)
    info[1] = False
    call('Py_zmesh_calc_c', f, 100., 200., info.ctypes.data)
    info[1] = math.nan
    call('Py_zmesh_calc_c', f, 100., 200., info.ctypes.data)
    info[1], info[4] = True, 0
    call('Py_zmesh_calc_c', f, 100., 200., info.ctypes.data)
    info[4], info[11] = 1, -0.0
    info[1] = False
    call('Py_zmesh_calc_c', f, 100., 200., info.ctypes.data)
    call('Py_zmesh_calc_c', f, 100., 200., 0)
    call('Py_zmesh_calc_c', f, x=1., y=2., zmesh=0)
    call('Py_zmesh_calc_c', f, 1., 2.)
    call('Py_zmesh_calc_c', f, 1., 2., -1)
    call('Py_zmesh_calc_c', f, '1', 2., 0)


@scenario
def mesh__z_factor():
    # extras/bed_mesh.py:91-93 and :147-149 with fade_start 5, fade_end 50 (printer.cfg:363-364)
    _move_array = [0.0] * (9 + 4)
    move_array = np.array(_move_array, dtype=np.float64)
    move_array_addr_int = addr('move_array', move_array.ctypes.data)
    zs = (-1., 0., 4.999, 5., 5.000001, 27.5, 49.999, 50., 51., 1e300, math.nan, math.inf, -math.inf)
    # bed_mesh.py:103-107: fade disabled (defaults 1 and 0) keeps fade_dist 0. - 1.
    for fade, z_extra in (((5., 50., 50. - 5.), ()),
                          ((0x7FFFFFFF, 0x7FFFFFFF, 0. - 1.), (2147483647., 2147483646.))):
        move_array[9], move_array[10], move_array[11] = fade
        for z in zs + z_extra:
            call('Py_get_z_factor', mymovie.Py_get_z_factor, move_array_addr_int, z)
    call('Py_get_z_factor', mymovie.Py_get_z_factor, addr=move_array_addr_int, z_pos=10.)
    call('Py_get_z_factor', mymovie.Py_get_z_factor, move_array_addr_int)


def bed_mesh_move(splitter, move_array, th, last, newpos, speed):
    # extras/bed_mesh.py BedMesh.move (:245-284), mesh present
    factor = mymovie.Py_get_z_factor(move_array.ctypes.data, newpos[2])
    out(f'move {h(list(last))} -> {h(list(newpos))} speed {h(speed)}: factor {h(factor)}')
    move_array[0:4] = last
    move_array[4:8] = newpos
    move_array[8] = factor
    move_array[12] = speed
    splitter.build_move(move_array.ctypes.data)
    for _ in range(1000):
        splitter.split_for_loop(move_array.ctypes.data)
        out(f'  split_for_loop: move_array = {h(move_array)}')
        if move_array[4] == 0:
            out(f'  double_array[8:13] = {h(th.da[8:13])}')
            th.simple_move(move_array[0:4])
        elif move_array[4] == 7:
            break
        elif move_array[4] in (-1, -2):
            out('  bed_mesh raises gcode.error')
            break


@scenario
def mesh__split():
    da = toolhead_buffer()
    kin_limits(HOMED)
    extruder_buffers()
    info, matrix, dist = zmesh()
    _move_array = [0.0] * (9 + 4)
    move_array = np.array(_move_array, dtype=np.float64)
    addr('move_array', move_array.ctypes.data)
    move_array[9], move_array[10], move_array[11] = 5., 50., 45.
    splitter = call('PyMoveSplitter', mymovie.PyMoveSplitter, 0.01, 1.0)  # bed_mesh.py:113-115
    call('splitter.initialize', splitter.initialize, info.ctypes.data, 0.05)  # bed_mesh.py:202
    th = Toolhead(da, (10., 10., 0.2, 0.), verbose=False)
    last = [10., 10., 0.2, 0.]
    for newpos, speed in (([40., 25., 0.2, 1.], 150.), ([40.5, 25., 0.2, 1.02], 150.), ([40.5, 25., 0.2, 1.5], 40.),
                          ([40.5, 25., 3., 1.5], 30.), ([60., 300., 27.5, 1.5], 300.), ([60., 300., 27.5, 1.5], 300.)):
        bed_mesh_move(splitter, move_array, th, last, newpos, speed)
        last = list(newpos)
        out(f'  toolhead queue length {len(th.queue)}')
    th.flush()


@scenario
def mesh__split_api():
    da = toolhead_buffer()
    info, matrix, dist = zmesh()
    _move_array = [0.0] * (9 + 4)
    move_array = np.array(_move_array, dtype=np.float64)
    a = addr('move_array', move_array.ctypes.data)
    sp = call('PyMoveSplitter', mymovie.PyMoveSplitter, 0.01, 1.0)
    call('sp.initialize', sp.initialize, info.ctypes.data, 0.0)
    move_array[0:9] = [10., 10., 0.2, 0., 13., 14., 0.2, 1., 1.]
    move_array[12] = 100.
    call('sp.build_move_and_split', sp.build_move_and_split, a)
    out(f'  move_array = {h(move_array)}')
    out(f'  double_array = {h(da)}')
    for _ in range(8):
        call('sp.split', sp.split, a)
        out(f'  move_array = {h(move_array)}')
    call('sp.split_for_loop', sp.split_for_loop, a)
    out(f'  move_array = {h(move_array)}')
    call('Py_set_cur_move_addr', mymovie.Py_set_cur_move_addr, 0)
    move_array[0:9] = [10., 10., 0.2, 0., 13., 14., 0.2, 1., 1.]
    call('sp.build_move_and_split', sp.build_move_and_split, a)
    call('sp.split_for_loop', sp.split_for_loop, a)
    out(f'  double_array = {h(da)}')
    neg = call('PyMoveSplitter', mymovie.PyMoveSplitter, 0.01, -1.0)
    call('neg.initialize', neg.initialize, info.ctypes.data, 0.0)
    move_array[0:9] = [10., 10., 0.2, 0., 13., 14., 0.2, 1., 1.]
    call('neg.build_move', neg.build_move, a)
    call('neg.split_for_loop', neg.split_for_loop, a)
    out(f'  move_array = {h(move_array)}')
    flat = call('PyMoveSplitter', mymovie.PyMoveSplitter, 0.01, 1.0)
    call('flat.initialize', flat.initialize, info.ctypes.data, 0.0)
    move_array[0:9] = [10., 10., 0.2, 0., 10. + 1e-12, 10., 0.2, 0., 1.]
    call('flat.build_move', flat.build_move, a)
    call('flat.split', flat.split, a)
    out(f'  move_array = {h(move_array)}')
    move_array[0:9] = [10., 10., 0.2, 0., math.nan, 10., 0.2, 0., 1.]
    call('flat.build_move', flat.build_move, a)
    call('flat.split', flat.split, a)
    out(f'  move_array = {h(move_array)}')
    for args in ((), (0.01,), ('a', 1.), (1., 2., 3.)):
        call('PyMoveSplitter', mymovie.PyMoveSplitter, *args)
    call('PyMoveSplitter', mymovie.PyMoveSplitter, split_delta_z=0.5, move_check_distance=2.)
    call('sp.initialize', sp.initialize, -1, 0.)
    call('sp.initialize', sp.initialize, addr=0, fade_offset=1.)
    call('sp.build_move', sp.build_move, -1)
    out(f'PyMoveSplitter has __reduce_cython__ / __setstate_cython__: {hasattr(sp, "__reduce_cython__")} / {hasattr(sp, "__setstate_cython__")}')
    call('sp.__reduce__', sp.__reduce__)
    call('sp.__reduce_ex__', sp.__reduce_ex__, 2)


@scenario
def mesh__isclose():
    # build_move's axis_move test: an X difference of 1e-11 against a long Y move. Stock calls
    # isclose(d, 0, 1e-10, 0) (rel and abs swapped against bed_mesh's abs_tol=1e-10), so X counts
    # as moving and the split points carry an interpolated X
    toolhead_buffer()
    info, matrix, dist = zmesh()
    count = int(info[6])
    matrix[0:] = [0.1 * (k // count) for k in range(count * count)]
    _move_array = [0.0] * (9 + 4)
    move_array = np.array(_move_array, dtype=np.float64)
    a = addr('move_array', move_array.ctypes.data)
    sp = mymovie.PyMoveSplitter(0.01, 1.0)
    sp.initialize(info.ctypes.data, 0.)
    move_array[0:9] = [10., 10., 0.2, 0., 10. + 1e-11, 20., 0.2, 0., 1.]
    move_array[12] = 100.
    sp.build_move(a)
    for _ in range(20):
        sp.split_for_loop(a)
        out(f'split_for_loop: status {h(move_array[4])} x {h(move_array[0])} y {h(move_array[1])}')
        if move_array[4] != 0 or move_array[1] == 20.:
            break


@scenario
def mesh__null_mesh():
    _move_array = [0.0] * (9 + 4)
    move_array = np.array(_move_array, dtype=np.float64)
    a = addr('move_array', move_array.ctypes.data)
    sp = mymovie.PyMoveSplitter(0.01, 1.0)
    sp.initialize(0, 0.)  # bed_mesh.py:204, set_mesh(None)
    move_array[0:9] = [10., 10., 0.2, 0., 13., 14., 0.2, 1., 1.]
    out('build_move with no mesh registered')
    sp.build_move(a)
    out('returned')


@scenario
def estimated_print_time():
    # clocksync.py:15-17 builds this buffer and fills it (:34-37: [0] mcu_freq, [1:4] clock_est
    # = sample_time, clock, freq), but no stock code passes its address to Py_estimated_print_time;
    # clocksync.py:159-160 computes the same in Python
    _sync_array = [0.0] * 4
    sync_array = np.array(_sync_array, dtype=np.float64)
    a = addr('sync_array', sync_array.ctypes.data)
    sync_array[:] = [300000000., 1000.25, 123456789., 299999987.5]
    for t in (1000.25, 1000.5, 1234.567891, 0., -1e9, 1e12, math.nan, math.inf):
        call('Py_estimated_print_time', mymovie.Py_estimated_print_time, a, t)
    sync_array[0] = 0.
    call('Py_estimated_print_time', mymovie.Py_estimated_print_time, a, 1001.)
    call('Py_estimated_print_time', mymovie.Py_estimated_print_time, addr=a, eventtime=1001.)
    call('Py_estimated_print_time', mymovie.Py_estimated_print_time, a)


# ---- parent ----

def run_child(scenario_name):
    p = subprocess.run([sys.executable, '-u', '-B', __file__, '--child', scenario_name],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    addrs, lines = {}, []
    for line in p.stdout.decode('utf-8', 'backslashreplace').splitlines():
        if line.startswith('@addr '):
            _, label, value = line.split()
            addrs[value] = f'<{label}>'
        elif line.startswith('@cpu '):
            print(f'cpu\t{scenario_name}\t{line[5:]}', file=sys.stderr)
        else:
            lines.append(line)
    if addrs:
        sub = re.compile(r'(?<![0-9])(' + '|'.join(map(re.escape, addrs)) + r')(?![0-9])')
        lines = [sub.sub(lambda m: addrs[m.group(1)], line) for line in lines]
    print(f'== {scenario_name}')
    for line in lines:
        print(f'  {line}')
    for line in p.stderr.decode('utf-8', 'backslashreplace').splitlines():
        if not line.startswith('qemu: uncaught target signal'):  # the harness's echo of the signal below
            print(f'  stderr: {line}')
    rc = p.returncode
    print(f'  exit {rc}' if rc >= 0 else f'  killed by {signal.Signals(-rc).name}')


if sys.argv[1] == '--child':
    sys.path.insert(0, KLIPPY)
    libc = ctypes.CDLL(None)
    libc.setvbuf(ctypes.c_void_p.in_dll(libc, 'stdout'), None, 2, 0)  # _IONBF
    import mymodule.mymovie as mymovie  # toolhead.py:11
    import numpy as np                  # toolhead.py:12
    cpu = time.process_time()
    SCENARIOS[sys.argv[2]]()
    out(f'@cpu {time.process_time() - cpu:.6f}')
else:
    impl, rest = sys.argv[1], sys.argv[2:]
    if impl == 'ours':
        src, rest = rest[0], rest[1:]
        os.remove(STOCK)
        shutil.copy(src, f'{KLIPPY}/mymodule/' + ('mymovie.py' if src.endswith('.py') else os.path.basename(STOCK)))
    elif impl != 'stock':
        sys.exit(f'unknown implementation {impl!r}')
    for scenario_name in rest or SCENARIOS:
        run_child(scenario_name)
