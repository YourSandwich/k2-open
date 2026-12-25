# Firmware of the boards

C source for the processors on the boards of the K2 Plus, one folder per board. Each was written from Creality's image and
[compared with it](../docs/testing.md#compare-a-board), and keeps its bugs on purpose.

> **A board whose firmware does not start can stop the whole printer,** and some of these boards switch heaters or motors.
> [Flash the boards](../docs/flashing.md) has the steps for the motors of X, Y and Z and for the main and nozzle board, each
> with its way back. Leave the others alone.

| Folder | Board | Compared with Creality's image | Tested on |
|---|---|---|---|
| [`main_and_nozzle/`](main_and_nozzle/README.md) | main board and nozzle board. They run Klipper's own firmware with Creality's additions | the same bytes | a real K2 Plus, three weeks of prints |
| [`motor/`](motor/README.md) | motor boards of x, y, z, z1 and the extruder | the same results, function by function; 1,852 bytes longer | X, Y and Z: a real K2 Plus, moves and homes it. Extruder: the emulated printer |
| [`belt/`](belt/README.md) | belt tension boards of x and y | the same bytes | the emulated printer |
| [`rfid/`](rfid/README.md) | tag reader at the spool holder. The CFS reads the tags in its slots with readers of its own | the same results, function by function, from another compiler | a real K2 Plus: starts and reports its version |
| [`cfs/`](cfs/README.md) | CFS box | the same results, function by function. Other code stands in for Arm's C library | a real CFS: reads tags, loads, feeds and unloads |
| [`cfs_pro/`](cfs_pro/README.md) | CFS Pro box | the same bytes. Digits, pictures and keys come from the image you download | |

[docs/building.md](../docs/building.md#the-other-boards) has the build commands,
[docs/origins.md](../docs/origins.md#firmware) what each part was written from. The [notes](../notes/boards/) have a map of
every image, with addresses, chips and bootloaders.

## Function tables

`functions*.tsv` in each folder has one row per function: name, address and size in Creality's image, where the name comes
from, and what is known about it. The images have no symbols. A name comes from a text in the image, from the published
interface of a library (CMSIS, the Arm run-time ABI, C), from the source file of an open one (RT-Thread, whose functions
stand in the image in the order of their file), or was made up here; the column `name_source` says which.

The tables of the CFS have four more columns that tell the comparison how to call a function:

| Column | Content |
|---|---|
| `args` | one letter per argument: `i` a word, `i(0-255)` a word within a range, `l` 64 bits, `f` a float, `d` a double, `p` a pointer to a fresh block, `c` a callback. `data` marks a data object |
| `ret` | what it returns, the same letters. `n` the flags, `-` nothing |
| `fills` | what memory holds before the call: `rand@ADDRESS+LENGTH`, `word@ADDRESS=VALUE`, and so on |
| `stubs` | the functions it calls that are replaced by a recorder, with what each logs and returns |

`?` means unknown.

`cfs/arm_library.tsv` lists Arm's C library in the CFS box's image: 141 functions, 14 KB, of which the box can reach 125. It
has Arm's own name and object file for each (`-` where none is known), who calls it, and what stands in its place in the
image built here. The names come from programs that others published together with their linker map. `cfs0_names.py` follows
the code through all these tables: no byte of code is left without a name.

## Image header

Every image has 32 bytes at offset `0x200`: the version (12 characters), a CRC-16 (2 bytes) and the size of the image (4
bytes), both little-endian, then zeros. Each build writes them after the link. `app_header.py` writes and checks them, and
`app_header_selftest.py` is its test. The CRC has the polynomial `0x8005`, most significant bit first, start value 0, no
reflection and no final XOR, and is taken over the whole image with CRC and size set to zero. The main board uses `0x1021`.
[This script](../docs/updates.md#header-of-a-firmware-file) checks one.

## No keys

The tag reader and the CFS use key tables. They are not in this repository: the builds take them from the image you
downloaded (`rfid/gen_tag_keys.py`, `cfs/gen_aes_keys.py`, `cfs/gen_des_fm15_data.py`).
