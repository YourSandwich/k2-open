# Differential driver for serial_485_queue, run on the stock interpreter against whichever c_helper.so
# is installed at the stock path. A pty pair stands in for the bus: the queue gets the slave opened the
# way Serialhdl_485.connect_uart opens the port, and this script plays the device on the master side. Every
# step prints the frames written, the log lines (bytes passed to logging.error) and the frames pulled.
#
# This file may be distributed under the terms of the GNU GPLv3 license.

import logging, os, re, select, sys, threading

sys.path.insert(0, '/usr/share/klipper/klippy')
import chelper
import serial

ffi, lib = chelper.get_ffi()
cond = threading.Condition()
logs, pulled = [], []


class Collect(logging.Handler):
    def emit(self, record):
        assert (record.module, record.funcName) == ('__init__', 'logging_callback')
        with cond:
            logs.append(record.msg)
            cond.notify_all()


logging.getLogger().handlers = [Collect()]


def wait(pred, what):
    with cond:
        if not cond.wait_for(pred, timeout=60):
            print('  TIMEOUT waiting for', what)


def show(name):
    with cond:
        print('==', name)
        for m in logs:
            print('  log:', m.decode())
        for p in pulled:
            print('  pulled:', p)
        logs.clear()
        pulled.clear()


def read_ended(start):
    # an input_event ends when a check returns 0: after "buf_len = 0x<n>..." and its n dump
    # lines, or straight after "-(next_head - buf) = 0" (need_sync found a head at buf[0])
    new = logs[start:]
    if new and new[-1] == b'-(next_head - buf) = 0':
        return True
    for i in range(len(new) - 1, -1, -1):
        m = re.match(rb'buf_len = 0x([0-9a-f]+)', new[i])
        if m:
            return len(new) - i - 1 == int(m.group(1), 16)
    return False


def crc8(data):
    c = 0
    for x in data:
        c ^= x
        for _ in range(8):
            c = ((c << 1) ^ 0x07) & 0xff if c & 0x80 else (c << 1) & 0xff
    return c


def frame(addr, payload):
    body = bytes([len(payload) + 1]) + payload
    return bytes([0xF7, addr]) + body + bytes([crc8(body)])


class Session:
    def __init__(self):
        self.master, slave = os.openpty()
        self.serial_dev = serial.Serial(os.ttyname(slave), baudrate=230400, timeout=0, exclusive=True)
        os.close(slave)
        self.serialqueue = ffi.gc(lib.serial_485_queue_alloc(self.serial_dev.fileno(), b'4'),
                                  lib.serial_485_queue_free)
        self.stats_buf = ffi.new('char[4096]')
        self.gate = threading.Semaphore(0)
        self.thread = threading.Thread(target=self.bg_thread)
        self.thread.start()

    def bg_thread(self):
        response = ffi.new('struct pull_message *')
        while True:
            self.gate.acquire()
            lib.serial_485_queue_pull(self.serialqueue, response)
            with cond:
                pulled.append(bytes(response.msg[0:response.len]).hex(' ') if response.len >= 0
                              else f'len {response.len}')
                cond.notify_all()
            if response.len < 0:
                return

    def device_reads(self, count):
        data = b''
        while len(data) < count and select.select([self.master], [], [], 60)[0]:
            data += os.read(self.master, 4096)
        return data

    def device_writes(self, *chunks, pulls=0):
        expected = len(pulled) + pulls
        for _ in range(pulls):
            self.gate.release()
        for chunk in chunks:
            with cond:
                logs_before = len(logs)
            os.write(self.master, chunk)
            wait(lambda: read_ended(logs_before), 'the read to end')
        wait(lambda: len(pulled) >= expected, f'{pulls} pulls')

    def pull(self, count):
        expected = len(pulled) + count
        for _ in range(count):
            self.gate.release()
        wait(lambda: len(pulled) >= expected, f'{count} pulls')

    def stats(self):
        lib.serial_485_queue_get_stats(self.serialqueue, self.stats_buf, len(self.stats_buf))
        print('  stats:', ffi.string(self.stats_buf).decode())


s = Session()
for msg in (b'\x01\x03\x10\x20', b'\x02\x05\x10\x20\x30\x40', b'\x03\x00', b'\x04\x0a\x01\x02', b'',
            bytes(range(1, 255)), bytes([5, 255]) + bytes(253)):
    lib.serial_485_queue_send(s.serialqueue, msg, len(msg))
    print(f'== send {len(msg)} bytes -> {s.device_reads(len(msg) + 2).hex(" ")}')
s.stats()
show('after sends')

good = frame(0x01, b'\x00\x0a\x0b')
s.device_writes(good, pulls=1)
show('whole frame')
s.device_writes(good[:3], good[3:], pulls=1)
show('frame in two chunks')
long = frame(0x02, bytes(range(40)))
s.device_writes(long[:20], long[20:], pulls=1)
show('long frame in two chunks')
s.device_writes(b'\x11\x22\x33' + good, pulls=1)
show('garbage before a frame')
s.device_writes(good[:-1] + bytes([good[-1] ^ 1]))
show('bad crc, no later head (need_sync set)')
s.device_writes(good)
show('frame while need_sync: head at buf[0], nothing handled yet')
s.device_writes(b'\x00', pulls=1)
show('next byte: the buffered frame is handled')
s.device_writes(b'\xf7\x01\x02\x00\x00\x00\x00')
show('msglen below minimum, no later head (need_sync set)')
s.device_writes(frame(0x03, b'\x00\x01') + frame(0x04, b'\x00\x02'))
s.device_writes(b'\x00')
s.pull(1)
show('two frames handled before a pull (the first is lost)')
s.stats()
s.gate.release()
lib.serial_485_queue_exit(s.serialqueue)
wait(lambda: len(pulled) >= 1, 'pull to return after exit')
s.thread.join()
show('exit')
s.stats()
ffi.release(s.serialqueue)
s.serial_dev.close()

s = Session()
s.gate.release()
os.close(s.master)
wait(lambda: len(pulled) >= 1, 'pull to return after the device closed')
s.thread.join()
# While the kernel hangs the line up, a read ends with error 5 (EIO), and after that with EOF: which one is chance.
LINE_GONE = (b'Got EOF when reading from device', b'Got error -1 in read: (5)Input/output error')
with cond:
    logs[:] = [b'the read ends: EOF or error 5' if m in LINE_GONE else m for m in logs]
show('device closed')
s.stats()
lib.serial_485_queue_exit(s.serialqueue)
ffi.release(s.serialqueue)
s.serial_dev.close()
print('== done')
