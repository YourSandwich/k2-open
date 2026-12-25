# `master-server`, the program between the screen and Klipper

You need this page when you replace `master-server`, the screen's program or a Klipper module that they ask. Begin with
[master-server](../../docs/master_server.md).

How Creality's `master-server` uses Klipper: when it connects, what it asks, how a print starts and ends, and what it does by
itself when something fails. It is for anyone who replaces a Klipper module, the screen software, or `master-server` itself.

This is the overview. If you write a replacement, the exact messages, checks and files are in five pages beside it, and a sixth lists the program's source files:

| Page | Holds |
|---|---|
| `notes/protocol/master_server/contracts/sockets.md` | the connection to Klipper, the queues and shared memory to the screen |
| `notes/protocol/master_server/contracts/print.md` | starting, preparing, ending and stopping a print |
| `notes/protocol/master_server/contracts/pause_resume.md` | pause and resume, and who pauses without the user |
| `notes/protocol/master_server/contracts/cfs.md` | loading, unloading, slots, errors and the Retry button |
| `notes/protocol/master_server/contracts/files.md` | every file it reads and writes, and who shares it |
| `notes/protocol/master_server/INVENTORY.md` | its source files, what each does, how much of it is rewritten |

Those pages were read in `1.1.8.0`. The map of all of Creality's services, their queues, shared memory and files is `notes/userland.md`.

**How this page is known.** From the program of stock `1.1.7.0` by disassembly, and from logs of three prints on one printer.
The program changed in `1.1.8.0`, of which only parts were compared, and again in `1.1.8.2`, which was not read. *Inference* marks what follows without being shown.
"Read, not seen" marks a sequence that no log holds.

## Connection

- One connection to Klipper's API socket `/tmp/klippy_uds`, bound to its own `/tmp/klippy_client`. The protocol is
  Klipper's: JSON objects, each ended by the byte `0x03`.
- After connecting it sends `shakehands`, a method Creality added to Klipper, until the answer says `ready`. Then it
  sends one batch: `info` (it calls itself `c440x`), `list_endpoints`, `objects/list`, `gcode/subscribe_output`,
  `get_mesh`, seven `register_remote_method`, and a few G-code lines.
- It subscribes to **every** object Klipper lists except names with `menu`, with all fields. A module that adds a large
  or fast-changing status field makes both sides work for it.
- It registers seven remote methods, such as `shutdown_machine` and `pause_job_queue`, and ignores all of them when they
  are called.

## Requests

- Everything goes through one list. A thread sends **one request every 100 ms**, first in, first out. A burst of ten
  commands takes a second to leave.
- At 50 waiting requests a new one is dropped, with a line in the log.
- The id is the time of day in microseconds, modulo 1000 s. A reply is matched by it.
- **10 s without a single byte from Klipper closes the connection.** It then reconnects once per second and forgets
  every waiting request. Klipper's status updates normally keep the connection alive, so a Klipper that is blocked for
  10 s loses its client.
- An error reply about `G28` (Klipper keys 21 and 22) is tried once more.
- Steps of a print start wait for their reply **without a time limit**.

## What it reads

About 30 objects of the status, by exact name. A missing field keeps its old value, silently. The parser takes
`print_stats.state` from `standby`, `printing`, `paused`, `complete`, `cancelled` and `error`, and `webhooks.state` from
`startup`, `ready`, `error` and `shutdown`. It ignores any other word. The status keys it reads from Creality's modules
are listed with each module in `notes/protocol/`.

Every G-code output line is read too. A line that starts with `!!`, `##` or `//` and holds a JSON object with a `code`
becomes a message on the screen: `key845` arrives there as 2845. `docs/errors.md` lists the keys.

## A print from the screen

What one PETG print from a CFS slot sent, in order. All of it is `gcode/script` unless it says otherwise. The first four
minutes prepare the printer; the print file starts with the last line.

| Step | Sent |
|---|---|
| CFS on | `BOX_ENABLE_CFS_PRINT ENABLE=1` |
| which slot serves which tool | `BOX_MODIFY_TN T1A=T1C`, one pair per filament |
| conflict check | method `filament_conflict_check` |
| clean start | `WAIT_TEMP_END`, `M220 S100 SAVE1`, `M221 S100 SAVE1`, method `pause_resume/cancel_continue_print`, `M106 S0` |
| look for things on the plate (camera) | `G28 X Y`, `ZDOWN`, `SET_POSITION Z=360`, `BOX_MOVE_TO_SAFE_POS`, `SAFE_MOVE_Z STA=1 DIS=-340 SPD=6 RDO=2`, `SET_POSITION Z=20` |
| heat | `SET_CHAMBER_FAN`, `M104 S140`, `M140 S75`, `PRINT_TEMP_SET EXTRUDER_TEMP=250 BED_TEMP=75` |
| Z and nozzle | `G28 Z`, `NOZZLE_CLEAR`, `PRINT_TEMP_SET ... WAIT_TEMP=1`, `NEXT_HOMEZ_NACCU`, `G28 Z` |
| mesh of the printed area | `BED_MESH_CALIBRATE GCODE_FILE='<file>'`, `CXSAVE_CONFIG` |
| flow | `SET_PRESSURE_ADVANCE ADVANCE=0.050`, `M221 S100`, `SET_PRESSURE_ADVANCE SMOOTH_TIME=0.04` |
| go | `PRINT_PREPARED`, `SDCARD_PRINT_FILE FILENAME='<file>'` |

- While the file prints it sends nothing.
- Only three kinds of step are checked: the second `G28 Z`, the bed mesh and the camera checks. An error there pauses the start
  and waits for the user: resume continues, stop cancels. Errors of every other step are ignored.
- A start from Fluidd skips the preparation (read, not seen).
- At the end it sends `M220 S100 SAVE1`, `M221 S100 SAVE1` and `BOX_ENABLE_CFS_PRINT ENABLE=1`.

## Pause, resume, stop, power loss

Read, not seen, except where a line says so.

- **Pause** and **resume** call `pause_resume/pause` and `pause_resume/resume`. A pause that the CFS module makes
  during a retry comes from Klipper alone and reaches the screen through `print_stats` (seen).
- **Stop** calls `fast/response`, waits for a running filament load to end, forgets every waiting request, and then calls
  either `fast/stop`, or `pause_resume/cancel` and `breakheater`. The wait has no time limit.
- **Power loss**: at the next start it asks the user and prints on with
  `SDCARD_PRINT_FILE FILENAME="<file>" ISCONTINUEPRINT=True`. Every normal start sends
  `pause_resume/cancel_continue_print`, which deletes the saved state.

## What it does by itself

- **It writes board firmware after a connection error.** When Klipper reports that the main or nozzle board cannot be
  reached (keys 343 and 344), or key 93 within a minute after the start, `master-server` stops Klipper, cuts the boards'
  power, runs stock's updater with a forced write for that board and starts Klipper again. Nobody is asked, and a
  running print is lost. Read in the program. Keep this in mind before you start Klipper with a board that is not
  connected.
- **It restarts itself** by leaving when it uses more than 150 MB of memory, also during a print.
- **At the end of a system update** it empties `printer_data/config` except for `printer.cfg`. Copy your own files away
  first.

## If you replace it

- Answer `shakehands`, or keep Klipper's `webhooks.py` as Creality ships it.
- The screen talks to `master-server`, not to Klipper. Without it the screen shows nothing
  (`notes/userland.md`, "The architecture in one paragraph").
- A rewritten module must keep the names and the types of its status fields, because `master-server` reads them by exact
  name and says nothing when one is missing.

Defects are in `notes/issues/master_server.md`.
