# The CFS Pro: known issues

This is how the program inside the CFS Pro behaves, the box that dries four spools and feeds them. What the
printer does with it stands on [CFS](box_wrapper.md).

**Worth knowing first:**

<!-- first: cfs6-1 cfs6-5 cfs6-4 cfs6-2 -->
1. [The dryer can heat while box and screen say off](#the-dryer-can-heat-while-box-and-screen-say-off). Close that window
   with its cross when the drying has stopped. If you pressed OK, start and stop the drying once: that ends it.
2. [The sign for hot goes out while it is still 85 °C inside](#the-sign-for-hot-goes-out-while-it-is-still-85-c-inside). Look
   at the degrees on the box's own display, they go on being shown, and reach in when they are low.
3. [Putting a spool in ends the drying](#cfs6-4). Start the drying again after you put a spool in.
4. [Filament left in the hub makes the next load fail](#filament-left-in-the-hub-makes-the-next-load-fail). Look at the first
   layers after each change. If nothing comes out, or at [FO0528](../../docs/errors.md#528), pull the old strand out of its
   slot.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).
<!-- end of the words -->

<!-- issues: cfs6 -->

## Dangerous

Somebody or the printer can come to harm.

### The dryer can heat while box and screen say off

- **What you see:** OK in the window "Drying settings", for a drying that has already stopped, starts the heater again for
  the time that was left: one minute if it had ended by itself, hours if it was stopped early. Box and screen say "off" all
  the while, the big fan of the case stops. The limits for heat still work.
- **When:** Rare: the window "Drying settings" stays open on the screen when the drying stops, and OK is pressed.
- **What to do:** Close that window with its cross when the drying has stopped. If you pressed OK, start and stop the drying
  once: that ends it.

<details><summary>For programmers: cfs6-1, display-server-34</summary>

- **Where:** [`api_heat.c:172`](../../firmware/cfs_pro/src/app/api_heat.c#L172),
  [`box_wrapper.py:5104`](../../klipper/modules/box_wrapper.py#L5104),
  [`ui_Screen_ManualDrySetting.c:1693`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ManualDrySetting.c#L1693)
- **How to mend it:** Refuse a change while the chamber is off (2 lines).
- **In a program of your own:** A heater runs only in a state that is called heating and is shown as that.

<!-- text: cfs6-1 -->

`dry_set` leaves the mode as it is for a change (mode 3) and sets the state to "heat up". `dry_control` looks at the state,
the display and the big fan at the mode. After a run that came to its end one minute is left, after one that was stopped the
rest of its time. The outlet's limit of 95 °C, the stop at 120 °C, the fan's and the sensors' checks and the check for mains
power work in this state too. Klipper hands mode 3 on without looking whether the chamber runs.

Tried on a PC with the box's own program and a simple model of the chamber: a drying at 85 °C is stopped after 40 minutes and
cools down to 40 °C. Twenty minutes later the change comes. Five minutes after it the display shows 85 °C again, the heater
goes on working, the box answers "off", and the sign for hot stays dark.

<!-- end of the text -->

**The settings of a drying that has ended can still be changed** (display-server-34)

- **What you see:** The window "Drying settings" of a running drying stays open when the drying is stopped in the app or on
  the box, or ends. Its OK still works then, and the box heats the chamber while it counts as off: after a stop for all the
  time that was left, after the end for a minute.
- **When:** Rare: only a CFS Pro, when the drying is stopped elsewhere, or ends, while this window is open.
- **Where:**
  [`ui_Screen_ManualDrySetting.c:1693`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ManualDrySetting.c#L1693),
  [`api_heat.c:172`](../../firmware/cfs_pro/src/app/api_heat.c#L172)
- **How to mend it:** Close the window at the end, and send nothing for a chamber that is off (4 lines).

<!-- text: display-server-34 -->

Tried on Creality's screen program with a made-up CFS Pro: the window stays open over the page when the box reports that the
drying is off. OK then sends the order for a change (mode 3) with the temperature of the window and no minutes. What the box
does with it is the trial above.

<!-- end of the text -->

</details>

### The sign for hot goes out while it is still 85 °C inside

- **What you see:** The sign for hot on the display of the CFS Pro goes out the moment the drying stops, at any temperature.
  The display can still say 85 °C then.
- **When:** Always, after drying.
- **What to do:** Look at the degrees on the box's own display, they go on being shown, and reach in when they are low.

<details><summary>For programmers: cfs6-5</summary>

- **Where:** [`api_heat.c:98`](../../firmware/cfs_pro/src/app/api_heat.c#L98)
- **How to mend it:** Show the sign by the temperature, not by the mode (3 lines).
- **In a program of your own:** A warning of heat follows the temperature.

<!-- text: cfs6-5 -->

Tried on a PC with the box's own program for drying and a simple model of the chamber that cools slowly. How fast a real
chamber cools was not measured.

| After the stop | The display shows | The sign for hot |
|---|---|---|
| at once | 85 °C | goes from red to dark |
| 5 minutes | 69 °C | dark |
| 10 minutes | 56 °C | dark |

<!-- end of the text -->

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### Filament left in the hub makes the next load fail

- **What you see:** When filament of another slot still stands in the box's hub, the CFS Pro refuses the load. Klipper does
  not know this answer and prints on without filament. After about 40 seconds the printer notices it and pauses
  ([FO0528](../../docs/errors.md#528)), but only once in a print, and not at the first load after switching on.
- **When:** After a fault: a strand that broke or was not pulled back all the way.
- **What to do:** Look at the first layers after each change. If nothing comes out, or at [FO0528](../../docs/errors.md#528),
  pull the old strand out of its slot.

<details><summary>For programmers: cfs6-2</summary>

- **Where:** [`api_motor.c:256`](../../firmware/cfs_pro/src/motor/api_motor.c#L256)
- **How to mend it:** Answer with the number for "hub not free", which the printer knows (1 line).
- **In a program of your own:** The printer knows every answer of the box, and stops at one that it does not know.

<!-- text: cfs6-2 -->

`slot_check` answers `07`. Klipper's side was played: stage 0 answered with `07` twice, no message, no pause, the print goes
on ([in the list of box_wrapper](box_wrapper.md)). The box's side was read. Klipper's table holds `14` for "hub not free".

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="cfs6-3"></a>**The dryer shows more degrees than it measures.** If filament that needs 70 °C and more stays damp,
  dry it longer than the table says, or use another dryer.
- <a name="cfs6-8"></a>**A factory order can make tags unreadable.** Do not send orders of your own to the box that you do
  not know.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The dryer shows more degrees than it measures (cfs6-3)</summary>

- **What you see:** Above 35 °C the CFS Pro adds a fifth of the difference to what its sensor measures, and above 70 °C the
  display adds more. The screen can show 80 °C when the sensor measures 70 °C. Which of the two is nearer to the heat of the
  filament was not measured.
- **When:** Always, while it dries above 35 °C.
- **Where:** [`api_heat.c:619`](../../firmware/cfs_pro/src/app/api_heat.c#L619),
  [`api_heat.c:526`](../../firmware/cfs_pro/src/app/api_heat.c#L526)
- **How to mend it:** Show what is measured, and write the correction down where it is known (5 lines).
- **In a program of your own:** The screen shows what the sensor measures; a correction is named beside it.

<!-- text: cfs6-3 -->

Above 35.0 °C a fifth of what lies above is added to the reading, and the heater is regulated by the sum. Above 70 °C the
shown value goes half of the rest towards the target, then a degree at a time. The box's own program, run on a PC with a
drying at 85 °C:

| The sensor measures | 40 °C | 50 °C | 60 °C | 70 °C | 75 °C |
|---|---|---|---|---|---|
| The heater is regulated by | 41 °C | 53 °C | 65 °C | 77 °C | 83 °C |
| The display shows | 41 °C | 53 °C | 65 °C | 80 °C | 85 °C |

<!-- end of the text -->

</details>

<details><summary>A factory order can make tags unreadable (cfs6-8)</summary>

- **What you see:** An order that the printer never sends changes a stored key. Tags of spools are not read any more after
  it.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A stored key is changed only by an order that is checked.

</details>

</details>

## Annoying, but the print goes on

- <a name="cfs6-4"></a>**Putting a spool in ends the drying.** Start the drying again after you put a spool in.
- <a name="cfs6-7"></a>**Four spools can take longer than the box allows.** Wait until the box stands still. If a slot shows
  no filament, take the spool out and put it in again.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Putting a spool in ends the drying (cfs6-4)</summary>

- **What you see:** When you put a spool into a slot, the CFS Pro ends the drying of that side and does not take it up again.
  The screen says "Filament inserted. Drying stopped.", but only for the side whose drying page was open last.
- **When:** Always. A slot sensor that flickers does the same.
- **Where:** [`api_preload.c:129`](../../firmware/cfs_pro/src/app/api_preload.c#L129)
- **How to mend it:** Pause the drying while the strand is drawn in, then go on (10 lines).
- **In a program of your own:** Drying goes on by itself after an interruption.

</details>

<details><summary>Four spools can take longer than the box allows (cfs6-7)</summary>

- **What you see:** After switching on, the box draws all spools in and reads their tags. The CFS Pro gives itself three
  minutes for all of them together. After that the printer is told that it failed, although the box goes on.
- **When:** At times, with four spools.
- **Where:** [`comm.c:116`](../../firmware/cfs_pro/src/app/comm.c#L116)
- **How to mend it:** Give each spool its own three minutes, as the CFS does (2 lines).
- **In a program of your own:** A long work reports what is done, slot by slot.

</details>

</details>

## Harmless

- <a name="cfs6-9"></a>**The dryer says done although it has not taken the order.**
- <a name="cfs6-10"></a>**The factory's board test passes a sensor it never tests.**
- <a name="cfs6-11"></a>**A long test of the factory shows 00000 rounds.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The dryer says done although it has not taken the order (cfs6-9)</summary>

- **What you see:** When eight orders for the dryer come at once, the last ones are dropped and still answered with "done".
  An order to draw in no slot at all gets no answer.
- **When:** Never with this printer.
- **Where:** [`comm.c:240`](../../firmware/cfs_pro/src/app/comm.c#L240)
- **How to mend it:** Answer with what the queue said (2 lines).

<!-- text: cfs6-9 -->

The result of putting the order into the queue is not looked at. Command `0D` with action 2 and no slot returns without an
answer. A command that the box does not know gets no answer either, among them `1A` and `1B`, which Klipper has in its table
and never sends (`0x08005acc` in `cfs6_222`).

<!-- end of the text -->

</details>

<details><summary>The factory's board test passes a sensor it never tests (cfs6-10)</summary>

- **What you see:** The board test of the factory always reports the third sensor for temperature and humidity as good.
- **When:** Always, in the factory's board test.
- **Where:** [`api_test.c:125`](../../firmware/cfs_pro/src/app/api_test.c#L125)
- **How to mend it:** Test it, or leave it out of the answer (2 lines).

<!-- text: cfs6-10 -->

In the image: `0x08009974`. Only the sensors 0 and 1 are tested, and every part starts as good.

<!-- end of the text -->

</details>

<details><summary>A long test of the factory shows 00000 rounds (cfs6-11)</summary>

- **What you see:** A test page of the display shows a count of exactly 100000 as 00000.
- **When:** By hand: in a test of the factory with 100000 rounds.
- **Where:** [`lcd.c:497`](../../firmware/cfs_pro/src/screen/lcd.c#L497)
- **How to mend it:** Limit the number to 99999 (1 line).

<!-- text: cfs6-11 -->

In the image: `0x08012a1c`. The number is limited only above 100000, and the page has five digits.

<!-- end of the text -->

</details>

</details>

## Told on another page

- [A slot can stay empty, or full, on the screen after a change of spools](cfs_firmware.md#cfs0-13)

<!-- end of the issues -->

---

Read in `cfs6_100_G31-cfs6_236_000`, where nothing else is said. Its commands are in the
[CFS protocol](../../docs/cfs/protocol.md#result-codes-of-the-cfs-pro), its source is [`firmware/cfs_pro/`](../../firmware/cfs_pro/).
