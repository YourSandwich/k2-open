# Scenarios for box_wrapper as its users call it: Creality's open extras, motor_control_wrapper and
# filament_rack_wrapper.
# Run: tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_consumers.py
#
# One scenario for each way in which a user reads or calls the module. Where the user's code is cheap to call it runs on
# an object made with object.__new__ and the attributes that code reads; elsewhere the probe evaluates the user's
# expression with its arguments.
# Moves are stub calls (G4's toolhead), and what other scenarios cover is only recorded.
import json
exec(open('/repo/tests/klipper/box_wrapper_common.py').read())

# The [box] section of the stock board file F008_CR0CN240319C13/box.cfg:11-42 without switch_pin, as G4 uses
# it: consumers run against the board's values; stepper_z's position_max is read by z_down.
BOARD_BOX = {'bus': 'serial485', 'filament_sensor': 'filament_sensor', 'pre_cut_pos_x': '10', 'pre_cut_pos_y': '200',
             'cut_pos_y': '200', 'Tn_retrude': '-10', 'Tn_retrude_velocity': '600', 'Tn_extrude_temp': '220',
             'Tn_extrude': '140', 'Tn_extrude_velocity': '360', 'buffer_empty_len': '30', 'clean_left_pos_x': '135',
             'clean_left_pos_y': '378', 'clean_right_pos_x': '160', 'clean_right_pos_y': '378',
             'clean_velocity': '12000', 'box_need_clean_length': '70', 'cut_velocity': '30000',
             'extrude_pos_x': '133', 'extrude_pos_y': '378', 'has_extrude_pos': '1', 'safe_pos_y': '345',
             'safe_pos_x': '225', 'clean_pos_left_x': '160', 'clean_pos_right_x': '170', 'clean_pos_middle_y': '374',
             'pre_cut_cal_pos_x': '-5', 'check_cut_pos_x_max': '-5.5', 'check_cut_pos_x_min': '-9.5', 'version': '1'}
BOX = dict(BOX, files=FILE_STATE, config=BOARD_BOX, sections={**BOX['sections'], 'stepper_z': {'position_max': '300'}})
STANDBY = {'box_action.print_stats': stub('print_stats', state='standby')}


def box_lookup(name, *default):
    return target() if name == 'box' else stub(name)


# a consumer's printer: lookup_object('box') is the wrapper under test
PRINTER = {'consumer_printer.lookup_object': box_lookup}


def toolhead(z=10.0):
    """box_action.toolhead as find_objs binds it (G4's fixture)."""
    return {'box_action.toolhead': stub('toolhead')}, {
        'toolhead.get_position': [100.0, 100.0, z, 0.0], 'toolhead.get_max_accel': 20000,
        'toolhead.get_max_accel_to_decel': 10000, 'toolhead.get_status': {'homed_axes': 'xyz'},
        'reactor.monotonic': 100.0, 'toolhead.extruder.get_heater': stub('heater', can_extrude=True)}


def recorders(**returns):
    """BoxAction methods replaced by recorders returning the given values (decoded in G3/G4)."""
    return {f'box_action.{m}': stub(m) for m in returns}, returns


def site(name, probe, state=None, script=None, files=None, motion=None):
    """A consumer site; motion: recorders for a toolhead-stub run, as G4's position methods use."""
    rec_state, rec_script = recorders(**(motion or {}))
    th_state, th_script = toolhead() if motion is not None else ({}, {})
    return dict(BOX, name=name, call=('probe', ()), state={**STANDBY, **th_state, **rec_state, 'probe': probe,
                                                            **(state or {})},
                script={**th_script, **rec_script, **PRINTER, **(script or {})}, files={**FILE_STATE, **(files or {})})


POSITION = dict(get_material_max_extrusion_speed=20.0, get_filament_sensor_detect=True, check_and_extrude=True,
                z_move=None)
CUT = {'box_action.remain_material': stub('remain_material', type='PLA'), 'box_action.cut.switch_pin': None,
       'box_action.cut.cut_present': False}
FLUSH_CALLEES = dict(go_to_extrude_pos=None, check_and_extrude=True, blow=None, nozzle_clean=None,
                     move_to_safe_pos=None)
FLUSH_STEP = dict(quickly_wait_heating=None, check_speed_and_extrude=True, check_and_extrude=True)


def saved(content):
    """tn_data.json overwritten after construction, as a power-loss restore finds it."""
    with open(TN_DATA, 'w') as f:
        f.write(content)


def lookup():
    box = target()
    return bool(box), box.box_state is box.box_action.box_state


def rail(section):
    def probe():
        import stepper
        rail = object.__new__(stepper.PrinterRail)
        rail.config = stub('rail_config')
        rail.position_min, rail.position_max = -10.0, 352.5
        return stepper.PrinterRail.get_range(rail)
    return site(f'stepper.PrinterRail.get_range/{section}', probe,
                script={'rail_config.get_name': section, 'rail_config.get_printer': lambda: stub('consumer_printer')})


def runout(case, enable):
    def probe():
        from extras import filament_switch_sensor
        helper = object.__new__(filament_switch_sensor.RunoutHelper)
        helper.printer, helper.gcode, helper.reactor = stub('consumer_printer'), stub('runout_gcode'), stub('reactor')
        helper.runout_pause, helper.runout_gcode, helper.event_delay = False, stub('runout_template'), 3.0
        return helper._runout_event_handler(0.0)
    return site(f'filament_switch_sensor.RunoutHelper._runout_event_handler/{case}', probe,
                state={'box_action.box_state.Tn_data': tn_data(enable=enable)},
                script={'runout_template.render': 'BOX_CHECK_MATERIAL_REFILL', 'reactor.monotonic': 0.0})


def cfs_enable(case, content=None):
    def probe():
        from extras import virtual_sdcard
        if content is not None:
            saved(content)
        sd = object.__new__(virtual_sdcard.VirtualSD)
        sd.printer = stub('consumer_printer')
        return target().box_state.tn_save_data_path, sd.check_cfs_enable()
    return site(f'virtual_sdcard.VirtualSD.check_cfs_enable/{case}', probe)


def power_loss_restore(case, content):
    """gcode_move.py:626-639: the saved enable decides whether the box flushes."""
    def probe():
        saved(content)
        box = stub('consumer_printer').lookup_object('box', None)
        if box:
            with open(box.box_state.tn_save_data_path, 'r') as f:
                box_enable = json.load(f).get('enable', -1)
            if box_enable == 0:
                return box.flush_material()
            return box_enable
    return site(f'gcode_move.cmd_CX_RESTORE_GCODE_STATE/{case}', probe, state=recorders(**FLUSH_CALLEES)[0],
                script=FLUSH_CALLEES)


def find_objs_lookup(name, *default):
    if name == 'box':
        return target()
    return stub(name, remain_material=stub('remain_material')) if name == 'filament_rack' else stub(name)


def load_ai_find_objs():
    from extras import load_ai
    ai = object.__new__(load_ai.LoadAI)
    ai.printer = stub('consumer_printer')
    ai.find_objs()
    return ai.box_action is target().box_action


MOTOR_REPLY = b'\xf7\x81\x05\x00\x2a\x01\x02\xcc'


def motor_send_data():
    result = target().box_action.motor_send_data(b'\x81', b'\x2a', 0.05, data=b'\x01', retries_en=False)
    return result, result[5:result[2] - 3 + 5] if result else None


def boxcfg_reads():
    cfg = target().box_action.boxcfg
    return (cfg.cut_pos_x, cfg.pre_cut_cal_pos_x, cfg.check_cut_pos_x_max, cfg.check_cut_pos_x_min, cfg.pre_cut_pos_y,
            cfg.Tn_extrude_velocity[0] * 0.8)


def cut_pos_x_write():
    target().box_action.boxcfg.cut_pos_x = -7.25
    return target().box_action.boxcfg.cut_pos_x


def material_reads(material_type):
    box_action = target().box_action
    return (box_action.get_material_target_max_temp(type=material_type),
            box_action.get_material_max_extrusion_speed(type=material_type))


def accel_saved_and_restored():
    box_save = target().box_action.box_save
    box_save.save_printer_accel(6000.0, 5000, 1 / 60)  # gcode_move.speed * 60, max_accel, speed_factor's default
    return box_save.restore_printer_accel()


def rack_flush_list():
    length = []
    target().box_action.cal_flush_list(260.83, length)
    return length


SCENARIOS = [
    site('consumers.lookup/truth_and_identity', lookup),
    rail('stepper_x'),
    rail('stepper_y'),
    runout('box_enabled', 1),
    runout('box_disabled', 0),
    cfs_enable('constructed'),
    cfs_enable('saved_enable_1', json.dumps({'enable': 1})),
    site('virtual_sdcard.cmd_SDCARD_PRINT_FILE/is_continue_print',
         lambda: setattr(stub('consumer_printer').lookup_object('box').box_state, 'is_continue_print', '1')),
    site('virtual_sdcard.need_update_power_loss_info/read',
         lambda: (target().box_state.need_update_power_loss_info,
                  target().box_state.need_update_power_loss_info == False)),
    site('homing.cmd_G28/flushing_sign_absent', lambda: target().has_flushing_sign()),
    site('homing.cmd_G28/flushing_sign_present', lambda: target().has_flushing_sign(), files={FLUSHING_SIGN: ''}),
    power_loss_restore('saved_enable_1', json.dumps({'enable': 1})),
    power_loss_restore('saved_enable_0', json.dumps({'enable': 0})),
    site('load_ai.LoadAI.find_objs/box_action', load_ai_find_objs),
    site('load_ai.go_to_extrude_pos/plain', lambda: target().box_action.go_to_extrude_pos(), state=CUT,
         motion=POSITION),
    site('motor_control_wrapper.motor_send_data/reply', motor_send_data,
         state={'box_action._serial': stub('serial')}, script={'serial.cmd_send_data_with_response': MOTOR_REPLY}),
    site('motor_control_wrapper.motor_send_data/no_reply', motor_send_data,
         state={'box_action._serial': stub('serial')}, script={'serial.cmd_send_data_with_response': None}),
    site('motor_control_wrapper.Tn_action_flag/read', lambda: target().box_action.Tn_action_flag is False),
    site('motor_control_wrapper.get_status/cut',
         lambda: (bool(target().box_action.cut.cut_present), target().box_action.boxcfg.cut_pos_x)),
    site('motor_control_wrapper.cut.state/plain', lambda: target().box_action.cut.state()),
    site('motor_control_wrapper.filament_present/after_find_objs',
         lambda: (target().box_action.find_objs(),
                  target().box_action.filament_switch_sensor.runout_helper.filament_present)[1],
         state={'box_action.printer': stub('consumer_printer')},
         script={'consumer_printer.lookup_object': find_objs_lookup}),
    site('motor_control_wrapper.boxcfg/reads', boxcfg_reads),
    site('motor_control_wrapper.boxcfg/cut_pos_x_write', cut_pos_x_write),
    site('motor_control_wrapper.box_save/accel', accel_saved_and_restored),
    site('motor_control_wrapper.material/type_known', lambda: material_reads('101001'),
         files={MATERIAL_DATABASE: shipped_material_database()}),
    site('motor_control_wrapper.material/type_None', lambda: material_reads(None),
         files={MATERIAL_DATABASE: shipped_material_database()}),
    site('motor_control_wrapper.box:handle_motor_extruder_error/handler',
         lambda: (target().box_state.e_err_set(), target().box_state.extrude_err)),
    site('print_stats.box:clear_box_color_count/handler', lambda: target().box_state.clear_color_count(),
         state={'box_action.box_state.Tn_data': tn_data(T1__change_color_num=['3', '-1', '2', '-1'])}),
    site('filament_rack_wrapper.get_flush_len/colours',
         lambda: target().box_action.get_flush_len([255, 0, 0], [0, 255, 0])),
    site('filament_rack_wrapper.cal_flush_list/length', rack_flush_list),
    site('filament_rack_wrapper.check_flush_temp_and_extrude/segment',
         lambda: target().box_action.check_flush_temp_and_extrude(90, 0, 220, 250, [288.0], max_temp_flush=True),
         motion=FLUSH_STEP),
    site('filament_rack_wrapper.check_flush_temp_and_extrude/last_segment',
         lambda: target().box_action.check_flush_temp_and_extrude(80.0, 3, 220, 220, [288.0], max_temp_flush=True),
         motion=FLUSH_STEP),
    site('filament_rack_wrapper.clear_e_err/after_error', lambda: target().box_state.clear_e_err(),
         state={'box_action.box_state.extrude_err': True}),
    site('filament_rack_wrapper.nozzle_clean/circle_false', lambda: target().box_action.nozzle_clean(circle=False),
         state=CUT, motion=POSITION),
    site('filament_rack_wrapper.nozzle_clean/plain', lambda: target().box_action.nozzle_clean(), state=CUT,
         motion=POSITION),
]
