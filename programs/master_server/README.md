# master-server

Source for `/usr/bin/master-server` of firmware `1.1.8.0`, the program between Klipper and the screen, the phone app and your
network. What it does for a print, and its bugs, is on [master-server](../../docs/master_server.md).

**You need this page when** you look for the file behind something that `master-server` does, or want to build, compare or
change it. *LAN page* means the orders and questions from your network, which come through
[`web-server`](../web_server/README.md).

All 97 source files with 2,695 functions are written. Built and linked, they make Creality's program again: every byte that
gets loaded is the same. It ran beside Klipper in the emulated printer and through a small print whose Klipper side was
played from a recording. It was in place [on a printer](../../docs/testing.md#on-a-printer) during almost five hours of a
print that then stopped because the nozzle blocked.

## Folders

They are Creality's own, read from the log lines of the program.

| Folder | Content |
|---|---|
| `Base/` | Klipper's configuration as `master-server` reads it, the first-layer points, the messages (`.proto`), the saved settings, the shared state |
| `ConfigFile/`, `SystemCmd/`, `SystemProto/` | the table of paths and shell commands, the shell and file helpers, the messages of the update |
| `Control/` | print control, Klipper's replies and states, the empty print, filament and spaghetti detection |
| `Control/MultiColor/`, `Control/CppModule/` | the model of the CFS and its slots, the colour match, the slot data |
| `Upgrade/`, `Burn/` | the update from a USB stick, the channel to the service for a laser head |
| `Display/`, `App/`, `Web/`, `Wifi/`, `Audio/`, `SysTransfer/`, `Appointment/` | the message queues to the other programs |
| `include/` | what the files call from each other |
| `start/` | start code of glibc and GCC as ARM code. Debian's packages have it as Thumb code |

## Files

| File | What it does | Threads | Who calls it |
|---|---|---|---|
| `UserMain/Main.c` | starts every part, watches the memory, cleans up on a fatal signal | the program's main thread | the system's start script |
| `Control/Controller.c` | takes the commands of the screen, the app and the LAN page; starts, pauses, resumes and stops prints; factory reset; three shared memories for other programs | `controlManager`, every 10 ms; one more for a factory reset | everybody, through its message queue; Klipper's replies come back through a second one |
| `Control/ControllerFsm.c` | changes between the modes (idle, print, and an old one that nothing enters) and runs the current one | one, every 10 ms | `AppPrint.c`, when a mode is asked for |
| `Control/AppModeIdle.c` | the idle mode: faults, watchdogs, the light | none of its own | `ControllerFsm.c` |
| `Control/AppModeSdPrint.c` | the print mode: everything between "start" and the first line of the file, and what follows the last; the stop | `PrintReady` for the preparation, `StopReady` for a stop | `ControllerFsm.c`; `Controller.c` for the stop |
| `Control/AppPrint.c` | what runs beside a print: watches fans, camera and disk, tells screen, app and LAN page what changed, gives Klipper its first requests, raises and cures faults (**one cure writes a board's firmware**), makes the timelapse, lets the camera look for spaghetti and for things left on the plate | `UpgradeMcu`, `H264ToMp4`, `AiDetect`, `AiDetectV2`, `CaptureScreen` and four that nothing starts; each lives for one job | every mode, every 10 ms; the start of a print; everybody who raises a fault |
| `Control/FaultCodeFilterManager.c` | rewrites some fault codes and decides which of them the screen shows as a popup: a code that was closed comes back only after the operation its rule names | none; one lock | `AppPrint.c` at each fault, the screen's, the app's and the LAN page's manager at each command |
| `Control/PastaDetectV2Adapter.c` | hands the spaghetti detection its thresholds, the state of the print and what the camera program found | none | `AppPrint.c` |
| `Control/AiDetectModule.c` | writes the gcode of the flow and pressure advance test from the printed file's own settings, reads the result out of a picture, raises the fault for waste in the chute | none | the laser and calibration jobs, Klipper's status reader |
| `Control/powerLossPrepare.cpp` | before a print resumes after a power cut: is the CFS of every colour still connected | none | `AppModeSdPrint.c` |
| `Control/PrintfManager.c` | turns the commands of the screen, the app and the LAN page into gcode: moves, temperatures, fans, calibrations, the CFS; [every text](../../notes/protocol/master_server/contracts/gcode.md) | one for a laser calibration | `Controller.c` |
| `Control/AppFuncModule.c` | loads and unloads filament: sends Klipper's own list of steps one by one; the jobs of the laser and the nozzle camera: pressure advance and flow, scan of the bed, first layer, tests | `GcodeMacro` for the lists; one per test; `AvoidOver` takes throwaway pictures so that the camera finds its exposure | `PrintfManager.c`, `AppModeSdPrint.c` |
| `Control/PrintControl.c` | sends requests to Klipper and takes its answers and status apart; the old path to a printer on a serial port, which nothing starts | `KlipperCMD` sends and reconnects, `KlipperRecv` reads | every file that asks Klipper for something, most of all `PrintfManager.c` and `GcodeCmdResAnl.c` |
| `Control/SocketKlipper.c` | the socket to Klipper, and a port that shows the traffic for debugging | one for the debug port | `PrintControl.c` |
| `Control/GcodeCmdResAnl.c` | what Klipper says: passes the reply to a command back to whoever asked, turns a fault line into the number the screen shows, reads the status into the shared state; the same for an old printer on a serial port | two for an older reading of the CFS; nothing starts them | `PrintControl.c`, from `KlipperRecv` |
| `Control/EmptyPrintDetect.c` | sees that a CFS print moves and extrudes nothing, and pauses it | `EmptyPrint` | `GcodeCmdResAnl.c` and the CFS model feed it |
| `Control/MultiColor/multiColor.cpp` | the C side of the CFS model: hands tasks to its worker | none of its own | `Controller.c`, `GcodeCmdResAnl.c`, `GcodeManager.c`, `PrintfManager.c` |
| `Control/MultiColor/materialManager.cpp`, `Control/MultiColor/modifyFile.cpp` | the CFS worker: takes the box status and publishes the slots; the second file keeps what a person changed on them | one | `multiColor.cpp` |
| `Control/CppModule/printer_config_loader.cpp` | reads the `[extruder]` section of `printer.cfg` | none of its own | `tnDataBridge.cpp` |
| `Control/CppModule/tnDataBridge.cpp` | lets the C files use the C++ readers: slot data, material database, `printer.cfg`, a gcode file's options | none of its own | `AppModeSdPrint.c`, `AiDetectModule.c` |
| `Control/GcodeManager.c` | the lists of gcode files on the printer and on a USB stick, kept current by a watch on the folders; unpacks 3MF files; asks the colour match for each file | `GetGcode`; `UdiskGcode` for each stick; `DiskScan` for the progress on the screen | `Controller.c`; `GcodeCmdResAnl.c` when the nozzle changed |
| `Control/GcodEmetadata.c` | reads times, temperatures, filaments and pictures from a gcode file's comments; checks slicer, model, nozzle, height and temperatures against this printer | none of its own | `GcodeManager.c`, `Controller.c`, `PrintfManager.c`, `PrintControl.c` |
| `Control/GcodeParser/GcodeParser.c` | finds out which slicer wrote a file and picks the reader for it | none of its own | `GcodEmetadata.c` |
| `Control/GcodeParser/CrealityParser.c`, `PrusaParser.c`, `SimplifyParser.c`, `CuraParser.c` | the readers: what each slicer calls its time, filament, layer height and pictures | none of their own | `GcodEmetadata.c`, through the reader `GcodeParser.c` picked |
| `Control/CppModule/gcode_parser.cpp` | the way of changing colours that a gcode file asks for | none of its own | nobody: only its C handle uses it, which nothing opens |
| `Control/CppModule/laserFlowDetector.cpp` | the frame of a flow test with the laser, as a C++ class: its steps are empty | none | nobody |
| `Control/CppModule/flow_detector.cpp` | the part any flow test would share: the test's gcode, moves, Klipper's answers; `AppFuncModule.c` does the same in C | none | nobody: only `laserFlowDetector.cpp` stands on it |
| `Control/CppModule/ai_server.cpp` | the 27 requests to the AI service as a class; `AppFuncModule.c` has them in C | none | nobody: only `laserFlowDetector.cpp` holds one |
| `Control/MultiColorControl.c` | an older colour match in C, beside `colorMatch.cpp`: the nearest CFS slot for each colour of a gcode file | none of its own | `GcodeCmdResAnl.c` asks for it, nothing runs it |
| `Control/CreateFile.c` | an empty file with its folders | none of its own | nobody |
| `Control/SerialPort.c` | a printer on a serial port | none of its own; its listener is never started | the old path in `PrintControl.c` |
| `Base/ShareState/ShareState.c` | the state of the device that all files share, and its copy in shared memory; [`ShareState.h`](include/ShareState.h) says what each field holds | none of its own | every file |
| `Base/Queue/CircularQueue.c` | a ring of fixed blocks | none of its own | `Control/AppModeAutoPrint.c` |
| `Base/SaveFile/SaveFile.c` | the settings, the print history, the timelapses, the faults and the materials, kept in JSON files | none of its own | every file |
| `Base/SaveFile/PrintStatusIniFile.c` | the state of a print in an ini file | none of its own | nobody |
| `Base/KlipperConfig/ConfigAnl.c` | takes what `master-server` needs out of Klipper's configuration | none of its own | `GcodeCmdResAnl.c`, when Klipper answers; the getters: several |
| `Base/PluginGcode/gcode_point.c` | the first layer of a file as points | none of its own | `AppModeSdPrint.c`, `AppFuncModule.c` |
| `Upgrade/UpgradeManager.c` | looks for updates on a USB stick, starts them, reports their progress | `UpgradeManager` | everybody, through its message queue |
| `Burn/BurnManager.c` | the message queue to the service for a laser head, [`burn-server`](../../docs/services.md#burn-server), which Creality never starts | one | `Main.c` starts it |
| `ConfigFile/DiskInfo.c` | free space, memory in use, sorted lists of the gcode files | none of its own | `AppPrint.c`, `CopyFile.c` |
| `ConfigFile/CopyFile.c` | copies a file or a folder and reports the progress; refuses when less than 512 MB would stay free | one per copy, for the progress | `Controller.c` for a print from a USB stick, `SaveFile.c`, `UpgradeManager.c` |
| `Display/DisplayManager.c` | the queue to the screen: takes its questions and orders, sends each field of an order on as one command, passes answers and changes back; [every number and message](../../notes/protocol/master_server/contracts/sockets.md) | `DisplayManager` | the screen's program; every file through its queue |
| `App/AppManager.c` | the same for the program that talks to Creality's cloud and app | `appManager` | the same |
| `Web/WebManager.c` | the same for the LAN page | `WebManager` | the same |
| `SysTransfer/SysTransfer.c` | what the system says over ubus: camera, network, laser and scanner, USB drives; watches what is plugged in; a debug switch | `SysTransfer`, `Peripheral`, `ListenSystem` | `Main.c` starts it |
| `Wifi/WifiManager.c` | the queue to the Wi-Fi service: scan, connect, forget; asks for its state again and again | `WifiManager`, `WifiRun` | `Main.c` starts it; screen and app through its queue |
| `Audio/AudioManager.c` | the queue to the sound service: which sound file or beep, by model | `AudioManager` | `ShareState.c`, through its queue |
| `Appointment/Appointment.c` | a queue nobody writes to | `Appointment` | `Main.c` starts it |
| `App/UdpTestServer.c` | a test listener, off as delivered | one, when it is on | `AppManager.c` |
| `SystemCmd/SystemCmd.c` | runs shell commands, matches text, shares memory, turns JPEG into PNG, reads and writes the encrypted file | none of its own | every file |
| `cpp_tool/fs.cpp`, `utils/FileSystem.cpp` | reads, writes, links and removes files and folders; the second hands the first to the C files as a table of functions | none of their own | `AppPrint.c`, `PrintStatusIniFile.c` |
| `utils/IniFile.cpp` | the mINI library for the C files | none of its own | `PrintStatusIniFile.c` |
| `utils/file_utils.cpp` | removes the files of a folder that begin with a text | none of its own | the camera's picture taker |
| `utils/base64.c` | base64 both ways | none of its own | `GcodEmetadata.c`, `SystemCmd.c` |
| `utils/regex_match.c` | all matches of a regular expression | none of its own | nobody |
| `utils/OrderedMap.c`, `utils/rbtree.c` | a sorted map for that match, over the red-black tree of Linux 2.6 | none of their own | `MultiColorControl.c` |
| `Control/DataTracking.c` | the usage records of a print: [what they hold](../../notes/protocol/master_server/contracts/files.md#usage-records); takes the pictures for them; asks the motors for their data after a fault | one per picture | `GcodeCmdResAnl.c`, `Controller.c`, `AppPrint.c` and the print and idle modes |
| `Control/DataTrackingKeys.cpp` | puts the usage records 500 to 583 together, field by field; half of them nobody asks for | none | the other `DataTracking` files |
| `Control/DataTrackingUtils.c` | adds time, number and serial number to a record and appends it to the file of the day | none | the other `DataTracking` files |
| `Control/DataTrackingActivation.c` | the records of a new printer's setup: language, network, cloud account, update | none | `SaveFile.c`, `WifiManager.c`, `UpgradeManager.c`, `AppManager.c` |
| `Control/DataTrackingSelfTest.c` | the record of a self-test: how long, how many steps passed | none | `Controller.c`, `AppModeSdPrint.c`, `SaveFile.c` |
| `Control/DataTrackingPrintLifecycle.c` | the records of a print's steps: job, preparation, first layer, end; adds up what heating, levelling and cleaning took | none | `Controller.c`, `GcodeCmdResAnl.c`, `AppModeSdPrint.c`, `ShareState.c` |
| `Control/DataTrackingPrintControl.c` | the records of a pause, a cancelled print and a print that ended with a fault | none | `Controller.c`, `GcodeCmdResAnl.c`, `DataTrackingPrintLifecycle.c` |
| `Control/DataTrackingCFS.c` | the records of the CFS: boxes, loading, filament used and running out, drying; keeps its own copy of every box and slot | none | the CFS model, `GcodeCmdResAnl.c`, `PrintfManager.c`, `AppModeSdPrint.c` |
| `Control/DataTrackingHeartbeat.c` | one record a day: prints of the day and running time in all | none | `AppPrint.c` |
| `Control/DataTrackingFirmware.c` | the record of a system update; remembers the update over the restart | none | `UpgradeManager.c` |
| `Control/smartLed.c` | the light: in smart mode it switches on when the printer works or has a fault, and off after 20 minutes without either | none | `AppModeIdle.c`, `AppPrint.c`, `ShareState.c`, `SaveFile.c` and the queues to screen, app and LAN page |
| `Base/jsoncpp/jsoncpp_utility.cpp` | reads and writes JSON files and texts for the C++ files | none | `CppModule/` |
| `Base/jsoncpp/json_extends.cpp` | a whole number out of a JSON object, whatever type it was written with | none | nobody |
| `utils/stl_string.c` | a text that grows | none | `AiDetectModule.c` and the match of regular expressions |
| `utils/std_thread_pool_task.c` | a pool of threads that work off a list of tasks | as many as asked for | the nozzle camera's tests in `AppFuncModule.c` |
| `utils/linked_queue.c` | the list of tasks of the thread pool | none | `std_thread_pool_task.c` |
| `utils/std_event_signal.c` | sleep that another thread can end | none | `FaultCodeFilterManager.c`, `AppFuncModule.c` |
| `utils/common.c` | takes a picture with a camera and keeps the newest one; names and numbers of the CFS types | none | `AppPrint.c`, `DataTracking.c` |
| `utils/interpolate.c` | a value between two points of a table | none | `AppPrint.c`, for the timelapse |
| `utils/memCheck.c` | logs how much memory the program uses, and ends it when that is too much | `memCheck` | `Main.c` |

Creality's program has no symbols. Names were made up here, unless a text in the program gives them.

## Build

You need `podman` and the [firmware image](../../docs/building.md#what-you-need). For the whole program:

```bash
tests/master_server/headers.sh
podman build --arch amd64 -t localhost/k2-protoc-c tests/protobuf
programs/master_server/build.sh ~/.cache/ms_whole
```

It compiles every file of `sources.txt`, links them with the libraries of Creality's image and writes
`~/.cache/ms_whole/master-server`.

For single files:

```bash
tests/master_server/build.sh ~/.cache/ms programs/master_server/Control/MultiColor/box.cpp programs/master_server/SystemCmd/SystemCmd.c
```

The result is one object file per source file. The compiler has Creality's version and flags. It runs on a 64-bit PC and is
made at the first use, from a pinned image. With `K2_EMULATED_COMPILER=1` in front it runs as an ARM program instead: slower,
and in a few places GCC then chooses other registers or another order.

**Some things in the source look odd and matter.** The order of the functions, of the `#include` lines and of the static
variables is Creality's, because it decides where things are in memory. `globals.txt` gives twelve variables other names for
the link, because the linker sorts these by name.

**For another Linux** on a 32-bit ARM board there is `make -C programs/master_server MINI=... KEYS=... OUT=...`, with that
system's own compiler and libraries. The first lines of the `Makefile` say what it wants. On Debian it was built and started
without Klipper, not more.

The versions of the libraries were read off the printer:

| Library | Version | How it is known |
|---|---|---|
| json-c | 0.15 | `libjson-c.so.5.1.0` has symbols up to `JSONC_0.15` |
| protobuf-c | 1.3.3 | the printer's package list |
| libjpeg-turbo | 2.1.1 | `libjpeg.so.62.3.0` |
| libpng | 1.6.37 | `libpng16.so.16.37.0` |
| OpenSSL | 1.1.1n | the version text in `libcrypto.so.1.1` |
| mINI | 0.9.14 | the code compiled into the program |
| JsonCpp | 1.9.4 | the program asks for `libjsoncpp.so.24` |
| libubox, ubus | 2021-05-16, 2021-06-30 | the printer's package list |

## Compare with Creality's

There are two ways for a function, and [the list of files](../../notes/protocol/master_server/INVENTORY.md) says which one a
file passed:

- **word for word**: `tests/master_server/static_parity.py` with the tables in `tests/master_server/parity/` compares the
  machine instructions.
- **replay**: `tests/master_server/<name>_diff.sh OUT_FOLDER` starts Creality's own program under `qemu-arm-static`, stops it
  before its `main`, and calls its function and the one from here with the same input. Every script takes `--mutant NAME`,
  which breaks the copy from here and has to fail then. These run in the ARM image: `podman build --arch arm -t
  localhost/k2-chelper-buster klipper/toolchain/chelper`.

And two for the whole program:

- **as a whole**: `python3 -I tests/master_server/whole_parity.py ~/.cache/ms_whole/master-server` compares the libraries,
  the imported and exported names, and every loaded section word by word. It ends with 0: nothing differs.
- **beside Klipper**: `K2_SLOT_HELD=1 K2_BOOT_ASK=1 tests/emulator_runs/gate.sh ~/.cache/k2-open/emu/ours
  ~/.cache/ms_whole/master-server` starts the emulated printer twice for two minutes, once with Creality's `master-server`
  and once with this one. `userland.diff exit 0` in its last line says that both did the same: every message to Klipper, the
  answers to the LAN page's 14 questions, the queues, the shared memory and every file they wrote. The `boot.diff` beside it
  compares Klipper's own files, where a few lines of its log can change places: two of `master-server`'s threads ask at the
  same moment. One line, `get preloading_poweron`, is there only when `master-server` reaches Klipper within its first five
  seconds; Creality's runs show both. With `K2_BOOT_ASK=print` instead of `1` it is a small print, of which Klipper's side is
  played. No boards take part, so it does not show a move, a temperature or how long a step takes.
  [More](../../tests/emulator_runs/README.md#another-master-server).

Some replays need a recording that is not here, because it comes from a run of a printer, real or emulated:

- `configanl_diff.sh` and `printcontrol_diff.sh` take the traffic between Klipper and `master-server` from runs of the
  emulated printer (`tests/emulator_runs/`). They are pinned to the sums of the recordings they were written with and refuse
  others.
- `cfs_model_diff.sh`, `materialmanager_diff.sh` and `print_replay.sh` take a log of `master-server` from a print with the
  CFS.

Everything here runs on the `1.1.8.0` image that `tools/stock_image.sh` fetches, with one exception: `print_replay.sh` finds
its records by `1.1.7.0`'s line numbers, so it needs a log and an image of that version. Set `K2_ROOTFS` to the image's
unpacked root filesystem.

`tools/decompile/ms_files.py` checks the list of source files against the program, and `tools/decompile/ms_func_match.py`
finds the functions that did not change between two versions. Many files here were written from `1.1.7.0`; their replays run
on `1.1.8.0`, where that match says where each function went.

## Writing a file for another version

You do not have to begin with an empty page:

1. `tools/decompile/ms_lift/` turns the machine code of one source file into a first draft in C. Its
   [README](../../tools/decompile/ms_lift/README.md) has the three commands.
2. Give the functions, fields and variables names. The log lines in the code name the source file and often say what a
   function is for; `notes/protocol/master_server/contracts/` says what goes in and out.
3. Compare: `python3 -I tests/master_server/static_parity.py tests/master_server/parity/<File>/parity.tsv` shows, function by
   function, whether yours gives the same machine instructions. `tools/decompile/ms_lift/SHAPES.md` says what the source
   looked like where it does not.

A draft of 100 functions takes seconds; the names are the work.

## Memory outside an object

In four places Creality's program reads or writes memory that belongs to something else. The source here does the same. C
does not say what such an access gives, so another compiler may give something else.

- `Base/PluginGcode/gcode_point.c`: the list of points is walked one step too far, over the head of the list. The memory
  before the head is taken as a last point; it goes into the file as its last row.
- `Control/SocketKlipper.c`: a full buffer gets its closing zero one byte past its end, in the buffer after it. That one is
  cleared before it is used.
- `Control/PrintControl.c`: when no request matches, the "resends left" byte is read out of a condition variable that lies
  before the head of the list. `serialSendCond` is therefore defined right before it.
- `Upgrade/UpgradeManager.c`: for a box without an id, the byte before the id field is cleared.
