"""Self-test for heating.py on a synthetic run: the oid lookup across both MCUs (a pin name on both, a modifier, a
missing option, a stepper's step_pin field) and mask's edits and counts, every other line left as it was.

usage: python3 tests/emulator/heating_selftest.py
"""
import shutil
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import heating

CONFIG = """[extruder]
step_pin:nozzle_mcu:PB5
heater_pin:nozzle_mcu:PB8
sensor_pin:nozzle_mcu:PA0

[stepper_z]
step_pin: PB6

[heater_bed]
heater_pin: !PC8
sensor_pin: PC4

[heater_fan hotend_fan]
pin:nozzle_mcu:PB7
"""
# mcu's PB8 is another output (stock's fan on mcu, oid 17): the extruder's PB8 is nozzle_mcu's; mcu's PB5 is
# stepper_z's dir_pin: the extruder's step_pin PB5 is nozzle_mcu's
STREAMS = {
    'mcu.txt': ['config_digital_out oid=17 pin=PB8 value=0 default_value=0 max_duration=0',
                'config_analog_in oid=23 pin=ADC_TEMPERATURE', 'config_analog_in oid=24 pin=PC4',
                'config_digital_out oid=25 pin=PC8 value=0 default_value=0 max_duration=600000000',
                'config_stepper oid=11 step_pin=PB6 dir_pin=PB5 invert_step=0 step_pulse_ticks=240',
                'finalize_config crc=0', 'queue_digital_out oid=25 clock=100 on_ticks=12000000',
                'queue_digital_out oid=17 clock=110 on_ticks=0', 'queue_digital_out oid=25 clock=200 on_ticks=6000000',
                'queue_step oid=5 interval=10 count=2 add=0'],
    'mcu.rx.txt': ['analog_in_state oid=24 next_clock=1 value=31288', 'analog_in_state oid=23 next_clock=2 value=1000',
                   'analog_in_state oid=24 next_clock=3 value=30000',
                   'analog_in_state oid=24 next_clock=4 value=29000'],
    'nozzle_mcu.txt': ['config_digital_out oid=7 pin=PB7 value=0 default_value=1 max_duration=0',
                       'config_analog_in oid=11 pin=PA0',
                       'config_digital_out oid=12 pin=PB8 value=0 default_value=0 max_duration=600000000',
                       'config_stepper oid=5 step_pin=PB5 dir_pin=PB4 invert_step=0 step_pulse_ticks=240',
                       'finalize_config crc=0', 'queue_digital_out oid=12 clock=100 on_ticks=12000000',
                       'queue_digital_out oid=7 clock=120 on_ticks=1200000'],
    'nozzle_mcu.rx.txt': ['analog_in_state oid=11 next_clock=1 value=32176']}
# the streams mask leaves: (line number, its new text or None for a dropped line)
EDITS = {'mcu.txt': {6: None, 8: None},
         'mcu.rx.txt': {0: 'analog_in_state oid=24 next_clock=1 value=<N3>',
                        2: 'analog_in_state oid=24 next_clock=3 value=<N3>',
                        3: 'analog_in_state oid=24 next_clock=4 value=<N3>'},
         'nozzle_mcu.txt': {5: None}, 'nozzle_mcu.rx.txt': {0: 'analog_in_state oid=11 next_clock=1 value=<N3>'}}


def expected(name):
    edits = EDITS[name]
    return [edits.get(i, line) for i, line in enumerate(STREAMS[name]) if edits.get(i, line) is not None]


with tempfile.TemporaryDirectory() as root:
    run, dst = Path(root, 'run'), Path(root, 'copy')
    (run / 'config').mkdir(parents=True)
    (run / 'config/printer.cfg').write_text(CONFIG)
    for name, lines in STREAMS.items():
        (run / name).write_text('\n'.join(lines) + '\n')
    shutil.copytree(run, dst)
    counts = heating.mask(run, dst)
    cases = [
        ("the extruder's heater: nozzle_mcu's PB8, not mcu's",
         heating.oids(run, 'extruder', 'heater_pin', 'digital_out'), ('nozzle_mcu', {'12'})),
        ("the extruder's thermistor", heating.oids(run, 'extruder', 'sensor_pin', 'analog_in'), ('nozzle_mcu', {'11'})),
        ("the bed's heater: no MCU named, its modifier dropped", heating.oids(run, 'heater_bed', 'heater_pin',
                                                                              'digital_out'), ('mcu', {'25'})),
        ("the bed's thermistor", heating.oids(run, 'heater_bed', 'sensor_pin', 'analog_in'), ('mcu', {'24'})),
        ("a stepper's step_pin field: stepper_z's on mcu",
         heating.oids(run, 'stepper_z', 'step_pin', 'stepper', 'step_pin'), ('mcu', {'11'})),
        ("the extruder's step_pin: nozzle_mcu's PB5, not mcu's dir_pin PB5",
         heating.oids(run, 'extruder', 'step_pin', 'stepper', 'step_pin'), ('nozzle_mcu', {'5'})),
        ('a section without the option: no oid', heating.oids(run, 'heater_fan hotend_fan', 'sensor_pin', 'analog_in'),
         ('mcu', set())),
        ('mask: per heater, the PWM lines dropped and the readings masked', counts,
         {'extruder': {'queue_digital_out': 1, 'analog_in_state': 1},
          'heater_bed': {'queue_digital_out': 2, 'analog_in_state': 3}})]
    cases += [(f'mask: {name} as expected, every other line kept', (dst / name).read_text().splitlines(),
               expected(name)) for name in STREAMS]
    failed = 0
    for name, got, want in cases:
        failed += got != want
        print(f'{"ok  " if got == want else "FAIL"} {name}: {got}' + ('' if got == want else f', want {want}'))
sys.exit(failed > 0)
