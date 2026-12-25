# How the printer works

One page for each part. Everything is about firmware `1.1.8.0`; what differs in `1.1.8.2` is said where it matters.

## If something went wrong

- [Errors on the screen](errors.md): search for the number or the sentence
- [CFS: errors, Retry, wrong temperatures](cfs/README.md)
- [What goes wrong with a K2 Plus, and what you can do](../notes/issues/README.md)
- `python3 tools/explain_log.py klippy.log` explains every error in a log

## The machine

```
    browser          phone app    your network      screen
       |                 |             |               |
  Fluidd, port 4408  app-server   web-server     display-server
       |                 |             |               |     message queues, shared memory
   Moonraker             +------ master-server --------+     starts prints, shows errors
        \                             /
         +---- /tmp/klippy_uds -----+
                      |
                   Klipper            Linux computer: Allwinner T113, two cores, 512 MB
     CFS | motors | probe | spool holder | planner
          |                |                 |
     /dev/ttyS2       /dev/ttyS3        /dev/ttyS5
     230400 baud      230400 baud       RS485, 230400 baud, one pair of wires for all
          |                |                 |
     main board       nozzle board       +---+--------+----------+-------------+
     steps for        nozzle heater,     | CFS boxes  | belt x,y | spool holder|
     x, y, z, z1,     strain gauge,      | 01-04      | 21, 22   | 11          |
     bed, fans        filament sensor    +------------+----------+-------------+
          |                |             |
          | step, dir      | serial      | settings, faults
          v                v             |
     motor boards     extruder's motor   |
     x, y, z, z1  <----------------------+  81-84
```

- **Klipper** plans every move and gives every order. It is Creality's own version, with six modules and a C library that
  came without source.
- **The motors** have a board each that counts steps, watches the shaft and reports a fault.
- **The CFS** feeds by itself. Klipper says "load slot B, stage 4", the box runs its motors and answers.
- **`master-server`** stands between the screen and Klipper. It prepares a print and shows the errors.

## From power on to the first layer

1. Linux starts and asks every board for its firmware version. A board with another version is flashed now
   ([updates](updates.md)).
2. Klipper starts and connects to the main and the nozzle board, then Moonraker and Creality's servers start.
3. The motor boards get their addresses, and Klipper compares their settings. If one does not answer, Klipper stops with
   `key798` ([motors](motors.md)).
4. Klipper searches the bus for CFS boxes and asks one address a second for its state, so each box about every four seconds
   ([CFS](cfs/README.md)).
5. You press print. `master-server` assigns the slots and asks Klipper whether the filament in the head fits
   ([master-server](master_server.md)).
6. The nozzle heats to 140 °C and the bed to its temperature. X and Y home against the frame, Z by pressing the nozzle on the
   bed. The nozzle is wiped, Z homes again, and the area of the print is measured ([nozzle probe](probe.md)).
7. `START_PRINT` heats to the printing temperatures, and the first `T` command loads the filament ([tool
   change](cfs/tool_change.md)).

## The parts

| Page | About |
|---|---|
| [CFS](cfs/README.md) | loading, unloading, errors, the [protocol](cfs/protocol.md), its [bugs](../notes/issues/box_wrapper.md) |
| [Tool change](cfs/tool_change.md) | one change, step by step |
| [CFS Pro](cfs/cfs_pro.md) | the box that also dries: temperatures, times, when it switches its heaters off |
| [Flush volume](flush_volume.md) | how much filament goes into the chute between two colours |
| [Spool holder](spool_holder.md) | the spool at the back and its tag reader |
| [Motors](motors.md) | the closed-loop motors, their faults, the cutter calibration |
| [Nozzle probe](probe.md) | Z homing, bed mesh, wiping the nozzle |
| [Move planner](move_planner.md) | speeds, corners, following the bed |
| [RS485 bus](rs485.md) | frames, addresses, timing |
| [master-server](master_server.md) | between the screen and Klipper |
| [Updates](updates.md) | how the system and the boards are updated, and what can break |
| [Hardware](hardware.md), [touch screen](touch_screen.md) | the Linux computer, and what a Linux of your own has to bring up |
| [Small services](services.md) | Wi-Fi, sounds, USB sticks, factory reset: what each does, and what does it on your own Linux |
| [Every program](programs.md) | what runs on the printer, what a print needs, what is written here |
| [Klipper's changed files](klippy_files.md) | what `1.1.8.0` changed in the readable part of Klipper |
| [Cameras](cameras.md), [AI checks](ai_checks.md) | live picture, time lapse, and what the printer looks for in the pictures |
| [Local network](lan.md) | values and commands for a program of your own, uploads |
| [The cloud](cloud.md) | what leaves the printer, when, and to what kind of server |

The firmware of each board has a page beside its source: [main and nozzle](../firmware/main_and_nozzle/README.md),
[motors](../firmware/motor/README.md), [belts](../firmware/belt/README.md), [tag reader at the spool
holder](../firmware/rfid/README.md), [CFS](../firmware/cfs/README.md), [CFS Pro](../firmware/cfs_pro/README.md).

## Work on it

- **Change one thing:** the page of the part names the file and the method. [Four commands](building.md#change-something)
  bring the change to the printer. Try what moves, heats or cuts on the [emulated printer](../tests/emulator/README.md)
  first.
- **Build:** [building.md](building.md). **Put it on a printer:** [install/](../install/README.md). **Flash the motors and
  the other boards:** [flashing.md](flashing.md). **Compare with Creality's files:** [testing.md](testing.md).
  **Contribute:** [CONTRIBUTING.md](../CONTRIBUTING.md)
- **Write a replacement:** begin with the [rules for a better firmware](../notes/issues/better.md), lessons from what goes
  wrong today. A new host needs the [RS485 bus](rs485.md) and the [CFS protocol](cfs/protocol.md), a new screen or app the
  [sockets of `master-server`](../notes/protocol/master_server/contracts/sockets.md), a new Linux the [hardware
  page](hardware.md).
- **Decompile the next file:** [decompiling.md](decompiling.md)

The [notes](../notes/README.md) have the full protocols, address by address.
