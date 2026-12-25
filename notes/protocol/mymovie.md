# Motion core (`mymovie`)

You need this page when you write a planner of your own, or an add-on that has to work with this one. Begin with [Move
planner](../../docs/move_planner.md).

How the stock K2 Plus host (firmware `1.1.8.0`) builds moves, plans their velocities and splits them over the bed mesh: the closed
`klippy/mymodule/mymovie.cpython-39.so`, a Cython wrapper over C++ that replaces upstream Klipper's Python `Move` and `MoveQueue` and
parts of `bed_mesh`. Read this before writing a mod or a planner that has to work with stock's `toolhead.py`, `bed_mesh.py` or `chelper`.

Everything here is confirmed off-hardware, on the stock interpreter in the stock rootfs. "decode" refers to `notes/mymovie.decode.md`.
`R <scenario>` is a scenario in `tests/recorded/mymovie.drive.txt`, recorded by `tests/klipper/mymovie_drive.sh`.

The file is byte-identical in `1.1.7.0` and `1.1.8.0`, so what was recorded on either holds for both.

## Shared buffers

Callers hand the module raw addresses (`ndarray.ctypes.data`) of numpy arrays. The module keeps
them and reads and writes the slots below on later calls. Nothing checks length, type or
lifetime: the caller must keep each array alive, and a wrong address is read anyway.

**Toolhead buffer**, 14 `float64`, registered with `Py_set_cur_move_addr`
(`toolhead.py:96-107`):

| Slot | Content | Read | Written |
|------|---------|------|---------|
| `[0]` | max_accel | as the new move's `accel` | - |
| `[1]` | max_velocity | caps the speed of XYZ moves | - |
| `[2]` | junction_deviation | copied into each move | - |
| `[3]` | max_accel_to_decel | `smooth_delta_v2` | - |
| `[4:8]` | start position | move start | by `PyMove()`: `[4:8] = [8:12]` on status 0, `[7] = [11]` on status 1 |
| `[8:12]` | target position | move end | by `split_for_loop` (mesh segment end) |
| `[12]` | speed | move speed | by `split_for_loop` |
| `[13]` | status | - | by every `PyMove()` (below) |

`toolhead.move` writes `[4:13]` before each `PyMove()`; `toolhead.simple_move` writes nothing, so
bed_mesh's segments chain through the module's own updates of `[4:8]` and `[8:13]`.

**Extruder buffer**, 7 `float64`, registered with `Py_set_extruder_info`
(`kinematics/extruder.py:184-186`, `:253-259`): `[0]` the heater buffer's address stored as a
float, `[1]` max_e_velocity, `[2]` max_e_accel, `[3]` max_extrude_ratio, `[4]` nozzle_diameter,
`[5]` max_e_dist, `[6]` instant_corner_v. With no extruder buffer registered, moves get no
extruder checks and no junction speeds at all (below).

**Heater buffer**, one `np.int` (32-bit on armhf), reached only through the extruder buffer's
`[0]` (`extras/heaters.py:20-22`): `[0]` can_extrude, read as a 32-bit int; 0 means cold.

**bed_mesh move buffer**, 13 `float64` (`extras/bed_mesh.py:91-93`): `[0:4]` start, `[4:8]`
target, `[8]` fade factor, `[9]` fade_start, `[10]` fade_end, `[11]` fade_dist, `[12]` speed.
`split_for_loop` writes the next segment end (Z offset added) to `[0:4]` and its status to `[4]`.

**ZMesh buffer**, 13 `float64` (`extras/bed_mesh.py:824-889`): `[0]` an id (not read), `[1]`
enabled, `[2:4]` mesh offsets, `[4]` matrix present, `[5:8]` x min, count, spacing, `[8:11]`
y min, count, spacing, `[11]` z temperature compensation, `[12]` the address of the matrix: a
flat `float64` array, row-major `[y][x]`, `x count` wide.

`clocksync.py` also keeps a 4-slot buffer (`[0]` mcu_freq, `[1:4]` sample_time, clock, freq,
`:15-17`) that fits `Py_estimated_print_time`, but no stock code passes it.

## The move struct

`PyMove()` allocates a 264-byte C struct and keeps it for the object's lifetime. Its layout is
the one Klipper's `klippy/chelper/trapq.c` declares as `move_data_t_in_trapq`, because trapq reads it directly:
`toolhead._process_moves` passes `Py_get_moveq_only_data_buffer()` (the first queued move's
address) and a count to `trapq_append_from_moveq`, which follows `next` from move to move.

| Offset | Field | Offset | Field |
|--------|-------|--------|-------|
| `0x00` | `start_pos[4]` | `0x88` | `axes_d[4]` |
| `0x20` | `end_pos[4]` | `0xa8` | `move_d` |
| `0x40` | `start_v` | `0xb0` | `axes_r[4]` |
| `0x48` | `cruise_v` | `0xd0` | `min_move_t` |
| `0x50` | `end_v` | `0xd8` | `max_start_v2` |
| `0x58` | `accel_t` | `0xe0` | `max_cruise_v2` |
| `0x60` | `cruise_t` | `0xe8` | `delta_v2` |
| `0x68` | `decel_t` | `0xf0` | `max_smoothed_v2` |
| `0x70` | `accel` | `0xf8` | `smooth_delta_v2` |
| `0x78` | `junction_deviation` | `0x100` | `next` |
| `0x80` | `is_kinematic_move`, 1 byte, then 7 zero bytes | | |

trapq reads `is_kinematic_move` as a 4-byte int; the zero padding makes that work (`R
queue/layout`, every field read raw and compared with its getset). All 20 fields are also
Python getsets on `PyMove`, readable and writable.

## Building a move

`PyMove()` takes no arguments. It reads the toolhead buffer, fills the struct like upstream's
`Move.__init__`, runs the kinematic and extruder checks, writes a status to `[13]`, and on
success appends the move to the module's own queue (decode, `Move::Move()`):

| `[13]` | Meaning | Queued | What stock `toolhead.py` does (`:524-565`) |
|--------|---------|--------|------------------------------|
| `0` | move with XYZ | yes | `commanded_pos = newpos`, `add_move` |
| `1` | extrude only (XYZ below 1e-9) | yes | `commanded_pos[3] = newpos[3]`, `add_move` |
| `-1` | zero-length move | no | return |
| `-2` | outside the limits of an unhomed axis | no | raise `Must home axis first` |
| `-3` | outside the limits | no | report `Move out of range` (no raise) |
| `-4` | heater too cold, any extrusion | no | warn, may `PAUSE` |
| `-5` | extrude-only distance over `max_e_dist` | no | raise `Extrude only move too long` |
| `-6` | over-extrusion | no | raise a template with its `%.3f` unfilled |

What differs from upstream (decode, the check sections):
- Z moves are slowed by Creality's rule: pure Z moves under 0.5 mm get at most 200 mm/s²;
  XYZ moves under 2 mm get `z_ratio` reduced by `0.25 + move_d²/8` (never below 1). Upstream
  scales by `z_ratio` alone.
- The extruder checks run when `|axes_r[3]| >= 1e-18` (upstream: `axes_d[3] != 0`), so a
  vanishing extrusion over a long move skips the cold-extrusion test (`R pymove/extruder`).
- An axis counts as moving for the limit check when `|axes_d| >= 1e-18`; an axis that does not
  move is never checked, even if it already sits outside its limits (`R pymove/statuses`, m28).
- `-5` and `-6` print `Extruder distance is too long` and `Overextrude` on stdout; the caller
  gets only the code.
- Nothing raises: speed 0 gives `min_move_t = inf`, a negative speed passes, and NaN targets
  are queued and spread NaN into the plan (`R pymove/statuses`).

## Lookahead

Each queued move's junction speed with the previous one is computed when it is appended, from
the angle between them, both moves' junction deviation and acceleration, and the extruder's
`instant_corner_v` (decode, Junctions). Without an extruder buffer no junction is computed, so
every move starts and ends at standstill (`R queue/no_extruder`).

`Py_move_queue_flush_cal(count, lazy)` runs upstream's smoothed lookahead over the first `count`
queued moves, last to first, and sets each planned move's velocities and times
(`start_v cruise_v end_v accel_t cruise_t decel_t`). It returns how many leading moves are
final: with `lazy` 0, all of them; with `lazy` 1, the moves before the second velocity peak
counted from the end of the queue (upstream's rule), or 0 when there are fewer than two. The caller then hands that many moves to trapq
and removes them with `Py_move_queue_del(count)`. `toolhead.MoveQueue` keeps a Python list of
the same moves and must stay in step: the module never checks `count` against its own queue.

Delayed moves that the lookahead never resolves keep 24 bytes each allocated: about 32 bytes of
heap per such move on long runs of collinear short segments (decode, Leak).

## Bed mesh splitting

`Py_get_z_factor(addr, z)` reads the fade slots: 1.0 below `fade_start`, 0.0 from `fade_end`,
linear in between; NaN gives 1.0.

`Py_zmesh_calc_c(x, y, zmesh)` returns the mesh height at `(x, y)`: bilinear in the matrix
cell, coordinates clamped to the mesh, plus `[11]` (the temperature term, added even when the
mesh is disabled). It returns 0.0 for a zero address. NaN coordinates clamp to the first cell.

`PyMoveSplitter(split_delta_z, move_check_distance)` cuts one G-code move into segments wherever
the mesh height changes by `split_delta_z` or more, checking every `move_check_distance`:

1. `initialize(zmesh_address, fade_offset)` once per mesh;
2. per G-code move, fill the move buffer `[0:9]` and `[12]`, then `build_move(addr)`;
3. call `split_for_loop(addr)` until `[4]` reads 7: on 0, `[0:4]` (and the toolhead buffer's
   `[8:13]`) hold the next segment, which stock sends with `toolhead.simple_move`; -1 means a
   negative check distance. Nothing ever writes -2, though bed_mesh tests for it.

Any non-zero difference in an axis counts as motion when splitting (`R mesh/isclose`).
Construction and `initialize` print `MoveSplitter::MoveSplitter` and `MoveSplitter::initialize`
on stdout.

## Clock helpers

- `Py_get_monotonic()` reads `CLOCK_MONOTONIC_RAW`: `tv_sec + tv_nsec * 1e-9`. It is klippy's
  `reactor.monotonic` (`reactor.py:107`).
- `Py_fast_convert_to_int(x)` truncates a double to an integer through libgcc's
  `__aeabi_d2lz`, which wraps instead of saturating outside ±2^63: `inf` gives -1, NaN 0
  (`R convert/doubles`). `clocksync.py` uses it for every clock conversion.
- `Py_estimated_print_time(addr, eventtime)` is `clocksync.estimated_print_time` over the
  4-slot buffer, with the same wrap; stock never calls it.

## Numeric facts for reimplementations

A reimplementation that has to give bit-identical moves must reproduce these (decode, Fidelity
census):
- Squares are `pow(x, 2)` through glibc's libm, which differs from `x*x` in about 0.09% of
  inputs. Compilers fold a literal `pow(x, 2.0)` into `x*x` (gcc-8 and rustc both do), so the
  exponent must not be a compile-time constant.
- Divisions, `sqrt`, `fmin`, `fmax` and `floor` follow IEEE and glibc: division by zero gives
  inf or NaN, `sqrt` of a negative NaN, and `fmin`/`fmax` return the non-NaN operand.
- Double-to-int conversions are ARM `vcvt` (truncate, saturate, NaN to 0) in the mesh code and
  `__aeabi_d2lz` (wrap) for 64-bit results.
- The operation order of every formula is in decode; multiplications by 0.5 and sums like
  `move_d + move_d` matter for the last bit.

## Python surface

Signatures are in `notes/mymovie.surface.md`. Behaviour to know (decode, Cython
layer):
- Address and count parameters accept floats and truncate them; negative addresses raise
  `OverflowError: can't convert negative value to size_t`.
- The four list getsets (`start_pos end_pos axes_d axes_r`) return a fresh list and require
  exactly 4 items on assignment (`ValueError: The value must be a 4-element list`).
- Methods return `None`; `PyMove.move_error` takes one `bytes` argument and does nothing.

These inputs end the process instead of raising (decode, Paths that end the process): `PyMove()`
before `Py_set_cur_move_addr` (exit 255); `None` passed as a `PyMove` to
`Py_move_queue_add` or `calc_junction`; `Py_get_moveq_only_data_buffer()` before the first
queued move; `build_move` without a mesh; an extruder buffer whose `[0]` is 0.0 (all SIGSEGV).

## What stock does not use

No stock code calls the kinematics' or the extruder's `check_move`, `extruder.calc_junction`,
`extruder.move`, `PyMove.limit_speed`, `move_error`, `calc_junction`, `set_junction`,
`Py_move_queue_add`, `Py_estimated_print_time`, `build_move_and_split` or `split` (decode,
Reachability). The Python move checks in `kinematics/` are dead code; the module's C++ checks
are the ones that limit moves.
