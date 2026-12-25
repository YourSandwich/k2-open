#!/bin/bash
# Checks the heater models (models.md) over four runs with K2_BOOT_LIVE=1 K2_BOOT_RS485=1: <plain> without and <idle>
# with K2_BOOT_THERMAL=1 on gcode/empty.gcode, <heat> and <again> with it on gcode/thermal_heat.gcode. At rest the model
# must change nothing. <heat> has to end without a heater error, extruder and bed near their targets, and the duty on
# the pin within 0.01 of Klipper's in every 10 s. <heat> and <again> have to be alike but for what NAMED lists.
#   tests/emulator/thermal_gate.sh <plain> <idle> <heat> <again>
set -euo pipefail
cd "$(dirname "$0")/../.."
PLAIN=$1 IDLE=$2 HEAT=$3 AGAIN=$4
OUT=$(mktemp -d)
trap 'rm -rf -- "$OUT"' EXIT
fail=0

echo "== idle: the model at rest against the 25 C scenarios"
python3 tests/emulator/diff.py "$PLAIN" "$IDLE" || fail=1

echo "== heating run"
python3 - "$HEAT" <<'EOF' || fail=1
import re, sys
from pathlib import Path
run = Path(sys.argv[1])
WRAP = (1 << 32) / 120e6
ok = True
log = (run / 'klippy.log').read_text()
checks = [('exit 0', (run / 'exit_code').read_text().strip() == '0'),
          ('no verify_heater error', not re.search(r'key56[45]|not heating at expected rate', log))]
stats = [line for line in log.splitlines() if 'Stats ' in line and 'extruder: target=60' in line]
last = stats[-1] if stats else ''
temp = lambda name: float(re.search(rf'{name}: target=\S+ temp=(\S+)', last)[1])
checks += [('extruder within 2 C of 60 at the last heated Stats line', bool(last) and abs(temp('extruder') - 60) <= 2),
           ('bed within max_delta of 40 at the last heated Stats line', bool(last) and temp('heater_bed') >= 38)]
for mcu, oid, name in (('nozzle_mcu', 12, 'extruder_heater'), ('mcu', 25, 'heater_bed')):
    commands, previous = [], None
    for line in (run / f'{mcu}.txt').read_text().splitlines():
        m = re.match(rf'queue_digital_out oid={oid} clock=(\d+) on_ticks=(\d+)', line)
        if m:
            clock = int(m[1])
            if previous is not None:
                clock |= previous >> 32 << 32
                clock += (1 << 32) if clock < previous else 0
            previous = clock
            commands.append((clock / 120e6, int(m[2]) / 12e6))
    checks.append((f'{name} commanded off at the end', bool(commands) and commands[-1][1] == 0))
    windows = [(float(d), float(w)) for d, w in re.findall(rf'{name}: duty (\S+) over (\S+) s',
                                                          (run / f'{mcu}.renode.log').read_text())]
    heated = [i for i, (d, _) in enumerate(windows) if d > 0]
    # the stream starts after identify, whole clock wraps later: the one count that puts the first commanded heat in
    # the model's first heated window
    up = re.search(r'^uptime high=(\d+) clock=(\d+)', (run / f'{mcu}.rx.txt').read_text(), re.M)
    base = ((int(up[1]) << 32) | int(up[2])) / 120e6
    base -= base % WRAP
    first = next(t for t, d in commands if d > 0)
    shift = base + round((0.05 + 10 * heated[0] + 5 - base - first) / WRAP) * WRAP
    commands = [(t + shift, d) for t, d in commands]
    worst, start = 0.0, 0.05
    for duty, width in windows:
        end = start + width
        spans = zip(commands, commands[1:] + [(end, 0)])
        commanded = sum(d * (min(t2, end) - max(t, start)) for (t, d), (t2, _) in spans if min(t2, end) > max(t, start))
        if duty > 0 or commanded > 0:
            worst = max(worst, abs(duty - commanded / width))
        start = end
    checks.append((f'{name}: model duty within 0.01 of commanded in {len(heated)} heated windows ({worst:.4f})',
                   worst <= 0.01))
for name, passed in checks:
    ok &= passed
    print(f'{"ok  " if passed else "FAIL"} {name}')
sys.exit(not ok)
EOF

python3 - "$HEAT" "$AGAIN" "$OUT" <<'EOF'
import json, re, shutil, sys
from pathlib import Path

# NAMED: what follows the moment klippy starts heating, which sets the PWM's phase against the ADC samples, and nothing else
# may differ: the heaters' queue_digital_out (nozzle_mcu oid 12, mcu oid 25), their thermistor reports (oid 11, 24), and
# temperature and power of extruder and bed in the status.
COMMANDS = {'nozzle_mcu.txt': 12, 'mcu.txt': 25}
REPORTS = {'nozzle_mcu.rx.txt': 11, 'mcu.rx.txt': 24}
for run, name in zip(sys.argv[1:3], ('heat', 'again')):
    dst = Path(sys.argv[3], name)
    dst.mkdir()
    for path in Path(run).iterdir():
        if not path.is_file() or path.is_symlink():
            continue
        text = None
        if path.name in COMMANDS:
            text = re.sub(rf'^queue_digital_out oid={COMMANDS[path.name]} .*\n', '', path.read_text(), flags=re.M)
        elif path.name in REPORTS:
            text = re.sub(rf'^(analog_in_state oid={REPORTS[path.name]} .*value=)\d+', r'\1<named>', path.read_text(),
                          flags=re.M)
        elif path.name.startswith('status-'):
            status = json.loads(path.read_text())
            for heater in ('extruder', 'heater_bed'):
                for key in ('temperature', 'power'):
                    if key in status.get(heater, {}):
                        status[heater][key] = '<named>'
            text = json.dumps(status)
        if text is None:
            shutil.copyfile(path, dst / path.name)
        else:
            (dst / path.name).write_text(text)
EOF
echo "== heat against again, the named differences masked"
python3 tests/emulator/diff.py "$OUT/heat" "$OUT/again" || fail=1

echo "== MCU time-source load (GetTimeSourceInfo at the end of each run)"
for run in "$PLAIN" "$IDLE" "$HEAT" "$AGAIN"; do
  for m in mcu nozzle_mcu; do
    printf '%s %s: %s\n' "$run" "$m" "$(grep -o 'Cumulative load: [0-9.]*' "$run/$m.renode.console" | tail -1)"
  done
done
[ "$fail" = 0 ] && echo "== thermal gate passes" || echo "== thermal gate FAILS"
exit $fail
