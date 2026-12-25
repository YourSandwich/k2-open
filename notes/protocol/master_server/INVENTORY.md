# master-server: the source files of stock 1.1.8.0

You need this page when you look for the source file behind something that `master-server` does. Begin with
[master-server](../../../docs/master_server.md).

`master-server` is the program between klippy and the screen, the cloud app and the LAN page. It starts and stops prints,
drives the CFS and saves the settings. It is written in C and C++ by Creality; this page lists its source files, how
much of each is rewritten, and what a replacement needs first. The contracts it must keep are beside it in `contracts/`.

The rewritten source is in `programs/master_server/`, and this list says how far it is.

**In numbers:** 97 source files, 2695 functions of Creality's own. All are rewritten whole.

## How to read the table

- **stock file**: the path in the binary's log lines and assertions. A name in brackets is made up here: that file leaves no
  name.
- **functions**: functions in the file's own code, counted from the binary. C++ templates, protobuf code and library code are not counted.
- **rewritten**: how much of the file has a counterpart in C or C++.
- **proof**: *word for word* means the same machine instructions as stock 1.1.8.0. *Replay* means the same results as
  stock 1.1.8.0 for the same inputs.
- **touches**: what a mistake in the file can reach. *moves, heats, cuts*: it sends such commands. *print*: it can start,
  stop or disturb a running print. *flashes*: it can write a board's firmware.

| stock file | functions | purpose | rewritten | proof | touches |
|---|---|---|---|---|---|
| `Control/Controller.c` | 64 | command hub: takes screen, app and web commands; starts, pauses, resumes, stops prints; reset, reboot | whole | word for word | print |
| `Control/AppModeSdPrint.c` | 32 | the print mode: preparation before a print, stop, end; the synchronous klippy requests | whole | word for word, 28 functions also by replay | moves, heats |
| `Control/AppPrint.c` | 130 | device state, faults, watchdogs, status push, camera checks during a print, forced board flash | whole | word for word, the faults that flash a board also by replay | print, flashes |
| `Control/PrintControl.c` | 56 | klippy request queue, send and receive threads; an old serial printer path, thumbnails | whole | word for word, the klippy half also by replay | print |
| `Control/SocketKlipper.c` | 10 | the socket to klippy and a debug listener | whole | word for word and replay | print |
| `Control/GcodeCmdResAnl.c` | 228 | every klippy reply and status update; fault lines; print state; the same for an old serial printer | whole | word for word | print |
| `Control/PrintfManager.c` | 87 | turns 75 commands into gcode: moves, temperatures, CFS, calibrations; [the texts](contracts/gcode.md) | whole | word for word | moves, heats, cuts |
| `Control/ControllerFsm.c` | 7 | the mode machine: idle, print; one tick per 10 ms | whole | word for word | print |
| `Control/AppModeIdle.c` | 5 | the idle mode | whole | word for word | no |
| `Control/AppFuncModule.c` | 130 | laser, AI flow and first-layer jobs; the gcode list runner that loads and unloads filament | whole | word for word | moves, heats |
| `Control/FaultCodeFilterManager.c` | 36 | rewrites and filters fault codes before the popup | whole | word for word | no |
| `Control/powerLossPrepare.cpp` | 10 | checks that the CFS slots still match before a print goes on after a power cut | whole | word for word | print |
| `Control/EmptyPrintDetect.c` | 16 | finds a CFS print that extrudes nothing and pauses it | whole | word for word and replay | print |
| `Control/PastaDetectV2.c` | 27 | spaghetti detection: when to ask the camera, when to raise the fault | whole | word for word and replay | print |
| `Control/PastaDetectV2Adapter.c` | 6 | starts and feeds that detection | whole | word for word | print |
| `Control/AiDetectModule.c` | 18 | waste detection, flow and pressure-advance calibration files | whole | word for word | moves |
| `Control/MaterialDetect.c` | 13 | filament presence for the print | whole | word for word and replay | print |
| `Base/KlipperConfig/ConfigAnl.c` | 22 | the parts of klippy's config it needs, with the load and unload step lists | whole | word for word and replay | no |
| `Base/ShareState/ShareState.c` | 113 | the shared device state and its shared memory | whole | word for word, 85 functions also by replay | no |
| `Control/MultiColor/materialManager.cpp` | 13 | the CFS worker: takes box status, publishes the slots | whole | word for word and replay | no |
| (untagged: file of the slots a person changed) | 4 | writes and reads `material_modify_info.json` | whole | word for word and replay | no |
| `Control/MultiColor/boxList.cpp` | 15 | all boxes; sends slot edits to klippy | whole | word for word and replay | print |
| `Control/MultiColor/box.cpp` | 14 | one box | whole | word for word and replay | no |
| `Control/MultiColor/slot.cpp` | 4 | one slot | whole | word for word and replay | no |
| `Control/MultiColor/filament.cpp` | 4 | one filament's data | whole | word for word and replay | no |
| `Control/MultiColor/rackMaterial.cpp` | 4 | the external spool holder | whole | word for word and replay | no |
| `Control/MultiColor/rfidMaterial.cpp` | 5 | name and temperatures of an RFID spool | whole | word for word and replay | no |
| (untagged: materials in the waste bin) | 3 | the materials in each box's waste bin | whole | word for word and replay | no |
| `Control/MultiColor/colorMatch.cpp` | 14 | proposes a slot for each gcode colour | whole | word for word and replay | no |
| `Control/MultiColor/multiColor.cpp` | 8 | the C interface of the CFS worker | whole | word for word and replay | no |
| (untagged: colour distance) | 10 | CIEDE2000 distance of two colours | whole | word for word and replay | no |
| `Control/MultiColorControl.c` | 39 | an older colour matcher; `GcodeCmdResAnl.c` still sets its flag, nothing runs it | whole | word for word | no |
| (untagged: ordered map) | 14 | the map of that older matcher | whole | word for word | no |
| `Control/CppModule/tn_data_parser.cpp` | 8 | reads klippy's slot file `tn_data.json` | whole | word for word and replay | no |
| (untagged: material database reader) | 9 | pressure advance per material | whole | word for word and replay | no |
| (untagged: C bridge to the C++ readers) | 24 | C handles for the readers of slots, gcode and config | whole | word for word, 13 functions also by replay | no |
| `Control/CppModule/printer_config_loader.cpp` | 3 | reads `[extruder]` from `printer.cfg` | whole | word for word and replay | no |
| `Control/CppModule/gcode_parser.cpp` | 10 | the way of changing colours a gcode file asks for; nothing starts it | whole | word for word | no |
| `Control/CppModule/ai_server.cpp` | 34 | client of a laser server; nothing calls it | whole | word for word | no |
| `Control/CppModule/flow_detector.cpp` | 16 | flow detection by laser; nothing calls it | whole | word for word | moves |
| (untagged: laser flow detector) | 13 | class `LaserFlowDetector` over the two above; nothing calls it | whole | word for word | no |
| `Upgrade/UpgradeManager.c` | 31 | finds and starts system and CFS updates; finishes one after the restart | whole | word for word and replay | flashes |
| `Burn/BurnManager.c` | 9 | the queue to burn-server | whole | word for word and replay | no |
| `SystemCmd/SystemCmd.c` | 43 | shell runner, regular expressions, shared memory, images, encrypted files | whole | word for word, 24 functions also by replay | no |
| `Base/SaveFile/SaveFile.c` | 148 | settings, preferences, history, faults: every saved JSON file | whole | word for word | no |
| `ConfigFile/FileManager.c` | 193 | the table of 186 paths and shell commands | whole | word for word and replay | no |
| `Control/SerialPort.c` | 9 | a serial gcode port; nothing starts it | whole | word for word and replay | no |
| `Base/PluginGcode/gcode_point.c` | 21 | the first layer as points, for the first-layer check | whole | word for word and replay | no |
| `Control/GcodeParser/GcodeParser.c` | 5 | picks the parser for a file's slicer | whole | word for word and replay | no |
| (untagged: gcode parser, Creality and shared readers) | 28 | time, filament, layers and thumbnails of Creality files | whole | word for word and replay | no |
| (untagged: gcode parser, Prusa family) | 11 | the same for the Prusa family | whole | word for word and replay | no |
| (untagged: gcode parser, Cura) | 3 | the same for Cura | whole | word for word and replay | no |
| (untagged: gcode parser, Simplify3D) | 8 | the same for Simplify3D | whole | word for word and replay | no |
| `Control/GcodEmetadata.c` | 13 | metadata and preview of the chosen file | whole | word for word and replay | no |
| `Control/GcodeManager.c` | 53 | the file lists: watches the folders, unpacks 3MF, writes the lists | whole | word for word | no |
| (untagged: ring of gcode blocks) | 4 | the queue of the next row | whole | word for word | no |
| `Control/AppModeAutoPrint.c` | 17 | an older mode that feeds gcode itself; other files clear its queue, nothing enters it | whole | word for word | no |
| `Display/DisplayManager.c` | 71 | the queue to the screen; splits its control message into commands | whole | word for word | print |
| `App/AppManager.c` | 66 | the same for the cloud app | whole | word for word | print |
| `Web/WebManager.c` | 49 | the same for the LAN page | whole | word for word | print |
| `SysTransfer/SysTransfer.c` | 33 | camera, network, laser and USB events from ubus; a debug switch | whole | word for word | no |
| `Wifi/WifiManager.c` | 23 | the queue to wifi-server | whole | word for word | no |
| `Audio/AudioManager.c` | 13 | the queue to audio-server | whole | word for word | no |
| `Appointment/Appointment.c` | 6 | a queue with no peer | whole | word for word | no |
| `App/UdpTestServer.c` | 3 | a test listener for debugging | whole | word for word | no |
| `UserMain/Main.c` | 6 | start order of all of the above; signals | whole | word for word | no |
| `Control/smartLed.c` | 8 | chamber light off after 20 idle minutes | whole | word for word | no |
| `Control/DataTracking.c` | 48 | usage records: print start, end, faults, camera pictures | whole | word for word and replay | no |
| `Control/DataTrackingPrintControl.c` | 17 | usage records: pause, cancel, error | whole | word for word and replay | no |
| `Control/DataTrackingPrintLifecycle.c` | 48 | usage records: the steps of a print; new in 1.1.8.0 | whole | word for word | no |
| `Control/DataTrackingCFS.c` | 66 | usage records: CFS boxes and slots | whole | word for word | no |
| `Control/DataTrackingActivation.c` | 12 | usage records: first use | whole | word for word | no |
| `Control/DataTrackingFirmware.c` | 11 | usage records: updates | whole | word for word | no |
| `Control/DataTrackingHeartbeat.c` | 15 | usage records: once a day | whole | word for word | no |
| `Control/DataTrackingSelfTest.c` | 6 | usage records: self-test | whole | word for word | no |
| `Control/DataTrackingUtils.c` | 10 | envelope and file of the usage records | whole | word for word | no |
| (untagged: tracking record builders, key500 to key583) | 85 | the JSON of each usage record | whole | word for word | no |
| `Base/SaveFile/PrintStatusIniFile.c` | 11 | a print status ini file; nothing calls it | whole | word for word | no |
| `ConfigFile/DiskInfo.c` | 22 | free space, memory in use, sorted lists of the gcode files | whole | word for word | no |
| `ConfigFile/CopyFile.c` | 9 | copies a file from a USB stick with progress | whole | word for word | print |
| `Base/jsoncpp/jsoncpp_utility.cpp` | 9 | JSON as text, as a file and as json-c, for the C++ files | whole | word for word | no |
| (untagged: json-c to jsoncpp, header json_extends.h) | 2 | a whole number out of a JSON object | whole | word for word | no |
| (untagged: make a file and its folders) | 2 | creates a missing file with its folders; nothing calls it | whole | word for word | no |
| (untagged: base64) | 4 | base64 both ways | whole | word for word | no |
| (untagged: table interpolation) | 2 | linear interpolation in a table | whole | word for word | no |
| (untagged: regular expression match) | 2 | all matches of a regular expression; nothing calls it | whole | word for word | no |
| (untagged: C bridge to fs.cpp) | 21 | C names for `fs.cpp` | whole | word for word | no |
| (untagged: C bridge to an ini file) | 11 | C handle for an ini file | whole | word for word | no |
| (untagged: clock and time text) | 20 | clocks, time as text; `cpp_tool/time_utils.cpp` and its table for the C files | whole | word for word | no |
| (untagged: linked queue) | 17 | a linked queue | whole | word for word | no |
| `cpp_tool/fs.cpp` | 19 | file helpers: read, write, link, remove, count | whole | word for word | no |
| `utils/common.c` | 5 | runs the camera capture and ffmpeg; CFS type names | whole | word for word | no |
| `utils/file_utils.cpp` | 1 | removes the files of a folder that begin with a text | whole | word for word | no |
| `utils/memCheck.c` | 3 | logs its own memory use | whole | word for word | no |
| `utils/std_event_signal.c` | 7 | an event to wait for | whole | word for word | no |
| `utils/std_thread_pool_task.c` | 10 | a thread pool | whole | word for word | no |
| `utils/stl_string.c` | 48 | a growing string | whole | word for word | no |

## Not counted

| code | functions |
|---|---|
| C++ templates and header inlines, emitted into 24 C++ files | 3771 |
| protobuf messages: `Base/Proto/MasterServer.pb-c.c`, `SystemProto/SystemServer.pb-c.c` (their messages can be read out of the binary, see [sockets](contracts/sockets.md)) | 396 |
| a red-black tree and the C library's start and end code | 20 |

Libraries it links: json-c, jsoncpp, protobuf-c, libubox and libubus, OpenSSL, libjpeg, libpng, inotifytools, fmtlog.
`libavformat` is linked too.

## What a replacement needs first

Hardware and printing first, the screen last. Each step stands on the ones before it.

1. **The print itself.** `AppModeSdPrint.c`, `Controller.c`, `ControllerFsm.c`, `AppModeIdle.c`. This starts,
   stops, pauses and resumes; the preparation homes, heats and probes.
2. **Commands that move, heat or cut.** `PrintfManager.c` and `AppFuncModule.c`, with the gcode list runner that
   every load and unload goes through and the jobs of the laser and the camera.
3. **What klippy says.** `GcodeCmdResAnl.c`. Most reply handlers follow one pattern: pass the result back to the
   asker.
4. **Watchers of a running print.** `AppPrint.c` (it also flashes boards by force), `FaultCodeFilterManager.c`,
   `powerLossPrepare.cpp`, `PastaDetectV2Adapter.c`, `AiDetectModule.c`, `ShareState.c`.
5. **Files a print needs.** `SaveFile.c`, `SystemCmd.c`, `CopyFile.c`, `DiskInfo.c`, `GcodeManager.c`,
   `GcodEmetadata.c` with the four gcode parsers, `fs.cpp`, base64, the C bridges to `fs.cpp`, to an ini file
   and to the C++ readers, and `gcode_parser.cpp`.
6. **The queues to the other programs.** `DisplayManager.c`, `WebManager.c`, `AppManager.c`, `SysTransfer.c`,
   `WifiManager.c`, `AudioManager.c`, `UdpTestServer.c`, `Appointment.c`, and `smartLed.c`, the light.
7. **Usage records.** All `DataTracking` files and the record builders. A replacement can leave them out.
8. **Code that never runs.** `AppModeAutoPrint.c`, `PrintStatusIniFile.c`, `ai_server.cpp`, `flow_detector.cpp`, the laser
   flow detector, `MultiColorControl.c` and its map. A 1:1 rewrite needs them, a replacement does not.

**The whole program** is linked by `programs/master_server/build.sh`. No function is missing and none is a stub. All that gets loaded, code,
constants, tables and variables, is byte for byte stock's.

## How the list was checked

A script compares the table with the binary by independent routes and fails on any difference:

- **Log lines**: each of the 1194 functions that name a source file, most of them in a log line, lies in that file's part
  of the program.
- **Names**: every source file name in the binary's read-only data, 77 in all, has a row, and no named row lacks one.
- **A shared header**: the AI mode header leaves two unused functions in every C file that includes it. No file holds
  two copies, so no boundary between two such files is missing.
- **C++ start-up code**: each of the 12 static initialisers ends exactly one C++ file.
- **Texts**: the texts of a file lie in one stretch of the read-only data, and the stretches follow each other like the
  files do.
- **Rewritten functions**: all 2700 functions that match stock word for word lie in their own file.

The functions are counted from the table the linker writes for stack traces, which names their starts. A run of small
functions shares one row there; the script splits it by following the code. All 2700 rewritten functions are among them,
and so is every function that the code calls.

What the script cannot show: an untagged file between two others that has none of these marks. The three last found
had none. Two, both of the CFS, came out of the **constants**: a file that is not optimised begins its constants with those
of the headers it includes, so each beginning shows in the binary. The third, the ring of gcode blocks, came out of the
**alignment**: `SaveFile.c` behind it needs addresses that are a multiple of 8, and its own does not start at one. Some edges rest on neighbours and callers only.
