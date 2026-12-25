# mymovie: surface

You need this page when you write a replacement for the move planner: its functions, its buffers and what they are called
with. In plain words it is on [Move planner](../docs/move_planner.md).

Stock `1.1.7.0`, `mymodule/mymovie.cpython-39.so`. Claims marked *inference* are not established and must not be cited as stock behaviour.

Not an `extras` module. It is the motion core: the Cython wrapper (compile-time module `mymovie`,
sources `klippy/mymodule/move.pyx` and `move.cpp`, both strings in the blob) around C++ that takes
over move construction, the move queue, mesh splitting and clock conversion. Everything here commands
or shapes motion. Wall rule: decode only; nothing is asserted verified without live confirmation.

## Artifacts

| File | Holds |
|------|-------|
| `mymovie.surface.txt` | functions, classes, getsets (`tests/harness/surface.py mymodule.mymovie`) |
| `mymovie.setup.py` | the stock statements replayed before construction, each citing its source line |
| `mymovie.init.txt` | both classes built after that replay, with their getset values (`tests/harness/init_probe.py`) |
| this file | commands, signatures from the binary, the shared-buffer ABI, contract, entry map, open items |

## Commands

Run from the repo root, bash:

```bash
GCC='GCC compiler not found. Skipping compilation.'
M=mymovie; D=tests/recorded
tests/harness/run.sh tests/harness/surface.py mymodule.mymovie | grep -vxF "$GCC" > $D/$M.surface.txt
tests/harness/run.sh tests/harness/init_probe.py mymodule.mymovie - "--setup=$(cat tests/klipper/$M.setup.py)" | grep -vxF "$GCC" > $D/$M.init.txt

OUT=~/k2-notes/surface; B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/mymodule/$M.cpython-39.so; mkdir -p $OUT/ghidra
python3 tools/decompile/cython_tables.py $B > $OUT/mymovie.tables
/opt/ghidra/support/analyzeHeadless $OUT/ghidra mymovie -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonRefs.java $OUT/mymovie.tables $OUT/mymovie.refs mymovie. -deleteProject
```

- Stderr was empty for both captures, and two consecutive runs of each were
  byte-identical.
- `mymodule.mymovie` is passed with its package, because it is not under
  `extras`. Its cdef classes report `__module__ == 'mymovie'`, which the
  probes accept as the module's own.
- The section argument `-` is a placeholder: nothing in this module reads
  config.
- `--setup` carries `mymovie.setup.py`, because `run.sh` mounts only the probe.
  The probe calls no `Py_*` function itself, and no method or `get_status`. It
  constructs only through the setup, and reads only the getsets. The setup's
  one non-construction call is `Py_set_cur_move_addr`, stock's own construction
  prerequisite (next section).
- The last line of `init.txt`, `MoveSplitter::MoveSplitter`, is printed by the
  C++ constructor through C stdio (`puts` is imported, and the string is in
  rodata). C stdio flushes at exit, after Python's own buffered output, so the
  line lands at the end and not where the constructor ran.
- `CythonRefs.java` takes `mymovie.` as its traceback-name prefix here (third
  argument), since the default `extras.` matches nothing in this blob.

## Construction

Evidence: `init.txt`, plus single-run checks with the commands given.

- `PyMove()` reads the 14-double buffer that stock registers first
  (`toolhead.py:96-107`: a `np.float64` array, its `.ctypes.data` passed to
  `Py_set_cur_move_addr`). `mymovie.setup.py` replays exactly that, then
  `PyMove()` as at `toolhead.py:448`.
- Without the registration the process dies. Command:
  `tests/harness/run.sh tests/harness/init_probe.py mymodule.mymovie - '--setup=import mymodule.mymovie as mymovie
  move = mymovie.PyMove()'`. It prints `Move::Move() failed to get data from python`
  and exits 255; Python's buffered stdout is lost. The message is a rodata
  string, and `exit` is an import of the blob. *Inference*: `Move::Move()` calls
  `exit(255)` when the registered address is null
  (`notes/issues/mymovie.md`).
- `PyMove` has no argname array and no `__cinit__` traceback name. Construction
  with no arguments is observed. *Inference*: no Python-level constructor
  arguments.
- `PyMoveSplitter(split_delta_z, move_check_distance)`:
  - The argname array `0x33a5c` holds the names; the C++ is
    `MoveSplitter::MoveSplitter(double, double)`.
  - Keyword construction with the stock values gives an output byte-identical
    to the positional `init.txt`. Same command, with the setup's last line
    changed to `PyMoveSplitter(split_delta_z=0.01, move_check_distance=1.0)`.
  - `PyMoveSplitter(0.01)` raises before the C++ constructor runs, word for word:
    `File "klippy/mymodule/move.pyx", line 242, in mymovie.PyMoveSplitter.__cinit__`
    / `TypeError: __cinit__() takes exactly 2 positional arguments (1 given)`.
  - Values: stock passes `config.getfloat('split_delta_z', .025, minval=0.01)`
    and `config.getfloat('move_check_distance', 5., minval=1.)`
    (`extras/bed_mesh.py:113-115`). The board config sets `0.01` and `1`
    (`config/F008_CR0CN240319C13/printer.cfg:368-369`), so the setup passes
    `0.01, 1.0`. `PyMoveSplitter` exposes no getsets, so nothing is dumped for it.
- `PyMove` getsets right after `PyMove()` (`init.txt`):
  - `start_pos end_pos axes_d axes_r` are `list` `[0.0, 0.0, 0.0, 0.0]`.
  - `accel` is `99999999.9`.
  - `is_kinematic_move` is `int 0`.
  - The other 13 are `float 0.0`.
  - All 20 are read/write: each has a `__get__` and a `__set__` traceback name
    in the blob.

## Signatures (static: PyMethodDef flags, argname arrays, exported C++ symbols)

No `mymovie` callable has a runtime signature (`surface.txt` shows `(?)`). The
flags come from `cython_tables.py`: `O` is exactly one argument, `NOARGS` none,
`VARARGS` the argname array. Each array is attributed to the function whose
slot refs contain all its names; every attribution is unique (`args` lines vs
`mymovie.refs`). The C++ column is the exported symbol the wrapper's name
points to (`nm -DC --defined-only`). *Inference*: that the wrapper calls it.

| callable | flags | arguments | C++ symbol |
|----------|-------|-----------|------------|
| `Py_move_queue_flush_cal` | VARARGS | `flush_count, lazy` | `move_queue_flush_cal(int, int)` |
| `Py_move_queue_del` | O | 1 | `move_queue_del(int)` |
| `Py_move_queue_add` | O | 1 | `move_queue_add(Move*)` |
| `Py_get_moveq_only_data_buffer` | NOARGS | - | `get_moveq_only_data_buffer()` |
| `Py_set_corexykin_info` | VARARGS | `x_min, x_max, y_min, y_max, z_min, z_max, max_z_velocity, max_z_accel` | `set_corexykin_info(double x8)` |
| `Py_set_extruder_info` | O | 1 | `set_extruder_info(unsigned int)` |
| `Py_fast_convert_to_int` | O | 1 | none |
| `Py_get_monotonic` | NOARGS | - | `get_monotonic()` |
| `Py_estimated_print_time` | VARARGS | `addr, eventtime` | `estimated_print_time(unsigned int, double)` |
| `Py_get_z_factor` | VARARGS | `addr, z_pos` | `get_z_factor(unsigned int, double)` |
| `Py_zmesh_calc_c` | VARARGS | `x, y, zmesh` | `zmesh_calc_c_for_external(double, double, unsigned int)` |
| `Py_set_cur_move_addr` | O | 1 | `li_set_cur_move_addr(unsigned int)` |
| `PyMove()` | tp_new | none | `Move::Move()` |
| `PyMove.limit_speed` | VARARGS | `speed, accel` | `Move::limit_speed(double, double)` |
| `PyMove.calc_junction` | VARARGS | `prev_move, extruder_v2_` | `Move::calc_junction(Move*, double)` |
| `PyMove.set_junction` | VARARGS | `start_v2, cruise_v2, end_v2` | `Move::set_junction(double, double, double)` |
| `PyMove.move_error` | O | 1 | `Move::move_error(char*)` |
| `PyMoveSplitter(...)` | tp_new | `split_delta_z, move_check_distance` | `MoveSplitter::MoveSplitter(double, double)` |
| `PyMoveSplitter.initialize` | VARARGS | `addr, fade_offset` | `MoveSplitter::initialize(unsigned int, double)` |
| `PyMoveSplitter.build_move_and_split` | O | 1 | `MoveSplitter::build_move_and_split(unsigned int)` |
| `PyMoveSplitter.build_move` | O | 1 | `MoveSplitter::build_move(unsigned int)` |
| `PyMoveSplitter.split` | O | 1 | `MoveSplitter::split(unsigned int)` |
| `PyMoveSplitter.split_for_loop` | O | 1 | `MoveSplitter::split_for_loop(unsigned int)` |

Names of `O` arguments are not in the binary. The stock call sites below give
the expressions.

Other exported C++ functions: `isclose(double, double, double, double)`,
`li_get_cur_move_addr()`, `report_errno(char const*)`,
`MoveSplitter::_calc_z_offset(double, double)`,
`MoveSplitter::_set_next_move(double)`. The rodata also names `DelayedMove`
(`Failed to allocate memory for DelayedMove`). Imports beyond CPython and the
C++ runtime: `calloc clock_gettime __errno_location exit floor fmax fmin
__fprintf_chk free malloc memcmp memcpy memmove memset pow __printf_chk puts
sqrt stderr strerror strlen __vsnprintf_chk`.

`__pyx_unpickle_Enum` (surface: `# from View.MemoryView`), the `memoryview`
methods `is_c_contig is_f_contig copy copy_fortran`, and the
`__reduce_cython__` / `__setstate_cython__` pairs of `array`, `Enum`,
`memoryview` and `_memoryviewslice` are Cython's own runtime. The type names
`mymovie.array`, `mymovie.Enum`, `mymovie.memoryview` and
`mymovie._memoryviewslice` are in rodata. They are not stock surface.

## Shared buffers (the C ABI, from the stock callers)

The callers pass raw addresses (`np.ndarray.ctypes.data`, an `int`) of
`float64` buffers with fixed slot layouts. Layouts below are what stock Python
writes and reads; what the C++ does with each slot is in the decode.

| buffer | registered via | layout (stock lines) |
|--------|----------------|----------------------|
| `toolhead.double_array`, 14 x `float64` | `Py_set_cur_move_addr` (`toolhead.py:105-107`) | `[0]` max_accel, `[1]` max_velocity, `[2]` junction_deviation, `[3]` max_accel_to_decel (`:128-144`), `[4:8]` commanded_pos (`:120-123`), `[8:12]` newpos, `[12]` speed (`:513-517`); `[13]` is read back right after `PyMove()`, values `0 1 -1 -2 -3 -4 -5 -6` (`:450-489`, `:524-563`) |
| `extruder.info_array`, 7 x `float64` | `Py_set_extruder_info` (`toolhead.py:178-179`, `:596-597`) | `[0]` heater `info_array_addr_int` (an address stored as a float), `[1]` max_e_velocity, `[2]` max_e_accel, `[3]` max_extrude_ratio, `[4]` nozzle_diameter, `[5]` max_e_dist, `[6]` instant_corner_v (`kinematics/extruder.py:184-186`, `:253-259`) |
| `heaters` `info_array`, 1 x `np.int` | only through the extruder buffer `[0]` | `[0]` can_extrude (`extras/heaters.py:20-22`, `:70`, `:127`) |
| `bed_mesh.move_array`, 13 x `float64` | `Py_get_z_factor`, `PyMoveSplitter.build_move`, `.split_for_loop` (`extras/bed_mesh.py:247`, `:271-273`) | `[0:4]` last_position, `[4:8]` newpos, `[8]` factor, `[9]` fade_start, `[10]` fade_end, `[11]` fade_dist, `[12]` speed (`:91-93`, `:147-149`, `:260-269`); `[4]` is read back, values `0 7 -1 -2` (`:274-282`) |
| `ZMesh.info_array`, 13 x `float64` | `PyMoveSplitter.initialize`, `Py_zmesh_calc_c` (`extras/bed_mesh.py:202`, `:966`) | `[0]` uuid (`reactor.monotonic()`), `[1]` isenable, `[2:4]` mesh_offsets, `[4]` 0/1 flag, `[5:11]` mesh_x_min x_count x_dist y_min y_count y_dist, `[11]` z temperature compensation, `[12]` mesh matrix address (`:824-841`, `:868-869`, `:887-888`) |

*Inference*: `np.int` is the builtin `int`, so the heater buffer is the
platform C long (32-bit on armhf), not `float64`.

## Cross-module contract

Consumers (`command grep` over the whole rootfs for `mymovie`, `PyMoveSplitter`,
`Py_move_queue` and `Py_set_cur_move_addr`; no other blob and no binary outside
klippy has a hit):

| Consumer | Uses | Evidence |
|----------|------|----------|
| `reactor.py:9`, `:107` | `self.monotonic = mymovie.Py_get_monotonic` | source |
| `clocksync.py:7`, `:138`, `:148`, `:155`, `:209` | `Py_fast_convert_to_int(<float expr>)` | source |
| `toolhead.py:11` | import | source |
| `toolhead.py:32`, `:60` | `Py_move_queue_del(len(self.queue))`, `Py_move_queue_del(flush_count)` | source |
| `toolhead.py:52` | `flush_count = Py_move_queue_flush_cal(flush_count, lazy)` | source |
| `toolhead.py:107` | `Py_set_cur_move_addr(self.double_array_ptr_int)` | source |
| `toolhead.py:179`, `:597` | `Py_set_extruder_info(self.extruder.info_array_addr_int)` when the extruder has one | source |
| `toolhead.py:282` | `Py_get_moveq_only_data_buffer()` | source |
| `toolhead.py:448`, `:521` | `move = mymovie.PyMove()` | source |
| `extras/bed_mesh.py:9`, `:113-115` | `PyMoveSplitter(split_delta_z, move_check_distance)` | source |
| `extras/bed_mesh.py:202`, `:204` | `splitter.initialize(mesh.info_array_addr_int, fade_target)`, or `initialize(0, ...)` | source |
| `extras/bed_mesh.py:247` | `Py_get_z_factor(self.move_array_addr_int, newpos[2])` | source |
| `extras/bed_mesh.py:271`, `:273` | `splitter.build_move(addr)`, `splitter.split_for_loop(addr)` | source |
| `extras/bed_mesh.py:966` | `Py_zmesh_calc_c(x, y, self.info_array_addr_int)` | source |
| `kinematics/cartesian.py:8`, `:50-153` (10 sites) | `Py_set_corexykin_info(<8 limits>)` | source |
| `kinematics/corexy.py:8`, `:38-154` (10 sites) | same | source |
| `kinematics/*.py` `check_move`, `kinematics/extruder.py` | `move.limit_speed(...)`, `move.move_error(...)` and the getsets `axes_d end_pos move_d start_pos axes_r accel accel_t cruise_t cruise_v decel_t start_v max_cruise_v2` | source |
| `toolhead.py` | getsets `axes_d end_pos is_kinematic_move min_move_t move_d` | source |

- Never called in the stock tree: `Py_move_queue_add` (only a comment,
  `toolhead.py:70`), `Py_estimated_print_time`, `PyMove.calc_junction`,
  `PyMove.set_junction`, `PyMoveSplitter.build_move_and_split`,
  `PyMoveSplitter.split`.
- `toolhead.py` defines no Python `Move` class (classes: `MoveQueue`,
  `DripModeEndSignal`, `ToolHead`). *Inference*: every `move` the kinematics
  `check_move` receives is a `PyMove`. Whether those paths are still reached does
  not show here.
- `prtouch_v3_wrapper` holds `mymovie` in its namespace (its surface:
  `import mymodule.mymovie as mymovie`). That comes from a star import of
  `toolhead`; its string table has no `mymovie` string and none of this
  module's `Py_*` names (only the CPython API imports `Py_EnterRecursiveCall`,
  `Py_LeaveRecursiveCall`, `Py_GetVersion`).

## Method entry points (Ghidra, image base 0)

Derived with the same rule as `motor_control_wrapper.surface.md`, prefix
`mymovie.`. `VARARGS` methods hold their traceback name in the `pw` itself,
and no callee holds it, so they have no separate `impl`.

| Method | pw | impl |
|--------|----|------|
| `Py_move_queue_flush_cal` | `0x11624` | `0x10c80` |
| `Py_move_queue_del` | `0x10bd0` | `0x10b2c` |
| `Py_move_queue_add` | `0x10ab8` | `0x10a14` |
| `Py_get_moveq_only_data_buffer` | `0x10a10` | `0x109c8` |
| `Py_set_corexykin_info` | `0x11824` | `0x108e4` |
| `Py_set_extruder_info` | `0x10834` | `0x10790` |
| `Py_fast_convert_to_int` | `0x10448` | |
| `Py_get_monotonic` | `0x1078c` | `0x10740` |
| `Py_estimated_print_time` | `0x11f08` | `0x106d8` |
| `Py_get_z_factor` | `0x12150` | `0x10670` |
| `Py_zmesh_calc_c` | `0x1239c` | `0x10600` |
| `Py_set_cur_move_addr` | `0x105a0` | `0x104fc` |
| `PyMove.limit_speed` | `0x126a8` | |
| `PyMove.calc_junction` | `0x1291c` | |
| `PyMove.set_junction` | `0x12b98` | |
| `PyMove.move_error` | `0xecac` | |
| `PyMove.__reduce_cython__` | `0x15214` | `0x151a4` |
| `PyMove.__setstate_cython__` | `0x15288` | `0x15218` |
| `PyMoveSplitter.initialize` | `0x12ec8` | |
| `PyMoveSplitter.build_move_and_split` | `0xeba0` | |
| `PyMoveSplitter.build_move` | `0xeb04` | |
| `PyMoveSplitter.split` | `0xea68` | |
| `PyMoveSplitter.split_for_loop` | `0xe9cc` | |
| `PyMoveSplitter.__reduce_cython__` | `0x152fc` | `0x1528c` |
| `PyMoveSplitter.__setstate_cython__` | `0x15370` | `0x15300` |

The constructors (`tp_new`, `PyMoveSplitter.__cinit__`) and the 40 getset
accessors are not PyMethodDef entries, so they are not in this map. Their argname
array `0x33a5c` has no code ref that either tool resolves: Cython loads
it PC-relatively, and r2 finds only its `.rel.dyn` entry at `0x5908`. The
runtime checks above attribute it instead.

## What the surface does not show

- What `Move::Move()` reads from the 14-double buffer, and what it writes to
  `[13]`. *Inference*: `[13]` is a status code, since the caller switches on it
  right after construction.
- The move-queue lifecycle: `Py_move_queue_flush_cal`, `Py_move_queue_del`,
  `Py_get_moveq_only_data_buffer`.
- `MoveSplitter`'s results in `move_array[4]` (`0 7 -1 -2`).
- Whether `kinematics` `check_move` is reached at all, given that
  `Move::Move()` runs on the C++ side.
- `Py_fast_convert_to_int` rounding and range (no C++ symbol; pure Cython).
- Everything here is motion: only a printer can confirm it, the whole
  module.
