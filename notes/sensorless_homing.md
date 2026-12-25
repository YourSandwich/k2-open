# Sensorless X/Y homing on the K2 Plus

You need this page when you want every step of how X and Y find their end without a switch. In short that is on
[Motors](../docs/motors.md).

How stock homes X and Y without endstop switches: the host chain (klippy, the board config and
`motor_control_wrapper`), the motor-board firmware's stall detection and signalling, the wire between them, and
the smallest emulator model that lets the genuine firmwares stall at a scenario-defined travel
limit. Firmware `1.1.7.0`, board config `F008_CR0CN240319C13`. What the x/y board models must answer (SPI
frames, the encoder configuration check, TIM3, the discovery straps) is decoded in `motor_sensorless_model.md`.

Sources: the stock rootfs (`usr/share/klipper/klippy`, `usr/share/klipper/config/F008_CR0CN240319C13`,
`usr/share/klipper/fw/F008/motor/mot0_023_C30-mot2_002_081.bin`), read in place; `notes/motor_control_wrapper.decode.md`
("mcw decode", with its scenarios "S"); the emulated printer's facts (`tests/emulator/models.md`, `tests/emulator/renode/*`),
cited as such. Claims marked *inference* are not established. Nothing here was run against the firmware.

## Host side: what `G28 X Y` does

### Configuration

| Item | Value | Source |
|------|-------|--------|
| kinematics | `corexy` | `printer.cfg:374` |
| `stepper_x` | step `PB8`, dir `!PB7`, enable `!PA9`, 16 microsteps, `rotation_distance: 40`, `endstop_pin: PB11`, `position_endstop: 352.5` (= `position_max`, so X homes towards max), `homing_speed: 100`, `homing_retract_dist: 10` | `printer.cfg:58-70` |
| `stepper_y` | step `PB10`, dir `PB9`, enable `!PA9`, 16 microsteps, `rotation_distance: 40`, `endstop_pin: PB12`, `position_endstop: -6.2` (= `position_min`, so Y homes towards min), `homing_speed: 100`, `homing_retract_dist: 10` | `printer.cfg:72-83` |
| motor boards | `motor_x_stall: PB11`, `motor_y_stall: PB12`; `motor_x_dir/step: PB9,0 / PB10,0`, `motor_y_dir/step: !PB7,0 / PB8,0` | `motor_control.cfg:12-25` |
| shared pins | `PB7 PB8 PB9 PB10 PB11 PB12 ... PA9` in `[duplicate_pin_override]` | `printer.cfg:231-232` |

- The endstops are the motor boards' stall outputs: X's endstop `PB11` is `motor_x_stall`, Y's
  `PB12` is `motor_y_stall`. `motor_control_wrapper` also registers both as stall buttons
  (mcw decode, `button_stall_pin_init`).
- The pins are crossed: the board mcw calls motor x is stepped by `stepper_y`'s pins (`PB10`/`PB9`),
  motor y by `stepper_x`'s (`PB8`/`!PB7`) (mcw decode, `motor_x_init`). In CoreXY both motors turn
  for either axis, so this only names which board's stall line each endstop reads.
- Neither endstop pin carries `!` or `^`: klippy reads the endstop as triggered when the pin is
  high. Sampling is `ENDSTOP_SAMPLE_TIME` 15 us x `ENDSTOP_SAMPLE_COUNT` 4 (`homing.py:10-11`).
- 200 full steps (Klipper's default) x 16 microsteps over 40 mm: 80 steps/mm, so the
  100 mm/s homing speed is 8000 steps/s per motor. *Inference*: Klipper's corexy adds each rail's
  other stepper to its endstop, so both motors stop on either trigger.

### The sequence

`G28 X Y` goes to `[homing_override]` (`sensorless.cfg:138-213`, `axes: xyz`), whose `cmd_G28`
first refuses while `motor_control`'s `is_ready` is false ("The motor parameters are initializing,
Please try again later...", `homing_override.py:22-23`). The motor frames are the mcw decode's.

| # | G-code (source) | Effect |
|---|-----------------|--------|
| 1 | `MOTOR_STALL_MODE DATA=1` (`sensorless.cfg:144`) | `11 01` to `0x81` and `0x82` only, 0.05 s each, then a 0.05 s pause; `is_homing = True` (mcw decode, `motort_stall_mode`) |
| 2 | `MOTOR_SYS_PARAM NUM=1 DATA=1 ID=70 PARAMS=300 PARAMS_TYPE=float` (`:145`) | `06 01 46 <300.0 as 'f'>` to `0x81` only; id 70 is `controller_pos_loop_pid_param_kp`; one send, 1 s wait |
| 3 | `M204 S500` (`:146`) | acceleration 500 |
| 4 | homed-axes bookkeeping (`:148-165`) | if nothing is homed: the `xyz_ready` flags reset; if Z is not homed: `BED_MESH_CLEAR` |
| 5 | `_HOME_Y` (`:174-176`, macro `:73-95`) | `_IF_MOVE_XY` (`M204 S2000`, then `_IF_HOME_Z`, whose first line is `M204 S100`); park `G1 Y<8 - y>` if Y was homed and below 8; `G28 Y`; `G91`, `G1 Y10 F3600`, `G90` |
| 6 | `_HOME_X` (`:178-180`, macro `:48-69`) | `_IF_MOVE_XY` again; park `G1 X-<n>` if X was homed and within 10 of max; `G28 X`; `G91`, `G1 X-10 F3600`, `G90` |
| 7 | `FORCE_MOVE STEPPER=stepper_y DISTANCE=-3 VELOCITY=10` (`:186-188`, X and Y given) | one CoreXY motor moves 3 mm |
| 8 | `BED_MESH_PROFILE LOAD="default"` (`:208`) | |
| 9 | `MOTOR_STALL_MODE DATA=2` (`:209`) | `11 02` to `0x81`, `0x82`; two 0.05 s pauses; `is_homing = False` |
| 10 | `MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11` (`:210`) | `0c 0b` to each closed-loop motor; on a new error `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84`, the error clear (mcw decode) |
| 11 | `MOTOR_SYS_PARAM NUM=1 DATA=1 ID=70 PARAMS=100 PARAMS_TYPE=float` (`:211`) | kp back to 100 on `0x81` |
| 12 | `M204 S{printer.toolhead.max_accel}` (`:212-213`) | acceleration back to 30000 (`printer.cfg:376`) |

- Each `G28 X` / `G28 Y` inside the macros is the recursive call: `homing_override` runs the
  original `G28` (`homing_override.py`, `in_script`). The homing moves therefore run at the
  acceleration the macros leave, 100 (`_IF_HOME_Z` sets it after `_IF_MOVE_XY`'s 2000).
- Stock klippy's homing then does the fast approach at `homing_speed`, the 10 mm retract and the
  second approach (Klipper's default `second_homing_speed` is half the homing speed;
  *inference*, not read in this tree), with the endstop sampled on the main MCU.
- During steps 5-6, `is_homing` keeps mcw's x and y stall buttons from running the protection
  check on a line change (mcw decode, `_button_handler_x/y`); z and z1 do not test it.

### Failure paths (Creality's hooks in `homing.py`)

- No trigger after the full movement, or a communication timeout: `key22` / `key21`, and
  `handle_force_stop` (`homing.py:72-80`): `toolhead._handle_shutdown()`, a 1 s pause,
  `MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11`, `MOTOR_STALL_MODE DATA=2`.
- A triggered endstop after the retract: `key23` "Endstop %s still triggered after retract", after
  `handle_force_stop` (`homing.py:277-282`).
- Any command error during homing: `set_stall_mode` sets `is_homing = False` and re-raises
  (`homing.py:455-475`).

## Process topology for a stall model

The numbers of this section were measured while a motor board ran at 0.08 to 0.2 of real time. The boards run faster now, and the
model that was built needs no bridge: the x and y boards run in `mcu`'s emulation
([motor_sensorless_model.md](motor_sensorless_model.md#the-bridge-to-mcu)).

A stall model needs three signals between the main `mcu` and each X/Y motor board: the step and
dir outputs into the board, and the board's stall output back to the endstop input. Without such a model each
board runs in its own Renode process, and Renode's `GPIOConnector` links pins only within one
emulation. What one emulation would cost was measured
with the boot harness:

- **M1, time sharing** (Renode 1.17 IL, `Infrastructure.dll`): `Emulation.TryAddMachine` makes
  each machine's local time source a sink of the one `Emulation.MasterTimeSource`, whose dispatcher
  grants every machine the same interval, waits for all, then advances. The slowest machine paces
  all, at quantum granularity, and the quantum is per emulation (`motor.resc`'s 10 us would apply
  to every machine).
- **M2, two GD32s in one emulation:** 50.153 virtual s in 50.153 host s; klippy estimates `mcu`
  at 119.94-120.00 MHz and `nozzle_mcu` at 119.93-120.11 MHz.
- **M3, the same plus one 144 MIPS motor board:** the whole emulation runs 13.1x slower than real
  time, klippy's estimates for both GD32s follow to 8.81-8.99 MHz, with 39 clock resets
  (-71 to -457 ms, then +168 to +1041 ms).
- **M4, the two GD32s under host load** (about 14; three paired runs against four separate-process
  baselines): separate processes saw 17-25 clock resets, all on `nozzle_mcu` (worst miss
  0.99-4.02 s; `mcu` steady at 119.98 MHz, `nozzle_mcu` down to 92.0-110.3 MHz). One emulation saw
  34-36 resets, 11-16 of them simultaneous pairs (worst miss 0.91-1.31 s; `mcu` down to
  111.8-113.8 MHz, `nozzle_mcu` to 108.3-111.5 MHz; `Timer too close` on `mcu` 30-34 times instead
  of 10). So M2's steadiness does not hold under load: in lockstep one machine's stall reaches its
  partners.

Against the GD32s' need to stay real-time for klippy's clock sync (`tests/emulator/time.md`:
real-time at 60 MIPS with the estimate at 119.98 MHz; at a 1.39x lag the estimate already wanders
112-129 MHz), a motor board must not share an emulation with the GD32s.

**What fits boards that slow: a bridge between the processes.** The `mcu` process exports its step and dir pin changes
for the x and y boards; each board process imports them into its step input (the TIM3 count) and
dir input (PB8); each board's PB3 goes back into the `mcu`'s endstop pin. The encoder model sits
inside each board's own emulation (step 2 of the model), so it needs nothing across the
bridge.

The bridge's design numbers:

| Item | Value | Source |
|------|-------|--------|
| homing step rate | 8000 steps/s per motor at 100 mm/s (80 steps/mm); half on the second approach (*inference*: Klipper's default `second_homing_speed`) | host side, above |
| per-edge traffic | 16000 edges/s per motor; aggregating step-count deltas and the dir level per interval bounds it | |
| stall threshold | 0.012 rad = 6.1 steps = 0.076 mm past the limit (the image's default; the stock config does not override it) | firmware, below |
| board evaluation | every 140 us of board virtual time; about 0.7 ms wall at the boards' 5x slowdown | firmware; README |
| relay hop | p50 0.56 ms, p99 4.1 ms, max 5.8 ms per direction (stock Python under qemu-user); native Python p50 44 us, p99 204 us | README, Time |
| klippy endstop sampling | 4 x 15 us on the `mcu` | `homing.py:10-11` |

- Latency from the limit to klippy's trigger: the board's evaluation (about 0.7 ms wall), its lag
  behind the `mcu` (it runs about 5x slower, so the step deltas reach it compressed in its own
  time), and one hop back (p99 4.1 ms). About 5 ms worst case after the board has the steps: 0.5 mm
  of travel past the limit at 100 mm/s, 0.25 mm on the second approach. klippy needs only a
  trigger within the homing move, and the retract to release the line.
- The aggregation interval adds directly to that latency, and sets how finely the commanded
  position moves in the board's time; per-pulse timing within an interval is lost, which is
  acceptable because the firmware samples the TIM3 count once per control step rather than
  timing edges.
- The board's 5x slowdown compresses the commanded motion in its virtual time. With the encoder
  following the commanded count exactly until the limit, the tracking error stays 0 until the
  limit regardless of rate; the observer and reference lag are the risks to settle (model section).

## Motor-board firmware (`mot0_023_C30-mot2_002_081.bin`)

The image (116396 bytes, CH32V30x, QingKe V4F) is linked at `0x3000`; addresses below are run
addresses (image offset + `0x3000`), so the boot harness README's offsets (`rx_poll` 0x2670, parser 0xa596,
the `0e` handler 0xd788, the strap read 0xd7d6-0xd7fc) are image offsets. Read with
`llvm-objdump -d --triple=riscv32 --mattr=+m,+a,+f,+c` on an ELF wrapper (`llvm-objcopy -I binary`,
section at `0x3000`); the QingKe XW instructions show as unknown. The reading was spot-checked at the stall comparison (`0xb8ac`-`0xb8be`, `0xb8da`-`0xb8ec`), the
TIM3 remap (`0x4ed6`-`0x4ee0`, argument `0x1A0800`) and the step scaling (`li 0xc8` at `0x7d6e`,
`0x7dca`). Peripheral addresses follow the STM32F10x map that `tests/emulator/renode/ch32v30x.repl` uses
(GPIOA `0x40010800`, GPIOB `0x40010C00`, TIM3 `0x40000400`, SPI1 `0x40013000`).

Objects: `sys` = `0x20001e98`, its controller `ctrl` = `0x20000000`, driver board `drv` =
`0x20000968`, encoder `enc` = `0x20000af8`, HAL `mcu` = `0x20001ccc` (pointers at `sys+0`..`+0x14`).

### Pins

| Pin | Configuration | Role |
|-----|---------------|------|
| PB3 | push-pull output, 50 MHz (GPIOB CFGLR bits 15:12 = `0x3`); low at init | stall and protection output, active high (BSHR/BCR `0x0008`) |
| PB4 | input pull-up; TIM3 CH1 through the partial remap (`AFIO_PCFR1` TIM3_RM = `10`) | STEP: TIM3 counts its rising edges (TI1FP1, filter 4, ARR 64999) |
| PB8 | input pull-up; EXTI8 on both edges | DIR: high sets TIM3 counting up, low down (`0xe236`, also run every control step) |
| PA4, PA5, PA7, PA6 | PA4 output; PA5/PA7 alternate push-pull; PA6 input | SPI1 chip select, SCK, MOSI, MISO |

**PB4 and PB8 are the "address straps" of the boot harness README.** The `0e 01` handler reads them as
plain levels (address `0x81 + (PB4 << 1 | PB8)`), and they are the STEP and DIR inputs. During the
broadcast the main MCU holds every motor's step and dir pins at fixed levels
(`set_motor_pin_dir`, mcw decode), so the main board assigns the addresses through the step/dir
lines; "strapped in hardware, not assigned" has to be read that way. The levels the host
holds (x 0/0, y 1/0, z 0/1, z1 1/1 as dir/step) give `0x81`-`0x84` with STEP on PB4 and DIR on
PB8, now from the firmware's own pin roles rather than as an inference.

### Motor control (`05`, handler `0xf854`)

Registered as `control` (`0x619a`-`0x619e`: code 5, handler `0xf854` built at `0x6190`, name at
`0x19b84`). On a binary frame (`sys+0x4ba` == 1, `0xf860`) it branches on DATA[0]
(`0xf8de`-`0xf8f6`):

- `1` (`0xf930`): calls `sys+0xa10` (`0xd75c`, stored at `0xf25a`) with 0;
- `2` (`0xf97c`): the same call with 1;
- `3` (`0xf95e`): flips the u16 at `gp-0x7b0` and makes the same call with the new value;
- `4` (`0xf8fa`): appends three bytes through `sys+0x6f8` (`sys+0x7a6`, `(sys+4)+4`, `(sys+8)+4`)
  and sends them (`0xf926`-`0xf92c`, through `sys+0xa44`). Stock reads them as the EN pin, control
  switch and PWM states (mcw decode, `motor_control`, lines 1755-1787);
- any other value: nothing (`0xf8f6`).

DATA 1, 2 and 3 end at `0xf8ac` without the reply builder or sender, so `MOTOR_CONTROL` with DATA
1, 2 or 3 gets no reply, and stock's `motor_send_data(addr, cmd, 0.05, ..., retries_en=False)` (mcw
decode lines 1766-1768) waits out its 0.05 s. In the emulator none of the 16 `05 01`/`05 02` frames to
`0x81`/`0x82` in a run of stock's belt tension is answered. *Inference*: `0xd75c` switches the
control loop, the state DATA 4's control switch byte reports: with 1 it clears its buffers and
derives the reference from `sys+0x84` and `sys+0x124`; its 0 branch (`0xd824`) is not read.

From the text shell (`sys+0x4ba` != 1) it compares the command's words (`0xf86a`-`0xf8ba`, `strcmp` `0x3328`):
`en` with `0` or `1` makes the call with 0 or 1; `toggle` flips the u16 at `gp-0x7ae` (`0xf8c0`), not DATA 3's
`gp-0x7b0`, and makes the call with the new value; other words nothing, and no reply. The two toggles keep separate
states (`notes/issues/motor_control_wrapper.md`, "Smaller ones").

### Stall mode and output (`11`, handler `0x10c6a`)

`11 01`/`02`/`03` store the mode in `sys+0x32` (`0x20001eca`, parameter id 11
`emergency_pin_mode`), drive PB3 low and reply with the mode; `11 04` replies with the mode and
PB3's input level. Every reply's STATE byte, built by the reply sender `0xdd42` at
`0xdd6e`-`0xdd8e`, holds the stall flag `sys+0x40` (`0x20001ed8`, u16) != 0 in bit 0, the error
word `sys+0x42c` != 0 in bit 1 and the warning word `sys+0x43c` != 0 in bit 2.

- **Mode 1, stall signal (homing):** PB3 is a level re-driven at every evaluation: high while the
  stall condition holds (`0xb878`, through `mcu+0xc4`), low at the first evaluation where it does
  not (`0xb896`/`0xb8a2`, `mcu+0xc8`). Not latched, no minimum pulse. So after klippy's retract
  the line drops by itself, which the "still triggered after retract" check (`key23`) needs.
- **Mode 2, protection output:** the stall check returns at once; PB3 goes high when the error
  or warning word changes (`0xba2e`-`0xba5e`) and stays latched until `11 01`/`02`/`03` or a
  `0c 07`/`09`/`0b` read. `0c 05` does not lower it.
- **Mode 3, the cutter check:** as mode 1, with its own position threshold, `sys+0x138` (table below).
- The `0e 01` handler briefly makes PB3 a pull-up input, which leaves its output latch at 1: in
  mode 2 PB3 then stays high after the discovery broadcast until a clearing event (*inference*
  from the register writes).
- **The stall flag `sys+0x40` is a level, not a latch.** Its writers are all in the stall decision
  `0xb816`: `0xb8c8` sets it to 1 on mode 1's position compare and mode 3's current compare,
  `0xb856` (through `0xb84e`) on mode 3's position compare and mode 1's current compare, and
  `0xb898` clears it when the compare fails. For any mode but 1 or 3 the decision returns at
  `0xb82a` without touching it, and the `11` handler stores only the mode and PB3
  (`0x10cd4`-`0x10d2c`, sent at `0x10cca`). So `11 02` freezes the flag at its last mode-1 value.
  Every reply carries it until the next `11 01` or `11 03` has run an evaluation, the reply to
  that `11 01` or `11 03` included: it is built before the next decision runs. The image's other
  stores at offset `0x40` write other objects: driver tables' code pointers, register bit
  helpers, TIM1's CCR4 mirror, frame buffers.

#### The flag after homing: a stock race

After `_HOME_X`'s `G28 X` the carriage rests at the X wall with the commanded position 11-12
steps past it, so the position error stays over `stall_pos_err_rad` and the flag at 1 until the
retract (`G1 X-10`, step 6 of the sequence) moves back. Step 9's `11 02` races that retract:

- `motort_stall_mode` sends at once, with no wait for the moves (mcw decode, `motort_stall_mode`,
  lines 2388-2405); `FORCE_MOVE`'s `dwell` stalls only past `buffer_time_high`, 2.0 s (stock
  `toolhead.py:149-150`, `:351-361`).
- The retract's first step runs about `buffer_time_start`, 0.250 s, after klippy flushes
  (`toolhead.py:151-152`, `:263`): 0.289-0.295 s after the X slow approach's trigger in every run
  below.
- `11 02` waits on the one `serial_485` queue while auto_addr's `GET_SLAVE_INFO` broadcast
  (`f7 fe 05 00 a1`)
  holds it for its 1.0 s window.

In the ten emulated runs that home only X and Y, klippy sent `11 02` 0.007-0.202 s after the homing end in
the five whose x and y replies read 1, and 0.950-0.981 s after it in the five that read 0. The
four runs that home Z in between send it seconds after the retract and read 0. The
plant log shows which way a run went:

- `11 02` first: `0x81`'s line (mcu PB11) falls first and `0x82`'s (PB12) 11-12 ms later, the two
  frames' spacing, with the commanded position still at the halt;
- the retract first: `0x82`'s first and `0x81`'s within 2 ms, 5-6 steps past the wall.

mcu's buttons oid 13 reports the line still high in between, unless both fall within one 2 ms
poll. No module reads the STATE byte: `STATE_POS` (`klipper/modules/serial_485_wrapper.py:21`)
is unused in `klipper/modules/`. The unit's broadcast waits the full window too, so the race is stock's
on the unit as well (`notes/issues/motor_control_wrapper.md`, "Seen on the bus").

### Stall decision (`0xb816`)

Called from the main-loop task once every `task_period_s / pwm_period_s` control steps: 4 with the
code defaults, so every 140 us (7.14 kHz) against the 28.57 kHz TIM1 control step. One sample
decides; there is no counter, debounce or hysteresis. Comparisons are strict, `flt.s`:

| `emergency_pin_mode` | `stall_mode` (id 12, `0x20001ecc`) | Triggers when |
|---|---|---|
| 1 | 1 | `\|ctrl+0x37c\|` > `stall_cur_A` (id 13, `0x20001fc8`) |
| 1 | 2 (default) | `\|ctrl+0x124\|` > `stall_pos_err_rad` (id 14, `0x20001fcc`) |
| 3 | 1 | the same as mode 1's |
| 3 | 2 | `\|ctrl+0x124\|` > `sys+0x138` (`0x20001fd0`), 0.016375 at init |

- `ctrl+0x124` is the position-loop error, reference minus feedback, in rad, wrapped to +-pi in
  single-turn mode. The reference is the step command (below). The feedback is the output of a
  LESO observer fed with the encoder angle (*inference* for "LESO"; the leso.* parameters sit at
  `ctrl+0x484`-`0x498`).
- `ctrl+0x37c` is the q-axis current reference, not a measured current (*inference*).
- Parameter 70 (`pos.kp`) is not read by the stall logic; it changes how large the tracking error
  grows, which is why the override raises it to 300 for homing (*inference* on intent).
- The branches: the mode is `qk.c.lhu a5, 0x32(a0)` at `0xb81a` (1 to `0xb85e`, 3 to `0xb82e`, else
  no decision) and `stall_mode` `qk.c.lhu 0x34` at `0xb82e` and `0xb85e`; mode 3's position compare is
  `0xb83a`-`0xb84c` (`flw fa0, 0x138(a0)`), mode 1's `0xb8ac`-`0xb8be` (`0x134`), the current compare
  `0xb882`-`0xb894` and `0xb8da` (`0x130`). The `qk.c.*` loads decode with LLVM 22.1.8
  `--mattr=+xwchc` (README, QingKe).
- Code defaults: `stall_mode` 2, `stall_cur_A` 0.7, `stall_pos_err_rad` 0.012 (`0x1b998`, stored at
  `0xb364`), `sys+0x138` 0.016375 (`0x1b99c`, stored at `0xb396`, the only float store to it). The
  host writes a parameter only when the config names it (`klipper/modules/motor_control_wrapper.py:914-917`,
  `:835-837`). The stock config leaves `<axis>_param_stall_pos_err_rad: 0.012` commented
  (`motor_control.cfg:30`, `:111`, `:192`, `:271`), so the table's 0.015
  (`motor_control_wrapper.py:941`) is never sent. It does set `x_`/`y_stall_pos_err_rad_for_slicer:
  0.016375` (`motor_control.cfg:106`, `:187`), parameter 226 in the table
  (`motor_control_wrapper.py:1153`), but its read `06 02 e2` gets an empty reply from both boards (`f7 81 03 00 06 af`) and the
  host skips the write ("result_value_bytes is None"). A stock unit's x board therefore runs at the
  image's 0.012 and 0.016375, both read back from its RAM in an
  emulated run. *Inference* from the empty reply: this image maps no parameter 226.
- At 3200 steps per revolution one step is 1.9635e-3 rad, so 0.012 rad is 6.1 steps (about 0.076 mm
  at 80 steps/mm) and 0.016375 rad 8.34 steps (0.104 mm).

### Step input and encoder

- Commanded position: every control step the firmware takes the TIM3 count difference (unwrapped
  modulo 65000), accumulates it, and scales by 2*pi / (200 x `step_subdivision`), id 200, default
  16, so 3200 steps per revolution; `motion_dir` (id 21) flips the sign. A `06 01` parameter write
  re-seeds the step accumulator from the encoder angle.
- Encoder: SPI1 mode 3, 8-bit, 9 MHz, PA4 as chip select, once per control step (28.57 kHz). The
  firmware sends `30 03 00 00`, stores the four received bytes in reverse order, and takes
  `((third << 8) | fourth) >> 1` as a 15-bit angle (32768 counts per revolution). Command nibble
  `3` read, `6` write, `C` EEPROM program; registers `0x003`/`0x004` (angle), `0x00D`, `0x00E`,
  `0x011`, `0x113`. *Inference:* a MagnTek MT6826S (its datasheet's command set and registers);
  open: the datasheet does not document the fourth byte returning register `0x004`.
- What a dummy in the encoder's place answers: `Mocks.DummySPISlave` returns the next byte queued with
  `EnqueueValue`, or 0 when the queue is empty (`renode-infrastructure`, `DummySPISlave.cs`; the
  installed 1.17.0 `Infrastructure.dll` carries the same log strings). With nothing
  queued the firmware reads angle 0 on every step. With TIM3 as an `ArrayMemory` its
  count never moves either; with both still, the tracking error is 0 and nothing stalls.

## The wire

From the board config (main MCU side) and the firmware's pin roles (board side). The physical
wiring was not checked on a printer.

| Board | Board pin | Main MCU pin | klippy name |
|-------|-----------|--------------|-------------|
| motor x (`0x81`) | PB4 STEP | PB10 | `motor_x_step`; `stepper_y`'s step pin |
| motor x | PB8 DIR | PB9 | `motor_x_dir`; `stepper_y`'s dir pin |
| motor x | PB3 stall out | PB11 | `motor_x_stall`; `stepper_x`'s endstop |
| motor y (`0x82`) | PB4 STEP | PB8 | `motor_y_step`; `stepper_x`'s step pin |
| motor y | PB8 DIR | PB7 (klippy `!PB7`) | `motor_y_dir`; `stepper_x`'s dir pin |
| motor y | PB3 stall out | PB12 | `motor_y_stall`; `stepper_y`'s endstop |

z (`PB6`/`PB5` -> `PB13`) and z1 (`PB15`/`PA1` -> `PA10`) follow the same pattern; e's stall line
is `nozzle_mcu:PB12`.

Motor e (`0x85` in `Motor_Addr`) sits behind nozzle_mcu's transparent link, where it answers as
`0x81` (`extruder.log`); the main bus has no `0x85`. At boot `update_flash_param` still reads
stepper 5's parameters there (`06 02 09`, `0a` and `19` three times each, `06 03` once), and nothing
answers: ten 1.0 s timeouts, about 10 s of the `serial_485` queue, on the unit as in the harness
(unit, stock 1.1.4.11, a log of a full calibration that is not in this repository: 10.40 s;
harness: 10.14 s).

## The model

The emulated printer has such a model: the head on two belts and the angle sensor in
[models.md](../tests/emulator/models.md#the-world-behind-the-pins).

Goal: the genuine firmwares detect a stall at a scenario-defined travel limit, signal it on PB3,
and klippy's X/Y homing completes, with the retract releasing the line. Per X/Y board:

1. **Step and dir in.** Board PB4 and PB8 follow the main MCU's step and dir pins (the wire
   table). TIM3 becomes a counter: CH1 rising edges (or, with a bridge, step-count deltas) move
   `CNT` up or down per `CR1.DIR`, which the firmware sets from PB8. Side effect: the discovery
   broadcast's addresses then come from the main MCU's levels, so the harness's fixed straps go.
2. **An encoder that follows the steps.** Replace `DummySPISlave` with an MT6826S-shaped device
   that answers the 4-byte read with `angle >> 7` in the third byte and `(angle & 0x7f) << 1` in
   the fourth, where `angle = (angle0 + 10.24 x p) mod 32768` (32768 counts / 3200 steps) and
   `p` is the board's physical position in steps: equal to the commanded TIM3 position until it
   reaches the scenario's limit, then held. The sign follows `motion_dir` and the encoder's
   direction setting (both default positive); `angle0` is arbitrary but constant.
3. **Stall out.** Board PB3 drives the main MCU's endstop pin (PB11 for x, PB12 for y).

What follows from the firmware: past the limit the tracking error grows by 1.9635e-3 rad per step;
after 7 steps (past 0.012 rad) the next 140 us evaluation raises PB3; klippy samples 4 x 15 us and
stops; the retract brings the error back under 0.012 rad and PB3 drops. In CoreXY both motors
move for an X or Y homing move, and the toolhead hitting the wall stops both; for single-axis
homing a per-board step limit is enough. A scenario states the limits in mm and converts through
CoreXY (A = X + Y, B = X - Y, 80 steps/mm).

Where such a model can go wrong:

- **Observer and reference lag.** The feedback is the observer's estimate, not the raw angle,
  and the reference passes through an object not identified here (`ctrl+0x7ac`, method
  `ctrl+0x844`). If either lags the step count at 100 mm/s by more than 0.012 rad (15.7 rad/s,
  so about 0.8 ms), the board stalls before the limit. Fallback: have the encoder follow the
  firmware's own reference (`ctrl+0x50` at `0x20000050`, read over the board's system bus)
  instead of the TIM3 count. The encoder model and the firmware share the board's emulation, so
  this works with the bridge too.
- **TIM3 remap and trigger select.** The reference manual limits the TIM3 remap to 64-pin and
  larger packages and allows TS changes only while SMS is 0, while the SDK writes TS with SMS
  set. The model should count as the firmware intends; the hardware behaviour is an open
  item.
- **Bridge timing.** The design numbers are in the topology section: about 5 ms worst case from
  the board's decision to klippy's trigger, plus the aggregation interval. The interval is a
  design choice; it trades message rate against travel past the limit.

## Needs live confirmation

- The physical wire: board PB4/PB8/PB3 to the main MCU pins in the wire table.
- That the stall output in mode 1 is a level a real board drives as decoded, and its electrical
  level at the main MCU (push-pull 3.3 V into an input with no pull).
- The encoder chip and its fourth read byte.
- The TIM3 remap on the board's package.
- Real stall behaviour: tracking error at speed with the real motor and belts, and `pos.kp` 300.
