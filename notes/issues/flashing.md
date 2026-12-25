# Updates of the printer and its boards: known issues

An update writes the printer's system. The next start then writes the boards whose program is another one. This is what can
go wrong. How an update works is on [the page about updates](../../docs/updates.md).

**Worth knowing first:**

<!-- first: mcu_update-1 swupdate-3 mcu_util_485-2 swupdate-1 mcu_util_485-1 -->
1. [Nothing warns you while the boards get new programs](#mcu_update-1). Leave the printer on until the menu is there. Ten
   minutes are not too long.
2. [Changed system files stay on top of a new version](#swupdate-3). Take them out before an update. For files from this
   repository [docs/updates.md](../../docs/updates.md) says how.
3. [Noise on the cable can stop the update of all boards](#mcu_util_485-2). Switch the printer off completely and on again.
   On the printer where it was seen the next start wrote all boards anew.
4. [If a new system does not start, the old one is not used](#swupdate-1). Without a cable to the main board you can do
   nothing. The old system is still there.
5. [A board that answers without a valid version is never written
   again](#a-board-that-answers-without-a-valid-version-is-never-written-again). Keep the printer on during the first start
   after an update. Write such a board only the way [docs/flashing.md](../../docs/flashing.md) says.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: swupdate swupdate_cmd upgrade-server mcu_update mcu_util mcu_util_485 -->

## Dangerous

Somebody or the printer can come to harm.

### A board that answers without a valid version is never written again

- **What you see:** A board of a motor, a belt or the tag reader that answers without a valid version is never written again,
  also not with force. It stays without a program.
- **When:** After a fault that also took the first half of the version. A write that only broke off leaves that half, and the
  next start writes the board again.
- **What to do:** Keep the printer on during the first start after an update. Write such a board only the way
  [docs/flashing.md](../../docs/flashing.md) says.

<details><summary>For programmers: mcu_util_485-1</summary>

- **Where:** [`mcu_util_485.c:897`](../../programs/mcu_util_485/mcu_util_485.c#L897)
- **How to mend it:** Take the file by the kind of board, and ask where two would fit (15 lines).
- **In a program of your own:** Every board can always be written again. If it does not say what it is, the printer asks.

<!-- text: mcu_util_485-1 -->

**A board that reports no valid version is never written again (tested)**

**How likely:** after a fault that also took the hardware part of the version. **You notice:** the board stays without a program, and stock
has no way to bring it back.

For motors, belts and the tag reader the tool picks the image by the version the board reports. If that does not have the
expected form, there is no image for it, and forcing the update does not help, because the check comes first. After an update that
broke off a motor and the tag reader still report the first half, and the next start writes them again. The CFS has another way in (`-j`).

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="mcu_update-1"></a>**Nothing warns you while the boards get new programs.** Leave the printer on until the menu is
  there. Ten minutes are not too long.
- <a name="mcu_update-2"></a>**A failed update of a board is reported to nobody.** If something is odd after an update, read
  `/tmp/mcu_update.log` over SSH before you switch the printer off.
- <a name="mcu_update-3"></a>**Some printers never get updates for motors, belts and CFS.**
- <a name="mcu_update-4"></a>**A board that does not give its version is not started.** Switch the printer off and on.
- <a name="mcu_update-5"></a>**The nozzle board can stay silent after the update.** Switch the printer off and on.
- <a name="mcu_util-1"></a>**The second try of a board update can never work.** Switch the printer off completely and on
  again when [BM0110](../../docs/errors.md#110) or [BM0111](../../docs/errors.md#111) comes after an update. The next start
  writes the board.
- <a name="mcu_util_485-2"></a>**Noise on the cable can stop the update of all boards.** Switch the printer off completely
  and on again. On the printer where it was seen the next start wrote all boards anew.
- <a name="mcu_util_485-3"></a>**Boards that answer together are missed by the update.** Switch the printer off and on: every
  start asks all boards again.
- <a name="mcu_util_485-4"></a>**The updater takes any message for the answer it waits for.** Switch the printer off and on:
  every start compares the versions again.
- <a name="mcu_util_485-5"></a>**An answer in two pieces can crash the updater.** Switch the printer off and on. The next
  start writes the board again as long as it says which one it is.
- <a name="swupdate-1"></a>**If a new system does not start, the old one is not used.** Without a cable to the main board you
  can do nothing. The old system is still there.
- <a name="swupdate-2"></a>**A power cut in one moment of an update hits the start program.** Do not cut the power during an
  update.
- <a name="swupdate-3"></a>**Changed system files stay on top of a new version.** Take them out before an update. For files
  from this repository [docs/updates.md](../../docs/updates.md) says how.
- <a name="swupdate-4"></a>**Security: nobody checks who made an update.** Install only what you loaded from Creality's own
  page or built yourself.
- <a name="swupdate-5"></a>**An update deletes a second system of your own.** Give the start command back before every
  update: linux/ON_THE_PRINTER.md, step 14.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Nothing warns you while the boards get new programs (mcu_update-1)</summary>

- **What you see:** While the boards get their new programs, the screen shows only the start picture. Nothing says that the
  printer has to stay on. One such start took more than two minutes.
- **When:** Always, in the first start after an update that brings new programs for the boards.
- **Where:** `mcu_update:361` in Creality's image, `app:6` in Creality's image, `play:16` in Creality's image
- **How to mend it:** Write a line on the start picture while the updater works (30 lines).
- **In a program of your own:** The screen names the board that gets its new program, shows how far it is, and says: do not
  switch off.

</details>

<details><summary>A failed update of a board is reported to nobody (mcu_update-2)</summary>

- **What you see:** When the update of a board fails, nobody is told. The updater for the motors, belts, tag reader and CFS
  always reports success, and the start script does not look at the result.
- **When:** After a fault: a board could not be written.
- **Where:** `mcu_update:196` in Creality's image
- **How to mend it:** Give back an error, and show it on the screen (20 lines).
- **In a program of your own:** A failed update of a board stands on the screen with the name of the board and what to do.

<!-- text: mcu_update-2 -->

**What reports success without it**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| The extruder's motor is noted as updated also when its update failed. `/tmp/.mcu_version` then names a version the board does not run | after a fault. The version you are shown is wrong | `mcu_update:207` | tested |
| The result of `mcu_util_485` is never looked at, and it always ends with 0 | always. An update that failed is not reported | `mcu_update:188`, `:227`, `:367` | tested |
| A board that asks for a block size of 0 gets no data and is reported as updated, by both tools | not known. The board is called updated and is not | `mcu_util`, `mcu_util_485` | tested |
| Any answer counts as the answer to the last request, also one from another board, a late one or a refusal | after a fault. An update that fails or only seems to work | `mcu_util_485` | tested |
| After an unknown board or model the notes of the last run stay in place | after a fault. The version you are shown is an old one | `mcu_update` | tested |

<!-- end of the text -->

</details>

<details><summary>Some printers never get updates for motors, belts and CFS (mcu_update-3)</summary>

- **What you see:** On printers of one kind the motors, the belts, the tag reader and the CFS never get a new program. The
  log says only "struct version: 1", and an update of a CFS ends as failed.
- **When:** Always, on printers that carry structure version 1. Which ones these are is not known.
- **Where:** `mcu_update:189` in Creality's image, `mcu_update:228` in Creality's image, `mcu_update:368` in Creality's image
- **How to mend it:** Find out on such a printer why it was switched off, and take the exception out (3 places).
- **In a program of your own:** If a board cannot be updated, the screen says which one and why.

</details>

<details><summary>A board that does not give its version is not started (mcu_update-4)</summary>

- **What you see:** If the main or the nozzle board does not give its version, it is neither written nor started. Klipper
  cannot reach it.
- **When:** After a fault: the answer of the board got lost.
- **Where:** `mcu_update:388` in Creality's image, `mcu_update:446` in Creality's image
- **How to mend it:** Start the board also without its version (2 lines).
- **In a program of your own:** Every way through the update ends with a board that is started.

<!-- text: mcu_update-4 -->

**A failed version read leaves the main or nozzle board in its bootloader (tested)**

**How likely:** after a fault. **You notice:** Klipper cannot reach the board after the start.

The script brings the board into its bootloader and asks for its version. If that fails, it sends neither an update nor
the command to start (`mcu_update:386-403`, `:444-461`). Klipper cannot reach the board until something else starts it.

<!-- end of the text -->

</details>

<details><summary>The nozzle board can stay silent after the update (mcu_update-5)</summary>

- **What you see:** The extruder's motor is written through the nozzle board. Afterwards the nozzle board has to be told to
  listen again. If it refuses once, nobody repeats it: the nozzle board stays silent, and a wrong version is noted for it.
- **When:** After a fault: the nozzle board refuses that one order.
- **Where:** `mcu_update:218` in Creality's image
- **How to mend it:** Repeat the order three times, then cut the power of the boards (6 lines).
- **In a program of your own:** The nozzle board returns by itself when nothing has come through it for a second.

<!-- text: mcu_update-5 -->

**A refused step on the way back strands the nozzle board (tested)**

**How likely:** after a fault. **You notice:** the nozzle board does not answer after the update.

To update the extruder's motor, the nozzle board passes everything through. If the command that ends this is refused
once, the tool does not repeat it, and the nozzle board has no time limit of its own. The script then talks to the motor
board while it thinks it talks to the nozzle board, and writes the wrong version into its notes.

<!-- end of the text -->

</details>

<details><summary>The second try of a board update can never work (mcu_util-1)</summary>

- **What you see:** One block that arrives damaged ends the update of the main or the nozzle board. The updater begins anew
  at once, but the board writes the second try behind the first and refuses it. It has no program until the next start.
- **When:** After a fault: a disturbed cable during an update.
- **Where:** [`mcu_util.c:425`](../../programs/mcu_util/mcu_util.c#L425)
- **How to mend it:** Cut the power of the boards before the second try, as mcu_reset.sh does (5 lines).
- **In a program of your own:** A damaged block is sent again, and nothing else.

<!-- text: mcu_util-1 -->

**The bootloaders**

Read from the bootloaders of one printer. The addresses are the main board's.

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| After every reset the board waits for an update before it starts: 16 s on the main board, 15 s on the nozzle board. This window is also what makes the board recoverable | after `FIRMWARE_RESTART`: the boards answer Klipper only after about 15 s. At power-on `/etc/init.d/mcu_update` speaks to them inside the wait and starts them | `0x08000072` | read |
| When an update is started again in the same session, it is written behind the first one instead of over it. The checksum then refuses it, and the board stays in its bootloader until the next power-on | after a fault. The board does not answer until the next power-on | `0x08000112` | read |
| After three failed writes, a block that failed is counted as written. The checksum still refuses the image | after a fault. The update is refused | `0x08000118` | read |
| An image length of 0 starts an update that never ends. The nozzle board refuses it | by hand: a wrong file. An update that never ends | `0x08000214` | read |
| The last byte of an image with an odd length is lost. Stock's images are even | by hand: an image of your own. One byte is missing | `0x08000664` | read |
| The start address in an image is not checked. A wrong one with a right checksum ends in an endless loop, and the next power-on gives a new chance | by hand: an image of your own. The board does not start | `0x08000784` | read |
| The device behind the nozzle board, the extruder's motor, can keep the nozzle board in its bootloader | not known. The nozzle board does not answer | nozzle, `0x08000578` | read |
| If the crystal does not start, the nozzle board's bootloader stops without a sign | after a fault. The nozzle board does not answer | nozzle, `0x0800074c` | read |

<!-- end of the text -->

</details>

<details><summary>Noise on the cable can stop the update of all boards (mcu_util_485-2)</summary>

- **What you see:** Noise on the cable between the boards can look like the start of a long message. The updater then waits
  for its end and swallows every answer. On one printer five boards had no program after an update, and Klipper did not
  start.
- **When:** At times, in the first start after an update. Seen once, on one printer.
- **Where:** [`mcu_util_485.c:215`](../../programs/mcu_util_485/mcu_util_485.c#L215)
- **How to mend it:** Drop a message that is not complete after a short pause (8 lines).
- **In a program of your own:** Noise costs one repeated question, never the program of a board.

<!-- text: mcu_util_485-2 -->

**Noise on the bus can stop an update of all boards (seen)**

**How likely:** at times. Seen once, on one printer. **You notice:** after an update some boards do not answer and
Klipper does not start.

`mcu_util_485` takes any byte `F7` as the start of a message and waits for as many bytes as the next one but one says, without
a time limit. Noise that looks like a long message swallows every answer after it. The tool then repeats requests to
boards that did answer, and their bootloaders take the repeats for data. On one printer the first boot of `1.1.7.0`
ended with five boards without a program. A full power cycle and the update at the next boot brought them back.

<!-- end of the text -->

</details>

<details><summary>Boards that answer together are missed by the update (mcu_util_485-3)</summary>

- **What you see:** When several boards answer at the same moment, only one or two are heard. The others get neither an
  address nor a new program in this start.
- **When:** At times, in the first start after an update.
- **Where:** [`mcu_util_485.c:415`](../../programs/mcu_util_485/mcu_util_485.c#L415)
- **How to mend it:** Keep answers in a line instead of in one place (15 lines).
- **In a program of your own:** Every start finds all boards, and names one that is missing.

<!-- text: mcu_util_485-3 -->

**What is done without need, or not done**

- **Older versions are written over newer ones**, without a word. Only the CFS compares versions as numbers.
- **Every run tells every CFS to erase a page of its own** (`F0 06`), whether there is an update or not (seen). By the CFS
  program that page holds its small database, which it writes again when something changes.
- **One attempt to reach each bootloader** per start. A board that answers a little late is left out until the next one.
- **Several answers at once count as one.** When four motors answer together, one or two are found, and the others are
  neither addressed nor updated (tested). The receive queue in `c_helper.so` has the same defect
  ([serial_485_queue.md](serial_485_queue.md)).
- **Boards that already run their program are left out**, but still get three "start" commands of 500 ms each.
- **A single bad block starts the whole image again**, and three errors in one image end it, even when each repeat worked.
- **Nothing can be read back.** No bootloader has a command for it. Whether the image arrived is only known by the
  bootloader's own check and the version it reports later.
- **Some belt boards have no image** in any release ([belt_firmware.md](belt_mdl.md)).
- **A system update always writes the processor's boot program too**, outside of the pair of systems that takes turns. A
  power loss in that moment could leave the printer without a way to start (read; whether a second copy exists is not
  known).

<!-- end of the text -->

</details>

<details><summary>The updater takes any message for the answer it waits for (mcu_util_485-4)</summary>

- **What you see:** Any message on the cable counts as the answer to the last question: a late one, one of another board, or
  a refusal. An update can then fail, or only seem to work.
- **When:** After a fault: a board answers late or refuses.
- **Where:** [`mcu_util_485.c:770`](../../programs/mcu_util_485/mcu_util_485.c#L770)
- **How to mend it:** Compare the address, the command and the answer before it counts (10 lines).
- **In a program of your own:** An answer counts only for the question it belongs to.

<!-- text: mcu_util_485-4 -->

More under mcu_update-2.

<!-- end of the text -->

</details>

<details><summary>An answer in two pieces can crash the updater (mcu_util_485-5)</summary>

- **What you see:** An answer that comes in two pieces can crash the updater in the middle of a board. That board is then
  left half written.
- **When:** Not known how often an answer comes in two pieces.
- **Where:** [`mcu_util_485.c:234`](../../programs/mcu_util_485/mcu_util_485.c#L234)
- **How to mend it:** Wait for the whole message before its length is used (3 lines).
- **In a program of your own:** Messages are read by a part that has been tried with every cut and every wrong byte.

<!-- text: mcu_util_485-5 -->

**An answer in two pieces can crash the tool between blocks (read)**

**How likely:** not known. **You notice:** the board stays without a program.

`mcu_util_485` calculates with a negative length when a message arrives in two parts and the first part happens to look
complete. The board is left halfway. How often the bus splits a message was not measured.

<!-- end of the text -->

</details>

<details><summary>If a new system does not start, the old one is not used (swupdate-1)</summary>

- **What you see:** The printer keeps the old system beside the new one, but does not go back to it by itself. If the new one
  does not start, it tries the new one every time.
- **When:** After a fault: the new system is written and does not start.
- **Where:** [system_update.md](../../notes/system_update.md#5-how-the-printer-comes-back)
- **How to mend it:** Count the starts, and take the old system after three that failed (40 lines).
- **In a program of your own:** A new system has to prove itself. If it does not reach the menu, the old one starts again and
  says so.

</details>

<details><summary>A power cut in one moment of an update hits the start program (swupdate-2)</summary>

- **What you see:** An update also writes over the program that starts the processor, and writes no second copy of it. If the
  power fails in that moment, an older copy from the factory should start. Nobody has tried that.
- **When:** After a power cut in one moment of an update.
- **Where:** [system_update.md](../../notes/system_update.md#4-power-cut-at-each-step)
- **How to mend it:** Write it only when it has changed, and the second copy after the first one works (30 lines).
- **In a program of your own:** The program that starts the processor is left alone, unless there is a reason that is worth
  the risk.

</details>

<details><summary>Changed system files stay on top of a new version (swupdate-3)</summary>

- **What you see:** Files that you changed in the system lie over every later version. After an update your old file still
  runs among new ones, and Klipper may not start.
- **When:** By hand: you put files into the system and then install an update.
- **Where:** [updates.md](../../docs/updates.md#before-an-update)
- **How to mend it:** Compare the changed files with those of the new system, and name them (30 lines).
- **In a program of your own:** Your changes are a list of their own, and after an update the printer says which of them no
  longer fit.

</details>

<details><summary>Security: nobody checks who made an update (swupdate-4)</summary>

- **What you see:** The printer does not check who made a system update.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** An update is signed, and you can add a key of your own.

</details>

<details><summary>An update deletes a second system of your own (swupdate-5)</summary>

- **What you see:** A system update writes into the second place for a system without looking what is there. A Linux of your
  own is gone then. If you changed the start command for it, the printer can start the old kernel with the new system.
- **When:** By hand: you put a system of your own into the second place and then install an update.
- **Where:** [system_update.md](../../notes/system_update.md#1-what-a-system-update-writes-in-order),
  [ON_THE_PRINTER.md](../../linux/ON_THE_PRINTER.md#part-b-a-system-of-its-own-in-the-second-slot)
- **How to mend it:** Compare the start command first, and ask (10 lines).
- **In a program of your own:** An update says what it writes over, and asks.

</details>

</details>

## Annoying, but the print goes on

- <a name="mcu_update-6"></a>**Your own board firmware is written over at the next start.** Put your own file in the place of
  Creality's in the system. [docs/updates.md](../../docs/updates.md) names the folder.
- <a name="mcu_update-7"></a>**The extruder motor can show a version it does not have.** Read `/tmp/mcu_update.log`, it has
  the failure.
- <a name="mcu_update-8"></a>**The log of a failed board update is lost when you switch off.** Copy `/tmp/mcu_update.log` to
  a PC before you switch the printer off.
- <a name="mcu_util-2"></a>**The main board gets one second to answer, not three.** Switch the printer off and on: every
  start asks again.
- <a name="mcu_util_485-6"></a>**Every start waits for CFS boxes that do not exist.**
- <a name="swupdate_cmd-1"></a>**A failed system update is tried again at every start.** Take the stick out before you switch
  the printer on.
- <a name="upgrade-server-1"></a>**An update does not show how far it is.** Wait. A system update takes minutes and ends with
  a restart.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Your own board firmware is written over at the next start (mcu_update-6)</summary>

- **What you see:** Every board with another version than the file in the system is written anew at the next start, also when
  it has the newer one. Only the CFS compares the numbers. Firmware of your own is gone after one start.
- **When:** By hand: you wrote a board yourself, or put an older system on the printer.
- **Where:** `mcu_update:106` in Creality's image, [updates.md](../../docs/updates.md#how-a-board-is-written)
- **How to mend it:** Compare the numbers, and leave a program alone that is not Creality's (10 lines).
- **In a program of your own:** The printer asks before it replaces a program it does not know.

</details>

<details><summary>The extruder motor can show a version it does not have (mcu_update-7)</summary>

- **What you see:** For the extruder's motor the new version is noted also when its update failed. The version you read is
  then not the one on the board.
- **When:** After a fault: the update of this motor failed.
- **Where:** `mcu_update:207` in Creality's image
- **How to mend it:** Look at the answer of the update, not at that of the function (1 line).
- **In a program of your own:** A version is shown only after the board itself has said it.

<!-- text: mcu_update-7 -->

More under mcu_update-2.

<!-- end of the text -->

</details>

<details><summary>The log of a failed board update is lost when you switch off (mcu_update-8)</summary>

- **What you see:** The log about the update of the boards lies in memory. After switching off nobody can see any more why a
  board failed, and switching off is the advice for a failed board.
- **When:** After a fault: a board could not be written.
- **Where:** `mcu_update:11` in Creality's image
- **How to mend it:** Write it to the other logs (1 line).
- **In a program of your own:** The log of the last updates stays, and is part of the logs you can export.

</details>

<details><summary>The main board gets one second to answer, not three (mcu_util-2)</summary>

- **What you see:** The updater takes the first answer that does not come for a wrong one, and gives a board one second
  instead of three. A board that is a little late gets no new program in this start.
- **When:** After a fault: a board answers late.
- **Where:** [`mcu_util.c:270`](../../programs/mcu_util/mcu_util.c#L270)
- **How to mend it:** Begin with an empty answer (1 line).
- **In a program of your own:** A board gets all the time it was promised, and the screen says when one is missing.

<!-- text: mcu_util-2 -->

**Small ones**

- `mcu_util` takes its first missing answer for a bad one, so it gives up after 1 s instead of 3, and it accepts a version
  that was cut short.
- Its options `-H` and `-F`, which should skip the version checks, do nothing.
- Any answer that starts with the byte `75` counts as a handshake, noise included.
- `mcu_util_485` waits for three bytes too few before it checks a message, so an answer that comes in two pieces is lost.
- `retry remain:%d` prints a number that has nothing to do with the retries.
- With `-j`, everything that is not a CFS is left out without a word.
- A `version.json` without the list `CFSs` crashes `mcu_util_485` (read).
- A failed read of the image file sends old memory to the board (read).
- `mcu_update` compares versions without quotes, so an empty answer gives a shell error, and it discards its own service
  entry when it starts.

<!-- end of the text -->

</details>

<details><summary>Every start waits for CFS boxes that do not exist (mcu_util_485-6)</summary>

- **What you see:** Every start looks for CFS boxes three times, two seconds each, until it has found four. With fewer than
  four boxes each start takes about four seconds longer than it has to.
- **When:** Always, with fewer than four CFS boxes.
- **Where:** [`mcu_util_485.c:1296`](../../programs/mcu_util_485/mcu_util_485.c#L1296)
- **How to mend it:** Stop after a round that found nothing new (3 lines).
- **In a program of your own:** The printer remembers which boards it had, and waits only for those.

</details>

<details><summary>A failed system update is tried again at every start (swupdate_cmd-1)</summary>

- **What you see:** A system update that failed is tried again at every start, four times each, without a question. If its
  file is on a USB stick that is in the printer again, the system is installed then.
- **When:** After a fault: an update was cut off, or its file is gone or damaged.
- **Where:** `swupdate_cmd.sh:61` in Creality's image, `S99swupdate_autorun:12` in Creality's image,
  [system_update.md](../../notes/system_update.md#4-power-cut-at-each-step)
- **How to mend it:** Forget the order after the last try (1 line).
- **In a program of your own:** An update that was cut off goes on only after a question. One that failed is not tried again
  by itself.

</details>

<details><summary>An update does not show how far it is (upgrade-server-1)</summary>

- **What you see:** While a system or a CFS is updated, the screen does not say how far it is. It could show a number, but
  the updater always reports 0.
- **When:** Always, in an update.
- **Where:** [`ServerMessage.c:117`](../../programs/services/upgrade-server/Message/ServerMessage.c#L117),
  [`ServerMessage.c:1427`](../../programs/display_server/Message/ServerMessage.c#L1427)
- **How to mend it:** Read the steps that swupdate and the board updater print, and pass them on (40 lines).
- **In a program of your own:** Every update shows which part it writes and how far it is.

</details>

</details>

## Harmless

- <a name="mcu_update-9"></a>**Old notes about versions stay in place.**
- <a name="mcu_update-10"></a>**The board update needs a port that nothing uses.**
- <a name="mcu_util-3"></a>**A wrong block size crashes the updater.**
- <a name="mcu_util-4"></a>**Two options of the updater do nothing.**
- <a name="mcu_util_485-7"></a>**Every start erases a page in each CFS.**
- <a name="mcu_util_485-8"></a>**A board that got no data is called updated.**
- <a name="mcu_util_485-9"></a>**A changed version file crashes the updater.**
- <a name="swupdate_cmd-2"></a>**The log says "failed" after a good update.**
- <a name="upgrade-server-2"></a>**A second update order can crash the first.**
- <a name="upgrade-server-3"></a>**The update of the main board through this program never works.**
- <a name="upgrade-server-4"></a>**A failed start ends in a crash instead of a message.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Old notes about versions stay in place (mcu_update-9)</summary>

- **What you see:** If the updater does not know the board or the model, the notes about the versions stay as the last run
  left them.
- **When:** After a fault: the printer has lost its model name.
- **Where:** `mcu_update:313` in Creality's image
- **How to mend it:** Delete the notes first (1 line).

<!-- text: mcu_update-9 -->

More under mcu_update-2.

<!-- end of the text -->

</details>

<details><summary>The board update needs a port that nothing uses (mcu_update-10)</summary>

- **What you see:** Without one serial port, which the K2 Plus does not use, no board gets an update at all.
- **When:** By hand: a Linux of your own that does not have /dev/ttyS4.
- **Where:** `mcu_update:287` in Creality's image
- **How to mend it:** Ask only for the ports that are used (1 line).

<!-- text: mcu_update-10 -->

More under [fstab-2](system.md).

<!-- end of the text -->

</details>

<details><summary>A wrong block size crashes the updater (mcu_util-3)</summary>

- **What you see:** A board that asks for blocks of 18 KB or more ends the updater with a crash after the board has agreed to
  the update.
- **When:** Not known to happen: no board of the K2 Plus asks for that.
- **Where:** [`mcu_util.c:200`](../../programs/mcu_util/mcu_util.c#L200)
- **How to mend it:** Refuse a size that does not fit (2 lines).

<!-- text: mcu_util-3 -->

**An odd block size aborts the update halfway (tested)**

**How likely:** not known to happen. **You notice:** the update breaks off.

A main or nozzle board that asks for blocks of 18 KB or more ends `mcu_util` with a crash after the board has accepted
the update.

<!-- end of the text -->

</details>

<details><summary>Two options of the updater do nothing (mcu_util-4)</summary>

- **What you see:** Two options that should skip the comparison of the versions do nothing.
- **When:** By hand: you start the updater yourself with -H or -F.
- **Where:** [`mcu_util.c:103`](../../programs/mcu_util/mcu_util.c#L103)
- **How to mend it:** Take them out (2 lines).

<!-- text: mcu_util-4 -->

More under mcu_util-2.

<!-- end of the text -->

</details>

<details><summary>Every start erases a page in each CFS (mcu_util_485-7)</summary>

- **What you see:** At every start each CFS is told to erase the page with its small database, whether it gets a new program
  or not. The box writes the page again when something changes.
- **When:** Always, with a CFS.
- **Where:** [`mcu_util_485.c:1304`](../../programs/mcu_util_485/mcu_util_485.c#L1304)
- **How to mend it:** Send it only before an update (1 line).
- **In a program of your own:** A start writes nothing that has not changed.

<!-- text: mcu_util_485-7 -->

More under mcu_util_485-3.

<!-- end of the text -->

</details>

<details><summary>A board that got no data is called updated (mcu_util_485-8)</summary>

- **What you see:** A board that asks for blocks of size 0 gets no data and is reported as updated all the same.
- **When:** Not known to happen.
- **Where:** [`mcu_util_485.c:1198`](../../programs/mcu_util_485/mcu_util_485.c#L1198)
- **How to mend it:** Mark the board as failed (1 line).

<!-- text: mcu_util_485-8 -->

More under mcu_update-2.

<!-- end of the text -->

</details>

<details><summary>A changed version file crashes the updater (mcu_util_485-9)</summary>

- **What you see:** If the file with the versions for the CFS lacks its list, the updater crashes.
- **When:** By hand: a changed `version.json`.
- **Where:** [`mcu_util_485.c:942`](../../programs/mcu_util_485/mcu_util_485.c#L942)
- **How to mend it:** Look whether the list is there (2 lines).

<!-- text: mcu_util_485-9 -->

More under mcu_util-2.

<!-- end of the text -->

</details>

<details><summary>The log says "failed" after a good update (swupdate_cmd-2)</summary>

- **What you see:** The log of a system update says "update failed 0" when all went well.
- **When:** Always.
- **Where:** `swupdate_cmd.sh:60` in Creality's image
- **How to mend it:** Write what happened (1 line).

</details>

<details><summary>A second update order can crash the first (upgrade-server-2)</summary>

- **What you see:** A second order to update, while one runs, takes the list away that the first one still reads. The update
  service can crash then, and nobody hears how the first update ended.
- **When:** Never seen: the main program lets no second order through. It would have to end and come back in the middle of an
  update.
- **Where:** [`ServerMessage.c:498`](../../programs/services/upgrade-server/Message/ServerMessage.c#L498)
- **How to mend it:** Refuse an order while one runs (3 lines).
- **In a program of your own:** An update that runs cannot be disturbed by another order.

<!-- text: upgrade-server-2 -->

At `0x12e20`.

<!-- end of the text -->

</details>

<details><summary>The update of the main board through this program never works (upgrade-server-3)</summary>

- **What you see:** This program cannot update the main board: it looks for the new file where nobody ever puts its name. A
  K2 Plus does not need it, its boards are updated at the start.
- **When:** Never on a K2 Plus.
- **Where:** [`ServerMessage.c:366`](../../programs/services/upgrade-server/Message/ServerMessage.c#L366),
  [`ServerMessage.c:415`](../../programs/services/upgrade-server/Message/ServerMessage.c#L415)
- **How to mend it:** Read the name from the order (1 line).

<!-- text: upgrade-server-3 -->

At `0x13354`. The update also counts as done when the answer of the flashing service has "100" in it anywhere.

<!-- end of the text -->

</details>

<details><summary>A failed start ends in a crash instead of a message (upgrade-server-4)</summary>

- **What you see:** When the system is out of memory at the start, the program crashes where a message was meant. The same
  holds for the service of the laser head.
- **When:** After a fault.
- **Where:** [`Main.c:47`](../../programs/services/upgrade-server/UserMain/Main.c#L47),
  [`Main.c:47`](../../programs/services/burn-server/UserMain/Main.c#L47)
- **How to mend it:** Look whether the start worked (3 lines).

<!-- text: upgrade-server-4 -->

`upgrade-server` at `0x125b8`, `burn-server` at `0x12350`.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`swupdate` writes the system. `/etc/init.d/mcu_update` starts `mcu_util` for the main and nozzle board and `mcu_util_485` for
the boards on the RS485 bus. `1.1.7.0` to `1.1.8.2` ship the same files. What they do when all goes well is in
`notes/protocol/flashing.md`. "Tested" in the texts means that Creality's program ran against a simulated board that answered
this way. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**If you write an updater**

- Bring every board into its bootloader yourself and ask for its version again before you write.
- Take the image from a list by the exact board type, and refuse when none fits. Never write another board's image.
- Match each answer to its request by address, command and status. Drop a message that is not complete after a short gap.
- Never repeat a request in the middle of an update without asking the board where it stands.
- End every path, also a failed one, with a start command or a power cycle.
- After the update, start the board and compare the version it reports with the image.
- Never write a board as an answer to a connection error, as `master-server` does ([userland.md](master_server.md)).

</details>
