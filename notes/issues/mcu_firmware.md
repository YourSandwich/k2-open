# Heaters, main board and nozzle board: known issues

This is how Creality's printer watches its heaters, and what the programs of its two main boards do.

**Worth knowing first:**

<!-- first: heaters-1 mcu0_140-1 mcu-2 mcu-3 -->
1. [A print does not wait until a hot bed has cooled down](#a-print-does-not-wait-until-a-hot-bed-has-cooled-down). Let the
   bed cool to the new temperature before you start the next print.
2. [Late steps come out in one burst instead of stopping the print](#mcu0_140-1). Look for "Timer too close" in `klippy.log`
   when a print has a mark or a shifted layer.
3. [A broken nozzle sensor: full heat for a minute, nobody stops
   it](#a-broken-nozzle-sensor-full-heat-for-a-minute-nobody-stops-it). Stay beside the printer while it heats, and switch it
   off when a temperature shows nonsense. How to put the boards' own stop back:
   [firmware/main_and_nozzle](../../firmware/main_and_nozzle).
4. [A sensor with a short circuit is not noticed, and the print goes
   cold](#a-sensor-with-a-short-circuit-is-not-noticed-and-the-print-goes-cold). Cancel when a temperature on the screen
   jumps far above what you set, and look at the cable.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **`klippy.log`** is in the browser, too: `http://ADDRESS-OF-THE-PRINTER:4408`, among the log files. On the printer it is
  `/mnt/UDISK/printer_data/logs/klippy.log`.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: mcu.py heaters.py mcu0_140 noz0_130 temperature_fan.py fan_feedback -->

## Dangerous

Somebody or the printer can come to harm.

### A broken nozzle sensor: full heat for a minute, nobody stops it

- **What you see:** If the nozzle's sensor breaks while the nozzle heats up, the heater stays on at full power for 61 seconds
  before Klipper stops it. The order to switch off waits behind the heating itself. The bed heats on for 118 seconds. At
  temperature, during a print, Klipper stops after one second.
- **When:** After a fault: a sensor breaks, slips out or loses its plug while the printer heats up.
- **What to do:** Stay beside the printer while it heats, and switch it off when a temperature shows nonsense. How to put the
  boards' own stop back: [firmware/main_and_nozzle](../../firmware/main_and_nozzle).

<details><summary>For programmers: mcu-2, mcu-1</summary>

- **Where:** `mcu.py:705` in Creality's image, `heaters.py:594` in Creality's image, `printer.cfg:27` in Creality's image
- **How to mend it:** Set the targets to 0 directly instead of sending a command that waits (2 lines).
- **In a program of your own:** Heaters off is never a command in a queue. It works at once, whatever the printer does.

<!-- text: mcu-2 -->

**An overheated sensor does not stop the board (read)**

**How likely:** always so; it matters after a fault of a sensor or a heater. **You notice:** nothing: the heater goes
on.

In Klipper each board watches its own temperature sensors. When a reading stays outside `min_temp` and `max_temp`, the
board itself shuts down and the heaters go off, also when the host hangs. Creality changed this. The board now sends a
message, `fakeshutdown` with "mcu0 ADC out of range" or "noz0 ADC out of range", and **keeps running, heaters included**
(`0x080039f8`). The older main board image `mcu0_130` still shuts down.

What is left is a check on the host every 3 s (`mcu.py:645-708`):

- It acts only when a temperature is below 0 °C or above 500 °C.
- For the main board it looks at the chamber and the board's own temperature. **The bed is not looked at**: its branch waits for
  a mark that nothing in stock sets.
- For the nozzle board it looks at the extruder. A nozzle between its `max_temp` of 390 °C and 500 °C stops nothing here.

Creality's `gcode.py`, `heaters.py`, `verify_heater.py` and `mcu.py` were run on a PC with the limits of `printer.cfg`, a made-up
heater and a sensor that breaks:

| The sensor | Breaks while heating up | Breaks during the print |
|---|---|---|
| nozzle, cable open or sensor slipped out | full power for 61 s, then Klipper stops with `key564` | stops after 1 s |
| bed, cable open | full power for 118 s, then `key565` | stops after 1 s |
| nozzle, short circuit that reads 400 °C | - | heater off, the print goes on cold, no message in 5 minutes |
| bed, short circuit that reads 600 °C | - | the same |

The 61 s are the time `verify_heater` allows for one degree. The check on the host does see the broken sensor of the nozzle, but its
`TURN_OFF_HEATERS` waits for the command that runs, and that is the `M109` which waits for the temperature.

Klipper's second guard, `verify_heater`, still runs on the host. It reports a heater that does not heat, not one that
is too hot. If you build your own firmware for these boards, put the shutdown back.

<!-- end of the text -->

**A broken temperature sensor no longer stops the board** (mcu-1)

- **What you see:** A board that measures an impossible temperature only sends a note. With the original Klipper it switches
  its heaters off by itself. The main computer looks every three seconds: at the nozzle below 0 °C or above 500 °C, at the
  bed not at all.
- **When:** After a fault: a sensor or a heater breaks, or a plug is loose.
- **Where:** `mcu.py:645` in Creality's image, `mcu.py:664` in Creality's image
- **How to mend it:** Put the shutdown back into the boards' program
  ([firmware/main_and_nozzle/heater_safeguard.patch](../../firmware/main_and_nozzle/heater_safeguard.patch)).
- **In a program of your own:** The board that owns a heater switches it off by itself when its sensor leaves the allowed
  range, without asking anybody.

<!-- text: mcu-1 -->

The board's own source for its sensors and its heater outputs ran on a PC. The sensor's cable breaks after 6 seconds, and
the computer goes on asking for full heat, as it does when it reads far too little:

| Program | What the board does | Heater on, of 15 seconds |
|---|---|---|
| Creality's | sends "mcu0 ADC out of range" again and again | 14.9 s |
| with the original's line | stops after 0.9 s and switches the heater off | 6.8 s |

<!-- end of the text -->

</details>

## These can cost you a print

They happen without any fault.

### A print does not wait until a hot bed has cooled down

- **What you see:** If the bed is hotter than the new print wants, the printer starts at once. PLA after ABS then begins on a
  bed of up to 100 °C, and the bed is measured at the wrong temperature as well.
- **When:** At times: a print started soon after one with a hotter bed.
- **What to do:** Let the bed cool to the new temperature before you start the next print.

<details><summary>For programmers: heaters-1</summary>

- **Where:** `heaters.py:633` in Creality's image
- **How to mend it:** Wait in both directions, and say so on the screen (3 lines).
- **In a program of your own:** A print starts at its temperature, whether the bed comes from above or from below, and the
  screen shows how long that takes.

</details>

### Asking for the speed of the fans stops the printer

- **What you see:** The call "get_cx_fan_status" is built wrong and fails inside. The printer then stops, also in the middle
  of a print.
- **When:** By hand: a program of your own that uses this call.
- **What to do:** Ask for the object `fan_feedback` instead, it has the same numbers.

<details><summary>For programmers: fan_feedback-1</summary>

- **Where:** `fan_feedback.py:90` in Creality's image, `webhooks.py:281` in Creality's image
- **How to mend it:** Take the request as an argument and answer it (2 lines).
- **In a program of your own:** A failed request ends with an error for the one who asked, and the print goes on.

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### A sensor with a short circuit is not noticed, and the print goes cold

- **What you see:** A short circuit in a sensor's cable reads as far too hot. The printer switches that heater off and says
  nothing about it: for the nozzle up to a reading of 500 °C, for the bed always. The print goes on cold. The first message
  may come from the extruder's motor, when nothing comes out any more.
- **When:** After a fault: a cable that is squeezed or rubbed through.
- **What to do:** Cancel when a temperature on the screen jumps far above what you set, and look at the cable.

<details><summary>For programmers: mcu-3</summary>

- **Where:** `mcu.py:664` in Creality's image, `mcu.py:696` in Creality's image
- **How to mend it:** Report every reading above max_temp, the bed's too (6 lines).
- **In a program of your own:** A temperature that is impossible, or changes faster than it can, stops the heater and pauses
  the print.

<!-- text: mcu-3 -->

More under mcu-2.

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="heaters-2"></a>**After you stop a print, the next one can begin too cold.** Start it a second time, or switch the
  printer off and on after a print that you stopped.
- <a name="heaters-3"></a>**A temperature that is too high is not refused.** Look at the target on the screen after you typed
  a temperature.
- <a name="mcu0_140-1"></a>**Late steps come out in one burst instead of stopping the print.** Look for "Timer too close" in
  `klippy.log` when a print has a mark or a shifted layer.
- <a name="mcu0_140-3"></a>**A second update without switching off is refused.** Switch the printer off and on before you
  repeat an update, also when [BM0110](../../docs/errors.md#110) or [BM0111](../../docs/errors.md#111) comes.
- <a name="mcu0_140-2"></a>**A board whose clock does not start stays silent for good.** Switch the printer off for a minute
  and on again. If the board stays silent, it needs a repair.
- <a name="mcu0_140-8"></a>**A board that cannot write its own memory stays without a program.** Switch the printer off and
  on: the next start tries again. If the message stays, the board needs a repair.
- <a name="noz0_130-3"></a>**The extruder's motor can keep the board in the head from starting.** Switch the printer off and
  on when the head's board does not answer ([BM0111](../../docs/errors.md#111)).

<details><summary>More about each of these, also for programmers</summary>

<details><summary>After you stop a print, the next one can begin too cold (heaters-2)</summary>

- **What you see:** The mark that ends a wait at a stop stays set when no wait was running. The next command that waits for a
  sensor's temperature returns at once, and what follows works too cold or too hot.
- **When:** At times: a print from Fluidd, a cleaning of the nozzle or a calibration after a print was stopped.
- **Where:** `heaters.py:490` in Creality's image, `heaters.py:656` in Creality's image
- **How to mend it:** Clear the mark at the start of every wait (1 line).
- **In a program of your own:** A stop ends the waits that run and leaves nothing behind.

</details>

<details><summary>A temperature that is too high is not refused (heaters-3)</summary>

- **What you see:** A temperature that is too high brings no message. The printer takes the highest one it allows instead:
  `M104 S999` heats the nozzle to 350 °C. The bed ends at 120 °C and the chamber at 60 °C. The original Klipper refuses such
  a number.
- **When:** By hand: a typing mistake in a command, a macro or the slicer.
- **Where:** `heaters.py:620` in Creality's image
- **How to mend it:** Refuse the number with an error, as the original does (4 lines).
- **In a program of your own:** A number out of range is refused, never bent.

</details>

<details><summary>Late steps come out in one burst instead of stopping the print (mcu0_140-1)</summary>

- **What you see:** When the printer's computer is too slow for a moment, steps of a motor come too late. The original
  Klipper stops then. Creality's boards send the late steps in one burst, as fast as they can, and print on: the motor stands
  still and then jerks. After a longer delay they stop too.
- **When:** At times: the computer is busy, for example with a camera, an upload or an update.
- **Where:** [mcu0_140.md](../../notes/boards/mcu0_140.md#tasks-timers-state-machines)
- **How to mend it:** Count these cases and show them, and stop when there are several in a second (10 lines).
- **In a program of your own:** A late step is never hidden. The screen says that the print may be off, and at which height.

<!-- text: mcu0_140-1 -->

**The program**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| A timer that comes too late is set to the present moment and logged as "Timer too close" instead of stopping the board. The steps behind it follow at the shortest distance until they have caught up; none is left out | at times, when the host is late. A jerk of the motor, and what it makes of the print was not measured | `0x080070ec` | run on a PC, see below |
| The accelerometer is read once per wait although its memory is full: about 384 of 1600 samples per second arrive, not evenly spaced, and frequencies above 192 Hz fold into the lower ones. Input shaping works on that signal. How far it moves the result was not measured | always. A less exact calibration of the input shaper; how much is not known | nozzle, `0x08004e78` | emulated |
| If the crystal does not start, the board stops in an endless loop, before the watchdog runs | after a fault. The board does not answer | `0x08003cb6` | read |
| A second request through the bridge to the extruder motor while one runs gets no answer | not known. A request without an answer | `0x080034ac` | read |
| That bridge asks for every byte by a timer, about 92000 times per second, for up to 2 s | always. Nothing | `0x08003858` | read |
| No calculation uses the processor's floating point unit | always. Nothing | `0x080087b4` | read |
| `query_gpio_status` reports what the pin is set to, not what it reads | by hand: a console command. A wrong value | `0x08003424` | read |
| `debug_write` can write any address, as in upstream Klipper. Stock never uses it | by hand. Nothing | - | read |

**Late steps, tried on a PC**

The boards' own source for the scheduler and the steps ran with a made-up clock of 120 MHz: 300 mm/s at 80 steps for a
millimetre, and the computer falls silent for a moment. The original stops at once in each of these cases.

| The message comes late by | With short moves (60 steps) | With long moves (1200 steps) |
|---|---|---|
| 0.2 ms | 4 steps in a row at full rate | the same |
| 2 ms | 53 steps in a row | the same |
| 5 ms | stops: "Stepper too far in past" | 134 steps in a row |
| 20 ms | stops | 539 steps in a row |
| 100 ms | stops | stops |

Full rate is one step in 4.7 µs, as if the head moved at 2.7 m/s. Where the board did not stop, all 4800 steps came. It stops when it is
still more than 1 ms behind at the end of a move.

<!-- end of the text -->

</details>

<details><summary>A second update without switching off is refused (mcu0_140-3)</summary>

- **What you see:** When an update of a board is started again without switching off, the new program is written behind the
  first one. The check then refuses it, and the board stays without a program until the next start.
- **When:** After a fault: an update that broke off and is repeated at once.
- **Where:** [mcu0_boot.md](../../notes/boards/mcu0_boot.md#flash-writes)
- **How to mend it:** Start at the first place again with every new update (1 line).
- **In a program of your own:** An update can be repeated as often as you like, and the old program stays until the new one
  is proven.

<!-- text: mcu0_140-3 -->

More under [mcu_util-1](flashing.md).

<!-- end of the text -->

</details>

<details><summary>A board whose clock does not start stays silent for good (mcu0_140-2)</summary>

- **What you see:** If the board's crystal does not swing, its program waits for it without an end, before the part that
  restarts a hanging board is on.
- **When:** After a fault: the board's crystal is broken.
- **Where:** [mcu0_140.md](../../notes/boards/mcu0_140.md#reset-and-boot),
  [mcu0_boot.md](../../notes/boards/mcu0_boot.md#reset-and-start-up)
- **How to mend it:** Give the wait a limit and go on with the clock inside the chip (6 lines).
- **In a program of your own:** A board that cannot start says why, on every way it still has.

<!-- text: mcu0_140-2 -->

More under mcu0_140-1.

More under [mcu_util-1](flashing.md).

<!-- end of the text -->

</details>

<details><summary>A board that cannot write its own memory stays without a program (mcu0_140-8)</summary>

- **What you see:** When a block cannot be written in three tries, the board says so and the updater stops: the board has no
  program ([BM0110](../../docs/errors.md#110), in the head [BM0111](../../docs/errors.md#111)). In an update repeated without
  switching off, bad blocks count as good, and only the check sum at the end refuses them.
- **When:** After a fault: the board's own memory is worn or broken. A bad cable does not lead here, that is mcu_util-1.
- **Where:** [mcu0_boot.md](../../notes/boards/mcu0_boot.md#flash-writes)
- **How to mend it:** End the update at the block that failed, and say so.
- **In a program of your own:** An update stops at the first block that cannot be written, and names it.

</details>

<details><summary>The extruder's motor can keep the board in the head from starting (noz0_130-3)</summary>

- **What you see:** The head's board waits for an update at each start. If the motor's board behind it talks at that moment,
  it can take that for an update and go on waiting.
- **When:** Not known: never seen.
- **Where:** [noz0_boot.md](../../notes/boards/noz0_boot.md#the-start-decision-0x08000a62-0x08000a7e)
- **How to mend it:** Listen only to the printer's side while it waits.
- **In a program of your own:** A board starts its program by itself after a short time, whatever is said on its cables.

</details>

</details>

## Annoying, but the print goes on

- <a name="mcu0_140-4"></a>**After FIRMWARE_RESTART the boards let you wait 15 seconds.**
- <a name="mcu0_140-9"></a>**The boards' loader accepts odd programs of your own.** Use the build script of this repository,
  it makes programs that fit.
- <a name="noz0_130-1"></a>**The vibration sensor loses three quarters of its readings.**
- <a name="noz0_130-2"></a>**A second question to the extruder's motor stays without an answer.**
- <a name="temperature_fan-1"></a>**The fan at the back knows only off and full.** Raise the point in the slicer's start
  code: `SET_TEMPERATURE_FAN_TARGET TEMPERATURE_FAN=chamber_fan TARGET=45`.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>After FIRMWARE_RESTART the boards let you wait 15 seconds (mcu0_140-4)</summary>

- **What you see:** After a reset both boards wait for an update first, 16 s on the main board and 15 s at the nozzle. When
  you switch on, the printer speaks to them at once and starts them. After `FIRMWARE_RESTART` nobody does. That wait also
  makes them easy to rescue.
- **When:** Always, after `FIRMWARE_RESTART`.
- **Where:** [mcu0_boot.md](../../notes/boards/mcu0_boot.md#the-start-decision-0x08000072-0x08000098), `mcu_update:117` in
  Creality's image
- **How to mend it:** Wait only when the last start failed or an update was announced (10 lines).
- **In a program of your own:** A board starts at once, and still can be rescued after two failed starts.

<!-- text: mcu0_140-4 -->

More under [mcu_util-1](flashing.md).

<!-- end of the text -->

</details>

<details><summary>The boards' loader accepts odd programs of your own (mcu0_140-9)</summary>

- **What you see:** A length of 0 starts an update that never ends, the last byte of a program with an odd length is lost,
  and a wrong start address ends in an endless loop. Switching off and on gives a new chance each time.
- **When:** By hand: a program that you built yourself.
- **Where:** [mcu0_boot.md](../../notes/boards/mcu0_boot.md#command-loop-0x080000a0)
- **How to mend it:** Check length and start address before the first block (4 lines).

</details>

<details><summary>The vibration sensor loses three quarters of its readings (noz0_130-1)</summary>

- **What you see:** The sensor measures 1600 times a second, but the board fetches only about 384 of them, at uneven times.
  The calibration of the vibrations works with that poorer signal. How far the result is off was not measured.
- **When:** Always, in a vibration calibration.
- **Where:** [lis2dw_mcu_firmware.md](../../notes/lis2dw_mcu_firmware.md#the-query)
- **How to mend it:** Fetch all readings that wait in the sensor each time (8 lines).
- **In a program of your own:** Every reading of the sensor is used, and a calibration says how good its signal was.

<!-- text: noz0_130-1 -->

More under mcu0_140-1.

<!-- end of the text -->

</details>

<details><summary>A second question to the extruder's motor stays without an answer (noz0_130-2)</summary>

- **What you see:** The nozzle board passes messages to the extruder's motor. While one is under way a second one gets no
  answer, and Klipper asks again.
- **When:** Not known.
- **Where:** [mcu0_140.md](../../notes/boards/mcu0_140.md#the-transparent-uart-usart2-0x40004800)
- **How to mend it:** Let the second message wait (15 lines).
- **In a program of your own:** Messages to the motor wait in line.

<!-- text: noz0_130-2 -->

More under mcu0_140-1.

<!-- end of the text -->

</details>

<details><summary>The fan at the back knows only off and full (temperature_fan-1)</summary>

- **What you see:** It starts at full speed when the chamber passes 35.5 °C, also with materials that like it warm, and often
  while the bed is still heating.
- **When:** Always, once the chamber passes 35.5 °C without a chamber temperature in the file.
- **Where:** `temperature_fan.py:151` in Creality's image
- **How to mend it:** Use the steady control that Klipper has, with a lowest speed (3 lines).
- **In a program of your own:** The fan follows the temperature smoothly and knows from the material how warm the chamber may
  get.

<!-- text: temperature_fan-1 -->

More under [printer-10](klipper.md).

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="mcu0_140-5"></a>**The console shows what a pin should do, not what it does.**
- <a name="mcu0_140-6"></a>**The boards do not check the number of sensors and motors.**
- <a name="mcu0_140-7"></a>**Small mistakes in the levelling code, without a known effect.**
- <a name="mcu0_140-10"></a>**Creality's published source does not give the program that they ship.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The console shows what a pin should do, not what it does (mcu0_140-5)</summary>

- **What you see:** The command that asks for the state of a pin gives back what the program has set and not what is really
  there.
- **When:** By hand: a console command for tests.
- **Where:** [mcu0_140.md](../../notes/boards/mcu0_140.md#crealitys-handlers-beyond-the-existing-decodes)
- **How to mend it:** Read the pin (1 line).

<!-- text: mcu0_140-5 -->

More under mcu0_140-1.

<!-- end of the text -->

</details>

<details><summary>The boards do not check the number of sensors and motors (mcu0_140-6)</summary>

- **What you see:** The board does not check how many channels the levelling sensor has, nor whether a motor of the bed was
  named twice. Too many write over its memory.
- **When:** Never with Klipper: it names four channels at most, in order, and each motor once. Only with a program of your
  own that talks to the board.
- **Where:** [`prtouch_v3.c:311`](../../firmware/main_and_nozzle/src/prtouch_v3.c#L311),
  [`z_align.c:112`](../../firmware/main_and_nozzle/src/z_align.c#L112)
- **How to mend it:** Compare the number with the size of the table (2 lines).
- **In a program of your own:** A board checks each number it is given and answers with an error when it does not fit.

</details>

<details><summary>Small mistakes in the levelling code, without a known effect (mcu0_140-7)</summary>

- **What you see:** An answer with sensor data can claim one value too many, another carries the number of the wrong part,
  and after a broken-off alignment of the bed two pins stay at the level for driving down. The boards never use the part of
  the chip that calculates faster.
- **When:** Always, or after a fault.
- **Where:**
  [nozzle_firmware.md](../../notes/protocol/nozzle_firmware.md#what-prtouch_v3o-does-firmwaremain_and_nozzlesrcprtouch_v3c),
  [`z_align.c:247`](../../firmware/main_and_nozzle/src/z_align.c#L247)
- **How to mend it:** One line each.

</details>

<details><summary>Creality's published source does not give the program that they ship (mcu0_140-10)</summary>

- **What you see:** Three lines stand in another order there. Built as published, the nozzle board's program differs by 32
  bytes from the one on the printer. This repository has the order set right and builds the same bytes.
- **When:** Always, when you build the published source yourself.
- **Where:** [`stock-src-order.patch:1`](../../firmware/main_and_nozzle/stock-src-order.patch#L1)
- **How to mend it:** One patch of 693 bytes, it is here.
- **In a program of your own:** Whoever publishes a source checks that it gives the program that is shipped.

</details>

</details>
<!-- end of the issues -->

## For programmers

`mcu0_140` is the program of the main board, `noz0_130` that of the nozzle board, both built from Creality's Klipper.
`1.1.7.0` to `1.1.8.2` ship the same images (`mcu0_140_G32-mcu0_022_000`, `noz0_130_G30-noz0_021_000`). An address is in the
image as it runs. How to build the same bytes: `notes/protocol/nozzle_firmware.md`. [The marks](README.md#the-marks) of the
folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**The two closed objects**

`z_align.o` and `prtouch_v3.o` are part of both programs, and Creality ships them without source. The C source in
`firmware/main_and_nozzle/src/` reproduces these defects.

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| The number of a pressure channel is not checked. More than four corrupt the board's memory | by hand: a changed configuration. The board may stop | `config_prtouch_pres`, `read_prtouch_pres` | read |
| Setting the channels up in descending order leaves only the last one counted | by hand: a changed configuration. A sensor that is not read | `config_prtouch_pres` | read |
| The length in an answer with pressure or step data is one too high when the data ended before the message was full | at times. Nothing known | `read_prtouch_pres`, `read_prtouch_step` | read |
| The result of one probe method carries the object number of another | always. Nothing | `prtouch_apax_task` | read |
| Adding the same Z motor twice counts as two and can reach past the end of the table | by hand: a changed configuration. The board may stop | `config_z_align_add` | read |
| When a Z alignment is broken off while rising, the direction pins end at the level for descending | after a fault. Nothing known | `z_align_task` | read |

**The public source gives another image (built)**

**How likely:** always, if you build it as published. **You notice:** an image that differs from stock's by 32 bytes.

Built as published, `CrealityOfficial/K2_Series_Klipper` `V1.1.3.13` gives a nozzle image of 30840 bytes. The one shipped
with it, and in stock, has 30872. The order of three lines in its makefile and in one list of commands differs from what
Creality used. `firmware/main_and_nozzle/stock-src-order.patch` sets it right, and the build is then byte-identical.

</details>
