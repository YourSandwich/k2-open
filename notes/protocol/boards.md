# The boards and their firmware

You need this page when you want one table of all boards, with their chips, addresses and files. What each board does is on
[Firmware of the boards](../../firmware/README.md).

Every board in a K2 Plus with a CFS that runs its own firmware: what it is, how the host reaches it, what its image looks like and what is known about its bootloader.
The board files are the same in stock `1.1.7.0`, `1.1.8.0` and `1.1.8.2`, except the CFS-Pro's. How stock updates them is in `notes/protocol/flashing.md`.

Everything was read from the stock images and from running them in an emulator, unless a line says it was seen on a printer.
*Inference* marks a conclusion that nothing shows directly. Each board has a longer map with addresses and evidence in `notes/boards/`.

## Overview

| Board | Chip | Line | Address | Image (in `usr/share/klipper/fw/`) | App starts at |
|---|---|---|---|---|---|
| main board `mcu0` | GD32F303, large flash | `/dev/ttyS2`, 230400 Bd | - | `F008/mcu0_140_G32-mcu0_022_000.bin` | `0x08003000` |
| nozzle board `noz0` | GD32F303CBT6 | `/dev/ttyS3`, 230400 Bd | - | `F008/noz0_130_G30-noz0_021_000.bin` | `0x08003000` |
| extruder motor `mot_022` | WCH CH32V30x | behind the nozzle board | - | `F008/mot2_022_C30-mot2_002_081.bin` | `0x3000` |
| motors x, y, z, z1 `mot_023` | WCH CH32V30x | RS485 | `0x81`-`0x84` | `F008/motor/mot2_023_C30-mot2_002_081.bin` | `0x3000` |
| belt tension, two boards `bet0` | WCH CH32V003 | RS485 | `0x21`, `0x22` | `F008/belt/bet0_023_C03-bet0_000_001.bin` | `0x2000` |
| RFID reader of the rack `rfd0` | GD32E23x (*inference* from its code) | RS485 | `0x11` | `F008/rfid/rfd0_010_G21-rfd0_000_010.bin` | `0x08003000` |
| CFS main board `cfs0` | GD32F303, large flash | RS485 | `0x01`-`0x04` | `cfs/cfs0_050_G32-cfs0_000_153.bin` | `0x08003000` |
| CFS-Pro main board `cfs6` | GD32F30x, large flash | RS485 | `0x01`-`0x04` | `cfs/cfs6_100_G31-*.bin` | `0x08004000` |

The RS485 bus is `/dev/ttyS5` at 230400 Bd. Its frames are in `notes/protocol/msgblock_485.md`. The addresses are those
of a board whose app runs. A board in its bootloader gets another one from the update tool.

The file name holds two names: the hardware tag before the `-`, the app version after it. An update picks the file by
the hardware tag the board reports.

## The image header

At offset `0x200` of every image:

| Offset | Bytes | Content |
|---|---|---|
| `0x200` | 12 | the app version, as in the file name after the `-` |
| `0x20c` | 2 | CRC-16 of the whole file with the six bytes `0x20c`-`0x211` taken as zero, little-endian |
| `0x20e` | 4 | the file size, little-endian |
| `0x212` | 14 | zero |

The CRC starts at 0 and runs most significant bit first. The main board's image and the older ones use polynomial
`0x1021`, the nozzle board and the RS485 boards `0x8005` (`notes/mcu_update.images.md`).

The main and nozzle bootloaders check this CRC before they start the app
(`notes/protocol/boards_bootloader.md`). What the other bootloaders check is not known: no package holds them, and none
was read.

## Main board and nozzle board

Both run Klipper. Creality publishes the source, and `firmware/main_and_nozzle/build.sh` builds images from it that are
byte-identical to stock's (`notes/protocol/nozzle_firmware.md`). Their maps are `mcu0_140.md` and `noz0_130.md`, their
bootloaders are in `notes/protocol/boards_bootloader.md`.

Stock's `mcu_util` can rewrite either board by hand. That was done on one printer, with stock's files and
then with images built here, and reading the flash back gave the image ("Writing the main or nozzle board by
hand" in `notes/protocol/flashing.md`).

## Motor boards

Closed-loop stepper drivers with an encoder: four on the RS485 bus, and one for the extruder that the host reaches
through the nozzle board. Core RISC-V with floating point (QingKe V4F), 12 MHz crystal, 144 MHz clock, RAM
`0x20000000`-`0x20005000`. The exact part is open. It has at least 140 KB of flash, because the settings end at
`0x08022FFF`.

- **Commands and settings**: `notes/protocol/motor_control_wrapper.md` for what the host sends, `mot_023.md`,
  "Host protocol", for what the board does with it, `notes/protocol/motor_parameters.md` for the 77 settings.
- **Into the bootloader**: `0B 00`, addressed or as a broadcast, makes the app set a key in RAM and restart into its
  bootloader. Seen on a printer. `0B 01`, which Klipper sends, does nothing here.
- **What the app writes**: the settings at `0x08022C00`-`0x08022FFF`, and one page with a device record at
  `0x08022B00`.
- **Two images**: the extruder's `mot_022` is the same program with other pins, limits and defaults
  ("`mot_023` against `mot_022`" in the map).

## Belt tension boards

Each measures the tension of one belt with a strain gauge and moves a slider with a small stepper. RISC-V without
floating point, 48 MHz, 16 KB of flash, 2 KB of RAM. A strap decides between `0x21` and `0x22`.

- **Commands**: 0 version, 2 read the calibration, 4 write it, 6 last strain sample, 8 move the slider. Everything
  else gets no answer (`notes/belt_mdl_firmware.md`).
- **No command leads into the bootloader.** *Inference*: only a power-on does.
- **What the app writes**: one 64-byte page at `0x08003C00` with the calibration.
- The two boards of the one printer that was looked at report `bet2_000_001`. No stock package holds that image, and
  stock never flashes those boards (`notes/issues/belt_mdl.md`).

## RFID reader of the filament rack

Answers one question: which tag is on the reader. Cortex-M23 at 72 MHz, 2448 bytes of RAM used.

- **Commands**: `02` returns the last tag, 40 bytes or the word `unknown`; `14` the version; `0B 00` restarts the board
  into its bootloader. The address `0x11` is fixed.
- **What the app writes**: nothing in its own flash.
- After an update that failed and a full power cycle this board came back in its bootloader and stock flashed it
  again. Seen on a printer.

How the reader derives the keys of a tag is not described in this repository.

## CFS main board

Runs the four feeders, the hub motor, the buffer, the measuring wheel, two RFID readers and the humidity sensor, on
RT-Thread. Cortex-M4F at 120 MHz.

- **Commands**: `cfs0_153.md`, "Host protocol", with the host's side in `notes/protocol/box_wrapper.md`. The feeding
  sequence is in `notes/cfs_feed.decode.md`, sensors and other parts in
  `notes/cfs_peripherals.decode.md`.
- **What the app writes**: one 2 KB page at `0x0807F800` with its version and mode, and an EEPROM on the board.
- **Updates**: stock compares the board's app number with `fw/cfs/version.json` and updates only upwards. Before that
  it sends every box `F0 06`, "erase private flash". *Inference*: this clears the page above.
- A box that is running its app does not answer the update tool after `0B 00`. It answers after a power-on.

There are two bootloader variants, `cfs0_050_G30` and `cfs0_050_G32`, each with its own app file.

## CFS-Pro main board

A different board with a different program: a drying box with heaters, fans and a screen that also feeds filament.
Cortex-M4F, *inference* 120 MHz, with a watchdog.

- **Commands**: `cfs6_000.md`, "Host protocol". Many numbers are shared with the CFS.
- `0B 00` restarts it.
- **What the app writes**: a page at `0x0803F000`, and one right below the app that probably holds a key for reading
  tags. No stock command writes that one.
- `1.1.7.0` ships app `cfs6_222_000`. `1.1.8.0` ships `cfs6_236_000`, which the map describes, for bootloader
  `cfs6_100_G31` and `cfs6_237_000` for `cfs6_100_G51`, `1.1.8.2` ships `cfs6_239_000` for both. The others were
  not mapped.

## What is not known

- What the bootloaders of the motor, belt, RFID, CFS and CFS-Pro boards check, and how long exactly they wait after a
  power-on. The motors and belts answered from it at 14.7 s of the kernel's clock, at 42.9 s none did (`flashing.md`,
  "Seen live").
- Whether the belt and CFS boards survive an interrupted update as the motors and the RFID reader did.
- The exact chip of the motor boards and of the RFID reader. The marking on the chip would settle it.
