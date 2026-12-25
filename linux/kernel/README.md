# A kernel and a disk for the printer

Mainline Linux and a Debian disk for one of the printer's two slots. [ON_THE_PRINTER.md](../ON_THE_PRINTER.md) has the steps
to put them on a printer, with what each may damage.

```bash
linux/kernel/build.sh ~/.cache/k2-open/kernel
linux/disk.sh ~/.cache/k2-open/system ~/.cache/k2-open/kernel ~/.ssh/id_ed25519.pub
linux/test_disk.sh ~/.cache/k2-open/system ~/.cache/k2-open/kernel ~/.ssh/id_ed25519
```

The first command builds mainline Linux 6.18.64 and writes what Creality's boot loader starts, one file for each of the
printer's two slots. The second one makes the root file system for a slot from the built system: systemd, the services above
(Klipper is not enabled: its first start there is yours), network by cable and [Wi-Fi](#wi-fi), ssh for your key alone. The
third one needs `qemu-system-arm` too and starts both in an emulated machine with the printer's processor and **none of its
parts**: it shows that this kernel and this Debian fit together, not that they run on the board.

## What is in this folder

| File | What |
|---|---|
| `openk2os/` | the device tree, the options and three patches of OpenK2OS ([below](#projects-that-run-a-current-kernel-on-this-board)), unchanged: they ran on real printers |
| `k2plus.dts` | what is different here: the buzzer, the power of the USB stick and of the nozzle camera, the reset of their hub, and a slower but safe table for the processor |
| `rtc_days.patch` | the date. Creality counts the days in the clock from 2020 and Linux from 1970, so each would read the other's date 50 years wrong. From K2 Unlocked |
| `tlsc6x.patch` | the touch chip of some printers. Chipsemi's sends its touches in the form of FocalTech's chips, for which Linux has a driver. Written after Chipsemi's own driver and tested with a made-up chip |
| `debian.config` | what Debian needs of the kernel, its text on the printer's screen, and drivers for USB sticks with Bluetooth or sound |
| `tree_check.py` | holds this device tree against the one in Creality's own kernel: addresses, pins, speeds and voltages |
| `emulated.dts`, `emulated_tlsc6x.c` | for the emulated machine alone: the picture's memory, the buzzer's pin, and a made-up touch chip as a module |

**The processor runs at 1104 MHz here, not at 1200.** Creality's table knows two grades of the chip. One may run at 1200 MHz;
the other may not, and needs more voltage at low speed than OpenK2OS gives it. The table here is right for both. Which one you
have says `cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_available_frequencies` on Creality's system: the better one ends
with `1200000`. For that one alone you can take the whole block `&cpu_opp_table` out of `k2plus.dts`.

## Wi-Fi

The chip needs a program of its own maker, Broadcom. `linux/disk.sh` takes it and the module's calibration out of your
unpacked firmware image; neither is in this repository, and a disk with them is not yours to pass on. Raspberry Pi publishes
the program for the same chip in its [firmware-nonfree](https://github.com/RPi-Distro/firmware-nonfree)
(`brcmfmac43456-sdio.bin`).

Debian joins the networks in `/mnt/UDISK/wifi.conf`, a file for `wpa_supplicant`. A copy of Creality's own
`/etc/wifi/wpa_supplicant/wpa_supplicant.conf` will do. While a cable is plugged in, the cable is used.

**Bluetooth is off.** The chip has it, but Creality's device tree switches it off, and the pins that tree names for it carry
the light on the board, a USB line and the EEPROM. A USB stick with Bluetooth is the way that does not depend on this board:
its driver is here, `apt-get install bluez` brings the programs. The same goes for a USB stick with sound and `alsa-utils`;
the printer itself has a buzzer and nothing else.

## What a real printer needs besides

[Hardware](../../docs/hardware.md) lists every device. These matter for a print:

| Need | Known | Missing here |
|---|---|---|
| Kernel, device tree | Allwinner T113-i, 2x Cortex-A7, 512 MiB; Creality's is 5.4.61. Current kernels run on this board (next section) | a start on the board |
| `ttyS2`, `ttyS3`, `ttyS5` at 230400 baud: main board, nozzle board, RS485 bus | pins PC0/1, PB6/7, PB4/5. **The serial clock must be raised** (APB1 to 100 MHz): on the 24 MHz the boot loader leaves, 230400 baud is 7 % off and no board answers. The RS485 port has no direction pin | - |
| Power of the boards | PE12, low is on; the boards also run while the pin is an input. Creality switches it only to restart them | its state right after reset |
| Time for the boards to start | after power-on the boards wait about 15 s for an update before they start their programs (`docs/programs.md`). A fast system must wait for them: one project saw 1 of 5 motor boards at first, and all 5 only when it started Klipper 30 s after power-on | - |
| EEPROM | I2C bus 1, pins PG8/PG9, 400 kHz, needs `i2c-dev`. Without an alias in the device tree a current kernel gives the number 1 to the touch panel's bus (`k2plus.dts` sets both) | - |
| Boot | Creality's U-Boot starts an Android boot image from one of two slots, so a second system can live beside Creality's | - |
| Wi-Fi | an AP6256 (BCM43456) on the printers of both projects below and on one more, Linux driver `brcmfmac`; Creality also carries files for an AP6212A | - |
| Screen, touch, cameras, buzzer | not needed to print; [hardware](../../docs/hardware.md#usb-screen-camera-sound) | nothing, but the screen program and the cameras come only with `linux/build.sh --services` ([servers](../servers.md)) |

## Projects that run a current kernel on this board

This is what their own pages and files say.

| Project | Kernel | System | Worth reading |
|---|---|---|---|
| [OpenK2OS](https://github.com/sjkelly/OpenK2OS) (GPL-3.0) | mainline 6.18.64 and three patches | its own, with a Klipper host in Rust | `kernel/sun8i-t113i-creality-k2plus.dts`, `kernel/k2plus.config`, `patches/kernel/` |
| [K2-Mainline](https://github.com/KAZE-Drones/K2-Mainline) (GPL-3.0) | mainline 6.12 and two patches | Debian 13, upstream Klipper; no CFS | `backups/os_build/`: device tree, config, build scripts, systemd units |
| [k2-unlocked](https://github.com/carmanspb/k2-unlocked) (GPL-3.0) | 6.18.66 | Alpine 3.24, Klipper with its own K2 parts | kernel inputs in `k2-unlocked-platform` |
| [k2-plus-custom-firmware](https://github.com/Jacob10383/k2-plus-custom-firmware) | 6.18, images only | Kalico with its own K2 parts | - |

The serial clock and the motor boards' start time above are their findings (OpenK2OS at `0a1832b9`, K2-Mainline at
`3b51f1a6`).
