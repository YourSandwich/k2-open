"""Motion-safety gate for motor_control_wrapper: every motion emission ours makes equals stock's.

    python3 tests/klipper/motor_control_wrapper_motion.py <stock drive.txt> <ours drive.txt> <our source> [--deviation 16]

Motion lines are the trace lines that move an axis, drive a pin, stop the toolhead or rewrite the
cutter position: G-code run from the module, manual moves, pin writes and lookahead callbacks,
the toolhead shutdown, ZDOWN_FORCE_STOP, the motor-disable and force-stop calls, and the
cut_pos_x save. Checked:
- per scenario in both records, the motion lines are identical and in the same order;
- the set of G28 emissions is identical and not empty;
- each row of decode.md's "G28 and motion G-code emitted by this module" table: its scenario's
  stock record shows the emission, and the method it names holds the emission's strings in our
  source (an ast pin, so a row cannot lose its mapping).
With --deviation 16 a function's repr may read <cyfunction Q> in one record and <function Q> in
the other (klipper/deviations.md 16).
"""
import ast, re, sys

MOTION = re.compile(r'run_script_from_command\(|run_script\(|\.manual_move\(|\.set_digital\(|register_lookahead_callback\('
                    r'|_handle_shutdown\(|cmd_ZDOWN_FORCE_STOP\(|-> Motor_Control\.(?:motor_control|force_stop)\('
                    r"|configfile\.set\(|boxcfg\.cut_pos_x = ")

# (method, strings the method must hold, scenario, emissions its stock record must show)
ROWS = [
    ('motor_check_cut_pos', ['G28 X Y', 'BED_MESH_CLEAR'], 'motor_check_cut_pos/not_homed',
     ["run_script_from_command('G28 X Y')", "run_script_from_command('BED_MESH_CLEAR')"]),
    ('motor_check_cut_pos', ['SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000',
                             'SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f', 'manual_move'],
     'motor_check_cut_pos/cutter_at_minus_7',
     ['SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000', 'SET_VELOCITY_LIMIT ACCEL=30000.000',
      'toolhead.manual_move([None, 0, None, None], 133.33333333333334)',
      'toolhead.manual_move([-5, None, None, None], 83.33333333333333)',
      'toolhead.manual_move([50.0, None, None, None], 100.0)',
      'toolhead.manual_move([200.0, None, None, None], 100.0)']),
    ('motor_check_cut_pos', ['cut_pos_x', 'CXSAVE_CONFIG'], 'motor_check_cut_pos/out_of_range',
     ["configfile.set('box', 'cut_pos_x', '-4.70')", "run_script_from_command('CXSAVE_CONFIG')"]),
    ('check_protection_code', ['MOTOR_CONTROL', '_handle_shutdown', 'force_stop'],
     'check_protection_code/x_new_error_idle',
     ['-> Motor_Control.motor_control(', 'toolhead._handle_shutdown()', '-> Motor_Control.force_stop()']),
    ('check_protection_code', ['ZDOWN_FORCE_STOP', 'cmd_ZDOWN_FORCE_STOP'], 'check_protection_code/z_new_error_idle',
     ['z_align.cmd_ZDOWN_FORCE_STOP(']),
    ('check_protection_code', ['MOTOR_CANCEL_PRINT'], 'check_protection_code/x_new_error_printing',
     ["run_script_from_command('MOTOR_CANCEL_PRINT')"]),
    ('check_protection_code', ['M84', 'FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5', 'M400'],
     'check_protection_code/x_new_error_idle',
     ["run_script_from_command('M84')", "run_script_from_command('FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5')",
      "run_script_from_command('M400')"]),
    ('motor_check_protection_after_home', ['M84', 'FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5'],
     'motor_check_protection_after_home/y_new_error',
     ["run_script_from_command('M84')", "run_script_from_command('FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5')"]),
    ('check_protection_code', ['SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0', 'PAUSE'],
     'check_protection_code/e_new_error_printing',
     ["run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')", "run_script_from_command('PAUSE')"]),
    ('extruder_motor_err_clear', ['SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0', 'PAUSE', 'M400'],
     'extruder_motor_err_clear/printing',
     ["run_script_from_command('PAUSE')", "run_script_from_command('SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0')"]),
    ('cmd_MOTOR_EXTRUDER_RETRY_PROCESS', ['G0 Z%.2f F300', 'BOX_GO_TO_EXTRUDE_POS', 'M104 S%s', 'G4 P30000',
                                          'G0 E70 F%.2f', 'BOX_NOZZLE_CLEAN', 'G0 X%.2f Y%.2f F9000', 'G0 Z-%s F300'],
     'cmd_MOTOR_EXTRUDER_RETRY_PROCESS/z_room_2',
     ["run_script_from_command('G0 Z2.00 F300')", "run_script_from_command('BOX_GO_TO_EXTRUDE_POS')",
      "run_script_from_command('G4 P30000')", "run_script_from_command('G0 E70 F480.00')",
      "run_script_from_command('BOX_NOZZLE_CLEAN')", "run_script_from_command('G0 X100.00 Y150.00 F9000')",
      "run_script_from_command('G0 Z-2.0 F300')"]),
    ('force_stop', ['set_digital'], 'force_stop/enable_pin', ['.set_digital(']),
    ('web_force_stop', ['set_digital'], 'web_force_stop/request', ['.set_digital(']),
    ('set_motor_pin_dir', ['register_lookahead_callback', 'set_digital'], 'set_motor_pin/stock_board_no_boards',
     ['Motor_Control.set_motor_pin_dir.<locals>.<lambda>']),
    ('set_motor_pin_normal', ['register_lookahead_callback', 'set_digital'], 'set_motor_pin/stock_board_no_boards',
     ['Motor_Control.set_motor_pin_normal.<locals>.<lambda>']),
    ('motor_elec_offset_calibrate_all', ['MOTOR_ELEC_OFFSET_CALIBRATE NUM=%d' % n for n in (1, 2, 3, 4)],
     'motor_elec_offset_calibrate_all/all',
     ["run_script_from_command('MOTOR_ELEC_OFFSET_CALIBRATE NUM=%d')" % n for n in (1, 2, 3, 4)]),
]


def motion(path, function_reprs):
    parts = re.split(r'(?m)^(?=== )', open(path).read())
    out = {}
    for p in parts:
        if p.startswith('== '):
            lines = [l.strip() for l in p.splitlines()[1:] if MOTION.search(l)]
            out[p.split('\n', 1)[0][3:]] = [l.replace('<cyfunction ', '<function ') if function_reprs else l
                                            for l in lines]
    return out


def method_strings(source):
    found = {}
    for node in ast.walk(ast.parse(open(source).read())):
        if isinstance(node, ast.FunctionDef):
            found.setdefault(node.name, set()).update(
                n.value if isinstance(n, ast.Constant) else n.attr
                for n in ast.walk(node) if isinstance(n, ast.Attribute)
                or isinstance(n, ast.Constant) and isinstance(n.value, str))
    return found


stock_path, ours_path, source, *rest = sys.argv[1:]
if rest not in ([], ['--deviation', '16']):
    sys.exit(__doc__)
stock, ours = motion(stock_path, rest != []), motion(ours_path, rest != [])
strings = method_strings(source)
failed = []
for name in sorted(set(stock) & set(ours)):
    if stock[name] != ours[name]:
        failed.append(f'{name}: motion lines differ')
g28 = lambda rec: {l for lines in rec.values() for l in lines if 'G28' in l}
if not g28(stock) or g28(stock) != g28(ours):
    failed.append(f'G28 emissions: stock {sorted(g28(stock))}, ours {sorted(g28(ours))}')
for method, held, scenario, emissions in ROWS:
    name = 'Motor_Control.' + scenario
    if name not in stock or name not in ours:
        failed.append(f'{scenario}: missing from a record')
        continue
    failed += [f'{scenario}: stock shows no {e!r}' for e in emissions if not any(e in l for l in stock[name])]
    failed += [f'{method}: our source lacks {s!r}' for s in held if s not in strings.get(method, set())]
for line in failed:
    print('FAIL', line)
print(f'{len(stock)} scenarios, {len(ROWS)} table rows: {"FAIL" if failed else "PASS"}')
sys.exit(bool(failed))
