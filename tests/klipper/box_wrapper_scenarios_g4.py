# Drive scenarios for box_wrapper, group 4: the CFS flows.
# Run against stock: tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_g4.py
import json, os
exec(open('/repo/tests/klipper/box_wrapper_common.py').read())

# The [box] section of the stock board file F008_CR0CN240319C13/box.cfg:11-42 without switch_pin (the
# cutter sensor); stepper_z's position_max is a scenario value, read at run time by z_down.
BOARD_BOX = {'bus': 'serial485', 'filament_sensor': 'filament_sensor', 'pre_cut_pos_x': '10', 'pre_cut_pos_y': '200',
             'cut_pos_y': '200', 'Tn_retrude': '-10', 'Tn_retrude_velocity': '600', 'Tn_extrude_temp': '220',
             'Tn_extrude': '140', 'Tn_extrude_velocity': '360', 'buffer_empty_len': '30', 'clean_left_pos_x': '135',
             'clean_left_pos_y': '378', 'clean_right_pos_x': '160', 'clean_right_pos_y': '378',
             'clean_velocity': '12000', 'box_need_clean_length': '70', 'cut_velocity': '30000',
             'extrude_pos_x': '133', 'extrude_pos_y': '378', 'has_extrude_pos': '1', 'safe_pos_y': '345',
             'safe_pos_x': '225', 'clean_pos_left_x': '160', 'clean_pos_right_x': '170', 'clean_pos_middle_y': '374',
             'pre_cut_cal_pos_x': '-5', 'check_cut_pos_x_max': '-5.5', 'check_cut_pos_x_min': '-9.5', 'version': '1'}
BOX = dict(BOX, files=FILE_STATE, config=BOARD_BOX,
           sections={**BOX['sections'], 'stepper_z': {'position_max': '300'}})
STANDBY = {'box_action.print_stats': stub('print_stats', state='standby')}


def toolhead(z, homed='xyz', can_extrude=True):
    """box_action.toolhead as find_objs binds it, at height z, with its scripted queries."""
    return {'box_action.toolhead': stub('toolhead')}, {
        'toolhead.get_position': [100.0, 100.0, z, 0.0], 'toolhead.get_max_accel': 5000,
        'toolhead.get_status': {'homed_axes': homed}, 'reactor.monotonic': 100.0,
        'toolhead.extruder.get_heater': stub('heater', can_extrude=can_extrude)}


def act(method, *args, name, z=10.0, homed='xyz', can_extrude=True, state=None, script=None, rec=None):
    """box_action.<method>(*args) on the toolhead stub; rec names BoxAction callees to record with their returns."""
    th_state, th_script = toolhead(z, homed, can_extrude)
    rec_state, rec_script = recorders(**(rec or {}))
    return dict(BOX, name=f'BoxAction.{method}/{name}', call=(f'box_action.{method}', args),
                state={**STANDBY, **th_state, **rec_state, **(state or {})},
                script={**th_script, **rec_script, **(script or {})})


CHECK = {'box_action.check_and_extrude': stub('check_and_extrude')}


def g0_fails(script):
    """run_script_from_command raising for G0 lines, as stock gcode_move does for an unhomed or out-of-range move."""
    if script.startswith('G0 Z'):
        raise Exception('Move out of range')


G0_FAILS = {'gcode.run_script_from_command': g0_fails}


def e_move_fails(script):
    """run_script_from_command raising for an extruder G0, the way a refused move raises."""
    if script.startswith('G0 E'):
        raise Exception('Move out of range')


def recorders(**returns):
    """BoxAction methods replaced by recorders returning the given values (decoded elsewhere)."""
    return ({f'box_action.{m}': stub(m) for m in returns}, returns)


def lookup(metadata=None):
    """printer.lookup_object with a virtual_sdcard holding gcode_metadata; every other name a stub."""
    return lambda name, *default: stub(name, gcode_metadata=metadata) if name == 'virtual_sdcard' else stub(name)


MULTICOLOR = lambda m: {'metadata': {'model_info': {'multicolor_method': m}}}
EXTRUDE_OK = dict(is_material_available=True, get_flush_velocity=([360, 360], [1]), get_flush_temp=(220, 230, 240),
                  quickly_wait_heating=None, go_to_extrude_pos=None, communication_set_box_mode=True,
                  communication_tighten_up_enable=True, communication_extrude_process=True,
                  extrude_process_auto_retry_process=True, enable_filament_sensor=None,
                  disable_filament_sensor=None, box_extrude_material_part=True, check_and_extrude=True,
                  nozzle_clean=None, update_filament_pos=None)


def extrude(name, z=10.0, y=360.0, stats='standby', metadata=None, can_extrude=True, last_cmd=None, remain_type=None,
            state=None, **changed):
    """box_extrude_material('T1A') with every callee outside the method recorded (EXTRUDE_OK, then changed)."""
    rec_state, rec_script = recorders(**{**EXTRUDE_OK, **changed})
    th_state, th_script = toolhead(z, can_extrude=can_extrude)
    return dict(BOX, name=f'BoxAction.box_extrude_material/{name}', call=('box_action.box_extrude_material', ('T1A',)),
                state={**th_state, **rec_state, 'box_action.print_stats': stub('print_stats', state=stats),
                       'box_action.box_save.last_cmd': last_cmd,
                       'box_action.remain_material': stub('remain_material', type=remain_type), **(state or {})},
                script={**th_script, 'toolhead.get_position': [100.0, y, z, 0.0], **rec_script,
                        'printer.lookup_object': lookup(metadata)})


T1_CONNECTED = {'box_action.box_state.Tn_data': tn_data(T1__state='connect', T3__state='connect')}



RETRUDE_OK = dict(get_filament_sensor_detect=False, quickly_wait_heating=None, communication_get_filament_sensor_state=True,
                  communication_set_box_mode=True, communication_retrude_process=True, Tn_Extrude=True,
                  retrude_process_clear_flag=None, box_retrude_material_filament_err_part=True,
                  get_flush_velocity=([360, 360], [1]), get_flush_temp=(220, 230, 240), make_material_loose=None)


def retrude(name, last_cmd='T1A', conn=0, mat=0, connected=('T1',), stats='standby', can_extrude=True, error=None,
            inner=None, **changed):
    """box_retrude_material() with outside callees recorded; box 1's sensor bits conn/mat in Tn_inner_data."""
    rec_state, rec_script = recorders(**{**RETRUDE_OK, **changed})
    th_state, th_script = toolhead(10.0, can_extrude=can_extrude)
    return dict(BOX, name=f'BoxAction.box_retrude_material/{name}', call=('box_action.box_retrude_material', ()),
                state={**th_state, **rec_state, 'box_action.print_stats': stub('print_stats', state=stats),
                       'box_action.box_save.last_cmd': last_cmd, 'box_action.box_save.error': error,
                       'box_action.box_state.Tn_data': tn_data(**{f'{b}__state': 'connect' for b in connected}),
                       'box_action.box_state.Tn_inner_data': tn_inner_data(T1__filament_sensor__connections=conn,
                                                                           T1__filament_sensor__material=mat,
                                                                           **(inner or {}))},
                script={**th_script, **rec_script})



def retrude_part(method, *args, name, last_cmd='T1A', mat=0, conn=0, stats='standby', state=None, script=None,
                 **returns):
    """A retrude helper with outside callees recorded and box 1's sensor bits in Tn_inner_data."""
    rec_state, rec_script = recorders(**returns)
    th_state, th_script = toolhead(10.0)
    return dict(BOX, name=f'BoxAction.{method}/{name}', call=(f'box_action.{method}', args),
                state={**th_state, **rec_state, 'box_action.print_stats': stub('print_stats', state=stats),
                       'box_action.box_save.last_cmd': last_cmd,
                       'box_action.box_state.Tn_inner_data': tn_inner_data(T1__filament_sensor__connections=conn,
                                                                           T1__filament_sensor__material=mat),
                       **(state or {})},
                script={**th_script, **rec_script, **(script or {})})


PART_CALLS = dict(communication_get_filament_sensor_state=True, communication_set_box_mode=True,
                  extrusion_all_materials=True, update_Tnn_map=None, retrude_process_clear_flag=None)
BREAK_CALLS = dict(communication_set_box_mode=True, communication_retrude_process=True, check_and_extrude=True)
TIGHTEN_CALLS = dict(communication_get_filament_sensor_state=True, communication_set_box_mode=True,
                     communication_tighten_up_enable=True)



def sensor_feed(conn=(), mat=()):
    """communication_get_filament_sensor_state that stores box 1's next scripted bits in Tn_inner_data, then returns True."""
    queues = {'CONNECTIONS': list(conn), 'MATERIAL': list(mat)}
    def feed(addr, pos):
        if queues[pos]:
            target().box_action.box_state.Tn_inner_data['T1']['filament_sensor'][pos.lower()] = queues[pos].pop(0)
        return True
    return feed


def e_rising(step):
    """toolhead.get_position with E advancing step mm on every call."""
    e = [0.0]
    def get_position():
        e[0] += step
        return [100.0, 100.0, 10.0, e[0]]
    return get_position


def tighten(name, conn, mat=(), stats='standby', vender='V', passes=8, heart=True):
    """filament_err_tighten_up_event for slot T1A with box 1's sensor bits scripted per query and E rising."""
    return retrude_part('filament_err_tighten_up_event', 0.0, name=name, stats=stats, **TIGHTEN_CALLS,
                        state={'box_action.box_state.Tn_data': tn_data(T1__vender__0=vender),
                               'box_action.heart_process_enable': [heart] * 4},
                        script={'communication_get_filament_sensor_state': sensor_feed(conn, mat),
                                'toolhead.get_position': e_rising(50.0), 'reactor.monotonic': 100.0,
                                'printer.is_shutdown': seq(*[False] * passes, True)})



CUT_CALLS = dict(get_material_max_extrusion_speed=20.0, get_filament_sensor_detect=True, check_and_extrude=True,
                 z_move=None)
SWITCH_PIN = '!nozzle_mcu:PB9'  # the board's [box] switch_pin (box.cfg:41)


def cutter(method, *args, name, homed='xyz', switch=None, present=False, can_extrude=True, state=None, script=None,
           **changed):
    """A cut or position method with outside callees recorded; the cutter sensor seeded on box_action.cut."""
    rec_state, rec_script = recorders(**{**CUT_CALLS, **changed})
    th_state, th_script = toolhead(10.0, homed=homed, can_extrude=can_extrude)
    return dict(BOX, name=f'BoxAction.{method}/{name}', call=(f'box_action.{method}', args),
                state={**STANDBY, **th_state, **rec_state, 'box_action.remain_material': stub('remain_material', type='PLA'),
                       'box_action.cut.switch_pin': switch, 'box_action.cut.cut_present': present, **(state or {})},
                script={**th_script, 'toolhead.get_max_accel': 20000, 'toolhead.get_max_accel_to_decel': 10000,
                        **rec_script, **(script or {})})


CUT_STATE = lambda *values: ({'box_action.cut.state': stub('cut.state')}, {'cut.state': seq(*values)})



def power_loss(method, name, content):
    """power_loss_restore/clean with tn_data.json set to content just before the call (None: removed)."""
    def probe():
        if content is None:
            os.remove(TN_DATA)
        else:
            with open(TN_DATA, 'w') as f:
                f.write(content)
        return getattr(target().box_action, method)()
    return dict(BOX, name=f'BoxAction.{method}/{name}', call=('probe', ()), state={**STANDBY, 'probe': probe})


SAVED_POWER_LOSS = json.dumps({'base_data': {}, 'enable': 1, 'last_cmd': 'T1B',
                               'tnn_map': {f'T{b}{s}': f'T{b}{s}' for b in range(1, 5) for s in 'ABCD'} | {'T1A': 'T2C'}})


def stage7(name, armed=True, tnn='T1A', script=None):
    """extrude_process_stage7 as the box:extrude_process_stage7 event runs it (stock filament_switch_sensor.py:118-121)."""
    return dict(BOX, name=f'BoxAction.extrude_process_stage7/{name}', call=('box_action.extrude_process_stage7', ()),
                state={**STANDBY, 'box_action.filament_sensor_enable': armed, 'box_action.extrude_tnn': tnn,
                       'box_action.communication_extrude_process': stub('communication_extrude_process')},
                script={'communication_extrude_process': True, **(script or {})})


def scrap(name, scrap_value, slots=('A',), stats='standby', move_z=0.0, last_err=None, via_callback=False):
    """check_preloading_scrap_slot(1, slots) with box 1's slot_rfid_scrap set; via_callback runs the 8 s closure."""
    call = (lambda: target().box_action.generate_check_preloading_scrap_slot_func(1, list(slots))(10.0)) if via_callback \
        else (lambda: target().box_action.check_preloading_scrap_slot(1, list(slots)))
    return dict(BOX, name=f'BoxAction.check_preloading_scrap_slot/{name}', call=('probe', ()),
                state={'box_action.print_stats': stub('print_stats', state=stats), 'box_action.box_save.move_z': move_z,
                       'box_action.box_save.last_err': last_err,
                       'box_action.box_state.Tn_data': tn_data(T1__slot_rfid_scrap=scrap_value), 'probe': call},
                script={**PAUSE})


KEY890 = '!! {"code":"key890", "msg":"rfid slot", "values": [1,1,3,[\'A\']]}'


def heater(target_temp, temp):
    """The extruder heater at temp; can_extrude as stock heaters.py:126 with the board's default min_extrude_temp 170."""
    return stub('heater', target_temp=target_temp, smoothed_temp=temp, can_extrude=temp >= 170)


def on_pause(n, action):
    """reactor.pause that runs action() on its n-th call, as a reactor event does while the caller sleeps."""
    calls = []

    def pause(waketime):
        calls.append(waketime)
        if len(calls) == n:
            action()
        return waketime
    return pause


def shut_down():
    target().box_action.is_shutdown = True


def wait_heating(name, temp, heaters, shutdown=False, pauses=None):
    """quickly_wait_heating(temp) with get_heater returning heaters in turn (one heater: always that one)."""
    script = {'toolhead.extruder.get_heater': seq(*heaters) if isinstance(heaters, tuple) else heaters}
    if pauses:
        script['reactor.pause'] = on_pause(pauses, shut_down)
    return act('quickly_wait_heating', temp, name=name, state={'box_action.is_shutdown': shutdown}, script=script)


def extrude_err_after(line):
    """run_script_from_command that sets box_state.extrude_err when line runs, as box:handle_motor_extruder_error does."""
    def run(script):
        if script == line:
            target().box_action.box_state.extrude_err = True
    return run


def box1_mode(value):
    target().box_action.box_state.Tn_data['T1']['mode'] = value


FAN0 = {'box_action.box_save.output_pin_fan0': stub('output_pin_fan0', last_value=0.5, scale=255.0)}
SENSOR = lambda present: {'box_action.filament_switch_sensor': stub(
    'filament_sensor', runout_helper=stub('runout_helper', filament_present=present))}
CONNECTED_1_2 = lambda addr: addr in (1, 2)


def wheel(readings=(), ok=True):
    """communication_measuring_wheel: stores the next reading as box 1's measuring_wheel, as a GET reply does."""
    readings = list(readings)

    def get(addr, action):
        if readings:
            target().box_action.box_state.Tn_data['T1']['measuring_wheel'] = readings.pop(0)
        return ok
    return get


TN_EXTRUDE_REC = dict(quickly_wait_heating=None, check_and_extrude=True, check_flush_temp_and_extrude=None, blow=None,
                      nozzle_clean=None, go_to_extrude_pos=None)


def tn_extrude(name, *args, readings=(), wheel_ok=True, state=None, **changed):
    """Tn_Extrude(*args) with its callees recorded; each measuring-wheel GET stores the next reading."""
    return act('Tn_Extrude', *args, name=name, state=state,
               rec=dict(TN_EXTRUDE_REC, communication_measuring_wheel=wheel(readings, wheel_ok), **changed))


def frames(**by_stage):
    """communication_extrude_process returning by_stage['s<stage>'] (True when not given)."""
    return lambda addr, num, stage=2, **kwargs: by_stage.get(f's{stage}', True)


def stage7_event(ret, state=None):
    """What extrude_process_stage7 leaves for the part when the sensor edge comes during the part's pause."""
    def fire():
        box_action = target().box_action
        box_action.extrude_process_stage7_ret = {'ret': ret, 'extrude_process_ret_state': state}
        box_action.extrude_process_stage7_flag = True
    return fire


def part(name, retry=(0, 0, 0, 0), s4=True, s5=True, ret_state=None, event=None, state=None, **changed):
    """box_extrude_material_part('T1A', retry) with its callees recorded; event fires during the first pause."""
    return act('box_extrude_material_part', 'T1A', list(retry), name=name,
               rec=dict(dict(communication_extrude_process=frames(s4=s4, s5=s5), get_filament_sensor_detect=True,
                             extrude_process_auto_retry_process='retried', box_extrude_material_stage8=True), **changed),
               state={'box_action.extrude_process_ret_state': ret_state, **(state or {})},
               script={'reactor.pause': on_pause(1, event)} if event else None)


RETRY_REC = dict(communication_set_box_mode=True, communication_retrude_process=True, communication_extrude_process=True,
                 make_material_loose=None, box_extrude_material_part='part', move_to_cut=True, go_to_extrude_pos=None,
                 box_retrude_material=True)


def auto_retry(name, kind, retry=(0, 0, 0, 0), **changed):
    """extrude_process_auto_retry_process('T1A', kind, retry) with its callees recorded."""
    return act('extrude_process_auto_retry_process', 'T1A', kind, list(retry), name=name, rec=dict(RETRY_REC, **changed))


def stage8(name, s7=True, ret_state=None, buffer=None, polls=None, state=None):
    """box_extrude_material_stage8('T1A'); polls, when given, are the buffer states the GET_BUFFER_STATE replies store."""
    poll = True
    if polls is not None:
        polls = list(polls)

        def poll(addr):
            target().box_action.box_state.Tn_inner_data['buffer'] = polls.pop(0)
            return True
    return act('box_extrude_material_stage8', 'T1A', name=name,
               rec=dict(communication_extrude_process=frames(s7=s7), communication_get_buffer_state=poll),
               state={'box_action.extrude_process_ret_state': ret_state,
                      'box_action.box_state.Tn_inner_data': tn_inner_data(buffer=buffer), **(state or {})})


PLA_WHITE = dict(T1__material_type__0='101001', T1__color_value__0='#ffffff', T1__material_type__1='101001',
                 T1__color_value__1='#ffffff')
SAME_WHITE = [['101001', '#FFFFFF', ['T1A', 'T1B', 'T2A'], 'PLA']]
SAME_LIST = {'box_action.box_state.update_same_material_list': stub('update_same_material_list')}


def refill(name, last_cmd='T1A', available=(), auto=1, groups=SAME_WHITE, **changed):
    """material_auto_refill(10.0) with T1A holding white PLA; available lists the slots reported loaded."""
    return act('material_auto_refill', 10.0, name=name, rec=dict(is_material_available=lambda tnn: tnn in available, **changed),
               state={**SAME_LIST, 'box_action.box_save.last_cmd': last_cmd,
                      'box_action.box_state.Tn_data': tn_data(auto_refill=auto, same_material=groups, **PLA_WHITE)},
               script={'update_same_material_list': None})


def refill_check(name, error=None, addr=None, filament_err=False, ending=False):
    """check_material_refill() with box_save's filament error state set."""
    return act('check_material_refill', name=name, rec=dict(communication_set_box_mode=True),
               state={'box_action.box_save.error': error, 'box_action.box_save.box_filament_err': filament_err,
                      'box_action.box_save.error_tnn': {'last_tnn': None, 'tnn': None, 'addr': addr, 'vtnn': None},
                      'box_action.is_use_ending_material': ending})


EXTRUSION_REC = dict(go_to_extrude_pos=None, check_and_extrude=True, blow=None, nozzle_clean=None, set_cool_temp=None,
                     communication_set_box_mode=True, quickly_wait_heating=None)
PRINTER_PARAM = lambda temp: {'printer.lookup_object': lambda name, *default: stub(name, variables={'hotend_temp': temp})
                              if name == 'gcode_macro PRINTER_PARAM' else stub(name)}


def extrusion(name, sensor=(True, False), stats='standby', last_cmd='T1A', macro=False, can_extrude=True, script=None,
              **changed):
    """extrusion_all_materials() with its callees recorded; sensor gives the extruder sensor reads in turn."""
    scenario = act('extrusion_all_materials', name=name, can_extrude=can_extrude, script=script,
                   rec=dict(EXTRUSION_REC, get_filament_sensor_detect=seq(*sensor) if isinstance(sensor, tuple) else sensor,
                            **changed),
                   state={'box_action.print_stats': stub('print_stats', state=stats), 'box_action.box_save.last_cmd': last_cmd})
    if macro:
        scenario['sections'] = {**BOX['sections'], 'gcode_macro PRINTER_PARAM': {}}
    return scenario


def used(name, addr, num, used_map, **save):
    """check_printing_used_material(addr, num) with the file's slots and the saved slot data given."""
    return act('check_printing_used_material', addr, num, name=name, rec=dict(get_gcode_used_tnn=used_map),
               state={'box_action.box_state.tn_save_data': tn_save_data(**save)})


def tnn_map(name, last_cmd='T1A', groups=SAME_WHITE, available=()):
    """update_Tnn_map() with T1A holding white PLA; available lists the slots reported loaded."""
    return act('update_Tnn_map', name=name, rec=dict(is_material_available=lambda tnn: tnn in available),
               state={'box_action.box_save.last_cmd': last_cmd,
                      'box_action.box_state.Tn_data': tn_data(same_material=groups, **PLA_WHITE)})


def ending(name, extruded=True, material=0, recode=None, last_cmd='T1A'):
    """is_use_ending_material_flush(**recode) after a filament error, with the extrusion recorded."""
    scenario = act('is_use_ending_material_flush', name=name,
                   rec=dict(extrusion_all_materials=extruded, communication_get_filament_sensor_state=True, update_Tnn_map=None),
                   state={**SAME_LIST, 'probe': lambda: target().box_action.is_use_ending_material_flush(**(recode or {})),
                          'box_action.box_save.last_cmd': last_cmd, 'box_action.box_save.error': 'filament_err',
                          'box_action.box_save.box_filament_err': True, 'box_action.is_use_ending_material': True,
                          'box_action.box_state.Tn_inner_data': tn_inner_data(T1__filament_sensor__material=material)},
                   script={'update_same_material_list': None})
    return dict(scenario, call=('probe', ()))


def xy_move_fails(script):
    """run_script_from_command raising for an XY G0, as stock kinematics refuse a move on an unhomed axis."""
    if script.startswith('G0 X'):
        raise Exception('Must home axis first')


SCENARIOS = [
    # z_move, z_down, z_restore: every writer of box_save.move_z outside error.__init__
    act('z_move', name='z_10', z=10.0),
    act('z_move', name='z_49_9', z=49.9),
    act('z_move', name='z_50', z=50.0),
    act('z_move', name='z_60', z=60.0),
    act('z_move', name='z_negative', z=-5.0),
    act('z_move', name='z_none', z=None),
    act('z_down', name='plain', state=CHECK),
    act('z_down', name='near_max', z=299.6, state=CHECK),
    act('z_down', name='at_max_minus_half', z=299.5, state=CHECK),
    act('z_down', name='z_not_homed', homed='xy', state=CHECK),
    act('z_down', name='cannot_extrude', can_extrude=False, state=CHECK),
    act('z_down', name='check_raises', state=CHECK, script={'check_and_extrude': raises(Exception('extrude'))}),
    act('z_down', name='first_check_false', state=CHECK, script={'check_and_extrude': seq(False, True)}),
    act('z_down', name='both_checks_false', state=CHECK, script={'check_and_extrude': False}),
    act('z_down', name='checks_none', state=CHECK, script={'check_and_extrude': None}),
    act('z_restore', name='after_down', state={'box_action.box_save.move_z': 0.5}),
    act('z_restore', name='after_move', state={'box_action.box_save.move_z': 40.0}),
    act('z_restore', name='nothing_saved'),
    act('z_move', name='g0_raises', script=G0_FAILS),
    act('z_down', name='g0_raises', state=CHECK, script=G0_FAILS),
    act('z_restore', name='g0_raises', state={'box_action.box_save.move_z': 40.0}, script=G0_FAILS),

    # box_extrude_material: each return and gate
    extrude('ok_standby_first_load'),
    extrude('ok_printing_after_t1b', stats='printing', last_cmd='T1B', remain_type='PLA'),
    extrude('ok_connected_boxes', state=T1_CONNECTED, last_cmd='T1B', remain_type='PLA'),
    extrude('below_safe_y', y=300.0, last_cmd='T1B', remain_type='PLA'),
    extrude('not_available', is_material_available=False),
    extrude('available_none', is_material_available=None, last_cmd='T1B', remain_type='PLA'),
    extrude('stage0_false_retry_true', communication_extrude_process=False, last_cmd='T1B', remain_type='PLA'),
    extrude('stage0_false_retry_false', communication_extrude_process=False, extrude_process_auto_retry_process=False,
            last_cmd='T1B', remain_type='PLA'),
    extrude('part_false', box_extrude_material_part=False, last_cmd='T1B', remain_type='PLA'),
    extrude('part_raises', box_extrude_material_part=raises(Exception('part')), last_cmd='T1B', remain_type='PLA'),
    extrude('print_mode_false', communication_set_box_mode=seq(True, False), last_cmd='T1B', remain_type='PLA'),
    extrude('metadata_method_0', metadata=MULTICOLOR(0), last_cmd='T1B', remain_type='PLA'),
    extrude('cannot_extrude', can_extrude=False, last_cmd='T1B', remain_type='PLA'),
    extrude('metadata_method_1_first_load', metadata=MULTICOLOR(1)),
    extrude('last_cmd_tmp', last_cmd=None, remain_type='PLA', state={'box_action.box_save.last_cmd_tmp': 'T2C'}),
    extrude('no_print_stats', state={'box_action.print_stats': None}),
    dict(extrude('unknown_tnn_printing', stats='printing'), call=('box_action.box_extrude_material', ('T9Z',))),

    # box_retrude_material: first the arms, by last_cmd and the box sensors
    retrude('known_slot_ok'),
    retrude('unknown_slot_none_loaded', last_cmd=None),
    retrude('unknown_slot_b_loaded', last_cmd=None, conn=0b0010, mat=0b0010),
    retrude('unknown_slot_b_conn_only', last_cmd=None, conn=0b0010, mat=0),
    retrude('unknown_slot_b_mat_only', last_cmd=None, conn=0, mat=0b0010),
    retrude('unknown_slot_two_loaded', last_cmd=None, conn=0b0101, mat=0b0101),
    retrude('unknown_slot_b_retrude_false', last_cmd=None, conn=0b0010, mat=0b0010, communication_retrude_process=False),
    # last_cmd None with filament in the extruder (sensor detects first)
    retrude('stuck_ok', last_cmd=None, conn=0b0010, mat=0b0010, get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('stuck_none_connected', last_cmd=None, conn=0, mat=0, get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('stuck_two_slots', last_cmd=None, conn=0b0011, mat=0b0011, get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('stuck_connections_only', last_cmd=None, conn=0b0010, mat=0,
            get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('stuck_one_loaded_one_connection', last_cmd=None, conn=0b0011, mat=0b0001,
            get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('stuck_state_err', last_cmd=None, conn=0b0010, mat=0b0010, error='state_err',
            get_filament_sensor_detect=seq(True, True, False, False, False)),
    retrude('stuck_buffer_false', last_cmd=None, conn=0b0010, mat=0b0010, communication_retrude_process=seq(False, True, True),
            get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('stuck_sensor_stays', last_cmd=None, conn=0b0010, mat=0b0010, get_filament_sensor_detect=True),
    retrude('stuck_cannot_extrude', last_cmd=None, conn=0b0010, mat=0b0010, can_extrude=False,
            get_filament_sensor_detect=seq(True, False, False, False, False)),
    # last_cmd set
    retrude('known_sensor_detects', get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('known_sensor_detects_state_err', error='state_err', get_filament_sensor_detect=seq(True, True, False, False)),
    retrude('known_filament_err_part_false', box_retrude_material_filament_err_part=False),
    retrude('known_material_false', communication_retrude_process=False),
    retrude('known_material_false_then_true', communication_retrude_process=seq(False, True)),
    retrude('known_sensor_after', get_filament_sensor_detect=seq(False, True)),
    retrude('known_printing', stats='printing'),
    # the failure arms
    retrude('stuck_buffer_false_state_err', last_cmd=None, conn=0b0010, mat=0b0010, error='state_err',
            communication_retrude_process=seq(False, True), get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_buffer_false_sensor', last_cmd=None, conn=0b0010, mat=0b0010, communication_retrude_process=seq(False, True),
            get_filament_sensor_detect=seq(True, True, False, False)),
    retrude('stuck_buffer_false_material_false', last_cmd=None, conn=0b0010, mat=0b0010,
            communication_retrude_process=False, get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_loop_extrude_false', last_cmd=None, conn=0b0010, mat=0b0010, Tn_Extrude=False,
            get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_loop_buffer_false', last_cmd=None, conn=0b0010, mat=0b0010,
            communication_retrude_process=seq(True, False, True, True), get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_loop_buffer_false_state_err', last_cmd=None, conn=0b0010, mat=0b0010, error='state_err',
            communication_retrude_process=seq(True, False, True, True), get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_loop_buffer_false_sensor', last_cmd=None, conn=0b0010, mat=0b0010,
            communication_retrude_process=seq(True, False, True, True), get_filament_sensor_detect=seq(True, True, False, False)),
    retrude('stuck_material_false', last_cmd=None, conn=0b0010, mat=0b0010,
            communication_retrude_process=seq(True, True, True, True, False), get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_material_false_sensor', last_cmd=None, conn=0b0010, mat=0b0010,
            communication_retrude_process=seq(True, True, True, True, False), get_filament_sensor_detect=seq(True, True, False)),
    retrude('known_part_none', box_retrude_material_filament_err_part=None),
    retrude('known_buffer_false', communication_retrude_process=seq(False, True, True), get_filament_sensor_detect=seq(True, False, False)),
    retrude('known_buffer_false_state_err', error='state_err', communication_retrude_process=seq(False, True, True),
            get_filament_sensor_detect=seq(True, False, False)),
    retrude('known_buffer_false_sensor', communication_retrude_process=seq(False, True, True),
            get_filament_sensor_detect=seq(True, True, False)),
    retrude('known_extrude_false', Tn_Extrude=False, get_filament_sensor_detect=seq(True, False, False)),
    retrude('known_loop_buffer_false', communication_retrude_process=seq(True, False, True, True),
            get_filament_sensor_detect=seq(True, False, False)),
    retrude('known_loop_buffer_false_sensor', communication_retrude_process=seq(True, False, True, True),
            get_filament_sensor_detect=seq(True, True, False)),
    retrude('stuck_buffer_false_slot_c_connections_only', last_cmd=None, conn=0b0110, mat=0b0010,
            communication_retrude_process=seq(False, True), get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_box1_empty_box3_loaded', last_cmd=None, conn=0, mat=0, connected=('T1', 'T3'),
            inner={'T3__filament_sensor__connections': 1, 'T3__filament_sensor__material': 1},
            get_filament_sensor_detect=seq(True, False, False, False)),
    retrude('stuck_none_connected_sensor', last_cmd=None, get_filament_sensor_detect=seq(True, True)),
    retrude('stuck_can_extrude_int', last_cmd=None, conn=0b0010, mat=0b0010, can_extrude=1,
            get_filament_sensor_detect=seq(True, False, False, False, False)),
    retrude('known_material_false_after_loop', communication_retrude_process=seq(True, True, True, True, False, False),
            get_filament_sensor_detect=seq(True, False, False)),

    # box_retrude_material_filament_err_part: slot A of box 1
    retrude_part('box_retrude_material_filament_err_part', name='slot_loaded', mat=0b0001, **PART_CALLS),
    retrude_part('box_retrude_material_filament_err_part', name='slot_empty', mat=0, **PART_CALLS),
    retrude_part('box_retrude_material_filament_err_part', name='slot_empty_all_materials_false', mat=0,
                 **{**PART_CALLS, 'extrusion_all_materials': False}),
    retrude_part('box_retrude_material_filament_err_part', name='no_last_cmd', last_cmd=None, **PART_CALLS),

    # break_box_extruder_retrude
    retrude_part('break_box_extruder_retrude', 50, name='ok', **BREAK_CALLS),
    retrude_part('break_box_extruder_retrude', 50, name='retrude_false', **{**BREAK_CALLS, 'communication_retrude_process': False}),
    retrude_part('break_box_extruder_retrude', 50, name='extrude_false', **{**BREAK_CALLS, 'check_and_extrude': False}),

    # filament_err_tighten_up_event (queued by send_data on FILAMENT_ERR)
    retrude_part('filament_err_tighten_up_event', 0.0, name='no_last_cmd', last_cmd=None, **TIGHTEN_CALLS),
    retrude_part('filament_err_tighten_up_event', 0.0, name='shutdown', **TIGHTEN_CALLS,
                 script={'printer.is_shutdown': True}),
    retrude_part('filament_err_tighten_up_event', 0.0, name='connection_clear', conn=0, **TIGHTEN_CALLS,
                 script={'printer.is_shutdown': seq(False, False, False, False, True), 'reactor.monotonic': 100.0}),
    retrude_part('filament_err_tighten_up_event', 0.0, name='connection_set_printing', conn=0b0001, stats='printing',
                 **TIGHTEN_CALLS, script={'printer.is_shutdown': seq(*[False] * 12, True), 'reactor.monotonic': 100.0}),
    retrude_part('filament_err_tighten_up_event', 0.0, name='connection_set_standby', conn=0b0001, mat=0b0001,
                 **TIGHTEN_CALLS, script={'printer.is_shutdown': seq(*[False] * 12, True), 'reactor.monotonic': 100.0}),
    tighten('released_printing', conn=(1, 0), stats='printing'),
    tighten('released_standby_loaded', conn=(1, 0), mat=(1,)),
    tighten('released_standby_empty', conn=(1, 0), mat=(0,)),
    tighten('released_standby_vender_none', conn=(1, 0), mat=(1,), vender='none'),
    tighten('released_printing_heart_off', conn=(1, 0), mat=(0, 1), stats='printing', heart=False),
    tighten('released_printing_loaded', conn=(1, 0), mat=(0, 1), stats='printing'),
    tighten('released_printing_loaded_vender_none', conn=(1, 0), mat=(1,), stats='printing', vender='none'),

    # move_to_cut: the G28 X Y site (homing tested on x only), the no-sensor and sensor arms
    cutter('move_to_cut', name='homed_no_filament', get_filament_sensor_detect=False),
    cutter('move_to_cut', name='x_unhomed_no_filament', homed='yz', get_filament_sensor_detect=False),
    cutter('move_to_cut', name='y_unhomed_no_filament', homed='xz', get_filament_sensor_detect=False),
    cutter('move_to_cut', name='nothing_homed_no_filament', homed='', get_filament_sensor_detect=False),
    cutter('move_to_cut', name='no_switch_pin'),
    cutter('move_to_cut', name='no_switch_pin_speed_unknown', get_material_max_extrusion_speed=None),
    cutter('move_to_cut', name='no_switch_pin_cannot_extrude', can_extrude=False),
    cutter('move_to_cut', name='no_switch_pin_no_extrude_pos', state={'box_action.boxcfg.has_extrude_pos': 0}),
    cutter('move_to_cut', name='no_switch_pin_retract_false', check_and_extrude=False),
    cutter('move_to_cut', name='switch_present', switch=SWITCH_PIN, present=True),
    cutter('move_to_cut', name='switch_absent_before', switch=SWITCH_PIN, present=False),
    cutter('move_to_cut', name='switch_cycles_fail', switch=SWITCH_PIN, state=CUT_STATE(True, False)[0],
           script=CUT_STATE(True, False)[1] | {'reactor.monotonic': 100.0}),
    cutter('move_to_cut', name='switch_cycles_fail_state_true', switch=SWITCH_PIN, state=CUT_STATE(True, True)[0],
           script=CUT_STATE(True, True)[1] | {'reactor.monotonic': 100.0}),
    cutter('move_to_cut', name='switch_first_retract_false', switch=SWITCH_PIN, present=True,
           check_and_extrude=seq(True, False)),
    cutter('move_to_cut', name='switch_push_false', switch=SWITCH_PIN, present=True, check_and_extrude=seq(True, True, False)),
    cutter('move_to_cut', name='switch_pull_false', switch=SWITCH_PIN, present=True,
           check_and_extrude=seq(True, True, True, False)),


    # go_to_extrude_pos: G28 X Y site, then the travel by Y against safe_pos_y (345)
    cutter('go_to_extrude_pos', name='homed_y_beyond_safe', script={'toolhead.get_position': [100.0, 360.0, 10.0, 0.0]}),
    cutter('go_to_extrude_pos', name='homed_y_within_safe', script={'toolhead.get_position': [100.0, 300.0, 10.0, 0.0]}),
    cutter('go_to_extrude_pos', name='x_unhomed', homed='yz'),
    cutter('go_to_extrude_pos', name='y_unhomed', homed='xz'),

    # break_move_to_cut: G28 X Y site, X-only cut strokes
    cutter('break_move_to_cut', name='homed_no_filament', get_filament_sensor_detect=False),
    cutter('break_move_to_cut', name='x_unhomed_no_filament', homed='yz', get_filament_sensor_detect=False),
    cutter('break_move_to_cut', name='y_unhomed_no_filament', homed='xz', get_filament_sensor_detect=False),
    cutter('break_move_to_cut', name='present', switch=SWITCH_PIN, present=True),
    cutter('break_move_to_cut', name='absent_before', switch=SWITCH_PIN, present=False),
    cutter('break_move_to_cut', name='cycles_fail', state=CUT_STATE(True, False)[0],
           script=CUT_STATE(True, False)[1] | {'reactor.monotonic': 100.0}),
    cutter('break_move_to_cut', name='first_retract_false', present=True, check_and_extrude=seq(False)),
    cutter('break_move_to_cut', name='push_false', present=True, check_and_extrude=seq(True, False)),
    cutter('break_move_to_cut', name='pull_false', present=True, check_and_extrude=seq(True, True, False)),
    cutter('break_move_to_cut', name='results_not_false', present=True, check_and_extrude=seq(0, None, 'pull')),
    cutter('break_move_to_cut', name='cold', present=True, can_extrude=False),

    # cut_hall_find_zero: G28 X Y site, then up to 50 X steps of 0.1 mm while the cutter reads detected
    cutter('cut_hall_find_zero', name='x_unhomed_released_at_once', homed='yz', state=CUT_STATE(False)[0],
           script=CUT_STATE(False)[1]),
    cutter('cut_hall_find_zero', name='y_unhomed_released_after_3', homed='xz', state=CUT_STATE(True, True, True, False)[0],
           script=CUT_STATE(True, True, True, False)[1]),
    cutter('cut_hall_find_zero', name='never_released', state=CUT_STATE(*[True] * 50)[0],
           script=CUT_STATE(*[True] * 50)[1]),


    # cut_hall_find_test, nozzle_clean (no homing tests)
    cutter('cut_hall_find_test', name='no_switch_pin'),
    cutter('cut_hall_find_test', name='present', switch=SWITCH_PIN, present=True),
    cutter('cut_hall_find_test', name='absent', switch=SWITCH_PIN, present=False),
    cutter('nozzle_clean', name='circle_y_beyond_safe', script={'toolhead.get_position': [100.0, 360.0, 10.0, 0.0]}),
    cutter('nozzle_clean', name='no_circle_y_within_safe', script={'toolhead.get_position': [100.0, 300.0, 10.0, 0.0]}),
    dict(cutter('nozzle_clean', name='no_circle'), call=('box_action.nozzle_clean', (), {'circle': False})),

    # power_loss_restore, power_loss_clean (tn_data.json written just before the call)
    power_loss('power_loss_restore', 'saved', SAVED_POWER_LOSS),
    power_loss('power_loss_restore', 'nothing_saved', json.dumps({'base_data': {}})),
    power_loss('power_loss_restore', 'enable_2', json.dumps({'enable': 2})),
    power_loss('power_loss_restore', 'null', 'null'),
    power_loss('power_loss_restore', 'corrupt', '{'),
    power_loss('power_loss_restore', 'missing', None),
    power_loss('power_loss_clean', 'saved', SAVED_POWER_LOSS),
    power_loss('power_loss_clean', 'nothing_saved', json.dumps({'base_data': {}})),
    power_loss('power_loss_clean', 'null', 'null'),
    power_loss('power_loss_clean', 'corrupt', '{'),
    power_loss('power_loss_clean', 'missing', None),
    # extrude_process_stage7: run on every filament-present edge of the toolhead filament sensor (a button callback)
    stage7('armed'),
    stage7('disarmed', armed=False),
    stage7('armed_no_tnn', tnn=None),
    stage7('armed_g0_raises', script={'gcode.run_script_from_command': e_move_fails}),
    # check_preloading_scrap_slot: key890 from a reactor callback
    scrap('scrap_hit', '3'),
    scrap('scrap_hit_printing_lifted', '3', stats='printing', move_z=0.5),
    scrap('scrap_hit_repeat', '3', stats='printing', last_err=KEY890),
    scrap('scrap_miss', '0x4'),
    scrap('scrap_none_text', 'None'),
    scrap('scrap_int', 2, slots=('B',)),
    scrap('no_slots', '3', slots=()),
    scrap('via_callback', '3', stats='printing', via_callback=True),
    # quickly_wait_heating: the wait loop has no bound; only is_shutdown or the band ends it
    wait_heating('in_band', 220, heater(220, 215)),
    wait_heating('heating', 220, (heater(220, 25), heater(220, 25), heater(220, 215), heater(220, 215))),
    wait_heating('cooling', 220, (heater(220, 300), heater(220, 300), heater(220, 229), heater(220, 229))),
    wait_heating('below_min_extrude_temp', 150, heater(150, 150), pauses=5),
    wait_heating('shut_down', 220, heater(220, 25), shutdown=True),
    # make_material_loose: XY moves with no homing test
    act('make_material_loose', name='board'),
    act('make_material_loose', name='xy_unhomed', homed='', script={'gcode.run_script_from_command': xy_move_fails}),
    # set_cool_temp: the print state picks the heater action
    act('set_cool_temp', name='paused_hot', state={'box_action.print_stats': stub('print_stats', state='paused')},
        script={'toolhead.extruder.get_heater': stub('heater', target_temp=220, min_extrude_temp=170)}),
    act('set_cool_temp', name='paused_cold', state={'box_action.print_stats': stub('print_stats', state='paused')},
        script={'toolhead.extruder.get_heater': stub('heater', target_temp=0, min_extrude_temp=170)}),
    act('set_cool_temp', name='printing', state={'box_action.print_stats': stub('print_stats', state='printing')}),
    act('set_cool_temp', name='standby'),
    # check_speed_and_extrude, check_and_extrude: one extruder move between G91 and G90, gated on extrude_err
    act('check_speed_and_extrude', 10, 360, name='ok'),
    act('check_speed_and_extrude', 10, 360, False, name='no_wait'),
    act('check_speed_and_extrude', 10, 360, name='err_at_entry', state={'box_action.box_state.extrude_err': True}),
    act('check_speed_and_extrude', 10, 360, name='err_after', script={'gcode.run_script_from_command': extrude_err_after('M400')}),
    act('check_speed_and_extrude', '10', 360, name='extrude_str'),
    act('check_and_extrude', -2, 360, name='ok'),
    act('check_and_extrude', -2, 360, False, name='no_wait'),
    act('check_and_extrude', -2, 360, name='err_at_entry', state={'box_action.box_state.extrude_err': True}),
    act('check_and_extrude', -2, 360, name='err_after', script={'gcode.run_script_from_command': extrude_err_after('M400')}),
    act('check_and_extrude', None, 360, name='extrude_none'),
    # check_flush_temp_and_extrude: the max-temperature flush runs in two portions with a velocity factor
    *[act('check_flush_temp_and_extrude', 50, index, 220, 250, [360], flag, name=name,
          rec=dict(quickly_wait_heating=None, check_speed_and_extrude=True, check_and_extrude=True))
      for name, index, flag in (('max_index_0', 0, True), ('max_index_2', 2, True), ('max_index_3', 3, True),
                                ('max_index_4', 4, True), ('plain_index_0', 0, False))],
    act('check_flush_temp_and_extrude', 50, 1, 220, 250, [360], True, name='first_portion_false',
        rec=dict(check_speed_and_extrude=False)),
    act('check_flush_temp_and_extrude', 50, 1, 220, 250, [360], name='plain_false',
        rec=dict(check_and_extrude=False)),
    # is_material_available: the slot's material bit after a sensor query
    *[act('is_material_available', tnn, name=name,
          state={'box_action.box_state.Tn_inner_data': tn_inner_data(T1__filament_sensor__material=bits)},
          rec=dict(communication_get_filament_sensor_state=True))
      for name, tnn, bits in (('bit_set', 'T1B', 2), ('bit_clear', 'T1B', 5), ('unknown_tnn', 'T9A', 15))],
    # check_same_box: dead in 1.1.7.0 (no caller)
    *[act('check_same_box', tnn, name=name, state={'box_action.box_save.last_cmd': last})
      for name, tnn, last in (('no_last', 'T2A', None), ('same_box', 'T2A', 'T2C'), ('other_box', 'T2A', 'T1A'),
                              ('last_empty', 'T2A', ''))],
    # blow: fan0 full for 5 s, then the saved value
    act('blow', name='plain', state=FAN0),
    act('blow', name='no_fan0'),
    # move_to_safe_pos: Y then X to the safe position, only with X and Y homed
    act('move_to_safe_pos', name='homed'),
    act('move_to_safe_pos', name='x_only', homed='xz'),
    # get_filament_sensor_detect, get_five_way_sensor_detect
    act('get_filament_sensor_detect', name='no_sensor'),
    act('get_filament_sensor_detect', name='present', state=SENSOR(1)),
    act('get_filament_sensor_detect', name='present_true', state=SENSOR(True)),
    act('get_filament_sensor_detect', name='absent', state=SENSOR(0)),
    *[act('get_five_way_sensor_detect', name=name,
          state={'box_action.box_state.Tn_inner_data': tn_inner_data(**inner)},
          rec=dict(check_connect=CONNECTED_1_2, communication_get_filament_sensor_state=True))
      for name, inner in (('box_2', {'T2__filament_sensor__connections': 4}),
                          ('box_3_not_connected', {'T3__filament_sensor__connections': 1}), ('none', {}))],
    # set_temp, cut_material
    act('set_temp', name='plain', rec=dict(quickly_wait_heating=None),
        state={'box_action.box_save.last_cmd': 'T1A', 'box_action.remain_material': stub('remain_material', type=None)}),
    *[act('cut_material', name=name, can_extrude=hot,
          rec=dict(go_to_extrude_pos=None, quickly_wait_heating=None, move_to_cut='cut'),
          state={**FAN0, 'box_action.box_save.last_cmd': 'T1A', 'box_action.remain_material': stub('remain_material', type=None)})
      for name, hot in (('hot', True), ('cold', False))],
    act('cut_hall_zero', name='plain', rec=dict(cut_hall_find_zero=False)),
    act('cut_hall_test', name='plain', rec=dict(cut_hall_find_test=False)),
    # update_filament_pos
    act('update_filament_pos', 'T2B', True, name='loaded'),
    act('update_filament_pos', 'T2B', None, name='cleared'),
    act('update_filament_pos', 'T0', True, name='short_tnn'),
    act('update_filament_pos', 'TXA', True, name='letter_box'),
    # use_ending_material_flag_clear, retrude_process_clear_flag
    act('use_ending_material_flag_clear', name='flag_clear'),
    act('use_ending_material_flag_clear', name='flag_set_filament_err',
        state={'box_action.is_use_ending_material': True, 'box_action.box_save.error': 'filament_err'}),
    act('use_ending_material_flag_clear', name='flag_set_other_err',
        state={'box_action.is_use_ending_material': True, 'box_action.box_save.error': 'cut_err'}),
    act('retrude_process_clear_flag', name='no_last'),
    act('retrude_process_clear_flag', name='last_set', state={'box_action.box_save.last_cmd': 'T2B'}),
    # get_box_mode_and_wait: waits while a connected box reports PRELOADING, at most 60 s per box
    *[act('get_box_mode_and_wait', name=name,
          rec=dict(check_connect=lambda addr: addr == 1, communication_get_box_state=True),
          state={'box_action.is_shutdown': False, 'box_action.box_state.Tn_data': tn_data(T1__mode=box_mode)}, script=pause)
      for name, box_mode, pause in (('idle', '0', None),
                                    ('preloading_then_idle', '1', {'reactor.pause': on_pause(2, lambda: box1_mode('0'))}),
                                    ('preloading_shutdown', '1', {'reactor.pause': on_pause(1, shut_down)}),
                                    ('preloading_stays', '1', None))],
    # extruder_extrude: clears filament_useup, never extrudes
    act('extruder_extrude', 'T1A', name='useup_set'),
    act('extruder_extrude', 'T1A', name='useup_clear', state={'box_action.box_state.Tn_data': tn_data(filament_useup=0)}),
    # material_flush
    *[act('material_flush', 50, [360], 220, name=name,
          rec=dict(Tn_Extrude=ret, move_to_safe_pos=None))
      for name, ret in (('extrude_false', False), ('extrude_true', True), ('extrude_none', None))],
    # filament_conflict_check
    *[act('filament_conflict_check', kind, name=name,
          rec=dict(get_filament_sensor_detect=extruder, get_five_way_sensor_detect=five_way))
      for name, kind, extruder, five_way in (('cfs_conflict', 'cfs', True, False), ('cfs_both', 'cfs', True, True),
                                             ('cfs_empty', 'cfs', False, False), ('cfs_extruder_1', 'cfs', 1, False),
                                             ('cfs_five_way_0', 'cfs', True, 0), ('rack_conflict', 'rack', False, True),
                                             ('rack_clear', 'rack', True, False), ('other', 'CFS', True, False))],
    # Tn_Extrude: heat, G91, then one of three extrusion paths; it never sends G90 itself
    tn_extrude('single_no_tnn', 140, (360,), 220),
    tn_extrude('single_no_tnn_false', 140, (360,), 220, check_and_extrude=False),
    tn_extrude('single_percent_one', 140, (360,), 220, None, [0.5]),
    tn_extrude('single_retract_tnn', -10, (600,), 220, None, None, 'T1A'),
    tn_extrude('measuring', 140, (360,), 220, 240, None, 'T1A', readings=(0.0, 80.0, 150.0)),
    tn_extrude('measuring_blocked', 140, (360,), 220, 240, None, 'T1A', readings=(0.0, 3.0, 6.0)),
    tn_extrude('measuring_wheel_false', 140, (360,), 220, 240, None, 'T1A', wheel_ok=False),
    tn_extrude('measuring_wheel_unread', 140, (360,), 220, 240, None, 'T1A'),
    tn_extrude('measuring_flush_false', 140, (360,), 220, 240, None, 'T1A', readings=(0.0,),
               check_flush_temp_and_extrude=False),
    tn_extrude('measuring_error_set', 140, (360,), 220, 240, None, 'T1A', readings=(0.0, 80.0),
               state={'box_action.box_save.error': 'cut_err'}),
    tn_extrude('multi_tnn', 140, (360, 300), 220, 240, [0.5, 0.5], 'T1A', readings=(0.0, 70.0, 140.0)),
    tn_extrude('multi_tnn_blocked', 140, (360, 300), 220, 240, [0.5, 0.5], 'T1A', readings=(0.0, 5.0)),
    tn_extrude('multi_tnn_wheel_false', 140, (360, 300), 220, 240, [0.5, 0.5], 'T1A', wheel_ok=False),
    tn_extrude('multi_no_tnn', 140, (360, 300), 220, 240, [0.5, 0.5]),
    tn_extrude('multi_no_tnn_false', 140, (360, 300), 220, 240, [0.5, 0.5], check_and_extrude=False),
    tn_extrude('percent_empty', 140, (360,), 220, None, []),
    tn_extrude('percent_empty_tnn', 140, (360,), 220, None, [], 'T1A', readings=(0.0,)),
    act('Tn_Extrude', 140, (360,), 220, name='single_extrude_err_real_check', rec=dict(quickly_wait_heating=None),
        state={'box_action.box_state.extrude_err': True}),
    # extrude_process_auto_retry_process: the four retry kinds; the part's value is returned as is
    auto_retry('connection', 'auto_retry_connection'),
    auto_retry('connection_idle_false', 'auto_retry_connection', communication_set_box_mode=False),
    auto_retry('connection_retrude_false', 'auto_retry_connection', communication_retrude_process=False),
    auto_retry('connection_extrude_false', 'auto_retry_connection', communication_extrude_process=False),
    auto_retry('sensor', 'auto_retry_filament_sensor'),
    auto_retry('sensor_second', 'auto_retry_filament_sensor_second', retry=(0, 1, 0, 0)),
    auto_retry('sensor_second_idle_false', 'auto_retry_filament_sensor_second', retry=(0, 1, 0, 0),
               communication_set_box_mode=False),
    auto_retry('gear', 'auto_retry_extruder_gear', retry=(0, 1, 1, 0)),
    auto_retry('gear_extrude_false', 'auto_retry_extruder_gear', communication_extrude_process=False),
    auto_retry('gear_cut_and_retrude_false', 'auto_retry_extruder_gear', move_to_cut=False, box_retrude_material=False),
    auto_retry('unknown_kind', 'auto_retry_other'),
    act('extrude_process_auto_retry_process', 'T1A', 'auto_retry_filament_sensor', (0, 0, 0, 0), name='retry_tuple',
        rec=RETRY_REC),
    # box_extrude_material_stage8: 9 mm pushes until the buffer leaves full
    stage8('buffer_none'),
    stage8('buffer_full_then_mid', buffer=1, polls=(1, 1, 0)),
    stage8('buffer_always_full', buffer=1, polls=(1,) * 6),
    stage8('err9_nudge_mid', s7=False, ret_state='EXTRUDE_ERR9', buffer=1, polls=(1, 0)),
    stage8('err9_nudges_full', s7=False, ret_state='EXTRUDE_ERR9', buffer=1, polls=(1,) * 5),
    stage8('state_err', s7=False, ret_state='STATE_ERR'),
    stage8('times_0', state={'box_action.boxcfg.extrude_material_times': 0}),
    act('box_extrude_material_stage8', 'T1A', name='len_for_box_float', rec=dict(send_data=True),
        state={'box_action.boxcfg.extrude_material_len_for_box': 3.0}),
    # box_extrude_material_part: stage 4, then up to 90 one-second passes with a stage-5 query every other pass;
    # the stage-7 result comes from the sensor event during a pause
    part('stage4_false', s4=False),
    part('stage7_ok_stage8_true', event=stage7_event(True)),
    part('stage8_false_gear', event=stage7_event(True), box_extrude_material_stage8=False),
    part('stage8_false_gear_used', retry=(0, 0, 0, 1), event=stage7_event(True), box_extrude_material_stage8=False),
    part('stage8_none', retry=(0, 0, 0, 1), event=stage7_event(True), box_extrude_material_stage8=None),
    part('stage7_false_err9', ret_state='EXTRUDE_ERR9', event=stage7_event(False)),
    part('stage7_false_err10', ret_state='OK', event=stage7_event(False, 'EXTRUDE_ERR10')),
    part('stage7_false_other', ret_state='OK', event=stage7_event(False, 'EXTRUDE_ERR1')),
    part('stage5_disconnect', s5=False, state={'box_action.box_state.Tn_data': tn_data(T1__state='disconnect'),
                                               'box_action.filament_sensor_enable': True,
                                               'box_action.extrude_process_stage7_flag': True}),
    part('stage5_err7', s5=False, ret_state='EXTRUDE_ERR7'),
    part('stage5_err6_first', s5=False, ret_state='EXTRUDE_ERR6'),
    part('stage5_err6_second', s5=False, ret_state='EXTRUDE_ERR6', retry=(0, 1, 0, 0)),
    part('stage5_err6_exhausted', s5=False, ret_state='EXTRUDE_ERR6', retry=(0, 1, 1, 0)),
    part('stage5_err6_after_gear', s5=False, ret_state='EXTRUDE_ERR6', retry=(0, 2, 0, 1), event=stage7_event(True)),
    part('stage5_err8_detected', s5=False, ret_state='EXTRUDE_ERR8', event=stage7_event(True)),
    part('stage5_err8_empty', s5=False, ret_state='EXTRUDE_ERR8', get_filament_sensor_detect=False),
    part('timeout'),
    # material_auto_refill: queued by check_material_refill; ends in a T-command run from the callback
    refill('off', auto=0),
    refill('no_last_cmd', last_cmd=None),
    refill('no_group', groups=[['101001', '#000000', ['T3A'], 'PLA']]),
    refill('next_later_slot', available=('T1B', 'T2A')),
    refill('wrap_to_first', last_cmd='T1B', available=('T1A',)),
    refill('none_available'),
    refill('next_is_last', available=('T1A',)),
    refill('last_group_wins', available=('T3A',),
           groups=[['101001', '#ffffff', ['T1A', 'T1B'], 'PLA'], ['101001', '#FFFFFF', ['T1A', 'T3A'], 'PLA']]),
    # check_material_refill
    refill_check('filament_err_no_addr', error='filament_err'),
    refill_check('filament_err_addr', error='filament_err', addr=1),
    refill_check('box_err_ending', filament_err=True, ending=True),
    refill_check('box_err_not_ending', filament_err=True),
    refill_check('nothing'),
    # extrusion_all_materials: 80 mm passes until one pass after the sensor clears, at most max_tube_length
    extrusion('sensor_drops'),
    extrusion('no_sensor_full_length', sensor=True),
    extrusion('extrude_false', check_and_extrude=False),
    extrusion('extrude_none', sensor=(False,), check_and_extrude=None),
    extrusion('database_speed', sensor=(False,), get_material_max_extrusion_speed=10.0),
    extrusion('fast', sensor=(False,), get_material_max_extrusion_speed=200.0),
    extrusion('speed_zero', sensor=(False,), get_material_max_extrusion_speed=0.0),
    extrusion('paused_macro', sensor=(False,), stats='paused', macro=True, script=PRINTER_PARAM(230)),
    extrusion('paused_macro_zero', sensor=(False,), stats='paused', macro=True, script=PRINTER_PARAM(0)),
    extrusion('cold', sensor=(False,), can_extrude=False),
    extrusion('no_last_cmd', sensor=(False,), last_cmd=None),
    # check_printing_used_material
    used('direct', 1, 'A', {'T1A': 'T1A'}),
    used('saved_match', 2, 'B', {'T1A': 'T1A'}, T1__material_type__0='101001', T1__color_value__0='#fff',
         T2__material_type__1='101001', T2__color_value__1='#fff'),
    used('saved_differ', 2, 'B', {'T1A': 'T1A'}, T1__material_type__0='101001', T2__material_type__1='101002'),
    used('never_saved', 2, 'B', {'T1A': 'T1A'}),
    used('unknown_skipped', 2, 'B', {'T1A': 'T1A'}, T1__material_type__0='unknown'),
    used('none_used', 2, 'B', {}),
    # get_gcode_used_tnn
    *[act('get_gcode_used_tnn', name=name, script={'printer.lookup_object': lookup(metadata)}, state=state)
      for name, metadata, state in (
          ('colours', {'metadata': {'default_filament_colour': ['#FFF', '', '#000']}}, None),
          ('remapped', {'metadata': {'default_filament_colour': ['#FFF']}}, {'box_action.box_state.Tnn_map': {'T1A': 'T2B'}}),
          ('key_missing', {'metadata': {}}, None),
          ('empty', {'metadata': {'default_filament_colour': []}}, None),
          ('no_file', None, None),
          ('seventeen', {'metadata': {'default_filament_colour': [''] * 16 + ['#FFF']}}, None))],
    # update_Tnn_map: only the group's first slot is ever tried
    tnn_map('first_available', available=('T1A',)),
    tnn_map('first_empty_later_loaded', available=('T1B', 'T2A')),
    tnn_map('one_entry', available=('T1A',), groups=[['101001', '#ffffff', ['T1A'], 'PLA']]),
    tnn_map('no_group', groups=[]),
    tnn_map('no_last_cmd', last_cmd=None),
    # is_use_ending_material_flush
    ending('slot_empty'),
    ending('slot_loaded', material=1),
    ending('extrusion_false', extruded=False, recode={'err': 'filament_err'}),
    ending('extrusion_false_no_keywords', extruded=False),
    ending('no_last_cmd', last_cmd=None),
]
