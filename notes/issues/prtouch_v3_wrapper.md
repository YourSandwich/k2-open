# Homing and the bed: known issues

This is how Creality's printer behaves when it homes, looks for the build plate and measures the bed. The nozzle is the
probe: gauges in the head feel when it touches.

**Worth knowing first:**

<!-- first: homing-1 prtouch_v3_wrapper-3 prtouch_v3_wrapper-4 prtouch_v3_wrapper-1 z_tilt-1 -->
1. [Home drives a finished part into the nozzle](#home-drives-a-finished-part-into-the-nozzle). Take the part off before you
   press Home or start anything.
2. [With a hot bed the first layer depends on how the bed was
   measured](#with-a-hot-bed-the-first-layer-depends-on-how-the-bed-was-measured). With ABS, ASA or PC always measure before
   the print, or never, and set the height of the first layer for that.
3. [Home can fail although its last try was good](#prtouch_v3_wrapper-4). Stop the print and wait until nothing has moved for
   a while. Then clean the nozzle and the plate, and start the print again.
4. [A missing plate can pass as present](#a-missing-plate-can-pass-as-present). Look whether the plate lies on the bed before
   each print.
5. [A bed that gets more crooked with each try is only a
   warning](#a-bed-that-gets-more-crooked-with-each-try-is-only-a-warning). Clean the nozzle and the plate, and run the
   levelling again when the first layer is thicker on one side.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: prtouch_v3_wrapper homing.py bed_mesh.py z_align.py z_tilt.py -->

## Dangerous

Somebody or the printer can come to harm.

### Home drives a finished part into the nozzle

- **What you see:** Home moves the head to the middle at its present height and then raises the bed quickly to 10 mm. If a
  finished part still stands there, it hits the nozzle. Nothing asks before.
- **When:** By hand: Home, a levelling or a new print while a part is still on the bed.
- **What to do:** Take the part off before you press Home or start anything.

<details><summary>For programmers: homing-1</summary>

- **Where:** `homing.py:446` in Creality's image, `sensorless.cfg:126` in Creality's image
- **How to mend it:** Ask before homing when the last print was not confirmed as taken off (10 lines).
- **In a program of your own:** The printer knows that a part stands on the bed, and how high it is, until you say that it is
  gone.

</details>

## These can cost you a print

They happen without any fault.

### Without a stored measurement a print starts on an unmeasured bed

- **What you see:** When no measurement of the bed is stored and the print does not make one, Klipper prints without any
  correction. Only a line in the console says so.
- **When:** Rare: after a factory reset, with the levelling before the print switched off.
- **What to do:** Run the self-test or the levelling once after a factory reset.

<details><summary>For programmers: bed_mesh-1</summary>

- **Where:** `bed_mesh.py:1291` in Creality's image
- **How to mend it:** Measure when there is nothing stored (4 lines).
- **In a program of your own:** A print needs a measurement that fits plate and temperature. If there is none, it is made.

</details>

### With a hot bed the first layer depends on how the bed was measured

- **What you see:** With the bed above 80 °C the printer changes its measurement of the bed by fixed amounts of up to 0.1 mm,
  but only when it measured the area of the print. After measuring the whole bed they are missing, and the first layer comes
  out different.
- **When:** Always, for ABS, ASA or PC, when the whole bed was measured instead of the print's area.
- **What to do:** With ABS, ASA or PC always measure before the print, or never, and set the height of the first layer for
  that.

<details><summary>For programmers: prtouch_v3_wrapper-3</summary>

- **Where:** [`prtouch_v3_wrapper.py:1607`](../../klipper/modules/prtouch_v3_wrapper.py#L1607), `printer.cfg:352` in
  Creality's image
- **How to mend it:** Use them in both cases, and store with the mesh at which temperature it was measured (6 lines).
- **In a program of your own:** Measure at the print's temperature; a mesh carries its temperature and plate and is used for
  that alone.

</details>

### A missing plate can pass as present

- **What you see:** When the check for the build plate cannot decide, it gives the answer of the check before. A plate that
  is missing then counts as there, and the print goes onto the bare bed.
- **When:** At times: the sensor reads something between "plate" and "no plate" three times, and the last check found a
  plate.
- **What to do:** Look whether the plate lies on the bed before each print.

<details><summary>For programmers: prtouch_v3_wrapper-1</summary>

- **Where:** [`prtouch_v3_wrapper.py:1314`](../../klipper/modules/prtouch_v3_wrapper.py#L1314),
  [`prtouch_v3_wrapper.py:1348`](../../klipper/modules/prtouch_v3_wrapper.py#L1348)
- **How to mend it:** Forget the old answer at the start of the check (1 line).
- **In a program of your own:** A check has three answers: there, not there, not known.

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### Home goes on when the bed could not be straightened

- **What you see:** Before the first Home the bed drives down to its two light switches to stand straight. If that fails, the
  error goes to the log or is a short message, Home goes on, and the bed counts as straight until the motors are switched
  off.
- **When:** After a fault: a light switch is dirty or covered, or something lies under the bed.
- **What to do:** When [CZ2351](../../docs/errors.md#2351) or [CZ2352](../../docs/errors.md#2352) comes, stop the print and
  switch the printer off. Then look at the two light switches at the bottom and under the bed.

<details><summary>For programmers: homing-3</summary>

- **Where:** `homing.py:517` in Creality's image, `homing.py:506` in Creality's image, `homing.py:424` in Creality's image
- **How to mend it:** Stop Home when the bed is not straight (4 lines).
- **In a program of your own:** A step that failed stays failed. The next one that needs it asks for it again.

</details>

### A print starts although X never found its end

- **What you see:** When X moves its full length in the first homing of a print and feels no end, the print starts all the
  same, without a number on the screen. The printer takes a wrong place for the true one, and the part can lie as far off as
  the head was from the end of X.
- **When:** After a fault: X feels no end in the first homing of a print from the screen or the app, while the camera's AI is
  switched off, as it is when the printer is new.
- **What to do:** Watch the first homing. If the head does not reach the end of X, stop the print and press Home XY on the
  screen, not Home Z: only that homes X again.

<details><summary>For programmers: homing-8, homing-9</summary>

- **Where:** `homing.py:234` in Creality's image,
  [`PrintControl.c:1657`](../../programs/master_server/Control/PrintControl.c#L1657), `sensorless.cfg:168` in Creality's
  image
- **How to mend it:** Count no axis as homed after an error (3 lines), then the second try homes it too.
- **In a program of your own:** An axis counts as homed only after it has touched its end twice.

<!-- text: homing-8 -->

Klipper tells the toolhead a place for the axis before the move (`home_rails`), and that counts as homed. The error of the
move, `key22`, takes nothing back. `master-server` then sends the same `G28 Z` once more.

Creality's `[homing_override]` homes Y first, then X. When X feels no end, both count as homed, and the second try goes
straight to Z. When Y feels none, only Y counts, so the second try homes Y and X again: then nothing is lost. With the AI
switched on the first homing is `G28 X Y` (`AppModeSdPrint.c:551`), and its second try homes both.

Played on a PC with Creality's `master-server` and Klipper: X without an end, from the start on the screen to the running
print. The button for Z on the screen leaves X out just as the print did.

<!-- end of the text -->

**A print starts beside its place although X reported an error** (homing-9)

- **What you see:** X still reports a touch after it moved away from its end. The screen shows 2023 for half a second, then
  [TE2766](../../docs/errors.md#2766). The printer heats, homes only the bed and starts the print, 10 mm or more beside its
  place.
- **When:** After a fault: something presses on X, or its motor reports a touch that is none, in the first homing of a print
  from the screen or the app, while the camera's AI is switched off.
- **Where:** `homing.py:281` in Creality's image,
  [`AppModeSdPrint.c:1621`](../../programs/master_server/Control/AppModeSdPrint.c#L1621), `sensorless.cfg:168` in Creality's
  image
- **How to mend it:** Count no axis as homed after an error (3 lines, as for the line about X without an end).
- **In a program of your own:** An axis counts as homed only after it has touched its end twice.

<!-- text: homing-9 -->

Creality's main program and Klipper in an emulator, a print started as from the screen: Y homes, X touches its end, moves away and
touches still. Klipper reports `key23`, but it had told the toolhead a place for X before, so X counts as homed. The main
program does not repeat a homing with this number. After the wait for the heat it sends `G28 Z`, which leaves X and Y out, then
the levelling, and the print begins. Klipper then takes X for 332.5 mm while it stands at 342.5 mm; that was read, not measured.

<!-- end of the text -->

</details>

### A bed that gets more crooked with each try is only a warning

- **What you see:** When the measuring of the bed's tilt gets worse from try to try, Klipper gives a warning, keeps the last
  position and goes on with levelling and print.
- **When:** After a fault: dirt on the nozzle or a loose plate falsifies the measurement.
- **What to do:** Clean the nozzle and the plate, and run the levelling again when the first layer is thicker on one side.

<details><summary>For programmers: z_tilt-1</summary>

- **Where:** `z_tilt.py:129` in Creality's image
- **How to mend it:** Go back to the best try, or stop with an error (6 lines).
- **In a program of your own:** The best measurement counts, not the last one, and a bed that cannot be straightened stops
  the print.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="bed_mesh-2"></a>**Changing the bed's values without a loaded measurement stops Klipper.** Measure the bed once
  before you change its values.
- <a name="homing-2"></a>**A fault of a bed motor during Home ends in "internal error".** Switch the printer off, look for
  something under the bed, and check the plugs of the bed's motors.
- <a name="homing-7"></a>**After a failed Home the printer believes a wrong place.** Press Home again before you move
  anything by hand. If it fails again, switch the printer off.
- <a name="homing-4"></a>**After an interrupted flush, Home first moves blindly.** With the printer off push the head to the
  middle of the bed, then switch on and home.
- <a name="prtouch_v3_wrapper-4"></a>**Home can fail although its last try was good.** Stop the print and wait until nothing
  has moved for a while. Then clean the nozzle and the plate, and start the print again.
- <a name="prtouch_v3_wrapper-5"></a>**After a failed measurement the nozzle presses twice as hard.** Switch the printer off
  and on after a homing or a levelling that failed.
- <a name="prtouch_v3_wrapper-6"></a>**A levelling with wrong settings leaves the head too fast.** Keep the number of points
  odd and the same in both directions. Switch the printer off and on after such an error.
- <a name="prtouch_v3_wrapper-7"></a>**A test command for the levelling sensor can hang the printer.** Do not type the
  sensor's test commands. If the printer hangs, switch it off and on.
- <a name="prtouch_v3_wrapper-8"></a>**The built-in test for pressure advance never works.** Print the slicer's test for
  pressure advance instead.
- <a name="prtouch_v3_wrapper-18"></a>**The force sensor in the head rests while it prints.**
- <a name="z_align-2"></a>**With the first main board, lowering the bed can stop Klipper.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Changing the bed's values without a loaded measurement stops Klipper (bed_mesh-2)</summary>

- **What you see:** The call that takes over values changed by hand expects a loaded measurement. Without one it fails
  inside, and Klipper shuts down, also in the middle of a print.
- **When:** Rare: a program of your own, or the values are changed before the bed was ever measured.
- **Where:** `bed_mesh.py:159` in Creality's image
- **How to mend it:** Answer with an error when nothing is loaded (3 lines).
- **In a program of your own:** A wrong request gets an answer. It never stops the printer.

</details>

<details><summary>A fault of a bed motor during Home ends in "internal error" (homing-2)</summary>

- **What you see:** When a motor of the bed reports a fault while the printer homes, the code that should report it fails
  itself. The printer stops with an internal error ([XS2060](../../docs/errors.md#2060)) that names no motor.
- **When:** After a fault: something under the bed, or a motor or cable that has a problem.
- **Where:** `homing.py:417` in Creality's image, `homing.py:434` in Creality's image
- **How to mend it:** Raise an error with the motor's name (2 lines).
- **In a program of your own:** A fault names the motor and offers to try again.

</details>

<details><summary>After a failed Home the printer believes a wrong place (homing-7)</summary>

- **What you see:** When Home fails on X or Y, the motors stay on and the printer takes a wrong place for the true one. A
  move by hand can then run into the frame.
- **When:** After a fault: 2023, or an error of the levelling sensor. After 2021 and 2022 only when Home came from Fluidd, a
  macro or a print file.
- **Where:** `homing.py:457` in Creality's image, `homing.py:471` in Creality's image
- **How to mend it:** Switch the motors off before the error goes on (2 lines).
- **In a program of your own:** After an error in Home no axis counts as homed.

</details>

<details><summary>After an interrupted flush, Home first moves blindly (homing-4)</summary>

- **What you see:** If a flush was cut off, the next Home first moves the head 50 mm to the side and to the front at once,
  without looking at any limit. It can run into the frame.
- **When:** Not known: Home after a start that follows an interrupted flush.
- **Where:** `homing.py:377` in Creality's image
- **How to mend it:** Leave the waste chute with the end switches watched (5 lines).
- **In a program of your own:** No move without a known place, except towards an end switch.

<!-- text: homing-4 -->

**After an interrupted flush, `G28` moves before it homes (medium, read)**

**How likely:** not known. **You notice:** the head moves diagonally before homing and can run into a wall.

While the file `flushing_sign` exists in `/mnt/UDISK/creality/userdata/config/`, `G28` first runs `LEAVE_FLUSH_AREA`
(`homing.py:374-377`), which is `FORCE_MOVE STEPPER=stepper_y DISTANCE=100 VELOCITY=50` (`cfg/sensorless.cfg:134-136`).
`FORCE_MOVE` turns that one motor and looks at no limit (`force_move.py:78-121`). On this CoreXY printer it moves the head 50
mm in +X and 50 mm in -Y at once (*inference*, computed). At the first `G28` after power-on Klipper does not know where the
head is, so it can run into a wall. What writes the file was not found.

<!-- end of the text -->

</details>

<details><summary>Home can fail although its last try was good (prtouch_v3_wrapper-4)</summary>

- **What you see:** The precise homing counts a success at its last try as a failure. It wipes the nozzle and starts again,
  or gives up with [CZ2768](../../docs/errors.md#2768), and the print does not start.
- **When:** At times: the sensor agrees with itself only at the last of five tries.
- **Where:** [`prtouch_v3_wrapper.py:1164`](../../klipper/modules/prtouch_v3_wrapper.py#L1164)
- **How to mend it:** Remember that the try was good (2 lines).
- **In a program of your own:** Take the best of several tries and say how sure it is.

<!-- text: prtouch_v3_wrapper-4 -->

**The precise G28 re-check treats a success on its last try as a failure (medium)**

**How likely:** at times: the probe agrees with itself only at the last try. **You notice:** one more wipe and one more
round, or `key768` and a homing that is given up.

`prec_get_zeor_z` (after `NEXT_HOMEZ_NACCU`) breaks out of a round when a try agrees, then tests `loop >= max_try - 1` to
decide between "done" and "failed round". A try that agrees on the last attempt therefore runs `NOZZLE_CLEAR` and another
round; in the last round it raises key768 and aborts the home although the result was good (S
`prec_get_zeor_z/ok_only_on_last_try`; decode 1343-1348).

<!-- end of the text -->

</details>

<details><summary>After a failed measurement the nozzle presses twice as hard (prtouch_v3_wrapper-5)</summary>

- **What you see:** When a measurement breaks off while the nozzle is wiped, the sensor needs twice the force from then on.
  Each further failure doubles it again, and the head keeps higher speed limits, until the printer is switched off.
- **When:** After a fault: a measurement that broke off while the nozzle was wiped.
- **Where:** [`prtouch_v3_wrapper.py:1392`](../../klipper/modules/prtouch_v3_wrapper.py#L1392),
  [`prtouch_v3_wrapper.py:1387`](../../klipper/modules/prtouch_v3_wrapper.py#L1387)
- **How to mend it:** Put the values back in every case (4 lines).
- **In a program of your own:** A step hands its settings to the probe and never changes the probe's own.

</details>

<details><summary>A levelling with wrong settings leaves the head too fast (prtouch_v3_wrapper-6)</summary>

- **What you see:** A levelling that is refused because of its number of points or its name leaves the highest speed limits
  on, and the fan that cools the top of the hotend stays slow.
- **When:** By hand: an even or unequal number of points, or an empty name.
- **Where:** [`prtouch_v3_wrapper.py:1494`](../../klipper/modules/prtouch_v3_wrapper.py#L1494)
- **How to mend it:** Check first, and restore in every case (6 lines).
- **In a program of your own:** Checks come before the first change.

<!-- text: prtouch_v3_wrapper-6 -->

**A failed `BED_MESH_CALIBRATE` leaves the printer altered (medium)**

**How likely:** by hand: an even or not square number of points, or an empty profile name. **You notice:** the printer keeps
its highest speed limits and a slower heater fan.

The command raises the velocity limits to the `[printer]` maxima (30000 / 30000 / 800 on the board, Z accel 1000, Z velocity
30), lowers the heater fan and sets `isCalibrateFlg` before its checks, with no `try`/`finally`. An even or non-square
`probe_count` or an empty `PROFILE` raises and leaves all of it in place. With `isCalibrateFlg` stuck, `multi_probe_end` no
longer restores the fan after a plain probe (1157) (S `cmd_BED_MESH_CALIBRATE/full_even_count`, `/full_empty_profile`,
`multi_probe_end/during_calibration`).

<!-- end of the text -->

</details>

<details><summary>A test command for the levelling sensor can hang the printer (prtouch_v3_wrapper-7)</summary>

- **What you see:** If the sensor does not answer during a test command, the printer waits for ever, takes no commands and
  gives no reason.
- **When:** After a fault: a broken sensor or cable, and a test command in the console.
- **Where:** [`prtouch_v3_wrapper.py:193`](../../klipper/modules/prtouch_v3_wrapper.py#L193),
  [`prtouch_v3_wrapper.py:1092`](../../klipper/modules/prtouch_v3_wrapper.py#L1092)
- **How to mend it:** Give each wait a limit and a message (6 lines).
- **In a program of your own:** Every wait has a limit and names what it waits for.

<!-- text: prtouch_v3_wrapper-7 -->

**Waits without a timeout (low)**

**How likely:** after a fault of the sensor. **You notice:** the printer waits, takes no commands and gives no reason.

`cmd_TEST_PRES` polls until a channel triggers, `cmd_READ_PRES` waits for `C` samples and `wait_moves` polls the step
counters: a sensor that never triggers or sends nothing holds the G-code handler forever (decode, those methods). The read
loops advance by each reply's `len`, which the stock firmware never sends as 0 (`notes/prtouch_mcu_firmware.md`, "Buffers and
the read-back").

<!-- end of the text -->

</details>

<details><summary>The built-in test for pressure advance never works (prtouch_v3_wrapper-8)</summary>

- **What you see:** The command that should measure pressure advance heats, moves, pushes filament and then always ends with
  an error. It keeps 76 readings and needs 366.
- **When:** By hand: always, when somebody types this command.
- **Where:** [`prtouch_v3_wrapper.py:411`](../../klipper/modules/prtouch_v3_wrapper.py#L411)
- **How to mend it:** Keep a second of readings instead of 60 ms (1 line).
- **In a program of your own:** The gauge in the nozzle can measure pressure advance for each spool in a minute; make it work
  and offer it on the screen.

<!-- text: prtouch_v3_wrapper-8 -->

**`AUTO_APAX` never computes a value at the compiled defaults (high)**

**How likely:** always, when somebody gives this console command. **You notice:** the command heats, moves and extrudes, and
then ends with "Run Error!!".

`PrtouchApax._handle_resault` keeps each channel's buffer to `int(60.0 / acq_tkms)` samples (trimmed once longer than 1.2
times that), 76 at the default 0.78125 ms. The analysis needs `fifo_cnt = int((apax_max_pavl[0] + apax_max_pavl[1]) * 1.1 /
(acq_tkms / 1000))` samples, 366 at the defaults. Every run ends in `Run Error!! No data was received ... data_len=76,
need_len=366` after heating, extruding and moving. The ratio (286 ms needed, 60 ms kept) does not depend on `acq_tkms`; only
an `apax_max_pavl` sum below 0.065 s lets it compute. *Inference*: `60.0` was meant in seconds (S
`PrtouchApax._handle_resault/default_ring_100_samples`, `PrtouchApax.cmd_AUTO_APAX/defaults_ring_too_short`; decode,
`_handle_resault` 451-454, `cmd_AUTO_APAX` 615-617).

<!-- end of the text -->

**The test for pressure advance has three more mistakes** (prtouch_v3_wrapper-9)

- **What you see:** Even if it worked, the test would forget its result at the next start, take one direction of the extruder
  as standing still, and leave pressure advance at 0 when the printer is not homed.
- **When:** By hand: always, once the test itself works.
- **Where:** [`prtouch_v3_wrapper.py:626`](../../klipper/modules/prtouch_v3_wrapper.py#L626),
  [`prtouch_v3_wrapper.py:391`](../../klipper/modules/prtouch_v3_wrapper.py#L391),
  [`prtouch_v3_wrapper.py:518`](../../klipper/modules/prtouch_v3_wrapper.py#L518)
- **How to mend it:** Save and read the same name, keep the sign, and check homing first (8 lines).
- **In a program of your own:** A calibration runs only when its conditions are met, and its result is read back before it
  says that it is done.

<!-- text: prtouch_v3_wrapper-9 -->

**A saved pressure advance is never read back (medium)**

**How likely:** always, when a value was saved. With prtouch_v3_wrapper-8 nothing gets that far in stock. **You notice:**
after the restart pressure advance is 0.04 again.

`AUTO_APAX IS_SAVE=1` writes `configfile.set('prtouch default', 'sys_pavl', v)` and runs `SAVE_CONFIG`, which restarts
klippy. At start `PrtouchApax.__init__` reads that section as `std_prfs.getfloat('apax_sys_pavl', 0.04)`: the saved option
has another name, so the value is 0.04 again (S `__init__/saved_prtouch_default_as_written`, `/as_read`,
`PrtouchApax.cmd_AUTO_APAX/analysis_stored_and_saved`). Klippy still starts: `configfile.py:300-302` treats every
SAVE_CONFIG-block option as used.

**`AUTO_APAX` on an unhomed printer leaves pressure advance at 0 (medium)**

**How likely:** by hand. **You notice:** pressure advance stays 0 and the nozzle stays hot.

`RUN_TYPE=2` heats to the target, sets `SET_PRESSURE_ADVANCE ADVANCE=0.000` and the reduced limits (5000 / 5000 / 500 / 5),
then finds X or Y unhomed, prints the kinematic-position error and returns: pressure advance stays 0, the limits stay reduced
and the nozzle stays at its target (S `PrtouchApax.cmd_AUTO_APAX/xy_not_homed`; decode 566-568).

**`AUTO_APAX` reads one extruder direction's speed as 0 (medium)**

**How likely:** not known. prtouch_v3_wrapper-8 hides it. **You notice:** a wrong pressure advance without an error.

The firmware sends each apax sample's extruder speed term signed: the stepper's interval, negated when bit 1 of its flags
byte is set (`notes/prtouch_mcu_firmware.md`, "Pressure during extrusion (apax)", checked at `0x4cc4`-`0x4cf6`).
`PrtouchApax._handle_resault` decodes `espds` with `unzip_data(.., False)`, which masks each value to 32 bits (decode,
`unzip_data` 1217): a negative term `-n` becomes `2^32 - n`, and 429's `per_step_mm / (v / mcu_freq)` rounds it to 0.0 mm/s
for any realistic step distance. The speeds feed `cmd_AUTO_APAX`'s step detection (the `fifo_espd` tests against `max_e_spd`
and `min_e_spd`) and the `WAVE_APAX` chart lines. `AUTO_APAX` extrudes forward only (`apax_run_frdo` 1 to 5, positive `E`
under `M83`). If forward is the direction that sets the bit, no sample shows a speed step, `pa_up_vals` and `pa_down_vals`
keep only `sys_pavl`, and the run sets `sys_pavl + oft_rest` as the new pressure advance, saved with `IS_SAVE=1`, without an
error. Which direction sets the bit is not decoded. At the compiled defaults the short ring of prtouch_v3_wrapper-8 stops the
analysis first (decode, `PrtouchApax._handle_resault` 429, `cmd_AUTO_APAX`).

<!-- end of the text -->

</details>

<details><summary>The force sensor in the head rests while it prints (prtouch_v3_wrapper-18)</summary>

- **What you see:** The sensor that feels the force on the nozzle works for Home, levelling and wiping. Creality's own test
  for pressure advance reads from it how hard the filament is pushed. During a print nobody asks it, although a clog or a
  nozzle that scrapes could show there.
- **When:** Always.
- **Where:** [`prtouch_v3_wrapper.py:857`](../../klipper/modules/prtouch_v3_wrapper.py#L857),
  [`prtouch_v3_wrapper.py:466`](../../klipper/modules/prtouch_v3_wrapper.py#L466),
  [`prtouch_v3.c:629`](../../firmware/main_and_nozzle/src/prtouch_v3.c#L629)
- **How to mend it:** Read it during a print too and compare it with what is usual. That needs trials on a printer.
- **In a program of your own:** The head notices a clog or a hit by the force on the nozzle and pauses before the print is
  lost.

</details>

<details><summary>With the first main board, lowering the bed can stop Klipper (z_align-2)</summary>

- **What you see:** The board's older program does not know two commands that this Klipper sends without asking first.
- **When:** Not known: only with the first version of the main board.
- **Where:** `z_align.py:114` in Creality's image
- **How to mend it:** Look whether the board knows the command, and use the older form (8 lines).
- **In a program of your own:** Klipper and the boards' programs carry a version, and what a board cannot do is not offered.

<!-- text: z_align-2 -->

**`GET_MAX_Z` and `ZDOWN` shut down on an mcu0 130 board (medium)**

**How likely:** not known: only with the older main board. **You notice:** Klipper shuts down with `key60`.

`mcu_update` keeps a board tagged 130 on `mcu0_130`, whose dictionary lacks `query_finetuning` and the `safeDist` form of
`query_z_align`. `z_align.py:114` and `:167` look them up unguarded inside the command, so `GET_MAX_Z` fails with `Unknown
command: query_finetuning` and the printer shuts down with `key60` (emulated with the 130 board's commands; `ZDOWN` by the
same code path, not run). Whether 130-tagged boards run `1.1.7.0` in the field is unknown.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="homing-6"></a>**Home does nothing in the first seconds after switching on.** Wait until the printer has finished
  its start, and try again.
- <a name="prtouch_v3_wrapper-10"></a>**A change of the nozzle's temperature moves the height at once.** Keep one temperature
  for the whole print where the surface matters.
- <a name="prtouch_v3_wrapper-13"></a>**The measurement of a print's area is not kept.** Measure the whole bed again after
  you changed the plate.
- <a name="prtouch_v3_wrapper-2"></a>**The check for the plate forgets the bed and switches the nozzle off.** Home and heat
  again after a check that you started by hand.
- <a name="prtouch_v3_wrapper-12"></a>**A wrong setting for the levelling sensor gives no clear message.** Leave Creality's
  values for the sensor as they are.
- <a name="prtouch_v3_wrapper-11"></a>**The limit for the chamber's temperature cannot be set.** Leave `chamber_temp_max` out
  of the configuration.
- <a name="prtouch_v3_wrapper-19"></a>**The levelling sensor writes each of its steps into the console.** Write
  `prth_msg_show: False` under `[prtouch_v3]` in `printer.cfg`. An update can bring the old value back.
- <a name="z_align-1"></a>**The message about a bed that stays crooked mixes up its numbers.** Read the first number as the
  difference, the second as the tolerance and the third as the tries.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Home does nothing in the first seconds after switching on (homing-6)</summary>

- **What you see:** While the motors are being set up, Home writes a line and returns as if it were done. What follows in the
  same macro moves without a known place and is refused.
- **When:** Rare: a print or a macro right after the printer was switched on.
- **Where:** `homing_override.py:24` in Creality's image
- **How to mend it:** Wait for the motors, or raise an error (3 lines).
- **In a program of your own:** An order that cannot be done now waits or fails. It never says "done".

</details>

<details><summary>A change of the nozzle's temperature moves the height at once (prtouch_v3_wrapper-10)</summary>

- **What you see:** The printer corrects the nozzle's height for heat when the target changes, not when the nozzle has got
  there. During a print the height jumps by up to some hundredths of a millimetre.
- **When:** Always, when the file or you change the nozzle's temperature by some 10 degrees during a print.
- **Where:** [`prtouch_v3_wrapper.py:1125`](../../klipper/modules/prtouch_v3_wrapper.py#L1125)
- **How to mend it:** Follow the measured temperature in small steps (4 lines).
- **In a program of your own:** The correction follows the measured temperature.

</details>

<details><summary>The measurement of a print's area is not kept (prtouch_v3_wrapper-13)</summary>

- **What you see:** The next print without a measurement takes the older one of the whole bed.
- **When:** Always, when a print measured its area and the next one does not measure.
- **Where:** [`prtouch_v3_wrapper.py:1614`](../../klipper/modules/prtouch_v3_wrapper.py#L1614)
- **How to mend it:** Save it together with the area and temperature (4 lines).
- **In a program of your own:** Keep a mesh for each plate and temperature, and say on the screen how old the one in use is.

</details>

<details><summary>The check for the plate forgets the bed and switches the nozzle off (prtouch_v3_wrapper-2)</summary>

- **What you see:** After the check for the build plate the measurement of the bed is no longer in use, and the nozzle's
  target is 0. A print sets both again by itself.
- **When:** Always, after this check. It only shows when you start the check by hand.
- **Where:** [`prtouch_v3_wrapper.py:1306`](../../klipper/modules/prtouch_v3_wrapper.py#L1306),
  [`prtouch_v3_wrapper.py:1355`](../../klipper/modules/prtouch_v3_wrapper.py#L1355)
- **How to mend it:** Put mesh and target back at the end (4 lines).
- **In a program of your own:** A check leaves the printer as it was.

<!-- text: prtouch_v3_wrapper-2 -->

**`PRTOUCH_PLATFORM_DET` drops the active mesh and the nozzle target (medium)**

**How likely:** always, when `master-server` checks the plate. **You notice:** no bed mesh and a nozzle that cools down after
the check.

The detector runs `BED_MESH_CLEAR` when a mesh is active and never reloads it, and ends with `M104 S0` whatever the nozzle
target was. `master-server` runs it through the `platform_board_state_get` webhook (S `cmd_PRTOUCH_PLATFORM_DET/*`,
`platform_board_state_get/request`).

<!-- end of the text -->

</details>

<details><summary>A wrong setting for the levelling sensor gives no clear message (prtouch_v3_wrapper-12)</summary>

- **What you see:** When a setting for the sensor is missing or unusual, the printer does not start or the first measurement
  fails. The message does not name the setting.
- **When:** By hand: Creality's configuration has all of them.
- **Where:** [`prtouch_v3_wrapper.py:49`](../../klipper/modules/prtouch_v3_wrapper.py#L49),
  [`prtouch_v3_wrapper.py:699`](../../klipper/modules/prtouch_v3_wrapper.py#L699)
- **How to mend it:** Check the settings at the start and name them (5 lines).
- **In a program of your own:** All settings are checked at the start, and the message names the setting, its value and what
  is allowed.

<!-- text: prtouch_v3_wrapper-12 -->

**Missing pressure pins raise `AttributeError` instead of the message (medium)**

**How likely:** by hand. Stock's configuration has them. **You notice:** Klipper does not start, and the message does not
name the pins.

With no `pres_adc<n>_pin` and no `pres_cs<n>_pin`, `PrtouchPres.__init__` logs `Shutdown due to The GPIO port of the ADC or
CS1237 must be specified.` and reports through `PRTouchEndstopWrapper.check_reise` -> `print_msg`. That reads
`self.msg_show`, which `PRTouchEndstopWrapper.__init__` only sets after the helpers are built. Result: `AttributeError:
'PRTouchEndstopWrapper' object has no attribute 'msg_show'` at start instead of the intended error
(`prtouch_v3_wrapper.surface.md`, "Gate tree", with the traceback; S `__init__/no_pres_pins`).

**A compiled default the code cannot take (low)**

**How likely:** by hand. Stock sets a value. **You notice:** the first probe stops with an internal error.

`prth_max_chps` defaults to `None`, but `prec_get_zeor_z` 1337 and `probe_abnormal_retry` 1771 compare it with `<` / `<=`:
unset, the first probe raises `TypeError`. The board sets 8 (decode, those methods). `getfloat('regional_prtouch_percentage',
default=-1, minval=0.0, maxval=1.0)` is the same kind: stock `configfile` does not check defaults, so an unset key yields
`-1`, a value the key itself may not take (`init.txt`).

**`prth_nag_zend` builds one endstop per character of its pin (low)**

**How likely:** by hand. **You notice:** nothing.

`__init__` 871 iterates the configured pin string itself, so `PA0` makes three `MCU_endstop`s, each from `parse_pin` of one
character, and `PA10` makes four; each takes an oid and a trsync on the MCU. Nothing reads `nag_zend` afterwards (S
`__init__/prth_nag_zend`, `/prth_nag_zend_PA10`; decode 871). No stock config sets the key.

<!-- end of the text -->

</details>

<details><summary>The limit for the chamber's temperature cannot be set (prtouch_v3_wrapper-11)</summary>

- **What you see:** A limit for the correction by the chamber's temperature is read twice: above 5 the printer does not
  start, below it a second setting changes too.
- **When:** By hand: Creality's configuration leaves it out.
- **Where:** [`prtouch_v3_wrapper.py:735`](../../klipper/modules/prtouch_v3_wrapper.py#L735)
- **How to mend it:** Read the second setting under its own name (1 line).

<!-- text: prtouch_v3_wrapper-11 -->

**`chamber_temp_max` cannot be set to a temperature (medium)**

**How likely:** by hand. **You notice:** Klipper does not start with a value above 5.

The key is read twice: `getfloat(default=35.0, minval=0.0, maxval=50.0)` into `chamber_temp_max`, then `getfloat(default=1.0,
minval=0.0, maxval=5.0)` into `chamber_comp_inc`. `chamber_temp_max: 35` stops klippy with `key253 ... must have maximumof
5.0`. A value of 5 or less passes, but then sets both attributes to it (`surface.md`, "Gate tree"; D `__init__` 836/838, S
`__init__/chamber_temp_max_35`). *Inference*: the second read was meant to be `chamber_comp_inc`.

<!-- end of the text -->

</details>

<details><summary>The levelling sensor writes each of its steps into the console (prtouch_v3_wrapper-19)</summary>

- **What you see:** While the printer homes and measures the bed, the console in Fluidd fills with the sensor's own numbers.
  What you would want to read there scrolls away. A setting for tests was left on.
- **When:** Always.
- **Where:** `printer.cfg:336` in Creality's image,
  [`prtouch_v3_wrapper.py:1073`](../../klipper/modules/prtouch_v3_wrapper.py#L1073)
- **How to mend it:** Leave the setting off (1 line in `printer.cfg`).
- **In a program of your own:** Messages for tests go to the log. The console says what the printer does in one line for each
  step.

</details>

<details><summary>The message about a bed that stays crooked mixes up its numbers (z_align-1)</summary>

- **What you see:** "Too many retries" shows the difference where the number of tries belongs, and the tries where the
  tolerance belongs.
- **When:** After a fault: the two sides of the bed do not come together.
- **Where:** `z_align.py:222` in Creality's image
- **How to mend it:** Put the three values in their order (1 line).

</details>

</details>

## Harmless

- <a name="homing-5"></a>**A failed probing does not lower the bed.**
- <a name="prtouch_v3_wrapper-14"></a>**Precise homing measures one spot three times.**
- <a name="prtouch_v3_wrapper-15"></a>**The wait for standstill looks at one motor twice.**
- <a name="prtouch_v3_wrapper-16"></a>**The smoothing of the bed's measurement would shrink it.**
- <a name="prtouch_v3_wrapper-17"></a>**Messages of the levelling sensor repeat their first words.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A failed probing does not lower the bed (homing-5)</summary>

- **What you see:** Creality's code means to move the bed away from the nozzle when a measurement fails, but the comparison
  before it never fits, and the K2 Plus has no macro for it.
- **When:** After a fault: a measurement of the bed fails.
- **Where:** `homing.py:171` in Creality's image
- **How to mend it:** Compare with the list it really gets, and add the macro (6 lines).
- **In a program of your own:** After every failed step the hot nozzle leaves the part and the plate.

</details>

<details><summary>Precise homing measures one spot three times (prtouch_v3_wrapper-14)</summary>

- **What you see:** Three spots were meant. And the last count in its message is that of another setting.
- **When:** Always.
- **Where:** [`prtouch_v3_wrapper.py:1151`](../../klipper/modules/prtouch_v3_wrapper.py#L1151)
- **How to mend it:** Use the three offsets (1 line).

<!-- text: prtouch_v3_wrapper-14 -->

**The precise G28 re-check probes one spot three times (low)**

**How likely:** always. **You notice:** nothing.

The three probes of a try carry the offsets `[-0.25, 0]`, `[0.25, 0]`, `[0, 0]`, but the offset is applied only for the
third, which is `[0, 0]`: all three land on `pos_home` (S `prec_get_zeor_z/first_try_ok`; decode 1331-1335). The outlier
re-probe of the mesh applies its offsets (S `probe_outlier_check/one_outlier`).

**Smaller defects found in the decode (low)**

**How likely:** always, for most of them. **You notice:** at most a wrong word or number in a message.

- `TEST_PRES_AMPLITUDE`'s error path leaves `test_pres_amplitude_loop_cnt` set, so later unsolicited pressure frames write to
  the closed CSV file in the serial handler (S `PrtouchPres.cmd_TEST_PRES_AMPLITUDE/timeout`; decode 233, 279-288).
- The despike loop in `PrtouchApax._handle_resault` (434-436) always keeps the sample: the window starts with the sample
  itself, at distance 0 (S `PrtouchApax._handle_resault/check_counting`).
- `get_bst_time` 185 multiplies both terms by `pres_cal_fter[2]` (no `1 - a`); unused at the default 0 (D).
- `exten_matx` extrapolates the first and last rows with the row spacing where the column spacing belongs (1025-1026); equal
  spacings on the board's 9 x 9 mesh hide it (D).
- `prec_get_zeor_z`'s timeout message counts `g28_retry_times`, not `accu_g28_retry_times` (S
  `prec_get_zeor_z/rounds_exhausted`).
- `calc_z` can never run: `zmesh_calc_z` is `None` from `__init__` and nothing sets it (S `calc_z/unset`).
- `AUTO_APAX`'s analysis stops at the first empty channel instead of skipping it (S
  `PrtouchApax.cmd_AUTO_APAX/analysis_empty_first_channel`).
- `gcode_move` accepts no `None` axis (S `gcode_move/z_only`); none of its callers passes one.
- The `G29_TIME` message formats the time per point with `'%.3s'`, the first three characters of the number (decode 1971).

<!-- end of the text -->

</details>

<details><summary>The wait for standstill looks at one motor twice (prtouch_v3_wrapper-15)</summary>

- **What you see:** While the sensor waits for the motors to stop it counts one of the two motors of the head twice and the
  other not at all. It may measure while that one still turns.
- **When:** Always.
- **Where:** [`prtouch_v3_wrapper.py:297`](../../klipper/modules/prtouch_v3_wrapper.py#L297)
- **How to mend it:** Take each motor once (3 lines).

<!-- text: prtouch_v3_wrapper-15 -->

**The step-capture config names `stepper_y` for both X and Y on corexy (medium)**

**How likely:** always. **You notice:** nothing known.

`PrtouchStep.build_config` fills each axis slot with the last kinematic stepper active on that axis. On corexy both motors
are active on X and Y, so `config_prtouch_step` gets `stepper_y`'s oid for `oid_xstp` and `oid_ystp` (S
`PrtouchStep.build_config/board`: `oid_xstp=1 oid_ystp=1`). The main board then counts the B motor twice and the A motor not
at all; *inference*: `wait_moves` can return while the A motor still has steps queued.

<!-- end of the text -->

</details>

<details><summary>The smoothing of the bed's measurement would shrink it (prtouch_v3_wrapper-16)</summary>

- **What you see:** When it is switched on, it shrinks the correction to two thirds instead of smoothing it.
- **When:** By hand: it is off in Creality's configuration.
- **Where:** [`prtouch_v3_wrapper.py:766`](../../klipper/modules/prtouch_v3_wrapper.py#L766)
- **How to mend it:** Add up before dividing (1 line).

<!-- text: prtouch_v3_wrapper-16 -->

**The Gaussian mesh filter is a uniform box that shrinks the mesh (low)**

**How likely:** by hand. Stock leaves the filter off. **You notice:** a mesh that corrects a third too little.

With `prth_gas_calr` set, `__init__` 875 normalises the kernel but every entry reads the kernel's last value, so all nine
weights are `gauss(1, 1) / total`: 0.0751 each at `prth_gas_calr` 1, summing to 0.676. The filtered mesh is a box blur scaled
by about two thirds (S `__init__/prth_gas_calr_1`, `probe_outlier_check/gauss_filter`). Dormant: every stock config leaves
`prth_gas_calr` commented out.

<!-- end of the text -->

</details>

<details><summary>Messages of the levelling sensor repeat their first words (prtouch_v3_wrapper-17)</summary>

- **What you see:** They do so with each further fault. And one test command turns the extruder while it moves the head.
- **When:** After a fault: the second one of the same kind. The extruder turns only with the test command.
- **Where:** [`prtouch_v3_wrapper.py:1085`](../../klipper/modules/prtouch_v3_wrapper.py#L1085),
  [`prtouch_v3_wrapper.py:1708`](../../klipper/modules/prtouch_v3_wrapper.py#L1708)
- **How to mend it:** Copy the message before changing it, and leave the extruder out (3 lines).

<!-- text: prtouch_v3_wrapper-17 -->

**`check_reise` edits the module's error codes in place (medium)**

**How likely:** after a fault, from the second one of the same kind. **You notice:** "Shutdown due to Shutdown due to ..." in
the message.

`check_reise` prefixes `'Shutdown due to '` to `err_code['msg']` and replaces `err_code['values']`, on the dict it is given.
Every caller passes a module-level `PR_ERR_CODE_*` dict, so each further failure of the same kind in one klippy run reports
one more prefix (`Shutdown due to Shutdown due to ...`) and the values of the previous failure until replaced (S
`PrtouchApax.cmd_PRES_CHECK/not_sensed_second_time`; decode, `check_reise`).

**`TEST_PRTOUCH` sends the extruder position as an `E` word (low)**

**How likely:** by hand: a console command. **You notice:** the extruder turns with every move.

Each of the 20 moves passes the toolhead's full position, `E` included, as `G1 X.. Y.. Z.. E.. F6000`. Under `M83` every move
would extrude the current `E` value in millimetres (S `cmd_TEST_PRTOUCH/moves`; decode 2001-2003).

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`prtouch_v3_wrapper` is the module for the probe. Creality ships it without source. The module in this repository does the
same as Creality's, on purpose. The others are open files of Klipper that Creality changed. [The marks](README.md#the-marks)
of the folded texts. "Stock" is Creality's version. Paths begin in `notes/`. `S` and a name is a call recorded in
`prtouch_v3_wrapper.drive.txt`, `decode` a section of `prtouch_v3_wrapper.decode.md`.

<details><summary>Small improvements</summary>

- **Spelling in config keys and protocol names**: `temp_non_linaer_a/b/c`, `temp_non_linaer_*_list`, the MCU responses
  `resault_prtouch_pres` / `resault_prtouch_apax` / `resault_prtouch_step`, `check_reise`, `bed_mesh_calibate_state`,
  `set_z_temp_compensation_callbak`, the log title `DISTUURB_CTL` (`init.txt`, `surface.txt`, decode). The keys and message
  names are a compatibility surface. A later firmware can accept both spellings rather than rename.
- **One unit for the trigger switches**: `probe_prepare` sends `ned_hftr` as `int(pres_tri_fter[1] * 1000)`, 1000 with the
  defaults, into a `%c` field, and `cmd_TEST_PRES` as `int(pres_tri_fter[1])`, 1 (S `probe_prepare/board`,
  `PrtouchPres.cmd_TEST_PRES/triggered_second_poll`). The firmware parses the field into 32 bits and uses `ned_tftr` and
  `ned_hftr` only as on/off switches, so both arm alike (`notes/prtouch_mcu_firmware.md`, "The trigger"); the two scalings
  and the byte-sized field are misleading, not wrong.
- **Validate the pressure front end up front**: decide between HX711, ADC and CS1237 explicitly instead of through defaults
  that change with other keys (`pres_use_hx711`, `pres_adc0_pin`; `surface.md`, "Gate tree"), and reject contradictory
  settings such as ADC and CS1237 pins together (S `PrtouchPres._build_config/adc_and_cs` sends both).
- **Debug output over UDP** (`print_msg` 1254-1258, port 21021): fine as a feature, but it should be documented, and it sends
  every echoed message to any address the config names (S `print_msg/udp_*`).
- **Regional meshes are memory-only**: the regional path builds and sets the mesh but never saves a profile, while the full
  path saves `default` (S `cmd_BED_MESH_CALIBRATE/regional`). State the intent.
- **Fall compensation only on the regional path**: `bed_mesh_fall_comp_*` apply only there and only with the bed above 80
  (decode 1884-1891); the full mesh never gets them. One rule for both paths.
- **Literals in the mesh logic**: the `<= 150` edge re-probe (1876), the `0.181` and `0.2` compensation clamps (1231, 1304,
  1315) and the 21021 UDP port belong in the config.
- **Dead parameters**: `cal_bst_probe_z(add_pos, cal_pos)` ignores both and returns `def_hmvz_quick` (decode, nested
  functions).

</details>

<details><summary>Ideas for a part of your own</summary>

- **One explicit probe interface** (`native Klipper`). The same object is registered three times (`prtouch_v3`,
  `axis_twist_compensation`, inside `probe`; `extras/prtouch_v3.py:15-17`). Other modules reach into it: `homing.py` writes
  `z_full_movement_flag`, `gcode_move.py` reads `bed_mesh.fade_target`, `probe.py` and `homing.py` call
  `get_suspended_det_status()`. Two interface functions are instance lambdas (`get_position_endstop`,
  `get_z_compensation_value`). Define the probe, endstop and compensation interface once, without cross-module attribute
  writes (`surface.md`, interface table).
- **No command takeover at connect time** (`native Klipper`). `_build_config`, an MCU config callback, unregisters
  `bed_mesh`'s `BED_MESH_CALIBRATE` and `BED_MESH_PROFILE` and registers its own (S `_build_config/board`). Ownership of a
  command should be decided once at load, visibly.
- **One owner of the homing events** (`native Klipper`). Both stock `probe.py` and this wrapper handle `homing:*` for the
  same endstop, and the wrapper re-probes in `homing_move_end`, inside the outer probe session. One owner per event sequence
  removes the ordering and nesting questions.
- **Restore state on every exit** (`native Klipper`). Limits, fans, pressure advance, `isCalibrateFlg` and the mesh are
  changed by commands that can raise or return early (prtouch_v3_wrapper-2, -6, -9). A context manager per changed setting
  fixes the class of bug, not the instances.
- **Immutable error codes and bounded waits** (`native Klipper`). Build each error report from a constant instead of editing
  a shared dict, and give every MCU wait a deadline.
- **A typed numeric core for the probe data** (`Rust`). `unzip_data`, the pressure filters of `get_bst_time`, the step match
  of `get_bst_zoft`, the outlier check with its extrapolation and kernel, and the AUTO_APAX analysis are pure functions over
  sample arrays. As one tested library with the S records as fixtures, the defects of this page (kernel, ring size, spacing,
  empty channel) become unit tests.
- **A typed probe message schema shared with the firmware** (`Rust`). The `start_prtouch_pres` fields mix switches,
  thresholds and a weight in thousandths, one switch is scaled differently by its two callers and a `%c` field receives 1000
  (`notes/prtouch_mcu_firmware.md`, "The trigger"). One schema for host and `nozzle_mcu`, with types and ranges, says what
  each field is (decode, "MCU probe protocol").

</details>
