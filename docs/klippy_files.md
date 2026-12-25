# Klipper's open files

Creality publishes its Klipper as [K2_Series_Klipper](https://github.com/CrealityOfficial/K2_Series_Klipper), but what is
there is older than what runs on the printer. In firmware `1.1.8.0` 41 readable files of `klippy/` are different and 2 are
new. This page says what changed since the public commit `2a6fb6d0`.

None of these files is in this repository. [`linux/build.sh`](../linux/README.md) takes them from the firmware image you
downloaded.

**Take Klipper and its configuration from the same version.** They do not mix:

- `resolution` in `[gcode_arcs]` was the length of a straight piece (1.0 mm) and is now the allowed deviation from the arc
  (0.012 mm). The newer configuration on the older Klipper cuts every arc into pieces of 0.012 mm.
- When the newer Klipper is ready, it runs the macro `CANCEL_CHAMBER_FAN_SWITCH`, which the older configuration does not
  have.
- The public version does not even match itself: its macros call `SET_TEMPERATURE_FAN_SWITCH`, a command its own Klipper does
  not know.

## Changes you can notice in a print

| File | What `1.1.8.0` does |
|---|---|
| `gcode.py` | **Cancelling works at once:** a cancel request is checked before every line of a script and inside the long waits; until it is done, further commands are refused. A command can now warn (`##` line) instead of failing: a number that cannot be read, or lies outside its limits, is a warning and the command continues without it. Error texts are no longer written into the print history here. `*` and `\|` inside an argument no longer cut it off |
| `extras/gcode_move.py` | Resuming after a power loss was rewritten: no other command can get in between, it stops when homing failed or the filament has run out, it knows prints whose file does the colour change itself, and the speed is exact (it was 4 % too slow). New command `SAVE_ENDPRINT` ends a cancelled print: finishes the moves, repairs a shifted zero point, heaters off, `END_PRINT` |
| `extras/virtual_sdcard.py` | Files that do the colour change themselves (`M8200` lines): the plain `T` lines are skipped, and without a CFS the `M8200` blocks are. `M5001` takes a picture for the time-lapse. The resume after a power loss runs beside the print loop and can be cancelled |
| `extras/pause_resume.py` | Cancel stops the running command first and then runs `CANCEL_PRINT`. Two new calls for the screen: stop now, and finish the stop |
| `extras/print_stats.py` | The time of a pause is counted right when the print is cancelled. The CFS's count of colour changes starts at zero with each print |
| `extras/heaters.py` | Temperatures are cut down to the limits in the macro `product_param`. Waiting for the bed is skipped when it is already hotter than asked. Every wait for a temperature can be cancelled. The band that counts as "reached" can be set (`max_delta`, still 2 degrees) |
| `extras/output_pin.py` | `SET_PIN` has `SYNC`: 1, the default, switches at once as before; 0 switches in step with the moves. The newer `M106` normally uses 0, so the part fan changes where the slicer meant it |
| `toolhead.py` | Work that is tied to a queued move is carried out when the move is reached; the older file had that switched off, and `SYNC=0` needs it. `min_cruise_ratio` as in newer Klipper. `M400 P` waits for the given time. Extruding while too cold is a warning, not an error |
| `kinematics/extruder.py` | `ENABLE_PRESSURE_ADVANCE VALUE=0` makes Klipper ignore the slicer's pressure advance. `SET_NOZZLE_DIAMETER` also calculates new limits for extruding, but they count only after a restart: the planner keeps the ones it was given at the start, and the command does not pass the new ones on. Extruding while too cold is a warning |
| `kinematics/corexy.py` | Giving back the normal limits no longer marks an axis as homed that was not |
| `extras/gcode_arcs.py` | Arcs are cut by deviation and not by length: small arcs get finer, big ones coarser, between 0.1 and 1 mm per piece, and faster to compute |
| `extras/temperature_fan.py` | The chamber fan runs by temperature only after `SET_TEMPERATURE_FAN_SWITCH VALUE=1`; before that it is off |
| `extras/filament_switch_sensor.py` | Filament run out without a CFS in use pauses the print with a message (key358) |
| `extras/homing.py` | Works without a CFS. Continues in a defined way when the light barriers of the bed were not reached in time, and when the probe may miss the bed on purpose |
| `extras/probe.py` | A probe can be limited in depth (`ZMAX_DIST`), and probing can be cancelled |
| `extras/z_align.py` | The bed motors are stopped when the light barriers are not reached in time. Each change of a light barrier is reported |
| `extras/z_tilt.py` | A failed tilt adjustment is a warning, the print continues |
| `extras/gcode_macro.py` | A macro that calls itself gives a warning, not an error |
| `extras/auto_addr_wrapper.py` | Knows the CFS-Pro as a second kind of box. A box that shows up a second time under another address keeps its first one |
| `extras/metadata.py` | Reads more slicers: print time, first layer, filament weight, whether the file does the colour change itself. Broken characters in a file no longer stop it |
| `mcu.py` | A temperature sensor out of range switches the heaters off and is reported under its own part; the older file looked at the main board's state for the bed too. The check starts when Klipper is ready |
| `reactor.py` | **An error inside a timed task is written to the log and Klipper continues**; before, it shut the printer down. Some misspelt names repaired |

## Changes you do not notice

| File | What `1.1.8.0` does |
|---|---|
| `extras/resonance_tester.py`, `extras/shaper_calibrate.py` | The vibration test can be cancelled, gives back the old accelerations in every case, and its result counts at once, without reloading |
| `extras/heater_bed.py` | A power calibration for beds on 110 V and 220 V. The K2 Plus configuration does not use it |
| `extras/load_ai.py` | After the picture of the waste chute the nozzle is no longer wiped and parked |
| `extras/bus.py` | I2C on any two pins, and a newer way to set up I2C. The board or `klipper_mcu` at the other end must know it: **the one in the public tree does not** |
| `extras/tool.py` | Messages for Creality's cloud go into one file per day |
| `webhooks.py` | A call that runs G-code without waiting its turn. Writes down which program sent a request |
| `extras/statistics_ext.py` | One more value in the status: Klipper's clock |
| `extras/io_remap.py` | Any number of pins on any board. Not in the K2 Plus configuration |
| `extras/temperature_mcu.py` | Knows the chip GD32F502 |
| `extras/tmc.py`, `extras/tmc2208.py` | Motor drivers the K2 Plus does not have |
| `kinematics/cartesian.py` | Other printers: the K2 Plus is `corexy` |
| `stepper.py` | Works without a CFS |
| `klippy.py`, `extras/__init__.py` | Make the new warnings known to all files |
| `util.py` | Two helpers the CFS module needs |
| `serialhdl.py` | A replaced log call; removing a handler twice is no error |
| `chelper/__init__.py` | Comments only |
| `extras/ms3200x.py`, `extras/tmc2262.py` | New here: two motor drivers, MS32008 and TMC2262. Neither is in the K2 Plus configuration |

## What the modules here need

The modules in `klipper/modules/` import four names that the public version does not have: `ModuleCommandError`, `partial`,
`key_exists` and `DEV_TYPE_CFS_PRO`. They also read `AddrManager.type`, the kind of a box, and without it Klipper stops as
soon as a box answers. `linux/klippy.patch` adds them, so that the modules also load on the public version. What the first
table lists is then missing.
