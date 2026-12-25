# CFS Pro firmware

**Risk:** this program switches the heaters of the dryer off when something fails. **Do not write a changed one to try
something:** there is no known way back.

The firmware of the CFS Pro, the box that also dries filament. It is another board and another program than the
[CFS](../cfs/README.md): two chambers with heater, fan and sensors, a screen, four feeders and a hub motor.

The build gives Creality's image, byte for byte. Digits and pictures of its screen (10 KB) and the keys of the tags are not
in this repository: the build takes them from the image you downloaded.

What the box does, and when the dryer switches off: [CFS Pro](../../docs/cfs/cfs_pro.md).

## Source

| Folder | Content |
|---|---|
| `src/app/` | the threads and the commands from the bus. `api_heat.c` is the dryer |
| `src/motor/` | feeders, hub, buffer |
| `src/rfid/` | tags, and the chip that reads them |
| `src/screen/`, `src/sensor/`, `src/console/` | the box's screen, the chambers' sensors, the debug console |
| `src/bus/`, `src/hal/`, `src/board/`, `src/runtime/` | RS485 and CAN, drivers of the chip, pins and start |
| `include/` | registers and types |
| `functions*.tsv` | [one row per function](../README.md#function-tables) |
| `cfs_pro.ld`, `link_order.txt` | the place of everything in the image |

The kernel, the chip library and SEGGER's console are not in this folder: the build downloads their published versions.

```bash
firmware/cfs_pro/build.sh gcc-arm-none-eabi-9-2019-q4-major-x86_64-linux.tar.bz2 \
  ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/cfs/cfs6_100_G31-cfs6_236_000.bin OUT
```

The compiler is [Arm's](https://developer.arm.com/downloads/-/gnu-rm), version 9-2019-q4, and has to be downloaded once. The
script compares each function and then the whole image, `OUT/cfs_pro.bin`, with Creality's. Exit code 1 means that something
differs, 3 that a step failed.
