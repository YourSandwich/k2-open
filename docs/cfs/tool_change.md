# Tool change, step by step

The file says `T1`, and about three minutes later the print continues in another colour. This is what happens in between when
nothing goes wrong. `Tn_action` in [`box_wrapper.py`](../../klipper/modules/box_wrapper.py) runs the whole change.

The example goes from slot `T1A` to `T1B`, with the values of the K2 Plus.

| # | You see | G-code | To the box |
|---|---|---|---|
| 1 | nothing | | state? |
| 2 | The head stops, pulls back 3 mm, lifts 0.5 mm, part fan off | `M220 S100`, `G0 E-1`, `G0 E-2`, `G0 Z0.5 F600` | |
| 3 | A pause if the nozzle is more than 10 °C off | `M104 S<old>` | |
| 4 | The head goes left and hits the cutter | `G0 Y200 F30000`, `G0 X10`, `SET_LIMITS`, `G0 X-6.50 F30000`, `G0 X-1.00 F9000`, `RESTORE_LIMITS`, `G0 E7`, `G0 E-7` | |
| 5 | It goes to the chute and pushes out 8 mm | `G0 Y345`, `G0 X139`, `G0 Y378`, `G0 X133`, `G0 E8 F300` | |
| 6 | The old strand moves back a little, three times | `G0 E-10` | idle, sensors?, pull until the buffer is empty (4 times) |
| 7 | It leaves the head and runs back into the box | `G0 E-10 F60` | pull until the hub is free |
| 8 | Slot B starts | `M104 S<flush>` | idle, sensors?, stage 0: feed to the hub and into the tube |
| 9 | The new strand runs up the tube | | stage 4: run. Every 2 s stage 5: how far? |
| 10 | It reaches the sensor in the head | `G0 E5 F60` | stage 6: fill the buffer |
| 11 | The extruder takes it, in up to six pushes | `G0 E9 F180` | stage 7: push along 3 mm. Buffer still full? |
| 12 | nothing | | print mode: follow the extruder |
| 13 | The flush: portions of 70 to 100 mm, each with 5 s of fan and three wipes | `M106 P0 S50`, then the moves | wheel reading, before and after each portion |
| 14 | The head leaves the chute and heats to the new material | `G0 Y345`, `G0 X225`, `M104 S<new>` | |
| 15 | The gap closes, the print continues | `G0 Z-0.50 F600`, `G92 E0`, `G90` | |

The frames for each step are in [protocol.md](protocol.md#a-load-and-an-unload).

## Numbers worth knowing

- **Time:** about three minutes with a 370 mm flush, measured over ten changes in one print. More than half of that is the
  flush with its pauses. Many slicers assume less than a minute, so set the real time in the slicer's printer settings.
- **Flush:** at least 160 mm, and at least 370 mm between two kinds of material or two that print more than 10 °C apart.
- **Flush temperature:** the higher of the two print temperatures. When the old material prints as hot as the new one or
  hotter, the first three portions run at the higher of the two **maximum** temperatures.
- **Cut position:** X -6.50 is only the default. Your printer uses the value of its own calibration, usually between -9.5 and
  -5.5.

**A blob at the prime tower on every change:** the module leaves the nozzle under pressure after the flush. If the slicer
retracts before the `T` line, it pushes the same length out again on top of that. Set a short retraction for tool changes.

## When a step fails

The print pauses and the module remembers the step. Retry starts there.

| Failed step | Recorded as | Retry repeats |
|---|---|---|
| 4 | `cut_err` | the whole change |
| 6, 7 | `retrude_err` | unload, load, flush |
| 8 to 11 | `box_extrude_err` | load, flush |
| 13 | `flush_err` | flush |
| any, box busy (`FS2840`) | `state_err` | nothing. [Its own steps](../errors.md#2840) |

Before it gives up on a load, the module tries again by itself: once at the hub, up to three times in the tube, once at the
gear.

With nothing loaded, steps 3 and 4 are skipped. That is the first load of a print. The new slot is written to `tn_data.json`
before the load starts, so that a power cut does not lose it.
