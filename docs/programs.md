# Every program on the printer

All programs, libraries, drivers and boards of a K2 Plus with firmware `1.1.8.0`: what each is for, whether a print needs it,
and how much of it is written here. The image has 10,491 files, and each of them is in exactly one row of
[`system.tsv`](system.tsv). [Testing](testing.md#what-was-tested-on-what) says on what each part was tested.

<!-- table: counts -->
A print needs 9 parts that Creality made: all 9 are written and compared.
<!-- end -->

## What a print needs

If you want to run the printer on your own Linux, this is the shortest list.
[`linux/`](../linux/README.md) builds everything above the kernel on Debian 12.

| Part | Where you get it |
|---|---|
| The `serial_485`, `motor_control`, `prtouch_v3` and `box` modules, the move planner and `c_helper.so` | here: `./build.sh` |
| The programs on the main, nozzle and motor boards | they are on the boards already |
| Klipper itself | [Creality's public repository](https://github.com/CrealityOfficial/K2_Series_Klipper). It is older than the printer's: 41 readable files differ and 2 are missing, see [klippy_files.md](klippy_files.md). `linux/build.sh` takes the newer ones from your copy of the image |
| The configuration | `F008_CR0CN240319C13` in the image, or `F008_CR0CN240319C13_1` for structure version 1. Klipper has to be able to write into its folder |
| The start of the processor: boot0 and U-Boot | keep the ones on the printer |
| A kernel with the three serial ports, the eMMC and the GPIOs, and any init | your Linux. Creality's kernel comes without its source. [hardware.md](hardware.md) lists what yours has to bring up |
| Power for the boards | your start script: hold GPIO 140 low, as `mcu_reset.sh` does, and wait 30 s until all boards have started |
| Something that starts a print | Moonraker with Fluidd, or any client of Klipper's socket |

The calibration of your printer is on its user partition, not in the image.

## What is not written, and why

| What | Functions | Why it is not here |
|---|---|---|
| The chip maker's video and sound libraries | about 4,800 | Allwinner wrote them, not Creality. No print needs them, and Debian has its own. Four of the video libraries are needed for the [AI pictures](cameras.md), one for the picture at power-on: a build takes them from the image |
| `prtouch_v1_wrapper`, `prtouch_v2_wrapper` | 535 | the probes of older printers. The K2 Plus never loads them |
| Factory and test tools, demos | about 300 | only the factory uses them |
| `adbd` and the test tools for the chip's DSP | 265 | nothing uses the DSP, and `ssh` does the job of `adbd` |
| `log_main` | 98 | sends usage records to Creality. Nobody else needs it |
| Images for other models and other board revisions | - | a K2 Plus does not take them |
| Pictures, fonts, trained networks, filament profiles | - | these are data, not programs. The build takes them from the image you download |
| Server names, keys, passwords | - | they are in Creality's image. Where a program needs one, the build reads it there, and it is not shown here |

## The short list

*Written and compared*: compared with Creality's file, see [testing.md](testing.md). *Not here*: there is no source in this
repository, [here is why](#what-is-not-written-and-why). *Comes with your Linux*: open source, or already on the printer.
Python files and shell scripts are not in this list, because the image has them as text.

<!-- table: numbers -->
| State | **must** | comfort | not needed |
| --- | --- | --- | --- |
| written and compared | 9 | 45 | 3 |
| not here | 0 | 1 | 24 |
| comes with your Linux | 3 | 2 | 0 |
<!-- end -->

**Needed to print**

<!-- table: programs / must -->
| Program or board | State | What it does |
| --- | --- | --- |
| [`serial_485_wrapper`](../notes/protocol/serial_485_wrapper.md) | written and compared | the RS485 bus: one queue, one reader |
| [`motor_control_wrapper`](../notes/protocol/motor_control_wrapper.md) | written and compared | sets up and watches the closed-loop motors |
| [`prtouch_v3_wrapper`](../notes/protocol/prtouch_v3_wrapper.md) | written and compared | the strain-gauge probe: Z homing, bed mesh, nozzle cleaning |
| [`box_wrapper`](../notes/protocol/box_wrapper.md) | written and compared | the CFS: load, cut, flush, refill; also the moves to the waste chute |
| [`mymovie`](../notes/protocol/mymovie.md) | written and compared | the inner loops of the move planner, compiled |
| [`c_helper.so`, with `serial_485_queue.o`, `msgblock_485.o`, `filament_change.o`](../klipper/chelper/README.md) | written and compared | Klipper's C library plus three closed objects: RS485 queue, frame check, flush volumes |
| [Main board `mcu0_140`](../notes/protocol/nozzle_firmware.md) | written and compared | Klipper firmware: motors' steps, bed, fans |
| [Nozzle board `noz0_130`](../notes/protocol/nozzle_firmware.md) | written and compared | Klipper firmware: hotend, probe, extruder |
| [Motor boards `mot_022`, `mot_023`](../notes/protocol/boards.md) | written and compared | closed-loop drivers: extruder, x, y, z, z1 |
| [boot0 (first boot stage)](hardware.md) | comes with your Linux | sets up the memory and loads U-Boot; the chip vendor's: keep the one on the printer |
| [U-Boot (`uboot` of the update image, 1,294,336 B)](hardware.md) | comes with your Linux | picks system A or B, passes the panel, the MAC addresses and the partitions to the kernel, applies a pending update; open source: keep the one on the printer, or bring one that hands over the same values |
| [Linux 5.4.61 with the chip vendor's drivers (`kernel` of the update image, 5,425,152 B)](hardware.md) | comes with your Linux | the kernel, its drivers and the device tree; open source: bring any Linux that fulfils the linked page |
<!-- end -->

**Comfort:** screen, network, camera, sound, updates, spool holder

<!-- table: programs / comfort -->
| Program or board | State | What it does |
| --- | --- | --- |
| [`gt9xxnew_ts.ko`, `tlsc6x.ko`](../programs/touch-drivers/README.md) | written and compared | drivers of the two touch panels in use |
| [`filament_rack_wrapper`](../notes/protocol/filament_rack_wrapper.md) | written and compared | the spool holder and its RFID reader |
| [CFS main board `cfs0`](../notes/protocol/boards.md) | written and compared | feeds the filament of up to four spools, reads their tags, measures the humidity |
| [CFS-Pro main board `cfs6`](cfs/cfs_pro.md) | written and compared | a different board: a drying box with heaters, fans and a screen that also feeds filament |
| [RFID reader `rfd0`](../notes/protocol/boards.md) | written and compared | reads the tag of the spool on the holder |
| [Belt tension boards `bet0`](../notes/protocol/boards.md) | written and compared | measure and set the tension of the two belts |
| [`master-server`](../notes/protocol/master_server.md) | written and compared | starts, pauses and ends prints, prepares them, drives the CFS from the screen, keeps the settings |
| [`display-server`](../notes/protocol/display_server/INVENTORY.md) | written and compared | the touch screen: 71 screen files on the LVGL library |
| [`web-server`](lan.md) | written and compared | control from the local network: live connection, uploads |
| [`app-server`](cloud.md) | written and compared | the phone app: answers its questions, carries out its orders |
| [`libcrealitycloud.so`](cloud.md) | written and compared | the connection to Creality's cloud |
| [`upgrade-server`](services.md) | written and compared | runs the updates of the CFS, the main board and the system that `master-server` hands it |
| [`wifi-server`](services.md) | written and compared | joins Wi-Fi networks for the screen |
| [`audio-server`](services.md) | written and compared | key sounds and beeps |
| [`Monitor`](services.md) | written and compared | starts Creality's services again when one is gone |
| [`device_manager`](services.md) | written and compared | tells the services about USB stick, network, camera, laser, keyboard |
| [`ubus_call`](services.md) | written and compared | passes a mounted USB stick on to `device_manager` |
| [`wipe_data`](services.md) | written and compared | the factory reset |
| [`mdns`](services.md) | written and compared | announces the printer on the local network |
| [`cam_app`](cameras.md) | written and compared | reads the chamber camera, makes the time lapse |
| [`cam_sub_app`](cameras.md) | written and compared | reads the nozzle camera |
| [`webrtc`](cameras.md) | written and compared | the live picture for the cloud and the local network |
| [`webrtc_local`](cameras.md) | written and compared | the live picture for the cloud and the local network |
| [`cam_util`](cameras.md) | written and compared | reads the camera's version and writes its firmware |
| [`ai_capture`](cameras.md) | written and compared | takes single pictures |
| [`capture`](cameras.md) | written and compared | takes single pictures |
| [`ai_engine`](ai_checks.md) | written and compared | finds spaghetti, waste and foreign objects in camera pictures |
| [`yolo_attention`](ai_checks.md) | written and compared | finds the best line of the pressure advance test in its picture |
| [`libncnn_yolov5.so` and its networks](ai_checks.md) | written and compared | ncnn with Creality's detectors, and 8 trained networks |
| [`EMdetection`](ai_checks.md) | written and compared | measures the flow from pictures of printed lines |
| [`libshm.so`](cameras.md) | written and compared | passes requests for a picture between programs |
| [`libdelivery.so`](cameras.md) | written and compared | passes the running pictures between programs |
| [`libfmtlog-wrapper.so`](../programs/fmtlog/README.md) | written and compared | writes the logs of nine programs, rolls and packs the files; the open fmtlog with Creality's changes and an interface for C |
| [`libCrLog.so`](services.md) | written and compared | writes logs: the older logger |
| [`mcu_util`](../notes/protocol/flashing.md) | written and compared | flashes the main, nozzle and extruder board |
| [`mcu_util_485`](../notes/protocol/flashing.md) | written and compared | flashes the boards on the RS485 bus |
| [`keybox`](../notes/issues/system.md) | written and compared | reads and writes serial number, model, board and MAC in the eMMC's secure area |
| [`calc_psd`](services.md) | written and compared | the spectrum for input shaping, in C++ |
| [`boot-play`](services.md) | written and compared | the picture and sound at power-on |
| [`libuapi.so`](../programs/vendor-tools/README.md) | written and compared | memory shared with the video engine |
| [`libwifimg-v2.0.so`, `libwirelesscom.so` and their settings](../programs/vendor-tools/README.md) | written and compared | Wi-Fi management over wpa_supplicant |
| [`ota-burnboot0`](../programs/vendor-tools/README.md) | written and compared | writes boot0 or U-Boot to the eMMC |
| [`ota-burnuboot`](../programs/vendor-tools/README.md) | written and compared | writes boot0 or U-Boot to the eMMC |
| [`tinyplayer`](../programs/vendor-tools/README.md) | written and compared | plays the start sound |
| [`libsetlbf.so`](../programs/vendor-tools/README.md) | written and compared | writes a program's output at once |
| CedarX: 54 libraries | not here | video and sound codecs, the driver side of the video engine |
| [`bcmdhd.ko`, firmware for two Wi-Fi chips](hardware.md) | comes with your Linux | Broadcom Wi-Fi driver and the firmware the chip loads; Linux has a driver of its own for these chips |
| `klipper_mcu` | comes with your Linux | Klipper's own firmware for the Linux host; open source: build it from Klipper |
<!-- end -->

**Not needed:** nothing on a K2 Plus uses it

<!-- table: programs / dead -->
| Program or board | State | What it does |
| --- | --- | --- |
| [`burn-server`](services.md) | written and compared | meant for a laser head; it answers a test message and engraves nothing |
| [`device_query`](services.md) | written and compared | prints the state of the five things `device_manager` watches |
| [`detection`](ai_checks.md) | written and compared | runs the detector on one picture file |
| DSP image and recovery partitions | not here | not in the update image; what they do is not known |
| `prtouch_v1_wrapper`, `prtouch_v2_wrapper` | not here | older probes |
| Images for other models and other board revisions | not here | main, nozzle and bed boards of other models |
| `log_main` | not here | sends usage records to Creality (written in Go) |
| `error_code` | not here | writes an error code (inferred from its function names; written in Go) |
| `pack_jpg` | not here | packs a picture into an archive |
| `adbd` | not here | Android's debug bridge on the USB port |
| `amp_shell` | not here | test tool for the link to the chip's DSP |
| `rpbuf_test` | not here | test tool for the link to the chip's DSP |
| `rpmsg_test` | not here | test tool for the link to the chip's DSP |
| `wl` | not here | Broadcom's Wi-Fi test tool |
| `fbtest` | not here | shows test pictures in the factory test |
| `fbviewer` | not here | shows test pictures in the factory test |
| `decodertest` | not here | example for the video and sound codecs |
| `encodertest` | not here | example for the video and sound codecs |
| `jpegdecodedemo` | not here | example for the video and sound codecs |
| `tplayerdemo` | not here | example for the video and sound codecs |
| `trecorderdemo` | not here | example for the video and sound codecs |
| `vencoderDemo` | not here | example for the video and sound codecs |
| `cpu_monitor` | not here | test tool |
| `mtop` | not here | test tool |
| `wifi` | not here | test tool |
| `wifi_daemon` | not here | test tool |
| `getevent` | not here | test tool |
<!-- end -->

## What starts when

`procd` starts the scripts in `/etc/rc.d` in the order of their numbers, up to ten at the same time. A script with a line
like `DEPEND=fstab,mcu_update` is kept back until the scripts named there have ended. So ssh, `klipper_mcu`, Klipper,
Moonraker and Creality's services all wait for `mcu_update`. That a script has ended does not mean that its service is ready:
services that need each other try again until it works.

Before that, `/etc/preinit` mounts the partitions. **It formats the user partition without a question if it does not look
like ext4.**

<!-- table: start -->
| Order | Script | What it does | What it really waits for | Needed? |
| --- | --- | --- | --- | --- |
| S00 K90 | `sysfixtime` | sets the clock from the clock chip or, without one, from the newest file in `/etc` | nothing | comfort: log times |
| S01 K98 | `play` | start picture and sound; keeps playing until the screen is up | nothing | comfort: only looks |
| S10 K98 | `boot` | makes run-time folders, loads the kernel modules, sets first-boot defaults | the root file system (preinit mounted it) | **must**: part of any init |
| S10 | `hostname` | sets the name from model and MAC | `system`, `keybox` | comfort: name |
| S10 | `system` | time zone, kernel log level | `boot` | comfort: base system |
| S11 | `sysctl` | kernel settings | nothing | comfort: base system |
| S12 K89 | `log` | the system log | ubus | comfort: base system |
| S13 | `fstab` | checks and mounts the user partition `/mnt/UDISK`, USB stick, SD card | `boot`; `/dev/by-name`, made in preinit | **must**: configuration, calibration and G-code are on the user partition |
| S13 K90 | `mcu_update` | asks each board for its version, flashes on a difference, then starts the boards' programs; ssh, Klipper, Moonraker and Creality's services wait until it is done | `boot`; power on the boards, the serial ports, `keybox` | comfort: the boards start by themselves after about 15 s |
| S15 K90 | `device_manager` | event messages for Creality's services | `fstab`, ubus | comfort: only for Creality's services |
| S16 | `refresh_device_status` | reports what was plugged in before | `device_manager` | comfort: only for Creality's services |
| S19 K50 | `dropbear` | ssh | `mcu_update`; it listens as soon as the network is there | comfort: any ssh server |
| S20 K95 | `board_init` | power of the USB ports and of the boards | `device_manager`, GPIO | **must**: switches the boards' power on. They also run while the pin is an input, and `mcu_update` does not wait for it |
| S20 K90 | `network` | cable network, Wi-Fi interface | `boot`, ubus, the Wi-Fi module | comfort: a print from the file system needs none |
| S50 | `cron` | nothing: there is no job | - | not needed: empty |
| S50 | `tee-supplicant` | helper of the chip's secure world | `fstab`, its device | not needed: no user found |
| S54 | `klipper_mcu` | Klipper's firmware for the host, socket `/tmp/klipper_host_mcu` | `mcu_update` | comfort: only for the EEPROM; without it, take `[mcu rpi]` and `[bl24c16f]` out of `printer.cfg` |
| S55 | `klipper` | copies the configuration if it changed, starts klippy | `mcu_update`, the user partition; the boards' programs running; `klipper_mcu`'s socket | **must**: this prints |
| S56 | `moonraker` | web interface to klippy | `mcu_update`; `/tmp/klippy_uds`, which it tries again until it is there | comfort: to start a print without a screen |
| S60 | `dbus` | message bus | nothing | not needed: no Creality service uses it |
| S80 K99 | `adbd` | debug bridge on USB | the USB port in device mode | not needed: ssh does it |
| S80 | `nginx` | Fluidd on port 4408 | nothing; pages work once Moonraker is up | comfort: web page |
| S94 K10 | `gpio_switch` | GPIOs from `/etc/config/system`; none is set there | - | not needed: empty |
| S95 | `done` | runs `/etc/rc.local`, which resets U-Boot's log level | `fstab`, `adbd` | comfort: base system |
| S96 | `led` | LEDs from `/etc/config/system`; none is set there | - | not needed: empty |
| S96 | `wipe_data` | waits for a factory reset | nothing | comfort: reset by hand |
| S97 K97 | `webrtc` | live picture for the cloud | serial number, user partition | comfort: camera |
| S98 | `sysntpd` | network time | the network | comfort: log times |
| S99 K01 | `app` | starts Creality's eight services at once | `mcu_update`, the user partition; each service then waits for `master-server`, and that one for klippy, by trying again | comfort: screen, app, local network |
| S99 K90 | `mdns` | announces the printer | `fstab`, serial number, the network | comfort: programs find the printer by name |
| S99 | `S99swupdate_autorun` | continues a system update, if one is pending | U-Boot's settings | comfort: only for Creality's updates |
| K90 | `umount` | unmounts at shutdown | - | comfort: base system |
<!-- end -->

The camera programs, the USB stick scripts and what `master-server` calls during a print are not in this list, because an
event starts them.

On your own Linux this order is enough: mount the user partition, switch the boards on, wait for them, start `klippy`, then
Moonraker and nginx.

## All parts

**Functions** are counted in the program's own code. "A of B" leaves out library code inside the program, such as LVGL. The
count is about 1 % too low for `master-server`, and far too low for small programs that the compiler shortened: `Monitor` has
242, not 66. A row with several programs has their sum.

**Licence** is what the image says: the package's licence field, a licence text, and GPL libraries that the program links. It
is not legal advice. The only licence text beside Python's is Klipper's `COPYING`.

### Boot chain and kernel

<!-- table: own / Boot chain and kernel -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| boot0 (first boot stage) | sets up the memory and loads U-Boot; the chip vendor's: keep the one on the printer | the chip, from the eMMC | - | - | not in the update image, not looked at | comes with your Linux | **must**: keep the one on the printer, or build U-Boot's own first stage in its place; mainline U-Boot has one for the sister chip T113-S3 |
| U-Boot (`uboot` of the update image, 1,294,336 B) | picks system A or B, passes the panel, the MAC addresses and the partitions to the kernel, applies a pending update; open source: keep the one on the printer, or bring one that hands over the same values | boot0 | the kernel command line; `fw_printenv` and `fw_setenv` | - | U-Boot 2018.07 is GPL-2; no source found with it | comes with your Linux | **must**: keep it, or boot a U-Boot of your own that hands over the same values |
| Linux 5.4.61 with the chip vendor's drivers (`kernel` of the update image, 5,425,152 B) | the kernel, its drivers and the device tree; open source: bring any Linux that fulfils the linked page | U-Boot | everything | - | GPL-2.0 by its package; no source found with it | comes with your Linux | **must**: another kernel does, if it has the serial ports, the eMMC, the I2C bus and the GPIOs of `docs/hardware.md` |
| DSP image and recovery partitions | not in the update image; what they do is not known | U-Boot (inferred) | not known | - | not looked at | not here | not needed: nothing that starts in the image uses the DSP; inferred from the names of its device files |
| `bcmdhd.ko`, firmware for two Wi-Fi chips | Broadcom Wi-Fi driver and the firmware the chip loads; Linux has a driver of its own for these chips | `boot` (modules.d) | the Wi-Fi chip on SDIO | - | driver GPL-2.0 | comes with your Linux | comfort: network over the cable works without it; upstream has brcmfmac |
| `gt9xxnew_ts.ko`, `tlsc6x.ko` | drivers of the two touch panels in use | `boot` (modules.d) | the touch controller; `/dev/input/event0` | - | GPL-2.0 | written and compared | comfort: only the screen needs them |
<!-- end -->

### Klipper: Creality's part

<!-- table: own / Klipper: Creality's part -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `serial_485_wrapper` | the RS485 bus: one queue, one reader | klippy, `[serial_485]` | motor boards, belts, rack, CFS on `/dev/ttyS5` | 213 | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: the motors are addressed and set up over this bus |
| `motor_control_wrapper` | sets up and watches the closed-loop motors | klippy, `[motor_control]` | motor boards; `homing.py`, `force_move.py` and `toolhead.py` call it | 439 | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: homing and the toolhead ask for it by name and stop without it |
| `prtouch_v3_wrapper` | the strain-gauge probe: Z homing, bed mesh, nozzle cleaning | klippy, `[prtouch_v3]` | nozzle board | 363 | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: there is no other Z endstop for the nozzle |
| `box_wrapper` | the CFS: load, cut, flush, refill; also the moves to the waste chute | klippy, `[box]` | CFS boards; `belt_mdl.py`, `load_ai.py` and the start macro use it | 781 | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: Creality's START_PRINT calls its commands also without a CFS; with macros of your own it is only needed for a CFS |
| `filament_rack_wrapper` | the spool holder and its RFID reader | klippy, `[filament_rack]` | RFID board; the CFS module | 208 | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | comfort: it only tells which filament hangs outside |
| `mymovie` | the inner loops of the move planner, compiled | `toolhead.py`, `reactor.py`, `bed_mesh.py` and the kinematics import it | klippy | 597 | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: Creality's `toolhead.py` does not load without it |
| `c_helper.so`, with `serial_485_queue.o`, `msgblock_485.o`, `filament_change.o` | Klipper's C library plus three closed objects: RS485 queue, frame check, flush volumes | klippy at its start | serial ports | 132 | in the klipper package with its GPL-3 text (COPYING); the objects: published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: klippy does nothing without it |
| `klipper_mcu` | Klipper's own firmware for the Linux host; open source: build it from Klipper | `klipper_mcu`, S54 | klippy on `/tmp/klipper_host_mcu`; `/dev/i2c-1` | 147 | built from Klipper (GPL-3) | comes with your Linux | comfort: it serves the EEPROM for the power-loss record alone; upstream builds one (`make`, Linux process) |
| Seven Klipper modules of its own that a print needs | bus addresses, two-motor Z levelling, fan check, start values, message helper | klippy | `homing.py`, `heaters.py`, `toolhead.py`, `gcode_move.py` ask for them | - | in the klipper package with its GPL-3 text (COPYING); Python source in the image | readable in the image | **must**: Creality's own Klipper files look them up without a fallback |
| `belt_mdl.py`, `bl24c16f.py`, `load_ai.py` | belt tension, power-loss record in the EEPROM, camera checks | klippy, a section each | belt boards; EEPROM; `ai_engine`, `ai_capture` | - | in the klipper package with its GPL-3 text (COPYING); Python source in the image | readable in the image | comfort: each is only loaded when its section is in the configuration |
| Klipper modules of its own that the K2 Plus does not load | older probes, other driver chips, tests | nobody on this model | - | - | in the klipper package with its GPL-3 text (COPYING); Python source in the image | readable in the image | not needed: not in the K2 Plus configuration and not imported by what is |
| `prtouch_v1_wrapper`, `prtouch_v2_wrapper` | older probes | nobody on this model | - | 535 | in the klipper package with its GPL-3 text (COPYING); no source | not here | not needed: modules of older models |
| 72 files of Klipper that Creality changed | the host: G-code, motion, heaters, homing, the socket to the clients | `klipper`, S55 | everything that prints | - | in the klipper package with its GPL-3 text (COPYING); source in the image | readable in the image | **must**: the closed modules rely on the changes; Creality's public repository has an older state of most of them |
| `klipper` start script, `klipper_watcher.sh` | picks the configuration by model and board, copies it to the user partition, starts klippy on CPU 1 | init, S55 | `get_sn_mac.sh` | - | in the klipper package with its GPL-3 text (COPYING) | readable in the image | **must**: something has to start klippy; a plain service file does |
| Configuration of the K2 Plus | pins, limits, motor settings, macros; the folder that ends in `_1` is for a K2 Plus with structure version 1 | copied by `klipper`, S55 | klippy | - | in the klipper package with its GPL-3 text (COPYING) | readable in the image | **must**: the pins and limits of this machine stand nowhere else |
<!-- end -->

### Boards

<!-- table: own / Boards -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Main board `mcu0_140` | Klipper firmware: motors' steps, bed, fans | the update tools write it; the board starts it by itself | klippy on `/dev/ttyS2` | - | Klipper (GPL-3); Creality publishes the source, two closed objects in it | written and compared | **must**: it is on the board already; flash it only to change it |
| Nozzle board `noz0_130` | Klipper firmware: hotend, probe, extruder | the update tools write it; the board starts it by itself | klippy on `/dev/ttyS3` | - | as the main board | written and compared | **must**: as the main board |
| Motor boards `mot_022`, `mot_023` | closed-loop drivers: extruder, x, y, z, z1 | the update tools write it; the board starts it by itself | RS485 bus; the extruder through the nozzle board | - | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | **must**: nothing moves without them |
| CFS main board `cfs0` | feeds the filament of up to four spools, reads their tags, measures the humidity | the update tools write it; the board starts it by itself | RS485 bus | - | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | comfort: only for prints from a CFS |
| CFS-Pro main board `cfs6` | a different board: a drying box with heaters, fans and a screen that also feeds filament | the update tools write it; the board starts it by itself | RS485 bus | - | only in the klipper package; not published | written and compared | comfort: only for a CFS-Pro |
| RFID reader `rfd0` | reads the tag of the spool on the holder | the update tools write it; the board starts it by itself | RS485 bus | - | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, older version, no source | written and compared | comfort: only names the filament |
| Belt tension boards `bet0` | measure and set the tension of the two belts | the update tools write it; the board starts it by itself | RS485 bus | - | in the klipper package with its GPL-3 text (COPYING); published by Creality in its GPL-3 Klipper repository, the same bytes, no source | written and compared | comfort: for calibration, not while printing |
| Images for other models and other board revisions | main, nozzle and bed boards of other models | nobody on this model | - | - | in the klipper package with its GPL-3 text (COPYING) | not here | not needed: a board takes the image with its own hardware tag, and these tags are not of the boards above |
<!-- end -->

### Creality's services

<!-- table: own / Creality's services -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `master-server` | starts, pauses and ends prints, prepares them, drives the CFS from the screen, keeps the settings | `app`, S99 | klippy on `/tmp/klippy_uds`; all other services by message queue and shared memory; ubus | 2695 of 6739 | links libinotifytools (GPL-2) and ffmpeg's libavformat (built with GPL parts) | written and compared | comfort: Klipper prints from Moonraker and Fluidd alone; the screen, the app and the checks before a print need it |
| `display-server` | the touch screen: 71 screen files on the LVGL library | `app`, S99 | `master-server`; `/dev/fb0`, `/dev/input/event0` | 3334 of 6127 | links libinotifytools (GPL-2) | written and compared | comfort: any Klipper screen program can take its place |
| `web-server` | control from the local network: live connection, uploads | `app`, S99 | `master-server`; HTTP and WebSocket (libhv) | 947 of 6315 | links libinotifytools (GPL-2) | written and compared | comfort: Fluidd and Moonraker do the same job |
| `app-server` | the phone app: answers its questions, carries out its orders | `app`, S99 | `master-server`; the cloud library | 2764 | links libuuid (GPL-2 by its package data) | written and compared | comfort: only for the cloud |
| `libcrealitycloud.so` | the connection to Creality's cloud | `app-server` | the cloud over MQTT and HTTPS | 499 | links libuuid and mxml (both GPL-2 by their package data) | written and compared | comfort: only for the cloud |
| `upgrade-server` | runs the updates of the CFS, the main board and the system that `master-server` hands it | `app`, S99 | `master-server`; `mcu_update`, `cfs_update.json` | 374 | - | written and compared | comfort: the update tools work without it |
| `wifi-server` | joins Wi-Fi networks for the screen | `app`, S99 | `master-server`; `libwifimg-v2.0.so`, wpa_supplicant | 383 | - | written and compared | comfort: any network manager does it |
| `audio-server` | key sounds and beeps | `app`, S99 | `master-server`; `aplay`, `beep.sh` | 379 | - | written and compared | comfort: sound |
| `Monitor` | starts Creality's services again when one is gone | `app`, S99 | process list | 66 | - | written and compared | comfort: the service manager of any Linux does it |
| `burn-server` | meant for a laser head; it answers a test message and engraves nothing | nobody: `app` does not list it and no program names its path | `master-server` has a queue for it | 361 | - | written and compared | not needed: Creality never starts it |
| `app` start script | starts the eight services above | init, S99 | - | - | - | readable in the image | comfort: only for these services |
| `device_manager` | tells the services about USB stick, network, camera, laser, keyboard | `device_manager`, S15 | ubus; `master-server` | 27 | - | written and compared | comfort: klippy does not use it |
| `ubus_call` | passes a mounted USB stick on to `device_manager` | hotplug scripts, `refresh_device_status` | ubus | 7 | it is OpenWrt's `ubus` tool (LGPL-2.1), cut down | written and compared | comfort: as `device_manager` |
| `device_query` | prints the state of the five things `device_manager` watches | no caller found | ubus | 8 | it is made after an example of OpenWrt's ubus (LGPL-2.1) | written and compared | not needed: test tool |
| `wipe_data` | the factory reset | `wipe_data`, S96 | a local socket | 8 | - | written and compared | comfort: reset by hand |
| `mdns` | announces the printer on the local network | `mdns`, S99 | UDP 5353 | 34 | the example program of the mdns library 1.4.2, which is in the public domain | written and compared | comfort: avahi does the same |
| `log_main`, `report.sh` | sends usage records to Creality (written in Go) | `Monitor`, when the user has agreed | files under `/mnt/UDISK/creality`; the cloud | 98 | - | not here | not needed: only Creality needs it |
| `error_code` | writes an error code (inferred from its function names; written in Go) | no program in the image names their path | - | 3 | - | not here | not needed: no caller found |
| `pack_jpg` | packs a picture into an archive | no program in the image names their path | - | 6 | - | not here | not needed: no caller found |
<!-- end -->

### Camera and AI

<!-- table: own / Camera and AI -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `cam_app` | reads the chamber camera, makes the time lapse | `auto_uvc.sh`, when the camera is plugged in | `/dev/video*`; pictures in shared memory (`libshm.so`) | 200 | - | written and compared | comfort: any V4L2 streamer shows the picture |
| `cam_sub_app` | reads the nozzle camera | `auto_uvc.sh`, when the camera is plugged in | as `cam_app` | 28 | - | written and compared | comfort: as `cam_app` |
| `webrtc`, `webrtc_local` | the live picture for the cloud and the local network | `webrtc`, S97; `auto_uvc.sh` | `cam_app` through `libdelivery.so` | 787 | contains the open projects libpeer (MIT) and media-server (MIT) | written and compared | comfort: camera |
| `auto_uvc.sh`, `60-v4l` | starts and stops the camera programs | hotplug | `cam_util` | - | - | readable in the image | comfort: camera |
| `cam_util` | reads the camera's version and writes its firmware | `auto_uvc.sh` | the camera over USB | 210 | contains dfu-util 0.10 (GPL-2) | written and compared | comfort: camera |
| `ai_capture`, `capture`, `libai_capture.so` | takes single pictures | `master-server`, `display-server`, `web-server`, `load_ai.py` | `cam_app` by shared memory; the chip's video decoder | 165 | - | written and compared | comfort: camera |
| `ai_engine` | finds spaghetti, waste and foreign objects in camera pictures | `master-server`, `load_ai.py` | `libai_capture.so`, `libncnn_yolov5.so` | 3912 | - | written and compared | comfort: checks |
| `yolo_attention` | finds the best line of the pressure advance test in its picture | `master-server` | `libncnn_yolov5.so` | 2781 | package says Apache-2.0 | written and compared | comfort: pressure advance test |
| `detection` | runs the detector on one picture file | no caller found | `libncnn_yolov5.so` | 33 | package says Apache-2.0 | written and compared | not needed: test tool |
| `libncnn_yolov5.so` and its networks | ncnn with Creality's detectors, and 8 trained networks | the programs above | OpenCV | 2858 | package says Apache-2.0 | written and compared | comfort: checks |
| `EMdetection` | measures the flow from pictures of printed lines | `master-server` | OpenCV | 1281 | - | written and compared | comfort: flow calibration; a fixed value prints too |
<!-- end -->

### Libraries of its own

<!-- table: own / Libraries of its own -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `libshm.so` | passes requests for a picture between programs | `cam_app`, `cam_sub_app`, `capture`, `ai_capture` | shared memory | 11 | - | written and compared | comfort: camera |
| `libdelivery.so` | passes the running pictures between programs | `cam_app`, `webrtc` | a local socket | 257 | - | written and compared | comfort: camera |
| `libfmtlog-wrapper.so` | writes the logs of nine programs, rolls and packs the files; the open fmtlog with Creality's changes and an interface for C | the services | files | 30 of 95 | - | written and compared | comfort: only its own programs link it |
| `libCrLog.so` | writes logs: the older logger | `device_manager`, the camera programs, `mcu_util_485`, `webrtc` | files | 13 | - | written and compared | comfort: only its own programs link it |
<!-- end -->

### Tools and scripts

<!-- table: own / Tools and scripts -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `mcu_util` | flashes the main, nozzle and extruder board | `mcu_update` | `/dev/ttyS2`, `/dev/ttyS3` | 10 | - | written and compared | comfort: a board starts its firmware by itself after about 15 s; only for flashing |
| `mcu_util_485` | flashes the boards on the RS485 bus | `mcu_update` | `/dev/ttyS5` | 56 | - | written and compared | comfort: only for flashing |
| `mcu_update` | compares every board with the image and flashes on a difference | init, S13; `master-server`, `upgrade-server` | the two tools above | - | - | readable in the image | comfort: as above; without it a wrong board version stays |
| `keybox`, `get_sn_mac.sh`, `clear_sn_mac.sh` | reads and writes serial number, model, board and MAC in the eMMC's secure area | start scripts, all services | `/dev/mmcblk0` | 49 | - | written and compared | comfort: Creality's scripts choose the configuration with it; on your own Linux you write the choice down |
| `mcu_reset.sh` | switches the power of all boards (GPIO 140) | `board_init`, S20; `master-server` | GPIO | - | in base-files (GPL-2.0) | readable in the image | **must**: the boards have no other power switch |
| `usb_host_5v.sh`, `nozzle_cam_power.sh`, `board_init` | USB hub reset, USB and camera power; the script that runs it and `mcu_reset.sh` | `board_init`, S20 | GPIO | - | in base-files (GPL-2.0) | readable in the image | **must**: `board_init` powers the boards; the USB part is only for stick and camera |
| `brightness.sh`, `screen.sh`, `beep.sh`, `timezone.sh` | backlight, screen on and off, buzzer, time zone | the services | debugfs, PWM, uci | - | beep.sh in base-files (GPL-2.0) | readable in the image | comfort: screen and sound |
| `calc_psd` | the spectrum for input shaping, in C++ | `shaper_calibrate.py` | klippy, by shared memory | 82 | - | written and compared | comfort: only for the shaper calibration; Klipper's own code computes the same in Python (compared on three recorded sweeps: identical spectra) |
| System update | writes a new system into the unused half and restarts | `S99swupdate_autorun`; `master-server` | `swupdate`, U-Boot's settings | - | swupdate package GPL-2.0 | readable in the image | comfort: your own Linux updates in its own way |
| `boot-play`, `music-play`, `play` | the picture and sound at power-on | `play`, S01 | `/dev/fb0`; ends when `/tmp/load_done` appears | 45 | - | written and compared | comfort: only looks |
<!-- end -->

### Data and assets

<!-- table: own / Data and assets -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Screen graphics, font, key sounds | pictures, a Chinese font, five sounds | `display-server`, `audio-server` | - | - | the font is Source Han Sans (OFL by its publisher) | not here | comfort: screen |
| Filament databases | temperatures, flow and pressure advance per filament, one file per model | `master-server`, copied to the user partition | the CFS module reads the copy | - | - | not here | comfort: the CFS module takes flush temperatures from it; the slicer brings its own |
| Error code list | error keys and their screen codes | `master-server` | - | - | - | not here | comfort: `docs/errors.md` lists the keys |
| Calibration and test prints | flow, pressure advance and laser tests | `master-server` | - | - | - | not here | comfort: calibration |
| Certificate files | for the encrypted local connections (inferred) | the services | - | - | - | not here | comfort: make your own |
| Sample prints | ready G-code for each model | copied by `klipper`, S55 | - | - | in the klipper package with its GPL-3 text (COPYING) | not here | not needed: demos |
| Configurations of other models | as the K2 Plus', for its sisters; one more for F008 that the start script never picks | nobody on this model | - | - | in the klipper package with its GPL-3 text (COPYING) | readable in the image | not needed: other models |
<!-- end -->

### Chip vendor (Allwinner)

<!-- table: own / Chip vendor (Allwinner) -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| CedarX: 54 libraries | video and sound codecs, the driver side of the video engine | `ai_capture`, `boot-play` (JPEG), the demos | `/dev/cedar_dev`, `/dev/ion` | 4816 | - | not here | comfort: `ai_capture` links four of them and `boot-play` one, which load others; the demos use the rest |
| `libuapi.so` | memory shared with the video engine | `ai_capture`, `boot-play` | `/dev/ion` | 45 | - | written and compared | comfort: camera |
| `libwifimg-v2.0.so`, `libwirelesscom.so` and their settings | Wi-Fi management over wpa_supplicant | `wifi-server` | wpa_supplicant | 251 | - | written and compared | comfort: any network manager does it |
| `ota-burnboot0`, `ota-burnuboot`, `libota-burnboot.so` | writes boot0 or U-Boot to the eMMC | `swupdate` | `/dev/mmcblk0` | 48 | - | written and compared | comfort: only for Creality's system update |
| `tinyplayer`, `libtinymp3.so` | plays the start sound | `music-play` | ALSA | 47 | links libmad (GPL-2) | written and compared | comfort: sound |
| `adbd`, `adb_shell`, `setusbconfig` | Android's debug bridge on the USB port | `adbd`, S80 | a PC on USB | 194 | - | not here | not needed: ssh does the job |
| `librpmsg.so`, `librpbuf.so`, `amp_shell`, `rpmsg_test`, `rpbuf_test` | test tool for the link to the chip's DSP | no program outside this row names them | `/dev/rpmsg*` | 71 | - | not here | not needed: nothing uses the DSP |
| `wl` | Broadcom's Wi-Fi test tool | by hand | the Wi-Fi driver | - | in base-files; Broadcom's own | not here | not needed: test tool |
| `libsetlbf.so` | writes a program's output at once | `procd`, for services with logged output | - | 2 | in procd (GPL-2.0) | written and compared | comfort: comes with procd, which is upstream's |
<!-- end -->

### Factory, tests and demos

<!-- table: own / Factory, tests and demos -->
| Part | What it does | Started by | Talks to | Functions | Licence | Source here | Needed? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `factory_stress_test.sh`, `fbviewer`, `fbtest`, test pictures | shows test pictures in the factory test | `app`, when a factory mark is set | `/dev/fb0` | 53 | fbviewer is the open fbv (inferred from its help text) | not here | not needed: factory |
| Allwinner demos | example for the video and sound codecs | by hand | CedarX | 126 | - | not here | not needed: demos |
| `wifi`, `wifi_daemon`, `mtop`, `cpu_monitor`, `getevent` | test tool | by hand | - | 110 | - | not here | not needed: test tools |
<!-- end -->

## Open source

The version is the one of the first package in the row, as the image states it.

<!-- table: open -->
| Part | Version | Licence | What it is for here | Needed? |
| --- | --- | --- | --- | --- |
| OpenWrt base: base-files, procd, ubox, ubus, uci, netifd, fstools, logd, block-mount | 2021-03-08-2cfc26f8-1 | GPL-2.0, LGPL-2.1, ISC | init, services, network, mounts; the package data | **must**: as init and base system of any Linux; ubus only for Creality's services |
| BusyBox | 1.33.2-1 | GPL-2.0 | shell and small tools | **must**: any shell and coreutils |
| GNU C library, GCC runtime | -3 | LGPL/GPL-3.0 with GCC exception | every program | **must**: every program |
| Klipper | 072cce1 | GPL-3.0 | what Creality left as it was: 66 host files, documents, scripts; also klippy's own Python environment | **must**: take Creality's public repository, not upstream |
| Python 3.9 | 3.9.12-1 | Python-2.0 | klippy, Moonraker | **must**: the compiled modules are for 3.9; the Python form runs on it too |
| Python packages: NumPy, greenlet, cffi, Jinja2, Tornado, pyserial and others | 1.20.1-1 | BSD, MIT, Apache-2.0, LGPL-2.1, EPL | klippy needs greenlet, cffi, Jinja2, pyserial and NumPy; Moonraker the rest | **must**: from pip |
| Moonraker | dde9bcc | GPL-3.0 | the web interface to Klipper; 5 of its files changed by Creality, 44 as upstream | comfort: needed for Fluidd and slicers |
| Fluidd | 1.30.0 | GPL-3.0 | the web page | comfort: or Mainsail |
| nginx | 1.19.6-2 | BSD-2-Clause | serves Fluidd | comfort: web page |
| U-Boot tools | 2021.01-1 | GPL-2.0 | read and set U-Boot's settings | comfort: for system updates |
| swupdate | 2019.11-5 | GPL-2.0 | writes a system update | comfort: for system updates |
| Dropbear | 2020.81-2 | MIT | ssh | comfort: any ssh server |
| wpa_supplicant and hostapd, iw, ip | 2020-06-08-5a8b3662-40 | BSD-3-Clause, GPL-2.0 | Wi-Fi and network | comfort: network |
| FFmpeg with x264, LAME, FDK-AAC | 4.3.6-1 | GPL-2.0-or-later (as built), FDK-AAC licence | time lapse, previews | comfort: camera |
| OpenCV | 4.1.2-1 | Apache-2.0 | camera checks | comfort: checks |
| FFTW, KissFFT | 3.3.8 | GPL-2.0-or-later, BSD-3-Clause (upstream's; no field in the packages) | KissFFT for `calc_psd`; nothing in the image links FFTW | comfort: calibration |
| ALSA and sound libraries | 1.1.8-1 | LGPL-2.1, GPL-2.0 | sound | comfort: sound |
| libhv, libwebsockets, libnice, libsrtp, Paho MQTT, Aliyun SDKs, curl | v1.3.3 | BSD, LGPL-2.1, EPL-2.0, Apache-2.0, MIT | local network, cloud, live picture | comfort: Creality's services |
| fmtlog, JSON, protobuf, XML and picture libraries | ebc9a6c | MIT, BSD, GPL-2.0 and others | Creality's services | comfort: Creality's services |
| D-Bus, GLib | 1.12.12-1 | AFL-2.1, LGPL-2.1 | no Creality service uses D-Bus | comfort: `webrtc` links GLib |
| udev and USB data | 3.2.9-1 | GPL-2.0, LGPL-2.1 | device names | comfort: any udev |
| File systems: e2fsprogs, dosfstools, NTFS-3G, FUSE | 1.45.6-2 | GPL-2.0, GPL-3.0, LGPL-2.1 | checks the user partition, reads USB sticks | comfort: base system |
| OP-TEE client | 3.7.0-1 | BSD-2-Clause | `tee-supplicant`; no Creality program calls it | not needed: no user found |
| v4l-utils | 1.20.0-1 | GPL-2.0, LGPL-2.1 | finds the camera's formats | comfort: camera |
| p7zip, rsync, jq, netcat | 16.02 | LGPL-2.1 (upstream's), GPL-3.0, BSD, MIT | called by Creality's scripts and services | comfort: Creality's services |
| OpenSSL, certificates, crypto libraries | 1.1.1n-1 | OpenSSL, LGPL-2.1, GPL-2.0, ISC | https, updates | comfort: network |
| Time zone data | 2021a-1 | public domain | local time | comfort: base system |
| Test tools: strace, gdbserver, htop, iozone, iperf, evtest, memtester, stress, can-utils | 5.10-1 | GPL-2.0, LGPL-2.1, GPL-3.0, BSD | by hand; memtester and stress in the factory test | not needed: test tools |
| Other libraries | 1.2.11-4 | their own, all open source | linked by the above | - |
<!-- end -->

## Check this page

```bash
python3 tools/decompile/system_census.py ~/k2-firmware/1.1.8.0/rootfs
```

This compares the page and [`system.tsv`](system.tsv) with your copy of the image. `--write` makes the tables again after a
change in `system.tsv`.
