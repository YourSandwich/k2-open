"""Self-test for renode/gd32_exti_resync.resc: Renode's STM32F1AFIO with and without the resync, on gd32f303.repl.

usage: K2_SLOT_HELD=1 python3 tests/emulator/gd32_exti_selftest.py   (exit 2 without K2_SLOT_HELD)
Two halted machines, one without and one with the resync. On each, PD9 is driven high, then AFIO_EXTISS2 selects port
D for lines 8 and 9 (0x4033, as the stock CFS image writes it at boot) and 100 us of virtual time pass (the resync
runs 1 us after the write), then EXTI enables falling edges on lines 8, 9 and 11 (0xB00), then PD9 falls. Without
the resync no pending bit follows (the lost first edge); with it, none at the selection and bit 9 after the fall.
Then PE9 rises and falls with line 9 on port D, which must set nothing.
Each probe appends its value to a results file from the monitor thread. Renode's console output is not parsed: it
once carried a line break inside a printed value (1 run in 4). It is printed when a check fails.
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
RENODE_DIR = Path(__file__).with_name('renode').resolve()


def probe(results, label):
    """A monitor line that appends `<label> pending <EXTI_PD hex>` to `results`, in Renode's IronPython 2.7."""
    return (f'python "with open(\'{results}\', \'a\') as f: '
            f'print >>f, \'{label} pending %04x\' % monitor.Machine.SystemBus.ReadDoubleWord(0x40010414)"')


def machine(name, resync, results):
    return '\n'.join([f'mach create "{name}"', 'machine LoadPlatformDescription @gd32f303.repl', 'cpu IsHalted true',
                      'include @gd32_exti_resync.resc' if resync else '',
                      'sysbus.gpioPortD OnGPIO 9 true',
                      'sysbus WriteDoubleWord 0x40010010 0x4033', 'emulation RunFor "0.0001"',
                      probe(results, f'{name} selected'),
                      'sysbus WriteDoubleWord 0x40010400 0xB00', 'sysbus WriteDoubleWord 0x4001040C 0xB00',
                      'sysbus.gpioPortD OnGPIO 9 false', probe(results, f'{name} PD9 fell'),
                      'sysbus WriteDoubleWord 0x40010414 0xFFFF',
                      'sysbus.gpioPortE OnGPIO 9 true', 'sysbus.gpioPortE OnGPIO 9 false',
                      probe(results, f'{name} PE9 edges')])


with tempfile.TemporaryDirectory() as tmp:
    resc, results = Path(tmp, 'test.resc'), Path(tmp, 'pending.txt')
    resc.write_text('\n'.join([f'path add @{RENODE_DIR}', machine('bare', False, results),
                               machine('fixed', True, results), 'quit']) + '\n')
    with held_stdin(b'quit\n') as (r, _):
        out = subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{resc}'], stdin=r,
                             capture_output=True, text=True, timeout=120).stdout
    values = results.read_text() if results.exists() else ''
pending = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'^(\w+ [\w ]+?) pending ([0-9a-f]+)$', values, re.M)}
checks = [
    ('without the resync, the first PD9 fall after the selection sets nothing (the lost edge)',
     pending.get('bare PD9 fell') == 0),
    ('with the resync, the selection itself sets no pending bit', pending.get('fixed selected') == 0),
    ('with the resync, the first PD9 fall sets pending bit 9', pending.get('fixed PD9 fell') == 0x200),
    ('with the resync, PE9 edges leave line 9 (on port D) alone', pending.get('fixed PE9 edges') == 0),
]
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
if failed:
    print(f'pending: {pending}')
    print(out[-2000:])
sys.exit(failed > 0)
