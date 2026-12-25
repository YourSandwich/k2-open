# Time in the emulated printer

## The problem

Klipper and its boards agree on time all the while. Klipper reads a board's clock about once a second, plans moves a fraction
of a second ahead and gives up when an answer is late. A real board keeps real time. An emulated one does not:

| Part | Speed on a 16-core desktop |
|---|---|
| main and nozzle board, no measuring | real time |
| the same while the strain gauge is read | about a third |
| one motor board | about a third |
| belt boards | about a fifth |
| X and Y motor boards joined to the main board, for homing | about a third |

Renode does not wait for Klipper, and Klipper does not know that a board is slow. It sees a clock that stumbles, and after a
slow moment one that catches up at up to twice the speed. Simple starts survive that. Homing and long moves do not.

## The solution: everything slow, everything alike

- **`K2_BOOT_PACE=r`** puts a brake into the emulation (`renode/Pacer.cs`). No virtual second takes less than 1/r real
  seconds, so a fast phase is as slow as a slow one. The brake never lets a board catch up: what was lost stays lost and is
  reported.
- **`K2_BOOT_SCALE=1`** gives Klipper a clock that runs at r too, by a library put in front of the system's clock calls
  (`libfaketime`, with a correction in `faketime_waits.patch`). Every wait and every limit in Klipper then lasts as long,
  measured in the boards' time, as on the printer.
- With `SCALE` every other board gets a brake of its own with the same r.

At r 0.08 one second of the printer takes 12.5 s. A minute of waiting for the motors is 12 minutes.

## Finding r for your PC

r has to be below the speed of the slowest board, at the load your PC has. Too high, and the run is invalid. Too low costs
time and nothing else.

1. Start with 0.08 for homing, 0.07 with belts, cutter or bed mesh, 0.06 with the CFS and its filament.
2. Run `python3 tests/emulator/pacer_lag.py <run> <r>`. It prints for each board the worst second and ends with 1 when one
   was more than 1 % behind.
3. All boards behind at the same moment: something else used the PC. Try again. Always the same board behind: lower r.

What falls behind first is the process with four processors under one clock: main board, nozzle board, X and Y motor. Boards
with a process of their own kept up in the same runs. A run is spoiled by other work on the same cores for 4 to 5 s, such as
a download, a restarted service or a nightly job, and hardly by heat.

Is your PC always a little too slow for homing (1 to 3 % behind at every r)? Then the clock of its cores may be the reason,
not their number. On one such PC the performance governor together with the idle states C2 and C3 switched off brought a
homing run of 103 s under 1 % in every second, 0.85 % at worst. A second run of the same kind missed by 2 s, at 1.26 %. So it
is on the edge, and it heats the PC.

A run without a script can go faster without the clock library: with `K2_BOOT_PROBE=1` and `K2_BOOT_PACE=0.5`, but not below
0.4. Klipper renews a homing move's permission a quarter of a second before it runs out, by its own clock. With slow boards
and a normal clock that comes too late, and homing ends with `key21`.

`pacer_lag.py` also finds two other ways a run can go wrong: the programs that pass on the bytes stopped for a moment, or a
board stopped taking Klipper's messages. Klipper's own share of the processor is printed for information.

## What still differs from a printer

- **The boards' own work takes too long.** The processors of the main board, the nozzle board and the CFS count 60 million
  steps a second here, not 120. Their timers run at the right speed. So these boards compute at half speed and measure time
  correctly.
- **All parts of one emulation meet every 0.1 ms,** with `K2_BOOT_SENSORLESS` every 0.01 ms. A signal between two boards
  arrives at the next of these moments. At 0.1 ms the motors report stalls that are none, so homing uses the finer step.
- **Every message takes a detour** through a program that writes it down: about 0.6 ms, at worst 6 ms of real time each way.
  In slow motion that is far less in the printer's time.
- **`klipper_mcu`,** Klipper's helper on the main processor, stays in real time. Klipper uses it for a memory chip only.
- **Ten lines `Timer too close`** come from the main board while it gets its configuration, in nearly every run. The cause is
  not known. Later ones mean load.
- Two runs of the same input are never equal in time. The compare scripts leave out times and compare what happened, in which
  order, and at which position.

## Waits that matter

The limits below come from Creality's files. With `K2_BOOT_SCALE=1` they hold as on the printer. Without it the event has to
be over within the limit times r.

| Wait | Limit | What it waits for |
|---|---|---|
| a homing move's permission | renewed 0.25 s before its end | needs r > 0.4 without the clock library |
| `ZDOWN`, the bed down to its two switches | 30 s | about 5 s here |
| a filled buffer in the CFS (stage 6) | 15 s | up to 5 s |
| a message through the nozzle board to the extruder's motor | 60 s | up to 8 s when the motor does not answer |
| first answer of a board at start | 50 s | under 1 s |
| heating, `verify_heater` | 60 s for the nozzle, 120 s for the bed, per step of temperature | 0.2 s, 4 to 7 s |

## For the curious

`tests/emulator/faketime_wait_check.sh <libfaketime.so.1>` measures whether the timed waits last 1/r as long. The unmodified
library returns from two kinds of them at once, which makes Klipper spin and miss time.
`tests/emulator/pacer_lag_selftest.py` shows each way a run is judged invalid.
