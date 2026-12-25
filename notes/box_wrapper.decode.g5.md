# box_wrapper, behaviour, G5: the G-code layer

You need this page when you check or change one of the G-code commands of `box_wrapper`. In plain words they are on
[`box_wrapper`](../docs/cfs/box_wrapper.md).

Part of `box_wrapper.decode.md` (index, evidence kinds, commands). Conventions as in `box_wrapper.decode.g1.md`, except that
`D` cites `$OUT/final_c`: the decompile, which prints the operator of every `in` / `not in` test. `S` cites
`box_wrapper.drive.g5.txt` (`tests/klipper/box_wrapper_scenarios_g5.py`). Every G5 scenario builds the real wrapper on the
seeded userdata directory (`FILE_STATE`), so `tn_data.json` as written at construction is part of each record.

**Boundary.** `box_state`, `box_save`, `boxcfg` and the G1/G2 `BoxAction` helpers run for real. Every other `BoxAction` method
(G3 transport, G4 flows) is a recorder: a recording stub on the real `box_action`, scripted to a member of its return set as
read from its own D (next section; *inference* until G3/G4 decode it, except where it is settled against S). A G5 method
called by the G5 method under test is stubbed on the instance, scripted to a member of its own set, and has its own scenarios.

## Recorder return sets

| Callee | Group | Set scripted in S | Basis |
|--------|-------|-------------------|-------|
| `material_flush` | G4 | `True`, `False` | D `BoxAction_material_flush@0xec74c` py 3759-3770: the returned variable takes only `False` (when 3759's `Tn_Extrude(..)` result `is False`, after `clear_e_err()`) and `True` (after `move_to_safe_pos()`, `restore_fan()`) |
| `check_and_extrude` | G4 | `True`, `False` | D `BoxAction_check_and_extrude@0x195cb0` py 1324-1331: `False` when `box_state.extrude_err` is set before (1324) or after (1331) the move, else `True` |
| `get_filament_sensor_detect` | G4 | `True`, `False` | D `BoxAction_get_filament_sensor_detect@0x117fdc` py 3196-3202: `True` with no sensor or `runout_helper.filament_present == 1`, else `False` |
| `is_use_ending_material_flush` | G4 | `True`, `False` | D `BoxAction_is_use_ending_material_flush@0xe378c`: `False` after `extrusion_all_materials() is False` (3884-3888), else `True` |
| `extruder_extrude` | G4 | `True` | D `BoxAction_extruder_extrude@0x367c4` py 3753-3754: both arms of the `filament_useup` test return `True` |
| `cut_material` | G4 | `move_to_cut()`'s value | D `BoxAction_cut_material@0x1174d4` py 3229: `return self.move_to_cut()` is its only non-raising exit |
| `move_to_cut` | G4 | `True`, `False` | settled against S: `True` with no filament at the extruder sensor, always on the no-switch arm, and after a completed cut on the switch arm; `False` after building `key856` or `key841`, or when one of its `check_and_extrude` moves fails. It homes X/Y (`G28 X Y`, `BED_MESH_CLEAR`) whenever X is not homed, before the filament check |
| `box_retrude_material` | G4 | `True`, `False` | settled against S: `True` on every completed path, after building `key848`, when its filament-error part returns `False`, and with nothing to retrude; `False` on `state_err`, after building `key851`, `key852` or `key863`, after a failed `Tn_Extrude`, or a failed MATERIAL retrude |
| `box_extrude_material` | G4 | `True`, `False` | settled against S: `False` when `is_material_available(tnn) is False` (after building `key839` and recording `filament_err`), when the stage-0 extrude and its auto-retry both fail, when `box_extrude_material_part` fails, or when the `PRINT` mode frame fails; `True` after every step, with `last_cmd = tnn`, `update_filament_pos(tnn, tnn)`, `Tn_data['filament'] = 1` (read in the decompiled code: `@0xed144`'s returned `local_50` doubles as the py 3700 unpack temporary, which S resolves) |
| `extrusion_all_materials` | G4 | `True`, `False` | D `BoxAction_extrusion_all_materials@0x1c989c`: the return label is entered only by two jumps, after `False` (py 1809, `check_and_extrude(.., wait=False)` failed) and after `True` (the loop's end); the returned variable's other stores are temporaries on paths that do not reach it |
| `break_move_to_cut` | G4 | `True`, `False` | settled against S: `True` or `False`, or an exception, and never a call result; D `BoxAction_break_move_to_cut@0xdf30c`'s `local_64` is both `ret` and the return slot, every exit returns the `True`/`False` singleton, and its one `ret` return follows an `== False` test |
| `communication_set_box_mode` | G3 | `True`, `False` | D `BoxAction_communication_set_box_mode@0x15bb14` py 2294: returns `send_data(..)`'s value unchanged; for `SET_BOX_MODE` that is `True` or `False` (next row) |
| `communication_get_dry_mode` | G3 | `True`, `False` | D `BoxAction_communication_get_dry_mode@0x15456c` py 2381: returns `send_data(..)`'s value for `GET_DRY_MODE` |
| `communication_get_box_state` | G3 | `True`, `False` | D `BoxAction_communication_get_box_state@0x159c58` py 2319: returns `send_data(..)`'s value; for `GET_BOX_STATE` also `None` on a timeout (not scripted) |
| `check_connect` | G3 | `True`, `False` | D `BoxAction_check_connect@0x4012c` py 2206: `True` iff the box's `Tn_data` state is `'connect'` |
| `filament_conflict_check` | G3/G4 | a triple of bools | D `BoxAction_filament_conflict_check@0xe814c` py 3831-3847: `(conflict, extruder, five_way)` |
| `send_data` | G3 | (not called directly in G5 so far) | settled against S: `True`, `False`, `None` (timeout on `GET_BOX_STATE`, `COMMUNICATION_TEST` without a reply), an `int` (`COMMUNICATION_TEST`'s first data byte) |

Recorders whose result G5 drops return the driver's default child stub: `quickly_wait_heating`,
`go_to_extrude_pos`, `blow`, `nozzle_clean`, `move_to_safe_pos`, `get_box_mode_and_wait`,
`z_down`, `z_restore`, `update_filament_pos`, `extrusion_all_materials`,
`material_auto_refill`, `communication_get_filament_sensor_state`, `set_cool_temp`,
`communication_measuring_wheel`, `communication_set_dry_mode`, `enable_heart_process`,
`disable_heart_process`, `communication_get_version_sn`, `communication_get_hardware_status`,
`communication_set_pre_loading`, `communication_get_rfid`, `communication_get_remain_len`,
`BoxAction.find_objs`, and `communication_set_box_mode` where its result is dropped.

G5's own sets, as stubbed: `Tn_action` `True`/`False`; `power_loss_same_material_process`
`True`/`False`; `material_change_flush` `True`/`False`; `flush_material` `None`/`False` (never
`True`: it falls off the end on success, S `flush_material/remain_bound`);
`get_flush_length_from_gcode` `None`/a float. `Tnn_retry_process` drops the retry processes'
results; a stub there that must end as a successful retry clears the error, as the real ones
do.

## `__init__(self, config)` - impl `0xc6e84`, pw `0xd9be8`, lines 4023-4142

```
4023 def __init__(self, config):
4024     self.config = config
4025     self.printer = config.get_printer()
4026     self.reactor = self.printer.get_reactor()
4027     self.gcode = self.printer.lookup_object('gcode')
4028     self.webhooks = self.printer.lookup_object('webhooks')
4029     self.load_ai = None
4031     self.parse = ParseData()
4032     self.box_state = BoxState()
4033     self.box_action = BoxAction(config, self.box_state)
4034     self.webhooks.register_endpoint('filament_conflict_check', self.filament_conflict_check)
4035     self.webhooks.register_endpoint('filament_state_get', self.box_filament_state_get)
4037-4042  self.gcode.register_command(<name>, self.<cmd>) for BOX_CUT_STATE, BOX_SEND_DATA,
             BOX_COMMUNICATION_TEST, BOX_MODIFY_TN (cmd_modify_Tnn_map), BOX_MODIFY_TN_DATA, BOX_MODIFY_TN_INNER_DATA
4043     self.printer.register_event_handler('klippy:ready', self.find_objs)
4045     for Tnn in self.box_state.Tnn_map:
4046         setattr(self, 'cmd_' + Tnn, self.generate_Tnn_func(Tnn))
4047         self.gcode.register_command(Tnn, getattr(self, 'cmd_' + Tnn))
4049     for Tn in self.box_state.Tn_map:
4050         setattr(self, 'cmd_' + Tn, self.generate_Tn_func(Tn))
4051         self.gcode.register_command(Tn, getattr(self, 'cmd_' + Tn))
4052-4108  register_command, one per line, BOX_CREATE_CONNECT .. BOX_FIRST_POWER_ON_PRELOAD (4066, 4073, 4080 report nothing)
4110     self.test = None
4111-4113  register_command BOX_TEST_MAKE_ERROR, BOX_SHOW_ERROR, BOX_SHOW_FLUSH_LIST
4114     if self.box_action.cut.switch_pin:
4115         self.gcode.register_command('BOX_CUT_HALL_ZERO', self.cmd_hall_zero)
4116         self.gcode.register_command('BOX_CUT_HALL_TEST', self.cmd_hall_test)
4118     self.gcode.register_command('BOX_GET_FLUSH_VELOCITY_TEST', self.cmd_get_flush_velocity_test)
4120     self.printer.register_event_handler('box:handle_motor_extruder_error', self.box_state.e_err_set)
4122     self.printer.register_event_handler('box:clear_box_color_count', self.box_state.clear_color_count)
4124     self.printer.register_event_handler('box:command_error', partial(self.error.handle_event, self))
4126-4134  register_command CR_BOX_PRE_OPT, CR_BOX_CUT, CR_BOX_RETRUDE, CR_BOX_EXTRUDE, CR_BOX_WASTE,
             CR_BOX_FLUSH, CR_BOX_END_OPT, CR_BOX_PRE_OPT_EXTRA, CR_BOX_END_OPT_EXTRA
4136-4142  register_command BOX_SET_DRY_MODE, BOX_GET_DRY_MODE, BOX_AUTO_SET_DRY_MODE (cmd_BOX_SET_AUTO_DRY_MODE),
             BOX_SET_AUTO_HUMIDITY_MODE, BOX_PAUSE_DRY, BOX_CONTINUE_DRY (cmd_CONTINUE_PAUSE_DRY) (4140 reports nothing)
```

- **D** each line's statement is placed from its error markers (`D
  MultiColorMeterialBoxWrapper___init__@0xc6e84`, 104 reported lines); the anchors read in the
  raw file are 4024 (`SetAttrStr(self, 'config', config)`), 4029 (`load_ai = None`), 4046-4047
  (`PyNumber_Add('cmd_', Tnn)`, `PyObject_SetAttr`, the register with the attribute), 4110
  (`test = None`), 4114 (`IsTrue(box_action.cut.switch_pin)`), 4124 (`partial` with
  `self.error.handle_event` and `self`); the register order between them is `init.txt`'s. GCC
  placed the 4142 registration's code next to the loops.
- **S** `box_wrapper.init.txt` (surface): every call in this order with its arguments, 111
  `register_command` calls (32 of them the `T` commands, each with its closure), 2 endpoints, 4
  event handlers here (3 more in `BoxAction.__init__`); `box_wrapper.init.switch_pin-set.txt` adds
  the two hall commands. Every G5 scenario constructs the wrapper through this `__init__` (the
  shared `BOX` base). `self.error` is the class attribute `BoxError` (`surface.txt`), so 4124
  binds the wrapper as `handle_event`'s `self` (issue 1).
- **Confidence**: high.

## Flush chain and tool change

### `generate_Tnn_func(self, tnn)` / `generate_Tn_func(self, tn)` - impl `0x3aec0` / `0x3b1ac`, lines 4200 / 4215

Each allocates a closure scope (`FUN_00032020` / `FUN_00031fa8`, *inference* Cython's scope
`tp_new`), stores `self` and `tnn`/`tn` in it and returns the `function` closure (code objects
at 4201 / 4216, `_module.c:11510-11518`). `__init__` keeps them as `cmd_<name>` and registers
`T1A`..`T4D` and `T0`..`T15` with them (`init.txt`).

### `generate_Tnn_func.<locals>.function(gcmd)` - impl `0xc2340`, lines 4201-4209

```
4201 def function(gcmd):
4202     if self.box_action.box_state.Tn_data['enable'] == 0:
(4203)       return
4204     if self.box_state.Tn_data['state'] != 'connect':
(4205)       return
4206     if self.box_state.Tn_data[self.box_state.Tnn_map[tnn][:2]]['state'] != 'connect':
4207         logging.warning('addr[%s] is not connected' % self.box_state.Tnn_map[tnn][:2])
(4208)       return
4209     self.Tn_action(tnn)
```

- **D** `gcmd` is never read; 4202 `PyInt_EqObjC(.., 0)`, 4204/4206 `PyUnicode_Equals(.., 'connect')`
  negated; `[:2]` is the constant `slice(None, 2, None)`. `Tn_action`'s result is dropped; every
  path returns `None`.
- **S** `MultiColorMeterialBoxWrapper.generate_Tnn_func.function/*`: `/Tnn_disabled`,
  `/Tnn_box_not_connected` (the compiled `state` is `'None'`, so every `T1A`..`T4D` is a no-op
  until something stores `'connect'`), `/Tnn_slot_not_connected` (warning `addr[T1] is not
  connected`), `/Tnn_runs` (`Tn_action('T1B')`), `/Tnn_action_raises` (propagates).
- **`Tn_action_flag`** is not touched: `Tn_action` runs with whatever is in force.
- **Confidence**: high.

### `generate_Tn_func.<locals>.function(gcmd)` - impl `0xc170c`, lines 4216-4228

```
4216 def function(gcmd):
4217     if self.box_action.box_state.Tn_data['enable'] == 0:
(4218)       return
4219     if self.box_state.Tn_data['state'] != 'connect':
(4220)       return
4221     self.box_action.Tn_action_flag = True
4222     vtnn = self.box_state.Tn_map[tn]
4223     tnn = self.box_state.Tnn_map[vtnn]
4224     if self.box_state.Tn_data[tnn[:2]]['state'] != 'connect':
4225         logging.warning('addr[%s] is not connected' % tnn[:2])
(4226)       return
4227     self.Tn_action(vtnn)
4228     self.box_action.Tn_action_flag = False
```

- **D** locals `gcmd vtnn tnn` (code object); 4221/4228 `SetAttrStr(box_action,
  'Tn_action_flag', True|False)`; no `try`. `Tn_action` gets `vtnn` (`Tn_map[tn]`, `'T1B'` for
  `T1` by default), not the mapped `tnn`.
- **S** `MultiColorMeterialBoxWrapper.generate_Tn_func.function/*`: `/Tn_disabled`,
  `/Tn_box_not_connected` (flag untouched), `/Tn_runs` (`Tn_action('T1B')`, flag set and
  cleared), `/Tn_slot_not_connected` and `/Tn_action_raises` (flag left `True`).
- **Flag writers** in the whole blob (`n_Tn_action_flag` stores): `BoxAction.__init__`
  (`False`), this closure, `cmd_CR_BOX_PRE_OPT` 5757 (`True`), `cmd_CR_BOX_END_OPT` 5853
  (`False`); readers `send_data` and `stats`. 4228 stores `False`, not the value it found, so the
  first `T<n>` of a print clears what `CR_BOX_PRE_OPT` set (issues below).
- **Confidence**: high.

### `Tn_action(self, vtnn)` - pw `0xa6010`, impl `0xa0220`, lines 4583-(4657)

```
4583 def Tn_action(self, vtnn):
4584     last_tnn = self.box_action.box_save.last_cmd
4585     tnn = self.box_state.Tnn_map[vtnn]
4586     self.box_action.get_box_mode_and_wait()
4587     if last_tnn:
4588         last_Tnn_content = self.box_state.get_Tnn_content(last_tnn)
4589         Tnn_content = self.box_state.get_Tnn_content(tnn)
4590         if last_Tnn_content == Tnn_content:
4591             if self.box_action.box_save.error is None or self.box_action.box_save.error == 'filament_err':
4593                 if self.box_state.is_continue_print:
4594                     logging.info('is_continue_print, last_tnn[%s] is the same with tnn[%s]' % (last_tnn, tnn))
4595                     if self.box_action.get_filament_sensor_detect():
4596                         ret = self.power_loss_same_material_process(last_tnn, tnn, vtnn)
4597                         if ret and self.box_action.box_save.last_cmd:
4598                             self.box_action.update_filament_pos(self.box_action.box_save.last_cmd, self.box_action.box_save.last_cmd)
4599                             self.box_state.Tn_data['filament'] = 1
(4600)                       return ret
4601                 elif self.box_action.get_filament_sensor_detect() is True:
4602                     temp = self.box_action.get_material_target_temp(tnn)
4603                     self.box_action.quickly_wait_heating(temp)
4604                     logging.info('last_tnn[%s] is the same with tnn[%s]' % (last_tnn, tnn))
(4605)                   return True
4607     if self.box_state.is_continue_print:
4608         self.box_state.is_continue_print = False
4609     self.box_action.box_save.save_printer_accel(self.box_action.gcode_move.speed * 60,
4610         self.box_action.toolhead.get_max_accel(), self.box_action.gcode_move.speed_factor)
4611     self.box_action.z_down()
4612     self.box_action.box_save.save_fan()
4614     if self.box_action.is_use_ending_material:
4615         ret = self.box_action.is_use_ending_material_flush(err='z_err_extrusion_all_materials_err', vtnn=vtnn)
(4616)       if ret is False:
(4617)           return False
4619     if self.box_action.box_save.last_cmd is not None or self.box_action.get_filament_sensor_detect():
4620         ret = self.box_action.cut_material()
(4621)       if ret is False:
4622             if self.box_state.extrude_err:
4623                 self.box_state.clear_e_err()
4624                 self.box_action.box_save.recode_err('e_err_cut_err', last_tnn, tnn)
(4625)           else:
4626                 self.box_action.box_save.recode_err('cut_err', tnn=tnn, vtnn=vtnn)
(4627)           return False
4628         self.box_action.go_to_extrude_pos()
4629         self.box_action.check_and_extrude(8, 300)
(4630)   else:
4631         self.box_action.go_to_extrude_pos()
4632     ret = self.box_action.box_retrude_material()
(4633)   if ret is False:
4634         self.box_action.box_save.recode_err('retrude_err', last_tnn, tnn)
(4635)       return False
4636     ret = self.box_action.box_extrude_material(tnn)
(4637)   if ret is False:
4638         self.box_action.box_save.recode_err('box_extrude_err', last_tnn, tnn)
(4639)       return False
4640     ret = self.box_action.extruder_extrude(tnn)
(4641)   if ret is False:
4642         self.box_action.box_save.recode_err('extruder_extrude_err', last_tnn, tnn)
(4643)       return False
4644     if self.load_ai:
4645         self.load_ai.execute_toolhead_ai_waste_management()
4646     ret = self.material_change_flush(last_tnn, tnn)
(4647)   if ret is False:
4648         self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
(4649)       return False
4650     self.box_action.z_restore()
4651     self.gcode.run_script_from_command('G92 E0')
4652     self.gcode.run_script_from_command('G90')
4653     self.box_action.box_save.restore_printer_accel()
4654     if self.box_action.box_save.material_auto_refill_flag:
4655         self.box_action.box_save.material_auto_refill_flag = False
4656         self.gcode.run_script_from_command('RESUME')
(4657)   return True
```

- **D** 4590 `RichCompare(.., 2)` on the two `{'addr', 'num'}` dicts; 4591 a pointer test with
  `None`, then `PyUnicode_Equals(error, 'filament_err')`; 4601 a pointer test with `True` (so the
  `elif` holds only when the resume test at 4593 is false); 4609-4610 evaluate `speed * 60`,
  `get_max_accel()`, `speed_factor` in that order, three positional arguments. 4619: `last_cmd`
  pointer test with `None`; when `None`, `IsTrue(get_filament_sensor_detect())`. 4626 passes
  `tnn=`/`vtnn=` by keyword, the other `recode_err` calls `(name, last_tnn, tnn)`. 4629
  `(8, 300)` is a constant tuple. `self.load_ai` is `find_objs`'s `lookup_object('load_ai',
  None)`.
- **S** `MultiColorMeterialBoxWrapper.Tn_action/*`, G4 calls as recorders:
  - `/first_load` (no last slot, sensor empty: no cut, `go_to_extrude_pos`, retrude, extrude,
    flush, `z_restore`); `/first_load_filament_present` (cut first); `/change` (`last_cmd` set:
    cut without asking the sensor, which settles the 4619 `or`; `M220 S100`, then `G92 E0`, `G90`,
    `G0 F6000.00`, `M204 S5000`, `M220 S100.0` from stock's `speed_factor` default `1/60`).
  - Failures: `/cut_failed` (`recode_err('cut_err', tnn='T1B', vtnn='T1B')`),
    `/cut_failed_extrude_err` (`clear_e_err`, `e_err_cut_err`), `/retrude_failed`,
    `/extrude_failed`, `/flush_failed`, `/ending_material_failed`: each `False`, with
    `max_velocity`, `max_accel`, `speed_factor` left saved (`6000.0`, `5000`, `100.0`).
  - Same slot: `/same_slot_filament` (heat, `True`, no change), `/same_slot_no_filament` and
    `/same_slot_other_err` (full change), `/same_slot_filament_err` (`filament_err` counts as
    no error), `/resume_same_slot` (power-loss path, `update_filament_pos('T1B', 'T1B')`,
    `filament = 1`), `/resume_same_slot_failed` (`False` returned as is),
    `/resume_same_slot_empty` (resume flag cleared, full change).
  - `/ending_material`, `/load_ai` (`execute_toolhead_ai_waste_management()`),
    `/auto_refill_resume` (flag cleared, `RESUME`), `/unknown_vtnn` (`KeyError` before any
    call), `/before_ready` (`AttributeError` at 4609: `gcode_move` is `None` until
    `klippy:ready`, so `M220 S100` is not sent), `/resaves_after_failure` (limits left saved by
    an earlier failure, `9000.0`/`4000`/`150.0`, are overwritten with the current
    `6000.0`/`5000`/`100.0`; the success restores `M220 S100.0`).
- **Dead**: 4641-4643 (`extruder_extrude` returns only `True`).
- **Not restored on failure**: every `return False` after 4609 and every exception skips
  `z_restore` (4650) and `restore_printer_accel` (4653): `M220 S100` stays in force and the
  limits stay saved until a later successful `Tn_action`, `flush_err_retry_process` (the only
  other caller of `restore_printer_accel`) or `error(...)` sends and clears them (G1). A failure
  that built an `error` inside a callee (G4: `move_to_cut`, `box_retrude_material`,
  `box_extrude_material`) has already run that constructor, with `move_z` set by `z_down`.
- **WALL**: 4609 `M220 S100`; 4611 `z_down` (G4); 4615 `is_use_ending_material_flush` (G4:
  `SET_FILAMENT_SENSOR .. ENABLE=0`, `M400`, all slots extruded); 4620 `cut_material` (heater,
  `move_to_cut`, G4); 4628/4631 `go_to_extrude_pos`; 4629 `G91`, `G0 E8.00 F300.00`, `G90`,
  `M400`; 4632/4636 box retrude and feed (RS485, G4); 4645 load_ai waste management; 4646
  `material_change_flush`; 4650 `z_restore`; 4651-4653 `G92 E0`, `G90`, the restore triple;
  4656 `RESUME`.
- **Confidence**: high (every branch driven; the G4 callees' effects are G4's).

### `power_loss_same_material_process(self, last_tnn, tnn, vtnn)` - pw `0xaa11c`, impl `0xa61cc`, lines 4541-(4581)

```
4541 def power_loss_same_material_process(self, last_tnn, tnn, vtnn):
4542     Tnn_content = self.box_state.get_Tnn_content(tnn)
4543     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
4545     self.box_action.communication_get_filament_sensor_state(Tnn_content['addr'], 'MATERIAL')
4546     material_status = self.box_state.get_Tn_inner_data(Tnn_content['addr'], 'filament_sensor', subpart='material')
4547     self.box_action.communication_get_filament_sensor_state(Tnn_content['addr'], 'CONNECTIONS')
4548     connections_status = self.box_state.get_Tn_inner_data(Tnn_content['addr'], 'filament_sensor', subpart='connections')
4549     if material_status & connections_status & (1 << num_map[Tnn_content['num']]):
4551         if self.box_state.get_Tn_data(0, 0, uppart='filament_useup'):
4552             self.box_state.modify_Tn_data(0, 0, 0, uppart='filament_useup')
4553             self.box_action.update_filament_pos(tnn, tnn)
4554             self.box_state.Tn_data['filament'] = 1
4555         self.box_action.communication_set_box_mode(Tnn_content['addr'], 'PRINT', num=Tnn_content['num'])
4556         ret = self.flush_material()
(4557)       if ret is False:
4558             self.box_state.clear_e_err()
4559             self.box_action.box_save.recode_err('e_err_tn_extrude_err', tnn=tnn, vtnn=vtnn)
(4560)           return False
4561         self.box_state.is_continue_print = False
(4562)       return True
4563     elif connections_status & (1 << num_map[Tnn_content['num']]):
4565         self.box_action.communication_set_box_mode(Tnn_content['addr'], 'PRINT', num=Tnn_content['num'])
4570     material_type = self.box_state.get_tn_save_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
4571     self.box_state.modify_Tn_data(Tnn_content['addr'], material_type, 'material_type', Tnn_content['num'])
4572     color_value = self.box_state.get_tn_save_data(Tnn_content['addr'], 'color_value', Tnn_content['num'])
4573     self.box_state.modify_Tn_data(Tnn_content['addr'], color_value, 'color_value', Tnn_content['num'])
4575     self.box_action.extrusion_all_materials()
4576     completion = self.reactor.register_callback(self.box_action.material_auto_refill)
4577     completion.wait()
4579     if self.box_action.get_filament_sensor_detect() is False:
4580         self.box_action.box_save.recode_err('filament_err', last_tnn, tnn, addr=Tnn_content['addr'], filament_sensor_enable=False)
(4581)   return True
```

- **D** the `(0, 0)` and `(0, 0, 0)` argument tuples of 4551/4552 were recovered by disassembly
  (Ghidra drops `PyTuple_Pack`'s varargs): `objdump -d --start-address=0xef24
  --stop-address=0xf400` and `0xe6c4`-`0x1a154`, the `int_0` loads into `r1`-`r3`. 4553 passes
  `tnn` twice on all three call paths. 4563 tests the connection bitmask alone.
- **S** `MultiColorMeterialBoxWrapper.power_loss_same_material_process/*` (`'T1A', 'T1B',
  'T1B'`, T1's sensor bitmasks set, bit 1 = slot B): `/both_sensors_useup` (`filament_useup`
  reset, `update_filament_pos('T1B', 'T1B')`, `communication_set_box_mode(1, 'PRINT', num='B')`,
  `flush_material()`, `True`), `/both_sensors_not_useup`, `/both_sensors_flush_failed`
  (`clear_e_err`, `e_err_tn_extrude_err`, `False`), `/other_slot_bits` and `/connection_only`
  (restore path: saved type and colour copied back, `extrusion_all_materials()`,
  `reactor.register_callback(<box_action.material_auto_refill>)`, `.wait()`, `True`),
  `/neither_filament_absent` (`recode_err('filament_err', 'T1A', 'T1B', addr=1,
  filament_sensor_enable=False)`: no `SET_FILAMENT_SENSOR`, still `True`), `/unknown_tnn`
  (`KeyError`).
- **Timers**: 4576-4577 stock `register_callback` (`reactor.py:182-184`) runs
  `material_auto_refill(eventtime)` from a timer, and `wait()` (waketime `_NEVER` by default,
  `reactor.py:35-43`) blocks this greenlet until the callback's completion completes, which
  `ReactorCallback.invoke` does only after the callback returns (`reactor.py:51-55`). If
  `material_auto_refill` raises, Creality's `_check_timers` catches it and logs
  `[reactor timer traceback]: <e>` (`reactor.py:167-172`; upstream v0.12.0 has no handler
  there), klippy runs on, the completion never completes and this `wait()` never returns: the
  T-command hangs for good (settled from stock source).
- **WALL**: 4555/4565 box mode `PRINT` (RS485, G3); 4556 `flush_material` (below); 4575
  `extrusion_all_materials` (G4: every slot extruded); 4576 `material_auto_refill` (G4).
- **Confidence**: high.

### `material_change_flush(self, last_tnn, tnn)` - pw `0xae65c`, impl `0xab724`, lines 4493-(4517)

```
4493 def material_change_flush(self, last_tnn, tnn):
4495     self.gcode.run_script_from_command('M106 P0 S50')
4496     self.gcode.run_script_from_command('M400')
4498     flush_len = self.get_flush_len(last_tnn, tnn)
4500     flush_velocity, flush_percent = self.box_action.get_flush_velocity(last_tnn, tnn)
4502     last_temp, next_temp, flush_temp = self.box_action.get_flush_temp(last_tnn, tnn)
4504     last_max_temp, next_max_temp, flush_max_temp = self.box_action.get_flush_max_temp(last_tnn, tnn)
4506     self.box_action.quickly_wait_heating(flush_temp)
4507     if last_temp >= next_temp:
4508         ret = self.box_action.material_flush(flush_len, flush_velocity, flush_temp, flush_max_temp, flush_percent, tnn)
(4509)   else:
4510         ret = self.box_action.material_flush(flush_len, flush_velocity, flush_temp, flush_temp, flush_percent, tnn)
(4511)   if ret is False:
(4512)       return False
4513     Tnn_content = self.box_state.get_Tnn_content(tnn)
4514     self.box_action.remain_material.save(color=self.box_state.get_Tn_data(Tnn_content['addr'], 'color_value', Tnn_content['num']),
                                              type=self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num']))
4516     self.gcode.run_script_from_command('M104 S%d' % next_temp)
(4517)   return True
```

- **D** 4507 `RichCompare(.., 5)`; 4508 passes `flush_max_temp`, 4510 `flush_temp` twice; 4511 a
  pointer test with `False`; 4514 fetches `save` before building `{'color': .., 'type': ..}`.
- **S** `MultiColorMeterialBoxWrapper.material_change_flush/*` (`quickly_wait_heating`,
  `material_flush` recorders): `/to_hotter` (PLA to PETG: `material_flush(.., 250, 250, ..)`,
  `remain_material.save(color='000FF00', type='106002')`, `M104 S250`, `True`), `/to_cooler`
  (`flush_max_temp` as `max_temp`), `/flush_failed` (`False`, no save, no `M104`),
  `/remain_unbound` and `/before_ready` (`AttributeError` inside `get_flush_len`, after `M106
  P0 S50`, `M400`), `/unknown_tnn` (`KeyError`).
- `remain_material.save` stores the two strings as given (`filament_rack_wrapper.decode.md`,
  `save` py 37-38): the next change's source colour is this slot's raw `color_value`.
- **WALL**: 4508/4510 `material_flush` -> `Tn_Extrude` (extrudes `flush_len`), then
  `move_to_safe_pos` (G4). `M106 P0 S50`, `M104` are fan and heater, not motion.
- **Confidence**: high.

### `get_flush_len(self, last_tnn, current_tnn)` - pw `0xb39c8`, impl `0xae898`, lines 4422-4491

```
4422 def get_flush_len(self, last_tnn, current_tnn):
4423     ignore_ops = ['-1', 'none', 'unknown']
(4424)   coefficient = 1
4425     if last_tnn is None and self.box_action.remain_material.color is None:
4426         logging.info('last_tnn is none and save color is none')
4427         return self.box_action.boxcfg.Tn_extrude
4429     if self.box_action.print_stats.state == 'printing' and last_tnn is not None:
4430         logging.info('Try to get the resize length from the file')
4431         flush_len = self.get_flush_length_from_gcode(last_tnn, current_tnn)
4432         current_tnn_content = self.box_state.get_Tnn_content(current_tnn)
4433         last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
(4434)       if flush_len is not None:
4438             if self.is_different_type_material(last_tnn, current_tnn):
(4439)               coefficient = 2
4441                 logging.info('different material type')
4442                 if flush_len * coefficient > self.box_action.boxcfg.diff_material_type_min_flush_len:
4443                     return flush_len * coefficient
(4444)               else:
4445                     logging.info('different material type min flush len')
4446                     return self.box_action.boxcfg.diff_material_type_min_flush_len
4448             if flush_len * coefficient < self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length:
4449                 return self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length
4450             return flush_len * coefficient
4453     current_tnn_content = self.box_state.get_Tnn_content(current_tnn)
4456     tmp = self.box_action.remain_material.color
4457     if tmp is None or tmp in ignore_ops:
4458         logging.info('scv(last_tnn: %s) is ignore' % last_tnn)
4459         return self.box_action.boxcfg.Tn_extrude
4461     hex_pairs = [tmp[j:j + 2] for j in range(1, len(tmp), 2)]
4462     scv = [int(pair, 16) for pair in hex_pairs]
4464     tmp = self.box_state.get_Tn_data(current_tnn_content['addr'], 'color_value', current_tnn_content['num'])
4465     if tmp is None or tmp in ignore_ops:
4466         logging.info('tcv(last_tnn: %s) is ignore' % current_tnn)
4467         return self.box_action.boxcfg.Tn_extrude
4468     hex_pairs = [tmp[j:j + 2] for j in range(1, len(tmp), 2)]
4469     tcv = [int(pair, 16) for pair in hex_pairs]
4470     flush_len = self.box_action.get_flush_len(scv, tcv)
(4471)   if flush_len is None:
4472         logging.warning('[warning] do not get flush_len check the color_value of last_tnn(%s) and current(%s)' % (last_tnn, current_tnn))
4473         return self.box_action.boxcfg.Tn_extrude
4477     if self.is_different_type_material(last_tnn, current_tnn):
(4478)       coefficient = 2
4480         self.gcode.respond_info('different material type')
4481         if flush_len * coefficient > self.box_action.boxcfg.diff_material_type_min_flush_len:
4482             self.gcode.respond_info('flush_len: %f' % (flush_len * coefficient))
4483             return flush_len * coefficient
(4484)       else:
4485             logging.info('different material type min flush len')
4486             return self.box_action.boxcfg.diff_material_type_min_flush_len
4487     self.gcode.respond_info('flush_len: %f' % (flush_len * coefficient))
4489     if flush_len * coefficient < self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length:
4490         return self.box_action.boxcfg.box_first_clean_length + self.box_action.boxcfg.box_need_clean_length
4491     return flush_len * coefficient
```

- **D** 4425 reads `remain_material.color` only when `last_tnn is None`. The source colour is
  the rack's `remain_material.color` (`BoxAction.find_objs` 1293:
  `lookup_object('filament_rack').remain_material`), not `last_tnn`'s slot. 4457/4465: `tmp is
  None` is a pointer test, `tmp in ignore_ops` is `Contains(.., 2)` on the list (exact,
  case-sensitive `==`). 4461/4468: `range(1, len(tmp), 2)`, `int(pair, 16)`: **the first
  character is dropped**. 4442/4481 `>` and 4448/4489 `<` are strict. `last_tnn_content` (4433)
  is never read. The unreported structural lines are placed from the jumps.
- **S** `MultiColorMeterialBoxWrapper.get_flush_len/*` (rack colour `'0FF0000'`, slot `T1B`):
  - `/last_None_color_None` (`140`), `/same_type` and `/last_None_color_set` (`260.83`, from
    G2's FFI volume `626` / 2.4), `/different_type` (`521.67`, doubled), `/no_database` (type
    test `False`: `260.83`).
  - Colour forms: `/remain_colour_minus_1`, `/_none`, `/_unknown`, `/_None` (the value), `/_one_pair`
    (`[15]` is too short for `convert_scv`), `/_empty`, `/slot_colour_default` (`'-1'`): all
    `140`. `/remain_colour_hash` (`'#FF0000'`, `260.83`). `/remain_colour_None_string` (`'None'`
    -> `ValueError: .. 'on'`), `/remain_colour_upper_unknown` (`'Unknown'` -> `ValueError: ..
    'nk'`), `/remain_colour_int` (`TypeError`). `/remain_colour_bare_rrggbb` (`'FF0000'` read as
    `[240, 0, 0]`: `264.17` instead of `260.83`), `/slot_colour_bare` (`'00FF00'`: `257.5`).
  - Printing, matrix length from `get_flush_length_from_gcode` (stubbed): `/printing_gcode_None`
    (colour path), `/printing_gcode_same_low` (`170`, the floor `90 + 80`, an `int`),
    `/_same_floor` (`170.0`, not below), `/_same_high` (`300.0`), `/_different_low` and
    `/_different_edge` (`370`: `2 * 185.0` is not above), `/_different_high` (`600.0`),
    `/printing_last_None` (colour path).
  - `/remain_unbound_last_None` (`AttributeError` at 4425), `/print_stats_unbound` (at 4429),
    `/unknown_tnn` (`KeyError`).
- **Return types**: the skips and floors return the config attributes themselves (`int`s by
  default), the computed paths a `float`.
- **Confidence**: high.

### `get_flush_length_from_gcode(self, last_tnn, current_tnn)` - pw `0xb81a8`, impl `0xb47d0`, lines 4355-(4406)

```
4355 def get_flush_length_from_gcode(self, last_tnn, current_tnn):
4356     logging.info('flush; last_tnn: %s, current_tnn: %s' % (last_tnn, current_tnn))
4357     sdcard = self.printer.lookup_object('virtual_sdcard')
4358     flush_para = sdcard.get_gcode_flush_para()
(4359)   if flush_para is None:
4360         logging.warning('Error in getting flushing parameters')
(4361)       return None
4362     logging.info('flush_para: %s' % flush_para)
4363     flush_multiplier = flush_para['flush_multiplier']
(4364)   if flush_multiplier is None:
(4365)       flush_multiplier = 1
4366     flush_volumes_matrix = flush_para['flush_volumes_matrix']
4367     if flush_volumes_matrix is None or len(flush_volumes_matrix) < 2:
4368         logging.warning('gcode has no flush parameters')
(4369)       return None
4370     material_quantity = math.sqrt(len(flush_volumes_matrix))
4371     if material_quantity.is_integer() is False:
4372         logging.warning('flushing parameter format is abnormal')
(4373)       return None
4374     logging.info('material_quantity: %d' % material_quantity)
4375     flush_array = np.array(flush_volumes_matrix)
4376     flush_data_matrix = flush_array.reshape(int(material_quantity), int(material_quantity))
4387     for tn, vtnn in self.box_state.Tn_map.items():
4388         if last_tnn == self.box_state.Tnn_map[vtnn]:
4389             last_tnn = int(tn[1:])
(4390)           break
4391     if not isinstance(last_tnn, int) or last_tnn >= material_quantity:
4392         logging.warning('The box address does not comply with the rules, last_tnn: %s' % last_tnn)
(4393)       return None
4395     for tn, vtnn in self.box_state.Tn_map.items():
4396         if current_tnn == self.box_state.Tnn_map[vtnn]:
4397             current_tnn = int(tn[1:])
(4398)           break
4399     if not isinstance(current_tnn, int) or current_tnn >= material_quantity:
4400         logging.warning('The box address does not comply with the rules, current_tnn: %s' % current_tnn)
(4401)       return None
4403     flush_volume = flush_data_matrix[last_tnn][current_tnn]
4404     flush_len = self.box_action.material_volume_to_length(flush_volume) * flush_multiplier
4405     self.gcode.respond_info('flush_volume: %f, flush_len: %f' % (flush_volume, flush_len))
(4406)   return flush_len
```

- **D** 4371 compares with `False` by pointer (`is False`); 4391/4399 `PyLong_Check`
  (`isinstance(.., int)`) then `RichCompare(.., 5)`; 4377-4386 report nothing. Stock
  `virtual_sdcard.get_gcode_flush_para()` returns the slicer metadata's `flush_para` or `None`
  (`virtual_sdcard.py:984-990`, built in `metadata.py:410-423`).
- **S** `MultiColorMeterialBoxWrapper.get_flush_length_from_gcode/*`: `/para_None`,
  `/matrix_None`, `/one_material`, `/not_square` (each `None` with its warning),
  `/multiplier_None` (`T1A`->`T1B`, `120 / 2.4 = 50.0`), `/multiplied` (`250 / 2.4 * 1.5 =
  156.25`), `/missing_multiplier` (`KeyError: 'flush_multiplier'`), `/last_unknown`,
  `/last_None`, `/last_out_of_range` and `/current_out_of_range` (`T2A` is index 4 of a 2x2
  matrix) (each `None`), `/remapped` (`Tnn_map['T1A'] = 'T2A'`: `last_tnn 'T2A'` resolves to
  index 0, the first `T<k>` whose mapped slot matches).
- **Indexing**: the matrix index is the slicer tool number `k` of `T<k>` in `Tn_map`, matched
  through `Tnn_map`, so a remapped slot uses the slicer's row of the tool mapped to it.
- **Confidence**: high.

### `is_different_type_material(self, last_tnn, current_tnn)` - pw `0xb4594`, impl `0xb3c04`, lines 4407-(4421)

```
4407 def is_different_type_material(self, last_tnn, current_tnn):
4410     last_material_type = self.box_action.get_material_type(last_tnn, type=self.box_action.remain_material.type)
4411     current_material_type = self.box_action.get_material_type(current_tnn)
(4412)   if last_material_type is None or current_material_type is None:
(4413)       return False
4414     if last_material_type not in current_material_type and current_material_type not in last_material_type:
(4415)       return True
4417     last_temp = self.box_action.get_material_target_temp(tnn=last_tnn, type=self.box_action.remain_material.type)
4418     current_temp = self.box_action.get_material_target_temp(tnn=current_tnn)
4419     if abs(last_temp - current_temp) > 10:
(4420)       return True
(4421)   return False
```

- **D** 4414 two `Contains(.., 3)` (`not in`, substring tests); 4419 `abs` inlined for an exact
  `int` (`FUN_00031ab4`, *inference* `__Pyx_PyLong_AbsNeg`), `RichCompare(.., 10, 4)`.
- **S** `MultiColorMeterialBoxWrapper.is_different_type_material/*`: `/same_name_same_temp`
  (`False`), `/disjoint_names` (PLA, PETG: `True`), `/substring_close` (PLA, PLA-CF, 215/221:
  `False`), `/same_name_far` (215/235: `True`), `/same_name_10` (215/225: `False`, `>` strict),
  `/unknown_id` and `/no_database` (`False`: a missing database makes every change "same type"),
  `/remain_unbound` (`AttributeError`), `/remain_type_None_uses_slot` (G2's reader falls back to
  `last_tnn`'s slot).
- **Confidence**: high.

### `flush_material(self, velocity=300)` - pw `0xab570`, impl `0xaa3c8`, lines 4519-(4540)

```
4519 def flush_material(self, velocity=300):
4521     self.box_action.go_to_extrude_pos()
(4522)   speed = velocity
4523     if self.box_action.remain_material:
4524         speed = self.box_action.get_material_max_extrusion_speed(type=self.box_action.remain_material.type)
4525         speed = speed * 60 * 0.8 if speed else velocity
4526     flush_length = self.box_action.boxcfg.Tn_extrude
4527     flush_length_list = []
4528     self.box_action.cal_flush_list(flush_length, flush_length_list)
4529     for i in range(len(flush_length_list)):
4530         self.box_action.check_and_extrude(flush_length_list[i], speed, wait=True)
4531         self.box_action.blow()
4532         if self.box_action.box_save.error is not None:
4533             logging.warning('error: %s' % self.box_action.box_save.error)
(4534)           return False
4535         if i != len(flush_length_list) - 1:
4536             self.box_action.nozzle_clean(circle=False)
(4537)       else:
4538             self.box_action.nozzle_clean()
4539     self.box_action.move_to_safe_pos()
```

- **D** 4525: both multiplies report 4525, true arm `speed * 60 * 0.8`, false arm `velocity`
  (a conditional expression, *inference* of the source form); 4529 takes the list size once;
  falls off the end (`None`). Its only caller is `power_loss_same_material_process` 4556.
- **S** `MultiColorMeterialBoxWrapper.flush_material/*` (G4 calls as recorders): `/remain_bound`
  (`[90, 80]` at the database speed, `nozzle_clean(circle=False)` then `nozzle_clean()`,
  `None`), `/velocity_given`, `/remain_unbound` (speed stays `velocity`), `/remain_type_unknown`
  and `/no_database` (speed `None` -> `velocity`), `/one_segment` (`Tn_extrude` 100: one
  segment), `/error_after_first` (`False` after the first segment, no `move_to_safe_pos`).
- `check_and_extrude`'s `False` is ignored here; only `box_save.error` stops the loop.
- `remain_material` is a rack `RemainMaterial` after ready, which has no `__bool__` or
  `__len__` (`filament_rack_wrapper.surface.md`, method table): the 4523 test is false only
  for `None`.
- **WALL**: 4521 `go_to_extrude_pos`; per segment `G91`, `G0 E<len> F<speed>`, `G90`, `M400`
  (`check_and_extrude`, G4), `blow`, `nozzle_clean` wipes; 4539 `move_to_safe_pos`.
- **Confidence**: high.

### `cmd_material_change_flush(self, gcmd)` - pw `0xb9990`, impl `0xb83e4`, lines 4333-4354

```
4333 def cmd_material_change_flush(self, gcmd):
4334     if self.box_action.box_save.error is None:
4335         last_tnn = gcmd.get_command_parameters().get('LAST_TNN')
4336         tnn = gcmd.get_command_parameters().get('TNN')
(4337)      if last_tnn is None:
4338             last_tnn = self.box_action.box_save.last_cmd_tmp
(4339)      if tnn is None:
4340             if self.box_action.box_save.last_cmd is None:
4341                 logging.warning('tnn and last_cmd are None')
4342             tnn = self.box_action.box_save.last_cmd
4343         if (tnn is not None and tnn not in self.box_action.box_state.Tnn_map) or \
4344            (last_tnn is not None and last_tnn not in self.box_action.box_state.Tnn_map):
4345             logging.warning('TNN[%s] or LAST_TNN[%s] not in Tnn gcode' % (tnn, last_tnn))
(4346)           return
4347         ret = self.material_change_flush(last_tnn, tnn)
4348         if ret:
4349             self.box_action.set_cool_temp()
(4350)           return
4351         self.box_action.set_cool_temp()
4352         self.box_action.box_save.recode_err('macro_flush_err')
4353     cmd = gcmd.get_commandline()
4354     self.box_action.box_save.error_next_macro.append(cmd)
```

- **D** 4343/4344 `Contains(.., Tnn_map, 3)` behind `is not None` tests (the exact `or` layout
  is placed from the jumps).
- **S** `MultiColorMeterialBoxWrapper.cmd_material_change_flush/*`: `/given` (`set_cool_temp`
  only), `/failed` (`set_cool_temp`, `box_save.error = 'macro_flush_err'`, the command line
  queued in `error_next_macro`), `/error_set` (only queued), `/from_save` (`last_cmd_tmp`,
  `last_cmd`), `/both_None` (warning, `material_change_flush(None, None)` is called),
  `/unknown_tnn` (`t1b`: case-sensitive), `/unknown_last` (warning, nothing run), `/raises`
  (propagates, no `set_cool_temp`).
- `material_change_flush(None, None)` (S `/both_None`) raises in its `get_flush_len` unless the
  rack has a colour; `material_change_flush(last, None)` flushes with `tnn=None` before
  `get_Tnn_content(None)` raises at 4513 when `get_flush_len` returned early (`KeyError`, after
  `M106`/`M400` and the extrusion).
- **Confidence**: high.

### `cmd_material_flush(self, gcmd)` - pw `0xbc0ac`, impl `0xb9b50`, lines 4311-4332

```
4311 def cmd_material_flush(self, gcmd):
(4312)   velocity = None
(4313)   percent = None
4314     length = gcmd.get_int('LEN', self.box_action.boxcfg.Tn_extrude, minval=0, maxval=200)
(4315)   try:
4316         velocity = [int(i) for i in gcmd.get_command_parameters().get('VELOCITY').strip().split(',')]
4317     except Exception as err:
4318         self.gcode.respond_info('warning: get velocity failed, velocity: %s' % velocity)
4319         velocity = self.box_action.boxcfg.Tn_extrude_velocity
4320     min_temp = self.box_action.toolhead.extruder.get_heater().min_extrude_temp
4321     max_temp = self.box_action.toolhead.extruder.get_heater().max_temp
4322     logging.info('hys: min_temp = %s, max_temp = %s' % (min_temp, max_temp))
4323     temp = gcmd.get_int('TEMP', self.box_action.boxcfg.Tn_extrude_temp, minval=min_temp, maxval=max_temp)
(4324)   try:
4325         percent = [int(i) for i in gcmd.get_command_parameters().get('PERCENT').strip().split(',')]
4326     except Exception as err:
4327         self.gcode.respond_info('warning: get percent failed, percent: %s' % percent)
4328         percent = self.box_action.boxcfg.Tn_extrude_percent
4329     self.box_action.material_flush(length, velocity, temp, percent)
4330     ret = self.box_action.check_and_extrude(-5, 360)
(4331)   if ret is False:
4332         self.box_state.clear_e_err()
```

- **D** 4329 builds four positional arguments. `BoxAction.material_flush(self, length,
  velocity, temp, max_temp, percent, tnn)` (V): **the `PERCENT` list lands in `max_temp`**, and
  `percent`, `tnn` take their defaults (G4).
- **S** `MultiColorMeterialBoxWrapper.cmd_material_flush/*` (heater 170-300): `/defaults`
  (`material_flush(140, (360,), 220, (1,))`, both warnings with `None`, which settles the two
  initialisers), `/all_given` (`material_flush(100, [300, 200], 230, [60, 40])`),
  `/len_out_of_range` (`LEN=300`: Creality's `get_int` warns and returns `None`, so
  `material_flush(None, ..)`), `/temp_out_of_range` (`TEMP=100` -> `None`; the `key253`/`key252`
  `CommandWarning`s go through `warnings.warn` to stderr, outside the record), `/velocity_text`
  (fallback), `/extrude_failed` (`clear_e_err`), `/toolhead_unbound` (`AttributeError` at 4320).
- **WALL**: `material_flush` -> `Tn_Extrude`, `move_to_safe_pos` (G4); 4330 `G91`,
  `G0 E-5.00 F360.00`, `G90`, `M400`.
- **Confidence**: high.

### `cmd_get_flush_len(self, gcmd)` - pw `0x70610`, impl `0x6edc8`, lines 5361-5376

```
5361 def cmd_get_flush_len(self, gcmd):
5362     tmp = gcmd.get_command_parameters().get('SCV')
5363     if len(tmp) != 6:
5364         self.gcode.respond_info('warning, the length of "SCV" is not 6')
(5365)       return
5366     hex_pairs = [tmp[j:j + 2] for j in range(0, len(tmp), 2)]
5367     scv = [int(pair, 16) for pair in hex_pairs]
5368     self.gcode.respond_info('scv: %s' % scv)
5369     tmp = gcmd.get_command_parameters().get('TCV')
5370     if len(tmp) != 6:
5371         self.gcode.respond_info('warning, the length of "TCV" is not 6')
(5372)       return
5373     hex_pairs = [tmp[j:j + 2] for j in range(0, len(tmp), 2)]
5374     tcv = [int(pair, 16) for pair in hex_pairs]
5375     self.gcode.respond_info('tcv: %s' % tcv)
5376     self.box_action.get_flush_len(scv, tcv)
```

- **D** `range(0, len(tmp), 2)`: here pairs start at index 0, so the command takes a bare
  `RRGGBB` while the internal chain (`get_flush_len` above) skips the first character. `#` ends
  the argument text in stock's extended-command parser (`gcode.py:476-500`), so `SCV=#FF0000`
  arrives empty.
- **S** `MultiColorMeterialBoxWrapper.cmd_get_flush_len/*`: `/both` (`scv: [255, 0, 0]`, `tcv:
  [0, 255, 0]`, G2's `flush_volume: 443, nozzle_volume: 183`, `flush_len: 260.833333`),
  `/scv_missing` (`TypeError` from `len(None)`), `/scv_short`, `/tcv_short` (warning after the
  `scv` line), `/scv_not_hex` (`ValueError`).
- **Confidence**: high.

### `cmd_generate_flush_array(self, gcmd)` - pw `0x6a88c`, impl `0x6963c`, lines 5421-5438

```
5421 def cmd_generate_flush_array(self, gcmd):
5423     str = gcmd.get_command_parameters().get('FLUSH_ARRAY')
5424     self.gcode.respond_info('str: %s' % str)
5425     rows = str.strip().split('_')
5426     flush_array = []
5427     for row in rows:
5428         elements = row.split(',')
5429         row_array = []
5430         for element in elements:
5431             if element:
5432                 row_array.append(int(element))
5434         if row_array:
                 flush_array.append(row_array)
5435     self.gcode.respond_info('flush_array: %s' % flush_array)
(5436)   for i in range(4):
(5437)       for j in range(4):
5438             logging.info('flush_array[%d][%d] = %d' % (i, j, flush_array[i][j]))
```

- **D** the local is named `str` (V); 5436/5437 are C counters; the array is only logged.
- **S** `MultiColorMeterialBoxWrapper.cmd_generate_flush_array/*`: `/full` (16 log lines),
  `/empty_elements` and `/empty_row` (skipped), `/short` (`IndexError` after the response),
  `/text` (`ValueError`), `/missing` (`str: None`, then `AttributeError`).
- **Confidence**: high.

### `cmd_show_flush_list(self, gcmd)` - pw `0x5715c`, impl `0x56c60`, lines 5700-5704

```
5700 def cmd_show_flush_list(self, gcmd):
5701     flush_length = gcmd.get_float('FLUSH_LENGTH', default=0)
5702     flush_length_list = []
5703     self.box_action.cal_flush_list(flush_length, flush_length_list)
5704     self.gcode.respond_info('flush_length: %s' % flush_length_list)
```

- **S** `MultiColorMeterialBoxWrapper.cmd_show_flush_list/*`: `/absent` (`[90]`), `/170`
  (`[90, 80]`), `/400` (`[100, 100.0, 100.0, 100.0]`), `/negative` (`[90]`), `/text` (`None`
  through Creality's warning path, then G2's `TypeError`).
- **Hang**: G2's `cal_flush_list` never leaves its loop when `box_need_clean_length` is `0` and
  the length exceeds `box_need_clean_length_max` (D only, `decode.g2.md`); `FLUSH_LENGTH` above
  the maximum with `[box] box_need_clean_length: 0` reaches it. Not driven (it would stall the
  driver).
- **Confidence**: high.

### `cmd_get_flush_velocity_test(self, gcmd)` - pw `0xc4424`, impl `0xc3f80`, lines 4179-4182

```
4179 def cmd_get_flush_velocity_test(self, gcmd):
4180     last_tnn = gcmd.get('LAST')
4181     next_tnn = gcmd.get('NEXT')
4182     self.box_action.get_flush_velocity(last_tnn, next_tnn)
```

- **S** `MultiColorMeterialBoxWrapper.cmd_get_flush_velocity_test/both` (G2's reader runs),
  `/missing_next` (`key251` `CommandError` from stock `get` without a default).
- **Confidence**: high.

## Errors and retries

None of these methods builds or raises an `error(...)` itself (no `n_error` global load, no
`Raise` in their D); the `error`s on their paths are built inside G3/G4 callees (`send_data`
14 sites, `box_extrude_material` `key839`, `box_retrude_material` `key851`/`848`/`863`/`852`).
No method checks `ret` other than by identity with `False`, so `None` or any other value counts
as success. None has a `try`: collaborator exceptions propagate.

### `BoxError.handle_event(self, cls, monotonic)` - pw `0x1c63bc`, impl `0x1c3ca4`, lines 88-123

```
88  def handle_event(self, cls, monotonic):
89      cls = getattr(cls, 'box_action', cls)
90      if cls.box_save.last_err == self.message:
91          logging.warning('the same err, last_err: %s', cls.box_save.last_err)
(92)        return
93      cls.box_save.last_err = self.message
95      if any(k in self.message for k in ('key843', 'key853', 'key858', 'key859', 'key860', 'key861', 'key862')):
(96)        return
98      if cls.box_save.move_z:
99          cls.gcode.run_script_from_command('G91')
100         cls.gcode.run_script_from_command('G0 Z-%.2f F600' % cls.box_save.move_z)
101         cls.gcode.run_script_from_command('G90')
102         cls.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
103         cls.gcode.run_script_from_command('M400')
104         cls.box_save.move_z = 0.0
105     if cls.box_save.max_velocity:
106         cls.gcode.respond_info('max_velocity = %s' % cls.box_save.max_velocity)
107         cls.gcode.run_script_from_command('G0 F%.2f' % cls.box_save.max_velocity)
108         cls.box_save.max_velocity = None
109     if cls.box_save.max_accel:
110         cls.gcode.respond_info('max_accel = %s' % cls.box_save.max_accel)
111         cls.gcode.run_script_from_command('M204 S%d' % cls.box_save.max_accel)
112         cls.box_save.max_accel = None
113     if cls.box_save.speed_factor:
114         cls.gcode.respond_info('speed_factor = %s' % cls.box_save.speed_factor)
115         cls.gcode.run_script_from_command('M220 S%s' % cls.box_save.speed_factor)
116         cls.box_save.speed_factor = None
117     if cls.print_stats.state == 'paused':
118         cls.gcode.run_script_from_command('M104 S140')
119         cls.gcode.run_script_from_command('BOX_MOVE_TO_SAFE_POS')
120     if cls.print_stats.state == 'printing':
121         if cls.gcode.printer.lookup_object('pause_resume').pause_start == False:
122             cls.gcode.run_script_from_command('PAUSE')
123         cls.gcode.run_script_from_command('M400')
```

- **D** pw: exactly three positionals; `monotonic` is never read. 89 is Cython's three-argument
  `getattr` (`FUN_00035048`, disassembly `0x35048`, `0x33814`, `0x34fe4`). It swallows only
  `AttributeError`: S `BoxError.handle_event/box_action_missing` falls back to `cls` itself, and
  `/box_action_raises` passes a `RuntimeError` on. 91 passes the value as a logging argument,
  no `%`. 95 is an inlined `any(genexpr)` over the constant tuple, `k in self.message` (substring),
  `self.message` re-read per item; the genexpr's variable name is not in V. 121 compares with
  `== False` (`RichCompare`), so `0` pauses too. All G-code goes to `cls.gcode`, re-fetched.
- **S** `BoxError.handle_event/*`, a real `BoxError` as `self` and the wrapper as `cls`:
  `/as_registered` (`TypeError: .. takes exactly 3 positional arguments (1 given)`),
  `/as_registered_two_params` (`AttributeError: .. no attribute 'message'`), `/plain` (only
  `last_err` stored), `/same_as_last` (warning, return), `/quiet_key843`, `/_key853`,
  `/_key858`..`/_key862`, `/quiet_key_inside_text` (substring match: no motion with `move_z`
  set), `/move_z` (`G91`, `G0 Z-0.50 F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`, then `0.0`),
  `/move_z_negative` (`G0 Z--2.00 F600`), `/limits` (`max_velocity = 300.0`, `G0 F300.00`,
  `M204 S5000`, `M220 S1.0`, each cleared), `/limits_zero` (nothing), `/paused` (`M104 S140`,
  `BOX_MOVE_TO_SAFE_POS`), `/printing_not_paused` (`PAUSE`, `M400`), `/printing_pause_started`
  (`M400`), `/printing_pause_start_zero` (`PAUSE`), `/message_None` (`None == None`: the same-err
  return), `/message_None_after_other` (`TypeError` in the genexpr), `/script_raises` (`G91`
  sent, the `G0` raises: no `G90`, `move_z` kept).
- The body duplicates `error.__init__`'s block (G1, index motion table) on `cls.box_save`,
  without its `key890` exception.
- **Reachability**: issue 1 below; the body never runs in `1.1.7.0`.
- **Confidence**: high.

### `retrude_err_retry_process(self)` - pw `0xa0218`, impl `0x9dab4`, lines 4659-(4696)

```
4659 def retrude_err_retry_process(self):
4660     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
4661     tnn = self.box_action.box_save.error_tnn['tnn']
(4662)   if tnn is None:
4663         logging.warning('[error] last_tnn: %s, tnn: %s' % (last_tnn, tnn))
(4664)       return
4666     if last_tnn:
4667         last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
4668         ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
(4669)       if ret is False:
(4670)           return False
4671     elif self.box_action.box_save.error_tnn['addr']:
4672         ret = self.box_action.communication_set_box_mode(self.box_action.box_save.error_tnn['addr'], 'IDLE')
(4673)       if ret is False:
(4674)           return False
4675     self.box_action.box_save.clear_err()
4676     self.box_action.go_to_extrude_pos()
4677     ret = self.box_action.box_retrude_material()
(4678)   if ret is False:
4679         self.box_action.box_save.recode_err('retrude_err', last_tnn, tnn)
(4680)       return False
4681     ret = self.box_action.box_extrude_material(tnn)
(4682)   if ret is False:
4683         self.box_action.box_save.recode_err('box_extrude_err', last_tnn, tnn)
(4684)       return False
4685     ret = self.box_action.extruder_extrude(tnn)
(4686)   if ret is False:
4687         self.box_action.box_save.recode_err('extruder_extrude_err', last_tnn, tnn)
(4688)       return False
4689     ret = self.material_change_flush(last_tnn, tnn)
(4690)   if ret is False:
4691         self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
(4692)       return False
4693     self.gcode.run_script_from_command('G92 E0')
4694     self.gcode.run_script_from_command('G90')
4695     self.gcode.run_script_from_command('M400')
(4696)   return True
```

- **S** `MultiColorMeterialBoxWrapper.retrude_err_retry_process/*`: `/tnn_None` (warning,
  `None`), `/last_set` (`communication_set_box_mode(1, 'IDLE')`, `clear_err`, the chain,
  `G92 E0`, `G90`, `M400`, `True`), `/last_mode_failed` and `/addr_mode_failed` (`False`, error
  kept), `/addr_only` (`set_box_mode(2, 'IDLE')`), `/no_addr` (no frame), `/retrude_failed`,
  `/extrude_failed`, `/flush_failed` (each re-records its error, `False`), `/unknown_last`
  (`KeyError`).
- **Dead**: 4686-4688 (`extruder_extrude` returns only `True`).
- **Confidence**: high.

### `box_extrude_err_retry_process(self)` / `extruder_extrude_err_retry_process(self)` - impl `0x9be48` / `0x9a5c0`, lines 4698-(4725) / 4727-(4750)

```
4698 def box_extrude_err_retry_process(self):
4699     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
4700     tnn = self.box_action.box_save.error_tnn['tnn']
(4701)   if tnn is None:
4702         logging.warning('[error] tnn is None, last_tnn: %s, tnn: %s' % (last_tnn, tnn))
(4703)       return
4705     tnn_content = self.box_state.get_Tnn_content(tnn)
4706     ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
(4707)   if ret is False:
(4708)       return False
4709     self.box_action.box_save.clear_err()
4710-4721  box_extrude_material(tnn), extruder_extrude(tnn), material_change_flush(last_tnn, tnn),
             each with its recode_err and False, as in retrude_err_retry_process
4722-4724  G92 E0, G90, M400; (4725) return True

4727 def extruder_extrude_err_retry_process(self):
4728-4729  last_tnn, tnn as above
(4730)   if last_tnn is None and tnn is None:
4731         logging.warning('[error] last_tnn: %s, tnn: %s' % (last_tnn, tnn))
(4732)       return
4734-4738  tnn_content, IDLE frame (False -> return False), clear_err, as above
4739-4746  extruder_extrude(tnn), material_change_flush(last_tnn, tnn), each with its recode_err and False
4747-4749  G92 E0, G90, M400; (4750) return True
```

- **S** `MultiColorMeterialBoxWrapper.box_extrude_err_retry_process/*`: `/tnn_None`, `/plain`,
  `/mode_failed`, `/extrude_failed`, `/flush_failed`, `/unknown_tnn` (`KeyError`).
  `MultiColorMeterialBoxWrapper.extruder_extrude_err_retry_process/*`: `/both_None` (warning),
  `/last_None` (goes on), `/tnn_None` (`last_tnn` set: `KeyError: None` from
  `get_Tnn_content(None)`), `/plain`, `/mode_failed`, `/flush_failed`.
- **Dead**: the `extruder_extrude` `False` arms (4715-4717, 4740-4742).
- **Confidence**: high.

### `flush_err_retry_process(self)` - pw `0x9a5b8`, lines 4752-(4768)

```
4752 def flush_err_retry_process(self):
4753     self.box_action.go_to_extrude_pos()
4754     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
4755     tnn = self.box_action.box_save.error_tnn['tnn']
4756     tnn_content = self.box_state.get_Tnn_content(tnn)
4757     self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
4758     self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT', num=tnn_content['num'])
4759     self.box_action.box_save.clear_err()
4760     ret = self.material_change_flush(last_tnn, tnn)
(4761)   if ret is False:
4762         self.box_action.box_save.recode_err('flush_err', last_tnn, tnn)
(4763)       return False
4764     self.box_action.z_restore()
4765     self.gcode.run_script_from_command('G92 E0')
4766     self.gcode.run_script_from_command('G90')
4767     self.box_action.box_save.restore_printer_accel()
(4768)   return True
```

- **S** `MultiColorMeterialBoxWrapper.flush_err_retry_process/*`: `/plain` (`IDLE`, `PRINT`
  `num='B'`, flush, `z_restore`, `G92 E0`, `G90`, then `G0 F6000.00`, `M204 S5000`,
  `M220 S100.0` from the saved limits, all cleared), `/mode_failed_ignored` (both mode results
  are dropped), `/flush_failed` (`flush_err`, `False`: no `z_restore`, limits kept), `/tnn_None`
  (`KeyError: None` after `go_to_extrude_pos`).
- This and `Tn_action` are the only callers of `restore_printer_accel`, so this retry is what
  undoes a `Tn_action` that failed in its flush.
- **Confidence**: high.

### `filament_err_retry_process(self, last_tnn=None, tnn=None)` - pw `0x98d54`, impl `0x970cc`, lines 4770-(4798)

```
4770 def filament_err_retry_process(self, last_tnn=None, tnn=None):
4771     _last_tnn = self.box_action.box_save.error_tnn['last_tnn'] if last_tnn is None else last_tnn
4772     _tnn = self.box_action.box_save.error_tnn['tnn'] if tnn is None else tnn
(4773)   if _tnn is None:
4774         logging.warning('[error] tnn is None, last_tnn: %s, tnn: %s' % (_last_tnn, _tnn))
(4775)       return
4777     tnn_content = self.box_state.get_Tnn_content(_tnn)
4778     ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
(4779)   if ret is False:
(4780)       return False
4781     self.box_action.box_save.clear_err()
4782     ret = self.box_action.box_extrude_material(_tnn)
(4783)   if ret is False:
4784         self.box_action.box_retrude_material()
4785         self.box_action.box_save.recode_err('box_extrude_err', _last_tnn, _tnn)
(4786)       return False
4787-4794  extruder_extrude(_tnn), material_change_flush(_last_tnn, _tnn), each with its recode_err and False
4795-4797  G92 E0, G90, M400; (4798) return True
```

- **D** 4771/4772 are one-line conditionals (arm order not readable); the `_tnn is None` test
  sits only on the `error_tnn` arm.
- **S** `MultiColorMeterialBoxWrapper.filament_err_retry_process/*`: `/from_error_tnn`,
  `/arguments` (`last_tnn='T1C', tnn='T1D'` win over `error_tnn`), `/tnn_None`, `/mode_failed`,
  `/extrude_failed` (`box_retrude_material()` first, then `box_extrude_err` replaces the
  cleared `filament_err`), `/flush_failed`.
- It never records `filament_err`, so G2's `SET_FILAMENT_SENSOR` arm is not reached from here.
- **Confidence**: high.

### `empty_print_retry_process(self)` - pw `0x970c4`, impl `0x96118`, lines 4800-4811

```
4800 def empty_print_retry_process(self):
4801     tnn = self.box_action.box_save.error_tnn['tnn']
(4802)   if tnn is None:
4803         logging.warning('[warning] tnn is None, error_tnn: %s' % tnn)
4804         self.box_action.box_save.clear_err()
(4805)       return
4806     tnn_content = self.box_state.get_Tnn_content(tnn)
4807     self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
4808     self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT', num=tnn_content['num'])
4809     self.box_action.box_save.clear_err()
4810     temp = self.box_action.get_material_target_temp(tnn)
4811     self.box_action.quickly_wait_heating(temp)
```

- **S** `MultiColorMeterialBoxWrapper.empty_print_retry_process/*`: `/tnn_None` (warning, error
  cleared), `/plain` (`IDLE`, `PRINT`, cleared, G2's reader falls back to `220` for slot `'-1'`,
  `quickly_wait_heating(220)`).
- **Confidence**: high.

### `macro_err_retry_process(self)` - pw `0x96110`, impl `0x94844`, lines 4813-4837

```
4813 def macro_err_retry_process(self):
4814     gcmd = list(self.box_action.box_save.error_next_macro)
4815     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
4816     tnn = self.box_action.box_save.error_tnn['tnn']
4817     addr = self.box_action.box_save.error_tnn['addr']
4819     if tnn:
4820         tnn_content = self.box_state.get_Tnn_content(tnn)
4821         ret = self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
(4822)       if ret is False:
(4823)           return False
4824     elif last_tnn:
4825         last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
4826         ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
(4827)       if ret is False:
(4828)           return False
4829     elif addr:
4830-4832      the same with addr itself
4833     self.box_action.box_save.clear_err()
4834     logging.info('gcmd: %s' % gcmd)
4835     for i in range(len(gcmd)):
4836         self.gcode.run_script_from_command(gcmd[i])
4837     self.gcode.run_script_from_command('M400')
```

- **D** 4814 `PySequence_List`: a copy, taken before `clear_err` empties the attribute. Locals
  (V): `self gcmd last_tnn tnn addr tnn_content ret last_tnn_content i`, so the `last_tnn` arm
  binds `last_tnn_content`.
- **S** `MultiColorMeterialBoxWrapper.macro_err_retry_process/*`: `/tnn` (`IDLE` on box 1, the
  two queued lines replayed in order, `M400`, queue emptied), `/last_only` (box 2), `/addr_only`
  (`addr` 3 as given), `/nothing` (no frame), `/empty_list` (`M400` only), `/mode_failed`
  (`False`, nothing replayed), `/script_raises` (the second line raises: no `M400`, error already
  cleared).
- The queue's other users in the blob are `cmd_material_change_flush` (S
  `cmd_material_change_flush/error_set`, `/failed`), `cmd_box_extrude_material`,
  `cmd_box_retrude_material`, `cmd_cut_material`, `cmd_extruder_extrude` and
  `BoxSave` (G2).
- **Confidence**: high.

### `print_end_err_retry_process(self)` / `print_end_move_to_cut_err_retry_process(self)` - impl `0x93f30` / pw `0x939a0`, lines 4839-4848 / 4857-4866

```
4839 def print_end_err_retry_process(self):
4840     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
4842     if last_tnn:
4843         last_tnn_content = self.box_state.get_Tnn_content(last_tnn)
4844         ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
(4845)       if ret is False:
(4846)           return False
4847     self.box_action.box_save.clear_err()
4848     self.gcode.run_script_from_command('END_PRINT')

4857 def print_end_move_to_cut_err_retry_process(self):
4858     self.box_action.box_save.clear_err()
4859     self.box_action.go_to_extrude_pos()
4860     ret = self.box_action.box_retrude_material()
(4861)   if ret is False:
4862         self.box_action.box_save.recode_err('print_end_err', self.box_action.box_save.last_cmd)
(4863)       return False
4864     self.box_action.move_to_safe_pos()
4865     self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
4866     self.box_action.box_save.last_cmd = None
```

- **S** `MultiColorMeterialBoxWrapper.print_end_err_retry_process/*`: `/last_set` (`IDLE`,
  cleared, `END_PRINT`), `/last_None` (no frame), `/mode_failed`.
  `MultiColorMeterialBoxWrapper.print_end_move_to_cut_err_retry_process/*`: `/plain`
  (`last_cmd_tmp = 'T1B'`, `last_cmd = None`), `/retrude_failed` (`print_end_err` with
  `last_cmd` as `last_tnn`, `False`).
- **Confidence**: high.

### `macro_extrusion_all_materials_err_retry_process(self)` - pw `0x93f28`, lines 4850-4855

```
4850 def macro_extrusion_all_materials_err_retry_process(self):
4851     tnn = self.box_action.box_save.error_tnn['tnn']
4852     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
4853     self.box_action.box_save.clear_err()
4854     self.cmd_extrusion_all_materials(None)
4855     self.filament_err_retry_process(tnn=tnn, last_tnn=last_tnn)
```

- **S** `MultiColorMeterialBoxWrapper.macro_extrusion_all_materials_err_retry_process/plain`
  (both slots captured before `clear_err`, `cmd_extrusion_all_materials(None)`,
  `filament_err_retry_process(tnn='T1B', last_tnn='T1A')`).
- **Confidence**: high.

### `Tnn_retry_process(self)` - pw `0x92ee8`, impl `0x8f5c4`, lines 4868-4923

```
4868 def Tnn_retry_process(self):
4869     logging.info('error: %s, tnn: %s, last_tnn: %s, addr: %s' % (
4870         self.box_action.box_save.error, self.box_action.box_save.error_tnn['tnn'],
4871         self.box_action.box_save.error_tnn['last_tnn'], self.box_action.box_save.error_tnn['addr']))
4872     self.box_action.box_save.last_err = None
4873     self.box_action.go_to_extrude_pos()
4874     if self.box_action.box_save.material_auto_refill_flag:
4875         self.box_action.box_save.material_auto_refill_flag = False
4876     if self.box_action.box_save.error == 'cut_err' or \
4877             self.box_action.box_save.error == 'z_err_extrusion_all_materials_err' or \
4878             self.box_action.box_save.error == 'e_err_tn_extrude_err':
4879         vtnn = self.box_action.box_save.error_tnn['vtnn']
4880         self.box_action.box_save.clear_err()
4882         self.Tn_action(vtnn)
4883     elif self.box_action.box_save.error == 'retrude_err' or \
4884             self.box_action.box_save.error == 'e_err_cut_err':
4886         self.retrude_err_retry_process()
4887     elif self.box_action.box_save.error == 'box_extrude_err':
4889         self.box_extrude_err_retry_process()
4890     elif self.box_action.box_save.error == 'extruder_extrude_err':
4892         self.extruder_extrude_err_retry_process()
4893     elif self.box_action.box_save.error == 'flush_err':
4894         self.flush_err_retry_process()
4895     elif self.box_action.box_save.error == 'filament_err':
4899         self.filament_err_retry_process()
4900     elif self.box_action.box_save.error == 'empty_print':
4901         self.box_state.resume_flag = True
4902         logging.info('set resume_flag')
4903         self.empty_print_retry_process()
4904     elif self.box_action.box_save.error == 'macro_extrusion_all_materials_err':
4905         self.macro_extrusion_all_materials_err_retry_process()
4906     elif self.box_action.box_save.error == 'print_end_move_to_cut_err':
4907         self.print_end_move_to_cut_err_retry_process()
4908     elif self.box_action.box_save.error in self.box_action.box_save.macro_error_list:
4909         self.macro_err_retry_process()
4910     elif self.box_action.box_save.error in self.box_action.box_save.cr_break_err_list:
4911         self.cr_break_err_retry_process()
4912     elif self.box_action.box_save.error == 'print_end_err':
4913         self.print_end_err_retry_process()
4915     if self.box_action.box_save.error is not None:
4916         self.box_action.set_cool_temp()
(4917)   else:
4918         if self.box_action.print_stats.state == 'paused':
4919             self.gcode.run_script_from_command('RESUME')
4920             if self.box_state.resume_flag:
4921                 self.gcode.run_script_from_command('M400')
4922                 self.box_state.resume_flag = False
4923                 logging.info('clear resume_flag')
```

- **D** each comparison re-reads `box_save.error`; 4908/4910 `Contains(.., 2)`; every retry is
  called without arguments and its result dropped. No statement reports at 4881, 4885, 4888,
  4891, 4896-4898, 4914.
- **S** `MultiColorMeterialBoxWrapper.Tnn_retry_process/*`, retries stubbed: one scenario per
  dispatched value (`/cut_err`, `/z_err_extrusion_all_materials_err`, `/e_err_tn_extrude_err`:
  `vtnn` read before `clear_err`, `Tn_action('T1B')`, then `RESUME` since the error is gone;
  `/retrude_err`, `/e_err_cut_err`, `/box_extrude_err`, `/extruder_extrude_err`, `/flush_err`,
  `/filament_err`, `/empty_print`, `/macro_extrusion_all_materials_err`,
  `/print_end_move_to_cut_err`, `/macro_flush_err`, `/cr_break_cut_err`, `/print_end_err`: the
  matching retry, then `set_cool_temp` as the stub leaves the error), `/state_err` (no handler,
  `set_cool_temp`), `/cleared_paused` (`RESUME`), `/cleared_printing` (nothing),
  `/empty_print_cleared` (`RESUME`, `M400`, `resume_flag` cleared), `/no_error` (refill flag
  cleared, `RESUME`), `/no_error_print_stats_unbound` (`AttributeError` at 4918).
- Its only caller is `cmd_Tnn_retry_process`, a G-code command: the `Tn_action`
  here runs with `Tn_action_flag` as found, `False` outside a print.
- **WALL**: 4873 `go_to_extrude_pos` on every call; the dispatched retry; 4919 `RESUME`.
- **Confidence**: high.

### `cr_break_err_clear(self)` / `cr_break_err_retry_process(self)` - impl `0x55fbc` / pw `0x55fb4`, lines 5707-5720 / 5721-5746

```
5707 def cr_break_err_clear(self):
5708     vtnn = self.box_action.box_save.error_tnn['vtnn']
5709     last_tnn = self.box_action.box_save.error_tnn['last_tnn']
5710     self.box_action.box_save.clear_err()
(5711)   tnn_content = None
5712     if vtnn:
5713         tnn = self.box_state.Tnn_map[vtnn]
5714         tnn_content = self.box_state.get_Tnn_content(tnn)
5715     elif last_tnn:
5716         tnn_content = self.box_state.get_Tnn_content(last_tnn)
(5717)   else:
5718         logging.info('unmarked')
(5719)       return
5720     self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')

5721 def cr_break_err_retry_process(self):
5722     if self.box_action.box_save.error == 'cr_break_ending_flush_err':
5723         self.box_action.box_save.clear_err()
5724         self.gcode.run_script_from_command('CR_BOX_PRE_OPT')
5725     elif self.box_action.box_save.error == 'cr_break_cut_err':
5726-5727      clear_err(), CR_BOX_CUT
5728     elif self.box_action.box_save.error == 'cr_break_retrude_err':
5729-5730      clear_err(), CR_BOX_RETRUDE
5731     elif self.box_action.box_save.error == 'cr_break_box_extrude_err':
5732         vtnn = self.box_action.box_save.error_tnn['vtnn']
5733         self.box_action.box_save.clear_err()
5734         self.gcode.run_script_from_command('CR_BOX_EXTRUDE TNN=%s' % vtnn)
5735     elif self.box_action.box_save.error == 'cr_break_extruder_extrude_err':
5736         vtnn = self.box_action.box_save.error_tnn['vtnn']
5737         self.box_action.box_save.clear_err()
5738         tnn = self.box_state.Tnn_map[vtnn]
5739         ret = self.box_action.extruder_extrude(tnn)
(5740)       if ret is False:
5741             self.box_action.box_save.recode_err('cr_break_extruder_extrude_err', vtnn=vtnn)
(5742)           return False
5743     elif self.box_action.box_save.error == 'cr_break_flush_err':
5744-5746      vtnn read, clear_err(), CR_BOX_FLUSH TNN=<vtnn>
```

- **S** `MultiColorMeterialBoxWrapper.cr_break_err_clear/*`: `/vtnn` (`IDLE` on box 1),
  `/last_only` (box 2), `/unmarked` (log, no frame; error cleared in every case),
  `/unknown_vtnn` (`KeyError` after the clear). `MultiColorMeterialBoxWrapper.cr_break_err_retry_process/*`:
  one scenario per `cr_break_*` value (`CR_BOX_PRE_OPT`, `CR_BOX_CUT`, `CR_BOX_RETRUDE`,
  `CR_BOX_EXTRUDE TNN=T1B`, `extruder_extrude('T1B')`, `CR_BOX_FLUSH TNN=T1B`), `/retrude_err`
  (no match, nothing), `/box_extrude_vtnn_None` (`CR_BOX_EXTRUDE TNN=None`),
  `/extruder_extrude_unknown_vtnn` (`KeyError`).
- **Dead**: 5740-5742.
- **Confidence**: high.

## Error state, lifecycle and connection

The callees' sets are in the recorder table; `communication_get_box_state` (`GET_BOX_STATE`)
returns `True`, `False` or `None` (timeout), and `heart_process` (G3) is the caller of
`get_connect_state`, `box_connect_state_check` and `test_error`.

### `has_flushing_sign(self)` / `find_objs(self)` - impl `0xc3e18` / pw `0xc3e10`, lines 4184-4185 / 4187-4195

```
4184 def has_flushing_sign(self):
4185     return self.box_action.has_flushing_sign()

4187 def find_objs(self):
4188     self.load_ai = self.printer.lookup_object('load_ai', None)
4189     self.box_action.find_objs()
4190     self.box_action.box_save.find_objs()
4191     self.printer.send_event('box:ready')
4192     self.reactor.register_callback(self.heart_process)
4193     if self.box_action.boxcfg.cut_pos_x > self.box_action.boxcfg.pre_cut_cal_pos_x \
             or self.box_action.boxcfg.cut_pos_x < self.config.getsection('stepper_x').getfloat('position_min'):
4194         self.gcode.respond_raw(key_cut_pos_err % self.box_action.boxcfg.cut_pos_x)
4195         logging.warning(key_cut_pos_err % self.box_action.boxcfg.cut_pos_x)
```

- **S** `MultiColorMeterialBoxWrapper.has_flushing_sign/absent` (`False`), `/present` (`True`,
  file removed); `MultiColorMeterialBoxWrapper.find_objs/plain` (`load_ai` bound,
  `BoxAction.find_objs` (recorder), `box:ready` sent, `register_callback(heart_process)`, no
  report), `/cut_pos_above_pre_cal` (`respond_raw('!! {"code":"key855", .. "values":
  [-4.00]}')` and the same warning), `/cut_pos_below_stepper_min` (the config value of
  `[stepper_x] position_min`, not the runtime one `cut_pos_x` replaced).
- `box:ready` has no handler in the stock tree (`surface.md`).
- **Timers**: 4192 starts `heart_process` on the reactor (G3), which drives the methods below.
- **Confidence**: high.

### `error_clear(self)` - pw `0x8f5bc`, lines 4925-5003

```
4925 def error_clear(self):
4926     error_tnn = self.box_action.box_save.error_tnn
4927     error = self.box_action.box_save.error
4928     logging.info('error: %s, error_tnn: %s' % (error, error_tnn))
4929     if error in self.box_action.box_save.cr_break_err_list:
4930         self.cr_break_err_clear()
(4931)       return
4932     if error not in self.box_action.box_save.error_list and error not in self.box_action.box_save.macro_error_list:
4934         logging.warning('[warning] error(%s) not in error list' % error)
(4935)       return
4936     if self.box_action.box_save.material_auto_refill_flag:
4937         self.box_action.box_save.material_auto_refill_flag = False
4938     if error in ('cut_err', 'macro_cut_err', 'flush_err', 'macro_flush_err',
4939                  'print_end_move_to_cut_err', 'z_err_extrusion_all_materials_err', 'e_err_tn_extrude_err'):
(4940)       pass                                    # written as a chain of ==; nothing but the clear
4941     elif error in ('retrude_err', 'macro_retrude_err', 'e_err_cut_err'):
4943         if error_tnn['last_tnn'] is None:
4944             if error_tnn['addr']:
4945                 ret = self.box_action.communication_set_box_mode(error_tnn['addr'], 'IDLE')
(4946-4947)          if ret is False: return False
(4948)       else:
4949             last_tnn_content = self.box_state.get_Tnn_content(error_tnn['last_tnn'])
4950             ret = self.box_action.communication_set_box_mode(last_tnn_content['addr'], 'IDLE')
(4951-4952)      if ret is False: return False
4953     elif error in ('box_extrude_err', 'extruder_extrude_err', 'macro_box_extrude_err', 'macro_extruder_extrude_err'):
4956         if error_tnn['tnn'] is None:
4957             logging.warning('[warning] tnn is None, error_tnn: %s' % error_tnn)
4958             self.box_action.box_save.clear_err()
(4959)           return
4960         tnn_content = self.box_state.get_Tnn_content(error_tnn['tnn'])
4961         self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
4962     elif error == 'state_err':
4963-4967      addr None: warning '[error] addr: None', clear_err, return; else IDLE to addr
4968     elif error == 'filament_err':
4969         self.box_action.box_save.box_filament_err = False
4971-4976      as the box_extrude group
4977     elif error == 'empty_print':
4978-4981      tnn None: warning, clear_err, return
4982         tnn_content = self.box_state.get_Tnn_content(error_tnn['tnn'])
4983         self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
4984         self.box_action.communication_set_box_mode(tnn_content['addr'], 'PRINT', num=tnn_content['num'])
4985     elif error == 'print_end_err':
4986-4994      last_tnn's box, else addr: IDLE, and `ret is False` returns False
4995         elif self.box_action.box_save.last_cmd:
4996             tnn_content = self.box_state.get_Tnn_content(self.box_action.box_save.last_cmd)
4997             self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
4998     elif error == 'macro_extrusion_all_materials_err':
4999         tnn_content = self.box_state.get_Tnn_content(self.box_action.box_save.last_cmd)
5000         self.box_action.communication_set_box_mode(tnn_content['addr'], 'IDLE')
5001         self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
5002         self.box_action.box_save.last_cmd = None
5003     self.box_action.box_save.clear_err()
```

- **D** 4929 `Contains(.., 2)`, 4932/4933 `Contains(.., 3)`; the 4938-5000 tests are
  `PyUnicode_Equals` chains (the tuple form above is shorthand); only the 4945, 4950, 4988,
  4992 results are tested.
- **S** `MultiColorMeterialBoxWrapper.error_clear/*`: `/cr_break` (`cr_break_err_clear()`,
  error not cleared here), `/not_listed`, `/none` (warning, nothing cleared), `/cut_err_refill_flag`
  (flag cleared, error cleared, no frame), `/retrude_addr` (`IDLE` on 2),
  `/retrude_addr_mode_failed` and `/retrude_last_mode_failed` and `/print_end_last_mode_failed`
  (`False`, error kept), `/retrude_last` (box 1, `addr` ignored), `/retrude_nothing`,
  `/box_extrude_tnn_None`, `/box_extrude` (box 2), `/box_extrude_mode_failed_ignored`,
  `/state_err_addr_None`, `/state_err` (box 3), `/filament_err` and `/filament_err_tnn_None`
  (`box_filament_err = False` either way), `/empty_print` (`IDLE` then `PRINT num='D'` on box 3),
  `/print_end_last`, `/print_end_addr`, `/print_end_last_cmd` (box 4), `/print_end_nothing`,
  `/macro_extrusion_all` (`last_cmd` moved to `last_cmd_tmp`), `/macro_extrusion_all_last_cmd_None`
  (`KeyError: None`, error left set).
- **Confidence**: high.

### `get_connect_state(self)` - pw `0x882d8`, lines 5026-5063

```
5026 def get_connect_state(self):
5027     action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
(5028)   need_preload_addrs = 0
5029     for i in range(4):
5030         state = self.box_state.get_Tn_data(i + 1, 'state')
5031         if addr_manager_table_mb[i].online == 1 and addr_manager_table_mb[i].mode == 0 \
                 and (state == 'disconnect' or state == 'None'):
5032             self.box_state.modify_Tn_data(i + 1, 'connect', 'state')
5033             connected_type = addr_manager_table_mb[i].type
5034             if connected_type == DEV_TYPE_CFS_PRO:
5035                 self.box_state.modify_Tn_data(i + 1, 'CFS-Pro', 'type')
5036             elif connected_type == DEV_TYPE_MB:
5037                 self.box_state.modify_Tn_data(i + 1, 'CFS', 'type')
5039             self.box_action.communication_set_box_mode(i + 1, 'IDLE')
5042             self.box_action.communication_get_version_sn(i + 1)
5044             last_uuid = self.box_state.get_Tn_data(i + 1, 'uuid')
5045             new_uuid = addr_manager_table_mb[i].uniid
5046             logging.info(f'get_connect_state:  last_uuid:{last_uuid}, new_uuid:{new_uuid}')
5047             if state == 'None' or last_uuid != new_uuid:
5049                 need_preload_addrs |= 1 << i
5050                 self.box_action.communication_get_hardware_status(i + 1)
5051                 self.box_action.communication_get_filament_sensor_state(i + 1, 'MATERIAL')
5052                 material_status = self.box_state.get_Tn_inner_data(i + 1, 'filament_sensor', subpart='material')
5053                 Tn = 'T' + str(i + 1)
5054                 self.box_state.sync_tn_data(Tn, material_status)
5055                 self.reactor.register_callback(self.box_action.update_same_material_list)
5056                 self.box_state.modify_Tn_data(i + 1, addr_manager_table_mb[i].uniid, 'uuid')
5057                 self.load_dry_state()
5058             if self.box_action.box_save.preloading_en:
5059                 self.box_action.communication_set_pre_loading(i + 1, action_map['OPEN'])
(5060)           else:
5061                 self.box_action.communication_set_pre_loading(i + 1, action_map['CLOSE'])
5062     if need_preload_addrs != 0 and self.box_action.box_save.preloading_poweron \
             and self.box_action.get_filament_sensor_detect() is False:
5063         self.gcode.run_script('BOX_FIRST_POWER_ON_PRELOAD ADDRS=%d' % need_preload_addrs)
```

- **D** `addr_manager_table_mb` is `auto_addr_wrapper`'s list, shared (G1); `DEV_TYPE_MB = 1`,
  `DEV_TYPE_CFS_PRO = 10` (`surface.txt:18-19`). 5056 stores the `uniid` list object itself.
  5063 is `run_script`, which takes `gcode.mutex`, from the `heart_process` timer.
- **S** `MultiColorMeterialBoxWrapper.get_connect_state/*`, table swapped in:
  `/none_online`, `/mode_not_0`, `/already_connected` (nothing), `/box_1_new_cfs_pro` (`state`
  `connect`, `type` `CFS-Pro`, `IDLE`, version, hardware, material sensor, `sync_tn_data`,
  `register_callback(update_same_material_list)`, `uuid [7]`, `load_dry_state`,
  `set_pre_loading(1, 0)`), `/box_1_preload_poweron` (`set_pre_loading(1, 1)`, then
  `run_script('BOX_FIRST_POWER_ON_PRELOAD ADDRS=1')`), `/box_1_preload_sensor_filament` (no
  script), `/box_2_reconnect_same_uuid` (`IDLE`, version, `set_pre_loading(2, 0)` only),
  `/box_2_reconnect_new_uuid` (full re-read; type `5` leaves `type` alone).
- **WALL**: 5039 IDLE frame; 5059/5061 `SET_PRE_LOADING` open/close (feed motor); 5063
  `BOX_FIRST_POWER_ON_PRELOAD` (its handler runs the feed motors) from a timer.
- **Confidence**: high.

### `box_connect_state_check(self)` - pw `0x82d9c`, lines 5080-5097

```
5080 def box_connect_state_check(self):
(5081)   num = 0
(5082)   for i in range(1, 5):
5083         state = self.box_action.box_state.get_Tn_data(i, 'state')
5084         if state == 'connect':
5085             num += 1
5086     if num == 0:
5087         self.box_action.box_state.modify_Tn_data(0, 'disconnect', None, uppart='state')
5088         if self.box_action.box_state.Tn_data['enable'] == 1:
5089             self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1')
5090     elif self.box_action.box_state.get_Tn_data(None, None, uppart='state') == 'disconnect':
5091         self.box_action.box_state.modify_Tn_data(0, 'connect', None, uppart='state')
5092         if self.box_action.box_state.Tn_data['enable'] == 1:
5093             self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
5094     elif self.box_action.box_state.get_Tn_data(None, None, uppart='state') == 'None':
5095-5097      the same as 5091-5093
```

- **S** `MultiColorMeterialBoxWrapper.box_connect_state_check/*`: `/none_connected` (`state =
  'disconnect'`, `SET_FILAMENT_SENSOR .. ENABLE=1`, on every pass while no box is connected),
  `/none_connected_disabled` (no script), `/connected_from_disconnect` and `/connected_from_None`
  (`connect`, `ENABLE=0`), `/connected_already` (nothing).
- **WALL** (indirect): the runout sensor armed and disarmed from the `heart_process` timer.
- **Confidence**: high.

### `box_start_get_connect(self, eventtime)` / `box_start_get_rfid_and_remain_len(self, eventtime)` - impl `0x882e0` / `0x40cb0`, lines 5005-5024 / 5099-5103

```
5005 def box_start_get_connect(self, eventtime):
(5006)   num = 0
5008     for i in range(8):
5009         ret = self.box_action.communication_get_box_state((i & 3) + 1)
(5010)       if ret is True:
5011             if self.box_action.check_connect((i & 3) + 1) is False:
5012                 self.box_state.modify_Tn_data((i & 3) + 1, 'connect', 'state')
5013                 self.box_action.communication_set_box_mode((i & 3) + 1, 'IDLE')
5018         if self.box_state.get_Tn_data((i & 3) + 1, 'state') == 'connect':
5019             num += 1
5020         if num > 0:
5021             self.box_state.Tn_data['state'] = 'connect'
5022             self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
(5023)       else:
5024             self.box_state.Tn_data['state'] = 'disconnect'

5099 def box_start_get_rfid_and_remain_len(self, eventtime):
(5100)   for i in range(1, 5):
5101         if self.box_state.get_Tn_data(i, 'state') == 'connect':
5102             self.box_action.communication_get_rfid(i, 15)
5103             self.box_action.communication_get_remain_len(i, 15)
```

- **Dead in `1.1.7.0`**: no function in `final_c` and no file of the stock klipper tree
  references either name outside the class setup. Both return `None`.
- **S** `MultiColorMeterialBoxWrapper.box_start_get_connect/none_answers` (eight queries,
  `'disconnect'`), `/box_1_answers` (box 1 marked and set `IDLE` on its first pass, the sensor
  script in all eight passes; `check_connect` scripted from the box state, as its D reads),
  `/already_connected`;
  `MultiColorMeterialBoxWrapper.box_start_get_rfid_and_remain_len/box_2`.
- **Confidence**: high.

### `box_end(self)` - pw `0x819b0`, impl `0x7fe0c`, lines 5105-5133

```
5105 def box_end(self):
5106     if self.box_action.box_state.Tn_data['enable'] == 0:
5107         self.box_action.move_to_safe_pos()
(5108)       return
5109     if self.box_action.box_save.last_cmd is not None:
5111         if self.box_action.is_use_ending_material:
5112             ret = self.box_action.is_use_ending_material_flush(err='print_end_err', last_tnn=self.box_action.box_save.last_cmd)
(5113-5114)      if ret is False: return False
5115         if self.box_action.get_filament_sensor_detect():
5116             self.box_action.go_to_extrude_pos()
5117             temp = self.box_action.get_material_target_temp(tnn=self.box_action.box_save.last_cmd, type=self.box_action.remain_material.type)
5118             self.box_action.quickly_wait_heating(temp)
5119             ret = self.box_action.move_to_cut()
(5120)           if ret is False:
5121                 self.box_state.clear_e_err()
5122                 self.box_action.box_save.recode_err('print_end_move_to_cut_err')
(5123)               return False
5124         self.box_action.go_to_extrude_pos()
5125         ret = self.box_action.box_retrude_material()
(5126)       if ret is False:
5127             self.box_action.box_save.recode_err('print_end_err', self.box_action.box_save.last_cmd)
(5128)           return False
5129         self.box_action.move_to_safe_pos()
5130         self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
5131         self.box_action.box_save.last_cmd = None
(5132)  else:
5133         self.box_action.move_to_safe_pos()
```

- **S** `MultiColorMeterialBoxWrapper.box_end/*`: `/disabled`, `/last_None` (park only),
  `/no_filament` (retrude, park, `last_cmd` to `last_cmd_tmp`), `/filament_cut` (heat to the
  rack material's temperature, `move_to_cut`), `/cut_failed` (`clear_e_err`,
  `print_end_move_to_cut_err`, `False`), `/retrude_failed` (`print_end_err`, `False`),
  `/ending_material`, `/ending_material_failed` (`False`), `/remain_unbound` (`AttributeError`
  at 5117).
- With ending material on, `is_use_ending_material_flush` moves `last_cmd` to `last_cmd_tmp`
  and clears it (G4 3904-3905), so 5117 passes `tnn=None` (harmless there: the reader takes
  `type`) and 5130 overwrites `last_cmd_tmp` with `None`: the ended slot is forgotten (S
  `/ending_material_end_to_end`, `_no_filament`, with the real flush and its callees recorded).
- Caller: board macro `END_PRINT` runs `BOX_END` (`gcode_macro.cfg:637`).
- **WALL**: `move_to_safe_pos`, `go_to_extrude_pos`, `move_to_cut`, the ending-material flush,
  the box retrude (G4).
- **Confidence**: high.

### `error_resume_process(self)` - pw `0x7fe04`, lines 5135-5176

```
5135 def error_resume_process(self):
5136     if self.box_action.box_state.Tn_data['enable'] == 0:
5137         logging.info('[error_resume_process] enable = 0')
5138         self.box_action.box_save.clear_resume_tnn()
(5139)       return
5140     if self.box_action.print_stats.state != 'paused':
5141         logging.info('[error_resume_process] state is not paused')
5142         self.box_action.box_save.clear_resume_tnn()
(5143)       return
5144     if self.box_action.box_save.resume_tnn is None:
5145         logging.info('[error_resume_process] resume_tnn is None')
(5146)       return
5147     if self.box_action.get_filament_sensor_detect() is True and self.box_action.box_save.error == 'filament_err':
5148         logging.info('[error_resume_process] filament_err and filament_sensor detect')
(5149)       return
5150     tnn = self.box_action.box_save.resume_tnn
5151     self.box_action.box_save.clear_resume_tnn()
5152     self.box_action.box_save.clear_err()
5153     if self.box_action.get_filament_sensor_detect() is True:
5154         logging.info('[error_resume_process] filament sensor is detected')
(5155)       return
5156     self.box_action.go_to_extrude_pos()
5157     ret = self.box_action.box_retrude_material()
5158-5173  retrude False -> recode_err('retrude_err', last_cmd, tnn); else box_extrude_material(tnn) False ->
             recode_err('box_extrude_err', None, tnn); else extruder_extrude(tnn) False -> 'extruder_extrude_err'
             (dead); else material_change_flush(None, tnn) False -> 'flush_err'; else (5173) return True
5174     self.printer.lookup_object('pause_resume').resume_err = True
5175     self.box_action.move_to_safe_pos()
5176     self.gcode.run_script_from_command('M400')
```

- **S** `MultiColorMeterialBoxWrapper.error_resume_process/*`: `/disabled`, `/not_paused`
  (slot dropped), `/no_resume_tnn`, `/filament_err_present` (slot and error kept),
  `/filament_present` (slot and error cleared, no recovery), `/success` (`material_change_flush(None,
  'T1B')`, `True`), `/retrude_failed`, `/extrude_failed`, `/flush_failed` (each re-records with
  the slot saved again, `pause_resume.resume_err = True`, `move_to_safe_pos`, `M400`).
- `resume_err = True` makes the next `RESUME_BASE` return without resuming
  (`pause_resume.py:195-199`); the caller is board macro `RESUME_EXTERNAL_PROCESS`
  (`gcode_macro.cfg:877-880`) inside `RESUME`.
- **Confidence**: high.

### The four wrappers - lines 5387-5390, 5461-5464

`cmd_box_end` (`BOX_END`), `cmd_error_resume_process` (`BOX_ERROR_RESUME_PROCESS`),
`cmd_Tnn_retry_process` (`BOX_TNN_RETRY_PROCESS`), `cmd_error_clear` (`BOX_ERROR_CLEAR`) each
call their method with no argument and drop its result (`gcmd` unused). S
`MultiColorMeterialBoxWrapper.cmd_box_end/plain`, `cmd_error_resume_process/plain`,
`cmd_Tnn_retry_process/plain`, `cmd_error_clear/plain`. `BOX_ERROR_CLEAR` and
`BOX_TNN_RETRY_PROCESS` appear as strings in `/usr/bin/master-server`.

### `test_error(self)` / `cmd_make_error(self, gcmd)` / `cmd_show_error(self, gcmd)` - pw `0x5ac60` / impl `0x577c0` / impl `0x5731c`, lines 5649-5662 / 5665-5693 / 5696-5698

```
5649 def test_error(self):
5650     if self.box_action.box_save.error:
(5651)       return
5653     if self.test == 'empty_print':
5655         if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
5656             self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
5657         if self.box_state.resume_flag:
5659             logging.warning('wait resume end')
(5660)           return False
5661         self.box_action.box_save.recode_err('empty_print', tnn=self.box_action.box_save.last_cmd)
5662         error(key_enwind_err, self.gcode, self.reactor, self.box_action.print_stats.state, self.box_action.box_save)

5665 def cmd_make_error(self, gcmd):
5666     error_list = ['empty_print', 'flush_err', 'extrude_timeout']
5667     error_index = gcmd.get_int('ERROR_INDEX', default=255)
5668     if error_index == 255 or error_index >= len(error_list):
5669         self.gcode.respond_info('param of "ERROR_INDEX" is error\n\t error_list: %s' % error_list)
5670         self.test = None
(5671)       return
(5672)   tnn = None
5673     for index, value in enumerate(error_list):
5674         if error_index == index:
5675             self.gcode.respond_info('make %s error' % value)
5676             if value == 'empty_print':
5677-5680          as test_error 5655-5662 (no resume_flag test)
5681                 self.test = value
(5682)               return
5683             elif value == 'flush_err':
5684                 if self.box_action.box_save.last_cmd is None:
5685                     self.gcode.respond_info('[error] need to extrude before this')
5686                 self.box_action.box_save.recode_err('flush_err', tnn, self.box_action.box_save.last_cmd)
(5687)               return
5688             elif value == 'extrude_timeout':
5689                 if self.box_action.test:
5690                     self.box_action.test = False
(5691)               else:
5692                     self.box_action.test = True
5693                 self.gcode.respond_info('extrude_timeout, test: %s' % self.box_action.test)

5696 def cmd_show_error(self, gcmd):
5697     self.gcode.respond_info('error: %s, error_tnn: %s' % (self.box_action.box_save.error, self.box_action.box_save.error_tnn))
```

- **D** the `(0, 0)` and `(0, 1, 0)` argument tuples were recovered by disassembly
  (`objdump -d --start-address=0xeec0 --stop-address=0xf000`). 5662/5680 build the module's
  `error` (not `self.error`) and drop it: the constructor's G-code runs (G1).
- **S** `MultiColorMeterialBoxWrapper.test_error/*`: `/error_set`, `/test_off` (nothing),
  `/empty_print` (`filament_useup` set to 1, `recode_err('empty_print', tnn='T1B')`, `key847`
  reported), `/resume_flag` (warning, `False`), `/move_z_set` (from the constructor: `G91`,
  `G0 Z-0.50 F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`). `MultiColorMeterialBoxWrapper.cmd_make_error/*`:
  `/missing` (help text, `test = None`), `/index_3`, `/negative` (silent), `/empty_print`
  (`test = 'empty_print'`, arming `test_error`), `/flush_err_no_slot` (notice, then
  `recode_err('flush_err', None, None)`), `/flush_err`, `/extrude_timeout_on`,
  `/extrude_timeout_off` (`box_action.test` toggled; nothing else reads it in the blob).
  `MultiColorMeterialBoxWrapper.cmd_show_error/plain`.
- **WALL**: 5662 the `key847` constructor's motion block from the `heart_process` timer,
  outside any G-code command, while `BOX_TEST_MAKE_ERROR ERROR_INDEX=0` left test mode on.
- **Confidence**: high.

## Webhooks, status and dry mode

The `cmd_*` here are extended commands (`gcode.py:476-502`); `get_int` without a default raises
`key251`, with one returns it unparsed, and an unparsable value returns `None`
(`klippy_stock_core.md` 1). An exception other than a `CommandError` leaving a handler is
answered with `key60` and a shutdown (`gcode.py:341-347`); in a webhook it becomes an error
reply and a shutdown (`webhooks.py:270-281`).

### `filament_conflict_check(self, web_request)` / `box_filament_state_get(self, web_request)` - impl `0xc665c` / `0xc45e4`, lines 4144-4152 / 4164-4177

```
4144 def filament_conflict_check(self, web_request):
4145     print_type = web_request.get('printing_method', 'cfs')
4146     conflict, extruder, five_way = self.box_action.filament_conflict_check(print_type)
4148     check_result = {'conflict': conflict, 'extruder': extruder, 'five_way': five_way}
4152     web_request.send(check_result)

4164 def box_filament_state_get(self, web_request):
4165     state = {}
4166     for addr in range(1, 5):
4167         if self.box_action.check_connect(addr):
4168             self.box_action.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
4169             self.box_action.communication_get_filament_sensor_state(addr, 'MATERIAL')
4170             connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='connections')
4171             material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
4172             TN = 'T%d' % addr
4173             state.update({TN: {'material': material_status, 'connections': connections_status}})
4177     web_request.send(state)
```

- **D** 4146 a three-name unpack; 4166 a C loop; 4173 `FUN_0003a644`, a
  `__Pyx_CallUnboundCMethod1` clone (`.update`, settled by S).
- **Callees**: `BoxAction.filament_conflict_check(print_type)` (D `@0xe814c` py 3831-3847)
  returns `(conflict, extruder, five_way)`, three bools: `cfs` gives `conflict = five_way is
  False and extruder`, `rack` gives `conflict = five_way`, anything else `False`;
  `five_way` queries every connected box's connection sensor (RS485). `check_connect` is `True`
  iff the box's `Tn_data` state is `'connect'` (D `@0x4012c` py 2206).
- **S** `MultiColorMeterialBoxWrapper.filament_conflict_check/default_cfs` (`get('printing_method',
  'cfs')`, reply `{'conflict': True, 'extruder': True, 'five_way': False}`), `/rack`;
  `MultiColorMeterialBoxWrapper.box_filament_state_get/none_connected` (`{}`), `/boxes_1_and_3`
  (both sensors queried per connected box, reply `{'T1': {'material': 3, 'connections': 1},
  'T3': {'material': 12, 'connections': 4}}`).
- **Request fields**: only `printing_method` (any type, default `'cfs'`).
- **Confidence**: high.

### `stats(self, eventtime)` - pw `0xc64a4`, impl `0xc54f0`, lines 4154-(4162)

```
4154 def stats(self, eventtime):
4155     last_cmd = self.box_action.box_save.last_cmd
4156     if last_cmd:
4157         last_Tnn_content = self.box_state.get_Tnn_content(last_cmd)
4158         if self.box_state.get_Tn_data(last_Tnn_content['addr'], 'state') == 'connect' and not self.box_action.Tn_action_flag:
4159             self.box_action.communication_measuring_wheel(last_Tnn_content['addr'], 'GET')
4160             measuring_wheel = self.box_state.get_Tn_data(last_Tnn_content['addr'], 'measuring_wheel')
4161             return (False, f'box: addr={last_Tnn_content["addr"]} measuring_wheel={measuring_wheel}')
(4162)  return (True, '')
```

- **Caller**: stock `extras/statistics_ext.py:60-71` (every 3 s): box's `(True, '')` makes the
  `Stats` line log on every pass; its own message appears only when another object returns
  `True`.
- **S** `MultiColorMeterialBoxWrapper.stats/*`: `/last_None`, `/not_connected`,
  `/connected_flag_set` (each `(True, '')`), `/connected` (`communication_measuring_wheel(1,
  'GET')`, `(False, 'box: addr=1 measuring_wheel=None')`), `/unknown_last` (`KeyError`).
- **Frames**: a `MEASURING_WHEEL` GET every 3 s while the last slot's box is connected and no
  `T<n>` command runs.
- **Confidence**: high.

### `get_status(self, eventime)` / `diff_cfs_and_cfs_pro_status(self, status)` - impl `0xc07c4` / `0xc0c8c`, lines 4243-(4246) / 4231-(4241)

```
4243 def get_status(self, eventime):
4244     res = copy.deepcopy(self.box_state.Tn_data)
4245     res = self.diff_cfs_and_cfs_pro_status(res)
(4246)   return res

4231 def diff_cfs_and_cfs_pro_status(self, status):
(4232)   try:
(4233)       for tnn in ('T1', 'T2', 'T3', 'T4'):
4234             communication_addr = int(tnn[1])
4235             box_type = self.box_action.box_state.get_Tn_data(communication_addr, 'type', log=False)
4236             if box_type != 'CFS-Pro':
4237                 status[tnn].pop('ac', None)
4238                 status[tnn].pop('material_bin_status', None)
4239     except Exception as e:
4240         logging.info(f'diff_cfs_and_cfs_pro_status error: {e}')
(4241)  return status
```

- **S** `MultiColorMeterialBoxWrapper.get_status/plain` (a deep copy of `Tn_data` without
  `ac`/`material_bin_status` in every box), `/box_2_cfs_pro` (kept for `T2` only);
  `MultiColorMeterialBoxWrapper.diff_cfs_and_cfs_pro_status/status_not_dicts` (`T1` stripped,
  `None.pop` caught and logged, `T3` left as it was: the `try` covers the whole loop).
- **Confidence**: high.

### `cmd_BOX_SET_CURRENT_BOX_IDLE_MODE(self, gcmd)` - pw `0x63cf4`, impl `0x636fc`, lines 5525-5528

```
5525 def cmd_BOX_SET_CURRENT_BOX_IDLE_MODE(self, gcmd):
5526     if self.box_action.box_save.last_cmd is not None:
5527         Tnn_connent = self.box_state.get_Tnn_content(self.box_action.box_save.last_cmd)
5528         self.box_action.communication_set_box_mode(Tnn_connent['addr'], 'IDLE')
```

- **S** `MultiColorMeterialBoxWrapper.cmd_BOX_SET_CURRENT_BOX_IDLE_MODE/last_None` (nothing),
  `/last_set` (`communication_set_box_mode(2, 'IDLE')`), `/unknown_last` (`KeyError`).
- **WALL**: 5528, a `SET_BOX_MODE` IDLE frame to the last slot's box.
- **Confidence**: high.

### `cmd_enable_heart_process(self, gcmd)` / `cmd_disable_heart_process(self, gcmd)` - impl `0x5af8c` / `0x5b3b4`, lines 5641-5643 / 5637-5639

```
5641 def cmd_enable_heart_process(self, gcmd):
5642     tnn = gcmd.get('TNN')
5643     self.box_action.enable_heart_process(tnn)      # disable_heart_process at 5639
```

- **S** `MultiColorMeterialBoxWrapper.cmd_enable_heart_process/tnn`
  (`enable_heart_process('T2A')`), `/missing` (`key251`); the same two for
  `cmd_disable_heart_process`. The callee (G3) sets `heart_process_enable[int(tnn[1]) - 1]`.
- **Confidence**: high.

### `cmd_BOX_SET_DRY_MODE(self, gcmd)` - pw `0x4d3b8`, impl `0x48c60`, lines 5862-(5928)

```
5862 def cmd_BOX_SET_DRY_MODE(self, gcmd):
5868     addr = gcmd.get_int('ADDR')
5869     dry_mode = gcmd.get_int('MODE', 0)
5870     num = gcmd.get_int('NUM', 1)
5879     if num != 1 and num != 2:
5880         logging.warning(f'invalid bin num: {num}, addr: {addr}')
(5881)       return
5884     self.box_action.communication_get_filament_sensor_state(addr, 'MATERIAL')
5885     material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
5887     if dry_mode == 1:
5888         for i in range((num - 1) * 2, num * 2):
5889             if (1 << i) & material_status:
5890                 logging.warning(f'box {addr} bin {num} has material not retracted, cannot start dry mode')
(5891)               return
5893     if self.box_action.dry_status and (self.box_action.dry_status.fault_left or self.box_action.dry_status.fault_right):
5894         logging.warning(f'box {addr} has dry fault, cannot start dry mode')
(5895)       return
5897     tn_data_position = f'T{addr - BoxProtol.START_ADDR + 1}'
5898     temperature = gcmd.get_int('TARGET_TEMP', 38)
5899     dry_time = gcmd.get_int('TOTAL_TIME')
5900     material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][num - 1]
5902     if dry_mode == 1:
5903         material_bin['total_time'] = dry_time
5904         material_bin['left_time'] = dry_time
5905         material_bin['progress'] = 0
5906         material_bin['reason'] = 0
5908     self.box_action.box_state.Tn_data[tn_data_position]['material_bin_status'][num - 1] = material_bin
5909     if dry_mode != 3:
5910         self.box_action.communication_set_dry_mode(addr, bytes([0]), num.to_bytes(1, 'big'), temperature, 0, dry_time)
5911     self.box_action.communication_set_dry_mode(addr, dry_mode.to_bytes(1, 'big'), num.to_bytes(1, 'big'), temperature, 0, dry_time)
5912     box_index = addr - BoxProtol.START_ADDR
5913     self.box_action.dry_running_info[box_index].is_running = True
5914     self.box_action.dry_running_info[box_index].running_mode[num - 1] = 1
5916     if dry_mode == 0:
5918         material_bin['reason'] = 1
5919         if not self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big')):
(5920)           return
5921         if not self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big')):
(5922)           return
5924     elif dry_mode == 1:
5925-5928      the same two read-backs
```

- **D** the defaults `0`, `1`, `38` are unlabelled constants that `_module.c`'s body resolves
  (`int_0`, `int_1`, `int_38`); `bytes([0])` is `CallOneArg(&PyBytes_Type, [0])`. The source form
  of the paired read-backs is placed from the no-code lines; S fixes the behaviour.
- **Callees**: `communication_get_dry_mode` returns `send_data`'s value (`True`/`False` for
  `GET_DRY_MODE`); `communication_set_dry_mode` builds `num + mode + temp + 0 + uint16(time)`
  with the `SET_BOX_MODE` timeout key (both G3, D `@0x15456c`, `@0x154bfc`).
- **S** `MultiColorMeterialBoxWrapper.cmd_BOX_SET_DRY_MODE/*`, G3 calls as recorders:
  `/num_invalid` (warning, nothing sent), `/mode1` (`set_dry_mode(1, b'\x00', b'\x01', 50, 0,
  60)` then `(1, b'\x01', ..)`, two `GET_DRY_MODE` reads, bin 1 `total_time`/`left_time` 60,
  box 1 `is_running` and `running_mode [1, 0]`), `/mode1_material_present` (bit 1 set:
  warning after the query), `/mode1_bin2_other_bits` (bits 0-1 do not block bin 2),
  `/mode1_bin2_material_present` (bit 2 does), `/mode0` (two identical mode-0 frames, two reads,
  `reason = 1`), `/mode0_first_read_false` (one read), `/mode3_defaults` (one frame
  `(1, b'\x03', b'\x01', 38, 0, 10)`: defaults `38`, `NUM 1`; no read), `/mode2` (two frames, no
  read), `/fault_left`, `/fault_right` (warning, nothing sent, `MODE 0` included), `/no_fault`,
  `/addr_missing` (`key251`), `/total_time_missing` (`key251` after the query), `/addr_5`
  (`KeyError: 'T5'` after the query).
- **Not motion**: the frames drive the dryer heater (needs live, not in the motion table).
- **Confidence**: high.

### `cmd_BOX_GET_DRY_MODE(self, gcmd)` - pw `0x48aa0`, impl `0x485c8`, lines 5930-5933

```
5930 def cmd_BOX_GET_DRY_MODE(self, gcmd):
5931     addr = gcmd.get_int('ADDR')
5932     num = gcmd.get_int('NUM', 1)
5933     self.box_action.communication_get_dry_mode(addr, num.to_bytes(1, 'big'))
```

- **S** `MultiColorMeterialBoxWrapper.cmd_BOX_GET_DRY_MODE/defaults` (`(1, b'\x01')`), `/num_2`,
  `/addr_missing` (`key251`). The reply is not looked at.
- **Confidence**: high.

### `cmd_BOX_SET_AUTO_DRY_MODE(self, gcmd)` - pw `0x48408`, impl `0x46938`, lines 5935-5975

Registered as `BOX_AUTO_SET_DRY_MODE`.

```
5935 def cmd_BOX_SET_AUTO_DRY_MODE(self, gcmd):
5936     addr = gcmd.get_int('ADDR')
5937     is_auto = gcmd.get_int('ENABLE', 0)
5938     dry_and_humidity = gcmd.get_int('TARGET_DRY_AND_HUMIDITY', default=35)
5939     target_temp = gcmd.get_int('TARGET_TEMP', default=None)
5940     keep_dry_time = gcmd.get_int('TOTAL_TIME', default=30)
5941     keep_dry_bin_choice = gcmd.get_int('KEEP_DRY_BIN_CHOICE', default=1)
5942     if BoxProtol.START_ADDR <= addr < BoxProtol.START_ADDR + 4:
5943         box_index = addr - BoxProtol.START_ADDR
(5944)   else:
5945         box_index = addr - 1
5946     dry_run_info = self.box_action.dry_running_info[box_index]
5948     if keep_dry_bin_choice == 1:
5949         dry_run_info.dry_auto_left = is_auto
5950         if is_auto == 1:
5951             dry_run_info.dry_auto_right = 0
5952     elif keep_dry_bin_choice == 2:
5953         dry_run_info.dry_auto_right = is_auto
5954         if is_auto == 1:
5955             dry_run_info.dry_auto_left = 0
(5956)   else:
5957         dry_run_info.dry_auto_left = is_auto
5958         dry_run_info.dry_auto_right = is_auto
5961     dry_run_info.keep_temp = target_temp
5962     dry_run_info.keep_dry_and_humidity = dry_and_humidity
5963     dry_run_info.keep_dry_time = keep_dry_time
5965     tn_data_position = f'T{addr - BoxProtol.START_ADDR + 1}'
5966     left_material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][0]
5967     right_material_bin = self.box_state.Tn_data[tn_data_position]['material_bin_status'][1]
5969     left_material_bin['auto_dry_enable'] = dry_run_info.dry_auto_left
5970     right_material_bin['auto_dry_enable'] = dry_run_info.dry_auto_right
5972     self.box_state.Tn_data[tn_data_position]['material_bin_status'][0] = left_material_bin
5973     self.box_state.Tn_data[tn_data_position]['material_bin_status'][1] = right_material_bin
5975     self.dump_dry_state()
```

- **S** `MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_DRY_MODE/*`: `/choice1_enable`,
  `/choice1_disable` (right bin untouched), `/choice2_values` (the `keep_*` values stored),
  `/choice3` (both), each ending in a `box_heater.json` write (G2 `dump_dry_state`); `/addr_0`
  (box 4's `DryRunInfo` changed, then `KeyError: 'T0'`, no dump), `/addr_5` (`IndexError`,
  nothing changed), `/addr_text` (`TypeError` at 5942).
- No RS485 frame: the box sees these settings only through G3's `communication_auto_dry`.
- **Confidence**: high.

### `cmd_BOX_SET_AUTO_HUMIDITY_MODE(self, gcmd)` - pw `0x458dc`, impl `0x442f8`, lines 5991-6022

```
5991 def cmd_BOX_SET_AUTO_HUMIDITY_MODE(self, gcmd):
5992     addr = gcmd.get_int('ADDR')
5993     is_auto = gcmd.get_int('ENABLE', 0)
5995-5999  box_index and dry_run_info as in cmd_BOX_SET_AUTO_DRY_MODE
6001     keep_dry_bin_choice = gcmd.get_int('KEEP_DRY_BIN_CHOICE', default=2)
6002     if keep_dry_bin_choice == 1:
6003         dry_run_info.humidity_auto_left = is_auto
6004         dry_run_info.dry_auto_right = 0
6005     elif keep_dry_bin_choice == 2:
6006         dry_run_info.humidity_auto_left = 0
6007         dry_run_info.humidity_auto_right = is_auto
(6008)   else:
6009         dry_run_info.humidity_auto_left = is_auto
6010         dry_run_info.humidity_auto_right = is_auto
6012-6014  tn_data_position, left/right bins as above
6015     if keep_dry_bin_choice & 1:
6016         left_material_bin['auto_humidity_enable'] = is_auto
6017     if keep_dry_bin_choice & 2:
6018         right_material_bin['auto_humidity_enable'] = is_auto
6020-6021  bins stored back
6022     self.dump_dry_state()
```

- **S** `MultiColorMeterialBoxWrapper.cmd_BOX_SET_AUTO_HUMIDITY_MODE/*`: `/choice1`
  (`humidity_auto_left = 1` **and `dry_auto_right` `1 -> 0`**), `/choice2_default`, `/choice3`,
  `/choice0` (both flags set, no bin touched), `/choice_text` (`None & 1` `TypeError` after the
  flags changed, no dump).
- **Confidence**: high.

### `cmd_BOX_PAUSE_DRY(self, gcmd)` / `cmd_CONTINUE_PAUSE_DRY(self, gcmd)` - impl `0x461e8` / `0x45a9c`, lines 5977-5980 / 5984-5989

```
5977 def cmd_BOX_PAUSE_DRY(self, gcmd):
5978     addr = gcmd.get_int('ADDR')
5979     num = gcmd.get_int('NUM', 1)
5980     logging.warning(f'BOX_PAUSE_DRY command received for addr: {addr}, num: {num}')
```

`cmd_CONTINUE_PAUSE_DRY` (registered `BOX_CONTINUE_DRY`) is the same with
`'CONTINUE_PAUSE_DRY command received for addr: ..'` at 5989.

- **S** `MultiColorMeterialBoxWrapper.cmd_BOX_PAUSE_DRY/plain`, `/addr_missing` (`key251`), and
  the same for `cmd_CONTINUE_PAUSE_DRY`: a warning only. Neither calls
  `communication_pause_dry`/`communication_continue_dry`.
- **Confidence**: high.

## G-code handlers, half 1

All are registered without `when_not_ready` (run only after ready) and as extended commands
(`gcode.py:486-502`); getter behaviour as in the previous section. The impl of most takes
`self` only (`gcmd` unread). S names below are `MultiColorMeterialBoxWrapper.<method>/<case>`.

### Forwarders - lines 4268-4269, 5187-5188, 5251-5265, 5271-5291, 5326-5360, 5385-5386, 5522-5523, 5645-5646, 5857-5860

```
4268 def cmd_hall_test(self, gcmd):                   self.box_action.cut_hall_test()                      # BOX_CUT_HALL_TEST (switch_pin only)
5187 def cmd_cut_state(self, gcmd):                   self.box_action.cut.state()                          # BOX_CUT_STATE
5251 def cmd_get_version_sn(self, gcmd):              self.box_action.communication_get_version_sn(gcmd.get_int('ADDR', minval=1, maxval=4))
5254 def cmd_get_hardware_status(self, gcmd):         self.box_action.communication_get_hardware_status(gcmd.get_int('ADDR', minval=1, maxval=4))
5257 def cmd_retrude_process(self, gcmd):             addr = gcmd.get_int('ADDR', minval=1, maxval=4)
                                                      self.box_action.communication_retrude_process(addr, <raw NUM>, <raw TRIGGER>)
5262 def cmd_ctrl_connection_motor_action(self, gcmd): self.box_action.communication_ctrl_connection_motor_action(addr, <raw ACTION>)
5271 def cmd_set_box_mode(self, gcmd):                self.box_action.communication_set_box_mode(addr, <raw MODE>, <raw NUM or '0'>)
5285 def cmd_get_remain_len(self, gcmd):              self.box_action.communication_get_remain_len(addr, gcmd.get_int('NUM', minval=0, maxval=15))
5289 def cmd_get_box_state(self, gcmd):               self.box_action.communication_get_box_state(addr)
5352 def cmd_move_to_safe_pos(self, gcmd):            self.box_action.move_to_safe_pos()
5359 def cmd_blow(self, gcmd):                        self.box_action.blow()
5385 def cmd_restore_fan(self, gcmd):                 self.box_action.box_save.restore_fan()
5522 def cmd_update_same_material_list(self, gcmd):   self.box_state.update_same_material_list()
5645 def cmd_get_gcode_used_tnn(self, gcmd):          self.box_action.get_gcode_used_tnn()
5857 def cmd_CR_BOX_END_OPT_EXTRA(self, gcmd):        self.box_action.z_restore(); self.box_action.move_to_safe_pos()
                                                      self.gcode.run_script_from_command('M400')
```

`<raw X>` is `gcmd.get_command_parameters().get('X')`: the string as typed, or `None`; `addr` is
`gcmd.get_int('ADDR', minval=1, maxval=4)` in each (absent: `key251`; out of range: `None`).

- **S** `cmd_hall_test/plain`, `cmd_cut_state/plain` (G2's `'[box] cut sensor not detected'`),
  `cmd_get_version_sn/plain`, `/addr_out_of_range` (`None` passed on), `cmd_get_hardware_status/plain`,
  `cmd_retrude_process/plain` (`(1, 'A', 'MATERIAL')`), `/raw_absent` (`(1, None, None)`),
  `cmd_ctrl_connection_motor_action/plain`, `cmd_set_box_mode/num_absent` (`'0'`), `/num_given`,
  `cmd_get_remain_len/plain`, `/num_missing` (`key251`), `cmd_get_box_state/plain`,
  `cmd_move_to_safe_pos/plain`, `cmd_blow/plain`, `cmd_restore_fan/plain`,
  `cmd_update_same_material_list/plain`, `cmd_get_gcode_used_tnn/plain`,
  `cmd_CR_BOX_END_OPT_EXTRA/plain`.
- **Confidence**: high.

### `cmd_measuring_wheel(self, gcmd)` - impl `0x71740`, lines 5326-5336

```
5326 def cmd_measuring_wheel(self, gcmd):
5327     addr = gcmd.get_int('ADDR', minval=1, maxval=4)
5328     action = gcmd.get_command_parameters().get('ACTION')
5329     if action == 'CLEAN':
(5330)       pass
5331     elif action == 'GET':
(5332)       pass
(5333)   else:
5334         logging.warning("param is error, ACTION only with 'GET' and 'CLEAN'")
(5335)       return
5336     self.box_action.communication_measuring_wheel(addr, action)
```

- **S** `cmd_measuring_wheel/clean`, `/get` (forwarded), `/lower_case`, `/action_absent` (warning).
- **Confidence**: high.

### `cmd_set_temp` / `cmd_set_enable_auto_refill` / `cmd_box_enable_CFS_print` - impl `0xc0144` / `0x35fe0` / `0x64e88`, lines 4248-4252 / 5456-5457 / 5493-5504

```
4248 def cmd_set_temp(self, gcmd):
4249     if self.box_action.box_save.error is not None:
4250         logging.warning('skip BOX_SET_TEMP due to error: %s' % self.box_action.box_save.error)
(4251)       return
4252     self.box_action.set_temp()

5456 def cmd_set_enable_auto_refill(self, gcmd):
5457     self.box_state.Tn_data['auto_refill'] = gcmd.get_int('ENABLE', 1)

5493 def cmd_box_enable_CFS_print(self, gcmd):
5494     enable = gcmd.get_int('ENABLE', minval=0, maxval=1)
5495     if enable == 0:
5496         self.box_state.modify_Tn_data(0, 0, 0, uppart='enable')
5497         self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1')
5498         logging.info('disable box print')
5499         self.box_state.update_tn_save_data('enable', enable=0, save=True)
(5500)   else:
5501         self.box_state.modify_Tn_data(0, 1, 0, uppart='enable')
5502         self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
5503         logging.info('enable box print')
5504         self.box_state.update_tn_save_data('enable', enable=1, save=True)
```

- **D** the `(0, 0, 0)` / `(0, 1, 0)` tuples recovered by disassembly (`0xf140`, `0xef84`).
- **S** `cmd_set_temp/plain`, `/error_set` (warning only); `cmd_set_enable_auto_refill/absent`
  (`1`), `/zero`, `/text` (`None` stored, which `get_status` then reports);
  `cmd_box_enable_CFS_print/disable` (`enable = 0`, `SET_FILAMENT_SENSOR .. ENABLE=1`,
  `tn_data.json` rewritten), `/enable`, `/out_of_range` (`ENABLE=5` warns to `None`, which is not
  `0`: the enable arm), `/missing` (`key251`).
- **Confidence**: high.

### `cmd_box_retrude_material` / `cmd_box_extrude_material` / `cmd_extruder_extrude` - impl `0xbe528` / `0xbd1d0` / `0xbc26c`, lines 4272-4281 / 4282-4296 / 4297-4310

```
4272 def cmd_box_retrude_material(self, gcmd):
4273     if self.box_action.box_save.error is None:
4274         ret = self.box_action.box_retrude_material()
4275         if ret:
4276             self.box_action.set_cool_temp()
(4277)           return
4278         self.box_action.set_cool_temp()
4279         self.box_action.box_save.recode_err('macro_retrude_err')
4280     cmd = gcmd.get_commandline()
4281     self.box_action.box_save.error_next_macro.append(cmd)

4282 def cmd_box_extrude_material(self, gcmd):
4283     if self.box_action.box_save.error is None:
4284         logging.info('gcmd: %s' % gcmd.get_command_parameters())
4285         tnn = gcmd.get_command_parameters().get('TNN')
4286         logging.info('tnn: %s' % tnn)
4287         if tnn is not None and tnn not in self.box_action.box_state.Tnn_map:
4288             logging.warning('TNN[%s] not in Tnn gcode' % tnn)
(4289)           return
4290         ret = self.box_action.box_extrude_material(tnn)
4291         if ret:
(4292)           return
4293         self.box_action.set_cool_temp()
4294         self.box_action.box_save.recode_err('macro_box_extrude_err', tnn=tnn)
4295     cmd = gcmd.get_commandline()
4296     self.box_action.box_save.error_next_macro.append(cmd)

4297 def cmd_extruder_extrude(self, gcmd):
         as cmd_box_extrude_material without the 4284 log, with extruder_extrude(tnn) and 'macro_extruder_extrude_err'
```

- **S** `cmd_box_retrude_material/plain` (`set_cool_temp`), `/failed` (`set_cool_temp`,
  `macro_retrude_err`, the command line queued), `/error_set` (only queued);
  `cmd_box_extrude_material/tnn_absent` (`box_extrude_material(None)`), `/tnn_known`,
  `/tnn_unknown` (`t2c`: warning, nothing queued), `/failed`, `/error_set`;
  `cmd_extruder_extrude/tnn_known`, `/tnn_unknown`, `/error_set`.
- `BOX_EXTRUDER_EXTRUDE` moves nothing: `extruder_extrude` only resets `filament_useup` (G4 D,
  recorder table), and its failure arm is dead.
- The queued lines are replayed by `macro_err_retry_process`.
- **Confidence**: high.

### `cmd_first_power_on_preload(self, gcmd)` - impl `0x82da4`, lines 5065-5078

```
5065 def cmd_first_power_on_preload(self, gcmd):
5066     action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
5067     addrs = gcmd.get_int('ADDRS', 0)
5068     for i in range(4):
5069         addr = i + 1
5070         if addrs & (1 << i):
5071             self.box_action.communication_get_filament_sensor_state(addr, 'MATERIAL')
5072             material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
5073             if material_status == 0:
(5074)               continue
5075             logging.info('get_connect_state: get_filament_sensor_state material_status:%s' % material_status)
5076             self.box_action.communication_set_pre_loading(addr, action_map['RUN'], num=material_status)
5077             self.box_action.communication_get_rfid(addr, num=material_status)
5078             self.box_action.communication_get_remain_len(addr, num=material_status)
```

- **S** `cmd_first_power_on_preload/addrs_absent` (nothing), `/boxes_1_and_3` (`ADDRS=5`: box 1
  with material `3` gets `set_pre_loading(1, 2, num=3)`, RFID and length reads; box 3 with `0`
  only the query), `/addrs_text` (`None & 1` `TypeError`). Run by `get_connect_state` through
  `run_script` on power-on.
- **Confidence**: high.

### `cmd_send_data(self, gcmd)` / `cmd_communication_test(self, gcmd)` - impl `0x7a698` / `0x41728`, lines 5190-5207 / 5209-5215

```
5190 def cmd_send_data(self, gcmd):
5191     logging.info('gcmd = %s' % gcmd)
5192     cmd = gcmd.get_int('CMD', 10, minval=0, maxval=32)
5193     data = gcmd.get_command_parameters().get('DATA')
5194     addr = gcmd.get_int('ADDR', None, minval=1, maxval=4)
5195     state = gcmd.get_int('STATE', None, minval=0, maxval=255)
5196     timeout = gcmd.get_int('TIMEOUT', 5, minval=1, maxval=120)
5197     data_encode = self.parse.parse_num_string_to_byte(data) if data is not None else ''
5198     if addr is None:
5199         logging.info('addr is None')
(5200)       addr = 0
5201     addr_encode = self.parse.parse_num_to_byte(addr)
5202     if state is None:
5203         self.gcode.respond_info('state is None')
(5204)       state = 0
5205     state_encode = self.parse.parse_num_to_byte(state)
5206     cmd_encode = self.parse.parse_num_to_byte(cmd)
5207     self.box_action.send_data(addr_encode, cmd_encode, timeout, state_encode, data_encode)

5209 def cmd_communication_test(self, gcmd):
5210-5214  count (default 10, 0..1000000), timeout (0.1, 0.0..1.0), interval (0.1, 0.01..1.0), ADDR (1..4), NUM (0..255)
5215     self.box_action.communication_test(count, timeout, interval, addr, num)
```

- **S** `cmd_send_data/defaults` (`send_data(b'\x01', b'\n', 5, b'\x00', '')`: the payload is
  the `str` `''`, not `b''`), `/all_given` (`send_data(b'\x02', b'\x04', 7, b'\x03',
  b'\x00\x01\x00\x02')`: one byte per digit), `/addr_out_of_range` (address 0),
  `/cmd_out_of_range` (`CMD=40` warns to `None`, `TypeError` in `parse_num_to_byte`);
  `cmd_communication_test/plain`, `/addr_missing` (`key251`).
- **WALL**: `BOX_SEND_DATA` sends any command 0..32 to any box, motor commands included.
- **Confidence**: high.

### `cmd_retrude_material_with_tnn(self, gcmd)` - impl `0x6aa4c`, lines 5391-5420

```
5391 def cmd_retrude_material_with_tnn(self, gcmd):
5392     self.box_action.go_to_extrude_pos()
5393     if self.box_action.get_filament_sensor_detect():
5394         self.box_action.Tn_Extrude(self.box_action.boxcfg.Tn_retrude, self.box_action.boxcfg.Tn_retrude_velocity, self.box_action.boxcfg.Tn_extrude_temp)
5396         self.gcode.run_script_from_command('G91')
5397         self.gcode.run_script_from_command('G0 E-15 F120')
5398         self.gcode.run_script_from_command('G90')
5399     tnn = gcmd.get_command_parameters().get('TNN')
5400     if tnn is not None and tnn not in self.box_action.box_state.Tnn_map:
5401         logging.warning('TNN[%s] not in Tnn gcode' % tnn)
(5402)       return
(5403)   if tnn is None:
5404         self.gcode.respond_info('[box] retrude, no tnn')
(5405)       for i in range(1, 5):
5406             if self.box_action.check_connect(i):
5407                 self.box_action.communication_set_box_mode(i, 'IDLE')
5408                 self.box_action.communication_retrude_process(i, '0', 'MATERIAL')
5409         self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
5410         self.box_action.box_save.last_cmd = None
(5411)       return
5413     Tnn_content = self.box_state.get_Tnn_content(tnn)
5415     self.box_action.communication_set_box_mode(Tnn_content['addr'], 'IDLE')
5417     self.box_action.communication_ctrl_connection_motor_action(Tnn_content['addr'], 'STOP')
5418     self.box_action.communication_retrude_process(Tnn_content['addr'], Tnn_content['num'], 'MATERIAL')
5419     self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
5420     self.box_action.box_save.last_cmd = None
```

- **S** `cmd_retrude_material_with_tnn/tnn_known` (box 2: `IDLE`, connection motor `STOP`,
  `retrude_process(2, 'B', 'MATERIAL')`, `last_cmd` moved), `/filament_detected`
  (`Tn_Extrude(-60, (360,), 220)`, `G91`, `G0 E-15 F120`, `G90` first), `/tnn_absent` (every
  connected box retruded with slot `'0'`), `/tnn_unknown` (warning after the move to the
  extrude position).
- **Confidence**: high.

### `cmd_box_start_print(self, gcmd)` - impl `0x670d0`, lines 5465-5473

```
5465 def cmd_box_start_print(self, gcmd):
5466     action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
(5467)   for addr in range(1, 5):
5468         if self.box_action.check_connect(addr):
5469             if self.box_action.box_save.preloading_en:
5470                 self.box_action.communication_set_pre_loading(addr, action_map['CLOSE'], force=True)
5471             self.box_action.communication_tighten_up_enable(addr, 'DISABLE')
5472     if self.box_state.need_update_power_loss_info == False:
5473         self.box_state.need_update_power_loss_info = True
```

- **S** `cmd_box_start_print/none_connected`, `/box_1_preloading` (`set_pre_loading(1, 0,
  force=True)`, `tighten_up_enable(1, 'DISABLE')`), `/power_loss_flag_cleared` (`False ->
  True`). Caller `gcode_macro.cfg:497`.
- **Confidence**: high.

### `cmd_CR_BOX_PRE_OPT` / `cmd_CR_BOX_CUT` / `cmd_CR_BOX_FLUSH` - impl `0x53288` / `0x52824` / `0x4df84`, lines 5752-5765 / 5766-5776 / 5840-5849

```
5752 def cmd_CR_BOX_PRE_OPT(self, gcmd):
5753     if self.box_action.box_state.Tn_data['enable'] == 0:
(5754)       return
5755     if self.box_state.Tn_data['state'] != 'connect':
(5756)       return
5757     self.box_action.Tn_action_flag = True
5758     if self.box_action.print_stats.state == 'printing':
5759         self.box_state.need_update_power_loss_info = False
5760     self.box_action.set_flushing_sign()
5761     if self.box_action.is_use_ending_material:
5762         ret = self.box_action.is_use_ending_material_flush(err='cr_break_ending_flush_err')
(5763-5764)      if ret is False: return False
5765     self.gcode.run_script_from_command('M400')

5766 def cmd_CR_BOX_CUT(self, gcmd):
5767     if self.box_action.box_save.last_cmd is not None or self.box_action.get_filament_sensor_detect():
5768         ret = self.box_action.break_move_to_cut()
(5769)       if ret is False:
5770             if self.box_state.extrude_err:
5771                 self.box_state.clear_e_err()
5772                 self.box_action.box_save.recode_err('cr_break_cut_err')
(5773)           else:
5774                 self.box_action.box_save.recode_err('cr_break_cut_err')
(5775)           return False
5776     self.gcode.run_script_from_command('M400')

5840 def cmd_CR_BOX_FLUSH(self, gcmd):
5841     vtnn = gcmd.get('TNN')
5842     tnn = self.box_state.Tnn_map[vtnn]
5843     last_tnn = self.box_action.box_save.last_cmd_tmp
5845     ret = self.material_change_flush(last_tnn, tnn)
(5846)   if ret is False:
5847         self.box_action.box_save.recode_err('cr_break_flush_err', tnn=tnn, vtnn=vtnn)
(5848)       return False
5849     self.gcode.run_script_from_command('M400')
```

- **Callee**: `break_move_to_cut` (G4, D `@0xdf30c`) is a recorder scripted `True`/`False`, its
  whole return set (S, recorder table).
- **S** `cmd_CR_BOX_PRE_OPT/disabled`, `/not_connected` (flag untouched), `/printing`
  (`Tn_action_flag` `False -> True`, `need_update_power_loss_info` `True -> False`, G2's
  `M400`, `SET_LIMITS`, `M400`, then `M400`), `/standby`, `/ending_material`,
  `/ending_material_failed` (`False`, no `M400`, flag left `True`), `/print_stats_unbound`
  (`AttributeError` after the flag was set); `cmd_CR_BOX_CUT/nothing_loaded` (`M400` only),
  `/filament_detected`, `/last_set` (cut without asking the sensor), `/cut_failed`,
  `/cut_failed_extrude_err` (`clear_e_err` first), each failure recording `cr_break_cut_err`;
  `cmd_CR_BOX_FLUSH/plain` (`material_change_flush('T1A', 'T1B')` with `last_cmd_tmp` as the
  last slot), `/failed` (`cr_break_flush_err` with `tnn` and `vtnn`), `/tnn_None`
  (`KeyError: 'None'`), `/tnn_empty` (`KeyError: ''`), `/tnn_missing` (`key251`).
- Board callers: `M8200` P, C, F (`box.cfg:156-201`). `CR_BOX_PRE_OPT` sets the flag and
  nothing in this handler clears it, not even its `False` return or an exception.
- **Confidence**: high.

## G-code handlers, half 2

### Forwarders - lines 4266-4271, 5278-5294, 5349-5358, 5377-5384, 5458-5459, 5519-5520

```
4266 def cmd_hall_zero(self, gcmd):            self.box_action.cut_hall_zero()                 # BOX_CUT_HALL_ZERO (switch_pin only)
4270 def cmd_box_mode_wait(self, gcmd):        self.box_action.get_box_mode_and_wait()         # BOX_MODE_WAIT
5246 def cmd_extrude2_process(self, gcmd):     self.box_action.communication_extrude2_process(addr, <raw NUM>, <raw TRIGGER>)
5278 def cmd_get_buffer_state(self, gcmd):     self.box_action.communication_get_buffer_state(addr)
5281 def cmd_get_rfid(self, gcmd):             self.box_action.communication_get_rfid(addr, gcmd.get_int('NUM', minval=0, maxval=15))
5292 def cmd_get_box_mode(self, gcmd):         self.box_action.communication_get_box_mode(addr)
5349 def cmd_nozzle_clean(self, gcmd):         circle = gcmd.get_int('CIRCLE', 1, minval=0, maxval=1)
                                               self.box_action.nozzle_clean(circle=(circle != 0))
5354 def cmd_Tn_Extrude(self, gcmd):           self.box_action.Tn_Extrude(boxcfg.Tn_extrude, boxcfg.Tn_extrude_velocity,
                                                                          boxcfg.Tn_extrude_temp, boxcfg.Tn_extrude_percent)    # 5358
5377 def cmd_go_to_extrude_pos(self, gcmd):    self.box_action.go_to_extrude_pos()
5379 def cmd_move_to_cut(self, gcmd):          if self.box_action.move_to_cut() is False: self.box_state.clear_e_err()
5383 def cmd_save_fan(self, gcmd):             self.box_action.box_save.save_fan()
5458 def cmd_check_material_refill(self, gcmd): self.box_action.check_material_refill()
5519 def cmd_power_loss_restore(self, gcmd):   self.box_action.power_loss_restore()           # run by gcode_move.py:636
```

- **S** `cmd_hall_zero/plain`, `cmd_box_mode_wait/plain`, `cmd_extrude2_process/plain`,
  `cmd_get_buffer_state/plain`, `cmd_get_rfid/plain`, `/num_missing` (`key251`),
  `cmd_get_box_mode/plain`, `cmd_nozzle_clean/absent` (`circle=True`), `/circle_0`
  (`False`), `/out_of_range` (warns to `None`, `None != 0`: `True`), `cmd_Tn_Extrude/plain`
  (**`Tn_Extrude(140, (360,), 220, (1,))`: `Tn_extrude_percent` lands in `max_temp`**,
  against `Tn_Extrude(self, extrude, velocity, temp, max_temp, percent, tnn)`),
  `cmd_go_to_extrude_pos/plain`, `cmd_move_to_cut/plain`, `/failed` (`clear_e_err` only; no
  record, no queue), `cmd_save_fan/plain`, `cmd_check_material_refill/plain`,
  `cmd_power_loss_restore/plain`.
- **Callers outside the blob**: the board's `[homing_override]` (`sensorless.cfg:138-212`) runs
  `BOX_GO_TO_EXTRUDE_POS` and `BOX_NOZZLE_CLEAN` in its Z block on a `G28` while Z is not homed
  (G4), so a plain `G28` re-enters these two handlers, under `G28`'s own
  command (the gcode mutex held) and with `Tn_action_flag` as found; neither reaches
  `send_data`. `cmd_CR_BOX_WASTE` also runs `BOX_GO_TO_EXTRUDE_POS`.
- **Confidence**: high.

### `cmd_cut_material(self, gcmd)` - impl `0xbf7f4`, lines 4255-4265

```
4255 def cmd_cut_material(self, gcmd):
4256     ret = self.box_action.cut_material()
4257     if ret:
(4258)       return
4259     self.box_action.set_cool_temp()
4260     self.box_action.box_save.recode_err('macro_cut_err')
4261     if self.box_state.extrude_err:
4262         self.box_state.clear_e_err()
(4263)   else:
4264         cmd = gcmd.get_commandline()
4265         self.box_action.box_save.error_next_macro.append(cmd)
```

- **S** `cmd_cut_material/plain`, `/failed` (`set_cool_temp`, `macro_cut_err`, queued),
  `/failed_extrude_err` (`clear_e_err`, not queued). No `box_save.error` precheck, unlike the
  other `macro_*` handlers.
- **Confidence**: high.

### `cmd_modify_Tnn_map` / `cmd_modify_Tn_data` / `cmd_modify_Tn_inner_data` - impl `0x7c168` / `0x79c84` / `0x7915c`, lines 5179-5185 / 5217-5222 / 5224-5229

```
5179 def cmd_modify_Tnn_map(self, gcmd):
5180     for Tnn in self.box_state.Tnn_map:
5181         tmp = gcmd.get_command_parameters().get(Tnn)
5182         if tmp is not None and tmp in self.box_state.Tnn_map:
5183             self.box_state.Tnn_map[Tnn] = tmp
5184     self.box_state.update_tn_save_data('tnn_map', tnn_map=self.box_state.Tnn_map, save=True)
5185     logging.info('Tnn_map: %s' % self.box_state.Tnn_map)

5217 def cmd_modify_Tn_data(self, gcmd):
5218     addr = gcmd.get_int('ADDR', minval=1, maxval=4)
5219-5221  num, part, data = <raw NUM>, <raw PART>, <raw DATA>
5222     self.box_state.modify_Tn_data(addr, data, part, num, cmd=True)

5224 def cmd_modify_Tn_inner_data(self, gcmd):
5225-5228  addr, num, part, data as above
5229     self.box_state.modify_Tn_inner_data(addr, data, part, num)
```

- **S** `cmd_modify_Tnn_map/remap` (`T1A=T2B` taken; `T1B=t2b` and `T1C=T9Z` ignored; the file
  rewritten), `/nothing` (file rewritten anyway); `cmd_modify_Tn_data/list_part` (stored and
  saved), `/list_part_none` (memory only), `/scalar_part` (`state` text), `/unknown_part`
  (G2 warning), `/addr_out_of_range` (`TypeError` in G2's range test);
  `cmd_modify_Tn_inner_data/filament_sensor` (G2's `subpart error, None is not in range`:
  `subpart` is never passed, so **this command can never store anything**).
- **Confidence**: high.

### `cmd_create_connect` / `cmd_extrude_process` / `cmd_get_filament_sensor_state` - impl `0x78c50` / `0x77c48` / `0x74e7c`, lines 5232-5236 / 5237-5245 / 5266-5270

```
5232 def cmd_create_connect(self, gcmd):
5233     if self.box_action.print_stats.state == 'printing':
(5234)       return
5235     addr = gcmd.get_int('ADDR', minval=1, maxval=4)
5236     self.box_action.communication_create_connect(addr)

5237 def cmd_extrude_process(self, gcmd):
5238     addr = gcmd.get_int('ADDR', minval=1, maxval=4)
5239     num = gcmd.get_command_parameters().get('NUM')
5240     if self.box_action.boxcfg.version == 0:
5241         trigger = gcmd.get_command_parameters().get('TRIGGER')
5242         self.box_action.communication_extrude_process(addr, num, trigger)
5243     elif self.box_action.boxcfg.version == 1:
5244         stage = gcmd.get_int('STAGE', default=2, minval=1, maxval=4)
5245         self.box_action.communication_extrude_process(addr, num, stage)

5266 def cmd_get_filament_sensor_state(self, gcmd):
5267     addr = gcmd.get_int('ADDR', minval=1, maxval=4)
5268     pos = gcmd.get_command_parameters().get('POSITION')
5269     self.box_action.communication_get_filament_sensor_state(addr, pos)
5270     self.gcode.respond_info('[box] filament sensor state: %x' % self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart=pos.lower()))
```

- **S** `cmd_create_connect/standby`, `/printing` (nothing, `ADDR` not read);
  `cmd_extrude_process/version_0` (`(1, 'A', 'MATERIAL')`), `/version_1_stage` (**`(1, 'A', 3)`:
  `STAGE` lands in `trigger`** of `communication_extrude_process(self, addr, num, trigger='',
  stage=2, ..)`); `cmd_get_filament_sensor_state/material` (`'[box] filament sensor state: a'`),
  `/connections` (lower case accepted by the reader), `/position_absent` (`AttributeError` after
  the request), `/position_unknown` (`%x` of `None`: `TypeError` after the request).
- `version` is compiled `0`; the board sets `1` (`box.cfg:42`), which selects the `STAGE` arm.
- **Confidence**: high.

### `cmd_set_pre_loading` / `cmd_tighten_up_enable` - impl `0x7204c` / `0x70e1c`, lines 5295-5325 / 5337-5347

```
5295 def cmd_set_pre_loading(self, gcmd):
5296     addr = gcmd.get_int('ADDR', default=0, minval=1, maxval=4)
5297     action = gcmd.get_command_parameters().get('ACTION')
5298     num = gcmd.get_int('NUM', default=0, minval=0, maxval=15)
5299     power_on = gcmd.get_command_parameters().get('POWER_ON')
5300     if power_on == 'ENABLE':
5301         self.box_action.box_save.preloading_poweron = True
5302     elif power_on == 'DISABLE':
5303         self.box_action.box_save.preloading_poweron = False
(5304)   else:
5305         logging.warning("[warning] the param of 'POWER_ON' is error, only 'ENABLE' and 'DISABLE'")
5306     if action == 'CLOSE':
5307         self.box_action.box_save.preloading_en = False
(5308)       act = 0
5309     elif action == 'OPEN':
5310         self.box_action.box_save.preloading_en = True
(5311)       act = 1
5312     elif action == 'RUN':
(5313)       act = 2
5314     elif action == 'TIGHT':
(5315)       act = 3
(5316)   else:
5318         logging.warning("[warning] param error, ACTION only with 'OPEN' and 'CLOSE', 'RUN', 'TIGHT'")
(5319)       return
5320     if action == 'CLOSE' or action == 'OPEN':
(5321)       for i in range(1, 5):
5322             if self.box_action.check_connect(i):
5323                 self.box_action.communication_set_pre_loading(i, act, num)
(5324)   else:
5325         self.box_action.communication_set_pre_loading(addr, act, num)

5337 def cmd_tighten_up_enable(self, gcmd):
5338     addr = gcmd.get_int('ADDR', minval=1, maxval=4)
5339     enable = gcmd.get_command_parameters().get('ENABLE')
5340-5346  only 'DISABLE' or 'ENABLE' go on; anything else: warning "param is error, ENABLE only with 'DISABLE' and 'ENABLE'", return
5347     self.box_action.communication_tighten_up_enable(addr, enable)
```

- **S** `cmd_set_pre_loading/open_power_on` (both flags `True`, `set_pre_loading(1, 1, 0)` to
  the connected box only), `/close_power_off`, `/run` (`POWER_ON` warning, `set_pre_loading(2,
  2, 3)`), `/tight_addr_absent` (to address `0`: a default is not range-checked),
  `/action_lower_case` (the `POWER_ON` flag still set, then the `ACTION` warning);
  `cmd_tighten_up_enable/enable`, `/disable`, `/lower_case`, `/absent` (warning).
- **Confidence**: high.

### `cmd_show_Tnn_data(self, gcmd)` - impl `0x68584`, lines 5439-5455

```
5439 def cmd_show_Tnn_data(self, gcmd):
5441     color_map = {'F4E076': '浅黄', ..24 entries.., 'FFA800': '中黄'}
5447     data = copy.deepcopy(self.box_state.Tn_data)
5448     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
5449     for addr in range(1, 5):
5450         for num in num_map:
5451             tn = 'T' + str(addr)
5452             cv = data[tn]['color_value'][num_map[num]]
5453             if cv != 'None' and cv[1:7] in color_map:
5454                 data[tn]['color_value'][num_map[num]] = color_map[cv[1:7]]
5455     self.gcode.respond_info('Tn_data: %s' % data)
```

- **S** `cmd_show_Tnn_data/named_colours` (`'0FF1E1E'` and `'#9CFF4F'` named `大红`, `草绿` in the
  copy; `'FF1E1E0'` kept: the same index-1 reading as the flush chain), `/colour_not_str`
  (`TypeError` on the slice). Registered as `BOX_SHOW_TNN_INNER_DATA`.
- **Confidence**: high.

### `cmd_box_end_print` / `cmd_extrusion_all_materials` - impl `0x65afc` / `0x644ec`, lines 5474-5491 / 5507-5517

```
5474 def cmd_box_end_print(self, gcmd):
5476     action_map = {'CLOSE': 0, 'OPEN': 1, 'RUN': 2, 'TIGHT': 3}
(5477)   for addr in range(1, 5):
5478         if self.box_action.check_connect(addr):
5479             if self.box_action.box_save.preloading_en:
5480                 self.box_action.communication_set_pre_loading(addr, action_map['OPEN'], force=True)
5481             self.box_action.communication_tighten_up_enable(addr, 'ENABLE')
5483     for Tnn in self.box_state.Tnn_map:
5484         self.box_state.Tnn_map[Tnn] = Tnn
5485     self.box_action.box_save.clear_resume_tnn()
5486     if self.box_state.need_update_power_loss_info == False:
5487         self.box_state.need_update_power_loss_info = True
5488     self.box_action.power_loss_clean()
5489     self.box_state.modify_Tn_data(0, 1, 0, uppart='enable')
5490     self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
5491     logging.info('Tnn_map: %s' % self.box_state.Tnn_map)

5507 def cmd_extrusion_all_materials(self, gcmd):
5508     ret = self.box_action.extrusion_all_materials()
(5509)   if ret is False:
5510         self.box_action.box_save.clear_err()
5511         self.box_state.clear_e_err()
5512         self.box_action.box_save.recode_err('macro_extrusion_all_materials_err')
(5513)       return
5515     self.box_action.box_save.last_cmd_tmp = self.box_action.box_save.last_cmd
5516     self.box_action.box_save.last_cmd = None
5517     self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
```

- **S** `cmd_box_end_print/box_1_preloading` (`set_pre_loading(1, 1, force=True)`,
  `tighten_up_enable(1, 'ENABLE')`, `T1A` mapped back, resume slot dropped, power-loss flag set,
  `power_loss_clean()`, `enable = 1`, sensor script), `/none_connected`;
  `cmd_extrusion_all_materials/plain` (`last_cmd` moved, sensor off), `/failed` (the standing
  `cut_err` cleared and replaced by `macro_extrusion_all_materials_err`). The `Tnn_map` reset is
  memory only. `cmd_extrusion_all_materials` is also called with `gcmd = None` by its retry.
- **Confidence**: high.

### `cmd_CR_BOX_PRE_OPT_EXTRA(self, gcmd)` - impl `0x53d14`, lines 5747-5751

```
5747 def cmd_CR_BOX_PRE_OPT_EXTRA(self, gcmd):
5748     self.box_action.z_down()
5749     self.gcode.run_script_from_command('G90')
5750     self.gcode.run_script_from_command('G0 Y%.2f' % self.boxcfg.pre_cut_pos_y)
5751     self.gcode.run_script_from_command('M400')
```

- **D** 5750 reads `boxcfg` on the wrapper; the only `boxcfg` store in the blob is on
  `BoxAction` (`BoxAction.__init__`), and the wrapper's attributes (`init.txt`) have none.
- **S** `cmd_CR_BOX_PRE_OPT_EXTRA/plain`: `z_down()`, `G90`, then `AttributeError:
  'MultiColorMeterialBoxWrapper' object has no attribute 'boxcfg'`. As G-code that is `key60`
  and a klippy shutdown (`gcode.py:341-347`), with `move_z` just set by `z_down` (G2: `0.5`).
- **Confidence**: high.

### `cmd_CR_BOX_RETRUDE` / `cmd_CR_BOX_EXTRUDE` - impl `0x51a0c` / `0x50d04`, lines 5777-5790 / 5791-5806

```
5777 def cmd_CR_BOX_RETRUDE(self, gcmd):
5778     length = gcmd.get_float('LENGTH', default=0)
5779     if length:
5780         if self.box_action.box_save.last_cmd:
5781             self.box_action.break_box_extruder_retrude(length)
(5782)       else:
5783             logging.info('hys: length = %s, last_cmd: %s' % (length, self.box_action.box_save.last_cmd))
(5784)       return
5786     ret = self.box_action.box_retrude_material()
(5787)   if ret is False:
5788         self.box_action.box_save.recode_err('cr_break_retrude_err', self.box_action.box_save.last_cmd)
(5789)       return False
5790     self.gcode.run_script_from_command('M400')

5791 def cmd_CR_BOX_EXTRUDE(self, gcmd):
5792     vtnn = gcmd.get('TNN')
5793     tnn = self.box_state.Tnn_map[vtnn]
5794     if self.box_action.get_filament_sensor_detect():
5795         logging.info('hys: filament_sensor detected, return')
(5796)       return
5798     ret = self.box_action.box_extrude_material(tnn)
(5799)   if ret is False:
5800         self.box_action.box_save.recode_err('cr_break_box_extrude_err', tnn=tnn, vtnn=vtnn)
(5801)       return False
5802     ret = self.box_action.extruder_extrude(tnn)
(5803)   if ret is False:
5804         self.box_action.box_save.recode_err('cr_break_extruder_extrude_err', tnn=tnn, vtnn=vtnn)
(5805)       return False
5806     self.gcode.run_script_from_command('M400')
```

- **S** `cmd_CR_BOX_RETRUDE/length_loaded` (`break_box_extruder_retrude(5.0)`),
  `/length_not_loaded` (log only), `/full` (`box_retrude_material`, `M400`), `/full_failed`
  (`cr_break_retrude_err`, `False`), `/length_text` (warns to `None`, which is falsy: the full
  retrude); `cmd_CR_BOX_EXTRUDE/sensor_true` (log only: also the case with no filament sensor
  configured, whose detect is `True`), `/plain`, `/extrude_failed` (`cr_break_box_extrude_err`),
  `/tnn_unknown` (`KeyError`), `/tnn_missing` (`key251`).
- **Dead**: 5803-5805.
- **Confidence**: high.

### `cmd_CR_BOX_WASTE` / `cmd_CR_BOX_END_OPT` - impl `0x4e938` / `0x4daa0`, lines 5807-5839 / 5850-5856

```
5807 def cmd_CR_BOX_WASTE(self, gcmd):
5808     if self.load_ai is None:
5809         logging.warning('load_ai module not found, skip waste detection')
(5810)       return
5811-5814  log and respond ai_switch, ai_waste_switch, t_command_count
5815     if self.load_ai.t_command_count < 2:
5816         self.load_ai.t_command_count += 1
(5817)       return
5819     self.load_ai.t_command_count = 0
5820     if int(self.load_ai.ai_waste_switch) != 1:
5821         logging.info('ai_waste_switch is disabled, skip waste detection')
(5822)       return
5823-5838  LOAD_AI_NOZZLE_CAM_POWER_ON, BOX_GO_TO_EXTRUDE_POS, M400, G91, G1 X-2 F12000, M400, G1 X9 F12000,
           M400, G4 P2000, M400, respond 'WILL LOAD_AI_DEAL', LOAD_AI_DETECT_WASTE,
           LOAD_AI_NOZZLE_CAM_POWER_OFF, G1 X-7, M400, G90
5839     logging.info('execute_toolhead_ai_waste_management end!!!')

5850 def cmd_CR_BOX_END_OPT(self, gcmd):
5853     self.box_action.Tn_action_flag = False
5854     if self.box_action.print_stats.state == 'printing':
5855         self.box_state.need_update_power_loss_info = True
5856     self.box_action.reset_flushing_sign()
```

- **S** `cmd_CR_BOX_WASTE/no_load_ai`, `/count_low` (counter `0 -> 1`), `/waste_off` (counter
  reset, skip), `/runs` (the whole sequence), `/detect_raises` (`G91` sent, the detection
  raises: no `G90`, relative mode left on); `cmd_CR_BOX_END_OPT/printing` (flag `True -> False`,
  power-loss flag set, G2's `M400`, `RESTORE_LIMITS`, `M400`), `/standby`.
- `CR_BOX_WASTE` is the G-code twin of stock `load_ai.execute_toolhead_ai_waste_management`,
  which `Tn_action` calls; both use `load_ai.t_command_count`.
- **Confidence**: high.

### Board `[box]` values

G5 runs on `BOX` (the required values plus compiled defaults). Board values change G5 only
here, each driven as a variant (`F008_CR0CN240319C13/box.cfg`): `version: 1` (:42,
`cmd_extrude_process/version_1_stage`); `box_need_clean_length: 70` (:28,
`get_flush_len/board_need_clean_70` returns `165.0` where the default floor gives `170`,
`flush_material/board_need_clean_70` segments `[90, 70]`, `cmd_show_flush_list/board_need_clean_70`
`[90, 80.0]`); `Tn_retrude: -10`, `Tn_retrude_velocity: 600` (:17-18,
`cmd_retrude_material_with_tnn/board_retrude`: `Tn_Extrude(-10, (600,), 220)`). The board's
`Tn_extrude`, `Tn_extrude_temp`, `Tn_extrude_velocity` equal the defaults; its position,
velocity and cutter values reach only G4 callees, which are recorders here.

## For the index and issues

What `box_wrapper.decode.md` and `notes/issues/` take from here.

### Motion rows (all need live confirmation)

| Where | Trigger | Emits | Evidence |
|-------|---------|-------|----------|
| `Tn_action` 4609-4612 | a tool change that is not a same-slot shortcut (`T0`..`T15`, `T1A`..`T4D`) | `M220 S100`, `z_down` (G4), fan saved | g5, S `Tn_action/change` |
| `Tn_action` 4619-4631 | the same | `cut_material` (G4) when a slot was loaded or the sensor sees filament, then `go_to_extrude_pos` and `G91`, `G0 E8.00 F300.00`, `G90`, `M400`; else `go_to_extrude_pos` only | g5, S `/change`, `/first_load` |
| `Tn_action` 4632-4646 | the same | box retrude and feed (G4), load_ai waste management when configured, `material_change_flush` | g5, S `/change`, `/load_ai` |
| `Tn_action` 4650-4656 | the change succeeded | `z_restore` (G4), `G92 E0`, `G90`, `G0 F<v>`, `M204 S<a>`, `M220 S<f>`; `RESUME` with the refill flag | g5, S `/change`, `/auto_refill_resume` |
| `material_change_flush` 4495-4516 | every flush of a change, `BOX_MATERIAL_CHANGE_FLUSH` | `M106 P0 S50`, `M400`, `material_flush` (G4 extrusion, `move_to_safe_pos`), `M104 S<next>` | g5, S `material_change_flush/to_hotter` |
| `flush_material` 4521-4539 | a power-loss resume onto the same slot with filament at both box sensors | `go_to_extrude_pos`, per segment `G91`, `G0 E<len> F<speed>`, `G90`, `M400`, `blow`, wipe; `move_to_safe_pos` | g5, S `flush_material/remain_bound` |
| `cmd_material_flush` 4329-4330 | `BOX_MATERIAL_FLUSH` | `material_flush` (G4), then `G91`, `G0 E-5.00 F360.00`, `G90`, `M400` | g5, S `cmd_material_flush/defaults` |
| `Tnn_retry_process` 4873, 4882-4913, 4919 | `BOX_TNN_RETRY_PROCESS` | `go_to_extrude_pos` (G4) on every call; `Tn_action` or the matching retry; `RESUME` when the error is gone and the print is paused | g5, S `Tnn_retry_process/cut_err`, `/cleared_paused` |
| retrude, box-extrude, extruder-extrude, filament retries | dispatched by `Tnn_retry_process` | `SET_BOX_MODE` IDLE frame (RS485, G3), the retrude/feed chain (G4), `material_change_flush`, then `G92 E0`, `G90`, `M400` | g5, S `retrude_err_retry_process/last_set` and siblings |
| `flush_err_retry_process` 4753-4767 | `flush_err` | `go_to_extrude_pos`, IDLE and PRINT frames, `material_change_flush`, `z_restore` (G4), `G92 E0`, `G90`, the restore triple | g5, S `flush_err_retry_process/plain` |
| `empty_print_retry_process` 4807-4811 | `empty_print` | IDLE and PRINT frames, `quickly_wait_heating` (G4) | g5, S `/plain` |
| `macro_err_retry_process` 4836-4837 | `macro_*` errors | every queued command line word for word, then `M400` | g5, S `macro_err_retry_process/tnn` |
| `print_end_err_retry_process` 4848 | `print_end_err` | `END_PRINT` (board macro) | g5, S `/last_set` |
| `print_end_move_to_cut_err_retry_process` 4859-4864 | `print_end_move_to_cut_err` | `go_to_extrude_pos`, `box_retrude_material`, `move_to_safe_pos` (G4) | g5, S `/plain` |
| `error_clear` 4945-5000 | `BOX_ERROR_CLEAR` | `SET_BOX_MODE` IDLE (and PRINT for `empty_print`) to the error's box | g5, S `error_clear/*` |
| `get_connect_state` 5039, 5059-5063 | `heart_process` timer, a box newly online in `addr_manager_table_mb` | IDLE frame, `SET_PRE_LOADING` open or close; on a new uuid with power-on preload set and the extruder sensor empty, `run_script('BOX_FIRST_POWER_ON_PRELOAD ADDRS=<mask>')` | g5, S `get_connect_state/box_1_preload_poweron` |
| `box_connect_state_check` 5089-5097 | `heart_process` timer | `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1` while no box is connected, `ENABLE=0` when one connects (indirect: runout handling) | g5, S `box_connect_state_check/*` |
| `box_end` 5107-5133 | `BOX_END` (from `END_PRINT`) | `move_to_safe_pos`; with a slot loaded the ending-material flush, `go_to_extrude_pos`, heat and `move_to_cut` when the extruder sensor sees filament, box retrude (G4) | g5, S `box_end/filament_cut` |
| `error_resume_process` 5156-5176 | `BOX_ERROR_RESUME_PROCESS` (from `RESUME`) with a resume slot | `go_to_extrude_pos`, retrude, feed, `material_change_flush`; on failure `pause_resume.resume_err = True` (the resume is dropped), `move_to_safe_pos`, `M400` | g5, S `error_resume_process/*` |
| `test_error` 5662, `cmd_make_error` 5680 | test mode (`BOX_TEST_MAKE_ERROR`) | the `key847` constructor's block (G1 rows), from the timer for `test_error` | g5, S `test_error/move_z_set` |
| `cmd_hall_test` 4269, `cmd_hall_zero` 4267 | `BOX_CUT_HALL_TEST`, `BOX_CUT_HALL_ZERO` (registered with `switch_pin`) | the cutter calibration moves (G4) | g5, S `/plain` |
| `cmd_box_retrude_material`, `cmd_box_extrude_material`, `cmd_cut_material`, `cmd_move_to_cut` | the `BOX_*` commands of `box.cfg` macros | box retrude or feed, the cut sequence (G4) | g5, S `/plain` |
| `cmd_first_power_on_preload` 5076 | `BOX_FIRST_POWER_ON_PRELOAD` (from `get_connect_state`) | `SET_PRE_LOADING` RUN per selected box with material | g5, S `/boxes_1_and_3` |
| `cmd_send_data` 5207 | `BOX_SEND_DATA` | any RS485 command 0..32 to any box address | g5, S `cmd_send_data/all_given` |
| `cmd_retrude_process`, `cmd_ctrl_connection_motor_action`, `cmd_set_box_mode`, `cmd_extrude_process`, `cmd_extrude2_process`, `cmd_set_pre_loading`, `cmd_tighten_up_enable` | their `BOX_*` commands | the matching RS485 motor or mode request (G3) | g5, S `/plain` and variants |
| `cmd_move_to_safe_pos`, `cmd_blow`, `cmd_go_to_extrude_pos`, `cmd_nozzle_clean` | their `BOX_*` commands; the last two also from `G28` (`[homing_override]`) | the toolhead moves (G4) | g5, S `/plain` |
| `cmd_retrude_material_with_tnn` 5392-5418 | `BOX_RETRUDE_MATERIAL_WITH_TNN` | `go_to_extrude_pos`, with filament `Tn_Extrude(Tn_retrude, ..)` and `G91`, `G0 E-15 F120`, `G90`; IDLE, `STOP`, retrude frames | g5, S `/filament_detected` |
| `cmd_box_start_print` 5470-5471, `cmd_box_end_print` 5480-5481 | `BOX_START_PRINT`, `BOX_END_PRINT` | per connected box pre-loading close/open (forced) and tighten-up disable/enable | g5, S `/box_1_preloading` |
| `cmd_CR_BOX_PRE_OPT` 5760-5762 | `M8200 P` | G2's `SET_LIMITS`; the ending-material flush when on | g5, S `/printing` |
| `cmd_CR_BOX_CUT` 5768 | `M8200 C` | `break_move_to_cut` (G4) when a slot is loaded or filament is seen | g5, S `/last_set` |
| `cmd_CR_BOX_FLUSH` 5845 | `M8200 F` | `material_change_flush` | g5, S `/plain` |
| `cmd_CR_BOX_RETRUDE` 5781, 5786 | `M8200 R` | `break_box_extruder_retrude(LENGTH)` or the full box retrude | g5, S `/length_loaded`, `/full` |
| `cmd_CR_BOX_EXTRUDE` 5798 | `M8200 L` | box feed and extruder load (G4) when the sensor reads empty | g5, S `/plain` |
| `cmd_CR_BOX_WASTE` 5823-5838 | `M8200 W`, every third call with waste detection on | `BOX_GO_TO_EXTRUDE_POS`, `G91`, `G1 X-2 F12000`, `G1 X9 F12000`, `G4 P2000`, `G1 X-7`, `G90` | g5, S `/runs` |
| `cmd_CR_BOX_PRE_OPT_EXTRA` 5748-5749 | `CR_BOX_PRE_OPT_EXTRA` | `z_down` (G4), `G90`, then a shutdown | g5, S `/plain` |
| `cmd_CR_BOX_END_OPT_EXTRA` 5858-5859, `cmd_CR_BOX_END_OPT` 5856 | their commands (`M8200 O` for the latter) | `z_restore`, `move_to_safe_pos` (G4); G2's `RESTORE_LIMITS` | g5, S `/plain`, `/printing` |
| `cmd_BOX_SET_CURRENT_BOX_IDLE_MODE` 5528 | `BOX_SET_CURRENT_BOX_IDLE_MODE` with `last_cmd` set | `SET_BOX_MODE` IDLE frame to that slot's box (RS485, G3) | g5, S `/last_set` |
| `cr_break_err_retry_process` 5724-5746 | `cr_break_*` errors | `CR_BOX_PRE_OPT`, `CR_BOX_CUT`, `CR_BOX_RETRUDE`, `CR_BOX_EXTRUDE TNN=<vtnn>`, `CR_BOX_FLUSH TNN=<vtnn>` (this module's commands) | g5, S `cr_break_err_retry_process/*` |

### Issues (stock behaviour, with reachability)

1. **`BoxError.handle_event` cannot run as registered.** `__init__` registers
   `box:command_error` with `partial(self.error.handle_event, self)`; stock `gcode.py:259`, `:328`
   send `e.handle_event_name` with no parameters when a G-code command raises a
   `ModuleCommandError`, so every send raises `TypeError: handle_event() takes exactly 3
   positional arguments (1 given)` (S `BoxError.handle_event/as_registered`); with two
   parameters it reaches `AttributeError: .. 'message'` (S `/as_registered_two_params`).
   Trigger: a `BoxError` (event name `box:command_error`, from the class name) raised inside a
   G-code command. `1.1.7.0` raises none: the blob's only `Raise` sites are `BoxCfg.__init__`
   467 and 506, and no other stock file names `BoxError`. Latent until a firmware raises one.
2. **Colour strings `'None'` and `'Unknown'` raise.** The internal flush chain skips only
   `'-1'`, `'none'`, `'unknown'` and `None`; `'None'` and `'Unknown'` reach `int(.., 16)` and
   raise `ValueError` out of the tool change (S `get_flush_len/remain_colour_None_string`,
   `/remain_colour_upper_unknown`). Reachable when the saved colour (`remain_material.color`)
   or the target slot's `color_value` holds either string. The saved colour is written by
   `material_change_flush` 4514 (the box slot's raw `color_value`) and by the rack's
   `cmd_filament_rack_flush` py 455 (the rack's `color_value`: `rfid[17:24]` from its RFID read,
   or `FILAMENT_RACK_MODIFY COLOR_VALUE=` stored raw; `filament_rack_wrapper.decode.md`). The
   box slots' writer is G3 (`process_msg`). Which strings the RFID tags and `master-server`
   actually carry needs live confirmation.
3. **Bare `RRGGBB` is mis-parsed by the flush chain.** The chain drops the first character
   (it expects `#RRGGBB` or a one-character prefix), so a bare six-digit colour gives wrong
   pairs and a wrong length without an error (S `/remain_colour_bare_rrggbb` `264.17` vs
   `260.83`, `/slot_colour_bare` `257.5`), while `BOX_GET_FLUSH_LEN` takes the bare form (S
   `cmd_get_flush_len/both`). Reachable through the same writers as 2.
4. **The `T0`..`T15` closure clears `Tn_action_flag` unconditionally** (4228 stores `False`,
   not the value it found): the first `T<n>` of a print clears what `CR_BOX_PRE_OPT` 5757 set,
   so later `send_data` replies in that print are handled as outside a tool change (S
   `generate_Tn_func.function/Tn_runs`; `send_data`'s flag-dependent arms per G3).
5. **The same closure leaves `Tn_action_flag` `True`** when the slot's box is not connected
   (4224-4226) and when `Tn_action` raises (no `try`/`finally`) (S `/Tn_slot_not_connected`,
   `/Tn_action_raises`). Reachable from any `T<n>` command with a disconnected box, or any
   exception in a tool change; the flag then stays set until `CR_BOX_END_OPT` or the next
   completed `T<n>`.
6. **`BOX_MATERIAL_FLUSH` and `BOX_TN_EXTRUDE` pass the percent list as `max_temp`**:
   `material_flush(length, velocity, temp, percent)` at 4329 and `Tn_Extrude(Tn_extrude,
   Tn_extrude_velocity, Tn_extrude_temp, Tn_extrude_percent)` at 5358, four positional
   arguments against `(.., temp, max_temp, percent, tnn)` (S `cmd_material_flush/all_given`,
   `cmd_Tn_Extrude/plain`). In `BOX_MATERIAL_FLUSH` an out-of-range `LEN` or `TEMP` also
   arrives as `None` (S `/len_out_of_range`). What `Tn_Extrude` does with a list as `max_temp`
   is G4's.
7. **A failed tool change leaves `M220 S100` in force** and the limits saved (no restore on any
   `False` path after 4609, S `Tn_action/cut_failed`) until a later successful `Tn_action`,
   `flush_err_retry_process` or `error(...)` sends the saved triple. After a failure whose callee
   built no `error` (`is_use_ending_material_flush`, `material_change_flush`, the G4 exits
   without one), nothing on `Tn_action`'s path sends it.
8. **A retried tool change loses the saved speed factor.** `Tnn_retry_process` reruns
   `Tn_action` for `cut_err`, `z_err_extrusion_all_materials_err` and `e_err_tn_extrude_err`;
   its 4609 `save_printer_accel` overwrites the values the failed attempt saved with the current
   ones, taken after that attempt's `M220 S100`, so the success restores `M220 S100.0`, not the
   factor in force before the first attempt (S `Tn_action/resaves_after_failure`). Reachable
   when the first failure built no `error` (whose constructor would have restored and cleared
   the values): for example an ending-material flush failure (`is_use_ending_material_flush`
   builds none) recorded as `z_err_extrusion_all_materials_err`, then `BOX_TNN_RETRY_PROCESS`
   (`cmd_Tnn_retry_process`, `init.txt`).
9. **`BOX_SET_AUTO_HUMIDITY_MODE KEEP_DRY_BIN_CHOICE=1` clears the right bin's auto-dry flag**
   (6004 stores `dry_auto_right = 0`, not `humidity_auto_right`), with no `ENABLE == 1` guard
   unlike the dry command (S `cmd_BOX_SET_AUTO_HUMIDITY_MODE/choice1`). Persisted by the
   `box_heater.json` dump. Reachable by any sender of that choice (the app side, live).
10. **`BOX_PAUSE_DRY` and `BOX_CONTINUE_DRY` only log a warning**; no frame reaches the box (S
    `cmd_BOX_PAUSE_DRY/plain`, `cmd_CONTINUE_PAUSE_DRY/plain`).
11. **A flagged dryer fault blocks `BOX_SET_DRY_MODE MODE=0`**, the stop, as well as every
    other mode (5893 runs before the mode is looked at; S `cmd_BOX_SET_DRY_MODE/fault_left`).
    Reachable whenever `box_action.dry_status` reports `fault_left` or `fault_right` (G3 writes
    it).
12. **`BOX_AUTO_SET_DRY_MODE` and `BOX_SET_AUTO_HUMIDITY_MODE` with `ADDR` 0 to -3** change box
    4..1's `DryRunInfo` through a negative index, then raise `KeyError('T0')`.. (a shutdown
    through `gcode.py:341-347`), without the dump (S `cmd_BOX_SET_AUTO_DRY_MODE/addr_0`).
13. **A `stats` exception stops the statistics timer for the session**: `generate_stats` calls
    every object's `stats` (`statistics_ext.py:66-71`) and Creality's reactor logs a timer
    exception and leaves its waketime at `NEVER` (`reactor.py:166-172`), so no object logs
    `Stats` again. Box raises `KeyError` when `box_save.last_cmd` is a name outside
    `Tnn_content` (S `stats/unknown_last`); whether any writer can store one is open (G4 and
    the restore paths).
14. **`BOX_ERROR_CLEAR` cannot clear `macro_extrusion_all_materials_err` without a loaded
    slot**: 4999 looks up `box_save.last_cmd` unguarded, so `None` raises `KeyError: None`
    (a shutdown through `gcode.py:341-347`) and the error stays set (S
    `error_clear/macro_extrusion_all_last_cmd_None`). Reachable when that error is recorded
    while `last_cmd` is `None` (`cmd_extrusion_all_materials` records it).
15. **`CR_BOX_PRE_OPT_EXTRA` always ends in a shutdown**: 5750 reads `self.boxcfg` on the
    wrapper, which has none, after `z_down()` and `G90` ran (S
    `cmd_CR_BOX_PRE_OPT_EXTRA/plain`); as G-code that is `key60` and a klippy shutdown with
    `move_z` just set. Every board `box.cfg` names the command only in a comment
    (`F008_CR0CN240319C13/box.cfg:147`), so it is reachable through a print file that
    contains it (slicer output, live).
16. **`BOX_EXTRUDE_PROCESS` with `version: 1` (the board's, `box.cfg:42`) passes `STAGE` as
    `trigger`** and leaves `stage` at `2` (S `cmd_extrude_process/version_1_stage`:
    `communication_extrude_process(1, 'A', 3)`).
17. **`BOX_MODIFY_TN_INNER_DATA` can never store anything**: it does not pass `subpart`, and
    G2's `modify_Tn_inner_data` rejects `None` (S `cmd_modify_Tn_inner_data/filament_sensor`).
18. **`M8200 F` without a preceding `L` shuts klippy down**: `box.cfg:193-196` sends
    `CR_BOX_FLUSH TNN={tnn}` with the macro variable `None` at start and `""` after each flush,
    and 5842 `Tnn_map[vtnn]` raises `KeyError` (S `cmd_CR_BOX_FLUSH/tnn_None`, `/tnn_empty`).
    Reachable when a print file's `M8200` sequence has an `F` with no `L` since the last `F`.
19. **`BOX_GET_FILAMENT_SENSOR_STATE` without a valid `POSITION`** sends the request, then
    raises (`None.lower()`, or `%x` of `None`) into a shutdown (S
    `cmd_get_filament_sensor_state/position_absent`, `/position_unknown`).
20. **`CR_BOX_WASTE` can leave relative mode on**: anything raising between its `G91` (5826)
    and `G90` (5838), such as `LOAD_AI_DETECT_WASTE`, skips the `G90` (S
    `cmd_CR_BOX_WASTE/detect_raises`); the same shape as in the index, "Settled across groups", 1.
21. **`CR_BOX_EXTRUDE` does nothing without a filament sensor configured**:
    `get_filament_sensor_detect()` is `True` when there is no sensor (recorder table), and 5794
    then returns (S `cmd_CR_BOX_EXTRUDE/sensor_true`).

### `send_data` reachability and `Tn_action_flag`

For `send_data`'s `FILAMENT_ERR` arm, which runs `run_script(..)` when the flag is off and so
deadlocks inside a G-code command. The flag's only writers are `BoxAction.__init__`
(`False`), the `T0`..`T15` closure (`True` at 4221, `False` at 4228), `CR_BOX_PRE_OPT`
(`True`, 5757) and `CR_BOX_END_OPT` (`False`, 5853). Every G5 scenario starts with the flag at
its init value `False`, so each S below shows the entry reaching a `send_data` caller (a G3
recorder, or a G4 flow recorder whose D references one) with the flag off. Chains through G3/G4
are static (the callee's D references the name); the arms are G3's and G4's.

G-code handlers (all run under the gcode mutex), reaching `send_data` with the flag as found,
`False` outside a print or after the print's first `T<n>`:

| Command | Chain | S |
|---------|-------|---|
| `T1A`..`T4D` | `Tn_action` -> `get_box_mode_and_wait`, `box_retrude_material`, `box_extrude_material`, `cut_material`, `material_change_flush` | `generate_Tnn_func.function/Tnn_runs`, `Tn_action/change` |
| `BOX_TNN_RETRY_PROCESS` | `Tnn_retry_process` -> `Tn_action` or the retries -> `communication_set_box_mode`, the G4 flows | `cmd_Tnn_retry_process/plain`, `Tnn_retry_process/cut_err`, `retrude_err_retry_process/last_set` |
| `BOX_ERROR_CLEAR` | `error_clear` -> `communication_set_box_mode` | `error_clear/retrude_addr` |
| `BOX_ERROR_RESUME_PROCESS` | `error_resume_process` -> `box_retrude_material`, `box_extrude_material`, `material_change_flush` | `error_resume_process/success` |
| `BOX_END` | `box_end` -> `is_use_ending_material_flush`, `box_retrude_material` | `box_end/no_filament`, `/ending_material` |
| `BOX_MATERIAL_CHANGE_FLUSH`, `CR_BOX_FLUSH` | `material_change_flush` -> `material_flush` -> `Tn_Extrude` -> `communication_measuring_wheel` | `material_change_flush/to_hotter`, `cmd_CR_BOX_FLUSH/plain` |
| `BOX_MATERIAL_FLUSH`, `BOX_TN_EXTRUDE` | `material_flush` / `Tn_Extrude` -> `communication_measuring_wheel` | `cmd_material_flush/defaults`, `cmd_Tn_Extrude/plain` |
| `BOX_RETRUDE_MATERIAL`, `CR_BOX_RETRUDE` | `box_retrude_material` (or `break_box_extruder_retrude`) -> `communication_retrude_process`, `_set_box_mode`, `_get_filament_sensor_state` | `cmd_box_retrude_material/plain`, `cmd_CR_BOX_RETRUDE/full`, `/length_loaded` |
| `BOX_EXTRUDE_MATERIAL`, `CR_BOX_EXTRUDE` | `box_extrude_material` -> `communication_extrude_process`, `_set_box_mode`, `_tighten_up_enable` | `cmd_box_extrude_material/tnn_known`, `cmd_CR_BOX_EXTRUDE/plain` |
| `BOX_SET_CURRENT_BOX_IDLE_MODE` | `communication_set_box_mode` | `/last_set` |
| `BOX_SET_DRY_MODE`, `BOX_GET_DRY_MODE` | `communication_get_filament_sensor_state`, `_set_dry_mode`, `_get_dry_mode` | `cmd_BOX_SET_DRY_MODE/mode1`, `cmd_BOX_GET_DRY_MODE/defaults` |
| `BOX_FIRST_POWER_ON_PRELOAD` | `communication_get_filament_sensor_state`, `_set_pre_loading`, `_get_rfid`, `_get_remain_len` | `/boxes_1_and_3` |
| `BOX_SEND_DATA` | `send_data` directly | `cmd_send_data/defaults` |
| `BOX_COMMUNICATION_TEST` | `communication_test` | `/plain` |
| `BOX_GET_VERSION_SN`, `BOX_GET_HARDWARE_STATUS`, `BOX_RETRUDE_PROCESS`, `BOX_CTRL_CONNECTION_MOTOR_ACTION`, `BOX_SET_BOX_MODE`, `BOX_GET_REMAIN_LEN`, `BOX_GET_BOX_STATE`, `BOX_MEASURING_WHEEL` (`CLEAN`/`GET`), `BOX_CREATE_CONNECT` (not printing), `BOX_EXTRUDE_PROCESS`, `BOX_EXTRUDE_2_PROCESS`, `BOX_GET_FILAMENT_SENSOR_STATE`, `BOX_GET_BUFFER_STATE`, `BOX_GET_RFID`, `BOX_GET_BOX_MODE`, `BOX_SET_PRE_LOADING`, `BOX_TIGHTEN_UP_ENABLE` | the one `communication_*` named after the command | each handler's `/plain` (or `/clean`, `/standby`, `/version_0`, `/material`, `/run`, `/enable`) |
| `BOX_RETRUDE_MATERIAL_WITH_TNN` | `communication_set_box_mode`, `_retrude_process`, `_ctrl_connection_motor_action`; `Tn_Extrude` | `/tnn_known` |
| `BOX_START_PRINT`, `BOX_END_PRINT` | `communication_set_pre_loading`, `_tighten_up_enable` (connected boxes) | `cmd_box_start_print/box_1_preloading`, `cmd_box_end_print/box_1_preloading` |
| `BOX_MODE_WAIT` | `get_box_mode_and_wait` -> `communication_get_box_state` | `/plain` |
| `BOX_CHECK_MATERIAL_REFILL` | `check_material_refill` -> `communication_set_box_mode`; the queued `material_auto_refill` | `/plain` |
| `BOX_EXTRUSION_ALL_MATERIALS` | `extrusion_all_materials` -> `communication_set_box_mode` | `/plain` |

With the flag on: `T0`..`T15` (between 4221 and 4228) and `CR_BOX_PRE_OPT` (set at 5757 before
its ending-material flush, which reaches `communication_get_filament_sensor_state` and
`communication_set_box_mode`).

Entries that do not start under the gcode mutex: the webhooks `filament_conflict_check` and
`box_filament_state_get`, and the timer paths (`stats` every 3 s, `heart_process` ->
`get_connect_state`, which itself calls `run_script`); a `run_script` from them waits for the
mutex instead of re-entering it. No `send_data` chain: `BOX_MODIFY_TN`, `BOX_MODIFY_TN_DATA`,
`BOX_MODIFY_TN_INNER_DATA`, `BOX_SHOW_ERROR`, `BOX_SHOW_FLUSH_LIST`, `BOX_SHOW_TNN_INNER_DATA`,
`BOX_SET_TEMP`, `BOX_ENABLE_AUTO_REFILL`, `BOX_ENABLE_CFS_PRINT`, `BOX_SAVE_FAN`,
`BOX_RESTORE_FAN`, `BOX_BLOW`, `BOX_MOVE_TO_SAFE_POS`, `BOX_GO_TO_EXTRUDE_POS`,
`BOX_NOZZLE_CLEAN`, `BOX_MOVE_TO_CUT`, `BOX_CUT_MATERIAL`, `BOX_CUT_STATE`,
`BOX_CUT_HALL_TEST`, `BOX_CUT_HALL_ZERO`, `BOX_EXTRUDER_EXTRUDE`, `BOX_GET_FLUSH_LEN`,
`BOX_GENERATE_FLUSH_ARRAY`, `BOX_GET_FLUSH_VELOCITY_TEST`, `BOX_UPDATE_SAME_MATERIAL_LIST`,
`BOX_GET_GCODE_USED_TNN`, `BOX_POWER_LOSS_RESTORE`, `BOX_TEST_MAKE_ERROR`, the auto-dry and
pause/continue dry commands, the heartbeat switches, `CR_BOX_CUT`, `CR_BOX_WASTE`,
`CR_BOX_PRE_OPT_EXTRA`, `CR_BOX_END_OPT`, `CR_BOX_END_OPT_EXTRA`.

### Confidence (for the index's summary)

| Entry | Grade | Basis |
|-------|-------|-------|
| `MultiColorMeterialBoxWrapper.__init__` | high | D (line anchors) + S (`init*.txt`) |
| flush chain and tool change (17 entries with the closures) | high | D + S, every branch driven; G4 callees as recorders |
| `BoxError.handle_event`, the 13 retry processes | high | D + S |
| error state, lifecycle, connection (16) | high | D + S; two methods dead in `1.1.7.0` |
| webhooks, status, dry mode (14) | high | D + S |
| G-code handlers (60) | high | D + S; board `[box]` variants where a value changes the path |
| recorder sets | as the recorder table | read from D or settled against S |

### Needs live confirmation

1. The motion rows above, each one.
2. What the RFID tags, `process_msg` and `master-server` (`FILAMENT_RACK_MODIFY COLOR_VALUE`)
   actually store as colour strings: `#RRGGBB`, a one-character prefix, a bare `RRGGBB`, or
   `'None'`/`'Unknown'` decide issues 2 and 3.
3. Whether `SET_BOX_MODE` IDLE/PRINT, `SET_PRE_LOADING` RUN/TIGHT and `TIGHTEN_UP_ENABLE` start
   or stop a feed motor (box firmware).
4. The dryer `MODE` values `0`, `1`, `3` and `GET_DRY_MODE`'s reply.
5. Whether `test_error`'s timer can fire while a G-code flow waits between `z_down` and
   `z_restore`, and what the `key847` constructor's Z move then does mid-change.
6. Whether a slicer emits `CR_BOX_PRE_OPT_EXTRA`, or an `M8200 F` without a preceding `L`
   (issues 15, 18).

### Findings

- **`M220 SNone` via `Tn_action`: unreachable.** `save_printer_accel` gets
  `gcode_move.speed_factor`, which no writer sets to `None`: stock `gcode_move.py` stores
  floats only (`:54`, `:364`, `:550`, `:753`); in the blobs, `command grep -a -l speed_factor`
  over `extras/*.so` and `mymodule/*.so` finds `box_wrapper` and `motor_control_wrapper`; every
  box store targets `box_save`, and `motor_control_wrapper` only reads it (its
  decompile, two reads in `cmd_MOTOR_EXTRUDER_RETRY_PROCESS`). S `Tn_action/change` shows the
  float path (`M220 S100.0`).
- **`cal_flush_list` hang** (G2, D only): reached from `cmd_show_flush_list` with
  `FLUSH_LENGTH` above `box_need_clean_length_max`, and from `flush_material` when
  `[box] Tn_extrude` exceeds it, both only with `box_need_clean_length: 0`.
- **Index, "Settled across groups", 3** (`get_flush_temp`/`get_flush_max_temp` with `remain_material` `None`), G5's
  side: unreachable from `material_change_flush`, whose `get_flush_len` reads
  `remain_material` on every path first and raises there (S
  `material_change_flush/remain_unbound`, `/before_ready`). After `klippy:ready`
  `remain_material` is the rack's `RemainMaterial` (`BoxAction.find_objs` 1293, a one-argument
  `lookup_object('filament_rack')`, so a missing rack fails the ready handler instead).
  `Tn_action` and `BOX_MATERIAL_CHANGE_FLUSH` are G-code commands registered without
  `when_not_ready` (`init.txt`), which stock `gcode.py:173-189`, `220-222` holds back until
  ready.
- **Index, "Settled across groups", 1** (`error(...)` with `move_z` set). The tool change: no method here builds or
  raises an `error`. On `Tn_action`'s path, `z_down` (4611; G2: stores `0.5`) runs before the
  G4 callees that build one: `move_to_cut` (`key856`, `key841`), `box_extrude_material`
  (`key839`), `box_retrude_material` (`key851`, `key848`, `key863`, `key852`); their
  constructors run with `move_z` set and send `G91`, `G0 Z-0.50 F600`, `G90` (G1). G4 confirms
  `z_down`'s condition and whether `move_to_cut`'s `z_move` writes `move_z` first.
- The same, the retries: no retry process builds or raises an `error`; the ones on their
  paths are built in `send_data`, `box_extrude_material` and `box_retrude_material`.
  `BoxError.handle_event` 99-103 has the same relative-mode shape (S
  `BoxError.handle_event/script_raises`: `G91` sent, the `G0` raises, no `G90`, `move_z` kept),
  but its body never runs in `1.1.7.0` (issue 1).
- The same, the test errors: `test_error` 5662 and `cmd_make_error` 5680 build
  `error(key_enwind_err)` (`key847`) and drop it; nothing on their paths writes `move_z`, so the
  constructor lowers Z by whatever an earlier flow left (S `test_error/move_z_set`: `G91`,
  `G0 Z-0.50 F600`, `G90`). `test_error` runs from the `heart_process` timer, so it can fire
  while a G-code flow waits between `z_down` and `z_restore` (needs live). Test mode only:
  `BOX_TEST_MAKE_ERROR ERROR_INDEX=0` arms it.
- The same, the G-code handlers: no handler builds or raises an `error`. The only handler
  that sets `move_z` is `CR_BOX_PRE_OPT_EXTRA` (`z_down`), which then shuts klippy down (issue
  15); `CR_BOX_END_OPT_EXTRA` clears it through `z_restore`. The errors on handler paths are
  built in G3/G4 callees (`send_data`, `timeout_process`, `move_to_cut` after its `z_move`,
  `break_move_to_cut`, `box_retrude_material`, `box_extrude_material` and its part,
  `Tn_Extrude`, `material_auto_refill`), with `move_z` as an earlier command left it.
  `CR_BOX_WASTE` adds a second relative-mode shape (issue 20).
