"""The heaters' traces in a live heated run (K2_BOOT_THERMAL): which MCU and oids each heater's pins are, and a copy's
MCU streams without what the heat-ups' timing sets, as thermal_gate.sh names it for a heated pair: each heater's PWM
commands and its thermistor's readings. A snapshot's fields are each caller's own. oids serves any section's pin, a
stepper's too. Used by leveling_diff.py and userland/print_diff.py; thermal_gate.sh's fixed oids and
filament_flow_diff.mcu_checks' heated oids could adopt it.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import filament_flow_diff as flow

HEATERS = ('extruder', 'heater_bed')  # the heaters K2's leveling and prints set (M104, M140)


def oids(run, section, key, kind, field='pin'):
    """The MCU a section's pin option names and its config_<kind> oids whose field (a stepper's: step_pin) is that pin;
    none when the option or the pin's config line is missing. A pin's modifiers come first (^!~), then its MCU, mcu
    when none is named."""
    mcu, _, pin = (flow.option(flow.printer_cfg(run), section, key) or '').lstrip('^!~').rpartition(':')
    mcu = mcu or 'mcu'
    config = '\n'.join(flow.config_lines(run, f'{mcu}.txt'))
    return mcu, {o for o, p in re.findall(rf'^config_{kind} oid=(\d+) {field}=(\w+)', config, re.M) if p == pin}


def edit(path, pattern, repl):
    """Rewrite a text file's lines matching pattern; how many it rewrote."""
    text, count = re.subn(pattern, repl, path.read_text(errors='replace'), flags=re.M)
    path.write_text(text)
    return count


def mask(run, dst):
    """dst, a copy of run, without each heater's queue_digital_out lines and with its thermistor's analog_in_state
    readings masked; per heater, how many lines each took."""
    counts = {}
    for heater in HEATERS:
        (mcu, pwm), (rx, sensor) = (oids(run, heater, key, kind)
                                    for key, kind in (('heater_pin', 'digital_out'), ('sensor_pin', 'analog_in')))
        counts[heater] = {
            'queue_digital_out': edit(dst / f'{mcu}.txt', rf'^queue_digital_out oid=(?:{"|".join(pwm)}) .*\n', ''),
            'analog_in_state': edit(dst / f'{rx}.rx.txt',
                                    rf'^(analog_in_state oid=(?:{"|".join(sensor)}) .*\bvalue=)\d+', r'\1<N3>')}
    return counts
