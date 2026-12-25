# Flush volume between two colours (`filament_change`)

You need this page when you replace the formula for the flush or use it in a program of your own. In plain words it is on
[Flush volume](../../docs/flush_volume.md).

How the stock K2 Plus host (firmware `1.1.8.0`) decides how much filament to flush when switching from one
colour to another. Source of truth: the closed `filament_change` object inside the stock `c_helper.so`, function
`get_flushing_volume`, which stock `box_wrapper` calls on a colour change (`notes/filament_change.surface.md`).

Everything here is confirmed off-hardware. "decode" refers to `notes/filament_change.decode.md`;
"sweep" to the differential test `tests/klipper/filament_change_diff.sh`, where stock
`c_helper.so` produced the cited values. The unit of the result is not established here.

The code of this object is the same in `1.1.7.0` and `1.1.8.0`; the two files differ only
in debug and link-time data.

The method and its numbers are Bambu Studio's (`src/libslic3r/FlushVolCalc.cpp`, AGPL-3.0); stock's object has them in C.

## Interface

`int get_flushing_volume(rgb_t source, rgb_t target)`, with `rgb_t` three bytes
`r, g, b` (0-255) passed by value. `source` is the colour being flushed out,
`target` the new one. The result is an integer from 60 to 800.

## What it computes

From the decode, steps 1-9; every operation's precision is listed there:

1. Each colour is scaled to 0-1 per channel and converted to hue, saturation and
   value (HSV).
2. A hue/saturation distance: both colours placed on a colour wheel (hue as the
   angle, saturation times value as the radius), the straight-line distance
   between them, capped at 1.2.
3. A luminance per colour, `0.3 r + 0.59 g + 0.11 b`.
4. Going from darker to lighter (or equal luminance): a luminance term
   `560 * (difference)^0.7`. Going from lighter to darker: `80 * difference`, and
   the hue distance is also capped by `0.67 * target value + 0.33 * source value`.
5. The hue term is `230 * distance`; the two terms are combined as the third side
   of a triangle with a 120 degree angle between them.
6. The result is raised to at least 60, truncated to an integer and capped at 800.

The order matters: black to white needs 560, white to black 80; red
`(255, 0, 0)` to blue `(0, 0, 255)` needs 237, blue to red 393. Identical colours
give the minimum, 60 (sweep, corner section). Stock's own self-test, black to
`(225, 55, 180)`, gives 427 (`main`, sweep).

Across the 1235848 sweep calls the results span 60 to 688; 60 applies 92056
times and 800 never. *Inference*: with the hue term at most 276 and the
luminance term at most 560, the triangle side stays below about 738, so the cap
of 800 is never reached.

## Reproducing it exactly

The computation mixes single and double precision step by step and calls the C
library's `pow`, `sin`, `cos`, `fmod`, `fmin`, `fmax`, `sqrt` and `sqrtf`. A
reimplementation that wants identical results follows the decode's precision for
every operation and uses the same libm; a change as small as computing the
exponent `0.7` in double instead of single precision changed 2 results of the
first sweep, 1059720 calls without the gray levels (decode, rust port notes).

## Needs live confirmation

Nothing: the result is a pure function of the two colours, confirmed against
stock on 1235848 calls.
