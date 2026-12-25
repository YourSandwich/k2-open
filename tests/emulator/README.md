# The emulated printer

A whole K2 Plus Klipper on your PC, without a printer. It starts Creality's Klipper from Creality's own system image, with
Creality's configuration and Creality's start script. If you want, the boards answer too: the programs that run on the real
main, nozzle, motor, belt and CFS boards run here in [Renode](https://renode.io), an emulator for microcontrollers. You can
put your own module in, let the printer home, measure its bed or change its filament, and compare the run with Creality's.

It is a place to try a change before it touches a machine. It does not prove that the change is safe on one: see [what an
equal run shows](#what-an-equal-run-shows-and-what-it-does-not).

## What is real here and what is a model

| Part | Here |
|---|---|
| Klipper, Creality's modules, start script, configuration | Creality's own files from `1.1.8.0`, on Creality's own Python. Nothing in the image is changed |
| main board, nozzle board | Creality's board programs in Renode |
| four axis motor boards, the extruder's motor board | Creality's board programs in Renode. They run on default settings, not on a real board's calibration |
| two belt tension boards, one CFS box | Creality's board programs in Renode |
| the RS485 bus, the serial lines | a small program passes every byte on and writes it down |
| sensors, heaters, axes with their end stops, the bed under the nozzle, the cutter, the filament in the box and the tubes | models written for this, one page: [boards, sensors and models](models.md) |
| the tag reader of the rack, screen, camera, a second box, the CFS-Pro, the boards' bootloaders | not there. A question to them gets no answer |

`master-server`, the program between the screen and Klipper, can run beside it: [services and
scripts](../emulator_runs/README.md).

## First start: Klipper without boards

You need Creality's image, `podman` and the command tables of the boards, as in
[testing.md](../../docs/testing.md#compare-a-module-with-crealitys). Then, from the repository's root:

```bash
mkdir -p ~/.cache/k2-open/emu
tests/emulator/run.sh ~/.cache/k2-open/emu/stock tests/emulator/gcode/empty.gcode
cat ~/.cache/k2-open/emu/stock/exit_code
```

It takes about 15 s on a quiet PC and prints `0`: Klipper came up, read all its modules and ended when its input did. The
folder must be a new one for each run.

In this plain form nothing answers. Klipper writes what it would send to the boards into files and waits without end where it
needs an answer, which is in the start of the motors. So it shows how a module loads, what it registers and what it sends at
start, and nothing about motion.

## Your own module in it

Every file named after the G-code file replaces Creality's module of the same name, for this run only:

```bash
tests/emulator/run.sh ~/.cache/k2-open/emu/mine tests/emulator/gcode/empty.gcode klipper/modules/filament_rack_wrapper.py
python3 tests/emulator/diff.py --mask-caller ~/.cache/k2-open/emu/stock ~/.cache/k2-open/emu/mine
```

`mine/swaps.txt` says what was replaced. The comparison prints `same` for nine files, from the messages to each board to the
state of every printer object, and ends with 0. Any other line names the file and shows the first lines that differ.
`--mask-caller` belongs to modules in `.py` form: it leaves out which function wrote a log line, since that can differ from a
compiled module's, and lists the lines where it did.

This is the last step of every module's test in [`tests/`](..).

## With the boards' own programs

**Once:** Renode, and two small libraries that are built in a container with Creality's compiler. They need Rust with the
target `armv7-unknown-linux-gnueabihf`.

```bash
mkdir -p ~/opt/renode-1.17.0
curl -fL https://github.com/renode/renode/releases/download/v1.17.0/renode-1.17.0.linux-portable.tar.gz | tar -xz -C ~/opt/renode-1.17.0 --strip-components=1
podman build --arch arm -t localhost/k2-chelper-buster klipper/toolchain/chelper
tests/emulator/i2c_shim/build.sh
tests/emulator/faketime_build.sh
```

**A start with every board and a healthy CFS box,** held open for 90 s:

```bash
K2_BOOT_LIVE=1 K2_BOOT_RS485=1 K2_BOOT_CFS=healthy K2_BOOT_USERDATA=1 K2_BOOT_IDLE=90 \
  tests/emulator/run.sh ~/.cache/k2-open/emu/live tests/emulator/gcode/empty.gcode
```

It needs 6 GB of memory. Look in `live/klippy.log` for `All motors are normal`, about 15 s after its first line, and in
`live/rs485.log` for the box, address `01`, answering once per second. Without `K2_BOOT_RS485=1` no motor board answers:
Klipper reports ready all the same, asks every motor for its settings for about three and a half minutes, reports `key798`
and ends with 255. Creality's Klipper does that too, it is not the emulator.

All switches are in one table: [options and files](options.md).

## Ready scenarios

A move needs exact timing, and no PC emulates all boards at full speed. So the scenarios run in slow motion: Klipper's clock
and every board are held to the same fraction of real time ([time](time.md)). These options are the same for all of them:

```bash
emu="K2_BOOT_LIVE=1 K2_BOOT_RS485=1 K2_BOOT_PROBE=1 K2_BOOT_SENSORLESS=1 K2_BOOT_E_STALL=1 K2_BOOT_CYCCNT=fast
     K2_BOOT_USERDATA=1 K2_BOOT_API=1 K2_BOOT_USERLAND=tests/emulator_runs/gcode K2_BOOT_SCALE=1"
env $emu K2_BOOT_PACE=0.08 tests/emulator/run.sh ~/.cache/k2-open/emu/home tests/emulator_runs/gcode/g28xy.gcode
```

The last line is the first scenario. It ends with `X:342.500 Y:3.8` or so in `home/userland/gcode.jsonl`: the head stands 10
mm inside both ends. For the others put in the row's speed, its extra options and its file:

| Scenario | `K2_BOOT_PACE` | Extra options | File | Takes |
|---|---|---|---|---|
| home X and Y against the frame | 0.08 | | `tests/emulator_runs/gcode/g28xy.gcode` | 22 min |
| home everything from cold, with the nozzle wipe | 0.08 | | `tests/emulator_runs/gcode/g28.gcode` | 30 min |
| `G29`: home, heat, wipe, mesh of 9 x 9 points | 0.07 | `K2_BOOT_THERMAL=1` | `tests/emulator_runs/gcode/leveling_cold.gcode` | 2 h 20 min |
| tighten both belts | 0.07 | `K2_BOOT_BELT=1` | `tests/emulator_runs/gcode/belt_tension.gcode` | up to 50 min |
| find the cutter | 0.07 | `K2_BOOT_CUTTER=1 K2_BOOT_TOOLHEAD=empty` | `tests/emulator_runs/gcode/calibrate_cut_pos.gcode` | up to 55 min |
| load a slot, print a little, cut, unload | 0.06 | `K2_BOOT_CFS=filament_a K2_BOOT_CUTTER=1 K2_BOOT_TOOLHEAD=empty K2_BOOT_THERMAL=1` | `tests/emulator/gcode/filament_gate.gcode` | 1 h 40 min |
| change from slot A to slot C | 0.06 | `K2_BOOT_CFS=filament_acd` and the other three | `tests/emulator/gcode/filament_change.gcode` | 2 h |
| measure the input shaper | 0.08 | `K2_BOOT_LIS2DW=1` | `tests/emulator_runs/gcode/inputshaper.gcode` | 65 min |

The times are from a desktop with 16 cores (Ryzen 9 7950X) and little else running. The fraction has to fit your PC:
[time](time.md) says how to find it.

**Your own sequence** is a text file with one G-code command per line. `;@sleep 60` waits 60 s of Klipper's time: begin with
it, since Klipper refuses to home before the motors are up. `;@timeout 1200` allows a command that long.

## Reading a run

| File in the run's folder | Content |
|---|---|
| `exit_code` | Klipper's own end: `0` as asked, `255` with an error. `run.sh` itself ends with 0 in both cases |
| `userland/gcode.jsonl` | scenarios: every command, what Klipper answered, and the time |
| `klippy.log` | Klipper's log, as on the printer |
| `mcu.txt`, `nozzle_mcu.txt` | every message to the board, in plain text; `.rx.txt` what came back |
| `rs485.log` | every frame on the bus with its time and sender |
| `status-*-ready.json` | the state of every printer object when Klipper was ready |

**Was the run valid?** `python3 tests/emulator/pacer_lag.py ~/.cache/k2-open/emu/home 0.08` says so for a scenario: it ends
with 1 when a board fell more than 1 % behind the others in any second. Such a run says nothing, good or bad. Run it again
with less going on.

**Is it equal to Creality's?** Run the scenario twice, once with Creality's module and once with yours, then compare. Two
runs with Creality's module are not equal to the last bit either, so each scenario has a script that knows what may differ
and why:

| Scenario | Compare with |
|---|---|
| home X and Y | `python3 tests/emulator/racing_pair.py STOCK MINE` |
| home everything | `python3 tests/emulator/g5_diff.py --mask-caller STOCK MINE` |
| `G29` | `tests/emulator/leveling_cold_gate.sh --mask-caller STOCK MINE` |
| belts | `tests/emulator_runs/belt_gate.sh --mask-caller STOCK MINE` |
| cutter | `tests/emulator_runs/cut_pos_cold_gate.sh --mask-caller STOCK MINE` |
| load, change | `tests/emulator/filament_gate.sh STOCK MINE` |
| input shaper | `tests/emulator_runs/shaper_gate.sh --mask-caller STOCK MINE` |

Some limits in the scripts for `G29`, belts, load, change and input shaper come from pairs of runs with Creality's modules.
When such a limit is missing, the scripts name it (`no .. for the 230769 Bd link`) and fail, or end with 2, whatever your
module does. Their other lines still count. Two such runs give you the number, and the top of the script that names it says
how it was taken.

## What goes wrong

| What you see | What it means |
|---|---|
| `run.sh` ends with 2 and one sentence | an option lacks its partner, or a value is wrong. The sentence names it |
| `.. is not named in tests/emulator/inputs_without_probe.txt ..: it needs K2_BOOT_PROBE` | without `K2_BOOT_PROBE=1` homing Z is not modelled, so only files known not to home Z are taken. For a file of your own that homes no Z, add a line `SHA256 NAME` to that list, with one space (`sha256sum` prints two), and indented below it the reason |
| `mkdir: cannot create directory` | the run's folder exists already |
| `key60` at the first move | `K2_BOOT_USERDATA=1` is missing: Klipper wants to write into a folder that a new printer does not have |
| `The motor parameters are initializing` | a move came before the motors were up. Begin the file with `;@sleep 60`. If it does, the boards were too slow: ask `pacer_lag.py` |
| `key21`, `Communication timeout during homing` | slow motion without `K2_BOOT_SCALE=1`, or the PC was too busy |
| `key343` | a board did not answer within 50 s: look at the end of its `.renode.log` |
| no `All motors are normal`, and `timeout` lines for the bus | without slow motion the boards must keep up with Klipper: too much else runs on the PC. Try again later, or in slow motion |
| ten lines `Timer too close` while Klipper starts | normal here. Later in a run they mean that the PC was too busy |
| a start without boards differs from another in lines with `query_fancheck` alone | the PC was busy. Klipper asks the fans for the first time about a second after it is ready, and the slower run got that far before its end. Make both runs again, each into a new folder |
| a compare script ends with 2 | the two runs had different speeds and cannot be compared |
| `belt_gate.sh` ends with 3 | a [bug of Creality's belt boards](../../notes/issues/belt_mdl.md) struck. The pair is not judged: run it again |

Two scenarios at the same time slow each other down until both are invalid. Run one after the other.

## What an equal run shows, and what it does not

**It shows,** for this sequence and nothing else: your module sends the same commands to the same board programs in the same
order, understands their answers the same way, writes the same log and leaves the same state. A forgotten retry, a wrong
byte, a changed limit or a missing answer shows up here.

**It does not show:**

- **Forces, heat and wear.** The bed's stiffness, the friction in the tube, where the cutter sits: these are numbers in a
  scenario file. Some come from one printer's logs, some are assumed.
- **Real timing.** The order of events is right, their distance in milliseconds is not. A module that is too slow for the
  printer's processor passes here.
- **What is not in the sequence.** A print of six hours, a full plate, a second box, a tag, a cable that comes loose.
- **That Creality is right.** Both runs may do the same wrong thing. Creality's bugs are reproduced here, and some were found
  this way ([issues](../../notes/issues/README.md)).

What the modules from here went through is in [testing](../../docs/testing.md#in-the-emulated-printer).

## Read on

- [Options and files](options.md): every switch, every file, every exit code
- [Time](time.md): why slow motion, how to find your PC's speed, which waits are at risk
- [Boards, sensors and models](models.md): what each model does, where its numbers stand, how to add one
- [The filament path](filament_path.md): how the box, the tube, the extruder and the cutter play together here
- [Services and scripts](../emulator_runs/README.md): `master-server` beside Klipper, and the G-code files with `;@` lines
