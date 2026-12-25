# prtouch_v3_wrapper: surface

You need this page when you write a replacement for `prtouch_v3_wrapper`: its classes, options and commands, as the compiled
file shows them. What the module does is on [Nozzle probe](../docs/probe.md).

Stock `1.1.7.0`, `extras/prtouch_v3_wrapper.cpython-39.so`. Claims marked *inference* are not established and must not be cited as stock behaviour.

The strain-gauge Z probe and Z endstop. Its homing, probing and mesh paths move the toolhead. Wall rule: decode only, nothing asserted verified without live confirmation.

## Artifacts

| File | Holds |
|------|-------|
| `prtouch_v3_wrapper.surface.txt` | classes, signatures, module constants, the names its star imports pull in (`tests/harness/surface.py`) |
| `prtouch_v3_wrapper.init.txt` | `PRTouchEndstopWrapper(config)` with the required overrides only: calls in order (with the nested `PrtouchStep`, `PrtouchPres`, `PrtouchApax`), attributes, `get_status` (`tests/harness/init_probe.py`) |
| `prtouch_v3_wrapper.init.pres_use_hx711-True.txt` | same, HX711 strain-gauge front end |
| `prtouch_v3_wrapper.init.pres_adc0_pin-set.txt` | same, ADC front end (`pres_adc0_pin=nozzle_mcu:PA0`, an exploration value; no stock config sets it) |
| `prtouch_v3_wrapper.init.tmc2209_stepper_z-section.txt` | same, with a `[tmc2209 stepper_z]` section present |
| `prtouch_v3_wrapper.init.tmc2209_extruder-section.txt` | same, with a `[tmc2209 extruder]` section present |
| `prtouch_v3_wrapper.init.prth_nag_zend-set.txt` | same, `prth_nag_zend=PA0` (an exploration value; no stock config sets it) |
| this file | commands, gate tree, the probe and endstop interface klippy uses, contract, entry map |

## Commands

Run from the repo root, bash:

```bash
GCC='GCC compiler not found. Skipping compilation.'
M=prtouch_v3_wrapper; D=tests/recorded
REQ=('step_swap_pin=!PC7' 'pres_cs0_pin=nozzle_mcu:PB13, nozzle_mcu:PB14'
     'pres_swap_pin=nozzle_mcu:PA15' '[extruder]step_pin=nozzle_mcu:PB5')
tests/harness/run.sh tests/harness/surface.py $M | grep -vxF "$GCC" > $D/$M.surface.txt
tests/harness/run.sh tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" | grep -vxF "$GCC" > $D/$M.init.txt
tests/harness/run.sh tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" pres_use_hx711=True | grep -vxF "$GCC" > $D/$M.init.pres_use_hx711-True.txt
tests/harness/run.sh tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" pres_adc0_pin=nozzle_mcu:PA0 | grep -vxF "$GCC" > $D/$M.init.pres_adc0_pin-set.txt
tests/harness/run.sh tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" '[tmc2209 stepper_z]uart_pin=PA0' | grep -vxF "$GCC" > $D/$M.init.tmc2209_stepper_z-section.txt
tests/harness/run.sh tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" '[tmc2209 extruder]uart_pin=PA0' | grep -vxF "$GCC" > $D/$M.init.tmc2209_extruder-section.txt
tests/harness/run.sh tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" prth_nag_zend=PA0 | grep -vxF "$GCC" > $D/$M.init.prth_nag_zend-set.txt

OUT=~/k2-notes/surface; B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/$M.cpython-39.so; mkdir -p $OUT/ghidra
python3 tools/decompile/cython_tables.py $B > $OUT/prtouch.tables
/opt/ghidra/support/analyzeHeadless $OUT/ghidra prtouch -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonRefs.java $OUT/prtouch.tables $OUT/prtouch.refs -deleteProject
```

- Stderr was empty for every capture, and two consecutive runs of each were
  byte-identical. Ghidra logged no error.
- Required overrides, each stock's `key335 ... must be specified` without it.
  Values come from `config/F008_CR0CN240319C13/printer.cfg`, the directory
  `/etc/init.d/klipper:108-110` selects (unconfirmed until live). A used
  unit's config has the same values on the same lines:

  | override | stock line | read by |
  |----------|------------|---------|
  | `step_swap_pin=!PC7` | `:333` | `PRTouchEndstopWrapper` and `PrtouchStep`: `config.get('step_swap_pin')` |
  | `pres_swap_pin=nozzle_mcu:PA15` | `:334` | `PrtouchPres`: `config.get('pres_swap_pin')` |
  | `pres_cs0_pin=nozzle_mcu:PB13, nozzle_mcu:PB14` | `:339` | `PrtouchPres`; without any `pres_adc<n>_pin` / `pres_cs<n>_pin` stock fails (gate tree) |
  | `[extruder]step_pin=nozzle_mcu:PB5` | `:130` | `PrtouchApax` via `getsection('extruder')` |

- The rest of the board's `[prtouch_v3]` (`printer.cfg:324-355`) is not passed:
  values only, no gate.
- The stock file comments out `regional_prtouch_switch` and
  `regional_prtouch_percentage` (`printer.cfg:348-349`). A used unit may set
  `regional_prtouch_switch: True` (the compiled default) and
  `regional_prtouch_percentage: 0.8` (compiled default `-1`) on the same lines.
  Both are values in `__init__`; no gate.
- `pins` is stock's `pins.PrinterPins` over recording stubs for the chips `mcu`
  and `nozzle_mcu`. With stub pin results, the chip comparison in
  `PrtouchApax.__init__` failed and the four APAX commands went unregistered. On
  the board both pins are on `nozzle_mcu`, and the capture now takes that branch
  (stub audit below).

## `__init__` (evidence: `init.txt`)

`PrtouchPres`, `PrtouchStep` and `PrtouchApax` are `not driven, needs prtouch`.
`PRTouchEndstopWrapper(config)` builds them. In call order:

1. `config.get_printer()`, `config.get_prefix_sections('prtouch')`,
   `lookup_object('pins')`, `get('step_swap_pin')`. Then the inherited stock
   `mcu.MCU_endstop.__init__` on the parsed pin (chip `mcu`, `PC7`,
   `invert 1`): `mcu.create_oid()`,
   `register_config_callback(PRTouchEndstopWrapper._build_config)`, and an
   `MCU_trsync` (its own oid, command queue, config callback,
   `klippy:shutdown` handler). The attributes `_mcu _pin _pullup _invert _oid
   _home_cmd _query_cmd _trigger_completion _rest_ticks _trdispatch _trsyncs`
   are stock `MCU_endstop`'s.
2. `PrtouchStep(config, self)`: `getfloat('speed', default=1.0, above=0.0)`,
   `getsection('bed_mesh').getfloat('speed', default=100)`,
   `has_section('tmc2209 stepper_z')`, `getfloat('step_stp_base', default=1|2)`,
   the swap pin again, `mcu.register_config_callback(PrtouchStep.build_config)`.
3. `PrtouchPres(config, self)`:
   - `pres_adc0_pin`..`pres_adc3_pin` and `pres_cs0_pin`..`pres_cs3_pin`, then
     `pres_swap_pin`, 12 sensor values, and `nozzle_mcu.create_oid()`;
   - `nozzle_mcu.register_config_callback(PrtouchPres._build_config)`;
   - `nozzle_mcu.register_response(PrtouchPres._handle_resault,
     'resault_prtouch_pres', oid)`;
   - commands `TEST_PRES`, `READ_PRES`, `TEST_PRES_AMPLITUDE`.
4. `PrtouchApax(config, self)`:
   - 12 `apax_*` reads plus `pres_cfg_regs` and `bed_mesh speed`,
     `has_section('tmc2209 extruder')`,
     `nozzle_mcu.register_config_callback(PrtouchApax._build_config)`;
   - `register_response(PrtouchApax._handle_resault, 'resault_prtouch_apax',
     oid)`;
   - `getsection('extruder').get('step_pin')`, then a chip comparison.
     When equal: `WAVE_APAX`, `AUTO_APAX`, `TEST_APAX`, `PRES_CHECK`.
5. `lookup_object('webhooks')`. Then 56 `[prtouch_v3]` reads plus
   `bed_mesh horizontal_move_z`, `bed_mesh speed` and `printer max_z_accel`.
   The full list with compiled defaults and bounds is in `init.txt`.
6. Event handlers: `homing:homing_move_begin` / `_end`,
   `homing:home_rails_begin` / `_end` -> `_handle_*`;
   `stepper_enable:motor_off` -> `_handle_motor_off`.
7. Webhook `platform_board_state_get` -> `platform_board_state_get`.
8. 11 commands, all with `desc` except `TEST_PRTOUCH` and
   `SET_CUMULATIVE_HEATING_TIME` (`desc=None`): `SET_TEMP_NOT_LINEAR`,
   `TEST_BED_MESH_CAL`, `TEST_REPROBE`, `TEST_SWAP`, `NOZZLE_CLEAR`,
   `SAFE_MOVE_Z`, `TEST_PRTOUCH`, `NEXT_HOMEZ_NACCU`, `BED_MESH_CAL_LOOP`,
   `PRTOUCH_PLATFORM_DET`, `SET_CUMULATIVE_HEATING_TIME`.
9. `klippy:ready` -> `register_chamber_temp_comp`.

Not traced, static: `_build_config` (an MCU config callback, run at connect)
references `register_command` with `BED_MESH_CALIBRATE` and
`BED_MESH_PROFILE`. *Inference*: it takes those two over from `bed_mesh`.

Totals at init: 18 commands (20 with `_build_config`), 1 webhook, 6 event
handlers plus `MCU_trsync`'s.

Instance attributes worth naming:

- `get_position_endstop`, `get_z_compensation_value` and `str_round` are
  lambdas set in `__init__` (`__init__.<locals>.<lambda>`), not methods. The
  first two are the interface below.
- `step`, `pres` and `apax` are the helper objects.
- `ppins` is the real `PrinterPins`.
- `msg_show`, `dbg_ippt`, and the config values.
- Odd mappings: `chamber_comp_inc` comes from a second `chamber_temp_max` read
  (next section); `reg_prtouch_percentage` from `regional_prtouch_percentage`,
  default `-1`, below its own `minval=0.0`.

## `get_status` (evidence: `init*.txt`)

`get_status(self, eventtime)`, no collaborator call. Identical in all five
captures, and equal to the `prtouch_state` attribute:

| key | type | value |
|-----|------|-------|
| `on_turb` | `bool` | `False` |
| `pres_state` | `bool` | `True` |
| `pres_data` | `list` | 20 x `0` |
| `g28_nacc` | `bool` | `False` |

## Gate tree

Every read of the default capture was examined: the 9 booleans flipped, the
`None`-default keys set (the board's value where it has one, otherwise a test
value), and each `has_section` target added (single runs). Only the sensor
pins, `prth_nag_zend` and the chip comparison gate further calls in `__init__`.
Several keys select compiled defaults of later reads:

- `pres_use_hx711` (`getboolean`, default `False`), `True`
  (`init.pres_use_hx711-True.txt`): the defaults of `pres_acq_tkms` and
  `pres_ded_tkms` become `12.0` (from `0.78125` and `128.0`).
- `pres_adc0_pin` set (`init.pres_adc0_pin-set.txt`): `pres_acq_tkms` defaults
  to `1.0`, `pres_tri_hold` to `(3, 3072, 0)`, `apax_acq_tkms` to `1.0`;
  `adc_pins` is filled and `use_adcx` is `True`. *Inference*: an ADC pin wins
  over CS1237 pins when both are set (both are set here).
- `[tmc2209 stepper_z]` present: `step_stp_base` defaults to `2`.
  `[tmc2209 extruder]` present: `apax_stp_base` defaults to `2`. The stock
  board has neither section.
- No `pres_adc<n>_pin` and no `pres_cs<n>_pin` (the `init.txt` command without
  `pres_cs0_pin`): `PrtouchPres` logs `[PRES] {'msg': 'Shutdown due to The GPIO
  port of the ADC or CS1237 must be specified.', 'values': []}`, then reports
  through `PRTouchEndstopWrapper.check_reise` -> `print_msg`. That raises,
  word for word: `File "klippy/extras/prtouch_v3_wrapper.py", line 50, in
  extras.prtouch_v3_wrapper.PrtouchPres.__init__`, `line 1268, in ...check_reise`,
  `line 1250, in ...print_msg`, `AttributeError: 'PRTouchEndstopWrapper' object
  has no attribute 'msg_show'`. `msg_show` is only set later (step 5,
  `prth_msg_show`). (`notes/issues/prtouch_v3_wrapper.md`.)
- `chamber_temp_max` is read twice: `getfloat(default=35.0, minval=0.0,
  maxval=50.0)` into `chamber_temp_max`, then `getfloat(default=1.0,
  minval=0.0, maxval=5.0)` into `chamber_comp_inc`. Setting it to `35` stops
  with `key253 ... chamber_temp_max: prtouch_v3 must have maximumof 5.0`
  (single run). *Inference*: the second read was meant to be
  `chamber_comp_inc`.
- `prth_nag_zend` (`get`, default `None`), set (`init.prth_nag_zend-set.txt`):
  stock builds three `mcu.MCU_endstop` objects on the parsed pin, each with its
  `MCU_trsync`, into `nag_zend` (a list of 3). Why three is in the decode.
- Values only in `__init__` (single runs): `pres_cs1_pin`,
  `prth_dbg_ippt=127.0.0.1:9999`, `prth_gas_calr=1`,
  `temp_non_linaer_b_list=1,2`, `prth_min_fans`, `prth_max_chps`,
  `regional_prtouch_percentage`, `need_steady_regional`, both
  `bed_mesh_fall_comp_*`, `cumulative_heating_time`, `temp_non_linaer_a_list`,
  and all 9 booleans except `pres_use_hx711`.

Stub audit: every capture (all six) has exactly one stub-dependent line,
`mcu nozzle_mcu == <mcu nozzle_mcu> -> True` (the APAX chip comparison). On the
stock board, the extruder step pin (`printer.cfg:130`) and the
pressure pins (`:334`, `:339`) are all on `nozzle_mcu`, so the real board takes
the same branch.

## The probe and endstop interface (what stock klippy calls on it)

`extras/prtouch_v3.py:15-17` builds one `PRTouchEndstopWrapper` and registers
it three times:

- as `prtouch_v3` (the loader's return value);
- as `axis_twist_compensation` (`add_object`);
- inside `probe` (`add_object('probe', probes.PrinterProbe(config, prtouch))`).

`PrinterProbe` then also reads its own keys from the same `[prtouch_v3]`
section (`probe.py:17-60`: `speed`, `lift_speed`, `x_offset`, `y_offset`,
`z_offset` (required), `samples`, `sample_retract_dist`, `samples_result`,
`samples_tolerance`, `samples_tolerance_retries`), and registers the chip
`probe` (`:38`). `stepper_z`'s `endstop_pin: probe:z_virtual_endstop`
(`printer.cfg:91`) resolves through `PrinterProbe.setup_pin` (`probe.py:105-110`)
to this object.

| caller | member used | defined where |
|--------|-------------|---------------|
| `probe.py:80-84` (homing move begin/end) | membership in `hmove.get_mcu_endstops()`, `probe_prepare(hmove)`, `probe_finish(hmove)` | wrapper methods |
| `probe.py:99`, `:104` | `multi_probe_begin()`, `multi_probe_end()` | wrapper methods |
| `probe.py:136` | passed to `phoming.probing_move(mcu_probe, pos, speed)` | - |
| `probe.py:223` | `query_endstop(print_time)` | inherited, `mcu.MCU_endstop` |
| `probe.py:124-126` | `get_suspended_det_status()` (via `lookup_object('prtouch_v3')`) | wrapper method |
| `probe.py:143-148` | `get_z_compensation_value(pos)` (as `axis_twist_compensation`) | instance lambda |
| `stepper.py:315` | `get_position_endstop()` | instance lambda |
| `stepper.py:422` | `add_stepper(stepper)` | inherited, `MCU_endstop` |
| `homing.py:60`, `:94`, `:218` | `get_steppers()` | inherited, `MCU_endstop` |
| `homing.py:101`, `:122` | `home_start(...)`, `home_wait(...)` | inherited, `MCU_endstop` |
| `homing.py:46-47`, `:134`, `:268` | writes `z_full_movement_flag` | instance attribute |
| `homing.py:119-120` | `get_suspended_det_status()` | wrapper method |
| `gcode_move.py:78-81` | reads `bed_mesh.fade_target` (its `bed_mesh` attribute, `None` until `_build_config`) | instance attribute |

- `probe.py:460-461` calls `mcu_probe.run_to_next(nextpos)` only when
  `probe_type == "prtouch_v2"`. This wrapper has no `run_to_next`.
- Stock's own `homing:*` handlers in `probe.py` and this wrapper's
  `_handle_homing_*` both run on the same events.
- `custom_macro.py`, `dirzctl.py` and `hx711s.py` look up `prtouch` or
  `prtouch_v2`, not this object.

## Cross-module contract

Objects it looks up (method slots intersected with the stock object names, as
in `motor_control_wrapper.surface.md`; *inference* except `pins`, `webhooks`,
`gcode`, traced):

| method | names |
|--------|-------|
| `__init__` | `pins`, `webhooks`, `gcode` (trace); attribute-name strings `bed_mesh heater_fan print_stats probe toolhead` |
| `_build_config` (MCU config callback) | `bed_mesh`, `extruder`, `gcode`, `heater_bed`, `heater_fan ` + name, `print_stats`, `probe`, `temperature_sensor chamber_temp`, `toolhead` |
| `cmd_BED_MESH_CALIBRATE` | `bed_mesh gcode gcode_move heater_bed manual_probe probe toolhead virtual_sdcard` |
| `cmd_BED_MESH_CALIBRATE.get_regional_cal_data` | `bed_mesh`, `gcode` |
| `cmd_SAFE_MOVE_Z.syn_probe` | `gcode homing probe toolhead` |
| `PrtouchApax._build_config` | `extruder`, `extruder_stepper`, `mcu`, `toolhead` |
| `PrtouchApax.cmd_AUTO_APAX` | `configfile extruder extruder_stepper gcode_move mcu toolhead`, `prtouch default` |
| `PrtouchApax.cmd_TEST_APAX` | `extruder`, `extruder_stepper` |

Events: it handles the 5 above plus `klippy:ready`, and sends none (no function
references `send_event`). MCU messages it registers on `nozzle_mcu`:
`resault_prtouch_pres`, `resault_prtouch_apax` (sic).

Debug side channel: `print_msg` references `socket` and `sendto`. The blob
interns `AF_INET`, `SOCK_DGRAM`, `prth_dbg_ippt` and `dbg_ippt`.
*Inference*: with `prth_dbg_ippt` set, messages also go out as UDP datagrams.

Consumers:

| Consumer | Uses | Evidence |
|----------|------|----------|
| `extras/prtouch_v3.py:11-18` | builds it, registers it as `axis_twist_compensation` and inside `probe` | source |
| `probe.py`, `stepper.py`, `homing.py`, `gcode_move.py` | the interface table above | source |
| `extras/virtual_sdcard.py:544` | `has_section("prtouch_v3")` gates a forced bed-mesh run at print start | source |
| `F008_CR0CN240319C13/gcode_macro.cfg:516-1221` | `NOZZLE_CLEAR` (5x), `NEXT_HOMEZ_NACCU` (5x), `TEST_REPROBE C=` (`:1167`) | source |
| `F008_CR0CN240319C13/sensorless.cfg:201`, `:203` | `PRES_CHECK RUN=1` / `RUN=0` (needs the APAX branch) | source |
| `/usr/bin/master-server` | webhook `platform_board_state_get`; status keys `on_turb`, `pres_state`, `pres_data`; `NEXT_HOMEZ_NACCU`, `NOZZLE_CLEAR`, `SAFE_MOVE_Z`; object names `prtouch_v3`, `prtouch_v2`, `prtouch` | string hits |
| `/usr/bin/display-server` | `NOZZLE_CLEAR`, `TEST_PRES_AMPLITUDE` | string hits |

- Sweep: `command grep -rla` over the rootfs for the 18 init-time command
  names, the webhook, the 4 status keys and `prtouch*`. The other K1/K1C/K1 Max config
  directories also mention `prtouch` but are other printers.
- `sensorless.cfg:201-203` needs `PRES_CHECK`, which exists only on the APAX
  branch. That is why that branch matters for the board.

## Cross-blob names

From the method of `motor_control_wrapper.surface.md`:

- prtouch x mcw: `err_code`.
- prtouch x box: `RUN` (a gcode parameter name).
- none with s485, rack or mymovie.

The module's namespace also holds `mymovie` and much of klippy's core through
star imports (`surface.txt`), not as uses.

## Method entry points (Ghidra, image base 0)

Same derivation as `motor_control_wrapper.surface.md`. The four Cython
generator-runtime entries are left out. All 62 surface methods are in the map,
together with the nested functions (`cmd_BED_MESH_CALIBRATE.cal_bst_probe_z`,
`.probe_abnormal_retry`, `.get_regional_cal_data`, `cmd_SAFE_MOVE_Z.syn_probe`,
`probe_outlier_check.exten_matx`) and 11 lambdas and genexprs.

| Method | pw | impl |
|--------|----|------|
| `PrtouchPres.__init__` | `0xf7544` | `0xf2970` |
| `PrtouchPres._build_config` | `0x3adc4` |  |
| `PrtouchPres._handle_resault` | `0x38938` | `0x35720` |
| `PrtouchPres.get_bst_time` | `0x10a240` | `0xfd360` |
| `PrtouchPres.cmd_READ_PRES` | `0x9f3f8` | `0x9bcf8` |
| `PrtouchPres.cmd_TEST_PRES_AMPLITUDE` | `0xa4dcc` | `0x9f5a4` |
| `PrtouchPres.cmd_TEST_PRES` | `0xa69f8` | `0xa4f74` |
| `PrtouchStep.__init__` | `0x9b98c` | `0x9a7ec` |
| `PrtouchStep.build_config` | `0xa8dc8` |  |
| `PrtouchStep.get_bst_zoft` | `0x34d08` | `0x32134` |
| `PrtouchApax.__init__` | `0xfbb94` | `0xf7768` |
| `PrtouchApax._build_config` | `0x9a7e4` |  |
| `PrtouchApax._handle_resault` | `0x31f84` | `0x2ac20` |
| `PrtouchApax.cmd_PRES_CHECK` | `0xabcfc` | `0xa8dd0` |
| `PrtouchApax.cmd_WAVE_APAX` | `0xaed0c` | `0xabeac` |
| `PrtouchApax.cmd_AUTO_APAX` | `0x12b894` | `0x10a248` |
| `PrtouchApax.cmd_TEST_APAX` | `0x2aa70` | `0x29b68` |
| `PRTouchEndstopWrapper.__init__` | `0x99a34` | `0x8835c` |
| `PRTouchEndstopWrapper._build_config` | `0x88354` |  |
| `PRTouchEndstopWrapper._handle_homing_move_begin` | `0x1ba08` | `0x1b5b8` |
| `PRTouchEndstopWrapper._handle_homing_move_end` | `0x86b50` | `0x83034` |
| `PRTouchEndstopWrapper._handle_home_rails_begin` | `0x82e14` | `0x819d4` |
| `PRTouchEndstopWrapper._handle_home_rails_end` | `0x817ac` | `0x810f0` |
| `PRTouchEndstopWrapper._handle_motor_off` | `0x1c298` | `0x1ac98` |
| `PRTouchEndstopWrapper.multi_probe_begin` | `0x295f0` |  |
| `PRTouchEndstopWrapper.probe_prepare` | `0xb0174` | `0xaeeb8` |
| `PRTouchEndstopWrapper.probe_finish` | `0x80f48` | `0x7f660` |
| `PRTouchEndstopWrapper.probe_outlier_check` | `0xcd838` | `0xb26f0` |
| `PRTouchEndstopWrapper.multi_probe_end` | `0x7f658` |  |
| `PRTouchEndstopWrapper.disturb_ctl` | `0x276a8` | `0x26bcc` |
| `PRTouchEndstopWrapper.register_chamber_temp_comp` | `0x7e398` |  |
| `PRTouchEndstopWrapper._handle_check_chamber_temp_comp` | `0xb0f28` | `0xb05f8` |
| `PRTouchEndstopWrapper.get_status` | `0x26a24` | `0x26838` |
| `PRTouchEndstopWrapper.unzip_data` | `0xfd070` | `0xfc190` |
| `PRTouchEndstopWrapper.get_temperature_compensate` | `0x1e1dc` | `0x1dc48` |
| `PRTouchEndstopWrapper.get_temp_compensate` | `0x1bebc` | `0x1af78` |
| `PRTouchEndstopWrapper.run_script_from_command` | `0x2660c` | `0x26228` |
| `PRTouchEndstopWrapper.delay_s` | `0x7dc68` | `0x7d714` |
| `PRTouchEndstopWrapper.print_msg` | `0x7d474` | `0x7c1b0` |
| `PRTouchEndstopWrapper.check_reise` | `0x12ba8c` | `0x25b90` |
| `PRTouchEndstopWrapper.wait_moves` | `0x25b88` |  |
| `PRTouchEndstopWrapper.gcode_move` | `0x7beb0` | `0x7b314` |
| `PRTouchEndstopWrapper.calc_z` | `0x252c0` | `0x243d8` |
| `PRTouchEndstopWrapper.get_z_now_comp` | `0x243d0` |  |
| `PRTouchEndstopWrapper.prec_get_zeor_z` | `0x7b168` | `0x754f8` |
| `PRTouchEndstopWrapper.cmd_SET_TEMP_NOT_LINEAR` | `0x1ffb4` | `0x1e788` |
| `PRTouchEndstopWrapper.cmd_TEST_BED_MESH_CAL` | `0x75348` | `0x73d8c` |
| `PRTouchEndstopWrapper.cmd_TEST_REPROBE` | `0x73be0` | `0x6a2b0` |
| `PRTouchEndstopWrapper.cmd_TEST_SWAP` | `0x22dfc` | `0x21f50` |
| `PRTouchEndstopWrapper.platform_board_state_get` | `0x21da4` | `0x21a68` |
| `PRTouchEndstopWrapper.get_suspended_det_status` | `0x1ac90` |  |
| `PRTouchEndstopWrapper.cmd_PRTOUCH_PLATFORM_DET` | `0x6a108` | `0x63150` |
| `PRTouchEndstopWrapper.cmd_NOZZLE_CLEAR` | `0x62fa0` | `0x55888` |
| `PRTouchEndstopWrapper.cmd_SAFE_MOVE_Z` | `0xb2310` | `0xb10d8` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE` | `0xf25e4` | `0xcdc1c` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_PROFILE` | `0x46f08` | `0x46a58` |
| `PRTouchEndstopWrapper.cmd_TEST_PRTOUCH` | `0x468a4` | `0x45cd4` |
| `PRTouchEndstopWrapper.cmd_NEXT_HOMEZ_NACCU` | `0x1c0e4` | `0x1ada4` |
| `PRTouchEndstopWrapper.cmd_SET_CUMULATIVE_HEATING_TIME` | `0x218ac` | `0x206a4` |
| `PRTouchEndstopWrapper.bed_mesh_fall_comp_axis` | `0x45aa8` | `0x44250` |
| `PRTouchEndstopWrapper.bed_mesh_fall_comp_diagonal` | `0x44024` | `0x416f0` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CAL_LOOP` | `0x41534` | `0x3aec4` |
| `PRTouchEndstopWrapper.probe_outlier_check.exten_matx.lambda7` | `0x1bbb0` | `0x1b408` |
| `PrtouchStep.get_bst_zoft.lambda2` | `0x1dc44` | `0x1db10` |
| `PrtouchPres._handle_resault.lambda` | `0x3571c` | `0x35444` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.probe_abnormal_retry.lambda9` | `0x1e680` | `0x1e590` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.probe_abnormal_retry.lambda10` | `0x1e58c` | `0x1e49c` |
| `PRTouchEndstopWrapper.__init__.lambda3` | `0x1b850` | `0x18f14` |
| `PRTouchEndstopWrapper.__init__.lambda4` | `0x1ada0` | `0x1ad18` |
| `PRTouchEndstopWrapper.__init__.lambda5` | `0x18c28` | `0x18ba0` |
| `PRTouchEndstopWrapper.__init__.lambda6` | `0x299bc` | `0x295f8` |
| `PrtouchPres.cmd_READ_PRES.lambda1` | `0x35290` | `0x34eb8` |
| `PRTouchEndstopWrapper.cmd_SAFE_MOVE_Z.syn_probe` | `0x55884` | `0x50b3c` |
| `PRTouchEndstopWrapper.probe_outlier_check.exten_matx` | `0x29188` | `0x27858` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.cal_bst_probe_z` | `0x1c440` | `0x1aba8` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.probe_abnormal_retry` | `0x50984` | `0x4e430` |
| `PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE.get_regional_cal_data` | `0x4e42c` | `0x470c0` |
| `PRTouchEndstopWrapper.probe_outlier_check.genexpr` |  | `0x1ca70` |

## What the surface does not show

- `_build_config`: the `BED_MESH_CALIBRATE` / `BED_MESH_PROFILE` takeover and
  the MCU command set on `mcu` and `nozzle_mcu`.
- The `resault_prtouch_pres` / `resault_prtouch_apax` message formats (MCU
  firmware contract).
- What the booleans (`enable_accu_g28`, `regional_prtouch_switch`,
  `high_low_temp_leveling`, ...) gate after init.
- The UDP debug output (`prth_dbg_ippt`).
- Motion: all of it. Homing, probing, `SAFE_MOVE_Z`, `NOZZLE_CLEAR` and the mesh
  move the toolhead; `get_position_endstop` and the endstop methods define Z
  zero. Wall rule.
