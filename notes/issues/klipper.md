# Klipper and its settings: known issues

Klipper is the program that moves and heats the printer. This is what Creality's version of it and its settings do wrong,
beside the parts that have a page of their own.

**Worth knowing first:**

<!-- first: printer-5 printer-2 toolhead-1 printer-15 virtual_sdcard-1 -->
1. [A height you correct on the screen is gone at the next
   print](#a-height-you-correct-on-the-screen-is-gone-at-the-next-print). Enter the correction in your slicer, as the Z
   offset of the printer. It then holds for every file.
2. [Heat that you switch on by hand never goes off by itself](#heat-that-you-switch-on-by-hand-never-goes-off-by-itself).
   Switch the heaters off yourself, and look after a print that has paused.
3. [A move past the edge is left out, and the next line with
   it](#a-move-past-the-edge-is-left-out-and-the-next-line-with-it). Look at the slicer's warning about the build volume, and
   cancel the print when this message comes.
4. [A chamber that cools down can end a long print](#a-chamber-that-cools-down-can-end-a-long-print). Keep lid and door shut
   while the chamber is heated, or set the chamber 10 °C lower.
5. [A print from Fluidd can hang while hot, and Stop does
   nothing](#a-print-from-fluidd-can-hang-while-hot-and-stop-does-nothing). Press Fluidd's emergency stop, or switch the
   printer off.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **`klippy.log`** is in the browser, too: `http://ADDRESS-OF-THE-PRINTER:4408`, among the log files. On the printer it is
  `/mnt/UDISK/printer_data/logs/klippy.log`.
- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: klippy.py gcode.py gcode_move.py toolhead.py virtual_sdcard.py pause_resume.py reactor.py extruder.py exclude_object filament_switch_sensor.py metadata.py bl24c16f.py printer.cfg -->

## Dangerous

Somebody or the printer can come to harm.

### After a power cut, Resume without filament hangs while hot

- **What you see:** After a power cut you press "Resume printing", and no filament is in the head: the printer waits, cold
  and without a word about filament. If you then press Resume, it heats and homes, [TR0116](../../docs/errors.md#116) comes,
  and Klipper takes no command any more, not even Stop. Nozzle and bed stay hot.
- **When:** After a power cut, with a print from the spool holder whose filament does not reach the head any more.
- **What to do:** Push filament in as far as the head before you press Resume. If it hangs already: emergency stop in Fluidd
  (port 4408), then switch the printer off and on.

<details><summary>For programmers: gcode_move-4</summary>

- **Where:** `gcode_move.py:494` in Creality's image, `filament_switch_sensor.py:55` in Creality's image
- **How to mend it:** Let the message about the empty spool wait until the resume is through (10 lines).
- **In a program of your own:** Nothing waits for a step that waits for it. Stop needs no turn.

<!-- text: gcode_move-4 -->

The resume holds the lock of the G-code and waits for the step for the empty spool, which wants the same lock for its
`PAUSE`. The emergency stop does not ask for that lock (`webhooks.py:390`).

**Tried on a PC** with Creality's Klipper and `master-server`, no filament in the head after a power cut:

| You press | What happens |
|---|---|
| "Resume printing" | it waits as if paused, nozzle and bed stay cold, no word about filament |
| Resume | nozzle and bed heat to the temperatures of the print, the axes home, TR0116 comes. From here on no command gets through |
| Stop | the screen stays at "stopping", the heaters stay on. A command typed on a web page gets no answer, and `RESTART` does not work either |
| the emergency stop of a web page | works at once: Klipper stops, and the boards switch the heaters off. The screen still shows TR0116 and "stopping" until the printer is switched off and on |
| `RESTART` after that | nothing for 100 s: it waits for the same lock. Only switching off and on helps |
| filament in the head first, then Resume | it heats, homes, goes on at the layer of the power cut and prints to the end |

In the last row only the sensor was made to report filament. Whether the strand reaches the nozzle and the first line has no
gap was not tried.

<!-- end of the text -->

</details>

### The watch over the nozzle's heater is three times slower than usual

- **What you see:** While the nozzle heats up it may take a minute for a single degree before Klipper calls it a fault. The
  original Klipper wants two degrees in 20 seconds. A sensor that has slipped out of its place is noticed that much later.
- **When:** After a fault: the sensor sits loose, for example after a change of the nozzle.
- **What to do:** Make sure that the sensor's cable sits well after each change of the nozzle, and stay near for the first
  heating.

<details><summary>For programmers: printer-1</summary>

- **Where:** `printer.cfg:27` in Creality's image, `printer.cfg:28` in Creality's image, `verify_heater.py:22` in Creality's
  image
- **How to mend it:** Use Klipper's own values for the nozzle, 20 seconds and 2 °C (2 lines).
- **In a program of your own:** The watch compares the temperature with what this heater can do at this power, and stops
  within seconds.

</details>

### Heat that you switch on by hand never goes off by itself

- **What you see:** There is no time limit for heat. What you switch on by hand stays on until somebody switches it off. When
  a print pauses, the nozzle goes to 140 °C, but the bed and the chamber stay hot, for days if nobody comes. The original
  Klipper switches everything off after ten minutes without work.
- **When:** Always: heating by hand, and a print that waits after a pause or a fault.
- **What to do:** Switch the heaters off yourself, and look after a print that has paused.

<details><summary>For programmers: printer-2, master-server-57</summary>

- **Where:** `printer.cfg:43` in Creality's image
- **How to mend it:** A time limit in printer.cfg (1 line), with a rule of its own for a paused print: there the limit would
  let bed and motors go, and the print is lost.
- **In a program of your own:** Heat without work goes off after a time that you choose. A paused print keeps its bed warm
  for some hours and tells you before it lets go.

**The heaters never switch off by themselves** (master-server-57)

- **What you see:** The printer never switches its heaters off by itself. A nozzle or a bed that you heated by hand stays hot
  for days: Klipper's time limit for an idle printer is set to three years.
- **When:** By hand: you heat up on the screen, in the app or in Fluidd and walk away.
- **Where:** `idle_timeout.py:25` in Creality's image,
  [`AppModeIdle.c:23`](../../programs/master_server/Control/AppModeIdle.c#L23)
- **How to mend it:** Switch them off after half an hour without a print and without a pause (10 lines).
- **In a program of your own:** Without a print the heaters go off after half an hour. You can change the time, and a paused
  print is left alone.

<!-- text: master-server-57 -->

Klipper's own timer for an idle printer, run on a PC with a made-up clock after somebody heated by hand: with Creality's
setting (`timeout: 99999999`) it switches the heat off after 3.17 years, without that line after 10 minutes. What Creality's
main program does at rest was read: it looks at faults, the light and its records, not at the heaters.

<!-- end of the text -->

</details>

### A levelling that fails leaves nozzle and bed hot

- **What you see:** When a levelling fails, the nozzle stays at 140 °C and the bed at 50 °C or more, without a limit. A
  failure while the nozzle is wiped leaves it at up to 220 °C. The command that switches the heaters off stands at its end
  and is not reached.
- **When:** After a fault: a levelling that you started on the screen or in Fluidd ends with an error.
- **What to do:** Switch nozzle and bed off yourself on the screen, or switch the printer off.

<details><summary>For programmers: printer-18</summary>

- **Where:** `gcode_macro.cfg:1024` in Creality's image,
  [`GcodeCmdResAnl.c:4550`](../../programs/master_server/Control/GcodeCmdResAnl.c#L4550)
- **How to mend it:** Switch the heaters off when the levelling answers with an error (3 lines).
- **In a program of your own:** A command that heats switches its heat off on every way out, also after an error.

</details>

### A watch that fails once stays off, and nobody is told

- **What you see:** An error inside a timed task is only written to the log, and that task never runs again while the printer
  goes on. This can hit any watch, also the one over a heater. The original Klipper shuts down.
- **When:** After a fault: an internal error in such a task. Not seen for a heater.
- **What to do:** Do not leave the printer heating unattended.

<details><summary>For programmers: reactor-1</summary>

- **Where:** `reactor.py:168` in Creality's image, `reactor.py:170` in Creality's image
- **How to mend it:** Shut down when the task belongs to heaters or motion, start the others again (10 lines).
- **In a program of your own:** Each watch over heat or motion stops the printer when it fails itself.

</details>

### A print from Fluidd can hang while hot, and Stop does nothing

- **What you see:** When the homing or the measuring before a print started from Fluidd fails, the print stands at 0 % with
  hot nozzle and bed. Neither Stop nor any command works.
- **When:** After a fault: the homing or the measuring fails. Not when you start from the screen.
- **What to do:** Press Fluidd's emergency stop, or switch the printer off.

<details><summary>For programmers: virtual_sdcard-1</summary>

- **Where:** `virtual_sdcard.py:1355` in Creality's image,
  [bugs.md](../../docs/bugs.md#a-print-from-fluidd-can-heat-on-and-ignore-the-stop-button)
- **How to mend it:** Catch the error and end the print (5 lines).
- **In a program of your own:** A failed start switches the heaters off and says why.

<!-- text: virtual_sdcard-1 -->

**A print from Fluidd whose homing fails heats on, and a pause locks Klipper (emulated)**

**How likely:** after a fault: the homing before the bed measurement fails. **You notice:** the print stands at 0 %, and
nozzle and bed stay hot. After a pause no button and no command does anything any more.

`printer.cfg` has `forced_leveling: true`, so Klipper homes and measures the bed itself before a file that Fluidd starts. It
does that outside every `try` (`virtual_sdcard.py:1355`), and Creality's `reactor.py:167-172` catches what comes out and only
writes it to the log, where Klipper would shut down and switch the heaters off. The print's handler ends there. It never
comes to line 1493, which sets `work_timer` back to `None`, so Klipper goes on saying `printing`.

The next pause waits in `do_pause` (`virtual_sdcard.py:464-468`) until `work_timer` is `None`, for ever, and holds the lock
of the G-code queue meanwhile (`gcode.py:422-425`). Every later command waits behind it, the stop too. A stop that comes
before any pause first switches the heaters off (`SAVE_ENDPRINT`, `gcode_move.py:815-823`) and then waits in the same place
(read, not seen).

In the emulated printer homing failed with `key22`, with stock's files as with ours. Four seconds later `master-server` sent
a pause, because the emulated fan at the nozzle gives no signal, and right after it the page's stop. A minute later Klipper
still heated to 140 °C and 50 °C and answered no G-code. Fluidd's emergency stop did work: Klipper shut down at once.

**To mend it:** put line 1355 into a `try` whose `except` switches the heaters off, sets `work_timer` to `None` and gives
`print_stats` the error.

<!-- end of the text -->

</details>

## These can cost you a print

They happen without any fault.

### The part that is being printed cannot be left out

- **What you see:** When a part fails you want to leave it out and print the others on. The printer refuses exactly while it
  works on that part. Only the console shows a line. On the screen the part stays marked as if it were left out.
- **When:** Always, while the head is at the part you choose.
- **What to do:** Choose it again when the head works at another part, or type `EXCLUDE_OBJECT CURRENT=1` in the console.

<details><summary>For programmers: exclude_object-1, display-server-19</summary>

- **Where:** `exclude_object.py:229` in Creality's image
- **How to mend it:** Take the test out, as in the original Klipper (3 lines).
- **In a program of your own:** A failed part is left out at once, and the head leaves it without a mark.

**An object that cannot be left out stays ticked** (display-server-19)

- **What you see:** When you leave out an object that is being printed at that moment, the printer refuses, and a message
  says so for one second. The object stays ticked in the list all the same, as if it had worked. It is still printed.
- **When:** At times.
- **Where:** [`ui_Screen_ExcludeObject.c:876`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ExcludeObject.c#L876)
- **How to mend it:** Draw the page again after the answer (5 lines).

</details>

### The CFS flushes too fast through a smaller nozzle

- **What you see:** The printer does not notice a changed nozzle. If the size is not set on the screen, the CFS flushes as
  for the old one: with a 0.2 mm nozzle twice as fast as it should.
- **When:** At times: a changed nozzle whose size was not set on the screen.
- **What to do:** Set the nozzle's size on the screen each time, then switch the printer off and on.

<details><summary>For programmers: extruder-1</summary>

- **Where:** `extruder.py:362` in Creality's image
- **How to mend it:** Ask for the size after each change of the nozzle, and take it over at once (4 lines).
- **In a program of your own:** The file says which nozzle it was made for. A print does not start with another one.

<!-- text: extruder-1 -->

**A new nozzle size does not reach the limits until a restart (low, read)**

**How likely:** at times: after the nozzle size was changed on the screen. **You notice:** with stock's configuration hardly
anything: pulls and pushes of the filament keep the old nozzle's speed limit.

`SET_NOZZLE_DIAMETER` computes the new limits and saves the size (`kinematics/extruder.py:362-384`). But it stores the
largest line as `self.max_extrude_ratio`, and the check reads `self.__max_extrude_ratio` (`:306`), another variable. And the
move planner has a copy of its own, `info_array`, that is filled once at the start (`:253-259`). Stock's configuration allows
a line of 100 mm2 (`max_extrude_cross_section`), so no move is refused because of it. Restart Klipper after changing the
size.

The CFS's flush speed does follow at once: it is scaled by the size over 0.4 mm. So a size that was not changed on the screen
makes the CFS push too fast through a smaller nozzle, for a 0.2 mm one twice as fast.

<!-- end of the text -->

</details>

### With a 0.8 mm nozzle, prints with the CFS stop with BM2355

- **What you see:** After a change of the nozzle's temperature the printer corrects its height with the next move. If that is
  a flush, it runs at the extruder's limit: 16 mm of filament in 0.05 s instead of 5 s. The board in the head stops. A 0.4 mm
  nozzle gets it in 0.1 s: the print goes on, but none melts that fast.
- **When:** Always, in the third flush at the start of a print with the CFS, when the file has the start code of Creality
  Print 7 (looked at in 7.3).
- **What to do:** With every nozzle: in the slicer's start code move the line `M104` of the third `FLUSH_START` block above
  the line `G1 F60`.

<details><summary>For programmers: extruder-2</summary>

- **Where:** `bed_mesh.py:270` in Creality's image, `extruder.py:222` in Creality's image,
  [`prtouch_v3_wrapper.py:1122`](../../klipper/modules/prtouch_v3_wrapper.py#L1122)
- **How to mend it:** Set `max_extrude_only_velocity` in printer.cfg (1 line), and correct the height with a move of its own
  (4 lines).
- **In a program of your own:** A correction of the height never changes the speed of another move. The extruder's limit fits
  its motor and not the size of the nozzle.

<!-- text: extruder-2 -->

The start code of Creality Print 7.3 is the same for all four nozzles of the K2 Plus. Its third flush begins like this:

```
; FLUSH_START
G1 F60
M400
M104 S[nozzle_temperature_initial_layer]
G1 E{90 * 0.18} F...
```

`M104` changes the target, and with it the height that makes up for the longer or shorter nozzle, by some hundredths of a
millimetre. The next move gets it (`bed_mesh.py:270`). So the flush is no longer a push of filament alone but a move in
height of 0.02 mm, and its speed is that of the 0.02 mm. The 16.2 mm of filament have to be ready in the same time. What
holds them back is the limit for the extruder alone. `printer.cfg` sets none, so Klipper calculates it from the size of the
nozzle.

Played on a PC with Creality's `bed_mesh.py` and move planner, 16.2 mm that should take 4.87 s:

| Nozzle | Time | Speed of the filament | Steps a second |
|---|---|---|---|
| 0.2 mm | 0.33 s | 53 mm/s | 25,000 |
| 0.4 mm | 0.10 s | 213 mm/s | 99,000 |
| 0.6 mm | 0.06 s | 479 mm/s | 222,000 |
| 0.8 mm | 0.05 s | 719 mm/s | 334,000 |
| 0.8 mm, `M104` above `G1 F60` | 4.87 s | 3.3 mm/s | 1,500 |
| 0.8 mm, `max_extrude_only_velocity: 60` | 0.27 s | 60 mm/s | 28,000 |

In the last row but one the empty `G1 F60` takes the change of the height upon itself. Creality writes the two lines in this
order at every change of colour; only the start has them the other way round. A change of colour that flushes 36 mm or less
has no `G1 F60` and runs too fast as well. Higher than 50 mm above the bed the height is not corrected any more, and all is
well.

Three owners tell of the stop in Creality's forum
([thread](https://forum.creality.com/t/k2-plus-bm2355-at-third-cfs-start-purge-with-0-8-mm-nozzle/53168)), also with 1.1.8.0.
The log that one of them shows has the new target, then the corrected height, and 0.4 s later "Stepper too far in past". They
got rid of it by moving `M104` behind the flushes.

<!-- end of the text -->

</details>

### A number that cannot be read can stop the printer in mid-print

- **What you see:** A number that is wrong or out of range gives a warning and an empty value. Many commands then fail inside
  and shut the printer down, where the original Klipper gives an error.
- **When:** At times: a wrong number in a file or macro, for example a negative pause.
- **What to do:** Check your own macros and start code after each change with a short print.

<details><summary>For programmers: gcode-1</summary>

- **Where:** `gcode.py:108` in Creality's image, `gcode.py:112` in Creality's image
- **How to mend it:** Raise an error as the original does (3 lines).
- **In a program of your own:** A wrong value is an error with the line's number, and the print pauses.

</details>

### Files without blanks between the words print nothing

- **What you see:** In a file with lines like G1X10Y20 each line is an unknown command. The original Klipper reads them.
- **When:** Rare: slicers and tools other than the usual ones.
- **What to do:** Switch off "compact" or "no spaces" output in the tool that made the file.

<details><summary>For programmers: gcode-2</summary>

- **Where:** `gcode.py:296` in Creality's image
- **How to mend it:** Split the line at its letters as the original does (5 lines).
- **In a program of your own:** Read every form the original reads, tested with its own examples.

</details>

### A pause that a slicer writes as M0 or M601 is passed over

- **What you see:** The printer knows a pause in a file only as `PAUSE` or `M25`, and as `M600` while "resume after a power
  cut" is on. It passes over `M0`, `M1` and `M601` and prints on; only the console says so. The magnet or nut that should go
  in is missing.
- **When:** Always, with a file that has such a pause.
- **What to do:** Let the slicer write `PAUSE`, and look for `M0`, `M1`, `M600` and `M601` in the file.

<details><summary>For programmers: gcode-6</summary>

- **Where:** `gcode.py:536` in Creality's image, `virtual_sdcard.py:1228` in Creality's image,
  [`GcodeCmdResAnl.c:2038`](../../programs/master_server/Control/GcodeCmdResAnl.c#L2038)
- **How to mend it:** Take them for a pause, as it is done with `M600` (3 lines).
- **In a program of your own:** Every usual pause command pauses. A command that is not known is shown once, with its line in
  the file.

</details>

### A damaged move in a file stops the whole printer

- **What you see:** A move that cannot be read, such as "G1 X10 Y" or a speed of 0, shuts the printer down in mid-print. The
  original Klipper stops the print with a message.
- **When:** Rare: a damaged or hand-made file.
- **What to do:** Slice the file again.

<details><summary>For programmers: gcode_move-1</summary>

- **Where:** `gcode_move.py:285` in Creality's image, `gcode_move.py:282` in Creality's image
- **How to mend it:** Raise the usual command error (2 lines).
- **In a program of your own:** A wrong line pauses the print and shows the line.

</details>

### A height you correct on the screen is gone at the next print

- **What you see:** The height of the nozzle (Z offset) that you correct on the screen holds for that print. At the start of
  the next one both the printer's main program and the start macro set it back to zero.
- **When:** Always, with a height corrected on the screen.
- **What to do:** Enter the correction in your slicer, as the Z offset of the printer. It then holds for every file.

<details><summary>For programmers: printer-5</summary>

- **Where:** `gcode_macro.cfg:499` in Creality's image,
  [`AppModeSdPrint.c:150`](../../programs/master_server/Control/AppModeSdPrint.c#L150)
- **How to mend it:** Keep the user's height in a file of its own and add it in the start macro (6 lines).
- **In a program of your own:** The height belongs to the build plate and the nozzle, is kept with them, and the screen shows
  it before each print.

</details>

### A fan that the printer does not have switches the part fan instead

- **What you see:** The printer knows three fans. An order for a fourth one, as slicers send it for a fan that sucks air out
  (`M106 P3`), sets the fan that cools the print. With "off" the cooling stops in the middle of the print.
- **When:** At times: a slicer profile with an exhaust fan or air filter.
- **What to do:** Switch the exhaust fan or air filter off in the slicer's printer or filament settings.

<details><summary>For programmers: printer-6</summary>

- **Where:** `gcode_macro.cfg:276` in Creality's image, `gcode_macro.cfg:340` in Creality's image
- **How to mend it:** Leave the order out when the number is too high (2 lines).
- **In a program of your own:** An order for something the printer does not have is left out and named once.

</details>

### A chamber that cools down can end a long print

- **What you see:** When the chamber was warm and falls more than 15 °C below its goal, the printer stops the print after 6
  to 80 seconds and calls it a broken heater ([CP2559](../../docs/errors.md#2559)).
- **When:** At times: the lid or the door is opened for long, or the room is cold, in a print with a heated chamber.
- **What to do:** Keep lid and door shut while the chamber is heated, or set the chamber 10 °C lower.

<details><summary>For programmers: printer-15</summary>

- **Where:** `printer.cfg:248` in Creality's image
- **How to mend it:** Pause and ask instead of stopping Klipper (10 lines).
- **In a program of your own:** A cold chamber pauses the print and says so. It goes on when the chamber is warm again.

<!-- text: printer-15 -->

**The chamber's heater check waits four days, then stops the print (medium, tested)**

**How likely:** not known: a chamber target the printer cannot reach or hold. **You notice:** a chamber heater that does not
heat is not reported; a long print ends with `key559`, "Heater chamber_heater not heating at expected rate".

`[verify_heater chamber_heater]` has `check_gain_time: 345600` (96 h; Klipper's own value is 20 s), `hysteresis: 15` and
`max_error: 80` (`cfg/printer.cfg:247-251`). Stock's `extras/verify_heater.py`, run on a PC with made-up temperatures and a
target of 60 °C:

| The chamber | Klipper |
|---|---|
| stays at 40 °C | stops 96 h after the last degree it gained |
| stays at 46 °C, within the 15 °C | goes on |
| was warm and drops to 44, 40 or 30 °C | stops after 80, 16 or 6 s |
| too cold while its heater is held off, as it is while the bed heats | goes on (`verify_heater.py:59-63`, `heaters.py:280`) |

Whether a real chamber cools that far, with the lid off for example, was not measured.

<!-- end of the text -->

</details>

### A move past the edge is left out, and the next line with it

- **What you see:** The print pauses at a move outside the printer's limits. The line that follows it is lost as well, and
  after a Resume the print goes on with these gaps.
- **When:** At times: a model or a purge line that goes past the edge, or a file made for a larger printer.
- **What to do:** Look at the slicer's warning about the build volume, and cancel the print when this message comes.

<details><summary>For programmers: toolhead-1</summary>

- **Where:** `toolhead.py:547` in Creality's image, `virtual_sdcard.py:1450` in Creality's image
- **How to mend it:** Check the file's limits before the print, and run the lost line after the pause (6 lines).
- **In a program of your own:** Check the whole file before the start and say which part does not fit.

<!-- text: toolhead-1 -->
OrcaSlicer wrote such files itself at the end of 2025, when a flush went into the infill: [moves to X154071200 and worse
after a change of filament](https://github.com/OrcaSlicer/OrcaSlicer/issues/11562). The time that the slicer shows for the
print gives them away: days instead of hours.
<!-- end of the text -->

</details>

### A file with speed limits from another Klipper stops the print

- **What you see:** The printer shuts down in mid-print when a line sets the speed limits only by names it does not know,
  such as `MINIMUM_CRUISE_RATIO`, or by none.
- **When:** At times: a slicer profile or a macro made for the original Klipper.
- **What to do:** Take such lines out of the slicer's start code, or add a value it knows, for example `ACCEL=5000`.

<details><summary>For programmers: toolhead-3</summary>

- **Where:** `toolhead.py:780` in Creality's image
- **How to mend it:** Write the limits as text again, as the original does (6 lines).
- **In a program of your own:** Take every command of the original Klipper, or refuse it with a message before the print
  starts.

<!-- text: toolhead-3 -->

**`SET_VELOCITY_LIMIT` without a value it knows shuts Klipper down (medium, read)**

**How likely:** at times: a slicer profile or a macro made for upstream Klipper. **You notice:** Klipper shuts down with
`key60`, also during a print.

In upstream Klipper this command without parameters prints the limits. In stock the line that writes the text is commented
out while the line that prints it is not (`toolhead.py:767-780`). So the call ends in "Internal error on command" (`key60`)
and a shutdown, during a print too. The same happens when it names only parameters stock does not have, such as upstream's
`MINIMUM_CRUISE_RATIO`, or only values that are no number. Slicer profiles and macros written for upstream can do that. Name
at least one of `VELOCITY`, `ACCEL`, `ACCEL_TO_DECEL` or `SQUARE_CORNER_VELOCITY`. Everything in stock that sends the command
does.

<!-- end of the text -->

</details>

### A strange character in a file hangs the printer

- **What you see:** A character that the printer cannot read cancels the print, and the cancel waits for itself. The heaters
  go off, but the printer stands still and takes no more commands.
- **When:** Rare: a file with names or comments in an old character set.
- **What to do:** Switch the printer off and on. Slice the file again with plain letters in the names of the objects.

<details><summary>For programmers: virtual_sdcard-2</summary>

- **Where:** `virtual_sdcard.py:1384` in Creality's image, `virtual_sdcard.py:467` in Creality's image
- **How to mend it:** Read such characters as a question mark (1 line).
- **In a program of your own:** Text in a file can never stop a print.

</details>

### After Pause and Resume some lines are printed twice

- **What you see:** In files that do the colour change themselves the printer loses a few bytes of its place at every colour
  change. After a Pause and Resume it reads some lines again, beginning in the middle of one.
- **When:** Always, after the first colour changes of a file with several colours from Creality Print 7, which writes each
  change as `M8200` lines.
- **What to do:** Avoid a pause in a print with several colours.

<details><summary>For programmers: virtual_sdcard-4</summary>

- **Where:** `virtual_sdcard.py:1449` in Creality's image
- **How to mend it:** Move the place on for a skipped line too (1 line).
- **In a program of your own:** The place in the file is that of the last line that was carried out, tested with every kind
  of file.

</details>

### A flush volume with a decimal point: the file never prints

- **What you see:** One flush volume such as 79.5 in the file, and the printer cannot read what the file says about itself.
  The print stands at 0 % with nozzle and bed hot. After Stop every other print is refused, too ("SD busy" in Fluidd), until
  the printer is switched off and on.
- **When:** Always, with a file of OrcaSlicer or Bambu Studio that holds such a volume.
- **What to do:** Round the flush volumes in the slicer to whole numbers. If a print stands like this, press Stop, then
  switch the printer off and on.

<details><summary>For programmers: virtual_sdcard-19</summary>

- **Where:** `metadata.py:420` in Creality's image, `virtual_sdcard.py:958` in Creality's image, `virtual_sdcard.py:1295` in
  Creality's image
- **How to mend it:** Read the numbers as decimals (1 line), and take a file without data as one without changes of colour (2
  lines).
- **In a program of your own:** What cannot be read in a file costs only that value, never the print.

<!-- text: virtual_sdcard-19 -->

`metadata.py` reads a file for the printer and answers with a record. For OrcaSlicer, Bambu Studio and SuperSlicer it turns
each entry of `flush_volumes_matrix` into a number with `int()` (line 420). `79.5` raises an error, the program ends without
an answer, and `virtual_sdcard.py` goes on with an empty record (`:958`). For Creality's own slicer the code takes decimals
(`:1060`).

The loop that prints asks this record before every line whether the file changes colours itself (`:1295`, called in `:1426`),
outside of any `try`. With an empty record that is an error at the first line. The reactor writes it into the log and never
calls the loop again. The state stays "printing", and the mark for a running loop (`work_timer`) stays set. So every later
start is refused as "SD busy".

Four files of 43 moves, printed on a PC with Creality's `virtual_sdcard.py`, `metadata.py` and `reactor.py`:

| File | Moves sent | The next file |
|---|---|---|
| flush volumes in whole numbers | 43 | prints |
| one of them `79.5` | 0 | refused, "SD busy" |
| no flush volumes | 43 | prints |
| whole numbers, but an apostrophe in the name | 0 | refused, "SD busy" |

The last one fails at another place (virtual_sdcard-3).

<!-- end of the text -->

</details>

### A file damaged by a power cut leaves the printer hot and still

- **What you see:** When a power cut has damaged the print file near its beginning, "Resume printing" heats nozzle and bed,
  and then nothing moves. The screen shows no error, and the heat stays on without a limit. After Stop each later print hangs
  in the same way, until the printer is switched off and on.
- **When:** Rare: after a power cut that damaged the first 512 KB of the print file.
- **What to do:** Press Stop: the heaters go off. Then switch the printer off and on, and slice and upload the file again.

<details><summary>For programmers: virtual_sdcard-20</summary>

- **Where:** `virtual_sdcard.py:782` in Creality's image, `virtual_sdcard.py:1085` in Creality's image,
  `virtual_sdcard.py:1374` in Creality's image
- **How to mend it:** End the print with 2572 when the place was not found (4 lines), and take the mark back at the end of a
  print (1 line).
- **In a program of your own:** A file that cannot be read ends the print with a message, and the heaters go off.

<!-- text: virtual_sdcard-20 -->
`check_Tn` reads the file outside the `try` that would give 2572: its first 512 KB, and up to 2.5 MB while it finds no moves.
The error is only written to the log, and the printer goes on without a place to return to. The timer that should bring the
head back ends with an error and is never marked as done, and the print waits for that mark. Stop does not take it back
either, so the next print waits for it too.

**Tried on a PC** with Creality's Klipper and `master-server`: one byte that is no text, in four files at four places. Each
time the nozzle stood at 202 °C and the bed at 50 °C, nothing moved and no error came. Stop ended the print each time, and
both went to 0. A sound file started on the screen after such a Stop: the printer heated, homed and measured the bed, and
then stood at the first line, nozzle at 140 °C and bed at 60 °C, without an error. Stop worked there too. Without the damaged
file before it the same file printed to its end.

A damaged place shortly before the power cut did no harm: the printer had found its place before it came there, and printed
on to the end.
<!-- end of the text -->

</details>

### A start code without temperatures stops the printer

- **What you see:** The start macro has values of its own for a missing temperature, but then uses only what the file gave.
  Without `BED_TEMP` or `EXTRUDER_TEMP` it hands on an empty number, and the printer stops with an internal error
  ([XS2060](../../docs/errors.md#2060)).
- **When:** By hand: a start code of your own.
- **What to do:** Give both, as in `START_PRINT EXTRUDER_TEMP=220 BED_TEMP=60`.

<details><summary>For programmers: printer-7</summary>

- **Where:** `gcode_macro.cfg:503` in Creality's image, `gcode_macro.cfg:511` in Creality's image
- **How to mend it:** Use the two values worked out at the top of the macro (6 lines).
- **In a program of your own:** A print starts only when its temperatures are known, and says which one is missing.

</details>

### With old macros the part fan does not turn

- **What you see:** The newer settings switch the part fan by a second pin, and only the newer macros know it. Whoever puts
  an older `gcode_macro.cfg` back after an update prints without that fan.
- **When:** By hand: an older `gcode_macro.cfg` put back after an update.
- **What to do:** After an update write your own macros into the new `gcode_macro.cfg`, do not put the old file back.

<details><summary>For programmers: printer-13</summary>

- **Where:** `gcode_macro.cfg:1236` in Creality's image
- **How to mend it:** Switch the second pin in Klipper itself, not in a macro (5 lines).
- **In a program of your own:** Your own macros lie in a file of their own that no update touches and that replaces nothing
  of the printer's.

</details>

### A second Resume switches the nozzle's heat off

- **What you see:** Resume reads the nozzle's temperature from a note and wipes the note at once. A second Resume, pressed
  while the first one still heats or after it broke off, finds 0 °C there: the heat goes off, 82 mm more are pushed out, and
  the print goes on with a nozzle that gets cold.
- **When:** By hand: Resume in Fluidd and on the screen, or twice in Fluidd, within a minute. Or after a fault: the first
  Resume ended with a message.
- **What to do:** Press Resume once and wait two minutes. If the nozzle's target then shows 0 °C, set the right temperature
  by hand at once.

<details><summary>For programmers: printer-23</summary>

- **Where:** `gcode_macro.cfg:891` in Creality's image, `gcode_macro.cfg:926` in Creality's image
- **How to mend it:** Wipe the note only when the print runs again, and do nothing when it is not paused (3 lines).
- **In a program of your own:** A print knows its own temperatures. Resume can be repeated after an error, and two of them
  never run one after the other.

<!-- text: printer-23 -->
An owner of a K2 describes it after a pause over night: [the second Resume sets the nozzle to 0 °C and pushes
cold](https://github.com/CrealityOfficial/K2_Series_Klipper/issues/10). There the first one had stopped with "Must home axis
first".
<!-- end of the text -->

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### After a power cut the nozzle can have the wrong temperature

- **What you see:** The print goes on at an older temperature when the file wrote the last one with something behind the
  number, as in "M104 S250 T0".
- **When:** After a power cut, with such files.
- **What to do:** Look at the nozzle's temperature after a resume and correct it.

<details><summary>For programmers: gcode-4</summary>

- **Where:** `gcode.py:369` in Creality's image
- **How to mend it:** Read the number up to the next blank (1 line).
- **In a program of your own:** Store the temperature itself, not the text of the command.

</details>

### A resume after a power cut goes on although a step failed

- **What you see:** When the homing, the bed or the filament does not do what it should, only the log says so, and the print
  goes on from a half restored state.
- **When:** After a power cut: one of the steps before the print goes on fails.
- **What to do:** Stay with the printer during a resume after a power cut.

<details><summary>For programmers: gcode_move-2</summary>

- **Where:** `gcode_move.py:727` in Creality's image
- **How to mend it:** Stop the resume and say which step failed (4 lines).
- **In a program of your own:** A resume is a list of steps, and each one has to succeed.

</details>

### After a failed levelling, Fluidd prints on when the spool is empty

- **What you see:** A levelling switches the filament sensor in the head off and switches it on again at its end. When it
  fails, the sensor stays off. A print that you then start in Fluidd goes on without filament when the spool on the holder
  runs out. A later levelling that works does not switch it on again.
- **When:** After a fault: a levelling, a vibration test or a Z calibration failed, and the next print from the spool holder
  starts in Fluidd. A print from the screen switches the sensor on.
- **What to do:** Start the next print on the screen, or switch the printer off and on first.

<details><summary>For programmers: printer-21</summary>

- **Where:** `gcode_macro.cfg:992` in Creality's image, `gcode_macro.cfg:1026` in Creality's image, `gcode_macro.cfg:806` in
  Creality's image, `gcode_macro.cfg:1203` in Creality's image,
  [`box_wrapper.py:4775`](../../klipper/modules/box_wrapper.py#L4775)
- **How to mend it:** Switch the sensor on again when the command answers with an error (4 lines).
- **In a program of your own:** What a command switches off for itself comes back on every way out, also after an error.

</details>

### After a power cut a part of one layer is printed twice

- **What you see:** The interrupted layer is printed again from its beginning, over the part of it that is already there.
- **When:** After a power cut, with files that mark their layers.
- **What to do:** You can do nothing about it.

<details><summary>For programmers: virtual_sdcard-5</summary>

- **Where:** `virtual_sdcard.py:1158` in Creality's image
- **How to mend it:** Store the place every few seconds as well, and go on from there (15 lines).
- **In a program of your own:** Store place and position at each stop of the power, and go on at the same point.

</details>

### A power cut in the first millimetre ends the print

- **What you see:** After a power cut in the first millimetre the printer does not offer to go on: up to there it stores no
  place.
- **When:** After a power cut in the first layers, up to 1 mm of height.
- **What to do:** Start the print again.

<details><summary>For programmers: virtual_sdcard-6</summary>

- **Where:** `virtual_sdcard.py:1168` in Creality's image
- **How to mend it:** Store from the second layer on (1 line).
- **In a program of your own:** The place is known from the first line on. A print can be taken up at any height.

</details>

### A fault of the memory for power cuts ends the whole print

- **What you see:** While it prints, the printer notes its place in a small memory chip again and again. If the chip does not
  answer one single time, the whole printer stops ([XS2000](../../docs/errors.md#2000)), although the print itself does not
  need it.
- **When:** After a fault: the chip or its line fails for a moment in a print. A chip that is dead stops the printer already
  at each start, until that setting is off.
- **What to do:** Switch the printer off and on. If it comes back, print with "resume after a power cut" off until the board
  is repaired. `M600` does nothing then.

<details><summary>For programmers: bl24c16f-1</summary>

- **Where:** `virtual_sdcard.py:1184` in Creality's image, `bl24c16f.py:262` in Creality's image,
  [errors.md](../../docs/errors.md#a-board-stops)
- **How to mend it:** Let a write that fails end the notes for this print, with one message (10 lines).
- **In a program of your own:** Notes for a resume are a help. When they fail, say so and print on.

<!-- text: bl24c16f-1 -->

The chip hangs on a small helper program of Klipper's on the printer's own computer (`klipper_mcu`). Creality's copy of it, run on a
PC with a made-up chip and Creality's own `serialhdl.py`:

| The chip | Notes that come back | The helper |
|---|---|---|
| works | 10 of 10 | runs on |
| misses one single write | 3, then none | stops: "Unable write i2c device" |

When one of its boards or helpers stops, Klipper stops the whole printer; that half was read here (`mcu.py`).

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="gcode-3"></a>**A lone G1 stops the printer.** Do not type G1 alone.
- <a name="klippy-1"></a>**Security: settings that can run as a program.** Use only settings files whose maker you trust.
- <a name="printer-4"></a>**The wait for the chamber's temperature has no end.** Close lid and door, or cancel and set a
  lower chamber temperature in the slicer.
- <a name="printer-20"></a>**No slow cooling after ABS, ASA or PC.** Leave door and lid closed until the bed is cold.
- <a name="printer-24"></a>**A cancel can drive the head into finished parts.** Press Pause, then cancel, if no finished part
  is taller than 5 cm: the nozzle goes up to 5 cm first. With a taller part let the print end.
- <a name="printer-29"></a>**Own files that are included with a star stop all saving.** Give each file a line of its own. Or
  include one file that names the others.
- <a name="printer-32"></a>**Fluidd shows Creality's test commands as plain buttons.** Press only buttons that you know, and
  hide the others in Fluidd's settings under Macros. The emergency stop ends what you started.
- <a name="toolhead-5"></a>**The first move after a factory reset can stop the printer.** Wait some minutes after a factory
  reset before you move anything.
- <a name="virtual_sdcard-15"></a>**Security: a print file is not checked enough.** Print no files from people you do not
  know.
- <a name="virtual_sdcard-7"></a>**Switching off "resume after a power cut" switches off more than that.** Leave "resume
  after a power cut" on.
- <a name="virtual_sdcard-9"></a>**An internal error in a print looks like a pause.** When a print stands paused and nobody
  paused it, look into `klippy.log` for "Traceback".
- <a name="virtual_sdcard-8"></a>**A print whose file is gone stops the whole printer.** Switch the printer off and on.
- <a name="virtual_sdcard-16"></a>**A cancelled print cannot be taken up again.** Press Pause, not Cancel, when you only want
  to look at something.
- <a name="virtual_sdcard-18"></a>**The last line of a file is left out when no line end follows it.** Let such a file end
  with an empty line.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A lone G1 stops the printer (gcode-3)</summary>

- **What you see:** G1 or G0 with nothing behind it breaks the command reader. Typed into the console it shuts the printer
  down, in a file it stops the print.
- **When:** Rare: a typing mistake, or an empty move in a file.
- **Where:** `gcode.py:245` in Creality's image
- **How to mend it:** Look at the length first (1 line).
- **In a program of your own:** Any line of any length is read without an error inside.

</details>

<details><summary>Security: settings that can run as a program (klippy-1)</summary>

- **What you see:** Text out of the settings files can run as a program when Klipper starts.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Settings are data. Nothing in them is ever run.

</details>

<details><summary>The wait for the chamber's temperature has no end (printer-4)</summary>

- **What you see:** A file that waits for the chamber's temperature (`M191`) stands there for ever when it cannot be reached.
  Nothing says why the print does not start. The watch over that heater speaks up only after four days.
- **When:** At times: the lid or the door is open, the room is cold, or the chamber's heater is broken.
- **Where:** `gcode_macro.cfg:386` in Creality's image, `heaters.py:594` in Creality's image
- **How to mend it:** End the wait when the temperature has not risen for ten minutes, and say so (10 lines).
- **In a program of your own:** A wait shows what it waits for and how long it will take, and asks when it does not come
  closer.

**A chamber heater that does not heat is reported after four days** (printer-3)

- **What you see:** The watch over the chamber's heater waits 96 hours for the first degree. Until then a broken heater, or a
  chamber that cannot get so warm, gives no message.
- **When:** After a fault: a broken heater. Also in a cold room, or with the lid off.
- **Where:** `printer.cfg:249` in Creality's image
- **How to mend it:** Set a time that fits the chamber, about 15 minutes for the first degrees (1 line).
- **In a program of your own:** Say after some minutes how warm the chamber will get, and ask whether to print at that
  temperature.

<!-- text: printer-3 -->

More under printer-15.

<!-- end of the text -->

</details>

<details><summary>No slow cooling after ABS, ASA or PC (printer-20)</summary>

- **What you see:** At the end of a print nozzle, bed and chamber are switched off at once, and the fan at the back blows
  until the chamber is down to 35 °C. Large parts of ABS, ASA or PC can crack or come loose when they cool that fast.
- **When:** Always, after a print with a hot chamber.
- **Where:** `gcode_macro.cfg:644` in Creality's image, `gcode_macro.cfg:650` in Creality's image, `gcode_macro.cfg:365` in
  Creality's image
- **How to mend it:** Lower bed and chamber in steps when the chamber was heated (10 lines in the end macro).
- **In a program of your own:** The filament says how fast a part may cool. Bed and chamber go down together at that speed,
  and the screen says when you can open the door.

</details>

<details><summary>A cancel can drive the head into finished parts (printer-24)</summary>

- **What you see:** When a print that makes its parts one after another is cancelled, the head rises only 2 mm above the
  layer in work and then crosses the bed to the cutter or the back. A finished part that is taller stands in its way.
- **When:** At times: parts printed one after another, and a cancel while a lower one is in work.
- **Where:** `gcode_macro.cfg:585` in Creality's image, [`box_wrapper.py:4407`](../../klipper/modules/box_wrapper.py#L4407)
- **How to mend it:** Rise above the highest layer printed so far (4 lines).
- **In a program of your own:** The printer remembers how high the parts on the bed are and never crosses the bed below that.

</details>

<details><summary>Own files that are included with a star stop all saving (printer-29)</summary>

- **What you see:** With a line like [include custom/*.cfg] in printer.cfg the printer reads your files, but can save nothing
  any more: no levelling, no belts, no test of the heaters. The message is "Unable to parse existing config on SAVE_CONFIG".
- **When:** By hand: a line with a star in printer.cfg. The original Klipper can do it.
- **Where:** `configfile.py:421` in Creality's image
- **How to mend it:** Look the star up as it is done for reading (3 lines).
- **In a program of your own:** What can be read can also be saved.

<!-- text: printer-29 -->
Creality's Klipper also takes saved values out of the files that `printer.cfg` includes. It opens the path of each such line
as it stands, and there is no file called `*.cfg`. **Tried on a PC** with Creality's `configfile.py`: with `[include
custom/own.cfg]` the value is saved, with `[include custom/*.cfg]` it is refused. The file is read in both cases, so nothing
looks wrong until the first levelling. Found by the author of
[k2-override-stick](https://github.com/xeladotbe/k2-override-stick/blob/main/docs/DESIGN.md).
<!-- end of the text -->

</details>

<details><summary>Fluidd shows Creality's test commands as plain buttons (printer-32)</summary>

- **What you see:** Almost 90 inner commands of Creality's stand in Fluidd as buttons, without a word of what they do. One
  homes 3000 times with the nozzle at 140 °C (`A_G28_test`), one heats to 220 °C and leaves the heat on (`EXTRUDE_TEST`), one
  heats to 320 °C (`NOZZLE_PID_HIGH`).
- **When:** By hand: you press one of them. Fluidd does not ask before, not even during a print.
- **Where:** `gcode_macro.cfg:1156` in Creality's image, `gcode_macro.cfg:1137` in Creality's image, `gcode_macro.cfg:859` in
  Creality's image
- **How to mend it:** Begin the names of inner commands with an underscore, then Fluidd hides them (about 75 names).
- **In a program of your own:** Only what an owner can use is a button, and each one says in a line what it does.

<!-- text: printer-32 -->
Fluidd in the image lists every macro whose name does not begin with `_`: 89 of the 94 in Creality's four files. A new macro
is visible and stays usable while printing. `TEST_HOME` homes 100 times, `A_G28_test` 3000 times, and then measures 1000
times. `EXTRUDE_TEST` does not wait for its 220 °C: it pushes 100 mm only when the nozzle is hot already.
<!-- end of the text -->

</details>

<details><summary>The first move after a factory reset can stop the printer (toolhead-5)</summary>

- **What you see:** The folder for the printer's notes is missing, and the move that wants to write there shuts the printer
  down.
- **When:** Not known: the first start after a wipe, before the other programs have run.
- **Where:** `toolhead.py:401` in Creality's image
- **How to mend it:** Make the folder, and never stop a move because of a note (3 lines).
- **In a program of your own:** A note that cannot be written is a line in the log.

<!-- text: toolhead-5 -->

**First boot shuts down on the first move (medium)**

**How likely:** not known: the first start after a wipe. **You notice:** Klipper shuts down with `key60` at the first move.

At boot stock opens `/mnt/UDISK/creality/userdata/box/remain_material_data.json`, `.../box/tn_data.json` and
`.../config/maintenance_item.json` with `O_WRONLY|O_CREAT|O_TRUNC` (strace) and logs `ENOENT` when the directory is absent;
it does not create the directory. Worse, every `toolhead.move` calls `record_z_pos` (`toolhead.py:506`), which opens
`.../config/z_pos.json` for writing (`toolhead.py:401`): with the directory absent the first `G1` raises `FileNotFoundError`
and the printer shuts down with `key60` "Internal error on command" (in the emulated printer, an XY-only `G1 X120 Y120` after
`SET_KINEMATIC_POSITION`; with the directories present the same file runs to the end). The directories are named only by
binaries `/etc/init.d/app` starts at `START=99` (`master-server`, `app-server`, `Monitor`; strings), after klipper at `55`;
no init script creates them. *Inference*: on the first boot after a wipe, motion before those services have run shuts the
printer down, and box and maintenance state are not written until a later boot. Not seen on a printer.

<!-- end of the text -->

</details>

<details><summary>Security: a print file is not checked enough (virtual_sdcard-15)</summary>

- **What you see:** What belongs to a print file is not checked enough before it is used.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** What comes from outside is checked in one place before anything uses it.

</details>

<details><summary>Switching off "resume after a power cut" switches off more than that (virtual_sdcard-7)</summary>

- **What you see:** The printer then no longer counts layers, a filament change by hand in the file (`M600`) does nothing,
  and the last picture of a time-lapse is not taken.
- **When:** Always, with this switch off.
- **Where:** `virtual_sdcard.py:1208` in Creality's image, `virtual_sdcard.py:1233` in Creality's image,
  `virtual_sdcard.py:1267` in Creality's image
- **How to mend it:** Ask for the switch only where the place is stored (3 lines).
- **In a program of your own:** One switch does one thing.

</details>

<details><summary>An internal error in a print looks like a pause (virtual_sdcard-9)</summary>

- **What you see:** The print stands as "paused", and no message says what happened.
- **When:** After a fault: an error in the printer's own program.
- **Where:** `virtual_sdcard.py:1470` in Creality's image, `virtual_sdcard.py:1504` in Creality's image
- **How to mend it:** Report the error and set the state to "error" (2 lines).
- **In a program of your own:** Every stop has a reason that the screen shows.

</details>

<details><summary>A print whose file is gone stops the whole printer (virtual_sdcard-8)</summary>

- **What you see:** The printer shuts down with an internal error ([XS2060](../../docs/errors.md#2060)) instead of saying
  that the file was not found.
- **When:** Rare: the file was deleted, or the USB stick pulled, just before the start.
- **Where:** `virtual_sdcard.py:716` in Creality's image, `virtual_sdcard.py:565` in Creality's image
- **How to mend it:** Stop after the message (1 line).
- **In a program of your own:** A file that is gone is a message and never a reason to stop the printer.

</details>

<details><summary>A cancelled print cannot be taken up again (virtual_sdcard-16)</summary>

- **What you see:** For a power cut the printer notes all the time where it is in the file. A cancel throws that away at
  once. Whoever pressed Cancel by mistake, or wanted to look at something first, starts again at the first layer.
- **When:** Always, after a cancel.
- **Where:** `gcode_macro.cfg:953` in Creality's image, `virtual_sdcard.py:498` in Creality's image
- **How to mend it:** Keep the place until the next print starts, and offer to go on (40 lines and a page on the screen).
- **In a program of your own:** A print can be taken up at any layer, after a cancel, a fault or a restart.

</details>

<details><summary>The last line of a file is left out when no line end follows it (virtual_sdcard-18)</summary>

- **What you see:** A print file whose last line has no line end loses that line. If it is the command that ends the print,
  nozzle, bed and fans stay on, and the nozzle stays on the part.
- **When:** By hand: a file that you or a script of yours wrote or changed.
- **Where:** `virtual_sdcard.py:1388` in Creality's image, `virtual_sdcard.py:1411` in Creality's image
- **How to mend it:** At the end of the file run what is left over as a line (4 lines).
- **In a program of your own:** The last line counts like every other one, and after the end of a file the heaters go off
  even if the file forgot it.

<!-- text: virtual_sdcard-18 -->

Creality's `virtual_sdcard.py` was given three files on a PC, each with two moves and `END_PRINT`:

| End of the file | What was carried out |
|---|---|
| `END_PRINT` and a line end | everything |
| `END_PRINT` without a line end | the two moves, not `END_PRINT` |
| `END_PRINT`, a line end and a remark without one | everything but the remark |

The reader keeps the rest behind the last line end for the next part of the file (`:1411`), and at the end of the file nobody
looks at it (`:1388`). The public Klipper does the same. The files of the usual slicers end with a block of remarks, so only
the last remark is lost.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="filament_switch_sensor-1"></a>**At the very first start, filament in the head can count as missing.** Restart the
  printer once.
- <a name="gcode_move-3"></a>**After a cancel the head first drives to the front left corner.**
- <a name="klippy-2"></a>**Without internet the log of the day before is deleted at midnight.** Copy `klippy.log` before
  midnight by the printer's clock. Or give the printer internet once after each start, so that it gets the time.
- <a name="metadata-1"></a>**The print history shows too short a time for long prints.** Look at the time on the printer's
  screen, it counts the days.
- <a name="pause_resume-1"></a>**A damaged file with your print settings can stop Klipper.** Delete
  `/mnt/UDISK/creality/userdata/config/user_print_refer.json`.
- <a name="pause_resume-3"></a>**You cannot tell a running print to pause at a layer.** Set the pause in the slicer before
  you slice. `PAUSE` in the file always stops this printer.
- <a name="printer-8"></a>**Fans turn faster than the slicer asks for.** Set lower values in the slicer: for 20 % at the
  nozzle ask for 11 %.
- <a name="printer-9"></a>**"Fan off" stops the side fan too.** In macros of your own stop the part fan with `M106 S0`.
- <a name="printer-10"></a>**The chamber is heated only from 41 °C.** Set 41 °C or more when the chamber shall be heated.
- <a name="printer-11"></a>**Each Resume pushes 82 mm of filament into the waste.**
- <a name="printer-12"></a>**Levelling with your own number of points breaks off.** Set the number of points in `printer.cfg`
  under `[bed_mesh]`, as `probe_count`.
- <a name="printer-14"></a>**Copies of the settings pile up, and an older one can vanish.** Keep a copy of your own on the
  PC, and delete the old ones in Fluidd from time to time.
- <a name="printer-16"></a>**Useful parts of Klipper are there but switched off.** Write `[skew_correction]`,
  `[firmware_retraction]` or `[respond]` into `printer.cfg` if you need them.
- <a name="printer-17"></a>**A flow changed in Fluidd holds for the next print too.** Set the flow back to 100 % yourself.
- <a name="printer-19"></a>**Nobody helps you to free a clogged nozzle.** Heat the nozzle to the hotter of the last two
  materials, press the button that pushes 5 mm on the page for the axes until it flows, then Retry.
- <a name="printer-22"></a>**Quiet mode takes one pressure advance for every filament.** With flexible filament lower the
  print speed instead of using quiet mode.
- <a name="printer-25"></a>**The motors stay under power after a print.** Type `M84` into Fluidd's console, or switch the
  printer off.
- <a name="printer-26"></a>**On some printers the part fan switches up to two seconds too early.** Write ` SYNC=0` at the end
  of each `SET_PIN` line of `M106` and `M107` in `gcode_macro.cfg`. An update can take it away.
- <a name="printer-27"></a>**A pause leaves little room above a tall part.** Lower the bed on the screen after the pause. The
  print goes on at the right height.
- <a name="printer-28"></a>**An exhaust fan that the slicer switches on after a print never stops.** Switch the fan off on
  the screen, or set that speed to 0 in the filament's cooling settings.
- <a name="printer-30"></a>**The rest of an empty spool falls onto the edge of the plate.** Look at the back edge of the
  plate before you press Resume, and take the string of plastic away.
- <a name="printer-31"></a>**What you set in a pause is gone when the print goes on.** Make the change once more as soon as
  the print goes on.
- <a name="toolhead-6"></a>**"Too much filament in one move" does not say how much.** Check the line width and the filament's
  diameter in the slicer.
- <a name="virtual_sdcard-10"></a>**Prints from Fluidd measure the bed only once after switching on.** Run the levelling
  yourself after you changed the plate, or start the print on the screen.
- <a name="virtual_sdcard-11"></a>**A print started right after switching on is dropped.** Start the print again after a
  minute.
- <a name="virtual_sdcard-14"></a>**After a power cut one stroke can go the wrong way.** Switch arcs off in the slicer.
- <a name="virtual_sdcard-21"></a>**After a power cut the printer can stand hot while it searches.** Wait some minutes before
  you switch the printer off. With Z-hop in the file it takes no time.
- <a name="virtual_sdcard-12"></a>**The counters for maintenance can start from zero.**
- <a name="virtual_sdcard-13"></a>**The printer stands still for a moment at each start and end of a print.**
- <a name="virtual_sdcard-17"></a>**The reminder for the CFS's desiccant counts hours, not humidity.** Look at the humidity
  on the page of the CFS. From 40 % on change or dry the desiccant.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>At the very first start, filament in the head can count as missing (filament_switch_sensor-1)</summary>

- **What you see:** When the folder for the printer's notes is missing, an error in one switch's work keeps the filament
  sensor from being read.
- **When:** Rare: the first start after everything was wiped, with filament in the head.
- **Where:** `buttons.py:83` in Creality's image, `virtual_sdcard.py:230` in Creality's image
- **How to mend it:** Let one switch's error not stop the others (4 lines).

<!-- text: filament_switch_sensor-1 -->

**A cutter callback hides the toolhead filament at first boot (low)**

**How likely:** not known: the first start after a wipe. **You notice:** "filament not detected" although filament is in the
head.

With `/mnt/UDISK/creality/userdata/config` absent (see [First boot shuts down on the first move](#these-cost-you-time)), the
filament sensor misses the toolhead's power-on state. Stock `handle_button` (`buttons.py:77-83`) runs the callbacks of one
buttons oid in a loop with no `try` and stores `last_button` only after it. On `nozzle_mcu`'s oid 6 they run in position
order: box's `CutSensor` (`PB9`), `motor_control`'s `_button_handler_e` (`PB12`), the filament sensor (`PA11`). When `PB9`
turns pressed, `CutSensor._button_handler` sends `v_sd:update_cut_used`, and `update_maintenance_item` creates
`maintenance_item.json` unguarded (`virtual_sdcard.py:228-231`), so the missing directory raises `FileNotFoundError` into the
loop (logged as `[reactor timer traceback]`). Every later callback whose pin changed in that report is skipped, and
`last_button` keeps its old value, so the next report re-fires every callback whose bit differs from it, the skipped ones
included. A callback gets the current level, so it is late at worst, never wrong.

At power-on with filament loaded and the cutter switch pressed (both pins low) the MCU's first report changes `PB9` and
`PA11` together, so `QUERY_FILAMENT_SENSOR` answers `filament not detected` with filament present until that oid reports
again (emulated with five motor boards and no userdata directory: `filament not detected`, `[box] cut sensor detected`; the
same levels with `K2_BOOT_USERDATA=1`: `filament detected`, no traceback; `tests/emulator/options.md`). Each further cutter
press raises the same way while the directory is missing. *Inference*: on a real unit this is the first boot after a wipe,
before the `START=99` services create the directory; needs a test on a printer.

<!-- end of the text -->

</details>

<details><summary>After a cancel the head first drives to the front left corner (gcode_move-3)</summary>

- **What you see:** When you had corrected the height by hand, the correction is taken for a shifted zero point after a
  cancelled print, and the head makes a detour.
- **When:** Always, with a corrected height (Z offset) and a cancel.
- **Where:** `gcode_move.py:172` in Creality's image
- **How to mend it:** Compare with the offset the user has set (2 lines).
- **In a program of your own:** After a cancel the head goes straight to its place of rest, by one known way.

</details>

<details><summary>Without internet the log of the day before is deleted at midnight (klippy-2)</summary>

- **What you see:** The clock of a printer without internet starts at 1 January 2020. At midnight Klipper files the log of
  the day and keeps five of them, sorted by the date in their name. When five logs with a real date are there, the day that
  was just filed counts as the oldest and is deleted, each night.
- **When:** Always, on a printer that had internet for some days and has none now.
- **Where:** `queuelogger.py:27` in Creality's image, `sysfixtime:11` in Creality's image
- **How to mend it:** Number the old logs instead of sorting them by date (5 lines).
- **In a program of your own:** Old logs are kept in the order in which they were written, whatever the clock says.

<!-- text: klippy-2 -->
Klipper's own `queuelogger.py` is as in the public version: Python's `TimedRotatingFileHandler` with `backupCount=5` picks
what it deletes by name. **Tried on a PC** with it and the printer's Python 3.9: with five logs of real dates
`klippy.log.2020-01-01` is made and deleted in the same moment. With fewer of them it stays, but each start without internet
begins on the same day again, and the next midnight writes over it.

The age of the file does not help either: its time comes from the same clock. The logs of Creality's own programs are
numbered and do not have this bug.
<!-- end of the text -->

</details>

<details><summary>The print history shows too short a time for long prints (metadata-1)</summary>

- **What you see:** In Klipper's own history of prints the days are left out of the estimated time: 3 days and 15 hours
  become 15 hours.
- **When:** Always, for a file of a day or more whose slicer writes the time as text only.
- **Where:** `metadata.py:1022` in Creality's image
- **How to mend it:** Read the days too (2 lines).
- **In a program of your own:** Times are kept as seconds and turned into text only where they are shown.

<!-- text: metadata-1 -->

**The estimated time loses its days (low, tested)**

**How likely:** always, for a file of a day or more whose slicer writes no `;TIME:`. **You notice:** little: a wrong estimate
in Klipper's own print history. The time on the screen comes from `master-server`, which counts the days.

`metadata.py:1022-1036` looks for hours, minutes and seconds in "estimated printing time" and not for days. Run on a PC, "3d
15h 20m 10s" gives 55,210 s, which is 15 h 20 min.

<!-- end of the text -->

</details>

<details><summary>A damaged file with your print settings can stop Klipper (pause_resume-1)</summary>

- **What you see:** When the file with your print preferences cannot be read, the question after a print that was cut off
  shuts Klipper down. Creality's main program mends that file at each start, before it asks. So this comes only without that
  program.
- **When:** By hand: Klipper runs without Creality's programs, or is started again alone after the file was damaged.
- **Where:** `pause_resume.py:97` in Creality's image
- **How to mend it:** Go on with defaults and write the file anew (4 lines).
- **In a program of your own:** State files are checked when they are read, and a bad one is set aside with a message.

</details>

<details><summary>You cannot tell a running print to pause at a layer (pause_resume-3)</summary>

- **What you see:** The printer counts the layers and stops by itself after the first one when its camera is to look at it.
  Nobody can ask for a stop at another layer. To put in a nut or a magnet you have to plan the pause before slicing, or stand
  beside the printer.
- **When:** Always, once the print runs.
- **Where:** `virtual_sdcard.py:1237` in Creality's image, `virtual_sdcard.py:1258` in Creality's image
- **How to mend it:** Compare the layer's number with the wish each time it goes up (15 lines).
- **In a program of your own:** "Pause at this layer", set from the screen or a browser while the print runs, with a note of
  what you want to do then.

</details>

<details><summary>Fans turn faster than the slicer asks for (printer-8)</summary>

- **What you see:** Low speeds are raised so that the fan starts at all. For the part fan 10 % becomes 19 %, 20 % becomes 28
  %. For the side fan 10 % becomes 45 % and 20 % becomes 51 %. ABS and other materials that want little air get more than you
  set.
- **When:** Always, below full speed.
- **Where:** `gcode_macro.cfg:287` in Creality's image, `gcode_macro.cfg:313` in Creality's image, `gcode_macro.cfg:12` in
  Creality's image
- **How to mend it:** Start the fan with a short push and then use the speed that was asked for (10 lines).
- **In a program of your own:** A percent means a percent. The fan gets a push to start and is measured by its own speed
  sensor.

</details>

<details><summary>"Fan off" stops the side fan too (printer-9)</summary>

- **What you see:** The order that stops the part fan (`M107` without a number) also stops the fan at the side, and nothing
  starts that one again.
- **When:** At times: slicers that stop the part fan this way in the middle of a print.
- **Where:** `gcode_macro.cfg:344` in Creality's image
- **How to mend it:** Stop the part fan alone (1 line).
- **In a program of your own:** An order without a number means the part fan and nothing else.

</details>

<details><summary>The chamber is heated only from 41 °C (printer-10)</summary>

- **What you see:** A chamber temperature of 40 °C or less in the file does not heat. It only sets at which temperature the
  fan at the back starts.
- **When:** Always, with a chamber temperature up to 40 °C.
- **Where:** `gcode_macro.cfg:357` in Creality's image
- **How to mend it:** Take two numbers, one to heat to and one to cool from (8 lines).
- **In a program of your own:** The chamber has a lowest and a highest temperature, and the screen shows both.

<!-- text: printer-10 -->

**The chamber fan knows only off and full (low, read)**

**How likely:** always, once the chamber passes 35.5 °C. **You notice:** the fan at the back starts at full speed, also with
materials that like a warm chamber, and often while the bed is still heating.

`[temperature_fan chamber_fan]` switches (`control: watermark`, `target_temp: 35`, `max_delta: 0.5` in `cfg/printer.cfg`):
full from 35.5 °C, off below 34.5 °C. What a file can change is the 35:

| In the file | What stock's macro does (`cfg/gcode_macro.cfg:348`) |
|---|---|
| `M141 S1` to `S40` | the fan starts at this temperature. The chamber heater goes **off**; nothing is heated |
| `M141 S41` and more | the chamber heater heats to it, the fan's switch is off |
| `M141 S0` | back to 35 |

`SET_TEMPERATURE_FAN_TARGET TEMPERATURE_FAN=chamber_fan TARGET=45` in the slicer's start code raises the point without
heating. No filament change touches it. The end of the print and a cancel set it back to 35.

<!-- end of the text -->

</details>

<details><summary>Each Resume pushes 82 mm of filament into the waste (printer-11)</summary>

- **What you see:** After every pause the printer pushes 82 mm of filament, about a quarter of a gram, and wipes the nozzle,
  also when the pause was short.
- **When:** Always, at each Resume.
- **Where:** `gcode_macro.cfg:913` in Creality's image, `gcode_macro.cfg:932` in Creality's image
- **How to mend it:** Push only what ran out or got old during the pause, by its length (4 lines).
- **In a program of your own:** The push after a pause depends on how long the nozzle stood and on the material.

</details>

<details><summary>Levelling with your own number of points breaks off (printer-12)</summary>

- **What you see:** The macro loses the "=" between `PROBE_COUNT` and its value. The levelling homes, heats and then stops
  with "Malformed command".
- **When:** By hand: `BED_MESH_CALIBRATE_START_PRINT` with `PROBE_COUNT`.
- **Where:** `gcode_macro.cfg:1056` in Creality's image, `gcode_macro.cfg:974` in Creality's image
- **How to mend it:** Write the "=" (2 lines).

</details>

<details><summary>Copies of the settings pile up, and an older one can vanish (printer-14)</summary>

- **What you see:** Each levelling and calibration keeps a copy of `printer.cfg` beside it, and nothing clears them away.
  Their names come from the clock, which starts anew when the printer is switched on, so a new copy can replace an old one.
- **When:** Always, with each levelling.
- **Where:** `configfile.py:529` in Creality's image
- **How to mend it:** Number the copies and keep the last twenty (6 lines).
- **In a program of your own:** The last versions are kept with their reason, and you can go back to one on the screen.

<!-- text: printer-14 -->

**A config save's backup can replace an older backup without a word (low)**

**How likely:** at times. **You notice:** an older backup of your `printer.cfg` is gone.

`CXSAVE_CONFIG` names the backup of each file it rewrites after the clock, `<name>-%Y%m%d_%H%M%S.cfg`, and moves the old file
there with `os.rename` (`configfile.py:529-543`). It does so for `printer.cfg` and for every included file that holds a
duplicate of a saved key (`_strip_include_duplicates`, called at `:525`). On the printer the clock starts at 2020-01-01 08:00
at every boot (see `userland.md`, "Logs start in 2020"), so a save at the same second after power-on in two boots gets the
same name, and the rename replaces the earlier backup. On one printer only three backups were left after many boots, two of
them from 83 and 84 s after the clock's start, which is when every boot saves once by itself. Stock's backups are no reliable
way back to earlier settings: copy `printer.cfg` yourself before you change it.

<!-- end of the text -->

**Every print with levelling leaves a copy of printer.cfg behind** (master-server-48)

- **What you see:** Each print with levelling rewrites `printer.cfg` and keeps a copy with the date. The folder fills up.
- **When:** Always.
- **Where:** [`AppModeSdPrint.c:1670`](../../programs/master_server/Control/AppModeSdPrint.c#L1670)
- **How to mend it:** Keep the mesh in a file of its own (15 lines).
- **In a program of your own:** Measured values and settings stand in different files.

<!-- text: master-server-48 -->

**`printer.cfg` is rewritten for every leveled print (seen)**

**How likely:** always. **You notice:** many dated copies of `printer.cfg`.

The preparation of a print sends `CXSAVE_CONFIG` after its mesh, which rewrites `printer.cfg` and keeps a dated copy, once
per print.

<!-- end of the text -->

</details>

<details><summary>Useful parts of Klipper are there but switched off (printer-16)</summary>

- **What you see:** Correction of a skewed frame, retraction by the printer itself (G10, G11), notes that a macro can keep,
  and messages from macros are in the system, but the settings do not switch them on. A file that uses them prints on without
  them, and only the console says so.
- **When:** Always.
- **Where:** `printer.cfg:371` in Creality's image, `skew_correction.py:1` in Creality's image, `firmware_retraction.py:1` in
  Creality's image, `gcode.py:536` in Creality's image
- **How to mend it:** Four lines in `printer.cfg`.
- **In a program of your own:** What the system can do is switched on, or the settings page offers it.

</details>

<details><summary>A flow changed in Fluidd holds for the next print too (printer-17)</summary>

- **What you see:** The start of a print sets the speed back to 100 %, but not the flow: the line for it is switched off.
  Prints from the screen or from a slicer are not touched by that, because the printer's own program sets both back.
- **When:** At times: you changed the flow, and the next print is started from Fluidd.
- **Where:** `gcode_macro.cfg:533` in Creality's image,
  [`AppModeSdPrint.c:158`](../../programs/master_server/Control/AppModeSdPrint.c#L158)
- **How to mend it:** Switch the line on (1 line).
- **In a program of your own:** Each print starts with its own values, and what you changed is offered for that filament.

</details>

<details><summary>Nobody helps you to free a clogged nozzle (printer-19)</summary>

- **What you see:** After the message about a clog the printer offers to push again. A program that heats, pushes, lets the
  nozzle cool to the right point and has you pull the dirt out with the filament does not exist.
- **When:** After a fault: a clogged nozzle.
- **Where:** `gcode_macro.cfg:86` in Creality's image
- **How to mend it:** A macro with four steps and messages between them (40 lines).
- **In a program of your own:** The message about a clog leads into the cleaning, step by step with pictures, and the print
  waits as long as it takes.

</details>

<details><summary>Quiet mode takes one pressure advance for every filament (printer-22)</summary>

- **What you see:** Quiet mode sets the pressure advance to 0.05, whatever filament is in, until the file sets it again.
  Switching it off brings back the value from the moment it was switched on, also when another filament has come in since.
  Corners can bulge or get thin.
- **When:** Always, when quiet mode is switched on or off during a print whose filament needs another value.
- **Where:** `gcode_macro.cfg:169` in Creality's image, `gcode_macro.cfg:207` in Creality's image
- **How to mend it:** Leave the two lines out (2 lines).
- **In a program of your own:** Quiet mode lowers speed, acceleration and fans, and nothing that belongs to the filament.

</details>

<details><summary>The motors stay under power after a print (printer-25)</summary>

- **What you see:** When a print has ended, nothing switches the motors off, for days if the printer stays on. They hum and
  warm the chamber. The original Klipper switches them off after ten minutes without work.
- **When:** Always.
- **Where:** `printer.cfg:43` in Creality's image, `gcode_macro.cfg:630` in Creality's image
- **How to mend it:** Switch them off some minutes after the end of a print (3 lines).
- **In a program of your own:** Motors rest when the printer has nothing to do, and Home comes by itself before the next
  move.

</details>

<details><summary>On some printers the part fan switches up to two seconds too early (printer-26)</summary>

- **What you see:** The part fan goes on and off when the printer reads the command and not when the head gets there. It
  reads about two seconds ahead, so bridges and overhangs get their air at the wrong place. The settings for all other K2
  Plus have it right.
- **When:** Always, on printers with structure version 1: there the last line of `M106` in `gcode_macro.cfg` is without
  `SYNC=0`.
- **Where:** `gcode_macro.cfg:359` in Creality's image, `output_pin.py:128` in Creality's image
- **How to mend it:** Take over the macros of the other settings (6 lines).
- **In a program of your own:** A fan switches with the move that it belongs to, on every printer.

</details>

<details><summary>A pause leaves little room above a tall part (printer-27)</summary>

- **What you see:** A pause lowers the bed by 2 mm only when the part is taller than 5 cm. That is too little to lay in a nut
  or a magnet, or to clean the part.
- **When:** Always, when the head is higher than 48 mm above the bed.
- **Where:** `gcode_macro.cfg:752` in Creality's image
- **How to mend it:** A setting for the distance in the macro for the pause (2 lines).
- **In a program of your own:** You choose how far the bed goes down in a pause.

</details>

<details><summary>An exhaust fan that the slicer switches on after a print never stops (printer-28)</summary>

- **What you see:** Creality Print can let the exhaust fan run after the print. That command stands behind the end of the
  print in the file, and nothing in the printer switches the fan off again. It runs for hours, until somebody does it.
- **When:** Always, when "exhaust fan after the print" is on in the filament's settings and the chamber is not warmer than 35
  °C.
- **Where:** `gcode_macro.cfg:427` in Creality's image, `gcode_macro.cfg:645` in Creality's image
- **How to mend it:** Switch it off when the nozzle and the bed are cold (2 lines in the macro that waits for that).
- **In a program of your own:** What runs on after a print has an end: a time or a temperature.

</details>

<details><summary>The rest of an empty spool falls onto the edge of the plate (printer-30)</summary>

- **What you see:** When a spool runs out, the printer pauses, wipes the nozzle and parks the head. Only then it pushes out
  the last 30 mm of the old filament: over the back edge of the plate instead of into the waste.
- **When:** Always, when a spool runs out in a print, on the holder as well as in the CFS.
- **Where:** `printer.cfg:171` in Creality's image, `gcode_macro.cfg:775` in Creality's image, `box.cfg:33` in Creality's
  image
- **How to mend it:** Push first, at the place for the waste, and wipe after it (3 lines).
- **In a program of your own:** Whatever the nozzle pushes out goes into the waste.

<!-- text: printer-30 -->
The 30 mm stand in `runout_gcode` of the filament sensor, which runs behind `PAUSE`. By then `PAUSE` has wiped the nozzle and
parked the head at X225 Y345. **Tried on a PC** with Creality's macros: `G0 E30 F600` comes as the last move, right after `G0
X225.00`.
<!-- end of the text -->

</details>

<details><summary>What you set in a pause is gone when the print goes on (printer-31)</summary>

- **What you see:** You pause to change the nozzle's temperature, a fan, the speed, the flow or the height of the nozzle.
  Resume puts all of them back to what they were at the moment of the pause, without a word.
- **When:** Always, with a value that you set during a pause. The temperature of the bed stays as you set it.
- **Where:** `gcode_macro.cfg:887` in Creality's image, `gcode_macro.cfg:900` in Creality's image, `gcode_move.py:751` in
  Creality's image
- **How to mend it:** Note the values at the pause only as long as nobody sets others (10 lines).
- **In a program of your own:** A value that you set by hand wins over the one from before the pause.

<!-- text: printer-31 -->
**Tried on a PC** with Creality's macros: pause at 250 °C and 40 % part fan, then 235 °C and 90 % set by hand. Resume orders
250 °C and 40 %. Speed, flow and height come back with `RESTORE_GCODE_STATE NAME=PAUSE_STATE`, as in the original Klipper.
That half is read.
<!-- end of the text -->

</details>

<details><summary>"Too much filament in one move" does not say how much (toolhead-6)</summary>

- **What you see:** The message shows letters like %.3f where the numbers should be.
- **When:** At times: a file that extrudes too much in one move.
- **Where:** `toolhead.py:564` in Creality's image
- **How to mend it:** Fill in the numbers (4 lines).
- **In a program of your own:** A message names the move, the line in the file and the limit that it broke.

<!-- text: toolhead-6 -->

**The over-extrusion error shows an unfilled template (low)**

**How likely:** at times: a file that extrudes too much in one move. **You notice:** `%.3fmm^2` in the message where the
numbers should be.

The C++ returns only `-6`. `toolhead.py:490` and `:564` raise `"Move exceeds maximum extrusion (%.3fmm^2 vs %.3fmm^2)..."`
with no `%` operator, so the user sees the placeholders. Upstream fills in the area and the limit. The C++ puts `Overextrude`
and `Extruder distance is too long` on stdout, not in the error (decode, Extruder check).

<!-- end of the text -->

</details>

<details><summary>Prints from Fluidd measure the bed only once after switching on (virtual_sdcard-10)</summary>

- **What you see:** Later prints use the older measurement, also when you changed the plate meanwhile.
- **When:** Always, with prints from Fluidd.
- **Where:** `virtual_sdcard.py:544` in Creality's image
- **How to mend it:** Measure when the plate or the temperature has changed, or ask (6 lines).
- **In a program of your own:** The printer knows for which plate and temperature its measurement holds, and measures again
  only when one of them has changed.

</details>

<details><summary>A print started right after switching on is dropped (virtual_sdcard-11)</summary>

- **What you see:** While the motors get their settings, a start is thrown away. Only the console says so.
- **When:** At times: in the first minute after switching on.
- **Where:** `virtual_sdcard.py:542` in Creality's image
- **How to mend it:** Wait for the motors and then start (4 lines).
- **In a program of your own:** The start waits and shows for what.

</details>

<details><summary>After a power cut one stroke can go the wrong way (virtual_sdcard-14)</summary>

- **What you see:** The first stroke can start at a wrong place in a file with arcs and without marks for its layers.
- **When:** After a power cut, with such files.
- **Where:** `virtual_sdcard.py:770` in Creality's image
- **How to mend it:** Look for G2 and G3 too (1 line).

<!-- text: virtual_sdcard-14 -->

**After a power cut, the resume does not see arcs (low, tested)**

**How likely:** after a power cut, with a file that has arcs and no layer comments. **You notice:** one wrong stroke where
the print goes on.

The printer saves a place in the file, and after the power cut `getXYZET` reads backward from there for the head's last
position. It takes only lines that start with `G0` or `G1` (`virtual_sdcard.py:770`), so after a `G2` or `G3` it returns an
older point. Stock's functions, run on a PC with a made-up file of lines and arcs, were up to 170 mm off.

With layer comments this does no harm as a rule (*inference*): the place is the line after such a comment, and the next move
is a travel. Without one of the six comments in `LAYER_KEYS` (`:10`, for example `;LAYER_CHANGE` or `;LAYER:`) the place is
saved every 5 s, anywhere in a layer (`:1156-1162`), and the first line or arc starts from the wrong point.

<!-- end of the text -->

</details>

<details><summary>After a power cut the printer can stand hot while it searches (virtual_sdcard-21)</summary>

- **What you see:** After "Resume printing" nozzle and bed are hot, and nothing moves for a while. The printer looks for its
  place in the file one character at a time, back to the last line with a height. In a large layer without Z-hop that can
  take minutes. Then the print goes on.
- **When:** After a power cut deep in a large layer, with a file without Z-hop.
- **Where:** `virtual_sdcard.py:748` in Creality's image, `virtual_sdcard.py:800` in Creality's image
- **How to mend it:** Read blocks of 64 KB backwards and split them into lines (15 lines).
- **In a program of your own:** The place and the height are noted together while the print runs, so nothing has to be
  searched.

<!-- text: virtual_sdcard-21 -->
**Tried on a PC** with Creality's Klipper, sound files and a power cut in a layer that has no line with a height for a while:

| Text since the last height | The search |
|---|---|
| none | 0.1 s |
| 25 KB | 5 s |
| 100 KB | 20 s |

Each time the print went on at the right place and ran to its end. With 700 KB it took more than two minutes, and Stop did
nothing in that time. These are seconds of the PC. How fast the printer is at it was not measured.
<!-- end of the text -->

</details>

<details><summary>The counters for maintenance can start from zero (virtual_sdcard-12)</summary>

- **What you see:** The hours of nozzle, cutter and belts are lost when their file is damaged. It is written in place once a
  minute while printing.
- **When:** Rare: a power cut in that moment.
- **Where:** `virtual_sdcard.py:252` in Creality's image, `virtual_sdcard.py:259` in Creality's image
- **How to mend it:** Write a new file and rename it, and keep the damaged one (3 lines).
- **In a program of your own:** Every file of the printer is written beside the old one and then takes its place. A damaged
  file is kept and named, never emptied.

</details>

<details><summary>The printer stands still for a moment at each start and end of a print (virtual_sdcard-13)</summary>

- **What you see:** It reads the file's data twice at the start, and waits about a second for the last pictures at the end.
- **When:** Always.
- **Where:** `virtual_sdcard.py:958` in Creality's image, `virtual_sdcard.py:565` in Creality's image,
  `virtual_sdcard.py:608` in Creality's image, `virtual_sdcard.py:63` in Creality's image
- **How to mend it:** Read once, in the background (10 lines).
- **In a program of your own:** Nothing that takes time runs in the loop that moves the printer.

</details>

<details><summary>The reminder for the CFS's desiccant counts hours, not humidity (virtual_sdcard-17)</summary>

- **What you see:** The screen asks for new desiccant after 500 hours of printing. The box measures its humidity all the
  time, but dampness gives no message, only another picture on the page of the CFS. Weeks without a print do not count.
- **When:** Always, with a CFS.
- **Where:** `virtual_sdcard.py:294` in Creality's image, `gcode_macro.cfg:36` in Creality's image,
  [`ui_screen_multi_color_box.c:1651`](../../programs/display_server/k1_horizontal_ui/ui_screen_multi_color_box.c#L1651)
- **How to mend it:** Remind when the humidity stays above a limit for a day (15 lines).
- **In a program of your own:** Reminders come from what is measured: humidity for the desiccant, force for rods and belts,
  filament for the nozzle.

</details>

</details>

## Harmless

- <a name="gcode-5"></a>**The command reader measures itself at every read.**
- <a name="pause_resume-2"></a>**A cancel wipes and parks twice.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The command reader measures itself at every read (gcode-5)</summary>

- **What you see:** That costs time. And it falls silent for good on its old channel when nobody reads there.
- **When:** Always. The silence when nobody reads its old console file.
- **Where:** `gcode.py:649` in Creality's image, `gcode.py:705` in Creality's image
- **How to mend it:** Take the measuring out (7 lines).

<!-- text: gcode-5 -->

**Every gcode input read is profiled and printed (low)**

**How likely:** always. **You notice:** nothing; it costs processor time.

`GCodeIO._process_data` creates and enables a `cProfile.Profile` on every read of the gcode input (`gcode.py:649-650`) and
prints the top 20 entries to stdout after processing (`:695-698`); the console of every emulated run shows it. The two early
`return`s (`:655` on a read error, `:683` while commands are already being processed) skip `profile.disable()`. *Inference*:
the profiler then stays enabled until the next read replaces it, slowing everything in between.

**One full pty silences klippy's console for the rest of the run (low, diagnostics)**

**How likely:** at times: a program reads `/tmp/printer` late or not at all. **You notice:** no more answers there, and no
error.

`GCodeIO._respond_raw` writes every response to the non-blocking master of `/tmp/printer` (`gcode.py:699-705`,
`util.py:34-43`). When nothing reads it, the pty fills; the first failed write logs `Write g-code response` and sets
`pipe_is_active` False, and only input read from the pty sets it back (`:663`). So a reader that comes late gets the backlog
and then nothing, without an error on its side: seen in the boot harness (18334 bytes; the API's output, a handler of its
own, kept every line) and on a printer (16440 and 19122 bytes; klippy.log holds the one `Write g-code response`,
`BlockingIOError` errno 11, at the print's first probe).

<!-- end of the text -->

</details>

<details><summary>A cancel wipes and parks twice (pause_resume-2)</summary>

- **What you see:** The end of the print runs two times: the bed goes down a few millimetres more, and the head drives to its
  place once more. The filament is not cut a second time.
- **When:** Always, with every cancel, on the screen as in Fluidd.
- **Where:** `pause_resume.py:145` in Creality's image
- **How to mend it:** Leave one of the two out (1 line).
- **In a program of your own:** Cancel is one way, whoever asks for it: screen, slicer, app or Fluidd.

</details>

</details>

## Told on another page

- [A file with an apostrophe in its name cannot be
  printed](master_server.md#a-file-with-an-apostrophe-in-its-name-cannot-be-printed)

<!-- end of the issues -->

## For programmers

These are Klipper's open files with Creality's changes, and Creality's settings. Paths like `toolhead.py` are under
`usr/share/klipper/klippy/` in Creality's image, `cfg/` is `usr/share/klipper/config/F008_CR0CN240319C13/`. [The
marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**`parsedump.py` cannot read MCU-to-host captures (low)**

**How likely:** by hand: a tool for developers. **You notice:** the tool ends with an error.

Stock `klippy/parsedump.py` hands every block to `msgproto.dump` (`parsedump.py:40`), which always parses a message starting
at byte 2 (`msgproto.py:263-268`). An ack-only block (5 bytes, `MESSAGE_MIN`, `msgproto.py:13`) carries no message, so byte 2
is its CRC: on a recorded MCU-to-host stream (193 such blocks in one emulated run) the tool misparses it and stops with
`IndexError`. Batch-mode output (host to MCU) has no ack-only blocks, so the tool works there. `tests/emulator/decode.py`
skips them.

</details>

<details><summary>Small improvements</summary>

**Unique names for config backups**

Name `CXSAVE_CONFIG`'s backups so they cannot repeat: a counter, or the time only once the clock is known to be set. Today a
name from the clock can repeat after every power-on (printer-14).

**Upgrade pairs the new `printer.cfg` with old macros**

`copy_config` refreshes only `printer.cfg` when `printer_params.cfg` exists, and keeps the printer's `gcode_macro.cfg`
(`/etc/init.d/klipper:183-213`). 1.1.7.0 turns `fan0_en` into an `[output_pin]` and relies on its new `[gcode_macro SET_PIN]`
to switch it with `fan0`. With an older `gcode_macro.cfg`, `M106` never sets `fan0_en` (emulated: no `queue_digital_out` for
PB6). *Inference*: the part-cooling fan stays disabled until the macros are updated; the physical effect needs a test on a
printer. Fix: migrate the macro file with `printer.cfg`, or warn when a kept file predates the new body.

**Motor parameters are pushed to boards that never answered**

With silent motor boards, `Motor_Control.set_motor_pin` (the last `klippy:ready` handler) runs four discovery rounds, each a
broadcast and addresses 0x81-0x84 over RS485 plus a `transparent_send` through `nozzle_mcu`, all unanswered, then logs
`restore set_pin_io done` and still runs `update_flash_param` for every stepper: three 1 s attempts per configurable
parameter, about 49 s for stepper 1 and 3 min 23 s for all five, before `key798` (emulated). Fix: skip the parameter push for
a board discovery did not find.

</details>

<details><summary>Ideas for a part of your own</summary>

**Keep stock and user configuration in separate layers**

Target: native Klipper (upstreamable). The upgrade path splices the user's `SAVE_CONFIG` block onto a fresh stock body and
resolves conflicts silently in favour of the body (the saved input shaper calibration that an update drops), while other user
files are kept whole whatever their age (printer-13). A stock layer that is always replaced, plus a user layer that only
holds overrides and calibration, would make every upgrade predictable and reviewable.

**Bring motor boards up by presence, off the ready path**

Target: native Klipper (upstreamable). Motor discovery and parameter sync run serially inside a `klippy:ready` handler with
fixed 50 ms and 1 s timeouts per frame. A presence scan first, then per-board bring-up driven by replies, run outside the
ready chain, would bound the time spent on an absent or faulty board and keep the ready sequence short.

</details>
