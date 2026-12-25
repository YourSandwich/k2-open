# Updates

**Risk:** a power cut or a disturbed cable while a board is written leaves it without firmware.

**Way back:** switch the printer off completely and on again, the next start writes the board once more. That does not help a
motor, belt or tag reader board that reports [no valid version](#after-a-failed-one).

Two things are updated in two ways. The **system** (Linux, Klipper, Creality's servers) is written as a whole into the one of
two slots that is not running. The **boards** get their firmware afterwards: at every start a script asks each board for its
version and writes the file that comes with the system if the two differ.

## Before an update

- **Copy your own files out of `printer_data/config`.** The update empties that folder and keeps only `printer.cfg`.
- **Take out the files you put into the system,** modules for example. An update writes Linux, the root file system and
  U-Boot, but not the partition with your changes, which lies over both slots. So your old files cover the new version.
  `install/install.sh PRINTER back` does it for what [`install.sh`](../install/README.md) put there. Delete others below
  `/overlay/upper`, for a module in `/overlay/upper/usr/share/klipper/klippy/extras/`, and restart.
- **Do not cut the power,** also not during the first start afterwards. That is when the boards are written.

## After a failed one

**Switch the printer off completely and on again.** Noise on the bus can leave boards without firmware, and
Klipper then does not start. The next start writes them again.

`/tmp/mcu_update.log` on the printer says what was done with each board. `/tmp/.mcu_version` and `/tmp/.485_mcu_version` have
the versions. For the extruder's motor the version there can be wrong: it is noted also when its update failed.

| Board | If its firmware is damaged |
|---|---|
| main, nozzle | waits in its bootloader and can be written again |
| CFS | is written again at the next start as long as the box answers. For a box that stays silent there is no known way |
| motor, tag reader | waits in its bootloader and is written again at the next start. **If it answers without a version, or with a garbled one, Creality's updater skips it, also when it is forced** |
| belt | **if it answers without a valid version, Creality's updater skips it, also when it is forced** |

[Flash the boards](flashing.md) says which boards can take other firmware, and how. Some printers have belt boards of a kind
for which no release has a file.

## How the system is written

```
 running A --> B written, checked --> "start B next" --> restart --> running B
                      |
                      +-- fails or power lost --> A starts again, the update begins again
```

The slots are the partitions `bootA`, `rootfsA` and `bootB`, `rootfsB`. `swupdate` writes them, started by
`/usr/bin/upgrade-server`, a USB stick or the update at night.

There are two weak points:

- U-Boot, the program that starts the processor, is written over the one in use, whichever slot runs. If the power fails in
  that moment, an older copy from the factory should start in its place.
- If the new system does not come up, nothing returns to the old slot by itself.

[What an update writes, and a power cut at each step](../notes/system_update.md).

## How a board is written

```
 power on --> bootloader --> version differs? -- no --> firmware starts
                 ^               | yes
                 |               v
                 |            written --> checksum right? -- yes --> firmware starts
                 +--------------------------- no
```

`/etc/init.d/mcu_update` runs before Klipper, because after a power-on every board stays in its bootloader for some seconds.
There `mcu_util` writes the main and the nozzle board, and `mcu_util_485` everything on the [RS485 bus](rs485.md). Both are
written again in [`programs/`](../programs/flash_tools.md).

`/usr/bin/mcu_reset.sh` cuts the power of all boards for 2 s. That brings them back into their bootloaders without switching
the printer off.

The files are in `/usr/share/klipper/fw/F008/` and `fw/cfs/`. The name says who a file is for:
`mcu0_140_G32-mcu0_022_000.bin` is for hardware `mcu0_140_G32` and has version `mcu0_022_000`.

### Header of a firmware file

| Offset | Content |
|---|---|
| `0x200`, 12 bytes | version, as in the file name |
| `0x20C`, 2 bytes | CRC-16 of the whole file, with these two and the next four bytes taken as zero |
| `0x20E`, 4 bytes | size of the file |

This checks the file of the main board on your PC:

```bash
python3 - ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/F008/mcu0_140_G32-mcu0_022_000.bin 0x1021 <<'END'
import sys
image, polynomial = open(sys.argv[1], 'rb').read(), int(sys.argv[2], 16)
crc = 0
for byte in image[:0x20c] + bytes(6) + image[0x212:]:
    crc ^= byte << 8
    for _ in range(8):
        crc = (crc << 1 ^ (polynomial if crc & 0x8000 else 0)) & 0xffff
print('version', image[0x200:0x20c].decode())
print('size', int.from_bytes(image[0x20e:0x212], 'little'), 'of', len(image))
print('crc %04x, in the file %04x' % (crc, int.from_bytes(image[0x20c:0x20e], 'little')))
END
```

Both numbers of each line are equal. For every other board the polynomial is `0x8005`.

### Protocol

| Main and nozzle board, 115200 baud | Boards on RS485, 230400 baud |
|---|---|
| `75` hello, answered with `75` | `A1` to a class address: who is there? |
| `00` version | `A0` you are number n |
| `03` size of a block, `01` begin, then the length | `F0` with `00`, `03`, `01`: the same three steps |
| blocks, each with a checksum, each answered | blocks in `F0` frames, each answered |
| `02` start | `F0 02` start |

[Every frame](../notes/protocol/flashing.md), and [how the bootloaders decide](../notes/protocol/boards_bootloader.md).

## What an update reports

### On the screen

`display-server`, `app-server` and `web-server` write the number into their logs as `get upgrade state`. The [local
connection](lan.md#the-live-connection) has it as `upgradeStatus`.

| State | On the screen | Meaning |
|---|---|---|
| 1 | "Download successfully!" | the file is there |
| 2 | "Downloading" | |
| 3 | "Download failed" | the file did not arrive. Check the network, then try again |
| 4 | "Unzipping completed" | no program sends it |
| 5 | "Unzipping" | no program sends it |
| 6 | "Unzip failed" | no program sends it |
| 7 | "Installation completed" | |
| 8 | "Installing" | |
| 9 | "Installation failed" | the reason depends on the part, see below |
| 10 | nothing | the download was stopped |
| 11 | nothing | waits for its turn: first the CFS boxes, then the main board, then the system |

After a 9 look for the part in the log of `upgrade-server`:

- **CFS:** `upgrade file size check fail` or `upgrade file crc16 check fail` means a damaged file, load it again. Otherwise
  the box did not take it in three tries: `/tmp/mcu_update.log` says why.
- **Main board:** the tool that writes it never came to 100 %.
- **System:** `swupdate` did not end with `ota update ok`. The lines before it have the reason. The old system stays in use.

### In the app

Creality's app gets another number from the cloud:

| Number | Meaning |
|---|---|
| 0 | nothing is under way, or the download was stopped |
| 1 | loads |
| 2 | loaded, waits, or is written |
| 3 | the download or the installation failed |
| 4 | done |
| 6 | after the restart the version is older than before the update |

### For each board

On the [RS485 bus](rs485.md) the update gives each board a word. It is `update` in `/tmp/.485_mcu_version`, and it stands in
`/tmp/mcu_update.log`.

| Word | Meaning |
|---|---|
| `none` | nothing to write: the version is right, or there is no file for this board |
| `need` | a file was found and is written next |
| `ok` | written and started |
| `done` | nothing was written, the board was started |
| `fail` | not written, or the board did not start: [after a failed one](#after-a-failed-one) |
| `unknown` | in the tool, never printed |

### Answers of a board

A bootloader answers each step with one byte. `mcu_util_485` writes the name into the log when it expected another one.

| Answer | Name | Meaning |
|---|---|---|
| `75` | `ACK` | understood, go on |
| `20` | `DONE` | the last block is written |
| `1F` | `NACK` | a block arrived damaged. For the main and the nozzle board the tool tries three times in all |
| `21` | `FAIL` | the flash memory did not take the block |
| `FF` | `NONE` | the board gave no answer |

### `ret=` in the log

The lines about the main and the nozzle board end with a number, as in `handshake /dev/ttyS2 fail, ret=1`:

| Number | Meaning |
|---|---|
| 0 | done |
| 1 | no answer. Main board `/dev/ttyS2`, nozzle board `/dev/ttyS3`: switch the printer off, check the cable, switch it on |
| 2 | the board refused a step, or its answer was damaged |

134 and 255 are the tool itself: a block size it cannot work with, and a port or file it cannot open.

## Bugs in Creality's version

[What goes wrong in an update](../notes/issues/flashing.md), the worst first, with what you can do about it. The part for
programmers has advice for writing an updater.
