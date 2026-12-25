# The bootloaders of the main and the nozzle board

You need this page when a write to the main or nozzle board has failed, or when you write your own updater. How to write a
board is on [Flash the boards](../../docs/flashing.md).

How the bootloaders of `mcu0` and `noz0` decide between waiting for an update and starting Klipper, and what they do
with a damaged or interrupted image. In short: after every reset they wait about 15 s for the host, then start the app
only if its checksum is right. A board with a broken app stays in its bootloader and can be flashed again.

**How this is known.** Both bootloaders were read out of one printer through the running app, which can read any address, and their code was
read. The behaviour was then checked by running them in an emulator against intact, erased and damaged apps, 88 expected results on two boards
(`tests/emulator/gd32_boot/q1.py`). No bootloader is part of an update package, and none is in this repository. Another printer can carry another
build. *Inference* marks what the code suggests and nothing showed. The maps with addresses are `notes/boards/mcu0_boot.md` and `noz0_boot.md`.

Both occupy the first 12 KB of flash, `0x08000000`-`0x08002FFF`. They are different builds that speak the same
protocol (`notes/protocol/flashing.md`, "The UART protocol").

## After a reset

There is no pin, flag or command that selects the bootloader. Every reset runs it, and it always waits first.

| | main board `mcu0` | nozzle board `noz0` |
|---|---|---|
| waits for `0x75` at 115200 Bd | 16 s | 15 s |
| on | USART0 (PA9/PA10) or USART1 (PA2/PA3) | USART1 (PA2/PA3) or USART2 (PB10/PB11) |
| the host's line | `/dev/ttyS2` | `/dev/ttyS3` |

- `0x75` in time: it answers `0x75` on the same line and takes commands. Any other byte is ignored.
- No `0x75`: it checks the app. A good app is started. With a bad one it waits for `0x75` without a time limit.
- Klipper's `reset` command ends in the same wait. The CanBoot shortcut of upstream Klipper does not apply.

On the nozzle board the second line leads to the extruder's motor board. If that board sends `0x75` first, the
bootloader listens to it alone and the host gets no answer until the next reset.

## The check of the app

One check decides: the CRC-16 at offset `0x20c` of the image (`notes/protocol/boards.md`, "The image header"),
polynomial `0x1021` on the main board and `0x8005` on the nozzle board. A size word of 0, `0xFFFFFFFF` or below `0x212`
fails too.

- The same check runs when an update ends with "start the app". On a failure the answer is `1F` and nothing starts.
- While the check fails, the version reply carries twelve zero bytes in place of the app version. Stock's updater reads
  that as invalid and flashes the board again.
- Nothing else is looked at. An image with a right CRC and a broken vector table is started and hangs. A power cycle
  opens the wait again.
- Neither the version tag nor the board name is compared. An image for the other board fails because the two boards use
  different polynomials.

## Writing

The bootloader writes what it is sent, block by block from `0x08003000` upwards. It never erases the whole app first
and never touches its own 12 KB.

- **An interrupted transfer** leaves the new start and the old rest. The checksum then fails, and the board waits in its
  bootloader.
- **A second attempt in the same session goes wrong.** The write address is set once, when the bootloader starts
  taking commands, not at each update request. A retry continues where the last attempt stopped, so the image lands
  shifted and the start is refused. Stock's own tool retries this way. After any error, cut the board's power and
  start over.
- **After three failed writes** of a block it answers `21`.
- **Odd lengths**: the main board writes in units of 2 bytes, the nozzle board of 4. Bytes left over in the last block
  are dropped, and the checksum fails.

*Inference*: a block beyond the end of the flash is answered with `21`. This was not tried.

## Getting a board back

1. Cut and restore the boards' power: `/usr/bin/mcu_reset.sh` without an argument, or GPIO 140 (1 is off, 0 is on).
2. Send `0x75` within 15 s and go on with the update protocol.

With a damaged app there is no hurry: the bootloader waits.

What does not come back this way is a damaged bootloader. The update path cannot cause that. Klipper's `debug_write`
command can write any address on both boards, and stock sends it nowhere.

## Defects

`notes/issues/mcu_firmware.md`, "The bootloaders".
