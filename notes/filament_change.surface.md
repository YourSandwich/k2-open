# filament_change: surface

You need this page when you replace the object that computes the flush: its functions and their types. In plain words it is
on [Flush volume](../docs/flush_volume.md).

Stock `1.1.7.0`: closed `chelper/filament_change.o` and its copy inside `chelper/c_helper.so`.
Build facts are in `msgblock_485.surface.md`. Claims marked *inference* are not established.

## API

| Symbol | `filament_change.h` | cdef | `c_helper.so` | DWARF (line) |
|--------|---------------------|------|---------------|--------------|
| `get_flushing_volume` | yes | yes | `T 0x37d8` | `int (const rgb_t source, const rgb_t target)` (114) |
| `main` | no | no | `T 0x2460` | `int main()`, locals `rgb_t from` (121), `rgb_t to` (122), `int volume` (123) (119) |
| `m_max_flush_volume` | no | no | `R 0x9b98` | `const float`, external (15) |

`rgb_t` (DWARF line 9, same as the header and the cdef): anonymous struct of
`uint8_t r` @0, `g` @1, `b` @2, size 3, passed by value.

Caller: `box_wrapper` `BoxAction.get_flush_len` (cffi; `BoxAction.__init__`
references the type string `'rgb_t *'`), per `serial_485_wrapper.surface.md`. A
`command grep -ral` sweep of the whole stock rootfs finds no other file naming
`get_flushing_volume`, and none naming `m_max_flush_volume` besides
`c_helper.so` and the `.o`.

## Constants

| Name | Type | Value | Evidence |
|------|------|-------|----------|
| `g_min_flush_volume_from_support` | `const int` | 420 | DWARF `const_value` (line 9) |
| `g_flush_volume_to_support` | `const int` | 230 | DWARF `const_value` (line 10) |
| `g_min_flush_multiplier` | `const float` | 0.0 | DWARF `const_value` bytes `00 00 00 00` (line 11) |
| `g_max_flush_multiplier` | `const float` | 3.0 | DWARF `const_value` bytes `00 00 40 40` (line 12) |
| `m_max_flush_volume` | `const float` | 800.0 | `.rodata` `00 00 48 44` in the `.o` and at `c_helper.so` `0x9b98` (line 15) |

Only `m_max_flush_volume` exists as data; the `g_*` constants are folded into
the code.

## Static functions (DWARF, in source order; all `float` unless noted)

| Line | Function | Parameters | Locals |
|------|----------|------------|--------|
| 17 | `to_radians` | `degree` | |
| 22 | `DeltaHS_BBS` | `h1 s1 v1 h2 s2 v2` | `h1_rad h2_rad dx dy dxy` |
| 35 | `RGB2HSV` (void) | `r g b`, `float *h *s *v` | `Cmax Cmin delta` |
| 64 | `get_luminance` | `r g b` | |
| 69 | `calc_triangle_3rd_edge` | `edge_a edge_b degree_ab` | |
| 74 | `calc_flushing_volume` (int) | `const rgb_t from, const rgb_t to, float extra_flush_volume` | `from_hsv_{h,s,v} to_hsv_{h,s,v} hs_dist from_lumi to_lumi lumi_flush inter_hsv_v hs_flush flush_volume` |

In the fat code only `calc_flushing_volume.constprop.0` (820 bytes),
`get_flushing_volume` and `main` remain; the rest is inlined.
`get_flushing_volume` is a tail branch into `calc_flushing_volume.constprop.0`,
so `extra_flush_volume` is a compile-time constant (value: in the decode).

## `main`

The fat code passes `rgb_t {0, 0, 0}` as the first and `{0xe1, 0x37, 0xb4}` as
the second argument to `calc_flushing_volume.constprop.0`, then calls
`printf("volume = %d\n", result)` and returns 0. The `c_helper.so` copy at
`0x2460` builds the same two values and calls `0x3218`. *Inference*: a leftover
self-test; nothing in the stock tree calls it.

## Calls

`calc_flushing_volume.constprop.0`: `fmax fmin fmod pow sincos sqrt sqrtf`
(libm); `main`: `printf`. No calls into the open chelper sources. In
`c_helper.so` the libm references are unversioned (`msgblock_485.surface.md`).

## Lead (not evidence)

The function names, the locals and `g_flush_volume_to_support = 230` match
BambuStudio `src/libslic3r/FlushVolCalc.cpp` on `master` (fetched 2026-10-01),
including `calc_triangle_3rd_edge(hs_flush, lumi_flush, 120.f)`. There
`g_min_flush_volume_from_support` is 700, not 420. Its licence was not checked
here.
