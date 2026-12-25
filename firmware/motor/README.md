# Motor boards

Each closed-loop motor has a board with its own processor. It counts Klipper's step pulses, reads the angle of the shaft from
a magnetic sensor and drives the coils so that the two agree. If it cannot, it pulls its stall line and keeps a fault code
until it is asked.

> **This firmware controls the current in the motors.** Flash it only the way [Flash the
> boards](../../docs/flashing.md#motors-of-x-y-and-z) says: it has the steps for X, Y and Z and three ways back. Leave the
> extruder's board alone. A board whose write broke off is written again at the next start, but one that answers without a
> valid version is skipped by Creality's updater, also when it is forced.

The boards of X, Y and Z were tested on a real K2 Plus: they answer Klipper as with Creality's firmware, move to the same
steps, and home all three axes. The extruder's was tested in the [emulated printer](../../tests/emulator/README.md).

Errors on the screen and Klipper's side are on the page [Motors](../../docs/motors.md).

| | Axis motors | Extruder |
|---|---|---|
| motors | x, y, z, z1 | e |
| firmware | `mot_023` | `mot_022`: other pins, limits and defaults, six functions differ |
| connection | [RS485 bus](../../docs/rs485.md), addresses `81` to `84` | behind the nozzle board, address `81` there |
| file in `fw/F008/` | four files in `motor/`, the same bytes under four names | `mot2_022_C30-mot2_002_081.bin` |

The chip is a WCH CH32V30x, a RISC-V processor with floating point at 144 MHz. Settings are in the last kilobyte of its flash
(`0x08022C00`), a device record in the page before.

## Commands

A frame is `F7 address length state command data crc`, see [RS485 bus](../../docs/rs485.md#frame). In an answer the state
byte says stalled (bit 0), fault (bit 1), warning (bit 2). A frame with a wrong checksum or an unknown command gets no
answer.

| Command | Meaning |
|---|---|
| `05 01`, `05 02` | motor off, motor on |
| `06 02 <id>`, `06 01 <id> <value>` | read, write one of the [77 settings](../../notes/protocol/motor_parameters.md) in memory |
| `08 <n>` | a live value, for example 5 the position, 11 the step count |
| `0C 0B`, `0C 05` | faults and warnings, forget them |
| `0E 01`, `0E 02` | take the address from two pins, tell the address |
| `0F` | version |
| `11 <n>` | how the stall line behaves: 1 while homing, 2 in normal work |
| `13`, `14`, `15`, `16` | details of the last fault, of the cutter check, position and speed samples |

**There are also commands that write its flash, calibrate the sensor or start its bootloader.** Creality's configuration
never sends them, and only its updater uses the one for the bootloader. A wrong one can leave you with a motor that does not
run, and Creality's updater cannot always repair it.

## How it works

```
 power on --> bootloader --> firmware --> settings loaded --> 0E 01: address taken from two pins

     control loop: every 35 us  <--- 05 02 ---  motor off
          |                     ---- 05 01 -->
          |
          +-- limit passed --> fault code kept, stall line active --> 0C 05 --> normal
```

While homing, the stall line goes active as soon as the motor pushes against something. In normal work it means a fault.

The two address pins are step and dir. At every start Klipper has the main board hold them at another level for each motor
and sends `0E 01` to all.

## Build and compare

```bash
F=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/F008
firmware/motor/build.sh MRS_Toolchain_Linux_X64_V240.tar.xz $F/motor/mot0_023_C30-mot2_002_081.bin
firmware/motor/build.sh MRS_Toolchain_Linux_X64_V240.tar.xz $F/mot0_022_C30-mot2_002_081.bin
```

[docs/building.md](../../docs/building.md#the-other-boards) says where to get the compiler. The build ends with 0 when it
gives the image this source is pinned to. With an output folder and a version such as `mot2_900_081` at the end it makes a
second copy that carries this version. Creality's updater replaces every firmware whose version is not the one of its own
file, so such a copy is gone after the next start.

That image is 1,852 bytes longer than Creality's, the extruder's 1,876. The reason:

- Every function starts at the address it has in Creality's image, so a pointer, a table or an address in a message means the
  same in both. A shorter function is followed by zeros. A longer one grows over the next, which then moves behind the
  read-only data (`src/relocate_v2.tsv`).
- Of the read-only data, only what a function reads is there, as C in `src/data.c`. RAM is laid out as in Creality's.

`functions.tsv` lists the functions of the axis motors, `functions_022.tsv` those of the extruder. In the source the two
differ by `#if MOT_VARIANT == 22`: six functions, one more and one fewer, and fourteen default settings.

Where C cannot say what Creality's instructions do, `src/rvops.h` uses the instruction itself: the conversion of a float too
large for an integer, a division by zero, and the smaller or larger of two floats at signed zero.

## Bugs in Creality's version

[What goes wrong with the motors and their boards](../../notes/issues/motor_control_wrapper.md), the worst first, with what
you can do about it. The source here does the same on purpose.

## Notes

[Map of the image with every command](../../notes/boards/mot_023.md), [pins and outputs](../../notes/motor_board_outputs.md),
[how it feels a stall](../../notes/motor_sensorless_model.md)
