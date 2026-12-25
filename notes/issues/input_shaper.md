# Vibration calibration: known issues

The printer shakes its axes, measures how they ring, and picks a filter against it, the input shaper. This is what goes wrong
with that.

**Worth knowing first:**

<!-- first: shaper_calibrate-1 resonance_tester-2 resonance_tester-1 -->
1. [The vibration calibration tries three of five methods](#shaper_calibrate-1). Add `'2hump_ei','3hump_ei'` to
   `variable_autotune_shapers` in `gcode_macro.cfg` and calibrate again.
2. [A vibration calibration is saved although it says it is not](#resonance_tester-2). Note the old values in `printer.cfg`
   before you calibrate.
3. [Calibrating Y alone overwrites X](#calibrating-y-alone-overwrites-x). Calibrate both with `SHAPER_CALIBRATE`, or X after
   Y.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: resonance_tester.py shaper_calibrate.py calc_psd -->

## These can cost you a print

They happen without any fault.

### Calibrating Y alone overwrites X

- **What you see:** A vibration calibration of the Y axis alone is saved for X as well. That fits a printer whose bed moves,
  not this one: X then prints with the wrong values.
- **When:** By hand: `SHAPER_CALIBRATE AXIS=Y`. The printer's own calibration measures both axes.
- **What to do:** Calibrate both with `SHAPER_CALIBRATE`, or X after Y.

<details><summary>For programmers: resonance_tester-1</summary>

- **Where:** `resonance_tester.py:328` in Creality's image
- **How to mend it:** Copy Y to X only on a printer whose bed moves (2 lines).
- **In a program of your own:** Each axis keeps what was measured for it.

<!-- text: resonance_tester-1 -->

**`SHAPER_CALIBRATE AXIS=Y` overwrites X as well (medium, read)**

**How likely:** by hand. The printer's own calibration measures both axes. **You notice:** X prints with Y's shaper.

With `AXIS=Y` the result is saved and applied for `x` too (`resonance_tester.py`, `copy_TestAxis_y_to_x`). That fits a
printer with a moving bed, not this one. The console says so in a line that begins with `copy_TestAxis_y_to_x`. Calibrate both axes
with `SHAPER_CALIBRATE`, or X after Y.

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="calc_psd-1"></a>**The vibration measurement can fail for no reason.** Measure again.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The vibration measurement can fail for no reason (calc_psd-1)</summary>

- **What you see:** The vibration measurement can end with error 2313 although nothing is wrong. The program that calculates
  it reads four bytes too many, and with some numbers of values it crashes.
- **When:** At times: the number of values is a multiple of 128.
- **Where:** [`calc_psd.cpp:180`](../../programs/services/calc_psd/calc_psd.cpp#L180)
- **How to mend it:** Trust the size of the memory, not the number in it (2 lines).
- **In a program of your own:** A length that comes from another program is checked before it is used.

<!-- text: calc_psd-1 -->

At `0x11838`: it trusts the count in `psm_samples` and reads past the segment. Klipper makes the segment four bytes too small, so the last Z value is wrong each time that all samples lie inside the time of the test. With a multiple of 128 samples the read leaves the page, and Klipper reports `key313`.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="resonance_tester-2"></a>**A vibration calibration is saved although it says it is not.** Note the old values in
  `printer.cfg` before you calibrate.
- <a name="resonance_tester-4"></a>**A rail that sticks a little spoils the vibration calibration.** If corners still show
  echoes after the calibration, set a lower acceleration for outer walls in the slicer, about 2000 mm/s2.
- <a name="shaper_calibrate-1"></a>**The vibration calibration tries three of five methods.** Add `'2hump_ei','3hump_ei'` to
  `variable_autotune_shapers` in `gcode_macro.cfg` and calibrate again.
- <a name="shaper_calibrate-2"></a>**Two calibrations of the same printer can end differently.** Calibrate twice. Of two
  results of the same kind the one with the higher frequency rounds corners less.
- <a name="calc_psd-2"></a>**The vibration measurement needs a program beside Klipper.** Use linux/services/calc_psd. It
  calculates the same with Klipper's own functions.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A vibration calibration is saved although it says it is not (resonance_tester-2)</summary>

- **What you see:** The command writes the new values at once. Its last line still asks you to save them. The old values are
  gone.
- **When:** Always, after `SHAPER_CALIBRATE`.
- **Where:** `resonance_tester.py:337` in Creality's image
- **How to mend it:** Show old and new values and save when the user says so (6 lines).
- **In a program of your own:** A calibration shows what changes, and you choose what stays.

<!-- text: resonance_tester-2 -->

**`SHAPER_CALIBRATE` saves at once (low, read)**

**How likely:** always. **You notice:** the old values are gone, although the last line asks you to run `SAVE_CONFIG`.

The command ends with `CXSAVE_CONFIG`, which writes `printer.cfg`. The text after it is still upstream's and says that
nothing is saved. Note the old values before you calibrate.

<!-- end of the text -->

</details>

<details><summary>A rail that sticks a little spoils the vibration calibration (resonance_tester-4)</summary>

- **What you see:** The calibration shakes the head on one spot. When a rail sticks a little, the axis answers at a wrong
  frequency, and corners keep their echoes. An owner of a K2 Plus got 64 Hz for X this way, and 42 Hz with the newer way of
  Klipper, which moves the axis slowly along while it shakes.
- **When:** Not known on how many printers. One owner has shown both curves.
- **Where:** `resonance_tester.py:96` in Creality's image
- **How to mend it:** Take the slow movement over from Klipper 0.13 (about 60 lines).
- **In a program of your own:** The axis moves along while it is measured, and the curve is shown with the result.

<!-- text: resonance_tester-4 -->
The two curves, taken with an open Klipper on a K2 Plus, stand in
[k2-plus-custom-firmware 9](https://github.com/Jacob10383/k2-plus-custom-firmware/issues/9): 63.8 Hz and 4,500 mm/s² without
the slow movement, 42.2 Hz and 1,900 mm/s² with it. Creality's `resonance_tester.py` knows only the way without. Klipper has
the other since [0.13](https://github.com/Klipper3d/klipper/blob/master/docs/Releases.md) of April 2025.
<!-- end of the text -->

</details>

<details><summary>The vibration calibration tries three of five methods (shaper_calibrate-1)</summary>

- **What you see:** Two methods that suit an axis with two strong vibrations are left out of the comparison. The printer then
  takes one that rounds corners more, or it has to go slower.
- **When:** Always, on an axis with two strong vibrations.
- **Where:** `gcode_macro.cfg:43` in Creality's image
- **How to mend it:** Name all five in the macro (1 line).
- **In a program of your own:** All methods are compared, and the screen shows what each one costs in sharpness and speed.

<!-- text: shaper_calibrate-1 -->

**The calibration tries three of the five shaper types (medium, tested)**

**How likely:** always, on an axis with two strong resonances. **You notice:** a low shaper frequency, and with it less
acceleration or rounder corners than the machine could give.

Stock's code knows `zv`, `mzv`, `ei`, `2hump_ei` and `3hump_ei`, but reads the list of types to try from a macro
(`shaper_calibrate.py:94-96`), and stock's macro names the first three (`cfg/gcode_macro.cfg:42-43`,
`AUTOTUNE_SHAPERS`). A single dip cannot cover two resonances far apart, so the choice falls on a low `ei`, which
smooths more. Stock's own fit, run on recorded sweeps of one printer with all five types allowed, chose `3hump_ei` at a
much higher frequency and with less smoothing.

The two missing types work when they are set: `SET_INPUT_SHAPER SHAPER_TYPE_X=3hump_ei SHAPER_FREQ_X=<Hz>`, or
`shaper_type_x` in `[input_shaper]` (`input_shaper.py:14-20`). Adding them to the macro's list lets the calibration
try them.

<!-- end of the text -->

</details>

<details><summary>Two calibrations of the same printer can end differently (shaper_calibrate-2)</summary>

- **What you see:** When one method leaves no vibration at all at some frequency, all others that are nearly as good are
  thrown out, also those that round the corners less.
- **When:** At times, with a printer that vibrates little.
- **Where:** `shaper_calibrate.py:388` in Creality's image
- **How to mend it:** Allow a small rest, as today's Klipper does (1 line).

<!-- text: shaper_calibrate-2 -->

**A frequency with no vibration left throws out equally good ones (low, tested)**

**How likely:** at times. **You notice:** two calibrations of the same machine end with different types or frequencies.

For each type `fit_shaper` finds the frequency with the least vibration left, and then takes a gentler one if its
vibration is at most 1.1 times that (`:381-389`). When the least is 0 %, 1.1 times 0 is still 0, and every frequency
that leaves a trace too small to matter is out, however much less it smooths. The type then enters the comparison with a
needlessly low frequency and can lose it. Seen with stock's fit on a recorded sweep. Today's Klipper adds a small
constant to the limit (`best_res.vibrs * 1.1 + .0005`), which cures it.

A higher frequency is no gain by itself. The acceleration the calibration recommends follows from the smoothing.

<!-- end of the text -->

</details>

<details><summary>The vibration measurement needs a program beside Klipper (calc_psd-2)</summary>

- **What you see:** Creality's Klipper calculates the vibration measurement in this program and not by itself. On a system
  without it the measurement ends with key312.
- **When:** By hand: Creality's Klipper on another system.
- **Where:** `shaper_calibrate.py:278` in Creality's image, [`calc_psd:1`](../../linux/services/calc_psd#L1)
- **How to mend it:** Calculate in Klipper when the program is missing (5 lines).

</details>

</details>

## Harmless

- <a name="resonance_tester-3"></a>**A vibration test cannot be told which sensor to use.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A vibration test cannot be told which sensor to use (resonance_tester-3)</summary>

- **What you see:** The name of the printer's own sensor is changed into one that does not exist, and the test ends with an
  error.
- **When:** By hand: `TEST_RESONANCES` with CHIPS.
- **Where:** `resonance_tester.py:244` in Creality's image
- **How to mend it:** Take names of other sensors as they are (3 lines).

<!-- text: resonance_tester-3 -->

**`TEST_RESONANCES CHIPS=` cannot name the printer's sensor (low, read)**

**How likely:** by hand. **You notice:** an error about an unknown object `adxl345 lis2dw`.

A name without `adxl345` in it gets `adxl345 ` put in front (`cmd_TEST_RESONANCES`). The K2 Plus has a LIS2DW,
`[lis2dw]` in `printer.cfg`. Leave `CHIPS` out: the sensor of `[resonance_tester]` is then used.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

Both files are Klipper's open ones with Creality's changes, under `usr/share/klipper/klippy/extras/`. [The
marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**Older than today's Klipper**

Compared with `shaper_calibrate.py` of Klipper's master branch on 2026-12-22:

- Below 5 Hz stock sets the spectrum to zero (`MIN_FREQ`); today's Klipper fades it out below 10 Hz. Whether that ever
  changes a result was not shown.
- `_bisect`, which finds the highest acceleration, would never end if the smoothing were too high even at a standstill.
  Today's Klipper asks that first. With stock's lowest frequencies the smoothing at a standstill is 0.03 to 0.04 for
  every type, and the limit is 0.12 (computed with stock's `shaper_defs.py`), so stock never gets there.

</details>

<details><summary>Small improvements</summary>

- Name all five types in `AUTOTUNE_SHAPERS`, and take the small constant over from upstream. Target: native Klipper.
- Copy Y to X only on printers with a moving bed.
- Show the old and the new values and let the user save.

</details>
