# Motor-board firmware for the sensorless model

You need this page when you work on the emulated motor boards that home X and Y. How homing works is on [Sensorless
homing](sensorless_homing.md), the emulated printer on [its page](../tests/emulator/README.md).

What the harness's x/y motor-board models must answer for the genuine image to home sensorlessly: the encoder's SPI exchanges and
the values its configuration check accepts, TIM3's step input, and PB3. It adds to `notes/sensorless_homing.md` ("sensorless"),
which decodes the pins, the stall mode and decision, the step input and the encoder, and describes the model.

Evidence:

- **image**: `fw/F008/motor/mot0_023_C30-mot2_002_081.bin` (sha256 `92ff3130...5826`), linked at `0x3000`; addresses are run addresses.
- **static**: LLVM 22.1.8 `llvm-objdump -d --triple=riscv32 --mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc` of
  the image as `llvm-objcopy -I binary -O elf32-littleriscv` at `0x3000`. `gp` is `0x200032f8` (`0x373c`).
- **leads**: earlier notes on homing without switches, which are not in
  this repository. Claims marked *checked* were re-read in the listing for this file; the rest are those notes.
- **RAM**: one paused read of an x board on a bench (a copy of the harness's `ch32v30x.repl` with CH32Timer as TIM1 and TIM3
  and the MT6826S model; the recorded boot frames to `0x81`, `11 01`, `06 01` kp 300, the PB5 enable, then 0.2 s of control
  steps). It shows this image on the erased-flash path (no stored parameter page). The bench files are outside the repo.

## SPI1 and the encoder

- **Set-up** (`0x4e3e`, *checked*): `SPI_Init` (`0x11e30`) with Direction 0 (two-line), Mode `0x104`
  (master), DataSize 0 (**8-bit**), CPOL 2 (high), CPHA 1 (second edge): **mode 3**; NSS `0x200` (software),
  prescaler `0x18` (/16), MSB first. The transfer routine writes each byte with a halfword access to DATAR,
  which is what `ch32v30x.repl`'s "exchanges halfwords" saw; the frames are 8-bit.
- **Transfer** (`0x43ac`, *checked*): PA4 low (GPIOA BCR `0x40010814` = `0x10`), then for each byte the
  low byte of a halfword out and the received byte stored in **reverse order** (`rx[len-1-k]`, `0x43ec`),
  PA4 high at the end. A device model must therefore frame on PA4.
- **Angle read** (`0x5ce4`): `30 03 00 00`, 15-bit angle `((r2 << 8) | r3) >> 1` (sensorless, "Step input and encoder").
- **Register read** (`0x5c1c`, *checked*): `31 13 00`, i.e. read nibble 3 with the 12-bit address `0x113`;
  it returns the third byte received. No caller was found by searching loads of the encoder's method slot
  `0x44`; whether it runs at all is for the bench to show.
- **Configuration check** (`0xe2ec`, *checked*; stored into a method table at `s1-0x5e0`, `0xf28a`): it reads
  seven registers one byte each (`0xe35e`-`0xe37a`, encoder method `+0x4c`), compares each with a table, writes
  the ones that differ (`0xe3d6`-`0xe3e6`, method `+0x48`, nibble 6), and when any was written programs the
  EEPROM (method `+0x50`, nibble C) and waits (`0xe3f6`-`0xe408`). The tables, in `.data` (*checked*):

  | Register | `0x08` | `0x0D` | `0x0E` | `0x11` | `0x12` | `0xDA` | `0xEA` |
  |----------|--------|--------|--------|--------|--------|--------|--------|
  | Expected | `0x0C` | `0x01` | `0x08` | `0x05` | `0xA0` | `0x01` | `0x01` |

  addresses at `gp-0x7d8` (flash `0x1f69c`), values at `gp-0x7d0` (flash `0x1f6a4`). The per-index
  comparison (`0xe390`-`0xe3e8`) has special cases for indices 0-2 and 5-6 that this file does not decode: a
  model answering these values unchanged passes, which the bench checks by seeing no write.

## TIM3, the step input

- **Slave mode** (`0x122d2`, *checked*): SMCR's TS cleared and set from the argument, then SMS |= 7: external
  clock mode 1. With the default trigger mode (parameter 63 = 1) TS is TI1FP1, rising edges of TI1 (PB4
  through the TIM3 partial remap) (sensorless, "Pins").
- **ARR** 64999; the firmware unwraps count differences modulo 65000 every control step
  (sensorless, "Step input and encoder").
- **Direction** (`0xe236`, *checked*): reads PB8 through the HAL (`mcu+0x70`); high sets TIM3 counting up
  and `sys+0x794` = 1, low down. It runs from the EXTI8 interrupt (both edges) and on every control step.
  So the counter counts signed steps, with the direction as of the last PB8 sample.

## PB3 and the discovery broadcast

- The `0e 01` handler reads PB4 and PB8 through the HAL and stores the address `0x81 + (PB4 << 1 | PB8)`
  (`0x107d6`-`0x107fc`, *checked*), then restores PB3's configuration (`0x107fe`-`0x1080a`).
- On the way PB3's output latch is set: a configuration path writes GPIOB BSHR `0x0008` (`0x117be`,
  *checked*), so PB3 drives high once it is an output again. It stays high in mode 2 until a `11`, or a
  `0c 07`/`09`/`0b` read (sensorless, "Stall mode and output"; the clearing sites are the notes').
- After discovery the host sends `11` to z, z1 and e, and nothing like it to x or y,
  so with a wire to the `mcu`, PB11 and PB12 would read high from the broadcast until something
  clears them (*inference*; the bench and the emulated run show what follows).

## What the boards see from the ready pin sequence

`set_motor_pin_dir` holds the x lines at dir 0, step 0 and the y lines at dir 1, step 0 for the broadcast,
then restores the levels it read back (`notes/issues/motor_control_wrapper.md`, ready pin sequence). Through a
wire the boards see every one of those changes: no STEP rising edge on x or y unless a line was high before
the hold, and y's DIR high, then back. Any STEP rising edge counts on TIM3 like a step. A `06 01` parameter
write re-seeds the firmware's step accumulator from the encoder (sensorless, "Step input and encoder"), so a count
taken before the next parameter write does not survive as a position error.

## The step reference and the feedback

The control step (`0x8186`, `a0` = ctrl = `0x20000000`) forms the position error `ctrl+0x124` that the stall
decision compares (`0xb816`, sensorless, "Stall decision") from a filtered step reference and an observed encoder angle.
Labels: *code* is the listing, *RAM* the bench read (Evidence).

- **Reference** (`0x8258`-`0x8278`, `0x84e8`, *code*): `ctrl+0x118` = `ctrl+0x50` + `ctrl+0x84`, clamped to
  +-`ctrl+0x10c`; *RAM* `ctrl+0x84` = 0 and `ctrl+0x10c` = 999999, so the clamp is idle. The feedback
  `ctrl+0x11c` is `*(ctrl+0x20)`; with `ctrl+0xe` set, reference minus feedback is unwrapped by 2pi
  (`0x8282`-`0x82a2`).
- **Filter input** (TIM1 update handler `0xbb4e`-`0xbbb6`, *code*, taken when `sys+0xc0` > 0, *RAM* 1.0): the
  signed step count `sys+0x7bc` times `sys+0x7d0` (*RAM* 2pi/3200 rad) goes into the filter F = `ctrl+0x7ac`;
  `ctrl+0x50`, `0x54` and `0x58` take F's position, its velocity times `F+0x8` and its acceleration times
  `F+0xc`.
- **F is Han's tracking differentiator** (*code*): ctor `0x9c0e`, update `0x9b40`, reset `0x9b22`, and a
  sub-object at `F+0x3c` with init `0x911c`, `fhan` `0x905c` and reset `0x8ffe`.
  - Update: e = theta - x, u = fhan(e, w), theta += w dt, w += u dt; the output is theta from before the update.
  - `fhan`: y = e + h w; a = w + (sqrt(d^2 + 8 r |y|) - d) / 2 * sign(y) when |y| > d0, else w + y / h; then
    u = -r sign(a) when |a| > d, else -a / h.
  - Init: r = (2pi R)^2 * 0.76947 (`0x1b83c`), d = r h, d0 = h d; R = 1000 (`0x19c54`) and h = 20 dt (`0x19c94`)
    are written at `0x6392`.
- *RAM*: F is on (`F+0` = 1), with 2pi wrap (`F+2` = 1) and `F+0x4` = 0, so `0x9b40` is the update; the method
  slots `F+0x88`-`0x9c` hold exactly the methods above. `F+0x8` = 1.0, `F+0xc` = 0 (no acceleration
  feedforward), dt = 35 us (`ctrl+0x28`), h = 0.0007 s, r = 3.03774e7, d = 21264, d0 = 14.9: the code's
  formulas.
- **Linear in homing**: in the transcription |y| stays under 0.011 rad against d0 = 14.9 and |a| under 3 rad/s
  against d = 21264 (8000 steps/s, and a one-step jump), so u = -2 w / h - e / h^2, a critically damped pair at
  1 / h = 1428.6 rad/s. The discrete steady state of a ramp at speed V (u = 0) is e = -2 h V: the reference
  lags the steps by 2h = 1.4 ms. A transcription of `0x9b40` and
  `0x905c` at 35 us gives 1.403-1.429 ms over 14400-1600 steps/s; the bench, with the encoder at the step count,
  measured err = -v x 1.39-1.45 ms.
- **Feedback** (`0x86e4`-`0x8724`, *code*): `ctrl+0xec` = 1 (*RAM*) points `ctrl+0x20` at `ctrl+0x4c4`; 0 would
  select `ctrl+0x6c` itself. `ctrl+0x4c4` is the first state of a three-state observer H = `ctrl+0x47c` (update
  `0x9866`) driven by e = z1 - its input `H+0x44` = `ctrl+0x4c0`, copied from `ctrl+0x6c` (`0x8192`), which is
  `sys+0xf0`, computed right after the angle read at `0xbace` (`0xbade`, `0xbbb2`). Its gains (*RAM*) are 8400,
  1.92e7 and 6.4e9 (2.1 x 4000, 1.2 x 4000^2, 0.1 x 4000^3; `ctrl+0x490` holds 4000). H's pre-filter
  G = `ctrl+0x530`, of F's class, is off (`G+0` = 0: output = input, *RAM*). Not decoded: H's gain functions
  `0x8e30` and `0x8ebe`, and whether the current command enters H.
- **Bound**: the measured lag less F's is within about +-0.03 ms, so H adds no visible lag to a ramp (bench, not
  decoded).

## The model, as this file requires it

- **Encoder** (MT6826S-shaped, on SPI1, framed by PA4): a 4-byte read `30 03 00 00` answers the angle in
  bytes 3 and 4 (`angle >> 7`, `(angle & 0x7f) << 1`); 3-byte reads `3h hh 00` answer the register; writes
  `6h hh vv` store; `C0 00 00` (EEPROM program) answers `0x55` as the chip's acknowledgement (MT6826S
  datasheet per the notes). The registers start at the table's values, so the configuration check passes
  without writing.
- **TIM3** counts PB4 rising edges in the direction CR1.DIR holds, wrapping at ARR.
- **Rotor**: the encoder's position is the commanded step count through F's discrete filter at 35 us in the
  board's virtual time, and stops at a wall (the minimum of the two). An encoder at the step count itself gives
  err = -v x 2h, over 0.015 rad above about 5400 steps/s. The position needs sub-step resolution (the sensor
  resolves 10.24 counts per step).
- **PB3** goes back to the `mcu`'s PB11 (x) or PB12 (y).

## The bridge to `mcu`

- **Mode, first decided**: mode C, a socket bridge between the Renode processes in lockstep only near a wall,
  with lockstep (B) behind a switch. That was chosen while a board ran at 0.08-0.2x real time, where lockstep
  throughout would have held the `mcu` pair to that speed.
- **Mode, now**: B. The x and y boards run inside `mcu`'s emulation and their pins are joined with Renode's own
  `emulation CreateGPIOConnector`, as `tests/emulator/renode/mcu_pair.resc` joins `nozzle_mcu`. In Renode 1.17
  `GPIOConnector.OnGPIO` queues each change through `IMachine.HandleTimeDomainEvent` with its timestamp, so
  every edge reaches the other machine in order at the next quantum: exact lockstep without a bridge of its own.
  The boards now run at 0.469x alone (CH32Timer as TIM1, a 128-line CLIC). Any lockstep caps the pair at the
  boards' speed; mode B adds no limit of its own.
- **Pacer window**: G28 X Y homes through single-MCU trsync, so its permission's renewal (`tests/emulator/time.md`) needs r >
  0.1 / (0.25 - d), 0.4 at d = 0; r has to stay below the four machines' sustained speed. A bench of the four
  (`mcu` and `nozzle_mcu` idle without klippy, both boards moving, quantum 10 us) ran at 0.341-0.368x at load
  2-3: no window.
- **Rotor**: `tests/emulator/renode/CoreXYPlant.cs`, model (b) of The model; on that bench the image's position
  error in free motion stayed under 0.0007 rad at 8000 and 40000 steps/s^2, and the X and Y walls raised PB3 on
  both boards.
- **Quantum**: 10 us for the whole emulation (`tests/emulator/renode/sensorless.resc`). At Renode's default 100 us
  (`G28 X Y` at r 0.08, valid by `pacer_lag.py`) both boards raised PB3 5-8 mm into every
  approach, one board at a time, for about 1.6 ms of virtual time each. klippy completed `G28 X Y` on those
  triggers without an error (`M114` Y 3.800, 3.787 at 10 us) while the plant's carriage ended at 163.088 /
  206.238 mm instead of 343.150 / 3.150. The plant's edges equalled both boards' TIM3 counts, so no edge was
  miscounted. Mechanism not identified; candidates, all *inference*: the observer H fed an encoder that changes
  every 100 us and is read every 35 us; the plant's filter taking a quantum's edges for all of that quantum's
  ticks while the board counts them at its start (up to 2 quanta apart); a part of the stall decision this file
  does not decode. At 5 us, against two runs at 10 us, the halted positions lie within 2 steps, inside the
  racing tolerance, once at its edge (Y fast, 16676/16674). It cost 3.55 busy host s per virtual s against 3.43 at
  10 us, twice the syncs.
- **Lost steps**: the image's `06 01` parameter write stops TIM3 (CEN clear) around its CNT reset, and a step
  that arrives meanwhile is not counted, by the part (RM V2.5, 15.4.1) as by `CH32Timer.cs`, which sums such
  edges in `SkippedEdges`, signed as the counted ones are; the plant's exit line ends with them, so conservation
  reads edges = counts + skipped (`notes/issues/motor_control_wrapper.md`). A bench (four machines unpaced, the x board
  stepping at 20000 steps/s, 20 kp writes) timed each window at 245 us of emulated time, 5 steps lost in each,
  the x board's count 100 ahead of its pins; an emulated run lost one in a kp write's window during the retract after
  `G28 X Y`.

## Needs live confirmation

- That the encoder's registers hold the table's values on a unit, and the `0x113` status.
- The PB3 latch after the broadcast and what clears it on x and y.
- F's R (1000) and factor (20) and H's gains on a unit: the bench shows the erased-flash path, and a
  stored parameter page or host writes may change them.
