# The touch screen: known issues

`display-server` is the program on the touch screen. This is how Creality's version behaves.

**Worth knowing first:**

<!-- first: master-server-2 display-server-6 display-server-31 display-server-32 display-server-4 -->
1. [The stop button can take minutes, or do nothing at
   all](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all). Use the emergency stop in Fluidd on port
   4408, or switch the printer off.
2. [Many faults show only "Unknown exception"](#display-server-6). Look the number up in
   [docs/errors.md](../../docs/errors.md).
3. [The wrong file can be printed when files arrive at that
   moment](#the-wrong-file-can-be-printed-when-files-arrive-at-that-moment). Wait a few seconds after you have sent files.
   Compare the name on the home page when the print starts.
4. [Delete can remove other files than the ones you marked](#display-server-32). Look at the marked names once more before
   you press Delete.
5. [Filament can be pushed with a nozzle that is too cold for it](#display-server-4). Heat the nozzle to the material's own
   temperature first.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: display-server -->

## These can cost you a print

They happen without any fault.

### The wrong file can be printed when files arrive at that moment

- **What you see:** The wrong file can be printed. The screen starts a print by the number of the file in its list, and the
  list can be sorted anew behind the open page, so the number then means another file.
- **When:** Rare: files arrive on the printer, and you open one on the screen within the next five seconds.
- **What to do:** Wait a few seconds after you have sent files. Compare the name on the home page when the print starts.

<details><summary>For programmers: display-server-31</summary>

- **Where:** [`ui_screen_FileManage.c:1640`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1640),
  [`ServerMessage.c:3610`](../../programs/display_server/Message/ServerMessage.c#L3610),
  [`ServerMessage.c:3249`](../../programs/display_server/Message/ServerMessage.c#L3249)
- **How to mend it:** Start by the path instead of the number (10 lines).
- **In a program of your own:** A print is started by the file itself, never by its place in a list.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="display-server-3"></a>**Moving by hand during a pause can hit the part.** Lower the bed before you move the head
  during a pause.
- <a name="display-server-4"></a>**Filament can be pushed with a nozzle that is too cold for it.** Heat the nozzle to the
  material's own temperature first.
- <a name="display-server-5"></a>**A button does nothing and the screen does not say why.** When a button does nothing twice,
  look in Fluidd, or switch the printer off and on.
- <a name="display-server-6"></a>**Many faults show only "Unknown exception".** Look the number up in
  [docs/errors.md](../../docs/errors.md).
- <a name="display-server-32"></a>**Delete can remove other files than the ones you marked.** Look at the marked names once
  more before you press Delete.
- <a name="display-server-33"></a>**When two faults come together, only one is shown.** Look in the console of Fluidd: it has
  every message in its order.
- <a name="display-server-39"></a>**An object with a long name is still printed although left out.** Leave it out in Fluidd,
  or give your models short names.
- <a name="display-server-51"></a>**The self-check waits for ever when nozzle or bed stay cold.** When the page has not moved
  for five minutes, switch the printer off and look at the cables of nozzle and bed.
- <a name="display-server-40"></a>**A required update blocks the screen until you accept it.** Take the printer off the
  network before you switch it on. Fluidd works all the same.
- <a name="display-server-45"></a>**Security: unchecked texts in the program of the screen.** Switch the printer off and on
  when the screen stays dead.
- <a name="display-server-46"></a>**Security: the log of the screen holds the Wi-Fi password.** Give no exported log to
  people you do not trust. If you did, change the password of your Wi-Fi.
- <a name="display-server-47"></a>**Security: the same root password on every printer.** Switch root access off when you do
  not need it.
- <a name="display-server-54"></a>**The factory's board test deletes your settings.** Keep a copy of printer.cfg on your PC.
  Fluidd can download it.
- <a name="display-server-59"></a>**The temperatures of a slot can be seen, but not changed.** Take the entry of the list
  whose temperatures come nearest to those on your spool.
- <a name="display-server-60"></a>**Nothing tells you how crooked the bed is.** Open Fluidd in a browser: its page Tune shows
  the measured bed. Level the screws there until the colours are nearly the same.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Moving by hand during a pause can hit the part (display-server-3)</summary>

- **What you see:** While a print is paused you can move the head and the bed by hand. Nothing says that the printed part may
  stand in the way.
- **When:** A print is paused and somebody presses X, Y or Z.
- **Where:** [`ui_screen_AxisMove.c:3647`](../../programs/display_server/k1_horizontal_ui/ui_screen_AxisMove.c#L3647)
- **How to mend it:** Lower the bed first, or ask (10 lines).
- **In a program of your own:** During a pause only moves away from the part are offered.

</details>

<details><summary>Filament can be pushed with a nozzle that is too cold for it (display-server-4)</summary>

- **What you see:** The buttons for pushing and pulling filament work from 170 °C on, whatever is loaded. Most materials
  other than PLA are still hard then, and the gear grinds into them.
- **When:** At times: buttons E while the nozzle is too cold for the material.
- **Where:** [`ui_screen_AxisMove.c:600`](../../programs/display_server/k1_horizontal_ui/ui_screen_AxisMove.c#L600)
- **How to mend it:** Take the limit from the loaded material (10 lines).
- **In a program of your own:** The limit comes from the loaded material.

</details>

<details><summary>A button does nothing and the screen does not say why (display-server-5)</summary>

- **What you see:** An order from the screen is thrown away when the main program does not take it. The screen says nothing,
  only its log has a line.
- **When:** After a fault: the main program hangs or is gone.
- **Where:** [`ServerMessage.c:4125`](../../programs/display_server/Message/ServerMessage.c#L4125)
- **How to mend it:** Show a message when sending fails (5 lines).
- **In a program of your own:** Every order gets an answer, and the screen shows when none comes.

</details>

<details><summary>Many faults show only "Unknown exception" (display-server-6)</summary>

- **What you see:** More than half of the faults that Klipper can report show "Unknown exception" instead of a text.
- **When:** After a fault, always for these numbers.
- **Where:** [`ui_Screen_Widgets.c:4399`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L4399)
- **How to mend it:** Texts for the missing numbers (a table).
- **In a program of your own:** Every fault has a text and says what to do.

</details>

<details><summary>Delete can remove other files than the ones you marked (display-server-32)</summary>

- **What you see:** The marks for deleting and copying belong to the place in the list, not to the file. When a file arrives
  while you mark, the list is drawn anew from its first page and the marks stay. Delete then removes what stands there now,
  and it never asks.
- **When:** At times: a file arrives, is deleted elsewhere, or spools change while files are marked.
- **Where:** [`ui_screen_FileManage.c:1678`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1678),
  [`ui_screen_FileManage.c:1284`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1284),
  [`ui_screen_FileManage.c:1145`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1145),
  [`ui_custom_file_entry.c:181`](../../programs/display_server/k1_horizontal_ui/ui_custom_file_entry.c#L181),
  [`ui_screen_SubDir.c:841`](../../programs/display_server/k1_horizontal_ui/ui_screen_SubDir.c#L841)
- **How to mend it:** Take the marks away when a new list comes (3 lines), and ask before deleting (5 lines).
- **In a program of your own:** A mark belongs to the file, and deleting asks once, with the names.

</details>

<details><summary>When two faults come together, only one is shown (display-server-33)</summary>

- **What you see:** The screen shows one fault at a time. A heavier or equal fault takes the place of the one before, a
  lighter one is not shown at all, and none comes back later. What you read is often the last fault, not the cause.
- **When:** After a fault, when a second one follows.
- **Where:** [`ui_Screen_Widgets.c:3004`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3004),
  [`ui_Screen_Widgets.c:3008`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3008)
- **How to mend it:** Keep a list and show the next one after OK (30 lines).
- **In a program of your own:** All open faults stand in one list, the first one on top.

</details>

<details><summary>An object with a long name is still printed although left out (display-server-39)</summary>

- **What you see:** An object with a name of more than 63 letters cannot be left out on the screen. The name is cut, the
  printer does not know the short one and says nothing. The screen then shows the object as left out, but it is still
  printed.
- **When:** Always, with such names; the slicer makes them out of the name of the model.
- **Where:**
  [`ui_Screen_ExcludeObject.c:678`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ExcludeObject.c#L678),
  [`ui_Screen_ExcludeObject.c:873`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ExcludeObject.c#L873)
- **How to mend it:** Send the number of the object or its whole name (5 lines).
- **In a program of your own:** Every order for an object uses its whole name, and an unknown name is refused aloud.

</details>

<details><summary>The self-check waits for ever when nozzle or bed stay cold (display-server-51)</summary>

- **What you see:** The check of nozzle and bed in the first start ends only when it succeeds. When one of them does not get
  warm, Klipper switches the heaters off after a minute or two and reports a fault, but the page itself waits for ever.
- **When:** After a fault, in the first start of a new printer or after a factory reset: a broken heater, sensor or cable.
- **Where:** [`ui_Screen_SelftestAll.c:322`](../../programs/display_server/k1_horizontal_ui/ui_Screen_SelftestAll.c#L322),
  [`ui_Screen_SelftestAll.c:350`](../../programs/display_server/k1_horizontal_ui/ui_Screen_SelftestAll.c#L350)
- **How to mend it:** A cross after three minutes without a rise (6 lines).
- **In a program of your own:** Every check has a time limit and names what it found.

</details>

<details><summary>A required update blocks the screen until you accept it (display-server-40)</summary>

- **What you see:** An update that Creality marks as required cannot be put off: the window has no button to close it and
  lies over the whole screen. It goes away by itself only after three failed tries, and comes back a day later.
- **When:** At times: at rest, with a network, when Creality marks an update so.
- **Where:**
  [`ui_Screen_Updateversion.c:1611`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Updateversion.c#L1611),
  [`ui_Screen_Updateversion.c:955`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Updateversion.c#L955)
- **How to mend it:** Leave the button in place (1 line).
- **In a program of your own:** You decide when an update is made, always.

</details>

<details><summary>Security: unchecked texts in the program of the screen (display-server-45)</summary>

- **What you see:** Some texts that come from outside are copied without a look at their length. That can end the program of
  the screen.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Every text is measured before it is copied.

</details>

<details><summary>Security: the log of the screen holds the Wi-Fi password (display-server-46)</summary>

- **What you see:** The log of the screen holds the password of your Wi-Fi, and the export of the logs takes it along.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** No secret is ever written into a log.

</details>

<details><summary>Security: the same root password on every printer (display-server-47)</summary>

- **What you see:** The password for full access is the same on every printer. The screen shows it when you switch root
  access on.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Each printer gets a password of its own, chosen by its owner.

</details>

<details><summary>The factory's board test deletes your settings (display-server-54)</summary>

- **What you see:** The test of the main board, meant for the factory, replaces your printer.cfg with the factory's one as
  soon as it starts, and does not ask. Your own settings in that file are gone.
- **When:** By hand: only on a page for the factory that you do not reach in daily use.
- **Where:** [`ServerMessage.c:7707`](../../programs/display_server/Message/ServerMessage.c#L7707)
- **How to mend it:** Keep the old file and put it back at the end (4 lines).
- **In a program of your own:** A test never changes what somebody has set.

</details>

<details><summary>The temperatures of a slot can be seen, but not changed (display-server-59)</summary>

- **What you see:** The screen shows the lowest and highest temperature and the pressure advance of a slot in boxes, but a
  touch on them does nothing. A filament that is not in the list can only be made on a computer or phone, with an account at
  Creality.
- **When:** Always, with filament that is not in the list.
- **Where:**
  [`ui_screen_material_info.c:538`](../../programs/display_server/k1_horizontal_ui/ui_screen_material_info.c#L538),
  [`ui_screen_material_info.c:463`](../../programs/display_server/k1_horizontal_ui/ui_screen_material_info.c#L463)
- **How to mend it:** Open the keypad, and let the CFS use what was typed (screen, 15 lines).
- **In a program of your own:** Temperature and speed of a slot can be typed in on the screen, without an account, and every
  step uses them.

<!-- text: display-server-59 -->

Tried on Creality's screen program: a touch on either temperature or on the pressure advance changes nothing. A touch on the
pencil beside the colour, on the same page, opens the colours.

<!-- end of the text -->

</details>

<details><summary>Nothing tells you how crooked the bed is (display-server-60)</summary>

- **What you see:** The printer measures the bed, but the screen neither shows the result nor says when it is too much, or
  which corner is too high. Owners look for the reason of a bad first layer elsewhere, and turn the screws under the bed
  without a guide.
- **When:** Always.
- **Where:**
  [`ui_Screen_BedMeshAdjust.c:312`](../../programs/display_server/k1_horizontal_ui/ui_Screen_BedMeshAdjust.c#L312),
  [`ui_Screen_ExpertMode.c:283`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ExpertMode.c#L283),
  `bed_mesh.py:190` in Creality's image
- **How to mend it:** A page with the map, and a message above a limit that names the corner (screen).
- **In a program of your own:** After each measurement the screen shows the bed as a map, and says which corner to turn,
  which way and how far.

<!-- text: display-server-60 -->
The program of the screen has a page with a map of the bed, but nothing opens it, and it shows 49 points where the printer
measures 81. Klipper refuses only a bed that is off by more than 45 mm. The factory's page shows the numbers as a table.

In Creality's forum owners compare [0.38 and 0.68 mm](https://forum.creality.com/t/33138) and
[0.7 mm](https://forum.creality.com/t/35668), and one [asks for a message of the
printer](https://forum.creality.com/t/24632) when the bed is that far off.
<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="display-server-8"></a>**An open Wi-Fi cannot be chosen at the first start.** Go on without Wi-Fi and choose the
  network later, on the network page of the settings: there it works. Or use a cable.
- <a name="display-server-10"></a>**The remaining time never goes up.** Look at the percentage, or at the time in Fluidd.
- <a name="display-server-11"></a>**The screen shows the wrong print speed.** Look at the speed in Fluidd.
- <a name="display-server-12"></a>**A Wi-Fi name of 32 letters confuses the network page.** Give the network a shorter name.
- <a name="display-server-13"></a>**The filaments of an unplugged CFS stay in memory.** Switch the printer off and on after
  you have taken a box away.
- <a name="display-server-14"></a>**The printer's own files show up under "USB".** Touch another tab and come back.
- <a name="display-server-15"></a>**The file list forgets its order.** Choose the order again.
- <a name="display-server-16"></a>**The file list jumps for minutes after copying.** Wait, or start the print in Fluidd.
- <a name="display-server-18"></a>**No progress while the logs are written to a stick.** Leave the stick in until the message
  says that it is done.
- <a name="display-server-21"></a>**The search for an update fails when you press twice.** Wait ten seconds and press again.
- <a name="display-server-22"></a>**The message about homing goes away too early.** Wait until the head and the bed stand
  still.
- <a name="display-server-23"></a>**The home page can show the old picture.** Give the new file another name.
- <a name="display-server-24"></a>**The question about an update comes back early.**
- <a name="display-server-35"></a>**The other CFS Pro counts as busy although nothing dries.** Open the dryer page of the
  first box once and leave it again.
- <a name="display-server-36"></a>**A fault of the dryer does not say which CFS it is.** Look at the display of each box.
- <a name="display-server-37"></a>**The number of a fault is not always the one in the log.** Look up both numbers in
  [docs/errors.md](../../docs/errors.md), or read the console of Fluidd.
- <a name="display-server-38"></a>**The used filament is weighed as if it were PLA.** Take the weight from the slicer.
- <a name="display-server-41"></a>**The sign for drying is missing with two kinds of CFS.** Look at the page for automatic
  drying, or at the box.
- <a name="display-server-42"></a>**A spool without a tag always counts as full.** Weigh the spool before a long print.
- <a name="display-server-43"></a>**No search for updates without the privacy agreement.** Load the update from Creality's
  page and install it from a USB stick.
- <a name="display-server-44"></a>**No factory reset while the head holds filament.** Take the filament out first.
- <a name="display-server-48"></a>**Security: a hidden page for the factory.** Do not leave the printer alone with people you
  do not trust.
- <a name="display-server-49"></a>**The QR codes for care lead to Chinese pages.** Write "en" for "zh" in the address that
  the phone opens.
- <a name="display-server-50"></a>**Only a tenth of a thousand files is shown.** Sort the files into folders, or use Fluidd.
- <a name="display-server-57"></a>**The question whether to calibrate comes only once.** Calibrate when the question comes,
  or start it yourself later on the page for calibration.
- <a name="display-server-52"></a>**"Print again" makes the screen stand still with large files.** Wait, or start the file
  from the list of files.
- <a name="display-server-55"></a>**Copying replaces a file of the same name.** Look for the name before you copy.
- <a name="display-server-56"></a>**The screen says that files are deleted when they are not.** Look at the list after
  deleting.
- <a name="display-server-58"></a>**A file with a colon in its name looks like an empty folder.** Give the file a name
  without a colon.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>An open Wi-Fi cannot be chosen at the first start (display-server-8)</summary>

- **What you see:** At the first start a Wi-Fi without a password stands in the list like any other, but a touch on it does
  nothing.
- **When:** Always, with an open network.
- **Where:**
  [`ui_Screen_SelftestNetwork.c:316`](../../programs/display_server/k1_horizontal_ui/ui_Screen_SelftestNetwork.c#L316)
- **How to mend it:** A case for networks without a password (3 lines).
- **In a program of your own:** An open network can be joined, with a word of warning.

</details>

<details><summary>The remaining time never goes up (display-server-10)</summary>

- **What you see:** The remaining time of a print can only fall. When it grows, after a pause, filament changes or in silent
  mode, the old time stands still until the real one is a minute below it.
- **When:** Always, when a print takes longer than thought.
- **Where:** [`ui_screen_PrintHome.c:2187`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L2187)
- **How to mend it:** Show every change of a minute (1 line).
- **In a program of your own:** The time goes up as well when a print takes longer.

</details>

<details><summary>The screen shows the wrong print speed (display-server-11)</summary>

- **What you see:** A print speed that was set elsewhere is not shown. The screen marks the last one of its own three, 125,
  100 or 50 %.
- **When:** Always, when the speed is changed in Fluidd or the app to another value.
- **Where:** [`ui_screen_AxisMove.c:5372`](../../programs/display_server/k1_horizontal_ui/ui_screen_AxisMove.c#L5372)
- **How to mend it:** Show the number when it is none of the three (3 lines).
- **In a program of your own:** The speed is a number that every page shows alike.

</details>

<details><summary>A Wi-Fi name of 32 letters confuses the network page (display-server-12)</summary>

- **What you see:** With a Wi-Fi name of 32 letters, the longest there is, the page shows no address, and a network cable
  counts as pulled.
- **When:** Always, with such a name.
- **Where:** [`commu_thread.c:1369`](../../programs/display_server/custom/commu_thread.c#L1369)
- **How to mend it:** Read one more letter (1 line).

</details>

<details><summary>The filaments of an unplugged CFS stay in memory (display-server-13)</summary>

- **What you see:** When a CFS is unplugged while another one stays, its old filaments stay in the memory of the screen.
- **When:** Always, with two boxes or more.
- **Where:** [`ServerMessage.c:6187`](../../programs/display_server/Message/ServerMessage.c#L6187)
- **How to mend it:** One wrong sign in the mask (1 line).

</details>

<details><summary>The printer's own files show up under "USB" (display-server-14)</summary>

- **What you see:** The list shows the files of the printer's own memory under "USB".
- **When:** No stick is in, and you touch "USB" while that list still changes, for example after you changed spools in the
  CFS.
- **Where:** [`ui_screen_FileManage.c:1641`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1641)
- **How to mend it:** Ask again only for the page that is open (3 lines).
- **In a program of your own:** A list says where its files lie.

</details>

<details><summary>The file list forgets its order (display-server-15)</summary>

- **What you see:** When files change on the printer, the list jumps back to the order by time, but the name of the order you
  had chosen stays.
- **When:** Always.
- **Where:** [`ui_screen_FileManage.c:1678`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1678)
- **How to mend it:** Ask with the chosen order (1 line).

</details>

<details><summary>The file list jumps for minutes after copying (display-server-16)</summary>

- **What you see:** After many files were copied to the printer, the list jumps every five seconds, once for each file. With
  a hundred files that is eight minutes.
- **When:** At times: many files at once.
- **Where:** [`ui_screen_FileManage.c:1679`](../../programs/display_server/k1_horizontal_ui/ui_screen_FileManage.c#L1679)
- **How to mend it:** One new list for all changes (3 lines).

</details>

<details><summary>No progress while the logs are written to a stick (display-server-18)</summary>

- **What you see:** While the logs are packed for a USB stick, the progress never shows: the number would have to be 0 or
  less and above 99 at once.
- **When:** Always.
- **Where:** [`ui_Screen_Exportlog.c:390`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Exportlog.c#L390)
- **How to mend it:** One comparison (1 line).

</details>

<details><summary>The search for an update fails when you press twice (display-server-21)</summary>

- **What you see:** When you search for an update twice within ten seconds, the first search reports "failed" while the
  second one still runs, and the answer is lost.
- **When:** At times, at the first start: the button is pressed twice.
- **Where:**
  [`ui_Screen_SelftestVersionCheck.c:615`](../../programs/display_server/k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c#L615)
- **How to mend it:** Stop the first clock (1 line).

</details>

<details><summary>The message about homing goes away too early (display-server-22)</summary>

- **What you see:** The message "please wait" goes away 30 seconds after the start of homing X and Y and 120 seconds after
  that of Z, also when the printer still homes.
- **When:** At times: homing takes longer.
- **Where:** [`ui_screen_AxisMove.c:4244`](../../programs/display_server/k1_horizontal_ui/ui_screen_AxisMove.c#L4244)
- **How to mend it:** Wait for the printer's answer (3 lines).

</details>

<details><summary>The home page can show the old picture (display-server-23)</summary>

- **What you see:** The picture of the last print can stay on the home page: the program compares the new picture with a copy
  of itself and never finds a difference.
- **When:** At times: the new file has the same name as the one before.
- **Where:** [`ui_screen_PrintHome.c:2265`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L2265)
- **How to mend it:** Compare before copying (2 lines).

</details>

<details><summary>The question about an update comes back early (display-server-24)</summary>

- **What you see:** A required update that has failed three times leaves you alone for 24 hours. Now and then this time ends
  early.
- **When:** Rare: for one day in 50.
- **Where:**
  [`ui_Screen_Updateversion.c:1142`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Updateversion.c#L1142)
- **How to mend it:** A wider number (1 line).

</details>

<details><summary>The other CFS Pro counts as busy although nothing dries (display-server-35)</summary>

- **What you see:** A drying that ended while its page was closed keeps the dryer page of the other CFS Pro locked: "drying
  in progress, stop other drying".
- **When:** Always, with two CFS Pro.
- **Where:**
  [`ui_Screen_ManualDrySetting.c:1991`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ManualDrySetting.c#L1991),
  [`ui_Screen_ManualDrySetting.c:1553`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ManualDrySetting.c#L1553)
- **How to mend it:** Ask the box whether it dries, not the last page (3 lines).
- **In a program of your own:** Every box can dry by itself, at the same time as the others.

</details>

<details><summary>A fault of the dryer does not say which CFS it is (display-server-36)</summary>

- **What you see:** A fault of the dryer names the chamber, left or right, but not the CFS it is in. The number of the box
  comes with the message and is not used.
- **When:** After a fault, with two CFS Pro.
- **Where:** [`ui_Screen_Widgets.c:4283`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L4283)
- **How to mend it:** Put the number into the text (5 lines).

</details>

<details><summary>The number of a fault is not always the one in the log (display-server-37)</summary>

- **What you see:** Some faults share one number on the screen, so it is not the number in the log: 2349 shows as
  [CL2536](../../docs/errors.md#2536), 2354 as [BM2355](../../docs/errors.md#2355), 2763 as
  [XD2571](../../docs/errors.md#2571), and a failed Home as 2573, 2577 or 2581.
- **When:** After a fault, always for these.
- **Where:** [`FaultCodeFilterManager.c:679`](../../programs/master_server/Control/FaultCodeFilterManager.c#L679),
  [`ui_Screen_Widgets.c:3615`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3615),
  [`ui_Screen_Widgets.c:3629`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3629),
  [`ui_Screen_Widgets.c:3504`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3504)
- **How to mend it:** Show the number that came (3 lines).
- **In a program of your own:** One fault has one number, on the screen as in the log.

</details>

<details><summary>The used filament is weighed as if it were PLA (display-server-38)</summary>

- **What you see:** The filament used by a print is worked out as if everything were PLA. For ABS and ASA the grams shown are
  about a fifth too high.
- **When:** Always at the end of a print; in the lists only for files without a weight of their own.
- **Where:** [`ServerMessage.c:3297`](../../programs/display_server/Message/ServerMessage.c#L3297),
  [`ui_screen_PrintHome.c:2426`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L2426)
- **How to mend it:** Use the density of the loaded material (10 lines).
- **In a program of your own:** The density comes with the material.

</details>

<details><summary>The sign for drying is missing with two kinds of CFS (display-server-41)</summary>

- **What you see:** The sign for automatic drying on the home page looks only at the kind of the first CFS. With a plain CFS
  in front, a CFS Pro behind it dries without a sign.
- **When:** Always, with a plain CFS as number 1 and a CFS Pro behind it.
- **Where:**
  [`ui_screen_multi_color_common.c:1647`](../../programs/display_server/k1_horizontal_ui/ui_screen_multi_color_common.c#L1647)
- **How to mend it:** Look at each box itself (1 letter).

</details>

<details><summary>A spool without a tag always counts as full (display-server-42)</summary>

- **What you see:** The amount of a spool without a tag is not known and cannot be entered. The screen always draws it full,
  and no warning comes when it runs low.
- **When:** Always, with spools without a tag.
- **Where:**
  [`ui_screen_multi_color_box.c:1141`](../../programs/display_server/k1_horizontal_ui/ui_screen_multi_color_box.c#L1141)
- **How to mend it:** A field for the weight, counted down by the length that was printed (60 lines).
- **In a program of your own:** Every spool has a weight, from its tag or typed in, and the printer counts it down.

</details>

<details><summary>No search for updates without the privacy agreement (display-server-43)</summary>

- **What you see:** Without the privacy agreement the page for versions refuses to look for an update.
- **When:** Always, when you have not agreed.
- **Where:** [`ui_Screen_VersionCheck.c:149`](../../programs/display_server/k1_horizontal_ui/ui_Screen_VersionCheck.c#L149)
- **How to mend it:** Ask without the agreement, it needs no data of yours (3 lines).
- **In a program of your own:** Looking for an update needs no account and no agreement.

<!-- text: display-server-43 -->

Tried on Creality's screen program. Without the agreement a touch on the printer's row opens "Your consent to the Privacy
Policy is required to use the service". With it the search begins.

<!-- end of the text -->

</details>

<details><summary>No factory reset while the head holds filament (display-server-44)</summary>

- **What you see:** The factory reset is refused while the sensor in the head sees filament. With a stuck piece of filament
  or a broken sensor there is no reset on the screen.
- **When:** After a fault: filament stuck in the extruder, or its sensor broken.
- **Where:** [`ui_Screen_ResetMachine.c:468`](../../programs/display_server/k1_horizontal_ui/ui_Screen_ResetMachine.c#L468)
- **How to mend it:** Warn, but let people go on (5 lines).

<!-- text: display-server-44 -->

Tried on Creality's screen program. With filament in the head "Reset" shows "Filament detected in extruder. Please unload
before factory reset". Without filament it asks whether you are sure.

<!-- end of the text -->

</details>

<details><summary>Security: a hidden page for the factory (display-server-48)</summary>

- **What you see:** Whoever stands at the printer can open a hidden page of the factory.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** There are no hidden pages.

</details>

<details><summary>The QR codes for care lead to Chinese pages (display-server-49)</summary>

- **What you see:** The QR codes on the pages for care and wearing parts lead to Chinese pages, whatever language is chosen.
- **When:** Always.
- **Where:**
  [`ui_screen_consumable_parts_replacement.c:450`](../../programs/display_server/k1_horizontal_ui/ui_screen_consumable_parts_replacement.c#L450),
  [`ui_screen_daily_maintenance.c:349`](../../programs/display_server/k1_horizontal_ui/ui_screen_daily_maintenance.c#L349),
  [`ui_screen_cfs_consumable_parts_replacement.c:293`](../../programs/display_server/k1_horizontal_ui/ui_screen_cfs_consumable_parts_replacement.c#L293)
- **How to mend it:** Choose the address by the language, as the pages for faults do (10 lines).

<!-- text: display-server-49 -->

Read from the pictures of Creality's screen program in English: the code on the page "Wiki" leads to an address with `/en/`,
the one for "Motion system lubrication" to one with `/zh/`.

<!-- end of the text -->

</details>

<details><summary>Only a tenth of a thousand files is shown (display-server-50)</summary>

- **What you see:** A folder with a thousand print files or more shows only a tenth of them: the screen reads three digits of
  their number, so 1234 files become 123.
- **When:** Rare: that many files in one folder.
- **Where:** [`commu_thread.c:239`](../../programs/display_server/custom/commu_thread.c#L239)
- **How to mend it:** Read the whole number (1 line).

</details>

<details><summary>The question whether to calibrate comes only once (display-server-57)</summary>

- **What you see:** The question whether to calibrate counts as answered the moment it appears. If you put it off, or it goes
  away unread, it comes back only after the whole time again: 500 hours of printing for the vibrations, 1000 for the belts,
  10,000 cuts for the cutter.
- **When:** Always.
- **Where:**
  [`lvgl_horizontal_screen_interface.c:650`](../../programs/display_server/custom/lvgl_horizontal_screen_interface.c#L650),
  [`lvgl_horizontal_screen_interface.c:635`](../../programs/display_server/custom/lvgl_horizontal_screen_interface.c#L635)
- **How to mend it:** Count anew only when the calibration is done (5 lines).
- **In a program of your own:** A calibration counts as done when it has succeeded.

</details>

<details><summary>"Print again" makes the screen stand still with large files (display-server-52)</summary>

- **What you see:** "Print again" reads the whole file first, to see whether it is still the same one. The screen takes no
  touch until that is done. When it takes longer than half a minute, the program of the screen ends itself and starts anew.
- **When:** Always, in the history and at the end of a print; the larger the file, the longer.
- **Where:** [`ServerMessage.c:4502`](../../programs/display_server/Message/ServerMessage.c#L4502),
  [`ui_custom_print_history_part.c:140`](../../programs/display_server/k1_horizontal_ui/ui_custom_print_history_part.c#L140),
  [`ARM_Main.c:116`](../../programs/display_server/UserMain/ARM_Main.c#L116)
- **How to mend it:** Read the file in a thread of its own (20 lines).
- **In a program of your own:** Nothing that takes long runs in the loop that draws.

</details>

<details><summary>Copying replaces a file of the same name (display-server-55)</summary>

- **What you see:** A file that you copy between the printer and a USB stick replaces one of the same name there, and nobody
  asks.
- **When:** By hand.
- **Where:** [`ServerMessage.c:5313`](../../programs/display_server/Message/ServerMessage.c#L5313)
- **How to mend it:** Ask when the name is taken (15 lines).

</details>

<details><summary>The screen says that files are deleted when they are not (display-server-56)</summary>

- **What you see:** The screen says "Delete: 100%" even when nothing was deleted. The file you are printing is left out
  without a word, and a stick that cannot be written to is not noticed. The files are back in the list right after.
- **When:** By hand, during a print or with a write-protected stick.
- **Where:** [`ServerMessage.c:5338`](../../programs/display_server/Message/ServerMessage.c#L5338),
  [`ServerMessage.c:5435`](../../programs/display_server/Message/ServerMessage.c#L5435)
- **How to mend it:** Count what could not be deleted and say so (8 lines).

</details>

<details><summary>A file with a colon in its name looks like an empty folder (display-server-58)</summary>

- **What you see:** A file with a colon in its name, such as "scale 1:10.gcode", stands in the list as an empty folder "scale
  1" with a date of 1970. It cannot be printed from the screen.
- **When:** Always with such a name; Windows does not allow them, Linux does.
- **Where:** [`ServerMessage.c:3335`](../../programs/display_server/Message/ServerMessage.c#L3335),
  [`lvgl_horizontal_screen_interface.c:308`](../../programs/display_server/custom/lvgl_horizontal_screen_interface.c#L308)
- **How to mend it:** Put a sign between the fields that no name can hold (10 lines).
- **In a program of your own:** A name is passed on whole, whatever signs it holds.

</details>

</details>

## Harmless

- <a name="display-server-17"></a>**The copy button gets a wrong word while nobody can see it.**
- <a name="display-server-20"></a>**Three messages about a CFS are Chinese, but never come up.**
- <a name="display-server-7"></a>**No Retry for the motor fault 2505.**
- <a name="display-server-25"></a>**The limit of the Z offset is checked on the wrong side.**
- <a name="display-server-26"></a>**The flow can go a little above its limit.**
- <a name="display-server-27"></a>**The serial number is read from memory that was given back.**
- <a name="display-server-28"></a>**Hidden pictures go on moving.**
- <a name="display-server-29"></a>**A page of the factory test ends the program.**
- <a name="display-server-30"></a>**Ten pages that nothing opens.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The copy button gets a wrong word while nobody can see it (display-server-17)</summary>

- **What you see:** After a change of the language the copy button in a folder gets the wrong word. Nobody sees it: the
  button is hidden at that moment, and it gets the right word each time it comes up.
- **When:** Always, after a change of the language, without effect.
- **Where:** [`ui_screen_SubDir.c:1035`](../../programs/display_server/k1_horizontal_ui/ui_screen_SubDir.c#L1035)
- **How to mend it:** Choose the text by the place of the folder (3 lines).

</details>

<details><summary>Three messages about a CFS are Chinese, but never come up (display-server-20)</summary>

- **What you see:** Three messages on the page for updates are Chinese in every language: the CFS is missing, it is the wrong
  one, or it is not valid. They cannot come up, because each row that you can press has its box.
- **When:** Never: each row of the page has its box.
- **Where:** [`ui_Screen_VersionCheck.c:186`](../../programs/display_server/k1_horizontal_ui/ui_Screen_VersionCheck.c#L186)
- **How to mend it:** Three texts in the tables (3 lines).

</details>

<details><summary>No Retry for the motor fault 2505 (display-server-7)</summary>

- **What you see:** When a motor drive reports 2505 during a print, the screen does not offer Retry as it does for other
  faults of this weight. The print is lost anyway, because Klipper has stopped.
- **When:** After a fault: this one, during a print.
- **Where:** [`ui_Screen_Widgets.c:3970`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3970)
- **How to mend it:** Set the weight before the buttons are chosen (1 line).

</details>

<details><summary>The limit of the Z offset is checked on the wrong side (display-server-25)</summary>

- **What you see:** The limit of 5 mm for the Z offset is checked against the wrong side, so one more step goes out at the
  limit, or the limit is not seen at all.
- **When:** Only at the limit, on the page for experts.
- **Where:**
  [`ui_screen_ExpertZoffset.c:112`](../../programs/display_server/k1_horizontal_ui/ui_screen_ExpertZoffset.c#L112),
  [`ui_screen_ExpertZoffset.c:134`](../../programs/display_server/k1_horizontal_ui/ui_screen_ExpertZoffset.c#L134)
- **How to mend it:** The sign of the step (2 lines).

</details>

<details><summary>The flow can go a little above its limit (display-server-26)</summary>

- **What you see:** The limit of 500 % for the flow is looked at before the step, so 504 % can be reached.
- **When:** Only near the limit.
- **Where:** [`ui_screen_ExpertTraffic.c:119`](../../programs/display_server/k1_horizontal_ui/ui_screen_ExpertTraffic.c#L119)
- **How to mend it:** Check after the step (1 line).

</details>

<details><summary>The serial number is read from memory that was given back (display-server-27)</summary>

- **What you see:** The serial number is shown out of memory that was given back already. It is right as long as nothing else
  has taken that memory.
- **When:** Always, without effect so far.
- **Where:** [`ui_Screen_AboutDevice.c:1594`](../../programs/display_server/k1_horizontal_ui/ui_Screen_AboutDevice.c#L1594),
  [`ui_Screen_CustomerService.c:1704`](../../programs/display_server/k1_horizontal_ui/ui_Screen_CustomerService.c#L1704)
- **How to mend it:** Copy it first (2 lines).

</details>

<details><summary>Hidden pictures go on moving (display-server-28)</summary>

- **What you see:** The moving pictures of the home page are never stopped. They go on while they are hidden and take a
  little computing time.
- **When:** Always.
- **Where:** [`ui_screen_PrintHome.c:3289`](../../programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c#L3289)
- **How to mend it:** One inverted question (2 lines).

</details>

<details><summary>A page of the factory test ends the program (display-server-29)</summary>

- **What you see:** The factory's page for the camera ends the program when its own tab is touched.
- **When:** Always, on a page that an owner does not reach in daily use.
- **Where:**
  [`ui_Screen_MachineCameraFlowDetect.c:557`](../../programs/display_server/k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c#L557)
- **How to mend it:** Leave the call out (1 line).

</details>

<details><summary>Ten pages that nothing opens (display-server-30)</summary>

- **What you see:** Ten pages are in the program and nothing opens them, among them the one that shows the measured bed.
- **When:** Always.
- **Where:** [`ui_Screen_BedMeshAdjust.c:1`](../../programs/display_server/k1_horizontal_ui/ui_Screen_BedMeshAdjust.c#L1)
- **How to mend it:** Take them out, or give them a button.
- **In a program of your own:** The measured bed is a page of its own.

<!-- text: display-server-30 -->

**Pages that are never opened**

| Where | What | How sure | How likely |
|---|---|---|---|
| ten pages | `ui_Screen_BedMeshAdjust.c`, `ui_Screen_Devicebinding.c`, `ui_Screen_LaserTest.c`, `ui_Screen_LaserPressureTest.c`, `ui_Screen_MachineCFSModeSwitch.c`, `ui_Screen_Touchtone.c`, `ui_screen_ExpertBedPid.c`, `ui_screen_DetectionAI.c`, `ui_screen_Adjustment.c` and the pop-up in `ui_custom_messagebox.c` are in the program, but nothing opens them. Some still get their values | read | always, without effect |
| `ui_Screen_MachineCFSModeSwitch.c` | The page would send `BOX_SET_FACTORY_MODE`, which no part of stock's klippy knows | read | never in stock |

<!-- end of the text -->

</details>

</details>

## Told on another page

- [The stop button can take minutes, or do nothing at
  all](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all)
- [The dryer can heat while box and screen say off](cfs_pro.md#the-dryer-can-heat-while-box-and-screen-say-off)
- [The percentage of a small spool is wrong](cfs_firmware.md#cfs0-14)
- [The part that is being printed cannot be left out](klipper.md#the-part-that-is-being-printed-cannot-be-left-out)
- [Every print is recorded and photographed, agreement or not](master_server.md#master-server-66)

<!-- end of the issues -->

## For programmers

The source here is in `programs/display_server/` and keeps all of this. An address is the function's in Creality's program.
What the program does is in [its inventory](../protocol/display_server/INVENTORY.md). [The marks](README.md#the-marks) of the
folded texts. "Stock" is Creality's version.

<details><summary>File by file: all that was found</summary>

**`Message/ServerMessage.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| sending `0x25844`, `0x258f8` | A command is thrown away when the message queue is full. The screen shows nothing, only its log has a line | read | after a fault: `master-server` hangs or is gone |
| `0x2d330` | It can pack 41 different commands. About half of them have no button on the K2 Plus: they belong to older printers | read | always, without effect |
| several functions | The length of a text is not always checked before it is copied | read | not known: a very long name or answer |
| `0x2cf78` | A CFS that is taken away is marked as absent, but its slots keep their old filaments in memory: the mask of the missing boxes is built with `!` instead of `~` and is always 0 | read | always, when a CFS is unplugged and another one stays |

**`custom/commu_thread.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| network state `0x34658` | The name of the Wi-Fi network is read up to its 32nd character, and the separator behind it is then taken for an empty address. With a name of 32 characters, the longest there is, the page shows no address, reads the signal from the address and counts a connected network cable as pulled | read | always, with such a name |

**`custom/lvgl_cmd.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `0x45064` | An extrusion that a page asks for as "axis 4" goes out under the command for loading and unloading. That command does not know the text and refuses it, so nothing is extruded | read | at times: `ui_screen_AxisMove.c` does it by itself at one step after heating (`0x147b90`) |

**`k1_horizontal_ui/ui_Screen_Widgets.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| dialog of a fault `0x114a38` | A motor fault that comes without its axis has an empty text: the dialog shows the number and OK only | tested | after a fault: such a message comes only when the values are lost on the way |
| dialog of a fault `0x114a38` | A number the program does not know shows "Unknown exception". That holds for more than half of the numbers klippy can send, see [error_keys](../../docs/errors.md) | tested | always, for these numbers |
| motor drive fault 2505 `0x114a38` | Its buttons are chosen before its level is set, so the dialog never offers "Retry" during a print, as the other faults of this level do | read | with this fault, during a print |
| faults of the drying box `0x114a38` | The values that come with the fault are read and never freed | read | with each of these five faults |
| buttons of a dialog | The program finds out which button was pressed by comparing the button's text in the language of the screen. Two buttons with the same text in one language would do the same | read | never in stock |
| restart without sending a report `0x109734` | The function is complete, but no button calls it | read | never in stock |

**`k1_horizontal_ui/ui_Screen_Exportlog.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ExportlogShowState` `0x7cd00` | The progress of packing the log never shows: the check is `percent <= 0 && percent > 99` | read | always, at every export of the log |

**`k1_horizontal_ui/ui_Screen_ManualDrySetting.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ManualDrySettingOpen` `0xc6c74` | For the right chamber it reads the fan of the left one, so the picture may show drying for dehumidifying until the next message of the CFS | read | at times: only when the two fans differ |
| `ShowProgress` `0xc7684` | The settings are not hidden while the progress shows: the check for "hidden" is inverted. The progress lies on top of them | read | always, without effect |

**`k1_horizontal_ui/ui_screen_PrintHome.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| moving pictures `0x1834e8`, `0x183558` | The functions that stop and restart the page's moving pictures leave when the picture is there, where they should leave when it is missing. So the pictures are never stopped and go on moving while they are hidden | read | always: it only costs computing time |
| picture of the model `0x17fe74` | The program wants to forget the old picture when a new print has another one. It compares the two after it has already copied the new name over the old, so they are always equal and nothing is forgotten | read | at times: only when a new picture has the same path as the one before |
| temperatures `0x17e730`, `0x17ea98`, `0x17ee6c` | While it prints, the page compares the target with the shown temperature, not with the shown target alone. The numbers are drawn again more often than needed | read | always, without effect on what is shown |
| another try after a fault `0x17dc54` | The log line promises two numbers and hands over none, so it shows whatever lay in memory | read | after a fault, in the log only |
| building the page `0x176614` | The remaining time gets a text where LVGL wants yes or no for colours inside the text. Any text counts as yes | read | always, without effect |

**`k1_horizontal_ui/ui_screen_Preview.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| is the CFS switch on? `0x171bdc` | The function works out the answer and forgets to return it. The caller gets what was left in the register, and that happens to be the right answer in every case | read | always, without effect |
| start of a print `0x16ed60` | The remaining filament of a slot is taken as ten grams per percent, so every spool counts as one of 1 kg. A smaller spool with an RFID tag is judged too full, and no warning comes | read | at times: only with a spool below 1 kg that is nearly empty |

**The file lists, `k1_horizontal_ui/ui_screen_FileManage.c` and `ui_screen_SubDir.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| files changed on the disk `0x163628` | The list on the screen is asked for again sorted by time, whatever order was chosen, and the order's name on the screen stays the old one | read | always |
| the same, `0x1635b0` | Each change asks for its own new list, one every five seconds. A hundred files copied over the network keep the list jumping for eight minutes | read | at times: only with many files at once |
| the same, `0x1635b0` | When a second change comes within the five seconds, the next question goes out whatever page is open by then. Without a USB stick it brings the files of the printer's own memory under "USB" | emulated | at times: "USB" touched right after two changes. Changing spools in the CFS is enough, `master-server` then writes the list anew |
| the arrow back in a folder `0x186cf0` | In a folder of the first level it does nothing; only the button at its left leads out | read | always |
| change of the language `0x188694` | The button in a folder reads "copy to printer" also for a file that is on the printer, until files are chosen again | read | always |

**The expert pages**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ui_screen_ExpertZoffset.c` `0x15ab68`, `0x15acd8` | The limit of 5 mm is checked with the step taken away instead of added. Where Z counts upwards, one more step goes out at the limit. Where it counts the other way round, the check watches the wrong end and does not stop at all | read | at times: only someone who presses up to the limit meets it |
| `ui_screen_ExpertTraffic.c` `0x1597b4` | The limit of 500 % looks at the flow before the step. From 499 % the next press can still send 504 % | read | at times: only near the limit |
| `ui_screen_ExpertTraffic.c` `0x159870` | A log line prints a whole number as if it had decimals, so it shows whatever lay in memory | read | always, in the log only |
| `ui_screen_ExpertTraffic.c`, `ui_screen_ExpertZoffset.c`, function that draws a line | The caller hands over a place for the new line, but the function only fills its own copy. The page never knows its lines again | read | always, without effect: nothing asks for them |

**Service, update and information pages**

| Where | What | How sure | How likely |
|---|---|---|---|
| `ui_Screen_AboutDevice.c` `0x58964`, `ui_Screen_CustomerService.c` `0x6f07c` | The serial number comes from a JSON file whose memory is freed before the text is used | read | always, but it shows only when something else takes the memory in between |
| `ui_Screen_AboutDevice.c` | The length of an answer is not checked before it is copied | read | not known: a very long answer |
| `ui_Screen_Updateversion.c` `0x10231c`, `0x1030ac` | After three failed tries a required update leaves the user alone for 24 hours. The time is kept with 32 bits, so the 24 hours can end early | read | rare: for a day, once in 50 days |
| `ui_Screen_VersionCheck.c` `0x1060e0` | Three messages about a CFS that is not there are Chinese in every language | read | after a fault: the row names no CFS |

**The CFS page, `k1_horizontal_ui/ui_screen_multi_color_box.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| load `ui_event_loadButton` `0x19d034`, unload `ui_event_unloadButton` `0x19d8cc` | After a failed filament change and a cancelled print the printer keeps the error and drops both commands ([box_wrapper.md](box_wrapper.md), "After a failed change and a cancel the screen's load button does nothing"). The page sends them without a look at that error, so it shows no message | read; the printer's side seen in the simulated printer | after a fault |

**`k1_horizontal_ui/ui_screen_AxisMove.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| load or unload filament `0x146520`, `0x147f10` | The page keeps the pointer of a timer that LVGL deletes after three seconds. A later answer of the printer writes into the freed memory | read | never on a K2: it has another page for filament |
| speed box `0x148cf4` | The function that draws a line only fills its own copy of the pointer, so the page loses its lines | read | always, without effect |

**`k1_horizontal_ui/ui_Screen_ExcludeObject.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| skip an object `0x78dd4` | The page does not redraw after the command. klippy refuses to skip the object it is printing, so when only that one was selected, it stays marked although the selection is gone | read | at times |
| new list of objects `0x76cd4` | The page is drawn again with the selected objects still marked, but the counter below shows 0 | read | at times: only when an object is skipped from elsewhere during a selection |
| - | A message that is not complete can damage the memory of the program | read | after a fault |

**The first start, `k1_horizontal_ui/ui_Screen_Selftest*.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| choose a Wi-Fi `0xded88` | A network without a password is drawn like the others, but a touch on it does nothing: its kind has no case. In the first start the printer cannot be brought into an open network by its line in the list | read | always |
| list of networks, here and in the settings | The number of lines is not always checked against the length of the table | read | never in practice |
| look for an update `0xe67f8` | The clock of ten seconds for an answer is never stopped. Who looks again within that time gets "failed" from the first clock, while the second search still runs, and its answer is dropped | read | at times: only when the button is pressed twice within ten seconds |

**The factory pages, `k1_horizontal_ui/ui_Screen_Machine*.c`**

| Where | What | How sure | How likely |
|---|---|---|---|
| Z switch test `0xb66c0`, `0xb6470`, `0xb7800`, `0xb7c04` | When a switch never changes for 15 s the step should fail if both switches were open at its start. That start state is put together wrongly and never reads as "both open", so the step passes although no switch moved | read | at times: only with two open or broken switches |
| tag test `0xae248` | For the spool holder the text for "empty" is worked out and then not used; the row shows the last filament | read | at times |
| belt calibration `0x93ad8` | At the end the label of the left belt shows the right belt's result, and when that one passed also its value. The test itself counts both belts | read | always, when only one belt passed |
| bar code scanner `0xb1294` | The check of a serial number's letters and digits can never fail: it asks for characters that are above `Z` and below `A` at once. Any 19 characters are written into the file. The right check is there (`0xb10c4`), nothing calls it | read | at times: only when another code of 19 characters is scanned |
| camera test `0x9917c` | A tap on the page's own tab switches a tab view that the page never makes, so the program reads address 0x30 and crashes | read | always, on such a tap |
| main board test `0x7fa50`, `ui_Screen_FactoryTest.c` | The EEPROM test overwrites the first byte of the EEPROM and leaves it at `0xff` | read | always, when the test runs |

**`lvgl/`, changed by Creality**

| Where | What | How sure | How likely |
|---|---|---|---|
| `lv_label.c` `0x27a88c` | Without memory for a text the program writes a line into the log and then stands still for ever, as LVGL does after every failed allocation | read | after a fault: no memory left |
| `lv_dropdown.c` `0x2763b0` | The function for the text of an option writes an error line at every call, also when all is well | read | never in stock: nothing calls it |

</details>
