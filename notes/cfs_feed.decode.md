# CFS feed path - drive, inputs and host commands

You need this page when you change how the CFS box moves filament, or model it. In plain words that is on [CFS
firmware](../firmware/cfs/README.md).

Stock CFS image `fw/cfs/cfs0_050_G32-cfs0_000_153.bin` (sha256 `5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea`),
GD32F303, RT-Thread 5.0.2, linked at `0x08003000`; the self-check drivers and the bench are in `cfs_peripherals.decode.md`. This
file covers what moves filament and what the feed logic reads, for a model of the way of the filament.

**Method.** Read in a Ghidra decompile of the image (`cfs153.c`, 970 functions, not in this repository) and in
the image with `arm-none-eabi-objdump` over address ranges. What was read a second time in the image
stands in the section "Rechecks". `L<n>` is a line of `cfs153.c`; addresses are link
addresses (file offset = address - `0x08003000`). *Inference* marks what the cited code does not establish.


Two facts carry most of this note and come from the RW data image, not from code:

- the RW data at `0x20000000` (`0xbc4` bytes) is stored LZ-compressed at `0x0802db6c` (716 bytes) and
  unpacked by the scatter-load decompressor `0x0800316c` (region table `0x0802da10`: `0x0802db6c,
  0x20000000, 0xbc4, 0x0800316c` then `0x0802de38, 0x20000bc4, 0x6324, 0x080031c8` zero-fill);
- the stream was decoded to its end (the rule is under "Commands that feed conclusions", what it holds
  in "Settled later", 2). Three decoded spots match RAM values read in
  Renode (`cfs_peripherals.decode.md`):
  `0x2000019b` = `1D 1F 1E`, `0x200001b4` = `0x0800b5dd` (MT6826 transfer slot), `0x200001d0` =
  `0x00190018`, `0x001B001A` (RFID pins).

## 1. Feed actuators

### Feeders YA..YD (AT8236, one per slot): GPIO, not PWM

Driver struct table at RAM `0x20000270`, 4 entries of `0xac` bytes (pool `0x0801008c`, `0x0801055c`).
Fields as used by `FUN_08010054` (`L12187`), `FUN_0800ff56` (`L12116`), `FUN_0800fc80` (`L11960`):
`+0` mode (0 = GPIO), `+4`/`+5` IN1/IN2 pin, `+8`/`+0x14` PWM device names, `+0xc`/`+0x18` PWM
channels, `+0x20` ADC device name, `+0x24` ADC channel, `+0x28` rt_timer, `+0x6c` PID-output
callback, `+0x80` PID, `+0xa4` "steady current" flag, `+0xa8` speed, `+0xaa` direction.

Decoded `.data` contents:

| Slot | Entry | `+0` mode | IN1 (`+4`) | IN2 (`+5`) | `+8..+0x1f` | ADC dev (`+0x20`) | ADC ch (`+0x24`) | String in the image |
|------|-------|-----------|-----------|-----------|-------------|-------------------|------------------|---------------------|
| A (0) | `0x20000270` | 0 | `0x32` PD2 | `0x33` PD3 | 0 | `0x0802c590` `adc1` | 15 = PC5 | `YA_PWM_1:PD2`, `YA_PWM_2:PD3`, `IDETA_ADC_MCU:PC5` |
| B (1) | `0x2000031c` | 0 | `0x30` PD0 | `0x31` PD1 | 0 | `adc1` | **10 = PC0** | `YB_PWM_1:PD0`, `YB_PWM_2:PD1`, `IDETB_ADC_MCU:PC1` |
| C (2) | `0x200003c8` | 0 | `0x3e` PD14 | `0x3f` PD15 | 0 | `adc1` | 1 = PA1 | `YC_PWM_1:PD14`, `YC_PWM_2:PD15`, `IDETC_ADC_MCU:PA1` |
| D (3) | `0x20000474` | 0 | `0x3c` PD12 | `0x3d` PD13 | 0 | `adc1` | 0 = PA0 | `YD_PWM_1:PD12`, `YD_PWM_2:PD13`, `IDETD_ADC_MCU:PA0` |

- **Mode 0 everywhere.** `FUN_0800ff56` (`L12131`) then sets both pins to `rt_pin_mode(pin, 0)`
  (output) and looks up only the ADC device. No code writes `+0` (the only references to the table
  base are reads at `L12131`, `L12207`).
- **Drive encoding, GPIO branch** (disassembly `0x0801019c`-`0x0801020e`; `r1` = dir `+0xaa`, `r0` =
  mode, `r5` = speed):
  - dir 0, speed != 0: IN1 = 1, IN2 = 0 (`0x080101ea`-`0x080101f6`);
  - dir 1, speed != 0: IN1 = 0, IN2 = 1 (`0x08010200`-`0x0801020e`);
  - speed 0, either dir: IN1 = 1, IN2 = 1 (`0x080101fa`, `0x08010268`).
  The speed value matters only as zero or non-zero. Read as the AT8236 truth table (H/L forward,
  L/H reverse, H/H brake) this is on/brake per direction; *the truth table was not
  looked up for this section*. Usage (below) makes dir 0 "feed out of the spool toward the hub",
  dir 1 "rewind" (*inference* from the callers).
- **Unused PWM branch** (`0x080101a0`-`0x080101e8`): period 20000 ns on both channels; dir 0 holds
  IN1 at pulse 20000 and puts `20000 - speed*20000/255` on IN2, dir 1 the mirror. Never taken with
  this `.data`.
- **Current sense.** `FUN_0800fc80` reads `rt_adc_read(adc1, ch)` and returns
  `raw * 3.3 * 2^-12` V (constants `0x40533333`, `0x39800000` at `0x08010090`, `0x08010094`). ADC
  device `adc1` is ADC1 at `0x40012800`, `RCU` bit `0x60a` (driver table entry `0x0802acbc`, name
  pointer `0x0802ad08`). The channel-to-pin list of that table (`0x0802ac74`-`0x0802acb3` for ADC0,
  same list for ADC1) is PA0-PA7, PB0, PB1, PC0-PC5 for channels 0-15, so feeder B samples **PC0**,
  while the self-test string says `IDETB_ADC_MCU:PC1` (open: section "Open", 1).
- **Stop with "detooth".** `FUN_0800d24e` (`L8749`) stops a feeder and, if it ran, calls
  `FUN_0800d226(slot, last_dir != 1)` (`L8736`): wait 200 ms, run the opposite direction at 255 for
  30 ms, stop. `FUN_0800d1f8(slot, dir, speed)` (`L8720`) is the start wrapper (sets dir via
  `FUN_080102ac`, then speed). `FUN_0800d27a` stops all four.
- **Per-feeder current loop.** Each running feeder has a 20 ms periodic soft timer
  (`rt_tick_from_millisecond(20)`, flag 6, `0x08010020`-`0x08010028`) with callback `0x0800fcdd`
  (`FUN_0800fcdc`, `L11983`), started in `FUN_08010054` when the speed changes to non-zero
  (`0x08010226`-`0x08010260`) and stopped at speed 0. Detail in section 2.

### Hub BLDC (MS3791 driver): TIMER0 CH2 PWM on PE13, direction PE3, brake PE4, FG1 PE11

Init `FUN_08010fe6` (`L12885`), state at RAM `0x20004960` (pool `0x08011244`):

| Pin | Mode | Use | Evidence |
|-----|------|-----|----------|
| PE13 `PWM` | TIMER0 CH2 (device `pwm1`) | speed | `rt_device_find("pwm1")` (`0x0801128c`); PWM table below |
| PE3 (`0x43`) | output (`rt_pin_mode(0x43, 0)`) | direction: dir 0 writes 1, dir 1 writes 0 | `FUN_080110b2` (`L12930`). Named nowhere in the strings: *direction is inference* |
| PE4 `BRAK` (`0x44`) | open-drain output (mode 4), init 1 | 1 = brake on stop, 0 = released on run | `FUN_08011164`/`FUN_0801117e` write 0, `FUN_08011198` writes 1 (`L12985`-`L13017`) |
| PE11 `FG1` (`0x4b`) | input pull-up (mode 2), IRQ mode 1 | tacho, counted per edge | `rt_pin_attach_irq(0x4b, 1, 0x08010fdd)`; ISR `0x08010fdc` increments `+0x30`. Mode 1 = falling edge per RT-Thread's `PIN_IRQ_MODE_*` (*constant not looked up*) |

- **Calls.** `FUN_08011164(speed)` = EXTRUDE (brake off, dir 0), `FUN_0801117e(speed)` = RETRUDE
  (brake off, dir 1), `FUN_08011198()` = stop (brake on, speed 0). All set speed through
  `FUN_080110cc` (`L12941`): clamp to 255, `rt_pwm_set(pwm1, 2, 50000, (255 - (speed + trim)) *
  50000 / 255)` then `rt_pwm_enable` (`FUN_08019516` = command `0x1e02`, `FUN_08019488` = `0x1e00`,
  `L20155`, `L20099`). Speed 0 stops the speed timer and resets the stall counter `+0x3c` to 20.
- **Period 50000 ns (20 kHz).** The high time is `1 - out/255` of the period: the output is inverted
  relative to the speed value. With PWM mode 0 and polarity 0 (below) that makes the MS3791 PWM
  input active-low (*inference*).
- **Closed loop on FG1.** Soft timer `tim_rotational_speed_detect`, 40 ms periodic
  (`rt_tick_from_millisecond(0x28)` at `0x08010fe6`+, callback `0x08010e61`). Each tick
  (`0x08010e60`-`0x08010f44`):
  - rps = `delta_pulses * 1000.0 / 40.0 / 6.0` (`0x08011248`, `0x0801124c`, `vmov.f32 #6.0` at
    `0x08010e94`), stored at `+0x2c`;
  - with a non-zero target: target rps = `(speed + trim) * 50 / 255` (`0x08010ed8`-`0x08010eee`);
  - incremental PID `FUN_08006d20` (`L3515`) with kp 1.0, ki 0.75, kd 0.0 (RAM `0x20000548`, decoded
    `.data`), output clamped to 80..255 (`FUN_08006cec(80.0, 255.0)`, `0x0801103c`);
  - PWM pulse `(255 - out) * 50000 / 255` on channel 2 (`0x08010f00`-`0x08010f2a`).
  The `/6` means 6 FG pulses per motor revolution (*inference*).
- **Stall flag.** While the target is non-zero and rps is 0, `+0x3c` counts down from 20 per tick;
  `FUN_080111aa` reports the hub blocked at 0, i.e. after 20 x 40 ms = 800 ms without FG pulses
  (`0x08010eba`-`0x08010ed4`).
- **Overload flag.** When `+0x8e` is set (only during `FUN_08004104`, below), 56 PID outputs are kept
  in a ring buffer; 40 or more at 255 set `+0x8d` (`0x08010f46`-`0x08010fd2`; `MS3791 is overload`
  path in `FUN_080038aa`).
- **Feeder trim.** The feeder current PID calls `+0x6c` = `0x08011209` (`FUN_08011208`, `L13106`),
  which stores into the hub's `+0xbe` trim:
  - for a positive output, `(255 - speed) * out / 255`;
  - for a negative output, `speed * out / 255`.
  So the active feeder's current shifts the hub target speed (`0x08011236`-`0x08011242`; the
  negative-branch formula from the decompile, not rechecked).

**Role in the feed path.** The hub is the only motor that runs during the long pushes to the
toolhead (stages 1, 2, 4, 6, 7, PRINT-mode follow). Every distance check is on the measuring wheel.
The feeders only pull from the spool to the hub sensor and rewind. *Inference:* the wheel sits on the
single path behind the hub, since hub-only motion moves it.

### PWM driver table (decoded `.data`, `0x2000075c`, 5 x `0x60`)

Fields used by `FUN_0801b192` (`L21572`) and `FUN_0801b054`: `+0x44` timer index, `+0x48` GPIO port,
`+0x4c` pin mask, `+0x50` timer channel, `+0x54` name. Timer index to base:
`FUN_0801b128` (`L21524`, pool `0x0801b4c4`-`0x0801b4f4`) gives 0 = `0x40012C00`, 1 = `0x40000000`,
2 = `0x40000400`, 3 = `0x40000800`, 4 = `0x40000C00`, 7 = `0x40013400`. These are the image's own
constants and match the GD32F30x register map.

| Device | Timer | Port (`+0x48`) | Pin | Channel | Used by |
|--------|-------|----------------|-----|---------|---------|
| `pwm1` | TIMER0 | `0x40011800` (GPIOE) | 13 (PE13) | 2 | hub `PWM` |
| `pwm3` | TIMER3 | `0x40011400` (GPIOD) | 12 (PD12) | 0 | nothing (feeder D is GPIO) |
| `pwm4` | TIMER3 | GPIOD | 13 (PD13) | 1 | nothing |
| `pwm5` | TIMER3 | GPIOD | 15 (PD15) | 3 | nothing |
| `pwm8` | TIMER3 | GPIOD | 14 (PD14) | 2 | nothing |

- **Init.** `FUN_0801b578` (`L21679`) runs `timer_init` (`FUN_08023ad2`, `L27311`) on each used
  timer with prescaler `0x77` (119) into `+0x28` (PSC) and period 15999 into `+0x2C` (CAR).
  `FUN_0801b192` then sets, per channel: CHxCV = 7999 (`FUN_08023f62`: `+0x34/+0x38/+0x3C/+0x40`
  for CH0-CH3), output mode `0x60` in CHCTL0/1 (`FUN_08023f14`, `+0x18/+0x1C`), output disabled in
  CHCTL2 (`FUN_080240f2`, `+0x20`). Polarity comes from a local struct with that field 0
  (`L21715`-`L21720`).
- **Enable.** `FUN_0801b20c` (`L21607`) sets CHxEN (CHCTL2) and CCHP `+0x44` bit 15 (MOE,
  `FUN_08023cdc`). The log of the image in Renode shows
  `timer1: Unhandled write to offset 0x44 ... Main Output Enable (MOE)` (Renode's `timer1` at
  TIMER0's address, *inference*).
- **Runtime period.** The 50000 ns period is converted to PSC/CAR by the set routine around
  `0x0801b290`-`0x0801b38e` from the core clock (`FUN_08023142`); settled below ("Settled later", 1).
- **Remap.** The AFIO write in Renode, `0x070000C0` (`afio: Unhandled write to offset 0x4`, same log) has
  bits 7:6 set (TIMER0 full remap, which puts CH2 on PE13) and no TIMER3 remap bit. *That bit layout
  was not looked up; weak corroboration only.*

## 2. Feed inputs

Pin table at RAM `0x20000218` (pool `0x0800e9d4`, decoded `.data`), 10 words; all ten set to input
pull-up (`rt_pin_mode(pin, 2)`) by `0x0800e780` (component-init entry `0x0802d784`); read raw by
`FUN_0800e78c(i)` = `rt_pin_read(tab[i])` and `FUN_0800e79c(i)` = `rt_pin_read(tab[i + 4])`
(`L9922`, `L9934`). Low = switch made = filament present (`FUN_0800e81a` `L9975` counts pin 0 as
present; `GET_FILAMENT_SENSOR_STATE` `FUN_0800ec70` `L10470` reports `1 - pin`).

| Index | Pin | Self-test name (`FUN_0800731e`, `L3989`) | Role in the feed code |
|-------|-----|------------------------------------------|-----------------------|
| 0-3 | PD7, PD6, PD5, PD4 | `PIN_LIMIT_1`..`4` (with RED1..4 = PC6..PC9) | slot A-D material sensor (`FUN_0800e78c`) |
| 4-7 | PE10, PE9, PE8, PE7 | `PIN_LIMIT_8`, `7`, `6`, `5` (BLUE4..1) | slot A-D hub / connection sensor (`FUN_0800e79c`) |
| 8 | PD8 | `BUF_LIMIT_1` | buffer "full" when low |
| 9 | PD9 | `BUF_LIMIT_2` | buffer "empty" when low |

The self-test (`L4012`-`L4048`) prints `pin %d, pin %d` pairs `0x37/0x26`, `0x36/0x27`,
`0x35/0x28`, `0x34/0x29`, `0x47/0x17`, `0x48/0x14`, `0x49/0x15`, `0x4a/0x16`, `0x38/0x39` against
`PIN_LIMIT_1`..`8` and `BUF_LIMIT_1(in&out)/BUF_LIMIT_2(in&out)`, which fixes the name mapping.

| Input | Sampled | Gates |
|-------|---------|-------|
| Material sensor, slot `s` | polled: 5 consecutive 1 ms reads within 30 ms (`FUN_0800436a` via `FUN_08004460`, `L1281`); `FUN_0800e81a` single read; "presd" soft timer 20 ms with a 6-sample debounce (`FUN_08006414` `L3075`, timer created in `FUN_08006b50` `L3416`, callback pool `0x08006c90` = `0x08006415`) | stage 0 and `0x13` refuse an empty slot (EXTRUDE_ERR4 `0x08`); `0x11` refuses (RETRUDE_ERR4 `0x16`, RETRUDE_ERR5 `0x17`); insert edge queues pretension/preload (`slot%d insert filament`) when `FUN_080053b0` allows (state IDLE/PRELOAD and tighten-up enabled) |
| Hub sensor, slot `s` | polled every 10 ms, needs 10 consecutive equal reads (`FUN_0800e85a` `L10005`); every 20 ms, 5 consecutive "clear" (`FUN_080043cc` `L1209`); preload debounce 128 x 1 ms (`FUN_08005568`, `FUN_08005522`) | stage 0 phase 1 end (filament at hub, 7 s); MATERIAL retrude end (hub clear, 0.5-7 s); which slots to pull back before a load (`FUN_0800e7ae` `L9950`); FILAMENT_ERR test in PRINT (`FUN_0800e8e0` `L10085`) |
| Buffer PD8/PD9 | status `(1 - PD8) \| (1 - PD9) << 1` (`FUN_08011682` `L13295`); waits poll every 1 ms and need 10 consecutive matches (`FUN_080116a0` `L13309`, targets at RAM `0x20000558` = `02 01`: target 0 means status 2, target 1 means status 1); edge IRQs on both pins, mode 1, enabled only in PRINT mode (`FUN_080118f6` `L13379`, `FUN_0801192c` `L13393`, disabled by `FUN_0801171c`) | stage 6 end (full, 3 s); BUFFER retrude end (empty, 5 s); PRINT follow: PD9 IRQ `0x080116da` starts the hub forward at speed table `[2]` and prints `[%d]buffer free!`; PD8 IRQ `0x08011702` prints `buffer full!` and stops the hub |
| Measuring wheel (MT6826) | soft timer `mtt` 20 ms periodic (`0x0800b746`-`0x0800b758`, callback `0x0800b63f`): angle read over the bit-banged SPI, 15-bit (`FUN_0800ccfc` `L8375` returns the 16-bit word `>> 1`), unwrapped with a half-turn rule (`FUN_0800cdda` `L8440`, 32768 counts per turn from `FUN_0800ce86` `L8499`), position minus zero stored as float at `0x200001ac` | every feed distance and stall test via `FUN_0800b606` (`L7248`) = counts x `7.88641e-4` mm (`0x3a4ebcd3` at `0x0800b8b8`); feeding forward makes the reading fall (all forward tests use `start - now`) |
| Feeder current (IDET) | the feeder's 20 ms timer, 5-sample window (`FUN_0800fcdc` `L11983`) | steady flag `+0xa4` = 1 when max - min of 5 samples < 0.05 V (`0x3d4ccccd` at `0x0801009c`); first average sets bounds `avg + 0.2 V` (clamped 3.3 V) and `avg - 0.1 V` (clamped 0) (`0x080100a0`, `0x080100a8`); PID toward the bound (gains `.data` `0x20000264..6c` = 6.0, 160.0, 0.0 and `0x20000258..60` = 2.0, 8.0, 0.0, limits +-255 at `0x08010194`/`0x08010198`) feeds the hub trim |
| Motor block | `motor_blocked_detect_timer`, 100 ms periodic (`FUN_08003d62` `L711`, callback `0x080038ab` = `FUN_080038aa` `L577`) | bits = feeder `+0xa4` x4 and hub stall (`FUN_080111aa`) as bit 4, stored at `0x20003908`. After 1 s with reverse-detooth enabled (`0x20000004`), runs `FUN_08003610` once (`reverse detooth timeout, %dms`). After 10 s it latches bits at `0x20003907`, prints `motor blocked, MS3791=%d, at8236_0=%d, at8236_1=%d, at8236_2=%d, at8236_3=%d`, writes 44 bytes to EEPROM `0x80` and stops everything (`FUN_080035ea(0,1)`) |

- **Steady current = blocked.** `+0xa4` reads as "no commutation ripple, rotor stalled"
  (*inference*); the code only says the 5-sample spread is under 0.05 V.
- **`FUN_08003610`** (`L396`) sets `0x20000006` = 1 while it runs. Sequence: hub off; hub at 255 in
  the direction opposite to its last run (`DAT_080039d8` = `0x08011165`, `DAT_080039dc` =
  `0x0801117f`); 60 ms; feeder detooth; hub back to its previous direction and speed.

## 3. Host commands to motion

**Dispatcher.** `FUN_0800f27c` (`L10995`; the decompile is garbled by a TBB table, so all of this is
from disassembly).

- Frame bytes: `p[0]` address, `p[1]` LEN, `p[3]` command, `p[4..]` data.
- `cmd < 0x10` uses the TBB table at `0x0800f2b2` (`77 66 7c 87 b3 cb d5 f7 f0 ef ee ed ec eb ea
  e9`); `0x10`-`0x15` and `0x30`/`0x50` use compares at `0x0800f2a4`-`0x0800f364`.
- Each case first runs `FUN_0800ebc2(cmd, LEN, expected)`, which replies state 1 (PARAMS_ERR) on a
  length mismatch.
- Slot masks go through `FUN_0800eb88` (`L10344`): 1/2/4/8 give index 0-3, 0 gives index 4 only
  when allowed, anything else replies state 1. The index lands in `0x20000240`, or `0x20000242` for
  `0x06`/`0x0B`.
- Replies come from `FUN_0800eaf2(cmd, state, data, n)` (`L10281`): `F7 addr n+3 state cmd data crc`.

State bytes use the host table (`tests/recorded/box_wrapper.surface.txt:85`): OK 0, PARAMS_ERR 1,
CRC_ERR 2, STATE_ERR 3, EXTRUDE_ERR1 5, ERR4 8, ERR5 9, ERR6 `0x0A`, ERR7 `0x0B`, ERR8 `0x0C`,
ERR10 `0x0D`, ERR9 `0x0E`, RETRUDE_ERR1 `0x13`, ERR2 `0x14`, ERR3 `0x15`, ERR4 `0x16`, ERR5 `0x17`,
ERR6 `0x19`, ERR7 `0x1A`, MOTOR_LOAD_ERR `0x22`, UPDATE_STATE `0x30`, FILAMENT_ERR `0x50`,
SPEED_ERR `0x51`, ENWIND_ERR `0x52`.

**Box state.** RAM `0x200037d2`: 0 IDLE, 1 PRELOAD, 2 PRINT, 3 RELOAD, 4 ERROR, 5 TEST (names
`FUN_0800fa0c` `L11912`); error code at `0x200037d3`. `FUN_08003e60(code)` (`L805`) after a handler
does one of two things:

- code 0: back to IDLE (`FUN_08003e2c`);
- any code but 1 or 3: state ERROR with that code (`FUN_08003e3a` `L786`).

GET_BOX_STATE (`0x0A`, `FUN_0800ed26` `L10564`) then replies with the error code as its state byte
while the state is ERROR. SET_BOX_MODE IDLE (`0x04`, `FUN_0800f014` `L10749`) clears it.

**Speed table.** RAM `0x200037e2`, defaults from `FUN_08003d62` (`L711`, base `0x2000374c` +
`0x97..0x9d`); `[1]`, `[6]`, `[2]`, `[7]` are writable by `0x09` SET_MOTOR_SPEED (`FUN_0800ecd2`
`L10517`):

| Index | Default | Use |
|-------|---------|-----|
| `[1]` | 255 | feeder forward |
| `[2]` | 100 | hub forward (`0x07` EXTRUDE, stage 2, stage 6, PRINT follow) |
| `[3]` | 200 | hub forward for stages 0 (end), 1, 4 and `0x12` |
| `[4]` | 150 | hub forward stage 7 |
| `[5]` | 155 | hub forward while feeding to the hub sensor |
| `[6]` | 255 | feeder rewind |
| `[7]` | 80 | hub reverse |

The table pointer is read from `.data` `0x20000014` and `0x2000024c` (both decoded as `0x200037e2`).
Stage 4/6/7 read it through `*(0x20000bb4)`, the same table ("Settled later", 2).

### `0x10` EXTRUDE_PROCESS: case `0x0800f59c`, handler `FUN_080045c6` (`L1345`)

LEN must be 6: data is slot, stage, extrude, i.e. the host's `version: 1` frame. A `version: 0` frame
(LEN 5) gets PARAMS_ERR. Mask 0 is refused (state 1). The stage TBB is at `0x080045fc` (`04 0e 16 1c
23 34 7e 86`). Stage 8 or more prints `illegal data` and **sends no reply** (`0x080045f4`,
`0x08004728`).

| Stage | Code | Actuators | Ends on | Reply state |
|-------|------|-----------|---------|-------------|
| 0 | `FUN_080044ce` (`L1324`), reply data 1 byte = box state | see below | see below | 0, 3, 5, 8, 9 or a pull-back code |
| 1 | `FUN_08003e74` (`L836`) | hub `[3]` | wheel stalls 500 ms (25 x 20 ms with < 0.01 mm) or 25 s: prints `feeding stop, odometer not change`, result 0; fed > 3000 mm: `0x0B` | 0 / `0x0B` |
| 2 | `FUN_08003efa(0)` (`L882`) | hub `[2]` | 3 x 1 s checks for >= 5 mm (`0x40a00000` at `0x080040c4`); none: hub stop, `0x0A`; else continues as stage 1 | 0 / `0x0A` / `0x0B` |
| 3 | `0x08004634` | none | immediate | 0 |
| 4 | `0x08004642`: reply OK first, then `FUN_08025c4e` (`L29087`) | hub `[3]` | see below; result kept at `0x20000008` | OK at once; later replies from inside the loop |
| 5 | `0x08004664` | none | immediate | state = `0x20000008` (then cleared), data 4 bytes = wheel mm as big-endian float; prints `stage6: %d.%02dmm` |
| 6 | `FUN_08025d96` (`L29190`) | hub `[2]` unless the buffer is already full | buffer full (10 x 1 ms) within 15 ms, else hub on and up to 3000 ms | 0 (`feeding stop, buffer full`) / `0x0D` (`feeding timeout, buffer not full`) |
| 7 | `FUN_08025dea(extrude)` (`L29216`) | hub `[4]` | `start - now > extrude` mm within 15 x 20 ms; after 300 ms success if `>= 0.5 x extrude` (double compare `0x08025e66`-`0x08025e8a`, `0x3fe0000000000000`) | 0 / `0x0E` (`feeding stop, feed extruder timeout!`) |

**Stage 0** = `FUN_08004460` + `FUN_08004326` + `FUN_08004104`:

1. **Checks** (`L1281`). State must be IDLE, else `err status = %d` and state 3. Pretension must not
   be running, else `pretension now, not allow feeding!` and 3. State is set to RELOAD. The material
   sensor must read present within 30 ms, else `0x08` (EXTRUDE_ERR4). Every other slot with
   filament at its hub sensor is pulled back first by MATERIAL retrude (`FUN_0800e7ae`); a failure
   returns that code and leaves the slot index in `0x20000242`.
2. **Spool to hub** (`FUN_080042a8(s, 0)` `L1100`). Feeder `s` forward `[1]` plus hub forward `[5]`
   (`FUN_08004144` `L1002`) until the hub sensor reads present (10 x 10 ms), at most 7 s. On timeout
   everything stops and the result is `0x05` (EXTRUDE_ERR1).
3. **Wheel check** (`FUN_08004190(s, 0)` `L1028`). The wheel must fall by at least 20 mm within
   100 x 20 ms. The compare is unsigned on the float bits against `0xc1a00000` = -20.0
   (`0x080041f0`-`0x080041f6`, `0x08004282`-`0x08004288`). Pass: hub and feeder `s` stop. Fail:
   all stop, `0x09` (EXTRUDE_ERR5).
4. **Push into the tube** (`FUN_08004104` `L968`). Hub alone at `[3]` with the overload monitor on,
   for 3200 ms, then in 10 ms steps while `0x20000006` = 1 (a detooth in progress); then stop.
   `0x20000004` = 1 during this phase arms the reverse-detooth reaction (`FUN_080044ce`).

**Stage 4 loop** (`FUN_08025c4e`, disassembly `0x08025c4e`-`0x08025d94`), every 20 ms:

- reads the wheel, then polls the UART itself (`FUN_08025eb2` `L29282`). A 9-byte frame
  `F7 addr LEN state 10 slot stage ext crc` addressed to this box with stage 5 or 6 is recognised
  (`FUN_08025c18` `L29062`). Stage 5 is answered in place (OK + wheel float); a CRC mismatch gets
  CRC_ERR (2); other bytes are drained in 128-byte reads and dropped (*inference: heartbeats get no
  reply during stage 4*);
- `start - now > 3000` mm (`0x453b8000`, signed compare of float bits): hub stop, `0x0B`
  (EXTRUDE_ERR7);
- forward step < 0.01 mm (`0x3c23d70a`; a negative step counts too) for 25 consecutive passes:
  `feeding 500ms timeout, odometer not change`, hub stop, `0x0C` (EXTRUDE_ERR8);
- 1250 passes: `feeding 25s timeout`, hub stop, `0x0A` (EXTRUDE_ERR6);
- stage 6 frame: `stage 7: enter buffer_check`, wait for buffer full up to 3000 ms, hub stop. The
  stage 6 frame is answered there: 0 (`feeding stop, buffer full`) or `0x0D` (`feeding timeout,
  buffer not full`). The loop then returns 0, so the outer `FUN_08003e60(0)` puts the box back to
  IDLE even after `0x0D`.

The host's `extrude_process_stage7` sends this firmware stage 6, and its `box_extrude_material_stage8`
sends stage 7 (`notes/protocol/box_wrapper.md` 842-858), so EXTRUDE_ERR10 can only come from the
buffer check and EXTRUDE_ERR9 only from stage 7.

### `0x11` RETRUDE_PROCESS: case `0x0800f606`, handler `FUN_08004d90` (`L1864`)

LEN 5: slot (mask 0 allowed, index 4 = every slot whose hub sensor shows filament), trigger 0 BUFFER
or 1 MATERIAL. For MATERIAL the case first calls `FUN_0800d9b8(slot)` (`L9360`), which stores the
negated wheel reading and a tick into a per-slot record at `DAT_0800dc08 + slot * 100`
(*inference: for the remaining-length estimate*).

- **Precheck** `FUN_08004d4a` (`L1834`). State must be IDLE or PRELOAD, else `err status 1 = %d` and
  3 (STATE_ERR). The slot must have material (any slot for mask 0), else state ERROR with code
  `0x16` and reply `0x16` (RETRUDE_ERR4).
- Then state RELOAD and `FUN_08004cd0` (`L1780`); an unknown trigger gives `illegal data` and 1.
  The reply is `0x11` with the result after `FUN_08003e60`.

**BUFFER** (`FUN_08004c9a` `L1761`):

1. Feeder `s` detooth pulse (`FUN_0800d226(s, 1)`).
2. Hub reverse `[7]` until buffer status 2 ("empty"), at most 5000 ms (`FUN_080116a0(0, 5000)`).
3. Hub stop. Timeout gives `0x13` (RETRUDE_ERR1).

**MATERIAL** (`FUN_08004c5a` `L1735`):

1. **Check.** Material sensor present, else `0x17` (RETRUDE_ERR5).
2. **Pull back to the wheel** (`FUN_0800494e(s, 0)` `L1629`, function name `pull_back_hub`).
   `FUN_08004160` (`L1014`) clears the block latch, detooths, runs the hub reverse `[7]` and, 200 ms
   later, feeder `s` reverse `[6]`. Then every 20 ms, up to 2000 passes (40 s):
   - hub sensor clear for 5 passes: done (`already pull back odometer`);
   - wheel not rising (step < 0.01 mm, same compare pattern as stage 4, not rechecked here) for 150
     passes while the hub is not flagged blocked: done as well;
   - motor-block latch `0x20003907` set: `pull_back_hub motor block, state=%02x`, all stop, `0x19`
     (RETRUDE_ERR6);
   - 2000 passes: `pull back odometer timeout`, all stop, `0x1A` (RETRUDE_ERR7).

   The retry branch (`pull back odometer retry:%d`) runs only in mode 1, which the host path does
   not use.
3. **Clear the hub sensor** (`FUN_08004884(s, 0)` `L1566`).
   - If the hub sensor still shows filament: wait up to 7 s for 10 clear reads. Pass:
     `already pull back hub PE`, 300 ms, hub and feeder stop, 0. Fail: `pull back hub PE timeout`,
     all stop, `0x14` (RETRUDE_ERR2).
   - If it is already clear: stop, check 0.5 s, and fall into the 7 s wait if it reappears.

### `0x13` EXTRUDE_PROCESS_MODEL2: case `0x0800f640`, handler `FUN_08004dc2` (`L1884`)

- Expects LEN **4** (slot only). The host's `communication_extrude2_process` sends slot + trigger
  (`[a] 05 FF 13 [slot] [trig]`, `box_wrapper.decode.g3.md` 891), LEN 5, so the box answers
  PARAMS_ERR (1) to every host frame (`0x0800f642`-`0x0800f646`).
- A LEN 4 frame runs stage 0 parts 1 and 2 (`FUN_08004460`, `FUN_08004326`), then stage 1
  (`FUN_08003e74`) and replies `0x13` with the result.

### `0x06` / `0x07` motor actions

**`0x07` CTRL_CONNECTION_MOTOR_ACTION** (hub): case `0x0800f4a0`, `FUN_0800ec26` (`L10431`), LEN 4.

- Only in IDLE; otherwise reply 3 with 1 data byte, the state.
- Action 1 EXTRUDE runs the hub forward `[2]` (100), 2 RETRUDE runs it reverse `[7]` (80), 0 STOP
  stops it; anything else gives 1.
- The reply is immediate, and the hub runs until STOP. No timeout except the 10 s motor-block stop.

**`0x06` CTRL_MATERIAL_MOTOR_ACTION** (feeder): case `0x0800f45c`, `FUN_0800ebda` (`L10391`), LEN 5.

- The slot check passes `r7` instead of `p[4]` (`0x0800f470` `mov r0, r7`). In this function `r7`
  is the caller's, which `FUN_0800f880` set to `rt_tick_get()` at the last received byte
  (`0x0800f8a2`-`0x0800f8a6`), and the check compares the whole word: from 9 ms after boot the reply
  is always 1 (rechecked; `notes/issues/cfs_firmware.md`).
- If it passed: IDLE only (else 3); action 1 = feeder forward `[1]`, 2 = rewind `[6]`, 0 = stop all
  feeders.
- The host has no sender for `0x06` (only `Box_cmd` key `CTRL_MATERIAL_MOTOR_ACTION`).

### `0x0D` SET_PRE_LOADING: case `0x0800f538`, `FUN_0800f0da` (`L10826`)

LEN 5: mask, action. The host map is `CLOSE` 0, `OPEN` 1, `RUN` 2, `TIGHT` 3
(`notes/protocol/box_wrapper.md` 1134).

- **0** clears the byte `0x20000025` (`FUN_08005376`); **1** sets it (`FUN_0800536e`, also run at
  the end of `main`). Both reply 0. *Inference:* that byte is the preload enable, matching the
  host's `CLOSE`/`OPEN`.
- **2/3** run `FUN_08004ec4(mask, 1/0)` (`L1929`), synchronously in the RS485 thread:
  - precheck as `0x11` with mask 0 (`0x16` or 3);
  - in PRELOAD, wait up to 180 x 1 s for the running preload; in IDLE, MATERIAL-retrude every slot
    loaded to the hub (its error is returned);
  - then for each masked slot whose material sensor never reads empty within 20 ms,
    `FUN_08004e80(slot, run)` (`L1901`): prints `forced_preloading %d`, hands the slot to the
    preload thread, waits 5 s, then up to 180 x 1 s for it to finish.
- Unknown action: 1.
- **Preload thread motion** (thread `preload`, entry `0x0800666a`, state machine `FUN_080064b8`
  `L3129`):
  - "pretension" `FUN_080055b0` (`L2429`, rechecked in disassembly `0x080055b0`-`0x0800561a`) does
    3 cycles of: feeder forward 255 until the hub sensor shows filament (debounced 128 x 1 ms,
    10 s timeout, `pretension hub insert fil detect timeout`), stop with detooth, feeder reverse 255
    until clear (10 s, `pretension hub pullout fil detect timeout`), stop;
  - then `STATE_CHECK_HUB` and, with RFID, `margin_estimation_and_read_rfid` (`FUN_080056ea`), not
    decoded.

### `0x0E` MEASURING_WHEEL: case `0x0800f55c`, `FUN_0800efc6` (`L10711`)

LEN 4.

- Action 0 CLEAN: re-zero (`FUN_0800b794`: zero = current turns/angle, float = 0.0), reply 0.
- Action 1 GET: reply 0 with 4 bytes, the wheel float in mm, big-endian.
- Other actions: 1.
- No motion.

### `0x0F` TIGHTEN_UP_ENABLE: case `0x0800f572`

LEN 4.

- Value 0 or 1 is stored at `0x200037d8` and the reply is 0; above 1 the reply is 1.
- 0 (host `ENABLE`) lets `FUN_080053b0` (`L2190`) queue pretension on a slot-insert edge in IDLE or
  PRELOAD; 1 blocks it. No direct motion.
- FILAMENT_ERR in GET_BOX_STATE sets a different flag, `0x2000390c` (below), not this one.

### `0x05` GET_BUFFER_STATE: case `0x0800f448`, `FUN_0800f0c2`

- LEN 3 (`FUN_0800ebc2(5, LEN, 3)` at `0x0800f448`-`0x0800f44e`).
- The reply is state 0 with one byte, the buffer status `FUN_08011682`: `(1 - PD8) | (1 - PD9) << 1`,
  so 0 middle, 1 full, 2 empty, 3 both (`0x0800f0c4`-`0x0800f0d4`, `0x08011682`-`0x0801169e`).
- One read of each pin, without the 10-match debounce of the feed waits (section 2).
- No motion.

### PRINT mode follow and the `0x50`-`0x52` states (no command, but they are the feed's error path)

SET_BOX_MODE PRINT (`FUN_0800f014(0)`) does three things:

- state PRINT, buffer IRQs on;
- hub forward `[2]` if the buffer reads empty, stop if full;
- `FUN_0800d8ac(slot)`.

Thread `print_check` (entry `0x0801173a`, disassembly `0x0801173a`-`0x080118f4`) runs every 100 ms
while the "buffer free" flag `0x20000554` is set (PD9 IRQ):

- **Feeder assist.** With 5 s left of a 10 s budget it starts feeder `s` forward 255 and the hub at
  180 (`[%d] ch[%d] printf feeder start`). It stops the feeder after 1 s
  (`[%d] ch[%d] printf feeder stop`).
- **Budget out** (10 s without PD8 "full"). It prints
  `odom first:%d.%02dmm,now=%d.%02dmm,diff:%d.%02dmm`, then:
  - fed < 5 mm (`0x40a00000` at `0x08011a00`) and `0x2000390c` = 0: `err 0x52!--1`, ERROR `0x52`
    ENWIND_ERR, hub stop, IRQs off;
  - fed >= 40 mm (`0x42200000` at `0x08011a18`), or 3 or more free events (`0x20000556`):
    `err 0x51`, ERROR `0x51` SPEED_ERR, hub stop, IRQs off;
  - otherwise: hub stop only.

GET_BOX_STATE (`FUN_0800ed26` `L10564`):

- in PRINT it reports `0x50` FILAMENT_ERR when the active slot's material or hub sensor reads empty
  (`FUN_0800e8e0` `L10085`, two 20 ms windows each) and sets `0x2000390c`, which suppresses ENWIND;
- in ERROR it reports the stored code (`0x51`/`0x52`/feed codes).

That is how SPEED_ERR and ENWIND_ERR reach the host.

### Extra: `0x12` (not in the host's `Box_cmd`), `FUN_080047f6` (`L1526`)

LEN 8: slot, mode, speed, feed (2 bytes).

- Mode 0 = stage 0 parts 1-2.
- Mode 1 = `FUN_0800472c` (`L1455`): hub `[3]` (the speed byte is only printed,
  `%s mode: %d, speed:%d, feed:%dmm`) until `start - now > min(feed, 3000)` mm
  (`feeding dist arrival`), a 2 s stall (100 x 20 ms, `feeding stop, odometer not change`) or 25 s;
  always state 0.

## 4. Timing, speeds, distances

| Item | Value | Where |
|------|-------|-------|
| RT tick | 1 ms (`rt_tick_from_millisecond(ms)` = `ms`) | `FUN_0801d536` (`L23012`) |
| Wheel sample | 20 ms soft timer | `0x0800b746` |
| Wheel scale | `7.88641e-4` mm/count (`0x3a4ebcd3`), 32768 counts/turn: 25.84 mm/turn (arithmetic), about 8.23 mm diameter (*inference*) | `0x0800b8b8`, `FUN_0800ce86` |
| Wheel unwrap limit | half a turn per 20 ms, so under about 646 mm/s (*arithmetic*) | `FUN_0800cdda` |
| Hub speed loop | 40 ms; target rps = `(speed + trim) * 50 / 255` (255 = 50 rps; `[2]` 100 = 19.6, `[3]` 200 = 39.2, `[4]` 150 = 29.4, `[5]` 155 = 30.4, `[7]` 80 = 15.7, assist 180 = 35.3 rps) | `0x08010ed8` |
| Hub PWM | 20 kHz (50000 ns), inverted duty, PID out 80..255 | `FUN_080110cc`, `0x0801103c` |
| Hub stall | 800 ms without FG pulses | `0x08010eba` |
| Feeder current loop | 20 ms timer, 5-sample window, 0.05 V steady band | `FUN_0800fcdc` |
| Feeder drive | GPIO on/brake per direction; detooth = 200 ms wait + 30 ms opposite at 255 | `FUN_08010054`, `FUN_0800d226` |
| Motor-block monitor | 100 ms; reaction after 1 s, latch and full stop after 10 s | `FUN_080038aa` |
| Detooth re-enable timer | one-shot 11100 ms (`0x2b5c`, flag 4) | `FUN_08003d62` |
| Feed loops (stages 1, 4, 7, `0x12`) | 20 ms `rt_thread_mdelay` | `0x08025c76` etc. |
| Feed limits | 3000 mm per stage 1/4 push; stall 0.01 mm per 20 ms; stage 4: 500 ms stall, 25 s cap; stage 7: 300 ms, 50 % fallback | above |
| Stage 0 | hub sensor <= 7 s; wheel -20 mm <= 2 s; tube push 3.2 s; plus up to 30 ms material check and any other-slot pull-backs (each up to 40 s + 7 s) | `L1100`, `L1028`, `L968` |
| Buffer waits | stage 6: 3 s; BUFFER retrude: 5 s; 1 ms polls, 10 matches | `FUN_080116a0` |
| Retrude | pull-back <= 40 s (2000 x 20 ms), stall-done 3 s, hub clear <= 7 s | `L1629`, `L1566` |
| PRINT follow | 100 ms; assist at 5 s, budget 10 s; ENWIND < 5 mm, SPEED >= 40 mm | `0x0801173a` |
| Pretension | 3 cycles of in/out to the hub sensor, 10 s each way | `FUN_080055b0` |
| Presd debounce | 6 x 20 ms on the material sensor | `FUN_08006b50` |

Host timeouts against these (`box_wrapper.surface.txt:83`): EXTRUDE_PROCESS 15 s, RETRUDE_PROCESS
150 s. Stage 0 alone can need up to about 12.2 s plus pull-backs, so with another slot loaded at the
hub it can exceed 15 s (*arithmetic from the bounds above*).

## Settled later

Four questions that were open at first, settled from the image.

### 1. Hub PWM timing

#### Answer

Every `rt_pwm_set(pwm1, 2, 50000, pulse)` leaves TIMER0 (`0x40012C00`) at:

| Register | Offset | Value |
|----------|--------|-------|
| PSC | `+0x28` | **0** |
| CAR | `+0x2C` | **5999** |
| CH2CV | `+0x3C` | `clamp(2, 6000, floor(pulse * 120 / 1000))` |
| CNT | `+0x24` | 0 |
| SWEVG | `+0x14` | UPG set twice (after PSC, and last) |

- **Timer clock.** It reads CK_SYS = 120 MHz.
- **Pulse.** The hub's pulse is `floor((255 - out) * 50000 / 255)` ns. `out` is the speed (start) or
  the PID output, 80..255 (loop).
- **CV from out.** So `CH2CV = floor(floor((255 - out) * 50000 / 255) * 120 / 1000)`, about
  `(255 - out) * 23.53`.
- **Out from CV.** `out = 255 - CH2CV * 255 / 6000` (within 1 count of truncation).
- **High fraction.** In PWM mode 0 with polarity 0, the high fraction is `CH2CV / 6000`. *The
  timer's rule, not looked up:* the output is active while CNT < CV.

| out | pulse (ns) | CH2CV | high fraction |
|-----|-----------|-------|---------------|
| 0 (stop, `FUN_080110cc(0)`) | 50000 | 6000 | 100 % |
| 80 (PID floor) | 34313 | 4117 | 68.6 % |
| 100 | 30392 | 3647 | 60.8 % |
| 200 | 10784 | 1294 | 21.6 % |
| 255 | 0 | 0, clamped to **2** | 0.03 % |

#### Evidence

**Control path.**

- `rt_pwm_set` (`FUN_08019516`, `L20155`) fills `{channel, period, pulse}` and calls
  `rt_device_control(dev, 0x1e02, &cfg)`.
- The driver control `0x0801b394` takes `user_data` from `dev+0x3c`, then dispatches:
  - `0x1e00` enable, `0x1e01` disable (`0x0801b20c`, r2 = 1/0);
  - `0x1e02` set (`0x0801b28e`), `0x1e03` get (`0x0801b5e0`);
  - anything else returns 5 (`0x0801b3b0`).
- So `rt_pwm_enable`'s preliminary `0x1e04`/`0x1e05` (`L20099`) is a no-op here.
- `user_data` is the PWM entry + `0x44`: `rt_device_pwm_register(entry, entry+0x54, ops, entry+0x44)`
  at `0x0801b3fc`-`0x0801b408`.
- The ops struct lives in `.data` at `0x20000758`. The pool `0x0801b510` holds `0x2000075c`, and the
  code passes it minus 4. Its control word `0x0801b395` is in the decoded data.

**Set routine `0x0801b28e`-`0x0801b392`** (r6 = user_data, sl = cfg):

1. `gpio_init(port +0x48, 0x18, 3, pin +0x4c)` (`0x0801b296`-`0x0801b29e`). Then a remap chosen by
   byte `+0x5c`: 1 gives `0x1000`; 2 gives `[0x0801b514]` = `0x001600c0` (`0x0801b2a2`-`0x0801b2b8`).
   *Inference:* that is TIMER0 full remap, matching the AFIO value of section 1. The decoded data has 2 at
   `0x200007b8`.
2. `q = CK_SYS / 1000000`: `FUN_08023142(0)`, then a 64-bit divide by `[0x0801b518]` = `0x000f4240`
   (`0x0801b2be`-`0x0801b2ca`; `0x080264c8` is the unsigned 64-bit divide).
3. `ticks = period * q / 1000` (`umull`/`mla` at `0x0801b2d4`-`0x0801b2de`, divide by
   `fp = 1000`).
4. `psc1 = ticks / 65535 + 1` (32-bit `udiv` on the low word, `0x0801b2f2`-`0x0801b2f8`).
5. `n = ticks / psc1` (`0x0801b2fe`).
6. `FUN_08023bac(timer, psc1 - 1, 0)` writes PSC and, with mode 0, sets SWEVG bit 0
   (`0x08023bac`-`0x08023bb8`).
7. `n = max(n, 3)`; `FUN_08023bc0(timer, n - 1)` writes CAR (`0x0801b316`-`0x0801b328`,
   `0x08023bc0`).
8. `cv = pulse * q / psc1 / 1000` (`0x0801b32c`-`0x0801b34a`). If `cv < 2` it becomes 2; if
   `cv > n` it becomes `n` (`0x0801b350`-`0x0801b35c`).
9. `FUN_08023f62(timer, cfg.channel, cv)`: channel 0..3 go to `+0x34/+0x38/+0x3C/+0x40`
   (`0x08023f62`-`0x08023f7e`). The routine uses `cfg.channel`, not the entry's channel field.
10. `FUN_08023bc4(timer, 0)` writes CNT (`0x08023bc4`). `FUN_08023c7a(timer, 1)` sets SWEVG UPG
    (`0x08023c7a`).

**The hub calls.** Both pass `r1 = 2`, `r2 = 50000`:

- `FUN_080110cc`: pulse `(255 - (speed + trim)) * 50000 / 255`, signed `sdiv` (`0x080110d8`-`0x08011106`).
- The 40 ms loop: pulse `(255 - out) * 50000 / 255` with `out` from `vcvt.u32` and `uxth`
  (`0x08010f00`-`0x08010f1e`).

With `q = 120`: ticks = 6000, psc1 = 1, CAR = 5999, `cv = pulse * 120 / 1000`.

**`FUN_08023142` = the RCU clock getter** (`0x08023142`-`0x0802321e`, `L26750`).

- **Argument.** 0 returns CK_SYS. 1, 2 and 3 return AHB, APB1 and APB2. The drv_pwm set and get
  routines pass 0 (`0x0801b2bc`; `L21739`).
- **Registers read.** All in the RCU at `0x40021000`:
  - `RCU_CFG0` (`+0x04`): bits 3:2 (system-clock status); bit 16 (PLL source); bit 17 (HXTAL /2
    predivider); bits 21:18 plus bit 27 and bit 30 (PLL multiplier, bit 27 = +16, bit 30 = +32);
    bits 7:4, 10:8 and 13:11 (AHB, APB1, APB2 prescalers);
  - `RCU_CFG1` (`+0x2C`): bit 30 (PLL pre-source IRC48M).
- **Constants.** Pool `0x08023220`-`0x0802323c`: `0x40021000`; the AHB shift table `00 x8, 1 2 3 4 6 7 8 9`;
  the APB shift table `0 0 0 0 1 2 3 4`; 8000000 (`0x007a1200`, used for IRC8M and HXTAL alike);
  4000000; 48000000.
- **Multiplier rule.** `m < 15 ? m + 2 : m + 1`, capped at 63 (`0x080231be`-`0x080231d4`).
- **Predivider.** With bit 17 set, the source is the constant 4 MHz whatever the PLL source
  (`0x08023196`-`0x080231a2`).

**This image's clock setup.** Reset handler `0x0801a968` calls `SystemInit` `0x08022796`
(`[0x0801a990]` = `0x08022797`), which zeroes `CFG0` and `CFG1` (`0x080227c6`, `0x080227c8`).
It then tail-calls `0x080226ec`:

- HXTAL on, waits for it ready, hangs if not (`0x080226ec`-`0x08022710`);
- PMU clock on, `PMU_CTL |= 0xC000` (`0x08022712`-`0x08022722`);
- AHB /1, APB2 /1, APB1 /2 (`CFG0 |= 0x400`, `0x0802272c`-`0x08022732`);
- `CFG0 |= 0x30000` (PLL from HXTAL, predivider /2); the PLL multiplier field is cleared with
  `0xb7c3ffff` and set with `0x08340000`, which gives field `0x1D` = 29, so x30
  (`0x08022734`-`0x08022752`);
- PLL on, high-drive mode, system clock = PLL, waits for the switch (`0x08022754`-`0x08022792`).

So CK_SYS = 8 MHz / 2 * 30 = **120 MHz**. AHB = APB2 = 120 MHz, APB1 = 60 MHz.

- **Cross-check.** The initial `.data` value of `SystemCoreClock` decodes to `0x07270e00` =
  120000000 (section 2, output `0xb88`). `0x20000b88` is the variable `SystemCoreClockUpdate`
  (`0x080227e4`) writes, through pool `0x08022898`.
- **No later reconfiguration.** No code outside the RCU library (`0x08022e00`-`0x08022fff`) calls its
  `CFG0`/`CFG1` writers (`0x08022e14`, `0x08022ee8`-`0x08022fc0`). Objdump of the whole code range,
  grepped for `bl`/`b` to those targets, gives nothing.

**Clock basis.** The driver bases the period on CK_SYS, not on a timer clock.

- TIMER0 sits on APB2 with prescaler /1. *By GD32's rule, not looked up,* its clock is then CK_APB2 =
  120 MHz, the same as CK_SYS.
- So the programmed period is 6000 / 120 MHz = 50 us, 20 kHz.
- Whatever clock a model gives TIMER0, the duty is `CH2CV / (CAR + 1)`.

#### PE3 (pin `0x43`)

**Code references.** Pin `0x43` appears in code only as:

- `0x08010ffa`: `rt_pin_mode(0x43, 0)`, output;
- `0x08011002`: `rt_pin_write(0x43, 0)` in the hub init `FUN_08010fe6`;
- `0x080110be`: `FUN_080110b2(dir)` writes `dir == 0 ? 1 : 0` and stores `dir` at `+0xb8`.

Search: objdump of `0x08003000`-`0x0802db6c`, grepped for `mov(s|.w) rN, #67` followed by a call to
`rt_pin_mode`/`rt_pin_write`/`rt_pin_read` (`0x08018ec4`/`eec`/`f14`). No `rt_pin_read(0x43)` and no
IRQ attach exist. The only GPIOE base literals are the pin driver's PE0-PE15 table
(`0x0802b160`-`0x0802b250`).

**Callers of `FUN_080110b2`** (all of them):

- `0x08011172`, EXTRUDE `FUN_08011164`, `dir` 0;
- `0x0801118c`, RETRUDE `FUN_0801117e`, `dir` 1;
- `0x08011360`, the shell command `MS3791_test` (`0x08011330`).

**Naming.**

- **Shell entry.** The command's table entry at `0x0802d920` is name `MS3791_test` (`0x0802d55b`),
  usage `MS3791_test[dir][speed]` (`0x0802d567`), function `0x08011331`.
- **Argument flow.** It parses `argv[1]` as dir and `argv[2]` as speed, defaults 0 and 128
  (`0x08011332`-`0x0801134a`), and prints `MS3791_test speed=%d dir=%d` (`0x08011548`).
- **Pin write.** It releases the brake (`rt_pin_write(0x44, 0)`), calls `FUN_080110b2(dir)`, then
  `FUN_080110cc(speed)` (`0x08011356`-`0x08011366`).
- **Firmware's word.** So the value written to PE3 is what the firmware calls the MS3791 "dir".
- **Debug labels.** The stored dir is copied to the debug record `0x20003778 + 0x29` at hub start
  (`0x0801112c`-`0x0801112e`). `FUN_08003726` prints it as `hub_dir=%s`: 0 gives `in`, 1 gives `out`
  (`0x0800388c`-`0x08003896`; `L570`; strings `0x080039e4` `in`, `0x080039e0` `out`, `0x08003bd8`).
  The same labels appear in `hub reverse update [dir:%s, speed:%d]` (`L439`).

**Not named anywhere.**

- The BLDC self-test strings are `FG1:PE11`, `PWM:PE13`, `BRAK:PE4` (`0x08007f94`-`0x08007fac`), with
  no PE3.
- The test runs the hub both ways at 80 for 1 s (`FUN_0801136e(dir, 1000)`, `0x0801136e`-`0x08011396`;
  `L4216`). It checks only FG rps and the brake (`FUN_08011398`), so a dead PE3 would pass.

**Stays open.** Which PE3 level turns the motor which way is a board/MS3791 fact; the image only says
dir 0 = PE3 high = EXTRUDE (`in`), dir 1 = PE3 low = RETRUDE (`out`). The init level is low (the
RETRUDE level) with the brake on.

### 2. Speed-table pointer `0x20000bb4`

#### Answer

`0x20000bb4` = **`0x200037e2`** after the RW init: the same table as `0x20000014` and `0x2000024c`.

- **The word before.** `0x20000bb0` = `0x200037e1`, the byte before the table.
- **Its use.** The stage-4 frame parser reads `*(0x200037e1)` next to frame byte 1
  (`0x08025c1c`-`0x08025c22`). *Inference:* that byte is this box's bus address.
- **Stage speeds.** Stage 4 uses `[3]` (`0x08025c5a`-`0x08025c5e`), stage 6 `[2]` (`0x08025da2`-`0x08025da6`)
  and stage 7 `[4]` (`0x08025dfe`-`0x08025e00`). Defaults are 200, 100 and 150 per the speed table (section 3).

**No runtime writer found.**

- No pool word equals `0x20000bb4`. A grep for `[\x80-\xc3]\x0b\x00\x20` finds pool words for
  `0x20000b88` (x2), `b90`, `ba4` (x2), `bb0`, `bb8`, `bbc` and `bc0`.
- The only `0x20000bb0` literal (`0x08025f20`) has four users: `0x08025c1c`, `0x08025c50`,
  `0x08025da2` and `0x08025df8`. All four only load.
- The neighbours do not reach `0xbb4`:
  - `0x20000b88` is `SystemCoreClock`;
  - `0x20000b90` is stored as a pointer (`0x08024d38`-`0x08024d4c`);
  - `0x20000ba4` is used at `+4`/`+8` (`0x08024ea8`-`0x08024ee6`);
  - `0x20000bb8`/`bbc`/`bc0` are written at `+0` (`0x080271ca`-`0x080271da`).
- *Not exhaustive:* a write through a computed address cannot be excluded by literal search.

#### Evidence: the rest of the data

**Rules.** The decoder is at `0x0800316c`-`0x080031c4`.

- The literal-count extension byte is read before the count extension byte, and both before the
  literals.
- The copy count is `count + 2`; the zero count is `count`.

**What it holds** from `0x20000966` on. The stream is `xxd -s 0x2ab6c -l 716 -o -0x2ab6c` on the image.

| RAM | Content |
|---|---|
| `0x2000097c`-`0x200009d4` | pointers into `0x0802ca78`-`0x0802cc58`, each with a small number |
| `0x200009ec`, `0x20000aac`, `0x20000b2c` | empty list heads |
| `0x20000a20`-`0x20000a93` | pairs of a pointer to the name of an RT-Thread error ("OK", "ERROR", "ETIMOUT") and its number |
| `0x20000abc`-`0x20000b1c` | seven list heads, 16 bytes apart, each with two small numbers |
| `0x20000b88` | 120000000, `SystemCoreClock` |
| `0x20000b8c` | `0x20005ec8` |
| `0x20000b90`-`0x20000b9c` | four Thumb pointers, see below |
| `0x20000ba8` | 8 |
| `0x20000bb0`, `0x20000bb4` | `0x200037e1`, `0x200037e2` |

**Self-checks.**

- **Clean end.** The last token ends output at exactly `0xbc4`, the region size in the scatter
  table (`0x0802da10`: `0x0802db6c, 0x20000000, 0xbc4`). It does so on stream byte 716, the
  stream's last. A slip anywhere in the trace would break this.
- **Clock value.** `0x20000b88` = 120000000 matches the clock setup decoded in section 1.
- **Device ops.** `0x20000b90..0xb9c` hold four Thumb pointers into `0x08024cd8`-`0x08024cee`. That
  sits next to the RTT device code (`0x08024d06`), which registers `0x20000b90` (`0x08024d38`).
- **RTT runtime value.** `0x20000ba8` = 8 is also the value `0x08024eae` stores at run time.

**Gains rechecked.** The feeder PID gains at `0x20000258`-`0x2000026c` were decoded again
(stream `0x0e0`-`0x0ee`): `2.0, 8.0, 0.0, 6.0, 160.0, 0.0` (`0x40000000`, `0x41000000`, 0,
`0x40c00000`, `0x43200000`, 0).

### 3. Feeder current PID into the hub trim

#### Answer

- **Current above the upper bound.** The raw PID output goes negative. The value passed to the hub
  callback is `-out`, so it is **positive** (0..+255).
  - Trim = `(255 - speed) * v / 255` > 0.
  - Target = `(speed + trim) * 50 / 255` rises toward 255, which is 50 rps.
  - **High feeder current speeds the hub up.**
- **Current at or below the lower bound.** The raw output goes positive and the callback value is
  **negative** (-255..0).
  - Trim = `speed * v / 255` < 0.
  - The target falls toward 0 rps.
  - **Low feeder current slows the hub down.**
- **Direction.** The trim acts on the speed magnitude in either direction. It is applied in the
  forward and the reverse hub runs alike.
- **Firmware names.** The upper bound is `feeder_resistance_voltage` and the lower
  `feeder_thrust_voltage` (`0x08003b24`, `0x08003b04`).
  - *Inference:* the loop speeds the hub up when the feeder meets resistance (filament compressed
    between feeder and hub).
  - It slows the hub when the feeder is being pulled along.

#### Evidence

**Feeder loop `FUN_0800fcdc`** (`0x0800fcdc`-`0x0800ff54`), every 20 ms per running feeder:

- **Window.** Samples go to the ring `+0x54..+0x64`; the average `avg` runs over 5
  (`0x0800fd8a`-`0x0800fdaa`).
- **Start.** `FUN_08010054` arms the timer and resets `+0x68 = 0`, `+0x69 = -5`, `+0x7e`, `+0x7c` and
  `+0x7d` (`0x0801024a`-`0x0801025c`).
- **First average.** The first average comes on the 10th tick, 200 ms after start, over samples
  6-10 (`+0x69` must reach 5, `0x0800fd74`-`0x0800fd86`).
- **Bounds.** The first average, taken once while `+0x7e` = 0, sets:
  - baseline `+0x70 = avg`;
  - upper `+0x74 = avg + 0.2 V` (`0x3e4ccccd` at `0x080100a0`), set to 3.3 V when its float bits
    exceed those of 3.3 (`0x080100a4`);
  - lower `+0x78 = avg - 0.1 V` (`0x3dcccccd` at `0x080100a8`), set to 0.0 when negative.
  (`0x0800fdb0`-`0x0800fde8`.)
- **Latch `+0x7c`.** It becomes 1 when `avg >= upper` and 2 when `avg <= lower`, else it is
  unchanged (`0x0800fdec`-`0x0800fe10`).
- **Mode r6.** It is 1 when `+0x7c` = 1; 0 when `+0x7c` = 2. While `+0x7c` = 0 it is 1 if
  `avg >= baseline`, else 0 (`0x0800fe14`-`0x0800fe30`). A mode change resets the PID
  (`FUN_08006cd6`, `0x0800fe32`-`0x0800fe42`).
- **Mode 1.** Gains `[0x20000258]` = Kp 2.0, Ki 8.0, Kd 0.0. `out = PID(target = upper,
  meas = avg)`; `v = -out`, raised to 0 if negative (`0x0800fe54`-`0x0800fe76`, `0x0800fea2`).
- **Mode 0.** Gains `[0x20000264]` = Kp 6.0, Ki 160.0, Kd 0.0. `out = PID(target = lower,
  meas = avg)`; `v = -out`, lowered to 0 if positive (`0x0800fe7c`-`0x0800fea2`).
- **Callback.** `+0x6c(v)` gets `v` truncated by `vcvt.s32.f32` (`0x0800fea6`-`0x0800feb2`).
  `+0x6c` = `0x08011209` for every feeder whose ADC was found (`0x0800ffea`-`0x0800fff0`, pool
  `0x0801015c`). That pool word is the image's only pointer to `0x08011209`. Its setter
  `0x080102c2` has no caller.

**PID `FUN_08006d20`** (`0x08006d20`-`0x08006d9e`, incremental):

- `e = target - meas`;
- `out += Kp*(e - e1) + Ki*e + Kd*(e - 2*e1 + e2)`;
- `out` is clamped to `[+4, +8]` = [-255, 255] for the feeders (`FUN_08006cec(-255.0, 255.0)`,
  `0x08010044`-`0x08010050`; constants `0xc37f0000`, `0x437f0000`).

So above the upper bound `e < 0`, `out` goes negative, and `v > 0`. Below the lower bound `e > 0`,
`out` goes positive, and `v < 0`.

**Trim callback `FUN_08011208`** (`0x08011208`-`0x0801132e`), rechecked in disassembly:

- **Zero test.** It converts `v` to double (`0x08029342`) and compares it with -1e-6 (`d1` from
  `0x08011314` = `0xbeb0c6f7a0b5ed8d`). The compare is `0x0802960c`, which sets flags as `cmp b, a`;
  for two non-negative operands it compares `r3:r2` against `r1:r0` (`0x08029620`-`0x08029628`).
  - When `v > -1e-6` and `(float)v < 1e-6` (`0x358637bd`), the trim is 0 (`0x08011222`-`0x08011234`,
    store at `0x0801132c`).
  - For an integer `v` that is `v == 0`.
- **Positive.** `v > 0`: `trim = v * uxtb(255 - ldrh(+0xba)) / 255` (`0x0801123c`-`0x08011242`,
  `0x08011322`-`0x0801132a`).
- **Negative.** `v < 0`: `trim = v * ldrb(+0xba) / 255` (`0x08011320`-`0x0801132a`), signed `sdiv`
  then `sxth`, stored as a halfword at `+0xbe`.
  - **This confirms section 1's negative-branch formula.**
  - `+0xba` is the hub's current speed (stored by `FUN_080110cc` at `0x08011126`).

**Hub use.**

- **Loop.** `target = (ldrh(+0xba) + ldrsh(+0xbe)) * 50 / 255`, signed integer, then float
  (`0x08010ed8`-`0x08010eee`). It feeds `PID(target, rps)` (`0x08010ef8`). Higher `target` means
  higher `out` and a lower `CH2CV`.
- **Start.** `FUN_080110cc` also uses `speed + trim` for the first pulse (`0x080110f6`-`0x08011106`).

**Edges.**

- **Re-arm stops the loop.** `FUN_08010054` stops the loop when the speed is 0 *or equal to the
  current speed*, and calls `+0x6c(0)` so the trim becomes 0 (`0x08010226`-`0x08010280`).
  - Re-issuing the same non-zero speed, or changing only the direction (`FUN_080102ac` re-calls with
    the old speed, `0x080102ac`-`0x080102c0`), turns the current loop and the steady flag off while
    the motor keeps running.
- **Stale trim.** The trim survives a hub stop. It is computed against the hub speed of the moment.
  - A later start at a higher speed can make `speed + trim > 255`. The first pulse is then negative.
  - The set routine then sees a huge unsigned pulse and clamps CV to 6000, the stop level, until the
    first 40 ms loop tick (`0x080110f6`-`0x08011106`, `0x0801b358`-`0x0801b35c`).
- **Wind-up.** The output that is not passed on keeps integrating. In mode 1 below the upper bound,
  `out` climbs to +255 at `Ki*e` = 1.6 per tick for `e` = 0.2 V. A later excursion above the bound
  takes that long to show. Only a mode change resets it.
- **Rates.** Mode 0 (Ki 160) saturates in a few ticks; mode 1 (Ki 8) moves about 0.8 per tick per
  0.1 V.

**Debug record** `0x20003778`, the one `FUN_08003726` prints and the motor-block latch saves
(pool `0x0800400c` = `0x2000374c`, `+0x2c` at `0x08003cae`):

| Offset | Field | Label |
|--------|-------|-------|
| `+4` | slot | |
| `+8` | avg | `feeder_curr_voltage` |
| `+0x10` | lower (`+0x78`) | `feeder_thrust_voltage` |
| `+0x14` | upper (`+0x74`) | `feeder_resistance_voltage` |
| `+0x18` | speed | |
| `+0x1a` | `v` | `feeder_pid_output` |
| `+0x1c` | feeder dir | |
| `+0x20` | hub target | |
| `+0x24` | hub rps | |
| `+0x28` | hub PID output | |
| `+0x29` | hub dir | `hub_dir` |

The feeder half is written at `0x0800feb4`-`0x0800fef0`. The labels are at `0x08003ae4`-`0x08003bd8`
and printed at `0x080037e8`-`0x08003898`.

**Stays open.** The physical claim that high feeder current means compressed filament is
*inference*. The image gives only the sign chain above and the two label names.

### 4. Preload engine

RAM:

- `P` = `0x2000391c` (engine): `+0` state, `+1` slot, `+2+s` debounced material, `+0x4c..0x4f`
  insert queue, `+0x50` RFID pass count, `+0x58+s` filament percent, `+0x5c+s*0x28` RFID base data,
  `+0xfc+s*8` RFID "high" data.
- `Q` = `0x20000024` (control): `+0` report flag, `+1` mode byte, `+2` saved mode, `+3` forced slot,
  `+4+s` inserted, `+8+s` action code, `+0xc+s` forced flag.
- `R` = `0x200037d0` (box): `+2` box state, `+8` tighten-up.

Pools: `0x08005728`, `0x0800572c`, `0x08005730`, `0x080067a8`, `0x08006800`, `0x080067fc`.

#### RUN vs TIGHT

`SET_PRE_LOADING` (`FUN_0800f0da`, `0x0800f0da`-`0x0800f122`) passes the raw mask byte `p[4]`. RUN (2)
calls `FUN_08004ec4(mask, 1)` and TIGHT (3) calls `FUN_08004ec4(mask, 0)` (`0x0800f112`-`0x0800f11a`).

The mode lands in **`Q[1]` = `0x20000025`, the same byte OPEN (1) / CLOSE (0) set**. The forced run
and the insert-triggered run therefore follow the same rule:

| | `Q[1]` = 1 (RUN; OPEN for insert runs) | `Q[1]` = 0 (TIGHT; CLOSE for insert runs) |
|--|-------------------------|---------------------------|
| State 0 (forced start) | waits until the box state `R[2]` is IDLE | goes on at once |
| State 3 | sets the box state PRELOAD, then pretension | pretension only, box state untouched |
| After pretension | state 2 `STATE_CHECK_HUB`, then state 4 RFID + margin | finish |

Evidence:

- **State 0** `0x080064d8`-`0x080064f0`: `if (Q[1] != 1 || R[2] == 0)`, then state 3,
  `P[1] = Q[3]`, `*(0x20000007) |= 1 << slot`.
- **State 3** `0x0800654e`-`0x08006576`: `if (Q[1]) R[2] = 1`; `slot%d pretension`; `FUN_080055b0`;
  `Q[1] == 0` goes to finish, else state 2.
- **`FUN_0800533c(slot, mode)`** `0x0800533c`-`0x08005356`: if the engine is idle (`P[0] == 1`),
  `P[0] = 0` and `Q[3] = slot`; always `Q[2] = Q[1]`, `Q[1] = mode`.
  - **Edge:** if the engine is busy, the forced slot is not started, only `Q[1]` changes.

**`FUN_08004ec4(mask, mode)`** (`0x08004ec4`-`0x0800507e`) runs in the RS485 thread:

- precheck `FUN_08004d4a(4)`;
- in PRELOAD it waits up to 180 x 1 s for the engine and skips the slot that was running;
- in IDLE it MATERIAL-retrudes every slot with filament at its hub sensor (`FUN_08004cd0(4, 1, ..)`,
  which does not change the box state, `L1780`);
- then, for each masked slot that reads present within 20 ms (`FUN_0800e890(s, 1)`, `L10035`), it
  calls `FUN_08004e80(s, mode)`.

**`FUN_08004e80`** (`0x08004e80`-`0x08004ec0`):

- prints `forced_preloading %d`;
- sets the forced flag `Q[0xc+s]` (`0x20000030 + s`);
- calls `FUN_0800533c`;
- waits 5 s, then polls the engine idle once per second, 180 times;
- finally `0x08005358` restores `Q[1] = Q[2]`, the saved OPEN/CLOSE.

It returns nothing, so the reply is 0 even when the slot failed or timed out. A multi-slot mask can
run several of these in a row.

**Thread** `preload` (`0x0800666a`-`0x08006690`): it calls the state machine `FUN_080064b8` every
1 ms. The state TBB is at `0x080064ce`, bytes `03 12 53 3e 6d`. States `>= 5` do nothing, and the
`preloading aging` shell command sets 5.

#### Insert-edge path

**Edges.** The `presd` 20 ms timer runs `FUN_08006414` (`L3075`).

- An insert edge calls `FUN_0800561c(s)`:
  - `Q[4+s] = 1`;
  - unless forced, `Q[8+s] = 1` and `Q[0] = 1` (`%d realtime insert`).
  - With `FUN_080053b0()` true (box IDLE or PRELOAD and `R[8]` tighten-up = 0), the slot is queued at
    `P[0x4c..]`.
- A pull-out edge: `Q[4+s] = 0`, `Q[8+s] = 2`, `Q[0] = 1`, and the slot leaves the queue
  (`0x0800561c`-`0x08005680`).

**State 1** (`0x080064f6`-`0x08006544`):

- When `FUN_080053b0()` is false it clears the queue (`FUN_08006b44`).
- Otherwise it pops the head.
- If any slot has filament at its hub sensor (`FUN_080054c4`: instant read and a 50 ms window,
  `L2356`, `L10135`), the popped slot is **dropped**.
- Else `slot%d start preloading`, then state 3.

#### States after pretension

| State | Actuators | End | Timeout |
|-------|-----------|-----|---------|
| 3 pretension (`FUN_080055b0`, section 3) | feeder `s` only, 255 in/out, 3 cycles, detooth after each stop | 3 cycles done | 10 s per direction; a timeout only prints and continues |
| 2 `STATE_CHECK_HUB` (`0x08006578`-`0x080065aa`) | none | any slot shows filament at its hub sensor for 50 ms: `hub has filament`, finish; else state 4 | about 4 x 50 ms of polling |
| 4 (`0x080065ac`-`0x080065ec`) | see margin estimation; `0x20000004 = 1` (arms the motor-block reverse-detooth) before, `= 0` after; all feeders stop; LED refresh (`FUN_08010c60`) when `R[5]` | runs only if the forced flag `Q[0xc+s]` is set or the material sensor shows present for 50 ms (`FUN_0800e942`, `L10103`); else straight to finish | that of margin estimation |
| finish (`0x080056ca`-`0x080056e6`) | none | `P[0] = 1`; `FUN_08005684(slot)`; box state = IDLE (also after TIGHT); 300 ms | none |

**Finish report** (`FUN_08005684`, `0x08005684`-`0x080056c8`):

- A forced run clears its flag and reports nothing; the host waits on the `0x0D` reply instead.
- Otherwise `Q[8+s]` becomes 3 if the slot is still inserted, else 2, and `Q[0] = 1`.

**GET_BOX_STATE** (`0x0800ed26`-`0x0800ed4e`):

- With `Q[0]` set, it prints `preload_check_flag = 1, heartbeat update` and clears `Q[0]`.
- It runs `FUN_080065f4(buf, 0x20000007)` (`L3234`).
- On a change it replies state **`0x30` UPDATE_STATE** with 4 bytes, one action per slot:
  - 1 insert, only if its bit in `0x20000007` was clear;
  - 2 pull-out, only if it was set;
  - 3 finish with filament;
  - 0 none.

#### `margin_estimation_and_read_rfid` (`FUN_080056ea`, `0x080056ea`-`0x080063d2`)

**What it measures.** The **wheel distance between two passes of the same RFID tag**, i.e. filament
length per spool revolution. No feeder time is measured. The hub pulls the filament and the spool,
with the tag on it, turns past the reader.

**Reader mapping.** Table `0x08029bc0` = `00 00 01 01 | 00 01 00 01 | 01 00 03 02`:

| Slot | Reader | Antenna | Neighbour slot |
|------|--------|---------|----------------|
| A | 0 | 0 | B |
| B | 0 | 1 | A |
| C | 1 | 0 | D |
| D | 1 | 1 | C |

The table is read at `0x080056fe`-`0x08005714`.

**Detect calls.**

- `FUN_0800d608(reader, ant)` returns 0 for one card and 2 for several. *Inference from the
  strings* `== first detect a card` / `==detect multi cards` printed on those values; the reader
  driver is not decoded.
- `FUN_0800d70c` reads the UID; `FUN_0800d670(reader, ant, 3)` reads the data and returns 0 on
  success.

**Phases**, in order:

1. **Clear.** The slot's RFID copies are cleared and `P[0x58+s] = 0xff` (`0x08005800`-`0x0800581a`).
2. **Card already in view** (`0x08005832`-`0x08005a3a`; summarized from `L2588`-`L2730`; the call
   sequence was spot-checked in disassembly). *Inference:* the reader sees the neighbour's tag.
   - **One card.** If the neighbour has material: its feeder forward 255 until its hub sensor
     (<= 10 s), stop; rewind 255 until clear (<= 10 s), stop; 200 ms. Then, while a card is still
     seen, up to 3 x (neighbour rewind 255 for 400 ms, stop, 200 ms).
   - **Several cards.** The same in/out jog, then up to 3 x (rewind 255 for 400 ms, stop, 800 ms).
3. **Feed** (`0x08005a3e`-`0x08005ab8`). `FUN_08004326(s)` (`L1137`) = stage 0 parts 2-3 (section 3):
   feeder `[1]` plus hub `[5]` to the hub sensor (<= 7 s), then a wheel -20 mm check (<= 2 s).
   - Failure prints `margin_estimation_and_read_rfid feed hub timeout` and goes on.
   - After 400 ms, if a card is in view: up to 3 x (hub forward 160 for 800 ms, stop, 200 ms).
4. **Measure** (`0x08005aba`-`0x08005c0e`, `0x08005f38`-`0x08005f8e`). All feeders stop; **hub
   forward at 120**; `start = wheel mm`; poll about every 5 ms, a hit rechecked after 2 ms.
   - **First pass.** Read UID A; `start_len = wheel` (`start_rfid_fil_len:%d`); pass count 1.
   - **Holdoff.** A new pass counts only after 16 card-absent polls (`r4 = 16`, `0x08005bb4`).
   - **Second pass** (`0x08005dcc`-`0x08005e46`). Read UID B.
     - Same UID: `end_len = wheel` (`end_rfid_fil_len:%d`), go to 5.
     - Different UID, with one retry left: `pull_back_hub` (`FUN_0800494e`), clear the hub
       (`FUN_08004884`), `different rfid uid detected, retry ...`, restart at 2. Else result 3.
   - **Card in view >= 1 s continuously.** Moved < 1.0 mm: result 4, `rfid continuous detect timeout,
     spool not move(move_length=%d.%02d), plese check motor`. Else result 3, `... plese move next the
     slot`.
   - **20 s** since the start of 4: result 2, `margin estimation timeout, plese check the odometer of
     hub`.
   - **No pass so far and `|wheel - start| > 1250 mm`** (`0xc49c4000`/`0x449c4000`): result 5,
     `feed filament exceed max length, start_pos=%d, curr_pos=%d, result=%d`.
5. **Read data** (`0x08005e4a`-`0x08005f22`), up to 5 tries. Each try: 10 ms, hub stop, 500 ms,
   `FUN_0800d670`.
   - On failure: pull back (`FUN_08004160(s, 255, 255)`: detooth, hub reverse 255, feeder rewind 255
     after 200 ms), 1 s, feeders stop, then hub forward 100 until a card is seen (<= 3000 ms), hub stop.
   - After 5 failures: result 1.
   - On success it parses (`FUN_0800e150`, `FUN_0800e334`) and copies 40 bytes to
     `P[0x5c+s*0x28]` and 8 bytes to `P[0xfc+s*8]` from `0x200037d0 + reader*0x50 + ant*0x28 + 0x1d`
     and `+ reader*0x10 + ant*8 + 0xc0`. Valid = 1, result 0.
6. **Exit** (`0x08005f94`-`0x080063d0`). Hub stop, feeders stop, then **MATERIAL retrude of the slot**
   (`FUN_08004c5a(P[1])`), so the filament ends behind the hub sensor.
   - `L = |end_len - start_len|`.
   - **Retry rule.** Result 0 with `L <= 150.72 mm` (`0x4316b852`), or result 3, prints `rfid
     detected next to it, move it`. It jogs the neighbour and restarts at 2, up to 3 times; then `the
     number of RFID retries next to the move is exhausted` and valid = 0 (`0x08005fca`-`0x0800610e`).
   - **Short revolution.** `L < 301.44` (`0x4396b852`) prints `fil_len_per_rotation=%d !!!`; valid
     = 0, `L = 301.44`.
   - **Circumference percent** = `u8(100 * (L - 301.44) / 238.64 + 0.5)`, clamped 1..100.
   - **Area percent** = `u8(100 * (3.14 * (L / 6.28)^2 - 7234.56) / 15988.88 + 0.5)`, clamped 1..100.
   - These are computed at `0x08006146`-`0x080061d4`, with constants at `0x08006368`-`0x08006378`.
   - Both are printed as `rfid_fil_len_per_rotation=%d, circumference_percent=%d%%,
     area_percent=%d%%` (`0x0802c140`).
   - *Inference from the constants:* `7234.56 = 3.14 * 48^2` and `15988.88 = 3.14 * (86^2 - 48^2)`,
     i.e. a 48 mm core and 86 mm full radius. 301.44 and 540.08 are their circumferences, and area
     percent is the remaining filament volume fraction.
   - **Stored result** (`0x080061d6`-`0x080063a4`):
     - result 0: `P[0x58+s]` = area percent; on the secure-chip hardware it also calls
       `FUN_0800da14(s, valid ? area : 0xff)`;
     - any other result: `P[0x58+s] = 0xff`; on that hardware it clears the RFID copy and calls
       `FUN_0800dc70(s)`.
   - The hardware is `[0x20000000]` = 1, read from PD10/PD11 at boot (`FUN_080032a8`, `L255`,
     strings `0x08003457`/`0x0800348c`).
   - **Quirk:** the `u8` comes before the clamp (`uxtb` at `0x08006178`, `0x080061c8`). From
     `L` of about 777 mm the area percent wraps instead of saturating at 100; the circumference
     percent wraps from about 911 mm (arithmetic). *Inference:* a pass the reader misses doubles
     `L` and can get there.

**What reaches the host.**

- **GET_REMAIN_LEN (`0x03`)** (case `0x0800f3c0`, handler `0x0800ef66`-`0x0800efc2`). LEN 4, data =
  slot mask. Reply state 0 with 4 bytes, one per slot:
  - `0xff` if the slot is not in the mask or is the engine's current slot while it is busy;
  - else 0 if the material sensor never reads present within 20 ms;
  - else `P[0x58+s]` if the RFID copy is valid (`FUN_0800545c`: debounced material, month byte in
    `1`-`9`/`a`-`c`/`A`-`C`, and `FUN_080053f2` = 0);
  - else `0xff`.
  - **So the reply is the area percent 1..100, not a length.**
- **Possible override.** `FUN_0800da14` (`L9389`) can rewrite `P[0x58+s]` through `FUN_080053e4` when
  its per-slot record at `0x20004590 + s*100` is in state 7 (`+99`). It also prints `total_mm` from
  three ASCII digits of the RFID data, and `used_mm`. That accounting is not decoded here.
- **Shell.** `preloading read` prints the same byte as `filament percent` (`L3322`).
- **GET_RFID (`0x02`)** (case `0x0800f3aa`, handler `0x0800ef00`) replies `"<A+s>:" + FUN_0800e362(s)
  + ";"` per masked slot. `FUN_0800e362` is not traced to the copies above.

#### Stays open

- `FUN_0800d608`/`d70c`/`d670` and the reader driver (*card-count semantics from strings only*).
- `FUN_0800da14`'s remain-length record (state 7, used/total mm) and `FUN_080053f2`'s condition.
- What `FUN_0800e436` does before each detect.
- Phase 2's branches are summarized from the decompile, with only the call sequence rechecked in
  disassembly.
- Whether the 48/86 mm reading of the constants is the designers' intent (*inference*).

## Open

1. **Feeder B current pin.** The firmware samples ADC1 channel 10 (PC0; `.data` byte `0x20000340` =
   `0x0a`); the self-test text says `IDETB_ADC_MCU:PC1`. Only a measurement on a box can
   decide it.
2. **MS3791 brake polarity.** The firmware drives PE4 open-drain, 0 while the hub runs and 1 to stop
   it (section 1). The MS3791 datasheet's `BRAKEZ` brakes when low and is pulled up inside (below), so
   PE4 straight onto `BRAKEZ` would brake while running: the board inverts it or routes it elsewhere.
3. **PE3 level and motor direction.** PE3 is the MS3791 direction line ("Settled later", 1); which
   level turns the motor which way is not in the image.
4. **FG pulses per revolution and the hub gear.** The firmware divides by 6 (section 1); the MS3791's
   FG1 toggles on each Hall state (below), which fits two pole pairs (*inference*). Hub revolutions to
   filament millimetres are not in the image.
5. **Wheel orientation.** Forward feed lowers the reading in every test; the mounting is unverified.
6. **RETRUDE_ERR3 (`0x15`) and MOTOR_LOAD_ERR (`0x22`).** No producer found.
7. **Init order of PD12-PD15.** drv_pwm configures them as TIMER3 outputs and `FUN_0800ff56` as GPIO;
   the later GPIO setting is taken as effective (*inference*, consistent with the feeder mode byte).
8. What "Settled later", 4 does not settle (the RFID driver, the remain-length record, `FUN_0800e436`).

## Firmware defects

`EXTRUDE_PROCESS_MODEL2` (`0x13`) expects LEN 4 against the host's 5, and `CTRL_MATERIAL_MOTOR_ACTION`
(`0x06`) checks the tick count as its slot: both are in `notes/issues/cfs_firmware.md`, rechecked.

## Datasheets

Pinned by their sums, with the place each came from;
the files are not in this repository:

| Part | File | sha256 | Source |
|------|------|--------|--------|
| AT8236 (ZKMICRO) | `AT8236_lcsc_C2827823.pdf`, AT8236-S409-V1.1 | `4b6ce3562984d8b8689313c2556c1e57dc67d37facb5843e4af6f71fe9f89bb1` | datasheet.lcsc.com (LCSC part C2827823) |
| MS3791 (Hangzhou Ruimeng) | `MS3791_isweek.pdf`, version 1.1, 2018.09.14 | `13eec303dc72a2cd8ef695464f80d67cdc1226d849ef2b48715e5c698a39ac86` | isweek.cn product page 2517 |

- **AT8236**, "H 桥控制逻辑表": IN1/IN2 `00` coast and sleep, `10` forward, `01` reverse, `11` brake.
  The feeder drive in section 1 (`10`, `01`, `11` on stop) is forward, reverse and brake.
- **MS3791** (pin table, `BRAKEZ`/`ENABLE` table, "FG" table): `ENABLE` (pin 27) is the external PWM
  input, off when high or open and on when low, so the firmware's inverted duty drives it active low;
  `BRAKEZ` (pin 28) brakes when low, pulled up to HBIAS by 70 kohm (open 2); `DIR` (pin 26) sets the
  direction; `FG1` toggles on each of the six Hall states.

## Rechecks

Read a second time in the image:

- both firmware defects, in disassembly (`notes/issues/cfs_firmware.md`);
- the constants `0x3a4ebcd3` (7.886e-4 mm/count) at `0x0800b8b8`, `0x40533333` (3.3) at `0x08010090`,
  `0x39800000` (2^-12) at `0x08010094`, `0x3d4ccccd` (0.05) at `0x0801009c`, `0x447a0000` (1000.0)
  at `0x08011248`, `0x42200000` (40.0) at `0x0801124c`;
- the AT8236 and MS3791 behaviour against the pinned datasheets (above).

## Commands that feed conclusions

### Sections 1-4

All read-only. `IMG` = the image, `D` = `cfs153.c`.

1. **Strings with link addresses:**
   `command grep -abo -E '[[:print:]]{4,}' $IMG | command grep -a -iE '<feed terms>' | while IFS=: read off s; do printf '0x%08x %s\n' $((off+0x08003000)) "$s"; done`,
   and the same filtered to `0x080119a8`-`0x08011a48` and to BLDC/DIR terms.
2. **Decompile, lines read** (`sed -n`): `L1-60`, `L184-345`, `L346-712`, `L711-1000`,
   `L1002-1344`, `L1345-1944`, `L1929-2032`, `L2051-2245`, `L2375-2540`, `L3040-3290`,
   `L3376-3581`, `L3416-3460`, `L3455-3545`, `L3990-4060`, `L4120-4235`, `L4930-5000`,
   `L7248-7480`, `L8344-8531`, `L8640-8900`, `L9360-9387`, `L9789-10118`, `L10281-10470`,
   `L10470-10656`, `L10656-10995`, `L10995-11754`, `L11912-12186`, `L12187-12886`, `L12885-13445`,
   `L13689-13900`, `L20099-20247`, `L21455-21905`, `L28982-29326`, plus the helpers at `L27311`,
   `L27437`, `L27540`, `L27573`, `L27630`; function index via
   `command grep -an '^// ==== FUN_<prefix>' $D`.
3. **Disassembly**
   (`arm-none-eabi-objdump -D -b binary -m arm -M force-thumb --adjust-vma=0x08003000 --start-address=A --stop-address=B $IMG`),
   ranges:
   - dispatcher and its caller: `0x0800f27c-0x0800f2b2`, `0x0800f2b2-0x0800f2e4`,
     `0x0800f358-0x0800f4c0`, `0x0800f4c0-0x0800f6a0`, `0x0800f6a0-0x0800f814`,
     `0x0800f880-0x0800f8b4`, `0x0800f9b0-0x0800f9e4`;
   - feed stages: `0x080045c6-0x0800472c`, `0x08004190-0x08004260`, `0x080041dc-0x0800420c`,
     `0x0800427a-0x0800429c`, `0x08025c4e-0x08025d96`, `0x08025d96-0x08025eb2`,
     `0x08029370-0x080293c0`;
   - feeder and hub drivers: `0x08010054-0x0801008c`, `0x0801019c-0x080101c0`,
     `0x080101c0-0x080102ac`, `0x0800fffc-0x08010030`, `0x08010e60-0x08010fe6`,
     `0x0801102c-0x08011050`, `0x08011208-0x08011244`, `0x080116da-0x0801171c`,
     `0x0801173a-0x080118f6`;
   - preload, wheel, sensors and drv_pwm: `0x080055b0-0x0800561c`, `0x0800666a-0x08006692`,
     `0x0800b73e-0x0800b75e`, `0x0800e748-0x0800e78c`, `0x0801b26a-0x0801b430`;
   - reset, scatter-load and the compressed data: `0x08003000-0x08003010`,
     `0x0801a968-0x0801a9b0`, `0x08003130-0x080031e4`, `0x0802da10-0x0802da30`,
     `0x0802db6c-0x0802de38`;
   - ADC table: `0x0802ac60-0x0802ada8`;
   - literal pools: `0x0801008c-0x080100f0`, `0x08010150-0x08010160`, `0x08010188-0x0801019c`,
     `0x0801125c-0x08011270`, `0x0801b430`, `0x0801b4c4-0x0801b4f8`, `0x0801b510`,
     `0x0801b754-0x0801b764`, `0x0800f2dc-0x0800f318`, `0x080049d8-0x080049e4`,
     `0x08004a2c-0x08004a38`, `0x08025f20-0x08025f2c`, `0x08025ff8`, `0x08026010`, `0x08004508`,
     `0x08004b14`, `0x08004f94-0x08004fa0`, `0x08004f38`, `0x0800400c`, `0x0800403c-0x08004044`,
     `0x08004060`, `0x0800408c-0x080040a0`, `0x080040c4`, `0x08004500`, `0x08004528-0x08004530`,
     `0x0800e9d4-0x0800e9dc`, `0x08011974`, `0x08011a5c`, `0x08011244-0x08011258`, `0x08011614`,
     `0x08011634`, `0x080119a0-0x080119a8`, `0x08011a00-0x08011a08`, `0x08011a18`,
     `0x0800b8b4-0x0800b8c4`, `0x0800b944-0x0800b950`, `0x0800b9c8`, `0x0800fb74-0x0800fba4`,
     `0x0800ee7c`, `0x0800ee8c-0x0800ee94`, `0x0800edec`, `0x08005728-0x08005734`,
     `0x08003948`, `0x08003994`, `0x08004010`, `0x080039d8-0x080039e0`, `0x080034e4-0x08003550`,
     `0x08006c8c-0x08006c94`, `0x08007b08`.
4. **Pointer searches:**
   `LC_ALL=C command grep -abo -P '<4 bytes LE>' $IMG | while ...printf '0x%08x '...` for the name
   strings `0x0802c9d4`/`dc`/`e4`/`ec`/`f4`/`fc`, `0x0802ca04`, `0x0802c590`, `0x0801128c`; RAM
   `0x200037e0..e2`, `0x200037d0`, `0x20000004`, `0x20000014`, `0x20000bb0`, `0x20000240`,
   `0x20000270`, `0x20000000/05/06`; the partial pattern
   `'[\xd4\xdc\xe4\xec\xf4\xfc\x04\x90]\xc9|\x04\xca|\x90\xc5'`; callers `bl 0x800e748`
   (objdump `| command grep -a`).
5. **Compressed stream to bytes:** objdump of `0x0802db6c-0x0802de38` piped through
   `cut -f2 | tr -d ' '` and a shell loop swapping each halfword (`${h:2:2} ${h:0:2}`), then
   numbered 16 per line; 716 bytes total (`command grep -a -c .`).
6. **Host side:**
   - `command grep -an` over `notes/protocol/box_wrapper.md` (lines 294-413, 695-954, 1134) and
     `notes/box_wrapper.decode.g3.md` (867-1000);
   - `command grep -rn -a "'EXTRUDE_ERR1'..."` giving `tests/recorded/box_wrapper.surface.txt:85`
     (states), `:78` (`Box_cmd`) and `:83` (`cmd_timeout`).
7. **A log of the CFS image alone in Renode:**
   `command grep -a -iE 'unhandled|non existing|0x4000...|0x4001...'` on it
   (AFIO `0x070000C0`, timer1 MOE).
8. **Hand decode of the `.data` stream.** Rules from `0x0800316c`-`0x080031c4`:
   - token `t`: literal count `(t & 7) - 1`, or `next - 1` when `t & 7` is 0 (that byte read
     first);
   - count `t >> 4`, or `next` when 0;
   - then the literals;
   - `t & 8` set: copy `count + 2` bytes from `out - next_byte`; clear: write `count` zeros.

   What it gives stands in the tables of sections 1 to 4: the pins of the tag readers and the feeders, the gains of
   the controllers, the targets of the buffer, the table of the PWM outputs and the pointer to the table of speeds.

### Settled later

`IMG` = the image, `D` = `cfs153.c`. All read-only.

1. **Disassembly** (`arm-none-eabi-objdump -D -b binary -m arm -M force-thumb
   --adjust-vma=0x08003000 --start-address=A --stop-address=B $IMG`), ranges:
   - **drv_pwm and RCU clock:** `0x0801b26a-0x0801b440`; `0x08023142-0x08023260`;
     `0x08023bac-0x08023bd8`; `0x08023c7a-0x08023c84`; `0x08023f62-0x08023f8a`;
     `0x080264c8-0x080264e0`.
   - **Reset and SystemInit:** `0x0801a968-0x0801a9b0`; `0x08022796-0x08022884`;
     `0x080226ec-0x08022796`; `0x08022e0c-0x08022e16`; `0x08022d20-0x08023110` (grepped for
     `#4]`/`#44]` stores).
   - **Hub driver:** `0x080110b2-0x08011350`; `0x08010e60-0x08010fe6`; `0x08010fe6-0x080110b2`;
     `0x08011330-0x0801136e`; `0x0801136e-0x08011410`; `0x08011408-0x08011466`.
   - **Feeder driver and PID:** `0x0800fcdc-0x0800ff56`; `0x0800ff56-0x08010054`;
     `0x08010054-0x0801008c`; `0x0801020e-0x080102d2`; `0x08006cd6-0x08006db0`.
   - **Soft-float helpers:** `0x08029342-0x08029370`; `0x080295d0-0x08029690`.
   - **Motor-info print:** `0x080037d0-0x080038aa`.
   - **Stage 4/6/7 and pointer users:** `0x08025c00-0x08025f30` (grepped for `(0x8025f20)`);
     `0x08025c4e-0x08025c80`; `0x08024c00-0x08025f30` and `0x080256c0-0x08025880` (pool users);
     `0x08024e80-0x080251c0`; `0x08024d30-0x08024d78`; `0x0801a930-0x0801a948`;
     `0x08027000-0x080272d4`.
   - **Scatter-load:** `0x08003130-0x080031e4`.
   - **Preload:** `0x0800f0da-0x0800f124`; `0x0800f538-0x0800f55c`; `0x0800532c-0x080053f2`;
     `0x080064b8-0x080065f4`; `0x080056b0-0x080056ea`; `0x0800666a-0x08006692`;
     `0x08004e80-0x08004f94`; `0x08005034-0x08005082`; `0x0800561c-0x080056b0`.
   - **Margin estimation:** `0x080056ea-0x08005a3e` (grepped to calls and branches);
     `0x08005a3e-0x08005c10`; `0x08005dcc-0x08005fa0` (one pass grepped, then the subranges
     `0x08005dcc-0x08005e1c`, `0x08005e46-0x08005ee0`, `0x08005f38-0x08005f62` in full);
     `0x08005f94-0x08005fd8`; `0x080060f0-0x080061ec`; `0x0800637c-0x080063d4`.
   - **Host commands:** `0x0800f3c0-0x0800f3e0`; `0x0800ef66-0x0800efc6`; `0x0800f3aa-0x0800f3c0`;
     `0x0800ef00-0x0800ef66`; `0x0800ed26-0x0800ed50`.
   - **Whole code range** `0x08003000-0x0802db6c` piped to `command grep -a` for:
     - `bl 0x80102c2` and `0x80102c3`;
     - `mov(s|.w) rN, #67` with pin calls;
     - callers of `0x80110b2`/`0x80111dc`;
     - `bl 0x8003726`;
     - callers of the RCU writers and of `0x8022f38`/`0x8022f6c`/`0x80226ec`/`0x80227e4`/`0x8022796`;
     - users of pools `0x802286c`/`0x802310c`/`0x801b00c`;
     - `str.*#108]` (count).
2. **Bytes.**
   - `od -A x -t x4 -j <off> -N <n> $IMG` for the pools at:
     - drv_pwm and RCU: `0x0801b50c`, `0x08023220`, `0x0802286c`, `0x0802310c`;
     - feeder loop: `0x0801008c`, `0x08010188`, `0x0801015c`;
     - debug record: `0x0800400c`, `0x08010560`, `0x08011258`;
     - feeder speed table: `0x0800f2e0`;
     - preload: `0x08005728`, `0x080067a8`, `0x080067fc`, and `0x08004f94`, `0x0800501c`,
       `0x08005034`, `0x080051fc`, `0x080057fc`, `0x08005c10`, `0x08005c14`, `0x08006804`,
       `0x08003454`;
     - margin constants: `0x08005d30`, `0x080062d4`-`0x08006378`, `0x080067a4`, `0x08005dc8`,
       `0x08006294`, `0x08004500`, `0x0800403c`, `0x08010e18`;
     - host side: `0x0800dc08`, `0x0800d758`, `0x08006c88`, `0x08006c8c`, `0x0800ee90`, `0x0800eec0`,
       `0x0800ee8c`, `0x0800ee7c`;
     - shell table: `0x0802d910`-`0x0802d950`.
   - `xxd -s 0x2ab6c -l 716 -o -0x2ab6c $IMG` (the RW stream).
   - `xxd` over `0x0802da10` (+32), `0x08029bc0` (+16), `0x0802c140` (+240), `0x0802ce38`, `0x0802cfd8`,
     `0x0802ca78`, `0x0802cc08`, `0x0800ee94`, `0x08005004`.
3. **Strings.**
   - `command grep -abo -E '[[:print:]]{3,}' $IMG` filtered by address windows (`0x08007e80`-`0x08008080`,
     `0x080039c0`-`0x08003c00`, `0x080115c0`-`0x08011660`, `0x08005730`-`0x08005800`,
     `0x080067a8`-`0x080068a0`, `0x08003450`-`0x080034c0`, `0x08005c10`-`0x08005e00`,
     `0x080061e0`-`0x08006380`);
   - the same piped to `command grep -a -iE 'PE3|PE4|PE13|BRAK|FG1|MS3791|dir|...'`.
4. **Pointer searches.** `LC_ALL=C command grep -abo -P '<bytes>' $IMG` for:
   - `0x08011209`, `0x080102c3`, `0x08011331`, the name/usage pointers `0x0802d55b`/`0x0802d567`;
   - `0x080110b3`/`0x080111dd`;
   - `0x20000007`, `0x20000024`, `0x20000030`, `0x2000391c`;
   - GPIOE `0x40011800`/`08`/`0c`/`10`/`14`;
   - `[\x80-\xc3]\x0b\x00\x20`.
5. **Decompile reads** (`sed -n`): `L255-345`, `L420-576`, `L577-712`, `L1137-1170`, `L1780-1864`,
   `L1901-1980`, `L2097-2540`, `L2537-3040`, `L3040-3300`, `L3284-3460`, `L3557-3582`, `L4195-4240`,
   `L5120-5175`, `L8705-8790`, `L9360-9475`, `L10035-10160`, `L10564-10711`, `L10826-10870`,
   `L11960-12115`, `L12187-12300`, `L20099-20200`, `L21725-21900`, `L26600-26760`, plus the helper
   headers (`FUN_0800413c`, `FUN_08003fe4`, `FUN_08010c60`, `FUN_08010c8a`, `FUN_08004160`,
   `FUN_0800d608`).
6. **Host side.** `command grep -an 'GET_REMAIN_LEN'` over
   `tests/recorded/box_wrapper.surface.txt` and `notes/protocol/box_wrapper.md`.
7. **Arithmetic by hand.**
   - The float constants: `0x4316b852` = 150.72, `0x4396b852` = 301.44, `0x436ea3d8` = 238.64,
     `0x40c8f5c3` = 6.28, `0x4048f5c3` = 3.14, `0x45e2147b` = 7234.56, `0x4679d386` = 15988.88.
   - The CV table.
   - The decode trace.

### `0x05` GET_BUFFER_STATE

Read-only: `arm-none-eabi-objdump -D -b binary -m arm -M force-thumb --adjust-vma=0x08003000`
over `0x0800f2a8`-`0x0800f2b2` (the TBB, so case 5 = `0x0800f2b2` + 2 x `0xcb` = `0x0800f448`),
`0x0800f448`-`0x0800f45c`, `0x0800f0c2`-`0x0800f0da` and `0x08011682`-`0x080116a0`.
