# `box_wrapper`: options, commands, errors

Klipper's side of the CFS: [`klipper/modules/box_wrapper.py`](../../klipper/modules/box_wrapper.py), loaded as `[box]`. This
page is for changing it or replacing it. What it sends to the box is in [protocol.md](protocol.md).

## Options in `[box]`

Values in brackets are what Creality's `box.cfg` for the K2 Plus sets where it differs from the default. Lengths are in mm,
velocities in mm/min.

| Option | Default | Meaning |
|---|---|---|
| `bus` | - | required, but the name is not used: the module always takes `[serial_485 serial485]` |
| `version` | 0 (1) | frame layout of command `10`. The CFS needs 1 |
| `filament_sensor` | - (`filament_sensor`) | the `[filament_switch_sensor]` in the head |
| `switch_pin` | - (`!nozzle_mcu:PB9`) | the cutter's sensor |
| `pre_cut_pos_x`, `pre_cut_pos_y`, `cut_pos_y` | 0 (10, 200, 200) | where the cut starts |
| `cut_pos_x` | -6.5 | where the cutter is hit. **Also replaces `position_min` of `[stepper_x]`.** The calibration saves its own value |
| `check_cut_pos_x_min`, `check_cut_pos_x_max` | -10, -5 (-9.5, -5.5) | range the calibration accepts |
| `cut_velocity` | 6000 (30000) | |
| `Tn_retrude`, `Tn_retrude_velocity` | -60, 360 (-10, 600) | extruder pull during an unload |
| `Tn_extrude` | 140 | flush length when nothing better is known |
| `Tn_extrude_temp` | 220 | temperature for a material without one in the database |
| `box_first_clean_length`, `box_need_clean_length` | 90, 80 (90, 70) | portions of a flush. Their sum is the smallest flush. **0 for the second one hangs Klipper** |
| `diff_material_type_min_flush_len` | 370 | smallest flush between two kinds of material |
| `flush_multiplier`, `nozzle_volume` | 1, 183 | scale and offset of the flush formula |
| `max_temp_flush_times` | 3 | portions at the maximum temperature, from a hotter to a cooler material |
| `diff_length` | -10 | less movement of the wheel in a flush is `FO2845` |
| `extrude_material_times`, `extrude_material_len_for_extruder` | 6, 9 | pushes when the extruder takes a new strand |
| `extrude_material_len_for_box` | 3 | **do not set it**, any value makes every load fail |
| `max_tube_length` | 3000 | most that is pushed out when a spool has ended |
| `has_extrude_pos` | 0 (1) | only 1 turns on the chute and wipe positions below |
| `extrude_pos_x`, `extrude_pos_y`, `clean_*`, `safe_pos_x`, `safe_pos_y` | (133, 378, ..., 225, 345) | chute, wiper and parking position |

The two flush temperatures and the speed come from `material_database.json`. A slot's material type is one character plus the
five characters of the database id.

## Commands

| Command | Does |
|---|---|
| `T0` to `T15` | change to the slot this tool is mapped to, by default `T1A` to `T4D` in order |
| `T1A` to `T4D` | change to this slot |
| `BOX_MODIFY_TN T1A=T1C` | when the file asks for T1A, take T1C |
| `BOX_ENABLE_AUTO_REFILL ENABLE=1` | continue with an equal spool when one runs out |
| `BOX_ENABLE_CFS_PRINT ENABLE=0` | print without the CFS |
| `BOX_CUT_MATERIAL`, `BOX_RETRUDE_MATERIAL`, `BOX_EXTRUDE_MATERIAL TNN=T1A`, `BOX_MATERIAL_CHANGE_FLUSH` | the steps of a change, one by one |
| `BOX_GO_TO_EXTRUDE_POS`, `BOX_NOZZLE_CLEAN`, `BOX_MOVE_TO_SAFE_POS`, `BOX_MOVE_TO_CUT`, `BOX_BLOW` | moves to the chute, wiper and cutter |
| `BOX_TNN_RETRY_PROCESS`, `BOX_ERROR_CLEAR` | the buttons Retry and OK |
| `BOX_SHOW_ERROR`, `BOX_SHOW_TNN_INNER_DATA` | print the recorded error and the slot table |
| `BOX_GET_FLUSH_LEN SCV=FF0000 TCV=00FF00` | flush length for two colours, without `#` |
| `BOX_GET_BOX_STATE`, `BOX_GET_RFID`, `BOX_GET_BUFFER_STATE`, `BOX_MEASURING_WHEEL ACTION=GET`, all with `ADDR=1` | ask the box |
| `BOX_SET_DRY_MODE ADDR= NUM= MODE= TARGET_TEMP= TOTAL_TIME=` | dryer of the CFS Pro. `MODE=1` starts, `0` stops |
| `M8200 P`, `C`, `R`, `L`, `F`, `O` | the same change as separate lines in a print file, through `CR_BOX_*` |

There are 113 in all. The rest are single bus commands and tests, registered in `MultiColorMeterialBoxWrapper.__init__`.

**`BOX_SEND_DATA` sends any command to the box, motors included, and checks nothing.** A wrong parameter in many of these
commands shuts Klipper down.

The buttons Load and Unload on the screen do not call one command. `master-server` reads the macros `BOX_LOAD_MATERIAL` and
`BOX_QUIT_MATERIAL` from the configuration and sends their lines one at a time.

## Errors and Retry

A failed step does two things: it raises a key for the screen, and it records a name in `box_save.error`. Retry looks only at
the name. The first error stays, later ones are ignored.

| Recorded | Retry runs | OK sends to the box |
|---|---|---|
| `cut_err` | the whole change | nothing |
| `retrude_err` | unload, load, flush | idle |
| `box_extrude_err`, `filament_err` | load, flush | idle |
| `flush_err` | flush | nothing |
| `empty_print` (`FB2846`, `FB2847`) | idle, print mode, heat, then resume | idle, print mode |
| `print_end_err` | `END_PRINT` | idle |
| `macro_*`, `cr_break_*` | the failed command again | idle, nothing after a cut or flush |
| `state_err` (`FS2840`) | nothing | idle |

If no error is left after a Retry, it sends `RESUME`. **OK clears the error but not the interrupted change.** If you resume
after it, `RESUME` looks at the sensor in the head. Without filament there it unloads, loads and flushes the slot that was
asked for, as Retry does. With filament there it leaves the change out: after `cut_err` the print goes on in the old colour,
after `retrude_err` and `box_extrude_err` the box is idle and feeds nothing.

Raising a key also moves the printer, except for the ones that are only a message. It lowers Z by the lift that was not taken
back, drives to the parking position, restores the speed, and pauses a running print. This happens for errors from the
background too, for example a bad answer to the regular state request.

## Files on the printer

All in `/mnt/UDISK/creality/userdata/box/`.

| File | Content |
|---|---|
| `tn_data.json` | materials and colours of the slots, tool mapping, last loaded slot |
| `material_database.json` | temperatures and speeds per material. The module only reads it, Creality's cloud can replace it |
| `box_heater.json` | dryer settings |

`tn_data.json` is written in place without a temporary file, so a power cut at the wrong moment loses the slot data.

## For other programs

- **Status** `printer.box`: `state` (`connect`, `disconnect`, `None`), `enable`, `auto_refill`, `map`, `same_material`, and
  `T1` to `T4` with four values each for `vender`, `color_value`, `material_type`, `remain_len`, plus `temperature`,
  `dry_and_humidity`, `mode`, `version`, `sn`. `T` commands do nothing until `state` is `connect`.
- **Webhooks** `filament_conflict_check` and `filament_state_get`, asked by `master-server` before a print.
- **Events in** `box:handle_motor_extruder_error` from the motor module: the extruder's motor has stopped.
- **Klipper itself** reads this module in `stepper.py`, `homing.py`, `gcode_move.py`, `virtual_sdcard.py` and
  `filament_switch_sensor.py`, by its attribute names. Keep them when you replace it.

## What runs in the background

| What | When | Moves |
|---|---|---|
| state request | one address per second, so each box about every four seconds. Five without an answer mean `FS2831` | with an error answer |
| filament sensor in the head | during a load, on filament | extrudes 5 mm |
| refill | a spool ran out | a whole change |
| tag check | 8 s after a tag was read | parks and pauses if the tag is [used up](protocol.md#state) |

None of these holds Klipper's G-code lock, so they can mix with commands from the console or the screen.

The temperature wait before a cut, load or flush has no time limit.

## Tests

```bash
tests/klipper/box_wrapper_gates.sh py
```

compares the whole module with Creality's: 1,626 recorded calls and two starts of a complete Klipper. It needs the files from
[building](../building.md). The notes behind this page, with a source for each statement, are in
[`notes/protocol/box_wrapper.md`](../../notes/protocol/box_wrapper.md).
