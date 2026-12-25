# filament_rack_wrapper: behaviour

You need this page when you check or change the source of `filament_rack_wrapper`: every method, with the evidence. What the
module does is on [Spool holder](../docs/spool_holder.md).

Stock `1.1.7.0`, `extras/filament_rack_wrapper.cpython-39.so` (Cython 0.29.21, string `_cython_0_29_21` in the blob). Inputs from the surface:
`filament_rack_wrapper.surface.{txt,md}`, `filament_rack_wrapper.init*.txt`. Claims marked *inference* are not established and must not be cited as stock behaviour.

This file keeps the evidence, the decoded logic of every method, the branches and edges driven, the
confidence and the stock line numbers. The finished module is `klipper/modules/filament_rack_wrapper.py`.

## Evidence and commands

Run from the repo root, bash:

```bash
OUT=~/k2-notes/rack; B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/filament_rack_wrapper.cpython-39.so; mkdir -p $OUT
GCC='GCC compiler not found. Skipping compilation.'
python3 tools/decompile/cython_tables.py $B > $OUT/rack.tables
for d in decomp decomp2; do mkdir $OUT/$d && /opt/ghidra/support/analyzeHeadless $OUT ghidra -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonDecompile.java $OUT/rack.tables $OUT/$d extras.filament_rack_wrapper 600 -deleteProject; done
tests/harness/run.sh $OUT/v_probe.py | grep -vxF "$GCC" > $OUT/v.txt   # v_probe.py and crc_probe.py are not in this repository
tests/harness/run.sh $OUT/crc_probe.py | grep -vxF "$GCC"
tests/harness/run.sh tests/harness/drive.py filament_rack_wrapper stock tests/klipper/filament_rack_wrapper_scenarios.py \
  2>$OUT/drive.stock.cpu | grep -vxF "$GCC" > tests/recorded/filament_rack_wrapper.drive.txt
```

- **D** (static): `$OUT/decomp/<Class>.<method>.c`, one file per method
  (`CythonDecompile.java` with the retry option, default 2 GB heap; no function needed a retry, none
  failed). Citations read `D <function>@<entry> py N`. The full output (25,079 lines) stays outside
  the repo.
- **S** (runtime, wins over D): `filament_rack_wrapper.drive.txt`, 392 scenarios from
  `tests/klipper/filament_rack_wrapper_scenarios.py` run against the genuine blob; two consecutive runs
  byte-identical, stderr only the GCC line. Citations read `S <Class>.<method>/<case>`; inside a
  class section the class prefix is dropped.
- **V**: `v_probe.py` imports the stock module and prints, for every method of both classes,
  `co_firstlineno`, `co_argcount` and `co_varnames` (exact `def` lines and local names). Two runs
  identical. The script is not in this repository.
- **CRC**: `crc_probe.py` calls stock `chelper.get_ffi()` and `msgblock_485_crc8` on the stock
  `c_helper.so` (`K2_CHELPER` unset): `03 ff 02 -> 64`, and the control `03 00 0a -> 8b` of
  `notes/protocol/msgblock_485.md`. The script is not in this repository.
- **Consumers' D**, read-only from the caches of the other decodes:
  - mcw: `~/k2-notes/mcw/decomp`, produced by the command in
    `motor_control_wrapper.decode.md:24-31` . The
    three files used here are byte-identical in that run and in the later `decomp2` and `decomp3`
    of the same cache.
  - box: `~/.cache/k2-open/box/decomp2` (304 files). Of its three failed functions
    (`BoxAction.process_msg`, `BoxAction.send_data`, `_module`), none references
    `remain_material` or `filament_rack`: `~/k2-notes/surface/box.refs`
    (`CythonRefs`) lists exactly 13 functions with `remain_material`, all decompiled.
- **Source**: stock `extras/base_info.py`, `extras/filament_rack.py`, `gcode.py`, `klippy.py`,
  `reactor.py`, `config/F008_CR0CN240319C13/gcode_macro.cfg`; Creality's core changes per
  `klippy_stock_core.md`.
- **Strings**: `command grep -a` over the stock rootfs (consumers, the `userdata/box` sweep).

Stock line numbers come from `AddTraceback`'s `py_line` argument. A statement that cannot fail
(`else:`, `try:`, `break`, `return`, a constant assignment) reports none; its line is bounded by
its neighbours only.

The decode was made per method, as pseudo-code from D only; every reading below was checked against D and settled
by S where D left a choice.

## The tools (proof of method)

- 49/49 PyMethodDef addresses of the `surface.md` entry map: 47 head a D function; the other two,
  `RemainMaterial.init` pw `0x25010` and `enable_get_filament` pw `0xaf34`, are two-instruction
  thunks `mov r0, r1; b <impl>` (objdump), with nothing to decompile.
- Two Ghidra runs byte-identical (`diff -r decomp decomp2`), 30 files, no `DECOMPILE FAILED`, no
  retry logged.
- `module_exec` decompiled to its end: its error lines are the imports and every `def` line V
  reports (1-6, 8, 9 ... 457).
- Two GOT loads `CythonDecompile.java` leaves unnamed (`is_different_type_material`,
  `__DT_PLTGOT + 0x208 / 0x220`) were resolved statically: `readelf -d` gives PLTGOT `0x3fd94`,
  `readelf -rW` gives `0x3ff9c R_ARM_GLOB_DAT _Py_FalseStruct` and `0x3ffb4 ... _Py_TrueStruct`.
- `CythonDecompile.java` gives the `Contains` helper (`0x85e8`, `__Pyx_PySequence_ContainsTF`) two
  arguments and hides its third, the op. Read at each of the 5 calls with `arm-none-eabi-objdump -d`
  on the stock `.so`: the helper returns `PySequence_Contains(seq, item) == (op == 2)`, so `r2 = 2`
  is `in` and `r2 = 3` is `not in`. All five agree with this decode:

  | Call | Function | py | `r2` | Branch after it | Reading | Ours (compiled) |
  |------|----------|----|------|-----------------|---------|-----------------|
  | `0xfcd4` | `is_different_type_material` (body `0xfb0c`, entry `0x101e8` is a thunk) | 332 | 3 | `beq` on 0 to line 335 | `last not in current` | `0xffcc`, 3, `beq` |
  | `0xfcf0` | same | 332 | 3 | same | `current not in last` | `0xffe8`, 3, `beq` |
  | `0x23d48` | `RemainMaterial.init` | 25 | 2 | `beq` on 0 to py 29 | `'remain_material' in data` | `0x242cc`, 2, `beq` |
  | `0x290e8` | `cmd_filament_rack_flush` | 417 | 2 | `bne` on 1 to the skip label `0x29f4c` | skip when `remain_tmp in ignore_ops` | `0x29678`, 2, `bne` |
  | `0x29110` | same | 417 | 2 | same | skip when `current_tmp in ignore_ops` | `0x296a0`, 2, `bne` |

  At 417 stock tests `in` and skips the colour block when it holds; the behaviour is that of a
  `not in` reading (S `FilamentRackWrapper.cmd_filament_rack_flush/colour_ignored_*`), but
  `not in` and `not x in y` (which Cython folds to `not in`) both compile to op 3 with the opposite
  branch. `if not (remain_tmp is None or remain_tmp in ignore_ops or current_tmp is None or
  current_tmp in ignore_ops):` compiles to op 2 and stock's `subs; blt; bne` at both calls, with
  the same stack slots, so `klipper/modules/filament_rack_wrapper.py` uses it; the spelling itself is
  *inference*. Our column: `arm-none-eabi-objdump -d` on `klipper/toolchain/cython_build.sh`'s output.
- `cmd_filament_rack_pre_flush`'s body `FUN_0000aa14` is not in D (it has no traceback string, so
  nothing in it can fail); objdump shows it loading one GOT object, increfing it and returning it.
  S settles the behaviour.

## Stock build

- **Cached builtins.** `open`, `range`, `hex` and `chr` are looked up once at module init (D
  `_module.c`, `builtin_open = GetBuiltinName(n_open)` ...); `str` and `len` compile to
  `PyUnicode_Type` and `PyObject_Size`. A module-global `open` does not reach the stock blob (it
  would reach a plain `.py`), so the scenarios use real files. `os`, `json`, `logging`,
  `threading`, `time`, `subprocess`, `copy` and `base_dir` are module globals looked up at every
  use.
- **Inline `max(a, b)` evaluates `b` first.** Cython 0.29.21 compiles builtin `max(a, b)` to
  `b if b > a else a` with `b` evaluated before `a`. Where both arguments are calls, compiled stock
  runs the second call first: S `FilamentRackWrapper.cmd_filament_rack_set_temp/rack_hotter` shows
  `get_material_target_temp()` before `get_material_target_temp(type='101001')`. Plain CPython
  would run them the other way.
- **Language level 2** (`cython_build.md`): the comprehension variables `j` and `pair` of
  `cmd_filament_rack_flush` are function locals (V lists them); `except ... as err` names stay
  bound. Neither is read afterwards in stock, so neither is observable. No integer constant
  division, no Python 2 builtins, no multi-argument `print`.
- **C-typed locals.** Cython inferred `send_data`'s `timeout` (boxed as `PyFloat_FromDouble(0.5)`
  at the call), `beep`'s `isEnanleBeep` and the `range` loop counters as C types. Not observable.
- **`%` formatting.** Every log and console line is formatted with `%` before the call; logging
  always gets one finished argument, except `logging.error(err)` and `logging.warning(err)` with
  the exception object itself (S shows them as `FileNotFoundError: ...` etc.).

## Module level (D `_module.c` `module_exec@000060c4`, V)

```python
import logging, threading                 # py 1
import copy, time                         # py 2
import os                                 # py 3
import json                               # py 4
from extras.base_info import base_dir     # py 5
import subprocess                         # py 6
class RemainMaterial:                     # py 8
class FilamentRackWrapper:                # py 64
```

- Neither class names a base: module init passes the empty tuple it builds with `PyTuple_New(0)` as
  both classes' bases (D `module_exec@000060c4` py 8, 64). `(object)` would build `(object,)` from
  the builtin, as our compiled form does (`~/.cache/k2-open/flash/rack_static/`).
- `base_dir` comes from the open `extras/base_info.py:29-34`: `/mnt/UDISK` when
  `/etc/openwrt_release` exists (it does in the rootfs), else `/usr/data`. `surface.txt` shows
  `'/mnt/UDISK'`.
- Line 7 reports nothing. The loader is `extras/filament_rack.py:1-3` (`load_config` ->
  `FilamentRackWrapper(config)`).

## RemainMaterial

### `__init__(self, config)` - pw `0x255ac`, impl `0x25018`, lines 9-15

```python
self.path = os.path.join(base_dir, 'creality/userdata/box/remain_material_data.json')  # py 10
self.config = config                                                                    # py 11
self.color = None                                                                       # py 12
self.type = None                                                                        # py 13
self.velocity = None                                                                    # py 14
self.init()                                                                             # py 15
```

S `RemainMaterial.__init__/default_path` (reads `color` and `type` from the file),
`/base_dir_moved` (the module global moves the path; the directory is missing, so `init` logs
`ERROR`).

### `init(self)` - pw `0x25010` (thunk), impl `0x234b0`, lines 17-34

```python
data = {}                                                    # py 18
if os.path.exists(self.path):                                # py 19
    try:
        with open(self.path, 'r') as file:                   # py 21
            data = json.load(file)                           # py 22
    except Exception as err:                                 # py 23
        logging.error(err)                                   # py 24
    if data and 'remain_material' in data:                   # py 25
        self.color = data.get('remain_material', {})['color']  # py 26
        self.type = data.get('remain_material', {})['type']    # py 27
        return
data['remain_material'] = {'color': None, 'type': None}      # py 29
try:
    with open(self.path, 'w') as file:                       # py 31
        json.dump(data, file)                                # py 32
except Exception as err:                                     # py 33
    logging.error(err)                                       # py 34
```

- The `exists` false branch jumps straight to py 29 (D `RemainMaterial_init@000234b0`); line 25
  sits inside the `exists` block. `json.dump` has no keyword arguments: `ensure_ascii=True`, no
  indent.
- **A missing file is created, not read.** Directory present: the defaults
  `{"remain_material": {"color": null, "type": null}}` are written with no log (S `init/file_missing`).
  Directory missing: the write fails and logs `ERROR [Errno 2] No such file or directory: '<path>'`
  at py 34 (S `init/dir_missing`). That is the `ERROR` of `init.txt`: the harness has no
  `/mnt/UDISK/creality/userdata/box/`.
- Valid file with the key: `color` and `type` set, nothing written, `velocity` untouched
  (S `init/valid`, `/valid_extra_keys`, `/non_ascii`).
- `{}` (falsy) and a dict without the key are rewritten with the defaults added, existing keys
  first (S `init/empty_dict`, `/other_keys_only`). Corrupt or empty file: `ERROR` with the
  `JSONDecodeError`, then overwritten with the defaults (S `init/corrupt`, `/empty_file`). A
  directory at the path: two `ERROR`s (S `init/path_is_directory`).
- **Raises out of `__init__`** (klippy would fail at config load): `{"remain_material": {}}`
  `KeyError: 'color'`; `{"color": "x"}` only, `KeyError: 'type'` with `color` already set;
  `null`, a string, any top-level non-dict JSON (S `init/material_*`, `/top_*`, `/path_None`).
  `"remain_material"` or `["remain_material"]` at top level pass the `in` test and raise
  `AttributeError` at py 26.

### `save(self, color=None, type=None)` - pw `0x232a0`, impl `0x21c68`, lines 36-52

```python
self.color = color                                                  # py 37
self.type = type                                                    # py 38
data = {}                                                           # py 39
try:
    with open(self.path, 'r') as file:                              # py 41
        data = json.load(file)                                      # py 42
except Exception as err:                                            # py 43
    logging.error(err)                                              # py 44
data['remain_material'] = {'color': self.color, 'type': self.type}  # py 45
logging.info('save: color: %s, type: %s' % (self.color, self.type))  # py 46
try:
    with open(self.path, 'w') as file:                              # py 48
        json.dump(data, file)                                       # py 49
except Exception as err:                                            # py 50
    logging.error(err)                                              # py 51
self.get_velocity()                                                 # py 52
```

- No `exists` check: a missing file logs `ERROR [Errno 2]` from the read, then writes (S
  `save/file_missing`). Other top-level keys are kept; `remain_material` is replaced wholesale
  (S `save/keeps_other_keys`, `/replaces_material_wholesale`); a corrupt file loses its other keys
  (S `save/corrupt`).
- A top-level list raises `TypeError` at py 45 after `color` and `type` are set: no log, no write,
  no velocity refresh (S `save/top_list`).
- A value `json.dump` cannot encode (`b'x'`) truncates the file and leaves a partial write, logs
  `ERROR`, and still refreshes the velocity (S `save/not_serialisable`).
- `get_velocity` raising propagates after the write (S `save/get_velocity_raises`).
- Caller: `cmd_filament_rack_flush` py 455 and box's `MultiColorMeterialBoxWrapper.material_change_flush`
  py 4514 (cross-module contract below).

### `get_velocity(self)` - pw `0x21c60` (METH_O, one function), lines 54-55

```python
self.velocity = self.config.get_printer().lookup_object('filament_rack').get_material_target_speed(type=self.type)  # py 55
```

- Keyword-only call with `type=self.type`. With `type=None` the speed getter falls back to the
  rack's own `filament_rack_data['material_type']`, the **current** material, not the remaining one
  (S `get_velocity/type_None`, `FilamentRackWrapper.find_objs/rack_is_self` -> `360`).
- `lookup_object` raising propagates, `velocity` unchanged (S `get_velocity/lookup_raises`).

### `get_status(self)` - pw `0xb088` (METH_O, one function), lines 57-61

```python
return {'remain_material_color': self.color,        # py 59
        'remain_material_type': self.type,          # py 60
        'remain_material_velocity': self.velocity}  # py 61
```

No `eventtime` (surface); only `FilamentRackWrapper.get_status` calls it, with no argument.
S `get_status/default`, `/set`.

## FilamentRackWrapper

### `__init__(self, config)` - pw `0x21760`, impl `0x1cff4`, lines 65-113

```python
self.printer = config.get_printer()                                   # py 66
self.reactor = self.printer.get_reactor()                             # py 67
self.gcode = self.printer.lookup_object('gcode')                      # py 68
not_pin = config.get('not_pin', None)                                 # py 69
self.addr = config.getint('addr', default=17)                         # py 70
self.extrude = config.getint('extrude', default=140, minval=0, maxval=300)        # py 71
self.temp = config.getint('temp', default=220, minval=140, maxval=350)            # py 72
self.velocity = config.getint('velocity', default=360, minval=0, maxval=900)      # py 73
self.diff_material_type_min_flush_len = config.getfloat('max_temp_flush_times', default=370, minval=300, maxval=1000)  # py 74
self.max_temp_flush_times = config.getint('max_temp_flush_times', default=3, minval=0, maxval=10)                     # py 75
self.beep_didi_param = config.getfloatlist('didi', default=())        # py 76
self.need_clean_length = config.getint('need_clean_length', default=70, minval=0, maxval=200)  # py 77
buttons = self.printer.load_object(config, 'buttons')                 # py 78
self.material_database = os.path.join(base_dir, 'creality/userdata/box/material_database.json')  # py 79
self.system_config = os.path.join(base_dir, 'creality/userdata/config/system_config.json')       # py 80
self._serial = None                                                   # py 81
self.toolhead = None                                                  # py 82
self.print_stats = None                                               # py 83
self.output_pin_fan0 = None                                           # py 84
self.fan0_last_value = None                                           # py 85
self.can_get_filament_rack = False                                    # py 86
self.can_get_filament_rack_tmp = False                                # py 87
self.box = None                                                       # py 88
if config.has_section('motor_control') and config.getsection('motor_control').getint('switch') == 1:  # py 89
    self.printer.register_event_handler('auto_addr:start', self.enable_get_filament)   # py 90
else:
    self.printer.register_event_handler('klippy:ready', self.enable_get_filament)      # py 92
self.printer.register_event_handler('klippy:ready', self.find_objs)                    # py 93
self.gcode.register_command('FILAMENT_RACK', self.cmd_filament_rack)                    # py 94
self.gcode.register_command('FILAMENT_RACK_FLUSH', self.cmd_filament_rack_flush)        # py 95
self.gcode.register_command('FILAMENT_RACK_SAVE_FAN', self.cmd_save_fan)                # py 96
self.gcode.register_command('FILAMENT_RACK_RESTORE_FAN', self.cmd_restore_fan)          # py 97
self.gcode.register_command('FILAMENT_RACK_SET_TEMP', self.cmd_filament_rack_set_temp)  # py 98
self.gcode.register_command('FILAMENT_RACK_PRE_FLUSH', self.cmd_filament_rack_pre_flush)  # py 99
self.gcode.register_command('FILAMENT_RACK_MODIFY', self.cmd_filament_rack_modify)      # py 100
self.gcode.register_command('SET_COOL_TEMP', self.cmd_set_cool_temp)                    # py 101
self.filament_rack = None                                             # py 102
if not_pin:                                                           # py 103
    logging.info('[filament rack] not_pin: %s' % not_pin)             # py 104
    buttons.register_buttons([not_pin], self._button_handler)         # py 105
else:
    logging.warning('[filament rack] do not define not_pin')          # py 107
self.filament_rack_data = {'vender': '-1', 'color_value': '-1', 'material_type': '-1'}  # py 108, items 109
self.remain_material = RemainMaterial(config)                         # py 113
```

- Each store reports its own line (raw D lines 1400-1522 for 80-89). The condition on 89 is one
  `and`: a single `else` block at 92 is reached from both tests. `== 1` (Cython's int fast path):
  `switch: 2` stays on `klippy:ready` (S `__init__/motor_control_switch_2`).
- `not_pin` is a truth test: `not_pin:` empty logs the warning (S `__init__/not_pin_empty`).
- Config errors are stock's own `key252`/`key253`/`key282`/`key335` messages (S
  `__init__/extrude_301`, `/temp_139`, `/velocity_901`, `/velocity_float`, `/didi_text`,
  `/need_clean_length_201`, `/motor_control_switch_text`, `/motor_control_without_switch`). The
  double read of `max_temp_flush_times` (surface) is S `__init__/max_temp_flush_times_3` and `_370`.
- `addr` is read and stored, and no method reads it: `n_addr` appears only in `__init__` and
  `_module` (D). `send_data` sends to the literal `0x11` (stock bug, `notes/issues`). The same holds
  for `need_clean_length` (`n_need_clean_length` only in `__init__` and `_module`).
- The 108-112 layout (one dict literal, items reported at 109) is bounded only.

### `find_objs(self)` - impl `0x1cfec` (METH_O), lines 115-121

```python
self._serial = self.printer.lookup_object('serial_485 ' + 'serial485')   # py 116
self.toolhead = self.printer.lookup_object('toolhead')                   # py 117
self.print_stats = self.printer.lookup_object('print_stats')             # py 118
self.output_pin_fan0 = self.printer.lookup_object('output_pin fan0')     # py 119
self.box = self.printer.lookup_object('box')                             # py 120
self.remain_material.get_velocity()                                      # py 121
```

- The serial name is concatenated at run time (`PyNumber_Add`, unfolded). No `lookup_object`
  default: a missing object raises stock's `key122 Unknown config object` at `klippy:ready` and
  the later lookups do not run (S `find_objs/missing_*`). So the rack requires `[box]`.
- After `klippy:ready` `remain_material_velocity` is the current material's speed, `360`
  (`velocity`) on a fresh install (S `find_objs/rack_is_self`).

### `_button_handler(self, eventtime, state)` - pw `0xdca0`, impl `0xd924`, lines 123-126

```python
logging.info('[filament rack] not_pin trigger, state: %s' % state)  # py 124
if state:                                                          # py 125
    self.reactor.register_callback(self.send_data)                 # py 126
```

`eventtime` is unused. `state` is the `%` operand itself: `(1,)` formats as `1`, `(1, 2)` and `()`
raise `TypeError` before any callback (S `_button_handler/*`). Registered only when `not_pin` is
set; stock `buttons.py:82` passes 0 or 1.

### `enable_get_filament(self)` - pw `0xaf34` (thunk), impl `0xaea4`, lines 128-129

```python
self.can_get_filament_rack = True  # py 129
```

Takes no event arguments. S `enable_get_filament/sets_flag`. What `auto_addr:start` passes is
`motor_control_wrapper`'s side (needs its decode).

### `check_rfid_valid(self, rfid)` - pw `0x1c6fc`, impl `0x1af00`, lines 131-145

```python
material_type = rfid[12:17]                                                     # py 132
try:
    if os.path.exists(self.material_database):                                  # py 134
        with open(self.material_database, 'r') as file:                         # py 135
            data = json.load(file)                                              # py 136
            material_list = data.get('result', {}).get('list', [])             # py 137
            for i in range(len(material_list)):                                 # py 138
                material_id = material_list[i].get('base', {}).get('id', None)  # py 139
                if material_id is not None and material_type == material_id:    # py 140
                    self.gcode.respond_info('material_type: %s' % material_type)  # py 141
                    return True
except Exception as err:                                                        # py 143
    logging.error('material database get extrusion speed: %s' % err)           # py 144
return False
```

- First match wins; entries without `base`, without `id` or with `id: null` are skipped (S
  `check_rfid_valid/shape_entry_without_base` etc. find `PLA` after them). Any error aborts the
  scan with `ERROR` and `False`, even when a later entry would match (S `/shape_result_null`,
  `/shape_base_null`, `/shape_entry_int`, `/shape_invalid` ...). An int `id` never equals the str
  (S `/shape_id_int`). `respond_info` raising inside the `with` ends as `ERROR`, `False`
  (S `/respond_info_raises`).
- The error text is the speed getter's (copy-paste in stock). `rfid` sliced outside the `try`:
  `None` raises (S `/rfid_None`).

### `send_data(self, eventtime=None)` - pw `0x27458`, impl `0x25cfc`, lines 147-177

Generators: line 163, constructor `0xbcb0`, body `0xd480`; line 170, constructor `0xbbc8`, body
`0xd638`.

```python
if self.can_get_filament_rack is False:                       # py 148
    if self.can_get_filament_rack_tmp is True:                # py 149
        return
    self.can_get_filament_rack_tmp = True                     # py 152
    while self.can_get_filament_rack is False:                # py 153
        self.reactor.pause(self.reactor.monotonic() + 1)      # py 154
background_thread = threading.Thread(target=self.beep)        # py 155
background_thread.start()                                     # py 156
cmd = b'\x02'
addr = b'\x11'
timeout = 0.5
state = b'\xff'
length = b'\x03'
data_send = addr + length + state + cmd                       # py 162
send_data_string = ' '.join(hex(byte) for byte in data_send)  # py 163
logging.info('[filament rack] data_send: %s' % send_data_string)  # py 164
ret = self._serial.cmd_send_data_with_response(data_send, timeout)  # py 165
if ret is None:
    logging.warning('[filament rack] do not get respond')     # py 167
    return
rfid = ''.join(chr(byte) for byte in ret[5:-1])               # py 170
if len(rfid) == 40 and self.check_rfid_valid(rfid):           # py 171
    logging.info('[filament rack] rfid: %s' % rfid)           # py 172
    self.filament_rack_data['vender'] = rfid                  # py 173
    self.filament_rack_data['material_type'] = rfid[11:17]    # py 174
    self.filament_rack_data['color_value'] = rfid[17:24]      # py 175
else:
    logging.warning('[filament rack] rfid[%s] is error' % rfid)  # py 177
```

- **Gate.** Identity tests. Before `enable_get_filament` the first call waits in 1 s reactor pauses
  (`monotonic() + 1`: S `send_data/gate_wait_twice` records `pause(101.0)`, `pause(102.0)`); a
  second call while one waits returns at once (S `/gate_already_waiting`).
  `can_get_filament_rack_tmp` is never reset, and a flag that is not the `False` object does not
  wait (S `/gate_flag_None`, `/gate_flag_0`, `/gate_tmp_truthy_not_True`).
- **Request.** `cmd_send_data_with_response(b'\x11\x03\xff\x02', 0.5)`, `retries_en` default
  (S `send_data/reply_*`). Log line `[filament rack] data_send: 0x11 0x3 0xff 0x2`. RS485 detail
  below.
- **Reply.** `ret[5:-1]`, one character per byte (`chr`, Latin-1 range). Accepted only with exactly
  40 characters and a database match (`check_rfid_valid`); then `vender` holds the whole RFID,
  `material_type` `rfid[11:17]`, `color_value` `rfid[17:24]` (S `/reply_valid`). 39/41 characters
  or no match: `WARNING rfid[...] is error`, data unchanged (S `/reply_39`, `/reply_41`,
  `/reply_valid_no_database_match`). The reply's STATE byte is never checked.
- **Thread.** `threading.Thread(target=self.beep).start()` before the request: no `daemon`, no
  `join`.
- Raises propagate: request raising, `_serial` `None` (an `auto_addr:start` before `klippy:ready`),
  `filament_rack_data` `None` after the INFO line, non-bytes replies inside the genexpr (S
  `/request_raises`, `/serial_None`, `/rack_data_None`, `/reply_str`, `/reply_int`).
- Callers: `cmd_filament_rack` (`eventtime=None`) and the button callback (`eventtime`), both
  unused (S `/from_button`). On the button path a raise is logged by the stock reactor
  (`klippy_stock_core.md` 2).

### `beep(self)` - pw `0x1aef8` (METH_O, one function), lines 179-212

```python
isEnanleBeep = True
try:
    if os.path.exists(self.system_config):                               # py 183
        with open(self.system_config, 'r') as f:                         # py 184
            data = json.loads(f.read())                                  # py 185
            if data.get('user_info', {}).get('sound_sw', 1) == 0:        # py 186
                isEnanleBeep = False
except Exception as err:                                                 # py 188
    logging.error('system config get sound switch: %s' % err)            # py 189
if not isEnanleBeep:
    return
if len(self.beep_didi_param) != 0:                                       # py 194
    for index in range(len(self.beep_didi_param)):                       # py 195
        if (index & 1) == 0:
            try:
                logging.info('beep')                                     # py 198
                ret = subprocess.check_output('/usr/bin/beep.sh %s' % str(self.beep_didi_param[index]), shell=True).decode('utf-8')  # py 199
                logging.info(ret)                                        # py 200
            except Exception as err:                                     # py 201
                logging.error(err)                                       # py 202
            time.sleep(self.beep_didi_param[index])                      # py 203
        else:
            time.sleep(self.beep_didi_param[index])                      # py 205
else:
    try:
        logging.info('beep')                                             # py 208
        ret = subprocess.check_output('/usr/bin/beep.sh 0.2', shell=True).decode('utf-8')  # py 209
        logging.info(ret)                                                # py 210
    except Exception as err:                                             # py 211
        logging.error(err)                                               # py 212
```

- Sound off only for `sound_sw` equal to `0` (`0`, `0.0`, `false`); `"0"`, `null`, `2`, a missing
  key or file beep (S `beep/sound_sw_*`, `/user_info_empty`, `/config_missing`). A config error
  logs `ERROR` and beeps (S `/user_info_null`, `/top_list`, `/invalid`, `/empty`,
  `/config_is_directory`).
- The binary counts `index` in C and tests `(index & 1) == 0` (D
  `FilamentRackWrapper_beep@0001aef8` py 195). Cython 0.29.21 at the default directives types
  `index` as C for `& 1` but not for `% 2` (`~/.cache/k2-open/flash/rack_static/cyexp/`),
  so the source takes the `& 1` form. That stock's source used `&` is an inference: it is one form
  Cython types as C, not shown to be the only one.
- Didi pattern: even indices beep then sleep, odd indices only sleep (S `/didi_three`: 2 beeps,
  3 sleeps); a failed beep still sleeps (S `/didi_raises_on_even`). A negative or non-number
  value raises out of the thread (S `/didi_negative`, `/didi_str`); `None` raises at 194.
- Runs on the thread `send_data` starts: blocking `check_output` and `time.sleep` never touch the
  reactor. Not a printer-motion path: an external buzzer script.

### `cmd_filament_rack(self, gcmd)` - pw `0x18868`, impl `0x18734`, lines 214-215

```python
self.send_data()  # py 215
```

`gcmd` unused (S `cmd_filament_rack/*`). Not called from F008's config; seven other model configs
run it from `[delayed_gcode STARTUP_READ_FILAMENT_RACK_RFID]` (e.g.
`F012_CR0CN200400C10/gcode_macro.cfg:1185-1189`).

### `cmd_set_cool_temp(self, gcmd)` - pw `0x1858c`, impl `0x17a34`, lines 217-225

```python
if self.print_stats.state == 'paused':                                   # py 218
    if self.toolhead.extruder.get_heater().target_temp >= self.toolhead.extruder.get_heater().min_extrude_temp:  # py 219
        self.gcode.run_script_from_command('SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=hotend_temp VALUE=%s' % self.toolhead.extruder.get_heater().target_temp)  # py 220
    self.gcode.run_script_from_command('M104 S140')                      # py 221
elif self.print_stats.state == 'printing':                               # py 222
    logging.warning('unknown action')                                    # py 223
else:
    self.gcode.run_script_from_command('M104 S0')                        # py 225
```

- `get_heater()` runs three times on the `>=` path (S `cmd_set_cool_temp/paused_hot`), twice
  otherwise. A paused print below `min_extrude_temp` is heated to 140 without saving the target
  (S `/paused_below_min`, `/paused_cold`). Any state other than the exact strings `paused` and
  `printing` turns the heater off (S `/state_*`). Before `klippy:ready` it raises (S
  `/before_ready`).
- The saved `hotend_temp` is read by the resume macros (`gcode_macro.cfg:885-928`).

### `get_status(self, eventtime)` - pw `0x17890`, impl `0x174c0`, lines 227-229

```python
ret = copy.deepcopy(self.filament_rack_data)        # py 228
ret.update(self.remain_material.get_status())       # py 229
return ret
```

Keys: `filament_rack_data`'s own (`vender`, `color_value`, `material_type`, in that order, plus any
other key stored there), then `remain_material_color`, `remain_material_type`,
`remain_material_velocity` (overwriting a same-named key in place). S `get_status/*`
(`copy_recorded` records the `deepcopy`).

### `get_material_target_temp(self, type=None, max=False)` - pw `0x172a8`, impl `0x14bec`, lines 232-260

```python
type_tmp = self.filament_rack_data['material_type'] if type is None else type   # py 234
if type_tmp is None or type_tmp == 'None' or type_tmp == '-1':                  # py 235
    logging.warning('failed to obtain consumable type')                         # py 236
    return self.temp                                                            # py 237
type_tmp = type_tmp[1:6]                                                        # py 238
temp = None
try:
    if os.path.exists(self.material_database):                                  # py 242
        with open(self.material_database, 'r') as file:                         # py 243
            data = json.load(file)                                              # py 244
            material_list = data.get('result', {}).get('list', [])             # py 245
            for i in range(len(material_list)):                                 # py 246
                material_id = material_list[i].get('base', {}).get('id', None)  # py 247
                nozzle_temp = material_list[i].get('kvParam', {}).get('nozzle_temperature', None)  # py 248
                nozzle_max_temp = material_list[i].get('base', {}).get('maxTemp', None)            # py 249
                if material_id is not None and nozzle_temp is not None and material_id == type_tmp:  # py 250
                    temp = int(nozzle_temp) if max is False else int(nozzle_max_temp)  # py 251
                    break
except Exception as err:                                                        # py 253
    logging.error('material database get nozzle temp: %s' % err)               # py 254
if temp is None:
    logging.warning('get material target temp fail')                           # py 257
    return self.temp                                                            # py 258
logging.info('get material temp: %d' % temp)                                    # py 260
return temp
```

- The material code is characters 1-5 of the stored type (`'101001'` -> `'01001'`), matched
  against `base.id` with `==` (S `get_material_target_temp/match` -> 215; with `max` -> 240).
- `max` is an identity test against `False`: `1`, `0`, `None`, `''` all take `maxTemp` (S
  `/max_*`); a match without `maxTemp` logs `ERROR` and falls back (S `/max_without_maxTemp`).
- Fallback `self.temp` (220) for the sentinels `None`, `'None'`, `'-1'`, a missing file, no
  match, and every caught error (S `/sentinel_default`, `/no_file`, `/no_match`, `/file_*`,
  `/top_*`, `/path_*` ...). `int()` conversions: `220.9` -> 220, `true` -> 1, `'0'` -> 0 (not the
  fallback); text, `NaN`, `Infinity` are caught (S `/temp_*`).
- Uncaught: a non-sequence type (`5`) at the slice, a `filament_rack_data` without the key
  (S `/type_int`, `/state_missing_key`).

### `get_material_target_speed(self, type=None)` - pw `0x14a38`, impl `0x12640`, lines 263-292

As the temp getter (lines 265-269, 273-280, 284-285 and 288), with these differences:

```python
max_volumetric_speed = material_list[i].get('kvParam', {}).get('filament_max_volumetric_speed', None)  # py 279
if material_id is not None and max_volumetric_speed is not None and material_id == type_tmp:  # py 280
    self.gcode.respond_info('max_volumetric_speed: %s' % max_volumetric_speed)  # py 281
    speed = float(max_volumetric_speed) / 2.4                   # py 282
    break
# except: logging.error('material database get extrusion speed: %s' % err)    # py 285
# fail:   logging.warning('get material extrusion speed fail'); return self.velocity   # py 288, 289
logging.info('get material extrusion speed: %d' % speed)        # py 291
return speed * 60                                               # py 292
```

- Found: `float(x) / 2.4 * 60` (S `get_material_target_speed/match` -> `575.0` for `'23'`).
  Fallback: `self.velocity` unscaled (360). The console line is sent before the conversion, so a
  bad value still echoes (S `/speed_text`).
- **Uncaught at py 291**: `NaN` and `Infinity` reach `'%d' %` outside the `try` (S `/speed_nan`,
  `/speed_nan_str`, `/speed_infinity_str`).

### `get_material_type(self, type=None)` - pw `0x1248c`, impl `0x101f0`, lines 294-322

As the temp getter, reading `base.meterialType`; the sentinel and fail paths return `None`, not a
config default:

```python
meterialType = material_list[i].get('base', {}).get('meterialType', None)  # py 310
if material_id is not None and meterialType is not None and material_id == type_tmp:  # py 311
    self.gcode.respond_info('meterialType: %s' % meterialType)  # py 312
    meterial_type = meterialType
    break
# except: logging.error('material database get extrusion speed: %s' % err)    # py 316 (the speed getter's text)
# fail:   logging.warning('get material base type fail'); return None           # py 319
logging.info('get next material type: %s' % meterial_type)     # py 322
return meterial_type
```

The value is returned as stored (`5`, `''`, `['PLA']`: S `get_material_type/meterialType_*`).

### `is_different_type_material(self)` - pw `0x101e8` (METH_O, one function), lines 325-337

```python
last_material_type = self.get_material_type(type=self.remain_material.type)   # py 328
current_material_type = self.get_material_type()                              # py 329
if last_material_type is None or current_material_type is None:
    return False
if last_material_type not in current_material_type and current_material_type not in last_material_type:  # py 332
    return True
last_temp = self.get_material_target_temp(type=self.remain_material.type)     # py 335
current_temp = self.get_material_target_temp()                                # py 336
if abs(last_temp - current_temp) > 10:                                        # py 337
    return True
return False
```

- The constants are `_Py_FalseStruct` / `_Py_TrueStruct` (GOT, see the tools). The containment
  sense is `not in`: `PLA` against `PETG` returns `True` without the temperature calls; equal types
  go on to compare temperatures (S `is_different_type_material/disjoint`, `/same_code`).
- **Substring families** (`PLA`/`PLA-CF`, `PET`/`PETG`, `PP`/`PPS`) count as the same type and fall
  through to the temperature test: difference 10 -> `False`, 11 -> `True` (S `/substring_diff_10`,
  `/substring_diff_11`). Same type 20 degrees apart -> `True` (S `/same_type_hotter`).
- Up to four full database parses per call. A non-str type from the database raises (S
  `/type_not_str`, `argument of type 'int' is not iterable`: `last` is the item, `current` the
  container).

### `quickly_wait_heating(self, set_temp)` - pw `0x28520`, impl `0x275fc`, lines 341-353

```python
self.gcode.run_script_from_command('M104 S%d' % set_temp)               # py 342
target_temp = self.toolhead.extruder.get_heater().target_temp           # py 343
while True:
    if self.printer.is_shutdown():                                      # py 345
        return
    cur_temp = self.toolhead.extruder.get_heater().smoothed_temp        # py 347
    if target_temp - 10 <= cur_temp <= target_temp + 10 and self.toolhead.extruder.get_heater().can_extrude:  # py 348
        break
    self.reactor.pause(self.reactor.monotonic() + 0.5)                  # py 350
self.gcode.run_script_from_command('G91')                               # py 351
self.gcode.run_script_from_command('G0 E0.01 F60')                      # py 352
self.gcode.run_script_from_command('G90')                               # py 353
```

- Window `target - 10 <= cur <= target + 10` inclusive (S `quickly_wait_heating/low_edge`,
  `/high_edge` pass; `/below_low_edge`, `/above_high_edge` pause once), and `can_extrude` (S
  `/cannot_extrude_then_can`).
- **No timeout**: only shutdown ends a wait that never enters the window (S `/shutdown_while_cold`:
  `M104 S0`, room temperature, pauses until `is_shutdown()`; no `G0`). `%d` truncates `219.7`
  (S `/set_temp_float` -> `M104 S219`).
- Leaves the G-code state absolute and the feed rate at `F60`; stock macros wrap the callers in
  `SAVE_GCODE_STATE`/`RESTORE_GCODE_STATE` (`gcode_macro.cfg:78,97,107,131`).

### `cmd_filament_rack_set_temp(self, gcmd)` - pw `0xf964`, impl `0xf280`, lines 355-359

```python
temp = max(self.get_material_target_temp(type=self.remain_material.type),
           self.get_material_target_temp())       # py 356, inline max: second call runs first
logging.info('temp = %s' % temp)                  # py 357
self.quickly_wait_heating(temp)                   # py 358
self.gcode.run_script_from_command('M400')        # py 359
```

Call order and result: S `cmd_filament_rack_set_temp/rack_hotter` (no-argument call first, 250),
`/remain_hotter`, `/tie_int_float` (a tie returns the `type=` result), `/real_wait` (the full wait
sequence, then `M400`).

### `cmd_filament_rack_pre_flush(self, gcmd)` - pw `0xb960`, lines 361-378

No call, returns `None` (S `cmd_filament_rack_pre_flush/any`, `/after_ready`). Lines 362-378 report
nothing.

### `blow(self)` - `0xd478` (METH_O, one function), lines 379-384

```python
fan0_value = self.output_pin_fan0.last_value * self.output_pin_fan0.scale   # py 380
self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=255')            # py 381
self.gcode.run_script_from_command('G4 P3000')                              # py 382
self.gcode.run_script_from_command('M400')                                  # py 383
self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=%.2f' % fan0_value)  # py 384
```

No `None` guard (S `blow/fan_None`) and no `try`: a G-code error at 382 or 383 would leave fan0
at 255 (D); S `/first_script_raises` shows an error at 381 skipping the rest. S `blow/half` ->
`VALUE=127.50`.

### `cmd_save_fan(self, gcmd)` - pw `0xcd0c`, impl `0xca34`, lines 386-390

```python
if self.output_pin_fan0 is not None:                                    # py 387
    if self.fan0_last_value is None:                                    # py 388
        self.fan0_last_value = self.output_pin_fan0.last_value * self.output_pin_fan0.scale  # py 389
    self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=0.0')    # py 390
```

A second save keeps the first value, `0` included (identity test) (S `cmd_save_fan/keeps_saved`,
`/keeps_zero`).

### `cmd_restore_fan(self, gcmd)` - pw `0xc88c`, impl `0xc5e8`, lines 392-396

```python
if self.output_pin_fan0 is not None:                                    # py 393
    if self.fan0_last_value is not None:                                # py 394
        self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=%.2f' % self.fan0_last_value)  # py 395
    self.fan0_last_value = None                                         # py 396
```

Without the fan object the saved value is kept (S `cmd_restore_fan/before_ready_keeps`); a failed
restore keeps it too (S `/script_raises`, `/saved_str`).

### `cmd_filament_rack_flush(self, gcmd)` - pw `0x2ce60`, impl `0x286d0`, lines 398-455

```python
self.gcode.run_script_from_command('M106 P0 S50')                       # py 399
remain_max_temp = self.get_material_target_temp(type=self.remain_material.type, max=True)            # py 401
remain_temp = self.get_material_target_temp(type=self.remain_material.type)                          # py 402
current_max_temp = self.get_material_target_temp(type=self.filament_rack_data['material_type'], max=True)  # py 403
current_temp = self.get_material_target_temp(type=self.filament_rack_data['material_type'])          # py 404
max_temp = max(remain_max_temp, current_max_temp)                       # py 405
temp = max(remain_temp, current_temp)                                   # py 406
speed = self.get_material_target_speed(type=self.filament_rack_data['material_type'])                # py 408
flush_len = self.diff_material_type_min_flush_len if self.is_different_type_material() else self.extrude  # py 411
ignore_ops = ['-1', 'none', 'unknown']                                  # py 412
remain_tmp = self.remain_material.color                                 # py 414
current_tmp = self.filament_rack_data['color_value']                    # py 416
if remain_tmp is not None and remain_tmp not in ignore_ops and current_tmp is not None and current_tmp not in ignore_ops:  # py 417
    remain_hex_pairs = [remain_tmp[j:j + 2] for j in range(1, len(remain_tmp), 2)]       # py 421
    scv = [int(pair, 16) for pair in remain_hex_pairs]                                   # py 422
    current_hex_pairs = [current_tmp[j:j + 2] for j in range(1, len(current_tmp), 2)]    # py 423
    tcv = [int(pair, 16) for pair in current_hex_pairs]                                  # py 424
    flush_len_tmp = self.box.box_action.get_flush_len(scv, tcv)                          # py 425
    if flush_len_tmp:                                                                    # py 426
        flush_len = max(flush_len_tmp, flush_len)                                        # py 427
logging.info('hys: remain_material.color: %s, remain_material.type: %s, filament_rack_data: %s, remain_max_temp = %s, remain_temp = %s, current_max_temp = %s, current_temp = %s, ' % (
    self.remain_material.color, self.remain_material.type, self.filament_rack_data,
    remain_max_temp, remain_temp, current_max_temp, current_temp))      # py 428-429
length = []                                                             # py 430
self.box.box_action.cal_flush_list(flush_len, length)                   # py 431
self.gcode.respond_info('hys: flush_length: %s, length_list: %s, temp: %s, max_temp: %s' % (
    flush_len, length, temp, max_temp))                                 # py 432-433
velocity = []                                                           # py 434
velocity.append(speed)                                                  # py 435
for i in range(len(length)):                                            # py 436
    if i > 0 and i == len(length) - 1:                                  # py 437
        if remain_temp > current_temp:                                  # py 438
            ret = self.box.box_action.check_flush_temp_and_extrude(length[i], self.max_temp_flush_times, temp, max_temp, velocity, max_temp_flush=True)  # py 439
        else:
            ret = self.box.box_action.check_flush_temp_and_extrude(length[i], self.max_temp_flush_times, temp, temp, velocity, max_temp_flush=True)      # py 441
    else:
        if remain_temp >= current_temp:                                 # py 443
            ret = self.box.box_action.check_flush_temp_and_extrude(length[i], i, temp, max_temp, velocity, max_temp_flush=True)  # py 444
        else:
            ret = self.box.box_action.check_flush_temp_and_extrude(length[i], i, temp, temp, velocity, max_temp_flush=True)      # py 446
    if ret is False:
        self.box.box_state.clear_e_err()                                # py 448
        return False
    self.blow()                                                         # py 450
    if i != len(length) - 1:                                            # py 451
        self.box.box_action.nozzle_clean(circle=False)                  # py 452
    else:
        self.box.box_action.nozzle_clean()                              # py 454
self.remain_material.save(color=self.filament_rack_data['color_value'], type=self.filament_rack_data['material_type'])  # py 455
```

- **Base length**: `diff_material_type_min_flush_len` (the int `370`: klippy returns an absent
  option's default unconverted, S `FilamentRackWrapper.__init__/board_values`; the first read of
  `max_temp_flush_times`) for different materials, else `extrude` (140) (S
  `cmd_filament_rack_flush/different_types`, `/same_type`, `/is_different_*`).
- **Colour adjustment** only when both colours are set and not `-1`/`none`/`unknown` (S
  `/colours_compared` calls `get_flush_len([255, 0, 0], [0, 255, 0])`; `/colour_ignored_*` do
  not). Pieces start at index 1 (`'0RRGGBB'`); a 6-character colour is read misaligned (S
  `/colour_six_chars`). A truthy result can only raise the length; a tie returns the box's value
  (D, inline `max(flush_len_tmp, flush_len)`; S `/flush_len_tie_int` ties two equal ints, so it
  shows the length, `370`, not which object). Bad colours raise (S `/colour_not_hex`,
  `/colour_int`).
- **Segments**: `cal_flush_list` fills `length` in place. Index `i`, except the last of two or more,
  which gets `max_temp_flush_times` (3): S `/three_segments` -> indices 0, 1, 3. Wipes are
  `circle=False` except after the last segment.
- **Temperature argument**: `>=` for the other segments, `>` for the last: with equal temperatures
  the first segment gets `max_temp`, the last `temp` (S `/equal_temps_two`: `(100.0, 0, 250, 280)`
  then `(50.0, 3, 250, 250)`). Velocity is `[speed]` (S `/rack_type_unknown` -> `[360]`).
- **Abort**: a segment returning the `False` object clears the box error and returns `False`: no
  blow, no further segment, no save (S `/check_false_first`, `/check_false_second`); `None` and `0`
  continue (S `/check_None_and_zero`).
- **Save**: the rack's colour and type become the remaining material (S `/colours_compared` file
  diff). No `try` anywhere: every error propagates as a G-code error.

### `cmd_filament_rack_modify(self, gcmd)` - pw `0xf0d4`, impl `0xdfb4`, lines 457-480

```python
color_value = None
material_type = None
vender = None
try:
    color_value = gcmd.get_command_parameters().get('COLOR_VALUE')       # py 462
    material_type = gcmd.get_command_parameters().get('MATERIAL_TYPE')   # py 463
    vender = gcmd.get_command_parameters().get('VENDER')                 # py 464
except Exception as err:                                                 # py 465
    logging.warning(err)                                                 # py 466
    return
if color_value is None:
    logging.warning('color_value get failed')                           # py 469
    color_value = '-1'
if material_type is None:
    logging.warning('material_type get failed')                         # py 472
    material_type = '-1'
if vender is None:
    logging.warning('vender get failed')                                # py 475
    vender = '-1'
logging.info('vender: %s, color_value: %s, material_type: %s' % (vender, color_value, material_type))  # py 477
self.filament_rack_data['material_type'] = material_type                 # py 478
self.filament_rack_data['color_value'] = color_value                     # py 479
self.filament_rack_data['vender'] = vender                               # py 480
```

- Raw parameter strings, no `GCodeCommand.get` (so `klippy_stock_core.md` 1 does not apply). An
  empty value is stored as `''` (S `cmd_filament_rack_modify/empty_value`).
- `master-server` sends only `COLOR_VALUE` and `MATERIAL_TYPE` (strings `FILAMENT_RACK_MODIFY
  COLOR_VALUE=%s MATERIAL_TYPE=%s`), so every app-side change logs `vender get failed` and stores
  `vender = '-1'` (S `/app_form`).

## RS485 request (`send_data`)

- Data handed to `serial_485`: `b'\x11\x03\xff\x02'`, addr `0x11` (17), len `0x03`, state `0xff`,
  func `0x02`, no payload; timeout 0.5 s, `retries_en` default (S `send_data/reply_*`).
- On the wire: the queue prepends `0xF7` and appends the CRC
  (`notes/protocol/serial_485_wrapper.md:57-58`); the CRC covers offsets 2..len+1
  (`notes/protocol/msgblock_485.md:21-26`), here `03 FF 02`, which stock `msgblock_485_crc8` gives
  as `0x64` (CRC probe). Composed frame: `F7 11 03 FF 02 64`.
- Per `serial_485_wrapper.decode.md` (`cmd_send_data_with_response`): pending key `#addr_17` +
  `#cmd_2`, up to 5 sends of 0.5 s on misses, `None` after the fifth.
- Reply: the whole checked frame `F7 11 LEN STATE 02 DATA.. CRC`; 40 data bytes (LEN `0x2B`, a
  46-byte frame) are the RFID string.
- The config value `addr` is never used.

## File contract

| File | Read by | Written by (here) | Format |
|------|---------|-------------------|--------|
| `/mnt/UDISK/creality/userdata/box/remain_material_data.json` | `RemainMaterial.init` (`'r'`, default encoding) | `init` (defaults), `save` (`'w'`, `json.dump`, ASCII) | `{..., "remain_material": {"color": c, "type": t}}` |
| `/mnt/UDISK/creality/userdata/box/material_database.json` | the three getters, `check_rfid_valid` | never | `{"result": {"list": [{"base": {"id", "meterialType", "maxTemp"}, "kvParam": {"nozzle_temperature", "filament_max_volumetric_speed"}}]}}`, the format of the shipped `/etc/sysConfig/defData/material/*_material_database.json` |
| `/mnt/UDISK/creality/userdata/config/system_config.json` | `beep` | never | `{"user_info": {"sound_sw": n}}` |

- `master-server` moves `remain_material_data.json` through `/tmp`
  (`mv %s /tmp/remain_material_data.temp`, `mv /tmp/remain_material_data.temp %s`; string hits).
  `save` truncates and rewrites in place with no lock. The interleaving was not checked on a printer.
- **Who creates `/mnt/UDISK/creality/userdata/box/`** is not established statically. No init
  script or `/etc` file names `userdata/box`; neither klippy blob holds `makedirs` or `mkdir`
  (`box_wrapper`, this one). `app-server` and `display-server` both hold the strings
  `creality/userdata/box` and `mkdir -p %s` (a lead: string proximity does not bind the format to
  that path). Needs live confirmation.
- Every getter call parses the whole database (about 400 KB for the shipped default); the flush
  does up to 10 parses (four temperatures, one speed, up to four in `is_different_type_material`,
  one in `save`'s velocity refresh).

## Concurrency

- Reactor greenlets: the G-code commands, `find_objs` and `enable_get_filament` (events), and
  `send_data` through `register_callback` from the button. `send_data` blocks its greenlet in the
  gate's 1 s pauses and in `serial_485`'s completion wait (up to about 2.5 s on misses).
  `quickly_wait_heating` pauses 0.5 s per poll with no bound.
- One OS thread per `send_data`: `beep`, which only reads `system_config.json`, runs
  `/usr/bin/beep.sh` and sleeps; it touches no reactor or printer API. Two presses start two
  threads and queue two requests under the same pending key.

## Motion, heater and fan table (nothing checked on a printer)

| Method | Line | Command or call | Parameters from | Runs when |
|--------|------|-----------------|-----------------|-----------|
| `cmd_set_cool_temp` | 221 | `M104 S140` | constant | `paused` |
| `cmd_set_cool_temp` | 225 | `M104 S0` | constant | not `paused`, not `printing` |
| `quickly_wait_heating` | 342 | `M104 S%d` | `set_temp` truncated | always |
| `quickly_wait_heating` | 351-353 | `G91`, `G0 E0.01 F60`, `G90` (extruder 0.01 mm) | constant | window held and `can_extrude`; not on shutdown |
| `cmd_filament_rack_set_temp` | 358-359 | `quickly_wait_heating(temp)`, `M400` | max of the two material temps | always |
| `blow` | 381-384 | `SET_PIN PIN=fan0 VALUE=255`, `G4 P3000`, `M400`, `SET_PIN PIN=fan0 VALUE=%.2f` | fan0 value at entry | per flush segment |
| `cmd_save_fan` | 390 | `SET_PIN PIN=fan0 VALUE=0.0` | constant | fan object present |
| `cmd_restore_fan` | 395 | `SET_PIN PIN=fan0 VALUE=%.2f` | saved value | fan object and value present |
| `cmd_filament_rack_flush` | 399 | `M106 P0 S50` | constant | always |
| `cmd_filament_rack_flush` | 439-446 | `box.box_action.check_flush_temp_and_extrude(length[i], index, temp, t, [speed], max_temp_flush=True)` (*inference* from the name: heats and extrudes) | `cal_flush_list(flush_len)`, temps, speed | per segment |
| `cmd_filament_rack_flush` | 452, 454 | `box.box_action.nozzle_clean(circle=False)` / `nozzle_clean()` (*inference*: an axis wipe) | constant | per segment |

`send_data`'s RS485 query (func `0x02` at `0x11`, an RFID read per its log strings) commands no
motion here; that the rack device actuates nothing on it was not checked on a printer.

## Cross-module contract

What other blobs read from this module (D, verified site by site in the raw consumer files: the
error line after each `remain_material` read and what is read from the result):

| Consumer | py | Access |
|----------|----|--------|
| `BoxAction.__init__` | 1231 | `self.remain_material = None` (its own attribute) |
| `BoxAction.find_objs` | 1293 | `self.remain_material = <filament_rack>.remain_material` |
| `BoxAction.move_to_cut`, `get_flush_temp`, `get_flush_max_temp`, `set_temp`, `cut_material` | 2539, 2887, 2894, 3217, 3223 | `.remain_material.type` |
| `BoxAction.box_extrude_material` | 3702, 3734 | `.remain_material.type` |
| `MultiColorMeterialBoxWrapper.is_different_type_material` | 4410, 4417 | `.remain_material.type` |
| `MultiColorMeterialBoxWrapper.get_flush_len` | 4425, 4456 | `.remain_material.color` |
| `MultiColorMeterialBoxWrapper.material_change_flush` | 4514 | `.remain_material.save(...)` |
| `MultiColorMeterialBoxWrapper.flush_material` | 4523, 4524 | `if <box_action>.remain_material:` (truthiness), then `.type` |
| `MultiColorMeterialBoxWrapper.box_end` | 5117 | `.remain_material.type` |
| `Motor_Control.extruder_motor_err_state_query` | 1295 | `lookup_object('filament_rack').remain_material.type` |
| `Motor_Control._button_handler_e` | 1359 | `.remain_material.type` |
| `Motor_Control.cmd_MOTOR_EXTRUDER_RETRY_PROCESS` | 1642 | binds `.remain_material`, then reads `.type` twice |

- So `RemainMaterial` must keep `type`, `color`, `save(color, type)` and `velocity`, define no
  `__bool__`/`__len__` (box tests its truthiness), and `FilamentRackWrapper.remain_material` must
  be that object. The arguments box passes to `save` are box's decode.
- G-code callers: `F008_CR0CN240319C13/gcode_macro.cfg:80-95`, `:110`, `:130` (save fan, pre-flush,
  set temp, flush, restore fan, `SET_COOL_TEMP`); `:914` reads `remain_material_velocity * 0.8`.
- Status: `remain_material_velocity` is `None` only until `find_objs` runs at `klippy:ready`, and
  `get_velocity` returns `360` or a database speed afterwards; no path after ready sets it to `None`
  (`save` and `find_objs` both refresh it, and the speed getter never returns `None`). So the
  `:914` template does not hit `None * 0.8` once klippy is ready.
- Events: handles `auto_addr:start` (with `[motor_control] switch: 1`) and `klippy:ready`; sends
  none.

## What the surface left open, answered

- `remain_material_data.json`, `system_config.json`, `material_database.json`: file contract above;
  `master-server`'s `mv` interleaving and the directory's creator were not checked on a printer.
- Who reads `remain_material`: cross-module contract above (box 13 methods, mcw 3).
- `send_data`'s RS485 frames: above; the address is the literal `0x11`, not `addr`.
- Motion: the table above. The pre-flush moves nothing (S `cmd_filament_rack_pre_flush/*`).

Corrections to `surface.md`:

- The missing-file `ERROR` comes from `init`'s defaults write failing on the missing directory (D
  `RemainMaterial_init@000234b0` py 19, 31, 34; S `RemainMaterial.init/dir_missing`,
  `/file_missing`), not from a read.
- The `send_data.genexpr` entry-map rows are the generator constructors; the bodies are `0xd638`
  (py 170) and `0xd480` (py 163).
- `send_data` does not use `addr` (D `n_addr` only in `__init__` and `_module`; S
  `send_data/reply_valid` sends `0x11` with `addr` 17, `__init__/addr_18` stores 18).

The surface's G-code list ("inference") is superseded by the motion table; it lacked `M104 S%d`, `G91`,
`G90`, the `SET_PIN` lines and the `SET_GCODE_VARIABLE` of `cmd_set_cool_temp`.

## Branch coverage

Every branch in the D listings above is driven by at least one scenario in
`tests/klipper/filament_rack_wrapper_scenarios.py`, together with the `None`, empty, missing, corrupt and
raising edges of each input: config values and sections (`__init__/*`), every lookup (`find_objs/*`),
each state file's absence, directory, corrupt and wrong-shape cases (`RemainMaterial.*`,
`get_material_*`, `check_rfid_valid/*`, `beep/*`), the gate and reply shapes of `send_data/*`, the
heater window and shutdown (`quickly_wait_heating/*`), and every flush branch (20 in D) in
`cmd_filament_rack_flush/*`.

Not driven, and not needed: failures of attribute lookups on objects stock always has, allocation
failures in C-API calls, and a context manager whose `__exit__` returns true (only real files are
used).

## Gates

`klipper/modules/filament_rack_wrapper.py`, both forms: the source run directly (`py`) and built with
`klipper/toolchain/cython_build.sh klipper/modules/filament_rack_wrapper.py` (`compiled`).

```bash
tests/klipper/filament_rack_wrapper_gates.sh py --perf
tests/klipper/filament_rack_wrapper_gates.sh compiled --perf
```

| Gate | py | compiled |
|------|----|----------|
| surface (`surface.txt`) | identical but the `__builtins__` line (`klipper/deviations.md` 4) | identical |
| init (`init.txt`, `init.not_pin-set.txt`, `init.motor_control.switch-1.txt`) | identical | identical |
| differential (`drive.txt`, 392 scenarios) | 392/392; 6 differ only in the interpreter's wording of an error (`klipper/deviations.md` 1), allowed by name in the script | 392/392, no allowance |
| box consumers (`box.drive.txt`, 12 scenarios) | 12/12 | 12/12 |
| boot drop-in, `tests/emulator/gcode/empty.gcode` | pass with `--mask-caller`: 0 caller-only lines (`klipper/deviations.md` 3) | identical, no masking |
| boot drop-in, `tests/klipper/filament_rack_wrapper_boot.gcode` | pass with `--mask-caller`: 0 caller-only lines | identical, no masking |

- The six allowed scenarios: `check_rfid_valid/rfid_None`, `send_data/reply_int` and the three
  getters' `type_int` (Cython `'...' object is unsliceable`, CPython `is not subscriptable`), and
  `get_status/no_eventtime` (Cython `takes exactly 2 positional arguments (1 given)`, CPython
  `missing 1 required positional argument`). Same location, same exception type.
- `tests/emulator/launch.py` gives the module's own log calls stock's callers: `not_pin: !PA5`, the
  missing-directory `ERROR`, `failed to obtain consumable type`, and with the boot gcode
  `vender get failed` and `vender: -1, color_value: 0FF0000, material_type: 101001`.
- `filament_rack_wrapper_boot.gcode` runs the rack commands a batch boot can finish: fan0 to 128,
  `FILAMENT_RACK_SAVE_FAN`, `_PRE_FLUSH`, `_RESTORE_FAN`, `SET_COOL_TEMP` (standby, `M104 S0`) and
  `FILAMENT_RACK_MODIFY`. The nozzle MCU stream shows fan0 going 128, off, 128; the disconnect
  status carries the modified data (`remain_material_velocity` `360` already at ready). Two stock
  boots with it are identical. `FILAMENT_RACK` (its gate waits for `auto_addr:start`, never sent
  in batch mode), `_SET_TEMP` (heating wait) and `_FLUSH` (box motion) would block, and are
  covered by the differential only.

### Mixed and all-ours boots

With the boot gcode against a boot of stock, all equal (`diff.py`):

```bash
S=~/.cache/k2-open/rack/s5; G=tests/klipper/filament_rack_wrapper_boot.gcode; mkdir -p $S/kcache/cython; cp -r ~/.cache/k2-open/cython/src $S/kcache/cython  # as ./build.sh fetched it
klipper/chelper/build.sh $S/chelper    # all three closed objects Rust
K2_CACHE=$S/kcache klipper/toolchain/cython_build.sh klipper/modules/serial_485_wrapper.py
tests/emulator/run.sh <stock> $G
tests/emulator/run.sh <mixed_py> $G klipper/modules/filament_rack_wrapper.py klipper/modules/serial_485_wrapper.py
tests/emulator/run.sh <allours_py> $G klipper/modules/filament_rack_wrapper.py klipper/modules/serial_485_wrapper.py \
  $S/chelper/c_helper.so
tests/emulator/run.sh <allours_c> $G ~/.cache/k2-open/cython/filament_rack_wrapper.cpython-39.so \
  $S/kcache/cython/serial_485_wrapper.cpython-39.so $S/chelper/c_helper.so
```

- Our rack and our `serial_485_wrapper`, both `.py`: pass with `--mask-caller`, 0 caller-only lines
  and none moved to the background set: `tests/emulator/launch.py` gives the lines of both modules
  stock's callers.
- The same with Rust `c_helper.so`: the same result.
- All compiled with Rust `c_helper.so`, the deployed shape: identical to stock, no masking.

### Box consumers

`tests/klipper/filament_rack_wrapper_box_scenarios.py` runs stock `box_wrapper` code against the rack under
test, at the census sites above. The box objects are partial: `object.__new__` plus the attributes
`box_action()` and `wrapper()` set (`printer`, `reactor`, `boxcfg`, `gcode`, `toolhead`,
`box_save`, `box_state`, `parse`, and as recording stubs box's own `get_material_target_temp`,
`get_material_target_max_temp`, `get_material_type`, `get_material_max_extrusion_speed`,
`quickly_wait_heating`, `go_to_extrude_pos`, `move_to_safe_pos`; on the wrapper `box_action`,
`box_state`, `gcode`), plus a scenario's own `attrs`, never box's `__init__`. So the record covers
the access shapes, not box's construction. Each scenario binds `remain_material` through stock
`BoxAction.find_objs` (1293); `find_objs/binds` returns `True` for `box.remain_material is
rack.remain_material`.

| Site | Scenario | Shows |
|------|----------|-------|
| 1293 | `BoxAction.find_objs/binds` | the binding is the rack's object |
| 2539, 2887, 2894, 3217, 3223 | `BoxAction.move_to_cut`, `get_flush_temp`, `get_flush_max_temp`, `set_temp`, `cut_material` | `type='101001'` read from it and passed on |
| 4410, 4417 | `MultiColorMeterialBoxWrapper.is_different_type_material/reads_type` | both `type` reads |
| 4425, 4456 | `MultiColorMeterialBoxWrapper.get_flush_len/color_None`, `/color_set` | `color` `None` takes box's early return; `'0FF0000'` is converted (`cv: [255, 0, 0]`) |
| 4514 | `MultiColorMeterialBoxWrapper.material_change_flush/calls_save` | `RemainMaterial.save(color='000FF00', type='106002')`, by keyword, and the file it writes |
| 4523, 4524 | `MultiColorMeterialBoxWrapper.flush_material/truthy` | the truth test passes, then `type` |
| 5117 | `MultiColorMeterialBoxWrapper.box_end/reads_type` | `type` |

Not driven: `BoxAction.box_extrude_material` (3702, 3734). It reaches its first read only after an
RS485 exchange with the box (`cmd_send_data_with_response(b'\x01\x05\xff\x04\x00\x01', 2)`) and
the parse of its reply, which a stub fixture cannot answer cheaply; its access shape, `.type`, is
the one nine driven reads show. `BoxAction.__init__` (1231) sets box's own attribute to `None` and
touches no rack object. The three `motor_control_wrapper` sites (`.type`) are not driven here.

### CPU

Ten interleaved stock/ours drive runs, median per scenario (qemu-user on the x86 host, so only
the ratio counts; the T113 is a live item):

| Scenarios | py | compiled |
|-----------|----|----------|
| all 392 | 0.95 (median 0.96, max 1.28) | 1.05 (median 1.02, max 2.41) |
| `get_status` (6) | 0.87 | 1.10 |
| material getters (115) | 0.94 | 1.10 |

`get_status` runs on every status query and deep-copies a three-key dict; the getters re-read the
material database per call, in both stock and ours. The rack has no high-rate path: commands run
per load or unload, the RFID query per button press. The gate prints aggregates only, so the one
compiled scenario at 2.41 is not named. Python meets the rack's budget.

## Callee table

`tools/decompile/cython_method_diff.py` names the helpers Ghidra leaves unnamed (`FUN_<address>`)
from `CALLEES[RACK]`: one row per helper, with its name, stock's address and ours. The rows hold
for the static gate's decompiles only: stock's `.so` ("Stock build"), and ours as the
`arm-none-eabi-strip --strip-all` copy of our build (sha256
`65814876`, stripped `3725e80b`), both decompiled by the pinned Ghidra 12.1.2. The table carries
each side's layout, a digest of the decompile's function addresses (`40cb90e153c4b04c` stock,
`739075c0d0cd81cd` ours). On any other decompile the tool stops with exit 2 and prints both
layouts. On these decompiles it reads "29 methods, 12 same, 89 differences, 89 documented, 0
pending, 0 findings".

An error tail's py tag is CythonDecompile.java's, written only where Ghidra prints the C line in
hex. A C line printed in decimal (in these decompiles: 4000, 5999, 7000) has none, so a rebuild
that moves C lines can add or drop error-tag findings with the code the same.

Building the table again, after a rebuild or a decompiler change:
- Ours: each unnamed callee by its symbol in the unstripped build (`readelf -sW`), without the
  `.isra`, `.constprop` and `.part` suffixes.
- Stock: each by its best mnemonic-sequence match among our symbols (`arm-none-eabi-objdump -d`,
  a difflib ratio over a window of the candidate's length). The match is checked against the pair
  the tool's alignment gives without a table.
  - Where the two disagree or the ratio ties, the row is settled by content (PLT calls, strings,
    GOT slots) or by call site.
- A name is CythonDecompile.java's rule name for that helper where it has one, else the symbol
  without its leading `__` and the module's mangling.
- Then enter the layouts the refusal prints.

The rows that the best match does not settle alone, or that replace a judged difference. They were
settled on the frozen build (`7a72d4a1`); the revision's build moved ours' addresses, carried over
by symbol as above, and the objdump addresses quoted here are the frozen build's.
- stock `0x5be4`, ours `0x57dc` `Pyx_Py3MetaclassPrepare`.
  - No match: the best is `CallOneArg`, 0.650.
  - Its PLT calls are `PyDict_New` and two `PyObject_SetItem`: the namespace with `__module__` and
    `__qualname__`.
  - On the frozen build, without the table, the alignment paired it with our `CalculateMetaclass`,
    which the revision drops. Stock's classes have no bases, so stock calls only Prepare.
- `0xaa14`, `0xa0b8` `pyx_pf_cmd_filament_rack_pre_flush`, by role: the body stock's wrapper calls
  ("The tools (proof of method)": "`cmd_filament_rack_pre_flush`'s body `FUN_0000aa14` is not in
  D").
  - Both load `_Py_NoneStruct` from the GOT (stock `0x3ffb0`, the frozen build's ours `0x40fac`),
    incref it and return it.
  - Stock first calls an XDECREF of NULL.
- `0x95e8`, `0x9160` and `0x9668`, `0x91e0`, the scope-struct `tp_new`s: the same code (the ratios
  tie at 0.871), paired by the site the alignment gives.
- `0xbf64` `GetItemInt_Fast`, stock only: Ghidra names our folded form `GetItemInt_Fast` at the same
  sites.
  - objdump stock `0xbf64`+`0x86cc` against the frozen build's ours `0xc0f0`+`0x854c`: the same
    instructions but for 4+1 swapped pairs (stock `0xbf88`, `0xbfa4`, `0xbfec`, `0xc008`; `0x86e4`).
- `0x904c`, `0x8bc4` `Pyx_PyLong_AbsNeg`: ratio 1.000, the same instructions but for targets. Ours
  calls it as `FUN_00008bc4`; the frozen build's decompile read `func_0x00008fa0`.
- `0x258a4`, `0x254bc` `PyInt_SubtractObjC` and `0x25acc`, `0x256e4` `PyInt_AddObjC`.
  - The ratios are 0.934 and 0.924, against 0.862 and 0.890 for the other helper.
  - The PLT call settles them: `PyNumber_Subtract` against `PyNumber_Add`.
- The frozen build's two ours-only rows are gone: `0x5294` `Pyx_CalculateMetaclass` (the `(object)`
  bases) and `0xbce0` `Pyx_PyInt_RemainderObjC` (`beep`'s `% 2`). The revision drops both helpers,
  and neither is in its build.

In the other 23 rows the best match and the aligned pair agree.

## `py_line` map

Reported stock statement lines (from `AddTraceback`, all functions of each method; the `def`
line from V) and the line of `klipper/modules/filament_rack_wrapper.py` holding the same statement:

| Method | `def` stock -> ours | Statement lines, stock -> ours |
|--------|------|------|
| module | - | 1->8, 2->9, 3->10, 4->11, 5->12, 6->13, 8->15, 64->67 |
| `RemainMaterial.__init__` | 9 -> 16 | 10->17, 11->19, 12->20, 13->21, 14->22, 15->23 |
| `init` | 17 -> 24 | 18->25, 19->26, 21->28, 22->29, 23->30, 24->31, 25->32, 26->33, 27->34, 29->36, 31->38, 32->39, 33->40, 34->41 |
| `save` | 36 -> 42 | 37->43, 38->44, 39->45, 41->47, 42->48, 43->49, 44->50, 45->51, 46->52, 48->54, 49->55, 50->56, 51->57, 52->58 |
| `get_velocity` | 54 -> 59 | 55->60 |
| `get_status` | 57 -> 62 | 59->63, 60->64, 61->65 |
| `FilamentRackWrapper.__init__` | 65 -> 68 | 66->69, 67->70, 68->71, 69->72, 70->73, 71->74, 72->76, 73->77, 74->80, 75->82, 76->84, 77->85, 78->87, 79->88, 80->90, 81->92, 82->93, 83->94, 84->95, 85->96, 86->97, 87->98, 88->99, 89->100, 90->102, 92->105, 93->107, 94->108, 95->109, 96->111, 97->112, 98->114, 99->116, 100->118, 101->120, 102->121, 103->122, 104->123, 105->124, 107->126, 108->127, 109->127, 113->129 |
| `find_objs` | 115 -> 130 | 116->131, 117->132, 118->133, 119->134, 120->135, 121->136 |
| `_button_handler` | 123 -> 137 | 124->138, 125->139, 126->140 |
| `enable_get_filament` | 128 -> 141 | 129->142 |
| `check_rfid_valid` | 131 -> 143 | 132->144, 134->146, 135->147, 136->148, 137->149, 138->150, 139->151, 140->153, 141->155, 143->158, 144->159 |
| `send_data` (genexprs at 163, 170) | 147 -> 161 | 147->161, 148->162, 149->163, 152->165, 153->166, 154->167, 155->168, 156->169, 162->175, 163->176, 164->177, 165->178, 167->180, 170->182, 171->183, 172->184, 173->185, 174->186, 175->187, 177->189 |
| `beep` | 179 -> 190 | 183->193, 184->194, 185->195, 186->196, 188->198, 189->199, 194->202, 195->203, 198->206, 199->207, 200->211, 201->212, 202->213, 203->214, 205->216, 208->219, 209->220, 210->222, 211->223, 212->224 |
| `cmd_filament_rack` | 214 -> 225 | 215->226 |
| `cmd_set_cool_temp` | 217 -> 227 | 218->228, 219->229, 220->231, 221->235, 222->236, 223->237, 225->239 |
| `get_status` | 227 -> 240 | 228->241, 229->242 |
| `get_material_target_temp` | 232 -> 244 | 234->245, 235->247, 236->248, 237->249, 238->250, 242->253, 243->254, 244->255, 245->256, 246->257, 247->258, 248->260, 249->262, 250->264, 251->266, 253->269, 254->270, 257->272, 258->273, 260->274 |
| `get_material_target_speed` | 263 -> 276 | 265->277, 266->279, 267->280, 268->281, 269->282, 273->285, 274->286, 275->287, 276->288, 277->289, 278->290, 279->292, 280->295, 281->298, 282->301, 284->303, 285->304, 288->306, 289->307, 291->308, 292->309 |
| `get_material_type` | 294 -> 310 | 296->311, 297->313, 298->314, 300->316, 304->319, 305->320, 306->321, 307->322, 308->323, 309->324, 310->326, 311->328, 312->330, 315->334, 316->335, 319->337, 322->339 |
| `is_different_type_material` | 325 -> 341 | 328->342, 329->344, 332->347, 335->350, 336->352, 337->353 |
| `quickly_wait_heating` | 341 -> 356 | 342->357, 343->358, 345->360, 347->362, 348->363, 350->366, 351->367, 352->368, 353->369 |
| `cmd_filament_rack_set_temp` | 355 -> 370 | 356->374 and 375 (two statements, see the method), 357->377, 358->378, 359->379 |
| `cmd_filament_rack_pre_flush` | 361 -> 380 | 361->380 (pw only) |
| `blow` | 379 -> 382 | 380->383, 381->385, 382->386, 383->387, 384->388 |
| `cmd_save_fan` | 386 -> 390 | 387->391, 388->392, 389->393, 390->395 |
| `cmd_restore_fan` | 392 -> 396 | 393->397, 394->398, 395->399, 396->401 |
| `cmd_filament_rack_flush` | 398 -> 402 | 399->403, 401->404, 402->406, 403->408, 404->410, 405->412, 406->413, 408->414, 411->416, 412->418, 414->419, 416->420, 417->423, 421->425, 422->427, 423->428, 424->430, 425->431, 426->432, 427->433, 428->434, 429->438, 430->441, 431->442, 432->443, 433->445, 434->446, 435->447, 436->448, 437->449, 438->450, 439->451, 441->455, 443->459, 444->460, 446->464, 448->468, 450->470, 451->471, 452->472, 454->474, 455->475 |
| `cmd_filament_rack_modify` | 457 -> 478 | 462->483, 463->484, 464->485, 465->486, 466->487, 469->490, 472->493, 475->496, 477->498, 478->500, 479->501, 480->502 |

## Confidence summary

| Entry | Grade | Basis |
|-------|-------|-------|
| module level, `RemainMaterial.*` | high | D + S + `init.txt` |
| `__init__`, `find_objs`, `enable_get_filament`, `_button_handler` | high | D + S + `init*.txt` |
| three material getters, `check_rfid_valid`, `is_different_type_material`, `get_status` | high | D + S, every branch and file shape driven |
| `send_data` + genexprs | high | D + S; wire frame composed from two docs and the CRC probe |
| `beep` | high | D + S (`subprocess`, `time` stubbed) |
| `cmd_*` commands, `quickly_wait_heating`, `blow` | high | D + S; physical effect not checked on a printer |
| `cmd_filament_rack_flush` | high | D + S; box collaborators stubbed, their behaviour is box's decode |
| `cmd_filament_rack_pre_flush` | high | S (no call, `None`); body not in D |

## Needs live confirmation

1. Every row of the motion, heater and fan table: the commands run, their effect on the printer,
   and the box collaborators `check_flush_temp_and_extrude`, `nozzle_clean`, `get_flush_len`,
   `cal_flush_list` (box's decode).
2. The rack device's answer to func `0x02` at `0x11`: the 40-byte RFID layout and that it actuates
   nothing.
3. Who creates `/mnt/UDISK/creality/userdata/box/` and when; so whether `RemainMaterial.init` logs
   `ERROR` on a real first boot.
4. `master-server`'s `mv` of `remain_material_data.json` against `save`'s in-place rewrite.
5. The printer's locale for `open(..., 'r')` without an encoding (the harness decodes UTF-8,
   S `RemainMaterial.init/non_ascii`), and real `material_database.json` and `system_config.json`
   contents.
6. `/usr/bin/beep.sh` and its output.
7. What `motor_control_wrapper` passes with `auto_addr:start` (`enable_get_filament` takes none):
   its decode.
