"""Self-test for renode/HeaterThermal.cs with thermal_mcu.repl and thermal_nozzle_mcu.repl, in Renode on bare GD32
machines (no image, so the heater pins stay inputs and the monitor drives them):

- idle, each ADC input reads what the 25 C scenarios write (3911 bed, 4022 extruder);
- a heater on for 10 s, then off for 10 s, follows the exact first-order solution, and its ADC input is stock klippy's
  calc_adc of that temperature, the Thermistor class read from the rootfs and run in place;
- the duty the model logs over its first 10 s window.

The readings and temperatures are appended to a results file from the monitor thread, and the duty is read from
Renode's log file: the console output is not parsed, as the logger's lines land between the monitor's characters
("C[02:13:26.7391] [INFO] t: Machine paused." then "OOL", this test's old
form's COOL echo, in one run). It is printed when a parse fails.

usage: K2_SLOT_HELD=1 python3 tests/emulator/thermal_selftest.py   (K2_RENODE, K2_ROOTFS as for
       run.sh; exit 2 outside the slot)
"""
import math
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from renode_stdin import held_stdin

if 'K2_SLOT_HELD' not in os.environ:
    print(f'{Path(__file__).name}: starts Renode; set K2_SLOT_HELD=1 when no other Renode run is on this machine', file=sys.stderr)
    sys.exit(2)

RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
ROOTFS = Path(os.environ.get('K2_ROOTFS', os.path.expanduser('~/k2-firmware/1.1.8.0/rootfs')))
RENODE_DIR = Path(__file__).with_name('renode')
# name, repl, port, pin, ADC input, idle reading, stock thermistor (t1, r1, t2, r2, t3, r3): the repl files' sources
HEATERS = [
    ('heater_bed', 'thermal_mcu.repl', 'C', 8, 0x40012538, 3911, (25, 100000, 150, 1641.9, 250, 226.15)),
    ('extruder_heater', 'thermal_nozzle_mcu.repl', 'B', 8, 0x40012500, 4022, (25, 260000, 220, 738, 350, 98)),
]


def stock_thermistor():
    """thermistor.py's Thermistor class, executed from its source so nothing is imported or written in the rootfs."""
    source = (ROOTFS / 'usr/share/klipper/klippy/extras/thermistor.py').read_text()
    namespace = {'math': math, 'logging': __import__('logging')}
    exec(re.search(r'^KELVIN_TO_CELSIUS = .*$', source, re.M)[0] + '\n'
         + source[source.index('class Thermistor'):source.index('# Create an ADC converter')], namespace)
    return namespace['Thermistor']


def plant(repl):
    return {key: float(value) for key, value in re.findall(r'^\s+(Gain|Loss|Ambient): (\S+)$', repl, re.M)}


def probe(results, form, value):
    """A monitor line that appends `form % value`, `value` an IronPython 2.7 expression, to `results`."""
    return f'python "with open(\'{results}\', \'a\') as f: print >>f, \'{form}\' % {value}"'


checks = []
Thermistor = stock_thermistor()
for name, repl, port, pin, adc, idle, points in HEATERS:
    constants = plant((RENODE_DIR / repl).read_text())
    with tempfile.TemporaryDirectory() as tmp:
        script, results, log = Path(tmp, 'test.resc'), Path(tmp, 'values.txt'), Path(tmp, 'renode.log')
        reading = probe(results, '0x%08X', f'monitor.Machine.SystemBus.ReadDoubleWord({adc:#x})')
        temperature = probe(results, '%r', f"monitor.Machine['sysbus.gpioPort{port}.{name}'].Temperature")
        script.write_text(f'path add @{RENODE_DIR}\nlogFile @{log}\nmach create "t"\n'
                          f'machine LoadPlatformDescription @gd32f303.repl\n'
                          f'include @HeaterThermal.cs\nmachine LoadPlatformDescription @{repl}\ncpu IsHalted true\n'
                          f'emulation RunFor "0.2"\n{reading}\n'
                          f'sysbus.gpioPort{port} OnGPIO {pin} true\nemulation RunFor "10"\n{temperature}\n{reading}\n'
                          f'sysbus.gpioPort{port} OnGPIO {pin} false\nemulation RunFor "10"\n{temperature}\n{reading}\n'
                          'quit\n')
        with held_stdin(b'quit\n') as (r, _):
            out = subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{script}'], stdin=r,
                                 capture_output=True, text=True, timeout=300).stdout
        values = re.findall(r'^(0x[0-9A-F]{8}|-?\d+\.\d+)$', results.read_text(), re.M) if results.exists() else []
        duty = re.search(r'duty (\S+) over', log.read_text()) if log.exists() else None
    out = re.sub(r'\x1b\[[0-9;]*m', '', out)
    if len(values) != 5 or not duty:
        checks.append((f'{name}: Renode output parsed', False))
        print(out[-2000:])
        continue
    idle_counts, hot, hot_counts, cool, cool_counts = (int(v, 16) if v.startswith('0x') else float(v) for v in values)
    gain, loss, ambient = constants['Gain'], constants['Loss'], constants['Ambient']
    expect_hot = ambient + gain / loss * (1 - math.exp(-loss * 10))
    expect_cool = ambient + (expect_hot - ambient) * math.exp(-loss * 10)
    thermistor = Thermistor(4700., 0.)
    thermistor.setup_coefficients(*points)
    stock = lambda t: round(thermistor.calc_adc(t) * 4095)
    checks += [
        (f'{name}: idle reads {idle}, as the 25 C scenario', idle_counts == idle == stock(ambient)),
        (f'{name}: 10 s on reaches {expect_hot:.4f} C', abs(hot - expect_hot) < 1e-6),
        (f'{name}: reading there is stock calc_adc of it ({stock(hot)})', hot_counts == stock(hot)),
        (f'{name}: 10 s off cools to {expect_cool:.4f} C', abs(cool - expect_cool) < 1e-6),
        (f'{name}: reading there is stock calc_adc of it ({stock(cool)})', cool_counts == stock(cool)),
        (f'{name}: duty logged for the first window, on from 0.2 s ({duty[1]})', duty[1] == '0.9800'),
    ]
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
