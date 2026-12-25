# Contract: the files it reads and writes

You need this page when you read or write one of the files of `master-server` with a program of your own. Begin with
[master-server](../../../../docs/master_server.md).

`master-server` 1.1.8.0. Every path is built once at start by `FileManager.c`. Addresses are the functions in stock that open the
file; a file name is the source file that the binary's own log lines name.

`U` stands for `/mnt/UDISK/creality/userdata`, `D` for `/etc/sysConfig/defData`.

## Shared with other programs

These are the ones a replacement must keep exactly. The other side reads or writes them too.

| file | here | other side |
|---|---|---|
| `U/box/tn_data.json` | read: slot map `0x49b1c`, `0x900d4`; key `enable` `0xe9758` | klippy's `box_wrapper` writes it, without a lock |
| `U/config/user_print_refer.json` | write `0x32f2c`, read `0x33bf8`: preferences for power cut, camera checks, temperatures | klippy's `pause_resume.py` reads `power_loss.switch` |
| `U/box/material_database.json` | read `0x187f6c`, `0x734a8`; replaced when a newer one ships `0x3ca74`, `0x11bc68` | the cloud app brings new ones |
| `/mnt/UDISK/printer_data/config/printer.cfg` | read `0x943f8`, `0x93d9c`: is there a saved mesh, pressure advance | klippy |
| `/tmp/.mcu_version`, `/tmp/.485_mcu_version` | read `0xf97a4`, `UpgradeManager.c` | the board update scripts write them |
| `/tmp/creality/monitor_execute_run` | removed or touched before a restart of another program `0x1a8fb8`, `0x1a90cc` | the watchdog `Monitor` |
| `/tmp/creality/gcode_file_info.json` | write: the file list; the screen, the app and the LAN page are told by a message | they read it |

The gcode files are in `/mnt/UDISK/printer_data/gcodes`; Fluidd and the LAN page put them there.

## Print

| file | content | written | read |
|---|---|---|---|
| `U/config/current_work_info.json` | the running print, for a start after a power cut | `0xe7b08` | `0xe94f8` |
| `U/config/z_pos.json` | last Z height | `0x3bd44` | `0x3bcc4` |
| `U/config/print_para_config.json` | flow limits | `0x3b1d0` | `0x90844` |
| `U/history/print_history_record.json` | finished prints | `0x37e40`, `0x38210` | `0x380d8`, `0x386f8` |
| `U/history/humbnail/<time>.png` | preview per print; the folder is spelled so | `0xdd6a4` | the screen |
| `/tmp/creality/original/current_print_image.png` | preview of the running print | `0xdf4fc` | the screen |
| `U/delay_image/delay_image_info.json`, `cover/`, `video/` | timelapses | `0x39258`, `0x3a2b8` | `0x39780` |

`current_work_info.json` is deleted when a print ends normally (`0xfa564`).

## CFS

| file | content | written | read |
|---|---|---|---|
| `U/box/material_box_info.json` | all slots; rewritten after **every** box status, changed or not | `0x1825b0`, `materialManager.cpp` | `0xe2d60` and three more |
| `U/box/material_modify_info.json` | what the user entered for a slot | `0x180ca8`, `0x3c6e0` | `0x181c00`, `0x3ccf0` |
| `U/box/material_box_config.json` | auto refill, pre-loading | `0x3db80` | `0x3d8f4` |
| `U/box/material_option.json`, `material_dry_info.json` | lists for the screen | `0x3ca74` | the screen |

## Settings and faults

| file | content | written | read |
|---|---|---|---|
| `U/config/system_config.json` | language, light, sound, self-test, names | `0x2e94c` | `0x2f844` |
| `U/config/system_version.json` | model and versions | `0x2e2b4` | `0x2e4c0` |
| `U/config/user_data_not_deleted.json` | what survives a reset | `0x2de8c` | `0x2dffc` |
| `U/fault_code/fault_code_info.json` | shown faults | `0x3a7ec`, `0x3ac30` | `0x3a570` |
| `U/config/device_structure_config.json`, `cam_detect_config.json`, `laser_offset_info.json` | per printer: camera, laser | `0x3ae14`, `0x3b730`, `0xd18c8` | `0xbb3c8`, `0x3b8dc` |
| `/mnt/UDISK/machine_production_info` | factory data | `0x3ba94` | `0x3ba94` |
| `/etc/hostname` | the printer's name | `SaveFile.c` | at start |
| `D/...` and `/etc/sysConfig/*.json` | defaults, copied when a file above is missing | never | `0x3d5d4`, `0x3ca74` |

## File lists

`GcodeManager.c` watches the gcode folders and keeps one list per place, with previews beside it:
`/mnt/UDISK/creality/local_gcode/local_gcode_file_info.json` for the internal storage and
`/mnt/UDISK/creality/udisk_gcode/udisk_gcode_file_info.json` for a USB stick, each with the folders
`humbnail/` and `original/` (`0xb3758`, `0xb3e18`, `0xb419c`). The CFS colour match (started by `0x18e60c`)
goes through both lists, or the one it is given, adds a field `match` to every gcode file, also inside folders
(`0x18de28`, `colorMatch.cpp`), and writes the list back (`0x18e55c`). It stops early when the USB stick is pulled.

## Updates

`/mnt/UDISK/creality/upgrade/upgrade_info.json` is written before an update and removed at the first start after it
(`0x11bc68`, `UpgradeManager.c`). That start also empties the file list folders above. At the end of a system update,
before the restart, `/mnt/UDISK/printer_data/config/*` is deleted except for `printer.cfg` (`0x11ad84`).

## Usage records

What the printer writes down about its use. Three files a day in `/mnt/UDISK/creality/gui/config/`, named after the
printer's date: `pipe-<YYYYMMDD>.json` (almost everything), `print_list-<YYYYMMDD>.json` (finished prints) and
`statistic-<YYYYMMDD>.json` (faults). Records are JSON texts one after the other with the byte 3 behind each. The same
text goes into `master-server.log`.

Two other programs name these files. `log_main` names all three; it sends usage records to Creality, and the watchdog
starts it only when the user has agreed to send reports ([all programs](../../../../docs/programs.md)). `display-server`, the
screen's program, names `pipe` and `statistic`. What either of them takes out of the files was not read here.
`master-server` itself writes them without asking for that agreement.

Every record has the time in milliseconds (`reqId`), its number (`code`), the printer's serial number (`dn`) and the part
below (`data`). A print is named by the serial number and the time of its start. Nothing is written while the printer's
clock stands before 2 January 2025.

| Number | Written when | Holds |
|---|---|---|
| 500 | the first start of a new printer | the serial numbers of the connected CFS boxes |
| 501 to 507 | only while a new printer is being set up, before its first self-test: language chosen (501), privacy terms accepted (502), network chosen (503), connected (504), not connected (505), signed in to Creality Cloud (506), looked for an update (507) | the language; Wi-Fi or hotspot; the printer's **network address**; why and where the connection failed; the **cloud account's number** and the time zone; whether there was an update and how long the search took |
| 509 | a self-test ends | how long it took, how many steps passed and failed |
| 512 | a print starts | the **file's name** and size, where it came from (cloud, computer, USB stick, printer), the number of channels, whether a CFS is used |
| 513, 514 | the preparation of a print begins and ends | the number of steps, the temperatures asked for; how long heating, levelling and cleaning took, and the step that failed |
| 515, 516 | the first layer begins and ends | nozzle and bed temperature, the layer's height, how long it took |
| 520 | a print has ended well | how long it took, the layers, the filament used and planned |
| 522 | once a day while nothing is printed | how many prints that day and how long, the printer's running time in all, whether a CFS is connected, the last print |
| 523 | a print pauses | the reason, how far it was |
| 527, 528 | a print is cancelled (527) or ends with a fault (528) | the reason of a fault, how long it ran, the layers, the filament used and planned |
| 553 | a system update has ended | the old and the new version, where it came from, how long it took |
| 557 | a CFS box is connected or taken off | its serial number, type and firmware version, its place in the chain |
| 558 | filament is loaded or unloaded by hand, or a spool with a chip is put in | the slot, type and colour, whether it worked |
| 559 | a spool loses another tenth, and at the end of each print for every filled slot | the slot, the filament's type, name, maker and colour, what is left |
| 560 | a spool falls to 75, 50, 25 or 0 % | the same, without name and maker |
| 561, 562, 563 | drying in a CFS is switched on or off (561), runs (562: every hour and at each new phase), has ended (563) | mode, temperatures, humidity, time gone and left |
| 610 | the camera took a picture for the records: in the preparation, after the first layer, then every five minutes at most, at a pause, at a stop, at the end | why it was taken, the picture's file name, the layer, the print's number in the cloud. The newest **picture** of each kind stays in the same folder |
| 701 | a print ends (file `print_list`) | klippy's entry for its print history: **file name**, times, filament, temperatures, slicer, the model's size, the materials, the faults of this print |
| 703 | a fault appears (file `statistic`; `code` is the fault's number) | the fault's text, the print |
| 705, 714 | a print starts (705); each step of it begins, ends or fails (714) | whether the CFS is on; the step |
| 706 | every hour, every ten minutes during a print, at each fault and at the end of a print | all temperatures and fans, position, progress, the bed's measured heights, temperature and humidity of each CFS box |
| 707 | a print has ended well | each CFS box with its serial number, and the maker, type, name and colour of the filament in each slot |
| 710 | a motor reports a fault | the motor's own data with its serial number |
| 713 | the motors have started | the settings and the serial number of each motor |

The code can write 44 more numbers, but nothing in this version calls them: 508, 510, 511, 517, 519, 521, 524 to 526, 529
to 552, 554 to 556, 564 to 566, 581 to 583, 608 and 709. Number 518, a change to another channel, is never written either: the
function that notices the change is not called. The remembered day and running time of 522 are in `heartbeat_state.json`
in the same folder, an update that waits for its restart is in `key553_session.json` beside `upgrade_info.json`.

Addresses: the records are built in `0x12f5b8` to `0x134b04` (`Control/DataTrackingKeys.cpp`) and in `0xe1528` to
`0xe5bf8` (`Control/DataTracking.c`), and written in `0xafb28` (`Control/DataTrackingUtils.c`).

## Commands it runs

| command | when |
|---|---|
| `/etc/init.d/klipper stop`, `/usr/bin/mcu_reset.sh`, `FORCE=<board> /etc/init.d/mcu_update start`, `/etc/init.d/klipper start` | a board is lost (`0xf97a4`) |
| `/etc/init.d/klipper stop`, `/usr/bin/mcu_reset.sh`, `sync && reboot -f` | restart from a menu (`0xe62d4`) |
| `rm -rf` on logs, history, configs and more | reset to factory state (`0xea91c`) |
| `7z x`, `find ... -exec cp`, `rm -rf`, `mkdir -p` | unpacking 3MF files |
| `ai_engine`, `ai_capture`, `ffmpeg` | camera checks and timelapses (`AppPrint.c`, `0x1ad6cc`) |

A replacement should start these programs directly with an argument list, not through a shell.

## How it writes

- **Safe**: `0x2c460` (`SaveFile.c`) writes `<path>.tmp`, syncs, renames. Only `system_config.json` and
  `system_version.json` are written this way.
- **Everything else** is written in place with json-c. A power cut in that moment leaves a cut file. A replacement
  should use the safe way for all of them.
