# CFS image

**Risk: do not write it to your box.** If a write breaks off and the box stays silent, there may be no way back without a
soldering iron: only the debug port on its board is left (PA13, PA14).

**Way back,** if it is in your box and the box answers: [the steps](#the-way-back).

This folder builds one image of the CFS box's main board from the source here and the open RT-Thread, and compares how it
runs with Creality's in an emulated box.

## Build

```bash
firmware/cfs/image/build.sh ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin OUT
```

It needs `clang`, `lld`, `llvm-objcopy`, `git`, `curl` and `python3`. LLVM 23.1.5 and 23.1.7 give the same image. What goes
in:

| Part | From |
|---|---|
| RT-Thread 5.0.2 | downloaded at commit `4fc88fa8` |
| 64-bit division, double arithmetic | a few files of LLVM's run-time library, downloaded |
| drivers of the GD32 | RT-Thread's, with `rtthread/cfs0_bsp.patch`: `uart0` on PD5 and PD6, the bus port at 230400 baud with a DMA receive flag, five PWM channels, a hardware timer at priority 1 |
| configuration | `port/rtconfig.h`. Each value was read from Creality's image and names its address |
| start-up, vectors, header, tick, heap, console, stand-ins for Arm's C library | `port/` |
| the application | [`../src/`](../src) |
| key tables | your own image, by `gen_aes_keys.py` and `gen_des_fm15_data.py` |

`OUT/cfs0.bin` is the image, 139,100 bytes. Creality's has 175,672.

| Address | Content |
|---|---|
| `0x08003000` | vectors |
| `0x08003200` | [header](../../README.md#image-header): version `cfs0_900_000`, checksum, length |
| `0x08003220` | code, constants, start values |
| `0x20000000` | the application's data, at the addresses it has in Creality's image. `ram_layout.py` takes them from the function tables |
| `0x20006ee8` | the kernel's data, the start-up stack, the heap |

The updater looks for the file as `cfs0_050_G32-cfs0_900_000.bin`. `cfs0.ld` fails the link when the header or an object is
not at its address, or when the image gets longer than Creality's.

## Compare

```bash
python3 -I firmware/cfs/image/box_check.py CREALITYS_IMAGE OUT NEW_FOLDER
```

Both images run in the emulated box. `tests/emulator/renode/box_host.py` plays the printer: it finds the box and gives it an
address, asks what Klipper asks, loads slot A to the nozzle, prints for 12 s, cuts and unloads. A run repeats to the byte.

- Every answer equals Creality's to the byte. It starts within 10 ms or 2 % of Creality's delay, whichever is more. A reading
  of the measuring wheel is within 2 mm. The delay of the first answer is random and only has to stay in its range.
- Threads with their stacks, priorities and time slices, the tick and the interrupt priorities are read from both running
  images and are equal.
- `config_mutants.sh` breaks the configuration on purpose (tick rate, timer thread, main stack) and expects the comparison to
  fail for that reason.

## In a real box

A box with the bootloader `cfs0_050_G32` takes the image from Creality's own updater, in 11 s at a start. It then answers as
fast as with Creality's image, reads the tags of its spools, loads a slot, feeds it, pulls the filament back and loads the
next one.

The image writes one page of the chip's flash, the settings at `0x0807f800`, as Creality's does, and holds no code for the
chip's option bytes.

## The way back

**Putting Creality's file back is not enough.** Creality's updater writes a box only when `version.json` asks for a higher
number than the box has, and this image has a higher one than any of Creality's (900000 against 153). A system update does
not help either: its number is lower too, and files you put into the folder stay on top of the new ones. So go back before a
system update.

With the printer idle, over ssh, on firmware `1.1.7.0` to `1.1.8.2`:

1. Creality's file in, the one built here out, and a number above both:

   ```bash
   cd /usr/share/klipper/fw/cfs
   rm cfs0_050_G32-cfs0_900_000.bin
   cp /rom/usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin .
   sed 's/"cfs0_000_153"/"cfs0_999_999"/' /rom/usr/share/klipper/fw/cfs/version.json > version.json
   sync
   ```

   Exactly one file may begin with `cfs0_050_G32`. With two of them, also a backup copy, nothing is written.
2. Switch the printer off, wait ten seconds, switch it on, and leave it on until the screen is up. The write runs in the
   first minute.
3. `grep -E 'cfs|failed' /tmp/mcu_update.log` has to say `will update: cfs0_050_G32-cfs0_000_153` and `dev [cfs], update:
   ok`, and the slots have to be on the screen's CFS page again. If a line says `failed`, or the slots are not there, do step
   2 again: the image may have arrived damaged although the log says `ok`, and as long as the number is raised every start
   writes it anew. **Do not go on to step 4 before that is right.** After step 4 nothing writes the box again.
4. Your two copies out, so that Creality's own files show again. **Without this step the box is written again at every
   start,** and the copies would cover the files of a later system update:

   ```bash
   rm /overlay/upper/usr/share/klipper/fw/cfs/version.json
   rm /overlay/upper/usr/share/klipper/fw/cfs/cfs0_050_G32-cfs0_000_153.bin
   sync
   ```

   Then switch the printer off and on once more.

A box that no longer answers the updater cannot be brought back this way.

## Limits

- The heap is smaller than Creality's.
- The emulated box has no tag, no display and no secure element. Code behind them runs only as far as "nothing answers".
- `printf` and reading numbers follow the C standard for what the console commands use, not Arm's library in every corner.
- `EXTI` lines, ADC and PWM are compared through the filament model, not register by register.
