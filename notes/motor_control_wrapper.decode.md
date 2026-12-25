# motor_control_wrapper: behaviour

You need this page when you check or change the source of `motor_control_wrapper`: every method, with the evidence. What the
module does is on [Motors](../docs/motors.md).

Stock `1.1.7.0`, `extras/motor_control_wrapper.cpython-39.so` (Cython 0.29.21, `language_level=2`,
`notes/cython_build.md`). Inputs from the surface: `motor_control_wrapper.surface.{txt,md}`,
`motor_control_wrapper.init*.txt`. Claims marked *inference* are not established and must not be cited as stock behaviour.

The pseudo-Python below, method by method, is what was read. The finished module is
`klipper/modules/motor_control_wrapper.py`: where the two differ, the module is right.

**Wall rule.** This module commands the X, Y, Z, Z1 and E closed-loop motor boards. Every path that sends a motor frame which moves,
enables, disables, changes a control or stall mode, writes a parameter, reboots or re-addresses a board, or runs motion G-code, is decoded
here but stays *needs live confirmation*. No guard is reasoned away. The scenarios only stub; nothing in this decode moved hardware.

## Evidence and commands

Run from the repo root, bash:

```bash
OUT=~/k2-notes/mcw
GCC='GCC compiler not found. Skipping compilation.'
B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/motor_control_wrapper.cpython-39.so
mkdir -p $OUT/decomp $OUT/g1
python3 tools/decompile/cython_tables.py $B > $OUT/mcw.tables
/opt/ghidra/support/analyzeHeadless $OUT/g1 ghidra -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonDecompile.java $OUT/mcw.tables $OUT/decomp extras.motor_control_wrapper 3600 -deleteProject
python3 tools/decompile/cython_module_lines.py $B 0x10168 0x9000   # module_exec's lines past Ghidra's stop
arm-none-eabi-objdump -d $B > $OUT/mcw.objdump.txt                # Contains ops (r2)
tests/harness/run.sh tests/harness/drive.py motor_control_wrapper stock tests/klipper/motor_control_wrapper_scenarios.py \
  2>$OUT/drive.stock.cpu | grep -vxF "$GCC" > tests/recorded/motor_control_wrapper.drive.txt
```

- **D** (static): `$OUT/decomp/Motor_Control.<method>.c`, one file per method, every function
  headed by its entry address and the Python lines its error branches report; each error
  branch is annotated `/* py N */`. Citations read `D <function>@<entry> py N`. The full output
  (152,613 lines) stays outside the repo; short excerpts are quoted here.
- **S** (runtime, wins over D): `motor_control_wrapper.drive.txt`, the scenarios of
  `tests/klipper/motor_control_wrapper_scenarios.py` run against the genuine blob. Citations read
  `S <scenario name>`.
- **V**: the stock code objects' `co_varnames`, `co_firstlineno`, `co_argcount` and
  `__defaults__` for every method of `Motor_Control`, captured with a one-off probe through
  `tests/harness/run.sh` (`$OUT/varnames.txt`). Nested functions and lambdas have no code object
  until their enclosing method runs, so they are not in it.
- **A** (static, raw): an r2 linear disassembly, where Ghidra's flow analysis stops (below).
- Leads, never evidence: notes on an
  older firmware; `grant0013/k2-reverse-engineering` at commit
  `4c429a7f6b0f0107b541d7f42bcf92d6f172974a`, fetched 2026-10-01, GPL-3.0, read for frame
  fields only and not copied; a start in the emulated printer (`tests/emulator/README.md`) with no motor
  boards attached.

Line numbers in the pseudo-Python come from `AddTraceback`'s `py_line` argument. A number in
parentheses is inferred from the gap between reported lines: a statement that cannot fail
(`else:`, `try:`, `return <local>`, a constant assignment, `break`) reports none.

## The tools (proof of method)

- The decompile cited here is `CythonDecompile.java`'s with the retry option at 3600 s, which
  `motor_init` needs: its first attempt of 120 s times out. Two runs are byte-identical, 122
  files. The helpers it names are listed in `cython_build.md`, "Cython runtime helpers in the
  decompile".
- Entry check against the surface entry map (`surface.md`): every impl address and every
  non-trivial pw address matches. The 23 rows whose pw has no file of its own are
  two-instruction trampolines into the mapped impl, checked in the bytes: 22 bare `b <impl>`
  (the 21 lambdas, `stats_query_string.decorator`, `motor_init.init_system_params`,
  `_run_script_stats.run`) and `mov r0, r1; b 0x6c1ac` for `extruder_motor_err_state_query`.
- Impl parameters: GCC dropped unused parameters (Cython's `__pyx_self`, and `self` where the
  body does not use it), so an impl's `param_1` is its first *used* argument. The pw's call to
  the impl gives the mapping (`pw_Motor_Control_bytes_to_int` calls
  `Motor_Control_bytes_to_int(local_20, local_1c)` with `bytes_obj`, `is_data_obj`).
- `*(__DT_PLTGOT + 0x250)` is `Py_False` and `+ 0x268` is `Py_True`: `DT_PLTGOT` is `0x11cd38`
  (`readelf -d`), and the GOT slots `0x11cf88`/`0x11cfa0` carry the `_Py_FalseStruct` /
  `_Py_TrueStruct` relocations (`r2 ir`).
- Module constants: tuple legends were decompiled before the int labels existed and show raw
  `DAT_` addresses. `$OUT/constants.txt` maps the `__pyx_int_*` / `__pyx_float_*` slots to their
  values, read from the stores in the constant-initialisation function (`0xe5ec`-`0xffe0`, 296
  slots, no address twice; VFP immediates taken from `arm-none-eabi-objdump`, because r2 prints
  them truncated, e.g. `5` for `0.5`); e.g. `DAT_00125508` = `0`, `DAT_00125514` = `4`,
  `DAT_00125520` = `0.4`, matching the surface defaults of `overcurrent_switch`, `retries`,
  `cut_pos_offset`. The stores past `0xffe0` use another base and are left out.
  `DAT_00125538` is `-1` (S `motor_sys_param/extruder_read`: `('ID', DAT_00125538)` arrives as
  `get_int('ID', -1, minval=-1, ..)`); `0x1255f0` is the empty tuple (`PyTuple_New(0)`,
  `_module.c:78`); `0x1264b4` = `-999` is a lead, not seen in S.
- `module_exec`: Ghidra's decompile stops at a literal pool (`0x126ec`, "Could not recover
  jumptable"), so D's module-level lines end at 760. Each error stub loads the C line from the
  pool and the Python line as an immediate into `r7` (`ldr r6, [<cline>]; movw r7, <py>; b
  <handler>`). `tools/decompile/cython_module_lines.py` collects those immediates from an r2
  linear disassembly of `module_exec` (`0x10168`, `0x9000` bytes; the stubs lie in
  `0x10310-0x17680`, and a `0xb000` window finds no more). It reproduces D's 71 lines up to
  760 exactly and gives the 88 class-body lines after it (the `py_line` map).
- `Contains` call sites: the helper rule prints `Contains(item, seq)` and hides the third
  argument of `__Pyx_PySequence_ContainsTF(item, seq, eq)`, 2 (`Py_EQ`) for `in` and 3 (`Py_NE`)
  for `not in`. Each of the 29 `bl 0x186f0` in the objdump (decomp4's 29 `Contains(` calls) is
  preceded by `mov r2, #2` or `#3`; the py line is the error stub's after the call's `blt`.
  Where one line holds two sites (`'1' in X and X not in Y`), the op-2 site loads `r0` from the
  constant slot `[rX, #-3616]` (`k_1`, `'1'`) with `X` in `r1`, and the op-3 site passes the
  same `X` as `r0`. `set_motor_pin`'s three sites lie below its entry `0xfebe0` (its blocks are
  laid out before the entry). All 29 match the pseudo-Python:

  | site | method | py | r2 | test | verdict |
  |---|---|---|---|---|---|
  | `0x56b7c` | `motor_auto_check_protection` | 1895 | 2 | `'1' in error_code` | match |
  | `0x56bfc` | `motor_auto_check_protection` | 1895 | 3 | `error_code not in self.motor_error_code[..]` | match |
  | `0x56d78` | `motor_auto_check_protection` | 1901 | 2 | `'1' in warning_code` | match |
  | `0x56dfc` | `motor_auto_check_protection` | 1901 | 3 | `warning_code not in self.motor_warning_code[..]` | match |
  | `0x5bcd8` | `motor_check_protection_after_home` | 1832 | 2 | `'1' in error_code` | match |
  | `0x5bd28` | `motor_check_protection_after_home` | 1832 | 3 | `error_code not in self.motor_error_code[num]` | match |
  | `0x5be98` | `motor_check_protection_after_home` | 1838 | 2 | `'1' in warning_code` | match |
  | `0x5bee0` | `motor_check_protection_after_home` | 1838 | 3 | `warning_code not in self.motor_warning_code[num]` | match |
  | `0x66ff8` | `validate_param_type_params` | 1535 | 3 | `param_type not in MOTOR_PARAM_TYPE` | match |
  | `0x679ac` | `validate_id_params` | 1521 | 3 | `params_id not in MOTOR_IDS` | match |
  | `0x683c0` | `validate_data_params` | 1507 | 3 | `data not in MOTOR_DATAS` | match |
  | `0x68dfc` | `validate_num_params` | 1493 | 3 | `num not in MOTOR_NUMS` | match |
  | `0x6d6d0` | `extruder_motor_err_state_query` | 1289 | 2 | `'1' in error_code` | match |
  | `0x6d764` | `extruder_motor_err_state_query` | 1289 | 3 | `error_code not in self.motor_error_code[..]` | match |
  | `0x6d908` | `extruder_motor_err_state_query` | 1301 | 2 | `'1' in warning_code` | match |
  | `0x6d9a0` | `extruder_motor_err_state_query` | 1301 | 3 | `warning_code not in self.motor_warning_code[..]` | match |
  | `0xc7a2c` | `data_pack_extruder` | 241 | 2 | `id_params_type in bytes_2` | match |
  | `0xc7bc0` | `data_pack_extruder` | 244 | 2 | `id_params_type in bytes_4` | match |
  | `0xc7f54` | `data_pack_extruder` | 247 | 2 | `id_params_type in bytes_4` | match |
  | `0xc80f8` | `data_pack_extruder` | 250 | 2 | `id_params_type in bytes_4` | match |
  | `0xd71c4` | `check_protection_code` | 1410 | 2 | `'1' in error_code` | match |
  | `0xd71f0` | `check_protection_code` | 1419 | 2 | `'1' in warning_code` | match |
  | `0xd7280` | `check_protection_code` | 1419 | 3 | `warning_code not in self.motor_warning_code[..]` | match |
  | `0xd80dc` | `check_protection_code` | 1441 | 2 | `cur_obj in MOTOR_NUM[2:]` | match |
  | `0xd8510` | `check_protection_code` | 1410 | 3 | `error_code not in self.motor_error_code[..]` | match |
  | `0xe2958` | `motor_check_cut_pos` | 2592 | 3 | `'xy' not in <homed_axes>` | match |
  | `0xfabe8` | `set_motor_pin` | 3151 | 2 | `'e' in self.motor_closed_loop` | match |
  | `0xfbb9c` | `set_motor_pin` | 3135 | 3 | `'e' not in connect_fail_objs` | match |
  | `0xfc1e8` | `set_motor_pin` | 3143 | 3 | `motor_model.get(str(motor_addr_num)) not in connect_fail_objs` | match |
- `tests/harness/drive.py` gained the `sections` scenario key (`645422f`): `Motor_Control.__init__`
  reads `config.getsection('stepper_x' / 'stepper_y').getfloat('position_min')` with no
  default, so a scenario needs those sections in the same config file.
- Scenario inputs are stock's own collaborators where the decode depends on them:
  `gcode.GCodeCommand` with parameters parsed as stock's `_get_extended_params`
  (`gcode.py:494-499`), and stock's `auto_addr_wrapper.AutoAddrWrapper` for `data_pack`.
  Everything else is a recording stub.
- Determinism: two runs, and runs with `K2_HASHSEED=1` and `12345`, are byte-identical.

## Module level (D `_module.c` `module_exec`, A)

```
1   import struct
2   import logging
3   import time
4   import math
5   import types
6   import mcu
7   import math
8   from typing import Tuple
9   from numbers import Number
10  from collections import defaultdict
12  from extras.box_wrapper import ParseData, TIMEOUT_MAX, TIMEOUT_LONG_TIME
14  Motor_cmd = {
15      'reboot': b'\x01', 'encoder_calibrate_official': b'\x03', ... (19 entries)
(..) }
36  Motor_Addr = {
37      '0': b'\x80', ... '8': b'\x88', '9': b'\xff' }
49  ERR_CODE_TO_UNION = {
50      1: ('<ii', ('upper_encoder_pulse', 'lower_encoder_pulse')), ... }
62  NO_ERR_CODE_TO_GET = {'pos_fdb': 5, 'spd_fdb': 6, 'id_fdb': 7, 'iq_fdb': 8}
64  motor_error_dict = {
65      '0': ['key781', 'ERR_NUM_ENCODER_MUTATION', '编码器跳变'],
..      (one entry per line)
78      '13': [...] }
81  motor_warning_dict = {
82      '0': ['key795', 'ERR_NUM_COMMUNICATION_ERR', '通讯错误'],
83      '1': [...],
84      '2': [...] }
87  TIMEOUT_SHORT_TIME_MS = 50
88  TIMEOUT_LONG_TIME_MS = 2000
89  TIMEOUT_LONGER_TIME_MS = 60000
91  MOTOR_NUM = [1, 2, 3, 4]
92  MOTOR_NUM_TO_NAME = {1: 'x', 2: 'y', 3: 'z', 4: 'z1', 5: 'e'}
93  MOTOR_NUM_TO_IO_ADDR = {1: '1', 2: '2', 3: '3', 4: '4', 5: '5'}
94  MOTOR_NAME_TO_NUM = {'x': 1, 'y': 2, 'z': 3, 'z1': 4, 'e': 5}
96  key_cut_filament_err = '!! {"code":"key854", ...}'
97  key_cut_pos_err = '!! {"code":"key855", "msg":"cut position error", "values": [%.2f, %.2f, %.2f]}'
98  key_cutter_not_exist = '!! {"code":"key866", ...}'
101 class Motor_Control(object):
```

Values: `motor_control_wrapper.surface.txt:1-29` (runtime). Evidence:
- `FUN_0001fa80(n_<module>, 0)` (`__Pyx_Import`) and the module-dict store report py 1-7 in
  order; `math` is imported twice (py 4 and py 7), a stock quirk with no effect.
- py 8-10: `from typing import Tuple`, `from numbers import Number`,
  `from collections import defaultdict` (import with a one-name fromlist, then
  `ImportFrom`).
- py 12: one import of `k_extras_box_wrapper` (`'extras.box_wrapper'`) with the fromlist
  `(ParseData, TIMEOUT_MAX, TIMEOUT_LONG_TIME)`, then three stores. So `TIMEOUT_MAX` (3600) and
  `TIMEOUT_LONG_TIME` (150) are box's, imported (the surface page had it otherwise). Loading
  this module imports `extras.box_wrapper`; under `language_level=2` the import helper tries
  `extras.extras.box_wrapper` first (`cython_build.md`: `import x` inside package `extras`).
- Each dict display reports one line for its store and one for all its items: `Motor_cmd`
  store py 14, its 19 items py 15 (`_PyDict_NewPresized(0x13)`); `Motor_Addr` 36/37;
  `ERR_CODE_TO_UNION` 49/50; `NO_ERR_CODE_TO_GET` 62. The source layout of their entries is
  not recoverable. `motor_error_dict` and `motor_warning_dict` report one line per entry (65-78,
  82-84), so those entries sit one per line.
- Lines 11, 13, 16-35, 38-48, 51-61, 63, 79-80, 85-86, 90, 95, 99-100 report nothing (blank,
  comment, or a continuation of a display above).

## Motor_Control - helpers

### `bytes_to_int(self, bytes_obj, is_data_obj=False)` - pw `0x1e8c0`, impl `0x1e658`, lines 212-214

```
213 result = [int.from_bytes(bytes_obj, byteorder='big')] if is_data_obj else int.from_bytes(bytes_obj, byteorder='big')
(214) return result
```

- D `@0001e658`: `IsTrue(is_data_obj)` py 213, then on each arm
  `GetAttrStr(&PyLong_Type, n_from_bytes)` called with `(bytes_obj,)` and `{byteorder: 'big'}`;
  the true arm wraps the result in `PyList_New(1)`. One statement on line 213 assigns the local
  `result` (V: `co_varnames` holds `result`; the `Py_XDECREF(NULL)` / `Py_INCREF` pair is the
  store), returned at (214).
- S `/int` `258`, `/data_obj` `[258]`, `/empty` `0`, `/empty_data_obj` `[0]`.
  **Confidence: high.**

### `data_pack(self, addr, cmd, data)` - pw `0xa0268`, impl `0x9f9bc`, lines 215-227

```
216 auto_addr = self.printer.lookup_object('auto_addr')
217 package = auto_addr.data_pack(addr, cmd, data)
218 data_send = bytes([package.head]) + \
219             bytes([package.slave_addr]) + \
220             bytes([package.length]) + \
221             bytes([package.status]) + \
222             bytes([package.function_code]) + \
223             bytes(int(x) for x in package.data) + \
224             bytes([package.crc])
(225) return data_send
```

- D `@0009f9bc`: `lookup_object(n_auto_addr)` py 216; `auto_addr.data_pack(addr, cmd, data)`
  positional py 217; each `bytes([package.<field>])` (`PyList_New(1)` + `CallOneArg(&PyBytes_Type)`)
  reports its own line 218-224, each `PyNumber_Add` the line before. `package` lives in the
  closure scope (`FUN_0001a674` allocates it, `a0 + 8` is the cell) because the genexpr reads it.
- `data_pack.genexpr` (impl `0x1ecd0`, py 223): iterates `package.data`, `PyNumber_Long` per item.
  The loop variable's name is not in the binary; `x` is a placeholder. Under `language_level=2`
  the outermost iterable (`package.data`) is evaluated at the generator's first `next()`, not at
  its creation (`cython_build.md`: generator expression's outermost iterable); here `bytes()`
  consumes it at once, so the difference is not observable.
- `auto_addr.data_pack` is stock open source (`extras/auto_addr_wrapper.py:453-457`): a
  `DataPackage(0xF7, addr, len(data) + 3, 0x00, cmd, data, crc)` with
  `crc = crc8(length, status, cmd, *data)` (`:298-313`). So `data_pack` returns the whole frame
  `f7 addr len 00 cmd data.. crc`, head and CRC included.
- S `/reboot_e` `b'\xf7\x85\x04\x00\x01\x00M'`, `/no_data`, `/multi_byte`.
- Callers: the extruder (motor 5) paths, which send the frame through `cmd_transparent_send`
  (transport, below). **Confidence: high.**

### `data_pack_extruder(self, addr, cmd, data, id_params_type='')` - pw `0xcab94`, impl `0xc7440`, lines 228-272

```
(229) float_obj = None
230 if id_params_type == 'float':
(231)   ...
232     float_obj = data[-1]
233     data[-1] = int(data[-1])
234 auto_addr = self.printer.lookup_object('auto_addr')
235 package = auto_addr.data_pack(addr, cmd, data)
238 bytes_2 = ['uint16_t', 'int16_t']
239 bytes_4 = ['uint32_t', 'int32_t']
240 new_data = []
241 if id_params_type in bytes_2 and len(bytes([data[-1]])) == 1:
242     package.length += 1
243     new_data = package.data[-1].to_bytes(2, byteorder='little')
244 elif id_params_type in bytes_4 and len(bytes([data[-1]])) == 1:
245     package.length += 3
246     new_data = package.data[-1].to_bytes(4, byteorder='big')
247 elif id_params_type in bytes_4 and len(bytes([data[-1]])) == 2:
248     package.length += 2
249     new_data = package.data[-1].to_bytes(4, byteorder='big')
250 elif id_params_type in bytes_4 and len(bytes([data[-1]])) == 3:
251     package.length += 1
252     new_data = package.data[-1].to_bytes(4, byteorder='big')
253 elif id_params_type == 'float':
254     package.length += 3
255     new_data = struct.pack('f', float(float_obj))
257 if id_params_type == 'float' and float_obj is not None:
258     package.data[-1] = float_obj
259 data_send = bytes([package.head]) + \
260             bytes([package.slave_addr]) + \
261             bytes([package.length]) + \
262             bytes([package.status]) + \
263             bytes([package.function_code]) + \
264             bytes(int(x) for x in package.data[:-1]) + \
265             new_data + \
266             bytes([package.crc])
267 import chelper
268 ffi_main, ffi_lib = chelper.get_ffi()
269 crc = ffi_lib.msgblock_485_crc8(data_send[2:-1], len(data_send[2:-1]))
270 logging.info('data_send[2:-1]:%s len:%s crc:%s bytes_crc:%s' % (str(data_send[2:-1]), len(data_send[2:-1]), crc, bytes([crc])))
271 result = data_send[:-1] + bytes([crc])
(272) return result
```

- D `@000c7440`: `PyUnicode_Equals(id_params_type, n_float, 2)` py 230 and 253, 257;
  `data[-1]` (`FUN_0002002c(data, -1, 1)`) py 232, then `int(data[-1])` (`PyNumber_Long`) stored
  back with `FUN_0001eae4(data, ..)`, which is `__Pyx_SetItemInt(list, -1, v)` (its list fast
  path writes `ob_item[size - 1]`, r2 at `0x1eae4`) py 233; the two list literals py 238-239,
  `[]` py 240; each arm is `Contains(id_params_type, <list>)` then `bytes([data[-1]])`
  (`PyList_New(1)` + `PyBytes_Type`) and its `len` compared with `1`, `1`, `2`, `3` (py 241, 244,
  247, 250), `package.length += N` (`PyInt_AddObjC`, in place, `SetAttrStr`), `to_bytes` with
  `tuple_00125544` = `(2,)` / `tuple_00125548` = `(4,)` and `byteorder`; `struct.pack(n_f,
  float(..))` py 255; py 257 tests `float` and `float_obj is not None`; py 258 is
  `__Pyx_SetItemInt(package.data, -1, float_obj)`. The genexpr (impl `0x1d620`) iterates
  `package.data` sliced with a cached `[:-1]` (`PyObject_GetSlice(.., 0, -1, ..)`); the loop variable
  name is not in the binary. `import chelper` inside the function py 267; tuple unpacking of
  `get_ffi()` py 268. Line 229 (`float_obj = None`, the `local_40 = None` before the first
  test), 231, 236-237, 256 report nothing; each `+` reports the line of its left operand.
- S (`motor_sys_param/extruder_*`, arguments as `motor_extruder_sys_param` passes them,
  `data = [<DATA>, <ID>, <value>]`):
  - `write_float`: `data_pack(129, 6, [1, 70, 300])`, then the frame
    `f7 81 09 00 06 01 46 <00 00 96 43> 8f`: the value goes out as 4 float bytes, `LEN` 9, the
    CRC recomputed by `msgblock_485_crc8` over `data_send[2:-1]`.
  - `write_float_equal_to_id`, `write_float_equal_to_data`: the last element is the one
    dropped, whatever its value (the `[:-1]` slice).
  - `write_uint16_small` / `write_int16_small` (`100`): `LEN` 7, `64 00` (little-endian);
    `write_uint32_small` / `write_int32_small`: `LEN` 9, `00 00 00 64` (big-endian).
  - `write_uint16`, `write_uint32`, `write_int16`, `write_int16_negative` (`300`, `-300`, `-1`):
    `ValueError: bytes must be in range(0, 256)` at line 241 (traceback through a one-off
    probe): `bytes([data[-1]])` raises before the length test.
  - `default_type` (`id_params_type=''`): no arm matches, `new_data` stays `[]`, and
    `bytes + []` raises `TypeError: can't concat list to bytes` at line 264.
- So on the extruder path a typed write works only for a value in 0..255 (one byte), and the
  arms at 247 and 250 can never run: `len(bytes([x]))` is 1 whenever it does not raise. A float
  write works for any value. *Inference* on intent: the test was meant to measure the value's
  byte length. Recorded in `notes/issues/motor_control_wrapper.md`.
- `auto_addr.data_pack` computes a CRC over the unconverted list; it is discarded and replaced
  by the `msgblock_485_crc8` CRC at line 271. The
  `msgblock_485_crc8` FFI call takes the bytes object and its length (layer 0).
- **Confidence: high** (D + S on every arm, the dead arms by construction).

### `validate_num_params(self, gcmd)` - pw `0x694fc`, impl `0x68c7c`, lines 1488-1501

```
1489 MOTOR_NUMS = [i for i in range(10)]
(1490) num = None
(1491) try:
1492     num = gcmd.get_int('NUM', None, minval=0, maxval=10)
1493     if num is None or num not in MOTOR_NUMS:
1494         gcmd.respond_info('NUM:%s must be in %s' % (num, str(MOTOR_NUMS)))
(1495)       return False
(....)   return True
1498 except Exception as err:
1499     logging.exception(err)
1500     gcmd.respond_info('NUM:%s must be in %s' % (num, str(MOTOR_NUMS)))
(1501)   return False
```

### `validate_data_params(self, gcmd)` - pw `0x68ad0`, impl `0x68268`, lines 1503-1515

```
1504 MOTOR_DATAS = [i for i in range(16)]
(1505) try:
1506     data = gcmd.get_int('DATA', None, minval=0, maxval=15)
1507     if data is None or data not in MOTOR_DATAS:
1508         gcmd.respond_info('DATA must be in %s' % str(MOTOR_DATAS))
(1509)       return False
(....)   return True
1512 except Exception as err:
1513     logging.exception(err)
1514     gcmd.respond_info('DATA must be in %s' % str(MOTOR_DATAS))
(1515)   return False
```

### `validate_id_params(self, gcmd)` - pw `0x680bc`, impl `0x67854`, lines 1517-1529

```
1518 MOTOR_IDS = [i for i in range(512)]
(1519) try:
1520     params_id = gcmd.get_int('ID', None, minval=0, maxval=512)
1521     if params_id is None or params_id not in MOTOR_IDS:
1522         gcmd.respond_info('ID must be in %s' % str(MOTOR_IDS))
(1523)       return False
(....)   return True
1526 except Exception as err:
1527     logging.exception(err)
1528     gcmd.respond_info('ID must be in %s' % str(MOTOR_IDS))
(1529)   return False
```

### `validate_param_type_params(self, gcmd)` - pw `0x676ac`, impl `0x66ea8`, lines 1531-1543

```
1532 MOTOR_PARAM_TYPE = ['float', 'int16_t', 'int32_t', 'uint16_t', 'uint32_t']
(1533) try:
1534     param_type = gcmd.get('PARAMS_TYPE', None)
1535     if param_type is None or param_type not in MOTOR_PARAM_TYPE:
1536         gcmd.respond_info('PARAMS_TYPE must be in %s' % str(MOTOR_PARAM_TYPE))
(1537)       return False
(....)   return True
1540 except Exception as err:
1541     logging.exception(err)
1542     gcmd.respond_info('PARAMS_TYPE must be in %s' % str(MOTOR_PARAM_TYPE))
(1543)   return False
```

### `validate_param(self, gcmd)` - pw `0x66cfc`, impl `0x66740`, lines 1545-1556

```
(1546) try:
1547     param_type = gcmd.get('PARAMS', None)
(1548)   if param_type is None:
1549         gcmd.respond_info('PARAMS is None')
(1550)       return False
(1551)   return True
1553 except Exception as err:
1554     logging.exception(err)
1555     gcmd.respond_info('PARAMS is None')
(1556)   return False
```

Evidence for the five validators:
- D: the list is built by a counted loop appending `PyLong_FromLong(i)` (`while (i != 10)`,
  `0x10`, `0x200`), so a list comprehension; its variable `i` is in V `co_varnames` because a
  comprehension variable leaks at `language_level=2` (`cython_build.md`: list comprehension
  variable). `validate_param_type_params` builds a 5-item list literal instead.
- D: `get_int` / `get` with the tuple `('NUM', None)` (and `DATA`, `ID`, `PARAMS_TYPE`,
  `PARAMS`) plus `minval`/`maxval` keywords; one respond site per arm, so the `None` test and the
  membership test are one `or` condition. The `None` and `not in` checks cannot fail and report
  the `if` line. The format argument is `(num, str(MOTOR_NUMS))` for `NUM`, and a single
  `str(...)` for the others (no tuple is built; `__Pyx_PyUnicode_FormatSafe`).
- D: only `validate_num_params` assigns `num = None` before `try` (`a0_01 = &_Py_NoneStruct`
  ahead of `ExceptionSave`), which is why its except arm can print `NUM:None`. The
  `return True` lines and an `else:` between the arms are inferred from the gaps (3 lines in
  each; *inference* for which of `(....)` holds `else:`).
- D: `return True` / `return False` read `*(__DT_PLTGOT + 0x268)` / `+ 0x250` (above).
- S: `validate_num_params/{missing,0,1,9,10,11,negative,not_int,getter_raises}`,
  `validate_data_params/{missing,0,15,16,not_int,getter_raises}`,
  `validate_id_params/{missing,0,511,512,513,not_int,getter_raises}`,
  `validate_param_type_params/{missing,float,uint16_t,int32_t,upper_case,unknown,getter_raises}`,
  `validate_param/{missing,value,getter_raises}`.
- Edges, all S:
  - `NUM=10` passes `get_int` (`maxval=10`) but is not in `range(10)`: rejected. `ID=512`
    likewise. `DATA=15` is accepted (`range(16)`).
  - Creality's `GCodeCommand.get` does not raise on a parse or range error; it returns
    `self.warning(...)`, i.e. `None` (`gcode.py:97-117`). So `NUM=11`, `NUM=-1` and `NUM=x`
    arrive as `None` and get the `None` message, and the `except` arms are unreachable from a
    G-code line. They are driven once each with a getter raising `gcode.CommandError`
    (`/getter_raises`): `logging.exception(err)` with the exception, then the same reply.
  - `PARAMS_TYPE` is case-sensitive (`FLOAT` is rejected); stock's extended-parameter parser
    keeps values as typed (`gcode.py:496-497`). `PARAMS` is only tested for presence.
- **Confidence: high** for all five.

## Motor_Control - transport

Two paths carry motor frames:

- **Motors 1-4 (x, y, z, z1)**: `self.box_action.motor_send_data(addr, cmd, timeout, ...)`,
  box's RS485 sender (`box_wrapper` `BoxAction.motor_send_data(self, addr, cmd, timeout,
  state=b'\x00', data=b'', retries_en=True)`, `box_wrapper.surface.txt:179`), on box's
  `serial_485` bus, `/dev/ttyS5` on the stock board. Decoded below from box's blob.
- **Motor 5 (e)**: through the nozzle MCU. `self.data_pack(addr, cmd, data)` or
  `self.data_pack_extruder(...)` builds the whole frame `f7 addr len 00 cmd data.. crc`, and
  `self.cmd_transparent_send.send([self.oid, frame, TIMEOUT_LONG_TIME_MS])` sends it with the
  MCU command `transparent_send oid=%c write=%*s timeout_ms=%u`, answered by
  `transparent_response oid=%c read=%*s`. The MCU forwards `write` on its own UART and
  returns what the motor board answers in `read` (*inference* from the command names and the
  live boot, where the firmware answered a broadcast with an empty `read`; the MCU side is
  layer 0).
- `cmd_transparent_send` is created with `extruder_transparent=True`, which makes stock
  `mcu.CommandQueryWrapper` use Creality's `ExtruderRetryAsyncCommand` (`mcu.py:493-524`,
  `:539-540`): it sends once (`raw_send_wait_ack`), never resends (`IS_RESEND = False`), and
  waits up to `TIMEOUT_TIME = 60.0` s for the response, polling every 0.5 s; then it raises
  `printer.command_error` with `key294 "ExtruderRetryAsyncCommand Timeout on wait for '<oid>'
  response"`. So every extruder exchange can block its caller for up to 60 s.
  `timeout_ms=2000` (`TIMEOUT_LONG_TIME_MS`) is a field of the MCU command, the MCU's own wait.

### Box's `BoxAction.motor_send_data(self, addr, cmd, timeout, state=b'\x00', data=b'', retries_en=True)` - box_wrapper pw `0x190684`, impl `0x18fab0`, box lines 1665-1676

Decoded from box's blob (`CythonDecompile.java` on `box_wrapper`), because
every motor 1-4 frame of this module goes through it. The method is described in
`box_wrapper.decode.md`; this is the contract this module relies on.

```
1667 if len(data) == 0:
1668     data_send = addr + self.parse.parse_num_to_byte(len(cmd) + 2) + state + cmd
(1669) else:
1670     data_send = addr + self.parse.parse_num_to_byte(len(cmd) + len(data) + 2) + state + cmd + data
1671 logging.info('data_send: %s' % data_send)
1672 gcode = self.printer.lookup_object('gcode')
1673 params = self._serial.cmd_send_data_with_response(data_send, timeout, retries_en=retries_en)
1674 gcode.respond_info('data_send:%s recv_result:%s' % (str(data_send), str(params)))
1675 return params or b''
```

- D box `@0018fab0`: `PyObject_Size(data)` py 1667, zero selects the 1668 arm;
  `PyLong_FromSsize_t(len(cmd) + 2)` / `(len(cmd) + len(data) + 2)` into
  `self.parse.parse_num_to_byte` and the `PyNumber_Add` chain `addr + .. + state + cmd [+ data]`
  py 1668 / 1670; `'data_send: %s'` py 1671; `lookup_object(n_gcode)` py 1672;
  `cmd_send_data_with_response((data_send, timeout), {retries_en: retries_en})` py 1673; the
  reply py 1674; py 1675 returns the reply or `b''`. Confirmed by the box decode and its
  scenarios (`tests/klipper/box_wrapper_scenarios_g3.py`), which number the `else:` as
  the inferred (1669) and name the local `params` (taken here); this module's scenarios therefore feed mcw
  `b''` where no board answers (`through_box` at the end of the scenario file).
- So the bus frame is `ADDR LEN STATE CMD DATA..` with `LEN = len(cmd) + len(data) + 2`,
  i.e. `len(data) + 3` for a one-byte command; serial_485 adds the head `f7` and the CRC below
  it (`serial_485_wrapper.decode.md`). The live boot's `ff 04 00 0e 01` and
  `8x 04 00 0e 02` are exactly this layout (`tests/emulator/README.md` has how to make one).
- serial_485's `cmd_send_data_with_response` returns the reply frame `params['#msg']`, head
  included, or `None` after the wait (`serial_485_wrapper.decode.md`); its `get_response` sends
  once when `retries_en` is false and waits `timeout`, or 1 s when `timeout >= TIMEOUT_MAX`.
  This module's callers therefore choose the per-frame wait: `MOTOR_READ_ADDR` passes 0.05 s
  (one send, about 50 ms, the live discovery's timeouts), the sys-parameter reads pass
  `TIMEOUT_MAX` (one send, 1 s, the live readout's "about 1 s each").
- Every motor 1-4 exchange answers `data_send:.. recv_result:..` on the G-code console
  (line 1674), including every boot-time parameter read.
- `addr`, `cmd` and `data` must be `bytes` (concatenation); this module passes the
  `Motor_Addr` / `Motor_cmd` values and byte strings.
- Not driven here: box's side is box_wrapper's behaviour (above). This module's scenarios stub
  `box.box_action.motor_send_data` with reply frames built with stock's own CRC, `b''` for no
  answer. `self._serial` of box is `None` until box's `find_objs` runs on `klippy:ready`, so a
  motor frame before that raises `AttributeError`.

### `transparent_send_gcmd(self, gcmd)` - pw `0x9f808`, impl `0x9de44`, lines 274-292

The `TRANSPARENT_SEND` command (no help text).

```
275 mycmd = gcmd.get('DATA', '')
277 byte_string = bytes.fromhex(mycmd)
278 self.cmd_transparent_send = self.nozzle_mcu.lookup_query_command(
279     'transparent_send oid=%c write=%*s timeout_ms=%u', 'transparent_response oid=%c read=%*s',
        oid=self.oid, cq=None, extruder_transparent=True)
280 addr = self.bytes_to_int(Motor_Addr.get(str(9)))
281 cmd = self.bytes_to_int(Motor_cmd.get('set485_addr'))
282 data = self.bytes_to_int(b'\x01', is_data_obj=True)
283 data_send = self.data_pack(addr, cmd, data)
(...) try:
287     logging.info('data_send:%s', byte_string)
288     params = self.cmd_transparent_send.send([self.oid, byte_string, TIMEOUT_LONG_TIME_MS])
289     self.gcode.respond_info('data_send:%s 广播返回:%s' % (str(byte_string), str(params)))
290 except Exception as err:
291     logging.exception(err)
292 self.gcode.respond_info('%s 发送结束' % mycmd)
```

- D `@0009de44`: `gcmd.get` with `tuple_00125558` = `('DATA', '')` py 275;
  `GetAttrStr(&PyBytes_Type, n_fromhex)` py 277; `lookup_query_command` with
  `tuple_00125564` (the two formats) and keywords `oid`, `cq` (`None`),
  `extruder_transparent` (`True`), the call py 278 and the `self.oid` read py 279;
  `Motor_Addr.get(str(9))` (`tuple_0012556c` = `(9,)`, `DAT_00125568` = `9`) py 280;
  `PyList_New(3)` of `self.oid`, the bytes, module global `TIMEOUT_LONG_TIME_MS` py 288;
  `ExceptionMatches(.., PyExc_Exception)` py 290. Lines 284-286 report nothing; where `try:`
  sits among them is *inference*.
- S `/frame`: the `logging.info` takes `byte_string` as a separate argument; `send` gets
  `[3, b'\xf7\x85\x04\x00\x01\x00M', 2000]`; the two replies. So the sent bytes are the
  user's `DATA`, and `data_send` (line 283, an `ff`-addressed `set485_addr` frame with data
  `01`, `b'\xf7\xff\x04\x00\x0e\x01\x89'`) is built and never used: a stock quirk with one
  side effect, `printer.lookup_object('auto_addr')`.
- S `/no_data`: `DATA` missing sends an empty `write`. S `/timeout`: the `key294`
  `CommandError` is logged with `logging.exception` and the closing reply still follows.
- S `/not_hex`: `DATA=zz` raises `ValueError` from `bytes.fromhex` at line 277, outside the
  `try`. Under stock `gcode.py:341-344` a non-`CommandError` from a handler is
  `key60 "Internal error on command"` and `invoke_shutdown`: a bad hex string shuts klippy
  down (`notes/issues/motor_control_wrapper.md`).
- `self.cmd_transparent_send` is re-created on every call (S: the attribute diff).
- **WALL**: sends any bytes the user gives to the extruder motor board, unchecked.
- **Confidence: high.** Budget: one exchange, up to 60 s blocking (above).

## Motor_Control - status and statistics

### `get_status(self, eventime)` - pw `0x1e290`, impl `0x1df48`, lines 1482-1486

```
1483 return {'motor_ready': self.is_ready,
1484         'is_homing': self.is_homing,
1485         'cut': {'state': bool(self.box_action.cut.cut_present),
                 'pos_x': self.box_action.boxcfg.cut_pos_x},
1486         'dev_uuid': self.dev_uuid}
```

- D `@0001df48`: `PyDict_New` and the stores into it report 1483; `is_homing` 1484; the inner
  dict and both `box_action` chains 1485; `dev_uuid` 1486. `state` is
  `IsTrue(cut_present)` then `FUN_00019cc8(t != 0)` (`PyBool_FromLong`), i.e. the truth value as a
  `bool`; `bool(...)` is the decoded form, the source spelling is *inference*.
- S `/stock_default` (box's init values, `False`, `-6.5`), `/owner_save_config` (`-7.4`, a
  used unit's `SAVE_CONFIG`), `/cut_present_stock_default`
  (`True`). This answers what the surface left open: `state` is
  `bool(cut_present)`, read live from box on every call; `pos_x` is box's `cut_pos_x` as is.
- Budget: called by every status query (webhooks, `master-server`); four attribute reads and
  two dicts. **Confidence: high.**

### `stats_query_string(name)` - static, pw `0x1df40`, lines 3202-3207, with `decorator` (impl `0x1b3a0`) and `decorator.wrapper` (pw `0x1bc38`, impl `0x1b7f4`)

```
3202 @staticmethod
3203 def stats_query_string(name):
3204     def decorator(func):
3205         def wrapper(self, *args, **kwargs):
3206             func(self, *args, **kwargs)
3207             return f'{name}={self._stats_motor_get_value!r} '
(....)       return wrapper
(....)   return decorator
```

### `_run_script_stats(self, name, key)` - pw `0x27c44`, impl `0x2771c`, lines 3212-3216, with `run` (impl `0x27e7c`)

```
3213 @self.stats_query_string(name)
3214 def run(self):
3215     self.gcode.run_script(key)
3216 return run.__get__(self, self.__class__)
```

### `stats(self, eventtime)` - pw `0xa19f8`, impl `0xa0c04`, lines 3218-3224 and an unreported final `return`

```
3219 if self.overcurrent_switch and self.motor_params_init:
3220     id_fdb = self._run_script_stats('motor_e_id_fdb', 'MOTOR_GET NUM=1 DATA=7 EXTRUDER=1')()
3221     iq_fdb = self._run_script_stats('motor_e_iq_fdb', 'MOTOR_GET NUM=1 DATA=8 EXTRUDER=1')()
3223     overcurrent = math.hypot(float(id_fdb.split('=')[1]), float(iq_fdb.split('=')[1]))
3224     return (False, f'motor_control: {id_fdb} {iq_fdb} overcurrent={overcurrent}')
(....) return (True, '')
```

Evidence for the four:
- D: `stats_query_string` stores `name` in a closure cell and returns the `decorator` cyfunction
  (`FUN_00019e0c(0x11df14, .., 'Motor_Control.stats_query_string.<locals>.decorator', ..)`,
  py 3204); `decorator` stores `name` and `func` and returns `wrapper` (py 3205); the pw of
  `wrapper` takes `self` plus `*args`/`**kwargs` (`PyTuple_GetSlice(args, 1)`, a fresh kwargs
  dict). `wrapper` calls `func((self,) + args, **kwargs)` (py 3206) and joins four parts with
  `__Pyx_PyUnicode_Join` (py 3207): `name` formatted, `'='`, `repr(..)` of the attribute
  `_stats_motor_get_value` of `self`, `' '` - an f-string with `!r`.
- D `_run_script_stats`: `self.stats_query_string(name)` py 3213, applied to the new `run`
  cyfunction py 3213-3214; `run.__get__(self, self.__class__)` py 3216 (`GetAttrStr(.., n___get__)`,
  `GetAttrStr(self, n___class__)`). `run` reads `key` from the closure and calls
  `self.gcode.run_script(key)` py 3215, where `self` is the bound instance.
- D `stats`: `IsTrue(overcurrent_switch)` then `IsTrue(motor_params_init)` py 3219 (short-circuit
  `and`); `tuple_00125764` = `('motor_e_id_fdb', 'MOTOR_GET NUM=1 DATA=7 EXTRUDER=1')` py 3220,
  `tuple_00125770` (`..iq_fdb`, `..DATA=8..`) py 3221, each result called with no argument;
  `math.hypot` of the two `float(x.split('=')[1])` py 3223; a 6-part join starting
  `'motor_control: '` py 3224. Line 3222 reports nothing (blank).
- S `stats/default` and `/params_not_init`: `(True, '')`. S `/overcurrent` (provisional, see
  below): `gcode.run_script` twice, then
  `(False, 'motor_control: motor_e_id_fdb=0.25  motor_e_iq_fdb=0.25  overcurrent=0.3535533905932738')`;
  the double spaces are each `wrapper`'s trailing `' '` plus the f-string's own separator.
  S `stats_query_string/decorator`, `_run_script_stats/bound_run`: the decorator cyfunction and
  the bound `wrapper` method.
- `/overcurrent` stands `gcode.run_script` in for the real `MOTOR_GET ... EXTRUDER=1` handler,
  which is what sets `_stats_motor_get_value` (`motor_extruder_get`, decoded below); it stores a
  float here. If the real handler stores a value whose `repr` does not parse as a float (a `str`
  gives `'0.25'`, quotes included), `float(...)` raises inside klippy's stats timer.
- Consumer: stock `extras/statistics_ext.py:59-70` calls every object's `stats` every 3 s and
  logs `Stats <t>: ...` when any first element is true. The default `(True, '')` therefore
  forces that log line every 3 s whether or not the printer is busy
  (`notes/issues/motor_control_wrapper.md`).
- Budget: every 3 s on the reactor timer. Default path: two attribute truth tests. Switch on
  (`overcurrent_switch` is `0` on the stock board, `motor_control.cfg:8`): two G-code scripts
  from inside the stats timer, each an extruder `MOTOR_GET` exchange that can block up to 60 s
  (transport). **Confidence: high**; `motor_extruder_get` stores a float for `DATA` 7 and 8
  (S `motor_get/extruder_id_fdb`), as the provisional scenario assumed.

## Motor_Control - G-code commands, motors 1-4

The handlers share one shape (decoded below per command): validate, hand over to the
`motor_extruder_*` twin when `EXTRUDER` is set, read `NUM` again with `minval=1`, look up the
address and command bytes in `Motor_Addr` / `Motor_cmd`, call `box_action.motor_send_data` with
`bytes` (not ints, unlike the extruder path), and parse the reply frame as
`[f7, addr, LEN, STATE, CMD, DATA.., CRC]`, data at `result[5:5 + LEN - 3]`.

### `motor_read485_addr(self, gcmd)` - pw `0x61dd4`, impl `0x61050`, lines 1725-1740

The `MOTOR_READ_ADDR` command.

```
1726 if not self.validate_num_params(gcmd):
(1727)   return
1728 if gcmd.get('EXTRUDER', ''):
1729     return self.motor_extruder_read485_addr(gcmd)
1730 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1731 if num:
1732     addr = Motor_Addr.get(str(num))
1733     cmd = Motor_cmd.get('read485_addr')
(1734)   data = b'\x02'
1735     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data, retries_en=False)
1737     if result:
1738         motor_addr = result[5:result[2] - 3 + 5]
1739         self.gcode.respond_info('get motor addr:%s' % motor_addr)
(1740)       return motor_addr
```

- D `@00061050`: `validate_num_params(gcmd)` + `IsTrue` py 1726; `gcmd.get` with
  `('EXTRUDER', '')` py 1728, then `self.motor_extruder_read485_addr(gcmd)` returned py 1729;
  `get_int` with `('NUM', None)`, `minval=int_1`, `maxval=int_10` py 1730; `IsTrue(num)` py 1731;
  `Motor_Addr.get(str(num))` py 1732; `Motor_cmd.get('read485_addr')` py 1733;
  `motor_send_data` with positional `(addr, cmd, float_0_05)` and keywords `data` (`b'\x02'`),
  `retries_en` (`False`) py 1735; `IsTrue(result)` py 1737; `result[2]` (`FUN_0002002c`,
  `__Pyx_GetItemInt`), `- 3`, `+ 5` and `__Pyx_PyObject_GetSlice(result, 5, <stop>)` py 1738;
  the `'%s'` format and `respond_info` py 1739. Whether 1731 reads `if num:` or `if not num:
  return` is not visible in the code (*inference*); both behave alike.
- S `/reply` (`b'\x81'` returned and reported), `/reply_two_bytes` (the slice follows LEN),
  `/no_reply` (`None`: no report), `/num_0` (`NUM=0` passes `validate_num_params` but
  `get_int(minval=1)` gives `None` through `gcode.py`'s warning, `klippy_stock_core.md` 1: no
  frame), `/num_missing`, `/extruder` (the twin runs; below).
- Wire: `motor_send_data(b'\x81', b'\x0e', 0.05, data=b'\x02', retries_en=False)` for `NUM=1`,
  which matches the live boot's `8x 04 00 0e 02` frames to `0x81-0x84`,
  as far as box frames them
  (`ADDR LEN STATE CMD DATA`, transport).
- Not a WALL item (a read). **Confidence: high.**

## Motor_Control - system and flash parameters

From the decompile, with every statement line
checked against the reported lines of its function (`$OUT/check_lines.py`: explicit numbers
reported, parenthesised ones not, none missing), the helpers and formats spot-checked in the
decompile, and every branch driven. The two commands share one shape: `DATA` selects the
operation, `ID` the parameter (one byte, `parse_num_to_byte`), `PARAMS`/`PARAMS_TYPE` the value.

| `DATA` | flash (`MOTOR_FLASH_PARAM`, cmd `0x07`) | sys (`MOTOR_SYS_PARAM`, cmd `0x06`) |
|--------|------------------------------------------|---------------------------------------|
| 1 | `01` (meaning unknown) | write: `01 <id> <value>` |
| 2 | `02` (meaning unknown) | read: `02 <id>` |
| 3 | `03 00` (meaning unknown) | `03`, "更新" (update) |
| 4 | `04 00` (meaning unknown) | `04` (meaning unknown) |
| 5 | write: `05 <id> <value>` | `05` |
| 6 | read: `06 <id>` | `06` |
| 7-10 | `<DATA>` alone | `<DATA>` alone |

The meanings come from the reply texts (`写入` write, `读取` read, `更新` update); what the motor
firmware does with each is layer 0 and live. Value encodings: `float` `struct.pack('f')`,
`uint16_t` `'<H'`, `int16_t` `'<h'`, `uint32_t` and `int32_t` both `'>I'` (big-endian, unsigned).

### `_motor_flash_param(self, num, data, id_byte, id_params_type, params=None)` - pw `0x51190`, impl `0x4b878`, lines 1993-2053

```
(1994) result = None
1995 if num:
1997     addr = Motor_Addr.get(MOTOR_NUM_TO_IO_ADDR[num])
1998     cmd = Motor_cmd.get('flash_param')
1999     data_byte = self.parse.parse_num_to_byte(data)
2000     if data == 3 or data == 4:
2001         data_byte += b'\x00'
2002     if data == 5 or data == 6:
2006         data_byte += id_byte
2007         if data == 5:
2009             if id_params_type == 'float':
2010                 float_bytes = struct.pack('f', float(params))
2011                 data_byte += float_bytes
2012                 self.gcode.respond_info('send float_bytes:%s' % float_bytes)
2013             elif id_params_type == 'uint16_t':
2014                 uint16_t_bytes = struct.pack('<H', int(params))
2015                 data_byte += uint16_t_bytes
2016                 self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
2017             elif id_params_type == 'uint32_t':
2018                 uint32_t_bytes = struct.pack('>I', int(params))
2019                 data_byte += uint32_t_bytes
2020                 self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
2021             elif id_params_type == 'int16_t':
2022                 int16_t_bytes = struct.pack('<h', int(params))
2023                 data_byte += int16_t_bytes
2024                 self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
2025             elif id_params_type == 'int32_t':
2026                 int32_t_bytes = struct.pack('>I', int(params))
2027                 data_byte += int32_t_bytes
2028                 self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
2029     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2030     if result:
2031         motor_status = result[5:result[2] - 3 + 5]
2032         self.gcode.respond_info('读取到电机返回值:%s' % str(motor_status))
2033         if data == 5 and motor_status[0] == 0:
2034             self.gcode.respond_info('flash参数操作-写入:%s 失败' % motor_status)
2035         elif data == 5 and motor_status[0] == 1:
2036             self.gcode.respond_info('flash参数操作-写入:%s 成功' % motor_status)
2037         elif data == 6:
2038             if motor_status and len(motor_status) == 1:
2039                 motor_status = [b'\x00' + motor_status]
2041             if motor_status and id_params_type == 'float':
2042                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
2043             elif motor_status and id_params_type == 'uint16_t':
2044                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
2045             elif motor_status and id_params_type == 'uint32_t':
2046                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
2047             elif motor_status and id_params_type == 'int16_t':
2048                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
2049             elif motor_status and id_params_type == 'int32_t':
2050                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
(2051)           else:
2052                 self.gcode.respond_info('flash参数操作-读取:%s' % motor_status)
(2053) return result
```

### `motor_flash_param(self, gcmd)` - pw `0xa5a2c`, impl `0xa4e2c`, lines 2056-2074

```
2057 if not self.validate_num_params(gcmd):
(2058)   return
2059 if not self.validate_data_params(gcmd):
(2060)   return
2061 if gcmd.get('EXTRUDER', ''):
2062     if getattr(self, 'motor_e_stall', None):
2063         self.motor_extruder_flash_param(gcmd)
(2064)   return
2065 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
2066 data = gcmd.get_int('DATA', None, minval=1, maxval=10)
2067 param_id = gcmd.get_int('ID', None, minval=0, maxval=65536)
(2068) if param_id is not None:
2069     id_byte = self.parse.parse_num_to_byte(param_id)
(2070) else:
2071     id_byte = bytes()
2072 params = gcmd.get('PARAMS', '')
2073 id_params_type = gcmd.get('PARAMS_TYPE', 'float')
2074 self._motor_flash_param(num, data, id_byte, id_params_type, params=params)
```

- D: no `try` on either method (no `ExceptionSave` in either impl); `getattr(self,
  'motor_e_stall', None)` is `FUN_0001f098` (`__Pyx_GetAttr3`, identified in the disassembly);
  `struct` formats `k__H` `'<H'`, `k__I_2` `'>I'` (both 32-bit types), `k__h` `'<h'`, `n_f`;
  line 2039 is `PyNumber_Add(b'\x00', motor_status)` stored into `PyList_New(1)`;
  `motor_send_data((addr, cmd, TIMEOUT_MAX), {data: data_byte, retries_en: False})` py 2029.
- S `motor_flash_param/`: `read_float` (`06 0e`, timeout `3600`: a 1 s wait; value `1.4`),
  `read_uint16` (`300`), `read_uint32`, `read_int16` (`-300`), `read_int32` (unsigned read),
  `read_unknown_type` (bytes only), `read_empty`, `read_one_byte` (**`TypeError`**: the one-byte
  reply becomes a list, line 2039), `write_float_ok` / `_fail` / `write_status_2` (status byte
  `1` / `0` / other), `write_uint16`, `write_uint32`, `write_int16`,
  `write_int32_negative` (**`struct.error`**), `write_unknown_type` (no value bytes sent),
  `write_no_params` (**`ValueError`** from `float('')` before sending), `write_empty_reply`
  (**`IndexError`** on `motor_status[0]`), `data_3`, `data_4`, `data_1`, `no_id` (`ID` absent:
  `b''`), `num_5_box_bus` (`NUM=5` without `EXTRUDER` goes to `0x85` on box's bus),
  `no_reply`, `data_invalid` (`DATA=16` stops at the validator), `data_0` and `data_11`
  (**`TypeError`**: the validator admits `DATA` 0-15, the handler reads it again with `minval=1,
  maxval=10`, gets `None`, and `parse_num_to_byte(None)` raises), `num_0` (nothing sent),
  `extruder_no_stall_pin` (returns, nothing sent), `extruder_stall_pin` (the extruder twin
  runs, part g).
- The bold exceptions leave the G-code handler, which stock `gcode.py:341-344` turns into a
  printer shutdown (`notes/issues/motor_control_wrapper.md`). An `ID` of 256 or more fails the
  same way in `parse_num_to_byte` (`bytes([n])`, box's `ParseData`; S `motor_sys_param/read_id_256`).
- **WALL**: `DATA=5` writes a flash parameter of motor `NUM`; `DATA=1, 3, 4, 7-10` send frames of
  unknown effect. All need live confirmation; the stock board's macros do not call this command.
- **Confidence: high** for the frames and branches; the parameter semantics are live.

### `_motor_sys_param(self, num, data, id_byte=None, id_params_type='float', params=None)` - pw `0x4b508`, impl `0x43b30`, lines 2154-2243

```
(2155) result = None
(2156) try:
2157     if num:
2158         addr = Motor_Addr.get(MOTOR_NUM_TO_IO_ADDR[num])
2159         cmd = Motor_cmd.get('sys_param')
2160         data_byte = self.parse.parse_num_to_byte(data)
2161         if data == 1 or data == 2:
2165             data_byte += id_byte
2166             if data == 1:
2168                 if id_params_type == 'float':
2169                     float_bytes = struct.pack('f', float(params))
2170                     data_byte += float_bytes
2171                     self.gcode.respond_info('send float_bytes:%s' % float_bytes)
2172                 elif id_params_type == 'uint16_t':
2173                     uint16_t_bytes = struct.pack('<H', int(params))
2174                     data_byte += uint16_t_bytes
2175                     self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
2176                 elif id_params_type == 'uint32_t':
2177                     uint32_t_bytes = struct.pack('>I', int(params))
2178                     data_byte += uint32_t_bytes
2179                     self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
2180                 elif id_params_type == 'int16_t':
2181                     int16_t_bytes = struct.pack('<h', int(params))
2182                     data_byte += int16_t_bytes
2183                     self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
2184                 elif id_params_type == 'int32_t':
2185                     int32_t_bytes = struct.pack('>I', int(params))
2186                     data_byte += int32_t_bytes
2187                     self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
2188         result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2189         if result:
2191             motor_status = result[5:result[2] - 3 + 5]
2192             if data == 1:
2193                 if not motor_status:
2194                     self.gcode.respond_info(f'sys参数操作-写入:{motor_status} 失败')
(2195-2198)      write_echo_data = None
2199                 if motor_status and id_params_type == 'float':
2200                     if len(motor_status) == 4:
2201                         write_echo_data = struct.unpack('f', motor_status)[0]
2202                 elif motor_status and id_params_type == 'uint16_t':
2203                     if len(motor_status) == 2:
2204                         write_echo_data = struct.unpack('<H', motor_status)[0]
2205                 elif motor_status and id_params_type == 'uint32_t':
2206                     if len(motor_status) == 4:
2207                         write_echo_data = struct.unpack('>I', motor_status)[0]
2208                 elif motor_status and id_params_type == 'int16_t':
2209                     if len(motor_status) == 2:
2210                         write_echo_data = struct.unpack('<h', motor_status)[0]
2211                 elif motor_status and id_params_type == 'int32_t':
2212                     if len(motor_status) == 4:
2213                         write_echo_data = struct.unpack('>I', motor_status)[0]
(2214)               if write_echo_data is None:
2215                     self.gcode.respond_info(f'sys参数操作-写入失败:{motor_status}')
(2216)               else:
2217                     self.gcode.respond_info(f'sys参数操作-写入成功:{id_byte} value:{write_echo_data}')
2219             elif data == 2:
2220                 if motor_status and len(motor_status) == 1:
2221                     motor_status = [b'\x00' + motor_status]
2223                 if motor_status and id_params_type == 'float':
2224                     self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
2225                 elif motor_status and id_params_type == 'uint16_t':
2226                     self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
2227                 elif motor_status and id_params_type == 'uint32_t':
2228                     self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
2229                 elif motor_status and id_params_type == 'int16_t':
2230                     self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
2231                 elif motor_status and id_params_type == 'int32_t':
2232                     self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
(2233)               else:
2234                     self.gcode.respond_info('sys参数操作-读取:%s' % motor_status)
2235             elif data == 3:
2236                 if motor_status[0] == 0:
2237                     self.gcode.respond_info('sys参数操作-更新:%s 失败' % motor_status)
2238                 if motor_status[0] == 1:
2239                     self.gcode.respond_info('sys参数操作-更新:%s 成功' % motor_status)
2240 except Exception as e:
2241     logging.warning(f'_motor_sys_param error:{e}')
(2242)   result = None
(2243) return result
```

### `motor_sys_param(self, gcmd)` - pw `0xa4c78`, impl `0xa3cc0`, lines 2246-2268

```
2247 if not self.validate_num_params(gcmd):
(2248)   return
2249 if not self.validate_data_params(gcmd):
(2250)   return
(2251) try:
2252     if gcmd.get('EXTRUDER', ''):
2253         if getattr(self, 'motor_e_stall', None):
2254             self.motor_extruder_sys_param(gcmd)
(2255)       return
2257     num = gcmd.get_int('NUM', None, minval=1, maxval=10)
2258     data = gcmd.get_int('DATA', None, minval=1, maxval=10)
2259     param_id = gcmd.get_int('ID', None, minval=0, maxval=65536)
(2260)   if param_id is not None:
2261         id_byte = self.parse.parse_num_to_byte(param_id)
(2262)   else:
2263         id_byte = bytes()
2264     params = gcmd.get('PARAMS', '')
2265     id_params_type = gcmd.get('PARAMS_TYPE', 'float')
2266     self._motor_sys_param(num, data, id_byte, id_params_type, params=params)
2267 except Exception as e:
2268     logging.warning(e)
```

- D: `_motor_sys_param` wraps its body in `try`/`except Exception as e` and logs
  `logging.warning(f'_motor_sys_param error:{e}')`, returning `None`; `motor_sys_param` wraps
  its own body (from line 2252) the same way with `logging.warning(e)`. `data == 1 or data == 2`
  appends `id_byte` (line 2165); only `data == 1` adds a value. The write echo is unpacked and
  printed (2217) but never compared with `PARAMS`.
- S `motor_sys_param/`: `board_macro_write` (the stock macro `ID=70 PARAMS=300 PARAMS_TYPE=float`,
  `01 46 <00 00 96 43>`, echo printed), `write_echo_short` (`写入失败`), `write_echo_empty`
  (both `写入:.. 失败` and `写入失败`), `write_uint16`, `write_uint32`, `write_int16`,
  `write_int32_negative` and `write_no_params` (the warning, nothing sent), `write_unknown_type`,
  `read_float`, `read_uint16`, `read_int32`, `read_one_byte` (warning: the list), `read_empty`,
  `read_unknown_type`, `read_id_255` (`02 ff`), `read_id_256` / `_65535` / `_65536` (warning
  `ValueError: bytes must be in range(0, 256)` from `parse_num_to_byte`, nothing sent),
  `read_no_id` (`02` alone), `update_ok` / `_fail` / `update_status_2`, `update_empty` (warning
  `index out of range`), `data_4`, `num_5_box_bus`, `no_reply`, `extruder_no_stall_pin`, and
  `extruder_read` / `_write_*` (the twin, part g; `data_pack_extruder` above), `data_0` /
  `data_11` (warning, nothing sent), `num_0` (nothing sent).
- The live boot readout `81 05 00 06 02 <id>` is exactly `_motor_sys_param(num=1, data=2,
  id_byte=<id>)`: `Motor_Addr['1']`, `LEN` 5, `STATE` 0, `06 02 <id>`, `TIMEOUT_MAX` with
  `retries_en=False`, i.e. one send and a 1 s wait (transport). Its caller is
  `verify_sys_param` (below).
- **WALL**: `DATA=1` writes a system parameter (the board macros `gcode_macro.cfg:796-799` and
  `sensorless.cfg:144-145`, `:209-211` do, `ID=70` with `300` and `100`); `DATA=3` is "update"
  (possibly a commit); other `DATA` values have unknown effect. All need live confirmation.
- **Confidence: high** for frames and branches.

### `result_to_value(self, result, id_params_type)` - pw `0x299ac`, impl `0x28020`, lines 3063-3085

```
3065 if not result:
(3066)   return None
(3067) value = None
(3068) try:
3069     motor_status = result[5:result[2] - 3 + 5]
3070     if motor_status and len(motor_status) == 1:
3071         motor_status = [b'\x00' + motor_status]
3072     if motor_status and id_params_type == 'float':
3073         value = struct.unpack('f', motor_status)[0]
3074     elif motor_status and id_params_type == 'uint16_t':
3075         value = struct.unpack('<H', motor_status)[0]
3076     elif motor_status and id_params_type == 'uint32_t':
3077         value = struct.unpack('>I', motor_status)[0]
3078     elif motor_status and id_params_type == 'int16_t':
3079         value = struct.unpack('<h', motor_status)[0]
3080     elif motor_status and id_params_type == 'int32_t':
3081         value = struct.unpack('>I', motor_status)[0]
3082 except Exception as err:
3083     logging.error('result:%s err:%s' % (str(result), str(err)))
3084     logging.exception(err)
(3085) return value
```

- D: `self` unused (the impl takes `(result, id_params_type)`); `value = None` is bound only on
  the truthy path, before the `try`.
- S `result_to_value/`: `none`, `float` (`1.4`), `uint16` (`300`), `uint32` (`300`), `int16`
  (`-300`), `int32` (`-300` read back as `4294966996`), `one_byte` (ERROR `result:.. err:..` plus
  `logging.exception`, `None`), `empty` (`None`), `wrong_length` (`struct.error`, logged, `None`),
  `unknown_type` (`None`). **Confidence: high.**

## Motor_Control - boot-time parameter verification

Statement lines checked against the reported
lines (two dict-display entries whose values are plain locals, 885 and 888, report nothing and
are inferred), branches driven.

### `verify_sys_param(self, _=None)` - pw `0xc7298`, impl `0xc163c`, lines 827-905

```
832 def parsing_response(value_, result_value_bytes_): ...      # section below
851 motor_valid_addr_list = [MOTOR_NAME_TO_NUM[stepper] for stepper in MOTOR_NAME_TO_NUM
                             if getattr(self, f'motor_{stepper}_stall')]
(852) for stepper in motor_valid_addr_list:
853     logging.info(f'update_flash_param stepper:{stepper}')
854     for key, value in self.motor_params_table[MOTOR_NUM_TO_NAME[stepper]].items():
855         if not value.configurable:
856             logging.info(f'update_flash_param key:{key} value:{value.value_id} is not configurable')
(857)           continue
858         if not value.override:
859             logging.info(f'update_flash_param key:{key} value:{value.value_id} is not need override')
(860)           continue
(861)       result = None
(862)       for i in range(3):
863             result = self._motor_sys_param(num=stepper, data=2,
                                               id_byte=self.parse.parse_num_to_byte(value.value_id),
                                               id_params_type=value.value_type)
864             if result:
(865)               break
866         if not result:
867             logging.warning(f'update_flash_param key:{key} value:{value.value_id} result is None')
(868)           continue
869         result_value_bytes = result[5:result[2] - 3 + 5]
870         if not result_value_bytes:
871             logging.warning(f'update_flash_param key:{key} value:{value.value_id} result_value_bytes is None')
(872)           continue
873         result_value = parsing_response(value, result_value_bytes)
(874)       if result_value is None:
875             logging.warning(f'update_flash_param key:{key} value:{value.value_id} result_value is None')
(876)           continue
877         if value.value_id in (9, 10, 25):
878             logging.info(f'stepper:{stepper} key:{key} precision:{value.tolerance}  value:{value.value_id} result_value:{result_value} read success')
(879)           continue
881         if math.isclose(result_value, value.value, abs_tol=value.tolerance):
(882)           continue
884         _record = {'stepper': MOTOR_NUM_TO_NAME[int(stepper)],
(885)                  'key': key,
886                    'precision': value.tolerance,
887                    'value_id': value.value_id,
(888)                  'original_value': result_value,
889                    'modifi_value': value.value}
891         self._param_modifi_data[MOTOR_NUM_TO_NAME[int(stepper)]].append(_record)
892         logging.info(f'stepper:{stepper} key:{key} precision:{value.tolerance}  value:{value.value_id} result_value:{result_value} is not close to configured value:{value.value}')
(893)       result = None
(894)       for i in range(3):
895             result = self._motor_sys_param(num=stepper, data=1,
                                               id_byte=self.parse.parse_num_to_byte(value.value_id),
                                               id_params_type=value.value_type, params=value.value)
896             if not result:
(897)               continue
898             result_value = parsing_response(value, result[5:result[2] - 3 + 5])
899             logging.info(f'update_flash_param key:{key} value:{value.value_id} result_value:{result_value} write success')
(900)           break
901         if not result:
902             logging.warning(f'update_flash_param key:{key} value:{value.value_id} result_value:{result_value} write failed')
904     logging.info('Updata param')
905     self._motor_sys_param(num=stepper, data=3)
```

### `verify_sys_param.parsing_response(value_, result_value_bytes_)` - pw `0x215a8`, impl `0x203c0`, lines 832-849

```
(833) result_value_ = None
834 if value_.value_type == 'float':
835     if len(result_value_bytes_) == 4:
836         result_value_ = struct.unpack('f', result_value_bytes_)[0]
837 elif value_.value_type == 'uint16_t':
838     if len(result_value_bytes_) == 2:
839         result_value_ = struct.unpack('<H', result_value_bytes_)[0]
840 elif value_.value_type == 'uint32_t':
841     if len(result_value_bytes_) == 4:
842         result_value_ = struct.unpack('>I', result_value_bytes_)[0]
843 elif value_.value_type == 'int16_t':
844     if len(result_value_bytes_) == 2:
845         result_value_ = struct.unpack('<h', result_value_bytes_)[0]
846 elif value_.value_type == 'int32_t':
847     if len(result_value_bytes_) == 4:
848         result_value_ = struct.unpack('>I', result_value_bytes_)[0]
(849) return result_value_
```

- D `@000c163c`: the list comprehension over `MOTOR_NAME_TO_NUM` with
  `getattr(self, f'motor_{stepper}_stall')` py 851; `configurable` and `override` tests py
  855/858; the read loop `for i in range(3)` around `_motor_sys_param(num=stepper, data=2,
  id_byte=self.parse.parse_num_to_byte(value.value_id), id_params_type=value.value_type)`
  (keywords) py 863, `break` on a truthy result; `math.isclose(.., abs_tol=value.tolerance)`
  py 881; the write loop py 895 with `params=value.value`; `logging.info('Updata param')` and
  `_motor_sys_param(num=stepper, data=3)` py 904-905 for every stepper.
- S `verify_sys_param/stock_board_no_boards`: the stock board's `[motor_control]`
  (`config/F008_CR0CN240319C13/motor_control.cfg`, parsed as `configfile.py:273-274` does), no
  motor board answering. 200 frames: 48 reads + 1 update for x (`0x81`) and y, 45 + 1 for z and
  z1, 9 + 1 for e (`0x85`, on box's bus, not through the nozzle MCU); 65 `result is None`
  warnings. Each read is `TIMEOUT_MAX` with `retries_en=False`, one send and a 1 s wait
  (transport), so stepper 1 takes 49 frames, about 49 s, and all five 200 frames, about 200 s:
  an emulated start without motor boards took about 49 s for stepper 1 and 3 min 23 s for all five.
  The 16 keys of x are the 13 tuning keys the board file sets plus value ids 9, 10 and 25,
  which `motor_init` always marks `override` (part c, below).
- S `x_in_tolerance` (no write, `read success` for ids 9/10/25), `x_out_of_tolerance` (record
  into `_param_modifi_data`, one write per key with the configured value, `write success`),
  `x_write_no_answer` (3 writes per key, `write failed`), `x_first_read_lost` (the second read
  is used), `x_empty_data` (`result_value_bytes is None`), `x_short_data` (`result_value is
  None`, 3 reads each), all on the board file limited to motor x (`motor_closed_loop: x`) with a
  scripted board answering from the module's own table.
- **WALL**: on every boot where `set_motor_pin` runs it (part e), each configurable key that
  reads back outside its tolerance is written to the motor (`01 <id> <value>`, up to 3 times),
  and every stepper gets the `03` frame ("Updata param") even when nothing was read. What `03`
  does in the motor firmware is a live item.
- **Confidence: high** (D + S, timing matched against the live boot).

### `motor_config_params_init(self)` - pw `0xf6d68`, body `0xf57d4`, lines 2933-2951

```
2934 MOTOR_MAP = {'x': 1, 'y': 2, 'z': 3, 'z1': 4, 'e': 1}
(2935) try:
2936     from extras.motor_params_config import objs
2937 except:
2938     objs = {}
2939 for obj in self.motor_closed_loop:
2940     params_init_data = {}
2941     for option in objs.get(obj):
2942         params = objs.get(obj).get(option)
2943         if len(params) == 3:
2944             params_init_data.update({int(params[0]): [params[1], float(params[2]) if params[1] == 'float' else int(params[2])]})
2946     for key in params_init_data:
2947         value = params_init_data.get(key)
2949         extruder_flag = False if obj != 'e' else True
2950         self.check_and_retry(MOTOR_MAP[obj], 1, key, value[1], value[0], extruder=extruder_flag)
2951     self.reactor.pause(self.reactor.monotonic() + 0.001)
```

### `check_and_retry(self, num, data, id, params, id_params_type, extruder=False)` - pw `0xf83b0`, impl `0xf6d70`, lines 2953-2984

```
2955 motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
2956 connect_fail_obj = motor_model.get(str(num))
(2957) count = 3
2958 while count > 0:
2959     msg = 'e motor ' if extruder == True else '%s motor ' % connect_fail_obj
2960     if extruder == True:
2962         result_value = self.motor_extruder_sys_param_init(num, data, id, params, id_params_type)
(2963)   else:
2964         result_value = self.motor_sys_param_init(num, data, id, params, id_params_type)
(2965)   if result_value is not None:
2966         if id_params_type == 'float' and round(params, 7) == round(result_value, 7):
(2967)           return
2969         if result_value == params:
(2970)           return
2973         msg += 'ID:%s setting failed, target value:%s and read return result value:%s are not equal' % (id, params, result_value)
2974         self.gcode._respond_error(msg)
(2975)   else:
2976         msg += 'ID:%s setting failed, Read null value, resending parameters for re verification' % id
2977         self.gcode._respond_error(msg)
2978     count -= 1
2979 if extruder == True:
(2980)   connect_fail_obj = 'e'
2981 if count == 0:
2982     self.gcode._respond_error('{"code":"key803", "msg":"%s motor parameter ID:%s setting failed, exceeding the maximum retry count", "values":["%s"]}' % (connect_fail_obj, id, connect_fail_obj))
2983     self.reactor.pause(self.reactor.monotonic() + 5.0)
2984     raise
```

### `motor_sys_param_init(self, num, data, id, params, id_params_type)` - pw `0x2f94c`, impl `0x2c8e8`, lines 2986-3019

```
2988 addr = Motor_Addr.get(str(num))
2989 cmd = Motor_cmd.get('sys_param')
2990 data_byte = self.parse.parse_num_to_byte(data)
2991 if data == 3:
2992     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
2993     if result:
2994         motor_status = result[5:result[2] - 3 + 5]
2995         if motor_status[0] == 0:
2996             self.gcode.respond_info('motor_sys_param update:%s fail' % motor_status)
2997         if motor_status[0] == 1:
2998             self.gcode.respond_info('motor_sys_param update:%s success' % motor_status)
(2999) else:
3000     id_byte = self.parse.parse_num_to_byte(id)
3001     data_byte += id_byte
3002     if id_params_type == 'float':
3003         float_bytes = struct.pack('f', float(params))
3004         data_byte += float_bytes
3005     elif id_params_type == 'uint16_t':
3006         uint16_t_bytes = struct.pack('<H', int(params))
3007         data_byte += uint16_t_bytes
3008     elif id_params_type == 'uint32_t':
3009         uint32_t_bytes = struct.pack('>I', int(params))
3010         data_byte += uint32_t_bytes
3011     elif id_params_type == 'int16_t':
3012         int16_t_bytes = struct.pack('<h', int(params))
3013         data_byte += int16_t_bytes
3014     elif id_params_type == 'int32_t':
3015         int32_t_bytes = struct.pack('>I', int(params))
3016         data_byte += int32_t_bytes
3017     result = self.box_action.motor_send_data(addr, cmd, 2, data=data_byte, retries_en=False)
3018     value = self.result_to_value(result, id_params_type)
(3019)   return value
```

### `motor_extruder_sys_param_init(self, num, data, id, params, id_params_type)` - pw `0x2c544`, impl `0x29bd8`, lines 3021-3061

```
3023 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
3024 cmd = self.bytes_to_int(Motor_cmd.get('sys_param'))
3025 data_list = []
3026 data_list.append(data)
3027 if data == 3:
(3028)   result = None
3029     data_send = self.data_pack(addr, cmd, self.bytes_to_int(b'\x03', is_data_obj=True))
3030     recv = self.cmd_transparent_send.send([self.oid, data_send, 50])
3031     if recv.get('read'):
3032         result = recv.get('read')[:-1]
3033     self.gcode.respond_info('e data_send:%s recv_result:%s' % (str(data_send), str(result)))
3034     if result:
3035         motor_status = result[5:result[2] - 3 + 5]
3036         if motor_status[0] == 0:
3037             self.gcode.respond_info('motor_sys_param update:%s fail' % motor_status)
3038         if motor_status[0] == 1:
3039             self.gcode.respond_info('motor_sys_param update:%s success' % motor_status)
(3040) else:
3041     if id > -1:
3042         data_list.append(id)
3043     if id_params_type == 'float':
3044         data_list.append(float(params))
3045     elif id_params_type == 'uint16_t':
3046         data_list.append(int(params))
3047     elif id_params_type == 'uint32_t':
3048         data_list.append(int(params))
3049     elif id_params_type == 'int16_t':
3050         data_list.append(int(params))
3051     elif id_params_type == 'int32_t':
3052         data_list.append(int(params))
3053     data_send = self.data_pack_extruder(addr, cmd, data_list, id_params_type=id_params_type)
(3054)   timeout = 2000
3055     recv = self.cmd_transparent_send.send([self.oid, data_send, timeout])
(3056)   result = None
3057     if recv.get('read'):
3058         result = recv.get('read')[:-1]
3059     self.gcode.respond_info('e data_send:%s recv_result:%s' % (str(data_send), str(result)))
3060     value = self.result_to_value(result, id_params_type)
(3061)   return value
```

- No caller: `motor_config_params_init` is referenced only by its own definition (decompile
  sweep; `command grep -a` over the rootfs finds the name only in this blob), and it is the only
  caller of `check_and_retry`, which is the only caller of the two `*_sys_param_init`. Its
  import of `extras.motor_params_config` fails on stock (no such file in the rootfs) and is
  caught: `objs = {}`. S `motor_config_params_init/no_closed_loop` returns `None`;
  `/stock_closed_loop` raises `TypeError: 'NoneType' object is not iterable`. The only other
  route is `motor_init`'s `motor_<name>_init` dispatch with a closed-loop name of
  `config_params`, which raises `TypeError` for the argument count (part c). So the chain is
  dead on stock; decoded and driven directly for completeness.
- S `check_and_retry/`: `float_match`, `uint16_match` (return after the first exchange),
  `float_mismatch` (3 x `_respond_error('x motor ID:70 setting failed, target value:300.0 and
  read return result value:100.0 are not equal')`, then `key803`, `reactor.pause(now + 5.0)`, and
  the bare `raise` gives `RuntimeError: No active exception to reraise`), `no_reply` (the
  `Read null value` message; motor 3 is called `z1` here, by the literal table at 2955, where
  `MOTOR_NUM_TO_NAME` says `z`), `extruder` (the nozzle path, `e motor`).
- S `motor_sys_param_init/` (update `03` with 0.05 s; write `01 <id> <value>` with 2 s, then
  `result_to_value`) and `motor_extruder_sys_param_init/` (the same frames through
  `transparent_send`, `timeout_ms` 50 for the update and 2000 for a write; a `key294` timeout
  propagates).
- **Confidence: high** (D + S); behaviour on stock is "never runs".

## Motor_Control - construction and configuration

Checked method by method: statement lines checked
against the reported lines (the lambda's 184-185 are reported by its own function), branches
driven. S for `__init__` is the surface's init captures (`motor_control_wrapper.init*.txt`, the
commands in `surface.md`), which record every call in order.

### `__init__(self, config)` - pw `0xd23b4`, impl `0xcaea4`, lines 102-191

```
103 self.config = config
104 self.printer = config.get_printer()
105 self.reactor = self.printer.get_reactor()
106 self.motor_closed_loop = config.getlist('motor_closed_loop', [])
107 self.motor_params_table = {}
108 self.switch = config.getint('switch')
109 self.is_ready = True
110 if self.switch == 1:
111     self.motor_pin_init()
112     self.motor_init(config)
113     self.is_ready = False
114 self.overcurrent_switch = config.getint('overcurrent_switch', 0)
115 self.retries = config.getint('retries', 4)
116 self.cut_pos_offset = config.getfloat('cut_pos_offset', 0.4)
117 self.gcode = self.printer.lookup_object('gcode')
118 self.box_action = self.printer.lookup_object('box').box_action
119 self.parse = ParseData()
120 self.motor_warning_code = {'1': [], '2': [], '3': [], '4': [], '5': []}
121 self.motor_error_code = {'1': [], '2': [], '3': [], '4': [], '5': []}
122 self.is_homing = False
123 self.cut_state = False
124 self.is_check_cut_pos_start = False
125 self.auto_retry = True
126 self.wait_auto_retry_end = False
127 self.dev_uuid = {k: [] for k in MOTOR_NAME_TO_NUM}
128 self.mcu = mcu.get_printer_mcu(self.printer, 'mcu')
129 self.nozzle_mcu = mcu.get_printer_mcu(self.printer, 'nozzle_mcu')
130 self.oid = self.nozzle_mcu.create_oid()
131 self.nozzle_mcu.register_config_callback(self._build_config)
134 self._stats_motor_get_value = ''
135 self.motor_params_init = False
137 self._param_modifi_data = defaultdict(list)
139 self.gcode.register_command('MOTOR_REBOOT', self.motor_reboot, desc=self.motor_reboot_help)
140 self.gcode.register_command('MOTOR_ENCODER_CALIBRATE_OFFICIAL', self.motor_encoder_calibrate_official, desc=self.motor_encoder_calibrate_official_help)
141 self.gcode.register_command('MOTOR_ELEC_OFFSET_CALIBRATE', self.motor_elec_offset_calibrate, desc=self.motor_elec_offset_calibrate_help)
142 self.gcode.register_command('MOTOR_BOOT', self.motor_boot, desc=self.motor_boot_help)
143 self.gcode.register_command('MOTOR_READ_ADDR', self.motor_read485_addr, desc=self.motor_read485_addr_help)
144 self.gcode.register_command('MOTOR_SET_ADDR', self.motor_set485_addr, desc=self.motor_set485_addr_help)
145 self.gcode.register_command('MOTOR_CONTROL', self.motor_control, desc=self.motor_control_help)
146 self.gcode.register_command('MOTOR_GET', self.motor_get, desc=self.motor_get_help)
147 self.gcode.register_command('MOTOR_FLASH_PARAM', self.motor_flash_param, desc=self.motor_flash_param_help)
148 self.gcode.register_command('MOTOR_SYS_PARAM', self.motor_sys_param, desc=self.motor_sys_param_help)
149 self.gcode.register_command('MOTOR_VERSION', self.motor_version, desc=self.motor_version_help)
150 self.gcode.register_command('MOTOR_AUTO_CHECK_PROTECTION', self.motor_auto_check_protection, desc=self.motor_auto_check_protection_help)
151 self.gcode.register_command('MOTOR_CHECK_PROTECTION_AFTER_HOME', self.motor_check_protection_after_home, desc=self.motor_check_protection_after_home_help)
152 self.gcode.register_command('MOTOR_CLEAR_ERR_WARN_CODE', self.motor_clear_err_warn_code, desc=self.motor_clear_err_warn_code_help)
153 self.gcode.register_command('MOTOR_STALL_MODE', self.motort_stall_mode, desc=self.motort_stall_mode_help)
154 self.gcode.register_command('MOTOR_CHECK_CUT_POS', self.motor_check_cut_pos, desc=self.motor_check_cut_pos_help)
155 self.gcode.register_command('MOTOR_READ_ALL_PIN_IO', self.motor_read_all_pin_io_status, desc=self.motor_read_all_pin_io_status_help)
156 self.gcode.register_command('MOTOR_READ_PIN_IO', self.motor_read_pin_io, desc=self.motor_read_pin_io_help)
157 self.gcode.register_command('TRANSPARENT_SEND', self.transparent_send_gcmd)
158 self.gcode.register_command('MOTOR_ELEC_OFFSET_CALIBRATE_ALL', self.motor_elec_offset_calibrate_all, desc=self.motor_elec_offset_calibrate_all_help)
159 self.gcode.register_command('MOTOR_EXTRUDER_RETRY_PROCESS', self.cmd_MOTOR_EXTRUDER_RETRY_PROCESS, desc=self.cmd_MOTOR_EXTRUDER_RETRY_PROCESS_help)
161 self.gcode.register_command('MOTOR_VERIFY_SYS_PARAM', self.verify_sys_param)
162 self.gcode.register_command('MOTOR_M_UUID', self.motor_uuid)
169 self.printer.register_event_handler('klippy:ready', self.find_objs)
171 self.button_stall_pin_init(config)
173 self.cmd_transparent_send = None
175 ppins = self.printer.lookup_object('pins')
176 self.enable_pin_pa9 = ppins.setup_pin('digital_out', '!PA9')
177 self.enable_pin_pa9.setup_max_duration(0.)
178 webhooks = self.printer.lookup_object('webhooks')
179 webhooks.register_endpoint('force_stop', self.web_force_stop)
180 webhooks.register_endpoint('motor_err_detail_data', self.motor_err_detail_data)
181 webhooks.register_endpoint('motor_dev_uuid', self.motor_dev_uuid)
182 webhooks.register_endpoint('motor_cut_detail_data', self.motor_cut_detail_data)
183 webhooks.register_endpoint('motor_param_modifi_data',
184                            lambda x: x.send(self._param_modifi_data)
185                            if self._param_modifi_data else None)
187 self.position_min_cut_x = config.getsection('stepper_x').getfloat('position_min')
188 self.position_min_cut_y = config.getsection('stepper_y').getfloat('position_min')
190 self.printer.register_event_handler('motor_control:extruder_motor_err_state', self.extruder_motor_err_state_query)
191 self.printer.register_event_handler('motor_control:extruder_motor_err_clear', self.extruder_motor_err_clear)
```

- D `@000caea4` and S `init.txt`: the call order above, line for line (`surface.md`,
  `__init__`). `mcu.get_printer_mcu` is stock open code and does the `lookup_object('mcu')` /
  `('mcu nozzle_mcu')` the capture shows. `switch` selects `motor_pin_init()` and
  `motor_init(config)` and leaves `is_ready` `False` (`init.txt`); with `switch: 0` neither
  runs and `is_ready` stays `True` (`init.switch-0.txt`). `button_stall_pin_init(config)` runs
  in both cases, hence the surface crash with `switch: 0` and a closed-loop list
  (`notes/issues/motor_control_wrapper.md`).
- `self.cmd_transparent_send` starts as `None` (line 173) and is created only by
  `set_motor_pin` (on `klippy:ready`, `switch: 1`) and by `transparent_send_gcmd` (decompile
  sweep for its stores); an extruder command before either calls `.send` on `None`.
- **WALL**: line 176 claims `!PA9` as a `digital_out` with `setup_max_duration(0.0)` on every
  start (*inference*: the stepper enable pin, `printer.cfg:61`).
- **Confidence: high.**

### `__init__.<lambda>` - pw `0xa0b08` (`b` trampoline), impl `0xa08dc`, lines 184-185

```
185 if self._param_modifi_data:
184     return x.send(self._param_modifi_data)
(185) return None
```

- The `motor_param_modifi_data` webhook. D `@000a08dc`: the conditional expression tests
  `self._param_modifi_data` (reported as 185) before the call (184).
- S `__init__.lambda/empty` (nothing sent) and `/record` (`web_request.send(<table>)`), reached
  by re-running `__init__` on a config built as `drive.py`'s `make_config` builds it, with
  `webhooks.register_endpoint` scripted to call the handler once. `_param_modifi_data` is the
  `defaultdict(list)` that `verify_sys_param` fills (above). **Confidence: high.**

### `find_objs(self)` - pw `0xa08d4` (`METH_O`, one function), lines 193-194

```
194 self.toolhead = self.printer.lookup_object('toolhead')
```

- S `find_objs/ready`. Registered for `klippy:ready` (`init.txt`). **Confidence: high.**

### `_build_config(self)` - pw `0xa0710` (`METH_O`, one function), lines 209-210

```
210 self.nozzle_mcu.add_config_cmd('config_transparent oid=%d' % self.oid)
```

- S `_build_config/connect`: `add_config_cmd('config_transparent oid=3')` on the nozzle MCU,
  the MCU-side object behind `transparent_send` (layer 0). **Confidence: high.**

### `motor_pin_init(self)` - pw `0x1de18` (`METH_O`, one function), lines 769-782

```
770 self.motor_x_dir = None
771 self.motor_x_step = None
772 self.motor_x_stall = None
773 self.motor_y_dir = None
774 self.motor_y_step = None
775 self.motor_y_stall = None
776 self.motor_z_dir = None
777 self.motor_z_step = None
778 self.motor_z_stall = None
779 self.motor_z1_dir = None
780 self.motor_z1_step = None
781 self.motor_z1_stall = None
782 self.motor_e_stall = None
```

- S `motor_pin_init/reset` (the 13 attributes, all `None`; `init.txt`). **Confidence: high.**

### `motor_x_init(self, config)` - pw `0x742f4`, impl `0x73648`, lines 784-792

```
785 ppins = self.printer.lookup_object('pins')
786 self.motor_x_stall = config.get('motor_x_stall')
787 self.motor_x_dir_info = config.getlist('motor_x_dir')
788 self.motor_x_step_info = config.getlist('motor_x_step')
789 self.motor_x_dir = ppins.setup_pin('digital_out', self.motor_x_dir_info[0])
790 self.motor_x_step = ppins.setup_pin('digital_out', self.motor_x_step_info[0])
791 self.motor_x_dir.setup_max_duration(0.)
792 self.motor_x_step.setup_max_duration(0.)
```

- `motor_y_init`, `motor_z_init`, `motor_z1_init` (defs 794, 804, 814) are the same with their
  own option names. D for each; S `motor_{x,y,z,z1}_init/board_pins` with the stock board's
  pins (`motor_control.cfg:13-24`): `PB9`/`PB10`, `!PB7`/`PB8`, `PB5`/`PB6`, `PA1`/`PB15`, each
  `setup_max_duration(0.0)`; `motor_x_init/no_pins` (`key335`, the option is required).
- **WALL**: each claims its motor's dir and step pins as `digital_out`. On the stock board these
  are the steppers' own pins, shared through `[duplicate_pin_override]`
  (`F008_CR0CN240319C13/printer.cfg:231-232`), and crossed: motor x uses `[stepper_y]`'s
  `PB10`/`PB9` (`:72-74`) and motor y `[stepper_x]`'s `PB8`/`!PB7` (`:58-60`). What driving
  them does while the steppers also own them is a live item. **Confidence: high.**

### `motor_e_init(self, config)` - pw `0x70978`, impl `0x707e8`, lines 824-825

```
825 self.motor_e_stall = config.get('motor_e_stall')
```

- S `motor_e_init/board_pins` (`nozzle_mcu:PB12`). **Confidence: high.**

### `button_stall_pin_init(self, config)` - pw `0x22a08`, impl `0x21758`, lines 1250-1262

```
1251 buttons = self.printer.load_object(config, 'buttons')
1252 for obj in self.motor_closed_loop:
1253     if obj == 'x':
1254         buttons.register_buttons([self.motor_x_stall], self._button_handler_x)
1255     elif obj == 'y':
1256         buttons.register_buttons([self.motor_y_stall], self._button_handler_y)
1257     elif obj == 'z':
1258         buttons.register_buttons([self.motor_z_stall], self._button_handler_z)
1259     elif obj == 'z1':
1260         buttons.register_buttons([self.motor_z1_stall], self._button_handler_z1)
1261     elif obj == 'e':
1262         buttons.register_buttons([self.motor_e_stall], self._button_handler_e)
```

- S `button_stall_pin_init/stock_list` (five `register_buttons` with the board's stall pins),
  `/unknown_name` and `/empty` (nothing registered). With `switch: 0` the pin attributes do not
  exist, so line 1254 raises `AttributeError` (surface). **Confidence: high.**

## Motor_Control - motor errors and warnings

Statement lines checked against the reported
lines of every function, branches driven. A protection reply carries 32 error bits then the
warning bits, each byte read lowest bit first (`bin(b)[2:].zfill(8)[::-1]`); error bit `i` is
`motor_error_dict[str(i)]`, warning bit `i` `motor_warning_dict[str(i)]`. A code string already
in `self.motor_error_code[<num>]` / `motor_warning_code[<num>]` is not reported again.

### `check_protection_code(self, cur_obj, is_extruder=False)` - pw `0xdec08`, impl `0xd4f30`, lines 1371-1479

```
1371 # (scope struct: self is a closure cell, used by get_gcmd)
1372 print_stats = self.printer.lookup_object('print_stats')
1373 motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
1374 if is_extruder:
1375     self.gcode.respond_info('motor_e 81 check_protection_code')
(1376) else:
1377     self.gcode.respond_info('motor_%s 8%s check_protection_code' % (motor_model.get(str(cur_obj)), cur_obj))
1378 if self.is_check_cut_pos_start == True:
1379     self.cut_state = True
(1380)   return
(1381) data = 11
1382 cmd = Motor_cmd.get('protection')
1383 data_byte = self.parse.parse_num_to_byte(data)
(1384) error_code_flag = False
(1385) num = cur_obj
1386 addr = Motor_Addr.get(str(cur_obj))
1387 def get_gcmd(num, data, extruder=False):
         ...                                    # see get_gcmd below
1391 if str(cur_obj) == '5':
1392     addr = self.bytes_to_int(Motor_Addr.get('1'))
1393     cmd = self.bytes_to_int(Motor_cmd.get('protection'))
1394     data = self.bytes_to_int(data_byte, is_data_obj=True)
1395     data_send = self.data_pack(addr, cmd, data)
1396     logging.info('data_send:%s', data_send)
1397     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
1398     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
1399     result = params.get('read')[:-1]
(1400) else:
1401     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
1402 if result:
1403     motor_status = result[5:result[2] - 3 + 5]
(1404)   binary_str = ''
1405     for byte_obj in motor_status:
1406         binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
1407     error_code = binary_str[0:32]
1408     warning_code = binary_str[32:]
(1409)   warning_code_flag = False
1410     if '1' in error_code and error_code not in self.motor_error_code[str(cur_obj)]:
1411         for i in range(len(error_code)):
1412             if int(error_code[i]):
(1413)               error_code_flag = True
1414                 self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(str(cur_obj))))
1415                 if is_extruder:
1416                     self.printer.send_event('box:handle_motor_extruder_error')
1417                     logging.info('box:handle_motor_extruder_error start')
1418         self.motor_error_code[str(cur_obj)].append(error_code) if error_code_flag else None
1419     if '1' in warning_code and warning_code not in self.motor_warning_code[str(cur_obj)]:
1420         for i in range(len(warning_code)):
1421             if int(warning_code[i]):
(1422)               warning_code_flag = True
1423                 self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(str(cur_obj))))
1424         self.motor_warning_code[str(cur_obj)].append(warning_code) if warning_code_flag else None
1425     if error_code_flag and not is_extruder:
1426         logging.info('motor_control disable start')
1427         self.motor_control(get_gcmd(1, 1))
1428         self.motor_control(get_gcmd(2, 1))
1429         self.motor_control(get_gcmd(3, 1))
1430         self.motor_control(get_gcmd(4, 1))
(1431)       try:
1432             self.motor_control(get_gcmd(1, 1, extruder=True))
1433         except Exception as err:
1434             logging.exception(err)
1435         logging.info('motor_control disable end')
1436         toolhead = self.printer.lookup_object('toolhead')
1437         toolhead._handle_shutdown()
1438         self.reactor.pause(self.reactor.monotonic() + 0.2)
1439         toolhead.can_pause = True
1440         self.force_stop()
1441         if cur_obj in MOTOR_NUM[2:]:
1442             self.gcode.respond_info('run ZDOWN_FORCE_STOP')
1443             gcmd = self.printer.lookup_object('gcode').create_gcode_command('ZDOWN_FORCE_STOP', 'ZDOWN_FORCE_STOP', {})
1444             self.printer.lookup_object('z_align').cmd_ZDOWN_FORCE_STOP(gcmd)
(1445)       try:
1446             if print_stats.state == 'printing' and self.printer.lookup_object('pause_resume').motor_cancel_print_start == False:
1447                 self.printer.lookup_object('pause_resume').motor_cancel_print_start = True
1448                 self.gcode.respond_info('check_protection_code start CANCEL_PRINT')
1449                 self.gcode.run_script_from_command('MOTOR_CANCEL_PRINT')
1450                 self.gcode.respond_info('check_protection_code end CANCEL_PRINT')
1451         except Exception as err:
1452             logging.exception(err)
1453         if self.printer.lookup_object('pause_resume').motor_cancel_print_start == False:
(1454)           cmd = 'FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5'
1455             self.gcode.respond_info('check_protection_code start M84')
1456             self.gcode.run_script_from_command('M84')
1458             self.gcode.run_script_from_command(cmd)
1459             self.gcode.run_script_from_command('M84')
1460             self.gcode.run_script_from_command('M400')
1461             self.gcode.respond_info('check_protection_code end M84')
1462     elif error_code_flag and is_extruder:
1464         self.gcode.run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
1465         self.gcode.respond_info('run SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
1466         self.gcode.respond_info('run MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
1467         self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
1468         self.reactor.pause(self.reactor.monotonic() + 0.2)
1469         logging.info('motor_control print_stats.state:%s' % print_stats.state)
1470         if print_stats.state == 'printing' and self.printer.lookup_object('pause_resume').pause_start == False:
1471             logging.info('motor_control start PAUSE...')
1472             self.gcode.run_script_from_command('PAUSE')
1473             logging.info('motor_control PAUSE END')
1474             self.gcode.run_script_from_command('M400')
1475             logging.info('motor_control end PAUSE...')
1476     if error_code_flag and not is_extruder:
1478         self.gcode.respond_info('run MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
1479         self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
```

### `get_gcmd(num, data, extruder=False)` (nested in `check_protection_code`) - pw `0x2329c`, impl `0x22bbc`, lines 1387-1390

```
1387 def get_gcmd(num, data, extruder=False):
1388     if extruder:
1389         return self.gcode.create_gcode_command('MOTOR_CONTROL', 'MOTOR_CONTROL', {'NUM': num, 'DATA': data, 'EXTRUDER': True})
1390     return self.gcode.create_gcode_command('MOTOR_CONTROL', 'MOTOR_CONTROL', {'NUM': num, 'DATA': data})
```

- D: the scope struct holds `self` for `get_gcmd`; `Contains` with the dropped in/not-in flag
  read at each call site in the disassembly (part f1); `motor_model` is the literal table, so
  motor 3 is reported as `z1` and motor 4 as `z2`.
- S `check_protection_code/` (scenario objects: `print_stats` and `pause_resume` stubs with their
  state; `create_gcode_command` builds a stock `GCodeCommand`, `gcode.py:445-446`; scripts end the
  way stock macros do, resetting `pause_resume` flags as `gcode_macro.py:217-226` does; reply
  frames with 4 + 4 status bytes):
  - `x_no_error`, `x_repeat_error`, `x_no_reply`: nothing beyond the first reply.
  - `x_warning_only`: `_respond_error(warning)` only.
  - `x_new_error_idle`: `_respond_error('{"code":"key783", ...}')`; `MOTOR_CONTROL NUM=1..4 DATA=1`
    and the extruder (the handler runs, part g); `toolhead._handle_shutdown()`;
    `reactor.pause(+0.2)`; `toolhead.can_pause = True`; `force_stop()` (below); then, the print
    not running, `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84`, `M400`,
    and `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`.
  - `x_new_error_printing`: as above with `MOTOR_CANCEL_PRINT` first; because the macro resets
    `motor_cancel_print_start` when it ends, the `M84` / `FORCE_MOVE` block runs after the
    cancel as well.
  - `z_new_error_idle` (motor 3): adds `ZDOWN_FORCE_STOP` through `z_align`.
  - `e_new_error_printing` (`cur_obj` 5, `is_extruder`): `SET_STEPPER_ENABLE STEPPER=extruder
    ENABLE=0`, `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`, then `PAUSE` and `M400` while printing.
  - `x_error_bit_14`: an error bit above 13 has no `motor_error_dict` entry, `None[0]` raises
    `TypeError`, uncaught.
  - `x_cut_pos_check`: during the cutter position check (`is_check_cut_pos_start`), only
    `cut_state = True`.
- Callers: the stall-button handlers (part f2).
- **WALL**: a newly seen error bit on motors 1-4 disables all motors, shuts the toolhead down,
  drops the enable pin, cancels a running print, and then moves stepper_y 0.01 mm with
  `FORCE_MOVE` between two `M84`. On the extruder it disables the extruder stepper and pauses
  a running print. All need live confirmation. **Confidence: high** (D + S).

### `motor_check_protection_after_home(self, gcmd)` - pw `0x5eaa8`, impl `0x59c6c`, lines 1790-1855

```
1791 if not self.validate_data_params(gcmd):
(1792)   return
1793 motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
1794 data = gcmd.get_int('DATA', None, minval=1, maxval=12)
1795 cmd = Motor_cmd.get('protection')
1796 data_byte = self.parse.parse_num_to_byte(data)
(1797) error_code_flag = False
(1798) num = '1'
1800 for obj in self.motor_closed_loop:
1801     if obj == 'x':
(1802)       num = '1'
1803     elif obj == 'y':
(1804)       num = '2'
1805     elif obj == 'z':
(1806)       num = '3'
1807     elif obj == 'z1':
(1808)       num = '4'
1809     elif obj == 'e':
(1810)       num = '5'
1811     addr = Motor_Addr.get(num)
1812     if motor_model[num] == 'e':
1813         addr = self.bytes_to_int(Motor_Addr.get('1'))
1814         cmd = self.bytes_to_int(Motor_cmd.get('protection'))
1815         data = self.bytes_to_int(data_byte, is_data_obj=True)
1816         data_send = self.data_pack(addr, cmd, data)
1817         params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
1818         self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
(1819)       result = ''
1820         if params.get('read'):
1821             result = params.get('read')[:-1]
(1822)   else:
1823         result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
1824     if result:
1825         motor_status = result[5:result[2] - 3 + 5]
(1826)       binary_str = ''
1827         for byte_obj in motor_status:
1828             binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
1829         error_code = binary_str[0:32]
1830         warning_code = binary_str[32:]
(1831)       warning_code_flag = False
1832         if '1' in error_code and error_code not in self.motor_error_code[num]:
1833             for i in range(len(error_code)):
1834                 if int(error_code[i]):
(1835)                   error_code_flag = True
1836                     self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(num)))
1837             self.motor_error_code[num].append(error_code) if error_code_flag else None
1838         if '1' in warning_code and warning_code not in self.motor_warning_code[num]:
1839             for i in range(len(warning_code)):
1840                 if int(warning_code[i]):
(1841)                   warning_code_flag = True
1842                     self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(num)))
1843             self.motor_warning_code[num].append(warning_code) if warning_code_flag else None
(1844) if error_code_flag:
(1845)   cmd = 'FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5'
1847     self.gcode.run_script_from_command('M84')
1849     self.gcode.run_script_from_command(cmd)
1850     self.gcode.run_script_from_command('M84')
1851     self.gcode.respond_info('run_script_from_command M84')
1854     self.gcode.respond_info('motor_check_protection_after_home MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
1855     self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
```

- S `motor_check_protection_after_home/` with the stock closed-loop list (`motor_control.cfg:12`):
  `stock_all_clear` (x, y, z, z1 over box with 0.05 s, e through `transparent_send` with
  `TIMEOUT_SHORT_TIME_MS`), `y_new_error` and `e_new_error` (one error flag for the whole loop:
  `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84`,
  `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`), `no_answers`, `data_5` (`DATA` goes into the
  frame as given: 5 is the clear sub-command, not the query), `empty_loop`.
- Caller: stock `extras/homing.py:79-80` after homing (`DATA=11`).
- **WALL**: an error bit on any motor after homing moves stepper_y with `FORCE_MOVE`.
  **Confidence: high.**

### `motor_auto_check_protection(self, gcmd)` - pw `0x59ab8`, impl `0x54f94`, lines 1858-1907

```
1859 if not self.validate_num_params(gcmd):
(1860)   return
1861 if not self.validate_data_params(gcmd):
(1862)   return
1863 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1864 motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
1865 data = gcmd.get_int('DATA', None, minval=1, maxval=12)
1866 addr = Motor_Addr.get(str(num))
1867 cmd = Motor_cmd.get('protection')
(1868) retry_times = 3
1869 while retry_times > 0:
1870     retry_times -= 1
1871     data_byte = self.parse.parse_num_to_byte(data)
1872     if gcmd.get('EXTRUDER', ''):
1873         addr = self.bytes_to_int(Motor_Addr.get(str(num)))
1874         cmd = self.bytes_to_int(Motor_cmd.get('protection'))
1875         data = self.bytes_to_int(data_byte, is_data_obj=True)
1876         data_send = self.data_pack(addr, cmd, data)
1877         params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
1878         self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
(1879)       num = 5
(1880)       result = ''
1881         if params.get('read'):
1882             result = params.get('read')[:-1]
(1883)   else:
1884         result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
1885     if result:
1886         motor_status = result[5:result[2] - 3 + 5]
(1887)       binary_str = ''
1888         for byte_obj in motor_status:
1889             binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
1891         error_code = binary_str[0:32]
1892         warning_code = binary_str[32:]
(1893)       error_code_flag = False
(1894)       warning_code_flag = False
1895         if '1' in error_code and error_code not in self.motor_error_code[str(num)]:
1896             for i in range(len(error_code)):
1897                 if int(error_code[i]):
(1898)                   error_code_flag = True
1899                     self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(str(num))))
1900             self.motor_error_code[str(num)].append(error_code) if error_code_flag else None
1901         if '1' in warning_code and warning_code not in self.motor_warning_code[str(num)]:
1902             for i in range(len(warning_code)):
1903                 if int(warning_code[i]):
(1904)                   warning_code_flag = True
1905                     self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(str(num))))
1906             self.motor_warning_code[str(num)].append(warning_code) if warning_code_flag else None
(1907)       break
```

- S `motor_auto_check_protection/`: `x_ok`, `x_error`, `x_no_answer` (3 tries with
  `TIMEOUT_MAX`, i.e. 3 s), `extruder_error`, `extruder_no_answer` (the first try turns `data`
  into a list; the retry passes it to `parse_num_to_byte`: `TypeError`, a shutdown under
  `gcode.py:341-344`). Reports only; no motion. **Confidence: high.**

### `motor_extruder_clear_err_warn_code(self)` - pw `0x54f8c` (METH_O, body in pw), lines 1909-1925

```
(1910) num = 1
1911 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
1912 cmd = self.bytes_to_int(Motor_cmd.get('protection'))
1913 data = self.bytes_to_int(b'\x05', is_data_obj=True)
1914 data_send = self.data_pack(addr, cmd, data)
(1915) try:
1916     logging.info('data_send:%s', data_send)
1917     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
1918     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
1919     if params.get('read'):
1920         result = params.get('read')[:-1]
1921         motor_status = result[5:result[2] - 3 + 5]
1922         self.gcode.respond_info('get recv:%s' % motor_status)
1923 except Exception as err:
1924     logging.exception(err)
(1925) return True
```

### `motor_clear_err_warn_code(self, gcmd)` - pw `0xe0be0`, impl `0xdee38`, lines 1928-1967

```
1929 if not self.validate_num_params(gcmd):
(1930)   return
1931 if not self.validate_data_params(gcmd):
(1932)   return
1933 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
1934 data = gcmd.get_int('DATA', None, minval=1, maxval=10)
1935 cmd = Motor_cmd.get('protection')
1936 data_byte = self.parse.parse_num_to_byte(data)
1938 if num == 0:
1939     objs = MOTOR_NUM
(1940) else:
1941     objs = [num]
(1942) num = '1'
1944 for obj in self.motor_closed_loop:
1945     if obj == 'x':
(1946)       num = '1'
1947     elif obj == 'y':
(1948)       num = '2'
1949     elif obj == 'z':
(1950)       num = '3'
1951     elif obj == 'z1':
(1952)       num = '4'
1953     elif obj == 'e':
(1954)       continue
1955     addr = Motor_Addr.get(str(num))
1956     self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
1957     self.reactor.pause(self.reactor.monotonic() + 0.05)
1958     self.motor_error_code[str(num)] = []
1959     self.motor_warning_code[str(num)] = []
1960 if gcmd.get_int('NUM', 0, minval=0, maxval=10) == 0:
(1961)   try:
1963         self.motor_extruder_clear_err_warn_code()
1964         self.motor_error_code['5'] = []
1965         self.motor_warning_code['5'] = []
1966     except Exception as err:
1967         logging.error(err)
```

- S `motor_clear_err_warn_code/num_0` (x, y, z, z1 cleared over box with 0.05 s and a 0.05 s
  pause each, then the extruder), `/num_2` (the same four: `objs` is never read, so `NUM` only
  decides whether the extruder is cleared too); `motor_extruder_clear_err_warn_code/answer` and
  `/timeout` (logged, still `True`).
- **WALL**: clears the motor boards' error and warning state. **Confidence: high.**

## Motor_Control - motor bring-up on `klippy:ready`, pins and stall modes

Statement lines checked against the reported
lines of every function, branches driven. `set_motor_pin` is the `klippy:ready` handler stock
`toolhead.py:207-208` registers when `[motor_control] switch == 1`. The dir and step pins it
drives are the steppers' own (construction, above), set through
`toolhead.register_lookahead_callback` and read back with the main MCU's `query_gpio_status` on
the `stepper_z` oid.

### `set_motor_pin(self)` - pw `0xfebe0` (body in pw), lines 3087-3198

```
3089 self.cmd_transparent_send = self.nozzle_mcu.lookup_query_command(
3089     'transparent_send oid=%c write=%*s timeout_ms=%u', 'transparent_response oid=%c read=%*s',
3090     oid=self.oid, cq=None, extruder_transparent=True)
(3091) count = 1
3093 toolhead = self.printer.lookup_object('toolhead')
3095 self.set_motor_pin_dir(toolhead)
3096 self.gcode.run_script_from_command('M400')
3098 self.check_motor_pin_io()
3099 self.gcode.respond_info('initial set_pin_io done')
3100 connect_fail_objs = []
3101 motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
3102 MOTOR_MAP = {'x': 1, 'y': 2, 'z': 3, 'z1': 4, 'e': 1}
(3108) try:
3109     if self.switch == 0:
(3111)       for i in range(3):
3112             self.set_motor_pin_normal(toolhead)
3113             self.reactor.pause(self.reactor.monotonic() + 0.1)
3114         self.gcode.respond_info('switch=0 set_pin_io 0')
3115         self.gcode.run_script_from_command('M400')
(3116)       return
3118     self.reactor.pause(self.reactor.monotonic() + 0.2)
3119     while count <= self.retries:
3120         connect_fail_objs = []
3121         motor_set_addr_gcmd = self.gcode.create_gcode_command('MOTOR_SET_ADDR', 'MOTOR_SET_ADDR', {'NUM': 9})
3122         motor_extruder_set_addr_gcmd = self.gcode.create_gcode_command('MOTOR_SET_ADDR', 'MOTOR_SET_ADDR', {'NUM': 9, 'EXTRUDER': True})
3123         self.motor_set485_addr(motor_set_addr_gcmd)
3125         self.motor_set485_addr(motor_extruder_set_addr_gcmd)
3126         self.gcode.respond_info('broadcast retries:%s' % count)
3127         self.reactor.pause(self.reactor.monotonic() + 0.1)
(3129)       num = 0
3130         for obj in self.motor_closed_loop:
3132             if obj == 'e':
3133                 if self.motor_read485_addr(self.gcode.create_gcode_command('MOTOR_READ_ADDR', 'MOTOR_READ_ADDR', {'NUM': 1, 'EXTRUDER': True})):
3134                     num += 1
3135                 elif 'e' not in connect_fail_objs:
3136                     connect_fail_objs.append('e')
(3137)           else:
3139                 motor_addr_num = MOTOR_MAP.get(obj, 0)
3140                 self.reactor.pause(self.reactor.monotonic() + 0.05)
3141                 if self.motor_read485_addr(self.gcode.create_gcode_command('MOTOR_READ_ADDR', 'MOTOR_READ_ADDR', {'NUM': motor_addr_num})):
3142                     num += 1
3143                 elif motor_model.get(str(motor_addr_num)) not in connect_fail_objs:
3144                     connect_fail_objs.append(motor_model.get(str(motor_addr_num)))
3146         if num == len(self.motor_closed_loop):
3147             connect_fail_objs = []
3148             self.motor_params_init = True
3149             self.gcode.respond_info('All motors are normal')
3150             self.set_z_stall_mode()
3151             if 'e' in self.motor_closed_loop:
3152                 self.set_e_stall_mode()
3154             self.gcode.run_script_from_command('MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11')
3155             self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
(3156)           break
3157         self.reactor.pause(self.reactor.monotonic() + 1.0)
3158         count += 1
3159 except Exception as err:
3160     logging.error(err)
(3162) for i in range(3):
3163     self.set_motor_pin_normal(toolhead)
3164     self.reactor.pause(self.reactor.monotonic() + 0.1)
3165 self.gcode.run_script_from_command('M400')
3166 self.check_motor_pin_io_restore()
3167 self.gcode.respond_info('restore set_pin_io done')
3168 self.reactor.pause(self.reactor.monotonic() + 1.0)
(3170) try:
3171     from extras.motor_params_config import objs
3172     for obj in self.motor_closed_loop:
3173         objs.get(obj, None)
3175 except Exception as err:
(3176)   pass
3178 if count != self.retries + 1:
(3179)   pass
3189 self.verify_sys_param()
3190 self.is_ready = True
3191 self.printer.send_event('auto_addr:start')
3192 if count == self.retries + 1:
3193     self.is_ready = False
3194     msg = '{"code":"key798", "msg":"Motor connection failed, exceeding maximum retry count", "values":%s}' % connect_fail_objs
3195     self.gcode._respond_error(msg)
3196     self.reactor.pause(self.reactor.monotonic() + 5.0)
3197     self.printer.invoke_shutdown(msg)
3198     raise self.printer.command_error(msg)
```

- S `set_motor_pin/stock_board_no_boards`: the stock board's `[motor_control]`, no motor board
  answering; a GPIO model that reads back the level last written. The record:
  `set_motor_pin_dir`, `M400`, `check_motor_pin_io` (8 reads, `initial set_pin_io done`); 4
  rounds (`retries: 4`, `motor_control.cfg:10`) of a `NUM=9` set-address broadcast on box's bus
  and through the nozzle MCU, `broadcast retries:N`, then one `MOTOR_READ_ADDR` per motor
  (0.05 s each on box's bus, e through `transparent_send`), 1 s between rounds; the restore
  (`set_motor_pin_normal` 3 times, `M400`, `check_motor_pin_io_restore`, `restore set_pin_io
  done`); `verify_sys_param` (200 frames, above); `send_event('auto_addr:start')`; then
  `key798` with `['x', 'y', 'z1', 'z2', 'e']`, `reactor.pause(now + 5.0)`,
  `printer.invoke_shutdown(msg)` and `CommandError` raised. The live boot shows the same four
  rounds (`~/.cache/k2-open/boot/runs/idle360/klippy.log`: `broadcast retries:1` to
  `:4`) and the same `key798` text.
- S `/x_board_answers` (motor x on `BOARD_X` answering its address read: `All motors are
  normal`, `set_z_stall_mode` (no z in the list: nothing sent), `MOTOR_CHECK_PROTECTION_AFTER_HOME
  DATA=11` and `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5` run, then restore, verify,
  `auto_addr:start`, `is_ready` `True`), `/x_dir_pin_reads_wrong` (one resend fixes it),
  `/x_dir_pin_stuck_high` (3 resends, `key799`, 5 s, bare `raise`: `RuntimeError: No active
  exception to reraise`).
- Device side (board firmware, emulated; real strap wiring not checked on a printer): a motor board
  re-reads two strap pins on a `0e` frame with data `01` and takes `addr = 0x81 + (PB4 << 1 |
  PB8)` (image `mot0_023_C30-mot2_002_081`, `0xd7d6-0xd7fc`, PB3 reconfigured around the read);
  its parser accepts its own address or `0xff` and checks the CRC. Asked `f7 81 04 00 0e 02 80`
  it answers `f7 81 04 00 0e 81 00` (data = its address), byte for byte the reply these
  scenarios feed `MOTOR_READ_ADDR` (`frame(0x81, 0x0e, 0x81)`, S
  `motor_read485_addr/reply`), and the request is the extruder path's own frame (S
  `motor_read485_addr/extruder_reply`). Consistent with the host side: during the `ff .. 0e 01`
  broadcast `set_motor_pin_dir` holds each motor's dir/step at x (0,0), y (1,0) (`!PB7` at level
  0 is physically high), z (0,1), z1 (1,1) (`motor_control.cfg:13-23`), which gives
  `0x81`-`0x84` if the board's PB4 sees the step line and PB8 the dir line (*inference*).
- `key798`'s values come from the literal table `{'1': 'x', '2': 'y', '3': 'z1', '4': 'z2',
  '5': 'e'}` through `MOTOR_MAP` (`'e'` maps to 1), not from `MOTOR_NUM_TO_NAME`: motor z is
  reported as `z1` and z1 as `z2`, and the list is formatted with `%s`, so its quotes are not
  JSON (`notes/issues/motor_control_wrapper.md`).
- Any exception out of this handler (the bare `raise` of `key799`/`key800`/`key801`, or the
  `command_error` after `key798`) reaches stock `klippy.py:259-262`, which shuts klippy down
  ("Internal error during ready callback"). So on the printer, missing motor boards end in
  shutdown about 5 s after `key798`; a printer whose motors answer stays ready.
- Lines 3178-3188: `count != self.retries + 1` is evaluated and its result dropped, and
  `start_time`, `end_time`, `motor_params_init` (V) are never assigned in the compiled code
  (part e). The disassembly of `0xfd620`-`0xfd6c4` (`arm-none-eabi-objdump -d`, the blob
  1.1.7.0 and 1.1.8.0 share): `self.retries` (`0xfd630`), plus 1 (`0xfd654`),
  `PyObject_RichCompare(count, .., Py_NE)` (`0xfd680`), the truth test (`0xfd6a4`), whose only
  branch is to the error path (`blt 0xfe944`), the result released, then line 3189's
  `verify_sys_param` lookup (`0xfd6c4`). No line from 3179 to 3188 is in the function's reported
  lines, and no reported statement names the three locals, so no path reads them.
- **WALL**: drives every motor's dir and step pins (the steppers' own) to fixed levels and back,
  broadcasts an address set to every motor on both buses, changes the z and e stall modes, runs
  the after-home protection check and the error clear, and writes out-of-tolerance parameters
  (`verify_sys_param`). All need live confirmation. **Confidence: high**.

### `set_motor_pin_dir(self, toolhead)` - pw `0x348bc`, impl `0x33bb8`, lines 2844-2858

```
2846 for obj in self.motor_closed_loop:
2847     if obj == 'x':
2848         toolhead.register_lookahead_callback(lambda <t>: self.motor_x_dir.set_digital(<t>, int(self.motor_x_dir_info[1])))
2849         toolhead.register_lookahead_callback(lambda <t>: self.motor_x_step.set_digital(<t>, int(self.motor_x_step_info[1])))
2850     elif obj == 'y':
2851         toolhead.register_lookahead_callback(lambda <t>: self.motor_y_dir.set_digital(<t>, int(self.motor_y_dir_info[1])))
2852         toolhead.register_lookahead_callback(lambda <t>: self.motor_y_step.set_digital(<t>, int(self.motor_y_step_info[1])))
2853     elif obj == 'z':
2854         toolhead.register_lookahead_callback(lambda <t>: self.motor_z_dir.set_digital(<t>, int(self.motor_z_dir_info[1])))
2855         toolhead.register_lookahead_callback(lambda <t>: self.motor_z_step.set_digital(<t>, int(self.motor_z_step_info[1])))
2856     elif obj == 'z1':
2857         toolhead.register_lookahead_callback(lambda <t>: self.motor_z1_dir.set_digital(<t>, int(self.motor_z1_dir_info[1])))
2858         toolhead.register_lookahead_callback(lambda <t>: self.motor_z1_step.set_digital(<t>, int(self.motor_z1_step_info[1])))
```

### `set_motor_pin_normal(self, toolhead)` - pw `0x339f8`, impl `0x316a0`, lines 2860-2882

```
2862 for obj in self.motor_closed_loop:
2863     if obj == 'x':
2864         x_dir_value = 1 if self.motor_x_dir_info[0].startswith('!') and int(self.motor_x_dir_info[1]) == 0 else 0
2865         x_step_value = 1 if self.motor_x_step_info[0].startswith('!') and int(self.motor_x_step_info[1]) == 0 else 0
2866         toolhead.register_lookahead_callback(lambda <t>: self.motor_x_dir.set_digital(<t>, x_dir_value))
2867         toolhead.register_lookahead_callback(lambda <t>: self.motor_x_step.set_digital(<t>, x_step_value))
2868     elif obj == 'y':
2869         y_dir_value = 1 if self.motor_y_dir_info[0].startswith('!') and int(self.motor_y_dir_info[1]) == 0 else 0
2870         y_step_value = 1 if self.motor_y_step_info[0].startswith('!') and int(self.motor_y_step_info[1]) == 0 else 0
2871         toolhead.register_lookahead_callback(lambda <t>: self.motor_y_dir.set_digital(<t>, y_dir_value))
2872         toolhead.register_lookahead_callback(lambda <t>: self.motor_y_step.set_digital(<t>, y_step_value))
2873     elif obj == 'z':
2874         z_dir_value = 1 if self.motor_z_dir_info[0].startswith('!') and int(self.motor_z_dir_info[1]) == 0 else 0
2875         z_step_value = 1 if self.motor_z_step_info[0].startswith('!') and int(self.motor_z_step_info[1]) == 0 else 0
2876         toolhead.register_lookahead_callback(lambda <t>: self.motor_z_dir.set_digital(<t>, z_dir_value))
2877         toolhead.register_lookahead_callback(lambda <t>: self.motor_z_step.set_digital(<t>, z_step_value))
2878     elif obj == 'z1':
2879         z1_dir_value = 1 if self.motor_z1_dir_info[0].startswith('!') and int(self.motor_z1_dir_info[1]) == 0 else 0
2880         z1_step_value = 1 if self.motor_z1_step_info[0].startswith('!') and int(self.motor_z1_step_info[1]) == 0 else 0
2881         toolhead.register_lookahead_callback(lambda <t>: self.motor_z1_dir.set_digital(<t>, z1_dir_value))
2882         toolhead.register_lookahead_callback(lambda <t>: self.motor_z1_step.set_digital(<t>, z1_step_value))
```

- The 16 lambdas (`lambda5`..`lambda20`) each call one pin's `set_digital(print_time, level)`
  from a lookahead callback. Dir/step levels are the config's second field for
  `set_motor_pin_dir` and 0 for `set_motor_pin_normal`. Driven inside the `set_motor_pin`
  scenarios. **WALL** (pin writes). **Confidence: high.**

### `check_motor_pin_io(self)` - pw `0xf2250` (body in pw), lines 2698-2761

```
2700 toolhead = self.printer.lookup_object('toolhead')
2701 oid = toolhead.kin.rails[2].steppers[0]._oid
2702 cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
2702                                                 'gpio_status oid=%c status=%c',
2703                                                 oid=oid)
2709 def resend_set_io(obj_info, dir_step_obj, value):
         ...                                   # nested, below
2732 objs_info = []
2733 objs = []
2734 for obj in self.motor_closed_loop:
2735     if obj == 'x':
2736         objs += [self.motor_x_dir, self.motor_x_step]
2737         objs_info += [self.motor_x_dir_info, self.motor_x_step_info]
2738     elif obj == 'y':
2739         objs += [self.motor_y_dir, self.motor_y_step]
2740         objs_info += [self.motor_y_dir_info, self.motor_y_step_info]
2741     elif obj == 'z':
2742         objs += [self.motor_z_dir, self.motor_z_step]
2743         objs_info += [self.motor_z_dir_info, self.motor_z_step_info]
2744     elif obj == 'z1':
2745         objs += [self.motor_z1_dir, self.motor_z1_step]
2746         objs_info += [self.motor_z1_dir_info, self.motor_z1_step_info]
2747 for index, obj_info in enumerate(objs_info):
2748     pin_obj = obj_info[0]
2750     if pin_obj.startswith('!'):
2751         pin_obj = pin_obj[1:]
2752     result = cmd_query_gpio.send([oid, pin_obj])
2753     if result.get('status', -1) != int(obj_info[1]):
2754         if obj_info[0].startswith('!'):
2755             logging.info('pin:%s value:%s success result:%s' % (obj_info[0], obj_info[1], str(result)))
(2756)       else:
2757             logging.info('pin:%s value:%s fail result:%s' % (obj_info[0], obj_info[1], str(result)))
2758             logging.info('resend pin:%s value:%s' % (obj_info[0], obj_info[1]))
2759             resend_set_io(obj_info, objs[index], int(obj_info[1]))
(2760)   else:
2761         logging.info('pin:%s value:%s success result:%s' % (obj_info[0], obj_info[1], str(result)))
```

- **D** `Motor_Control_check_motor_pin_io@000f2250`: closure scope (`FUN_0001a37c`) holds
  `cmd_query_gpio` (+0x8), `oid` (+0xc), `self` (+0x10), `toolhead` (+0x14), the cells
  `resend_set_io` reads. py 2701 stores `oid` into the scope. py 2709: `FUN_00019e0c(0x11ea58, ..)`
  is the CyFunction for `resend_set_io`. py 2732/2733: two `PyList_New(0)`; the first is
  `objs_info` (V order `objs_info`, `objs`), confirmed by which list gets the `*_info` pairs.
  py 2736-2746: `PyList_New(2)` + `PyNumber_InPlaceAdd` (`+=`). py 2735/2738/2741/2744:
  `PyUnicode_Equals(obj, n_x, 2)` etc., each match jumps back to the loop head (`elif` chain;
  the form `if ...: ...; continue` compiles alike, *inference* on form).
- py 2747: iteration over `objs_info` by index with `PyInt_AddObjC(index, int_1, 1, 0)` reported
  as 2747 (an optimised `enumerate`). py 2751: `PyObject_GetSlice(pin_obj, 1, 0, NULL, NULL,
  0x125700, 1)` slices with only a C start (*inference* from the argument pattern), stored back
  into `pin_obj`. py 2752: `send` on scope `cmd_query_gpio` with `[scope oid, pin_obj]`.
- py 2753: `result.get` called with `tuple_00125708` = `('status', DAT_00125538)`;
  `DAT_00125538` is `-1` (Evidence and commands, module constants). `PyNumber_Long(obj_info[1])`
  then `RichCompare(.., 3)` (`!=`). False (equal) goes to 2761.
- py 2759: direct C call `Motor_Control_check_motor_pin_io_resend_set_io(<func>, obj_info,
  objs[index], int(obj_info[1]))` (positional, bypasses the pw).
- **Branches:**
  - 2735-2744 `obj == 'x'/'y'/'z'/'z1'`: append that motor's pins; `'e'` and unknown names add
    nothing.
  - 2750 `pin_obj.startswith('!')`: strip one leading `!` for the query.
  - 2753 `result.get('status', -1) != int(obj_info[1])`: false logs success (2761).
  - 2754 (mismatch) `obj_info[0].startswith('!')`: true logs **success** (an inverted pin is never
    checked or resent); false logs fail, logs resend, calls `resend_set_io`.
  - Edges: empty `motor_closed_loop` sends nothing; `obj_info[1]` missing or non-numeric raises
    `IndexError`/`ValueError` after the query was sent; the `'status'` key missing compares `-1`;
    any exception propagates (the only caller, `set_motor_pin` 3098, is outside its `try`).
- **Calls out:** `self.printer.lookup_object('toolhead')`; `self.mcu.lookup_query_command(<two
  formats>, oid=oid)`; `cmd_query_gpio.send([oid, pin_obj])` per pin (stock `SerialRetryCommand`,
  up to 6 sends, then `printer.command_error`); `resend_set_io(...)`.
- **WALL:** 2759 on a non-inverted mismatch: `resend_set_io` rewrites that step or dir pin up to 3
  times (below).
- **G-code emitted:** none.
- **Logs:** INFO `'pin:%s value:%s success result:%s'` (2755, 2761), INFO
  `'pin:%s value:%s fail result:%s'` (2757), INFO `'resend pin:%s value:%s'` (2758), all
  pre-formatted with `%` on `(obj_info[0], obj_info[1], str(result))` / `(obj_info[0], obj_info[1])`.
- **Unclear:** none beyond conventions.
- S as above (`set_motor_pin/*`), for both checks: an inverted pin (`!`) counts as success
  whatever it reads (2754-2755 and the restore twin).
- **Confidence (D):** high - every branch arm and operand read; the `!=` and `-1` are explicit.

#### nested `resend_set_io(obj_info, dir_step_obj, value)` - pw `0xef0c4`, impl `0xed5dc`, lines 2709-2731

```
(2710) <n> = 3
2712 <pin> = obj_info[0]
2713 if <pin>.startswith('!'):
2714     <pin> = <pin>[1:]
2715 while <n> > 0:
2716     <n> -= 1
2717     toolhead.register_lookahead_callback(lambda <t>: dir_step_obj.set_digital(<t>, int(value)))
2718     self.gcode.run_script_from_command('M400')
2719     self.reactor.pause(self.reactor.monotonic() + 0.2)
2720     <result> = cmd_query_gpio.send([oid, <pin>])
2721     if <result>.get('status', -1) != int(value):
2722         if obj_info[0].startswith('!'):
2723             logging.info('pin:%s value:%s resend success result:%s' % (<pin>, value, str(<result>)))
(2724)          return
2725         logging.info('pin:%s value:%s resend fail result:%s' % (<pin>, value, str(<result>)))
(2726)   else:
2727         logging.info('pin:%s value:%s resend success result:%s' % (<pin>, value, str(<result>)))
(2728)       return
2729 self.gcode._respond_error('{"code":"key799", "msg":"Motor set pin init io status error", "values":["%s:%s"]}' % (<pin>, value))
2730 self.reactor.pause(self.reactor.monotonic() + 5.0)
2731 raise
```

- **D** `Motor_Control_check_motor_pin_io_resend_set_io@000ed5dc`: own scope (`FUN_0001a3fc`) with the
  outer scope (+0x8), `dir_step_obj` (+0xc), `value` (+0x10). `<n>`: `local_40 = int_3`, no line.
  py 2715 `RichCompare(<n>, int_0, 4)` (`>`); py 2716 `PyInt_SubtractObjC(<n>, int_1)` in place.
  Free-variable checks name `toolhead` (2717), `self` (2718/2719), `cmd_query_gpio` and `oid`
  (2720) (`RaiseClosureNameError` strings at `0x10bdd9`, `0x10a39c`, `0x10bde2`, `0x10bdf1`).
  py 2717: `FUN_00019e0c(0x11ea38, ..)` is lambda3. py 2721: `('status', -1)` and
  `PyNumber_Long(value)`, `!=`. py 2722 indexes the parameter `obj_info` (not `<pin>`). Both
  success logs end at the same `return Py_None` exit; `break` with the error block in a
  `while ... else:` compiles alike (*inference* on form).
- py 2731: `FUN_0001cb08()` is Cython's re-raise: it takes the thread's currently handled
  exception and restores it, else `PyErr_SetString(PyExc_RuntimeError, "No active exception to
  reraise")` (asm `0x1cb08-0x1cb80`; GOT slot `0x11cf68` is `PyExc_RuntimeError`). Called from
  `set_motor_pin` outside any `except`, so it raises `RuntimeError: No active exception to
  reraise` (same text as CPython).
- **Branches:**
  - 2713 `<pin>.startswith('!')`: strip for the query.
  - 2715 `<n> > 0`: at most 3 attempts.
  - 2721 `status != int(value)`: false logs resend success and returns.
  - 2722 (mismatch) `obj_info[0].startswith('!')`: true logs resend success and returns (never
    reached from `check_motor_pin_io`, which only resends non-inverted pins); false logs resend
    fail and loops.
  - After 3 failures: `key799`, pause 5 s, `RuntimeError`.
- **Calls out:** `toolhead.register_lookahead_callback(<lambda3>)`;
  `self.gcode.run_script_from_command('M400')`; `self.reactor.pause(...)`;
  `cmd_query_gpio.send([oid, <pin>])`; `self.gcode._respond_error(...)`.
- **WALL:** 2717, each attempt (up to 3): `dir_step_obj.set_digital(<print_time>, int(value))` on a
  stepper step or dir pin (`queue_digital_out`).
- **G-code emitted:** `run_script_from_command('M400')` per attempt (2718);
  `_respond_error('{"code":"key799", "msg":"Motor set pin init io status error", "values":["%s:%s"]}'
  % (<pin>, value))` (2729) after 3 failed attempts.
- **Logs:** INFO `'pin:%s value:%s resend success result:%s'` (2723, 2727), INFO
  `'pin:%s value:%s resend fail result:%s'` (2725).
- **Unclear:** local names `<n>`, `<pin>`, `<result>` (not in V); `return` vs `break` form.
- **Confidence (D):** high.

#### `lambda3` - pw `0x23818`, impl `0x234d4`, line 2717

`lambda <t>: dir_step_obj.set_digital(<t>, int(value))` - METH_O (flags 8 at `0x11ea38`), so the
parameter name is not in the binary. `int(value)` is `PyNumber_Long` unless already an exact
`int`. Argument order checked (`local_30[0] = <t>`, `[1] = int(value)`).

### `check_motor_pin_io_restore(self)` - pw `0x101c54` (body in pw), lines 2763-2826

```
2765 toolhead = self.printer.lookup_object('toolhead')
2766 oid = toolhead.kin.rails[2].steppers[0]._oid
2767 cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
2767                                                 'gpio_status oid=%c status=%c',
2768                                                 oid=oid)
2773 def resend_set_io(obj_info, dir_step_obj, value):
         ...                                   # nested, below
2796 objs_info = []
2797 objs = []
2798 for obj in self.motor_closed_loop:
2799     if obj == 'x':
2800         objs += [self.motor_x_dir, self.motor_x_step]
2801         objs_info += [self.motor_x_dir_info, self.motor_x_step_info]
2802     elif obj == 'y':
2803         objs += [self.motor_y_dir, self.motor_y_step]
2804         objs_info += [self.motor_y_dir_info, self.motor_y_step_info]
2805     elif obj == 'z':
2806         objs += [self.motor_z_dir, self.motor_z_step]
2807         objs_info += [self.motor_z_dir_info, self.motor_z_step_info]
2808     elif obj == 'z1':
2809         objs += [self.motor_z1_dir, self.motor_z1_step]
2810         objs_info += [self.motor_z1_dir_info, self.motor_z1_step_info]
2811 for index, obj_info in enumerate(objs_info):
2812     pin_obj = obj_info[0]
2814     if pin_obj.startswith('!'):
2815         pin_obj = pin_obj[1:]
2816     value = 1 if obj_info[0].startswith('!') else 0
2817     result = cmd_query_gpio.send([oid, pin_obj])
2818     if result.get('status', -1) != 0:
2819         if obj_info[0].startswith('!'):
2820             logging.info('pin:%s value:%s success result:%s' % (obj_info[0], value, str(result)))
(2821)       else:
2822             logging.info('pin:%s value:%s fail result:%s' % (obj_info[0], value, str(result)))
2823             logging.info('resend pin:%s value:%s' % (obj_info[0], value))
2824             resend_set_io(obj_info, objs[index], value)
(2825)   else:
2826         logging.info('pin:%s value:%s success result:%s' % (obj_info[0], value, str(result)))
```

- **D** `Motor_Control_check_motor_pin_io_restore@00101c54`: same skeleton and scope layout as
  `check_motor_pin_io` (2765-2811 mirror 2700-2747). Differences:
  - py 2816: a second `obj_info[0].startswith('!')` test whose truth is kept as a C integer
    (`bVar14 = iVar12 != 0`) and later boxed with `PyLong_FromLong` (2820-2824). So `value` is a C
    long 0/1, an `int` in Python (V has `value`). Source form `1 if ... else 0` is *inference*;
    a plain `startswith` result would box as `True`/`False`. Lead: the idle360 log prints
    `pin:!PB7 value:1`.
  - py 2818: `FUN_000febe8(result.get('status', -1), int_0)` is `__Pyx_PyInt_NeObjC` with intval 0
    (identical objects give `Py_False`, a PyLong gives `Py_True` iff its size is non-zero, a float
    compares with 0.0, else `RichCompare(.., 3)`; asm `0xfebe8-0xfeca4`). So the restore compares
    with `0`, not with `value`.
  - py 2824: direct C call `Motor_Control_check_motor_pin_io_restore_resend_set_io(<func>, obj_info,
    objs[index], PyLong_FromLong(value))`.
- **Branches:**
  - 2799-2808 as in `check_motor_pin_io`.
  - 2818 `status != 0`: false logs success (2826).
  - 2819 (non-zero) `obj_info[0].startswith('!')`: true logs **success** without a resend, even
    though the restore drove the inverted pin physically low and it reads high; false logs fail,
    logs resend, calls `resend_set_io(obj_info, objs[index], value)` (value `0` there).
  - Edges as in `check_motor_pin_io`; here `obj_info[1]` is never read, so a pin-only config line
    does not fail.
- **Calls out:** as in `check_motor_pin_io`.
- **WALL:** 2824 on a non-inverted pin that reads non-zero: `resend_set_io` rewrites it to `0` up
  to 3 times.
- **G-code emitted:** none.
- **Logs:** INFO `'pin:%s value:%s success result:%s'` (2820, 2826), INFO
  `'pin:%s value:%s fail result:%s'` (2822), INFO `'resend pin:%s value:%s'` (2823), arguments
  `(obj_info[0], value, str(result))` / `(obj_info[0], value)`.
- **Unclear:** the source form of line 2816.
- **Confidence (D):** high.

#### nested `resend_set_io(obj_info, dir_step_obj, value)` - pw `0xf3d2c`, impl `0xf2258`, lines 2773-2795

```
(2774) <n> = 3
2776 <pin> = obj_info[0]
2777 if <pin>.startswith('!'):
2778     <pin> = <pin>[1:]
2779 while <n> > 0:
2780     <n> -= 1
2781     toolhead.register_lookahead_callback(lambda <t>: dir_step_obj.set_digital(<t>, int(value)))
2782     self.gcode.run_script_from_command('M400')
2783     self.reactor.pause(self.reactor.monotonic() + 0.2)
2784     <result> = cmd_query_gpio.send([oid, <pin>])
2785     if <result>.get('status', -1) != int(value):
2786         if obj_info[0].startswith('!'):
2787             logging.info('pin:%s value:%s resend success result:%s' % (<pin>, value, str(<result>)))
(2788)          return
2789         logging.info('pin:%s value:%s resend fail result:%s' % (<pin>, value, str(<result>)))
(2790)   else:
2791         logging.info('pin:%s value:%s resend success result:%s' % (<pin>, value, str(<result>)))
(2792)       return
2793 self.gcode._respond_error('{"code":"key800", "msg":"Motor set pin restore io status error", "values":["%s:%s"]}' % (<pin>, value))
2794 self.reactor.pause(self.reactor.monotonic() + 5.0)
2795 raise
```

- **D** `Motor_Control_check_motor_pin_io_restore_resend_set_io@000f2258`: identical call and compare
  sequence to the `check_motor_pin_io` version (side-by-side, every helper, constant and format in
  the same order), shifted by 64 lines; lambda def `0x11ea68` (lambda4); message `key800`. Note it
  compares with `int(value)` (here `0`), while its caller compared with `0` directly: same result
  for the values the caller passes.
- **Branches / Calls out / WALL / Logs:** as the `check_motor_pin_io` version, with `key800`.
  WALL: 2781 `dir_step_obj.set_digital(<print_time>, int(value))`, up to 3 times.
- **G-code emitted:** `M400` per attempt (2782); `_respond_error(key800 % (<pin>, value))` (2793).
- **Unclear:** placeholder names as above.
- **Confidence (D):** high.

#### `lambda4` - pw `0x23b60`, impl `0x2381c`, line 2781

`lambda <t>: dir_step_obj.set_digital(<t>, int(value))`, METH_O, argument order checked.

### `motor_read_all_pin_io_status(self, gcmd)` - pw `0x35a58`, impl `0x34a7c`, lines 2829-2842

```
2830 toolhead = self.printer.lookup_object('toolhead')
2831 oid = toolhead.kin.rails[2].steppers[0]._oid
2832 cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
2832                                                 'gpio_status oid=%c status=%c',
2833                                                 oid=oid)
2834 objs_info = [self.motor_x_dir_info, self.motor_x_step_info, self.motor_y_dir_info, self.motor_y_step_info,
2835              self.motor_z_dir_info, self.motor_z_step_info, self.motor_z1_dir_info, self.motor_z1_step_info]
2836 for index, obj_info in enumerate(objs_info):
2837     pin_obj = obj_info[0]
2839     if obj_info[0] == '!PB7':
(2840)       pin_obj = 'PB7'
2841     result = cmd_query_gpio.send([oid, pin_obj])
2842     self.gcode.respond_info('get pin:%s status:%s' % (obj_info[0], str(result)))
```

- S `motor_read_all_pin_io_status/stock_board`: 8 queries; only the literal `'!PB7'` loses its
  `!` (line 2839), any other inverted pin would be queried with it. **Confidence: high.**

### `motor_read_pin_io(self, gcmd)` - pw `0x74c1c`, impl `0x744a8`, lines 760-767

```
761 pin = gcmd.get('PIN')
762 toolhead = self.printer.lookup_object('toolhead')
763 oid = toolhead.kin.rails[2].steppers[0]._oid
764 cmd_query_gpio = self.mcu.lookup_query_command('query_gpio_status oid=%c gpio_pin=%c',
764                                                 'gpio_status oid=%c status=%c',
765                                                 oid=oid)
766 result = cmd_query_gpio.send([oid, pin])
767 self.gcode.respond_info(str(result))
```

- S `motor_read_pin_io/pb15` (the help text's example), `/no_pin` (`key251` missing `PIN`, a
  normal G-code error). **Confidence: high.**

### `set_z_stall_mode(self)` - pw `0xf57cc` (body in pw), lines 2884-2909

```
2886 cmd = Motor_cmd.get('stall_mode')
2887 for obj in self.motor_closed_loop:
(2888)   motor_addr_num = 0
2889     if obj == 'z':
(2890)       motor_addr_num = 3
2891     elif obj == 'z1':
(2892)       motor_addr_num = 4
(2893)   else:
(2894)       continue
(2895)   count = 3
2896     while count > 0:
2897         addr = Motor_Addr.get(str(motor_addr_num))
2898         result = self.box_action.motor_send_data(addr, cmd, 0.05, data=self.parse.parse_num_to_byte(2), retries_en=False)
2899         if result:
2900             motor_status = result[5:result[2] - 3 + 5]
2901             if motor_status == b'\x02':
2902                 logging.info('stall mode change motor8%s: send:%s recv:%s' % (motor_addr_num, self.parse.parse_num_to_byte(2), motor_status))
(2903)               break
2904         self.reactor.pause(self.reactor.monotonic() + 0.05)
2905         count -= 1
2906     if count == 0:
2907         self.gcode._respond_error('{"code":"key801", "msg":"Motor %s set_z_stall_mode failed, exceeding maximum retry count", "values":["z"]}' % motor_addr_num)
2908         self.reactor.pause(self.reactor.monotonic() + 5.0)
2909         raise
```

- S `set_z_stall_mode/answers_2` (stall mode 2 on `0x83` and `0x84`, `Motor_cmd['stall_mode']`
  `0x11`), `/answers_other` and `/no_answer` (3 tries, `key801`, 5 s, bare `raise`).
- **WALL**: changes the z motors' stall-pin mode. **Confidence: high.**

### `set_e_stall_mode(self)` - pw `0x31698` (body in pw), lines 2911-2931

```
2913 data_byte = self.parse.parse_num_to_byte(2)
2914 addr = self.bytes_to_int(Motor_Addr.get('1'))
2915 cmd = self.bytes_to_int(Motor_cmd.get('stall_mode'))
2916 data = self.bytes_to_int(data_byte, is_data_obj=True)
2917 data_send = self.data_pack(addr, cmd, data)
(2918) count = 3
2919 while count > 0:
2920     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
2921     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
(2922)   result = ''
2923     if params.get('read'):
2924         result = params.get('read')[:-1]
2925         motor_status = result[5:result[2] - 3 + 5]
2926         if motor_status == b'\x02':
2927             logging.info('stall mode change motor_e: send:%s recv:%s' % (data_byte, motor_status))
(2928)           break
2929     count -= 1
2930     if count == 0:
2931         self.gcode._respond_error('{"code":"key802", "msg":"Motor e set_e_stall_mode failed, exceeding maximum retry count", "values":["e"]}')
```

- S `set_e_stall_mode/answers_2`, `/no_answer` (3 tries, `key802`, no raise).
- **WALL**: changes the extruder motor's stall-pin mode. **Confidence: high.**

## Motor_Control - stall pins, extruder retry and force stop

Statement lines checked against the reported
lines of every function, branches driven. The stall pins are registered with stock
`extras/buttons.py` (`button_stall_pin_init`), whose callbacks run on the reactor with
`(eventtime, state)`.

### `web_force_stop(self, web_request)` - pw `0xd2eec`, impl `0xd26ac`, lines 196-202

```
198 systime = self.reactor.monotonic()
199 print_time = self.enable_pin_pa9.get_mcu().estimated_print_time(systime)
200 self.enable_pin_pa9.set_digital(print_time + 0.1, 0)
201 self.gcode.respond_info('force stop,set !PA9 value=0')
202 web_request.send({'result': 'success'})
```

### `force_stop(self)` - pw `0xd37b0` (METH_O, one function), lines 203-207

```
204 systime = self.reactor.monotonic()
205 print_time = self.enable_pin_pa9.get_mcu().estimated_print_time(systime)
206 self.enable_pin_pa9.set_digital(print_time + 0.1, 0)
207 self.gcode.respond_info('force stop,set !PA9 value=0')
```

- S `force_stop/enable_pin`, `web_force_stop/request`: `enable_pin_pa9.set_digital(print_time +
  0.1, 0)` with `print_time` from the MCU's estimate; the webhook also answers
  `{'result': 'success'}`. No printer-state gate, no parameters.
- **WALL**: drives the inverted `!PA9` output to its inactive level 0.1 s ahead, outside the
  toolhead queue. On the stock board x, y, z and z1 all use `enable_pin: !PA9`
  (`F008_CR0CN240319C13/printer.cfg:61`, `:75`, `:88`, `:101`), so *inference*: it disables the
  four stepper drivers. **Confidence: high** (code); effect live.

### `_button_handler_x(self, eventtime, state)` - pw `0x6a7d8`, impl `0x6a4f4`, lines 1335-1338

```
1336 if state and self.is_ready and not self.is_homing:
1338     self.check_protection_code(MOTOR_NUM[0])
```

### `_button_handler_y(self, eventtime, state)` - pw `0x6a2d4`, impl `0x69ff0`, lines 1339-1341

```
1340 if state and self.is_ready and not self.is_homing:
1341     self.check_protection_code(MOTOR_NUM[1])
```

### `_button_handler_z(self, eventtime, state)` - pw `0x69dd0`, impl `0x69b4c`, lines 1342-1344

```
1343 if state and self.is_ready:
1344     self.check_protection_code(MOTOR_NUM[2])
```

### `_button_handler_z1(self, eventtime, state)` - pw `0x6992c`, impl `0x696a8`, lines 1345-1347

```
1346 if state and self.is_ready:
1347     self.check_protection_code(MOTOR_NUM[3])
```

- S `_button_handler_x/stall_ready` (`check_protection_code(1)`), `/stall_homing`,
  `/stall_not_ready`, `/release` (nothing); `_button_handler_y/stall_ready` (2);
  `_button_handler_z/stall_homing` (3: z and z1 do not test `is_homing`);
  `_button_handler_z1/stall_ready` (4). **Confidence: high.**

### `_button_handler_e(self, eventtime, state)` - pw `0xd4d0c`, impl `0xd37b8`, lines 1348-1367

```
1349 self.gcode.respond_info('extruder stall state:%s' % state)
1350 if state and self.is_ready:
1351     self.gcode.respond_info('send_event motor_control:extruder_motor_err_state')
1352     self.printer.send_event('motor_control:extruder_motor_err_state')
1353 elif not state and self.is_ready:
1354     self.gcode.respond_info('send_event motor_control:extruder_motor_err_clear')
1355     if not self.is_ready:
(1356)       return
1357     if (self.auto_retry and self.printer.lookup_object('print_stats').state == 'printing'
1358             and self.printer.lookup_object('box', None) and self.printer.lookup_object('box').box_action.Tn_action_flag is False
1359             and self.printer.lookup_object('filament_rack', None) and self.printer.lookup_object('filament_rack').remain_material.type):
1360         self.gcode.respond_info('send_event motor_control:extruder_motor_retry')
1361         self.reactor.register_callback(self.extruder_motor_retry)
(1362)       return
1363     while self.wait_auto_retry_end:
1364         if self.printer.is_shutdown():
(1365)           break
1366         self.reactor.pause(self.reactor.monotonic() + 0.2)
1367     self.printer.send_event('motor_control:extruder_motor_err_clear')
```

- S `_button_handler_e/`: `stall_ready` (`motor_control:extruder_motor_err_state`),
  `release_auto_retry` (printing, box idle, a spool type: `reactor.register_callback
  (self.extruder_motor_retry)`), `release_not_printing` and `release_box_busy`
  (`motor_control:extruder_motor_err_clear`), `release_wait_retry` (`wait_auto_retry_end`
  true: 0.2 s pauses until `printer.is_shutdown()`, then the clear event), `release_not_ready`.
- `auto_retry` and `wait_auto_retry_end` are reset only by the last two lines of
  `cmd_MOTOR_EXTRUDER_RETRY_PROCESS`; if that command fails or never runs, every later release
  waits in the loop until shutdown (part f2; `notes/issues/motor_control_wrapper.md`).
  **Confidence: high.**

### `extruder_motor_err_state_query(self)` - pw `0x707e0` (`mov r0, r1; b 0x6c1ac`), impl `0x6c1ac`, lines 1264-1306

```
1265 if not self.is_ready:
(1266)   return
(1267) is_extruder = True
(1268) error_code_flag = False
(1269) warning_code_flag = False
1270 motor_model = {'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5': 'e'}
(1271) num = 5
1272 data_byte = self.parse.parse_num_to_byte(11)
1273 addr = self.bytes_to_int(Motor_Addr.get('1'))
1274 cmd = self.bytes_to_int(Motor_cmd.get('protection'))
1275 data = self.bytes_to_int(data_byte, is_data_obj=True)
1276 data_send = self.data_pack(addr, cmd, data)
1277 logging.info('data_send:%s', data_send)
1278 params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
1279 self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
1280 result = params.get('read')[:-1]
1281 if result:
1282     motor_status = result[5:result[2] - 3 + 5]
(1283)   binary_str = ''
1284     for byte_obj in motor_status:
1285         binary_str += bin(byte_obj)[2:].zfill(8)[::-1]
1286     error_code = binary_str[0:32]
1287     warning_code = binary_str[32:]
1289     if '1' in error_code and error_code not in self.motor_error_code[str(num)]:
1290         for i in range(len(error_code)):
1291             if int(error_code[i]):
(1292)               error_code_flag = True
1293                 if not (self.auto_retry and self.printer.lookup_object('print_stats').state == 'printing'
1294                         and self.printer.lookup_object('box', None) and self.printer.lookup_object('box').box_action.Tn_action_flag is False
1295                         and self.printer.lookup_object('filament_rack', None) and self.printer.lookup_object('filament_rack').remain_material.type):
1296                     self.gcode._respond_error('{"code":"%s", "msg":"error_code %s", "values":["%s"]}' % (motor_error_dict.get(str(i))[0], motor_error_dict.get(str(i))[2], motor_model.get(str(num))))
1298                 self.printer.send_event('box:handle_motor_extruder_error')
1299                 logging.info('box:handle_motor_extruder_error start')
1300         if error_code_flag: self.motor_error_code[str(num)].append(error_code)
1301     if '1' in warning_code and warning_code not in self.motor_warning_code[str(num)]:
1302         for i in range(len(warning_code)):
1303             if int(warning_code[i]):
(1304)               warning_code_flag = True
1305                 self.gcode._respond_error('{"code":"%s", "msg":"warning_code %s", "values":["%s"]}' % (motor_warning_dict.get(str(i))[0], motor_warning_dict.get(str(i))[2], motor_model.get(str(num))))
1306         if warning_code_flag: self.motor_warning_code[str(num)].append(warning_code)
```

- The `motor_control:extruder_motor_err_state` handler. The query goes to `0x81` on the nozzle
  MCU's bus (line 1273, `Motor_Addr.get('1')`). S `extruder_motor_err_state_query/no_error`,
  `/error_auto_retry` (no screen error, `box:handle_motor_extruder_error` sent),
  `/error_no_auto_retry` (screen error `key783` and the box event). **Confidence: high.**

### `extruder_motor_err_clear(self)` - pw `0x6c1a4` (METH_O, one function), lines 1309-1324

```
1310 logging.info('motor_control extruder_motor_err_clear start')
1311 if not self.is_ready:
(1312)   return
1314 print_stats = self.printer.lookup_object('print_stats')
1315 logging.info('motor_control print_stats.state:%s' % print_stats.state)
1316 if print_stats.state == 'printing' and self.printer.lookup_object('pause_resume').pause_start == False:
1317     logging.info('motor_control start PAUSE...')
1318     self.gcode.run_script_from_command('PAUSE')
1319     logging.info('motor_control PAUSE END')
1320     self.gcode.run_script_from_command('M400')
1321     logging.info('motor_control end PAUSE...')
1322 self.gcode.run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
1323 self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
1324 logging.info('motor_control extruder_motor_err_clear end')
```

- The `motor_control:extruder_motor_err_clear` handler. S `extruder_motor_err_clear/printing`
  (`PAUSE`, `M400`, then `SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0` and
  `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`), `/standby` (the last two only), `/not_ready`.
- **WALL**: pauses a running print from a reactor callback through
  `run_script_from_command`, and disables the extruder stepper. **Confidence: high.**

### `extruder_motor_retry(self, eventtime)` - pw `0x6ae14`, impl `0x6a9f8`, lines 1326-1333

```
1328 self.wait_auto_retry_end = True
1329 self.auto_retry = False
1330 box = self.printer.lookup_object('box', None)
1331 if box:
1332     logging.info('start box.flush_material')
1333     self.gcode.run_script('MOTOR_EXTRUDER_RETRY_PROCESS')
```

- S `extruder_motor_retry/box` (`gcode.run_script('MOTOR_EXTRUDER_RETRY_PROCESS')`), `/no_box`.
  **Confidence: high.**

### `cmd_MOTOR_EXTRUDER_RETRY_PROCESS(self, gcmd)` - pw `0xab9ec`, impl `0xa5be0`, lines 1611-1680

```
1612 logging.info('hys: MOTOR_EXTRUDER_RETRY_PROCESS start')
1613 self.gcode.run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')
1614 self.gcode.run_script_from_command('MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5')
1616 self.gcode.run_script_from_command('M400')
1618 src_temp = self.printer.lookup_object('extruder').heater.target_temp
1619 src_pos = self.toolhead.get_position()
1620 self.gcode.respond_info('velocity: %s, accel: %s, speed: %s' % (
1621     self.printer.lookup_object('gcode_move').speed * 60,
1622     self.toolhead.get_max_accel(),
1623     self.printer.lookup_object('gcode_move').speed_factor))
1624 self.printer.lookup_object('box').box_action.box_save.save_printer_accel(self.printer.lookup_object('gcode_move').speed * 60,
1625     self.toolhead.get_max_accel(), self.printer.lookup_object('gcode_move').speed_factor)
1627 toolhead = self.printer.lookup_object('toolhead')
1628 max_z = toolhead.kin.limits[2][1]
1629 act_z = toolhead.get_position()[2]
(1630) move_z = 0.0
1631 if max_z - act_z >= 2.0:
(1632)   move_z = 2.0
1633 elif max_z - act_z >= 1.0:
(1634)   move_z = 1.0
1635 logging.info('hys: max_z = %.2f, act_z = %.2f, move_z = %.2f' % (max_z, act_z, move_z))
(1636) if move_z:
1638     self.gcode.run_script_from_command('G91')
1639     self.gcode.run_script_from_command('G0 Z%.2f F300' % move_z)
1640     self.gcode.run_script_from_command('G90')
1642 remain_material = self.printer.lookup_object('filament_rack').remain_material
1643 temp = self.printer.lookup_object('box').box_action.get_material_target_max_temp(type=remain_material.type)
1644 speed = self.printer.lookup_object('box').box_action.get_material_max_extrusion_speed(type=remain_material.type)
1645 velocity = self.printer.lookup_object('box').box_action.boxcfg.Tn_extrude_velocity[0] * 0.8 if speed is None else speed * 60 * 0.8
1647 self.gcode.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
1649 self.gcode.run_script_from_command('M104 S%s' % temp)
1650 self.gcode.run_script_from_command('G91')
1651 self.gcode.run_script_from_command('G0 E0.01 F60')
1652 self.gcode.run_script_from_command('G90')
1654 self.gcode.run_script_from_command('G4 P30000')
1655 self.gcode.run_script_from_command('M400')
1657 self.gcode.run_script_from_command('G91')
1658 self.gcode.run_script_from_command('G0 E-1 F%.2f' % velocity)
1659 self.gcode.run_script_from_command('G0 E70 F%.2f' % velocity)
1660 self.gcode.run_script_from_command('G90')
1661 self.gcode.run_script_from_command('M400')
1662 self.gcode.run_script_from_command('BOX_NOZZLE_CLEAN')
1663 self.gcode.run_script_from_command('M400')
1665 self.gcode.run_script_from_command('M104 S%s' % src_temp)
1666 self.gcode.run_script_from_command('G91')
1667 self.gcode.run_script_from_command('G0 E0.01 F60')
1668 self.gcode.run_script_from_command('G90')
1670 self.gcode.run_script_from_command('G0 X%.2f Y%.2f F9000' % (src_pos[0], src_pos[1]))
(1671) if move_z:
1672     self.gcode.run_script_from_command('G91')
1673     self.gcode.run_script_from_command('G0 Z-%s F300' % move_z)
1674     self.gcode.run_script_from_command('G90')
1676 self.printer.lookup_object('box').box_action.box_save.restore_printer_accel()
1677 logging.info('hys: MOTOR_EXTRUDER_RETRY_PROCESS end')
1679 self.auto_retry = True
1680 self.wait_auto_retry_end = False
```

- S `cmd_MOTOR_EXTRUDER_RETRY_PROCESS/` with the stock board's Z range (-10..360), max accel
  30000, box's compiled `Tn_extrude_velocity` `(360,)`, a PLA spool and a 220 C target:
  - `z_room_2` (Z 10): `SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0`,
    `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`, `M400`, `save_printer_accel(3000.0, 30000.0, 1.0)`,
    `G91`, `G0 Z2.00 F300`, `G90`, `BOX_GO_TO_EXTRUDE_POS`, `M104 S250`, `G91`,
    `G0 E0.01 F60`, `G90`, `G4 P30000`, `M400`, `G91`, `G0 E-1 F480.00`, `G0 E70 F480.00`,
    `G90`, `M400`, `BOX_NOZZLE_CLEAN`, `M400`, `M104 S220.0`, `G91`, `G0 E0.01 F60`, `G90`,
    `G0 X100.00 Y150.00 F9000`, `G91`, `G0 Z-2.0 F300`, `G90`, `restore_printer_accel()`.
  - `z_room_1` (Z 358.5): the same with `Z1.00` / `Z-1.0`; `z_room_0` (Z 359.5): no Z moves.
  - `no_material_speed`: `F288.00` (`Tn_extrude_velocity[0] * 0.8`) instead of
    `material speed * 60 * 0.8`.
- **WALL**: the whole method moves the toolhead (Z lift, purge position, X/Y return, Z drop),
  extrudes 70 mm, changes the hotend temperature and waits 30 s without a temperature wait. It
  has no gate: any console can run `MOTOR_EXTRUDER_RETRY_PROCESS`. All need live
  confirmation. **Confidence: high** (D + S).

## Motor_Control - the remaining G-code commands, motors 1-4

Statement lines checked against the reported
lines, branches driven. Unlike `motor_read485_addr`, these call their `motor_extruder_*` twin
first and return when it returns something truthy; the twin itself returns `False` when
`EXTRUDER` is empty (part g2). All send through `box_action.motor_send_data` with
`retries_en=False`.

### `motor_reboot(self, gcmd)` - pw `0x6658c`, impl `0x65c3c`, lines 1559-1569

The `MOTOR_REBOOT` command (`motor_reboot_help` at class-body line 1558).

```
1560 if not self.validate_num_params(gcmd):
(1561)   return
1562 if self.motor_extruder_reboot(gcmd):
(1563)   return
1564 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1565 if num:
1566     addr = Motor_Addr.get(str(num))
1567     cmd = Motor_cmd.get('reboot')
(1568)   data = b'\x00'
1569     self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data, retries_en=False)
```

- S `motor_reboot/num_1` (`01 00` to `0x81`, `TIMEOUT_MAX`), `/extruder` (the twin).
- **WALL**: reboots the motor board. **Confidence: high.**

### `motor_encoder_calibrate_official(self, gcmd)` - pw `0x65a88`, impl `0x64a80`, lines 1571-1597

The `MOTOR_ENCODER_CALIBRATE_OFFICIAL` command.

```
1572 if not self.validate_num_params(gcmd):
(1573)   return
1574 if self.motor_extruder_encoder_calibrate_official(gcmd):
(1575)   return
1576 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1577 if num:
1578     addr = Motor_Addr.get(str(num))
1579     cmd = Motor_cmd.get('encoder_calibrate_official')
(1580)   data = b'\x00'
1581     result = self.box_action.motor_send_data(addr, cmd, 60, data=data, retries_en=False)
1582     if result:
(1583)       status = ''
1584         state = result[5:result[2] - 3 + 5]
(1585)       <blank or comment>
1586         first_byte = state[0]
1587         if first_byte == 12:
(1588)           status = '校准成功'
1589         elif first_byte == 0:
(1590)           status = '没有运行校准'
1591         elif first_byte == 4:
(1592)           status = '正在进行自校准'
1593         elif first_byte == 8:
(1594)           status = '运行校准失败'
(1595)       else:
(1596)           status = '未知的状态返回值'
1597         self.gcode.respond_info('编码器磁场一键校准 status:%s' % status)
```

- S `motor_encoder_calibrate_official/` `success` (12), `not_run` (0), `running` (4), `failed` (8), `unknown`, `no_reply`; a 60 s wait.
- **WALL**: runs the motor's encoder calibration, which turns the motor. **Confidence: high.**

### `motor_elec_offset_calibrate_all(self, gcmd)` - pw `0x648d8`, impl `0x64494`, lines 1599-1603

The `MOTOR_ELEC_OFFSET_CALIBRATE_ALL` command.

```
1600 self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=1')
1601 self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=2')
1602 self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=3')
1603 self.gcode.run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=4')
```

- S `motor_elec_offset_calibrate_all/all`: `MOTOR_ELEC_OFFSET_CALIBRATE NUM=1..4` through `run_script_from_command`.
- **WALL**: calibrates all four motors in turn. **Confidence: high.**

### `motor_elec_offset_calibrate(self, gcmd)` - pw `0x642e0`, impl `0x62a98`, lines 1683-1711

The `MOTOR_ELEC_OFFSET_CALIBRATE` command.

```
1684 if not self.validate_num_params(gcmd):
(1685)   return
1686 if self.motor_extruder_elec_offset_calibrate(gcmd):
(1687)   return
1688 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1689 if num:
1690     addr = Motor_Addr.get(str(num))
1691     cmd = Motor_cmd.get('elec_offset_calibrate')
(1692)   data = b'\x00'
1693     result = self.box_action.motor_send_data(addr, cmd, 60, data=data, retries_en=False)
1694     if result:
(1695)       status = ''
1696         state = result[5:result[2] - 3 + 5]
(1697)       <blank or comment>
1698         first_byte = state[0]
1699         if first_byte == 0:
(1700)           status = '校准失败'
1701         elif first_byte == 1:
(1702)           status = '校准成功'
(1703)       else:
(1704)           status = '未知的状态返回值'
(1705)       <blank or comment>
1706         bytes_2_5 = state[1:5]
1707         deg = struct.unpack('<f', bytes_2_5)[0]
(1708)       <blank or comment>
1709         bytes_6_9 = state[5:9]
1710         pulse = struct.unpack('<f', bytes_6_9)[0]
1711         self.gcode.respond_info('电零位一键校准 status:%s, 校准结果的最大偏差:%s°, 校准结果均值:%spulse' % (status, deg, pulse))
```

- S `motor_elec_offset_calibrate/` `success`, `failed`, `unknown`, `no_reply`, `one_byte` (`struct.error`, a shutdown under `gcode.py:341-344`); both values in the reply are unpacked as `'<f'`.
- **WALL**: runs the electrical-offset calibration, which turns the motor. **Confidence: high.**

### `motor_boot(self, gcmd)` - pw `0x628e4`, impl `0x61f88`, lines 1713-1723

The `MOTOR_BOOT` command.

```
1714 if not self.validate_num_params(gcmd):
(1715)   return
1716 if self.motor_extruder_boot(gcmd):
(1717)   return
1718 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1719 if num:
1720     addr = Motor_Addr.get(str(num))
1721     cmd = Motor_cmd.get('boot')
(1722)   data = b'\x00'
1723     self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data, retries_en=False)
```

- S `motor_boot/num_1` (`0b 00`, `TIMEOUT_MAX`).
- **WALL**: puts the motor board into its bootloader. **Confidence: high.**

### `motor_set485_addr(self, gcmd)` - pw `0x60ea0`, impl `0x60578`, lines 1742-1752

The `MOTOR_SET_ADDR` command.

```
1743 if not self.validate_num_params(gcmd):
(1744)   return
1745 if self.motor_extruder_set485_addr(gcmd):
(1746)   return
1747 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1748 if num:
1749     addr = Motor_Addr.get(str(num))
1750     cmd = Motor_cmd.get('set485_addr')
(1751)   data = b'\x01'
1752     self.box_action.motor_send_data(addr, cmd, 0.05, data=data, retries_en=False)
```

- S `motor_set485_addr/num_1`, `/num_9_broadcast` (`ff 0e 01` with 0.05 s: the frame of the live discovery broadcast).
- **WALL**: address assignment on the bus. **Confidence: high.**

### `motor_control(self, gcmd)` - pw `0x603c4`, impl `0x5ec5c`, lines 1755-1787

The `MOTOR_CONTROL` command.

```
1756 if not self.validate_num_params(gcmd):
(1757)   return
1758 if not self.validate_data_params(gcmd):
(1759)   return
1760 if self.motor_extruder_control(gcmd):
(1761)   return
1762 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1763 data = gcmd.get_int('DATA', None, minval=1, maxval=12)
1764 if num:
1765     addr = Motor_Addr.get(str(num))
1766     cmd = Motor_cmd.get('control')
1767     data_byte = self.parse.parse_num_to_byte(data)
1768     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
1769     if result:
1770         motor_status = result[5:result[2] - 3 + 5]
1771         if data == 4:
(1772)           en_pin_state = '未知'
(1773)           control_switch_state = '未知'
(1774)           pwm_state = '未知'
1775             if motor_status[0] == 0:
(1776)               en_pin_state = '低'
1777             elif motor_status[0] == 1:
(1778)               en_pin_state = '高'
1779             if motor_status[1] == 0:
(1780)               control_switch_state = '关闭'
1781             elif motor_status[1] == 1:
(1782)               control_switch_state = '开启'
1783             if motor_status[2] == 0:
(1784)               pwm_state = '关闭'
1785             elif motor_status[2] == 1:
(1786)               pwm_state = '开启'
1787             self.gcode.respond_info('电机控制使能状态:%s EN脚电平当前:%s, 控制器当前:%s, pwm输出当前:%s' % (motor_status, en_pin_state, control_switch_state, pwm_state))
```

- S `motor_control/` `disable` (`DATA=1`), `enable` (`DATA=2`), `status_on` / `status_off` / `status_unknown` (`DATA=4`, three status bytes), `no_reply`, `data_0` and `data_13` (**`TypeError`**: admitted by the validator, `None` after the handler's own re-read, then `parse_num_to_byte(None)`), `extruder` (the twin).
- Callers: `check_protection_code` (`DATA=1` to all motors), stock `extras/belt_mdl.py:238-248`, `master-server`.
- **WALL**: enables, disables or reconfigures the motor controller. **Confidence: high.**

### `motor_get(self, gcmd)` - pw `0x53360`, impl `0x51524`, lines 1970-1991

The `MOTOR_GET` command (motors 1-4; `EXTRUDER` goes to the twin).

```
1971 if not self.validate_num_params(gcmd):
(1972)   return
1973 if not self.validate_data_params(gcmd):
(1974)   return
1975 if self.motor_extruder_get(gcmd):
(1976)   return
1977 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
1978 data = gcmd.get_int('DATA', None, minval=1, maxval=12)
1979 if num:
1980     addr = Motor_Addr.get(str(num))
1981     cmd = Motor_cmd.get('get')
1982     data_byte = self.parse.parse_num_to_byte(data)
1983     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
1984     if result:
1985         motor_status = result[5:result[2] - 3 + 5]
(1986)       value = ''
1987         if data in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18):
1988             value = struct.unpack('<f', motor_status)[0]
1989         elif data in (11, 12, 13, 14, 15, 16):
1990             value = struct.unpack('<I', motor_status)[0]
1991         self.gcode.respond_info('系统所支持变量当前值%s: result:%s value:%s' % (data_byte, motor_status, value))
```

- S `motor_get/` `float` (`DATA=1`), `uint` (`DATA=11`), `data_12`, `no_reply`, `data_0` and `data_13` (**`TypeError`** as above). `DATA` 13-18 cannot reach the parse (`maxval=12`). It does not write `_stats_motor_get_value`; the extruder twin does (`stats`, above).
- **Confidence: high.**

### `motor_version(self, gcmd)` - pw `0x4397c`, impl `0x41838`, lines 2350-2385

The `MOTOR_VERSION` command.

```
2351 if not self.validate_num_params(gcmd):
(2352)   return
2353 if not self.validate_data_params(gcmd):
(2354)   return
2355 if self.motor_extruder_version(gcmd):
(2356)   return
2357 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
2358 data = gcmd.get_int('DATA', None, minval=0, maxval=10)
2359 if num:
2360     addr = Motor_Addr.get(str(num))
2361     cmd = Motor_cmd.get('version')
2362     data_byte = self.parse.parse_num_to_byte(0)
2363     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2364     if result:
2365         info = {'fireware_ver': '', 'cmd_system_ver': '', 'protection_ver': '', 'flash_param_ver': '', 'logger_ver': ''}
2366         motor_status = result[5:result[2] - 3 + 5]
2367         info['fireware_ver'] = '%s.%s.%s.%s' % (motor_status[0], motor_status[1], motor_status[2], motor_status[3])
2368         info['cmd_system_ver'] = '%s.%s' % (motor_status[4], motor_status[5])
2369         info['protection_ver'] = '%s.%s' % (motor_status[6], motor_status[7])
2370         info['flash_param_ver'] = '%s.%s' % (motor_status[8], motor_status[9])
2371         info['logger_ver'] = '%s.%s' % (motor_status[10], motor_status[11])
2372         ret = {}
2373         if data == 0:
(2374)           ret = info
2375         elif data == 1:
2376             ret['fireware_ver'] = info['fireware_ver']
2377         elif data == 2:
2378             ret['cmd_system_ver'] = info['cmd_system_ver']
2379         elif data == 3:
2380             ret['protection_ver'] = info['protection_ver']
2381         elif data == 4:
2382             ret['flash_param_ver'] = info['flash_param_ver']
2383         elif data == 5:
2384             ret['logger_ver'] = info['logger_ver']
2385         self.gcode.respond_info('获取版本号数据%s: recv:%s result:%s' % (data_byte, motor_status, str(ret)))
```

- S `motor_version/` `data_0` (all five fields), `data_1`, `data_5`, `data_6` (`{}`), `short_reply` (**`IndexError`**), `no_reply`. The frame is always `0f 00`.
- **Confidence: high.**

### `motort_stall_mode(self, gcmd)` - pw `0xe254c`, impl `0xe0d94`, lines 2388-2405

The `MOTOR_STALL_MODE` command (method name `motort_` sic).

```
2389 if not self.validate_data_params(gcmd):
(2390)   return
2391 data = gcmd.get_int('DATA', 2, minval=1, maxval=10)
2392 if data == 1:
2393     self.is_homing = True
2394 cmd = Motor_cmd.get('stall_mode')
2395 data_byte = self.parse.parse_num_to_byte(data)
2396 for num in MOTOR_NUM[:2]:
2397     addr = Motor_Addr.get(str(num))
2398     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
2399     if result:
2400         motor_status = result[5:result[2] - 3 + 5]
2401         self.gcode.respond_info('stall mode change motor8%s: send:%s recv:%s' % (num, data_byte, motor_status))
2402 self.reactor.pause(self.reactor.monotonic() + 0.05)
2403 if data == 2:
2404     self.reactor.pause(self.reactor.monotonic() + 0.05)
2405     self.is_homing = False
```

- S `motort_stall_mode/` `homing_1` (`is_homing = True`, motors 1 and 2 only), `protect_2` (two 0.05 s pauses, `is_homing = False`), `default` (no `DATA`: the validator stops it, so the `get_int` default 2 never applies), `data_0` (**`TypeError`**).
- Callers: stock `extras/homing.py:137` (`DATA=2`), the board's `sensorless.cfg`.
- **WALL**: switches the stall pin of x and y between homing and protection mode. **Confidence: high.**

### `motor_uuid(self, gcmd)` - pw `0x4167c`, impl `0x40404`, lines 2408-2424

The `MOTOR_M_UUID` command (registered without `desc`; `motor_uuid_help` holds the
`MOTOR_VERSION` text).

```
2409 if not self.validate_num_params(gcmd):
(2410)   return
2411 if not self.validate_data_params(gcmd):
(2412)   return
2413 if self.motor_extruder_version(gcmd):
(2414)   return
2415 num = gcmd.get_int('NUM', None, minval=1, maxval=10)
2416 data = gcmd.get_int('DATA', None, minval=0, maxval=10)
2417 if num:
2418     addr = Motor_Addr.get(str(num))
2419     cmd = Motor_cmd.get('dev_uuid')
2420     data_byte = self.parse.parse_num_to_byte(data)
2421     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2422     if result:
2423         dev_uuid = result[5:result[2] - 3 + 5]
2424         self.gcode.respond_info('get dev_uuid: %s', dev_uuid)
```

- S `motor_uuid/reply` (`gcode.respond_info('get dev_uuid: %s', <uuid>)`: two arguments, so the console shows the literal `%s` and the UUID lands in `respond_info`'s `log` parameter), `/data_11` (**`TypeError`**). Its twin is `motor_extruder_version`, not a UUID method. **Confidence: high.**

## Motor_Control - cutter position check and the webhooks

Statement lines checked against the reported
lines, branches driven. Where the decompile drops `Contains`' third argument (2 `in`, 3 `not
in`), the call site in the disassembly decides (part h at py 2592: 3).

### `motor_check_cut_pos(self, gcmd)` - pw `0xed420`, impl `0xe270c`, lines 2591-2696

```
2592 if 'xy' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
2593     self.gcode.run_script_from_command('G28 X Y')
2594     self.gcode.run_script_from_command('BED_MESH_CLEAR')
2595 self.reactor.pause(self.reactor.monotonic() + 1.)
2596 gcode_move = self.printer.lookup_object('gcode_move')
2597 self.is_check_cut_pos_start = True
2598 cmd = Motor_cmd.get('stall_mode')
2601 addr = Motor_Addr.get(str(MOTOR_NUM[0]))
2602 data_byte = self.parse.parse_num_to_byte(4)
2603 result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
2604 old_motor_mode = result[5:result[2] - 3 + 4]
2606 self.gcode.respond_info('get_stall_mode motor_9:%s  ' % old_motor_mode)
2608 data_byte = self.parse.parse_num_to_byte(3)
2609 addr = Motor_Addr.get(str(MOTOR_NUM[0]))
2611 result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
2612 if result:
2613     motor_status = result[5:result[2] - 3 + 5]
2614     self.gcode.respond_info('set_stall_mode motor_8:%s: send:%s recv:%s' % (MOTOR_NUM[0], data_byte, motor_status))
(2615) else:
2616     self.gcode.respond_info('set_stall_mode_faild motor_8:%s: send:%s recv:None' % (MOTOR_NUM[0], data_byte))
2617     self.is_check_cut_pos_start = False
(2618)   return
2620 if self.box_action.filament_switch_sensor.runout_helper.filament_present:
2621     self.gcode.respond_raw(key_cut_filament_err)
2622     addr = Motor_Addr.get(str(MOTOR_NUM[0]))
2623     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=old_motor_mode, retries_en=False)
2624     if result:
2625         motor_status = result[5:result[2] - 3 + 5]
2626         self.gcode.respond_info('set_stall_mode motor_10:%s: send:%s recv:%s' % (MOTOR_NUM[0], old_motor_mode, motor_status))
2627     self.is_check_cut_pos_start = False
2628     raise gcmd.error(key_cut_filament_err)
2632 if not self.box_action.cut.state():
2633     self.gcode.respond_raw(key_cutter_not_exist)
2634     addr = Motor_Addr.get(str(MOTOR_NUM[0]))
2635     result = self.box_action.motor_send_data(addr, cmd, 0.05, data=old_motor_mode, retries_en=False)
2636     if result:
2637         motor_status = result[5:result[2] - 3 + 5]
2638         self.gcode.respond_info('set_stall_mode motor_10:%s: send:%s recv:%s' % (MOTOR_NUM[0], old_motor_mode, motor_status))
2639     self.is_check_cut_pos_start = False
2640     raise gcmd.error(key_cutter_not_exist)
2642 max_accel = self.toolhead.get_max_accel()
2643 max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
2644 self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000')
2645 pre_cut_cal_pos_x = self.printer.lookup_object('box').box_action.boxcfg.pre_cut_cal_pos_x
2646 check_cut_pos_x_max = self.printer.lookup_object('box').box_action.boxcfg.check_cut_pos_x_max
2647 check_cut_pos_x_min = self.printer.lookup_object('box').box_action.boxcfg.check_cut_pos_x_min
2648 pre_cut_pos_y = self.printer.lookup_object('box').box_action.boxcfg.pre_cut_pos_y
(2649) spd_8k = 133.33333333333334      # and spd_5k = 83.33333333333333: C double locals (V), source spelling unknown
2650 self.toolhead.manual_move([None, pre_cut_pos_y, None, None], spd_8k)
2651 self.toolhead.manual_move([pre_cut_cal_pos_x, None, None, None], spd_5k)
2652 self.toolhead.wait_moves()
2653 self.cut_state = False
(2654) spd_6k = 100.0                  # a C double local (V); its placement is inference
(2655) count = 99
2656 while count > 0:
2657     target_x = pre_cut_cal_pos_x + 0.1 * (count - 100)
2658     self.toolhead.manual_move([target_x, None, None, None], spd_6k)
2659     self.toolhead.wait_moves()
2660     if self.cut_state:
2661         x = gcode_move.last_position[0]
2662         self.toolhead.manual_move([200., None, None, None], spd_6k)
2663         self.toolhead.wait_moves()
2664         get_cut_pos_x = x + self.cut_pos_offset
2665         self.gcode.respond_info('last cut_pos:%s' % self.box_action.boxcfg.cut_pos_x)
2667         self.gcode.respond_info(
(2668)           'final pos:%s x:%s cut_pos_offset:%s cut_pos:%s+%s=%s'
2669             % (str(gcode_move.last_position), x, self.cut_pos_offset, x,
2670                self.cut_pos_offset, get_cut_pos_x))
2671         if get_cut_pos_x > check_cut_pos_x_max or \
2672                 get_cut_pos_x < check_cut_pos_x_min:
2673             self.gcode.respond_raw(key_cut_pos_err % (
2674                 check_cut_pos_x_max, check_cut_pos_x_min, get_cut_pos_x))
2675             logging.warning(key_cut_pos_err % (
2676                 check_cut_pos_x_max, check_cut_pos_x_min, get_cut_pos_x))
2677         self.box_action.boxcfg.cut_pos_x = get_cut_pos_x
2678         configfile = self.printer.lookup_object('configfile')
2679         configfile.set('box', 'cut_pos_x', '%.2f' % self.box_action.boxcfg.cut_pos_x)
2680         self.gcode.run_script_from_command('CXSAVE_CONFIG')
(2681)       break
2682     self.toolhead.manual_move([50., None, None, None], spd_6k)
2683     self.toolhead.wait_moves()
2684     count -= 1
2687 data_byte = self.parse.parse_num_to_byte(2)
2688 addr = Motor_Addr.get(str(MOTOR_NUM[0]))
2689 result = self.box_action.motor_send_data(addr, cmd, 0.05, data=data_byte, retries_en=False)
2690 if result:
2691     motor_status = result[5:result[2] - 3 + 5]
2692     self.gcode.respond_info('set_stall_mode motor_8%s: send:%s recv:%s' % (MOTOR_NUM[0], data_byte, motor_status))
2693 self.cut_state = False
2694 self.is_check_cut_pos_start = False
2695 self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel, max_accel_to_decel))
2696 self.printer.send_event('v_sd:reset_cut_calibration_count')
```

- S `motor_check_cut_pos/` on box's compiled values (`pre_cut_cal_pos_x -5`,
  `check_cut_pos_x_max -5`, `check_cut_pos_x_min -10`, `pre_cut_pos_y 0`, `cut_pos_x -6.5`;
  `box_wrapper.init.txt`), a toolhead stand-in that goes where `manual_move` sends it, and the
  X stall setting `cut_state` once X reaches the cutter (as `check_protection_code` does during
  the check, S `check_protection_code/x_cut_pos_check`):
  - `cutter_at_minus_7`: stall-mode query (`11 04`), set mode 3 (`11 03`),
    `SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000`, Y to 0 at 133.3 mm/s, X to -5 at
    83.3 mm/s, then probes at -5.1, -5.2, .. with a return to X 50 after each miss (100 mm/s),
    found at -7.0: X to 200, `configfile.set('box', 'cut_pos_x', '-6.60')` (-7.0 plus
    `cut_pos_offset` 0.4), `CXSAVE_CONFIG`, mode 2, `SET_VELOCITY_LIMIT ACCEL=30000.000
    ACCEL_TO_DECEL=15000.000` (the saved values), `v_sd:reset_cut_calibration_count`.
  - `not_homed`: `G28 X Y` and `BED_MESH_CLEAR` first (only when `homed_axes` lacks `xy`).
  - `out_of_range` (cutter at -4.0): `key855` through `respond_raw` and a warning, and the
    out-of-range `-4.70` is saved anyway.
  - `cutter_not_reached`: 99 probe/return pairs, nothing saved, the event still sent.
  - `filament_present` (`key854`) and `no_cutter` (`key866`): `gcmd.error`; the "restore"
    sends the old mode sliced with `+ 4` instead of `+ 5` (line 2604), i.e. empty data
    (`11` with no data byte).
  - `stall_query_no_reply` (box's `b''`): `IndexError` at line 2604, with
    `is_check_cut_pos_start` left `True`; `set_stall_no_reply`: `set_stall_mode_faild`, return.
- While `is_check_cut_pos_start` is `True`, `check_protection_code` only sets `cut_state` and
  returns (line 1378): a failed check leaves motor error handling on the stall pins off until
  restart (`notes/issues/motor_control_wrapper.md`).
- Callers: `F008_CR0CN240319C13/gcode_macro.cfg:797` (between `MOTOR_SYS_PARAM ... ID=70
  PARAMS=300` and `PARAMS=100`), `F008/gcode_macro.cfg:772`.
- **WALL**: homes X/Y, changes X's stall mode and the acceleration, moves Y and X (99 probe
  steps at most, each followed by a move to X 50), and writes `[box] cut_pos_x` to the config
  file, out of range included. Its value becomes `stepper_x.position_min` at the next start
  (`stepper.py:367-373`, box's surface). All need live confirmation. **Confidence: high** for the
  sequence; the stall detection itself is the X button path.

### `motor_dev_uuid(self, web_request)` - pw `0x40244`, impl `0x3e5e8`, lines 2426-2441

```
2427 n = web_request.get('num', None)
2428 num_list = list(n) if n else \
2429     MOTOR_NUM
2430 for num in num_list:
2431     addr = Motor_Addr.get(str(num))
2432     cmd = Motor_cmd.get('dev_uuid')
2433     data_byte = self.parse.parse_num_to_byte(2)
2434     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2435     if result:
2436         dev_uuid = result[5:result[2] - 3 + 5]
(2437)       fmt = '<8B'
2438         unpacked = struct.unpack(fmt, dev_uuid)
2439         self.dev_uuid[MOTOR_NUM_TO_NAME.get(int(num), None)] = unpacked
2440 logging.info(f'get dev_uuid: {self.dev_uuid}')
2441 web_request.send({'dev_uuid': self.dev_uuid})
```

- S `motor_dev_uuid/all_motors`, `/num_list`, `/no_answer` (the stored `[]` stays). The UUID is
  `struct.unpack('<8B', ..)`, a tuple of 8 ints, stored under `MOTOR_NUM_TO_NAME`.
  **Confidence: high.**

### `motor_err_detail_data(self, web_request)` - pw `0x3e428`, impl `0x3a3f0`, lines 2443-2494

```
2444 num = web_request.get('num', None)
2445 code = web_request.get('code', 0)
2446 dev_uuid = web_request.get('dev_uuid', None)
2447 if num:
2448     addr = Motor_Addr.get(str(num))
2449     cmd = Motor_cmd.get('err_detail_data')
2450     data_byte = self.parse.parse_num_to_byte(2)
2451     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2452     if result:
2453         err_detail_data = result[5:result[2] - 3 + 5]
(2454)       fmt = '<I8BfHfiiffffffffi'
2455         if len(err_detail_data) < struct.calcsize(fmt):
2456             raise ValueError(f'数据长度 {len(err_detail_data)} 字节不足，结构体需要 {struct.calcsize(fmt)} 字节')
2457         unpacked = struct.unpack(fmt, err_detail_data[:66])
2458         keys = ['err_code', 'dev_uuid', 'elec_offset', 'phase_order_invert',
(..)               'elec_offset_err_deg', 'encoder_fdb', 'encoder_fdb_last',
(..)               'pos_fdb_encoder', 'spd_fdb_encoder', 'spd_fdb_ctrl', 'id', 'iq',
(..)               'board_detect_power_supply_V', 'board_detect_temperature_C',
(2478)               'pos_loop_pid_err', 'step_increment']
2479         result = {'unpacked': unpacked[1:9]}
2480         result.update(dict(zip(keys[0:1] + keys[2:], unpacked[0:1] + unpacked[9:])))
2481         fmt, fields = ERR_CODE_TO_UNION.get(result.get('err_code'), (None, None))
2482         if not fmt:
(2483)           return
2484         size = struct.calcsize(fmt)
2485         if len(err_detail_data[66:]) < size:
2486             raise ValueError(f'union 数据不足: {len(err_detail_data[66:])} < {size}')
2488         union_values = struct.unpack(fmt, err_detail_data[66:][:size])
2489         result.update(dict(zip(fields, union_values)))
(2490)       for ty in ('pos_data_sample', 'spd_data_sample'):
2491             result.update(self._motor_pos_spd_sample_data(num=num, ty=ty))
2492         result['code'] = code
2493         self.gcode.respond_info('err_detail_data: %s', str(result))
2494         web_request.send(result)
```

### `_motor_pos_spd_sample_data(self, num, ty)` - pw `0x3a1b4`, impl `0x38290`, lines 2496-(2525)

```
2497 _value_dict = {}
2498 if num:
2499     addr = Motor_Addr.get(str(num))
2500     cmd = Motor_cmd.get(str(ty))
2501     data_byte = self.parse.parse_num_to_byte(2)
2502     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2503     if result:
2504         fmt = '<' + '<ffff'.lstrip('<>!@=') * int(result[5])
2505         pos_spd_sample_data = result[6:result[2] - 3 + 5]
2506         if len(pos_spd_sample_data) < struct.calcsize(fmt):
2507             raise ValueError(f'数据长度 {len(pos_spd_sample_data)} 字节不足，结构体需要 {struct.calcsize(fmt)} 字节')
2508         unpacked = struct.unpack(fmt, pos_spd_sample_data)
2509         keys = {'pos_data_sample': ['fdb_pos', 'leso_pos', 'target_pos', 'leso_err'],
2515                 'spd_data_sample': ['fdb_spd', 'leso_spd', 'target_spd', 'leso_in_u']}
2522         _value_dict[str(ty)] = [
2523             dict(zip(keys.get(str(ty)), unpacked[i:i + 4]))
2524             for i in range(0, len(unpacked), 4)]
(2525)       return _value_dict
```

- S `motor_err_detail_data/peak_overcurrent` (66-byte detail, `err_code` 4 union
  `peak_overcurrent_A`, two samples of each kind; `respond_info('err_detail_data: %s',
  str(result))` passes the dict as `log`, so the console shows `%s`), `/unknown_code` (no
  `send`), `/short_reply` and `/union_short` (`ValueError`), `/sample_no_answer` (the helper
  returns `None`, `result.update(None)`: `TypeError`), `/no_num`.
- An exception from a webhook handler reaches stock `webhooks.py:276-281`, which calls
  `invoke_shutdown`: a short or missing motor reply to this request shuts klippy down.
  **Confidence: high.**

### `motor_cut_detail_data(self, web_request)` - pw `0x380d0`, impl `0x35c0c`, lines 2528-2570

```
2529 num = web_request.get('num', None)
2530 code = web_request.get('code', 0)
2531 dev_uuid = web_request.get('dev_uuid', None)
2532 if num:
2533     addr = Motor_Addr.get(str(num))
2534     cmd = Motor_cmd.get('cut_detail_data')
2535     data_byte = self.parse.parse_num_to_byte(2)
2536     result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2537     if result:
2538         cut_detail_data = result[5:result[2] - 3 + 5]
(2539)       fmt = '<I8BfHfiiffffffffif'
2540         if len(cut_detail_data) < struct.calcsize(fmt):
2541             raise ValueError(f'数据长度 {len(cut_detail_data)} 字节不足，结构体需要 {struct.calcsize(fmt)} 字节')
2542         unpacked = struct.unpack(fmt, cut_detail_data[:70])
2543         keys = ['err_code', 'dev_uuid', 'elec_offset', 'phase_order_invert',
(..)               'elec_offset_err_deg', 'encoder_fdb', 'encoder_fdb_last',
(..)               'pos_fdb_encoder', 'spd_fdb_encoder', 'spd_fdb_ctrl', 'id', 'iq',
(..)               'board_detect_power_supply_V', 'board_detect_temperature_C',
(..)               'pos_loop_pid_err', 'step_increment',
(2564)               'param_peak_overcurrent_A']
2565         result = {'unpacked': unpacked[1:9]}
2566         result.update(dict(zip(keys[0:1] + keys[2:], unpacked[0:1] + unpacked[9:])))
2567         result.update(self._motor_no_cut_detail_data(num))
2568         result['code'] = code
2569         self.gcode.respond_info('cut_detail_data: %s', str(result))
2570         web_request.send(result)
```

### `_motor_no_cut_detail_data(self, num)` - pw `0xa3b04`, impl `0xa1bb0`, lines 2572-(2588)

```
2573 _value_dict = {}
2574 if num:
2575     addr = Motor_Addr.get(str(num))
2576     cmd = Motor_cmd.get('get')
2577     for key, data in NO_ERR_CODE_TO_GET.items():
2578         data_byte = self.parse.parse_num_to_byte(data)
2579         result = self.box_action.motor_send_data(addr, cmd, TIMEOUT_MAX, data=data_byte, retries_en=False)
2580         if result:
2581             motor_status = result[5:result[2] - 3 + 5]
(2582)           value = ''
2583             if data in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18):
2584                 value = struct.unpack('<f', motor_status)[0]
2585             elif data in (11, 12, 13, 14, 15, 16):
2586                 value = struct.unpack('<I', motor_status)[0]
2587             _value_dict[key] = value
(2588)   return _value_dict
```

- S `motor_cut_detail_data/reply` (70-byte detail plus `pos_fdb`, `spd_fdb`, `id_fdb`, `iq_fdb`
  from four `MOTOR_GET`-style frames), `/no_get_answer` (the four keys missing), `/short_reply`
  (`ValueError`, a shutdown as above), `/no_answer` (no `send`). **Confidence: high.**

## G28 and motion G-code emitted by this module

Every motion or motion-control command the module runs or sends, with its trigger. All are
decoded and driven against stubs only; every row needs live confirmation.

| Emission | Method, line | Trigger | S |
|----------|--------------|---------|---|
| `G28 X Y`, then `BED_MESH_CLEAR` | `motor_check_cut_pos` 2593-2594 | `MOTOR_CHECK_CUT_POS` with X/Y not both homed | `motor_check_cut_pos/not_homed` |
| `SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000`, later the saved values | `motor_check_cut_pos` 2644, 2695 | every check that passes the filament and cutter tests | `/cutter_at_minus_7` |
| `manual_move` Y `pre_cut_pos_y` at 133.3, X `pre_cut_cal_pos_x` at 83.3, X probes `pre - 0.1 k` (k 1..99) at 100, X 50 after each miss, X 200 on detection | `motor_check_cut_pos` 2650-2683 | same | `/cutter_at_minus_7`, `/cutter_not_reached` |
| `CXSAVE_CONFIG` after `configfile.set('box', 'cut_pos_x', ..)` | `motor_check_cut_pos` 2679-2680 | the X stall during a probe, in range or not | `/cutter_at_minus_7`, `/out_of_range` |
| `MOTOR_CONTROL NUM=1..4 DATA=1`, extruder too; `toolhead._handle_shutdown()`; `force_stop()` | `check_protection_code` 1427-1440 | a new error bit on a stall-pin event of motors 1-4 | `check_protection_code/x_new_error_idle` |
| `ZDOWN_FORCE_STOP` (`z_align`) | `check_protection_code` 1442-1444 | same, motor 3 or 4 | `/z_new_error_idle` |
| `MOTOR_CANCEL_PRINT` | `check_protection_code` 1449 | same, while printing | `/x_new_error_printing` |
| `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84`, `M400` | `check_protection_code` 1456-1460 | same, when `motor_cancel_print_start` is false, which includes after the cancel macro | `/x_new_error_idle`, `/x_new_error_printing` |
| `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84` | `motor_check_protection_after_home` 1847-1850 | a new error bit on any motor after homing (`homing.py:79-80`) | `motor_check_protection_after_home/y_new_error` |
| `SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0`; `PAUSE`, `M400` while printing | `check_protection_code` 1464-1474; `extruder_motor_err_clear` 1318-1322 | a new extruder error; the extruder stall pin released | `check_protection_code/e_new_error_printing`, `extruder_motor_err_clear/printing` |
| `G91`, `G0 Z2.00/1.00 F300`, `G90`, `BOX_GO_TO_EXTRUDE_POS`, `M104 S<max>`, `G0 E0.01 F60`, `G4 P30000`, `G0 E-1`, `G0 E70` (80 % speed), `BOX_NOZZLE_CLEAN`, `M104 S<old>`, `G0 X Y F9000`, `G0 Z-<lift> F300` | `cmd_MOTOR_EXTRUDER_RETRY_PROCESS` 1613-1674 | `MOTOR_EXTRUDER_RETRY_PROCESS` (any console, or the auto-retry after an extruder stall while printing) | `cmd_MOTOR_EXTRUDER_RETRY_PROCESS/*` |
| `!PA9` (x/y/z/z1 enable) to its inactive level | `force_stop` 206, `web_force_stop` 200 | `check_protection_code`; the `force_stop` webhook | `force_stop/enable_pin`, `web_force_stop/request` |
| dir/step pins of x, y, z, z1 driven to fixed levels and low again | `set_motor_pin_dir`, `set_motor_pin_normal`, `resend_set_io` | `klippy:ready` (`set_motor_pin`) | `set_motor_pin/*` |
| `MOTOR_ELEC_OFFSET_CALIBRATE NUM=1..4` | `motor_elec_offset_calibrate_all` | `MOTOR_ELEC_OFFSET_CALIBRATE_ALL` | `motor_elec_offset_calibrate_all/all` |

Motor frames that change motor state without G-code (reboot, boot, calibrations, enable, stall
mode, parameter writes, address set, error clear) are listed per method under **WALL** above.

## Motor_Control - the extruder twins (`motor_extruder_*`)

Statement lines checked against the reported
lines, branches driven through the G-code handlers with `EXTRUDER=1` (the nozzle MCU forwarding
the motor's reply frame in `transparent_response.read`). Each returns `False` when `EXTRUDER` is
empty (any non-empty value counts, `EXTRUDER=0` included), reads `NUM` with a default of 0
(`Motor_Addr['0']` is `0x80`), builds the frame with `data_pack` / `data_pack_extruder`, and
sends it through `cmd_transparent_send` (transport).

### `motor_extruder_set485_addr(self, gcmd)` - pw `0x9dc90`, impl `0x9c670`, lines 294-308

```
295 if not gcmd.get('EXTRUDER', ''):
(296)   return False
297 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
298 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
299 cmd = self.bytes_to_int(Motor_cmd.get('set485_addr'))
300 data = self.bytes_to_int(b'\x01', is_data_obj=True)
301 data_send = self.data_pack(addr, cmd, data)
(302) try:
303     logging.info('data_send:%s', data_send)
304     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONG_TIME_MS])
305     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
306 except Exception as err:
307     logging.exception(err)
(308) return True
```

### `motor_extruder_read485_addr(self, gcmd)` - pw `0x9c4bc`, impl `0x9a8d0`, lines 310-327

```
311 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
312 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
313 cmd = self.bytes_to_int(Motor_cmd.get('read485_addr'))
314 data = self.bytes_to_int(b'\x02', is_data_obj=True)
315 data_send = self.data_pack(addr, cmd, data)
(316) try:
317     logging.info('data_send:%s', data_send)
318     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONG_TIME_MS])
319     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
320     if params.get('read'):
321         result = params.get('read')[:-1]
322         motor_status = result[5:result[2] - 3 + 5]
323         self.gcode.respond_info('get motor extruder addr:%s' % motor_status)
(324)       return motor_status
325 except Exception as err:
326     logging.exception(err)
(327) return False
```

### `motor_extruder_elec_offset_calibrate(self, gcmd)` - pw `0x9a720`, impl `0x97b9c`, lines 329-362

```
330 if not gcmd.get('EXTRUDER', ''):
(331)   return False
332 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
333 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
334 cmd = self.bytes_to_int(Motor_cmd.get('elec_offset_calibrate'))
335 data = self.bytes_to_int(b'\x00', is_data_obj=True)
336 data_send = self.data_pack(addr, cmd, data)
(337) try:
338     logging.info('data_send:%s', data_send)
339     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONGER_TIME_MS])
340     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
341     if params.get('read'):
(342)       status = ''
343         result = params.get('read')[:-1]
344         state = result[5:result[2] - 3 + 5]
346         first_byte = state[0]
347         if first_byte == 0:
(348)           status = '校准失败'
349         elif first_byte == 1:
(350)           status = '校准成功'
(351)       else:
(352)           status = '未知的状态返回值'
354         bytes_2_5 = state[1:5]
355         deg = struct.unpack('<f', bytes_2_5)[0]
357         bytes_6_9 = state[5:9]
358         pulse = struct.unpack('<f', bytes_6_9)[0]
359         self.gcode.respond_info('电零位一键校准 status:%s, 校准结果的最大偏差:%s°, 校准结果均值:%spulse' % (status, deg, pulse))
360 except Exception as err:
361     logging.exception(err)
(362) return True
```

### `motor_extruder_version(self, gcmd)` - pw `0x979e8`, impl `0x9501c`, lines 364-401

```
365 if not gcmd.get('EXTRUDER', ''):
(366)   return False
367 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
368 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
369 cmd = self.bytes_to_int(Motor_cmd.get('version'))
370 data = self.bytes_to_int(b'\x00', is_data_obj=True)
371 data_send = self.data_pack(addr, cmd, data)
(372) try:
373     logging.info('data_send:%s', data_send)
374     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
375     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
376     if params.get('read'):
377         info = {'fireware_ver': '', 'cmd_system_ver': '', 'protection_ver': '', 'flash_param_ver': '', 'logger_ver': ''}
378         result = params.get('read')[:-1]
379         motor_status = result[5:result[2] - 3 + 5]
380         info['fireware_ver'] = '%s.%s.%s.%s' % (motor_status[0], motor_status[1], motor_status[2], motor_status[3])
381         info['cmd_system_ver'] = '%s.%s' % (motor_status[4], motor_status[5])
382         info['protection_ver'] = '%s.%s' % (motor_status[6], motor_status[7])
383         info['flash_param_ver'] = '%s.%s' % (motor_status[8], motor_status[9])
384         info['logger_ver'] = '%s.%s' % (motor_status[10], motor_status[11])
385         ret = {}
386         if data == 0:
(387)           ret = info
388         elif data == 1:
389             ret['fireware_ver'] = info['fireware_ver']
390         elif data == 2:
391             ret['cmd_system_ver'] = info['cmd_system_ver']
392         elif data == 3:
393             ret['protection_ver'] = info['protection_ver']
394         elif data == 4:
395             ret['flash_param_ver'] = info['flash_param_ver']
396         elif data == 5:
397             ret['logger_ver'] = info['logger_ver']
398         self.gcode.respond_info('获取E轴电机版本号数据: recv:%s' % str(info))
399 except Exception as err:
400     logging.exception(err)
(401) return True
```

### `motor_extruder_reboot(self, gcmd)` - pw `0x94e68`, impl `0x93150`, lines 403-421

```
404 if not gcmd.get('EXTRUDER', ''):
(405)   return False
406 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
407 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
408 cmd = self.bytes_to_int(Motor_cmd.get('reboot'))
409 data = self.bytes_to_int(b'\x00', is_data_obj=True)
410 data_send = self.data_pack(addr, cmd, data)
(411) try:
412     logging.info('data_send:%s', data_send)
413     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
414     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
415     if params.get('read'):
416         result = params.get('read')[:-1]
417         motor_status = result[5:result[2] - 3 + 5]
418         self.gcode.respond_info('get recv:%s' % motor_status)
419 except Exception as err:
420     logging.exception(err)
(421) return True
```

### `motor_extruder_encoder_calibrate_official(self, gcmd)` - pw `0x92f9c`, impl `0x90e58`, lines 423-454

```
424 if not gcmd.get('EXTRUDER', ''):
(425)   return False
426 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
427 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
428 cmd = self.bytes_to_int(Motor_cmd.get('encoder_calibrate_official'))
429 data = self.bytes_to_int(b'\x00', is_data_obj=True)
430 data_send = self.data_pack(addr, cmd, data)
(431) try:
432     logging.info('data_send:%s', data_send)
433     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_LONGER_TIME_MS])
434     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
435     if params.get('read'):
436         result = params.get('read')[:-1]
(437)       status = ''
438         state = result[5:result[2] - 3 + 5]
440         first_byte = state[0]
441         if first_byte == 12:
(442)           status = '校准成功'
443         elif first_byte == 0:
(444)           status = '没有运行校准'
445         elif first_byte == 4:
(446)           status = '正在进行自校准'
447         elif first_byte == 8:
(448)           status = '运行校准失败'
(449)       else:
(450)           status = '未知的状态返回值'
451         self.gcode.respond_info('编码器磁场一键校准 status:%s' % status)
452 except Exception as err:
453     logging.exception(err)
(454) return True
```

### `motor_extruder_boot(self, gcmd)` - pw `0x90ca8`, impl `0x8ef90`, lines 456-474

```
457 if not gcmd.get('EXTRUDER', ''):
(458)   return False
459 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
460 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
461 cmd = self.bytes_to_int(Motor_cmd.get('boot'))
462 data = self.bytes_to_int(b'\x00', is_data_obj=True)
463 data_send = self.data_pack(addr, cmd, data)
(464) try:
465     logging.info('data_send:%s', data_send)
466     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
467     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
468     if params.get('read'):
469         result = params.get('read')[:-1]
470         motor_status = result[5:result[2] - 3 + 5]
471         self.gcode.respond_info('get recv:%s' % motor_status)
472 except Exception as err:
473     logging.exception(err)
(474) return True
```

### `motor_extruder_control(self, gcmd)` - pw `0x8eddc`, impl `0x8c544`, lines 476-512

```
477 if not gcmd.get('EXTRUDER', ''):
(478)   return False
479 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
480 value = gcmd.get_int('DATA', None, minval=1, maxval=12)
481 data_byte = self.parse.parse_num_to_byte(value)
482 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
483 cmd = self.bytes_to_int(Motor_cmd.get('control'))
484 data = self.bytes_to_int(data_byte, is_data_obj=True)
485 data_send = self.data_pack(addr, cmd, data)
(486) try:
487     logging.info('data_send:%s', data_send)
488     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
489     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
490     if params.get('read'):
491         result = params.get('read')[:-1]
492         motor_status = result[5:result[2] - 3 + 5]
493         if value == 4:
(494)           en_pin_state = '未知'
(495)           control_switch_state = '未知'
(496)           pwm_state = '未知'
497             if motor_status[0] == 0:
(498)               en_pin_state = '低'
499             elif motor_status[0] == 1:
(500)               en_pin_state = '高'
501             if motor_status[1] == 0:
(502)               control_switch_state = '关闭'
503             elif motor_status[1] == 1:
(504)               control_switch_state = '开启'
505             if motor_status[2] == 0:
(506)               pwm_state = '关闭'
507             elif motor_status[2] == 1:
(508)               pwm_state = '开启'
509             self.gcode.respond_info('电机控制使能状态:%s EN脚电平当前:%s, 控制器当前:%s, pwm输出当前:%s' % (motor_status, en_pin_state, control_switch_state, pwm_state))
510 except Exception as err:
511     logging.exception(err)
(512) return True
```

### `motor_extruder_protection(self, gcmd)` - pw `0x8c390`, impl `0x8a310`, lines 514-534

```
515 if not gcmd.get('EXTRUDER', ''):
(516)   return False
517 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
518 value = gcmd.get_int('DATA', None, minval=1, maxval=12)
519 data_byte = self.parse.parse_num_to_byte(value)
520 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
521 cmd = self.bytes_to_int(Motor_cmd.get('protection'))
522 data = self.bytes_to_int(data_byte, is_data_obj=True)
523 data_send = self.data_pack(addr, cmd, data)
(524) try:
525     logging.info('data_send:%s', data_send)
526     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
527     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
528     if params.get('read'):
529         result = params.get('read')[:-1]
530         motor_status = result[5:result[2] - 3 + 5]
531         self.gcode.respond_info('get recv:%s' % motor_status)
532 except Exception as err:
533     logging.exception(err)
(534) return True
```

### `motor_extruder_get(self, gcmd)` - pw `0x8a15c`, impl `0x87960`, lines 536-562

```
537 if not gcmd.get('EXTRUDER', ''):
(538)   return False
539 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
540 value = gcmd.get_int('DATA', None, minval=1, maxval=12)
541 data_byte = self.parse.parse_num_to_byte(value)
542 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
543 cmd = self.bytes_to_int(Motor_cmd.get('get'))
544 data = self.bytes_to_int(data_byte, is_data_obj=True)
545 data_send = self.data_pack(addr, cmd, data)
(546) try:
548     params = self.cmd_transparent_send.send([self.oid, data_send, TIMEOUT_SHORT_TIME_MS])
550     if params.get('read'):
551         result = params.get('read')[:-1]
552         motor_status = result[5:result[2] - 3 + 5]
(553)       data = value
(554)       value = ''
555         if data in (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 17, 18):
556             self._stats_motor_get_value = value = struct.unpack('<f', motor_status)[0]
557         elif data in (11, 12, 13, 14, 15, 16):
558             self._stats_motor_get_value = value = struct.unpack('<I', motor_status)[0]
560 except Exception as err:
561     logging.exception(err)
(562) return True
```

### `motor_extruder_flash_param(self, gcmd)` - pw `0x877b0`, impl `0x7e1f4`, lines 564-659

```
565 if not gcmd.get('EXTRUDER', ''):
(566)   return False
567 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
568 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
569 cmd = self.bytes_to_int(Motor_cmd.get('flash_param'))
570 value = gcmd.get_int('DATA', None, minval=1, maxval=10)
571 data_byte = self.parse.parse_num_to_byte(value)
572 data_list = []
573 data_list.append(value)
574 if value == 3 or value == 4:
575     data_byte += b'\x00'
576     data_list.append(0)
577 if value == 5 or value == 6:
578     if not self.validate_id_params(gcmd):
(579)       return
580     if value == 5 and not self.validate_param(gcmd):
(581)       return
582     id = gcmd.get_int('ID', None, minval=0, maxval=65536)
583     params = obj = gcmd.get('PARAMS', '')
584     id_byte = self.parse.parse_num_to_byte(id)
585     data_byte += id_byte
586     data_list.append(id)
587 if value == 5:
588     if not self.validate_param_type_params(gcmd):
(589)       return
590     id_params_type = gcmd.get('PARAMS_TYPE', 'float')
591     if id_params_type == 'float':
592         float_bytes = struct.pack('f', float(params))
593         data_byte += float_bytes
594         data_list.append(float(params))
595         self.gcode.respond_info('send float_bytes:%s' % float_bytes)
596     elif id_params_type == 'uint16_t':
597         uint16_t_bytes = struct.pack('<H', int(params))
598         data_byte += uint16_t_bytes
599         data_list.append(int(params))
600         self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
601     elif id_params_type == 'uint32_t':
602         uint32_t_bytes = struct.pack('>I', int(params))
603         data_byte += uint32_t_bytes
604         data_list.append(int(params))
605         self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
606     elif id_params_type == 'int16_t':
607         int16_t_bytes = struct.pack('<h', int(params))
608         data_byte += int16_t_bytes
609         data_list.append(int(params))
610         self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
611     elif id_params_type == 'int32_t':
612         int32_t_bytes = struct.pack('>I', int(params))
613         data_byte += int32_t_bytes
614         data_list.append(int(params))
615         self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
616 data = self.bytes_to_int(data_byte, is_data_obj=True)
618 if value == 5:
619     data_send = self.data_pack_extruder(addr, cmd, data_list, id_params_type=id_params_type)
(620) else:
621     data_send = self.data_pack(addr, cmd, data_list)
(622) try:
623     logging.info('data_send:%s', data_send)
(624)   timeout = 8000
626     params = self.cmd_transparent_send.send([self.oid, data_send, timeout])
627     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
628     if params.get('read'):
629         result = params.get('read')[:-1]
630         if value == 5:
631             self.gcode.respond_info('result:%s' % str(result))
632             recv_value = self.result_to_value(result, id_params_type)
(633)           if recv_value is not None:
634                 self.gcode.respond_info('set:%s recv:%s success' % (obj, recv_value))
(635)           else:
636                 self.gcode.respond_info('set:%s recv:%s failed' % (obj, recv_value))
637         motor_status = result[5:result[2] - 3 + 5]
638         self.gcode.respond_info('读取到电机返回值:%s' % str(motor_status))
639         if value == 6:
640             if motor_status and len(motor_status) == 1:
641                 motor_status = [b'\x00' + motor_status]
642             if not self.validate_param_type_params(gcmd):
(643)               return
644             id_params_type = gcmd.get('PARAMS_TYPE', 'float')
645             if motor_status and id_params_type == 'float':
646                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
647             elif motor_status and id_params_type == 'uint16_t':
648                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
649             elif motor_status and id_params_type == 'uint32_t':
650                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
651             elif motor_status and id_params_type == 'int16_t':
652                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
653             elif motor_status and id_params_type == 'int32_t':
654                 self.gcode.respond_info('flash参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
(655)           else:
656                 self.gcode.respond_info('flash参数操作-读取:%s' % motor_status)
657 except Exception as err:
658     logging.exception(err)
(659) return True
```

### `motor_extruder_sys_param(self, gcmd)` - pw `0x7e040`, impl `0x74dd0`, lines 661-757

```
662 if not gcmd.get('EXTRUDER', ''):
(663)   return False
664 num = gcmd.get_int('NUM', 0, minval=0, maxval=10)
665 addr = self.bytes_to_int(Motor_Addr.get(str(num)))
666 cmd = self.bytes_to_int(Motor_cmd.get('sys_param'))
667 value = gcmd.get_int('DATA', 1, minval=1, maxval=10)
668 data_list = []
669 data_list.append(value)
670 data_byte = self.parse.parse_num_to_byte(value)
671 if not self.validate_id_params(gcmd):
(672)   return
673 if value == 1 and not self.validate_param(gcmd):
(674)   return
675 id = gcmd.get_int('ID', -1, minval=-1, maxval=65536)
676 params = obj = gcmd.get('PARAMS', '')
677 if id > -1:
678     id_byte = self.parse.parse_num_to_byte(id)
679     data_list.append(id)
680     data_byte += id_byte
681 if value == 1:
682     if not self.validate_param_type_params(gcmd):
(683)       return
684     id_params_type = gcmd.get('PARAMS_TYPE', 'float')
685     if id_params_type == 'float':
686         float_bytes = struct.pack('f', float(params))
687         data_byte += float_bytes
688         data_list.append(float(params))
689         self.gcode.respond_info('send float_bytes:%s' % float_bytes)
690     elif id_params_type == 'uint16_t':
691         uint16_t_bytes = struct.pack('<H', int(params))
692         data_byte += uint16_t_bytes
693         data_list.append(int(params))
694         self.gcode.respond_info('send uint16_t:%s' % uint16_t_bytes)
695     elif id_params_type == 'uint32_t':
696         uint32_t_bytes = struct.pack('>I', int(params))
697         data_byte += uint32_t_bytes
698         data_list.append(int(params))
699         self.gcode.respond_info('send uint32_t:%s' % uint32_t_bytes)
700     elif id_params_type == 'int16_t':
701         int16_t_bytes = struct.pack('<h', int(params))
702         data_byte += int16_t_bytes
703         data_list.append(int(params))
704         self.gcode.respond_info('send int16_t:%s' % int16_t_bytes)
705     elif id_params_type == 'int32_t':
706         int32_t_bytes = struct.pack('>I', int(params))
707         data_byte += int32_t_bytes
708         data_list.append(int(params))
709         self.gcode.respond_info('send int32_t:%s' % int32_t_bytes)
710 data = self.bytes_to_int(data_byte, is_data_obj=True)
712 if value == 1:
713     data_send = self.data_pack_extruder(addr, cmd, data_list, id_params_type=id_params_type)
(714) else:
715     data_send = self.data_pack(addr, cmd, data_list)
(716) try:
717     logging.info('data_send:%s', data_send)
(718)   timeout = 8000
720     params = self.cmd_transparent_send.send([self.oid, data_send, timeout])
721     self.gcode.respond_info('data_send:%s result:%s' % (str(data_send), str(params)))
722     if params.get('read'):
723         result = params.get('read')[:-1]
724         if value == 1:
725             self.gcode.respond_info('result:%s' % str(result))
726             recv_value = self.result_to_value(result, id_params_type)
(727)           if recv_value is not None:
728                 self.gcode.respond_info('set:%s recv:%s success' % (obj, recv_value))
(729)           else:
730                 self.gcode.respond_info('set:%s recv:%s failed' % (obj, recv_value))
731         motor_status = result[5:result[2] - 3 + 5]
732         if value == 2:
733             if motor_status and len(motor_status) == 1:
734                 motor_status = [b'\x00' + motor_status]
735             if not self.validate_param_type_params(gcmd):
(736)               return
737             id_params_type = gcmd.get('PARAMS_TYPE', 'float')
738             if motor_status and id_params_type == 'float':
739                 self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('f', motor_status)[0]))
740             elif motor_status and id_params_type == 'uint16_t':
741                 self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<H', motor_status)[0]))
742             elif motor_status and id_params_type == 'uint32_t':
743                 self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
744             elif motor_status and id_params_type == 'int16_t':
745                 self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('<h', motor_status)[0]))
746             elif motor_status and id_params_type == 'int32_t':
747                 self.gcode.respond_info('sys参数操作-读取:%s value:%s' % (motor_status, struct.unpack('>I', motor_status)[0]))
(748)           else:
749                 self.gcode.respond_info('sys参数操作-读取:%s' % motor_status)
750         elif value == 3:
751             if motor_status[0] == 0:
752                 self.gcode.respond_info('sys参数操作-更新:%s 失败' % motor_status)
753             if motor_status[0] == 1:
754                 self.gcode.respond_info('sys参数操作-更新:%s 成功' % motor_status)
755 except Exception as err:
756     logging.exception(err)
(757) return True
```

- `timeout_ms` (S): 2000 for `set485_addr` / `read485_addr`; 60000 for both calibrations; 50 for
  `version`, `reboot`, `boot`, `control`, `protection`, `get`; 8000 for `flash_param` and
  `sys_param`.
- S (`<handler>/extruder_*`): `motor_set485_addr/extruder_broadcast` (`f7 ff 04 00 0e 01 89`, the
  live boot's nozzle broadcast), `motor_read485_addr/extruder_reply` (returns `b'\x81'`) and
  `/extruder_no_num`, `motor_reboot/extruder_num_1`, `motor_boot/extruder_num_1`,
  `motor_encoder_calibrate_official/extruder_success` and `/extruder_timeout` (`key294` logged),
  `motor_elec_offset_calibrate/extruder_success`, `motor_version/extruder_reply` (the full
  `info` is reported whatever `DATA` says: `ret` is built against the data list and never
  used), `motor_uuid/extruder_version_query` (`MOTOR_M_UUID EXTRUDER=1` sends a version query),
  `motor_control/extruder_status` and `/extruder_disable`, `motor_get/extruder_id_fdb`
  (`_stats_motor_get_value` becomes the float `0.25`), `/extruder_uint` (the int `7`),
  `/extruder_no_answer`, `motor_flash_param/extruder_read_float` and `/extruder_write_float`,
  `motor_sys_param/extruder_read_float_reply` and `/extruder_update` (the update frame carries
  the id: `06 03 <id>`, where motors 1-4 send `06 03`), `motor_extruder_protection/direct`
  (no caller in the blob or the rootfs, part g2).
- `stats` (above) reads `_stats_motor_get_value` written here: a float for `DATA` 7 and 8, so
  its switch-on string is confirmed.
- **WALL**: reboot, boot, both calibrations, address set, control, parameter writes and the
  update, through the nozzle MCU. All need live confirmation. **Confidence: high.**

## Motor_Control - the motor parameter table (`motor_init`)

Read from the disassembly, because Ghidra's decompile timed out;
checked here against the decompile produced since with the retry option (retry
3600 s): its 238 reported statement lines equal the asm stub extraction
(`cython_module_lines.py <blob> 0xacee8 0x145a4 fp`) exactly. The docstring at 930-933 reports
nothing and is shown in parentheses.

### `motor_init(self, config)` - pw `0xc148c`, impl `0xacee8`, lines 907-1248, with `MotorFlashParam.__init__` (impl `0x1e438`) and `init_system_params` (impl `0xabb98`)

```
908 for obj in self.motor_closed_loop:
909     init_method = getattr(self, f'motor_{obj}_init', None)
910     if init_method:
911         init_method(config)
914 class MotorFlashParam:
915     def __init__(self, value_id: int, value: Number, min_value: Number = None,
                     max_value: Number = None, value_type: str = 'float',
916                  tolerance: float = 1e-06, configurable: bool = False,
917                  scope: Tuple[Number] = (float('-inf'), float('inf')),
                     reference_value: Number = None, override: bool = False):
918         self.value_id = value_id
919         self.value = value
920         self.min_value = min_value
921         self.max_value = max_value
922         self.value_type = value_type
923         self.tolerance = tolerance
924         self.configurable = configurable
925         self.scope = scope
926         self.reference_value = reference_value
927         self.override = override
929 def init_system_params():
(930)    """
(931)    初始化系统参数
(932)    :return:
(933)    """
936     for stepper, sys_params_table in self.motor_params_table.items():
937         for key, value in sys_params_table.items():
940             config_value = config.get(f'{stepper}_{key}', None)
941             if config_value is not None or value.value_id in (9, 10, 25):
942                 value.override = True
(943)           else:
944                 config_value = value.value
945             config_value_eval = eval(str(config_value))
946             value.value = config_value_eval
951 motor_valid_addr_list = [stepper for stepper in MOTOR_NAME_TO_NUM
                             if getattr(self, f'motor_{stepper}_stall', None)]
(952) for stepper in motor_valid_addr_list:
953     self.motor_params_table[stepper] = {
955         'param_flash_param_version': MotorFlashParam(value=518, value_type='uint16_t', value_id=0),
958         'param_boot_key': MotorFlashParam(value=17030, value_type='uint16_t', value_id=1),
            ... 227 entries, one per line, lines 955-1245 (table below) ...
1245        'stall_pos_err_rad_for_slicer': MotorFlashParam(value=0.016375, value_type='float', configurable=True, value_id=226),
(1246)  }
1248 init_system_params()
```

- The table (lines 955-1245): `_PyDict_NewPresized(227)`, one `MotorFlashParam(**kwargs)` per
  entry with no positional arguments, in four keyword shapes: 164 `value, value_type, value_id`;
  60 `value, value_type, configurable=True, value_id`; 2 with `min_value=0`; 1 with both.
  `max_value`, `tolerance`, `scope`, `reference_value` and `override` are never passed, so every
  entry has the defaults `tolerance=1e-06`, `scope=(-inf, inf)`, `override=False`. Three values
  are folded constant expressions (`0.00014`, `0.3333333333333333`, `314.1592653589793`). Packet
  c checked every entry's order, key, `value_id`, `value_type`, `configurable` and `min_value`
  against the surface capture (`motor_control_wrapper.init.motor_closed_loop-x,y,z,z1,e.txt`),
  which holds all 1135 instances: one to one.
- `init_system_params` (line 1248, once, after all motors): for every motor and key, the config
  value `<motor>_<key>` if present, else the compiled value, goes through `eval(str(..))` with
  the module's globals (line 945) and is stored as `value`; `override` is set when the key is in
  the config, and always for value ids 9, 10 and 25, whose `value` then becomes `None` when the
  config does not set them (surface capture: `None` / `True`).
- S (surface init probe, the closed-loop command in `surface.md` with one key changed):
  `x_controller_pos_loop_pid_param_kp=2*3` gives `'value': 6`; `=len(Motor_Addr)` gives `10`;
  `x_controller_pos_loop_pid_param_ki=not_a_name` stops `__init__` with `NameError` raised in
  `File "<string>", line 1` under `init_system_params` line 945 and `motor_init` line 1248. With
  `100` the value is the `int` 100 (surface).
- The `eval` namespace (S `motor_init/eval_*`, x's kp option set to a name and `motor_init`
  re-run): module globals (`len(Motor_Addr)` gives 10) and `init_system_params`' own locals
  (`key`, `type(value).__name__`, `stepper`, `len(sys_params_table)`, `config_value`) resolve;
  its closure variables `self` and `config` do not (`NameError`), although the function uses
  both, and neither do `motor_init`'s other locals (`obj`, `MotorFlashParam`,
  `init_system_params`).
  - CPython 3.9.12 differs for the closure variables: on the stock interpreter, a one-off probe
    (`tests/harness/run.sh` on a nested function that uses `self` and `config` and evaluates their
    names) resolves both and raises `NameError` only for an outer local the function does not
    use. So the `.py` form accepts a tuning value naming `self` or `config` that stops stock's
    construction: a deviation (`klipper/deviations.md`), closed for the compiled form by
    the differential.
- `MotorFlashParam.__init__` enforces two of its annotations (D pw `0x101cc0`):
  - `value_type`: None or an exact `str` passes; anything else goes to `0x101c5c`, which always
    raises `TypeError: Argument 'value_type' has incorrect type (expected str, got <type>)`, a
    `str` subclass included.
  - `tolerance`: converted with `PyFloat_AsDouble` (`TypeError: must be real number, not
    <type>`, traceback py 916) and stored as a new float (`PyFloat_FromDouble`, 923), so an
    `int`, `True` or a float subclass is stored as a plain `float`.
  - The other annotations (`int`, `bool`, `Number`, `Tuple[Number]`) are not checked.
  - S `Motor_Control.motor_init.MotorFlashParam.__init__/*`, 13 scenarios: the table's own
    keyword shape; `value_type` None, int, bytes, `str` subclass; `tolerance` float, int,
    `True`, None, str, float subclass; `value_id='0'`; `configurable=1`. The probe reaches the
    class only through `type(<motor_params_table entry>)`, so they pin the parameter checks, not
    a stock call path: the table never passes `tolerance` or a non-literal `value_type`.
  - The source keeps stock's annotations, with no hand-written
    checks. A `.py` class enforces none of this (it keeps `1` for `tolerance=1` and stores every
    rejected `value_type`): a deviation (`klipper/deviations.md`), closed for the compiled
    form by the comparison.
- `motor_<name>_init` is found with `getattr(self, f'motor_{obj}_init', None)`: an unknown name
  is skipped silently (surface `q`); a name matching another method (`pin`, `config_params`,
  `sys_param`, `extruder_sys_param`) calls it with `config` and raises `TypeError` (part c).
- **WALL**: none directly; the table drives `verify_sys_param`'s reads and writes.
- Budget: once at config load; 1135 instances and 1135 `eval` calls with the stock board's five
  motors. **Confidence: high** (D + A + the full runtime table).

## What the surface left open, answered

- **`MotorFlashParam` defaults and how a config string becomes `value`:** defaults
  `(min_value=None, max_value=None, value_type='float', tolerance=1e-06, configurable=False,
  scope=(-inf, inf), reference_value=None, override=False)`; a config string goes through
  `eval(str(..))` with the module's globals (`'100'` is the `int` 100, `'2*3'` is 6), and the
  key's presence sets `override` (parameter table, above).
- **`get_status` `cut['state']`:** `bool(box.box_action.cut.cut_present)`, read on every call.
- **Writes into box objects:** `box.box_action.boxcfg.cut_pos_x` (cutter check, line 2677,
  then `configfile.set` and `CXSAVE_CONFIG`) and `box_save.save_printer_accel(..)` /
  `restore_printer_accel()` (extruder retry). Everything else of box is read only:
  `cut.cut_present`, `cut.state()`, `boxcfg.*`, `Tn_action_flag`,
  `filament_switch_sensor.runout_helper.filament_present`, `get_material_*`.
- **`enable_pin_pa9` against `[stepper_x] enable_pin: !PA9`:** no conflict at load; `PA9` is in
  the board's `[duplicate_pin_override]` list (`F008_CR0CN240319C13/printer.cfg:231-232`), with
  the motors' dir/step pins.
- **The `msgblock_485_crc8` call:** `ffi_lib.msgblock_485_crc8(data_send[2:-1],
  len(data_send[2:-1]))`, over LEN..DATA of the frame (`data_pack_extruder`, line 269).
- **Motion relevance:** the table "G28 and motion G-code emitted by this module" and the
  **WALL** bullets.

## Concurrency and budget summary

| Path | Runs on | Rate | Blocking |
|------|---------|------|----------|
| `set_motor_pin` | `klippy:ready` handler | once per start | pins, 4 discovery rounds (0.05 s reads, 1 s between rounds), then `verify_sys_param`: about 200 s on the stock board with no motor board answering, 1 s per parameter read; every frame echoed with `respond_info` by box |
| `verify_sys_param` | inside `set_motor_pin`; `MOTOR_VERIFY_SYS_PARAM` | once per start | up to 3 reads of 1 s per configurable, overridden key (65 keys on the stock board), up to 3 writes per out-of-tolerance key, one update frame per motor |
| stall-pin callbacks (`_button_handler_*`) | `buttons.py` callbacks on the reactor | per stall-pin edge | `check_protection_code`: one 0.05 s query, and on a new error `MOTOR_CONTROL` x5, `run_script_from_command` of cancel/M84/FORCE_MOVE from the callback; the e release can wait in 0.2 s steps until `wait_auto_retry_end` clears |
| `stats` | `statistics_ext` timer | every 3 s | default: two attribute tests; `overcurrent_switch` on: two extruder `MOTOR_GET` scripts, each up to 60 s |
| `get_status` | status queries | per query | attribute reads only |
| G-code handlers (`MOTOR_*`, `TRANSPARENT_SEND`) | the G-code greenlet | per command | motors 1-4: `timeout` per frame (0.05 s, 2 s, 60 s or 1 s for `TIMEOUT_MAX`); extruder: up to 60 s per exchange (`ExtruderRetryAsyncCommand`) |
| `MOTOR_CHECK_CUT_POS` | G-code | per call (board macro) | up to 99 probe moves and returns to X 50 |
| webhooks | webhooks requests | per request | one or more `TIMEOUT_MAX` frames (1 s each without an answer) |

No lock or thread of its own: all paths run on the reactor (greenlets) and rely on box's
serial_485 queue and the MCU query helpers for ordering. Absolute timing on the T113 is a live
item; CPU time per scenario for the ratio is in `$OUT/drive.stock.cpu`.

## Interpreter audit

The port runs both under CPython and compiled at level 2 (`cython_build.md`, "Rules that
follow"), so every construct whose two columns differ in `cython_build.md`'s level-2 table was
looked for in the pseudo-Python above. The `except` and division rows were checked mechanically
over all 94 code blocks.

| Construct | Here | Port |
|-----------|------|------|
| `/` between integer constants | none | - |
| Python 2 builtins, `iteritems`, `has_key` | none | - |
| constant comparisons of mixed types | none | - |
| an `except ... as` name used after its block | none | - |
| list comprehension variable after the comprehension | the validators (`i`), `verify_sys_param` and `motor_init` (`stepper`, rebound by the `for` that follows), `_motor_pos_spd_sample_data` (`i`); never read after | as decoded |
| `print` with several arguments | none | - |
| generator expression's outermost iterable | `data_pack.genexpr`, `data_pack_extruder.genexpr`, consumed at once by `bytes()` | as decoded |
| `import x` inside package `extras` | `extras.box_wrapper` (module level), `chelper` (`data_pack_extruder`), `extras.motor_params_config` (`motor_config_params_init`, `set_motor_pin`) | `klipper/deviations.md` 6; stock's `extras/` holds no `chelper`, `extras` or `motor_params_config` that could shadow them |
| `max`, `min` | none | - |

Runtime differences of the `.py` form beyond the table, each for `klipper/deviations.md`:

- The `MotorFlashParam` annotation checks (`motor_init`, above).
- The `eval` namespace of `init_system_params` (`motor_init`, above).
- Function objects: stock's functions are Cython `cyfunction`s, so a function's repr reads
  `<cyfunction ...>` where the `.py` form gives `<function ...>`. The records show it in each
  `init*.txt` (the `motor_param_modifi_data` lambda: line 49, line 1222 in the closed-loop
  capture) and in 7 drive scenarios:
  `__init__.lambda/empty`, `/record`, `set_motor_pin/stock_board_no_boards`,
  `/x_board_answers`, `/x_dir_pin_reads_wrong`, `/x_dir_pin_stuck_high` (the lookahead lambdas
  and `resend_set_io`'s lambda as arguments) and `stats_query_string/decorator`.

Cython runtime error wording (`klipper/deviations.md` 1) is matched per scenario.

## Port notes

- The parameter table of `motor_init` (lines 955-1245) in `klipper/modules/motor_control_wrapper.py` is
  generated, not typed, by a one-off script kept outside the repo:
  `python3 $OUT/gen_table.py $OUT/decomp4/Motor_Control.motor_init.c
  "tests/recorded/motor_control_wrapper.init.motor_closed_loop-x,y,z,z1,e.txt"`.
  - Each entry's key, the keywords it passes and their order come from the decompile (one
    `PyObject_Call(MotorFlashParam, (), kwargs)` per entry, stored into the table).
  - The values come from the surface capture of motor x. Every decompile constant the script
    can read is checked against the capture first.
  - Ids 9, 10 and 25, which the capture shows as `None` (always overridden), take the
    decompile's constants: 282.4, 0 and 3.8.
  - The keyword order is `value, value_type, min_value, configurable, value_id`; the shapes
    come out 164 / 60 / 2 / 1, as above. The three init captures pin all 1135 instances.
- The port was compared as a whole.
  - A statement-level comparison of all 89 methods with the blocks above (a one-off
    `$OUT/port/compare.py`) finds every statement, plus one the blocks keep in a comment:
    `spd_5k` (V).
  - Where a block draws an inferred `(NNNN)` line off its column, the port follows the
    evidence: `_motor_flash_param`'s `else:` closes the type chain (S `motor_flash_param/data_1`,
    `/data_3` print no read message); both stall-mode `break`s leave only on `b'\x02'`
    (S `set_z_stall_mode/answers_other`; D `set_e_stall_mode`, the other branch goes to py 2929);
    `motor_auto_check_protection`'s `break` sits inside `if result:` (S `/x_no_answer`).

## Gates

`klipper/modules/motor_control_wrapper.py`, both forms: the source run directly (`py`) and built with
`klipper/toolchain/cython_build.sh klipper/modules/motor_control_wrapper.py` (`compiled`).

```bash
tests/klipper/motor_control_wrapper_gates.sh py --perf
tests/klipper/motor_control_wrapper_gates.sh compiled --perf
```

| Gate | py | compiled |
|------|----|----------|
| surface (`surface.txt`) | identical but the `__builtins__` line (`klipper/deviations.md` 4) | identical |
| init (`init.txt`, `init.switch-0.txt`, `init.motor_closed_loop-x,y,z,z1,e.txt`) | identical after `<cyfunction ` -> `<function ` (16) | identical |
| differential (`drive.txt`, 353 scenarios) | 343/343 compared; 7 differ only in a function's repr (16, `drive_diff --deviation 16`); 10 left out by name (8 for 14, 2 for 15) | 353/353, no option |
| motion safety (`tests/klipper/motor_control_wrapper_motion.py`, 16 table rows) | pass | pass |
| boot drop-in, `tests/emulator/gcode/empty.gcode`, batch | pass with `--mask-caller`, 0 caller-only lines | identical, no masking |
| boot drop-in, live with the five motor boards | pass with `--mask-caller` | `diff.py` exit 0 |

- The ten left-out scenarios are `motor_init.MotorFlashParam.__init__/value_type_int`, `_bytes`,
  `_str_subclass`, `tolerance_int`, `_bool`, `_none`, `_str`, `_float_subclass` (14) and
  `motor_init/eval_closure_self`, `_config` (15). In the full `.py` record they are the only
  differing scenarios besides the seven allowed reprs. No scenario needs the error-wording
  allowance (1).
- The seven repr scenarios are `__init__.lambda/empty`, `/record`, the four `set_motor_pin/*` and
  `stats_query_string/decorator`; the qualified names match exactly.

### Live boot drop-in

`K2_BOOT_LIVE=1 K2_BOOT_RS485=1 K2_BOOT_IDLE=180 tests/emulator/run.sh <run> tests/emulator/gcode/empty.gcode
[swap]`, one run at a time with the host load checked first, compared with `tests/emulator/diff.py`:

- stock, the reference: discovery succeeds in the first round, the extruder board answering on
  the nozzle MCU's link; `verify_sys_param` writes 11 parameters and sends 5 updates; restore; no
  `key798`, `key799` or `key801`.
- compiled against stock: exit 0. All six MCU streams; `klippy.log` 4210 of 4210/4215 lines up to
  the cut; `rs485.bin` 1480 bytes up to the cut; `rs485.rx` 840 and `extruder.rx` 63 bytes; the
  filament rack's lines and bytes; both status snapshots.
- `.py` against stock (`--mask-caller`): exit 0 with `diff.py` as of `d89a116`, which applies the
  caller-keyed live rules (the `serial_485` receive check, the early `stats` line) before the
  caller is masked; the earlier tool matched them against masked lines and failed this pair.
  All six MCU streams; `klippy.log` 3966 of 3966 lines up to the cut, its `auto_addr` part 244
  lines; `rs485.bin` 840 bytes up to the cut; both status snapshots; 1329 caller-only lines
  (`klipper/deviations.md` 3) and none moved to the background set.

### CPU

Ten interleaved stock/ours drive runs, median per scenario (qemu-user on the x86 host, so only
the ratio counts; the T113 is a live item):

| Scenarios | py | compiled |
|-----------|----|----------|
| all 353 | 1.01 (median 0.90, max 2.15) | 0.88 (median 0.94, max 1.35) |
| bring-up, `set_motor_pin/*` (4) | 1.07 | 0.84 |
| verification, `verify_sys_param/*` (7) | 1.13 | 0.80 |
| stall inputs, `check_protection_code/*` (10) | 0.77 | 0.86 |
| `get_status` (3) | 0.84 | 0.92 |

The module has no high-rate path (concurrency and budget summary): the bring-up runs once per
start and spends its time waiting on the bus, the stall inputs fire per edge, `stats` every 3 s,
`get_status` per status query. The gate prints aggregates only, so the scenarios at the maxima
are not named. Both forms meet the budget; the deployed compiled form is faster than stock here.

## `py_line` map

Reported lines per function (the decompile with the retry option, `AddTraceback`'s `py_line`);
`def` lines from V. Module and class-body lines come from `cython_module_lines.py`.

| Method | `def` | Statement lines |
|--------|-------|-----------------|
| module (`module_exec`, incl. the class body) | - | 1-10, 12, 14-15, 36-37, 49-50, 62, 64-78, 81-84, 87-89, 91-94, 96-98, 101-102, 193, 196, 203, 209, 212, 215, 228, 274, 294, 310, 329, 364, 403, 423, 456, 476, 514, 536, 564, 661, 759-760, 769, 784, 794, 804, 814, 824, 827, 907, 1250, 1264, 1309, 1326, 1335, 1339, 1342, 1345, 1348, 1371, 1482, 1488, 1503, 1517, 1531, 1545, 1558-1559, 1570-1571, 1598-1599, 1610-1611, 1682-1683, 1712-1713, 1724-1725, 1741-1742, 1754-1755, 1789-1790, 1857-1858, 1909, 1927-1928, 1969-1970, 1993, 2055-2056, 2154, 2245-2246, 2349-2350, 2387-2388, 2407-2408, 2426, 2443, 2496, 2528, 2572, 2590-2591, 2698, 2763, 2828-2829, 2844, 2860, 2884, 2911, 2933, 2953, 2986, 3021, 3063, 3087, 3202-3203, 3212, 3218 |
| `__init__` | 102 | 103-131, 134-135, 137, 139-159, 161-162, 169, 171, 173, 175-183, 187-188, 190-191 |
| `__init__.lambda` | - | 184-185 |
| `find_objs` | 193 | 194 |
| `web_force_stop` | 196 | 198-202 |
| `force_stop` | 203 | 204-207 |
| `_build_config` | 209 | 210 |
| `bytes_to_int` | 212 | 213 |
| `data_pack` | 215 | 216-224 |
| `data_pack.genexpr` | - | 223 |
| `data_pack_extruder` | 228 | 230, 232-235, 238-255, 257-271 |
| `data_pack_extruder.genexpr` | - | 264 |
| `transparent_send_gcmd` | 274 | 275, 277-283, 287-292 |
| `motor_extruder_set485_addr` | 294 | 295, 297-301, 303-307 |
| `motor_extruder_read485_addr` | 310 | 311-315, 317-323, 325-326 |
| `motor_extruder_elec_offset_calibrate` | 329 | 330, 332-336, 338-341, 343-344, 346-347, 349, 354-355, 357-361 |
| `motor_extruder_version` | 364 | 365, 367-371, 373-386, 388-400 |
| `motor_extruder_reboot` | 403 | 404, 406-410, 412-420 |
| `motor_extruder_encoder_calibrate_official` | 423 | 424, 426-430, 432-436, 438, 440-441, 443, 445, 447, 451-453 |
| `motor_extruder_boot` | 456 | 457, 459-463, 465-473 |
| `motor_extruder_control` | 476 | 477, 479-485, 487-493, 497, 499, 501, 503, 505, 507, 509-511 |
| `motor_extruder_protection` | 514 | 515, 517-523, 525-533 |
| `motor_extruder_get` | 536 | 537, 539-545, 548, 550-552, 555-558, 560-561 |
| `motor_extruder_flash_param` | 564 | 565, 567-578, 580, 582-588, 590-616, 618-619, 621, 623, 626-632, 634, 636-642, 644-654, 656-658 |
| `motor_extruder_sys_param` | 661 | 662, 664-671, 673, 675-682, 684-710, 712-713, 715, 717, 720-726, 728, 730-735, 737-747, 749-756 |
| `motor_read_pin_io` | 760 | 761-767 |
| `motor_pin_init` | 769 | 770-782 |
| `motor_x_init` | 784 | 785-792 |
| `motor_y_init` | 794 | 795-802 |
| `motor_z_init` | 804 | 805-812 |
| `motor_z1_init` | 814 | 815-822 |
| `motor_e_init` | 824 | 825 |
| `verify_sys_param` | 827 | 832, 851, 853-856, 858-859, 863-864, 866-867, 869-871, 873, 875, 877-878, 881, 884, 886-887, 889, 891-892, 895-896, 898-899, 901-902, 904-905 |
| `verify_sys_param.parsing_response` | - | 832, 834-848 |
| `motor_init` | 907 | 908-911, 914-915, 917, 929, 951, 953, 955, 958-982, 985-999, 1002-1015, 1018-1022, 1025-1029, 1032-1034, 1037-1052, 1055-1070, 1073-1088, 1091-1096, 1099-1104, 1107, 1109-1110, 1113-1117, 1120-1124, 1127-1131, 1134-1137, 1140-1143, 1146-1149, 1152-1161, 1164, 1167-1170, 1173-1190, 1193-1194, 1197-1202, 1205-1209, 1212, 1215-1224, 1227-1228, 1231-1237, 1240, 1244-1245, 1248 |
| `motor_init.MotorFlashParam.__init__` | - | 915-916, 918-927 |
| `motor_init.init_system_params` | - | 936-937, 940-942, 944-946 |
| `button_stall_pin_init` | 1250 | 1251-1262 |
| `extruder_motor_err_state_query` | 1264 | 1265, 1270, 1272-1282, 1284-1287, 1289-1291, 1293-1296, 1298-1303, 1305-1306 |
| `extruder_motor_err_clear` | 1309 | 1310-1311, 1314-1324 |
| `extruder_motor_retry` | 1326 | 1328-1333 |
| `_button_handler_x` | 1335 | 1336, 1338 |
| `_button_handler_y` | 1339 | 1340-1341 |
| `_button_handler_z` | 1342 | 1343-1344 |
| `_button_handler_z1` | 1345 | 1346-1347 |
| `_button_handler_e` | 1348 | 1349-1355, 1357-1361, 1363-1364, 1366-1367 |
| `check_protection_code` | 1371 | 1372-1375, 1377-1379, 1382-1383, 1386-1387, 1391-1399, 1401-1403, 1405-1408, 1410-1412, 1414-1421, 1423-1430, 1432-1444, 1446-1453, 1455-1456, 1458-1462, 1464-1476, 1478-1479 |
| `check_protection_code.get_gcmd` | - | 1387-1390 |
| `get_status` | 1482 | 1483-1486 |
| `validate_num_params` | 1488 | 1489, 1492-1494, 1498-1500 |
| `validate_data_params` | 1503 | 1504, 1506-1508, 1512-1514 |
| `validate_id_params` | 1517 | 1518, 1520-1522, 1526-1528 |
| `validate_param_type_params` | 1531 | 1532, 1534-1536, 1540-1542 |
| `validate_param` | 1545 | 1547, 1549, 1553-1555 |
| `motor_reboot` | 1559 | 1560, 1562, 1564-1567, 1569 |
| `motor_encoder_calibrate_official` | 1571 | 1572, 1574, 1576-1579, 1581-1582, 1584, 1586-1587, 1589, 1591, 1593, 1597 |
| `motor_elec_offset_calibrate_all` | 1599 | 1600-1603 |
| `cmd_MOTOR_EXTRUDER_RETRY_PROCESS` | 1611 | 1612-1614, 1616, 1618-1625, 1627-1629, 1631, 1633, 1635, 1638-1640, 1642-1645, 1647, 1649-1652, 1654-1655, 1657-1663, 1665-1668, 1670, 1672-1674, 1676-1677, 1679-1680 |
| `motor_elec_offset_calibrate` | 1683 | 1684, 1686, 1688-1691, 1693-1694, 1696, 1698-1699, 1701, 1706-1707, 1709-1711 |
| `motor_boot` | 1713 | 1714, 1716, 1718-1721, 1723 |
| `motor_read485_addr` | 1725 | 1726, 1728-1733, 1735, 1737-1739 |
| `motor_set485_addr` | 1742 | 1743, 1745, 1747-1750, 1752 |
| `motor_control` | 1755 | 1756, 1758, 1760, 1762-1771, 1775, 1777, 1779, 1781, 1783, 1785, 1787 |
| `motor_check_protection_after_home` | 1790 | 1791, 1793-1796, 1800-1801, 1803, 1805, 1807, 1809, 1811-1818, 1820-1821, 1823-1825, 1827-1830, 1832-1834, 1836-1840, 1842-1843, 1847, 1849-1851, 1854-1855 |
| `motor_auto_check_protection` | 1858 | 1859, 1861, 1863-1867, 1869-1878, 1881-1882, 1884-1886, 1888-1889, 1891-1892, 1895-1897, 1899-1903, 1905-1906 |
| `motor_extruder_clear_err_warn_code` | 1909 | 1911-1914, 1916-1924 |
| `motor_clear_err_warn_code` | 1928 | 1929, 1931, 1933-1936, 1938-1939, 1941, 1944-1945, 1947, 1949, 1951, 1953, 1955-1960, 1963-1967 |
| `motor_get` | 1970 | 1971, 1973, 1975, 1977-1985, 1987-1991 |
| `_motor_flash_param` | 1993 | 1995, 1997-2002, 2006-2007, 2009-2039, 2041-2050, 2052 |
| `motor_flash_param` | 2056 | 2057, 2059, 2061-2063, 2065-2067, 2069, 2071-2074 |
| `_motor_sys_param` | 2154 | 2157-2161, 2165-2166, 2168-2189, 2191-2194, 2199-2213, 2215, 2217, 2219-2221, 2223-2232, 2234-2241 |
| `motor_sys_param` | 2246 | 2247, 2249, 2252-2254, 2257-2259, 2261, 2263-2268 |
| `motor_version` | 2350 | 2351, 2353, 2355, 2357-2373, 2375-2385 |
| `motort_stall_mode` | 2388 | 2389, 2391-2405 |
| `motor_uuid` | 2408 | 2409, 2411, 2413, 2415-2424 |
| `motor_dev_uuid` | 2426 | 2427-2436, 2438-2441 |
| `motor_err_detail_data` | 2443 | 2444-2453, 2455-2458, 2479-2482, 2484-2486, 2488-2489, 2491-2494 |
| `_motor_pos_spd_sample_data` | 2496 | 2497-2509, 2515, 2522-2524 |
| `motor_cut_detail_data` | 2528 | 2529-2538, 2540-2543, 2565-2570 |
| `_motor_no_cut_detail_data` | 2572 | 2573-2581, 2583-2587 |
| `motor_check_cut_pos` | 2591 | 2592-2598, 2601-2604, 2606, 2608-2609, 2611-2614, 2616-2617, 2620-2628, 2632-2640, 2642-2648, 2650-2653, 2656-2665, 2667, 2669-2680, 2682-2684, 2687-2696 |
| `check_motor_pin_io` | 2698 | 2700-2703, 2709, 2732-2748, 2750-2755, 2757-2759, 2761 |
| `check_motor_pin_io.resend_set_io` | - | 2709, 2712-2723, 2725, 2727, 2729-2731 |
| `check_motor_pin_io.resend_set_io.lambda3` | - | 2717 |
| `check_motor_pin_io_restore` | 2763 | 2765-2768, 2773, 2796-2812, 2814-2820, 2822-2824, 2826 |
| `check_motor_pin_io_restore.resend_set_io` | - | 2773, 2776-2787, 2789, 2791, 2793-2795 |
| `check_motor_pin_io_restore.resend_set_io.lambda4` | - | 2781 |
| `motor_read_all_pin_io_status` | 2829 | 2830-2837, 2839, 2841-2842 |
| `set_motor_pin_dir` | 2844 | 2846-2858 |
| `set_motor_pin_dir.lambda5` | - | 2848 |
| `set_motor_pin_dir.lambda6` | - | 2849 |
| `set_motor_pin_dir.lambda7` | - | 2851 |
| `set_motor_pin_dir.lambda8` | - | 2852 |
| `set_motor_pin_dir.lambda9` | - | 2854 |
| `set_motor_pin_dir.lambda10` | - | 2855 |
| `set_motor_pin_dir.lambda11` | - | 2857 |
| `set_motor_pin_dir.lambda12` | - | 2858 |
| `set_motor_pin_normal` | 2860 | 2862-2882 |
| `set_motor_pin_normal.lambda13` | - | 2866 |
| `set_motor_pin_normal.lambda14` | - | 2867 |
| `set_motor_pin_normal.lambda15` | - | 2871 |
| `set_motor_pin_normal.lambda16` | - | 2872 |
| `set_motor_pin_normal.lambda17` | - | 2876 |
| `set_motor_pin_normal.lambda18` | - | 2877 |
| `set_motor_pin_normal.lambda19` | - | 2881 |
| `set_motor_pin_normal.lambda20` | - | 2882 |
| `set_z_stall_mode` | 2884 | 2886-2887, 2889, 2891, 2896-2902, 2904-2909 |
| `set_e_stall_mode` | 2911 | 2913-2917, 2919-2921, 2923-2927, 2929-2931 |
| `motor_config_params_init` | 2933 | 2934, 2936-2944, 2946-2947, 2949-2951 |
| `check_and_retry` | 2953 | 2955-2956, 2958-2960, 2962, 2964, 2966, 2969, 2973-2974, 2976-2979, 2981-2984 |
| `motor_sys_param_init` | 2986 | 2988-2998, 3000-3018 |
| `motor_extruder_sys_param_init` | 3021 | 3023-3027, 3029-3039, 3041-3053, 3055, 3057-3060 |
| `result_to_value` | 3063 | 3065, 3069-3084 |
| `set_motor_pin` | 3087 | 3089-3090, 3093, 3095-3096, 3098-3102, 3109, 3112-3115, 3118-3123, 3125-3127, 3130, 3132-3136, 3139-3144, 3146-3152, 3154-3155, 3157-3160, 3163-3168, 3171-3173, 3175, 3178, 3189-3198 |
| `stats_query_string` | 3203 | 3204 |
| `stats_query_string.decorator` | - | 3204-3205 |
| `stats_query_string.decorator.wrapper` | - | 3205-3207 |
| `_run_script_stats` | 3212 | 3213-3214, 3216 |
| `_run_script_stats.run` | - | 3215 |
| `stats` | 3218 | 3219-3221, 3223-3224 |

## Confidence summary

| Group | Grade | Basis |
|-------|-------|-------|
| helpers, transport, status/stats | high | D + S |
| sys/flash parameters, `result_to_value` | high | D + S (frames, types, errors) |
| boot-time verification, init chain | high | D + S; timing matched to the live boot |
| construction, `motor_init` table | high | D (retry) + A + full runtime table |
| motor errors and warnings | high | D + S |
| bring-up (`set_motor_pin` and pins) | high | D + S; live log for the rounds and `key798`; lines 3178-3188 by the disassembly |
| stall pins, extruder retry, force stop | high | D + S |
| G-code commands and extruder twins | high | D + S |
| cutter check, webhooks | high | D + S |

Not driven: allocation failures of the C API, failures of attribute lookups on fixed module
objects, and branches that need a collaborator stock never supplies (noted per method).

## Needs live confirmation

1. Every **WALL** item and every row of the motion table: frames to the motor boards, pin
   writes, `FORCE_MOVE`, `G28`, the cutter probing, the extruder retry.
2. What the motor firmware does with each `DATA` sub-command of `0x06` / `0x07` (`03` update,
   the unnamed ones), the stall modes `1`/`2`/`3`/`4`, and `MOTOR_CONTROL` `1`/`2`/`4`.
3. The byte order the motor firmware expects for 32-bit parameters (stock packs `'>I'`).
4. The real reply lengths: protection status (4 + n bytes), version (12), UUID (8), detail
   blocks (66 + union, 70), samples.
5. The strap wiring that maps dir/step levels to addresses `0x81`-`0x84` (board firmware,
   emulated).
6. Absolute timing on the T113: the 50 ms reads, the 1 s waits, the 60 s extruder wait, the
   discovery and verification durations under load.
7. Whether `!PA9` at its inactive level (force stop) de-energises all four drivers.

## Open questions

None: three were left, and they are settled below.

## Settled questions

1. **Not observable: the source form of the inferred lines** (`if num:` versus an early `return`,
   nested `if len(..)` versus `and`, the `else:` placements). Behaviour is identical, so only a
   traceback's line numbers could tell the forms apart, and ours are not stock's in either of our
   forms: the `.py` form reports our lines (`klipper/deviations.md`, entry 2), and the compiled form
   is built from the same source, whose lines do not follow stock's (`_motor_sys_param` opens at
   1938 in `klipper/modules/motor_control_wrapper.py`, at 2154 in the `py_line` map). The module keeps the
   decoded form.
2. **Not observable: genexpr and lambda variable names.** Cython 0.29.21 builds no code object for
   a genexpr or a lambda: in our compiled build's generated C, no `__Pyx_PyCode_New` call names
   one, and all 19 lambda method defs are `METH_O`, which takes the one argument without its name.
   Those names live only in C, which the stripped blob does not keep, so no caller can read them;
   `x` stays the placeholder.
3. **No code: lines 2075-2153 and 2269-2348.** No row of the `py_line` map, the module's included,
   reports a line in either range; `motor_flash_param`'s last reported line is 2074 and
   `motor_sys_param`'s 2268, and the next `def`s open at 2154 and 2349 (`motor_version_help`). The
   decompile covers every function in the method table, so whatever the lines held has no
   behaviour to port; that it was commented-out code stays an *inference*.
