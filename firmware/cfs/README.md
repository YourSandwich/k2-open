# CFS firmware

**Risk:** if a write breaks off and the box stays silent, there may be no way back without a soldering iron. **Do not write
the image to your box.**

**Way back,** if it is in your box and the box answers: [four steps](image/README.md#the-way-back).

The firmware of the CFS box. It runs the four feeders, the hub motor, the buffer, the measuring wheel, two tag readers and
the humidity sensor. Klipper gives it one step at a time. How far, how fast and when to give up within a step is decided
here: 7 s to the hub, 40 s back from the head, 3 m of tube.

Everything about using and changing the CFS is on the page [CFS](../../docs/cfs/README.md), every command and result code on
[Protocol](../../docs/cfs/protocol.md). This page is about the source in this folder.

It was tested in a real box: it reads the tags of spools, loads, feeds a print and pulls the filament back.

| | |
|---|---|
| chip | GD32F303, 120 MHz, with RT-Thread 5.0.2 |
| connection | [RS485 bus](../../docs/rs485.md), addresses `01` to `04`, given by Klipper at start |
| Creality's image | `fw/cfs/cfs0_050_G32-cfs0_000_153.bin`. `version.json` beside it pairs each bootloader with its firmware |
| in each slot | a feeder, a sensor behind it ("material"), a sensor at the hub ("connection") |
| shared | hub motor, measuring wheel, buffer with two switches |

The CFS Pro (`cfs6`) is another board with another firmware, see [CFS Pro](../../docs/cfs/cfs_pro.md).

## Source

| Folder | Content |
|---|---|
| [`src/`](src) | feeding, buffer, tags, display, sensors |
| [`src/spl/`](src/spl) | the chip library of GigaDevice, as far as Creality uses it |
| [`src/aes/`](src/aes), [`src/des_fm15/`](src/des_fm15) | the ciphers of the tag. The key tables come from your own image |
| [`src/clib/`](src/clib), [`src/segger_rtt/`](src/segger_rtt) | Arm's small C library, SEGGER's debug console |
| [`include/`](include) | registers and types |
| [`image/`](image/README.md) | puts it together with RT-Thread, and the test in the emulated box |
| `functions*.tsv`, `arm_library.tsv` | [one row per function](../README.md#function-tables) |

```bash
firmware/cfs/image/build.sh ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin ~/.cache/k2-open/cfs0
```

It builds with your system's `clang` and `lld` (23.1.5 and 23.1.7 give the same image), `git` and `curl`. It downloads
RT-Thread and a few files of LLVM.

In `include/cfs0.h` 86 of 93 registers and 143 of 159 bit fields were checked against GigaDevice's GD32F30x User Manual 3.0.
The inserted channels of the ADC, a few option byte names and the slave mode trigger field do not have these names there.

## Compare one function

`tests/firmware/fn_diff/cfs0.sh` calls Creality's version of a function and the one from here with the same arguments, memory
and replies, and compares what both do. `python3 -I tests/firmware/cfs0_names.py IMAGE` shows that every byte of code in
Creality's image belongs to a function in the tables.

It counts instructions with a plugin, and most systems' `qemu-arm` is built without plugins. Build it once, in the
root of this repository. It takes about three minutes on four cores, and the archive can go afterwards:

```bash
curl -O https://download.qemu.org/qemu-11.1.3.tar.xz
echo "5a8289c7940dc77d3873c81a6c29ba3afe1446fc9d36e77fa1658cdbecb84b22  qemu-11.1.3.tar.xz" | sha256sum -c
tar xf qemu-11.1.3.tar.xz -C ~/.cache && mkdir -p ~/.cache/qemu-arm
(cd ~/.cache/qemu-arm && ../qemu-11.1.3/configure --target-list=arm-linux-user --enable-plugins --disable-docs --disable-tools && ninja qemu-arm)
cc -shared -fPIC -O2 -I ~/.cache/qemu-11.1.3/include/plugins $(pkg-config --cflags glib-2.0) \
  -o ~/.cache/qemu-arm/insn_cap.so tests/firmware/fn_diff/insn_cap.c
export K2_QEMU=~/.cache/qemu-arm/qemu-arm K2_INSN_CAP=~/.cache/qemu-arm/insn_cap.so
tests/firmware/fn_diff/cfs0_selftest.sh ~/.cache/cfs0_selftest   # its own test
```

## Arm's C library

Creality's image has 141 functions of it, 14 KB. 42 are written here and compared one by one ([`src/clib/`](src/clib)), and
the image built here takes 36 of them. For the rest 73 have other code in their place: the start-up, `printf` and the reading
of numbers are in [`image/port/`](image/port), the arithmetic of doubles and the 64-bit division come from LLVM. The 32 left
out open and close files, raise signals or choose a locale, which nothing here needs. [`arm_library.tsv`](arm_library.tsv)
says it for each.

`tests/firmware/clib_edges.sh` calls both on 186 edge values. 27 give another result:

- **Reading a number with `atof`:** the last digits can differ from 16 digits or a power of ten above 22 on. `inf`, `nan` and
  hexadecimal numbers are read as 0. Only two commands of the debug console use it.
- **Doubles below 2.2e-308:** Arm's library makes them 0, LLVM keeps them.
- **`printf`:** the same for the conversions the box uses (`%d`, `%02d`, `%02x`, `%c`, `%s`). Creality's knows only `d`, `x`,
  `c` and `s`, so `%u` or `%ld` print a letter there and a number here.
- **64-bit division by 0:** other quotient and rest. The one place that divides so never has a 0.

## States

```
 idle -- 10 stage 0..7, 11 --> feeding or pulling -- done --> idle -- 04 print --> print, follows the extruder
   ^                                  |                                                |
   |                                  v                                                v
   +------------ 04 idle ---------- error <--- filament ends, wheel stands still ------+
   |
   +-- filament inserted --> taking it in, reading its tag --> idle
```

[Protocol](../../docs/cfs/protocol.md) says what each stage does, and what leads out of the error state.

## Bugs in Creality's version

[What goes wrong in the box](../../notes/issues/cfs_firmware.md), the worst first, with what you can do about it. The source
here does the same on purpose.

## Notes

[What moves the filament, step by step](../../notes/cfs_feed.decode.md), [sensors and other
parts](../../notes/cfs_peripherals.decode.md), maps of the images: [CFS](../../notes/boards/cfs0_153.md), [CFS
Pro](../../notes/boards/cfs6_000.md)
