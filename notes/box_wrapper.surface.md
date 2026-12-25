# box_wrapper: surface

You need this page when you write a replacement for `box_wrapper`: its classes, methods, options and commands, as the
compiled file shows them. What the module does is on [CFS](../docs/cfs/README.md).

Stock `1.1.7.0`, `extras/box_wrapper.cpython-39.so`. Claims marked *inference* are not established and must not be cited as stock behaviour.

## Artifacts

| File | Holds |
|------|-------|
| `box_wrapper.surface.txt` | classes (with the nested `BoxProtol` enums), bases, signatures, module constants, imports (`tests/harness/surface.py`) |
| `box_wrapper.init.txt` | every class with an `__init__`, driven or reported `not driven`, with the required overrides only: calls in order, attributes, `get_status` (`tests/harness/init_probe.py`) |
| `box_wrapper.init.has_extrude_pos-1.txt` | same, `has_extrude_pos: 1` |
| `box_wrapper.init.switch_pin-set.txt` | same, `switch_pin: !nozzle_mcu:PB9` (the value has `!` and `:`, so the file is named by the branch, set vs unset) |
| this file | commands, gate tree, file-backed state, FFI, contract, the `VarnodeContext` check, entry map, open items |

## Commands

Run from the repo root, bash:

```bash
GCC='GCC compiler not found. Skipping compilation.'
M=box_wrapper; D=tests/recorded
REQ=(bus=serial485 '[stepper_x]position_min=-10' '[stepper_x]position_max=352.5'
     '[stepper_y]position_min=-6.2' '[stepper_y]position_max=400' '[extruder]max_temp=390'
     '[printer]max_velocity=800')
tests/harness/run.sh tests/harness/surface.py $M | grep -vxF "$GCC" > $D/$M.surface.txt
tests/harness/run.sh tests/harness/init_probe.py $M box "${REQ[@]}" | grep -vxF "$GCC" > $D/$M.init.txt
tests/harness/run.sh tests/harness/init_probe.py $M box "${REQ[@]}" has_extrude_pos=1 | grep -vxF "$GCC" > $D/$M.init.has_extrude_pos-1.txt
tests/harness/run.sh tests/harness/init_probe.py $M box "${REQ[@]}" 'switch_pin=!nozzle_mcu:PB9' | grep -vxF "$GCC" > $D/$M.init.switch_pin-set.txt

OUT=~/k2-notes/surface; B=~/k2-firmware/1.1.7.0/rootfs/usr/share/klipper/klippy/extras/$M.cpython-39.so; mkdir -p $OUT/ghidra
python3 tools/decompile/cython_tables.py $B > $OUT/box.tables
/opt/ghidra/support/analyzeHeadless $OUT/ghidra box -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonRefs.java $OUT/box.tables $OUT/box.refs -deleteProject
```

- Stderr was empty for every capture, and two consecutive runs of each were
  byte-identical.
- Every override is required: without it stock stops with `key335 ...
  must be specified`, or, for `bus`, with the stock `TypeError` below. Values
  come from `config/F008_CR0CN240319C13/`, the directory
  `/etc/init.d/klipper:108-110` selects (unconfirmed until live). A used
  unit's saved config has the same values on the same lines:

  | override | stock board file | read by |
  |----------|------------------|---------|
  | `bus=serial485` | `box.cfg:11` | `BoxCfg`: `config.get('bus', None)` |
  | `[stepper_x]position_min=-10`, `position_max=352.5` | `printer.cfg:67`, `:68` | `BoxCfg` via `getsection('stepper_x')` |
  | `[stepper_y]position_min=-6.2`, `position_max=400` | `printer.cfg:80`, `:81` | `BoxCfg` via `getsection('stepper_y')` |
  | `[extruder]max_temp=390` | `printer.cfg:151` | `BoxCfg` via `getsection('extruder')` |
  | `[printer]max_velocity=800` | `printer.cfg:375` | `BoxCfg` via `getsection('printer')` |

  The stepper, extruder and printer values become the `minval`/`maxval` of
  later `BoxCfg` reads (`init.txt`, e.g. `getfloat('cut_pos_x', default=-6.5,
  minval=-10.0, maxval=352.5)`).
- The rest of the board's `[box]` (`box.cfg:10-42`) is not passed. Of it, only
  `has_extrude_pos` and `switch_pin` are gates; the others are values (see
  the gate tree).
- Ghidra (`box.ghidra.log`) logs `ERROR VarnodeContext: out of address spaces
  at @001e7294` twice; see its own section.

## `__init__` (evidence: `init.txt`)

The probe drives every class with an `__init__`. Standalone results:

- `ParseData()`: no calls, no attributes.
- `BoxCfg(config)`: the config reads (gate tree), 47 attributes.
- `BoxState()`: tries `/mnt/UDISK/creality/userdata/box/tn_data.json` (next
  section), 19 attributes.
- `BoxSave(config)`: `config.get_printer()`, `lookup_object('gcode')`, 24
  attributes.
- `not driven`: `error` (needs `msg, gcode, stats, box_save`), `CutSensor`
  (`switch_pin`), `DryRunInfo` (`num`), `BoxAction` (`box_state`). All but
  `error` are built inside `MultiColorMeterialBoxWrapper.__init__` and appear
  in its nested trace.

`MultiColorMeterialBoxWrapper(config)`, in call order:

1. `config.get_printer()`, `printer.get_reactor()`, `lookup_object('gcode')`,
   `lookup_object('webhooks')`.
2. `ParseData()`, `BoxState()`.
3. `BoxAction(config, box_state)`, which builds, in order:
   - `BoxSave(config)`, `ParseData()`, `BoxCfg(config)`;
   - `config.get('switch_pin', None)` -> `CutSensor(config, switch_pin)`. That
     does `load_object(config, 'buttons')`, then either
     `register_buttons([switch_pin], CutSensor._button_handler)` or
     `gcode.respond_info("[box] do not define 'switch_pin' for cutting")`;
   - `DryRunInfo('1')` .. `DryRunInfo('4')`;
   - the event handlers `klippy:shutdown` -> `BoxAction._handle_shutdown`,
     `klippy:ready` -> `BoxAction._handle_ready`, `box:extrude_process_stage7`
     -> `BoxAction.extrude_process_stage7`.
4. Webhooks: `filament_conflict_check` -> `filament_conflict_check`,
   `filament_state_get` -> `box_filament_state_get`.
5. `register_command` for `BOX_CUT_STATE`, `BOX_SEND_DATA`,
   `BOX_COMMUNICATION_TEST`, `BOX_MODIFY_TN`, `BOX_MODIFY_TN_DATA`,
   `BOX_MODIFY_TN_INNER_DATA`.
6. `register_event_handler('klippy:ready', self.find_objs)`.
7. `T1A`..`T4D` (16) -> `generate_Tnn_func.<locals>.function`; `T0`..`T15`
   (16) -> `generate_Tn_func.<locals>.function`. Each closure is also kept as an
   attribute `cmd_<name>`.
8. 58 more `BOX_*` commands, from `BOX_CREATE_CONNECT` to
   `BOX_GET_FLUSH_VELOCITY_TEST` (order and handlers in `init.txt`).
   `switch_pin` adds `BOX_CUT_HALL_ZERO` -> `cmd_hall_zero` and
   `BOX_CUT_HALL_TEST` -> `cmd_hall_test` (`init.switch_pin-set.txt`).
9. Event handlers: `box:handle_motor_extruder_error` -> `BoxState.e_err_set`,
   `box:clear_box_color_count` -> `BoxState.clear_color_count`,
   `box:command_error` -> `functools.partial(BoxError.handle_event, <wrapper>)`.
10. 9 `CR_BOX_*` commands, then the 6 dry commands `BOX_SET_DRY_MODE` ..
    `BOX_CONTINUE_DRY`. `BOX_AUTO_SET_DRY_MODE` -> `cmd_BOX_SET_AUTO_DRY_MODE`
    and `BOX_CONTINUE_DRY` -> `cmd_CONTINUE_PAUSE_DRY`: the names differ.

Totals: 111 `register_command` calls (113 with `switch_pin`), 2 webhooks and 7
event handlers. None of the commands gets a `desc`.

Webhooks: 2. Notes on an older firmware name 4; for `1.1.7.0` that is wrong. All
three captures register exactly the 2 above. Statically, only
`MultiColorMeterialBoxWrapper.__init__` references `register_endpoint`, and the
only endpoint-name strings in the blob are those two (Ghidra refs, `strings`).

Notable attributes (full set in `init.txt`):

- `box_state`, `box_action` (with `box_save`, `boxcfg`, `cut`, `box_state`,
  `dry_running_info`) and `load_ai = None`.
- `BoxAction` holds 60 closures, `auto_get_rfid_addr<1-4>_num<1-15>`
  (`generate_auto_get_rfid_func.<locals>.function`), and `scv`/`tcv`, each a
  `<cdata 'rgb_t *' owning 3 bytes>`.
- `MultiColorMeterialBoxWrapper.error` is a class attribute aliasing `BoxError`
  (surface).

## File-backed state

`BoxState.__init__` reads `/mnt/UDISK/creality/userdata/box/tn_data.json`.
In the harness the file is missing, so it logs
`logging.ERROR: [Errno 2] No such file or directory: ...` and keeps the
compiled defaults. Those are the `Tn_data`, `tn_save_data` (`'-1'` everywhere)
and the identity maps in `init.txt`. Nothing is written at init: the nested
`BoxState` logs the same error.

Paths held as attributes, read or written elsewhere:
`material_database.json` and `box_heater.json` under
`/mnt/UDISK/creality/userdata/box/`, and
`/mnt/UDISK/creality/userdata/config/flushing_sign`.

A capture with a real `tn_data.json` needs that file from a live printer. Not
done; open item.

## Gate tree

Every read of the default capture was examined. The candidate gates were each
changed alone, then the two real gates together.

- `bus` (`get`, default `None`): `None` makes `BoxCfg` call stock's own
  `error('the bus of box is not configured, it is the name of serial_485,
  such as [serial_485 serial485] and bus: serial485')`. That dies with
  `TypeError: __init__() takes exactly 6 positional arguments (2 given)`, since
  `error.__init__(self, msg, gcode, reactor, stats, box_save)` needs six. The
  probe prints the trace up to the exception. Word for word stock traceback lines:
  `File "klippy/extras/box_wrapper.py", line 467, in
  extras.box_wrapper.BoxCfg.__init__`, `File "klippy/extras/box_wrapper.py",
  line 127, in extras.box_wrapper.error.__init__`.
  Command: the `init.txt` command without `bus=serial485`.
  (`notes/issues/box_wrapper.md`.)
- `has_extrude_pos` (`getint`, default `0`, `minval=0`, no `maxval`):
  - `1` (`init.has_extrude_pos-1.txt`): `logging.INFO: machine has extrude
    pos`, then 15 position reads with compiled defaults, after
    `max_tube_length`: `clean_left_pos_x/y`, `clean_right_pos_x/y`,
    `clean_velocity`, `extrude_pos_x/y`, `clean_pos_min_x/y`,
    `clean_pos_max_x/y`, `clean_pos_left_x`, `clean_pos_right_x`,
    `clean_pos_middle_y`, `safe_pos_y`, `safe_pos_x`, then 13 `logging.INFO`
    lines with values (eleven of these positions plus `cut_pos_x` and `cut_pos_y`).
    Notes on an older firmware say the same.
  - `0` (`init.txt`): none of these reads. The attributes stay `int 0`.
  - `2` (single run): only the value changes, as with `0`. *Inference*: the
    gate is `== 1`, not truthiness.
- `switch_pin` (`get`, default `None`): set (`init.switch_pin-set.txt`)
  replaces the `respond_info` with `register_buttons` and adds
  `BOX_CUT_HALL_ZERO` / `BOX_CUT_HALL_TEST`.
- Not gates in `__init__`, only their own value changes (single runs):
  `filament_sensor=filament_sensor`, `version=1`,
  `extrude_err_auto_retry_set=0`. They may gate later behaviour.
- `has_extrude_pos=1` together with `switch_pin` adds exactly the union of the
  two branches (62 + 4 added trace lines; checked by diff). No nested gate
  appeared inside either branch.
- Board values not passed: `box.cfg` comments out `cut_pos_x`, so the board
  runs the compiled `-6.5`. `stepper.py:367-373` copies that into
  `stepper_x.position_min` (contract below).

## `get_status` (evidence: `init.txt`, `-- get_status(1000.0)`)

`get_status(self, eventime)` (sic) right after `__init__`, no collaborator call:

| key | type | value |
|-----|------|-------|
| `filament` `auto_refill` `enable` `filament_useup` | `int` | `1` |
| `state` | `str` | `'None'` |
| `same_material` | `list` | `[]` |
| `map` | `dict` | identity map `T1A`..`T4D` |
| `T1`..`T4` | `dict` | 17 keys each (below) |

`T<n>` keys: `state filament temperature dry_and_humidity filament_detected
measuring_wheel version sn mode vender remain_len color_value material_type
uuid change_color_num type slot_rfid_scrap`. `BoxState.data_parts` lists the
same plus `material_bin_status` and `ac`. *Inference*:
`diff_cfs_and_cfs_pro_status` drops those two for a non-Pro box.

The same dict in all three captures; the gates do not touch it.

## FFI usage (input for layer 0)

| FFI name | C (`chelper/__init__.py:255-260`, `defs_filament_change`) | referenced in |
|----------|-------------------------------------------------|---------------|
| `get_flushing_volume` | `int (const rgb_t source, const rgb_t target)` | `BoxAction.get_flush_len` |
| `rgb_t` | `struct { uint8_t r, g, b; }` | `BoxAction.__init__`: `chelper.get_ffi()`, `ffi_main.new('rgb_t *')` -> `scv`, `tcv` (observed: 3 bytes each) |

## Cross-module contract

Module-level imports, from the runtime surface plus the string table:

- `addr_manager_table_mb` (a list of `extras.auto_addr_wrapper.AddrManager`)
  from `extras.auto_addr_wrapper`.
- `base_dir = '/mnt/UDISK'` from `extras.base_info`.
- `key_exists` from `util`.
- `Enum`, `IntEnum` from `enum`.
- `ModuleCommandError` from `gcode`; `partial` from `functools`.

*Inference*: `addr_manager_table_mb` is the same list object as in
`auto_addr_wrapper`, so the two modules share its state.

Objects it looks up (method slots intersected with the stock object names, as
in `motor_control_wrapper.surface.md`; *inference* except `__init__`):

| method | names |
|--------|-------|
| `MultiColorMeterialBoxWrapper.__init__` | `gcode`, `webhooks` (trace) |
| `MultiColorMeterialBoxWrapper.find_objs` (`klippy:ready`) | `gcode`, `load_ai` |
| `BoxAction.__init__` | `gcode` (trace); also `filament_switch_sensor gcode_move print_stats toolhead` strings |
| `BoxAction.find_objs` | `filament_rack`, `filament_switch_sensor ` + name, `gcode_move`, `print_stats`, `serial_485 ` + bus, `toolhead` |
| `BoxAction.box_extrude_material` | `extruder gcode print_stats toolhead virtual_sdcard` |
| `BoxAction.extrusion_all_materials` | `extruder gcode print_stats toolhead`, `gcode_macro PRINTER_PARAM` |
| `BoxAction.get_gcode_used_tnn` | `virtual_sdcard` |
| `BoxAction._get_nozzle_diameter` | `extruder` |
| `BoxSave.find_objs` | `output_pin fan0` |
| `CutSensor.__init__` | `buttons` (`load_object`, trace), `gcode` |
| `MultiColorMeterialBoxWrapper.get_flush_length_from_gcode` | `gcode`, `virtual_sdcard` |
| `BoxError.handle_event`, `MultiColorMeterialBoxWrapper.error_resume_process`, `error.__init__` | `gcode`, `pause_resume`, `print_stats` |

Events:

| event | direction | other side | evidence |
|-------|-----------|------------|----------|
| `box:extrude_process_stage7` | handled (`BoxAction.extrude_process_stage7`) | sent by `extras/filament_switch_sensor.py:121` when filament is detected | trace + source |
| `box:clear_box_color_count` | handled (`BoxState.clear_color_count`) | sent by `extras/print_stats.py:72` | trace + source |
| `box:handle_motor_extruder_error` | handled (`BoxState.e_err_set`) | sent by `motor_control_wrapper` (`check_protection_code`, `extruder_motor_err_state_query`) | trace + strings |
| `box:command_error` | handled (`partial(BoxError.handle_event, wrapper)`) | sent by `gcode.py:256-259`, `:325-328` when a command raises `ModuleCommandError`; the name is `f"{module}:command_error"`, built from the class name (`gcode.py:24-42`), so `box` comes from `BoxError` | trace + source |
| `box:ready` | sent from `MultiColorMeterialBoxWrapper.find_objs` | no handler anywhere in the stock tree or the other blobs | strings |
| `v_sd:update_cut_used` | sent from `CutSensor._button_handler` | `extras/virtual_sdcard.py:160` | strings + source |

Consumers:

| Consumer | Uses | Evidence |
|----------|------|----------|
| `extras/box.py` | `load_config` -> `MultiColorMeterialBoxWrapper(config)` | source |
| `stepper.py:332-333`, `:367-373`, `:374-377` | with `[box]` loaded, `stepper_x.position_min = box.box_action.boxcfg.cut_pos_x` | source |
| `extras/filament_switch_sensor.py:53` | reads `box.box_action.box_state.Tn_data["enable"]` | source |
| `extras/gcode_move.py:626-634` | opens `box.box_state.tn_save_data_path` and reads `enable` | source |
| `extras/virtual_sdcard.py:300-306` | same file via `box.box_state.tn_save_data_path` | source |
| `extras/virtual_sdcard.py:554-555` | writes `box.box_state.is_continue_print` | source |
| `extras/virtual_sdcard.py:1163-1164` | reads `box.box_state.need_update_power_loss_info` | source |
| `extras/virtual_sdcard.py:1296` | reads `box.box_action.box_state.Tn_data["enable"]` | source |
| `extras/homing.py:376` | calls `box.has_flushing_sign()` | source |
| `extras/load_ai.py:64`, `:287` | keeps `box.box_action`, calls `go_to_extrude_pos()` | source |
| `motor_control_wrapper` | `box.box_action` (30 methods), `get_status` reads `cut.cut_present` and `boxcfg.cut_pos_x` | its `surface.md` |
| board config `F008_CR0CN240319C13/` | runs 29 registered commands (`BOX_*`, `CR_BOX_*`) from `box.cfg`, `gcode_macro.cfg`, `sensorless.cfg`, `printer.cfg` and `factory_printer.cfg`, plus 10 of the 13 `BOX_*` macros it defines in `box.cfg:46-131`; no undefined name | source |
| `/usr/bin/display-server` (screen) | status keys `dry_and_humidity slot_rfid_scrap material_bin_status same_material`; gcode `BOX_MOVE_TO_SAFE_POS`, `BOX_CUT_MATERIAL`, `BOX_SET_FACTORY_MODE MODE=` | string hits |
| `/usr/bin/master-server` | webhooks `filament_conflict_check`, `filament_state_get`; status keys `auto_refill filament_useup same_material dry_and_humidity measuring_wheel slot_rfid_scrap change_color_num material_bin_status`; 22 `BOX_*` names, including macros (`BOX_LOAD_MATERIAL`, `BOX_QUIT_MATERIAL`, `BOX_INFO_REFRESH`) | string hits |
| `/usr/bin/app-server`, `/usr/bin/web-server` | status keys `material_bin_status auto_refill same_material dry_and_humidity` | string hits |

- The `stepper_x` lower limit, step by step (must-keep for the
  reimplementation; wall rule):
  1. `BoxCfg.__init__` reads `config.getfloat('cut_pos_x', default=-6.5,
     minval=<stepper_x.position_min>, maxval=<stepper_x.position_max>)` into
     `boxcfg.cut_pos_x` (`init.txt`).
  2. The stock board file leaves it commented: `#cut_pos_x: -6.5`
     (`F008_CR0CN240319C13/box.cfg:15`), so the compiled `-6.5` applies.
  3. The cutter calibration saves its result as `[box] cut_pos_x` in the
     `SAVE_CONFIG` block, `-7.40` on one measured unit.
  4. `stepper.py:374-377` `get_range` calls `set_stepper_x_position_min`
     whenever `lookup_object('box', None)` is truthy (also at `:332-333`).
     `set_stepper_x_position_min` (`stepper.py:367-373`) sets
     `self.position_min = box_action.boxcfg.cut_pos_x` for `stepper_x`, inside
     `try: ... except Exception as err: logging.exception(err)`.
  5. Result: the X travel minimum is `boxcfg.cut_pos_x` (`-7.40` on the
     measured unit), not `printer.cfg`'s `position_min: -10`
     (`printer.cfg:67`). Any failure on the way only logs and leaves the
     `printer.cfg` value in place.
- `BOX_SET_FACTORY_MODE` (sent by `display-server`) is defined nowhere in
  `1.1.7.0`: not registered by this module, no macro, no klippy string.
- Sweep: `command grep -rla` over the rootfs for the endpoints, the event
  names, the distinctive status keys, `BOX_*`/`CR_BOX_*` and `box_action`.
- Not consumers: `filament_auto_refill` (a settings key in `audio-server`,
  `burn-server`, `upgrade-server`, `wifi-server`), `auto_refill_*_page.png`
  (UI images in `lvgl_klipper.list`), and unrelated `BOX_FILTER`,
  `BOX_COMPAT`, `BOX_COMMAND`, `BOX_SCRIPT`.

## Cross-blob names

Same method as `motor_control_wrapper.surface.md`:

| pair | distinctive shared names |
|------|--------------------------|
| box x rack | `blow cal_flush_list check_flush_temp_and_extrude check_rfid_valid clear_e_err cmd_restore_fan cmd_save_fan color_value cur_temp current_material_type diff_material_type_min_flush_len fan0_last_value fan0_value filament_max_volumetric_speed filament_rack flush_len get_flush_len get_material_target_temp get_material_type ignore_ops is_different_type_material kvParam last_material_type material_database material_id material_list material_type maxTemp max_temp_flush max_temp_flush_times max_volumetric_speed meterialType meterial_type nozzle_clean nozzle_max_temp nozzle_temperature output_pin_fan0 quickly_wait_heating remain_material rfid send_data_string tcv vender` |
| box x mcw | `TIMEOUT_MAX Tn_action_flag Tn_extrude_velocity act_z box_save byte_string check_cut_pos_x_max check_cut_pos_x_min cut_present filament_rack get_material_max_extrusion_speed get_material_target_max_temp key_cut_pos_err motor_send_data parse_num_to_byte pre_cut_cal_pos_x pre_cut_pos_y remain_material restore_printer_accel retries_en save_printer_accel` |
| box x s485 | `ADDR_POS CMD_POS DATA_POS HEAD_POS LEN_POS STATE_POS TIMEOUT_MAX retries_en` |
| box x prtouch | `RUN` |
| box x mymovie | none |

The box x rack list is mostly a shared vocabulary of method names
(`blow`, `check_rfid_valid`, `get_material_target_temp`, ...), redefined in each
blob (both surfaces list them as own methods), plus the material-database JSON
keys. Which are accesses across the blobs does not show here.

## The `VarnodeContext` error at `0x1e7294`

- Containing function: `BoxAction.process_msg`'s impl, `0x1cf074`. Ghidra's
  function entries put `0x1e7294` between `0x1cf074` and the next entry,
  `0x213718`. r2 independently analyses `0x1cf074` as one function from
  `0x1cf074` to `0x213718` (2232 blocks).
- Attribution checked without Ghidra:
  - The PyMethodDef `process_msg` pw `0x213718` calls `0x1cf074`
    (`bl 0x1cf074` at `0x2138e8`, r2).
  - The traceback string `extras.box_wrapper.BoxAction.process_msg` (`0x2240eb`)
    is computed PC-relatively (`ldr` literal, then `add rX, pc, rX`, decoded
    from the raw words) at `0x1cf268`, `0x1e1fbc` and `0x1e88bc` inside
    `0x1cf074..0x213718`, and at `0x213818` in the pw.
- The instruction is `bl 0x302d8`, a `Py_DECREF` helper (`ldr`/`sub`/`str`,
  `bxne lr`, else `b _Py_Dealloc`). Ghidra still lists `0x302d8` in the
  function's `calls=`. The next slot-like load (`[sp, 0x68]` base, the GOT
  `0x234cf0`, plus `0x2b0`) is GOT entry `0x234fa0`, `R_ARM_GLOB_DAT
  PyFunction_Type`: a CPython import, not a module slot.
- Limitation: whether Ghidra's 145 slot names for this function are complete
  is not proven another way. Cython reaches module slots through the GOT and a
  per-function base, and a linear-sweep decoder of that pattern did not
  reproduce Ghidra's sets on `serial_485_wrapper`, so it is not used as
  evidence. The only consequence for this file: a name missing from
  `process_msg`'s row of the contract tables would go unnoticed.

## Method entry points (Ghidra, image base 0)

Same derivation as `motor_control_wrapper.surface.md`.

- The four Cython generator-runtime entries are left out.
- One row is attributed without a traceback name. The pw `0x34244` (an
  `__init__`, flag `METH_O`) branches to `0x34210`, which only returns `None`
  (GOT `+0x2a8` is `R_ARM_GLOB_DAT _Py_NoneStruct`). Its PyMethodDef sits
  between `error.__init__` and `ParseData.parse_uint16_num_to_byte` in
  `.data`. *Inference*: it is `ParseData.__init__`, the one surface method
  otherwise missing.
- Nested functions: `BoxAction.generate_check_preloading_scrap_slot_func.function`,
  `BoxAction.generate_auto_get_rfid_func.function`,
  `MultiColorMeterialBoxWrapper.generate_Tnn_func.function`,
  `MultiColorMeterialBoxWrapper.generate_Tn_func.function`,
  `MultiColorMeterialBoxWrapper.heart_process.get_dry_status`,
  `BoxAction.communication_auto_dry.get_temp`, and 8 genexprs.

All 290 surface methods are in the map.

| Method | pw | impl |
|--------|----|------|
| `BoxAction.generate_check_preloading_scrap_slot_func.function` | `0x192964` | `0x1924f8` |
| `BoxAction.generate_auto_get_rfid_func.function` | `0x40128` | `0x3fbb0` |
| `MultiColorMeterialBoxWrapper.generate_Tnn_func.function` | `0xc2de8` | `0xc2340` |
| `MultiColorMeterialBoxWrapper.generate_Tn_func.function` | `0xc233c` | `0xc170c` |
| `BoxError.handle_event` | `0x1c63bc` | `0x1c3ca4` |
| `error.__init__` | `0x1c391c` | `0x1c1330` |
| `ParseData.parse_uint16_num_to_byte` | `0x1ca468` | `0x1ca2d0` |
| `ParseData.get_box_status` | `0x1cd788` | `0x1ca614` |
| `ParseData.parse_num_string_to_byte` | `0x1c1184` | `0x1c0edc` |
| `ParseData.parse_num_to_byte` | `0x1c0d30` | `0x1c0c64` |
| `ParseData.get_key_from_value` | `0x1c0a44` | `0x1c04fc` |
| `ParseData.get_cmd_num` | `0x3cd1c` | `0x3c888` |
| `ParseData.get_rfid` | `0x1c0024` | `0x1bf530` |
| `ParseData.get_remain_len` | `0x1bf304` | `0x1be7d8` |
| `ParseData.get_measuring_wheel` | `0x1cee54` | `0x1cdb80` |
| `BoxCfg.__init__` | `0x1be628` | `0x1b6808` |
| `BoxState.__init__` | `0x1b6800` | `0x1b560c` |
| `BoxState.generate_Tnn_content` | `0x1b5604` |  |
| `BoxState.generate_Tn_map` | `0x1b52fc` | `0x1b4f70` |
| `BoxState.generate_Tnn_map` | `0x3c880` |  |
| `BoxState.generate_Tn_data` | `0x1b4f68` | `0x1b3254` |
| `BoxState.sync_tn_data` | `0x3e7b0` | `0x3d11c` |
| `BoxState.generate_Tn_inner_data` | `0x1b324c` |  |
| `BoxState.state_init` | `0x1b2890` |  |
| `BoxState.modify_Tn_data` | `0x1b0408` | `0x1af46c` |
| `BoxState.get_Tn_data` | `0x1af100` | `0x1ad330` |
| `BoxState.modify_Tn_inner_data` | `0x1acf6c` | `0x1ac16c` |
| `BoxState.get_Tn_inner_data` | `0x1abe18` | `0x1aad54` |
| `BoxState.get_Tnn_map` | `0x35fd8` | `0x35f78` |
| `BoxState.get_Tnn_content` | `0x3c37c` | `0x3c2e0` |
| `BoxState.update_same_material_list` | `0x1aad4c` |  |
| `BoxState.generate_tn_save_data` | `0x1a7548` |  |
| `BoxState.update_tn_save_data` | `0x1a6d30` | `0x1a4af8` |
| `BoxState.modify_tn_save_data` | `0x1a47e4` | `0x1a3ff4` |
| `BoxState.get_tn_save_data` | `0x1a3d60` | `0x1a35e0` |
| `BoxState.get_box_mode` | `0x3ec70` | `0x3e9dc` |
| `BoxState.e_err_set` | `0x35f70` |  |
| `BoxState.clear_e_err` | `0x35ed8` |  |
| `BoxState.clear_color_count` | `0x1a35d8` |  |
| `BoxSave.__init__` | `0x1a2cd0` | `0x1a2360` |
| `BoxSave.save_fan` | `0x1a2358` |  |
| `BoxSave.restore_fan` | `0x1a1d94` |  |
| `BoxSave.save_printer_accel` | `0x1a15d4` | `0x1a1384` |
| `BoxSave.restore_printer_accel` | `0x1a137c` |  |
| `BoxSave.recode_err` | `0x1a08c4` | `0x19fb90` |
| `BoxSave.clear_err` | `0x19fb88` |  |
| `BoxSave.get_err` | `0x35e40` |  |
| `BoxSave.save_err_tnn` | `0x19f6d8` | `0x19f2e8` |
| `BoxSave.find_objs` | `0x19f2e0` |  |
| `BoxSave.save_resume_tnn` | `0x35c30` | `0x35bb0` |
| `BoxSave.clear_resume_tnn` | `0x35ba8` |  |
| `CutSensor.__init__` | `0x19eb00` | `0x19df10` |
| `CutSensor._button_handler` | `0x19dcec` | `0x19da74` |
| `CutSensor.state` | `0x19da6c` |  |
| `DryRunInfo.__init__` | `0x38818` | `0x38500` |
| `DryRunInfo.to_dict` | `0x384f8` | `0x38198` |
| `DryRunInfo.__repr__` | `0x38190` |  |
| `BoxAction.__init__` | `0x19d520` | `0x199e24` |
| `BoxAction.extrude_process_stage7` | `0x199e1c` |  |
| `BoxAction.enable_filament_sensor` | `0x35b20` |  |
| `BoxAction.disable_filament_sensor` | `0x35a88` |  |
| `BoxAction.enable_heart_process` | `0x3b7c0` | `0x3b620` |
| `BoxAction.disable_heart_process` | `0x3bb14` | `0x3b974` |
| `BoxAction._handle_shutdown` | `0x359f0` |  |
| `BoxAction._handle_ready` | `0x35958` | `0x358c8` |
| `BoxAction.has_flushing_sign` | `0x199354` |  |
| `BoxAction.set_flushing_sign` | `0x198f5c` |  |
| `BoxAction.reset_flushing_sign` | `0x198bd0` |  |
| `BoxAction.find_objs` | `0x198844` |  |
| `BoxAction.update_same_material_list` | `0x197df4` | `0x197c9c` |
| `BoxAction.update_tn_save_data` | `0x37234` | `0x37100` |
| `BoxAction.set_cool_temp` | `0x197c94` |  |
| `BoxAction.check_speed_and_extrude` | `0x196e30` | `0x196620` |
| `BoxAction.check_and_extrude` | `0x19637c` | `0x195cb0` |
| `BoxAction.check_flush_temp_and_extrude` | `0x1958a4` | `0x193d50` |
| `BoxAction.get_slot_mask` | `0x36f58` | `0x36c04` |
| `BoxAction.check_preloading_scrap_slot` | `0x193b24` | `0x192968` |
| `BoxAction.generate_check_preloading_scrap_slot_func` | `0x3a934` | `0x3a7d0` |
| `BoxAction.process_msg` | `0x213718` | `0x1cf074` |
| `BoxAction.timeout_process` | `0x3f9fc` | `0x3ee24` |
| `BoxAction.ret_parse_process` | `0x19182c` | `0x190a6c` |
| `BoxAction.generate_auto_get_rfid_func` | `0x3ac98` | `0x3ab5c` |
| `BoxAction.motor_send_data` | `0x190684` | `0x18fab0` |
| `BoxAction.is_material_available` | `0x18f8fc` | `0x18f0bc` |
| `BoxAction.material_auto_refill` | `0x18ef10` | `0x1872e4` |
| `BoxAction.check_material_refill` | `0x1872dc` |  |
| `BoxAction.extrusion_all_materials` | `0x1c989c` |  |
| `BoxAction.check_printing_used_material` | `0x1863e0` | `0x1827f8` |
| `BoxAction.get_gcode_used_tnn` | `0x1827f0` |  |
| `BoxAction.update_state_process` | `0x181494` | `0x1723d4` |
| `BoxAction.send_data` | `0x171d60` | `0x1615dc` |
| `BoxAction.z_move` | `0x1ca0dc` |  |
| `BoxAction.check_connect` | `0x40464` | `0x4012c` |
| `BoxAction.check_rfid_valid` | `0x16142c` | `0x15fb24` |
| `BoxAction.rfid_check` | `0x15f964` | `0x15f764` |
| `BoxAction.check_same_box` | `0x3c124` | `0x3bdd8` |
| `BoxAction.communication_create_connect` | `0x15f5a4` | `0x15f010` |
| `BoxAction.communication_extrude_process` | `0x15ec24` | `0x15de48` |
| `BoxAction.communication_retrude_process` | `0x15db20` | `0x15d3f4` |
| `BoxAction.communication_ctrl_connection_motor_action` | `0x15d1bc` | `0x15cc7c` |
| `BoxAction.communication_get_filament_sensor_state` | `0x15ca44` | `0x15c52c` |
| `BoxAction.communication_set_box_mode` | `0x15c280` | `0x15bb14` |
| `BoxAction.communication_get_buffer_state` | `0x15b958` | `0x15b3c4` |
| `BoxAction.communication_get_rfid` | `0x15b194` | `0x15abb8` |
| `BoxAction.communication_get_remain_len` | `0x15a988` | `0x15a3ac` |
| `BoxAction.communication_get_box_state` | `0x15a1ec` | `0x159c58` |
| `BoxAction.communication_get_box_mode` | `0x159a98` | `0x1594fc` |
| `BoxAction.communication_set_pre_loading` | `0x1591dc` | `0x1581e4` |
| `BoxAction.communication_measuring_wheel` | `0x157fac` | `0x15794c` |
| `BoxAction.communication_tighten_up_enable` | `0x157714` | `0x1570b4` |
| `BoxAction.communication_extrude2_process` | `0x156e08` | `0x156734` |
| `BoxAction.communication_get_version_sn` | `0x156578` | `0x155fdc` |
| `BoxAction.communication_get_hardware_status` | `0x155e1c` | `0x155880` |
| `BoxAction.communication_set_dry_mode` | `0x155458` | `0x154bfc` |
| `BoxAction.communication_get_dry_mode` | `0x1549c0` | `0x15456c` |
| `BoxAction.communication_pause_dry` | `0x154330` | `0x153edc` |
| `BoxAction.communication_continue_dry` | `0x153ca0` | `0x15384c` |
| `BoxAction.communication_get_filament_and_buffer_state` | `0x153610` | `0x1531bc` |
| `BoxAction.communication_auto_dry` | `0x152ffc` | `0x149900` |
| `BoxAction.communication_test` | `0x148b78` | `0x1477a8` |
| `BoxAction.z_restore` | `0x1477a0` |  |
| `BoxAction.z_down` | `0x146c98` | `0x144ff0` |
| `BoxAction.move_to_cut` | `0x144fe8` | `0x13c558` |
| `BoxAction.cut_hall_find_test` | `0x13c550` | `0x13a3f8` |
| `BoxAction.cut_hall_find_zero` | `0x13a3f0` |  |
| `BoxAction.go_to_extrude_pos` | `0x138fbc` | `0x1375e8` |
| `BoxAction.blow` | `0x1375e0` |  |
| `BoxAction.convert_scv` | `0x136d5c` | `0x136780` |
| `BoxAction.convert_tcv` | `0x1365c0` | `0x135fe4` |
| `BoxAction.quickly_wait_heating` | `0x135e24` | `0x134e9c` |
| `BoxAction.get_material_target_temp` | `0x134c80` | `0x131fac` |
| `BoxAction.get_material_target_max_temp` | `0x131d90` | `0x12f0bc` |
| `BoxAction.get_material_type` | `0x12eea0` | `0x12c45c` |
| `BoxAction.get_flush_temp` | `0x12c228` | `0x12bc74` |
| `BoxAction.get_flush_max_temp` | `0x12ba40` | `0x12b48c` |
| `BoxAction.get_material_max_extrusion_speed` | `0x12b270` | `0x1285d0` |
| `BoxAction.get_flush_velocity` | `0x12839c` | `0x126e98` |
| `BoxAction._get_nozzle_diameter` | `0x126ce0` | `0x126198` |
| `BoxAction.material_volume_to_length` | `0x1c6790` | `0x1c672c` |
| `BoxAction.get_flush_len` | `0x125f5c` | `0x125288` |
| `BoxAction.cal_flush_list` | `0x12504c` | `0x123bf0` |
| `BoxAction.Tn_Extrude` | `0x123808` | `0x11c060` |
| `BoxAction.nozzle_clean` | `0x11bea4` | `0x118eec` |
| `BoxAction.move_to_safe_pos` | `0x118ee4` |  |
| `BoxAction.get_filament_sensor_detect` | `0x1184d8` | `0x117fdc` |
| `BoxAction.get_five_way_sensor_detect` | `0x117fd4` |  |
| `BoxAction.set_temp` | `0x117920` |  |
| `BoxAction.cut_material` | `0x1174d4` |  |
| `BoxAction.cut_hall_zero` | `0x116a94` |  |
| `BoxAction.cut_hall_test` | `0x116950` |  |
| `BoxAction.update_filament_pos` | `0x40a74` | `0x40614` |
| `BoxAction.extrude_process_auto_retry_process` | `0x116568` | `0x1135a4` |
| `BoxAction.make_material_loose` | `0x11359c` |  |
| `BoxAction.box_retrude_material_filament_err_part` | `0x11266c` | `0x110710` |
| `BoxAction.use_ending_material_flag_clear` | `0x110708` |  |
| `BoxAction.retrude_process_clear_flag` | `0x1102dc` |  |
| `BoxAction.box_retrude_material` | `0x10fcd8` |  |
| `BoxAction.get_box_mode_and_wait` | `0xfe7fc` |  |
| `BoxAction.box_extrude_material_stage8` | `0xfd710` | `0xfae14` |
| `BoxAction.box_extrude_material_part` | `0xfabdc` | `0xf4950` |
| `BoxAction.box_extrude_material` | `0xf4790` | `0xed144` |
| `BoxAction.extruder_extrude` | `0x36a4c` | `0x367c4` |
| `BoxAction.material_flush` | `0xecd5c` | `0xec74c` |
| `BoxAction.power_loss_restore` | `0xec744` | `0xea6e4` |
| `BoxAction.power_loss_clean` | `0xea6dc` |  |
| `BoxAction.filament_conflict_check` | `0xe849c` | `0xe814c` |
| `BoxAction.update_Tnn_map` | `0xe8144` |  |
| `BoxAction.is_use_ending_material_flush` | `0xe56bc` | `0xe378c` |
| `BoxAction.filament_err_tighten_up_event` | `0xe35d4` | `0xdf314` |
| `BoxAction.break_move_to_cut` | `0xdf30c` |  |
| `BoxAction.break_box_extruder_retrude` | `0xdabc0` | `0xd9da8` |
| `MultiColorMeterialBoxWrapper.__init__` | `0xd9be8` | `0xc6e84` |
| `MultiColorMeterialBoxWrapper.filament_conflict_check` | `0xc6cc8` | `0xc665c` |
| `MultiColorMeterialBoxWrapper.stats` | `0xc64a4` | `0xc54f0` |
| `MultiColorMeterialBoxWrapper.box_filament_state_get` | `0xc5330` | `0xc45e4` |
| `MultiColorMeterialBoxWrapper.cmd_get_flush_velocity_test` | `0xc4424` | `0xc3f80` |
| `MultiColorMeterialBoxWrapper.has_flushing_sign` | `0xc3f78` | `0xc3e18` |
| `MultiColorMeterialBoxWrapper.find_objs` | `0xc3e10` |  |
| `MultiColorMeterialBoxWrapper.generate_Tnn_func` | `0x3aff0` | `0x3aec0` |
| `MultiColorMeterialBoxWrapper.generate_Tn_func` | `0x3b2e0` | `0x3b1ac` |
| `MultiColorMeterialBoxWrapper.diff_cfs_and_cfs_pro_status` | `0xc1550` | `0xc0c8c` |
| `MultiColorMeterialBoxWrapper.get_status` | `0xc0ad4` | `0xc07c4` |
| `MultiColorMeterialBoxWrapper.cmd_set_temp` | `0xc060c` | `0xc0144` |
| `MultiColorMeterialBoxWrapper.cmd_cut_material` | `0xbff84` | `0xbf7f4` |
| `MultiColorMeterialBoxWrapper.cmd_hall_zero` | `0xbf640` | `0xbf4d0` |
| `MultiColorMeterialBoxWrapper.cmd_hall_test` | `0xbf318` | `0xbf1a8` |
| `MultiColorMeterialBoxWrapper.cmd_box_mode_wait` | `0xbeff0` | `0xbee80` |
| `MultiColorMeterialBoxWrapper.cmd_box_retrude_material` | `0xbecc0` | `0xbe528` |
| `MultiColorMeterialBoxWrapper.cmd_box_extrude_material` | `0xbe36c` | `0xbd1d0` |
| `MultiColorMeterialBoxWrapper.cmd_extruder_extrude` | `0xbd010` | `0xbc26c` |
| `MultiColorMeterialBoxWrapper.cmd_material_flush` | `0xbc0ac` | `0xb9b50` |
| `MultiColorMeterialBoxWrapper.cmd_material_change_flush` | `0xb9990` | `0xb83e4` |
| `MultiColorMeterialBoxWrapper.get_flush_length_from_gcode` | `0xb81a8` | `0xb47d0` |
| `MultiColorMeterialBoxWrapper.is_different_type_material` | `0xb4594` | `0xb3c04` |
| `MultiColorMeterialBoxWrapper.get_flush_len` | `0xb39c8` | `0xae898` |
| `MultiColorMeterialBoxWrapper.material_change_flush` | `0xae65c` | `0xab724` |
| `MultiColorMeterialBoxWrapper.flush_material` | `0xab570` | `0xaa3c8` |
| `MultiColorMeterialBoxWrapper.power_loss_same_material_process` | `0xaa11c` | `0xa61cc` |
| `MultiColorMeterialBoxWrapper.Tn_action` | `0xa6010` | `0xa0220` |
| `MultiColorMeterialBoxWrapper.retrude_err_retry_process` | `0xa0218` | `0x9dab4` |
| `MultiColorMeterialBoxWrapper.box_extrude_err_retry_process` | `0x9daac` | `0x9be48` |
| `MultiColorMeterialBoxWrapper.extruder_extrude_err_retry_process` | `0x9be40` | `0x9a5c0` |
| `MultiColorMeterialBoxWrapper.flush_err_retry_process` | `0x9a5b8` |  |
| `MultiColorMeterialBoxWrapper.filament_err_retry_process` | `0x98d54` | `0x970cc` |
| `MultiColorMeterialBoxWrapper.empty_print_retry_process` | `0x970c4` | `0x96118` |
| `MultiColorMeterialBoxWrapper.macro_err_retry_process` | `0x96110` | `0x94844` |
| `MultiColorMeterialBoxWrapper.print_end_err_retry_process` | `0x9483c` | `0x93f30` |
| `MultiColorMeterialBoxWrapper.macro_extrusion_all_materials_err_retry_process` | `0x93f28` |  |
| `MultiColorMeterialBoxWrapper.print_end_move_to_cut_err_retry_process` | `0x939a0` |  |
| `MultiColorMeterialBoxWrapper.Tnn_retry_process` | `0x92ee8` | `0x8f5c4` |
| `MultiColorMeterialBoxWrapper.error_clear` | `0x8f5bc` |  |
| `MultiColorMeterialBoxWrapper.box_start_get_connect` | `0x893d8` | `0x882e0` |
| `MultiColorMeterialBoxWrapper.get_connect_state` | `0x882d8` |  |
| `MultiColorMeterialBoxWrapper.cmd_first_power_on_preload` | `0x83ba8` | `0x82da4` |
| `MultiColorMeterialBoxWrapper.box_connect_state_check` | `0x82d9c` |  |
| `MultiColorMeterialBoxWrapper.box_start_get_rfid_and_remain_len` | `0x41570` | `0x40cb0` |
| `MultiColorMeterialBoxWrapper.box_end` | `0x819b0` | `0x7fe0c` |
| `MultiColorMeterialBoxWrapper.error_resume_process` | `0x7fe04` |  |
| `MultiColorMeterialBoxWrapper.cmd_modify_Tnn_map` | `0x7cb68` | `0x7c168` |
| `MultiColorMeterialBoxWrapper.cmd_cut_state` | `0x7bfb4` | `0x7be1c` |
| `MultiColorMeterialBoxWrapper.cmd_send_data` | `0x7bc5c` | `0x7a698` |
| `MultiColorMeterialBoxWrapper.cmd_communication_test` | `0x42080` | `0x41728` |
| `MultiColorMeterialBoxWrapper.cmd_modify_Tn_data` | `0x7a4d8` | `0x79c84` |
| `MultiColorMeterialBoxWrapper.cmd_modify_Tn_inner_data` | `0x79ac4` | `0x7915c` |
| `MultiColorMeterialBoxWrapper.cmd_create_connect` | `0x78fa0` | `0x78c50` |
| `MultiColorMeterialBoxWrapper.cmd_extrude_process` | `0x78a90` | `0x77c48` |
| `MultiColorMeterialBoxWrapper.cmd_extrude2_process` | `0x77a88` | `0x77314` |
| `MultiColorMeterialBoxWrapper.cmd_get_version_sn` | `0x77154` | `0x76efc` |
| `MultiColorMeterialBoxWrapper.cmd_get_hardware_status` | `0x76d40` | `0x76ae8` |
| `MultiColorMeterialBoxWrapper.cmd_retrude_process` | `0x76928` | `0x761b4` |
| `MultiColorMeterialBoxWrapper.cmd_ctrl_connection_motor_action` | `0x75ff4` | `0x75a78` |
| `MultiColorMeterialBoxWrapper.cmd_get_filament_sensor_state` | `0x758b8` | `0x74e7c` |
| `MultiColorMeterialBoxWrapper.cmd_set_box_mode` | `0x74cc0` | `0x74518` |
| `MultiColorMeterialBoxWrapper.cmd_get_buffer_state` | `0x74358` | `0x74100` |
| `MultiColorMeterialBoxWrapper.cmd_get_rfid` | `0x42728` | `0x42240` |
| `MultiColorMeterialBoxWrapper.cmd_get_remain_len` | `0x42dd0` | `0x428e8` |
| `MultiColorMeterialBoxWrapper.cmd_get_box_state` | `0x73f40` | `0x73ce8` |
| `MultiColorMeterialBoxWrapper.cmd_get_box_mode` | `0x73b28` | `0x738d0` |
| `MultiColorMeterialBoxWrapper.cmd_set_pre_loading` | `0x73714` | `0x7204c` |
| `MultiColorMeterialBoxWrapper.cmd_measuring_wheel` | `0x71e8c` | `0x71740` |
| `MultiColorMeterialBoxWrapper.cmd_tighten_up_enable` | `0x71580` | `0x70e1c` |
| `MultiColorMeterialBoxWrapper.cmd_nozzle_clean` | `0x36604` | `0x36304` |
| `MultiColorMeterialBoxWrapper.cmd_move_to_safe_pos` | `0x70c64` | `0x70af4` |
| `MultiColorMeterialBoxWrapper.cmd_Tn_Extrude` | `0x43534` | `0x42f8c` |
| `MultiColorMeterialBoxWrapper.cmd_blow` | `0x70940` | `0x707d0` |
| `MultiColorMeterialBoxWrapper.cmd_get_flush_len` | `0x70610` | `0x6edc8` |
| `MultiColorMeterialBoxWrapper.cmd_go_to_extrude_pos` | `0x6ec10` | `0x6eaa0` |
| `MultiColorMeterialBoxWrapper.cmd_move_to_cut` | `0x6e8e8` | `0x6e664` |
| `MultiColorMeterialBoxWrapper.cmd_save_fan` | `0x6e4b0` | `0x6e318` |
| `MultiColorMeterialBoxWrapper.cmd_restore_fan` | `0x6e160` | `0x6dfc8` |
| `MultiColorMeterialBoxWrapper.cmd_box_end` | `0x6de10` | `0x6dcd4` |
| `MultiColorMeterialBoxWrapper.cmd_error_resume_process` | `0x6db1c` | `0x6d9e0` |
| `MultiColorMeterialBoxWrapper.cmd_retrude_material_with_tnn` | `0x6d824` | `0x6aa4c` |
| `MultiColorMeterialBoxWrapper.cmd_generate_flush_array` | `0x6a88c` | `0x6963c` |
| `MultiColorMeterialBoxWrapper.cmd_show_Tnn_data` | `0x69484` | `0x68584` |
| `MultiColorMeterialBoxWrapper.cmd_set_enable_auto_refill` | `0x36144` | `0x35fe0` |
| `MultiColorMeterialBoxWrapper.cmd_check_material_refill` | `0x683cc` | `0x6825c` |
| `MultiColorMeterialBoxWrapper.cmd_Tnn_retry_process` | `0x680a8` | `0x67f6c` |
| `MultiColorMeterialBoxWrapper.cmd_error_clear` | `0x67db4` | `0x67c78` |
| `MultiColorMeterialBoxWrapper.cmd_box_start_print` | `0x67ac0` | `0x670d0` |
| `MultiColorMeterialBoxWrapper.cmd_box_end_print` | `0x66f18` | `0x65afc` |
| `MultiColorMeterialBoxWrapper.cmd_box_enable_CFS_print` | `0x65940` | `0x64e88` |
| `MultiColorMeterialBoxWrapper.cmd_extrusion_all_materials` | `0x64cd0` | `0x644ec` |
| `MultiColorMeterialBoxWrapper.cmd_power_loss_restore` | `0x64334` | `0x641c4` |
| `MultiColorMeterialBoxWrapper.cmd_update_same_material_list` | `0x6400c` | `0x63ea8` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_SET_CURRENT_BOX_IDLE_MODE` | `0x63cf4` | `0x636fc` |
| `MultiColorMeterialBoxWrapper.dump_dry_state` | `0x636f4` | `0x62424` |
| `MultiColorMeterialBoxWrapper.load_dry_state` | `0x6241c` |  |
| `MultiColorMeterialBoxWrapper.heart_process` | `0x5f368` | `0x5b7dc` |
| `MultiColorMeterialBoxWrapper.cmd_disable_heart_process` | `0x5b61c` | `0x5b3b4` |
| `MultiColorMeterialBoxWrapper.cmd_enable_heart_process` | `0x5b1f4` | `0x5af8c` |
| `MultiColorMeterialBoxWrapper.cmd_get_gcode_used_tnn` | `0x5add8` | `0x5ac68` |
| `MultiColorMeterialBoxWrapper.test_error` | `0x5ac60` |  |
| `MultiColorMeterialBoxWrapper.cmd_make_error` | `0x59b4c` | `0x577c0` |
| `MultiColorMeterialBoxWrapper.cmd_show_error` | `0x57608` | `0x5731c` |
| `MultiColorMeterialBoxWrapper.cmd_show_flush_list` | `0x5715c` | `0x56c60` |
| `MultiColorMeterialBoxWrapper.cr_break_err_clear` | `0x56c58` | `0x55fbc` |
| `MultiColorMeterialBoxWrapper.cr_break_err_retry_process` | `0x55fb4` |  |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT_EXTRA` | `0x542a0` | `0x53d14` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT` | `0x53b5c` | `0x53288` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_CUT` | `0x530d0` | `0x52824` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_RETRUDE` | `0x52664` | `0x51a0c` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_EXTRUDE` | `0x51850` | `0x50d04` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_WASTE` | `0x50b4c` | `0x4e938` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_FLUSH` | `0x4e778` | `0x4df84` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_END_OPT` | `0x4ddcc` | `0x4daa0` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_END_OPT_EXTRA` | `0x4d8ec` | `0x4d578` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_SET_DRY_MODE` | `0x4d3b8` | `0x48c60` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_GET_DRY_MODE` | `0x48aa0` | `0x485c8` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_DRY_MODE` | `0x48408` | `0x46938` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_PAUSE_DRY` | `0x46784` | `0x461e8` |
| `MultiColorMeterialBoxWrapper.cmd_CONTINUE_PAUSE_DRY` | `0x46030` | `0x45a9c` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_HUMIDITY_MODE` | `0x458dc` | `0x442f8` |
| `MultiColorMeterialBoxWrapper.heart_process.get_dry_status` | `0x43db0` | `0x436ec` |
| `BoxAction.communication_auto_dry.get_temp` | `0x1498fc` | `0x148f20` |
| `BoxError.handle_event.genexpr` |  | `0x3979c` |
| `ParseData.get_rfid.genexpr` |  | `0x39890` |
| `BoxAction.process_msg.genexpr` |  | `0x39984` |
| `BoxAction.process_msg.genexpr` |  | `0x39a78` |
| `BoxAction.ret_parse_process.genexpr` |  | `0x39b6c` |
| `BoxAction.update_state_process.genexpr` |  | `0x39c60` |
| `BoxAction.send_data.genexpr` |  | `0x39d54` |
| `BoxAction.communication_auto_dry.genexpr` |  | `0x39e48` |
| `ParseData.__init__` | `0x34244` | `0x34210` |

## What the surface does not show

- `tn_data.json`, `material_database.json`, `box_heater.json` and
  `flushing_sign`: format, when they are read and written, and init with a
  real `tn_data.json` (needs the file from a live printer).
- What `filament_sensor`, `version` and `extrude_err_auto_retry_set` gate after
  init.
- `diff_cfs_and_cfs_pro_status` and the CFS vs CFS-Pro split (`DEV_TYPE_MB`,
  `DEV_TYPE_CFS_PRO`).
- The `BoxProtol` enum aliases (`RETRUDE_STAGE_4 = 1`, `EXTRUDE_STAGE_5 = 4`,
  `EXTRUDE_STAGE_7 = 6`): intended or copy-paste.
- Motion: `cut_pos_x` sets the `stepper_x` lower limit (`stepper.py:367-373`),
  and the position, cut and wipe paths move the toolhead. Wall rule: decode
  only, nothing asserted without live confirmation.
