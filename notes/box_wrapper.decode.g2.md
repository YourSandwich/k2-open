# box_wrapper, behaviour, G2: config, state and files

You need this page when you check or change the options, the saved state or the files of `box_wrapper`. In plain words they
are on [`box_wrapper`](../docs/cfs/box_wrapper.md).

Part of `box_wrapper.decode.md` (index, evidence kinds, commands). Conventions as in `box_wrapper.decode.g1.md`. `S` cites
`box_wrapper.drive.g2.txt` (`tests/klipper/box_wrapper_scenarios_g2.py`). Every G2 scenario seeds the userdata directory (a `.keep` file)
so writes behave as on a printer, and lists the state files it reads or writes, so their contents before and after are part of the record.

The state-file formats are in the index ("State files"); the per-method detail is here.

## `BoxCfg`

### `__init__(self, config)` - pw `0x1be628`, impl `0x1b6808`, lines 464-558

Every config read with its default and kwargs is in `box_wrapper.init.txt` and
`init.has_extrude_pos-1.txt`; `...` stands for a constant kwarg set from there.

```
464 def __init__(self, config):
465     self.bus = config.get('bus', None)
466     if self.bus is None:
467         raise error('the bus of box is not configured, it is the name of serial_485, such as [serial_485 serial485] and bus: serial485')
468     self.has_extrude_pos = config.getint('has_extrude_pos', 0, minval=0)
469     self.filament_sensor = config.get('filament_sensor', None)
470     if self.has_extrude_pos != 1:
471         self.has_extrude_pos = 0
472     self.version = config.getint('version', ...)
473     min_x = config.getsection('stepper_x').getfloat('position_min')
474     max_x = config.getsection('stepper_x').getfloat('position_max')
475     min_y = config.getsection('stepper_y').getfloat('position_min')
476     max_y = config.getsection('stepper_y').getfloat('position_max')
477     max_temp = config.getsection('extruder').getfloat('max_temp')
478     velocity_max = config.getsection('printer').getfloat('max_velocity')
479-481 box_extrude_retry_num, extrude_err_auto_retry_set, box_first_clean_length = config.getint(...)
482     self.box_need_clean_length = config.getint('box_need_clean_length', default=80, minval=0, maxval=self.box_first_clean_length)
483     self.box_need_clean_length_max = config.getint(...)
485-491 pre_cut_pos_x/y, cut_pos_x, pre_cut_cal_pos_x, check_cut_pos_x_max/min, cut_pos_y = config.getfloat(.., minval=min_<axis>, maxval=max_<axis>)
492     self.cut_velocity = config.getfloat('cut_velocity', default=6000, minval=1200, maxval=velocity_max * 60)
493-494 cut_push_rod, Tn_retrude = config.getfloat(...)
495     self.Tn_retrude_velocity = config.getintlist('Tn_retrude_velocity', default=(360,))
496     self.Tn_extrude_temp = config.getfloat('Tn_extrude_temp', default=220, minval=180, maxval=max_temp)
497-502 nozzle_volume, max_temp_flush_times, diff_material_type_min_flush_len, flush_multiplier, flush_velocity_factor, Tn_extrude
503     self.Tn_extrude_percent = config.getintlist('Tn_extrude_percent', default=(1,))
504     self.Tn_extrude_velocity = config.getintlist('Tn_extrude_velocity', default=(360,))
505     if len(self.Tn_extrude_percent) != len(self.Tn_extrude_velocity):
506         raise config.error('Tn_extrude_percent[%s] and Tn_extrude_velocity[%s] mismatch.' % (self.Tn_extrude_percent, self.Tn_extrude_velocity))
507-516 buffer_empty_len, diff_length, extrude_material_len_for_box/_for_extruder, extrude_material_velocity, extrude_material_times, max_tube_length
517-527 clean_left_pos_x .. clean_pos_max_y = 0   (eleven attributes)
528     if self.has_extrude_pos == 1:
529         logging.info('machine has extrude pos')
530-545     the sixteen position reads (init.has_extrude_pos-1.txt), keys clean_pos_left_x/_right_x stored as clean_pos_left/_right
546-558     logging.info('self.<attr>: %s' % self.<attr>) for 13 attributes
```

- **D** 495 and 504 share one default tuple object; 482's maxval is the attribute set at 481;
  492/534 `velocity_max * 60`; 505 two `len()` calls; 506 `config.error` (configparser's
  `Error`), 467 the module's `error` class.
- **S** `BoxCfg.__init__/*` (each re-runs `__init__` on a fresh recording config):
  `/has_extrude_pos_2` reads back `0` (470-471 normalise any value but 1); `/has_extrude_pos_1`
  (the sixteen reads, 13 value logs); `/has_extrude_pos_negative`, `/has_extrude_pos_text`
  (Creality's coded `configfile` errors `key252`, `key282`); `/bus_missing` (`self.bus = None`
  stored, then `TypeError: __init__() takes exactly 6 positional arguments (2 given)` from
  `error`); `/bus_empty` (`''` passes); `/percent_mismatch` (`Error: Tn_extrude_percent[(50,
  50)] and Tn_extrude_velocity[(360,)] mismatch.`), `/percent_matched`; the bounds
  (`/need_clean_above_first`, `/cut_velocity_above_max`, `/cut_pos_x_below_min`,
  `/extrude_temp_above_max`: `key252`/`key253`, the latter with Creality's text `maximumof`);
  `/cut_pos_x_owner` (`-7.4`).
- **Note** for the surface: the `has_extrude_pos: 1` branch logs 13 values plus `machine has
  extrude pos` (`surface.md` says 15).
- **WALL** (index, motion table): `cut_pos_x` becomes `stepper_x.position_min`
  (`stepper.py:332-333`, `367-377`), which also skips the stepper_x endstop range check
  (`:334-338`) and feeds the homing-direction inference (`:349-354`).
- **Unused option**: `extrude_err_auto_retry_set` (480) has no reader in any decompile or stock
  file; G3-G5 confirm.
- **Lead for G4**: without `has_extrude_pos == 1`, `clean_pos_left`, `clean_pos_right`,
  `clean_pos_middle_y`, `safe_pos_y`, `safe_pos_x` do not exist.
- **Confidence**: high.

## `BoxSave`

`__init__(self, config)` (pw `0x1a2cd0`, impl `0x1a2360`, 990-1020) sets the 24 attributes of
`init.txt:136-159` in that order; 994 is `config.get_printer().lookup_object('gcode')`;
`move_z = 0.0`, the limits `None`.

### `save_fan(self)` / `restore_fan(self)` - `0x1a2358` / `0x1a1d94`, lines 1022-1030 / 1032-1040

```
1022 def save_fan(self):
1023     if self.output_pin_fan0 is not None:
1024         if self.fan0_last_value is None:
1025             self.fan0_last_value = self.output_pin_fan0.last_value * self.output_pin_fan0.scale
1026         self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=0.0')
1027     if self.output_pin_fan2 is not None:
1028         if self.output_pin_fan2 is not None and self.fan2_last_value is None:
1029             self.fan2_last_value = self.output_pin_fan2.last_value * self.output_pin_fan2.scale
1030         self.gcode.run_script_from_command('SET_PIN PIN=fan2 VALUE=0.0')

1032 def restore_fan(self):
1033     if self.output_pin_fan0 is not None:
1034         if self.fan0_last_value is not None:
1035             self.gcode.run_script_from_command('SET_PIN PIN=fan0 VALUE=%.2f' % self.fan0_last_value)
1036         self.fan0_last_value = None
1037     if self.output_pin_fan2 is not None:
1038         if self.fan2_last_value is not None:
1039             self.gcode.run_script_from_command('SET_PIN PIN=fan2 VALUE=%.2f' % self.fan2_last_value)
1040         self.fan2_last_value = None
```

- **S** `BoxSave.save_fan/*`: `/fan0` (`0.5 * 255` saved as `127.5`, `SET_PIN PIN=fan0
  VALUE=0.0`), `/fan0_saved` (no overwrite, command still sent), `/no_pin`, `/fan2`,
  `/fan0_no_scale`; `BoxSave.restore_fan/*`: `/fan0` (`SET_PIN PIN=fan0 VALUE=127.50`, then
  `None`), `/fan0_nothing_saved`, `/fan0_text` (`TypeError` at 1035, value kept), `/fan2`,
  `/no_pin`.
- **Dead in stock**: `output_pin_fan2` is never assigned anything but `None` (only `fan0` is
  looked up in `find_objs`), though the board defines `[output_pin fan2]`.
- **Confidence**: high.

### `save_printer_accel(self, velocity, accel, speed_factor)` / `restore_printer_accel(self)` - lines 1042-1046 / 1048-1055

```
1042 def save_printer_accel(self, velocity, accel, speed_factor):
1043     self.max_velocity = velocity
1044     self.max_accel = accel
1045     self.speed_factor = speed_factor * 6000
1046     self.gcode.run_script_from_command('M220 S100')

1048 def restore_printer_accel(self):
1049     if self.max_velocity and self.max_accel:
1050         self.gcode.run_script_from_command('G0 F%.2f' % self.max_velocity)
1051         self.gcode.run_script_from_command('M204 S%d' % self.max_accel)
1052         self.gcode.run_script_from_command('M220 S%s' % self.speed_factor)
1053         self.max_velocity = None
1054         self.max_accel = None
1055         self.speed_factor = None
```

- **D** `speed_factor * 6000` turns `gcode_move.speed_factor` (`M220 S / 6000`,
  `gcode_move.py:362-364`) back into an `M220` percentage. `speed_factor` is not tested at 1049.
- **S** `BoxSave.save_printer_accel/plain` (`M220 S100`, `6000.0` stored), `/speed_factor_none`
  (`TypeError` with the first two stored), `/speed_factor_text` (the string repeated 6000
  times); `BoxSave.restore_printer_accel/saved` (`G0 F300.00`, `M204 S5000` from `5000.7`,
  `M220 S6000.0`, all reset), `/speed_factor_none` (`M220 SNone` sent), `/nothing_saved`,
  `/accel_zero` (nothing), `/script_raises` (the `M220` raising leaves all three saved values).
- **WALL**: 1046 `M220 S100` on every save; 1050-1052 on every restore with both values set
  (motion table). `error.__init__` (G1) sends the same three under separate tests.
- **Confidence**: high.

### `recode_err(self, err, last_tnn=None, tnn=None, addr=None, vtnn=None, filament_sensor_enable=True)` - pw `0x1a08c4`, impl `0x19fb90`, lines 1057-1078

```
1057 def recode_err(self, err, last_tnn=None, tnn=None, addr=None, vtnn=None, filament_sensor_enable=True):
1058     if err not in self.error_list and err not in self.macro_error_list and err not in self.cr_break_err_list:
1059         logging.warning('err[%s] not in error_list[%s]' % (err, self.error_list))
(1060)       return
1061     if self.error is None:
1062         self.error = err
1063-1070      for each of last_tnn, tnn, addr, vtnn: if <value>: self.error_tnn['<name>'] = <value>
1071         if err not in self.macro_error_list:
1072             if tnn:
1073                 self.save_resume_tnn(tnn)
1074         logging.info('error: %s, last_tnn: %s, tnn: %s, addr: %s' % (err, last_tnn, tnn, addr))
1075         if err == 'filament_err' and filament_sensor_enable:
1076             self.gcode.run_script_from_command('SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1')
(1077)  else:
1078         logging.warning('generate new error[%s], last error[%s] do not clear' % (err, self.error))
```

- **D** all four `Contains` tests have op `3` (`not in`); the
  lists are the three of `init.txt:148-150`.
- **S** `BoxSave.recode_err/unknown`, `/none` (warning, nothing stored), `/all_args`,
  `/falsy_args` (`tnn=0`, `addr=0`, `''` are not stored and do not save a resume slot),
  `/macro_with_tnn` (no resume slot), `/cr_break_with_tnn` (resume slot), `/filament_err`
  (`SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1`), `/filament_err_sensor_off`,
  `/already_set` (warning only).
- **Indirect motion**: 1076 arms the runout sensor (`filament_switch_sensor`'s runout G-code).
- **Confidence**: high.

### The rest of `BoxSave` (lines 1080-1112)

```
1080 def clear_err(self):
1081     self.error = None
1082     self.last_err = None
1083     self.error_next_macro = []
1084     self.save_err_tnn()

1086 def get_err(self):
1087     return self.error

1089 def save_err_tnn(self, last_tnn=None, tnn=None, addr=None, vtnn=None):
1090-1093  self.error_tnn['last_tnn'|'tnn'|'addr'|'vtnn'] = <argument>
1094     logging.info('last_tnn: %s, tnn: %s, addr: %s, vtnn: %s' % (last_tnn, tnn, addr, vtnn))

1096 def find_objs(self):
(1097)   try:
1098         self.output_pin_fan0 = self.config.get_printer().lookup_object('output_pin fan0')
1099     except Exception as err:
1100         self.output_pin_fan0 = None
1101         logging.info("[box] do not define 'output_pin fan0'")

1108 def save_resume_tnn(self, tnn):
1109     self.resume_tnn = tnn

1111 def clear_resume_tnn(self):
1112     self.resume_tnn = None
```

- **S** `BoxSave.clear_err/plain` (`resume_tnn` not cleared), `/get_err/plain`,
  `/save_err_tnn/plain`, `/defaults`, `/find_objs/plain`, `/no_fan0`,
  `/save_resume_tnn/plain`, `/clear_resume_tnn/plain`.
- **`move_z` writers** (for the index, "Settled across groups", 2): `__init__` and `error.__init__` store
  `0.0`; `BoxError.handle_event` `0.0`; `BoxAction.z_down` `0.5`; `BoxAction.z_restore` `0.0`;
  `BoxAction.z_move` stores `50.0 - z` only when `z < 50.0` (*inference* until G4 drives it). No
  box writer stores a negative value; `motor_control_wrapper` neither reads nor writes it
  (its `move_z` is a local of `cmd_MOTOR_EXTRUDER_RETRY_PROCESS`, 0, 1 or 2 mm).
- **Confidence**: high.

## `CutSensor`

```
1115 def __init__(self, config, switch_pin):
1116     self.printer = config.get_printer()
1117     buttons = self.printer.load_object(config, 'buttons')
1118     self.gcode = config.get_printer().lookup_object('gcode')
1119     self.switch_pin = switch_pin
1120     self.cut_present = False
1121-1124  cut_return_failed, cut_succeed_num, cut_release_failed, cut_release_succeed = 0
1125     if self.switch_pin:
1126         buttons.register_buttons([self.switch_pin], self._button_handler)
(1127)  else:
1128         self.gcode.respond_info("[box] do not define 'switch_pin' for cutting")

1130 def _button_handler(self, eventtime, state):
1131     if state == self.cut_present:
(1132)       return
1133     self.cut_present = state
1134     if state:
1135         self.printer.send_event('v_sd:update_cut_used')

1137 def state(self):
1138     if self.cut_present:
1139         self.gcode.respond_info('[box] cut sensor detected')
(1140)       return True
(1141)  else:
1142         self.gcode.respond_info('[box] cut sensor not detected')
(1143)       return False
```

- **S** `CutSensor.__init__/switch_pin_set`, `/switch_pin_none`, `/switch_pin_empty`;
  `CutSensor._button_handler/pressed` (`cut_present` becomes the int `1`, event sent),
  `/released_at_start` (`0 == False`: nothing), `/released`, `/repeated`, `/true_after_one`
  (`True == 1`: nothing); `CutSensor.state/present`, `/absent`.
- **Type change**: `cut_present` starts as the bool `False` and holds the button's int after
  the first edge (stock `buttons.py:82`).
- **Confidence**: high.

## `BoxState`

### `__init__(self)` and the generators - lines 562-591, 593-730

```
562 def __init__(self):
564-567  Tnn_content = {}, Tn_map = {}, Tnn_map = {}, Tn_data = {}
571     self.data_parts = [19 names, init.txt]
577     self.data_upper_parts = ['filament', 'state', 'auto_refill', 'enable', 'filament_useup', 'same_material']
578-580  Tn_inner_data = {}, inner_data_parts = ['filament_sensor'], inner_data_upper_parts = ['buffer']
581     self.tn_save_data_path = os.path.join(base_dir, 'creality/userdata/box/tn_data.json')
582     self.tn_save_data = None
583     self.tn_save_data_parts = ['vender', 'remain_len', 'color_value', 'material_type', 'change_color_num']
584     self.save_parts = ['base_data', 'last_cmd', 'enable', 'tnn_map', 'last_cmd']
585-589  is_continue_print = False, material_database = os.path.join(base_dir, '.../material_database.json'),
         extrude_err = False, resume_flag = False, need_update_power_loss_info = True
590     self.lock = threading.Lock()
591     self.state_init()
```

`generate_Tnn_content` (593-600): `Tnn_content['T<b><s>'] = {'addr': b, 'num': s}`.
`generate_Tn_map` (602-612): `Tn_map['T<k>']` is the k-th of `T1A..T4D`. `generate_Tnn_map`
(614-623): the identity map. `generate_Tn_data` (625-696): the top-level keys of `init.txt`,
`Tn_data['map']` the `Tnn_map` object itself, and per box the 19 parts (the five slot lists of
four `'-1'`, `state`/`type` `'None'`, `version`/`sn`/`mode` `'-1'`, `ac` `0`,
`material_bin_status` two 12-key dicts, the rest `'None'`). `generate_Tn_inner_data`
(717-730): `buffer = None` and per box `{'filament_sensor': {'material': 0, 'connections':
0}}`. `generate_tn_save_data` (913-922): per box the five save parts as four `'-1'`.
**S** `BoxState.generate_*/plain`; the values match `init.txt`.

### `state_init(self)` - lines 733-756

```
733 def state_init(self):
734-738  self.generate_Tnn_content(); generate_Tn_map(); generate_Tnn_map(); generate_Tn_data(); generate_Tn_inner_data()
739     data = {}
740     if os.path.exists(self.tn_save_data_path):
(741)       try:
742             with open(self.tn_save_data_path, 'r') as file:
743                 data = json.load(file)
744         except Exception as err:
745             logging.error(err)
746         if data and 'base_data' in data and key_exists(data, 'change_color_num'):
748             self.tn_save_data = data.get('base_data', {})
(749)           return
750     self.tn_save_data = self.generate_tn_save_data()
751     data['base_data'] = self.tn_save_data
(752)   try:
753         with open(self.tn_save_data_path, 'w') as file:
754             json.dump(data, file)
755     except Exception as err:
756         logging.error(err)
```

- **D** 746 `'base_data' in data` with op `2`; `key_exists` is stock `util.py:162-169` (a
  search of the whole document, any depth); 751 is outside any `try`.
- **S** (`BoxState.__init__/file_*`, each building `BoxState` inside the call and returning
  `(tn_save_data is the default, Tn_data['enable'])`): `/file_missing` (defaults written),
  `/file_empty`, `/file_corrupt` (the `JSONDecodeError` logged, then overwritten),
  `/file_empty_object`, `/file_no_base_data` (defaults added, other keys kept),
  `/file_no_change_color_num` (`base_data` replaced), `/file_valid` and
  `/file_change_color_num_elsewhere` (loaded as is, no write); `/file_empty_list`,
  `/file_list`, `/file_number`, `/file_string`, `/file_null`: valid JSON that is not an object
  raises `TypeError` out of `BoxState.__init__`, so `[box]` fails to load. In every case
  `Tn_data['enable']` stays `1`: nothing loads the file's `enable` into memory.
- **Confidence**: high.

### `modify_Tn_data(self, addr, data, part, num=None, uppart=None, cmd=False)` - lines 759-782

```
759 def modify_Tn_data(self, addr, data, part, num=None, uppart=None, cmd=False):
760     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
761     if uppart is not None and uppart in self.data_upper_parts:
762         self.Tn_data[uppart] = data
(763)       return
764     if addr < 1 or addr > 4:
765         logging.warning('addr[%d] is not in range(0~3)' % addr)
(766)       return
767     Tn = 'T' + str(addr)
768     if part not in self.data_parts:
769         logging.warning('change Tn data error, has no part')
(770)       return
771     if part == 'vender' or part == 'remain_len' or part == 'color_value' or part == 'material_type' \
772             or part == 'change_color_num':
773         if num not in num_map:
774             logging.warning('change data[%s], but do not has num' % part)
(775)           return
776         self.Tn_data[Tn][part][num_map[num]] = data
777         if data != 'none':
778             self.modify_tn_save_data(addr, data, part, num)
(779)           if cmd is True:
780                 self.update_tn_save_data('base_data', save=True)
(781)   else:
782         self.Tn_data[Tn][part] = data
```

- **S** `BoxState.modify_Tn_data/*`: `/uppart_enable` (top-level store), `/uppart_map_ignored`
  (falls through), `/addr_0`, `/addr_5` (warning saying `0~3` for a 1..4 test), `/addr_none`
  (`TypeError`), `/addr_float` (`KeyError: 'T1.5'`), `/part_unknown`, `/num_none`,
  `/num_lowercase`, `/data_none_text` (memory only), `/list_part` (also into `tn_save_data`),
  `/list_part_cmd_true` (and `update_tn_save_data('base_data', save=True)`), `/list_part_cmd_1`
  (no save: 779 is `cmd is True`), `/scalar_part`.
- **Confidence**: high.

### `get_Tn_data(self, addr, part, num=None, uppart=None, log=True)` - lines 784-819

```
784 def get_Tn_data(self, addr, part, num=None, uppart=None, log=True):
785     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
786     if uppart is not None and uppart in self.data_upper_parts:
787         if uppart != 'state':
788             if log:
789                 logging.info('Tn_data[%s]: %s' % (uppart, self.Tn_data[uppart]))
790         return self.Tn_data[uppart]
791     if part not in self.data_parts:
792-794       (if log: warning 'get Tn data error, has no part') return None
795     if addr < 1 or addr > 4:
796-798       (if log: warning 'addr[%d] is not in range(0~3)' % addr) return None
799     Tn = 'T' + str(addr)
800     if part == 'vender' or part == 'remain_len':
801-807       (num not in num_map: optional warning, None) else optional info 'Tn_data[%s][%s][%s]: %s' % (Tn, part, num_map[num], value); return value
808     elif part == 'color_value' or part == 'material_type' or part == 'change_color_num':
809-815       the same, a separate copy in the binary
816     elif part != 'state':
817         if log:
818             logging.info('Tn_data[%s][%s]: %s' % (Tn, part, self.Tn_data[Tn][part]))
819     return self.Tn_data[Tn][part]
```

- **D** check order `uppart`, `part`, `addr`, `num` (`modify_Tn_data` checks `addr` before
  `part`); the getter's num warning says "change data".
- **S** `BoxState.get_Tn_data/*`: `/uppart_filament`, `/uppart_state` (no log), `/part_unknown`,
  `/addr_9`, `/num_bad`, `/list_part`, `/scalar_part`, `/state_part` (no log), `/no_log`.
- **Confidence**: high.

### Inner data, maps and save data (lines 821-986)

```
821 def modify_Tn_inner_data(self, addr, data, part, num=None, subpart=None, uppart=None):
822     num_map = {...}                                                  # unused; num is dropped
823     if uppart is not None and uppart in self.inner_data_upper_parts:
824         self.Tn_inner_data[uppart] = data
825         logging.info('Tn_inner_data[%s] = %s' % (uppart, data)); return
827     if addr < 1 or addr > 4: warning 'addr[%d] is not in range(0~3)' % addr; return
831     if part not in self.inner_data_parts: warning 'change Tn inner data error, has no part(%s)' % part; return
834     if part == 'filament_sensor':
835         subparts = ['material', 'connections']
836         if subpart not in subparts: warning 'subpart error, %s is not in range: %s' % (subpart, subparts); return
839         self.Tn_inner_data[Tn][part][subpart] = data

842 def get_Tn_inner_data(self, addr, part, num=None, subpart=None, uppart=None):
         the same checks (warning text 'get Tn inner data error, has no part'), info at 845 and 859, returns the value or None

862 def get_Tnn_map(self): return self.Tnn_map
865 def get_Tnn_content(self, tnn): return self.Tnn_content[tnn]
975 def get_box_mode(self, addr): return self.get_Tn_data(addr, 'mode')
978 def e_err_set(self): self.extrude_err = True
981 def clear_e_err(self): self.extrude_err = False

953 def modify_tn_save_data(self, addr, data, part, num):
954     num_map = {'A': 0, 'B': 1, 'C': 2, 'D': 3}
955     if addr < 1 or addr > 4: warning 'addr[%d] is not in range(0~3)' % addr; return
959     if part not in self.tn_save_data_parts: warning 'change tn save data error, has no part(%s)' % part; return
962     self.tn_save_data[Tn][part][num_map[num]] = data

964 def get_tn_save_data(self, addr, part, num):
         the same checks (part warning reuses 'get Tn inner data error, has no part'); 973 return self.tn_save_data[Tn][part][num_map[num]]

984 def clear_color_count(self):
985     [self.Tn_data[f'T{i}'].update({'change_color_num': [-1] * len(self.Tn_data[f'T{i}']['change_color_num'])})
986      for i in range(1, 5) if self.Tn_data[f'T{i}'].get('change_color_num')]
```

- **S** `BoxState.modify_Tn_inner_data/*`, `get_Tn_inner_data/*`, `get_Tnn_map/plain`,
  `get_Tnn_content/known`, `/unknown` (`KeyError`), `/keyword` (`tnn=` accepted),
  `get_box_mode/*` (`addr=` accepted), `e_err_set`, `clear_e_err`, `modify_tn_save_data/*`
  (`num` unchecked: `KeyError`), `get_tn_save_data/*` (the reused text),
  `clear_color_count/plain` (the counts become the int `-1`, not `'-1'`), `/missing_key`,
  `/not_sized` (`TypeError`).
- **Confidence**: high.

### `sync_tn_data(self, tn, material_status)` - lines 698-715

```
698 def sync_tn_data(self, tn, material_status):
699     for i in range(4):
702         if material_status & (1 << i):
703             if self.tn_save_data[tn]['vender'][i] == '-1':
704                 self.Tn_data[tn]['vender'][i] = 'unknown'
705                 if self.tn_save_data[tn]['color_value'][i] != '-1':
706                     self.Tn_data[tn]['color_value'][i] = self.tn_save_data[tn]['color_value'][i]
707                     self.Tn_data[tn]['material_type'][i] = self.tn_save_data[tn]['material_type'][i]
(708)           else:
709-712             copy vender, remain_len, color_value, material_type from tn_save_data[tn]
713                 self.Tn_data[tn]['change_color_num'][i] = self.tn_save_data[tn].setdefault('change_color_num', [-1, -1, -1, -1])[i]
(714)       else:
715             self.Tn_data[tn]['vender'][i] = 'none'
```

- **S** `BoxState.sync_tn_data/mask_a_c`, `/unknown_vender_saved_colour`,
  `/no_change_color_num` (the missing key is inserted into `tn_save_data` as an int `-1` list),
  `/mask_text` (`TypeError`).
- **Confidence**: high.

### `update_same_material_list(self)` - lines 869-911

```
869 def update_same_material_list(self):
870     index_map = {'material_type': 0, 'color_value': 1, 'tnn': 2, 'material_name': 3}
871     self.Tn_data['same_material'] = []
872     same_material_list = self.Tn_data['same_material']
873     ignore_ops = ['-1', 'none', 'unknown']
874     for Tnn, value in self.Tnn_content.items():
875-877       type, color, vender = self.get_Tn_data(value['addr'], 'material_type'|'color_value'|'vender', value['num'])
879         if vender == 'none' or vender == '-1' or type in ignore_ops or color in ignore_ops:
(881)           continue
            for each existing group: same type (==) and same colour (case-insensitive) -> append Tnn if absent, next slot
            no group matched:
(895)           name = ''
896             get_type = type[1:6]
897             logging.info('material type id: %s' % get_type)
898-910         name = base.meterialType of the first material_database.json entry whose base.id == get_type
                (os.path.exists, open 'r', json.load, .get chains; except Exception: logging.error('material database get material name: %s' % err))
911             same_material_list.append([type, color, [Tnn], name])
```

- **S** `BoxState.update_same_material_list/nothing_loaded`, `/grouped_material_database.json`
  and `/grouped_F008_material_database.json` (`#FF0000` and `#ff0000` of the same type group
  together, an `unknown`-vender slot is grouped, a `none` slot is skipped, names `PLA`/`PETG`
  from either shipped database, an unknown id gives `''`), `/database_corrupt` (logged, group
  added with `''`), `/type_not_str` (`TypeError: 'int' object is unsliceable`, Cython's text).
- **Confidence**: high (the source form of 882-895 is *inference*: a flag or `for .. else`).

### `update_tn_save_data(self, part, enable=None, tnn_map=None, last_cmd=None, save=False)` - lines 924-951

```
924 def update_tn_save_data(self, part, enable=None, tnn_map=None, last_cmd=None, save=False):
925     if part not in self.save_parts:
926         logging.warning('part[%s] is invalid' % part)
(927)       return
928     data = {}
(929)   try:
930         with self.lock:
931             with open(self.tn_save_data_path, 'r') as file:
932                 data = json.load(file)
933     except Exception as err:
934         logging.error(err)
935-942  data['base_data' | 'last_cmd' | 'enable' | 'tnn_map'] = self.tn_save_data | last_cmd | enable | tnn_map   (by part)
943     logging.info('part: %s, enable: %s, tnn_map: %s, last_cmd: %s, data: %s' % (part, enable, tnn_map, last_cmd, data))
944     if save:
945         logging.info('save data: %s' % str(data))
(946)       try:
947             with self.lock:
948                 with open(self.tn_save_data_path, 'w') as file:
949                     json.dump(data, file)
950         except Exception as err:
951             logging.error(err)
```

- **S** `BoxState.update_tn_save_data/part_invalid`, `/read_only` (`save=False` reads and logs
  only), `/enable_saved`; with the file set just before the call: `/file_missing` and
  `/file_corrupt` replace the whole file with the one key (`{"last_cmd": "T2B"}`,
  `{"tnn_map": {"T1A": "T2B"}}`): `base_data` and the rest are lost; `/file_list` (`TypeError`
  to the caller, nothing written); `/keeps_other_keys`.
- **Locking**: the read and the write each hold `self.lock`, not the pair; `state_init` and the
  stock readers take none.
- **Confidence**: high.

## Material database readers (`BoxAction`)

The four readers share one skeleton; the table gives what differs.

```
<line> def <reader>(self, tnn=None, type=None):
         if tnn is None and type is None:
             logging.warning('last_tnn is none'); return <fallback>
         _type = type
         if _type is None:
             Tnn_content = self.box_state.get_Tnn_content(tnn)
             _type = self.box_state.get_Tn_data(Tnn_content['addr'], 'material_type', Tnn_content['num'])
             if _type is None or _type == 'None':
                 logging.warning('failed to obtain consumable type'); return <fallback>
         _type = _type[1:6]
         <result> = None
         try:
             if os.path.exists(self.material_database):
                 with open(self.material_database, 'r') as file:
                     data = json.load(file)
                     material_list = data.get('result', {}).get('list', [])
                     for i in range(len(material_list)):
                         material_id = material_list[i].get('base', {}).get('id', None)
                         <value> = material_list[i].get(<section>, {}).get(<key>, None)
                         if material_id is not None and <value> is not None and material_id == _type:
                             <result> = <convert>(<value>); break
         except Exception as err:
             logging.error(<error text> % err)
         if <result> is None:
             logging.warning(<fail text>); return <fallback>
         logging.info(<ok text> % <result>)
         return <result>
```

| Reader (lines) | `<section>.<key>` | `<convert>` | `<fallback>` | texts |
|----------------|-------------------|-------------|--------------|-------|
| `get_material_target_temp` (2774-2809) | `kvParam.nozzle_temperature` | `int` | `self.boxcfg.Tn_extrude_temp` | `'material database get nozzle temp: %s'`, `'get material target temp fail'`, `'get next material temp: %d'` |
| `get_material_target_max_temp` (2811-2846) | `base.maxTemp` | `int` | `self.boxcfg.Tn_extrude_temp` | `'.. get nozzle max temp: %s'`, `'get material target max temp fail'`, `'get next material max temp: %d'` |
| `get_material_type` (2848-2883) | `base.meterialType` (sic) | none | `None` | `'material database get nozzle temp: %s'` (copied), `'get material base type fail'`, `'get next material type: %s'` |
| `get_material_max_extrusion_speed` (2900-2936) | `kvParam.filament_max_volumetric_speed` | `float(v) / 2.4`, after `self.gcode.respond_info('max_volumetric_speed: %s' % v)` | `None` | `'.. get extrusion speed: %s'`, `'get material extrusion speed fail'`, `'get material extrusion speed: %d'` |

- **S** per reader, with each shipped database (`/type_hit_generic`, `/type_hit_f008`): the
  slot type `'101001'` (`type[1:6] == '01001'`, Hyper PLA) gives `220`, `240`, `'PLA'`,
  `9.583..` (`23 / 2.4`) from both files; `/type_miss_*` and `/type_is_id_*` (the bare id
  `'01001'` does not match: the stored type must carry one character before the id) fall back;
  `get_material_target_temp/*` and `get_material_type/*`: `/no_arguments`, `/database_missing`,
  `/database_corrupt`, `/database_list` (logged, fallback), `/tnn_lookup` (slot type
  `'106002'`: `250`, `'PETG'`), `/tnn_short_type`, `/tnn_none_type`, `/tnn_unknown`
  (`KeyError`), `/type_int` (`TypeError: 'int' object is unsliceable`).
- **The slot-type format**: the database is matched only when the stored type is one character
  followed by the 5-character `base.id`. What a real RFID read stores is G3's
  (`ParseData.get_rfid` gives the raw text) and live.
- **Every call re-reads the whole database file.**
- **Confidence**: high.

### `get_flush_temp(self, last_tnn, current_tnn)` / `get_flush_max_temp(..)` - lines 2885-2891 / 2893-2898

```
2885 def get_flush_temp(self, last_tnn, current_tnn):
2887     last_temp = self.get_material_target_temp(type=self.remain_material.type)
2888     next_temp = self.get_material_target_temp(current_tnn)
2889     flush_temp = max(last_temp, next_temp)
2890     self.gcode.respond_info('flush_temp: %d' % flush_temp)
2891     return last_temp, next_temp, flush_temp
```

`get_flush_max_temp` is the same with `get_material_target_max_temp` and `'flush_max_temp: %d'`.

- **D** `last_tnn` is never read (the pw drops it); the previous material is
  `self.remain_material.type`; 2889 is Cython's inlined `max` (`cython_build.md`): the two
  arguments are local names, so the call order is the source's.
- **S** `BoxAction.get_flush_temp/no_remain_material` (`AttributeError`: `remain_material` is
  `None` after init), `/pla_to_petg` `(220, 250, 250)`, `/petg_to_pla`, `/same`,
  `/unknown_last` (`last_tnn is none` path); `get_flush_max_temp/*` (`/unknown_last` gives
  `(220, 240, 240)`: the "max" fallback is the target temperature).
- **Confidence**: high.

### `get_flush_velocity(self, last_tnn, current_tnn)` and `_get_nozzle_diameter(self, baseline_nozzle=0.4)` - lines 2938-2981, 2983-3000

```
2938 def get_flush_velocity(self, last_tnn, current_tnn):
2943     baseline_nozzle = getattr(self.boxcfg, 'baseline_nozzle_diameter', 0.4) or 0.4
2944     nozzle_diameter = self._get_nozzle_diameter(baseline_nozzle)
2952     next_speed = self.get_material_max_extrusion_speed(current_tnn)
2953     if next_speed:
2954         logging.info('next material max extrusion speed: %.2f mm/s' % next_speed)
(2955)   else:
(2956)       try:
2957             logging.info('try to get extrusion speed from config')
2958             next_speed = self.boxcfg.Tn_extrude_velocity[0] / 60
2959         except Exception:
2960             logging.info('set extrusion speed to 360 as default')
(2961)           next_speed = 6
2963     base_speed = min(next_speed * 60, 360)
(2965)   scale = 1.0
2967     if baseline_nozzle <= 0:
2968         logging.warning('baseline_nozzle invalid, fallback scale=1')
(2969)   else:
2970         scale = nozzle_diameter / baseline_nozzle
2973     adjusted_speed = base_speed * scale
2975     velocity = [adjusted_speed]
2976     percent = [1]
2978     logging.info('flush_velocity: next=%.2f base=%.2f nozzle=%.2f(base=%.2f) scale=%.3f feed=%.1f(mm/min)' % (next_speed, base_speed, nozzle_diameter, baseline_nozzle, scale, velocity[0]))
2981     return velocity, percent

2983 def _get_nozzle_diameter(self, baseline_nozzle=0.4):
(2985)   nd = None
(2986)   try:
2988         extruder = self.printer.lookup_object('extruder')
2989         if extruder:
2990             nd = getattr(extruder, f'_{extruder.__class__.__name__}__nozzle_diameter', None)
2991             logging.info('get nozzle diameter: user_nozzle_diameter %.2f' % nd)
2992     except Exception:
2993         logging.info('get nozzle diameter: user_nozzle_diameter not found, fallback to default')
2996     if nd is None or nd <= 0:
2997         logging.info('get nozzle diameter: invalid value, fallback to default')
(2998)       return baseline_nozzle
(3000)   return nd
```

- **D** `baseline_nozzle_diameter` exists on no `BoxCfg`, so 2943 is `0.4`; 2990 reads stock
  `PrinterExtruder`'s mangled `__nozzle_diameter` (`kinematics/extruder.py:200-203`).
- **S** `BoxAction._get_nozzle_diameter/nozzle_0_6`, `/nozzle_zero`, `/no_extruder`,
  `/other_class` and `/nozzle_text` (a missing or text diameter logs "not found" through the
  `%.2f` `TypeError`, then `nd <= 0` raises out); `BoxAction.get_flush_velocity/database_hit`
  (`9.58` mm/s, capped to `360` mm/min), `/database_miss` (`Tn_extrude_velocity[0] / 60`),
  `/no_velocity_config` (`6`), `/nozzle_0_6` (scale `1.5`: `540` mm/min),
  `/baseline_0_6`.
- **Confidence**: high.

### `get_flush_len(self, scv, tcv)` - lines 3005-3012

```
3005 def get_flush_len(self, scv, tcv):
3006     if self.convert_scv(scv) is False or self.convert_tcv(tcv) is False:
(3007)       return None
3008     flush_volume = self.ffi_lib.get_flushing_volume(self.scv[0], self.tcv[0])
3009     self.gcode.respond_info('flush_volume: %d, nozzle_volume: %d' % (flush_volume, self.boxcfg.nozzle_volume))
3010     flush_len = self.material_volume_to_length(flush_volume + self.boxcfg.nozzle_volume) * self.boxcfg.flush_multiplier
3011     self.gcode.respond_info('flush_len: %f' % flush_len)
(3012)   return flush_len
```

- **S** on stock's real `c_helper.so`: `BoxAction.get_flush_len/red_to_blue` (volume `237`,
  length `175.0`), `/white_to_black` (`80`), `/black_to_white` (`560`), `/same` (`60`, the
  floor: length `101.25`), `/scv_text`, `/tcv_text` (`None`, no FFI call), `/scv_tuple_2` (the
  converter's own `TypeError`). The colour reaching here is three ints; the string parsing is
  in G5's callers.
- **Confidence**: high.

### `cal_flush_list(self, src_length, cal_length)` - lines 3014-3049

```
3014 def cal_flush_list(self, src_length, cal_length):
(3015)   remain_length = src_length
3016     if src_length <= self.boxcfg.box_need_clean_length_max:
3017         if src_length >= self.boxcfg.box_first_clean_length:
3019             cal_length.append(src_length)
(3020)       else:
3022             cal_length.append(self.boxcfg.box_first_clean_length)
(3023)   else:
3025         cal_length.append(self.boxcfg.box_first_clean_length)
3026         remain_length -= self.boxcfg.box_first_clean_length
(3027)       count = 1
3028         while remain_length >= self.boxcfg.box_need_clean_length:
3030             cal_length.append(self.boxcfg.box_need_clean_length)
3031             remain_length -= self.boxcfg.box_need_clean_length
3032             count += 1
3033         if count == 1 and remain_length > 0:
3035             cal_length.append(self.boxcfg.box_need_clean_length)
3036         elif count >= 2 and remain_length > 0:
3038             remain_everage = (remain_length - (self.boxcfg.box_need_clean_length_max - self.boxcfg.box_first_clean_length)) / (count - 1)
3039             if remain_length <= self.boxcfg.box_need_clean_length_max - self.boxcfg.box_need_clean_length:
3041                 cal_length[count - 1] += remain_length
3042             elif remain_everage > self.boxcfg.box_need_clean_length_max - self.boxcfg.box_need_clean_length:
3044                 cal_length.append(self.boxcfg.box_need_clean_length)
(3045)           else:
3047                 cal_length[0] = self.boxcfg.box_need_clean_length_max
3048                 for i in range(count - 1):
3049                     cal_length[i + 1] += remain_everage
```

- **S** (defaults first 90, need 80, max 100; each scenario returns the list):
  `BoxAction.cal_flush_list/src_0`, `/src_50`, `/src_90` -> `[90]`; `/src_95` -> `[95]`;
  `/src_100` -> `[100]`; `/src_101` .. `/src_170` -> `[90, 80]`; `/src_171` -> `[90, 81]`;
  `/src_180` -> `[90, 90]`; `/src_250` -> `[90, 80, 80]`; `/src_260` -> `[90, 80, 90]`;
  `/src_400` -> `[100, 100.0, 100.0, 100.0]`; `/src_1000` -> `[100]` and eleven `81.8..`;
  `/list_not_empty` (appends to what the caller had); `/src_none`; `/need_max_95`
  (`[90, 80, 80, 80, 80]` for 400).
- **`box_need_clean_length: 0`** (allowed by `minval=0`): above `box_need_clean_length_max` the 3028
  loop never ends (S `/need_0_over_max`, stopped by the driver's timeout after 2 s); within it the
  method returns as usual (S `/need_0_within_max`, `[100]`).
- **Confidence**: high.

## `box_heater.json` (`MultiColorMeterialBoxWrapper`)

```
5530 def dump_dry_state(self):
5531     with open(self.box_action.dry_record_file, 'w') as f:
5532         material_bin_status = {key: value.get('material_bin_status') for key, value in self.box_state.Tn_data.items() if key in ('T1', 'T2', 'T3', 'T4')}
5533         dry_run_info = {info.num: info.to_dict() for info in self.box_action.dry_running_info}
5534         material_bin_status.update(dry_run_info)
5535         json.dump(material_bin_status, f)

5537 def load_dry_state(self):
(5538)   try:
5539         with open(self.box_action.dry_record_file, 'r') as f:
5540             record_data = json.load(f)
5541     except FileNotFoundError:
5542         logging.warning(f'Dry state file not found, skipping: {self.box_action.dry_record_file}'); return
5544     except json.JSONDecodeError as e:
5545         logging.error(f'Failed to parse dry state JSON: {e}'); return
5547     except Exception as e:
5548         logging.error(f'Unexpected error loading dry state: {e}'); return
(5550)   sync_keys = ('auto_dry_enable', 'auto_humidity_enable')
5551     for key, value in record_data.items():
5552         if key in ('T1', 'T2', 'T3', 'T4'):
5553             tgt_bins = self.box_state.Tn_data.get(key, {}).get('material_bin_status', [])
5554             for tgt, src in zip(tgt_bins, value):
5555                 tgt.update({k: src.get(k, 0) for k in sync_keys})
5556         elif key in ('1', '2', '3', '4'):
5557             box_idx = int(key) - 1
5558             self.box_action.dry_running_info[box_idx] = DryRunInfo(**value)
```

- **S** `MultiColorMeterialBoxWrapper.dump_dry_state/plain` (the file written);
  `load_dry_state/file_missing`, `/file_corrupt` (logged, nothing changed), `/file_list`
  (`AttributeError` out: only the read is guarded), `/restore` (the bins' two flags restored,
  missing ones as `0`; `DryRunInfo('1', ..)` rebuilt with `is_running` back to `False`),
  `/info_null`, `/info_unknown_key`, `/bins_not_iterable` (each raises out).
- **Confidence**: high.

## Flushing sign (`BoxAction`)

```
1269 def has_flushing_sign(self):
1270     if os.path.exists(self.flushing_sign):
1271         os.remove(self.flushing_sign)
(1272)       return True
(1273)   return False

1276 def set_flushing_sign(self):
1277     self.gcode.run_script_from_command('M400')
1278     self.gcode.run_script_from_command('SET_LIMITS')
1279     self.gcode.run_script_from_command('M400')

1281 def reset_flushing_sign(self):
1282     self.gcode.run_script_from_command('M400')
1283     self.gcode.run_script_from_command('RESTORE_LIMITS')
1284     self.gcode.run_script_from_command('M400')
```

- **S** `BoxAction.has_flushing_sign/present` (`True`, the file removed), `/absent`;
  `set_flushing_sign/plain`, `reset_flushing_sign/plain`.
- **D** despite the names, only `has_flushing_sign` touches the file; no writer of it exists in
  the blob or the rootfs (live item). Its reader is stock `homing.py:376-377`: a `True` makes
  `G28` run `LEAVE_FLUSH_AREA` first.
- **WALL** (motion table): `SET_LIMITS` sets the X/Y limits from the `stepper_x`/`stepper_y`
  config ranges (`gcode_move.py:96-101`), past `cut_pos_x`; `RESTORE_LIMITS` restores them
  (`:103-104`); `LEAVE_FLUSH_AREA` is the board macro `FORCE_MOVE STEPPER=stepper_y
  DISTANCE=100 VELOCITY=50` (`sensorless.cfg:134-136`).
- **Confidence**: high.
