# Contract: starting and ending a print

You need this page when you replace `master-server` or want to know step by step what happens before the first layer. Begin
with [master-server](../../../../docs/master_server.md).

What `master-server` 1.1.8.0 does between "print this file" and "done". Addresses are functions in stock's binary; a file name is the source file that
the binary's own log lines name. *Recorded* is a print started from the screen, with stock `1.1.7.0`. How requests travel: [sockets.md](sockets.md).

## Words

- **State** (device state `+0x2c`), set by `0xf23bc`: 0 idle, 1 printing, 2 paused, 3 finished, 4 failed, 5 stopped,
  6 downloading, 10 start accepted, 11 pausing, 12 resuming, 13 stopping, 30 first-layer check.
- **Mode**, set by `0xf2330`: 0 idle, 1 print. A thread looks every 10 ms (`0x9f558`); on a change it runs the old
  mode's exit, then the new mode's enter (`0x9f498`).
- **Phase** (`0xe5e24` sets, `0xe5f84` reads): 0 none, 1 preparing, 2 handed to klippy, 3 waiting for the user, 4 the
  user said go on.
- **Stage** (device state `+0x13a0`), set by `0x3ff04`: the preparation step the screen shows; 100 means the preparation
  thread has ended (`0x943f8`, its last lines).

## Starting

1. The command arrives on the controller queue (`0xedbc4`): 6000 `0xebd5c` from the screen, 6002 `0xec030` from the app
   or the LAN page, 6004 `0xec798` for a print that Fluidd has already started. The payload is `MutableTypeData`;
   `bytes_v` is the file's full path.
2. For 6000, `int_v` asks for a self-test (`0xebd5c`). For 6002 the saved setting decides (`0xec030`), and answer 6003
   goes back to the asker, but only when the checks below passed.
3. **The checks, in this order** (`0xe8620`). The first that fails ends the start with a log line and no answer:
   - device status (`+0x24`) is not 0: the printer is busy;
   - the mode is not 0: a print runs;
   - the path is 4096 bytes or longer: also fault 102;
   - filament is loading or unloading (`0xe8540`);
   - klippy reports a filament conflict: see step 4.
4. The conflict check (`0xe82ec`) sends `filament_conflict_check {"printing_method": "cfs"}`, or `"rack"` when CFS
   printing is off. It waits for the answer without a limit. `result.conflict` true raises fault 122 for CFS, 121 for
   the rack, and sends the printer back to rack printing (command 8511 with 0, `0xe8620`).
5. State becomes 10. The start time and the way it was started are stored: 1 screen, 3 app, 5 LAN page, 7 Fluidd; after
   a power cut 2, 4, 6 (`0xebd5c`, `0xec030`, `0xe998c`). A Fluidd start skips the conflict check and this state.
6. The file is made ready (`0xe8950`): wait while a 3MF is unpacked, copy it from a USB stick to the internal folder,
   `sync`, delete the old camera pictures, read the gcode's metadata, write the history record. A missing file or a
   failed copy returns 0, and the state becomes 4. A failed copy also raises fault 100.
7. Mode 1 starts the print mode (`0x99728`, `AppModeSdPrint.c`): phase 0, stage 0, and the preparation thread
   `0x943f8`.

## The preparation

Every request is a `gcode/script` with reply code 5002 (`0x90454`, `AppModeSdPrint.c`). The thread waits
for each answer without a limit (`0x902bc`), then looks whether the user stopped the print. Order in
`0x943f8`, for a K2 Plus with `prtouch_v3`:

1. A Fluidd start sets phase 2 and ends here: klippy prints already. Otherwise state 1 and `WAIT_TEMP_END`.
2. A Z offset the user changed is written to the probe's setting (`Z_OFFSET_APPLY_PROBE`), then `M220 S100 SAVE1`,
   `M221 S100 SAVE1` (`0x90544`) and the method `pause_resume/cancel_continue_print`, which throws away a saved
   power-cut print. Phase 1. `M106 S0`.
3. If all axes are homed: `G1 Z10 F300` when the Z in the saved file (`0x3bcc4`, not klippy's position) is 10 mm or less,
   then `BOX_NOZZLE_CLEAN`.
4. If the camera is there and the main switch of the AI checks is on: dirty camera, objects or a missing plate on the
   bed. These home X and Y and move Z. The models 1014 and 1015 then ask the strain gauge whether the plate is there.
5. `SET_CHAMBER_FAN`, `M104 S140`, `M140 S<n>`. The next part comes only if the setting for the bed wait is on and the
   model covers enough of the bed (`0x93b74`, klippy's `prtouch_v3`, `need_steady_regional`):
   - with the self-test and klippy's `elevated_chamber_temp` both on, `G28 Z`, then the chamber is heated and the bed
     stands low for the time in klippy's `PRINTER_PARAM`;
   - otherwise `M141 S<n>` and, if a waiting time applies (`0xfb6ec`), `WAIT_BED_STABLE_POS BED_TEMP=<n>`, the wait, and
     `WAIT_BED_STABLE_END`.
6. `PRINT_TEMP_SET EXTRUDER_TEMP=<n> BED_TEMP=<n>`, `G28 Z`, `NOZZLE_CLEAR`, `PRINT_TEMP_SET ... WAIT_TEMP=1`,
   `NEXT_HOMEZ_NACCU`, `G28 Z`.
7. Bed mesh if it is due (`0x93d9c`): `BED_MESH_CALIBRATE`, with `GCODE_FILE='<name>'` when only the model's area is
   needed; then `CXSAVE_CONFIG`.
8. Flow calibration if switched on; `SET_PRESSURE_ADVANCE ADVANCE=<n>`, `M221 S<n>`.
9. `PRINT_PREPARED`. For a file without a colour map that still needs a slot, the `T` command of the slot the user chose
   (`0x906d0`). Then `SDCARD_PRINT_FILE FILENAME='<name>'` with reply code 1002. That one is not waited for.
   Phase 2.

**When a step fails.** Only these are looked at: the second `G28 Z`, the bed mesh, what the camera and the strain gauge
find, and the `T` command of step 9. Errors of every other step are ignored, also of the first `G28 Z`.

- A failed `G28 Z` or mesh, a dirty camera, an object or a missing plate: phase 3, state 2, and the thread waits. Resume
  sets phase 4 ([pause_resume.md](pause_resume.md)); state 1 and phase 1 follow. After a failed `G28 Z` or mesh the
  thread starts again **at step 6**, so it heats and homes once more. After a finding it goes on with the next check.
- Homing X and Y for the camera or the `T` command fails: the start is given up, state 4, mode 0.
- The strain gauge's question itself ends with an error: the thread ends and leaves state 1 and phase 1 as they are.

## Starting again after a power cut

Command 6500 (`0xe998c`) takes the saved file name and skips the conflict check. CFS printing is set as in klippy's
`tn_data.json`, key `enable` (`0xe9758`). The preparation checks that the CFS slots still match (`0x900d4`). If they
do not, or no CFS answers (that also raises fault 126), it waits for the user in phase 3. Then it sends
`SDCARD_PRINT_FILE FILENAME="<name>" ISCONTINUEPRINT=True` and nothing else (`0x943f8`). Command 6502 (`0xea01c`) drops the saved print
with `pause_resume/cancel_continue_print`.

## Ending

klippy ends a print; `master-server` follows `print_stats.state` (`0x7287c`, `GcodeCmdResAnl.c`):

| klippy says | state | mode | also |
|---|---|---|---|
| `complete` | 3 | 0 | progress 100 %, message 5008 to the screen |
| `error` | 4 | 0 | command 6024: `TURN_OFF_HEATERS` |
| `cancelled` | 5 | 0 | |
| `printing` | 1 | kept | |
| `paused` | 2 | kept | |
| `standby` | kept | kept | |

Leaving the print mode (`0x99bd0`): the preparation thread is cancelled and joined, a running
stop is waited for, then `M220 S100 SAVE1` and `M221 S100 SAVE1`. If the file had **not** been handed over (phase not 2)
and klippy is ready, it sends `TURN_OFF_HEATERS`, then `END_PRINT` with `M400`. `M84` follows only after a motor error.
The history record is completed last. *Recorded*: state 0 came 4.542 s after state 3.

## Stopping

Command 6010 (`0xece48`). In idle mode it sends `SDCARD_RESET_FILE` and sets state 0. Otherwise state 13 and a stop
thread (`0x998cc`). A second stop while one runs is ignored (`0x99b1c`). The thread:

1. sets the stop flag, sends the method `fast/response`, waits for the answer;
2. waits until the stage is 100 and no filament is loading or unloading, both without a limit;
3. throws away every request still queued;
4. if klippy is printing or paused: `pause_resume/cancel`, waits at most 180 s, then `breakheater`. Otherwise
   `fast/stop`, then state 5 and mode 0.

## What a replacement must not copy blindly

- Waits without a limit: every preparation step, the conflict check, both waits of the stop thread. The conflict check
  runs on the thread that takes all commands, so a lost answer blocks the screen for good.
- Lengths taken on trust: check the length of every answer and every text before copying it.
