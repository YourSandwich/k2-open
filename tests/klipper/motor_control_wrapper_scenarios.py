# Drive scenarios for motor_control_wrapper (tests/harness/drive.py documents the format).
# Run against stock: tests/harness/run.sh tests/harness/drive.py motor_control_wrapper stock tests/klipper/motor_control_wrapper_scenarios.py
import configparser, shlex, struct
import configfile, gcode
from extras import auto_addr_wrapper


def gcmd(line):
    """A stock GCodeCommand for an extended command line, its parameters parsed as
    gcode.py:494-499 does for registered commands, traced as gcmd."""
    command, _, args = line.partition(' ')
    params = {k.upper(): v for k, v in (arg.split('=', 1) for arg in shlex.split(args))}
    return stub('gcmd', gcode.GCodeCommand(stub('gcode'), command, line, params, False))


# Stock's own auto_addr object: data_pack and its CRC need no instance state.
AUTO = object.__new__(auto_addr_wrapper.AutoAddrWrapper)
AUTO_ADDR = stub('auto_addr', AUTO)
LOOKUP = {'auto_addr': AUTO_ADDR}


def frame(addr, cmd, *data, state=0):
    """A motor board's reply as the 485 transport hands it back: f7 addr len state cmd data.. crc,
    the CRC over len..data as auto_addr_wrapper.py:298-313 computes it."""
    body = [len(data) + 3, state, cmd, *data]
    return bytes([0xf7, addr, *body, AUTO.crc8_cal(body, len(body))])

# The stock board's required values: motor_control.cfg:9 and printer.cfg:67, :80 of
# config/F008_CR0CN240319C13 (motor_control_wrapper.surface.md, Commands).
MC = dict(cls='Motor_Control', section='motor_control', config={'switch': '1'},
          sections={'stepper_x': {'position_min': '-10'}, 'stepper_y': {'position_min': '-6.2'}},
          script={'printer.lookup_object': lambda name, *a: LOOKUP.get(name) or stub(name)})


# The extruder transport: nozzle_mcu's transparent_send query. The firmware answered the
# boot-time broadcast with an empty transparent_response;
# a missing answer raises printer.command_error with key294 after 60 s (mcu.py:493-524, 1004-1007).
RESPONSE_EMPTY = {'oid': 3, 'read': b'', '#name': 'transparent_response',
                  '#sent_time': 100.0, '#receive_time': 100.012}
TIMEOUT = gcode.CommandError('{"code": "key294", "msg": "ExtruderRetryAsyncCommand Timeout on wait '
                             'for \'3\' response", "values":["3"]}')
E = dict(MC, state={'oid': 3}, script={**MC['script'],
                                       'mcu nozzle_mcu.lookup_query_command': stub('cmd_transparent_send'),
                                       'cmd_transparent_send.send': RESPONSE_EMPTY})


def transparent(label, line, **script):
    return dict(E, name=f'Motor_Control.transparent_send_gcmd/{label}',
                call=('transparent_send_gcmd', (gcmd(line),)), script={**E['script'], **script})


# Box state as box_wrapper's own init leaves it (box_wrapper.init.txt: cut_present False,
# boxcfg.cut_pos_x -6.5, the compiled default); -7.40 is a value a unit's
# calibration saved. Scenarios are named after the variant they use.
def box_action(cut_present=False, cut_pos_x=-6.5):
    return stub('box.box_action', cut=stub('cut', cut_present=cut_present),
                boxcfg=stub('boxcfg', cut_pos_x=cut_pos_x))


def command(method, label, line, reply=None):
    """A G-code handler on motors 1-4: box's motor_send_data answers with reply (None: no answer)."""
    return dict(MC, name=f'Motor_Control.{method}/{label}', call=(method, (gcmd(line),)),
                script={**MC['script'], 'box.box_action.motor_send_data': reply})


def stock_motor_control():
    """[motor_control] of the stock board's file, parsed as configfile.py:273-274 parses it."""
    fileconfig = configparser.RawConfigParser(strict=False, inline_comment_prefixes=(';', '#'))
    fileconfig.read('/usr/share/klipper/config/F008_CR0CN240319C13/motor_control.cfg')
    return dict(fileconfig['motor_control'])


BOARD = dict(MC, config=stock_motor_control())
BOARD_X = dict(MC, config={**stock_motor_control(), 'motor_closed_loop': 'x'})
FORMATS = {'float': 'f', 'uint16_t': '<H', 'int16_t': '<h', 'uint32_t': '>I', 'int32_t': '>I'}


def motor_board(read=lambda value: value, write_ok=True, lose_first=False, data_len=None):
    """Motor x on the bus, answering from the module's own parameter table: a read (02 <id>) gets
    read(configured value) packed by the parameter's type, a write (01 <id> <value>) is echoed or
    gets no answer, the update (03) gets status 1. ids 9, 10 and 25 have no configured value: 1."""
    sent = []

    def answer(addr, cmd, timeout, data=b'', retries_en=True):
        sent.append(data)
        if lose_first and len(sent) == 1:
            return None
        if data[:1] == b'\x03':
            return frame(addr[0], cmd[0], 1)
        param = next(p for p in target().motor_params_table['x'].values() if p.value_id == data[1])
        if data[:1] == b'\x01':
            return frame(addr[0], cmd[0], *data[2:]) if write_ok else None
        value = read(param.value if param.value is not None else 1.0 if param.value_type == 'float' else 1)
        packed = struct.pack(FORMATS[param.value_type], value)
        return frame(addr[0], cmd[0], *packed[:data_len])
    return answer


def verify(label, **board):
    return dict(BOARD_X, name=f'Motor_Control.verify_sys_param/{label}', call=('verify_sys_param', ()),
                script={**MC['script'], 'box.box_action.motor_send_data': motor_board(**board)})


def init_config(**options):
    """A config for re-running __init__, built as drive.py's make_config builds it, with the
    stepper sections __init__ reads (the board values of MC)."""
    fileconfig = configparser.RawConfigParser()
    fileconfig.read_dict({**MC['sections'], 'motor_control': {'switch': '1', **options}})
    return stub('config', configfile.ConfigWrapper(stub('printer'), fileconfig, {}, 'motor_control'))


def modifi_webhook(table):
    """webhooks.register_endpoint that calls the motor_param_modifi_data handler once, as a
    request would, with _param_modifi_data set to table."""
    def register(path, callback, *args):
        if path == 'motor_param_modifi_data':
            target()._param_modifi_data = table
            callback(stub('web_request'))
    return register


def protection(label, cur_obj, reply, state='standby', is_extruder=False, **attrs):
    """check_protection_code with the objects it looks up. run_script_from_command resets the
    pause_resume flags the way the stock macros do when they finish (gcode_macro.py:217-226);
    create_gcode_command builds a stock GCodeCommand (gcode.py:445-446)."""
    lookups = {**LOOKUP, 'print_stats': stub('print_stats', state=state),
               'pause_resume': stub('pause_resume', motor_cancel_print_start=False, pause_start=False)}

    def run_script(script):
        if script == 'MOTOR_CANCEL_PRINT':
            lookups['pause_resume'].motor_cancel_print_start = False
        elif script == 'PAUSE':
            lookups['pause_resume'].pause_start = False
    reply_key = 'cmd_transparent_send.send' if str(cur_obj) == '5' else 'box.box_action.motor_send_data'
    return dict(MC, name=f'Motor_Control.check_protection_code/{label}',
                call=('check_protection_code', (cur_obj, is_extruder)),
                state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send'), **attrs},
                script={**MC['script'], 'printer.lookup_object': lambda name, *a: lookups.get(name) or stub(name),
                        'gcode.create_gcode_command': lambda command, line, params:
                            stub('gcmd', gcode.GCodeCommand(stub('gcode'), command, line, params, False)),
                        'gcode.run_script_from_command': run_script, 'reactor.monotonic': 100.0,
                        'pins.setup_pin().get_mcu().estimated_print_time': lambda systime: systime - 90.0,
                        'box.box_action.motor_send_data': None, 'cmd_transparent_send.send': RESPONSE_EMPTY,
                        reply_key: reply})


def status_reply(addr, error=0, warning=0):
    """A protection reply: 4 bytes of error bits, then 4 bytes of warning bits, little-endian."""
    return frame(addr, 0x0c, *error.to_bytes(4, 'little'), *warning.to_bytes(4, 'little'))


STOCK_LOOP = ['x', 'y', 'z', 'z1', 'e']   # motor_control.cfg:12


def bus(errors=None, extruder_error=0, answer=True):
    """Box's motor_send_data and the nozzle's transparent_send for the protection query: each
    motor answers its own status, errors[addr] the error bits (none: no answer at all)."""
    errors = errors or {}
    return {'box.box_action.motor_send_data':
                lambda addr, cmd, timeout, data=b'', retries_en=True:
                    status_reply(addr[0], error=errors.get(addr[0], 0)) if answer else None,
            'cmd_transparent_send.send': {**RESPONSE_EMPTY, 'read': status_reply(0x81, error=extruder_error)}
                if answer else RESPONSE_EMPTY}


def checked(method, label, line, loop=STOCK_LOOP, **bus_args):
    lookups = {**LOOKUP, 'print_stats': stub('print_stats', state='standby')}
    return dict(MC, name=f'Motor_Control.{method}/{label}', call=(method, (gcmd(line),)),
                state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send'), 'motor_closed_loop': loop},
                script={**MC['script'], 'printer.lookup_object': lambda name, *a: lookups.get(name) or stub(name),
                        'reactor.monotonic': 100.0, **bus(**bus_args)})


def ready(label, base, answer, levels=None, stuck=None):
    """set_motor_pin (klippy:ready) with stock-shaped collaborators: the stepper_z oid the live log
    shows (11), query_gpio_status reading back what a working board would (each pin's first read
    after set_motor_pin_dir gives its configured level, later reads 0, after set_motor_pin_normal
    has driven it low; levels overrides the first read, stuck: pin -> level read every time),
    printer.command_error as klippy's
    gcode.CommandError, and the bus answering through answer(addr, cmd, data)."""
    pins = {}
    for k, v in base['config'].items():
        if k.endswith(('_dir', '_step')):
            pin, level = v.split(',')
            pins[pin.lstrip('!')] = int(level)
    pins.update(levels or {})
    read = set()

    def gpio(args):
        level = (stuck or {}).get(args[1], 0 if args[1] in read else pins.get(args[1], 0))
        read.add(args[1])
        return {'oid': args[0], 'status': level}
    toolhead = stub('toolhead', kin=stub('kin', rails=[None, None, stub('rail', steppers=[stub('stepper', _oid=11)])]))
    lookups = {**LOOKUP, 'toolhead': toolhead, 'print_stats': stub('print_stats', state='standby')}
    return dict(base, name=f'Motor_Control.set_motor_pin/{label}', call=('set_motor_pin', ()),
                state={'oid': 3, 'printer.command_error': gcode.CommandError},
                script={**MC['script'], 'printer.lookup_object': lambda name, *a: lookups.get(name) or stub(name),
                        'gcode.create_gcode_command': lambda command, line, params:
                            stub('gcmd', gcode.GCodeCommand(stub('gcode'), command, line, params, False)),
                        'reactor.monotonic': 100.0,
                        'mcu.lookup_query_command().send': gpio,
                        'box.box_action.motor_send_data': lambda addr, cmd, timeout, data=b'', retries_en=True:
                            answer(addr[0], cmd[0], data),
                        'mcu nozzle_mcu.lookup_query_command': stub('cmd_transparent_send'),
                        'cmd_transparent_send.send': RESPONSE_EMPTY})


def x_answers(addr, cmd, data):
    """Motor x on the bus: its address read (0e 02) and the status-style commands answer, the
    parameter reads (06 02 <id>) answer from the table; the other addresses are silent."""
    if addr != 0x81:
        return None
    if cmd == 0x06 and data[:1] == b'\x02':
        return motor_board()(bytes([addr]), bytes([cmd]), TIMEOUT_MAX_S, data)
    return frame(addr, cmd, 0x81 if cmd == 0x0e else 0x01)


TIMEOUT_MAX_S = 3600


def on_board(method, label, args, **script):
    """A method on the stock board's config, the toolhead carrying the stepper_z oid of the live log
    (11) and query_gpio_status answering 0."""
    toolhead = stub('toolhead', kin=stub('kin', rails=[None, None, stub('rail', steppers=[stub('stepper', _oid=11)])]))
    lookups = {**LOOKUP, 'toolhead': toolhead}
    return dict(BOARD, name=f'Motor_Control.{method}/{label}', call=(method, args),
                state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
                script={**MC['script'], 'printer.lookup_object': lambda name, *a: lookups.get(name) or stub(name),
                        'mcu.lookup_query_command().send': lambda args: {'oid': args[0], 'status': 0},
                        'reactor.monotonic': 100.0, **script})


def printer_scene(state='printing', z=10.0, speed=10.0, box=True, tn_busy=False, material='PLA', shutdown=(False,),
                  e_error=0):
    """The objects the extruder retry paths look up, with stock-board values: Z range -10..360 and
    max_accel 30000 (F008_CR0CN240319C13/printer.cfg), box's compiled Tn_extrude_velocity (360,)
    (box_wrapper.init.txt), a PLA spool, a 220 C target."""
    toolhead = stub('toolhead', kin=stub('kin', limits=[(-10.0, 352.5), (-6.2, 400.0), (-10.0, 360.0)]))
    box_action = stub('box.box_action', Tn_action_flag=tn_busy, box_save=stub('box_save'),
                      boxcfg=stub('boxcfg', Tn_extrude_velocity=(360,)))
    lookups = {**LOOKUP, 'toolhead': toolhead, 'print_stats': stub('print_stats', state=state),
               'pause_resume': stub('pause_resume', pause_start=False, motor_cancel_print_start=False),
               'extruder': stub('extruder', heater=stub('heater', target_temp=220.0)),
               'gcode_move': stub('gcode_move', speed=50.0, speed_factor=1.0),
               'filament_rack': stub('filament_rack', remain_material=stub('remain_material', type=material))}
    if box:
        lookups['box'] = stub('box', box_action=box_action)
    return {'printer.lookup_object': lambda name, *default: lookups.get(name, default[0] if default else stub(name)),
            'toolhead.get_position': [100.0, 150.0, z, 500.0], 'toolhead.get_max_accel': 30000.0,
            'box.box_action.get_material_target_max_temp': 250, 'box.box_action.get_material_max_extrusion_speed': speed,
            'printer.is_shutdown': seq(*shutdown), 'reactor.monotonic': 100.0,
            'pins.setup_pin().get_mcu().estimated_print_time': lambda systime: systime - 90.0,
            'cmd_transparent_send.send': {**RESPONSE_EMPTY, 'read': status_reply(0x81, error=e_error)},
            'box.box_action.motor_send_data': lambda addr, cmd, timeout, data=b'', retries_en=True: status_reply(addr[0])}


def stall(method, label, args, attrs=None, **scene):
    return dict(MC, name=f'Motor_Control.{method}/{label}', call=(method, args),
                state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send'), 'toolhead': stub('toolhead'),
                       **(attrs or {})},
                script={**MC['script'], **printer_scene(**scene)})


def handler(method, rows):
    """G-code handlers on motors 1-4: each row is (label, command line, box's reply)."""
    return [dict(MC, name=f'Motor_Control.{method}/{label}', call=(method, (gcmd(line),)),
                 state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
                 script={**MC['script'], 'box.box_action.motor_send_data': reply, 'reactor.monotonic': 100.0,
                         'cmd_transparent_send.send': RESPONSE_EMPTY})
            for label, line, reply in rows]


ELEC_OK = (0x01, *struct.pack('<f', 12.5), *struct.pack('<i', 1024))
VERSION = (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12)


def cut_check(label, cutter_x=-7.0, homed='xyz', filament=False, cutter=True, replies=None):
    """MOTOR_CHECK_CUT_POS (gcode_macro.cfg:797) on box's compiled values (box_wrapper.init.txt:
    pre_cut_cal_pos_x -5, check_cut_pos_x_max -5, check_cut_pos_x_min -10, pre_cut_pos_y 0,
    cut_pos_x -6.5). The toolhead stand-in moves to each manual_move target; once wait_moves ends
    with X at or past the cutter, cut_state is set, as the X stall button does through
    check_protection_code during the check (S check_protection_code/x_cut_pos_check). The stall
    mode commands are echoed unless replies (a list, one per frame) says otherwise."""
    position = [100.0, 150.0, 10.0, 0.0]
    gcode_move = stub('gcode_move', last_position=position)

    def manual_move(coord, speed):
        position[:] = [p if c is None else c for c, p in zip(coord, position)]

    def wait_moves():
        if position[0] <= cutter_x and target().is_check_cut_pos_start:
            target().cut_state = True
    answers = iter(replies or [])

    def stall_mode(addr, cmd, timeout, data=b'', retries_en=True):
        return next(answers, None) if replies is not None else frame(addr[0], cmd[0], *data)
    box_action = stub('box.box_action', filament_switch_sensor=stub('filament_switch_sensor',
                      runout_helper=stub('runout_helper', filament_present=filament)),
                      cut=stub('cut', state=lambda: cutter),
                      boxcfg=stub('boxcfg', pre_cut_cal_pos_x=-5, check_cut_pos_x_max=-5, check_cut_pos_x_min=-10,
                                  pre_cut_pos_y=0, cut_pos_x=-6.5))
    lookups = {**LOOKUP, 'gcode_move': gcode_move, 'box': stub('box', box_action=box_action)}
    return dict(MC, name=f'Motor_Control.motor_check_cut_pos/{label}', call=('motor_check_cut_pos', (gcmd('MOTOR_CHECK_CUT_POS'),)),
                state={'toolhead': stub('toolhead'), 'box_action': box_action},
                script={**MC['script'], 'printer.lookup_object': lambda name, *a: lookups.get(name) or stub(name),
                        'toolhead.get_status': {'homed_axes': homed}, 'toolhead.manual_move': manual_move,
                        'toolhead.wait_moves': wait_moves, 'toolhead.get_max_accel': 30000.0,
                        'toolhead.get_max_accel_to_decel': 15000.0, 'reactor.monotonic': 100.0,
                        'box.box_action.motor_send_data': stall_mode})


DETAIL = struct.pack('<I8BfHfiiffffffffi', 4, *range(1, 9), 1.25, 1, 0.5, 100, 99, 1.5, 2.5, 3.5,
                     0.1, 0.2, 24.0, 41.5, 0.01, 7)          # err_code 4: peak overcurrent


def samples(n):
    return bytes([n]) + struct.pack('<' + 'ffff' * n, *[float(i) for i in range(4 * n)])


def webhook(method, label, params, replies):
    """A webhook: web_request.get(key, default) answers params; box answers by command byte
    (replies: cmd -> data bytes; missing: no answer)."""
    return dict(MC, name=f'Motor_Control.{method}/{label}', call=(method, (stub('web_request'),)),
                script={**MC['script'], 'web_request.get': lambda key, default=None: params.get(key, default),
                        'box.box_action.motor_send_data': lambda addr, cmd, timeout, data=b'', retries_en=True:
                            frame(addr[0], cmd[0], *replies[cmd[0]]) if cmd[0] in replies else None})


def extruder(method, rows):
    """A G-code handler with EXTRUDER set: the nozzle MCU forwards the motor's reply frame in
    transparent_response.read (rows: label, command line, read bytes or a raised error)."""
    return [dict(MC, name=f'Motor_Control.{method}/extruder_{label}', call=(method, (gcmd(line),)),
                 state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send'), 'motor_e_stall': 'nozzle_mcu:PB12'},
                 script={**MC['script'], 'reactor.monotonic': 100.0,
                         'cmd_transparent_send.send': read if callable(read) else {**RESPONSE_EMPTY, 'read': read}})
            for label, line, read in rows]


def validate(method, *lines):
    return [dict(MC, name=f'Motor_Control.{method}/{label}', call=(method, (gcmd(line),)))
            for label, line in lines]


def validate_raises(method, getter):
    """The except arm: stock gcode.py's get/get_int return None on parse and range errors
    (gcode.py:97-117), so only a raising getter reaches it; CommandError is what they raise."""
    error = gcode.CommandError('{"code":"key251", "msg":"Error on \'MOTOR_GET\': missing X", "values":[]}')
    return dict(MC, name=f'Motor_Control.{method}/getter_raises', call=(method, (gcmd('MOTOR_GET'),)),
                script={**MC['script'], f'gcmd.{getter}': raises(error)})


class Text(str):
    """A str subclass, for value_type's exact str test."""


class Real(float):
    """A float subclass, for tolerance's conversion."""


def flash_param(**kwargs):
    """A MotorFlashParam's attributes as {name: (type name, value)}. The class is local to motor_init,
    so the type of a motor_params_table entry is the only way to it: this pins the annotation checks,
    not a stock call path (the table never passes tolerance or a non-literal value_type)."""
    entry = next(iter(next(iter(target().motor_params_table.values())).values()))
    return {k: (type(v).__name__, v) for k, v in vars(type(entry)(**kwargs)).items()}


def flash_param_args(label, **kwargs):
    return dict(BOARD, name=f'Motor_Control.motor_init.MotorFlashParam.__init__/{label}', state={'flash_param': flash_param},
                call=('flash_param', (), {'value': 518, 'value_type': 'uint16_t', 'value_id': 0, **kwargs}))


def eval_probe(expr):
    """motor_init with x's kp option set to expr, which init_system_params passes to eval(str(..))
    (line 945); returns what it stored. The config is untraced, so the record shows only the
    method calls. Which names the expression can see is what these scenarios pin."""
    fileconfig = configparser.RawConfigParser()
    fileconfig.read_dict({**MC['sections'],
                          'motor_control': {**BOARD_X['config'], 'x_controller_pos_loop_pid_param_kp': expr}})
    target().motor_init(configfile.ConfigWrapper(stub('printer'), fileconfig, {}, 'motor_control'))
    value = target().motor_params_table['x']['controller_pos_loop_pid_param_kp'].value
    return type(value).__name__, value


def eval_names(label, expr):
    return dict(BOARD_X, name=f'Motor_Control.motor_init/eval_{label}', state={'eval_probe': eval_probe},
                call=('eval_probe', (expr,)))


SCENARIOS = [
    dict(MC, name='Motor_Control.bytes_to_int/int', call=('bytes_to_int', (b'\x01\x02',))),
    dict(MC, name='Motor_Control.bytes_to_int/data_obj', call=('bytes_to_int', (b'\x01\x02', True))),
    dict(MC, name='Motor_Control.bytes_to_int/empty', call=('bytes_to_int', (b'',))),
    dict(MC, name='Motor_Control.bytes_to_int/empty_data_obj', call=('bytes_to_int', (b'', True))),
    # Arguments as the extruder commands build them: bytes_to_int of Motor_Addr['5'],
    # Motor_cmd['reboot'] and a one-byte data object.
    dict(MC, name='Motor_Control.data_pack/reboot_e', call=('data_pack', (0x85, 0x01, [0x00]))),
    dict(MC, name='Motor_Control.data_pack/no_data', call=('data_pack', (0x85, 0x08, []))),
    dict(MC, name='Motor_Control.data_pack/multi_byte', call=('data_pack', (0x85, 0x06, [0x02, 0x0e, 0x00, 0x01]))),
    *validate('validate_num_params', ('missing', 'MOTOR_REBOOT'), ('0', 'MOTOR_REBOOT NUM=0'),
              ('1', 'MOTOR_REBOOT NUM=1'), ('9', 'MOTOR_REBOOT NUM=9'), ('10', 'MOTOR_REBOOT NUM=10'),
              ('11', 'MOTOR_REBOOT NUM=11'), ('negative', 'MOTOR_REBOOT NUM=-1'),
              ('not_int', 'MOTOR_REBOOT NUM=x')),
    *validate('validate_data_params', ('missing', 'MOTOR_GET NUM=1'), ('0', 'MOTOR_GET NUM=1 DATA=0'),
              ('15', 'MOTOR_GET NUM=1 DATA=15'), ('16', 'MOTOR_GET NUM=1 DATA=16'),
              ('not_int', 'MOTOR_GET NUM=1 DATA=x')),
    *validate('validate_id_params', ('missing', 'MOTOR_SYS_PARAM NUM=1 DATA=1'),
              ('0', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=0'), ('511', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=511'),
              ('512', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=512'), ('513', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=513'),
              ('not_int', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=x')),
    *validate('validate_param_type_params', ('missing', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14'),
              ('float', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS_TYPE=float'),
              ('uint16_t', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS_TYPE=uint16_t'),
              ('int32_t', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS_TYPE=int32_t'),
              ('upper_case', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS_TYPE=FLOAT'),
              ('unknown', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS_TYPE=double')),
    *validate('validate_param', ('missing', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14'),
              ('value', 'MOTOR_SYS_PARAM NUM=1 DATA=1 ID=14 PARAMS=1.4')),
    validate_raises('validate_num_params', 'get_int'),
    validate_raises('validate_data_params', 'get_int'),
    validate_raises('validate_id_params', 'get_int'),
    validate_raises('validate_param_type_params', 'get'),
    validate_raises('validate_param', 'get'),
    transparent('frame', 'TRANSPARENT_SEND DATA=f785040001004d'),
    transparent('no_data', 'TRANSPARENT_SEND'),
    transparent('not_hex', 'TRANSPARENT_SEND DATA=zz'),
    transparent('timeout', 'TRANSPARENT_SEND DATA=f785040001004d', **{'cmd_transparent_send.send': raises(TIMEOUT)}),
    dict(MC, name='Motor_Control.get_status/stock_default', state={'box_action': box_action()},
         call=('get_status', (1000.0,))),
    dict(MC, name='Motor_Control.get_status/owner_save_config', state={'box_action': box_action(False, -7.40)},
         call=('get_status', (1000.0,))),
    dict(MC, name='Motor_Control.get_status/cut_present_stock_default',
         state={'box_action': box_action(True), 'is_ready': True}, call=('get_status', (1000.0,))),
    dict(MC, name='Motor_Control.motor_config_params_init/no_closed_loop', call=('motor_config_params_init', ())),
    # motor_control.cfg:12 of the stock board lists x, y, z, z1, e
    dict(MC, name='Motor_Control.motor_config_params_init/stock_closed_loop',
         state={'motor_closed_loop': ['x', 'y', 'z', 'z1', 'e']}, call=('motor_config_params_init', ())),
    dict(MC, name='Motor_Control.stats/default', call=('stats', (1000.0,))),
    dict(MC, name='Motor_Control.stats/params_not_init', state={'overcurrent_switch': 1},
         call=('stats', (1000.0,))),
    # gcode.run_script stands in for the MOTOR_GET ... EXTRUDER=1 handler, which stores the reply
    # as a float in _stats_motor_get_value (S motor_get/extruder_id_fdb).
    dict(MC, name='Motor_Control.stats/overcurrent', state={'overcurrent_switch': 1, 'motor_params_init': True},
         script={**MC['script'], 'gcode.run_script': lambda script: setattr(target(), '_stats_motor_get_value', 0.25)},
         call=('stats', (1000.0,))),
    dict(MC, name='Motor_Control.stats_query_string/decorator', call=('stats_query_string', ('motor_e_id_fdb',))),
    command('motor_read485_addr', 'reply', 'MOTOR_READ_ADDR NUM=1', frame(0x81, 0x0e, 0x81)),
    command('motor_read485_addr', 'reply_two_bytes', 'MOTOR_READ_ADDR NUM=2', frame(0x82, 0x0e, 0x82, 0x00)),
    command('motor_read485_addr', 'no_reply', 'MOTOR_READ_ADDR NUM=1'),
    command('motor_read485_addr', 'num_0', 'MOTOR_READ_ADDR NUM=0'),
    command('motor_read485_addr', 'num_missing', 'MOTOR_READ_ADDR'),
    dict(E, name='Motor_Control.motor_read485_addr/extruder', call=('motor_read485_addr', (gcmd('MOTOR_READ_ADDR NUM=1 EXTRUDER=1'),)),
         state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')}),
    *[command('motor_flash_param', label, 'MOTOR_FLASH_PARAM ' + args, reply) for label, args, reply in [
        ('read_float', 'NUM=1 DATA=6 ID=14', frame(0x81, 0x07, *struct.pack('f', 1.4))),
        ('read_uint16', 'NUM=1 DATA=6 ID=14 PARAMS_TYPE=uint16_t', frame(0x81, 0x07, 0x2c, 0x01)),
        ('read_uint32', 'NUM=1 DATA=6 ID=14 PARAMS_TYPE=uint32_t', frame(0x81, 0x07, 0, 0, 0x01, 0x2c)),
        ('read_int16', 'NUM=1 DATA=6 ID=14 PARAMS_TYPE=int16_t', frame(0x81, 0x07, 0xd4, 0xfe)),
        ('read_int32', 'NUM=1 DATA=6 ID=14 PARAMS_TYPE=int32_t', frame(0x81, 0x07, 0xff, 0xff, 0xfe, 0xd4)),
        ('read_unknown_type', 'NUM=1 DATA=6 ID=14 PARAMS_TYPE=double', frame(0x81, 0x07, 1, 2, 3, 4)),
        ('read_one_byte', 'NUM=1 DATA=6 ID=14 PARAMS_TYPE=uint16_t', frame(0x81, 0x07, 0x2c)),
        ('read_empty', 'NUM=1 DATA=6 ID=14', frame(0x81, 0x07)),
        ('write_float_ok', 'NUM=1 DATA=5 ID=70 PARAMS=300 PARAMS_TYPE=float', frame(0x81, 0x07, 0x01)),
        ('write_float_fail', 'NUM=1 DATA=5 ID=70 PARAMS=300 PARAMS_TYPE=float', frame(0x81, 0x07, 0x00)),
        ('write_status_2', 'NUM=1 DATA=5 ID=70 PARAMS=300 PARAMS_TYPE=float', frame(0x81, 0x07, 0x02)),
        ('write_uint16', 'NUM=2 DATA=5 ID=14 PARAMS=300 PARAMS_TYPE=uint16_t', frame(0x82, 0x07, 0x01)),
        ('write_uint32', 'NUM=2 DATA=5 ID=14 PARAMS=300 PARAMS_TYPE=uint32_t', frame(0x82, 0x07, 0x01)),
        ('write_int16', 'NUM=2 DATA=5 ID=14 PARAMS=-300 PARAMS_TYPE=int16_t', frame(0x82, 0x07, 0x01)),
        ('write_int32_negative', 'NUM=2 DATA=5 ID=14 PARAMS=-300 PARAMS_TYPE=int32_t', frame(0x82, 0x07, 0x01)),
        ('write_unknown_type', 'NUM=2 DATA=5 ID=14 PARAMS=300 PARAMS_TYPE=double', frame(0x82, 0x07, 0x01)),
        ('write_no_params', 'NUM=2 DATA=5 ID=14', frame(0x82, 0x07, 0x01)),
        ('write_empty_reply', 'NUM=2 DATA=5 ID=14 PARAMS=300', frame(0x82, 0x07)),
        ('data_3', 'NUM=3 DATA=3', frame(0x83, 0x07, 0x01)),
        ('data_4', 'NUM=3 DATA=4', frame(0x83, 0x07, 0x01)),
        ('data_1', 'NUM=3 DATA=1', frame(0x83, 0x07, 0x01)),
        ('no_id', 'NUM=1 DATA=6', frame(0x81, 0x07, *struct.pack('f', 1.4))),
        ('num_5_box_bus', 'NUM=5 DATA=6 ID=14', frame(0x85, 0x07, *struct.pack('f', 1.4))),
        ('no_reply', 'NUM=1 DATA=6 ID=14', None),
        ('data_invalid', 'NUM=1 DATA=16 ID=14', None),
        ('extruder_no_stall_pin', 'NUM=1 DATA=6 ID=14 EXTRUDER=1', None),
        ('data_0', 'NUM=1 DATA=0 ID=14', None),
        ('data_11', 'NUM=1 DATA=11 ID=14', None),
        ('num_0', 'NUM=0 DATA=6 ID=14', None),
    ]],
    dict(E, name='Motor_Control.motor_flash_param/extruder_stall_pin',
         call=('motor_flash_param', (gcmd('MOTOR_FLASH_PARAM NUM=1 DATA=6 ID=14 EXTRUDER=1'),)),
         state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send'), 'motor_e_stall': 'nozzle_mcu:PB12'}),
    *[command('motor_sys_param', label, 'MOTOR_SYS_PARAM ' + args, reply) for label, args, reply in [
        # F008_CR0CN240319C13/gcode_macro.cfg:796, the board's own call
        ('board_macro_write', 'NUM=1 DATA=1 ID=70 PARAMS=300 PARAMS_TYPE=float',
         frame(0x81, 0x06, *struct.pack('f', 300.0))),
        ('write_echo_short', 'NUM=1 DATA=1 ID=70 PARAMS=300 PARAMS_TYPE=float', frame(0x81, 0x06, 0x01)),
        ('write_echo_empty', 'NUM=1 DATA=1 ID=70 PARAMS=300 PARAMS_TYPE=float', frame(0x81, 0x06)),
        ('write_uint16', 'NUM=2 DATA=1 ID=14 PARAMS=300 PARAMS_TYPE=uint16_t', frame(0x82, 0x06, 0x2c, 0x01)),
        ('write_uint32', 'NUM=2 DATA=1 ID=14 PARAMS=300 PARAMS_TYPE=uint32_t', frame(0x82, 0x06, 0, 0, 0x01, 0x2c)),
        ('write_int16', 'NUM=2 DATA=1 ID=14 PARAMS=-300 PARAMS_TYPE=int16_t', frame(0x82, 0x06, 0xd4, 0xfe)),
        ('write_int32_negative', 'NUM=2 DATA=1 ID=14 PARAMS=-300 PARAMS_TYPE=int32_t', None),
        ('write_unknown_type', 'NUM=2 DATA=1 ID=14 PARAMS=300 PARAMS_TYPE=double', frame(0x82, 0x06, 0x01)),
        ('write_no_params', 'NUM=2 DATA=1 ID=14', None),
        ('read_float', 'NUM=1 DATA=2 ID=70', frame(0x81, 0x06, *struct.pack('f', 300.0))),
        ('read_uint16', 'NUM=1 DATA=2 ID=14 PARAMS_TYPE=uint16_t', frame(0x81, 0x06, 0x2c, 0x01)),
        ('read_int32', 'NUM=1 DATA=2 ID=14 PARAMS_TYPE=int32_t', frame(0x81, 0x06, 0xff, 0xff, 0xfe, 0xd4)),
        ('read_one_byte', 'NUM=1 DATA=2 ID=14 PARAMS_TYPE=uint16_t', frame(0x81, 0x06, 0x2c)),
        ('read_empty', 'NUM=1 DATA=2 ID=70', frame(0x81, 0x06)),
        ('read_unknown_type', 'NUM=1 DATA=2 ID=70 PARAMS_TYPE=double', frame(0x81, 0x06, 1, 2, 3, 4)),
        ('read_id_255', 'NUM=1 DATA=2 ID=255', None),
        ('read_id_256', 'NUM=1 DATA=2 ID=256', None),
        ('read_id_65535', 'NUM=1 DATA=2 ID=65535', None),
        ('read_id_65536', 'NUM=1 DATA=2 ID=65536', None),
        ('read_no_id', 'NUM=1 DATA=2', None),
        ('update_ok', 'NUM=3 DATA=3', frame(0x83, 0x06, 0x01)),
        ('update_fail', 'NUM=3 DATA=3', frame(0x83, 0x06, 0x00)),
        ('update_status_2', 'NUM=3 DATA=3', frame(0x83, 0x06, 0x02)),
        ('update_empty', 'NUM=3 DATA=3', frame(0x83, 0x06)),
        ('data_4', 'NUM=3 DATA=4 ID=14', frame(0x83, 0x06, 0x01)),
        ('num_5_box_bus', 'NUM=5 DATA=2 ID=70', frame(0x85, 0x06, *struct.pack('f', 300.0))),
        ('no_reply', 'NUM=1 DATA=2 ID=70', None),
        ('extruder_no_stall_pin', 'NUM=1 DATA=2 ID=70 EXTRUDER=1', None),
        ('data_0', 'NUM=1 DATA=0 ID=70', None),
        ('data_11', 'NUM=1 DATA=11 ID=70', None),
        ('num_0', 'NUM=0 DATA=2 ID=70', None),
    ]],
    *[dict(E, name=f'Motor_Control.motor_sys_param/extruder_{label}',
           call=('motor_sys_param', (gcmd('MOTOR_SYS_PARAM NUM=1 EXTRUDER=1 ' + args),)),
           state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send'), 'motor_e_stall': 'nozzle_mcu:PB12'})
      for label, args in [('read', 'DATA=2 ID=70'), ('write_float', 'DATA=1 ID=70 PARAMS=300 PARAMS_TYPE=float'),
                          ('write_float_equal_to_id', 'DATA=1 ID=70 PARAMS=70 PARAMS_TYPE=float'),
                          ('write_float_equal_to_data', 'DATA=1 ID=14 PARAMS=1 PARAMS_TYPE=float'),
                          ('write_uint16_small', 'DATA=1 ID=14 PARAMS=100 PARAMS_TYPE=uint16_t'),
                          ('write_int16_small', 'DATA=1 ID=14 PARAMS=100 PARAMS_TYPE=int16_t'),
                          ('write_uint32_small', 'DATA=1 ID=14 PARAMS=100 PARAMS_TYPE=uint32_t'),
                          ('write_int32_small', 'DATA=1 ID=14 PARAMS=100 PARAMS_TYPE=int32_t'),
                          ('write_int16_negative', 'DATA=1 ID=14 PARAMS=-1 PARAMS_TYPE=int16_t'),
                          ('write_uint16', 'DATA=1 ID=14 PARAMS=300 PARAMS_TYPE=uint16_t'),
                          ('write_uint32', 'DATA=1 ID=14 PARAMS=300 PARAMS_TYPE=uint32_t'),
                          ('write_int16', 'DATA=1 ID=14 PARAMS=-300 PARAMS_TYPE=int16_t')]],
    # Arguments as motor_extruder_sys_param passes them (S motor_sys_param/extruder_*), here with
    # the default type, which no caller in the trace uses.
    dict(MC, name='Motor_Control.data_pack_extruder/default_type', call=('data_pack_extruder', (129, 6, [2, 70]))),
    *[dict(MC, name=f'Motor_Control.result_to_value/{label}', call=('result_to_value', (result, kind)))
      for label, result, kind in [
          ('none', None, 'float'), ('float', frame(0x81, 0x06, *struct.pack('f', 1.4)), 'float'),
          ('uint16', frame(0x81, 0x06, 0x2c, 0x01), 'uint16_t'), ('uint32', frame(0x81, 0x06, 0, 0, 1, 0x2c), 'uint32_t'),
          ('int16', frame(0x81, 0x06, 0xd4, 0xfe), 'int16_t'), ('int32', frame(0x81, 0x06, 0xff, 0xff, 0xfe, 0xd4), 'int32_t'),
          ('one_byte', frame(0x81, 0x06, 0x2c), 'uint16_t'), ('empty', frame(0x81, 0x06), 'float'),
          ('wrong_length', frame(0x81, 0x06, 1, 2, 3), 'float'), ('unknown_type', frame(0x81, 0x06, 1, 2), 'double')]],
    # The live boot's readout: the stock board's config, no motor board answering.
    dict(BOARD, name='Motor_Control.verify_sys_param/stock_board_no_boards', call=('verify_sys_param', ()),
         state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
         script={**MC['script'], 'box.box_action.motor_send_data': None, 'cmd_transparent_send.send': RESPONSE_EMPTY}),
    verify('x_in_tolerance'),
    verify('x_out_of_tolerance', read=lambda v: type(v)(v * 2 + 1)),
    verify('x_write_no_answer', read=lambda v: type(v)(v * 2 + 1), write_ok=False),
    verify('x_first_read_lost', lose_first=True),
    verify('x_empty_data', data_len=0),
    verify('x_short_data', data_len=1),
    # The motor_config_params_init chain (no caller in stock), driven directly.
    *[dict(MC, name=f'Motor_Control.check_and_retry/{label}', call=('check_and_retry', args),
           state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
           script={**MC['script'], 'reactor.monotonic': 100.0, 'box.box_action.motor_send_data': reply,
                   'cmd_transparent_send.send': RESPONSE_EMPTY})
      for label, args, reply in [
          ('float_match', (1, 1, 70, 300.0, 'float'), frame(0x81, 0x06, *struct.pack('f', 300.0))),
          ('float_mismatch', (1, 1, 70, 300.0, 'float'), frame(0x81, 0x06, *struct.pack('f', 100.0))),
          ('uint16_match', (2, 1, 14, 300, 'uint16_t'), frame(0x82, 0x06, 0x2c, 0x01)),
          ('no_reply', (3, 1, 70, 300.0, 'float'), None),
          ('extruder', (1, 1, 70, 300.0, 'float', True), None)]],
    *[dict(MC, name=f'Motor_Control.motor_sys_param_init/{label}', call=('motor_sys_param_init', args),
           script={**MC['script'], 'box.box_action.motor_send_data': reply})
      for label, args, reply in [
          ('update_ok', (1, 3, 70, 300.0, 'float'), frame(0x81, 0x06, 0x01)),
          ('update_fail', (1, 3, 70, 300.0, 'float'), frame(0x81, 0x06, 0x00)),
          ('update_no_reply', (1, 3, 70, 300.0, 'float'), None),
          ('write_float', (1, 1, 70, 300.0, 'float'), frame(0x81, 0x06, *struct.pack('f', 300.0))),
          ('write_uint32', (1, 1, 14, 300, 'uint32_t'), frame(0x81, 0x06, 0, 0, 0x01, 0x2c)),
          ('write_int16', (1, 1, 14, -300, 'int16_t'), frame(0x81, 0x06, 0xd4, 0xfe)),
          ('write_unknown_type', (1, 1, 14, 300, 'double'), frame(0x81, 0x06, 0x01))]],
    *[dict(E, name=f'Motor_Control.motor_extruder_sys_param_init/{label}', call=('motor_extruder_sys_param_init', args),
           state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
           script={**E['script'], 'cmd_transparent_send.send': reply})
      for label, args, reply in [
          ('write_float_empty_read', (1, 1, 70, 300.0, 'float'), RESPONSE_EMPTY),
          ('write_float_echo', (1, 1, 70, 300.0, 'float'),
           {**RESPONSE_EMPTY, 'read': frame(0x81, 0x06, *struct.pack('f', 300.0))}),
          ('update', (1, 3, 70, 300.0, 'float'), {**RESPONSE_EMPTY, 'read': frame(0x81, 0x06, 0x01)}),
          ('timeout', (1, 1, 70, 300.0, 'float'), raises(TIMEOUT))]],
    # The motor_param_modifi_data webhook lambda, reached by re-running __init__.
    *[dict(MC, name=f'Motor_Control.__init__.lambda/{label}', call=('__init__', (init_config(),)),
           script={**MC['script'], 'webhooks.register_endpoint': modifi_webhook(table)})
      for label, table in [('empty', {}),
                           ('record', {'x': [{'stepper': 'x', 'key': 'controller_pos_loop_pid_param_kp',
                                              'precision': 1e-06, 'value_id': 70, 'original_value': 601.0,
                                              'modifi_value': 300}]})]],
    dict(MC, name='Motor_Control.find_objs/ready', call=('find_objs', ())),
    dict(MC, name='Motor_Control._build_config/connect', state={'oid': 3}, call=('_build_config', ())),
    dict(MC, name='Motor_Control.motor_pin_init/reset', call=('motor_pin_init', ())),
    *[dict(MC, name=f'Motor_Control.motor_{m}_init/board_pins', call=(f'motor_{m}_init', (config('motor_control', **{
        k: v for k, v in stock_motor_control().items() if k.startswith(f'motor_{m}_')}),)))
      for m in ('x', 'y', 'z', 'z1', 'e')],
    dict(MC, name='Motor_Control.motor_x_init/no_pins', call=('motor_x_init', (config('motor_control'),))),
    *[dict(MC, name=f'Motor_Control.button_stall_pin_init/{label}', call=('button_stall_pin_init', (config('motor_control'),)),
           state={'motor_closed_loop': loop, 'motor_x_stall': 'PB11', 'motor_y_stall': 'PB12', 'motor_z_stall': 'PB13',
                  'motor_z1_stall': 'PA10', 'motor_e_stall': 'nozzle_mcu:PB12'})
      for label, loop in [('stock_list', ['x', 'y', 'z', 'z1', 'e']), ('unknown_name', ['q']), ('empty', [])]],
    protection('x_no_error', 1, status_reply(0x81)),
    protection('x_new_error_idle', 1, status_reply(0x81, error=1 << 2)),
    protection('x_new_error_printing', 1, status_reply(0x81, error=1 << 2), state='printing'),
    protection('x_repeat_error', 1, status_reply(0x81, error=1 << 2),
               motor_error_code={'1': ['00100000000000000000000000000000'], '2': [], '3': [], '4': [], '5': []}),
    protection('x_warning_only', 1, status_reply(0x81, warning=1 << 1)),
    protection('x_error_bit_14', 1, status_reply(0x81, error=1 << 14)),
    protection('x_no_reply', 1, None),
    protection('x_cut_pos_check', 1, status_reply(0x81, error=1 << 2), is_check_cut_pos_start=True),
    protection('z_new_error_idle', 3, status_reply(0x83, error=1 << 5)),
    protection('e_new_error_printing', 5, {**RESPONSE_EMPTY, 'read': status_reply(0x81, error=1 << 2)},
               state='printing', is_extruder=True),
    # extras/homing.py:79-80 runs MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11
    checked('motor_check_protection_after_home', 'stock_all_clear', 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11'),
    checked('motor_check_protection_after_home', 'y_new_error', 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11',
            errors={0x82: 1 << 3}),
    checked('motor_check_protection_after_home', 'e_new_error', 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11',
            extruder_error=1 << 3),
    checked('motor_check_protection_after_home', 'no_answers', 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11', answer=False),
    checked('motor_check_protection_after_home', 'data_5', 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=5'),
    checked('motor_check_protection_after_home', 'empty_loop', 'MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11', loop=[]),
    checked('motor_auto_check_protection', 'x_ok', 'MOTOR_AUTO_CHECK_PROTECTION NUM=1 DATA=11'),
    checked('motor_auto_check_protection', 'x_error', 'MOTOR_AUTO_CHECK_PROTECTION NUM=1 DATA=11', errors={0x81: 1 << 6}),
    checked('motor_auto_check_protection', 'x_no_answer', 'MOTOR_AUTO_CHECK_PROTECTION NUM=1 DATA=11', answer=False),
    checked('motor_auto_check_protection', 'extruder_error', 'MOTOR_AUTO_CHECK_PROTECTION NUM=1 DATA=11 EXTRUDER=1',
            extruder_error=1 << 6),
    checked('motor_auto_check_protection', 'extruder_no_answer', 'MOTOR_AUTO_CHECK_PROTECTION NUM=1 DATA=11 EXTRUDER=1',
            answer=False),
    # master-server sends MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5 (surface.md, consumers)
    checked('motor_clear_err_warn_code', 'num_0', 'MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5'),
    checked('motor_clear_err_warn_code', 'num_2', 'MOTOR_CLEAR_ERR_WARN_CODE NUM=2 DATA=5'),
    dict(MC, name='Motor_Control.motor_extruder_clear_err_warn_code/answer', call=('motor_extruder_clear_err_warn_code', ()),
         state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
         script={**MC['script'], 'cmd_transparent_send.send': {**RESPONSE_EMPTY, 'read': frame(0x81, 0x0c, 0x01)}}),
    dict(MC, name='Motor_Control.motor_extruder_clear_err_warn_code/timeout', call=('motor_extruder_clear_err_warn_code', ()),
         state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
         script={**MC['script'], 'cmd_transparent_send.send': raises(TIMEOUT)}),
    ready('stock_board_no_boards', BOARD, lambda addr, cmd, data: None),
    ready('x_board_answers', BOARD_X, x_answers),
    ready('x_dir_pin_reads_wrong', BOARD_X, x_answers, levels={'PB9': 1}),
    ready('x_dir_pin_stuck_high', BOARD_X, x_answers, stuck={'PB9': 1}),
    # motor_read_pin_io_help gives the example PIN=PB15
    on_board('motor_read_pin_io', 'pb15', (gcmd('MOTOR_READ_PIN_IO PIN=PB15'),)),
    on_board('motor_read_pin_io', 'no_pin', (gcmd('MOTOR_READ_PIN_IO'),)),
    on_board('motor_read_all_pin_io_status', 'stock_board', (gcmd('MOTOR_READ_ALL_PIN_IO'),)),
    on_board('set_z_stall_mode', 'answers_2', (), **{'box.box_action.motor_send_data':
             lambda addr, cmd, timeout, data=b'', retries_en=True: frame(addr[0], cmd[0], 0x02)}),
    on_board('set_z_stall_mode', 'answers_other', (), **{'box.box_action.motor_send_data':
             lambda addr, cmd, timeout, data=b'', retries_en=True: frame(addr[0], cmd[0], 0x01)}),
    on_board('set_z_stall_mode', 'no_answer', (), **{'box.box_action.motor_send_data': None}),
    on_board('set_e_stall_mode', 'answers_2', (), **{'cmd_transparent_send.send': {**RESPONSE_EMPTY, 'read': frame(0x81, 0x11, 0x02)}}),
    on_board('set_e_stall_mode', 'no_answer', (), **{'cmd_transparent_send.send': RESPONSE_EMPTY}),
    stall('force_stop', 'enable_pin', ()),
    stall('web_force_stop', 'request', (stub('web_request'),)),
    stall('_button_handler_x', 'stall_ready', (100.0, 1), {'is_ready': True}),
    stall('_button_handler_x', 'stall_homing', (100.0, 1), {'is_ready': True, 'is_homing': True}),
    stall('_button_handler_x', 'stall_not_ready', (100.0, 1)),
    stall('_button_handler_x', 'release', (100.0, 0), {'is_ready': True}),
    stall('_button_handler_y', 'stall_ready', (100.0, 1), {'is_ready': True}),
    stall('_button_handler_z', 'stall_homing', (100.0, 1), {'is_ready': True, 'is_homing': True}),
    stall('_button_handler_z1', 'stall_ready', (100.0, 1), {'is_ready': True}),
    stall('_button_handler_e', 'stall_ready', (100.0, 1), {'is_ready': True}),
    stall('_button_handler_e', 'release_auto_retry', (100.0, 0), {'is_ready': True}),
    stall('_button_handler_e', 'release_not_printing', (100.0, 0), {'is_ready': True}, state='standby'),
    stall('_button_handler_e', 'release_box_busy', (100.0, 0), {'is_ready': True}, tn_busy=True),
    stall('_button_handler_e', 'release_wait_retry', (100.0, 0), {'is_ready': True, 'auto_retry': False,
          'wait_auto_retry_end': True}, shutdown=(False, True)),
    stall('_button_handler_e', 'release_not_ready', (100.0, 0)),
    stall('extruder_motor_err_state_query', 'no_error', (), {'is_ready': True}),
    stall('extruder_motor_err_state_query', 'error_auto_retry', (), {'is_ready': True}, e_error=1 << 2),
    stall('extruder_motor_err_state_query', 'error_no_auto_retry', (), {'is_ready': True}, e_error=1 << 2, state='standby'),
    stall('extruder_motor_err_clear', 'printing', (), {'is_ready': True}),
    stall('extruder_motor_err_clear', 'standby', (), {'is_ready': True}, state='standby'),
    stall('extruder_motor_err_clear', 'not_ready', ()),
    stall('extruder_motor_retry', 'box', (100.0,)),
    stall('extruder_motor_retry', 'no_box', (100.0,), box=False),
    stall('cmd_MOTOR_EXTRUDER_RETRY_PROCESS', 'z_room_2', (gcmd('MOTOR_EXTRUDER_RETRY_PROCESS'),)),
    stall('cmd_MOTOR_EXTRUDER_RETRY_PROCESS', 'z_room_1', (gcmd('MOTOR_EXTRUDER_RETRY_PROCESS'),), z=358.5),
    stall('cmd_MOTOR_EXTRUDER_RETRY_PROCESS', 'z_room_0', (gcmd('MOTOR_EXTRUDER_RETRY_PROCESS'),), z=359.5),
    stall('cmd_MOTOR_EXTRUDER_RETRY_PROCESS', 'no_material_speed', (gcmd('MOTOR_EXTRUDER_RETRY_PROCESS'),), speed=None),
    *handler('motor_reboot', [('num_1', 'MOTOR_REBOOT NUM=1', None), ('extruder', 'MOTOR_REBOOT NUM=1 EXTRUDER=1', None)]),
    *handler('motor_boot', [('num_1', 'MOTOR_BOOT NUM=1', None)]),
    *handler('motor_set485_addr', [('num_1', 'MOTOR_SET_ADDR NUM=1', frame(0x81, 0x0e, 0x01)),
                                   ('num_9_broadcast', 'MOTOR_SET_ADDR NUM=9', None)]),
    *handler('motor_encoder_calibrate_official', [
        (label, 'MOTOR_ENCODER_CALIBRATE_OFFICIAL NUM=1', reply) for label, reply in [
            ('success', frame(0x81, 0x03, 12)), ('not_run', frame(0x81, 0x03, 0)), ('running', frame(0x81, 0x03, 4)),
            ('failed', frame(0x81, 0x03, 8)), ('unknown', frame(0x81, 0x03, 3)), ('no_reply', None)]]),
    *handler('motor_elec_offset_calibrate', [
        (label, 'MOTOR_ELEC_OFFSET_CALIBRATE NUM=2', reply) for label, reply in [
            ('success', frame(0x82, 0x04, *ELEC_OK)), ('failed', frame(0x82, 0x04, 0x00, *ELEC_OK[1:])),
            ('unknown', frame(0x82, 0x04, 0x05, *ELEC_OK[1:])), ('one_byte', frame(0x82, 0x04, 0x01)), ('no_reply', None)]]),
    *handler('motor_elec_offset_calibrate_all', [('all', 'MOTOR_ELEC_OFFSET_CALIBRATE_ALL', frame(0x81, 0x04, *ELEC_OK))]),
    *handler('motor_control', [
        ('disable', 'MOTOR_CONTROL NUM=1 DATA=1', frame(0x81, 0x05, 0x01)),
        ('enable', 'MOTOR_CONTROL NUM=2 DATA=2', frame(0x82, 0x05, 0x01)),
        ('status_on', 'MOTOR_CONTROL NUM=1 DATA=4', frame(0x81, 0x05, 1, 1, 1)),
        ('status_off', 'MOTOR_CONTROL NUM=1 DATA=4', frame(0x81, 0x05, 0, 0, 0)),
        ('status_unknown', 'MOTOR_CONTROL NUM=1 DATA=4', frame(0x81, 0x05, 2, 2, 2)),
        ('no_reply', 'MOTOR_CONTROL NUM=1 DATA=1', None),
        ('data_0', 'MOTOR_CONTROL NUM=1 DATA=0', None), ('data_13', 'MOTOR_CONTROL NUM=1 DATA=13', None),
        ('extruder', 'MOTOR_CONTROL NUM=1 DATA=1 EXTRUDER=1', None)]),
    *handler('motor_get', [
        ('float', 'MOTOR_GET NUM=1 DATA=1', frame(0x81, 0x08, *struct.pack('<f', 1.5))),
        ('uint', 'MOTOR_GET NUM=1 DATA=11', frame(0x81, 0x08, *struct.pack('<I', 7))),
        ('data_12', 'MOTOR_GET NUM=1 DATA=12', frame(0x81, 0x08, *struct.pack('<I', 7))),
        ('no_reply', 'MOTOR_GET NUM=1 DATA=1', None),
        ('data_0', 'MOTOR_GET NUM=1 DATA=0', None), ('data_13', 'MOTOR_GET NUM=1 DATA=13', None)]),
    *handler('motor_version', [
        (f'data_{d}', f'MOTOR_VERSION NUM=1 DATA={d}', frame(0x81, 0x0f, *VERSION)) for d in (0, 1, 5, 6)] + [
        ('short_reply', 'MOTOR_VERSION NUM=1 DATA=0', frame(0x81, 0x0f, 1, 2, 3)),
        ('no_reply', 'MOTOR_VERSION NUM=1 DATA=0', None)]),
    *handler('motort_stall_mode', [
        ('homing_1', 'MOTOR_STALL_MODE DATA=1', frame(0x81, 0x11, 0x01)),
        ('protect_2', 'MOTOR_STALL_MODE DATA=2', frame(0x81, 0x11, 0x02)),
        ('default', 'MOTOR_STALL_MODE', frame(0x81, 0x11, 0x02)),
        ('data_0', 'MOTOR_STALL_MODE DATA=0', None)]),
    *handler('motor_uuid', [
        ('reply', 'MOTOR_M_UUID NUM=1 DATA=0', frame(0x81, 0x12, *range(16, 28))),
        ('data_11', 'MOTOR_M_UUID NUM=1 DATA=11', None)]),
    cut_check('cutter_at_minus_7'),
    cut_check('not_homed', homed=''),
    cut_check('out_of_range', cutter_x=-4.0),
    cut_check('cutter_not_reached', cutter_x=-20.0),
    cut_check('filament_present', filament=True),
    cut_check('no_cutter', cutter=False),
    cut_check('stall_query_no_reply', replies=[]),
    cut_check('set_stall_no_reply', replies=[frame(0x81, 0x11, 0x02)]),
    webhook('motor_dev_uuid', 'all_motors', {}, {0x12: bytes(range(10, 18))}),
    webhook('motor_dev_uuid', 'num_list', {'num': [2]}, {0x12: bytes(range(10, 18))}),
    webhook('motor_dev_uuid', 'no_answer', {}, {}),
    webhook('motor_err_detail_data', 'peak_overcurrent', {'num': 1, 'code': 'key783'},
            {0x13: DETAIL + struct.pack('<f', 12.5), 0x15: samples(2), 0x16: samples(2)}),
    webhook('motor_err_detail_data', 'unknown_code', {'num': 1}, {0x13: struct.pack('<I', 2) + DETAIL[4:]}),
    webhook('motor_err_detail_data', 'short_reply', {'num': 1}, {0x13: DETAIL[:40]}),
    webhook('motor_err_detail_data', 'union_short', {'num': 1}, {0x13: DETAIL}),
    webhook('motor_err_detail_data', 'sample_no_answer', {'num': 1}, {0x13: DETAIL + struct.pack('<f', 12.5)}),
    webhook('motor_err_detail_data', 'no_num', {}, {}),
    webhook('motor_cut_detail_data', 'reply', {'num': 1, 'code': 'key855'},
            {0x14: DETAIL + struct.pack('<f', 3.3), 0x08: struct.pack('<f', 0.75)}),
    webhook('motor_cut_detail_data', 'no_get_answer', {'num': 1}, {0x14: DETAIL + struct.pack('<f', 3.3)}),
    webhook('motor_cut_detail_data', 'short_reply', {'num': 1}, {0x14: DETAIL[:60]}),
    webhook('motor_cut_detail_data', 'no_answer', {'num': 1}, {}),
    *extruder('motor_set485_addr', [('broadcast', 'MOTOR_SET_ADDR NUM=9 EXTRUDER=1', b'')]),
    *extruder('motor_read485_addr', [('reply', 'MOTOR_READ_ADDR NUM=1 EXTRUDER=1', frame(0x81, 0x0e, 0x81)),
                                     ('no_num', 'MOTOR_READ_ADDR EXTRUDER=1', b'')]),
    *extruder('motor_reboot', [('num_1', 'MOTOR_REBOOT NUM=1 EXTRUDER=1', b'')]),
    *extruder('motor_boot', [('num_1', 'MOTOR_BOOT NUM=1 EXTRUDER=1', b'')]),
    *extruder('motor_encoder_calibrate_official', [('success', 'MOTOR_ENCODER_CALIBRATE_OFFICIAL NUM=1 EXTRUDER=1',
                                                    frame(0x81, 0x03, 12)),
                                                   ('timeout', 'MOTOR_ENCODER_CALIBRATE_OFFICIAL NUM=1 EXTRUDER=1', raises(TIMEOUT))]),
    *extruder('motor_elec_offset_calibrate', [('success', 'MOTOR_ELEC_OFFSET_CALIBRATE NUM=1 EXTRUDER=1',
                                               frame(0x81, 0x04, *ELEC_OK))]),
    *extruder('motor_version', [('reply', 'MOTOR_VERSION NUM=1 DATA=1 EXTRUDER=1', frame(0x81, 0x0f, *VERSION))]),
    *extruder('motor_uuid', [('version_query', 'MOTOR_M_UUID NUM=1 DATA=0 EXTRUDER=1', frame(0x81, 0x0f, *VERSION))]),
    *extruder('motor_control', [('status', 'MOTOR_CONTROL NUM=1 DATA=4 EXTRUDER=1', frame(0x81, 0x05, 1, 0, 1)),
                                ('disable', 'MOTOR_CONTROL NUM=1 DATA=1 EXTRUDER=1', frame(0x81, 0x05, 0x01))]),
    *extruder('motor_get', [('id_fdb', 'MOTOR_GET NUM=1 DATA=7 EXTRUDER=1', frame(0x81, 0x08, *struct.pack('<f', 0.25))),
                            ('uint', 'MOTOR_GET NUM=1 DATA=11 EXTRUDER=1', frame(0x81, 0x08, *struct.pack('<I', 7))),
                            ('no_answer', 'MOTOR_GET NUM=1 DATA=7 EXTRUDER=1', b'')]),
    *extruder('motor_flash_param', [('read_float', 'MOTOR_FLASH_PARAM NUM=1 DATA=6 ID=14 EXTRUDER=1',
                                     frame(0x81, 0x07, *struct.pack('f', 1.4))),
                                    ('write_float', 'MOTOR_FLASH_PARAM NUM=1 DATA=5 ID=70 PARAMS=300 PARAMS_TYPE=float EXTRUDER=1',
                                     frame(0x81, 0x07, *struct.pack('f', 300.0)))]),
    *extruder('motor_sys_param', [('read_float_reply', 'MOTOR_SYS_PARAM NUM=1 DATA=2 ID=70 EXTRUDER=1',
                                   frame(0x81, 0x06, *struct.pack('f', 300.0))),
                                  ('update', 'MOTOR_SYS_PARAM NUM=1 DATA=3 ID=70 EXTRUDER=1', frame(0x81, 0x06, 0x01))]),
    dict(MC, name='Motor_Control.motor_extruder_protection/direct', call=('motor_extruder_protection', (gcmd('MOTOR_X NUM=1 DATA=11 EXTRUDER=1'),)),
         state={'oid': 3, 'cmd_transparent_send': stub('cmd_transparent_send')},
         script={**MC['script'], 'cmd_transparent_send.send': {**RESPONSE_EMPTY, 'read': status_reply(0x81)}}),
    dict(MC, name='Motor_Control._run_script_stats/bound_run',
         call=('_run_script_stats', ('motor_e_iq_fdb', 'MOTOR_GET NUM=1 DATA=8 EXTRUDER=1'))),
    flash_param_args('table_shape'),
    flash_param_args('value_type_none', value_type=None),
    flash_param_args('value_type_int', value_type=1),
    flash_param_args('value_type_bytes', value_type=b'uint16_t'),
    flash_param_args('value_type_str_subclass', value_type=Text('uint16_t')),
    flash_param_args('tolerance_float', tolerance=0.001),
    flash_param_args('tolerance_int', tolerance=1),
    flash_param_args('tolerance_bool', tolerance=True),
    flash_param_args('tolerance_none', tolerance=None),
    flash_param_args('tolerance_str', tolerance='1e-06'),
    flash_param_args('tolerance_float_subclass', tolerance=Real(0.001)),
    flash_param_args('value_id_str', value_id='0'),
    flash_param_args('configurable_int', configurable=1),
    eval_names('module_global', 'len(Motor_Addr)'),
    eval_names('key', 'key'),
    eval_names('value', 'type(value).__name__'),
    eval_names('stepper', 'stepper'),
    eval_names('table', 'len(sys_params_table)'),
    eval_names('config_value', 'config_value'),
    eval_names('closure_self', 'type(self).__name__'),
    eval_names('closure_config', 'type(config).__name__'),
    eval_names('outer_loop_var', 'obj'),
    eval_names('outer_class', 'MotorFlashParam.__name__'),
    eval_names('outer_function', 'init_system_params.__name__'),
]


def through_box(reply):
    """What mcw gets from box: BoxAction.motor_send_data returns `params or b''` (box_wrapper
    line 1675), so a missing answer reaches mcw as b''."""
    return (lambda *a, **k: reply(*a, **k) or b'') if callable(reply) else reply or b''


for scenario in SCENARIOS:
    script = scenario.setdefault('script', {})
    script['box.box_action.motor_send_data'] = through_box(script.get('box.box_action.motor_send_data'))
