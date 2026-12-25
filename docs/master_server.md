# master-server

`master-server` is Creality's program between Klipper and everything a person touches: the screen, the phone app and the page
in the local network. It prepares and starts prints, passes on pause, resume and stop, shows errors, and keeps the list of
spools.

Fluidd and Moonraker do not need it. They have their own connection to Klipper. A print started in Fluidd skips the four
minutes of preparation that a print from the screen has.

## Where it sits

```
 screen: display-server --+
 app:    app-server ------+-- message queues --> master-server --> /tmp/klippy_uds --> Klipper
 LAN:    web-server ------+        ^                   |
                                   +-- shared memory --+   state of the printer, slots, print objects
```

`/etc/init.d/app` starts it as one of the last services, and `Monitor` starts it again when it ends. Its source is in
[`programs/master_server/`](../programs/master_server/README.md).

## A print from the screen

```
 0 idle -- start accepted --> 10 -- file ready --> 1 preparing, then printing <--> 2 paused
   ^                                                 |      \                         |
   |                                                 |       +------------------------+-- stop --> 13 --> 5 stopped
   +---- 3 finished <--- Klipper says "complete" ----+
   +---- 4 failed   <--- Klipper says "error" -------+
```

It prepares in this order: camera checks, heat to 140 °C, home Z, wipe, wait for the bed, home Z precisely, mesh of the
printed area, pressure advance, then `SDCARD_PRINT_FILE`.

- A print cannot be paused while it prepares.
- If a camera check, the precise homing or the mesh fails, the preparation pauses. After the last two, Resume heats and homes
  once more and continues from there. Errors of the other steps are ignored, also of the first homing: the printer heats and
  homes again by itself.
- On an error of the CFS, Klipper pauses the print by itself. **Retry** on the screen sends `BOX_TNN_RETRY_PROCESS`.

## What it says

| To or from | Name | Meaning |
|---|---|---|
| to Klipper | `gcode/script` | nearly everything: heating, homing, `BOX_...` commands |
| to Klipper | `pause_resume/pause`, `/resume`, `/cancel` | the buttons |
| to Klipper | `filament_conflict_check` | before each print: is the filament at the head the one you chose? |
| to Klipper | `objects/subscribe` | every status object, all fields |
| from Klipper | a line `!! {"code": "key865", ..}` | becomes 2865 on the screen: the key plus 2000 |
| from Klipper | `print_stats.state` | the only way it learns that a print runs, pauses or ends |
| from the screen | message 336 with the field `print`, `printCtr` or `retryMaterialBox` | start; stop, pause, resume; Retry |
| to the screen | `/device_state_shm`, `/materail_box_shm` and two more | the whole state in shared memory. The spelling is Creality's. [Every field with its unit](../programs/master_server/include/ShareState.h) |
| files | `material_box_info.json`, `fault_code_info.json` and others | in `/mnt/UDISK/creality/userdata/` |

One request leaves every 100 ms, in the order they came. 50 may wait, the next one is dropped. After 10 s without a byte from
Klipper it closes the connection and forgets all of them.

Errors of its own have numbers without a key, for example 121 and 122 for a filament conflict.

## Change something, or replace it

- **A changed Klipper module** has to keep its status fields. `master-server` reads about 30 status objects by exact name,
  and if one is missing the screen shows nothing and says nothing.
- **A new screen** can use the queues above, with the message formats in the notes. Or it leaves `master-server` out and
  talks to Moonraker, see [touch screen](touch_screen.md).
- **Another Linux** does not need it to print. [`linux/`](../linux/README.md) leaves it out unless you ask for it.

| Notes | Content |
|---|---|
| [overview](../notes/protocol/master_server.md) | the threads, and every command of a recorded start |
| [sockets](../notes/protocol/master_server/contracts/sockets.md), [files](../notes/protocol/master_server/contracts/files.md) | every message, every file |
| [print](../notes/protocol/master_server/contracts/print.md), [pause and resume](../notes/protocol/master_server/contracts/pause_resume.md), [CFS](../notes/protocol/master_server/contracts/cfs.md) | what happens step by step |
| [userland](../notes/userland.md) | all services and the order they start in |

## Bugs in Creality's version

[What goes wrong with print control](../notes/issues/master_server.md), the worst first, with what you can do about it. The
source here does the same on purpose. That the printer writes a board again without asking is explained in
[updates](updates.md).

## Try it on a PC

The messages between it and the screen, with their fields, can be read from Creality's own program:

```bash
python3 tools/decompile/pbc_schema.py ~/k2-firmware/1.1.8.0/rootfs/usr/bin/master-server \
  | sed -n '/^message DisControlPrint/,/^}/p'
```

`DisControlPrint` is message 336. Each field is one button of the screen.
