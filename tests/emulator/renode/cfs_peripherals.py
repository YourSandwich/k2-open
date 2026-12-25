# The CFS board's self-check peripherals as the stock image drives them (notes/cfs_peripherals.decode.md).
# The image bit-bangs every bus. Renode's GPIO port reads OCTL back for an output pin, where a GD32 reads the pad
# (GD32F30x User Manual Rev 3.0, 8.3.5: open drain is Hi-Z at 1, ISTAT gets the I/O state), so a device cannot pull
# an open-drain line low there. Instead a write hook on each port feeds its CTL0, CTL1, OCTL, BOP and BC writes
# (8.5.1-8.5.6) to Port, and a read hook puts the pad level of every pin a device sits on into ISTAT; devices act on
# the edges of those levels. cfs_peripherals.resc includes this file, which then loads itself as a module so the
# hooks can import it. Runs in Renode's IronPython 2.7 and in CPython 3 (cfs_peripherals_selftest.py).
import os
import sys

if __name__ != 'cfs_peripherals':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import cfs_peripherals


class Port(object):
    def __init__(self):
        self.ctl = [0x44444444, 0x44444444]  # reset: floating inputs (8.5.1, 8.5.2)
        self.octl = 0
        self.pull = {}  # pin -> level of a board resistor on a released line
        self.devices = []

    def write(self, offset, value):
        if offset in (0x00, 0x04):
            self.ctl[offset >> 2] = value
        elif offset == 0x0C:
            self.octl = value & 0xFFFF
        elif offset == 0x10:
            self.octl = self.octl & ~(value >> 16) | value & 0xFFFF
        elif offset == 0x14:
            self.octl &= ~value & 0xFFFF
        else:
            return
        for device in self.devices:
            device.changed()

    def read(self, offset, value):
        if offset == 0x08:
            for device in self.devices:
                for pin in device.pins:
                    value = value & ~(1 << pin) | self.level(pin) << pin
        return value

    def level(self, pin):
        # table 8-1: MD 00 is input, which CTL 10 pulls to the OCTL bit; an output is push-pull unless CTL bit 0
        cfg = self.ctl[pin >> 3] >> 4 * (pin & 7) & 0xF
        output, own = cfg & 3, self.octl >> pin & 1
        if output and not cfg & 4:
            return own
        if output and not own:
            return 0
        for device in self.devices:
            level = device.drive(pin)
            if level is not None:
                return level
        if not output and cfg >> 2 == 2:
            return own
        return self.pull.get(pin, 0)


class I2CBus(object):
    # START and STOP as SDA falling and rising with SCL high, bits taken while SCL is high, an ACK as SDA low on the
    # ninth clock (BL24C16F V1.04, 2. Device Operation; AHT30 A3, 5.2). A target holds SDA low or releases it; the
    # bus pull-ups make a released line 1 (*inference*: the bus master reads 1 from released lines, decode).
    def __init__(self, port, scl, sda, targets):
        self.port, self.scl, self.sda, self.targets = port, scl, sda, targets
        self.pins = (scl, sda)
        port.pull[scl] = port.pull[sda] = 1
        port.devices.append(self)
        self.out, self.state, self.target = None, 'idle', None
        self.last = (1, 1)

    def drive(self, pin):
        return self.out if pin == self.sda else None

    def changed(self):
        scl, sda = self.port.level(self.scl), self.port.level(self.sda)
        last_scl, last_sda = self.last
        if scl and last_scl and sda != last_sda:
            self.stop() if sda else self.start()
        elif scl and not last_scl:
            self.rise(sda)
        elif last_scl and not scl:
            self.fall()
        self.last = (scl, self.port.level(self.sda))

    def start(self):
        self.stop()
        self.state, self.bits, self.byte = 'addr', 0, 0

    def stop(self):
        if self.target:
            self.target.stop()
        self.out, self.state, self.target = None, 'idle', None

    def rise(self, sda):
        if self.state in ('addr', 'write') and self.bits < 8:
            self.byte, self.bits = self.byte << 1 | sda, self.bits + 1
        elif self.state == 'read' and self.bit == 8:
            self.acked = not sda

    def fall(self):
        if self.state in ('addr', 'write') and self.bits == 8:
            ack = self.address() if self.state == 'addr' else self.target.write(self.byte)
            self.out, self.bits = 0 if ack else None, 9
            if not ack:
                self.state = 'idle'
        elif self.state in ('addr', 'write') and self.bits == 9:
            self.out, self.bits, self.byte = None, 0, 0
            if self.state == 'addr':
                self.state = 'read' if self.reading else 'write'
                if self.reading:
                    self.load()
        elif self.state == 'read':
            self.bit += 1
            if self.bit < 8:
                self.put()
            elif self.bit == 8:
                self.out = None
            elif self.acked:
                self.load()
            else:
                self.state = 'idle'

    def address(self):
        self.target = next((t for t in self.targets if t.match(self.byte >> 1)), None)
        if self.target:
            self.reading = bool(self.byte & 1)
            self.target.begin(self.byte)
        return self.target is not None

    def load(self):
        self.tx, self.bit = self.target.read(), 0
        self.put()

    def put(self):
        self.out = None if self.tx >> 7 - self.bit & 1 else 0


class BL24C16(object):
    # BL24C16F V1.04: 128 pages of 16 bytes, device address 1010 B10 B9 B8 R/W (3). A write wraps within its page (4), a read
    # starts after the last address and wraps over the whole array (5). The write cycle ends at once, WP is not modelled.
    def __init__(self, contents):
        self.mem = bytearray(contents)
        self.counter = 0

    def match(self, address):
        return address >> 3 == 0b1010

    def begin(self, byte):
        self.block, self.addressed = byte >> 1 & 7, False

    def write(self, byte):
        if not self.addressed:
            self.counter, self.addressed = self.block << 8 | byte, True
        else:
            self.mem[self.counter] = byte
            self.counter = self.counter & 0x7F0 | (self.counter + 1) & 0xF
        return True

    def read(self):
        byte = self.mem[self.counter]
        self.counter = (self.counter + 1) & 0x7FF
        return byte

    def stop(self):
        pass


def crc8(data, poly, crc):
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc << 1 ^ poly if crc & 0x80 else crc << 1) & 0xFF
    return crc


class AHT30(object):
    # AHT30 A3 (2024-06), address 0x38: AC 33 00 starts a measurement, a read returns status, 20 bits humidity, 20 bits
    # temperature and CRC8 (poly 0x31, init 0xFF). RH = S / 2^20 x 100 %, T = S / 2^20 x 200 - 50 (5.2). Ready at once: the
    # datasheet asks for 80 ms, the firmware waits 200.
    def __init__(self, celsius, humidity):
        rh = min(int(round(humidity / 100.0 * (1 << 20))), (1 << 20) - 1)
        t = min(int(round((celsius + 50) / 200.0 * (1 << 20))), (1 << 20) - 1)
        self.result = [0x18, rh >> 12, rh >> 4 & 0xFF, (rh & 0xF) << 4 | t >> 16, t >> 8 & 0xFF, t & 0xFF]
        self.result.append(crc8(self.result, 0x31, 0xFF))

    def match(self, address):
        return address == 0x38

    def begin(self, byte):
        self.index = 0

    def write(self, byte):
        return True

    def read(self):
        byte = self.result[self.index] if self.index < len(self.result) else 0xFF
        self.index += 1
        return byte

    def stop(self):
        pass


class RFIDReader(object):
    # The reader as the firmware uses it: a write sends a register and a value, a read returns the register last addressed.
    # Its part is not known. No tag is in the field: register 0x01 reads 0x20 after a write to 0x0F, which is all the
    # self-check wants (0x0800BF2A), and the FIFO level 0x0A reads 0, "no card" (0x0800C1F8).
    def __init__(self):
        self.regs = bytearray(0x40)

    def match(self, address):
        return address == 0x28

    def begin(self, byte):
        self.addressed = byte & 1

    def write(self, byte):
        if not self.addressed:
            self.reg, self.addressed = byte & 0x3F, True
        else:
            self.regs[self.reg] = 0x20 if (self.reg, byte) == (0x01, 0x0F) else byte
        return True

    def read(self):
        return 0 if self.reg in (0x09, 0x0A) else self.regs[self.reg]

    def stop(self):
        pass


class MT6826S(object):
    # MT6826S Rev 1.1: SPI mode 3, a command nibble and a 12-bit address: 0011 reads a register, 0110 writes, 1010 reads
    # 0x003 to 0x006 in turn (8.6). CS falling latches the angle there: ANGLE[14:7], ANGLE[6:0] << 1, STATUS, CRC8 (X8+X2+X+1,
    # MSB first; its start value is not stated, 0 here).
    def __init__(self, port, cs, sck, mosi, miso, user_id, angle):
        self.port, self.cs, self.sck, self.mosi, self.miso = port, cs, sck, mosi, miso
        self.pins = (miso,)
        port.devices.append(self)
        self.regs = bytearray(0x1000)
        self.regs[0x001] = user_id
        self.angle = angle & 0x7FFF
        self.source = None  # a callable giving the live angle (tests/emulator/filament_path.md)
        self.out, self.selected, self.last_sck = None, False, 1

    def drive(self, pin):
        return self.out if pin == self.miso else None

    def changed(self):
        selected, sck = not self.port.level(self.cs), self.port.level(self.sck)
        if selected and not self.selected:
            self.latch()
        elif not selected:
            self.out = None
        elif sck and not self.last_sck:
            self.take(self.port.level(self.mosi))
        elif self.last_sck and not sck:
            self.give()
        self.selected, self.last_sck = selected, sck

    def latch(self):
        angle = self.source() & 0x7FFF if self.source else self.angle
        frame = [angle >> 7, (angle & 0x7F) << 1, 0]
        self.regs[0x003:0x007] = bytearray(frame + [crc8(frame, 0x07, 0)])
        self.clocks, self.word = 0, 0

    def take(self, bit):
        self.clocks += 1
        self.word = self.word << 1 | bit
        if self.clocks == 16:
            self.command, self.address = self.word >> 12, self.word & 0xFFF
        elif self.clocks == 24 and self.command == 0b0110:
            self.regs[self.address] = self.word & 0xFF

    def give(self):
        n = self.clocks - 16
        if n < 0:
            return
        if self.command == 0b0011 and n < 8:
            index = self.address
        elif self.command == 0b1010 and self.address + n // 8 <= 0x006:
            index = self.address + n // 8
        else:
            self.out = None
            return
        self.out = self.regs[index] >> 7 - n % 8 & 1


ports = {}
wheel = None


def write(port, offset, value):
    if port in ports:
        ports[port].write(offset, value)


def read(port, offset, value):
    return ports[port].read(offset, value) if port in ports else value


def healthy(serial, celsius, humidity, user_id, angle):
    # the scenario's values (scenarios/cfs_healthy.resc) on the decode's pins; a fresh EEPROM but for the serial
    global wheel
    for name in 'BCE':
        ports[name] = Port()
    eeprom = bytearray(b'\xff' * 2048)
    eeprom[:len(serial)] = bytearray(serial, 'ascii')
    I2CBus(ports['E'], 5, 6, [BL24C16(eeprom)])
    I2CBus(ports['C'], 11, 12, [AHT30(celsius, humidity)])
    I2CBus(ports['B'], 8, 9, [RFIDReader()])
    I2CBus(ports['B'], 10, 11, [RFIDReader()])
    wheel = MT6826S(ports['B'], 12, 13, 15, 14, user_id, angle)
