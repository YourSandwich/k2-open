# Drive scenarios for box_wrapper, group 3: transport.
# Run against stock: tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_g3.py
import struct, sys
exec(open('/repo/tests/klipper/box_wrapper_common.py').read())

BOX['files'] = FILE_STATE
SEND = dict(BOX, state={'box_action._serial': stub('serial')},
            script={'serial.cmd_send_data_with_response': b'\xf7\x01\x04\x00\x10\x55\x99'})
STANDBY = {'box_action.print_stats': stub('print_stats', state='standby')}


def ask(cmd, *data, addr=1):
    """A request as BoxAction.send_data hands it down: addr len state cmd data.. (no head, no crc)."""
    return bytes([addr, len(data) + 2, 0x00, cmd, *data])


def reply(cmd, data=b'', addr=1, state=0, crc=0xcc):
    """A checked response frame F7 addr len state cmd data.. crc, len = len(data) + 3."""
    return bytes([0xf7, addr, len(data) + 3, state, cmd, *data, crc])


def dry_info(**first):
    """BoxAction.dry_running_info as after init, with attributes of box 1's entry replaced."""
    infos = [sys.modules['extras.box_wrapper'].DryRunInfo(str(n)) for n in range(1, 5)]
    vars(infos[0]).update(first)
    return infos


def dry_state():
    return [(d.running_mode, d.error_happened, d.is_running) for d in target().box_action.dry_running_info]


def proc(name, data_send, msg, state=None, script=None):
    return dict(BOX, name=f'BoxAction.process_msg/{name}', state={**STANDBY, **(state or {})}, script=script or {},
                call=('box_action.process_msg', (data_send, msg)))


def proc_dry(name, data_send, msg, state):
    """process_msg, returning the dry_running_info fields its reprs do not show."""
    return dict(BOX, name=f'BoxAction.process_msg/{name}', call=('probe', ()), state={**STANDBY, **state, 'probe': (
        lambda: (target().box_action.process_msg(data_send, msg), dry_state())[1])})


VALUE = '0123456789A' + '101001' + '0FF0000' + 'END'  # [11:17] material type, [17:24] colour


def rfid(name, values, check=True, mask=0x01, state=None):
    return proc(f'GET_RFID_{name}', ask(0x02, mask), reply(0x02, b'A:x;'), script={'get_rfid': values, 'rfid_check': check},
                state={'box_action.parse.get_rfid': stub('get_rfid'), 'box_action.rfid_check': stub('rfid_check'),
                       **(state or {})})


def saved_unknown(colour='0FF0000'):
    return {'box_action.box_state.tn_save_data': tn_save_data(T1__vender__0='unknown', T1__color_value__0=colour,
                                                              T1__material_type__0='101001')}


STATUS = [25, 40, 0, 1, 0, 0, 0x01, 30, 50, 0, 31, 51, 0]  # get_box_status bytes; [9] fault_left, [12] fault_right


def pro(name, info=None, **changes):
    body = list(STATUS)
    for k, v in changes.items():
        body[int(k[1:])] = v
    return proc_dry(f'GET_BOX_STATE_pro_{name}', ask(0x0a), reply(0x0a, body),
                    {'box_action.box_state.Tn_data': tn_data(T1__type='CFS-Pro'),
                     'box_action.dry_running_info': dry_info(**(info or {}))})


DRY_CALLS = {f'box_action.{m}': stub(m) for m in ('communication_get_box_state', 'communication_set_dry_mode',
                                                   'communication_get_filament_sensor_state')}


def dry(name, num=1, dry_mode=0, temp=50, time=0, addr=1, tn=None, inner=None, info=None):
    """A GET_DRY_MODE reply for bin num with time big-endian; Tn_data, Tn_inner_data and box 1's DryRunInfo seeded."""
    return proc_dry(f'GET_DRY_MODE_{name}', ask(0x19, 1, addr=addr),
                    reply(0x19, [num, dry_mode, temp, 33, time >> 8, time & 0xff], addr=addr),
                    {**DRY_CALLS, 'box_action.box_state.Tn_data': tn_data(**(tn or {})),
                     'box_action.box_state.Tn_inner_data': tn_inner_data(**(inner or {})),
                     'box_action.dry_running_info': dry_info(**(info or {}))})


def timeout(name, addr=1, state=None, script=None):
    return dict(BOX, name=f'BoxAction.timeout_process/{name}', state={**STANDBY, **(state or {})},
                script=script or {}, call=('box_action.timeout_process', (addr,)))


CONNECTED = {'box_action.box_state.Tn_data': tn_data(T1__state='connect')}
PRINTING_LIMITS = {'box_action.print_stats': stub('print_stats', state='printing'), 'box_action.box_save.move_z': 2.0,
                   'box_action.box_save.max_velocity': 300.0, 'box_action.box_save.max_accel': 5000,
                   'box_action.box_save.speed_factor': 6000.0}


def ret_parse(name, data_send, msg, state=None):
    return dict(BOX, name=f'BoxAction.ret_parse_process/{name}', state={**STANDBY, **(state or {})},
                call=('box_action.ret_parse_process', (data_send, msg)))



CODE = sys.modules['extras.box_wrapper'].state  # reply state name -> byte


def answer(cmd, name, data=b''):
    """A reply to cmd (bytes) from box 1 with the named state byte."""
    return reply(cmd[0], data, state=CODE[name])


def send(name, cmd, *replies, data=b'\x01', timeout=3, report_err=True, state=None, script=None, addr=b'\x01'):
    """send_data to box addr; the serial layer answers replies in turn (a frame, or None for a timeout)."""
    return dict(BOX, name=f'BoxAction.send_data/{name}', state={**STANDBY, 'box_action._serial': stub('serial'),
                                                                **(state or {})},
                script={'serial.cmd_send_data_with_response': seq(*replies), **(script or {})},
                call=('box_action.send_data', (addr, cmd, timeout), {'data': data, 'report_err': report_err}))


EXTRUDE, BOX_STATE, BOX_MODE, TEST = b'\x10', b'\x0a', b'\x0c', b'U'
LAST_T1A = {'box_action.box_save.last_cmd': 'T1A'}
PRINTING = {'box_action.print_stats': stub('print_stats', state='printing')}
SENSOR = {'box_action.get_filament_sensor_detect': stub('get_filament_sensor_detect')}



def act(method, *args, name, state=None, script=None, files=None):
    return dict(BOX, name=f'BoxAction.{method}/{name}', state={**STANDBY, **(state or {})}, script=script or {},
                files={**FILE_STATE, **(files or {})}, call=(f'box_action.{method}', args))


def lookup_missing(missing):
    """printer.lookup_object that fails for one name as stock klippy.py:90-95 does (key122)."""
    def lookup(name, *default):
        if name == missing:
            raise Exception(f'Unknown config object {name!r}')
        return stub(name)
    return lookup


def upd(name, data, preloading=True, stats='standby', saved=None, used=None, addr=1):
    """update_state_process with slot bytes data, preloading_en, the print state (None: no print_stats) and save data."""
    state = {'box_action.box_save.preloading_en': preloading,
             'box_action.print_stats': stats and stub('print_stats', state=stats),
             'box_action.check_printing_used_material': stub('check_printing_used_material')}
    if saved:
        state['box_action.box_state.tn_save_data'] = tn_save_data(**saved)
    return dict(BOX, name=f'BoxAction.update_state_process/{name}', state=state,
                script={'check_printing_used_material': used}, call=('box_action.update_state_process', (addr, bytes(data))))


SAVED_A = {'T1__vender__0': 'V', 'T1__remain_len__0': '50', 'T1__color_value__0': '0FF0000',
           'T1__material_type__0': '101001'}
SAVED_UNKNOWN_A = {**SAVED_A, 'T1__vender__0': 'unknown'}
GENERIC_DB = shipped_material_database()
RFID40 = '0123456789A' + '101001' + '0FF0000' + 'x' * 16  # [12:17] '01001', the generic database's Hyper PLA


HEART_CALLS = {f'box_action.{m}': stub(m) for m in ('communication_get_box_state', 'communication_get_dry_mode',
                                                     'communication_get_remain_len', 'communication_auto_dry')}
HEART_CALLS.update({m: stub(m) for m in ('get_connect_state', 'box_connect_state_check', 'test_error')})


def heart(name, passes, tn=None, poweron=1, state=None, script=None):
    """heart_process for passes polling passes (printer.is_shutdown False that often, then True)."""
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.heart_process/{name}', call=('heart_process', (0.0,)),
                state={**STANDBY, **HEART_CALLS, 'box_action.box_save.preloading_poweron': poweron,
                       'box_action.box_state.Tn_data': tn_data(**(tn or {})), **(state or {})},
                script={'printer.is_shutdown': seq(*[False] * passes, True), 'reactor.monotonic': 100.0,
                        'gcode.get_mutex().test': False, **(script or {})})


ALL_CONNECTED = {f'T{b}__state': 'connect' for b in range(1, 5)}



def comm(method, *args, name, state=None, script=None, **kwargs):
    """A communication_* command with send_data recorded (it returns True)."""
    return dict(BOX, name=f'BoxAction.communication_{method}/{name}', call=(f'box_action.communication_{method}', args, kwargs),
                state={**STANDBY, 'box_action.send_data': stub('send_data'), **(state or {})},
                script={'send_data': True, **(script or {})})


def comm_wire(method, *args, name, replies, state=None, script=None, **kwargs):
    """A communication_* command through the real send_data, the serial layer answering replies in turn."""
    return dict(BOX, name=f'BoxAction.communication_{method}/{name}', call=(f'box_action.communication_{method}', args, kwargs),
                state={**STANDBY, 'box_action._serial': stub('serial'), **(state or {})},
                script={'serial.cmd_send_data_with_response': seq(*replies), **(script or {})})


VERSION_1 = {'box_action.boxcfg.version': 1}
DRY_RECORDERS = {f'box_action.{m}': stub(m) for m in ('communication_get_dry_mode', 'communication_get_filament_sensor_state',
                                                       'communication_set_dry_mode')}


def auto_dry(name, addr=1, tn=None, inner=None, info=None, others_running=False, state=None):
    """communication_auto_dry with its three transport calls recorded; check_minutes 0 unless state says."""
    infos = dry_info(**(info or {}))
    infos[1].is_running = others_running
    return dict(BOX, name=f'BoxAction.communication_auto_dry/{name}', call=('box_action.communication_auto_dry', (addr,)),
                state={**STANDBY, **DRY_RECORDERS, 'box_action.box_state.Tn_data': tn_data(**(tn or {})),
                       'box_action.box_state.Tn_inner_data': tn_inner_data(**(inner or {})),
                       'box_action.dry_running_info': infos, **(state or {})})


DRY_LEFT = {'T1__ac': 1, 'T1__material_bin_status__0__dry_and_humidity': 50}


SCENARIOS = [
    dict(BOX, name='BoxState.__init__/g3_state_builders', call=('probe', ()), state={'probe': lambda: (
        [repr(getattr(target().box_action.box_state, a)) == repr(f())
         for a, f in (('Tn_data', tn_data), ('tn_save_data', tn_save_data), ('Tn_inner_data', tn_inner_data))],
        [vars(d) for d in target().box_action.dry_running_info] == [vars(d) for d in dry_info()])}),

    dict(SEND, name='BoxAction.motor_send_data/no_data',
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5))),
    dict(SEND, name='BoxAction.motor_send_data/with_data',
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5, b'\x05', b'\xaa\xbb', False))),
    dict(SEND, name='BoxAction.motor_send_data/keywords',
         call=('box_action.motor_send_data', (b'\x02', b'\x11'), {'timeout': 2.5, 'data': b'\x01', 'retries_en': 0})),
    dict(SEND, name='BoxAction.motor_send_data/two_byte_cmd',
         call=('box_action.motor_send_data', (b'\x01', b'\x10\x20', 5))),
    dict(SEND, name='BoxAction.motor_send_data/reply_none', script={'serial.cmd_send_data_with_response': None},
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5))),
    dict(SEND, name='BoxAction.motor_send_data/reply_empty', script={'serial.cmd_send_data_with_response': b''},
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5))),
    dict(SEND, name='BoxAction.motor_send_data/int_addr',
         call=('box_action.motor_send_data', (1, b'\x10', 5))),
    dict(SEND, name='BoxAction.motor_send_data/length_256',
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5, b'\x00', bytes(253)))),
    dict(SEND, name='BoxAction.motor_send_data/length_255',
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5, b'\x00', bytes(252)))),
    dict(BOX, name='BoxAction.motor_send_data/serial_unset',
         call=('box_action.motor_send_data', (b'\x01', b'\x10', 5))),

    # process_msg: the command byte
    proc('cmd_unknown', ask(0x30), reply(0x30)),
    proc('cmd_without_arm', ask(0x01), reply(0x01)),
    proc('cmd_extrude_without_arm', ask(0x10), reply(0x10, b'\x00')),
    proc('msg_short', ask(0x02), bytes([0xf7, 1, 3, 0])),
    proc('msg_str', ask(0x02), 'abcdef'),

    # GET_RFID, parser and rfid_check stubbed: the value branches
    rfid('valid', {'A': VALUE}),
    rfid('valid_no_slot_mask', {'A': VALUE}, mask=0x00),
    rfid('valid_two_slot_mask', {'A': VALUE, 'B': VALUE}, mask=0x03),
    rfid('check_zero', {'A': VALUE}, check=0),
    rfid('check_none', {'A': VALUE}, check=None),
    rfid('short_value', {'A': 'short'}),
    rfid('none', {'A': 'none'}),
    rfid('unknown_current_unset_saved_colour', {'A': 'unknown'}, state=saved_unknown()),
    rfid('unknown_current_set', {'A': 'unknown'}, state={**saved_unknown(),
         'box_action.box_state.Tn_data': tn_data(T1__color_value__0='1234567')}),
    rfid('unknown_saved_minus1', {'A': 'unknown'}),
    rfid('invalid_saved_default', {'A': VALUE}, check=False),
    rfid('invalid_saved_unknown', {'A': VALUE}, check=False, state=saved_unknown()),
    rfid('invalid_saved_unknown_no_colour', {'A': VALUE}, check=False, state=saved_unknown('-1')),
    rfid('invalid_no_print_stats', {'A': VALUE}, check=False, state={'box_action.print_stats': None}),
    rfid('slot_e', {'E': VALUE}),
    rfid('empty', {}),
    rfid('parser_none', None),
    proc('GET_RFID_real_parser', ask(0x02, 0x01), reply(0x02, b'A:' + VALUE.encode() + b';'),
         state={'box_action.rfid_check': stub('rfid_check')}, script={'rfid_check': True}),

    # GET_REMAIN_LEN, MEASURING_WHEEL, GET_FILAMENT_SENSOR_STATE (0x08), GET_VERSION_SN
    proc('GET_REMAIN_LEN_four', ask(0x03, 0x0f), reply(0x03, [10, 255, 0, 200])),
    proc('GET_REMAIN_LEN_no_mask', ask(0x03, 0x00), reply(0x03, [10, 20, 30, 40])),
    proc('MEASURING_WHEEL_read', ask(0x0e, 0x01), reply(0x0e, struct.pack('>f', 10.75))),
    proc('MEASURING_WHEEL_other_sub', ask(0x0e, 0x00), reply(0x0e, struct.pack('>f', 10.75))),
    proc('GET_FILAMENT_SENSOR_STATE_material', ask(0x08, 0x00), reply(0x08, b'\x03')),
    proc('GET_FILAMENT_SENSOR_STATE_connections', ask(0x08, 0x01), reply(0x08, b'\x05')),
    proc('GET_FILAMENT_SENSOR_STATE_pos_2', ask(0x08, 0x02), reply(0x08, b'\x05')),
    proc('GET_VERSION_SN_ascii', ask(0x14), reply(0x14, b'105SN1234')),
    proc('GET_VERSION_SN_raw', ask(0x14), reply(0x14, bytes([1, 2, 5]) + b'AB')),
    proc('GET_VERSION_SN_short', ask(0x14), reply(0x14, b'1')),

    # GET_BOX_STATE, not CFS-Pro: data temp, humidity, -, mode, -, slot rfid scrap
    proc('GET_BOX_STATE_plain', ask(0x0a), reply(0x0a, [25, 40, 0, 1, 0, 3])),
    proc('GET_BOX_STATE_negative', ask(0x0a), reply(0x0a, [0xf0, 0xff, 0, 1, 0, 3])),
    proc('GET_BOX_STATE_humidity_101', ask(0x0a), reply(0x0a, [25, 101, 0, 1, 0, 3])),
    proc('GET_BOX_STATE_humidity_100', ask(0x0a), reply(0x0a, [25, 100, 0, 1, 0, 3])),
    proc('GET_BOX_STATE_no_scrap_byte', ask(0x0a), reply(0x0a, [25, 40, 0, 1])),
    proc('GET_BOX_STATE_no_mode_byte', ask(0x0a), reply(0x0a, [25, 40])),
    # GET_BOX_STATE, CFS-Pro: faults by side and running mode
    pro('no_fault'),
    pro('fault_left_active', info={'running_mode': [1, 0]}, d9=0x09),
    pro('fault_right_auto', info={'running_mode': [0, 2]}, d12=0x30),
    pro('fault_all_bits_both', info={'running_mode': [1, 1]}, d9=0x3f, d12=0x3f),
    pro('fault_mode_off', d9=0x01),
    pro('fault_bit_6_only', info={'running_mode': [1, 0]}, d9=0x40),

    # GET_BUFFER_STATE, GET_BOX_MODE, GET_HARDWARE_STATUS
    *[proc(f'GET_BUFFER_STATE_{v}', ask(0x05), reply(0x05, [v])) for v in (0, 1, 2, 3)],
    proc('GET_BOX_MODE_plain', ask(0x0c), reply(0x0c, b'\x02')),
    proc('GET_HARDWARE_STATUS_ok', ask(0x15), reply(0x15, bytes(6))),
    proc('GET_HARDWARE_STATUS_all', ask(0x15), reply(0x15, bytes([1] * 6))),
    proc('GET_HARDWARE_STATUS_bit_2', ask(0x15), reply(0x15, [4, 0, 0, 0, 0, 0])),
    proc('GET_HARDWARE_STATUS_buffer', ask(0x15), reply(0x15, [0, 0, 0, 2, 0, 0])),

    # GET_DRY_MODE: data num, dry_mode, temp, humidity, time high, time low
    dry('no_total_time', time=30),
    dry('progress', time=30, tn={'T1__material_bin_status__0__total_time': 100}),
    dry('done_error_flag', tn={'T1__material_bin_status__0__total_time': 100}, info={'error_happened': [1, 0], 'is_running': True}),
    dry('done_ac_unplugged', tn={'T1__material_bin_status__0__total_time': 100}),
    dry('done_reason_1', tn={'T1__material_bin_status__0__total_time': 100, 'T1__material_bin_status__0__reason': 1}),
    dry('done_ac_mode_0', tn={'T1__material_bin_status__0__total_time': 100, 'T1__ac': 1}),
    dry('done_ac_mode_1_material', inner={'T1__filament_sensor__material': 3},
        tn={'T1__material_bin_status__0__total_time': 100, 'T1__ac': 1, 'T1__material_bin_status__0__mode': 1}),
    dry('done_ac_mode_1_empty', tn={'T1__material_bin_status__0__total_time': 100, 'T1__ac': 1,
                                    'T1__material_bin_status__0__mode': 1}),
    dry('done_bin_2_material', num=2, inner={'T1__filament_sensor__material': 12},
        tn={'T1__material_bin_status__1__total_time': 100, 'T1__ac': 1, 'T1__material_bin_status__1__mode': 1}),
    dry('still_drying_mode', dry_mode=1, tn={'T1__material_bin_status__0__total_time': 100}),
    dry('bin_0', num=0, time=30, tn={'T1__material_bin_status__1__total_time': 100}),
    dry('bin_3', num=3, time=30),
    dry('addr_5', addr=5, time=30),

    # timeout_process
    timeout('connected', state=CONNECTED),
    timeout('connected_disabled', state={'box_action.box_state.Tn_data': tn_data(T1__state='connect', enable=0)}),
    timeout('connected_printing_saved', state={**CONNECTED, **PRINTING_LIMITS}, script=PAUSE),
    timeout('connected_no_print_stats', state={**CONNECTED, 'box_action.print_stats': None}),
    timeout('not_connected'),
    timeout('addr_5', addr=5),

    # ret_parse_process
    ret_parse('ok', ask(0x0c), reply(0x0c, b'\x02')),
    ret_parse('crc_err', ask(0x0c), reply(0x0c, b'\x02', state=2)),
    ret_parse('state_not_named', ask(0x0c), reply(0x0c, b'\x02', state=6)),
    ret_parse('empty', ask(0x0c), b''),
    ret_parse('short', ask(0x0c), bytes([0xf7, 1, 3])),
    ret_parse('str', ask(0x0c), 'abcdef'),

    # send_data: the request, timeouts, COMMUNICATION_TEST
    send('ok', BOX_MODE, answer(BOX_MODE, 'OK', b'\x01')),
    send('ok_no_data', BOX_MODE, answer(BOX_MODE, 'OK', b'\x01'), data=b''),
    send('ok_extrude', EXTRUDE, answer(EXTRUDE, 'OK')),
    send('timeout_box_state', BOX_STATE, None),
    send('timeout_other', BOX_MODE, None),
    send('timeout_connected', BOX_MODE, None, state=CONNECTED),
    send('extrude_state_not_named', EXTRUDE, reply(0x10, state=7)),
    send('test_reply', TEST, answer(TEST, 'OK', b'\x07')),
    send('test_timeout', TEST, None),
    send('test_empty_reply', TEST, b''),
    send('test_short_reply', TEST, answer(TEST, 'OK')[:5]),
    send('test_error_state', TEST, answer(TEST, 'PARAMS_ERR', b'\x07')),
    send('serial_unset', BOX_MODE, state={'box_action._serial': None}),
    send('data_str', BOX_MODE, data='A'),
    send('timeout_none', BOX_MODE, timeout=None),
    # resends
    send('crc_then_ok', EXTRUDE, answer(EXTRUDE, 'CRC_ERR'), answer(EXTRUDE, 'LENGTH_ERR'), answer(EXTRUDE, 'OK')),
    send('crc_exhausted', EXTRUDE, *[answer(EXTRUDE, 'CRC_ERR')] * 8),
    send('crc_exhausted_timeout_3600', EXTRUDE, *[answer(EXTRUDE, 'CRC_ERR')] * 4, timeout=3600),
    # error states
    send('params_err', BOX_MODE, answer(BOX_MODE, 'PARAMS_ERR')),
    send('params_err_heartbeat_printing', BOX_STATE, answer(BOX_STATE, 'PARAMS_ERR'),
         state={**PRINTING, 'box_action.box_save.move_z': 2.0}, script=PAUSE),
    send('state_err_extrude', EXTRUDE, answer(EXTRUDE, 'STATE_ERR')),
    send('state_err_extrude_no_report', EXTRUDE, answer(EXTRUDE, 'STATE_ERR'), report_err=False),
    send('state_err_box_state', BOX_STATE, answer(BOX_STATE, 'STATE_ERR')),
    send('extrude_err1', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR1')),
    send('extrude_err1_no_report', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR1'), report_err=False),
    send('extrude_err1_box_state', BOX_STATE, answer(BOX_STATE, 'EXTRUDE_ERR1')),
    send('extrude_err1_no_data', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR1'), data=b''),
    send('extrude_err1_slot_3', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR1'), data=b'\x03'),
    send('extrude_err1_slot_15', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR1'), data=b'\x0f'),
    send('extrude_err5', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR5'), data=b'\x02'),
    send('extrude_err5_no_report', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR5'), report_err=False),
    *[send(f'extrude_err{n}', EXTRUDE, answer(EXTRUDE, f'EXTRUDE_ERR{n}')) for n in (6, 8, 9, 10)],
    send('extrude_err7', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR7')),
    send('extrude_err7_no_report', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR7'), report_err=False),
    send('extrude_err4', EXTRUDE, answer(EXTRUDE, 'EXTRUDE_ERR4'), data=b'\x08'),
    send('extrude_err4_box_state', BOX_STATE, answer(BOX_STATE, 'EXTRUDE_ERR4')),
    send('retrude_err1', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR1')),
    send('retrude_err1_no_report', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR1'), report_err=False),
    send('retrude_err2_sensor', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR2'), state=SENSOR,
         script={'get_filament_sensor_detect': True}),
    send('retrude_err6_no_sensor_slot_3', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR6'), data=b'\x03', state=SENSOR,
         script={'get_filament_sensor_detect': False}),
    send('retrude_err7_no_report', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR7'), report_err=False, state=SENSOR),
    send('retrude_err2_no_report', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR2'), report_err=False, state=SENSOR),
    send('retrude_err3', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR3')),
    send('retrude_err4_last_cmd', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR4'), state=LAST_T1A),
    send('retrude_err5_no_last_cmd', EXTRUDE, answer(EXTRUDE, 'RETRUDE_ERR5')),
    send('motor_load_err', EXTRUDE, answer(EXTRUDE, 'MOTOR_LOAD_ERR')),
    send('motor_load_err_no_report', EXTRUDE, answer(EXTRUDE, 'MOTOR_LOAD_ERR'), report_err=False),
    send('state_not_named', EXTRUDE, reply(0x10, state=6)),
    # FILAMENT_ERR
    send('filament_err_tn_action', EXTRUDE, answer(EXTRUDE, 'FILAMENT_ERR'), state={'box_action.Tn_action_flag': True}),
    send('filament_err_no_last_cmd_useup_0', EXTRUDE, answer(EXTRUDE, 'FILAMENT_ERR'),
         state={'box_action.box_state.Tn_data': tn_data(filament_useup=0)}),
    send('filament_err_printing_refill', EXTRUDE, answer(EXTRUDE, 'FILAMENT_ERR'), state={**LAST_T1A, **PRINTING}),
    send('filament_err_printing_refill_again', EXTRUDE, answer(EXTRUDE, 'FILAMENT_ERR'),
         state={**LAST_T1A, **PRINTING, 'box_action.is_use_ending_material': True,
                'box_action.box_save.box_filament_err': True}),
    send('filament_err_standby', EXTRUDE, answer(EXTRUDE, 'FILAMENT_ERR'), state=LAST_T1A),
    send('filament_err_printing_no_refill', EXTRUDE, answer(EXTRUDE, 'FILAMENT_ERR'),
         state={**LAST_T1A, **PRINTING, 'box_action.box_state.Tn_data': tn_data(auto_refill=0)}, script=PAUSE),
    send('filament_err_heartbeat', BOX_STATE, answer(BOX_STATE, 'FILAMENT_ERR'), state=LAST_T1A),
    # UPDATE_STATE, SPEED_ERR, ENWIND_ERR
    send('update_state', BOX_STATE, answer(BOX_STATE, 'UPDATE_STATE', b'\x00\x00\x00\x00')),
    send('speed_err', EXTRUDE, answer(EXTRUDE, 'SPEED_ERR'), state=LAST_T1A),
    send('speed_err_no_last_cmd', EXTRUDE, answer(EXTRUDE, 'SPEED_ERR')),
    send('speed_err_filament_err_recorded', EXTRUDE, answer(EXTRUDE, 'SPEED_ERR'),
         state={**LAST_T1A, 'box_action.box_save.error': 'filament_err'}),
    send('enwind_err', EXTRUDE, answer(EXTRUDE, 'ENWIND_ERR'),
         state={**LAST_T1A, 'box_action.box_state.Tn_data': tn_data(filament_useup=0)}),
    send('enwind_err_resume', EXTRUDE, answer(EXTRUDE, 'ENWIND_ERR'),
         state={**LAST_T1A, 'box_action.box_state.resume_flag': True}),

    # enable/disable_heart_process, _handle_shutdown, _handle_ready
    act('enable_heart_process', 'T2A', name='T2A', state={'box_action.heart_process_enable': [False] * 4}),
    act('disable_heart_process', 'T2A', name='T2A'),
    act('disable_heart_process', 'T0', name='T0'),
    act('disable_heart_process', 'T15', name='T15'),
    act('disable_heart_process', 'T5A', name='T5A'),
    act('disable_heart_process', 'TXA', name='TXA'),
    act('_handle_shutdown', name='plain', state={'box_action.is_shutdown': False}),
    act('_handle_ready', name='plain'),

    # find_objs
    dict(BOX, name='BoxAction.find_objs/plain', call=('box_action.find_objs', ())),
    dict(BOX, name='BoxAction.find_objs/filament_sensor', config={'bus': 'serial485', 'filament_sensor': 'fs'},
         call=('box_action.find_objs', ())),
    dict(BOX, name='BoxAction.find_objs/bus_other', config={'bus': 'other485'}, call=('box_action.find_objs', ())),
    dict(BOX, name='BoxAction.find_objs/rack_missing', call=('box_action.find_objs', ()),
         script={'printer.lookup_object': lookup_missing('filament_rack')}),
    dict(BOX, name='BoxAction.find_objs/serial_missing', call=('box_action.find_objs', ()),
         script={'printer.lookup_object': lookup_missing('serial_485 serial485')}),

    # the two callbacks process_msg and update_state_process queue
    act('update_tn_save_data', 0.0, name='plain', state={'box_action.box_state.tn_save_data': tn_save_data(T1__vender__0='V')}),
    act('update_same_material_list', 0.0, name='plain'),

    # generate_auto_get_rfid_func and the closures __init__ binds
    dict(BOX, name='BoxAction.generate_auto_get_rfid_func/call', call=('probe', ()), state={
        'box_action.communication_get_rfid': stub('communication_get_rfid'),
        'box_action.communication_get_remain_len': stub('communication_get_remain_len'),
        'probe': lambda: target().box_action.generate_auto_get_rfid_func(2, 5)(7.0)}),
    dict(BOX, name='BoxAction.generate_auto_get_rfid_func/bound_addr4_num8', call=('probe', ()), state={
        'box_action.communication_get_rfid': stub('communication_get_rfid'),
        'box_action.communication_get_remain_len': stub('communication_get_remain_len'),
        'probe': lambda: target().box_action.auto_get_rfid_addr4_num8(7.0)}),

    # update_state_process: slot A's byte, the rest 0 (unchanged)
    upd('pre_insert_printing_saved_default', [1, 0, 0, 0], stats='printing'),
    upd('pre_insert_paused_saved_unknown', [1, 0, 0, 0], stats='paused', saved=SAVED_UNKNOWN_A),
    upd('pre_insert_printing_saved_unknown_no_colour', [1, 0, 0, 0], stats='printing',
        saved={**SAVED_UNKNOWN_A, 'T1__color_value__0': '-1'}),
    upd('pre_insert_printing_saved_used', [1, 0, 0, 0], stats='printing', saved=SAVED_A, used=True),
    upd('pre_insert_printing_saved_not_used', [1, 0, 0, 0], stats='printing', saved=SAVED_A, used=False),
    upd('pre_insert_standby', [1, 0, 0, 0], saved=SAVED_A),
    upd('pre_extract', [2, 0, 0, 0], saved=SAVED_A),
    upd('pre_completed_printing_saved_default', [3, 0, 0, 0], stats='printing'),
    upd('pre_completed_printing_saved_unknown', [3, 0, 0, 0], stats='printing', saved=SAVED_UNKNOWN_A),
    upd('pre_completed_printing_saved_other', [3, 0, 0, 0], stats='printing', saved=SAVED_A),
    upd('pre_completed_standby', [3, 0, 0, 0]),
    upd('pre_completed_standby_slot_d', [0, 0, 0, 3]),
    upd('pre_completed_standby_addr_5', [3, 0, 0, 0], addr=5),
    upd('pre_unchanged_and_unknown_byte', [0, 7, 0, 0]),
    upd('no_pre_insert_printing_saved_default', [1, 0, 0, 0], preloading=False, stats='printing'),
    upd('no_pre_completed_paused_saved_unknown', [3, 0, 0, 0], preloading=False, stats='paused', saved=SAVED_UNKNOWN_A),
    upd('no_pre_insert_printing_saved_used', [1, 0, 0, 0], preloading=False, stats='printing', saved=SAVED_A, used=True),
    upd('no_pre_insert_printing_saved_not_used', [1, 0, 0, 0], preloading=False, stats='printing', saved=SAVED_A),
    upd('no_pre_insert_standby_saved_unknown', [1, 0, 0, 0], preloading=False, saved=SAVED_UNKNOWN_A),
    upd('no_pre_insert_standby_saved_unknown_no_colour', [1, 0, 0, 0], preloading=False,
        saved={**SAVED_UNKNOWN_A, 'T1__color_value__0': '-1'}),
    upd('no_pre_insert_standby_saved_other', [1, 0, 0, 0], preloading=False, saved=SAVED_A),
    upd('no_pre_extract', [2, 0, 0, 0], preloading=False),
    upd('short_data', [1, 0, 0], stats='printing'),
    upd('no_print_stats', [1, 0, 0, 0], stats=None),

    # check_connect, check_rfid_valid, rfid_check
    act('check_connect', 1, name='connected', state=CONNECTED),
    act('check_connect', 1, name='not_connected'),
    act('check_connect', 5, name='addr_5'),
    act('check_rfid_valid', RFID40, name='match', files={MATERIAL_DATABASE: GENERIC_DB}),
    act('check_rfid_valid', RFID40.replace('01001', '99999'), name='no_match', files={MATERIAL_DATABASE: GENERIC_DB}),
    act('check_rfid_valid', RFID40, name='no_file'),
    act('check_rfid_valid', RFID40, name='corrupt_file', files={MATERIAL_DATABASE: '{'}),
    act('check_rfid_valid', RFID40, name='list_is_dict', files={MATERIAL_DATABASE: '{"result": {"list": {"a": 1}}}'}),
    act('check_rfid_valid', None, name='none'),
    act('rfid_check', 'unknown', name='unknown'),
    act('rfid_check', 'none', name='none'),
    act('rfid_check', 'None', name='None'),
    act('rfid_check', RFID40, name='forty_match', files={MATERIAL_DATABASE: GENERIC_DB}),
    act('rfid_check', RFID40[:39], name='thirty_nine'),
    act('rfid_check', None, name='none_object'),

    # MultiColorMeterialBoxWrapper.heart_process (one box per pass, 1 s apart)
    heart('shutdown_waiting_for_poweron', 0, poweron=None),
    heart('not_connected', 1),
    heart('connected_answer', 1, tn={'T1__state': 'connect'}, script={'communication_get_box_state': True}),
    heart('connected_disabled', 1, tn={'T1__state': 'connect'}, state={'box_action.heart_process_enable': [False] * 4}),
    heart('timeouts', 22, tn={'T1__state': 'connect'}, script={'communication_get_box_state': None}),
    heart('pro_mutex_free', 1, tn={'T1__state': 'connect', 'T1__type': 'CFS-Pro'},
          script={'communication_get_box_state': True}),
    heart('pro_mutex_locked', 1, tn={'T1__state': 'connect', 'T1__type': 'CFS-Pro'},
          script={'communication_get_box_state': True, 'gcode.get_mutex().test': True}),
    heart('pro_printing', 1, tn={'T1__state': 'connect', 'T1__type': 'CFS-Pro'},
          state={'box_action.print_stats': stub('print_stats', state='printing')},
          script={'communication_get_box_state': True}),
    heart('pro_all_ten_passes', 10, tn={**ALL_CONNECTED, **{f'T{b}__type': 'CFS-Pro' for b in range(1, 5)}},
          script={'communication_get_box_state': True, 'communication_get_dry_mode': True}),
    heart('collaborator_raises', 3, tn={'T1__state': 'connect'},
          script={'communication_get_box_state': raises(Exception('bus'))}),

    # communication_*: the send_data call each one makes (send_data recorded)
    comm('create_connect', 1, name='plain'),
    comm('extrude_process', 1, 'A', 'CONNECTION', name='v0'),
    comm('extrude_process', 1, 'D', 'BUFFER', name='v0_no_report', report_err=False),
    comm('extrude_process', 1, 'A', name='v0_default_trigger'),
    comm('extrude_process', 1, 'B', name='v1', state=VERSION_1),
    comm('extrude_process', 1, 'B', name='v1_extrude', stage=3, extrude=5, state=VERSION_1),
    comm('extrude_process', 1, 'B', name='v2', state={'box_action.boxcfg.version': 2}),
    comm('retrude_process', 1, '0', 'MATERIAL', name='slot_0'),
    comm('retrude_process', 1, 'C', 'BUFFER', name='no_report', report_err=False),
    comm('retrude_process', 1, 'E', 'BUFFER', name='slot_e'),
    *[comm('ctrl_connection_motor_action', 1, act, name=act) for act in ('STOP', 'EXTRUDE', 'RETRUDE', 'BAD')],
    comm('get_filament_sensor_state', 1, 'CONNECTIONS', name='connections'),
    comm('set_box_mode', 1, 'IDLE', name='idle'),
    comm('set_box_mode', 1, 'PRINT', 'C', name='print_slot_c'),
    comm('set_box_mode', 1, 'BAD', name='bad_mode'),
    comm('get_buffer_state', 2, name='plain'),
    comm('get_rfid', 1, name='default'),
    comm('get_rfid', 1, 0x13, name='masked'),
    comm('get_rfid', 1, -1, name='negative'),
    comm('get_remain_len', 1, 4, name='slot_c'),
    comm('get_box_state', 3, name='plain'),
    comm('get_box_mode', 1, name='plain'),
    comm('set_pre_loading', 1, 0, name='standby_action_0'),
    comm('set_pre_loading', 1, 1, name='printing_blocked', state=PRINTING),
    comm('set_pre_loading', 1, 1, name='paused_blocked', state={'box_action.print_stats': stub('print_stats', state='paused')}),
    comm('set_pre_loading', 1, 1, name='printing_force_true', force=True, state=PRINTING),
    comm('set_pre_loading', 1, 1, name='printing_force_0', force=0, state=PRINTING),
    comm('set_pre_loading', 1, 1, name='printing_force_none', force=None, state=PRINTING),
    comm('set_pre_loading', 1, 2, 0b0101, name='action_2_sensor', state=SENSOR, script={'get_filament_sensor_detect': True}),
    comm('set_pre_loading', 1, 2, 0b0101, name='action_2_two_slots', state=SENSOR, script={'get_filament_sensor_detect': False}),
    comm('set_pre_loading', 1, 2, 0, name='action_2_no_slot', state=SENSOR, script={'get_filament_sensor_detect': False}),
    comm('set_pre_loading', 1, 1, name='no_print_stats', state={'box_action.print_stats': None}),
    comm('measuring_wheel', 1, 'GET', name='get'),
    comm('measuring_wheel', 1, 'CLEAN', name='clean'),
    comm('tighten_up_enable', 1, 'ENABLE', name='enable'),
    comm('tighten_up_enable', 1, 'DISABLE', name='disable'),
    comm('extrude2_process', 1, 'D', 'BUFFER', name='plain'),
    comm('get_version_sn', 1, name='plain'),
    comm('get_hardware_status', 1, name='plain'),
    comm('set_dry_mode', 1, b'\x02', b'\x01', 50, 34, 300, name='plain'),
    comm('set_dry_mode', 1, 2, 1, 50, 34, 300, name='int_mode'),
    comm('get_dry_mode', 1, b'\x01', name='plain'),
    comm('pause_dry', 1, b'\x02', name='plain'),
    comm('continue_dry', 1, b'\x02', name='plain'),
    comm('get_filament_and_buffer_state', 1, name='plain'),
    # the same through the real send_data: the frame on the wire and the reply path
    comm_wire('extrude_process', 1, 'A', 'BUFFER', name='wire', replies=[answer(EXTRUDE, 'OK')]),
    comm_wire('get_filament_and_buffer_state', 1, name='wire_ok_reply', replies=[reply(0x08, b'\x03')]),
    comm_wire('get_filament_sensor_state', 1, 'MATERIAL', name='wire_ok_reply', replies=[reply(0x08, b'\x03')]),
    comm_wire('test', 3, 1, 0.5, 1, 5, name='echo_mismatch_timeout',
              replies=[answer(TEST, 'OK', b'\x06'), answer(TEST, 'OK', b'\x07'), None], script={'reactor.monotonic': 100.0}),
    comm_wire('test', 0, 1, 0.5, 1, 5, name='count_0', replies=[]),

    # communication_auto_dry (bin 1 = left: A/B, bin 2 = right: C/D)
    auto_dry('waiting', state={'box_action.check_minutes': 3}),
    auto_dry('ac_off'),
    auto_dry('start_left', tn=DRY_LEFT, inner={'T1__filament_sensor__material': 3}),
    auto_dry('start_left_keep_temp', tn=DRY_LEFT, inner={'T1__filament_sensor__material': 3}, info={'keep_temp': 60}),
    *[auto_dry(f'humidity_{h}', tn={**DRY_LEFT, 'T1__material_bin_status__0__dry_and_humidity': h},
               inner={'T1__filament_sensor__material': 3}) for h in (35, 36)],
    auto_dry('fault', tn=DRY_LEFT, inner={'T1__filament_sensor__material': 3},
             state={'box_action.dry_status': stub('status', fault_left=0, fault_right=4)}),
    auto_dry('other_box_running', tn=DRY_LEFT, inner={'T1__filament_sensor__material': 3}, others_running=True),
    auto_dry('auto_disabled', tn=DRY_LEFT, inner={'T1__filament_sensor__material': 3}, info={'dry_auto_left': 0}),
    auto_dry('running_continue', tn={**DRY_LEFT, 'T1__material_bin_status__0__mode': 2},
             inner={'T1__filament_sensor__material': 3}),
    auto_dry('running_reached', tn={**DRY_LEFT, 'T1__material_bin_status__0__mode': 2,
                                    'T1__material_bin_status__0__dry_and_humidity': 32},
             inner={'T1__filament_sensor__material': 3}, info={'running_mode': [2, 0], 'is_running': True}),
    auto_dry('running_ac_off', tn={'T1__material_bin_status__0__mode': 2, 'T1__material_bin_status__0__dry_and_humidity': 50},
             inner={'T1__filament_sensor__material': 3}),
    auto_dry('manual_and_unknown', tn={'T1__material_bin_status__0__mode': 1, 'T1__material_bin_status__1__mode': 7}),
    auto_dry('addr_5', addr=5),
]
