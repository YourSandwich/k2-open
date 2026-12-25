# prtouch in the GD32 MCU firmware (strain-gauge Z probe)

You need this page when you change or model how the nozzle board and the main board measure a touch. In plain words that is
on [Nozzle probe](../docs/probe.md).

What the stock `1.1.7.0` klipper firmware of the nozzle board and the main board does with the prtouch commands:
how the nozzle board reads its CS1237, decides a trigger and signals it on `PA15`, what it buffers, and what the
main board records on `PC7`. The host side (what klippy sends and reads, and what it computes from the samples)
is `notes/prtouch_v3_wrapper.decode.md`, "MCU probe protocol"; this file answers that section's "For the firmware
model" items (end of this file). The harness's probe model is built on it (`tests/emulator/renode/CS1237.cs`).

Evidence:

- **images**: `fw/F008/noz0_130_G30-noz0_021_000.bin` (sha256 `6915e65b...3208`) and
  `fw/F008/mcu0_140_G32-mcu0_022_000.bin` (sha256 `846867c1...b181`), both linked at `0x08003000`. Offsets
  below are image offsets (runtime address = offset + `0x08003000`), the same in both images unless noted.
- **static**: LLVM 22.1.8 `llvm-objdump -d --triple=thumbv7em-none-eabi` of each image (as `llvm-objcopy -I
  binary -O elf32-littlearm`), with Klipper's command table resolved: its entries are 4-byte `command_parser`
  headers (`msg_id, num_args, flags, num_params`), then the parameter-type and handler pointers; 68 of the 75
  commands in each dictionary match by id and parameter count. Literal-pool loads were resolved to their values.
- **datasheet**: Chipsea CS1237 user manual Rev 1.1 (2014-10-17), the PDF LCSC links for part C77801, sha256 `3c682b95...61a3`.
- **method**: the pressure and step paths were read in the same listings; the
  claims marked *checked* were read in the listing once more, the rest come from the first reading and agree
  with the code around them. Nothing here was run on hardware: every item needs live confirmation.

## Where the code is

The prtouch commands exist in both images, with the same handlers at the same offsets and the same RAM layout;
`cmp` over the code differs only in literal-pool words (flash tables `0x10` higher on `mcu`) and in `bl`
offsets to relocated library routines. Stock uses the pressure part on `nozzle_mcu` and the step part on `mcu`.

| Command (dictionary id) | Handler |
|-------------------------|---------|
| `config_prtouch_pres` (49) | `0x1a70` |
| `start_prtouch_pres` (48) | `0x12c4` |
| `stop_prtouch_pres` (47) | `0x128c` |
| `read_prtouch_pres` (46) | `0xf60` |
| `config_prtouch_step` (45) | `0x18fc` |
| `start_prtouch_step` (44) | `0xb68` |
| `stop_prtouch_step` (43) | `0x123c` |
| `read_prtouch_step` (42) | `0xe88` |
| `cont_prtouch_step` (41) | `0x664` |
| `config/start/stop_prtouch_apax` (40/39/38) | `0x40c` / `0xabc` / `0x47c` |

Helpers, identified from stock handlers that call them: `0x1970` `gpio_out_setup(pin, value)`, `0x1878`
`gpio_in_setup(pin, pull)`, `0x1770` the ADC setup, `0x3c28` `oid_lookup`, `0x3cec` `oid_alloc`, `0x3d30`
`sendf` (its encoder arguments carry the dictionary ids: `0x080097a8` `ack_prtouch`, `0x080097c0`
`resault_prtouch_pres`, `0x080097b8` `resault_prtouch_step`, `0x080097b0` `resault_prtouch_step_cnt`,
`0x080097a0` `resault_prtouch_apax`), `0x126c` pin write, `0x111c` pin read. State blocks: pressure `P` =
`0x200007dc`, step `S` = `0x20001b00`, apax `A` = `0x20000044`. "now" is `DWT_CYCCNT` (`0xe0001004`), 120 MHz.

In this firmware `gpio_in_setup`'s `pull` argument means 0 pull-down, 1 pull-up (its mode codes write `BC` or
`BOP`).

## Configuration

`config_prtouch_pres` (`0x1a70`, *checked*): stores the oid and `idx + 1` (the channel count); sets `swp_pin`
(`PA15`) up as an input (pull-down) and then as a push-pull output driven high (`0x1970(pin, 1)`), so the
board drives the line; with `clk_pin == sdo_pin` sets up the ADC (not used on this board), otherwise `clk_pin`
(`PB13`) as an output driven **high** and `sdo_pin` (`PB14`) as an input with pull-up; acks `0, 0, 0`. The
CS1237 is bit-banged on GPIO, not driven by an SPI peripheral. With `SCLK` held high for more than 100 us the
chip powers down (datasheet 2.5), so it sleeps from configuration to the first read.

`config_prtouch_step` (`0x18fc`): stores the oid and the three stepper oids; sets `swp_pin` (`PC7`) up as an
input with pull-up (this later call overrides the pull-down of the stock `config_endstop` on the same pin);
acks `0, 0, 0`.

## Sampling: polled, not timed

There is no timer, task or interrupt for prtouch. Klipper's `run_tasks` (`0x4180`) has its idle wait replaced
by a polling block (*checked*): whenever no task is requested (`0x41a8`) it marks the task flag idle
(`0x4ba6`), enables interrupts and runs the pressure, step and apax pollers (`0x4ba8` on), repeating until a
task is requested. It never sleeps.

The pressure poller (`0x4baa`, *checked*) runs while `acq_tick` (`P+0x12b8`) is non-zero. In CS1237 mode
(`P+4` clear) it does no time check at all (`0x4bb6` -> `0x4dc4`): every idle pass attempts a read, and the
read returns "no sample" unless the chip signals data ready. **The sample rate is the CS1237's own output
rate**; `acq_tick` (93750 from the host) is used only as an on/off flag, and as the period in ADC mode only.
Each sample's tick is `CYCCNT` at the start of that channel's processing, up to one idle pass after the chip
pulls `DOUT` low.

## The CS1237 transactions

Three routines, byte-identical on both boards (`0x20d0`, `0x2228`, `0x24b0`). `D()` is a delay loop of 10
iterations (`volatile n = 10; while (n) n--;`), roughly 100 cycles (an estimate, not cycle-counted).

Plain read, `0x20d0` (*checked*):

```c
pin_write(SCLK, 0); D();
if (pin_read(DOUT)) {                                  // DOUT high: no data ready
    elapsed = (t[ch] < now) ? now - t[ch] : now;       // t[ch] = P + 0x14 + 4*ch
    if (elapsed <= 0x927bf) return 0x80000000;         // up to 5 ms: no sample this pass
}                                                      // past 5 ms: read anyway
t[ch] = now; D();
for (i = 0; i < 27; i++) {
    pin_write(SCLK, 1); D(); v = (v << 1) | pin_read(DOUT);   // read while SCLK is high
    pin_write(SCLK, 0); D();
}
r = v >> 3; if (v & (1 << 26)) r |= 0xff000000;        // clocks 1-24: the sample, MSB first
return r;                                              // 25-27 (status, force high) dropped
```

This is the datasheet's read (2.6.6): data shifts out on each rising edge, clocks 25-26 carry the update flags,
clock 27 forces `DOUT` high. `0x80000000` cannot be a sign-extended 24-bit value, so it marks "no sample".

Config write `0x24b0(ch, cfg)` and config read `0x2228(ch, &rb)`: the same ready check, but with a 120 ms
timeout (`0xdbba00`); 29 clocks reading as above (the sample is `v >> 5`, sign-extended on bit 28); `DOUT`
switched to a push-pull output driven low; clocks 30-36 send the 7-bit command MSB first (`0x65` write, `0x56`
read), the bit set while `SCLK` is high and held through the fall; clock 37; then for a write, clocks 38-45
drive the low 8 bits of `cfg_regs` MSB first, `DOUT` back to an input with pull-up, clock 46; for a read,
`DOUT` back to an input with pull-up, clocks 38-45 each followed by a read of the bit after the falling edge
(into `rb`, MSB first), clock 46. 46 clocks in all, the datasheet's configuration sequence (2.6.7). The read
zeroes `rb` first, even when the chip is not ready.

`cfg_regs` = 60 = `0x3C` from the host: `SPEED_SEL` 11 (1280 Hz, 0.78125 ms), `PGA_SEL` 11 (128), channel A,
reference output on (datasheet table 11). The chip's reset value is `0x0C` (10 Hz).

## The configuration handshake

Per channel, until the read-back `rb` equals `cfg_regs`, each poll is a configuration transaction instead of a
plain read: a write when `cfgcnt` is even, a read when it is odd (`0x4df4`-`0x4e1a`, `0x51a4`, *checked*).
`cfgcnt` advances on every non-zero return, the "no sample" marker `0x80000000` included (only a sample of
exactly 0 leaves it), so idle passes flip the parity and which of write or read meets a data-ready is
effectively arbitrary; once a read returns `0x3C`, the channel
switches to plain 27-clock reads. Every `start_prtouch_pres` and `start_prtouch_apax` clears `cfgcnt` and `rb`,
so each probe begins with a reconfiguration. A failed handshake does not stop sampling: each configuration
transaction also returns a sample.

## The trigger

Run per channel `c` for each new sample (`0x4dc4`-`0x5196`). Buffers per channel, linear, newest at index
63: `TK[64]` ticks, `RAW[64]` raw samples, `F[64]` filtered samples.

```c
P.tri_chxs = 0;                                        // cleared on every new sample
shift TK, RAW, F down by one; TK[63] = now; RAW[63] = F[63] = x; cnt++;
if (ned_hftr)                                          // a switch: baseline subtraction
    F[63] -= mean of 16 despiked raw samples, 48-63 samples old;
if (ned_tftr)                                          // a switch: 5-wide despike at F[59]
    nn(&F[59], 5);
if (fabsf(lftr) > 0.001 && cnt > 5)                    // lftr = ned_lftr / 1000.0 (0.8)
    F[59] = (int)((1 - lftr) * F[58] + lftr * F[59]);  // first-order low pass
if (cnt < lmt_dead) skip;                              // lmt_dead clamped to >= 64 (0x1318)
L[0..4] = F[59..63]; nn(&L[1], 3); nn(&L[2], 3);
if (F[0] > F[63]) negate L[0..4];                      // sign normalised (F itself is not)
if (L[2] <= L[3] && L[3] <= L[4]                       // rising
    && L[4] >= min_hold + 2 * add_hold                 // 5000 with the board's values
    && L[3] >= min_hold + add_hold                     // 4500
    && L[2] >= min_hold                                // 4000
    && every F[0..60] <= L[2])
    P.tri_chxs |= 1 << c;
```

`nn(a, n)` (`0x2070`) replaces `a[0]` with whichever of `a[0..n-1]` lies nearest `a[-1]`. After the channel
loop (`0x5172`-`0x5192`, *checked*): unless `min_hold == max_hold` (streaming, below), any triggered channel
sets `acq_tick = 0`, which stops sampling and freezes the buffers, and drives `PA15` low. `PA15` stays low
until `stop_prtouch_pres` (set to `sta_swap`) or the next `start_prtouch_pres` (set high, `0x13a2`).

Streaming (*checked* at the branch and the send): with `min_hold == max_hold` each new sample skips the
trigger (`0x4e26`-`0x4e30`). Its two values are packed (`0x3524`) into the channel's two streams at
`P+0xdb8` and `P+0x1038` (`0x50a0`-`0x50c4`). Once the packed size passes 41 bytes (`0x50ce`) they go out
unsolicited as `resault_prtouch_pres` (`0x5106`-`0x5112`), and the streams are cleared (`0x5116`-`0x5162`);
`PA15` is not touched. The host's `READ_PRES` uses this mode (holds 128/128, `prtouch_v3_wrapper.decode.md`,
`cmd_READ_PRES`) and reads the values as sample times and data. In the harness's emulation a `READ_PRES
C=256` receives its 256 samples this way.

What the host's parameters mean, from this code:

- `ned_tftr` and `ned_hftr` are on/off switches; their values (5, 1000) are not used.
- `ned_hftr`, a `%c` field the host fills with 1000: the command parser decodes the full value into 32 bits
  (`0x52c8`-`0x52f2`) and the handler stores the word, so 1000 arrives as 1000 and acts like `TEST_PRES`'s 1.
- `ned_lftr` is the low-pass weight in thousandths (800 -> 0.8).
- `min_hold` and `add_hold` set the three thresholds above. `max_hold` plays no part in the CS1237 trigger;
  equal to `min_hold` it selects streaming, and it matters in ADC mode.
- `lmt_dead` is the number of samples after start before the trigger is evaluated (128: 100 ms at 1280 Hz);
  because it is at least 64, the buffers are full when a trigger can happen.

## Buffers and the read-back

Per channel 64 samples of tick, raw and filtered; up to 4 channels (this board uses 1). `start_prtouch_pres`
clears them (`P+0x14`..`P+0xdb4`). At a trigger they hold the 63 samples before it and the trigger sample,
nothing after; after a stop without a trigger, the last 64.

`read_prtouch_pres` (`0xf60`): `is_src >= 2` replies `tri_chxs` and `buf_len = 64` with empty data;
`is_src == 1` returns `RAW` (the raw 24-bit samples the host uses); `is_src == 0` returns `F`. Items
`idx .. min(idx + len, 64) - 1` are packed, stopping after the item that brings the two encoded fields past 41
bytes. The packing (`0x3524`, `0x34d8`) is the host's `unzip_data` format: each value the difference to the
previous one, 1-4 bytes little-endian, 2-bit length codes four per byte, written from the end. The reply's
`len` field is one more than the items packed when the loop reaches the end of the range (and 1 with nothing
packed when `idx` is past it); the count in the data stream is right.

## Stop and the acks

| Command | Ack `err, expar0, expar1` | Effect |
|---------|---------------------------|--------|
| `config_prtouch_pres` | `0, 0, 0` | |
| `start_prtouch_pres` | `0, 64, 0` | parameters stored, buffers and config state cleared, `PA15` high |
| `stop_prtouch_pres` (*checked*) | `0, 0, 71` | `acq_tick = 0`, then `PA15 = sta_swap` |
| `config_prtouch_step` | `0, 0, 0` | |
| `start_prtouch_step` | `0, 0, 0` | `aqc_tick` stored, buffers cleared |
| `stop_prtouch_step` | `0, PC7 level, 71` | capture off |

`err` is 0 in every prtouch ack; there is no error path. `expar1` 71 (`0x47`) is a constant in both stops,
which the host prints as the firmware version.

## The main board's step capture

The step poller (`0x4bd0`-`0x4c50`) runs while `aqc_tick` (`S+0x10`) is non-zero. It captures `TK`/`Z[64]`
(ticks and the z stepper's position, `stepper_get_position - 0x40000000`, read without masking interrupts)
every `aqc_tick` (46875: 0.39 ms), and also at once whenever `PC7` reads low; at the first capture with `PC7`
low it stops (`aqc_tick = 0`). So the buffer ends at the moment the nozzle board's trigger reached the main
board. `cont_prtouch_step` (`0x664`) replies the three steppers' remaining step counts (0 with empty queues).
`read_prtouch_step` (`0xe88`) is chunked like the pressure read, with the same `len` quirk.

## Pressure during extrusion (apax)

The apax poller (`0x4c52`-`0x4d8a`) shares the CS1237 routines and the per-channel read state, against its own
`cfg_regs`. Per sample it packs the tick, the raw sample and the extruder stepper's speed term, and sends
`resault_prtouch_apax` unsolicited once the packed size passes 41 bytes. It never touches `PA15` or the trigger.

The speed term (`0x4cc4`-`0x4cf6`, *checked*) is signed:

- it comes from the stepper found by `oid_lookup` on the apax config's stepper oid;
- while the word at stepper `+0x14` is non-zero, it is the word at `+0xc` (the step interval, *inference* from
  the name of the term) times -1 when bit 1 of the flags byte at `+0x3c` is set, else +1. Which direction that
  bit marks is not decoded;
- otherwise it is 0.

The packer (`0x3524`, *checked*) codes each value as its signed difference to the previous one, in 1, 2, 3 or
4 bytes by signed range (-128..127, -32768..32767, -2^23..2^23-1, else 4), so a negative term arrives exact.
The host decodes `espds` with `unzip_data(.., signed=False)`, which masks each sum to 32 bits
(`prtouch_v3_wrapper.decode.md`, `unzip_data` 1217). So a negative term reads there as 2^32 minus the
interval.

## What an emulated CS1237 must do for this firmware

- Pull `DOUT` low when a conversion is ready, at the rate its config register selects (10 Hz from reset, 1280
  Hz once the firmware has written `0x3C`), after the datasheet's settling (4 conversion periods at 640/1280
  Hz); release it at clock 27 (or 46) until the next conversion.
- Shift the 24-bit two's-complement sample MSB first on the rising edges of clocks 1-24, the update flags on
  25-26.
- Take the 46-clock configuration sequence: command bits on clocks 30-36 driven by the MCU on `DOUT`, a write's
  byte on 38-45, a read's byte driven back on 38-45 (read by the firmware after each falling edge).
- Power down while `SCLK` stays high for more than 100 us, and resume when it goes low.

The firmware tolerates a chip that never signals ready (it reads after 5 ms anyway, getting -1 for an
all-high line), so a missing or silent model degrades the samples rather than stopping the firmware.

## For `prtouch_v3_wrapper.decode.md`'s firmware items

- `ned_tftr`, `ned_hftr`: on/off switches (despike, baseline subtraction); `ned_lftr`: low-pass weight in
  thousandths. `min_hold` and `add_hold`: thresholds `min`, `min + add`, `min + 2*add` on three successive
  filtered values. `max_hold`: unused by the CS1237 trigger. `lmt_dead`: samples before the trigger is
  evaluated, at least 64.
- `ned_hftr` = 1000 in a `%c` field: stored whole (the parser keeps 32 bits); only its non-zero-ness matters.
- `is_src`: 1 raw samples, 0 filtered, 2 or more the trigger mask and `buf_len` only.
- `sta_swap`: the level `PA15` is set to after the stop.
- `ack_prtouch` `err`: always 0. `expar1` of the stops: the constant 71. `expar0` of `stop_prtouch_step`: the
  `PC7` input level; of `start_prtouch_pres`: 64.
- Buffers: 64 samples per channel; at a trigger, 63 before and the trigger sample, none after.
- The trigger itself: the pressure board drives `PA15` low and stops sampling.

## Uncertainties

- The `D()` delay and the bit times are estimates, not cycle counts.
- The baseline window (16 despiked raw samples, 48-63 old) comes from the first reading and was not derived again; a
  test vector run through the model would confirm it.
- The sign normalisation negates `L` but not `F`, so the `F[0..60] <= L[2]` check is asymmetric for a falling
  curve; that is what the code does, possibly a firmware defect.
- With more than one channel, a later channel's sample clears an earlier channel's trigger bit; irrelevant with
  this board's one channel.
- Whether continuous task load can starve the pollers is inferred from the loop structure.
