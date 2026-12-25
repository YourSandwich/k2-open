# Services and scripts beside the emulated Klipper

In the [emulated printer](../emulator/README.md) Klipper can run with its socket open, as on the printer (`K2_BOOT_API`). Two
things can then talk to it: a list of G-code commands, or Creality's own `master-server`.

## A list of commands

```bash
K2_SLOT_HELD=1 tests/emulator_runs/gate.sh --script tests/emulator_runs/gcode/smoke.gcode ~/.cache/k2-open/emu/smoke
```

That starts Klipper twice without boards, sends the commands of the file one by one, and compares the two runs. After a
minute or two it prints `boot.diff exit 0, userland.diff exit 0`: both comparisons found the runs alike. With a module file
at the end the second run uses that module. `K2_SLOT_HELD=1` says that no other emulator run is on. All
[options](../emulator/options.md) of the emulator pass through, so the same line with the scenario options runs a pair with
boards.

One run alone, as in the scenarios of the emulator's page:

```bash
K2_BOOT_API=1 K2_BOOT_USERLAND=tests/emulator_runs/gcode tests/emulator/run.sh ~/.cache/k2-open/emu/one tests/emulator_runs/gcode/smoke.gcode
```

**The file** has one command per line. `;` starts a comment, and three comments do something:

| Line | Effect |
|---|---|
| `;@sleep 60` | wait 60 s. Begin with it when boards take part: Klipper refuses to move before the motors are up |
| `;@timeout 1200` | from here on wait that long for a command's end. The default is 600 s |
| `;@wait_print 10 4000` | after `SDCARD_PRINT_FILE`: look every 10 s whether the print has ended, for at most 4000 s |

In slow motion these are Klipper's seconds. To end a run early, make an empty file `userland/stop` in its folder while a
`;@wait_print` is waiting.

**The record** is `userland/gcode.jsonl`, one line per event: the command (`params`), Klipper's text (`output`), the end
(`result` or `error`). A script ends early at `timeout`, `closed` (Klipper went away), `not_ready` (Klipper never became
ready) or `stopped`.

`tests/emulator_runs/gcode/` has the scenarios' files. Each begins with a comment that says what it does and which options it
needs.

## Creality's `master-server`

```bash
K2_SLOT_HELD=1 tests/emulator_runs/gate.sh ~/.cache/k2-open/emu/services
```

Two starts of 130 s each, without boards. Creality's `ubusd`, `device_manager` and `master-server` run beside Klipper, and a
small program in between writes down every message on Klipper's socket. Then both runs are compared. One file is compared
without its end: `master-server` writes the encrypted `user_data_not_deleted.json`, and its last 16 bytes are others in every
run, because they hold the end of the text and leftover memory behind it. Every other difference counts, but two come from a
busy PC alone: two of `master-server`'s threads send their messages in another order, or `master-server` answers later than
the 5 s that Klipper's CFS module waits for it, and one `klippy.log` lacks the line `get preloading_poweron`. Then make the
pair again, into a new folder.

| In `<run>/userland/` | Content |
|---|---|
| `uds.jsonl` | every message between Klipper and `master-server`, with its direction |
| `shm/` | the shared memory in which `master-server` tells the screen the printer's state |
| `sysvipc_msg.txt` | the queues to the other services |
| `files.tar` | what the services wrote to the disk, and their logs |
| `instances.txt` | how stock would start each service |

**Not there:** the other services, among them the screen, the app's and the local network's. So the queues to them only fill.
For all of them at once there is [the whole printer](#the-whole-printer). The printer's stored identity is replaced by
made-up values (`tests/emulator/bin/get_sn_mac.sh`).

### Another `master-server`

A program named `master-server` among the files at the end of the line takes Creality's place, so this compares Creality's
with the one from [`programs/master_server/`](../../programs/master_server/README.md#build):

```bash
K2_SLOT_HELD=1 K2_BOOT_ASK=1 tests/emulator_runs/gate.sh ~/.cache/k2-open/emu/ours ~/.cache/ms_whole/master-server
```

`K2_BOOT_ASK=1` adds `ask.py`. It takes the place of the web page on the local network, asks the 14 questions that only read
(settings, temperatures, files, slots of the CFS and so on) and writes every message that comes back into `answers.jsonl`.

**A small print in two minutes.** With `K2_BOOT_ASK=print` the page's stand-in has `print_play.gcode` printed instead, a
square of 10 layers. A Klipper without boards cannot print, so `print_play.py` plays its side: from the print's first request
on it answers what would move or heat, and sends the progress that Klipper sends during a print. `master-server` goes through
its whole preparation, the print and its end, and writes the print into its history. Everything else still comes from the
real Klipper. **The play does not show** what Klipper and the boards make of the commands, how long a step takes,
temperatures, and a step that fails. For that the scenarios with boards are there.

## The whole printer

It needs the command tables of the boards, once ([testing](../../docs/testing.md#compare-a-module-with-crealitys) has the
command), and for the boards Renode and the two helpers of [the
emulator](../emulator/README.md#with-the-boards-own-programs). Then a run of Creality's tree, and one with your `./build.sh
--all` in it:

```bash
tests/emulator_runs/whole_printer.sh ~/k2-firmware/1.1.8.0/rootfs ~/.cache/k2-open/emu/stock
cp -a ~/k2-firmware/1.1.8.0/rootfs/. ~/.cache/k2-open/emu/tree && cp -a build/usr build/sbin ~/.cache/k2-open/emu/tree
tests/emulator_runs/whole_printer.sh ~/.cache/k2-open/emu/tree ~/.cache/k2-open/emu/mine ~/.cache/k2-open/emu/stock
```

If a start ends with `threads still moving after 3 passes`, the PC was too busy: start it again.

Everything that Creality's start scripts start runs here at once, from the root file system you name: Klipper with its
boards, Moonraker, nginx with Fluidd, `master-server`, `display-server`, `web-server`, `app-server`, `audio-server`,
`wifi-server`, `upgrade-server`, `Monitor`, `device_manager`, `mdns`, `webrtc`. So a program you replaced can be tried before
it goes on a printer. The third argument holds the run against the one with Creality's tree.

A run opens seven pages of the screen by touch, asks Fluidd, Moonraker and `web-server` on their ports, looks whether every
program is still the same process, and starts two prints, one from Fluidd and one from the page on the local network. It
waits until nozzle and bed heat, and stops them. Each check is a line with PASS or FAIL. With a run of Creality's tree beside
it, it also compares the pages point by point, the open ports, and what the camera's programs say when there is no camera.
The pages lie in the run's folder as `*.png`.

It takes about eight minutes, 8 GB of memory and eight processor cores. For less there is `BOARDS`:

| `BOARDS` | What runs | Needs |
|---|---|---|
| not set | all boards in Renode | 8 GB, eight cores |
| `<folder>/run` of an earlier whole run | the main and the nozzle board in Renode. The motor boards and the CFS box are played: each question gets the answer it got in that run | 4 GB, three cores |
| `none` | Klipper without boards. Nothing heats, so the prints are left out | 2 GB, two minutes |

**Not there:** a camera, a network, the cloud, a move, a finished print. Klipper's own bed measurement before a print from
Fluidd is switched off in the configuration, because homing needs slow motion. Every program that writes a board or the
system is replaced by one that only writes down that it was called (`run/scene/stand_ins.txt`), and the run does not start
without that. `webrtc` ends in some runs because it cannot reach the cloud, with Creality's program too, and `Monitor` starts
it again.

## Comparing

`python3 tests/emulator_runs/diff.py <run a> <run b>` compares two script runs or two service runs and ends with 1 when they
differ. It leaves out clocks, ids made from the clock, and how often a question was repeated. The flow of a print is counted
per whole second of the clock, so only its presence counts. Three kinds of requests to Klipper, the record of a camera
picture and the lines of `master-server`'s console come from threads of their own: they must be there, their place among the
others does not count. `master-server`'s log is shown and not compared: two of its threads write into each other's lines. On
a very busy PC Klipper can need more than 10 s to start; `master-server` then connects a second time and the runs differ in
that, so start the comparison again.

The scenarios have their own compare scripts in this folder (`belt_gate.sh`, `cut_pos_gate.sh`, `shaper_gate.sh` and their
`_cold` forms). Each says in its first lines which two runs it wants and what it allows to differ. [Reading a
run](../emulator/README.md#reading-a-run) lists them.

## A whole print

`tests/emulator_runs/print_run.sh` prints a shortened multi-colour file on the emulated printer and `print_check.py` judges
it. It takes most of a day. The model file is one of the samples in Creality's own image, cut down by `print_cut.sh`. It also
wants a folder with a configuration with a bed mesh, which `seed_mesh.sh` makes from a `printer.cfg` of yours.
