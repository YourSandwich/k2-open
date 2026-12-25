# CFS peripherals - decode of the self-check drivers

You need this page when you change or model the parts that the CFS box checks at its start: memory, humidity sensor,
measuring wheel, buffer, tag readers. What the box does is on [CFS firmware](../firmware/cfs/README.md).

Stock CFS image `fw/cfs/cfs0_050_G32-cfs0_000_153.bin` (sha256 `5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea`),
the one `tests/emulator` runs under `K2_BOOT_CFS=1`: GD32F303, RT-Thread 5.0.2, linked at `0x08003000` (`tests/emulator/models.md`,
"The boards"). Addresses below are link addresses; file offset = address - `0x08003000`. Goal: what each self-check driver does on
its bus, so a minimal device model can pass it. Claims marked *inference* are not established.

The feed path (feeder and hub drive, the feed sensors, the host's feed commands) is decoded in `cfs_feed.decode.md`.

## Method

- **Static.** Ghidra headless, raw binary, seeded with the 23 vector-table handlers (`0x0801610a` ..
  `0x0801b92e`): `analyzeHeadless <proj> cfs153 -import <image> -loader BinaryLoader -loader-baseAddr
  0x08003000 -processor ARM:LE:32:Cortex -scriptPath tools/decompile -postScript DecompileAll.java
  <out.c> <seeds>`; 970 functions, none failed. Code reached only through data (driver callbacks) read
  with `arm-none-eabi-objdump -D -b binary -m arm -M force-thumb --adjust-vma=0x08003000`.
- **Bench.** The image alone in Renode on `renode/cfs.resc` and
  `scenarios/cfs_1.resc`, run for a fixed virtual time (`emulation RunFor`), with `sysbus
  LogPeripheralAccess` on the GPIO ports and the firmware's own console read as below.
- **Console.** `rt_kprintf` (`0x08020074`) writes to the console device, or to an empty
  `rt_hw_console_output` (`0x0801fc18`) when none is set. `rt_console_set_device` (`0x0802057e`) is
  called with `"jlinkRtt"` (`0x08024d66`, `0x08024d98`): SEGGER RTT, not a UART. The control block is at
  `0x20005F24` (pool `0x080251ac`), set up at `0x08024dc4`:
  - up buffer 0 at `+0xa8`, 1 KB, `WrOff` at `+0x24`, `RdOff` at `+0x28`, flags 0;
  - down buffer 0 at `+0x4a8`, 32 bytes, `WrOff` at `+0x6c`, `RdOff` at `+0x70`.

  Flags 0 drop output once the up buffer is full. So the bench copies new bytes out on every write to
  `WrOff`, as a J-Link host would (a `sysbus AddWatchpointHook` on `0x20005F48`), and advances `RdOff`.
  It types shell commands by writing them into the down buffer and advancing its `WrOff`; the finsh
  shell (`tshell`, `0x0801c1fe`) answers on RTT.

Boot log on the bench with nothing attached (word for word, colour codes removed):

```
 \ | /
- RT -     Thread Operating System
 / | \     5.0.2 build Sep  2 2026 09:24:06
 2006 - 2022 Copyright by RT-Thread team
[I/RS485] find uart1 success!
[I/RS485] init uart1 success!
uid = 254
[I/MS3791] find MS3791 enable device!
init buffer irq
MF003 V1.5.3 build Sep  2 2026 09:24:00
[W/db_key_handler] database checksum error, load default value ...
main init
hardware version: No secure encryption chip
msh >rfid[0] softReset failed, reg_data = 0!     (three times, then three times for rfid[1])
sda=1, scl=1                                     (three times)
sn_information=
[D/odometer_magnetic] read userid fail, id=0x00
[E/odometer_magnetic] odometer_magnetic_init communication fail
current mode = 0
switch standard mode!
```

## RT-Thread services used

| Address | Function | Evidence |
|---------|----------|----------|
| `0x08020074` | `rt_kprintf` | format into a 1 KB buffer, write to the console device or `rt_hw_console_output` |
| `0x08018ec4`, `0x08018eec`, `0x08018f14` | `rt_pin_mode`, `rt_pin_write`, `rt_pin_read` | assert string `_hw_pin_ops != RT_NULL`, ops slots `+0`, `+4`, `+8` |
| `0x08018e2e`, `0x08018e94` | `rt_pin_attach_irq`, `rt_pin_irq_enable` | ops slots `+0xc`, `+0x14` |
| `0x08016774` | `rt_device_find` | |
| `0x08017650` | `rt_i2c_transfer` | prints `I2C bus operation not supported` without bus ops |
| `0x08021e28` | `rt_thread_mdelay` | |

Pin numbers are `port * 16 + pin` (`PA` = 0): every pin a driver names in its own strings maps this way
(`0x38` = `PD8` = `BUF_LIMIT_1`, `0x45`/`0x46` = `PE5`/`PE6` = `EEPROM_SCL`/`SDA`). Modes: 0 output, 1
input, 2 input pull-up, 3 input pull-down, 4 output open-drain (RT-Thread's `PIN_MODE_*`).

## Init flags and the host

The flags are bytes at `0x2000390D` (every one of the 17 pool words that reach them points at the base),
non-zero meaning failed; the shell command `hardware_init_info` (`0x080050fe`, table entry `0x0802d7c0`)
prints them:

| Offset | Flag | Set by | Host key |
|--------|------|--------|----------|
| +0 | `eeprom_init_flag` | `FUN_0800b0d6` stores the probe's result | key858 |
| +1 | `AHTxx_init_flag` | `main` (`0x080032e8`): 1 when `FUN_0800cfe4` returns non-zero | key853 |
| +2 | `odometer_magnetic_init_flag` | `FUN_0800b722` | key859 |
| +3 | `Buffer_init_flag` | `FUN_08011948` | key860 |
| +4, +5 | `rfid_init_flag[0]`, `[1]` | `FUN_0800bf74` per reader (or `FUN_080145be`) | key861, key862 |

On the bench: `eeprom_init_flag: 2`, `AHTxx_init_flag: 1`, `odometer_magnetic_init_flag: 1`,
`Buffer_init_flag: 1`, `rfid_init_flag[0]: 1; rfid_init_flag[1]: 1`.

`GET_HARDWARE_STATUS` (command `0x15`) is answered by `FUN_0800f16e`, dispatched from the `0x15` case at
`0x0800f35a`: six bytes, byte `i` = `(i + 1) << 4 | flag[i]` (`0x0800f17e`-`0x0800f18e`), sent with
`FUN_0800eaf2(0x15, 0, buf, 16)`. box_wrapper raises key858, key853, key859, key860, key861 and key862
when `byte & 3 != 0`, in that order (`notes/box_wrapper.decode.g3.md`, 1563-1582). So a
healthy box has all six flags 0. key853 also comes from `GET_BOX_STATE` when the humidity byte is
outside 0-100 (same file, 1533-1536).

## Buffer (key860)

`FUN_08011948`, run from RT-Thread's component-init table (entry `0x0802d794`, next to
`finsh_system_init` `0x0801c1ff`):

- `FUN_080118f6` prints `init buffer irq` and attaches edge interrupts to pins `0x39` (`PD9`) and `0x38`
  (`PD8`), both disabled;
- `FUN_08011682` returns `(1 - rt_pin_read(PD8)) | (1 - rt_pin_read(PD9)) << 1`; status 3 (both pins
  low) sets the flag.

The other values are the host's `GET_BUFFER_STATE` reading: 0 middle, 1 full, 2 empty
(`box_wrapper.decode.g3.md` 1553-1558). Renode's inputs read low, so the bench fails it; with `PD8` and
`PD9` driven high (`sysbus.gpioPortD OnGPIO 8 true`, `9 true` before start) the flag is 0. A buffer at
rest in the middle is both switches open, both pins high.

## EEPROM (key858)

A bit-banged I2C master on `PE5` (SCL, pin `0x45`) and `PE6` (SDA, pin `0x46`), written per bit with
`rt_pin_write`, SDA switched to input mode (`rt_pin_mode(0x46, 1)`) for every bit it reads:

- read `FUN_0800aec2(addr, buf, n)`: start, `0xA0 | (addr & 0x7ff) >> 8 << 1`, the low address byte, a
  restart with `0xA1` (no block bits), then `n` bytes MSB first, each read with SCL high; ACK after each
  but the last, NACK on the last, stop. A missing ACK anywhere ends it with a stop and returns 1;
- write `FUN_0800af7e(addr, buf, n)`: a page write per 16-byte page (`addr & 0xf == 0` starts a new
  one), each preceded by up to 1000 address attempts (ACK polling), then the address byte and the data;
  after the last byte, up to 1000 more address attempts until the part ACKs (write cycle done);
- ready `FUN_0800b02a`: both lines in input mode must read 1 (`sda=%d, scl=%d` is printed), then a
  start, `0xA0`, a stop: 1 when that address is ACKed;
- probe `FUN_0800b088`: 1 when not ready; otherwise reads 4 bytes at `0x7F0`, writes a test word there
  (`0x0800b348`'s value, or `0x0800b34c`'s when the cell already holds the first), reads them back: 0 on
  a match, else 2;
- `FUN_0800b0d6`: up to 3 probes with the lines reset between them; the flag is the last result.
- Bit level: start `FUN_0800ae88` (SDA falls with SCL high), stop `FUN_0800ad4a`, a byte `FUN_0800ae3a`
  (SDA set with SCL low, MSB first, SCL high then low), ACK wait `FUN_0800adf8` (SDA to input, SCL high,
  up to 251 reads of SDA until 0, else a stop and 1), ACK and NACK sent by `FUN_0800adbe` and
  `FUN_0800ad84`. SDA is driven in open-drain mode (`rt_pin_mode(0x46, 4)`) and read only in input mode.

`0x7F0` and the 11-bit address put the part at 2 KB, a 24C16; the strings name the driver `bl24cxx`. The
BL24C16F datasheet (V1.04, below) has the device address `1010 B10 B9 B8 R/W`, compared on `1010` only,
and a random read as a dummy write followed by a current address read from the internal address counter
(sections 3 and 5): so the firmware's `0xA1` restart reads the word it addressed. `main` also reads 19
bytes at address 0 as `sn_information` (`0x080032e8`).

## Humidity and temperature, AHT30 (key853)

`FUN_0800cfe4` looks up the RT-Thread I2C bus `"i2c0"` (`0x0800d12c`; 1 if missing, printed) and makes
up to 3 measurements with `FUN_0800ced0`; the flag is set when it returns non-zero. A measurement
(`FUN_0800ced0`, two `rt_i2c_transfer` calls to address `0x38`):

1. write `AC 33 00` (`0x0800d104` holds `0x33`);
2. `rt_thread_mdelay(200)`;
3. read 6 bytes: a status byte (not checked), 20 bits of humidity, 20 bits of temperature;
4. humidity = raw x 100 x 2^-20, temperature = raw x 200 x 2^-20 - 50 (doubles at
   `0x0800d10c`-`0x0800d124`); a debug override (`*0x200001d8 != 0`, the `dbg_temp`/`dbg_humi` command)
   reports set values instead.

The bus is RT-Thread's software I2C on `PC11`/`PC12` (the strings `AHT30_SCL_3V:PC11`,
`AHT30_SDA_3V:PC12`; on the bench both pins are configured open-drain outputs, `GPIOC_CTL1` = `0x77033`,
and toggle about 30 times during the three attempts). It reads SDA without leaving open-drain mode,
which Renode's GPIO port does not model: driving `PC12` low from outside does not change `GPIOC_ISTAT`
while the pin is an output (bench: `ISTAT` stays `0x188E`, equal to `OCTL`). `FUN_080083a6` (which also
calls `FUN_0800ced0`), `FUN_08012290` and `FUN_08012bd8` act only when flag +1 is 0; their use of the
values is not decoded here.

## Measuring wheel, MT6826 (key859)

`FUN_0800b722` (from `FUN_08006b50` and the `odo_mag` shell command, entry `0x0802d84c`) builds a driver
object at `0x200043a4` (`FUN_0800ce12`), starts a software timer, and checks the chip with
`FUN_0800b6aa`: read register `0x001` (one byte); if it is not `0x7E`, write `0x7E` and read it again;
pass when it reads `0x7E`, else the flag is set and `odometer_magnetic_init communication fail` printed.
The datasheet names `0x001` `USER_ID[7:0]`, "a free byte for the user", stored in its EEPROM (MT6826S
Rev 1.1, 11. Register Map). Its MISO stays Hi-Z unless it drives data (8.6.3), so with no chip the
pull-down reads 0: the bench's `read userid fail, id=0x00`.

- Frames (`FUN_0800cc20` read, `FUN_0800cc66` write): two command bytes `0x30 | addr >> 8`, `addr &
  0xff` (`0x60` for a write), then the data, as one full-duplex transfer of `n + 2` bytes; data bytes
  start at the third received byte.
- Transfer (`0x0800b5dc`, slot `+4` of the ops table at RAM `0x200001B0`): CS pin `0x1c` (`PB12`) low,
  `FUN_08006e32` (software SPI), CS high.
- Software SPI (`FUN_08006de4` set up in mode 3; transfer `FUN_08006e32`, mode-3 loop
  `0x08006f18`-`0x08006f50`): per bit SCK low, MOSI = bit 7, SCK high, read MISO, shift left; MSB first.
  Pins from the byte table at RAM `0x2000019b` = `1D 1F 1E` (read on the bench): SCK `PB13`, MOSI
  `PB15`, MISO `PB14` (input pull-down, `0x0800b590`).
- The datasheet's SPI is mode 3, sampled on rising SCK, with command nibbles `0011` read and `0110`
  write (MT6826S Rev 1.1, 8.6.2-8.6.5).

## RFID readers (key861, key862)

Read from the image; the
claims below marked rechecked were checked against the disassembly. Two readers, each on its own
bit-banged I2C bus with no chip select, reset or power pin:

- Pins from the table at RAM `0x200001D0` (pool `0x0800BFC4`; read on the bench as `0x00190018`,
  `0x001B001A`): reader 0 SCL `PB8`, SDA `PB9`; reader 1 SCL `PB10`, SDA `PB11`. SDA is a push-pull
  output (RT mode 0) while the bus master sends and a floating input (mode 1) while it reads
  (`FUN_0800BC20`, `FUN_0800BC2E`). On the bench three failed tries per reader made about 200 SCL and
  285/51 SDA writes, as the sequences below predict.
- Bus routines: init `FUN_0800BBD4` (both pins output, high), START `FUN_0800BC3C` (SDA low, SCL low),
  STOP `FUN_0800BC74` (SDA low, SCL high, SDA high), byte with ACK `FUN_0800BCAE` (8 bits MSB first, SDA
  set with SCL low; then SDA input, SCL high, ACK = SDA reads 0), read byte `FUN_0800BD48`. Its final
  ACK is written to SCL, not SDA (`0x0800BD9A` loads the table's SCL entry; rechecked), so after a read
  byte SDA, switched back to output with its latch at 0, falls while SCL is high before the STOP: a
  START, then a STOP, with no byte between.
- Register write `FUN_0800BDD4(n, reg, value)`: START, `0x50`, `reg & 0x3F`, value, STOP (rechecked).
  Read `FUN_0800BE3A(n, reg, out)`: START, `0x50`, `reg & 0x3F`, STOP, START, `0x51`, one byte, STOP. A
  NACK aborts without STOP and prints a `SetReg`/`GetReg` message. One register per transaction: FIFO
  reads repeat the whole read of register `0x09`.
- Self-check `FUN_0800BF74`: for each reader up to 3 tries of `FUN_0800BF5E` = `FUN_0800BBD4` then
  `FUN_0800BF0A`. A failed try sets flag `+4 + n` and nothing clears it, so the first try must pass.
  `FUN_0800BF0A` (rechecked, `0x0800BF0A`-`0x0800BF3C`): write `0x0F` to register `0x01`,
  `rt_thread_mdelay(2)`, read register `0x01`, pass when it is `0x20`, else print `rfid[%d] softReset
  failed, reg_data = %x!`. No version or ID register is read.
- No periodic scan: a card detect (`FUN_0800D608` -> `FUN_0800C59E`) runs on a slot's filament-insert
  edge on `PD4`-`PD7` (the "presd" timer, `0x08006414`), in boot test modes, from the `rfid` shell
  command or a host factory test. With the slot inputs held, no reader traffic follows the self-check. A
  detect repeats the soft reset (a mismatch prints, without a flag), sets up the reader, sends REQA
  (`0x52` into the FIFO, command `0x0C`), waits 1 ms and reads register `0x0A`: anything but 2 is "no
  card", quietly.

The register numbers and values (`0x01` with `0x0F`, `0x0C`, `0x0E`; `0x09`/`0x0A` named `JREG_FIFODATA`
and `JREG_FIFOLEVEL` in the firmware's own strings) fit the MFRC522/FM175xx map: CommandReg, SoftReset,
Transceive, MFAuthent, FIFODataReg, FIFOLevelReg. That is a lead, not an identification: the strings
name the reader `fm176xx`, and no datasheet with that part's registers was obtainable. Fudan's site has
short datasheets only, and the distributor copies found were not retrievable.

## What the host sees beyond the flags

- `GET_VERSION_SN` (command `0x14`, the dispatcher at `0x0800F3D6`-`0x0800F40C`): `'1' '5' '3'` and the
  19 bytes read at boot from EEPROM `0x000` (the buffer at `0x200038F0`, pool `0x0800F7E8`). With no
  EEPROM the read returns zeros and the host stores an empty serial; with one, its contents.
- The EEPROM also holds the RFID key, read on demand for tag work. EEPROM `0x080`, 44 bytes: read and written by a shell command (`FUN_080050B2`,
  `FUN_080038AA`).
- Humidity reaches `GET_BOX_STATE`; box_wrapper raises key853 outside 0-100 (above).

## Datasheets

Pinned under `~/.cache/k2-open/cfs/datasheets/` with their URLs and download times
(`provenance.txt`), not in this repository:

| Part | File | sha256 | Source |
|------|------|--------|--------|
| BL24C16F | `BL24C16F_V1.04_en.pdf` | `9d80fb0bb493b8b6072471a393717cc6fc8b0c871654071b5641f179e5c87dc0` | belling.com.cn (vendor) |
| MT6826S | `MT6826S_Datasheet_Rev.1.1.pdf` | `8ac22c6479f27743f912f8155f8d249b58cdeeddfe551f4abd96a8451443030e` | magntek.com.cn (vendor) |
| AHT30 | `AHT30_cn_A3-202406.pdf` | `fb2c6c1249262e019be32eef60f3b18e54d106709fe66acb3979a1c027928100` | aosong.com (vendor, Chinese, A3 2024-06) |
