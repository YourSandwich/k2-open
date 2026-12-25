# Belt tension: known issues

The K2 Plus measures the tension of its belts and tightens them by itself. This is how Creality's version of that behaves.

**Worth knowing first:**

<!-- first: belt_mdl-1 belt_mdl-2 bet0-2 belt_mdl-4 -->
1. [A belt that is too tight is never loosened](#belt_mdl-1). Loosen that belt by hand, then start the belt tension again.
2. [A slack belt can give the message "abnormal belt tension"](#belt_mdl-2). Tighten the belt a little by hand and start
   again.
3. [Other traffic on the cable can spoil the belt measurement](#bet0-2). Switch the printer off and on when a belt shows 0 or
   a number that cannot be, and measure again.
4. [A belt sensor that stands still lets the printer tighten on and
   on](#a-belt-sensor-that-stands-still-lets-the-printer-tighten-on-and-on). Stay beside it and keep your hands out, the head
   moves. Switch the printer off when the spindle of the belt turns for more than half a minute without a break.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: belt_mdl bet0 -->

## Dangerous

Somebody or the printer can come to harm.

### A belt sensor that stands still lets the printer tighten on and on

- **What you see:** The automatic belt tension moves its slider until the sensor reads enough. If the number does not change,
  it goes on for 600 moves, all in the same direction, before it gives up. The setting for the longest way of the slider is
  read and never used.
- **When:** After a fault: the belt's sensor or its cable is broken and reads too little. Tried on a PC with Creality's
  module and a made-up sensor.
- **What to do:** Stay beside it and keep your hands out, the head moves. Switch the printer off when the spindle of the belt
  turns for more than half a minute without a break.

<details><summary>For programmers: belt_mdl-4, bet0-5</summary>

- **Where:** `belt_mdl.py:195` in Creality's image, `belt_mdl.py:101` in Creality's image
- **How to mend it:** Stop when the way is longer than ch_max_dis, and when ten moves change nothing (6 lines).
- **In a program of your own:** A drive that sees no effect stops after a few tries and names the sensor.

**A belt sensor that fails goes on showing its last tension** (bet0-5)

- **What you see:** The belt board keeps the last number of its sensor and gives it out for ever, also when no new one comes.
  A broken sensor looks like a belt that never changes.
- **When:** After a fault: the sensor or its cable.
- **Where:** [`cs1237.c:127`](../../firmware/belt/cs1237.c#L127)
- **How to mend it:** Give the age of the number with it, or an error after one second (4 lines).
- **In a program of your own:** Every measured number carries its age, and an old one is an error.

<!-- text: bet0-5 -->

The board's own source for the sensor, run on a PC with a sensor that fails after three numbers. It does not matter whether
its line is open or lies at 0 V:

| The belt has | 1000 | 1500 | 2000 | 2500 | 3000 | 3500 | 4000 | 4500 |
|---|---|---|---|---|---|---|---|---|
| The board says | 1000 | 1500 | 2000 | 2000 | 2000 | 2000 | 2000 | 2000 |

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="belt_mdl-1"></a>**A belt that is too tight is never loosened.** Loosen that belt by hand, then start the belt
  tension again.
- <a name="belt_mdl-2"></a>**A slack belt can give the message "abnormal belt tension".** Tighten the belt a little by hand
  and start again.
- <a name="bet0-4"></a>**A crashed belt board stays silent until the printer is switched off.** Switch the printer off and on
  when a belt no longer reports.
- <a name="bet0-1"></a>**Some printers' belt boards can never be updated.**
- <a name="bet0-2"></a>**Other traffic on the cable can spoil the belt measurement.** Switch the printer off and on when a
  belt shows 0 or a number that cannot be, and measure again.
- <a name="bet0-3"></a>**Belt boards can disturb the update of another board.** Do not update a board while the printer runs.
  Creality's own update does it right after switching on.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A belt that is too tight is never loosened (belt_mdl-1)</summary>

- **What you see:** The automatic belt tension only tightens. Above its goal it reads once more, reports success, and the
  belt stays too tight.
- **When:** Always, with a belt that is too tight.
- **Where:** `belt_mdl.py:218` in Creality's image
- **How to mend it:** Put the way back in that is commented out, and try it on a printer (4 lines).
- **In a program of your own:** The tension is brought to its goal from both sides, and the screen shows the number before
  and after.

<!-- text: belt_mdl-1 -->

**A belt above the band is never loosened (medium)**

**How likely:** always, with a belt that is too tight. **You notice:** `BELT_TENSION` ends without an error, and the
belt stays too tight.

`run_tension` (`belt_mdl.py:193-229`) raises the slider while the tension
reads below `target x 0.98`. Above `target x 1.02` it re-reads once and
returns success: the down move and its place update are commented out
(`:218-219`). `set_tension` (`:231-257`) then shakes the belts, gets the same
result from its next two calls and writes the page back unchanged. So
`BELT_TENSION` ends with no key at, for example, 143.0 N against `MDL_N=140`.
`BELT_MDL_TEST` (`:125-135`) judges against `ch_best_error`, 0.15 on the board
(`printer.cfg:401-409`), a band of 119-161 N, and passes it too. Seen in the emulated
printer with `tests/emulator/scenarios/belt_22_high.resc`.

<!-- end of the text -->

</details>

<details><summary>A slack belt can give the message "abnormal belt tension" (belt_mdl-2)</summary>

- **What you see:** When the sensor reads a little below its zero, the number turns into a huge one. The printer refuses it,
  or takes the slack belt for a tight one.
- **When:** At times: a slack belt, or a sensor whose zero is off.
- **Where:** `belt_mdl.py:41` in Creality's image
- **How to mend it:** Read the number with its sign (1 line).
- **In a program of your own:** A reading that cannot be is named as the sensor's fault, with its number.

<!-- text: belt_mdl-2 -->

**A reading below zero turns into a huge one (medium, replayed)**

**How likely:** at times: it takes a reading below the sensor's zero. **You notice:** `key716` or `key717`, "abnormal
belt tension", on a slack belt; with a badly calibrated board a tension above the band that never changes.

The board answers with a signed number, extended to 32 bits (`notes/belt_mdl_firmware.md`, code 6).
`bytes_to_int` (`belt_mdl.py:41-49`) puts it together as unsigned, so -500 becomes 4294966796. What follows depends on
the board's two calibration points, the readings at 140 N and at 160 N (`init_adc_to_num`):

| Calibration points (made up) | Tension at a reading of -500, by stock's formula | With the sign |
|---|---|---|
| 200000 and 300000 | 859093 N, refused as abnormal | 100 N |
| 1000 and 2000001000 | 183 N, taken as true | 140 N |

The second kind is a calibration that makes no sense: a newton is worth a hundred million counts, so every belt, slack
or tight, shows nearly the same number. Stock does not refuse it; the test for it is commented out
(`init_adc_to_num`). A board of this kind has been seen. Why it was calibrated like that is not known.

With such a board `BELT_TENSION` tightens nothing and reports success: the number lies above the band, and stock never
loosens (belt_mdl-1). It still moves both axes and writes the board's flash page again.

<!-- end of the text -->

</details>

<details><summary>A crashed belt board stays silent until the printer is switched off (bet0-4)</summary>

- **What you see:** Nothing restarts it. If it crashes while the slider moves, the slider's motor stays on as well.
- **When:** After a fault: the program of the board crashes.
- **Where:** [`main.c:16`](../../firmware/belt/main.c#L16), [`motor.c:33`](../../firmware/belt/motor.c#L33)
- **How to mend it:** Start the watchdog that the chip has (3 lines).
- **In a program of your own:** A board that hangs restarts by itself and says so.

<!-- text: bet0-4 -->

**Smaller ones**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| There is no watchdog. A crash leaves the board silent until the power is cut, and probably the slider's motor powered | after a fault. The board does not answer until the printer is switched off | `0x2714` | read |
| A move of distance 0 or above 65534 is answered like a move that was made | by hand. Nothing | `0x2680` | read |
| The answer to a write of the calibration page is the same when the page is protected and nothing was written | after a fault. A calibration that is gone later | `0x29b4` | read |
| The only way to its bootloader is a power cycle, which restarts every other board on the same supply | always. Nothing | - | read |
| If the transmitter hangs for 5 ms, the rest of a reply is sent without waiting, and bytes are lost | after a fault. An answer that is cut short | `0x2e6e` | read |
| The routine that erases a page of flash does not protect the bootloader. No stock path uses it for that | never in stock. Nothing | - | read |

<!-- end of the text -->

</details>

<details><summary>Some printers' belt boards can never be updated (bet0-1)</summary>

- **What you see:** There are belt boards whose program no release of Creality's contains. The updater leaves them alone
  without a word, and a damaged one cannot be restored.
- **When:** Always, on a printer whose belt boards report bet2_023.
- **Where:** [flashing.md](../../notes/protocol/flashing.md#seen-live)
- **How to mend it:** Ship the missing file.
- **In a program of your own:** The printer lists all its boards with their versions, and says which ones it can restore.

<!-- text: bet0-1 -->

**No release has an image for some printers' belt boards (seen)**

**How likely:** always, on a printer with these boards. **You notice:** nothing: the belt boards are never updated.

The two belt boards of one K2 Plus report the version `bet2_023_C03-bet2_000_001`. Stock's updater looks for an image
whose name starts with the same 12 characters, finds none, says "we should keep only one firmware file" and leaves
the board alone. Fifteen K2 Plus releases from `1.1.0.57` to `1.1.8.0` and one for the K2 were searched: all ship
`bet0_023_C03-bet0_000_001` and nothing else for the belts. So stock can never update such a board, and cannot restore it
when its program is damaged. This page describes `bet0`; what `bet2` does differently is not known.

<!-- end of the text -->

</details>

<details><summary>Other traffic on the cable can spoil the belt measurement (bet0-2)</summary>

- **What you see:** The belt board hears everything on the shared cable. Messages of others that follow each other closely
  are too long for its memory. The tension it reports can then be wrong or 0 until it is switched off.
- **When:** At times. How often on a real printer is not known.
- **Where:** [`usart.c:97`](../../firmware/belt/usart.c#L97)
- **How to mend it:** Stop at the end of the memory, and look for its own address in every message (6 lines).
- **In a program of your own:** A board drops what is not for it, however much there is.

<!-- text: bet0-2 -->

**The receive buffer index has no bound (high)**

**How likely:** at times. How often on a real printer is not known. **You notice:** a belt tension that is wrong or 0.

The USART1 handler (`0x2fa4`) stores each byte at `buf[index]` and increments a
one-byte index that is never checked (`0x2fc2`-`0x2fd4`). The buffer is 32
bytes at `gp-0x638` (`0x200001f8`) and the index sits right after it
(`gp-0x618`). A burst ends only after about 3 ms without a byte (TIM2, more
than 60 ticks at 20 kHz), and the board hears every device on the shared RS485
bus, so frames from other devices less than 3 ms apart form one burst:

- When that burst does not start with this board's header the whole of it is
  discarded, a frame for this board inside it included.
- Past 32 bytes, the 33rd byte lands on the index, which becomes that bus byte,
  and the bytes after it land wherever it points, as far as `buf + 255`.
- When the burst ends, the idle judge (`0x2ee4`) clears the buffer with
  `memset(buf, 0, index)` (`0x2f46`-`0x2f4e`), using that index. A corrupted
  index above 46 zeroes, past the buffer, the reply's tick budget, the queue
  indices, the NVIC priority group and `Delay_Init`'s `p_ms` and `p_us`
  (`gp-0x60c`, `gp-0x60a`). With `p_ms` 0, `Delay_Ms(n)` returns at once
  until the next reset. Every CS1237 ready wait then times out immediately,
  the config read and the data reads clock the chip between conversions, and
  the samples the board returns no longer follow the strain gauge.

Seen in the emulation (`notes/belt_mdl_firmware.md`, Emulation): in
runs of the whole printer both boards' `p_ms` and `p_us` read 0 and code 6 returned 0 for a
reading. *Inference*: a unit's bus produces such bursts (over 32 bytes with no
3 ms gap) less often than the emulation, whose boards run at about 0.38x real
time; how often is not known.

<!-- end of the text -->

</details>

<details><summary>Belt boards can disturb the update of another board (bet0-3)</summary>

- **What you see:** In one update of another board with the belt boards running, both of them began to answer questions that
  nobody had asked, and the update failed.
- **When:** Rare: seen once, when a board was updated by hand while the printer was running.
- **Where:** [`usart.c:73`](../../firmware/belt/usart.c#L73)
- **How to mend it:** The same mend as for the memory that is too short.
- **In a program of your own:** All boards are silent while one of them is being updated.

<!-- text: bet0-3 -->

**Belt boards that answer without being asked (high, seen once)**

**How likely:** seen once. **You notice:** the update of another board on the bus fails.

`mcu_util_485` once updated the RFID board of one printer with Klipper stopped and the belt boards
running their program. From 0.33 s into the update the tool received answers from both belt boards that
nobody had asked for, and then the head of one such answer every 56 ms until the end. It accepted no
reply from any board after that. *Inference*: a data block of 134 bytes ran past the bound above, and the
damaged queue made the boards answer old requests again. Stock updates at power-on, when every board is
in its bootloader and no belt program listens. Do not update a board on the bus while the belt boards run
their program (`notes/protocol/flashing.md`, "RS485 boards").

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="belt_mdl-3"></a>**A calibration of the belts that was not saved is not noticed.** Start the belt tension a second
  time and compare the numbers in the console.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A calibration of the belts that was not saved is not noticed (belt_mdl-3)</summary>

- **What you see:** After the tensioning the printer writes the new values into the belt's board and reads them back, but one
  right value out of three is enough, and nobody looks at the answer.
- **When:** After a fault: the board does not save.
- **Where:** `belt_mdl.py:418` in Creality's image
- **How to mend it:** Ask for all three values and report a difference (3 lines).
- **In a program of your own:** What was stored is read back, and only then a calibration counts as done.

<!-- text: belt_mdl-3 -->

**A failed page write goes unnoticed (low)**

**How likely:** after a fault. **You notice:** nothing; the old calibration stays.

`write_flash` (`belt_mdl.py:396-423`) reads the page back through code 4's
reply. It returns 1 when any one of the three words matches what it sent: the
check ORs the comparisons (`:418`). `set_tension` ignores its return value
anyway (`:256`), so `BELT_TENSION` ends without a key even when no word was
written. Only a later read of the page through code 2 shows it.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`belt_mdl` is Klipper's side, an open file of Creality's. `bet0` is the program on the two belt boards,
`bet0_023_C03-bet0_000_001`, the same in `1.1.7.0` to `1.1.8.2`. An address is in the image as it runs; the boards are
described in `notes/belt_mdl_firmware.md` and `notes/boards/bet0_001.md`. [The marks](README.md#the-marks) of the folded
texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**A read-flash count above 6 overruns the request slot (low)**

**How likely:** never in stock. **You notice:** nothing.

Function 2 reads `count x 4` bytes of the flash page into the request's
32-byte queue slot from offset 6 (`0x252a`-`0x254a`), with `count` taken from
the request unchecked. A count above 6 writes into the next slots. Stock
`belt_mdl.py` always sends 3 (`get_flash_data`, `belt_mdl.py:350-375`).

**The boot banner goes out on the RS485 bus (low)**

**How likely:** always, at power-on. **You notice:** nothing.

`main` prints `belt_mdl start!` (`0x2ab8`) through `printf`, which writes to
USART1 (`0x3822`, `0x37d6`), the RS485 link. Each start-up sends those 15
characters and a newline, unframed, onto the shared bus about 100 ms in.
*Inference*: the transceiver drives the bus whenever the UART transmits,
since no pin controls its direction.

**A reading can be the sample before the last conversion (low)**

**How likely:** at times. **You notice:** a tension that is one measurement old.

Code 6 answers the last sample the main loop stored, and the CS1237
configuration read it runs every 100000 passes consumes a ready conversion
without storing it (`notes/belt_mdl_firmware.md`, Strain sensor).
Until the next conversion is read, a reading is the one before, up to 200 ms
old at 10 Hz, against 100 ms otherwise. In the emulated printer 5 of 14 readings
were the sample before.

**The host's position unit**

`belt_mdl.py`'s comments give the slider position as 1 um (`:61`, `:66`) and
as 0.01 mm (`:363`, `:397`). The board takes the code-8 distance as a plain
count, `(distance << 16) / 500` half-steps, and keeps no position. Which unit
is right needs the slider's mechanics and a test on a printer.

</details>
