#!/usr/bin/python3 -S
# mcu_util_485 - RS485 flasher for the K2 Plus motor, belt, RFID and CFS boards. Reimplements stock
# /usr/bin/mcu_util_485 of firmware 1.1.7.0; behaviour as decoded in
# notes/mcu_util_485.{surface,decode}.md.
# What it has of Klipper follows klippy/chelper/pollreactor.c, serialqueue.c and msgblock.c, Copyright (C) 2016-2021
# Kevin O'Connor <kevin@koconnor.net>
# SPDX-License-Identifier: GPL-3.0-or-later
import os, select, sys, termios, threading, time

USAGE = '''%s -- RS485 MCU fw update util

Usage: %s [options]

Options:
    -i --port          Input serial port, like /dev/ttyS1
    -f --force         Force update all MCU
    -b --baud          MCU baudrate
    -c --broadcast     Broadcast to all MCU
    -d --dir           Machine MCU binary firmware base dir
    -j --json          CFS update json file
    -q --quiet         Do not print debug info
    -v --verbose       Print debug info
    -h --help          Show this help
'''
LONG_OPTIONS = [('port', 1, 'i'), ('dir', 1, 'd'), ('baud', 1, 'b'), ('json', 1, 'j'), ('broadcast', 0, 'c'),
                ('force', 0, 'f'), ('quiet', 0, 'q'), ('verbose', 0, 'v'), ('help', 0, 'h')]
TYPE_NAMES = {0: 'unknown', 1: 'cfs', 2: 'motor', 3: 'belt', 4: 'rfid', 10: 'cfs_pro'}
MODE_NAMES = ['unknown', 'boot', 'app']
STATUS_NAMES = ['unknown', 'none', 'need', 'done', 'ok', 'fail']
PHASE_NAMES = ['unknown', 'get_salve_info', 'set_salve_addr', 'get_version', 'get_sector_size', 'erase_flash',
               'update_request', 'app_len', 'app_data', 'update_end', 'start_app', 'app_run', 'end', 'error',
               'timeout']
REPLY_NAMES = {0x20: 'DONE', 0xff: 'NONE', 0x21: 'FAIL', 0x1f: 'NACK', 0x75: 'ACK'}
STATUS_NONE, STATUS_NEED, STATUS_DONE, STATUS_OK, STATUS_FAIL = 1, 2, 3, 4, 5
VERSION_FILE = '/tmp/.485_mcu_version'
JSON_C_TO_STRING_PRETTY = 2
JSON_C = None
PR_NOW, PR_NEVER = 0.0, 9999999999999999.0

verbose = force = broadcast = 0
baud = 460800
port = fw_dir = json_path = json_obj = cfs_dir = filter_str = None


def log(fmt, *args):
    now = time.time_ns() // 1000
    tm = time.localtime(now // 1000000)
    sys.stdout.write('[%d-%02d-%02d %02d:%02d:%02d.%06d] ' % (tm.tm_year, tm.tm_mon, tm.tm_mday, tm.tm_hour,
                                                              tm.tm_min, tm.tm_sec, now % 1000000)
                     + c_format(fmt, args))


def c_format(fmt, args):
    """printf's %s of NULL is "(null)"."""
    return fmt % tuple('(null)' if a is None else a for a in args)


def getopt_long(argv, shortopts, longopts):
    """Stock's own glibc getopt_long: yields (option, optarg), '?' for an error glibc has reported."""
    import ctypes

    class Option(ctypes.Structure):
        _fields_ = [('name', ctypes.c_char_p), ('has_arg', ctypes.c_int), ('flag', ctypes.POINTER(ctypes.c_int)),
                    ('val', ctypes.c_int)]
    libc = ctypes.CDLL(None)
    libc.getopt_long.argtypes = [ctypes.c_int, ctypes.POINTER(ctypes.c_char_p), ctypes.c_char_p,
                                 ctypes.POINTER(Option), ctypes.POINTER(ctypes.c_int)]
    args = [os.fsencode(a) for a in argv]
    c_argv = (ctypes.c_char_p * (len(args) + 1))(*args)
    options = (Option * (len(longopts) + 1))(*(Option(n.encode(), a, None, ord(v)) for n, a, v in longopts))
    optarg = ctypes.c_char_p.in_dll(libc, 'optarg')
    index = ctypes.c_int()
    while True:
        opt = libc.getopt_long(len(args), c_argv, shortopts.encode(), options, ctypes.byref(index))
        if opt < 0:
            return
        yield chr(opt), None if optarg.value is None else os.fsdecode(optarg.value)


def atoi(s):
    s = s.lstrip(' \t\n\v\f\r')
    sign = -1 if s[:1] == '-' else 1
    s = s[1:] if s[:1] in '+-' else s
    digits = len(s) - len(s.lstrip('0123456789'))
    return max(-2 ** 31, min(2 ** 31 - 1, sign * int(s[:digits] or 0)))


def c_str(data):
    return bytes(data).split(b'\0', 1)[0].decode('latin-1')


def addr_of(buf, offset=0):
    import ctypes
    return ctypes.addressof((ctypes.c_char * len(buf)).from_buffer(buf)) + offset


def pointer(value):
    return '(nil)' if value is None else '0x%x' % value


def msgblock_485_crc8(data, length):
    crc = 0
    for b in data[:length]:
        crc ^= b
        for _ in range(8):
            crc = (crc << 1 ^ 0x07) & 0xff if crc & 0x80 else crc << 1 & 0xff
    return crc


def msgblock_485_check(sync, buf, buf_len):
    """The tool's own copy of the frame check (0x16374): frame length, 0 to wait, -n to discard n bytes.
    It waits only while fewer than len bytes are buffered, not len + 3 (mcu_util_485.decode.md)."""
    def dump():
        for i in range(buf_len):
            log('buf[%d] = 0x%x\n', i, buf[i])
    if buf_len < 6:
        if buf_len > 0:
            log('buf_len = 0x%x\n', buf_len)
            dump()
        return 0
    start = 0
    if not sync[0]:
        msglen = buf[2]
        if buf[0] != 0xf7:
            log('msghead = 0x%x, buf_len = 0x%x\n', buf[0], buf_len)
            dump()
        elif msglen < 3:
            log('msglen = 0x%x, buf_len = 0x%x\n', msglen, buf_len)
            dump()
            start = 1
        elif buf_len < msglen:
            log('buf_len = 0x%x, msglen = 0x%x\n', buf_len, msglen)
            dump()
            return 0
        else:
            msgcrc8, crc = buf[2 + msglen], msgblock_485_crc8(buf[2:], msglen)
            if msgcrc8 == crc:
                return msglen + 3
            log('crc = 0x%x, msgcrc8 = 0x%x, buf_len = 0x%x\n', crc, msgcrc8, buf_len)
            dump()
            start = 1
    found = buf.find(b'\xf7', start, buf_len)
    log('next_head = %s, head = %s, buf = %s\n', pointer(None if found < 0 else addr_of(buf, found)),
        pointer(addr_of(buf, start)), pointer(addr_of(buf)))
    dump()
    if found < 0:
        log('-buf_len = %d\n', -buf_len)
        sync[0] = 1
        return -buf_len
    sync[0] = 0
    log('-(next_head - buf) = %d\n', -found)
    return -found


class PollReactor:
    """Klipper's open pollreactor, as the tool links it: fd callbacks, timers, a 1 s poll cap."""

    def __init__(self, num_fds, num_timers, callback_data):
        self.fds, self.timers, self.data = [None] * num_fds, [None] * num_timers, callback_data
        self.must_exit = False

    def add_fd(self, pos, fd, callback, write_only):
        self.fds[pos] = (fd, callback, write_only)

    def add_timer(self, pos, callback):
        self.timers[pos] = [PR_NEVER, callback]

    def update_timer(self, pos, waketime):
        self.timers[pos][0] = waketime

    def do_exit(self):
        self.must_exit = True

    def is_exit(self):
        return self.must_exit

    def get_time(self):
        return time.clock_gettime(time.CLOCK_MONOTONIC)

    def run(self):
        poll = select.poll()
        for fd, _, write_only in self.fds:
            poll.register(fd, select.POLLHUP if write_only else select.POLLIN | select.POLLHUP)
        while not self.must_exit:
            eventtime = self.get_time()
            timeout = 1.0
            for timer in self.timers:
                if timer[0] <= eventtime:
                    timer[0] = timer[1](self.data, eventtime)
                timeout = min(timeout, max(0.0, timer[0] - eventtime))
            events = dict(poll.poll(timeout * 1000))
            for fd, callback, _ in self.fds:
                if events.get(fd):
                    callback(self.data, self.get_time())


class Serial485Queue:
    def __init__(self, serial_fd, serial_fd_type):
        self.serial_fd, self.serial_fd_type = serial_fd, serial_fd_type
        self.pipe_fds = os.pipe()
        self.input_buf, self.input_pos, self.need_sync = bytearray(4096), 0, [0]
        self.bytes_write = self.bytes_read = self.bytes_invalid = 0
        self.pending, self.receive, self.receive_waiting = None, None, False
        self.lock = threading.Lock()
        self.cond = threading.Condition(self.lock)


def fd_set_non_blocking(fd):
    os.set_blocking(fd, False)


def kick_bg_thread(sq):
    os.write(sq.pipe_fds[1], b'.')


def kick_event(sq, eventtime):
    os.read(sq.pipe_fds[0], 4096)
    sq.pr.update_timer(0, PR_NOW)


def command_event(sq, eventtime):
    with sq.lock:
        msg, sq.pending = sq.pending, None
        if msg is not None:
            buf = bytearray(b'\xf7') + msg + b'\0'
            buf[1 + len(msg)] = msgblock_485_crc8(buf[2:], buf[2])
            try:
                os.write(sq.serial_fd, buf)
            except OSError:
                log('write %d\n', -1)
            sq.bytes_write += len(buf)
    return PR_NEVER


def handle_message(sq, length):
    with sq.lock:
        sq.bytes_read += length
        sq.receive = bytes(sq.input_buf[:length])
        if sq.receive_waiting:
            sq.receive_waiting = False
            sq.cond.notify()


def input_event(sq, eventtime):
    try:
        data = os.read(sq.serial_fd, 4096 - sq.input_pos)
    except OSError as e:
        log('read %d, errno: %s\n', -1, os.strerror(e.errno))
        sq.pr.do_exit()
        return
    if not data:
        log('Got EOF when reading from device\n')
        sq.pr.do_exit()
        return
    sq.input_buf[sq.input_pos:sq.input_pos + len(data)] = data
    sq.input_pos += len(data)
    while True:
        length = msgblock_485_check(sq.need_sync, sq.input_buf, sq.input_pos)
        if not length:
            break
        if length > 0:
            handle_message(sq, length)
        else:
            with sq.lock:
                sq.bytes_invalid -= length
            length = -length
        sq.input_pos -= length
        if not sq.input_pos:
            sq.need_sync[0] = 0
        else:
            sq.input_buf[0:sq.input_pos] = sq.input_buf[length:length + sq.input_pos]


def background_thread(sq):
    sq.pr.run()
    with sq.lock:
        if sq.receive_waiting:
            sq.receive_waiting = False
            sq.cond.notify()


def serial_485_queue_alloc(serial_fd, serial_fd_type):
    sq = Serial485Queue(serial_fd, serial_fd_type)
    sq.pr = PollReactor(2, 1, sq)
    sq.pr.add_fd(0, serial_fd, input_event, serial_fd_type == 'f')
    sq.pr.add_fd(1, sq.pipe_fds[0], kick_event, 0)
    sq.pr.add_timer(0, command_event)
    fd_set_non_blocking(serial_fd)
    fd_set_non_blocking(sq.pipe_fds[0])
    fd_set_non_blocking(sq.pipe_fds[1])
    sq.tid = threading.Thread(target=background_thread, args=(sq,))
    sq.tid.start()
    return sq


def serial_485_queue_send(sq, msg):
    with sq.lock:
        sq.pending = bytes(msg)
    kick_bg_thread(sq)


def serial_485_queue_pull(sq):
    with sq.lock:
        while sq.receive is None:
            if sq.pr.is_exit():
                return None
            sq.receive_waiting = True
            sq.cond.wait()
        msg, sq.receive = sq.receive, None
        return msg


def serial_485_queue_exit(sq):
    sq.pr.do_exit()
    kick_bg_thread(sq)
    sq.tid.join()


def serial_485_queue_free(sq):
    if not sq.pr.is_exit():
        serial_485_queue_exit(sq)
        time.sleep(0.01)
        if sq.receive_waiting:
            sq.receive_waiting = False
            with sq.lock:
                sq.cond.notify()
    with sq.lock:
        sq.pending = None


class Device:
    """One discovered board. cur_raw and new_raw are stock's raw 26-byte version fields: copies and
    compares on them reach past the string's NUL, as stock's memcpy, memcmp and atoi do."""

    def __init__(self, frame):
        self.addr, self.type, self.mode, self.uniid = frame[1], frame[5], frame[6], bytes(frame[7:19])
        self.status = self.size = self.sector = 0
        self.fd = 0
        self.path = None
        self.cur_raw, self.new_raw = bytearray(26), bytearray(26)

    @property
    def cur_ver(self):
        return c_str(self.cur_raw)

    @property
    def new_ver(self):
        return c_str(self.new_raw)


class Ctx:
    def __init__(self):
        self.fd = self.phase = 0
        self.devices = []
        self.queue = None
        self.lock = threading.Lock()
        self.sem = threading.Semaphore(0)
        self.recv_ready = False


def dev_type_name(dev_type):
    return TYPE_NAMES.get(dev_type)


def mode_name(mode):
    return MODE_NAMES[mode] if mode < 3 else None


def status_name(status):
    return STATUS_NAMES[status] if status < 6 else None


def phase_name(phase):
    return PHASE_NAMES[phase] if phase < 15 else None


def uuid_str(dev):
    return ''.join('%02x ' % b for b in dev.uniid)[:35]


def walk(ctx):
    """Stock's list walk: the next node is taken before each step, so a node appended while the last one
    is processed is not visited."""
    i = 0
    while i < len(ctx.devices):
        last = i == len(ctx.devices) - 1
        yield ctx.devices[i]
        if last:
            return
        i += 1


def addr_valid(addr, top):
    return (addr - 1) & 0xff < top


def print_device(dev):
    log('\naddr: [%02x], dev: %s, mode: %s\n', dev.addr, dev_type_name(dev.type), mode_name(dev.mode))


def print_uuid(dev):
    log('uuid:\n')
    log('%s\n', ''.join('%02x ' % b for b in dev.uniid))


def slave_info_handler(ctx, frame):
    dev = Device(frame)
    if verbose:
        print_device(dev)
        print_uuid(dev)
    for d in ctx.devices:
        if dev.type == d.type and dev.uniid == d.uniid:
            log('duplicate uuid, skip!\n')
            return
    ctx.devices.append(dev)


def set_addr_handler(ctx, frame):
    for dev in ctx.devices:
        if dev.uniid == bytes(frame[7:19]):
            dev.addr = frame[1]
            print_device(dev)
            if verbose:
                print_uuid(dev)
            return


def online_check_handler(ctx, frame):
    dev = Device(frame)
    if verbose:
        print_device(dev)
        print_uuid(dev)
    ctx.devices.append(dev)


def boot_handler(ctx, frame):
    dev = next((d for d in ctx.devices if d.addr == frame[1]), None)
    if dev is None:
        return
    reply = frame[5]
    if ctx.phase == 3:
        dev.cur_raw[0:25] = frame[5:30]
        log('slave [%02x], fw.cur_ver: %s\n', dev.addr, dev.cur_ver)
    elif ctx.phase == 4:
        dev.sector = reply - 256 if reply > 127 else reply
    elif ctx.phase == 5:
        log('state: %s, get %s\n', phase_name(ctx.phase), REPLY_NAMES.get(reply))
    elif ctx.phase in (6, 7):
        if reply == 0x75:
            ctx.phase += 1
        else:
            log('get %s, state: %s\n', REPLY_NAMES.get(reply), phase_name(ctx.phase))
    elif ctx.phase == 8:
        if reply == 0x20:
            ctx.phase = 9
            if verbose:
                log('get app_data %s, next_state: %s\n', REPLY_NAMES.get(reply), phase_name(ctx.phase))
        elif reply != 0x75:
            log('get %s\n', REPLY_NAMES.get(reply))
    elif ctx.phase == 10:
        if reply != 0x75:
            log('get start_app %s\n', REPLY_NAMES.get(reply))
        else:
            ctx.phase = 0xb
            if verbose:
                log('get start_app %s, next state: %s\n', REPLY_NAMES.get(reply), phase_name(ctx.phase))
    else:
        log('invalid state!!!\n')


HANDLERS = [(0xa1, slave_info_handler), (0xa0, set_addr_handler), (0xa2, online_check_handler),
            (0xf0, boot_handler)]


def recv_thread(ctx):
    buf = bytearray(0x200)
    with ctx.lock:
        ctx.recv_ready = True
    while True:
        msg = serial_485_queue_pull(ctx.queue)
        if msg is None:
            break
        buf[0:len(msg)] = msg
        frame = bytes(buf)
        with ctx.lock:
            phase = ctx.phase
        for func, handler in HANDLERS:
            if frame[4] == func:
                handler(ctx, frame)
                if phase != 1:
                    ctx.sem.release()
    with ctx.lock:
        ctx.recv_ready = False


def get_time_us():
    return time.clock_gettime_ns(time.CLOCK_MONOTONIC_RAW) // 1000


def wait_ack(sem, timeout_ms):
    start = get_time_us()
    while True:
        if sem.acquire(blocking=False):
            return 1
        time.sleep(0.001)
        if get_time_us() - start > timeout_ms * 1000:
            return 0


def send_msg(ctx, addr, state, func, data, length, timeout_ms):
    msg = bytes([addr, length + 3 & 0xff, state, func]) + bytes(data[:length])
    serial_485_queue_send(ctx.queue, msg)
    acked = wait_ack(ctx.sem, timeout_ms)
    if not acked:
        log('send msg timeout\n')
    return int(not acked)


def count_devices(ctx, dev_type):
    return sum(1 for d in ctx.devices if d.type == dev_type)


def dir_check(path):
    if path is None:
        log('Dir path is null!\n')
        return 0
    try:
        os.scandir(path).close()
    except OSError:
        log('Fail to Open %s!\n', path)
        return 0
    return 1


def version_check(dev):
    if dev.cur_raw[4] == 0x5f and dev.cur_raw[8] == 0x5f:
        return 0
    log('invalid version: %s\n', dev.cur_ver)
    return 1


def versionsort(names):
    import ctypes, functools
    libc = ctypes.CDLL(None)
    libc.strverscmp.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
    return sorted(names, key=functools.cmp_to_key(lambda a, b: libc.strverscmp(os.fsencode(a), os.fsencode(b))))


def scan_fw_bin(dev):
    global filter_str
    if dev.type in (10, 1):
        path = cfs_dir
    else:
        path = c_format('%s/%s', (fw_dir, dev_type_name(dev.type)))
    found = 0
    if dir_check(path) and version_check(dev) == 0:
        filter_str = dev.cur_ver[:12]
        if verbose:
            log('filter: %s, scan path: %s\n', filter_str, path)
        names = versionsort(n for n in os.listdir(path) if n[:1] != '.' and n.startswith(filter_str))
        if len(names) == 1:
            dev.new_raw[0:25] = os.fsencode(names[0])[:25].ljust(25, b'\0')
            if verbose:
                log('fw.bin_ver: %s\n', dev.new_ver)
            found = 1
        else:
            log('we should keep only one firmware file for %s board!\n', filter_str)
            for i, name in enumerate(names):
                log('file list[%d]: %s\n', i, name)
    filter_str = None
    return found


def json_c():
    """Stock's own libjson-c, so that parsing and the version file's bytes are json-c's."""
    global JSON_C
    if JSON_C is None:
        import ctypes
        P, S = ctypes.c_void_p, ctypes.c_char_p
        JSON_C = ctypes.CDLL('libjson-c.so.5')
        for name, restype, argtypes in (
                ('json_object_from_file', P, [S]), ('json_object_object_get', P, [P, S]),
                ('json_object_array_length', ctypes.c_size_t, [P]), ('json_object_array_get_idx', P, [P, ctypes.c_size_t]),
                ('json_object_get_string', S, [P]), ('json_object_put', ctypes.c_int, [P]),
                ('json_object_new_object', P, []), ('json_object_new_array', P, []), ('json_object_new_string', P, [S]),
                ('json_object_object_add', ctypes.c_int, [P, S, P]), ('json_object_array_add', ctypes.c_int, [P, P]),
                ('json_object_to_file_ext', ctypes.c_int, [S, P, ctypes.c_int])):
            fn = getattr(JSON_C, name)
            fn.restype, fn.argtypes = restype, argtypes
    return JSON_C


def json_str(value):
    return None if value is None else value.decode('latin-1')


def need_update(dev):
    if dev.type not in (10, 1):
        return dev.cur_raw[18:25] != dev.new_raw[18:25]
    if len(dev.cur_ver) == 13 or dev.cur_raw[18:25] == b'000_000':
        return True
    path = cfs_dir + '/version.json'
    if not os.access(path, os.F_OK):
        return False
    jc = json_c()
    root = jc.json_object_from_file(os.fsencode(path))
    if not root:
        log('open json file failed!\n')
        return False
    cfss = jc.json_object_object_get(root, b'CFSs')
    for i in range(jc.json_object_array_length(cfss)):
        entry = jc.json_object_array_get_idx(cfss, i)
        boot, app = jc.json_object_object_get(entry, b'boot_ver'), jc.json_object_object_get(entry, b'app_ver')
        if jc.json_object_get_string(boot) is not None and jc.json_object_get_string(app) is not None \
                and dev.cur_ver[:12] == json_str(jc.json_object_get_string(boot))[:12]:
            app_ver = json_str(jc.json_object_get_string(app))
            cur = atoi(c_str(dev.cur_raw[18:])) * 1000 + atoi(c_str(dev.cur_raw[22:]))
            req = atoi(app_ver[5:]) * 1000 + atoi(app_ver[9:])
            log('cur_ver[%d] - %s\n', cur, dev.cur_ver)
            log('req_ver[%d] - %s\n', req, app_ver)
            if cur < req:
                jc.json_object_put(root)
                return True
    jc.json_object_put(root)
    return False


def find_json_fw(dev):
    uuid = uuid_str(dev)
    jc = json_c()
    cfss = jc.json_object_object_get(json_obj, b'CFSs') if dev.type in (10, 1) else None
    for i in range(jc.json_object_array_length(cfss) if cfss else 0):
        entry = jc.json_object_array_get_idx(cfss, i)
        entry_uuid, fw = jc.json_object_object_get(entry, b'uuid'), jc.json_object_object_get(entry, b'fw')
        if jc.json_object_get_string(entry_uuid) is not None and jc.json_object_get_string(fw) is not None \
                and json_str(jc.json_object_get_string(entry_uuid))[:35] == uuid:
            fw = json_str(jc.json_object_get_string(fw))
            dev.path = fw
            try:
                dev.fd = os.open(fw, os.O_RDONLY)
            except OSError:
                dev.fd = -1
                log('open file %s failed!\n', fw)
                dev.status = STATUS_NONE
                dev.path = None
                return 0
            dev.size = os.lseek(dev.fd, 0, os.SEEK_END)
            os.lseek(dev.fd, 0, os.SEEK_SET)
            dev.status = STATUS_NEED
            name = fw.rstrip('/').rsplit('/', 1)[-1] or '/'
            if len(name) > 25:
                dev.new_raw[0:25] = os.fsencode(name)[:25]
            return 1
    return 0


def select_fw(ctx):
    for dev in walk(ctx):
        if dev.mode != 1 or not addr_valid(dev.addr, 0xef):
            continue
        if json_obj is not None and find_json_fw(dev):
            continue
        if json_obj is None and scan_fw_bin(dev):
            if dev.type in (10, 1):
                dev.path = '%s/%s.bin' % (cfs_dir, dev.new_ver)
            else:
                dev.path = c_format('%s/%s/%s.bin', (fw_dir, dev_type_name(dev.type), dev.new_ver))
            if verbose:
                log('fw bin path: %s\n', dev.path)
            if not force and not need_update(dev):
                dev.fd, dev.status = -1, STATUS_NONE
            else:
                try:
                    dev.fd = os.open(dev.path, os.O_RDONLY)
                    dev.size = os.lseek(dev.fd, 0, os.SEEK_END)
                    os.lseek(dev.fd, 0, os.SEEK_SET)
                    dev.status = STATUS_NEED
                except OSError:
                    dev.fd = -1
                    log('open file %s failed!\n', dev.path)
                    dev.status = STATUS_NONE
        else:
            dev.path, dev.fd, dev.status = None, -1, STATUS_NONE
        log('slave [%02x], force: %d, update: %s\n', dev.addr, force, status_name(dev.status))


def save_version_file(ctx):
    jc = json_c()
    root = jc.json_object_new_object()
    if not root:
        log('json_object_new_object root failed!\n')
        return
    for key, types in (('Motors', (2,)), ('Belts', (3,)), ('RFIDs', (4,)), ('CFSs', (10, 1))):
        array = jc.json_object_new_array()
        jc.json_object_object_add(root, key.encode(), array)
        for dev in walk(ctx):
            if dev.type in types and dev.mode == 1 and addr_valid(dev.addr, 0xef):
                entry = jc.json_object_new_object()
                for name, value in (('uuid', uuid_str(dev)), ('version', dev.cur_ver),
                                    ('update', status_name(dev.status)), ('addr', '%02x' % dev.addr)):
                    jc.json_object_object_add(entry, name.encode(), jc.json_object_new_string(value.encode('latin-1')))
                jc.json_object_array_add(array, entry)
    if jc.json_object_to_file_ext(VERSION_FILE.encode(), root, JSON_C_TO_STRING_PRETTY):
        log('save file %s failed!\n', VERSION_FILE)
    jc.json_object_put(root)


def free_devices(ctx):
    for dev in walk(ctx):
        if dev.fd >= 0:
            try:
                os.close(dev.fd)
            except OSError:
                pass


def update_thread(ctx):
    data = bytearray(0xff)
    next_addr = {'cfs': 0x01, 'rfid': 0x11, 'belt': 0x23, 'motor': 0x85}
    recv = threading.Thread(target=recv_thread, args=(ctx,))
    recv.start()
    while True:
        time.sleep(0.005)
        if ctx.recv_ready:
            break
    if not broadcast:
        ctx.phase = 1
        for name, addr, dev_types, found_all, label in (
                ('MOTOR', 0xfd, (2,), 4, 'motors'), ('BELT', 0xfc, (3,), 2, 'belts')):
            for _ in range(3):
                data[0] = data[1] = addr
                log('send ADDR_%s\n', name)
                send_msg(ctx, addr, 0, 0xa1, data, 2, 1000)
                time.sleep(1)
                if count_devices(ctx, dev_types[0]) == found_all:
                    log('found all %s\n', label)
                    break
        data[0] = data[1] = 0xfb
        log('send ADDR_RFID\n')
        send_msg(ctx, 0xfb, 0, 0xa1, data, 2, 1000)
        time.sleep(0.5)
        for _ in range(3):
            data[0] = data[1] = 0xfe
            log('send ADDR_CFS\n')
            send_msg(ctx, 0xfe, 0, 0xa1, data, 2, 1000)
            time.sleep(1)
            if count_devices(ctx, 1) + count_devices(ctx, 10) == 4:
                log('found all CFS\n')
                break
        ctx.phase = 2
        for dev in walk(ctx):
            if dev.type in (10, 1):
                tries, bc, key = 2, 0xfe, 'cfs'
            elif dev.type == 2 and dev.addr == 0xfd:
                tries, bc, key = 1, 0xfd, 'motor'
            elif dev.type == 3 and dev.addr == 0xfc:
                tries, bc, key = 1, 0xfc, 'belt'
            elif dev.type == 4:
                tries, bc, key = 1, 0xfb, 'rfid'
            else:
                if dev.type not in (2, 3):
                    dev.addr = 0
                continue
            addr = next_addr[key]
            data[0], data[1:13] = addr, dev.uniid
            while send_msg(ctx, bc, 0, 0xa0, data, 13, 1500):
                # stock passes no value for the second %d: it prints a stale stack word (programs/flash_tools.md)
                if tries == 1:
                    log('set slave address [%02x] failed\n', addr)
                else:
                    log('set slave address [%02x] failed, retry remain:%d\n', addr, 0)
                dev.addr = 0
                if tries == 1:
                    break
                tries = 1
            else:
                log('set slave address [%02x] success!\n', addr)
                next_addr[key] = addr + 1 & 0xff
        for phase, sub, what, wanted in ((3, 0, 'get version from', None), (4, 3, 'get sector size from', None),
                                         (5, 6, 'erase private flash sector', (1, 10))):
            ctx.phase = phase
            for dev in walk(ctx):
                if (wanted is None or dev.type in wanted) and addr_valid(dev.addr, 0xf0):
                    data[0] = sub
                    for i in range(3):
                        if not send_msg(ctx, dev.addr, 0, 0xf0, data, 1, 500):
                            break
                        log('%s slave [%02x] failed, %d, retry...\n', what, dev.addr, i)
        select_fw(ctx)
        for dev in walk(ctx):
            if dev.status != STATUS_NEED:
                continue
            start = get_time_us()
            log('slave [%02x] old version: %s, will update: %s\n', dev.addr, dev.cur_ver, dev.new_ver)
            data[0] = 1
            ctx.phase = 6
            for i in range(3):
                if not send_msg(ctx, dev.addr, 0, 0xf0, data, 1, 500):
                    break
                log('request update for slave [%02x] failed, %d, retry...\n', dev.addr, i)
            data[0:4] = (dev.size & 0xffffffff).to_bytes(4, 'little')
            for i in range(3):
                if not send_msg(ctx, dev.addr, 0, 0xf0, data, 4, 500):
                    break
                log('send fw len to slave [%02x] failed, %d, retry...\n', dev.addr, i)
            if dev.sector < 1:
                if dev.sector == 0:
                    log('invalid sector size!\n')
                    continue
                length = dev.sector * 0xfc & 0xff
            else:
                length = 0
            aborted = False
            while True:
                block = os.read(dev.fd, length)
                if not block:
                    break
                for i in range(3):
                    if not send_msg(ctx, dev.addr, 0, 0xf0, block, len(block), 500):
                        break
                    log('send fw data to slave [%02x] failed, %d, retry...\n', dev.addr, i)
                else:
                    aborted = True
                    break
            if not aborted and verbose:
                log('read done\n')
            if ctx.phase == 9:
                if verbose:
                    log('addr [%02x] dev [%s], update end, wait to startup app\n', dev.addr, dev_type_name(dev.type))
            else:
                dev.status = STATUS_FAIL
                log('update fw bin fail!\n')
            log('update cost time: %d ms\n', (get_time_us() - start) // 1000)
        for dev in walk(ctx):
            if not addr_valid(dev.addr, 0xf0) or dev.status == STATUS_FAIL:
                continue
            ctx.phase = 10
            data[0] = 2
            for i in range(3):
                if not send_msg(ctx, dev.addr, 0, 0xf0, data, 1, 500):
                    break
                log('startup slave [%02x] failed, %d, retry...\n', dev.addr, i)
            if ctx.phase == 0xb:
                if dev.status == STATUS_NEED:
                    dev.status = STATUS_OK
                    dev.cur_raw[0:len(dev.new_ver)] = dev.new_raw[0:len(dev.new_ver)]
                else:
                    dev.status = STATUS_DONE
                log('addr [%02x] dev [%s], update: %s\n', dev.addr, dev_type_name(dev.type), status_name(dev.status))
            else:
                dev.status = STATUS_FAIL
                log('startup app failed!\n')
        save_version_file(ctx)
        free_devices(ctx)
    else:
        data[0] = 0
        send_msg(ctx, 0xff, 0, 0x0b, data, 1, 100)
        time.sleep(1)
    serial_485_queue_free(ctx.queue)
    ctx.queue = None
    recv.join()


def usage(name):
    name = name[name.rfind('/') + 1:]
    sys.stdout.write(USAGE % (name, name))


def parse_args(argv):
    global verbose, force, broadcast, baud, port, fw_dir, json_path
    help_seen = False
    for opt, arg in getopt_long(argv, 'qvhcfb:d:i:j:', LONG_OPTIONS):
        if opt == 'b':
            baud = atoi(arg)
        elif opt == 'c':
            broadcast = 1
        elif opt == 'd':
            fw_dir = arg
        elif opt == 'f':
            force = 1
        elif opt == 'h':
            help_seen = True
        elif opt == 'i':
            port = arg
        elif opt == 'j':
            json_path = arg
        elif opt == 'q':
            verbose -= 1
        elif opt == 'v':
            verbose += 1
        else:
            print('Unknown parameter.')
            sys.exit(1)
    if help_seen:
        usage(argv[0])
        sys.exit(0)


def posix_dirname(path):
    path = path.rstrip('/')
    if not path:
        return '/'
    if '/' not in path:
        return '.'
    return path.rsplit('/', 1)[0].rstrip('/') or '/'


def baud_speed(rate):
    if rate == 115200:
        return termios.B115200
    if rate > 115200:
        return {460800: termios.B460800, 1000000: termios.B1000000}.get(rate, termios.B230400)
    return termios.B9600 if rate == 9600 else termios.B230400


def main(argv):
    global cfs_dir, json_obj
    sys.stdout.reconfigure(encoding='latin-1', errors='surrogateescape')
    parse_args(argv)
    ctx = Ctx()
    ret = -1
    if port is None:
        ctx.fd = -1
    else:
        try:
            ctx.fd = os.open(port, os.O_RDWR)
        except OSError:
            ctx.fd = -1
            log('Fail to Open %s device\n', port)
    if ctx.fd >= 0:
        speed = baud_speed(baud)
        try:
            attr = termios.tcgetattr(ctx.fd)
        except termios.error:
            log('tcgetattr error!\n')
            attr = [0, 0, 0, 0, 0, 0, [b'\0'] * 32]
        attr[6][termios.VTIME] = attr[6][termios.VMIN] = 0
        attr[2] = attr[2] & 0xfffffd8f | termios.CS8
        attr[3] &= 0xffffffe4
        attr[0] &= 0xffffea2f
        attr[1] &= 0xfffffe32
        attr[4] = attr[5] = speed
        try:
            termios.tcsetattr(ctx.fd, termios.TCSANOW, attr)
        except termios.error:
            log('tcsetattr error!\n')
        termios.tcflush(ctx.fd, termios.TCIOFLUSH)
        if dir_check(fw_dir):
            cfs_dir = posix_dirname(fw_dir) + '/cfs'
            if dir_check(cfs_dir):
                ready = json_path is None
                if not ready:
                    jc = json_c()
                    json_obj = jc.json_object_from_file(os.fsencode(json_path))
                    if not json_obj:
                        log('open json file failed!\n')
                    elif not jc.json_object_object_get(json_obj, b'CFSs'):
                        log('find json object CFSs failed!\n')
                    else:
                        ready = True
                if ready:
                    ctx.queue = serial_485_queue_alloc(ctx.fd, '4')
                    worker = threading.Thread(target=update_thread, args=(ctx,))
                    worker.start()
                    worker.join()
                    ret = 0
    if ctx.fd >= 0:
        os.close(ctx.fd)
    try:
        os.close(0)
    except OSError:
        pass
    if json_obj:
        json_c().json_object_put(json_obj)
    if ctx.queue is not None:
        serial_485_queue_free(ctx.queue)
    return ret


if __name__ == '__main__':
    sys.exit(main(sys.argv))
