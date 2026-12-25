"""Self-test for scenarios/mcu_25c.resc's rack button: mcu's PA5 (box.cfg [filament_rack] not_pin: !PA5) reads high,
released, in the GPIOA input register the firmware reads, on gd32f303.repl.

usage: K2_SLOT_HELD=1 python3 tests/emulator/mcu_scenario_selftest.py   (exit 2 without K2_SLOT_HELD)
Two halted machines, one bare and one with the scenario. Each reads PA5 at power-on, then again after the firmware's
setup of a pin without ^: input with pull (CTL0 nibble 8), then the pull-down's BC
write. Bare, PA5 reads 0, Renode's undriven input, which the inversion makes pressed; with the scenario,
1 both times. Each probe appends its value to a results file from the monitor thread, as gd32_exti_selftest.py does.
Needs Renode (K2_RENODE, default ~/opt/renode-1.17.0/renode).
"""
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
HERE = Path(__file__).resolve().parent


def probe(results, label):
    """A monitor line that appends `<label> PA5 <bit>` to `results` from GPIOA ISTAT, in Renode's IronPython 2.7."""
    return (f'python "with open(\'{results}\', \'a\') as f: '
            f'print >>f, \'{label} PA5 %d\' % (monitor.Machine.SystemBus.ReadDoubleWord(0x40010808) >> 5 & 1)"')


def machine(name, scenario, results):
    return '\n'.join([f'mach create "{name}"', 'machine LoadPlatformDescription @gd32f303.repl', 'cpu IsHalted true',
                      f'include @{HERE / "scenarios/mcu_25c.resc"}' if scenario else '',
                      probe(results, f'{name} at power-on'),
                      'sysbus WriteDoubleWord 0x40010800 0x44844444', 'sysbus WriteDoubleWord 0x40010814 0x20',
                      probe(results, f'{name} after the pull-down setup')])


with tempfile.TemporaryDirectory() as tmp:
    resc, results = Path(tmp, 'test.resc'), Path(tmp, 'pa5.txt')
    resc.write_text('\n'.join([f'path add @{HERE / "renode"}', machine('bare', False, results),
                               machine('scenario', True, results), 'quit']) + '\n')
    with held_stdin(b'quit\n') as (r, _):
        out = subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{resc}'], stdin=r,
                             capture_output=True, text=True, timeout=120).stdout
    values = results.read_text() if results.exists() else ''
pa5 = {m.group(1): int(m.group(2)) for m in re.finditer(r'^(\w+ [\w -]+?) PA5 ([01])$', values, re.M)}
checks = [
    ('bare, PA5 reads 0 at power-on (undriven, pressed through the inversion)', pa5.get('bare at power-on') == 0),
    ('with mcu_25c.resc, PA5 reads 1 at power-on (released)', pa5.get('scenario at power-on') == 1),
    ('with mcu_25c.resc, PA5 still reads 1 after the pull-down setup',
     pa5.get('scenario after the pull-down setup') == 1),
]
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
if failed:
    print(f'PA5: {pa5}')
    print(out[-2000:])
sys.exit(failed > 0)
