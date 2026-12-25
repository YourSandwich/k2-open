# Differential driver for msgblock_485, run on the stock interpreter against whichever c_helper.so is
# installed at the stock path. Prints every return value, need_sync transition and log line (the
# bytes stock's chelper.logging_callback passes to logging.error), so two runs can be diffed.
#
# This file may be distributed under the terms of the GNU GPLv3 license.

import logging, sys

sys.path.insert(0, '/usr/share/klipper/klippy')
import chelper

ffi, lib = chelper.get_ffi()
ffi.cdef('int msgblock_485_check(uint8_t *need_sync, uint8_t *buf, int buf_len);')
HEAD = 0xF7
case_id = 0


class Printer(logging.Handler):
    def emit(self, record):
        assert (record.module, record.funcName) == ('__init__', 'logging_callback')
        print('  log:', record.msg.decode())


logging.getLogger().handlers = [Printer()]


def crc(data, length):
    global case_id
    print(f'case {case_id} crc8 len={length} -> 0x{lib.msgblock_485_crc8(data, length):02x}')
    case_id += 1


def check(need_sync, data, length):
    global case_id
    need = ffi.new('uint8_t *', need_sync)
    buf = ffi.new('uint8_t[600]', bytes(data[:max(length, 0)]))
    print(f'case {case_id} check need_sync={need_sync} len={length}')
    case_id += 1
    ret = lib.msgblock_485_check(need, buf, length)
    print(f'  ret={ret} need_sync={need[0]}')


def crc8(data):
    c = 0
    for x in data:
        c ^= x
        for _ in range(8):
            c = ((c << 1) ^ 0x07) & 0xff if c & 0x80 else (c << 1) & 0xff
    return c


def frame(out, addr, payload, plen):
    # payload may alias out, as in the C driver: copy before writing
    body = bytes(payload[:plen])
    out[0:3] = [HEAD, addr & 0xff, (plen + 1) & 0xff]
    out[3:3 + plen] = body
    out[3 + plen] = crc8(out[2:3 + plen])
    return plen + 4


rng = 0x12345678


def xorshift():
    global rng
    rng ^= (rng << 13) & 0xffffffff
    rng ^= rng >> 17
    rng ^= (rng << 5) & 0xffffffff
    return rng


every = bytes(range(256))
crc(b'123456789', 9)
crc(every, 0)
for i in range(256):
    crc(every[i:], 1)
crc(every, 256)
crc(every[1:], 255)

check(0, every, -1)
for length in range(6):
    check(0, b'\xf7\x01\x03\x00\x00', length)
    check(1, b'\x00\x00\x00\x00\x00', length)

b = bytearray(600)
n = frame(b, 0x01, b'\x00\x0a', 2)
check(0, b, n)
check(0, b, n + 3)
n = frame(b, 0xfe, every, 20)
check(0, b, n)
n = frame(b, 0x81, every, 254)
check(0, b, n)
check(0, b, n - 1)
check(2, b, n)

n = frame(b, 0x01, b'\x00\x0a\x0b', 3)
check(1, b, n)
b[4:4 + n] = b[0:n]
b[0:4] = b'\x11\x22\x33\x44'
check(1, b, n + 4)
check(1, every, 200)

check(0, b'\x00\x01\x03\x00\xf7\x05\x06', 7)
check(0, b'\x00\x01\x03\x00\x04\x05\x06', 7)
check(0, b'\xf6\xf7\x03\x00\x04\x05\x06', 7)

for length in range(3):
    m = bytearray([0xf7, 0x01, length, 0, 0, 0xf7, 0, 0])
    check(0, m, 8)
    m[5] = 0
    check(0, m, 8)
    m[1] = 0xf7
    check(0, m, 8)

n = frame(b, 0x02, every, 10)
for length in range(6, n + 1):
    check(0, b, length)

n = frame(b, 0x03, b'\x00\x01\x02', 3)
b[n - 1] ^= 0x01
check(0, b, n)
b[n] = 0xf7
check(0, b, n + 1)
b[1] = 0xf7
check(0, b, n)

for t in range(400):
    length = xorshift() % 300
    for i in range(length):
        b[i] = xorshift() & 0xff if xorshift() % 4 else HEAD
    if t % 2 and length > 4:
        addr = xorshift()
        frame(b, addr, b[4:], (xorshift() % (length - 3)) % 255)
    check(int(xorshift() % 3 == 0), b, length)
