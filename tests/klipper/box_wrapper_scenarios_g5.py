# Drive scenarios for box_wrapper, group 5: the G-code layer (MultiColorMeterialBoxWrapper, BoxError).
# Run against stock: tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_g5.py
# BoxAction methods outside G1/G2 (transport and flows) are recorders here: recording stubs on the real
# box_action, returning a member of their return set as read from their D (notes/
# box_wrapper.decode.g5.md, recorder table; inference until G3/G4).
import functools, json
exec(open('/repo/tests/klipper/box_wrapper_common.py').read())

BOX['files'] = FILE_STATE


def mc(method, case, *args, state=None, script=None, files=None, **kwargs):
    """A MultiColorMeterialBoxWrapper method on the real wrapper."""
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{method}/{case}', call=(method, args, kwargs),
                state=state or {}, script=script or {}, files={**FILE_STATE, **(files or {})})


def recorders(*names):
    """state entries replacing these BoxAction methods by recording stubs named box_action.<name>."""
    return {f'box_action.{name}': stub(f'box_action.{name}') for name in names}


def handle_event(case, message='key838', save=None, state='standby', pause_start=False, script=None):
    """BoxError.handle_event with a real BoxError as self and the wrapper as cls, as the body expects;
    box_save fields from save, print_stats.state and pause_resume.pause_start as given."""
    def probe():
        error = target().error(message)
        return type(error).handle_event(error, target(), 1.0)
    return dict(BOX, name=f'BoxError.handle_event/{case}', call=('probe', ()),
                state={'probe': probe, 'box_action.print_stats': stub('print_stats', state=state),
                       **{f'box_action.box_save.{name}': value for name, value in (save or {}).items()}},
                script={'gcode.printer.lookup_object': stub('pause_resume', pause_start=pause_start),
                        **(script or {})})


class BoxActionRaises:
    """A cls whose box_action read raises RuntimeError, and one raising AttributeError with a box_save
    whose last_err is the message, so handle_event's getattr fallback ends at the repeat test."""
    @property
    def box_action(self):
        raise RuntimeError('box_action unreadable')


class BoxActionMissing:
    box_save = stub('box_save', last_err='key838')

    @property
    def box_action(self):
        raise AttributeError('box_action unreadable')


def handle_event_on(case, owner):
    """BoxError.handle_event with cls an owner object instead of the wrapper."""
    def probe():
        error = target().error('key838')
        return type(error).handle_event(error, owner(), 1.0)
    return dict(BOX, name=f'BoxError.handle_event/{case}', call=('probe', ()), state={'probe': probe})


def restore_last_cmd(name):
    """setup: tn_data.json with last_cmd name, then the real power_loss_restore, as at a power-loss resume."""
    def setup(wrapper):
        with open(TN_DATA, 'w') as f:
            f.write(json.dumps({'base_data': {}, 'last_cmd': name}))
        wrapper.box_action.power_loss_restore()
    return setup


def ending_end_to_end(case, script=None):
    """box_end with the ending material on and the real is_use_ending_material_flush, its own callees
    recorded."""
    scenario = lifecycle('box_end', case, save={'last_cmd': 'T1B'},
                         state={'box_action.is_use_ending_material': True,
                                'box_action.remain_material': stub('remain_material', type='101001', color='0FF0000'),
                                **recorders('extrusion_all_materials', 'update_Tnn_map', 'update_filament_pos')},
                         script={'box_action.extrusion_all_materials': True, **(script or {})})
    del scenario['state']['box_action.is_use_ending_material_flush']
    del scenario['script']['box_action.is_use_ending_material_flush']
    return scenario

def material(id, type, temp, max_temp=300, speed='15'):
    """One material_database.json entry in the shipped format (the G2 readers match base.id == type[1:6])."""
    return {'base': {'id': id, 'meterialType': type, 'maxTemp': max_temp},
            'kvParam': {'nozzle_temperature': temp, 'filament_max_volumetric_speed': speed}}


DB = json.dumps({'result': {'list': [material('01001', 'PLA', '215'), material('01002', 'PLA-CF', '221'),
                                     material('01003', 'PLA', '235'), material('01004', 'PLA', '225'),
                                     material('06002', 'PETG', '250')]}})


def flush_case(method, case, *args, remain=('101001', '0FF0000'), state='standby', slots=None, db=DB, extra=None,
               script=None):
    """A flush-chain method with the rack's remain_material (type, colour; None: unbound, as before
    klippy:ready), box_action.print_stats.state, and slots {'T1B': (color_value, material_type)} written
    into the real Tn_data just before the call."""
    def probe():
        data = target().box_state.Tn_data
        for tnn, values in (slots or {}).items():
            for part, value in zip(('color_value', 'material_type'), values):
                data['T' + tnn[1]][part]['ABCD'.index(tnn[2])] = value
        return getattr(target(), method)(*args)
    fixture = {'probe': probe, 'box_action.print_stats': stub('print_stats', state=state)}
    if remain is not None:
        fixture['box_action.remain_material'] = stub('remain_material', type=remain[0], color=remain[1])
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{method}/{case}', call=('probe', ()),
                state={**fixture, **(extra or {})}, script=script or {},
                files={**FILE_STATE, **({} if db is None else {MATERIAL_DATABASE: db})})


def from_gcode(value):
    """get_flush_length_from_gcode (G5, own scenarios) stubbed on the instance for get_flush_len's printing path."""
    return dict(extra={'get_flush_length_from_gcode': stub('get_flush_length_from_gcode')},
                script={'get_flush_length_from_gcode': value})


SAME = {'T1B': ('000FF00', '101001')}
OTHER = {'T1B': ('000FF00', '106002')}


def with_recorders(case, *names, extra=None, script=None):
    """case (a flush_case dict) with these BoxAction methods replaced by recorders, scripted as given."""
    return {**case, 'state': {**case['state'], **recorders(*names), **(extra or {})},
            'script': {**case['script'], **(script or {})}}


TN_ACTION = ('get_box_mode_and_wait', 'get_filament_sensor_detect', 'quickly_wait_heating', 'z_down',
             'is_use_ending_material_flush', 'cut_material', 'go_to_extrude_pos', 'check_and_extrude',
             'box_retrude_material', 'box_extrude_material', 'extruder_extrude', 'update_filament_pos', 'z_restore')
TN_OK = {'box_action.get_filament_sensor_detect': False, 'box_action.cut_material': True,
         'box_action.box_retrude_material': True, 'box_action.box_extrude_material': True,
         'box_action.extruder_extrude': True, 'box_action.is_use_ending_material_flush': True,
         'material_change_flush': True, 'power_loss_same_material_process': True, 'toolhead.get_max_accel': 5000}


def tn_action(case, vtnn='T1B', last=None, save=None, state=None, script=None):
    """Tn_action with box_save.last_cmd = last, the G4 calls as recorders and the two G5 methods it calls
    (own scenarios) stubbed on the instance; recorder returns from TN_OK unless script overrides them."""
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.Tn_action/{case}', call=('Tn_action', (vtnn,)),
                state={**recorders(*TN_ACTION),
                       'material_change_flush': stub('material_change_flush'),
                       'power_loss_same_material_process': stub('power_loss_same_material_process'),
                       'box_action.gcode_move': stub('gcode_move', speed=100.0, speed_factor=1 / 60),
                       'box_action.toolhead': stub('toolhead'), 'box_action.box_save.last_cmd': last,
                       **{f'box_action.box_save.{k}': v for k, v in (save or {}).items()}, **(state or {})},
                script={**TN_OK, **(script or {})})


def closure(case, command, enable=1, box_state='connect', slot_state='connect', script=None):
    """The T1A..T4D / T0..T15 closure kept as cmd_<command>, with Tn_data's enable and state, T1's slot box
    state, and Tn_action stubbed on the instance (its own scenarios)."""
    kind = 'generate_Tnn_func' if command[-1] in 'ABCD' else 'generate_Tn_func'

    def probe():
        data = target().box_state.Tn_data
        data['enable'], data['state'], data['T1']['state'] = enable, box_state, slot_state
        return getattr(target(), 'cmd_' + command)(gcmd(command))
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{kind}.function/{case}', call=('probe', ()),
                state={'probe': probe, 'Tn_action': stub('Tn_action')}, script=script or {})


MATRIX = [0, 120, 240, 360, 130, 0, 250, 370, 140, 260, 0, 380, 150, 270, 390, 0]
TNN = [f'T{box}{slot}' for box in '1234' for slot in 'ABCD']


def sdcard(case, last, current, para, state=None):
    """get_flush_length_from_gcode with virtual_sdcard.get_gcode_flush_para returning para."""
    return mc('get_flush_length_from_gcode', case, last, current, state=state,
              script={'virtual_sdcard.get_gcode_flush_para': para})


def power_loss(case, material=0, connections=0, useup=1, tnn='T1B', script=None):
    """power_loss_same_material_process('T1A', tnn, tnn) with T1's material and connection sensor bitmasks
    (bit 1 is slot B), Tn_data's filament_useup, the G3/G4 calls as recorders and flush_material (own
    scenarios) stubbed on the instance."""
    def probe():
        sensor = target().box_state.Tn_inner_data['T1']['filament_sensor']
        sensor['material'], sensor['connections'] = material, connections
        target().box_state.Tn_data['filament_useup'] = useup
        return target().power_loss_same_material_process('T1A', tnn, tnn)
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.power_loss_same_material_process/{case}',
                call=('probe', ()),
                state={'probe': probe, 'flush_material': stub('flush_material'),
                       **recorders('communication_get_filament_sensor_state', 'communication_set_box_mode',
                                   'update_filament_pos', 'extrusion_all_materials', 'material_auto_refill',
                                   'get_filament_sensor_detect')},
                script={'flush_material': None, 'box_action.get_filament_sensor_detect': True, **(script or {})})


def material_flush_cmd(case, line, state=None, script=None):
    """cmd_material_flush with an extruder heater of min_extrude_temp 170 and max_temp 300."""
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.cmd_material_flush/{case}',
                call=('cmd_material_flush', (gcmd(line),)),
                state={**recorders('material_flush', 'check_and_extrude'),
                       'box_action.toolhead': stub('toolhead', extruder=stub('extruder')), **(state or {})},
                script={'extruder.get_heater': stub('heater', min_extrude_temp=170, max_temp=300),
                        'box_action.check_and_extrude': True, **(script or {})})


def change_flush_cmd(case, line, save=None, script=None):
    """cmd_material_change_flush with box_save fields from save, set_cool_temp a recorder and
    material_change_flush (own scenarios) stubbed on the instance."""
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.cmd_material_change_flush/{case}',
                call=('cmd_material_change_flush', (gcmd(line),)),
                state={**recorders('set_cool_temp'), 'material_change_flush': stub('material_change_flush'),
                       **{f'box_action.box_save.{k}': v for k, v in (save or {}).items()}},
                script={'material_change_flush': True, **(script or {})})


def handler(method, case, line):
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{method}/{case}', call=(method, (gcmd(line),)))


RETRY = ('communication_set_box_mode', 'go_to_extrude_pos', 'box_retrude_material', 'box_extrude_material',
         'extruder_extrude', 'z_restore', 'quickly_wait_heating', 'move_to_safe_pos', 'set_cool_temp')
RETRY_OK = {'box_action.communication_set_box_mode': True, 'box_action.box_retrude_material': True,
            'box_action.box_extrude_material': True, 'box_action.extruder_extrude': True,
            'material_change_flush': True}
RETRIES = ('retrude_err_retry_process', 'box_extrude_err_retry_process', 'extruder_extrude_err_retry_process',
           'flush_err_retry_process', 'filament_err_retry_process', 'empty_print_retry_process',
           'macro_extrusion_all_materials_err_retry_process', 'print_end_move_to_cut_err_retry_process',
           'macro_err_retry_process', 'cr_break_err_retry_process', 'print_end_err_retry_process', 'Tn_action')


def retry(method, case, *args, error='retrude_err', last=None, tnn=None, addr=None, vtnn=None, kwargs=None,
          save=None, state=None, script=None, stubs=('material_change_flush',)):
    """A retry process with box_save.error and error_tnn as given, the G3/G4 calls as recorders and the G5
    methods in stubs (own scenarios) stubbed on the instance; returns from RETRY_OK unless script overrides."""
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{method}/{case}', call=(method, args, kwargs or {}),
                state={**recorders(*RETRY), **{name: stub(name) for name in stubs},
                       'box_action.box_save.error': error,
                       'box_action.box_save.error_tnn': {'last_tnn': last, 'tnn': tnn, 'addr': addr, 'vtnn': vtnn},
                       **{f'box_action.box_save.{k}': v for k, v in (save or {}).items()}, **(state or {})},
                script={**RETRY_OK, **(script or {})})


def tnn_retry(case, error, state='paused', save=None, script=None):
    """Tnn_retry_process with every retry process and Tn_action stubbed on the instance (own scenarios) and
    print_stats.state as given (None: print_stats unbound, as before klippy:ready)."""
    print_stats = None if state is None else stub('print_stats', state=state)
    return retry('Tnn_retry_process', case, error=error, last='T1A', tnn='T1B', addr=1, vtnn='T1B', save=save,
                 stubs=RETRIES, state={'box_action.print_stats': print_stats}, script=script)


def clears_error():
    """A retry stub that ends as a successful retry does, with the error cleared."""
    return target().box_action.box_save.clear_err()


def prepared(method, case, *args, setup=None, state=None, script=None):
    """A method on the real wrapper, called after setup(wrapper) edited its state in place."""
    def probe():
        if setup:
            setup(target())
        return getattr(target(), method)(*args)
    return dict(BOX, name=f'MultiColorMeterialBoxWrapper.{method}/{case}', call=('probe', ()),
                state={'probe': probe, **(state or {})}, script=script or {})


def webhook(method, case, params=None, setup=None, state=None, script=None):
    """A webhook handler with a recording web_request whose get(key, default) reads params."""
    return prepared(method, case, stub('web_request'), setup=setup, state=state,
                    script={'web_request.get': lambda key, *default: (params or {}).get(key, *default),
                            **(script or {})})


def connect(*addrs):
    """setup: the given boxes' Tn_data state set to 'connect'."""
    def setup(wrapper):
        for addr in addrs:
            wrapper.box_state.Tn_data[f'T{addr}']['state'] = 'connect'
    return setup


def sensors(**bits):
    """setup: Tn_inner_data filament_sensor bitmasks, e.g. T1=(material, connections)."""
    def setup(wrapper):
        for box, (material, connections) in bits.items():
            wrapper.box_state.Tn_inner_data[box]['filament_sensor'].update(material=material, connections=connections)
    return setup


def dry(case, line, material=0, dry_status=None, script=None):
    """cmd_BOX_SET_DRY_MODE with T1's material bitmask, box_action.dry_status as given and the G3 calls as
    recorders (GET_DRY_MODE answering True unless scripted)."""
    return prepared('cmd_BOX_SET_DRY_MODE', case, gcmd(line), setup=sensors(T1=(material, 0)),
                    state={**recorders('communication_get_filament_sensor_state', 'communication_set_dry_mode',
                                       'communication_get_dry_mode'), 'box_action.dry_status': dry_status},
                    script={'box_action.communication_get_dry_mode': True, **(script or {})})


LIFECYCLE = ('communication_set_box_mode', 'communication_get_box_state', 'check_connect',
             'communication_get_version_sn', 'communication_get_hardware_status',
             'communication_get_filament_sensor_state', 'communication_set_pre_loading', 'communication_get_rfid',
             'communication_get_remain_len', 'get_filament_sensor_detect', 'is_use_ending_material_flush',
             'move_to_cut', 'box_retrude_material', 'box_extrude_material', 'extruder_extrude', 'go_to_extrude_pos',
             'move_to_safe_pos', 'quickly_wait_heating', 'find_objs')
LIFECYCLE_OK = {'box_action.communication_set_box_mode': True, 'box_action.check_connect': False,
                'box_action.communication_get_box_state': False, 'box_action.get_filament_sensor_detect': False,
                'box_action.is_use_ending_material_flush': True, 'box_action.move_to_cut': True,
                'box_action.box_retrude_material': True, 'box_action.box_extrude_material': True,
                'box_action.extruder_extrude': True, 'material_change_flush': True}


def lifecycle(method, case, *args, setup=None, save=None, state=None, script=None, stubs=(), mb=None):
    """A connect/lifecycle method with the G3/G4 calls as recorders (returns from LIFECYCLE_OK unless
    scripted), the G5 methods in stubs stubbed on the instance, box_save fields from save, and
    addr_manager_table_mb replaced by mb when given."""
    scenario = prepared(method, case, *args, setup=setup,
                        state={**recorders(*LIFECYCLE), **{name: stub(name) for name in stubs},
                               **{f'box_action.box_save.{k}': v for k, v in (save or {}).items()}, **(state or {})},
                        script={**LIFECYCLE_OK, **(script or {})})
    return {**scenario, 'globals': {'addr_manager_table_mb': mb}} if mb else scenario


def state_is_connect(addr):
    """check_connect as its D reads (py 2206), for scenarios where the box state changes during the call."""
    return target().box_state.Tn_data[f'T{addr}']['state'] == 'connect'


def addr_manager(n, online=0, mode=0, type=0, uniid=(0,)):
    """Stands in for auto_addr_wrapper's AddrManager entry n (surface.txt:11 shape)."""
    return stub(f'addr_manager_table_mb[{n}]', online=online, mode=mode, type=type, uniid=list(uniid))


def table(**boxes):
    """addr_manager_table_mb with the given entries (index: kwargs) and offline ones elsewhere."""
    return [boxes.get(f'b{n}') or addr_manager(n) for n in range(4)]


def tn_data(**values):
    """setup: Tn_data entries, top level or per box as 'T2': {'state': ...}."""
    def setup(wrapper):
        for key, value in values.items():
            if isinstance(value, dict):
                wrapper.box_state.Tn_data[key].update(value)
            else:
                wrapper.box_state.Tn_data[key] = value
    return setup


HANDLER = ('set_temp', 'cut_hall_test', 'box_retrude_material', 'set_cool_temp', 'box_extrude_material',
           'extruder_extrude', 'communication_get_filament_sensor_state', 'communication_set_pre_loading',
           'communication_get_rfid', 'communication_get_remain_len', 'send_data', 'communication_test',
           'communication_get_version_sn', 'communication_get_hardware_status', 'communication_retrude_process',
           'communication_ctrl_connection_motor_action', 'communication_set_box_mode', 'communication_get_box_state',
           'communication_measuring_wheel', 'move_to_safe_pos', 'blow', 'go_to_extrude_pos',
           'get_filament_sensor_detect', 'Tn_Extrude', 'check_connect', 'communication_tighten_up_enable',
           'get_gcode_used_tnn', 'is_use_ending_material_flush', 'break_move_to_cut', 'z_restore',
           'cut_material', 'cut_hall_zero', 'get_box_mode_and_wait', 'communication_create_connect',
           'communication_extrude_process', 'communication_extrude2_process', 'communication_get_buffer_state',
           'communication_get_box_mode', 'nozzle_clean', 'move_to_cut', 'check_material_refill', 'power_loss_clean',
           'extrusion_all_materials', 'power_loss_restore', 'z_down', 'break_box_extruder_retrude')
HANDLER_OK = {'box_action.box_retrude_material': True, 'box_action.box_extrude_material': True,
              'box_action.extruder_extrude': True, 'box_action.get_filament_sensor_detect': False,
              'box_action.check_connect': False, 'box_action.is_use_ending_material_flush': True,
              'box_action.break_move_to_cut': True, 'box_action.communication_set_box_mode': True,
              'box_action.cut_material': True, 'box_action.move_to_cut': True,
              'box_action.extrusion_all_materials': True, 'material_change_flush': True}


def colours(box, *values):
    """setup: the first slots' color_value strings of box T<box>."""
    def setup(wrapper):
        wrapper.box_state.Tn_data[box]['color_value'][:len(values)] = values
    return setup


def end_print_setup(wrapper):
    """setup for BOX_END_PRINT: box 1 connected, T1A remapped to T2B, box printing disabled."""
    connect(1)(wrapper)
    wrapper.box_state.Tnn_map['T1A'] = 'T2B'
    wrapper.box_state.Tn_data['enable'] = 0


def raise_on(text):
    """gcode.run_script_from_command raising for one command line, None for the others."""
    def run(line):
        if line == text:
            raise RuntimeError(text)
    return run


def command(method, case, line, setup=None, save=None, state=None, script=None, stubs=()):
    """A G-code handler with a stock GCodeCommand for line, the G3/G4 calls as recorders (returns from
    HANDLER_OK unless scripted), the G5 methods in stubs stubbed on the instance and box_save fields from save."""
    return prepared(method, case, gcmd(line), setup=setup,
                    state={**recorders(*HANDLER), **{name: stub(name) for name in stubs},
                           **{f'box_action.box_save.{k}': v for k, v in (save or {}).items()}, **(state or {})},
                    script={**HANDLER_OK, **(script or {})})


CHANGE = ('quickly_wait_heating', 'material_flush')
FLUSH = ('go_to_extrude_pos', 'check_and_extrude', 'blow', 'nozzle_clean', 'move_to_safe_pos')

SCENARIOS = [
    # BoxError.handle_event as registered: partial(handle_event, wrapper), sent by gcode.py with no parameters.
    dict(BOX, name='BoxError.handle_event/as_registered', call=('probe', ()),
         state={'probe': lambda: functools.partial(target().error.handle_event, target())()}),
    dict(BOX, name='BoxError.handle_event/as_registered_two_params', call=('probe', ()),
         state={'probe': lambda: functools.partial(target().error.handle_event, target())(target(), 1.0)}),
    handle_event('plain'),
    handle_event('same_as_last', save={'last_err': 'key838'}),
    *[handle_event(f'quiet_{key}', message=key, save={'move_z': 0.5}) for key in
      ('key843', 'key853', 'key858', 'key859', 'key860', 'key861', 'key862')],
    handle_event('quiet_key_inside_text', message='{"code":"key853","msg":"x"}', save={'move_z': 0.5}),
    handle_event('move_z', save={'move_z': 0.5}),
    handle_event('move_z_negative', save={'move_z': -2.0}),
    handle_event('limits', save={'max_velocity': 300.0, 'max_accel': 5000, 'speed_factor': 1.0}),
    handle_event('limits_zero', save={'max_velocity': 0, 'max_accel': 0, 'speed_factor': 0}),
    handle_event('paused', state='paused'),
    handle_event('printing_not_paused', state='printing'),
    handle_event('printing_pause_started', state='printing', pause_start=True),
    handle_event('printing_pause_start_zero', state='printing', pause_start=0),
    handle_event('message_None', message=None),
    handle_event_on('box_action_raises', BoxActionRaises),
    handle_event_on('box_action_missing', BoxActionMissing),
    handle_event('message_None_after_other', message=None, save={'last_err': 'key838'}),
    handle_event('script_raises', save={'move_z': 0.5},
                 script={'gcode.run_script_from_command': seq(None, raises(RuntimeError('move')))}),

    # get_flush_len: the rack's colour against the slot's, or the slicer's matrix while printing.
    flush_case('get_flush_len', 'last_None_color_None', None, 'T1B', remain=('101001', None)),
    flush_case('get_flush_len', 'remain_unbound_last_None', None, 'T1B', remain=None),
    flush_case('get_flush_len', 'print_stats_unbound', 'T1A', 'T1B', extra={'box_action.print_stats': None}),
    flush_case('get_flush_len', 'same_type', 'T1A', 'T1B', slots=SAME),
    flush_case('get_flush_len', 'different_type', 'T1A', 'T1B', slots=OTHER),
    flush_case('get_flush_len', 'last_None_color_set', None, 'T1B', slots=SAME),
    *[flush_case('get_flush_len', f'remain_colour_{label}', 'T1A', 'T1B', remain=('101001', colour), slots=SAME)
      for label, colour in (('minus_1', '-1'), ('none', 'none'), ('unknown', 'unknown'), ('None', None),
                            ('None_string', 'None'), ('bare_rrggbb', 'FF0000'), ('hash', '#FF0000'),
                            ('upper_unknown', 'Unknown'), ('one_pair', '0F'), ('empty', ''), ('int', 5))],
    flush_case('get_flush_len', 'slot_colour_default', 'T1A', 'T1B'),
    flush_case('get_flush_len', 'slot_colour_bare', 'T1A', 'T1B', slots={'T1B': ('00FF00', '101001')}),
    flush_case('get_flush_len', 'unknown_tnn', 'T1A', 'T9Z', slots=SAME),
    flush_case('get_flush_len', 'no_database', 'T1A', 'T1B', slots=OTHER, db=None),
    *[flush_case('get_flush_len', f'printing_gcode_{label}', 'T1A', 'T1B', state='printing', slots=slots,
                 **from_gcode(value))
      for label, slots, value in (('None', SAME, None), ('same_low', SAME, 50.0), ('same_floor', SAME, 170.0),
                                  ('same_high', SAME, 300.0), ('different_low', OTHER, 100.0),
                                  ('different_edge', OTHER, 185.0), ('different_high', OTHER, 300.0))],
    flush_case('get_flush_len', 'printing_last_None', None, 'T1B', state='printing', slots=SAME,
               **from_gcode(300.0)),

    # is_different_type_material: types by name containment, then target temperatures more than 10 apart.
    *[flush_case('is_different_type_material', label, 'T1A', 'T1B', remain=('1' + remain_id, None),
                 slots={'T1B': ('-1', '1' + slot_id)})
      for label, remain_id, slot_id in (('same_name_same_temp', '01001', '01001'), ('disjoint_names', '01001', '06002'),
                                        ('substring_close', '01001', '01002'), ('same_name_far', '01001', '01003'),
                                        ('same_name_10', '01001', '01004'), ('unknown_id', '09999', '01001'))],
    flush_case('is_different_type_material', 'no_database', 'T1A', 'T1B', slots=OTHER, db=None),
    flush_case('is_different_type_material', 'remain_unbound', 'T1A', 'T1B', remain=None, slots=OTHER),
    flush_case('is_different_type_material', 'remain_type_None_uses_slot', 'T1A', 'T1B', remain=(None, None),
               slots={'T1A': ('-1', '101001'), 'T1B': ('-1', '106002')}),

    # material_change_flush: heat, flush through material_flush (recorder: True, False), then save the new slot.
    with_recorders(flush_case('material_change_flush', 'to_hotter', 'T1A', 'T1B', slots=OTHER), *CHANGE,
                   script={'printer.lookup_object': extruder_lookup, 'box_action.material_flush': True}),
    with_recorders(flush_case('material_change_flush', 'to_cooler', 'T1A', 'T1B', remain=('106002', '000FF00'),
                              slots={'T1B': ('0FF0000', '101001')}), *CHANGE, script={'printer.lookup_object': extruder_lookup, 'box_action.material_flush': True}),
    with_recorders(flush_case('material_change_flush', 'flush_failed', 'T1A', 'T1B', slots=OTHER), *CHANGE,
                   script={'printer.lookup_object': extruder_lookup, 'box_action.material_flush': False}),
    with_recorders(flush_case('material_change_flush', 'remain_unbound', 'T1A', 'T1B', remain=None, slots=OTHER),
                   *CHANGE),
    with_recorders(flush_case('material_change_flush', 'before_ready', 'T1A', 'T1B', remain=None, slots=OTHER,
                              extra={'box_action.print_stats': None}), *CHANGE),
    with_recorders(flush_case('material_change_flush', 'unknown_tnn', 'T1A', 'T9Z', slots=OTHER), *CHANGE,
                   script={'printer.lookup_object': extruder_lookup, 'box_action.material_flush': True}),

    # flush_material: speed from the rack's material or the argument, then cal_flush_list's segments.
    with_recorders(flush_case('flush_material', 'remain_bound'), *FLUSH),
    with_recorders(flush_case('flush_material', 'velocity_given', 120), *FLUSH),
    with_recorders(flush_case('flush_material', 'remain_unbound', remain=None), *FLUSH),
    with_recorders(flush_case('flush_material', 'remain_type_unknown', remain=('109999', None)), *FLUSH),
    with_recorders(flush_case('flush_material', 'no_database', db=None), *FLUSH),
    with_recorders(flush_case('flush_material', 'one_segment', extra={'box_action.boxcfg.Tn_extrude': 100}), *FLUSH),
    with_recorders(flush_case('flush_material', 'error_after_first', extra={'box_action.box_save.error': 'extrude_err'}),
                   *FLUSH),

    # Tn_action: same-slot shortcuts, then the full change (accel saved, Z down, cut, retrude, extrude, flush).
    tn_action('first_load'),
    tn_action('first_load_filament_present', script={'box_action.get_filament_sensor_detect': True}),
    tn_action('change', last='T1A'),
    tn_action('cut_failed', last='T1A', script={'box_action.cut_material': False}),
    tn_action('cut_failed_extrude_err', last='T1A', script={'box_action.cut_material': False},
              state={'box_state.extrude_err': True}),
    tn_action('retrude_failed', last='T1A', script={'box_action.box_retrude_material': False}),
    tn_action('extrude_failed', last='T1A', script={'box_action.box_extrude_material': False}),
    tn_action('flush_failed', last='T1A', script={'material_change_flush': False}),
    tn_action('same_slot_filament', last='T1B', script={'box_action.get_filament_sensor_detect': True}),
    tn_action('same_slot_no_filament', last='T1B'),
    tn_action('same_slot_filament_err', last='T1B', save={'error': 'filament_err'},
              script={'box_action.get_filament_sensor_detect': True}),
    tn_action('same_slot_other_err', last='T1B', save={'error': 'cut_err'},
              script={'box_action.get_filament_sensor_detect': True}),
    tn_action('resume_same_slot', last='T1B', state={'box_state.is_continue_print': True},
              script={'box_action.get_filament_sensor_detect': True}),
    tn_action('resume_same_slot_failed', last='T1B', state={'box_state.is_continue_print': True},
              script={'box_action.get_filament_sensor_detect': True, 'power_loss_same_material_process': False}),
    tn_action('resume_same_slot_empty', last='T1B', state={'box_state.is_continue_print': True}),
    tn_action('ending_material', last='T1A', state={'box_action.is_use_ending_material': True}),
    tn_action('ending_material_failed', last='T1A', state={'box_action.is_use_ending_material': True},
              script={'box_action.is_use_ending_material_flush': False}),
    tn_action('load_ai', last='T1A', state={'load_ai': stub('load_ai')}),
    tn_action('auto_refill_resume', last='T1A', save={'material_auto_refill_flag': True}),
    tn_action('unknown_vtnn', vtnn='T9Z'),
    tn_action('before_ready', last='T1A', state={'box_action.gcode_move': None}),
    tn_action('resaves_after_failure', last='T1A', save={'max_velocity': 9000.0, 'max_accel': 4000, 'speed_factor': 150.0}),

    # The T1A..T4D and T0..T15 closures: enable, the box and slot connection, then Tn_action.
    closure('Tnn_disabled', 'T1B', enable=0),
    closure('Tnn_box_not_connected', 'T1B', box_state='None'),
    closure('Tnn_slot_not_connected', 'T1B', slot_state='disconnect'),
    closure('Tnn_runs', 'T1B'),
    closure('Tnn_action_raises', 'T1B', script={'Tn_action': raises(RuntimeError('cut'))}),
    closure('Tn_disabled', 'T1', enable=0),
    closure('Tn_box_not_connected', 'T1', box_state='None'),
    closure('Tn_slot_not_connected', 'T1', slot_state='disconnect'),
    closure('Tn_runs', 'T1'),
    closure('Tn_action_raises', 'T1', script={'Tn_action': raises(RuntimeError('cut'))}),

    # cmd_get_flush_velocity_test: G2's get_flush_velocity on LAST and NEXT.
    dict(BOX, name='MultiColorMeterialBoxWrapper.cmd_get_flush_velocity_test/both',
         call=('cmd_get_flush_velocity_test', (gcmd('BOX_GET_FLUSH_VELOCITY_TEST LAST=T1A NEXT=T1B'),)),
         script={'printer.lookup_object': extruder_lookup}),
    dict(BOX, name='MultiColorMeterialBoxWrapper.cmd_get_flush_velocity_test/missing_next',
         call=('cmd_get_flush_velocity_test', (gcmd('BOX_GET_FLUSH_VELOCITY_TEST LAST=T1A'),))),

    # cmd_show_flush_list: cal_flush_list on FLUSH_LENGTH (default 0); the need_clean_length 0 hang is D only.
    handler('cmd_show_flush_list', 'absent', 'BOX_SHOW_FLUSH_LIST'),
    *[handler('cmd_show_flush_list', label, f'BOX_SHOW_FLUSH_LIST FLUSH_LENGTH={value}')
      for label, value in (('170', '170'), ('400', '400'), ('negative', '-5'), ('text', 'x'))],

    # get_flush_length_from_gcode: the slicer's flush matrix, indexed by the T<k> whose mapped slot matches.
    sdcard('para_None', 'T1A', 'T1B', None),
    sdcard('matrix_None', 'T1A', 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': None}),
    sdcard('one_material', 'T1A', 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': [0]}),
    sdcard('not_square', 'T1A', 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': [0, 1, 2]}),
    sdcard('multiplier_None', 'T1A', 'T1B', {'flush_multiplier': None, 'flush_volumes_matrix': MATRIX}),
    sdcard('multiplied', 'T1B', 'T1C', {'flush_multiplier': 1.5, 'flush_volumes_matrix': MATRIX}),
    sdcard('missing_multiplier', 'T1A', 'T1B', {'flush_volumes_matrix': MATRIX}),
    sdcard('last_unknown', 'T9Z', 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': MATRIX}),
    sdcard('last_None', None, 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': MATRIX}),
    sdcard('last_out_of_range', 'T2A', 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': [0, 100, 110, 0]}),
    sdcard('current_out_of_range', 'T1A', 'T2A', {'flush_multiplier': 1.0, 'flush_volumes_matrix': [0, 100, 110, 0]}),
    sdcard('remapped', 'T2A', 'T1B', {'flush_multiplier': 1.0, 'flush_volumes_matrix': MATRIX},
           state={'box_state.Tnn_map': {**{tnn: tnn for tnn in TNN}, 'T1A': 'T2A'}}),

    # power_loss_same_material_process: both sensors -> flush in place; else restore the slot and refill.
    power_loss('both_sensors_useup', material=2, connections=2),
    power_loss('both_sensors_not_useup', material=2, connections=2, useup=0),
    power_loss('both_sensors_flush_failed', material=2, connections=2, script={'flush_material': False}),
    power_loss('other_slot_bits', material=1, connections=1),
    power_loss('connection_only', connections=2),
    power_loss('neither_filament_absent', script={'box_action.get_filament_sensor_detect': False}),
    power_loss('unknown_tnn', tnn='T9Z'),

    # cmd_material_flush: LEN, VELOCITY, TEMP, PERCENT with config fallbacks, then material_flush and a retract.
    material_flush_cmd('defaults', 'BOX_MATERIAL_FLUSH'),
    material_flush_cmd('all_given', 'BOX_MATERIAL_FLUSH LEN=100 VELOCITY=300,200 TEMP=230 PERCENT=60,40'),
    material_flush_cmd('len_out_of_range', 'BOX_MATERIAL_FLUSH LEN=300'),
    material_flush_cmd('temp_out_of_range', 'BOX_MATERIAL_FLUSH TEMP=100'),
    material_flush_cmd('velocity_text', 'BOX_MATERIAL_FLUSH VELOCITY=x'),
    material_flush_cmd('extrude_failed', 'BOX_MATERIAL_FLUSH', state={'box_state.extrude_err': True},
                       script={'box_action.check_and_extrude': False}),
    material_flush_cmd('toolhead_unbound', 'BOX_MATERIAL_FLUSH', state={'box_action.toolhead': None}),

    # cmd_material_change_flush: queue while an error stands; else flush, cool, record macro_flush_err on failure.
    change_flush_cmd('given', 'BOX_MATERIAL_CHANGE_FLUSH LAST_TNN=T1A TNN=T1B'),
    change_flush_cmd('failed', 'BOX_MATERIAL_CHANGE_FLUSH LAST_TNN=T1A TNN=T1B',
                     script={'material_change_flush': False}),
    change_flush_cmd('error_set', 'BOX_MATERIAL_CHANGE_FLUSH LAST_TNN=T1A TNN=T1B', save={'error': 'cut_err'}),
    change_flush_cmd('from_save', 'BOX_MATERIAL_CHANGE_FLUSH', save={'last_cmd_tmp': 'T1A', 'last_cmd': 'T1B'}),
    change_flush_cmd('both_None', 'BOX_MATERIAL_CHANGE_FLUSH'),
    change_flush_cmd('unknown_tnn', 'BOX_MATERIAL_CHANGE_FLUSH LAST_TNN=T1A TNN=t1b'),
    change_flush_cmd('unknown_last', 'BOX_MATERIAL_CHANGE_FLUSH LAST_TNN=T9Z TNN=T1B'),
    change_flush_cmd('raises', 'BOX_MATERIAL_CHANGE_FLUSH LAST_TNN=T1A TNN=T1B',
                     script={'material_change_flush': raises(RuntimeError('flush'))}),

    # cmd_get_flush_len: SCV and TCV as RRGGBB, parsed in pairs, into G2's get_flush_len.
    handler('cmd_get_flush_len', 'both', 'BOX_GET_FLUSH_LEN SCV=FF0000 TCV=00FF00'),
    handler('cmd_get_flush_len', 'scv_missing', 'BOX_GET_FLUSH_LEN TCV=00FF00'),
    handler('cmd_get_flush_len', 'scv_short', 'BOX_GET_FLUSH_LEN SCV=FF00 TCV=00FF00'),
    handler('cmd_get_flush_len', 'scv_not_hex', 'BOX_GET_FLUSH_LEN SCV=GG0000 TCV=00FF00'),
    handler('cmd_get_flush_len', 'tcv_short', 'BOX_GET_FLUSH_LEN SCV=FF0000 TCV=00FF'),

    # cmd_generate_flush_array: rows split on '_', elements on ',', then the 4x4 corner logged.
    *[handler('cmd_generate_flush_array', label, f'BOX_GENERATE_FLUSH_ARRAY FLUSH_ARRAY={value}')
      for label, value in (('full', '0,1,2,3_4,5,6,7_8,9,10,11_12,13,14,15'),
                           ('empty_elements', '0,,1,2,3_4,5,6,7_8,9,10,11_12,13,14,15'),
                           ('empty_row', '0,1,2,3__4,5,6,7_8,9,10,11_12,13,14,15'),
                           ('short', '0,1_2,3'), ('text', '0,x'))],
    handler('cmd_generate_flush_array', 'missing', 'BOX_GENERATE_FLUSH_ARRAY'),

    # retrude_err_retry_process: box to IDLE, clear, retrude, extrude, flush; each failure re-records its error.
    retry('retrude_err_retry_process', 'tnn_None', last='T1A'),
    retry('retrude_err_retry_process', 'last_set', last='T1A', tnn='T1B'),
    retry('retrude_err_retry_process', 'last_mode_failed', last='T1A', tnn='T1B',
          script={'box_action.communication_set_box_mode': False}),
    retry('retrude_err_retry_process', 'addr_only', tnn='T1B', addr=2),
    retry('retrude_err_retry_process', 'addr_mode_failed', tnn='T1B', addr=2,
          script={'box_action.communication_set_box_mode': False}),
    retry('retrude_err_retry_process', 'no_addr', tnn='T1B'),
    retry('retrude_err_retry_process', 'retrude_failed', last='T1A', tnn='T1B',
          script={'box_action.box_retrude_material': False}),
    retry('retrude_err_retry_process', 'extrude_failed', last='T1A', tnn='T1B',
          script={'box_action.box_extrude_material': False}),
    retry('retrude_err_retry_process', 'flush_failed', last='T1A', tnn='T1B', script={'material_change_flush': False}),
    retry('retrude_err_retry_process', 'unknown_last', last='T9Z', tnn='T1B'),

    # box_extrude_err_retry_process: the new slot's box to IDLE, clear, extrude, flush.
    retry('box_extrude_err_retry_process', 'tnn_None', error='box_extrude_err', last='T1A'),
    retry('box_extrude_err_retry_process', 'plain', error='box_extrude_err', last='T1A', tnn='T1B'),
    retry('box_extrude_err_retry_process', 'mode_failed', error='box_extrude_err', last='T1A', tnn='T1B',
          script={'box_action.communication_set_box_mode': False}),
    retry('box_extrude_err_retry_process', 'extrude_failed', error='box_extrude_err', last='T1A', tnn='T1B',
          script={'box_action.box_extrude_material': False}),
    retry('box_extrude_err_retry_process', 'flush_failed', error='box_extrude_err', last='T1A', tnn='T1B',
          script={'material_change_flush': False}),
    retry('box_extrude_err_retry_process', 'unknown_tnn', error='box_extrude_err', tnn='T9Z'),

    # extruder_extrude_err_retry_process: stops only when both slots are None.
    retry('extruder_extrude_err_retry_process', 'both_None', error='extruder_extrude_err'),
    retry('extruder_extrude_err_retry_process', 'last_None', error='extruder_extrude_err', tnn='T1B'),
    retry('extruder_extrude_err_retry_process', 'tnn_None', error='extruder_extrude_err', last='T1A'),
    retry('extruder_extrude_err_retry_process', 'plain', error='extruder_extrude_err', last='T1A', tnn='T1B'),
    retry('extruder_extrude_err_retry_process', 'mode_failed', error='extruder_extrude_err', last='T1A', tnn='T1B',
          script={'box_action.communication_set_box_mode': False}),
    retry('extruder_extrude_err_retry_process', 'flush_failed', error='extruder_extrude_err', last='T1A', tnn='T1B',
          script={'material_change_flush': False}),

    # flush_err_retry_process: IDLE then PRINT (results ignored), flush, then Z, E and the saved limits back.
    retry('flush_err_retry_process', 'plain', error='flush_err', last='T1A', tnn='T1B',
          save={'max_velocity': 6000.0, 'max_accel': 5000, 'speed_factor': 100.0}),
    retry('flush_err_retry_process', 'mode_failed_ignored', error='flush_err', last='T1A', tnn='T1B',
          script={'box_action.communication_set_box_mode': False}),
    retry('flush_err_retry_process', 'flush_failed', error='flush_err', last='T1A', tnn='T1B',
          save={'max_velocity': 6000.0, 'max_accel': 5000, 'speed_factor': 100.0},
          script={'material_change_flush': False}),
    retry('flush_err_retry_process', 'tnn_None', error='flush_err', last='T1A'),

    # filament_err_retry_process: arguments override error_tnn; a failed feed retrudes before recording.
    retry('filament_err_retry_process', 'from_error_tnn', error='filament_err', last='T1A', tnn='T1B'),
    retry('filament_err_retry_process', 'arguments', error='filament_err', last='T1A', tnn='T1B',
          kwargs={'last_tnn': 'T1C', 'tnn': 'T1D'}),
    retry('filament_err_retry_process', 'tnn_None', error='filament_err', last='T1A'),
    retry('filament_err_retry_process', 'mode_failed', error='filament_err', last='T1A', tnn='T1B',
          script={'box_action.communication_set_box_mode': False}),
    retry('filament_err_retry_process', 'extrude_failed', error='filament_err', last='T1A', tnn='T1B',
          script={'box_action.box_extrude_material': False}),
    retry('filament_err_retry_process', 'flush_failed', error='filament_err', last='T1A', tnn='T1B',
          script={'material_change_flush': False}),

    # empty_print_retry_process: IDLE, PRINT, clear, heat to the slot's material.
    retry('empty_print_retry_process', 'tnn_None', error='empty_print'),
    retry('empty_print_retry_process', 'plain', error='empty_print', tnn='T1B'),

    # macro_err_retry_process: IDLE on the first known box, clear, replay the queued macros, M400.
    *[retry('macro_err_retry_process', case, error='macro_flush_err', save={'error_next_macro': macros}, **slots)
      for case, slots, macros in (
          ('tnn', {'tnn': 'T1B', 'last': 'T1A', 'addr': 3}, ['BOX_MATERIAL_CHANGE_FLUSH', 'G1 X1']),
          ('last_only', {'last': 'T2A', 'addr': 3}, ['BOX_MATERIAL_CHANGE_FLUSH']),
          ('addr_only', {'addr': 3}, ['BOX_MATERIAL_CHANGE_FLUSH']),
          ('nothing', {}, ['BOX_MATERIAL_CHANGE_FLUSH']),
          ('empty_list', {'tnn': 'T1B'}, []))],
    retry('macro_err_retry_process', 'mode_failed', error='macro_flush_err', tnn='T1B',
          save={'error_next_macro': ['BOX_MATERIAL_CHANGE_FLUSH']},
          script={'box_action.communication_set_box_mode': False}),
    retry('macro_err_retry_process', 'script_raises', error='macro_flush_err', tnn='T1B',
          save={'error_next_macro': ['A', 'B']},
          script={'gcode.run_script_from_command': seq(None, raises(RuntimeError('B')))}),

    # print_end_err_retry_process: IDLE on the last box, clear, END_PRINT.
    retry('print_end_err_retry_process', 'last_set', error='print_end_err', last='T1A'),
    retry('print_end_err_retry_process', 'last_None', error='print_end_err'),
    retry('print_end_err_retry_process', 'mode_failed', error='print_end_err', last='T1A',
          script={'box_action.communication_set_box_mode': False}),

    # macro_extrusion_all_materials_err_retry_process: clear, extrude all, then the filament retry with the old slots.
    retry('macro_extrusion_all_materials_err_retry_process', 'plain', error='macro_extrusion_all_materials_err',
          last='T1A', tnn='T1B', stubs=('cmd_extrusion_all_materials', 'filament_err_retry_process')),

    # print_end_move_to_cut_err_retry_process: clear, retrude, safe position, forget the loaded slot.
    retry('print_end_move_to_cut_err_retry_process', 'plain', error='print_end_move_to_cut_err',
          save={'last_cmd': 'T1B'}),
    retry('print_end_move_to_cut_err_retry_process', 'retrude_failed', error='print_end_move_to_cut_err',
          save={'last_cmd': 'T1B'}, script={'box_action.box_retrude_material': False}),

    # Tnn_retry_process: dispatch on box_save.error, then cool down if still failed or resume if paused.
    *[tnn_retry(error, error) for error in (
        'cut_err', 'z_err_extrusion_all_materials_err', 'e_err_tn_extrude_err', 'retrude_err', 'e_err_cut_err',
        'box_extrude_err', 'extruder_extrude_err', 'flush_err', 'filament_err', 'empty_print',
        'macro_extrusion_all_materials_err', 'print_end_move_to_cut_err', 'macro_flush_err', 'cr_break_cut_err',
        'print_end_err', 'state_err')],
    tnn_retry('cleared_paused', 'retrude_err', script={'retrude_err_retry_process': clears_error}),
    tnn_retry('cleared_printing', 'retrude_err', state='printing', script={'retrude_err_retry_process': clears_error}),
    tnn_retry('empty_print_cleared', 'empty_print', script={'empty_print_retry_process': clears_error}),
    tnn_retry('no_error', None, save={'material_auto_refill_flag': True}),
    tnn_retry('no_error_print_stats_unbound', None, state=None),

    # cr_break_err_clear: clear, then IDLE on the box of vtnn, else of last_tnn, else nothing.
    retry('cr_break_err_clear', 'vtnn', error='cr_break_cut_err', last='T2A', vtnn='T1B'),
    retry('cr_break_err_clear', 'last_only', error='cr_break_cut_err', last='T2A'),
    retry('cr_break_err_clear', 'unmarked', error='cr_break_cut_err'),
    retry('cr_break_err_clear', 'unknown_vtnn', error='cr_break_cut_err', vtnn='T9Z'),

    # cr_break_err_retry_process: clear and rerun the broken CR_BOX step.
    *[retry('cr_break_err_retry_process', error, error=error, vtnn='T1B') for error in (
        'cr_break_ending_flush_err', 'cr_break_cut_err', 'cr_break_retrude_err', 'cr_break_box_extrude_err',
        'cr_break_extruder_extrude_err', 'cr_break_flush_err', 'retrude_err')],
    retry('cr_break_err_retry_process', 'box_extrude_vtnn_None', error='cr_break_box_extrude_err'),
    retry('cr_break_err_retry_process', 'extruder_extrude_unknown_vtnn', error='cr_break_extruder_extrude_err',
          vtnn='T9Z'),

    # filament_conflict_check (webhook): printing_method (default cfs) into BoxAction's check, the triple sent back.
    webhook('filament_conflict_check', 'default_cfs', state=recorders('filament_conflict_check'),
            script={'box_action.filament_conflict_check': (True, True, False)}),
    webhook('filament_conflict_check', 'rack', params={'printing_method': 'rack'},
            state=recorders('filament_conflict_check'),
            script={'box_action.filament_conflict_check': (False, False, False)}),

    # box_filament_state_get (webhook): both sensor bitmasks of every connected box, after querying them.
    webhook('box_filament_state_get', 'none_connected',
            state=recorders('check_connect', 'communication_get_filament_sensor_state'),
            script={'box_action.check_connect': False}),
    webhook('box_filament_state_get', 'boxes_1_and_3', setup=sensors(T1=(3, 1), T3=(12, 4)),
            state=recorders('check_connect', 'communication_get_filament_sensor_state'),
            script={'box_action.check_connect': lambda addr: addr in (1, 3)}),

    # stats: a measuring-wheel read of the last slot's box while connected and no Tn command runs.
    prepared('stats', 'last_None', 1.0, state=recorders('communication_measuring_wheel')),
    prepared('stats', 'connected', 1.0, setup=connect(1), state={**recorders('communication_measuring_wheel'),
                                                                 'box_action.box_save.last_cmd': 'T1B'}),
    prepared('stats', 'connected_flag_set', 1.0, setup=connect(1),
             state={**recorders('communication_measuring_wheel'), 'box_action.box_save.last_cmd': 'T1B',
                    'box_action.Tn_action_flag': True}),
    prepared('stats', 'not_connected', 1.0, state={**recorders('communication_measuring_wheel'),
                                                   'box_action.box_save.last_cmd': 'T1B'}),
    prepared('stats', 'unknown_last', 1.0, state={**recorders('communication_measuring_wheel'),
                                                  'box_action.box_save.last_cmd': 'T9Z'}),
    prepared('stats', 'restored_unknown_last', 1.0, setup=restore_last_cmd('T9Z'),
             state=recorders('communication_measuring_wheel')),

    # get_status / diff_cfs_and_cfs_pro_status: a deep copy of Tn_data, CFS-Pro fields kept only for CFS-Pro boxes.
    prepared('get_status', 'plain', 1.0),
    prepared('get_status', 'box_2_cfs_pro', 1.0,
             setup=lambda wrapper: wrapper.box_state.Tn_data['T2'].update(type='CFS-Pro')),
    prepared('diff_cfs_and_cfs_pro_status', 'status_not_dicts', {'T1': {'ac': 0, 'x': 1}, 'T2': None, 'T3': {'ac': 0}}),

    # BOX_SET_CURRENT_BOX_IDLE_MODE: the last slot's box to IDLE.
    *[prepared('cmd_BOX_SET_CURRENT_BOX_IDLE_MODE', case, gcmd('BOX_SET_CURRENT_BOX_IDLE_MODE'),
               state={**recorders('communication_set_box_mode'), 'box_action.box_save.last_cmd': last})
      for case, last in (('last_None', None), ('last_set', 'T2B'), ('unknown_last', 'T9Z'))],

    # BOX_ENABLE_HEART_PROCESS / BOX_DISABLE_HEART_PROCESS: TNN to BoxAction's heartbeat switch (G3).
    *[prepared(method, case, gcmd(line), state=recorders(method[4:]))
      for method in ('cmd_enable_heart_process', 'cmd_disable_heart_process')
      for case, line in (('tnn', 'X TNN=T2A'), ('missing', 'X'))],

    # BOX_SET_DRY_MODE: bin check, material and fault guards, the SET_DRY_MODE frames, then GET_DRY_MODE read-backs.
    dry('num_invalid', 'BOX_SET_DRY_MODE ADDR=1 NUM=3'),
    dry('mode1', 'BOX_SET_DRY_MODE ADDR=1 MODE=1 TARGET_TEMP=50 TOTAL_TIME=60'),
    dry('mode1_material_present', 'BOX_SET_DRY_MODE ADDR=1 MODE=1 TOTAL_TIME=60', material=2),
    dry('mode1_bin2_other_bits', 'BOX_SET_DRY_MODE ADDR=1 MODE=1 NUM=2 TOTAL_TIME=60', material=3),
    dry('mode1_bin2_material_present', 'BOX_SET_DRY_MODE ADDR=1 MODE=1 NUM=2 TOTAL_TIME=60', material=4),
    dry('mode0', 'BOX_SET_DRY_MODE ADDR=2 MODE=0 TOTAL_TIME=10'),
    dry('mode0_first_read_false', 'BOX_SET_DRY_MODE ADDR=1 TOTAL_TIME=10',
        script={'box_action.communication_get_dry_mode': False}),
    dry('mode3_defaults', 'BOX_SET_DRY_MODE ADDR=1 MODE=3 TOTAL_TIME=10'),
    dry('mode2', 'BOX_SET_DRY_MODE ADDR=1 MODE=2 TOTAL_TIME=10'),
    dry('fault_left', 'BOX_SET_DRY_MODE ADDR=1 MODE=0 TOTAL_TIME=10', dry_status=stub('dry_status', fault_left=1)),
    dry('fault_right', 'BOX_SET_DRY_MODE ADDR=1 MODE=0 TOTAL_TIME=10',
        dry_status=stub('dry_status', fault_left=0, fault_right=1)),
    dry('no_fault', 'BOX_SET_DRY_MODE ADDR=1 MODE=3 TOTAL_TIME=10',
        dry_status=stub('dry_status', fault_left=0, fault_right=0)),
    dry('addr_missing', 'BOX_SET_DRY_MODE MODE=3 TOTAL_TIME=10'),
    dry('total_time_missing', 'BOX_SET_DRY_MODE ADDR=1 MODE=3'),
    dry('addr_5', 'BOX_SET_DRY_MODE ADDR=5 MODE=3 TOTAL_TIME=10'),

    # BOX_GET_DRY_MODE: one GET_DRY_MODE frame, reply not looked at.
    *[prepared('cmd_BOX_GET_DRY_MODE', case, gcmd(line), state=recorders('communication_get_dry_mode'),
               script={'box_action.communication_get_dry_mode': True})
      for case, line in (('defaults', 'BOX_GET_DRY_MODE ADDR=1'), ('num_2', 'BOX_GET_DRY_MODE ADDR=2 NUM=2'),
                         ('addr_missing', 'BOX_GET_DRY_MODE NUM=1'))],

    # BOX_AUTO_SET_DRY_MODE: the box's DryRunInfo auto-dry flags and keep values, the bins, then box_heater.json.
    *[prepared('cmd_BOX_SET_AUTO_DRY_MODE', case, gcmd('BOX_AUTO_SET_DRY_MODE ' + args))
      for case, args in (('choice1_enable', 'ADDR=1 ENABLE=1'), ('choice1_disable', 'ADDR=1 ENABLE=0'),
                         ('choice2_values', 'ADDR=2 ENABLE=1 KEEP_DRY_BIN_CHOICE=2 TARGET_TEMP=50 TOTAL_TIME=60 '
                                            'TARGET_DRY_AND_HUMIDITY=20'),
                         ('choice3', 'ADDR=1 ENABLE=1 KEEP_DRY_BIN_CHOICE=3'),
                         ('addr_0', 'ADDR=0 ENABLE=1'), ('addr_5', 'ADDR=5 ENABLE=1'), ('addr_text', 'ADDR=x'))],

    # BOX_PAUSE_DRY / BOX_CONTINUE_DRY: logged only.
    *[prepared(method, case, gcmd(line))
      for method in ('cmd_BOX_PAUSE_DRY', 'cmd_CONTINUE_PAUSE_DRY')
      for case, line in (('plain', 'X ADDR=1 NUM=2'), ('addr_missing', 'X NUM=2'))],

    # BOX_SET_AUTO_HUMIDITY_MODE: DryRunInfo humidity flags by choice, the bins by bit, then box_heater.json.
    *[prepared('cmd_BOX_SET_AUTO_HUMIDITY_MODE', case, gcmd('BOX_SET_AUTO_HUMIDITY_MODE ' + args))
      for case, args in (('choice1', 'ADDR=1 ENABLE=1 KEEP_DRY_BIN_CHOICE=1'), ('choice2_default', 'ADDR=1 ENABLE=1'),
                         ('choice3', 'ADDR=1 ENABLE=1 KEEP_DRY_BIN_CHOICE=3'),
                         ('choice0', 'ADDR=1 ENABLE=1 KEEP_DRY_BIN_CHOICE=0'),
                         ('choice_text', 'ADDR=1 ENABLE=1 KEEP_DRY_BIN_CHOICE=x'))],

    # has_flushing_sign: G2's test-and-delete of the flushing_sign file.
    lifecycle('has_flushing_sign', 'absent'),
    {**lifecycle('has_flushing_sign', 'present'), 'files': {**FILE_STATE, FLUSHING_SIGN: ''}},

    # find_objs (klippy:ready): load_ai, the BoxAction and BoxSave lookups, box:ready, heart_process, cut_pos_x check.
    lifecycle('find_objs', 'plain'),
    lifecycle('find_objs', 'cut_pos_above_pre_cal', state={'box_action.boxcfg.cut_pos_x': -4.0}),
    lifecycle('find_objs', 'cut_pos_below_stepper_min', state={'box_action.boxcfg.cut_pos_x': -20.0}),

    # error_clear: per error kind, the affected box to IDLE, then clear; cr_break errors go to cr_break_err_clear.
    *[retry('error_clear', case, error=error, save=save, stubs=('cr_break_err_clear',), script=script, **slots)
      for case, error, slots, save, script in (
          ('cr_break', 'cr_break_cut_err', {'vtnn': 'T1B'}, None, None),
          ('not_listed', 'other_err', {}, None, None),
          ('none', None, {}, None, None),
          ('cut_err_refill_flag', 'cut_err', {'tnn': 'T1B'}, {'material_auto_refill_flag': True}, None),
          ('retrude_addr', 'retrude_err', {'addr': 2}, None, None),
          ('retrude_addr_mode_failed', 'retrude_err', {'addr': 2}, None,
           {'box_action.communication_set_box_mode': False}),
          ('retrude_last', 'macro_retrude_err', {'last': 'T1A', 'addr': 2}, None, None),
          ('retrude_last_mode_failed', 'e_err_cut_err', {'last': 'T1A'}, None,
           {'box_action.communication_set_box_mode': False}),
          ('retrude_nothing', 'retrude_err', {}, None, None),
          ('box_extrude_tnn_None', 'box_extrude_err', {}, None, None),
          ('box_extrude', 'macro_extruder_extrude_err', {'tnn': 'T2B'}, None, None),
          ('box_extrude_mode_failed_ignored', 'box_extrude_err', {'tnn': 'T2B'}, None,
           {'box_action.communication_set_box_mode': False}),
          ('state_err_addr_None', 'state_err', {}, None, None),
          ('state_err', 'state_err', {'addr': 3}, None, None),
          ('filament_err', 'filament_err', {'tnn': 'T1C'}, {'box_filament_err': True}, None),
          ('filament_err_tnn_None', 'filament_err', {}, {'box_filament_err': True}, None),
          ('empty_print', 'empty_print', {'tnn': 'T3D'}, None, None),
          ('print_end_last', 'print_end_err', {'last': 'T2A', 'addr': 3}, None, None),
          ('print_end_last_mode_failed', 'print_end_err', {'last': 'T2A'}, None,
           {'box_action.communication_set_box_mode': False}),
          ('print_end_addr', 'print_end_err', {'addr': 3}, None, None),
          ('print_end_last_cmd', 'print_end_err', {}, {'last_cmd': 'T4A'}, None),
          ('print_end_nothing', 'print_end_err', {}, None, None),
          ('macro_extrusion_all', 'macro_extrusion_all_materials_err', {}, {'last_cmd': 'T1B'}, None),
          ('macro_extrusion_all_last_cmd_None', 'macro_extrusion_all_materials_err', {}, None, None))],

    # box_start_get_connect: never registered in 1.1.7.0; eight GET_BOX_STATE passes over the four boxes.
    lifecycle('box_start_get_connect', 'none_answers', 1.0),
    lifecycle('box_start_get_connect', 'box_1_answers', 1.0,
              script={'box_action.communication_get_box_state': lambda addr: addr == 1,
                      'box_action.check_connect': state_is_connect}),
    lifecycle('box_start_get_connect', 'already_connected', 1.0, setup=connect(1),
              script={'box_action.communication_get_box_state': lambda addr: addr == 1,
                      'box_action.check_connect': state_is_connect}),

    # get_connect_state (heart_process): newly online boxes from auto_addr_wrapper's table.
    lifecycle('get_connect_state', 'none_online', mb=table()),
    lifecycle('get_connect_state', 'box_1_new_cfs_pro', mb=table(b0=addr_manager(0, online=1, type=10, uniid=(7,)))),
    lifecycle('get_connect_state', 'box_1_preload_poweron', save={'preloading_en': True, 'preloading_poweron': True},
              mb=table(b0=addr_manager(0, online=1, type=1, uniid=(7,)))),
    lifecycle('get_connect_state', 'box_1_preload_sensor_filament', save={'preloading_poweron': True},
              script={'box_action.get_filament_sensor_detect': True},
              mb=table(b0=addr_manager(0, online=1, type=1, uniid=(7,)))),
    lifecycle('get_connect_state', 'box_2_reconnect_same_uuid', setup=tn_data(T2={'state': 'disconnect', 'uuid': [9]}),
              mb=table(b1=addr_manager(1, online=1, type=1, uniid=(9,)))),
    lifecycle('get_connect_state', 'box_2_reconnect_new_uuid', setup=tn_data(T2={'state': 'disconnect', 'uuid': [9]}),
              mb=table(b1=addr_manager(1, online=1, type=5, uniid=(8,)))),
    lifecycle('get_connect_state', 'mode_not_0', mb=table(b0=addr_manager(0, online=1, mode=1, type=1))),
    lifecycle('get_connect_state', 'already_connected', setup=connect(1),
              mb=table(b0=addr_manager(0, online=1, type=1))),

    # box_connect_state_check (heart_process): the top-level state from the boxes, runout sensor off while connected.
    lifecycle('box_connect_state_check', 'none_connected'),
    lifecycle('box_connect_state_check', 'none_connected_disabled', setup=tn_data(enable=0)),
    lifecycle('box_connect_state_check', 'connected_from_disconnect',
              setup=tn_data(state='disconnect', T1={'state': 'connect'})),
    lifecycle('box_connect_state_check', 'connected_from_None', setup=tn_data(T1={'state': 'connect'})),
    lifecycle('box_connect_state_check', 'connected_already', setup=tn_data(state='connect', T1={'state': 'connect'})),

    # box_start_get_rfid_and_remain_len: never registered in 1.1.7.0; RFID and remaining length of connected boxes.
    lifecycle('box_start_get_rfid_and_remain_len', 'box_2', 1.0, setup=connect(2)),

    # box_end (BOX_END from END_PRINT): cut if filament is at the extruder, retrude, park, forget the slot.
    lifecycle('box_end', 'disabled', setup=tn_data(enable=0), save={'last_cmd': 'T1B'}),
    lifecycle('box_end', 'last_None'),
    lifecycle('box_end', 'no_filament', save={'last_cmd': 'T1B'}),
    *[lifecycle('box_end', case, save={'last_cmd': 'T1B'},
                state={'box_action.remain_material': stub('remain_material', type='101001', color='0FF0000'),
                       **(state or {})},
                script={'box_action.get_filament_sensor_detect': True, **(script or {})})
      for case, state, script in (
          ('filament_cut', None, None),
          ('cut_failed', {'box_state.extrude_err': True}, {'box_action.move_to_cut': False}),
          ('retrude_failed', None, {'box_action.box_retrude_material': False}),
          ('ending_material', {'box_action.is_use_ending_material': True}, None),
          ('ending_material_failed', {'box_action.is_use_ending_material': True},
           {'box_action.is_use_ending_material_flush': False}),
          ('remain_unbound', {'box_action.remain_material': None}, None))],
    ending_end_to_end('ending_material_end_to_end', {'box_action.get_filament_sensor_detect': True}),
    ending_end_to_end('ending_material_end_to_end_no_filament'),

    # error_resume_process (BOX_ERROR_RESUME_PROCESS from RESUME): rerun the change for the resume slot.
    *[lifecycle('error_resume_process', case, setup=setup, stubs=('material_change_flush',),
                save={'resume_tnn': 'T1B', 'last_cmd': 'T1A', 'error': 'retrude_err', **(save or {})},
                state={'box_action.print_stats': stub('print_stats', state=print_state)}, script=script)
      for case, setup, print_state, save, script in (
          ('disabled', tn_data(enable=0), 'paused', None, None),
          ('not_paused', None, 'printing', None, None),
          ('no_resume_tnn', None, 'paused', {'resume_tnn': None}, None),
          ('filament_err_present', None, 'paused', {'error': 'filament_err'},
           {'box_action.get_filament_sensor_detect': True}),
          ('filament_present', None, 'paused', None, {'box_action.get_filament_sensor_detect': True}),
          ('success', None, 'paused', None, None),
          ('retrude_failed', None, 'paused', None, {'box_action.box_retrude_material': False}),
          ('extrude_failed', None, 'paused', None, {'box_action.box_extrude_material': False}),
          ('flush_failed', None, 'paused', None, {'material_change_flush': False}))],

    # The four one-line G-code wrappers.
    *[lifecycle(f'cmd_{method}', 'plain', gcmd('X'), stubs=(method,))
      for method in ('box_end', 'error_resume_process', 'Tnn_retry_process', 'error_clear')],

    # test_error (heart_process): in test mode, record empty_print and build the key847 error.
    *[lifecycle('test_error', case, setup=setup, save=save,
                state={'test': test, 'box_action.print_stats': stub('print_stats', state='printing')})
      for case, test, setup, save in (
          ('error_set', 'empty_print', None, {'error': 'cut_err'}),
          ('test_off', None, None, None),
          ('empty_print', 'empty_print', tn_data(filament_useup=0), {'last_cmd': 'T1B'}),
          ('resume_flag', 'empty_print', lambda wrapper: setattr(wrapper.box_state, 'resume_flag', True), None),
          ('move_z_set', 'empty_print', None, {'move_z': 0.5}))],

    # BOX_TEST_MAKE_ERROR: ERROR_INDEX 0 empty_print, 1 flush_err, 2 toggles box_action.test; else help.
    *[lifecycle('cmd_make_error', case, gcmd('BOX_TEST_MAKE_ERROR' + args), save=save,
                state={'box_action.print_stats': stub('print_stats', state='standby'), **(state or {})})
      for case, args, save, state in (
          ('missing', '', None, {'test': 'empty_print'}),
          ('index_3', ' ERROR_INDEX=3', None, None),
          ('negative', ' ERROR_INDEX=-1', None, None),
          ('empty_print', ' ERROR_INDEX=0', {'last_cmd': 'T1B'}, None),
          ('flush_err_no_slot', ' ERROR_INDEX=1', None, None),
          ('flush_err', ' ERROR_INDEX=1', {'last_cmd': 'T1B'}, None),
          ('extrude_timeout_on', ' ERROR_INDEX=2', None, None),
          ('extrude_timeout_off', ' ERROR_INDEX=2', None, {'box_action.test': True}))],

    # BOX_SHOW_ERROR.
    lifecycle('cmd_show_error', 'plain', gcmd('BOX_SHOW_ERROR'), save={'error': 'cut_err'}),

    # G-code handlers, first half.
    command('cmd_set_temp', 'plain', 'BOX_SET_TEMP'),
    command('cmd_set_temp', 'error_set', 'BOX_SET_TEMP', save={'error': 'cut_err'}),
    command('cmd_hall_test', 'plain', 'BOX_CUT_HALL_TEST'),
    command('cmd_box_retrude_material', 'plain', 'BOX_RETRUDE_MATERIAL'),
    command('cmd_box_retrude_material', 'failed', 'BOX_RETRUDE_MATERIAL',
            script={'box_action.box_retrude_material': False}),
    command('cmd_box_retrude_material', 'error_set', 'BOX_RETRUDE_MATERIAL', save={'error': 'cut_err'}),
    command('cmd_box_extrude_material', 'tnn_absent', 'BOX_EXTRUDE_MATERIAL'),
    command('cmd_box_extrude_material', 'tnn_known', 'BOX_EXTRUDE_MATERIAL TNN=T2C'),
    command('cmd_box_extrude_material', 'tnn_unknown', 'BOX_EXTRUDE_MATERIAL TNN=t2c'),
    command('cmd_box_extrude_material', 'failed', 'BOX_EXTRUDE_MATERIAL TNN=T2C',
            script={'box_action.box_extrude_material': False}),
    command('cmd_box_extrude_material', 'error_set', 'BOX_EXTRUDE_MATERIAL TNN=T2C', save={'error': 'cut_err'}),
    command('cmd_extruder_extrude', 'tnn_known', 'BOX_EXTRUDER_EXTRUDE TNN=T2C'),
    command('cmd_extruder_extrude', 'tnn_unknown', 'BOX_EXTRUDER_EXTRUDE TNN=T9Z'),
    command('cmd_extruder_extrude', 'error_set', 'BOX_EXTRUDER_EXTRUDE', save={'error': 'cut_err'}),
    command('cmd_first_power_on_preload', 'addrs_absent', 'BOX_FIRST_POWER_ON_PRELOAD'),
    command('cmd_first_power_on_preload', 'boxes_1_and_3', 'BOX_FIRST_POWER_ON_PRELOAD ADDRS=5',
            setup=sensors(T1=(3, 0), T3=(0, 0))),
    command('cmd_first_power_on_preload', 'addrs_text', 'BOX_FIRST_POWER_ON_PRELOAD ADDRS=x'),
    command('cmd_cut_state', 'plain', 'BOX_CUT_STATE'),
    command('cmd_send_data', 'defaults', 'BOX_SEND_DATA ADDR=1'),
    command('cmd_send_data', 'all_given', 'BOX_SEND_DATA CMD=4 ADDR=2 STATE=3 TIMEOUT=7 DATA=0102'),
    command('cmd_send_data', 'addr_out_of_range', 'BOX_SEND_DATA CMD=10 ADDR=9'),
    command('cmd_send_data', 'cmd_out_of_range', 'BOX_SEND_DATA CMD=40 ADDR=1'),
    command('cmd_communication_test', 'plain', 'BOX_COMMUNICATION_TEST ADDR=1 NUM=2'),
    command('cmd_communication_test', 'addr_missing', 'BOX_COMMUNICATION_TEST NUM=2'),
    command('cmd_get_version_sn', 'plain', 'BOX_GET_VERSION_SN ADDR=2'),
    command('cmd_get_version_sn', 'addr_out_of_range', 'BOX_GET_VERSION_SN ADDR=7'),
    command('cmd_get_hardware_status', 'plain', 'BOX_GET_HARDWARE_STATUS ADDR=2'),
    command('cmd_retrude_process', 'plain', 'BOX_RETRUDE_PROCESS ADDR=1 NUM=A TRIGGER=MATERIAL'),
    command('cmd_retrude_process', 'raw_absent', 'BOX_RETRUDE_PROCESS ADDR=1'),
    command('cmd_ctrl_connection_motor_action', 'plain', 'BOX_CTRL_CONNECTION_MOTOR_ACTION ADDR=1 ACTION=STOP'),
    command('cmd_set_box_mode', 'num_absent', 'BOX_SET_BOX_MODE ADDR=1 MODE=IDLE'),
    command('cmd_set_box_mode', 'num_given', 'BOX_SET_BOX_MODE ADDR=1 MODE=PRINT NUM=B'),
    command('cmd_get_remain_len', 'plain', 'BOX_GET_REMAIN_LEN ADDR=1 NUM=15'),
    command('cmd_get_remain_len', 'num_missing', 'BOX_GET_REMAIN_LEN ADDR=1'),
    command('cmd_get_box_state', 'plain', 'BOX_GET_BOX_STATE ADDR=3'),
    *[command('cmd_measuring_wheel', case, 'BOX_MEASURING_WHEEL ADDR=1' + args)
      for case, args in (('clean', ' ACTION=CLEAN'), ('get', ' ACTION=GET'), ('lower_case', ' ACTION=get'),
                         ('action_absent', ''))],
    command('cmd_move_to_safe_pos', 'plain', 'BOX_MOVE_TO_SAFE_POS'),
    command('cmd_blow', 'plain', 'BOX_BLOW'),
    command('cmd_restore_fan', 'plain', 'BOX_RESTORE_FAN'),
    command('cmd_retrude_material_with_tnn', 'tnn_known', 'BOX_RETRUDE_MATERIAL_WITH_TNN TNN=T2B',
            save={'last_cmd': 'T2B'}),
    command('cmd_retrude_material_with_tnn', 'filament_detected', 'BOX_RETRUDE_MATERIAL_WITH_TNN TNN=T2B',
            save={'last_cmd': 'T2B'}, script={'box_action.get_filament_sensor_detect': True}),
    command('cmd_retrude_material_with_tnn', 'tnn_absent', 'BOX_RETRUDE_MATERIAL_WITH_TNN', setup=connect(2),
            save={'last_cmd': 'T2B'}, script={'box_action.check_connect': state_is_connect}),
    command('cmd_retrude_material_with_tnn', 'tnn_unknown', 'BOX_RETRUDE_MATERIAL_WITH_TNN TNN=T9Z',
            save={'last_cmd': 'T2B'}),
    *[command('cmd_set_enable_auto_refill', case, 'BOX_ENABLE_AUTO_REFILL' + args)
      for case, args in (('absent', ''), ('zero', ' ENABLE=0'), ('text', ' ENABLE=x'))],
    command('cmd_box_start_print', 'none_connected', 'BOX_START_PRINT'),
    command('cmd_box_start_print', 'box_1_preloading', 'BOX_START_PRINT', setup=connect(1),
            save={'preloading_en': True}, script={'box_action.check_connect': state_is_connect}),
    command('cmd_box_start_print', 'power_loss_flag_cleared', 'BOX_START_PRINT',
            state={'box_state.need_update_power_loss_info': False}),
    *[command('cmd_box_enable_CFS_print', case, 'BOX_ENABLE_CFS_PRINT' + args)
      for case, args in (('disable', ' ENABLE=0'), ('enable', ' ENABLE=1'), ('out_of_range', ' ENABLE=5'),
                         ('missing', ''))],
    command('cmd_update_same_material_list', 'plain', 'BOX_UPDATE_SAME_MATERIAL_LIST'),
    command('cmd_get_gcode_used_tnn', 'plain', 'BOX_GET_GCODE_USED_TNN'),
    command('cmd_CR_BOX_PRE_OPT', 'disabled', 'CR_BOX_PRE_OPT', setup=tn_data(enable=0, state='connect')),
    command('cmd_CR_BOX_PRE_OPT', 'not_connected', 'CR_BOX_PRE_OPT'),
    *[command('cmd_CR_BOX_PRE_OPT', case, 'CR_BOX_PRE_OPT', setup=tn_data(state='connect'),
              state={'box_action.print_stats': stub('print_stats', state=print_state), **(state or {})}, script=script)
      for case, print_state, state, script in (
          ('printing', 'printing', None, None),
          ('standby', 'standby', None, None),
          ('ending_material', 'printing', {'box_action.is_use_ending_material': True}, None),
          ('ending_material_failed', 'printing', {'box_action.is_use_ending_material': True},
           {'box_action.is_use_ending_material_flush': False}))],
    command('cmd_CR_BOX_PRE_OPT', 'print_stats_unbound', 'CR_BOX_PRE_OPT', setup=tn_data(state='connect')),
    command('cmd_CR_BOX_CUT', 'nothing_loaded', 'CR_BOX_CUT'),
    command('cmd_CR_BOX_CUT', 'filament_detected', 'CR_BOX_CUT', script={'box_action.get_filament_sensor_detect': True}),
    command('cmd_CR_BOX_CUT', 'last_set', 'CR_BOX_CUT', save={'last_cmd': 'T1B'}),
    command('cmd_CR_BOX_CUT', 'cut_failed', 'CR_BOX_CUT', save={'last_cmd': 'T1B'},
            script={'box_action.break_move_to_cut': False}),
    command('cmd_CR_BOX_CUT', 'cut_failed_extrude_err', 'CR_BOX_CUT', save={'last_cmd': 'T1B'},
            state={'box_state.extrude_err': True}, script={'box_action.break_move_to_cut': False}),
    *[command('cmd_CR_BOX_FLUSH', case, 'CR_BOX_FLUSH' + args, save={'last_cmd_tmp': 'T1A'},
              stubs=('material_change_flush',), script=script)
      for case, args, script in (('plain', ' TNN=T1B', None),
                                 ('failed', ' TNN=T1B', {'material_change_flush': False}),
                                 ('tnn_None', ' TNN=None', None), ('tnn_empty', ' TNN=', None), ('tnn_missing', '', None))],
    command('cmd_CR_BOX_END_OPT_EXTRA', 'plain', 'CR_BOX_END_OPT_EXTRA'),

    # The board's [box] values where they change a G5 branch or emitted value (F008_CR0CN240319C13/box.cfg).
    flush_case('get_flush_len', 'board_need_clean_70', 'T1A', 'T1B', state='printing', slots=SAME,
               extra={'get_flush_length_from_gcode': stub('get_flush_length_from_gcode'),
                      'box_action.boxcfg.box_need_clean_length': 70},
               script={'get_flush_length_from_gcode': 165.0}),
    with_recorders(flush_case('flush_material', 'board_need_clean_70',
                              extra={'box_action.boxcfg.box_need_clean_length': 70}), *FLUSH),
    {**handler('cmd_show_flush_list', 'board_need_clean_70', 'BOX_SHOW_FLUSH_LIST FLUSH_LENGTH=170'),
     'state': {'box_action.boxcfg.box_need_clean_length': 70}},
    command('cmd_retrude_material_with_tnn', 'board_retrude', 'BOX_RETRUDE_MATERIAL_WITH_TNN TNN=T2B',
            save={'last_cmd': 'T2B'},
            state={'box_action.boxcfg.Tn_retrude': -10, 'box_action.boxcfg.Tn_retrude_velocity': (600,)},
            script={'box_action.get_filament_sensor_detect': True}),

    # G-code handlers, second half.
    command('cmd_cut_material', 'plain', 'BOX_CUT_MATERIAL'),
    command('cmd_cut_material', 'failed', 'BOX_CUT_MATERIAL', script={'box_action.cut_material': False}),
    command('cmd_cut_material', 'failed_extrude_err', 'BOX_CUT_MATERIAL', state={'box_state.extrude_err': True},
            script={'box_action.cut_material': False}),
    command('cmd_hall_zero', 'plain', 'BOX_CUT_HALL_ZERO'),
    command('cmd_box_mode_wait', 'plain', 'BOX_MODE_WAIT'),
    command('cmd_modify_Tnn_map', 'remap', 'BOX_MODIFY_TN T1A=T2B T1B=t2b T1C=T9Z'),
    command('cmd_modify_Tnn_map', 'nothing', 'BOX_MODIFY_TN'),
    *[command('cmd_modify_Tn_data', case, 'BOX_MODIFY_TN_DATA ' + args)
      for case, args in (('list_part', 'ADDR=1 NUM=B PART=color_value DATA=0FF0000'),
                         ('list_part_none', 'ADDR=1 NUM=B PART=color_value DATA=none'),
                         ('scalar_part', 'ADDR=2 PART=state DATA=connect'),
                         ('unknown_part', 'ADDR=1 PART=colour DATA=x'),
                         ('addr_out_of_range', 'ADDR=9 PART=state DATA=connect'))],
    command('cmd_modify_Tn_inner_data', 'filament_sensor', 'BOX_MODIFY_TN_INNER_DATA ADDR=1 NUM=A PART=filament_sensor DATA=3'),
    *[command('cmd_create_connect', case, 'BOX_CREATE_CONNECT ADDR=2',
              state={'box_action.print_stats': stub('print_stats', state=print_state)})
      for case, print_state in (('standby', 'standby'), ('printing', 'printing'))],
    command('cmd_extrude_process', 'version_0', 'BOX_EXTRUDE_PROCESS ADDR=1 NUM=A TRIGGER=MATERIAL'),
    command('cmd_extrude_process', 'version_1_stage', 'BOX_EXTRUDE_PROCESS ADDR=1 NUM=A STAGE=3',
            state={'box_action.boxcfg.version': 1}),
    command('cmd_extrude2_process', 'plain', 'BOX_EXTRUDE_2_PROCESS ADDR=1 NUM=A TRIGGER=MATERIAL'),
    *[command('cmd_get_filament_sensor_state', case, 'BOX_GET_FILAMENT_SENSOR_STATE ADDR=1' + args,
              setup=sensors(T1=(10, 4)))
      for case, args in (('material', ' POSITION=MATERIAL'), ('connections', ' POSITION=connections'),
                         ('position_absent', ''), ('position_unknown', ' POSITION=BUFFER'))],
    command('cmd_get_buffer_state', 'plain', 'BOX_GET_BUFFER_STATE ADDR=1'),
    command('cmd_get_rfid', 'plain', 'BOX_GET_RFID ADDR=1 NUM=15'),
    command('cmd_get_rfid', 'num_missing', 'BOX_GET_RFID ADDR=1'),
    command('cmd_get_box_mode', 'plain', 'BOX_GET_BOX_MODE ADDR=1'),
    *[command('cmd_set_pre_loading', case, 'BOX_SET_PRE_LOADING ' + args, setup=connect(1),
              script={'box_action.check_connect': state_is_connect})
      for case, args in (('open_power_on', 'ACTION=OPEN POWER_ON=ENABLE'),
                         ('close_power_off', 'ACTION=CLOSE POWER_ON=DISABLE'),
                         ('run', 'ACTION=RUN ADDR=2 NUM=3'), ('tight_addr_absent', 'ACTION=TIGHT'),
                         ('action_lower_case', 'ACTION=open POWER_ON=ENABLE'))],
    *[command('cmd_tighten_up_enable', case, 'BOX_TIGHTEN_UP_ENABLE ADDR=1' + args)
      for case, args in (('enable', ' ENABLE=ENABLE'), ('disable', ' ENABLE=DISABLE'),
                         ('lower_case', ' ENABLE=enable'), ('absent', ''))],
    *[command('cmd_nozzle_clean', case, 'BOX_NOZZLE_CLEAN' + args)
      for case, args in (('absent', ''), ('circle_0', ' CIRCLE=0'), ('out_of_range', ' CIRCLE=5'))],
    command('cmd_Tn_Extrude', 'plain', 'BOX_TN_EXTRUDE'),
    command('cmd_go_to_extrude_pos', 'plain', 'BOX_GO_TO_EXTRUDE_POS'),
    command('cmd_move_to_cut', 'plain', 'BOX_MOVE_TO_CUT'),
    command('cmd_move_to_cut', 'failed', 'BOX_MOVE_TO_CUT', state={'box_state.extrude_err': True},
            script={'box_action.move_to_cut': False}),
    command('cmd_save_fan', 'plain', 'BOX_SAVE_FAN'),
    command('cmd_show_Tnn_data', 'named_colours', 'BOX_SHOW_TNN_INNER_DATA',
            setup=colours('T1', '0FF1E1E', '#9CFF4F', 'FF1E1E0')),
    command('cmd_show_Tnn_data', 'colour_not_str', 'BOX_SHOW_TNN_INNER_DATA', setup=colours('T2', 5)),
    command('cmd_check_material_refill', 'plain', 'BOX_CHECK_MATERIAL_REFILL'),
    command('cmd_box_end_print', 'box_1_preloading', 'BOX_END_PRINT', setup=end_print_setup,
            save={'preloading_en': True, 'resume_tnn': 'T1B'}, state={'box_state.need_update_power_loss_info': False},
            script={'box_action.check_connect': state_is_connect}),
    command('cmd_box_end_print', 'none_connected', 'BOX_END_PRINT'),
    command('cmd_extrusion_all_materials', 'plain', 'BOX_EXTRUSION_ALL_MATERIALS', save={'last_cmd': 'T1B'}),
    command('cmd_extrusion_all_materials', 'failed', 'BOX_EXTRUSION_ALL_MATERIALS',
            save={'last_cmd': 'T1B', 'error': 'cut_err'}, script={'box_action.extrusion_all_materials': False}),
    command('cmd_power_loss_restore', 'plain', 'BOX_POWER_LOSS_RESTORE'),
    command('cmd_CR_BOX_PRE_OPT_EXTRA', 'plain', 'CR_BOX_PRE_OPT_EXTRA'),
    *[command('cmd_CR_BOX_RETRUDE', case, 'CR_BOX_RETRUDE' + args, save=save, script=script)
      for case, args, save, script in (
          ('length_loaded', ' LENGTH=5', {'last_cmd': 'T1B'}, None),
          ('length_not_loaded', ' LENGTH=5', None, None),
          ('full', '', {'last_cmd': 'T1B'}, None),
          ('full_failed', '', {'last_cmd': 'T1B'}, {'box_action.box_retrude_material': False}),
          ('length_text', ' LENGTH=x', {'last_cmd': 'T1B'}, None))],
    *[command('cmd_CR_BOX_EXTRUDE', case, 'CR_BOX_EXTRUDE' + args, script=script)
      for case, args, script in (
          ('sensor_true', ' TNN=T1C', {'box_action.get_filament_sensor_detect': True}),
          ('plain', ' TNN=T1C', None),
          ('extrude_failed', ' TNN=T1C', {'box_action.box_extrude_material': False}),
          ('tnn_unknown', ' TNN=T5A', None), ('tnn_missing', '', None))],
    *[command('cmd_CR_BOX_WASTE', case, 'CR_BOX_WASTE', state={'load_ai': load_ai})
      for case, load_ai in (
          ('no_load_ai', None),
          ('count_low', stub('load_ai', ai_switch=1, ai_waste_switch=1, t_command_count=0)),
          ('waste_off', stub('load_ai', ai_switch=1, ai_waste_switch=0, t_command_count=2)),
          ('runs', stub('load_ai', ai_switch=1, ai_waste_switch=1, t_command_count=2)))],
    command('cmd_CR_BOX_WASTE', 'detect_raises', 'CR_BOX_WASTE',
            state={'load_ai': stub('load_ai', ai_switch=1, ai_waste_switch=1, t_command_count=2)},
            script={'gcode.run_script_from_command': raise_on('LOAD_AI_DETECT_WASTE')}),
    *[command('cmd_CR_BOX_END_OPT', case, 'CR_BOX_END_OPT',
              state={'box_action.Tn_action_flag': True, 'box_state.need_update_power_loss_info': False,
                     'box_action.print_stats': stub('print_stats', state=print_state)})
      for case, print_state in (('printing', 'printing'), ('standby', 'standby'))],
]
