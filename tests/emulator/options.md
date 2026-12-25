# Options and files of the emulated printer

`tests/emulator/run.sh <new folder> <G-code file> [module file ...]` takes everything else from the environment. An option
that is not set changes nothing. A wrong value, or an option without the one it needs, ends the run before it starts: exit 2
and one sentence.

`run.sh` passes on to its children only variables whose names begin with `K2_`, and the few a shell or `podman` needs
(`PATH`, `HOME`, `LANG`, `TZ`, `CONTAINERS_STORAGE_CONF` and the like). Nothing else from your environment, no token and no
agent socket, reaches a run or its logs. The scripts set `K2_BOOT_RS485_PORTS`, `K2_BOOT_EXTRUDER_LINK`, `K2_BOOT_SCALE_ENV`,
`K2_I2C_EEPROM` and `K2_PROCD_*` for each other: they are no options.

## What takes part

| Option | Needs | Effect |
|---|---|---|
| `K2_BOOT_LIVE=1` | | the main and the nozzle board run in Renode, and Creality's `klipper_mcu` beside Klipper. Without it nothing answers |
| `K2_BOOT_RS485=1` | `LIVE` | the four axis motor boards and the extruder's |
| `K2_BOOT_BUS_RECORD=<run>` | `LIVE`, no `RS485` | the motor boards and the CFS box played from the bus logs of an earlier run with `RS485`: each question gets the answer it got then. For a busy PC, and for runs in which nothing moves |
| `K2_BOOT_CFS=1` | `RS485` | one CFS box without its sensors, so it reports their errors |
| `K2_BOOT_CFS=healthy` | `RS485` | the box with sensors, memory and tag readers, at rest |
| `K2_BOOT_CFS=filament_a`, `filament_acd` | `RS485`, `CUTTER`, `USERDATA`, `TOOLHEAD=empty` | the healthy box with filament in slot A, or in A, C and D ([filament path](filament_path.md)) |
| `K2_BOOT_BELT=1`, `off` | `RS485` | the two belt boards: both belts right, or X too loose and Y too tight |
| `K2_BOOT_PROBE=1` | `LIVE` | both Klipper boards in one emulation, with strain gauge, trigger wire, bed and the two Z switches. Every run that homes Z needs it |
| `K2_BOOT_SENSORLESS=1` | `PROBE`, `RS485` | the X and Y motor boards on the main board's pins, with a head that runs into walls |
| `K2_BOOT_ZMOTION=1` | `SENSORLESS` | the same for the two Z boards |
| `K2_BOOT_E_STALL=1` | `LIVE`, `RS485` | the extruder's stall line joined to the nozzle board |
| `K2_BOOT_CUTTER=1` | `SENSORLESS` | the cutter's lever and its switch |
| `K2_BOOT_THERMAL=1` | `LIVE` | nozzle and bed heat up and cool down. Without it every sensor always reads 25 °C, so `M109` never returns |
| `K2_BOOT_LIS2DW=1` | `LIVE` | the accelerometer, at rest |
| `K2_BOOT_TOOLHEAD=empty` | `LIVE` | no filament at the head at power-on. The default is loaded |

## How it runs

| Option | Needs | Effect |
|---|---|---|
| `K2_BOOT_IDLE=<s>` | | holds the G-code back for that long after the start |
| `K2_BOOT_API=<s>` | | Klipper is started as on the printer, with its socket open, and ends that long after the script. The G-code file goes to the script client |
| `K2_BOOT_USERLAND=<folder>` | `API` | what runs beside Klipper: `tests/emulator_runs/gcode` the script client, `tests/emulator_runs` Creality's `master-server` |
| `K2_BOOT_ASK=1` | `USERLAND=tests/emulator_runs` | a stand-in for the local network's page asks `master-server` for everything it shows, 40 s after its start; `K2_BOOT_API` counts from the last answer |
| `K2_BOOT_ASK=print` | `USERLAND=tests/emulator_runs` | the same stand-in has a small file printed; Klipper's side of the print is [played](../emulator_runs/README.md#another-master-server) |
| `K2_BOOT_PACE=<r>` | `PROBE` or `SCALE` | holds the emulation to at most r of real time, `0 < r <= 1` ([time](time.md)) |
| `K2_BOOT_SCALE=1` | `PACE` | Klipper's clock runs at the same r, and every board has its own brake |
| `K2_BOOT_CYCCNT=fast`, `diagnostic` | `PROBE` | reads the boards' cycle counter in a cheaper way. `diagnostic` does both and compares |

`K2_BOOT_IDLE`, `K2_BOOT_API` and the waits in a script count Klipper's seconds, also in slow motion.

## What the printer looks like

| Option | Effect |
|---|---|
| `K2_BOOT_USERDATA=1` | the empty folders `creality/userdata/box` and `config`, as on a printer that was started before. Without them the first move ends with `key60` |
| `K2_BOOT_USERDATA=<folder>` | the same, with your copy of a printer's `userdata/config` in it (`<folder>/config`) |
| `K2_BOOT_CONFIG=<folder>` | your own `*.cfg` files in place before Creality's start script runs. The script then treats them as an update does |
| `K2_BOOT_PRINT=<file>` | a print file under Creality's path, for `SDCARD_PRINT_FILE FILENAME='<its name>'` |
| `K2_ROOTFS=<folder>` | another stock version's root filesystem. The default is `~/k2-firmware/1.1.8.0/rootfs` |

## For special questions

| Option | Needs | Effect |
|---|---|---|
| `K2_BOOT_SILENT=mcu` | `LIVE`, no `PROBE` | the main board never answers: Klipper gives up after 50 s with `key343` |
| `K2_BOOT_TTYS4=1` | | a fourth serial port that nobody answers. Creality's board updater looks for it |
| `K2_BOOT_PROCD=1` | | takes the place of the service manager, so that Creality's scripts can stop and start Klipper |
| `K2_BOOT_SYSTEM=<image>` | `LIVE`, no module files | the plain Debian of [`linux/`](../../linux/README.md) in place of Creality's root filesystem; `linux/run.sh` sets it. Its own script starts Klipper there, so the G-code file and the options for the script client are not used |
| `K2_BOOT_STRACE=1` | | Klipper under a trace of its system calls, in `console.txt` |
| `K2_BOOT_485C=cold`, `warm`, `cold_ext` | `LIVE`, `RS485`, and none of `PROBE`, `SCALE`, `CFS`, `BELT`, `E_STALL` | what the motor boards do when Creality's updater calls them into their bootloader |
| `K2_BOOT_MOTOR_IMAGE=<file>`, `K2_BOOT_MOTE_IMAGE=<file>` | `RS485` | another program for the axis motor boards, for the extruder's |
| `K2_BOOT_SRAM_FILL=<file>`, `K2_BOOT_PAGE_FILL=<folder>` | `485C` | what is in the motor boards' memory, or in their stored settings, at power-on |

## Your PC

| Variable | Default | Meaning |
|---|---|---|
| `K2_CACHE` | `~/.cache/k2-open` | where the built parts lie: `boot/dict`, `boot/i2c_shim`, `boot/faketime_tw`. `i2c_shim/build.sh` does not read it and takes its folder as an argument |
| `K2_BOOT_DICT`, `K2_I2C_SHIM`, `K2_FAKETIME`, `K2_RENODE` | in `K2_CACHE`, `~/opt/renode-1.17.0/renode` | one of these parts from another place |
| `K2_PODMAN_MEMORY`, `K2_PODMAN_SWAP`, `K2_PODMAN_SHARES`, `K2_PODMAN_NAME` | none | limits and a name for Klipper's container. Renode runs outside it |
| `K2_PODMAN_OPTIONS` | none | further options of `podman run` for the same container, for example another list of allowed system calls |
| `K2_SLOT_KLIPPY_CPU`, `K2_SLOT_CPUS` | `1`, all | the processor core for Klipper, and the ones for the rest of its container, for two runs side by side |
| `K2_SLOT_HELD=1` | | you confirm that no other Renode runs. `tests/emulator_runs/gate.sh` and the tests that start Renode ask for it |
| `PYTHONHASHSEED` | `0` | fixed, so that two runs are alike |

## Files of a run

| File | Content |
|---|---|
| `command.txt`, `exit_code`, `console.txt` | how Klipper was started, how it ended, what it printed |
| `swaps.txt` | which of Creality's files were replaced |
| `klippy.log`, `status-<n>-ready.json`, `status-<n>-disconnect.json` | log, and every object's state when ready and at the end |
| `config/`, `config_end/`, `userdata/`, `tmp/` | the configuration at the start and at the end, what Klipper wrote into `userdata`, the accelerometer's tables |
| `<board>.txt`, `<board>.rx.txt` | messages to and from the board in plain text. `<board>` is `mcu`, `nozzle_mcu`, `rpi` |
| `<board>.tx`, `<board>.rx`, `<board>.log` | the same line as bytes, and the time of every read |
| `rs485.bin`, `rs485.rx`, `rs485.log`, `rs485.collisions` | the bus: what Klipper sent, what the boards sent, both with time and sender, two at once (must be empty) |
| `extruder.*` | the same for the line between nozzle board and extruder's motor |
| `<machine>.renode.log`, `<machine>.renode.console` | what Renode says about a board: stops, warnings, the models' own lines |
| `userland/gcode.jsonl` | scripts: every command, answer and time |
| `filament_path.log`, `filament_toolhead.log` | the filament model's events in the box and at the head |
| `relays.txt`, `links.txt`, `clock.txt`, `env.txt`, `helpers.txt`, `slot.txt`, `faketime.txt`, `belt_scenarios.txt`, `belt_p_ms.txt` | under which conditions the run was made. The compare scripts read them |
| `renode_kill.txt` | only there when a Renode had to be ended by force |
| `images/`, `images.txt`, `bus.renode.*`, `boot_key.txt`, `flash_<board>.bin`, `sram_<board>.bin`, `fill.txt`, `page.txt`, `mcu_util_485_c.*`, `mote_frame.bin` | runs with `K2_BOOT_485C` or another board program |
| `procd.log`, `ttyS4.tx` | runs with `K2_BOOT_PROCD`, `K2_BOOT_TTYS4` |

During a run, `<machine>.renode.in` takes commands for Renode's monitor. `tests/emulator/gpio_level.sh <run> <board> <port>
<pin> <0|1>` uses it to change a pin, for example to put filament into the head: `gpio_level.sh RUN nozzle_mcu A 11 0`.

## Exit codes of `run.sh`

| Code | Meaning |
|---|---|
| 0 | the run took place. `exit_code` says how Klipper ended |
| 2 | wrong options, an input that is not allowed without `K2_BOOT_PROBE`, or a module file that does not match exactly one of Creality's |
| 3, 5 | a program that passes the bytes on ended early: bus, board lines |
| 4 | Creality's `klipper_mcu` ended early |
| 6, 7, 8 | the container may not use the processor core meant for Klipper, or a helper could not be moved off it |
| 9, 10 | `K2_BOOT_PROCD` or `K2_BOOT_TTYS4` could not be set up |
| 125 and up | `podman` itself failed |

To end a run early, send `run.sh` a TERM, for example with `timeout 600 tests/emulator/run.sh ..`. It ends in order and keeps
all logs.
