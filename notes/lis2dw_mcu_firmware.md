# LIS2DW in the nozzle MCU firmware (accelerometer)

You need this page when you change or model the vibration sensor in the head, as the nozzle board reads it. How to build the
board is on [Main and nozzle board](../firmware/main_and_nozzle/README.md).

What the stock `1.1.7.0` klipper firmware of the nozzle board does with the `lis2dw` and software SPI commands, and what the LIS2DW12 datasheet says the
chip does in return. The host side is stock `klippy/extras/lis2dw.py`. The harness's LIS2DW model (`tests/emulator/renode/LIS2DW.cs`) is built on this file.

Evidence:

- **image**: `fw/F008/noz0_130_G30-noz0_021_000.bin` (sha256 `6915e65b...3208`), linked at `0x08003000`;
  addresses below are runtime addresses.
- **static**: LLVM 22.1.8 `llvm-objdump -d --triple=thumbv7em-none-eabi` of the image (as `llvm-objcopy -I binary -O elf32-littlearm`
  at `0x08003000`). The command table is resolved as in `notes/prtouch_mcu_firmware.md`: 12-byte entries (`msg_id`, `num_args`,
  `flags`, `num_params`, the parameter-type pointer, the handler), matched against `nozzle_mcu`'s dictionary by id and parameter count.
- **host**: stock `lis2dw.py` (265 lines) and `printer.cfg` (`config/F008_CR0CN240319C13/printer.cfg:308-314`;
  the other F008 configs carry the same section).
- **datasheet**: a distributor copy of ST's LIS2DW12 datasheet, DocID029682 Rev 4 (September 2017), 63 pages, from LCSC
  (part C189624, `https://datasheet.lcsc.com/datasheet/pdf/faa0f1ff935ff2be849a090ec963fd19.pdf`), sha256 `87da4196...8735`.
- **register map**: ST's driver `STMicroelectronics/lis2dw12-pid` at commit `d0a476d3`, `lis2dw12_reg.h`
  (sha256 `4d14333e...6ebb`), cited first for addresses and bits.
- **leads only**: upstream klipper `src/spi_software.c` and `src/sensor_lis2dw.c`; upstream's current
  `sensor_lis2dw.c` is a later rewrite and differs from this image.

Nothing here was run on hardware: every item needs live confirmation.

## Configuration

`[lis2dw]`: `cs_pin nozzle_mcu:PA4`, `spi_software_sclk_pin PA5`, `spi_software_mosi_pin PA7`,
`spi_software_miso_pin PA6`, `spi_speed 5000000`, `axes_map x,z,y`. `lis2dw.py` asks for SPI mode 3
(`MCU_SPI_from_config(config, 3, default_speed=5000000)`, `:58`), so klippy sends `config_spi` for PA4 and
`spi_set_software_bus` with mode 3. It also sends `config_lis2dw` and `query_lis2dw oid clock=0 rest_ticks=0`
(`:63-66`). Until a measurement starts nothing goes over the SPI lines.

## Commands

| Command (dictionary id) | Handler |
|-------------------------|---------|
| `spi_send` (53) | `0x0800501c` |
| `spi_transfer` (54) | `0x0800503c` |
| `config_spi` (57) | `0x080049dc` |
| `spi_set_software_bus` (60) | `0x08004a14` |
| `query_lis2dw_status` (61) | `0x08004e1c` |
| `query_lis2dw` (62) | `0x08004f58` |
| `config_lis2dw` (63) | `0x080037a8` |

The entries sit at `0x0800a680`-`0x0800a6f8`. `spi_send` and `spi_transfer` both call `spidev_transfer`
(`0x08004cfc`), with the receive flag 0 and 1.

## Software SPI

- **Set-up** (`0x08004a14`): the bus object holds MISO set up as an input with pull-up (`0x08004878`, argument
  1), MOSI and SCLK as outputs initially low (`0x08004970`, argument 0), and the mode (offset `0xc`); the SPI
  device's flags gain bit 1 (software). A mode above 3 is refused (`0x08004a18`).
- **Transfer** (`0x08004cfc`), for a software bus:
  1. SCLK goes to `mode & 2`, high in mode 3 (`0x08004d16`-`0x08004d20`).
  2. With a CS pin (flag bit 0), CS goes to the `cs_active_high` level (flag bit 3), low here (`0x08004dfe`).
  3. Each byte, MSB first, 8 times (`0x08004d86`): in modes 1 and 3, toggle SCLK, write MOSI to bit 7, toggle
     SCLK, read MISO and shift it in (`0x08004d52`-`0x08004d7e`); in modes 0 and 2, write MOSI, toggle, read,
     toggle (`0x08004d90`-`0x08004dbe`). With the receive flag the byte read replaces the byte sent
     (`0x08004dc6`).
  4. CS goes back to the inactive level (`0x08004dec`-`0x08004dfa`).
- So in mode 3 each bit is a falling SCLK edge, MOSI set, a rising edge, then MISO read: the chip's own SPI
  timing (datasheet 6.2: SDI and SDO "are driven at the falling edge of SPC and should be captured at the
  rising edge"). The bus runs as fast as the code does; `rate` is not used on the software path.

## The query

`config_lis2dw` (`0x080037a8`) allocates a 76-byte object: the SPI device (offset `0x10`), the timer (its
function `0x080039b8`), the rest ticks (`0xc`), the sequence (`0x14`), the limit count (`0x16`), flags
(`0x18`: bit 0 start, bit 1 running, bit 2 pending), the data count (`0x19`), a stop byte (`0x1a`) and a
48-byte data buffer (`0x1b`). The timer function sets the pending flag and wakes the task (`0x080039b8`;
`0x0800708c` is `sched_wake_task`).

- **Start** (`query_lis2dw` with `rest_ticks` non-zero, `0x08004f6e`-`0x08004f8e`): the timer is set to
  `clock`, the sequence and limit count to 0, flags to start. At that clock the task (`0x08007690`-`0x080076da`)
  sets flags to running, writes `[0x2E, 0xC0]` (FIFO_CTRL, continuous mode) and arms the timer `rest_ticks`
  later.
- **Each pass** (`0x08004e78`), run by the task while the pending flag is set (`0x08007690`-`0x08007698`):
  1. a 7-byte read `[0xA8, 0, 0, 0, 0, 0, 0]`: OUT_X_L with the read bit, the address incrementing over the six
     output registers; the bytes are stored as X low, X high, Y low, Y high, Z low, Z high (`0x08004e84`-
     `0x08004ee2`);
  2. a 2-byte read `[0xAF, 0]`: FIFO_SAMPLES (`0x08004eb0`-`0x08004eb8`);
  3. 48 bytes, eight samples, go out as `lis2dw_data oid sequence data` and the sequence counts on (`0x08004eee`,
     `0x08003454`);
  4. FIFO_SAMPLES bit 6 (FIFO_OVR) adds one to the limit count (`0x08004efc`-`0x08004f02`);
  5. with Diff (bits 5:0) zero and no stop pending, the task is woken again at once (`0x08004f04`-`0x08004f08`,
     `0x08004f44`); otherwise, while running, the pending flag is cleared and the timer re-armed `rest_ticks`
     later (`0x08004f0a`-`0x08004f3e`).
- **Stop** (`query_lis2dw` with `rest_ticks` 0, `0x08004f92`-`0x08004ffc`): flags cleared, the stop byte set,
  one more pass, a write `[0x2E, 0x00]` (FIFO_CTRL, bypass), a FIFO_SAMPLES read, the last partial block, then
  `lis2dw_status`.
- **Status** (`query_lis2dw_status`, `0x08004e1c`): a FIFO_SAMPLES read; the reply carries `fifo` as its value
  `& 0x1f`, `buffered` as the data count, `next_sequence`, `limit_count` and the clock and duration around the
  read. A full FIFO (Diff 32, `100000`) therefore reports `fifo` 0; `lis2dw.py` masks the same way (`:153`).

With `rest_ticks` = 4/1600 s (`lis2dw.py:212`) and the chip at 1600 Hz, step 5 reads one sample set per pass
while the FIFO holds any, so the FIFO fills and overruns; the task would poll back to back only with the FIFO
empty. The bench below shows it: 384 sets read per MCU second against 1600 converted (`notes/issues/
nozzle_firmware.md`).

## The chip, as the model needs it (datasheet DocID029682 Rev 4)

- **SPI** (6.2): mode 3; CS low for a transfer; bit 0 is R/W (1 read), bits 1-7 the address, then data MSB
  first in blocks of 8 clocks; in a read the chip drives SDO from bit 8. With CTRL2 IF_ADD_INC (bit 2, default
  1, 8.5) the address goes up each block.
- **Registers**: WHO_AM_I `0x0F` reads `0x44`; CTRL1 `0x20`, CTRL2 `0x21`, CTRL6 `0x25`, STATUS `0x27`, OUT_X_L
  to OUT_Z_H `0x28`-`0x2D`, FIFO_CTRL `0x2E`, FIFO_SAMPLES `0x2F` (`lis2dw12_reg.h:187-366`).
- **CTRL1** (8.4): ODR[3:0] bits 7:4, `1001` 1600 Hz in high-performance mode; MODE[1:0] bits 3:2, `01`
  high-performance, 14-bit. `lis2dw.py` writes `0x94`.
- **CTRL6** (8.9): FS[1:0] bits 5:4, `11` ±16 g; `lis2dw.py` writes `0x34` (also LOW_NOISE).
- **FIFO** (5.3, 8.18, 8.19): 32 sample sets. FIFO_CTRL FMode[2:0] bits 7:5: `000` bypass, which empties the
  FIFO and leaves the latest sample in the output registers; `110` continuous, which overwrites the oldest set
  when full and sets FIFO_OVR. Outside bypass, "reading the output registers (28h to 2Dh) returns the oldest
  FIFO sample set", and the incrementing address wraps from `0x2D` to `0x28`. FIFO_SAMPLES: bit 7 FIFO_FTH,
  bit 6 FIFO_OVR, Diff[5:0] the unread sets (`000000` empty, `100000` full).
- **Silent**: when a set leaves the FIFO during a read, and what an empty FIFO's output registers read.

## Emulation (tests/emulator)

**Files.** `renode/LIS2DW.cs`, the chip on GPIO: SPI mode 3 decoded from the CS, SCLK and SDI edges, SDO driven
back to `PA6`; WHO_AM_I, CTRL1-CTRL6 and FIFO_CTRL as registers; conversions at CTRL1's ODR into the output
registers and, outside bypass, the 32-set FIFO. `renode/lis2dw.repl` wires it to `nozzle_mcu`'s `gpioPortA`.
`scenarios/lis2dw_rest.resc`, a harness input: 1 g on the chip's Y axis, the one `axes_map x,z,y` reports as
printer Z (`lis2dw.py:47-52`, `:132-140`), as 2048 raw (512 14-bit counts at +-16 g, 999.4 mg at
1.952 mg/digit, datasheet table 4), X and Z 0, no noise; seeded noise is an option.

**Modelling choices** where the datasheet is silent: a set leaves the FIFO once a read has passed OUT_Z_H
(`0x2D`); an empty FIFO's output registers return the latest conversion; FIFO_OVR clears when a set leaves (the
FIFO is then no longer "completely filled", 8.19). Only bypass and continuous FIFO modes and the
high-performance rates are modelled; anything else logs a warning.

A flat stream is enough for stock against ours to compare exactly, but `SHAPER_CALIBRATE` on it gives a
deterministic, degenerate result. A stream that follows the toolhead's motion (the pair's stepper steps, as
`CS1237.cs` counts stepper_z) is a later option.

**Bench** (2026-10-03): the genuine image alone in Renode
with the model and the rest scenario, driven over its PTY with klipper's wire protocol (framing, CRC and integer
encoding as stock `msgproto.py`) with the commands `lis2dw.py` sends:

- `config_spi`, `spi_set_software_bus` (mode 3), `config_lis2dw` and the restart `query_lis2dw` configure it
  (`get_config`: `is_config` 1, no shutdown);
- WHO_AM_I reads `0x44`; CTRL6 `0x34`, FIFO_CTRL `0xC0` and CTRL1 `0x94` read back;
- over 10 host s of `query_lis2dw` (`rest_ticks` 300000): 3825 sets in consecutive `lis2dw_data` blocks, every
  one the scenario's; 384.0 sets read per MCU second over 9.05 s, from `lis2dw_status`;
- the model's count: 16121 conversions, 12249 sets overwritten in the FIFO, 3826 read; `limit_count` 0 and
  `fifo` only 0 or 31, since each pass reads its set before FIFO_SAMPLES and a full FIFO reports 0;
- FIFO_CTRL `0x00` at the end reads back.

**Cost.** `nozzle_mcu` alone kept real time while measuring: cumulative load 1.000, 0.97 over the measurement
window (`emulation GetTimeSourceInfo`), with 552032 SCLK callbacks, about 55k a second, for 384 passes a second
of 9 bytes each. For comparison, the probe's sampling phase runs the `mcu`/`nozzle_mcu` pair at 0.18-0.19
of real time. The pair with the LIS2DW was not measured.

## Needs live confirmation

- That the K2's toolhead board wires the chip as `printer.cfg` names it, and the part is a LIS2DW12.
- The rate at which stock reads samples on a unit, and its FIFO overruns.
- The datasheet's silent points above.
