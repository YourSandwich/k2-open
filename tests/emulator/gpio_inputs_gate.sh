#!/bin/bash
# Checks the switches at the toolhead (models.md) over three runs of gcode/toolhead_insert.gcode, all with
# K2_BOOT_LIVE=1 K2_BOOT_RS485=1 K2_BOOT_USERDATA=1 K2_BOOT_IDLE=120: <loaded> (K2_BOOT_TOOLHEAD=loaded) finds the
# filament at once, <empty> and <again> (K2_BOOT_TOOLHEAD=empty) only after gpio_level.sh <run> nozzle_mcu A 11 0 has
# put it in during the G4.
# <empty> and <again> have to be alike. The filament comes at another moment in each, so diff.py only counts the button
# reports.
#   tests/emulator/gpio_inputs_gate.sh <loaded> <empty> <again>
set -euo pipefail
cd "$(dirname "$0")/../.."
fail=0

echo "== answers and button reports"
python3 - "$@" <<'EOF' || fail=1
import re, sys
from pathlib import Path
CUT = 'cut sensor detected'
WANT = {'loaded': (['filament detected', CUT, 'filament detected', CUT], [r"b'\x00'"]),
        'empty': (['filament not detected', CUT, 'filament detected', CUT], [r"b'\x04'", r"b'\x00'"])}
ok = True
for run, kind in zip(sys.argv[1:], ('loaded', 'empty', 'empty')):
    run = Path(run)
    log = (run / 'klippy.log').read_text()
    answers = re.findall(r'respond_info:\d+\] (?:Filament Sensor filament_sensor: |\[box\] )(.*)', log)
    reports = re.findall(r'^buttons_state oid=\d+ ack_count=\d+ state=(.*)$', (run / 'nozzle_mcu.rx.txt').read_text(), re.M)
    checks = [('exit 0', (run / 'exit_code').read_text().strip() == '0'),
              ('no reactor traceback', '[reactor timer traceback]' not in log),
              (f'answers {answers}', answers == WANT[kind][0]),
              (f'button reports {reports}', reports == WANT[kind][1])]
    for name, passed in checks:
        ok &= passed
        print(f'{"ok  " if passed else "FAIL"} {run.name} ({kind}): {name}')
sys.exit(not ok)
EOF

echo "== empty against again, as they are"
python3 tests/emulator/diff.py "$2" "$3" || fail=1
[ "$fail" = 0 ] && echo "== toolhead input gate passes" || echo "== toolhead input gate FAILS"
exit $fail
