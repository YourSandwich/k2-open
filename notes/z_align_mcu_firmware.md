# z_align in the main board's GD32 firmware (photoelectric Z alignment, "ZDOWN")

You need this page when you change or model how the main board levels the two Z motors on the light barriers at the bottom.
How to build the board is on [Main and nozzle board](../firmware/main_and_nozzle/README.md).

What the stock `1.1.7.0` main board firmware does with the `z_align` commands. It drives both Z motors itself, down onto
two optical switches at the bottom of the Z travel and back. It reports the two motors' difference to the host, which runs
it before the probe homes Z. The harness's switch model is built on this file (`tests/emulator/renode/StepSwitch.cs`).

Evidence:

- **image**: `fw/F008/mcu0_140_G32-mcu0_022_000.bin` (sha256 `846867c1...b181`), the image the harness runs as
  `mcu`, linked at `0x08003000`. Offsets are image offsets (runtime address = offset + `0x08003000`).
- **static**: the LLVM 22.1.8 listing of `notes/prtouch_mcu_firmware.md`, Evidence, with the
  command table resolved. Command ids from the identify dictionary: `query_z_align` 14,
  `z_align_force_stop` 15, `config_z_align_add` 16, `config_z_align` 17, response `z_align_status` 89.
- **host**: stock `klippy/extras/z_align.py` and `klippy/extras/homing.py` (Python source in the rootfs), and
  `printer.cfg` `[z_align]` of `F008_CR0CN240319C13`.
- **run**: the harness's live boot `gz_2` (`K2_BOOT_PROBE`, `G28 Z` after `SET_KINEMATIC_POSITION`), the first
  observation of the routine with the genuine firmware.
- **method**: read from the listing for this file. *checked* means re-read instruction by instruction; field meanings are
  named from their use and marked *inference* where the use alone does not fix them. Nothing here was run on hardware.

Helpers, identified from their bodies: `0x111c` reads a pin's input register (IDR), `0x13d0` reads a pin's output latch (ODR), `0x126c`
writes a pin, `0x13f4` toggles a pin, `0x1970` `gpio_out_setup`, `0x1878` `gpio_in_setup(pin, pull)` (1 pull-up), `0x3c28`
`oid_lookup`, `0x3cec` `oid_alloc`, `0x3bb8` `oid_next` (the `foreach_oid` iterator), `0x3d30` `sendf`, `0x3c18` `shutdown`, `0x407c`
`sched_check_wake`, `0x408c` `sched_wake_task`, `0x40ec` `sched_add_timer`, `0x409c` `sched_del_timer`. "now" is `DWT_CYCCNT`, 120 MHz.

## The object

`config_z_align oid` (`0x2a1c`, *checked*) allocates a 0x94-byte object. Its first 12 bytes are a Klipper
timer: `+0x4` holds the callback `0x281c`, `+0x8` the waketime. The rest is zeroed.

| Field | Meaning |
|-------|---------|
| `+0x5c` | current tick interval, the time between two step-pin toggles |
| `+0x60`, `+0x64` | `quickSpeed`, `slowSpeed` (ticks per toggle) |
| `+0x68`, `+0x6c` | `risingDist`, `safeDist` (toggles) |
| `+0x70` | bit mask of motors whose switch counts as triggered |
| `+0x74` | number of motors |
| `+0x78` | deadline for the next periodic report |
| `+0x7c`, `+0x80`... | per-motor differences; `+0x80` is `deltaError1` |
| `+0x8c` | phase flags (below) |
| `+0x8e` | `enable` as last sent |
| `+0x8f` | status to report: 0 running, 1 done, 2 error |
| `+0x90` | `filterCnt` |
| `+0x91` | measured passes so far |

Per motor `i`, at `+0x14*i`:

| Field | Meaning |
|-------|---------|
| `+0xc` | toggles made in the current phase |
| `+0x10` | step pin (`zs_pin`), output, set up low |
| `+0x14` | dir pin (`zd_pin`), output, set up at the level it already had (`0x13d0`) |
| `+0x18` | switch pin (`zes_pin`), input, pull per `zes_untrig` (1: pull-up) |
| `+0x19` | `zd_up`, the dir level that moves away from the switch |
| `+0x1a` | the dir level saved when a run starts, restored when it ends |
| `+0x1b` | `zes_untrig`, the switch level when not triggered |
| `+0x1c` | consecutive triggered readings |

`config_z_align_add oid z_indx zs_pin zd_pin zd_up zes_pin zes_untrig` (`0x3428`, *checked*) fills entry
`z_indx` (at most 4: `z_indx > 3` shuts down, code 0x13) and counts the motor in `+0x74`. The board config
adds `z_indx=0 zs_pin=PB6 zd_pin=PB5 zd_up=0 zes_pin=PA15 zes_untrig=1` (stepper_z) and `z_indx=1
zs_pin=PB15 zd_pin=PA1 zd_up=0 zes_pin=PA8 zes_untrig=1` (stepper_z1): the steppers' own step and dir pins,
and two switches read as 1 when clear.

## `query_z_align` (`0x32b4`, *checked*)

`query_z_align oid enable quickSpeed slowSpeed risingDist filterCnt safeDist`:

- `quickSpeed`, `slowSpeed` or `risingDist` of 0 shuts down (code 0x12);
- `enable` != 1 clears the phase flags (stopping the motion) and replies `z_align_status` at once;
- `enable` == 1 stores the parameters, sets phase bit 0 (moving) and clears the trigger mask. It then reads
  every switch:
  - any switch triggered (its level differs from `zes_untrig`): phase bits 1 and 2, every dir pin set to
    `zd_up` (away from the switch), interval `slowSpeed`. This is a rise first;
  - none triggered: phase bit 2, every dir pin set to the other level (towards the switch), interval
    `quickSpeed`;
- in both cases each motor's dir level from before is saved in `+0x1a`, its counters are cleared, status
  0, measured passes 0;
- it arms the timer at now + interval, sets the report deadline 60000000 ticks (0.5 s) later, and replies
  `z_align_status oid flag deltaError1` with flag 0.

## Stepping: a timer paces, a task steps

The timer callback (`0x281c`, *checked*) adds the interval to the waketime. It wakes the motion task
(`sched_wake_task(0x200023d0)`) and reschedules while phase bit 0 is set. With bit 3 set instead it wakes
another task (`0x200023bc`), and with neither it stops. Bit 3 is a second mode, run by the task at `0x41be` in
`run_tasks`; `query_z_align` never sets it, and it is not decoded here.

The motion task (`0x37a6`-`0x3b7a`, *checked*) runs from Klipper's main loop each time the timer woke it, over
every `z_align` object. Each pass toggles each moving motor's step pin once, so a full step takes two
passes, and the host converts accordingly
(`z_align.py:171-175`: ticks per toggle `= 1/(speed/step_distance) * CLOCK_FREQ / 2`, toggles `= distance /
step_distance * 2`).

Phase bit 1 clear, moving towards the switches (dir away from `zd_up`). For each motor:

- if its switch reads clear: toggle its step pin, count the toggle, clear its trigger bit and its
  consecutive count;
- if it reads triggered: no toggle; count the reading; at `filterCnt` consecutive readings set its trigger
  bit. Motors stop one by one as their switches trigger.

Then:

- if the toggle counts of the motors differ by more than `safeDist`, every dir pin is restored, the run
  stops (flags cleared, timer deleted) and status becomes 2. The host's key357 text calls this a bed too
  tilted;
- when every trigger bit is set:
  - after a pass with phase bit 2 (the first approach, at `quickSpeed`): rise. Bits 2 cleared, 1 set,
    interval `slowSpeed`, dir `zd_up`, counters cleared;
  - otherwise (an approach at `slowSpeed`): a measured pass.
    - `deltaError1` = motor 1's toggles minus motor 0's in that approach. With more motors, each one's minus
      motor 0's, in `+0x80` onwards.
    - Measured passes + 1. At 2: every dir pin restored, run stopped, status 1.
    - Otherwise: rise again, with bits 1 and 2 set. The approach after it then counts as a first approach,
      and a further rise follows before the next measured pass.

Phase bit 1 set, rising (dir `zd_up`): every motor toggles each pass. Once every motor's count has reached
`risingDist`:

- if any switch still reads triggered, every dir pin is restored, the run stops and status becomes 2
  (key357);
- otherwise bit 1 is cleared and the approach resumes at the current interval (`slowSpeed`), counters
  cleared.

A run therefore goes:

1. a quick approach; or, when a switch was already triggered at the start, a rise and a slow approach;
2. a rise and a slow approach (the first measured pass);
3. a rise, a slow approach, and another rise;
4. a slow approach (the second measured pass), then done.

Each rise is `risingDist` toggles.

Reports (`0x3860`, *checked*): whenever the status is not 0, or the 0.5 s deadline has passed, the task sends
`z_align_status oid flag=status deltaError1=+0x80`. It sets the next deadline 0.5 s on and resets the
status to 0, so a 1 or a 2 is sent once.

The switches are polled with plain input-register reads (`0x111c`) from the task; no EXTI or timer capture
is involved.

## What the host does with it

- `homing.py:404-447`, inside `G28`, for the Z axis when a `[z_align]` section exists:
  - when `z_align.is_already_zodwn` is False and there is more than one switch, it runs `run_G28_two_Z`,
    then `kin.home()` (the probe homing), then `SET_Z_LIMIT`, and sets `is_already_zodwn`;
  - `stepper_enable.py:97` clears that flag whenever a stepper is enabled, so the first Z home after the
    motors are enabled always runs it.
- `z_align.py` `cmd_ZDOWN` (163-240):
  - converts `[z_align]` to the command's units. On this board: `quick_speed: 30` mm/s gives 5000 ticks,
    `slow_speed: 10` gives 15000, `rising_dist: 10` mm gives 8000 toggles, `safe_dist: 40` gives 32000,
    `filter_cnt: 10`. stepper_z is 400 steps/mm;
  - sends `query_z_align`, waits 1 s, then reads the latest `z_align_status` every 0.1 s:
    - flag 1: done, with `deltaError1`;
    - flag 2: key357 (`光电开关状态异常或者是热床过于倾斜`, photoelectric switch state abnormal or bed too
      tilted), then `M84`;
    - longer than `timeout: 30` s: key351;
  - repeats while `|deltaError1| >= retry_tolerance` (10), up to `retries` (5), else key352.
- `homing.py` `run_G28_two_Z`, after a successful ZDOWN: `move_z(speed=30, height=position_max *
  distance_ratio)`, i.e. `G1 Z<current - 306>` at 30 mm/s (`distance_ratio: 0.85`). Its exceptions are logged
  and swallowed (`except Exception: logging.exception`), so a move out of range does not stop the home.

## What a switch model must give this firmware

- Each switch reads `zes_untrig` (1) while its motor is clear of it and the other level (0) at or past it.
  The level follows the motor's own steps, counted by the dir level at each step (`zd_up` 0 moves away).
- The firmware's own motion is the rate that matters. At 5000 ticks per toggle (24000 toggles/s, 30 mm/s)
  each motor's step pin changes 24000 times a second. At 15000 ticks it is 8000 times (10 mm/s).

## Uncertainties

- The meaning of phase bit 3 and the task at `0x41be` is not decoded.
- Field names in the tables follow their use; `+0x7c` is written with values that are always 0 in the paths
  read here (*inference*: a leftover).
- Where the switches sit on the printer and how far the bed travels between them and the nozzle are not in
  the firmware; the harness's scenario chooses them (needs live).
- Nothing here ran on hardware: every item needs live confirmation.
