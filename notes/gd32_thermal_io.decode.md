# GD32 heater drive and thermistor input - decode

You need this page when you change or model how the main and nozzle board switch their heaters and read their temperatures.
How to build the boards is on [Main and nozzle board](../firmware/main_and_nozzle/README.md).

How the stock GD32 Klipper images drive the heater pins and sample the thermistors, for the thermal model (`tests/emulator/models.md`). Images
`fw/F008/mcu0_140_G32-mcu0_022_000.bin` (sha256 `846867c1007a8534865c5fd69f5447cdc56c7df50dc3d93b067ff5d22af6b181`, `mcu`) and
`fw/F008/noz0_130_G30-noz0_021_000.bin` (sha256 `6915e65bcbc543857a915ea93e4f0000879c851865efe776d83a8c9354be3208`, `nozzle_mcu`), both linked
at `0x08003000`. Read with `arm-none-eabi-objdump -D -b binary -m arm -M force-thumb --adjust-vma=0x08003000`; addresses are link addresses.

## What klippy sends

From the decoded MCU streams of a live boot (`tests/emulator`, five motor boards,
`empty.gcode`), each heater is a `config_digital_out`, not a `config_pwm_out`, with Klipper's software
PWM cycle:

| Heater | MCU | oid | Pin | `max_duration` | `set_digital_out_pwm_cycle` |
|--------|-----|-----|-----|----------------|-----------------------------|
| extruder | `nozzle_mcu` | 12 | `PB8` | 600000000 (5 s) | `cycle_ticks=12000000` (0.1 s at 120 MHz) |
| bed | `mcu` | 25 | `PC8` | 600000000 | 12000000 |
| chamber | `mcu` | 34 | `PC12` | 600000000 | 12000000 |

Each duty change is a `queue_digital_out oid clock on_ticks`. The sensors are `config_analog_in` on
`nozzle_mcu` `PA0` (oid 11) and `mcu` `PC4` (oid 24) and `PC5` (oids 32, 33, 36: `chamber_heater`,
`chamber_temp`, `chamber_fan`).

## The firmware side

The command table holds 4-byte `command_parser` headers (message id, argument count, flags, parameter
count) followed by the parameter-type and handler pointers (`notes/prtouch_mcu_firmware.md`,
Evidence); the ids are the extracted data dictionaries' (`mcu.dict`: 22 `queue_digital_out`, 23
`set_digital_out_pwm_cycle`, 24 `config_digital_out`, 50 `query_analog_in`). Both images carry the same
handlers at the same addresses:

| Command | `mcu` entry | `nozzle_mcu` entry | Handler |
|---------|-------------|--------------------|---------|
| `queue_digital_out` | `0x0800A530` | `0x0800A50C` | `0x080060D8` |
| `set_digital_out_pwm_cycle` | `0x0800A53C` | `0x0800A518` | `0x08005EF0` |
| `config_digital_out` | `0x0800A548` | `0x0800A524` | `0x08006050` |
| `query_analog_in` | `0x0800A680` | `0x0800A65C` | `0x080040CC` |

The digital-out code is upstream Klipper's `gpiocmds.c`, statement for statement:

- `queue_digital_out` (`0x080060D8`): looks up the oid, allocates a move with `waketime` = `clock` and
  `on_duration` = `on_ticks`, queues it, checks the end time, and when the queue was empty sets the
  timer's function to the load event (`0x08005DDC`, literal `0x08006154`) and adds the timer.
- `set_digital_out_pwm_cycle` (`0x08005EF0`): stores `cycle_ticks` at object `+0x20` with interrupts
  off; refused once moves are queued.
- Load event (`0x08005DDC`): takes the next move, writes the pin on or off with `gpio_out_write`
  (`0x08005DF6`), and for a duty between off and full on switches the timer to the toggle event (literal
  `0x08005EEC`) with the on and off durations at `+0x0C` and `+0x10`.
- Toggle event (`0x08006158`): `gpio_out_toggle_noirq` (`0x0800615E`), then reschedules itself by the on
  or off duration until the next move is due, when it hands back to the load event.
- `gpio_out_write` (`0x0800426C`): port base from the table, bit `1 << (pin & 15)`; a 1 stores the bit
  to `BOP` (`+0x10`), a 0 to `BC` (`+0x14`).
- `gpio_out_toggle_noirq` (`0x08004424`): reads `OCTL` (`+0x0C`); a set bit is cleared through `BC`, a
  clear one set through `BOP`.
- The port table holds `0x40010800`, `0x40010C00`, `0x40011000`, `0x40011400`, `0x40011800`, GPIOA-GPIOE
  (GD32F30x User Manual Rev 3.0, memory map): at `0x0800987C` in `mcu`, `0x0800986C` in `nozzle_mcu`
  (the literal pools differ, the code does not).

The five routines' instructions are identical in both images (`objdump` of each range, pools excluded,
compared). So every heater is software PWM on GPIO: per 0.1 s cycle one `BOP` and one `BC` write to the
heater's port, no timer or PWM peripheral. A model sees it as the level of the heater pin.

The INITIAL_PINS the firmware reports (`!PC8`, `!PC12` among them, `mcu` config line of a real
`klippy.log`) set the heater pins to output low at reset (Klipper's Kconfig: `!` sets a pin low), so a
heater stays off until klippy configures it.

## The thermistor input

`query_analog_in` (`0x080040CC`) schedules Klipper's analog-in sampling; each sample is an ADC0
conversion, which `adc0` model (`tests/emulator/renode/gd32f303.repl`) completes at once with
the reserved input `0x100 + 4 * channel` of the channel in `RSQ0`. A model that writes that input before
a conversion is read with the next sample; channels from the images' ADC pin tables
(`scenarios/mcu_25c.resc`, `nozzle_mcu_25c.resc`): `PA0` 0 on `nozzle_mcu`, `PC4` 14 and `PC5` 15 on
`mcu`.

## Live cross-check

A live boot with the five motor boards and the thermal model (`K2_BOOT_THERMAL=1` through a copy of
`run.sh` with the lines for it; `M104 S60`, `M140 S40`, `M109 S60`, `M190 S40`, both off): the
model (`tests/emulator/renode/HeaterThermal.cs`) logs the duty it saw on the heater pin over every 10 s of
virtual time, and klippy's `queue_digital_out` commands give the duty it commanded (`on_ticks /
12000000` from each command's clock). The commands' 32-bit clocks are unwrapped along each heater's
command stream; the stream starts after klippy's identify (`uptime`, 156.1 s and 157.1 s) with more than
one wrap (35.79 s) between, so the whole wraps before it are the one count that puts the first commanded
heat in the model's first heated window (3 for both). Over the heated windows:

| Heater | Windows | Largest difference |
|--------|---------|--------------------|
| extruder (`nozzle_mcu` oid 12) | 9 | 0.0050 |
| bed (`mcu` oid 25) | 9 | 0.0051 |

Within half a PWM cycle (0.1 s) per 10 s window: the pin carries the commanded duty, edge for edge.
