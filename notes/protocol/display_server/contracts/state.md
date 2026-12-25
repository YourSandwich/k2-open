# Contract: what the screen reads, and what it does by itself

You need this page when you write a screen program of your own that works with Creality's `master-server`. Begin with [Touch
screen](../../../../docs/touch_screen.md).

`display-server` 1.1.8.0, read from the binary; addresses are functions in it. What it sends is in [commands.md](commands.md).

## Answers and news from `master-server`

The screen handles these numbers on its queue and drops every other (`0x242d8`):

| number | what it does |
|---|---|
| 303, 305, 307 | copy settings, display parameters or device state out of `/device_state_shm`, compare with the copy before, and refresh what changed |
| 351, 353, 355 | read objects, CFS slots, maintenance counters out of their shared memory |
| 335 | record of the print: name, picture, times |
| 363; 325; 321; 323; 317; 319 | settings of the CFS; camera checks; time-lapse; power loss; warm-up temperatures; PID presets |
| 327, 329 | Wi-Fi state; networks in reach |
| 331, 202, 349 | updates to be had; progress of an update; result of the last one |
| 337 | result of a command, with the field that was asked for |
| 343, 365 | account data are in the file; the account changed |
| 201, 203 | a measured point of the bed; result of a PID test |
| 205 | text of a running factory reset |
| 309, 311, 313, 315, 333 | answers to questions that stock's screen does not ask |
| 339 | the log was uploaded |
| 345, 347 | accelerometers; sensors of the CFS |
| 357, 359 | picture of the laser test; of the camera test |
| 364 | a slot was changed: JSON text |
| 367 | download of a file: state, percent |
| 368 | a fault text of the production system |
| 300, 5000 | test texts, for the log |

After a news message with an empty payload the data are already in the shared memory.

## Shared memory

Four segments of POSIX shared memory with a named semaphore each. The screen opens them at the first use
(`sem_open(name, 0)`, `shm_open(name, O_RDWR)`), takes the semaphore, copies and gives it back. It never writes.

| segment | semaphore | content |
|---|---|---|
| `/device_state_shm` | `/device_state_sem` | binary, 0x6fb8 bytes: the three blocks below |
| `/print_object_shm` | `/print_object_sem` | JSON text: the objects of the print |
| `/materail_box_shm` | `/materail_box_sem` | JSON text: boxes and slots of the CFS |
| `/dev_maintain_shm` | `/dev_maintain_sem` | JSON text: maintenance counters |

The spelling is stock's. The binary segment is three C structures one after the other, little endian, natural alignment. Our
`programs/master_server/include/` has them with every field at stock's offset: `SystemConfig` in `SaveFile.h` at 0, `UpdataPara` at 0x338
and `DeviceState` at 0x5740, both in `ShareState.h`. The screen's program reads the following fields and no others; only
`ServerMessage.c` reads them.

**Settings**, offsets in the segment:

| offset | field | meaning |
|---|---|---|
| 0x000 | `sysVersion` | text |
| 0x1a4 | `model` | number of the printer model |
| 0x1c8, 0x1cc, 0x1d0 | `bedLength`, `bedWidth`, `bedHeight` | mm |
| 0x1f4 | `deviceMac` | twelve hex digits |
| 0x218 | `deploySetting` | which cloud |
| 0x220 | `language` | 0 to 10; 0 Chinese, 1 English |
| 0x224, 0x228, 0x22c | `soundSize`, `soundSw`, `soundEffect` | loudness, on, which sound |
| 0x230, 0x234 | `lightSw`, `lightValue` | light |
| 0x238 | `wifiSw` | |
| 0x23c, 0x244, 0x248, 0x250 | `themeMode`, `screensaver`, `screenValue`, `fullScreen` | screen; brightness in percent |
| 0x240 | `selfTestSw` | 1 as long as the first start is not finished |
| 0x254 | `autoPowerOff` | |
| 0x25c | `totalTime` | time of all prints |
| 0x284, 0x288, 0x28c, 0x294 | `serverConfig`, `upgradeRemind`, `serverLocal`, `agreePrivacy` | |
| 0x2dc, 0x324, 0x328, 0x32c | `dataCollect`, `smartLightSw`, `hotbedWaitSw`, `darkUpgradeSw` | |
| 0x334 | `factoryTestType` | new in 1.1.8.0 |

**Display parameters**, offsets from 0x338:

| offset | field | meaning |
|---|---|---|
| 0x00, 0x01 | `powerLossSwitch`, `filamentSensorEnabled` | bytes |
| 0x04 to 0x18 | `hotendPid`, `bedPid` | P, I, D |
| 0x33c0 | `homingOrigin` | X, Y, Z, E; Z is the offset |
| 0x33d0 to 0x341c | `axisOffset`, `stepValue`, `axisMaxAccel`, `axisMaxSpeed`, `axisMaxJerk` | four numbers each |
| 0x3420, 0x3424 | `levelPointsX`, `levelPointsY` | points of the bed mesh |
| 0x3430 | `lastZResult` | double |
| 0x3450 | `fanFeedback` | |
| 0x3454 to 0x346c | `stepperXMax`, `Y`, `Z`; `stepperXMin`, `Y`, `Z` | the printer's range |
| 0x53e4 to 0x53ec | `bedSizeX`, `bedSizeY`, `bedSizeZ` | |
| 0x53fc | `nozzleDiameter` | |
| 0x5400, 0x5404 | `check_cut_pos_x_max`, `_min` | float |

**Device state**, offsets from 0x5740. The header has the unit beside each field:

| offset | field | meaning |
|---|---|---|
| 0x00, 0x04 | `klipperReady`, `configReady` | 1: connected |
| 0x08 | `udiskMounted[0]` | 1: a USB stick is there |
| 0x14, 0x18 | `cameraIsExist` | camera of the chamber, of the nozzle |
| 0x1c | `laserIsExist` | |
| 0x2c | `printState` | state of the print: 0 none, 1 prints, 2 paused, 3 finished, 4 ended by a fault, 5 stopped; 10 to 13 on the way, 12 resuming, 13 stopping |
| 0x48, 0x54, 0x58, 0x5c | `fanSpeed` | speed of the fans: model, throat, board, chamber |
| 0x60, 0x64, 0x68 | `fanPercentage` | set value of the fans: model, case, auxiliary |
| 0x78 | `motorReady` | motors are on |
| 0x84 | `pauseStatus` | of an older serial printer; never set here |
| 0x88, 0x8c | `materialDetector` | filament at the sensors; both 0 means there is some |
| 0x90, 0x94 | `printSpeed`, `printFlow` | speed and flow in percent |
| 0xa0 | `printProgress` | hundredths of a percent |
| 0xa4, 0xa8 | `currentLayer`, `layerCount` | layer, number of layers |
| 0xac, 0xb8 | `nozzleTemp[0]`, `nozzleTarget[0]` | nozzle: temperature, target |
| 0xd4, 0xe8 | `bedTemp[0]`, `bedTarget[0]` | bed: temperature, target; model 1002 has them in `[1]` |
| 0x114, 0x11c | `chamberHeaterTemp[0]`, `chamberTarget[0]` | chamber: temperature, target |
| 0x12c | `chamberTemp[0]` | chamber by a second sensor; other models show this one |
| 0x130, 0x134, 0x138 | `printTime`, `remainTime`, `filamentUsed` | seconds; seconds; hundredths of a mm |
| 0x13c, 0x140 | `autoLevelProgress`, `autoPidProgress` | percent of the bed measurement, of the PID test |
| 0x144 | `unused144` | nothing sets it, and the page drops it |
| 0x148 | `fault` | `code`, `error`, a text |
| 0x1160 | `repoPlrStatus` | ask whether to go on with a print that a power cut ended |
| 0x1164, 0x1174 | `livePosition`, `position` | X, Y, Z in thousandths of a mm; the first is what the screen shows |
| 0x1184 | `homed` | X, Y, Z |
| 0x1194, 0x1198 | `klipperStatus`, `klipperPrint` | |
| 0x139c | `qmodeFlag` | quiet mode |
| 0x13a0 to 0x1420 | `prepareStage`, `prepareStep`, `prepareStepCount`, `prepareStepIndex` | the steps before a print |
| 0x1424, 0x1428 | `loadMaterial`, `quitMaterial` | state of loading, of unloading |
| 0x142c | `mqttState` | 4: connected with the cloud |
| 0x1430, 0x143c | `exportLogProgress`, `exportLogState` | upload of the log: percent, state |
| 0x1434, 0x1438 | `scanFileProgress` | percent of reading the file lists: internal, USB stick |
| 0x1440, 0x1444 | `beltCurTension` | tension of the two belts |
| 0x1448, 0x1450 | `cutState`, `cutPosX` | cutter: state (byte), position in X (double) |
| 0x145c, 0x145d | `presState`, `presData` | test of the axis twist: state, measured values as JSON text |

Temperatures are hundredths of a degree and are shown rounded to a whole one (`0x15f60`).

## Files

Paths come from the table in `ConfigFile/FileManager.c`, which `master-server` shares;
[files.md](../../master_server/contracts/files.md) says what is in them.

**Read:**

| file | for |
|---|---|
| `/mnt/UDISK/creality/local_gcode/local_gcode_file_info.json`, `.../udisk_gcode/udisk_gcode_file_info.json`, `/tmp/creality/gcode_file_info.json` | the file lists, internal, USB stick, folder |
| `/mnt/UDISK/creality/userdata/history/print_history_record.json` | printed files |
| `/mnt/UDISK/creality/userdata/delay_image/delay_image_info.json` | time-lapse videos |
| `/mnt/UDISK/creality/userdata/box/material_database.json`, `material_option.json`, `material_dry_info.json` | materials |
| `/mnt/UDISK/creality/userdata/cloud/user_info.json` | name and picture of the account; encrypted |
| `/mnt/UDISK/creality/userdata/fault_code/fault_code_info.json`, `/etc/sysConfig/defData/error_code_map.json` | list of faults |
| `/mnt/UDISK/printer_data/config/printer.cfg`, `factory_printer.cfg` | the bed mesh |
| `/tmp/creality/bind_qrcode.png`, `user_service_qrcode.png` | QR codes, made by other programs |
| `/tmp/.mcu_version`, `/tmp/.485_mcu_version` | versions of the boards |
| `/mnt/UDISK/machine_production_info` | serial number, on test pages |

**Written by the screen itself, without `master-server`:**

| what | where |
|---|---|
| `/tmp/load_done` | empty; the first state has arrived, the boot picture may go |
| `/mnt/UDISK/creality/userdata/user_agree_root` | created or removed on the root page; then `/etc/init.d/dropbear restart` |
| `/mnt/UDISK/creality/gui/config/statistic-<date>.json`, `pipe-<date>.json` | usage records |
| three marks of the factory below `/tmp/creality/` | which test pages are open |
| `/mnt/UDISK/creality/produceInfo/machine_test_info.json` | results of test pages |
| `/tmp/creality/readme_system_info.json` | a summary for the log archive |
| the log archive | the screen packs it with `7z` and copies it to `/mnt/exUDISK` |
| gcode files and videos | copied between the USB stick and the internal memory, and deleted |

**Other programs it runs:** `screen.sh on` and `off` for the backlight, `ffmpeg` and the camera capture for one picture with a fault,
`ip`, `ifconfig` for the network page; on test pages `beep.sh`, `nozzle_cam_power.sh`, `brightness.sh`, `mcu_reset.sh`; `sync && reboot -f` for a restart;
`killall -9` for `app-server`, `master-server` and itself, which `procd` starts again.

## Linux

| need | what stock uses |
|---|---|
| picture | `/dev/fb0`: `FBIOGET_FSCREENINFO`, `FBIOGET_VSCREENINFO`, `mmap`; 32 bits per pixel, line length from the driver |
| panel | 480 x 800 in portrait; the program draws 800 x 480 and turns the picture itself |
| touch | `/dev/input/event0`, not blocking: `ABS_X`, `ABS_Y`, `ABS_MT_POSITION_X`, `_Y`, `ABS_MT_TRACKING_ID` (0 down, -1 up), `BTN_TOUCH`; one finger |
| font | `/etc/sysConfig/defData/SourceHanSansCN-Normal.otf` through FreeType; the numbers in eleven fonts inside the program |
| pictures | PNG files in `/etc/sysConfig/UIResource/K1/`, and 208 pictures inside the program |
| backlight | `screen.sh` |
| libraries | FreeType, libpng, libjpeg, json-c, protobuf-c, OpenSSL, inotifytools, fmtlog |

inotify watches the gcode folders, so that a new file appears without a question.

**Loop.** One thread draws: every 5 ms it gives LVGL the time that passed and lets it work, under one lock (`0x289168`). A second thread
reads the queue and takes the same lock. A third counts seconds: when the drawing thread has not come round for 30 s, the program
kills itself with signal 9 and `procd` starts it again (`0x2890c8`).
