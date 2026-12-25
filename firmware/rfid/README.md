# Tag reader at the spool holder

**Risk:** a reader without a working firmware reads no tag at the spool holder any more.

**Do not write it to yours:** a reader that fails has to be replaced. After a write that broke off, the next start writes the
board again. If it answers without a valid version, Creality's updater skips it, also when it is forced.

This small board reads the radio tag of the spool at the [spool holder](../../docs/spool_holder.md), while the CFS reads the
tags in its slots with readers of its own. The board answers one question: which tag is on the reader?

It passes the text of the tag on as it is. Klipper decides what it means. The beep after you press the button says that a tag
was asked for, not that it was understood.

| | |
|---|---|
| chip | a Cortex-M23 at 72 MHz, by its code a GD32E23x. The exact part is not known |
| connection | [RS485 bus](../../docs/rs485.md), address `11`, fixed in the firmware |
| Creality's image | `fw/F008/rfid/rfd0_010_G21-rfd0_000_010.bin` |

## Commands

| Command | Meaning | Answer |
|---|---|---|
| `02` | which tag? `F7 11 03 FF 02 64` is the whole question | 40 characters, or the word `unknown`. 12 to 17 are the material, 18 to 24 the colour |
| `14` | version | 27 bytes, `0 1 0` and zeros. Nothing of Creality's asks |
| `0B 00` | start the bootloader | none. The updater sends it |
| any other | | none |

The key table for the protected part of a tag is not in this repository. The build takes it from your own image.

## Build and compare

```bash
F=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/F008
firmware/rfid/build.sh ~/.cache/rfd0 $F/rfid/rfd0_010_G21-rfd0_000_010.bin
firmware/rfid/link.sh ~/.cache/rfd0
T=firmware/rfid I=$F/rfid/rfd0_010_G21-rfd0_000_010.bin
python3 -I tests/firmware/rfd0_compare.py $I $T/functions.tsv $T/drivers.tsv $T/functions_printf.tsv $T/ram.tsv ~/.cache/rfd0/*.o
python3 -I tests/firmware/rfd0_image_check.py $I ~/.cache/rfd0/${I##*/} ~/.cache/rfd0/rfd0.elf $T/functions.tsv $T/ram.tsv
```

It builds with your system's `clang` and `lld`; 23.1.5 and 23.1.7 give the same image. Creality used Arm's compiler, which is
not free, so the images are not the same bytes: this one has 21,760, Creality's 21,040. The third command prints `132/176
EQUAL` and ends with exit status 1, and that is as it should be: the vector table and 131 of the 175 functions are equal
instruction by instruction. 33 others are Arm's small C library, written anew (`src/microlib_*.c`):
`tests/firmware/fn_diff/fn_diff.sh` runs them beside Creality's, with the same results. The last 11 are the same C from
another compiler and were read one by one. The table that it prints gives the reason for each.

The tags that were read on a real printer were in slots of the CFS, by the readers of the box.

## Bugs in Creality's version

[What goes wrong with the reader and the spool holder](../../notes/issues/filament_rack_wrapper.md), the worst first, with
what you can do about it. The source here does the same on purpose.

## Notes

[Map of the image](../../notes/boards/rfd0_010.md), [Klipper's side](../../notes/protocol/filament_rack_wrapper.md)
