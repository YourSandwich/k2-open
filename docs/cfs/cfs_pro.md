# CFS Pro

The CFS that also dries filament: what its dryer does, and when it switches its heaters off. It is another board and another
program than the [CFS](README.md): two chambers with heater, fan and sensors, a screen, four feeders and a hub motor.

| | |
|---|---|
| chip | GigaDevice GD32F30x (Cortex-M4), with RT-Thread nano 4.1.1 |
| connection | [RS485 bus](../rs485.md). There is code for a CAN bus too, but Creality did not finish it: leave it unconnected |
| Creality's image | `fw/cfs/cfs6_100_G31-cfs6_236_000.bin` in firmware `1.1.8.0` |
| commands | as the CFS, and `18` and `19` for the dryer: [protocol](protocol.md) |

## The dryer

Each chamber is dried by itself, at 30 to 85 °C and for four days at most. To dehumidify, it heats for the time you set, and
after that until the air is 5 points drier than the target or 12 hours have passed since the start.

One sensor sits in the air behind the heater, another one in the chamber. Every two seconds the program looks at both, and
switches the heater off when

| What is wrong | How long |
|---|---|
| the air behind the heater has 120 °C or more | - |
| the sensor behind the heater shows -15 °C or less, or 150 °C or more: it is broken or its wire is | - |
| the mains voltage is missing | - |
| the chamber's sensor gives no usable value | four times in a row, 8 s |
| the fan turns slower than 300 rounds a minute | six times in a row, 12 s |
| the air behind the heater is less than 3 °C warmer than at the start, and both sensors show less than 37 °C | in the third minute |
| the air behind the heater did not reach the target, and the chamber did not come within 5 °C of it | in 30 minutes |

When the program hangs, a watchdog restarts the board.

It heats with full power until the chamber is warm enough or the air behind the heater is 15 °C above the target, 95 °C at
most, and then controls the power. The heater's fan runs on for a minute, the one of the case for five. While it dries, the
box turns the spools a little every third minute, but only those whose filament is not in the printer.

**At a target of 65 °C the chamber's sensor reads 60 °C.** Above 35 °C the program adds a fifth of what is over 35, and it
heats, shows and reports by that higher number. On the screen that number is moved towards the target once more: by up to 1
°C after the target was reached once, and before that by half of what is over 70 °C. At a target of 85 °C the screen says 85
when the number is 80.

What goes wrong with the dryer: [in the box](../../notes/issues/cfs_pro.md), [on the printer's
side](../../notes/issues/box_wrapper.md).
