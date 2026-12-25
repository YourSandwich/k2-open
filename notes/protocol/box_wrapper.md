# The CFS box (`box_wrapper`)

You need this page when you replace `box_wrapper` or write a host of your own for the CFS. Begin with the short pages:
[CFS](../../docs/cfs/README.md), [`box_wrapper`](../../docs/cfs/box_wrapper.md), [CFS protocol](../../docs/cfs/protocol.md).

How the stock K2 Plus host (firmware `1.1.8.0`) drives the CFS material boxes on the RS485 bus. The doc covers
configuration, the box state and its files, the box protocol as this module uses it, the load, unload, cut, flush and
refill flows, the G-code commands, webhooks and events, and the safety-relevant behaviour. Source of truth: the
closed `extras/box_wrapper.cpython-39.so`, loaded by stock `extras/box.py` as `MultiColorMeterialBoxWrapper(config)`.

Everything here is confirmed off-hardware unless it is listed under "Needs live confirmation". Evidence is cited as follows:
- "g1" to "g5" with a method and a line are the decode files `notes/box_wrapper.decode.g1.md` to
  `box_wrapper.decode.g5.md`; the lines are stock's source lines, not those of the module here;
- "index" is `notes/box_wrapper.decode.md`;
- "S `<name>`" is a scenario of `tests/klipper/box_wrapper_scenarios_g1.py` to `box_wrapper_scenarios_g5.py`, whose stock
  record is in `tests/recorded/box_wrapper.drive.g1.txt` to `box_wrapper.drive.g5.txt`;
- "surface" is `notes/box_wrapper.surface.md`; "init N" is line N of `tests/recorded/box_wrapper.init.txt`.

The chapters on G-code commands cite the scenarios of `box_wrapper.drive.g5.txt` in short: the class prefix
`MultiColorMeterialBoxWrapper.` is sometimes left out, and a bare `/<case>` belongs to the
scenario family cited just before it. A callee described in the lower-half chapters is named
there as "(lower half, see the CFS flows chapter)".

The RS485 transport below this module is `notes/protocol/serial_485_wrapper.md`. Stock defects
are listed in `notes/issues/box_wrapper.md`; the ones a caller can hit are summarised below.

**Motion.** Every path that moves an axis, extrudes, changes a heater or fan, or sends a box a
motor or mode frame was decoded and driven against recording stubs only. This document says what
stock sends and when. Whether the hardware then does what the names suggest needs live
confirmation for every such path (section "Motion and safety").

**Versions.** This is the one module that changed between `1.1.7.0` and `1.1.8.0`; `1.1.8.2` ships the file of `1.1.8.0`. The decode and its line numbers were
made on `1.1.7.0`; the chapters below describe `1.1.8.0`. Its four changes (index, "1.1.8.0 delta"):
- the heartbeat polls the box that is printing first ("The heartbeat");
- after a failed load outside a print, the boxes get TIGHTEN_UP ENABLE again ("Loading");
- a resume with nothing to recover puts an idle box back into PRINT ("`error_resume_process`");
- a slot with an unknown vender and no type or colour is left out of the same-material list ("Box and slot state").

## Objects

`MultiColorMeterialBoxWrapper` (the `box` object) builds, in this order (g5 `__init__`
4031-4033):
- `parse`, a `ParseData`: the frame parsers (g1);
- `box_state`, a `BoxState`: the in-memory box and slot data, the slot maps and
  `tn_data.json` (g2);
- `box_action`, a `BoxAction`: the transport, the CFS flows and the helpers (g3, g4).

`BoxAction.__init__` builds its own `box_save` (`BoxSave`: the saved fan, speed limits, `move_z`,
the error state, `last_cmd`), `parse`, `boxcfg` (`BoxCfg`: the `[box]` options) and `cut`
(`CutSensor`: the cutter switch). It keeps the wrapper's `box_state`, four `dry_running_info`
(`DryRunInfo` for boxes 1-4) and two `rgb_t` buffers for the flush calculation (g4 `__init__`
1190-1235; the attribute order is `init.txt:405-583`).

The wrapper's class attribute `error` is `BoxError` (g1 module level, line 4022). The module's
own exception class is `error` (below, "Errors").

The surface (classes, signatures, constants, the 290 methods) is `notes/
box_wrapper.surface.txt`. Module-level imports bind `addr_manager_table_mb`, `DEV_TYPE_MB` and
`DEV_TYPE_CFS_PRO` from `extras.auto_addr_wrapper`. `addr_manager_table_mb` is the one list
object `auto_addr_wrapper` binds, shared by both modules (g1 module level, lines 7 and 13).

## Configuration

The stock board's `[box]`, from `config/F008_CR0CN240319C13/box.cfg:10-42` (comments left out):

```
[box]
bus:serial485
filament_sensor:filament_sensor
pre_cut_pos_x: 10
pre_cut_pos_y: 200
#cut_pos_x: -6.5
cut_pos_y: 200
Tn_retrude: -10
Tn_retrude_velocity: 600
Tn_extrude_temp: 220
Tn_extrude: 140
Tn_extrude_velocity: 360
buffer_empty_len: 30
clean_left_pos_x: 135
clean_left_pos_y: 378
clean_right_pos_x: 160
clean_right_pos_y: 378
clean_velocity: 12000
box_need_clean_length:70
cut_velocity: 30000
extrude_pos_x: 133
extrude_pos_y: 378
has_extrude_pos: 1
safe_pos_y: 345
safe_pos_x: 225
clean_pos_left_x: 160
clean_pos_right_x:170
clean_pos_middle_y:374
pre_cut_cal_pos_x:-5
check_cut_pos_x_max: -5.5
check_cut_pos_x_min: -9.5
switch_pin:!nozzle_mcu:PB9
version: 1
```

Every option is read in `BoxCfg.__init__` (g2 464-558), except `switch_pin`, which
`BoxAction.__init__` reads with `config.get('switch_pin', None)` and hands to `CutSensor` (g4
`__init__` 1198-1199). The reads, in order, with their defaults and limits, are `init.txt` and
`init.has_extrude_pos-1.txt`. The `stepper_x`, `stepper_y`, `extruder` and `printer` values
named below are read from those sections at construction (g2 473-478).

| Key | Type | Default | Limits | Notes |
|-----|------|---------|--------|-------|
| `bus` | str | none | | a missing `bus` raises `TypeError` instead of the intended message (g2 466-467; issues) |
| `has_extrude_pos` | int | `0` | `>= 0` | any value but `1` is stored as `0`; `1` adds the sixteen reads below (`init.has_extrude_pos-1.txt`) (g2 468-471, 528-545; S `BoxCfg.__init__/has_extrude_pos_2`) |
| `filament_sensor` | str | `None` | | names the `filament_switch_sensor` bound at `klippy:ready` |
| `version` | int | `0` | `0..1` | selects the EXTRUDE_PROCESS frame layout ("The box bus") |
| `box_extrude_retry_num` | int | `0` | `0..5` | |
| `extrude_err_auto_retry_set` | int | `1` | `0..1` | read and never used (g2 BoxCfg) |
| `box_first_clean_length` | int | `90` | `0..600` | first flush segment |
| `box_need_clean_length` | int | `80` | `0..box_first_clean_length` | further flush segments; `0` hangs the segment loop (g2 `cal_flush_list`) |
| `box_need_clean_length_max` | int | `100` | `0..600` | |
| `pre_cut_pos_x`, `pre_cut_pos_y` | float | `0` | the axis range | |
| `cut_pos_x` | float | `-6.5` | the X range | becomes `stepper_x.position_min` (below) |
| `pre_cut_cal_pos_x` | float | `-5` | the X range | |
| `check_cut_pos_x_max`, `check_cut_pos_x_min` | float | `-5`, `-10` | the X range | |
| `cut_pos_y` | float | `0` | the Y range | |
| `cut_velocity` | float | `6000` | `1200..max_velocity * 60` | |
| `cut_push_rod` | float | `5.5` | | |
| `Tn_retrude` | float | `-60` | `-120..-1` | |
| `Tn_retrude_velocity` | int list | `(360,)` | | |
| `Tn_extrude_temp` | float | `220` | `180..[extruder] max_temp` | the fallback material temperature |
| `nozzle_volume` | float | `183` | `0..300` | |
| `max_temp_flush_times` | int | `3` | `0..10` | |
| `diff_material_type_min_flush_len` | float | `370` | `300..1000` | |
| `flush_multiplier` | float | `1` | `0..10` | |
| `flush_velocity_factor` | float | `1.2` | `1..5` | |
| `Tn_extrude` | float | `140` | `0..200` | |
| `Tn_extrude_percent`, `Tn_extrude_velocity` | int lists | `(1,)`, `(360,)` | equal lengths, else a config error | (g2 505-506; S `BoxCfg.__init__/percent_mismatch`) |
| `buffer_empty_len` | float | `30` | `0..60` | |
| `diff_length` | float | `-10` | `-30..30` | the measuring-wheel threshold |
| `extrude_material_len_for_box` | float | `3` | `0..60` | a configured value is a `float`, which stage 8 cannot encode (issues) |
| `extrude_material_len_for_extruder` | float | `9` | `0..60` | |
| `extrude_material_velocity` | float | `180` | | |
| `extrude_material_times` | int | `6` | | |
| `max_tube_length` | int | `3000` | | |
| `clean_left_pos_x/y`, `clean_right_pos_x/y`, `clean_velocity`, `extrude_pos_x/y`, `clean_pos_min_x/y`, `clean_pos_max_x/y`, `clean_pos_left_x`, `clean_pos_right_x`, `clean_pos_middle_y`, `safe_pos_y`, `safe_pos_x` | float | `150`, `368`, `170`, `368`, `6000`, `127`, `368`, `152`, `362`, `156`, `368`, `157`, `172`, `374`, `350`, `205` | the axis range; `clean_velocity` `1200..max_velocity * 60` | read only with `has_extrude_pos: 1`; `clean_pos_left_x`/`_right_x` are stored as `clean_pos_left`/`clean_pos_right`. Without it eleven of these are `0` and `clean_pos_left`, `clean_pos_right`, `clean_pos_middle_y`, `safe_pos_x`, `safe_pos_y` do not exist (g2 517-545) |
| `switch_pin` | pin | `None` | | the cutter switch, registered as a button (below) |

**`cut_pos_x` is the X travel minimum.** With `[box]` loaded, stock `stepper.py:367-377` sets
`stepper_x.position_min = box.box_action.boxcfg.cut_pos_x` (also at `:332-333`). The stepper_x
endstop range check is then skipped (`:334-338`), and the homing direction is inferred from the
new minimum (`:349-354`) (index, motion table; surface, cross-module contract). The board leaves
`cut_pos_x` commented, so `-6.5` applies; a `SAVE_CONFIG` value (for example `-7.40`) replaces
it.

## Construction and `klippy:ready`

The wrapper's `__init__` (g5 4023-4142; the call order is `init.txt`):
1. builds `parse`, `box_state` and `box_action` (above);
2. registers the webhooks `filament_conflict_check` and `filament_state_get`;
3. registers 111 G-code commands, 32 of them the `T` commands as closures, plus
   `BOX_CUT_HALL_ZERO` and `BOX_CUT_HALL_TEST` when `switch_pin` is set
   (`init.switch_pin-set.txt`). None of them passes `when_not_ready`, so gcode dispatches them
   only after `klippy:ready` (stock `gcode.py:187-189`, `220-222`);
4. registers the event handlers `klippy:ready` (`find_objs`), `box:handle_motor_extruder_error`
   (`box_state.e_err_set`), `box:clear_box_color_count` (`box_state.clear_color_count`) and
   `box:command_error` (`partial(BoxError.handle_event, wrapper)`).

`BoxAction.__init__` registers three more:
- `klippy:shutdown`, which sets `is_shutdown` (g3 1263-1264);
- `klippy:ready`, which clears it (1266-1267);
- `box:extrude_process_stage7`, which runs `extrude_process_stage7` (g4 1230; below, "The
  filament-sensor edge").

It also binds 60 closures `auto_get_rfid_addr<1..4>_num<1..15>` (g3
`generate_auto_get_rfid_func`).

`BoxState.__init__` loads `tn_data.json` (below, "Files"). `CutSensor.__init__` loads `buttons`
and registers `switch_pin`, or responds `[box] do not define 'switch_pin' for cutting` (g2
`CutSensor` 1115-1128; `init.txt`). Nothing else happens at construction: no RS485
traffic, no timer (`init.txt`).

At `klippy:ready` the wrapper's `find_objs` (g5 4187-; G-code-layer chapter) runs
`BoxAction.find_objs` (g3 1286-1293), which binds:
- `toolhead` and `gcode_move` (the latter with a default of `None`);
- `_serial`, as `serial_485 serial485` (two constants: `[box] bus` is not read; S
  `BoxAction.find_objs/bus_other`);
- `print_stats`;
- `filament_switch_sensor <filament_sensor>` when that option is set;
- `remain_material`, the value `filament_rack.remain_material` holds then.

A failed lookup raises out of the ready handler, so klippy shuts down (S `/rack_missing`,
`/serial_missing`). `BoxSave.find_objs` binds `output_pin fan0`, or `None` with a log line (g2
1096-1101). The wrapper's ready handler also starts the heartbeat (below).

## Files

All under `/mnt/UDISK/creality/userdata/` (index, "State files"; g2):

- **`box/tn_data.json`**, the saved slot data.
  - *Format.* One JSON object, written by `json.dump(data, file)` with no keywords straight into
    `open(path, 'w')`, with no temporary file and no `fsync`. Keys:
    - `base_data`: per box `T1`..`T4` the five lists `vender`, `remain_len`, `color_value`,
      `material_type`, `change_color_num` of four entries each, generated as `"-1"`; the slot
      letter `A`-`D` is the list index;
    - `last_cmd`, `enable`, `tnn_map`;
    - any other key is carried over.
  - *Read at construction* by `BoxState.state_init` (g2 733-756). A missing, unreadable, corrupt
    or empty file, or one lacking `base_data` or any `change_color_num`, is rewritten with fresh
    `base_data`. Valid JSON that is not an object raises `TypeError` out of `BoxState.__init__`,
    so `[box]` fails to load (S `BoxState.__init__/file_list` and siblings).
  - *Read and rewritten* by `update_tn_save_data` (g2 924-951). After a failed read it writes an
    object holding only its one key (S `/file_missing`, `/file_corrupt`). The read and the write
    each hold `box_state.lock`, but not as a pair.
  - The file's `enable` is never loaded into the in-memory `Tn_data['enable']`, which stock
    `filament_switch_sensor.py:53` and `virtual_sdcard.py:1296` read. `gcode_move.py:626-634`
    and `virtual_sdcard.py:297-306` read the file itself.
- **`box/material_database.json`**: never written by box. It is read whole on every call of the
  four material readers, of `update_same_material_list` and of `check_rfid_valid` (below,
  "Materials and flushing").
- **`box/box_heater.json`**: written by `dump_dry_state`; `load_dry_state` restores only each
  bin's `auto_dry_enable` and `auto_humidity_enable` and rebuilds the four `DryRunInfo`s, which
  drops `is_running` (g2 `box_heater.json`).
- **`config/flushing_sign`**: never written. `has_flushing_sign` tests it and deletes it.
  Stock `homing.py:376-377` calls it, and a `True` makes `G28` run `LEAVE_FLUSH_AREA` first:
  `FORCE_MOVE STEPPER=stepper_y DISTANCE=100 VELOCITY=50` (`sensorless.cfg:134-136`; g2
  "Flushing sign").

## Box and slot state

A slot is named `T<box><slot>`, box `1`-`4` and slot `A`-`D`, for example `T1A`. A tool `T<n>`
(`T0`..`T15`) maps to a slot through `box_state.Tn_map` (`T0` to `T1A`, ..., `T15` to `T4D`).
A slot name maps to the slot actually loaded through `Tnn_map`, the identity at start, which
`BOX_MODIFY_TN` changes (g2 generators 593-623; `init.txt:112-113`).

`box_state.Tn_data` holds, in memory (g2 `generate_Tn_data` 625-696, `init.txt`):
- the top-level parts `filament`, `state`, `auto_refill`, `enable`, `filament_useup`,
  `same_material` and `map` (the `Tnn_map` object itself);
- per box `T1`..`T4`, 19 parts: the five slot lists (`vender`, `remain_len`, `color_value`,
  `material_type`, `change_color_num`, four `'-1'` each), `state` and `type` `'None'`, `version`,
  `sn` and `mode` `'-1'`, `ac` `0`, two `material_bin_status` dicts, and the rest `'None'`.

`Tn_inner_data` holds `buffer` and, per box, `filament_sensor` `{'material': 0, 'connections':
0}`. These are the bitmasks of the slots whose material sensor (in the box) and connection sensor
(at the five-way joint) see filament, bit `n` for slot `A`+`n` (g2 717-730; g4
`box_retrude_material`).

The accessors check their arguments in a fixed order and log as they go (g2 759-986):
- `modify_Tn_data`: `uppart`, then `addr` (1..4), then `part`, then `num`. A slot-list part is
  also copied into the save data unless the value is `'none'`, and with `cmd=True` the file is
  written.
- `get_Tn_data`: `uppart`, then `part`, then `addr`, then `num`. It returns `None` with a warning
  on a bad argument, and logs `Tn_data[..]: ..` unless `log=False`; `state` is never logged.

The range warnings say `0~3` for a test of `1..4` (issues, smaller inconsistencies).

`update_same_material_list` rebuilds `Tn_data['same_material']` (g2 869-911):
- one group `[type, colour, [slots], name]` per material type and colour, the colour compared
  without case;
- slots whose vender is `'none'` or `'-1'`, or whose type or colour is `'-1'`, `'none'` or
  `'unknown'`, are left out;
- slots whose vender is `'unknown'` with an empty type and an empty colour are left out too (new in `1.1.8.0`);
- `name` is the database's `base.meterialType` (sic) for `type[1:6]`, or `''`.

S: `BoxState.update_same_material_list/grouped_material_database.json`.

## Materials and flushing

A slot's material type is six characters of its RFID text (`value[11:17]`, g3 `process_msg`
1424). The database is matched on characters 1-5 of it, so the type must carry one character
before the five-character `base.id`, for example `'101001'` for id `01001` (Hyper PLA); a bare
id does not match (g2 readers; S `BoxAction.get_material_target_temp/type_is_id_generic`). What
real tags carry needs live confirmation.
The four readers (g2 2774-2936) and what they return:

| Reader | Value | On no match |
|--------|-------|-------------|
| `get_material_target_temp` | `int(kvParam.nozzle_temperature)` | `boxcfg.Tn_extrude_temp` |
| `get_material_target_max_temp` | `int(base.maxTemp)` | `boxcfg.Tn_extrude_temp` |
| `get_material_type` | `base.meterialType` | `None` |
| `get_material_max_extrusion_speed` | `float(kvParam.filament_max_volumetric_speed) / 2.4`, after `respond_info('max_volumetric_speed: ..')` | `None` |

The shipped databases (`/etc/sysConfig/defData/material/*.json`) hold nozzle temperatures of 210
to 310 °C (g4 `quickly_wait_heating`).

The flush calculation (g2 2885-3049; G-code layer for the callers):
- `get_flush_temp` and `get_flush_max_temp` return `(last, next, max(last, next))`. The previous
  material is `self.remain_material.type`; the `last_tnn` argument is never read (issues).
- `get_flush_velocity` returns `([speed], [1])`:
  - `speed` is the next material's maximum extrusion speed times 60, capped at 360 mm/min;
  - it falls back to `Tn_extrude_velocity[0]` (in mm/min, divided by 60 and multiplied back),
    and to 6 mm/s when that fails;
  - the result is scaled by the nozzle diameter over 0.4 mm. The diameter comes from stock
    `PrinterExtruder`'s private `__nozzle_diameter` (S `BoxAction.get_flush_velocity/nozzle_0_6`:
    540 mm/min).
- `get_flush_len(scv, tcv)` converts the two colours into the `rgb_t` buffers and calls stock
  `c_helper.so`'s `get_flushing_volume`. The length is
  `material_volume_to_length(volume + nozzle_volume) * flush_multiplier` (S
  `BoxAction.get_flush_len/red_to_blue`: volume 237, length 175.0 mm).
- `cal_flush_list(src, out)` splits a length into segments: `box_first_clean_length` first, then
  `box_need_clean_length` steps, with the remainder spread as decoded (S
  `BoxAction.cal_flush_list/src_101` .. `/src_1000`; with defaults 170 gives `[90, 80]`, 400
  gives `[100, 100.0, 100.0, 100.0]`).

## The box bus

Each request goes to `serial_485`'s queue through `_serial.cmd_send_data_with_response(data_send,
timeout)` (g3 `send_data` 2035; transport: `notes/protocol/serial_485_wrapper.md`).
- **Request.** `data_send` is `[addr, LEN, state, cmd, data..]` without head or CRC, with
  `LEN = len(cmd) + len(data) + 2`. The state byte is `FF` for every box command (S
  `BoxAction.send_data/ok`: `01 04 ff 0c 01`). `addr` is box `1`-`4`.
- **Reply.** The whole checked frame `F7 addr len state func data.. crc` (g1 frames).
- Every request is logged as `data_send: <hex bytes>` (g3 2032).

### Commands

Each `communication_*` method builds one request and returns `send_data`'s value unchanged (g3
2245-2482; S `BoxAction.communication_<name>/*`). Timeouts are in seconds, from `cmd_timeout`
(`surface.txt`).

| Method | Command | Data | Timeout |
|--------|---------|------|---------|
| `communication_create_connect(addr)` | `01` | - | 2 |
| `communication_get_rfid(addr, num=15)` | `02` | slot mask `num & 15` | 2 |
| `communication_get_remain_len(addr, num=15)` | `03` | slot mask `num & 15` | 2 |
| `communication_set_box_mode(addr, m, num='0')` | `04` | slot (`A` `01`, `B` `02`, `C` `04`, `D` `08`, `'0'` `00`), then `PRINT` `00` or `IDLE` `01` | 2 |
| `communication_get_buffer_state(addr)` | `05` | - | 2 |
| `communication_ctrl_connection_motor_action(addr, act)` | `07` | `STOP` `00`, `EXTRUDE` `01`, `RETRUDE` `02` | 2 |
| `communication_get_filament_sensor_state(addr, pos)` | `08` | `MATERIAL` `00`, `CONNECTIONS` `01` | 2 |
| `communication_get_filament_and_buffer_state(addr)` | `08` | - | 2 |
| `communication_get_box_state(addr)` | `0A` | - | 3600 |
| `communication_get_box_mode(addr)` | `0C` | - | 2 |
| `communication_set_pre_loading(addr, action, num=15, force=False)` | `0D` | slot mask, action | 2, or `popcount(mask) * 300` |
| `communication_measuring_wheel(addr, action)` | `0E` | `CLEAN` `00`, `GET` `01` | 2 |
| `communication_tighten_up_enable(addr, enable)` | `0F` | `ENABLE` `00`, `DISABLE` `01` | 2 |
| `communication_extrude_process(addr, num, trigger='', stage=2, report_err=True, extrude=None)` | `10` | below | 15 |
| `communication_retrude_process(addr, num, trigger, report_err=True)` | `11` | slot, `BUFFER` `00` or `MATERIAL` `01` | 150 |
| `communication_extrude2_process(addr, num, trigger)` | `13` | slot, `CONNECTION` `00` or `BUFFER` `01` | 150 |
| `communication_get_version_sn(addr)` | `14` | - | 2 |
| `communication_get_hardware_status(addr)` | `15` | - | 2 |
| `communication_set_dry_mode(addr, dry_mode, num, temperature, humidity, dry_time)` | `18` | `num`, `dry_mode`, temperature, humidity, `dry_time` as two bytes | 2 (the `SET_BOX_MODE` entry) |
| `communication_get_dry_mode(addr, num)` | `19` | `num` | 2 |
| `communication_pause_dry(addr, num)` | `1A` | `num` | 3600 |
| `communication_continue_dry(addr, num)` | `1B` | `num` | 3600 |

- **EXTRUDE_PROCESS** (g3 2252-2264; S `BoxAction.communication_extrude_process/v0`, `/v1`):
  - with `version: 0` (the compiled default), the data is the slot and `CONNECTION` `00` or
    `BUFFER` `01`. The default `trigger=''` is not in that map, so a call without a trigger
    raises `KeyError` before anything is sent (S `/v0_default_trigger`);
  - with `version: 1` (the board), the data is the slot, the `stage` byte, and `extrude` or `00`.
- **SET_PRE_LOADING** (g3 `communication_set_pre_loading`): blocked only for the `False` object
  while printing or paused (issues).
- **GET_FILAMENT_AND_BUFFER_STATE** sends `08` with no data byte. Its reply raises `IndexError`
  (issues); no function in the blob calls it.
- **`tighten_up_enable`**: `ENABLE` sends `00` and `DISABLE` sends `01` (S
  `BoxAction.communication_tighten_up_enable/enable`, `/disable`).

### Replies and their states

`send_data` (g3 2024-2192) sends the request, waits, and maps the reply's state byte to a name
(`ret_parse_process`, g3 1647-1657).
- **Retries.** On `CRC_ERR` or `LENGTH_ERR` it sends the same frame again: 7 sends in all, 3
  when `timeout >= 3600` (S `/crc_exhausted`, `/crc_exhausted_timeout_3600`). The serial layer
  retries a missing reply on its own (`serial_485_wrapper`).
- **No reply.**
  - GET_BOX_STATE returns `None`.
  - Any other request calls `timeout_process(addr)` and returns `False`. That builds key831
    when the box is `connect`-ed and `Tn_data['enable'] == 1`, then marks the box `'disconnect'`
    (g3 1639-1645).
- **Error states.** Each builds a box `error` (below, "Errors") with its gate, as listed in g3
  `send_data`:
  - `PARAMS_ERR`: key834;
  - `STATE_ERR`: key840, unless the request was EXTRUDE_PROCESS with `report_err`, which returns
    `True` with a warning;
  - `EXTRUDE_ERR1`, `4`, `5`, `7`: key835, key839, key838, key844, not for GET_BOX_STATE;
  - `RETRUDE_ERR2`, `6`, `7`: key865 while the extruder's filament sensor still sees filament, else key849;
  - `RETRUDE_ERR3`: key850;
  - `RETRUDE_ERR4`, `5`: key839 with `last_cmd`;
  - `SPEED_ERR`: key846;
  - `ENWIND_ERR`: key847;
  - `MOTOR_LOAD_ERR`: key857.
- **FILAMENT_ERR** (g3 2139-2167): with `Tn_action_flag` clear and a `last_cmd`, it marks
  `filament_useup` and `box_filament_err`, and queues `filament_err_tighten_up_event` (CFS
  flows). Then:
  - with auto-refill on, while printing or paused, it records `filament_err`, sets
    `is_use_ending_material` and returns `True`;
  - otherwise it builds key839, records the error and runs
    `gcode.run_script('BOX_EXTRUSION_ALL_MATERIALS')`. Inside a G-code command that waits on the
    mutex the command holds, and G-code stops for good (issues, high).
- **UPDATE_STATE**: the slot state change goes to `update_state_process` (g3 1893-2021).
- **The value returned** (callers branch on it):
  - `True`: `OK`; `STATE_ERR` on EXTRUDE_PROCESS with `report_err`; `RETRUDE_ERR4`/`5` without
    `last_cmd`; `FILAMENT_ERR` with the flag set, without `last_cmd`, or in the auto-refill arm;
    `UPDATE_STATE`;
  - `None`: a GET_BOX_STATE timeout; a COMMUNICATION_TEST timeout or empty reply;
  - the int `params[5]`: any other COMMUNICATION_TEST reply;
  - `False`: everything else, including a timeout of any other request.
- Every EXTRUDE_PROCESS reply's state is stored in `box_action.extrude_process_ret_state` (g3
  2051).

`process_msg` (g3 1392-1638) stores what an OK reply carries:

| Reply | Stored |
|-------|--------|
| GET_RFID | per slot of the request mask: the vender text, `value[17:24]` as colour and `value[11:17]` as material type, in `Tn_data` and the save data; `'none'` and `'unknown'` handled as decoded; an invalid text builds key843. Three callbacks are queued: the file save, `update_same_material_list` and, for a non-empty mask, the RFID scrap check 8 s later (CFS flows) |
| GET_REMAIN_LEN | per slot, unless the value is `'255'` |
| MEASURING_WHEEL | the wheel reading as a float |
| GET_FILAMENT_SENSOR_STATE | the material or connection bitmask (by the request byte) |
| GET_VERSION_SN | version and serial number text |
| GET_BOX_STATE | the fields of `ParseData.get_box_status` (g1 255-375: temperature, humidity, jam and sensor states, mode, RFID scrap bits, AC and fan bits, and per side temperature, humidity and fault); a bad humidity builds key853; on a CFS-Pro the dryer faults build keys 870-874 |
| GET_BUFFER_STATE | `Tn_inner_data['buffer']`, one value for all boxes |
| GET_BOX_MODE | the mode |
| GET_HARDWARE_STATUS | keys 858-862 per fault |
| GET_DRY_MODE | the bin's progress; a finished bin sends GET_BOX_STATE and SET_DRY_MODE with mode `00` from inside the reply being handled |

Every key built in `process_msg` (843, 853, 858-862) is in `error`'s early-return list: a
message and `last_err`, no G-code (g3 `process_msg` WALL).

`motor_send_data` (g3 1665-1675) is the path `motor_control_wrapper` uses for motors 1-4. It
sends `[addr, LEN, state, cmd, data..]` through the same queue
(`notes/protocol/motor_control_wrapper.md`).

### The heartbeat

`heart_process` (g3 5560-5635) is queued once at `klippy:ready` and loops on the reactor until
shutdown:
- **Start.** It waits up to ten times 0.5 s for `box_save.preloading_poweron`.
- **The order.** Boxes `1` to `4` in turn. While printing or paused with a `last_cmd`, each round starts with that
  slot's box (new in `1.1.8.0`; `1.1.7.0` always went `1` to `4`).
- **Each box**, 1 s apart:
  1. `get_connect_state()` (G-code layer);
  2. if the box is connected and its heartbeat is enabled, one GET_BOX_STATE
     (timeout 3600 s). An unanswered poll counts down from 5, and at 0 `timeout_process` marks
     the box `'disconnect'` (S `MultiColorMeterialBoxWrapper.heart_process/timeouts`);
  3. on answered passes, a CFS-Pro's dry status every fourth pass and GET_REMAIN_LEN every
     tenth;
  4. on a CFS-Pro, auto-dry (`communication_auto_dry`, g3 2396-2482): under the G-code mutex
     when neither printing nor paused, skipped for that pass while the mutex is taken, and without
     the mutex while printing or paused (`1.1.7.0`: while printing only);
  5. `box_connect_state_check()` and `test_error()` (G-code layer).
- **Failure.** One exception ends the heartbeat until restart (S `/collaborator_raises`).

`enable_heart_process(tnn)` and `disable_heart_process(tnn)` set the per-box flag from the slot
name's box digit (g3 1255-1261).

## Errors

### The `error` exception

Constructing `error(msg, gcode, reactor, stats, box_save)` acts at once; most call sites build
it and drop it without raising (g1 127-166; S `error.__init__/*`).
- **Repeats.** The same message as `box_save.last_err` is dropped with a warning, unless it holds
  `key890` (S `/same_other`, `/same_key890`).
- **Report.** Otherwise the message is logged, sent with `gcode.respond_raw` and stored as
  `last_err`.
- **Early return.** A message containing `key843`, `key853`, `key858`, `key859`, `key860`,
  `key861` or `key862` stops there (substring tests; S `/early_key843` .. `/early_key862`).
- **Otherwise, in order:**
  1. with `box_save.move_z` set: `G91`, `G0 Z-<move_z %.2f> F600`, `G90`,
     `BOX_MOVE_TO_SAFE_POS`, `M400`, and `move_z = 0.0`;
  2. with a saved speed, acceleration or speed factor: `G0 F<v %.2f>`, `M204 S<a %d>`,
     `M220 S<f %s>`, each then cleared;
  3. `stats == 'paused'`: `M104 S140`, `BOX_MOVE_TO_SAFE_POS`;
  4. `stats == 'printing'`: `PAUSE` when `pause_resume.pause_start == False`, then `M400`.
- **Failure.** A `G0` that raises leaves relative mode on and `move_z` set (S `/script_raises`;
  issues).
- **Callers** pass `print_stats.state` as `stats`.

`str()` of a positionally built `error` is the repr of its five arguments (S
`error.__str__/positional`).

The keys and their texts are module constants `key_*` (`surface.txt:20-57`). The error and
retry state the G-code layer keeps (`box_save.error`, `error_tnn`, `resume_tnn`, `BoxError`)
is in "Errors and retries".

`box_save.recode_err(err, ..)` records a named error (g2 1057-1078; S `BoxSave.recode_err/*`):
- **Unknown names.** A name outside the three error lists only warns.
- **First error.** When no error is recorded, it stores the name and the non-empty `last_tnn`,
  `tnn`, `addr`, `vtnn` into `error_tnn`, and saves `tnn` as the resume slot unless the error is a
  macro error. `filament_err` re-arms the runout sensor: `SET_FILAMENT_SENSOR
  SENSOR=filament_sensor ENABLE=1`.
- **Later errors** only warn.

## Errors and retries

A failed CFS step leaves one error name in `box_save.error`; `BOX_ERROR_CLEAR` drops it, and
`BOX_TNN_RETRY_PROCESS` repeats the failed step and, when that succeeds, resumes a paused print.

### Recording: `box_save.error`

`BoxSave` holds, after construction (init, `box_save` attributes):

| Attribute | Initial value |
|-----------|---------------|
| `error` | `None` |
| `error_tnn` | `{'last_tnn': None, 'tnn': None, 'addr': None, 'vtnn': None}` |
| `error_next_macro` | `[]` |
| `last_err` | `None` |
| `error_list` | `cut_err`, `retrude_err`, `box_extrude_err`, `extruder_extrude_err`, `state_err`, `filament_err`, `empty_print`, `flush_err`, `print_end_err`, `e_err_cut_err`, `z_err_extrusion_all_materials_err`, `macro_extrusion_all_materials_err`, `print_end_move_to_cut_err`, `e_err_tn_extrude_err` |
| `macro_error_list` | `macro_cut_err`, `macro_retrude_err`, `macro_box_extrude_err`, `macro_extruder_extrude_err`, `macro_flush_err` |
| `cr_break_err_list` | `cr_break_ending_flush_err`, `cr_break_cut_err`, `cr_break_retrude_err`, `cr_break_box_extrude_err`, `cr_break_extruder_extrude_err`, `cr_break_flush_err` |

The G-code layer records an error with `box_save.recode_err(<name>, ..)`, passing the slots
positionally (`last_tnn`, `tnn`) or by keyword (`tnn=`, `vtnn=`, `addr=`), and clears it with
`box_save.clear_err()` (S `MultiColorMeterialBoxWrapper.cmd_material_change_flush/*` `/failed`:
`box_save.error = 'macro_flush_err'`). The retries and `error_clear` read the slots back from
`error_tnn`. Where each name is recorded in this layer:

| Error | Recorded by |
|-------|-------------|
| `cut_err`, `e_err_cut_err` | `Tn_action` 4626, 4624 |
| `retrude_err`, `box_extrude_err`, `extruder_extrude_err`, `flush_err` | `Tn_action` 4634-4648; the retries (re-recorded); `error_resume_process`; `flush_err` also `BOX_TEST_MAKE_ERROR ERROR_INDEX=1` |
| `z_err_extrusion_all_materials_err` | passed as `err=` to `is_use_ending_material_flush` by `Tn_action` 4615 |
| `e_err_tn_extrude_err`, `filament_err` | `power_loss_same_material_process` 4559, 4580 |
| `empty_print` | `test_error` 5661, `BOX_TEST_MAKE_ERROR ERROR_INDEX=0` |
| `print_end_move_to_cut_err`, `print_end_err` | `box_end` 5122, 5127 (and `err=` of its ending-material flush); `print_end_move_to_cut_err_retry_process` 4862 |
| `macro_extrusion_all_materials_err` | `BOX_EXTRUSION_ALL_MATERIALS` 5512 |
| `macro_cut_err`, `macro_retrude_err`, `macro_box_extrude_err`, `macro_extruder_extrude_err`, `macro_flush_err` | `BOX_CUT_MATERIAL`, `BOX_RETRUDE_MATERIAL`, `BOX_EXTRUDE_MATERIAL`, `BOX_EXTRUDER_EXTRUDE`, `BOX_MATERIAL_CHANGE_FLUSH` (each also queues its command line; `BOX_CUT_MATERIAL` only with `box_state.extrude_err` clear, g5 4261-4265) |
| `cr_break_*` | the `CR_BOX_*` handlers (section "G-code commands"); `cr_break_ending_flush_err` as `err=` of `CR_BOX_PRE_OPT`'s ending-material flush |

No method of this layer builds or raises a box `error(...)`, except `test_error` and
`BOX_TEST_MAKE_ERROR` (below); the errors on its paths are built inside lower-half callees (lower
half, see the CFS flows chapter). The retries test results only by identity with `False`, so
`None` counts as success there, and none of them has a `try` (g5, "Errors and retries").

### `error_clear` (`BOX_ERROR_CLEAR`)

g5 `error_clear` 4925-5003; S `MultiColorMeterialBoxWrapper.error_clear/*`.

1. Logs `error: <error>, error_tnn: <error_tnn>`.
2. An error in `cr_break_err_list`: `cr_break_err_clear()` (below), done (S `/cr_break`).
3. An error in neither `error_list` nor `macro_error_list`, `None` included: warning
   `[warning] error(<error>) not in error list`, nothing cleared (S `/not_listed`, `/none`).
4. Clears `box_save.material_auto_refill_flag`.
5. Per error, before the clear:

| Error | Frames |
|-------|--------|
| `cut_err`, `macro_cut_err`, `flush_err`, `macro_flush_err`, `print_end_move_to_cut_err`, `z_err_extrusion_all_materials_err`, `e_err_tn_extrude_err` | none |
| `retrude_err`, `macro_retrude_err`, `e_err_cut_err` | IDLE frame to `last_tnn`'s box, or, with `last_tnn` `None`, to `addr` when set; a `False` result returns `False` with the error kept |
| `box_extrude_err`, `extruder_extrude_err`, `macro_box_extrude_err`, `macro_extruder_extrude_err` | `tnn` `None`: warning, clear, done; else IDLE frame to `tnn`'s box, result ignored |
| `state_err` | `addr` `None`: warning `[error] addr: None`, clear, done; else IDLE frame to `addr` |
| `filament_err` | `box_save.box_filament_err = False`, then as the `box_extrude_err` row |
| `empty_print` | `tnn` `None`: warning, clear, done; else IDLE then PRINT frame to `tnn`'s box |
| `print_end_err` | IDLE frame to `last_tnn`'s box, else to `addr` (in both, a `False` result returns `False`), else to `last_cmd`'s box when set, its result ignored |
| `macro_extrusion_all_materials_err` | IDLE frame to `last_cmd`'s box; `last_cmd` moved to `last_cmd_tmp`, `last_cmd = None` |

6. `box_save.clear_err()`.

S: `/cut_err_refill_flag` (flag and error cleared, no frame), `/retrude_addr` (box 2),
`/retrude_last` (box 1, `addr` ignored), `/retrude_nothing`, `/retrude_addr_mode_failed`,
`/retrude_last_mode_failed`, `/print_end_last_mode_failed` (`False`, error kept),
`/box_extrude_tnn_None`, `/box_extrude`, `/box_extrude_mode_failed_ignored`,
`/state_err_addr_None`, `/state_err`, `/filament_err`, `/filament_err_tnn_None`, `/empty_print`
(IDLE then PRINT `num='D'` on box 3), `/print_end_last`, `/print_end_addr`, `/print_end_last_cmd`,
`/print_end_nothing`, `/macro_extrusion_all`, `error_clear/macro_extrusion_all_last_cmd_None`
(`KeyError: None`, error left set).

### `Tnn_retry_process` (`BOX_TNN_RETRY_PROCESS`)

g5 `Tnn_retry_process` 4868-4923; S `MultiColorMeterialBoxWrapper.Tnn_retry_process/*`. Its only
caller is the G-code wrapper, so the `Tn_action` it runs sees `Tn_action_flag` as found.

1. Logs the error and `error_tnn`; `box_save.last_err = None`; `go_to_extrude_pos()` on every
   call (lower half, see the CFS flows chapter); clears `material_auto_refill_flag`.
2. Dispatches on `box_save.error`, re-read for each test; every retry is called without
   arguments and its result dropped:

| `box_save.error` | Runs |
|------------------|------|
| `cut_err`, `z_err_extrusion_all_materials_err`, `e_err_tn_extrude_err` | `vtnn = error_tnn['vtnn']`, `clear_err()`, `Tn_action(vtnn)` |
| `retrude_err`, `e_err_cut_err` | `retrude_err_retry_process()` |
| `box_extrude_err` | `box_extrude_err_retry_process()` |
| `extruder_extrude_err` | `extruder_extrude_err_retry_process()` |
| `flush_err` | `flush_err_retry_process()` |
| `filament_err` | `filament_err_retry_process()` |
| `empty_print` | `box_state.resume_flag = True`, `empty_print_retry_process()` |
| `macro_extrusion_all_materials_err` | `macro_extrusion_all_materials_err_retry_process()` |
| `print_end_move_to_cut_err` | `print_end_move_to_cut_err_retry_process()` |
| in `macro_error_list` | `macro_err_retry_process()` |
| in `cr_break_err_list` | `cr_break_err_retry_process()` |
| `print_end_err` | `print_end_err_retry_process()` |
| anything else (`state_err`, `None`) | nothing |

3. An error still set afterwards: `set_cool_temp()`. Otherwise, with `print_stats.state ==
   'paused'`: `RESUME`, and with `resume_flag` set also `M400` and `resume_flag = False`.

S: one case per dispatched value (`Tnn_retry_process/cut_err`: `vtnn` read before the clear,
`Tn_action('T1B')`, then `RESUME`), `/state_err` (no handler, `set_cool_temp`),
`/cleared_paused` (`RESUME`), `/cleared_printing` (nothing), `/empty_print_cleared` (`RESUME`,
`M400`, flag cleared), `/no_error`.

### The retry processes

Each reads its slots from `box_save.error_tnn`. "IDLE first" means an IDLE frame whose `False`
returns `False` with the error kept; "the chain" is `box_retrude_material()`,
`box_extrude_material(tnn)`, `extruder_extrude(tnn)`, `material_change_flush(last_tnn, tnn)`, in
that order, where a `False` re-records `retrude_err`, `box_extrude_err`, `extruder_extrude_err` or
`flush_err` and returns `False`. A completed chain ends with `G92 E0`, `G90`, `M400` and `True`.

| Process (g5 lines) | Steps | S |
|--------------------|-------|---|
| `retrude_err_retry_process` (4659-4696) | `tnn` `None`: warning, return. IDLE first to `last_tnn`'s box, or else to `addr` when set; `clear_err()`; `go_to_extrude_pos()`; the full chain | `retrude_err_retry_process/last_set` (`set_box_mode(1, 'IDLE')`), `MultiColorMeterialBoxWrapper.retrude_err_retry_process/*` `/last_mode_failed`, `/addr_mode_failed`, `/addr_only`, `/no_addr`, `/retrude_failed`, `/extrude_failed`, `/flush_failed`, `/unknown_last` (`KeyError`) |
| `box_extrude_err_retry_process` (4698-4725) | `tnn` `None`: warning, return. IDLE first to `tnn`'s box; `clear_err()`; the chain from `box_extrude_material` | `MultiColorMeterialBoxWrapper.box_extrude_err_retry_process/*` `/tnn_None`, `/plain`, `/mode_failed`, `/extrude_failed`, `/flush_failed`, `/unknown_tnn` |
| `extruder_extrude_err_retry_process` (4727-4750) | stops only when `last_tnn` and `tnn` are both `None`; IDLE first to `tnn`'s box; `clear_err()`; the chain from `extruder_extrude` | `MultiColorMeterialBoxWrapper.extruder_extrude_err_retry_process/*` `/both_None`, `/last_None`, `/tnn_None` (`KeyError: None`), `/plain`, `/mode_failed`, `/flush_failed` |
| `flush_err_retry_process` (4752-4768) | `go_to_extrude_pos()`; IDLE then PRINT frame to `tnn`'s box, both results dropped; `clear_err()`; `material_change_flush(last_tnn, tnn)` (`False`: `flush_err`, `False`); `z_restore()`, `G92 E0`, `G90`, `box_save.restore_printer_accel()`, `True` | `flush_err_retry_process/plain` (`G0 F6000.00`, `M204 S5000`, `M220 S100.0`, limits cleared), `MultiColorMeterialBoxWrapper.flush_err_retry_process/*` `/mode_failed_ignored`, `/flush_failed` (no `z_restore`, limits kept), `/tnn_None` (`KeyError: None`) |
| `filament_err_retry_process(last_tnn=None, tnn=None)` (4770-4798) | arguments win over `error_tnn`; `tnn` from `error_tnn` `None`: warning, return. IDLE first; `clear_err()`; `box_extrude_material(tnn)`, whose `False` runs `box_retrude_material()` before recording `box_extrude_err`; then `extruder_extrude`, `material_change_flush`, the G-code. It never records `filament_err` | `MultiColorMeterialBoxWrapper.filament_err_retry_process/*` `/from_error_tnn`, `/arguments`, `/tnn_None`, `/mode_failed`, `/extrude_failed`, `/flush_failed` |
| `empty_print_retry_process` (4800-4811) | `tnn` `None`: warning, `clear_err()`, return. IDLE then PRINT frame; `clear_err()`; `quickly_wait_heating(get_material_target_temp(tnn))` | `MultiColorMeterialBoxWrapper.empty_print_retry_process/*` `/tnn_None`, `/plain` (`quickly_wait_heating(220)` for slot `'-1'`) |
| `macro_err_retry_process` (4813-4837) | copies `error_next_macro` first; IDLE first to `tnn`'s box, else `last_tnn`'s, else `addr`; `clear_err()`, which empties the queue; each copied line through `run_script_from_command` in order; `M400` | `macro_err_retry_process/tnn` (two lines replayed, queue emptied), `MultiColorMeterialBoxWrapper.macro_err_retry_process/*` `/last_only`, `/addr_only`, `/nothing`, `/empty_list`, `/mode_failed` (nothing replayed), `/script_raises` (no `M400`, error already cleared) |
| `print_end_err_retry_process` (4839-4848) | IDLE first to `last_tnn`'s box when set; `clear_err()`; `END_PRINT` | `MultiColorMeterialBoxWrapper.print_end_err_retry_process/*` `/last_set`, `/last_None`, `/mode_failed` |
| `print_end_move_to_cut_err_retry_process` (4857-4866) | `clear_err()`; `go_to_extrude_pos()`; `box_retrude_material()` (`False`: `recode_err('print_end_err', last_cmd)`, `False`); `move_to_safe_pos()`; `last_cmd` moved to `last_cmd_tmp`, `last_cmd = None` | `MultiColorMeterialBoxWrapper.print_end_move_to_cut_err_retry_process/*` `/plain`, `/retrude_failed` |
| `macro_extrusion_all_materials_err_retry_process` (4850-4855) | reads `tnn`, `last_tnn`; `clear_err()`; `cmd_extrusion_all_materials(None)`; `filament_err_retry_process(tnn=tnn, last_tnn=last_tnn)` | `MultiColorMeterialBoxWrapper.macro_extrusion_all_materials_err_retry_process/plain` |

`go_to_extrude_pos`, `box_retrude_material`, `box_extrude_material`, `extruder_extrude`,
`z_restore`, `quickly_wait_heating`, `move_to_safe_pos` and `set_cool_temp` are lower half, see
the CFS flows chapter. `flush_err_retry_process` and `Tn_action` are the only callers of
`restore_printer_accel`, so this retry is what undoes a tool change that failed in its flush (g5
`flush_err_retry_process`).

### `cr_break_*`: `cr_break_err_clear`, `cr_break_err_retry_process`

`cr_break_err_clear` (g5 5707-5720), run by `BOX_ERROR_CLEAR`: reads `vtnn` and `last_tnn`,
`clear_err()`, then an IDLE frame to the box of `Tnn_map[vtnn]`, or else of `last_tnn`; with
neither it logs `unmarked`. The error is cleared in every case (S
`MultiColorMeterialBoxWrapper.cr_break_err_clear/*`: `/vtnn` box 1, `/last_only` box 2,
`/unmarked`, `/unknown_vtnn` `KeyError` after the clear).

`cr_break_err_retry_process` (g5 5721-5746), run by `BOX_TNN_RETRY_PROCESS`, clears the error and
reruns the `M8200` step through `run_script_from_command`:

| Error | Runs |
|-------|------|
| `cr_break_ending_flush_err` | `CR_BOX_PRE_OPT` |
| `cr_break_cut_err` | `CR_BOX_CUT` |
| `cr_break_retrude_err` | `CR_BOX_RETRUDE` |
| `cr_break_box_extrude_err` | `CR_BOX_EXTRUDE TNN=<vtnn>` |
| `cr_break_extruder_extrude_err` | `extruder_extrude(Tnn_map[vtnn])` directly; `False` re-records the error with `vtnn` and returns `False` |
| `cr_break_flush_err` | `CR_BOX_FLUSH TNN=<vtnn>` |

S `MultiColorMeterialBoxWrapper.cr_break_err_retry_process/*`: one case per value,
`/retrude_err` (no match, nothing), `/box_extrude_vtnn_None` (`CR_BOX_EXTRUDE TNN=None`),
`/extruder_extrude_unknown_vtnn` (`KeyError`).

### `BoxError.handle_event`

`__init__` registers `box:command_error` with `partial(self.error.handle_event, self)`; `error` is
the class attribute `BoxError`, so the wrapper becomes `handle_event`'s `self` (g5 `__init__`
4124; init 359). Stock `gcode.py:259`, `:328` send that event with no parameters when a command
raises a `ModuleCommandError`, so the call raises `TypeError: handle_event() takes exactly 3
positional arguments (1 given)`; with two parameters it reaches `AttributeError: .. 'message'` (S
`BoxError.handle_event/as_registered`, `/as_registered_two_params`). Stock raises no
`BoxError`, so the body never runs.

The body (g5 `BoxError.handle_event` 88-123), driven with a real `BoxError` as `self` and the
wrapper as `cls`: `cls` becomes `cls.box_action` when it has one (a read that raises
`AttributeError` keeps `cls`, any other exception passes on: S `/box_action_missing`,
`/box_action_raises`); the same message as
`box_save.last_err` logs `the same err` and returns; else it is stored. A message containing
`key843`, `key853` or `key858`-`key862` (substring test) stops there. With `move_z` set: `G91`,
`G0 Z-<move_z %.2f> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`, `move_z = 0.0`. Each of
`max_velocity`, `max_accel`, `speed_factor` set is answered and sent (`G0 F%.2f`, `M204 S%d`,
`M220 S%s`) and cleared. Paused: `M104 S140`, `BOX_MOVE_TO_SAFE_POS`. Printing: `PAUSE` when
`pause_resume.pause_start == False` (`0` too), then `M400`. `monotonic` is never read. S
`BoxError.handle_event/*`: `/plain`, `/same_as_last`, `/quiet_key843`, `/quiet_key_inside_text`,
`/move_z`, `/move_z_negative` (`G0 Z--2.00 F600`), `/limits`, `/limits_zero`, `/paused`,
`/printing_not_paused`, `/printing_pause_started`, `/printing_pause_start_zero`,
`/message_None`, `/message_None_after_other` (`TypeError`), `BoxError.handle_event/script_raises`
(`G91` sent, the `G0` raises: no `G90`, `move_z` kept).

### Test errors: `BOX_TEST_MAKE_ERROR` and `test_error`

`BOX_TEST_MAKE_ERROR ERROR_INDEX=<i>` (g5 `cmd_make_error` 5665-5693) picks from `['empty_print',
'flush_err', 'extrude_timeout']`:

- absent (`255`) or `>= 3`: answers `param of "ERROR_INDEX" is error` with the list, sets
  `self.test = None`; a negative index does nothing.
- A valid index first answers `make <name> error` (5675), then:
- `0`: sets `Tn_data['filament_useup']` to `1` when it is `0`, records `empty_print` with
  `tnn=last_cmd`, builds and drops `error(key_enwind_err, ..)` (`key847`), and sets
  `self.test = 'empty_print'`, which arms `test_error`.
- `1`: answers `[error] need to extrude before this` when `last_cmd` is `None`, then
  `recode_err('flush_err', None, last_cmd)`.
- `2`: toggles `box_action.test` and answers `extrude_timeout, test: <value>`; nothing else in the
  blob reads it.

`test_error` (g5 5649-5662), called by `heart_process` (lower half, see the CFS flows chapter):
with an error recorded, or `self.test != 'empty_print'`, nothing. Else the `filament_useup` write
of `ERROR_INDEX=0` comes first (5655-5656, D order); then with `resume_flag` set, warning
`wait resume end` and `False`; else the other two steps of `ERROR_INDEX=0`. Building the `error`
runs its constructor's G-code; nothing on these paths writes `move_z`, so with `move_z` left set
by an earlier flow that is `G91`, `G0 Z-<move_z> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400` (S
`G0 Z-0.50 F600`). S `MultiColorMeterialBoxWrapper.test_error/*`
`/error_set`, `/test_off`, `/empty_print` (`key847` reported), `/resume_flag`,
`test_error/move_z_set`; `MultiColorMeterialBoxWrapper.cmd_make_error/*` `/missing`, `/index_3`,
`/negative`, `/empty_print`, `/flush_err_no_slot`, `/flush_err`, `/extrude_timeout_on`,
`/extrude_timeout_off`.

### Stock defects a caller can hit (errors)

From the issues file:

- `BoxError.handle_event` cannot run as registered; latent, since stock raises no `BoxError`
  (S `BoxError.handle_event/as_registered`).
- `BOX_ERROR_CLEAR` cannot clear `macro_extrusion_all_materials_err` without a loaded slot:
  `KeyError: None` shuts klippy down and the error stays set (S
  `error_clear/macro_extrusion_all_last_cmd_None`).
- A retried tool change loses the saved speed factor (section "Tool change").

## CFS flows (`BoxAction`)

The G-code layer (below) drives these. Each flow returns a value its callers branch on, and most
failures build an `error` with the G-code that implies (above). Unless stated, the G-code goes
out with `gcode.run_script_from_command` (no G-code mutex), from inside the command that called
the flow. Evidence is g4 for each method named; the motion rows are the index's motion table.

### Extruder moves and heating

- **`check_and_extrude(extrude, velocity, wait=True)`** (g4 1323-1333):
  - sends `G91`, `G0 E<extrude %.2f> F<velocity %.2f>`, `G90`, and `M400` when `wait`;
  - returns `False` when `box_state.extrude_err` is set before or after the move, else `True`;
  - a bad argument raises after `G91`, with relative mode left on (S
    `BoxAction.check_and_extrude/extrude_none`).
- **`check_speed_and_extrude`** (1311-1321) sends the same move as one five-line script,
  `'G91\n G0 F<v> \n M400\n G0 E<e .2f>\n G90'`, with the same returns.
- **`check_flush_temp_and_extrude`** (1335-1361) is a flush segment:
  - with `max_temp_flush`:
    - at index 0, `quickly_wait_heating(max_temp - 5)` and `M104 S<max_temp>`;
    - at index `max_temp_flush_times`, `M104 S<temp>`;
    - then 20 % of the length at `velocity[0]` and 80 % at `velocity[0]` times
      `flush_velocity_factor` (only below index `max_temp_flush_times`);
  - otherwise, one `check_and_extrude`;
  - returns `False` on a `False` move, else `None` (S
    `BoxAction.check_flush_temp_and_extrude/max_index_0` and siblings).
- **`quickly_wait_heating(set_temp)`** (2760-2772):
  - sends `M104 S<set_temp %.2f>`;
  - waits in 0.5 s steps, with no bound, until the heater is within 10 °C of the target with
    `can_extrude`, or `is_shutdown` is set;
  - then sends `G91`, `G0 E0.01 F60`, `G90`;
  - a target below 160 °C never ends the wait (S `BoxAction.quickly_wait_heating/
    below_min_extrude_temp`; issues).
- **`set_temp`**: the material temperature, then `M400` (3216-3219). **`set_cool_temp`**
  (1301-1309): while paused, `SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=hotend_temp
  VALUE=<target>` (with the target at or above `min_extrude_temp`) and `M104 S140`; outside a
  print `M104 S0`; while printing only a warning.
- **`blow()`** (2733-2738): `SET_PIN PIN=fan0 VALUE=255`, `G4 P5000`, `M400`, then the value
  read at entry.

### Z, positions and wiping

- **`z_move`** (2197-2203): below Z 50 it stores `move_z = 50 - z`, then sends `G91`,
  `G0 Z<move_z %.2f> F600`, `G90` (S `BoxAction.z_move/z_10`). It tests no homing.
- **`z_down`** (2512-2536):
  - sends `M204 S1000` first;
  - with Z homed: two extruder retracts (`check_and_extrude(-1, 180)`, `(-2, 360)`) when the
    heater can extrude;
  - when more than 0.5 mm below `position_max`: `G91`, `SET_GCODE_VARIABLE
    MACRO=PRINTER_PARAM VARIABLE=z_safe_pause VALUE=0.5`, `G0 Z0.5 F600`, `G90` and
    `move_z = 0.5`;
  - then the saved acceleration and `M400`;
  - with Z not homed it stops after `M204 S1000`, which stays (S `BoxAction.z_down/plain`,
    `/z_not_homed`).
- **`z_restore`** (2501-2510): `M204 S1000`; with `move_z` set, `G91`, `SET_GCODE_VARIABLE ..
  z_safe_pause VALUE=0`, `G0 Z-<move_z %.2f> F600`, `G90` and `move_z = 0.0`; then the saved
  acceleration (S `BoxAction.z_restore/after_down`, `/after_move`).
- **`move_z`** is only ever `0.0`, `0.5` or `50 - z` for `z < 50`; `error` and `z_restore` lower
  Z by it (g4 "`box_save.move_z`, all writers").
- **`go_to_extrude_pos`** (2709-2732):
  - `G28 X Y` and `BED_MESH_CLEAR` when `'x'` is not in `homed_axes`;
  - `SET_LIMITS` (left in force);
  - `G90`; at or below Y 345, first to Y `safe_pos_y` and X 139;
  - then X `clean_left_pos_x`, Y 378, X `extrude_pos_x` (S
    `BoxAction.go_to_extrude_pos/homed_y_beyond_safe`, `/homed_y_within_safe`).
- **`nozzle_clean(circle=True)`** (3149-3184):
  - with `circle`: `SET_LIMITS`;
  - `G90`; `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=5000`;
  - the wipe moves, with `circle` two `G2`/`G3` arcs offset by `reactor.monotonic() % 3`;
  - three wipes; `M400`; the saved limit restored; with `circle`, `RESTORE_LIMITS`;
  - no homing test (S `BoxAction.nozzle_clean/*`).
- **`move_to_safe_pos`** (3185-3193): with `'xy'` in `homed_axes`, `G90`,
  `G0 Y<safe_pos_y>`, `G0 X<safe_pos_x>` at `clean_velocity`, then `M400`, `RESTORE_LIMITS`,
  `M400`.
- **`make_material_loose`** (3298-3307): `BOX_NOZZLE_CLEAN`, three XY moves near
  `position_max - 10`, `BOX_GO_TO_EXTRUDE_POS`, `M400`. Its only homing guard is the last
  command's (issues).

**Homing.** The module's only `G28` is `G28 X Y`, sent at four sites: `move_to_cut`,
`go_to_extrude_pos`, `cut_hall_find_zero`, `break_move_to_cut`. Each guards it with `'x' not in
homed_axes`; Y and Z are never tested. On the board, `G28 X Y` homes Y and X through
`[homing_override]` and never Z (`sensorless.cfg:138-212`; index motion rows; issues).

### Cutting

- **`move_to_cut()`** (2538-2652):
  1. the `G28 X Y` site; with no filament at the extruder sensor it returns `True`;
  2. `z_move()` when `has_extrude_pos != 1`;
  3. travel to the pre-cut position;
  4. `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=25000` and `SET_LIMITS`;
  5. with the cutter switch: up to three strokes to `cut_pos_x` at 30 % speed and `ACCEL=3000`,
     then `RESTORE_LIMITS`, a 7 mm push and pull; without it, three strokes, then `G91`,
     `G0 E-2 F600`, `G90`;
  6. key856 (no cutter) and key841 (the cutter did not return) end it with `False`.
  The saved velocity limit is restored only on the success paths (S `BoxAction.move_to_cut/*`;
  issues).
- **`break_move_to_cut()`** (3950-4008): the same guard, then three `G0 X<cut_pos_x>` /
  `G0 X<cut_pos_x + cut_push_rod>` strokes with no `G90` and no feed rate, and the extruder
  moves. It returns `True` or `False` only (S `BoxAction.break_move_to_cut/
  results_not_false`).
- **`cut_material()`** (3221-3229): fan off, `M104 S<temp>`, `go_to_extrude_pos()` when the
  heater cannot extrude, the heat-up wait, `M400`, then `move_to_cut()`'s value.
- **The hall commands** (`cut_hall_find_zero`, 2687-2708; `cut_hall_find_test`, 2653-2686):
  - the zero search steps X by 0.1 mm up to 50 times, from -3, while the cutter reads detected
    (S `BoxAction.cut_hall_find_zero/never_released`);
  - the test sets `ACCEL=500` and, with the cutter switch, moves to the cut and pre-cut
    positions and `X100`.

### Loading (`box_extrude_material(tnn)`, 3676-3751)

1. **Checks.** While printing or paused, `last_cmd` is saved to the file first. IDLE to the
   slot's box. When not printing, TIGHTEN_UP DISABLE to the connected boxes.
2. **Position.** `go_to_extrude_pos()` when Y is below `safe_pos_y`. If the slot has no
   material, key839 is built, `filament_err` recorded, and it returns `False`.
3. **Heat.** With no previous material, the heat-up wait to 240 °C. Otherwise, the wait to the
   flush temperature when the file's `multicolor_method` is 0 or the heater cannot extrude.
4. **EXTRUDE_PROCESS stage 0**, with one connection retry.
5. **The part.** `enable_filament_sensor()`, the heartbeat off for the box,
   `box_extrude_material_part(tnn, [0, 0, 0, 0])`, the heartbeat on, `disable_filament_sensor()`.
   A part that raises leaves both as they were (issues).
6. **PRINT** to the slot.
7. **First load.** With `multicolor_method` 1 and no previous material: `M106 P0 S50`, `M400`, a
   90 mm extrusion, `nozzle_clean(circle=False)`, `go_to_extrude_pos()`, and the heat-up wait.
8. **Finish.** TIGHTEN_UP ENABLE when not printing; `last_cmd = tnn`; the slot's filament
   position stored.

The value: `False` for no material, a failed stage 0 and retry, a failed part or a failed PRINT;
`True` otherwise (S `BoxAction.box_extrude_material/*`). After a failed part, when neither printing nor paused, every
connected box gets TIGHTEN_UP ENABLE before the `False` (new in `1.1.8.0`).

**`box_extrude_material_part(tnn, retry)`** (3595-3675):
- **Start.** Stores `extrude_tnn`, sends EXTRUDE_PROCESS stage 4, then loops up to 90 times, 1 s
  apart.
- **Each pass:**
  - on even passes, a stage 5 query (`report_err=False`). On `False` it acts by the reply state:
    - a disconnected box disarms the sensor gate and returns `False`;
    - EXTRUDE_ERR7 builds key844;
    - EXTRUDE_ERR6, or EXTRUDE_ERR8 with the extruder sensor empty, retries through
      `extrude_process_auto_retry_process`: the filament-sensor retry (shake the strand loose), then the
      second one (pull back to the hub and start again), which sets the first counter back, so the
      filament-sensor retry runs once more; then key836. Three retries in all.
  - once the filament-sensor event has stored a stage 7 result, it reads it:
    - `False` ends the loop, with key844 for EXTRUDE_ERR9, key864 for EXTRUDE_ERR10, or a warning
      otherwise;
    - else stage 8 runs, and `True` from it ends the load with `True`;
    - a stage 8 failure runs the gear retry once, then key837.
- **Timeout.** 90 passes without a result build key836.

All of this is in S `BoxAction.box_extrude_material_part/*`, the timeout in full.

**The filament-sensor edge.** `extrude_process_stage7` (1237-1247) runs on every
filament-present edge of `[filament_switch_sensor filament_sensor]` (stock
`filament_switch_sensor.py:118-121`), as a reactor callback outside any G-code command.
- While `filament_sensor_enable` is set, it sends `G91`, `G0 E5 F60`, `G90` and an
  EXTRUDE_PROCESS stage 6 frame.
- It then stores the result for the part to read.
- It tests neither the print state nor the heater (S
  `BoxAction.extrude_process_stage7/armed`; issues, medium).
- Only `box_extrude_material` arms the gate.

**`box_extrude_material_stage8(tnn)`** (3562-3594):
- **Pushes.** Up to `extrude_material_times` (6) pushes of `G91`, `G0 E<9.00> F<180.00>`,
  `G90`, each followed by 1 s and a stage 7 frame carrying `extrude_material_len_for_box`, then
  `M400`, 0.5 s and a buffer poll.
- **End.** `True` once the buffer is not full. After EXTRUDE_ERR9 it sends up to five
  `G91`, `G0 E6 F180`, `G90`, `M400` nudges. Otherwise `False` (S
  `BoxAction.box_extrude_material_stage8/*`).

**`extrude_process_auto_retry_process(tnn, type, retry)`** (3241-3297):
- `auto_retry_connection`: IDLE, a MATERIAL retrude and stage 0.
- `auto_retry_filament_sensor`: `make_material_loose()` and the part again.
- `auto_retry_filament_sensor_second`: the connection steps, then the part.
- `auto_retry_extruder_gear`: `move_to_cut()`, `go_to_extrude_pos()`,
  `box_retrude_material()`, with their results not read, then stage 0 and the part.

Each kind bumps its counter in the caller's `retry` list. The part's value is returned as is; an
unknown kind returns `None` (S `BoxAction.extrude_process_auto_retry_process/*`).

### Unloading (`box_retrude_material()`, 3350-3542)

The arm depends on `box_save.last_cmd` and the extruder filament sensor (S
`BoxAction.box_retrude_material/*`):
- **Slot unknown, extruder empty.** Every loaded slot of every connected box gets IDLE and is
  retruded to its material sensor; a failed retrude records its box in `error_tnn` and returns
  `False`.
- **Slot unknown, filament stuck.** Heat to `Tn_extrude_temp`, then each connected box with a
  connection bit set, in turn:
  1. IDLE, then a BUFFER retrude of the box's highest connection-bit slot, which can be an empty
     slot (issues).
  2. If that BUFFER retrude fails: `state_err` returns `False`, and so does filament still at the
     extruder (key851). Else IDLE, and the slots A-D in order: one with both sensors set is
     retruded to its material sensor (a failure records the box in `error_tnn` and returns
     `False`); the first with only its connection sensor set builds key848 and returns the last
     retrude's result. Without such a slot the next box follows.
  3. Else, for the first slot with both sensors set: up to three rounds of a
     `Tn_Extrude(Tn_retrude, ..)` extruder retract (a failure returns `False`) and a BUFFER
     retrude (a failure ends the rounds: `state_err` and key851 return `False`, else IDLE);
     `G91`, `G0 E-10 F60`, `G90`; a MATERIAL retrude (a failure returns `False`); key863 if the
     extruder sensor still detects filament, else `True`.
  After the boxes, key852 if the extruder still detects filament.
- **Slot known.** IDLE, then the filament-error part (below; a result equal to `False` ends with
  `True`). With filament at the extruder: up to three rounds of a BUFFER retrude and a
  `Tn_Extrude(Tn_retrude, ..)` retract, and a fourth BUFFER after three good rounds; a failed
  BUFFER is handled as in the stuck case, then `G91`, `G0 E-10 F60`, `G90`. Then a MATERIAL
  retrude, with `make_material_loose()`, IDLE and one more try on failure.
- **Errors.** key848, key851, key852 and key863 as decoded; a path that reaches the end of the
  method reads the extruder sensor once more there (key863).
- **The value.** `False` after an error that ends the flow, `True` otherwise; key848 returns the
  last retrude's result (`True` after a loaded slot before it, else the failed BUFFER's `False`).

`box_retrude_material_filament_err_part` (3309-3335): when the last slot's material bit is clear
(a slot that ran out) it sends PRINT, sets `filament_useup`, runs `extrusion_all_materials()`,
marks the slot `'none'`, updates the lists and `update_Tnn_map()`, clears the flags and returns
`False`.

`break_box_extruder_retrude(length)` (4009-4020): IDLE, a BUFFER retrude, then
`check_and_extrude(length, 300, wait=False)`.

**`filament_err_tighten_up_event`** (3908-3948), queued on each FILAMENT_ERR transition:
1. It polls every 5 s until the slot's connection sensor clears, then every 3 s until the
   extruder has moved 120 mm.
2. It then sends IDLE and TIGHTEN_UP ENABLE.
3. While printing, it sends TIGHTEN_UP DISABLE when new material with a vender appears.

Neither poll has a bound (S `BoxAction.filament_err_tighten_up_event/*`; issues).

### Flushing

- **`Tn_Extrude(extrude, velocity, temp, max_temp=None, percent=None, tnn=None)`**
  (3051-3148):
  - **Start.** The heat-up wait, then `G91` and no `G90` of its own.
  - **One extrusion.** Without `percent`, or with one entry, and with no slot or a negative
    length: one extrusion.
  - **Flush segments.** With a slot: the flush segments of `cal_flush_list`, each with a
    measuring-wheel read, `blow()` and a wipe. key845 when the wheel moved less than
    `|diff_length|`.
  - **Multi-percent.** With several `percent` entries: one extrusion per entry with `blow()`,
    `nozzle_clean()` and `go_to_extrude_pos()`, and the wheel checked every
    `2 * buffer_empty_len` mm when a slot is given.
  - **Relative mode.** It returns with `G91` in force on several paths (issues; S
    `BoxAction.Tn_Extrude/*`).
- **`material_flush(..)`** (3757-3771): `Tn_Extrude`, then, unless it returned `False`,
  `move_to_safe_pos()` and the fan restored.
- **`extrusion_all_materials()`** (1783-1835) purges what is left in the tube:
  - heat-up when paused or cold, using the `PRINTER_PARAM` `hotend_temp` while paused when it is
    non-zero (the board defines it as `0`, `gcode_macro.cfg:17`);
  - per pass, `go_to_extrude_pos()`, an 80 mm extrusion, `M400`, `blow()`,
    `nozzle_clean(circle=False)`;
  - it stops one pass after the extruder sensor clears, or at `max_tube_length`: 38 passes,
    3040 mm;
  - then `set_cool_temp()` and IDLE (S `BoxAction.extrusion_all_materials/*`).
- **`is_use_ending_material_flush(**recode_err)`** (3880-3907): `SET_FILAMENT_SENSOR
  SENSOR=filament_sensor ENABLE=0`, `M400`, `extrusion_all_materials()`. On failure it records
  the given error (which turns the sensor on again for `filament_err`) and returns `False`; else
  it marks an empty slot `'none'`, updates the map, clears the flags and `last_cmd`, and returns
  `True`.

### Refill

- **`check_material_refill()`** (1764-1782):
  - with a recorded `filament_err`, IDLE to its box;
  - with `box_filament_err`, `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0`, and, when
    the ending material is in use, it queues `material_auto_refill`.
  On the board it runs as the runout G-code of `[filament_switch_sensor filament_sensor]`, after
  the runout handler's pause (`printer.cfg:165-174`; stock `filament_switch_sensor.py:44-62`).
- **`material_auto_refill(eventtime)`** (1686-1763), a reactor callback:
  1. With auto-refill on and a `last_cmd`, it finds the same material and colour in
     `same_material`.
  2. It takes the first available slot after `last_cmd`, else index 0 again.
  3. It remaps every tool on the emptied slot with `BOX_MODIFY_TN`.
  4. It runs the new slot's T-command with `run_script_from_command`: a full tool change from the
     callback, outside the G-code mutex (S `BoxAction.material_auto_refill/next_later_slot`;
     issues, medium).
  With no match, it builds key839.
- **`update_Tnn_map()`** (3849-3879): remaps the tools of `last_cmd` to the group's first slot
  when that slot is available. Its callers have taken the slot that ran out from the group. It asks
  only about that first slot (issues).

### RFID scrap check

A GET_RFID reply for a slot mask queues `generate_check_preloading_scrap_slot_func(addr,
slots)`, which waits 8 s and calls `check_preloading_scrap_slot` (1370-1390).
- When the box's `slot_rfid_scrap` bits overlap the slots, it builds key890.
- key890 is never suppressed as a repeat, and runs the `error` G-code from that callback (S
  `BoxAction.check_preloading_scrap_slot/via_callback`, `/scrap_hit_printing_lifted`; issues,
  medium).

### Power loss

- **`power_loss_restore()`** (3773-3801): from `tn_data.json`, sends `BOX_ENABLE_CFS_PRINT
  ENABLE=1` when `enable` is `1`, and restores `Tnn_map` and `last_cmd` (S
  `BoxAction.power_loss_restore/saved`).
- **`power_loss_clean()`** (3802-3830): removes those keys from the file. An unreadable file
  raises `UnboundLocalError` (S `/corrupt`; issues).

### Other helpers

| Method | Lines | Behaviour (S) |
|--------|-------|---------------|
| `is_material_available(tnn)` | 1679-1684 | a material sensor query, then the slot's bit as `True`/`False` (`/bit_set`) |
| `get_filament_sensor_detect()` | 3195-3203 | `True` with no sensor object; else the sensor's `filament_present == 1` (`/no_sensor`) |
| `get_five_way_sensor_detect()` | 3205-3214 | a connection query per connected box until one reports a bit (`/box_2`) |
| `filament_conflict_check(print_type)` | 3831-3847 | `(conflict, extruder, five_way)`: a conflict for `'cfs'` with five-way `False` and the extruder truthy, or `'rack'` with five-way `True` (`/cfs_conflict`) |
| `get_box_mode_and_wait()` | 3543-3560 | GET_BOX_STATE per connected box, then up to 60 s while it reports PRELOADING (`/preloading_stays`) |
| `extruder_extrude(tnn)` | 3752-3755 | clears `filament_useup`, returns `True`; no extrusion (`/useup_set`) |
| `update_filament_pos(tnn, data)` | 3235-3239 | the slot letter, or `'None'`, as the box's `filament` |
| `use_ending_material_flag_clear()`, `retrude_process_clear_flag()` | 3336-3348 | clear the ending-material flag (and a `filament_err`), and move `last_cmd` to `last_cmd_tmp` |
| `check_printing_used_material(addr, num)` | 1836-1874 | whether the print file uses that slot, or a slot whose saved type and colour match; `True` or `None` |
| `get_gcode_used_tnn()` | 1875-1892 | `{vtnn: tnn}` for every non-empty colour of the file's `default_filament_colour` |
| `check_same_box(tnn)` | 2234-2240 | no caller in stock |

## G-code commands

`MultiColorMeterialBoxWrapper.__init__` registers 111 G-code commands, in this order: 6 `BOX_*`
commands, the 32 tool-change closures `T1A`..`T4D` and `T0`..`T15`, 58 `BOX_*` commands from
`BOX_CREATE_CONNECT` to `BOX_GET_FLUSH_VELOCITY_TEST`, 9 `CR_BOX_*` commands and 6 dry commands
(init 260-374; g5 `__init__` 4037-4142; surface, `__init__`). With `[box] switch_pin` set it adds
`BOX_CUT_HALL_ZERO` and `BOX_CUT_HALL_TEST` inside that block, between `BOX_SHOW_FLUSH_LIST` and
`BOX_GET_FLUSH_VELOCITY_TEST` (113; g5 `__init__` 4111-4118, `init.switch_pin-set.txt`). No command gets a `desc` (surface). The screen app's string
`BOX_SET_FACTORY_MODE MODE=` is not registered by this or any other stock module (surface,
cross-module contract).

Parameter handling shared by every handler:

- All 111 are registered without `when_not_ready`, so stock gcode dispatches them only after
  `klippy:ready` (index, open item 3: `gcode.py:187-189`, `220-222`).
- They are extended commands (`gcode.py:476-502`). Creality's `get_int` and `get_float` raise
  `key251` when the parameter is absent and no default is given; with a default they return it as
  given, without the range check; a value that does not parse or is out of range becomes `None`
  after a warning (g5, "Webhooks, status and dry mode"; S
  `MultiColorMeterialBoxWrapper.cmd_material_flush/*` `/len_out_of_range`; S
  `cmd_set_pre_loading/open_power_on` `/tight_addr_absent`). `gcmd.get(..)` without a default
  raises `key251` (S `MultiColorMeterialBoxWrapper.cmd_get_flush_velocity_test/both`,
  `/missing_next`).
- "raw" below is `gcmd.get_command_parameters().get('<NAME>')`: the text as typed, or `None` (g5,
  "G-code handlers, half 1", forwarders). Names compared with it are case-sensitive.
- `#` ends the argument text in the extended-command parser, so `SCV=#FF0000` arrives empty
  (g5 `cmd_get_flush_len`; `gcode.py:476-500`).
- An exception other than a `CommandError` out of a handler is answered with `key60` and shuts
  klippy down (`gcode.py:341-347`; g5, "Webhooks, status and dry mode"). "shutdown" below means
  this.
- `ADDR` is `gcmd.get_int('ADDR', minval=1, maxval=4)` unless a row says otherwise: absent raises
  `key251`, out of range is passed on as `None` (g5, "G-code handlers, half 1"; S
  `cmd_get_version_sn/plain`, `/addr_out_of_range`).
- "IDLE frame" and "PRINT frame" are `box_action.communication_set_box_mode(<box>, 'IDLE')` and
  `communication_set_box_mode(<box>, 'PRINT', num=<slot letter>)` (lower half, see the CFS flows
  chapter).
- A recorded error is `box_save.recode_err(<name>, ..)`; "queued" means the command line
  (`gcmd.get_commandline()`) appended to `box_save.error_next_macro`, which
  `macro_err_retry_process` replays (section "Errors and retries").

### Tool change

| Command | Parameters | Calls | Effect |
|---------|-----------|-------|--------|
| `T0`..`T15` | none (`gcmd` is not read) | the `generate_Tn_func` closure: `Tn_action(Tn_map['T<n>'])` | sets `Tn_action_flag` around the change |
| `T1A`..`T4D` | none | the `generate_Tnn_func` closure: `Tn_action('T<b><s>')` | `Tn_action_flag` untouched |

Evidence: init 267-298; g5 `generate_Tn_func.<locals>.function` 4216-4228,
`generate_Tnn_func.<locals>.function` 4201-4209. Details in section "Tool change".

### Tool-change steps and helpers

| Command | Parameters | Calls and effect | S |
|---------|-----------|------------------|---|
| `BOX_MODE_WAIT` | none | `get_box_mode_and_wait()` | `cmd_box_mode_wait/plain` |
| `BOX_CUT_MATERIAL` | none | `cut_material()`; a falsy result: `set_cool_temp()`, records `macro_cut_err`, then `box_state.clear_e_err()` when `extrude_err` is set, else queued. No `box_save.error` precheck | `cmd_cut_material/plain`, `/failed`, `/failed_extrude_err` |
| `BOX_MOVE_TO_CUT` | none | `move_to_cut()`; `False`: `clear_e_err()` only, nothing recorded or queued | `cmd_move_to_cut/plain`, `/failed` |
| `BOX_RETRUDE_MATERIAL` | none | with no error recorded: `box_retrude_material()`; a truthy result: `set_cool_temp()`, done; otherwise `set_cool_temp()`, records `macro_retrude_err`, queued. With an error recorded: only queued | `cmd_box_retrude_material/plain`, `/failed`, `/error_set` |
| `BOX_EXTRUDE_MATERIAL` | `TNN` raw | with no error recorded: an unknown `TNN` logs `TNN[<tnn>] not in Tnn gcode` and stops, nothing queued; `box_extrude_material(TNN)` (`None` when absent); a falsy result: `set_cool_temp()`, records `macro_box_extrude_err` with `tnn=TNN`, queued. With an error recorded: only queued | `cmd_box_extrude_material/tnn_absent`, `/tnn_known`, `/tnn_unknown`, `/failed`, `/error_set` |
| `BOX_EXTRUDER_EXTRUDE` | `TNN` raw | as `BOX_EXTRUDE_MATERIAL`, with `extruder_extrude(TNN)` and `macro_extruder_extrude_err` | `cmd_extruder_extrude/tnn_known`, `/tnn_unknown`, `/error_set` |
| `BOX_RETRUDE_MATERIAL_WITH_TNN` | `TNN` raw | `go_to_extrude_pos()`; with filament at the extruder sensor `Tn_Extrude(Tn_retrude, Tn_retrude_velocity, Tn_extrude_temp)`, `G91`, `G0 E-15 F120`, `G90`. Unknown `TNN`: warning, stop. Absent: answers `[box] retrude, no tnn`, then per connected box an IDLE frame and `communication_retrude_process(<box>, '0', 'MATERIAL')`. Known: IDLE frame to its box, `communication_ctrl_connection_motor_action(<box>, 'STOP')`, `communication_retrude_process(<box>, <letter>, 'MATERIAL')`. Both arms then move `last_cmd` to `last_cmd_tmp` and set `last_cmd = None` | `cmd_retrude_material_with_tnn/tnn_known`, `/filament_detected` (`Tn_Extrude(-60, (360,), 220)`), `/tnn_absent`, `/tnn_unknown`; board values `cmd_retrude_material_with_tnn/board_retrude` (`Tn_Extrude(-10, (600,), 220)`) |
| `BOX_EXTRUSION_ALL_MATERIALS` | none | `extrusion_all_materials()`; `False`: `clear_err()`, `clear_e_err()`, records `macro_extrusion_all_materials_err`; otherwise `last_cmd` to `last_cmd_tmp`, `last_cmd = None`, `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0` | `cmd_extrusion_all_materials/plain`, `/failed` |
| `BOX_GO_TO_EXTRUDE_POS` | none | `go_to_extrude_pos()` | `cmd_go_to_extrude_pos/plain` |
| `BOX_MOVE_TO_SAFE_POS` | none | `move_to_safe_pos()` | `cmd_move_to_safe_pos/plain` |
| `BOX_NOZZLE_CLEAN` | `CIRCLE` int, default `1`, 0-1 | `nozzle_clean(circle=(CIRCLE != 0))`; out of range gives `None`, so `circle=True` | `cmd_nozzle_clean/absent`, `/circle_0`, `/out_of_range` |
| `BOX_BLOW` | none | `blow()` | `cmd_blow/plain` |
| `BOX_SAVE_FAN` | none | `box_save.save_fan()` | `cmd_save_fan/plain` |
| `BOX_RESTORE_FAN` | none | `box_save.restore_fan()` | `cmd_restore_fan/plain` |
| `BOX_SET_TEMP` | none | with an error recorded: warning `skip BOX_SET_TEMP due to error: <error>`; else `box_action.set_temp()` | `cmd_set_temp/plain`, `/error_set` |
| `BOX_CHECK_MATERIAL_REFILL` | none | `check_material_refill()` | `cmd_check_material_refill/plain` |
| `BOX_ENABLE_AUTO_REFILL` | `ENABLE` int, default `1` | `Tn_data['auto_refill'] = ENABLE`; a value that does not parse stores `None`, which `get_status` then reports | `cmd_set_enable_auto_refill/absent`, `/zero`, `/text` |
| `BOX_MODIFY_TN` | `T1A`..`T4D`, each raw | each value that is a slot name remaps that slot in `box_state.Tnn_map`; then `update_tn_save_data('tnn_map', tnn_map=Tnn_map, save=True)` rewrites `tn_data.json`, also when nothing changed | `cmd_modify_Tnn_map/remap` (`T1A=T2B` taken, `T1B=t2b` and `T1C=T9Z` ignored), `/nothing` |

Evidence: g5, "G-code handlers, half 1" and "half 2" (`cmd_cut_material` 4255-4265,
`cmd_box_retrude_material` 4272-4281, `cmd_box_extrude_material` 4282-4296,
`cmd_retrude_material_with_tnn` 5391-5420, `cmd_extrusion_all_materials` 5507-5517,
`cmd_set_temp` 4248-4252, `cmd_set_enable_auto_refill` 5456-5457, `cmd_modify_Tnn_map`
5179-5185, the forwarders). The `box_action` callees `get_box_mode_and_wait`, `cut_material`,
`set_cool_temp`, `move_to_cut`, `box_retrude_material`, `box_extrude_material`,
`extruder_extrude`, `go_to_extrude_pos`, `Tn_Extrude`, `extrusion_all_materials`,
`move_to_safe_pos`, `nozzle_clean`, `blow`, `check_material_refill` and the `communication_*`
methods are lower half, see the CFS flows chapter.

- The board's `[homing_override]` (`sensorless.cfg:138-212`) runs `BOX_GO_TO_EXTRUDE_POS` and
  `BOX_NOZZLE_CLEAN` in its Z block on a `G28` while Z is not homed, so a plain `G28` re-enters
  these two handlers under `G28`'s own command; `CR_BOX_WASTE` also runs `BOX_GO_TO_EXTRUDE_POS`
  (g5, "G-code handlers, half 2", forwarders).
- The `macro_*` handlers test results by truth value (`if ret:`), so `None` counts as a failure
  there (g5 `cmd_box_retrude_material` 4275, `cmd_cut_material` 4257).

### Flush

| Command | Parameters | Calls and effect | S |
|---------|-----------|------------------|---|
| `BOX_MATERIAL_FLUSH` | `LEN` int, default `Tn_extrude` (`140`), 0-200; `VELOCITY` raw, comma-separated ints; `TEMP` int, default `Tn_extrude_temp` (`220`), from the heater's `min_extrude_temp` to its `max_temp`; `PERCENT` raw, comma-separated ints | `material_flush(LEN, VELOCITY, TEMP, PERCENT)`, then `check_and_extrude(-5, 360)` and `clear_e_err()` when that returns `False`. A `VELOCITY` or `PERCENT` that does not parse answers `warning: get velocity failed, velocity: None` (or the `percent` text) and falls back to `Tn_extrude_velocity` or `Tn_extrude_percent`. An out-of-range `LEN` or `TEMP` is passed as `None`. The fourth positional argument lands in `material_flush`'s `max_temp`; `percent` and `tnn` keep their defaults | `cmd_material_flush/defaults` (`material_flush(140, (360,), 220, (1,))`), `cmd_material_flush/all_given` (`material_flush(100, [300, 200], 230, [60, 40])`), `/len_out_of_range`, `/temp_out_of_range`, `/velocity_text`, `/extrude_failed` |
| `BOX_MATERIAL_CHANGE_FLUSH` | `LAST_TNN`, `TNN` raw | with no error recorded: `LAST_TNN` defaults to `box_save.last_cmd_tmp`, `TNN` to `box_save.last_cmd` (warning `tnn and last_cmd are None` when that is `None` too); a name not in `Tnn_map` logs `TNN[..] or LAST_TNN[..] not in Tnn gcode` and stops; `material_change_flush(LAST_TNN, TNN)`, then `set_cool_temp()`; a falsy result also records `macro_flush_err` and queues. With an error recorded: only queued. An exception propagates without `set_cool_temp()` | `MultiColorMeterialBoxWrapper.cmd_material_change_flush/*` `/given`, `/failed`, `/error_set`, `/from_save`, `/both_None`, `/unknown_tnn` (`t1b`), `/unknown_last`, `/raises` |
| `BOX_TN_EXTRUDE` | none | `Tn_Extrude(Tn_extrude, Tn_extrude_velocity, Tn_extrude_temp, Tn_extrude_percent)`, four positional arguments against `Tn_Extrude(self, extrude, velocity, temp, max_temp, percent, tnn)`: `Tn_extrude_percent` lands in `max_temp` | `cmd_Tn_Extrude/plain` (`Tn_Extrude(140, (360,), 220, (1,))`) |
| `BOX_GET_FLUSH_LEN` | `SCV`, `TCV` raw, six hex digits `RRGGBB` | a length other than 6 answers `warning, the length of "SCV" is not 6` (or `TCV`) and stops; pairs are read from index 0; answers `scv: [..]` and `tcv: [..]`, then `box_action.get_flush_len(scv, tcv)`, which answers the volume and length | `MultiColorMeterialBoxWrapper.cmd_get_flush_len/*` `/both` (`scv: [255, 0, 0]`, `tcv: [0, 255, 0]`, `flush_volume: 443, nozzle_volume: 183`, `flush_len: 260.833333`), `/scv_missing` (`TypeError` from `len(None)`, shutdown), `/scv_short`, `/tcv_short`, `/scv_not_hex` (`ValueError`) |
| `BOX_GENERATE_FLUSH_ARRAY` | `FLUSH_ARRAY` raw: rows split by `_`, values by `,` | answers `str: <text>` and `flush_array: <rows>` (empty values and rows skipped), then logs `flush_array[i][j]` for a 4 x 4 array; the array is not kept. Too few values raise `IndexError` after the answer, a non-integer `ValueError`, a missing parameter `AttributeError` | `MultiColorMeterialBoxWrapper.cmd_generate_flush_array/*` `/full`, `/empty_elements`, `/empty_row`, `/short`, `/text`, `/missing` |
| `BOX_SHOW_FLUSH_LIST` | `FLUSH_LENGTH` float, default `0` | `box_action.cal_flush_list(FLUSH_LENGTH, list)`, answers `flush_length: <list>` | `MultiColorMeterialBoxWrapper.cmd_show_flush_list/*` `/absent` (`[90]`), `/170` (`[90, 80]`), `/400` (`[100, 100.0, 100.0, 100.0]`), `/negative` (`[90]`), `/text` (`TypeError`); board `box_need_clean_length: 70`: `cmd_show_flush_list/board_need_clean_70` (`[90, 80.0]`) |

Evidence: g5 `cmd_material_flush` 4311-4332, `cmd_material_change_flush` 4333-4354, `cmd_Tn_Extrude`
5354-5358, `cmd_get_flush_len` 5361-5376, `cmd_generate_flush_array` 5421-5438,
`cmd_show_flush_list` 5700-5704. `material_flush`, `check_and_extrude`, `Tn_Extrude` and
`set_cool_temp` are lower half, see the CFS flows chapter. `get_flush_len` and `cal_flush_list` on
`box_action` are the flush calculators that run for real in S.

- `BOX_GET_FLUSH_LEN` takes a bare `RRGGBB`; the tool change's own chain drops the first character
  of a colour (section "Tool change", flush length).

### Box transport and motor commands

Each command forwards to the one `communication_*` method named after it, or to `send_data`
(lower half, see the CFS flows chapter); the frames those build are described there.

| Command | Parameters | Call | S |
|---------|-----------|------|---|
| `BOX_SEND_DATA` | `CMD` int, default `10`, 0-32; `DATA` raw digits; `ADDR` int, default `None`, 1-4; `STATE` int, default `None`, 0-255; `TIMEOUT` int, default `5`, 1-120 | `send_data(addr, cmd, TIMEOUT, state, data)`: `ADDR`, `STATE`, `CMD` one byte each (`parse_num_to_byte`), `DATA` one byte per digit (`parse_num_string_to_byte`) or the `str` `''` when absent; `ADDR` absent or out of range becomes `0` (log `addr is None`), `STATE` absent `0` (answer `state is None`) | `cmd_send_data/defaults` (`send_data(b'\x01', b'\n', 5, b'\x00', '')`), `cmd_send_data/all_given` (`send_data(b'\x02', b'\x04', 7, b'\x03', b'\x00\x01\x00\x02')`), `/addr_out_of_range` (address 0), `/cmd_out_of_range` (`CMD=40` -> `None` -> `TypeError`, shutdown) |
| `BOX_CREATE_CONNECT` | `ADDR` | while `print_stats.state == 'printing'` nothing, `ADDR` not read; else `communication_create_connect(ADDR)` | `cmd_create_connect/standby`, `/printing` |
| `BOX_EXTRUDE_PROCESS` | `ADDR`; `NUM` raw; with `[box] version: 0` `TRIGGER` raw, with `version: 1` `STAGE` int, default `2`, 1-4 | `communication_extrude_process(ADDR, NUM, TRIGGER)`, or `(ADDR, NUM, STAGE)`: `STAGE` lands in the callee's `trigger` and `stage` stays `2`; any other `version` sends nothing, after `ADDR` and `NUM` were read (5240-5245, D only) | `cmd_extrude_process/version_0` (`(1, 'A', 'MATERIAL')`), `cmd_extrude_process/version_1_stage` (`(1, 'A', 3)`); `version` is compiled `0`, the board sets `1` (`box.cfg:42`) |
| `BOX_EXTRUDE_2_PROCESS` | `ADDR`; `NUM`, `TRIGGER` raw | `communication_extrude2_process(ADDR, NUM, TRIGGER)` | `cmd_extrude2_process/plain` |
| `BOX_RETRUDE_PROCESS` | `ADDR`; `NUM`, `TRIGGER` raw | `communication_retrude_process(ADDR, NUM, TRIGGER)` | `cmd_retrude_process/plain` (`(1, 'A', 'MATERIAL')`), `/raw_absent` (`(1, None, None)`) |
| `BOX_CTRL_CONNECTION_MOTOR_ACTION` | `ADDR`; `ACTION` raw | `communication_ctrl_connection_motor_action(ADDR, ACTION)` | `cmd_ctrl_connection_motor_action/plain` |
| `BOX_SET_BOX_MODE` | `ADDR`; `MODE`, `NUM` raw (`NUM` absent: `'0'`) | `communication_set_box_mode(ADDR, MODE, NUM)` | `cmd_set_box_mode/num_absent`, `/num_given` |
| `BOX_GET_BOX_STATE` | `ADDR` | `communication_get_box_state(ADDR)` | `cmd_get_box_state/plain` |
| `BOX_GET_BOX_MODE` | `ADDR` | `communication_get_box_mode(ADDR)` | `cmd_get_box_mode/plain` |
| `BOX_GET_BUFFER_STATE` | `ADDR` | `communication_get_buffer_state(ADDR)` | `cmd_get_buffer_state/plain` |
| `BOX_GET_RFID` | `ADDR`; `NUM` int, 0-15, required | `communication_get_rfid(ADDR, NUM)` | `cmd_get_rfid/plain`, `/num_missing` (`key251`) |
| `BOX_GET_REMAIN_LEN` | `ADDR`; `NUM` int, 0-15, required | `communication_get_remain_len(ADDR, NUM)` | `cmd_get_remain_len/plain`, `/num_missing` (`key251`) |
| `BOX_GET_VERSION_SN` | `ADDR` | `communication_get_version_sn(ADDR)` | `cmd_get_version_sn/plain`, `/addr_out_of_range` |
| `BOX_GET_HARDWARE_STATUS` | `ADDR` | `communication_get_hardware_status(ADDR)` | `cmd_get_hardware_status/plain` |
| `BOX_GET_FILAMENT_SENSOR_STATE` | `ADDR`; `POSITION` raw | `communication_get_filament_sensor_state(ADDR, POSITION)`, then answers `[box] filament sensor state: <%x>` from the stored bitmask (`subpart=POSITION.lower()`); `POSITION` absent or unknown raises after the request (shutdown) | `cmd_get_filament_sensor_state/material` (`[box] filament sensor state: a`), `/connections`, `cmd_get_filament_sensor_state/position_absent` (`AttributeError`), `/position_unknown` (`TypeError`) |
| `BOX_SET_PRE_LOADING` | `ADDR` int, default `0`, 1-4; `ACTION` raw; `NUM` int, default `0`, 0-15; `POWER_ON` raw | `POWER_ON=ENABLE`/`DISABLE` sets `box_save.preloading_poweron` `True`/`False`, anything else logs a warning. `ACTION=CLOSE`/`OPEN` sets `box_save.preloading_en` `False`/`True` and sends `communication_set_pre_loading(<box>, 0 or 1, NUM)` to each connected box 1-4; `RUN`/`TIGHT` send `(ADDR, 2 or 3, NUM)`; anything else logs a warning and stops, after the `POWER_ON` flag was set. An absent `ADDR` stays `0` | `cmd_set_pre_loading/open_power_on`, `/close_power_off`, `/run` (`set_pre_loading(2, 2, 3)`), `/tight_addr_absent`, `/action_lower_case` |
| `BOX_MEASURING_WHEEL` | `ADDR`; `ACTION` raw, `CLEAN` or `GET` | `communication_measuring_wheel(ADDR, ACTION)`; any other `ACTION`, lower case included, logs a warning | `cmd_measuring_wheel/clean`, `/get`, `/lower_case`, `/action_absent` |
| `BOX_TIGHTEN_UP_ENABLE` | `ADDR`; `ENABLE` raw, `ENABLE` or `DISABLE` | `communication_tighten_up_enable(ADDR, ENABLE)`; anything else logs a warning | `cmd_tighten_up_enable/enable`, `/disable`, `/lower_case`, `/absent` |
| `BOX_SET_CURRENT_BOX_IDLE_MODE` | none | with `box_save.last_cmd` set: an IDLE frame to its box; a `last_cmd` outside `Tnn_content` raises `KeyError` | `MultiColorMeterialBoxWrapper.cmd_BOX_SET_CURRENT_BOX_IDLE_MODE/last_None`, `/last_set`, `/unknown_last` |

Evidence: g5 `cmd_send_data` 5190-5207, `cmd_create_connect` 5232-5236, `cmd_extrude_process`
5237-5245, `cmd_get_filament_sensor_state` 5266-5270, `cmd_set_pre_loading` 5295-5325,
`cmd_measuring_wheel` 5326-5336, `cmd_tighten_up_enable` 5337-5347,
`cmd_BOX_SET_CURRENT_BOX_IDLE_MODE` 5525-5528, the forwarders of both halves.

- `BOX_SEND_DATA` sends any command 0-32 to any box address, motor commands included (g5
  `cmd_send_data`, WALL).

### Error and retry

| Command | Parameters | Calls | S |
|---------|-----------|-------|---|
| `BOX_TNN_RETRY_PROCESS` | none | `Tnn_retry_process()` | `cmd_Tnn_retry_process/plain` |
| `BOX_ERROR_CLEAR` | none | `error_clear()` | `cmd_error_clear/plain` |
| `BOX_ERROR_RESUME_PROCESS` | none | `error_resume_process()` | `cmd_error_resume_process/plain` |

Each wrapper drops the result and does not read `gcmd` (g5, "The four wrappers", 5387-5390,
5461-5464). `BOX_ERROR_CLEAR` and `BOX_TNN_RETRY_PROCESS` appear as strings in
`/usr/bin/master-server` (same). Details in section "Errors and retries".

### Lifecycle and power loss

| Command | Parameters | Calls and effect | S |
|---------|-----------|------------------|---|
| `BOX_START_PRINT` | none | per connected box 1-4: with `box_save.preloading_en`, `communication_set_pre_loading(<box>, 0, force=True)`; `communication_tighten_up_enable(<box>, 'DISABLE')`. Then `need_update_power_loss_info` `False` -> `True` | `cmd_box_start_print/none_connected`, `cmd_box_start_print/box_1_preloading`, `/power_loss_flag_cleared` |
| `BOX_END_PRINT` | none | per connected box: with `preloading_en`, `communication_set_pre_loading(<box>, 1, force=True)`; `communication_tighten_up_enable(<box>, 'ENABLE')`. Then every `Tnn_map` entry back to itself (memory only), `box_save.clear_resume_tnn()`, `need_update_power_loss_info` `False` -> `True`, `power_loss_clean()`, `Tn_data['enable'] = 1`, `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0` | `cmd_box_end_print/box_1_preloading`, `/none_connected` |
| `BOX_END` | none | `box_end()` (section "Lifecycle and connection") | `MultiColorMeterialBoxWrapper.cmd_box_end/plain` |
| `BOX_ENABLE_CFS_PRINT` | `ENABLE` int, 0-1, required | `0`: `Tn_data['enable'] = 0`, `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1`, `enable` 0 saved to `tn_data.json`. Any other value, the `None` of an out-of-range one included: `enable` 1, `ENABLE=0`, saved | `cmd_box_enable_CFS_print/disable`, `/enable`, `/out_of_range`, `/missing` (`key251`) |
| `BOX_POWER_LOSS_RESTORE` | none | `box_action.power_loss_restore()` | `cmd_power_loss_restore/plain` |
| `BOX_FIRST_POWER_ON_PRELOAD` | `ADDRS` int, default `0`: bit `i` selects box `i + 1` | per selected box: `communication_get_filament_sensor_state(<box>, 'MATERIAL')`; a material bitmask of `0` skips the box; otherwise `communication_set_pre_loading(<box>, 2, num=<mask>)`, `communication_get_rfid(<box>, num=<mask>)`, `communication_get_remain_len(<box>, num=<mask>)` | `cmd_first_power_on_preload/addrs_absent`, `/boxes_1_and_3` (`ADDRS=5`), `/addrs_text` (`TypeError`, shutdown) |
| `BOX_ENABLE_HEART_PROCESS` | `TNN` (`gcmd.get`, required) | `box_action.enable_heart_process(TNN)` | `MultiColorMeterialBoxWrapper.cmd_enable_heart_process/tnn` (`enable_heart_process('T2A')`), `/missing` (`key251`) |
| `BOX_DISABLE_HEART_PROCESS` | `TNN` (`gcmd.get`, required) | `box_action.disable_heart_process(TNN)` | the same two cases for `cmd_disable_heart_process` |

Evidence: g5 `cmd_box_start_print` 5465-5473, `cmd_box_end_print` 5474-5491,
`cmd_box_enable_CFS_print` 5493-5504, `cmd_first_power_on_preload` 5065-5078,
`cmd_enable_heart_process` 5641-5643, `cmd_disable_heart_process` 5637-5639, forwarders.
`enable_heart_process`, `disable_heart_process`, `power_loss_restore` and the `communication_*`
calls are lower half, see the CFS flows chapter.

- Callers: `gcode_macro.cfg:497` runs `BOX_START_PRINT`; `END_PRINT` runs `BOX_END`
  (`gcode_macro.cfg:637`); `gcode_move.py:636` runs `BOX_POWER_LOSS_RESTORE`; `get_connect_state`
  runs `BOX_FIRST_POWER_ON_PRELOAD` (g5 `cmd_box_start_print`, `box_end`, forwarders half 2,
  `cmd_first_power_on_preload`).

### Dry mode

| Command | Handler | Parameters |
|---------|---------|-----------|
| `BOX_SET_DRY_MODE` | `cmd_BOX_SET_DRY_MODE` | `ADDR` int, required; `MODE` int, default `0`; `NUM` int, default `1`; `TARGET_TEMP` int, default `38`; `TOTAL_TIME` int, required |
| `BOX_GET_DRY_MODE` | `cmd_BOX_GET_DRY_MODE` | `ADDR` int, required; `NUM` int, default `1` |
| `BOX_AUTO_SET_DRY_MODE` | `cmd_BOX_SET_AUTO_DRY_MODE` | `ADDR`; `ENABLE` default `0`; `TARGET_DRY_AND_HUMIDITY` default `35`; `TARGET_TEMP` default `None`; `TOTAL_TIME` default `30`; `KEEP_DRY_BIN_CHOICE` default `1` (all int) |
| `BOX_SET_AUTO_HUMIDITY_MODE` | `cmd_BOX_SET_AUTO_HUMIDITY_MODE` | `ADDR`; `ENABLE` default `0`; `KEEP_DRY_BIN_CHOICE` default `2` (all int) |
| `BOX_PAUSE_DRY` | `cmd_BOX_PAUSE_DRY` | `ADDR` int, required; `NUM` int, default `1` |
| `BOX_CONTINUE_DRY` | `cmd_CONTINUE_PAUSE_DRY` | `ADDR` int, required; `NUM` int, default `1` |

Here `ADDR` is read without a range (`gcmd.get_int('ADDR')`). Behaviour in section "Dry mode"
(g5 5862-6022; init 369-374).

### Test and debug

| Command | Parameters | Calls and effect | S |
|---------|-----------|------------------|---|
| `BOX_COMMUNICATION_TEST` | `COUNT` int, default `10`, 0-1000000; `TIMEOUT` float, default `0.1`, 0.0-1.0; `INTERVAL` float, default `0.1`, 0.01-1.0; `ADDR` int, 1-4, required; `NUM` int, 0-255, required | `communication_test(COUNT, TIMEOUT, INTERVAL, ADDR, NUM)` (lower half, see the CFS flows chapter) | `cmd_communication_test/plain`, `/addr_missing` (`key251`) |
| `BOX_TEST_MAKE_ERROR` | `ERROR_INDEX` int, default `255` | test errors (section "Errors and retries") | `MultiColorMeterialBoxWrapper.cmd_make_error/*` |
| `BOX_SHOW_ERROR` | none | answers `error: <box_save.error>, error_tnn: <box_save.error_tnn>` | `MultiColorMeterialBoxWrapper.cmd_show_error/plain` |
| `BOX_SHOW_TNN_INNER_DATA` | none | answers `Tn_data: <copy>`, where each slot's `color_value` is replaced by a colour name when `cv[1:7]` is a key of a fixed table of hex colours (characters 1-6, as in the flush chain) | `cmd_show_Tnn_data/named_colours` (`'0FF1E1E'` and `'#9CFF4F'` named `大红`, `草绿`; `'FF1E1E0'` kept), `/colour_not_str` (`TypeError`) |
| `BOX_MODIFY_TN_DATA` | `ADDR`; `NUM`, `PART`, `DATA` raw | `box_state.modify_Tn_data(ADDR, DATA, PART, NUM, cmd=True)` | `cmd_modify_Tn_data/list_part` (stored and saved), `/list_part_none` (memory only), `/scalar_part`, `/unknown_part` (warning), `/addr_out_of_range` (`TypeError`) |
| `BOX_MODIFY_TN_INNER_DATA` | `ADDR`; `NUM`, `PART`, `DATA` raw | `box_state.modify_Tn_inner_data(ADDR, DATA, PART, NUM)` without `subpart`, which the callee rejects: the command never stores anything | `cmd_modify_Tn_inner_data/filament_sensor` (`subpart error, None is not in range`) |
| `BOX_CUT_STATE` | none | `box_action.cut.state()` | `cmd_cut_state/plain` (`[box] cut sensor not detected`) |
| `BOX_GET_FLUSH_VELOCITY_TEST` | `LAST`, `NEXT` (`gcmd.get`, required) | `box_action.get_flush_velocity(LAST, NEXT)`, result dropped | `MultiColorMeterialBoxWrapper.cmd_get_flush_velocity_test/both`, `/missing_next` (`key251`) |
| `BOX_GET_GCODE_USED_TNN` | none | `box_action.get_gcode_used_tnn()` | `cmd_get_gcode_used_tnn/plain` |
| `BOX_UPDATE_SAME_MATERIAL_LIST` | none | `box_state.update_same_material_list()` | `cmd_update_same_material_list/plain` |
| `BOX_CUT_HALL_ZERO` (with `switch_pin` only) | none | `box_action.cut_hall_zero()` (lower half, see the CFS flows chapter) | `cmd_hall_zero/plain` |
| `BOX_CUT_HALL_TEST` (with `switch_pin` only) | none | `box_action.cut_hall_test()` (lower half, see the CFS flows chapter) | `cmd_hall_test/plain` |

Evidence: g5 `cmd_communication_test` 5209-5215, `cmd_make_error` 5665-5693, `cmd_show_error`
5696-5698, `cmd_show_Tnn_data` 5439-5455, `cmd_modify_Tn_data` 5217-5222,
`cmd_modify_Tn_inner_data` 5224-5229, `cmd_get_flush_velocity_test` 4179-4182, forwarders. The
two hall commands are not among the 111.

### `CR_BOX_*` (`M8200`)

The board's `M8200` macro sends these with a letter: `P`, `C`, `F` (`box.cfg:156-201`), `R`, `L`,
`W`, `O` (g5 `cmd_CR_BOX_PRE_OPT`; index, motion table). `M8200` never sends the `_EXTRA` forms
(issues, `CR_BOX_PRE_OPT_EXTRA`).

| Command | `M8200` | Parameters | Calls and effect | S |
|---------|---------|-----------|------------------|---|
| `CR_BOX_PRE_OPT` | `P` | none | `Tn_data['enable'] == 0` or `Tn_data['state'] != 'connect'`: nothing. Else `Tn_action_flag = True`; while printing `need_update_power_loss_info = False`; `set_flushing_sign()` (S: `M400`, `SET_LIMITS`, `M400`); with `is_use_ending_material` set, `is_use_ending_material_flush(err='cr_break_ending_flush_err')`, whose `False` returns `False` with the flag left `True`; `M400` | `cmd_CR_BOX_PRE_OPT/disabled`, `/not_connected`, `/printing`, `/standby`, `/ending_material`, `/ending_material_failed` |
| `CR_BOX_CUT` | `C` | none | with `last_cmd` set, or else filament at the extruder sensor: `break_move_to_cut()`; `False`: `clear_e_err()` when `extrude_err` is set, records `cr_break_cut_err`, returns `False`; then `M400` | `cmd_CR_BOX_CUT/nothing_loaded` (`M400` only), `/filament_detected`, `/last_set`, `/cut_failed`, `/cut_failed_extrude_err` |
| `CR_BOX_RETRUDE` | `R` | `LENGTH` float, default `0` | non-zero: with `last_cmd` set `break_box_extruder_retrude(LENGTH)`, else a log line; done. Zero (or `None` from text): `box_retrude_material()`; `False` records `cr_break_retrude_err` with `last_cmd` and returns `False`; then `M400` | `cmd_CR_BOX_RETRUDE/length_loaded` (`break_box_extruder_retrude(5.0)`), `/length_not_loaded`, `cmd_CR_BOX_RETRUDE/full`, `/full_failed`, `/length_text` |
| `CR_BOX_EXTRUDE` | `L` | `TNN` (`gcmd.get`, required) | `tnn = Tnn_map[TNN]` (`KeyError` when unknown); filament at the extruder sensor: a log line, done; `box_extrude_material(tnn)`, `False` records `cr_break_box_extrude_err` (`tnn`, `vtnn`) and returns `False`; `extruder_extrude(tnn)`, `False` records `cr_break_extruder_extrude_err` (`tnn`, `vtnn`) and returns `False`, an arm that never runs since `extruder_extrude` returns only `True` (g4 3752-3755); `M400` | `cmd_CR_BOX_EXTRUDE/sensor_true`, `cmd_CR_BOX_EXTRUDE/plain`, `/extrude_failed`, `/tnn_unknown`, `/tnn_missing` |
| `CR_BOX_WASTE` | `W` | none | `load_ai` not loaded: warning, done. Logs and answers `ai_switch`, `ai_waste_switch`, `t_command_count`. `load_ai.t_command_count < 2`: count + 1, done. Count reset to 0; `int(ai_waste_switch) != 1`: done. Else `LOAD_AI_NOZZLE_CAM_POWER_ON`, `BOX_GO_TO_EXTRUDE_POS`, `M400`, `G91`, `G1 X-2 F12000`, `M400`, `G1 X9 F12000`, `M400`, `G4 P2000`, `M400`, answer `WILL LOAD_AI_DEAL`, `LOAD_AI_DETECT_WASTE`, `LOAD_AI_NOZZLE_CAM_POWER_OFF`, `G1 X-7`, `M400`, `G90` | `cmd_CR_BOX_WASTE/no_load_ai`, `/count_low`, `/waste_off`, `/runs`, `cmd_CR_BOX_WASTE/detect_raises` |
| `CR_BOX_FLUSH` | `F` | `TNN` (`gcmd.get`, required) | `tnn = Tnn_map[TNN]`; `material_change_flush(box_save.last_cmd_tmp, tnn)`; `False` records `cr_break_flush_err` (`tnn`, `vtnn`) and returns `False`; `M400` | `cmd_CR_BOX_FLUSH/plain` (`material_change_flush('T1A', 'T1B')`), `/failed`, `cmd_CR_BOX_FLUSH/tnn_None` (`KeyError: 'None'`), `/tnn_empty` (`KeyError: ''`), `/tnn_missing` |
| `CR_BOX_END_OPT` | `O` | none | `Tn_action_flag = False`; while printing `need_update_power_loss_info = True`; `reset_flushing_sign()` (S: `M400`, `RESTORE_LIMITS`, `M400`) | `cmd_CR_BOX_END_OPT/printing`, `/standby` |
| `CR_BOX_PRE_OPT_EXTRA` | none | none | `z_down()`, `G90`, then `self.boxcfg` on the wrapper raises `AttributeError`: a shutdown | `cmd_CR_BOX_PRE_OPT_EXTRA/plain` |
| `CR_BOX_END_OPT_EXTRA` | none | none | `z_restore()`, `move_to_safe_pos()`, `M400` | `cmd_CR_BOX_END_OPT_EXTRA/plain` |

Evidence: g5 `cmd_CR_BOX_PRE_OPT` 5752-5765, `cmd_CR_BOX_CUT` 5766-5776, `cmd_CR_BOX_RETRUDE`
5777-5790, `cmd_CR_BOX_EXTRUDE` 5791-5806, `cmd_CR_BOX_WASTE` 5807-5839, `cmd_CR_BOX_FLUSH`
5840-5849, `cmd_CR_BOX_END_OPT` 5850-5856, `cmd_CR_BOX_PRE_OPT_EXTRA` 5747-5751,
`cmd_CR_BOX_END_OPT_EXTRA` 5857-5860. `break_move_to_cut`, `break_box_extruder_retrude`,
`box_retrude_material`, `box_extrude_material`, `extruder_extrude`, `is_use_ending_material_flush`,
`z_down`, `z_restore` and `move_to_safe_pos` are lower half, see the CFS flows chapter.

- `CR_BOX_WASTE` is the G-code twin of stock `load_ai.execute_toolhead_ai_waste_management`, which
  `Tn_action` calls; both use `load_ai.t_command_count` (g5 `cmd_CR_BOX_WASTE`).
- `CR_BOX_PRE_OPT` sets `Tn_action_flag` and nothing in it clears the flag, not its `False` return
  or an exception (S `/ending_material_failed`, `/print_stats_unbound`).
- `CR_BOX_EXTRUDE` also returns at once when no filament sensor is configured, since the detect
  call then reports `True` (S `cmd_CR_BOX_EXTRUDE/sensor_true`).

### Stock defects a caller can hit (commands)

From the issues file:

- `BOX_MATERIAL_FLUSH` and `BOX_TN_EXTRUDE` pass the percent list as `max_temp` (S
  `cmd_material_flush/all_given`, `cmd_Tn_Extrude/plain`).
- `BOX_EXTRUDE_PROCESS` with the board's `version: 1` passes `STAGE` as `trigger` (S
  `cmd_extrude_process/version_1_stage`).
- `BOX_MODIFY_TN_INNER_DATA` can never store anything (S
  `cmd_modify_Tn_inner_data/filament_sensor`).
- `BOX_GET_FILAMENT_SENSOR_STATE` without a valid `POSITION` sends the request, then shuts klippy
  down (S `cmd_get_filament_sensor_state/position_absent`, `/position_unknown`).
- `CR_BOX_PRE_OPT_EXTRA` always ends in a shutdown, after `z_down()` and `G90` (S
  `cmd_CR_BOX_PRE_OPT_EXTRA/plain`).
- `M8200 F` without a preceding `L` shuts klippy down: `box.cfg:193-196` sends `CR_BOX_FLUSH
  TNN={tnn}` with the macro variable `None` at start and `""` after each flush (S
  `cmd_CR_BOX_FLUSH/tnn_None`, `/tnn_empty`).
- `CR_BOX_WASTE` leaves relative mode on when anything between its `G91` and `G90` raises (S
  `cmd_CR_BOX_WASTE/detect_raises`).
- `CR_BOX_EXTRUDE` does nothing without a filament sensor configured (S
  `cmd_CR_BOX_EXTRUDE/sensor_true`).
- A FILAMENT_ERR reply to a request sent from almost any of these commands, with
  `Tn_action_flag` clear, `last_cmd` set and not (`auto_refill` with the print printing or
  paused), makes `send_data` call
  `run_script('BOX_EXTRUSION_ALL_MATERIALS')` under the G-code mutex the command already holds:
  G-code hangs (issues, high; the reply handling is lower half, see the CFS flows chapter). The
  commands that reach `send_data`, and the flag's state in each, are listed in g5, "`send_data`
  reachability and `Tn_action_flag`".
- Malformed input ends in a shutdown in several handlers: `BOX_GET_FLUSH_LEN` without `SCV`,
  `BOX_GENERATE_FLUSH_ARRAY` with a short array, `BOX_SEND_DATA CMD=40`,
  `BOX_FIRST_POWER_ON_PRELOAD` with a text `ADDRS` (the S rows of the tables above).

## Tool change (`T<n>`, `T<b><s>`)

A tool change is one `Tn_action(vtnn)` call: the 32 closures differ only in the checks before it
and in `Tn_action_flag`. `vtnn` is a slot name `T1A`..`T4D`; `Tnn_map[vtnn]` is the physical slot
it is mapped to (identity at construction, changed by `BOX_MODIFY_TN`); `Tn_map` maps the slicer
tools `T0`..`T15` to `T1A`..`T4D` in order (init, `box_state` attributes).

### The closures

`__init__` builds each closure with `generate_Tn_func(tn)` or `generate_Tnn_func(tnn)`, keeps it
as the attribute `cmd_<name>` and registers it (g5 `__init__` 4045-4051; init 267-298).

`T0`..`T15` (g5 `generate_Tn_func.<locals>.function` 4216-4228):

1. `Tn_data['enable'] == 0`: return (4217).
2. `Tn_data['state'] != 'connect'`: return (4219). The compiled `state` is `'None'` (init), so
   every `T` command does nothing until something stores `'connect'` (section "Lifecycle and
   connection").
3. `box_action.Tn_action_flag = True` (4221).
4. `vtnn = Tn_map['T<n>']` (`T1` gives `T1B` by default), `tnn = Tnn_map[vtnn]` (4222-4223).
5. `tnn`'s box not `'connect'`: warning `addr[<box>] is not connected`, return; the flag stays
   `True` (4224-4226).
6. `Tn_action(vtnn)`: the closure passes `vtnn`, not the mapped `tnn` (4227).
7. `Tn_action_flag = False` (4228), whatever the flag held before step 3.

There is no `try`: an exception out of `Tn_action` leaves the flag `True`. S
`MultiColorMeterialBoxWrapper.generate_Tn_func.function/*`: `/Tn_disabled`, `/Tn_box_not_connected`
(flag untouched), `generate_Tn_func.function/Tn_runs` (`Tn_action('T1B')`, flag set and cleared),
`/Tn_slot_not_connected` and `/Tn_action_raises` (flag left `True`).

`T1A`..`T4D` (g5 `generate_Tnn_func.<locals>.function` 4201-4209) make the same two checks, then
require the box of `Tnn_map['T<b><s>']` to be `'connect'` (warning `addr[T1] is not connected`
otherwise) and call `Tn_action('T<b><s>')`. They do not touch `Tn_action_flag`. S
`MultiColorMeterialBoxWrapper.generate_Tnn_func.function/*`: `/Tnn_disabled`,
`/Tnn_box_not_connected`, `/Tnn_slot_not_connected`, `generate_Tnn_func.function/Tnn_runs`
(`Tn_action('T1B')`), `/Tnn_action_raises` (propagates).

Both closures ignore `gcmd` and drop `Tn_action`'s result.

### `Tn_action_flag`

The flag's only writers in the blob: `BoxAction.__init__` (`False`), the `T0`..`T15` closure
(`True` at 4221, `False` at 4228), `CR_BOX_PRE_OPT` (`True`, 5757) and `CR_BOX_END_OPT` (`False`,
5853). Its readers are `send_data` (lower half, see the CFS flows chapter), `stats` (g5
`generate_Tn_func.<locals>.function`, flag writers) and `motor_control_wrapper`, which tests
`box_action.Tn_action_flag is False` (`klipper/modules/motor_control_wrapper.py:1200`, `:1263`; the stock
tree has no other reader, `command grep -a -r -l Tn_action_flag` over `/usr`).

- The first `T<n>` of a print clears the flag that `CR_BOX_PRE_OPT` set (4228 stores `False`).
- `T<b><s>`, `BOX_TNN_RETRY_PROCESS` and every other G-code handler run with the flag as found:
  `False` outside a print and after the print's first `T<n>` (g5, "`send_data` reachability and
  `Tn_action_flag`").

### `Tn_action(vtnn)`

g5 `Tn_action` 4583-4657; S `MultiColorMeterialBoxWrapper.Tn_action/*`.

Every call:

1. `last_tnn = box_save.last_cmd`, `tnn = Tnn_map[vtnn]` (4584-4585); an unknown `vtnn` raises
   `KeyError` before any call (S `/unknown_vtnn`).
2. `get_box_mode_and_wait()` (4586; lower half, see the CFS flows chapter).

**Same-slot shortcut** (4587-4605). It applies when `last_tnn` is set, both names resolve to the
same `{'addr', 'num'}` (`get_Tnn_content`, compared with `==`), and `box_save.error` is `None` or
`'filament_err'`:

- With `box_state.is_continue_print` set (a power-loss resume): log `is_continue_print, last_tnn[..]
  is the same with tnn[..]`; if `get_filament_sensor_detect()` is truthy,
  `ret = power_loss_same_material_process(last_tnn, tnn, vtnn)` (below); when `ret` is truthy and
  `last_cmd` is set, `update_filament_pos(last_cmd, last_cmd)` and `Tn_data['filament'] = 1`;
  return `ret` as is. With the sensor empty the full change follows (S `/resume_same_slot`,
  `/resume_same_slot_failed`, `/resume_same_slot_empty`).
- Otherwise, if `get_filament_sensor_detect() is True`:
  `quickly_wait_heating(get_material_target_temp(tnn))`, log, return `True` with no change (S
  `/same_slot_filament`). Any other result falls through to the full change (S
  `/same_slot_no_filament`, `/same_slot_other_err`; `/same_slot_filament_err` shows that
  `filament_err` counts as no error).

**Full change** (4607-4657):

3. Clears `is_continue_print` (4607-4608).
4. `box_save.save_printer_accel(gcode_move.speed * 60, toolhead.get_max_accel(),
   gcode_move.speed_factor)` (4609), which sends `M220 S100` (S `Tn_action/change`).
5. `z_down()` (4611), `box_save.save_fan()` (4612).
6. With `box_action.is_use_ending_material` set:
   `is_use_ending_material_flush(err='z_err_extrusion_all_materials_err', vtnn=vtnn)`; `False`
   returns `False` (4614-4617; S `/ending_material`, `/ending_material_failed`).
7. With `last_cmd` not `None`, or else filament at the extruder sensor (`last_cmd` set cuts without
   asking the sensor): `cut_material()` (4619-4620). On `False`: with `box_state.extrude_err` set,
   `clear_e_err()` and `recode_err('e_err_cut_err', last_tnn, tnn)`, else
   `recode_err('cut_err', tnn=tnn, vtnn=vtnn)`; return `False` (4621-4627). After the cut:
   `go_to_extrude_pos()`, `check_and_extrude(8, 300)` (4628-4629). With nothing loaded and no
   filament seen: `go_to_extrude_pos()` only (4631). S `/first_load`,
   `/first_load_filament_present`, `Tn_action/change`, `Tn_action/cut_failed`,
   `/cut_failed_extrude_err`.
8. `box_retrude_material()`; `False`: `recode_err('retrude_err', last_tnn, tnn)`, `False`
   (4632-4635; S `/retrude_failed`).
9. `box_extrude_material(tnn)`; `False`: `recode_err('box_extrude_err', last_tnn, tnn)`, `False`
   (4636-4639; S `/extrude_failed`).
10. `extruder_extrude(tnn)`; `False`: `recode_err('extruder_extrude_err', last_tnn, tnn)`, `False`
    (4640-4643). `extruder_extrude` always returns `True` (S `BoxAction.extruder_extrude/useup_set`),
    so this arm is dead, as are the `extruder_extrude` failure arms of the retries,
    `error_resume_process`, `CR_BOX_EXTRUDE`, `cr_break_err_retry_process` and `BOX_EXTRUDER_EXTRUDE`.
11. With `load_ai` found at ready: `load_ai.execute_toolhead_ai_waste_management()` (4644-4645; S
    `/load_ai`).
12. `material_change_flush(last_tnn, tnn)` (below); `False`: `recode_err('flush_err', last_tnn,
    tnn)`, `False` (4646-4649; S `/flush_failed`).
13. `z_restore()`, `G92 E0`, `G90`, `box_save.restore_printer_accel()` (4650-4653). S
    `Tn_action/change`: `G0 F6000.00`, `M204 S5000`, `M220 S100.0` (from stock's `speed_factor`
    default `1/60`).
14. With `box_save.material_auto_refill_flag` set: the flag is cleared and `RESUME` sent
    (4654-4656; S `/auto_refill_resume`).
15. Return `True`.

`get_box_mode_and_wait`, `get_filament_sensor_detect`, `quickly_wait_heating`,
`update_filament_pos`, `z_down`, `is_use_ending_material_flush`, `cut_material`,
`go_to_extrude_pos`, `check_and_extrude`, `box_retrude_material`, `box_extrude_material`,
`extruder_extrude` and `z_restore` are lower half, see the CFS flows chapter.

**Failures are not unwound.** Every `return False` after step 4, and every exception, skips
`z_restore` and `restore_printer_accel`: `M220 S100` stays in force and the limits stay saved
(`6000.0`, `5000`, `100.0` in S `/cut_failed` and siblings) until a later successful
`Tn_action`, `flush_err_retry_process` (the only other caller of `restore_printer_accel`) or a box
`error(...)` sends and clears them (g5 `Tn_action`, "Not restored on failure"). A second
`Tn_action` overwrites limits left saved by a failed one with the current values (S
`Tn_action/resaves_after_failure`: `9000.0`/`4000`/`150.0` replaced by `6000.0`/`5000`/`100.0`).

### Flush length: `material_change_flush` and its chain

`material_change_flush(last_tnn, tnn)` (g5 `material_change_flush` 4493-4517) runs every flush of
a tool change, of `BOX_MATERIAL_CHANGE_FLUSH`, `CR_BOX_FLUSH`, the retries and
`error_resume_process`:

1. `M106 P0 S50`, `M400` (4495-4496).
2. `flush_len = get_flush_len(last_tnn, tnn)` (below).
3. `flush_velocity, flush_percent = box_action.get_flush_velocity(last_tnn, tnn)`;
   `last_temp, next_temp, flush_temp = box_action.get_flush_temp(..)`;
   `flush_max_temp` from `box_action.get_flush_max_temp(..)` (4500-4504).
4. `quickly_wait_heating(flush_temp)` (4506).
5. `material_flush(flush_len, flush_velocity, flush_temp, <max>, flush_percent, tnn)`, where
   `<max>` is `flush_max_temp` when `last_temp >= next_temp` and `flush_temp` otherwise
   (4507-4510). `False` returns `False`: no save, no `M104` (S `/flush_failed`).
6. `box_action.remain_material.save(color=<tnn's color_value>, type=<tnn's material_type>)`
   (4513-4514): the rack's remembered material becomes this slot's raw strings, which the next
   change reads as its source.
7. `M104 S<next_temp %d>`, return `True` (4516).

S `MultiColorMeterialBoxWrapper.material_change_flush/*`: `material_change_flush/to_hotter` (PLA
to PETG: `material_flush(.., 250, 250, ..)`, `remain_material.save(color='000FF00',
type='106002')`, `M104 S250`, `True`), `/to_cooler` (`flush_max_temp` as `max_temp`),
`/flush_failed`, `/unknown_tnn` (`KeyError`). `quickly_wait_heating` and `material_flush` are
lower half, see the CFS flows chapter; `get_flush_velocity`, `get_flush_temp` and
`get_flush_max_temp` are calculators that run for real in S.

`remain_material` is the `filament_rack` module's `RemainMaterial`, bound by
`BoxAction.find_objs` at `klippy:ready` (g5 `get_flush_len`, D).

**`get_flush_len(last_tnn, current_tnn)`** (g5 `get_flush_len` 4422-4491) picks, in this order:

1. `last_tnn is None` and `remain_material.color is None`: `Tn_extrude` (4425-4427).
2. Printing (`print_stats.state == 'printing'`) and `last_tnn` set: the slicer's matrix length
   `get_flush_length_from_gcode(last_tnn, current_tnn)` (below). When that is not `None`:
   - different material types (`is_different_type_material`, below): double it; return it when
     above `diff_material_type_min_flush_len` (`370`), else `370` (4438-4446);
   - same type: return it, or `box_first_clean_length + box_need_clean_length` (`90 + 80`) when
     it is below that floor (4448-4450).
   `None` falls through to step 3.
3. The colour path (4453-4491). The source colour is `remain_material.color`, the target colour
   `current_tnn`'s `color_value`. Either one `None` or in `['-1', 'none', 'unknown']` (exact
   match) returns `Tn_extrude`. Each colour is read as hex pairs starting at index 1, so the first
   character is dropped (`#RRGGBB` reads right). `box_action.get_flush_len(scv, tcv)` gives the
   length; `None` logs a warning and returns `Tn_extrude`. Then the same type rules as step 2,
   answering `different material type` and `flush_len: <%f>` on the console.

Comparisons are strict (`>` against the minimum, `<` against the floor). The skips and floors
return the config values themselves (`int`s by default), the computed paths a `float`. S
`MultiColorMeterialBoxWrapper.get_flush_len/*` (rack colour `'0FF0000'`, slot `T1B`):

| Case | Result |
|------|--------|
| `/last_None_color_None` | `140` |
| `/same_type`, `/last_None_color_set`, `/no_database` | `260.83` (volume `626` / 2.4) |
| `/different_type` | `521.67` |
| `/remain_colour_minus_1`, `/_none`, `/_unknown`, `/_None`, `/_one_pair`, `/_empty`, `/slot_colour_default` | `140` |
| `/remain_colour_hash` (`'#FF0000'`) | `260.83` |
| `get_flush_len/remain_colour_None_string` (`'None'`), `/remain_colour_upper_unknown` (`'Unknown'`) | `ValueError` |
| `/remain_colour_int` | `TypeError` |
| `/remain_colour_bare_rrggbb` (`'FF0000'` read as `[240, 0, 0]`), `/slot_colour_bare` (`'00FF00'`) | `264.17`, `257.5` |
| `/printing_gcode_same_low` | `170` (the floor, an `int`) |
| `/_same_floor`, `/_same_high` | `170.0` (not below the floor), `300.0` |
| `/_different_low`, `/_different_edge` | `370` (`2 * 185.0` is not above) |
| `/_different_high` | `600.0` |
| `/printing_gcode_None`, `/printing_last_None` | the colour path |
| `/unknown_tnn` | `KeyError` |

With the board's `box_need_clean_length: 70` the same-type case returns `165.0` where the default
floor gives `170` (S `get_flush_len/board_need_clean_70`).

**`get_flush_length_from_gcode(last_tnn, current_tnn)`** (g5 `get_flush_length_from_gcode`
4355-4406) reads the print file's flush matrix:

1. `virtual_sdcard.get_gcode_flush_para()`, which returns the slicer metadata's `flush_para` or
   `None` (`virtual_sdcard.py:984-990`, `metadata.py:410-423`). `None`: warning `Error in getting
   flushing parameters`, `None`.
2. `flush_multiplier` (a missing key raises `KeyError`; `None` counts as `1`).
3. `flush_volumes_matrix`: `None` or fewer than 2 entries gives the warning `gcode has no flush
   parameters` and `None`; a length that is not a square gives `flushing parameter format is
   abnormal` and `None`. Otherwise it is reshaped to `n x n`.
4. Each slot becomes a matrix index: the `k` of the first `T<k>` in `Tn_map` whose
   `Tnn_map[Tn_map['T<k>']]` equals it. A slot with no such `k`, or `k >= n`, gives the warning
   `The box address does not comply with the rules, last_tnn: ..` (or `current_tnn`) and `None`.
5. `material_volume_to_length(matrix[last][current]) * flush_multiplier`, answered as
   `flush_volume: %f, flush_len: %f` and returned.

S `MultiColorMeterialBoxWrapper.get_flush_length_from_gcode/*`: `/para_None`, `/matrix_None`,
`/one_material`, `/not_square` (each `None`), `/multiplier_None` (`T1A` -> `T1B`, `120 / 2.4 =
50.0`), `/multiplied` (`250 / 2.4 * 1.5 = 156.25`), `/missing_multiplier`, `/last_unknown`,
`/last_None`, `/last_out_of_range`, `/current_out_of_range` (each `None`), `/remapped`
(`Tnn_map['T1A'] = 'T2A'`: slot `T2A` resolves to index 0). A remapped slot therefore uses the
slicer's row of the tool mapped to it.

**`is_different_type_material(last_tnn, current_tnn)`** (g5 `is_different_type_material`
4407-4421):

1. `get_material_type(last_tnn, type=remain_material.type)` and `get_material_type(current_tnn)`;
   either `None` gives `False`.
2. Neither name contained in the other (substring test both ways): `True`.
3. The two target temperatures (`get_material_target_temp`, the last one with
   `type=remain_material.type`) more than 10 apart (`> 10`, strict): `True`; else `False`.

S `MultiColorMeterialBoxWrapper.is_different_type_material/*`: `/same_name_same_temp` (`False`),
`/disjoint_names` (PLA, PETG: `True`), `/substring_close` (PLA, PLA-CF, 215/221: `False`),
`/same_name_far` (215/235: `True`), `/same_name_10` (215/225: `False`), `/unknown_id` and
`/no_database` (`False`: without the material database every change counts as the same type),
`/remain_type_None_uses_slot`.

### `flush_material(velocity=300)`

g5 `flush_material` 4519-4540; its only caller is `power_loss_same_material_process` (4556),
without an argument.

1. `go_to_extrude_pos()`.
2. Speed: `velocity`; with `remain_material` bound,
   `get_material_max_extrusion_speed(type=remain_material.type)`, used as `speed * 60 * 0.8` when
   truthy, else `velocity`. `remain_material` is the rack's `RemainMaterial` after ready, which
   has no `__bool__` or `__len__`, so the test is false only for `None`.
3. Segments: `cal_flush_list(Tn_extrude, list)`.
4. Per segment: `check_and_extrude(<segment>, speed, wait=True)`, `blow()`; with
   `box_save.error` set, warning `error: <error>` and return `False`; `nozzle_clean(circle=False)`
   after every segment but the last, `nozzle_clean()` after the last.
5. `move_to_safe_pos()`; the method then returns `None`, never `True`.

`check_and_extrude`'s own `False` is ignored; only `box_save.error` stops the loop. S
`MultiColorMeterialBoxWrapper.flush_material/*`: `flush_material/remain_bound` (`[90, 80]` at the
database speed, `nozzle_clean(circle=False)` then `nozzle_clean()`, `None`), `/velocity_given`,
`/remain_unbound`, `/remain_type_unknown` and `/no_database` (speed `velocity`), `/one_segment`
(`Tn_extrude` 100), `/error_after_first` (`False`, no `move_to_safe_pos`); board
`flush_material/board_need_clean_70` (`[90, 70]`). `go_to_extrude_pos`, `check_and_extrude`,
`blow`, `nozzle_clean` and `move_to_safe_pos` are lower half, see the CFS flows chapter.

### `power_loss_same_material_process(last_tnn, tnn, vtnn)`

g5 `power_loss_same_material_process` 4541-4581; called by `Tn_action` on a power-loss resume onto
the same slot with filament at the extruder sensor.

1. Reads the slot's box sensors: `communication_get_filament_sensor_state(<box>, 'MATERIAL')`,
   then `'CONNECTIONS'`, and the two stored bitmasks. The slot's bit is `1 << {A:0, B:1, C:2,
   D:3}[letter]`.
2. Both bitmasks have the bit: when `Tn_data['filament_useup']` is set it is reset to `0`,
   `update_filament_pos(tnn, tnn)` runs and `Tn_data['filament'] = 1`; then a PRINT frame,
   `flush_material()`. `False`: `clear_e_err()`, `recode_err('e_err_tn_extrude_err', tnn=tnn,
   vtnn=vtnn)`, return `False`. Otherwise `is_continue_print = False`, return `True`.
3. Only the connection bitmask has the bit: a PRINT frame, then step 4.
4. Restore path (also when neither has the bit): the saved `material_type` and `color_value` are
   copied from the save data back into `Tn_data`; `extrusion_all_materials()`;
   `completion = reactor.register_callback(box_action.material_auto_refill)` and
   `completion.wait()` (4576-4577). The callback runs from a reactor timer, and `wait()` returns
   when it completes; a callback that raises is logged by the reactor and never completes, so
   this wait then never returns (`reactor.py:31-55`, `166-172`; issues, auto-refill). With the
   extruder sensor then reporting `False`: `recode_err('filament_err', last_tnn, tnn,
   addr=<box>, filament_sensor_enable=False)` (no `SET_FILAMENT_SENSOR` from that record).
   Return `True`.

S `MultiColorMeterialBoxWrapper.power_loss_same_material_process/*` (`'T1A', 'T1B', 'T1B'`, bit 1
= slot B): `/both_sensors_useup`, `/both_sensors_not_useup`, `/both_sensors_flush_failed`,
`/other_slot_bits` and `/connection_only` (restore path), `/neither_filament_absent`,
`/unknown_tnn` (`KeyError`). `communication_get_filament_sensor_state`, `update_filament_pos`,
`extrusion_all_materials` and `material_auto_refill` are lower half, see the CFS flows chapter.

### Stock defects a caller can hit (tool change)

From the issues file:

- `T0`..`T15` clear `Tn_action_flag` unconditionally, so a print's first `T<n>` clears what
  `CR_BOX_PRE_OPT` set; they leave it `True` when the slot's box is not connected or `Tn_action`
  raises (S `generate_Tn_func.function/Tn_runs`, `/Tn_slot_not_connected`, `/Tn_action_raises`).
- Colour strings `'None'` and `'Unknown'` raise `ValueError` out of the tool change; the chain
  skips only `'-1'`, `'none'`, `'unknown'` and `None` (S
  `get_flush_len/remain_colour_None_string`, `/remain_colour_upper_unknown`).
- A bare `RRGGBB` colour gives a wrong flush length without an error, while `BOX_GET_FLUSH_LEN`
  takes that form (S `/remain_colour_bare_rrggbb`, `/slot_colour_bare`,
  `cmd_get_flush_len/both`).
- A failed tool change leaves `M220 S100` in force; after a failure whose callee built no
  `error`, nothing on `Tn_action`'s path restores it (S `Tn_action/cut_failed`).
- A retried tool change loses the saved speed factor: the retry's `save_printer_accel` overwrites
  the values the failed attempt saved, so success restores `M220 S100.0` (S
  `Tn_action/resaves_after_failure`).
- The flush temperatures come from `remain_material.type`, never from `last_tnn` (issues,
  `get_flush_temp` and `get_flush_max_temp`; reachable on every flush).

## Lifecycle and connection

The wrapper wakes on `klippy:ready`, starts the heartbeat, and from then on learns which boxes are
connected only through the heartbeat's calls into it; the print macros call `BOX_END` and
`BOX_ERROR_RESUME_PROCESS` around a print.

### `klippy:ready`: `find_objs`

g5 `find_objs` 4187-4195:

1. `load_ai = printer.lookup_object('load_ai', None)`.
2. `box_action.find_objs()` (lower half, see the CFS flows chapter), then
   `box_save.find_objs()`.
3. `send_event('box:ready')`; no handler exists in the stock tree or the other blobs (surface,
   events; issues, "Events and commands without a counterpart").
4. `reactor.register_callback(heart_process)`: the heartbeat starts (lower half, see the CFS
   flows chapter).
5. With `boxcfg.cut_pos_x` above `pre_cut_cal_pos_x`, or below the `[stepper_x] position_min` of
   the config file (not the runtime value `cut_pos_x` replaced): `respond_raw` and a warning with
   `key_cut_pos_err % cut_pos_x`.

S `MultiColorMeterialBoxWrapper.find_objs/plain` (`load_ai` bound, `box:ready` sent, the
callback registered, no report), `/cut_pos_above_pre_cal` (`!! {"code":"key855", ..
"values": [-4.00]}`), `/cut_pos_below_stepper_min`.

`has_flushing_sign()` (g5 4184-4185) returns `box_action.has_flushing_sign()`; stock
`homing.py:376` calls it (surface, consumers; S
`MultiColorMeterialBoxWrapper.has_flushing_sign/absent` `False`, `/present` `True`).

### Heartbeat callees: `get_connect_state`, `box_connect_state_check`

`heart_process` (lower half, see the CFS flows chapter) calls `get_connect_state`,
`box_connect_state_check` and `test_error` (g5, "Error state, lifecycle and connection"). It calls
`get_connect_state` on every pass, outside its own `with gcode_mutex` (index, motion table).

**`get_connect_state`** (g5 5026-5063). For each box `i + 1`, `i` in 0-3, whose entry in
`auto_addr_wrapper`'s shared `addr_manager_table_mb[i]` has `online == 1` and `mode == 0` while
its `Tn_data` state is `'disconnect'` or `'None'`:

1. state `'connect'`; `type` `'CFS-Pro'` for device type `DEV_TYPE_CFS_PRO` (10), `'CFS'` for
   `DEV_TYPE_MB` (1), unchanged for any other type.
2. An IDLE frame, `communication_get_version_sn(<box>)`.
3. `get_connect_state:  last_uuid:.., new_uuid:..` logged (5044-5046). With the state `'None'`
   before, or a `uniid` different from the stored `uuid`: the box's bit is set in a pre-load mask;
   `communication_get_hardware_status`, `communication_get_filament_sensor_state(<box>,
   'MATERIAL')`, `sync_tn_data('T<box>', <material bitmask>)`,
   `reactor.register_callback(box_action.update_same_material_list)`, `uuid` stored (the `uniid`
   object itself), `load_dry_state()`.
4. `communication_set_pre_loading(<box>, 1)` with `box_save.preloading_en` set, else
   `(<box>, 0)`.

After the loop, with a non-zero mask, `box_save.preloading_poweron` set and the extruder sensor
reporting `False`: `gcode.run_script('BOX_FIRST_POWER_ON_PRELOAD ADDRS=<mask>')`. `run_script`
takes the G-code mutex, so from the heartbeat it waits until G-code is idle, then runs the
pre-load (index, motion table). S `MultiColorMeterialBoxWrapper.get_connect_state/*`:
`/none_online`, `/mode_not_0`, `/already_connected` (nothing), `/box_1_new_cfs_pro`,
`get_connect_state/box_1_preload_poweron` (`set_pre_loading(1, 1)`, then the script with
`ADDRS=1`), `/box_1_preload_sensor_filament` (no script), `/box_2_reconnect_same_uuid` (IDLE,
version, `set_pre_loading(2, 0)` only), `/box_2_reconnect_new_uuid` (type `5` leaves `type`
alone).

**`box_connect_state_check`** (g5 5080-5097) counts boxes 1-4 whose state is `'connect'`:

- none: the top-level `Tn_data['state']` becomes `'disconnect'`, and with `Tn_data['enable'] ==
  1` `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1` is run, on every pass while no box is
  connected;
- at least one, with the top-level state `'disconnect'` or `'None'`: it becomes `'connect'`, and
  with `enable == 1` `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0`;
- at least one with the state already `'connect'`: nothing.

The top-level `'connect'` is what the `T` commands and `CR_BOX_PRE_OPT` require. S
`MultiColorMeterialBoxWrapper.box_connect_state_check/*`: `/none_connected`,
`/none_connected_disabled`, `/connected_from_disconnect`, `/connected_from_None`,
`/connected_already`.

The `communication_*` calls and `update_same_material_list` are lower half, see the CFS flows
chapter. `load_dry_state` restores only each bin's `auto_dry_enable` and `auto_humidity_enable`
from `box_heater.json` and rebuilds the four `DryRunInfo`s without `is_running` (index, state
files).

### `box_start_get_connect`, `box_start_get_rfid_and_remain_len`

Dead: nothing in the blob or the stock klipper tree references either name outside
the class setup; both return `None` (g5 5005-5024, 5099-5103). `box_start_get_connect` calls
`communication_get_box_state` eight times over boxes 1-4, marks an answering box that
`check_connect` does not report as connected `'connect'` and sends it an IDLE frame, and on each
pass sets the top-level state (`'connect'` with `SET_FILAMENT_SENSOR SENSOR=filament_sensor
ENABLE=0` when any box is connected, else `'disconnect'`). `box_start_get_rfid_and_remain_len`
calls `communication_get_rfid(<box>, 15)` and `communication_get_remain_len(<box>, 15)` for each
connected box. S `MultiColorMeterialBoxWrapper.box_start_get_connect/none_answers`,
`/box_1_answers`, `/already_connected`;
`MultiColorMeterialBoxWrapper.box_start_get_rfid_and_remain_len/box_2`.

### `box_end` (`BOX_END`)

g5 `box_end` 5105-5133; the board macro `END_PRINT` runs `BOX_END` (`gcode_macro.cfg:637`).

1. `Tn_data['enable'] == 0`: `move_to_safe_pos()`, done.
2. `last_cmd` `None`: `move_to_safe_pos()`, done.
3. With `is_use_ending_material` set:
   `is_use_ending_material_flush(err='print_end_err', last_tnn=last_cmd)`; `False` returns
   `False`.
4. With filament at the extruder sensor: `go_to_extrude_pos()`,
   `quickly_wait_heating(get_material_target_temp(tnn=last_cmd, type=remain_material.type))`,
   `move_to_cut()`; `False`: `clear_e_err()`, `recode_err('print_end_move_to_cut_err')`, `False`.
5. `go_to_extrude_pos()`, `box_retrude_material()`; `False`: `recode_err('print_end_err',
   last_cmd)`, `False`.
6. `move_to_safe_pos()`; `last_cmd` moved to `last_cmd_tmp`, `last_cmd = None`.

S `MultiColorMeterialBoxWrapper.box_end/*`: `/disabled`, `/last_None` (park only),
`box_end/no_filament`, `box_end/filament_cut` (heat to the rack material's temperature),
`/cut_failed`, `/retrude_failed`, `/ending_material`, `/ending_material_failed`.
With the ending material on, step 3 already moves `last_cmd` to `last_cmd_tmp` and clears it, so
step 4 asks the temperature with `tnn=None` (the type decides it) and step 6 overwrites
`last_cmd_tmp` with `None`: the ended slot is forgotten (S `/ending_material_end_to_end`,
`_no_filament`, the real flush with its callees recorded).
`move_to_safe_pos`, `is_use_ending_material_flush`, `go_to_extrude_pos`, `quickly_wait_heating`,
`move_to_cut` and `box_retrude_material` are lower half, see the CFS flows chapter.

### `error_resume_process` (`BOX_ERROR_RESUME_PROCESS`)

g5 `error_resume_process` 5135-5176; the board macro `RESUME_EXTERNAL_PROCESS`
(`gcode_macro.cfg:877-880`) runs it inside `RESUME`.

1. `Tn_data['enable'] == 0`, or `print_stats.state != 'paused'`: log, `clear_resume_tnn()`, done.
2. `box_save.resume_tnn` `None`: log. If `last_cmd` names a slot whose box is in IDLE, SET_BOX_MODE PRINT to that slot;
   an exception on the way is logged as a warning and dropped (both new in `1.1.8.0`). Done.
3. Filament at the extruder sensor (`is True`) and `box_save.error == 'filament_err'`: log, done;
   slot and error kept.
4. `tnn = resume_tnn`; `clear_resume_tnn()`; `clear_err()`.
5. Filament at the extruder sensor: log, done (slot and error cleared, no recovery).
6. `go_to_extrude_pos()`, `box_retrude_material()`, `box_extrude_material(tnn)`,
   `extruder_extrude(tnn)`, `material_change_flush(None, tnn)`; a `False` records `retrude_err`
   (with `last_cmd`, `tnn`), `box_extrude_err` (`None`, `tnn`), `extruder_extrude_err` or
   `flush_err`. All succeeded: return `True`.
7. After a failure: `pause_resume.resume_err = True`, `move_to_safe_pos()`, `M400`.
   `resume_err = True` makes the next `RESUME_BASE` return without resuming
   (`pause_resume.py:195-199`).

S `MultiColorMeterialBoxWrapper.error_resume_process/*`: `/disabled`, `/not_paused` (slot
dropped), `/no_resume_tnn`, `/filament_err_present`, `/filament_present`,
`error_resume_process/success` (`material_change_flush(None, 'T1B')`, `True`), `/retrude_failed`,
`/extrude_failed`, `/flush_failed` (each re-recorded with the slot saved again, `resume_err`,
`move_to_safe_pos`, `M400`).

### The wrappers

`cmd_box_end` (`BOX_END`), `cmd_error_resume_process` (`BOX_ERROR_RESUME_PROCESS`),
`cmd_Tnn_retry_process` (`BOX_TNN_RETRY_PROCESS`) and `cmd_error_clear` (`BOX_ERROR_CLEAR`) each
call their method without arguments and drop its result (g5, "The four wrappers"; S
`MultiColorMeterialBoxWrapper.cmd_box_end/plain`, `cmd_error_resume_process/plain`,
`cmd_Tnn_retry_process/plain`, `cmd_error_clear/plain`).

## Webhooks

The module registers exactly two endpoints, both answered from the box's own sensor and
conflict checks (g5 `__init__` 4034-4035; surface, `__init__`).

| Endpoint | Request | Calls | Response |
|----------|---------|-------|----------|
| `filament_conflict_check` | `printing_method`, any type, default `'cfs'` | `box_action.filament_conflict_check(printing_method)` | `{'conflict': <c>, 'extruder': <e>, 'five_way': <f>}`, the callee's three values |
| `filament_state_get` | none | for each box 1-4 that `check_connect(<box>)` reports: `communication_get_filament_sensor_state(<box>, 'CONNECTIONS')`, then `'MATERIAL'`, and the two stored bitmasks | `{'T<box>': {'material': <mask>, 'connections': <mask>}, ..}` for the connected boxes; `{}` when none is |

Evidence: g5 `filament_conflict_check` 4144-4152, `box_filament_state_get` 4164-4177; S
`MultiColorMeterialBoxWrapper.filament_conflict_check/default_cfs` (`get('printing_method',
'cfs')`, reply `{'conflict': True, 'extruder': True, 'five_way': False}`), `/rack`;
`MultiColorMeterialBoxWrapper.box_filament_state_get/none_connected` (`{}`), `/boxes_1_and_3`
(`{'T1': {'material': 3, 'connections': 1}, 'T3': {'material': 12, 'connections': 4}}`).
`filament_conflict_check`, `check_connect` and `communication_get_filament_sensor_state` on
`box_action` are lower half, see the CFS flows chapter.

- `printing_method` is the only request field read.
- An exception in either handler becomes an error reply and a klippy shutdown
  (`webhooks.py:270-281`; g5, "Webhooks, status and dry mode").
- Neither starts under the G-code mutex: a `run_script` reached from them waits for the mutex
  instead of re-entering it (g5, "`send_data` reachability and `Tn_action_flag`").
- Client: `/usr/bin/master-server` names both endpoints (surface, consumers).

## Dry mode

The six dry commands set a box's dryer through `communication_set_dry_mode` and
`communication_get_dry_mode` (lower half, see the CFS flows chapter), or only change the auto-dry
settings kept on the host. `ADDR` is the box number: `T<ADDR>` in `Tn_data` and
`dry_running_info[ADDR - 1]` (S `cmd_BOX_SET_DRY_MODE/mode1` addresses box 1 with `ADDR=1`; `ADDR
5` gives `KeyError: 'T5'`, `ADDR 0` reaches box 4's `DryRunInfo` through index `-1`). Bin `NUM` 1
is the left bin, 2 the right one (`material_bin_status[NUM - 1]`).

### `BOX_SET_DRY_MODE`

g5 `cmd_BOX_SET_DRY_MODE` 5862-5928:

1. `NUM` other than `1` or `2`: warning `invalid bin num: ..`, nothing sent.
2. `communication_get_filament_sensor_state(ADDR, 'MATERIAL')` and the stored material bitmask.
3. `MODE=1`: any material bit of the bin (bits `(NUM - 1) * 2` and `(NUM - 1) * 2 + 1`) set gives
   the warning `box <ADDR> bin <NUM> has material not retracted, cannot start dry mode` and stops.
4. `box_action.dry_status` reporting `fault_left` or `fault_right`: warning `box <ADDR> has dry
   fault, cannot start dry mode`, stop, whatever the `MODE`.
5. `TARGET_TEMP` (default `38`) and `TOTAL_TIME` (required) are read. `MODE=1` sets the bin's
   `total_time` and `left_time` to `TOTAL_TIME`, `progress` and `reason` to `0`.
6. `MODE` other than `3`: `communication_set_dry_mode(ADDR, bytes([0]), NUM, TARGET_TEMP, 0,
   TOTAL_TIME)` first; then always `communication_set_dry_mode(ADDR, MODE, NUM, TARGET_TEMP, 0,
   TOTAL_TIME)`, `MODE` and `NUM` as one byte each.
7. `dry_running_info[ADDR - 1].is_running = True`, `running_mode[NUM - 1] = 1`.
8. `MODE=0`: the bin's `reason = 1`, then up to two `communication_get_dry_mode(ADDR, NUM)`
   read-backs, stopping at the first falsy one. `MODE=1`: the same two read-backs. Other modes: no
   read-back.

S `MultiColorMeterialBoxWrapper.cmd_BOX_SET_DRY_MODE/*`: `/num_invalid`,
`cmd_BOX_SET_DRY_MODE/mode1` (`set_dry_mode(1, b'\x00', b'\x01', 50, 0, 60)` then `(1, b'\x01', ..)`, two reads, bin 1
`total_time`/`left_time` 60, box 1 `running_mode [1, 0]`), `/mode1_material_present`,
`/mode1_bin2_other_bits` (bits 0-1 do not block bin 2), `/mode1_bin2_material_present`, `/mode0`
(two identical mode-0 frames, two reads, `reason = 1`), `/mode0_first_read_false` (one read),
`/mode3_defaults` (one frame `(1, b'\x03', b'\x01', 38, 0, 10)`, no read), `/mode2` (two frames,
no read), `cmd_BOX_SET_DRY_MODE/fault_left`, `/fault_right` (nothing sent, `MODE 0` included),
`/no_fault`, `/addr_missing` (`key251`), `/total_time_missing` (`key251` after the query),
`/addr_5`.

### `BOX_GET_DRY_MODE`, `BOX_PAUSE_DRY`, `BOX_CONTINUE_DRY`

- `BOX_GET_DRY_MODE`: `communication_get_dry_mode(ADDR, NUM)` with `NUM` as one byte; the reply
  is not looked at (g5 5930-5933; S `MultiColorMeterialBoxWrapper.cmd_BOX_GET_DRY_MODE/defaults`
  `(1, b'\x01')`, `/num_2`, `/addr_missing`).
- `BOX_PAUSE_DRY` and `BOX_CONTINUE_DRY` only log a warning, `BOX_PAUSE_DRY command received for
  addr: <ADDR>, num: <NUM>` or `CONTINUE_PAUSE_DRY command received ..`; neither sends a frame
  (g5 5977-5989; S `MultiColorMeterialBoxWrapper.cmd_BOX_PAUSE_DRY/plain`, `/addr_missing`,
  `cmd_CONTINUE_PAUSE_DRY/plain`).

### `BOX_AUTO_SET_DRY_MODE`, `BOX_SET_AUTO_HUMIDITY_MODE`

Both change only the host's `DryRunInfo` and the bins' flags, then write `box_heater.json`
(`dump_dry_state`). No frame is sent; the box sees these settings only through the heartbeat's
auto-dry (`communication_auto_dry`, lower half, see the CFS flows chapter). Box index:
`ADDR - BoxProtol.START_ADDR` for an address in the four-box range, else `ADDR - 1`.

`BOX_AUTO_SET_DRY_MODE` (`cmd_BOX_SET_AUTO_DRY_MODE`, g5 5935-5975), `E` = `ENABLE`:

| `KEEP_DRY_BIN_CHOICE` | `dry_auto_left` | `dry_auto_right` |
|-----------------------|-----------------|------------------|
| `1` (default) | `E` | `0` when `E == 1`, else unchanged |
| `2` | `0` when `E == 1`, else unchanged | `E` |
| other | `E` | `E` |

Then `keep_temp = TARGET_TEMP`, `keep_dry_and_humidity = TARGET_DRY_AND_HUMIDITY`, `keep_dry_time
= TOTAL_TIME`, and the two bins' `auto_dry_enable` copy `dry_auto_left` and `dry_auto_right`. S
`MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_DRY_MODE/*`: `/choice1_enable`, `/choice1_disable`
(right bin untouched), `/choice2_values`, `/choice3`, `cmd_BOX_SET_AUTO_DRY_MODE/addr_0` (box 4
changed, then `KeyError: 'T0'`, no dump), `/addr_5` (`IndexError`, nothing changed),
`/addr_text` (`TypeError`).

`BOX_SET_AUTO_HUMIDITY_MODE` (g5 5991-6022):

| `KEEP_DRY_BIN_CHOICE` | Flags set | Bins' `auto_humidity_enable` set to `E` |
|-----------------------|-----------|---------------------------------------|
| `1` | `humidity_auto_left = E`, `dry_auto_right = 0` | left |
| `2` (default) | `humidity_auto_left = 0`, `humidity_auto_right = E` | right |
| `3` | both `humidity_auto_*` = `E` | both |
| other | both `humidity_auto_*` = `E` | by the value's bits `1` (left) and `2` (right) |

S `MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_HUMIDITY_MODE/*`:
`cmd_BOX_SET_AUTO_HUMIDITY_MODE/choice1` (`dry_auto_right` `1 -> 0`), `/choice2_default`,
`/choice3`, `/choice0` (both flags set, no bin touched), `/choice_text` (`None & 1` `TypeError`
after the flags changed, no dump).

### Stock defects a caller can hit (dry mode)

From the issues file:

- `BOX_SET_AUTO_HUMIDITY_MODE KEEP_DRY_BIN_CHOICE=1` clears the right bin's auto-dry flag, with no
  `ENABLE == 1` guard, and the dump persists it (S `cmd_BOX_SET_AUTO_HUMIDITY_MODE/choice1`).
- `BOX_PAUSE_DRY` and `BOX_CONTINUE_DRY` only log (S `cmd_BOX_PAUSE_DRY/plain`,
  `cmd_CONTINUE_PAUSE_DRY/plain`).
- A flagged dryer fault blocks `BOX_SET_DRY_MODE MODE=0`, the stop, with every other mode (S
  `cmd_BOX_SET_DRY_MODE/fault_left`).
- `BOX_AUTO_SET_DRY_MODE` and `BOX_SET_AUTO_HUMIDITY_MODE` with `ADDR` 0 to -3 change another
  box's `DryRunInfo` through a negative index, then shut klippy down without the dump (S
  `cmd_BOX_SET_AUTO_DRY_MODE/addr_0`).

## Status and statistics

### `get_status(eventime)`

`get_status` returns a deep copy of `box_state.Tn_data` from which `diff_cfs_and_cfs_pro_status`
removes `ac` and `material_bin_status` for every box whose `type` is not `'CFS-Pro'` (g5
`get_status` 4243-4246, `diff_cfs_and_cfs_pro_status` 4231-4241). A `try` covers the whole loop:
an exception logs `diff_cfs_and_cfs_pro_status error: <e>` and leaves the remaining boxes as they
were. S `MultiColorMeterialBoxWrapper.get_status/plain` (no box keeps the two keys),
`/box_2_cfs_pro` (kept for `T2` only),
`MultiColorMeterialBoxWrapper.diff_cfs_and_cfs_pro_status/status_not_dicts`.

Right after construction (surface, `get_status`; init):

| Key | Value |
|-----|-------|
| `filament`, `auto_refill`, `enable`, `filament_useup` | `1` |
| `state` | `'None'` |
| `same_material` | `[]` |
| `map` | the identity map `T1A`..`T4D` |
| `T1`..`T4` | `state filament temperature dry_and_humidity filament_detected measuring_wheel version sn mode vender remain_len color_value material_type uuid change_color_num type slot_rfid_scrap`; a `CFS-Pro` box also `material_bin_status` and `ac` |

Writers seen in this layer: `state` (`box_connect_state_check`, `box_start_get_connect`), `T<n>`
`state`, `type`, `uuid` (`get_connect_state`), `enable` (`BOX_ENABLE_CFS_PRINT`,
`BOX_END_PRINT`), `auto_refill` (`BOX_ENABLE_AUTO_REFILL`), `filament` and `filament_useup`
(`Tn_action`, `power_loss_same_material_process`, test errors), the bins' dry fields (dry
commands). Status readers: `display-server`, `master-server`, `app-server` and `web-server`
(surface, consumers).

### `stats(eventtime)`

g5 `stats` 4154-4162; stock `extras/statistics_ext.py:60-71` calls it every 3 s.

- With `box_save.last_cmd` set, its box `'connect'` and `Tn_action_flag` clear:
  `communication_measuring_wheel(<box>, 'GET')` (lower half, see the CFS flows chapter) and
  `(False, 'box: addr=<box> measuring_wheel=<value>')`.
- Otherwise `(True, '')`, which makes klippy's `Stats` line log on every pass; the box's own
  message appears only when another object returns `True`.

So a `MEASURING_WHEEL` GET goes to the last slot's box every 3 s while it is connected and no
`T<n>` command runs. S `MultiColorMeterialBoxWrapper.stats/*`: `/last_None`, `/not_connected`,
`/connected_flag_set` (each `(True, '')`), `/connected` (`communication_measuring_wheel(1,
'GET')`, `(False, 'box: addr=1 measuring_wheel=None')`), `stats/unknown_last` (`KeyError`).

### Stock defects a caller can hit (status)

- A `stats` exception stops the statistics timer for the session, for every object (stock
  `statistics_ext.py:66-71`, `reactor.py:166-172`). Box raises `KeyError` when `last_cmd` is a
  name outside `Tnn_content` (S `stats/unknown_last`). The one writer that can store such a name
  is `power_loss_restore`, from `tn_data.json` (S `stats/restored_unknown_last`); the file gets one
  only from outside, or from a load while printing whose name came from a restored `Tnn_map`
  (`box_extrude_material` saves the name before it looks it up; issues).

## Motion and safety

Every row needs live confirmation. The full list, with each path's line numbers, trigger and
scenario, is the index's motion table (100 rows); the WALL bullets of each decode section give
the detail.

**From background context**, outside any G-code command and without the G-code mutex:

| Emission | Trigger | Evidence |
|----------|---------|----------|
| `G91`, `G0 E5 F60`, `G90`, EXTRUDE_PROCESS stage 6 | every filament-present edge of `[filament_switch_sensor filament_sensor]` while the sensor gate is set: during a load, and after a load that raised | g4 `extrude_process_stage7`; S `BoxAction.extrude_process_stage7/armed` |
| key890: with `move_z` set, Z lowered and `BOX_MOVE_TO_SAFE_POS`; while printing `PAUSE`, never suppressed as a repeat | 8 s after a GET_RFID reply for a slot mask, when the box reports those slots as RFID scrap | g4 `check_preloading_scrap_slot`; S `/via_callback`, `/scrap_hit_printing_lifted` |
| a full tool change (`T<b><s>`) | auto-refill: `material_auto_refill`, queued by the runout G-code's `BOX_CHECK_MATERIAL_REFILL` | g4 `material_auto_refill`; S `/next_later_slot` |
| the `error` G-code (keys 834, 840 and the other reply errors), key831 after five unanswered polls | a reply to the heartbeat's GET_BOX_STATE, or its timeout | g3 `send_data`, `timeout_process`, `heart_process`; S `BoxAction.send_data/params_err_heartbeat_printing` |
| `run_script('BOX_EXTRUSION_ALL_MATERIALS')` | a FILAMENT_ERR reply with `Tn_action_flag` clear and a `last_cmd`, outside the auto-refill arm; inside a G-code command or the auto-dry, G-code hangs | g3 `send_data` 2163; S `/filament_err_heartbeat` |
| IDLE, TIGHTEN_UP ENABLE, later DISABLE | each FILAMENT_ERR transition: the tighten-up callback | g4 `filament_err_tighten_up_event` |
| `BOX_FIRST_POWER_ON_PRELOAD` (the pre-loading motors) | the heartbeat's `get_connect_state` | index; G-code-layer chapter |

**Homing.**
- `G28 X Y` (then `BED_MESH_CLEAR`, except in `cut_hall_find_zero`) is sent at four sites when
  `'x'` is not in `homed_axes`: `move_to_cut`, `go_to_extrude_pos`, `cut_hall_find_zero`,
  `break_move_to_cut`.
- With X homed and Y not, no `G28` is sent (S `BoxAction.<method>/y_unhomed*`), and stock
  kinematics then refuse the moves (`kinematics/corexy.py:158-166`; issues).
- The board's `G28 X Y` never homes Z (`sensorless.cfg:138-212`).

**Z.**
- `z_move` raises Z to 50 mm below 50 mm without a homing test.
- `z_down` lifts 0.5 mm with Z homed.
- `z_restore` and every `error` with `move_z` set lower Z by `move_z`.
- A line that raises between `G91` and `G90` leaves relative mode for every later G-code:
  `error`, `z_move`, `z_down` and `z_restore` (S `/g0_raises`), `check_and_extrude` (S
  `/extrude_none`), `cut_hall_find_zero` and `CR_BOX_WASTE` (issues).
- `Tn_Extrude` returns with `G91` on several paths. A `PAUSE` then saves the relative mode, and
  `RESUME` restores it (issues).

**XY travel and limits.**
- The cut strokes, the wipes, the extrude and safe positions, and `make_material_loose`'s moves
  (CFS flows).
- `SET_LIMITS` widens X/Y past `cut_pos_x` (`gcode_move.py:96-101`). `go_to_extrude_pos` leaves
  it in force, and so does `move_to_cut` on its no-switch arm.
- The velocity and acceleration changes: `SET_VELOCITY_LIMIT`, `M204 S1000`, `M220 S100`.
  `move_to_cut` and `z_down` can leave theirs in force (issues).

**Extrusion.**
- The load pushes: stage 7 and the stage 8 pushes of up to 54 mm, nudges of up to 30 mm.
- The unload retracts; the flush segments; `extrusion_all_materials` up to 3040 mm.
- The 0.01 mm extrusion after each heat-up.
- None of these refuses a cold nozzle: the board's extruder warns with key111, `PAUSE`s while
  printing, and runs the move (`kinematics/extruder.py:279-292`; g4 `extrude_process_stage7`).

**Heaters and fans.** `M104` at each heat-up and cool-down, `M104 S140` in `error` while paused,
`M106 P0 S50` on a first load, and `fan0` through `blow`, `save_fan` and `restore_fan`.

**Box frames that drive a motor.** EXTRUDE_PROCESS, RETRUDE_PROCESS, EXTRUDE_PROCESS_MODEL2, the
connection motor (`07`), SET_PRE_LOADING, TIGHTEN_UP_ENABLE and SET_BOX_MODE (needs live:
which of them start or stop a feed motor).

## Threads and timing

Everything runs on the reactor. The module creates no thread; `box_state.lock` serialises the
`tn_data.json` read and write in `update_tn_save_data` (g2 924-951).

| Path | Runs as | Blocking |
|------|---------|----------|
| G-code commands and the flows they call | the G-code greenlet, holding the G-code mutex | per frame, the serial waits (2 s to 3600 s per attempt, up to 7 sends on CRC errors); `quickly_wait_heating` without a bound; `get_box_mode_and_wait` up to 60 s per box; the load's part up to 90 s; the `M400`s |
| `heart_process` | one reactor callback, from `klippy:ready` until shutdown | one GET_BOX_STATE per pass, 1 s apart; auto-dry under the G-code mutex when neither printing nor paused |
| `extrude_process_stage7` | the buttons callback of the extruder filament sensor | three G-code lines and one frame |
| the RFID scrap check | a reactor callback, 8 s after the GET_RFID reply | the `error` G-code |
| `filament_err_tighten_up_event` | a reactor callback per FILAMENT_ERR transition | polls every 5 s and 3 s, no bound |
| `material_auto_refill` | a reactor callback | a full tool change |
| `update_tn_save_data`, `update_same_material_list` | reactor callbacks queued by replies | a file write, a database read |
| webhooks, `get_status`, `stats` | G-code-layer chapter | |

An exception in a reactor callback ends that callback; Creality's reactor catches and logs it
(`reactor.py:166-172`), and klippy runs on. A caller waiting on that callback's completion waits
for good (`reactor.py:31-55`; issues, auto-refill). A G-code command that calls
`gcode.run_script` from inside a command waits on the mutex it holds (g3 `send_data` 2163;
issues).

## Stock defects a caller can hit

The G-code layer's are listed at the end of its chapters. From `notes/issues/box_wrapper.md`, the
lower half's and the cross-cutting ones with an effect on motion, G-code or the start:
- **Background motion.**
  - A filament-sensor edge extrudes 5 mm while the sensor gate is set.
  - An RFID scrap check moves Z and the head and pauses from a callback.
  - Auto-refill runs a tool change outside the G-code mutex.
  - An error reply to the heartbeat can move Z and pause the print.
- **G-code hang.** A FILAMENT_ERR reply can run `BOX_EXTRUSION_ALL_MATERIALS` through
  `run_script` inside a command, and G-code hangs.
- **Relative mode left on.** A failing `G0` in `error`, the Z helpers, `cut_hall_find_zero` or
  `CR_BOX_WASTE`; several `Tn_Extrude` paths.
- **Homing.** The four `G28 X Y` guards test only X; `make_material_loose` moves before any
  homing test.
- **Limits left in force.** `SET_LIMITS`, the cut velocity limit, `M204 S1000` and `M220 S100`
  after failures.
- **Unbounded waits.** `quickly_wait_heating`, `filament_err_tighten_up_event`, `cal_flush_list`
  with `box_need_clean_length: 0`.
- **Wrong slot or no retry.** Unloading a stuck filament retrudes the highest connection slot;
  the gear retry feeds after a failed cut and unload; `update_Tnn_map` tries one slot.
- **Lost or blocked state.** A failed `tn_data.json` read followed by a save wipes the file; a
  non-object `tn_data.json` stops `[box]` from loading; a raising load leaves the sensor gate
  armed and the heartbeat off; one exception ends the heartbeat.
- **Configuration.** A configured `extrude_material_len_for_box` makes every load raise; a
  missing `bus` raises `TypeError`.

## Needs live confirmation

1. Every row and item of "Motion and safety", and every box frame that drives a motor.
2. Which material database variant (`/etc/sysConfig/defData/material/*_material_database.json`)
   is installed as `/mnt/UDISK/creality/userdata/box/material_database.json`.
   - The copy on one printer that had run `1.1.7.0` was not byte-identical to the
     rootfs's `F008_material_database.json`. Both give `00003` (Generic PETG) and `06002` (Hyper
     PETG) as PETG at 250 °C. Which variant was installed, and what changed it since, is
     not known.
3. What a real RFID read stores as a slot's material type and colour: the type must be one
   character followed by the five-character id to match the database; and whether tags or
   `master-server` carry `#RRGGBB`, a bare `RRGGBB`, `'None'` or `'Unknown'`.
   - The same printer's `creality/userdata/box/tn_data.json` held `material_type` `000003` and
     `006002` and `color_value` `0ff1e1e` and `0000000` for slots A and C, both with vendor
     `unknown`. These are values the host saved, not a tag read: `sync_tn_data` and `GET_RFID`'s
     `unknown` branch take them from the file. They fit one character plus the five-character id,
     and one character plus `RRGGBB`. What a tag itself carries was not checked on a printer.
4. Who creates `config/flushing_sign`: nothing in stock does, but it makes `G28` run
   `LEAVE_FLUSH_AREA`.
5. Which reply states the box firmware sends to which request: whether a GET_BOX_STATE poll can
   be answered `PARAMS_ERR`, `STATE_ERR` or `FILAMENT_ERR`, and an auto-dry request
   `FILAMENT_ERR`.
6. Whether the box acts on a request before answering `CRC_ERR`/`LENGTH_ERR`, or before a reply
   that is lost: either makes the module send the same frame again.
7. Whether box firmware ever answers shorter than a parser expects (GET_BOX_STATE,
   GET_VERSION_SN).
8. Whether a bin that auto-dry stopped reports completion in its next GET_DRY_MODE reply.
9. When the box reports a slot as RFID scrap (key890 from a callback).
10. What `SET_BOX_MODE` IDLE/PRINT, `SET_PRE_LOADING` RUN/TIGHT and `TIGHTEN_UP_ENABLE` do to
    the feed motors, and the dryer `MODE` values `0`, `1`, `3` and GET_DRY_MODE's reply.
11. What the box does with a retrude of an empty slot, and with a stage 0 feed while the old
    filament is still in the path.
12. When X can be homed and Y not on the K2, which decides whether the `G28 X Y` guards are hit.
13. Whether other G-code arrives during an auto-refill tool change, and whether a filament-sensor
    edge comes while the gate is left set.
14. Whether a slicer emits `CR_BOX_PRE_OPT_EXTRA`, or an `M8200 F` without a preceding `L`.
15. Whether the heartbeat's test-mode timer (`BOX_TEST_MAKE_ERROR`) can fire between `z_down` and
    `z_restore`.
16. Absolute timing on the T113: the serial waits, the heartbeat pass, the load's 90 s window.
17. Who sends `BOX_SET_AUTO_HUMIDITY_MODE KEEP_DRY_BIN_CHOICE=1` (the app side), and when the box
    reports a dryer fault into `dry_status`.
