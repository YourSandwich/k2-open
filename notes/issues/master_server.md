# Print control: known issues

`master-server` is the printer's main program: it starts and stops prints, checks before them, and knows the files. This is
how Creality's version behaves.

**Worth knowing first:**

<!-- first: master-server-8 master-server-11 master-server-1 master-server-2 master-server-21 -->
1. [A print started in Fluidd skips all checks before the
   print](#a-print-started-in-fluidd-skips-all-checks-before-the-print). Start the print on the screen or from the slicer
   when you want the checks.
2. [The wrong colour can be chosen when the right one is not
   loaded](#the-wrong-colour-can-be-chosen-when-the-right-one-is-not-loaded). Look at the assignment of the colours before
   you start, and choose the slot by hand where it is wrong.
3. [A new Z offset drives the bed up, also with a part on it](#a-new-z-offset-drives-the-bed-up-also-with-a-part-on-it). Take
   the part off the plate before you touch the Z offset, even for one press of plus or minus.
4. [The stop button can take minutes, or do nothing at all](#the-stop-button-can-take-minutes-or-do-nothing-at-all). Use the
   emergency stop in Fluidd on port 4408, or switch the printer off.
5. [A system update deletes your own files beside printer.cfg](#master-server-21). Copy the folder with the configuration to
   your PC before an update.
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

<!-- issues: master-server -->

## Dangerous

Somebody or the printer can come to harm.

### A new Z offset drives the bed up, also with a part on it

- **What you see:** When you change the Z offset while the printer is idle, the bed first goes up to the height of the
  nozzle, also with a finished part on it. After a print the head stands at the back: a part that reaches there can hit the
  head, and a tall one the top of the printer.
- **When:** By hand: nothing prints, the axes are homed, as they are after a print, and the offset is changed on the screen,
  in the app or from the slicer.
- **What to do:** Take the part off the plate before you touch the Z offset, even for one press of plus or minus.

<details><summary>For programmers: master-server-1</summary>

- **Where:** [`PrintfManager.c:155`](../../programs/master_server/Control/PrintfManager.c#L155)
- **How to mend it:** Change the offset without the move, or ask first (4 lines).
- **In a program of your own:** A setting never moves an axis. Where a move helps, it is a step of its own with a question.

</details>

### The stop button can take minutes, or do nothing at all

- **What you see:** The screen has no emergency stop. Stop does nothing in the first seconds of a start, while the file is
  copied and read, nor while the print pauses or resumes. At other times it waits for Klipper's answer and for the end of a
  filament change, without a limit. If Klipper is silent, nothing stops.
- **When:** Always while filament is loaded or unloaded; after a fault for ever.
- **What to do:** Use the emergency stop in Fluidd on port 4408, or switch the printer off.

<details><summary>For programmers: master-server-2, master-server-15, master-server-18, display-server-1</summary>

- **Where:** [`AppModeSdPrint.c:2053`](../../programs/master_server/Control/AppModeSdPrint.c#L2053),
  [`AppModeSdPrint.c:2064`](../../programs/master_server/Control/AppModeSdPrint.c#L2064),
  [`AppModeSdPrint.c:2090`](../../programs/master_server/Control/AppModeSdPrint.c#L2090)
- **How to mend it:** A time limit for each wait, then Klipper's emergency stop (25 lines).
- **In a program of your own:** Stop has a way of its own that needs no answer, and after three seconds the heaters are off
  whatever else happens.

<!-- text: master-server-2 -->

**Stop, tried on a PC**

Creality's own thread behind the Stop button, called on a PC with a made-up Klipper, for twenty seconds each:

| Klipper | What Stop orders |
|---|---|
| answers | the cancel and the end of the heating wait, at once |
| loads filament for another 8 seconds | the same, after 8 seconds |
| is silent | one question, then nothing more |
| a step of the start that never ends | one question, then nothing more |

**Preparing and stopping a print can wait forever (read) (an address here is that of `1.1.7.0`)**

**How likely:** after a fault: Klipper does not answer. **You notice:** the screen stays where it is, and later commands do
nothing.

Every step before a print waits for Klipper's reply with no time limit, and so do the stop and the check for a filament
conflict (`AppModeSdPrint.c`, `0x8f3b4`, `0x97a74`; `Controller.c`, `0xe5610`). A stop also forgets all waiting requests
(`0xa8154`), so a thread that waits for one of them never wakes. In the last case every later command from the screen hangs
too.

<!-- end of the text -->

**With many orders waiting, the next one is thrown away, also stop** (master-server-15)

- **What you see:** When 50 orders wait for Klipper's answer, every further one is thrown away, also the one for stop. Only
  the log says so.
- **When:** After a fault: Klipper is busy or hangs, and somebody keeps pressing buttons.
- **Where:** [`PrintControl.c:1453`](../../programs/master_server/Control/PrintControl.c#L1453)
- **How to mend it:** Keep places free for stop and pause (6 lines).
- **In a program of your own:** Stop never stands in a queue.

**The start of a print can block the screen, the app and stop** (master-server-18)

- **What you see:** When Klipper does not answer the question about the filament at the start of a print, the screen, the app
  and the stop button are blocked.
- **When:** After a fault: Klipper is away or restarts when you press Start. It stays blocked also when Klipper is back.
- **Where:** [`Controller.c:485`](../../programs/master_server/Control/Controller.c#L485)
- **How to mend it:** A time limit (5 lines).
- **In a program of your own:** No wait stands in the way of all other orders.

**No emergency stop on the screen, and Stop does nothing at times** (display-server-1)

- **What you see:** There is no emergency stop on the screen. In the first seconds of a start, and while a print pauses or
  resumes, the Stop button looks as always, but a press does nothing and nothing says so. While filament is loaded or
  unloaded by hand, Stop is refused with a message.
- **When:** Whenever something goes wrong in one of these moments.
- **Where:** [`ui_screen_PrintHome.c:2865`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L2865),
  [`ui_screen_PrintHome.c:1686`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L1686)
- **How to mend it:** Let Stop through in every state, and an emergency stop beside it (30 lines).
- **In a program of your own:** Every page has an emergency stop, and it works in every state.

</details>

### After a failed first Home the printer moves again by itself

- **What you see:** The first homing of a print fails, but the start does not wait. The number of the axis shows only for a
  moment, then [TE2766](../../docs/errors.md#2766) stays. The printer heats and homes again by itself: after seconds when the
  bed is still hot, after minutes when it is cold, and once more just after the screen says "paused".
- **When:** After a fault: Y or Z fails in the first homing of a print from the screen or the app, or X with 2023. X and Y
  only while the camera's AI is switched off, as it is when the printer is new.
- **What to do:** Hands out until the printer is switched off, or until you have pressed Stop and nothing has moved for a
  while.

<details><summary>For programmers: master-server-85</summary>

- **Where:** [`AppModeSdPrint.c:1621`](../../programs/master_server/Control/AppModeSdPrint.c#L1621),
  [`AppModeSdPrint.c:1638`](../../programs/master_server/Control/AppModeSdPrint.c#L1638), `gcode_macro.cfg:455` in Creality's
  image
- **How to mend it:** Look at the answer of the first homing as at that of the second (1 step).
- **In a program of your own:** After an error a machine moves again only when somebody says so.

<!-- text: master-server-85 -->

From runs of Creality's main program and Klipper in an emulator, a print started as from the screen. The emulator's heaters are
hot at once, so the wait for the heat is missing here. Y never touches its end:

| Second | What happens |
|---|---|
| 1.6 | the first homing |
| 5.8 | the same homing again, because the main program repeats it once |
| 8.7 | the screen gets 2022, and the motors go off |
| 9.0 | the nozzle cannot be wiped: TE2766 takes the place of 2022 and stays |
| 9.1 | wait until the bed has its temperature and the nozzle 140 °C |
| 9.3 | the printer homes again by itself |
| 14.8 | the screen says "paused" |
| 16.0 | the printer homes once more |

With 2021 for Y it is the same. When the sensor for Z reports 2761 or 2762, X and Y move to the middle again and the bed comes
up, and then the print waits. When X feels no end, no number comes and the print starts, see homing-8. When X still reports a
touch (2023), TE2766 stays, the head moves to the middle, the bed comes up, and the print starts, see homing-9. How long the
wait for the heat takes on a printer was not measured.

<!-- end of the text -->

</details>

### Security: the printer can be opened without a password

- **What you see:** There is a way to open the printer without a password.
- **What to do:** Keep the printer in a network of its own.

<details><summary>For programmers: master-server-34</summary>

- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** There is no hidden door. What opens one asks for a password.

<!-- text: master-server-34 -->

**A debug switch opens two network listeners without a login (security, seen)**

**How likely:** by hand. **You notice:** nothing.

`master-server` holds two debug listeners. They are closed on a normal printer and open when a debug switch on the writable
user partition is set. Neither asks for a login, and one passes what it receives on to Klipper. Seen in a run of stock's
program.

<!-- end of the text -->

</details>

### OK on a message while filament loads leaves the nozzle hot

- **What you see:** You load or unload filament on the screen, and a message of the CFS comes while the nozzle still heats.
  OK closes it and also breaks the load off. The screen shows the load as finished, but the nozzle stays at the heat for the
  filament, 250 °C for PETG, for days if nobody looks.
- **When:** After a fault, and rare: a message such as [FS2831](../../docs/errors.md#2831) in the first minute or two of a
  load or an unload, and you press OK at once.
- **What to do:** Look at the nozzle's temperature after a load that broke off, and set it to 0 °C yourself.

<details><summary>For programmers: master-server-83, master-server-58</summary>

- **Where:** [`PrintfManager.c:1061`](../../programs/master_server/Control/PrintfManager.c#L1061),
  [`AppFuncModule.c:8232`](../../programs/master_server/Control/AppFuncModule.c#L8232)
- **How to mend it:** Send the order that cools the nozzle when a load is broken off (2 lines).
- **In a program of your own:** Every way out of a load switches off the heat that the load has switched on.

<!-- text: master-server-83 -->
A load is a list of six steps, and the main program sends the next one when the last one has answered (`AppFuncModule.c`,
`GcodeMacroThread`). OK on a number of the CFS clears the flag of that loop. The step that runs is still carried out, the
rest is not. The first step heats, and only the third and the fifth cool down again.

**Tried on a PC** with Creality's `box_wrapper`, a load for PETG with nothing printing, the box silent for 15 seconds while
the nozzle heats, so that FS2831 comes:

| OK is pressed | Nozzle ten minutes later |
|---|---|
| no message, no OK | off |
| while the nozzle heats | 250 °C |
| during the flush | off |

How the main program breaks off is read in its source.
<!-- end of the text -->

**A load or an unload that breaks off can leave the nozzle hot** (master-server-58)

- **What you see:** When Klipper refuses one step of a load or an unload, the screen's list ends there. The step that cools
  the nozzle is left out, and the work counts as finished. No error of Creality's own macros is known to do that: a failed
  cut is only reported, and the nozzle is cooled.
- **When:** By hand: an own macro for loading or unloading that ends in an error.
- **Where:** [`AppFuncModule.c:8218`](../../programs/master_server/Control/AppFuncModule.c#L8218)
- **How to mend it:** Send the last step also after an error (4 lines).
- **In a program of your own:** Loading and unloading end with the heater off, however they end.

</details>

## These can cost you a print

They happen without any fault.

### The wrong colour can be chosen when the right one is not loaded

- **What you see:** When no slot has the exact colour, the printer offers the nearest one of the same material, however far
  away it is. With red and white in the slots, black becomes red.
- **When:** Always, when the exact colour is not loaded.
- **What to do:** Look at the assignment of the colours before you start, and choose the slot by hand where it is wrong.

<details><summary>For programmers: master-server-11, master-server-12</summary>

- **Where:** [`colorMatch.cpp:109`](../../programs/master_server/Control/MultiColor/colorMatch.cpp#L109)
- **How to mend it:** Leave it open above a distance (5 lines).
- **In a program of your own:** A colour that is too far off is a question, not an answer.

<!-- text: master-server-11 -->

**The slot offered for a colour can be any colour (read) (an address here is that of `1.1.7.0`)**

**How likely:** always, when no slot has the exact colour. **You notice:** a wrong colour in the assignment. Look at it
before you start.

| The file asks for | In the slots | The printer takes |
|---|---|---|
| black | A red, B white | A, red |
| black | A blue, B yellow | A, blue |
| black and white | A red, B blue | blue for black, red for white |
| black | A black, but PETG | none |

<!-- end of the text -->

**Of two equal spools the printer sees only one** (master-server-12)

- **What you see:** Two equal spools count as one. When a file uses this colour twice, the second one gets another colour,
  red for example, or no slot at all.
- **When:** Always, with two slots of the same material and colour.
- **Where:** [`colorMatch.cpp:32`](../../programs/master_server/Control/MultiColor/colorMatch.cpp#L32)
- **How to mend it:** Keep both (remove 6 lines).
- **In a program of your own:** Each slot is a slot, equal or not.

<!-- text: master-server-12 -->

**Two equal spools count as one (read) (an address here is that of `1.1.7.0`)**

**How likely:** always, with two equal spools. **You notice:** a colour of the file without a slot.

Before each match a slot with the same colour and material as a later one is dropped (`colorMatch.cpp`, `0x18638c`; `1.1.8.0`
`0x18cd6c`). A file that uses that colour twice gets nothing for the second one.

<!-- end of the text -->

</details>

### A print started in Fluidd skips all checks before the print

- **What you see:** A print that you start in Fluidd skips all checks before a print: objects on the bed, the plate, the
  camera, the filament.
- **When:** Always.
- **What to do:** Start the print on the screen or from the slicer when you want the checks.

<details><summary>For programmers: master-server-8</summary>

- **Where:** [`AppModeSdPrint.c:1102`](../../programs/master_server/Control/AppModeSdPrint.c#L1102),
  [`AppModeSdPrint.c:1207`](../../programs/master_server/Control/AppModeSdPrint.c#L1207)
- **How to mend it:** Run them for every start (20 lines).
- **In a program of your own:** The checks belong to the print, not to the place where it was started.

</details>

### A file with an apostrophe in its name cannot be printed

- **What you see:** A print file with an apostrophe in its name, such as Bob's part.gcode, cannot be printed. The error comes
  only after heating and levelling. Started in Fluidd, it stands at 0 % for ever.
- **When:** Always, with such a name.
- **What to do:** Take the apostrophe out of the name of the file.

<details><summary>For programmers: master-server-6, virtual_sdcard-3</summary>

- **Where:** [`AppModeSdPrint.c:1801`](../../programs/master_server/Control/AppModeSdPrint.c#L1801),
  [`AppModeSdPrint.c:1661`](../../programs/master_server/Control/AppModeSdPrint.c#L1661), `gcode.py:496` in Creality's image
- **How to mend it:** Take every name as it is (6 lines).
- **In a program of your own:** Every name that a file can have can be printed.

**An apostrophe in the file's name stops a print from Fluidd** (virtual_sdcard-3)

- **What you see:** The printer cannot read what such a file says about itself, and the measuring of the bed gets a broken
  name. The print stands at 0 % with the heaters on. When the bed is measured first, Stop does nothing. Every other print is
  refused until the printer is switched off and on.
- **When:** Always, when you start a file with a name such as "Bob's part.gcode" in Fluidd.
- **Where:** `virtual_sdcard.py:957` in Creality's image, `virtual_sdcard.py:1295` in Creality's image,
  `virtual_sdcard.py:1344` in Creality's image
- **How to mend it:** Take every name as it is (4 lines).
- **In a program of your own:** File names are data and are never put into commands.

</details>

### Nothing looks for warped, loose or dragged parts

- **What you see:** The checks for a warped part, for a blob on the nozzle and for a part that came loose are in the program,
  but nothing starts them. No K2 checks the first layer either: that wants a laser, which it does not have.
- **When:** Always.
- **What to do:** Look at the print yourself now and then.

<details><summary>For programmers: master-server-61</summary>

- **Where:** [`AppPrint.c:2607`](../../programs/master_server/Control/AppPrint.c#L2607),
  [`AppPrint.c:2619`](../../programs/master_server/Control/AppPrint.c#L2619),
  [`AppPrint.c:2631`](../../programs/master_server/Control/AppPrint.c#L2631),
  [`AppModeSdPrint.c:1910`](../../programs/master_server/Control/AppModeSdPrint.c#L1910)
- **How to mend it:** Start them every few minutes like the check for spaghetti (30 lines).
- **In a program of your own:** The camera also looks for warped, loose and dragged parts.

</details>

### The bed is measured before it has stopped moving

- **What you see:** A heated bed goes on bending for half an hour or longer. The printer waits 1 to 10 minutes before it
  measures, and only when the part covers more than 80 % of the bed and the wait is switched on. An owner found the middle
  0.1 mm off twenty minutes later: the first layer is too thin or too thick.
- **When:** Always, when the bed was cold before the print. Large parts suffer most.
- **What to do:** Heat the bed for half an hour before a large print. The same before you level by hand: a bed without heat
  is measured at 50 °C.

<details><summary>For programmers: master-server-80</summary>

- **Where:** [`AppModeSdPrint.c:1041`](../../programs/master_server/Control/AppModeSdPrint.c#L1041),
  [`AppPrint.c:2113`](../../programs/master_server/Control/AppPrint.c#L2113), `gcode_macro.cfg:19` in Creality's image,
  `printer.cfg:355` in Creality's image
- **How to mend it:** Longer times for every print (2 lines in the settings), or wait until two rounds agree (30 lines).
- **In a program of your own:** A measurement counts when the bed has stopped moving: two rounds agree. It is kept for this
  plate and temperature, and a few points tell whether it still fits.

<!-- text: master-server-80 -->
| Bed of the print | Time to settle |
|---|---|
| 29 to 59 °C | 3 minutes |
| 60 to 69 °C | 1 minute |
| 70 to 99 °C | 2 minutes |
| from 100 °C | 10 minutes |

The times stand in `gcode_macro.cfg` as `bed_steady_temp` and `bed_steady_time`, the 80 % in `printer.cfg` as
`need_steady_regional`. A print with the levelling switched off waits for nothing, and so does one from Fluidd.

An owner with a K2 Plus measured the bed again and again after a cold start: [it rises for 30 to 45 minutes, the middle twice
as far as the corners](https://github.com/xeladotbe/k2-override-stick/issues/13). At 50 °C a measurement after 5 minutes was
0.1 mm off in the middle 20 minutes later. In [another thread](https://forum.creality.com/t/33863) the shape changes with
each temperature.

After the wait `master-server` sends `WAIT_BED_STABLE_END`, which the K2 Plus does not have. "Unknown command" in the console
means nothing here.
<!-- end of the text -->

</details>

### A print can start with an empty head

- **What you see:** Klipper skips the order to load when a file says that it changes filament in the new way, but does it in
  the old one. The head prints in the air for 40 seconds, until [FO0528](../../docs/errors.md#528) pauses it, and after
  Resume it goes on empty. With filament in the head already, everything gets this colour.
- **When:** With a printer profile of your own from Creality Print 6 or 7.1, used in 7.2 or newer. By their published
  profiles 6.3.0 and 6.3.1 do the same with every file for the CFS.
- **What to do:** Make your printer profile anew from the one that comes with your Creality Print. With a file you have: load
  the filament on the screen before you start it.

<details><summary>For programmers: master-server-81</summary>

- **Where:** `virtual_sdcard.py:1279` in Creality's image,
  [`EmptyPrintDetect.c:104`](../../programs/master_server/Control/EmptyPrintDetect.c#L104),
  [`box_wrapper.py:4431`](../../klipper/modules/box_wrapper.py#L4431)
- **How to mend it:** Skip these orders only when the file has the new ones in it (3 lines), and ask the sensor in the head
  before the first layer (5 lines).
- **In a program of your own:** No print starts, and none goes on, without filament in the head.

<!-- text: master-server-81 -->
A file from Creality Print holds the line `; multicolor_method = 1` or `0`. With 1 Klipper leaves out every line that begins
with `T` and a number, because such a file is meant to load with `M8200`. A printer profile of your own keeps its old start
code with `T0`, but gets the 1 from the newer program.

**Tried on a PC** with Creality's `virtual_sdcard.py` and `metadata.py`, a small file with ten moves:

| Start code | The file says | Order to load | Moves |
|---|---|---|---|
| old (`T0`) | 1 | none | all |
| old (`T0`) | 0, or nothing | `T0` | all |
| new (`M8200`) | 1 | `M8200 L` | all |

The published profiles for the K2 Plus with the 0.4 mm nozzle say 0 in Creality Print 7.0.1, 7.1.1 and 7.2.1, and 1 with
`M8200` in 7.2.0 and 7.3.4. Those of 6.3.0 and 6.3.1 say 1 and have no `M8200`. The older ones say nothing.

Several owners tell of it, with firmware from 1.1.4.11 to 1.1.6.4: [a thread in the
forum](https://forum.creality.com/t/51844) and [CrealityPrint
622](https://github.com/CrealityOfficial/CrealityPrint/issues/622).

Nothing else stops such a print. The sensor in the head is switched off for a print from the CFS, `RESUME` loads nothing,
because no slot is noted as in use, and the watch for empty prints [speaks up
once](#after-one-warning-about-an-empty-print-nobody-looks-again).
<!-- end of the text -->

</details>

### Nobody notices an empty print from the spool holder

- **What you see:** Only a print from the CFS is watched for a head that moves without filament. With the spool holder nobody
  notices an empty print. After [TR0116](../../docs/errors.md#116) the print goes on in the air when you press Resume before
  new filament is in the head, and nothing pauses it.
- **When:** Always, with the spool holder.
- **What to do:** After [TR0116](../../docs/errors.md#116) put new filament in first, then press Resume. Look at the print
  now and then.

<details><summary>For programmers: master-server-51</summary>

- **Where:** [`EmptyPrintDetect.c:100`](../../programs/master_server/Control/EmptyPrintDetect.c#L100)
- **How to mend it:** Use the sensor of the spool holder too (20 lines).
- **In a program of your own:** Every print is watched for flow, wherever the filament comes from.

<!-- text: master-server-51 -->
**Tried on a PC** with Creality's programs, the CFS switched off: the filament runs out, TR0116, Resume without new filament.
The print goes on, and nothing stops it: the sensor in the head reports only when filament comes or goes, not that none is
there.
<!-- end of the text -->

</details>

### After a failed first Home a failed levelling no longer stops the print

- **What you see:** When the first homing of a print fails twice, the main program reads each later answer one step too late.
  A levelling that fails then no longer stops the start, and the print begins without a good measurement of the bed.
- **When:** After two faults: Y or Z fails twice in the first homing of a print from the screen or the app, and then the
  levelling fails too.
- **What to do:** When a homing failed before a print, stop the print and start it again.

<details><summary>For programmers: master-server-86</summary>

- **Where:** [`PrintControl.c:1675`](../../programs/master_server/Control/PrintControl.c#L1675),
  [`AppModeSdPrint.c:76`](../../programs/master_server/Control/AppModeSdPrint.c#L76),
  [`AppModeSdPrint.c:1665`](../../programs/master_server/Control/AppModeSdPrint.c#L1665)
- **How to mend it:** Send the order to switch the motors off without waiting for its answer (1 line).
- **In a program of your own:** An answer carries the number of its question.

<!-- text: master-server-86 -->

Creality's main program and Klipper in an emulator, a print started as from the screen. Y fails twice, is well afterwards, and the
levelling is made to fail (2043):

| Second | Order | Answer that the main program takes for it |
|---|---|---|
| 6.0, 10.1 | the first homing, twice | its own: failed. The motors are sent off with `M84`, and nobody waits for that answer |
| 13.3 | wipe the nozzle | that of `M84` |
| 13.4 | wait for the heat | that of the wiping: failed (2766), not looked at in this step |
| 13.6 | the second homing | that of the order before it: done |
| 13.7 | the levelling, sent before the homing has ended | that of the second homing: done |
| 23.0 | keep the settings | that of the levelling: failed (2043), not looked at in this step |
| 23.5 | print the file | |

2043 stands on the screen, and the print runs. Without the failed homing the same 2043 makes the print wait.

<!-- end of the text -->

</details>

### Homing, moving or loading from app or slicer ruins a running print

- **What you see:** Orders to home, to move the head, to switch the motors off or to load filament go to Klipper while a
  print runs, and ruin the print. After homing alone, pause and resume do nothing until it is over.
- **When:** By hand: from the app, the slicer or a program of your own; the screen was not looked at.
- **What to do:** Leave the controls for movement alone while a print runs.

<details><summary>For programmers: master-server-4, master-server-5</summary>

- **Where:** [`PrintfManager.c:66`](../../programs/master_server/Control/PrintfManager.c#L66),
  [`PrintfManager.c:89`](../../programs/master_server/Control/PrintfManager.c#L89),
  [`PrintfManager.c:224`](../../programs/master_server/Control/PrintfManager.c#L224)
- **How to mend it:** Refuse them in one place while a print runs (10 lines).
- **In a program of your own:** Whoever sends an order, a running print allows only what belongs to it.

**After homing during a print, pause and resume do nothing** (master-server-5)

- **What you see:** After an order to home the axes during a print, pause and resume do nothing until the print is over.
- **When:** By hand: the order comes from the app, the slicer or a program of your own.
- **Where:** [`GcodeCmdResAnl.c:4399`](../../programs/master_server/Control/GcodeCmdResAnl.c#L4399),
  [`Controller.c:1161`](../../programs/master_server/Control/Controller.c#L1161),
  [`Controller.c:1202`](../../programs/master_server/Control/Controller.c#L1202)
- **How to mend it:** Set the state back to what it was (2 lines).
- **In a program of your own:** The state of a print is kept in one place, and side jobs cannot change it.

</details>

### After a power cut nobody checks that the same spools are in place

- **What you see:** After a power cut the print goes on when the CFS box is connected. Whether its slots still hold the same
  filament is not looked at.
- **When:** By hand: a spool was changed between the power cut and the start.
- **What to do:** Put the same spools back into the same slots before you let the print go on.

<details><summary>For programmers: master-server-9</summary>

- **Where:** [`powerLossPrepare.cpp:177`](../../programs/master_server/Control/powerLossPrepare.cpp#L177),
  [`powerLossPrepare.cpp:109`](../../programs/master_server/Control/powerLossPrepare.cpp#L109)
- **How to mend it:** Compare tag, material and colour with the file (15 lines).
- **In a program of your own:** A continued print compares each slot with what was there before.

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### The print starts although a step before it failed

- **What you see:** Most steps before a print are sent without a look at the answer. When cleaning the nozzle, the first
  homing of Z or the heating fails, the next step follows all the same, and the print starts. Only the last homing and the
  measuring of the bed are looked at: then the print waits for you.
- **When:** After a fault: homing, heating or cleaning the nozzle fails.
- **What to do:** Watch the first minutes of a print, above all after an error message.

<details><summary>For programmers: master-server-13</summary>

- **Where:** [`AppModeSdPrint.c:1169`](../../programs/master_server/Control/AppModeSdPrint.c#L1169)
- **How to mend it:** Check each answer as the levelling already does (20 lines).
- **In a program of your own:** A step that failed ends the preparation, with its name.

<!-- text: master-server-13 -->

More under master-server-2.

<!-- end of the text -->

</details>

### After OK on some errors the next one is not shown

- **What you see:** After you close one of some twenty errors with OK, the printer does not show the next one, whichever it
  is. A print can stand still without a message, or the question whether to go on with a stopped print never comes. Among
  them are 2000, 2001, 2060, 2093, 2355, 2511 and 3000 to 3002.
- **When:** After a fault: you closed one of these errors, and another one comes before the printer is switched off.
- **What to do:** Switch the printer off and on after such an error, before the next print. The end of `klippy.log` has an
  error that was not shown.

<details><summary>For programmers: master-server-79</summary>

- **Where:** [`FaultCodeFilterManager.c:938`](../../programs/master_server/Control/FaultCodeFilterManager.c#L938),
  [`FaultCodeFilterManager.c:600`](../../programs/master_server/Control/FaultCodeFilterManager.c#L600),
  [errors.md](../../docs/errors.md#when-an-error-comes-back)
- **How to mend it:** Take the mark back as soon as the message is closed (1 line).
- **In a program of your own:** An error that is closed hides no other one.

<!-- text: master-server-79 -->

Played on a PC with 2060, 2092, 2509, 2564, 2571 and 2798, the others follow from the same rule. The question gets lost like
this: the emergency stop of a web page in a print (2001), OK, then only Klipper is started again. The log says `Converting
fault code 115 to 0`, and the note about the print stays on the storage. When the printer is switched off and on,
`master-server` starts anew without the mark.

<!-- end of the text -->

</details>

### A Resume from the app can end the watch over the hotend's fan

- **What you see:** The fan of the hotend stands still, and the print is paused. If somebody then resumes it in the app or in
  Creality Print while nobody has closed message [CF0109](../../docs/errors.md#109) on the printer's screen, nobody watches
  that fan any more until the printer is idle.
- **When:** After a fault: the fan stood still, and the Resume came before the message was closed. After Retry, or OK and
  then Resume, on the printer's screen the watch goes on.
- **What to do:** Make the fan turn first. Then press Retry on the printer's screen, not Resume in the app.

<details><summary>For programmers: master-server-14</summary>

- **Where:** [`AppPrint.c:544`](../../programs/master_server/Control/AppPrint.c#L544),
  [`Controller.c:1192`](../../programs/master_server/Control/Controller.c#L1192)
- **How to mend it:** Watch it again after a minute (5 lines).
- **In a program of your own:** A fan that keeps the hotend alive is watched always.

<!-- text: master-server-14 -->
**Tried on a PC** with Creality's own watch and its own handler of Resume, a nozzle at 250 °C: the fan stops, and after 10
seconds come message 109 and the order to pause. After a Resume without closing the message the fan stood still for ten more
minutes: nothing. Then it turned for a minute and stopped a second time: ten minutes, nothing.

With the whole `master-server` and a fan that never turns:

| You press | What happens |
|---|---|
| Retry on the screen | the print goes on, and pauses again within 2 s |
| OK on the screen, Resume 4 s later | the same |
| Resume while the message is open | the print goes on, no pause in 25 s |

`ControllerOnResume` ends the watch only when the last fault is still 109. The screen clears the fault before it resumes. The
programs for the app and the network hand on the Resume alone, and have an order of their own for closing a message. Whether
the app and Creality Print send that one first is not in the printer's programs.
<!-- end of the text -->

</details>

### A fan of the hotend that gets slow is never reported

- **What you see:** The board counts the turns of the small fan at the hotend, but the printer only asks whether it turns at
  all. A fan that has lost half its speed brings no message. The filament can then soften too far up and block.
- **When:** After a fault: a worn or dirty fan.
- **What to do:** Type `QUERY_FAN_CHECK` in Fluidd's console now and then: fan1_speed is its turns per minute. Compare with
  an earlier number.

<details><summary>For programmers: master-server-84</summary>

- **Where:** [`AppPrint.c:484`](../../programs/master_server/Control/AppPrint.c#L484), `fan_feedback.py:144` in Creality's
  image
- **How to mend it:** A warning below 60 % of the usual speed (6 lines).
- **In a program of your own:** Each fan has a lowest speed, and the screen shows its turns.

<!-- text: master-server-84 -->

Creality's own check, called on a PC once a second with a made-up speed, a minute for each:

| Turns a minute | 8000 | 4000 | 1000 | 100 | 1 | 0 |
|---|---|---|---|---|---|---|
| Message | none | none | none | none | none | CF0109 after 10 s |

<!-- end of the text -->

</details>

### The camera checks say all is clear when they could not look

- **What you see:** The camera checks before a print say that all is clear when they could not look: no picture, a failed
  program or a search that took too long count as an empty bed.
- **When:** After a fault: the camera or the program that looks at the pictures fails.
- **What to do:** Look at the plate yourself before a print. A clean start is no proof that the check ran.

<details><summary>For programmers: master-server-7, ai_capture-1</summary>

- **Where:** [`AppPrint.c:2652`](../../programs/master_server/Control/AppPrint.c#L2652),
  [`AppPrint.c:2704`](../../programs/master_server/Control/AppPrint.c#L2704),
  [`AppPrint.c:2732`](../../programs/master_server/Control/AppPrint.c#L2732),
  [`AppModeSdPrint.c:725`](../../programs/master_server/Control/AppModeSdPrint.c#L725)
- **How to mend it:** Tell a failed check from an empty bed and say so (15 lines).
- **In a program of your own:** A check has three results: good, bad, and not done. The third is shown.

**The checks by camera crash when no picture comes** (ai_capture-1)

- **What you see:** When the camera gives no picture within three seconds, the program for the checks by camera crashes
  instead of saying so. The check before a print then counts as passed.
- **When:** After a fault: the camera or its program gives no picture.
- **Where:** [`ai_snapshot.c:355`](../../programs/camera/ai_capture/ai_snapshot.c#L355)
- **How to mend it:** End with an error when no picture came (2 lines).
- **In a program of your own:** A check without a picture says that it had none.

</details>

### After a warning about spaghetti the camera is silent for 20 minutes

- **What you see:** When you let a print go on after a warning about spaghetti and the camera still sees it, the printer says
  nothing for 20 minutes, also when it gets worse.
- **When:** After a fault: after such a warning, when the loose filament stays where it is.
- **What to do:** Take the loose filament out before you go on, or stay with the printer.

<details><summary>For programmers: master-server-60</summary>

- **Where:** [`PastaDetectV2.c:405`](../../programs/master_server/Control/PastaDetectV2.c#L405)
- **How to mend it:** Warn again when there is clearly more of it (10 lines).
- **In a program of your own:** The printer says that it goes on watching, and warns again when it gets worse.

<!-- text: master-server-60 -->
**Tried on a PC** with Creality's own program: a warning, Resume, the first picture still shows it, and the 20 minutes begin.
Three pictures in a row that show it in this time give no warning. Without the 20 minutes three in a row are what pauses a
print.
<!-- end of the text -->

</details>

### A loose cable makes the printer rewrite the firmware of a board

- **What you see:** When Klipper cannot reach the main or the nozzle board, the printer rewrites that board's firmware
  without a question. A loose cable is enough. A power cut in that minute can leave the board without a program until the
  next start, which writes it again.
- **When:** After a fault: a connection error, or a timing error within a minute after the start.
- **What to do:** Check the cables when a print ends with a lost board, and do not switch the printer off while it recovers.

<details><summary>For programmers: master-server-3</summary>

- **Where:** [`AppPrint.c:1788`](../../programs/master_server/Control/AppPrint.c#L1788),
  [`AppPrint.c:1742`](../../programs/master_server/Control/AppPrint.c#L1742)
- **How to mend it:** Restart the board only, and offer the update (30 lines).
- **In a program of your own:** A board is written only when its version is wrong and the user says yes.

<!-- text: master-server-3 -->
**Tried on a PC:** Creality's own function got Klipper's error for a main board and for a nozzle board that do not answer.
Each time it gave the orders to stop Klipper, to reset the boards and to write the board's program, without a question. The
orders were written down, none was carried out. After a timing error it does the same, but only in the first minute after
switching on. Only a list of versions that has nothing for this board holds it back.
<!-- end of the text -->

</details>

### After one warning about an empty print nobody looks again

- **What you see:** The watch for a head that moves without filament speaks up only once in each print. After error
  [FO0528](../../docs/errors.md#528) and Resume it is silent until the print ends. When the filament stops a second time, the
  print goes on empty.
- **When:** After a fault: the filament stops twice in one print from the CFS.
- **What to do:** Stay with the printer after this error, and look whether filament comes.

<details><summary>For programmers: master-server-78</summary>

- **Where:** [`EmptyPrintDetect.c:104`](../../programs/master_server/Control/EmptyPrintDetect.c#L104),
  [`EmptyPrintDetect.c:55`](../../programs/master_server/Control/EmptyPrintDetect.c#L55)
- **How to mend it:** Take the mark back at Resume (1 line).
- **In a program of your own:** The watch starts anew with each resume.

<!-- text: master-server-78 -->
**Tried on a PC** with Creality's own program and a print from a CFS as its input: the extruder asks for filament and the
box's wheel stands, FO0528 comes after 42 seconds with the order to pause. Then the wheel turns for 36 seconds, and stands
again while the extruder goes on for two minutes: no message, no pause.
<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="master-server-21"></a>**A system update deletes your own files beside printer.cfg.** Copy the folder with the
  configuration to your PC before an update.
- <a name="master-server-27"></a>**A fault that comes back is not shown a second time.** Switch the printer off and on after
  you have repaired something.
- <a name="master-server-17"></a>**Some errors of Klipper never reach the screen.** When the printer does nothing and the
  screen says nothing, look into the console.
- <a name="master-server-28"></a>**The check for spaghetti can stop working in the middle of a print.** A short Pause and
  Resume starts it again. Look at the print yourself now and then.
- <a name="master-server-32"></a>**Security: input from outside is not checked enough.** Print only files from people you
  trust, and keep the printer in a network of its own.
- <a name="master-server-23"></a>**A power cut can empty the history and your settings.** Nothing prevents it. Note settings
  that matter to you.
- <a name="master-server-19"></a>**A print from the stick replaces a file of the same name.** Give files different names, and
  wait until the copy is done before you press anything.
- <a name="master-server-20"></a>**Copying a file that is too large fills the storage and breaks off.** Delete old files when
  the printer says that its storage is nearly full.
- <a name="master-server-63"></a>**Own macros for loading go wrong on the screen's buttons.** Write plain commands into
  `LOAD_MATERIAL` and `QUIT_MATERIAL`, one per line. Put the rest into another macro that they call.
- <a name="master-server-29"></a>**A crashed camera program leaves the test before a print hanging.** Switch the printer off
  and on.
- <a name="master-server-25"></a>**Orders get lost when Klipper is silent for ten seconds.** Look whether the printer did
  what you asked, and ask again if not.
- <a name="master-server-24"></a>**Restarting single programs can leave the screen dark.** Never restart single programs.
  Switch the printer off and on.
- <a name="master-server-65"></a>**A file with a very long name on a stick cannot be printed.** Give the file a short name.
  If the printer has stopped, switch it off and on.
- <a name="master-server-64"></a>**A very long name can end the main program.** Keep the names of macros, objects and files
  under 60 letters.
- <a name="master-server-26"></a>**The screen goes dead for a while when the memory runs full.**
- <a name="master-server-75"></a>**After a broken update the printer says for ever that one is running.** Switch the printer
  off and on.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A system update deletes your own files beside printer.cfg (master-server-21)</summary>

- **What you see:** A system update deletes everything in the folder of the configuration except `printer.cfg`: your own
  macro files, the settings of Fluidd's camera, the old copies. If the power fails in between, `printer.cfg` is gone too.
- **When:** Always, at every system update.
- **Where:** [`UpgradeManager.c:834`](../../programs/master_server/Upgrade/UpgradeManager.c#L834)
- **How to mend it:** Delete only Creality's own files (15 lines).
- **In a program of your own:** An update never touches files that it did not bring.

<!-- text: master-server-21 -->

After a system image is written, `master-server` moves `printer.cfg` to `/tmp`, removes everything in `printer_data/config`
and moves `printer.cfg` back. None of the three steps is checked. Your own include files are gone, and if the power fails in
between, so is `printer.cfg`: `/tmp` is in memory. The first start after it also deletes the lists and previews of the G-code
files. The G-code files themselves, in `printer_data/gcodes`, are not touched there.

**Tried on a PC** with Creality's `UpgradeManagerSystemDone`, its shell orders printed and not run: `printer.cfg` goes to
`/tmp/printer.cfg.temp`, then comes `rm -rf /mnt/UDISK/printer_data/config/*`, then the file goes back.

An owner lost [the settings of own macros](https://github.com/xeladotbe/k2-override-stick/issues/11) in the update to
1.1.8.0.

<!-- end of the text -->

</details>

<details><summary>A fault that comes back is not shown a second time (master-server-27)</summary>

- **What you see:** A fault message that you closed is not shown again when the fault comes back. For most of them only a
  restart of the printer helps.
- **When:** Always; in one log a fault was shown once and hidden 99 times.
- **Where:** [`FaultCodeFilterManager.c:291`](../../programs/master_server/Control/FaultCodeFilterManager.c#L291)
- **How to mend it:** Call the function that forgets old faults, which is there (3 lines).
- **In a program of your own:** A fault that comes back is shown again.

</details>

<details><summary>Some errors of Klipper never reach the screen (master-server-17)</summary>

- **What you see:** An error of Klipper's that does not carry one of Creality's numbers is dropped: the screen shows nothing,
  and the order or the print simply does not go on.
- **When:** At times: errors of your own macros and of parts of Klipper that Creality did not change.
- **Where:** [`GcodeCmdResAnl.c:1988`](../../programs/master_server/Control/GcodeCmdResAnl.c#L1988)
- **How to mend it:** Show the text as it is, with a number for unknown (10 lines).
- **In a program of your own:** Every error is shown, with its text when there is no number.

</details>

<details><summary>The check for spaghetti can stop working in the middle of a print (master-server-28)</summary>

- **What you see:** When one answer of the camera check for spaghetti gets lost, the check stays off until the next pause.
  Nobody says so.
- **When:** At times; seen once.
- **Where:** [`PastaDetectV2.c:98`](../../programs/master_server/Control/PastaDetectV2.c#L98)
- **How to mend it:** Give up after a minute and ask again (5 lines).
- **In a program of your own:** A watch that has stopped says that it has stopped.

<!-- text: master-server-28 -->
**Tried on a PC** with Creality's own program: it asks for a picture every 20 seconds. When one answer stayed away, it did
not ask again for two hours. After a pause and a resume it asked again within 20 seconds.
<!-- end of the text -->

</details>

<details><summary>Security: input from outside is not checked enough (master-server-32)</summary>

- **What you see:** What comes from outside is not checked enough before it is used.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** What comes from outside is checked in one place before anything uses it.

</details>

<details><summary>A power cut can empty the history and your settings (master-server-23)</summary>

- **What you see:** The print history, the list of errors, the time-lapse list and your settings for prints are written
  straight into their files. A power cut in that moment leaves them empty.
- **When:** After a power cut.
- **Where:** [`SaveFile.c:3178`](../../programs/master_server/Base/SaveFile/SaveFile.c#L3178),
  [`SaveFile.c:2081`](../../programs/master_server/Base/SaveFile/SaveFile.c#L2081)
- **How to mend it:** Use the safe writer that is there already (6 lines).
- **In a program of your own:** Every file is written beside the old one and swapped.

<!-- text: master-server-23 -->

**State files can come back empty after a power cut (read)**

**How likely:** after a power cut. **You notice:** the history, preferences or materials are gone.

Print history, fault codes, preferences, the Z position and material edits are written straight into their files. A safe
writer (temporary file, `fsync`, rename) exists in the program and is used for two files only (`SaveFile.c`).

<!-- end of the text -->

</details>

<details><summary>A print from the stick replaces a file of the same name (master-server-19)</summary>

- **What you see:** A file from the USB stick is copied before it is printed. A file with the same name on the printer is
  replaced without a question, and stop is not taken until the copy is done.
- **When:** Always, when you print from a stick; the wait is long with large files.
- **Where:** [`Controller.c:624`](../../programs/master_server/Control/Controller.c#L624),
  [`Controller.c:634`](../../programs/master_server/Control/Controller.c#L634)
- **How to mend it:** Copy in a thread of its own and ask before replacing (30 lines).
- **In a program of your own:** A print from a stick leaves your own files alone.

</details>

<details><summary>Copying a file that is too large fills the storage and breaks off (master-server-20)</summary>

- **What you see:** Copying a file that is larger than the free space starts anyway and breaks off when the storage is full.
  A smaller one is refused, with a message, when less than 512 MB would be left.
- **When:** At times: a nearly full printer and a large file.
- **Where:** [`CopyFile.c:230`](../../programs/master_server/ConfigFile/CopyFile.c#L230)
- **How to mend it:** Compare before subtracting (1 line).
- **In a program of your own:** A copy starts only when it fits.

</details>

<details><summary>Own macros for loading go wrong on the screen's buttons (master-server-63)</summary>

- **What you see:** The screen's buttons for loading and unloading send your macro line by line, without Klipper's template
  language. The lines of every branch run, whatever the condition says. A temperature from a variable becomes 0, and a move
  with a variable in it stops Klipper with error [XS2060](../../docs/errors.md#2060).
- **When:** By hand: you put {% if %} or variables into one of these macros.
- **Where:** [`ConfigAnl.c:129`](../../programs/master_server/Base/KlipperConfig/ConfigAnl.c#L129),
  [`PrintfManager.c:1170`](../../programs/master_server/Control/PrintfManager.c#L1170), `gcode.py:273` in Creality's image
- **How to mend it:** Call the macro by its name (10 lines).
- **In a program of your own:** The screen calls your macro by its name, as Fluidd does.

</details>

<details><summary>A crashed camera program leaves the test before a print hanging (master-server-29)</summary>

- **What you see:** When the program that looks at the pictures breaks off during a flow or laser test, the main program
  waits in a loop for ever and keeps one processor core busy.
- **When:** After a fault.
- **Where:** [`AppFuncModule.c:281`](../../programs/master_server/Control/AppFuncModule.c#L281)
- **How to mend it:** End the loop when the other side is gone (2 lines).
- **In a program of your own:** A lost partner is an error, not a reason to wait.

<!-- text: master-server-29 -->
**Tried on a PC** with Creality's `AiServerRecv` and a limit of 0.2 s: a whole answer came back, and no answer at all ended
with an error after the limit. When the other program had ended, the function never came back and kept a processor core at
full load: `read` gives 0 bytes then, `select` says "ready" at once, and the loop goes round.
<!-- end of the text -->

</details>

<details><summary>Orders get lost when Klipper is silent for ten seconds (master-server-25)</summary>

- **What you see:** When Klipper is silent for ten seconds, the main program closes the connection and forgets every order
  that was waiting. It does not say so.
- **When:** At times, on a busy printer.
- **Where:** [`PrintControl.c:1564`](../../programs/master_server/Control/PrintControl.c#L1564)
- **How to mend it:** Send the waiting orders again (10 lines).
- **In a program of your own:** An order is done or refused, never forgotten.

<!-- text: master-server-25 -->

**Klipper loses its client after 10 s of silence (read)**

**How likely:** at times. **You notice:** a command from the screen that has no effect.

`master-server` closes the connection when nothing arrives for 10 s, and forgets the requests that wait. A command from the
screen that was given in that time gets no answer.

<!-- end of the text -->

</details>

<details><summary>Restarting single programs can leave the screen dark (master-server-24)</summary>

- **What you see:** Stopping Creality's programs in the moment in which one of them writes blocks the others. The screen
  stays dark until the printer is restarted.
- **When:** At times, after a restart of the programs by hand.
- **Where:** [`SystemCmd.c:588`](../../programs/master_server/SystemCmd/SystemCmd.c#L588)
- **How to mend it:** A time limit, and a fresh lock at the start (12 lines).
- **In a program of your own:** Programs talk over connections that end with the program.

<!-- text: master-server-24 -->

The services share memory guarded by semaphores, and `/etc/init.d/app` stops them with `killall -9`. A stop during a write
leaves the semaphore taken. The next start opens the same semaphore without resetting it and waits without a time limit.

**Tried on a PC** with Creality's `SystemCmdShmOpen` and `SystemCmdShmWrite`: a program was stopped in the middle of its
write. The next one opened the same memory, and its first write never came back. After a program that ended in peace it came
back at once.

<!-- end of the text -->

</details>

<details><summary>A file with a very long name on a stick cannot be printed (master-server-65)</summary>

- **What you see:** A file name of more than about 220 letters on a USB stick loses its end when the file is copied, also the
  .gcode. Klipper then does not know the file, and after heating and levelling the whole printer stops
  ([XS2060](../../docs/errors.md#2060)).
- **When:** By hand: a very long file name.
- **Where:** [`Controller.c:595`](../../programs/master_server/Control/Controller.c#L595)
- **How to mend it:** Refuse the name with a message (5 lines).
- **In a program of your own:** A file name can be as long as the disk allows.

</details>

<details><summary>A very long name can end the main program (master-server-64)</summary>

- **What you see:** The main program does not check the length of some names. A very long name of a macro, of an object in
  the print or of a file can damage its memory and end it.
- **When:** By hand: very long names.
- **Where:** [`GcodeCmdResAnl.c:4146`](../../programs/master_server/Control/GcodeCmdResAnl.c#L4146)
- **How to mend it:** Check the length at each copy (60 places).
- **In a program of your own:** A name that is too long is cut, and nothing else happens.

<!-- text: master-server-64 -->
`master-server` copies texts without a check of their length in many places. A text that is too long damages the program's
memory, and in most cases ends it. A few were replayed, most were read, and none was seen on a printer. In practice: keep
names short, and do not print files from a source you do not trust.
<!-- end of the text -->

</details>

<details><summary>The screen goes dead for a while when the memory runs full (master-server-26)</summary>

- **What you see:** The main program ends itself when it uses more than 150 MB, also during a print. The screen gets no
  answers until it has started again.
- **When:** Not known; in one night it used 42 MB at most.
- **Where:** [`memCheck.c:48`](../../programs/master_server/utils/memCheck.c#L48)
- **How to mend it:** Only when nothing prints (2 lines).
- **In a program of your own:** A program that runs for months does not lose memory.

</details>

<details><summary>After a broken update the printer says for ever that one is running (master-server-75)</summary>

- **What you see:** When the program for updates breaks off, the main program goes on saying that an update runs. Every
  further update is refused.
- **When:** After a fault, until the printer is restarted.
- **Where:** [`UpgradeManager.c:678`](../../programs/master_server/Upgrade/UpgradeManager.c#L678),
  [`UpgradeManager.c:901`](../../programs/master_server/Upgrade/UpgradeManager.c#L901)
- **How to mend it:** End the wait when that program is gone (10 lines).
- **In a program of your own:** An update has an end, also a bad one.

</details>

</details>

## Annoying, but the print goes on

- <a name="master-server-30"></a>**A power cut during a factory reset clears the printer's counters.** Do not switch the
  printer off during a factory reset.
- <a name="master-server-59"></a>**The test for pressure advance can leave pressure advance off.** Switch the test off for
  files whose comments do not name the speeds.
- <a name="master-server-66"></a>**Every print is recorded and photographed, agreement or not.** Delete `pipe-*`,
  `print_list-*` and `statistic-*` in `/mnt/UDISK/creality/gui/config` over SSH.
- <a name="master-server-38"></a>**An update switches "pause when the camera sees a problem" back on.** Look at the settings
  of the camera checks after an update.
- <a name="master-server-36"></a>**Pause does nothing while the printer prepares a print.** Use stop, and start the print
  again.
- <a name="master-server-37"></a>**A refused start from the app or the slicer gets no answer.** Look at the screen, and start
  again when the printer is idle.
- <a name="master-server-44"></a>**The print history does not say why a print ended.** Write down what you want to keep. The
  list ends at 50 prints.
- <a name="master-server-46"></a>**The file list shows wrong times, filament and temperatures.** Trust what your slicer says.
  The print itself is right.
- <a name="master-server-45"></a>**The mark "does not fit this printer" is often wrong.** Do not trust the mark. Check nozzle
  and temperatures in your slicer.
- <a name="master-server-41"></a>**A spool entered by hand always shows 100 percent.** Look at the spool before a long print.
- <a name="master-server-50"></a>**A short print gets no time-lapse film.** Set a shorter film, and leave the printer on for
  some minutes after the print.
- <a name="master-server-40"></a>**The result of the bed's PID test gets lost.** Enter `CXSAVE_CONFIG` in the console after
  the test.
- <a name="master-server-47"></a>**No sound at the end of a print or at an error.**
- <a name="master-server-70"></a>**Buttons wait up to two seconds while an error is shown.**
- <a name="master-server-49"></a>**Every print starts a few seconds late.**
- <a name="master-server-35"></a>**A deleted 3MF file with a blank in its name still takes up space.** Give 3MF files names
  without blanks.
- <a name="master-server-71"></a>**USB sticks and cables can stop being noticed until a restart.** Restart the printer.
- <a name="master-server-82"></a>**A missing or broken chamber camera brings no message.** Open the live picture before a
  print that you want to watch or film. If it stays dark, check the plug of the camera, then switch the printer off and on.
- <a name="master-server-52"></a>**Two settings in printer.cfg work only in one spelling.** Write `forced_leveling: true` and
  `elevated_chamber_temp: True`, exactly so.
- <a name="master-server-39"></a>**There is no way back to a firmware older than 1.1.5.0.**
- <a name="master-server-54"></a>**A second USB stick is not seen.** Use one stick.
- <a name="master-server-73"></a>**Retry reports success also when it failed again.** Watch the head after a Retry: filament
  has to move and the print has to go on. If nothing happens for some minutes, switch the printer off and on.
- <a name="master-server-76"></a>**A system update takes your own filaments out of the list.** Delete the folder
  /mnt/UDISK/creality/userdata/box/usrMaterial over SSH, then update the list of filaments. Your own ones are loaded again.
- <a name="master-server-77"></a>**The head jumps about in a time-lapse film.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A power cut during a factory reset clears the printer's counters (master-server-30)</summary>

- **What you see:** During a factory reset the printer's hours, the filament used and the last height of the bed lie only in
  memory. If the power fails then, they are gone. The levelling of the bed is deleted by every factory reset, with or without
  a power cut.
- **When:** By hand: a factory reset and a power cut in the same moment.
- **Where:** [`Controller.c:916`](../../programs/master_server/Control/Controller.c#L916),
  [`Controller.c:939`](../../programs/master_server/Control/Controller.c#L939)
- **How to mend it:** Leave them where they are and delete around them (10 lines).
- **In a program of your own:** What is to stay is never moved.

</details>

<details><summary>The test for pressure advance can leave pressure advance off (master-server-59)</summary>

- **What you see:** With the test for pressure advance switched on, a file that does not name its speeds in its comments
  brings error [AC0504](../../docs/errors.md#504). The screen says that it prints with the default, but the value is one that
  nobody has set. In both tries it was 0, so the print had no pressure advance.
- **When:** At times: the test is on, and the comments of the file do not name the speeds as Creality Print, OrcaSlicer and
  PrusaSlicer do.
- **Where:** [`AppFuncModule.c:4553`](../../programs/master_server/Control/AppFuncModule.c#L4553),
  [`AppModeSdPrint.c:1697`](../../programs/master_server/Control/AppModeSdPrint.c#L1697)
- **How to mend it:** Give the number its value before the file is read (1 line).
- **In a program of your own:** What cannot be measured is taken from the filament, and the screen says so.

</details>

<details><summary>Every print is recorded and photographed, agreement or not (master-server-66)</summary>

- **What you see:** The printer writes a record of every print and takes photos of the chamber: after the first layer, every
  five minutes, when you pause and when you stop. Without the privacy agreement they are not sent, but the records are never
  deleted.
- **When:** Always.
- **Where:** [`DataTracking.c:1169`](../../programs/master_server/Control/DataTracking.c#L1169),
  [`DataTrackingUtils.c:115`](../../programs/master_server/Control/DataTrackingUtils.c#L115)
- **How to mend it:** Write nothing without the agreement (2 lines).
- **In a program of your own:** No records and no photos that you did not ask for.

**The screen takes a photo at each fault** (display-server-53)

- **What you see:** The screen takes a photo of the chamber at a fault too, and writes down the fault with its time and the
  print it belongs to. Only the last photo stays, the notes are never deleted.
- **When:** After a fault, when the chamber camera works.
- **Where:** [`data_tracking.c:116`](../../programs/display_server/k1_horizontal_ui/data_tracking.c#L116),
  [`data_tracking.c:214`](../../programs/display_server/k1_horizontal_ui/data_tracking.c#L214)
- **How to mend it:** Ask first (5 lines).
- **In a program of your own:** Nothing is recorded that nobody has switched on.

</details>

<details><summary>An update switches "pause when the camera sees a problem" back on (master-server-38)</summary>

- **What you see:** After every system update the setting to pause a print when the camera sees a problem is switched on
  again, whatever you chose.
- **When:** Always, at every update.
- **Where:** [`UpgradeManager.c:1089`](../../programs/master_server/Upgrade/UpgradeManager.c#L1089)
- **How to mend it:** Do it once, for old versions only (2 lines).
- **In a program of your own:** An update keeps every choice of the user.

</details>

<details><summary>Pause does nothing while the printer prepares a print (master-server-36)</summary>

- **What you see:** Pause during the preparation of a print does nothing. The screen says so, the app and the slicer do not.
- **When:** Always, from the start until the first layer.
- **Where:** [`Controller.c:1161`](../../programs/master_server/Control/Controller.c#L1161)
- **How to mend it:** Answer the app and the slicer, or pause after the step (5 lines).
- **In a program of your own:** The pause is kept and done after the step that runs.

</details>

<details><summary>A refused start from the app or the slicer gets no answer (master-server-37)</summary>

- **What you see:** A start from the app or the slicer that is refused, because the printer is busy or loads filament, gets
  no answer.
- **When:** Always, when the printer is not idle.
- **Where:** [`Controller.c:1082`](../../programs/master_server/Control/Controller.c#L1082)
- **How to mend it:** Answer with the reason (4 lines).
- **In a program of your own:** Every order gets an answer with a reason.

</details>

<details><summary>The print history does not say why a print ended (master-server-44)</summary>

- **What you see:** The print history says only done or not done. A print that ended by a power cut or a crash stays there
  with 0 minutes and 0 grams. The list ends at 50 prints.
- **When:** Always.
- **Where:** [`SaveFile.c:3066`](../../programs/master_server/Base/SaveFile/SaveFile.c#L3066),
  [`SaveFile.c:3025`](../../programs/master_server/Base/SaveFile/SaveFile.c#L3025)
- **How to mend it:** Save time, filament and the reason while it prints (20 lines).
- **In a program of your own:** The history keeps every print with its end, its reason and its use.

</details>

<details><summary>The file list shows wrong times, filament and temperatures (master-server-46)</summary>

- **What you see:** Times, filament and temperatures of files from PrusaSlicer, OrcaSlicer or Simplify3D can be shown wrong:
  one sum for all colours, 801 mm for 4568 mm, or the nozzle's decimals as the temperature of the bed.
- **When:** Always, with several colours, and with Simplify3D.
- **Where:** [`PrusaParser.c:61`](../../programs/master_server/Control/GcodeParser/PrusaParser.c#L61),
  [`SimplifyParser.c:26`](../../programs/master_server/Control/GcodeParser/SimplifyParser.c#L26)
- **How to mend it:** Read each filament for itself (20 lines).
- **In a program of your own:** What the slicer wrote is shown as it is, per filament.

<!-- text: master-server-46 -->

**`Control/GcodEmetadata.c`, `Control/GcodeParser/`**

| Where | What | How sure | How likely |
|---|---|---|---|
| several functions | The length of a comment is not always checked before it is copied | read | not known: a gcode file with very long comments |
| `PrusaFilamentLength` `0x100c84` | The lengths of all filaments are added up. A print with several colours from PrusaSlicer, OrcaSlicer or BambuStudio is listed with one sum, where a file from Creality Print has each | replayed | always: every such file |
| `SimplifyFilamentLength` `0x10190c` | The decimals of the millimetres are taken for the metres: "4567.8 mm (4.57 m)" is listed as 801 mm | replayed | always: every file from Simplify3D with that line |
| `CrealityPrintTime` `0x10253c` | A line with two times, "model printing time" and "total estimated time", gives no time at all. The reading also ends at the first move, so what the file says behind its moves is missing too | replayed | not known: whether a slicer that names itself Creality writes that line |
| `GcodEmetadataReadFile` `0xdd6a4` | When the nozzle's temperature behind `START_PRINT` has decimals, these are taken for the bed's: "220.5" and "60" are listed as 220.5 and 0.5 | replayed | by hand: slicers write whole numbers |
| `CrealityMaxPrintTemps` `0x103404` | When the highest temperature of the bed is a whole number, as in "120,350", the nozzle's is read as 0. The check against what this printer's nozzle bears is then left out | replayed | always: every file with whole numbers |
| `ValidateGcodeCompatibilityIndependent` `0xe021c` | A file that names another slicer than Creality's counts as not fitting, and what else does not fit is then not told apart: only the first reason is kept | replayed | always: every such file |
| `GcodEmetadataReadFile`, `GcodEmetadataSaveImage` | Four log lines announce a state and never print it | read | always, log only |
| five functions | Four older readers of time, filament, layer height and material are never called; neither is `CreateFile` in `Control/CreateFile.c` | read | never in stock |

<!-- end of the text -->

**Decimals in the nozzle's temperature confuse the file list** (master-server-67)

- **What you see:** When the nozzle's temperature in a print file has decimals, the file list takes them for the bed's: 220.5
  and 60 are shown as 220.5 and 0.5.
- **When:** By hand: slicers write whole degrees.
- **Where:** [`GcodEmetadata.c:442`](../../programs/master_server/Control/GcodEmetadata.c#L442)
- **How to mend it:** Read the two numbers by their names (6 lines).
- **In a program of your own:** The list shows what the file says.

</details>

<details><summary>The mark "does not fit this printer" is often wrong (master-server-45)</summary>

- **What you see:** A file from another slicer than Creality's is marked as not fitting this printer, also when it fits. A
  3MF file always counts as fitting, and a file that is too hot for the nozzle mostly gets no mark.
- **When:** Always, with files from other slicers.
- **Where:** [`GcodEmetadata.c:770`](../../programs/master_server/Control/GcodEmetadata.c#L770)
- **How to mend it:** Judge by size, nozzle and temperature (5 lines).
- **In a program of your own:** A file is judged by what is in it, not by who made it.

<!-- text: master-server-45 -->

More under master-server-46.

<!-- end of the text -->

**No warning when a file is too hot for the nozzle** (master-server-68)

- **What you see:** The note "this file is too hot for your nozzle" is missing for most files: when the bed's highest
  temperature is a whole number, the nozzle's is read as 0.
- **When:** Always, with whole numbers.
- **Where:** [`CrealityParser.c:336`](../../programs/master_server/Control/GcodeParser/CrealityParser.c#L336)
- **How to mend it:** Take the number behind the comma (1 line).
- **In a program of your own:** A file that is too hot for the nozzle is marked before the start.

**Every 3MF file counts as fitting the printer** (master-server-69)

- **What you see:** Every 3MF file counts as fitting this printer. Whether that is true stands only at the plates in it.
- **When:** Always.
- **Where:** [`GcodeManager.c:416`](../../programs/master_server/Control/GcodeManager.c#L416)
- **How to mend it:** Take the worst result of its plates (4 lines).
- **In a program of your own:** The 3MF shows what its plates say.

</details>

<details><summary>A spool entered by hand always shows 100 percent (master-server-41)</summary>

- **What you see:** A spool that you entered by hand always shows 100 percent, and the printer never warns that it is nearly
  empty.
- **When:** Always, with spools without a tag.
- **Where:** [`filament.cpp:58`](../../programs/master_server/Control/MultiColor/filament.cpp#L58),
  [`slot.cpp:67`](../../programs/master_server/Control/MultiColor/slot.cpp#L67)
- **How to mend it:** Count what was used (25 lines).
- **In a program of your own:** Used filament is counted for every spool.

</details>

<details><summary>A short print gets no time-lapse film (master-server-50)</summary>

- **What you see:** The film of a time lapse is made only after the print. A short print gets none, and nobody says so. The
  next print deletes the pictures.
- **When:** Always, when the film would be shorter than the set time. On a new printer that is a print of fewer than about 45
  layers.
- **Where:** [`AppPrint.c:2099`](../../programs/master_server/Control/AppPrint.c#L2099),
  [`Controller.c:646`](../../programs/master_server/Control/Controller.c#L646)
- **How to mend it:** Say it, and keep the pictures until the film is there (10 lines).
- **In a program of your own:** The film grows with the print.

</details>

<details><summary>The result of the bed's PID test gets lost (master-server-40)</summary>

- **What you see:** The result of the PID test of the bed is not saved. It is lost when the printer is switched off before
  the next print with levelling. The nozzle's result is saved.
- **When:** By hand: only when an app or another program starts the test of the bed. The screen has one for the nozzle alone.
- **Where:** [`Controller.c:293`](../../programs/master_server/Control/Controller.c#L293), `pid_calibrate.py:64` in
  Creality's image
- **How to mend it:** Save it as for the nozzle (1 line).
- **In a program of your own:** A calibration that ended well is saved.

</details>

<details><summary>No sound at the end of a print or at an error (master-server-47)</summary>

- **What you see:** The K2 Plus gives no sound at the end of a print or at an error: the program knows sounds for other
  models only.
- **When:** Always.
- **Where:** [`AudioManager.c:162`](../../programs/master_server/Audio/AudioManager.c#L162)
- **How to mend it:** Add the model to the list (1 line).
- **In a program of your own:** A sound at the end and at an error, with a switch.

<!-- text: master-server-47 -->

Creality's own program, asked on a PC for the sound at the end of a print and for the one at an error: as a K2 or a K2 Pro it
sends the tones to the sound program, as a K2 Plus it sends an empty message.

<!-- end of the text -->

</details>

<details><summary>Buttons wait up to two seconds while an error is shown (master-server-70)</summary>

- **What you see:** While an error is shown, a button that you press can wait up to two seconds before anything happens.
- **When:** At times: during an error.
- **Where:** [`FaultCodeFilterManager.c:1138`](../../programs/master_server/Control/FaultCodeFilterManager.c#L1138)
- **How to mend it:** Do not wait for the next check (6 lines).
- **In a program of your own:** Buttons work at once, also during an error.

</details>

<details><summary>Every print starts a few seconds late (master-server-49)</summary>

- **What you see:** At most one order leaves for Klipper every tenth of a second. The steps before a print alone wait 3
  seconds for that.
- **When:** Always.
- **Where:** [`PrintControl.c:1562`](../../programs/master_server/Control/PrintControl.c#L1562)
- **How to mend it:** Send as soon as there is something to send (5 lines).
- **In a program of your own:** Orders leave at once.

**The printer is busy with itself while it prints** (master-server-53)

- **What you see:** The printer copies and compares its whole state a hundred times a second, writes the spools' file at
  every message of the CFS and logs almost every line. The processor lacks this time while it prints.
- **When:** Always.
- **Where:** [`AppPrint.c:1305`](../../programs/master_server/Control/AppPrint.c#L1305),
  [`materialManager.cpp:88`](../../programs/master_server/Control/MultiColor/materialManager.cpp#L88)
- **How to mend it:** Write only what has changed (30 lines).
- **In a program of your own:** What did not change costs nothing.

<!-- text: master-server-53 -->

**Cost on a slow processor (an address here is that of `1.1.7.0`)**

The printer's processor is short of time while it prints. These cost some of it for nothing:

- The device state is copied and compared field by field every 10 ms, about 250 KB each time (computed, not measured). A
  change rewrites 1 MiB of shared memory for 28 KB of content (`AppPrint.c` `0xf0d80`, `SystemCmd.c` `0x1a1ce4`).
- A buffer of 2 MiB is cleared after every batch of messages from Klipper (`PrintControl.c` `0xa8488`).
- Every status message of the CFS rewrites the material file on the flash and 1 MiB of shared memory, changed or not: 1653
  times in the log of one night (`materialManager.cpp` `0x17bbd0`).
- The log: 9155 of 9252 G-code lines in that night brought a "get json fail" warning; the table of fault rules was printed
  whole at every check; the heartbeat writes five lines each time.
- A shell with `ps | grep` runs every 30 s to see whether Klipper is alive, and one with `sync` at every print start.

<!-- end of the text -->

</details>

<details><summary>A deleted 3MF file with a blank in its name still takes up space (master-server-35)</summary>

- **What you see:** A 3MF file with a blank in its name leaves its unpacked files behind when you delete it. They are hidden
  and take up space for good.
- **When:** Always, with such a name.
- **Where:** [`GcodeManager.c:1034`](../../programs/master_server/Control/GcodeManager.c#L1034),
  [`GcodeManager.c:310`](../../programs/master_server/Control/GcodeManager.c#L310)
- **How to mend it:** Delete the folder by its whole name (4 places).
- **In a program of your own:** Deleting a file deletes all that was made from it.

<!-- text: master-server-35 -->
**Tried on a PC** with Creality's `Remove3mf`: the unpacked folder of `part.3mf` is gone afterwards, the one of `my part.3mf`
stays.
<!-- end of the text -->

</details>

<details><summary>USB sticks and cables can stop being noticed until a restart (master-server-71)</summary>

- **What you see:** When the small program that watches the USB ports ends, USB sticks, a camera or a network cable that you
  plug in or pull out are not noticed any more. Nothing starts it again, and the main program looks for it once, at its own
  start.
- **When:** After a fault: never seen.
- **Where:** [`SysTransfer.c:387`](../../programs/master_server/SysTransfer/SysTransfer.c#L387),
  [`monitor.c:19`](../../programs/services/Monitor/UserMain/monitor.c#L19), `device_manager:11` in Creality's image
- **How to mend it:** Let the system start it again (1 line), and look for it again when it is gone (10 lines).
- **In a program of your own:** Every program that ends is started again, and the others find it.

</details>

<details><summary>A missing or broken chamber camera brings no message (master-server-82)</summary>

- **What you see:** A chamber camera that is missing or broken brings no message. The printer looks for it five times and
  calls a program for its power that is not on the K2 Plus. Nor does it ever switch the camera off in a chamber that is too
  hot.
- **When:** After a fault: the camera is broken or its plug is loose.
- **Where:** [`AppPrint.c:761`](../../programs/master_server/Control/AppPrint.c#L761),
  [`AppPrint.c:859`](../../programs/master_server/Control/AppPrint.c#L859),
  [`FileManager.c:423`](../../programs/master_server/ConfigFile/FileManager.c#L423)
- **How to mend it:** Show the message after five misses (1 line).
- **In a program of your own:** A part that does not answer is named on the screen.

</details>

<details><summary>Two settings in printer.cfg work only in one spelling (master-server-52)</summary>

- **What you see:** Two settings in `printer.cfg` are read only in one spelling: `forced_leveling` must be true,
  `elevated_chamber_temp` must be True. Written otherwise they count as off.
- **When:** By hand: an edited `printer.cfg`.
- **Where:** [`ConfigAnl.c:173`](../../programs/master_server/Base/KlipperConfig/ConfigAnl.c#L173),
  [`ConfigAnl.c:459`](../../programs/master_server/Base/KlipperConfig/ConfigAnl.c#L459)
- **How to mend it:** Compare without regard to capitals (2 lines).
- **In a program of your own:** Settings are read once, by Klipper, and everybody asks Klipper.

</details>

<details><summary>There is no way back to a firmware older than 1.1.5.0 (master-server-39)</summary>

- **What you see:** A firmware older than 1.1.5.0 is refused from the USB stick without a reason that says so.
- **When:** By hand: going back to an old version.
- **Where:** [`UpgradeManager.c:167`](../../programs/master_server/Upgrade/UpgradeManager.c#L167)
- **How to mend it:** Show the oldest version that is allowed (5 lines).
- **In a program of your own:** Going back is allowed, with a warning.

</details>

<details><summary>A second USB stick is not seen (master-server-54)</summary>

- **What you see:** Only the first USB stick counts. A second one is not seen, not even when the first is pulled out.
- **When:** At times: two sticks.
- **Where:** [`SysTransfer.c:137`](../../programs/master_server/SysTransfer/SysTransfer.c#L137)
- **How to mend it:** Walk through all of them (10 lines).
- **In a program of your own:** Every stick is shown under its name.

<!-- text: master-server-54 -->

The service for sticks reports two of them, `udisk_0` and `udisk_1`. The main program, given such a report on a PC, takes the
path of the first. When the first is pulled out it says "no stick", although the second is still in.

<!-- end of the text -->

**A third USB stick is forgotten without a word** (device_manager-2)

- **What you see:** Two places on USB can be known at once. A third stick, or a third part of one stick, is taken without a
  word and forgotten.
- **When:** By hand: three sticks, or a stick with several parts.
- **Where:** [`device_manager.c:159`](../../programs/services/device_manager/device_manager.c#L159)
- **How to mend it:** Answer with an error (1 line).

</details>

<details><summary>Retry reports success also when it failed again (master-server-73)</summary>

- **What you see:** After Retry the printer counts the step as done as soon as the command has ended, also when it failed
  again or did nothing. When it did nothing, no message comes at all.
- **When:** After a fault, always when a Retry fails again.
- **Where:** [`GcodeCmdResAnl.c:2088`](../../programs/master_server/Control/GcodeCmdResAnl.c#L2088),
  [cfs.md](../../notes/protocol/master_server/contracts/cfs.md#retry)
- **How to mend it:** Look for a new error before the answer (6 lines).
- **In a program of your own:** A step counts as done when it was seen to work, not when its command has ended.

</details>

<details><summary>A system update takes your own filaments out of the list (master-server-76)</summary>

- **What you see:** When an update of the printer brings a newer list of filaments, the list is replaced, and your own
  filaments are no longer in it. They do not come back either: their files are still there, so the printer takes them for
  loaded.
- **When:** At an update that brings a newer list, with filaments of your own from your account.
- **Where:** [`UpgradeManager.c:1053`](../../programs/master_server/Upgrade/UpgradeManager.c#L1053),
  [`UpgradeManager.c:1058`](../../programs/master_server/Upgrade/UpgradeManager.c#L1058),
  [`userMaterial.hpp:81`](../../programs/cloud/include/internal/userMaterial.hpp#L81)
- **How to mend it:** Take the own ones over, as at an update of the list alone (10 lines).
- **In a program of your own:** An update never touches what is yours.

</details>

<details><summary>The head jumps about in a time-lapse film (master-server-77)</summary>

- **What you see:** The picture of a time lapse is taken wherever the head stands at that moment, so it jumps about in the
  film. There is a setting to move the head aside for the picture, but nothing uses it.
- **When:** Always.
- **Where:** [`GcodeCmdResAnl.c:3622`](../../programs/master_server/Control/GcodeCmdResAnl.c#L3622),
  [`AppManager.c:641`](../../programs/master_server/App/AppManager.c#L641)
- **How to mend it:** Move the head aside before the picture (20 lines).
- **In a program of your own:** The head stands at the same place in each picture.

</details>

</details>

## Harmless

- <a name="master-server-16"></a>**The check for waste drives the head aside also when it cannot pause.**
- <a name="master-server-43"></a>**The preset for ABS is far too cold, but nothing uses it.**
- <a name="master-server-31"></a>**The screen can stay at "preparing" for ever.**
- <a name="master-server-22"></a>**A changed note about the last update can keep the screen dead.**
- <a name="master-server-56"></a>**After a resume Creality's statistics count a new print.**
- <a name="master-server-55"></a>**Version numbers above 255 are compared wrong.**
- <a name="master-server-72"></a>**A print cannot start at a set time.**
- <a name="master-server-74"></a>**The main program understands only Creality's own tools.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The check for waste drives the head aside also when it cannot pause (master-server-16)</summary>

- **What you see:** When the camera sees waste twice in a row, the printer asks for a pause and then drives the head aside
  once more. It does so too when the pause is refused, which is so only while a print is being prepared.
- **When:** Rare: only with the camera check for waste switched on, and while a print is being prepared.
- **Where:** [`AiDetectModule.c:1097`](../../programs/master_server/Control/AiDetectModule.c#L1097),
  [`Controller.c:1161`](../../programs/master_server/Control/Controller.c#L1161)
- **How to mend it:** Move only after the pause is confirmed (8 lines).
- **In a program of your own:** A move that interrupts a print waits until the print stands.

<!-- text: master-server-16 -->

When the camera check finds waste twice in a row, `AiDetectWaste` asks for a pause and then sends `BOX_MOVE_TO_SAFE_POS`,
which drives the head to its place in Y and X. Both only go out while the state is "printing". `ControllerOnPause` also wants
the preparation to be over, so during it the pause is refused and the move is sent. In a running print the pause is taken,
and `PAUSE` drives the head to the same place anyway.

<!-- end of the text -->

</details>

<details><summary>The preset for ABS is far too cold, but nothing uses it (master-server-43)</summary>

- **What you see:** The main program keeps a preset for ABS with 180 °C for the nozzle and 50 °C for the bed, far too cold
  for ABS. No page of the K2 Plus shows it or heats with it.
- **When:** Never: nothing asks for it.
- **Where:** [`SaveFile.c:2141`](../../programs/master_server/Base/SaveFile/SaveFile.c#L2141)
- **How to mend it:** Correct the two numbers (2 lines).
- **In a program of your own:** Presets come from the data of the filaments.

</details>

<details><summary>The screen can stay at "preparing" for ever (master-server-31)</summary>

- **What you see:** If the printer's configuration cannot be read when a print starts, the preparation ends without a word,
  and the screen stays at preparing.
- **When:** Never seen: the test for pressure advance gave no value, and `printer.cfg` was deleted while Klipper runs.
- **Where:** [`AppModeSdPrint.c:1722`](../../programs/master_server/Control/AppModeSdPrint.c#L1722)
- **How to mend it:** Set the state to failed, with a message (3 lines).
- **In a program of your own:** Every way out of the preparation sets a state.

</details>

<details><summary>A changed note about the last update can keep the screen dead (master-server-22)</summary>

- **What you see:** A note about the last update without the version in it ends the main program at every start. The screen
  and the app get no answers until somebody deletes that file. The printer itself never writes such a note, and a half
  written one does no harm.
- **When:** By hand: somebody changed that file.
- **Where:** [`UpgradeManager.c:1062`](../../programs/master_server/Upgrade/UpgradeManager.c#L1062),
  [`UpgradeManager.c:1004`](../../programs/master_server/Upgrade/UpgradeManager.c#L1004)
- **How to mend it:** Check the file before use (3 lines).
- **In a program of your own:** A broken note is put aside, and the printer starts.

<!-- text: master-server-22 -->

**A damaged update record stops `master-server` at every start (replayed) (an address here is that of `1.1.7.0`)**

**How likely:** only when somebody changes the file by hand. `master-server` writes it always with the version
(`UpgradeManager.c:811`), and a half written file is no JSON and is deleted (`:1112`). **You notice:** the screen and the app
get no answers, after every start.

An `upgrade_info.json` without a text `sysVersion` crashes `master-server` while it starts (`UpgradeManager.c`, `0x115650`).
The file is only deleted after that point, so every start ends the same way until somebody removes it.

<!-- end of the text -->

</details>

<details><summary>After a resume Creality's statistics count a new print (master-server-56)</summary>

- **What you see:** After a resume the print starts anew in Creality's statistics, and the errors it had are dropped from
  them.
- **When:** Always, after a resume; in the statistics only.
- **Where:** [`GcodeCmdResAnl.c:2316`](../../programs/master_server/Control/GcodeCmdResAnl.c#L2316)
- **How to mend it:** Tell a resume from a start (4 lines).

<!-- text: master-server-56 -->

**After a resume the print's error list is empty (seen) (an address here is that of `1.1.7.0`)**

**How likely:** always, after a resume. **You notice:** a report without the error the print had.

`master-server` treats every "printing" report as a new print, also the one after a resume (`DataTracking.c`, `0xe1fcc`). It
then drops the print's errors from its statistics and reports the start a second time. In a log of one printer the final
report of a print with an error lists none.

<!-- end of the text -->

</details>

<details><summary>Version numbers above 255 are compared wrong (master-server-55)</summary>

- **What you see:** Numbers of versions above 255 are compared wrong: 1.300 counts as newer than 2.0.
- **When:** Never seen.
- **Where:** [`SystemCmd.c:880`](../../programs/master_server/SystemCmd/SystemCmd.c#L880)
- **How to mend it:** Compare number by number (8 lines).
- **In a program of your own:** Versions are compared part by part.

<!-- text: master-server-55 -->

**`master-server`: updates and its own files (an address here is that of `1.1.7.0`)**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| A list of board versions starts an update even when no image was found, and the printer stays in the update state until an answer comes | not known. The printer stays in "updating" | `UpgradeManager.c` `0x113c14` | read |
| Version numbers above 255 in one group compare wrong: `1.300` counts as newer than `2.0` | not known. An offer to install an older version | `SystemCmd.c` `0x1a22c8` | read |
| Changing one setting rewrites three files; the end of a print does it twice | always. Nothing | `SaveFile.c` `0x311d0` | seen |
| A save before the first load has ended never returns | not known. The screen gets no answers | `SaveFile.c` `0x2e94c` | read |
| Settings given with `model` are ignored; only `model_str` counts, and an unknown one ends the program | by hand. The setting has no effect | `SaveFile.c` `0x2f844` | read |
| The encrypted `user_data_not_deleted.json` ends with leftover memory: the length is rounded up to 16 bytes, and what lies behind the text is encrypted with it | always. Nothing: a reader stops at the text's end. The same settings give another file each time | `SystemCmd.c` | seen: decrypted from two runs each, the bytes behind the text are zeros on `1.1.7.0` and others on `1.1.8.0` |
| A failed read of the shared memory removes its name for every other program | after a fault. The screen gets no answers | `SystemCmd.c` `0x1a1aa4` | read |
| Lines of the log mix: a line can carry another thread's text or place | always. Lines in the log that make no sense | the logger | seen, in three equal runs and on a printer |

<!-- end of the text -->

</details>

<details><summary>A print cannot start at a set time (master-server-72)</summary>

- **What you see:** A print cannot be started at a set time. The main program has a part for it that does nothing.
- **When:** Always.
- **Where:** [`Appointment.c:47`](../../programs/master_server/Appointment/Appointment.c#L47)
- **How to mend it:** Start the chosen file at the time (60 lines and a page on the screen).
- **In a program of your own:** A print starts at a set time, after the camera has seen an empty bed.

</details>

<details><summary>The main program understands only Creality's own tools (master-server-74)</summary>

- **What you see:** The main program reads what small tools such as ifconfig and ps print, and understands only the form they
  have on Creality's system. With others it does not find the network's mask, or Klipper.
- **When:** By hand: a Linux of your own on the printer.
- **Where:** [`SystemCmd.c:433`](../../programs/master_server/SystemCmd/SystemCmd.c#L433),
  [`AiDetectModule.c:881`](../../programs/master_server/Control/AiDetectModule.c#L881)
- **How to mend it:** Ask the system itself (40 lines).

</details>

</details>

## Told on another page

- [Heat that you switch on by hand never goes off by
  itself](klipper.md#heat-that-you-switch-on-by-hand-never-goes-off-by-itself)
- [A new spool can keep the settings of the old one](box_wrapper.md#a-new-spool-can-keep-the-settings-of-the-old-one)
- [Security: the logs hold your Wi-Fi password, and Creality gets them](app_server.md#log_main-1)
- [Copies of the settings pile up, and an older one can vanish](klipper.md#printer-14)
- [The spool holder still shows a spool that you took off](filament_rack_wrapper.md#rfd0-1)

<!-- end of the issues -->

## For programmers

The source here is in `programs/master_server/` and keeps all of this. An address is the function's in Creality's program.
[The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**`Control/ControllerFsm.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ControllerFsmSetMode` `0x9f600` | The table of modes has no end mark: a mode that is not in it is looked for in the memory behind the table, up to the first value above 2 | read | never in stock: all three modes are in the table |

**`Control/Controller.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| several functions | The length of a path or of an answer is not always checked before it is copied | read | not known: a very long file name or answer |
| command 6002 | A start from the app or the LAN page that is refused gets no answer, and its message is never freed | read | at times: every refused start |
| filament conflict check `0xe82ec` | It waits for klippy's answer without a limit, on the thread that takes all commands: a lost answer blocks the screen, the app and the stop button | read | after a fault |
| start of a print | A file outside the internal gcode folder and the USB stick leaves the name of the print unset | read | by hand |
| start of a print | A file from a USB stick is copied first. The path of that copy has a fixed length, so a very long file name loses its end, `.gcode` too, and the start goes on with the shortened name. What Klipper makes of it was not read | read | by hand: a very long file name |
| `ControllerReadWorkInfo` `0xe94f8` | Without the file about the last print, the way the print was started is written to a wrong place in the print's record and never read | read | after a fault |
| `ControllerOnSystemReset` `0xebc30` | A thread that could not be started is detached all the same, by an identifier that was never set | read | after a fault: no memory for a thread |
| four functions | `ControllerCmdSyncWait`, `ControllerGcodeScript`, `ControllerMethod` and `ControllerResetChangedPassword` are never called. The last would drop the changed root password and restart | read | never in stock |

**`Control/AppModeSdPrint.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| preparation thread `0x943f8` | Most steps are sent without a look at the answer: a failed first `G28 Z`, a failed heating or a failed cleaning is not noticed and the next step follows | read | after a fault |
| preparation thread `0x943f8` | If the printer's configuration file cannot be read, the thread ends without another state, so the screen should stay at "preparing" (the last part is an inference) | read | after a fault |
| preparation thread `0x943f8` | If the strain gauge's plate check (models 1014 and 1015) ends with an error, the thread ends the same way, without another state | read | after a fault |
| preparation thread `0x943f8` | The check of the first layer with the laser hangs on a variable that nothing sets, so it never runs | read | never in stock |
| preparation thread `0x943f8` | A log line prints a whole number as a decimal one (`AppModeSdPrint.c:2005`): the number in the log is wrong | read | at times: a self-test with the heated chamber |
| `0x93b74` | The same with the size of the bed (`AppModeSdPrint.c:1323`): the sizes in the log are wrong, the calculation is right | replayed | always |
| wait for an answer `0x902bc` | No limit: the preparation stands still for as long as an answer of klippy is missing | read | after a fault |

**`Base/ShareState/ShareState.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| power of the chamber's heater `0x3f1ac` | It is stored in the place of the bed's power, so the two overwrite each other and the chamber's own place stays 0. No page shows either; the state is sent to the screen, the app and the LAN page more often than needed | read | always, while the chamber heats |

**`Control/PrintfManager.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| most commands | The length of a command's text is not checked before it is copied | read | not known |
| 15 commands, `M108` and `M206` among them | They go to the queue of an older printer on a serial line, which nothing empties, so klippy never gets them. The list is in [gcode.md](../protocol/master_server/contracts/gcode.md) | read | always, for a client that uses them |
| `SetQuietMode` `0x582e8` | A value other than 0 or 1 sends an empty script to klippy | read | by hand |

**`Control/AppFuncModule.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| list runner `0xdbd08`, every laser and camera job | No limit: a load, an unload or a job stands still for as long as an answer of klippy is missing, and nothing else of this file can start | read | after a fault |
| list runner `0xdbd08` | After an answer with an error the caller hears -1 and then 100, the same as at a good end | read | after a fault: the load's state for the screen ends as "finished"; the error itself comes by another way, klippy's fault line |
| `AiServerRecv` `0xb6654` | When the AI service closes the connection, the loop that waits for the rest of its answer never ends and keeps one CPU busy | read | after a fault: the AI service crashes during a job |
| `AppFuncModuleLaserTest` `0xdb210`, `AppFuncModuleAiDetectTest` `0xdb4a8` | A cancel clears the mark "a job runs" at once. The job itself goes on to its next check, so a second one can start beside it | read | at times: cancel and start again within seconds |
| test threads | A canceled test still sends its last moves and `M104 S0`, `M140 S0`, without waiting for the answers | read | at times: a test canceled by hand |
| `RapidToTargetTemp` `0xbdf50` | A log line prints the measured bed temperature twice, the second time as the target (`AppFuncModule.c:2807`) | read | always |
| `AiFlowImageDetect` `0xc24d0` | The command for the image check is never filled in: the shell gets `--devicepath=%s` as it stands | read | always, in laser test 5 alone |
| `AiFlowDetectTestStep1` `0xbe6b8` | A log line prints the address of a C function where the file's name was meant (`AppFuncModule.c:3082`) | read | never in stock: nothing calls it |
| 20 functions | Never called: older tests of the laser and the camera, and seven questions to the AI service | read | never in stock |

**`Control/CppModule/`: `laserFlowDetector.cpp`, `flow_detector.cpp`, `ai_server.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| all three files | Never called: a second, unfinished flow test in C++. Nothing makes its class, and the nine steps of the laser's part are empty | read | never in stock |
| `FlowDetector::getFlowLineGcodeFromFile` `0x180778` | It waits for klippy's answer while a flag is set that nothing sets, so it would not wait at all | read | never in stock |
| `AiServer::getPointCloud` `0x1363cc` | It says "good" also when the AI service answers with an error or without points; the same call in C does not | read | never in stock |
| `AiServer::recvReply` `0x1358ac` | When the AI service closes the connection, the loop never ends, as in `AppFuncModule.c` | read | never in stock |

**`Control/AppPrint.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `AppPrintUpdateFaultCodes` `0xf6fe0` | The path of the printed file and a second text are compared with themselves. When only one of them changes, the screen, the app and the LAN page hear of it up to 5 s later | read | at times: as a rule something else changes too |
| `CaptureAiModelDetachThread` `0x100334` | When the camera gives no picture, the mark "a picture is being taken" stays: no picture of a layer is taken again until a restart | read | never in stock: nothing starts it |
| `AppPrintRunAiEngineModelDetach` `0xfcce8` | The check for a model that came loose starts no program and reads an empty answer: it always fails | read | never in stock: nothing starts it |
| `AppPrintGetTmpCamModel` `0xf3edc`, `AppPrintCameraTick` `0xf4330` | The camera's file is tested for the key "manufactory", but not for a text in it. Without one the program crashes | read | after a fault: a broken file |
| `AppPrintGetPhotoInterval` `0xfffec` | The log line for a file with more than 1500 layers prints a number that was never given to it | read | at times: a print of that height, log only |
| `AppPrintUpgradeMcuThread` `0xf97a4` | It writes a board's firmware when the file with the versions is missing, and also when the board already has that version | read | after a fault: a board that does not answer |
| eleven functions | The heating time of the bed, the checks for warping, blobs and loose models, the pictures of layers, the settings of the timelapse, the spool holder's command and a second try of the homing are written, but nothing calls them | read | never in stock |
| command 5006 | It sets a value that nothing reads | read | never in stock |

**`Control/FaultCodeFilterManager.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ProcessTriEndMessageForFilter` `0x9da3c` | While an error of its list is shown, a command from the screen, the app or the LAN page waits up to 2 s for the next fault check, on the thread that takes the commands | read | at times: a button pressed while an error is shown |
| six functions, `0x9b3a0` to `0x9b8d8` | The calls that forget a closed code (after a power cycle, a retry, by itself or after an hour) are never called. A closed code comes back only after the operation its rule names, or after a restart | read | always |
| `UpdateFilterFromWebControl` `0x9d580` | Two log lines name the app where the command came from the LAN page | read | always, log only |

**`Control/AiDetectModule.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ProcessFlowPaParams` `0x482f8` | Four tests for OrcaSlicer's lines stand behind tests for the same text and are never reached | read | always, without effect |
| `AiDetectWaste` `0x4cfd0` | The second hit in a row sets the count back to 0, so a third picture with waste in it needs a fourth before the fault is raised again | read | after a fault |

**`Control/GcodeCmdResAnl.c`**

What klippy's answers do to the screen stands under "`master-server`: print control", the fault numbers in [error
keys](../../docs/errors.md).

| Where | What | How sure | How likely |
|---|---|---|---|
| several functions | The length of a name or of an answer is not always checked before it is copied | read | not known: a very long name or answer |
| `WriteGcodeFileInfo` `0x6a3d4` | Sort orders 5 and 6 of the file list compare the file's mode, which only keeps folders and files apart | read | not known: whether the screen asks for them |
| `ComparePlateNumber` `0x6a288` | In the folder of an unpacked 3MF the plates are sorted by the number after the last `_`. The test for a name without `_` comes too late to work, so such a gcode file beside another ends the program | read | by hand: a file put there under another name |
| `KlipperUpdateMesh` `0x7f998` | The reply to a changed bed mesh is logged with the text of another command, "set exclide object result" | read | always: every such reply |
| `0x734a8` to `0x772ec` | An older reading of the CFS is still there beside `multiColor.cpp`. Only code that nothing runs calls it | read | never in stock |
| `0x5fb90` to `0x700a4` | Everything for an older printer on a serial port is still there. Nothing starts the thread that would read from the port. Only the list of gcode files among it (`0x69d98` to `0x6a9c0`) is in use | read | never in stock |
| `GcodeCmdResAnlGetCurrentLayer` `0x8f490` | Never called: the layer comes from klippy | read | never in stock |

**`Control/GcodeManager.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| several functions | The length and the letters of a file name are not always checked before it is used | read | not known: a file name that is very long or unusual |
| `SumFolder` `0xb1b0c` | A 3MF file's entry adds up time and filament of its plates, but takes over nothing about the printer. Whether it fits this printer reads "yes" for every 3MF file; only the plates in it carry the result | read | always |
| `IsListedPath` `0xb408c` | The list it reads is never freed: its whole size is lost each time a file is moved into a folder | read | always: every such file |
| `FindPath` `0xb3f3c` | A file in a folder within a folder is not found. When a new version is moved over it, the list shows it twice until the next start | read | by hand |
| `DropMissing` `0xb48bc` | It asks for the files of a folder as a text, where a list stands. The pictures of files that vanished from a folder while the printer was off stay on the disk | read | at times |
| `DiskScanProgressThread` `0xb345c` | When the progress stands still for 30 s it is called finished, and the counter is freed while the colour match still counts in it | read | not known: a very large file or a slow stick |
| `ComparePlate` `0xb19c0` | The test for a name without `_` comes too late to work, as in `GcodeCmdResAnl.c` | read | never in stock: each plate's name gets one |

**`Control/MultiColorControl.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| whole file | An older colour match beside `colorMatch.cpp`. A change of the CFS still asks for it, and nothing runs it | read | never in stock |
| `MatchFiles` `0xa2318` | A file that names no colours is matched by the first colour of the file before it in the list | read | never in stock |

**`Display/DisplayManager.c`, `App/AppManager.c`, `Web/WebManager.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| several functions | The length of a text in a message is not always checked before it is copied | read | not known: a very long text |
| `WebDispatch` `0x126b94` | The answers to some commands of the LAN page are not known there: Z offset (6043), highest speed (6061), save (6081), quiet mode (6095), loading and unloading (6097, 6099, 6117, 6119), a power-cut print (6501, 6503), the colour match (8501). They are logged and dropped, and the LAN page hears nothing. The list has 6060, the question, in the place of 6061 | read | always |
| `AppDispatch` `0x23da0` | The same for the app: leaving out an object (6105) and the colour match (8501) | read | always |
| `WebSetBedTempsReq` `0x124b3c` | The order to set the zones of the bed builds its gcode and does not send it | read | never in stock: `web-server` sets the bed by another order |
| three functions `0x106e5c`, `0x1bd90`, `0x11e8d4` | If the position of the nozzle cannot be unpacked, that is logged and the missing position is read all the same, which ends the program | read | not known: no case is known that packs it wrong |
| - | Joining a Wi-Fi on the screen writes its name **and its password** as plain text into `/mnt/UDISK/creality/userdata/log/master-server.log`. Look through that log before you hand it to anybody. The settings of Creality's usage service (`/etc/appetc/alchemistp/config.json`) name 200 lines of the same log among what it may send; whether and when it sends them was not looked at | read | always: each time a Wi-Fi password is entered on the screen |
| `UserDisCheckAndHandleFaultCode` `0x109ef8` | Never called. It would clear a fault as soon as the screen sends the order that cures it, and it reads the order before it looks whether there is one | read | never in stock |
| `WebKeepUpgradeReboot` `0x125024` | The LAN page's queue keeps the result of the last update, and nothing ever asks for it | read | never in stock |
| three functions `0x114070`, `0x23bd0`, `0x12688c` | The message with the result of new CFS settings is never freed: a few bytes for each change | read | always: every such change |
| `0x23bd0` | The app gets that result as the LAN page's message. The result has the same number in both, so it is read right | read | always, without effect |

**`Audio/AudioManager.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `AudioOnPlay` `0x26170` | The K2 Plus is in no branch of the choice between a sound file (model 1001) and beeps (models 1014, 1015, 1017): the sound service gets an empty message for every sound | read | always |

**`SysTransfer/SysTransfer.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| one function | The length of a path is not checked before it is copied | read | not known: a very long path |
| `OnUdiskState` `0x1159bc` | Only the first USB stick counts, `udisk_0`; a second one is not looked at | read | at times: two sticks |

**`Control/PrintControl.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `SerialRecvThumbnail` `0xa77e8` | It looks for the mark of a picture in the buffer of the large preview, not in its own: a small preview alone counts as missing | read | never in stock: only for a printer on the serial port |
| `PrintControlFlushRequests` `0xaa25c` | Told to end (SIGTERM and the like) in its first seconds, the program crashes instead of leaving with status 1: the signal handler empties the list of waiting commands before that list is set up. Later it leaves cleanly | tested: 2 and 4 seconds after the start it crashed, after 6 to 25 seconds it left cleanly, but for one start in nine that was still setting up after 12 seconds | never in normal use: the printer ends it with SIGKILL, which it cannot catch |

**`Base/SaveFile/SaveFile.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `SaveFileGetMaterialPrefer` `0x3545c`, `SaveFileGetAutoPidPrefer` `0x35d08` | Asked for single entries, they take memory for every saved entry they compare and keep the last: the rest is lost until a restart | read | not known: whether the screen or the app asks that way |
| `UpdateHistoryRecord` `0x37e40` | A log line prints the filament used as a whole number (`SaveFile.c:3600`): the number in the log is wrong | read | always, log only |

**`ConfigFile/DiskInfo.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `DiskInfoGetUdiskSize` `0x1a5bdc` | A log line names three sizes and is given one (`DiskInfo.c:85`) | read | always, log only |
| `DiskInfoGetSortedFolder` `0x1a61f8` | Sorting by name looks at the first letter only, and the list it sorted stays in memory after each call | read | never in stock: nothing calls it |

**`ConfigFile/CopyFile.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| whole file | Sizes are 32-bit numbers: a file over 2 GB cannot be copied from a USB stick | read | by hand |

**`SystemCmd/SystemCmd.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `SystemCmdKeepNewestJpg` `0x1a8e90` | When there is no picture to remove, the memory for the names is lost | read | never in stock: nothing starts its caller |

**`Control/DataTrackingKeys.cpp`**

| Where | What | How sure | How likely |
|---|---|---|---|
| all records 500 to 583 | A record that lacks a value it needs is not written, and its memory is lost | read | after a fault |

**`Control/DataTrackingPrintLifecycle.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `0xf1814`, `0xf1c6c` | The function that notices that a slot was changed is never called, so record 518 (a change to another channel) is never written, not even for a fault in the middle of a change | read | always |
| end of a print `0xf0548` | The progress in record 520 is raised to 100 % whatever it was | read | at times: a print that klippy calls complete early |
| nozzle temperature `0xeee3c` | Reading klippy's temperatures was never written: the function gives 0 every time and its callers go on to the next source | read | always; the next source has the value |

**`Control/DataTrackingCFS.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| box status `0x44544` | Without a last status from its caller it compares the new status with the one it has just stored. They are the same, so a box that is there when the printer starts gets no record 557 | read | always: at the start with a CFS |
| filament used `0x435f8` | Every spool counts as 1 kg, so the grams in the records are wrong for any other spool | read | at times: with other spools |
| how a spool was recognised `0x43688` | Everything without a chip is called `manual`, also what nobody has entered | read | always |
| loaded slot `0x450c4` | The text about the box is used after its memory was given back | read | at times: loading by hand when no slot counts as loaded |
| drying `0x47570` | The test whether drying has just reached 100 % compares the new value with itself. Another test catches the end, so the record is written | read | always, without effect |

**`Control/DataTrackingFirmware.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| after the restart `0xaf2e0` | Record 553 says `success` for every update that ended in a restart. The version that runs now is not compared with the one that was asked for | read | after a fault: an update that did not take |
| the same | The installed version is read from memory that is no longer in use by then | read | always, without effect as stock is compiled |

**`Control/DataTrackingHeartbeat.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| running time `0x4e370` | A restart is noticed only when the time since the start is shorter than at the last report. If the printer ran longer since the restart than before, the difference is counted and the total comes out too small | read | at times |
| `0x4e904` | What the printer ran between the last report and a restart is not counted | read | always: at each restart |

**`Control/DataTrackingUtils.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| file of the day `0xafcbc` | While the clock stands before 2 January 2025, every record is thrown away with an error in the log | read | at times: at a start without network time |

**`utils/common.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| picture `0x1ad48c` | A camera program that fails is reported as success, so the caller goes on with a picture that does not exist | read | after a fault of the camera |

**Remote methods that do nothing (read) (an address here is that of `1.1.7.0`)**

**How likely:** by hand: a macro that calls one. **You notice:** nothing happens.

`master-server` registers seven methods with Klipper, such as `shutdown_machine` and `reboot_machine`, and handles none of
them (`0x8e320`). A macro that calls one gets no error and no effect.

**`master-server`: print control (an address here is that of `1.1.7.0`)**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| At most one request leaves for Klipper every 100 ms, so 30 preparation steps cost at least 3 s | always. A print starts a few seconds later | `PrintControl.c` `0xa8274` | seen |
| A request cut short by the socket is not finished, and Klipper gets a broken message | not known. A command from the screen without effect | `0x5154c` | replayed |
| Request numbers repeat every 1000 s. A reply can go to the wrong request | not known. An answer on the screen that belongs to something else | `PrintControl.c` `0xa7d04` | read |
| A reply that arrives together with the start of the next one waits until some read ends exactly at a message's end. At 2 MiB everything received so far is dropped without a log line | at times. The screen reacts late, or not | `PrintControl.c` `0xa8488` | read |
| When memory runs out the request is lost and the caller is told it was queued | after a fault. A command from the screen without effect | `PrintControl.c` `0xa7d04` | read |
| An error reply from Klipper gives the screen no result; it goes on waiting | after a fault. The screen goes on waiting | `GcodeCmdResAnl.c` | read |
| The replies to two commands, chamber temperature and the dry box, are not known, so the screen never hears the outcome | always, with these two. The screen does not say how it went | `GcodeCmdResAnl.c` `0x8d848` | read |
| A first `shakehands` reply without a text `state` crashes the program | not known. The screen gets no answers | `0x7b56c` | read |
| The print state is shared between threads without a lock | not known. Nothing known | `Controller.c`, `AppFuncModule.c` | read |
| Cancelling a flow, laser or first-layer test clears the busy flag of whatever job is running, and the next one starts beside it | at times: something else runs at that moment. Two jobs side by side | `AppFuncModule.c` `0xd8748`, `0xd89e0` | read |
| The program ends itself above 150 MB of memory, also during a print. The highest use seen in one night was 42 MB | not known; not seen. The screen gets no answers, also during a print | `memCheck.c` `0x1a80dc` | read |
| Every K2 Plus print is logged as too high: the file's 350 mm are compared with 270 | always. A line in the log | `GcodEmetadata.c` `0xdd5b4` | seen; nothing uses the result |

**`master-server`: status from Klipper (an address here is that of `1.1.7.0`)**

Matters to anyone who changes a Klipper module that `master-server` reads.

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| It subscribes to every object Klipper has, with all fields, and reads about 30 | always. Nothing; it costs processor time | `0x7b668` | seen |
| Names are matched by parts: a status key of `box` with a capital `T` in it counts as a box, and any object with `menu` in its name is left out | by hand: a module or macro with such a name. A box that does not exist, or a macro that is not listed | `boxList.cpp` `0x194dc8`, `0x7b668` | read |
| The belt tension is cut to a whole number (142.6 becomes 142) | always. A whole number | `0x7655c` | read |
| `chamber_heater.target` is ignored when it is a whole number | not known. A chamber temperature that is not shown | `0x7655c` | read |
| The chamber fan's speed and `output_pin fan1` share one field | always. One value for two fans | `0x7655c` | read |
| Positions with more than four values overwrite what follows them in memory | by hand: a changed Klipper. The screen gets no answers | `0x7655c` | read |

**`master-server`: configuration (an address here is that of `1.1.7.0`)**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| `forced_leveling` must be written `true` and `elevated_chamber_temp` must be written `True`. The other spelling reads as off | by hand. The setting has no effect | `ConfigAnl.c` | replayed |
| A `max_temp` that is no number becomes 0, without a message | by hand. The setting has no effect | `ConfigAnl.c` | replayed |
| Heating times above 9999 s are split into two numbers | by hand. A wrong time | `ConfigAnl.c` | replayed |
| Its own reader of `printer.cfg` accepts only `key: value` in the file and only `key = value` in the saved block at its end. Klipper accepts both everywhere | by hand: an edited `printer.cfg`. A value that Klipper knows and the screen does not | `printer_config_loader.cpp` `0x13b018` | replayed |
| The same reader keeps comments after a value as part of the value | by hand: a comment behind a value. The same | `0x13bd68` | replayed |
| It reports success for a file without `[extruder]` | by hand. Nothing | `0x139438` | replayed |

**`master-server`: G-code files and the first-layer check (an address here is that of `1.1.7.0`)**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| A slicer name behind the 2047th character of a line is not found, and the file is treated as unknown | at times: a very long line in the file. Wrong or missing details about the file | `GcodeParser.c` `0xfdb28` | replayed |
| Without a "generated by" line the last line of the file decides which slicer made it | at times, with files of other slicers. The same | `0xfdb28` | replayed |
| Files of unknown slicers are read with Creality's rules for the preview image | always, with such files. A missing preview picture | `0xfdc2c` | replayed |
| `G10`, `G11` and `G17` count as moves; `g1`, an indented `G1` and values separated by tabs do not | at times, with files not made by Creality's slicer. A first-layer check that looks at the wrong places | `gcode_point.c` `0x29698`, `0x29464` | replayed |
| A first layer with fewer than 20 points is skipped, and the second one is checked in its place | at times: a very small first layer. The second layer is checked | `gcode_point.c` | replayed |
| The first point is left out, and one point of leftover memory is added | always. Nothing known | `gcode_point.c` `0x2a6e8` | replayed |
| Moving the model past the lower limit is not noticed; only the upper side is checked | at times. No warning | `gcode_point.c` `0x2a4d8` | replayed |
| Copying a file that is larger than the free space starts anyway | at times. A copy that breaks off | `CopyFile.c` `0x1a00d0` | read |
| The file is read four times at each print start | always. A print starts a little later | `GcodEmetadata.c` | seen |

**`master-server`: CFS and materials (an address here is that of `1.1.7.0`)**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| An empty tool command, or a pressure advance that is no number, ends the program | not known. The screen gets no answers | `tn_data_parser.cpp`; `1.1.8.0` `0x14ab68`, `0x14f8e4` | replayed; whether a file can bring one there is not known |
| `tn_data.json` is read while Klipper's CFS module may be writing it, and the flow setting then runs without the slots' data | not known. A flow setting that does not fit the slots | `tn_data_parser.cpp` | read |
| Without a U disk the walk over the G-code files stops at the first one that is not in the local folder | at times. A file that is not in the list | `colorMatch.cpp` `0x187448` | read |
| The colour distance differs from CIEDE2000 in three places: the hue of grey, the wrap near 180 degrees, and single precision | always. At most another slot than you would pick | `0xfe130` | read |
| Every spool counts as 1000 g in the statistics | always. A wrong weight in the statistics, with a spool of another size | `DataTracking` | read |
| The status of all boxes is copied, changed and written back without a lock over the whole step, so a change made in between is lost | not known. A change that is gone again | `DataTrackingCFS.c` `0x43458` | read |

**`master-server`: faults and detectors (an address here is that of `1.1.7.0`)**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| A rule that hides a fault message never expires. A fault shown once stays hidden until the next boot; in one log code 2001 showed once and was hidden 99 times | always. A fault that comes back is not shown again until the next start | `FaultCodeFilterManager.c` | seen |
| Checking any fault forgets what the user did before (heating, homing, start, resume), which other rules need | after a fault. A message that is shown or hidden wrongly | `0x98c40` | read |
| Some codes are renamed before they are shown, but the rules are looked up by the old number, so the rules written for the new ones do not apply | after a fault. The same | `0x9a400` | read |
| If a result of the pasta detection gets lost, the detection stays off for the rest of the print | at times; seen once. No more warnings about spaghetti in this print | `PastaDetectV2.c`; `1.1.8.0` `0x51054` | read; 52 requests got 51 results in one log |
| The empty-print detection adds up the extruder's way in a number that can overflow on a long print | not known. A wrong warning, or none | `EmptyPrintDetect.c` `0xa9030` | read |

**Names that are part of the interface**

`/materail_box_shm`, `/materail_box_sem` and `/tmp/ai_clent_uds` are misspelt, and other programs use them that way. A
replacement has to keep them. `display-server` sends `BOX_SET_FACTORY_MODE`, a command that Klipper in `1.1.7.0` does not
have (`notes/issues/box_wrapper.md`).

**If you write a replacement**

- A screen that uses Moonraker's documented interface needs none of `master-server`'s queues and shared memory, and works
  with other printers.
- Do the preparation of a print in one Klipper macro. The program outside then has no 30 replies to wait for.
- Give each file one owner. `master-server` and Klipper's filament rack module both write `remain_material_data.json`
  (`notes/issues/filament_rack_wrapper.md`).
- Put the rule for updates in one place. Today they come by six routes (cloud, at night, local network, USB stick, an
  unfinished update at boot, single boards), each with its own switch or none.
- Never write firmware as an answer to a fault. Report it and ask.

</details>
