# CFS: known issues

This is how Creality's printer behaves with the CFS, the filament box.

**Six things are worth knowing before your next print with several colours:**

<!-- first: box_wrapper-17 box_wrapper-92 box_wrapper-49 box_wrapper-7 box_wrapper-1 box_wrapper-2 -->
1. [A new spool can keep the settings of the old one](#a-new-spool-can-keep-the-settings-of-the-old-one). Set kind and colour
   on the screen each time a spool has no tag. During a print put in only the same filament.
2. [A change of filament can get stuck after a long hot time](#a-change-of-filament-can-get-stuck-after-a-long-hot-time).
   Print PLA with the lid and the door open, and not together with ASA or ABS. Plan few changes. That should lower the risk,
   no more. If it happens: see [FO2845](../../docs/errors.md#2845).
3. [A message while the nozzle heats can lock the printer, Stop
   too](#a-message-while-the-nozzle-heats-can-lock-the-printer-stop-too). Free the spool before you press Retry or Stop or
   load a slot. If nothing moves for five minutes after it, switch the printer off and on.
4. [After a cancelled print the next one starts in the old
   colour](#after-a-cancelled-print-the-next-one-starts-in-the-old-colour). Press OK on the printer's screen before the next
   print. If the message is gone: `BOX_ERROR_CLEAR` in Fluidd's console, or switch the printer off and on.
5. [A box that loses its connection can spoil the print without a
   word](#a-box-that-loses-its-connection-can-spoil-the-print-without-a-word). Do not press Resume. Switch the printer off,
   check the box's cable, switch it on, and continue the print when the screen shows the spools
   ([FS2831](../../docs/errors.md#2831)).
6. [Retry does nothing after a clog](#retry-does-nothing-after-a-clog). Clear the clog ([FO2845](../../docs/errors.md#2845))
   and press Retry once. If nothing moves, type `BOX_TNN_RETRY_PROCESS` into [the console](#words-on-this-page). If that
   fails too, switch off and on.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: box_wrapper -->

## Dangerous

Somebody or the printer can come to harm.

### Retry at the end of a print leaves the nozzle at full heat

- **What you see:** At the end of a print the box cannot cut the filament or pull it back, and you press Retry or Resume. The
  printer then heats the nozzle again for a print that is over, and shows the print as finished. The nozzle stays at the heat
  of the print, 250 °C for PETG, for days if nobody looks.
- **When:** After a fault: [TC2841](../../docs/errors.md#2841), [TC2856](../../docs/errors.md#2856),
  [FR2849](../../docs/errors.md#2849), [FR2851](../../docs/errors.md#2851), [TR2863](../../docs/errors.md#2863) or
  [FR2865](../../docs/errors.md#2865) comes when the part is done, and you press Retry or Resume.
- **What to do:** Cure the cause, then press OK and Stop, not Retry: Stop puts the filament away and switches the heat off.
  After a Retry set the nozzle to 0 °C yourself.

<details><summary>For programmers: box_wrapper-82</summary>

- **Where:** [`box_wrapper.py:4225`](../../klipper/modules/box_wrapper.py#L4225), `gcode_macro.cfg:887` in Creality's image,
  [`AppModeSdPrint.c:2122`](../../programs/master_server/Control/AppModeSdPrint.c#L2122)
- **How to mend it:** Do not resume a print whose file is at its end, switch the heaters off instead (3 lines).
- **In a program of your own:** When a print is over, all heat goes off, whatever goes wrong while the filament is put away.

<!-- text: box_wrapper-82 -->
`END_PRINT` lets the box cut and pull back, and the pause that comes with the error notes the print's temperature. `END_PRINT`
itself runs on and switches all heaters off. Retry does the unload again and then orders `RESUME` for every print that is
paused. `RESUME` heats to the noted temperature, pushes 82 mm and starts the file again, which has nothing left: the print is
"complete", and nothing after that switches a heater off. Creality's main program does it at the end only when the print never
got to Klipper.

**Tried on a PC** with Creality's `box_wrapper` and macros, a print at 250 °C:

| What fails at the end | You press | Nozzle five minutes later |
|---|---|---|
| nothing | - | off |
| the unload, FR2865 | Retry | 250 °C, "complete" |
| the unload, FR2865 | OK, Resume | 250 °C, "complete" |
| the cut, TC2841 | Retry | 250 °C, "complete" |
| the unload, FR2865 | OK, Stop | off, filament back in the box, "cancelled" |

Bed and chamber stay off in all of them.
<!-- end of the text -->

</details>

### An unanswered message of the CFS can leave the nozzle hot

- **What you see:** You do not answer a message of the CFS: you touch the screen beside it, which only hides it, or you stop
  the print in the app. If you then load or unload filament, or press Retry after the Stop, the printer heats the nozzle and
  leaves it at 220 to 310 °C, for days if nobody looks. Nothing is loaded.
- **When:** After a fault: a load, an unload or a change of filament failed or the spool stuck, and nobody pressed OK on the
  printer's screen. Also when the cut fails during a Stop, and you press Retry.
- **What to do:** Press OK on the printer's screen before you load, after a Stop never Retry. No message left:
  `BOX_ERROR_CLEAR` in Fluidd's console. Nozzle hot: set it to 0 °C.

<details><summary>For programmers: box_wrapper-84, box_wrapper-25, box_wrapper-90, box_wrapper-87, box_wrapper-89, web-server-34</summary>

- **Where:** [`box_wrapper.py:3633`](../../klipper/modules/box_wrapper.py#L3633),
  [`box_wrapper.py:4225`](../../klipper/modules/box_wrapper.py#L4225), `box.cfg:81` in Creality's image,
  [`ui_Screen_Widgets.c:2809`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L2809)
- **How to mend it:** Add `SET_COOL_TEMP` to the last steps in box.cfg, as the spool holder has it (2 lines). After a Retry
  without a paused print switch the nozzle off (2 lines).
- **In a program of your own:** A message goes with the print it belongs to. Whatever heats the nozzle without a print
  switches it off again when it is done.

<!-- text: box_wrapper-84 -->
A failed step of the box is kept in `box_save.error` until OK or Retry, and `CANCEL_PRINT` does not clear it. The window with OK
and Retry stays too: a Stop does not take it away, and a touch beside it only hides it, except on the page of the print. A red dot
at the edge of the screen is all that is left of it.

**The message can also go without the error:** the app or a page in the network can clear the message alone
([`WebManager.c:588`](../../programs/master_server/Web/WebManager.c#L588),
[`AppManager.c:739`](../../programs/master_server/App/AppManager.c#L739)), and a later message takes its place. Then nothing is left
to press OK on. Read in the code. The order behind that OK is `BOX_ERROR_CLEAR`, and Fluidd's console takes it.

**Retry** does the kept step to its end, which heats the nozzle. After that `Tnn_retry_process` orders `RESUME` when the print is
paused, and nothing at all when there is none. Its function for that case, `set_cool_temp`, switches the nozzle off when no print
runs, but it is called only when the Retry has failed.

**Load and Unload** send one step after the other. While an old error stands, each step only notes itself for a Retry, except
the cut: `BOX_CUT_MATERIAL` does not look at the error. It heats, waits and cuts. The step that cools the nozzle at the end is
one of those that are only noted.

**OK** (`BOX_ERROR_CLEAR`) clears the error. A load after it runs to its end and leaves the nozzle off.

**The spool holder does not have this trap:** the last step of its load and of its unload ends with `SET_COOL_TEMP`, whatever
happened before. The same line at the end of `BOX_LOAD_MATERIAL_END` and `BOX_QUIT_MATERIAL_END` in `box.cfg` cures the load and the
unload from the CFS. Tried on a PC as well: the nozzle is off afterwards, in a pause it is at 140 °C, and an ordinary load works as
before. It cures neither the Retry after a Stop nor [a load that OK breaks
off](master_server.md#ok-on-a-message-while-filament-loads-leaves-the-nozzle-hot), because then the last step is never sent.

**Tried on a PC** with Creality's `box_wrapper` and macros. **Load once more, the message of the first try not answered:**

| Where | What had failed | Nozzle ten minutes later |
|---|---|---|
| nothing prints | a load, FR2836 | 250 °C, nothing loaded |
| nothing prints | the unload before a load, FR2865 | 250 °C, nothing loaded |
| nothing prints | a load, FR2836, answered with OK | off, loaded |
| the print is paused | a change of filament, FR2836 or TC2841 | 250 °C instead of 140 °C, nothing loaded |

**After a Stop,** a print in PETG at 250 °C with a change to PLA:

| What fails | The message comes | Nozzle five minutes after Retry |
|---|---|---|
| load, FR2836 | in the print, then you press Stop | 220 °C |
| cut, TC2841 | in the print, then you press Stop | 220 °C |
| unload, FR2849, TR2863 or FR2865 | in the print, then you press Stop | 220 °C |
| flush, FO2845 | in the print, then you press Stop | 220 °C |
| the spool sticks, FB2847 | in the print, then you press Stop | 250 °C |
| cut, TC2841 | during the Stop | 250 °C |
| unload, FR2865 | during the Stop | off |

Load instead of Retry, after FR2836, TC2841, FR2849, FR2865, FO2845 and FB2847: 250 °C five minutes later, and nothing loaded.
Unload, after TC2841 and FR2865: the same. OK and then Load, after FR2836 and TC2841: loaded, and the nozzle off. Bed and chamber
stay off in all of them.
<!-- end of the text -->

**Load and Unload heat the nozzle while an old message is open** (box_wrapper-25)

- **What you see:** As long as a message of the CFS is not answered with OK, Load and Unload on the screen heat the nozzle,
  move the cutter and do nothing else. No message says why, and the nozzle stays hot.
- **When:** After a fault, until somebody presses OK on the message on the printer's screen or switches the printer off and
  on.
- **Where:** [`box_wrapper.py:3633`](../../klipper/modules/box_wrapper.py#L3633),
  [`box_wrapper.py:3651`](../../klipper/modules/box_wrapper.py#L3651)
- **How to mend it:** Add `SET_COOL_TEMP` to the last steps in box.cfg (2 lines), and say that a message waits for OK.
- **In a program of your own:** Load and Unload always work or say why not.

<!-- text: box_wrapper-25 -->

`BOX_RETRUDE_MATERIAL`, `BOX_EXTRUDE_MATERIAL`, `EXTRUDER_EXTRUDE` and the flush of a change run only while no error stands (lines
3651, 3661, 3676, 3713). Otherwise they put themselves on a list that Retry plays later. The failed change's error still stands
after a cancel, because `box_end` does not clear it. `BOX_CUT_MATERIAL` (line 3633) runs all the same, with its heat. Tried on a
PC, see above.

<!-- end of the text -->

**A message at the start of a filament change leaves the nozzle hot** (box_wrapper-90)

- **What you see:** [FB2846](../../docs/errors.md#2846), [FB2847](../../docs/errors.md#2847) or
  [FS2831](../../docs/errors.md#2831) comes in the first seconds of a change of filament. The print pauses, but the change
  runs on, loads and heats. In the pause the nozzle stays at the heat of the flush, 270 °C with PLA and PETG, more with other
  kinds, for as long as nobody answers.
- **When:** After a fault: the spool sticks, or the box is silent for some seconds, as a change begins. Prints with many
  changes meet it more often.
- **Where:** [`box_wrapper.py:2598`](../../klipper/modules/box_wrapper.py#L2598),
  [`box_wrapper.py:1065`](../../klipper/modules/box_wrapper.py#L1065)
- **How to mend it:** Order 140 °C when a change ends in a paused print (2 lines).
- **In a program of your own:** A pause is cool, whatever was running when it came.

<!-- text: box_wrapper-90 -->
Inside the command for a change `print_stats` still says "printing", although `PAUSE` has already run. So nothing takes the
later steps for those of a paused print. The 140 °C of the message are overwritten by the change's own orders for heat, the flush
stops at the error that is on record, and `set_cool_temp` does nothing but write "unknown action" while the state is "printing".

**Tried on a PC** with Creality's own module and macros, a change from PETG to PLA, FB2847 at three moments before Klipper sets the
box idle: message and pause each time, then slot B out, slot D in, the first 90 mm of the flush, and from then on a paused print
at 270 °C. When Klipper asked the box only after that order, there was no message and the change went through: the box forgets a
stuck spool when it is set idle. FB2847 in the flush itself left the nozzle at 140 °C, as it should. OK did not cool it.

FS2831 did the same when the silence had begun 6 to 11 s before the change and ended within its first seconds: the change came to
its end, and the pause stood at the new filament's 220 °C. With a box that fell silent right behind the cut the change stopped, and
the nozzle went to 140 °C. With one that fell silent for good right after it had pulled the old filament out, the message came after
10 s, the load failed, and the pause stood at 250 °C. From the load on, a silent box left the nozzle at 140 °C.
<!-- end of the text -->

**An old Retry breaks into the next print** (box_wrapper-87)

- **What you see:** A message of the CFS from a stopped print is still on the screen, or only hidden, while the next print
  runs. If somebody then presses Retry on it, the old step runs in the middle of the new print: the box can load the old
  slot, and the print goes on in that filament and at its temperature.
- **When:** After a fault, and rare: nobody answered the message of a failed change before the next print began.
- **Where:** [`box_wrapper.py:4183`](../../klipper/modules/box_wrapper.py#L4183),
  [`AppModeSdPrint.c:2028`](../../programs/master_server/Control/AppModeSdPrint.c#L2028)
- **How to mend it:** Clear the box's error when a print is stopped (1 line).
- **In a program of your own:** A message goes with the print it belongs to, so nothing old can be pressed in the next one.

<!-- text: box_wrapper-87 -->
At the start of a print Creality's main program forgets the numbers of the last one's messages, but not the message that is
shown. `Tnn_retry_process` does the step that is on record, whatever prints at the moment.

**Tried on a PC**, a print in PETG that was stopped at a failed change to PLA (TC2841), then a new print in PETG from slot B: Retry
in the middle of it unloaded slot B, loaded slot D and flushed. The new print went on in the PLA of slot D at 220 °C. After FB2847
in the stopped print Retry loaded nothing. OK at the same moment changed nothing in the new print.
<!-- end of the text -->

**After an old Retry the printer can overlook a tangled spool** (box_wrapper-89)

- **What you see:** You stop a print after [FB2846](../../docs/errors.md#2846) or [FB2847](../../docs/errors.md#2847), and
  later somebody presses Retry on that message. From then on [FB2847](../../docs/errors.md#2847) does not come any more, in
  any print, when a spool is tangled. Only [FO0528](../../docs/errors.md#528) is left. It pauses after about 40 seconds of
  printing in the air, and only once in a print.
- **When:** After a fault: Retry after a Stop. It lasts until the printer is switched off and on, or until a Retry in a
  paused print has worked.
- **Where:** [`box_wrapper.py:4208`](../../klipper/modules/box_wrapper.py#L4208),
  [`box_wrapper.py:4224`](../../klipper/modules/box_wrapper.py#L4224),
  [`box_wrapper.py:1838`](../../klipper/modules/box_wrapper.py#L1838)
- **How to mend it:** Take the mark back after every Retry, not only when a print is paused (1 line).
- **In a program of your own:** A watch is on whenever a print runs. No button can leave it switched off.

<!-- text: box_wrapper-89 -->
Before `Tnn_retry_process` answers FB2846 or FB2847 it sets a mark, `resume_flag`: while the print is resumed, FB2847 shall not
come again. It takes the mark back after its own RESUME, and that it orders only for a paused print. After a Stop there is none,
so the mark stays, and at the next tangled spool the module writes "wait resume end" into its log and does nothing.

**Tried on a PC** with Creality's own module and macros: FB2847, Stop, the spool freed, Retry, OK, then a new print from slot B in
which the spool sticks again. In ten minutes no message and no pause. The same with OK in the place of Retry: FB2847 and a pause
at once. After FB2846, Stop and Retry it was the same as after FB2847. FB2846 itself still came. Retry in a paused print took the
mark back, and FB2847 came again. The program that pauses with FO0528 did not run in this trial.
<!-- end of the text -->

**A CFS message closed from afar is not always closed for the box** (web-server-34)

- **What you see:** When a message of the CFS is closed in Creality Print or in the app, it leaves the printer's screen as
  well, but the box can keep its error. Every load after it then only heats the nozzle and leaves it hot, and no message is
  left to press OK on.
- **When:** Not known: the printer has two orders for this, and only one clears the box. Which one the OK of Creality Print
  or of the app sends was not seen.
- **Where:** [`CommondProc.cpp:1657`](../../programs/web_server/DataManager/CommondProc.cpp#L1657),
  [`setmethod.cpp:860`](../../programs/app_server/Method/setmethod.cpp#L860)
- **How to mend it:** Clear the box's error together with each message of the CFS, in both programs (4 lines).
- **In a program of your own:** One message, one answer: wherever you close it, it is closed for the screen, the app and the
  box.

<!-- text: web-server-34 -->
Both programs know two orders. `cleanErr` clears the message. From a page in the network it clears nothing else; from the app it
also clears the box's error when the number is 2831 to 2850, but not for 2851, 2863, 2864 and 2865. `errorHandling` with the value 1
clears both, whatever the number. What Creality Print and the app send is not in the printer's programs. **Tried on a PC** with
Creality's own web server and both orders; the program for the app was read.
<!-- end of the text -->

</details>

## These can cost you a print

They happen without any fault.

### A new spool can keep the settings of the old one

- **What you see:** Without a tag a new spool always takes over kind, colour and temperatures of the one before. During a
  print or a pause that happens even with a tag. The next change heats for the wrong material.
- **When:** Always, when another kind goes into a slot that had an entry.
- **What to do:** Set kind and colour on the screen each time a spool has no tag. During a print put in only the same
  filament.

<details><summary>For programmers: box_wrapper-17, master-server-10</summary>

- **Where:** [`box_wrapper.py:1629`](../../klipper/modules/box_wrapper.py#L1629),
  [`box_wrapper.py:1601`](../../klipper/modules/box_wrapper.py#L1601)
- **How to mend it:** Read the tag after the print or at the next change, and ask when it differs (12 lines).
- **In a program of your own:** A new spool is a new spool: read its tag at once, and ask when it does not fit the print.

**A new spool without a tag takes over the settings of the old one** (master-server-10)

- **What you see:** A new spool without a tag takes over the material, colour and temperatures of the spool that was in the
  slot before, without a question.
- **When:** Always with spools without a tag, when the slot was set by hand once.
- **Where:** [`slot.cpp:30`](../../programs/master_server/Control/MultiColor/slot.cpp#L30),
  [`slot.cpp:37`](../../programs/master_server/Control/MultiColor/slot.cpp#L37)
- **How to mend it:** Mark the slot as unknown when a spool is taken out (3 lines).
- **In a program of your own:** An unknown spool is shown as unknown until somebody says what it is.

</details>

### A change of filament can get stuck after a long hot time

- **What you see:** On one printer a change got stuck more often when the nozzle had been hot for a quarter of an hour or
  longer: [FO2845](../../docs/errors.md#2845), no filament comes out. The printer changes at once all the same, and looks
  only after the flush whether anything moved. Likely cause, not proven: PLA goes soft above the nozzle.
- **When:** At times: on one printer 6 of 32 changes with a nozzle hot for 15 minutes and more, none of 42 before that.
  Mostly from PLA to PETG, and in a warm chamber.
- **What to do:** Print PLA with the lid and the door open, and not together with ASA or ABS. Plan few changes. That should
  lower the risk, no more. If it happens: see [FO2845](../../docs/errors.md#2845).

<details><summary>For programmers: box_wrapper-92, box_wrapper-19, box_wrapper-20</summary>

- **Where:** [`box_wrapper.py:3917`](../../klipper/modules/box_wrapper.py#L3917),
  [`box_wrapper.py:2604`](../../klipper/modules/box_wrapper.py#L2604)
- **How to mend it:** Let the head cool before a change with PLA when it has been hot for long, and judge after the first
  push (15 lines).
- **In a program of your own:** The printer knows how long the head has been hot and lets it cool before a change with PLA.
  After the first push it already sees whether filament moves.

<!-- text: box_wrapper-92 -->
**Counted in the logs of one printer** that prints PLA and PETG: 77 flushes, and nine of them got stuck. Three of the nine met the plug
of the clog before them. The other 74:

| Change | Nozzle hot for less than 15 minutes | 15 minutes and more |
|---|---|---|
| PLA to PETG | 0 of 17 stuck | 5 of 19 stuck |
| PETG to PLA | 0 of 18 | 1 of 13 |
| the same material again | 0 of 7 | none |
| all | 0 of 42 | 6 of 32 |

"Hot" counts from the last moment at which the nozzle was below 150 °C, so the short times are nearly all first changes after the start
of a print. A warm chamber goes the same way: with a nozzle hot for long, 5 of 15 got stuck in a chamber of 36 °C and
more, and 1 of 17 in a cooler one.

PLA that goes soft above the nozzle in that time would explain it. That is a guess. The heat
of the change itself (box_wrapper-19) is no explanation by itself: it is the same after a short time, and there nothing got stuck.

`Tn_action` asks neither how long the nozzle was hot nor how warm the chamber is. The flush pushes its whole length and holds it against
the wheel only then: less than 10 mm moved is `key845`.
<!-- end of the text -->

**PLA beside PETG or ASA gets far too hot in every change** (box_wrapper-19)

- **What you see:** In such a change PLA stands in the nozzle at 250 to 270 °C for half a minute to a minute, far above its
  limit. By itself that did not block the nozzle: with a nozzle hot for a short time none of 17 such changes got stuck, on
  one printer. Whether it adds to a clog is not proven.
- **When:** Always, with a change between a cool material and a hot one.
- **Where:** [`box_wrapper.py:3158`](../../klipper/modules/box_wrapper.py#L3158)
- **How to mend it:** Push the old piece out at its own temperature first, then heat (10 lines).
- **In a program of your own:** Each step of a change has the temperature of what is in the nozzle at that moment.

<!-- text: box_wrapper-19 -->

**A cooler-to-hotter swap heats the old material before it can leave (medium)**

**How likely:** always, with such a swap. **You notice:** in most cases nothing. Sometimes `key845`, "nozzle blocked",
right after a change from PLA to PETG or ASA.

The blade sits below the extruder's gears, so after the cut a piece of the old material stays between blade and nozzle
until the new one pushes it out. `box_extrude_material` heats to the higher of the two print temperatures **before** it
loads (`get_flush_temp`, the wait at line 3158). From PLA (220, maximum 240 in stock's database) to PETG the piece stands at 250 while the new strand
comes up, to ASA at 260. In a printer's log it stood there for about 24 s. Then the first push moved nothing, the wheel read
0 in all five portions, and the change ended with `key845`. Two changes before it in the same print had gone well. The count under
box_wrapper-92 shows the same heat 17 times without a clog, each time with a nozzle that had been hot for less than 15 minutes.

<!-- end of the text -->

**PLA gets too hot in a change from PETG** (box_wrapper-20)

- **What you see:** From PETG to PLA the new PLA stands at 270 °C, 30 degrees above its limit, for about a minute. On one
  printer 1 of 31 such changes got stuck; that this heat was the cause is not proven.
- **When:** Always, with a change from a hot material to a cooler one.
- **Where:** [`box_wrapper.py:3851`](../../klipper/modules/box_wrapper.py#L3851)
- **How to mend it:** Stay at the lower of the two limits once the new filament has arrived (5 lines).
- **In a program of your own:** A table of pairs with a proven temperature for each, never above the new filament's limit.

<!-- text: box_wrapper-20 -->

**A hotter-to-cooler swap holds the incoming material at the outgoing one's maximum (medium)**

**How likely:** always, with such a swap. **You notice:** the new material stands about a minute at the old one's
temperature. A clog followed once; whether this was the cause is not proven.

When the outgoing material's print temperature is at least the incoming one's, `material_change_flush` gives the
flush the higher of the two database `maxTemp` values (`get_flush_max_temp`). `check_flush_temp_and_extrude` waits
for it minus 5 at segment 0 and holds it until segment `max_temp_flush_times` (`[box]` default 3), then restores the
higher print temperature (`box_wrapper.decode.g4.md`, the lines logging `set target max temp` and `restore target
temp`). The load before it waits for the higher print temperature when the file's `multicolor_method` is 0. From
Creality Hyper PETG (250/270) to a PLA (220/240), the incoming PLA so stands at 270, 30 above its own maximum, for
about 60 s with three blow-and-wipe dwells of about 7 s, after a load at 250. Seen in two such swaps on one
printer. The print later stopped on an extruder error at the next PLA -> PETG cut, with PLA clogging the nozzle.
Whether the stand caused the clog is not proven: the log cannot show where the PLA sat. The module here keeps stock's
rule.

What a proper rule needs to know: why stock waits after every flush segment; how much of the
old material the extruder can push out before the new one arrives; and which pairs cannot be cleared at the new
material's maximum at all.

<!-- end of the text -->

</details>

### Refill accepts only exactly the same filament

- **What you see:** Refill takes over only a spool with the same entry of the list and exactly the same colour. Black PETG of
  another brand does not count, nor does a black that is a shade lighter. The print stops.
- **When:** Always, when the second spool is of another brand or was given another shade.
- **What to do:** Give both slots the same filament and colour on the screen. After a stop: fill the slot that
  [FR2839](../../docs/errors.md#2839) names and press Retry.

<details><summary>For programmers: box_wrapper-15</summary>

- **Where:** [`box_wrapper.py:1416`](../../klipper/modules/box_wrapper.py#L1416),
  [`box_wrapper.py:688`](../../klipper/modules/box_wrapper.py#L688)
- **How to mend it:** Compare kind, temperature range and colour distance, with a switch for it (15 lines).
- **In a program of your own:** "Go on with any black PETG": the user chooses how alike the next spool has to be, by slot or
  by rule.

</details>

### Refill overlooks a full spool

- **What you see:** The print stops although there is filament. Example: A, B and C are set to the same black. A is empty,
  but its entry is still there. When C runs out, the full B is not taken.
- **When:** At times: three or more slots with the same filament, and the first of them is empty but still has its entry.
- **What to do:** Clear the entry of an empty slot on the screen. After a stop: put filament into the slot that
  [FR2839](../../docs/errors.md#2839) names and press Retry.

<details><summary>For programmers: box_wrapper-16</summary>

- **Where:** [`box_wrapper.py:1443`](../../klipper/modules/box_wrapper.py#L1443),
  [`box_wrapper.py:3296`](../../klipper/modules/box_wrapper.py#L3296)
- **How to mend it:** Go round the whole group once (3 lines).
- **In a program of your own:** One list of candidates in the order the user sees, tried to its end.

<!-- text: box_wrapper-16 -->

**`update_Tnn_map` only tries the group's first slot (low)**

**How likely:** by hand: a slot that has the name of a material but no spool in it. **You notice:** the printer tries the
slot that ran out again, although another one holds the same material.

3867 reads `same_tnn_list[0]` on every pass, so `is_material_available` is asked about the same
slot `len` times and no other slot of the group is tried (S
`BoxAction.update_Tnn_map/first_empty_later_loaded`: T1A asked three times, T1B and T2A loaded
and never asked, no remap). **When:** the callers are `box_retrude_material_filament_err_part`
3331 and `is_use_ending_material_flush` 3899, both after a slot ran out. When the slot is still empty,
both take it out of its group first (vender `'none'`, then `update_same_material_list`), so `[0]` is
the first slot that is left. The box's report that a spool was taken out sets `'none'` as well
(`update_state_process`), so that slot is only empty when it was given a name without a spool. Then the
`vtnn` stays on the slot that ran out, and the next T-command for it loads that one.

<!-- end of the text -->

</details>

### The first load after switching on can push into a cool nozzle

- **What you see:** A load on the screen before the first print does not wait for the temperature. A hotter material is
  pushed into a nozzle that is still too cool for it: it clicks, grinds or clogs.
- **When:** At times: a hotter material follows a cooler one, and nothing was printed since the printer was switched on.
- **What to do:** Heat the nozzle to the new filament's temperature by hand before that load.

<details><summary>For programmers: box_wrapper-21</summary>

- **Where:** [`box_wrapper.py:3155`](../../klipper/modules/box_wrapper.py#L3155),
  [`box_wrapper.py:3371`](../../klipper/modules/box_wrapper.py#L3371)
- **How to mend it:** Wait whenever the target is more than 5 degrees away (3 lines).
- **In a program of your own:** No filament moves before the nozzle has the temperature for it, whatever the file is like.

<!-- text: box_wrapper-21 -->

**Some files load and cut without waiting for the temperature (medium)**

**How likely:** at times: files that do the change with `M8200` lines, and a load from the screen before the first print
after power-on. **You notice:** clicking or a clog when a hotter material follows a cooler one.

`box_extrude_material` waits for the flush temperature only when the file's `multicolor_method` is 0 (lines
3155-3158), or when the nozzle is too cold to extrude at all. A file with the value 1 gets no wait, and its cut, `CR_BOX_CUT`, heats nothing either
(`break_move_to_cut`, line 3371). The new material is then pushed into a nozzle that still has the old one's heat until the flush warms it.
The same happens as long as no file has been read since Klipper's start, because there is no value to ask. The file itself may set the
temperature with its own `M104` or `M109`.

A file without the line `; multicolor_method = ` counts as 0 (`metadata.py:1209-1210`). OrcaSlicer writes no such line.

<!-- end of the text -->

</details>

### ASA+ and a few others print at 220 °C after a change

- **What you see:** A few filaments have no temperature in the printer's list. After a change they print at 220 °C, and ASA
  or ABS grinds or clogs at that temperature.
- **When:** At times: seven eSUN entries of one list from the cloud, ASA+ among them.
- **What to do:** Choose the plain entry of the material for the slot, for example Generic ASA instead of ASA+.

<details><summary>For programmers: box_wrapper-9</summary>

- **Where:** [`box_wrapper.py:2365`](../../klipper/modules/box_wrapper.py#L2365)
- **How to mend it:** Take the middle of the entry's lowest and highest temperature, and say so (4 lines).
- **In a program of your own:** No silent fallback: ask for the temperature when it is not known.

<!-- text: box_wrapper-9 -->

**A material without a print temperature is printed at 220 °C (medium)**

**How likely:** at times: only with a material that the printer's own list has without a temperature. **You notice:** after a change
in the middle of a print the new filament goes on at 220 °C, 30 °C under the least that eSUN's `ASA+` needs: it grinds, clogs, or
stops with a motor error. **What helps:** choose the generic entry for that slot, `Generic ASA` for `ASA+`.

`get_material_target_temp` looks for `nozzle_temperature` alone (lines 2356-2366). Where an entry has none it logs `get material
target temp fail` and returns `Tn_extrude_temp`, although the same entry names a lowest and a highest temperature. The flush to
such a material uses the highest and is hot enough, then the target falls to 220. Cutting and pulling it back runs at 220 too.

Every material file in 1.1.7.0, 1.1.8.0 and 1.1.8.2 is complete. The printer works with a copy of its own,
`/mnt/UDISK/creality/userdata/box/material_database.json`, which Creality's cloud can replace. One such copy, in the form of an
answer of that cloud, had 101 materials and seven without a temperature, all eSUN: `PLA-CF`, `PETG`, `PETG+HS`, `PETG-Basic`,
`PET-Basic`, `ABS+` and `ASA+`.

**When:** each change to such a material. The first change of a print hides it when the file sets the temperature itself afterwards.

<!-- end of the text -->

</details>

### The nozzle goes cold during a change, and the print hangs

- **What you see:** For some materials the printer's list has no highest temperature. In a change between two of them the
  nozzle goes cold, nothing goes on, and no message says why.
- **When:** At times: for example Generic PLA-HT-GF, ABS-GF or PC-CF, when the cloud has replaced the list.
- **What to do:** Choose the plain entry of the material on the screen, for example Generic PLA, for both slots.

<details><summary>For programmers: box_wrapper-8</summary>

- **Where:** [`box_wrapper.py:2391`](../../klipper/modules/box_wrapper.py#L2391)
- **How to mend it:** Take the print temperature when the highest one is 0 (2 lines).
- **In a program of your own:** Check the list when it is loaded; an entry with a gap is completed or refused.

<!-- text: box_wrapper-8 -->

**A change between two materials without a highest temperature never ends (high)**

**How likely:** at times: only with materials that the printer's own list has with a highest temperature of 0. **You notice:** at a change
between two spools of the same such material, or to one that prints no hotter, the nozzle goes cold over the chute and the print
stands still for ever, without a message. **What helps:** choose the generic entry of the plain material for both slots.

`get_material_target_max_temp` returns the list's 0 as if it were a temperature (lines 2369, 2391), and `get_flush_max_temp` takes the
higher of the two materials' values (2437, 2440), so 0 when both have none. `check_flush_temp_and_extrude` then waits for the nozzle
at that value less 5, at -5 °C (1089, 1093). Klipper accepts the target, because the extruder's `min_temp` is -30, and
`quickly_wait_heating` (2325) has no time limit.

Stock's own module was run on such a change in the simulated printer: it stood there with the target -5 and pushed nothing.
Stock's list of 1.1.8.0 has no such entry. The copy named under box_wrapper-9 had five: Generic `PLA-HT-GF`, `ABS-GF`, `PET-GF15`,
`PC-CF` and `ABS-FR`.

**When:** each change for which neither the old nor the new material has a highest temperature and the new one prints no hotter.

<!-- end of the text -->

</details>

### Files of other slicers can spoil a print with the CFS

- **What you see:** Some files write a filament change in another way than the printer's own profiles do. Then the printer
  can stop with an error in the middle of the print, load before the nozzle is hot, or leave a blob or a gap after the
  change.
- **When:** Not known which slicers write such files. Creality Print and OrcaSlicer with the profile of the K2 Plus do not.
- **What to do:** Slice with Creality Print or OrcaSlicer, with the profile of the K2 Plus.

<details><summary>For programmers: box_wrapper-11, box_wrapper-23</summary>

- **Where:** [`box_wrapper.py:5088`](../../klipper/modules/box_wrapper.py#L5088)
- **How to mend it:** Refuse the line with a message (3 lines).
- **In a program of your own:** A wrong line in a file pauses the print at most.

<!-- text: box_wrapper-11 -->

**`M8200 F` without a preceding `L` shuts klippy down (medium)**

**How likely:** not known: it depends on the slicer. **You notice:** Klipper shuts down during the print.

`box.cfg:193-196` sends `CR_BOX_FLUSH TNN={tnn}` with the macro variable `None` at start and
`""` after each flush, and 5842 `Tnn_map[vtnn]` raises `KeyError` (S
`MultiColorMeterialBoxWrapper.cmd_CR_BOX_FLUSH/tnn_None`, `/tnn_empty`). **When:** a print
file whose `M8200` sequence has an `F` with no `L` since the last `F`; whether a slicer emits one
needs a test on a printer.

<!-- end of the text -->

**The filament leaves the nozzle after a change with absolute extrusion** (box_wrapper-23)

- **What you see:** With absolute extrusion the file's next line pulls back all that the box has just flushed, 160 mm and
  more. The filament is then out of the nozzle, and the print goes on with nothing.
- **When:** At times: files with `M82` that change with `M8200` lines and do not set the extruder to zero after them.
  OrcaSlicer and Creality Print write `M83`.
- **Where:** [`box_wrapper.py:5094`](../../klipper/modules/box_wrapper.py#L5094)
- **How to mend it:** Save and restore the file's extruder position around each step (2 lines).
- **In a program of your own:** What a module extrudes never counts in the file's position.

<!-- text: box_wrapper-23 -->

**With absolute extrusion (`M82`) the file's next line undoes the box's last push**

A change by `T` is safe: `Tn_action` and the retries end with `G92 E0`, the `CR_BOX_*` commands do not. A file that sets `G92 E0`
itself after the change is safe too.

The box moves the extruder in relative mode, with `G91` before and `G90` after it. In klippy both count into one position (`gcode_move.py:311-317`),
so with `M82` the file's next `E` value is still measured from where the file was before: what the box pushed is pulled back, and
what it pulled is pushed. Played with Creality's module and `gcode_move.py`: after a push of 160 mm the file's next line, meant as
0.5 mm, moves -159.5 mm; with `M83` it moves 0.5 mm. `SAVE_GCODE_STATE` and `RESTORE_GCODE_STATE` around the command keep the count.

<!-- end of the text -->

</details>

### The head can hit a curled edge during a change

- **What you see:** In a filament change the head crosses the print only half a millimetre above it. It can hit an edge that
  has curled up.
- **When:** At times: prints with overhangs that curl, or with a part that has come loose.
- **What to do:** Choose settings against curled edges: more cooling, supports, slower overhangs.

<details><summary>For programmers: box_wrapper-22</summary>

- **Where:** [`box_wrapper.py:2127`](../../klipper/modules/box_wrapper.py#L2127)
- **How to mend it:** Make the lift a setting and take 2 mm (2 lines).
- **In a program of your own:** Lift by what the print needs, and leave over the shortest way to the edge.

</details>

### Resume during a refill stops the refill half way

- **What you see:** When a spool has ended, the print stands in a pause while the box loads the next one by itself. If you
  press Resume in that moment, message [FR2839](../../docs/errors.md#2839) comes for the empty slot, the refill stops half
  way, and the nozzle stays at the heat of the flush, 270 °C with PLA and PETG, more with other kinds.
- **When:** At times: you press Resume while the box loads the next spool. During the flush after it, it does no harm.
- **What to do:** Wait, the print goes on by itself after a minute or two. If it has happened: OK, Resume, and then once more
  Pause and Resume, so that the box feeds.

<details><summary>For programmers: box_wrapper-14</summary>

- **Where:** [`box_wrapper.py:1467`](../../klipper/modules/box_wrapper.py#L1467)
- **How to mend it:** Hold Klipper's command lock for the whole refill (4 lines).
- **In a program of your own:** A refill is a normal step of the print, and the screen shows that it runs.

<!-- text: box_wrapper-14 -->

**Auto-refill runs a full tool change from a reactor callback (medium)**

**How likely:** always, with every automatic refill. **You notice:** nothing, as long as no command and no RESUME comes in
between.

On the board the runout G-code of `[filament_switch_sensor filament_sensor]` is
`BOX_CHECK_MATERIAL_REFILL`, with `pause_on_runout: true` (`printer.cfg:165-174`). The runout
handler pauses the print, then runs that script with `run_script` inside a `try` that logs any
exception (stock `filament_switch_sensor.py:44-62`). After a FILAMENT_ERR with auto-refill on,
`check_material_refill` queues `material_auto_refill` as a separate reactor callback (1776), and
that callback runs the replacement slot's T-command with `run_script_from_command` (1755; S
`BoxAction.material_auto_refill/next_later_slot`, `/wrap_to_first`): a full tool change, with its
moves, cut, flush and Z lift, outside the G-code mutex. Other G-code (the console, the screen, a
`RESUME`) can interleave with it. An exception from it is not caught by the runout handler's
`try`: it ends the callback, logged by Creality's reactor (`reactor.py:166-172`), with the tool
change stopped wherever it raised. When `power_loss_same_material_process` queued it
(4576-4577), that caller waits on the callback's completion, which a raise never completes
(`reactor.py:31-44`, `51-55`), so its T-command never returns. The runout
script ends in `M400`, which yields while its `G0 E30` runs (`toolhead.py:586-593`), so the tool
change can start before the runout script has finished.

**When:** every auto-refill. A FILAMENT_ERR reply with `auto_refill` on while printing or
paused sets `is_use_ending_material` and `box_filament_err` (`send_data` 2147, 2153), and the runout of
the toolhead sensor then runs `BOX_CHECK_MATERIAL_REFILL`. A slot of the same material and colour
must report loaded.

Played with Creality's compiled module, Klipper's own dispatcher and a box that is made up (B ends, C is loaded):

| RESUME comes | What follows |
|---|---|
| never | 75 s after the pause the print goes on with C |
| while the box loads C | `BOX_ERROR_RESUME_PROCESS` finds the slot of before and an empty head: `key839` for B, the resume is dropped. The refill loads C, flushes 90 of 160 mm and stops at 270 °C. The print stays paused |
| while the extruder flushes C | the 82 mm of the RESUME come in the middle of the flush, then both end and the print goes on |

After the second case Retry asks for B again and pulls C out. OK and then RESUME go on with C, but the box stays in its idle mode; another
PAUSE and RESUME put it back into its print mode for C.

<!-- end of the text -->

</details>

### A slot without a proper colour stops the print

- **What you see:** When a slot's colour is stored as the word "None" or "Unknown", the printer stops with an error during
  the filament change.
- **When:** Not known: which tags and programs write these words was not seen.
- **What to do:** Set the slot's colour on the screen before you print.

<details><summary>For programmers: box_wrapper-12</summary>

- **Where:** [`box_wrapper.py:3816`](../../klipper/modules/box_wrapper.py#L3816)
- **How to mend it:** Read a colour in one function that knows "no colour" (4 lines).
- **In a program of your own:** A colour is a value or absent, never a word.

<!-- text: box_wrapper-12 -->

**Colour strings `'None'` and `'Unknown'` raise out of the tool change (medium)**

**How likely:** not known. **You notice:** Klipper shuts down during the tool change.

The flush chain skips only `'-1'`, `'none'`, `'unknown'` and `None`; `'None'` and `'Unknown'`
reach `int(.., 16)` and raise `ValueError` out of the tool change (S
`MultiColorMeterialBoxWrapper.get_flush_len/remain_colour_None_string`,
`/remain_colour_upper_unknown`).

**When:** the saved colour (`remain_material.color`) or the target slot's `color_value`
holding either string. The saved colour is written by `material_change_flush` 4514 (the box
slot's raw `color_value`) and by the rack's `cmd_filament_rack_flush` py 455 (`rfid[17:24]` from
its RFID read, or `FILAMENT_RACK_MODIFY COLOR_VALUE=` stored raw;
`filament_rack_wrapper.decode.md`); the box slots' writer is `process_msg`, from
the box's RFID reply. Which strings
the RFID tags and `master-server` carry needs a test on a printer.

<!-- end of the text -->

</details>

### The printer hangs when a spool ends at the wrong moment

- **What you see:** A spool ends at the very moment when the printer gives the box an order. The printer hangs, takes no more
  commands, and the print is lost.
- **When:** Only with automatic refill off, for example with Resume after a pause in which the spool ran out.
- **What to do:** Switch on automatic refill. If the printer hangs, switch it off and on.

<details><summary>For programmers: box_wrapper-10</summary>

- **Where:** [`box_wrapper.py:1818`](../../klipper/modules/box_wrapper.py#L1818)
- **How to mend it:** Run the emptying after the command, not inside it (3 lines).
- **In a program of your own:** Answers of a box become events in a line; no answer starts a movement by itself.

<!-- text: box_wrapper-10 -->

**A FILAMENT_ERR reply runs `BOX_EXTRUSION_ALL_MATERIALS` through `run_script`, which can hang G-code (high)**

**How likely:** after a fault: a box has to answer a command with a filament error. How often it does is not known.
**You notice:** the printer takes no more commands. The print stands, and only a restart of Klipper helps.

On a FILAMENT_ERR reply to any request, with `Tn_action_flag` clear, `box_save.last_cmd` set and
not (`auto_refill` with the print printing or paused), `send_data` 2163 calls
`gcode.run_script('BOX_EXTRUSION_ALL_MATERIALS')` (S `BoxAction.send_data/filament_err_standby`,
`/filament_err_heartbeat`). `run_script` takes `gcode.mutex` (stock `gcode.py:422-425`). A
G-code command runs with that mutex held (`gcode.py:688-689`), and `ReactorMutex.__enter__`
parks any second locker for good, its holder included (`reactor.py:80-91`). So when `send_data`
runs inside a G-code command, or inside `heart_process`'s `with gcode_mutex` around
`communication_auto_dry`, the greenlet waits on itself and G-code processing stops for good.
From the heartbeat's own GET_BOX_STATE (no mutex held) it waits for the mutex, then extrudes
from a background reply.

**When:** the flag's writers are `BoxAction.__init__` (`False`), the `T0`..`T15` closure
(`True` at 4221, `False` at 4228), `CR_BOX_PRE_OPT` (`True`, 5757) and `CR_BOX_END_OPT`
(`False`, 5853). It is on only inside a `T<n>` (4221-4228) and from `CR_BOX_PRE_OPT` until the
print's first `T<n>` or `CR_BOX_END_OPT`. Every G-code handler below runs under the G-code mutex
and reaches `send_data` with the flag as found, so `False` outside a print and after the print's
first `T<n>` (the S names in the table are `MultiColorMeterialBoxWrapper.<..>` in `box_wrapper.drive.g5.txt`).
A FILAMENT_ERR reply to any of their requests, with `last_cmd` set and not (`auto_refill` with
the print printing or paused), hangs G-code. The webhooks (`filament_conflict_check`,
`box_filament_state_get`) and the timers (`stats`, `heart_process` -> `get_connect_state`) do not
start under the mutex: there `run_script` waits for it instead. For the auto-dry path: a CFS-Pro
box, not printing, answering an auto-dry request with FILAMENT_ERR. Which requests the box
answers with FILAMENT_ERR needs a test on a printer.

| Command | Chain to `send_data` | S |
|---------|----------------------|---|
| `T1A`..`T4D` | `Tn_action` -> `get_box_mode_and_wait`, `box_retrude_material`, `box_extrude_material`, `cut_material`, `material_change_flush` | `generate_Tnn_func.function/Tnn_runs`, `Tn_action/change` |
| `BOX_TNN_RETRY_PROCESS` | `Tnn_retry_process` -> `Tn_action` or the retries -> `communication_set_box_mode`, `box_retrude_material`, `box_extrude_material` | `cmd_Tnn_retry_process/plain`, `Tnn_retry_process/cut_err`, `retrude_err_retry_process/last_set` |
| `BOX_ERROR_CLEAR` | `error_clear` -> `communication_set_box_mode` | `error_clear/retrude_addr` |
| `BOX_ERROR_RESUME_PROCESS` | `error_resume_process` -> `box_retrude_material`, `box_extrude_material`, `material_change_flush` | `error_resume_process/success` |
| `BOX_END` | `box_end` -> `is_use_ending_material_flush`, `box_retrude_material` | `box_end/no_filament`, `/ending_material` |
| `BOX_MATERIAL_CHANGE_FLUSH`, `CR_BOX_FLUSH` | `material_change_flush` -> `material_flush` -> `Tn_Extrude` -> `communication_measuring_wheel` | `material_change_flush/to_hotter`, `cmd_CR_BOX_FLUSH/plain` |
| `BOX_MATERIAL_FLUSH`, `BOX_TN_EXTRUDE` | `material_flush` / `Tn_Extrude` -> `communication_measuring_wheel` | `cmd_material_flush/defaults`, `cmd_Tn_Extrude/plain` |
| `BOX_RETRUDE_MATERIAL`, `CR_BOX_RETRUDE` | `box_retrude_material` (or `break_box_extruder_retrude`) -> `communication_retrude_process`, `_set_box_mode`, `_get_filament_sensor_state` | `cmd_box_retrude_material/plain`, `cmd_CR_BOX_RETRUDE/full`, `/length_loaded` |
| `BOX_EXTRUDE_MATERIAL`, `CR_BOX_EXTRUDE` | `box_extrude_material` -> `communication_extrude_process`, `_set_box_mode`, `_tighten_up_enable` | `cmd_box_extrude_material/tnn_known`, `cmd_CR_BOX_EXTRUDE/plain` |
| `BOX_SET_CURRENT_BOX_IDLE_MODE` | `communication_set_box_mode` | `cmd_BOX_SET_CURRENT_BOX_IDLE_MODE/last_set` |
| `BOX_SET_DRY_MODE`, `BOX_GET_DRY_MODE` | `communication_get_filament_sensor_state`, `_set_dry_mode`, `_get_dry_mode` | `cmd_BOX_SET_DRY_MODE/mode1`, `cmd_BOX_GET_DRY_MODE/defaults` |
| `BOX_FIRST_POWER_ON_PRELOAD` | `communication_get_filament_sensor_state`, `_set_pre_loading`, `_get_rfid`, `_get_remain_len` | `cmd_first_power_on_preload/boxes_1_and_3` |
| `BOX_SEND_DATA` | `send_data` directly | `cmd_send_data/defaults` |
| `BOX_COMMUNICATION_TEST` | `communication_test` | `cmd_communication_test/plain` |
| `BOX_GET_VERSION_SN`, `BOX_GET_HARDWARE_STATUS`, `BOX_RETRUDE_PROCESS`, `BOX_CTRL_CONNECTION_MOTOR_ACTION`, `BOX_SET_BOX_MODE`, `BOX_GET_REMAIN_LEN`, `BOX_GET_BOX_STATE`, `BOX_MEASURING_WHEEL` (`CLEAN`/`GET`), `BOX_CREATE_CONNECT` (not printing), `BOX_EXTRUDE_PROCESS`, `BOX_EXTRUDE_2_PROCESS`, `BOX_GET_FILAMENT_SENSOR_STATE`, `BOX_GET_BUFFER_STATE`, `BOX_GET_RFID`, `BOX_GET_BOX_MODE`, `BOX_SET_PRE_LOADING`, `BOX_TIGHTEN_UP_ENABLE` | the one `communication_*` named after the command | each handler's `/plain` (or `/clean`, `/standby`, `/version_0`, `/material`, `/run`, `/enable`) |
| `BOX_RETRUDE_MATERIAL_WITH_TNN` | `communication_set_box_mode`, `_retrude_process`, `_ctrl_connection_motor_action`; `Tn_Extrude` | `cmd_retrude_material_with_tnn/tnn_known` |
| `BOX_START_PRINT`, `BOX_END_PRINT` | `communication_set_pre_loading`, `_tighten_up_enable` (connected boxes) | `cmd_box_start_print/box_1_preloading`, `cmd_box_end_print/box_1_preloading` |
| `BOX_MODE_WAIT` | `get_box_mode_and_wait` -> `communication_get_box_state` | `cmd_box_mode_wait/plain` |
| `BOX_CHECK_MATERIAL_REFILL` | `check_material_refill` -> `communication_set_box_mode`; the queued `material_auto_refill` | `cmd_check_material_refill/plain` |
| `BOX_EXTRUSION_ALL_MATERIALS` | `extrusion_all_materials` -> `communication_set_box_mode` | `cmd_extrusion_all_materials/plain` |

With the flag on: `T0`..`T15` between 4221 and 4228, and `CR_BOX_PRE_OPT` (set at 5757 before
its ending-material flush, which reaches `communication_get_filament_sensor_state` and
`communication_set_box_mode`). No `send_data` chain: the `BOX_*` commands that only modify or
show state, the toolhead-only commands (`BOX_MOVE_TO_SAFE_POS`, `BOX_GO_TO_EXTRUDE_POS`,
`BOX_NOZZLE_CLEAN`, `BOX_MOVE_TO_CUT`, `BOX_CUT_MATERIAL`, the hall commands, `BOX_BLOW`), the
flush calculators, `BOX_POWER_LOSS_RESTORE`, `BOX_TEST_MAKE_ERROR`, the dry and heartbeat
switches, `CR_BOX_CUT`, `CR_BOX_WASTE`, `CR_BOX_PRE_OPT_EXTRA`, `CR_BOX_END_OPT` and
`CR_BOX_END_OPT_EXTRA` (full list: `box_wrapper.decode.g5.md`).

<!-- end of the text -->

</details>

### The CFS replaces the temperature that your file asks for

- **What you see:** Whenever a file calls a filament of the CFS, the nozzle is set to the temperature in the printer's own
  list, even when the filament is loaded already. A file that set its temperature before that prints with the wrong one, for
  example with 250 instead of 245 °C.
- **When:** Always, with files that do not set the temperature again after that. OrcaSlicer up to 2.5.2 writes such files
  when only slot 1 is used. OrcaSlicer 2.5.3 and Creality Print do not.
- **What to do:** Use OrcaSlicer 2.5.3 or newer. With an older one look at the nozzle's target when the first layer begins,
  and set it by hand if it is wrong.

<details><summary>For programmers: box_wrapper-77</summary>

- **Where:** [`box_wrapper.py:3861`](../../klipper/modules/box_wrapper.py#L3861),
  [`box_wrapper.py:3936`](../../klipper/modules/box_wrapper.py#L3936)
- **How to mend it:** Put the temperature of the file back after the load (3 lines).
- **In a program of your own:** The file's temperature counts. The printer's list is asked only when the file says nothing.

<!-- text: box_wrapper-77 -->
`T0` to `T15` end with the temperature of `material_database.json` as the nozzle's target: after a load in
`material_change_flush`, and before it when the slot is loaded already. **Tried on a PC** with Creality's `box_wrapper`: the
file had asked for 240 °C, `T0` answered with `M104 S250`.

An owner saw it in the logs of a K2 Plus (245 became 250 °C) and of a K2 Pro (240 became 255 °C):
[OrcaSlicer 14753](https://github.com/OrcaSlicer/OrcaSlicer/issues/14753). OrcaSlicer wrote `T0` once more behind the start
code when a print used the first filament alone, and the temperature stood before it. With more filaments the temperature
follows the change. Version [2.5.3](https://github.com/OrcaSlicer/OrcaSlicer/releases/tag/v2.5.3) has it mended.
<!-- end of the text -->

</details>

### The CFS flushes three times too fast through a 0.2 mm nozzle

- **What you see:** The speed of the flush falls only as the width of the nozzle does. Through a 0.2 mm nozzle the CFS pushes
  7.2 mm3/s, where Creality Print allows 2 for Hyper PLA and 1 for CR-PLA. The extruder grinds, or the nozzle clogs.
- **When:** With a 0.2 mm nozzle, at a load on the screen, and at each change in files of OrcaSlicer or Creality Print 6.
- **What to do:** Slice for the 0.2 mm nozzle with Creality Print 7.3 or newer: its files set the speed of the flush
  themselves.

<details><summary>For programmers: box_wrapper-79</summary>

- **Where:** [`box_wrapper.py:2495`](../../klipper/modules/box_wrapper.py#L2495)
- **How to mend it:** Let the speed fall with the area of the nozzle, not its width (1 line), and take the limit of the file.
- **In a program of your own:** The flush keeps to the highest flow that the slicer allows for this filament and nozzle.

<!-- text: box_wrapper-79 -->
The CFS divides the filament's highest flow by 2.4, takes 6 mm/s at most, and multiplies with the nozzle's width over 0.4 mm.
**Tried on a PC** with Creality's `box_wrapper` and the list of 1.1.8.0, beside the limits in the profiles of Creality Print
7.3 (all in mm³/s):

| Filament | 0.2 mm: CFS | 0.2 mm: Creality Print | 0.4 mm: CFS | 0.4 mm: Creality Print |
|---|---|---|---|---|
| Hyper PLA | 7.2 | 2 | 14.4 | 23 |
| Hyper PETG | 7.2 | 2 | 14.4 | 23 |
| CR-PLA | 7.2 | 1 | 14.4 | 18 |
| CR-Silk | 5.0 | 1 | 10.0 | 10 |

From a hot to a cooler material the first three portions run another 1.2 times faster. Two owners tell of a 0.2 mm nozzle
that jams in the flush: [CrealityPrint 426](https://github.com/CrealityOfficial/CrealityPrint/issues/426) and
[a thread in the forum](https://forum.creality.com/t/40420). Whether they had set the nozzle's size is not known. Without
that it is [twice as fast again](klipper.md#the-cfs-flushes-too-fast-through-a-smaller-nozzle).
<!-- end of the text -->

</details>

### Resume with an empty head prints in the air

- **What you see:** You unload in a pause, or a load by hand fails and you press OK. Resume then goes on without filament and
  says nothing. The sensor in the head sees it, but nobody asks it. After about 40 seconds [FO0528](../../docs/errors.md#528)
  pauses the print, but only once in a print. What it left out is missing in the part.
- **When:** By hand, in a print from the CFS that you paused yourself: Resume after an unload, or after a load that failed.
- **What to do:** Load a filament on the screen before you press Resume.

<details><summary>For programmers: box_wrapper-86</summary>

- **Where:** [`box_wrapper.py:4431`](../../klipper/modules/box_wrapper.py#L4431),
  [`ui_screen_PrintHome.c:2532`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L2532),
  [`Controller.c:1205`](../../programs/master_server/Control/Controller.c#L1205)
- **How to mend it:** Ask the sensor in the head at each resume, and stay paused with a message when it sees nothing (5
  lines).
- **In a program of your own:** A print goes on only with filament in the head. If there is none, Resume loads the one that
  the print needs.

<!-- text: box_wrapper-86 -->
At a Resume `error_resume_process` loads again only when a change of the print itself has failed. Without such a change it asks
nothing, and `RESUME` pushes its 82 mm and starts the file. Creality's main program passes the order on without a look at the
sensor. The screen has a question for this case, whether you want to refill, but it goes by a mark of Klipper's, and Klipper sets
that only when a spool has ended, not after an unload. The box sees no filament move, and after about 40 seconds the main program
pauses the print with FO0528.

**Tried on a PC**, a print at 250 °C, paused by hand: after an unload on the screen, and after a failed load (FR2836) with OK,
Klipper went on telling the screen that filament is loaded, and Resume went on with no slot in use. The print asked for 520 mm in
the first four minutes, and nothing was in the head. The program that then pauses with FO0528 did not run in this trial.
<!-- end of the text -->

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### An error of the box during Resume leaves the nozzle at 140 °C

- **What you see:** The box reports an error while Retry or Resume heats or pushes filament. The nozzle then goes to 140 °C,
  and the print goes on all the same. After about 20 seconds it pauses with [TE2111](../../docs/errors.md#2111). The printer
  has noted 140 °C for this print, so each further Resume ends in the same pause at once.
- **When:** After a fault: the spool sticks again within the one or two minutes of a Retry or Resume, or an error comes while
  a print from Fluidd still prepares. An owner reported it.
- **What to do:** Free the spool and type `BOX_ERROR_CLEAR` into the console of Fluidd. Load the filament once more on the
  screen, still in the pause. Then press Resume.

<details><summary>For programmers: box_wrapper-80</summary>

- **Where:** [`box_wrapper.py:147`](../../klipper/modules/box_wrapper.py#L147),
  [`box_wrapper.py:107`](../../klipper/modules/box_wrapper.py#L107), `gcode_macro.cfg:761` in Creality's image
- **How to mend it:** End the resume when an error came meanwhile (3 lines), and note only a temperature that can print (1
  line).
- **In a program of your own:** The print's temperature comes from its file, not from the heater at the moment of the pause.
  An error ends a resume, and the print stays paused.

<!-- text: box_wrapper-80 -->
Each error of the box orders `M104 S140` when the print is paused. While `RESUME` runs, the print still counts as paused, and
the macro does not look whether an error came. `PAUSE_EXTERNAL` then takes the heater's target of that moment as the
temperature of the print.

**Tried on a PC** with Creality's `box_wrapper` and macros, a print at 250 °C, and a box that says "tangled" once more while
`RESUME` pushes its 82 mm:

| Time | What happens |
|---|---|
| 0 s | the spool sticks again: `M104 S140` |
| 23 s | `RESUME` ends, the print goes on at 205 °C and falling |
| 45 s | 162 °C: TE2111, pause, 140 °C is noted |
| any later `RESUME` | 140 °C, TE2111 and a pause at the first line |

Retry ends the same way when the box says FB2846. FB2847 is passed over while Retry runs. A box that falls silent while
`START_PRINT` waits at 140 °C leaves the same note. That wait is only in prints started in Fluidd: for all others Creality's
main program heats and homes before the file begins.

OK on TE2111 does not clear the box's error: the screen sends `BOX_ERROR_CLEAR` only for the box's own numbers, and TE2111 has
taken their place. As long as the error stands, a load on the screen does nothing but cut.

Two ways out, both tried after the spool was free:

- `BOX_ERROR_CLEAR` in the console, then a load on the screen. The load notes the target after its flush, and Resume heats to it.
- Without the console: heat the nozzle by hand up to the print's temperature, press Resume and order the same temperature again
  at once. It is carried out as soon as Resume has ended. The box's message comes back once meanwhile: press OK on it, or the
  box [gets no order to feed](#resume-in-fluidd-leaves-the-box-without-an-order-to-feed).

An owner described it in [K2_Series_Klipper 11](https://github.com/CrealityOfficial/K2_Series_Klipper/issues/11):
140 °C ordered, 21 seconds later the pause, then only failed resumes.
<!-- end of the text -->

</details>

### Resume can print the new filament at the heat of the old one

- **What you see:** The box is silent for some seconds as a change of filament begins. [FS2831](../../docs/errors.md#2831)
  comes and the print pauses, but the change runs on to its end. In the pause the nozzle stays at the heat of the new
  filament. Resume then heats to that of the old one: PLA after PETG is printed at 250 °C.
- **When:** After a fault, and rare: [FS2831](../../docs/errors.md#2831) within some seconds of a change, and the box answers
  again at once.
- **What to do:** Look at the filament in the head before you press Resume. If it is the new one already, press Resume and
  then set the nozzle to that filament's temperature.

<details><summary>For programmers: box_wrapper-91</summary>

- **Where:** [`box_wrapper.py:3917`](../../klipper/modules/box_wrapper.py#L3917), `gcode_macro.cfg:761` in Creality's image
- **How to mend it:** Note the new filament's temperature when a change ends in a paused print (3 lines).
- **In a program of your own:** The temperature belongs to the filament in the head, not to the moment of the pause.

<!-- text: box_wrapper-91 -->
`PAUSE` notes the nozzle's target of its moment, the old filament's, and `RESUME` heats to it. Nobody writes it anew when the
change behind that pause comes to its end.

**Tried on a PC** with Creality's own module and macros, a change from PETG to PLA. The box was silent for 13 or 16 s, beginning 6 to
11 s before the change:

| Moment | Slot in the head | Nozzle |
|---|---|---|
| the pause, for as long as nobody presses anything | the new one | 220 °C |
| after OK and Resume | the new one | 250 °C |

When the silence began 12 s before the change, the print paused before it. The nozzle went to 140 °C, and after Resume the change ran
as it should. When it began behind the cut, the change stopped, and the nozzle went to 140 °C as well.

After a switch-off in that pause "Resume printing" goes back to the old filament, does the change once more and ends at the right
220 °C.
<!-- end of the text -->

</details>

### Resume in Fluidd leaves the box without an order to feed

- **What you see:** After [FB2846](../../docs/errors.md#2846) or [FB2847](../../docs/errors.md#2847) the box no longer feeds
  and waits for an order. Retry or OK on the printer's screen gives it. Resume in Fluidd does not: the print goes on, and the
  extruder has to pull the filament through the standing box by itself, until the next change of filament.
- **When:** After a fault: [FB2846](../../docs/errors.md#2846) or [FB2847](../../docs/errors.md#2847), and you press Resume
  in Fluidd or in another program before you have answered the message on the screen.
- **What to do:** Free the spool and answer on the printer's screen, not in Fluidd: Retry, or in a filament change OK and a
  new load. If the print runs already: OK.

<details><summary>For programmers: box_wrapper-81</summary>

- **Where:** [`box_wrapper.py:4449`](../../klipper/modules/box_wrapper.py#L4449),
  [`rs485.c:85`](../../firmware/cfs/src/app_l3up/rs485.c#L85),
  [`print_follow.c:55`](../../firmware/cfs/src/app_l3up/print_follow.c#L55)
- **How to mend it:** Send the box back into its print mode at every resume (2 lines).
- **In a program of your own:** Resume does the same wherever it is pressed, and the print goes on only when the box says
  that it feeds.

<!-- text: box_wrapper-81 -->
After "tangled" (0x52) or "too much was fed" (0x51) the box switches its feed off. Only the order for its print mode switches
it on again. Retry and OK both send that order. `BOX_ERROR_RESUME_PROCESS`, the part of Resume for the box, clears the error,
sees filament at the head and returns without it.

**Tried on a PC** with Creality's `box_wrapper`: from Resume on, the box gets no such order in 150 seconds of print. The
message comes once more when Resume begins, and then no more. Another Pause and Resume changes nothing. `BOX_ERROR_CLEAR`, the
command behind OK, sends the order also while the print runs. What the box does with its orders is read in its source.
<!-- end of the text -->

</details>

### A box that loses its connection can spoil the print without a word

- **What you see:** The first loss pauses the print ([FS2831](../../docs/errors.md#2831)). Resume then starts it even while
  the box is silent, and each change to one of its slots is skipped: the print goes on in the old colour. A second loss is
  not reported. If no filament moves, [FO0528](../../docs/errors.md#528) pauses the print after about 40 s, once in a print.
- **When:** After a fault: a loose cable or plug, or a box that hangs.
- **What to do:** Do not press Resume. Switch the printer off, check the box's cable, switch it on, and continue the print
  when the screen shows the spools ([FS2831](../../docs/errors.md#2831)).

<details><summary>For programmers: box_wrapper-1, box_wrapper-6, box_wrapper-70</summary>

- **Where:** [`box_wrapper.py:116`](../../klipper/modules/box_wrapper.py#L116),
  [`box_wrapper.py:4238`](../../klipper/modules/box_wrapper.py#L4238)
- **How to mend it:** Forget the last message when a print resumes (1 line).
- **In a program of your own:** A message is shown once per event, not once per text.

<!-- text: box_wrapper-1 -->

**A box that is lost for the second time gives no message and no pause (high)**

**How likely:** at times: a loose cable or plug, and the print was resumed after the first loss. **You notice:** the print
goes on without the box, in the old colour or in the air. **What helps:** after a first loss switch the printer off, check
the cable, switch it on, and continue the print when the screen shows the spools.

`error(...)` drops a text that is the same as `box_save.last_err` before it builds the message and the `PAUSE` (line 116). `key831` carries
only the box's number, so the second loss of box 1 has the same text. Retry and `clear_err` forget the last text. A lost connection records no
error, so `BOX_ERROR_CLEAR` returns early (4237-4239), and a resume finds no slot to repair and returns too (4431-4442). `timeout_process` still
marks the box as gone, and `T0`..`T15` then return with a line in the log (3607-3609): each change is skipped.

Stock's own module of 1.1.8.0 was run with stand-ins for the rest of Klipper: loss, OK, resume, loss. The first gives `key831`, `PAUSE` and `M400`, the
second a warning in the log.

A print from the CFS has one more watch, in master-server (`programs/master_server/Control/EmptyPrintDetect.c`): it looks every 6 s, and when
the extruder has moved more than 60 mm in more than five looks while the box's measuring wheel stood, it raises 528 and orders a pause.
Played: 36 to 42 s after the filament stops. It is off while `filament_useup` is 1, and it speaks up once in a print.

<!-- end of the text -->

**Changes to a lost box are skipped without a message** (box_wrapper-6)

- **What you see:** Resume starts the print even when the lost box is still silent, already after the first message. Each
  change to one of its slots is skipped without a word: old colour, or no filament at all. Only an empty print is noticed,
  after about 40 s ([FO0528](../../docs/errors.md#528)), once in a print.
- **When:** After a fault: the screen shows [FS2831](../../docs/errors.md#2831), you press OK and Resume, and the box has not
  come back.
- **Where:** [`box_wrapper.py:4442`](../../klipper/modules/box_wrapper.py#L4442),
  [`box_wrapper.py:3607`](../../klipper/modules/box_wrapper.py#L3607),
  [`box_wrapper.py:3593`](../../klipper/modules/box_wrapper.py#L3593)
- **How to mend it:** Refuse the resume while the slot in use belongs to a lost box, and pause with a message at a change to
  one (6 lines).
- **In a program of your own:** A print does not go on without the box it needs. A change that cannot be done stops it and
  says which box is missing.

<!-- text: box_wrapper-6 -->

**`T0`..`T15` clear `Tn_action_flag` unconditionally, or leave it set (medium)**

**How likely:** always, with the first tool change of a print. **You notice:** nothing by itself. It decides whether
box_wrapper-10 can happen.

The closure sets the flag at 4221 and stores `False` at 4228 whatever it held before, so the
first `T<n>` of a print clears what `CR_BOX_PRE_OPT` 5757 set, and later `send_data` replies in
that print are handled as outside a tool change (S
`MultiColorMeterialBoxWrapper.generate_Tn_func.function/Tn_runs`). It leaves the flag `True` when
the slot's box is not connected (4224-4226) and when `Tn_action` raises (no `try`/`finally`; S
`/Tn_slot_not_connected`, `/Tn_action_raises`). The flag gates `send_data`'s FILAMENT_ERR arm
(box_wrapper-10), so each case changes what a filament error does.

**When:** every print's first `T<n>` after `CR_BOX_PRE_OPT`; any `T<n>` with a disconnected
box, or any exception in a tool change, after which the flag stays set until `CR_BOX_END_OPT` or
the next completed `T<n>`.

<!-- end of the text -->

**A box that falls silent is reported 12 minutes late** (box_wrapper-70)

- **What you see:** If a box falls silent while it pulls filament back, the message comes 12.5 minutes later. All that time
  the nozzle stands hot in one place, with the old filament in it.
- **When:** After a fault: the box loses its cable or its power in the middle of a change.
- **Where:** [`box_wrapper.py:179`](../../klipper/modules/box_wrapper.py#L179),
  [`serial_485_wrapper.py:150`](../../klipper/modules/serial_485_wrapper.py#L150)
- **How to mend it:** Do not repeat an order that takes minutes; ask for the box's state while it works (10 lines).
- **In a program of your own:** A box is asked every second also while it works. If it is silent for five seconds the heater
  goes down and the message comes.

</details>

### Retry does nothing after a clog

- **What you see:** A clog has stopped the extruder's motor while the CFS pulled the filament back. Then Retry does nothing:
  the print stays paused, no message says why, and no new Retry button comes.
- **When:** After a fault: a clog hard enough to stop the motor.
- **What to do:** Clear the clog ([FO2845](../../docs/errors.md#2845)) and press Retry once. If nothing moves, type
  `BOX_TNN_RETRY_PROCESS` into the console. If that fails too, switch off and on.

<details><summary>For programmers: box_wrapper-2, box_wrapper-3</summary>

- **Where:** [`box_wrapper.py:4007`](../../klipper/modules/box_wrapper.py#L4007)
- **How to mend it:** Clear the motor's flag at the start of every retry (1 line).
- **In a program of your own:** Retry starts from what the sensors say, not from flags of the last attempt.

<!-- text: box_wrapper-2 -->

**Retry after a clogged CFS retraction gives up at once (high)**

**How likely:** after a fault: a clog hard enough to stop the extruder's motor while the CFS pulls. **You notice:** you clear the clog, press
Retry, and nothing happens until the printer is restarted.

A pull against a clog can overload the extruder motor too. `motor_control_wrapper` then reports `key784` and sends
`box:handle_motor_extruder_error`, which sets `box_state.extrude_err` (line 978). When the retraction fails, `Tn_action`
records `retrude_err` and leaves that flag up. The screen's Retry sends `BOX_TNN_RETRY_PROCESS`, and
`retrude_err_retry_process` clears the error and calls `box_retrude_material`. Its first extruder pull, `Tn_Extrude`,
meets the flag in `check_and_extrude` (line 1324) and returns `False`. By then the head has gone to the chute, the box
has been asked to empty its buffer and the nozzle has heated; the extruder has not pulled. The error is recorded again
and `set_cool_temp` cools the nozzle. The flag is cleared on the way out, so a second Retry would work, but the screen offers
none (box_wrapper-3). For the user nothing happens until the printer is restarted.

An unload from the screen (`macro_retrude_err`) and an `M8200` unload (`cr_break_retrude_err`) stop the same way.

Reproduced on the compiled stock modules of 1.1.4.11, 1.1.6.4, 1.1.7.0 and 1.1.8.0, with a box that answers as in a
printer's log of a real failed retraction: the first pull out of the hub fails with state 0x19, then `key784`, then the
second pull fails with `key865`. Without the motor error the first Retry works.

<!-- end of the text -->

**A Retry that fails says nothing** (box_wrapper-3)

- **What you see:** A Retry can fail without a message and without a new Retry button. The print stands still, and nothing
  says why.
- **When:** After a fault: every Retry that finds the motor's flag still set.
- **Where:** [`box_wrapper.py:4009`](../../klipper/modules/box_wrapper.py#L4009)
- **How to mend it:** Report every failed step to the screen in one place (10 lines).
- **In a program of your own:** A failed step always ends in a message with its buttons; silence cannot happen.

<!-- text: box_wrapper-3 -->

**A retry that the motor flag stops reports nothing (medium)**

**How likely:** after a fault: every Retry that finds the flag of box_wrapper-2. **You notice:** the dialog closes, the print stays paused, and there is
no message and no second Retry button.

The retries record their error with `recode_err`, which only logs. The message for the screen comes from `error(...)`,
built inside the step that failed, and a step that `box_state.extrude_err` stops builds none. Klippy then answers the
script without an error, `master-server` takes any reply with a `result` object as success, and the screen closed its
dialog when the button was pressed. So there is no message and no Retry button, while the print stays paused and
`box_save.error` stays set. Reproduced with box_wrapper-2.

<!-- end of the text -->

</details>

### The nozzle has the wrong temperature after a Retry

- **What you see:** A filament change fails and Retry repairs it. The print then goes on at the old filament's temperature:
  PETG at PLA's 220 °C, or PLA at 250 °C, until the next change.
- **When:** After a fault, between two materials with different temperatures, with files of OrcaSlicer. Creality Print's
  files set it right by themselves.
- **What to do:** Look at the nozzle's temperature after a Retry. If it is wrong, set the one that stands on the new spool.

<details><summary>For programmers: box_wrapper-4</summary>

- **Where:** [`box_wrapper.py:4225`](../../klipper/modules/box_wrapper.py#L4225), `gcode_macro.cfg:761` in Creality's image
- **How to mend it:** Let the retry write the new temperature into the pause's memory before it resumes (1 line).
- **In a program of your own:** The temperature belongs to the loaded filament; a resume asks for that one.

<!-- text: box_wrapper-4 -->

**After a retried filament change the print goes on at the old filament's temperature (high)**

**How likely:** after a fault: a change between two materials with different print temperatures fails, and Retry then completes it.
**You notice:** PETG that prints at PLA's temperature after a Retry, or PLA at PETG's, until the next change. The screen shows it.

A failed change pauses the print, and `PAUSE_EXTERNAL` stores the nozzle's target of that moment in `PRINTER_PARAM`'s `hotend_temp`
(`gcode_macro.cfg:761`). While a change cuts and unloads, that target is the old filament's print temperature. The retry then
loads and flushes the new filament and leaves the nozzle at the new one's temperature. After it `Tnn_retry_process` runs `RESUME`,
and `RESUME_EXTERNAL` sets the stored one again (`gcode_macro.cfg:885-928`). Nothing corrects it: OrcaSlicer sends the new
temperature before a later `T` and not after it. A Creality Print file sends one after each `T` and is safe.

Shown with stock's module of 1.1.8.0, klippy's own G-code dispatcher and the shipped macros on a simulated printer, with a failed
unload: from PLA to PETG the last targets are 250, then 220; from PETG to PLA they are 220, then 250.

<!-- end of the text -->

</details>

### OK on a failed change goes on with the wrong filament

- **What you see:** OK does not finish a failed filament change. Resume makes up for it only when the sensor in the head sees
  no filament. With filament still in the head the print goes on in the old colour, or without a slot: then the box feeds
  nothing, and soon the head prints in the air for 40 s, until [FO0528](../../docs/errors.md#528).
- **When:** After a fault: a filament change failed, you cured the cause, pressed OK and then Resume, and there is still
  filament in the head.
- **What to do:** Press Retry, not OK, when you want to go on with the print. A lost box offers only OK: then do what stands
  at [FS2831](../../docs/errors.md#2831).

<details><summary>For programmers: box_wrapper-5</summary>

- **Where:** [`box_wrapper.py:4449`](../../klipper/modules/box_wrapper.py#L4449),
  [`box_wrapper.py:4235`](../../klipper/modules/box_wrapper.py#L4235)
- **How to mend it:** Keep the change as open and do it at the resume (10 lines).
- **In a program of your own:** A change is done or open; a print cannot resume over an open one.

<!-- text: box_wrapper-5 -->

**OK on a failed tool change lets the print go on with the old filament (medium)**

**How likely:** after a fault: a filament change fails, you press OK instead of Retry, and then you resume. **You notice:** the print goes on in the old colour or
material.

The dialog's OK sends `BOX_ERROR_CLEAR`. It drops `box_save.error` and `error_tnn`, but the tool change stays undone and
`last_cmd` still names the old slot. A resume then runs `error_resume_process`, which finds filament at the extruder
sensor and returns without a recovery (lines 5135-5176), and the file goes on after its `T` line with the old filament
loaded. On the compiled stock module of 1.1.8.0, `BOX_ERROR_CLEAR` followed by `BOX_TNN_RETRY_PROCESS` resumes the print
with the old slot and loads nothing. Not seen in a real print.

The same OK also spoils a later change. When the next `T` names the slot that was cut and drawn back, `Tn_action` asks only whether an
error stands (3925). OK has dropped it, so the slot counts as loaded and nothing is fed: the print goes on in the air. In the
simulated printer that followed 8 of 17 ways a change can fail.

<!-- end of the text -->

</details>

### A stuck spool during a flush leaves the change unfinished

- **What you see:** The spool sticks ([FB2846](../../docs/errors.md#2846) or [FB2847](../../docs/errors.md#2847)) while the
  head flushes after a change of filament. Retry then leaves out the rest of the flush, so the old colour or material goes
  into the print. The print also goes on at the heat of the flush: 270 °C for PLA that follows PETG.
- **When:** After a fault: the spool sticks in the one or two minutes of a flush. In an ordinary layer Retry does the right
  thing.
- **What to do:** Free the spool and press OK, not Retry. Load the slot of the new colour once more on the screen, then press
  Resume.

<details><summary>For programmers: box_wrapper-83</summary>

- **Where:** [`box_wrapper.py:849`](../../klipper/modules/box_wrapper.py#L849),
  [`box_wrapper.py:4122`](../../klipper/modules/box_wrapper.py#L4122)
- **How to mend it:** Let Retry repeat the flush when the message came inside a change (5 lines).
- **In a program of your own:** A change knows which steps are left, and Retry goes on from there, whatever message stopped
  it.

<!-- text: box_wrapper-83 -->
The message writes `empty_print` down as the error, and the first error stays (`recode_err`). The `flush_err` of the change comes
second and is dropped. So Retry runs `empty_print_retry_process`, which only heats, and not `flush_err_retry_process`.

**Tried on a PC** with Creality's `box_wrapper`, a change from PETG to PLA, the spool stuck after 90 mm of about 370 mm of flush:

| You press | What is pushed | The print goes on at |
|---|---|---|
| Retry | 82 mm | 270 °C |
| OK, load the slot again, Resume | the whole flush, then 82 mm | 220 °C |

When it happens inside a Retry after FO2845, the print goes on at the old filament's 250 °C.
<!-- end of the text -->

</details>

### After an FS2840 without OK every change of filament flushes too little

- **What you see:** [FS2840](../../docs/errors.md#2840) is answered only with Resume, in Fluidd or the app, not with OK. From
  then on every change flushes about a quarter of what it should and prints on at the heat of the flush, without a message.
  Old colour stays in the part, PLA after PETG prints at 270 °C. If a change fails, Retry does nothing.
- **When:** After a fault: one [FS2840](../../docs/errors.md#2840) without OK is enough. It lasts through the next prints
  too, until OK is pressed or the printer is switched off and on.
- **What to do:** Press OK, then Resume. OK helps later too; no message there: `BOX_ERROR_CLEAR` in Fluidd. If a change has
  failed: OK, load the slot by hand, Resume.

<details><summary>For programmers: box_wrapper-93</summary>

- **Where:** [`box_wrapper.py:4431`](../../klipper/modules/box_wrapper.py#L4431),
  [`box_wrapper.py:859`](../../klipper/modules/box_wrapper.py#L859),
  [`box_wrapper.py:3875`](../../klipper/modules/box_wrapper.py#L3875)
- **How to mend it:** Forget the old message at Resume, also when no slot is noted with it (1 line).
- **In a program of your own:** A message that the print has left behind does not hide the next one.

<!-- text: box_wrapper-93 -->

Creality's own `box_wrapper` on a PC, with a box that refuses one order (FS2840) and later cannot feed a slot (FR2836):

| FS2840 was answered with | After the failed change | What happens |
|---|---|---|
| Resume alone | Retry | nothing: no load, no message, the print stays paused |
| Resume alone | OK, then Resume | nothing is loaded, the print goes on with an empty head |
| Resume alone | OK, load by hand, Resume | the slot is loaded, the print goes on |
| Resume alone | load by hand without OK, Resume | nothing is loaded, the nozzle goes to 250 °C, the print goes on empty |
| OK, then Resume | Retry, or OK and Resume | the slot is loaded, the print goes on |

**The changes after it, without any other fault**

| FS2840 was answered with | The next three changes flush | The print goes on at |
|---|---|---|
| Resume alone | 112, 112, 112 mm, no message | 270 °C, 270 °C, 270 °C |
| Resume alone, OK later | 393, 392, 514 mm | 220 °C, 250 °C, 220 °C |
| Resume alone, later a pause, OK, Resume | 393, 392, 514 mm | 220 °C, 250 °C, 220 °C |
| OK, then Resume | 393, 392, 514 mm | 220 °C, 250 °C, 220 °C |

It is the same in the next print, with the box's orders for the end and the start of a print in between; Creality's whole
macros were not in that trial.

FS2840 comes without a slot. Resume then leaves the old error in the memory (`error_resume_process`). The flush looks after
each push whether there is an error and ends after the first one. A new error is thrown away together with its slot while the
old one is there, so nothing is reported, and Retry has no way for the old one.

<!-- end of the text -->

</details>

### After a cancelled print the next one starts in the old colour

- **What you see:** A filament change failed and you stopped the print in the app or in Fluidd without an answer to the
  message. The next print then has the old colour or material in its first lines, because its first flush is cut short.
  Nothing says so.
- **When:** After a fault: always after such a Stop, until somebody presses OK on the message on the printer's screen or
  switches the printer off and on.
- **What to do:** Press OK on the printer's screen before the next print. If the message is gone: `BOX_ERROR_CLEAR` in
  Fluidd's console, or switch the printer off and on.

<details><summary>For programmers: box_wrapper-7</summary>

- **Where:** [`box_wrapper.py:2597`](../../klipper/modules/box_wrapper.py#L2597)
- **How to mend it:** Clear the error at the end and at the start of a print (2 lines).
- **In a program of your own:** Nothing of one print's errors reaches the next print.

<!-- text: box_wrapper-7 -->

**After a failed change and a cancel the next print's first flush is cut short (medium)**

**How likely:** after a fault: a filament change fails and you cancel the print without an answer to the message. **You notice:** the
next print starts with the old colour or material in its first lines. Nothing is said. **What helps:** OK on the message before
the next print, or switching the printer off and on.

A cancel leaves the error of the failed change on record. The next print loads its filament, but `Tn_Extrude` asks after each piece
of the flush whether an error stands (lines 2597-2599), finds the old one and returns `False`: about 100 mm are pushed of 174 to 469.
`recode_err` keeps the first error and takes no second (849-868), so the cut flush is not reported either. It does not matter which
slot the print begins with. Stock's own module was run in the simulated printer.

**When:** each print after a change that failed and was not repaired by Retry, until the printer restarts.

<!-- end of the text -->

</details>

### After an error the head moves to the wrong places

- **What you see:** An error comes while the head is lifted or while it flushes. After it the printer can lose its reference:
  all later moves of the print end in the wrong place, or are refused.
- **When:** After a fault: during a lift, a flush or the check for waste.
- **What to do:** Cancel the print when moves end in the wrong place, and home the printer before the next one.

<details><summary>For programmers: box_wrapper-13</summary>

- **Where:** [`box_wrapper.py:2105`](../../klipper/modules/box_wrapper.py#L2105),
  [`box_wrapper.py:5072`](../../klipper/modules/box_wrapper.py#L5072)
- **How to mend it:** Restore the mode in every case, with one helper for relative moves (15 lines).
- **In a program of your own:** Modules move by coordinates and never switch the mode that the print file uses.

<!-- text: box_wrapper-13 -->

**A failing Z move leaves relative mode, and `z_move` keeps a lift that never happened (medium)**

**How likely:** after a fault. **You notice:** the moves after it end in the wrong place or are refused as out of
range.

`error.__init__`, `z_move`, `z_down` and `z_restore` each send `G91`, a `G0 Z..`, then `G90`,
with nothing around the `G0`. When that `G0` raises, `G90` is never sent and every later
G-code runs relative until something sends `G90` again (S `BoxAction.z_move/g0_raises`,
`z_down/g0_raises`, `z_restore/g0_raises`, `error.__init__/script_raises`). `z_down` and
`z_restore` also leave `M204 S1000` in force. `z_move` stores `move_z = 50 - z` before its
`G0`, so after a failed lift `move_z` still holds it, and the next `z_restore` or box `error`
lowers Z by that amount from wherever Z then is.

**When:** a Z move raises while Z is not homed or when its end lies past the axis limits
(stock `kinematics/corexy.py:158-166`). `z_down` tests that Z is homed and keeps within
`position_max`; `z_move` (caller `move_to_cut`), `z_restore` (callers `Tn_action`,
`CR_BOX_END_OPT_EXTRA`, `flush_err_retry_process`) and `error.__init__` test neither. So it
takes one of those callers running with Z not homed (outside a print, after a restart or a
motors-off), a `[stepper_z] position_max` below 50 for `z_move`, or Z moved down between a
lift and its restore. `move_to_cut` homes X and Y when X is not homed; no caller homes Z. How often a
printer gets there needs a test on a printer.

**`Tn_Extrude` can return with relative mode on (medium)**

**How likely:** after a fault during a flush. **You notice:** the moves after it end in the wrong place or are refused
as out of range.

`Tn_Extrude` sends `G91` at 3053 and has no `G90` of its own; the mode is absolute again only
after a callee that ends in `G90` (`check_and_extrude`, `check_speed_and_extrude`'s script,
`nozzle_clean`) sent G-code. It returns with `G91` in force when the first measuring-wheel GET
fails (3069, 3110; S `BoxAction.Tn_Extrude/measuring_wheel_false`, `/multi_tnn_wheel_false`),
when `percent` is empty (S `/percent_empty`), when `box_state.extrude_err` is set at entry (the
extrusion helpers then return `False` before any G-code: S `/single_extrude_err_real_check`),
and on any exception after 3053 (an unknown `tnn`, an unread wheel: S `/measuring_wheel_unread`).
Its callers `material_flush` and `box_retrude_material` send no `G90` either. A `PAUSE` that
follows saves the relative mode with the G-code state and `RESUME` restores it (stock
`pause_resume.py:180`, `:202`; `gcode_move.py:733`, `:748`).

**When:** `extrude_err` is set by `box:handle_motor_extruder_error`, which
`motor_control_wrapper` sends on an extruder motor fault (its decode, 1298 and 1416), and stays
set until a flow clears it after a failed step (`z_down`, `move_to_cut`, `box_retrude_material`,
`material_flush`, the commands); a wheel GET fails on a box timeout or error reply during a
flush with a slot. `Tn_action` sends its own `G90` only at the end of a tool change that worked
(4652; a failed flush returns at 4649), so relative mode lasts until the next call of
`go_to_extrude_pos`, `nozzle_clean` or another helper that sends `G90`.

**`CR_BOX_WASTE` can leave relative mode on (medium)**

**How likely:** after a fault in the waste check. **You notice:** the moves after it end in the wrong place.

Anything raising between its `G91` (5826) and `G90` (5838), such as `LOAD_AI_DETECT_WASTE`,
skips the `G90` (S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_WASTE/detect_raises`), the shape of
the failing Z move. **When:** `M8200 W` every third call with waste detection on,
and a raise in that window.

<!-- end of the text -->

</details>

### A nozzle that is nearly shut passes as open

- **What you see:** A nozzle counts as clogged only when less than 10 mm of a flush of 160 mm or more came through. With 11
  mm the print goes on, and badly.
- **When:** After a fault: a clog that builds up over several changes.
- **What to do:** Watch the first lines after a change. When they get thin, pull the filament and clean the nozzle.

<details><summary>For programmers: box_wrapper-18</summary>

- **Where:** [`box_wrapper.py:2604`](../../klipper/modules/box_wrapper.py#L2604)
- **How to mend it:** Compare what came through with what was asked, piece by piece (6 lines).
- **In a program of your own:** Watch the ratio of filament asked and filament moved all the time, and warn when it falls.

</details>

### A message while the nozzle heats can lock the printer, Stop too

- **What you see:** The CFS waits for the nozzle's temperature without a limit. If a message comes while Retry, Stop, a load
  or a change of filament heats, the pause lowers the temperature, and the wait looks for the old one for ever. Nothing works
  any more, no button either. A cancel while it heats is not seen either.
- **When:** After a fault: Retry, Stop, or a load on the screen, while the spool is still stuck; rarely in a change. Without
  a fault: a cancel while the nozzle heats or cools, for ever only below 160 °C.
- **What to do:** Free the spool before you press Retry or Stop or load a slot. If nothing moves for five minutes after it,
  switch the printer off and on.

<details><summary>For programmers: box_wrapper-49</summary>

- **Where:** [`box_wrapper.py:2325`](../../klipper/modules/box_wrapper.py#L2325),
  [`box_wrapper.py:4122`](../../klipper/modules/box_wrapper.py#L4122),
  [`box_wrapper.py:147`](../../klipper/modules/box_wrapper.py#L147)
- **How to mend it:** End the wait when the heater's target is no longer the one it was given, and after a time limit (4
  lines).
- **In a program of your own:** One function for all waits, which can be cancelled and has a limit.

<!-- text: box_wrapper-49 -->

**`quickly_wait_heating` waits without a bound (low)**

**How likely:** by hand. **You notice:** the printer waits, takes no commands and gives no reason.

The loop pauses 0.5 s per pass until the heater is within 10 °C of the target with
`can_extrude`, or `is_shutdown` is set; there is no counter and no timeout (D: the 2769 pause
jumps back to the loop head; S `BoxAction.quickly_wait_heating/below_min_extrude_temp`). It runs
inside the calling G-code command, so G-code stays blocked for as long as it waits. The target is
read once after its own `M104`, so a later `M104` (for example `error.__init__`'s `M104 S140`
while paused) is not followed.

**When:** a target below 160 °C never ends the loop, since `can_extrude` needs 170 °C (stock
`heaters.py:34-35`, `:126`; the board sets no `min_extrude_temp`). The shipped material databases
hold 210 to 310 °C and the fallback `Tn_extrude_temp` is 220 °C. Every caller takes its target from
these two, from the 240 °C written in `box_extrude_material`, or, while a print is paused, from the
nozzle temperature that `PAUSE` saved. So a lower one takes an edited database or configuration, or
a pause while the nozzle was set below 160 °C. `BOX_MATERIAL_FLUSH TEMP=` passes on no value below
`min_extrude_temp`. A heater that stays below the band trips `[verify_heater extruder]` (`printer.cfg:26-28`, stock `verify_heater.py:47-111`) and klippy
shuts down, which ends the loop; cooling from a hotter material down to the target only delays it.

**In a change of filament**, tried on a PC with Creality's own module and macros: a print that runs at 230 °C in a filament that the
database holds at 250 °C, so that each change begins with heating. FB2847 in those seconds ordered 140 °C, the change went on
waiting for 250 °C, and OK, Retry and Resume no longer did anything. With a nozzle that was hot enough the change ran on.

**In a load on the screen**, tried the same way: FB2847 in a layer, then OK, which sets the box to print again, and a load while
the spool was still stuck. The message came again at 164 °C and ordered 140 °C. The load never ended, and neither did OK after it.
Resume in the place of the load did end.

**With Stop**, played the same way: FB2847 in a layer, OK, then Stop while the spool was still stuck. The unload that belongs to
Stop heated, the message came again at 164 °C and ordered 140 °C. Stop never ended, and OK after it did nothing. With the spool freed
first the same Stop ran through.
<!-- end of the text -->

</details>

### An unknown error of the box gives no message, and the print runs empty

- **What you see:** The box refuses to load, with an error number that the printer's list does not have. The printer says
  nothing and prints on without filament until [FO0528](../../docs/errors.md#528) pauses it after about 40 s. Retry says
  nothing either.
- **When:** After a fault: a CFS Pro whose tube still holds filament of another slot. The CFS sends no such number while it
  loads.
- **What to do:** Stop the print when no filament comes. Look into the box for filament that sticks out behind another slot,
  and pull it back.

<details><summary>For programmers: box_wrapper-72</summary>

- **Where:** [`box_wrapper.py:1846`](../../klipper/modules/box_wrapper.py#L1846)
- **How to mend it:** Show the number and pause when a result is not in the table (3 lines at the end of the sending).
- **In a program of your own:** An answer that you do not know is an error: pause and show it.

</details>

### Retry after a failed load by hand starts the print again

- **What you see:** You pause a print and load a filament on the screen. The load fails and you press Retry. The printer
  repeats the load and then goes on with the print at once, although you never pressed Resume. Whatever you had paused for
  may be half done, and your hands may be in the printer.
- **When:** After a fault: a load or unload by hand fails in a pause, and you press Retry.
- **What to do:** In a pause press OK on such a message, not Retry, and start the load on the screen again. The print then
  waits for Resume.

<details><summary>For programmers: box_wrapper-85</summary>

- **Where:** [`box_wrapper.py:4225`](../../klipper/modules/box_wrapper.py#L4225),
  [`box_wrapper.py:4134`](../../klipper/modules/box_wrapper.py#L4134)
- **How to mend it:** Let Retry of a load by hand end in the pause (2 lines).
- **In a program of your own:** Only Resume ends a pause. A load by hand leaves the print paused, whether it worked at once
  or at the second try.

<!-- text: box_wrapper-85 -->
A load on the screen is a list of steps. Klipper answers each with "ok", also the one that failed, so all of them are sent, and
`box_wrapper` keeps the ones after the failed step for Retry. `macro_err_retry_process` does them. After it `Tnn_retry_process`
asks only whether the print is paused, not who paused it, and orders `RESUME`.

**Tried on a PC**, a pause by hand in a print at 250 °C, then a load of PLA from another slot: with a failed load (FR2836), a
failed unload (FR2865) and a failed cut (TC2841) the print ran again two to three and a half minutes after Retry, in the new
filament and at its 220 °C.
<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="box_wrapper-24"></a>**The start of a print overheats the filament left in the nozzle.** Unload the old filament
  and push some of the new one through before you print.
- <a name="box_wrapper-26"></a>**A power cut can erase the slots' materials and colours.** Look at the slots on the screen
  after a power cut, and set them again when they are empty.
- <a name="box_wrapper-27"></a>**The print pauses because of a routine question to the box.** Press Resume. Check the cable
  to the box when it comes again.
- <a name="box_wrapper-28"></a>**A refilled spool of Creality's can pause the print.** Choose the material by hand, take the
  tag off or cover it, then press Resume.
- <a name="box_wrapper-29"></a>**The extruder turns by itself when you push filament in.** Load on the screen again: a load
  that ends well switches this off.
- <a name="box_wrapper-30"></a>**"Must home axis first" stops a change.** Home the printer before you load, unload or change
  filament by hand.
- <a name="box_wrapper-31"></a>**Unload can pull back the wrong slot after a restart.** Unload before you switch the printer
  off.
- <a name="box_wrapper-32"></a>**Unload after a restart is too cold for ABS, PC and PA.** Unload before you switch the
  printer off.
- <a name="box_wrapper-33"></a>**The box feeds new filament against the old one.** Pull the old filament out of the tube at
  the box, then press Retry.
- <a name="box_wrapper-34"></a>**The box does not feed after a resume.** Press Pause and Resume again when the box does not
  feed.
- <a name="box_wrapper-35"></a>**All boxes freeze on the screen after one wrong answer.** Switch the printer off and on when
  humidity and state no longer change.
- <a name="box_wrapper-36"></a>**A box is not watched after a load that broke off.** Load a slot of that box again on the
  screen.
- <a name="box_wrapper-38"></a>**Automatic drying ignores two of three CFS Pro.** Start the dryer of the other boxes by hand.
- <a name="box_wrapper-40"></a>**The dryer cannot be stopped while it reports a fault.** Wait a minute and try again. To stop
  the heat at once, pull the mains plug that the dryer of the CFS Pro has of its own.
- <a name="box_wrapper-50"></a>**Every change waits up to 25 s for the fan.** Print fewer changes: order the colours by
  layer, or use more objects of one colour each.
- <a name="box_wrapper-73"></a>**One print cannot use the CFS and the spool holder together.** Keep all filaments of a print
  in the CFS, and a second spool of the same filament beside them for the refill.
- <a name="box_wrapper-74"></a>**A colour cannot move to another slot once the print runs.** In a pause type `BOX_MODIFY_TN
  T1A=T1D` into Fluidd's console: from the next change on slot D gives the file's first filament.
- <a name="box_wrapper-78"></a>**A file made for the CFS cuts the filament of the spool holder.** Keep a second printer
  profile without the orders for the CFS (M8200) for prints from the spool holder.
- <a name="box_wrapper-88"></a>**A CFS that the print does not use can pause it.** The message has the number of the box. If
  the print does not need that box any more: OK, then Resume. Otherwise do what stands at
  [FS2831](../../docs/errors.md#2831).

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The start of a print overheats the filament left in the nozzle (box_wrapper-24)</summary>

- **What you see:** Before the first filament change of a print the old filament in the nozzle is heated to the new one's
  temperature and stands there for most of a minute.
- **When:** Always, when the last print's filament prints cooler than the new one.
- **Where:** `gcode_macro.cfg:528` in Creality's image
- **How to mend it:** Heat only as far as the filament in the nozzle allows until the first change (6 lines).
- **In a program of your own:** The start of a print knows what is in the nozzle and in which slot the first colour lies.

<!-- text: box_wrapper-24 -->

**A print's start heats the old filament to the new one's temperature (medium)**

**How likely:** always, when the last print's material prints cooler than the new print's first one, such as PLA before PETG. **You
notice:** nothing at first. The old filament stands too hot in the nozzle for most of a minute, which may help a clog.

`START_PRINT` heats the nozzle to the file's first temperature, waits and wipes (`gcode_macro.cfg:528-538`), and the first
`T` comes after it. Until that `T` the nozzle still holds the last print's filament: `BOX_END` cuts and pulls the strand
back, and nothing pushes out what lies below the blade. The macro does not know that material, and the module, which does
(`remain_material`), runs nothing between the two heats that could change them. Then the first `T` loads at the higher
print temperature, as in every change.

In one printer's log, a print of PETG at 250 after PLA (its maximum is 240), the nozzle stood above 220 for
48 s and above 240 for 26 s before the first change had cooled it, with a peak of 255. That printer's module cools the
nozzle for the change; stock's goes on at 250. Stock's module and macros in a simulated printer set the same 250 at the
start. That the heat does harm is not shown.

<!-- end of the text -->

</details>

<details><summary>A power cut can erase the slots' materials and colours (box_wrapper-26)</summary>

- **What you see:** Materials and colours of all slots and the assignment of the colours are gone when the power fails while
  their file is written.
- **When:** Rare: a power cut in that moment. With one CFS the file is written about every 40 seconds, all day.
- **Where:** [`box_wrapper.py:748`](../../klipper/modules/box_wrapper.py#L748),
  [`box_wrapper.py:1200`](../../klipper/modules/box_wrapper.py#L1200)
- **How to mend it:** Write it only when something changed, to a new file that replaces the old one (5 lines).
- **In a program of your own:** One small database for all settings and states, safe against a power cut.

<!-- text: box_wrapper-26 -->

**A failed `tn_data.json` read followed by a save wipes the file (medium)**

**How likely:** after a fault, most likely a power cut while the file is written. **You notice:** the materials and
colours of the slots and the assignment of the tools are gone.

`BoxState.update_tn_save_data` reads the file, logs any error, and continues with an empty dict;
with `save=True` it then writes only its one key. A missing or corrupt file becomes
`{"last_cmd": "T2B"}` or `{"tnn_map": {...}}`: the saved slot data and the CFS `enable` flag are
gone (S `BoxState.update_tn_save_data/file_missing`, `/file_corrupt`;
`box_wrapper.decode.g2.md`). The write goes straight into `open(path, 'w')` with no temporary
file, and the read and the write are locked separately, so two callers can interleave.

**When:** `state_init` rewrites the file at every start, so a save meets a missing or
unreadable file only after a failed start-up write (directory missing), a deletion or
corruption while running, or a power loss during one of these non-atomic writes. The last is the
realistic path, and it also hits `state_init` itself: a truncated file is replaced by defaults
at the next start, losing the saved slot data.

<!-- end of the text -->

</details>

<details><summary>The print pauses because of a routine question to the box (box_wrapper-27)</summary>

- **What you see:** The print pauses and the head parks when the box answers a routine question about its state with an
  error.
- **When:** Not known: errors 2834 and 2840.
- **Where:** [`box_wrapper.py:1726`](../../klipper/modules/box_wrapper.py#L1726)
- **How to mend it:** Ask again and pause only for commands, not for questions (4 lines).
- **In a program of your own:** A state question never moves the printer.

<!-- text: box_wrapper-27 -->

**An error reply to the heartbeat can move Z and pause the print (medium)**

**How likely:** not known. **You notice:** a print pauses and the head drives away for no visible reason, with
`key834` or `key840`.

`send_data` builds key834 for a `PARAMS_ERR` reply and key840 for a `STATE_ERR` reply to any
request, the heartbeat's GET_BOX_STATE included (neither arm checks the command). Neither key is
in `error.__init__`'s early-return list, so building the error sends, with `box_save.move_z`
set, `G91`, `G0 Z-<move_z> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`, and while printing
`PAUSE`, `M400` (S `BoxAction.send_data/params_err_heartbeat_printing`, `/state_err_box_state`).
A background status poll can thus pause a print and move the head.

**When:** the box answering a GET_BOX_STATE with state 1 or 3, which is box firmware
behaviour (needs a test on a printer); the Z part also needs `move_z` set, so a tool
change in progress that has lifted Z (`z_down`).

<!-- end of the text -->

</details>

<details><summary>A refilled spool of Creality's can pause the print (box_wrapper-28)</summary>

- **What you see:** A tag of Creality's counts as scrap once more than 110 % of its spool's length is written down as used.
  Eight seconds after such a tag was read, message 2890 comes, and in a print it also pauses and the head parks, even in the
  middle of a filament change.
- **When:** With a refilled spool that still has Creality's tag, or a used tag on another spool. In a print only after you
  let the tag be read again.
- **Where:** [`box_wrapper.py:1133`](../../klipper/modules/box_wrapper.py#L1133),
  [`fila.c:18`](../../firmware/cfs/src/app/fila.c#L18)
- **How to mend it:** Show the message without moving (2 lines).
- **In a program of your own:** Notes about a spool are notes; only what endangers the print pauses it.

<!-- text: box_wrapper-28 -->

**An RFID scrap check moves the head and pauses from a reactor callback (medium)**

**How likely:** with a refilled spool of Creality's that still has its tag. **You notice:** `key890`; during a print also a pause, and the head drives away.

A GET_RFID reply for a slot mask queues `check_preloading_scrap_slot` (`process_msg` 1443),
which waits 8 s and builds key890 when the box's `slot_rfid_scrap` bits overlap the slots (S
`BoxAction.check_preloading_scrap_slot/via_callback`). key890 is not early-returned and is exempt
from the repeat test (line 128), so every such check runs `error.__init__`'s motion: with
`box_save.move_z` set, `G91`, `G0 Z-<move_z> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`, and
while printing `PAUSE`, `M400` (S `/scrap_hit_printing_lifted`, `/scrap_hit_repeat`). It runs
outside any G-code command and without the G-code mutex, so a CFS flow in progress has Z lowered
and the head moved under it, and `move_z` cleared. An exception from that G-code ends the
callback; Creality's reactor logs it (`reactor.py:166-172`).

**When:** a GET_RFID for slots whose scrap bit the box reports set. The requests come from
the heartbeat's slot-change read (`update_state_process` 1969),
`box_start_get_rfid_and_remain_len` (5099, every slot of each connected box),
`BOX_FIRST_POWER_ON_PRELOAD` (5077) and `BOX_GET_RFID` (5281). A spool put in during a print or a pause
asks for nothing, so in a print the check runs only after `BOX_INFO_REFRESH`, "read the tag again".

The box sets the bit for a tag with a 7-byte id whose life counter is 0 (`firmware/cfs/src/app/fila.c:18`,
`firmware/cfs_pro/src/rfid/tag.c:387`). It counts that down itself when more than 110 % of the spool's length
is written on the tag as used (`firmware/cfs/src/des_fm15/fm15_tag.c:284`), and nothing sets it back.

<!-- end of the text -->

</details>

<details><summary>The extruder turns by itself when you push filament in (box_wrapper-29)</summary>

- **What you see:** The extruder turns by itself when you push filament in, even with a cold nozzle.
- **When:** After a fault: a load before it broke off with an internal error.
- **Where:** [`box_wrapper.py:3169`](../../klipper/modules/box_wrapper.py#L3169)
- **How to mend it:** End the watch in every case, also after an error (2 lines).
- **In a program of your own:** Nothing moves without a command that the user or the file has given.

<!-- text: box_wrapper-29 -->

**A filament-sensor edge extrudes 5 mm from a background callback while the sensor gate is set (medium)**

**How likely:** after a fault: box_wrapper-36 has to come first. **You notice:** the extruder turns by itself when
you push filament in.

`extrude_process_stage7` runs on every filament-present edge of `[filament_switch_sensor
filament_sensor]` (stock `filament_switch_sensor.py:118-121`, a reactor callback from
`buttons.py`), outside any G-code command and without the G-code mutex. With
`filament_sensor_enable` set it sends `G91`, `G0 E5 F60`, `G90` and an EXTRUDE_PROCESS stage 6
frame (S `BoxAction.extrude_process_stage7/armed`). Nothing tests the print state or the heater:
with a cold nozzle the board's extruder warns with key111, `PAUSE`s while printing, and runs the
move (`kinematics/extruder.py:279-292`, the warning recorded by `gcode.py:245-248`). The `G90`
leaves whatever G-code stream is running in absolute mode. An exception (a refused move, after
`G91`: S `/armed_g0_raises`) ends the callback with relative mode on; Creality's reactor logs it
(`reactor.py:166-172`) and the rest of that button report is skipped, including `last_button`
(`buttons.py:77-83`).

**When:** the gate is meant for `box_extrude_material_part` (set at 3721, cleared at 3725),
during which the heater has been brought up first. When the part raises, the gate stays set
(box_wrapper-36), and every later filament-present edge at the toolhead sensor, such as a manual
load or a runout followed by a reload, extrudes from the background with the heater in any state
until the next `box_extrude_material` clears it. A configured `extrude_material_len_for_box`
makes every load's part raise (box_wrapper-61).

<!-- end of the text -->

</details>

<details><summary>"Must home axis first" stops a change (box_wrapper-30)</summary>

- **What you see:** "Must home axis first" stops a filament change or its second try: the CFS looks only whether X is homed,
  or not at all.
- **When:** At times: motors switched off or one axis homed by hand before.
- **Where:** [`box_wrapper.py:2139`](../../klipper/modules/box_wrapper.py#L2139),
  [`box_wrapper.py:2787`](../../klipper/modules/box_wrapper.py#L2787)
- **How to mend it:** One check for X and Y before each of these moves (5 lines).
- **In a program of your own:** The motion part homes what is needed before it moves, in one place.

<!-- text: box_wrapper-30 -->

**`make_material_loose` moves X and Y before any homing test (low)**

**How likely:** after a fault: a failed unload or load, with X or Y not homed. **You notice:** "Must home axis first"
instead of a second try.

`make_material_loose` sends `BOX_NOZZLE_CLEAN`, three `G0 X.. Y..` moves and then
`BOX_GO_TO_EXTRUDE_POS`; it tests no axis, and the one homing guard on that path,
`go_to_extrude_pos`'s `'x'` test, comes last (S `BoxAction.make_material_loose/board`). With X or
Y unhomed, stock kinematics refuse the first move (`nozzle_clean`'s, also untested) and the
retry flow raises instead of homing (S `/xy_unhomed`, with `BOX_NOZZLE_CLEAN` recorded).

**When:** an unload (`box_retrude_material` 3530) whose first try failed, or a load that is retried
(`extrude_process_auto_retry_process`), with an axis not homed. A tool change, `BOX_END` and
`BOX_ERROR_RESUME_PROCESS` drive to the purge position first, which homes X and Y when X is not
homed. `BOX_RETRUDE_MATERIAL` and `CR_BOX_RETRUDE` go straight to the unload and home nothing.

**The four `G28 X Y` guards test only X (medium)**

**How likely:** not known. **You notice:** "Must home axis first" in the middle of a tool change.

`move_to_cut`, `go_to_extrude_pos`, `cut_hall_find_zero` and `break_move_to_cut` home with
`G28 X Y` only when `'x' not in homed_axes`; Y and Z are never tested (S
`BoxAction.<method>/y_unhomed*`: X homed, Y not, no `G28`). The X and Y moves that follow then
run with Y unhomed: stock kinematics refuse them with `Must home axis first`
(`kinematics/corexy.py:158-166`), so the flow raises mid-way (after `SET_LIMITS` in
`go_to_extrude_pos`); if Y counts as homed without having been homed, the moves run.
**When:** X homed and Y not, which a `G28 X`, a `SET_KINEMATIC_POSITION` or a motor-off of
one axis can leave; needs a test on a printer of when that state occurs on the K2.

<!-- end of the text -->

</details>

<details><summary>Unload can pull back the wrong slot after a restart (box_wrapper-31)</summary>

- **What you see:** Unload after a restart pulls back the highest slot that has filament at the hub, which can be the wrong
  one.
- **When:** After a fault: a restart with filament in the head and more than one slot at the hub.
- **Where:** [`box_wrapper.py:2851`](../../klipper/modules/box_wrapper.py#L2851)
- **How to mend it:** Remember the loaded slot over a restart, it is already in a file (4 lines).
- **In a program of your own:** The loaded slot is a stored fact, checked against the sensors at the start.

<!-- text: box_wrapper-31 -->

**Unloading a stuck filament retrudes the box's highest connection slot, which may be empty (medium)**

**How likely:** after a fault: a restart with filament in the extruder. **You notice:** `key848`, or an unload that
reports success although a slot is still in the way.

With `box_save.last_cmd` unknown and the extruder sensor detecting filament,
`box_retrude_material` picks `retrude_num = chr(connections_status.bit_length() - 1 + 65)`, the
highest slot whose connection sensor is set, and sends it a BUFFER retrude, while the slot it
then pulls through the extruder is the first one with both sensors set (S
`BoxAction.box_retrude_material/stuck_buffer_false_slot_c_connections_only` retrudes C,
`/stuck_two_slots` retrudes B then works on A). When that BUFFER retrude fails, the slots A-D
are walked in order: loaded ones are retruded to their material sensors, and the first slot with
only its connection sensor set builds key848 and ends the method with the last retrude's result:
`True` when a loaded slot came first (`/stuck_buffer_false_slot_c_connections_only`), else the
failed BUFFER's `False`; slots after it are left as they are. **When:** an unload after
a restart (no `last_cmd`) with filament in the extruder and more than one slot's connection
sensor set; needs a test on a printer of what the box does with a retrude of an empty slot.

<!-- end of the text -->

</details>

<details><summary>Unload after a restart is too cold for ABS, PC and PA (box_wrapper-32)</summary>

- **What you see:** Unload after a restart heats the nozzle to 220 °C whatever is in it. For ABS, PC or PA that is too cold,
  and the extruder grinds or slips.
- **When:** Always, when the printer does not remember the loaded slot.
- **Where:** [`box_wrapper.py:2836`](../../klipper/modules/box_wrapper.py#L2836)
- **How to mend it:** Use the kind that is remembered for the nozzle, or ask (3 lines).
- **In a program of your own:** Without a known material the screen asks for it before it heats.

</details>

<details><summary>The box feeds new filament against the old one (box_wrapper-33)</summary>

- **What you see:** At the automatic retry the box feeds filament again although the cut or the unload before it has failed.
  New filament runs against the old one.
- **When:** After a fault: the extruder did not take the filament.
- **Where:** [`box_wrapper.py:2775`](../../klipper/modules/box_wrapper.py#L2775)
- **How to mend it:** Stop the retry when one of its steps fails (6 lines).
- **In a program of your own:** Each step of a retry has to succeed before the next one starts.

<!-- text: box_wrapper-33 -->

**The extruder-gear retry ignores a failed cut and unload (medium)**

**How likely:** after a fault: the extruder does not take the filament from the box. **You notice:** the box feeds
again although the cut or the unload before it failed.

`extrude_process_auto_retry_process` with `'auto_retry_extruder_gear'` calls `move_to_cut()`,
`go_to_extrude_pos()` and `box_retrude_material()` and reads none of their results, then sends
EXTRUDE_PROCESS stage 0 and runs the load again (S
`BoxAction.extrude_process_auto_retry_process/gear_cut_and_retrude_false`). A cut that failed and
an unload that failed are followed by a new feed of the same slot. **When:** a load whose
stage 8 fails (the buffer stays full) on the first gear retry, `retry[3] == 0`, with the cut or
unload then failing; what the box does with a feed while the old filament is still in the path
needs a test on a printer.

<!-- end of the text -->

</details>

<details><summary>The box does not feed after a resume (box_wrapper-34)</summary>

- **What you see:** After a resume the box can stay idle and does not feed. Only a line in the log says so, or none, and the
  extruder has to pull the filament by itself.
- **When:** After a fault: the box could not be put back into print mode.
- **Where:** [`box_wrapper.py:4438`](../../klipper/modules/box_wrapper.py#L4438)
- **How to mend it:** Read the answer and pause again when it is an error (4 lines).
- **In a program of your own:** A print resumes only when the box confirms that it feeds.

<!-- text: box_wrapper-34 -->

**1.1.8.0 `error_resume_process` turns every failure of its mode repair into one warning (low)**

**How likely:** after a fault. **You notice:** a resume that leaves the box idle, with one line in the log or none.

1.1.8.0 adds a box-mode repair to the `resume_tnn is None` branch: with a `last_cmd` whose box
reads `IDLE`, it sets that box to `PRINT` (`box_wrapper.decode.md`, "1.1.8.0 delta"). The whole
block sits in `try: ... except Exception as e: logging.warning(f'An exception:{e} occurred')`,
so any exception raised in it ends as one warning line and the resume returns as before. The
`False` that a failed `communication_set_box_mode` returns goes to `ret` and is never read, so a
refused mode change is not even logged. The message has no space after the colon.

<!-- end of the text -->

</details>

<details><summary>All boxes freeze on the screen after one wrong answer (box_wrapper-35)</summary>

- **What you see:** After one wrong answer of a box nothing is asked any more. State and humidity of all boxes freeze,
  automatic drying stops, and a box that is gone is not reported, until the printer is switched off and on.
- **When:** After a fault: an answer that is too short, or a CFS Pro without a humidity reading while automatic drying looks
  at it.
- **Where:** [`box_wrapper.py:4861`](../../klipper/modules/box_wrapper.py#L4861),
  [`box_wrapper.py:2047`](../../klipper/modules/box_wrapper.py#L2047)
- **How to mend it:** Catch and log the error for each round of the loop (4 lines).
- **In a program of your own:** Each box has its own watcher that starts again after an error.

<!-- text: box_wrapper-35 -->

**One exception ends the heartbeat for good (low)**

**How likely:** not known. **You notice:** the state of the boxes no longer changes, automatic drying stops, and a box
that is gone is not reported, until a restart.

`heart_process` is one reactor callback with no `try`; any exception from a call in it leaves
it, stock `ReactorCallback` logs it, and nothing restarts it (S
`MultiColorMeterialBoxWrapper.heart_process/collaborator_raises`). Polling, auto-dry and the
timeout detection stop until restart. **When:** for example a GET_BOX_STATE reply too
short for its parser, but with a right checksum, raises `IndexError` (non-Pro: fewer than three data
bytes, `process_msg` 1537, S `BoxAction.process_msg/GET_BOX_STATE_no_mode_byte`), which reaches
the heartbeat through `send_data`; box firmware answering short needs a test on a printer. A CFS Pro that has no humidity reading does it
as well: the reading becomes `None`, and `communication_auto_dry` compares it with a number (line 2047) once the box is plugged in, has no fault and has
filament on that side. Run with stock's own module.

<!-- end of the text -->

</details>

<details><summary>A box is not watched after a load that broke off (box_wrapper-36)</summary>

- **What you see:** A box is no longer watched after a load from it broke off with an error: a lost connection is not
  reported and its drying stops, until the next load.
- **When:** After a fault: a load from this box broke off with an error.
- **Where:** [`box_wrapper.py:3171`](../../klipper/modules/box_wrapper.py#L3171)
- **How to mend it:** Switch the watch on again in every case (2 lines).
- **In a program of your own:** Watching never depends on how a command ended.

<!-- text: box_wrapper-36 -->

**`box_extrude_material` leaves the box's heartbeat off and the filament sensor armed when the load raises (low)**

**How likely:** after a fault: a load that broke off with an error. **You notice:** that box is no longer watched: a
lost connection is not reported and automatic drying stops, until the next load.

The heartbeat for the box is disabled and the filament sensor armed around
`box_extrude_material_part`, with no `try`/`finally`; when the part raises, neither is restored
(S `BoxAction.box_extrude_material/part_raises`). **When:** any exception from the part,
for example a configured `extrude_material_len_for_box` (box_wrapper-61), or a callee or reply that
raises; with the heartbeat off, that box's timeouts and auto-dry stop until something re-enables
it.

<!-- end of the text -->

</details>

<details><summary>Automatic drying ignores two of three CFS Pro (box_wrapper-38)</summary>

- **What you see:** With three CFS Pro, automatic drying looks at one of them only; the other two are never dried.
- **When:** Always, with three CFS Pro.
- **Where:** [`box_wrapper.py:2001`](../../klipper/modules/box_wrapper.py#L2001)
- **How to mend it:** Count for each box (3 lines).
- **In a program of your own:** Every box has its own clock for its questions.

<!-- text: box_wrapper-38 -->

More under box_wrapper-37.

**Auto-dry shares one interval counter across boxes and leaves a stopped bin marked running (low)**

**How likely:** at times, and only with two or more CFS-Pro boxes. **You notice:** a box is checked later than it
should be, or waits for another one that has already stopped.

`communication_auto_dry` keeps `check_minutes` on `BoxAction`, not per box, so after any box's
check the next 20 calls return at once whichever box they are for (S
`BoxAction.communication_auto_dry/waiting`, `/ac_off`). A stop (`mode == 2` with a stop reason)
sends the stop frame but leaves `running_mode` and `is_running` as they were (S
`/running_reached`); `is_running` is what other boxes test as `other_box_running`, and only a
GET_DRY_MODE reply that completes the bin (`process_msg` 1603-1626) clears it. **When:** two
or more CFS-Pro boxes; whether a stopped bin reports completion is box firmware (needs a test on
a printer).

<!-- end of the text -->

</details>

<details><summary>The dryer cannot be stopped while it reports a fault (box_wrapper-40)</summary>

- **What you see:** While the CFS Pro reports a fault of its dryer, the printer refuses to start or stop drying, on both
  sides. Usually the box has switched that side off, and the fault clears itself within half a minute. While a sensor stays
  broken, the other side cannot be stopped from the screen.
- **When:** After a fault: the dryer of a CFS Pro reports one.
- **Where:** [`box_wrapper.py:5118`](../../klipper/modules/box_wrapper.py#L5118),
  [`api_heat.c:217`](../../firmware/cfs_pro/src/app/api_heat.c#L217)
- **How to mend it:** Let the stop pass before the fault is looked at (1 line).
- **In a program of your own:** Stop always works, for every heater.

<!-- text: box_wrapper-40 -->

The command `BOX_SET_DRY_MODE` looks at `dry_status.fault_left` and `fault_right` before it looks at the mode, so it refuses the
stop like everything else (recorded with Creality's module:
`MultiColorMeterialBoxWrapper.cmd_BOX_SET_DRY_MODE/fault_left`).

The fault goes away like this: the box switches the side off (`firmware/cfs_pro/src/app/api_heat.c`, `dry_stop`) and reports
mode 0 with 0 minutes left. Klipper takes that for the end of the drying and sends "off" by itself
(`BoxAction.process_msg/GET_DRY_MODE_done_error_flag`). In the box "off" clears the faults (`dry_set`). Klipper asks for the state
every fourth round, so this takes some seconds; the time is read, not measured.

Two cases stay: a sensor that is still broken sets its fault again with each failed reading. And after a restart of Klipper
during the drying, Klipper no longer knows the time that was set and does not send its "off".

<!-- end of the text -->

</details>

<details><summary>Every change waits up to 25 s for the fan (box_wrapper-50)</summary>

- **What you see:** The fan blows for five seconds after each piece of a flush. A change with 370 mm has five pieces, so 25 s
  of it are waiting: two hours in a print with 300 such changes.
- **When:** Always, with every filament change.
- **Where:** [`box_wrapper.py:2304`](../../klipper/modules/box_wrapper.py#L2304),
  [`box_wrapper.py:2597`](../../klipper/modules/box_wrapper.py#L2597)
- **How to mend it:** Make the time a setting, and try 1 to 2 s (2 lines).
- **In a program of your own:** Measure how long a flushed piece needs to set, and do the slow steps of a change at the same
  time.

</details>

<details><summary>One print cannot use the CFS and the spool holder together (box_wrapper-73)</summary>

- **What you see:** Before a print you choose the CFS or the spool holder for the whole file. One more colour from the holder
  is not possible, and when the spool on the holder runs out, the CFS cannot go on with it, although it may hold the same
  filament.
- **When:** Always.
- **Where:** [`box_wrapper.py:4771`](../../klipper/modules/box_wrapper.py#L4771),
  [`box_wrapper.py:3589`](../../klipper/modules/box_wrapper.py#L3589),
  [`ui_screen_multi_color_printer.c:831`](../../programs/display_server/k1_horizontal_ui/ui_screen_multi_color_printer.c#L831)
- **How to mend it:** Treat the holder as a slot that is loaded by hand: stop, ask for the filament, go on (60 lines).
- **In a program of your own:** The spool holder is one more slot. At its turn the printer stops, asks you to push the
  filament in, loads it and goes on.

</details>

<details><summary>A colour cannot move to another slot once the print runs (box_wrapper-74)</summary>

- **What you see:** You choose the slot for each colour before the print. When a slot makes trouble later, the screen has no
  way to take the same filament from another one. Only the automatic refill does that, when a spool has run out.
- **When:** Always, once the print runs.
- **Where:** [`box_wrapper.py:4473`](../../klipper/modules/box_wrapper.py#L4473),
  [`box_wrapper.py:3604`](../../klipper/modules/box_wrapper.py#L3604),
  [`PrintfManager.c:669`](../../programs/master_server/Control/PrintfManager.c#L669)
- **How to mend it:** Open the page with colours and slots in a pause too (30 lines).
- **In a program of your own:** Colours and slots can be changed at any time. It holds from the next change of filament on,
  and the screen says so.

</details>

<details><summary>A file made for the CFS cuts the filament of the spool holder (box_wrapper-78)</summary>

- **What you see:** A file with Creality Print's orders for the CFS, printed from the spool holder: the knife cuts your
  filament, and the print pauses with [CY2586](../../docs/errors.md#2586), because without the CFS the place for the flush
  counts as outside the printer.
- **When:** By hand: Creality Print's start code in a printer profile of OrcaSlicer, and the spool holder chosen when
  sending. OrcaSlicer's own profile for the K2 Plus has none of these orders.
- **Where:** [`box_wrapper.py:5015`](../../klipper/modules/box_wrapper.py#L5015),
  [`box_wrapper.py:5002`](../../klipper/modules/box_wrapper.py#L5002), `virtual_sdcard.py:1295` in Creality's image
- **How to mend it:** Leave the orders out whenever the CFS is off, not only for files that name the way they change filament
  (1 line).
- **In a program of your own:** The file says where its filament comes from. If that does not fit, the printer asks before it
  starts.

<!-- text: box_wrapper-78 -->
`M8200 P` looks whether the CFS is in use, `M8200 C` (cut), `R` (pull back) and `L` (load) do not. **Tried on a PC** with
Creality's `box_wrapper` and the CFS off: `P` does nothing, `C` cuts. `P` is also the step that opens the way to the place for
the flush. Without it the file's own move to Y378 is outside the printer.

Described for a K2 Plus with 1.1.7.0 in [OrcaSlicer 18261](https://github.com/OrcaSlicer/OrcaSlicer/issues/18261). Creality
Print slices anew when you choose the spool holder, and leaves these orders out.

Klipper can leave them out by itself, from `M8200 P` to `M8200 O`, when the CFS is off. But it does so only for a file with
the line `; multicolor_method = 1`, which OrcaSlicer does not write. **Tried on a PC** with Creality's `virtual_sdcard.py`:
with that line in the start code none of the orders runs from the spool holder, without it all of them do. The line also
makes Klipper [skip each `T` line](master_server.md#a-print-can-start-with-an-empty-head), so it belongs only into a profile
whose start and change of filament both use `M8200`.
<!-- end of the text -->

</details>

<details><summary>A CFS that the print does not use can pause it (box_wrapper-88)</summary>

- **What you see:** You have two or more boxes, and one that the print does not need loses its cable or its power. The print
  pauses with [FS2831](../../docs/errors.md#2831) all the same, as if its own box were gone.
- **When:** After a fault, with two or more boxes: a loose cable or plug at a box that is not in use.
- **Where:** [`box_wrapper.py:4894`](../../klipper/modules/box_wrapper.py#L4894),
  [`box_wrapper.py:1366`](../../klipper/modules/box_wrapper.py#L1366)
- **How to mend it:** Pause only when the print still needs a slot of the lost box (5 lines).
- **In a program of your own:** A lost box is reported at once. The print pauses only when it still needs a slot of that box.

<!-- text: box_wrapper-88 -->
The heartbeat asks all boxes in turn. After five questions without an answer `timeout_process` gives FS2831 for the box, whichever
it is, and every message of the box pauses a running print.

**Tried on a PC**, a print from slot B of the first box, a second box beside it: the second one falls silent, FS2831 comes after 24
seconds and the print pauses. After OK and Resume it went on from slot B, and also after Resume alone. When the second box came back
and fell silent once more, the print ran on without a message.
<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="box_wrapper-37"></a>**With two or four CFS Pro the drying time lags behind.**
- <a name="box_wrapper-39"></a>**The remaining filament stays at an old value.** Do not trust the number while you print.
  Weigh the spool when it matters.
- <a name="box_wrapper-41"></a>**Pause and Continue of the dryer do nothing.** Use Start and Stop.
- <a name="box_wrapper-42"></a>**A running dryer counts as stopped after a restart.** Look at the box itself. Start the dryer
  again on the screen, then stop it.
- <a name="box_wrapper-43"></a>**One side's humidity mode stops drying on the other side.** Check the right side's setting
  after you changed the left one.
- <a name="box_wrapper-44"></a>**Started from the app, the dryer stays off and does not say why.** Unload that side before
  you start the dryer.
- <a name="box_wrapper-45"></a>**One box's fault blocks the dryer of another box.**
- <a name="box_wrapper-46"></a>**PC, PP, PPS and PA6-CF are dried too cool.** Dry these kinds in another dryer.
- <a name="box_wrapper-47"></a>**A missing sensor of the dryer shows as 128 °C.** Switch the printer off and on. If it stays,
  the sensor is broken.
- <a name="box_wrapper-48"></a>**Two messages name the wrong box.** Add one to the box number in "heater not plugged in".
- <a name="box_wrapper-51"></a>**Every change throws away at least 160 mm of filament.** Print several copies at once: the
  waste stays the same.
- <a name="box_wrapper-52"></a>**OrcaSlicer's flush multiplier counts twice.** Set the multiplier to 1 and change the volumes
  themselves.
- <a name="box_wrapper-53"></a>**The rest of a spool goes into the waste.** Switch on automatic refill, or change to a new
  spool before the old one ends.
- <a name="box_wrapper-54"></a>**The speed is back at 100 % after a failed change.** Set the speed again after a failed
  change.
- <a name="box_wrapper-55"></a>**The printer stays slow after a failed cut.** Switch the printer off and on when it stays
  slow after a failed cut.
- <a name="box_wrapper-56"></a>**One more question to the box every five seconds.**
- <a name="box_wrapper-57"></a>**The console fills with raw messages of the motors.**
- <a name="box_wrapper-58"></a>**Some colours give a wrong flush length.** Choose the colour on the screen, not by a console
  command.
- <a name="box_wrapper-61"></a>**Some settings break the CFS.** Leave the settings of the CFS as Creality ships them.
- <a name="box_wrapper-62"></a>**Some console commands shut Klipper down.** Try commands of the CFS in the console only when
  no print runs.
- <a name="box_wrapper-63"></a>**A damaged file of the CFS stops Klipper.** Do not edit the CFS's own files. If one is
  damaged, delete it and set the slots again on the screen.
- <a name="box_wrapper-75"></a>**After every print the filament goes back into the box.** Print several small parts in one
  job.
- <a name="box_wrapper-76"></a>**A refill leaves its mark wherever the spool ends.** For parts whose outside matters, start
  with a spool that lasts for the whole print.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>With two or four CFS Pro the drying time lags behind (box_wrapper-37)</summary>

- **What you see:** With two or four CFS Pro, the time left and the end of drying are asked every few seconds only for the
  last box. For the others the screen is up to a minute and a half behind.
- **When:** Always, with two or four CFS Pro.
- **Where:** [`box_wrapper.py:4870`](../../klipper/modules/box_wrapper.py#L4870)
- **How to mend it:** Count for each box (3 lines).
- **In a program of your own:** Every box has its own clock for its questions.

<!-- text: box_wrapper-37 -->

**With several boxes some questions never reach some of them (medium)**

**How likely:** always, with two or more boxes. **You notice:** the remaining length of a slot does not change, the dryer's time is behind,
or a CFS Pro is not dried automatically.

`heart_process` asks the boxes in turn and counts the answers of all of them together: every tenth answer brings a question for the remaining
length, every fourth one for the state of the dryer, and `communication_auto_dry` looks at every 21st call. The box that has the turn is asked. With
two boxes the tenth answer is always the second one's, and while printing the printing box comes first in the turn, so the other one is asked. Stock's own
module, 40 to 100 rounds each:

| Boxes | Remaining length asked | Dryer's state asked (CFS Pro) | Automatic drying looks at |
|---|---|---|---|
| 2 | only the second, or the one that does not print | only the second | both |
| 3 | all | all | only the first |
| 4 | only 2 and 4 | only 4 | not tried |

<!-- end of the text -->

</details>

<details><summary>The remaining filament stays at an old value (box_wrapper-39)</summary>

- **What you see:** With two CFS, the remaining length is refreshed only for the box that does not print; with four, only for
  two of them. The remaining filament on the screen stays at an old value.
- **When:** Always, with two or four boxes.
- **Where:** [`box_wrapper.py:4874`](../../klipper/modules/box_wrapper.py#L4874)
- **How to mend it:** Count for each box, and ask the printing one more often (3 lines).
- **In a program of your own:** The printing slot's length comes from the wheel and falls while it prints.

<!-- text: box_wrapper-39 -->

More under box_wrapper-37.

<!-- end of the text -->

</details>

<details><summary>Pause and Continue of the dryer do nothing (box_wrapper-41)</summary>

- **What you see:** Pause and Continue for the dryer of the CFS Pro do nothing. The dryer goes on, or stays off.
- **When:** Always.
- **Where:** [`box_wrapper.py:5192`](../../klipper/modules/box_wrapper.py#L5192)
- **How to mend it:** Send the box's own pause and continue commands, which are already in the table (6 lines).
- **In a program of your own:** Offer only buttons that do something.

<!-- text: box_wrapper-41 -->

**`BOX_PAUSE_DRY` and `BOX_CONTINUE_DRY` only log a warning (low)**

**How likely:** always. `master-server` has both commands. **You notice:** the dryer goes on, or stays off, whatever
you press.

No frame reaches the box (S `MultiColorMeterialBoxWrapper.cmd_BOX_PAUSE_DRY/plain`,
`cmd_CONTINUE_PAUSE_DRY/plain`). **When:** every use.

<!-- end of the text -->

</details>

<details><summary>A running dryer counts as stopped after a restart (box_wrapper-42)</summary>

- **What you see:** After the printer is switched on or Klipper restarts, every dryer counts as stopped although it may still
  run.
- **When:** Always, with a CFS Pro that dries during a restart.
- **Where:** [`box_wrapper.py:4829`](../../klipper/modules/box_wrapper.py#L4829)
- **How to mend it:** Ask the box after the start (4 lines).
- **In a program of your own:** The state comes from the box, not from a file.

<!-- text: box_wrapper-42 -->

**`DryRunInfo` ignores two of its arguments (low)**

**How likely:** always, at every start with a saved dryer state. **You notice:** after a restart the CFS module takes
every dryer for stopped.

`DryRunInfo(.., is_running=.., running_mode=..)` accepts both and always stores `False` and
`[0, 0]` (S `DryRunInfo.__init__/ignored_arguments`). The one caller that
passes them is `load_dry_state`.

**When:** at every load. `load_dry_state` rebuilds each `DryRunInfo` from `box_heater.json`, which
holds `is_running`, and the value is dropped (S `MultiColorMeterialBoxWrapper.load_dry_state/restore`).

**`load_dry_state` guards only the read, and drops `is_running` (low)**

**How likely:** always for the lost value; by hand for the error. **You notice:** after a restart every dryer counts
as stopped. With a damaged file the status of the boxes stops as well, because the heartbeat loads it.

A `box_heater.json` that parses but has the wrong shape raises out of `load_dry_state` with part
of it applied; the rebuilt `DryRunInfo`s lose `is_running` (S
`MultiColorMeterialBoxWrapper.load_dry_state/file_list`, `/info_null`, `/restore`).

**When:** the raise needs a `box_heater.json` of the wrong shape, which `dump_dry_state`
never writes (an edit or a format change); dropping `is_running` happens on every load.

<!-- end of the text -->

</details>

<details><summary>One side's humidity mode stops drying on the other side (box_wrapper-43)</summary>

- **What you see:** Changing the humidity mode of the left side switches off automatic drying of the right side.
- **When:** Not known: the program has the command, the button was not seen.
- **Where:** [`box_wrapper.py:5209`](../../klipper/modules/box_wrapper.py#L5209)
- **How to mend it:** Change the left side's own value (1 line).

<!-- text: box_wrapper-43 -->

**`BOX_SET_AUTO_HUMIDITY_MODE KEEP_DRY_BIN_CHOICE=1` clears the right bin's auto-dry flag (low)**

**How likely:** not known: `master-server` has the command, but the choice it sends was not seen. **You notice:** the
right bin's automatic drying is off, although you changed the left one.

6004 stores `dry_auto_right = 0`, not `humidity_auto_right`, with no `ENABLE == 1` guard unlike
the dry command (S `MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_HUMIDITY_MODE/choice1`); the
`box_heater.json` dump persists it. **When:** any sender of that choice (the app side,
needs a test on a printer).

<!-- end of the text -->

</details>

<details><summary>Started from the app, the dryer stays off and does not say why (box_wrapper-44)</summary>

- **What you see:** Drying cannot start while filament is still in the feeders of that side. On the screen the button is grey
  then, and a line says so. A start from the app or the console does nothing, and only the log says why.
- **When:** Always, with a CFS Pro, from the app or the console.
- **Where:** [`box_wrapper.py:5114`](../../klipper/modules/box_wrapper.py#L5114)
- **How to mend it:** Tell the reason on the screen (2 lines).
- **In a program of your own:** Say what has to be taken out, and offer to pull it back.

</details>

<details><summary>One box's fault blocks the dryer of another box (box_wrapper-45)</summary>

- **What you see:** A fault of the dryer is stored once for all boxes: a fault in one box keeps you from starting the dryer
  of another, or is forgotten when the next box answers.
- **When:** Rare: two or more CFS Pro, one with a fault.
- **Where:** [`box_wrapper.py:1222`](../../klipper/modules/box_wrapper.py#L1222),
  [`box_wrapper.py:5118`](../../klipper/modules/box_wrapper.py#L5118)
- **How to mend it:** Keep the fault with its box (4 lines).
- **In a program of your own:** Every box has a state of its own.

</details>

<details><summary>PC, PP, PPS and PA6-CF are dried too cool (box_wrapper-46)</summary>

- **What you see:** Automatic drying knows 13 kinds for its higher step of 45 °C. PC, PPS, PP and PA6-CF are not among them
  and are dried like PLA at 38 °C, which does next to nothing.
- **When:** Always, with these kinds in a CFS Pro.
- **Where:** [`box_wrapper.py:2023`](../../klipper/modules/box_wrapper.py#L2023)
- **How to mend it:** Take the temperature from the filament list (5 lines).
- **In a program of your own:** A drying temperature and time for each kind in the filament list, which the user can change.

</details>

<details><summary>A missing sensor of the dryer shows as 128 °C (box_wrapper-47)</summary>

- **What you see:** A wrong reading of the dryer is shown as it is, although the log says that it was set to 0: when the
  right sensor is missing, the screen shows 128 °C and Klipper's status -128 °C. A humidity can be above 100 %.
- **When:** After a fault of a sensor.
- **Where:** [`box_wrapper.py:239`](../../klipper/modules/box_wrapper.py#L239)
- **How to mend it:** One function for all four readings that knows "no reading" (4 lines).
- **In a program of your own:** A missing reading is shown as missing.

<!-- text: box_wrapper-47 -->

**`get_box_status` says it resets a bad humidity but keeps it (low)**

**How likely:** after a fault: the box has to report a humidity above 100 %. **You notice:** an impossible humidity in
the status, beside a log line that says it was set to 0.

For a humidity byte above 100 it logs `Invalid humidity value: N, set to 0` and returns the
value unchanged (`'101'`): the reset the message announces never happens
(`box_wrapper.decode.g1.md`, `get_box_status`; S `ParseData.get_box_status/humidity_101`).

**When:** whenever the box reports a humidity byte above 100.

**`get_box_status` checks the left temperature but not the right (low)**

**How likely:** after a fault: the right sensor gives no reading. **You notice:** 128 °C for the right side of the dryer on
the screen, whose program keeps the number without a sign, and -128 °C in Klipper's status and in the app.

`0x80` in the left temperature byte means "no reading" and becomes `None`; the same byte on the
right becomes `-128` (S `/temp_left_128`, `/temp_right_128`). The status then shows -128 °C
for a missing right sensor.

**When:** whenever the right sensor reports `0x80` (no reading).

<!-- end of the text -->

</details>

<details><summary>Two messages name the wrong box (box_wrapper-48)</summary>

- **What you see:** Two messages name the wrong box: "heater not plugged in" counts the boxes from 0, and the humidity error
  of the CFS shows the reading where the box's number belongs.
- **When:** After a fault.
- **Where:** [`box_wrapper.py:2076`](../../klipper/modules/box_wrapper.py#L2076),
  [`box_wrapper.py:1268`](../../klipper/modules/box_wrapper.py#L1268)
- **How to mend it:** Give both the box's number from 1 on (2 lines).
- **In a program of your own:** Messages say box 2, slot C, as printed on the box.

<!-- text: box_wrapper-48 -->

**Smaller inconsistencies (low)**

**How likely:** always, for most of them. **You notice:** at most a wrong word or number in the log or in an error
text.

- `sync_tn_data` and `clear_color_count` write the int `-1` where everything else uses `'-1'`
  (S `BoxState.sync_tn_data/no_change_color_num`, `clear_color_count/plain`).
- `cut_present` starts as `False` and holds an int after the first sensor edge.
- The fan2 halves of `save_fan`/`restore_fan` can never run: only `fan0` is looked up.
- `extrude_err_auto_retry_set` is read from the config and never used.
- `get_tn_save_data` warns with the inner-data text; the getters warn "change data"; every
  range warning says `0~3` for a test of 1..4.
- The dryer fault messages give the box number as text in key870 and key871
  (`"values":["1","R","AUTO"]`) and as a number in key872-874 (`"values":[1,"L","ACTIVE"]`)
  (S `BoxAction.process_msg/GET_BOX_STATE_pro_fault_all_bits_both`).
- `cut_hall_find_test` counts `cut_succeed_num` and `cut_return_failed` on the release
  check but prints `cut_release_succeed` and `cut_release_failed`, which never change (S
  `BoxAction.cut_hall_find_test/present`).
- key875 (`dry error, heater ac not plugged`) carries the 1-based box number from
  `process_msg` 1613 and the 0-based index from `communication_auto_dry` 2475 (S
  `BoxAction.process_msg/GET_DRY_MODE_done_ac_unplugged`, `communication_auto_dry/running_ac_off`);
  every `[DRY-*] Box N` log line is 0-based too.
- `communication_set_dry_mode` takes its timeout from `cmd_timeout['SET_BOX_MODE']`, not
  `'SET_DRY_MODE'` (both 2 s), and puts `num` before `dry_mode` in the data.
- `communication_extrude_process`'s default `trigger=''` is not a key of its `version` 0 map,
  so a call without a trigger raises `KeyError` (S `/v0_default_trigger`); `version` 0 is the
  compiled default.
- `extrusion_all_materials` 1804 passes `wait - 0.5`, a duration, to `reactor.pause`, which takes an
  absolute time (stock `reactor.py:222-241`): the pause returns at once and the `M400` after it
  does the waiting (S `BoxAction.extrusion_all_materials/sensor_drops`: `reactor.pause(12.83..)`).
- `update_Tnn_map` warns `'same_tnn_list len smaller than 2'` for an empty list only; a one-entry
  list proceeds (S `BoxAction.update_Tnn_map/one_entry`).
- `check_printing_used_material` counts two slots whose saved type and colour are both the
  never-saved `'-1'` as the same material (S `BoxAction.check_printing_used_material/never_saved`),
  and returns `None`, not `False`, when nothing matches.
- A GET_VERSION_SN reply with fewer than three data bytes puts the CRC byte into the version
  (`'1.Ì'`; S `BoxAction.process_msg/GET_VERSION_SN_short`). **When:** only if box firmware
  answers short; needs a test on a printer.

<!-- end of the text -->

</details>

<details><summary>Every change throws away at least 160 mm of filament (box_wrapper-51)</summary>

- **What you see:** A change of colour throws away at least 160 mm of filament, one of material at least 370 mm, about 0.5 g
  and 1.1 g. Smaller flush volumes in the slicer have no effect.
- **When:** Always.
- **Where:** [`box_wrapper.py:3806`](../../klipper/modules/box_wrapper.py#L3806),
  [`box_wrapper.py:3801`](../../klipper/modules/box_wrapper.py#L3801),
  [`box_wrapper.py:360`](../../klipper/modules/box_wrapper.py#L360)
- **How to mend it:** Take the slicer's number when it gives one; the minimum only without one (3 lines).
- **In a program of your own:** Flush into infill or a waste object, and learn the smallest clean flush for each pair.

</details>

<details><summary>OrcaSlicer's flush multiplier counts twice (box_wrapper-52)</summary>

- **What you see:** OrcaSlicer's multiplier for flush volumes is applied twice: at 0.3 a volume counts 9 % of what the slicer
  says, and the minimum decides.
- **When:** Always, with OrcaSlicer and a multiplier other than 1.
- **Where:** [`box_wrapper.py:3771`](../../klipper/modules/box_wrapper.py#L3771)
- **How to mend it:** Do not multiply again for files of OrcaSlicer (3 lines).
- **In a program of your own:** Read each slicer's numbers with their own meaning, tested with files of each.

<!-- text: box_wrapper-52 -->

**The slicer's flush amounts are multiplied twice (low)**

**How likely:** always, with OrcaSlicer and a multiplier other than 1. **You notice:** changing the flush volumes in the
slicer changes nothing.

`get_flush_length_from_gcode` takes the volume from the file's table, turns it into millimetres and multiplies it by the
file's `flush_multiplier`. OrcaSlicer has already multiplied the table when it writes it, and writes the multiplier too. With 0.3 a cell counts for
0.3 x 0.3 = 9 % of what it says: 700 mm3 become 26 mm, with the doubling for another material 53 mm. The minimum of 370 mm then decides every
change between two materials, and 160 mm every change of colour. Creality Print
writes its table as it is and the multiplier beside it, so its files are multiplied once. Both were read in the slicers' public
source (`append_full_config` in `GCode.cpp`).

<!-- end of the text -->

</details>

<details><summary>The rest of a spool goes into the waste (box_wrapper-53)</summary>

- **What you see:** When a change comes while the end of a spool is still in the tube, or the spool ends with refill off, the
  whole rest is pushed into the waste, 80 mm at a time and up to 3 m of it.
- **When:** Always, in these two cases.
- **Where:** [`box_wrapper.py:1504`](../../klipper/modules/box_wrapper.py#L1504),
  [`box_wrapper.py:1520`](../../klipper/modules/box_wrapper.py#L1520)
- **How to mend it:** Print the rest first when refill is off, as with refill on (10 lines).
- **In a program of your own:** Use the last metres in the print, and say before the start whether the spool is long enough.

</details>

<details><summary>The speed is back at 100 % after a failed change (box_wrapper-54)</summary>

- **What you see:** The speed set on the screen is back at 100 % after a failed filament change, also when Retry repaired it.
- **When:** After a fault.
- **Where:** [`box_wrapper.py:3942`](../../klipper/modules/box_wrapper.py#L3942)
- **How to mend it:** Restore the speed on every way out (3 lines).
- **In a program of your own:** A module never changes the user's speed setting.

<!-- text: box_wrapper-54 -->

**A failed tool change leaves `M220 S100` in force (low)**

**How likely:** after a fault. **You notice:** the speed set on the screen is back at 100 %.

`Tn_action` saves the speed limits and sends `M220 S100` at 4609; no `False` path after that
restores them (S `MultiColorMeterialBoxWrapper.Tn_action/cut_failed`) until a later successful
`Tn_action`, `flush_err_retry_process` or `error(...)` sends the saved triple.

**When:** a failed tool change whose callee built no `error` (`is_use_ending_material_flush`,
`material_change_flush`, the exits of the unload and the load that report none): nothing on `Tn_action`'s path then sends it.

**A retried tool change loses the saved speed factor (low)**

**How likely:** after a fault. **You notice:** the same: after a successful retry the speed is 100 %.

`Tnn_retry_process` reruns `Tn_action` for `cut_err`, `z_err_extrusion_all_materials_err` and
`e_err_tn_extrude_err`; its 4609 `save_printer_accel` overwrites the values the failed attempt
saved with the current ones, taken after that attempt's `M220 S100`, so the success restores
`M220 S100.0`, not the factor in force before the first attempt (S
`MultiColorMeterialBoxWrapper.Tn_action/resaves_after_failure`).

**When:** a first failure that built no `error` (whose constructor would have restored and
cleared the values), for example an ending-material flush failure recorded as
`z_err_extrusion_all_materials_err`, then `BOX_TNN_RETRY_PROCESS`.

<!-- end of the text -->

</details>

<details><summary>The printer stays slow after a failed cut (box_wrapper-55)</summary>

- **What you see:** After a failed cut, or a change before Z is homed, the printer keeps the low acceleration of that step,
  or no longer refuses moves beyond its normal limits.
- **When:** After a fault, until something sets the limits again.
- **Where:** [`box_wrapper.py:2113`](../../klipper/modules/box_wrapper.py#L2113),
  [`box_wrapper.py:2209`](../../klipper/modules/box_wrapper.py#L2209)
- **How to mend it:** Restore both limits on every way out (6 lines).
- **In a program of your own:** Limits belong to a move, not to the whole printer.

<!-- text: box_wrapper-55 -->

**`z_down` leaves the acceleration at 1000 when Z is not homed (low)**

**How likely:** at times: a tool change by hand before homing. **You notice:** the printer accelerates more slowly
than before, until something sets the limit again.

`z_down` sends `M204 S1000` first and restores the saved limit only inside its `homed_axes`
test, so with Z not homed (or when `check_and_extrude` raises) the limit stays 1000 mm/s^2
(S `BoxAction.z_down/z_not_homed`, `/check_raises`). **When:** a tool change
(`Tn_action`) or `CR_BOX_PRE_OPT_EXTRA` outside a print, with Z not homed.

**`move_to_cut` leaves `SET_LIMITS` or the cut velocity limit in force (medium)**

**How likely:** after a fault: a failed cut. Without a cutter sensor always. **You notice:** nothing at once. The
printer keeps the low acceleration of the cut, or no longer refuses moves beyond its normal limits.

The no-sensor arm sends `SET_LIMITS` and never `RESTORE_LIMITS` (S
`BoxAction.move_to_cut/no_switch_pin`); `go_to_extrude_pos` does the same. With the cutter
sensor, a `False` after key841 or a failed push or pull restores the limits but not the velocity
limit (`ACCEL=5000 ACCEL_TO_DECEL=25000` stays), and a failed first retract restores neither (S
`/switch_cycles_fail`, `/switch_push_false`, `/switch_first_retract_false`). `SET_LIMITS` widens
the X/Y travel limits past `cut_pos_x`. **When:** every cut on a printer without
`[box] switch_pin` (the board defines one), and every failed cut with it.

<!-- end of the text -->

</details>

<details><summary>One more question to the box every five seconds (box_wrapper-56)</summary>

- **What you see:** After a box reported its spool's end, one more question goes to it every five seconds, in the worst case
  until the printer is switched off.
- **When:** After a fault: the filament never leaves the hub.
- **Where:** [`box_wrapper.py:3370`](../../klipper/modules/box_wrapper.py#L3370)
- **How to mend it:** End the loop after some minutes and at the end of the print (2 lines).

<!-- text: box_wrapper-56 -->

**`filament_err_tighten_up_event` can loop until shutdown (low)**

**How likely:** after a fault: a box has reported a filament error. **You notice:** nothing; one more question to the
box every 5 s.

The callback polls every 5 s until the slot's connection sensor clears and then every 3 s until
the extruder has moved 120 mm; neither loop has a limit (S
`BoxAction.filament_err_tighten_up_event/connection_set_printing`, `/connection_clear`). Each
FILAMENT_ERR transition queues one (`send_data` 2148). **When:** a FILAMENT_ERR whose
filament never leaves the connection, or a print that stops extruding; the greenlet then stays
until shutdown, sending a sensor query every 5 s. With the heartbeat off for the box, the
second loop reads a stale sensor value (S `/released_printing_heart_off`).

<!-- end of the text -->

</details>

<details><summary>The console fills with raw messages of the motors (box_wrapper-57)</summary>

- **What you see:** Each message to a closed-loop motor and its answer are printed as raw bytes into the console, between the
  lines you want to read.
- **When:** Always, when a motor is asked during a filament change or a check.
- **Where:** [`box_wrapper.py:1395`](../../klipper/modules/box_wrapper.py#L1395)
- **How to mend it:** Write them to the log only when asked for (1 line).
- **In a program of your own:** The console shows what a person can use.

</details>

<details><summary>Some colours give a wrong flush length (box_wrapper-58)</summary>

- **What you see:** A colour with six digits and no character in front is read one digit off, and the flush is a little too
  long or too short. A colour with fewer digits gets the standard flush.
- **When:** Not known: which programs write such a colour was not seen.
- **Where:** [`box_wrapper.py:3815`](../../klipper/modules/box_wrapper.py#L3815)
- **How to mend it:** Read a colour in one function that takes both forms (4 lines).

<!-- text: box_wrapper-58 -->

**`convert_scv`/`convert_tcv` half-write the colour, and crash on tuples (low)**

**How likely:** not known: it takes a colour that is too short. **You notice:** nothing but a warning in the log; the
flush takes its standard length.

They store `r`, `g`, `b` one by one, so a failure part-way leaves the shared `rgb_t` partly
updated (`[1, 2]` leaves `(1, 2, 0)`). Their handler formats `'... %s' % cv`, which for a tuple
`cv` of length 0 or 2+ raises `TypeError` out of the method instead of returning `False`
(S `BoxAction.convert_scv/tuple_0`, `/tuple_2`; `box_wrapper.decode.g1.md`).

**When:** both callers (`MultiColorMeterialBoxWrapper.get_flush_len` and `BOX_GET_FLUSH_LEN`) pass a
list of numbers made from pairs of hex digits, so a tuple never comes. A list that is too short
comes from a saved colour with fewer than six digits; the flush then takes the length `Tn_extrude`.

**A bare `RRGGBB` colour gives a wrong flush length (low)**

**How likely:** not known. **You notice:** a flush that is a little too long or too short.

The flush chain drops the first character (it expects `#RRGGBB` or a one-character prefix), so a
bare six-digit colour gives wrong pairs and a wrong length without an error (S
`MultiColorMeterialBoxWrapper.get_flush_len/remain_colour_bare_rrggbb` `264.17` against
`260.83`, `/slot_colour_bare` `257.5`), while `BOX_GET_FLUSH_LEN` takes the bare form (S
`cmd_get_flush_len/both`). **When:** the writers named under box_wrapper-12.

<!-- end of the text -->

</details>

<details><summary>Some settings break the CFS (box_wrapper-61)</summary>

- **What you see:** Five values in the CFS's section of the configuration are accepted and then break it: loads fail, a flush
  hangs, the purge place is not used, or Klipper does not start with a message that hides the reason.
- **When:** By hand: Creality's own values are fine.
- **Where:** [`box_wrapper.py:323`](../../klipper/modules/box_wrapper.py#L323),
  [`box_wrapper.py:2539`](../../klipper/modules/box_wrapper.py#L2539)
- **How to mend it:** Check the values where they are read, with a message that names them (8 lines).
- **In a program of your own:** Every setting has a range that is checked at the start.

<!-- text: box_wrapper-61 -->

**Missing `bus` raises `TypeError` instead of the intended error (medium)**

**How likely:** by hand. Stock's configuration has it. **You notice:** Klipper does not start, and its message talks
about positional arguments and not about `bus`.

Without `bus` in `[box]`, `BoxCfg.__init__` raises stock's own `error` with one
argument: `'the bus of box is not configured, it is the name of serial_485,
such as [serial_485 serial485] and bus: serial485'`. But
`error.__init__(self, msg, gcode, reactor, stats, box_save)` needs six, so the
user gets `TypeError: __init__() takes exactly 6 positional arguments (2 given)`
and never sees the message (`box_wrapper.surface.md`, with the
traceback lines).

**`has_extrude_pos` accepts any non-negative int but only `1` counts (low)**

**How likely:** by hand. Stock sets 1. **You notice:** no message; tool changes run without the purge and wipe
positions.

`config.getint('has_extrude_pos', 0, minval=0)` has no `maxval`. `2` passes
validation and then behaves like `0`: no extrude, wipe or safe positions are
read (`surface.md`). A config with `has_extrude_pos: 2` silently runs
without the purge positions.

**`cal_flush_list` hangs with `box_need_clean_length: 0` (medium)**

**How likely:** by hand. **You notice:** Klipper stops answering in the middle of a flush, and only a restart helps.

The config allows `0` (`minval=0`), and the segment loop `while remain >= need` then never ends
on the reactor thread (`box_wrapper.decode.g2.md`, `cal_flush_list`; S
`BoxAction.cal_flush_list/need_0_over_max`, stopped by the driver's timeout, and
`/need_0_within_max`, which returns).

**When:** `box_need_clean_length: 0` in `[box]` (not in the stock board files; the board
sets 70), and then from `BOX_SHOW_FLUSH_LIST` with `FLUSH_LENGTH` above
`box_need_clean_length_max`, from `flush_material` when `[box] Tn_extrude` exceeds it, and
from `Tn_Extrude`, the flush of a tool change, when its length does.

**`find_objs` ignores `[box] bus` (low)**

**How likely:** by hand. **You notice:** Klipper shuts down at the start with `key122`.

`BoxCfg` reads and requires `[box] bus`, but `BoxAction.find_objs` looks up `'serial_485 ' +
'serial485'`, two constants (S `BoxAction.find_objs/bus_other`). **When:** a config whose
bus section is not `[serial_485 serial485]`: the lookup then fails at `klippy:ready` (key122) and
klippy shuts down (S `/serial_missing`).

**A configured `extrude_material_len_for_box` makes every load raise (low)**

**How likely:** by hand. **You notice:** every load from the CFS stops with an internal error.

`BoxCfg` reads it with `getfloat`, so a value in `[box]` is a `float`, while the compiled
default is the int `3` (`init.txt:52`, `:90`). Stage 8 passes it to
`communication_extrude_process(.., extrude=..)`, whose `parse_num_to_byte` is `bytes([x])`:
`TypeError` after the first 9 mm push (S
`BoxAction.box_extrude_material_stage8/len_for_box_float`). The exception leaves
`box_extrude_material` with the sensor gate set and the heartbeat off (box_wrapper-29, box_wrapper-36).
**When:** any `[box]` that sets the option; no board config in `1.1.7.0` does.

<!-- end of the text -->

</details>

<details><summary>Some console commands shut Klipper down (box_wrapper-62)</summary>

- **What you see:** Five console commands of the CFS shut Klipper down when they are typed alone or with a wrong value,
  instead of answering with an error.
- **When:** By hand.
- **Where:** [`box_wrapper.py:4999`](../../klipper/modules/box_wrapper.py#L4999)
- **How to mend it:** Check the values and answer with an error (12 lines).
- **In a program of your own:** A typed command can never stop the printer.

<!-- text: box_wrapper-62 -->

**Every reply to GET_FILAMENT_AND_BUFFER_STATE raises `IndexError` (low)**

**How likely:** by hand. **You notice:** Klipper shuts down after the console command.

`communication_get_filament_and_buffer_state` sends `0x08` with no data byte; the reply's `0x08`
maps to GET_FILAMENT_SENSOR_STATE (the first match in `Box_cmd`), whose arm in `process_msg`
reads the request's data byte `data_send[4]` (S
`BoxAction.communication_get_filament_and_buffer_state/wire_ok_reply`). **When:** no
function in the module calls the method. A raw `0x08` request without data, sent with
`BOX_SEND_DATA CMD=8`, meets the same arm.

**`BOX_AUTO_SET_DRY_MODE` and `BOX_SET_AUTO_HUMIDITY_MODE` with `ADDR` 0 to -3 change another box, then shut down (low)**

**How likely:** by hand. **You notice:** Klipper shuts down.

A negative index changes box 4..1's `DryRunInfo`, then `KeyError('T0')`.. raises, a shutdown
through `gcode.py:341-347`, without the dump (S
`MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_DRY_MODE/addr_0`). **When:** a sender passing
such an `ADDR`.

**`BOX_ERROR_CLEAR` cannot clear `macro_extrusion_all_materials_err` without a loaded slot (low)**

**How likely:** after a fault: an emptying of the extruder failed with no slot loaded. **You notice:** Klipper shuts
down when the error is cleared.

4999 looks up `box_save.last_cmd` unguarded, so `None` raises `KeyError: None`, a shutdown
through `gcode.py:341-347`, and the error stays set (S
`MultiColorMeterialBoxWrapper.error_clear/macro_extrusion_all_last_cmd_None`). **When:** that
error recorded while `last_cmd` is `None`. `BOX_EXTRUSION_ALL_MATERIALS` records it when it fails,
and `last_cmd` is `None` then when no slot was loaded.

**`CR_BOX_PRE_OPT_EXTRA` always ends in a shutdown (medium)**

**How likely:** by hand. **You notice:** Klipper shuts down.

5750 reads `self.boxcfg` on the wrapper, which has none, after `z_down()` and `G90` ran (S
`MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT_EXTRA/plain`); as G-code that is `key60` and a
klippy shutdown with `move_z` just set. **When:** no stock caller found.
`command grep -r -a -l CR_BOX_PRE_OPT_EXTRA` over the whole `1.1.7.0` rootfs (configs,
`master-server`, `display-server` and every other binary) finds only the closed module and the ten board
`box.cfg` files, where it is a comment (`F008_CR0CN240319C13/box.cfg:147`); `M8200` sends
`CR_BOX_PRE_OPT`, never the `_EXTRA` form (`box.cfg:158-200`), and in the closed module the name occurs
only in its registration. That leaves a print file or a console line that contains it; whether a
slicer emits it needs a test on a printer.

**`BOX_GET_FILAMENT_SENSOR_STATE` without a valid `POSITION` shuts klippy down (low)**

**How likely:** by hand: a console command that stock does not send. **You notice:** Klipper shuts down.

It sends the request, then raises (`None.lower()`, or `%x` of `None`) into a shutdown (S
`MultiColorMeterialBoxWrapper.cmd_get_filament_sensor_state/position_absent`,
`/position_unknown`). **When:** the console command without `POSITION` or with an unknown one.

<!-- end of the text -->

</details>

<details><summary>A damaged file of the CFS stops Klipper (box_wrapper-63)</summary>

- **What you see:** A damaged or edited note file of the CFS stops Klipper: at its start, at the end of a print, or it stops
  the lines with statistics in the log.
- **When:** Rare: the file was edited, or broke while Klipper ran.
- **Where:** [`box_wrapper.py:3250`](../../klipper/modules/box_wrapper.py#L3250)
- **How to mend it:** Check the file's form when it is read, and start with defaults (8 lines).
- **In a program of your own:** State files are checked when they are read, and a bad one is set aside with a message.

<!-- text: box_wrapper-63 -->

**A `tn_data.json` that is valid JSON but not an object stops `[box]` from loading (medium)**

**How likely:** by hand. **You notice:** Klipper does not start until the file is removed.

`BoxState.state_init` handles a missing, empty or corrupt file, but `[]`, `5`, `"text"` or
`null` raise `TypeError` out of `BoxState.__init__` (S `BoxState.__init__/file_list`,
`/file_number`, `/file_string`, `/file_null`), so klippy fails at config load until the file is
removed by hand.

**When:** no box writer produces such a file; it takes an edit or another process
writing it.

More under box_wrapper-42.

**`power_loss_clean` raises on an unreadable `tn_data.json` (low)**

**How likely:** after a fault: a damaged `tn_data.json`. **You notice:** Klipper shuts down at the end of the print.

When the read fails, the handler logs and the next line reads `data`, which was never set:
`UnboundLocalError` (S `BoxAction.power_loss_clean/corrupt`); `power_loss_restore` sets
`data = {}` first and does not. **When:** a corrupt `tn_data.json` (it is written without a
temporary file, see box_wrapper-26) when `BOX_END_PRINT` clears the power-loss data.

**A `stats` exception stops the statistics timer for the session (low)**

**How likely:** after a fault or by hand: a damaged `tn_data.json`. **You notice:** no more `Stats` lines in
`klippy.log`.

`generate_stats` calls every object's `stats` (`statistics_ext.py:66-71`), and Creality's reactor
logs a timer exception and leaves its waketime at `NEVER` (`reactor.py:166-172`), so no object
logs `Stats` again. Box raises `KeyError` when `box_save.last_cmd` is a name outside
`Tnn_content` (S `MultiColorMeterialBoxWrapper.stats/unknown_last`). **When:** through
`tn_data.json` only. `power_loss_restore` stores the file's `last_cmd` unchecked (S
`/restored_unknown_last`); no other writer stores a name it has not looked up. The file gets such a
name from outside, or from `box_extrude_material` while printing, which saves its `tnn` before the
lookup that then raises (S `BoxAction.box_extrude_material/unknown_tnn_printing`); its callers pass
only checked names, except `Tnn_map` values restored from the same file.

<!-- end of the text -->

</details>

<details><summary>After every print the filament goes back into the box (box_wrapper-75)</summary>

- **What you see:** At the end of a print the filament is cut and pulled back into the box. For the next print it is loaded
  and flushed again, also when that uses the same spool. Each time that costs more than a minute and about 100 mm of
  filament.
- **When:** Always, with the CFS.
- **Where:** [`box_wrapper.py:4413`](../../klipper/modules/box_wrapper.py#L4413),
  [`box_wrapper.py:2528`](../../klipper/modules/box_wrapper.py#L2528)
- **How to mend it:** Leave it in when the next file begins with the same slot, and pull it back after some minutes (25
  lines).
- **In a program of your own:** The filament stays in the head until another one is needed or the printer rests for long.

</details>

<details><summary>A refill leaves its mark wherever the spool ends (box_wrapper-76)</summary>

- **What you see:** The box notices that a spool has ended while metres of it are still in the tube. The print goes on until
  the end reaches the head and stops there at once, also in the middle of an outer wall. The stop leaves a mark.
- **When:** Always, with automatic refill.
- **Where:** [`box_wrapper.py:1807`](../../klipper/modules/box_wrapper.py#L1807), `printer.cfg:166` in Creality's image
- **How to mend it:** Remember that the spool has ended and stop at the next inner line or layer (30 lines).
- **In a program of your own:** The change waits for the infill of the layer in which the tube runs empty. The box has told
  of the end long before.

</details>

</details>

## Harmless

- <a name="box_wrapper-59"></a>**Unknown filament is flushed at 220 °C at most.**
- <a name="box_wrapper-60"></a>**A value in the command for flushing by hand has no effect.**
- <a name="box_wrapper-64"></a>**A short answer of a box is misread.**
- <a name="box_wrapper-65"></a>**Commands and settings without an effect.**
- <a name="box_wrapper-66"></a>**A factory command that nothing understands.**
- <a name="box_wrapper-67"></a>**Safeguards that cannot work.**
- <a name="box_wrapper-68"></a>**Without a filament sensor nothing is loaded.**
- <a name="box_wrapper-69"></a>**The cutter's calibration can run past its end.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Unknown filament is flushed at 220 °C at most (box_wrapper-59)</summary>

- **What you see:** The limit for the flush temperature is 220 °C when a slot's filament is not in the list or has none
  there, which can be lower than the old filament needs.
- **When:** At times: filament the list does not know.
- **Where:** [`box_wrapper.py:2396`](../../klipper/modules/box_wrapper.py#L2396)
- **How to mend it:** Use the print temperature as limit then (2 lines).

<!-- text: box_wrapper-59 -->

**`get_flush_temp` and `get_flush_max_temp` ignore `last_tnn` and fail before a material is set (medium)**

**How likely:** always, for the ignored argument; the failure never happens in stock. **You notice:** nothing.

Both read the previous material from `self.remain_material.type`, never from their `last_tnn`
argument; `remain_material` is `None` after init, so they raise `AttributeError` until something
sets it (S `BoxAction.get_flush_temp/no_remain_material`).

**When:** ignoring `last_tnn` happens on every flush. The failure before a material is set is never
reached in stock: `material_change_flush` reads `remain_material` in `get_flush_len` first and
raises there (S `MultiColorMeterialBoxWrapper.material_change_flush/remain_unbound`,
`/before_ready`); after `klippy:ready`, `remain_material` is the rack's `RemainMaterial`
(`BoxAction.find_objs` 1293; a missing rack fails the ready handler), and the G-code commands
that reach it are held back until ready (`gcode.py:173-189`, `220-222`). The other two callers,
`box_retrude_material` 3487 and `box_extrude_material` 3701, also run only from G-code commands of
the box, directly or through the T-command of `material_auto_refill`.

**The "max temperature" fallback is the target temperature (low)**

**How likely:** at times: whenever the material of a slot is not in the database, or stands there without a
temperature. **You notice:** a flush that can be cooler than the old material needs; a material that needs more is
changed too cold, which can grind or clog.

`get_material_target_max_temp` returns `Tn_extrude_temp` (220 by default) whenever the
database has no entry, so `get_flush_max_temp` can report a maximum below the material's real
one (S `BoxAction.get_flush_max_temp/unknown_last`: `(220, 240, 240)`).

**When:** whenever the database has no entry for the slot type (third-party filament,
an unknown RFID type).

<!-- end of the text -->

</details>

<details><summary>A value in the command for flushing by hand has no effect (box_wrapper-60)</summary>

- **What you see:** The number for each piece of a flush in the command for flushing by hand has no effect: it lands in the
  place of the highest temperature.
- **When:** Always, when that command is used.
- **Where:** [`box_wrapper.py:3708`](../../klipper/modules/box_wrapper.py#L3708),
  [`box_wrapper.py:4644`](../../klipper/modules/box_wrapper.py#L4644)
- **How to mend it:** Name the values in the call (2 lines).

<!-- text: box_wrapper-60 -->

**`BOX_MATERIAL_FLUSH` and `BOX_TN_EXTRUDE` pass the percent list as `max_temp` (low)**

**How likely:** always, when they are used. `box.cfg` and `master-server` use the first one. **You notice:** `PERCENT`
has no effect.

`material_flush(length, velocity, temp, percent)` at 4329 and `Tn_Extrude(Tn_extrude,
Tn_extrude_velocity, Tn_extrude_temp, Tn_extrude_percent)` at 5358 pass four positional
arguments against `(.., temp, max_temp, percent, tnn)` (S
`MultiColorMeterialBoxWrapper.cmd_material_flush/all_given`, `cmd_Tn_Extrude/plain`). In
`BOX_MATERIAL_FLUSH` an out-of-range `LEN` or `TEMP` also arrives as `None` (S
`cmd_material_flush/len_out_of_range`). `Tn_Extrude` reads `max_temp` only
when it flushes from a slot, and these commands name none. So the list is never used, and the whole
length goes out in one piece at the first speed.
**When:** every use of the two commands.

<!-- end of the text -->

</details>

<details><summary>A short answer of a box is misread (box_wrapper-64)</summary>

- **What you see:** Answers of a box are read at fixed places without looking at their length. A short answer gives a wrong
  length or kind instead of an error.
- **When:** Not known: a box would have to answer short.
- **Where:** [`box_wrapper.py:299`](../../klipper/modules/box_wrapper.py#L299)
- **How to mend it:** Check the length for each kind of answer (10 lines).
- **In a program of your own:** One decoder for each message, which knows its length.

<!-- text: box_wrapper-64 -->

**Frame parsers read the CRC as data (low)**

**How likely:** not known. **You notice:** a wrong material code, remaining length or wheel reading.

The parsers trust the LEN byte and fixed offsets. `get_rfid` scans up to and including the CRC,
so a CRC of `0x3b` (`;`) ends an RFID value (S `ParseData.get_rfid/no_semicolon_crc_3b`);
`get_remain_len` on a frame with fewer data bytes than slots returns the CRC as a remaining
length (`'204'` for `0xcc`, S `/one_data_byte_slots_a_b`); `get_measuring_wheel` folds the CRC
into the float on a three-byte payload (S `/three_data_bytes`).

**When:** a frame with a right checksum that carries fewer data bytes than the parser assumes, so
a box that answers short; needs a test on a printer.

<!-- end of the text -->

</details>

<details><summary>Commands and settings without an effect (box_wrapper-65)</summary>

- **What you see:** Two commands store or change nothing, one setting and one enumeration are never used, and two filaments
  that were never named count as the same.
- **When:** By hand, or never.
- **Where:** [`box_wrapper.py:4519`](../../klipper/modules/box_wrapper.py#L4519),
  [`box_wrapper.py:4534`](../../klipper/modules/box_wrapper.py#L4534)
- **How to mend it:** Remove them (20 lines).

<!-- text: box_wrapper-65 -->

**Missing `tn_data.json` logs at `ERROR` on a fresh start (cosmetic)**

**How likely:** always, at the first start. **You notice:** one ERROR line in `klippy.log`, and nothing else.

`BoxState.__init__` logs `[Errno 2] No such file or directory:
'/mnt/UDISK/creality/userdata/box/tn_data.json'` at `ERROR` whenever the file is
absent, the normal first-boot state, and falls back to defaults (`init.txt`).

**`DryRunInfo.__repr__` text is malformed (cosmetic)**

**How likely:** always. **You notice:** an odd line in the log.

`is_running:False` uses a colon, and the closing `)` comes before `, running_mode=[0, 0]`
(S `DryRunInfo.__repr__/fresh`).

**`BOX_EXTRUDE_PROCESS` with `version: 1` passes `STAGE` as `trigger` (low)**

**How likely:** by hand: a console command that stock does not send. **You notice:** `STAGE` has no effect.

It leaves `stage` at `2` (S `MultiColorMeterialBoxWrapper.cmd_extrude_process/version_1_stage`:
`communication_extrude_process(1, 'A', 3)`). **When:** every use on the board
(`box.cfg:42`, `version: 1`).

**`BOX_MODIFY_TN_INNER_DATA` can never store anything (low)**

**How likely:** by hand: a console command that stock does not send. **You notice:** the value is not stored.

It does not pass `subpart`, and `modify_Tn_inner_data` rejects `None` (S
`MultiColorMeterialBoxWrapper.cmd_modify_Tn_inner_data/filament_sensor`). **When:** every use.

More under box_wrapper-48.

**Duplicates and names (cosmetic)**

**How likely:** always. **You notice:** nothing.

- `BoxState.save_parts` lists `'last_cmd'` twice: `['base_data', 'last_cmd',
  'enable', 'tnn_map', 'last_cmd']` (`init.txt`).
- `BoxProtol.RetrudeStage` and `ExtrudeStage` hold aliases
  (`RETRUDE_STAGE_4 = 1` equals `RETRUDE_STAGE_2`; `EXTRUDE_STAGE_5 = 4` equals
  `EXTRUDE_STAGE_2`; `EXTRUDE_STAGE_7 = 6` equals `EXTRUDE_STAGE_4`;
  `surface.txt`). They are literal constants in the source, and nothing uses the stage enums:
  no method, and no other file of the stock tree, references them
  (`box_wrapper.decode.g1.md`, module level). Harmless.
- `CMD_POS = 4` is assigned twice at module level, lines 241 and 1188, same value.
- `process_msg` saves each RFID part twice: `modify_Tn_data` already calls
  `modify_tn_save_data`, and the next line calls it again with the same arguments (in memory;
  the file is written by the queued `update_tn_save_data`). Harmless.
- `BOX_AUTO_SET_DRY_MODE` is handled by `cmd_BOX_SET_AUTO_DRY_MODE`, and
  `BOX_CONTINUE_DRY` by `cmd_CONTINUE_PAUSE_DRY` (`init.txt`).
- Misspelt names that are part of the surface: `BoxProtol`,
  `MultiColorMeterialBoxWrapper`, `get_status(self, eventime)`.

<!-- end of the text -->

</details>

<details><summary>A factory command that nothing understands (box_wrapper-66)</summary>

- **What you see:** The screen can send a command for a factory mode of the CFS that no part of Klipper knows.
- **When:** Never seen.
- **Where:**
  [`ui_Screen_MachineCFSModeSwitch.c:198`](../../programs/display_server/k1_horizontal_ui/ui_Screen_MachineCFSModeSwitch.c#L198)
- **How to mend it:** Remove it from the screen (1 line).

<!-- text: box_wrapper-66 -->

**Events and commands without a counterpart (low)**

**How likely:** not known: nobody has seen the screen send the command. **You notice:** nothing, or an unknown-command
line in the console.

- `box:ready` is sent from `MultiColorMeterialBoxWrapper.find_objs`, but nothing
  in the stock tree or the other closed modules registers a handler.
- The screen app `/usr/bin/display-server` carries the gcode string
  `BOX_SET_FACTORY_MODE MODE=` (`strings`, next to `BOX_MOVE_TO_SAFE_POS` and
  `BOX_CUT_MATERIAL`). No `1.1.7.0` module registers that command, no macro
  defines it, and no klippy file or closed module contains it. *Inference*: if the screen
  sends it, klippy answers with an unknown-command error.

<!-- end of the text -->

</details>

<details><summary>Safeguards that cannot work (box_wrapper-67)</summary>

- **What you see:** Some internal safeguards cannot work as written: the handler for the CFS's own errors, the check that
  keeps preloading off during a print, and the reset of the speed.
- **When:** Never with Creality's own files.
- **Where:** [`box_wrapper.py:78`](../../klipper/modules/box_wrapper.py#L78)
- **How to mend it:** Remove them or repair them (6 lines).

<!-- text: box_wrapper-67 -->

**`restore_printer_accel` can send `M220 SNone` (low)**

**How likely:** never in stock. **You notice:** nothing.

It tests `max_velocity` and `max_accel` but not `speed_factor`; with no factor saved it sends
`M220 SNone` after `G0 F..` and `M204 ..`, stock `M220` rejects that, and the saved values are
not cleared (S `BoxSave.restore_printer_accel/speed_factor_none`, `/script_raises`).

**When:** a `save_printer_accel` call with `speed_factor=None` stores velocity and
acceleration, then raises before it stores the factor, which stays `None` after init or a
restore (S `BoxSave.save_printer_accel/speed_factor_none`); the next restore sends `M220 SNone`.
Not reachable in `1.1.7.0`: `save_printer_accel` gets `gcode_move.speed_factor`, which stock
`gcode_move.py` stores as a float only (`:54`, `:364`, `:550`, `:753`). Among the closed modules only
`box_wrapper` and `motor_control_wrapper` name `speed_factor`: every box store targets
`box_save`, and `motor_control_wrapper` only reads it (S
`MultiColorMeterialBoxWrapper.Tn_action/change` shows `M220 S100.0`).

**`communication_set_pre_loading` blocks only the `False` object while printing (low)**

**How likely:** never in stock. **You notice:** nothing.

The print guard is `(printing or paused) and force is False`, an identity test, so `force=0`,
`None` or `''` still send SET_PRE_LOADING (pre-loading motors) while printing or paused (S
`BoxAction.communication_set_pre_loading/printing_force_0`, `/printing_force_none`).
**When:** no caller passes such a value. `BOX_START_PRINT` and `BOX_END_PRINT` pass `True`;
`BOX_FIRST_POWER_ON_PRELOAD`, `BOX_SET_PRE_LOADING` and `get_connect_state` leave it at `False`.

**`BoxError.handle_event` cannot run as registered (low)**

**How likely:** never in stock. **You notice:** nothing.

`__init__` registers `box:command_error` with `partial(self.error.handle_event, self)`; stock
`gcode.py:259`, `:328` send `e.handle_event_name` with no parameters when a G-code command raises a
`ModuleCommandError`, so every send raises `TypeError: handle_event() takes exactly 3 positional
arguments (1 given)` (S `BoxError.handle_event/as_registered`); with two parameters it reaches
`AttributeError: .. 'message'` (S `/as_registered_two_params`).

**When:** latent. The trigger is a `BoxError` raised inside a G-code command; `1.1.7.0`
raises none (the closed module's only `Raise` sites are `BoxCfg.__init__` 467 and 506, and no other stock
file names `BoxError`).

<!-- end of the text -->

</details>

<details><summary>Without a filament sensor nothing is loaded (box_wrapper-68)</summary>

- **What you see:** Without a filament sensor in the configuration the CFS loads nothing, says nothing, and empties three
  metres of filament each time.
- **When:** By hand: Creality's configuration has the sensor.
- **Where:** [`box_wrapper.py:5042`](../../klipper/modules/box_wrapper.py#L5042)
- **How to mend it:** Refuse to start without the sensor (2 lines).

<!-- text: box_wrapper-68 -->

**`CR_BOX_EXTRUDE` does nothing without a filament sensor configured (low)**

**How likely:** by hand. Stock's configuration has the sensor. **You notice:** nothing is loaded, and there is no
message.

`get_filament_sensor_detect()` is `True` when there is no sensor, and 5794 then returns (S
`MultiColorMeterialBoxWrapper.cmd_CR_BOX_EXTRUDE/sensor_true`). **When:** a `[box]` without
`filament_sensor` (the board sets one).

**`extrusion_all_materials` always runs 38 passes without a sensor object (low)**

**How likely:** by hand. Stock's configuration has the sensor. **You notice:** three metres of filament are pushed
out.

The loop ends one pass after `get_filament_sensor_detect()` returns the `False` object, or at
`max_tube_length` (3000: 38 passes of 80 mm, 3040 mm) (S
`BoxAction.extrusion_all_materials/sensor_drops`, `/no_sensor_full_length`).
`get_filament_sensor_detect` returns `True` when no sensor object is bound, so then every run
extrudes 3040 mm, with a wipe and `go_to_extrude_pos` per pass. **When:** a `[box]` without
`filament_sensor` (the board sets one).

<!-- end of the text -->

</details>

<details><summary>The cutter's calibration can run past its end (box_wrapper-69)</summary>

- **What you see:** The calibration of the cutter's zero point can run X past its end, stop with an error, and leave the
  printer in relative mode.
- **When:** By hand: Creality's programs do not send this command.
- **Where:** [`box_wrapper.py:2263`](../../klipper/modules/box_wrapper.py#L2263)
- **How to mend it:** Stop at the limit and restore the mode (4 lines).

<!-- text: box_wrapper-69 -->

**`cut_hall_find_zero` steps X past `cut_pos_x` and can leave relative mode (low)**

**How likely:** by hand: a console command that stock does not send. **You notice:** the calibration stops with an
error, and the moves after it end in the wrong place.

After `G1 X-3` it takes up to 50 relative steps of -0.1 mm while the cutter reads detected (S
`BoxAction.cut_hall_find_zero/never_released`: X -3 to -8). On the board `stepper_x.position_min`
is `cut_pos_x`, -6.5, so without `SET_LIMITS` in force the 36th step's `G1` raises in stock
kinematics, between `G91` and `G90`: relative mode stays on (as the Z helpers). **When:**
`BOX_CUT_HALL_ZERO` with a cutter sensor that does not release within 3.5 mm.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

How the folded texts are written: [the marks](README.md#the-marks). Their paths begin in `notes/`. The notes on the code are
in `box_wrapper.decode.g1.md` to `g5.md`, the calls recorded from Creality's module (the letter S and a name) in
`box_wrapper.drive.g1.txt` to `g5.txt`. A number after a method's name is the line in Creality's own source, as its error
messages give it. "Stock" is Creality's version.

An error that is not a G-code error, raised while a command runs, shuts Klipper down with `key60` "Internal error on command"
(`gcode.py:341-347`). Many of the texts end that way.

<details><summary>Small improvements</summary>

- **Report config errors through klippy's config error.** The `bus` check
  should raise `config.error` with its message (box_wrapper-61).
- **Make `has_extrude_pos` a boolean** (`getboolean`), so only valid values
  pass; stock reads any value but 1 back as `0` (S `BoxCfg.__init__/has_extrude_pos_2`).
- **Write state files atomically** (temporary file and rename), and never replace a file
  whose read failed with a one-key object.
- **Validate a loaded `tn_data.json`** and fall back to defaults for any non-object, as for a
  corrupt one.
- **Load the material database once** and on change, instead of on every reader call.
- **Bound `cal_flush_list`'s step** (`box_need_clean_length` above 0).
- **Use the `last_tnn` the flush helpers are given**, and a real maximum as the max-temperature
  fallback.
- **Log a missing state file at `INFO`** and say that defaults are used; first
  boot is not an error.
- **Drop the unused stage enums** (`BoxProtol.RetrudeStage`, `ExtrudeStage`): nothing reads
  them.
- **Parse a frame against its own length.** Check LEN against the bytes a parser reads, and
  stop RFID scans before the CRC, so a short or odd frame is rejected instead of misread.
- **Apply or drop the humidity reset, and give the right temperature the same `0x80` test** as
  the left one.
- **Build the `BoxStatus` namedtuple once** at import, not on every status frame
  (`get_box_status` creates a class per call).
- **Write the colour as one unit, and log with `%r`**, so a bad colour leaves the old value
  intact and the handler cannot raise.
- **Let `DryRunInfo` honour `is_running` and `running_mode`**, or remove them from its
  signature.
- **Handle or drop `box:ready`, and either implement or reject
  `BOX_SET_FACTORY_MODE`** between the box module and the screen.

</details>

<details><summary>Ideas for a module of your own</summary>

- **One explicit source of truth for axis limits.** `stepper.py:367-373` sets
  `stepper_x.position_min` to `box.box_action.boxcfg.cut_pos_x` inside
  `except Exception: logging.exception`. The stock board comments `cut_pos_x`
  out (`box.cfg:15`), so the compiled `-6.5` replaces `printer.cfg`'s `-10`
  silently, and so does a measured value in `SAVE_CONFIG`. Any failure keeps the other value
  with only a log line (`surface.md`, contract). A firmware of its own should
  derive the X travel range in one place, from one declared input, and refuse
  to start on a conflict. Motion-critical.
- **One owner for the CFS state files.** `tn_data.json` is read by
  `BoxState.__init__` and also opened directly by `gcode_move.py:626-634` and
  `virtual_sdcard.py:300-306` through `box.box_state.tn_save_data_path`.
  `material_database.json` is shared with `filament_rack_wrapper`, and further
  files sit under `/mnt/UDISK/creality/userdata/` (`surface.md`, file-backed
  state). One service that owns them, with an API instead of shared paths,
  removes read-while-write races and format drift.
- **No reach-in from other modules.** Stock klippy files read and write
  `box_state.is_continue_print`, `need_update_power_loss_info`,
  `box_action.box_state.Tn_data["enable"]` (`surface.md`, consumers), and
  `motor_control_wrapper` drives motor frames through `box.box_action`. A
  published interface (status plus commands) would let the CFS logic change
  without breaking five other modules.
- **Table-driven tool commands.** 32 `T*` commands are closures from
  `generate_Tnn_func` / `generate_Tn_func`, plus 60 `auto_get_rfid_*` closures
  per instance (`init.txt`). A tool map and one dispatcher do the same with a
  visible table.
- **Screen and cloud see the CFS through status only.** `display-server`,
  `master-server`, `app-server` and `web-server` read status keys such as
  `material_bin_status`, which is absent from the status here (`surface.md`,
  `get_status`; *inference*: dropped for a non-Pro box). A versioned status schema would let a display
  know which keys exist for which hardware.
- **Errors that do not move the machine.** `error.__init__`, the constructor of the exception
  box raises, runs G-code before the `raise`: a relative Z move and `BOX_MOVE_TO_SAFE_POS`
  when `move_z` is set, the saved speed and acceleration limits, `M104 S140` and
  `BOX_MOVE_TO_SAFE_POS` when paused, `PAUSE` and `M400` when printing; it also suppresses a
  repeated message by string equality, except `key890` (`box_wrapper.decode.g1.md`,
  `error`). Reporting and recovery should be separate steps, the recovery explicit and
  sequenced by the caller. Target: native Klipper (an error path that pause_resume owns).
- **One frame decoder.** Each `ParseData` method re-derives offsets from `DATA_POS`, `LEN_POS`
  and the module globals, with no length checks. A single typed decoder per response type
  (one struct per command) removes the offset arithmetic and the CRC misreads. Target: Rust,
  next to the RS485 queue.
- **One state model for the CFS.** `Tn_data`, `tn_save_data`, `tn_data.json`, the file `enable`
  and the in-memory `enable` drift apart (the file's `enable` never reaches memory), and
  other modules read either. One owner with a schema, loaded and saved in one place, and status
  derived from it. Target: Rust (a CFS service the display software can talk to).
- **Limits as state, not commands.** `set_flushing_sign`/`reset_flushing_sign` widen and restore
  the X/Y limits by G-code (`SET_LIMITS`/`RESTORE_LIMITS`) and a file nobody writes triggers a
  `FORCE_MOVE` on `G28` (`box_wrapper.decode.g2.md`). A flush-area mode the kinematics know
  about, entered and left explicitly, would make the limits auditable. Target: native Klipper.

</details>
