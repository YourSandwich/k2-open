# Drive scenarios for prtouch_v3_wrapper (tests/harness/drive.py documents the format).
# Run against stock: tests/harness/run.sh tests/harness/drive.py prtouch_v3_wrapper stock tests/klipper/prtouch_v3_wrapper_scenarios.py
import ast, collections, configparser, itertools, math, os, shlex
import chelper, configfile, gcode, pins, stepper

BOARD_CFG = '/usr/share/klipper/config/F008_CR0CN240319C13/printer.cfg'


# The stock board's printer.cfg, parsed as configfile.py:271-274 parses it.
BOARD_FILE = configparser.RawConfigParser(strict=False, inline_comment_prefixes=(';', '#'))
BOARD_FILE.read(BOARD_CFG)


# Klipper's own pin parsing over the K2's two boards, as tests/harness/init_probe.py builds it. Each hands out oids from 0
# (mcu.py:969-971), each command lookup returns a stub named after the command, every other object is a fresh stub.
MCU, NOZZLE_MCU = stub('mcu'), stub('mcu nozzle_mcu')
PINS = pins.PrinterPins()
PINS.register_chip('mcu', MCU)
PINS.register_chip('nozzle_mcu', NOZZLE_MCU)
OBJECTS = {'pins': PINS, 'mcu': MCU, 'mcu nozzle_mcu': NOZZLE_MCU}
OIDS = {'mcu': itertools.count(), 'mcu nozzle_mcu': itertools.count()}


def lookup_object(name, *args, **kwargs):
    return OBJECTS[name] if name in OBJECTS else stub(name)


def command(msgformat, *args, **kwargs):
    return stub(msgformat.split()[0])


class Stepper:
    """The stock MCU_stepper getters (stepper.py:55-63, :110-113, :231-234) for a board stepper
    section: its step distance by stock parse_step_distance, an oid of its chip (steppers are
    configured before [prtouch_v3], so they take the chip's first oids), and its stepper kinematics
    allocated by stock chelper as setup_itersolve does (stepper.py:74-77)."""
    def __init__(self, section, chip, alloc_func, *params):
        config = configfile.ConfigWrapper(None, BOARD_FILE, {}, section)
        rotation_dist, steps_per_rotation = stepper.parse_step_distance(config)
        self._name, self._mcu, self._oid = section, OBJECTS[chip], next(OIDS[chip])
        self._step_dist = rotation_dist / steps_per_rotation
        ffi_main, ffi_lib = chelper.get_ffi()
        self._stepper_kinematics = ffi_main.gc(getattr(ffi_lib, alloc_func)(*params), ffi_lib.free)

    def is_active_axis(self, axis):
        ffi_main, ffi_lib = chelper.get_ffi()
        return ffi_lib.itersolve_is_active_axis(self._stepper_kinematics, axis.encode())

    def get_mcu(self):
        return self._mcu

    def get_name(self, short=False):
        return self._name[8:] if short and self._name.startswith('stepper_') else self._name

    def get_oid(self):
        return self._oid

    def get_step_dist(self):
        return self._step_dist


# corexy's get_steppers order and kinematics (kinematics/corexy.py:20-22, :60-61): rails x, y, z,
# with z1 on the z rail; the extruder's kinematics/extruder.py:22.
STEPPERS = [stub(name, Stepper(name, 'mcu', *kin)) for name, kin in (
    ('stepper_x', ('corexy_stepper_alloc', b'+')), ('stepper_y', ('corexy_stepper_alloc', b'-')),
    ('stepper_z', ('cartesian_stepper_alloc', b'z')), ('stepper_z1', ('cartesian_stepper_alloc', b'z')))]
# The extruder: its stepper, the heater's minimum extrusion temperature (stock heaters.py default
# 170) and the pressure advance currently set (0.04, the compiled apax_sys_pavl default).
OBJECTS['extruder'] = stub('extruder', heater=stub('extruder.heater', min_extrude_temp=170.),
                           extruder_stepper=stub('extruder.extruder_stepper', pressure_advance=0.04, stepper=stub(
                               'extruder.extruder_stepper.stepper',
                               Stepper('extruder', 'mcu nozzle_mcu', 'extruder_stepper_alloc'))))
# CLOCK_FREQ of both MCUs: 120000000 in the extracted data dictionaries (boot/dict/proof.txt).
CONSTANTS = {'CLOCK_FREQ': 120000000.}

INIT_SCRIPT = {'printer.lookup_object': lookup_object,
               'toolhead.get_kinematics().get_steppers': lambda: STEPPERS,
               **{f'{chip}.create_oid': lambda chip=chip: next(OIDS[chip]) for chip in OIDS},
               **{f'{chip}.get_constant_float': CONSTANTS.__getitem__ for chip in OIDS},
               **{f'{chip}.{lookup}': command for chip in OIDS
                  for lookup in ('lookup_command', 'lookup_query_command')}}

# The module's PR_ERR_CODE_* dicts as the surface has them (surface.txt), swapped in fresh for
# every scenario: check_reise edits the dict it is given, so the module's own must never be used.
ERRORS = {name: ast.literal_eval(value) for name, _, value in (
    line.rstrip('\n').partition(' = ') for line in open('/repo/tests/recorded/prtouch_v3_wrapper.surface.txt'))
    if name.startswith('PR_ERR_CODE_')}

# The stock board's required values (prtouch_v3_wrapper.surface.md, Commands):
# config/F008_CR0CN240319C13/printer.cfg:333, :334, :339 and :130.
REQUIRED = {'step_swap_pin': '!PC7', 'pres_cs0_pin': 'nozzle_mcu:PB13, nozzle_mcu:PB14',
            'pres_swap_pin': 'nozzle_mcu:PA15'}
PT = dict(cls='PRTouchEndstopWrapper', section='prtouch_v3', config=REQUIRED,
          sections={'extruder': {'step_pin': 'nozzle_mcu:PB5'}}, init_script=INIT_SCRIPT, globals=ERRORS)
# The whole board: its [prtouch_v3], [bed_mesh], [printer] and [extruder] (printer.cfg).
BOARD = dict(PT, config=dict(BOARD_FILE['prtouch_v3']),
             sections={name: dict(BOARD_FILE[name]) for name in ('bed_mesh', 'printer', 'extruder')})


def reinit(label, options, sections=PT['sections'], after=None):
    """__init__ run again on a config built as drive.py's make_config builds it, so the record
    holds every call construction makes (the object was built from PT first); sections in after
    follow [prtouch_v3] in the file, as SAVE_CONFIG's appended sections do."""
    fileconfig = configparser.RawConfigParser()
    fileconfig.read_dict({**sections, 'prtouch_v3': options, **(after or {})})
    config = stub('config', configfile.ConfigWrapper(stub('printer'), fileconfig, {}, 'prtouch_v3'),
                  error=configfile.ConfigWrapper.error)
    return dict(PT, name=f'PRTouchEndstopWrapper.__init__/{label}', call=('__init__', (config,)))


def gcmd(line):
    """A stock GCodeCommand for an extended command line, its parameters parsed as
    gcode.py:494-499 does for registered commands, traced as gcmd."""
    command, _, args = line.partition(' ')
    params = {k.upper(): v for k, v in (arg.split('=', 1) for arg in shlex.split(args))}
    return stub('gcmd', gcode.GCodeCommand(stub('gcode'), command, line, params, False))


def zipped(values):
    """values in unzip_data's stream form (PRTouchEndstopWrapper.unzip_data): the count, the
    2-bit length codes (byte length - 1) four to a byte counted back from data[ceil(n/4)], then
    each value's difference to the one before, little-endian signed."""
    codes, body, prev = [0] * math.ceil(len(values) / 4), b'', 0
    for i, v in enumerate(values):
        delta, prev = v - prev, v
        size = next(k for k in (1, 2, 3, 4) if -(1 << (8 * k - 1)) <= delta < 1 << (8 * k - 1))
        codes[i >> 2] |= (size - 1) << ((i & 3) * 2)
        body += delta.to_bytes(size, 'little', signed=True)
    return bytes([len(values)] + codes[::-1]) + body


def frame(ch, clocks, values, **fields):
    """A resault_prtouch_pres / resault_prtouch_step reply as msgproto hands it over."""
    return {'oid': 1, 'ch': ch, 'len': len(values), 'ticks': zipped(clocks), 'datas': zipped(values), **fields}


class SubStr(str):
    pass


class SubList(list):
    pass


def feed(*frames):
    """reactor.pause that hands the next frame to the pressure handler on each short wait (the
    0.05 s polls; reactor.monotonic is 100.0), as the serial reader delivers the samples a started
    acquisition streams."""
    frames = list(frames)

    def pause(waketime):
        if waketime < 101 and frames:
            target().pres._handle_resault(frames.pop(0))
        return waketime
    return pause


# The MCU clock: 32-bit clocks pass through, print time = clock / CLOCK_FREQ (mcu.py:1022-1031).
CLOCKS = {f'{chip}.{name}': fn for chip in ('mcu', 'mcu nozzle_mcu') for name, fn in (
    ('clock32_to_clock64', lambda clock: clock), ('clock_to_print_time', lambda clock: clock / 120000000.))}
# One sample every acq_tick 93750 (0.78125 ms at 120 MHz, the board's CS1237 rate).
TICKS = [12000000 + 93750 * k for k in range(8)]
RISING = [100, 102, 101, 105, 160, 260, 400, 600]
# Inputs whose arithmetic does not round-trip through short decimals: a port that associates or
# orders an operation differently from stock shows a different double in the record.
IRREGULAR = [1000003, 999871, 1000127, 1001233, 1013377, 1029001, 1061107, 1097777]
IRREGULAR_MESH = [[0.0123, -0.0457, 0.0789], [0.0311, 0.2719, -0.0087], [-0.0563, 0.0177, 0.0431]]


def apax_frame(ch, clocks, values, intervals):
    """A resault_prtouch_apax reply: pressure samples and the extruder step intervals in ticks."""
    return {'oid': 1, 'ch': ch, 'len': len(values), 'ticks': zipped(clocks), 'datas': zipped(values),
            'espds': zipped(intervals)}


def not_sensed():
    return ERRORS['PR_ERR_CODE_PRES_NOT_BE_SENSED']


# A homed toolhead at the APAX start position, with Creality's limit getters.
TOOLHEAD = dict(requested_accel_to_decel=10000., square_corner_velocity=10.,
                kin=stub('toolhead.kin', limits=[(-10., 352.5), (-6.2, 360.), (0., 360.)]))
APAX_SCRIPT = {**CLOCKS, 'mcu nozzle_mcu.seconds_to_clock': lambda t: int(t * 120000000.),
               'reactor.monotonic': 100.0, 'printer.is_shutdown': False, 'reactor.pause': 100.1,
               'toolhead.get_position': [10.8, 20., 0.28, 5.], 'toolhead.get_max_accel': 30000.,
               'toolhead.get_max_velocity_only': 800., 'extruder.get_heater': stub('heater', target_temp=220.,
                                                                                   smoothed_temp=218.),
               'cont_prtouch_step.send': {'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0}}
APAX_TOOLHEAD = stub('toolhead', **TOOLHEAD)
# What PrtouchApax._build_config sets on the board (S PrtouchApax._build_config/board).
APAX_BUILT = {'apax.mcu_freq': 120000000., 'apax.per_step_mm': 0.00215625, 'apax.toolhead': APAX_TOOLHEAD}
APAX_STATE = {**APAX_BUILT, 'apax.cmd_start': stub('start_prtouch_apax'), 'apax.cmd_stop': stub('stop_prtouch_apax'),
              'toolhead': APAX_TOOLHEAD, 'step.cmd_cnt': stub('cont_prtouch_step')}


# The Z rail as stock PrinterRail answers (printer.cfg [stepper_z]: -10..360, speeds 5, retract 5),
# X and Y rails by name only; the PrinterProbe with the board's [prtouch_v3] speed 5 (lift_speed
# defaults to it, probe.py).
RAILS = [stub('rail_x'), stub('rail_y'), stub('rail_z', homing_speed=5., second_homing_speed=5.,
                                                    homing_retract_speed=5., homing_retract_dist=5.)]
RAIL_SCRIPT = {'rail_x.get_name': 'stepper_x', 'rail_y.get_name': 'stepper_y', 'rail_z.get_name': 'stepper_z',
               'rail_z.get_range': (-10., 360.)}
HOMED = [(-10., 352.5), (-6.2, 360.), (-10., 360.)]


def toolhead(limits=HOMED):
    return stub('toolhead', square_corner_velocity=10.,
                kin=stub('toolhead.kin', limits=limits, rails=RAILS))


PROBE = stub('probe', speed=5., lift_speed=5., mcu_probe=stub('probe.mcu_probe'))


def probes(*results, chps=3):
    """probe.run_probe answers: each nested probing move ends in this module's probe_finish, which
    appends [x, y, buf_len - bst_indx - 1] to pro_idxs (probe_finish line 994); chps stands for
    that last value."""
    def run_probe(result):
        def answer(gcmd):
            target().pro_idxs.append(result[:2] + [chps])
            return result
        return answer
    return seq(*[run_probe(list(result)) for result in results])


class HomingState:
    """homing.Homing's adjust_pos as _handle_home_rails_end writes it, shown in the attribute diff."""
    def __init__(self):
        self.adjust_pos = {}

    def __repr__(self):
        return f'<homing_state adjust_pos={self.adjust_pos}>'
# A connected wrapper (what _build_config sets) with the reactor and step counters wait_moves needs.
CONNECTED = {'toolhead': toolhead(), 'probe': PROBE, 'step.cmd_cnt': stub('cont_prtouch_step'), 'step.acq_tkms': 0.390625,
             'heater': stub('heater', smoothed_temp=26., target_temp=0.), 'heater_fan': []}
CONNECTED_SCRIPT = {**CLOCKS, **RAIL_SCRIPT, 'reactor.monotonic': 100.0, 'printer.is_shutdown': False,
                    'reactor.pause': 100.1, 'toolhead.get_position': [175., 175., 0., 0.],
                    'cont_prtouch_step.send': {'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0},
                    'printer.command_error': lambda msg: RuntimeError(msg)}


# A 3 x 3 mesh probed in bed_mesh's zig-zag order (rows alternate direction), as phelper hands it.
PROBE_POINTS = [(5., 5.), (175., 5.), (345., 5.), (345., 175.), (175., 175.), (5., 175.), (5., 345.), (175., 345.), (345., 345.)]
FLAT = [[0.0, 0.01, 0.02], [0.01, 0.0, 0.01], [0.02, 0.01, 0.0]]
BUMP = [[0.0, 0.01, 0.02], [0.01, 0.5, 0.01], [0.02, 0.01, 0.0]]


def bed_mesh(mesh=None, profiles=(), matrix=FLAT):
    return stub('bed_mesh', pmgr=stub('bed_mesh.pmgr', profiles={name: {'points': FLAT} for name in profiles}),
                z_mesh=stub('z_mesh'), bmc=stub('bed_mesh.bmc'))


MESH_SCRIPT = {**CONNECTED_SCRIPT, 'z_mesh.get_probed_matrix': lambda: [list(row) for row in FLAT]}
MESH_STATE = {**CONNECTED, 'phelper': stub('phelper', probe_points=PROBE_POINTS, speed=100., lift_speed=10.),
              'heater_fan': [stub('heater_fan hotend_fan', fan_speed=0.6)]}


# channel A: a speed step and a pressure response, 6 samples.
APAX_T = [100.0, 101.0, 102.0, 104.0, 108.0, 116.0]
APAX_E = [0.0, 2.0, 0.5, 0.5, 2.0, 2.0]
APAX_D = [9.0, 10.0, 30.0, 20.0, 40.0, 70.0]
EXTRUDER_PA = stub('extruder', heater=stub('extruder.heater', min_extrude_temp=170.),
                   extruder_stepper=stub('extruder.extruder_stepper', pressure_advance=0.5))


# Mesh calibration: the probe helper, a mesh object, and stock bed_mesh's state. The mesh exists
# once stock probe_finalize (finalize_callback) has run, or from the start for the regional path.
PHELPER = stub('phelper', probe_points=PROBE_POINTS, speed=100., lift_speed=10., probe_offsets=(0., 0., 0.), results=[])
MESH = stub('mesh', probed_matrix=[list(row) for row in FLAT])
MESHED = {'done': False}
VSD = stub('virtual_sdcard', sdcard_dirname='/usr/share/klipper/klippy/gcodes')
CAL_STATE = {**MESH_STATE, 'phelper': PHELPER, 'pos_home': [175., 175.], 'heater_bed': stub('heater_bed', target_temp=60.), 'chamber_temp': None,
             'bed_mesh': stub('bed_mesh', bmc=stub('bed_mesh.bmc', probe_helper=PHELPER, mesh_min=(5., 5.), mesh_max=(345., 345.)),
                              pmgr=stub('bed_mesh.pmgr'), z_mesh=stub('z_mesh'))}
CAL_SCRIPT = {**MESH_SCRIPT, 'toolhead.get_max_accel': 20000., 'toolhead.get_max_accel_to_decel': 10000.,
              'toolhead.get_max_velocity_only': 600., 'toolhead.kin.get_max_z_velocity': 20., 'toolhead.kin.get_max_z_accel': 500.,
              'printer.lookup_object': lambda name, *a, **k: VSD if name == 'virtual_sdcard' else lookup_object(name),
              'probe.run_probe': probes(*[[175., 175., 0.01]] * 60),
              'phelper.finalize_callback': lambda offsets, results: MESHED.update(done=True),
              'bed_mesh.get_mesh': lambda: MESH if MESHED['done'] else None}
GCODE_FILE = '/usr/share/klipper/klippy/gcodes/part.gcode'


HOMING_STATE = HomingState()

SCENARIOS = [
    # The init variants of the surface (prtouch_v3_wrapper.surface.md, gate tree), with its exploration values.
    reinit('required', REQUIRED),
    reinit('board', BOARD['config'], BOARD['sections']),
    reinit('pres_use_hx711', {**REQUIRED, 'pres_use_hx711': 'True'}),
    reinit('pres_adc0_pin', {**REQUIRED, 'pres_adc0_pin': 'nozzle_mcu:PA0'}),
    reinit('tmc2209_stepper_z', REQUIRED, {**PT['sections'], 'tmc2209 stepper_z': {'uart_pin': 'PA0'}}),
    reinit('tmc2209_extruder', REQUIRED, {**PT['sections'], 'tmc2209 extruder': {'uart_pin': 'PA0'}}),
    reinit('prth_nag_zend', {**REQUIRED, 'prth_nag_zend': 'PA0'}),
    reinit('prth_nag_zend_PA10', {**REQUIRED, 'prth_nag_zend': 'PA10'}),
    reinit('chamber_temp_max_35', {**REQUIRED, 'chamber_temp_max': '35'}),
    reinit('prth_gas_calr_1', {**REQUIRED, 'prth_gas_calr': '1'}),
    # A second [prtouch*] section (std_prfs, __init__ 752-753), keyed as AUTO_APAX IS_SAVE writes it
    # (configfile.set('prtouch default', 'sys_pavl', ..)) and as PrtouchApax.__init__ 391 reads it.
    *[reinit(f'saved_prtouch_default_{label}', REQUIRED, after={'prtouch default': saved})
      for label, saved in (('as_written', {'sys_pavl': '0.07'}), ('as_read', {'apax_sys_pavl': '0.07', 'prth_nag_zpos': '1.5'}))],
    # pres_cfg_regs selects the CS1237 rate in bits 4-5 and so the compiled acq_tkms default; 44 and
    # 56 are the alternatives the board's comment names (printer.cfg:343), 12 and 28 the other codes.
    *[reinit(f'pres_cfg_regs_{regs}', {**REQUIRED, 'pres_cfg_regs': str(regs)}) for regs in (12, 28, 44, 56)],
    dict(PT, name='PRTouchEndstopWrapper.get_status/required', call=('get_status', (1000.,))),
    dict(BOARD, name='PRTouchEndstopWrapper.get_status/board', call=('get_status', (1000.,))),
    # surface.md gate tree: no pres_adc<n>_pin and no pres_cs<n>_pin; __init__ raises
    dict(PT, name='PRTouchEndstopWrapper.__init__/no_pres_pins',
         config={k: v for k, v in REQUIRED.items() if k != 'pres_cs0_pin'}, call=('get_status', (1000.,))),
    # The MCU config callbacks, run at connect (mcu.py:808-811), on the board's config.
    dict(BOARD, name='PrtouchStep.build_config/board', call=('step.build_config', ())),
    dict(BOARD, name='PrtouchPres._build_config/board', call=('pres._build_config', ())),
    dict(BOARD, name='PrtouchApax._build_config/board', call=('apax._build_config', ())),
    # Small helpers.
    dict(PT, name='PRTouchEndstopWrapper.get_suspended_det_status/init', call=('get_suspended_det_status', ())),
    dict(PT, name='PRTouchEndstopWrapper.run_script_from_command/showlog', call=('run_script_from_command', ('G28 Z',))),
    dict(PT, name='PRTouchEndstopWrapper.run_script_from_command/no_showlog',
         call=('run_script_from_command', ('G28 Z', False))),
    dict(PT, name='PRTouchEndstopWrapper.delay_s/running', call=('delay_s', (0.5,)), state={'toolhead': stub('toolhead')},
         script={'reactor.monotonic': 100.0, 'printer.is_shutdown': False, 'toolhead.get_last_move_time': 99.0,
                 'reactor.pause': 100.5}),
    dict(PT, name='PRTouchEndstopWrapper.delay_s/shutdown', call=('delay_s', (0.5,)), state={'toolhead': stub('toolhead')},
         script={'reactor.monotonic': 100.0, 'printer.is_shutdown': True}),
    # wait_moves polls cont_prtouch_step until resault_prtouch_step_cnt reports no pending steps.
    *[dict(PT, name=f'PRTouchEndstopWrapper.wait_moves/{label}', call=('wait_moves', ()),
           state={'toolhead': stub('toolhead'), 'step.cmd_cnt': stub('cont_prtouch_step')},
           script={'reactor.monotonic': 100.0, 'printer.is_shutdown': False, 'reactor.pause': 100.1,
                   'cont_prtouch_step.send': seq(*replies)})
      for label, replies in (
          ('idle', [{'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0}]),
          ('x_pending', [{'cnt_x': 3, 'cnt_y': 0, 'cnt_z': 0}, {'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0}]),
          ('y_pending', [{'cnt_x': 0, 'cnt_y': -2, 'cnt_z': 0}, {'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0}]),
          ('z_pending', [{'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 7}, {'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0}]))],
    dict(PT, name='PRTouchEndstopWrapper.platform_board_state_get/request',
         call=('platform_board_state_get', (stub('web_request'),))),
    dict(PT, name='PRTouchEndstopWrapper.register_chamber_temp_comp/ready', call=('register_chamber_temp_comp', ())),
    # unzip_data, the datas field of the resault_* responses: data[0] the count; 2-bit length
    # codes (value length - 1) four to a byte, counted back from data[ceil(n/4)]; then the values,
    # little-endian. delta_mixed codes 10, -300, -1, 70000, -5 with lengths 1, 2, 1, 3, 4.
    *[dict(PT, name=f'PRTouchEndstopWrapper.unzip_data/{label}', call=('unzip_data', args))
      for label, args in (
          ('empty', (b'\x00',)),
          ('one_byte', (bytes([1, 0, 5]),)),
          ('one_byte_negative', (bytes([1, 0, 0xff]),)),
          ('delta_mixed', (bytes([5, 3, 0x84, 10, 0xd4, 0xfe, 0xff, 0x70, 0x11, 0x01, 0xfb, 0xff, 0xff, 0xff]),)),
          ('delta_mixed_unsigned', (bytes([5, 3, 0x84, 10, 0xd4, 0xfe, 0xff, 0x70, 0x11, 0x01, 0xfb, 0xff, 0xff, 0xff]),
                                    False)))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.str_round/{label}', call=('str_round', args))
      for label, args in (('positive', (1.234, 2)), ('negative', (-1.235, 2)), ('zero', (0.0, 2)),
                          ('rounds_to_negative_zero', (-0.001, 2)), ('one_digit', (1.26, 1)),
                          ('rounds_to_zero_digits', (-0.4, 0)))],
    dict(PT, name='PRTouchEndstopWrapper.get_position_endstop/init', call=('get_position_endstop', ())),
    dict(PT, name='PRTouchEndstopWrapper.get_z_compensation_value/init', call=('get_z_compensation_value', ([100., 100., 0.],))),
    # gcode_move: the G1 line it runs, then wait_moves through the step counters.
    *[dict(PT, name=f'PRTouchEndstopWrapper.gcode_move/{label}', call=('gcode_move', args),
           state={'toolhead': stub('toolhead'), 'step.cmd_cnt': stub('cont_prtouch_step')},
           script={'reactor.monotonic': 100.0, 'printer.is_shutdown': False, 'reactor.pause': 100.1,
                   'cont_prtouch_step.send': {'cnt_x': 0, 'cnt_y': 0, 'cnt_z': 0}})
      for label, args in (('xyz', ([175., 175., 5.], 5.)), ('xyze', ([10., 20., 3., 1.5], 100.)),
                          ('z_only', ([None, None, 2.], 10.)), ('no_wait_no_log', ([175., 175., 5.], 5., False, False)),
                          ('wait_no_log', ([1., 2., 3.], 1., True, False)))],
    # The chamber temperature timer (klippy:ready): one scenario per branch, on the compiled
    # defaults chamber_temp_max 35, chamber_comp_inc 1, chamber_comp_value 0.005 (init.txt).
    *[dict(PT, name=f'PRTouchEndstopWrapper._handle_check_chamber_temp_comp/{label}',
           call=('_handle_check_chamber_temp_comp', (1000.,)),
           state={'chamber_temp_comp_status': on, 'chamber_temp': stub('chamber_temp') if sensor else None,
                  'print_stats': stub('print_stats', state=state), 'start_print_temp': start},
           script={'chamber_temp.get_temp': (now, 0.)})
      for label, on, sensor, state, now, start in (
          ('status_off', False, True, 'printing', 40., 30.),
          ('no_sensor', True, False, 'printing', 40., 30.),
          ('not_printing', True, True, 'standby', 40., 30.),
          ('below_max', True, True, 'printing', 34.9, 30.),
          ('small_rise', True, True, 'printing', 36., 35.5),
          ('start_below_27', True, True, 'printing', 40., 26.9),
          ('start_at_or_below_max', True, True, 'printing', 40., 30.),
          ('start_at_max', True, True, 'printing', 40., 35.),
          ('start_above_max', True, True, 'printing', 40., 35.5))],
    # print_msg: console answer gated by msg_show/force and a CHART title; the UDP copy with
    # prth_dbg_ippt set (a bare host, as the board's commented example printer.cfg:337), the
    # module's socket and time globals stubbed so nothing is sent and the clock is fixed.
    *[dict(PT, name=f'PRTouchEndstopWrapper.print_msg/{label}', call=('print_msg', args), state=state,
           globals={**ERRORS, 'socket': stub('socket', AF_INET=2, SOCK_DGRAM=2), 'time': stub('time')},
           script={'time.strftime': '12:34:56'})
      for label, args, state in (
          ('quiet', ('TITLE', 'text'), {}),
          ('forced', ('TITLE', 'text', True), {}),
          ('msg_show', ('TITLE', 'text'), {'msg_show': True}),
          ('chart_title', ('CHART_X', 'text', True), {}),
          ('udp_title', ('TITLE', 'text', True), {'dbg_ippt': '192.0.2.205'}),
          ('udp_chart_quiet', ('CHART_X', 'text'), {'dbg_ippt': '192.0.2.205'}),
          ('udp_chart_msg_show', ('CHART_X', 'text'), {'dbg_ippt': '192.0.2.205', 'msg_show': True}),
          ('udp_chart_forced', ('CHART_X', 'text', True), {'dbg_ippt': '192.0.2.205'}))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.check_reise/{label}', call=('check_reise', args),
           script={'printer.command_error': lambda msg: RuntimeError(msg)})
      for label, args in (
          ('not_raised', (False, 'PRES', {'msg': 'm'})),
          ('raised', (True, 'PRES', {'code': 'key762', 'msg': 'm {0}', 'values': []}, [1])),
          ('raised_default_vals', (True, 'STEP', {'code': 'key761', 'msg': 'm', 'values': []})),
          # The typed arguments title: str, err_code: dict, vals: list (DEVIATIONS 17).
          ('all_none', (False, None, None, None)),
          ('title_int_not_raised', (False, 1, {'msg': 'm'})),
          ('title_int', (True, 1, {'code': 'key762', 'msg': 'm', 'values': []})),
          ('title_str_subclass', (True, SubStr('PRES'), {'code': 'key762', 'msg': 'm', 'values': []})),
          ('err_code_tuple', (True, 'PRES', ('key762', 'm'))),
          ('err_code_dict_subclass', (True, 'PRES', collections.OrderedDict(code='key762', msg='m', values=[]))),
          ('vals_tuple', (True, 'PRES', {'code': 'key762', 'msg': 'm', 'values': []}, (1,))),
          ('vals_list_subclass', (True, 'PRES', {'code': 'key762', 'msg': 'm', 'values': []}, SubList([1]))))],
    # printer.objects at connect: the board's heater fans and chamber sensor (printer.cfg:180, :218,
    # :225), on a printer stub of the scenario's own so no attribute outlives it.
    dict(BOARD, name='PRTouchEndstopWrapper._build_config/board', call=('_build_config', ()),
         state={'printer': stub('printer', objects={name: stub(name) for name in (
             'heater_fan hotend_fan', 'heater_fan chamber_fan', 'temperature_sensor chamber_temp')})}),
    dict(BOARD, name='PRTouchEndstopWrapper._build_config/no_fans_no_chamber_temp', call=('_build_config', ()),
         state={'printer': stub('printer', objects={})}),
    # PrtouchPres: config commands with an ADC pin and CS pins together (both loops restart idx).
    dict(PT, name='PrtouchPres._build_config/adc_and_cs', config={**REQUIRED, 'pres_adc0_pin': 'nozzle_mcu:PA0'},
         call=('pres._build_config', ())),
    dict(PT, name='PrtouchPres._handle_resault/accumulate', call=('pres._handle_resault', (frame(0, TICKS[:4], RISING[:4]),)),
         script=CLOCKS),
    *[dict(PT, name=f'PrtouchPres._handle_resault/amplitude_{label}',
           call=('pres._handle_resault', (frame(0, TICKS[:5], values),)),
           state={'pres.test_pres_amplitude_loop_cnt': 2, 'pres.test_pres_amplitude_cnt': 3,
                  'pres.test_pres_amplitude_read_cnt': 4, 'pres.test_pres_amplitude_file': stub('csv'),
                  'pres.pres_diff_isOK_cnt': [0, 0, 0, 0], 'pres.pres_data_amplitude': [[], [], [], []]},
           script=CLOCKS)
      for label, values in (('quiet', [100, 101, 99, 102, 100]), ('noisy', [100, 5000, 99, 102, 100]))],
    dict(PT, name='PrtouchPres._handle_resault/amplitude_short', call=('pres._handle_resault', (frame(0, TICKS[:3], RISING[:3]),)),
         state={'pres.test_pres_amplitude_loop_cnt': 1, 'pres.test_pres_amplitude_read_cnt': 4}, script=CLOCKS),
    # get_bst_time: the header query (is_src=2) gives buf_len and the triggered-channel mask, then
    # the source pass (is_src=1; with msg_show also the filtered pass, is_src=0) per channel.
    *[dict(base, name=f'PrtouchPres.get_bst_time/{label}', call=('pres.get_bst_time', ()),
           state={'pres.cmd_read': stub('read_prtouch_pres'), **state},
           script={**CLOCKS, 'read_prtouch_pres.send': seq(*replies)})
      for label, base, state, replies in (
          ('rising', PT, {}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, RISING))),
          ('falling', PT, {}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, [-v for v in RISING]))),
          ('two_chunks', PT, {}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS[:5], RISING[:5]),
                                  frame(0, TICKS[5:], RISING[5:]))),
          ('not_triggered', PT, {}, ({'buf_len': 8, 'tri_chxs': 0}, frame(0, TICKS, RISING))),
          ('msg_show', PT, {'msg_show': True}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, RISING),
                                               frame(0, TICKS, RISING))),
          ('cal_fter_off', PT, {'pres.cal_fter': (0, 0, 0)}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, RISING))),
          ('cal_fter_smoothing', PT, {'pres.cal_fter': (5, 1, 0.5)},
           ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, RISING))),
          ('flat', PT, {}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, [100] * 8))),
          ('empty_buffer_triggered', PT, {}, ({'buf_len': 0, 'tri_chxs': 1},)),
          ('mask_outside_channels', PT, {}, ({'buf_len': 8, 'tri_chxs': 16}, frame(0, TICKS, RISING))))],
    # cmd_TEST_PRES: arm with the trigger thresholds, poll the header until a channel triggers.
    dict(BOARD, name='PrtouchPres.cmd_TEST_PRES/triggered_second_poll', call=('pres.cmd_TEST_PRES', (gcmd('TEST_PRES'),)),
         state={'pres.cmd_start': stub('start_prtouch_pres'), 'pres.cmd_stop': stub('stop_prtouch_pres'),
                'pres.cmd_read': stub('read_prtouch_pres'), 'toolhead': stub('toolhead')},
         script={**CLOCKS, 'mcu nozzle_mcu.seconds_to_clock': lambda t: int(t * 120000000.),
                 'reactor.monotonic': 100.0, 'printer.is_shutdown': False, 'reactor.pause': 100.1,
                 'read_prtouch_pres.send': seq({'tri_chxs': 0}, {'tri_chxs': 1}, {'buf_len': 8, 'tri_chxs': 1},
                                               frame(0, TICKS, RISING), frame(0, TICKS, RISING))}),
    # cmd_READ_PRES: acquisition without trigger values until channel 0 holds C samples.
    dict(BOARD, name='PrtouchPres.cmd_READ_PRES/two_frames', call=('pres.cmd_READ_PRES', (gcmd('READ_PRES C=6'),)),
         state={'pres.cmd_start': stub('start_prtouch_pres'), 'pres.cmd_stop': stub('stop_prtouch_pres'),
                'toolhead': stub('toolhead')},
         script={**CLOCKS, 'mcu nozzle_mcu.seconds_to_clock': lambda t: int(t * 120000000.),
                 'reactor.monotonic': 100.0, 'printer.is_shutdown': False,
                 'reactor.pause': feed(frame(0, TICKS[:4], RISING[:4]), frame(0, TICKS[4:], RISING[4:]))}),
    # cmd_TEST_PRES_AMPLITUDE: two rounds of 4 samples; the result directory is missing, so the
    # command's mkdir is recorded, not run (the file's directory comes from files).
    *[dict(BOARD, name=f'PrtouchPres.cmd_TEST_PRES_AMPLITUDE/{label}',
           call=('pres.cmd_TEST_PRES_AMPLITUDE', (gcmd('TEST_PRES_AMPLITUDE'),)),
           globals={**ERRORS, 'os': stub('os', os, path=stub('os.path', os.path))},
           files={'/mnt/UDISK/creality/userdata/pres_test/test_pres_amplitude.csv': ''},
           state={**CONNECTED, 'heater_fan': [stub('heater_fan hotend_fan', fan_speed=1.)],
                  'pres.cmd_start': stub('start_prtouch_pres'), 'pres.cmd_stop': stub('stop_prtouch_pres'),
                  'pres.test_pres_amplitude_cnt': 2, 'pres.test_pres_amplitude_read_cnt': 4},
           script={**CONNECTED_SCRIPT, 'mcu nozzle_mcu.seconds_to_clock': lambda t: int(t * 120000000.),
                   'os.path.exists': False, 'os.mkdir': None, 'reactor.pause': feed(*frames)})
      for label, frames in (
          ('quiet', (frame(0, TICKS[:5], [100, 101, 99, 102, 100]), frame(0, TICKS[:5], [100, 103, 99, 101, 100]))),
          ('quiet_and_noisy', (frame(0, TICKS[:5], [100, 101, 99, 102, 100]), frame(0, TICKS[:5], [100, 5000, 99, 102, 100]))),
          ('timeout', ()))],
    # PrtouchStep.get_bst_zoft: the z step positions around the pressure trigger time.
    *[dict(PT, name=f'PrtouchStep.get_bst_zoft/{label}', call=('step.get_bst_zoft', (bst_time,)),
           state={'step.cmd_read': stub('read_prtouch_step'), 'step.steppers': [None, None, stub('stepper_z')]},
           script={**CLOCKS, 'stepper_z.mcu_to_commanded_position': lambda steps: steps * 0.0025,
                   'read_prtouch_step.send': seq(*replies)})
      for label, bst_time, replies in (
          ('matched', -0.002, ({'buf_len': 8}, frame(0, TICKS, [800 - 4 * k for k in range(8)]))),
          ('no_pressure_trigger', -1, ({'buf_len': 8}, frame(0, TICKS, [800 - 4 * k for k in range(8)]))),
          ('two_chunks', -0.004, ({'buf_len': 8}, frame(0, TICKS[:3], [800, 796, 792]),
                                  frame(0, TICKS[3:], [788, 784, 780, 776, 772]))),
          ('empty_buffer', -0.002, ({'buf_len': 0},)))],
    # PrtouchApax._handle_resault: the APAX buffers (with the debug dump), the trim to 60 / acq_tkms
    # samples, zero step intervals, and PRES_CHECK's counting branch (chk_info[ch][5] True).
    *[dict(PT, name=f'PrtouchApax._handle_resault/{label}', call=('apax._handle_resault', (reply,)),
           state={**APAX_BUILT, **state}, script=CLOCKS)
      for label, reply, state in (
          ('buffers', apax_frame(0, TICKS[:4], RISING[:4], [1500, 1500, 0, 3000]), {}),
          ('debug_dump', apax_frame(0, TICKS[:3], RISING[:3], [1500, 1500, 1500]),
           {'msg_show': True, 'apax.dbg_file': [stub('apax_ch0')]}),
          ('trim', apax_frame(0, TICKS, RISING, [1500] * 8), {'apax.acq_tkms': 10.,
                                                             'apax.apax_time': [[0.] * 2, [], [], []],
                                                             'apax.apax_data': [[0] * 2, [], [], []],
                                                             'apax.apax_espd': [[0.] * 2, [], [], []]}),
          ('check_short', apax_frame(0, TICKS[:4], RISING[:4], [1500] * 4),
           {'apax.chk_info': [[268435455, -268435455, 0, 0, 0, True, []]]}),
          ('check_counting', apax_frame(0, TICKS, RISING, [1500] * 8),
           {'apax.chk_info': [[268435455, -268435455, 0, 0, 30, True, []]]}),
          ('second_channel_unchecked', apax_frame(1, TICKS[:2], RISING[:2], [1500] * 2), {}))],
    # PRES_CHECK (sensorless.cfg:201/203): arm, then evaluate the counted spread against pres_chk_hold.
    dict(PT, name='PrtouchApax.cmd_PRES_CHECK/run', call=('apax.cmd_PRES_CHECK', (gcmd('PRES_CHECK RUN=1'),)),
         state=APAX_STATE, script=APAX_SCRIPT),
    *[dict(PT, name=f'PrtouchApax.cmd_PRES_CHECK/{label}', call=('apax.cmd_PRES_CHECK', (gcmd('PRES_CHECK RUN=0'),)),
           state={**APAX_STATE, 'apax.chk_info': [chk]}, globals={**ERRORS, 'PR_ERR_CODE_PRES_NOT_BE_SENSED': err},
           script={**APAX_SCRIPT, 'printer.command_error': lambda msg: RuntimeError(msg)})
      for label, chk, err in (
          ('passed', [-9000, 9000, 1200, 2400, 40, True, [1, 2]], not_sensed()),
          ('not_sensed', [-100, 100, 0, 0, 40, True, []], not_sensed()),
          ('never_counted', [268435455, -268435455, 0, 0, 0, True, []], not_sensed()),
          ('not_sensed_second_time', [-100, 100, 0, 0, 40, True, []],
           {**not_sensed(), 'msg': 'Shutdown due to ' + not_sensed()['msg'], 'values': [0]}))],
    # WAVE_APAX: debug files (msg_show) under os.getcwd()/apax_data, named by the stubbed clock.
    dict(PT, name='PrtouchApax.cmd_WAVE_APAX/run', call=('apax.cmd_WAVE_APAX', (gcmd('WAVE_APAX RUN=1'),)),
         state=APAX_STATE, script=APAX_SCRIPT),
    dict(PT, name='PrtouchApax.cmd_WAVE_APAX/run_debug_files', call=('apax.cmd_WAVE_APAX', (gcmd('WAVE_APAX'),)),
         state={**APAX_STATE, 'msg_show': True, 'apax.dbg_file': [stub('old_file')]},
         globals={**ERRORS, 'datetime': stub('datetime')}, script={**APAX_SCRIPT, 'datetime.datetime.now().strftime': '2026-10-02_12-00-00'},
         files={'/usr/share/klipper/klippy/apax_data/2026-10-02_12-00-00_CH0.txt': None}),
    dict(PT, name='PrtouchApax.cmd_WAVE_APAX/stop', call=('apax.cmd_WAVE_APAX', (gcmd('WAVE_APAX RUN=0'),)),
         state={**APAX_STATE, 'apax.dbg_file': [stub('ch0_file'), stub('ch1_file')]}, script=APAX_SCRIPT),
    # AUTO_APAX entry branches; RUN_TYPE 1 and 2 run their moves and end at the analysis with no
    # buffered data (the WAVE_APAX it starts is a nested G-code, stubbed here).
    *[dict(PT, name=f'PrtouchApax.cmd_AUTO_APAX/{label}', call=('apax.cmd_AUTO_APAX', (gcmd(line),)),
           state={**APAX_STATE, **state}, script=APAX_SCRIPT)
      for label, line, state in (
          ('stored_filament', 'AUTO_APAX IDX_FILA=2', {'apax.pas_fila': {2: 0.035}}),
          ('unknown_filament_stop', 'AUTO_APAX IDX_FILA=3', {'apax.pas_fila': {2: 0.035}}),
          ('filament_zero_stop', 'AUTO_APAX IDX_FILA=0', {'apax.pas_fila': {0: 0.035}}),
          ('stop', 'AUTO_APAX', {}),
          ('too_cold', 'AUTO_APAX RUN_TYPE=1 NOZ_TEMP=160', {}),
          ('start_only', 'AUTO_APAX RUN_TYPE=3', {}),
          ('extrude_only_no_data', 'AUTO_APAX RUN_TYPE=1 CUT_CONT=2', {}),
          ('xy_not_homed', 'AUTO_APAX RUN_TYPE=2', {'apax.toolhead': stub('toolhead', **{**TOOLHEAD, 'kin': stub(
              'toolhead.kin', limits=[(1., -1.), (-6.2, 360.), (0., 360.)])})}),
          ('xy_moves_no_data', 'AUTO_APAX RUN_TYPE=2 CUT_CONT=3', {}),
          ('other_type_no_data', 'AUTO_APAX RUN_TYPE=4', {}))],
    *[dict(PT, name=f'PrtouchApax.cmd_TEST_APAX/{label}', call=('apax.cmd_TEST_APAX', (gcmd(line),)), script=APAX_SCRIPT)
      for label, line in (('nothing', 'TEST_APAX'), ('no_runs', 'TEST_APAX RUN_TYPE=1 RUN_CONT=0'),
                          ('two_runs', 'TEST_APAX RUN_TYPE=2 RUN_CONT=2 CUT_CONT=4'))],
    # Homing events (homing.py): the move handlers, the precise Z re-probe on homing_move_end.
    dict(PT, name='PRTouchEndstopWrapper._handle_homing_move_begin/log', call=('_handle_homing_move_begin', (stub('hmove'),))),
    dict(PT, name='PRTouchEndstopWrapper._handle_homing_move_end/not_full_movement',
         call=('_handle_homing_move_end', (stub('hmove'),)), state=CONNECTED, script=CONNECTED_SCRIPT),
    *[dict(BOARD, name=f'PRTouchEndstopWrapper._handle_homing_move_end/{label}', call=('_handle_homing_move_end', (stub('hmove'),)),
           state={**CONNECTED, 'z_full_movement_flag': True, **state},
           script={**CONNECTED_SCRIPT, 'probe.run_probe': probes(*[[175., 175., z] for z in zs])})
      for label, state, zs in (
          ('first_try_agrees', {}, (359.02,)),
          ('fourth_try_agrees', {}, (359.6, 359.05, 359.02, 359.03)),
          ('retries_exhausted', {'g28_retry_times': 2}, (359.6, 359.5)))],
    *[dict(BOARD, name=f'PRTouchEndstopWrapper._handle_home_rails_begin/{label}',
           call=('_handle_home_rails_begin', (stub('homing_state'), rails)),
           state={**CONNECTED, 'pres.cmd_stop': stub('stop_prtouch_pres'), 'step.cmd_stop': stub('stop_prtouch_step'),
                  'heater_fan': [stub('heater_fan hotend_fan', fan_speed=1.)]},
           script={**CONNECTED_SCRIPT, 'stop_prtouch_pres.send': seq({'expar1': 30}, {'expar1': 30}),
                   'stop_prtouch_step.send': seq({'expar0': 0, 'expar1': 31}, {'expar0': sta1, 'expar1': 31})})
      for label, rails, sta1 in (('xy', RAILS[:2], 1), ('z', RAILS[2:], 1), ('z_swap_fails', RAILS[2:], 0))],
    # recorded_homing_state is the scenario's own attribute, holding the object it passes in.
    *[dict(PT, name=f'PRTouchEndstopWrapper._handle_home_rails_end/{label}',
           call=('_handle_home_rails_end', (HOMING_STATE, rails)),
           state={**CONNECTED, 'g28_adjz': -0.031, 'recorded_homing_state': HOMING_STATE}, script=CONNECTED_SCRIPT)
      for label, rails in (('xy', RAILS[:2]), ('z', RAILS))],
    dict(PT, name='PRTouchEndstopWrapper._handle_motor_off/off', call=('_handle_motor_off', (12.5,)), state={'adj_matx': [[0.1]]}),
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.multi_probe_begin/{label}', call=('multi_probe_begin', ()),
           state={**CONNECTED, 'heater_fan': [stub('heater_fan hotend_fan', fan_speed=1.)], **state}, script=CONNECTED_SCRIPT)
      for label, state in (('g28', {'g28_stat': True}), ('g29', {'g29_stat': True}), ('plain_probe', {}))],
    # probe_prepare / probe_finish: the MCU start and stop around every probing move.
    dict(BOARD, name='PRTouchEndstopWrapper.probe_prepare/board', call=('probe_prepare', (stub('hmove'),)),
         state={**CONNECTED, 'pres.cmd_start': stub('start_prtouch_pres'), 'step.cmd_start': stub('start_prtouch_step')},
         script={**CONNECTED_SCRIPT, **{f'{chip}.seconds_to_clock': lambda t: int(t * 120000000.) for chip in ('mcu', 'mcu nozzle_mcu')}}),
    dict(PT, name='PRTouchEndstopWrapper.probe_finish/triggered', call=('probe_finish', (stub('hmove'),)),
         state={**CONNECTED, 'pres.cmd_stop': stub('stop_prtouch_pres'), 'step.cmd_stop': stub('stop_prtouch_step'),
                'pres.cmd_read': stub('read_prtouch_pres'), 'step.cmd_read': stub('read_prtouch_step'),
                'step.steppers': [None, None, stub('stepper_z')]},
         script={**CONNECTED_SCRIPT, 'stepper_z.mcu_to_commanded_position': lambda steps: steps * 0.0025,
                 'read_prtouch_pres.send': seq({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, RISING)),
                 'read_prtouch_step.send': seq({'buf_len': 8}, frame(0, TICKS, [800 - 4 * k for k in range(8)]))}),
    # disturb_ctl: the heater fan lowered to prth_min_fans while probing (board 0.6).
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.disturb_ctl/{label}', call=('disturb_ctl', (is_set,)),
           state={**CONNECTED, 'heater_fan': fans, **state}, script=CONNECTED_SCRIPT)
      for label, is_set, fans, state in (
          ('set', True, [stub('heater_fan hotend_fan', fan_speed=1.)], {}),
          ('set_no_fans', True, [], {}),
          ('set_no_min_fans', True, [stub('heater_fan hotend_fan', fan_speed=1.)], {'min_fans': None}),
          ('set_while_on', True, [stub('heater_fan hotend_fan', fan_speed=0.6)], {'on_turb': True}),
          ('clear', False, [stub('heater_fan hotend_fan', fan_speed=0.6)], {'on_turb': True, 'bak_fans': 1.}),
          ('clear_while_off', False, [stub('heater_fan hotend_fan', fan_speed=1.)], {}))],
    # Temperature compensation (prth_tmp_comp default (26, 300, 0, 0.135); the non-linear model).
    *[dict(PT, name=f'PRTouchEndstopWrapper.get_temperature_compensate/{label}', call=('get_temperature_compensate', (t,)))
      for label, t in (('room', 26.), ('mid', 163.), ('above_range', 350.), ('below_range', 0.))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.get_temp_compensate/{label}', call=('get_temp_compensate', args))
      for label, args in (('cooler', (200., 220.)), ('equal', (220., 220.)), ('hotter', (220., 30.)),
                          ('clamped', (400., 30.)), ('int_temps', (220, 30)))],
    dict(PT, name='PRTouchEndstopWrapper.calc_z/unset', call=('calc_z', (100., 100.))),
    *[dict(PT, name=f'PRTouchEndstopWrapper.get_z_now_comp/{label}', call=('get_z_now_comp', ()),
           state={'print_stats': stub('print_stats', state=state), 'heater': stub('heater', target_temp=target),
                  'g28_temp': 30., 'lst_temp': last, **extra})
      for label, state, target, last, extra in (
          ('not_printing', 'standby', 220., 0, {}),
          ('printing_target_changed', 'printing', 220., 0, {}),
          ('paused_target_changed_linear', 'paused', 220., 0, {'enable_not_linear_comp': False}),
          ('printing_target_unchanged', 'printing', 220., 220., {'now_comp': 0.05}),
          ('no_print_stats', None, 220., 0, {'print_stats': None}))],
    # prec_get_zeor_z (G28 accuracy check): three probes per try, accepted within prth_g28_prec.
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.prec_get_zeor_z/{label}', call=('prec_get_zeor_z', args),
           state={**CONNECTED, 'pos_home': [175., 175.], **state},
           script={**CONNECTED_SCRIPT, 'probe.run_probe': probes(*[[175., 175., z] for z in zs]),
                   'toolhead.get_position': [175., 175., 5., 0.]})
      for label, args, state, zs in (
          ('disabled', (), {'enable_accu_g28': False}, ()),
          ('first_try_ok', (), {'pro_idxs': []}, (0.002, -0.001, 0.0)),
          ('ok_only_on_last_try', (2,), {'accu_g28_retry_times': 2}, (0.3, 0.3, 0.3, 0.001, 0.0, 0.002, 0.0, 0.0, 0.0,
                                                                      0.0, 0.0, 0.0)),
          ('rounds_exhausted', (1,), {'accu_g28_retry_times': 1}, (0.3, 0.3, 0.3)))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.cmd_TEST_SWAP/{label}', call=('cmd_TEST_SWAP', (None,)),
           state={'pres.cmd_stop': stub('stop_prtouch_pres'), 'step.cmd_stop': stub('stop_prtouch_step')},
           script={'stop_prtouch_pres.send': seq({'expar1': 30}, {'expar1': 30}),
                   'stop_prtouch_step.send': seq({'expar0': sta0, 'expar1': 31}, {'expar0': sta1, 'expar1': 31})})
      for label, sta0, sta1 in (('pass', 0, 1), ('stuck_high', 1, 1), ('stuck_low', 0, 0))],
    dict(PT, name='PRTouchEndstopWrapper.cmd_NEXT_HOMEZ_NACCU/set', call=('cmd_NEXT_HOMEZ_NACCU', (gcmd('NEXT_HOMEZ_NACCU'),))),
    # SAFE_MOVE_Z: STA=0 pulses the swap pin; STA=1 schedules syn_probe, run here at once.
    dict(PT, name='PRTouchEndstopWrapper.cmd_SAFE_MOVE_Z/swap_pulse', call=('cmd_SAFE_MOVE_Z', (gcmd('SAFE_MOVE_Z'),)),
         state={'pres.cmd_stop': stub('stop_prtouch_pres')}, script={'reactor.monotonic': 100.0}),
    *[dict(PT, name=f'PRTouchEndstopWrapper.cmd_SAFE_MOVE_Z/{label}', call=('cmd_SAFE_MOVE_Z', (gcmd(line),)),
           state={**CONNECTED, 'toolhead': toolhead(limits), 'vir_sdcd': stub('virtual_sdcard', run_dis=1.5)},
           globals={**ERRORS, 'homing': stub('homing')},
           script={**CONNECTED_SCRIPT, 'reactor.register_callback': lambda cb: cb(100.0),
                   'printer.lookup_object': lambda name, *a, **k: PROBE if name == 'probe' else lookup_object(name),
                   'toolhead.get_position': seq([175., 175., 5., 0.], [175., 175., 5., 0.], [175., 175., 9.5, 0.])})
      for label, line, limits in (
          ('probe_up', 'SAFE_MOVE_Z STA=1', HOMED),
          ('probe_down_clamped', 'SAFE_MOVE_Z STA=1 DIS=-50 SPD=2 RDO=1.5', HOMED),
          ('z_unhomed', 'SAFE_MOVE_Z STA=1', HOMED[:2] + [(1., -1.)]),
          ('xy_unhomed', 'SAFE_MOVE_Z STA=1', [(1., -1.)] + HOMED[1:]))],
    # TEST_REPROBE: G28, PROBE_ACCURACY rounds with corner and Z moves, a CSV under
    # os.getcwd()/home_probedata named by the (stubbed) clock and the nozzle temperature.
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.cmd_TEST_REPROBE/{label}', call=('cmd_TEST_REPROBE', (gcmd(line),)),
           state={**CONNECTED, 'probe': stub('probe', speed=5.)},
           globals={**ERRORS, 'datetime': stub('datetime')},
           script={**CONNECTED_SCRIPT, 'datetime.datetime.now().strftime': '2026-10-02_12-00-00',
                   'toolhead.get_max_accel': 20000., 'toolhead.get_max_accel_to_decel': 10000.,
                   'toolhead.get_max_velocity_only': 600., 'toolhead.kin.get_max_z_velocity': 20.,
                   'toolhead.kin.get_max_z_accel': 500.,
                   'probe.cmd_PROBE_ACCURACY': (0.012, -0.004, 0.016, 0.004, 0.003, 0.005,
                                                [[175., 175., 0.012], [175., 175., -0.004]])},
           files={f'/usr/share/klipper/klippy/home_probedata/{name}2026-10-02_12-00-00probedata.csv': None})
      for label, line, name in (('defaults', 'TEST_REPROBE', '26C_XY_Z_'),
                                ('no_moves_two_rounds', 'TEST_REPROBE C=2 XY=0 Z=0 RDIST=3', '26C_'))],
    # multi_probe_end (PrinterProbe, after home_rails_end): G28 tail, G29 mesh check, plain probe.
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.multi_probe_end/{label}', call=('multi_probe_end', ()),
           state={**MESH_STATE, 'bed_mesh': bed_mesh(profiles=profiles), **state},
           script={**MESH_SCRIPT, 'bed_mesh.get_mesh': mesh, 'probe.run_probe': probes([175., 175., 0.0])})
      for label, state, mesh, profiles in (
          ('g28_reload_default', {'g28_stat': True, 'on_turb': True, 'bak_fans': 1.}, None, ('default',)),
          ('g28_mesh_active', {'g28_stat': True}, stub('z_mesh'), ('default',)),
          ('g28_no_profile', {'g28_stat': True}, None, ()),
          ('g28_accuracy_check', {'g28_stat': True, 'g28_nacc': True, 'enable_accu_g28': False}, None, ()),
          ('g29_checked_mesh', {'g29_stat': True, 'err_trys': 0}, None, ()),
          ('plain_probe', {'on_turb': True, 'bak_fans': 1.}, None, ()),
          ('during_calibration', {'on_turb': True, 'isCalibrateFlg': True}, None, ()))],
    # probe_outlier_check: re-probe points off the filtered mesh (prth_err_*), the Gaussian filter.
    *[dict(base, name=f'PRTouchEndstopWrapper.probe_outlier_check/{label}', call=('probe_outlier_check', (matrix,)),
           state={**MESH_STATE, 'bed_mesh': bed_mesh(), **state},
           script={**MESH_SCRIPT, 'probe.run_probe': probes(*[[175., 175., 0.012]] * 15),
                   'toolhead.get_position': [175., 175., 5., 0.]})
      for label, base, state, matrix in (
          ('no_checks', BOARD, {'err_trys': 0}, [list(row) for row in BUMP]),
          ('flat', BOARD, {'err_trys': 2}, [list(row) for row in FLAT]),
          ('one_outlier', BOARD, {'err_trys': 2, 'err_vari': 1}, [list(row) for row in BUMP]),
          ('gauss_filter', dict(BOARD, config={**BOARD['config'], 'prth_gas_calr': '1'}), {'err_trys': 0},
           [list(row) for row in BUMP]))],
    # NOZZLE_CLEAR: abort when unhomed; else heat, probe the left pad three times, wipe, cool.
    dict(BOARD, name='PRTouchEndstopWrapper.cmd_NOZZLE_CLEAR/unhomed', call=('cmd_NOZZLE_CLEAR', (gcmd('NOZZLE_CLEAR'),)),
         state={**MESH_STATE, 'toolhead': toolhead([(1., -1.)] + HOMED[1:])}, script=MESH_SCRIPT),
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.cmd_NOZZLE_CLEAR/{label}', call=('cmd_NOZZLE_CLEAR', (gcmd(line),)),
           state={**MESH_STATE, 'bed_mesh': bed_mesh(), 'clr_cnt': 3, 'heater': stub('heater', smoothed_temp=temp)},
           globals={**ERRORS, 'random': stub('random')},
           script={**MESH_SCRIPT, 'random.uniform': 2.5, 'bed_mesh.get_mesh': mesh,
                   'probe.run_probe': probes([152.5, 355., 0.11], [155.5, 355., 0.12], [158.5, 355., 0.13]),
                   'toolhead.get_max_accel': 20000., 'toolhead.get_max_accel_to_decel': 10000.,
                   'toolhead.get_max_velocity_only': 600.})
      for label, line, temp, mesh in (
          ('cold_mesh_active', 'NOZZLE_CLEAR', 26., stub('z_mesh')),
          ('hot_no_mesh', 'NOZZLE_CLEAR HOT_MIN_TEMP=150 HOT_MAX_TEMP=200 COUNT=2', 230., None))],
    # AUTO_APAX's analysis (622-716) on synthetic buffers, RUN_TYPE=4 (no moves, both speeds 1):
    # max_pavl (2, 3) and acq_tkms 1000 make fifo_cnt 5; pressure advance 0.5 before the run.
    *[dict(PT, name=f'PrtouchApax.cmd_AUTO_APAX/analysis_{label}', call=('apax.cmd_AUTO_APAX', (gcmd('AUTO_APAX RUN_TYPE=4 NOZ_TEMP=220'),)),
           state={**APAX_STATE, 'apax.max_pavl': [2.0, 3.0], 'apax.acq_tkms': 1000.0, 'apax.cal_fter': (0, 0),
                  'apax.ned_hold': 0, 'apax.oft_rest': 0.0, 'apax.apax_time': times, 'apax.apax_espd': espds,
                  'apax.apax_data': datas, **state},
           script={**APAX_SCRIPT, 'printer.lookup_object': lambda name, *a, **k: EXTRUDER_PA if name == 'extruder' else lookup_object(name)})
      for label, times, espds, datas, state in (
          ('one_channel', [APAX_T, [], [], []], [APAX_E, [], [], []], [APAX_D, [], [], []], {}),
          ('empty_first_channel', [APAX_T, APAX_T, [], []], [[], APAX_E, [], []], [[], APAX_D, [], []], {}),
          ('falling_data', [APAX_T, [], [], []], [APAX_E, [], [], []], [[9.0, 10.0, 30.0, 80.0, 40.0, 70.0], [], [], []], {}),
          ('despike', [APAX_T, [], [], []], [APAX_E, [], [], []], [APAX_D, [], [], []], {'apax.cal_fter': (1, 0)}),
          ('speed_rounding', [APAX_T, [], [], []], [[0.0, 2.0, 0.5, 0.5, 2.04, 2.0], [], [], []], [APAX_D, [], [], []], {}),
          ('no_extrusion', [APAX_T, [], [], []], [APAX_E, [], [], []], [APAX_D, [], [], []], {'apax.ned_hold': 1}),
          ('stored_per_filament', [APAX_T, [], [], []], [APAX_E, [], [], []], [APAX_D, [], [], []], {}),
          ('saved', [APAX_T, [], [], []], [APAX_E, [], [], []], [APAX_D, [], [], []], {}))
      if label not in ('stored_per_filament', 'saved')],
    dict(PT, name='PrtouchApax.cmd_AUTO_APAX/analysis_stored_per_filament',
         call=('apax.cmd_AUTO_APAX', (gcmd('AUTO_APAX RUN_TYPE=4 NOZ_TEMP=220 IDX_FILA=3'),)),
         state={**APAX_STATE, 'apax.max_pavl': [2.0, 3.0], 'apax.acq_tkms': 1000.0, 'apax.cal_fter': (0, 0),
                'apax.ned_hold': 0, 'apax.oft_rest': 0.0, 'apax.apax_time': [APAX_T, [], [], []],
                'apax.apax_espd': [APAX_E, [], [], []], 'apax.apax_data': [APAX_D, [], [], []]},
         script={**APAX_SCRIPT, 'printer.lookup_object': lambda name, *a, **k: EXTRUDER_PA if name == 'extruder' else lookup_object(name)}),
    dict(PT, name='PrtouchApax.cmd_AUTO_APAX/analysis_stored_and_saved',
         call=('apax.cmd_AUTO_APAX', (gcmd('AUTO_APAX RUN_TYPE=4 NOZ_TEMP=220 IDX_FILA=3 IS_SAVE=1'),)),
         state={**APAX_STATE, 'apax.max_pavl': [2.0, 3.0], 'apax.acq_tkms': 1000.0, 'apax.cal_fter': (0, 0),
                'apax.ned_hold': 0, 'apax.oft_rest': 0.0, 'apax.apax_time': [APAX_T, [], [], []],
                'apax.apax_espd': [APAX_E, [], [], []], 'apax.apax_data': [APAX_D, [], [], []]},
         script={**APAX_SCRIPT, 'printer.lookup_object': lambda name, *a, **k: EXTRUDER_PA if name == 'extruder' else lookup_object(name)}),
    dict(PT, name='PrtouchApax.cmd_AUTO_APAX/analysis_saved', call=('apax.cmd_AUTO_APAX', (gcmd('AUTO_APAX RUN_TYPE=4 NOZ_TEMP=220 IS_SAVE=1'),)),
         state={**APAX_STATE, 'apax.max_pavl': [2.0, 3.0], 'apax.acq_tkms': 1000.0, 'apax.cal_fter': (0, 0),
                'apax.ned_hold': 0, 'apax.oft_rest': -5.0, 'apax.apax_time': [APAX_T, [], [], []],
                'apax.apax_espd': [APAX_E, [], [], []], 'apax.apax_data': [APAX_D, [], [], []]},
         script={**APAX_SCRIPT, 'printer.lookup_object': lambda name, *a, **k: EXTRUDER_PA if name == 'extruder' else lookup_object(name)}),
    # At the compiled defaults the APAX ring keeps int(60.0 / acq_tkms) = 76 samples (trimmed once
    # past 91) while the analysis needs fifo_cnt = int(0.26 * 1.1 / 0.00078125) = 366.
    dict(PT, name='PrtouchApax._handle_resault/default_ring_100_samples',
         call=('apax._handle_resault', (apax_frame(0, [12000000 + 93750 * k for k in range(100)], [100 + k for k in range(100)],
                                                   [1500] * 100),)),
         state=APAX_BUILT, script=CLOCKS),
    dict(PT, name='PrtouchApax.cmd_AUTO_APAX/defaults_ring_too_short', call=('apax.cmd_AUTO_APAX', (gcmd('AUTO_APAX RUN_TYPE=4'),)),
         state={**APAX_STATE, 'apax.apax_time': [[0.1 + k / 1280. for k in range(76)], [], [], []],
                'apax.apax_espd': [[172.5] * 76, [], [], []], 'apax.apax_data': [list(range(76)), [], [], []]},
         script=APAX_SCRIPT),
    # Mesh commands. BED_MESH_CALIBRATE: the full spiral on [bed_mesh] probe_count, or
    # the regional pass from the print file's ; MINX/MINY/MAXX/MAXY header on a loaded mesh.
    *[dict(dict(BOARD, sections={**BOARD['sections'], 'bed_mesh': {**BOARD['sections']['bed_mesh'], 'probe_count': count}}),
           name=f'PRTouchEndstopWrapper.cmd_BED_MESH_CALIBRATE/{label}', call=('cmd_BED_MESH_CALIBRATE', (gcmd(line),)),
           state={**CAL_STATE, **({'chamber_temp': stub('chamber_temp')} if label == 'full_3x3_chamber' else {})}, files=files,
           globals={**ERRORS, 'time': stub('time')},
           script={**CAL_SCRIPT, 'chamber_temp.get_temp': seq((30.5, 0.), (31.5, 0.)), 'time.time': seq(1000.0, 1004.5),
                   **({'bed_mesh.get_mesh': MESH} if regional else {})})
      for label, line, count, regional, files in (
          ('full_3x3', 'BED_MESH_CALIBRATE', '3,3', False, {}),
          ('full_3x3_chamber', 'BED_MESH_CALIBRATE', '3,3', False, {}),
          ('full_even_count', 'BED_MESH_CALIBRATE', '4,4', False, {}),
          ('full_empty_profile', 'BED_MESH_CALIBRATE PROFILE=" "', '3,3', False, {}),
          ('regional', f'BED_MESH_CALIBRATE GCODE_FILE={GCODE_FILE}', '3,3', True,
           {GCODE_FILE: '; generated\n; MINX = 150.5\n; MINY = 120\n; MAXX = 200\n; MAXY = 220.25\nG1 X0\n; MINX = 1\n'}),
          ('regional_out_of_range', f'BED_MESH_CALIBRATE GCODE_FILE={GCODE_FILE}', '3,3', True,
           {GCODE_FILE: '; MINX = -5\n; MAXX = 400\nG0 X0\n'}),
          ('regional_missing_file', f'BED_MESH_CALIBRATE GCODE_FILE={GCODE_FILE}', '3,3', True, {GCODE_FILE: None}),
          ('gcode_file_no_mesh', f'BED_MESH_CALIBRATE GCODE_FILE={GCODE_FILE}', '3,3', False, {GCODE_FILE: '; MINX = 150\nG1\n'}))],
    *[dict(BOARD, name=f'PRTouchEndstopWrapper.cmd_PRTOUCH_PLATFORM_DET/{label}', call=('cmd_PRTOUCH_PLATFORM_DET', (gcmd('PRTOUCH_PLATFORM_DET'),)),
           state={**CAL_STATE, 'platform_det_retry': retries, 'bed_mesh': bed_mesh()},
           script={**CAL_SCRIPT, 'bed_mesh.get_mesh': MESH,
                   'probe.run_probe': probes(*[[175., 175., z] for z in zs], chps=4)})
      for label, retries, zs in (
          ('board_present', 3, (0.1, 0.11, 0.12, 0.0, -0.01, 0.01)),
          ('board_absent', 3, (0.1, 0.11, 0.12, -2.4, -2.5, -2.45)),
          ('undecided', 2, (0.1, 0.11, 0.12, -1.0, -1.1, -1.05) * 2),
          ('fp_irregular', 3, (0.1137, 0.1029, 0.1211, 0.0071, -0.0133, 0.0059)))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.cmd_SET_TEMP_NOT_LINEAR/{label}', call=('cmd_SET_TEMP_NOT_LINEAR', (gcmd(line),)),
           state={'heater': stub('heater', target_temp=220.), 'g28_temp': 30.})
      for label, line in (('defaults', 'SET_TEMP_NOT_LINEAR'), ('fixed_comp', 'SET_TEMP_NOT_LINEAR COMP_Z=0.3'),
                          ('coefficients', 'SET_TEMP_NOT_LINEAR A=0.00001 B=0.001 C=0'))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.cmd_TEST_BED_MESH_CAL/{label}', call=('cmd_TEST_BED_MESH_CAL', (gcmd(line),)),
           state={'heater': stub('heater', smoothed_temp=60.), **state}, globals={**ERRORS, 'datetime': stub('datetime')},
           script={'datetime.datetime.now().strftime': '2026-10-02_12-00-00'},
           files={'/usr/share/klipper/klippy/bed_mesh_data/60C_2026-10-02_12-00-00bed_mesh_data.csv': None})
      for label, line, state in (('open', 'TEST_BED_MESH_CAL RUN=1', {}),
                                 ('already_open', 'TEST_BED_MESH_CAL RUN=1', {'bed_mesh_save_file': stub('csv'), 'bed_mesh_save_file_conut': 4}),
                                 ('close', 'TEST_BED_MESH_CAL', {'bed_mesh_save_file': stub('csv'), 'bed_mesh_save_file_conut': 4}),
                                 ('close_none_open', 'TEST_BED_MESH_CAL RUN=0', {}))],
    *[dict(PT, name=f'PRTouchEndstopWrapper.cmd_BED_MESH_PROFILE/{label}', call=('cmd_BED_MESH_PROFILE', (gcmd('BED_MESH_PROFILE LOAD=default'),)),
           state={'bed_mesh': bed_mesh()}, script={'bed_mesh.get_mesh': mesh})
      for label, mesh in (('loaded', MESH), ('no_mesh', None))],
    dict(PT, name='PRTouchEndstopWrapper.cmd_TEST_PRTOUCH/moves', call=('cmd_TEST_PRTOUCH', (gcmd('TEST_PRTOUCH'),)),
         state=CONNECTED, globals={**ERRORS, 'time': stub('time')},
         script={**CONNECTED_SCRIPT, 'time.time': seq(1000.0, 1002.5), 'toolhead.get_position': lambda: [175., 175., 5., 0.]}),
    *[dict(PT, name=f'PRTouchEndstopWrapper.cmd_SET_CUMULATIVE_HEATING_TIME/{label}', call=('cmd_SET_CUMULATIVE_HEATING_TIME', (gcmd(line),)),
           state=state)
      for label, line, state in (
          ('unconfigured', 'SET_CUMULATIVE_HEATING_TIME HEATING_TIME=100', {}),
          ('unequal_lists', 'SET_CUMULATIVE_HEATING_TIME HEATING_TIME=100',
           {'cumulative_heating_time': [100, 200], 'temp_non_linaer_a_list': [1e-06], 'temp_non_linaer_b_list': [0.0, 0.0],
            'temp_non_linaer_c_list': [0.01, 0.02]}),
          ('no_time', 'SET_CUMULATIVE_HEATING_TIME',
           {'cumulative_heating_time': [100, 200], 'temp_non_linaer_a_list': [1e-06, 2e-06], 'temp_non_linaer_b_list': [0.0, 0.1],
            'temp_non_linaer_c_list': [0.01, 0.02]}),
          ('match', 'SET_CUMULATIVE_HEATING_TIME HEATING_TIME=200',
           {'cumulative_heating_time': [100, 200], 'temp_non_linaer_a_list': [1e-06, 2e-06], 'temp_non_linaer_b_list': [0.0, 0.1],
            'temp_non_linaer_c_list': [0.01, 0.02]}),
          ('no_match', 'SET_CUMULATIVE_HEATING_TIME HEATING_TIME=150',
           {'cumulative_heating_time': [100, 200], 'temp_non_linaer_a_list': [1e-06, 2e-06], 'temp_non_linaer_b_list': [0.0, 0.1],
            'temp_non_linaer_c_list': [0.01, 0.02]}))],
    # Fall compensation with the board's lists (printer.cfg:352-353) on a 3 x 3 mesh.
    dict(PT, name='PRTouchEndstopWrapper.bed_mesh_fall_comp_axis/board', call=('bed_mesh_fall_comp_axis',
         ([list(row) for row in FLAT], ['-0.055', '-0.055', '-0.035', '0', '0', '0', '-0.025', '-0.025', '-0.035']))),
    dict(PT, name='PRTouchEndstopWrapper.bed_mesh_fall_comp_axis/short_list', call=('bed_mesh_fall_comp_axis',
         ([list(row) for row in FLAT], ['-0.055']))),
    dict(PT, name='PRTouchEndstopWrapper.bed_mesh_fall_comp_diagonal/board', call=('bed_mesh_fall_comp_diagonal',
         ([list(row) for row in FLAT], ['-0.045', '-0.045', '-0.025', '-0.025', '-0.02']))),
    dict(PT, name='PRTouchEndstopWrapper.bed_mesh_fall_comp_diagonal/long_list', call=('bed_mesh_fall_comp_diagonal',
         ([list(row) for row in FLAT], ['-0.045', '-0.045', '-0.025', '-0.025', '-0.02', '-0.01', '0.5']))),
    dict(PT, name='PRTouchEndstopWrapper.cmd_BED_MESH_CAL_LOOP/two_passes', call=('cmd_BED_MESH_CAL_LOOP', (gcmd('BED_MESH_CAL_LOOP MOTOR_ENABLE=0'),)),
         state={'bed_mesh': bed_mesh()},
         script={'bed_mesh.get_mesh': seq(stub('mesh', probed_matrix=[[0.0, 0.01], [0.02, 0.03]]),
                                          stub('mesh', probed_matrix=[[0.01, 0.01], [0.02, 0.0]]))},
         files={'/mnt/UDISK/creality/userdata/bed_mesh_cal_loop': ''}),
    # FP bit-exactness: the IRREGULAR inputs on every numeric path whose doubles reach the record.
    *[reinit(f'prth_gas_calr_{r}', {**REQUIRED, 'prth_gas_calr': r}) for r in ('0.5', '2.0', '7.3')],
    *[dict(PT, name=f'PrtouchPres.get_bst_time/{label}', call=('pres.get_bst_time', ()),
           state={'pres.cmd_read': stub('read_prtouch_pres'), **state},
           script={**CLOCKS, 'read_prtouch_pres.send': seq(*replies)})
      for label, state, replies in (
          ('fp_irregular', {'pres.cal_fter': (5, 1, 0.37)}, ({'buf_len': 8, 'tri_chxs': 1}, frame(0, TICKS, IRREGULAR))),
          ('fp_two_channels', {'pres.sen_cout': 2}, ({'buf_len': 8, 'tri_chxs': 3}, frame(0, TICKS, IRREGULAR),
                                                     frame(1, TICKS, [2 * v - 1000033 for v in IRREGULAR]))))],
    dict(PT, name='PrtouchStep.get_bst_zoft/fp_irregular', call=('step.get_bst_zoft', (-0.0031,)),
         state={'step.cmd_read': stub('read_prtouch_step'), 'step.steppers': [None, None, stub('stepper_z')]},
         script={**CLOCKS, 'stepper_z.mcu_to_commanded_position': lambda steps: steps * 0.0025,
                 'read_prtouch_step.send': seq({'buf_len': 8}, frame(0, TICKS, [800, 797, 793, 788, 782, 775, 769, 761]))}),
    dict(PT, name='PrtouchApax._handle_resault/fp_speeds',
         call=('apax._handle_resault', (apax_frame(0, TICKS[:4], RISING[:4], [1501, 2999, 7919, 104729]),)),
         state=APAX_BUILT, script=CLOCKS),
    *[dict(PT, name=f'PrtouchApax.cmd_AUTO_APAX/{label}', call=('apax.cmd_AUTO_APAX', (gcmd('AUTO_APAX RUN_TYPE=4 NOZ_TEMP=220'),)),
           state={**APAX_STATE, 'apax.max_pavl': [2.0, 3.0], 'apax.acq_tkms': 1000.0, 'apax.cal_fter': cal_fter,
                  'apax.ned_hold': 0, 'apax.oft_rest': 0.013,
                  'apax.apax_time': [[100.013, 101.029, 102.047, 104.061, 108.083, 116.101], [], [], []],
                  'apax.apax_espd': [APAX_E, [], [], []],
                  'apax.apax_data': [[9.13, 10.27, 30.41, 20.59, 40.67, 70.73], [], [], []]},
           script={**APAX_SCRIPT, 'printer.lookup_object': lambda name, *a, **k: EXTRUDER_PA if name == 'extruder' else lookup_object(name)})
      for label, cal_fter in (('analysis_fp', (0, 0)), ('analysis_fp_smoothed', (0, 0.37)))],
    dict(PT, name='PRTouchEndstopWrapper.get_temperature_compensate/fp_custom', call=('get_temperature_compensate', (187.3,)),
         state={'tmp_comp': (26.4, 301.7, 0.013, 0.147)}),
    dict(PT, name='PRTouchEndstopWrapper.get_temp_compensate/fp_custom', call=('get_temp_compensate', (213.7, 27.3)),
         state={'temp_non_linaer_a': 2.3e-06, 'temp_non_linaer_b': 0.00013, 'temp_non_linaer_c': 0.0171}),
    dict(PT, name='PRTouchEndstopWrapper.get_z_now_comp/fp_linear', call=('get_z_now_comp', ()),
         state={'print_stats': stub('print_stats', state='paused'), 'heater': stub('heater', target_temp=213.7),
                'g28_temp': 27.3, 'lst_temp': 0, 'enable_not_linear_comp': False, 'tmp_comp': (26.4, 301.7, 0.013, 0.147)}),
    dict(PT, name='PRTouchEndstopWrapper._handle_check_chamber_temp_comp/fp_above_max', call=('_handle_check_chamber_temp_comp', (1000.,)),
         state={'chamber_temp_comp_status': True, 'chamber_temp': stub('chamber_temp'), 'print_stats': stub('print_stats', state='printing'),
                'start_print_temp': 35.37, 'chamber_comp_inc': 1.13},
         script={'chamber_temp.get_temp': (36.71, 0.)}),
    dict(BOARD, name='PRTouchEndstopWrapper._handle_homing_move_end/fp_window', call=('_handle_homing_move_end', (stub('hmove'),)),
         state={**CONNECTED, 'z_full_movement_flag': True},
         script={**CONNECTED_SCRIPT, 'probe.run_probe': probes(*[[175., 175., z] for z in (359.6137, 359.0911, 359.0029, 359.0451)])}),
    dict(BOARD, name='PRTouchEndstopWrapper.prec_get_zeor_z/fp_mean_all', call=('prec_get_zeor_z', (1,)),
         state={**CONNECTED, 'pos_home': [175., 175.], 'accu_g28_retry_times': 1, 'max_chps': 3},
         script={**CONNECTED_SCRIPT, 'probe.run_probe': probes(*[[175., 175., z] for z in (0.0137, 0.0029, 0.0211)]),
                 'toolhead.get_position': [175., 175., 5.137, 0.]}),
    *[dict(base, name=f'PRTouchEndstopWrapper.probe_outlier_check/{label}', call=('probe_outlier_check', ([list(r) for r in IRREGULAR_MESH],)),
           state={**MESH_STATE, 'bed_mesh': bed_mesh(), **state},
           script={**MESH_SCRIPT, 'probe.run_probe': probes(*[[175., 175., 0.0137 + 0.0011 * k] for k in range(15)]),
                   'toolhead.get_position': [175., 175., 5., 0.]})
      for label, base, state in (
          ('fp_outliers', BOARD, {'err_trys': 2, 'err_vari': 1}),
          *[(f'fp_gauss_{r}', dict(BOARD, config={**BOARD['config'], 'prth_gas_calr': r}), {'err_trys': 0})
            for r in ('0.5', '2.0', '7.3')])],
]
