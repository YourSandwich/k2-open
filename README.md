# k2-open

Creality ships much of the K2 Plus software without its source. This repository has that source, rewritten from the files on
the printer: the Klipper modules, the firmware of the boards and the CFS, and the programs behind the screen, the phone app
and the cameras.

It is written to match firmware `1.1.8.0` function by function, bugs included. So you can read what your printer does,
change it, or replace it.

> **This is not from Creality, and Creality does not support it.** What you put on a printer from here can stop it or spoil a
> print. A board you flash can be dead for good. It may cost you the warranty.

## What brings you here?

| | Go to |
|---|---|
| My print stopped, or there is a number on the screen | [Errors on the screen](docs/errors.md) |
| I want to know what goes wrong with a K2 Plus | [Known problems, and what you can do](notes/issues/README.md) |
| I want to know what the printer sends to Creality | [The cloud](docs/cloud.md) |
| I want to understand how the printer works | [How the printer works](docs/README.md), then [the CFS](docs/cfs/README.md) |
| I want to change something on my printer | [Build it](docs/building.md), then [put it on](install/README.md) |
| I want to flash the motors or another board | [Flash the boards](docs/flashing.md) |
| I want my own Linux on it | [Debian on the K2 Plus](linux/README.md) |
| I want to write better firmware | [What to do differently](notes/issues/better.md) |

## How the printer fits together

```
 touch screen     phone app     your network
       └──────────────┼──────────────┘
                master-server                    starts prints, shows errors
                      │
                   Klipper                       plans every move
       ┌──────────────┼──────────────┐
  main board     nozzle board     one shared cable
  motors, bed,   nozzle heater,   CFS boxes, belts,
  fans           strain gauge     spool holder, motor settings
```

Everything above the boards runs on a small Linux computer. Each part has [its own page](docs/README.md#the-parts).

## What is in here

<!-- table: progress -->
| Part | Rewritten |
|---|---|
| [Klipper modules, move planner, C library](klipper/) | 7 of 7 |
| [Firmware of the boards and the CFS](firmware/) | 6 of 6 boards |
| [Firmware of the CFS Pro](firmware/cfs_pro/) | 1 of 1 |
| [The four servers](programs/): prints, touch screen, network, phone app | 8,178 of 8,178 functions |
| [Cloud library](programs/cloud/) | 557 of 557 functions |
| [Cameras](programs/camera/) | 613 of 613 functions, 98 % of the code |
| [AI checks](programs/ai/), flow and pressure tests | 347 of 347 functions, 99 % of the code |
| [Touch panel drivers](programs/touch-drivers/) | 1 of 1 |
| [Small services and tools](programs/) | 16 of 16 |
<!-- end -->

The missing few percent are [two small parts](docs/testing.md#two-parts-out-of-your-image). The build takes them from
Creality's image, like the pictures and fonts of the screen, the trained networks and the keys.

## What was tested

Every part was compared with Creality's own file, and many match it to the last byte. On top of that:

| Part | Tested on |
|---|---|
| Klipper modules, main board, nozzle board | a real K2 Plus, three weeks of prints |
| 22 programs: servers, cameras, cloud | a real K2 Plus, almost five hours of one print |
| CFS firmware | a real CFS: read a spool's tag, loaded, and fed the same print up to its first change of filament |
| Tag reader at the spool holder | a real K2 Plus: starts and reports its version |
| Motor boards of X, Y and Z | a real K2 Plus: homes the printer and moves all three, the same as with Creality's firmware |
| Motor board of the extruder | an emulated printer: starts |
| Belt boards | an emulated printer |
| [Debian](linux/README.md) | an emulated printer: starts and heats |
| The installer | a copy of the printer's system on a PC |
| CFS Pro, touch panel drivers, AI checks, Wi-Fi, updates | compared with Creality's files |

[How everything was tested](docs/testing.md) has the commands.

## Build it on your PC

You need x86-64 Linux with `podman`, `qemu-user-static`, Rust and [a few tools](docs/building.md#what-you-need).

```bash
git clone https://github.com/YourSandwich/k2-open && cd k2-open && ./build.sh --all
```

This takes about 20 minutes on four cores and 3.3 GB. It downloads Creality's image, builds the files into `build/` and
compares them with Creality's. It touches nothing but your PC.

## Put it on your printer

**It does not make the printer better.** The programs do the same as Creality's. You get files you can read and
[change](docs/building.md#change-something).

Before you start:

1. **Check the version** on the screen: Settings, "About this printer". `1.1.8.0` fits. With `1.1.8.2` use `put klipper` and
   nothing else, and stay on that version. Older versions do not work.
2. **Read [the installer's page](install/README.md)** and make the USB stick that brings Creality's files back. Run the
   installer once against [the copy of the printer on your PC](tests/install/README.md).
3. **Stay next to the printer** for the first start and the first print. The Klipper modules move motors, heat and cut.

```bash
install/install.sh PRINTER look    # changes nothing: do the files fit?
install/install.sh PRINTER put     # 29 files go in. Switch off, wait ten seconds, switch on
install/install.sh PRINTER check   # changes nothing: does everything run?
install/install.sh PRINTER back    # Creality's files run again. Switch off and on
```

**Run `back` before every update from Creality.** Otherwise the old files cover the new system.

**An overheating sensor does not stop a board,** except on the older main board `mcu0_130`. Creality's firmware works like
that on your printer today, and so does this one. [Known bugs](docs/bugs.md) has more.

## Flash the boards

`install.sh` does not touch the boards. The motors of X, Y and Z have a script of their own:

```bash
install/motors.sh PRINTER look     # changes nothing: does it fit?
install/motors.sh PRINTER put FILE # the next start writes the four motor boards
install/motors.sh PRINTER state    # changes nothing: whose firmware is on them?
install/motors.sh PRINTER keep     # if you like: it stays, and nothing brings Creality's back by itself
install/motors.sh PRINTER back     # the next start writes Creality's
```

**Read [Flash the boards](docs/flashing.md) first,** also for the main and nozzle board. Some boards cannot be written again
once they are damaged. Leave the belts, the tag reader and the CFS boxes alone.

## License

GPL-3.0, with [exceptions](docs/origins.md). There is no closed file from Creality in here.
