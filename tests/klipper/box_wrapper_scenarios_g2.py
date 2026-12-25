# Drive scenarios for box_wrapper, group 2: config, state and files.
# Run against stock: tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_g2.py
import configfile, configparser, json, os, sys
exec(open('/repo/tests/klipper/box_wrapper_common.py').read())


def box_config(**options):
    """A recording config for [box], with the stock board's required sections and these options."""
    fileconfig = configparser.RawConfigParser()
    fileconfig.read_dict({**BOX['sections'], 'box': {'bus': 'serial485', **options}})
    return stub('config', configfile.ConfigWrapper(stub('printer'), fileconfig, {}, 'box'))


def cfg(name, **options):
    """BoxCfg.__init__ again on a fresh config; returns the attributes the test is about."""
    conf = box_config(**options)
    return dict(BOX, name=f'BoxCfg.__init__/{name}', call=('probe', ()),
                state={'probe': lambda: (lambda c: (c.__init__(conf), {k: v for k, v in vars(c).items()
                                                                      if k in WATCH}))(target().box_action.boxcfg)})


WATCH = ('bus', 'has_extrude_pos', 'filament_sensor', 'box_need_clean_length', 'cut_pos_x', 'cut_velocity',
         'Tn_extrude_percent', 'Tn_extrude_velocity', 'Tn_retrude_velocity', 'clean_pos_left', 'safe_pos_x')


def save(method, *args, state=None, script=None, name=None, **kwargs):
    return dict(BOX, name=f'BoxSave.{method}/{name or "plain"}', state=state or {}, script=script or {},
                call=(f'box_action.box_save.{method}', args, kwargs))


def fan_pin(value, scale=255.0):
    return stub('fan', last_value=value, scale=scale)


def cut(method, *args, state=None, name=None):
    return dict(BOX, name=f'CutSensor.{method}/{name or "plain"}', state=state or {},
                call=(f'box_action.cut.{method}', args))


BOX['files'] = FILE_STATE


def save_data(**slots):
    """A tn_data base_data dict: T1..T4 with the five save parts, '-1' unless given as T<b>_<part>=[..]."""
    parts = ('vender', 'remain_len', 'color_value', 'material_type', 'change_color_num')
    return {f'T{b}': {part: slots.get(f'T{b}_{part}', ['-1'] * 4) for part in parts} for b in range(1, 5)}


def box_state_class():
    return sys.modules['extras.box_wrapper'].BoxState


def from_file(name, content):
    """BoxState built inside the call from this tn_data.json content (None: no file)."""
    return dict(cls='ParseData', name=f'BoxState.__init__/file_{name}', files={**FILE_STATE, TN_DATA: content},
                call=('probe', ()), state={'probe': lambda: (lambda b: (b.tn_save_data == save_data(),
                                                                        b.Tn_data['enable']))(box_state_class()())})


STATE = dict(cls='BoxState', files=FILE_STATE)


def st(method, *args, name=None, state=None, files=None, script=None, **kwargs):
    return dict(STATE, name=f'BoxState.{method}/{name or "plain"}', state=state or {}, script=script or {},
                files={**FILE_STATE, **(files or {})}, call=(method, args, kwargs))


def tn_data_with(**slots):
    """Tn_data as generate_Tn_data leaves it, with T<b>_<part> lists overridden."""
    data = {'filament': 1, 'state': 'None', 'auto_refill': 1, 'enable': 1, 'filament_useup': 1, 'same_material': []}
    for b in range(1, 5):
        data[f'T{b}'] = {part: slots.get(f'T{b}_{part}', ['-1'] * 4)
                         for part in ('vender', 'remain_len', 'color_value', 'material_type', 'change_color_num')}
    return data


def set_tn_data(content):
    """Puts tn_data.json in this state after construction (None: removed)."""
    if content is None:
        os.remove(TN_DATA)
    else:
        with open(TN_DATA, 'w') as f:
            f.write(content)


def save_after(name, content, *args, **kwargs):
    """update_tn_save_data with tn_data.json set to content just before the call."""
    return dict(STATE, name=f'BoxState.update_tn_save_data/{name}', call=('probe', ()),
                state={'probe': lambda: (set_tn_data(content), target().update_tn_save_data(*args, **kwargs))[1]})


GENERIC_DB = shipped_material_database()
F008_DB = shipped_material_database('F008_material_database.json')


def act(method, *args, name, files=None, state=None, script=None, **kwargs):
    return dict(BOX, name=f'BoxAction.{method}/{name}', files={**FILE_STATE, **(files or {})}, state=state or {},
                script=script or {}, call=(f'box_action.{method}', args, kwargs))


def slots_t1(*types):
    return {'box_action.box_state.Tn_data': tn_data_with(T1_material_type=list(types))}


def wrapper(method, *args, name, files=None, state=None, **kwargs):
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{method}/{name}', files={**FILE_STATE, **(files or {})},
                state=state or {}, call=(method, args, kwargs))



def flush_list(name, src, start, **state):
    """cal_flush_list on a list of the caller's; returns that list afterwards."""
    return dict(BOX, name=f'BoxAction.cal_flush_list/{name}', state={**state, 'probe': lambda: (
        lambda cal: (target().box_action.cal_flush_list(src, cal), cal)[1])(list(start))}, call=('probe', ()))

HEATER = json.dumps({'T1': [{'auto_dry_enable': 0, 'auto_humidity_enable': 0, 'num': 9}, {'auto_dry_enable': 0}],
                     '1': {'num': '1', 'is_running': True, 'keep_temp': 55, 'keep_dry_bin_list': [1]},
                     'other': 1})

SCENARIOS = [
    # BoxCfg.__init__
    cfg('defaults'),
    cfg('has_extrude_pos_1', has_extrude_pos='1'),
    cfg('has_extrude_pos_2', has_extrude_pos='2'),
    cfg('has_extrude_pos_negative', has_extrude_pos='-1'),
    cfg('has_extrude_pos_text', has_extrude_pos='yes'),
    cfg('filament_sensor', filament_sensor='filament_sensor'),
    cfg('bus_empty', bus=''),
    dict(BOX, name='BoxCfg.__init__/bus_missing', call=('probe', ()),
         state={'probe': lambda: target().box_action.boxcfg.__init__(config('box'))}),
    cfg('percent_mismatch', Tn_extrude_percent='50,50'),
    cfg('percent_matched', Tn_extrude_percent='50,50', Tn_extrude_velocity='360,300'),
    cfg('need_clean_above_first', box_first_clean_length='60', box_need_clean_length='70'),
    cfg('cut_velocity_above_max', cut_velocity='48001'),
    cfg('cut_pos_x_owner', cut_pos_x='-7.40'),
    cfg('cut_pos_x_below_min', cut_pos_x='-11'),
    cfg('extrude_temp_above_max', Tn_extrude_temp='391'),

    # BoxState: tn_data.json at construction
    from_file('missing', None),
    from_file('empty', ''),
    from_file('corrupt', '{"base_data": '),
    from_file('empty_object', '{}'),
    from_file('empty_list', '[]'),
    from_file('list', '[1]'),
    from_file('number', '5'),
    from_file('string', '"text"'),
    from_file('null', 'null'),
    from_file('no_base_data', '{"enable": 0, "last_cmd": "T1A"}'),
    from_file('no_change_color_num', '{"base_data": {"T1": {}}, "enable": 0}'),
    from_file('valid', json.dumps({'base_data': save_data(T1_vender=['Creality', '-1', '-1', '-1']), 'enable': 0})),
    from_file('change_color_num_elsewhere', '{"base_data": {}, "x": {"change_color_num": 1}}'),

    # BoxState accessors
    st('generate_Tn_map'), st('generate_Tnn_map'), st('generate_Tnn_content'), st('generate_tn_save_data'),
    st('modify_Tn_data', 1, 0, 'x', uppart='enable', name='uppart_enable'),
    st('modify_Tn_data', 1, 'v', 'state', uppart='map', name='uppart_map_ignored'),
    st('modify_Tn_data', 0, 'v', 'state', name='addr_0'),
    st('modify_Tn_data', 5, 'v', 'state', name='addr_5'),
    st('modify_Tn_data', None, 'v', 'state', name='addr_none'),
    st('modify_Tn_data', 1.5, 'v', 'state', name='addr_float'),
    st('modify_Tn_data', 1, 'v', 'nope', name='part_unknown'),
    st('modify_Tn_data', 1, 'v', 'vender', None, name='num_none'),
    st('modify_Tn_data', 1, 'v', 'vender', 'a', name='num_lowercase'),
    st('modify_Tn_data', 1, 'none', 'vender', 'B', name='data_none_text'),
    st('modify_Tn_data', 2, 'PLA', 'material_type', 'C', name='list_part'),
    st('modify_Tn_data', 2, 'PLA', 'material_type', 'C', cmd=True, name='list_part_cmd_true'),
    st('modify_Tn_data', 2, 'PLA', 'material_type', 'C', cmd=1, name='list_part_cmd_1'),
    st('modify_Tn_data', 3, 'loaded', 'state', 'D', name='scalar_part'),
    st('get_Tn_data', 1, 'x', uppart='filament', name='uppart_filament'),
    st('get_Tn_data', 1, 'x', uppart='state', name='uppart_state'),
    st('get_Tn_data', 1, 'nope', name='part_unknown'),
    st('get_Tn_data', 9, 'vender', 'A', name='addr_9'),
    st('get_Tn_data', 1, 'vender', 'E', name='num_bad'),
    st('get_Tn_data', 1, 'color_value', 'D', name='list_part'),
    st('get_Tn_data', 1, 'sn', name='scalar_part'),
    st('get_Tn_data', 1, 'state', name='state_part'),
    st('get_Tn_data', 1, 'sn', log=False, name='no_log'),
    st('modify_Tn_inner_data', 1, 'full', 'x', uppart='buffer', name='uppart_buffer'),
    st('modify_Tn_inner_data', 0, 1, 'filament_sensor', subpart='material', name='addr_0'),
    st('modify_Tn_inner_data', 1, 1, 'nope', subpart='material', name='part_unknown'),
    st('modify_Tn_inner_data', 1, 1, 'filament_sensor', name='subpart_none'),
    st('modify_Tn_inner_data', 1, 1, 'filament_sensor', 'A', 'connections', name='connections'),
    st('get_Tn_inner_data', 1, 'x', uppart='buffer', name='uppart_buffer'),
    st('get_Tn_inner_data', 4, 'filament_sensor', subpart='material', name='material'),
    st('get_Tn_inner_data', 4, 'filament_sensor', subpart='other', name='subpart_bad'),
    st('get_Tnn_map'),
    st('get_Tnn_content', 'T2C', name='known'),
    st('get_Tnn_content', 'T5A', name='unknown'),
    st('get_Tnn_content', tnn='T1A', name='keyword'),
    st('get_box_mode', 2, name='addr_2'),
    st('get_box_mode', addr=2, name='keyword'),
    st('get_box_mode', 7, name='addr_7'),
    st('e_err_set'), st('clear_e_err', state={'extrude_err': True}),
    st('clear_color_count', state={'Tn_data': tn_data_with(T1_change_color_num=['3', '-1', '2', '-1'])}),
    st('clear_color_count', state={'Tn_data': {f'T{b}': {} for b in range(1, 5)}}, name='missing_key'),
    st('clear_color_count', state={'Tn_data': {f'T{b}': {'change_color_num': 5} for b in range(1, 5)}}, name='not_sized'),
    st('sync_tn_data', 'T1', 0b0101, name='mask_a_c',
       state={'tn_save_data': save_data(T1_vender=['Creality', '-1', 'Brand', '-1'],
                                        T1_color_value=['#ff0000', '-1', '#00ff00', '-1'],
                                        T1_material_type=['101001', '-1', '106002', '-1'])}),
    st('sync_tn_data', 'T1', 0b0010, name='unknown_vender_saved_colour',
       state={'tn_save_data': save_data(T1_color_value=['-1', '#0000ff', '-1', '-1'],
                                        T1_material_type=['-1', '101001', '-1', '-1'])}),
    st('sync_tn_data', 'T2', 0b0001, name='no_change_color_num',
       state={'tn_save_data': {**save_data(T2_vender=['Creality', '-1', '-1', '-1']),
                               'T2': {'vender': ['Creality'] * 4, 'remain_len': ['100'] * 4, 'color_value': ['#fff'] * 4,
                                      'material_type': ['101001'] * 4}}}),
    st('sync_tn_data', 'T1', 'x', name='mask_text'),
    st('update_tn_save_data', 'bogus', name='part_invalid'),
    st('update_tn_save_data', 'base_data', name='read_only'),
    st('update_tn_save_data', 'enable', enable=0, save=True, name='enable_saved'),
    save_after('file_missing', None, 'last_cmd', last_cmd='T2B', save=True),
    save_after('file_corrupt', '{oops', 'tnn_map', tnn_map={'T1A': 'T2B'}, save=True),
    save_after('file_list', '[]', 'enable', enable=1, save=True),
    save_after('keeps_other_keys', '{"base_data": {}, "x": 1}', 'enable', enable=1, save=True),
    st('modify_tn_save_data', 1, 'Creality', 'vender', 'A', name='store'),
    st('modify_tn_save_data', 0, 'Creality', 'vender', 'A', name='addr_0'),
    st('modify_tn_save_data', 1, 'Creality', 'state', 'A', name='part_bad'),
    st('modify_tn_save_data', 1, 'Creality', 'vender', 'E', name='num_bad'),
    st('get_tn_save_data', 1, 'color_value', 'B', name='read'),
    st('get_tn_save_data', 1, 'state', 'B', name='part_bad'),
    st('get_tn_save_data', 1, 'color_value', 'Z', name='num_bad'),
    st('update_same_material_list', name='nothing_loaded'),
    *[st('update_same_material_list', name=f'grouped_{db}', files={MATERIAL_DATABASE: shipped_material_database(db)},
         state={'Tn_data': tn_data_with(T1_vender=['Creality', 'Creality', 'none', 'unknown'],
                                        T1_color_value=['#FF0000', '#ff0000', '#00ff00', '#0000ff'],
                                        T1_material_type=['101001', '101001', '101001', '199999'],
                                        T2_vender=['Creality', '-1', '-1', '-1'],
                                        T2_color_value=['#ff0000', '-1', '-1', '-1'],
                                        T2_material_type=['106002', '-1', '-1', '-1'])})
      for db in ('material_database.json', 'F008_material_database.json')],
    st('update_same_material_list', name='database_corrupt', files={MATERIAL_DATABASE: '[1, 2'},
       state={'Tn_data': tn_data_with(T1_vender=['Creality', '-1', '-1', '-1'], T1_color_value=['#fff', '-1', '-1', '-1'],
                                      T1_material_type=['101001', '-1', '-1', '-1'])}),
    st('update_same_material_list', name='type_not_str',
       state={'Tn_data': tn_data_with(T1_vender=['Creality', '-1', '-1', '-1'], T1_color_value=['#fff', '-1', '-1', '-1'],
                                      T1_material_type=[7, '-1', '-1', '-1'])}),

    # BoxAction: flushing sign
    act('has_flushing_sign', name='present', files={FLUSHING_SIGN: ''}),
    act('has_flushing_sign', name='absent'),
    act('set_flushing_sign', name='plain'),
    act('reset_flushing_sign', name='plain'),

    # BoxAction: material database readers
    *[act(m, name=f'{n}_{db}', files={MATERIAL_DATABASE: content}, **kw)
      for m in ('get_material_target_temp', 'get_material_target_max_temp', 'get_material_type',
                'get_material_max_extrusion_speed')
      for db, content in (('generic', GENERIC_DB), ('f008', F008_DB))
      for n, kw in (('type_hit', {'type': '101001'}), ('type_miss', {'type': '199999'}),
                    ('type_is_id', {'type': '01001'}))],
    *[act(m, name=n, files=files, state=state, **kw)
      for m in ('get_material_target_temp', 'get_material_type')
      for n, files, state, kw in (
          ('no_arguments', {}, {}, {}),
          ('database_missing', {}, {}, {'type': '101001'}),
          ('database_corrupt', {MATERIAL_DATABASE: '{"result": '}, {}, {'type': '101001'}),
          ('database_list', {MATERIAL_DATABASE: '[]'}, {}, {'type': '101001'}),
          ('tnn_lookup', {MATERIAL_DATABASE: GENERIC_DB}, slots_t1('106002', '1', 'None', '-1'), {'tnn': 'T1A'}),
          ('tnn_short_type', {MATERIAL_DATABASE: GENERIC_DB}, slots_t1('106002', '1', 'None', '-1'), {'tnn': 'T1B'}),
          ('tnn_none_type', {MATERIAL_DATABASE: GENERIC_DB}, slots_t1('106002', '1', 'None', '-1'), {'tnn': 'T1C'}),
          ('tnn_unknown', {MATERIAL_DATABASE: GENERIC_DB}, {}, {'tnn': 'T9Z'}),
          ('type_int', {MATERIAL_DATABASE: GENERIC_DB}, {}, {'type': 7}))],

    # BoxAction: flush temperature, velocity and length
    act('get_flush_temp', 'T4D', 'T1A', name='no_remain_material', files={MATERIAL_DATABASE: GENERIC_DB}),
    *[act(m, 'T4D', 'T1A', name=n, files={MATERIAL_DATABASE: GENERIC_DB},
          state={**slots_t1(t1, '-1', '-1', '-1'), 'box_action.remain_material': stub('remain', type=last)})
      for m in ('get_flush_temp', 'get_flush_max_temp')
      for n, last, t1 in (('pla_to_petg', '101001', '106002'), ('petg_to_pla', '106002', '101001'),
                          ('same', '101001', '101001'), ('unknown_last', None, '101001'))],
    *[act('_get_nozzle_diameter', *args, name=n, script=script) for n, args, script in (
        ('nozzle_0_6', (), {'printer.lookup_object': PrinterExtruder(0.6)}),
        ('nozzle_zero', (0.4,), {'printer.lookup_object': PrinterExtruder(0)}),
        ('no_extruder', (), {'printer.lookup_object': raises(configfile.error('no extruder'))}),
        ('other_class', (0.5,), {'printer.lookup_object': stub('ext')}),
        ('nozzle_text', (), {'printer.lookup_object': PrinterExtruder('0.4')}))],
    *[act('get_flush_velocity', 'T4D', 'T1A', name=n, files={MATERIAL_DATABASE: db}, state=state,
          script={'printer.lookup_object': PrinterExtruder(nozzle)})
      for n, db, state, nozzle in (
          ('database_hit', GENERIC_DB, slots_t1('101001', '-1', '-1', '-1'), 0.4),
          ('database_miss', GENERIC_DB, slots_t1('199999', '-1', '-1', '-1'), 0.4),
          ('no_velocity_config', GENERIC_DB, {**slots_t1('199999', '-1', '-1', '-1'),
                                              'box_action.boxcfg.Tn_extrude_velocity': ()}, 0.4),
          ('nozzle_0_6', GENERIC_DB, slots_t1('101001', '-1', '-1', '-1'), 0.6),
          ('baseline_0_6', GENERIC_DB, {**slots_t1('101001', '-1', '-1', '-1'),
                                        'box_action.boxcfg.baseline_nozzle_diameter': 0.6}, 0.4))],
    *[act('get_flush_len', scv, tcv, name=n) for n, scv, tcv in (
        ('red_to_blue', [255, 0, 0], [0, 0, 255]), ('white_to_black', [255, 255, 255], [0, 0, 0]),
        ('black_to_white', [0, 0, 0], [255, 255, 255]), ('same', [10, 20, 30], [10, 20, 30]),
        ('scv_text', 'FF0000', [0, 0, 255]), ('tcv_text', [255, 0, 0], '0000FF'),
        ('scv_tuple_2', (1, 2), [0, 0, 255]))],
    *[flush_list(f'src_{src}', src, []) for src in (0, 50, 90, 95, 100, 101, 169, 170, 171, 180, 250, 260, 400, 1000)],
    flush_list('list_not_empty', 150, [5]),
    flush_list('src_none', None, []),
    flush_list('need_max_95', 400, [], **{'box_action.boxcfg.box_need_clean_length_max': 95}),
    flush_list('need_0_within_max', 100, [], **{'box_action.boxcfg.box_need_clean_length': 0}),
    dict(flush_list('need_0_over_max', 400, [], **{'box_action.boxcfg.box_need_clean_length': 0}), timeout=2),

    # MultiColorMeterialBoxWrapper: box_heater.json
    wrapper('dump_dry_state', name='plain'),
    wrapper('load_dry_state', name='file_missing'),
    wrapper('load_dry_state', name='file_corrupt', files={BOX_HEATER: '{"T1": '}),
    wrapper('load_dry_state', name='file_list', files={BOX_HEATER: '[]'}),
    wrapper('load_dry_state', name='restore', files={BOX_HEATER: HEATER}),
    wrapper('load_dry_state', name='info_null', files={BOX_HEATER: '{"2": null}'}),
    wrapper('load_dry_state', name='info_unknown_key', files={BOX_HEATER: '{"3": {"num": "3", "colour": 1}}'}),
    wrapper('load_dry_state', name='bins_not_iterable', files={BOX_HEATER: '{"T2": 5}'}),

    # BoxSave
    save('save_fan', name='no_pin'),
    save('save_fan', name='fan0', state={'box_action.box_save.output_pin_fan0': fan_pin(0.5)}),
    save('save_fan', name='fan0_saved', state={'box_action.box_save.output_pin_fan0': fan_pin(0.5),
                                               'box_action.box_save.fan0_last_value': 200.0}),
    save('save_fan', name='fan2', state={'box_action.box_save.output_pin_fan2': fan_pin(1.0)}),
    save('save_fan', name='fan0_no_scale', state={'box_action.box_save.output_pin_fan0': stub('fan', last_value=0.5)}),
    save('restore_fan', name='no_pin', state={'box_action.box_save.fan0_last_value': 100.0}),
    save('restore_fan', name='fan0', state={'box_action.box_save.output_pin_fan0': fan_pin(0.5),
                                            'box_action.box_save.fan0_last_value': 127.5}),
    save('restore_fan', name='fan0_nothing_saved', state={'box_action.box_save.output_pin_fan0': fan_pin(0.5)}),
    save('restore_fan', name='fan0_text', state={'box_action.box_save.output_pin_fan0': fan_pin(0.5),
                                                 'box_action.box_save.fan0_last_value': 'high'}),
    save('restore_fan', name='fan2', state={'box_action.box_save.output_pin_fan2': fan_pin(1.0),
                                            'box_action.box_save.fan2_last_value': 255.0}),
    save('save_printer_accel', 300.0, 5000, 1.0),
    save('save_printer_accel', 300.0, 5000, None, name='speed_factor_none'),
    save('save_printer_accel', 300.0, 5000, 'x', name='speed_factor_text'),
    save('restore_printer_accel', name='saved', state={'box_action.box_save.max_velocity': 300.0,
                                                       'box_action.box_save.max_accel': 5000.7,
                                                       'box_action.box_save.speed_factor': 6000.0}),
    save('restore_printer_accel', name='speed_factor_none', state={'box_action.box_save.max_velocity': 300.0,
                                                                   'box_action.box_save.max_accel': 5000}),
    save('restore_printer_accel', name='nothing_saved'),
    save('restore_printer_accel', name='accel_zero', state={'box_action.box_save.max_velocity': 300.0,
                                                            'box_action.box_save.max_accel': 0}),
    save('restore_printer_accel', name='script_raises', state={'box_action.box_save.max_velocity': 300.0,
                                                               'box_action.box_save.max_accel': 5000,
                                                               'box_action.box_save.speed_factor': 6000.0},
         script={'gcode.run_script_from_command': seq(None, None, raises(ValueError('M220 rejected')))}),
    save('recode_err', 'not_a_listed_err', name='unknown'),
    save('recode_err', None, name='none'),
    save('recode_err', 'cut_err', 'T1A', 'T2B', 1, 'T2B', name='all_args'),
    save('recode_err', 'cut_err', None, 0, 0, '', name='falsy_args'),
    save('recode_err', 'macro_cut_err', 'T1A', 'T2B', 1, name='macro_with_tnn'),
    save('recode_err', 'cr_break_cut_err', tnn='T3C', name='cr_break_with_tnn'),
    save('recode_err', 'filament_err', tnn='T1A', name='filament_err'),
    save('recode_err', 'filament_err', tnn='T1A', filament_sensor_enable=False, name='filament_err_sensor_off'),
    save('recode_err', 'retrude_err', state={'box_action.box_save.error': 'cut_err'}, name='already_set'),
    save('clear_err', state={'box_action.box_save.error': 'cut_err', 'box_action.box_save.last_err': 'x',
                             'box_action.box_save.error_next_macro': ['M1'], 'box_action.box_save.resume_tnn': 'T1A'}),
    save('get_err', state={'box_action.box_save.error': 'cut_err'}),
    save('save_err_tnn', 'T1A', 'T2B', 1, 'T2B'),
    save('save_err_tnn', name='defaults'),
    save('find_objs'),
    save('find_objs', name='no_fan0', script={'printer.lookup_object': raises(configfile.error('no fan0'))}),
    save('save_resume_tnn', 'T4D'),
    save('clear_resume_tnn', state={'box_action.box_save.resume_tnn': 'T4D'}),

    # CutSensor
    cut('__init__', stub('config2'), '!nozzle_mcu:PB9', name='switch_pin_set'),
    cut('__init__', stub('config2'), None, name='switch_pin_none'),
    cut('__init__', stub('config2'), '', name='switch_pin_empty'),
    cut('_button_handler', 100.0, 1, name='pressed'),
    cut('_button_handler', 100.0, 0, name='released_at_start'),
    cut('_button_handler', 100.0, 0, state={'box_action.cut.cut_present': 1}, name='released'),
    cut('_button_handler', 100.0, 1, state={'box_action.cut.cut_present': 1}, name='repeated'),
    cut('_button_handler', 100.0, True, state={'box_action.cut.cut_present': 1}, name='true_after_one'),
    cut('state', state={'box_action.cut.cut_present': 1}, name='present'),
    cut('state', name='absent'),
]
