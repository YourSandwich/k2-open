# Contract: pausing and resuming

You need this page when you replace `master-server` or look for the reason why a pause or a resume does something else than
you expect. Begin with [master-server](../../../../docs/master_server.md).

`master-server` 1.1.8.0. Addresses are functions in stock's binary; a file name is the source file that the binary's
own log lines name. States, phases and stages are explained in [print.md](print.md).

No pause or resume from the screen has been recorded. What follows is read from the code, except where it says *recorded*.

## Pause

Command 6006 (`0xec9e8`), from the screen, the app, the LAN page, or `master-server` itself (last section).
The payload must be a valid `GcodeCmd` message; its text is not used.

It is accepted only if all three hold, otherwise it is dropped with a log line and no answer:

- the state is 1, printing;
- the device status (`+0x24`) is 1, busy;
- the stage (`+0x13a0`) is 100: the preparation has ended. **A print cannot be paused while it prepares.**

Then the state becomes 11 and the method `pause_resume/pause {}` goes out with reply code 1003. In klippy that runs
`PAUSE` (`extras/pause_resume.py`, `_handle_pause_request`). The usage record says "manual" for the origins 15, 17 and
18.

State 2 comes only when klippy reports `print_stats.state` = `paused` (`0x7287c`, `GcodeCmdResAnl.c`). If klippy
never does, the state stays 11.

## Resume

Command 6008 (`0xecbe8`). Same payload rule. It does one of four things, tested in this order:

1. **Phase 3, device status 1, stage not 100**: a preparation step failed and waits. It only sets phase 4, and the
   preparation goes on. klippy gets nothing.
2. **Filament is loading or unloading** (`0xe8540`): dropped with a log line.
3. **Device status 1 and state 2**: state 12, method `pause_resume/resume {}`, reply code 1004. In klippy that runs
   `RESUME`.
4. **Anything else**: dropped with the log line "not currently suspended".

State 1 comes when klippy reports `printing` (`0x7287c`). After a resume (state 12) the spaghetti detection may run one
extra check.

klippy pauses and resumes by itself as well. The state follows in the same way, without a command. *Recorded*: a
CFS retry paused and went on 129.951 s later.

## Loading and unloading block it

"Loading" means progress `+0x1424` is between 1 and 99, "unloading" the same for `+0x1428` (`0xe8540`). While one of
them is, a start and a resume are refused, and a stop waits. A pause is not refused. How the two values move is in
[cfs.md](cfs.md).

## Who pauses without the user

All of these send 6006 with origin 20 and so pass the same three checks:

| who | when | source |
|---|---|---|
| spaghetti detection | third hit in a row, if pausing is switched on | `PastaDetectV2.c` |
| waste detection | second hit in a row; also sends `BOX_MOVE_TO_SAFE_POS` and `M400` | `AiDetectModule.c` |
| empty print detection | CFS filament does not move while the extruder does | `EmptyPrintDetect.c` |
| other camera checks: warping, blobs, a detached model | on a hit, if pausing is switched on | `0xfd9e4`, `0xfdff0`, `0xfe6a0` |
| the nozzle's cooling fan | it stands still while it should turn, fault 109 | `0xf3120`, `0xf37a0` |

## The screen's side

The screen sends field `printCtr` of its control message: 1 stop, 2 pause, 3 resume, 4 go on after a power cut, 5 drop
that print (`0x10a904`; numbers 6010, 6006, 6008, 6500, 6502). The "Retry" button of an error is a different path: see
[cfs.md](cfs.md), "Retry".

## What a replacement must keep

- Pause and resume are answered by the state, not by a message. The screen waits for state 2 or 1.
- Resume has two meanings, and phase 3 comes first. Sending `RESUME` to klippy while a preparation step waits would
  start nothing and leave the preparation hanging.
