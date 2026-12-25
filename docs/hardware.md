# Hardware

One small Linux computer runs everything: Klipper, the screen, the network and Creality's servers. This page says what a
Linux of your own has to bring up for the printer to work. All heaters, fans, motors and sensors are on the boards behind the
serial ports. Where each fact was read, with addresses, is in the [notes](../notes/hardware.md).

[`linux/`](../linux/README.md) has a Debian that does the part below "What a print needs".

| | |
|---|---|
| processor | Allwinner T113, two Cortex-A7 cores, 32 bit, NEON |
| memory | 512 MB |
| storage | 32 GB eMMC |
| kernel | Linux 5.4.61 of the chip vendor. Its configuration can be read from the update image |
| network | 100 Mbit cable, Wi-Fi 2.4 and 5 GHz |
| graphics chip, sound card | none |

## What a print needs

| What | Where | For |
|---|---|---|
| serial port `/dev/ttyS2`, 230400 baud | `uart2`, PC0 and PC1 | main board |
| serial port `/dev/ttyS3`, 230400 baud | `uart3`, PB6 and PB7 | nozzle board, and the extruder's motor behind it |
| serial port `/dev/ttyS5`, 230400 baud | `uart5`, PB4 and PB5 | [RS485 bus](rs485.md): CFS, motors, belts, tag reader. It has no pin for the direction |
| power of the boards | PE12, low is on. They also run while the pin is an input | all boards. `mcu_reset.sh` switches it off for 2 s |
| I2C bus `/dev/i2c-1`, 400 kHz | `twi1`, PG8 and PG9 | the EEPROM where the position is saved for a power loss, through `klipper_mcu` |
| the second processor core | `taskset 0x2` | Klipper. Keep everything else on the first one |

The same three ports write the boards' firmware, the first two then at 115200 baud ([updates](updates.md)). Creality's update
script also wants `/dev/ttyS4` to exist, although nothing is connected to it on this model.

**Two things that cost others a lot of time**, found by [OpenK2OS](https://github.com/sjkelly/OpenK2OS) and
[K2-Mainline](https://github.com/KAZE-Drones/K2-Mainline):

- On a current kernel the clock of the serial ports (APB1) has to be raised to 100 MHz. On the 24 MHz that the boot loader
  leaves, 230400 baud is 7 % off and no board answers.
- After power-on the boards wait about 15 s in their bootloaders. One of five motor boards answered at first, all five when
  Klipper started 30 s after power-on.

## Start and storage

The chip loads boot0 from the eMMC, boot0 loads U-Boot, U-Boot picks system A or B and starts the kernel. **Keep the boot0
and U-Boot that are on the printer.** They set up the memory and the panel, and pass the network addresses to the kernel. If
you replace them, you have to do all that yourself, and a mistake leaves a printer that does not start.

| Partition | Size | Content |
|---|---|---|
| `boot-resource` | 8 MB | not mounted |
| `env`, `env-redund` | 1 MB each | U-Boot's settings |
| `bootA`, `bootB` | 16 MB each | kernel of system A and B |
| `rootfsA`, `rootfsB` | 300 MB each | system A and B, read-only |
| `dsp0` | 1 MB | probably the image of the DSP. Nothing uses it |
| **`private`** | 16 MB | **data of this one printer. Never overwrite it** |
| `rootfs_data` | 256 MB | changes to the system |
| `rvA`, `rvB`, `rv_data` | 32, 32, 64 MB | not known |
| `UDISK` | 28 GB | `/mnt/UDISK`: settings, calibration, G-code files |

At every start Creality's system formats `UDISK` without asking if it does not look like ext4.

A watchdog runs from the start. A program that opens `/dev/watchdog` has to answer it within 15 s.

## USB, screen, camera, sound

None of this is needed to print.

| What | Where |
|---|---|
| screen, 480 x 800 | `/dev/fb0`. See [touch screen](touch_screen.md) |
| backlight | PWM 5 on PF6, 10 kHz, and PF0 as switch |
| touch | I2C `twi3`, PE16 and PE17, interrupt PE15, reset PE14 |
| buzzer | PWM 6 on PF4. `beep.sh SECONDS` runs it at 4 kHz |
| chamber camera | USB, `/dev/video0` and `video1` |
| nozzle camera | USB behind a hub. Power on PF2, low is on |
| USB stick | power on PG18, low is on. PF5 holds the hub in reset |
| Wi-Fi | Broadcom chip on SDIO, driver `bcmdhd`, on a current kernel `brcmfmac`. The firmware file comes from the printer. PG15, PG16, PG10 and PG11 are its power, wake and clock lines |
| network cable | GMAC, reset of its chip on PE11 |
| light on the board | PG6 |
| console | `ttyS0`, 115200 baud |

## Kernel options

For a vendor kernel of the 5.4 line that does what Creality's does: `SERIAL_SUNXI`, `MMC_SUNXI`, `I2C_SUNXI`, `I2C_CHARDEV`,
`GPIO_SYSFS`, `PWM_SUNXI_GROUP`, `PWM_SYSFS`, `DISP2_SUNXI`, `RTC_DRV_SUNXI`, `SUNXI_WATCHDOG`, `SUNXI_THERMAL`,
`SUNXI_GMAC`, `USB_SUNXI_*`, `USB_VIDEO_CLASS`, `USB_STORAGE`, `SQUASHFS`, `OVERLAY_FS`, `EXT4`, `VFAT`, `EXFAT_FS`. It has
`HZ=100` and `PREEMPT=y`.

For a current kernel, [`linux/kernel/`](../linux/kernel) builds Linux 6.18 with a device tree for this board.

## In this order

1. Boot with the printer's boot0 and U-Boot, and mount your storage.
2. PE12 low, so that the boards have power. Wait 30 s.
3. The three serial ports and `/dev/i2c-1`, then `klipper_mcu`, then Klipper on the second core.
4. Network, by cable first.
5. USB, screen, touch and buzzer if you want them.
