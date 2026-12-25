# Drive scenarios for box_wrapper, group 1: parsing and pure helpers.
# Run against stock: tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_g1.py
exec(open('/repo/tests/klipper/box_wrapper_common.py').read())


def box_save(**attrs):
    """A stub BoxSave with the attributes error.__init__ reads, at their init.txt defaults."""
    return stub('box_save', **{'last_err': None, 'move_z': 0.0, 'max_velocity': None, 'max_accel': None,
                               'speed_factor': None, **attrs})


# error(...) is built once with throwaway arguments; the scenario's call is __init__ again.
ERR = dict(cls='error', args={'msg': 'construct', 'gcode': stub('gcode0'), 'reactor': stub('reactor0'),
                               'stats': 'standby', 'box_save': box_save()})


def err_init(msg, stats='standby', pause_start=False, **saved):
    return dict(ERR, call=('__init__', (msg, stub('gcode'), stub('reactor'), stats, box_save(**saved))),
                script={'gcode.printer.lookup_object': stub('pause_resume', pause_start=pause_start)})


def status(**data):
    """A checked frame F7 addr len state func data.. crc whose 13 status bytes are data[0..12]."""
    body = [25, 40, 0, 1, 0, 0, 0x01, 30, 50, 0, 31, 51, 0]
    for k, v in data.items():
        body[int(k[1:])] = v
    return bytes([0xf7, 0x01, 16, 0x00, 0x0a, *body, 0x99])


PARSE = dict(cls='ParseData')


def request(*data):
    """A request as BoxAction.send_data hands it on: addr len state cmd data.. (no head, no crc)."""
    return bytes([0x01, len(data) + 2, 0x00, 0x02, *data])


def response(data, func=0x02, crc=0xcc):
    """A checked response frame F7 addr len state func data.. crc, len = len(data) + 3."""
    return bytes([0xf7, 0x01, len(data) + 3, 0x00, func]) + data + bytes([crc])


def parse(name, method, *args):
    return dict(PARSE, name=f'ParseData.{method}/{name}', call=(method, args))


def colour(name, method, cv):
    """convert_scv/convert_tcv on the real BoxAction, returning the result and the rgb_t fields after."""
    field = method[-3:]
    return dict(BOX, name=f'BoxAction.{method}/{name}', call=('probe', ()),
                state={'probe': lambda: (lambda result, c: (result, c.r, c.g, c.b))(
                    getattr(target().box_action, method)(cv), getattr(target().box_action, field))})


DRY = dict(cls='DryRunInfo', args={'num': '1'})
COLOURS = (('list', [255, 128, 0]), ('tuple', (1, 2, 3)), ('bytes', b'\xff\x00\x01'),
           ('bytearray', bytearray(b'\x01\x02\x03')), ('dict', {0: 1, 1: 2, 2: 3}), ('longer', [1, 2, 3, 4]),
           ('hex', 'FF0000'), ('hash_hex', '#FF0000'), ('empty_str', ''), ('empty_list', []),
           ('short_list', [1, 2]), ('tuple_1', (7,)), ('tuple_0', ()), ('tuple_2', (1, 2)),
           ('over', [256, 0, 0]), ('negative', [-1, 0, 0]), ('float', [255.0, 0, 0]), ('bool', [True, 0, 0]),
           ('none', None), ('int', 0xff0000), ('dict_missing', {'a': 1}))

SCENARIOS = [
    # error.__init__
    dict(err_init('!! {"code":"key831"}'), name='error.__init__/first'),
    dict(err_init('!! {"code":"key890"}', last_err='!! {"code":"key890"}'), name='error.__init__/same_key890'),
    dict(err_init('!! {"code":"key831"}', last_err='!! {"code":"key831"}'), name='error.__init__/same_other'),
    *[dict(err_init(f'!! {{"code":"{k}"}}', move_z=3.0, stats='printing'), name=f'error.__init__/early_{k}')
      for k in ('key843', 'key853', 'key858', 'key859', 'key860', 'key861', 'key862')],
    dict(err_init('!! {"code":"key8430"}', move_z=3.0), name='error.__init__/early_substring'),
    dict(err_init('m', move_z=3.0), name='error.__init__/move_z'),
    dict(err_init('m', move_z=-3.0), name='error.__init__/move_z_negative'),
    dict(err_init('m', max_velocity=300.0, max_accel=20000.7, speed_factor=1.0), name='error.__init__/limits'),
    dict(err_init('m', max_velocity='fast'), name='error.__init__/max_velocity_str'),
    dict(err_init('m', stats='paused'), name='error.__init__/paused'),
    dict(err_init('m', stats='printing'), name='error.__init__/printing'),
    dict(err_init('m', stats='printing', pause_start=True), name='error.__init__/printing_pausing'),
    dict(err_init('m', stats='printing', pause_start=None), name='error.__init__/printing_pause_start_none'),
    dict(err_init('m', stats='printing', pause_start=0), name='error.__init__/printing_pause_start_zero'),
    dict(err_init('m', stats=None), name='error.__init__/stats_none'),
    dict(err_init(None), name='error.__init__/msg_none'),
    dict(err_init(b'm', last_err=b'm'), name='error.__init__/msg_bytes_same'),
    dict(err_init('m', move_z=3.0), name='error.__init__/script_raises',
         script={'gcode.run_script_from_command': seq(None, raises(ValueError('bad move')))}),
    dict(ERR, name='error.__init__/one_argument', call=('__init__', ('m',))),
    dict(ERR, name='error.__str__/args', call=('__str__', ())),
    dict(ERR, name='error.__str__/positional',
         state={'probe': lambda: (lambda e: (e.args[0], len(e.args), str(e)[:20]))(
             type(target())('m', stub('gcode'), stub('reactor'), 'standby', box_save()))},
         call=('probe', ())),

    # ParseData.__init__, parse_*_to_byte
    dict(PARSE, name='ParseData.__init__/extra_argument', call=('__init__', (1,))),
    dict(PARSE, name='ParseData.__init__/keyword', call=('__init__', (), {'x': 1})),
    *[parse(n, 'parse_uint16_num_to_byte', v) for n, v in
      (('0x1234', 0x1234), ('0x12345', 0x12345), ('minus_1', -1), ('true', True), ('zero', 0),
       ('str', 'x'), ('none', None), ('float', 1.5))],
    *[parse(n, 'parse_num_string_to_byte', v) for n, v in
      (('digits', '012'), ('empty', ''), ('letter', '1a'), ('256_str', '256'), ('list', ['255', '1']),
       ('list_256', ['256']), ('list_minus_1', [-1]), ('bytes', b'12'), ('int', 5), ('none', None))],
    *[parse(n, 'parse_num_to_byte', v) for n, v in
      (('0', 0), ('255', 255), ('256', 256), ('minus_1', -1), ('true', True), ('str', '1'),
       ('bytes', b'\x01'), ('float', 1.0), ('none', None))],

    # ParseData.get_key_from_value
    parse('first_of_equal_values', 'get_key_from_value',
          {'GET_FILAMENT_SENSOR_STATE': b'\x08', 'GET_FILAMENT_AND_BUFFER_STATE': b'\x08'}, b'\x08'),
    parse('int_against_bytes', 'get_key_from_value', {'GET_FILAMENT_SENSOR_STATE': b'\x08'}, 8),
    parse('state_zero', 'get_key_from_value', {'OK': 0, 'PARAMS_ERR': 1}, 0),
    parse('no_match', 'get_key_from_value', {'OK': 0}, 7),
    parse('empty', 'get_key_from_value', {}, 0),
    parse('list', 'get_key_from_value', [1, 2], 1),
    parse('none', 'get_key_from_value', None, 1),
    dict(PARSE, name='ParseData.get_key_from_value/triples', call=('get_key_from_value', (stub('d'), 1)),
         script={'d.items': [(1, 2, 3)]}),

    # ParseData.get_cmd_num
    *[parse(f'{method}_{mask}', 'get_cmd_num', request(mask), method)
      for method in ('CHAR', 'NUM') for mask in (0, 1, 5, 15, 0x1f)],
    parse('lowercase', 'get_cmd_num', request(15), 'char'),
    parse('bytes_method', 'get_cmd_num', request(15), b'CHAR'),
    parse('none_method', 'get_cmd_num', request(15), None),
    parse('mask_minus_1', 'get_cmd_num', [1, 3, 0, 2, -1], 'NUM'),
    parse('short', 'get_cmd_num', request()[:4], 'CHAR'),
    parse('none', 'get_cmd_num', None, 'CHAR'),
    parse('str', 'get_cmd_num', 'abcde', 'CHAR'),

    # ParseData.get_rfid
    parse('two_slots', 'get_rfid', response(b'A:1234;B:5678;')),
    parse('empty_value', 'get_rfid', response(b'A:;')),
    parse('repeated_slot', 'get_rfid', response(b'A:1;A:2;')),
    parse('slot_e', 'get_rfid', response(b'E:12;')),
    parse('colon_first_func_2', 'get_rfid', response(b':12;')),
    parse('colon_first_func_A', 'get_rfid', response(b':12;', func=0x41)),
    parse('no_semicolon', 'get_rfid', response(b'A:12')),
    parse('no_semicolon_crc_3b', 'get_rfid', response(b'A:12', crc=0x3b)),
    parse('high_bytes', 'get_rfid', response(b'A:\x80\xff;')),
    parse('no_data', 'get_rfid', response(b'')),
    parse('len_too_big', 'get_rfid', bytes([0xf7, 1, 20, 0, 2]) + b'A:1;' + b'\xcc'),
    parse('short', 'get_rfid', b'\xf7\x01'),
    parse('none', 'get_rfid', None),
    parse('str', 'get_rfid', 'f7010a'),
    parse('list', 'get_rfid', list(response(b'A:1234;'))),

    # ParseData.get_remain_len
    parse('all_slots', 'get_remain_len', request(15), response(bytes([10, 20, 30, 40]))),
    parse('slots_a_c', 'get_remain_len', request(0b0101), response(bytes([10, 20, 30, 40]))),
    parse('no_slots', 'get_remain_len', request(0), response(bytes([10, 20, 30, 40]))),
    parse('one_data_byte', 'get_remain_len', request(15), response(bytes([10]))),
    parse('one_data_byte_slots_a_b', 'get_remain_len', request(3), response(bytes([10]))),
    parse('msg_none', 'get_remain_len', request(15), None),
    parse('msg_none_no_slots', 'get_remain_len', request(0), None),
    parse('short_request', 'get_remain_len', request()[:4], response(bytes([10, 20, 30, 40]))),

    # ParseData.get_measuring_wheel
    parse('one', 'get_measuring_wheel', request(1), response(bytes.fromhex('3f800000'))),
    parse('nan', 'get_measuring_wheel', request(1), response(bytes.fromhex('7fc00000'))),
    parse('other_sub_command', 'get_measuring_wheel', request(0), None),
    parse('true_sub_command', 'get_measuring_wheel', [1, 3, 0, 2, True], response(bytes.fromhex('40000000'))),
    parse('msg_none', 'get_measuring_wheel', request(1), None),
    parse('three_data_bytes', 'get_measuring_wheel', request(1), response(bytes.fromhex('3f8000'))),
    parse('short_msg', 'get_measuring_wheel', request(1), response(b'')),
    parse('str_request', 'get_measuring_wheel', 'abcde', None),
    parse('none_request', 'get_measuring_wheel', None, None),

    # DryRunInfo
    dict(DRY, name='DryRunInfo.__init__/ignored_arguments',
         call=('__init__', ('2',), {'is_running': True, 'running_mode': [1, 1], 'keep_temp': 50})),
    dict(DRY, name='DryRunInfo.__init__/bin_list_empty', call=('__init__', ('2',), {'keep_dry_bin_list': []})),
    dict(DRY, name='DryRunInfo.__init__/bin_list_zero', call=('__init__', ('2',), {'keep_dry_bin_list': 0})),
    dict(DRY, name='DryRunInfo.__init__/bin_list_given', call=('__init__', ('2',), {'keep_dry_bin_list': [1, 2]})),
    dict(DRY, name='DryRunInfo.__init__/no_num', call=('__init__', ())),
    dict(DRY, name='DryRunInfo.__init__/too_many', call=('__init__', tuple(range(12)))),
    dict(DRY, name='DryRunInfo.__init__/unknown_keyword', call=('__init__', ('2',), {'colour': 1})),
    dict(DRY, name='DryRunInfo.to_dict/fresh', call=('to_dict', ())),
    dict(DRY, name='DryRunInfo.__repr__/fresh', call=('__repr__', ())),
    dict(DRY, name='DryRunInfo.__repr__/set', state={'keep_dry_bin_list': [1, 2], 'is_running': True, 'keep_temp': 45.5},
         call=('__repr__', ())),

    # BoxAction.get_slot_mask, convert_scv, convert_tcv, material_volume_to_length
    *[dict(BOX, name=f'BoxAction.get_slot_mask/{n}', call=('box_action.get_slot_mask', (v,))) for n, v in
      (('a_and_unknown', ['A', 'x']), ('str_ab', 'AB'), ('str_abcd', 'ABCD'), ('empty', []),
       ('duplicates', ['A', 'A']), ('lowercase', ['a']), ('other_types', [1, None, 'E']),
       ('unhashable', [['A']]), ('none', None))],
    *[colour(n, m, v) for m in ('convert_scv', 'convert_tcv') for n, v in COLOURS],
    *[dict(BOX, name=f'BoxAction.material_volume_to_length/{n}', call=('box_action.material_volume_to_length', (v,)))
      for n, v in (('24', 24), ('1', 1), ('float', 2.4), ('true', True), ('str', '1'), ('none', None),
                   ('huge', 10 ** 400))],

    # ParseData.get_box_status
    dict(PARSE, name='ParseData.get_box_status/typical', call=('get_box_status', (status(),))),
    *[dict(PARSE, name=f'ParseData.get_box_status/temperature_{v}', call=('get_box_status', (status(d0=v),)))
      for v in (0, 127, 128, 255)],
    *[dict(PARSE, name=f'ParseData.get_box_status/humidity_{v}', call=('get_box_status', (status(d1=v),)))
      for v in (100, 101, 255)],
    *[dict(PARSE, name=f'ParseData.get_box_status/ac_{v:#04x}', call=('get_box_status', (status(d6=v),)))
      for v in (0x00, 0x01, 0x02, 0x04, 0x08, 0x0c, 0xff)],
    *[dict(PARSE, name=f'ParseData.get_box_status/temp_left_{v}', call=('get_box_status', (status(d7=v),)))
      for v in (0, 127, 128, 129, 255)],
    *[dict(PARSE, name=f'ParseData.get_box_status/humidity_left_{v}', call=('get_box_status', (status(d8=v),)))
      for v in (0, 254, 255)],
    *[dict(PARSE, name=f'ParseData.get_box_status/temp_right_{v}', call=('get_box_status', (status(d10=v),)))
      for v in (127, 128, 255)],
    *[dict(PARSE, name=f'ParseData.get_box_status/humidity_right_{v}', call=('get_box_status', (status(d11=v),)))
      for v in (254, 255)],
    *[dict(PARSE, name=f'ParseData.get_box_status/short_{n}', call=('get_box_status', (status(d1=101)[:n],)))
      for n in range(5, 18)],
    dict(PARSE, name='ParseData.get_box_status/none', call=('get_box_status', (None,))),
    dict(PARSE, name='ParseData.get_box_status/str', call=('get_box_status', ('f7' * 18,))),
    dict(PARSE, name='ParseData.get_box_status/list', call=('get_box_status', (list(status()),))),
    dict(PARSE, name='ParseData.get_box_status/bytearray', call=('get_box_status', (bytearray(status()),))),
    dict(PARSE, name='ParseData.get_box_status/result_type',
         state={'probe': lambda: (lambda r: (type(r).__module__, type(r).__qualname__, r._fields))(
             target().get_box_status(status()))},
         call=('probe', ())),
]
