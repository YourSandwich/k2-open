"""Self-test for renode/cfs_peripherals.py: each model driven by the stock CFS image's own bus routines, replayed as
the GPIO register writes and reads they make (notes/cfs_peripherals.decode.md).

usage: python3 tests/emulator/cfs_peripherals_selftest.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).with_name('renode')))
import cfs_peripherals as cp

# GD32F30x CTL/MD nibbles for the GigaDevice library modes the image's RT-Thread pin driver selects
PP, OD, IN, PULL = 0x3, 0x7, 0x4, 0x8
SERIAL = 'harness-cfs1-000000'


class Pins:
    def __init__(self, port):
        self.port = port

    def mode(self, pin, nibble):
        reg = pin >> 3
        shift = 4 * (pin & 7)
        self.port.write(reg * 4, self.port.ctl[reg] & ~(0xF << shift) | nibble << shift)

    def write(self, pin, level):
        self.port.write(0x10 if level else 0x14, 1 << pin)

    def read(self, pin):
        return self.port.read(0x08, 0) >> pin & 1


class EepromMaster(Pins):
    """FUN_0800ae88 start, FUN_0800ad4a stop, FUN_0800ae3a byte, FUN_0800adf8 ACK wait, FUN_0800adbe/ad84 ACK/NACK."""
    SCL, SDA = 5, 6

    def start(self):
        self.mode(self.SDA, OD); self.write(self.SDA, 1); self.write(self.SCL, 1)
        self.write(self.SDA, 0); self.write(self.SCL, 0)

    def stop(self):
        self.mode(self.SDA, OD); self.write(self.SCL, 0); self.write(self.SDA, 0)
        self.write(self.SCL, 1); self.write(self.SDA, 1)

    def send(self, byte):
        self.mode(self.SDA, OD)
        self.write(self.SCL, 0)
        for i in range(8):
            self.write(self.SDA, byte >> 7 - i & 1); self.write(self.SCL, 1); self.write(self.SCL, 0)
        self.mode(self.SDA, IN)
        self.write(self.SCL, 1)
        if self.read(self.SDA):
            self.stop()
            return False
        self.write(self.SCL, 0)
        return True

    def receive(self, last):
        self.mode(self.SDA, IN)
        value = 0
        for _ in range(8):
            self.write(self.SCL, 0); self.write(self.SCL, 1)
            value = value << 1 | self.read(self.SDA)
        self.write(self.SCL, 0); self.mode(self.SDA, OD); self.write(self.SDA, int(last))
        self.write(self.SCL, 1); self.write(self.SCL, 0)
        return value

    def read_block(self, address, n):
        """FUN_0800aec2: dummy write of the address, restart with 0xA1."""
        self.start()
        assert self.send(0xA0 | address >> 8 << 1) and self.send(address & 0xFF)
        self.start()
        assert self.send(0xA1)
        data = [self.receive(i == n - 1) for i in range(n)]
        self.stop()
        return data

    def write_block(self, address, data):
        """FUN_0800af7e, the page write per 16 bytes."""
        for i, byte in enumerate(data):
            if i == 0 or address & 0xF == 0:
                self.stop()
                self.start()
                assert self.send(0xA0 | address >> 8 << 1) and self.send(address & 0xFF)
            assert self.send(byte)
            address += 1
        self.stop()

    def ready(self):
        """FUN_0800b02a: both lines read 1 as inputs, then 0xA0 is ACKed."""
        self.mode(self.SDA, IN); self.mode(self.SCL, IN)
        lines = self.read(self.SDA), self.read(self.SCL)
        self.mode(self.SDA, OD); self.mode(self.SCL, OD)
        self.start()
        ack = self.send(0xA0)
        self.stop()
        return lines == (1, 1) and ack


class OpenDrainMaster(Pins):
    """RT-Thread's software I2C on open-drain pins: SDA is released and read without leaving output mode."""
    def __init__(self, port, scl, sda):
        super().__init__(port)
        self.SCL, self.SDA = scl, sda
        self.mode(scl, OD); self.mode(sda, OD); self.write(scl, 1); self.write(sda, 1)

    def start(self):
        self.write(self.SDA, 1); self.write(self.SCL, 1); self.write(self.SDA, 0); self.write(self.SCL, 0)

    def stop(self):
        self.write(self.SDA, 0); self.write(self.SCL, 1); self.write(self.SDA, 1)

    def send(self, byte):
        for i in range(8):
            self.write(self.SDA, byte >> 7 - i & 1); self.write(self.SCL, 1); self.write(self.SCL, 0)
        self.write(self.SDA, 1); self.write(self.SCL, 1)
        ack = not self.read(self.SDA)
        self.write(self.SCL, 0)
        return ack

    def receive(self, last):
        self.write(self.SDA, 1)
        value = 0
        for _ in range(8):
            self.write(self.SCL, 1)
            value = value << 1 | self.read(self.SDA)
            self.write(self.SCL, 0)
        self.write(self.SDA, int(last)); self.write(self.SCL, 1); self.write(self.SCL, 0); self.write(self.SDA, 1)
        return value


class RfidMaster(Pins):
    """FUN_0800bbd4 init, FUN_0800bc3c start, FUN_0800bc74 stop, FUN_0800bcae byte, FUN_0800bd48 read byte with its
    final ACK written to SCL (0x0800bd9a)."""
    def __init__(self, port, scl, sda):
        super().__init__(port)
        self.SCL, self.SDA = scl, sda
        self.mode(scl, PP); self.mode(sda, PP); self.write(scl, 1); self.write(sda, 1)

    def start(self):
        self.write(self.SDA, 0); self.write(self.SCL, 0)

    def stop(self):
        self.write(self.SDA, 0); self.write(self.SCL, 1); self.write(self.SDA, 1)

    def send(self, byte):
        self.mode(self.SDA, PP)
        for i in range(8):
            self.write(self.SDA, byte >> 7 - i & 1); self.write(self.SCL, 1); self.write(self.SCL, 0)
            self.write(self.SDA, 0)
        self.mode(self.SDA, IN); self.write(self.SCL, 1)
        ack = not self.read(self.SDA)
        self.write(self.SCL, 0); self.mode(self.SDA, PP); self.write(self.SDA, 0)
        return ack

    def receive(self):
        self.mode(self.SDA, IN)
        value = 0
        for _ in range(8):
            self.write(self.SCL, 1)
            value = value << 1 | self.read(self.SDA)
            self.write(self.SCL, 0)
        self.write(self.SCL, 1); self.mode(self.SDA, PP); self.write(self.SCL, 1); self.write(self.SCL, 0)
        return value

    def set_reg(self, reg, value):
        self.start()
        ok = self.send(0x50) and self.send(reg & 0x3F) and self.send(value)
        self.stop()
        return ok

    def get_reg(self, reg):
        self.start()
        assert self.send(0x50) and self.send(reg & 0x3F)
        self.stop()
        self.start()
        assert self.send(0x51)
        value = self.receive()
        self.stop()
        return value


class SpiMaster(Pins):
    """FUN_08006e32 in mode 3 with CS on PB12 (0x0800b5dc): SCK low, MOSI, SCK high, MISO."""
    CS, SCK, MISO, MOSI = 12, 13, 14, 15

    def __init__(self, port):
        super().__init__(port)
        self.mode(self.CS, PP); self.write(self.CS, 1)
        self.mode(self.SCK, PP); self.mode(self.MOSI, PP); self.mode(self.MISO, PULL); self.write(self.MISO, 0)
        self.write(self.SCK, 1)

    def transfer(self, tx):
        self.write(self.CS, 0)
        rx = []
        for byte in tx:
            value = 0
            for i in range(8):
                self.write(self.SCK, 0); self.write(self.MOSI, byte >> 7 - i & 1); self.write(self.SCK, 1)
                value = value << 1 | self.read(self.MISO)
            rx.append(value)
        self.write(self.CS, 1)
        return rx


cp.ports.clear()
cp.healthy(SERIAL, 25.0, 40.0, 0x00, 0x1234)
checks = []

eeprom = EepromMaster(cp.ports['E'])
eeprom.mode(5, OD); eeprom.mode(6, OD); eeprom.write(5, 1); eeprom.write(6, 1)
checks.append(('EEPROM ready: lines high, 0xA0 ACKed', eeprom.ready()))
checks.append(('EEPROM serial at 0', bytes(eeprom.read_block(0, 19)) == SERIAL.encode()))
checks.append(('EEPROM fresh at 0x7F0', eeprom.read_block(0x7F0, 4) == [0xFF] * 4))
eeprom.write_block(0x7F0, [0x5A, 0xA5, 0x3C, 0xC3])
checks.append(('EEPROM write and read back at 0x7F0 (the probe)', eeprom.read_block(0x7F0, 4) == [0x5A, 0xA5, 0x3C, 0xC3]))
eeprom.start()
wrapped = all(eeprom.send(b) for b in (0xA2, 0xFE, 1, 2, 3))
eeprom.stop()
checks.append(('EEPROM one write past a page end wraps in the page', wrapped and eeprom.read_block(0x1F0, 1) == [3]))

aht = OpenDrainMaster(cp.ports['C'], 11, 12)
aht.start()
sent = aht.send(0x70) and aht.send(0xAC) and aht.send(0x33) and aht.send(0x00)
aht.stop()
aht.start()
sent = sent and aht.send(0x71)
data = [aht.receive(i == 5) for i in range(6)]
aht.stop()
rh = (data[1] << 12 | data[2] << 4 | data[3] >> 4) * 100 * 2.0 ** -20
t = ((data[3] & 0xF) << 16 | data[4] << 8 | data[5]) * 200 * 2.0 ** -20 - 50
checks.append(('AHT30 measurement ACKed', sent))
checks.append(('AHT30 status idle and calibrated', data[0] == 0x18))
checks.append(('AHT30 40 %RH, 25 C as the firmware converts them (FUN_0800ced0)', abs(rh - 40) < 1e-3 and abs(t - 25) < 1e-3))
aht.start()
checks.append(('AHT30 other address NACKed', not aht.send(0x72)))
aht.stop()

for n, (scl, sda) in enumerate(((8, 9), (10, 11))):
    reader = RfidMaster(cp.ports['B'], scl, sda)
    checks.append((f'RFID {n}: soft reset reads 0x20 (FUN_0800bf0a)', reader.set_reg(0x01, 0x0F) and reader.get_reg(0x01) == 0x20))
    reader.set_reg(0x0A, 0x80)
    checks.append((f'RFID {n}: FIFO level reads 0, no card (0x0800c1f8)', reader.get_reg(0x0A) == 0))
    checks.append((f'RFID {n}: other registers read back', reader.set_reg(0x14, 0x83) and reader.get_reg(0x14) == 0x83))

spi = SpiMaster(cp.ports['B'])
checks.append(('MT6826S USER_ID reads the scenario value', spi.transfer([0x30, 0x01, 0])[2] == 0x00))
spi.transfer([0x60, 0x01, 0x7E])
checks.append(('MT6826S USER_ID written and read back (FUN_0800b6aa)', spi.transfer([0x30, 0x01, 0])[2] == 0x7E))
rx = spi.transfer([0xA0, 0x03, 0, 0, 0, 0])
frame = [0x1234 >> 7, (0x1234 & 0x7F) << 1, 0]
checks.append(('MT6826S burst angle read with its CRC', rx[2:] == frame + [cp.crc8(frame, 0x07, 0)]))
checks.append(('MT6826S single read: one byte, then MISO released', spi.transfer([0x30, 0x03, 0, 0])[2:] == [0x1234 >> 7, 0]))

failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
