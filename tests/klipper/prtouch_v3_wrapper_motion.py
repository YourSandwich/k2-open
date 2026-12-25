"""Motion-safety gate for prtouch_v3_wrapper: every motion emission ours makes equals stock's.

    python3 tests/klipper/prtouch_v3_wrapper_motion.py <stock drive.txt> <ours drive.txt> <our source> [--deviation 16]

Motion lines are the trace lines that move an axis or change what a move does: G-code run from the
module, manual moves, Z redefinitions, probing and homing moves, the probe front ends' start, stop
and read commands, the Z rail and Z limits, the heater fan, the mesh, the reactor callback of
SAFE_MOVE_Z, adjust_pos and run_dis. Checked:
- per scenario in both records, the motion lines are identical and in the same order;
- the set of G28 emissions is identical and not empty;
- each row of decode.md's "G28 and motion emitted by this module" table: its scenario's stock
  record shows the emissions, and the method it names holds the emission's strings in our source
  (an ast pin, so a row cannot lose its mapping).
With --deviation 16 a function's repr may read <cyfunction Q> in one record and <function Q> in
the other (klipper/deviations.md 16).
"""
import ast, re, sys

MOTION = re.compile(r'run_script_from_command\(|\.run_script\(|\.manual_move\(|\.set_position\(|\.run_probe\(|cmd_PROBE_ACCURACY\('
                    r'|homing_move\(|prtouch_(?:pres|step|apax)\.send\(|set_max_z_(?:accel|velocity)\(|\.fan_speed = '
                    r'|homing_speed = |homing_retract_(?:speed|dist) = |set_mesh\(|build_mesh\(|save_profile\(|finalize_callback\('
                    r'|multi_probe_(?:begin|end)\(\)|configfile\.set\(|register_callback\(|bed_mesh_calibate_state = |run_dis = '
                    r'|adjust_pos')

SET_VELOCITY = 'SET_VELOCITY_LIMIT ACCEL=%.3f ACCEL_TO_DECEL=%.3f VELOCITY=%.3f SQUARE_CORNER_VELOCITY=%f'
P = 'PRTouchEndstopWrapper.'
# (method, strings the method must hold, scenario, emissions its stock record must show), in the
# order of the decode's table: Z homing, probing outside G28, commands, mesh and platform.
ROWS = [
    ('_handle_home_rails_begin', ['BED_MESH_CLEAR', 'homing_speed', 'second_homing_speed', 'homing_retract_speed',
                                  'homing_retract_dist', 'M106 S0', 'M106 P2 S0', 'disturb_ctl', 'cmd_TEST_SWAP'],
     P + '_handle_home_rails_begin/z',
     ["run_script_from_command('BED_MESH_CLEAR')", 'rail_z.homing_speed = 5.0', 'rail_z.homing_retract_dist = 1',
      "run_script_from_command('M106 P2 S0')", 'stop_prtouch_pres.send([1, 0])', 'stop_prtouch_pres.send([1, 1])']),
    ('probe_prepare', ['wait_moves', 'cmd_start', 'seconds_to_clock', 'tri_fter', 'tri_hold', 'ded_tkms'], P + 'probe_prepare/board',
     ['cont_prtouch_step.send([6])', 'start_prtouch_pres.send([1, 60, 93750, 5, 1000, 800, 4000, 10000, 500, 128])',
      'start_prtouch_step.send([6, 46875])']),
    ('_handle_homing_move_end', ['set_position', 'create_gcode_command', 'run_probe', 'manual_move', 'check_reise'],
     P + '_handle_homing_move_end/fourth_try_agrees',
     ['toolhead.set_position([175.0, 175.0, 360.0, 0.0], homing_axes=[2])', 'probe.run_probe(', 'toolhead.manual_move(',
      'toolhead.set_position([175.0, 175.0, 0.029999999999972715, 0.0], homing_axes=[2])']),
    ('probe_finish', ['cmd_stop', 'get_bst_time', 'get_bst_zoft', 'g28_adjz', 'g29_adjz'], P + 'probe_finish/triggered',
     ['stop_prtouch_step.send([6])', 'stop_prtouch_pres.send([1, 1])', 'read_prtouch_pres.send([1, 2, 0, 0, 0])',
      'read_prtouch_step.send([6, 0, 0])']),
    ('_handle_home_rails_end', ['adjust_pos', 'stepper_z', 'g28_adjz', 'pos_home'], P + '_handle_home_rails_end/z',
     ["adjust_pos={'stepper_z': -0.031}"]),
    ('multi_probe_end', ['prec_get_zeor_z', 'BED_MESH_PROFILE LOAD="default"', 'disturb_ctl'], P + 'multi_probe_end/g28_reload_default',
     ['run_script_from_command(\'BED_MESH_PROFILE LOAD="default"\')']),
    ('multi_probe_end', ['prec_get_zeor_z'], P + 'multi_probe_end/g28_accuracy_check', ['-> PRTouchEndstopWrapper.prec_get_zeor_z()']),
    ('prec_get_zeor_z', ['NOZZLE_CLEAR HOT_MIN_TEMP=%.2f', 'set_position', 'run_probe', 'gcode_move'],
     P + 'prec_get_zeor_z/ok_only_on_last_try',
     ["run_script_from_command('NOZZLE_CLEAR HOT_MIN_TEMP=26.00')", 'toolhead.set_position([175.0, 175.0, 4.7, 0.0], homing_axes=[2])']),
    ('multi_probe_begin', ['disturb_ctl'], P + 'multi_probe_begin/plain_probe', ['-> PRTouchEndstopWrapper.disturb_ctl(True)']),
    ('disturb_ctl', ['fan_speed', 'delay_s'], P + 'disturb_ctl/set', ['heater_fan hotend_fan.fan_speed = 0.6']),
    ('probe_outlier_check', ['set_mesh', 'run_probe', 'gcode_move', 'tri_hold'], P + 'probe_outlier_check/one_outlier',
     ['bed_mesh.set_mesh(None)', 'probe.run_probe(', "run_script_from_command('G1 X174.75 Y175.25 Z1.01 F300.00'"]),
    ('multi_probe_end', ['build_mesh', 'set_mesh', 'save_profile'], P + 'multi_probe_end/g29_checked_mesh',
     ['z_mesh.build_mesh(', "bed_mesh.save_profile('default')"]),
    ('_handle_check_chamber_temp_comp', ['SET_GCODE_OFFSET Z_ADJUST=%f MOVE=1'], P + '_handle_check_chamber_temp_comp/start_above_max',
     ["run_script_from_command('SET_GCODE_OFFSET Z_ADJUST=0.005000 MOVE=1')"]),
    ('gcode_move', ['G1', ' %s%.2f', ' F%.2f', 'wait_moves'], P + 'gcode_move/xyze', ["run_script_from_command('G1 X"]),
    ('cmd_NOZZLE_CLEAR', ['BED_MESH_CLEAR', 'M106 S255', 'BOX_GO_TO_EXTRUDE_POS', 'M104 S%d',
                          'TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d', 'BOX_NOZZLE_CLEAN', 'SET_LIMITS',
                          'SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=30000', 'M106 S127', 'M109 S%d', 'RESTORE_LIMITS',
                          'BED_MESH_PROFILE LOAD="default"', 'run_probe', 'tri_hold'],
     P + 'cmd_NOZZLE_CLEAR/cold_mesh_active',
     ["run_script_from_command('M104 S180')", "run_script_from_command('G1 X185.00 Y355.50 Z-0.48 F6000.00'",
      "run_script_from_command('G1 X205.00 Y355.50 Z-0.48 F12000.00'", "run_script_from_command('M109 S140')",
      "run_script_from_command('RESTORE_LIMITS')", 'run_script_from_command(\'BED_MESH_PROFILE LOAD="default"\')']),
    ('cmd_SAFE_MOVE_Z', ['SET_KINEMATIC_POSITION Z=%f', 'HomingMove', 'homing_move', 'register_callback', 'tri_hold', 'run_dis'],
     P + 'cmd_SAFE_MOVE_Z/z_unhomed',
     ["run_script_from_command('SET_KINEMATIC_POSITION Z=360.000000')",
      'homing.HomingMove().homing_move([175.0, 175.0, 15.0, 0.0], 5.0, probe_pos=True, triggered=True, check_triggered=False)',
      'virtual_sdcard.run_dis = 4.5']),
    ('cmd_SAFE_MOVE_Z', ['cmd_stop', 'pause'], P + 'cmd_SAFE_MOVE_Z/swap_pulse',
     ['stop_prtouch_pres.send([1, 0])', 'stop_prtouch_pres.send([1, 1])']),
    ('cmd_TEST_REPROBE', ['G28', 'BED_MESH_CLEAR', SET_VELOCITY, 'set_max_z_accel', 'set_max_z_velocity', 'G1 X10 Y10 F18000',
                          'G1 Z200 F1800', 'M400', 'cmd_PROBE_ACCURACY'], P + 'cmd_TEST_REPROBE/defaults',
     ["run_script_from_command('G28')", 'toolhead.kin.set_max_z_accel(1000.0)', 'probe.cmd_PROBE_ACCURACY(',
      "run_script_from_command('G1 Z200 F1800')", 'toolhead.kin.set_max_z_velocity(20.0)']),
    ('cmd_TEST_SWAP', ['cmd_stop'], P + 'cmd_TEST_SWAP/pass',
     ['stop_prtouch_pres.send([1, 0])', 'stop_prtouch_step.send([6])', 'stop_prtouch_pres.send([1, 1])']),
    ('cmd_NEXT_HOMEZ_NACCU', ['g28_nacc'], P + 'cmd_NEXT_HOMEZ_NACCU/set', ['~ g28_nacc: False -> True']),
    ('cmd_TEST_PRES', ['cmd_start', 'cmd_read', 'cmd_stop'], 'PrtouchPres.cmd_TEST_PRES/triggered_second_poll',
     ['start_prtouch_pres.send([1, 60, 93750, 5, 1, 800, 4000, 10000, 500, 128])', 'stop_prtouch_pres.send([1, 1])']),
    ('cmd_READ_PRES', ['cmd_start', 'cmd_stop'], 'PrtouchPres.cmd_READ_PRES/two_frames',
     ['start_prtouch_pres.send([1, 60, 93750, 0, 0, 0, 128, 128, 0, 128])', 'stop_prtouch_pres.send([1, 1])']),
    ('cmd_TEST_PRES_AMPLITUDE', ['M104 S50', 'M104 S0', 'disturb_ctl', 'cmd_start', 'cmd_stop'],
     'PrtouchPres.cmd_TEST_PRES_AMPLITUDE/quiet',
     ["gcode.run_script_from_command('M104 S50')", "gcode.run_script_from_command('M104 S0')",
      'start_prtouch_pres.send([1, 60, 93750, 0, 0, 0, 128, 128, 0, 128])']),
    ('cmd_PRES_CHECK', ['cmd_start'], 'PrtouchApax.cmd_PRES_CHECK/run', ['start_prtouch_apax.send([1, 60, 93750])']),
    ('cmd_PRES_CHECK', ['cmd_stop'], 'PrtouchApax.cmd_PRES_CHECK/passed', ['stop_prtouch_apax.send([1])']),
    ('cmd_WAVE_APAX', ['cmd_start'], 'PrtouchApax.cmd_WAVE_APAX/run', ['start_prtouch_apax.send([1, 60, 93750])']),
    ('cmd_AUTO_APAX', ['M104 S%d', 'TEMPERATURE_WAIT SENSOR=extruder MINIMUM=%d MAXIMUM=%d', 'SET_PRESSURE_ADVANCE ADVANCE=%.3f',
                       SET_VELOCITY, 'G92 E0', 'M83', 'WAVE_APAX RUN=1', 'G1 E%.3f F%.3f', 'M82', 'WAVE_APAX RUN=0', 'G92 E%f'],
     'PrtouchApax.cmd_AUTO_APAX/extrude_only_no_data',
     ["run_script_from_command('M104 S220')", "run_script_from_command('SET_PRESSURE_ADVANCE ADVANCE=0.000')",
      "run_script_from_command('G1 E1.609 F502.893')", "run_script_from_command('G92 E5.000000')"]),
    ('cmd_AUTO_APAX', ['G92 E0\nM83\nG91\nWAVE_APAX RUN=1', 'G1 X%.2f F%.3f', 'G1 Y%.3f E%.3f F%.3f', 'G90\nM82\nWAVE_APAX RUN=0',
                       'gcode_move'],
     'PrtouchApax.cmd_AUTO_APAX/xy_moves_no_data',
     ["run_script_from_command('G1 X10.80 Y20.00 Z0.28 F6000.00'", "run_script_from_command('G1 Y34.560 E1.609 F10800.000')",
      "run_script_from_command('G90\\nM82\\nWAVE_APAX RUN=0')"]),
    ('cmd_AUTO_APAX', ['SAVE_CONFIG', 'set'], 'PrtouchApax.cmd_AUTO_APAX/analysis_stored_and_saved',
     ["configfile.set('prtouch default', 'sys_pavl', 3.0)", "run_script_from_command('SAVE_CONFIG')"]),
    ('cmd_TEST_APAX', ['AUTO_APAX RUN_TYPE=%d CUT_CONT=%d'], 'PrtouchApax.cmd_TEST_APAX/two_runs',
     ["run_script_from_command('AUTO_APAX RUN_TYPE=2 CUT_CONT=4')"]),
    ('platform_board_state_get', ['PRTOUCH_PLATFORM_DET', 'run_script'], P + 'platform_board_state_get/request',
     ["gcode.run_script('PRTOUCH_PLATFORM_DET')"]),
    ('cmd_BED_MESH_CALIBRATE', [SET_VELOCITY, 'set_max_z_accel', 'set_max_z_velocity', 'set_mesh', 'update_config',
                                'multi_probe_begin', 'finalize_callback', 'multi_probe_end', 'BED_MESH_OUTPUT',
                                'bed_mesh_calibate_state', 'set_z_temp_compensation_callbak'],
     P + 'cmd_BED_MESH_CALIBRATE/full_3x3',
     ['toolhead.kin.set_max_z_accel(1000.0)', 'bed_mesh.set_mesh(None)', 'probe.multi_probe_begin()', 'phelper.finalize_callback(',
      'probe.multi_probe_end()', "run_script_from_command('BED_MESH_OUTPUT')", 'virtual_sdcard.bed_mesh_calibate_state = True']),
    ('cmd_BED_MESH_CALIBRATE', ['probe_outlier_check', 'build_mesh', 'bed_mesh_fall_comp_diagonal', 'bed_mesh_fall_comp_axis'],
     P + 'cmd_BED_MESH_CALIBRATE/regional', ['z_mesh.build_mesh(', 'bed_mesh.set_mesh(<z_mesh>)']),
    ('probe_abnormal_retry', ['run_probe', 'gcode_move', 'quick_lift_speed'], P + 'cmd_BED_MESH_CALIBRATE/regional',
     ['probe.run_probe(', "run_script_from_command('G1 X5.00 Y5.00 Z5.00 F6000.00'"]),
    ('cmd_PRTOUCH_PLATFORM_DET', ['G28 Z', 'BED_MESH_CLEAR', 'BOX_GO_TO_EXTRUDE_POS', 'BOX_NOZZLE_CLEAN', 'SET_LIMITS', 'ZMAX_DIST',
                                  'M104 S0', SET_VELOCITY, 'run_probe'],
     P + 'cmd_PRTOUCH_PLATFORM_DET/board_present',
     ["run_script_from_command('G28 Z')", "run_script_from_command('BED_MESH_CLEAR')", 'probe.run_probe(',
      "run_script_from_command('M104 S0')"]),
    ('cmd_BED_MESH_CAL_LOOP', ['M104 S%f', 'M140 S%f', 'G28 Z', 'M109 S%f', 'M190 S%f', 'NOZZLE_CLEAR', 'NEXT_HOMEZ_NACCU',
                               'SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=3000', 'BED_MESH_CALIBRATE', 'G1 Z5 F600', 'M84',
                               'BOX_MOVE_TO_SAFE_POS', 'TURN_OFF_HEATERS'],
     P + 'cmd_BED_MESH_CAL_LOOP/two_passes',
     ["run_script_from_command('M104 S140.000000')", "run_script_from_command('BED_MESH_CALIBRATE')",
      "run_script_from_command('M84')", "run_script_from_command('TURN_OFF_HEATERS')"]),
    ('cmd_TEST_PRTOUCH', ['gcode_move', 'get_position'], P + 'cmd_TEST_PRTOUCH/moves',
     ["run_script_from_command('G1 X176.00 Y175.00 Z5.00 E0.00 F6000.00')"]),
    ('cmd_SET_TEMP_NOT_LINEAR', ['now_comp', 'temp_non_linaer_a'], P + 'cmd_SET_TEMP_NOT_LINEAR/coefficients',
     ['~ now_comp: 0 -> 0.181']),
    ('cmd_SET_CUMULATIVE_HEATING_TIME', ['temp_non_linaer_a'], P + 'cmd_SET_CUMULATIVE_HEATING_TIME/match',
     ['~ temp_non_linaer_a: 5.1e-06 -> 2e-06']),
    ('cmd_BED_MESH_PROFILE', ['cmd_BED_MESH_PROFILE', 'set_z_temp_compensation_callbak'], P + 'cmd_BED_MESH_PROFILE/loaded',
     ['mesh.set_z_temp_compensation_callbak(']),
]


def records(path, function_reprs):
    parts = re.split(r'(?m)^(?=== )', open(path).read())
    out = {}
    for p in parts:
        if p.startswith('== '):
            lines = [l.strip() for l in p.splitlines()[1:]]
            out[p.split('\n', 1)[0][3:]] = [l.replace('<cyfunction ', '<function ') if function_reprs else l for l in lines]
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
stock, ours = records(stock_path, rest != []), records(ours_path, rest != [])
motion = lambda rec: {name: [l for l in lines if MOTION.search(l)] for name, lines in rec.items()}
stock_motion, ours_motion = motion(stock), motion(ours)
strings = method_strings(source)
failed = []
for name in sorted(set(stock) & set(ours)):
    if stock_motion[name] != ours_motion[name]:
        failed.append(f'{name}: motion lines differ')
g28 = lambda rec: {l for lines in rec.values() for l in lines if 'G28' in l}
if not g28(stock_motion) or g28(stock_motion) != g28(ours_motion):
    failed.append(f'G28 emissions: stock {sorted(g28(stock_motion))}, ours {sorted(g28(ours_motion))}')
for method, held, scenario, emissions in ROWS:
    if scenario not in stock or scenario not in ours:
        failed.append(f'{scenario}: missing from a record')
        continue
    failed += [f'{scenario}: stock shows no {e!r}' for e in emissions if not any(e in l for l in stock[scenario])]
    failed += [f'{method}: our source lacks {s!r}' for s in held if s not in strings.get(method, set())]
for line in failed:
    print('FAIL', line)
print(f'{len(stock)} scenarios, {len(ROWS)} table rows: {"FAIL" if failed else "PASS"}')
sys.exit(bool(failed))
