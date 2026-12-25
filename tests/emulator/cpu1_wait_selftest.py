"""Self-test for cpu1_wait.sh: run under sh with a stub taskset and sleep first on PATH, the taskset refusing klippy's
CPU a given number of times, each case states the exit status, the stderr, the taskset calls (each `0x2 true`, or
`0x4 true` with K2_SLOT_KLIPPY_CPU=2) and the sleeps (each 0.1) it must give. Then entry.sh's wiring: the wait runs,
exiting 6, before klippy's command line is written, with only pin_helpers.sh between. Then entry.sh's slot swap, its
own lines from the swap to the wait run under sh on stock's procd_command in batch, live, API and scaled launches:
unset and 1 give stock's line byte for byte, and 2, 0 and 17 the same env -i list and argv bar taskset's mask; a
command not led by stock's taskset 0x2 exits 8 in slot 2 and is left as it is in slot 1.

usage: python3 tests/emulator/cpu1_wait_selftest.py
"""
import os, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).parent
WAIT = HERE / 'cpu1_wait.sh'
REFUSED = 'CPU 1 not allowed after 100 tries: nothing has moved the container onto it\n'
# a stub that logs its arguments and, for taskset, fails while fewer than $REFUSE calls came before
STUB = '''#!/bin/sh
echo "$*" >> "$LOG/$(basename "$0")"
[ "$(basename "$0")" = taskset ] || exit 0
[ "$(wc -l < "$LOG/taskset")" -gt "$REFUSE" ] && exit 0
echo "taskset: can't set pid 0's affinity: Invalid argument" >&2
exit 1
'''
CASES = [  # (name, refusals, exit status, stderr, taskset calls)
    ('allowed at once', 0, 0, '', 1),
    ('allowed after three refusals', 3, 0, '', 4),
    ('allowed at the 100th try', 99, 0, '', 100),
    ('never allowed', 1000, 1, REFUSED, 100),
]


def run(refusals, cpu):
    with tempfile.TemporaryDirectory() as tmp:
        stubs = Path(tmp, 'bin')
        stubs.mkdir()
        for name in ('taskset', 'sleep'):
            stub = stubs / name
            stub.write_text(STUB)
            stub.chmod(0o755)
        env = dict(os.environ, PATH=f'{stubs}:{os.environ["PATH"]}', LOG=tmp, REFUSE=str(refusals))
        env.pop('K2_SLOT_KLIPPY_CPU', None)
        if cpu:
            env['K2_SLOT_KLIPPY_CPU'] = cpu
        done = subprocess.run(['sh', WAIT], capture_output=True, text=True, env=env)
        calls = {name: Path(tmp, name).read_text().splitlines() if Path(tmp, name).exists() else []
                 for name in ('taskset', 'sleep')}
        return done.returncode, done.stderr, calls


failed = 0
for name, refusals, status, stderr, tries in CASES:
    for cpu, mask in ((None, '0x2'), ('2', '0x4')):
        code, err, calls = run(refusals, cpu)
        want = stderr.replace('CPU 1', f'CPU {cpu}') if cpu else stderr
        ok = (code, err) == (status, want) and calls == {'taskset': [f'{mask} true'] * tries,
                                                          'sleep': ['0.1'] * (tries - 1)}
        failed += not ok
        probed = ' '.join(sorted({call.split()[0] for call in calls['taskset']}))
        print(f'{"ok  " if ok else "FAIL"} {name}{f", K2_SLOT_KLIPPY_CPU={cpu}" if cpu else ""}: exit {code}, '
              f'{len(calls["taskset"])} probes of {probed or "none"}, {len(calls["sleep"])} sleeps'
              f'{", " + err.strip() if err else ""}')
entry = (HERE / 'entry.sh').read_text().splitlines()
wait = [i for i, line in enumerate(entry) if line == 'sh /harness/cpu1_wait.sh || exit 6']
command = [i for i, line in enumerate(entry) if line.startswith('echo "env -i $envs $cmd" > /out/command.txt')]
ok = (len(wait) == 1 and len(command) == 1 and wait[0] + 2 == command[0]
      and entry[wait[0] + 1].startswith('sh /harness/pin_helpers.sh '))
failed += not ok
print(f'{"ok  " if ok else "FAIL"} entry.sh: the wait, exit 6, before klippy\'s command line with only the helpers\' '
      f'pin between (lines {wait}, {command})')

# entry.sh's own lines from the slot's swap to the wait, then its command line, on stock's procd_command
# (/etc/init.d/klipper:268 with :12-15's values, as every run's command.txt shows it) in each launch mode
swap = [i for i, line in enumerate(entry) if line == 'if [ "${K2_SLOT_KLIPPY_CPU:-1}" != 1 ]; then']
built = [i for i, line in enumerate(entry) if line.startswith('cmd=')]
ok = len(swap) == 1 and len(wait) == 1 and built and swap[0] < min(built) and max(built) < wait[0]
failed += not ok
print(f'{"ok  " if ok else "FAIL"} entry.sh: the swap before klippy\'s command line is built, the wait after (lines '
      f'{swap}, {built}, {wait})')
STOCK = ('taskset 0x2 /usr/share/klippy-env/bin/python /usr/share/klipper/klippy/klippy.py '
         '/mnt/UDISK//printer_data/config/printer.cfg -l /mnt/UDISK//printer_data/logs/klippy.log -a /tmp/klippy_uds')
LINE = '\n'.join(entry[swap[0]:wait[0]] if ok else []) + '\necho "env -i $envs $cmd"\n'
MODES = {'batch': {}, 'live': {'K2_BOOT_LIVE': '1'}, 'live API': {'K2_BOOT_LIVE': '1', 'K2_BOOT_API': '375'},
         'live scaled': {'K2_BOOT_LIVE': '1', 'K2_BOOT_SCALE': '1', 'K2_BOOT_PACE': '0.08'}}


def launch(mode, cpu, procd_command=STOCK):
    env = {'PATH': os.environ['PATH'], 'procd_command': procd_command, 'procd_env': 'HOME=/mnt/UDISK',
           'PY_SCRIPT': '/usr/share/klipper/klippy/klippy.py', 'PYTHONHASHSEED': '0', **MODES[mode]}
    if cpu is not None:
        env['K2_SLOT_KLIPPY_CPU'] = cpu
    done = subprocess.run(['sh', '-c', LINE], capture_output=True, text=True, env=env)
    return done.returncode, done.stdout, done.stderr


for mode in MODES:
    stock = launch(mode, None)
    results = [('unset: exit 0 and stock\'s taskset 0x2', stock[0] == 0 and ' taskset 0x2 /usr/share/' in stock[1]),
               ('1 gives the unset line byte for byte', launch(mode, '1') == stock)]
    for cpu, mask in (('2', '0x4'), ('0', '0x1'), ('17', '0x20000')):
        code, out, _ = launch(mode, cpu)
        moved, kept = out.split(' '), stock[1].split(' ')
        apart = [i for i, (a, b) in enumerate(zip(moved, kept)) if a != b]
        results.append((f'{cpu}: klippy\'s env -i list and argv as unset bar the mask, {mask}',
                        code == 0 and len(moved) == len(kept) and len(apart) == 1
                        and kept[apart[0] - 1:apart[0] + 1] == ['taskset', '0x2'] and moved[apart[0]] == mask))
    ok = all(good for _, good in results)
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} entry.sh {mode}: ' + '; '.join(f'{text}{"" if good else " (FAIL)"}'
                                                              for text, good in results))
code, out, err = launch('live', '2', 'nice ' + STOCK)
ok = (code, out) == (8, '') and err == f'no stock taskset 0x2 to move: nice {STOCK}\n' and launch(
    'live', None, 'nice ' + STOCK)[0] == 0
failed += not ok
print(f'{"ok  " if ok else "FAIL"} entry.sh: slot 2 on a command without stock\'s leading taskset 0x2 exits {code}; '
      f'slot 1 leaves it as it is')
sys.exit(failed > 0)
