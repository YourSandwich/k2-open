#!/usr/bin/python3 -S
# mcu_util - UART bootloader flasher for the K2 Plus MCUs. Reimplements stock /usr/bin/mcu_util of
# firmware 1.1.7.0; behaviour as decoded in notes/mcu_util.{surface,decode}.md.
# SPDX-License-Identifier: GPL-3.0-or-later
import os, select, sys, termios, threading, time

USAGE = '''%s -- MCU fw update util

Usage: %s [options]

Options:
    -i --port          Input serial port, like /dev/ttyS1
    -f --file          MCU binary firmware
    -c --handshake     Handshake with mcu only
    -g --get-version   Get mcu hw/fw version only, need handshake first!
    -t --enter-transparent  Enter transparent mode
    -e --exit-transparent   Exit transparent mode
    -u --update        Switch to update fw workflow, auto startup when success
    -n --no-startup    Not auto startup when success
    -s --startup       Startup only, need handshake first!
    -d --delay         Delay in microseconds between bytes
    -q --quiet         Do not print debug info
    -v --verbose       Print debug info
    -h --help          Show this help
'''
LONG_OPTIONS = [('port', 1, 'i'), ('file', 1, 'f'), ('handshake', 0, 'c'), ('get-version', 0, 'g'),
                ('enter-transparent', 0, 't'), ('exit-transparent', 0, 'e'), ('update', 0, 'u'),
                ('no-startup', 0, 'n'), ('startup', 0, 's'), ('ignore-hw-ver', 0, 'H'), ('ignore-fw-ver', 0, 'F'),
                ('delay', 1, 'd'), ('quiet', 0, 'q'), ('verbose', 0, 'v'), ('help', 0, 'h')]
SEND = 'usart_send_Process'
REC = 'usart_rec_Process'
BUF_SIZE = 0x4400

verbose = delay = handshake = enter_transparent = exit_transparent = get_version = no_startup = 0
update = startup = 0
port = file = None


class Ctx:
    def __init__(self):
        self.fd = self.file_fd = self.size = 0
        self.sector = self.retry = self.data_retry = self.err_cnt = self.timeouts = self.state = 0
        self.lock = threading.Lock()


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


def check_sum(buf, length):
    return ~sum(buf[:length]) & 0xff


def usage(name):
    name = name[name.rfind('/') + 1:]
    sys.stdout.write(USAGE % (name, name))


def parse_args(argv):
    global verbose, delay, handshake, enter_transparent, exit_transparent, get_version, no_startup
    global port, file, update, startup
    help_seen = False
    for opt, arg in getopt_long(argv, 'cgtequvsnhi:f:HFd:', LONG_OPTIONS):
        if opt == 'h':
            help_seen = True
        elif opt == 'd':
            delay = atoi(arg)
        elif opt == 'c':
            handshake = 1
        elif opt == 'f':
            file = arg
        elif opt == 'e':
            exit_transparent = 1
        elif opt == 'g':
            get_version = 1
        elif opt == 's':
            startup = 1
        elif opt == 'n':
            no_startup = 1
        elif opt == 'i':
            port = arg
        elif opt == 'q':
            verbose -= 1
        elif opt == 'u':
            update = 1
        elif opt == 't':
            enter_transparent = 1
        elif opt == 'v':
            verbose += 1
        elif opt not in 'HF':
            print('Unknown parameter.')
            sys.exit(1)
    if help_seen:
        usage(argv[0])
        sys.exit(0)


def read_chk(fd, length):
    if length > BUF_SIZE:
        sys.stderr.write('*** buffer overflow detected ***: %s terminated\n' % sys.argv[0])
        os.abort()
    return os.read(fd, length)


def usart_send_Process(ctx, result):
    buf = bytearray(BUF_SIZE)
    # Stock tests a register it never set before the first write: a thread address, which fails the
    # write under qemu and is inferred negative (skipped) on the printer; nothing is sent (mcu_util.decode.md).
    length = 0
    while True:
        with ctx.lock:
            state = ctx.state
            retry = ctx.retry
        next_state = None
        if state == 1:
            length, next_state = 1, 2
            buf[0] = 0x75
        elif state == 3:
            buf[0:2] = b'\x04\xfb'
            if verbose > 0:
                print('%s: %s' % (SEND, 'enter_transparent'))
            length, next_state = 2, 4
        elif state == 5:
            buf[0:2] = b'\x05\xfa'
            if verbose > 0:
                print('%s: %s' % (SEND, 'exit_transparent'))
            length, next_state = 2, 6
        elif state == 7:
            buf[0:2] = b'\x00\xff'
            if verbose > 0:
                print('%s: %s' % (SEND, 'get_version'))
            length, next_state = 2, 8
        elif state == 9:
            buf[0:2] = b'\x03\xfc'
            if verbose > 0:
                print('%s: %s' % (SEND, 'get_sector_size'))
            length, next_state = 2, 10
        elif state == 0xb:
            buf[0:2] = b'\x01\xfe'
            if retry:
                os.lseek(ctx.file_fd, 0, os.SEEK_SET)
                print('%s: retry update, so lseek fw bin' % SEND)
            if verbose > 0:
                print('%s: %s' % (SEND, 'update_request'))
            retry, length, next_state = 0, 2, 0xc
        elif state == 0xd:
            buf[0:4] = (ctx.size & 0xffffffff).to_bytes(4, 'little')
            buf[4] = check_sum(buf, 4)
            if verbose > 0:
                print('%s: %s' % (SEND, 'app_len'))
            length, next_state = 5, 0xe
        elif state == 0xf:
            sector = ctx.sector - 256 if ctx.sector > 127 else ctx.sector
            if sector == 0:
                print('invalid sector size!')
            data = read_chk(ctx.file_fd, sector << 10 if sector > 0 else -4 * sector)
            if not data:
                if verbose > 0:
                    print('%s: wait for mcu update done' % SEND)
            else:
                buf[0:len(data)] = data
                buf[len(data)] = check_sum(data, len(data))
                length = len(data) + 1
            next_state = 0x10
        elif state == 0x11:
            buf[0:2] = b'\x02\xfd'
            length, next_state = 2, 0x12
        elif state in (0x13, 0x14, 0x15, 0x16):
            result[0] = {0x13: 0, 0x14: 0, 0x15: 2, 0x16: 1}[state]
            return
        if next_state is not None:
            with ctx.lock:
                ctx.state = next_state
                ctx.retry = retry
        if length > 0:
            if delay < 1:
                os.write(ctx.fd, buf[:length])
            else:
                for i in range(length):
                    os.write(ctx.fd, buf[i:i + 1])
                    if i + 1 < length:
                        time.sleep(delay / 1e6)
            length = 0
        time.sleep(0.1)


def usart_rec_Process(ctx, result):
    buf = bytearray(0x400)
    next_state = retry = got = 0
    # Stock tests a register here that holds the thread's stack size until the first read, so the
    # first select timeout before any reply is judged as a (zeroed) reply (mcu_util.decode.md).
    ret = 1
    while True:
        while True:
            if not select.select([ctx.fd], [], [], 1)[0]:
                print('%s: select time out, state = %d' % (REC, ctx.state))
                ctx.timeouts = (ctx.timeouts + 1) & 0xff
                if ctx.timeouts > 2:
                    with ctx.lock:
                        ctx.state = 0x16
                    print('%s: %s' % (REC, 'timeout'))
                    result[0] = 1
                    return
            else:
                data = os.read(ctx.fd, 0x400)
                buf[got:got + len(data)] = data
                ret = len(data)
                ctx.timeouts = 0
                with ctx.lock:
                    state = ctx.state
                count = ret
                if state != 2:
                    need = 0x1a if state == 8 else 2
                    got += ret
                    count = got
                    if got < need:
                        print('need more data, get %d, need len %d' % (got, need))
                        continue
                if verbose > 0:
                    print('rec: ' + ''.join('0x%x, ' % b for b in buf[:count]))
                got = 0
                ret = count
            if ret:
                break
        with ctx.lock:
            state = ctx.state
        fail = None
        if state == 2:
            if buf[0] != 0x75:
                fail = '%s: %s fail' % (REC, 'identify')
            else:
                next_state = 0x14 if handshake else 7
        elif state == 4:
            if buf[0] == 0x75:
                ctx.err_cnt = 0
                if enter_transparent:
                    next_state = 0x14
            else:
                ctx.err_cnt = (ctx.err_cnt + 1) & 0xff
                print('%s: %s, err_cnt %d' % (REC, 'transparent_confirm', ctx.err_cnt))
                if ctx.err_cnt > 2:
                    fail = '%s: %s fail' % (REC, 'transparent_confirm')
                else:
                    next_state = 3
                    time.sleep(0.5)
            if not fail and next_state == state:
                ret = 0
                buf[:] = bytes(0x400)
                continue
        elif state == 6:
            if buf[0] == 0x75 and exit_transparent:
                next_state = 0x14
            elif buf[0] != 0x75:
                ctx.err_cnt = (ctx.err_cnt + 1) & 0xff
                if ctx.err_cnt > 2:
                    fail = '%s: %s fail' % (REC, 'exit_transparent_confirm')
            if not fail and next_state == state:
                ret = 0
                buf[:] = bytes(0x400)
                continue
        elif state == 8:
            if check_sum(buf, 25) == buf[25]:
                version = bytes(c if chr(c).isascii() and (chr(c).isalnum() or c in b'-_') else 0x30
                                for c in buf[:25])
                sys.stdout.write(version.decode() + '\n')
                ctx.err_cnt = 0
                next_state = 0x14 if get_version else 9
            else:
                ctx.err_cnt = (ctx.err_cnt + 1) & 0xff
                if ctx.err_cnt > 2:
                    fail = '%s: %s fail' % (REC, 'version_confirm')
                else:
                    next_state = 7
        elif state == 10:
            if buf[1] == check_sum(buf, 1):
                ctx.err_cnt = 0
                ctx.sector = buf[0]
                next_state = 0xb
            else:
                ctx.err_cnt = (ctx.err_cnt + 1) & 0xff
                if ctx.err_cnt > 2:
                    fail = '%s: %s fail' % (REC, 'sector_size_confirm')
                else:
                    next_state = 9
        elif state == 0xc:
            if buf[1] != check_sum(buf, 1) or buf[0] != 0x75:
                fail = '%s: %s fail' % (REC, 'update_start')
            else:
                next_state = 0xd
        elif state == 0xe:
            if buf[1] != check_sum(buf, 1) or buf[0] != 0x75:
                ctx.err_cnt = (ctx.err_cnt + 1) & 0xff
                if ctx.err_cnt < 3:
                    next_state = 0xd
                else:
                    fail = '%s: %s fail' % (REC, 'app_len_confirm')
            else:
                ctx.err_cnt = 0
                next_state = 0xf
        elif state == 0x10:
            if buf[1] == check_sum(buf, 1) and buf[0] == 0x20:
                next_state = 0x14 if no_startup else 0x11
            elif buf[1] == check_sum(buf, 1) and buf[0] == 0x21:
                fail = '%s: %s, flash fail' % (REC, 'app_data_confirm')
            elif buf[1] == check_sum(buf, 1) and buf[0] != 0x1f:
                next_state = 0xf
            else:
                ctx.data_retry = (ctx.data_retry + 1) & 0xff
                kind = 'no ack' if buf[1] == check_sum(buf, 1) else 'checksum fail'
                if ctx.data_retry < 3:
                    print('%s: %s, %s, retry...' % (REC, 'app_data_confirm', kind))
                    retry, next_state = 1, 0xb
                else:
                    fail = '%s: retry_cnt %d, %s' % (REC, ctx.data_retry, kind)
        elif state == 0x12:
            if buf[1] == check_sum(buf, 1) and buf[0] == 0x75:
                ctx.err_cnt = 0
                next_state = 0x13
            else:
                ctx.err_cnt = (ctx.err_cnt + 1) & 0xff
                if ctx.err_cnt > 2:
                    fail = '%s: %s fail' % (REC, 'start_app')
                else:
                    next_state = 0x11
        else:
            next_state = state
        if fail:
            next_state = 0x15
            print(fail)
        if state in (2, 4, 6, 8, 10, 0xc, 0xe, 0x10, 0x12):
            with ctx.lock:
                ctx.state = next_state
                ctx.retry = retry
        if next_state == 0x15:
            print('%s: %s' % (REC, 'error'))
            result[0] = 2
            return
        if next_state == 0x13:
            print('%s: %s' % (REC, 'app_run'))
        if next_state in (0x13, 0x14):
            result[0] = 0
            return
        ret = 0
        buf[:] = bytes(0x400)


def fw_init(ctx):
    try:
        ctx.file_fd = os.open(file, os.O_RDONLY)
    except OSError:
        ctx.file_fd = -1
        print('Fail to Open %s' % file)
        return -1
    ctx.retry = 0
    ctx.size = os.lseek(ctx.file_fd, 0, os.SEEK_END)
    if verbose > 0:
        print('%s: size is %ld' % ('fw_init', ctx.size))
    os.lseek(ctx.file_fd, 0, os.SEEK_SET)
    return 0


def main(argv):
    parse_args(argv)
    ctx = Ctx()
    ret = -1
    try:
        ctx.fd = os.open(port, os.O_RDWR) if port else -1
    except OSError:
        ctx.fd = -1
        print('Fail to Open %s device' % port)
    if ctx.fd >= 0:
        attr = termios.tcgetattr(ctx.fd)
        termios.tcflush(ctx.fd, termios.TCIOFLUSH)
        attr[4] = attr[5] = termios.B115200
        termios.tcsetattr(ctx.fd, termios.TCSANOW, attr)
        attr[6][termios.VTIME], attr[6][termios.VMIN] = 1, 0
        attr[2] = attr[2] & 0xfffffd8f | termios.CS8
        attr[3] &= 0xffffffe4
        attr[0] &= 0xffffea2f
        attr[1] &= 0xfffffe33
        termios.tcsetattr(ctx.fd, termios.TCSANOW, attr)
        termios.tcflush(ctx.fd, termios.TCIOFLUSH)
        for flag, state in ((handshake, 1), (get_version, 7), (update, 9), (startup, 0x11),
                            (enter_transparent, 3), (exit_transparent, 5)):
            if flag:
                ctx.state = state
        ready = exit_transparent or handshake or get_version or startup or enter_transparent
        if ready or (file and fw_init(ctx) == 0):
            results = [[None], [None]]
            threads = [threading.Thread(target=usart_send_Process, args=(ctx, results[0])),
                       threading.Thread(target=usart_rec_Process, args=(ctx, results[1]))]
            for t in threads:
                t.start()
            for t in threads:
                t.join()
            ret = results[0][0]
            if verbose > 0:
                print('usart_sent_retval: %d, usart_rec_retval: %d' % (results[0][0], results[1][0]))
    if ctx.fd >= 0:
        os.close(ctx.fd)
    if ctx.file_fd >= 0:
        os.close(ctx.file_fd)
    return ret


if __name__ == '__main__':
    sys.exit(main(sys.argv))
