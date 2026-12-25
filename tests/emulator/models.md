# Boards, sensors and models

The board programs are Creality's. What surrounds them is written for this emulator: the chips on the board as far as the
programs use them, and the world behind the pins. A model answers as its data sheet says, or as a printer's log shows. Its
numbers are in a small separate file, so you can change the world without touching a model.

## The boards

| Board | Creality's program in `fw/` | Chip here | Files in `renode/` |
|---|---|---|---|
| main board | `F008/mcu0_140_G32-mcu0_022_000.bin` | GD32F303 | `mcu.resc`, `mcu_pair.resc`, `gd32f303.repl` |
| nozzle board | `F008/noz0_130_G30-noz0_021_000.bin` | GD32F303 | the same |
| motor boards of x, y, z, z1 | `F008/motor/mot0_023_C30-mot2_002_081.bin` | CH32V30x | `motor.resc`, `ch32v30x.repl` |
| extruder's motor board | `F008/mot0_022_C30-mot2_002_081.bin` | CH32V30x | the same |
| belt boards | `F008/belt/bet0_023_C03-bet0_000_001.bin` | CH32V003 | `belt.resc`, `ch32v003.repl` |
| CFS box | `cfs/cfs0_050_G32-cfs0_000_153.bin` | GD32F303 | `cfs.resc`, `cfs.repl` |

Each board is a process of its own, joined to the others by its serial line alone. Where a wire goes from board to board,
both sit in one process: the main and the nozzle board with the strain gauge, and the motor boards whose steps have to move
something. The bootloaders are not there: a board starts directly in its program.

The motor boards find their memory erased. So they run on default settings, where a real board has values from its
calibration.

## The world behind the pins

| Model | File | What it does | Its numbers |
|---|---|---|---|
| strain gauge CS1237 | `CS1237.cs` | force rises with every Z step after the bed meets the nozzle, plus noise | `scenarios/probe_bed.resc`. The stiffness is the median of 478 touches in one printer's logs, noise and offset are assumed |
| the two Z switches | `StepSwitch.cs` | close at a height of their own | `scenarios/probe_bed.resc` |
| head on two belts | `CoreXYPlant.cs` | turns the steps the X and Y motor boards counted into a position, stops at walls, turns the motors' angle sensors | `scenarios/sensorless_walls.resc`: start at X 175 Y 200, walls 2 mm outside the range. Both assumed |
| nozzle wiper | the same | presses on the gauge between X 161 and 169, Y 371 and 377 | the same file. Place from Creality's configuration, force assumed |
| the two Z motors | `ZPlant.cs` | turns their angle sensors | |
| angle sensor MT6826S | `MT6826S.cs` | the motor boards' position sensor | data sheet |
| cutter lever | `CutterLever.cs` | the switch opens, then the blade crosses the filament, then the lever stops, as the head moves left | `scenarios/cutter_lever.resc`: -4.5, -5.5, -7.2 mm |
| nozzle and bed heater | `HeaterThermal.cs` | warm up with the heater's pin, cool towards 25 °C | `thermal_*.repl`: fitted to logs of one printer. The bed ends at 83 °C. The chamber heater has no model |
| accelerometer LIS2DW | `LIS2DW.cs` | samples of a head at rest: nothing resonates | `scenarios/lis2dw_rest.resc` |
| belt tension | `belt.resc` | force follows the slider | `scenarios/belt_21.resc`, `belt_22.resc`, and one pair that is off target |
| memory, humidity sensor, wheel and tag readers in the CFS | `cfs_peripherals.py` | present and at rest, 25 °C, 40 % humidity (the box reports 39), no tag | `scenarios/cfs_healthy.resc` |
| filament in the CFS, the tube and the head | `filament_path.py` | [a page of its own](filament_path.md) | `scenarios/cfs_filament_a.resc`, `.._acd.resc` |
| temperatures without a heater model, supply voltage, motor currents | the scenarios | fixed readings: 25 °C, 24 V, no current | `scenarios/mcu_25c.resc`, `nozzle_mcu_25c.resc`, `motor_*.resc` |
| two switches at the head | the scenarios | filament sensor `PA11`, cutter switch `PB9`. Low means "there" | `K2_BOOT_TOOLHEAD` |

A pin that nothing drives reads low.

**Reading a motor board's timers from outside:** their registers have 16 bits, and the model (`CH32Timer.cs`) answers 16-bit
reads only. In Renode's monitor `ReadDoubleWord` on one of them gives 0 and a warning, whatever the value of the timer. Use
`ReadWord`.

## Changing a number

Copy nothing: edit the scenario file, run, and put it back. For example a bed that lies 0.3 mm lower on one side, or walls
that stand closer. Compare two runs made with the same scenario files, never with different ones.

To change a pin during a run, use `gpio_level.sh` ([options](options.md#files-of-a-run)).

## Adding a sensor

1. **Find the pins and the protocol** in the board's map in [`notes/boards/`](../../notes/boards) and the sensor's data
   sheet.
2. **Write the model.** A Python peripheral is enough when the program only reads a register. When the model has to see a pin
   change, it must be C#: Renode's Python peripherals do not receive edges. `HeaterThermal.cs` is the smallest example with
   an input pin and a value that comes back. For a bus that the program drives by hand on open-drain pins, see how
   `cfs_peripherals.py` watches the port instead.
3. **Attach it** in a `.repl` file of a few lines, as `thermal_mcu.repl` does, and load that from the board's commands in
   `run.sh`, behind an option of its own.
4. **Put its numbers** into a file in `scenarios/`, each with a word on where it comes from.
5. **Test it alone.** `thermal_selftest.py` starts a bare board without a program, drives the pin and compares the answer
   with the formula. Then break the model and see the test fail.
6. **Two runs without the option** must still be equal to two runs from before.

## Adding a board to the bus

1. A `.repl` with the chip's memory and peripherals, a `.resc` that loads the program and opens the serial line through
   `BlockPtyTerminal.cs`. That one hands over whole frames. Renode's own line hands over single bytes, and a board under load
   then takes one frame for two.
2. A line in the `.resc` that logs the moment the program listens, as `receiver polled` does for the motor boards. `run.sh`
   waits for it, since real boards are up long before Klipper asks.
3. In `run.sh`: a call of `machine` with name, script, program and scenario, the board's line mounted into the container, and
   its name added to `ports`, which makes it a member of the bus.
4. A brake: `party_pace` gives the board the same slow motion as the others.
5. With the board idle, `pacer_lag.py` tells its speed.

## Self-tests

`python3 tests/emulator/<name>_selftest.py` tests a tool or a model. Those that start Renode want the PC for themselves and
ask for `K2_SLOT_HELD=1`: `thermal`, `mt6826s`, `qingke`, `iwdg`, `block_pty`, `gd32_exti`, `mcu_scenario`.
