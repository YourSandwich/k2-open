# Contract: the CFS commands and their errors

You need this page when you replace `master-server` or `box_wrapper`, and the CFS has to work as before. Begin with
[master-server](../../../../docs/master_server.md).

What `master-server` 1.1.8.0 sends to klippy for the CFS, and what it does with errors. Addresses are functions in stock's binary; a file name is the source file that the
binary's own log lines name. What the commands do is in `notes/protocol/box_wrapper.md`. Every other gcode text that `master-server` builds is in [gcode.md](gcode.md).

## Commands to klippy

All go out as `gcode/script`. The left column is the message on the controller queue; the screen, the app and the LAN
page send the same ones. The answer carries the message number plus one.

| message | gcode | reply code | handler |
|---|---|---|---|
| 8511 | `BOX_ENABLE_CFS_PRINT ENABLE=0` or `1` | 2032 | `0x5d9e8` |
| 8500 | `BOX_MODIFY_TN <map>`, for example `T1A=T1C`: gcode colour to slot | 2029 | `0x56558` |
| 6116 | load: the step list below | 5001 | `0x59c4c` |
| 6118 | unload: the step list below | 5001 | `0x5a854` |
| 6126 | `BOX_TNN_RETRY_PROCESS` | 2016 | `0x57eb4` |
| 6128 | `BOX_ERROR_CLEAR` | 2017 | `0x58010` |
| 6130 | `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5` | 2018 | `0x58194` |
| 6120 | `BOX_INFO_REFRESH ADDR=<box> NUM=<1, 2, 4 or 8>`, all four slots: `NUM=15` | 2030 | `0x5b2bc` |
| 6110 | `BOX_SET_DRY_MODE`, `BOX_AUTO_SET_DRY_MODE`, `BOX_SET_AUTO_HUMIDITY_MODE`, `BOX_PAUSE_DRY`, `BOX_CONTINUE_DRY` | 2043 | `0x5e228` |
| 6134 | `BOX_MOVE_TO_SAFE_POS` and `M400` | 2037 | `0x5de3c` |
| 8514 | `BOX_SET_PRE_LOADING ACTION=` or `POWER_ON=`, `BOX_ENABLE_AUTO_REFILL ENABLE=` | 2031 | `0xed338` |
| 8509 | a slot edit: two `BOX_MODIFY_TN_DATA` lines, `BOX_UPDATE_SAME_MATERIAL_LIST`, or `FILAMENT_RACK_MODIFY` | 2034 | `0x5df44`, `boxList.cpp` |

At every klippy start it also sends `BOX_SET_PRE_LOADING ACTION=... POWER_ON=...` with `BOX_ENABLE_AUTO_REFILL
ENABLE=...` in one script (`0xf89b8`), and `FILAMENT_RACK_MODIFY` for the spool holder (`0xf9044`, task `getRackInfo`).

During a print it sends no slot change. klippy runs the `T` lines of the gcode file itself.

## Loading and unloading

The steps are not in `master-server`. They are the lines of klippy's macros `BOX_LOAD_MATERIAL` and `BOX_QUIT_MATERIAL`,
read from `configfile` after each connect (`0x26cc8`, `ConfigAnl.c`). For a load, `TNN=<slot>` is added to two of them
(`0x59c4c`): `BOX_LOAD_MATERIAL_EXTRUDE_MATERIAL` and `BOX_LOAD_MATERIAL_MATERIAL_FLUSH`.

1. The list is queued (`0xdb968`, `AppFuncModule.c`) and the asker gets answer 1 at once. Answer 0 means the macro
   was not found.
2. The thread `GcodeMacro` (`0xdbd08`) sends one line, reply code 5001, and waits without a limit.
3. An answer with a `result` object: progress goes up, the next line follows. **klippy answers `{}` as well when a step
   failed without raising an error, so the list goes on after such a failure.**
4. An answer without `result` ends the list.
5. At the end, good or bad, progress is set to 100.

Progress of a load is device state `+0x1424`, of an unload `+0x1428`: 0, then 31, 32 and so on per line, then 100
(`0x59a04`, `0x59b40`). The screen cannot tell a failed load from a good one by it; the error arrives separately.

A new connection to klippy and `BOX_ERROR_CLEAR` stop a running list (`0xdc004`, `0x58010`). A retry does not.

## Errors

1. klippy prints `!! {"code": "key849", "msg": "...", "values": [...]}`. The fault number is the first number in `code`
   plus 2000, here 2849 (`0x70110`). CFS faults are 2831 and up; 2781 to 2830 are the motors.
2. The fault goes through the filter (`0xfa148`, `0x9c258`). CFS faults have no rule there, so each one is shown.
3. It is written into the device state and saved to `fault_code_info.json`; the screen shows it.
4. `master-server` itself starts nothing on a CFS error: no pause, no retry. klippy decides whether the print pauses.

After a motor fault it also asks klippy for `motor_err_detail_data` (`0x70110`).

## Retry

**What the button sends** is decided by the screen from the fault number in the open dialog (display-server 1.1.8.0,
button code at `0x113d60`):

| fault | Retry sends | OK sends |
|---|---|---|
| 2831 to 2931, CFS | 6126, `BOX_TNN_RETRY_PROCESS` | 6128, `BOX_ERROR_CLEAR` |
| 2781 to 2830, motors | 6130, `MOTOR_CLEAR_ERR_WARN_CODE`; for 2784 also a resume | 6130 |
| any other | a resume, and only while the print is paused | nothing |

In every case it first clears the fault in the device state. Not every dialog has a Retry button. Fault 2863 (filament
still at the extruder sensor after a good retraction) offers Retry only while a print runs or is paused, else only OK.
The OK column and the buttons per fault were read in display-server 1.1.7.0.

**What `master-server` does with 6126** (`0x57eb4`): it queues the script and tells the screen "retry started" (6127
with 2). It looks at nothing: not at the print state, not at the fault, not at a running load.

**When the command does not reach klippy** (`PrintControl.c`, `0xa9e0c`, `0xaa37c`):

- 50 requests are waiting already: dropped, log line "send gcode list full space!";
- the connection is down, or breaks before the sender's next turn (100 ms): the whole queue is thrown away.

**What the user sees.** Answer 6127 is 1 when klippy's reply has a `result` object, else 0 (`0x8b8b0`). klippy replies
`{}` whenever the command raised no error, so a retry that failed again or did nothing is reported as a success. A new
error line is the only sign of a failure. *Recorded* on 1.1.7.0: a retry failed again with `key838` after
9 s and was still reported as 1. If klippy returns silently, nothing at all happens on the screen.

## Status from klippy

The object `box` in klippy's status is passed whole to the CFS worker as task `box`, `filament_rack` as task `rack`
(`materialManager.cpp`, `0x182358`). After each one the worker writes all slots to `material_box_info.json` and to the shared
memory `/materail_box_shm`, and sends 8506 to the screen, the app and the LAN page (`0x1825b0`).

`MaterialDetect.c` works out from the two filament sensors, or from the box when CFS printing is on, whether filament is
present. Its answer to "is CFS printing on" (`0x9eb80`) also decides the conflict check before a print
([print.md](print.md)).

## What a replacement should do better

- Tell a failed step from a good one. The reply does not say; the error lines between request and reply do.
- Report a retry as done only when no new error came.
