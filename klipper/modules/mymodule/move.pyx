# cython: cdivision=True
# Motion core of the K2 Plus host: move construction, lookahead, bed mesh splitting, clock helpers
# Follows Klipper's toolhead.py, clocksync.py, kinematics/{extruder,corexy}.py, Copyright (C) 2016-2022  Kevin O'Connor <kevin@koconnor.net>
# Mirrors stock mymodule/mymovie.cpython-39.so of firmware 1.1.8.0 (the same file in 1.1.7.0 and
# 1.1.8.2), its bugs included (notes/mymovie.decode.md, notes/issues/mymovie.md). Built as
# C++ under the module name mymovie (klipper/toolchain/cython_build.sh), as stock was. Divisions follow C
# (cdivision), because stock's arithmetic is C++. 32-bit only, as the printer is.
# The mesh follows extras/bed_mesh.py, Copyright (C) 2018  Kevin O'Connor, 2018-2019 Eric Callahan <arksine.code@gmail.com>
# This file may be distributed under the terms of the GNU GPLv3 license.
from libc.errno cimport errno
from libc.math cimport fabs, floor, fmax, fmin, sqrt
from libc.stdio cimport fprintf, printf, puts, stderr
from libc.stdlib cimport calloc, exit
from libc.string cimport memset, strerror
from cython.operator cimport dereference as deref, preincrement as inc
from libcpp cimport bool as cbool
from posix.time cimport clock_gettime, timespec


# Declared without "except +": stock's C++ is called that way, and a throw ends the process.
cdef extern from "<vector>" namespace "std" nogil:
    cdef cppclass vector[T]:
        cppclass iterator:
            T& operator*()
            iterator operator+(size_t)
        cppclass reverse_iterator:
            T& operator*()
            reverse_iterator operator++()
            bint operator!=(reverse_iterator)
        iterator begin()
        reverse_iterator rbegin()
        reverse_iterator rend()
        T& operator[](size_t)
        T& back()
        void push_back(T&)
        size_t size()
        bint empty()
        void clear()
        iterator erase(iterator, iterator)

cdef extern from "<new>" nogil:
    void *operator_new "operator new"(size_t)
    void operator_delete "operator delete"(void *, size_t)

# The pow<double, int> template, out of line as in stock: with a constant 2.0 gcc would fold
# pow(x, 2) into x * x, which glibc's pow does not always equal.
cdef extern from "<cmath>" namespace "std" nogil:
    double std_pow "std::pow"(double, int)
    double std_abs "std::abs"(double)


cdef struct Move:
    double start_pos[4]
    double end_pos[4]
    double start_v
    double cruise_v
    double end_v
    double accel_t
    double cruise_t
    double decel_t
    double accel
    double junction_deviation
    cbool is_kinematic_move
    double axes_d[4]
    double move_d
    double axes_r[4]
    double min_move_t
    double max_start_v2
    double max_cruise_v2
    double delta_v2
    double max_smoothed_v2
    double smooth_delta_v2
    Move *next

cdef struct delayed_move_t:
    Move *move
    double start_v2
    double next_end_v2

cdef struct MoveSplitter:
    double split_delta_z
    double move_check_distance
    double *z_mesh
    double fade_offset
    double z_factor
    double total_move_length
    cbool traverse_complete
    double axis_move[4]
    double current_pos[4]
    double prev_pos[4]
    double next_pos[4]
    double distance_checked
    double z_offset


cdef double *cur_move_addr = NULL
cdef double *extruder_info = NULL
# x_min x_max y_min y_max z_min z_max max_z_velocity max_z_accel
cdef double kin_limits[8]
cdef vector[Move *] move_queue


cdef int set_extruder_info(size_t addr):
    global extruder_info
    extruder_info = <double *>addr
    if addr:
        printf("set_extruder_info addr %d  p_heater_info %f,max_e_velocity %f,max_e_accel %f,"
               "max_extrude_ratio %f,nozzle_diameter %f,max_e_dist %f,instant_corner_v %f\n",
               <unsigned int>addr, extruder_info[0], extruder_info[1], extruder_info[2],
               extruder_info[3], extruder_info[4], extruder_info[5], extruder_info[6])
    return 0


cdef int set_corexykin_info(double x_min, double x_max, double y_min, double y_max, double z_min,
                            double z_max, double max_z_velocity, double max_z_accel):
    kin_limits[0] = x_min
    kin_limits[1] = x_max
    kin_limits[2] = y_min
    kin_limits[3] = y_max
    kin_limits[4] = z_min
    kin_limits[5] = z_max
    kin_limits[6] = max_z_velocity
    kin_limits[7] = max_z_accel
    printf("!!!!!!!!!!!!!!!!!!!!set max_z_velocity %f,max_z_accel %f\n", max_z_velocity, max_z_accel)
    return 0


cdef double *li_get_cur_move_addr():
    return cur_move_addr


cdef int li_set_cur_move_addr(size_t addr):
    global cur_move_addr
    cur_move_addr = <double *>addr
    return 0


cdef int check_endstops(Move *m):
    cdef int i
    for i in range(3):
        if fabs(m.axes_d[i]) < 1e-18:
            continue
        if m.end_pos[i] < kin_limits[2 * i] or m.end_pos[i] > kin_limits[2 * i + 1]:
            if kin_limits[2 * i] > kin_limits[2 * i + 1]:
                return -2
            return -3
    return 0


cdef int kin_check_move(Move *m):
    cdef int r
    cdef double move_d, z_ratio, accel, half
    if not m.is_kinematic_move:
        return 0
    if (kin_limits[0] > m.end_pos[0] or kin_limits[1] < m.end_pos[0]
            or kin_limits[2] > m.end_pos[1] or kin_limits[3] < m.end_pos[1]):
        r = check_endstops(m)
        if r < 0:
            return r
    if m.axes_d[2] == 0.:
        return 0
    r = check_endstops(m)
    if r < 0:
        return r
    move_d = m.move_d
    z_ratio = move_d / std_abs(m.axes_d[2])
    accel = kin_limits[7]
    if not z_ratio > 1.:
        if move_d < .5:
            accel = fmin(z_ratio * accel, 200.)
    else:
        if move_d < 2.:
            half = move_d * .5
            z_ratio = fmax(1., (.25 + half * .5 * half) * z_ratio)
        accel = accel * z_ratio
    Move_limit_speed(m, z_ratio * kin_limits[6], accel)
    return 0


cdef int extruder_check_move(Move *m):
    cdef double axis_r = m.axes_r[3]
    cdef double inv_extrude_r
    if fabs(axis_r) < 1e-18 or extruder_info == NULL:
        return 0
    if (<int *><unsigned int>extruder_info[0])[0] == 0:  # 32-bit only: a wider address is cut
        return -4
    if (m.axes_d[0] != 0. or m.axes_d[1] != 0.) and not axis_r < 0.:
        if not extruder_info[3] < axis_r or m.axes_d[3] <= extruder_info[3] * extruder_info[4]:
            return 0
        puts("Overextrude")
        return -6
    if std_abs(m.axes_d[3]) > extruder_info[5]:
        puts("Extruder distance is too long")
        return -5
    inv_extrude_r = 1. / std_abs(axis_r)
    Move_limit_speed(m, inv_extrude_r * extruder_info[1], inv_extrude_r * extruder_info[2])
    return 0


cdef void Move_Move(Move *m):
    cdef double *buf = li_get_cur_move_addr()
    cdef double speed, max_velocity, velocity, inv_move_d, move_d
    cdef int i, r
    if buf == NULL:
        puts("Move::Move() failed to get data from python")
        exit(-1)
    memset(m, 0, sizeof(Move))
    for i in range(4):
        m.start_pos[i] = buf[4 + i]
        m.end_pos[i] = buf[8 + i]
    m.accel = buf[0]
    m.junction_deviation = buf[2]
    buf[13] = 0.
    speed = buf[12]
    max_velocity = buf[1]
    m.is_kinematic_move = True
    for i in range(4):
        m.axes_d[i] = m.end_pos[i] - m.start_pos[i]
    m.move_d = sqrt(std_pow(m.axes_d[0], 2) + std_pow(m.axes_d[1], 2) + std_pow(m.axes_d[2], 2))
    if m.move_d < .000000001:
        # Extrude only move
        for i in range(3):
            m.end_pos[i] = buf[4 + i]
        m.end_pos[3] = buf[11]
        move_d = fabs(m.axes_d[3])
        inv_move_d = 0. if move_d < 1e-18 else 1. / move_d
        m.accel = 99999999.9
        m.axes_d[0] = m.axes_d[1] = m.axes_d[2] = 0.
        m.move_d = move_d
        velocity = speed
        m.is_kinematic_move = False
        buf[13] = 1.
    else:
        velocity = fmin(speed, max_velocity)
        inv_move_d = 1. / m.move_d
    move_d = m.move_d
    if move_d == 0.:
        buf[13] = -1.
        return
    for i in range(4):
        m.axes_r[i] = m.axes_d[i] * inv_move_d
    m.min_move_t = move_d / velocity
    m.max_start_v2 = 0.
    m.max_cruise_v2 = std_pow(velocity, 2)
    m.delta_v2 = m.accel * (move_d + move_d)
    m.max_smoothed_v2 = 0.
    m.smooth_delta_v2 = buf[3] * (move_d + move_d)
    r = kin_check_move(m)
    if r >= 0:
        r = extruder_check_move(m)
    if r < 0:
        buf[13] = r
        return
    if buf[13] == 0.:
        for i in range(4):
            buf[4 + i] = buf[8 + i]
    elif buf[13] == 1.:
        buf[7] = buf[11]
    move_queue_add(m)


cdef void Move_limit_speed(Move *m, double speed, double accel):
    cdef double speed2 = std_pow(speed, 2)
    cdef double move_d = m.move_d
    if m.max_cruise_v2 > speed2:
        m.max_cruise_v2 = speed2
        m.min_move_t = move_d / speed
    m.accel = fmin(m.accel, accel)
    m.delta_v2 = (move_d + move_d) * m.accel
    m.smooth_delta_v2 = fmin(m.smooth_delta_v2, m.delta_v2)


cdef char *Move_move_error(Move *m, char *msg):
    return msg


cdef void Move_calc_junction(Move *m, Move *prev, double extruder_v2):
    cdef double junction_cos_theta, sin_theta_d2, R_jd, tan_theta_d2, max_start_v2
    if not m.is_kinematic_move or not prev.is_kinematic_move:
        return
    junction_cos_theta = (m.axes_r[1] * prev.axes_r[1] + m.axes_r[0] * prev.axes_r[0]
                          + m.axes_r[2] * prev.axes_r[2])
    if junction_cos_theta < -.999999:
        return
    junction_cos_theta = fmax(-junction_cos_theta, -.999999)
    sin_theta_d2 = sqrt((1. - junction_cos_theta) * .5)
    R_jd = sin_theta_d2 / (1. - sin_theta_d2)
    tan_theta_d2 = sin_theta_d2 / sqrt((junction_cos_theta + 1.) * .5)
    max_start_v2 = 1e16
    max_start_v2 = fmin(max_start_v2, R_jd * m.junction_deviation * m.accel)
    max_start_v2 = fmin(max_start_v2, R_jd * prev.junction_deviation * prev.accel)
    max_start_v2 = fmin(max_start_v2, m.move_d * .5 * tan_theta_d2 * m.accel)
    max_start_v2 = fmin(max_start_v2, prev.move_d * .5 * tan_theta_d2 * prev.accel)
    max_start_v2 = fmin(max_start_v2, extruder_v2)
    max_start_v2 = fmin(max_start_v2, m.max_cruise_v2)
    max_start_v2 = fmin(max_start_v2, prev.max_cruise_v2)
    max_start_v2 = fmin(max_start_v2, prev.max_start_v2 + prev.delta_v2)
    m.max_start_v2 = max_start_v2
    m.max_smoothed_v2 = fmin(max_start_v2, prev.max_smoothed_v2 + prev.smooth_delta_v2)


cdef int extruder_calc_junction(Move *prev, Move *m):
    cdef double diff_r
    if not prev.is_kinematic_move or not m.is_kinematic_move or extruder_info == NULL:
        return 0
    diff_r = m.axes_r[3] - prev.axes_r[3]
    if diff_r == 0.:
        Move_calc_junction(m, prev, m.max_cruise_v2)
    else:
        Move_calc_junction(m, prev, std_pow(extruder_info[6] / std_abs(diff_r), 2))
    return 0


cdef void Move_set_junction(Move *m, double start_v2, double cruise_v2, double end_v2):
    cdef double half_inv_accel = .5 / m.accel
    cdef double accel_d = (cruise_v2 - start_v2) * half_inv_accel
    cdef double decel_d = (cruise_v2 - end_v2) * half_inv_accel
    m.start_v = sqrt(start_v2)
    m.cruise_v = sqrt(cruise_v2)
    m.end_v = sqrt(end_v2)
    m.accel_t = accel_d / ((m.cruise_v + m.start_v) * .5)
    m.cruise_t = (m.move_d - accel_d - decel_d) / m.cruise_v
    m.decel_t = decel_d / ((m.end_v + m.cruise_v) * .5)


cdef int move_queue_add(Move *m):
    cdef int size
    if m == NULL:
        return -1
    size = move_queue.size()
    if size > 0:
        move_queue.back().next = m
    move_queue.push_back(m)
    if size != 0:
        extruder_calc_junction(move_queue[size - 1], m)
    return 0


cdef size_t get_moveq_only_data_buffer():
    return <size_t>deref(move_queue.begin())


cdef int move_queue_del(int count):
    if count != 0 and <size_t>count <= move_queue.size():
        move_queue.erase(move_queue.begin(), move_queue.begin() + count)
    return 0


cdef int move_queue_flush_cal(int flush_count, int lazy):
    # upstream MoveQueue.flush; delayed entries are allocated one by one and freed only when
    # the peak reaches them, as in stock (notes/issues/mymovie.md)
    cdef vector[delayed_move_t *] delayed
    cdef vector[delayed_move_t *].reverse_iterator it
    cdef delayed_move_t *entry
    cdef Move *move
    cdef cbool update_flush_count = lazy != 0
    cdef double next_end_v2 = 0., next_smoothed_v2 = 0., peak_cruise_v2 = 0.
    cdef double reachable_start_v2, start_v2, reachable_smoothed_v2, smoothed_v2, mc_v2, cruise_v2
    cdef int i
    for i in range(flush_count - 1, -1, -1):
        move = move_queue[i]
        reachable_start_v2 = next_end_v2 + move.delta_v2
        start_v2 = fmin(move.max_start_v2, reachable_start_v2)
        reachable_smoothed_v2 = move.smooth_delta_v2 + next_smoothed_v2
        smoothed_v2 = fmin(move.max_smoothed_v2, reachable_smoothed_v2)
        if not reachable_smoothed_v2 > smoothed_v2:
            entry = <delayed_move_t *>calloc(1, sizeof(delayed_move_t))
            if entry == NULL:
                printf("Failed to allocate memory for DelayedMove")
                exit(-1)
            entry.move = move
            entry.start_v2 = start_v2
            entry.next_end_v2 = next_end_v2
            delayed.push_back(entry)
        else:
            if move.smooth_delta_v2 + smoothed_v2 > next_smoothed_v2 or not delayed.empty():
                if update_flush_count and not fabs(peak_cruise_v2) < 1e-18:
                    flush_count = i
                    update_flush_count = False
                peak_cruise_v2 = fmin(move.max_cruise_v2, (reachable_smoothed_v2 + smoothed_v2) * .5)
                if delayed.size() != 0:
                    if not update_flush_count and i < flush_count:
                        mc_v2 = peak_cruise_v2
                        it = delayed.rbegin()
                        while it != delayed.rend():
                            entry = deref(it)
                            mc_v2 = fmin(mc_v2, entry.start_v2)
                            Move_set_junction(entry.move, fmin(entry.start_v2, mc_v2), mc_v2,
                                              fmin(entry.next_end_v2, mc_v2))
                            operator_delete(entry, sizeof(delayed_move_t))
                            inc(it)
                    delayed.clear()
            if not update_flush_count and i < flush_count:
                cruise_v2 = fmin((reachable_start_v2 + start_v2) * .5,
                                 fmin(move.max_cruise_v2, peak_cruise_v2))
                Move_set_junction(move, fmin(start_v2, cruise_v2), cruise_v2,
                                  fmin(next_end_v2, cruise_v2))
        next_end_v2 = start_v2
        next_smoothed_v2 = smoothed_v2
    if flush_count == 0:
        update_flush_count = True
    if update_flush_count:
        flush_count = 0
    return flush_count


cdef double lerp(double t, double v0, double v1):
    return t * v1 + (1. - t) * v0


cdef double get_x_coordinate(int index, double *mesh):
    return mesh[5] + <double>index * mesh[7]


cdef double get_y_coordinate(int index, double *mesh):
    return mesh[8] + <double>index * mesh[10]


cdef double constrain(double val, double max_val):
    return fmin(max_val, fmax(0., val))


cdef void get_linear_index(double coord, int axis, double *mesh, double *t, int *idx):
    cdef double mesh_min, mesh_cnt, mesh_dist
    cdef int i
    if axis == 0:
        mesh_min, mesh_cnt, mesh_dist = mesh[5], mesh[6], mesh[7]
    else:
        mesh_min, mesh_cnt, mesh_dist = mesh[8], mesh[9], mesh[10]
    i = <int>floor((coord - mesh_min) / mesh_dist)
    i = <int>constrain(<double>i, mesh_cnt - 2.)
    if axis == 0:
        t[0] = constrain((coord - get_x_coordinate(i, mesh)) / mesh_dist, 1.)
    else:
        t[0] = constrain((coord - get_y_coordinate(i, mesh)) / mesh_dist, 1.)
    idx[0] = i


cdef double calc_z(double *mesh, double x, double y):
    cdef double tx, ty, z0, z1
    cdef int xidx, yidx
    cdef double *tbl
    if mesh[1] == 0. or mesh[4] == 0.:
        return mesh[11] + 0.
    tbl = <double *><Py_ssize_t><int>mesh[12]  # 32-bit only: a wider address is cut
    get_linear_index(x + mesh[2], 0, mesh, &tx, &xidx)
    get_linear_index(y + mesh[3], 1, mesh, &ty, &yidx)
    z0 = lerp(tx, tbl[<int>(<double>xidx + <double>yidx * mesh[6])],
              tbl[<int>(<double>xidx + <double>yidx * mesh[6]) + 1])
    z1 = lerp(tx, tbl[<int>(<double>xidx + <double>(yidx + 1) * mesh[6])],
              tbl[<int>(<double>xidx + <double>(yidx + 1) * mesh[6]) + 1])
    return lerp(ty, z0, z1) + mesh[11]


cdef double zmesh_calc_c_for_external(double x, double y, size_t zmesh):
    if zmesh == 0:
        return 0.
    return calc_z(<double *>zmesh, x, y)


cdef double get_z_factor(size_t addr, double z_pos):
    cdef double *move_array = <double *>addr
    if z_pos >= move_array[10]:
        return 0.
    elif z_pos >= move_array[9]:
        return (move_array[10] - z_pos) / move_array[11]
    return 1.


cdef cbool isclose(double a, double b, double rel_tol, double abs_tol):
    return fabs(a - b) <= fmax(fmax(fabs(a), fabs(b)) * rel_tol, abs_tol)


cdef void MoveSplitter_MoveSplitter(MoveSplitter *s, double split_delta_z, double move_check_distance):
    puts("MoveSplitter::MoveSplitter")
    s.split_delta_z = split_delta_z
    s.move_check_distance = move_check_distance
    s.z_mesh = NULL
    s.fade_offset = 0.


cdef void MoveSplitter_initialize(MoveSplitter *s, size_t addr, double fade_offset):
    puts("MoveSplitter::initialize")
    s.fade_offset = fade_offset
    s.z_mesh = <double *>addr


cdef double MoveSplitter__calc_z_offset(MoveSplitter *s, double x, double y):
    cdef double z = calc_z(s.z_mesh, x, y)
    return s.fade_offset + (z - s.fade_offset) * s.z_factor


cdef void MoveSplitter_build_move(MoveSplitter *s, size_t addr):
    cdef double *move_array = <double *>addr
    cdef double axes_d[4]
    cdef int i
    for i in range(4):
        s.prev_pos[i] = move_array[i]
        s.next_pos[i] = move_array[4 + i]
        s.current_pos[i] = s.prev_pos[i]
    s.z_factor = move_array[8]
    s.z_offset = MoveSplitter__calc_z_offset(s, move_array[0], move_array[1])
    s.traverse_complete = False
    s.distance_checked = 0.
    for i in range(4):
        axes_d[i] = s.next_pos[i] - s.prev_pos[i]
    s.total_move_length = sqrt(axes_d[1] * axes_d[1] + axes_d[0] * axes_d[0] + axes_d[2] * axes_d[2])
    for i in range(4):
        s.axis_move[i] = not isclose(axes_d[i], 0., 1e-10, 0.)


cdef int MoveSplitter__set_next_move(MoveSplitter *s, double distance_from_prev):
    cdef double t = distance_from_prev / s.total_move_length
    cdef int i
    if t > 1. or t < 0.:
        return -1
    for i in range(4):
        if s.axis_move[i] != 0.:
            s.current_pos[i] = lerp(t, s.prev_pos[i], s.next_pos[i])
    return 0


cdef int MoveSplitter_split(MoveSplitter *s, size_t addr):
    cdef double *move_array = <double *>addr
    cdef double distance, next_z
    cdef int i, r
    move_array[4] = 0.
    if s.traverse_complete:
        move_array[4] = 7.
        return 7
    if s.axis_move[0] != 0. or s.axis_move[1] != 0.:
        while True:
            distance = s.distance_checked + s.move_check_distance
            if not distance < s.total_move_length:
                break
            s.distance_checked = distance
            r = MoveSplitter__set_next_move(s, distance)
            if r < 0:
                move_array[4] = r
                return r
            next_z = MoveSplitter__calc_z_offset(s, s.current_pos[0], s.current_pos[1])
            if not fabs(next_z - s.z_offset) < s.split_delta_z:
                s.z_offset = next_z
                for i in range(4):
                    move_array[i] = s.current_pos[i]
                move_array[2] = move_array[2] + s.z_offset
                move_array[4] = 0.
                return 0
    for i in range(4):
        s.current_pos[i] = s.next_pos[i]
    s.z_offset = MoveSplitter__calc_z_offset(s, s.current_pos[0], s.current_pos[1])
    s.current_pos[2] = s.current_pos[2] + s.z_offset
    s.traverse_complete = True
    for i in range(4):
        move_array[i] = s.current_pos[i]
    move_array[4] = 0.
    return 0


cdef void MoveSplitter_build_move_and_split(MoveSplitter *s, size_t addr):
    cdef double *move_array = <double *>addr
    cdef double *buf
    cdef int i
    MoveSplitter_build_move(s, addr)
    MoveSplitter_split(s, addr)
    if move_array[4] != 0.:
        return
    buf = li_get_cur_move_addr()
    if buf == NULL:
        puts("bed_mesh: move_addr is null")
        return
    for i in range(4):
        buf[8 + i] = move_array[i]
    buf[12] = move_array[12]


cdef int MoveSplitter_split_for_loop(MoveSplitter *s, size_t addr):
    cdef double *move_array = <double *>addr
    cdef double *buf
    cdef int i
    MoveSplitter_split(s, addr)
    if move_array[4] == 0.:
        buf = li_get_cur_move_addr()
        if buf == NULL:
            puts("bed_mesh: move_addr is null")
        else:
            for i in range(4):
                buf[8 + i] = move_array[i]
            buf[12] = move_array[12]
    return 0


cdef double estimated_print_time(size_t addr, double eventtime):
    cdef double *clock_est = <double *>addr
    cdef long long clock = <long long>(clock_est[2] + (eventtime - clock_est[1]) * clock_est[3])
    return <double>clock / clock_est[0]


cdef void report_errno(const char *where):
    fprintf(stderr, "%s: %s\n", where, strerror(errno))


cdef double get_monotonic():
    cdef timespec ts
    if clock_gettime(4, &ts):
        report_errno("clock_gettime")
        return 0.
    return <double>ts.tv_sec + <double>ts.tv_nsec * .000000001


cdef class PyMove:
    cdef Move *c_move

    def __cinit__(self):
        self.c_move = <Move *>operator_new(sizeof(Move))
        Move_Move(self.c_move)

    def __dealloc__(self):
        operator_delete(self.c_move, sizeof(Move))

    @property
    def start_pos(self):
        return self.c_move.start_pos

    @start_pos.setter
    def start_pos(self, value):
        cdef double[:] view
        cdef int i
        if len(value) != 4:
            raise ValueError("The value must be a 4-element list")
        view = <double[:4]>&self.c_move.start_pos[0]
        for i in range(4):
            view[i] = value[i]

    @property
    def end_pos(self):
        return self.c_move.end_pos

    @end_pos.setter
    def end_pos(self, value):
        cdef double[:] view
        cdef int i
        if len(value) != 4:
            raise ValueError("The value must be a 4-element list")
        view = <double[:4]>&self.c_move.end_pos[0]
        for i in range(4):
            view[i] = value[i]

    @property
    def axes_d(self):
        return self.c_move.axes_d

    @axes_d.setter
    def axes_d(self, value):
        cdef double[:] view
        cdef int i
        if len(value) != 4:
            raise ValueError("The value must be a 4-element list")
        view = <double[:4]>&self.c_move.axes_d[0]
        for i in range(4):
            view[i] = value[i]

    @property
    def axes_r(self):
        return self.c_move.axes_r

    @axes_r.setter
    def axes_r(self, value):
        cdef double[:] view
        cdef int i
        if len(value) != 4:
            raise ValueError("The value must be a 4-element list")
        view = <double[:4]>&self.c_move.axes_r[0]
        for i in range(4):
            view[i] = value[i]

    @property
    def start_v(self):
        return self.c_move.start_v

    @start_v.setter
    def start_v(self, double value):
        self.c_move.start_v = value

    @property
    def cruise_v(self):
        return self.c_move.cruise_v

    @cruise_v.setter
    def cruise_v(self, double value):
        self.c_move.cruise_v = value

    @property
    def end_v(self):
        return self.c_move.end_v

    @end_v.setter
    def end_v(self, double value):
        self.c_move.end_v = value

    @property
    def accel_t(self):
        return self.c_move.accel_t

    @accel_t.setter
    def accel_t(self, double value):
        self.c_move.accel_t = value

    @property
    def cruise_t(self):
        return self.c_move.cruise_t

    @cruise_t.setter
    def cruise_t(self, double value):
        self.c_move.cruise_t = value

    @property
    def decel_t(self):
        return self.c_move.decel_t

    @decel_t.setter
    def decel_t(self, double value):
        self.c_move.decel_t = value

    @property
    def accel(self):
        return self.c_move.accel

    @accel.setter
    def accel(self, double value):
        self.c_move.accel = value

    @property
    def junction_deviation(self):
        return self.c_move.junction_deviation

    @junction_deviation.setter
    def junction_deviation(self, double value):
        self.c_move.junction_deviation = value

    @property
    def is_kinematic_move(self):
        return <int>self.c_move.is_kinematic_move

    @is_kinematic_move.setter
    def is_kinematic_move(self, int value):
        self.c_move.is_kinematic_move = <cbool>value

    @property
    def move_d(self):
        return self.c_move.move_d

    @move_d.setter
    def move_d(self, double value):
        self.c_move.move_d = value

    @property
    def min_move_t(self):
        return self.c_move.min_move_t

    @min_move_t.setter
    def min_move_t(self, double value):
        self.c_move.min_move_t = value

    @property
    def max_start_v2(self):
        return self.c_move.max_start_v2

    @max_start_v2.setter
    def max_start_v2(self, double value):
        self.c_move.max_start_v2 = value

    @property
    def max_cruise_v2(self):
        return self.c_move.max_cruise_v2

    @max_cruise_v2.setter
    def max_cruise_v2(self, double value):
        self.c_move.max_cruise_v2 = value

    @property
    def delta_v2(self):
        return self.c_move.delta_v2

    @delta_v2.setter
    def delta_v2(self, double value):
        self.c_move.delta_v2 = value

    @property
    def max_smoothed_v2(self):
        return self.c_move.max_smoothed_v2

    @max_smoothed_v2.setter
    def max_smoothed_v2(self, double value):
        self.c_move.max_smoothed_v2 = value

    @property
    def smooth_delta_v2(self):
        return self.c_move.smooth_delta_v2

    @smooth_delta_v2.setter
    def smooth_delta_v2(self, double value):
        self.c_move.smooth_delta_v2 = value

    def limit_speed(self, double speed, double accel):
        Move_limit_speed(self.c_move, speed, accel)

    def calc_junction(self, PyMove prev_move, double extruder_v2_):
        Move_calc_junction(self.c_move, prev_move.c_move, extruder_v2_)

    def set_junction(self, double start_v2, double cruise_v2, double end_v2):
        Move_set_junction(self.c_move, start_v2, cruise_v2, end_v2)

    def move_error(self, char *msg):
        Move_move_error(self.c_move, msg)


cdef class PyMoveSplitter:
    cdef MoveSplitter *c_splitter

    def __cinit__(self, double split_delta_z, double move_check_distance):
        self.c_splitter = <MoveSplitter *>operator_new(sizeof(MoveSplitter))
        MoveSplitter_MoveSplitter(self.c_splitter, split_delta_z, move_check_distance)

    def __dealloc__(self):
        operator_delete(self.c_splitter, sizeof(MoveSplitter))

    def initialize(self, size_t addr, double fade_offset):
        MoveSplitter_initialize(self.c_splitter, addr, fade_offset)

    def build_move_and_split(self, size_t addr):
        MoveSplitter_build_move_and_split(self.c_splitter, addr)

    def build_move(self, size_t addr):
        MoveSplitter_build_move(self.c_splitter, addr)

    def split(self, size_t addr):
        MoveSplitter_split(self.c_splitter, addr)

    def split_for_loop(self, size_t addr):
        MoveSplitter_split_for_loop(self.c_splitter, addr)


cpdef Py_move_queue_flush_cal(int flush_count, int lazy):
    return move_queue_flush_cal(flush_count, lazy)


cpdef Py_move_queue_del(int count):
    return move_queue_del(count)


cpdef Py_move_queue_add(PyMove move):
    return move_queue_add(move.c_move)


cpdef Py_get_moveq_only_data_buffer():
    return get_moveq_only_data_buffer()


cpdef Py_set_corexykin_info(double x_min, double x_max, double y_min, double y_max, double z_min,
                            double z_max, double max_z_velocity, double max_z_accel):
    return set_corexykin_info(x_min, x_max, y_min, y_max, z_min, z_max, max_z_velocity, max_z_accel)


cpdef Py_set_extruder_info(size_t addr):
    return set_extruder_info(addr)


cpdef long long Py_fast_convert_to_int(double value):
    return <long long>value


cpdef Py_get_monotonic():
    return get_monotonic()


cpdef Py_estimated_print_time(size_t addr, double eventtime):
    return estimated_print_time(addr, eventtime)


cpdef Py_get_z_factor(size_t addr, double z_pos):
    return get_z_factor(addr, z_pos)


cpdef Py_zmesh_calc_c(double x, double y, size_t zmesh):
    return zmesh_calc_c_for_external(x, y, zmesh)


cpdef Py_set_cur_move_addr(size_t addr):
    return li_set_cur_move_addr(addr)
