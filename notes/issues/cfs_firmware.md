# The CFS box: known issues

This is how the program inside the CFS behaves, the box that feeds four spools. What the printer does with it stands on
[CFS](box_wrapper.md), the drying box on [CFS Pro](cfs_pro.md). Every version from `1.1.7.0` to `1.1.8.2` ships the same
program.

**Worth knowing first:**

<!-- first: cfs0-7 cfs0-6 cfs0-3 cfs0-2 cfs0-5 -->
1. [The first load after switching on can fail](#cfs0-7). Press Retry, the second load works.
2. [A spool pushed in during a colour change stops the print](#cfs0-6). Do not put a spool in while the box changes the
   colour. After [FS2840](../../docs/errors.md#2840) do what stands there, it has no Retry.
3. [A spool put in during a print is not drawn in](#cfs0-3). Push the end in until you feel firm resistance. After
   [FR2835](../../docs/errors.md#2835) press Retry and keep pushing gently for about a minute, until the gear pulls.
4. [The box can stop feeding in the middle of a print](#the-box-can-stop-feeding-in-the-middle-of-a-print). At
   [FO0528](../../docs/errors.md#528) turn the spool by hand until it runs freely, then press Resume. From then on look now
   and then whether filament comes out.
5. [Nothing restarts the box when its program stops](#cfs0-5). Switch the printer off, wait ten seconds, switch it on, and
   continue the print when the screen shows the spools.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: cfs0 -->

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### The box can stop feeding in the middle of a print

- **What you see:** The box stops feeding in the middle of a print and never starts again. The box says nothing, and its lamp
  breathes on. After about 40 seconds the printer notices it and pauses ([FO0528](../../docs/errors.md#528)), but only once
  in a print. The next time the print goes on in the air.
- **When:** After a fault, and rarely: the spool drags or the box's gear slips, so that less filament comes than the print
  takes. A spool that is stuck is reported.
- **What to do:** At [FO0528](../../docs/errors.md#528) turn the spool by hand until it runs freely, then press Resume. From
  then on look now and then whether filament comes out.

<details><summary>For programmers: cfs0-2</summary>

- **Where:** [`print_follow.c:60`](../../firmware/cfs/src/app_l3up/print_follow.c#L60),
  [`print_follow.c:65`](../../firmware/cfs/src/app_l3up/print_follow.c#L65)
- **How to mend it:** Look at the "buffer is empty" switch again after a feed that ended early (3 lines).
- **In a program of your own:** The feed follows the buffer all the time, and a feed that brings less than the print takes is
  reported before the buffer is empty.

<!-- text: cfs0-2 -->

`follow_judge` looks at the wheel once the hub has pushed for 10 s without a full buffer. Under 5 mm it reports `52`, from 40
mm on or after three "buffer is empty" events `51`. Between the two it stops the hub, clears `free` and reports nothing. The
next feed starts with the falling edge of the "empty" switch. While the buffer stays empty that switch stays pressed, so
there is no edge.

Played with stock's image and with ours in the emulated box: the hub's gear slips from a moment on in which the hub rests,
the print takes 2.33 mm/s. The hub brings 14 mm in 10 s and stops, 2 s later the buffer is empty, and the state's result
stays `00` for the 70 s of the slip and the 28 s after it. When the slip begins in the middle of a refill, the switch closes
a second time, the 10 s start anew, and `52` is reported. The order `04` print, which Klipper sends with RESUME, starts the
hub while the buffer is empty: full after 2 s. Klipper reads the wheel every 3 s and only writes it into its log
(`box_wrapper.py`, `stats`).

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="cfs0-3"></a>**A spool put in during a print is not drawn in.** Push the end in until you feel firm resistance.
  After [FR2835](../../docs/errors.md#2835) press Retry and keep pushing gently for about a minute, until the gear pulls.
- <a name="cfs0-4"></a>**A slot's sensor that sticks hides an empty spool.** Look at the lamp of an empty slot: it must be
  dark. If it is blue, clean the clip behind the entry.
- <a name="cfs0-5"></a>**Nothing restarts the box when its program stops.** Switch the printer off, wait ten seconds, switch
  it on, and continue the print when the screen shows the spools.
- <a name="cfs0-6"></a>**A spool pushed in during a colour change stops the print.** Do not put a spool in while the box
  changes the colour. After [FS2840](../../docs/errors.md#2840) do what stands there, it has no Retry.
- <a name="cfs0-7"></a>**The first load after switching on can fail.** Press Retry, the second load works.
- <a name="cfs0-8"></a>**When a feed does not start, the box goes on as if it had, or gives up.** Take the filament out, cut
  its end straight and put it in again.
- <a name="cfs0-22"></a>**Damaged messages to the box are not fully checked.** Do not connect anything of your own to that
  cable while you print.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A spool put in during a print is not drawn in (cfs0-3)</summary>

- **What you see:** A spool that you put in during a print or a pause stays where your hand left it, also after the print,
  and its tag is not read. If the slot's gear has not caught it, the next load from this slot stops with
  [FR2835](../../docs/errors.md#2835).
- **When:** Always, when a spool goes in while a print runs or is paused.
- **Where:** [`preload.c:433`](../../firmware/cfs/src/app_l3up/preload.c#L433),
  [`engine.c:142`](../../firmware/cfs/src/app_l3up/engine.c#L142)
- **How to mend it:** Keep the slot in the queue and draw it in when the box is free (3 lines).
- **In a program of your own:** A new spool is drawn in and its tag read at the next moment in which the box is free, also
  during a print.

<!-- text: cfs0-3 -->

`preload_slot_watch` sees the strand and tells the printer, but puts the slot into the queue only while the box is idle and
drawing in is allowed. A print begins with `0D` off and `0F` 1, so it is not. `STATE_IDLE` empties the queue in every other
state. Even in an idle box nothing is drawn in while filament of another slot stands in the hub.

Played with both images: a strand put in during the print, and one put in during a pause, had not moved 20 s later, nor 48 s
after the print. When the slot's gear holds it, the load from it works. When only the sensor sees it, stage 0 ends with `05`
after 7 s, Klipper pulls back, tries once more, and shows FR2835. Taken out and put in again it is not drawn in either: the
box stands in its error state. The gear turns again after Retry, once the nozzle is hot, for 7 s at most.

<!-- end of the text -->

</details>

<details><summary>A slot's sensor that sticks hides an empty spool (cfs0-4)</summary>

- **What you see:** When the sensor at a slot's entry sticks, the box thinks that there is filament although the spool is
  empty. The refill from the next slot does not start. The print stops with [FB2847](../../docs/errors.md#2847) or
  [FR2835](../../docs/errors.md#2835) instead.
- **When:** After a fault: dust or a bit of filament holds the sensor's clip. Users of K2 printers tell of it in Creality's
  forum.
- **Where:** [`input.c:15`](../../firmware/cfs/src/app_l3up/input.c#L15),
  [`print_follow.c:52`](../../firmware/cfs/src/app_l3up/print_follow.c#L52)
- **How to mend it:** Compare the sensor with the wheel: filament there and nothing moves is a fault of its own (10 lines).
- **In a program of your own:** Two sensors that contradict each other are reported as that, with the name of the slot.

<!-- text: cfs0-4 -->

Two users describe it in Creality's forum
([thread](https://forum.creality.com/t/no-matching-automatic-refill-filament/33910)): bits of filament under the metal clip
of the inlet's sensor. The refill waits for result `50`, which hangs on this sensor alone. Without it the wheel stands, and
the feed ends with `52`. A load from the slot runs its feeder for 7 s and ends with `05`.

<!-- end of the text -->

</details>

<details><summary>Nothing restarts the box when its program stops (cfs0-5)</summary>

- **What you see:** When the box's program stops, it stays silent until somebody switches it off. Nothing starts it again, as
  it does in the CFS Pro. You see it by the lamp of the slot in use: it stands still instead of breathing.
- **When:** After a fault. No log shows it.
- **Where:** [`startup.c:31`](../../firmware/cfs/src/app_l3up/startup.c#L31)
- **How to mend it:** Start the chip's watchdog and feed it from the thread that answers the printer (5 lines).
- **In a program of your own:** Every board has a watchdog, and the printer tells which one restarted.

<!-- text: cfs0-5 -->

Nothing in the program starts the free or the window watchdog. Played with both images, a crash and an endless loop in the
thread of the RS485 line: no answer any more, and the lamps stand as they were, also after more than a minute. The four red
lamps of a silent line do not come, because their thread stands too.

<!-- end of the text -->

</details>

<details><summary>A spool pushed in during a colour change stops the print (cfs0-6)</summary>

- **What you see:** A spool that you push into an empty slot while a colour change runs can stop the change with
  [FS2840](../../docs/errors.md#2840) and a pause: the box begins to draw it in and refuses the load.
- **When:** Rare: it takes the few seconds between the unload and the load, and a slot whose spool has ended in this print.
- **Where:** [`feeding.c:160`](../../firmware/cfs/src/app_l3up/feeding.c#L160),
  [`engine.c:144`](../../firmware/cfs/src/app_l3up/engine.c#L144)
- **How to mend it:** Let the load wait until the strand is drawn in (5 lines).
- **In a program of your own:** The printer orders each movement of the box; nothing moves by itself during a change.

<!-- text: cfs0-6 -->

Played with both images: a strand put into the slot 0.6 s before stage 0 of another slot. Stage 0 answers `03` because the
engine is in the step that tightens the strand. Klipper shows FS2840 and pauses, although its own second try then loads.
Drawing in is allowed only from the end of a spool until the next strand stands in that slot.

<!-- end of the text -->

</details>

<details><summary>The first load after switching on can fail (cfs0-7)</summary>

- **What you see:** The first load after switching on can fail as if the extruder did not pull. The box stands still for
  about 0.4 seconds once after each start, and misses a turn of its measuring wheel when that falls into a load.
- **When:** Rare: mostly the standstill is over before the first load.
- **Where:** [`segger_rtt.c:96`](../../firmware/cfs/src/segger_rtt/segger_rtt.c#L96),
  [`encoder.c:1`](../../firmware/cfs/src/app_l3up/encoder.c#L1)
- **How to mend it:** Drop debug text when nobody reads it (1 line).
- **In a program of your own:** Debug text never stops a program: what nobody reads is dropped.

<!-- text: cfs0-7 -->

The box writes debug text into a buffer of 1024 bytes that nothing in the printer reads. The first time it is full,
`rtt_write_wait` waits 524,288 rounds and holds the interrupts back meanwhile; later waits are 4,096 rounds. In the image:
`0x08024e6e`. Seen: 391 ms on a printer in two starts; 515 ms in the emulator with its slower processor. One reply to
`GET_BOX_STATE` takes that long instead of a few ms.

The wheel loses count when it turns more than half a turn, 12.9 mm, between two readings (`0x0800cdda`). That a load fails by
it was seen in a simulation with stock's program, never on a printer.

<!-- end of the text -->

</details>

<details><summary>When a feed does not start, the box goes on as if it had, or gives up (cfs0-8)</summary>

- **What you see:** The start of a feed is tried three times. When the filament never moved, the box goes on as if it had.
  When it moved only at the last try, the box gives up.
- **When:** After a fault: the box does not grip the filament.
- **Where:** [`hub.c:300`](../../firmware/cfs/src/app_l3up/hub.c#L300)
- **How to mend it:** Remember whether it moved apart from the number of tries (3 lines).
- **In a program of your own:** Every try has a result of its own, and the last one decides.

<!-- text: cfs0-8 -->

The number of tries goes down after each one, so it ends at 255 when none moved the wheel by 5 mm, and at 0 when only the
last one did. Stock fails at 0 and goes on at any other number. In the image: `0x08003efa`. Replayed with stock's function.

<!-- end of the text -->

</details>

<details><summary>Damaged messages to the box are not fully checked (cfs0-22)</summary>

- **What you see:** A damaged or forged message on the cable between printer and box can harm the memory of its program.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Every message is checked before it is stored.

</details>

</details>

## Annoying, but the print goes on

- <a name="cfs0-1"></a>**After 1.7 km of filament one load fails.** The printer tries it again by itself.
- <a name="cfs0-10"></a>**The box answers nothing while it moves filament.** Wait until the box stands still.
- <a name="cfs0-11"></a>**Four red lamps, one after the other: the printer does not answer.** Switch the printer off, check
  the cable between printer and box, switch it on.
- <a name="cfs0-12"></a>**A broken humidity sensor is not noticed.** Switch the printer off and on when the humidity never
  changes.
- <a name="cfs0-13"></a>**A slot can stay empty, or full, on the screen after a change of spools.** Take the spool out and
  put it in again.
- <a name="cfs0-14"></a>**The percentage of a small spool is wrong.** Weigh the spool when it matters.
- <a name="cfs0-15"></a>**A box can show up late after switching on.** Wait a minute after switching on.
- <a name="cfs0-16"></a>**A feed can end too early when the wheel turns back.** Press Retry.
- <a name="cfs0-17"></a>**A load can fail when one message is disturbed.** Press Retry.
- <a name="cfs0-18"></a>**A tag can be read wrong when the reader fails.** Set the filament on the screen.
- <a name="cfs0-19"></a>**Some kinds of tags cannot be read.** Take tags of the kind MIFARE Classic 1K, as Creality's are.
- <a name="cfs0-21"></a>**You cannot write tags for your own spools.** Set the filament of the slot on the screen.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>After 1.7 km of filament one load fails (cfs0-1)</summary>

- **What you see:** After about 1,694 m of filament the box's measuring wheel jumps from its highest number to its lowest.
  Only a load that begins at this moment fails, and the printer tries it once more by itself.
- **When:** Rare: about five kilograms without switching the box off. Nothing in the printer sets the wheel back to zero.
- **Where:** [`wheel.c:33`](../../firmware/cfs/src/app/wheel.c#L33)
- **How to mend it:** Count in steps that may wrap and compare differences (3 lines), or set it to zero at each print.
- **In a program of your own:** Distances are differences of whole steps, never of an absolute position.

<!-- text: cfs0-1 -->

The count holds 2^31 steps, 1,693.6 m. Played with stock's image and with ours, the count set close to its end: when the jump
falls into the first 20 mm behind the hub, stage 0 ends with `09` (FO2838), and Klipper's own second try loads. When it falls
into the way up to the head, into the print or into the unload, every step still answers "done"; only the reading goes from
-1693476 to 1693555 mm.

<!-- end of the text -->

</details>

<details><summary>The box answers nothing while it moves filament (cfs0-10)</summary>

- **What you see:** While the box pulls filament back or draws a spool in, it answers no question and cannot be stopped. That
  is also why the screen shows no temperature and humidity for the first two to three minutes after a start.
- **When:** Always, for 13 to 18 seconds in each unload, and at each start with spools in the box.
- **Where:** [`pull_back.c:182`](../../firmware/cfs/src/app_l3up/pull_back.c#L182),
  [`preload.c:452`](../../firmware/cfs/src/app_l3up/preload.c#L452)
- **How to mend it:** Answer the state from a thread of its own (30 lines).
- **In a program of your own:** Listening and moving are two threads: the box tells at any time what it does, and Stop stops
  it.

<!-- text: cfs0-10 -->

The thread of the RS485 line does the moving itself. Times from logs of a printer: 131 unloads took 12.8 to 17.8 s. A drawing
in with a tag takes up to three minutes for a slot.

<!-- end of the text -->

</details>

<details><summary>Four red lamps, one after the other: the printer does not answer (cfs0-11)</summary>

- **What you see:** Four red lamps that light up one after the other mean that the box has heard nothing from the printer for
  a minute. The printer's own message is [FS2831](../../docs/errors.md#2831), and it comes once.
- **When:** After a fault: a loose cable, or a printer whose software does not run.
- **Where:** [`rs485_receive.c:198`](../../firmware/cfs/src/app_l3up/rs485_receive.c#L198)
- **How to mend it:** Name it in the manual and on the page of the message (text).
- **In a program of your own:** A lamp picture means one thing, and the screen says it in words.

<!-- text: cfs0-11 -->

`heartbeat_thread` waits 60 s for a command and then asks for lamp picture 0, four red lamps one after the other, half a
second each. Played with both images: the picture starts a minute after the last question. Creality's page of error codes
says for FS2831 "All four slots flash red".

<!-- end of the text -->

</details>

<details><summary>A broken humidity sensor is not noticed (cfs0-12)</summary>

- **What you see:** When the sensor for temperature and humidity fails while the box runs, box and screen go on showing its
  last numbers.
- **When:** After a fault of the sensor. It is tested only when the box starts.
- **Where:** [`lcd_bus.c:155`](../../firmware/cfs/src/app_l3up/lcd_bus.c#L155)
- **How to mend it:** Look at the result of the reading and show no number after a failed one (4 lines).
- **In a program of your own:** A number that is older than a minute is not shown.

</details>

<details><summary>A slot can stay empty, or full, on the screen after a change of spools (cfs0-13)</summary>

- **What you see:** The box tells the printer once that a spool was put in or taken out. When this one answer gets lost, the
  screen shows the slot as it was before.
- **When:** After a fault: a disturbed message at this moment.
- **Where:** [`rs485.c:124`](../../firmware/cfs/src/app_l3up/rs485.c#L124)
- **How to mend it:** Repeat it until the printer has asked for the slots (10 lines).
- **In a program of your own:** The box always tells the whole state of its slots, never only a change.

**A slot can stay empty, or full, on the screen after a change of spools** (cfs6-6)

- **What you see:** The CFS Pro tells the printer once that a spool was put in or taken out. When this one answer gets lost,
  the screen shows the slot as it was before.
- **When:** After a fault: a disturbed message at this moment.
- **Where:** [`comm.c:607`](../../firmware/cfs_pro/src/app/comm.c#L607)
- **How to mend it:** Repeat it until the printer has asked for the slots (10 lines).
- **In a program of your own:** The box always tells the whole state of its slots, never only a change.

</details>

<details><summary>The percentage of a small spool is wrong (cfs0-14)</summary>

- **What you see:** The box measures a spool with a tag as if it were one of 1 kg with a core of 96 mm and a rim of 172 mm,
  but in the print it counts down by the length on the tag. A full spool of 500 g that is as wide and has a smaller rim
  starts at about 50 % and shows 0 % when half of it is still there.
- **When:** Always, with spools of other sizes that have a tag.
- **Where:** [`preload.c:382`](../../firmware/cfs/src/app_l3up/preload.c#L382),
  [`tag.c:365`](../../firmware/cfs/src/app_l3up/tag.c#L365)
- **How to mend it:** Measure against the length on the tag as well (5 lines).
- **In a program of your own:** Kinds of spool are a list that can be added to.

**The warning about a nearly empty spool is often wrong for small spools** (display-server-2)

- **What you see:** Before a print the screen compares its weight with what is left on a spool with a tag, and counts every
  percent as ten grams. That fits a spool of 1 kg. For a small one the warning can come too early, and for a narrow one not
  at all.
- **When:** At times: a small spool with a tag that is nearly empty.
- **Where:** [`ui_screen_Preview.c:1328`](../../programs/display_server/k1_horizontal_ui/ui_screen_Preview.c#L1328),
  [`preload.c:382`](../../firmware/cfs/src/app_l3up/preload.c#L382),
  [`tag.c:370`](../../firmware/cfs/src/app_l3up/tag.c#L370)
- **How to mend it:** Use the spool's own weight and length from its tag, in the box and here (15 lines).
- **In a program of your own:** The box reports grams, and nobody else works them out.

</details>

<details><summary>A box can show up late after switching on (cfs0-15)</summary>

- **What you see:** A box answers the search for new boxes after a random time of up to a second, and the printer listens for
  a second. It is then found some rounds later. Two boxes can also answer at the same time.
- **When:** At times, more often with several boxes.
- **Where:** [`auto_addr.c:101`](../../firmware/cfs/src/app_l3up/auto_addr.c#L101)
- **How to mend it:** Answer within half a second, and make the number from the chip's own (2 lines).
- **In a program of your own:** The number of a box is remembered, and the search is only for new ones.

<!-- text: cfs0-15 -->

In the image: `0x0800abf6`. The delay is drawn after setting the random numbers' start to the milliseconds since power-on, so
two boxes that heard the question at the same millisecond of their life draw the same delay.

<!-- end of the text -->

</details>

<details><summary>A feed can end too early when the wheel turns back (cfs0-16)</summary>

- **What you see:** When the measuring wheel turns a little backwards during a feed, the box takes that for a standstill and
  ends the feed.
- **When:** Not known.
- **Where:** [`hub.c:262`](../../firmware/cfs/src/app_l3up/hub.c#L262)
- **How to mend it:** Compare numbers, not their bits (2 lines).

<!-- text: cfs0-16 -->

In the image: `0x08003e74`, `0x0800472c`. The difference of two readings is compared by its bits as a whole number; a
negative one is then smaller than every positive one.

<!-- end of the text -->

</details>

<details><summary>A load can fail when one message is disturbed (cfs0-17)</summary>

- **What you see:** While the box fills the buffer at the end of a load, it does not answer a message that arrived damaged.
  The printer waits until its own time is over.
- **When:** After a fault: a disturbed line.
- **Where:** [`feeding.c:205`](../../firmware/cfs/src/app_l3up/feeding.c#L205)
- **How to mend it:** Send the answer for a wrong checksum that is already in the program (2 lines).
- **In a program of your own:** A damaged message is always answered with "send again".

<!-- text: cfs0-17 -->

In the image: `0x08025eb2`. The answer for a wrong checksum stands in the code and is never sent.

<!-- end of the text -->

</details>

<details><summary>A tag can be read wrong when the reader fails (cfs0-18)</summary>

- **What you see:** When the reader for the tags does not answer, the box goes on with whatever its memory held. The slot
  shows no filament or a wrong one.
- **When:** After a fault of a reader.
- **Where:** [`rfid.c:160`](../../firmware/cfs/src/app_l3up/rfid.c#L160)
- **How to mend it:** Look at the result of each reading (12 places).
- **In a program of your own:** A reading that failed is unknown, never a value.

<!-- text: cfs0-18 -->

In the image: `0x0800be3a`. A reading that got no answer leaves the value unset, and twelve places use it.

<!-- end of the text -->

</details>

<details><summary>Some kinds of tags cannot be read (cfs0-19)</summary>

- **What you see:** Tags of the kind MIFARE Classic 4K are not read, although their numbers are complete: the box asks them
  for a second part that they do not have.
- **When:** By hand: with a tag of your own.
- **Where:** [`rfid.c:400`](../../firmware/cfs/src/app_l3up/rfid.c#L400)
- **How to mend it:** Look at the bit that says whether more follows (2 lines).

<!-- text: cfs0-19 -->

In the image: `0x0800c53c`. Every card that does not announce itself with `04 00` is asked for a longer number. A MIFARE
Classic 4K with a number of 4 bytes announces `02 00`.

<!-- end of the text -->

</details>

<details><summary>You cannot write tags for your own spools (cfs0-21)</summary>

- **What you see:** The box reads only tags that are locked with Creality's key and hold a number of Creality's list. A tag
  of your own shows nothing.
- **When:** Always.
- **Where:** [`tag.c:1`](../../firmware/cfs/src/app_l3up/tag.c#L1)
- **How to mend it:** Read an open format beside it (a few hundred lines).
- **In a program of your own:** Read an open format for tags beside Creality's, so that every spool can have one.

</details>

</details>

## Harmless

- <a name="cfs0-9"></a>**A question right behind another one gets lost during a load.**
- <a name="cfs0-20"></a>**The box does not note which tag it has opened, without harm.**
- <a name="cfs0-23"></a>**Security: a key for tags is badly guarded.**
- <a name="cfs0-24"></a>**One order of the CFS never works.**
- <a name="cfs0-25"></a>**Four orders for the factory answer wrongly.**
- <a name="cfs0-26"></a>**Three lamp pictures keep other work waiting.**
- <a name="cfs0-27"></a>**Small faults without an effect in the feed.**
- <a name="cfs0-28"></a>**Texts and tests of the factory with small faults.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A question right behind another one gets lost during a load (cfs0-9)</summary>

- **What you see:** While the box pushes filament up to the head, it misses a question that comes less than 20 ms after a
  message to another board. The load can then stop because the box did not answer.
- **When:** Not known whether Klipper ever asks that close behind another message. It matters to who writes a program of
  their own.
- **Where:** [`feeding.c:210`](../../firmware/cfs/src/app_l3up/feeding.c#L210)
- **How to mend it:** Look for the question anywhere in what came in, not only at its beginning (10 lines).
- **In a program of your own:** Listening and moving are two threads: a question is answered at any time.

<!-- text: cfs0-9 -->

In stage 4 the box empties the line itself every 20 ms and keeps only a question of stage 5 or 6 to itself that stands at the
very front. In the image: `0x08025eb2`. Runs of stock's program on a simulated line: 25 of 26 questions lost right behind
another message, 3 of 25 after 20 ms, none from 22 ms on.

<!-- end of the text -->

</details>

<details><summary>The box does not note which tag it has opened, without harm (cfs0-20)</summary>

- **What you see:** The box remembers which part of a tag it has opened, but not of which tag. That does no harm: before it
  reads it picks the tag anew and forgets what was open.
- **When:** Always, without effect.
- **Where:** [`rfid.c:438`](../../firmware/cfs/src/app_l3up/rfid.c#L438)
- **How to mend it:** Forget it when another tag comes (2 lines).

<!-- text: cfs0-20 -->

In the image: `0x0800d39e`. One byte holds the opened sector for both readers and all cards.

<!-- end of the text -->

</details>

<details><summary>Security: a key for tags is badly guarded (cfs0-23)</summary>

- **What you see:** The box guards a key for reading tags badly.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A program never prints a key.

</details>

<details><summary>One order of the CFS never works (cfs0-24)</summary>

- **What you see:** The order `BOX_EXTRUDE_2_PROCESS` is always refused: Klipper sends two values with it and the box expects
  one.
- **When:** By hand: nothing in the printer uses it.
- **Where:** [`rs485_dispatch.c:123`](../../firmware/cfs/src/app_l3up/rs485_dispatch.c#L123)
- **How to mend it:** Let the box take two values (1 line).

<!-- text: cfs0-24 -->

In the image: `0x0800f640`. Command `13`: the box expects one byte of data, Klipper sends two, and the answer is `01`.

<!-- end of the text -->

</details>

<details><summary>Four orders for the factory answer wrongly (cfs0-25)</summary>

- **What you see:** The order to run one feeder motor is refused, because the box checks a clock instead of the slot. Two
  others answer under each other's number, and the short number of the box can be the same for two boxes.
- **When:** Never with this printer: nothing sends them.
- **Where:** [`rs485_dispatch.c:193`](../../firmware/cfs/src/app_l3up/rs485_dispatch.c#L193),
  [`rs485_dispatch.c:300`](../../firmware/cfs/src/app_l3up/rs485_dispatch.c#L300),
  [`rs485_cmds.c:42`](../../firmware/cfs/src/app_l3up/rs485_cmds.c#L42)
- **How to mend it:** Check the slot, answer under the own number, send the whole number of the chip (4 lines).

<!-- text: cfs0-25 -->

Command `06` checks a value of the clock where it should check the slot, so it is refused from the first milliseconds after
power-on (`0x0800f470`). `52` and `53` answer under each other's number (`0x0800f764`). `5B` gives an identity of 8 bytes in
which 64 bits of the chip's number are mixed into 32 (`0x0800f1ba`).

<!-- end of the text -->

</details>

<details><summary>Three lamp pictures keep other work waiting (cfs0-26)</summary>

- **What you see:** The lamp pictures "off", "all blue" and "all red" are drawn without a break. The watch over the buffer
  would stand still meanwhile.
- **When:** By hand: with a lamp order that the printer does not send, or in the factory's test.
- **Where:** [`led_thread.c:240`](../../firmware/cfs/src/app_l3up/led_thread.c#L240)
- **How to mend it:** Rest half a second in these pictures too (1 line).

<!-- text: cfs0-26 -->

In the image: `0x080109d8`. Any number that the box does not know is drawn without a break too. Whatever runs at a lower
priority than the lamps stands still meanwhile, the console as well.

<!-- end of the text -->

</details>

<details><summary>Small faults without an effect in the feed (cfs0-27)</summary>

- **What you see:** The first reading of the wheel in an unload is compared with a chance value, and starting one feeder
  motor clears the marks "blocked" of all of them. Neither changes what the box does.
- **When:** Always.
- **Where:** [`pull_back.c:67`](../../firmware/cfs/src/app_l3up/pull_back.c#L67),
  [`feeder_drive.c:197`](../../firmware/cfs/src/app_l3up/feeder_drive.c#L197)
- **How to mend it:** Read the wheel once before, clear only the own mark (2 lines).

<!-- text: cfs0-27 -->

The unload counts readings without movement, and 150 of them end it, so one more or less changes nothing (`0x0800499a`). The
marks of blocked motors only show in a console command (`0x08010232`). The answer "one more byte" to the reader chips goes to
the clock line instead of the data line (`0x0800bd9a`); the box only reads single bytes, where that makes no difference.

<!-- end of the text -->

</details>

<details><summary>Texts and tests of the factory with small faults (cfs0-28)</summary>

- **What you see:** Two help texts of the box's console miss a line or print numbers without a meaning, and the factory's
  long test prints the way of the filament from a wrong start.
- **When:** By hand: at the test connector inside the case.
- **Where:** [`lcd_bus.c:169`](../../firmware/cfs/src/app_l3up/lcd_bus.c#L169),
  [`aging.c:111`](../../firmware/cfs/src/app_l3up/aging.c#L111)
- **How to mend it:** Mend the texts (5 lines).

<!-- text: cfs0-28 -->

In the image: `lcd` `0x0800a84e`, `led_test` `0x08010d66`, the aging test of the feeder `0x08012fe2`.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

---

Addresses are those of `cfs0_050_G32-cfs0_000_153` as it runs. The commands are in the [CFS protocol](../../docs/cfs/protocol.md),
the board in [`cfs0_153`](../boards/cfs0_153.md), the way of the filament in [`cfs_feed.decode.md`](../cfs_feed.decode.md).
