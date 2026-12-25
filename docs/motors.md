# Motors

The motors of X, Y, both Z spindles and the extruder are closed-loop. Each has a board that counts Klipper's step pulses,
watches the real position of the shaft and corrects it. Klipper's `motor_control_wrapper` module gives these boards their
addresses at start, compares their settings with the configuration, stops the printer when one reports a fault, and
calibrates the filament cutter.

The boards' own firmware has [its own page](../firmware/motor/README.md).

## Error on the screen

[The full list](errors.md#motors) has each number with what to do. In short:

| Number | What it is about | What the printer does |
|---|---|---|
| 2784, 2789 | a motor met too much resistance, or was knocked out of its place | X, Y, Z: all motors and heaters off, print cancelled. Extruder: its motor off, print paused, bed stays hot |
| 2781, 2786, 2788 | the board lost control of its motor, or got wrong steps | the same |
| 2796, 2797 | a warning: supply voltage, temperature | only the message. The extruder first pushes 70 mm of filament through, hot. The print pauses when that does not help |
| the others from 2782 to 2795 | known to Klipper, but the boards of `1.1.8.0` never report them | |
| 2798 | at start not every board answered. The message lists the missing ones | Klipper stops |
| 2799 to 2802 | at start a pin or a board did not do what it was told | see the list |
| 2854, 2855, 2866 | cutter calibration | the calibration stops |

Two things help to read a message:

- **The names of the Z motors are wrong in it.** `z1` means motor z, `z2` means motor z1.
- **2784 on `e`** is usually filament that is stuck in the head or still held by the CFS. See
  [CFS](cfs/README.md#error-on-the-screen).

If no board answers at all, 2798 comes after about 200 s, because every setting is still tried against its time limit first.

## How it works

```
 Klipper ---- step, dir --------------------------> motor boards x, y, z, z1
    ^  \----- RS485, addresses 81 to 84 -------------->   settings, fault codes
    +-------- one stall line per motor <---------------   "something is wrong, ask me"

 Klipper ---- nozzle board, passed through --------> extruder's motor board, address 81 on its own line
```

**At start** Klipper holds the step and dir lines of the four axis motors at a different level for each and sends "take your
address" on the [RS485 bus](rs485.md). Each board reads its number from those two pins. After up to four rounds it compares
the settings of every board with the configuration and corrects them. Then `motor_ready` is set, and homing and printing are
allowed.

**While printing** nothing is asked. When a board has a fault it pulls its stall line, and Klipper asks it for the fault
code. A new fault on x, y, z or z1 switches the motors off and cancels the print. One on the extruder pauses it.

**While homing** X and Y drive against the frame, and the stall line is the end switch. `MOTOR_STALL_MODE DATA=1` tells the
boards, `DATA=2` ends it. [Homing without switches](../notes/sensorless_homing.md) has every step.

**The extruder** may help itself once per fault, if no filament change is running: 2 mm up, to the flush position, 30 s at
the highest temperature of the material, 70 mm out, wipe, back.

**The cutter calibration** drives the head against the cutter until the motor stalls, and saves the position as `cut_pos_x`
in `[box]`.

Every request to a motor is sent once, without repeats. One enable line, `PA9`, switches x, y, z and z1 together.

## Commands

There are 23. These are the ones Creality's configuration and screen use:

| Command | What it does |
|---|---|
| `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5` | clears the faults, on the boards and in Klipper. The screen's button for motor faults sends it |
| `CALIBRATE_CUT_POS` | macro: finds the cutter with `MOTOR_CHECK_CUT_POS` and saves it. **Moves the head against the cutter** |
| `MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11` | asks every motor for faults |
| `MOTOR_STALL_MODE DATA=1`, `DATA=2` | before and after homing |
| `MOTOR_SYS_PARAM`, `MOTOR_GET`, `MOTOR_VERSION` | reads or writes a setting, reads a live value, reads the version |

**Leave the others alone.** Some calibrate a board, write its flash or restart it, which Creality's configuration and
services never do. `MOTOR_EXTRUDER_RETRY_PROCESS` moves, heats and extrudes 70 mm whatever the printer is doing.

For other programs: `printer.motor_control` has `motor_ready`, `is_homing`, `cut` with the cutter's position, and `dev_uuid`
with the hardware numbers of the boards. The web calls `motor_err_detail_data`, `motor_cut_detail_data`, `motor_dev_uuid` and
`motor_param_modifi_data` give details to `master-server`. `force_stop` cuts the enable line at once, also during a print. No
program of Creality's calls it.

## Change something

| You want to change | Where |
|---|---|
| tuning of a control loop | the `x_controller_...` lines in `motor_control.cfg`, one set per motor. [All 77 settings](../notes/protocol/motor_parameters.md) |
| what happens on a fault | `check_protection_code` in [`motor_control_wrapper.py`](../klipper/modules/motor_control_wrapper.py) |
| the start | `set_motor_pin` |
| the cutter calibration | `motor_check_cut_pos`, limits `check_cut_pos_x_min` and `_max` |
| homing | `sensorless.cfg` |

- `[box]` has to come before `[motor_control]` in `printer.cfg`, because the frames to the axis motors go out through the CFS
  module.
- Do not write a setting while something moves. Steps that arrive in that moment are lost, 0.0125 mm each.
- Take no `motor_control.cfg` from people you do not know. Its values are run as Python code when Klipper starts.

## Write your own host

The boards follow step pulses without any of this. What you need is the address broadcast, the stall lines and the fault
query:

| Bytes on the bus | Meaning |
|---|---|
| `0E 01` to `FF` | take your address from the two pins |
| `0C 0B` | which fault? 32 fault bits, then the warning bits |
| `0C 05` | forget the faults |
| `06 02 <id>`, `06 01 <id> <value>` | read or write a setting |

The board's page has [all commands](../firmware/motor/README.md#commands), the [protocol
notes](../notes/protocol/motor_control_wrapper.md) every detail of Klipper's side.

## Bugs in Creality's version

[What goes wrong with the motors](../notes/issues/motor_control_wrapper.md), the worst first, with what you can do about it.
The source here does the same on purpose.

## Try it on a PC

This shows what Klipper does when motor X reports a new fault, and then the extruder during a print, with Creality's own
module:

```bash
tests/harness/run.sh tests/harness/drive.py motor_control_wrapper stock tests/klipper/motor_control_wrapper_scenarios.py \
  Motor_Control.check_protection_code/x_new_error_idle Motor_Control.check_protection_code/e_new_error_printing
```

`tests/klipper/motor_control_wrapper_gates.sh py` compares the whole module with Creality's, see
[testing](testing.md#compare-a-module-with-crealitys).
