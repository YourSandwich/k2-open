# Firmware images: format

You need this page when you make or check a firmware file for one of the boards. How the boards are updated is on
[Updates](../docs/updates.md).

The 34 `.bin` files under stock `1.1.7.0` `/usr/share/klipper/fw/`, read as files; nothing here was run.
Evidence: a host-side Python sweep that reads each file, compares its first two words, the 12 bytes at
`0x200` (against the file name), the 32-bit word at `0x20e` (against the file size), its last word (against
`zlib.crc32` of the rest) and its sha256 (for duplicates), and tries the checksums listed below on the 16-bit
field. Plus the decodes cited for how the tools send an image, and a small C check for the 16-bit field.

## How the tools treat an image

Both tools send the file byte for byte from offset 0, as the app image: no
header is added or stripped, nothing is padded, and no address is sent
(`notes/mcu_util.decode.md` "Data transfer",
`notes/mcu_util_485.decode.md` "The update run"). Neither tool
reads anything inside the file except its size. The file name alone picks
it: `<hardware tag>-<app version>.bin`, matched by the hardware tag the
board reports (`notes/protocol/flashing.md`,
`mcu_util_485.decode.md` "Image selection").

## Layout

| Offset | Size | Content | Evidence |
|--------|------|---------|----------|
| `0x000` | - | the app's entry: an ARM vector table (word 0 an initial SP in `0x2000xxxx`, word 1 a reset vector in `0x080xxxxx`) for `mcu0`, `noz0`, `bed0`, `rfd0`, `cfs0`, `cfs6`; a RISC-V `jal` for `mot*` and `bet0` | first two words of every file |
| `0x200` | 12 | the app version, the file name's part after `-` (`mcu0_022_000`) | all 34 files |
| `0x20c` | 2 | a CRC-16 of the whole file with `0x20c`-`0x211` zero, LE (below) | all files but one |
| `0x20e` | 4 | the file size, LE (`e4 78 00 00` = 30948) | all files but one |

- The exception is `K1/noz0_110_S06-noz0_000_000.bin`: the version is there,
  the six bytes after it are zero.
- The 16-bit value is a CRC-16, most significant bit first, initial value 0, no
  reflection or final XOR, of the whole file with the six bytes `0x20c`-`0x211`
  zero: it was taken before the CRC and the size were written. Two polynomials,
  by build: `0x1021` (CRC-16/XMODEM) in the older GD32 images (`K1` `mcu0`,
  `noz0`, `bed0`; `F008` `mcu0_130`, `mcu0_140`; `F012` `mcu0_120`), `0x8005`
  (CRC-16/UMTS) in the newer ones (`bet0`, both motor builds, `rfd0`, `cfs0`
  `_150` and `_153`, `cfs6`, `F008` `noz0_130`).
  A C check recomputes the field and
  the size: `1021` over the 9 older and `8005` over the 8 newer
  distinct images exit 0, the crossed pairings exit 1. A sweep misses it
  that tries XMODEM with the field alone zeroed, not the size with it, and no
  CRC with polynomial `0x8005` most significant bit first.
- Every size is a multiple of 4. No file ends in a CRC-32 of the rest.
- The hardware tag is not inside the image; the board reports it.
- Load addresses: `mcu0` and `noz0` link at `0x08003000`, behind a 12 KiB
  bootloader. For the others the
  base is not established here.

## Identical images

| Same bytes | Files |
|------------|-------|
| one motor build, 116396 B | `F008/motor/mot0_021_C30`, `mot0_023_C30`, `mot1_023_C30`, `mot2_023_C30` (and the `F012/motor` copies) |
| another motor build, 116412 B | `F008/mot0_022_C30`, `mot1_022_C30`, `mot2_022_C30` (and the `F012` copies) |
| `noz0_130_G30` | `F008`, `F012`, `F038` |
| `bet0_023_C03`, `rfd0_010_G21` | `F008` and `F012` |

So every motor board gets the same app whatever its hardware tag. The tag
only selects among copies. `mcu_util_485` reads `F008/motor` (motor boards on
RS485). Only `mcu_update`'s extruder path (`ls "$hw"*.bin` in `F008`) can
match the `F008`-root `mot*_022_C30` build, and only if the device behind
noz0's transparent mode reports a `mot*_022_C30` tag, which was not checked on a printer.

## Needs live confirmation

- Whether a bootloader recomputes the CRC at `0x20c` and rejects an image that
  fails it.
- The load address of the RS485 boards' apps, and whether their bootloaders
  check the size at `0x20e` against the transferred length.
