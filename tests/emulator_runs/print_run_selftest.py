"""Self-test for print_run.sh's stops on a stub run.sh: the live cut watch (a clean cut path runs on; a press with no
blade crossing, and a crossing with no model cut stop the run) and the operator's <out>.stop; and the swap files after
the print file, which reach run.sh after its input, and none without them. A run whose lever never presses is not this
watch's: the print's own error state ends it, through ;@wait_print. pacer_lag.py's 600 s check and the TERM fallback are
left out for their 600 s waits.

usage: python3 tests/emulator_runs/print_run_selftest.py
"""
import os, shutil, subprocess, sys, tempfile, time
from pathlib import Path

WRAPPER = Path(__file__).with_name('print_run.sh')
# the stub: writes a case's lever and model lines 2 s in, then runs until the stop file comes or 30 s pass
STUB = r'''#!/bin/bash
out=$(realpath -m "$1"); mkdir -p "$out/userland"; : > "$out/mcu.renode.log"; : > "$out/filament_path.log"
for swap in "${@:3}"; do echo "$swap"; done > "$out/swaps.txt"
sleep 2
case $STUB in
  clean|no_model) printf '%s\n' '[INFO] nozzle_mcu/gpioPortB.cutter: switch pressed at virtual 1.0 s, X -4.502' \
                    '[INFO] nozzle_mcu/gpioPortB.cutter: blade crosses the filament at virtual 1.0 s, X -5.501' \
                    >> "$out/mcu.renode.log" ;;&
  clean) echo "35.294000 cut 1, from the cutter's lever at step 46745" >> "$out/filament_path.log" ;;
  no_cross) echo '[INFO] nozzle_mcu/gpioPortB.cutter: switch pressed at virtual 1.0 s, X -4.502' \
             >> "$out/mcu.renode.log" ;;
esac
for _ in $(seq 280); do [ -e "$out/userland/stop" ] && { echo stopped > "$out/stub.txt"; break; }; sleep 0.1; done
echo 0 > "$out/exit_code"
'''
CASES = {  # case: (the start of the wrapper's stop line, whether the stub saw the stop file)
    'clean': (None, False),
    'no_cross': ('stop file: cut path: the lever pressed, but no blade crossing within 15 s', True),
    'no_model': ('stop file: cut path: the lever pressed, but no model cut 1 within 15 s', True),
    'operator': ('stop file: operator', True),
    'swapped': (None, False),  # the clean cut path, with two swap files after the print file
}
SWAPS = {'swapped': ['x.cpython-39.so', 'y.py']}

checks = []
with tempfile.TemporaryDirectory() as tmp:
    tree = Path(tmp)
    (tree / 'emulator_runs/gcode').mkdir(parents=True)
    (tree / 'emulator').mkdir()
    shutil.copy(WRAPPER, tree / 'emulator_runs/print_run.sh')
    (tree / 'emulator_runs/gcode/print_benchy.gcode').touch()
    (tree / 'emulator/run.sh').write_text(STUB)
    (tree / 'emulator/run.sh').chmod(0o755)
    (tree / 'emulator/pacer_lag.py').write_text('print("valid so far")\n')
    runs = {}
    for case in CASES:
        # r 1: the watch waits int(10 / 1) + 5 s
        env = {**os.environ, 'STUB': 'clean' if case == 'swapped' else case, 'K2_BOOT_PACE': '1'}
        runs[case] = subprocess.Popen([tree / 'emulator_runs/print_run.sh', tree / case, 'seed', 'print',
                                       *SWAPS.get(case, [])], env=env,
                                      stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    time.sleep(3)
    (tree / 'operator.stop').touch()
    for case, (line, stopped) in CASES.items():
        output = runs[case].communicate(timeout=120)[0]
        lines = [l.split(' ', 1)[1] for l in output.splitlines() if ' ' in l]
        stop_lines = [l for l in lines if l.startswith('stop file')]
        swaps = (tree / case / 'swaps.txt').read_text().split()
        ok = (runs[case].returncode == 0 and (tree / case / 'stub.txt').exists() == stopped
              and swaps == SWAPS.get(case, [])
              and (len(stop_lines) == 1 and stop_lines[0].startswith(line) if line else not stop_lines))
        checks.append((f'{case}: {stop_lines or "runs to its end"}, run.sh given {swaps or "no swap file"}', ok))
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
