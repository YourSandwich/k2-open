"""Flashing differential gate: runs a capture target of tests/flash/capture.py with our tools (tools/)
installed over the stock ones and compares every case with the committed stock recording. Both sides run
the same cases in the stock rootfs against the same declared device models (tests/flash/devices.py),
so this gate tests that our tool behaves as the stock tool does; the models are not device specs.

usage: K2_FLASH_OURS=<dir> python3 tests/flash/flash_diff.py <new_out_dir> [target ...]    (all targets when none is given)
<dir> holds the C builds (tools/<tool>/build.sh <dir>, the gate step before this one); K2_FLASH_OURS=1 names
tools/'s Python forms. Unset, or a build a target needs missing from <dir>: exit 1 before anything runs.
Compared per case: exit code, stdout, stderr, the version files, termios and the bytes on each device.
Masked on both sides, nothing else: the first three differences programs/flash_tools.md lists, and qemu's own line on a crash.
"""
import difflib, os, re, subprocess, sys

TARGETS = {'mcu_util': 'mcu_util.cli.txt', 'mcu_util_peer': 'mcu_util.peer.txt',
           'mcu_util_485': 'mcu_util_485.cli.txt', 'mcu_util_485_peer': 'mcu_util_485.peer.txt',
           'mcu_update_peer': 'mcu_update.peer.txt'}
NEEDS = {'mcu_util': ['mcu_util'], 'mcu_util_peer': ['mcu_util'], 'mcu_util_485': ['mcu_util_485'],
         'mcu_util_485_peer': ['mcu_util_485'], 'mcu_update_peer': ['mcu_util', 'mcu_util_485']}
MASKS = [
    (re.compile(r'retry remain:-?\d+'), 'retry remain:<n>'),
    (re.compile(r'(next_head = |head = |buf = )0x[0-9a-f]+'), r'\1<p>'),
    (re.compile(r'(?m)^/usr/bin/(mcu_util\w*): '), r'\1: '),
    (re.compile(r'\*\*\*: /usr/bin/(mcu_util\w*) terminated'), r'***: \1 terminated'),
    (re.compile(r'(?m)^qemu: uncaught target signal .*\n'), ''),  # printed up to qemu 11.1 and no more by 11.2
]
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__))))


def cases(text):
    for pattern, repl in MASKS:
        text = pattern.sub(repl, text)
    return {c.split('\n', 1)[0]: c for c in ('\n' + text).split('\n=== ')[1:]}


if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'):
    print(__doc__)
    sys.exit(len(sys.argv) < 2)
out, targets = sys.argv[1], sys.argv[2:] or list(TARGETS)
builds = os.environ.get('K2_FLASH_OURS', '')
if not builds:
    sys.exit('flash_diff.py: K2_FLASH_OURS is unset: name the folder of the C builds, or 1 for the Python forms')
missing = [] if builds == '1' else sorted({f'{builds}/{tool}' for target in targets for tool in NEEDS[target]
                                         if not os.path.isfile(f'{builds}/{tool}')})
if missing:
    sys.exit(f'flash_diff.py: no build {", ".join(missing)}: run tools/<tool>/build.sh {builds} first')
os.mkdir(out)
failed = 0
for target in targets:
    with open(f'{out}/{target}.txt', 'w') as f:
        subprocess.run([sys.executable, f'{root}/tests/flash/capture.py', target, f'{out}/{target}'],
                       stdout=f, check=True, env={**os.environ, 'K2_FLASH_OURS': builds})
    with open(f'{root}/tests/recorded/{TARGETS[target]}') as f:
        stock = cases(f.read())
    with open(f'{out}/{target}.txt') as f:
        ours = cases(f.read())
    bad = [name for name in stock if stock[name] != ours.get(name)]
    for name in bad:
        failed += 1
        sys.stdout.writelines(difflib.unified_diff(stock[name].splitlines(True), ours.get(name, '').splitlines(True),
                                                   f'stock {target}', f'ours {target}'))
    print(f'{target}: {len(stock) - len(bad)}/{len(stock)} cases identical')
sys.exit(1 if failed else 0)
