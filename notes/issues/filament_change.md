# Flush volume: known issues

The printer calculates here how much filament it pushes out when the colour changes. Nothing on this page costs a print.

**All that was found:**

<!-- first: filament_change-1 -->
1. [The calculated flush has limits that never act](#filament_change-1).
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: filament_change -->

## Harmless

- <a name="filament_change-1"></a>**The calculated flush has limits that never act.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The calculated flush has limits that never act (filament_change-1)</summary>

- **What you see:** The calculation of how much filament a change of colour needs carries a largest amount it can never reach
  and three numbers that nothing uses.
- **When:** Always.
- **Where:** [`filament_change.rs:141`](../../klipper/chelper/src/filament_change.rs#L141),
  [`filament_change.rs:27`](../../klipper/chelper/src/filament_change.rs#L27)
- **How to mend it:** Take them out, or use the smallest amount for supports that they seem to mean.
- **In a program of your own:** The amounts for a change lie open in one table that you can edit, for each pair of materials.

<!-- text: filament_change-1 -->

**Unused constants (low)**

**How likely:** always. **You notice:** nothing.

`g_min_flush_volume_from_support` (420), `g_min_flush_multiplier` (0.0) and
`g_max_flush_multiplier` (3.0) are declared but used by no function; the
minimum flush volume actually applied is a literal 60 (step 7 and "Unused
constants"). BambuStudio's `FlushVolCalc.cpp`, which the names match, uses 700
for the first one; whether stock meant to apply a minimum here is not known.

**Unreachable cap (low)**

**How likely:** never in stock. **You notice:** nothing.

The result is capped at `m_max_flush_volume` (800), but the formula cannot exceed
about 738 (hue term at most 276, luminance term at most 560, combined at 120
degrees); the 1235848-call sweep peaks at 688 (`notes/protocol/filament_change.md`).
The cap never acts.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`klipper/chelper/src/filament_change.rs` does the same as Creality's, on purpose. The evidence is in
`notes/filament_change.decode.md`. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**Leftover self-test `main` (low)**

**How likely:** never in stock. **You notice:** nothing.

`main` runs one hard-coded colour pair and prints the result. It is exported
from `c_helper.so` but nothing calls it.

</details>

<details><summary>Small improvements</summary>

- Remove the unused constants, or apply the intended minimum if one was meant;
  either way name the 60 that is applied.
- Drop `main` from the library.
- `extra_flush_volume` is always 0 (the only caller passes it as a constant);
  either expose it to the caller or remove it.

</details>

<details><summary>Ideas for a part of your own</summary>

- Compute the flush volume where the colours and the user's flush settings
  already are: as an open klipper module (or in the slicer's flush matrix), with
  the minimum, the cap and the multipliers configurable, instead of a closed
  native function with fixed constants. Target: native Klipper (upstreamable).

</details>
