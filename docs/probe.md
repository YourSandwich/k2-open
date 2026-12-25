# Nozzle probe

The K2 Plus measures the bed with the nozzle. A strain gauge in the head feels the pressure when the nozzle touches.
Klipper's `prtouch_v3_wrapper` module uses it as the end switch of Z, to measure the bed mesh, and to wipe the nozzle on the
bed.

**Plastic between nozzle and bed falsifies every measurement.** That is why the printer wipes and measures at 140 °C.

## Error on the screen

[The full list](errors.md#levelling-sensor-in-the-nozzle) has every number of the sensor. In short:

| Number | What happened | What to do |
|---|---|---|
| 2768 | Z homing gave up: no touch, or the probes do not agree | **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while.** Then clean the nozzle and the plate, and home again |
| 2762 | the gauge felt nothing during the wipe | Hands out until the printer is switched off. Then look whether the wiper is in its place. Otherwise the gauge or its cable is broken |
| 2761 | the wire between nozzle board and main board failed its test | Switch the printer off and check the cable to the head |
| 2571, `key763` in the log | the print file could not be read, so its area is not known | Stop the print, slice the file again and upload it. If no button works, the file is damaged: switch the printer off and on |
| 2766 | The nozzle was to be wiped, but an axis is not homed. In a print it follows a homing that failed | **Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a while:** it homes again by itself, even after the screen says paused. The number before it, in `klippy.log`, says why |

## How it works

```
            Klipper: prtouch_v3_wrapper.py
              /                       \
   /dev/ttyS3 |                       | /dev/ttyS2
     nozzle board                  main board
     reads the strain gauge        sends the Z steps, notes the
     (CS1237, PB13 and PB14)       positions around the touch
              \                       /
               +---- one wire -------+   PA15 --> PC7: "pressure, stop now"
```

**One touch.** Klipper waits until nothing moves, arms the gauge and starts the move. At the touch the nozzle board pulls the
wire and the main board stops Z. The axis still runs on a little, so the module fetches the samples of both boards, finds the
moment of contact in the pressure curve, looks up where Z was at that time and corrects the result.

**`G28 Z`** tests the wire, lowers Z until the nozzle touches, corrects Z and loads the mesh `default`. Without a touch over
the whole way it tries again, up to 20 times.

**The mesh** is measured from the centre outwards. For a print only the area of that print is measured.

During a probe the hot end's fan is lowered to `prth_min_fans`, 0.6 in Creality's configuration. While printing, Z is
corrected for the length of the nozzle, which grows with its temperature, by at most 0.2 mm.

## Commands

| Command | What it does |
|---|---|
| `G28 Z`, `PROBE` | homes Z, measures one point |
| `BED_MESH_CALIBRATE` | measures all points. With `GCODE_FILE='<file>'` only the area of that print |
| `NOZZLE_CLEAR` | hot wipe: measures a pad on the bed, then rubs the nozzle on it 0.6 mm deeper |
| `NEXT_HOMEZ_NACCU` | makes the next `G28 Z` a precise one: rounds of three probes, until the result moves by less than 0.006 mm |
| `SAFE_MOVE_Z STA=1 DIS=<mm>` | a Z move that stops when the nozzle touches something |
| `PRES_CHECK RUN=1`, `RUN=0` | does the gauge feel anything? Homing puts them around the wipe |
| `AUTO_APAX` | pressure advance by strain gauge. **Do not use it:** it heats, moves, extrudes and ends in an error, every time |

`BED_MESH_CALIBRATE` and `BED_MESH_PROFILE` come from this module, not from Klipper's own `bed_mesh`.

For other programs: `printer.prtouch_v3` has `g28_nacc`, `pres_state`, `pres_data` and `on_turb`. The web call
`platform_board_state_get` checks for the build plate. **It moves and probes.**

## Change something

Nearly everything is an option of `[prtouch_v3]` in `printer.cfg`:

| You want to change | Option |
|---|---|
| how much pressure counts as a touch | `pres_tri_hold` |
| Z acceleration while the mesh is measured | `prth_tri_zacc` |
| the wipe | `prth_clr_*` |
| fan during a probe | `prth_min_fans` |
| correction by the nozzle's temperature | `prth_tmp_comp`, `enable_not_linear_comp` |
| correction of a mesh of the print's area, with the bed above 80 °C | `bed_mesh_fall_comp_diagonal`, `bed_mesh_fall_comp_axis` |

The source is [`prtouch_v3_wrapper.py`](../klipper/modules/prtouch_v3_wrapper.py): `probe_prepare` and `probe_finish` around
a touch, `get_bst_time` for the moment of contact, `cmd_BED_MESH_CALIBRATE` for the mesh. It moves to the CFS's flush
position and wiper with `BOX_GO_TO_EXTRUDE_POS` and `BOX_NOZZLE_CLEAN`, so it needs `[box]`.

**Watch out:** a mistake here drives the nozzle into the bed. Try a change on the [emulated
printer](../tests/emulator/README.md) first.

## Write your own host

Two boards measure at the same time, and the host puts the two lists together afterwards:

| Board | Commands |
|---|---|
| nozzle | `start_prtouch_pres` arms the gauge with its limits, `read_prtouch_pres` fetches the samples, `stop_prtouch_pres` disarms it |
| main | `start_prtouch_step`, `read_prtouch_step`, `stop_prtouch_step`: the same for the Z positions |

The [protocol notes](../notes/protocol/prtouch_v3_wrapper.md) have each field, the [firmware
notes](../notes/prtouch_mcu_firmware.md) what the boards do with them. Creality has not published these commands with source;
[`firmware/main_and_nozzle/`](../firmware/main_and_nozzle/README.md) has it.

## Bugs in Creality's version

[What goes wrong when the printer homes and measures the bed](../notes/issues/prtouch_v3_wrapper.md), the worst first, with
what you can do about it. The source here does the same on purpose.

## Try it on a PC

This shows what goes to the two boards when a probe is armed, and what Creality's module makes of the touch:

```bash
tests/harness/run.sh tests/harness/drive.py prtouch_v3_wrapper stock tests/klipper/prtouch_v3_wrapper_scenarios.py \
  PRTouchEndstopWrapper.probe_prepare/board PRTouchEndstopWrapper.probe_finish/triggered
```

The numbers behind `start_prtouch_pres` in the first record are the limits from `pres_tri_hold`. `g28_adjz` and `g29_adjz` at
the end of the second are the correction for the way after the touch.

`tests/klipper/prtouch_v3_wrapper_gates.sh py` compares the whole module with Creality's, see
[testing](testing.md#compare-a-module-with-crealitys).
