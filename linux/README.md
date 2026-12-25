# Linux for the printer

The K2 Plus runs on Creality's own Linux. This folder builds the same thing on Debian 12: Klipper with the modules from here,
Moonraker and Fluidd, from source and without any compiled file of Creality's. It starts the result against emulated boards,
so you can look at the whole printer on your PC.

In the emulator Klipper is ready with all five motors and a CFS box, and heats. [How to test it](checks.md).

| You want | Read |
|---|---|
| to try it on your printer | [ON_THE_PRINTER.md](ON_THE_PRINTER.md): every step with what it may damage |
| a kernel for the board, and what others found out | [kernel/](kernel/README.md) |
| Creality's touch screen and servers on Debian | [servers.md](servers.md) |
| only the Debian image, for another Klipper | `linux/build.sh --base WORK` stops after Klipper's packages, `--web WORK` after Moonraker and Fluidd. The id of the image is in `WORK/image` |

## Start it

You need `podman`, `qemu-user-static`, `git`, Rust with the target `armv7-unknown-linux-gnueabihf`, 8 GB of free memory and
Renode 1.17.0 ([where to get it](../tests/emulator/README.md)).

```bash
linux/run.sh --web ~/.cache/k2-open/system      # builds, starts the printer and shows Fluidd on http://127.0.0.1:4408
linux/run.sh ~/.cache/k2-open/system            # starts it, prints one line about how it went, and ends
```

The last line of the second form, wrapped for this page:

```
Debian 12 armhf: ready with its motors, its CFS box answered 20 times in 20 s; klippy stopped, 7 boards answered first_contact.py
  | klippy 1.1.8.0, its open files and the programs of the motor boards and the CFS from your firmware image
  | log: /home/you/.cache/k2-open/system/run.XXXXXX/klippy.log
```

If something does not start, the line says why, and the command ends with exit status 1. Without the [firmware
image](../docs/building.md#what-you-need) it takes the older Klipper and board firmware that Creality published.

- **`key560`, "Lost communication", means that your PC is too busy.** An emulated board fell too far behind. Run it again
  with less going on, or [in slow motion](../tests/emulator/time.md).
- **All boards together take 8 GB of memory.** `K2_BOOT_BUS_RECORD=RUN` plays the motor boards and the CFS from the bus logs
  of an earlier run, RUN being its folder, and needs 4 GB. Then nothing moves, and the boards are not asked again at the end.
- **Every [option of the emulated printer](../tests/emulator/options.md) works here too.** `K2_BOOT_CFS=` takes the CFS away,
  others add sensors, heat or homing.
- The container has no network. Its page reaches your browser through a file, and only your PC can open it.

## What is in it

| Part | Source |
|---|---|
| Debian 12 armhf, Python 3.11 | Debian's archive as of 2026-12-15 |
| Klipper, its configuration, `klipper_mcu` | Creality's public [K2_Series_Klipper](https://github.com/CrealityOfficial/K2_Series_Klipper) without its compiled files, and over it the newer open files from your firmware image |
| Creality's closed modules | [`klipper/`](../klipper/README.md). The move planner and the C library are compiled, the other five run as Python |
| Moonraker 0.10.0, Fluidd 1.36.2, nginx | their own releases, and Debian. Settings in [`web/`](web) |
| `mcu_util`, `mcu_util_485` | [`programs/`](../programs/flash_tools.md). Nothing starts them by itself |
| firmware of the emulated boards | main and nozzle board from Creality's public repository, the same bytes as built here. Motors and CFS from your firmware image |

**The page has no password,** like Creality's: whoever reaches port 4408 can move and heat the printer. `web/moonraker.conf`
lets in private networks only.

## Good to know

- **The published Klipper is older than the one on the printer.** 41 files differ, see [Klipper's open
  files](../docs/klippy_files.md). With `K2_ROOTFS` at version 1.1.8.0 or 1.1.8.2 the build takes the newer ones. Without it,
  `klippy.patch` adds what the modules need.
- **There are two configurations for the K2 Plus.** This is the one for structure version 0, `F008_CR0CN240319C13`. A printer
  with structure version 1 uses `F008_CR0CN240319C13_1`.
- **Debian 12 and not 13,** because Python 3.12 has no `configparser.readfp` any more. NumPy 1.24 has no `np.int` any more,
  `heaters.py` is patched for that.
- **Moonraker wants newer packages than Debian 12 has.** With Debian's it starts and loads everything used here. MQTT, LDAP,
  notifications, GPIO and the network announcement are off.
- **Input shaper calibration** has its spectrum from `services/calc_psd`, which asks Klipper's own functions; Creality's
  program of that name is their translation. On the same made-up samples the two differ by less than 1 part in 10^12.
- **The buzzer's script and the camera programs** come with `linux/build.sh --services` ([servers.md](servers.md)). Without
  them Klipper writes a line into its log and continues.
- **Debian and not Buildroot,** because every part is one `apt-get` away and anybody can repeat the build from the dated
  archive. Buildroot would be smaller and start faster, but needs a cross-built Python with NumPy first. The programs, their
  folders and their order would be the same.

## On another distribution

The order does not depend on the distribution. Each program has a start script in `/usr/lib/k2` ([`start/`](start) here) that
any init can call:

| # | Script | What | Waits for |
|---|---|---|---|
| 1 | - | data folder `/mnt/UDISK` (Klipper also looks for it at `/usr/data`) | the disk |
| 2 | `boards-on` | power of the boards: pin PE12 low, then 30 s for their own start (Creality does this after step 3, when the boards already run) | - |
| 3 | - | update of the boards' firmware with `mcu_util` and `mcu_util_485`, while nothing else uses the serial ports. By hand: nothing here calls them | 1 |
| 4 | `host-mcu` | `klipper_mcu -r`: the printer's own processor as an MCU, for the EEPROM on `/dev/i2c-1` | 1, 3 |
| 5 | `klippy` | Klipper, with its socket at `/tmp/klippy_uds` | 4, and the motor boards awake |
| 6 | `moonraker`, `web` | Moonraker, then nginx with Fluidd on port 4408 | 5; both ask again until it is there |
| 7 | `master-server`, then `audio-server`, `wifi-server` and `display-server` | Creality's own servers and the touch screen, only in an image of `linux/build.sh --services` | 5; `master-server` asks once a second until Klipper is there, `display-server` waits for `master-server` |

For systemd there is one unit per script (`services/k2-*.service`). Any other init calls `k2-printer start` and `k2-printer
stop` (`services/k2-printer`): it runs the same scripts in the same order. A program that ends is started again by systemd
and not by `k2-printer`.
