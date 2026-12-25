# How to test it

All of this runs on your PC, against emulated boards or in an emulated machine. `WORK` is the folder that `linux/run.sh` made,
such as `~/.cache/k2-open/system`, and `NEW_FOLDER` one that does not exist.

The emulated printer needs a PC with little else to do. On a busy one let it run slower than a real printer, with
`K2_BOOT_SCALE=1 K2_BOOT_PACE=0.12` in front of the command: [slow motion](../tests/emulator/time.md).

## The system

### No compiled file of Creality's

```bash
podman export $(podman create localhost/k2-system true) | python3 linux/stock_files.py ~/k2-firmware/1.1.8.0/rootfs linux/open_files.txt
```

This looks at every file of the system that Creality's image has too. Each one has to come from Debian's own packages or from
the list of Klipper's readable files, and none may be left over.

### The modules from here

```bash
linux/test_run.sh WORK
```

It takes away each of the six modules in turn. Klipper then must not start, and must name the one that is missing.

### Without the boards

```bash
K2_BOOT_RS485= K2_BOOT_CFS= linux/run.sh WORK
```

Klipper has to give up with `key798` for all five motors, and the command ends with exit status 1.

### First contact

```bash
linux/run.sh WORK
```

At the end of every run `first_contact.py` asks the boards for their versions and changes nothing. `first_contact.txt` in the
run's folder has to say `ok` seven times: for the main and the nozzle board, the four motor boards and the CFS box. In slow
motion this takes about 14 minutes.

### Without Creality's image

```bash
K2_ROOTFS=/none linux/run.sh NEW_FOLDER
```

This builds the system from what Creality has published, so with an older Klipper and older firmware on the emulated boards.

### The update tools

```bash
K2_FLASH_SYSTEM=$(cat WORK/image) python3 tests/flash/capture.py mcu_util_peer NEW_FOLDER | diff - tests/recorded/mcu_util.peer.txt
```

This holds `mcu_util` against a recording of Creality's, with simulated boards. The same works for `mcu_util_485_peer` and
`mcu_util_485.peer.txt`. What differs is memory addresses in debug lines, one number that [Creality's tool never
sets](../programs/flash_tools.md), and the C library's words for a crash that Creality's tool has too.

## Creality's servers and the touch screen

### The servers beside Klipper

```bash
K2_BOOT_BUS_RECORD=RUN linux/run.sh ~/.cache/k2-open/system-services
```

`RUN` is the folder of an earlier run with all boards. The screen has to show its first page and open another one at a touch.

### The pages of the screen

```bash
SYSTEM=$(cat ~/.cache/k2-open/system-services/image) LANGUAGE=1 tests/display_server/pages_diff.sh - NEW_FOLDER
```

Home, files, move, CFS, settings, start, print and a fault have to be the same pictures as in Creality's system, with the
same messages. `LANGUAGE` goes from 0 to 10.

### A factory reset

`linux/reset_check.py` checks that a factory reset from the screen leaves a system that starts again. Its first lines say how
to call it.

### Wi-Fi without the closed library

```bash
linux/wifimg/selftest.py PROBE
```

`wifimg.c` scans, joins, leaves and saves networks through `wpa_supplicant`. The test plays a made-up one.

## The disk and the kernel

### The disk

```bash
linux/test_disk.sh WORK KERNEL_WORK SSH_KEY
```

[kernel/](kernel/README.md) says what comes before. The test starts the disk in an emulated machine and looks at

- the services, under systemd and with `k2-printer`
- the way back to the other slot, and the settings for the next start
- the text of a start on the screen and in a file
- picture, touch and the other touch chip
- the buzzer
- Wi-Fi
- Creality's screen program and its Wi-Fi page
- both cameras
- USB sticks for sound and Bluetooth

Klipper ends its start with `key343` there, because the machine has no main board. When the PC is busy, the test can end with
"the machine without the guest's folder did not write its log": Linux waits 90 seconds for its disk and then goes on without
it. Run it again when the PC is quiet.

### The device tree

```bash
linux/kernel/tree_check.py IMAGE ~/k2-firmware/1.1.8.0/rootfs KERNEL/k2plus.dtb
```

It compares addresses, interrupts, pins, speeds, the memory that has to stay free and the voltages with the tree in
Creality's kernel. `IMAGE` is Creality's update image.

## What the emulator cannot show

- the Wi-Fi chip, a real camera and the light of the screen
- the power of the boards, and that the chip restarts a system that hangs
- the printer's own boot loader, whose place a script takes
- filament, the forces at the bed, and real timing
