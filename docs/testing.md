# Testing

Every part here was compared with Creality's own file. Most of them also ran in an emulated printer on a PC, and some on a
real K2 Plus with a CFS. This page says what each test covers and how you repeat it. It all runs on your PC, and nothing
connects to a printer.

| You want to | Go to |
|---|---|
| see on what each part was tested | [What was tested on what](#what-was-tested-on-what) |
| run a test that takes a minute | [Quick check](#quick-check) |
| compare the part you work on with Creality's | [a Klipper module](#compare-a-module-with-crealitys), [a program](#compare-a-program), [a board](#compare-a-board) |

## What was tested on what

| Part | Compared with Creality's file | Emulated printer | Real printer |
|---|---|---|---|
| Klipper modules, move planner, C library | same moves, same results | homes, levels, loads and unloads | three weeks of prints |
| Main and nozzle board | same bytes | yes | three weeks of prints |
| 22 programs: servers, cameras, cloud | same bytes | the servers | almost five hours of one print |
| CFS firmware | same results, function by function | loads, prints, unloads | reads tags, loads, feeds, unloads |
| Motor boards | same results, function by function | moves X, Y and Z | X, Y and Z: moves and homes them |
| Belt boards | same bytes | yes | |
| Tag reader at the spool holder | same results, function by function | | starts and reports its version |
| CFS Pro, touch panel drivers, AI checks, Wi-Fi, updates | same bytes or same results | some of the programs | |
| [Debian](../linux/README.md) in place of Creality's system | | starts and heats | |

## On a printer

**Klipper modules, main and nozzle board.** They printed PLA and PETG with one CFS, changes of filament included, and did the
printer's own calibrations: a full mesh of the bed, belt tension, cutter position and input shaping.

**22 programs and libraries.** They took the place of Creality's files. The system starts them as it starts Creality's, and
Fluidd, Moonraker, the network and all boards answer as before: `master-server`, `display-server`, `web-server`, `app-server`,
`audio-server`, `device_manager`, `mdns`, `ubus_call`, `calc_psd`, `cam_app`, `cam_sub_app`, `cam_util`, `capture`,
`ai_capture`, `webrtc`, `webrtc_local`, `detection`, `libcrealitycloud.so`, `libCrLog.so`, `libai_capture.so`,
`libdelivery.so`, `libshm.so`.

**CFS firmware.** The box reads the tags in its slots, loads a slot, feeds it during a print, pulls the filament back and
loads the next. It answers as fast as with Creality's firmware. Do not write it to your box: for one that stays silent
after a broken write there is no known way back.

**Motor boards.** The boards of X, Y and Z answer Klipper as with Creality's firmware, move to the same steps and home all
three axes. [Flash the boards](flashing.md#motors-of-x-y-and-z) has the steps and the way back.

**Tag reader at the spool holder.** It starts and reports its version. The tags of the spools in a CFS are read by the box.

## In the emulated printer

The [emulated printer](../tests/emulator/README.md) runs on a PC. It starts Creality's Klipper, and Creality's firmware on
boards that exist only as a program. With the Klipper modules from here in it, homing, levelling, belt tension, cutter
position, input shaping, and loading, cutting and unloading with the CFS end with the same result as with Creality's.

## Quick check

```bash
python3 tests/check.py
```

It takes less than a minute and needs Python 3.9 or later and NumPy, nothing from Creality. It runs 2,734 scenarios on five
of the modules, starts each of the five once, and compares the results with recordings of Creality's modules. A few
differences are known, mostly error texts that Python and Cython word differently:
[`tests/check_known.txt`](../tests/check_known.txt) lists each with its reason.

**All is well when** each of the five lines begins with `ok` and the next one with "All is well". A line such as `393 checks:
379 the same as Creality's, 14 differ as listed` means that all 14 are among the known ones. A new difference is printed with
both results, and the last line then says `FAILED`.

It runs on your PC's Python. The comparison in the next section takes the printer's own.

## Compare a module with Creality's

This runs the module from here and Creality's side by side, in Creality's root file system on its own Python 3.9. The first
command downloads Creality's image, once.

```bash
tools/stock_image.sh
tests/klipper/serial_485_wrapper_gates.sh py
```

When all is well it ends with `== all gates pass (py)`. With `compiled` in place of `py` it takes the compiled module.

**The other modules** also start the whole Klipper twice, once with each file. For that they need the command tables of the
boards. Make them once:

```bash
F=~/k2-firmware/1.1.8.0/rootfs
python3 tests/emulator/dict.py ~/.cache/k2-open/boot/dict \
  mcu=$F/usr/share/klipper/fw/F008/mcu0_140_G32-mcu0_022_000.bin \
  nozzle_mcu=$F/usr/share/klipper/fw/F008/noz0_130_G30-noz0_021_000.bin \
  rpi=$F/usr/bin/klipper_mcu
tests/klipper/box_wrapper_gates.sh py
```

**Only `query_fancheck` differs?** Klipper asks for its fans a second after it is ready, and on a busy PC one of the two
starts gets that far and the other does not. That says nothing about the module: run it again when the PC is quiet.

| Part | Compared | Command, in `tests/klipper/` |
|---|---|---|
| `serial_485_wrapper` | 103 calls, traffic on a simulated line | `serial_485_wrapper_gates.sh` |
| `motor_control_wrapper` | 353 calls, all moves, a start of Klipper | `motor_control_wrapper_gates.sh` |
| `box_wrapper` | 1,626 calls, all moves, a start of Klipper | `box_wrapper_gates.sh` |
| `filament_rack_wrapper` | 392 calls, two starts of Klipper | `filament_rack_wrapper_gates.sh` |
| `prtouch_v3_wrapper` | 260 calls, 6 recorded probe runs, all moves, two starts | `prtouch_v3_wrapper_gates.sh` |
| move planner | 27 sequences, line by line, and its memory use | `mymovie_drive.sh`, `mymovie_form.sh`, `mymovie_heap.sh`, `mymovie_trapq.sh` |
| `msgblock_485` | 706 cases | `msgblock_485_diff.sh` |
| `serial_485_queue` | 20 steps on a simulated line | `serial_485_queue_diff.sh` |
| `filament_change` | 1,235,848 pairs of colours | `filament_change_diff.sh` |
| `c_helper.so` as a whole | its 120 names, and that Klipper loads it | `chelper_dropin.sh` |

**Run [`./build.sh`](building.md) once before** the last four rows, `mymovie_form.sh`, `mymovie_heap.sh`, `mymovie_trapq.sh`
and each command with `compiled`: they use the files and the containers that it makes.

The `_gates.sh` take between one minute (`serial_485_wrapper`) and 25 minutes (`box_wrapper`). `mymovie_drive.sh` prints
nothing for about four minutes.

In a few places the Python form cannot do the same as Creality's compiled file. [Where the modules
differ](../klipper/deviations.md) says what differs and why it does no harm.

## Compare a program

Most programs built from here have the same bytes as Creality's file:

| The same bytes | Functions |
|---|---|
| `master-server` | all 2,695 |
| `display-server` | all 3,334 |
| `web-server` | all 947 of Creality's |
| the cloud library `libcrealitycloud.so` | all 557 |
| `app-server`, `audio-server`, `burn-server`, `device_manager`, `device_query`, `ubus_call`, `mdns`, `wipe_data`, `calc_psd`, `boot-play`, `libCrLog.so` | all |
| cameras: `cam_app`, `cam_sub_app`, `cam_util`, `capture`, `ai_capture`, `webrtc`, `webrtc_local`, `libai_capture.so`, `libshm.so`, `libdelivery.so` | all, in `cam_app` without the [reader of a picture's header](#two-parts-out-of-your-image) |
| AI checks: `ai_engine`, `yolo_attention`, `detection`, `EMdetection`, `libncnn_yolov5.so` | all, in `EMdetection` without a [class that nothing calls](#two-parts-out-of-your-image) |
| from the chip maker: `libwifimg-v2.0.so`, `libwirelesscom.so`, `libuapi.so`, `libtinymp3.so`, `tinyplayer`, `libsetlbf.so`, `libota-burnboot.so`, `ota-burnboot0`, `ota-burnuboot` | all |
| touch panels: `gt9xxnew_ts.ko`, `tlsc6x.ko` | all, except a checksum over the source text in the first |

<a name="two-parts-out-of-your-image"></a>**Two parts come out of your own image,** because their published source has no
licence. When `EMdetection` and `cam_app` are built, `tools/image_part.py` takes the machine code of these parts from
Creality's file and gives it to the linker:

- **A class for fitting lines in `EMdetection`.** Nothing calls it.
- **The reader of a picture's header in `cam_app`.** `h264_sps.cpp` does the same and is written anew. On 2,000 made-up
  headers both left the same bytes: `tests/camera/h264_sps/check.sh OUT`. The new one goes in with `./build.sh --all
  --changed cam_app`, and when you build for another Linux.

These are not the same to the last byte:

| Program | How far it is the same |
|---|---|
| `Monitor`, `wifi-server`, `upgrade-server` | all but five functions, whose instructions stand in another order. The comparison walks these five beside Creality's, step by step, through every branch |
| the logger | all but one word |
| `mcu_util`, `mcu_util_485` | compared by what they do: the same output, and the same bytes on the wire with simulated boards |
| `keybox` | every function but `main` has the same machine code, and it does the same on made-up storage images |

<details><summary>The commands</summary>

`OUT` is a folder for what gets built.

| Program | Command |
|---|---|
| one source file of `master-server` | `python3 -I tests/master_server/static_parity.py tests/master_server/parity/PrintControl/parity.tsv` |
| `Monitor`, `wifi-server`, `upgrade-server`, with their five functions | `tests/services/parity.sh OUT` |
| `app-server` | `tests/services/parity.sh OUT app-server` |
| cameras | `tests/camera/parity.sh OUT`, one alone: `tests/camera/parity.sh OUT cam_util` |
| AI checks | `tests/ai/parity.sh OUT` |
| the chip maker's | `tests/vendor-tools/parity.sh OUT` |
| the cloud library | `programs/cloud/build.sh OUT`, then `python3 -I tests/master_server/whole_parity.py OUT/libcrealitycloud.so usr/lib/libcrealitycloud.so` |
| the logger | `tests/fmtlog/parity.sh OUT` |
| `mcu_util`, `mcu_util_485` | `tests/flash/flash_diff.py`, [with what it needs](../programs/flash_tools.md) |
| `keybox` | `tests/keybox/keybox_diff.sh NEW_FOLDER` |

`python3 -I tools/decompile/coverage.py` shows how much of each program that covers. With the name of a program it shows the
pieces of code that are not compared.

</details>

<details><summary>How two programs are compared</summary>

Function by function. Each source file has a table in `tests/<program>/parity/` with its functions and their addresses. The
file is compiled with Creality's compiler, and every instruction, jump target and table entry of a function is compared. Only
addresses may differ, and each of them has to lead to the same function or variable.

The comparison of the whole file adds what lies between the functions: the order of functions, texts and variables, the
libraries and the start code.

</details>

**They also ran beside Creality's,** in a container without a network, with stand-ins for everything that plays, flashes or
restarts:

- `web-server` got every question and command of the page, uploads and a forced update, and gave the same answers.
- `app-server` got the messages of `master-server`, and the orders of the phone app from a made-up cloud, and did the same.
- `master-server` ran through a small print. Its Klipper side was played from a recording.
- `display-server` opened its home page, files, axes, filament and settings, then showed a print and an error. The pictures
  and the messages to `master-server` were the same as Creality's: `tests/display_server/pages_diff.sh OUR_PROGRAM OUT`.

<details><summary>More checks for <code>master-server</code></summary>

The scripts `*_diff.sh OUT` in `tests/master_server/` play made-up or recorded inputs to both versions of a file. Four of
them want a recording that is not here:

- `cfs_model_diff.sh` and `materialmanager_diff.sh` compare what `master-server` knows of the CFS. They need the
  `master-server.log` of a printer with one.
- `configanl_diff.sh` and `printcontrol_diff.sh` compare how it reads Klipper's answers. They need the file
  `userland/uds.jsonl` of a recorded start.

</details>

## Compare a board

`IMAGE` is Creality's image of the board, below `~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw`, and `OUT` the folder that
its [build](building.md#the-other-boards) made.

| Board | How far it is the same | Command |
|---|---|---|
| main, nozzle | the same bytes | `./build.sh` |
| belt | the same bytes | `firmware/belt/build.sh`, its own test is `firmware/belt/build_selftest.sh` |
| motors | 280 functions: 208 the same instruction for instruction, 72 with the same results | `python3 -I -B firmware/motor/parity.py IMAGE OUT/build/out` for all, [`tests/firmware/fn_diff/qk_diff.py`](../tests/firmware/fn_diff/qk_diff.md) runs both versions of one |
| tag reader at the spool holder | 175 functions: 131 the same instruction for instruction, the others compared by their results or by reading | `tests/firmware/rfd0_compare.py`, `tests/firmware/rfd0_image_check.py` ([how to call them](../firmware/rfid/README.md#build-and-compare)), `tests/firmware/fn_diff/fn_diff.sh` for the library |
| CFS | 963 functions of the box's own program, with the same results. RT-Thread comes from its own source, and [other code](../firmware/cfs/README.md#arms-c-library) stands in for Arm's C library | `python3 -I firmware/cfs/image/box_check.py IMAGE OUT NEW_FOLDER` for the whole box in the emulator, [`tests/firmware/fn_diff/cfs0.sh`](../firmware/cfs/README.md#compare-one-function) for one function, `tests/firmware/clib_edges.sh IMAGE OUT` for the C library |
| CFS Pro | the same bytes. Digits, pictures and keys come from Creality's image | `firmware/cfs_pro/build.sh` |

In the emulated box the CFS firmware loads, prints and unloads with the same steps on the bus as Creality's.

Each comparison has a test of its own that breaks a function on purpose and expects to see it reported (`*_selftest*`,
`*_mutants*`).

## Which version

Everything here is made for firmware `1.1.8.0`. The Klipper files and the firmware of the K2 Plus's boards and the CFS are the
same files in `1.1.8.2`, so what stands here about them holds for both.
