# The printer's main computer, with the evidence for each fact

You need this page when you bring up a Linux of your own on the printer and want the evidence for a fact. The short list is
on [Hardware](../docs/hardware.md).

What the Linux side of the K2 Plus consists of, which program uses each part, and what a Linux built from scratch would have
to bring up to run the printer. What touches the printer's hardware comes first, then the rest. The microcontroller boards
behind it are in `notes/protocol/boards.md`, the update of this side in `notes/system_update.md`.

Read from stock `1.1.7.0` and from one running printer. *Inference* marks what was not shown. Serial numbers, addresses and keys were left out on purpose.

| Mark | Means |
|---|---|
| PKG | the update image: `kernel` (an Android boot image), `uboot` (an Allwinner "sunxi-package"), `sw-description`, `rootfs` |
| RFS | its root filesystem, as `README.md` unpacks it |
| LIVE | read on the running printer: `/proc`, `/sys`, the partition table |
| DTB | the device tree of the running printer |
| PDTB | the device tree in the image: inside `kernel` at 0x51d800 (59915 B), the same bytes in `uboot` at 0x12a000; `uboot` also holds its own at 0xd8f38 |
| STR | the texts inside a program (`strings`) |
| CFG | stock's Klipper configuration, RFS `usr/share/klipper/config/F008_CR0CN240319C13/` |

## 1. What touches the printer's hardware

Every heater, fan, stepper, endstop and probe hangs off the MCUs: CFG's only device on the host itself is the
`[bl24c16f]` EEPROM through the host MCU (`i2c_mcu: rpi`, `printer.cfg:38`). So the SoC's printer-facing hardware is
four UARTs, one I2C bus, one power rail and the host MCU process.

| Interface | SoC resource | Evidence | Who uses it on stock | What a custom Linux must bring up |
|---|---|---|---|---|
| ttyS2, main MCU | uart2 @0x2500800, PC0/PC1 | LIVE tty: `ttyS2 -> 2500800.uart`; pinmux PC0/PC1 `uart2`; IRQ `uart2` active | klippy `[mcu] serial: /dev/ttyS2`, `baud: 230400` (CFG `printer.cfg:16-18`); `mcu_update` `mcu0_serial` (RFS `etc/init.d/mcu_update:282`), flashing with `mcu_util -i` at 115200 8N1 (`notes/protocol/flashing.md`, "The UART protocol") | sunxi UART driver, PC0/PC1 muxed to uart2, 230400 Bd for klippy and 115200 Bd for flashing |
| ttyS3, nozzle MCU | uart3 @0x2500c00, PB6/PB7 | LIVE tty, pinmux, IRQ `uart3` | klippy `[mcu nozzle_mcu] serial: /dev/ttyS3`, 230400 (`printer.cfg:21-23`); `mcu_update` `noz0_serial` (`:284`), and the extruder board behind it (`extruder_update $noz0_serial`, `:361`), flashed by `mcu_util` at 115200 8N1 (flashing.md) | uart3 on PB6/PB7, 230400 Bd for klippy and 115200 Bd for flashing |
| ttyS5, RS485 bus | uart5 @0x2501400, PB4/PB5 | LIVE tty, pinmux, IRQ `uart5`; DTB `uart5_type = <0x02>`, no RS485 or RTS property | `[serial_485 serial485] serial: /dev/ttyS5`, `baud: 230400` (`box.cfg:1-3`); the transport for the CFS and motor buses (motors, belts, RFID, CFS); `mcu_update` `rs485_serial` (`:285`) | uart5 on PB4/PB5, 230400 Bd. How the half-duplex driver turns around is not in the DTB (see Open) |
| ttyS4, "bed0" | uart4 @0x2501000, PB2/PB3 | LIVE tty `ttyS4 -> 2501000.uart`, pinmux PB2/PB3 `uart4`; no `uart4` IRQ at the read (not open) | not in this model's CFG. `mcu_update` names it `bed0_serial` (`:283`) and runs any MCU update only if ttyS2, ttyS3, ttyS4 and ttyS5 all exist (`:287`); for model F008 it then skips bed0 (`skip_bed0=true`, `:295`). Other models' configs use ttyS4 (STR: `F008_CR0CN240319C13_1`, `K1_MAX_CR0CN240110C10`, `PF027_CR0CN250701C10`) | enable uart4 so `/dev/ttyS4` exists, or replace `mcu_update`'s port check (`tests/emulator/README.md`, "Silent ttyS4") |
| MCU power rail | PE12, gpio 140 | LIVE gpio: `gpio-140 sysfs out lo`; RFS `usr/bin/mcu_reset.sh`: "MCU pwr en", 0 = power on, 1 = off, `pwr_rst` = 1 for 2 s then 0 | `etc/init.d/board_init` (S20) runs `mcu_reset.sh enable` (export, out, 0) | drive PE12 low before talking to the MCUs. *Inference*: the rail is already on at reset, since `mcu_update` (S13) talks to the MCUs before `board_init` (S20) claims the pin; not verified (see Open) |
| Host MCU and EEPROM | twi1 @0x2502400, PG8/PG9, `/dev/i2c-1` | LIVE i2c: `i2c-1` with no kernel client; pinmux PG8/PG9 `twi1`; DTB twi1 400 kHz | `klipper_mcu -r` (RFS `etc/init.d/klipper_mcu`, S54, `DEPEND=fstab,mcu_update`) serves `[mcu rpi] serial: /tmp/klipper_host_mcu`; `[bl24c16f] i2c_mcu: rpi, i2c_bus: i2c.1, i2c_speed: 400000` (`printer.cfg:34-40`). klippy logs `record_power_loss_info to eeprom layer:N` during prints | `CONFIG_I2C_CHARDEV`, twi1 on PG8/PG9, and `klipper_mcu` (open klipper: STR also lists `/dev/gpiochip%u`, `/dev/spidev`, `/dev/watchdog`, PWM sysfs) |
| klippy itself | CPU 1 | RFS `etc/init.d/klipper:266-268`: `HOME=/mnt/UDISK`, `taskset 0x2 ... -a /tmp/klippy_uds` | | 2 Cortex-A7 cores (LIVE cpuinfo), klippy pinned to CPU 1 as stock does |

`master-server` opens no tty: its termios calls sit only in
`Control/SerialPort.c`, open an empty path (0x1d0748), and their starter (0xa24f8) has no caller; 0 log lines. The
boards are klippy's and `mcu_update`'s. ttyS1 does not exist (DTB `uart@2500400` disabled); `mcu_util` and
`mcu_util_485` carry `/dev/ttyS1` only as a string (STR) and are called with `-i <port>`.

## 2. Boot chain and storage

- SoC: Allwinner T113 (DTB `/` `compatible = "allwinner,t113_i", "arm,sun8iw20p1"`), 2x Cortex-A7 with VFPv4 and NEON
  (LIVE cpuinfo); 512 MiB DRAM (bootargs `androidboot.dramsize=512`).
- Kernel 5.4.61, built with Linaro GCC 5.3-2016.05 (LIVE version). PKG `kernel` is an Android boot image, header
  version 2, name `sun8i_arm`, kernel 5359896 B at 0x40008000, page 2048, no ramdisk, empty command line, the FDT
  above appended. The kernel body is a gzip zImage (gzip at body+16008); its image (12916924 B unpacked) holds the
  IKCONFIG block (`IKCFG_ST` at 8365800), which unpacks to 132507 B byte-equal to LIVE `/proc/config.gz`
  (`CONFIG_IKCONFIG_PROC=y`). So PKG alone gives a custom kernel the stock config.
- `uboot` is a TOC1 "sunxi-package" with three items (u-boot at 0x800, OP-TEE at 0xe0800, the dtb), per `file`(1).
  U-Boot 2018.07 (bootargs `uboot_message`). boot0 is not in the package: `sw-description` comments its entry out.
- U-Boot builds the live tree from PDTB (`diff` PDTB vs DTB, 74 changed lines): four `/memreserve/` entries, the
  full `bootargs`, the eMMC's tuning values, `sdmmc@4022000` set from `disabled` to `okay`, the boot framebuffer
  (`boot_fb0`, `boot_disp*`), the panel (`lcd_driver_name` `st7701_9bit_spi_tjc_480_800` -> `..._dc_...` from
  `lcm_id`), and a Wi-Fi address property (value not recorded).
- Live bootargs (structure): `console=ttyS0,115200`, `root=/dev/mmcblk0p6`, `init=/init rdinit=/rdinit`,
  `partitions=<name@mmcblk0pN:...>` (14 entries), `cma=16M`, `gpt=1`, `boot_type=2`,
  `androidboot.hardware=sun8iw20p1`, `mbr_offset=1032192`, `disp_reserve=...`, `lcm_id=...`, plus empty or
  device-unique id fields.
- A/B updates (`sw-description`): `kernel` to `bootA`/`bootB`, `rootfs` to `rootfsA`/`rootfsB`, `uboot` as
  `awuboot` every time; U-Boot env keys `boot_partition`, `root_partition`, `swu_mode`, `swu_next`, `version`.
  The printer ran `root=/dev/mmcblk0p6` (rootfsA) at the read.

eMMC (`mmcblk0`, 61071360 sectors of 512 B, 29.12 GiB; GPT). Start and size in sectors (LIVE `layout.txt`), names
(LIVE byname):

| p | name | start | size | MiB | use (evidence) |
|---|---|---|---|---|---|
| 1 | boot-resource | 73728 | 16384 | 8 | not mounted at the read |
| 2 | env | 90112 | 2048 | 1 | U-Boot env (`fw_printenv`/`fw_setenv` in RFS `lib/preinit/79_format_partition`, `etc/init.d/boot`) |
| 3 | env-redund | 92160 | 2048 | 1 | U-Boot env copy |
| 4 | bootA | 94208 | 32768 | 16 | kernel image A |
| 5 | bootB | 126976 | 32768 | 16 | kernel image B |
| 6 | rootfsA | 159744 | 614400 | 300 | squashfs root A, mounted on `/rom` |
| 7 | rootfsB | 774144 | 614400 | 300 | squashfs root B |
| 8 | dsp0 | 1388544 | 2048 | 1 | *inference*: the HiFi4 DSP's image (name; DTB `dsp_rproc`) |
| 9 | private | 1390592 | 32768 | 16 | device-unique data; never read for this map |
| 10 | rootfs_data | 1423360 | 524288 | 256 | ext4 overlay upper on `/overlay` (LIVE mount) |
| 11 | rvA | 1947648 | 65536 | 32 | not mounted at the read; use not decoded |
| 12 | rvB | 2013184 | 65536 | 32 | as rvA |
| 13 | rv_data | 2078720 | 131072 | 64 | as rvA |
| 14 | UDISK | 2209792 | 58861535 | 28741 | ext4 on `/mnt/UDISK`, `rw,sync` (LIVE mount): klippy's `HOME`, configs, gcodes |

The first 36 MiB (sectors 0-73727, before p1), read on the printer:

| Sector | What | Evidence |
|---|---|---|
| 0 | protective MBR (signature `55aa`, entry 0 type `0xee`) | |
| 1-2 | GPT revision 1.0, 92 B header; 14 entries of 128 B from LBA 2; usable LBA 73728-61071326; the primary header names its backup at LBA 61071359 (the last sector), past the head image | names and ranges equal LIVE `layout.txt` |
| 16 | boot0, magic `eGON.BT0`, declared length 40960 B | |
| 256 | a second boot0, same magic and length | |
| 24576 | a TOC1 `sunxi-package`, 1294336 B, not equal to the package's `uboot`; its banner reads `U-Boot 2018.07 (Nov 12 2024 - 13:39:08 +0000)` | *inference*: an older U-Boot left from an earlier firmware; no other version is archived to compare |
| 32800 | a TOC1 `sunxi-package`, 1294336 B, byte-equal to the package's `uboot`; banner `U-Boot 2018.07 (Sep 19 2026 - 06:01:30 +0000)` | the live bootargs' `uboot_message` names this build, so this copy booted |

Mounts at the read (LIVE mount): `/dev/root` squashfs on `/rom`; `/dev/mmcblk0p10` ext4 on `/overlay`; the overlay
(`upperdir=/overlay/upper`) on `/`; `/dev/by-name/UDISK` ext4 on `/mnt/UDISK`; devtmpfs, tmpfs `/tmp`, debugfs on
`/sys/kernel/debug`, configfs on `/sys/kernel/config`, functionfs `adb` on `/dev/usb-ffs/adb`. Preinit
(`lib/preinit`): `79_format_partition` makes `/dev/by-name/*` from the command line's `partitions=` and runs its
format check (`do_check_format`) on `UDISK` and `rootfs_data`; `80_mount_root` runs `resize2fs` and `e2fsck -y` on UDISK;
`81_initramfs_config` mounts the overlay device (`rootfs_data`, else `UDISK`).

## 3. USB

- Two host controllers (DTB, LIVE usb): `usbc0` (OTG manager, `usb_id_gpio` PG7 = `otg_id` IRQ, VBUS regulator PF3
  `usb0-vbus` active low) with `ehci0`/`ohci0` and the gadget `udc`; `usbc1` with `ehci1`/`ohci1`.
- At the read: the USB camera "CREALITY CAM" on `usb3` port 3-1 (ehci0, UVC: `video0`, `video1`), heavy IRQ load on
  `ehci_hcd:usb3`; a "USB2.0 Hub" on `usb1` port 1-1 (ehci1).
- Power and reset lines, RFS `usr/bin/usb_host_5v.sh` (run by `board_init`, S20; LIVE gpio shows them sysfs-owned):
  PF5 (gpio 165) hub reset, 0 = inactive; PG18 (210) "udisk" port power, 0 = on; PF2 (162) "nozzle cam" power,
  set 1 = off at boot. PG17 (209) and PF1 (161) only for model "CR-K1 Max".
- The nozzle camera's power is switched at run time by `usr/bin/nozzle_cam_power.sh on|off` (PF2 0/1), called from
  klippy `extras/load_ai.py` (`nozzle_cam_power_on/off`), `master-server` and `display-server` (strings).
- Gadget: `etc/init.d/adbd` (S80) builds configfs gadget `g1` (`0x18d1`/`0xD002`, "Allwinner"/"Tina") with
  `ffs.adb` and mounts functionfs; the serial number comes from the command line (`androidboot.serialno`).
- Hotplug: `etc/hotplug.d/usb/60-v4l` links the H264 node as `/dev/v4l/by-id/main-*` and the MJPG node as `sub-*`;
  `usb/60-usb-keyboard` links the event node and tells ubus; `block/10-mount` mounts exFAT/NTFS sticks on
  `/mnt/exUDISK` (`ntfs-3g`, `mount -t exfat`); `block/00-media-change` sets `events_poll_msecs` 2000.
- `etc/init.d/refresh_device_status` looks for `/dev/serial/by-id/creality-laser` (a USB laser module);
  `CONFIG_USB_SERIAL_CH341=y`.

Custom Linux: `USB_SUNXI_*` HCI and UDC, EHCI/OHCI, `USB_VIDEO_CLASS`, `USB_STORAGE`, CH341, configfs with `F_FS` if
adb is wanted, and the three GPIOs above set as `usb_host_5v.sh` does.

## 4. Display, backlight, touch

- Panel: `lcd0` (DTB) `st7701_9bit_spi_dc_480_800` as U-Boot sets it; 480x800, `lcd_dclk_freq` 25, `lcd_if` 0
  (*inference*: parallel RGB, as the pin group says), pin group `rgb18@0` (PD0-PD21), `lcd_frm` 1. U-Boot's own tree (`uboot` at 0xd8f38) has five
  panels with the numbers it asks them for: `tjc` 54 01 01, `tjc_lc` 54 01 02, `gc9503cv_ue` 95 04, `dc` dc 43 48, `tjc_lc6` 54 01 04. One
  printer says `lcm_id` `st7701_9bit_spi_dc_480_800` and `disp_reserve` `1536000,0x5c91f000`. The kernel carries three ST7701 drivers
  (`CONFIG_LCD_SUPPORT_ST7701_9BIT_SPI_TJC_480_800`, `..._TJC_LC6_...`, `..._DC_...`). `lcd_gpio_0..4` are PE13,
  PB11, PB10, PB12 (active low), PB9; *inference*: the panel's 9-bit SPI init lines and reset, bit-banged by the
  driver. LIVE pinmux lists PD0-PD22 and PB8-PB12 as UNCLAIMED; *inference*: the sunxi display driver sets its pins
  without claiming them.
- Backlight: `lcd_pwm_ch` 5 (PF6, pin group `pwm5@0`), `lcd_pwm_freq` 10000 Hz, `lcd_pwm_pol` 1, enable `lcd_bl_en`
  PF0. LIVE has no `/sys/class/backlight` device. RFS `usr/bin/brightness.sh` sets the level through debugfs
  (`/sys/kernel/debug/dispdbg`: `setbl` / `getbl` on `lcd0`, 0-255), and so does `usr/bin/screen.sh` (STR).
- Framebuffer `/dev/fb0`, `/dev/disp`, `/dev/g2d`, `cedar_dev`, deinterlace (LIVE dev). `display-server` opens
  `/dev/fb0`, `/dev/input/event0`, `/dev/input/by-id/usb_keyboard` (STR).
- Touch: twi3 @0x2502c00 (PE16/PE17; LIVE pinmux shows both as `gpio_in`, *inference*: the
  driver's idle `sleep` pin state) with two controllers in the DTB, Goodix `gt9xxnew_ts` at 0x14 and `tlsc6x` at
  0x2e (irq PE15, reset PE14). Both modules load (`etc/modules.d/touchscreen-*`, LIVE lsmod); only `gt9xxnew_ts`
  registered an input (`input0`, `event0`). *Inference*: this printer's panel has the Goodix part and `tlsc6x` serves
  the other panel. An edge IRQ named `PA3_EINT` counted 611 at the read; its owner is not named in the read.

Custom Linux: sunxi `DISP2` with the `st7701_9bit_spi_dc` panel, PWM5, `GT9XXNEW` (and `TLSC6X` for the other
panel), evdev; debugfs only if `brightness.sh` stays.

## 5. Camera, video, AI

- The camera is the USB one (section 3); the SoC's CSI (`vind@5800800`) is disabled in the DTB.
- Users (STR): `cam_app` and `cam_sub_app` (`/dev/video0`), `cam_util` (libusb control of the camera, its
  firmware tool), `ai_capture` / `libai_capture.so` (`/dev/g2d`), `webrtc` (S97), the ncnn YOLO libraries. Video
  encode uses the Cedar engine (`/dev/cedar_dev`).

## 6. Network

- Wi-Fi on SDIO: `sdmmc@4021000` (sdc1, PG0-PG5), Broadcom `bcmdhd.ko` (`etc/modules.d/net-broadcom`, LIVE lsmod).
  Kernel defaults `CONFIG_BCMDHD_FW_PATH="/lib/firmware/fw_bcm43438a1.bin"`, `..._NVRAM_PATH=".../nvram_ap6212a.txt"`;
  `/lib/firmware` also holds `fw_bcm43456c5_ag.bin` and `nvram_ap6256.txt`. *Inference*: two module variants (AP6212A,
  AP6256). Lines (LIVE gpio): `wlan_regon` PG15, `wlan_hostwake` PG10 (IRQ `bcmsdh_sdmmc`), `bt_rst` PG14, `power_en`
  PG16 (out high, kernel-owned), 32 kHz clock out on PG11 (`clk_fanout1`, rfkill).
- Wi-Fi userland: `wifi-server` (RFS `usr/bin`, 128368 B) reaches the chip only through `lib/libwifimg-v2.0.so`
  (NEEDED `libnl-tiny.so`, `libwirelesscom.so`): `wpa_supplicant -i%s -Dnl80211 -c %s -O %s %s` with
  `/etc/wifi/wpa_supplicant/wpa_supplicant.conf` and its `sockets` directory, DHCP by `/sbin/udhcpc -i %s -S -t 5 -T 6
  -b`, an access-point mode with `hostapd` (`/etc/wifi/hostapd/hostapd.conf`), a fixed address on `wlan0` and
  `dnsmasq`, and the interface MAC set by ioctl (`ioctl set %s mac`). Its own code finds `wpa_supplicant` through
  `/proc/*/comm` (0x13a1c, next to `resetWifi`) and checks the cloud with `ping -c 1` through `vfork`/`execlp`
  (0x12ba8). OpenWrt's `/sbin/wifi` runs from `etc/init.d/boot:185` (`detect`) and `network:34`, `:39`. No rfkill:
  `grep -a -c rfkill` counts 0 in `wifi-server`, `libwifimg-v2.0.so` and `libwirelesscom.so` (`wlan0`: 7 in
  `libwifimg`), and LIVE has no rfkill section. LIVE interface names: `eth0`, `wlan0`, `lo`, `sit0`, `ip6tnl0`.
  A custom Linux needs `bcmdhd` with its firmware and nvram (section 10), nl80211, `wpa_supplicant` and a DHCP
  client; `hostapd` and `dnsmasq` only for the access-point mode.
- Bluetooth: `CONFIG_BT`, `BT_HCIUART_H4` built in; DTB `btlpm` and `bt@0` disabled and no UART for it enabled. `uart1`, which
  `btlpm` names, has PG6-PG9 in the tree, and these carry `sys-led`, `otg_id` and twi1. The chip can also put `uart1` on PG12 and
  PG13, the tree's `bt_hostwake` and `bt_wake`. *Inference*: Bluetooth is unused. Whether it is wired was not read.
- Ethernet: `eth@4500000` (sunxi GMAC, pin group `gmac@0` PE0-PE10), PHY reset PE11 (`phy-rst`, out high), `eth0`.
- MAC addresses reach Linux from U-Boot (bootargs fields and a DTB property); values not recorded here.

## 7. RTC, watchdog, thermal, LEDs, clocks

- RTC `rtc@7090000` (`sun8iw20-rtc`), `/dev/rtc0`, `CONFIG_RTC_HCTOSYS_DEVICE="rtc0"`; `etc/init.d/sysfixtime` (S00)
  and `etc/init.d/system` (`hwclock -u --systz`). PKG kernel: the driver's table for this chip has `min_year` 2020 and `max_year`
  2198 (0xc0c351ec), 1970 in Allwinner's public 5.4 source; day 1 of the chip is 2020-01-01. Every boot's logs start at 2020-01-01 08:00 local
  (`notes/issues/system.md`, "Logs start in 2020").
- Watchdog `watchdog@20500A0` (`sun6i-a31-wdt`; PDTB: no `timeout-sec`), `/dev/watchdog`, `/dev/watchdog0`. PKG
  config: `CONFIG_SUNXI_WATCHDOG=y`, `WATCHDOG_HANDLE_BOOT_ENABLED=y`, `WATCHDOG_OPEN_TIMEOUT=0`, `WATCHDOG_NOWAYOUT`
  not set. procd holds it: RFS `sbin/init`, `sbin/procd` and `sbin/upgraded` carry OpenWrt's watchdog code; in
  `sbin/procd` the init (0xec38) takes the fd over through `WDTFD` or opens `/dev/watchdog` (0xe818), sets 15 s with
  `WDIOC_SETTIMEOUT` (0xc0045706 at 0xe804, `.data` 0x2376c = 15) and pings every 5 s (`.data` 0x23770 = 5, times
  1000 at 0xe9c8); its stop writes the magic `V` and closes it (0xea00). `klipper_mcu` names `/dev/watchdog` next to
  `Usage: %s [-w] [-r]`, and stock starts it with `-r` only (section 1); *inference*: it does not open it. A custom
  init that opens the watchdog must ping it within 15 s or close it with `V`; *inference*: left closed, the kernel
  keeps a watchdog the boot loader started alive (`HANDLE_BOOT_ENABLED`, no open timeout).
- Thermal: `ths@02009400`, `CONFIG_SUNXI_THERMAL`; Moonraker reads `thermal_zone0` (STR). CPU frequency: default
  governor `performance` (`CONFIG_CPU_FREQ_DEFAULT_GOV_PERFORMANCE=y`). DTB `cpu-opp-table`: two grades of the chip
  (`opp-supported-hw` 1 and 2, voltages `a0`-`a2` and `b0`). 1200 MHz is for the first alone; the second gets 0.95 V at every step
  from 480 to 1104 MHz, the first 0.90 V (480) to 1.10 V (1200). One printer lists all six steps, so it has the first.
- LED: `sys-led` on PG6 (DTB `gpio-leds`, default trigger `timer`). `etc/init.d/led` and `gpio_switch` act on UCI
  sections that RFS's `/etc/config` does not have, so they set nothing.
- Buzzer: PWM6 on PF4 (PDTB `pwm6@2000c16` `okay`; pin group `pwm6` when active, `gpio_in` with pull-down when
  asleep). RFS `usr/bin/beep.sh <s>` exports channel 6 on `pwmchip0`, sets period 250000 ns and duty 125000 ns
  (4 kHz, 50 %), enables it for the time given (above 30 s: 30 s; 0 or less: 0.1 s), then disables it.
  `audio-server` runs `/usr/bin/beep.sh %f` through `system()` (0x128c0); its message handler logs `beep size = %d`
  (0x12db4).
- `CONFIG_HZ=100`, `CONFIG_PREEMPT=y`, CMA 16 MiB.

## 8. Other SoC blocks (not needed to print)

HiFi4 DSP (`dsp_rproc`, remoteproc and rpmsg, msgbox, rpbuf, two reserved memory pools), OP-TEE (TOC1 item,
`tee-supplicant` S50, `/firmware/optee`), the crypto engine (`CONFIG_CRYPTO_DEV_SUNXI=m`), SID (`sid@3006000`,
`/dev/sunxi_soc_info`), `keybox` (STR: `/dev/mmcblk0`, `/dev/mtd*`, `/dev/sst_storage`). Disabled in the
DTB: sdc0 (SD slot), uart1, both SPI controllers (no spidev), twi0/twi2, CAN (`can@0x0`, `can@0x1`, although
`CONFIG_CAN_SUN8I=y`), audio codec and I2S (LIVE: no sound cards), IR, keyboard ADC, TV out. The `lvgl_klipper`
servers read `/sys/devices/platform/swd/swd_update` (STR), a device LIVE does not have (empty `swd` section).

Audio: `audio-server` (RFS `usr/bin`, 116080 B) links no ALSA library and names no `/dev/` path. Its own strings
are the beep (section 7) and a queue of voice files (`audio file name len = %d, path = %s`, `voice buffer queue is
full, voice is discarded`); a call of `aplay` sits only in code it shares with `wifi-server` (0x14b0c; `wifi-server`
0x169b0). RFS `etc/asound.conf` points `default` at card `audiocodec` (playback through `awequal`, `softvol` and
`dmix`; capture through `dsnoop`), a card this printer does not have (LIVE `sound`: `--- no soundcards ---`); RFS
holds five `.wav` prompts in `etc/sysConfig/audio/chinese`. *Inference*: no voice prompt can play, and
a custom Linux needs only the buzzer.

## 9. Boot order on stock (a selection of RFS `etc/rc.d`), as it touches hardware

`S00sysfixtime` (RTC) -> `S10boot` (debugfs, kmodloader: modules.d) -> `S13fstab` -> `S13mcu_update` (all four
UARTs, `mcu_util` / `mcu_util_485`) -> `S20board_init` (USB power GPIOs, MCU rail PE12) -> `S20network` ->
`S50tee-supplicant` -> `S54klipper_mcu` -> `S55klipper` -> `S56moonraker` -> `S80adbd` -> `S94gpio_switch`,
`S96led` (no UCI sections) -> `S97webrtc` -> `S99app` (the `lvgl_klipper` servers) and `S99swupdate_autorun` (replays
a pending system update, which rewrites U-Boot and the inactive slot: `notes/system_update.md`, section 1 step 8).
Console login on `ttyS0` and `tty1` (`etc/inittab`).

## 10. Kernel modules and blobs

- `/lib/modules/5.4.61`: `bcmdhd.ko`, `gt9xxnew_ts.ko`, `tlsc6x.ko` (all loaded at the read). `etc/modules.d` also
  lists `sunxi-g2d`, `fuse`, `cfg80211`, which this kernel has built in (`CONFIG_SUNXI_G2D=y`, `CONFIG_FUSE_FS=y`,
  `CONFIG_CFG80211=y`).
- `/lib/firmware`: `fw_bcm43438a1.bin` (436966 B), `fw_bcm43456c5_ag.bin` (629344 B), `nvram_ap6212a.txt` (960 B),
  `nvram_ap6256.txt` (2440 B).
- Built-in drivers a custom kernel needs to match stock: `SERIAL_SUNXI`, `MMC_SUNXI` (v4p6x for the eMMC, v5p3x for
  SDIO), `I2C_SUNXI` + `I2C_CHARDEV`, `GPIO_SYSFS`, `PWM_SUNXI_GROUP` + `PWM_SYSFS`, `DISP2_SUNXI` (+ `_DEBUG` for
  `dispdbg`), `RTC_DRV_SUNXI`, `SUNXI_WATCHDOG`, `SUNXI_THERMAL`, `SUNXI_GMAC`, USB as section 3, `VIDEO_V4L2` +
  UVC, file systems `SQUASHFS` (zlib), `OVERLAY_FS`, `EXT4`, `VFAT`, `EXFAT_FS`, `NTFS_FS`, `UBIFS`, plus
  `DEVTMPFS_MOUNT`, `TMPFS`.

### What the kernel's options leave out

Read in the configuration that the kernel carries (section 2), and `/lib/modules` has none of it either. The sources are not among
Creality's 121 public repositories (`github.com/CrealityOfficial`, looked through on 2026-12-23).

| Not set | So there is no |
|---|---|
| `USB_ACM` | `/dev/ttyACM*`: Klipper's own USB code makes a board of this kind |
| `USB_SERIAL_CP210X`, `USB_SERIAL_FTDI_SIO` | port for adapters with these chips. `USB_SERIAL_CH341` is the only one set |
| `CAN_GS_USB` | USB adapter for CAN |
| `BT_HCIBTUSB`, `SND_USB_AUDIO` | USB stick for Bluetooth or sound |
| `TUN` | tunnel device for a VPN. WireGuard came into Linux with 5.6 |
| `NAMESPACES`, `CGROUPS`, `SECCOMP` | containers, and no systemd in a guest |
| `NETFILTER` | firewall |
| `NFS_FS`, `CIFS` | network drive |

A driver can be added as a module: `MODVERSIONS` and `MODULE_SIG` are not set, and the two touch drivers in
[`programs/touch-drivers/`](../programs/touch-drivers/README.md) are built for this kernel from the chip vendor's
public source, with the same bytes as Creality's but for one checksum. `NAMESPACES`, `CGROUPS` and `NETFILTER` cannot be modules.

## 11. Bring-up order for a custom Linux to run the printer (*inference* from the above)

1. Boot: keep stock boot0 and U-Boot (they supply the panel id, MACs and bootargs and patch the tree), or replace
   them and supply those yourself; a 5.4-class sunxi kernel with the drivers of section 10.
2. Storage: the GPT layout as is, or a new one; UDISK holds the printer's data.
3. MCU rail: PE12 low.
4. UARTs: uart2 (ttyS2) and uart3 (ttyS3) at 230400 for klippy and at 115200 for flashing the boards (`mcu_util`),
   uart5 (ttyS5) at 230400 for RS485, uart4 if the
   stock update path stays, uart0 as console.
5. twi1 with `/dev/i2c-1` and `klipper_mcu` for the EEPROM; then klippy on CPU 1.
6. USB host, the hub reset and port power (PF5, PG18) and the nozzle-camera power (PF2), the UVC camera.
7. Display, PWM5 backlight and touch, for the screen; PWM6 (PF4) for the buzzer.
8. Network: GMAC with the PE11 reset, or `bcmdhd` with its firmware and the PG15/PG10/PG11 lines.
9. RTC and a watchdog policy.

## 12. Monitor, the process supervisor

RFS `usr/bin/Monitor` is the eighth program of `etc/init.d/app` (`notes/userland.md`, "Services and start order").
It touches no hardware.

- It runs in rounds. In each one it looks for ten programs by path: `master-server`, `wifi-server`, `audio-server`,
  `app-server`, `display-server`, `upgrade-server`, `web-server`, `webrtc`, `webrtc_local` and `log_main`, each under
  `/usr/bin/`. One that is missing is started again. `log_main` only when the user has agreed to send reports.
- Between two rounds it waits up to 10 s for the file `/tmp/creality/monitor_execute_run` and removes it.
- It counts by `ps -ef | grep <path>`. Any process with that path anywhere in its command line counts, also a `tail` on a
  file with that name. A replacement started from another path does not count, and `Monitor` then starts the stock
  program beside it, within about 10 s.
- It never restarts Klipper. The commands for that are in the program, and nothing reaches them.
- Without `Monitor` nothing restarts these programs: `etc/init.d/app` does not ask for it.

## Open (needs a schematic or a live check)

- Which TOC1 copy boot0 tries first, and why the copy at sector 24576 differs: answered in
  `notes/system_update.md`, section 2 (32800 first, 24576 when 32800's magic or check fails but not after a read
  error; updates write only 32800); what stays open is in its Open list.
- PE12's state at reset, before `board_init` claims it (the MCUs answer `mcu_update` at S13).
- The RS485 driver's direction control on uart5: no property in the DTB, no GPIO in the read.
- The roles of `lcd_gpio_0..4`; which touch controller each panel batch carries; what `PA3_EINT` belongs to.
- The use of `rvA`, `rvB`, `rv_data` and `boot-resource`.
- Who creates `/tmp/creality/monitor_execute_run`.
- `beep.sh` gets its time as `%f`. The shell may compare `5.000000` and `30` as texts, and then a beep of 4 to 10 s would last
  30 s. Not tried.
- Whether `audio-server`'s voice queue reaches that shared call of `aplay`.
