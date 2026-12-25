# box_wrapper, behaviour, G1: parsing and pure helpers

You need this page when you check or change how `box_wrapper` reads an answer of the box. What the module does is on
[CFS](../docs/cfs/README.md), its options and commands on [`box_wrapper`](../docs/cfs/box_wrapper.md).

Part of `box_wrapper.decode.md` (index, evidence kinds, commands). Pseudo-Python is stock's behaviour in source form, with stock
line numbers (`py N`; a number in parentheses reports no line of its own and is placed from the gaps). `D` cites `$OUT/final_c`,
`S` the stock record `box_wrapper.drive.g1.txt` (`tests/klipper/box_wrapper_scenarios_g1.py`), `V` `$OUT/codeinfo.txt`.

Frames, used throughout (`serial_485_wrapper.decode.md`, "Needs live confirmation" 1): a response `msg` is the whole
checked frame as `bytes`, `F7 addr len state func data.. crc` with `len(msg) == len + 3`; a request `data_send` is
what `BoxAction.send_data` and `motor_send_data` hand down, `addr len state cmd data..` without head or CRC
(`box_wrapper.decode.g3.md`, `motor_send_data`). `DATA_POS = 5`, `LEN_POS = 2` are module globals read at each use.

## Module level (`module_exec` `0x1b408`, `_module.c`)

The values of all module constants are in `box_wrapper.surface.txt` (runtime); this is the
statement map. Lines not shown report nothing (blank, comment, or a continuation).

```
1     import logging
2     import threading, chelper, math, struct
3     import json
4     import copy
5     import os
6     import numpy as np
7     from extras.auto_addr_wrapper import addr_manager_table_mb
8     from extras.base_info import base_dir
9     from enum import Enum, IntEnum
11    from gcode import ModuleCommandError
12    from util import partial, key_exists
13    from extras.auto_addr_wrapper import addr_manager_table_mb, DEV_TYPE_MB, DEV_TYPE_CFS_PRO
15-64 key_timeout = ... key_dry_heater_ac_not_plugged_err = ...   (one line each, surface.txt:20-57)
66    class BoxProtol:
68        class RetrudeStage(IntEnum):     # members 69-73, RETRUDE_STAGE_4 = 1 a literal
75        class ExtrudeStage(IntEnum):     # members 76-82, EXTRUDE_STAGE_5 = 4, _7 = 6 literals
84        START_ADDR = 1
86    class BoxError(ModuleCommandError): ...
126   class error(Exception): ...
169   Box_cmd = {...}
196-199 TIMEOUT_SHORT_TIME = 2, TIMEOUT_LONG_TIME = 150, TIMEOUT_LONGER_TIME = 300, TIMEOUT_MAX = 3600
201   cmd_timeout = {...}   # one entry per line 201-224, values the TIMEOUT_* names; 'EXTRUDE_PROCESS': 15
227   Material_str_to_num = {...}
228   state = {...}
235   mode = {...}
237-242 HEAD_POS = 0 .. DATA_POS = 5
243   class ParseData:
463   class BoxCfg:
561   class BoxState:
989   class BoxSave:
1114  class CutSensor:
1146  class DryRunInfo:
1186  BOX_NUM_POS = 1
1187  MATERIAL_NUM_POS = 2
1188  CMD_POS = 4                         # a second assignment, same value as line 241
1189  class BoxAction:
4021  class MultiColorMeterialBoxWrapper:
4022      error = BoxError
```

- **D** every import goes through the module's import helper (`FUN_000395e4`): level 1
  (`extras.<name>`) first, level 0 on `ImportError` (`cython_build.md`, the `import` row). No
  stock `extras/` module shadows any of the names, so each binds what a plain Python 3 import
  would. Line 2's four names fail at the same line, so one statement.
- **D** line 12: `partial` comes from `util` (stock `util.py:8` imports it from `functools`):
  the same object the surface page reported, through a different statement. Line 13: `DEV_TYPE_MB` and
  `DEV_TYPE_CFS_PRO` are imported from `extras.auto_addr_wrapper` (`auto_addr_wrapper.py:45`,
  `:48`), not defined here; `addr_manager_table_mb` is imported twice and is the one list
  object `auto_addr_wrapper.py:116` binds, shared by both modules for the life of the process
  (settles the surface's *inference*).
- **D** the nine classes without a base are created with an empty bases tuple (Cython's
  class creation with `type`), so `__bases__ == (object,)`; `error` derives from
  `Exception`, `BoxError` from `gcode.ModuleCommandError`, the two stage enums from `IntEnum`.
- **D** the `BoxProtol` aliases are literal constants (lines 72, 80, 82 store `int_1`, `int_4`,
  `int_6`); by Python's enum rules `RETRUDE_STAGE_4` is an alias of `RETRUDE_STAGE_2`,
  `EXTRUDE_STAGE_5` of `_2`, `EXTRUDE_STAGE_7` of `_4`. No method references `RetrudeStage`,
  `ExtrudeStage` or a stage name, and no other file of the stock tree does (`command grep -Rla`
  over `reference/`): only `BoxProtol.START_ADDR` is used. Whether the aliases were intended
  cannot be read from the binary; they change nothing.
- **D** module init creates exactly the 290 surface methods, in surface order, each `def`
  line equal to `co_firstlineno` (V); 30 of them get defaults tuples. `__test__ = {}` is
  Cython's `autotestdict`. Besides binding names it does nothing: no logging, file, printer,
  timer or thread. Importing `extras.base_info` runs its own module code (it reads
  `/etc/openwrt_release` to pick `base_dir`).
- **Confidence**: high (the call inventory of `module_exec` is complete).

## `error`

### `__init__(self, msg, gcode, reactor, stats, box_save)` - pw `0x1c391c`, impl `0x1c1330`, lines 127-166

```
127 def __init__(self, msg, gcode, reactor, stats, box_save):
128     if box_save.last_err == msg and 'key890' not in msg:
129         logging.warning('the same err, last_err: %s', box_save.last_err)
(130)       return
131     logging.info(msg)
132     self.gcode = gcode
133     self.reactor = reactor
134     self.gcode.respond_raw(msg)
135     box_save.last_err = msg
136     if 'key843' in msg or 'key853' in msg or 'key858' in msg or 'key859' in msg \
137             or 'key860' in msg or 'key861' in msg or 'key862' in msg:
(140)       return
141     if box_save.move_z:
142         self.gcode.run_script_from_command('G91')
143         self.gcode.run_script_from_command('G0 Z-%.2f F600' % box_save.move_z)
144         self.gcode.run_script_from_command('G90')
145         self.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
146         self.gcode.run_script_from_command('M400')
147         box_save.move_z = 0.0
148     if box_save.max_velocity:
149         self.gcode.respond_info('max_velocity = %s' % box_save.max_velocity)
150         self.gcode.run_script_from_command('G0 F%.2f' % box_save.max_velocity)
151         box_save.max_velocity = None
152     if box_save.max_accel:
153         self.gcode.respond_info('max_accel = %s' % box_save.max_accel)
154         self.gcode.run_script_from_command('M204 S%d' % box_save.max_accel)
155         box_save.max_accel = None
156     if box_save.speed_factor:
157         self.gcode.respond_info('speed_factor = %s' % box_save.speed_factor)
158         self.gcode.run_script_from_command('M220 S%s' % box_save.speed_factor)
159         box_save.speed_factor = None
160     if stats == 'paused':
161         self.gcode.run_script_from_command('M104 S140')
162         self.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
163     if stats == 'printing':
164         if self.gcode.printer.lookup_object('pause_resume').pause_start == False:
165             self.gcode.run_script_from_command('PAUSE')
166         self.gcode.run_script_from_command('M400')
```

- **D** pw: exactly six positional arguments, keywords accepted; all six reach the impl.
  `error___init__@0x1c1330` py 128 `RichCompare(box_save.last_err, msg, 2)` then
  `Contains(n_key890, msg, 3)` (`not in`). Py 136-139: seven `Contains(.., 2)` (`in`) tests in
  the order shown, any hit returns. Py 141, 148, 152, 156: truth tests,
  four independent `if`s. Py 160 and 163: `PyUnicode_Equals(stats, .., 2)`, both evaluated
  (`if`, not `elif`). Py 164: `RichCompare(pause_start, Py_False, 2)`, literally `== False`.
  Every G-code call re-reads `self.gcode`. No `Exception.__init__` call; `reactor` is only
  stored.
- **S** `error.__init__/same_other` (the same `key831` again: only the 129 warning) against
  `/same_key890` (the same `key890` again: reported in full) settles 128 as `not in`: a
  repeated error is suppressed, except `key890` (RFID slot errors), which is always reported.
  `/early_key843` .. `/early_key862` and `/early_substring` (`key8430`, a substring hit):
  return after 131-135 with `move_z` set and `stats == 'printing'`, so no motion and no pause.
  `/move_z`, `/move_z_negative` (text `G0 Z--3.00 F600`), `/limits` (`G0 F300.00`, `M204
  S20000` from `20000.7`, `M220 S1.0`, each value then reset), `/max_velocity_str` (`TypeError`
  at 150 after the `respond_info`), `/paused`, `/printing` (`PAUSE` then `M400`),
  `/printing_pausing` and `/printing_pause_start_none` (no `PAUSE`, `M400` still),
  `/printing_pause_start_zero` (`0 == False`: `PAUSE`), `/stats_none` (neither block),
  `/script_raises` (`G91` sent, the exception from the `G0` propagates, `move_z` not reset),
  `/msg_none` (`TypeError` at 128), `/msg_bytes_same` (`TypeError` at 128).
- **S** `error.__init__/one_argument`: `TypeError: __init__() takes exactly 6 positional
  arguments (2 given)` (Cython's wording; the surface's `bus` gate). `error.__str__/positional`: a
  positionally built `error` has all five arguments as `args`, so `str(e)` is their tuple repr,
  including the reprs of the `gcode` and `reactor` objects (`error.__str__/args` built with
  keywords has `args == ()`).
- **Contract**: every raiser builds the exception before raising it, so all of 131-166 runs
  first; raisers pass `print_stats.state` as `stats` (*inference* from
  `D BoxAction_timeout_process`, G3).
- **WALL** (all inside the constructor, before the caller's `raise`): 142-146 `G91`,
  `G0 Z-<move_z> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400` when `box_save.move_z`; 150
  `G0 F<max_velocity>`; 154 `M204 S<max_accel>`; 158 `M220 S<speed_factor>`; 161-162
  `M104 S140`, `BOX_MOVE_TO_SAFE_POS` when `stats == 'paused'`; 165 `PAUSE` when printing and
  `pause_resume.pause_start == False`. Rows in the index's motion table.
- **Confidence**: high (D + S, every branch driven).

## `ParseData`

### `__init__(self)` - pw `0x34244`, impl `0x34210`, lines 244-(245)

```
244 def __init__(self):
(245)     pass
```

- **D** no decompile file: the impl only returns `None` and names no traceback, so the tool
  cannot attribute it; the surface page attributes it by its PyMethodDef position (*inference*).
- **S** `ParseData.__init__/extra_argument` (`TypeError: __init__() takes exactly one argument
  (2 given)`), `/keyword` (`TypeError: __init__() takes no keyword arguments`): a METH_O
  method (`klipper/deviations.md` 7); `init.txt`: no call, no attribute.
- **Confidence**: high for behaviour, *inference* for the body's form.

### `parse_uint16_num_to_byte(self, data)` - pw `0x1ca468`, impl `0x1ca2d0`, lines 248-(253)

```
248 def parse_uint16_num_to_byte(self, data):
249     high_byte = (data >> 8) & 0xff
250     low_byte = data & 0xff
252     byte_string = bytes([high_byte, low_byte])
(253)   return byte_string
```

- **D** py 249 `FUN_001ca0e4(data, int_8, 8)` then `& 0xff`; `FUN_001ca0e4` is `x >> N`
  (fallback `PyNumber_Rshift`, read in disassembly at `0x1ca2c4`; S below). Line 251 holds no
  statement.
- **S** `ParseData.parse_uint16_num_to_byte/*`: `0x1234` -> `b'\x12\x34'`, `0x12345` ->
  `b'\x23\x45'` (low 16 bits), `-1` -> `b'\xff\xff'`, `True` -> `b'\x00\x01'`; `str`, `None`,
  `float` -> `TypeError` (`unsupported operand type(s) for >>`).
- **Confidence**: high.

### `parse_num_string_to_byte(self, data)` - pw `0x1c1184`, impl `0x1c0edc`, lines 378-(380)

```
378 def parse_num_string_to_byte(self, data):
379     byte_string = bytes([int(c) for c in data])
(380)   return byte_string
```

- **D** py 379: a list comprehension over `data` with Cython's `int()`, then `bytes()`; `c`
  in V. One byte per element: a digit string becomes one byte per digit, not a number.
- **S** `ParseData.parse_num_string_to_byte/*`: `'012'` -> `b'\x00\x01\x02'`, `'256'` ->
  `b'\x02\x05\x06'`, `''` -> `b''`, `['255', '1']` -> `b'\xff\x01'`, `b'12'` -> `b'12'`;
  `'1a'` -> `ValueError` (`invalid literal for int()`); `['256']`, `[-1]` -> `ValueError`
  (`bytes must be in range(0, 256)`); `5`, `None` -> `TypeError` (not iterable).
- **Confidence**: high.

### `parse_num_to_byte(self, data)` - pw `0x1c0d30`, impl `0x1c0c64`, lines 383-(385)

```
383 def parse_num_to_byte(self, data):
384     byte_string = bytes([data])
(385)   return byte_string
```

- **S** `ParseData.parse_num_to_byte/*`: `0`, `255`, `True` -> one byte; `256`, `-1` ->
  `ValueError` (`bytes must be in range(0, 256)`); `'1'`, `b'\x01'`, `1.0`, `None` ->
  `TypeError` (`.. cannot be interpreted as an integer`). Also `S BoxAction.motor_send_data/*`
  (G3), where it builds the frame's length byte.
- **Confidence**: high.

### `get_key_from_value(self, dict, v)` - pw `0x1c0a44`, impl `0x1c04fc`, lines 388-(392)

```
388 def get_key_from_value(self, dict, v):
389     for key, value in dict.items():
390         if value == v:
(391)           return key
(392)   return None
```

- **D** py 389 calls `dict.items()` (any object with `items()`); py 390 `RichCompare(value, v,
  2)`, `value` on the left.
- **S** `ParseData.get_key_from_value/*`: the first key in insertion order wins
  (`Box_cmd`-like `{'GET_FILAMENT_SENSOR_STATE': b'\x08', 'GET_FILAMENT_AND_BUFFER_STATE':
  b'\x08'}` -> `'GET_FILAMENT_SENSOR_STATE'`); `8` against `b'\x08'` -> `None`; no match,
  empty -> `None`; a list or `None` -> `AttributeError`; items of three ->
  `ValueError: too many values to unpack (expected 2)`.
- **Confidence**: high.

### `get_cmd_num(self, data_send, return_method)` - pw `0x3cd1c`, impl `0x3c888`, lines 395-(406)

```
395 def get_cmd_num(self, data_send, return_method):
396     num_map_char = ['A', 'B', 'C', 'D']
397     num_map_num = [1, 2, 3, 4]
398     cmd_num = data_send[DATA_POS - 1]
399     num = []
400     for i in range(4):
401         if cmd_num & (1 << i):
402             if return_method == 'CHAR':
403                 num.append(num_map_char[i])
404             elif return_method == 'NUM':
405                 num.append(num_map_num[i])
(406)   return num
```

- **D** py 398 `data_send[4]`: the request's first data byte, a 4-bit slot mask; py 400 a C
  loop of 4; py 402/404 `PyUnicode_Equals(.., 2)`, only for a set bit.
- **S** `ParseData.get_cmd_num/CHAR_*`, `/NUM_*`: masks `0`, `1`, `5`, `15`, `0x1f` (bits above
  3 ignored) and `-1`; `'char'`, `b'CHAR'`, `None` as method -> `[]`; a request shorter than 5
  -> `IndexError`; `None` -> `TypeError`; a `str` request -> `TypeError` at 401.
- **Confidence**: high.

### `get_rfid(self, msg)` - pw `0x1c0024`, impl `0x1bf530`, lines 409-(432); genexpr body `0x1c01d0`, line 426

```
409 def get_rfid(self, msg):
410     num_map = ['A', 'B', 'C', 'D']
411     length = msg[LEN_POS]
412     data_pos = DATA_POS
(413)   num = None
414     ret = {}
415     while data_pos < length + 2:
416         rfid = []
417         if chr(msg[data_pos]) == ':':
418             num = chr(msg[data_pos - 1])
419             head = data_pos + 1
(420)           tail = None
421             while chr(msg[data_pos]) != ';':
422                 data_pos += 1
423                 if data_pos > length + 2:
(424)                   return None
(425)           tail = data_pos
426             rfid = ''.join(chr(byte) for byte in msg[head:tail])
427             if num not in num_map:
(428)               continue
429             ret[num] = rfid
430         data_pos += 1
431     logging.info('ret: %s' % ret)
(432)   return ret
```

- **D** a closure scope holds `msg`, `head`, `tail` for the genexpr (`byte` is a placeholder:
  genexpr loop names are not in the binary). Py 415 and 423 recompute `length + 2`; py 427
  `Contains(num, num_map, 3)` (`not in`).
- **S** `ParseData.get_rfid/two_slots` (`b'A:1234;B:5678;'` -> `{'A': '1234', 'B': '5678'}`)
  settles 427 as `not in`. `/empty_value` -> `{'A': ''}`; `/repeated_slot` -> the last wins;
  `/slot_e`, `/colon_first_func_2` -> `{}`; `/colon_first_func_A`: a `':'` as first data byte
  takes the func byte as the slot letter (`{'A': '12'}` for func `0x41`); `/no_semicolon` ->
  `None` with no log; `/no_semicolon_crc_3b`: a CRC byte of `0x3b` ends the value (`{'A':
  '12'}`); `/high_bytes`: bytes `>= 0x80` become U+0080..U+00FF; `/no_data` -> `{}`;
  `/len_too_big`, `/short` -> `IndexError`; `/none` -> `TypeError`; `/str` -> `TypeError` at
  415; `/list` behaves as `bytes`.
- **Issues**: the scan reaches the CRC byte (`notes/issues/box_wrapper.md`).
- **Confidence**: high.

### `get_remain_len(self, data_send, msg)` - pw `0x1bf304`, impl `0x1be7d8`, lines 440-(448)

```
440 def get_remain_len(self, data_send, msg):
441     num_char = self.get_cmd_num(data_send, 'CHAR')
442     num_num = self.get_cmd_num(data_send, 'NUM')
443     data_msg = msg[DATA_POS:DATA_POS + 4]
444     remain_len_values = []
445     for i in num_num:
446         remain_len_values.append(str(data_msg[i - 1]))
447     remain_len = dict(zip(num_char, remain_len_values))
(448)   return remain_len
```

- **D** py 441/442 attribute lookups of `get_cmd_num`; py 443 `PyObject_GetSlice` (slice
  `msg[5:9]`); py 446 `str()`; py 447 `dict(zip(..))`.
- **S** `ParseData.get_remain_len/all_slots` (`{'A': '10', 'B': '20', 'C': '30', 'D': '40'}`,
  values decimal `str`), `/slots_a_c`, `/no_slots` (`{}`, `msg` still sliced),
  `/one_data_byte_slots_a_b` (`{'A': '10', 'B': '204'}`: slot B silently reads the CRC
  `0xcc`), `/one_data_byte` (`IndexError` for slot C), `/msg_none` and `/msg_none_no_slots`
  (`TypeError: 'NoneType' object is unsliceable`, Cython's wording, `klipper/deviations.md` 1),
  `/short_request` (`IndexError` from `get_cmd_num`).
- **Issues**: the CRC read on a short frame (`notes/issues/box_wrapper.md`).
- **Confidence**: high.

### `get_measuring_wheel(self, data_send, msg)` - pw `0x1cee54`, impl `0x1cdb80`, lines 450-(459)

```
450 def get_measuring_wheel(self, data_send, msg):
451     sub_cmd_msg = data_send[DATA_POS - 1]
452     logging.info('sub_cmd_msg: %d' % sub_cmd_msg)
453     if sub_cmd_msg == 1:
455         data_hex = (msg[DATA_POS] << 24) + (msg[DATA_POS + 1] << 16) + (msg[DATA_POS + 2] << 8) + msg[DATA_POS + 3]
456         data = struct.unpack('<f', struct.pack('<I', data_hex))[0]
457         logging.info('[get_measuring_wheel] data_hex: 0x%x, data:%s' % (data_hex, data))
(458)       return data
(459)   return 0
```

- **D** py 453 `PyInt_EqObjC(sub_cmd_msg, 1)`; py 455 `FUN_001cd934` is `x << N` (fallback
  `PyNumber_Lshift`, disassembly `0x1cdb74`; S below); py 456 `struct` read at each use. Net:
  `msg[5..8]` as a big-endian IEEE-754 float32. Line 454 holds no statement.
- **S** `ParseData.get_measuring_wheel/one` (`3f800000` -> `1.0`), `/nan`, `/true_sub_command`
  (`True == 1`), `/other_sub_command` (`0`, `msg` untouched, so `None` is harmless),
  `/msg_none`, `/short_msg` (errors at 455), `/three_data_bytes` (reads the CRC: `0x3f8000cc`),
  `/str_request` (`TypeError: %d format: a number is required, not str` at 452),
  `/none_request`.
- **Confidence**: high.

### `get_box_status(self, msg)` - pw `0x1cd788`, impl `0x1ca614`, lines 255-(375)

```
255 def get_box_status(self, msg):
256     from collections import namedtuple
260     BoxStatus = namedtuple('BoxStatus', [
(261)       'temperature', 'dry_and_humidity', 'jam_status', 'mode', 'photoelectric_status',
            'rfid_scrap_status', 'ac_connected', 'left_humidity_fan_on', 'right_humidity_fan_on',
            'temp_left', 'humidity_left', 'fault_left', 'temp_right', 'humidity_right', 'fault_right',
(280)   ])
281     raw_temp_main = msg[DATA_POS]
283     temperature = raw_temp_main if raw_temp_main < 128 else raw_temp_main - 256
288     dry_and_humidity = msg[DATA_POS + 1]
291     if dry_and_humidity > 100:
292         logging.warning(f'Invalid humidity value: {dry_and_humidity}, set to 0')
297     jam_status = msg[DATA_POS + 2]
302     mode = msg[DATA_POS + 3]
307     photoelectric_status = msg[DATA_POS + 4]
312     rfid_scrap_status = msg[DATA_POS + 5]
317     ac_status = msg[DATA_POS + 6]
319     ac_connected = ac_status & 1
321     left_humidity_fan_on = (ac_status >> 2) & 1
323     right_humidity_fan_on = (ac_status >> 3) & 1
328     raw_temp_left = msg[DATA_POS + 7]
329     temp_left = raw_temp_left if raw_temp_left < 128 else raw_temp_left - 256
330     temp_left_valid = raw_temp_left != 128
332     humidity_left = msg[DATA_POS + 8]
333     humidity_left_valid = humidity_left != 255
338     fault_left = msg[DATA_POS + 9]
343     raw_temp_right = msg[DATA_POS + 10]
344     temp_right = raw_temp_right if raw_temp_right < 128 else raw_temp_right - 256
346     humidity_right = msg[DATA_POS + 11]
347     humidity_right_valid = humidity_right != 255
352     fault_right = msg[DATA_POS + 12]
357     result = BoxStatus(temperature=str(temperature), dry_and_humidity=str(dry_and_humidity),
                           jam_status=jam_status, mode=str(mode),
                           photoelectric_status=photoelectric_status, rfid_scrap_status=rfid_scrap_status,
                           ac_connected=ac_connected, left_humidity_fan_on=left_humidity_fan_on,
                           right_humidity_fan_on=right_humidity_fan_on,
                           temp_left=temp_left if temp_left_valid else None,
                           humidity_left=humidity_left if humidity_left_valid else None,
                           fault_left=fault_left, temp_right=temp_right,
                           humidity_right=humidity_right if humidity_right_valid else None,
                           fault_right=fault_right)
374     logging.info(f'get_box_status: {result}')
(375)   return result
```

- **D** py 256: a function-local import through the module's import helper, so the
  package-relative `extras.collections` is tried first (`cython_build.md`, the `import` row;
  stock has none). Py 260: a new `namedtuple` class on every call. Py 283, 329, 344:
  conditional expressions (`< 128` else `- 256`). Py 292: the warning is the only action, the
  value is not reset (no `int_0` in the function). Py 330, 333, 347: `!= 128`, `!= 255`,
  `!= 255`; there is no test on `raw_temp_right` (no local for it in V). Py 357: an
  all-keyword call. Py 374: an f-string Cython reduces to a concatenation.
- **Layout** (data byte `k` is `msg[5 + k]`): 0 temperature (signed, `str`), 1 humidity
  (`str`), 2 jam, 3 mode (`str`), 4 photoelectric, 5 RFID scrap, 6 AC byte (bit 0 connected,
  bit 2 left fan, bit 3 right fan), 7 left temperature (signed, `0x80` -> `None`), 8 left
  humidity (`255` -> `None`), 9 left fault, 10 right temperature (signed, no `None`), 11 right
  humidity (`255` -> `None`), 12 right fault. At least 18 bytes; the CRC is not read.
- **S** `ParseData.get_box_status/typical`; `/temperature_*` (`128` -> `'-128'`, `255` ->
  `'-1'`); `/humidity_101`, `/humidity_255` (the warning, value kept: `'101'`); `/ac_*` (bits
  0, 2, 3; `0x02` sets nothing), settling `FUN_001ca0e4` as `>>`; `/temp_left_128` -> `None`,
  `/temp_left_129` -> `-127`; `/humidity_left_255`, `/humidity_right_255` -> `None`;
  `/temp_right_128` -> `-128`; `/short_5` .. `/short_17` (`IndexError` at the first missing
  byte, after the humidity warning once byte 1 is read); `/none`, `/str` (`TypeError`), `/list`,
  `/bytearray` (as `bytes`); `/result_type`: the class's `__module__` is the caller's module
  (`'__main__'` in the harness), since the compiled function pushes no Python frame for
  `namedtuple` to read.
- **Issues**: the humidity reset that does not happen, and `temp_right` without the `0x80`
  test (`notes/issues/box_wrapper.md`).
- **Mechanism**: a plain-Python port gives the class its own module name, where stock gives the
  caller's: no consumer reads it (*inference*: `__module__` appears only in `repr` of the class,
  not of an instance); the compiled form matches stock.
- **Confidence**: high.

## `DryRunInfo`

### `__init__(self, num, dry_auto_left=1, dry_auto_right=1, humidity_auto_left=0, humidity_auto_right=0, keep_temp=None, keep_dry_time=30, keep_dry_and_humidity=35, keep_dry_bin_list=None, is_running=False, running_mode=None)` - pw `0x38818`, impl `0x38500`, lines 1147-1161

```
1147 def __init__(self, num, dry_auto_left=1, dry_auto_right=1, humidity_auto_left=0,
                  humidity_auto_right=0, keep_temp=None, keep_dry_time=30,
                  keep_dry_and_humidity=35, keep_dry_bin_list=None, is_running=False,
                  running_mode=None):
1150     self.num = num
1151     self.is_running = False
1152     self.running_mode = [0, 0]
1153     self.error_happened = [0, 0]
1154     self.dry_auto_left = dry_auto_left
1155     self.dry_auto_right = dry_auto_right
1156     self.humidity_auto_left = humidity_auto_left
1157     self.humidity_auto_right = humidity_auto_right
1158     self.keep_temp = keep_temp
1159     self.keep_dry_time = keep_dry_time
1160     self.keep_dry_and_humidity = keep_dry_and_humidity
1161     self.keep_dry_bin_list = keep_dry_bin_list if keep_dry_bin_list is not None else []
```

- **D** the pw passes ten values to the impl and drops `is_running` and `running_mode`; 1151
  and 1152 store constants; 1161 is an identity test against `None`, so a falsy non-`None`
  value is kept and a given list is stored by reference.
- **S** `DryRunInfo.__init__/ignored_arguments` (`is_running=True, running_mode=[1, 1]` leave
  `False` and `[0, 0]`), `/bin_list_zero` (`0` kept), `/bin_list_given`, `/bin_list_empty`;
  `/no_num`, `/too_many`, `/unknown_keyword` (Cython's argument errors).
- **Confidence**: high.

### `to_dict(self)` - pw `0x384f8`, impl `0x38198`, lines 1163-1174

```
1163 def to_dict(self):
1165     return {'num': self.num, 'is_running': self.is_running,
                 'dry_auto_left': self.dry_auto_left, 'dry_auto_right': self.dry_auto_right,
                 'humidity_auto_left': self.humidity_auto_left,
                 'humidity_auto_right': self.humidity_auto_right, 'keep_temp': self.keep_temp,
                 'keep_dry_time': self.keep_dry_time,
                 'keep_dry_and_humidity': self.keep_dry_and_humidity,
                 'keep_dry_bin_list': self.keep_dry_bin_list}
```

- **D** one dict display, keys in this order, one attribute read per line 1166-1174;
  `running_mode` and `error_happened` are not in it. **S** `DryRunInfo.to_dict/fresh`.
- **Confidence**: high.

### `__repr__(self)` - pw `0x38190` (no separate impl), lines 1177-1184

```
1177 def __repr__(self):
1178     return (f'DryRunInfo(num={self.num}, is_running:{self.is_running}, '
                 f'dry_auto_left={self.dry_auto_left}, dry_auto_right={self.dry_auto_right}, '
                 f'humidity_auto_left={self.humidity_auto_left}, humidity_auto_right={self.humidity_auto_right}, '
                 f'keep_temp={self.keep_temp}, keep_dry_time={self.keep_dry_time}, '
                 f'keep_dry_and_humidity={self.keep_dry_and_humidity}, '
                 f'keep_dry_bin_list={self.keep_dry_bin_list}), running_mode={self.running_mode}')
```

- **D** a 22-part string join; the attributes are read on lines 1178-1184 in this order.
- **S** `DryRunInfo.__repr__/fresh`: `DryRunInfo(num=1, is_running:False, dry_auto_left=1,
  dry_auto_right=1, humidity_auto_left=0, humidity_auto_right=0, keep_temp=None,
  keep_dry_time=30, keep_dry_and_humidity=35, keep_dry_bin_list=[]), running_mode=[0, 0]`: the
  colon after `is_running` and the `)` before `, running_mode=` are stock text. `/set`.
- **Confidence**: high.

## `BoxAction` helpers

### `get_slot_mask(self, slots)` - pw `0x36f58`, impl `0x36c04`, lines 1363-1368

```
1363 def get_slot_mask(self, slots):
1364     slot_map = {'A': 1, 'B': 2, 'C': 4, 'D': 8}
(1365)   mask = 0
1366     for slot in slots:
1367         mask |= slot_map.get(slot, 0)
(1368)   return mask
```

- **D** a fresh dict each call (the module's `Material_str_to_num` is not used); py 1367
  `FUN_00031e54(slot_map, slot, int_0)`, Cython's dict `.get` with a default (S below), then
  `|=`.
- **S** `BoxAction.get_slot_mask/a_and_unknown` (`1`: unknown slots add 0), `/str_ab` (`3`: a
  string iterates characters), `/str_abcd` (`15`), `/empty`, `/duplicates`, `/lowercase`,
  `/other_types` (`0`), `/unhashable` (`TypeError`), `/none` (`TypeError`).
- **Confidence**: high.

### `convert_scv(self, cv)`, `convert_tcv(self, cv)` - pw `0x136d5c`/`0x1365c0`, impl `0x136780`/`0x135fe4`, lines 2740-2748, 2750-2758

```
2740 def convert_scv(self, cv):
(2741)   try:
2742         self.scv.r = cv[0]
2743         self.scv.g = cv[1]
2744         self.scv.b = cv[2]
2745     except Exception as err:
2746         logging.warning('convert_scv err, cv: %s' % cv)
(2747)       return False
(2748)   return True
```

`convert_tcv` is the same on `self.tcv` with `'convert_tcv err, cv: %s'`.

- **D** no string parsing: three constant-index reads and three cffi field stores into the
  `rgb_t` (`struct { uint8_t r, g, b; }`) built in `BoxAction.__init__`. A colour string is
  turned into numbers by the callers' callers (`MultiColorMeterialBoxWrapper.get_flush_len`,
  `cmd_get_flush_len`, G5), which settle the colour formats `get_flushing_volume` sees.
- **S** `BoxAction.convert_scv/*` and `/convert_tcv/*` read back `(result, r, g, b)`:
  - accepted: a list, tuple, `bytes`, `bytearray`, a dict keyed `0, 1, 2`, or anything longer
    whose first three items are ints `0..255` (`bool` too): `True`;
  - refused with the warning and `False`, fields untouched: any string (`'FF0000'`,
    `'#FF0000'`, `''`), `[]`, `None`, an `int`, a dict without the keys, an item above 255,
    below 0, or a `float`;
  - half written, then `False`: `[1, 2]` leaves `(1, 2, 0)`, `(7,)` leaves `r = 7`;
  - raises out of the method: `()` and a 2-tuple, because the handler's own `'%s' % cv` treats
    the tuple as the format arguments (`TypeError`).
- **Issues**: the partial write and the handler's `TypeError` (`notes/issues/box_wrapper.md`).
- **Confidence**: high.

### `material_volume_to_length(self, volume)` - pw `0x1c6790`, impl `0x1c672c`, lines 3002-3003

```
3002 def material_volume_to_length(self, volume):
3003     return volume / 2.4
```

- **D** `FUN_001c65dc(volume, float_2_4)`, a float-constant helper used only here. **S**
  `BoxAction.material_volume_to_length/24` (`10.0`), `/1` (`0.4166666666666667`), `/float`,
  `/true`, `/str` and `/none` (`TypeError ... for /`), `/huge` (`OverflowError`): division.
  `2.4` mm² is about the cross-section of 1.75 mm filament (*inference* for the intent).
- **Confidence**: high.
