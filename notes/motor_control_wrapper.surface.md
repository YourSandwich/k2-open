# motor_control_wrapper: surface

You need this page when you write a replacement for `motor_control_wrapper`: its classes, options and commands, as the
compiled file shows them. What the module does is on [Motors](../docs/motors.md).

Stock `1.1.7.0`, `extras/motor_control_wrapper.cpython-39.so`. Claims marked *inference* are not established and must not be cited as stock behaviour.

## Artifacts

| File | Holds |
|------|-------|
| `motor_control_wrapper.surface.txt` | classes, bases, signatures, module constants, imports (`tests/harness/surface.py`) |
| `motor_control_wrapper.init.txt` | `Motor_Control.__init__` with the compiled defaults: calls in order, attributes, `get_status` (`tests/harness/init_probe.py`) |
| `motor_control_wrapper.init.switch-0.txt` | same, `switch: 0` |
| `motor_control_wrapper.init.motor_closed_loop-x,y,z,z1,e.txt` | same, the closed-loop list and pins of the stock board config |
| this file | how they were made, gate tree, FFI usage, cross-module contract, entry map, open items |

## Commands

Run from the repo root, bash:

```bash
GCC='GCC compiler not found. Skipping compilation.'
M=motor_control_wrapper; D=tests/recorded
REQ=('[stepper_x]position_min=-10' '[stepper_y]position_min=-6.2')
BOX=(--load=box '[box]bus=serial485' '[stepper_x]position_max=352.5' '[stepper_y]position_max=400'
     '[extruder]max_temp=390' '[printer]max_velocity=800')
CL=(motor_closed_loop=x,y,z,z1,e motor_x_dir=PB9,0 motor_x_step=PB10,0 motor_x_stall=PB11
    motor_y_dir='!PB7,0' motor_y_step=PB8,0 motor_y_stall=PB12 motor_z_dir=PB5,0 motor_z_step=PB6,1
    motor_z_stall=PB13 motor_z1_dir=PA1,1 motor_z1_step=PB15,1 motor_z1_stall=PA10
    motor_e_stall=nozzle_mcu:PB12)
tests/harness/run.sh tests/harness/surface.py $M | grep -vxF "$GCC" > $D/$M.surface.txt
tests/harness/run.sh tests/harness/init_probe.py $M motor_control switch=1 "${REQ[@]}" "${BOX[@]}" | grep -vxF "$GCC" > $D/$M.init.txt
tests/harness/run.sh tests/harness/init_probe.py $M motor_control switch=0 "${REQ[@]}" "${BOX[@]}" | grep -vxF "$GCC" > $D/$M.init.switch-0.txt
tests/harness/run.sh tests/harness/init_probe.py $M motor_control switch=1 "${REQ[@]}" "${CL[@]}" "${BOX[@]}" | grep -vxF "$GCC" > "$D/$M.init.motor_closed_loop-x,y,z,z1,e.txt"

OUT=~/k2-notes/surface; B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/$M.cpython-39.so; mkdir -p $OUT/ghidra
python3 tools/decompile/cython_tables.py $B > $OUT/mcw.tables
/opt/ghidra/support/analyzeHeadless $OUT/ghidra mcw -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonRefs.java $OUT/mcw.tables $OUT/mcw.refs -deleteProject
```

- Stderr was empty for every capture, and two consecutive runs of each were
  byte-identical. The `GCC compiler not found` line is removed as for
  `serial_485_wrapper`.
- Overrides, all required by stock (`key335 ... must be specified` without them):
  - `switch` (`config.getint('switch')`, no default). `switch=1` is
    `config/F008_CR0CN240319C13/motor_control.cfg:9`, included by that
    directory's `printer.cfg:14`. The directory is the one
    `/etc/init.d/klipper:108-110` selects for board `CR0CN240110C10` with
    `structure_version` 0, unconfirmed until live. Plain `config/F008/` has no
    `[motor_control]` section at all, so there this module is never loaded.
  - `[stepper_x]position_min=-10` and `[stepper_y]position_min=-6.2`: read
    through `config.getsection(...)` with no default. Values from
    `F008_CR0CN240319C13/printer.cfg:67` and `:80`.
  - The saved config of a used unit has the same values on the same lines,
    the closed-loop `CL` values included.
  - The board file also sets `overcurrent_switch: 0`, `retries: 4` and
    `cut_pos_offset: 0.4` (`motor_control.cfg:8,10,11`), equal to the compiled
    defaults, so they are not passed.
  - Syntax: `[section]key=value` overrides a key in another section;
    `key=value` overrides one in the probed section.
- `--load=box` builds the real `box` object with its stock loader
  (`extras/box.py` `load_config`) before `Motor_Control`, as klippy does on the
  board: `printer.cfg:13` includes `box.cfg` before `motor_control.cfg` (`:14`),
  and klippy loads sections in file order (`klippy.py:159-160`). `BOX` carries
  the overrides `box_wrapper` needs to construct, cited in
  `box_wrapper.surface.md` (`box.cfg:11`, `printer.cfg:68`, `:81`, `:151`,
  `:375`). Without it, `lookup_object('box')`
  returns a stub, and `get_status` branched on that stub's truthiness, which
  the real board does not.
- `pins` is stock's `pins.PrinterPins` over recording stubs for the chips `mcu`
  and `nozzle_mcu`, so pin descriptions are parsed as on the printer.
- The closed-loop branch also needs the pins of every listed motor, so `CL`
  passes the whole stock block, `motor_control.cfg:12-25`, word for word. The 50
  per-motor tuning values in `motor_control.cfg:45-328` are not passed: they are
  read with a `None` default and gate nothing (see gate tree).
- Ghidra project and the `mcw.tables` / `mcw.refs` dumps live outside the repo
  (bulk blob-derived content, reproducible from the commands above).

## `__init__` (evidence: `init.txt`)

`Motor_Control(config)`, in call order:

1. `config.get_printer()`, `printer.get_reactor()`.
2. `config.getlist('motor_closed_loop', [])`, then `config.getint('switch')`
   (required). Per-motor pin and parameter reads follow here when the list is
   not empty (gate tree).
3. `config.getint('overcurrent_switch', 0)`, `config.getint('retries', 4)`,
   `config.getfloat('cut_pos_offset', 0.4)`.
4. `printer.lookup_object` of `'gcode'`, `'box'` (no default) and `'mcu'`. The
   `box_action` attribute of the `box` object is read right away and kept
   (`box_action: BoxAction`, the real object, dumped in full). Then
   `'mcu nozzle_mcu'`, its `create_oid()`, and
   `register_config_callback(self._build_config)`.
5. 23 `gcode.register_command` calls (table below).
6. `printer.register_event_handler('klippy:ready', self.find_objs)`.
7. `printer.load_object(config, 'buttons')`. In the closed-loop branch,
   `register_buttons` follows once per listed motor.
8. `printer.lookup_object('pins')`, `setup_pin('digital_out', '!PA9')`, which
   stock `pins` resolves to `mcu.setup_pin('digital_out', {'pin': 'PA9',
   'invert': 1, ...})`, then `.setup_max_duration(0.0)` -> `enable_pin_pa9`. The
   pin is a literal in the blob. *Inference*: it is the stepper enable pin, the same one
   `printer.cfg:61` gives as `enable_pin: !PA9`.
9. `printer.lookup_object('webhooks')`, 5 endpoints (table below).
10. `config.getsection('stepper_x').getfloat('position_min')`, same for
    `stepper_y` -> `position_min_cut_x`, `position_min_cut_y`.
11. `printer.register_event_handler` for
    `motor_control:extruder_motor_err_state` -> `extruder_motor_err_state_query`
    and `motor_control:extruder_motor_err_clear` -> `extruder_motor_err_clear`.

`ParseData` is imported from `box_wrapper` (surface:
`ParseData = <class 'extras.box_wrapper.ParseData'>`) and instantiated into
`parse`. The probe only traces classes of the probed module, so that
construction shows only as the attribute. Its instance holds no attributes.

| gcode command | handler | `desc` |
|---------------|---------|--------|
| `MOTOR_REBOOT` | `motor_reboot` | `motor_reboot_help` |
| `MOTOR_ENCODER_CALIBRATE_OFFICIAL` | `motor_encoder_calibrate_official` | `motor_encoder_calibrate_official_help` |
| `MOTOR_ELEC_OFFSET_CALIBRATE` | `motor_elec_offset_calibrate` | `motor_elec_offset_calibrate_help` |
| `MOTOR_BOOT` | `motor_boot` | `motor_boot_help` |
| `MOTOR_READ_ADDR` | `motor_read485_addr` | `motor_read485_addr_help` |
| `MOTOR_SET_ADDR` | `motor_set485_addr` | `motor_set485_addr_help` |
| `MOTOR_CONTROL` | `motor_control` | `motor_control_help` |
| `MOTOR_GET` | `motor_get` | `motor_get_help` |
| `MOTOR_FLASH_PARAM` | `motor_flash_param` | `motor_flash_param_help` |
| `MOTOR_SYS_PARAM` | `motor_sys_param` | `motor_sys_param_help` |
| `MOTOR_VERSION` | `motor_version` | `motor_version_help` or `motor_uuid_help` (identical text) |
| `MOTOR_AUTO_CHECK_PROTECTION` | `motor_auto_check_protection` | `motor_auto_check_protection_help` |
| `MOTOR_CHECK_PROTECTION_AFTER_HOME` | `motor_check_protection_after_home` | `motor_check_protection_after_home_help` |
| `MOTOR_CLEAR_ERR_WARN_CODE` | `motor_clear_err_warn_code` | `motor_clear_err_warn_code_help` |
| `MOTOR_STALL_MODE` | `motort_stall_mode` | `motort_stall_mode_help` |
| `MOTOR_CHECK_CUT_POS` | `motor_check_cut_pos` | `motor_check_cut_pos_help` |
| `MOTOR_READ_ALL_PIN_IO` | `motor_read_all_pin_io_status` | `motor_read_all_pin_io_status_help` |
| `MOTOR_READ_PIN_IO` | `motor_read_pin_io` | `motor_read_pin_io_help` |
| `TRANSPARENT_SEND` | `transparent_send_gcmd` | none |
| `MOTOR_ELEC_OFFSET_CALIBRATE_ALL` | `motor_elec_offset_calibrate_all` | `motor_elec_offset_calibrate_all_help` |
| `MOTOR_EXTRUDER_RETRY_PROCESS` | `cmd_MOTOR_EXTRUDER_RETRY_PROCESS` | `cmd_MOTOR_EXTRUDER_RETRY_PROCESS_help` |
| `MOTOR_VERIFY_SYS_PARAM` | `verify_sys_param` | none |
| `MOTOR_M_UUID` | `motor_uuid` | none |

The `desc` column names the class attribute whose text equals the traced
`desc=`. `motor_version_help` and `motor_uuid_help` hold the same string, so
which one stock passes for `MOTOR_VERSION` is not observable here.

| webhook endpoint | handler |
|------------------|---------|
| `force_stop` | `web_force_stop` |
| `motor_err_detail_data` | `motor_err_detail_data` |
| `motor_dev_uuid` | `motor_dev_uuid` |
| `motor_cut_detail_data` | `motor_cut_detail_data` |
| `motor_param_modifi_data` | `Motor_Control.__init__.<locals>.<lambda>` |

Attributes after `__init__` (default branch): `config printer reactor
motor_closed_loop motor_params_table switch is_ready motor_{x,y,z,z1}_{dir,step,stall}
motor_e_stall overcurrent_switch retries cut_pos_offset gcode box_action parse
motor_warning_code motor_error_code is_homing cut_state is_check_cut_pos_start
auto_retry wait_auto_retry_end dev_uuid mcu nozzle_mcu oid _stats_motor_get_value
motor_params_init _param_modifi_data cmd_transparent_send enable_pin_pa9
position_min_cut_x position_min_cut_y`. The 13 `motor_*` pin attributes are
`None`, and are absent with `switch: 0`.

## Gate tree

Evidence: the three `init*.txt` captures plus the single-run checks named below.
Every config read of the default capture was varied. `overcurrent_switch`,
`retries` and `cut_pos_offset` changed only their own attribute.

- `motor_closed_loop` (`getlist`, default `[]`)
  - empty (`init.txt`): no pin or parameter reads, no `register_buttons`.
  - each listed motor, in the order `x y z z1 e`
    (`init.motor_closed_loop-x,y,z,z1,e.txt`):
    - `x`, `y`, `z` and `z1` each do `lookup_object('pins')`,
      `get('motor_<m>_stall')`, `getlist('motor_<m>_dir')`,
      `getlist('motor_<m>_step')`, two `pins.setup_pin('digital_out', ...)` (traced as
      `mcu.setup_pin` with the parsed pin) and two
      `setup_max_duration(0.0)`. `e` does only `get('motor_e_stall')`. All of
      these are required.
    - Then each motor does 227 `config.get('<m>_<param>', None)` reads, 1135 in
      total, into `motor_params_table[<m>][<param>]`, one
      `Motor_Control.motor_init.<locals>.MotorFlashParam` each, before
      `overcurrent_switch`.
    - Then `register_buttons([<stall pin>], self._button_handler_<m>)` per motor.
    - Extra attributes for `x y z z1`: `motor_<m>_{dir,step}_info` (the parsed
      lists); the pin attributes hold `setup_pin` results and stall pin names.
  - Single-run checks (same command with `motor_closed_loop=x` plus x's pins,
    `=e` plus `motor_e_stall`, `=q`): `x` reads only x's keys, `e` only e's.
    An unknown name `q` is ignored silently: no reads, `motor_params_table == {}`.
  - The per-motor parameters are not gates. With
    `x_controller_pos_loop_pid_param_kp=100` (`motor_control.cfg:45`), the read
    sequence was identical, and only that entry changed: `'value': 100`,
    `'override': True` (compiled `300.0`, `False`).
- `switch` (`getint`, required)
  - `1` (`init.txt`): pin attributes `None`, `is_ready` `False`.
  - `0`, list empty (`init.switch-0.txt`): the same reads, but the 13 pin
    attributes are never created, and `is_ready` / `get_status()['motor_ready']`
    are `True`.
  - `0` with a non-empty list: stock raises during `__init__`. The traceback
    ends in stock code, `motor_control_wrapper.py` line 1254 in
    `button_stall_pin_init` (called from `__init__` line 171), with
    `AttributeError: 'Motor_Control' object has no attribute 'motor_x_stall'`.
    So klippy cannot start with that config (`notes/issues/motor_control_wrapper.md`).
    Command: the closed-loop command with `switch=0`. There is no capture
    file, because the probe stops at the stock exception.

`MotorFlashParam.__init__` parameters, from the argname array `0x11eab8`
(attributed to its pw `0x101cc0`): `self value_id value min_value max_value
value_type tolerance configurable scope reference_value override`. The instance
attributes carry the same names (closed-loop capture). Defaults are in the decode.

## `get_status` (evidence: `init*.txt`, `-- get_status(1000.0)`)

`get_status(self, eventime)` (sic) returns:

| key | type | value after init | source |
|-----|------|------------------|--------|
| `motor_ready` | `bool` | `False` (`True` with `switch: 0`) | equals `is_ready` in every capture |
| `is_homing` | `bool` | `False` | `is_homing` |
| `cut` | `dict` | `{'state': False, 'pos_x': -6.5}` | see below |
| `dev_uuid` | `dict` | `{'x': [], 'y': [], 'z': [], 'z1': [], 'e': []}` | `dev_uuid` |

With the real `box` object (`--load=box`):

- `cut['state']` is `False`, the value of `box.box_action.cut.cut_present`
  right after init (`box_wrapper.init.txt`: `cut_present: bool = False`).
- `cut['pos_x']` is `-6.5`, `box.box_action.boxcfg.cut_pos_x` at its compiled
  default. After a cutter calibration it is the value in `SAVE_CONFIG`
  (`box_wrapper.surface.md`, contract).
- So `get_status` reads two `box` attributes on every call. The method's slots
  confirm `cut`, `cut_present`, `box_action`, `boxcfg` and `cut_pos_x` (Ghidra
  refs). *Inference*: `state` is `cut_present` or its truth value; one sample
  can't tell which.

An earlier capture, against a stub `box`, logged
`bool(box.box_action.cut.cut_present) -> True` and returned `'state': True`. That
was the stub's truthiness, not stock behaviour on the board; it is replaced by
the captures above.

## FFI usage (input for layer 0)

| FFI name | C signature (`chelper/__init__.py:252`) | referenced in |
|----------|------------------------------------------|---------------|
| `msgblock_485_crc8` | `uint8_t (const uint8_t *data, uint32_t len)` | `Motor_Control.data_pack_extruder` |

The same method also references `get_ffi`. *Inference*: `chelper.get_ffi()`
supplies `ffi_lib`. Argument expressions are in the decode.

## Cross-module contract

Objects it looks up (Ghidra slot refs; the trace for `__init__`):

| method | names |
|--------|-------|
| `__init__` | `gcode`, `box`, `mcu`, `mcu nozzle_mcu`, `pins`, `webhooks` (trace) |
| `find_objs` (`klippy:ready`) | `toolhead` |
| `data_pack`, `data_pack_extruder` | `auto_addr` |
| `motor_x_init` .. `motor_z1_init` | `pins` |
| `cmd_MOTOR_EXTRUDER_RETRY_PROCESS` | `box`, `extruder`, `filament_rack`, `gcode`, `gcode_move`, `toolhead` |
| `extruder_motor_err_state_query` | `box`, `filament_rack`, `gcode`, `print_stats` |
| `extruder_motor_err_clear` | `gcode`, `pause_resume`, `print_stats` |
| `_button_handler_e` | `box`, `filament_rack`, `gcode`, `print_stats` |
| `check_protection_code` | `extruder`, `gcode`, `pause_resume`, `print_stats`, `toolhead`, `z_align` |
| `motor_check_cut_pos` | `box`, `configfile`, `filament_switch_sensor`, `gcode`, `gcode_move`, `toolhead` |
| `motor_read_pin_io`, `motor_read_all_pin_io_status` | `gcode`, `mcu`, `toolhead` |
| `check_motor_pin_io`, `check_motor_pin_io_restore` | `mcu`, `toolhead` |
| `set_motor_pin` | `gcode`, `toolhead` |
| `extruder_motor_retry` | `gcode` |

Method: the slots of each method that references `lookup_object`, intersected
with the stock object names: the `extras/` module stems, with and without
`_wrapper`, plus `toolhead gcode webhooks pins mcu configfile gcode_move
extruder`. *Inference* for every row except `__init__`: these are strings the
method references, not observed calls. `motor_control` also occurs in
`__init__` and `check_protection_code`, but it is a log-text prefix there
(`motor_control disable start`, ...), so it is left out.

Events it sends (strings in methods that also reference `send_event`;
*inference* that these are the event names):

| event | sent from | handled by |
|-------|-----------|------------|
| `box:handle_motor_extruder_error` | `check_protection_code`, `extruder_motor_err_state_query` | `box_wrapper` (string hit; traced at its stage) |
| `motor_control:extruder_motor_err_state`, `motor_control:extruder_motor_err_clear` | `_button_handler_e` | itself (`__init__` registers both) |
| `v_sd:reset_cut_calibration_count` | `motor_check_cut_pos` | `extras/virtual_sdcard.py:163` |
| `auto_addr:start` | `set_motor_pin` | `extras/auto_addr_wrapper.py:178-179`, only when `[motor_control] switch == 1` |

Gcode it runs (strings, *inference*): `MOTOR_CANCEL_PRINT` (a board macro,
`F008_CR0CN240319C13/gcode_macro.cfg:955`) and `PAUSE` in
`check_protection_code`; `PAUSE` in `extruder_motor_err_clear`. `box_action` is
referenced by 30 methods (Ghidra slot refs). *Inference*: the motor frames go
out through `box.box_action.motor_send_data`, a name both blobs intern (below).

Consumers:

| Consumer | Uses | Evidence |
|----------|------|----------|
| `extras/motor_control.py:1-4` | `load_config` -> `motor_control_wrapper.Motor_Control(config)` | source |
| `toolhead.py:207-208` | `config.getsection('motor_control').getint('switch') == 1` -> `register_event_handler("klippy:ready", lookup_object('motor_control').set_motor_pin)` | source |
| `extras/auto_addr_wrapper.py:178-181` | same `switch` check selects `auto_addr:start` instead of `klippy:ready` | source |
| `extras/force_move.py:117-118`, `extras/homing_override.py:22-23`, `extras/virtual_sdcard.py:540-541` | `switch` check, then reads `is_ready` | source |
| `extras/homing.py:468-470` | writes `is_homing = False` | source |
| `extras/homing.py:511-512` | reads `motor_error_code` | source |
| `extras/homing.py:79-80`, `:137` | runs `MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11`, `MOTOR_STALL_MODE DATA=2` | source |
| `extras/belt_mdl.py:238-248` | runs `MOTOR_CONTROL NUM=1/2 DATA=1/2` | source |
| `F008_CR0CN240319C13/gcode_macro.cfg:796-799` | `MOTOR_SYS_PARAM ... ID=70`, `MOTOR_CHECK_CUT_POS` | source |
| `F008_CR0CN240319C13/sensorless.cfg:144-145`, `:209-211` | `MOTOR_STALL_MODE`, `MOTOR_SYS_PARAM`, `MOTOR_CHECK_PROTECTION_AFTER_HOME` | source |
| `F008/gcode_macro.cfg:772` | `MOTOR_CHECK_CUT_POS` | source |
| `/usr/bin/master-server` | webhooks `motor_err_detail_data`, `motor_cut_detail_data`, `motor_param_modifi_data`, `motor_dev_uuid`; status object `motor_control` (`motor_control = %s`), keys `motor_ready` (`motor_ready = %d`) and `dev_uuid`; gcode `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`, `MOTOR_CONTROL NUM=1/2 DATA=1/2` | string hits |
| `filament_rack_wrapper` | config only: `has_section('motor_control')`, then `getsection('motor_control').getint('switch')`; `switch == 1` moves its `enable_get_filament` to `auto_addr:start` | its `init.motor_control.switch-1.txt` |

- Sweep: `command grep -rla` over the whole `1.1.7.0` rootfs for the object
  name, the 5 endpoints, both event names, all 23 command names, the status
  keys `motor_ready` and `dev_uuid`, and `printer.motor_control`. `is_homing`
  and `cut` are too generic for a string sweep. Binaries are included; the
  shell's `grep` wrapper skips them, so `command grep` is required. No compressed web assets exist (`/www` is empty;
  `usr/share/fluidd` is plain and has no hit). `display-server`, `app-server`
  and `device_manager` have no hit.
- No consumer of the `force_stop` endpoint exists in the rootfs. *Inference*:
  it is called from outside the printer (cloud or phone app), or not at all.
- `dev_uuid` also occurs in the motor MCU images under `usr/share/klipper/fw/`.
  That is the motor protocol's own name (`Motor_cmd['dev_uuid']`), not a consumer.
- Load order: `__init__` calls `lookup_object('box')` without a default, so
  `[box]` must be loaded first. On the stock board it is: `printer.cfg:13`
  includes `box.cfg` before `motor_control.cfg` (`:14`), and klippy loads
  sections in file order (`klippy.py:159-160`).

## Cross-blob names

Method: the identifier-shaped `slot` strings shared by both blobs' tables,
minus every identifier occurring anywhere in the stock open klippy `.py` tree
and minus Python builtins, type methods and Cython internals. Those removed
names (`state`, `pos_x`, `cut`, `box_action`, ...) can't be tied to a
cross-blob access without decompiling, the same limitation as `serial_485_wrapper`.

| pair | distinctive shared names |
|------|--------------------------|
| mcw x box | `TIMEOUT_MAX Tn_action_flag Tn_extrude_velocity act_z box_save byte_string check_cut_pos_x_max check_cut_pos_x_min cut_present filament_rack get_material_max_extrusion_speed get_material_target_max_temp key_cut_pos_err motor_send_data parse_num_to_byte pre_cut_cal_pos_x pre_cut_pos_y remain_material restore_printer_accel retries_en save_printer_accel` |
| mcw x s485 | `TIMEOUT_MAX retries_en` |
| mcw x rack | `filament_rack remain_material` |
| mcw x prtouch | `err_code` |
| mcw x mymovie | none |

Notes on an older firmware say that `motor_control_wrapper` reads and writes
`box.box_action.cut` attributes `pos_x state cut_present cut_state cut_pos_offset
is_check_cut_pos_start`. For `1.1.7.0` that is partly wrong:

- `cut_state`, `is_check_cut_pos_start` and `cut_pos_offset` are
  `Motor_Control`'s own attributes (`init.txt`).
- `state` and `pos_x` are keys of its own `get_status()['cut']`.
- `pos_x`, `cut_state`, `cut_pos_offset` and `is_check_cut_pos_start` do not
  occur in `box_wrapper`'s string table.
- Confirmed: reads of `box.box_action.cut.cut_present` and
  `box.box_action.boxcfg.cut_pos_x` (`get_status` values against the real
  `box`, plus Ghidra slot refs).
- Writes into `box` objects are in the decode.

`TIMEOUT_MAX` and `TIMEOUT_LONG_TIME` are imported, not redefined: line 12 is
`from extras.box_wrapper import ParseData, TIMEOUT_MAX, TIMEOUT_LONG_TIME` (behaviour,
`motor_control_wrapper.decode.md`, module level). The module name is the dotted str
constant `'extras.box_wrapper'`, which the identifier-shaped slot sweep above does not
match.

## Nested functions and local classes

From the entry map and the traceback strings:

- `Motor_Control.stats_query_string` is a `@staticmethod` (surface).
- Nested in `stats_query_string`: `decorator` and `decorator.wrapper`.
- Nested in `motor_init`: `init_system_params` and the class `MotorFlashParam`
  (with its `__init__`).
- `verify_sys_param.parsing_response`, `check_protection_code.get_gcmd`,
  `_run_script_stats.run`.
- `check_motor_pin_io.resend_set_io` (with `lambda3`) and
  `check_motor_pin_io_restore.resend_set_io` (with `lambda4`).
- Lambdas: `__init__.lambda`, `set_motor_pin_dir.lambda5`..`lambda12`,
  `set_motor_pin_normal.lambda13`..`lambda20`.
- `data_pack.genexpr`, `data_pack_extruder.genexpr`.

## Method entry points (Ghidra, image base 0)

`pw` = PyMethodDef entry, `impl` = body. Derivation, the rule that reproduces
all 26 rows of the `serial_485_wrapper` map from its refs:

- `impl` is the single function `pw` calls whose traceback name ends in
  `.<method>`.
- Without such a callee, `pw` holds the name itself and the row is `pw` only.
- When the `pw` function is empty (`names=[] calls=[]`), `impl` is the target
  of its single `b` instruction (`r2 pi 1 @ pw`), and that target must hold
  the traceback name. All 26 nested `METH_O` entries resolve this way.

The four Cython generator-runtime entries (`send`, `throw`, `close`,
`__reduce__`) are left out.

| Method | pw | impl |
|--------|----|------|
| `Motor_Control.__init__` | `0xd23b4` | `0xcaea4` |
| `Motor_Control.find_objs` | `0xa08d4` | |
| `Motor_Control.web_force_stop` | `0xd2eec` | `0xd26ac` |
| `Motor_Control.force_stop` | `0xd37b0` | |
| `Motor_Control._build_config` | `0xa0710` | |
| `Motor_Control.bytes_to_int` | `0x1e8c0` | `0x1e658` |
| `Motor_Control.data_pack` | `0xa0268` | `0x9f9bc` |
| `Motor_Control.data_pack_extruder` | `0xcab94` | `0xc7440` |
| `Motor_Control.transparent_send_gcmd` | `0x9f808` | `0x9de44` |
| `Motor_Control.motor_extruder_set485_addr` | `0x9dc90` | `0x9c670` |
| `Motor_Control.motor_extruder_read485_addr` | `0x9c4bc` | `0x9a8d0` |
| `Motor_Control.motor_extruder_elec_offset_calibrate` | `0x9a720` | `0x97b9c` |
| `Motor_Control.motor_extruder_version` | `0x979e8` | `0x9501c` |
| `Motor_Control.motor_extruder_reboot` | `0x94e68` | `0x93150` |
| `Motor_Control.motor_extruder_encoder_calibrate_official` | `0x92f9c` | `0x90e58` |
| `Motor_Control.motor_extruder_boot` | `0x90ca8` | `0x8ef90` |
| `Motor_Control.motor_extruder_control` | `0x8eddc` | `0x8c544` |
| `Motor_Control.motor_extruder_protection` | `0x8c390` | `0x8a310` |
| `Motor_Control.motor_extruder_get` | `0x8a15c` | `0x87960` |
| `Motor_Control.motor_extruder_flash_param` | `0x877b0` | `0x7e1f4` |
| `Motor_Control.motor_extruder_sys_param` | `0x7e040` | `0x74dd0` |
| `Motor_Control.motor_read_pin_io` | `0x74c1c` | `0x744a8` |
| `Motor_Control.motor_pin_init` | `0x1de18` | |
| `Motor_Control.motor_x_init` | `0x742f4` | `0x73648` |
| `Motor_Control.motor_y_init` | `0x73498` | `0x727ec` |
| `Motor_Control.motor_z_init` | `0x72638` | `0x7198c` |
| `Motor_Control.motor_z1_init` | `0x717d8` | `0x70b2c` |
| `Motor_Control.motor_e_init` | `0x70978` | `0x707e8` |
| `Motor_Control.verify_sys_param` | `0xc7298` | `0xc163c` |
| `Motor_Control.motor_init` | `0xc148c` | `0xacee8` |
| `Motor_Control.button_stall_pin_init` | `0x22a08` | `0x21758` |
| `Motor_Control.extruder_motor_err_state_query` | `0x707e0` | `0x6c1ac` |
| `Motor_Control.extruder_motor_err_clear` | `0x6c1a4` | |
| `Motor_Control.extruder_motor_retry` | `0x6ae14` | `0x6a9f8` |
| `Motor_Control._button_handler_x` | `0x6a7d8` | `0x6a4f4` |
| `Motor_Control._button_handler_y` | `0x6a2d4` | `0x69ff0` |
| `Motor_Control._button_handler_z` | `0x69dd0` | `0x69b4c` |
| `Motor_Control._button_handler_z1` | `0x6992c` | `0x696a8` |
| `Motor_Control._button_handler_e` | `0xd4d0c` | `0xd37b8` |
| `Motor_Control.check_protection_code` | `0xdec08` | `0xd4f30` |
| `Motor_Control.get_status` | `0x1e290` | `0x1df48` |
| `Motor_Control.validate_num_params` | `0x694fc` | `0x68c7c` |
| `Motor_Control.validate_data_params` | `0x68ad0` | `0x68268` |
| `Motor_Control.validate_id_params` | `0x680bc` | `0x67854` |
| `Motor_Control.validate_param_type_params` | `0x676ac` | `0x66ea8` |
| `Motor_Control.validate_param` | `0x66cfc` | `0x66740` |
| `Motor_Control.motor_reboot` | `0x6658c` | `0x65c3c` |
| `Motor_Control.motor_encoder_calibrate_official` | `0x65a88` | `0x64a80` |
| `Motor_Control.motor_elec_offset_calibrate_all` | `0x648d8` | `0x64494` |
| `Motor_Control.cmd_MOTOR_EXTRUDER_RETRY_PROCESS` | `0xab9ec` | `0xa5be0` |
| `Motor_Control.motor_elec_offset_calibrate` | `0x642e0` | `0x62a98` |
| `Motor_Control.motor_boot` | `0x628e4` | `0x61f88` |
| `Motor_Control.motor_read485_addr` | `0x61dd4` | `0x61050` |
| `Motor_Control.motor_set485_addr` | `0x60ea0` | `0x60578` |
| `Motor_Control.motor_control` | `0x603c4` | `0x5ec5c` |
| `Motor_Control.motor_check_protection_after_home` | `0x5eaa8` | `0x59c6c` |
| `Motor_Control.motor_auto_check_protection` | `0x59ab8` | `0x54f94` |
| `Motor_Control.motor_extruder_clear_err_warn_code` | `0x54f8c` | |
| `Motor_Control.motor_clear_err_warn_code` | `0xe0be0` | `0xdee38` |
| `Motor_Control.motor_get` | `0x53360` | `0x51524` |
| `Motor_Control._motor_flash_param` | `0x51190` | `0x4b878` |
| `Motor_Control.motor_flash_param` | `0xa5a2c` | `0xa4e2c` |
| `Motor_Control._motor_sys_param` | `0x4b508` | `0x43b30` |
| `Motor_Control.motor_sys_param` | `0xa4c78` | `0xa3cc0` |
| `Motor_Control.motor_version` | `0x4397c` | `0x41838` |
| `Motor_Control.motort_stall_mode` | `0xe254c` | `0xe0d94` |
| `Motor_Control.motor_uuid` | `0x4167c` | `0x40404` |
| `Motor_Control.motor_dev_uuid` | `0x40244` | `0x3e5e8` |
| `Motor_Control.motor_err_detail_data` | `0x3e428` | `0x3a3f0` |
| `Motor_Control._motor_pos_spd_sample_data` | `0x3a1b4` | `0x38290` |
| `Motor_Control.motor_cut_detail_data` | `0x380d0` | `0x35c0c` |
| `Motor_Control._motor_no_cut_detail_data` | `0xa3b04` | `0xa1bb0` |
| `Motor_Control.motor_check_cut_pos` | `0xed420` | `0xe270c` |
| `Motor_Control.check_motor_pin_io` | `0xf2250` | |
| `Motor_Control.check_motor_pin_io_restore` | `0x101c54` | |
| `Motor_Control.motor_read_all_pin_io_status` | `0x35a58` | `0x34a7c` |
| `Motor_Control.set_motor_pin_dir` | `0x348bc` | `0x33bb8` |
| `Motor_Control.set_motor_pin_normal` | `0x339f8` | `0x316a0` |
| `Motor_Control.set_z_stall_mode` | `0xf57cc` | |
| `Motor_Control.set_e_stall_mode` | `0x31698` | |
| `Motor_Control.motor_config_params_init` | `0xf6d68` | |
| `Motor_Control.check_and_retry` | `0xf83b0` | `0xf6d70` |
| `Motor_Control.motor_sys_param_init` | `0x2f94c` | `0x2c8e8` |
| `Motor_Control.motor_extruder_sys_param_init` | `0x2c544` | `0x29bd8` |
| `Motor_Control.result_to_value` | `0x299ac` | `0x28020` |
| `Motor_Control.set_motor_pin` | `0xfebe0` | |
| `Motor_Control.stats_query_string` | `0x1df40` | |
| `Motor_Control._run_script_stats` | `0x27c44` | `0x2771c` |
| `Motor_Control.stats` | `0xa19f8` | `0xa0c04` |
| `Motor_Control.stats_query_string.decorator` | `0x1b4d0` | `0x1b3a0` |
| `Motor_Control.stats_query_string.decorator.wrapper` | `0x1bc38` | `0x1b7f4` |
| `Motor_Control.motor_init.MotorFlashParam.__init__` | `0x101cc0` | `0x1e438` |
| `Motor_Control.motor_init.init_system_params` | `0xacee4` | `0xabb98` |
| `Motor_Control.verify_sys_param.parsing_response` | `0x215a8` | `0x203c0` |
| `Motor_Control.check_protection_code.get_gcmd` | `0x2329c` | `0x22bbc` |
| `Motor_Control._run_script_stats.run` | `0x2801c` | `0x27e7c` |
| `Motor_Control.check_motor_pin_io.resend_set_io` | `0xef0c4` | `0xed5dc` |
| `Motor_Control.check_motor_pin_io.resend_set_io.lambda3` | `0x23818` | `0x234d4` |
| `Motor_Control.check_motor_pin_io_restore.resend_set_io` | `0xf3d2c` | `0xf2258` |
| `Motor_Control.check_motor_pin_io_restore.resend_set_io.lambda4` | `0x23b60` | `0x2381c` |
| `Motor_Control.__init__.lambda` | `0xa0b08` | `0xa08dc` |
| `Motor_Control.set_motor_pin_dir.lambda5` | `0x23f30` | `0x23b64` |
| `Motor_Control.set_motor_pin_dir.lambda6` | `0x24300` | `0x23f34` |
| `Motor_Control.set_motor_pin_dir.lambda7` | `0x246d0` | `0x24304` |
| `Motor_Control.set_motor_pin_dir.lambda8` | `0x24aa0` | `0x246d4` |
| `Motor_Control.set_motor_pin_dir.lambda9` | `0x24e70` | `0x24aa4` |
| `Motor_Control.set_motor_pin_dir.lambda10` | `0x25240` | `0x24e74` |
| `Motor_Control.set_motor_pin_dir.lambda11` | `0x25610` | `0x25244` |
| `Motor_Control.set_motor_pin_dir.lambda12` | `0x259e0` | `0x25614` |
| `Motor_Control.set_motor_pin_normal.lambda13` | `0x25cfc` | `0x259e4` |
| `Motor_Control.set_motor_pin_normal.lambda14` | `0x26018` | `0x25d00` |
| `Motor_Control.set_motor_pin_normal.lambda15` | `0x26334` | `0x2601c` |
| `Motor_Control.set_motor_pin_normal.lambda16` | `0x26650` | `0x26338` |
| `Motor_Control.set_motor_pin_normal.lambda17` | `0x2696c` | `0x26654` |
| `Motor_Control.set_motor_pin_normal.lambda18` | `0x26c88` | `0x26970` |
| `Motor_Control.set_motor_pin_normal.lambda19` | `0x26fa4` | `0x26c8c` |
| `Motor_Control.set_motor_pin_normal.lambda20` | `0x272c0` | `0x26fa8` |
| `Motor_Control.data_pack.genexpr` | | `0x1ecd0` |
| `Motor_Control.data_pack_extruder.genexpr` | | `0x1edc4` |

All 89 methods of the surface are in the map.

## What the surface does not show

- The `MotorFlashParam` defaults and how a config string becomes `value`
  (`'100'` -> `100`, an `int` for a `float` parameter).
- What `get_status` derives `cut['state']` from (truthiness of `cut_present`,
  or a comparison).
- Writes into `box.box_action` (and `.cut`, `.boxcfg`) objects.
- Whether `enable_pin_pa9` collides with `[stepper_x] enable_pin: !PA9` in
  stock `pins.py`.
- Argument expressions at the `msgblock_485_crc8` call.
- Motion relevance: pins, stall modes, `MOTOR_CONTROL`, `force_stop` and the
  extruder retry path all command or gate motion. Wall rule: decode only,
  nothing asserted without live confirmation.
