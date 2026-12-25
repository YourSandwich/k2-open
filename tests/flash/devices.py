"""Device models for tests/flash peers. Every reply is a declared harness input, written from the
decoded tool protocols (notes/mcu_util{,_485}.decode.md), never an observation of real hardware.
"""


def csum(data):
    return ~sum(data) & 0xff


def ack(byte):
    return bytes([byte, csum([byte])])


class UartBoot:
    """The bootloader side of mcu_util's UART protocol: one command per frame, replies as decoded. Its settings:
    tests/flash/README.md, "K2_FLASH_PEER"."""

    def __init__(self, version='mcu0_140_G32-mcu0_022_000', sector=2, last=0x20, script=None):
        self.version, self.sector, self.last = version.encode(), sector, last
        self.script = {k: list(v) for k, v in (script or {}).items()}
        self.buf, self.state, self.left = b'', 'idle', 0
        size = sector - 256 if sector > 127 else sector
        self.block = size * 1024 if size > 0 else -4 * size

    def expect(self):
        if self.state == 'len':
            return 'len', 5
        if self.state == 'data':
            return 'data', min(self.block, self.left) + 1
        if self.buf[:1] == b'\x75':
            return 'handshake', 1
        return {0: 'version', 1: 'request', 2: 'start', 3: 'sector', 4: 'enter', 5: 'exit'}.get(self.buf[0], 'unknown'), 2

    def normal(self, step, frame):
        if step == 'handshake':
            return b'\x75'
        if step == 'version':
            return self.version + bytes([csum(self.version)])
        if step == 'sector':
            return ack(self.sector)
        if step == 'request':
            self.state = 'len'
        elif step == 'len':
            self.state, self.left = 'data', int.from_bytes(frame[:4], 'little')
        elif step == 'data':
            self.left -= len(frame) - 1
            if not self.left:
                self.state = 'idle'
                return ack(self.last)
        elif step == 'unknown':
            return b''
        return ack(0x75)

    def __call__(self, data):
        self.buf += data
        out = b''
        while self.buf:
            step, need = self.expect()
            if len(self.buf) < need:
                break
            frame, self.buf = self.buf[:need], self.buf[need:]
            reply = self.script[step].pop(0) if self.script.get(step) else 'normal'
            if reply == 'normal':
                reply = self.normal(step, frame)
            else:
                reply = b'' if reply is None else bytes.fromhex(reply)
                if step == 'data':
                    self.state = 'idle'
            out += reply
        return out


def crc8(data):
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc << 1 ^ 0x07) & 0xff if crc & 0x80 else crc << 1 & 0xff
    return crc


def frame485(addr, func, data):
    body = bytes([len(data) + 3, 0, func]) + bytes(data)
    return bytes([0xf7, addr]) + body + bytes([crc8(body)])


BROADCAST = {1: 0xfe, 10: 0xfe, 2: 0xfd, 3: 0xfc, 4: 0xfb}
BOOT_STEPS = {0: 'version', 1: 'request', 2: 'start', 3: 'sector', 6: 'erase'}


class Node:
    """One device on the RS485 bus, answering as mcu_util_485's reply handlers decode it; A1 only with the broadcast
    address twice as data, stock's form (tests/recorded/mcu_util_485.cli.txt:117). Its settings:
    tests/flash/README.md, "K2_FLASH_PEER"."""

    def __init__(self, type, uniid, version, mode=1, addr=None, sector=0xe0, last=0x20, script=None, split=None):
        self.type, self.uniid, self.version, self.mode = type, bytes.fromhex(uniid), version.encode(), mode
        self.addr = BROADCAST[type] if addr is None else addr
        self.sector, self.last, self.split = sector, last, split or {}
        self.script = {k: list(v) for k, v in (script or {}).items()}
        self.state, self.left = 'idle', 0

    def step(self, addr, func, data):
        if func == 0xa1 and addr == BROADCAST[self.type] and data == bytes([addr, addr]):
            return 'info'
        if func == 0xa0 and addr == BROADCAST[self.type] and data[1:13] == self.uniid:
            return 'addr'
        if func == 0x0b and addr == 0xff:
            return 'loader'
        if func == 0xf0 and addr == self.addr and self.mode == 1:
            if self.state != 'idle':
                return self.state
            return BOOT_STEPS.get(data[0]) if len(data) == 1 else None
        return None

    def act(self, step, data):
        if step in ('info', 'addr'):
            if step == 'addr':
                self.addr = data[0]
            return bytes([self.type, self.mode]) + self.uniid
        if step in ('loader', 'start'):
            self.mode = 2
            return None if step == 'loader' else b'u'
        if step == 'version':
            return self.version.ljust(25, b'\0')
        if step == 'sector':
            return bytes([self.sector])
        if step == 'request':
            self.state = 'len'
        elif step == 'len':
            self.state, self.left = 'data', int.from_bytes(data[:4], 'little')
        elif step == 'data':
            self.left -= len(data)
            if self.left <= 0:
                self.state = 'idle'
                return bytes([self.last])
        return b'u'

    def answer(self, addr, func, data):
        step = self.step(addr, func, data)
        if step is None:
            return None
        reply = self.script[step].pop(0) if self.script.get(step) else 'normal'
        if reply is None:
            return None
        if reply == 'normal':
            payload, bad_crc = self.act(step, data), False
        else:
            payload, bad_crc = bytes.fromhex(reply.lstrip('!')), reply.startswith('!')
        if payload is None:
            return None
        frame = frame485(self.addr, func, payload)
        if bad_crc:
            frame = frame[:-1] + bytes([frame[-1] ^ 0xff])
        n = self.split.get(step)
        return [frame[:-n], frame[-n:]] if n else [frame]


class Rs485Bus:
    """The RS485 bus behind mcu_util_485: every node sees every valid frame; replies are written one frame
    at a time, each after `gap` seconds, or all in one write when gap is 0."""

    def __init__(self, nodes, gap=0.02):
        self.nodes, self.gap, self.buf = [Node(**n) for n in nodes], gap, b''

    def __call__(self, data):
        self.buf += data
        out = []
        while True:
            head = self.buf.find(b'\xf7')
            if head < 0:
                self.buf = b''
                break
            self.buf = self.buf[head:]
            if len(self.buf) < 3 or len(self.buf) < self.buf[2] + 3:
                break
            frame, self.buf = self.buf[:self.buf[2] + 3], self.buf[self.buf[2] + 3:]
            if crc8(frame[2:-1]) == frame[-1]:
                for node in self.nodes:
                    out += node.answer(frame[1], frame[4], frame[5:-1]) or []
        return out if self.gap else b''.join(out)


class Transparent:
    """noz0 and the device behind it: after an acked enter-transparent (04 fb) every chunk goes to the inner
    device, until a chunk that is exactly exit-transparent (05 fa), which noz0 acks itself."""

    def __init__(self, outer, inner):
        self.outer, self.inner, self.through = outer, inner, False

    def __call__(self, data):
        if self.through:
            if data == b'\x05\xfa':
                self.through = False
                return ack(0x75)
            return self.inner(data)
        reply = self.outer(data)
        if data == b'\x04\xfb' and reply[:1] == b'\x75':
            self.through = True
        return reply


class Relay:
    """noz0's bootloader as its dump reads (noz0_boot.md): 04 fb skips the 230400 entry frame (the inner is a bootloader
    already; None, silent, is an app that ignores it) and needs the inner's 03 fc answer to sum to ff, else 1f e0; then
    chunks go in and replies come back up to the inner's first 05, ended with 75 8a in its place, the rest dropped."""

    def __init__(self, outer, inner):
        self.outer, self.inner, self.through = outer, inner, False

    def __call__(self, data):
        if not self.through:
            if data != b'\x04\xfb':
                return self.outer(data)
            if self.inner is None:
                return ack(0x1f)
            self.inner(b'\x75')
            size = self.inner(b'\x03\xfc')
            self.through = len(size) >= 2 and size[0] + size[1] == 0xff
            return ack(0x75 if self.through else 0x1f)
        reply = self.inner(data)
        end = reply.find(b'\x05')
        if end < 0:
            return reply
        self.through = False
        return reply[:end] + ack(0x75)
