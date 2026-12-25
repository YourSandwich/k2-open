# mymovie: behaviour

You need this page when you check or change a formula of the move planner. In plain words it is on [Move
planner](../docs/move_planner.md).

Stock `1.1.7.0`, `mymodule/mymovie.cpython-39.so`: a Cython wrapper over C++ that builds moves, runs the lookahead, splits moves
over the bed mesh and converts clocks. The surface is `mymovie.surface.md`. Claims marked *inference* are not established.
Everything here commands or shapes motion, so the whole module stays on the list of what only a printer can show (last section).

Notation:
- `A 0x...` is an address in `arm-none-eabi-objdump -d` of the blob, the authority for operation order.
- `D` is the Ghidra decompile, used for structure only (it misreads VFP arguments).
- `R <scenario>` is a scenario in `mymovie.drive.txt`.
- "the model" is the pure-Python reimplementation used for step 5 (below), which reproduces stock bit for bit.
- `buf[i]` is the toolhead buffer, `info[i]` the extruder buffer, `mesh[i]` the ZMesh buffer,
  `ma[i]` bed_mesh's `move_array`.

## Evidence and method

- **Static.** Ghidra headless (`DecompileAll.java`, and `CythonDecompile.java` with prefix
  `mymovie`) and `arm-none-eabi-objdump -d`. The dumps stay in
  `~/.cache/k2-open/work/mymovie/` (`all.c`, `decomp/`, `mymovie.dis`). The blob
  is stripped, but the C++ functions are exported with mangled names; the unnamed helpers are
  identified below by address. Every float formula here was read from the disassembly, operand
  by operand.
- **Runtime.** `tests/klipper/mymovie_drive.sh` runs `tests/klipper/mymovie_drive.py` on the stock
  interpreter in the stock rootfs, one child interpreter per scenario. The C++ state is
  process-global, and some paths end the process. The record is
  `tests/recorded/mymovie.drive.txt`: 27 scenarios, 2525 lines, doubles as `float.hex()`, NaN
  with its bits, addresses replaced by names. Two runs were byte-identical. The driver makes C
  stdio unbuffered, so C output sits at the call that printed it. In klippy C stdout is
  buffered (*inference*), so the same text appears there, but later.
- **Model check.** The Python model of `Move::Move`, both checks, `limit_speed`, both junction
  functions, `set_junction` and `move_queue_flush_cal` reproduces stock exactly on 701 records:
  every queued struct's 256 bytes, every status, the toolhead buffer after every move, and
  every flush count. The records cover edge cases, a print path and collinear lines. So the
  formulas below are complete for those functions, not only plausible.
  Command: `tests/harness/run.sh ~/.cache/k2-open/work/mymovie/proto_compare.py
  /cache/work/mymovie/proto_move.py 20`. The prototype is not in this repository.
- **Source leads.** No public tree has the source. In `CrealityOfficial/K2_Series_Klipper`
  (GPL-3.0 per GitHub), branch `main` at `bc0a52078ace1e4d82995e396b38457b9f441024`,
  `klippy/mymodule/` holds only `mymovie.cpython-39.so` (blob
  `a91e32264d3d851543859a12d2ed7fd45f52f3d5`). It was added by
  `2a6fb6d0d4c7985203d96a34beda3361c81df6b8` ("add *.so", 2025-09-28); the earlier commits
  `aca3ac5e`, `add383b2` and `904ff0bf` have no `mymodule`. These have no hit either:
  `Hi_Klipper` (`646b6aaaa4dc1fe9c4f773f1a425ea4666e5ed9b`), `K1_Series_Klipper`
  (`e09f36e6ada60e5467b0bef731a96263b5d8095b`), six more Creality repos,
  `CrealityTech/klipper`, and the copies `j-devops/k2-unleashed`
  (`d3be14c50b9156b84d08403e0ed82112f2b8f278`, the same `.so`) and
  `Guilouz/Creality-K2Plus-Extracted-Firmwares` (the `.so` only). Gitee was not searched
  properly: the anonymous API answered empty. Nothing from the search is committed.
- **Structure leads, not evidence.** The C++ follows upstream klipper's `toolhead.py`
  (`Move`, `MoveQueue.flush` with smoothed velocities), its kinematics' `check_move` and
  `_check_endstops`, the extruder's `check_move` and `calc_junction`, and `bed_mesh.py`'s
  `MoveSplitter` and `ZMesh.calc_z`. Stock's own Python keeps dead copies: the commented-out
  calls in `toolhead.py` (`:70-77`, `:494-497`, `:568-571`) and the unreachable body of
  `ZMesh.calc_z` after its `return` (`extras/bed_mesh.py:967-978`). Each comparison with
  upstream below is against tag `v0.10.0` (`toolhead.py`, `kinematics/corexy.py`,
  `kinematics/extruder.py`, `extras/bed_mesh.py`, not in this repository); the
  stock side was read from the binary.

## Build

- **C++ in a Cython extension.** It `NEEDED`s `libstdc++.so.6` (`GLIBCXX_3.4`), `libm`,
  `libgcc_s`, `librt`, `libpthread` and `libpython3.9.so.1.0`; `BIND_NOW`. It uses
  `std::vector<Move*>`, `std::vector<delayed_move_t*>`, and `std::pow<double,int>` built out of
  line (`A 0x1de50`, a tail call to `pow@plt` with the exponent converted to double). Compiler
  `.comment`: `GCC: (OpenWrt/CodeSourcery GCC 8.3.0 2021.08) 8.3.0`. Attributes:
  `Tag_CPU_name 7VE`, VFPv3, NEONv1, VFP-register arguments. Rodata names
  `klippy/mymodule/move.pyx` (the traceback file) and `klippy/mymodule/move.cpp`.
- **`move.cpp` is Cython's generated C++.** It is `__pyx_cfilenm`, referenced once, by
  `__Pyx_CreateCodeObjectForTraceback` (`A 0xb308`). That function formats it into the frame
  name (`"%s (%s:%d)"`) only when a C line number is passed, that is, only with
  `cython_runtime.cline_in_traceback` enabled, which is off by default. So stock compiled
  `move.pyx` as C++ from the directory holding `klippy/`, and the name is invisible in normal
  tracebacks. A harness fact, not a deviation: our build's generated file has its own name.
  Where the hand-written C++ classes live (a header or a second source) is not established.
- **Symbol versions.** The only `GLIBC_2.29` import is `pow`: the rootfs libm-2.29 holds
  `pow@@GLIBC_2.29` (the current implementation) beside `pow@GLIBC_2.4` (a compat wrapper with
  SVID/errno handling), and stock binds the former. Symbol versions are chosen at link time,
  from the default version of the library linked against, not from headers; so a build with
  2.28 headers binds `pow@GLIBC_2.29` when it links the rootfs's own libm, with no source
  change (`klipper/toolchain/cython_build.sh`, `.pyx` branch). The C++ runtime imports are few:
  `operator new`/`delete` (sized delete `CXXABI_1.3.9`), `__gxx_personality_v0`,
  `__cxa_end_cleanup`, `__aeabi_atexit`, `__throw_bad_alloc`, `__throw_length_error`. No
  exception typeinfo is imported, so stock's Cython code declares no `except +` call.
- **Cython version.** There is no `_cython_X_Y_Z` string: the module defines no CyFunction or
  other shared type, so its functions are plain builtins. That fits 0.29's default
  `binding=False`. *Inference*: 0.29.21, as the seven extras.
- **Language level.** The string table has 123 entries: 113 `str` (87 interned), 6 `bytes`,
  and 4 `unicode` (`','`, `'c'`, `'fortran'`, `'(%s)'`, Cython's own `View.MemoryView`
  strings). That rules out level 3. Level 2 against `3str` is not settled here; *inference*:
  2, as the extras (`cython_build.md`).
- **Directives.** All arithmetic is C++, so `cdivision` and the others have no Cython
  arithmetic to act on. The list getsets' setters write through a typed memoryview and check
  the index against the shape (`A 0x1b960`).

## Module state

| Global | Address | Written by |
|--------|---------|------------|
| toolhead buffer pointer | `0x349dc` | `Py_set_cur_move_addr` (`li_set_cur_move_addr`, returns 0) |
| extruder buffer pointer | `0x349d8` | `Py_set_extruder_info` |
| limits `x_min x_max y_min y_max z_min z_max` | `0x345f8-0x34620` | `Py_set_corexykin_info` |
| `max_z_velocity`, `max_z_accel` | `0x34628`, `0x34630` | same |
| move queue `std::vector<Move*>` | static | `Move::Move`, `Py_move_queue_add`, `Py_move_queue_del` |

- `Py_set_extruder_info(addr)` stores `addr`. When it is non-zero it prints `set_extruder_info
  addr %d  p_heater_info %f,max_e_velocity %f,max_e_accel %f,max_extrude_ratio
  %f,nozzle_diameter %f,max_e_dist %f,instant_corner_v %f\n` with the 7 doubles at `addr`, then
  returns 0 (`A 0x1cf1c`). A float argument is truncated (`0.5` gives 0, `R
  setters/arguments`), and the printf reads whatever non-zero address it gets: `2.5`, read as
  address 2, killed a development run with SIGBUS.
- `Py_set_corexykin_info(8 doubles)` stores them, prints
  `!!!!!!!!!!!!!!!!!!!!set max_z_velocity %f,max_z_accel %f\n` and returns 0 (`A 0x1cfa0`,
  `R setters/arguments`).
- Stock calls them at `toolhead.py:107`, `:178-179`, `:596-597` and
  `kinematics/corexy.py:38-41`, plus 9 more sites in `corexy.py` and 10 in `cartesian.py`.
  Unhomed limits are `(1.0, -1.0)` (`corexy.py:34`).

## The Move struct

264 bytes, zeroed by `memset` in `Move::Move`. The layout matches `chelper/trapq.c:30-53`
(`move_data_t_in_trapq`), which is the contract: `trapq_append_from_moveq` walks it.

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
| `0x78` | `junction_deviation` | `0x100` | `next` (`Move*`) |
| `0x80` | `is_kinematic_move` (1 byte) | | |

- `R queue/layout` reads every field raw at these offsets: each equals its getset. Byte `0x80`
  is `01` or `00`, followed by seven zero bytes. `next` links `queue[i]` to `queue[i+1]`, and
  the last move's `next` is NULL.
- `trapq.c` declares `is_kinematic_move` as `int` (`typedef int bool`, `trapq.c:16`), so it
  reads bytes `0x80-0x83`. That works only because `memset` zeroed `0x81-0x83`.

## `PyMove()`

- **Construction** (`A 0xec3c`): `operator new(0x108)`, then `Move::Move()`, stored in the
  object. Arguments are ignored: `PyMove(1)` and `PyMove(x=1)` construct (`R pymove/methods`).
- **Deallocation**: `operator delete(c_move, 0x108)` (`A 0xe8cc`). The PyMove owns its Move,
  while the queue holds raw pointers. A PyMove freed while its Move is still queued leaves a
  dangling pointer. `toolhead.py` keeps every queued PyMove in `MoveQueue.queue` until
  `Py_move_queue_del`.
- **No pickling.** `__reduce_cython__` and `__setstate_cython__` are not attributes at
  runtime (Cython moved them into `__reduce__`). `__reduce__()` and `__reduce_ex__(2)` raise
  `TypeError: no default __reduce__ due to non-trivial __cinit__`. New attributes raise
  `AttributeError` (`R pymove/methods`, `R pymove/getsets`).

### `Move::Move()` (`A 0x1d7cc-0x1da7c`)

1. `buf = li_get_cur_move_addr()`. If it is NULL: `puts("Move::Move() failed to get data from
   python")`, then `exit(-1)`, so the process exits with status 255 (`R pymove/no_buffer`,
   `R pymove/zero_buffer`).
2. `memset(this, 0, 0x108)`; `start_pos = buf[4:8]`, `end_pos = buf[8:12]`,
   `accel = buf[0]`, `junction_deviation = buf[2]`; `buf[13] = 0.0`; `speed = buf[12]`;
   `is_kinematic_move = 1`.
3. `axes_d[i] = end_pos[i] - start_pos[i]`;
   `move_d = sqrt((pow(dx, 2) + pow(dy, 2)) + pow(dz, 2))`.
4. If `move_d < 1e-9` (NaN takes the other branch), extrude only:
   - `end_pos[0:3] = buf[4:7]`, `end_pos[3] = buf[11]`;
   - `e = |axes_d[3]|`, and `inv = 1.0 / e` unless `e < 1e-18`, then `inv = 0.0`;
   - `accel = 99999999.9`, `axes_d[0:3] = 0`, `move_d = e`, `velocity = speed` (not clamped),
     `is_kinematic_move = 0`, `buf[13] = 1.0`.

   Otherwise: `velocity = fmin(speed, buf[1])`, `inv = 1.0 / move_d`.
5. If `move_d == 0.0`: `buf[13] = -1.0`, return. The move is not queued.
6. Fill in the derived fields:
   - `axes_r[i] = axes_d[i] * inv`;
   - `min_move_t = move_d / velocity`;
   - `max_start_v2 = 0`, `max_cruise_v2 = pow(velocity, 2)`;
   - `delta_v2 = accel * (move_d + move_d)`;
   - `max_smoothed_v2 = 0`, `smooth_delta_v2 = buf[3] * (move_d + move_d)`.
7. Run the kinematic check, then the extruder check (below). The first negative result goes
   to `buf[13]` as a double, and the function returns without queueing.
8. If `buf[13] == 0`: `buf[4:8] = buf[8:12]`. If `buf[13] == 1`: `buf[7] = buf[11]`. Then
   `move_queue_add(this)`.

Step 8 is why bed_mesh's split loop works: `toolhead.simple_move` (`:443-498`) never rewrites
`buf[4:8]`, and the C++ has already advanced it.

| `buf[13]` | Meaning | Queued | Example |
|-----------|---------|--------|---------|
| `0` | move with XYZ | yes | `R pymove/statuses` m1 |
| `1` | extrude only, or XYZ below 1e-9 with E | yes | m8-m10, m13 |
| `-1` | zero move | no | m11, m12 |
| `-2` | outside limits on an unhomed axis | no | `R pymove/unhomed` m1-m3 |
| `-3` | outside limits | no | m14-m16, m26 (x = inf) |
| `-4` | heater cannot extrude | no | `R pymove/extruder` m1-m3, m15 |
| `-5` | extrude-only distance over `info[5]`, prints `Extruder distance is too long` | no | m6, m12 |
| `-6` | over-extrusion, prints `Overextrude` | no | m9 |

- Speed 0 gives `min_move_t = inf`, `max_cruise_v2 = 0` (m19). A negative speed passes
  through: -50 gives `min_move_t = -0.2` and `max_cruise_v2 = 2500` (m21). Speeds of inf and
  NaN become `buf[1]` through `fmin` (m22, m23).
- NaN targets are queued with status 0 and spread NaN through the lookahead (m24 for x, m25
  for z, m27 for e).
- A pure Y move that starts beyond the X limit passes, because the endstop check skips axes
  that do not move (m28).

### Kinematic check (`FUN_0001d08c`, `A 0x1d08c`)

1. If `!is_kinematic_move`, return 0.
2. If `end_pos[0]` or `end_pos[1]` lies outside its limits (NaN counts as inside), run the
   endstop check and return its error, if any.
3. If `axes_d[2] == 0.0`, return 0 (NaN goes on).
4. Run the endstop check, then compute `z_ratio = move_d / |axes_d[2]|` and
   `accel = max_z_accel`:
   - **`z_ratio <= 1` or NaN (a pure Z move).** If `move_d < 0.5`:
     `accel = fmin(z_ratio * max_z_accel, 200.0)`. Otherwise `accel` stays `max_z_accel`.
   - **`z_ratio > 1`.** If `move_d < 2.0`: `h = move_d * 0.5`, then
     `z_ratio = fmax(1.0, (0.25 + (h * 0.5) * h) * z_ratio)`. Then
     `accel = max_z_accel * z_ratio`.
5. `limit_speed(z_ratio * max_z_velocity, accel)`; return 0.

Upstream calls `limit_speed(max_z_velocity * z_ratio, max_z_accel * z_ratio)`
unconditionally (`kinematics/corexy.py:88-90`). The 200 mm/s² cap on short Z moves and the
`0.25 + move_d²/8` factor on short XYZ moves are Creality's: `R pymove/statuses` m4 gets
accel 200, m2 gets `0x1.23ee6f0f87e43p+11`.

### Endstop check (`FUN_0001ce20`, `A 0x1ce20`)

For axes 0-2, skip any axis with `|axes_d[i]| < 1e-18` (a NaN axis is checked). The check
fails if `end_pos[i] < min` or `end_pos[i] > max`; a NaN end position passes. On failure it
returns -2 if `min > max` (the unhomed `(1, -1)`), otherwise -3. Upstream skips an axis only
on an exact `0.0`.

### Extruder check (`FUN_0001d1ec`, `A 0x1d1ec`)

1. `ar = axes_r[3]`. If `|ar| < 1e-18` (NaN goes on), or no extruder buffer is registered,
   return 0.
2. Read the heater flag: `*(int *)(unsigned)info[0]`, converted with `vcvt.u32` (truncates,
   saturates, NaN gives 0). If it is 0, return -4. With `info[0] = 0.0` this reads address 0:
   SIGSEGV (`R pymove/heater_address_zero`).
3. If the move has XY (`axes_d[0] != 0` or `axes_d[1] != 0`, NaN counts) and `ar` is not
   negative (NaN counts as not negative), check the cross-section:
   - if `info[3] >= ar` (or unordered), return 0;
   - if `axes_d[3] <= info[3] * info[4]`, return 0;
   - otherwise `puts("Overextrude")`, return -6.
4. Otherwise (extrude only, or a retract during XY):
   - if `|axes_d[3]| > info[5]`, `puts("Extruder distance is too long")`, return -5;
   - else `inv = 1.0 / |ar|`, `limit_speed(inv * info[1], inv * info[2])`, return 0.

Compared with upstream: the heater test sits behind `|axes_r[3]| >= 1e-18` instead of
`axes_d[3] != 0` (`toolhead.py:416-417`), and both messages are bare `puts` lines where
upstream raises with a text (`kinematics/extruder.py:120-137`).
In `R pymove/extruder`: a cold extrusion of 1e-17 over 200 mm passes (m14), 1e-15 returns -4
(m15), a retract of exactly `info[5]` passes (m7), and an over-ratio move with E within
`ratio * nozzle_diameter` passes (m10).

### `limit_speed(speed, accel)` (`A 0x1d024`)

```
speed2 = pow(speed, 2)
if max_cruise_v2 > speed2:
    min_move_t = move_d / speed
    max_cruise_v2 = speed2
accel = fmin(accel, new_accel)
delta_v2 = (move_d + move_d) * accel
smooth_delta_v2 = fmin(smooth_delta_v2, delta_v2)
```

As upstream, `delta_v2` uses the clamped `accel`. The factor 2 is computed as
`move_d + move_d`, the same value as upstream's `2.0 * move_d * accel` for finite values.
`R pymove/methods` covers NaN and zero speeds and accels, keyword calls and arity errors. The
Python method returns `None`.

### Junctions

- **Extruder junction** (`FUN_0001d490`, `A 0x1d490`, called with `(prev, move)`). If either
  move is not kinematic, or no extruder buffer is registered, return: no junction is
  computed, and `max_start_v2` stays 0. Without extruder info every move therefore starts and
  ends at 0 mm/s (`R queue/no_extruder`: all 63 flushed moves). Otherwise
  `diff = move.axes_r[3] - prev.axes_r[3]`, `v2 = move.max_cruise_v2` if `diff == 0`, else
  `pow(info[6] / |diff|, 2)`; then `calc_junction(move, prev, v2)`.
- **`Move::calc_junction(prev, extruder_v2)`** (`A 0x1d320`):
  ```
  return unless both moves are kinematic
  dot = (ar1*p.ar1 + ar0*p.ar0) + ar2*p.ar2
  if dot < -0.999999: return                 # NaN goes on
  cos = fmax(-dot, -0.999999)
  s = sqrt((1 - cos) * 0.5);  r_jd = s / (1 - s)
  tan = s / sqrt((cos + 1) * 0.5)
  max_start_v2 = fmin chain starting at 1e16 over:
      (r_jd * jd) * accel,  (r_jd * p.jd) * p.accel,
      ((move_d * 0.5) * tan) * accel,  ((p.move_d * 0.5) * tan) * p.accel,
      extruder_v2,  max_cruise_v2,  p.max_cruise_v2,  p.max_start_v2 + p.delta_v2
  max_smoothed_v2 = fmin(max_start_v2, p.max_smoothed_v2 + p.smooth_delta_v2)
  ```
  Upstream computes `R = toolhead.junction_deviation * s / (1 - s)` once, from the
  toolhead's current value (`toolhead.py:76-77`). Stock uses each move's own
  `junction_deviation` (`buf[2]` when the move was built) and multiplies in another order. A
  negative `extruder_v2` goes straight into `max_start_v2` (`R pymove/calc_junction`, last
  move: -1). Called with `None` as `prev`, the wrapper reads the word at offset 8 of
  `_Py_NoneStruct` as a `Move*` (`D PyMove.calc_junction`): SIGSEGV
  (`R pymove/calc_junction_none`).
- **`Move::set_junction(start_v2, cruise_v2, end_v2)`** (`A 0x1d514`):
  ```
  h = 0.5 / accel
  accel_d = (cruise_v2 - start_v2) * h;  decel_d = (cruise_v2 - end_v2) * h
  start_v = sqrt(start_v2);  cruise_v = sqrt(cruise_v2);  end_v = sqrt(end_v2)
  accel_t = accel_d / ((cruise_v + start_v) * 0.5)
  cruise_t = ((move_d - accel_d) - decel_d) / cruise_v
  decel_t = decel_d / ((end_v + cruise_v) * 0.5)
  ```
  IEEE results, no exceptions: `(0, 0, 0)` gives NaN, inf, NaN; a negative `start_v2` gives
  `start_v` NaN (`R pymove/methods`). A tiny negative `cruise_t` from rounding stays
  (`R queue/lookahead`, first flush, m2).
- **`Move::move_error(char*)`** is an empty function (`A 0x1d31c`). The Python method takes
  exactly one `bytes`/`bytearray` argument and returns `None`; `str`, `None` and `int` raise
  `TypeError: expected bytes, str found` (and the like), and no argument raises
  `TypeError: PyMove.move_error() takes exactly one argument (0 given)`.

## Move queue

- **`move_queue_add(Move*)`** (`A 0x1d73c`): NULL gives -1. If the queue is not empty,
  `back()->next = move`. Then `push_back`, and if there was a previous move, the extruder
  junction `(queue[size-2], move)`. Returns 0. `Move::Move` calls it itself. The Python
  `Py_move_queue_add` is never called by stock. It accepts a `PyMove` or `None`: `None` is
  read as a `Move*` from past `_Py_NoneStruct`, SIGSEGV (`R queue/add_none`). Adding a queued
  move again makes `move.next = move` and computes its junction with itself
  (`R queue/edges`).
- **`move_queue_del(n)`** (`A 0x1d6b8`): erases `queue[0:n]` when `0 < n <= size`, otherwise
  nothing; returns 0. It never frees a Move: the PyMoves own them.
- **`get_moveq_only_data_buffer()`** (`A 0x1d5a8`): returns `*begin()`, the address of
  `queue[0]`, with no empty check. On a queue that never held a move, `begin()` is NULL:
  SIGSEGV (`R queue/data_buffer_never_used`). After erasing everything it returns the stale
  former `queue[0]` (`R queue/edges`).
- **`move_queue_flush_cal(flush_count, lazy)`** (`A 0x1daa8`) is upstream's `MoveQueue.flush`
  lookahead, run over `queue[flush_count-1 .. 0]` with no bounds check against the queue size:
  ```
  update = lazy != 0;  delayed = vector<delayed_move_t*>
  peak = next_smoothed = next_end = 0
  for i = flush_count-1 down to 0:
      m = queue[i]
      reach_start = next_end + m.delta_v2;  start_v2 = fmin(m.max_start_v2, reach_start)
      reach_sm = m.smooth_delta_v2 + next_smoothed;  smoothed = fmin(m.max_smoothed_v2, reach_sm)
      if reach_sm <= smoothed (or unordered):
          delayed.push_back(calloc(1, 24) = {m, start_v2, next_end})   # failure: printf + exit(-1)
      else:
          if m.smooth_delta_v2 + smoothed > next_smoothed or delayed not empty:
              if update and |peak| >= 1e-18 (or NaN): flush_count = i; update = false
              peak = fmin(m.max_cruise_v2, (reach_sm + smoothed) * 0.5)
              if delayed not empty:
                  if not update and i < flush_count:
                      mc = peak
                      for each entry, newest first:
                          mc = fmin(mc, ms);  set_junction(entry.m, fmin(ms, mc), mc, fmin(me, mc))
                          operator delete(entry, 24)
                  delayed.clear()                  # entries not handled above are not freed
          if not update and i < flush_count:
              cruise = fmin((reach_start + start_v2) * 0.5, fmin(m.max_cruise_v2, peak))
              m.set_junction(fmin(start_v2, cruise), cruise, fmin(next_end, cruise))
      next_smoothed = smoothed;  next_end = start_v2
  return 0 if update or flush_count == 0 else flush_count     # vector destroyed, entries not freed
  ```
  Python deletes the flushed moves with `Py_move_queue_del(flush_count)` (`toolhead.py:52-62`).
- **Leak.** A delayed entry that is not propagated, whether cleared or left at the end, is
  never freed. Allocation is `calloc`, release `operator delete`: a mismatched pair, harmless
  with libstdc++ (*inference*).
  - The model counts them: on the print path (`R queue/lookahead` shape) no entry is ever
    delayed; on runs of 40 collinear 0.5 mm segments (slicer-split lines), 200 runs allocate
    531 and free 400, so 131 are never freed.
  - Stock's heap, measured with `mallinfo` in steady state over four such runs, grew 4320,
    4416, 4608 and 4784 bytes. 131 entries at 32 bytes per `calloc(1, 24)` chunk is 4192;
    the remaining 128-592 bytes drift and are Python's (*inference*).
- **trapq contract.** `toolhead._process_moves` (`:268-316`) passes
  `Py_get_moveq_only_data_buffer()` and `len(moves)` to `trapq_append_from_moveq`
  (`chelper/trapq.c:55-104`). That function follows `next` from `queue[0]` for that many moves
  and reads `is_kinematic_move`, `accel_t`, `cruise_t`, `decel_t`, `start_pos`, `axes_r`,
  `start_v`, `cruise_v`, `accel`, `axes_d[3]` and `end_pos[3]`. In `R queue/lookahead` and
  `R queue/no_extruder` every flushed move is read raw this way and matches its getsets.

## Bed mesh

Buffers as stock builds them: `ma` (13 doubles, `extras/bed_mesh.py:91-93`, `:147-149`,
`:258-269`) and `mesh` (13 doubles, `:824-889`). In `ma`, `[4]` is the status `split` writes
back. In `mesh`, `[12]` is the address of the flat `[y][x]` matrix
(`np.full(y_count * x_count)`, `:867-869`).

- **`Py_get_z_factor(addr, z)`** (`A 0x92e8`): reads `fade_start = ma[9]`,
  `fade_end = ma[10]`, `fade_dist = ma[11]`. It returns `0.0` if `fade_end <= z`; `1.0` if
  `fade_start > z` or `z` is NaN; else `(fade_end - z) / fade_dist`. That matches
  `BedMesh.get_z_factor`, which it replaces (`:209-215`). See `R mesh/z_factor`, which also
  covers fade disabled at `0x7FFFFFFF`.
- **`Py_zmesh_calc_c(x, y, zmesh)`** (`A 0x9328`): returns 0.0 if `zmesh == 0`, else
  `calc_z` (`FUN_000090f4`, `A 0x90f4`):
  1. NULL mesh: `ldrd` from address 88, SIGSEGV. GCC also put a `udf` after it, never reached
     (`R mesh/null_mesh`, through `build_move` after `initialize(0, ...)`).
  2. If `mesh[1] == 0` (disabled) or `mesh[4] == 0` (no matrix): return `mesh[11] + 0.0`, the
     z temperature compensation. A NaN flag counts as enabled.
  3. Otherwise the matrix base is `(int)mesh[12]` through `vcvt.s32`, which saturates at
     `0x7fffffff`. Then:
     - `tx, xi = index(x + mesh[2], x)` and `ty, yi = index(y + mesh[3], y)`;
     - `z0 = lerp(tx, M[xi + yi*cnt], M[xi + yi*cnt + 1])`;
     - `z1 = lerp(tx, M[xi + (yi+1)*cnt], M[...+1])`;
     - return `lerp(ty, z0, z1) + mesh[11]`, where `cnt = mesh[6]` and the element index is
       computed in doubles, then converted with `vcvt.s32`.
  4. `index(c, axis)` (`A 0x9058`) uses `min, cnt, dist = mesh[5], mesh[6], mesh[7]` for x and
     `mesh[8], mesh[9], mesh[10]` for y:
     - `i = (int)floor((c - min) / dist)` through `vcvt.s32` (NaN gives 0);
     - `i = (int)fmin(cnt - 2.0, fmax(0.0, (double)i))`;
     - `t = fmin(1.0, fmax(0.0, (c - (min + (double)i * dist)) / dist))`.
  5. `lerp(t, a, b) = t*b + (1 - t)*a`, two roundings and an unfused add (`A 0x8fe8`).

  Upstream has neither the enable flag nor the temperature term (`bed_mesh.py:904-914`).
  Stock adds the term even when the mesh is disabled, and a NaN coordinate clamps to index 0,
  where upstream's `int(math.floor(nan))` raises (`R mesh/calc_z`).
- **`PyMoveSplitter(split_delta_z, move_check_distance)`** owns a 200-byte `MoveSplitter`
  (`operator new(200)`, `A 0xe7a4`; `delete` in dealloc). Layout:

  | Offset | Field | Offset | Field |
  |--------|-------|--------|-------|
  | `0x00` | `split_delta_z` | `0x38` | `axis_move[4]` (doubles, 0 or 1) |
  | `0x08` | `move_check_distance` | `0x58` | `current_pos[4]` |
  | `0x10` | mesh address | `0x78` | `prev_pos[4]` |
  | `0x18` | `fade_offset` | `0x98` | `next_pos[4]` |
  | `0x20` | `z_factor` | `0xb8` | `distance_checked` |
  | `0x28` | `total_move_length` | `0xc0` | `z_offset` |
  | `0x30` | `traverse_complete` (byte) | | |

  - The constructor prints `MoveSplitter::MoveSplitter` and zeroes the mesh address and
    `fade_offset` (`A 0x9268`).
  - `initialize(addr, fade_offset)` prints `MoveSplitter::initialize` and stores both
    (`A 0x92b4`).
  - All splitter methods return `None` to Python.
- **`build_move(addr)`** (`A 0x9364`):
  - `prev_pos = ma[0:4]`, `next_pos = ma[4:8]`, `current_pos = prev_pos`, `z_factor = ma[8]`;
  - `z_offset = _calc_z_offset(ma[0], ma[1])`, `traverse_complete = 0`,
    `distance_checked = 0`;
  - `total_move_length = sqrt((dy*dy + dx*dx) + dz*dz)` (`vmla`, unfused);
  - `axis_move[i] = !isclose(axes_d[i], 0.0, 1e-10, 0.0)`.

  `isclose(a, b, rel, abs)` (`A 0x9218`) is `|a-b| <= fmax(fmax(|a|, |b|) * rel, abs)`.
  Upstream calls `isclose(d, 0., abs_tol=1e-10)`, which is `rel=1e-9, abs=1e-10`
  (`bed_mesh.py:762`). Stock passes `1e-10` as `rel` and `0.0` as `abs`, so any non-zero
  difference counts as a move. Runtime: an X difference of 1e-11 against a 10 mm Y move gives
  split points with an interpolated X (`0x1.4000000000466p+3` and on, `R mesh/isclose`), where
  upstream would keep X at 10.
- **`_calc_z_offset(x, y)`** (`A 0x933c`): `fade_offset + (calc_z(x, y) - fade_offset) *
  z_factor`.
- **`_set_next_move(d)`** (`A 0x94b0`):
  - `t = d / total_move_length`. If `t > 1` or `t < 0`, return -1 (NaN passes).
  - Otherwise, for each axis with `axis_move` set: `current_pos[i] = lerp(t, prev_pos[i],
    next_pos[i])`. Return 0.
- **`split(addr)`** (`A 0x954c`) writes its status to `ma[4]`. Its int result is not passed
  to Python:
  1. `ma[4] = 0`. If the traverse is complete, `ma[4] = 7.0` and stop.
  2. If X or Y moves:
     - `while distance_checked + move_check_distance < total_move_length`:
       `distance_checked += move_check_distance`, then `_set_next_move`. On -1, `ma[4] = -1.0`
       and stop.
     - Inside the loop: `next_z = _calc_z_offset(current_pos[0:2])`. If
       `|next_z - z_offset| >= split_delta_z` (NaN keeps looping): `z_offset = next_z`,
       `ma[0:4] = current_pos`, `ma[2] += z_offset`, stop with status 0.
  3. End of move: `current_pos = next_pos`, `z_offset = _calc_z_offset(...)`,
     `current_pos[2] += z_offset`, `traverse_complete = 1`, `ma[0:4] = current_pos`, status 0.

  Nothing writes -2, which bed_mesh tests for (`:282-284`). -1 needs a negative
  `move_check_distance` (stock's `minval` is 1; `R mesh/split_api`, `neg`).
- **`split_for_loop(addr)`** (`A 0x9730`): `split`; if `ma[4] == 0`, copy `ma[0:4]` to
  `buf[8:12]` and `ma[12]` to `buf[12]`. With no toolhead buffer registered it prints
  `bed_mesh: move_addr is null` instead. `build_move_and_split` (`A 0x96b8`) is `build_move`,
  then the same. Stock calls only `build_move` and `split_for_loop` (`bed_mesh.py:271-273`);
  `R mesh/split` runs `BedMesh.move` (`:245-284`) against the real toolhead buffer and queue.

## Clock

- **`Py_get_monotonic()`** (`A 0x9830`): `clock_gettime(4 = CLOCK_MONOTONIC_RAW)`; returns
  `(double)tv_sec + (double)tv_nsec * 1e-9` (`vmla`, unfused). On error,
  `report_errno("clock_gettime")` (`%s: %s\n` with `strerror(errno)` to stderr) and 0.0.
  Runtime: 20 of 20 values fall between `CLOCK_MONOTONIC_RAW` readings and none between
  `CLOCK_MONOTONIC` ones, where this host's two clocks differ by 1.34 s
  (`R monotonic/clock`). Klippy's `reactor.monotonic` is this function (`reactor.py:107`).
- **`Py_fast_convert_to_int(x)`** (Cython only, `A 0xd8c0` / `D Py_fast_convert_to_int`):
  `PyFloat_AsDouble` (a float passes straight), then `(long long)x` through libgcc
  `__aeabi_d2lz`, then `PyLong_FromLongLong`.
  - In range it truncates.
  - Out of range it does not saturate: `2^63` gives `-2^63`, `1e19` gives
    `1e19 - 2^64`, `1e300` gives -1, `inf` -1, `-inf` 1, NaN 0 (`R convert/doubles`).
  - Python `int()` raises or keeps the exact value instead.
  - Callers: `clocksync.py:138`, `:148`, `:155`, `:209`.
- **`Py_estimated_print_time(addr, eventtime)`** (`A 0x97a0`):
  `clock = (long long)(addr[2] + (eventtime - addr[1]) * addr[3])` through `__aeabi_d2lz`;
  returns `(double)clock / addr[0]`. The buffer is `clocksync.sync_array` (`:15-17`,
  `[0]` mcu_freq, `[1:4]` clock_est, `:34-37`), but no stock code passes its address:
  `clocksync.estimated_print_time` computes the same in Python (`:159-160`).
  `R estimated_print_time` covers NaN (0.0), wrap-around and `mcu_freq = 0` (inf).

## Cython layer

Recorded in `R convert/arguments`, `R setters/arguments`, `R queue/edges`, `R pymove/*` and
`R mesh/split_api`.

- **Address and int parameters.** Floats are accepted and truncated: `Py_move_queue_del(1.5)`
  deletes 1, `Py_set_cur_move_addr(3.9)` stores 3. Errors:
  - `None` or `str`: `TypeError: an integer is required`;
  - negative address: `OverflowError: can't convert negative value to size_t`;
  - address of `2**32` or more: `OverflowError: Python int too large to convert to C unsigned
    long`;
  - int parameter of `2**31` or more: `OverflowError: Python int too large to convert to C
    long`.
- **Double parameters.** `TypeError: must be real number, not str`; ints beyond the double
  range raise `OverflowError: int too large to convert to float`.
- **Arity.** `METH_O` and `METH_NOARGS` functions take no keywords and give CPython's
  messages, e.g. `mymodule.mymovie.Py_fast_convert_to_int() takes exactly one argument (0
  given)`. `VARARGS` functions accept keywords and give Cython's messages, e.g.
  `Py_set_corexykin_info() takes exactly 8 positional arguments (7 given)`.
- **Typed object arguments.** `Argument 'move' has incorrect type (expected mymovie.PyMove,
  got float)`, and `'prev_move'` for `calc_junction`.
- **Getsets.** All 20 are read/write.
  - The 16 scalars take anything `PyFloat_AsDouble` takes.
  - The 4 lists (`start_pos end_pos axes_d axes_r`) return a fresh list per read; writing
    into that list changes nothing. They require `len(value) == 4`, else `ValueError: The
    value must be a 4-element list` (Creality's text). Items are converted one by one into
    the struct, so a bad item leaves the earlier ones written. Any object with `len` and
    integer `__getitem__` works, a `dict` with keys 0-3 included.
  - `is_kinematic_move` goes through a C `long` and stores `!= 0`: 1.9 gives 1, NaN raises
    `ValueError: cannot convert float NaN to integer`.
  - Deleting any getset raises `NotImplementedError: __del__`.

## Function map

Every function stock's C++ contributes, at its address, against ours in
`klipper/modules/mymodule/move.pyx`. Our names follow one rule: a stock method `Class::method` is
`Class_method` with the method name kept exactly (`MoveSplitter::_calc_z_offset` is
`MoveSplitter__calc_z_offset`, the constructor `Move::Move` is `Move_Move`), and a free function
keeps its name. Stock functions it does not export get a name derived from upstream klipper's
name for the same code (tag `v0.10.0`, file per row; a leading underscore is dropped). Cython's
own functions (`PyInit_mymovie` at `0x8e1c`, the wrappers and getsets, its
runtime from `0x988c` to `0x1ce1f`) are generated by the same Cython from the same declarations;
the Python entry points are mapped in `mymovie.surface.md`.

| Stock address | Stock function | Ours |
|---------------|----------------|------|
| `0x08fe8` | not exported: `lerp(t, v0, v1)` (upstream `extras/bed_mesh.py` `lerp`) | `lerp` |
| `0x08ffc` | not exported: x coordinate of a mesh index (upstream `extras/bed_mesh.py` `ZMesh.get_x_coordinate`) | `get_x_coordinate` |
| `0x09014` | not exported: y coordinate of a mesh index (upstream `extras/bed_mesh.py` `ZMesh.get_y_coordinate`) | `get_y_coordinate` |
| `0x0902c` | not exported: clamp to `[0, max]` (upstream `extras/bed_mesh.py` `constrain`, which also takes the minimum) | `constrain` |
| `0x09058` | not exported: mesh index and fraction (upstream `extras/bed_mesh.py` `ZMesh._get_linear_index`) | `get_linear_index` |
| `0x090f4` | not exported: mesh height (upstream `extras/bed_mesh.py` `ZMesh.calc_z`) | `calc_z` |
| `0x09218` | `isclose(double, double, double, double)` | `isclose` |
| `0x09268` | `MoveSplitter::MoveSplitter(double, double)` | `MoveSplitter_MoveSplitter` |
| `0x092b4` | `MoveSplitter::initialize(unsigned int, double)` | `MoveSplitter_initialize` |
| `0x092e8` | `get_z_factor(unsigned int, double)` | `get_z_factor` |
| `0x09328` | `zmesh_calc_c_for_external(double, double, unsigned int)` | `zmesh_calc_c_for_external` |
| `0x0933c` | `MoveSplitter::_calc_z_offset(double, double)` | `MoveSplitter__calc_z_offset` |
| `0x09364` | `MoveSplitter::build_move(unsigned int)` | `MoveSplitter_build_move` |
| `0x094b0` | `MoveSplitter::_set_next_move(double)` | `MoveSplitter__set_next_move` |
| `0x0954c` | `MoveSplitter::split(unsigned int)` | `MoveSplitter_split` |
| `0x096b8` | `MoveSplitter::build_move_and_split(unsigned int)` | `MoveSplitter_build_move_and_split` |
| `0x09730` | `MoveSplitter::split_for_loop(unsigned int)` | `MoveSplitter_split_for_loop` |
| `0x097a0` | `estimated_print_time(unsigned int, double)` | `estimated_print_time` |
| `0x097d8` | `report_errno(char const*)` | `report_errno` |
| `0x09830` | `get_monotonic()` | `get_monotonic` |
| `0x1ce20` | not exported: the endstop check (upstream `kinematics/corexy.py` `CoreXYKinematics._check_endstops`) | `check_endstops` |
| `0x1cf1c` | `set_extruder_info(unsigned int)` | `set_extruder_info` |
| `0x1cfa0` | `set_corexykin_info(double x 8)` | `set_corexykin_info` |
| `0x1cff8` | `li_get_cur_move_addr()` | `li_get_cur_move_addr` |
| `0x1d00c` | `li_set_cur_move_addr(unsigned int)` | `li_set_cur_move_addr` |
| `0x1d024` | `Move::limit_speed(double, double)` | `Move_limit_speed` |
| `0x1d08c` | not exported: the kinematic check (upstream `kinematics/corexy.py` `CoreXYKinematics.check_move`) | `kin_check_move` |
| `0x1d1ec` | not exported: the extruder check (upstream `kinematics/extruder.py` `PrinterExtruder.check_move`) | `extruder_check_move` |
| `0x1d31c` | `Move::move_error(char*)` | `Move_move_error` |
| `0x1d320` | `Move::calc_junction(Move*, double)` | `Move_calc_junction` |
| `0x1d490` | not exported: the extruder junction (upstream `kinematics/extruder.py` `PrinterExtruder.calc_junction`) | `extruder_calc_junction` |
| `0x1d514` | `Move::set_junction(double, double, double)` | `Move_set_junction` |
| `0x1d5a8` | `get_moveq_only_data_buffer()` | `get_moveq_only_data_buffer` |
| `0x1d6b8` | `move_queue_del(int)` | `move_queue_del` |
| `0x1d73c` | `move_queue_add(Move*)` | `move_queue_add` |
| `0x1d7cc` | `Move::Move()` (both constructor symbols) | `Move_Move` |
| `0x1daa8` | `move_queue_flush_cal(int, int)` | `move_queue_flush_cal` |

Initialisation and toolchain code:

| Stock address | Stock function | Ours |
|---------------|----------------|------|
| `0x08e34`, `0x08e98` | static initialiser: `move_queue` built as `std::vector<Move*>(0)`, its destructor registered with `__aeabi_atexit` | C++ static initialiser of the default-constructed `move_queue`, destructor registered the same way; both start with no storage (`R queue/data_buffer_never_used`) |
| `0x08e9c`, `0x08ec0`, `0x08f18`, `0x08f7c`, `0x08fe4`, `0x1ea74` | the toolchain's `call_weak_fn`, `deregister_tm_clones`, `register_tm_clones`, `__do_global_dtors_aux`, `frame_dummy`, `_fini` | the same from buster's gcc-8 |

libstdc++ instantiations (stock exports most of them; the others are named by what they do,
from the decompile). "Same instantiation" means ours exports the same member, with Cython's
`__pyx_t_7mymovie_` struct names (`klipper/deviations.md`, entry 12):

| Stock address | Member | Ours |
|---------------|--------|------|
| `0x1cea4` | placement `operator new(size_t, void*)` (in `construct`) | ours uses the same member; matched by role, not by exported name |
| `0x1cea8` | `__normal_iterator<Move**>::operator*` (in `get_moveq_only_data_buffer`) | ours uses the same member; matched by role, not by exported name |
| `0x1ceac` | `vector<Move*>::operator[]` | ours uses the same member; matched by role, not by exported name |
| `0x1cec0` | `_Vector_base<Move*>::_M_deallocate` | ours uses the same member; matched by role, not by exported name |
| `0x1ced4` | `_Vector_base<delayed_move_t*>::_M_deallocate` | ours uses the same member; matched by role, not by exported name |
| `0x1cee0` | `new_allocator<Move*>::max_size` | ours uses the same member; matched by role, not by exported name |
| `0x1cee8` | `new_allocator<Move*>::allocate` | ours uses the same member; matched by role, not by exported name |
| `0x1cf10` | `_Vector_base<Move*>::_M_allocate` | ours uses the same member; matched by role, not by exported name |
| `0x1d5cc` | `__normal_iterator<Move**>::operator+` | ours uses the same member; matched by role, not by exported name |
| `0x1d614` | `new_allocator<Move*>::construct` | ours uses the same member; matched by role, not by exported name |
| `0x1d634` | `reverse_iterator<delayed_move_t**>::operator++` | ours uses the same member; matched by role, not by exported name |
| `0x1d654` | `reverse_iterator<delayed_move_t**>::operator*` | ours uses the same member; matched by role, not by exported name |
| `0x1d698` | `new_allocator<delayed_move_t*>::construct` | ours uses the same member; matched by role, not by exported name |
| `0x1ddc0` | `new_allocator` constructor/destructor (empty) | ours uses the same member; matched by role, not by exported name |
| `0x1ddd4` | `vector::_M_erase_at_end` | ours uses the same member; matched by role, not by exported name |
| `0x1dde4` | `new_allocator::max_size` thunk | ours uses the same member; matched by role, not by exported name |
| `0x1dde8` | `new_allocator::max_size` thunk | ours uses the same member; matched by role, not by exported name |
| `0x1ddec` | `new_allocator::max_size` thunk | ours uses the same member; matched by role, not by exported name |
| `0x1ddf0` | `new_allocator::max_size` thunk | ours uses the same member; matched by role, not by exported name |
| `0x1de1c` | `_Vector_base<delayed_move_t*>::_M_allocate` | ours uses the same member; matched by role, not by exported name |
| `0x1de28` | `_Destroy` of a trivial `Move*` range | ours uses the same member; matched by role, not by exported name |
| `0x1de2c` | `_Destroy` of a trivial `delayed_move_t*` range | ours uses the same member; matched by role, not by exported name |
| `0x1de54` | `std::abs(double)` | same instantiation |
| `0x1de5c` | `__gnu_cxx::__promote_2<double, int, __gnu_cxx::__promote<double, std::__is_integer<double>::__value>::__type, __gnu_cxx::__promote<int, std::__is_integer<int>::__value>::__type>::__type std::pow<double, int>(double, int)` | same instantiation |
| `0x1de68` | `std::vector<Move*, std::allocator<Move*> >::size() const` | same instantiation |
| `0x1de78` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::size() const` | same instantiation |
| `0x1de88` | `std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > >::reverse_iterator(std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > > const&)` | ours uses the same member; matched by role, not by exported name |
| `0x1de94` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::clear()` | same instantiation |
| `0x1de9c` | `std::_Vector_base<Move*, std::allocator<Move*> >::_Vector_impl::~_Vector_impl()` | same instantiation |
| `0x1dea0` | `std::_Vector_base<Move*, std::allocator<Move*> >::~_Vector_base()` | same instantiation |
| `0x1deb8` | `std::vector<Move*, std::allocator<Move*> >::~vector()` | same instantiation |
| `0x1decc` | `__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >::__normal_iterator(Move** const&)` | same instantiation |
| `0x1ded8` | `std::vector<Move*, std::allocator<Move*> >::begin()` | same instantiation |
| `0x1def4` | `__normal_iterator<Move**>::operator-` (in `back`) | ours uses the same member; matched by role, not by exported name |
| `0x1df18` | `std::vector<Move*, std::allocator<Move*> >::end()` | same instantiation |
| `0x1df34` | `std::vector<Move*, std::allocator<Move*> >::back()` | same instantiation |
| `0x1df48` | `Move* const& std::forward<Move* const&>(std::remove_reference<Move* const&>::type&)` | same instantiation |
| `0x1df4c` | `__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >::base() const` | same instantiation |
| `0x1df50` | `__gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > >::__normal_iterator<Move**>(__gnu_cxx::__normal_iterator<Move**, __gnu_cxx::__enable_if<std::__are_same<Move**, Move**>::__value, std::vector<Move*, std::allocator<Move*> > >::__type> const&)` | same instantiation |
| `0x1df70` | `std::_Vector_base<delayed_move_t*, std::allocator<delayed_move_t*> >::_Vector_impl::~_Vector_impl()` | same instantiation |
| `0x1df74` | `std::_Vector_base<delayed_move_t*, std::allocator<delayed_move_t*> >::~_Vector_base()` | same instantiation |
| `0x1df8c` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::~vector()` | same instantiation |
| `0x1dfa0` | `std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > >::reverse_iterator(__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >)` | same instantiation |
| `0x1dfa8` | `__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >::operator--()` | same instantiation |
| `0x1dfb8` | `delayed_move_t* const& std::forward<delayed_move_t* const&>(std::remove_reference<delayed_move_t* const&>::type&)` | same instantiation |
| `0x1dfbc` | `std::_Vector_base<Move*, std::allocator<Move*> >::_Vector_impl::_Vector_impl(std::allocator<Move*> const&)` | none: ours default-constructs `move_queue` |
| `0x1dfd0` | `std::_Vector_base<Move*, std::allocator<Move*> >::_M_create_storage(unsigned int)` | none: ours default-constructs `move_queue` |
| `0x1dff8` | `std::_Vector_base<Move*, std::allocator<Move*> >::_Vector_base(unsigned int, std::allocator<Move*> const&)` | none: ours default-constructs `move_queue` |
| `0x1e020` | `__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >::difference_type __gnu_cxx::operator-<Move**, std::vector<Move*, std::allocator<Move*> > >(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > const&, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > const&)` | same instantiation |
| `0x1e04c` | `__gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > >::__normal_iterator(Move* const* const&)` | same instantiation |
| `0x1e058` | `__normal_iterator<Move* const*>` from `Move**` (in `erase`) | ours uses the same member; matched by role, not by exported name |
| `0x1e078` | `__gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > >::base() const` | same instantiation |
| `0x1e07c` | `__gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > >::difference_type __gnu_cxx::operator-<Move* const*, std::vector<Move*, std::allocator<Move*> > >(__gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > > const&, __gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > > const&)` | same instantiation |
| `0x1e0a8` | `bool __gnu_cxx::operator!=<Move**, std::vector<Move*, std::allocator<Move*> > >(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > const&, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > const&)` | same instantiation |
| `0x1e0d4` | `std::_Vector_base<delayed_move_t*, std::allocator<delayed_move_t*> >::_Vector_impl::_Vector_impl()` | same instantiation |
| `0x1e0e8` | `std::_Vector_base<delayed_move_t*, std::allocator<delayed_move_t*> >::_Vector_base()` | same instantiation |
| `0x1e0fc` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::vector()` | same instantiation |
| `0x1e110` | `__gnu_cxx::__normal_iterator<delayed_move_t* const*, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >::__normal_iterator(delayed_move_t* const* const&)` | same instantiation |
| `0x1e11c` | `__normal_iterator<delayed_move_t* const*>` (in `empty`) | ours uses the same member; matched by role, not by exported name |
| `0x1e13c` | `__gnu_cxx::__normal_iterator<delayed_move_t* const*, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >::base() const` | same instantiation |
| `0x1e140` | `bool __gnu_cxx::operator==<delayed_move_t* const*, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >(__gnu_cxx::__normal_iterator<delayed_move_t* const*, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > const&, __gnu_cxx::__normal_iterator<delayed_move_t* const*, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > const&)` | same instantiation |
| `0x1e170` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::empty() const` | same instantiation |
| `0x1e1a4` | `__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >::__normal_iterator(delayed_move_t** const&)` | same instantiation |
| `0x1e1b0` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::end()` | same instantiation |
| `0x1e1cc` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::rbegin()` | same instantiation |
| `0x1e1f0` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::begin()` | same instantiation |
| `0x1e20c` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::rend()` | same instantiation |
| `0x1e230` | `__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >::base() const` | same instantiation |
| `0x1e234` | `bool __gnu_cxx::operator==<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >(__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > const&, __gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > const&)` | same instantiation |
| `0x1e264` | `bool std::operator==<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > >(std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > > const&, std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > > const&)` | same instantiation |
| `0x1e294` | `bool std::operator!=<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > >(std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > > const&, std::reverse_iterator<__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > > const&)` | same instantiation |
| `0x1e2a8` | `__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >::difference_type __gnu_cxx::operator-<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >(__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > const&, __gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > > const&)` | same instantiation |
| `0x1e2d4` | `unsigned int const& std::max<unsigned int>(unsigned int const&, unsigned int const&)` | same instantiation |
| `0x1e2e8` | `std::vector<Move*, std::allocator<Move*> >::_M_check_len(unsigned int, char const*) const` | same instantiation |
| `0x1e374` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::_M_check_len(unsigned int, char const*) const` | same instantiation |
| `0x1e400` | `__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > std::__miter_base<__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > >(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >)` | same instantiation |
| `0x1e404` | `std::move_iterator<Move**>::move_iterator(Move**)` | same instantiation |
| `0x1e40c` | `std::move_iterator<Move**> std::__make_move_if_noexcept_iterator<Move*, std::move_iterator<Move**> >(Move**)` | same instantiation |
| `0x1e428` | `Move** std::__niter_base<Move**, std::vector<Move*, std::allocator<Move*> > >(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >)` | same instantiation |
| `0x1e444` | `std::move_iterator<delayed_move_t**>::move_iterator(delayed_move_t**)` | same instantiation |
| `0x1e44c` | `std::move_iterator<delayed_move_t**> std::__make_move_if_noexcept_iterator<delayed_move_t*, std::move_iterator<delayed_move_t**> >(delayed_move_t**)` | same instantiation |
| `0x1e468` | `Move** std::__copy_move<true, true, std::random_access_iterator_tag>::__copy_m<Move*>(Move* const*, Move* const*, Move**)` | same instantiation |
| `0x1e494` | `Move** std::__copy_move_a<true, Move**, Move**>(Move**, Move**, Move**)` | same instantiation |
| `0x1e498` | `__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > std::__copy_move_a2<true, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > >(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >)` | same instantiation |
| `0x1e4ec` | `__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > std::move<__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > > >(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >)` | same instantiation |
| `0x1e51c` | `std::vector<Move*, std::allocator<Move*> >::_M_erase(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >)` | same instantiation |
| `0x1e5c4` | `std::vector<Move*, std::allocator<Move*> >::erase(__gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > >, __gnu_cxx::__normal_iterator<Move* const*, std::vector<Move*, std::allocator<Move*> > >)` | same instantiation |
| `0x1e63c` | `Move** std::__niter_base<Move**>(Move**)` | same instantiation |
| `0x1e640` | `__uninitialized_default_n` zero-fill of `Move*` (in `vector(n)`) | none: ours default-constructs `move_queue` |
| `0x1e658` | `Move** std::__uninitialized_default_n_1<true>::__uninit_default_n<Move**, unsigned int>(Move**, unsigned int)` | none: ours default-constructs `move_queue` |
| `0x1e65c` | `Move** std::__uninitialized_default_n<Move**, unsigned int>(Move**, unsigned int)` | none: ours default-constructs `move_queue` |
| `0x1e660` | `__uninitialized_default_n<Move**, unsigned int>` (in `vector(n)`) | none: ours default-constructs `move_queue` |
| `0x1e664` | `std::vector<Move*, std::allocator<Move*> >::_M_default_initialize(unsigned int)` | none: ours default-constructs `move_queue` |
| `0x1e67c` | `std::vector<Move*, std::allocator<Move*> >::vector(unsigned int, std::allocator<Move*> const&)` | none: ours default-constructs `move_queue` |
| `0x1e6a0` | `Move** std::__copy_move_a2<true, Move**, Move**>(Move**, Move**, Move**)` | same instantiation |
| `0x1e6dc` | `Move** std::__miter_base<Move**>(Move**)` | same instantiation |
| `0x1e6e0` | `decltype (__miter_base(({parm#1}.base)())) std::__miter_base<Move**>(std::move_iterator<Move**>)` | same instantiation |
| `0x1e6f0` | `Move** std::copy<std::move_iterator<Move**>, Move**>(std::move_iterator<Move**>, std::move_iterator<Move**>, Move**)` | same instantiation |
| `0x1e720` | `Move** std::__uninitialized_copy<true>::__uninit_copy<std::move_iterator<Move**>, Move**>(std::move_iterator<Move**>, std::move_iterator<Move**>, Move**)` | same instantiation |
| `0x1e724` | `Move** std::uninitialized_copy<std::move_iterator<Move**>, Move**>(std::move_iterator<Move**>, std::move_iterator<Move**>, Move**)` | same instantiation |
| `0x1e72c` | `__uninitialized_move_if_noexcept_a<Move**>` | ours uses the same member; matched by role, not by exported name |
| `0x1e75c` | `void std::vector<Move*, std::allocator<Move*> >::_M_realloc_insert<Move* const&>(__gnu_cxx::__normal_iterator<Move**, std::vector<Move*, std::allocator<Move*> > >, Move* const&)` | same instantiation |
| `0x1e824` | `std::vector<Move*, std::allocator<Move*> >::push_back(Move* const&)` | same instantiation |
| `0x1e870` | `delayed_move_t** std::__miter_base<delayed_move_t**>(delayed_move_t**)` | same instantiation |
| `0x1e874` | `decltype (__miter_base(({parm#1}.base)())) std::__miter_base<delayed_move_t**>(std::move_iterator<delayed_move_t**>)` | same instantiation |
| `0x1e884` | `delayed_move_t** std::__niter_base<delayed_move_t**>(delayed_move_t**)` | same instantiation |
| `0x1e888` | `delayed_move_t** std::__copy_move<true, true, std::random_access_iterator_tag>::__copy_m<delayed_move_t*>(delayed_move_t* const*, delayed_move_t* const*, delayed_move_t**)` | same instantiation |
| `0x1e8b4` | `delayed_move_t** std::__copy_move_a<true, delayed_move_t**, delayed_move_t**>(delayed_move_t**, delayed_move_t**, delayed_move_t**)` | same instantiation |
| `0x1e8b8` | `delayed_move_t** std::__copy_move_a2<true, delayed_move_t**, delayed_move_t**>(delayed_move_t**, delayed_move_t**, delayed_move_t**)` | same instantiation |
| `0x1e8f4` | `delayed_move_t** std::copy<std::move_iterator<delayed_move_t**>, delayed_move_t**>(std::move_iterator<delayed_move_t**>, std::move_iterator<delayed_move_t**>, delayed_move_t**)` | same instantiation |
| `0x1e924` | `delayed_move_t** std::__uninitialized_copy<true>::__uninit_copy<std::move_iterator<delayed_move_t**>, delayed_move_t**>(std::move_iterator<delayed_move_t**>, std::move_iterator<delayed_move_t**>, delayed_move_t**)` | same instantiation |
| `0x1e928` | `delayed_move_t** std::uninitialized_copy<std::move_iterator<delayed_move_t**>, delayed_move_t**>(std::move_iterator<delayed_move_t**>, std::move_iterator<delayed_move_t**>, delayed_move_t**)` | same instantiation |
| `0x1e930` | `__uninitialized_move_if_noexcept_a<delayed_move_t**>` | ours uses the same member; matched by role, not by exported name |
| `0x1e960` | `void std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::_M_realloc_insert<delayed_move_t* const&>(__gnu_cxx::__normal_iterator<delayed_move_t**, std::vector<delayed_move_t*, std::allocator<delayed_move_t*> > >, delayed_move_t* const&)` | same instantiation |
| `0x1ea28` | `std::vector<delayed_move_t*, std::allocator<delayed_move_t*> >::push_back(delayed_move_t* const&)` | same instantiation |

## Traceback lines (`py_line` map)

Stock's frames read `File "klippy/mymodule/move.pyx", line N, in mymovie.<name>`. Our port keeps
the file and the qualified names; its line numbers are its own (`klipper/deviations.md`, entry 2).
This map translates a stock line to the statement it names. Functions and methods come from the
traceback calls in the decompile (`~/.cache/k2-open/work/mymovie/decomp/*.c`). The setters' lines come from triggering each
error on stock and reading the frame (`~/.cache/k2-open/work/mymovie/pyline_probe.py`).
Getters have no reachable error path, so their lines are not captured. Deleting a getset raises
from C, with no `move.pyx` frame.

| Stock line | Frame | Statement |
|------------|-------|-----------|
| 83, 95, 107, 119 | `start_pos`, `end_pos`, `axes_d`, `axes_r` `.__set__` | `len(value) != 4` (a `TypeError` from `len`) |
| 84, 96, 108, 120 | same | `raise ValueError("The value must be a 4-element list")` |
| 87, 99, 111, 123 | same | the per-item assignment into the struct (an item's conversion) |
| 129, 135, ..., 219 (every 6) | the 16 scalar `.__set__`, in getset order; `is_kinematic_move` is 177 | the argument conversion |
| 225, 228, 231, 234 | `PyMove.limit_speed`, `calc_junction`, `set_junction`, `move_error` | argument parsing |
| 242 | `PyMoveSplitter.__cinit__` | argument parsing |
| 250, 253, 256, 259, 262 | `PyMoveSplitter.initialize`, `build_move_and_split`, `build_move`, `split`, `split_for_loop` | argument parsing |
| 265 / 267 | `Py_move_queue_flush_cal` | the `cpdef` line / its `return` |
| 269 / 271, 272 / 274, 275 / 277, 279 / 281, 283 / 285, 301 / 303 | `Py_move_queue_del`, `Py_move_queue_add`, `Py_get_moveq_only_data_buffer`, `Py_set_corexykin_info`, `Py_set_extruder_info`, `Py_set_cur_move_addr` | same |
| 287, 290, 293, 296, 299 | `Py_fast_convert_to_int`, `Py_get_monotonic`, `Py_estimated_print_time`, `Py_get_z_factor`, `Py_zmesh_calc_c` | every site of the function |

## Paths that end the process

All of these are recorded with their exit status.

| Trigger | Result | Scenario |
|---------|--------|----------|
| `PyMove()` with no toolhead buffer | `Move::Move() failed to get data from python`, exit 255 | `pymove/no_buffer`, `pymove/zero_buffer` |
| extruding move with `info[0] = 0.0` | SIGSEGV | `pymove/heater_address_zero` |
| `PyMove.calc_junction(None, v)` | SIGSEGV | `pymove/calc_junction_none` |
| `Py_move_queue_add(None)` | SIGSEGV | `queue/add_none` |
| `Py_get_moveq_only_data_buffer()` on a never-used queue | SIGSEGV | `queue/data_buffer_never_used` |
| `build_move` after `initialize(0, ...)` | SIGSEGV | `mesh/null_mesh` |
| `calloc` failure in the lookahead | `Failed to allocate memory for DelayedMove`, exit 255 | static only (`A 0x1dd2c`) |

## Reachability (plan step 3)

- **Never reached.** No stock Python file and no other closed blob calls the kinematics'
  `check_move`, `extruder.check_move`, `extruder.calc_junction`, `extruder.move`,
  `PyMove.limit_speed`, `PyMove.move_error`, `PyMove.calc_junction` or `PyMove.set_junction`.
  Evidence:
  - `command grep -rn -a` over `klippy/*.py` (comments excluded) finds only their
    definitions;
  - the strings `check_move`, `limit_speed`, `move_error`, `calc_junction` occur in no `.so`
    but `mymovie`;
  - `toolhead.move` and `simple_move` have the calls commented out (`:494-497`, `:568-571`).
- **Consequences.** The Python `check_move` bodies (`kinematics/corexy.py:167-181` and the
  other kinematics) are dead. So is the surface `move_error()` arity bug: the code that would
  hit it never runs. The C++ checks above are what actually limits moves.
- **What stock does use.**
  - `toolhead.py` reads only `min_move_t` (`:78`) and `accel_t`, `cruise_t`, `decel_t`
    (`:308`, lookahead callbacks only).
  - `Py_move_queue_add`, `Py_estimated_print_time`, `build_move_and_split` and `split` are
    never called.

## Needs live confirmation

All of the motion behaviour above runs on the printer. In particular, these were only
observed under qemu-user:
- that the T113 build of glibc, libm and libgcc gives the same `pow`, `fmin`, `fmax` and
  `__aeabi_d2lz` results;
- where the mesh matrix sits in memory (`vcvt.s32` breaks for addresses at or above
  `0x80000000`: *inference* that numpy's small arrays live low on the brk heap);
- how much the lookahead leaks over a real print;
- how often lazy flushes happen;
- the absolute CPU costs below.

## Performance and language (plan step 5)

### Call counts (`toolhead.py`, `bed_mesh.py`)

- Every `toolhead.move` or `simple_move` makes 1 `PyMove()`. `MoveQueue.add_move` calls
  nothing in mymovie.
- Every flush makes 1 `Py_move_queue_flush_cal`. When it releases moves, it also makes 1
  `Py_get_moveq_only_data_buffer` (in `_process_moves`) and 1 `Py_move_queue_del`. Lazy
  flushes come after the first 2 s of queued move time (`buffer_time_high`, `:159`), then
  every 0.25 s (`:22`, `:42`, `:78-80`); *inference* from the code, no live rate.
- With a mesh active and the fade factor non-zero, every `G1` adds 1 `Py_get_z_factor`, 1
  `build_move` and `k + 1` `split_for_loop` for `k` segments, and each segment is a
  `simple_move`.
- `Py_get_monotonic` runs on every `reactor.monotonic()`, and `Py_fast_convert_to_int` on
  every clock conversion in `clocksync`. Both are one-line wrappers in any language.

The move path is what costs. Slicer arcs at 300 mm/s in 0.3-1 mm segments mean 300-1000
`PyMove()` per second (*inference*: no live trace).

### Measurements

Under qemu-user in the stock rootfs, median of 9 runs, two harness runs each. Core means
`PyMove()` plus `flush_cal`, per move. Every implementation returned the same flush counts.

| Workload | stock | Python model | Cython model (route B) |
|----------|-------|--------------|------------------------|
| print path, 680 moves | 10.2 µs | 271.8-273.0 µs (26.6-26.7x) | 11.7-12.0 µs (1.1-1.2x) |
| collinear lines, 4100 moves | 8.2-8.3 µs | 257.6-260.9 µs (31.0-31.9x) | 10.4-11.8 µs (1.3-1.4x) |

- The whole loop, including the toolhead-side Python, took 72.4-72.9 and 58.5-58.9 µs per
  move on stock, against 342.6-343.5 and 317.3-322.6 for Python and 73.1-74.8 and 61.8-68.8
  for Cython.
- Command: `tests/harness/run.sh ~/.cache/k2-open/work/mymovie/proto_time.py
  /cache/work/mymovie/proto_move.py /cache/cython/proto_cy.cpython-39.so`.
- Only the ratios are evidence. Under qemu, float operations are emulated through helpers,
  which makes float-heavy C relatively slower than interpreter dispatch. *Inference*: on the
  T113 the gap between Python and the compiled options is at least this wide.
- **Python model** (`proto_move.py`): bit-exact with stock (above). Moves are `ctypes`
  structs with stock's layout, because trapq walks them. It needs the guards counted below.
- **Cython model** (`proto_cy.py`): pure-Python mode, typed doubles, `# cython:
  cdivision=True`, built by `klipper/toolchain/cython_build.sh` unchanged. The generated C has no
  `PyNumber_*` call in `new_move` or `flush_cal` and no `ZeroDivisionError` check. Known
  biases: `sqrt` as `x ** 0.5` (C `pow`), `fmin`/`fmax` as inline conditionals, Move as
  `cclass` attributes instead of stock's struct. It is not bit-exact and does not try to be.
- **Rust** is not measured. *Estimate*: the core costs the same as stock's C++ (the same
  operations, compiled for the same CPU), plus a binding layer comparable to Cython's
  wrappers.

### Fidelity census

Every float operation and conversion in the decoded core (`A 0x8fe8-0x9890` and
`A 0x1ce20-0x1ddc0`). "Can see" means the input can reach that site through the API. Which of
these stock's own callers can reach is in the notes.

| Construct | Sites | Can see the special case | Python | Cython | Rust |
|-----------|-------|--------------------------|--------|--------|------|
| division | 18 | 11 can divide by zero (`A 0x908c 0x90d0 0x9310 0x94bc 0x97d0 0x1d054 0x1d52c 0x1d588 0x1d58c 0x1d598 0x1d9c8`); 7 have a divisor checked or non-zero by construction | guard on 11 (Python raises `ZeroDivisionError`) | native with `cdivision=True` | native |
| `sqrt` | 7 | 3 can see a negative (`set_junction`); 4 cannot | guard on 3 (`math.sqrt` raises) | native (`libc.math`) | native (`vsqrt`, correctly rounded like glibc) |
| `pow(x, 2)` | 6 | not `x*x`: on stock's libm 617 of 697,398 samples differ; overflow possible | native (`x ** 2` calls libm `pow`); guard `OverflowError` on 6 | gcc-8 folds `pow(x, 2.0)` to `vmul`: needs a runtime exponent | LLVM folds `powf`/`powi`/`extern pow` to `vmul`: needs an opaque exponent |
| `fmin`/`fmax` | 17 + 5 | NaN reaches them (NaN moves are queued); signed zeros | helper on 22 (Python `min`/`max` return a NaN first argument, glibc returns the other) | native (gcc-8 keeps the glibc calls) | `f64::min`/`max` return the second of two equal values, glibc the first (±0): helper on 22 |
| `floor` | 1 | NaN, inf | helper (`math.floor` returns an int, raises on NaN) | native (libcall kept) | native |
| double to `long long` | 2 | out of range, NaN, inf | helper (`int()` raises, does not wrap) | native (`<long long>` calls `__aeabi_d2lz`) | `as i64` saturates: call `__aeabi_d2lz` |
| double to `int`/`unsigned` | 6 | NaN, out of range | helper (saturate, NaN gives 0) | native (`vcvt.s32`/`vcvt.u32`) | native (`as` saturates, NaN gives 0) |
| argument conversion and messages | all 23 callables | wrong types, ranges, arity | emulate Cython's rules and texts | native if declared with the same C types | hand-written |
| struct for trapq | 1 | - | `ctypes` struct (slow) | `cdef struct` | `#[repr(C)]` |

Notes:
- In normal printing, stock's own callers reach none of the 11 zero divisions: `gcode_move`
  rejects `F <= 0` (`extras/gcode_move.py:318-321`) and the config forces the velocities and
  accelerations above 0. They are reachable through the API and from NaN input.
- The compiler columns were checked against the real compilers, not assumed: gcc-8 at `-Os`
  with stock's Cython flags (buster, as in `klipper/toolchain/cython`), and rustc 1.97.1 at `-O` for
  `armv7-unknown-linux-gnueabihf`. gcc-8 folds `pow(x, 2.0)` to `vmul.f64` and keeps `fmin`,
  `fmax`, `floor`, `sqrt` and `__aeabi_d2lz` as calls; rustc folds every spelling of
  `pow(x, 2)`, inlines `f64::min`, and saturates `as i64` after `__aeabi_d2lz`. Stock avoided
  the fold only because `std::pow<double,int>` is out of line, so its exponent is not a
  constant.

### Recommendation

**A Cython-typed `.pyx`, built with stock's Cython and flags, with `cdivision=True`,
`libc.math` (`sqrt pow fmin fmax floor`) and the Move as a `cdef struct` with stock's layout.**
It needs one deliberate construct: `pow(x, 2)` with a runtime exponent, so gcc keeps the
`pow` call. `boundscheck`/`wraparound` matter only if the port indexes typed buffers; the
toolhead and mesh buffers are raw pointers, as in stock.

Why:
1. **CPU.** 1.1-1.4x stock against 27-32x for Python on the core, under qemu. The margin
   against Python is about 20x, far from any boundary. Against Rust the speed is about equal
   (estimate).
2. **Fidelity.**
   - Cython mirrors every census row natively but `pow`, which needs one helper.
   - Python needs guards or helpers at 11 + 3 + 6 + 22 + 1 + 2 + 6 sites, plus hand-emulated
     argument rules, and it is the slowest.
   - Rust mirrors divisions, `sqrt`, `floor` and int casts natively, but needs opaque helpers
     at 6 `pow` and 22 `fmin`/`fmax` sites, plus 2 `__aeabi_d2lz` calls.
3. **Binding cost.**
   - Stock's wrapper layer is Cython 0.29. A Cython port gets its conversions, messages,
     getsets, `__reduce__` refusal and memoryview list setters from the same generator.
   - Rust without crates would reimplement all of it by hand: 2 type objects, 20 getsets,
     23 callables and their errors.

Needs live: the absolute cost on the T113, and whether that cost matters for print quality at
real move rates.
