# box_wrapper, behaviour, G4: the CFS flows

You need this page when you check or change how `box_wrapper` loads, cuts, flushes and unloads. In plain words that is on
[Tool change](../docs/cfs/tool_change.md).

Part of `box_wrapper.decode.md` (index, evidence kinds, commands). Conventions as in `box_wrapper.decode.g1.md`. `S` cites the stock record
`box_wrapper.drive.g4.txt` (`tests/klipper/box_wrapper_scenarios_g4.py`). Every `BoxAction` flow method of the group is decoded below, in source order.

The scenarios run the real `BoxAction` with `print_stats` a stub in state `standby`, a `toolhead` stub at a scripted
height with `homed_axes` and `get_max_accel` scripted, and `[stepper_z] position_max: 300` in the config (a scenario
value: `z_down` reads it at run time through `config.getsection`). Collaborators that are decoded elsewhere are recorders.

## `BoxAction`

### `__init__(self, config, box_state)` - pw `0x19d520`, impl `0x199e24`, lines 1190-1235

```
1190 def __init__(self, config, box_state):
1191     self.config = config
1192     self.printer = self.config.get_printer()
1193     self.reactor = self.printer.get_reactor()
1194     self.gcode = config.get_printer().lookup_object('gcode')
1195     self.box_save = BoxSave(config)
1196     self.parse = ParseData()
1197     self.boxcfg = BoxCfg(config)
1198     switch_pin = config.get('switch_pin', None)
1199     self.cut = CutSensor(config, switch_pin)
1200     self.box_state = box_state
1201     self.toolhead = None
1202     self.gcode_move = None
1203     self._serial = None
1204     self.filament_switch_sensor = None
1205     self.print_stats = None
1206     self.is_shutdown = True
1207     self.is_use_ending_material = False
1209     self.dry_running_info = [DryRunInfo(num) for num in '1234']     # variable name: Unclear U1
1210     self.dry_status = None
1211     self.interval_minutes = 20
1212     self.check_minutes = 0
1215     self.printer.register_event_handler('klippy:shutdown', self._handle_shutdown)
1216     self.printer.register_event_handler('klippy:ready', self._handle_ready)
1217     self.flushing_sign = os.path.join(base_dir, 'creality/userdata/config/flushing_sign')
1218     self.material_database = os.path.join(base_dir, 'creality/userdata/box/material_database.json')
1219     self.dry_record_file = os.path.join(base_dir, 'creality/userdata/box/box_heater.json')
1220     self.ffi_main, self.ffi_lib = chelper.get_ffi()
1221     self.scv = self.ffi_main.new('rgb_t *')
1222     self.tcv = self.ffi_main.new('rgb_t *')
1223     self.extrude_process_ret_state = None
1224     self.filament_sensor_enable = False
1225     self.heart_process_enable = [True, True, True, True]
1226     self.extrude_tnn = None
1227     self.Tn_action_flag = False
1228     self.extrude_process_stage7_flag = False
1229     self.extrude_process_stage7_ret = {'ret': None, 'extrude_process_ret_state': None}
1230     self.printer.register_event_handler('box:extrude_process_stage7', self.extrude_process_stage7)
1231     self.remain_material = None
1232     self.test = None
1233     for addr in range(1, 5):
1234         for num in range(1, 16):
1235             setattr(self, 'auto_get_rfid_addr' + str(addr) + '_num' + str(num),
                         self.generate_auto_get_rfid_func(addr, num))
```

- **D** each line is the error line of its store; 1209 builds `DryRunInfo('1')`..`('4')` from the
  string `'1234'`; 1220 unpacks exactly two items. Line 1209's comprehension variable is `num` or
  `addr` (question U1), overwritten by 1233-1234 before any read.
- **init.txt** the call trace (`init.txt:177-257`: `get_printer`, `get_reactor`, `gcode`, `BoxSave`,
  `ParseData`, `BoxCfg`, `CutSensor(<config>, None)`, the four `DryRunInfo`, the three event
  handlers) and the attribute order (`init.txt:405-583`, ending with the 60
  `auto_get_rfid_addr<1..4>_num<1..15>` closures) are this store order.
- **WALL**: 1230 arms `extrude_process_stage7` for `box:extrude_process_stage7` (above, gate
  closed at 1224); `is_shutdown = True` (1206) until `klippy:ready`; `Tn_action_flag = False`.
  No G-code, move or frame.
- **Confidence**: high.

### `extrude_process_stage7(self)` - entry `0x199e1c` -> body `0x19935c`, lines 1237-1247

```
1237 def extrude_process_stage7(self):
1238     if self.filament_sensor_enable is False:
(1239)       return
1240     Tnn_content = self.box_state.get_Tnn_content(self.extrude_tnn)
1241     self.gcode.run_script_from_command('G91')
1242     self.gcode.run_script_from_command('G0 E5 F60')
1243     self.gcode.run_script_from_command('G90')
1244     ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=6)
1245     self.extrude_process_stage7_ret = {'ret': ret, 'extrude_process_ret_state': self.extrude_process_ret_state}
1246     self.extrude_process_stage7_flag = True
1247     logging.info('extrude_process_stage7 tnn: %s' % self.extrude_tnn)
```

- **D** `BoxAction.__init__` 1230 registers it for `box:extrude_process_stage7`, which stock's
  `SwitchSensor._button_handler` sends on every filament-present edge
  (`filament_switch_sensor.py:118-121`). This board has one switch sensor,
  `[filament_switch_sensor filament_sensor]` on `^!nozzle_mcu:PA11` (`printer.cfg:165-167`). The
  handler runs in the reactor callback `buttons.py:74-82` queues per button report, outside any
  G-code command, and `run_script_from_command` takes no G-code mutex (`gcode.py:420-421`). 1238
  is an identity test with `False`.
- **S** `BoxAction.extrude_process_stage7/armed` (`G91`, `G0 E5 F60`, `G90`,
  `communication_extrude_process(1, 'A', stage=6)`, the flag and the result stored),
  `/disarmed` (nothing), `/armed_no_tnn` (`KeyError: None`), `/armed_g0_raises` (the exception
  after `G91`: relative mode stays on).
- **Gate**: armed only by `enable_filament_sensor()` in `box_extrude_material` 3721 and disarmed
  by `disable_filament_sensor()` there (3725) and in `box_extrude_material_part`; a part that
  raises leaves it armed (S `BoxAction.box_extrude_material/part_raises`). No print-state test.
  `/armed_no_tnn` is not reachable: nothing between 3721 and the part's first write of
  `extrude_tnn` (3596) yields to the reactor.
- **Raises**: an exception here leaves the buttons callback. Creality's reactor catches it and
  logs `[reactor timer traceback]: <e>` (`reactor.py:166-172`), so klippy runs on. The rest of
  that button report is skipped: the remaining callbacks and the `last_button` update
  (`buttons.py:77-83`).
- **Cold heater**: this board's `kinematics/extruder.py:279-292` does not refuse a cold
  extrude: it warns with key111 and `PAUSE`s while printing, then lets the move run. The warning
  has no `!`, so `gcode.py:245-248` records it rather than raising.
- **WALL**: 1241-1244 a 5 mm extrusion at F60 between `G91` and `G90`, and an EXTRUDE_PROCESS
  stage 6 frame, on every filament-present edge while armed.
- **Confidence**: high.

### `enable_filament_sensor(self)` / `disable_filament_sensor(self)` - entries `0x35b20` -> `0x35a90` / `0x35a88` -> `0x359f8`, lines 1249-1250 / 1252-1253

```
1249 def enable_filament_sensor(self):
1250     self.filament_sensor_enable = True

1252 def disable_filament_sensor(self):
1253     self.filament_sensor_enable = False
```

- **S** through `box_extrude_material` (`enable_filament_sensor()` and `disable_filament_sensor()`
  recorded around the part).
- **Confidence**: high.

### `set_cool_temp(self)` - entry `0x197c94` -> body `0x1970d4`, lines 1301-1309

```
1301 def set_cool_temp(self):
1302     if self.print_stats.state == 'paused':
1303         if self.toolhead.extruder.get_heater().target_temp >= self.toolhead.extruder.get_heater().min_extrude_temp:
1304             self.gcode.run_script_from_command(
                     'SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=hotend_temp VALUE=%s'
                     % self.toolhead.extruder.get_heater().target_temp)
1305         self.gcode.run_script_from_command('M104 S140')
1306     elif self.print_stats.state == 'printing':
1307         logging.warning('unknown action')
(1308)   else:
1309         self.gcode.run_script_from_command('M104 S0')
```

- **S** `BoxAction.set_cool_temp/paused_hot` (`SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=hotend_temp
  VALUE=220`, `M104 S140`), `/paused_cold` (`M104 S140`), `/printing` (warning only), `/standby`
  (`M104 S0`).
- **WALL**: heater only: 1304 the macro variable, 1305 `M104 S140` while paused, 1309 `M104 S0`
  outside a print.
- **Confidence**: high.

### `check_speed_and_extrude(self, extrude, velocity, wait=True)` - pw `0x196e30`, impl `0x196620`, lines 1311-(1321)

```
1311 def check_speed_and_extrude(self, extrude, velocity, wait=True):
1312     if self.box_state.extrude_err:
(1313)       return False
1314     logging.info('check_and_extrude extrude: %s, velocity: %s' % (extrude, velocity))
1315     self.gcode.run_script_from_command(f'G91\n G0 F{velocity} \n M400\n G0 E{extrude:.2f}\n G90')
1317     if wait:
1318         self.gcode.run_script_from_command('M400')
1319     if self.box_state.extrude_err:
(1320)       return False
(1321)   return True
```

- **D** 1315 is one f-string: one `run_script_from_command` with five lines. Stock
  `_process_commands` tests `line[0]` unstripped (`gcode.py:245`), so the four lines that start with
  a space skip the `G0`/`G1` fast path.
- **S** `BoxAction.check_speed_and_extrude/ok` (`'G91\n G0 F360 \n M400\n G0 E10.00\n G90'`, `M400`,
  `True`), `/no_wait`, `/err_at_entry` (`False`, nothing sent), `/err_after` (`extrude_err` set
  during the `M400`: `False`), `/extrude_str` (`ValueError` after the log, nothing sent).
- **Return set**: `True`; `False` when `box_state.extrude_err` is truthy before or after the move.
- **WALL**: 1315 an extruder move of `extrude` mm at `velocity`, between `G91` and `G90` in one
  script; 1318 `M400` when `wait`.
- **Confidence**: high.

### `check_and_extrude(self, extrude, velocity, wait=True)` - pw `0x19637c`, impl `0x195cb0`, lines 1323-(1333)

```
1323 def check_and_extrude(self, extrude, velocity, wait=True):
1324     if self.box_state.extrude_err:
(1325)       return False
1326     self.gcode.run_script_from_command('G91')
1327     self.gcode.run_script_from_command('G0 E%.2f F%.2f' % (extrude, velocity))
1328     self.gcode.run_script_from_command('G90')
1329     if wait:
1330         self.gcode.run_script_from_command('M400')
1331     if self.box_state.extrude_err:
(1332)       return False
(1333)   return True
```

- **S** `BoxAction.check_and_extrude/ok` (`G91`, `G0 E-2.00 F360.00`, `G90`, `M400`, `True`), `/no_wait`,
  `/err_at_entry`, `/err_after` (`False`), `/extrude_none` (`TypeError` after `G91`: relative mode
  stays on).
- **Return set**: `True`; `False` when `box_state.extrude_err` is truthy before or after the move.
- **WALL**: 1326-1328 an extruder move between `G91` and `G90`; 1330 `M400` when `wait`.
- **Confidence**: high.

### `check_flush_temp_and_extrude(self, length, index, temp, max_temp, velocity, max_temp_flush=False)` - pw `0x1958a4`, impl `0x193d50`, lines 1335-(1361)

```
1335 def check_flush_temp_and_extrude(self, length, index, temp, max_temp, velocity, max_temp_flush=False):
(1336)   velocity_factor = 1
1337     if index == 0:
1338         if max_temp_flush:
1340             self.quickly_wait_heating(max_temp - 5)
1341             self.gcode.run_script_from_command('M104 S%.2f' % max_temp)
1342             logging.info('set target max temp')
1343     if max_temp_flush:
1344         if index < self.boxcfg.max_temp_flush_times:
1345             velocity_factor = self.boxcfg.flush_velocity_factor
1346         elif index == self.boxcfg.max_temp_flush_times:
1348             self.gcode.run_script_from_command('M104 S%.2f' % temp)
1349             logging.info('restore target temp')
(1350)       else:
(1351)           velocity_factor = 1
1352         logging.info(f'restore velocity_factor={velocity_factor}')
1353         for portion, factor in ((0.2, 1), (0.8, velocity_factor)):
1354             logging.info(f'restore velocity={velocity[0] * factor}')
1355             ret = self.check_speed_and_extrude(length * portion, velocity[0] * factor)
(1356)           if ret is False:
(1357)               return False
(1358)   else:
1359         ret = self.check_and_extrude(length, velocity[0])
(1360)       if ret is False:
(1361)           return False
```

- **S** `BoxAction.check_flush_temp_and_extrude/max_index_0` (`quickly_wait_heating(245)`, `M104 S250.00`,
  then 10 mm at 360 and 40 mm at 432.0), `/max_index_2` (factor 1.2), `/max_index_3` (`M104
  S220.00`, factor 1), `/max_index_4` (factor 1), `/plain_index_0` (`check_and_extrude(50, 360)`),
  `/first_portion_false` (`False` before the second portion), `/plain_false`. Every other path
  returns `None`, never `True`.
- **WALL**: the heater writes at 1340-1341 and 1348; the extruder moves through the two callees.
- **Confidence**: high.

### `check_preloading_scrap_slot(self, addr, preloading_slots)` - pw `0x193b24`, impl `0x192968`, lines 1370-1383

```
1370 def check_preloading_scrap_slot(self, addr, preloading_slots):
1371     preloading_mask = self.get_slot_mask(preloading_slots)
1372     slot_rfid_scrap = self.box_state.get_Tn_data(addr, 'slot_rfid_scrap')
(1373)   try:
1374         if isinstance(slot_rfid_scrap, str):            # source form: Unclear U3
                 slot_rfid_scrap_mask = int(slot_rfid_scrap, 0)
1375         else:
                 slot_rfid_scrap_mask = int(slot_rfid_scrap)
1376     except (TypeError, ValueError):
1377         logging.warning('GET_RFID slot_rfid_scrap is unavailable, addr: %s, value: %s'
1378                         % (addr, slot_rfid_scrap))
(1379)       slot_rfid_scrap_mask = 0
1380     logging.info('GET_RFID preloading_slots: %s, preloading_mask: 0x%x, slot_rfid_scrap_mask: 0x%x'
1381                  % (preloading_slots, preloading_mask, slot_rfid_scrap_mask))
1382     if preloading_mask and slot_rfid_scrap_mask & preloading_mask:
1383         error(key_slot_err % (addr, preloading_mask, slot_rfid_scrap_mask, preloading_slots),
                   self.gcode, self.reactor, self.print_stats.state, self.box_save)
```

- **S** `BoxAction.check_preloading_scrap_slot/scrap_hit` (`'3'` against slot A: key890),
  `/scrap_hit_printing_lifted` (printing with `move_z` 0.5: `G91`, `G0 Z-0.50 F600`, `G90`,
  `BOX_MOVE_TO_SAFE_POS`, `M400`, `PAUSE`, `M400`), `/scrap_hit_repeat` (printing, the same message
  again: reported in full with `PAUSE`, key890 is exempt from `error.__init__`'s repeat test, G1 128),
  `/scrap_miss` (`'0x4'`), `/scrap_none_text` (`'None'`: warning, mask 0), `/scrap_int`,
  `/no_slots`, `/via_callback` (the closure pauses 8 s, then `PAUSE` while printing).
- **WALL**: 1383 key890 and its `error.__init__` rows, from the reactor callback `process_msg`
  queues on a GET_RFID reply (G3 1443).
- **Raises**: an exception from `error.__init__`'s G-code ends the callback; Creality's reactor
  catches and logs it (`reactor.py:166-172`).
- **Confidence**: high; U3 (the source form of 1374-1375) does not change behaviour.

### `generate_check_preloading_scrap_slot_func(self, addr, preloading_slots)` - pw `0x3a934`, impl `0x3a7d0`, lines 1385-(1390); nested `function` pw `0x192964`, impl `0x1924f8`, lines 1387-1389

```
1385 def generate_check_preloading_scrap_slot_func(self, addr, preloading_slots):
1386     preloading_slots = list(preloading_slots)
1387     def function(eventtime):
1388         self.reactor.pause(eventtime + 8.0)
1389         self.check_preloading_scrap_slot(addr, preloading_slots)
(1390)   return function
```

- **S** `BoxAction.check_preloading_scrap_slot/via_callback` (`reactor.pause(eventtime + 8.0)`,
  then the check).
- **Confidence**: high.

### `is_material_available(self, tnn)` - pw `0x18f8fc`, impl `0x18f0bc`, lines 1679-1684

```
1679 def is_material_available(self, tnn):
1680     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
1681     Tnn_content = self.box_state.get_Tnn_content(tnn)
1682     self.communication_get_filament_sensor_state(Tnn_content['addr'], 'MATERIAL')
1683     material_status = self.box_state.get_Tn_inner_data(Tnn_content['addr'], 'filament_sensor', subpart='material')
1684     return bool(material_status & (1 << num_map[Tnn_content['num']]))     # source form open; values True/False
```

- **S** `BoxAction.is_material_available/bit_set` (`T1B`, bits `2`: `True`), `/bit_clear` (bits `5`:
  `False`), `/unknown_tnn` (`KeyError: 'T9A'` before any frame).
- **WALL**: 1682 GET_FILAMENT_SENSOR_STATE (not a motor frame; its error replies are G3's).
- **Confidence**: high.

### `material_auto_refill(self, eventtime)` - pw `0x18ef10`, impl `0x1872e4`, lines 1686-1763

```
1686 def material_auto_refill(self, eventtime):
1687     logging.info('material_auto_refill')
1688     index_map = {'material_type': 0, 'color_value': 1, 'tnn': 2, 'material_name': 3}
1689     last_cmd = self.box_save.last_cmd
1690     if self.box_state.get_Tn_data(0, 0, num=0, uppart='auto_refill') and last_cmd is not None:
1691         Tnn_content = self.box_state.get_Tnn_content(last_cmd)
1692         type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
1693         color = self.box_state.get_Tn_data(Tnn_content['addr'], 'color_value', Tnn_content['num'])
1694         logging.info('last_cmd: %s, Tnn_content: %s, type: %s, color: %s' % (last_cmd, Tnn_content, type, color))
1696         same_tnn_list = []
1697         same_material_list = self.box_state.get_Tn_data(0, 0, num=0, uppart='same_material')
1698         for i in range(len(same_material_list)):
1699             if same_material_list[i][index_map['material_type']] == type and \
                        same_material_list[i][index_map['color_value']].lower() == color.lower():
1700                 same_tnn_list = same_material_list[i][index_map['tnn']]
1701         logging.info('same_material_list: %s, same_tnn_list: %s' % (same_material_list, same_tnn_list))
1702         if len(same_tnn_list) < 1:
1703             logging.warning('no identical supplies')
1704             self.gcode.respond_info('no identical supplies')
1705             self.box_state.Tn_data['filament'] = 0
1706             self.update_filament_pos(self.box_save.last_cmd, None)
1707             self.box_save.last_cmd_tmp = self.box_save.last_cmd
1708             self.box_save.last_cmd = None
1709             error(key_filament_err % (Tnn_content['addr'], Tnn_content['num']),
                       self.gcode, self.reactor, self.print_stats.state, self.box_save)
(1710)           return
(1711)       tnn_tmp = last_cmd
(1712)       next_tnn = None
1714         for i in range(len(same_tnn_list)):
1715             tnn_tmp = same_tnn_list[i]
1716             if tnn_tmp[1] < last_cmd[1] or \
1717                     (tnn_tmp[1] == last_cmd[1] and tnn_tmp[2] < last_cmd[2]):
(1718)               continue
1720             if self.is_material_available(tnn_tmp):
(1721)               next_tnn = tnn_tmp
(1722)               break
1723         if next_tnn is None and len(same_tnn_list) > 0:
1724             tnn_tmp = same_tnn_list[0]
1725             if self.is_material_available(tnn_tmp):
(1726)               next_tnn = tnn_tmp
(1727)       if next_tnn is None:
1728             logging.warning('no tray with ingredients found')
1729             self.gcode.respond_info('no tray with ingredients found')
1730             self.box_state.Tn_data['filament'] = 0
1731             self.box_save.last_cmd_tmp = self.box_save.last_cmd
1732             self.box_save.last_cmd = None
1733             error(key_filament_err % (Tnn_content['addr'], Tnn_content['num']),
                       self.gcode, self.reactor, self.print_stats.state, self.box_save)
(1734)           return
1735         logging.info('next_tnn = %s' % next_tnn)
1736         self.gcode.respond_info('next_tnn = %s' % next_tnn)
1738         self.box_save.last_cmd_tmp = self.box_save.last_cmd
1739         self.box_save.last_cmd = None
1741         if next_tnn != self.box_save.last_cmd_tmp:
1742             tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd_tmp)
1743             self.box_state.modify_Tn_data(tnn_content['addr'], 'none', 'vender', tnn_content['num'])
1745             self.box_state.update_same_material_list()
1747             for vtnn, tnn in self.box_state.get_Tnn_map().items():
1748                 if tnn == last_cmd:
1749                     self.gcode.run_script_from_command('BOX_MODIFY_TN %s=%s' % (vtnn, next_tnn))
1751         for vtnn, tnn in self.box_state.get_Tnn_map().items():
1752             if tnn == next_tnn:
1753                 self.box_save.clear_err()
1754                 self.box_save.material_auto_refill_flag = True
1755                 self.gcode.run_script_from_command(vtnn)
(1756)               return
(1757)   else:
1758         logging.warning('disable material automatic refill')
1759         self.gcode.respond_info('disable material automatic refill')
1760         self.box_state.Tn_data['filament'] = 0
```

- **D** `eventtime` is unused. 1690 tests the flag, then `last_cmd is not None`. The 1698 loop
  has no `break`: the last matching group wins, and `same_tnn_list` is that group's own list.
  1702 runs for an empty list. 1716-1717 compare the box digit and slot letter as text, so
  candidates before `last_cmd` are skipped and `last_cmd` itself is offered. 1723 retries only
  index 0. 1748 compares with the local `last_cmd`, and every `vtnn` mapped to it is remapped.
  1755 runs the first `vtnn` mapped to `next_tnn` as the whole script.
- **S** `BoxAction.material_auto_refill/off`, `/no_last_cmd` (`'disable material automatic refill'`,
  `filament` 0), `/no_group` (`'no identical supplies'`, the slot cleared, `last_cmd` `None`,
  key839), `/next_later_slot` (T1A empty, T1B loaded: vender `'none'`, `BOX_MODIFY_TN T1A=T1B`,
  `clear_err()`, `T1B` run, `material_auto_refill_flag` set), `/wrap_to_first` (last `T1B`: T1A
  skipped, T1B and T2A empty, the retry of index 0 finds T1A: `T1A` run), `/none_available`
  (four queries, key839), `/next_is_last` (the emptied slot reports loaded: no vender change, no
  remap, `T1A` run), `/last_group_wins`.
- **Context**: the stock board runs `BOX_CHECK_MATERIAL_REFILL` as the runout G-code of
  `[filament_switch_sensor filament_sensor]` with `pause_on_runout: true` (`printer.cfg:165-174`).
  The runout handler pauses, then runs that script under `run_script` inside a `try`
  (`filament_switch_sensor.py:44-62`). `check_material_refill` 1776 queues this method as its own
  reactor callback, so the T-command at 1755 runs outside that `try` and without the G-code mutex.
  The script ends in `M400`, which yields while the runout `G0 E30` runs (`toolhead.py:586-593`),
  so the callback can start before the runout script has finished.
- **WALL**: key839 (1709, 1733); `BOX_MODIFY_TN` remaps (1749); 1755 a full tool change
  (`T<n><s>`, G5 `Tn_action`) from a reactor callback.
- **Confidence**: high.

### `check_material_refill(self)` - pw `0x1872dc` (one function), lines 1764-1782

```
1764 def check_material_refill(self):
1765     if self.box_save.error == 'filament_err':
1766         addr = self.box_save.error_tnn['addr']
(1767)       if addr is None:
1768             logging.warning('[error] addr: %s' % addr)
(1769)           return
1770         self.communication_set_box_mode(addr, 'IDLE')
1772     if self.box_save.box_filament_err:
1773         if self.is_use_ending_material:
1774             self.is_use_ending_material = False
1775             self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
1776             self.reactor.register_callback(self.material_auto_refill)
(1777)       else:
1778             self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
1779             logging.warning('no auto refill')
1780         self.box_save.box_filament_err = False
```

- **S** `BoxAction.check_material_refill/filament_err_no_addr` (`'[error] addr: None'`, nothing else),
  `/filament_err_addr` (IDLE to box 1), `/box_err_ending` (`SET_FILAMENT_SENSOR
  SENSOR=filament_sensor ENABLE=0`, `material_auto_refill` queued, both flags cleared),
  `/box_err_not_ending` (`ENABLE=0`, `'no auto refill'`), `/nothing`.
- **WALL**: the IDLE frame; the runout sensor disabled; the refill queued (above).
- **Confidence**: high.

### `extrusion_all_materials(self)` - pw `0x1c989c` (one function), lines 1783-1835

```
1783 def extrusion_all_materials(self):
1784     temp = self.get_material_target_temp(self.box_save.last_cmd)
1785     if self.print_stats.state == 'paused' and self.config.has_section('gcode_macro PRINTER_PARAM') \
1786             and self.printer.lookup_object('gcode_macro PRINTER_PARAM').variables['hotend_temp']:
1787         temp = self.printer.lookup_object('gcode_macro PRINTER_PARAM').variables['hotend_temp']
1788         logging.info('hotend_temp: %s' % temp)
1789     velocity = self.get_material_max_extrusion_speed(self.box_save.last_cmd)
1790     logging.info('extrude all material, last_cmd: %s, temp: %s' % (self.box_save.last_cmd, temp))
(1791)   if velocity is None:
1792         velocity = self.boxcfg.Tn_extrude_velocity[0]
(1793)   else:
1794         velocity = velocity * 60
1795     if self.print_stats.state == 'paused' or not self.toolhead.extruder.get_heater().can_extrude:
1796         self.quickly_wait_heating(temp)
(1797)   length = 0
(1798)   break_flag = False
(1799)   while True:
1800         self.go_to_extrude_pos()
1801         ret = self.check_and_extrude(80, velocity, wait=False)
1802         wait = 80 / velocity * 60
1803         if wait > 0.5:
1804             self.reactor.pause(wait - 0.5)
1805             self.gcode.run_script_from_command('M400')
(1806)       else:
1807             self.gcode.run_script_from_command('M400')
(1808)       if ret is False:
1809             logging.warning('extrude err')
(1810)           return False
1811         self.blow()
1812         self.nozzle_clean(circle=False)
1813         length += 80
1814         if length >= self.boxcfg.max_tube_length:
1815             logging.warning('extrude more than %d' % self.boxcfg.max_tube_length)
(1816)           break
(1817)       if break_flag:
(1818)           break
1819         if self.get_filament_sensor_detect() is False:
(1820)           break_flag = True
1821     self.set_cool_temp()
1822     if self.box_save.last_cmd:
1823         Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
1824         self.communication_set_box_mode(Tnn_content['addr'], 'IDLE')
(1825)   return True
```

- **D** 1804 passes `wait - 0.5` (`FUN_001c6948`, the float-constant subtract) to `reactor.pause`,
  which takes an absolute time: stock `reactor.py:222-241` sets a timer at that time, already
  past, so the pause returns at once and the `M400` does the waiting.
- **S** `BoxAction.extrusion_all_materials/sensor_drops` (three 80 mm passes: the sensor clears on the
  second, one more pass, then `set_cool_temp()` and IDLE), `/no_sensor_full_length` (38 passes,
  `'extrude more than 3000'`), `/extrude_false` (`False` after that pass's wait and `M400`, no
  cooling, no IDLE), `/extrude_none` (`None` is not `False`: on), `/database_speed` (10 mm/s:
  `F600`, `reactor.pause(7.5)`), `/fast` (200 mm/s: wait 0.4 s, `M400` only), `/speed_zero`
  (`ZeroDivisionError` after the first extrusion), `/paused_macro` (the board's `PRINTER_PARAM`
  `hotend_temp` 230 used and heated to), `/paused_macro_zero` (the board default 0,
  `gcode_macro.cfg:17`: the material temperature), `/cold` (heats first), `/no_last_cmd` (no
  IDLE). Every pass logs `reactor.pause(12.83..)` with the default 360 mm/min.
- **WALL**: per pass `go_to_extrude_pos()`, an 80 mm extrusion, `M400`, `blow()`,
  `nozzle_clean(circle=False)`; up to `max_tube_length` (3000: 38 passes, 3040 mm); with no
  sensor object `get_filament_sensor_detect()` is `True`, so the loop always runs to the limit.
- **Confidence**: high.

### `check_printing_used_material(self, addr, num)` - pw `0x1863e0`, impl `0x1827f8`, lines 1836-1874

```
1836 def check_printing_used_material(self, addr, num):
1837     gcode_used_tnn = self.get_gcode_used_tnn()
1838     for vtnn, tnn in gcode_used_tnn.items():
1839         tnn_content = self.box_state.get_Tnn_content(tnn)
1840         if tnn_content['addr'] == addr and tnn_content['num'] == num:
1841             logging.info('vtnn = %s, tnn = %s, addr = %s, num = %s' % (vtnn, tnn, addr, num))
(1842)           return True
1844         base_addr = tnn_content.get('addr')
1845         base_num = tnn_content.get('num')
1847         f_type = self.box_state.get_tn_save_data(base_addr, 'material_type', base_num)
1848         f_color = self.box_state.get_tn_save_data(base_addr, 'color_value', base_num)
1850         if f_type != 'unknown' and f_color != 'unknown':
1851             logging.info(
1852                 f'check_printing_used_material | vtnn: {vtnn}'
1853                 f' | Base(type:{f_type}, color:{f_color})')
1856             current_update_tnn = f'T{addr - BoxProtol.START_ADDR + 1}{num}'
1857             update_tnn_content = self.box_state.get_Tnn_content(current_update_tnn)
1859             if update_tnn_content:
1860                 update_addr = update_tnn_content.get('addr')
1861                 update_num = update_tnn_content.get('num')
1863                 update_f_type = self.box_state.get_tn_save_data(update_addr, 'material_type', update_num)
1864                 update_f_color = self.box_state.get_tn_save_data(update_addr, 'color_value', update_num)
1866                 logging.info(
1867                     f'check_printing_used_material | tnn: {current_update_tnn}'
1868                     f' | Base(type:{f_type}, color:{f_color}) -> Update(type:{update_f_type}, color:{update_f_color})')
1871                 if f_type == update_f_type and f_color == update_f_color:
1872                     logging.info(f'check_printing_used_material | Matched! addr: {addr}, num: {num}, type: {f_type}, color: {f_color}')
(1873)                   return True
```

- **S** `BoxAction.check_printing_used_material/direct` (`True`), `/saved_match` (T1A's saved type and
  colour equal T2B's: `True`), `/saved_differ`, `/unknown_skipped`, `/none_used` (`None`, never
  `False`), `/never_saved` (two slots with the saved `'-1'`/`'-1'` match: `True`).
- **Confidence**: high.

### `get_gcode_used_tnn(self)` - pw `0x1827f0` (one function), lines 1875-1892

```
1875 def get_gcode_used_tnn(self):
1876     sdcard = self.printer.lookup_object('virtual_sdcard')
1877     default_filament_colour = sdcard.gcode_metadata.get('metadata').get('default_filament_colour', None)
1878     logging.info('default_filament_colour: %s' % default_filament_colour)
1879     ret = {}
(1880)   if default_filament_colour is None:
1881         logging.warning('do not clear the content')
(1882)   else:
1883         if default_filament_colour:
1884             for n in range(len(default_filament_colour)):
1885                 if default_filament_colour[n]:
1886                     tn = 'T%d' % n
1887                     vtnn = self.box_state.Tn_map[tn]
1888                     tnn = self.box_state.Tnn_map[vtnn]
1889                     ret[vtnn] = tnn
1890     logging.info('ret: %s' % ret)
(1891)   return ret
```

- **S** `BoxAction.get_gcode_used_tnn/colours` (`['#FFF', '', '#000']`: `{'T1A': 'T1A', 'T1C':
  'T1C'}`), `/remapped` (`Tnn_map` followed), `/key_missing` (`'do not clear the content'`,
  `{}`), `/empty`, `/no_file` (`AttributeError`), `/seventeen` (`KeyError: 'T16'`).
- **Confidence**: high.

### `z_move(self)` - impl `0x1ca0dc`, lines 2197-2203

```
2197 def z_move(self):
2198     act_z = self.toolhead.get_position()[2]
2199     if act_z is not None and act_z < 50.0:
2200         self.box_save.move_z = 50.0 - act_z
2201         self.gcode.run_script_from_command('G91')
2202         self.gcode.run_script_from_command('G0 Z%.2f F600' % self.box_save.move_z)
2203         self.gcode.run_script_from_command('G90')
```

- **D** `BoxAction_z_move@0x1ca0dc`: the `None` test is an identity test that reports no line,
  so its source form (`is not None and` on 2199, or a separate test) is open; the behaviour is
  not. 2200 is a float-constant subtraction (`50.0 - act_z`).
- **S** `BoxAction.z_move/z_10` (`move_z = 40.0`, `G91`, `G0 Z40.00 F600`, `G90`: Z rises to
  50), `/z_49_9` (`0.10`), `/z_50`, `/z_60` (nothing), `/z_negative` (`55.0`), `/z_none`
  (nothing), `/g0_raises` (`move_z = 40.0` is stored before the `G0`, which raises: relative
  mode stays on and `move_z` holds a lift that never happened).
- **WALL**: 2201-2203 whenever `act_z < 50`.
- **Confidence**: high.

### `check_same_box(self, tnn)` - pw `0x3c124`, impl `0x3bdd8`, lines 2234-(2240)

```
2234 def check_same_box(self, tnn):
2235     if self.box_save.last_cmd is None:
(2236)       return True
2238     if tnn[BOX_NUM_POS] == self.box_save.last_cmd[BOX_NUM_POS]:
(2239)       return True
(2240)   return False
```

- **D** dead in `1.1.7.0`: `n_check_same_box` occurs only in its own function and `_module.c`; the
  string occurs in no other `extras/*.so` and no stock `.py`.
- **S** `BoxAction.check_same_box/no_last`, `/same_box` (`True`), `/other_box` (`False`), `/last_empty`
  (`IndexError`).
- **Confidence**: high.

### `z_restore(self)` - impl `0x1477a0`, lines 2501-2510

```
2501 def z_restore(self):
2502     max_accel = self.toolhead.get_max_accel()
2503     self.gcode.run_script_from_command('M204 S1000')
2504     if self.box_save.move_z:
2505         self.gcode.run_script_from_command('G91')
2506         self.gcode.run_script_from_command('SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=z_safe_pause VALUE=0')
2507         self.gcode.run_script_from_command('G0 Z-%.2f F600' % self.box_save.move_z)
2508         self.gcode.run_script_from_command('G90')
2509         self.box_save.move_z = 0.0
2510     self.gcode.run_script_from_command('M204 S%s' % max_accel)
```

- **S** `BoxAction.z_restore/after_down` (`G0 Z-0.50 F600`, `move_z = 0.0`, `M204 S5000`),
  `/after_move` (`G0 Z-40.00 F600`), `/nothing_saved` (only the two `M204`), `/g0_raises`
  (relative mode, `M204 S1000` and `move_z` stay).
- **WALL**: 2503 and 2510 change the acceleration limit; 2505-2508 lower Z by `move_z`.
- **Confidence**: high.

### `z_down(self)` - impl `0x144ff0`, lines 2512-2536

```
2512 def z_down(self):
2513     max_accel = self.toolhead.get_max_accel()
2514     self.gcode.run_script_from_command('M204 S1000')
2515     act_z = self.toolhead.get_position()[2]
2516     z_max = self.config.getsection('stepper_z').getfloat('position_max')
2517     if 'z' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
(2518)       return
2519     if self.toolhead.extruder.get_heater().can_extrude:
2520         ret = self.check_and_extrude(-1, 180, wait=False)
(2521)       if ret is False:
2522             logging.warning('extrude err')
2523             self.box_state.clear_e_err()
2525         ret = self.check_and_extrude(-2, 360, wait=False)
(2526)       if ret is False:
2527             logging.warning('extrude err')
2528             self.box_state.clear_e_err()
2529     if z_max - act_z > 0.5:
2530         self.gcode.run_script_from_command('G91')
2531         self.gcode.run_script_from_command('SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=z_safe_pause VALUE=0.5')
2532         self.gcode.run_script_from_command('G0 Z0.5 F600')
2533         self.gcode.run_script_from_command('G90')
2534         self.box_save.move_z = 0.5
2535     self.gcode.run_script_from_command('M204 S%s' % max_accel)
2536     self.gcode.run_script_from_command('M400')
```

- **D** `BoxAction_z_down`: 2517 reads `homed_axes` from `toolhead.get_status(reactor.monotonic())`
  and tests `'z' not in` (`Contains(.., 3)` in `final_c`); true returns `None` at once, so a Z that
  is not homed ends the method after 2514 (S below), and the rest sits at function level. 2529 is `>` against `float_0_5`.
- **S** `BoxAction.z_down/plain` (two `check_and_extrude(-n, v, wait=False)` retracts, the lift,
  `move_z = 0.5`, `M204 S5000`, `M400`), `/near_max` and `/at_max_minus_half` (no lift: the
  margin must exceed 0.5), `/z_not_homed` (returns after `M204 S1000`, which stays in force),
  `/cannot_extrude` (no retract, still the lift), `/first_check_false` and `/both_checks_false`
  (`extrude err` warning, `clear_e_err`, the flow goes on), `/checks_none` (no warning: 2521 and
  2526 report no line, an identity test with `False`), `/check_raises` (`M204 S1000`
  stays), `/g0_raises` (relative mode and `M204 S1000` stay, `move_z` is not set).
- **WALL**: 2514 and 2535 the acceleration limit; 2520 and 2525 extruder retracts (through
  `check_and_extrude`, in this file); 2530-2533 a 0.5 mm Z lift with the macro variable
  `z_safe_pause`.
- **Confidence**: high.

### `move_to_cut(self)` - pw `0x144fe8`, impl `0x13c558`, lines 2538-2652

```
2538 def move_to_cut(self):
2539     extrude_velocity = self.get_material_max_extrusion_speed(type=self.remain_material.type)
(2540)   if extrude_velocity is None:
2541         extrude_velocity = self.boxcfg.Tn_extrude_velocity[0]
(2542)   else:
2543         extrude_velocity = extrude_velocity * 60
(2544)
2545     if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
2546         self.gcode.run_script_from_command('G28 X Y')
2547         self.gcode.run_script_from_command('BED_MESH_CLEAR')
2548     if self.get_filament_sensor_detect() is False:
(2549)       return True
2550     if self.boxcfg.has_extrude_pos != 1:
(2551)
2552         self.z_move()
(2553)
2554         self.gcode.run_script_from_command('G90')
2555         self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
2556             self.boxcfg.pre_cut_pos_x, self.boxcfg.cut_velocity))
2557         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2558             self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
(2559)
2560     if self.toolhead.extruder.get_heater().can_extrude:
2561         ret = self.check_and_extrude(-2, 360, wait=False)
(2562)       if ret is False:
2563             logging.warning('extrude err')
2564             self.box_state.clear_e_err()
(2565)
2566     self.gcode.run_script_from_command('G90')
2567     self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
2568         self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
2569     self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
2570         self.boxcfg.pre_cut_pos_x, self.boxcfg.cut_velocity))
(2571)
2572     if self.cut.switch_pin:
2573         if self.cut.state() is False:
2574             error(key_cutter_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(2575)           return False
2576     self.gcode.run_script_from_command('M400')
2577     max_accel = self.toolhead.get_max_accel()
2578     max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
2579     self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=25000')
2580     self.set_flushing_sign()
(2581)
2582     if self.cut.switch_pin:
2583         for cut_cycle_index in range(3):
(2584)
2585             self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2586                 self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity * 0.3))
2587             self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=3000 ACCEL_TO_DECEL=3000')
2588             self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2589                 self.boxcfg.cut_pos_x, self.boxcfg.cut_pos_y, self.boxcfg.cut_velocity))
2590             self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2591                 self.boxcfg.cut_pos_x + self.boxcfg.cut_push_rod, self.boxcfg.pre_cut_pos_y,
                     self.boxcfg.cut_velocity * 0.3))
2592             self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=25000')
(2593-2594)
2595             self.gcode.run_script_from_command('M400')
2596             if cut_cycle_index == 0 and self.toolhead.extruder.get_heater().can_extrude:
2597                 ret = self.check_and_extrude(-2, 360)
(2598)               if ret is False:
2599                     logging.warning('extrude err')
(2600)                   return False
(2601)
2602             if self.cut.cut_present:
2603                 self.gcode.respond_info('[box] cut to return OK')
(2604)               break
(2605-2607)      cycle_time = 0
(2605-2607)      for _ in range(3):
2608                 self.reactor.pause(self.reactor.monotonic() + 1)
2609                 if self.cut.cut_present:
(2610)                   break
2611                 cycle_time += 1
2612             if cycle_time < 3:
2613                 self.gcode.respond_info('[box] cut to return_3 OK')
(2614)               break
2615             if self.cut.cut_present:
(2616)               break
2617             self.cut.cut_return_failed += 1
2618             self.gcode.respond_info('cut to return failed index: %d' % self.cut.cut_return_failed)
2619             cut_cycle_index += 1
2620         self.reset_flushing_sign()
2621         if cut_cycle_index >= 3:
2622             self.gcode.respond_info('[box] cut to return failed')
(2623)           cut_cycle_index = 0
(2624-2625)
2626         if self.cut.state() is False:
2627             error(key_cut_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(2628)           return False
(2629)
2630         if self.toolhead.extruder.get_heater().can_extrude:
2631             ret = self.check_and_extrude(7, extrude_velocity, wait=False)
(2632)           if ret is False:
2633                 logging.warning('extrude err')
(2634)               return False
2635             ret = self.check_and_extrude(-7, 300, wait=False)
(2636)           if ret is False:
2637                 logging.warning('extrude err')
(2638)               return False
(2639)   else:
(2640)       for i in range(3):
2641             self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2642                 self.boxcfg.cut_pos_x, self.boxcfg.cut_pos_y, self.boxcfg.cut_velocity))
2643             self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2644                 self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
2645         self.gcode.run_script_from_command('M400')
2646         if self.toolhead.extruder.get_heater().can_extrude:
2647             self.gcode.run_script_from_command('G91')
2648             self.gcode.run_script_from_command('G0 E-2 F600')
2649             self.gcode.run_script_from_command('G90')
2650         self.gcode.run_script_from_command('M400')
2651     self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel, max_accel_to_decel))
(2652)   return True
```

- **D** `BoxAction_move_to_cut@0x13c558`: the `G28 X Y` call shows twice in D (Cython's
  bound-method fast path, one call); its guard tests only `'x'`. 2548, 2562, 2573, 2598, 2626,
  2632 and 2636 are identity tests with `False`.
- **S** `BoxAction.move_to_cut/homed_no_filament` (`True`, nothing sent), `/x_unhomed_no_filament`
  and `/nothing_homed_no_filament` (`G28 X Y`, `BED_MESH_CLEAR`, then `True`: the homing runs
  before the filament test), `/y_unhomed_no_filament` (no `G28` although Y is not homed),
  `/no_switch_pin` (retract, travel to the pre-cut position, `SET_VELOCITY_LIMIT ACCEL=5000
  ACCEL_TO_DECEL=25000`, `SET_LIMITS`, three strokes to `cut_pos_x` -6.5 and back to 10,
  `G91`, `G0 E-2 F600`, `G90`, the saved velocity limit restored, `True`: `SET_LIMITS` stays in
  force), `_speed_unknown`, `_cannot_extrude` (no `G0 E-2`), `_no_extrude_pos` (`z_move()` and a
  pre-cut travel first), `_retract_false` (continues), `/switch_present` (one stroke at 30 % speed
  and `ACCEL=3000`, retract, `[box] cut to return OK`, `RESTORE_LIMITS`, `check_and_extrude(7,
  1200.0)` and `(-7, 300)`, restore, `True`), `/switch_absent_before` (key856, `False`, nothing
  moved), `/switch_cycles_fail` (three strokes with three 1 s waits each, `RESTORE_LIMITS`,
  key841, `False`: the velocity limit is not restored), `/switch_cycles_fail_state_true`
  (`True`), `/switch_first_retract_false` (`False` with neither `RESTORE_LIMITS` nor the velocity
  restore), `/switch_push_false`, `/switch_pull_false` (`RESTORE_LIMITS`, no velocity restore,
  `False`).
- **Return set**: `True` with no filament at the extruder sensor, on the no-switch arm, and after
  a completed cut; `False` after key856, key841, or a failed retract, push or pull.
- **WALL**: the `G28 X Y` site; `z_move()` (`has_extrude_pos != 1`); the travel and the three
  cut strokes; `SET_VELOCITY_LIMIT` and `SET_LIMITS`/`RESTORE_LIMITS`; the extruder moves
  (`check_and_extrude`, `G0 E-2`); key856 and key841. Left in force: `SET_LIMITS` on the
  no-switch arm, the cut velocity limit after any `False` past 2579, both after a failed
  cycle-0 retract.
- **Confidence**: high.

### `cut_hall_find_test(self)` - pw `0x13c550`, impl `0x13a3f8`, lines 2653-2686

```
2653 def cut_hall_find_test(self):
2654     max_accel = self.toolhead.get_max_accel()
2655     max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
2656     self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=500 ACCEL_TO_DECEL=300')
(2657)
2658     if self.cut.switch_pin:
2659         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2660             self.boxcfg.cut_pos_x, self.boxcfg.cut_pos_y, self.boxcfg.cut_velocity))
2661         self.gcode.run_script_from_command('M400')
(2662)
2663         if self.cut.cut_present:
2664             self.cut.cut_return_failed += 1
2665             self.gcode.respond_info('cut to return failed index: %d' % self.cut.cut_return_failed)
(2666)       else:
2667             self.cut.cut_succeed_num += 1
2668             self.gcode.respond_info('self.cut_succeed_num: %d' % self.cut.cut_succeed_num)
(2669)
2670         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2671             self.boxcfg.pre_cut_pos_x, self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
2672         self.gcode.run_script_from_command('M400')
(2673)
2674         if self.cut.cut_present:
2675             self.cut.cut_succeed_num += 1
2676             self.gcode.respond_info('self.release_succeed_num: %d' % self.cut.cut_release_succeed)
(2677)       else:
2678             self.cut.cut_return_failed += 1
2679             self.gcode.respond_info('cself.release_failed_num: %d' % self.cut.cut_release_failed)
(2680)
2681         self.gcode.run_script_from_command('G0 X100 Y%.2f F%.2f' % (
2682             self.boxcfg.pre_cut_pos_y, self.boxcfg.cut_velocity))
(2683)
2684         self.gcode.run_script_from_command('M400')
2685     self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel, max_accel_to_decel))
```

- **S** `BoxAction.cut_hall_find_test/no_switch_pin` (only the two `SET_VELOCITY_LIMIT`),
  `/present`, `/absent` (to the cut position, the pre-cut position and `X100`; the messages
  print `cut_release_succeed` and `cut_release_failed`, which never change, while 2675 and 2678
  count `cut_succeed_num` and `cut_return_failed`). No homing test.
- **WALL**: the three moves and the velocity limits (500/300 for the test).
- **Confidence**: high.

### `cut_hall_find_zero(self)` - pw `0x13a3f0` (one function), lines 2687-2708

```
2687 def cut_hall_find_zero(self):
2689     if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
2690         self.gcode.run_script_from_command('G28 X Y')
2691     self.gcode.run_script_from_command('G1 Y20 F6000')
2692     self.gcode.run_script_from_command('G1 X-3 F6000')
2693     self.cut.cut_hall_move = 0
(2694-2695) for i in range(50):
2696         if self.cut.state() is False:
2697             self.cut.cut_hall_move += -4
2698             self.gcode.respond_info('self.cut.cut_hall_move111: %f' % self.cut.cut_hall_move)
(2699)           break
(2700)
2701         self.gcode.run_script_from_command('G91')
2702         self.gcode.run_script_from_command('G1 x-0.1 F600')
2703         self.gcode.run_script_from_command('G90')
2704         self.gcode.run_script_from_command('M400')
2705         self.cut.cut_hall_move += -0.1
(2706)
2707     logging.info('self.boxcfg.cut_pos_x: %f' % self.boxcfg.cut_pos_x)
```

- **S** `BoxAction.cut_hall_find_zero/x_unhomed_released_at_once` (`G28 X Y`, `G1 Y20`,
  `G1 X-3`, released at once: `cut_hall_move` -4), `/y_unhomed_released_after_3` (no `G28`; three
  steps of `G91`, `G1 x-0.1 F600`, `G90`, `M400`), `/never_released` (50 steps: X from -3 to -8,
  `cut_hall_move` -5).
- **Bound**: the loop stops at 50 steps or at the first `cut.state()` that reads `False`. On
  this board `stepper_x.position_min` is `cut_pos_x` (-6.5, G2), so without an earlier
  `SET_LIMITS` in force the 36th step's `G1` ends past the limit, stock kinematics raise
  (`kinematics/corexy.py:158-166`) and relative mode stays on (as in the index, "Settled across groups", 1). With
  `SET_LIMITS` in force the limit is the config's -10 and all 50 steps fit.
- **WALL**: the `G28 X Y` site (`'x'` only); `G1 Y20`, `G1 X-3`; up to 50 X steps of 0.1 mm.
- **Confidence**: high for the steps; the raise past the limit is stock kinematics, not S.

### `go_to_extrude_pos(self)` - pw `0x138fbc`, impl `0x1375e8`, lines 2709-2732

```
2709 def go_to_extrude_pos(self):
2711     if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
2712         self.gcode.run_script_from_command('G28 X Y')
2713         self.gcode.run_script_from_command('BED_MESH_CLEAR')
2714     self.set_flushing_sign()
(2715)
2716     y_pos = self.toolhead.get_position()[1]
2717     self.gcode.run_script_from_command('G90')
2718     if y_pos <= self.boxcfg.safe_pos_y:
2719         self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
2720             self.boxcfg.safe_pos_y, 24000))
2721         self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
2722             self.boxcfg.clean_left_pos_x + 4, 24000))
(2723)   else:
2724         self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
2725             self.boxcfg.clean_left_pos_x, self.boxcfg.clean_velocity))
2726     self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
2727         self.boxcfg.clean_left_pos_y, self.boxcfg.clean_velocity))
2728     self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2729         self.boxcfg.clean_left_pos_x, self.boxcfg.extrude_pos_y, self.boxcfg.clean_velocity))
2730     self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
2731         self.boxcfg.extrude_pos_x, self.boxcfg.extrude_pos_y, self.boxcfg.clean_velocity))
```

- **S** `BoxAction.go_to_extrude_pos/homed_y_beyond_safe` (`SET_LIMITS`, `G90`, X to 135,
  Y to 378, then X 133), `/homed_y_within_safe` (first Y to `safe_pos_y` 345 and X 139 at
  24000), `/x_unhomed` (`G28 X Y`, `BED_MESH_CLEAR` first), `/y_unhomed` (no `G28`; the Y
  moves then meet stock's `Must home axis first`). `SET_LIMITS` stays in force on return.
- **WALL**: the `G28 X Y` site (`'x'` only); `SET_LIMITS`; the travel to the extrude position.
- **Confidence**: high.

### `blow(self)` - entry `0x1375e0` -> body `0x136f18`, lines 2733-2738

```
2733 def blow(self):
2734     fan0_value = self.box_save.output_pin_fan0.last_value * self.box_save.output_pin_fan0.scale
2735     self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=255')
2736     self.gcode.run_script_from_command('G4 P5000')
2737     self.gcode.run_script_from_command('M400')
2738     self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=%.2f' % fan0_value)
```

- **S** `BoxAction.blow/plain` (`SET_PIN PIN=fan0 VALUE=255`, `G4 P5000`, `M400`, `SET_PIN PIN=fan0
  VALUE=127.50`), `/no_fan0` (`AttributeError`, nothing sent).
- **WALL**: the part fan at full for 5 s, then the value read at entry. No gate.
- **Confidence**: high.

### `quickly_wait_heating(self, set_temp)` - pw `0x135e24`, impl `0x134e9c`, lines 2760-2772

```
2760 def quickly_wait_heating(self, set_temp):
2761     self.gcode.run_script_from_command('M104 S%.2f' % set_temp)
2762     target_temp = self.toolhead.extruder.get_heater().target_temp
(2763)   while True:
2764         if self.is_shutdown:
(2765)           return
2766         cur_temp = self.toolhead.extruder.get_heater().smoothed_temp
2767         if target_temp - 10 <= cur_temp <= target_temp + 10 and self.toolhead.extruder.get_heater().can_extrude:
(2768)           break
2769         self.reactor.pause(self.reactor.monotonic() + 0.5)
2770     self.gcode.run_script_from_command('G91')
2771     self.gcode.run_script_from_command('G0 E0.01 F60')
2772     self.gcode.run_script_from_command('G90')
```

- **D** `BoxAction.quickly_wait_heating.c`: the 2769 pause jumps back to the 2764 head
  (`LAB_001350f0`) with no counter; `is_shutdown` true goes to the return (`LAB_00135138`) past
  2770-2772. 2767 is a chained `<=`, then a fresh `get_heater().can_extrude`. `target_temp` is
  read once, after the `M104`. 2770-2772 follow 2769 in line order, so they sit after the loop
  (question U5 settled).
- **S** `BoxAction.quickly_wait_heating/in_band` (`M104 S220.00`, `G91`, `G0 E0.01 F60`, `G90`),
  `/heating` and `/cooling` (one `reactor.pause(100.5)` at 25 and 300, out at 215 and 229),
  `/below_min_extrude_temp` (target 150: within the band but `can_extrude` false, five pauses
  until `is_shutdown` is set, nothing after the `M104`), `/shut_down` (`M104` only).
- **Exits**: the band with `can_extrude` (stock `heaters.py:126`: `smoothed_temp >=
  min_extrude_temp`, 170 by default, `heaters.py:34-35`; the board's `[extruder]` sets none), or
  `is_shutdown`. A target below 160 never meets both, so the loop runs until shutdown. The
  shipped material databases hold nozzle temperatures 210 to 310 (`/etc/sysConfig/defData/material/*.json`).
- **WALL**: 2761 `M104 S<set_temp>`, 2769 a 0.5 s wait per pass with no bound, 2770-2772 a
  0.01 mm extrusion between `G91` and `G90` once in the band.
- **Confidence**: high.

### `Tn_Extrude(self, extrude, velocity, temp, max_temp=None, percent=None, tnn=None)` - pw `0x123808`, impl `0x11c060`, lines 3051-3148

```
3051 def Tn_Extrude(self, extrude, velocity, temp, max_temp=None, percent=None, tnn=None):
3052     self.quickly_wait_heating(temp)
3053     self.gcode.run_script_from_command('G91')
3054     Tnn_content = self.box_state.get_Tnn_content(tnn) if tnn != None else None
3056     logging.info('extrude = %s, velocity: %s, temp: %s, percent: %s, tnn: %s' % (extrude, velocity, temp, percent, tnn))
3057     if percent is None or len(percent) == 1:
3058         coefficient = 1 if percent is None else percent[0]
3059         if tnn is None or extrude < 0:
3061             ret = self.check_and_extrude(extrude * coefficient, velocity[0])
(3062)           if ret is False:
3063                 logging.warning('extrude err')
(3064)               return False
(3065)       else:
(3066)           diff = 0
3067             ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
(3068)           if ret is False:
(3069)               return False
3070             last_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
3071             remain_length = extrude * coefficient
3072             length = []
3073             self.cal_flush_list(extrude * coefficient, length)
3074             logging.info('length: %s' % length)
3075             for i in range(len(length)):
3079                 if i > 0 and i == len(length) - 1:
3080                     ret = self.check_flush_temp_and_extrude(length[i], self.boxcfg.max_temp_flush_times, temp, max_temp, velocity, max_temp_flush=True)
(3081)               else:
3082                     ret = self.check_flush_temp_and_extrude(length[i], i, temp, max_temp, velocity, max_temp_flush=True)
(3084)               if ret is False:
(3085)                   return False
3087                 ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
(3088)               if ret is False:
(3089)                   return False
3090                 current_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
3091                 diff += current_measuring_wheel - last_measuring_wheel
3092                 logging.info('last_measuring_wheel = %s, current_measuring_wheel = %s, diff = %s' % (last_measuring_wheel, current_measuring_wheel, diff))
(3093)               last_measuring_wheel = current_measuring_wheel
3094                 self.blow()
3095                 if self.box_save.error is not None:
3096                     logging.warning('error: %s' % self.box_save.error)
(3097)                   return False
3098                 if i != len(length) - 1:
3099                     self.nozzle_clean(circle=False)
(3100)               else:
3101                     self.nozzle_clean()
3102             if abs(diff) < abs(self.boxcfg.diff_length):
3104                 error(key_nozzle_blocked_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3105)               return False
(3106)   else:
3107         if Tnn_content != None:
3108             ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
(3109)           if ret is False:
(3110)               return False
3111             last_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
(3112)           remain_length = 0
3113             for i in range(len(percent)):
3114                 ret = self.check_and_extrude(extrude * percent[i], velocity[i])
(3115)               if ret is False:
3116                     logging.warning('extrude err')
(3117)                   return False
3118                 remain_length += extrude * percent[i]
3119                 if remain_length >= 2 * self.boxcfg.buffer_empty_len:
3120                     ret = self.communication_measuring_wheel(Tnn_content['addr'], 'GET')
(3121)                   if ret is False:
(3122)                       return False
3123                     current_measuring_wheel = self.box_state.get_Tn_data(Tnn_content['addr'], 'measuring_wheel')
3124                     diff = current_measuring_wheel - last_measuring_wheel
3125                     logging.info('last_measuring_wheel = %s, current_measuring_wheel = %s, diff = %s' % (last_measuring_wheel, current_measuring_wheel, diff))
(3126)                   last_measuring_wheel = current_measuring_wheel
(3127)                   remain_length = 0
3128                     if abs(diff) < abs(self.boxcfg.diff_length):
3130                         error(key_nozzle_blocked_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3131)                       return False
3132                 self.blow()
3134                 self.nozzle_clean()
3135                 self.go_to_extrude_pos()
(3136)       else:
3137             for i in range(len(percent)):
3138                 ret = self.check_and_extrude(extrude * percent[i], velocity[i])
(3139)               if ret is False:
3140                     logging.warning('extrude err')
(3141)                   return False
3142                 self.blow()
3144                 self.nozzle_clean()
3145                 self.go_to_extrude_pos()
(3146)   return True
```

- **D** 3053 is the only G-code of its own: `G91`, and no `G90` anywhere in the method. Every
  `ret is False` is an identity test. 3091 accumulates (`+=`), 3124 does not. 3102 and 3128 take
  `abs()` of both sides; `diff_length` defaults to `-10`. The 3113 loop runs `blow`,
  `nozzle_clean` and `go_to_extrude_pos` on every entry, not only after a wheel check.
- **S** `BoxAction.Tn_Extrude/single_no_tnn` (`check_and_extrude(140, 360)`, `True`),
  `/single_no_tnn_false`, `/single_percent_one` (`70.0`), `/single_retract_tnn` (`extrude < 0`
  with a slot: the plain path); `/measuring` (board segments `[90, 70]`, the last at index
  `max_temp_flush_times` 3, wheel 0, 80, 150, cumulative `diff` 150, `True`),
  `/measuring_blocked` (`diff` 6: key845, `False`), `/measuring_wheel_false`,
  `/measuring_wheel_unread` (the init text `'None'`: `TypeError` after the first segment),
  `/measuring_flush_false`, `/measuring_error_set` (`box_save.error` set: `False` after the
  segment); `/multi_tnn` (a wheel check at 70 mm, threshold `2 * buffer_empty_len` = 60),
  `/multi_tnn_blocked` (key845), `/multi_tnn_wheel_false`, `/multi_no_tnn`, `/multi_no_tnn_false`;
  `/percent_empty`, `/percent_empty_tnn` (`True` after `G91` alone);
  `/single_extrude_err_real_check` (the real `check_and_extrude` with `extrude_err` set returns
  `False` before any G-code).
- **Relative mode at return** (question U9): the callees end in `G90` (`check_and_extrude`,
  `check_speed_and_extrude`'s script, `nozzle_clean`), so the mode is absolute only after one of
  them sent G-code. Returns with `G91` still in force: a wheel GET `False` before any extrusion
  (3069, 3110), `percent` empty, `extrude_err` set at entry (the extrusion helpers return `False`
  without G-code), and every exception after 3053 (an unknown `tnn` at 3054, the unread wheel).
- **WALL**: the heat-up, `G91`, then per path the extruder moves through the callees, the fan,
  the wipes, `go_to_extrude_pos` (multi-percent paths) and key845.
- **Confidence**: high.

### `nozzle_clean(self, circle=True)` - pw `0x11bea4`, impl `0x118eec`, lines 3149-3184

```
3149 def nozzle_clean(self, circle=True):
3150     clean_offset_pos = self.reactor.monotonic() % 3
3151     self.gcode.respond_info('temp_pos:%s' % str(clean_offset_pos))
3152     if circle:
3153         self.set_flushing_sign()
3154     self.gcode.run_script_from_command('G90')
3155     max_accel = self.toolhead.get_max_accel()
3156     max_accel_to_decel = self.toolhead.get_max_accel_to_decel()
3157     self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=5000')
3158     y_pos = self.toolhead.get_position()[1]
3159     if y_pos < self.boxcfg.safe_pos_y:
3160         self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (self.boxcfg.clean_right_pos_x, self.boxcfg.clean_velocity))
3161         self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (self.boxcfg.safe_pos_y, self.boxcfg.clean_velocity))
3162     self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (self.boxcfg.clean_pos_right, self.boxcfg.clean_velocity))
3163     self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (self.boxcfg.clean_left_pos_x, self.boxcfg.clean_velocity))
3164     if circle:
3165         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F12000' % (self.boxcfg.clean_pos_left + clean_offset_pos, self.boxcfg.clean_pos_middle_y))
3166         self.gcode.run_script_from_command('G2 I4 J0 P1 F10000')
3167         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F10000' % (self.boxcfg.clean_pos_right - clean_offset_pos, self.boxcfg.clean_pos_middle_y))
3168         self.gcode.run_script_from_command('G3 I-4 J0 P1 F10000')
3169     for i in range(3):
3170         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
3171             self.boxcfg.clean_right_pos_x, self.boxcfg.clean_right_pos_y, self.boxcfg.clean_velocity))
3172         self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (
3173             self.boxcfg.extrude_pos_x, self.boxcfg.clean_left_pos_y, self.boxcfg.clean_velocity))
3174     if circle:
3175         self.gcode.run_script_from_command('G0 X%.2f F%.2f' % (
3176             self.boxcfg.clean_right_pos_x, self.boxcfg.clean_velocity))
3177         self.gcode.run_script_from_command('G0 Y%.2f F%.2f' % (
3178             self.boxcfg.safe_pos_y, self.boxcfg.clean_velocity))
3179     self.gcode.run_script_from_command('M400')
3180     self.gcode.run_script_from_command('SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f' % (max_accel, max_accel_to_decel))
3181     if circle:
3182         self.reset_flushing_sign()
```

- **S** `BoxAction.nozzle_clean/circle_y_beyond_safe` (`SET_LIMITS`, `ACCEL=5000`, the wipe
  with `G2`/`G3` circles offset by `reactor.monotonic() % 3`, three wipes, back to
  `safe_pos_y`, the limit restored, `RESTORE_LIMITS`), `/no_circle_y_within_safe`, `/no_circle`
  (`circle=False`: no `SET_LIMITS`, no circles). No homing test.
- **WALL**: every move listed, the velocity limits, `SET_LIMITS`/`RESTORE_LIMITS` (circle only).
- **Confidence**: high.

### `move_to_safe_pos(self)` - entry `0x118ee4` -> body `0x1184e0`, lines 3185-3193

```
3185 def move_to_safe_pos(self):
3186     if 'xy' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
(3187)       return
3188     self.gcode.run_script_from_command('G90')
3189     self.gcode.run_script_from_command('G0 Y%.2f F%.2f'
3190                                        % (self.boxcfg.safe_pos_y, self.boxcfg.clean_velocity))
3191     self.gcode.run_script_from_command('G0 X%.2f F%.2f'
3192                                        % (self.boxcfg.safe_pos_x, self.boxcfg.clean_velocity))
3193     self.reset_flushing_sign()
```

- **S** `BoxAction.move_to_safe_pos/homed` (`G90`, `G0 Y345.00 F12000.00`, `G0 X225.00 F12000.00`,
  `M400`, `RESTORE_LIMITS`, `M400`), `/x_only` (`'xz'`: nothing).
- **WALL**: 3188-3193 with `'xy'` in `homed_axes` (a substring test): Y first, then X, absolute;
  the travel limits restored.
- **Confidence**: high.

### `get_filament_sensor_detect(self)` - pw `0x1184d8`, impl `0x117fdc`, lines 3195-(3203)

```
3195 def get_filament_sensor_detect(self):
3196     if self.filament_switch_sensor is None:
(3197)       return True
3198     if self.filament_switch_sensor.runout_helper.filament_present == 1:
3199         logging.info('filament_sensor true')
(3200)       return True
(3201)   else:
3202         logging.info('filament_sensor false')
(3203)       return False
```

- **S** `BoxAction.get_filament_sensor_detect/no_sensor` (`True`, no log), `/present`, `/present_true`
  (`True`), `/absent` (`False`).
- **Confidence**: high.

### `get_five_way_sensor_detect(self)` - entry `0x117fd4` -> body `0x117928`, lines 3205-3214

```
3205 def get_five_way_sensor_detect(self):
(3206)   five_way_filament = False
(3207)   for addr in range(1, 5):
3208         if self.check_connect(addr):
3209             self.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
3210             connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='connections')
3211             if connections_status != 0:
(3212)               five_way_filament = True
(3213)               break
3214     return five_way_filament
```

- **S** `BoxAction.get_five_way_sensor_detect/box_2` (boxes 1 and 2 polled, box 2 reads `4`: `True`,
  boxes 3 and 4 not asked), `/box_3_not_connected`, `/none` (`False`).
- **WALL**: GET_FILAMENT_SENSOR_STATE per connected box until one hits (not a motor frame).
- **Confidence**: high.

### `set_temp(self)` - entry `0x117920` -> body `0x1174dc`, lines 3216-3219

```
3216 def set_temp(self):
3217     temp = self.get_material_target_temp(tnn=self.box_save.last_cmd, type=self.remain_material.type)
3218     self.quickly_wait_heating(temp)
3219     self.gcode.run_script_from_command('M400')
```

- **S** `BoxAction.set_temp/plain` (`last_cmd` `'T1A'` without a known type: the reader's fallback 220,
  `quickly_wait_heating(220.0)`, `M400`).
- **Confidence**: high.

### `cut_material(self)` - entry `0x1174d4` -> body `0x116a9c`, lines 3221-3229

```
3221 def cut_material(self):
3222     self.box_save.save_fan()
3223     temp = self.get_material_target_temp(tnn=self.box_save.last_cmd, type=self.remain_material.type)
3224     self.gcode.run_script_from_command('M104 S%.2f' % temp)
3225     if self.toolhead.extruder.get_heater().can_extrude is False:
3226         self.go_to_extrude_pos()
3227     self.quickly_wait_heating(temp)
3228     self.gcode.run_script_from_command('M400')
3229     return self.move_to_cut()
```

- **S** `BoxAction.cut_material/hot` (`SET_PIN PIN=fan0 VALUE=0.0`, `M104 S220.00`, the wait, `M400`,
  `move_to_cut()`'s value returned), `/cold` (`can_extrude` `False`: `go_to_extrude_pos()` first).
- **WALL**: the fan off, the heater, `go_to_extrude_pos` when cold, then the cut (`move_to_cut`).
- **Confidence**: high.

### `cut_hall_zero(self)` / `cut_hall_test(self)` - entries `0x116a94` -> `0x116958` / `0x116950` -> `0x116814`, lines 3230-3231 / 3232-3233

```
3230 def cut_hall_zero(self):
3231     self.cut_hall_find_zero()

3232 def cut_hall_test(self):
3233     self.cut_hall_find_test()
```

- **S** `BoxAction.cut_hall_zero/plain`, `BoxAction.cut_hall_test/plain` (the callee's `False` dropped: `None`).
- **Confidence**: high.

### `update_filament_pos(self, tnn, data)` - pw `0x40a74`, impl `0x40614`, lines 3235-3239

```
3235 def update_filament_pos(self, tnn, data):
3236     addr = int(tnn[1])
3237     num = tnn[2]
3238     tmp = num if data else 'None'
3239     self.box_state.modify_Tn_data(addr, tmp, 'filament', num)
```

- **S** `BoxAction.update_filament_pos/loaded` (`modify_Tn_data(2, 'B', 'filament', 'B')`), `/cleared`
  (`'None'`), `/short_tnn` (`IndexError`), `/letter_box` (`ValueError`).
- **Confidence**: high.

### `extrude_process_auto_retry_process(self, tnn, type, retry)` - pw `0x116568`, impl `0x1135a4`, lines 3241-3297

```
3241 def extrude_process_auto_retry_process(self, tnn, type, retry):
3242     tnn_content = self.box_state.get_Tnn_content(tnn)
3243     retry_index = {'auto_retry_connection': 0, 'auto_retry_filament_sensor': 1, 'auto_retry_filament_sensor_second': 2, 'auto_retry_extruder_gear': 3}
3244     if type == 'auto_retry_connection':
3246         ret = self.communication_set_box_mode(tnn_content['addr'], 'IDLE')
(3247)       if ret is False:
(3248)           return ret
3249         ret = self.communication_retrude_process(tnn_content['addr'], tnn_content['num'], 'MATERIAL')
(3250)       if ret is False:
3251             logging.warning('auto_retry_connection retrude_process failed')
(3252)           return ret
3253         ret = self.communication_extrude_process(tnn_content['addr'], tnn_content['num'], stage=0)
(3254)       if ret is False:
3255             logging.warning('auto_retry_connection extrude_process stage=0 failed')
(3256)           return ret
(3257)       return True
3258     elif type == 'auto_retry_filament_sensor':
3260         self.make_material_loose()
3261         retry[retry_index['auto_retry_filament_sensor']] += 1
3262         ret = self.box_extrude_material_part(tnn, retry)
(3263)       return ret
3264     elif type == 'auto_retry_filament_sensor_second':
3265         retry[retry_index['auto_retry_filament_sensor_second']] += 1
3267         retry[retry_index['auto_retry_filament_sensor']] = 0
3269         ret = self.communication_set_box_mode(tnn_content['addr'], 'IDLE')
(3270)       if ret is False:
(3271)           return ret
3272         ret = self.communication_retrude_process(tnn_content['addr'], tnn_content['num'], 'MATERIAL')
(3273)       if ret is False:
3274             logging.warning('auto_retry_filament_sensor_second retrude_process failed')
(3275)           return ret
3276         ret = self.communication_extrude_process(tnn_content['addr'], tnn_content['num'], stage=0)
(3277)       if ret is False:
3278             logging.warning('auto_retry_connection extrude_process stage=0 failed')
(3279)           return ret
3280         ret = self.box_extrude_material_part(tnn, retry)
(3281)       return ret
3282     elif type == 'auto_retry_extruder_gear':
3283         retry[retry_index['auto_retry_extruder_gear']] += 1
3285         retry[retry_index['auto_retry_filament_sensor']] = 0
3286         retry[retry_index['auto_retry_filament_sensor_second']] = 0
3287         self.move_to_cut()
3288         self.go_to_extrude_pos()
3289         self.box_retrude_material()
3290         ret = self.communication_extrude_process(tnn_content['addr'], tnn_content['num'], stage=0)
(3291)       if ret is False:
3292             logging.warning('auto_retry_connection extrude_process stage=0 failed')
(3293)           return ret
3294         ret = self.box_extrude_material_part(tnn, retry)
(3295)       return ret
(3296)   (falls off: returns None)
```

- **S** `BoxAction.extrude_process_auto_retry_process/connection` (IDLE, RETRUDE MATERIAL, EXTRUDE stage
  0, `True`), `/connection_idle_false`, `/connection_retrude_false`, `/connection_extrude_false`
  (`False`, each stops there), `/sensor` (`make_material_loose()`, `retry` `[0, 1, 0, 0]`, the
  part's value returned as is), `/sensor_second` (`[0, 0, 1, 0]` before the frames),
  `/sensor_second_idle_false`, `/gear` (`[0, 0, 0, 1]`, cut, extrude position, retrude, stage 0,
  the part), `/gear_extrude_false`, `/gear_cut_and_retrude_false` (both `False` and dropped: stage
  0 and the part run anyway), `/unknown_kind` (`None`), `/retry_tuple` (`TypeError` after
  `make_material_loose()`).
- **WALL**: the IDLE, RETRUDE and EXTRUDE stage 0 frames; `make_material_loose`; the gear arm's
  `move_to_cut`, `go_to_extrude_pos` and `box_retrude_material`, whose results are not read; the
  recursive part.
- **Confidence**: high.

### `make_material_loose(self)` - entry `0x11359c` -> body `0x112674`, lines 3298-3307

```
3298 def make_material_loose(self):
3299     logging.info('move to retry')
3300     x = self.config.getsection('stepper_x').getfloat('position_max') - 10
3301     y = self.boxcfg.safe_pos_y - 10
3302     self.gcode.run_script_from_command('BOX_NOZZLE_CLEAN')
3303     self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (x, y, self.boxcfg.clean_velocity))
3304     self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (x, y / 2, self.boxcfg.clean_velocity))
3305     self.gcode.run_script_from_command('G0 X%.2f Y%.2f F%.2f' % (x, y, self.boxcfg.clean_velocity))
3306     self.gcode.run_script_from_command('BOX_GO_TO_EXTRUDE_POS')
3307     self.gcode.run_script_from_command('M400')
```

- **D**: no `homed_axes` read, no `G90`; `getfloat('position_max')` has no default.
- **S** `BoxAction.make_material_loose/board` (`BOX_NOZZLE_CLEAN`, `G0 X342.50 Y335.00 F12000.00`,
  `G0 X342.50 Y167.50 F12000.00`, `G0 X342.50 Y335.00 F12000.00`, `BOX_GO_TO_EXTRUDE_POS`,
  `M400`), `/xy_unhomed` (no homing query; with `BOX_NOZZLE_CLEAN` a recorder, the first `G0`
  raises as stock kinematics refuse it; on the machine `nozzle_clean`'s own moves, also without a
  homing test, raise first).
- **WALL**: 3302-3307 as listed; no gate and no homing test. The three `G0` run absolute:
  `BOX_NOZZLE_CLEAN` calls `nozzle_clean(circle=True)` (G5 5349), which sends `G90` (3154). The
  only homing guard, `go_to_extrude_pos`'s `'x'` test behind `BOX_GO_TO_EXTRUDE_POS`, comes after
  the moves.
- **Confidence**: high.

### `box_retrude_material_filament_err_part(self)` - lines 3309-3335

```
3309 def box_retrude_material_filament_err_part(self):
3311     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
3312     last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
3313     self.communication_get_filament_sensor_state(last_Tnn_content['addr'], 'MATERIAL')
3314     material_status = self.box_state.get_Tn_inner_data(last_Tnn_content['addr'], 'filament_sensor', subpart='material')
3315     if (material_status & (1 << num_map[last_Tnn_content['num']])) == 0:
3317         logging.info('is filament error')
3318         self.communication_set_box_mode(last_Tnn_content['addr'], 'PRINT', last_Tnn_content['num'])
3321         self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
3322         ret = self.extrusion_all_materials()
3323         self.box_state.modify_Tn_data(0, 0, 0, uppart='filament_useup')
3325         self.communication_get_filament_sensor_state(last_Tnn_content['addr'], 'MATERIAL')
3326         material_status = self.box_state.get_Tn_inner_data(last_Tnn_content['addr'], 'filament_sensor', subpart='material')
3327         if (material_status & (1 << num_map[last_Tnn_content['num']])) == 0:
3328             self.box_state.modify_Tn_data(last_Tnn_content['addr'], 'none', 'vender', last_Tnn_content['num'])
3330             self.box_state.update_same_material_list()
3331         self.update_Tnn_map()
3332         self.retrude_process_clear_flag()
(3333)       return False
(3334)   return True
```

- **D** 3315 and 3327 are `PyNumber_Lshift`, `PyNumber_And`, then `PyInt_EqObjC(.., 0)`: the
  mask is taken before the comparison. Line set from the decompile's markers; 3321 and 3323 pass the constant tuples `(0, 1, 0)`
  and `(0, 0, 0)` with `uppart='filament_useup'` (S below shows the values); the return values
  have no line of their own.
- **S** `BoxAction.box_retrude_material_filament_err_part/slot_loaded` (`True`, nothing sent but
  the sensor query), `/slot_empty` (the whole block, `vender` `'none'`, `False`),
  `/slot_empty_all_materials_false` (the same: `ret` is not tested), `/no_last_cmd`
  (`KeyError: None` from `get_Tnn_content`).
- **WALL**: 3318 SET_BOX_MODE PRINT; 3322 `extrusion_all_materials()` (in this file: extrudes every
  slot), run whenever the last slot's material bit is clear.
- **Confidence**: high.

### `use_ending_material_flag_clear(self)` - entry `0x110708` -> body `0x1102e4`, lines 3336-3341

```
3336 def use_ending_material_flag_clear(self):
3337     if self.is_use_ending_material:
3338         self.is_use_ending_material = False
3339         logging.info('use_ending_material_flag_clear')
3340         if self.box_save.error == 'filament_err':
3341             self.box_save.clear_err()
```

- **S** `BoxAction.use_ending_material_flag_clear/flag_clear` (nothing), `/flag_set_filament_err` (flag
  and error cleared through `clear_err()`), `/flag_set_other_err` (flag only).
- **Confidence**: high.

### `retrude_process_clear_flag(self)` - entry `0x1102dc` -> body `0x10fce0`, lines 3343-3348

```
3343 def retrude_process_clear_flag(self):
3344     self.use_ending_material_flag_clear()
3345     if self.box_save.last_cmd:
3346         self.box_save.last_cmd_tmp = self.box_save.last_cmd
3347         self.update_filament_pos(self.box_save.last_cmd, None)
3348         self.box_save.last_cmd = None
```

- **S** `BoxAction.retrude_process_clear_flag/no_last`, `/last_set` (`last_cmd_tmp = 'T2B'`, the slot's
  `filament` `'None'`, `last_cmd = None`).
- **Confidence**: high.

### `box_retrude_material(self)` - impl `0x10fcd8`, lines 3350-3542

Unloads the extruder. Which arm runs depends on `box_save.last_cmd` and the extruder filament
sensor; `num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}` (3351). In the slot-known arm `addr` and `num` stand for
`last_Tnn_content['addr']` and `last_Tnn_content['num']`.

```
3350 def box_retrude_material(self):
3351     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
3352     if self.box_save.last_cmd is None:
3354         if self.get_filament_sensor_detect():
3356             sensor_status = [[], []]
3358             self.quickly_wait_heating(self.boxcfg.Tn_extrude_temp)
(3359)           for addr in range(1, 5):
3360                 if not self.check_connect(addr): continue
3361                 self.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
3362                 self.communication_get_filament_sensor_state(addr, 'MATERIAL')
3363                 connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='connections')
3364                 material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
3365                 logging.info(f'addr: {addr}, connections_status: {connections_status}, material_status: {material_status}')
3366                 if connections_status == 0:
(3367)                   continue
3369                 ret = self.communication_set_box_mode(addr, 'IDLE')
(3370)               if ret is False:
(3371)                   return False
3372                 retrude_num = chr(connections_status.bit_length() - 1 + 65)
3374                 ret = self.communication_retrude_process(addr, retrude_num, 'BUFFER')
3375                 logging.info(f'retrude buffer, addr: {addr}, num: {retrude_num}, ret: {ret}')
(3376)               if ret is False:
3377                     if self.box_save.error == 'state_err':
3378                         logging.warning('state_err')
(3379)                       return False
3380                     if self.get_filament_sensor_detect():
3381                         error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3382)                       return False
3384                     self.communication_set_box_mode(addr, 'IDLE')
3385                     for num in num_map:
3386                         if (material_status & (1 << num_map[num])) != 0 and (connections_status & (1 << num_map[num])) != 0:
3388                             ret = self.communication_retrude_process(addr, num, 'MATERIAL')
(3389)                           if ret is False:
3391                                 logging.warning('[retrude error] buffer empty error and failed to retrude to material sensor')
3392                                 self.box_save.error_tnn['addr'] = addr
(3393)                               return False
3395                         elif (material_status & (1 << num_map[num])) == 0 and (connections_status & (1 << num_map[num])) != 0:
3397                             error(key_material_err % (addr, num), self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3398)                           return ret
(3399)                   continue
3405                 if self.toolhead.extruder.get_heater().can_extrude is not True:
3406                     self.quickly_wait_heating(self.boxcfg.Tn_extrude_temp)
3407                 sensor_status[0] = []
3408                 sensor_status[1] = []
3409                 for num in num_map:
3410                     if connections_status & (1 << num_map[num]):
3411                         if material_status & (1 << num_map[num]):
3412                             sensor_status[0].append(num)
(3413)                       else:
3414                             sensor_status[1].append(num)
3416                 for num in sensor_status[0]:
(3417)                   ret = True
(3418)                   for times in range(3):
3421                         ret = self.Tn_Extrude(self.boxcfg.Tn_retrude, self.boxcfg.Tn_retrude_velocity, self.boxcfg.Tn_extrude_temp)
(3422)                       if ret is False:
3423                             self.box_state.clear_e_err()
(3424)                           return False
3427                         ret = self.communication_retrude_process(addr, num, 'BUFFER')
(3428)                       if ret is False:
(3429)                           break
(3430)                   if ret is False:
3431                         if self.box_save.error == 'state_err':
3432                             logging.warning('state_err')
(3433)                           return False
3434                         if self.get_filament_sensor_detect():
3435                             error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3436)                           return False
3437                         ret = self.communication_set_box_mode(addr, 'IDLE')
(3438)                       if ret is False:
(3439)                           return False
3441                     self.gcode.run_script_from_command('G91')
3442                     self.gcode.run_script_from_command('G0 E-10 F60')
3443                     self.gcode.run_script_from_command('G90')
3445                     ret = self.communication_retrude_process(addr, num, 'MATERIAL')
(3446)                   if ret is False:
(3447)                       return False
3449                     self.retrude_process_clear_flag()
3450                     if self.get_filament_sensor_detect():
3451                         error(key_retrude_err4, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3452)                       return False
(3453)                   return True
3454             self.retrude_process_clear_flag()
3455             if self.get_filament_sensor_detect():
3456                 error(key_sensor_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3457)               return False
(3458)       else:
(3459)           for addr in range(1, 5):
3460                 if not self.check_connect(addr): continue
3461                 self.communication_get_filament_sensor_state(addr, 'CONNECTIONS')
3462                 self.communication_get_filament_sensor_state(addr, 'MATERIAL')
3463                 connections_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='connections')
3464                 material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
3465                 for num in num_map:
3466                     if (connections_status & material_status & (1 << num_map[num])) != 0:
3467                         ret = self.communication_set_box_mode(addr, 'IDLE')
(3468)                       if ret is False:
(3469)                           return False
3470                         ret = self.communication_retrude_process(addr, num, 'MATERIAL')
(3471)                       if ret is False:
3472                             self.box_save.error_tnn['addr'] = addr
(3473)                           return False
3474             self.retrude_process_clear_flag()
(3475)           return True
(3476)   else:
3478         last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
3480         ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
(3481)       if ret is False:
(3482)           return False
3483         ret = self.box_retrude_material_filament_err_part()
3484         if ret == False:
(3485)           return True
3486         velocity, _ = self.get_flush_velocity(self.box_save.last_cmd, self.box_save.last_cmd)
3487         _, _, flush_temp = self.get_flush_temp(self.box_save.last_cmd, self.box_save.last_cmd)
3488         if self.get_filament_sensor_detect():
(3489)           ret = True
(3490)           for i in range(3):
3492                 ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'BUFFER')
(3493)               if ret is False:
(3494)                   break
3496                 ret = self.Tn_Extrude(self.boxcfg.Tn_retrude, velocity, flush_temp)
(3497)               if ret is False:
3498                     self.box_state.clear_e_err()
(3499)                   return False
(3500)           if ret is False:
3501                 if self.box_save.error == 'state_err':
3502                     logging.warning('state_err')
(3503)                   return False
3504                 if self.get_filament_sensor_detect():
3505                     error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3506)                   return False
3507                 ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
(3508)               if ret is False:
(3509)                   return False
(3510)           else:
3511                 ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'BUFFER')
(3512)               if ret is False:
3513                     if self.box_save.error == 'state_err':
3514                         logging.warning('state_err')
(3515)                       return False
3516                     if self.get_filament_sensor_detect():
3517                         error(key_retrude_err3, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3518)                       return False
3519                     ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
(3520)                   if ret is False:
(3521)                       return False
3523             self.gcode.run_script_from_command('G91')
3524             self.gcode.run_script_from_command('G0 E-10 F60')
3525             self.gcode.run_script_from_command('G90')
3527         ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'MATERIAL', report_err=False)
(3528)       if ret is False:
3530             self.make_material_loose()
3531             ret = self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
(3532)           if ret is False:
(3533)               return False
3534             ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'MATERIAL')
(3535)           if ret is False:
(3536)               return False
3537         self.retrude_process_clear_flag()
3538     if self.get_filament_sensor_detect():
3539         error(key_retrude_err4, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3540)       return False
(3541)   return True
```

- **D** decoded from the marker map of `BoxAction_box_retrude_material` (12.7k lines) and the
  flow of its blocks; the nesting and the arms are what S drives below. Lines with no marker
  (`if ret is False`, `continue`, `break`, `return`, the `range(3)` loops, the `else` lines) are
  identity tests, jumps and C-typed loops: their source form is *inference*, their behaviour is
  S. `sensor_status` is a local list of two lists (V lists `sensor_status`); 3407-3408 store into
  its items. 3405 is an identity test with `True` (S `/stuck_can_extrude_int`: an int `1` heats).
  The bit tests mask first and compare after (`PyNumber_And`, then `PyInt_EqObjC`/`NeObjC` with
  0): 3386, both clauses of 3395 (`.c` 5020-5037 material `== 0`, 5106-5124 connections `!= 0`)
  and 3466, which masks `connections_status & material_status` in one expression (`.c`
  1043-1117); 3410-3411 are plain truth tests (`IsTrue`).
  The listing was re-derived from D statement by statement for the port. Against the first
  reading it adds 3356 `sensor_status = [[], []]`; the `ret` tests after the IDLE frames at 3369,
  3437, 3467, 3480, 3507, 3519 and 3531 (3384 is the one bare call); the connections clause of
  3386; the `return ret` after the 3397 loop; `ret == False` at 3484 (a rich compare, so a part
  returning `0` also counts); the known arm's BUFFER-then-`Tn_Extrude` loop with a fourth BUFFER
  at 3511; and 3538-3539 at function level, which the stuck arm also reaches.
- **S, slot unknown, extruder empty** (`BoxAction.box_retrude_material/unknown_*`): a slot is
  pulled back (`IDLE`, `MATERIAL`) only with both its connection and its material bit set
  (`/unknown_slot_b_loaded`; `_conn_only` and `_mat_only` do nothing; `_two_loaded` does A and
  C); `/unknown_slot_b_retrude_false` (`error_tnn['addr'] = 1`, `False`); `/unknown_slot_none_loaded`
  (`True`).
- **S, slot unknown, filament in the extruder** (`/stuck_*`): heat to `Tn_extrude_temp` (220);
  the first connected box with a non-zero connection status is used (`/stuck_box1_empty_box3_loaded`);
  the first BUFFER retrude takes `retrude_num`, the highest connection bit
  (`/stuck_buffer_false_slot_c_connections_only` picks C); the three rounds of
  `Tn_Extrude(-10, (600,), 220)` and BUFFER, then `G91`, `G0 E-10 F60`, `G90` and MATERIAL, use
  the first slot with both bits (`/stuck_two_slots`, `/stuck_one_loaded_one_connection` use A);
  `/stuck_ok` (`True`), `/stuck_connections_only` (no loaded slot: nothing more, `True`),
  `/stuck_none_connected` (`True`), `/stuck_none_connected_sensor` (key852, `False`),
  `/stuck_state_err` and `/stuck_sensor_stays` (key863 at the end, `False`),
  `/stuck_buffer_false_state_err` (warning, `False`), `/stuck_buffer_false_sensor` (key851,
  `False`), `/stuck_buffer_false` (IDLE, the loaded slots to MATERIAL, `True`),
  `/stuck_buffer_false_material_false` (warning, `error_tnn`, `False`),
  `/stuck_buffer_false_slot_c_connections_only` (key848 for C, still `True`),
  `/stuck_loop_extrude_false` (`clear_e_err`, `False`), `/stuck_loop_buffer_false` (IDLE, then the
  extruder pull and MATERIAL, `True`), `_state_err` and `_sensor` (`False`), `/stuck_material_false`
  and `_sensor` (`False`), `/stuck_cannot_extrude` (heats again).
- **S, slot known** (`/known_*`): `/known_slot_ok` (`IDLE`, the part, the flush readers,
  MATERIAL with `report_err=False`, clear flag, `True`), `/known_filament_err_part_false` (`True`
  at once), `/known_part_none` (continues: an identity test), `/known_sensor_detects` (three rounds
  of `Tn_Extrude(-10, [360, 360], 240)` with the flush velocity and temperature),
  `_state_err` (key863), `/known_buffer_false` (`True`), `_state_err`, `_sensor` (`False`),
  `/known_extrude_false` (`False`), `/known_loop_buffer_false` (`True`), `_sensor` (`False`),
  `/known_material_false` and `/known_material_false_after_loop` (`make_material_loose`, IDLE,
  second MATERIAL `False`: `False`), `/known_material_false_then_true` (`True`),
  `/known_sensor_after` (key863, `False`), `/known_printing` (the print state is not read).
- **Return set**: `True` on every completed path, after a `False` from the filament-error part,
  and after building key848 when an earlier MATERIAL retrude of that loop returned `True` (with
  none, the 3397 loop returns the `False` of 3374); `False` after key851, key852, key863, a
  `state_err`, an extrusion failure, or a MATERIAL retrude that failed (twice on the known arm).
- **WALL**: every `communication_retrude_process` (RETRUDE_PROCESS feed-motor frames) and
  `communication_set_box_mode` IDLE; `Tn_Extrude(Tn_retrude ..)` extruder retracts (three per
  run); `G91`, `G0 E-10 F60`, `G90` (an extruder retract, relative mode for one move);
  `quickly_wait_heating`; `make_material_loose()` (in this file); the errors key848, key851, key852,
  key863 (not early-returned: the `error.__init__` rows) and the filament-error part's
  `extrusion_all_materials()`. The `G0 E-10` sits between `G91` and `G90` like the Z moves of
  the index, "Settled across groups", 1: a raise there leaves relative mode on.
- **Confidence**: high for behaviour (S on every arm); medium for the source form of the
  unmarked lines.

### `get_box_mode_and_wait(self)` - entry `0xfe7fc` -> body `0xfd8cc`, lines 3543-3560

```
3543 def get_box_mode_and_wait(self):
3544     for num in range(4):
3545         addr = num + 1
3546         if self.check_connect(addr):
3547             self.communication_get_box_state(addr)
(3548)           wait_times = 0
(3549)           while True:
3550                 wait_times += 1
3551                 box_mode = self.box_state.get_Tn_data(addr, 'mode')
3552                 if box_mode != mode['PRELOADING']:
(3553)                   break
3554                 if wait_times > 60:
3555                     logging.info('wait_times > 60')
(3556)                   break
3557                 if self.is_shutdown:
(3558)                   break
3559                 logging.info('box mode = %s' % box_mode)
3560                 self.reactor.pause(self.reactor.monotonic() + 1)
```

- **S** `BoxAction.get_box_mode_and_wait/idle` (no wait), `/preloading_then_idle` (two 1 s pauses, then
  the next box), `/preloading_shutdown` (`is_shutdown` set during the wait: on to the next box),
  `/preloading_stays` (60 pauses, `wait_times > 60` on the 61st pass).
- **WALL**: GET_BOX_STATE per connected box; up to 60 s of 1 s pauses per box while it reports
  PRELOADING (`'1'`), inside the calling G-code command; the stored mode changes only through
  other replies.
- **Confidence**: high.

### `box_extrude_material_stage8(self, tnn)` - pw `0xfd710`, impl `0xfae14`, lines 3562-3594

```
3562 def box_extrude_material_stage8(self, tnn):
3563     Tnn_content = self.box_state.get_Tnn_content(tnn)
3564     for _ in range(self.boxcfg.extrude_material_times):
3565         self.gcode.run_script_from_command('G91')
3566         self.gcode.run_script_from_command('G0 E%.2f F%.2f' % (self.boxcfg.extrude_material_len_for_extruder, self.boxcfg.extrude_material_velocity))
3567         self.gcode.run_script_from_command('G90')
3568         self.reactor.pause(self.reactor.monotonic() + 1)
3569         ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=7, extrude=self.boxcfg.extrude_material_len_for_box, report_err=False)
(3570)       if ret is False:
3571             if self.extrude_process_ret_state == 'EXTRUDE_ERR9':
3572                 for _ in range(5):
3573                     self.gcode.run_script_from_command('G91')
3574                     self.gcode.run_script_from_command('G0 E6 F180')
3575                     self.gcode.run_script_from_command('G90')
3576                     self.gcode.run_script_from_command('M400')
3577                     self.reactor.pause(self.reactor.monotonic() + 0.5)
3578                     self.communication_get_buffer_state(Tnn_content['addr'])
3579                     buffer_state = self.box_state.get_Tn_inner_data(Tnn_content['addr'], None, uppart='buffer')
3580                     if buffer_state != 1:
(3581)                       return True
(3582)           else:
3583                 logging.warning('[unknown scene] ret: %s, ret_state: %s' % (ret, self.extrude_process_ret_state))
3584             logging.warning('stage8 return error')
(3585)           return False
3586         self.gcode.run_script_from_command('M400')
3587         self.reactor.pause(self.reactor.monotonic() + 0.5)
3588         self.communication_get_buffer_state(Tnn_content['addr'])
3589         buffer_state = self.box_state.get_Tn_inner_data(Tnn_content['addr'], None, uppart='buffer')
3590         if buffer_state != 1:
(3591)           return True
3592     logging.warning('buffer is always full')
(3593)   return False
```

- **S** `BoxAction.box_extrude_material_stage8/buffer_none` (`G91`, `G0 E9.00 F180.00`, `G90`, 1 s,
  stage 7 with `extrude=3`, `M400`, 0.5 s, a buffer poll; the init `None` is `!= 1`: `True`),
  `/buffer_full_then_mid` (three pushes), `/buffer_always_full` (six pushes, 54 mm, `False`),
  `/err9_nudge_mid` (two 6 mm nudges, `True`), `/err9_nudges_full` (five nudges, `False`),
  `/state_err` (`'[unknown scene] ret: False, ret_state: STATE_ERR'`, `False`), `/times_0` (no
  push, `False`), `/len_for_box_float` (a configured `extrude_material_len_for_box` is a float:
  `TypeError` from `bytes([3.0])` after the first push).
- **WALL**: up to `extrude_material_times` extruder pushes of `extrude_material_len_for_extruder`
  mm, each with a stage-7 frame; up to five 6 mm nudges after EXTRUDE_ERR9; the pauses.
- **Confidence**: high.

### `box_extrude_material_part(self, tnn, retry)` - pw `0xfabdc`, impl `0xf4950`, lines 3595-3675

```
3595 def box_extrude_material_part(self, tnn, retry):
3596     self.extrude_tnn = tnn
3597     Tnn_content = self.box_state.get_Tnn_content(tnn)
3598     retry_index = {'auto_retry_connection': 0, 'auto_retry_filament_sensor': 1, 'auto_retry_filament_sensor_second': 2, 'auto_retry_extruder_gear': 3}
3599     self.extrude_process_stage7_ret = {'ret': None, 'extrude_process_ret_state': None}
3601     ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=4)
(3602)   if ret is False:
(3603)       return ret
(3605)   timeout = 90
3606     while timeout > 0:
3607         logging.info('timeout = %s' % timeout)
3608         if (timeout & 1) == 0:
3609             ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=5, report_err=False)
(3610)           if ret is False:
3611                 if self.box_state.get_Tn_data(Tnn_content['addr'], 'state') == 'disconnect':
3612                     self.disable_filament_sensor()
3613                     self.extrude_process_stage7_flag = False
(3614)                   return False
3619                 if self.extrude_process_ret_state == 'EXTRUDE_ERR7':
3620                     error(key_joint_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
3621                     self.box_save.error_tnn['addr'] = Tnn_content['addr']
(3622)                   return False
3623                 elif self.extrude_process_ret_state == 'EXTRUDE_ERR6' or \
3624                         (self.extrude_process_ret_state == 'EXTRUDE_ERR8' and self.get_filament_sensor_detect() is False):
3625                     if retry[retry_index['auto_retry_filament_sensor']] == 0:
3626                         ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_filament_sensor', retry)
(3627)                       return ret
3628                     elif retry[retry_index['auto_retry_filament_sensor']] == 1 and \
3629                             retry[retry_index['auto_retry_filament_sensor_second']] == 0:
3630                         ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_filament_sensor_second', retry)
(3631)                       return ret
3632                     elif retry[retry_index['auto_retry_filament_sensor_second']] == 1:
3633                         error(key_extrude_err2 % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor, self.print_stats.state, self.box_save)
3634                         self.box_save.error_tnn['addr'] = Tnn_content['addr']
(3635)                       return False
3636         if self.extrude_process_stage7_flag:
3637             logging.info('extrude_process_stage7_ret: %s' % self.extrude_process_stage7_ret)
3638             self.extrude_process_stage7_flag = False
3639             ret = self.extrude_process_stage7_ret['ret']
(3640)           if ret is False:
(3641)               break
3643             ret = self.box_extrude_material_stage8(tnn)
3644             if ret:
(3645)               return True
3648             if retry[retry_index['auto_retry_extruder_gear']] == 0:
3649                 ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_extruder_gear', retry)
(3650)               return ret
(3651)           else:
3652                 error(key_extrude_err3 % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3653)               return False
3654         self.reactor.pause(self.reactor.monotonic() + 1)
3655         timeout -= 1
3656     if timeout <= 0:
3657         logging.warning('extrude process timeout')
3658         error(key_extrude_err2 % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor, self.print_stats.state, self.box_save)
3659         self.box_save.error_tnn['addr'] = Tnn_content['addr']
(3660)       return False
3661     if ret is False and self.extrude_process_ret_state == 'EXTRUDE_ERR9':
3663         error(key_joint_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
3664         self.box_save.error_tnn['addr'] = Tnn_content['addr']
(3665)       return False
3666     elif ret is False and self.extrude_process_stage7_ret['extrude_process_ret_state'] == 'EXTRUDE_ERR10':
3668         error(key_extrude_err5, self.gcode, self.reactor, self.print_stats.state, self.box_save)
3669         self.box_save.error_tnn['addr'] = Tnn_content['addr']
(3672)   else:
3673         logging.warning('[unknown scene] ret: %s, ret_state: %s' % (ret, self.extrude_process_ret_state))
(3674)   return False
```

- **S** `BoxAction.box_extrude_material_part/stage4_false`; `/stage7_ok_stage8_true` (the stage-7 event
  during the first pause: consumed on the next, odd pass, stage 8 `True`), `/stage8_false_gear`
  (the gear retry's value returned), `/stage8_false_gear_used` and `/stage8_none` (key837,
  `False`), `/stage7_false_err9` (key844), `/stage7_false_err10` (key864), `/stage7_false_other`
  (warning, `False`); `/stage5_disconnect` (the gate and the stage-7 flag cleared, `False`),
  `/stage5_err7` (key844), `/stage5_err6_first`, `/stage5_err6_second` (the two filament-sensor
  retries), `/stage5_err6_exhausted` (key836), `/stage5_err6_after_gear` (`retry[1] == 2`: on to the
  stage-7 test), `/stage5_err8_detected` (on), `/stage5_err8_empty` (the first retry); `/timeout`
  (45 stage-5 frames, 90 pauses, `'extrude process timeout'`, key836). Question U10 settled: the
  key837 and post-loop returns are `False`.
- **Stage 7**: the only writer of the flag and result is `extrude_process_stage7`, run by the
  sensor event; the part sees it only across a yield: the 1 s pause, or the serial layer's
  `completion.wait` inside a frame exchange (`serial_485_wrapper.decode.md`).
- **WALL**: EXTRUDE_PROCESS stage 4 and up to 45 stage-5 frames; the stage-7 extrusions the
  event sends meanwhile; stage 8; the retries (recursion); keys 836, 837, 844, 864.
- **Confidence**: high.

### `box_extrude_material(self, tnn)` - pw `0xf4790`, impl `0xed144`, lines 3676-3751

```
3676 def box_extrude_material(self, tnn):
3678     if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
3679         self.box_state.update_tn_save_data('last_cmd', last_cmd=tnn, save=True)
3681     Tnn_content = self.box_state.get_Tnn_content(tnn)
3683     self.communication_set_box_mode(Tnn_content['addr'], 'IDLE')
3685     if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
(3686)       for addr in range(1, 5):
3687             if self.check_connect(addr):
3688                 self.communication_tighten_up_enable(addr, 'DISABLE')
3690     y_pos = self.toolhead.get_position()[1]
3691     if y_pos < self.boxcfg.safe_pos_y:
3692         self.go_to_extrude_pos()
3694     last_cmd = self.box_save.last_cmd_tmp if self.box_save.last_cmd is None else self.box_save.last_cmd
(3695)   current_cmd = tnn
3696     if self.is_material_available(tnn) is False:
3697         error(key_filament_err % (Tnn_content['addr'], Tnn_content['num']), self.gcode, self.reactor, self.print_stats.state, self.box_save)
3698         self.box_save.recode_err('filament_err', last_cmd, tnn, addr=Tnn_content['addr'], filament_sensor_enable=False)
(3699)       return False
3700     velocity, _ = self.get_flush_velocity(last_cmd, tnn)
3701     _, _, flush_temp = self.get_flush_temp(last_cmd, tnn)
3702     if last_cmd is None and self.remain_material.type is None:
3703         self.quickly_wait_heating(240)
(3704)   else:
3705         if (self.printer.lookup_object('virtual_sdcard').gcode_metadata and
3706                 self.printer.lookup_object('virtual_sdcard').gcode_metadata['metadata']['model_info']['multicolor_method'] == 0) or \
3707                 not self.toolhead.extruder.get_heater().can_extrude:
3708             self.quickly_wait_heating(flush_temp)
3710     ret = self.communication_extrude_process(Tnn_content['addr'], Tnn_content['num'], stage=0, report_err=False)
(3711)   if ret is False:
3712         ret = self.extrude_process_auto_retry_process(tnn, 'auto_retry_connection', [0, 0, 0, 0])
(3713)       if ret is False:
(3714)           return ret
3716     self.box_state.modify_Tn_data(Tnn_content['addr'],
3717                                   str(int(self.box_state.get_Tn_data(Tnn_content['addr'], 'change_color_num', Tnn_content['num'])) + 1),
(3718)                                 'change_color_num',
3719                                   Tnn_content['num'])
3721     self.enable_filament_sensor()
3722     self.disable_heart_process(tnn)
3723     ret = self.box_extrude_material_part(tnn, [0, 0, 0, 0])
3724     self.enable_heart_process(tnn)
3725     self.disable_filament_sensor()
(3726)   if ret is False:
(3727)       return False
3728     ret = self.communication_set_box_mode(Tnn_content['addr'], 'PRINT', Tnn_content['num'])
(3729)   if ret is False:
(3730)       return ret
3732     if self.printer.lookup_object('virtual_sdcard').gcode_metadata and \
3733             self.printer.lookup_object('virtual_sdcard').gcode_metadata['metadata']['model_info']['multicolor_method'] == 1 and \
(3733)           last_cmd is None and \
3734             self.remain_material.type is None:
3735         self.gcode.run_script_from_command('M106 P0 S50')
3736         self.gcode.run_script_from_command('M400')
3737         self.check_and_extrude(90, velocity[0] * 0.5)
3738         self.nozzle_clean(circle=False)
3739         self.go_to_extrude_pos()
3740         self.quickly_wait_heating(flush_temp)
3742     if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
(3743)       for addr in range(1, 5):
3744             if self.check_connect(addr):
3745                 self.communication_tighten_up_enable(addr, 'ENABLE')
3747     self.box_save.last_cmd = tnn
3748     self.update_filament_pos(tnn, tnn)
3749     self.box_state.Tn_data['filament'] = 1
(3750)   return True
```

- **D** `BoxAction_box_extrude_material@0xed144`: the retry lists at 3712 and 3723 are
  `[0, 0, 0, 0]` (disassembly `0xef60c`, `0xf0240`: one `int_0` stored four times); 3696, 3711,
  3713, 3726 and 3729 are identity tests with `False`; 3705-3707 is `(A and B) or not C`.
- **Save before the lookup**: while printing or paused, 3679 saves `last_cmd=tnn` to
  `tn_data.json` before 3681 looks the name up, so a name outside `Tnn_content` reaches the file
  ahead of the `KeyError` (S `BoxAction.box_extrude_material/unknown_tnn_printing`). No caller
  passes one from checked input: `BOX_EXTRUDE_MATERIAL` tests `Tnn_map`, `BOX_MODIFY_TNN_MAP`
  stores only names in it; the `Tnn_map` values `power_loss_restore` restores (3794) are not
  checked.
- **S** `BoxAction.box_extrude_material/ok_standby_first_load` (IDLE, the four boxes' connection
  test, `quickly_wait_heating(240)` on a first load, stage 0, `change_color_num` `'-1'` to `'0'`,
  the part with the heartbeat off and the filament sensor armed around it, PRINT, `last_cmd`,
  `True`), `/ok_printing_after_t1b` (`tn_data.json` `last_cmd` rewritten first, no tighten-up
  frames), `/ok_connected_boxes` (TIGHTEN_UP DISABLE then ENABLE to boxes 1 and 3),
  `/below_safe_y` (`go_to_extrude_pos()` for Y 300 < `safe_pos_y` 345), `/not_available` (key839,
  `recode_err(.., filament_sensor_enable=False)`, `False`), `/available_none` (continues),
  `/stage0_false_retry_true`, `/stage0_false_retry_false` (`False`), `/part_false` (`False`),
  `/part_raises` (the heartbeat stays off for the box and the sensor stays armed),
  `/print_mode_false` (`False`), `/metadata_method_0` and `/cannot_extrude` (re-heat to the flush
  temperature), `/metadata_method_1_first_load` (`M106 P0 S50`, `M400`, `check_and_extrude(90,
  180.0)`, `nozzle_clean(circle=False)`, `go_to_extrude_pos()`, re-heat), `/last_cmd_tmp` (the
  flush readers get `last_cmd_tmp`), `/no_print_stats` (`AttributeError`).
- **Return set**: `False` when the material is not available, the stage-0 extrude and its
  connection retry both fail, the part fails, or PRINT fails; `True` otherwise.
- **WALL**: the IDLE, TIGHTEN_UP and PRINT frames, the stage-0 EXTRUDE_PROCESS frame, key839,
  the re-heats, `go_to_extrude_pos()`, the part (in this file) and the first-load purge (`M106`, 90 mm
  extrusion, `nozzle_clean`).
- **Confidence**: high.

### `extruder_extrude(self, tnn)` - pw `0x36a4c`, impl `0x367c4`, lines 3752-(3755)

```
3752 def extruder_extrude(self, tnn):
3753     if self.box_state.get_Tn_data(0, 0, uppart='filament_useup'):
3754         self.box_state.modify_Tn_data(0, 0, 0, uppart='filament_useup')
(3755)   return True
```

- **S** `BoxAction.extruder_extrude/useup_set` (`filament_useup` cleared, `True`), `/useup_clear`
  (`True`). No extrusion despite the name.
- **Confidence**: high.

### `material_flush(self, length, velocity, temp, max_temp=None, percent=None, tnn=None)` - pw `0xecd5c`, impl `0xec74c`, lines 3757-(3771)

```
3757 def material_flush(self, length, velocity, temp, max_temp=None, percent=None, tnn=None):
3759     ret = self.Tn_Extrude(length, velocity, temp, max_temp, percent, tnn)
(3760)   if ret is False:
3761         self.box_state.clear_e_err()
(3762)       return False
3768     self.move_to_safe_pos()
3770     self.box_save.restore_fan()
(3771)   return True
```

- **S** `BoxAction.material_flush/extrude_false` (`clear_e_err()`, `False`), `/extrude_true`,
  `/extrude_none` (safe position, fan restore, `True`).
- **WALL**: `Tn_Extrude` (the flush), `move_to_safe_pos` unless it returned `False`, the fan.
- **Confidence**: high.

### `power_loss_restore(self)` - pw `0xec744`, impl `0xea6e4`, lines 3773-3801

```
3773 def power_loss_restore(self):
(3774)   enable = None
3775     data = {}
3776     if os.path.exists(self.box_state.tn_save_data_path):
(3777)       try:
3778             with open(self.box_state.tn_save_data_path, 'r') as file:
3779                 data = json.load(file)
3780         except Exception as err:
3781             logging.error(err)
(3782)       if data is None:
3783             logging.warning('data is None')
(3784)           return
3785         enable = data.get('enable', None)
3786         tnn_map = data.get('tnn_map', {})
3787         last_cmd = data.get('last_cmd', None)
3788         logging.info('enable = %s, map = %s, last_cmd = %s' % (enable, tnn_map, last_cmd))
(3789)       if enable is not None:
3790             if enable == 1 or enable == 0:
3791                 self.gcode.run_script_from_command('BOX_ENABLE_CFS_PRINT ENABLE=%s' % enable)
3792         if len(tnn_map) != 0:
3793             for tnn in self.box_state.Tnn_map:
3794                 self.box_state.Tnn_map[tnn] = tnn_map[tnn]
3795             logging.info('Tnn_map: %s' % self.box_state.Tnn_map)
(3796)       if last_cmd is not None:
3797             self.box_save.last_cmd = last_cmd
(3798)   else:
3799         logging.warning('file not exist')
```

- **Unchecked restore**: 3797 stores the file's `last_cmd` as is, the one writer that can set
  `box_save.last_cmd` to a name outside `Tnn_content`; the wrapper's `stats` then raises
  `KeyError` (S `MultiColorMeterialBoxWrapper.stats/restored_unknown_last`).
- **S** `BoxAction.power_loss_restore/saved` (`BOX_ENABLE_CFS_PRINT ENABLE=1`, `Tnn_map`
  restored, `last_cmd = 'T1B'`), `/nothing_saved`, `/enable_2` (no command), `/null` (warning),
  `/corrupt` (logged, then treated as empty), `/missing` (warning).
- **WALL**: `BOX_ENABLE_CFS_PRINT` (G5 handler).
- **Confidence**: high.

### `power_loss_clean(self)` - pw `0xea6dc` (one function), lines 3802-3830

```
3802 def power_loss_clean(self):
3803     if os.path.exists(self.box_state.tn_save_data_path):
(3804)       try:
3805             with open(self.box_state.tn_save_data_path, 'r') as file:
3806                 data = json.load(file)
3807         except Exception as err:
3808             logging.error(err)
3809         if data is None:
3810             logging.warning('data is None')
(3811)           return
3812         enable = data.get('enable', None)
3813         tnn_map = data.get('tnn_map', {})
3814         last_cmd = data.get('last_cmd', None)
(3815)       if enable is not None:
3816             del data['enable']
3817         if len(tnn_map) != 0:
3818             del data['tnn_map']
(3819)       if last_cmd is not None:
3820             del data['last_cmd']
(3821)       try:
3822             with open(self.box_state.tn_save_data_path, 'w') as file:
3823                 json.dump(data, file)
3824         except Exception as err:
3825             logging.error(err)
3826         logging.info('clean the data of power loss')
(3827)   else:
3828         logging.warning('file not exist')
```

- **S** `BoxAction.power_loss_clean/saved` (the three keys removed, `{"base_data": {}}`
  written), `/nothing_saved`, `/null`, `/missing`, `/corrupt` (`UnboundLocalError` for `data`:
  unlike `power_loss_restore` it never sets `data` before the `try`).
- **Confidence**: high.

### `filament_conflict_check(self, print_type)` - pw `0xe849c`, impl `0xe814c`, lines 3831-3847

```
3831 def filament_conflict_check(self, print_type):
3833     extruder_filament = self.get_filament_sensor_detect()
3835     five_way_filament = self.get_five_way_sensor_detect()
(3836)   is_filament_conflict = False
3839     if print_type == 'cfs':
3840         if five_way_filament is False and extruder_filament:
(3841)           is_filament_conflict = True
3842     if print_type == 'rack' and five_way_filament is True:
(3843)       is_filament_conflict = True
3847     return is_filament_conflict, extruder_filament, five_way_filament
```

- **S** `BoxAction.filament_conflict_check/cfs_conflict` (`(True, True, False)`), `/cfs_both`,
  `/cfs_empty`, `/cfs_extruder_1` (`(True, 1, False)`: a truthy extruder value counts),
  `/cfs_five_way_0` (`0` is not the `False` object: no conflict), `/rack_conflict`, `/rack_clear`,
  `/other` (`'CFS'`: no conflict).
- **Confidence**: high.

### `update_Tnn_map(self)` - pw `0xe8144` (one function), lines 3849-3879

```
3849 def update_Tnn_map(self):
3850     logging.info('update_Tnn_map')
3851     index_map = {'material_type': 0, 'color_value': 1, 'tnn': 2, 'material_name': 3}
3852     same_tnn_list = []
3853     last_cmd = self.box_save.last_cmd
3854     Tnn_content = self.box_state.get_Tnn_content(last_cmd)
3855     type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
3856     color = self.box_state.get_Tn_data(Tnn_content['addr'], 'color_value', Tnn_content['num'])
3857     same_material_list = self.box_state.get_Tn_data(0, 0, num=0, uppart='same_material')
3858     for i in range(len(same_material_list)):
3859         if same_material_list[i][index_map['material_type']] == type and \
                    same_material_list[i][index_map['color_value']].lower() == color.lower():
3860             same_tnn_list = same_material_list[i][index_map['tnn']]
3861     logging.info('same_material_list: %s, same_tnn_list: %s' % (same_material_list, same_tnn_list))
3862     if len(same_tnn_list) < 1:
3863         logging.warning('same_tnn_list len smaller than 2')
(3864)       return
(3865)   next_tnn = None
3866     for i in range(len(same_tnn_list)):
3867         tnn_tmp = same_tnn_list[0]
3869         if self.is_material_available(tnn_tmp):
(3870)           next_tnn = tnn_tmp
(3871)           break
(3872)   if next_tnn is None:
3873         logging.warning('next_tnn is None')
(3874)       return
3876     for vtnn, tnn in self.box_state.get_Tnn_map().items():
3877         if tnn == last_cmd:
3878             self.gcode.run_script_from_command('BOX_MODIFY_TN %s=%s' % (vtnn, next_tnn))
```

- **D** 3867 reads index 0 on every pass (the loop counter is not used), and 3862 tests for an
  empty list though its text says "smaller than 2".
- **S** `BoxAction.update_Tnn_map/first_available` (`BOX_MODIFY_TN T1A=T1A`),
  `/first_empty_later_loaded` (T1A asked three times, T1B and T2A never: `'next_tnn is None'`),
  `/one_entry` (proceeds), `/no_group` (`'same_tnn_list len smaller than 2'`), `/no_last_cmd`
  (`KeyError: None`).
- **Confidence**: high.

### `is_use_ending_material_flush(self, **recode_err)` - pw `0xe56bc`, impl `0xe378c`, lines 3880-3907

```
3880 def is_use_ending_material_flush(self, **recode_err):
3881     logging.info('is use ending material')
3882     self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0')
3883     self.gcode.run_script_from_command('M400')
3884     ret = self.extrusion_all_materials()
(3885)   if ret is False:
3886         self.box_save.clear_err()
3887         self.box_state.clear_e_err()
3888         self.box_save.recode_err(**recode_err)
(3889)       return False
3890     last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
3892     self.communication_get_filament_sensor_state(last_Tnn_content['addr'], 'MATERIAL')
3893     material_status = self.box_state.get_Tn_inner_data(last_Tnn_content['addr'], 'filament_sensor', subpart='material')
3894     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
3895     if (material_status & (1 << num_map[last_Tnn_content['num']])) == 0:
3896         self.box_state.modify_Tn_data(last_Tnn_content['addr'], 'none', 'vender', last_Tnn_content['num'])
3898         self.box_state.update_same_material_list()
3899         self.update_Tnn_map()
3900         self.update_filament_pos(self.box_save.last_cmd, None)
3901     self.is_use_ending_material = False
3902     self.box_save.box_filament_err = False
3903     self.box_save.clear_err()
3904     self.box_save.last_cmd_tmp = self.box_save.last_cmd
3905     self.box_save.last_cmd = None
(3906)   return True
```

- **S** `BoxAction.is_use_ending_material_flush/slot_empty` (`ENABLE=0`, `M400`, the extrusion, the
  slot's vender `'none'`, the lists and map updated, flags and error cleared, `last_cmd` moved to
  `last_cmd_tmp`, `True`), `/slot_loaded`, `/extrusion_false` (`err='filament_err'`: cleared, then
  recorded again with `ENABLE=1`, `False`), `/extrusion_false_no_keywords` (`TypeError`; every G5
  caller passes `err`), `/no_last_cmd` (`KeyError: None` after the extrusion).
- **WALL**: the runout sensor off, the full extrusion (above), on failure the sensor on again.
- **Confidence**: high.

### `filament_err_tighten_up_event(self, eventtime)` - lines 3908-3948

Queued by `send_data` on a FILAMENT_ERR reply (G3); runs as a reactor callback.

```
3908 def filament_err_tighten_up_event(self, eventtime):
3909     logging.info('filament_err_tighten_up_event')
3910     if self.box_save.last_cmd is None:
3911         logging.warning('last_cmd is None')
             return
3913     tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
3914     num_map = {'A': 1, 'B': 2, 'C': 4, 'D': 8}
3916     while not self.printer.is_shutdown():
3918         self.communication_get_filament_sensor_state(tnn_content['addr'], 'CONNECTIONS')
3919         connections_status = self.box_state.get_Tn_inner_data(tnn_content['addr'], 'filament_sensor', subpart='connections')
3920         if connections_status & num_map[tnn_content['num']] == 0:
3921             extrude = self.toolhead.get_position()[3]
3922             logging.info('extrude = %s' % extrude)
3923             while self.toolhead.get_position()[3] - extrude < 120:
3924                 logging.info('E pos: %s' % self.toolhead.get_position()[3])
3925                 if self.printer.is_shutdown():
                         return
3927                 self.reactor.pause(self.reactor.monotonic() + 3.0)
3928             self.communication_set_box_mode(tnn_content['addr'], 'IDLE')
3929             self.communication_tighten_up_enable(tnn_content['addr'], 'ENABLE')
                 break
3932         self.reactor.pause(self.reactor.monotonic() + 5)
         else:
             return
3934     while not self.printer.is_shutdown():
3936         if self.print_stats.state != 'printing' and self.print_stats.state != 'paused':
3937             logging.info('state: %s' % self.print_stats.state)
                 return
3939         if self.heart_process_enable[tnn_content['addr'] - 1]:
3940             self.communication_get_filament_sensor_state(tnn_content['addr'], 'MATERIAL')
3941         material_status = self.box_state.get_Tn_inner_data(tnn_content['addr'], 'filament_sensor', subpart='material')
3942         if material_status & num_map[tnn_content['num']] and self.box_state.get_Tn_data(tnn_content['addr'], 'vender', tnn_content['num']) != 'none':
3943             self.communication_tighten_up_enable(tnn_content['addr'], 'DISABLE')
3944             self.box_state.Tn_data['filament'] = 1
                 return
3947         self.reactor.pause(self.reactor.monotonic() + 5)
```

- **S** `BoxAction.filament_err_tighten_up_event/no_last_cmd`, `/shutdown`, `/connection_set_printing`
  and `/connection_set_standby` (the connection bit stays set: a 5 s poll until shutdown),
  `/connection_clear` (E never advances: 3 s polls until shutdown), `/released_printing` (the
  bit clears, E advances 120 mm: IDLE, TIGHTEN_UP ENABLE, then material polls every 5 s),
  `/released_standby_loaded`, `_empty`, `_vender_none` (not printing: the state is logged, done),
  `/released_printing_loaded` (material appears with a vender: TIGHTEN_UP DISABLE, done),
  `/released_printing_loaded_vender_none` (keeps polling), `/released_printing_heart_off` (with the
  heartbeat off for the box, the material sensor is not queried and the stored value is read).
- **WALL**: 3928-3929 IDLE and TIGHTEN_UP ENABLE once the extruder has pulled 120 mm past the
  connection; 3943 TIGHTEN_UP DISABLE when new material appears while printing.
- **Behaviour to note**: with the connection bit never clearing (or E never advancing) the
  callback loops until shutdown, one greenlet per FILAMENT_ERR transition.
- **The first loop's exit**: a shutdown seen by the 3916 test returns at once (D: its true
  branch is the function's `return`, `LAB_000df88c`), while the `break` after 3929 jumps to the
  3934 loop (`LAB_000e0c24`): the first loop ends in `else: return`, and the material loop runs
  only after a release (S `/shutdown`, `/connection_set_printing`: no `is_shutdown` call after
  the one that reads `True`).
- **Confidence**: high for behaviour; the loop forms (3916, 3923, 3934) are *inference* from
  their markers and the jumps above.

### `break_move_to_cut(self)` - pw `0xdf30c` (one function), lines 3950-4008

```
3950 def break_move_to_cut(self):
3951     self.gcode.run_script_from_command('M400')
3952     if 'x' not in self.toolhead.get_status(self.reactor.monotonic())['homed_axes']:
3953         self.gcode.run_script_from_command('G28 X Y')
3954         self.gcode.run_script_from_command('BED_MESH_CLEAR')
3955     if self.get_filament_sensor_detect() is False:
(3956)       return True
3957     src_pos_x = self.toolhead.get_position()[0]
3958     self.gcode.respond_info('src_pos_x = %.2f' % src_pos_x)
(3959)
3960     if self.cut.state() is False:
3961         error(key_cutter_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3962)       return False
3963     for cut_cycle_index in range(3):
3964         self.gcode.run_script_from_command('G0 X%.2f' % self.boxcfg.cut_pos_x)
3965         self.gcode.run_script_from_command('G0 X%.2f' % (self.boxcfg.cut_pos_x + self.boxcfg.cut_push_rod))
3966         self.gcode.run_script_from_command('M400')
3967         if self.toolhead.extruder.get_heater().can_extrude and cut_cycle_index == 0:
3968             ret = self.check_and_extrude(-2, 360)
(3969)           if ret is False:
3970                 logging.warning('extrude err')
(3971)               return False
(3972)
3973         if self.cut.cut_present:
3974             self.gcode.respond_info('[box] cut to return OK')
(3975)           break
(3975-3978)  cycle_time = 0
(3975-3978)  for _ in range(3):
3979             self.reactor.pause(self.reactor.monotonic() + 1)
3980             if self.cut.cut_present:
(3981)               break
3982             cycle_time += 1
3983         if cycle_time < 3:
3984             self.gcode.respond_info('[box] cut to return_3 OK')
(3985)           break
3986         if self.cut.cut_present:
(3987)           break
3988         self.cut.cut_return_failed += 1
3989         self.gcode.respond_info('cut to return failed index: %d' % self.cut.cut_return_failed)
3990         cut_cycle_index += 1
3991     if cut_cycle_index >= 3:
3992         self.gcode.respond_info('[box] cut to return failed')
(3993)       cut_cycle_index = 0
3994     if self.cut.state() is False:
3995         error(key_cut_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(3996)       return False
(3997)
3998     if self.toolhead.extruder.get_heater().can_extrude:
3999         ret = self.check_and_extrude(3, 300, wait=False)
(4000)       if ret is False:
4001             logging.warning('extrude err')
(4002)           return False
4003         ret = self.check_and_extrude(-3, 300, wait=False)
(4004)       if ret is False:
4005             logging.warning('extrude err')
(4006)           return False
(4007)   return True
```

- **S** `BoxAction.break_move_to_cut/homed_no_filament` (`M400`, `True`),
  `/x_unhomed_no_filament` (`G28 X Y`, `BED_MESH_CLEAR`, `True`), `/y_unhomed_no_filament` (no
  `G28`), `/present` (`G0 X-6.50`, `G0 X-1.00`, retract, `check_and_extrude(3, 300)` and `(-3,
  300)`, `True`), `/absent_before` (key856, `False`), `/cycles_fail` (key841, `False`),
  `/first_retract_false`, `/push_false`, `/pull_false` (`False`), `/results_not_false`
  (`check_and_extrude` giving `0`, `None`, `'pull'`: `True`), `/cold` (no extruder moves, `True`).
- **D** Ghidra's `local_64` is both the `ret` local and the return slot. The exits to
  `LAB_000db250` return the `True` or `False` singleton (`.c` 338, 849, 1464, 2420, 2544, 2828),
  or at 2676 `ret` right after its `== &_Py_FalseStruct` test, which is `False`. Error exits return
  `NULL`.
- **Return set**: `True` at 3956 (no filament) and 4007 (also with the heater cold, or call
  results that are not `False`); `False` at 3962 (key856), 3971, 3996 (key841), 4002 and 4006;
  otherwise an exception. No call result is returned.
- **WALL**: the `G28 X Y` site (`'x'` only); `G0 X..` strokes with no `G90` and no feed rate, so
  they run in whatever mode and speed are in force (relative after a failed Z move: index, "Settled across groups", 1);
  the extruder moves; key856, key841.
- **Confidence**: high.

### `break_box_extruder_retrude(self, length)` - lines 4009-4020

```
4009 def break_box_extruder_retrude(self, length):
4010     last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
4011     self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
4012     ret = self.communication_retrude_process(last_Tnn_content['addr'], last_Tnn_content['num'], 'BUFFER')
         if ret is False:
4014         self.communication_set_box_mode(last_Tnn_content['addr'], 'IDLE')
             return
4016     ret = self.check_and_extrude(length, 300, wait=False)
         if ret is False:
4018         logging.warning('extrude err')
             return False
```

- **S** `BoxAction.break_box_extruder_retrude/ok` (`check_and_extrude(50, 300, wait=False)`,
  `None`), `/retrude_false` (IDLE again, `None`), `/extrude_false` (warning, `False`).
- **WALL**: 4011-4012 IDLE and a BUFFER retrude; 4016 an extruder move of `length` mm at 300.
- **Confidence**: high.

**`box_save.move_z`, all writers** (index, "Settled across groups", 2): `0.0` in `BoxSave.__init__`,
`error.__init__`, `BoxError.handle_event` and `z_restore`; `0.5` in `z_down`; `50.0 - act_z`
for `act_z < 50` in `z_move`, which is positive for every such `act_z`, a negative one
included (S `/z_negative`). No writer stores a negative value, so `G0 Z--<v>` in
`error.__init__` is not reachable from box.

**A failing `G0` leaves relative mode** (index, "Settled across groups", 1): `error.__init__`, `z_move`, `z_down` and
`z_restore` each send `G91`, a `G0 Z..`, then `G90`, with nothing around the `G0`; when it
raises, `G90` is never sent (S `/g0_raises` here, G1 `error.__init__/script_raises`). Stock
kinematics raise on a Z move whose end lies outside the axis limits: `Must home axis first`
while the axis is not homed, otherwise the out-of-range error (`kinematics/corexy.py:158-166`,
the same in `cartesian.py`). `z_down` tests that Z is homed and keeps its lift within
`position_max`; `z_move`, `z_restore` and `error.__init__` test neither.
