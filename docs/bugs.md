# Two faults that leave a heater on

**[What goes wrong with a K2 Plus](../notes/issues/README.md)** has all known issues, by what you do with the printer. These
two are told here at length, because in both a heater stays on. The source in this repository has the same bugs, on purpose.

**Do not leave the printer heating unattended because "Klipper will stop it".**

## An overheated sensor does not stop the board

**What you see:** a nozzle sensor breaks **while the nozzle heats up,** and the heater stays at full power for 61 seconds.
With a bed sensor it is 118 seconds. When the sensor breaks at temperature, Klipper stops after one second.

**What to do:** stay beside the printer while it heats, and switch it off when a temperature shows nonsense.

**Why:** in Klipper every board watches its own temperature sensors and switches the heaters off when one leaves its range,
even if the host hangs. Creality changed that on the main and nozzle board: they send a message and **keep heating**. Only
the older main board, `mcu0_130`, still stops.

**What is left:**

- A check on the host every 3 s. Below 0 °C or above 500 °C at the nozzle, in the chamber or on the main board it switches
  all heaters off and shows an error. Klipper itself keeps running.
- **The bed is not checked at all.**
- Klipper's `verify_heater` still runs, but it catches a heater that stays too cold, not one that gets too hot.

If you build your own firmware for these boards, [put the shutdown
back](../firmware/main_and_nozzle/README.md#put-the-heater-safeguard-back). It is one line.

## A print from Fluidd can heat on and ignore the stop button

**What you see:** the print stands still at 0 %, and nozzle and bed stay hot. Once it was paused, by you or by the printer
itself, neither the stop button nor any command does anything.

**When:** before a print that you start from Fluidd, Klipper homes and measures the bed. It happens when that homing fails.

**What to do:** press Fluidd's **emergency stop**, or switch the printer off.
