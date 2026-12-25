# display-server: the source files of stock 1.1.8.0

You need this page when you look for the file behind a page of the touch screen, or want to know what a page can move or
heat.

`display-server` is the program on the printer's touch screen. It draws the pages, sends what is pressed to `master-server` and shows
what `master-server` answers. It never talks to klippy itself. It is written in C by Creality on the open library LVGL. This page lists
its source files and what each is for. What it sends and reads is in [commands](contracts/commands.md) and [state](contracts/state.md),
the faults it shows in [dialogs](dialogs.md). With what it is built again, and the proof, is in [build](build.md).

**In numbers:** 103 source files, 3334 functions of Creality's own. 3334 functions (100 %) in 103 files are rewritten, 280 of them in the files
it shares with `master-server`; each has its table in `tests/display_server/parity/`. 0 are missing. About one function in five is never used.

## How to read the table

- **stock file**: the path in the binary's log lines and assertions. A name in brackets is made up here: that file leaves
  no name.
- **functions**: functions in the file's own code, counted from the binary. LVGL and protobuf code are not counted.
- **unused**: functions of the file that nothing in the program can reach from its start, neither by a call nor by an
  address. A 1:1 copy needs them, a replacement does not.
- **rewritten**: how much of the file has a counterpart in C in this repository.
- **touches**: what a button of the page can cause at the printer. *moves, heats, cuts*: it sends such commands. *print*:
  it can start, stop or change a print. *flashes*: it can start an update.

The names tell the history: the pages were drawn for the K1 (`k1_horizontal_ui`) with SquareLine Studio, and spelling
slips in stock's names (`Vedio`, `Dubug`) are kept.

### The frame every page stands on

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `UserMain/ARM_Main.c` | 10 | 1 | the program's start: log, signals, frame buffer and touch device, threads, the loop that draws | whole | no |
| `Message/ServerMessage.c` | 245 | 11 | the message queues and the shared memories: packs every command, unpacks every answer, keeps a copy of the state | whole | print, moves, heats |
| `custom/commu_thread.c` | 8 | 1 | takes the events of `ServerMessage.c` and changes the pages; two functions of 38 KB and 24 KB do nearly all of it | whole | no |
| `custom/lvgl_cmd.c` | 116 | 16 | one small function per command a button can send | whole | print, moves, heats, flashes |
| `custom/lvgl_horizontal_screen_interface.c` | 79 | 5 | what the event thread calls on the pages: file lists, progress, states of calibrations and of maintenance | whole | moves |
| `custom/custom.c` | 14 | 4 | the start of the pages, product data, a stress test with random touches | whole | no |
| `custom/mystyle.c` | 3 |  | styles, and the fonts FreeType reads from a file | whole | no |
| `k1_horizontal_ui/ui.c` | 12 | 3 | the number of the page in front: opens and closes pages | whole | no |
| `k1_horizontal_ui/data_tracking.c` | 10 |  | usage records as JSON files, with a camera picture at a fault | whole | no |
| `k1_horizontal_ui/ui_Screen_Widgets.c` | 90 | 9 | every pop-up: faults with their buttons ([dialogs](dialogs.md)), questions, progress, the rating after a print | whole | print |
| `k1_horizontal_ui/ui_custom_messagebox.c` | 17 | 13 | the pop-up with a title, a text and buttons | whole | no |
| `k1_horizontal_ui/ui_custom_numbers_keys.c` | 8 |  | the number keys | whole | no |
| (untagged: language) | 2 |  | the number of the language, 0 to 10, and about 800 tables with the texts of all pages | whole | no |
| `k1_horizontal_ui/ui_Screen_OFF.c` | 7 |  | the dark page while the screen sleeps | whole | no |

### Printing and files

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `k1_horizontal_ui/ui_screen_PrintHome.c` | 134 | 18 | the home page, at rest and while printing: progress, temperatures, light, pause, resume, stop | whole | print, heats |
| `k1_horizontal_ui/ui_screen_Preview.c` | 62 | 12 | one file before the print: picture, material, calibration, "Print" | whole | print |
| `k1_horizontal_ui/ui_screen_multi_color_printer.c` | 69 | 12 | which slot of the CFS prints which colour of the file | whole | print |
| `k1_horizontal_ui/ui_screen_FileManage.c` | 67 | 1 | the file lists: internal, USB stick, printed; sort, copy, delete | whole | no |
| `k1_horizontal_ui/ui_screen_SubDir.c` | 48 |  | the same for one folder | whole | no |
| (untagged: one entry of the file list) | 17 | 5 | one file or folder in such a list | whole | no |
| (untagged: list of printed files) | 31 |  | the list of prints | whole | no |
| `k1_horizontal_ui/ui_custom_print_history_part.c` | 11 | 2 | one print in that list | whole | no |
| `k1_horizontal_ui/ui_Screen_ExcludeObject.c` | 26 | 2 | leave out one object of a running print | whole | print |
| `k1_horizontal_ui/ui_screen_CameraList.c` | 12 |  | the list of time-lapse videos | whole | no |
| `k1_horizontal_ui/ui_screen_VedioInfo.c` | 15 |  | one video: export, upload | whole | no |
| `k1_horizontal_ui/ui_custom_vedioinfo_part.c` | 8 | 1 | one video in the list | whole | no |

### Moving, heating, calibration

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `k1_horizontal_ui/ui_screen_AxisMove.c` | 162 | 14 | moves, extrusion, temperatures, fans, speed; the calibrations; the camera checks | whole | moves, heats, cuts |
| `k1_horizontal_ui/ui_Screen_ExpertMode.c` | 13 |  | the way to the expert pages | whole | no |
| `k1_horizontal_ui/ui_screen_ExpertHotPid.c` | 19 |  | PID test of the nozzle | whole | heats |
| `k1_horizontal_ui/ui_screen_ExpertBedPid.c` | 19 | 13 | PID test of the bed | whole | heats |
| `k1_horizontal_ui/ui_screen_ExpertTraffic.c` | 20 | 2 | flow in percent | whole | print |
| `k1_horizontal_ui/ui_screen_ExpertZoffset.c` | 19 | 1 | Z offset | whole | print |
| `k1_horizontal_ui/ui_screen_ModuleTest.c` | 38 | 2 | test of the extruder: strain gauge, load and unload, cutter taken out and put in | whole | moves, heats, cuts |
| `k1_horizontal_ui/ui_Screen_BedMeshAdjust.c` | 20 | 17 | measure the bed by hand or by itself, and its values | whole | moves |
| `k1_horizontal_ui/ui_screen_DetectionAI.c` | 31 | 20 | the camera checks on a page of their own | whole | no |
| `k1_horizontal_ui/ui_screen_Adjustment.c` | 57 | 50 | an older page for moves, temperatures and speed | whole | moves, heats |

### Filament and CFS

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `k1_horizontal_ui/ui_screen_multi_color_box.c` | 148 | 9 | the CFS and the spool holder: slots, humidity, load, unload, read a tag | whole | moves, heats, cuts |
| `k1_horizontal_ui/ui_screen_multi_color_common.c` | 110 | 16 | the data of boxes, slots and materials that the pages share | whole | no |
| `k1_horizontal_ui/ui_screen_material_info.c` | 40 | 6 | brand, type, name, colour and temperatures of a slot | whole | no |
| (untagged: drop-down list) | 28 |  | a drop-down list of its own, for brand, type and name | whole | no |
| `k1_horizontal_ui/ui_Screen_ManualDrySetting.c` | 60 | 3 | dry filament: temperature, time, start and stop | whole | heats |
| `k1_horizontal_ui/ui_Screen_AutoDrySetting.c` | 23 |  | dry by itself, per box and chamber | whole | heats |

### Settings, account, update

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `k1_horizontal_ui/ui_Screen_Settings.c` | 103 | 10 | the settings: network, account, region, sleep, light, voice and the ways to the other pages | whole | no |
| `k1_horizontal_ui/ui_Screen_AboutDevice.c` | 39 | 1 | about the printer; hidden ways to the test pages | whole | no |
| `k1_horizontal_ui/ui_Screen_Changelanguage.c` | 15 | 1 | the language | whole | no |
| `k1_horizontal_ui/ui_Screen_TimezoneSettings.c` | 13 | 1 | the time zone | whole | no |
| `k1_horizontal_ui/ui_Screen_NetworkInfo.c` | 7 |  | the network's addresses | whole | no |
| `k1_horizontal_ui/ui_Screen_Devicebinding.c` | 24 | 20 | bind the printer to a cloud account, by a QR code | whole | no |
| `k1_horizontal_ui/ui_screen_camera_settings.c` | 21 |  | time-lapse settings | whole | no |
| `k1_horizontal_ui/ui_screen_smart_light_settings.c` | 15 | 1 | the light: by hand or by itself | whole | no |
| `k1_horizontal_ui/ui_Screen_VersionCheck.c` | 26 | 1 | the versions of printer and CFS | whole | no |
| `k1_horizontal_ui/ui_Screen_Updateversion.c` | 35 | 4 | update from the internet or a USB stick | whole | flashes |
| `k1_horizontal_ui/ui_Screen_Exportlog.c` | 16 | 2 | save the log to a USB stick | whole | no |
| `k1_horizontal_ui/ui_Screen_ResetMachine.c` | 16 | 2 | factory reset, by kind of data | whole | erases |
| `k1_horizontal_ui/ui_Screen_RootPolicy.c` | 15 |  | the warning before root access | whole | no |
| `k1_horizontal_ui/ui_Screen_RootAccountInfo.c` | 15 |  | root access: account and addresses, switch it off | whole | no |
| `k1_horizontal_ui/ui_Screen_CustomerService.c` | 56 | 3 | report a fault, wiki, support, the maintenance pages, the list of faults | whole | no |
| `k1_horizontal_ui/ui_screen_daily_maintenance.c` | 20 |  | maintenance: rails, camera, fans | whole | no |
| `k1_horizontal_ui/ui_screen_consumable_parts_replacement.c` | 28 |  | wearing parts of the printer | whole | no |
| `k1_horizontal_ui/ui_screen_cfs_consumable_parts_replacement.c` | 16 |  | wearing parts of the CFS | whole | no |
| `k1_horizontal_ui/ui_Screen_Touchtone.c` | 12 | 12 | the sound of a touch | whole | no |

### The first start

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| (untagged: screen of the first start, screws) | 5 |  | remove the screws of the transport lock | whole | no |
| (untagged: screen of the first start, clear the area) | 7 |  | keep the bed clear | whole | no |
| `k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c` | 15 |  | privacy policy | whole | no |
| `k1_horizontal_ui/ui_Screen_SelftestNetwork.c` | 12 |  | Wi-Fi | whole | no |
| `k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c` | 27 | 2 | bind to a cloud account | whole | no |
| `k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c` | 18 |  | look for an update | whole | flashes |
| `k1_horizontal_ui/ui_Screen_SelftestTips.c` | 7 |  | what the check does | whole | no |
| `k1_horizontal_ui/ui_Screen_SelftestAll.c` | 27 | 1 | the check itself: fans, heaters, motors, bed | whole | moves, heats, cuts |
| `k1_horizontal_ui/ui_Screen_SelftestCompleted.c` | 6 |  | the check is done | whole | moves |

### Test pages of the factory

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `k1_horizontal_ui/ui_Screen_FactoryTest.c` | 76 | 8 | the main board: touch, storage, USB, network, sound, screen, versions of the boards | whole | no |
| `k1_horizontal_ui/ui_Screen_MachineTest.c` | 34 | 6 | the list of the machine tests and their results | whole | erases |
| `k1_horizontal_ui/ui_Screen_MachineMcuVersion.c` | 18 | 1 | the versions of all boards | whole | no |
| `k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c` | 31 | 2 | level the bed by its screws | whole | moves, heats |
| `k1_horizontal_ui/ui_Screen_MachineCutDubug.c` | 23 | 2 | the cutter: find its place, trial cuts | whole | moves, heats, cuts |
| `k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c` | 28 | 1 | the cameras at the nozzle and in the chamber, ten pictures each; the flow detection | whole | a job of `master-server` |
| `k1_horizontal_ui/ui_Screen_MachineNozzlePressure.c` | 15 |  | the force of the nozzle on a gauge that is put under it | whole | moves |
| `k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c` | 17 |  | how much the strain gauge of the nozzle wavers at rest | whole | heats |
| `k1_horizontal_ui/ui_Screen_MachineSwitchAxisZ.c` | 23 |  | the two end switches of Z, while someone presses the bed down and lifts it by hand | whole | motors off |
| `k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c` | 15 |  | belt tension by itself | whole | moves |
| `k1_horizontal_ui/ui_Screen_MachineBeltMdl.c` | 41 | 13 | the two belt tension boards: calibrate, read back | whole | moves |
| `k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c` | 23 | 2 | clean the nozzle: heat, push a piece of filament in, pull it out cold | whole | moves, heats |
| `k1_horizontal_ui/ui_Screen_MachineRFID_Test.c` | 18 |  | the filaments read from tags: colour, type, time | whole | no |
| `k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c` | 22 |  | the list of prints | whole | no |
| `k1_horizontal_ui/ui_Screen_MachineErrorRecords.c` | 12 | 1 | the list of faults | whole | no |
| `k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c` | 24 | 1 | read serial number and server from a bar code scanner | whole | no |
| `k1_horizontal_ui/ui_Screen_MachineServerSwitch.c` | 10 | 4 | write the server's region into the secure storage | whole | writes the key box |
| `k1_horizontal_ui/ui_Screen_LaserTest.c` | 21 | 15 | the laser: calibration in two steps | whole | a job of `master-server` |
| `k1_horizontal_ui/ui_Screen_LaserPressureTest.c` | 13 | 11 | the laser: the same test again and again, with a count of good and bad | whole | a job of `master-server` |
| `k1_horizontal_ui/ui_Screen_MachineCFSModeSwitch.c` | 15 | 15 | switch the CFS to an endurance test; the command it would send is unknown to klippy | whole | no |

### Parts nothing uses

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `k1_horizontal_ui/ui_custom_print_opt_screen.c` | 9 | 9 | a page with stop, pause and go on | whole | no |
| `k1_horizontal_ui/ui_custom_reminderbox.c` | 10 | 10 | a small reminder | whole | no |
| (untagged: colour distance) | 7 | 7 | the distance of two colours | whole | no |
| (untagged: components of SquareLine Studio) | 4 | 4 | helpers for components, as the design program SquareLine Studio writes them | whole | no |

### Files shared with `master-server`

| stock file | functions | unused | purpose | rewritten | touches |
|---|---|---|---|---|---|
| `ConfigFile/FileManager.c` | 193 | 135 | the table of 186 paths and shell commands | whole | no |
| `ConfigFile/DiskInfo.c` | 22 | 15 | free space, memory in use, sorted lists | whole | no |
| `ConfigFile/CopyFile.c` | 9 | 1 | copies a file with progress | whole | no |
| `SystemCmd/SystemCmd.c` | 43 | 18 | shell runner, regular expressions, shared memory, images, encrypted files | whole | no |
| `utils/common.c` | 5 | 1 | runs the camera capture and ffmpeg; CFS type names | whole | no |
| `utils/memCheck.c` | 3 |  | logs its own memory use | whole | no |
| `utils/file_utils.cpp` | 1 |  | removes the files of a folder that begin with a text | whole | no |
| (untagged: base64) | 4 | 3 | base64 both ways | whole | no |
| `ConfigFile/compress_file.c` | 1 |  | packs the log for the USB stick; `master-server` does not have it | whole | no |

Two pages of this list are never opened and nothing else uses them: `ui_Screen_Touchtone.c` and
`ui_Screen_MachineCFSModeSwitch.c`. Eight more are kept up to date but never opened: `ui_Screen_BedMeshAdjust.c`,
`ui_Screen_Devicebinding.c`, `ui_Screen_LaserTest.c`, `ui_Screen_LaserPressureTest.c`, `ui_screen_ExpertBedPid.c`,
`ui_screen_DetectionAI.c`, `ui_screen_Adjustment.c` and the pop-up in `ui_custom_messagebox.c`.

## Not counted

| code | files | functions |
|---|---|---|
| LVGL 8.3.3 (MIT licence): the library, its extra widgets and the demo "widgets" | 115 | 2589 |
| two drivers of LVGL's `lv_drivers` (MIT licence): frame buffer `/dev/fb0` and touch device | 2 | 8 |
| protobuf messages: `Base/Proto/DisplayServer.pb-c.c`, `SystemProto/SystemServer.pb-c.c` | 2 | 350 |
| the C library's start code and gcc's helpers | | 19 |

LVGL's release was found by the line numbers in its log calls, then proven by building it: its functions come out as the
same instructions. Creality changed six of its files: `lv_indev.c`, `lv_obj_class.c`, `lv_obj_tree.c`, `lv_monkey.c`,
`lv_dropdown.c` and `lv_label.c`.

Libraries it loads: json-c, protobuf-c, FreeType, libjpeg, libpng, OpenSSL, inotifytools, fmtlog.

**Pictures and fonts.** Most of the program's 19.7 MB are 209 pictures (15.5 MB, 4 of them of LVGL's demos) and 11 fonts, as C arrays. 8 of the fonts are
LVGL's own Montserrat, 3 were made for the screen. More pictures are PNG files under `/etc/sysConfig/UIResource/K1/`. Nothing
in the program points at 95 of the 209. None of them is in this repository: a build takes them out of the user's own stock
image (`tests/display_server/stock_data.py`).

**Texts.** Nearly every text of a page stands in a table with 11 languages. The tables lie together, behind
`data_tracking.c` and before `ui.c`, 807 of them. 804 are in
`programs/texts/display_server.tsv`; the three long legal ones come out of the user's image. Only the factory's pages have
Chinese texts in their code.

## From 1.1.7.0 to 1.1.8.0

38 functions are new, 30 are gone, and 40 of Creality's own changed in length. The rest is the same, at most with other
addresses and numbers. The new ones are in `ServerMessage.c`, `ui_Screen_AboutDevice.c` and the protobuf messages.

## How the list was checked

`tools/decompile/ms_files.py` compares the table of files with the binary by independent routes and fails on any difference:

- **Log lines**: each of the 949 functions that name a file lies in that file's part of the program.
- **Names**: every source file name in the binary's read-only data, 158 in all, has a row, and no named row lacks one.
- **LVGL's headers**: a file that uses LVGL opens with its own copies of small functions from LVGL's headers. No file holds
  two runs of such copies, so no boundary between two pages is missing.
- **Texts**: the texts of a file lie in one stretch of the read-only data, and the stretches follow each other like the
  files do: 171 files.
- **LVGL itself**: the files of the library stand where their functions were found again after a build from source.

The functions are counted from the table the linker writes for stack traces, which names their starts; 6298 in all. Every
function that the code calls is among them.

What it cannot show: a file without a name, without LVGL's copies and without texts, right behind another one. What the
unnamed files are called at Creality is not known.
