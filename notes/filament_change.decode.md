# filament_change: behaviour

You need this page when you check or change the formula for the flush. In plain words it is on [Flush
volume](../docs/flush_volume.md).

Stock `1.1.7.0`, `chelper/filament_change.o` and its code in `c_helper.so`. Evidence: the GIMPLE recovered from the object's
GCC 8.3 bytecode (`python3 tools/decompile/lto_dump.py filament_change.o`; method and reader in `msgblock_485.decode.md`).
Calibration: the reader's relink of all four functions (`RGB2HSV`, `calc_flushing_volume.constprop.0`,
`get_flushing_volume`, `main`) is found in `c_helper.so`'s `.text` word for word outside relocation sites, at `0x30f0`,
`0x3218`, `0x37d8` and `0x2460`. Lines are source lines from the dumps (`088t.fixup_cfg4` for statements, `232t.optimized`
for what the shipped code calls). Claims marked *inference* are not established.

The four functions are those of Bambu Studio's `FlushVolCalc.cpp` and `ColorSpaceConvert.cpp` (AGPL-3.0), put into C.

Below, `f()` is a conversion to `float` (single), `d()` to `double`. Every
operation is listed at the precision the code performs it in, because a
bit-exact port has to do the same.

## `get_flushing_volume(source, target)` (114-117)

Returns `calc_flushing_volume(source, target, extra_flush_volume)` with
`extra_flush_volume` fixed to `0.0` (GCC's ipa-cp clone
`calc_flushing_volume.constprop.0`; the dump carries `# DEBUG extra_flush_volume
=> 0.0`). `source` and `target` are `rgb_t` by value.

## `calc_flushing_volume(from, to, extra_flush_volume)` (74-106)

1. (80) `RGB2HSV(f(from.r) / 255.0f, f(from.g) / 255.0f, f(from.b) / 255.0f,
   &from_hsv_h, &from_hsv_s, &from_hsv_v)`; (81) the same for `to`. The six
   channel values (call them `fr fg fb`, `tr tg tb`) are reused below.
2. (82) `hs_dist = DeltaHS_BBS(from_hsv_h, from_hsv_s, from_hsv_v, to_hsv_h,
   to_hsv_s, to_hsv_v)`, inlined:
   - (19, `to_radians`) `h1_rad = f(d(h1 / 180.0f) * M_PI)`, same for `h2_rad`;
   - (27) `dx = f(cos(d(h1_rad)) * d(s1) * d(v1) - cos(d(h2_rad)) * d(s2) * d(v2))`;
   - (28) `dy = f(sin(d(h1_rad)) * d(s1) * d(v1) - sin(d(h2_rad)) * d(s2) * d(v2))`;
     the shipped code gets each angle's `sin` and `cos` from one `sincos` call;
   - (29) `dxy = sqrtf(dx * dx + dy * dy)`, all `float`;
   - (30) returns `f(fmin(d(1.2f), d(dxy)))`.
3. (86-87, `get_luminance`, line 66) `from_lumi = f(d(fr) * 0.3 + d(fg) * 0.59 +
   d(fb) * 0.11)`, `double` constants, summed left to right; same for `to_lumi`.
4. (89) if `from_lumi <= to_lumi`: (90) `lumi_flush = f(pow(d(to_lumi -
   from_lumi), d(0.7f)) * 560.0)`; the subtraction is `float`.
   Otherwise: (93) `lumi_flush = (from_lumi - to_lumi) * 80.0f`, `float`;
   (95) `inter_hsv_v = f(d(to_hsv_v) * 0.67 + d(from_hsv_v) * 0.33)`;
   (96) `hs_dist = f(fmin(d(inter_hsv_v), d(hs_dist)))`.
   Equal luminance takes the first branch.
5. (98) `hs_flush = hs_dist * 230.0f`.
6. (100, `calc_triangle_3rd_edge(hs_flush, lumi_flush, 120.f)`, line 71)
   `flush_volume = f(sqrt(d(a * a + b * b) - d(b * (a * 2.0f)) * C))` with
   `a = hs_flush`, `b = lumi_flush`; the sums and products before each `d()` are
   `float`. `C` is `cos(to_radians(120))` folded at compile time to
   `-5.0000005047356477216879966363194398581981658935546875e-1` (`double`), so
   the shipped code makes no `cos` call there.
7. (101) `flush_volume = f(fmax(d(flush_volume), 60.0))`.
8. (104) `flush_volume = flush_volume + extra_flush_volume` (`+ 0.0f`).
9. (105) returns `(int) fmin(d((int) flush_volume), 800.0)`: truncated to `int`
   first, then capped at `m_max_flush_volume` (800).

## `RGB2HSV(r, g, b, *h, *s, *v)` (35-62)

1. (37) `Cmax = f(fmax(fmax(d(r), d(g)), d(b)))`; (38) `Cmin = f(fmin(fmin(d(r),
   d(g)), d(b)))`; (39) `delta = Cmax - Cmin` (`float`).
2. (41) if `d(fabsf(delta)) < 0.001`: (42) `*h = 0`.
   Else if (44) `r == Cmax`: (45) `*h = f(fmod(d((g - b) / delta), 6.0) * 60.0)`.
   Else if (47) `g == Cmax`: (48) `*h = ((b - r) / delta + 2.0f) * 60.0f`.
   Else: (51) `*h = ((r - g) / delta + 4.0f) * 60.0f`. The last two are
   all `float`; only the first goes through `double`.
3. (54) if `d(fabsf(Cmax)) < 0.001`: (55) `*s = 0`; else (58) `*s = delta / Cmax`.
4. (61) `*v = Cmax`.

## `main` (119-125)

`calc_flushing_volume.constprop(from = {0, 0, 0}, to = {225, 55, 180})`, then
`printf("volume = %d\n", ...)`, returns 0. *Inference*: nothing calls it
(`filament_change.surface.md`).

## Unused constants

`g_min_flush_volume_from_support` (420), `g_min_flush_multiplier` (0.0) and
`g_max_flush_multiplier` (3.0) appear in no function body; they exist only as
DWARF `const_value` entries. The 60 in step 7 is a literal, not one of them
(`notes/issues/filament_change.md`).

## What the shipped code calls

From `232t.optimized` of the calibrated relink, matching the fat code's
undefined symbols: `sincos` twice (one per hue angle), `pow` once, `fmin` five
times (two in `RGB2HSV`, three in `calc_flushing_volume`), `fmax` three times
(two in `RGB2HSV`, one in `calc_flushing_volume`), `fmod` once, `sqrtf` and
`sqrt` once each (`__builtin_sqrtf` and `sqrt`; *inference*: the hardware
square root with the libm call only on the error path, as GCC emits on ARM with
`-fmath-errno`). `fmin`, `fmax` and `fmod` are exact by IEEE 754 and C;
`pow` and `sincos` results depend on the libm implementation, so a bit-exact
port calls the target's own glibc functions.

## Rust port notes

`klipper/chelper/src/filament_change.rs` follows the source form wherever the shipped
code differs from it only by GCC's transformations: `sin` and `cos` called
separately (the shipped code merges them into one `sincos` call per angle), and
`cos(to_radians(120.f))` evaluated at run time through glibc (the shipped code
uses GCC's compile-time MPFR fold,
`-5.0000005047356477216879966363194398581981658935546875e-1`). The sweep below
shows both forms bit-identical, so no shipped-form fallback was needed. The
`230` of step 5 is written as `g_flush_volume_to_support`, the stock constant
with that value; *inference*: the bytecode shows only the folded value.

Differential (`tests/klipper/filament_change_diff.sh`, 2026-10-01): our `c_helper.so`
(first `filament_change=rust` with the other two objects as stock stand-ins, now
all three in Rust, both passing) against
stock, both driven on the stock interpreter through klippy's `chelper.get_ffi()`
with `rgb_t` cdata passed by value as `box_wrapper`'s `BoxAction.get_flush_len`
does (`BoxAction.__init__` allocates `scv`/`tcv` with `ffi_main.new('rgb_t *')`,
`box_wrapper.surface.md`). Cases: the 46656 ordered pairs of the
6^3 lattice (0, 51, ... 255 per channel), the 64 pairs of channel-extreme
corners, 1000 random colours each against itself and against its 12 one-step
neighbours in both directions, 1000000 seeded random pairs, every gray level
against every gray level (65536; all-equal channels take `RGB2HSV`'s zero-delta
branch, black its zero-`Cmax` one) and against the lattice in both directions
(110592), the exported `m_max_flush_volume` and `main`'s output. Result:
1235849 lines identical (2026-10-02; the 1059720 cases before the gray ones are
byte-identical to the 2026-10-01 run); `main` prints `volume = 427` in both. Two
mutants were each detected in the 2026-10-01 run: the `pow` exponent as double
`0.7` instead of `0.7f` (2 results differ) and `<` instead of `<=` for the
luminance branch (22 differ).

The sweep spans every input `box_wrapper` can pass: `BoxAction.convert_scv` and
`convert_tcv` store a colour's first three items into the `rgb_t` fields and
return `False` for anything that is not an int `0..255`
(`box_wrapper.decode.g1.md`, `convert_scv`), and their caller
`BoxAction.get_flush_len` makes the FFI call only when both return `True`
(`box_wrapper.decode.g2.md`, `get_flush_len` 3005-3008). Its caller,
`MultiColorMeterialBoxWrapper.get_flush_len`, builds both colours from the colour
string as `int(pair, 16)` of its two-character pairs after the first character
(`box_wrapper.decode.g5.md`, `get_flush_len` 4461-4470); whatever that yields,
the converters admit only ints `0..255`. So `get_flushing_volume` only ever sees
three channels `0..255` per colour.

## Needs live confirmation

Nothing: the result is a pure function of the two colours.
