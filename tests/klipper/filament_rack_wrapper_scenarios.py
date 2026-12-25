# Drive scenarios for filament_rack_wrapper (tests/harness/drive.py documents the format).
# Run against stock: tests/harness/run.sh tests/harness/drive.py filament_rack_wrapper stock tests/klipper/filament_rack_wrapper_scenarios.py
import configparser, json, shlex, types
import configfile, gcode

DB = '/mnt/UDISK/creality/userdata/box/material_database.json'
# The default database the rootfs ships, read inside the overlay; never committed.
STOCK_DB = '/etc/sysConfig/defData/material/F008_material_database.json'


def material(id, type, temp, max_temp, speed):
    """One database entry in the shipped format: base.id, base.meterialType, base.maxTemp (int),
    kvParam.nozzle_temperature and kvParam.filament_max_volumetric_speed (str)."""
    return {'base': {'id': id, 'meterialType': type, 'maxTemp': max_temp},
            'kvParam': {'nozzle_temperature': temp, 'filament_max_volumetric_speed': speed}}


# Temperatures stay off 220, the compiled `temp` default the getters fall back to.
PLA = material('01001', 'PLA', '215', 240, '23')
PLA_HOT = material('01003', 'PLA', '235', 240, '20')
PLA_CF = material('01002', 'PLA-CF', '221', 250, '15')
PLA_CF_HOT = material('01004', 'PLA-CF', '226', 250, '15')
PLA_CF_EDGE = material('01005', 'PLA-CF', '225', 250, '15')
PETG = material('06002', 'PETG', '250', 270, '12')
ABS = material('03001', 'ABS', '250', 280, '15')
PLA_220 = material('01009', 'PLA', '220', 240, '23')


def db(*entries):
    return json.dumps({'result': {'list': list(entries)}})


def rack_data(material_type, color_value='-1', vender='-1'):
    return {'vender': vender, 'color_value': color_value, 'material_type': material_type}


def gcmd(line):
    """A stock GCodeCommand for an extended command line, its parameters parsed as
    gcode.py:494-499 does for registered commands, traced as gcmd."""
    command, _, args = line.partition(' ')
    params = {k.upper(): v for k, v in (arg.split('=', 1) for arg in shlex.split(args))}
    return stub('gcmd', gcode.GCodeCommand(stub('gcode'), command, line, params, False))


exec(open('/repo/tests/klipper/filament_rack_wrapper_common.py').read())


R = dict(cls='FilamentRackWrapper', section='filament_rack')


def rack_lookup(name):
    """printer.lookup_object with 'filament_rack' resolving to the rack under test, as
    extras/filament_rack.py registers it."""
    return target() if name == 'filament_rack' else stub(name)


def init(label, sections=None, **options):
    return dict(R, name=f'FilamentRackWrapper.__init__/{label}', call=('__init__', (init_config(sections, **options),)))


def find_objs(label, missing=None):
    """find_objs with lookup_object raising for the name missing, as klippy.py:93-94 does."""
    def lookup(name):
        if name == missing:
            raise configfile.error('{"code":"key122", "msg": "Unknown config object \'%s\'", "values": ["%s"]}'
                                   % (name, name))
        return stub(name)
    return dict(R, name=f'FilamentRackWrapper.find_objs/{label}', call=('find_objs', ()),
                script={'printer.lookup_object': lookup})


def getter(method, label, kwargs=None, file=None, state=None, **extra):
    """A material getter with the database file holding file (absent for None)."""
    return dict(R, name=f'FilamentRackWrapper.{method}/{label}', call=(method, (), kwargs or {}),
                files={DB: file}, state=state or {}, **extra)


def lookups(names):
    """getter scenarios for every edge the three getters share, under one label scheme."""
    return [
        *[getter(m, 'sentinel_default') for m in names],
        *[getter(m, 'type_None_string', {'type': 'None'}, db(PLA)) for m in names],
        *[getter(m, 'type_minus_1', {'type': '-1'}, db(PLA)) for m in names],
        *[getter(m, 'state_type_None', file=db(PLA), state={'filament_rack_data': rack_data(None)}) for m in names],
        *[getter(m, 'state_match', file=db(PETG, PLA), state={'filament_rack_data': rack_data('101001')}) for m in names],
        *[getter(m, 'type_overrides_state', {'type': '106002'}, db(PETG, PLA)) for m in names],
        *[getter(m, 'match', {'type': '101001'}, db(PLA)) for m in names],
        *[getter(m, 'no_match', {'type': '199999'}, db(PLA)) for m in names],
        *[getter(m, 'no_file', {'type': '101001'}) for m in names],
        *[getter(m, 'type_empty', {'type': ''}, db(PLA)) for m in names],
        *[getter(m, 'type_one_char', {'type': '1'}, db(PLA)) for m in names],
        *[getter(m, 'type_long', {'type': 'X01001EXTRA'}, db(PLA)) for m in names],
        *[getter(m, 'type_int', {'type': 5}, db(PLA)) for m in names],
        *[getter(m, 'state_missing_key', file=db(PLA), state={'filament_rack_data': {'vender': '-1'}}) for m in names],
        *[getter(m, 'file_empty', {'type': '101001'}, '') for m in names],
        *[getter(m, 'file_garbage', {'type': '101001'}, '{"result": ') for m in names],
        *[getter(m, 'top_list', {'type': '101001'}, '[]') for m in names],
        *[getter(m, 'top_empty', {'type': '101001'}, '{}') for m in names],
        *[getter(m, 'result_null', {'type': '101001'}, '{"result": null}') for m in names],
        *[getter(m, 'list_null', {'type': '101001'}, '{"result": {"list": null}}') for m in names],
        *[getter(m, 'list_dict', {'type': '101001'}, '{"result": {"list": {"a": 1}}}') for m in names],
        *[getter(m, 'entry_str', {'type': '101001'}, db('x', PLA)) for m in names],
        *[getter(m, 'base_null', {'type': '101001'}, db({'base': None}, PLA)) for m in names],
        *[getter(m, 'entry_without_base', {'type': '101001'}, db({'kvParam': PLA['kvParam']}, PLA)) for m in names],
        *[getter(m, 'id_number', {'type': '101001'}, db({**PLA, 'base': {**PLA['base'], 'id': 1001}})) for m in names],
        *[getter(m, 'first_match_wins', {'type': '101001'}, db(PLA, {**PLA_HOT, 'base': PLA['base']})) for m in names],
        *[getter(m, 'path_is_directory', {'type': '101001'}, state={'material_database': '/mnt/UDISK'}) for m in names],
        *[getter(m, 'path_None', {'type': '101001'}, state={'material_database': None}) for m in names],
        *[getter(m, 'stock_default_db', {'type': '101001'}, open(STOCK_DB).read()) for m in names],
    ]


def value(method, label, field, raw, kwargs=None):
    """A matching entry whose field (kvParam key, or base.maxTemp / base.meterialType) holds raw."""
    entry = json.loads(json.dumps(PLA))
    (entry['kvParam'] if field in entry['kvParam'] else entry['base'])[field] = raw
    return getter(method, label, {'type': '101001', **(kwargs or {})}, db(entry))


def differ(label, last, current, entries):
    """is_different_type_material with remain_material.type and filament_rack_data's type set."""
    return dict(R, name=f'FilamentRackWrapper.is_different_type_material/{label}',
                call=('is_different_type_material', ()), files={DB: db(*entries)},
                state={'remain_material.type': last, 'filament_rack_data': rack_data(current)})


def cool(label, state='paused', target=220.0, minimum=170.0, script=None):
    """cmd_set_cool_temp with print_stats.state and the extruder heater's temperatures."""
    heater = stub('heater', target_temp=target, min_extrude_temp=minimum)
    return dict(R, name=f'FilamentRackWrapper.cmd_set_cool_temp/{label}', call=('cmd_set_cool_temp', (gcmd('SET_COOL_TEMP'),)),
                state={'print_stats': stub('print_stats', state=state),
                       'toolhead': stub('toolhead', extruder=stub('extruder'))},
                script={'extruder.get_heater': heater, **(script or {})})


def modify(label, line, **extra):
    return dict(R, name=f'FilamentRackWrapper.cmd_filament_rack_modify/{label}',
                call=('cmd_filament_rack_modify', (gcmd(line) if isinstance(line, str) else line,)), **extra)


GETTERS = ('get_material_target_temp', 'get_material_target_speed', 'get_material_type')

DATA = '/mnt/UDISK/creality/userdata/box/remain_material_data.json'
SYSCFG = '/mnt/UDISK/creality/userdata/config/system_config.json'
# RemainMaterial reads and writes RM in these scenarios. DB beside it keeps the box directory present,
# and DATA is named so the file construction may create is removed before every scenario.
RM = '/mnt/UDISK/creality/userdata/box/rm.json'


def remain(method, label, content=None, args=(), state=None, **extra):
    """A RemainMaterial method on the rack's own instance, its file at RM holding content."""
    return dict(R, name=f'RemainMaterial.{method}/{label}', call=(f'remain_material.{method}', *args),
                files={RM: content, DB: db(), DATA: None}, state={'remain_material.path': RM, **(state or {})},
                script={'printer.lookup_object': rack_lookup},
                **extra)


def rm(color, type, **more):
    return json.dumps({**more, 'remain_material': {'color': color, 'type': type}})


RFID = '1' * 11 + '101001' + '0FFFFFF' + '0' * 16
assert len(RFID) == 40 and RFID[12:17] == '01001'


def rfid(label, value, file=db(PLA), **extra):
    return dict(R, name=f'FilamentRackWrapper.check_rfid_valid/{label}', call=('check_rfid_valid', (value,)),
                files={DB: file}, **extra)


def frame(data):
    """The response serial_485 hands back: the whole checked frame f7 11 len state 02 data.. crc
    (serial_485_wrapper.decode.md); send_data reads only ret[5:-1], so the CRC byte is a placeholder."""
    return bytes([0xf7, 0x11, len(data) + 3, 0x00, 0x02, *data, 0x00])


# send_data after klippy:ready, with the beep thread and the bus stubbed.
SEND = dict(R, globals={'threading': stub('threading')}, files={DB: db(PLA)},
            state={'can_get_filament_rack': True, '_serial': stub('_serial')})


def send(label, ret=None, args=(), state=None, script=None, **extra):
    return dict(SEND, name=f'FilamentRackWrapper.send_data/{label}', call=('send_data', args),
                state={**SEND['state'], **(state or {})},
                script={'_serial.cmd_send_data_with_response': ret, **(script or {})}, **extra)


def flip(*_):
    target().can_get_filament_rack = True


def heating(label, set_temp=220, temps=(220.0,), can=None, target=220.0, script=None, state=None):
    """quickly_wait_heating against a heater whose smoothed_temp and can_extrude advance one step
    per reactor.pause: temps[k] and can[k] (all True by default) hold on pass k."""
    can = can or (True,) * len(temps)
    heater = types.SimpleNamespace(target_temp=target, smoothed_temp=temps[0], can_extrude=can[0])
    steps = iter(zip(temps[1:], can[1:]))

    def pause(waketime):
        heater.smoothed_temp, heater.can_extrude = next(steps)
    return dict(R, name=f'FilamentRackWrapper.quickly_wait_heating/{label}', call=('quickly_wait_heating', (set_temp,)),
                state={'toolhead': stub('toolhead', extruder=stub('extruder')), **(state or {})},
                script={'extruder.get_heater': heater, 'printer.is_shutdown': False, 'reactor.monotonic': 100.0,
                        'reactor.pause': pause, **(script or {})})


def fan(last_value=0.5, scale=255):
    return types.SimpleNamespace(last_value=last_value, scale=scale)


def fan_cmd(method, label, fan0=None, saved=None, script=None):
    return dict(R, name=f'FilamentRackWrapper.{method}/{label}', call=(method, (stub('gcmd'),)),
                state={'output_pin_fan0': fan0, 'fan0_last_value': saved}, script=script or {})


def set_temp(label, remain_type='101001', rack_type='106002', state=None, script=None):
    """cmd_filament_rack_set_temp with quickly_wait_heating stubbed on the instance."""
    return dict(R, name=f'FilamentRackWrapper.cmd_filament_rack_set_temp/{label}',
                call=('cmd_filament_rack_set_temp', (gcmd('FILAMENT_RACK_SET_TEMP'),)),
                files={DB: db(PLA, PETG, PLA_220)},
                state={'remain_material.type': remain_type, 'filament_rack_data': rack_data(rack_type),
                       'quickly_wait_heating': stub('quickly_wait_heating'), **(state or {})},
                script=script or {})


def flush(label, lengths=(100.0,), remain=('101001', None), rack=('106002', '-1'), entries=(PLA, PETG, ABS),
          state=None, script=None):
    """cmd_filament_rack_flush after klippy:ready: remain_material (type, color) against the rack's
    (material_type, color_value); box_action.cal_flush_list fills its list with lengths."""
    def cal_flush_list(flush_len, length):
        length.extend(lengths)
    return dict(R, name=f'FilamentRackWrapper.cmd_filament_rack_flush/{label}',
                call=('cmd_filament_rack_flush', (gcmd('FILAMENT_RACK_FLUSH'),)),
                files={DB: db(*entries), RM: None, DATA: None},
                state={'box': stub('box', box_action=stub('box_action'), box_state=stub('box_state')),
                       'output_pin_fan0': fan(), 'remain_material.path': RM,
                       'remain_material.type': remain[0], 'remain_material.color': remain[1],
                       'filament_rack_data': rack_data(rack[0], rack[1]), **(state or {})},
                script={'box_action.cal_flush_list': cal_flush_list, 'box_action.check_flush_temp_and_extrude': True,
                        'box_action.get_flush_len': 600,
                        'printer.lookup_object': rack_lookup,
                        **(script or {})})


def beep(label, config=None, didi=(), script=None, real_time=False, **extra):
    """beep with system_config.json holding config (absent for None) and beep_didi_param set."""
    return dict(R, name=f'FilamentRackWrapper.beep/{label}', call=('beep', ()), files={SYSCFG: config},
                globals={'subprocess': stub('subprocess'), **({} if real_time else {'time': stub('time')})},
                state={'beep_didi_param': didi},
                script={'subprocess.check_output': b'ok\n', **(script or {})}, **extra)


SCENARIOS = [
    # __init__: the not_pin branch, the [motor_control] gate and every config read's bounds. These run
    # first, before any scenario's files create /mnt/UDISK/creality/userdata/box/, so RemainMaterial's
    # defaults write fails there as in filament_rack_wrapper.init.txt.
    init('defaults'),
    init('not_pin_set', not_pin='!PA5'),
    init('not_pin_empty', not_pin=''),
    init('motor_control_switch_1', {'motor_control': {'switch': '1'}}),
    init('motor_control_switch_0', {'motor_control': {'switch': '0'}}),
    init('motor_control_switch_2', {'motor_control': {'switch': '2'}}),
    init('motor_control_switch_text', {'motor_control': {'switch': 'on'}}),
    init('motor_control_without_switch', {'motor_control': {'retries': '4'}}),
    init('board_values', {'motor_control': {'switch': '1'}}, not_pin='!PA5'),
    init('addr_18', addr='18'),
    init('extrude_300', extrude='300'),
    init('extrude_301', extrude='301'),
    init('temp_139', temp='139'),
    init('velocity_900', velocity='900'),
    init('velocity_901', velocity='901'),
    init('velocity_float', velocity='360.5'),
    init('max_temp_flush_times_3', max_temp_flush_times='3'),
    init('max_temp_flush_times_370', max_temp_flush_times='370'),
    init('didi_two', didi='0.2, 0.5'),
    init('didi_text', didi='x'),
    init('need_clean_length_201', need_clean_length='201'),

    # find_objs: every lookup in order; a missing object stops the rest.
    find_objs('all_present'),
    *[find_objs(f'missing_{name.replace(" ", "_")}', name)
      for name in ('serial_485 serial485', 'toolhead', 'print_stats', 'output_pin fan0', 'box')],
    # remain_material_velocity after klippy:ready: get_velocity reaching this rack's own speed getter.
    dict(find_objs('rack_is_self'), script={'printer.lookup_object': rack_lookup}),

    # RemainMaterial: construction, the state file's read-or-create, save and the velocity refresh.
    dict(R, name='RemainMaterial.__init__/default_path', call=('remain_material.__init__', (stub('config2'),)),
         files={DATA: rm('FF0000', '101001')}),
    dict(R, name='RemainMaterial.__init__/base_dir_moved', call=('remain_material.__init__', (stub('config2'),)),
         globals={'base_dir': '/mnt/UDISK/absent'}),
    remain('init', 'file_missing', args=((),)),
    remain('init', 'dir_missing', args=((),), state={'remain_material.path': '/mnt/UDISK/absent/rm.json'}),
    remain('init', 'valid', rm('FF0000', '101001'), args=((),)),
    remain('init', 'valid_extra_keys', rm('FF0000', '101001', other=[1]), args=((),)),
    remain('init', 'empty_dict', '{}', args=((),)),
    remain('init', 'other_keys_only', '{"a": 1}', args=((),)),
    remain('init', 'corrupt', '{', args=((),)),
    remain('init', 'empty_file', '', args=((),)),
    remain('init', 'path_is_directory', args=((),), state={'remain_material.path': '/mnt/UDISK/creality/userdata/box'}),
    remain('init', 'path_None', args=((),), state={'remain_material.path': None}),
    remain('init', 'material_empty', '{"remain_material": {}}', args=((),)),
    remain('init', 'material_color_only', '{"remain_material": {"color": "x"}}', args=((),)),
    remain('init', 'material_null', '{"remain_material": null}', args=((),)),
    remain('init', 'material_str', '{"remain_material": "abc"}', args=((),)),
    *[remain('init', f'top_{label}', text, args=((),))
      for label, text in (('list_empty', '[]'), ('null', 'null'), ('zero', '0'), ('str_empty', '""'),
                          ('str', '"xyz"'), ('list', '[1]'), ('str_key', '"remain_material"'),
                          ('list_key', '["remain_material"]'))],
    remain('init', 'non_ascii', '{"remain_material": {"color": "é", "type": "PLA"}}'.encode(), args=((),)),
    remain('save', 'file_missing', args=(('FF0000', '101001'),)),
    remain('save', 'keyword_args', args=((), {'color': 'FF0000', 'type': '101001'})),
    remain('save', 'defaults', args=((),)),
    remain('save', 'keeps_other_keys', rm('000000', '106002', other={'k': 1}), args=(('FF0000', '101001'),)),
    remain('save', 'replaces_material_wholesale', json.dumps({'remain_material': {'color': 'a', 'type': 'b', 'x': 1}}),
           args=(('FF0000', '101001'),)),
    remain('save', 'corrupt', '{', args=(('FF0000', '101001'),)),
    remain('save', 'top_list', '[]', args=(('FF0000', '101001'),)),
    remain('save', 'not_serialisable', args=((b'x', '101001'),)),
    remain('save', 'path_is_directory', args=(('FF0000', '101001'),),
           state={'remain_material.path': '/mnt/UDISK/creality/userdata/box'}),
    dict(remain('save', 'get_velocity_raises', args=(('FF0000', '101001'),)),
         script={'printer.lookup_object': raises(configfile.error('no filament_rack'))}),
    dict(remain('save', 'matches_database', args=(('FF0000', '101001'),)), files={RM: None, DB: db(PLA), DATA: None}),
    remain('get_velocity', 'type_None', args=((),)),
    dict(remain('get_velocity', 'type_known', args=((),), state={'remain_material.type': '101001'}),
         files={RM: None, DB: db(PLA), DATA: None}),
    dict(remain('get_velocity', 'lookup_raises', args=((),)),
         script={'printer.lookup_object': raises(configfile.error('no filament_rack'))}),
    remain('get_status', 'default', args=((),)),
    remain('get_status', 'set', args=((),), state={'remain_material.color': 'FF0000', 'remain_material.type': '101001',
                                                    'remain_material.velocity': 575.0}),

    # _button_handler and enable_get_filament.
    *[dict(R, name=f'FilamentRackWrapper._button_handler/{label}', call=('_button_handler', (10.0, value)))
      for label, value in (('pressed', 1), ('released', 0), ('true', True), ('None', None), ('two', 2),
                           ('tuple_one', (1,)), ('tuple_two', (1, 2)), ('tuple_empty', ()), ('dict_empty', {}))],
    dict(R, name='FilamentRackWrapper._button_handler/keywords', call=('_button_handler', (), {'eventtime': 1.0, 'state': 1})),
    dict(R, name='FilamentRackWrapper.enable_get_filament/sets_flag', call=('enable_get_filament', ())),

    # check_rfid_valid: rfid[12:17] against base.id in the material database.
    rfid('no_file', RFID, None),
    rfid('match', RFID),
    rfid('match_later', RFID, db(PETG, PLA)),
    rfid('first_of_two', RFID, db(PLA, {**PLA_HOT, 'base': PLA['base']})),
    rfid('no_match', RFID, db(PETG)),
    *[rfid(f'shape_{label}', RFID, text) for label, text in (
        ('top_empty', '{}'), ('result_empty', '{"result": {}}'), ('list_empty', db()),
        ('entry_without_base', db({'kvParam': {}}, PLA)), ('base_without_id', db({'base': {}}, PLA)),
        ('id_null', db({'base': {'id': None}}, PLA)), ('result_null', '{"result": null}'),
        ('list_null', '{"result": {"list": null}}'), ('list_dict', '{"result": {"list": {"a": 1}}}'),
        ('entry_int', db(5, PLA)), ('base_null', db({'base': None}, PLA)), ('invalid', '{'), ('empty', ''),
        ('top_list', '[]'), ('id_int', db({'base': {'id': 1001}})))],
    rfid('short_rfid_empty_id', 'abc', db({'base': {'id': ''}})),
    rfid('rfid_None', None),
    rfid('rfid_bytes', RFID.encode()),
    dict(rfid('respond_info_raises', RFID), script={'gcode.respond_info': raises(RuntimeError('console gone'))}),
    rfid('path_None', RFID, state={'material_database': None}),
    rfid('path_is_directory', RFID, state={'material_database': '/mnt/UDISK'}),

    # send_data: the gate, the request, and the reply's 40 RFID characters.
    send('reply_None'),
    send('reply_valid', frame(RFID.encode())),
    send('reply_valid_no_database_match', frame(RFID.encode()), files={DB: db(PETG)}),
    send('reply_39', frame(RFID[:39].encode())),
    send('reply_41', frame((RFID + 'x').encode())),
    send('reply_empty', b''),
    send('reply_high_bytes', frame(RFID[:24].encode() + bytes(range(0xf0, 0x100)))),
    send('reply_list', list(frame(RFID.encode()))),
    send('reply_str', 'f7110002'),
    send('reply_int', 5),
    send('request_raises', raises(RuntimeError('bus gone'))),
    send('serial_None', state={'_serial': None}),
    send('rack_data_None', frame(RFID.encode()), state={'filament_rack_data': None}),
    send('from_button', frame(RFID.encode()), args=(12.5,)),
    send('gate_wait_once', None, state={'can_get_filament_rack': False},
         script={'reactor.monotonic': 100.0, 'reactor.pause': flip}),
    send('gate_wait_twice', None, state={'can_get_filament_rack': False},
         script={'reactor.monotonic': seq(100.0, 101.0), 'reactor.pause': seq(None, flip)}),
    send('gate_already_waiting', None, state={'can_get_filament_rack': False, 'can_get_filament_rack_tmp': True}),
    send('gate_tmp_truthy_not_True', None, state={'can_get_filament_rack': False, 'can_get_filament_rack_tmp': 1},
         script={'reactor.monotonic': 100.0, 'reactor.pause': flip}),
    *[send(f'gate_flag_{label}', None, state={'can_get_filament_rack': value}) for label, value in (('None', None), ('0', 0))],

    # beep: the sound switch in system_config.json, then one beep or the didi pattern.
    beep('config_missing'),
    *[beep(f'sound_sw_{label}', json.dumps({'user_info': {'sound_sw': value}})) for label, value in (
        ('0', 0), ('1', 1), ('2', 2), ('str_0', '0'), ('null', None), ('float_0', 0.0), ('false', False))],
    beep('user_info_empty', '{"user_info": {}}'),
    beep('top_empty', '{}'),
    beep('user_info_null', '{"user_info": null}'),
    beep('top_list', '[]'),
    beep('invalid', '{'),
    beep('empty', ''),
    dict(beep('config_is_directory'), state={'beep_didi_param': (), 'system_config': '/mnt/UDISK'}),
    beep('check_output_raises', script={'subprocess.check_output': raises(OSError(8, 'Exec format error'))}),
    beep('output_not_utf8', script={'subprocess.check_output': b'\xff'}),
    beep('didi_three', didi=(0.1, 0.2, 0.1)),
    beep('didi_one', didi=(0.1,)),
    beep('didi_int', didi=(1,)),
    beep('didi_raises_on_even', didi=(0.1, 0.2), script={'subprocess.check_output': raises(OSError(2, 'gone'))}),
    beep('didi_sound_off', '{"user_info": {"sound_sw": 0}}', didi=(0.1, 0.2)),
    beep('didi_negative', didi=(-1.0,), real_time=True),
    beep('didi_str', didi=('x',), real_time=True),
    beep('didi_None', didi=None),

    # The three material getters: shared edges, then each one's value conversions.
    *lookups(GETTERS),
    getter('get_material_target_temp', 'match_max', {'type': '101001', 'max': True}, db(PLA)),
    *[getter('get_material_target_temp', f'max_{label}', {'type': '101001', 'max': m}, db(PLA))
      for label, m in (('1', 1), ('0', 0), ('None', None), ('empty', ''))],
    getter('get_material_target_temp', 'max_without_maxTemp', {'type': '101001', 'max': True},
           db({**PLA, 'base': {'id': '01001', 'meterialType': 'PLA'}})),
    *[value('get_material_target_temp', f'temp_{label}', 'nozzle_temperature', raw)
      for label, raw in (('number_float', 220.9), ('true', True), ('decimal_str', '220.5'), ('empty', ''),
                         ('text', 'abc'), ('nan', float('nan')), ('infinity', float('inf')), ('zero', '0'),
                         ('null', None))],
    *[value('get_material_target_speed', f'speed_{label}', 'filament_max_volumetric_speed', raw)
      for label, raw in (('zero', '0'), ('negative', '-1'), ('number', 23), ('empty', ''), ('text', 'abc'),
                         ('list', [23]), ('nan_str', 'nan'), ('infinity_str', 'inf'), ('nan', float('nan')))],
    dict(getter('get_material_target_speed', 'respond_info_raises', {'type': '101001'}, db(PLA)),
         script={'gcode.respond_info': raises(RuntimeError('console gone'))}),
    *[value('get_material_type', f'meterialType_{label}', 'meterialType', raw)
      for label, raw in (('number', 5), ('empty', ''), ('list', ['PLA']))],

    # is_different_type_material: last is remain_material.type, current is filament_rack_data's type.
    differ('both_None', None, '-1', [PLA]),
    differ('last_None', None, '101001', [PLA]),
    differ('current_None', '101001', '-1', [PLA]),
    differ('same_code', '101001', '101001', [PLA]),
    differ('same_type_hotter', '101001', '101003', [PLA, PLA_HOT]),
    differ('disjoint', '101001', '106002', [PLA, PETG]),
    differ('substring_close', '101001', '101002', [PLA, PLA_CF]),
    differ('substring_diff_10', '101005', '101001', [PLA, PLA_CF_EDGE]),
    differ('substring_diff_11', '101004', '101001', [PLA, PLA_CF_HOT]),
    differ('substring_reversed', '101002', '101001', [PLA, PLA_CF]),
    differ('type_not_str', '101001', '106002', [PLA, {**PETG, 'base': {**PETG['base'], 'meterialType': 5}}]),
    dict(differ('remain_material_None', '101001', '101001', [PLA]), state={'remain_material': None}),

    # get_status: a deep copy of filament_rack_data updated with the remain_material keys.
    dict(R, name='FilamentRackWrapper.get_status/default', call=('get_status', (0.0,))),
    dict(R, name='FilamentRackWrapper.get_status/keyword', call=('get_status', (), {'eventtime': None})),
    dict(R, name='FilamentRackWrapper.get_status/copy_recorded', call=('get_status', (1.0,)),
         globals={'copy': stub('copy')}, script={'copy.deepcopy': lambda d: dict(d)}),
    dict(R, name='FilamentRackWrapper.get_status/extra_and_clashing_keys', call=('get_status', (1.0,)),
         state={'filament_rack_data': {**rack_data('101001', 'FF0000', 'Creality'), 'extra': [1],
                                       'remain_material_type': 'old'},
                'remain_material.color': '00FF00', 'remain_material.type': '106002',
                'remain_material.velocity': 300.0}),
    dict(R, name='FilamentRackWrapper.get_status/remain_material_None', call=('get_status', (1.0,)),
         state={'remain_material': None}),
    dict(R, name='FilamentRackWrapper.get_status/no_eventtime', call=('get_status', ())),

    # cmd_filament_rack: send_data with no argument.
    dict(R, name='FilamentRackWrapper.cmd_filament_rack/send_data_stubbed', call=('cmd_filament_rack', (gcmd('FILAMENT_RACK X=1'),)),
         state={'send_data': stub('send_data')}, script={'send_data': 7}),
    dict(R, name='FilamentRackWrapper.cmd_filament_rack/send_data_raises', call=('cmd_filament_rack', (gcmd('FILAMENT_RACK'),)),
         state={'send_data': stub('send_data')}, script={'send_data': raises(RuntimeError('bus'))}),

    # cmd_set_cool_temp: print_stats.state and the heater's target against min_extrude_temp.
    cool('paused_hot'),
    cool('paused_at_min', target=170.0),
    cool('paused_below_min', target=169.9),
    cool('paused_cold', target=0.0),
    cool('paused_int_target', target=220, minimum=170),
    cool('printing', 'printing'),
    *[cool(f'state_{s or "empty"}', s) for s in ('standby', 'complete', 'cancelled', 'error', '', 'Paused')],
    cool('state_not_str', 1),
    cool('target_None', target=None),
    cool('get_heater_raises', script={'extruder.get_heater': raises(gcode.CommandError('Extruder not configured'))}),
    cool('set_variable_raises', script={'gcode.run_script_from_command': seq(raises(gcode.CommandError('no macro')), None)}),
    dict(R, name='FilamentRackWrapper.cmd_set_cool_temp/before_ready', call=('cmd_set_cool_temp', (gcmd('SET_COOL_TEMP'),))),

    # cmd_filament_rack_modify: the three parameters, each defaulting to '-1' with a warning.
    modify('app_form', 'FILAMENT_RACK_MODIFY COLOR_VALUE=0FF0000 MATERIAL_TYPE=101001'),
    modify('all_three', 'FILAMENT_RACK_MODIFY COLOR_VALUE=0FF0000 MATERIAL_TYPE=101001 VENDER=Creality'),
    modify('none', 'FILAMENT_RACK_MODIFY'),
    modify('empty_value', 'FILAMENT_RACK_MODIFY COLOR_VALUE= MATERIAL_TYPE=101001 VENDER=x'),
    modify('lower_case_keys', 'FILAMENT_RACK_MODIFY color_value=1 material_type=2 vender=3'),
    modify('sentinel_values', 'FILAMENT_RACK_MODIFY COLOR_VALUE=-1 MATERIAL_TYPE=None VENDER=-1'),
    modify('quoted_and_duplicate', 'FILAMENT_RACK_MODIFY MATERIAL_TYPE="a b" COLOR_VALUE=1 COLOR_VALUE=2'),
    modify('parameters_None', stub('gcmd'), script={'gcmd.get_command_parameters': None}),
    modify('second_read_fails', stub('gcmd'), script={'gcmd.get_command_parameters': seq({'COLOR_VALUE': 'x'}, None)}),
    modify('rack_data_None', 'FILAMENT_RACK_MODIFY COLOR_VALUE=1 MATERIAL_TYPE=2 VENDER=3', state={'filament_rack_data': None}),

    # quickly_wait_heating: M104, then poll until target +-10 and can_extrude, then G91 / G0 E0.01 F60 / G90.
    heating('in_window'),
    heating('low_edge', temps=(210.0,)),
    heating('below_low_edge', temps=(209.9, 215.0)),
    heating('high_edge', temps=(230.0,)),
    heating('above_high_edge', temps=(230.1, 225.0)),
    heating('climbs', temps=(25.0, 100.0, 215.0)),
    heating('cannot_extrude_then_can', temps=(220.0, 220.0), can=(False, True)),
    heating('shutdown_first', script={'printer.is_shutdown': True}),
    heating('shutdown_while_cold', set_temp=0, target=0.0, temps=(25.0, 25.0, 25.0),
            script={'printer.is_shutdown': seq(False, False, True)}),
    heating('set_temp_float', set_temp=219.7),
    heating('set_temp_tuple', set_temp=(220,)),
    heating('set_temp_None', set_temp=None),
    heating('set_temp_str', set_temp='220'),
    heating('m104_raises', script={'gcode.run_script_from_command': raises(gcode.CommandError('key340'))}),
    heating('toolhead_None', state={'toolhead': None}),
    heating('target_None', target=None),
    heating('monotonic_not_number', temps=(25.0, 215.0), script={'reactor.monotonic': 'x'}),

    # cmd_filament_rack_set_temp: the larger of the two target temps, then wait and M400.
    set_temp('rack_hotter'),
    set_temp('remain_hotter', remain_type='106002', rack_type='101001'),
    set_temp('tie_int_float', remain_type='101009', rack_type='-1', state={'temp': 220.0}),
    set_temp('both_unknown', remain_type=None, rack_type='-1'),
    set_temp('remain_material_None', state={'remain_material': None}),
    set_temp('waiting_raises', script={'quickly_wait_heating': raises(gcode.CommandError('shutdown'))}),
    set_temp('one_temp_None', state={'get_material_target_temp': stub('get_material_target_temp')},
             script={'get_material_target_temp': seq(None, 220)}),
    dict(set_temp('real_wait'), state={'remain_material.type': '101001', 'filament_rack_data': rack_data('106002'),
                                       'toolhead': stub('toolhead', extruder=stub('extruder'))},
         script={'extruder.get_heater': types.SimpleNamespace(target_temp=250.0, smoothed_temp=250.0, can_extrude=True),
                 'printer.is_shutdown': False}),

    # cmd_filament_rack_pre_flush.
    dict(R, name='FilamentRackWrapper.cmd_filament_rack_pre_flush/any', call=('cmd_filament_rack_pre_flush', (gcmd('FILAMENT_RACK_PRE_FLUSH'),))),
    dict(R, name='FilamentRackWrapper.cmd_filament_rack_pre_flush/after_ready',
         call=('cmd_filament_rack_pre_flush', (gcmd('FILAMENT_RACK_PRE_FLUSH X=1'),)),
         state={'toolhead': stub('toolhead'), 'box': stub('box'), 'output_pin_fan0': fan()}),

    # blow, cmd_save_fan, cmd_restore_fan: fan0's value is last_value * scale.
    *[dict(R, name=f'FilamentRackWrapper.blow/{label}', call=('blow', ()), state={'output_pin_fan0': fan0}, script=script)
      for label, fan0, script in (
          ('half', fan(0.5), {}), ('off', fan(0.0), {}), ('full', fan(1.0), {}), ('fan_None', None, {}),
          ('no_scale', types.SimpleNamespace(last_value=0.5), {}), ('str_value', fan('x', 2), {}),
          ('first_script_raises', fan(0.5), {'gcode.run_script_from_command': raises(gcode.CommandError('pin'))}))],
    fan_cmd('cmd_save_fan', 'before_ready'),
    fan_cmd('cmd_save_fan', 'stores', fan()),
    fan_cmd('cmd_save_fan', 'keeps_saved', fan(), 127.5),
    fan_cmd('cmd_save_fan', 'keeps_zero', fan(), 0),
    fan_cmd('cmd_save_fan', 'no_scale', types.SimpleNamespace(last_value=0.5)),
    fan_cmd('cmd_save_fan', 'script_raises', fan(), script={'gcode.run_script_from_command': raises(gcode.CommandError('pin'))}),
    fan_cmd('cmd_restore_fan', 'before_ready_keeps', None, 127.5),
    fan_cmd('cmd_restore_fan', 'restores', fan(), 127.5),
    fan_cmd('cmd_restore_fan', 'restores_zero', fan(), 0.0),
    fan_cmd('cmd_restore_fan', 'nothing_saved', fan()),
    fan_cmd('cmd_restore_fan', 'saved_str', fan(), 'x'),
    fan_cmd('cmd_restore_fan', 'script_raises', fan(), 127.5, {'gcode.run_script_from_command': raises(gcode.CommandError('pin'))}),

    # cmd_filament_rack_flush: base length, colour adjustment, one segment per cal_flush_list entry, save.
    flush('different_types'),
    flush('same_type', rack=('101001', '-1')),
    flush('colours_compared', remain=('101001', '0FF0000'), rack=('106002', '000FF00')),
    *[flush(f'colour_ignored_{label}', remain=('101001', r), rack=('106002', c))
      for label, r, c in (('remain_minus_1', '-1', '000FF00'), ('rack_none', '0FF0000', 'none'),
                          ('rack_unknown', '0FF0000', 'unknown'), ('remain_None', None, '000FF00'),
                          ('rack_None', '0FF0000', None))],
    *[flush(f'flush_len_{label}', remain=('101001', '0FF0000'), rack=('106002', '000FF00'),
            script={'box_action.get_flush_len': value})
      for label, value in (('zero', 0), ('None', None), ('below_base', 100), ('tie_int', 370), ('text', 'x'))],
    flush('colour_six_chars', remain=('101001', 'FF0000'), rack=('106002', '000FF00')),
    flush('colour_empty', remain=('101001', ''), rack=('106002', 'F')),
    flush('colour_not_hex', remain=('101001', '0ZZ0000'), rack=('106002', '000FF00')),
    flush('colour_int', remain=('101001', 5), rack=('106002', '000FF00')),
    flush('get_flush_len_raises', remain=('101001', '0FF0000'), rack=('106002', '000FF00'),
          script={'box_action.get_flush_len': raises(RuntimeError('box'))}),
    flush('no_segment', lengths=()),
    flush('two_segments', lengths=(100.0, 50.0)),
    flush('three_segments', lengths=(100.0, 50.0, 20.0)),
    flush('remain_hotter_two', lengths=(100.0, 50.0), remain=('106002', None), rack=('101001', '-1')),
    flush('equal_temps_two', lengths=(100.0, 50.0), remain=('103001', None), rack=('106002', '-1')),
    flush('check_false_first', lengths=(100.0, 50.0), script={'box_action.check_flush_temp_and_extrude': False}),
    flush('check_false_second', lengths=(100.0, 50.0), script={'box_action.check_flush_temp_and_extrude': seq(True, False)}),
    flush('check_None_and_zero', lengths=(100.0, 50.0), script={'box_action.check_flush_temp_and_extrude': seq(None, 0)}),
    flush('rack_type_unknown', rack=('-1', '-1')),
    flush('temp_None', state={'get_material_target_temp': stub('get_material_target_temp')},
          script={'get_material_target_temp': seq(240, 215, None, 250)}),
    flush('box_None', state={'box': None}),
    flush('save_raises', state={'remain_material.save': stub('save')}, script={'save': raises(RuntimeError('disk'))}),
    *[flush(f'is_different_{label}', state={'is_different_type_material': stub('is_different_type_material')},
            script={'is_different_type_material': value})
      for label, value in (('1', 1), ('0', 0), ('raises', raises(RuntimeError('db'))))],
]
