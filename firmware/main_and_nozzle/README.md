# Main board and nozzle board

**Risk:** these boards switch the heaters of nozzle and bed. Creality took out the stop for a sensor out of range, and it is
out here too. Before you write firmware of your own, [put it back](#put-the-heater-safeguard-back).

**Way back:** they wait in their bootloader after every reset, so they can be written again even when the firmware does not
start. [The steps](../../docs/flashing.md#main-and-nozzle-board), also with Creality's file.

These two boards run Klipper's own board firmware with additions by Creality. The main board steps x, y, z and z1 and
switches the bed heater and the fans. The nozzle board is in the head: nozzle heater, strain gauge, filament sensor,
accelerometer, and the line to the extruder's motor.

`build.sh` in this folder builds both images from Creality's public source and one patch, **byte for byte like Creality's**.
They were tested on a real K2 Plus in three weeks of prints.

```bash
./build.sh                                                               # with everything else for Klipper
firmware/main_and_nozzle/build.sh --ours mcu0_140 ~/.cache/k2-open/mcu0  # the main board alone
firmware/main_and_nozzle/build.sh --ours noz0_130 ~/.cache/k2-open/noz0  # the nozzle board alone
```

Without `--ours` the last two take Creality's compiled objects in place of the source in `src/`. Both ways end with a
comparison with Creality's image.

| | Main board | Nozzle board |
|---|---|---|
| chip | GD32F303, 120 MHz | GD32F303CBT6, 120 MHz |
| connection | `/dev/ttyS2`, 230400 baud | `/dev/ttyS3`, 230400 baud |
| in `printer.cfg` | `[mcu]` | `[mcu nozzle_mcu]` |
| file in `fw/F008/` | `mcu0_140_G32-mcu0_022_000.bin` | `noz0_130_G30-noz0_021_000.bin` |
| bootloader, firmware | `0x08000000`, `0x08003000` | the same |

## What Creality added

| Command | Board | Meaning |
|---|---|---|
| `start_prtouch_pres`, `read_prtouch_pres` and others | nozzle | the strain gauge, see [nozzle probe](../../docs/probe.md) |
| `start_prtouch_step`, `read_prtouch_step` and others | main | Z positions around a touch |
| `config_z_align` and others | main | levels the two Z spindles by light barriers |
| `transparent_send` | nozzle | passes a frame on to the extruder's motor and returns its answer |
| `query_gpio_status` | main | what a pin is set to, not what it reads |
| `fakeshutdown`, a message | both | "a temperature is out of range". **The board keeps heating** |

Creality published two parts of this only as compiled objects, `prtouch_v3` and `z_align`. Their source is in [`src/`](src).

Every Klipper firmware carries the list of its commands. This reads it from the nozzle board's image and prints those of the
strain gauge and of the motor line:

```bash
python3 tests/emulator/dict.py ~/.cache/k2-open/guide \
  nozzle_mcu="$HOME/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/F008/noz0_130_G30-noz0_021_000.bin"
grep -o '"[a-z_]*\(prtouch\|transparent\)[^"]*"' ~/.cache/k2-open/guide/nozzle_mcu.dict
```

## Before you flash your own

- **Put the heater safeguard back.** In Klipper a sensor out of range stops the board. Creality replaced that by a message,
  and the source here does the same. The computer acts only below 0 °C or above 500 °C, and does not look at the bed. See
  [bugs](../../docs/bugs.md#an-overheated-sensor-does-not-stop-the-board). [How](#put-the-heater-safeguard-back).
- **These two boards can be written again** if the firmware does not start, because every reset waits in the bootloader
  first:

```
 power on or reset --> bootloader waits for "75": main 16 s, nozzle 15 s
                          |                      |
                       nothing                  "75" --> takes an update
                          |                      |
                          v                      v
                   checksum of the firmware right? -- no --> waits without a limit, can be written
                          | yes
                          v
                       Klipper
```

- Creality's updater writes its own version back at the next start if yours has another version number. See
  [updates](../../docs/updates.md).

## Put the heater safeguard back

It is one line in `src/adccmds.c`, and [`heater_safeguard.patch`](heater_safeguard.patch) changes it to Klipper's own:

```bash
firmware/main_and_nozzle/build.sh --ours mcu0_140 ~/.cache/k2-open/safe_mcu0 firmware/main_and_nozzle/heater_safeguard.patch
firmware/main_and_nozzle/build.sh --ours noz0_130 ~/.cache/k2-open/safe_noz0 firmware/main_and_nozzle/heater_safeguard.patch
```

Each build ends with "differ" and exit code 1. That is right here: the image is no longer Creality's. It lies in `tree/out/`
of the folder you named. A sensor that leaves the range of `min_temp` and `max_temp` in `printer.cfg` then stops that board
and switches its heaters off, the bed included, and Klipper shows an error (2092, or 2509 to 2511 when it knows the sensor).

The image keeps Creality's version number, so Creality's updater leaves it alone. [Flash the
boards](../../docs/flashing.md#main-and-nozzle-board) says how to write it. In the list of commands and texts only this one
text differs from Creality's.

## Bugs in Creality's version

[What goes wrong with the heaters and these two boards](../../notes/issues/mcu_firmware.md), the worst first, with what you
can do about it. The source here does the same on purpose.

## Notes

[How the build was found](../../notes/protocol/nozzle_firmware.md), [bootloaders](../../notes/protocol/boards_bootloader.md),
maps of the images: [main](../../notes/boards/mcu0_140.md), [nozzle](../../notes/boards/noz0_130.md)
