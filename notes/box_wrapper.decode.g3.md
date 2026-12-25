# box_wrapper, behaviour, G3: transport

You need this page when you check or change what `box_wrapper` sends to the box and how it waits for the answer. In plain
words that is on [CFS protocol](../docs/cfs/protocol.md).

Part of `box_wrapper.decode.md` (index, evidence kinds, commands). Conventions as in `box_wrapper.decode.g1.md`. `S` cites the stock record
`box_wrapper.drive.g3.txt` (`tests/klipper/box_wrapper_scenarios_g3.py`). All G3 methods are below; `motor_send_data` was decoded first, for `motor_control_wrapper`.

The scenarios run the real `BoxAction` with its real `ParseData` and `BoxState`, `print_stats` a stub in state
`standby` (it is `None` until `klippy:ready`), and replace whole `BoxState` dicts with builders that reproduce
`init.txt`'s values (`BoxState.__init__/g3_state_builders` proves each equal). Transport calls a response makes
(`communication_*`) are recorders; their own decode is further down. A request `data_send` is `addr len state cmd
data..` (G1 frames), so `data_send[DATA_POS - 1]`, read by `get_cmd_num` and the arms below, is its first data byte.

## `BoxAction`

### `enable_heart_process(self, tnn)` / `disable_heart_process(self, tnn)` - `0x3b620` / `0x3b974`, lines 1255-1257 / 1259-1261

```
1255 def enable_heart_process(self, tnn):
1256     addr = int(tnn[1]) - 1
1257     self.heart_process_enable[addr] = True

1259 def disable_heart_process(self, tnn):
1260     addr = int(tnn[1]) - 1
1261     self.heart_process_enable[addr] = False
```

- **D** the two impls differ only in `Py_True`/`Py_False`; only character 1 of `tnn` is read.
- **S** `BoxAction.enable_heart_process/T2A` (index 1), `disable_heart_process/T2A`, `/T0` (index
  `-1`: box 4), `/T15` (index 0), `/T5A` (`IndexError`), `/TXA` (`ValueError`).
- **Confidence**: high.

### `_handle_shutdown(self)` / `_handle_ready(self)` - `0x359f0` / `0x358c8`, lines 1263-1264 / 1266-1267

```
1263 def _handle_shutdown(self):
1264     self.is_shutdown = True

1266 def _handle_ready(self):
1267     self.is_shutdown = False
```

- **S** `BoxAction._handle_shutdown/plain`, `_handle_ready/plain`. `is_shutdown` starts `True`
  (`init.txt`); the heartbeat reads `printer.is_shutdown()` instead.
- **Confidence**: high.

### `find_objs(self)` - `0x198844`, lines 1286-1293

Called by `MultiColorMeterialBoxWrapper.find_objs` (a `klippy:ready` handler, G5).

```
1286 def find_objs(self):
1287     self.toolhead = self.printer.lookup_object('toolhead')
1288     self.gcode_move = self.printer.lookup_object('gcode_move', None)
1289     self._serial = self.printer.lookup_object('serial_485 ' + 'serial485')
1290     self.print_stats = self.printer.lookup_object('print_stats')
1291     if self.boxcfg.filament_sensor is not None:
1292         self.filament_switch_sensor = self.printer.lookup_object('filament_switch_sensor ' + self.boxcfg.filament_sensor)
1293     self.remain_material = self.printer.lookup_object('filament_rack').remain_material
```

- **D** 1289 adds two constants, `'serial_485 '` and `'serial485'`: `boxcfg.bus` is not read.
  1291 is `is not None`.
- **S** `BoxAction.find_objs/plain` (five lookups, `gcode_move` with default `None`),
  `/filament_sensor` (`[box] filament_sensor: fs` adds `filament_switch_sensor fs`),
  `/bus_other` (`[box] bus: other485` still looks up `serial_485 serial485`), `/rack_missing`
  (the exception leaves `toolhead`, `gcode_move`, `_serial`, `print_stats` bound and
  `remain_material` `None`), `/serial_missing` (stops after `gcode_move`). A failed lookup in
  stock raises key122 (`klippy.py:90-95`) out of the ready handler, so klippy shuts down.
- **`remain_material`** (index, "Settled across groups", 3): bound once, to the value `filament_rack.remain_material`
  holds at `klippy:ready`. It is `None` afterwards only if the rack's attribute is `None` then
  (the rack's decode), or the ready handler failed (shutdown).
- **Confidence**: high.

### `update_same_material_list(self, eventtime)` / `update_tn_save_data(self, eventtime)` - `0x197c9c` / `0x37100`, lines 1295-1296 / 1298-1299

```
1295 def update_same_material_list(self, eventtime):
1296     self.box_state.update_same_material_list()

1298 def update_tn_save_data(self, eventtime):
1299     self.box_state.update_tn_save_data('base_data', save=True)
```

- **D** the reactor callbacks `process_msg` and `update_state_process` queue; `eventtime` is
  unused. The `BoxState` methods they call are G2's.
- **S** `BoxAction.update_tn_save_data/plain` (`tn_data.json` written with the slot vender
  `'V'`), `BoxAction.update_same_material_list/plain`.
- **Confidence**: high.

### `process_msg(self, data_send, msg)` - pw `0x213718`, impl `0x1cf074`, lines 1392-1638

Called by `ret_parse_process` 1655 for a reply whose status byte is `OK`. Statement lines are
the ones D reports (`/* py N */` up to 1535, `local_14c = 0x5xx` stores after it); a line in
parentheses reports nothing and is placed from the gaps.

```
1392 def process_msg(self, data_send, msg):
1393     cmd = self.parse.get_key_from_value(Box_cmd, self.parse.parse_num_to_byte(msg[CMD_POS]))
1394     logging.info('cmd: %s' % cmd)
(1395)   if cmd is None:
1396         logging.warning('ret cmd is none')
(1397)       return
1398     if cmd == 'GET_RFID':
1399         rfid = self.parse.get_rfid(msg)
1400         for key, value in rfid.items():
1401             ret = self.rfid_check(value)
(1402)           if ret is False:
1404                 error(key_rfid_err % (value, msg[ADDR_POS], key), self.gcode, self.reactor,
                           self.print_stats.state, self.box_save)
1405                 vender = self.box_state.get_tn_save_data(msg[ADDR_POS], 'vender', key)
1406                 if vender == 'unknown':
1407                     self.box_state.modify_Tn_data(msg[ADDR_POS], vender, 'vender', key)
1408                     color_value = self.box_state.get_tn_save_data(msg[ADDR_POS], 'color_value', key)
1409                     if color_value != 'unknown' and color_value != '-1':
1410                         self.box_state.modify_Tn_data(msg[ADDR_POS], color_value, 'color_value', key)
1411                         material_type = self.box_state.get_tn_save_data(msg[ADDR_POS], 'material_type', key)
1412                         self.box_state.modify_Tn_data(msg[ADDR_POS], material_type, 'material_type', key)
(1413)               else:
1414                     self.box_state.modify_Tn_data(msg[ADDR_POS], 'unknown', 'vender', key)
1415                     self.box_state.modify_Tn_data(msg[ADDR_POS], 'unknown', 'color_value', key)
1416                     self.box_state.modify_Tn_data(msg[ADDR_POS], 'unknown', 'material_type', key)
(1417)           else:
1418                 self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'vender', key)
1419                 if value != 'none':
1420                     self.box_state.modify_tn_save_data(msg[ADDR_POS], value, 'vender', key)
1421                 if value != 'unknown' and value != 'none':
1422                     self.box_state.modify_Tn_data(msg[ADDR_POS], value[17:24], 'color_value', key)
1423                     self.box_state.modify_tn_save_data(msg[ADDR_POS], value[17:24], 'color_value', key)
1424                     self.box_state.modify_Tn_data(msg[ADDR_POS], value[11:17], 'material_type', key)
1425                     self.box_state.modify_tn_save_data(msg[ADDR_POS], value[11:17], 'material_type', key)
1427                 elif value == 'none':
1428                     self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'color_value', key)
1429                     self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'material_type', key)
1430                 elif value == 'unknown':
1431                     if self.box_state.get_Tn_data(msg[ADDR_POS], 'color_value', key) == '-1':
1432                         color_value = self.box_state.get_tn_save_data(msg[ADDR_POS], 'color_value', key)
1433                         if color_value != 'unknown' and color_value != '-1':
1434                             self.box_state.modify_Tn_data(msg[ADDR_POS], color_value, 'color_value', key)
1435                             material_type = self.box_state.get_tn_save_data(msg[ADDR_POS], 'material_type', key)
1436                             self.box_state.modify_Tn_data(msg[ADDR_POS], material_type, 'material_type', key)
1437         self.reactor.register_callback(self.update_tn_save_data)
1438         self.reactor.register_callback(self.update_same_material_list)
1440         preloading_slots = self.parse.get_cmd_num(data_send, 'CHAR')
1441         if preloading_slots:
1442             check_func = self.generate_check_preloading_scrap_slot_func(msg[ADDR_POS], preloading_slots)
1443             self.reactor.register_callback(check_func)
1444     elif cmd == 'GET_REMAIN_LEN':
1445         remain_len = self.parse.get_remain_len(data_send, msg)
1446         for key, value in remain_len.items():
1447             if value == '255':
1448                 logging.info(f'GET_REMAIN_LEN value is 255, addr: {msg[ADDR_POS]}, key: {key}, '
                                  f'likely means the data is unavailable, skip updating')
(1449)               continue
1450             self.box_state.modify_Tn_data(msg[ADDR_POS], value, 'remain_len', key)
1451             self.box_state.modify_tn_save_data(msg[ADDR_POS], value, 'remain_len', key)
1452         self.reactor.register_callback(self.update_tn_save_data)
1453     elif cmd == 'MEASURING_WHEEL':
1454         measuring_wheel = self.parse.get_measuring_wheel(data_send, msg)
1455         logging.info('measuring_wheel = %d' % measuring_wheel)
1456         self.box_state.modify_Tn_data(msg[ADDR_POS], measuring_wheel, 'measuring_wheel')
1457     elif cmd == 'GET_FILAMENT_SENSOR_STATE':
1458         sensor_state = msg[DATA_POS]
1459         sensor_map = ['material', 'connections']
1460         self.box_state.modify_Tn_inner_data(msg[ADDR_POS], sensor_state, 'filament_sensor',
                                                 subpart=sensor_map[data_send[DATA_POS - 1]])
1461     elif cmd == 'GET_VERSION_SN':
1462         version = '.'.join(chr(x) for x in msg[DATA_POS:DATA_POS + 3])
1463         sn = ''.join(chr(x) for x in msg[DATA_POS + 3:-1])
1464         self.box_state.modify_Tn_data(msg[ADDR_POS], version, 'version')
1465         self.box_state.modify_Tn_data(msg[ADDR_POS], sn, 'sn')
1466         logging.info('version: %s, sn: %s' % (version, sn))
1467     elif cmd == 'GET_BOX_STATE':
1468         addr = msg[ADDR_POS]
1469         box_type = self.box_state.get_Tn_data(addr, 'type')
1470         if box_type == 'CFS-Pro':
1471             tn_index = f'T{addr - BoxProtol.START_ADDR + 1}'
1473             status = self.parse.get_box_status(msg)
1478             self.dry_status = status
1479             addr = msg[ADDR_POS]
1480             self.box_state.modify_Tn_data(addr, status.temperature, 'temperature')
1481             self.box_state.modify_Tn_data(addr, status.dry_and_humidity, 'dry_and_humidity')
1482             self.box_state.modify_Tn_data(addr, status.mode, 'mode')
1483             self.box_state.modify_Tn_data(addr, status.ac_connected, 'ac')
1485             left_material_bin = self.box_state.Tn_data[tn_index]['material_bin_status'][0]
1486             right_material_bin = self.box_state.Tn_data[tn_index]['material_bin_status'][1]
1487             left_material_bin['temperature'] = status.temp_left
1488             left_material_bin['dry_and_humidity'] = status.humidity_left
1489             right_material_bin['temperature'] = status.temp_right
1490             right_material_bin['dry_and_humidity'] = status.humidity_right
1491             left_material_bin['humidity_fan_on'] = status.left_humidity_fan_on
1492             right_material_bin['humidity_fan_on'] = status.right_humidity_fan_on
1494             communication_addr = msg[ADDR_POS]
1496             self.box_state.Tn_data[tn_index]['material_bin_status'][0] = left_material_bin
1497             self.box_state.Tn_data[tn_index]['material_bin_status'][1] = right_material_bin
1498             if status.fault_left or status.fault_right:
1499                 base_addr = communication_addr - BoxProtol.START_ADDR + 1
1501                 fault_map = ((1, key_dry_heater_component_failed_err), (2, key_dry_fan_fault_err),
1502                              (4, key_dry_ntc_sensor_fault_err), (8, key_dry_ntc_sensor_fault_err),
1505                              (16, key_dry_over_temperature_err), (32, key_dry_heating_timeout_err))
1509                 bin_configs = ((self.dry_running_info[base_addr - 1].running_mode[0], status.fault_left, 'L'),
1510                                (self.dry_running_info[base_addr - 1].running_mode[1], status.fault_right, 'R'))
1512                 for mode, fault_val, side in bin_configs:
1513                     if mode:
1514                         mode_str = 'ACTIVE' if mode == 1 else 'AUTO'
1515                         for bitmask, err_key in fault_map:
1516                             logging.info(f'check fault, addr: {communication_addr}, side: {side}, mode: {mode_str}, '
                                              f'bitmask: 0x{bitmask:x}, fault_val: 0x{fault_val:x}')
1517                             if fault_val & bitmask:
1518                                 logging.info(f'fault detected, addr: {communication_addr}, side: {side}, '
                                                  f'mode: {mode_str}, bitmask: 0x{bitmask:x}, fault_val: 0x{fault_val:x}')
1519                                 self.gcode.respond_raw(err_key % (base_addr, side, mode_str))
1520                                 if side == 'L':
1521                                     self.dry_running_info[base_addr - 1].error_happened[0] = 1
(1522)                               else:
1523                                     self.dry_running_info[base_addr - 1].error_happened[1] = 1
1525                 self.dry_running_info[base_addr - 1].running_mode[0] = 0
1526                 self.dry_running_info[base_addr - 1].running_mode[1] = 0
1528             self.box_state.modify_Tn_data(msg[ADDR_POS], str(status.rfid_scrap_status), 'slot_rfid_scrap')
(1530)       else:
1532             temperature = msg[DATA_POS] if msg[DATA_POS] < 128 else msg[DATA_POS] - 256
1533             dry_and_humidity = msg[DATA_POS + 1] if msg[DATA_POS + 1] < 128 else msg[DATA_POS + 1] - 256
1534             if dry_and_humidity < 0 or dry_and_humidity > 100:
1535                 error(key_dry_and_humidity_err % dry_and_humidity, self.gcode, self.reactor,
1536                       self.print_stats.state, self.box_save)
1537             mode = msg[DATA_POS + 3]
(1538)           try:
1539                 slot_rfid_scrap = msg[DATA_POS + 5]
1540             except Exception as e:
1541                 logging.warning(f'GET_BOX_STATE parse slot_rfid_scrap failed, set default value 0, error: {e}')
(1542)               slot_rfid_scrap = 0
1543             self.box_state.modify_Tn_data(msg[ADDR_POS], str(temperature), 'temperature')
1544             self.box_state.modify_Tn_data(msg[ADDR_POS], str(dry_and_humidity), 'dry_and_humidity')
1545             self.box_state.modify_Tn_data(msg[ADDR_POS], str(mode), 'mode')
1546             self.box_state.modify_Tn_data(msg[ADDR_POS], str(slot_rfid_scrap), 'slot_rfid_scrap')
1547             logging.info('GET_BOX_STATE slot_rfid_scrap: %s' % slot_rfid_scrap)
1550     elif cmd == 'GET_BUFFER_STATE':
1551         buffer_state = msg[DATA_POS]
1552         self.gcode.respond_info('buffer_state: 0x%x' % buffer_state)
1553         if buffer_state == 0:
1554             self.gcode.respond_info('middle')
1555         elif buffer_state == 1:
1556             self.gcode.respond_info('full')
1557         elif buffer_state == 2:
1558             self.gcode.respond_info('empty')
1559         self.box_state.modify_Tn_inner_data(msg[ADDR_POS], buffer_state, None, uppart='buffer')
1560     elif cmd == 'GET_BOX_MODE':
1561         mode = msg[DATA_POS]
1562         self.box_state.modify_Tn_data(msg[ADDR_POS], str(mode), 'mode')
1563     elif cmd == 'GET_HARDWARE_STATUS':
1564         eeprom_status = msg[DATA_POS]
1565         dry_and_humidity_status = msg[DATA_POS + 1]
1566         measuring_wheel_status = msg[DATA_POS + 2]
1567         buffer_status = msg[DATA_POS + 3]
1568         left_rfid_card_status = msg[DATA_POS + 4]
1569         right_rfid_card_status = msg[DATA_POS + 5]
1571         if eeprom_status & 3 != 0:
1572             error(key_eeprom_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state, self.box_save)
1573         if dry_and_humidity_status & 3 != 0:
1574             error(key_dry_and_humidity_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state, self.box_save)
1575         if measuring_wheel_status & 3 != 0:
1576             error(key_measuring_wheel_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state, self.box_save)
1577         if buffer_status & 3 != 0:
1578             error(key_buffer_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
1579         if left_rfid_card_status & 3 != 0:
1580             error(key_left_rfid_card_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state, self.box_save)
1581         if right_rfid_card_status & 3 != 0:
1582             error(key_right_rfid_card_err % msg[ADDR_POS], self.gcode, self.reactor, self.print_stats.state, self.box_save)
1584     elif cmd == 'GET_DRY_MODE':
1585         num = msg[DATA_POS]
1586         addr = msg[ADDR_POS]
1587         box_index = addr - BoxProtol.START_ADDR
1588         tn_index = f'T{box_index + 1}'
(1589)       try:
1590             dry_mode = msg[DATA_POS + 1]
1591             temp = msg[DATA_POS + 2]
1592             humidity = msg[DATA_POS + 3]
1593             time_high = msg[DATA_POS + 4]
1594             time_low = msg[DATA_POS + 5]
1595             time_value = (time_high << 8) | time_low
1596             material_bin = self.box_state.Tn_data[tn_index]['material_bin_status'][num - 1]
1598             total_time = material_bin.get('total_time')
1599             if total_time:
1600                 material_bin['progress'] = int((total_time - time_value) * 100 / total_time)
1601                 progress = material_bin.get('progress')
1603                 if progress == 100 and dry_mode == 0:
1604                     ret = self.communication_get_box_state(addr)
1605                     error_flags = self.dry_running_info[box_index].error_happened
1606                     self.communication_set_dry_mode(addr, bytes([0]), bytes([num]), 0, 0, 0)
1607                     material_bin.update({'progress': 101, 'total_time': 0})
1608                     if error_flags[num - 1] == 1:
1609                         material_bin['reason'] = 2
1610                     elif material_bin.get('reason') != 1:
1611                         ac = self.box_state.get_Tn_data(box_index + 1, 'ac')
1612                         if ac == 0:
1613                             self.gcode.respond_raw(key_dry_heater_ac_not_plugged_err % (box_index + 1,))
1614                             material_bin['reason'] = 2
(1615)                       else:
1616                             material_bin['reason'] = 0
1617                             last_dry_mode = material_bin['mode']
1618                             if last_dry_mode == 1:
1619                                 self.communication_get_filament_sensor_state(addr, 'MATERIAL')
1620                                 material_status = self.box_state.get_Tn_inner_data(addr, 'filament_sensor',
                                                                                         subpart='material')
1621                                 if num == 1 and material_status & 3 != 0:
1622                                     material_bin['reason'] = 3
1623                                 elif num == 2 and material_status & 12 != 0:
1624                                     material_bin['reason'] = 3
1625                     error_flags[num - 1] = 0
1626                     self.dry_running_info[box_index].is_running = False
1628                 material_bin['target_temp'] = temp
1629                 material_bin['left_time'] = time_value
1630                 material_bin['mode'] = dry_mode
1632             logging.info(f'ldh material_bin update:{material_bin}')
1633             self.box_state.Tn_data[tn_index]['material_bin_status'][num - 1] = material_bin
1635         except Exception as e:
1636             logging.exception(e)
```

- **D** `BoxAction_process_msg@0x1cf074` (61k decompiled lines). The exit block `XDECREF`s the 58
  locals in `co_varnames` order (V), which pins each Python local to its C slot. The ten command
  tests are `PyUnicode_Equals(cmd, n_<NAME>, 2)`, each reached only when the one before is false:
  an `if/elif` chain; every arm ends at the one exit, so the function returns `None` or raises.
  1395 is an identity test with `None`, 1402 with `False` (`if (puVar15 == &_Py_FalseStruct)`).
  1406 is `== 'unknown'` with the 1407 block on the equal side, the opposite of what the names
  suggest (S below). 1409, 1421 and 1433 are `!=` pairs with short-circuit. 1422-1425 slice
  with Cython's cached slices, C indices 17/24 and 11/17. 1501-1506 is a tuple of six tuples, the
  NTC key twice (bits 4 and 8); 1516/1518 format `bitmask` and `fault_val` with spec `'x'`.
  1525/1526 run once after the `for`, whenever 1498 is true. GET_HARDWARE_STATUS: six `if`s,
  each `(x & 3) != 0` (`PyInt_AndObjC` then `PyInt_NeObjC`), each error arm jumping to the next
  test; `key_buffer_err` is passed without `%`. 1585-1588 sit before `ExceptionSave`, so their
  errors propagate; the handler matches `Exception` only. 1600 is a true division then `int()`.
  There is no `Raise` in the function: every `error(..)` is built and dropped.
- **D** genexprs (`0x39a78` 1462, `0x39984` 1463): `msg` from the closure, `chr` per item; the
  1463 slice is `msg[DATA_POS + 3:-1]` (`has_cstop` with `-1`, from the disassembly of its
  `PyObject_GetSlice` call, `0x19227c`-`0x1922a4`; the decompile drops that argument).
- **S, command byte**: `process_msg/cmd_unknown` (`0x30`: `cmd: None`, `ret cmd is none`,
  nothing else), `/cmd_without_arm` (`CREATE_CONNECT`) and `/cmd_extrude_without_arm`
  (`EXTRUDE_PROCESS`: only the 1394 log), `/msg_short` (`IndexError` at 1393), `/msg_str`
  (`TypeError` from `parse_num_to_byte`). Commands with an arm: the ten above; every other name
  only logs.
- **S, GET_RFID** (`get_rfid` and `rfid_check` recorders):
  - `/GET_RFID_valid`: vender, then `value[17:24]` as colour and `value[11:17]` as material type,
    each in `Tn_data` and saved twice (once by `modify_Tn_data` itself, G2 777-778, once by the
    `modify_tn_save_data` after it); the three callbacks queued.
  - `/GET_RFID_valid_no_slot_mask`: request byte 0, no `check_func`. `/GET_RFID_valid_two_slot_mask`:
    `['A', 'B']` to `generate_check_preloading_scrap_slot_func(1, ['A', 'B'])`.
  - `/GET_RFID_check_zero`, `/GET_RFID_check_none`: `rfid_check` returning `0` or `None` takes the
    valid branch (1402 is `is False`).
  - `/GET_RFID_short_value`: a 5-character value stores `''` as colour and type, no error.
  - `/GET_RFID_none`: `'none'` written to the three `Tn_data` parts, nothing saved.
  - `/GET_RFID_unknown_current_unset_saved_colour`: current colour `'-1'`, saved colour usable:
    colour and type restored from the save. `/GET_RFID_unknown_current_set`: current colour set,
    nothing more. `/GET_RFID_unknown_saved_minus1`: nothing to restore. In all three `'unknown'`
    itself is saved as the vender.
  - `/GET_RFID_invalid_saved_default`: `error(key843)` (respond_raw, `last_err`, no G-code), then
    `'unknown'` written to vender, colour and type. `/GET_RFID_invalid_saved_unknown`: a saved
    vender `'unknown'` restores the saved colour and type instead;
    `/GET_RFID_invalid_saved_unknown_no_colour`: only the vender. So the save of an `'unknown'`
    read (above) is what the next invalid read restores from.
  - `/GET_RFID_invalid_no_print_stats`: `AttributeError` at 1404 before `klippy:ready`.
  - `/GET_RFID_slot_e`: `modify_Tn_data` warns, then `KeyError: 'E'` from
    `modify_tn_save_data`. `/GET_RFID_empty`: only the callbacks. `/GET_RFID_parser_none`:
    `AttributeError` at 1400. `/GET_RFID_real_parser`: the real `get_rfid` on `A:<value>;`.
- **S, the other arms**: `/GET_REMAIN_LEN_four` (`'255'` logged and skipped, `'0'` stored),
  `/GET_REMAIN_LEN_no_mask` (only the callback); `/MEASURING_WHEEL_read` (stores the float
  `10.75`, logs `measuring_wheel = 10`), `/MEASURING_WHEEL_other_sub` (`0`);
  `/GET_FILAMENT_SENSOR_STATE_material`, `/_connections`, `/_pos_2` (`IndexError` at 1460 for a
  request byte 2); `/GET_VERSION_SN_ascii` (`'1.0.5'`, `'SN1234'`), `/_raw` (control characters
  stored as they come), `/_short` (one data byte: the version slice runs into the CRC byte,
  `'1.Ì'`); `/GET_BOX_STATE_plain`, `/_negative` (`-16`, humidity `-1` builds `error(key853)`
  and continues), `/_humidity_101` (error), `/_humidity_100` (no error), `/_no_scrap_byte`
  (caught, warning, `'0'`), `/_no_mode_byte` (`IndexError` at 1537, uncaught);
  `/GET_BOX_STATE_pro_*` (CFS-Pro: `dry_status` set; per side with a truthy `running_mode`,
  each of bits 1, 2, 4, 8, 16, 32 logs, `respond_raw`s its key and sets `error_happened`; mode
  `1` is `ACTIVE`, other truthy `AUTO`; `running_mode` reset to `[0, 0]` whenever a fault byte
  is non-zero, also when no listed bit is set, `/_fault_bit_6_only`); `/GET_BUFFER_STATE_0..3`;
  `/GET_BOX_MODE_plain`; `/GET_HARDWARE_STATUS_ok`, `/_all` (six errors in source order, none
  raised, `last_err` the last), `/_bit_2` (bit 2 is not a fault), `/_buffer` (key860 without a
  value).
- **S, GET_DRY_MODE** (transport recorders): `/GET_DRY_MODE_no_total_time` (bin rewritten as
  is), `/_progress` (`70`, target temp, left time, mode), `/_done_error_flag` (`reason` 2, the
  flag and `is_running` cleared), `/_done_ac_unplugged` (key875, `reason` 2), `/_done_reason_1`
  (kept), `/_done_ac_mode_0` (`reason` 0), `/_done_ac_mode_1_material` and
  `/_done_bin_2_material` (`reason` 3 from material bits `& 3` / `& 12`), `/_done_ac_mode_1_empty`
  (`reason` 0), `/_still_drying_mode` (progress 100 but `dry_mode` 1: no finish), `/_bin_0`
  (`num` 0 updates bin 2 through `[-1]`), `/_bin_3` and `/_addr_5` (`IndexError`, `KeyError:
  'T5'` caught by 1635, logged, return `None`). Every finish sends GET_BOX_STATE and
  SET_DRY_MODE `(addr, b'\x00', bytes([num]), 0, 0, 0)` from inside the response being handled.
- **Callbacks**: four `reactor.register_callback` (stock `reactor.py`, run once at `NOW`):
  `update_tn_save_data` (1437, 1452), `update_same_material_list` (1438), and `check_func`
  (1443), whose body is `check_preloading_scrap_slot` (G4).
- **WALL**: no frame here drives a motor. Every `error(..)` built here (key843, key853,
  key858-862) is in `error.__init__`'s early-return list (G1 136-139): message and `last_err`
  only, as every S above shows. The `check_func` callback reaches `check_preloading_scrap_slot`,
  which builds `error(key890)`, not early-returned: motion table, settled with G4.
- **Confidence**: high for every arm S drives; the `0x08` reply to a
  GET_FILAMENT_AND_BUFFER_STATE request (`Box_cmd` maps `0x08` to GET_FILAMENT_SENSOR_STATE
  first, so 1460 indexes `sensor_map` with that request's byte) is reachable or not by the
  `communication_get_filament_and_buffer_state` request byte, below.

### `timeout_process(self, addr)` - pw `0x3f9fc`, impl `0x3ee24`, lines 1639-1646

```
1639 def timeout_process(self, addr):
1640     state = self.box_state.get_Tn_data(addr, 'state')
1641     if state == 'connect':
1642         if self.box_state.Tn_data['enable'] == 1:
1644             error(key_timeout % addr, self.gcode, self.reactor, self.print_stats.state, self.box_save)
1645         self.box_state.modify_Tn_data(addr, data='disconnect', part='state')
```

- **D** `BoxAction_timeout_process@0x3ee24`: `PyUnicode_Equals(state, n_connect, 2)`;
  `Tn_data['enable']` through `PyInt_EqObjC(.., 1)`; the error built and dropped; 1645 inside
  the 1641 block with `data=`/`part=` keywords.
- **S** `timeout_process/connected` (key831, then `'disconnect'`), `/connected_disabled` (only
  `'disconnect'`), `/connected_printing_saved` (below), `/connected_no_print_stats`
  (`AttributeError` at 1644, state not changed), `/not_connected` (nothing), `/addr_5`
  (`get_Tn_data` warns and gives `None`: nothing).
- **WALL**: key831 is not early-returned, so `error.__init__` runs its G-code:
  `/connected_printing_saved` (state `printing`, `move_z` 2.0 and the three saved limits) sends
  `G91`, `G0 Z-2.00 F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`, `G0 F300.00`, `M204 S5000`,
  `M220 S6000.0`, `PAUSE`, `M400`, and clears the four saved values. Trigger: a transport timeout
  (`send_data`, below) while the box is `connect`-ed and `enable` is `1` (its default).
- **Confidence**: high.

### `ret_parse_process(self, data_send, msg)` - pw `0x19182c`, impl `0x190a6c`, lines 1647-1657

```
1647 def ret_parse_process(self, data_send, msg):
1648     msg_pos = {'HEAD': 0, 'ADDR': 1, 'LEN': 2, 'STATE': 3, 'CMD': 4, 'DATA': 5}
1649     msg_string = ' '.join(hex(x) for x in msg)
1650     logging.info('msg: %s' % msg_string)
1651     ret_state = msg[msg_pos['STATE']]
1652     ret_key = self.parse.get_key_from_value(state, ret_state)
1653     logging.info('state: %s[0x%x]' % (ret_key, ret_state))
1654     if ret_state == state['OK']:
1655         self.process_msg(data_send, msg)
(1656)  return ret_key
```

- **D** `BoxAction_ret_parse_process@0x190a6c`: 1654 a generic `RichCompare(.., 2)`; the
  `process_msg` result is dropped and the exit returns the 1652 value.
- **S** `ret_parse_process/ok` (`process_msg` runs, `'OK'` returned), `/crc_err` (`'CRC_ERR'`,
  no `process_msg`), `/state_not_named` (`None`, logged `state: None[0x6]`), `/empty` and
  `/short` (`IndexError` at 1651 after the 1650 log), `/str` (`TypeError` from `hex` in the
  genexpr).
- **Confidence**: high.

### `generate_auto_get_rfid_func(self, addr, num)` - `0x3ab5c`, nested `function` `0x3fbb0`, lines 1658-1662

```
1658 def generate_auto_get_rfid_func(self, addr, num):
1659     def function(eventtime):
1660         self.communication_get_rfid(addr, num)
1661         self.communication_get_remain_len(addr, num)
(1662)   return function
```

- **D** `addr`, `num`, `self` in the closure; `eventtime` unused. `BoxAction.__init__` binds the
  60 closures `auto_get_rfid_addr<1..4>_num<1..15>` (`init.txt`); `update_state_process` 1969
  queues one by name.
- **S** `BoxAction.generate_auto_get_rfid_func/call` (`(2, 5)` then `function(7.0)` asks
  `communication_get_rfid(2, 5)` and `communication_get_remain_len(2, 5)`),
  `/bound_addr4_num8` (the closure `__init__` bound).
- **Confidence**: high.

### `motor_send_data(self, addr, cmd, timeout, state=b'\x00', data=b'', retries_en=True)` - pw `0x190684`, impl `0x18fab0`, lines 1665-1675

```
1665 def motor_send_data(self, addr, cmd, timeout, state=b'\x00', data=b'', retries_en=True):
1667     if len(data) == 0:
1668         data_send = addr + self.parse.parse_num_to_byte(len(cmd) + 2) + state + cmd
(1669)   else:
1670         data_send = addr + self.parse.parse_num_to_byte(len(cmd) + len(data) + 2) + state + cmd + data
1671     logging.info('data_send: %s' % data_send)
1672     gcode = self.printer.lookup_object('gcode')
1673     params = self._serial.cmd_send_data_with_response(data_send, timeout, retries_en=retries_en)
1674     gcode.respond_info('data_send:%s recv_result:%s' % (str(data_send), str(params)))
1675     return params or b''
```

- **D** `BoxAction_motor_send_data@0x18fab0`: impl parameters `self, addr, cmd, timeout, state,
  data, retries_en`; py 1667 `PyObject_Size(data)`, the empty arm first; py 1668/1670 the
  `PyNumber_Add` chain in this order; py 1673 a `(data_send, timeout)` tuple and a
  `{retries_en: ..}` dict; py 1674 two `str()` calls; py 1675 `IsTrue(params)` choosing
  `params` or `b''`. Locals `data_send gcode params` (V).
- **S** `BoxAction.motor_send_data/no_data` (`(b'\x01', b'\x10', 5)` sends `b'\x01\x03\x00\x10'`),
  `/with_data` (`b'\x01\x05\x05\x10\xaa\xbb'`, `retries_en=False` passed on), `/keywords`,
  `/two_byte_cmd` (LEN counts `len(cmd)`), `/reply_none` and `/reply_empty` (return `b''`),
  `/int_addr` (`TypeError` after the length byte), `/length_256` (`ValueError` from
  `parse_num_to_byte` before anything is sent), `/length_255`, `/serial_unset`
  (`AttributeError` while `_serial` is still `None`, before `klippy:ready`).
- **Frame**: `[addr, LEN, state, cmd.., data..]`, `LEN = len(cmd) + len(data) + 2`, with no
  `F7` head and no CRC (layer 0 adds them); it reaches the bus through
  `Serial_485_Wrapper.cmd_send_data_with_response`, whose keying, retries and blocking are in
  `serial_485_wrapper.decode.md`.
- **Logs and console**: `logging.info('data_send: %s' % data_send)` and a `respond_info` echo
  of both byte strings on every call.
- **WALL**: every call sends a frame to a box-bus device; whether it moves a motor depends on
  the caller's `cmd` and `data` (motion table in the index).
- **Confidence**: high.

### `update_state_process(self, addr, data)` - pw `0x181494`, impl `0x1723d4`, lines 1893-2021

Called only by `send_data` 2172 for an `UPDATE_STATE` reply: `addr = params[1]`, `data =
params[5:9]` (one byte per slot A-D: 0 unchanged, 1 insert, 2 extract, 3 completed).

```
1893 def update_state_process(self, addr, data):
1896     data_map = {'unchanged': 0, 'insert': 1, 'extract': 2, 'completed': 3}
1897     num_map = {0: 'A', 1: 'B', 2: 'C', 3: 'D'}
1898     data_string = ' '.join(hex(x) for x in data)
1899     logging.info('update_state_process, data: %s' % data_string)
1900     for num in range(4):
1901         if self.box_save.preloading_en:
1902             if data[num] == data_map['insert']:
1903                 if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
1905                     vender = self.box_state.get_tn_save_data(addr, 'vender', num_map[num])
1906                     if vender == '-1':
1907                         self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
1908                         self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
1909                         self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
1911                     elif vender == 'unknown':
1912                         self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
1913                         color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
1914                         if color_value != 'unknown' and color_value != '-1':
1915                             self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
1916                             material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
1917                             self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
1922                     elif self.check_printing_used_material(addr, num_map[num]):
1923                         self.box_state.modify_Tn_data(addr, vender, 'vender', num_map[num])
1924-1929                  (remain_len, color_value, material_type: get_tn_save_data then modify_Tn_data each)
(1930)                   else:
1933                         self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
1934                         self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
1935                         self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
(1936)               else:
1937                     self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
1938             elif data[num] == data_map['extract']:
1939                 self.box_state.modify_Tn_data(addr, 'none', 'vender', num_map[num])
1940             elif data[num] == data_map['completed']:
1941                 if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
1943-1954              (as 1905-1917)
(1955)                   else:
1957-1963                  (restore vender, remain_len, color_value, material_type from the save; no check)
(1964)               else:
1967                     func_name = 'auto_get_rfid_addr' + str(addr) + '_num' + str(1 << num)
(1968)                   try:
1969                         func = getattr(self, func_name)
1970                         self.reactor.register_callback(func)
1971                     except Exception as err:
1972                         logging.warning(err)
(1973)       else:
1974             if data[num] == data_map['insert'] or data[num] == data_map['completed']:
1975                 if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
1977-2004              (as 1905-1935)
(2005)               else:
2006                     self.box_state.modify_Tn_data(addr, 'unknown', 'vender', num_map[num])
2008                     vender = self.box_state.get_tn_save_data(addr, 'vender', num_map[num])
2009                     if vender == 'unknown':
2010                         color_value = self.box_state.get_tn_save_data(addr, 'color_value', num_map[num])
2011                         if color_value != 'unknown' and color_value != '-1':
2012                             self.box_state.modify_Tn_data(addr, color_value, 'color_value', num_map[num])
2013                             material_type = self.box_state.get_tn_save_data(addr, 'material_type', num_map[num])
2014                             self.box_state.modify_Tn_data(addr, material_type, 'material_type', num_map[num])
(2015)                           continue
2016                     self.box_state.modify_Tn_data(addr, 'unknown', 'color_value', num_map[num])
2017                     self.box_state.modify_Tn_data(addr, 'unknown', 'material_type', num_map[num])
2018             elif data[num] == data_map['extract']:
2019                 self.box_state.modify_Tn_data(addr, 'none', 'vender', num_map[num])
2020     self.reactor.register_callback(self.update_tn_save_data)
2021     self.reactor.register_callback(self.update_same_material_list)
```

- **D** `BoxAction_update_state_process@0x1723d4`: `for num in range(4)` over a C counter; each
  test a generic `==` against the `data_map` value; the `if/elif/else` nesting rebuilt from the
  jump targets (the elided ranges repeat the shown statements with their own parts; every arm is
  driven below). 1969 is `getattr` with no default (`FUN_00033814`, Cython's `__Pyx_GetAttr`).
- **S** `BoxAction.update_state_process/pre_*` (`preloading_en` truthy) and `/no_pre_*`:
  insert while printing or paused with the saved vender `'-1'` (three `'unknown'`), `'unknown'`
  (colour and type restored when the saved colour is usable, `_no_colour` otherwise), another
  value with `check_printing_used_material` true (all four restored) or falsy (three
  `'unknown'`); insert not printing with preloading: only the vender `'unknown'`; extract:
  vender `'none'`; completed while printing: as insert, but another saved vender restores all
  four without the check; completed not printing: the `auto_get_rfid_addr<addr>_num<1 << num>`
  callback queued (`/pre_completed_standby`, `_slot_d` gives `num8`), and for `addr` 5 the
  `AttributeError` is logged as a warning; bytes 0 and 7 do nothing. Without preloading an
  insert or completed while not printing first writes `'unknown'` as the vender, which saves
  it, so 2008 always reads `'unknown'` back and 2009's false arm cannot run for a box 1..4:
  `/no_pre_insert_standby_saved_other` restores the colour of a slot whose saved vender was
  `'V'`, and that saved vender is now `'unknown'`. `/short_data` (`IndexError` at slot D after
  slot A's writes, no callbacks), `/no_print_stats` (`AttributeError` before `klippy:ready`).
- **Confidence**: high.

### `send_data(self, addr, cmd, timeout, state=b'\xff', data=b'', report_err=True)` - pw `0x171d60`, impl `0x1615dc`, lines 2024-2192

```
2024 def send_data(self, addr, cmd, timeout, state=b'\xff', data=b'', report_err=True):
(2025)   data_send = None
2026     num_map = {1: 'A', 2: 'B', 4: 'C', 8: 'D', 0: '0', 15: '0'}
2027     if len(data) == 0:
2028         data_send = addr + self.parse.parse_num_to_byte(len(cmd) + 2) + state + cmd
(2029)   else:
2030         data_send = addr + self.parse.parse_num_to_byte(len(cmd) + len(data) + 2) + state + cmd + data
2031     send_data_string = ' '.join(hex(x) for x in data_send)
2032     logging.info('data_send: %s' % send_data_string)
2033     times = 1 if timeout >= TIMEOUT_MAX else 5
(2034)   while True:
2035         params = self._serial.cmd_send_data_with_response(data_send, timeout)
2036         if cmd == Box_cmd['COMMUNICATION_TEST']:
2037             ret = params[DATA_POS] if params else None
(2038)           return ret
(2039)       if params is None:
2040             if cmd == Box_cmd['GET_BOX_STATE']:
(2041)               return None
2043             self.timeout_process(int.from_bytes(addr, byteorder='big'))
(2044)           return False
2045         ret_state = self.ret_parse_process(data_send, params)
2046         if cmd == Box_cmd['EXTRUDE_PROCESS']:
2051             self.extrude_process_ret_state = ret_state
2052         if ret_state == 'OK':
(2053)           return True
2055         elif ret_state == 'PARAMS_ERR':
2056             error(key_params_err % send_data_string, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(2057)           return False
2058         elif ret_state == 'CRC_ERR' or ret_state == 'LENGTH_ERR':
2060             if times < 0:
(2061)               return False
2062             times -= 1
(2063)           continue
2064         elif ret_state == 'STATE_ERR':
2065             if cmd == Box_cmd['EXTRUDE_PROCESS'] and report_err:
2066                 logging.warning('[warning] cmd: %s, state: %s, report_err: %s' % (cmd, ret_state, report_err))
(2067)               return True
2068             error(key_state_err % (int.from_bytes(addr, byteorder='big'), int.from_bytes(cmd, byteorder='big')), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2069             self.box_save.recode_err('state_err', addr=params[ADDR_POS])
2070             self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2071)           return False
2072         elif ret_state == 'EXTRUDE_ERR1':
2073             if cmd != Box_cmd['GET_BOX_STATE'] and report_err:
2074                 error(key_extrude_err1 % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2075                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2076)           return False
2077         elif ret_state == 'EXTRUDE_ERR5' and report_err:
2078             if cmd != Box_cmd['GET_BOX_STATE']:
2079                 error(key_extrude_err4 % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2080                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2081)           return False
2082         elif ret_state == 'EXTRUDE_ERR6':
(2083)           return False
2087         elif ret_state == 'EXTRUDE_ERR7' and report_err:
2088             if cmd != Box_cmd['GET_BOX_STATE']:
2089                 error(key_joint_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
2090                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2091)           return False
2092         elif ret_state == 'EXTRUDE_ERR8':
(2093)           return False
2096         elif ret_state == 'EXTRUDE_ERR9':
(2097)           return False
2100         elif ret_state == 'EXTRUDE_ERR10':
(2101)           return False
2105         elif ret_state == 'RETRUDE_ERR1' and report_err:
2106             logging.warning('failed to retreat to buffer empty limit')
(2107)           return False
2108         elif ret_state == 'RETRUDE_ERR2' or ret_state == 'RETRUDE_ERR6' or (ret_state == 'RETRUDE_ERR7' and report_err):
2109             if cmd != Box_cmd['GET_BOX_STATE'] and report_err:
2110                 if self.get_filament_sensor_detect():
2111                     error(key_retrude_err6 % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode, self.reactor, self.print_stats.state, self.box_save)
(2112)               else:
2113                     tmp = data[0] if data[0] in num_map else 0
2114                     error(key_retrude_err1 % (int.from_bytes(addr, byteorder='big'), num_map[tmp]), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2115                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2116)           return False
2117         elif ret_state == 'RETRUDE_ERR3' and report_err:
2119             if cmd != Box_cmd['GET_BOX_STATE']:
2120                 error(key_retrude_err2 % int.from_bytes(addr, byteorder='big'), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2121                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2122)           return False
2123         elif ret_state == 'EXTRUDE_ERR4':
2124             if cmd != Box_cmd['GET_BOX_STATE']:
2125                 error(key_filament_err % (int.from_bytes(addr, byteorder='big'), num_map[data[0]]), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2126                 self.box_state.Tn_data['filament'] = 0
2127                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2128)           return False
2129         elif ret_state == 'RETRUDE_ERR4' or ret_state == 'RETRUDE_ERR5':
2130             if self.box_save.last_cmd:
2131                 last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
2132                 error(key_filament_err % (int.from_bytes(addr, byteorder='big'), last_Tnn_content['num']), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2133                 self.box_state.Tn_data['filament'] = 0
2134                 self.box_save.error_tnn['addr'] = params[ADDR_POS]
(2135)               return False
2137             logging.warning('last_cmd is None')
(2138)           return True
2139         elif ret_state == 'FILAMENT_ERR':
2140             if self.Tn_action_flag:
2141                 logging.warning('Tn_action_flag is %s' % self.Tn_action_flag)
(2142)           else:
2143                 if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
2144                     self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
2145                 if self.box_save.last_cmd:
2146                     if self.box_save.box_filament_err is False:
2147                         self.box_save.box_filament_err = True
2148                         self.reactor.register_callback(self.filament_err_tighten_up_event)
2150                     if self.box_state.get_Tn_data(0, 0, num=0, uppart='auto_refill'):
2151                         if self.print_stats.state == 'printing' or self.print_stats.state == 'paused':
2152                             if self.is_use_ending_material is False:
2153                                 self.is_use_ending_material = True
2154                                 self.box_save.recode_err('filament_err', self.box_save.last_cmd, self.box_save.last_cmd, addr=params[ADDR_POS])
2155                                 logging.info('filament err')
(2156)                           return True
2158                     last_Tnn_content = self.box_state.get_Tnn_content(self.box_save.last_cmd)
2159                     error(key_filament_err % (int.from_bytes(addr, byteorder='big'), last_Tnn_content['num']), self.gcode, self.reactor, self.print_stats.state, self.box_save)
2160                     self.box_state.Tn_data['filament'] = 0
2161                     self.box_save.recode_err('filament_err', self.box_save.last_cmd, self.box_save.last_cmd, addr=params[ADDR_POS])
2163                     self.gcode.run_script('BOX_EXTRUSION_ALL_MATERIALS')
(2164)                   return False
(2165)               else:
2166                     logging.warning('FILAMENT_ERR, last_cmd is None')
(2167)           return True
2168         elif ret_state == 'UPDATE_STATE':
2169             msg_pos = {'HEAD': 0, 'ADDR': 1, 'LEN': 2, 'STATE': 3, 'CMD': 4, 'DATA': 5}
2170             msg_data = params[msg_pos['DATA']:msg_pos['DATA'] + 4]
2171             msg_addr = params[msg_pos['ADDR']]
2172             self.update_state_process(msg_addr, msg_data)
(2173)           return True
2174         elif ret_state == 'SPEED_ERR':
2175             if self.box_save.error != 'filament_err' and self.box_save.last_cmd is not None:
2176                 error(key_speed_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
2177                 self.box_save.recode_err('empty_print', tnn=self.box_save.last_cmd)
(2178)           return False
2179         elif ret_state == 'ENWIND_ERR':
2180             if self.box_save.error != 'filament_err' and self.box_save.last_cmd is not None:
2181                 if self.box_state.get_Tn_data(0, 0, uppart='filament_useup') == 0:
2182                     self.box_state.modify_Tn_data(0, 1, 0, uppart='filament_useup')
2183                 if self.box_state.resume_flag:
2185                     logging.warning('wait resume end')
(2186)                   return False
2187                 self.box_save.recode_err('empty_print', tnn=self.box_save.last_cmd)
2188                 error(key_enwind_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(2189)           return False
2190         elif ret_state == 'MOTOR_LOAD_ERR' and report_err:
2191             error(key_load_err, self.gcode, self.reactor, self.print_stats.state, self.box_save)
(2192)       return False
```

`error(.., ..)` above is `error(<message>, self.gcode, self.reactor, self.print_stats.state,
self.box_save)`, built and dropped (no `Raise` in the function).

- **D** `BoxAction_send_data@0x1615dc`: the state chain is `PyUnicode_Equals(ret_state,
  n_<NAME>, 2)` in source order; an `X and report_err` test that fails on `report_err` falls to
  the next test (`elif`, not a nested `if`); 2108 and 2129 are `or` chains. The constant tuples
  at 2143/2144/2150 are `(0, 0)` and `(0, 1, 0)` (disassembly of their `PyTuple_Pack`, the
  legend prints them short). 2146 and 2152 are `is False`, 2175/2180 `is not None`. 2163 is
  `run_script`, not `run_script_from_command`. The source holds no statement for 2047-2050,
  2083-2086, 2093-2095, 2097-2099, 2101-2104 (the EXTRUDE_ERR8, ERR9 and ERR10 arms at 2092, 2096 and
  2100 are separate tests, each returning `False` with no call), 2118, 2149, 2157, 2162, 2184.
- **S, request and timeouts** (`BoxAction.send_data/*`, serial layer scripted): `/ok` and
  `/ok_no_data` (frames `01 04 ff 0c 01` and `01 03 ff 0c`: `[addr, LEN, state, cmd, data..]`,
  default state `FF`), `/ok_extrude` (`extrude_process_ret_state = 'OK'`), `/timeout_box_state`
  (`None`, no `timeout_process`), `/timeout_other` (`timeout_process(1)`, `False`),
  `/timeout_connected` (key831, the box `'disconnect'`), `/extrude_state_not_named` and
  `/state_not_named` (`False`), `/test_reply` (COMMUNICATION_TEST returns `params[5]`, `7`),
  `/test_error_state` (also `7`: no state check), `/test_timeout` and `/test_empty_reply`
  (`None`), `/test_short_reply` (`IndexError`), `/serial_unset`, `/data_str`, `/timeout_none`.
- **S, resends**: `/crc_then_ok` (CRC_ERR, LENGTH_ERR, OK: three identical sends, `True`),
  `/crc_exhausted` (7 identical sends, `False`), `/crc_exhausted_timeout_3600` (3).
- **S, error states**: `/params_err` (key834 with the hex request, `False`),
  `/state_err_extrude` (`True`, warning only), `/state_err_extrude_no_report` and
  `/state_err_box_state` (key840, `recode_err('state_err', addr=1)`, `error_tnn['addr']`),
  `/extrude_err1` (key835 `[1, "A"]`), `_no_report` and `_box_state` (nothing, `False`),
  `_no_data` (`IndexError`), `_slot_3` (`KeyError: 3`), `_slot_15` (`"0"`), `/extrude_err5`
  (key838, slot `B`), `/extrude_err6`, `8`, `9`, `10` (nothing), `/extrude_err7` (key844),
  `/extrude_err4` (key839 slot `D`, `Tn_data['filament'] = 0`), `_box_state` (nothing),
  `/retrude_err1` (warning), `/retrude_err2_sensor` (key865), `/retrude_err6_no_sensor_slot_3`
  (key849 slot `"0"`), `/retrude_err7_no_report`, `/retrude_err2_no_report` (nothing),
  `/retrude_err3` (key850), `/retrude_err4_last_cmd` (key839 with `T1A`'s slot),
  `/retrude_err5_no_last_cmd` (`True`), `/motor_load_err` (key857), `_no_report` (nothing).
  The `IndexError`/`KeyError` rows for EXTRUDE_ERR4/5 and RETRUDE_ERR2/6/7 follow from the same
  `num_map[data[0]]` expression (D); S drives them for EXTRUDE_ERR1.
- **S, FILAMENT_ERR**: `/filament_err_tn_action` (warning, `True`),
  `/filament_err_no_last_cmd_useup_0` (`filament_useup` set to 1, `True`),
  `/filament_err_printing_refill` (tighten-up callback queued, `box_filament_err`,
  `recode_err('filament_err', 'T1A', 'T1A', addr=1)` with its `SET_FILAMENT_SENSOR .. ENABLE=1`,
  `is_use_ending_material`, `True`), `_again` (nothing more, `True`), `/filament_err_standby`
  and `/filament_err_printing_no_refill` (key839, `recode_err`, then
  `run_script('BOX_EXTRUSION_ALL_MATERIALS')`, `False`; while printing key839's constructor also
  sends `PAUSE`, `M400`), `/filament_err_heartbeat` (the same for a GET_BOX_STATE request).
- **S, the rest**: `/update_state` (`update_state_process(1, b'\x00\x00\x00\x00')`, `True`),
  `/speed_err` (key846, `recode_err('empty_print', tnn='T1A')`), `_no_last_cmd` and
  `_filament_err_recorded` (nothing), `/enwind_err` (`filament_useup` 1, `recode_err`, key847),
  `/enwind_err_resume` (warning only).
- **Return set** (callers branch on it): `True` for OK, STATE_ERR on EXTRUDE_PROCESS with
  `report_err`, RETRUDE_ERR4/5 without `last_cmd`, FILAMENT_ERR with `Tn_action_flag`, without
  `last_cmd`, or with auto-refill while printing or paused, UPDATE_STATE; `None` for a
  GET_BOX_STATE timeout and a COMMUNICATION_TEST timeout or empty reply; the int `params[5]` for
  any other COMMUNICATION_TEST reply; `False` for everything else, a timeout of any other request
  included.
- **Deadlock** (stock source, not S): 2163 `run_script` takes `gcode.mutex`
  (`gcode.py:422-425`); a G-code command runs with that mutex held (`gcode.py:688-689`), and
  `ReactorMutex.__enter__` parks a second locker for good (`reactor.py:80-91`), the holder
  included. So the 2158-2163 path hangs G-code processing when `send_data` runs inside a G-code
  command or inside `heart_process`'s `with gcode_mutex` (below). `Tn_action_flag` guards it:
  the `T0`..`T15` closure sets it and clears it unconditionally after, `cmd_CR_BOX_PRE_OPT` sets
  it and `cmd_CR_BOX_END_OPT` clears it (G5); which G-code handlers reach `send_data` with the
  flag clear is G5's.
- **Confidence**: high.

### `check_connect(self, addr)` - pw `0x40464`, impl `0x4012c`, lines 2205-2206

```
2205 def check_connect(self, addr):
2206     return self.box_state.get_Tn_data(addr, 'state') == 'connect'
```

- **S** `BoxAction.check_connect/connected` (`True`), `/not_connected` (`False`), `/addr_5`
  (warning, `False`).
- **Confidence**: high.

### `check_rfid_valid(self, rfid)` - pw `0x16142c`, impl `0x15fb24`, lines 2211-2225

```
2211 def check_rfid_valid(self, rfid):
2212     material_type = rfid[12:17]
(2213)   try:
2214         if os.path.exists(self.material_database):
2215             with open(self.material_database, 'r') as file:
2216                 data = json.load(file)
2217                 material_list = data.get('result', {}).get('list', [])
2218                 for i in range(len(material_list)):
2219                     material_id = material_list[i].get('base', {}).get('id', None)
2220                     if material_id is not None and material_type == material_id:
2221                         self.gcode.respond_info('material_type: %s' % material_type)
(2222)                       return True
2223     except Exception as err:
2224         logging.error('material database get extrusion speed: %s' % err)
(2225)   return False
```

- **D** 2212 is outside the `try`; the log text is copied from another reader (sic).
- **S** `BoxAction.check_rfid_valid/match` (characters 12-16, `01001`, match the shipped generic
  database's Hyper PLA: `respond_info('material_type: 01001')`, `True`), `/no_match`, `/no_file`
  (`False`), `/corrupt_file`, `/list_is_dict` (logged, `False`), `/none` (`TypeError` from the
  slice, not caught).
- **Confidence**: high.

### `rfid_check(self, rfid)` - pw `0x15f964`, impl `0x15f764`, lines 2227-2232

```
2227 def rfid_check(self, rfid):
2228     if rfid == 'unknown' or rfid == 'none':
(2229)       return True
2230     if len(rfid) != 40:
(2231)       return False
2232     return self.check_rfid_valid(rfid)
```

- **S** `BoxAction.rfid_check/unknown`, `/none` (`True`), `/None` (`False`: the `Tn_data` init
  text is four characters), `/forty_match` (`check_rfid_valid`, `True`), `/thirty_nine`
  (`False`), `/none_object` (`TypeError` at `len`).
- **Confidence**: high.

### The `communication_*` commands - lines 2245-2482

Each builds one request and returns `send_data(..)`'s value unchanged; none passes `state`, so
every frame carries `FF`; none calls `motor_send_data`, has a `try`, opens a file or builds an
`error`. `addr` is always `self.parse.parse_num_to_byte(addr)` (`bytes([addr])`). Data held in a
local (`retrude_process`, `extrude2_process`, `get_rfid`, `get_remain_len`, `measuring_wheel`,
`tighten_up_enable`, `set_dry_mode`) is evaluated before it; `ctrl_connection_motor_action`,
`get_filament_sensor_state` and `set_box_mode` look their data up inline in the `data=` keyword,
after `parse_num_to_byte(addr)` (S `ctrl_connection_motor_action/BAD`, `set_box_mode/bad_mode`).
Either way a bad key raises before anything is sent. Each takes its command byte from
`Box_cmd['<KEY>']` into the local `cmd` and its timeout from `cmd_timeout['<KEY>']`
(`set_dry_mode`: `'SET_BOX_MODE'`); the table shows the values. The thin ones:

| Method (line) | Body | `send_data` call (S) | Frame |
|---------------|------|----------------------|-------|
| `create_connect(addr)` (2245) | - | `(addr, b'\x01', 2)` | `[a] 03 FF 01` |
| `retrude_process(addr, num, trigger, report_err=True)` (2267) | `num_map = {A: 01, B: 02, C: 04, D: 08, '0': 00}`, `trigger_pos = {BUFFER: 00, MATERIAL: 01}` | `(addr, b'\x11', 150, data=num_map[num] + trigger_pos[trigger], report_err=report_err)` | `[a] 05 FF 11 [slot] [trig]` |
| `ctrl_connection_motor_action(addr, act)` (2276) | `{STOP: 00, EXTRUDE: 01, RETRUDE: 02}` | `(addr, b'\x07', 2, data=action[act])` | `[a] 04 FF 07 [act]` |
| `get_filament_sensor_state(addr, pos)` (2283) | `{MATERIAL: 00, CONNECTIONS: 01}` | `(addr, b'\x08', 2, data=position[pos])` | `[a] 04 FF 08 [pos]` |
| `set_box_mode(addr, m, num='0')` (2289) | `num_map` as retrude, `{PRINT: 00, IDLE: 01}` | `(addr, b'\x04', 2, data=num_map[num] + mode[m])` | `[a] 05 FF 04 [slot] [mode]` |
| `get_buffer_state(addr)` (2296) | - | `(addr, b'\x05', 2)` | `[a] 03 FF 05` |
| `get_rfid(addr, num=15)` (2301) | `num &= 15`, `num_encode = parse_num_to_byte(num)` | `(addr, b'\x02', 2, data=num_encode)` | `[a] 04 FF 02 [mask]` |
| `get_remain_len(addr, num=15)` (2309) | `num &= 15`, `num_encode = parse_num_to_byte(num)` | `(addr, b'\x03', 2, data=num_encode)` | `[a] 04 FF 03 [mask]` |
| `get_box_state(addr)` (2317) | - | `(addr, b'\x0a', 3600)` | `[a] 03 FF 0A` |
| `get_box_mode(addr)` (2322) | - | `(addr, b'\x0c', 2)` | `[a] 03 FF 0C` |
| `measuring_wheel(addr, action)` (2345) | `{CLEAN: 0, GET: 1}`, `action_encode = parse_num_to_byte(..)` | `(addr, b'\x0e', 2, data=action_encode)` | `[a] 04 FF 0E [act]` |
| `tighten_up_enable(addr, enable)` (2351) | `{ENABLE: 0, DISABLE: 1}`, `enable_encode = parse_num_to_byte(..)` | `(addr, b'\x0f', 2, data=enable_encode)` | `[a] 04 FF 0F [en]` |
| `extrude2_process(addr, num, trigger)` (2357) | `num_map` A-D, `{CONNECTION: 00, BUFFER: 01}` | `(addr, b'\x13', 150, data=num_map[num] + trigger_pos[trigger])` | `[a] 05 FF 13 [slot] [trig]` |
| `get_version_sn(addr)` (2365) | - | `(addr, b'\x14', 2)` | `[a] 03 FF 14` |
| `get_hardware_status(addr)` (2369) | - | `(addr, b'\x15', 2)` | `[a] 03 FF 15` |
| `set_dry_mode(addr, dry_mode, num, temperature, humidity, dry_time)` (2374) | `data = num + dry_mode + parse_num_to_byte(temperature) + parse_num_to_byte(humidity) + parse_uint16_num_to_byte(dry_time)` | `(addr, b'\x18', cmd_timeout['SET_BOX_MODE'] = 2, data=data)` | `[a] 09 FF 18 [num] [mode] [t] [h] [hi] [lo]` |
| `get_dry_mode(addr, num)` (2379) | - | `(addr, b'\x19', 2, data=num)` | `[a] 04 FF 19 [num]` |
| `pause_dry(addr, num)` (2383) | - | `(addr, b'\x1a', 3600, data=num)` | `[a] 04 FF 1A [num]` |
| `continue_dry(addr, num)` (2387) | - | `(addr, b'\x1b', 3600, data=num)` | `[a] 04 FF 1B [num]` |
| `get_filament_and_buffer_state(addr, report_err=True)` (2391) | - | `(addr, b'\x08', 2, report_err=report_err)` | `[a] 03 FF 08` |

- **S** `BoxAction.communication_<name>/*` with `send_data` recorded: every row above, plus
  `retrude_process/slot_e`, `ctrl_connection_motor_action/BAD`, `set_box_mode/bad_mode`
  (`KeyError`, nothing sent), `get_rfid/masked` (`0x13` gives `03`), `/negative` (`-1` gives
  `0F`), `measuring_wheel/clean` (`00`), `tighten_up_enable/enable` (`00`) and `/disable`
  (`01`: the inverse of what the names suggest), `set_dry_mode/plain` (`num` before `dry_mode`
  in the data), `/int_mode` (`TypeError` from `int + bytes` after `bytes([temperature])`).
- **GET_FILAMENT_AND_BUFFER_STATE**: its request carries no data byte, and its reply byte `08` is
  looked up as GET_FILAMENT_SENSOR_STATE (`Box_cmd`'s first `08`), whose arm reads
  `data_send[4]`: every OK reply raises `IndexError` out of `process_msg`, `send_data` and the
  method (S `/get_filament_and_buffer_state/wire_ok_reply`; `get_filament_sensor_state/
  wire_ok_reply` for the working byte). No function in the blob calls it by name.
- **Confidence**: high.

### `communication_extrude_process(self, addr, num, trigger='', stage=2, report_err=True, extrude=None)` - pw `0x15ec24`, impl `0x15de48`, lines 2252-2264

```
2252 def communication_extrude_process(self, addr, num, trigger='', stage=2, report_err=True, extrude=None):
2253     cmd = Box_cmd['EXTRUDE_PROCESS']
2254     num_map = {'A': b'\x01', 'B': b'\x02', 'C': b'\x04', 'D': b'\x08'}
2255     if self.boxcfg.version == 0:
2256         trigger_pos = {'CONNECTION': b'\x00', 'BUFFER': b'\x01'}
2258         data = num_map[num] + trigger_pos[trigger]
2259     elif self.boxcfg.version == 1:
2260         if extrude:
2261             data = num_map[num] + self.parse.parse_num_to_byte(stage) + self.parse.parse_num_to_byte(extrude)
(2262)       else:
2263             data = num_map[num] + self.parse.parse_num_to_byte(stage) + b'\x00'
2264     return self.send_data(self.parse.parse_num_to_byte(addr), cmd, cmd_timeout['EXTRUDE_PROCESS'], data=data, report_err=report_err)
```

- **S** `communication_extrude_process/v0` (`(b'\x01', b'\x10', 15, data=b'\x01\x00',
  report_err=True)`), `/v0_no_report`, `/v0_default_trigger` (`KeyError: ''`: the default
  trigger is not a key; `version` 0 is the compiled default), `/v1` (`02 02 00`), `/v1_extrude`
  (`02 03 05`), `/v2` (`UnboundLocalError` for `data`, nothing sent), `/wire` (on the wire
  `01 05 FF 10 01 01`, OK reply, `True`, `extrude_process_ret_state = 'OK'`).
- **WALL**: every call that reaches 2264 sends EXTRUDE_PROCESS `0x10` for slot `num`.
- **Confidence**: high.

### `communication_set_pre_loading(self, addr, action, num=15, force=False)` - pw `0x1591dc`, impl `0x1581e4`, lines 2327-2342

```
2327 def communication_set_pre_loading(self, addr, action, num=15, force=False):
2328     if (self.print_stats.state == 'printing' or self.print_stats.state == 'paused') and force is False:
(2329)       return
2330     num &= 15
2331     cmd = Box_cmd['SET_PRE_LOADING']
2332     num_encode = self.parse.parse_num_to_byte(num)
2333     action_encode = self.parse.parse_num_to_byte(action)
(2334)   times = 0
2335     for i in range(4):
2336         if num & (1 << i):
2337             times += 1
2338     if action == 0 or action == 1:
2339         return self.send_data(self.parse.parse_num_to_byte(addr), cmd, TIMEOUT_SHORT_TIME, data=num_encode + action_encode)
2340     if self.get_filament_sensor_detect():
(2341)       return
2342     return self.send_data(self.parse.parse_num_to_byte(addr), cmd, times * cmd_timeout['SET_PRE_LOADING'], data=num_encode + action_encode)
```

- **D** 2328's `force` test is an identity test with `Py_False` (disassembly `0x158270`).
- **S** `communication_set_pre_loading/standby_action_0` (`(.., b'\r', 2, data=b'\x0f\x00')`),
  `/printing_blocked`, `/paused_blocked` (`None`, nothing sent), `/printing_force_true`,
  `/printing_force_0` and `/printing_force_none` (all three send while printing: only the
  `False` object blocks), `/action_2_sensor` (`None`), `/action_2_two_slots` (timeout
  `2 * 300 = 600`), `/action_2_no_slot` (timeout `0`), `/no_print_stats` (`AttributeError`).
- **WALL**: 2339 and 2342 send SET_PRE_LOADING `0x0D` (pre-loading feed motors), gated as above.
- **Confidence**: high.

### `communication_auto_dry(self, addr)` - pw `0x152ffc`, impl `0x149900`, lines 2396-2482

Called by `heart_process` for a CFS-Pro box (G3 above).

```
2396 def communication_auto_dry(self, addr):
2397     if self.check_minutes > 0:
2398         self.check_minutes -= 1
(2399)       return
2401     self.check_minutes = self.interval_minutes
2403     box_idx = addr - 1
2404     info = self.dry_running_info[box_idx]
2406     self.communication_get_dry_mode(addr, b'\x01')
2407     self.communication_get_dry_mode(addr, b'\x02')
2408     self.communication_get_filament_sensor_state(addr, 'MATERIAL')
2410     box_data = self.box_state.Tn_data.get(f'T{addr}', {})
2411     ac_on = box_data.get('ac', 0) == 1
2412     bins = box_data.get('material_bin_status', [])
2413     mat_state = self.box_state.get_Tn_inner_data(addr, 'filament_sensor', subpart='material')
2414     has_fault = bool(self.dry_status and (self.dry_status.fault_left or self.dry_status.fault_right))
2415     other_running = any(x.is_running for i, x in enumerate(self.dry_running_info) if i != box_idx)
2416     logging.info(f'[DRY-CHECK] Box {box_idx} | AC: {"ON" if ac_on else "OFF"}, Fault: {"YES" if has_fault else "NO"}, Other Running: {"YES" if other_running else "NO"},dry_running_info: {info.running_mode}')
2418     def get_temp(num_):
2419         raw_type = self.box_state.get_Tn_data(addr, 'material_type', num_)
2420         if raw_type == None or raw_type == 'None' or raw_type == -1: return 38
2421         m_type = self.get_material_type(type=raw_type)
2422         high_temps = {'ABS', 'ASA', 'PET', 'PETG', 'HIPS', 'ABS-CF', 'ABS-GF', 'PETG-CF', 'PETG-GF', 'PET-CF', 'PA', 'PA-CF', 'PPS-CF'}
2423         return 45 if m_type and m_type.upper() in high_temps else 38
2425     target_hum, time = info.keep_dry_and_humidity, info.keep_dry_time
2427     for side, is_auto, idx in (('left', info.dry_auto_left, 0), ('right', info.dry_auto_right, 1)):
2428         bin_data = bins[idx]
2429         mode, hum, num = bin_data.get('mode'), bin_data.get('dry_and_humidity'), bin_data.get('num', 0)
2430         has_mat = bool(mat_state & (3 << idx * 2))
2431         cmd_byte = bytes([num]) if num in (1, 2) else b'\x00'
2432         temp = info.keep_temp or (
2433             max(get_temp('A'), get_temp('B')) if idx == 0 else max(get_temp('C'), get_temp('D')))
2437         if mode == 0:
2439             skip_reason = ('fault_detected' if has_fault else
2440                            'ac_disconnected' if not ac_on else
2441                            'bin_empty' if not has_mat else
2442                            'humidity_normal' if hum < target_hum + 1 else
2443                            'other_box_running' if other_running else
2444                            'auto_dry_disabled' if not is_auto else None)
2446             if skip_reason:
2447                 logging.info(f'[DRY-IDLE] Box {box_idx} {side} skip start | Reason: {skip_reason} (hum: {hum}/{target_hum})')
(2448)               continue
2449             logging.info(f'[DRY-START] Box {box_idx} {side} | Hum: {hum} > Target: {target_hum}, Heater Temp: {temp}, Time: {time}min')
2450             self.communication_set_dry_mode(addr, b'\x02', cmd_byte, temp, target_hum - 1, time)
2451             bin_data.update({'total_time': time, 'left_time': time, 'reason': 0})
2453             self.communication_get_dry_mode(addr, cmd_byte)
2454             self.dry_running_info[box_idx].running_mode[idx] = 2
2455             self.dry_running_info[box_idx].is_running = True
2458         elif mode == 2:
2460             stop_reason = ('fault_detected' if has_fault else
2461                            'ac_disconnected' if not ac_on else
2462                            'bin_empty' if not has_mat else
2463                            'reached_target' if hum < target_hum - 2 else
2464                            'other_box_running' if other_running else
2465                            'auto_dry_disabled' if not is_auto else None)
2467             if not stop_reason:
2468                 logging.info(f'[DRY-RUNNING] Box {box_idx} {side} continuing | Hum: {hum} (Target stop: {target_hum - 3})')
(2469)               continue
2470             logging.warning(f'[DRY-STOP] Box {box_idx} {side} | Reason: {stop_reason} (hum: {hum})')
2471             self.communication_set_dry_mode(addr, b'\x00', cmd_byte, temp, target_hum, time)
2472             self.communication_get_dry_mode(addr, cmd_byte)
2474             if stop_reason == 'ac_disconnected':
2475                 self.gcode.respond_raw(key_dry_heater_ac_not_plugged_err % box_idx)
2478         elif mode == 1:
2479             logging.info(f'[DRY-MANUAL] Box {box_idx} {side} manual drying | Hum: {hum}, Target: {target_hum}')
(2481)       else:
2482             logging.warning(f'[DRY-UNKNOWN] Box {box_idx} {side} unknown mode {mode} | Hum: {hum}, Target: {target_hum}')
```

- **D** `BoxAction_communication_auto_dry@0x149900`: the nested `get_temp` (`0x148f20`, its
  argument `num_`, locals `raw_type`, `m_type`, `high_temps`, from its code object in the module
  init's `PyCode_New`) and the genexpr are
  closures over `self`, `addr`, `box_idx`; 2414 builds a `bool` (`__Pyx_PyBool_FromLong`); 2415
  is Cython's inlined `any`; 2433's `max` evaluates `B` before `A` and `D` before `C`
  (`cython_build.md`, `max`); the reason chains report one line per test, so their source form
  (chained conditional or one-line `if`s) is open, the behaviour is not. The two unlabelled
  defaults at 2411 and 2429 are the module's `int_0` slot (`<DAT_002431e0>`, the same slot the
  `has_extrude_pos` default `0` uses).
- **S** `BoxAction.communication_auto_dry/waiting` (`check_minutes` 3 to 2, nothing sent),
  `/ac_off` (both sides `ac_disconnected`; `check_minutes` reloaded to 20), `/start_left` (left
  bin 50 % with material: `communication_set_dry_mode(1, b'\x02', b'\x01', 38, 34, 30)`, read-back,
  `running_mode[0] = 2`, `is_running`; right `bin_empty`; `get_temp` gives 38 for the default
  material type `'-1'`), `/start_left_keep_temp` (60, no `get_temp`), `/humidity_35`
  (`humidity_normal`) and `/humidity_36` (starts: the test is `hum < target + 1`), `/fault`
  (`dry_status.fault_right` set: `fault_detected` both sides), `/other_box_running`,
  `/auto_disabled`, `/running_continue` (`Target stop: 32`), `/running_reached` (stop frame
  `(1, b'\x00', b'\x01', 38, 35, 30)`; `running_mode` and `is_running` are left as they were),
  `/running_ac_off` (stop, then `respond_raw` key875 with `values: [0]`, the 0-based index),
  `/manual_and_unknown`, `/addr_5` (`IndexError` after `check_minutes` was reloaded).
- **Behaviour to note**: `check_minutes` is one counter for all boxes, so after a run the next
  20 calls return at once whatever box they are for; every run computes `temp` for both sides
  (two `get_material_type` reads per side) before looking at the mode; every `Box N` in the
  logs and key875 is the 0-based index.
- **WALL**: none (dryer heater and fans, no feed motor).
- **Confidence**: high.

### `communication_test(self, count, timeout, interval, addr, num)` - pw `0x148b78`, impl `0x1477a8`, lines 2485-2499

```
2485 def communication_test(self, count, timeout, interval, addr, num):
(2486)   error_times = 0
(2487)   timeout_times = 0
2488     for i in range(count):
2489         cmd = Box_cmd['COMMUNICATION_TEST']
2490         self.gcode.respond_info('%d. addr[%d] test start' % (i, addr))
2491         ret = self.send_data(self.parse.parse_num_to_byte(addr), cmd, timeout, data=self.parse.parse_num_to_byte(num))
(2492)       if ret is None:
2493             timeout_times += 1
2494             self.gcode.respond_info('%d.timeout, TIMEOUT=%.2f, send data: 0x%x' % (timeout_times, timeout, num))
2495         elif ret != (num + 1) & 0xff:
2496             error_times += 1
2497             self.gcode.respond_info('%d.get return data(0x%x) error, send data: 0x%x' % (error_times, ret, num))
2498         self.reactor.pause(self.reactor.monotonic() + interval)
2499         self.gcode.respond_info('%d. addr[%d] test finish' % (i, addr))
```

- **S** `communication_test/echo_mismatch_timeout` (three passes: echo `6` for `5` passes, `7`
  logs `1.get return data(0x7) error`, `None` logs `1.timeout, TIMEOUT=1.00`; `send_data`
  returns the reply's data byte as an int, so the `%x` works), `/count_0` (nothing).
- **Confidence**: high.

## `MultiColorMeterialBoxWrapper`

### `heart_process(self, eventtime)` - pw `0x5f368`, impl `0x5b7dc`, nested `get_dry_status` `0x436ec`, lines 5560-5635

Queued by `MultiColorMeterialBoxWrapper.find_objs` (G5) with `reactor.register_callback` at
`klippy:ready`: one greenlet for the life of the process.

```
5560 def heart_process(self, eventtime):
5561     def get_dry_status():
5562         if self.box_action.communication_get_dry_mode(communication_addr, b'\x01'):
5564             self.box_action.communication_get_dry_mode(communication_addr, b'\x02')
(5565)   num = 0
(5566)   max_time = 5
5568     timeout_times = [5, 5, 5, 5]
(5569)   remain_len_counter = 0
(5570)   dry_status_counter = 0
(5574)   for i in range(10):
5575         if self.box_action.box_save.preloading_poweron is None:
5576             self.reactor.pause(self.reactor.monotonic() + 0.5)
(5577)       else:
5578             logging.info('get preloading_poweron, %s' % self.box_action.box_save.preloading_poweron)
(5579)           break
(5580)   while True:
5581         if self.printer.is_shutdown():
(5582)           return
5583         self.get_connect_state()
5584         num = (num & 3) + 1
5585         communication_addr = num + BoxProtol.START_ADDR - 1
5586         if self.box_action.check_connect(num) and self.box_action.heart_process_enable[num - 1]:
5587             ret = self.box_action.communication_get_box_state(communication_addr)
(5589)           if ret is None:
5590                 timeout_times[num - 1] -= 1
5591                 logging.info('communication_get_box_state return false, timeout_times: %d' % timeout_times[num - 1])
(5592)           else:
5593                 timeout_times[num - 1] = max_time
5595                 box_type = self.box_action.box_state.get_Tn_data(communication_addr, 'type')
5597                 if box_type == 'CFS-Pro':
5598                     dry_status_counter += 1
5599                     if dry_status_counter >= 4:
(5600)                       dry_status_counter = 0
5601                         get_dry_status()
5604                 remain_len_counter += 1
5605                 if remain_len_counter >= 10 and self.box_action.heart_process_enable[num - 1]:
(5606)                   remain_len_counter = 0
5608                     self.box_action.communication_get_remain_len(num, 15)
5610                 if box_type == 'CFS-Pro' and self.box_action.heart_process_enable[num - 1]:
5612                     printer_state = self.box_action.print_stats.state
5613                     if printer_state != 'printing':
5614                         gcode_mutex = self.gcode.get_mutex()
5615                         if gcode_mutex.test():
5616                             self.reactor.pause(self.reactor.monotonic() + 0.05)
5617                             logging.info('gcode mutex locked')
(5618)                       else:
5619                             with gcode_mutex:
5621                                 logging.info('no lock ready to check auto dry')
5622                                 self.box_action.communication_auto_dry(num)
5623                                 logging.info('no lock finish to check auto dry')
(5624)                   else:
5626                         logging.info('printing ready to check auto dry')
5627                         self.box_action.communication_auto_dry(num)
5628                         logging.info('printing finish to check auto dry')
5631             if timeout_times[num - 1] <= 0:
5632                 self.box_action.timeout_process(num)
5633         self.box_connect_state_check()
5634         self.test_error()
5635         self.reactor.pause(self.reactor.monotonic() + 1.0)
```

- **D** `MultiColorMeterialBoxWrapper_heart_process@0x5b7dc`: the `range(10)` and `max_time`
  are C-typed (no Python object; 5593 stores `PyLong_FromLong(5)`), so their source form
  (5565-5574) is inferred; behaviour: up to ten 0.5 s waits, reset value 5. 5589 is `is None`, so
  a `False` from `send_data` counts as an answer. Counters `remain_len_counter` and
  `dry_status_counter` are shared by the four boxes and count answered passes only.
- **S** `MultiColorMeterialBoxWrapper.heart_process/shutdown_waiting_for_poweron` (ten
  `pause(monotonic + 0.5)` while `preloading_poweron` is `None`, then the shutdown return),
  `/not_connected`, `/connected_answer`, `/connected_disabled` (no request), `/timeouts` (box 1
  polled every fourth pass; the fifth `None` calls `timeout_process(1)`, which marks the box
  `'disconnect'`, so it is not polled again), `/pro_mutex_free` (auto-dry under `with
  gcode_mutex`), `/pro_mutex_locked` (`pause(+0.05)`, no auto-dry), `/pro_printing` (auto-dry
  without the mutex), `/pro_all_ten_passes` (four CFS-Pro boxes: dry status at every fourth
  answered pass, remaining length at the tenth, each on the box polled then),
  `/collaborator_raises` (the exception leaves `heart_process`; stock `ReactorCallback` logs it
  and the heartbeat is gone until restart).
- **WALL**: through the requests it makes: a GET_BOX_STATE reply runs `send_data`'s chain, whose
  PARAMS_ERR, STATE_ERR, RETRUDE_ERR4/5 and FILAMENT_ERR arms are not gated on the command, and
  `timeout_process` after five unanswered polls (motion table). `communication_auto_dry` runs
  under the G-code mutex when not printing, so a FILAMENT_ERR reply there reaches the deadlock
  above.
- **Confidence**: high.
