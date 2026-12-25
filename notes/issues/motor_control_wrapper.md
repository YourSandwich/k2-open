# Motors: known issues

The K2 Plus moves X, Y, Z and the extruder with motors that watch themselves and report faults. This is how Creality's
printer behaves with them.

**Worth knowing first:**

<!-- first: motor_control_wrapper-6 motor_control_wrapper-5 motor_control_wrapper-3 mot_023-1 -->
1. [A clogging nozzle leaves gaps, and the screen says nothing](#a-clogging-nozzle-leaves-gaps-and-the-screen-says-nothing).
   Clean or change the nozzle when the head drives to the back and pushes filament in mid-print. Stop when no filament comes.
2. [A blocked axis always costs the print](#a-blocked-axis-always-costs-the-print). Keep the bed and the way of the head
   clear.
3. [A wrong cutter position is saved although the calibration
   failed](#a-wrong-cutter-position-is-saved-although-the-calibration-failed). Calibrate the cutter again after
   [TC2855](../../docs/errors.md#2855), before you switch the printer off.
4. [A crashed motor board stays silent and may keep the motor
   on](#a-crashed-motor-board-stays-silent-and-may-keep-the-motor-on). Switch the printer off when an axis does not move or a
   motor gets hot, and do not wait for a message.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: motor_control_wrapper mot_023 -->

## Dangerous

Somebody or the printer can come to harm.

### A crashed motor board stays silent and may keep the motor on

- **What you see:** Nothing restarts the board of a motor when its program crashes. It answers no more, and its motor
  probably keeps the last current until the printer is switched off.
- **When:** After a fault: the program of the board crashes.
- **What to do:** Switch the printer off when an axis does not move or a motor gets hot, and do not wait for a message.

<details><summary>For programmers: mot_023-1</summary>

- **Where:** [`ch32v30x_it.c:17`](../../firmware/motor/src/ch32v30x_it.c#L17)
- **How to mend it:** Start the watchdog that the chip has (3 lines).
- **In a program of your own:** A board that hangs switches its motor off by itself and says so after its restart.

<!-- text: mot_023-1 -->

**A fault leaves the board silent and the motor powered (read)**

**How likely:** after a fault. **You notice:** the motor does not answer until the printer is switched off.

The board starts no watchdog. A crash of its program ends in an endless loop (`0x3446`): it answers nothing until the power
is cut, and the outputs probably keep their last voltage.

<!-- end of the text -->

</details>

### After a failed cutter calibration a blocked axis is ignored

- **What you see:** After a cutter calibration that broke off, a fault of an X, Y or Z motor does nothing: nothing is
  switched off, the head goes on moving and the print runs on.
- **When:** After a fault: a motor board did not answer during the cutter calibration.
- **What to do:** Switch the printer off and on after a cutter calibration that failed.

<details><summary>For programmers: motor_control_wrapper-1</summary>

- **Where:** [`motor_control_wrapper.py:2246`](../../klipper/modules/motor_control_wrapper.py#L2246),
  [`motor_control_wrapper.py:1281`](../../klipper/modules/motor_control_wrapper.py#L1281)
- **How to mend it:** Switch the mark off again in every case (2 lines).
- **In a program of your own:** A motor's fault always stops the motion; no calibration can switch that off.

<!-- text: motor_control_wrapper-1 -->

**A failed cutter check switches off motor error handling (high, WALL)**

**How likely:** after a fault: a motor board does not answer during the check. **You notice:** nothing at first. From then on
a motor fault no longer stops the print.

`motor_check_cut_pos` sets `is_check_cut_pos_start = True` and has no `try`. If the stall-mode query gets no reply
(`IndexError`, line 2604) or anything else raises during the probing, the flag stays `True`, and from then on
`check_protection_code` only sets `cut_state` and returns (line 1378): a motor error on a stall pin no longer disables the
motors, stops the toolhead or cancels the print, until klippy restarts (`decode.md`, cutter position check; S
`motor_check_cut_pos/stall_query_no_reply`). The abort paths also restore X's stall mode with empty data: the saved mode is
sliced with `+ 4` instead of `+ 5`.

<!-- end of the text -->

</details>

### A move right after switching on can turn an axis the wrong way

- **What you see:** An axis can run the wrong way when something moves while the motor boards get their addresses.
- **When:** Not known. Seen in the emulated printer only, with a move of the bed right at the start.
- **What to do:** Wait until the start is finished before you move or home anything.

<details><summary>For programmers: motor_control_wrapper-2</summary>

- **Where:** [`motor_control_wrapper.py:2701`](../../klipper/modules/motor_control_wrapper.py#L2701)
- **How to mend it:** Refuse moves until the boards have their addresses, and reset the direction afterwards (6 lines).
- **In a program of your own:** The lines that give the boards their addresses are not the lines that move them.

<!-- text: motor_control_wrapper-2 -->

**A move during the ready pin sequence can leave a stepper's direction inverted (high, WALL)**

**How likely:** not known. **You notice:** an axis that runs the wrong way.

`set_motor_pin` runs at `klippy:ready` and drives each motor board's dir/step lines as plain digital outputs:
`set_motor_pin_dir` holds x (0,0), y (1,0), z (0,1), z1 (1,1) for the address broadcast, and the pins are read back and
restored afterwards (`decode.md`, `set_motor_pin_dir` 2844-2858 and the bring-up notes). Those lines are the steppers' own
STEP/DIR pins, shared through `[duplicate_pin_override]` (`sensorless_homing.md`). The MCU's stepper code never writes the
DIR pin a move needs: it toggles it whenever a move's direction differs from the last one it recorded (upstream Klipper
`src/stepper.c`, `command_queue_step` and `stepper_load_next`), and only `stepper_stop` sets a fixed level. So a stepper move
that starts while the sequence has changed its DIR line leaves that stepper's direction inverted until the stepper is next
stopped, and the sequence's STEP edges count as steps on the board. Seen offline with the genuine `mcu` firmware: a Z move
started at ready kept `PB5` inverted for the rest of the run. Reachable when any motion starts before `set_motor_pin`
finishes; whether a real printer receives motion that early is not known.

<!-- end of the text -->

</details>

## These can cost you a print

They happen without any fault.

### An axis loses its place when a motor's setting changes during a move

- **What you see:** A changed setting stops the counting of steps for a moment. Each step that is lost there puts the axis
  off by 0.0125 mm for the rest of the print.
- **When:** At times: a macro of your own that writes motor settings during a move. Creality's Klipper avoids it.
- **What to do:** Write motor settings only while everything stands still.

<details><summary>For programmers: mot_023-2</summary>

- **Where:** [`fn_0d75c.c:34`](../../firmware/motor/src/fn_0d75c.c#L34)
- **How to mend it:** Count on while the tables are built anew (20 lines).
- **In a program of your own:** A setting takes effect without losing a step, or is refused while the motor moves.

<!-- text: mot_023-2 -->

**Steps are lost while a parameter is written (emulated)**

**How likely:** at times: only a write during a move does it. **You notice:** the axis is 0.0125 mm off for every lost step.

The same write stops the board's step counter for a moment. A step that arrives in that time is not counted, and the motor
ends one step, 0.0125 mm, behind for each. With stock's image in an emulator and 20000 steps/s, every write lost 5 steps.
Klipper's own writes come before and after a homing move, so mostly while nothing moves. Do not write parameters during a
move.

<!-- end of the text -->

</details>

### A call from the network can cut the axes' power in mid-print

- **What you see:** The network call for a forced stop takes the power from the axes at once, without a check or a question.
- **When:** By hand: no program of Creality's was found that uses it.
- **What to do:** You can do nothing about it.

<details><summary>For programmers: motor_control_wrapper-17</summary>

- **Where:** [`motor_control_wrapper.py:193`](../../klipper/modules/motor_control_wrapper.py#L193)
- **How to mend it:** Allow it only together with a cancel of the print (3 lines).
- **In a program of your own:** An order that can cost the print asks whether one runs and wants a second yes.

<!-- text: motor_control_wrapper-17 -->

**A call from another program cuts the motors' power without a check (medium)**

**How likely:** by hand: no program of Creality's was found that calls it. **You notice:** the axes lose their power, also in
the middle of a print.

One webhook drives `!PA9`, the enable pin of x, y, z and z1 on the stock board, to its inactive level without looking at what
the printer is doing. *Inference*: it takes the motors' power away in the middle of a print.

<!-- end of the text -->

</details>

### A typing mistake in a motor command stops the printer

- **What you see:** Wrong values in the console commands for the motors shut the printer down instead of giving an error.
- **When:** By hand: console commands for the motors.
- **What to do:** Do not type these commands during a print.

<details><summary>For programmers: motor_control_wrapper-18</summary>

- **Where:** [`motor_control_wrapper.py:269`](../../klipper/modules/motor_control_wrapper.py#L269),
  [`motor_control_wrapper.py:1640`](../../klipper/modules/motor_control_wrapper.py#L1640)
- **How to mend it:** Check the values and answer with an error (15 lines).
- **In a program of your own:** A typed command can never stop the printer.

<!-- text: motor_control_wrapper-18 -->

**A bad `TRANSPARENT_SEND` argument shuts klippy down (medium)**

**How likely:** by hand: a console command. **You notice:** Klipper shuts down.

`TRANSPARENT_SEND DATA=zz` (any non-hex or odd-length `DATA`) raises `ValueError` from `bytes.fromhex` at line 277, before
the method's `try` (`motor_control_wrapper.decode.md`, transport, S `transparent_send_gcmd/not_hex`). Stock
`gcode.py:341-344` turns any non-`CommandError` from a handler into `key60 "Internal error on command"` and
`invoke_shutdown`, so a typo in a debug command stops the printer.

**Admitted `DATA` values that shut klippy down (medium)**

**How likely:** by hand: console commands. After a fault for the short replies. **You notice:** Klipper shuts down.

`validate_data_params` admits `DATA` 0-15, but most handlers re-read it with a narrower range and get `None`, which
`parse_num_to_byte` cannot encode: a `TypeError` out of the handler, a shutdown under stock `gcode.py:341-344`. Driven:
`MOTOR_CONTROL` and `MOTOR_GET` with `DATA=0` or `13`, `MOTOR_STALL_MODE DATA=0`, `MOTOR_M_UUID DATA=11`, `MOTOR_FLASH_PARAM
DATA=0`/`11` (`decode.md`, G-code commands). Replies shorter than expected do the same: a 3-byte `MOTOR_VERSION` reply
(`IndexError`), a one-byte calibration reply (`struct.error`).

**`MOTOR_FLASH_PARAM` turns bad input into a shutdown (medium)**

**How likely:** by hand: a console command. **You notice:** Klipper shuts down.

`motor_flash_param` and `_motor_flash_param` have no `try` (`motor_control_wrapper.decode.md`, system and flash parameters).
Inputs that pass the validators but fail later leave the handler, and stock `gcode.py:341-344` shuts klippy down: `DATA=0` or
`DATA=11`..`15` (admitted by `validate_data_params`, re-read as `None`), `DATA=5` without `PARAMS`, a negative `int32_t`,
`ID` of 256 or more, an empty or one-byte reply from the motor (S `motor_flash_param/{data_0,data_11,write_no_params,
write_int32_negative,write_empty_reply,read_one_byte}`). The same inputs to `MOTOR_SYS_PARAM` only log a warning.

<!-- end of the text -->

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### A wrong cutter position is saved although the calibration failed

- **What you see:** A position that the calibration itself calls wrong ([TC2855](../../docs/errors.md#2855)) is kept. The box
  then presses the cutter too little or too far, and every filament change can fail. If the number lies outside the axis, the
  printer does not start any more.
- **When:** After a fault: the calibration measured wrong and shows [TC2855](../../docs/errors.md#2855).
- **What to do:** Calibrate the cutter again after [TC2855](../../docs/errors.md#2855), before you switch the printer off.

<details><summary>For programmers: motor_control_wrapper-3</summary>

- **Where:** [`motor_control_wrapper.py:2316`](../../klipper/modules/motor_control_wrapper.py#L2316)
- **How to mend it:** Save it only inside the allowed range (3 lines).
- **In a program of your own:** The limits of an axis come from the machine, never from a measurement of the cutter.

<!-- text: motor_control_wrapper-3 -->

**An out-of-range cutter position is saved anyway (medium, WALL)**

**How likely:** after a fault: a check that measured wrong. **You notice:** `key855`. From the next start the limit of X is
wrong.

When the measured `cut_pos_x` is outside `check_cut_pos_x_min..max`, the check reports `key855` and still writes it to `[box]
cut_pos_x` with `CXSAVE_CONFIG` (S `motor_check_cut_pos/out_of_range`). That value becomes `stepper_x.position_min` at the
next start (`stepper.py:367-373`, `notes/issues/box_wrapper.md`).

<!-- end of the text -->

</details>

### A clogging nozzle leaves gaps, and the screen says nothing

- **What you see:** When the extruder's motor is overloaded, the printer pushes 70 mm through at the filament's highest
  temperature and prints on, any number of times. What was not printed stays a gap. If this help breaks off, later faults do
  nothing. Only with the CFS an empty print is noticed ([FO0528](../../docs/errors.md#528)).
- **When:** After a fault: a nozzle that starts to clog.
- **What to do:** Clean or change the nozzle when the head drives to the back and pushes filament in mid-print. Stop when no
  filament comes.

<details><summary>For programmers: motor_control_wrapper-6, motor_control_wrapper-7, motor_control_wrapper-8</summary>

- **Where:** [`motor_control_wrapper.py:1199`](../../klipper/modules/motor_control_wrapper.py#L1199),
  [`motor_control_wrapper.py:1557`](../../klipper/modules/motor_control_wrapper.py#L1557)
- **How to mend it:** Count the tries, tell the screen, and pause at the second one within some minutes (10 lines).
- **In a program of your own:** Tell the user from the first time on, and pause when it comes back.

**After a broken-off self-help the extruder's faults are ignored** (motor_control_wrapper-7)

- **What you see:** When the attempt to push the clog out breaks off, every later fault of the extruder's motor is ignored
  until the printer is switched off. The print goes on without filament. Only with the CFS it pauses after about 40 s
  ([FO0528](../../docs/errors.md#528)), once in a print.
- **When:** After a fault: the attempt itself breaks off.
- **Where:** [`motor_control_wrapper.py:1268`](../../klipper/modules/motor_control_wrapper.py#L1268)
- **How to mend it:** End the attempt in every case (2 lines).
- **In a program of your own:** No fault waits for the end of an earlier one.

<!-- text: motor_control_wrapper-7 -->

**The extruder auto-retry can wait forever (medium)**

**How likely:** after a fault: a retry that broke off. **You notice:** a later fault of the extruder's motor neither pauses
the print nor clears.

`_button_handler_e` waits in 0.2 s steps while `wait_auto_retry_end` is set, and only the last two lines of
`cmd_MOTOR_EXTRUDER_RETRY_PROCESS` clear it, with no `try`/`finally`. If that command raises or never runs (no `box`, a
cancelled script), every later extruder stall release waits until shutdown and never pauses or clears (`decode.md`, stall
pins; S `_button_handler_e/release_wait_retry`).

A print from the CFS has one more watch, in master-server (`programs/master_server/Control/EmptyPrintDetect.c`): it looks
every 6 s, and when the extruder has moved more than 60 mm in more than five looks while the box's measuring wheel stood, it
raises 528 and orders a pause. Played: 36 to 42 s after the filament stops. It is off while `filament_useup` is 1, and it
speaks up once in a print.

<!-- end of the text -->

**The print goes on while the nozzle is still too hot** (motor_control_wrapper-8)

- **What you see:** After the attempt to push a clog out the print goes on at once, at the filament's highest temperature.
  And at its start the printer waits a fixed 30 s instead of looking at the temperature.
- **When:** After a fault: always, with such an attempt.
- **Where:** [`motor_control_wrapper.py:1546`](../../klipper/modules/motor_control_wrapper.py#L1546),
  [`motor_control_wrapper.py:1537`](../../klipper/modules/motor_control_wrapper.py#L1537)
- **How to mend it:** Wait for the temperature both times (2 lines).
- **In a program of your own:** Nothing is printed before the nozzle has its temperature.

</details>

### A blocked axis always costs the print

- **What you see:** Any fault of an X, Y or Z motor cancels the print. There is no way to clear it and go on.
- **When:** After a fault: always, with a fault of these motors ([CM2781](../../docs/errors.md#2781) to
  [CM2794](../../docs/errors.md)).
- **What to do:** Keep the bed and the way of the head clear.

<details><summary>For programmers: motor_control_wrapper-5</summary>

- **Where:** [`motor_control_wrapper.py:1352`](../../klipper/modules/motor_control_wrapper.py#L1352)
- **How to mend it:** Pause instead of cancel, keep the position, home X and Y at the resume (40 lines).
- **In a program of your own:** A motor's fault pauses: show the reason and picture, home, and go on from the same layer.

</details>

### A blocked axis can stay without a message

- **What you see:** When an X, Y or Z motor reports a fault and its one answer is lost on the cable, nothing happens. The
  motor stands still, the head goes on with the others, and the print is ruined.
- **When:** After a fault: a blocked motor and a lost message at the same moment. That is rare.
- **What to do:** Stop the print when layers shift. Home before the next one.

<details><summary>For programmers: motor_control_wrapper-4</summary>

- **Where:** [`motor_control_wrapper.py:1304`](../../klipper/modules/motor_control_wrapper.py#L1304),
  [`motor_control_wrapper.py:1305`](../../klipper/modules/motor_control_wrapper.py#L1305)
- **How to mend it:** Ask again, and stop when no answer comes (5 lines).
- **In a program of your own:** The fault line alone stops the print; the question is only for the reason.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="mot_023-3"></a>**Damaged motor settings are used without a check.** Nothing that is safe to try. If a motor runs
  badly and nothing blocks it, let somebody look at its board, or replace it.
- <a name="mot_023-4"></a>**While settings are saved the motor holds against nothing.** Do not touch the head or the bed
  while a calibration is being saved.
- <a name="mot_023-9"></a>**A dead angle sensor is reported as a blocked axis.** When [CM2789](../../docs/errors.md#2789)
  comes back although the axis moves freely by hand, think of that motor's board.
- <a name="mot_023-10"></a>**A motor board that gets too hot only sends a warning.** Pause the print when
  [BM2797](../../docs/errors.md#2797) comes, look at the fans, and go on only when the message stays away.
- <a name="motor_control_wrapper-22"></a>**Security: a setting that runs as a program.** Let nobody you do not trust into
  your network, and copy no unknown settings into the configuration.
- <a name="motor_control_wrapper-9"></a>**A silent motor board stops the start, and nobody says which one.** Switch the
  printer off completely, check the cables of the motors, and switch it on again.
- <a name="motor_control_wrapper-25"></a>**After a motor fault the printer needs a restart and does not say so.** Remove the
  cause, then switch the printer off and on before you home or start anything.
- <a name="motor_control_wrapper-13"></a>**The cutter calibration can end without saying that it failed.** Look at the cut
  position after the calibration. When it is unchanged, check the cutter's lever.
- <a name="motor_control_wrapper-10"></a>**A cut off answer of a motor stops the printer.** Switch the printer off and on.
- <a name="motor_control_wrapper-11"></a>**Settings for the extruder's motor do nothing and cost 10 s per start.**
- <a name="motor_control_wrapper-12"></a>**Some motor settings are written or shown wrong.** Do not change these settings by
  hand.
- <a name="motor_control_wrapper-16"></a>**After a fault a motor is switched on again and moves by a hair.** Keep your hands
  off the head after a fault until the printer is switched off.
- <a name="motor_control_wrapper-20"></a>**Without the closed-loop motors the printer does not start.** Leave the closed-loop
  motors on.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Damaged motor settings are used without a check (mot_023-3)</summary>

- **What you see:** The board keeps a check sum with its settings but does not look at it when it starts. One wrong bit in a
  limit or in the control is taken as it is, and the motor runs badly for no reason you could see.
- **When:** After a fault: the settings were damaged or half written.
- **Where:** [`fn_0d93a.c:55`](../../firmware/motor/src/fn_0d93a.c#L55)
- **How to mend it:** Take the condition before the check out, and renew the sum also when one setting is saved alone.
  Without that the next start would undo such a setting (5 lines).
- **In a program of your own:** Settings that do not fit their check sum are not used. The board takes its defaults and says
  so.

<!-- text: mot_023-3 -->

**Damaged settings are taken as good (read)**

**How likely:** after a fault: a flash page that was damaged or half written. **You notice:** a motor that runs badly for no
visible reason.

The board saves a checksum with its settings and has code that falls back to the defaults when it is wrong. At power-on that
code never runs: it asks `flashmg_checksum_restore_en` before the settings are loaded, and in RAM that is still 0 (`0xd93a`).
The stored value is 0 as well, because the first save writes that 0, so asking later would not help. Only the key and the
version are tested, two numbers at both ends of the area. So one wrong bit in a gain or a current limit is loaded and used.
`MOTOR_FLASH_PARAM NUM=<n> DATA=2` compares the checksum on request: in the last line of the answer `\x01` comes first when
all is well, `\x00` when not. **The 2 matters. With another number the same command writes into the board:** 1 sets it back
to its built-in settings and restarts it, 3 and 5 write too. So this is nothing to try on a printer that you need.

<!-- end of the text -->

</details>

<details><summary>While settings are saved the motor holds against nothing (mot_023-4)</summary>

- **What you see:** During a save the board does nothing else. The motor keeps its last current and does not hold against
  anything.
- **When:** At times: when motor settings or a calibration are saved.
- **Where:** [`fn_0ae76.c:21`](../../firmware/motor/src/fn_0ae76.c#L21)
- **How to mend it:** Switch the motor off for the save, or save in short pieces (20 lines).
- **In a program of your own:** Saving happens in small pieces, and the control never stops.

<!-- text: mot_023-4 -->

**Saving settings stops the control loop (read)**

**How likely:** at times: when settings or a calibration are saved. **You notice:** the motor does not react for up to 2.4 s.

Writing to flash holds all interrupts off, for up to about 2.4 s for the board's record (`0xae76`). The drive stays on with
its last output in that time, except for one command that switches it off first. The calibration data page is rewritten on
every such call, changed or not.

<!-- end of the text -->

</details>

<details><summary>A dead angle sensor is reported as a blocked axis (mot_023-9)</summary>

- **What you see:** The board has a message for a sensor that does not answer ([CM2782](../../docs/errors.md)), but it never
  runs that check. It takes any reading as good, and the message that comes in the end is the one for an axis that something
  blocks ([CM2789](../../docs/errors.md#2789)).
- **When:** After a fault: the angle sensor on a motor's board fails.
- **Where:** [`fn_05ce4.c:20`](../../firmware/motor/src/fn_05ce4.c#L20),
  [`fn_0b99c.c:10`](../../firmware/motor/src/fn_0b99c.c#L10)
- **How to mend it:** Look at the result of the transfer and run the check that is there (3 lines).
- **In a program of your own:** A sensor that does not answer has a message of its own.

</details>

<details><summary>A motor board that gets too hot only sends a warning (mot_023-10)</summary>

- **What you see:** Above 115 °C, or below 20 V, the motor runs on. X, Y and the bed: a message, nothing more. The extruder:
  the printer takes it for a clog and pushes 70 mm through at the filament's highest temperature. If the board is still hot
  then, it pauses, and the message comes back again and again.
- **When:** After a fault: a fan that stands still, a chamber that is too hot for the extruder's motor, or a weak power
  supply.
- **Where:** [`fn_0e08a.c:17`](../../firmware/motor/src/fn_0e08a.c#L17),
  [`motor_control_wrapper.py:1262`](../../klipper/modules/motor_control_wrapper.py#L1262)
- **How to mend it:** Pause the print at the warning, and clear it only when the board is cool again, in Klipper (10 lines).
- **In a program of your own:** A part that is too hot slows down or pauses the print before it takes harm.

<!-- text: mot_023-10 -->

Tried on a PC with this repository's modules for the motors and the box and Klipper's own reactor and buttons, while a print
runs. The board is a stand-in that follows its source: the warning stays until it is cleared, and each change raises the pin.

| Filament in the head | The board | What the printer does |
|---|---|---|
| known | good again at once | one message, 70 mm pushed through at 240 °C (Hyper PLA), prints on |
| known | stays hot | the message, 70 mm pushed through, `PAUSE`; then the message several times a second |
| not known | hot for a moment | one message, `PAUSE` |
| not known | stays hot | the message, `PAUSE`; then the message several times a second |

Klipper clears the warning in both ways (`motor_control_wrapper.py:1226`, `:1506`). A board that is still hot raises it again
at once. While the self-help runs, the second warning has to wait, and it pauses the print at the end. Once the print is
paused, each new warning is cleared again, so the message comes back until the board is cooler. Each time the extruder's motor
is switched off too. With Resume while the board is hot, the 70 mm and the pause come again (known filament). A run
of Creality's whole software in an emulator, with a board that stays hot, showed the same order.

<!-- end of the text -->

</details>

<details><summary>Security: a setting that runs as a program (motor_control_wrapper-22)</summary>

- **What you see:** A setting for the motors in the configuration is run as a program.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** Settings are read by type and range, never run.

</details>

<details><summary>A silent motor board stops the start, and nobody says which one (motor_control_wrapper-9)</summary>

- **What you see:** The screen shows a number, the log does not say which board and why.
- **When:** After a fault: a board or a cable.
- **Where:** [`motor_control_wrapper.py:2782`](../../klipper/modules/motor_control_wrapper.py#L2782),
  [`motor_control_wrapper.py:2363`](../../klipper/modules/motor_control_wrapper.py#L2363)
- **How to mend it:** Name the board and the reason in the log and the message (6 lines).
- **In a program of your own:** The start names the part that is missing, and the rest stays usable for repair.

<!-- text: motor_control_wrapper-9 -->

**Motor failure names motors the config does not use (low)**

**How likely:** after a fault. **You notice:** the message names the wrong Z motor.

With no motor board answering, stock ends motor bring-up with `key798` "Motor connection failed, exceeding maximum retry
count", values `['x', 'y', 'z1', 'z2', 'e']`, while the config names the motors `x,y,z,z1,e` (`motor_control.cfg:12`) and
`motor_control`'s own status keys `dev_uuid` by `x, y, z, z1, e` (emulated). *Inference*: a display mapping for the two Z
motors; as written, `z1` names a different motor in the error than in the config.

**Missing or misbehaving motor boards shut klippy down (medium, by design?)**

**How likely:** after a fault: a board that does not answer, a cable. **You notice:** Klipper shuts down. The screen shows
the key, the log does not say the cause.

After four failed discovery rounds `set_motor_pin` reports `key798`, pauses 5 s, calls `invoke_shutdown`, and raises; a
dir/step pin that keeps reading back wrong (`key799`, `key800`) or a z motor that refuses the stall mode (`key801`) ends in a
bare `raise` (`RuntimeError: No active exception to reraise`), which stock `klippy.py:259-262` turns into a shutdown too
(`decode.md`, bring-up). The error codes reach the screen first, but the bare `raise` hides the cause in `klippy.log`.

<!-- end of the text -->

</details>

<details><summary>After a motor fault the printer needs a restart and does not say so (motor_control_wrapper-25)</summary>

- **What you see:** After a fault of the X, Y or Z motor in a print, Klipper itself can stop one or two seconds later with
  2060. The screen goes on showing the number of the motor only, and the printer then no longer heats or homes. The print is
  lost by the fault of the motor anyway.
- **When:** After a fault: a blocked axis or another fault of one of these motors in mid-print. On a PC it came in the one
  try with short fast moves, and not in three with long or slow ones.
- **Where:** [`motor_control_wrapper.py:1340`](../../klipper/modules/motor_control_wrapper.py#L1340), `toolhead.py:670` in
  Creality's image, [`ui_Screen_Widgets.c:3000`](../../programs/display_server/k1_horizontal_ui/ui_Screen_Widgets.c#L3000)
- **How to mend it:** Stop the print file first, and only then throw the waiting moves away (3 lines).
- **In a program of your own:** A fault of a motor ends the print in order, and the printer is ready again without a restart.

<!-- text: motor_control_wrapper-25 -->

`check_protection_code` calls `toolhead._handle_shutdown()`, which throws away the waiting moves and the brake of the queue,
and then pauses for 0.2 s. The print file runs on in that time. Its next move starts at a place where the motors are not, and
the computation of the steps ends with "Internal error in stepcompress" (`key60`).

**Tried on a PC** with Creality's programs, four times: with moves of 0.5 mm at 200 mm/s it came. With moves of 100 mm, and
twice with moves of 1.4 mm at 30 mm/s, it did not: Klipper stayed ready, the motors and heaters were off and the print was
cancelled.

<!-- end of the text -->

</details>

<details><summary>The cutter calibration can end without saying that it failed (motor_control_wrapper-13)</summary>

- **What you see:** When it does not find the cutter it runs on to the end of the axis, shows "move out of range" for each
  further try and ends. The old position stays.
- **When:** After a fault: a worn or missing cutter lever, or a motor that does not report the touch.
- **Where:** [`motor_control_wrapper.py:2324`](../../klipper/modules/motor_control_wrapper.py#L2324)
- **How to mend it:** Report it when the loop ends without a result (2 lines).
- **In a program of your own:** A calibration ends with a value or with a reason.

</details>

<details><summary>A cut off answer of a motor stops the printer (motor_control_wrapper-10)</summary>

- **What you see:** The printer shuts down when its main program asks a motor for the details of its fault and the answer is
  short or missing.
- **When:** After a fault: a motor that is blocked, and a disturbed cable.
- **Where:** [`motor_control_wrapper.py:2150`](../../klipper/modules/motor_control_wrapper.py#L2150),
  [`motor_control_wrapper.py:2168`](../../klipper/modules/motor_control_wrapper.py#L2168)
- **How to mend it:** Answer with an error instead of raising one (4 lines).
- **In a program of your own:** A question about a fault can never cause the next one.

<!-- text: motor_control_wrapper-10 -->

**Malformed motor replies to a webhook shut klippy down (medium)**

**How likely:** after a fault. **You notice:** Klipper shuts down when `master-server` asks for the state of a motor.

`motor_err_detail_data` and `motor_cut_detail_data` raise `ValueError` on a short reply and `TypeError` when a sample query
gets no answer; stock `webhooks.py:276-281` turns any such exception into `invoke_shutdown`. `master-server` calls these
endpoints (S `motor_err_detail_data/{short_reply,union_short,sample_no_answer}`).

<!-- end of the text -->

</details>

<details><summary>Settings for the extruder's motor do nothing and cost 10 s per start (motor_control_wrapper-11)</summary>

- **What you see:** They are asked for on the wrong line, so they have no effect, and each start takes about 10 s longer.
- **When:** Always.
- **Where:** [`motor_control_wrapper.py:1968`](../../klipper/modules/motor_control_wrapper.py#L1968),
  [`motor_control_wrapper.py:841`](../../klipper/modules/motor_control_wrapper.py#L841)
- **How to mend it:** Send them through the nozzle board as all other commands to it (10 lines).
- **In a program of your own:** Each motor knows its own way; nobody else has to.

<!-- text: motor_control_wrapper-11 -->

**The extruder's settings are asked for on the wrong line (medium)**

**How likely:** always, at every start of Klipper. **You notice:** the start takes about 10 s longer than it has to. A motor
setting for `e` in the configuration has no effect and gives no error, only a line in `klippy.log`: `update_flash_param
key:... result is None`.

`verify_sys_param` compares each motor board's settings with the configuration and corrects them. `_motor_sys_param` sends
every request over the shared RS485 bus (line 1968), the extruder's to address `0x85`. The extruder's board is not on that
bus: it hangs on the nozzle board and is reached through it, as every other command for it is sent. So nobody answers. Stock
tries each of three values (ids 9, 10 and 25) three times with a wait of 1 s, then sends the update command into the void.
`MOTOR_SYS_PARAM NUM=5` takes the same way; with `EXTRUDER=1` the command reaches the board.

Seen in the emulated printer with stock's module and all five motor boards: `f7 85 05 00 06 02 09 85` three times on the
RS485 bus, no such frame on the extruder's line. The same log lines stand in the logs of a printer.

<!-- end of the text -->

</details>

<details><summary>Some motor settings are written or shown wrong (motor_control_wrapper-12)</summary>

- **What you see:** Whole numbers above 255 cannot be written to the extruder's motor. Negative or large numbers for the
  others are written or shown wrong.
- **When:** Always, with such values.
- **Where:** [`motor_control_wrapper.py:235`](../../klipper/modules/motor_control_wrapper.py#L235),
  [`motor_control_wrapper.py:596`](../../klipper/modules/motor_control_wrapper.py#L596)
- **How to mend it:** Pack each value by its type in one place (15 lines).
- **In a program of your own:** One table with name, type and range of each setting.

<!-- text: motor_control_wrapper-12 -->

**Extruder typed writes accept only one-byte values (medium)**

**How likely:** always, for a value above 255. **You notice:** the extruder's parameter keeps its old value.

`data_pack_extruder` tests `len(bytes([data[-1]])) == 1` (lines 241, 244), which raises `ValueError` for any value outside
0..255, so `uint16_t`, `int16_t`, `uint32_t` and `int32_t` writes to the extruder motor fail for most values; the arms at
lines 247 and 250 (`== 2`, `== 3`) can never run (`decode.md`, `data_pack_extruder`). *Inference*: the test was meant to
measure the value's byte length. Float writes are not affected.

**32-bit and ID encodings (low)**

**How likely:** by hand: console commands. **You notice:** a wrong number, or a value that is refused.

- `int32_t` is packed and unpacked as `'>I'`, unsigned: a negative value cannot be written, and reads back as a large
  positive number (S `result_to_value/int32`). 16-bit values are little-endian, 32-bit big-endian; which one the motor
  firmware expects was not tried.
- `ID` is encoded with `bytes([n])`, so it must be below 256, although the validator admits up to 511 and the handlers read
  up to 65536.
- A one-byte reply is turned into `[b'\x00' + reply]`, a list, so every typed read of it raises `TypeError` (lines 2039,
  2221, 3071).

<!-- end of the text -->

</details>

<details><summary>After a fault a motor is switched on again and moves by a hair (motor_control_wrapper-16)</summary>

- **What you see:** After a print that was cancelled by a motor's fault the Y motor is switched on again and moves by 0.01
  mm.
- **When:** After a fault: a print cancelled by a motor.
- **Where:** [`motor_control_wrapper.py:1357`](../../klipper/modules/motor_control_wrapper.py#L1357)
- **How to mend it:** Do it before the cancel (3 lines).
- **In a program of your own:** After a stop nothing moves until the user wants it.

<!-- text: motor_control_wrapper-16 -->

**A motor error moves stepper_y even after a print cancel (low, WALL)**

**How likely:** after a fault. **You notice:** the Y motor moves by 0.01 mm after the print was cancelled.

On a new motor error `check_protection_code` cancels a running print with `MOTOR_CANCEL_PRINT`, and then runs `M84`,
`FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84` when `pause_resume.motor_cancel_print_start` is false. The
cancel macro clears that flag when it finishes (`gcode_macro.py:221-226`), so the force move follows the cancel as well (S
`check_protection_code/x_new_error_printing`). *Inference* on intent: the guard was meant to skip the move after a cancel.

<!-- end of the text -->

</details>

<details><summary>Without the closed-loop motors the printer does not start (motor_control_wrapper-20)</summary>

- **What you see:** With them switched off in the configuration it stops at the start.
- **When:** By hand: Creality's configuration has them on.
- **Where:** [`motor_control_wrapper.py:1161`](../../klipper/modules/motor_control_wrapper.py#L1161)
- **How to mend it:** Do not listen to pins of motors that are off (1 line).
- **In a program of your own:** Each part of the printer can be left out of the settings, and the rest still starts.

<!-- text: motor_control_wrapper-20 -->

**`switch: 0` with a closed-loop list crashes `__init__` (medium)**

**How likely:** by hand. Stock sets 1. **You notice:** Klipper does not start.

With `[motor_control] switch: 0` and a non-empty `motor_closed_loop`, `Motor_Control.__init__` raises from stock code, so
klippy cannot start:

    File "klippy/extras/motor_control_wrapper.py", line 171, in extras.motor_control_wrapper.Motor_Control.__init__ File
    "klippy/extras/motor_control_wrapper.py", line 1254, in extras.motor_control_wrapper.Motor_Control.button_stall_pin_init
    AttributeError: 'Motor_Control' object has no attribute 'motor_x_stall'

Stock only creates the `motor_*` pin attributes when `switch` is 1 (`motor_control_wrapper.init.switch-0.txt` has none of
them), but `button_stall_pin_init` reads them whenever the list is non-empty. The command is in
`motor_control_wrapper.surface.md`, "Gate tree". The stock board sets `switch: 1`, so it is not hit there.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="mot_023-6"></a>**A motor board says "done" also when it did not do it.** Read a setting back after you wrote it.
- <a name="mot_023-7"></a>**About one start in 500, a motor answers six seconds late.**
- <a name="mot_023-11"></a>**A motor's calibration that was not saved counts as good.** Calibrate once more when the motor
  reports an error afterwards.
- <a name="motor_control_wrapper-14"></a>**A message about a bed motor names the wrong one.** Check both motors of the bed.
- <a name="motor_control_wrapper-15"></a>**Clearing one motor's fault clears the faults of all.**
- <a name="motor_control_wrapper-19"></a>**The command for the extruder's self-help never looks what is going on.** Do not
  type `MOTOR_EXTRUDER_RETRY_PROCESS` into the console.
- <a name="motor_control_wrapper-23"></a>**The motors measure their heat, and nobody can see it.**
- <a name="motor_control_wrapper-24"></a>**The motors feel dirt and wear, and nobody asks them.** Now and then move the head
  by hand with the printer switched off. It should run evenly in both directions.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A motor board says "done" also when it did not do it (mot_023-6)</summary>

- **What you see:** The answer to a new setting repeats the question and not what was stored, and "save all" always reports
  success. Unknown questions get no answer at all.
- **When:** Always.
- **Where:** [`fn_0fcc8.c:40`](../../firmware/motor/src/fn_0fcc8.c#L40)
- **How to mend it:** Answer with the stored value and the result of the save (10 lines).
- **In a program of your own:** Every order gets an answer: done, or why not.

<!-- text: mot_023-6 -->

**The answer does not say what happened (read)**

**How likely:** always. **You notice:** nothing: a value that was not stored looks as if it was.

- A parameter write echoes the value from the request, not the stored one. Values go through text with six decimals, so
  `1e-7` is stored as 0. Very large values do not fit that text and can crash the board.
- `07 03`, save all, answers success whatever the save did.
- `08` with an index above 18 answers with the value of the previous command.
- A bad checksum, an unknown command and many unknown sub-commands get no answer at all, and the host waits out its time
  limit.

<!-- end of the text -->

</details>

<details><summary>About one start in 500, a motor answers six seconds late (mot_023-7)</summary>

- **What you see:** A check of the angle sensor can be disturbed. The board then writes a value anew that was right and needs
  six seconds more.
- **When:** Rare: about one start in 500 for each board, computed.
- **Where:** [`fn_043ac.c:11`](../../firmware/motor/src/fn_043ac.c#L11),
  [`fn_0e2ec.c:89`](../../firmware/motor/src/fn_0e2ec.c#L89)
- **How to mend it:** Hold the interrupts off before the transfer starts, and read twice before writing (4 lines).

<!-- text: mot_023-7 -->

**The encoder check can rewrite a register for nothing (read, seen in the emulator)**

**How likely:** at times: about one start in 500 per board, computed. **You notice:** a motor that answers 6 s later than the
others.

At every start the board compares seven registers of its angle sensor with a table, and writes and saves those that differ.
The read can be disturbed by the control loop, because the chip select goes low two instructions before interrupts are held
off (`0x43ac`). The board then rewrites a value that was right: one write to the sensor's EEPROM and 6 s more before it
answers. Computed from the instruction timing, about 0.2 % of starts per board. The same transfer raises the chip select too
late at its end, which can give the control loop one wrong angle.

<!-- end of the text -->

</details>

<details><summary>A motor's calibration that was not saved counts as good (mot_023-11)</summary>

- **What you see:** After a calibration the board tries three times to save the result. When all three fail nobody is told:
  the printer gets the answer that the calibration went well. The second copy of the result is not checked either.
- **When:** After a fault: the board's memory cannot be written.
- **Where:** [`fn_0ca1c.c:218`](../../firmware/motor/src/fn_0ca1c.c#L218)
- **How to mend it:** Put into the answer whether the save worked (3 lines).

</details>

<details><summary>A message about a bed motor names the wrong one (motor_control_wrapper-14)</summary>

- **What you see:** Messages name the two motors of the bed z1 and z2, the configuration names them z and z1.
- **When:** After a fault: a motor of the bed reports it.
- **Where:** [`motor_control_wrapper.py:1276`](../../klipper/modules/motor_control_wrapper.py#L1276)
- **How to mend it:** One table of names for all messages (6 lines).
- **In a program of your own:** Names a user can find: Z motor left, Z motor right.

<!-- text: motor_control_wrapper-14 -->

**Motor names and JSON in the error reports (low)**

**How likely:** after a fault. **You notice:** the message names the wrong Z motor: `z1` for z, `z2` for z1.

Six methods build `{'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}` locally instead of using `MOTOR_NUM_TO_NAME` (`3:
'z'`, `4: 'z1'`), so reports about motor z say `z1` and about z1 say `z2` (S `set_motor_pin/stock_board_no_boards`: `key798`
lists `['x', 'y', 'z1', 'z2', 'e']`; `check_protection_code/z_new_error_idle` says `z1`). `key798` formats a Python list with
`%s`, so its `values` use single quotes and are not valid JSON.

<!-- end of the text -->

</details>

<details><summary>Clearing one motor's fault clears the faults of all (motor_control_wrapper-15)</summary>

- **What you see:** And a fault number that the printer does not know shuts it down.
- **When:** After a fault: with a command in the console, or with a newer motor board.
- **Where:** [`motor_control_wrapper.py:1813`](../../klipper/modules/motor_control_wrapper.py#L1813),
  [`motor_control_wrapper.py:1317`](../../klipper/modules/motor_control_wrapper.py#L1317)
- **How to mend it:** Clear the motor that was named, and show an unknown number as it is (5 lines).

<!-- text: motor_control_wrapper-15 -->

**Error handling in the protection checks (low)**

**How likely:** after a fault, or by hand. **You notice:** Klipper shuts down, or the faults of the other motors are cleared
too.

- An error bit above 13, or a warning bit above 2, has no dictionary entry and raises `TypeError` in `check_protection_code`
  and the after-home check (S `check_protection_code/x_error_bit_14`).
- `MOTOR_CLEAR_ERR_WARN_CODE` clears every motor whatever `NUM` says; `NUM` only decides whether the extruder is cleared too
  (S `motor_clear_err_warn_code/num_2`).
- `MOTOR_CHECK_PROTECTION_AFTER_HOME` puts `DATA` into the frame as given, so `DATA=5` sends the clear sub-command instead of
  the query.
- `MOTOR_AUTO_CHECK_PROTECTION ... EXTRUDER=1` without an answer raises `TypeError` on its retry (a list into
  `parse_num_to_byte`), a shutdown under `gcode.py:341-344`.

<!-- end of the text -->

</details>

<details><summary>The command for the extruder's self-help never looks what is going on (motor_control_wrapper-19)</summary>

- **What you see:** It moves the head, heats and pushes filament whatever the printer is doing.
- **When:** By hand: a console command.
- **Where:** [`motor_control_wrapper.py:1502`](../../klipper/modules/motor_control_wrapper.py#L1502)
- **How to mend it:** Refuse it when nothing prints (2 lines).
- **In a program of your own:** Each command says in which states it may run, and one place checks that for all.

<!-- text: motor_control_wrapper-19 -->

**`MOTOR_EXTRUDER_RETRY_PROCESS` has no gate (low, WALL)**

**How likely:** by hand. **You notice:** the head moves, heats and extrudes, whatever the printer is doing.

Any console can run it: it disables the extruder, lifts Z, goes to the purge position, heats to the material maximum, waits
30 s without a temperature wait, extrudes 70 mm and returns, whatever the printer is doing (S
`cmd_MOTOR_EXTRUDER_RETRY_PROCESS/*`).

<!-- end of the text -->

</details>

<details><summary>The motors measure their heat, and nobody can see it (motor_control_wrapper-23)</summary>

- **What you see:** Each motor's board measures its own temperature and the voltage of the supply. Klipper's command for such
  questions knows both, but its limit ends before them. Screen, network page and log do not show them. Only the warning above
  115 °C comes.
- **When:** Always.
- **Where:** [`motor_control_wrapper.py:1846`](../../klipper/modules/motor_control_wrapper.py#L1846),
  [`motor_control_wrapper.py:527`](../../klipper/modules/motor_control_wrapper.py#L527),
  [`fn_102a4.c:68`](../../firmware/motor/src/fn_102a4.c#L68)
- **How to mend it:** Raise the limit from 12 to 18 (2 lines), and show the numbers.
- **In a program of your own:** Heat, voltage and load of each motor stand on the status page, and one that gets warmer than
  usual is named early.

</details>

<details><summary>The motors feel dirt and wear, and nobody asks them (motor_control_wrapper-24)</summary>

- **What you see:** Each motor's board knows at every moment how much current its motor needs. Klipper has a command that
  reads it, and no program uses it. A dry rod, a belt that is too tight or a worn bearing shows up only when the axis blocks
  and the print is lost.
- **When:** Always.
- **Where:** [`motor_control_wrapper.py:1846`](../../klipper/modules/motor_control_wrapper.py#L1846),
  [`fn_102a4.c:42`](../../firmware/motor/src/fn_102a4.c#L42)
- **How to mend it:** Move each axis over its whole length now and then and keep the current as a curve (60 lines).
- **In a program of your own:** A check-up at the push of a button: each axis runs its length, and the printer compares the
  force with the day it was new and shows where it got stiff.

</details>

</details>

## Harmless

- <a name="mot_023-5"></a>**Each Home uses memory of a motor board twice, without harm.**
- <a name="mot_023-8"></a>**Limits and values that make no sense are accepted.**
- <a name="mot_023-12"></a>**Some test commands of the motor boards do not do what they say.**
- <a name="mot_023-13"></a>**A motor board without its crystal runs on and says nothing.**
- <a name="mot_023-14"></a>**The current of a resting motor is an old value.**
- <a name="motor_control_wrapper-21"></a>**The motors fill the log also while nothing happens.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Each Home uses memory of a motor board twice, without harm (mot_023-5)</summary>

- **What you see:** One setting of the motor for X is written twice at every Home, and each time its board gives back memory
  that another part still names. With Creality's settings nobody reads that memory, so nothing happens. No fault of a printer
  has been traced to it.
- **When:** Always, with every Home.
- **Where:** [`fn_08ebe.c:15`](../../firmware/motor/src/fn_08ebe.c#L15)
- **How to mend it:** Give the second controller tables of its own (4 lines).
- **In a program of your own:** The boards use fixed memory only.

<!-- text: mot_023-5 -->

**Every parameter write frees the same memory twice (read)**

**How likely:** always, with every `G28`. **You notice:** nothing.

A write of any parameter (`06 01`) makes the board rebuild its control tables. The rebuild copies one controller into a
second one, pointers included, and then frees and allocates the tables of both (`0x8618`, `0x8ebe`). So the second one frees
memory that the first one is using again. In most cases the allocator hands back the same block and nothing goes wrong. In
one order of free blocks two owners get the same memory. The tables are read only while `cur.fal.en` is on, and both programs
leave it off, so nothing comes of it. Stock's `[homing_override]` writes the parameter `kp` of the X board twice for every
`G28`. No fault on a printer has been traced to it.

<!-- end of the text -->

</details>

<details><summary>Limits and values that make no sense are accepted (mot_023-8)</summary>

- **What you see:** A period of zero, a calibration without a single measurement, a resistance that is no number, or words
  that are too long are taken over and can stop the board.
- **When:** By hand: test commands and values of your own.
- **Where:** [`fn_0b182.c:11`](../../firmware/motor/src/fn_0b182.c#L11),
  [`fn_0d596.c:81`](../../firmware/motor/src/fn_0d596.c#L81), [`fn_0ca1c.c:44`](../../firmware/motor/src/fn_0ca1c.c#L44),
  [`fn_0e4f0.c:140`](../../firmware/motor/src/fn_0e4f0.c#L140)
- **How to mend it:** Check each value against its range (20 lines).
- **In a program of your own:** Every value has a range, and one outside it is refused with its name.

<!-- text: mot_023-8 -->

**Smaller ones**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| In emergency pin mode 3 the position limit for a stall is fixed; `stall_pos_err_rad` works in mode 1 only | not known. The limit you set has no effect | `0xb816` | read |
| The extruder's program clears and adds to another timer than the one that counts its steps. Nothing calls either function | never in stock. Nothing | `mot0_022` `0x4490` | read |
| Saving all parameters can report success although one after number 225 was not written | after a fault. A setting is gone after the next power-on | `0xab4a` | replayed |
| The electrical offset calibration reports a save that worked at the third try as failed, and never checks the write of the header | after a fault. A calibration that is reported as failed although it was saved | `0xca1c` | read |
| With no sample points it passes and stores an offset that is no number. No command sets that count | never in stock. Nothing | `0xca1c` | replayed |
| Stopping a resistance measurement after a finished one frees its memory again | by hand. The board may stop | `0xe8fe` | read |
| A resistance that is no number passes the check of the motor's identification | after a fault. A motor that runs badly | `0xe4f0` | read |
| A PWM period of 0 is taken, and is divided by | by hand. The board may stop | `0xb182`, `0xb690` | read |
| The two toggle commands, in a frame and in the text shell, remember their own state each, so a toggle can switch on what is already on | by hand. A switch that does the opposite of what you expect | `0xf854` | replayed |
| If the crystal does not start, the board runs on its internal clock and says nothing | after a fault. Nothing | `0x3622` | read |
| The text shell does not check the length of its words | by hand. The board may stop | - | read |

<!-- end of the text -->

</details>

<details><summary>Some test commands of the motor boards do not do what they say (mot_023-12)</summary>

- **What you see:** The switch for on and off can turn on what is already on. The limit for a stall that you set is not used
  in every mode. Two functions of the extruder's board change the wrong counter, and one test frees its memory twice.
- **When:** By hand: test commands. Klipper does not use them.
- **Where:** [`fn_0f854.c:23`](../../firmware/motor/src/fn_0f854.c#L23),
  [`fn_0b816.c:34`](../../firmware/motor/src/fn_0b816.c#L34), [`fn_04490.c:9`](../../firmware/motor/src/fn_04490.c#L9),
  [`fn_0e8fe.c:180`](../../firmware/motor/src/fn_0e8fe.c#L180)
- **How to mend it:** One line each.

</details>

<details><summary>A motor board without its crystal runs on and says nothing (mot_023-13)</summary>

- **What you see:** If the crystal does not start, the board uses its internal clock, which is less exact. A question that
  comes sooner than 0.12 ms after another one also gets no answer; Klipper leaves 3 ms.
- **When:** After a fault: the crystal of a motor board is broken.
- **Where:** [`fn_037f6.c:28`](../../firmware/motor/src/fn_037f6.c#L28),
  [`fn_05670.c:5`](../../firmware/motor/src/fn_05670.c#L5)
- **How to mend it:** Report the missing crystal as a warning.
- **In a program of your own:** A board says at its start which of its parts work.

</details>

<details><summary>The current of a resting motor is an old value (mot_023-14)</summary>

- **What you see:** While a motor's control is off, the question for its current gives back the value of the last control
  step, or zero after switching on. The raw values of both phases are measured all the time.
- **When:** By hand: a question in the console while the motor is off.
- **Where:** [`fn_102a4.c:39`](../../firmware/motor/src/fn_102a4.c#L39),
  [`fn_08186.c:63`](../../firmware/motor/src/fn_08186.c#L63)
- **How to mend it:** Measure in every step, also while the control is off (2 lines).
- **In a program of your own:** A reading comes with the time at which it was measured.

</details>

<details><summary>The motors fill the log also while nothing happens (motor_control_wrapper-21)</summary>

- **What you see:** The log gets a line with statistics every three seconds. Some commands do useless work or show the help
  of another.
- **When:** Always.
- **Where:** [`motor_control_wrapper.py:2806`](../../klipper/modules/motor_control_wrapper.py#L2806),
  [`box_wrapper.py:3559`](../../klipper/modules/box_wrapper.py#L3559)
- **How to mend it:** Return "nothing to report" while there is nothing, in this module and in that of the CFS (2 lines).

<!-- text: motor_control_wrapper-21 -->

**`stats` keeps klippy's statistics log on (low)**

**How likely:** always. **You notice:** a `Stats` line every 3 s in `klippy.log`, also when the printer does nothing.

`stats` returns `(True, '')` whenever `overcurrent_switch` is off, the stock board's setting (`decode.md`, statistics). Stock
`extras/statistics_ext.py:65-70` logs a `Stats` line every 3 s when any object returns a true first element, so this module
alone keeps that line in `klippy.log` every 3 s, idle or not.

**Unused work (cosmetic)**

**How likely:** always. **You notice:** nothing, or a literal `%s` in the console.

- `transparent_send_gcmd` builds an `ff`-addressed `set485_addr` frame through `data_pack` (line 283) and never uses it; the
  side effect is one `lookup_object('auto_addr')` (`decode.md`, transport).
- The module imports `math` twice (lines 4 and 7, `decode.md`, module level).
- `MOTOR_M_UUID` calls `respond_info('get dev_uuid: %s', uuid)` with two arguments: the console shows a literal `%s`, and the
  UUID is passed as `respond_info`'s `log` flag.

**Help texts copied between commands (cosmetic)**

**How likely:** always. **You notice:** a help text that belongs to another command.

- `motor_version_help` and `motor_uuid_help` hold the same text, `'MOTOR_VERSION NUM=1 DATA=0 查询固件版本号'`, and `MOTOR_M_UUID`
  is registered without `desc` (`surface.txt`, `init.txt`).
- `cmd_MOTOR_EXTRUDER_RETRY_PROCESS_help` begins with its own attribute name.
- `motor_check_cut_pos_help` says `tall引脚` (*inference*: `stall`).
- Misspelt names that are part of the surface and must be kept: `motort_stall_mode`, `get_status(self, eventime)`.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`motor_control_wrapper` is the part of Klipper that talks to the motors. Creality ships it without source. The module in this
repository does the same as Creality's, on purpose. `mot_023` is the program on the board of each motor; an address is in
`mot0_023` as it runs. None of its faults was provoked on a real board. [The marks](README.md#the-marks) of the folded texts.
"Stock" is Creality's version. Paths begin in `notes/`. **WALL** marks an entry where a motor can run into a wall.

<details><summary>More that was found, without a line in the list</summary>

**A frame that follows too closely loses its first byte (emulated)**

**How likely:** never in stock, as far as the emulated runs show. **You notice:** a request without an answer.

The board needs up to about 0.12 ms after a frame before it takes the next one. A frame that starts sooner is not answered.
In the emulated runs stock's Klipper left 3 ms or more.

**Seen on the bus**

- Klipper's address search (`f7 fe 05 00 a1`) goes unanswered once all boards have their address, and holds the bus for its
  full second each time. 527 of 527 were unanswered in the logs of one printer on `1.1.4.11`. Every other request waits
  behind it.
- `MOTOR_GET` data 7 and 8, the measured currents, read 0.0 at rest on every board. The value is only updated while the
  control loop runs. Data 9 and 10 are measured all the time.

</details>

<details><summary>Small improvements</summary>

- **Validate `motor_closed_loop`.** An unknown name such as `q` is ignored with no read, error or log, and
  `motor_params_table` stays empty (`surface.md`, "Gate tree"). A typo disables closed-loop setup for that motor silently.
- **Declare the dependency on `[box]`.** `__init__` calls `printer.lookup_object('box')` with no default (`init.txt`).
  Without `[box]` loaded first, that raises `key122 Unknown config object 'box'` (`klippy.py:93-94`). The stock board gets
  this right only by include order (`printer.cfg:13-14`).
- **Read the enable pin from config.** `'!PA9'` is a literal in the closed module (`enable_pin_pa9`, `init.txt`).
  *Inference*: it is the stepper enable pin of `printer.cfg:61`, so the two must be kept in sync by hand.
- **Bound the extruder wait.** Every extruder exchange uses stock's `ExtruderRetryAsyncCommand`, one send and up to 60 s of
  waiting (`klippy_stock_core.md` 4). A motor board that does not answer blocks the caller, including klippy's stats timer
  when `overcurrent_switch` is on, for a minute per exchange. A timeout in the order of the 2 s MCU-side `timeout_ms` would
  bound it.
- **Type the parameter table.** A configured tuning value is evaluated as a Python expression, so
  `x_controller_pos_loop_pid_param_kp=100` becomes `'value': 100`, an `int`, in a parameter whose `value_type` is `'float'`
  (`surface.md`, "Gate tree"). Parse by `value_type` and validate against `scope`.

</details>

<details><summary>Ideas for a part of your own</summary>

- **A shared RS485 bus layer instead of borrowing `box`.** *Target: Rust.* 30 methods of this module go through
  `box.box_action`, and both modules name `motor_send_data` (`surface.md`, cross-blob names). The motor driver depends on the
  CFS module's internals for its transport. One bus service that both the motor and the CFS drivers use would remove that
  coupling and the dependency on `[box]` under "Small improvements". Rust because the bus has frame-level deadlines
  (`TIMEOUT_SHORT_TIME_MS = 50`, `decode.md` module level; the live boot's discovery reads time out after about 50 ms) that a
  Python greenlet shares with everything else in klippy.
- **State published by its owner.** *Target: native Klipper* (status and events are Klipper's own mechanism). `get_status`
  reads `box.box_action.cut.cut_present` and `box.box_action.boxcfg.cut_pos_x` on every call (`surface.md`, `get_status`).
  The cutter state belongs to one owner, and other modules should subscribe to it.
- **Typed config parsing.** *Target: native Klipper.* Replace the `eval` of tuning values with Klipper's typed getters
  (`getfloat`/`getint` with bounds per `value_type` and `scope`): no code execution from config, errors named by key.
- **A schema for the 1135 motor parameters.** *Target: native Klipper* (a config schema checked at load). Each motor reads
  227 `<m>_<param>` keys with a `None` default, and a compiled table holds `value_id`, type and scope
  (`init.motor_closed_loop-x,y,z,z1,e.txt`). A schema file with explicit types, ranges and the firmware's own defaults would
  make the config checkable and the diff against the motor firmware visible.

</details>
