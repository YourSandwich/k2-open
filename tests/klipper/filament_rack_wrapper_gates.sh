#!/bin/bash
# The gates for filament_rack_wrapper on one form of ours: py (the source run directly) or compiled
# (klipper/toolchain/cython_build.sh). Surface, the three init traces, the differential and the box consumers are compared with
# the committed stock references; the boot drop-in compares a whole boot (tests/emulator, empty gcode and
# tests/klipper/filament_rack_wrapper_boot.gcode) with a stock boot run alongside. --perf adds the CPU-time ratio of ours to
# stock (ten interleaved runs of each, median per scenario). K2_KEEP_TMP=1 keeps the run's temporary directory.
#   [K2_KEEP_TMP=1] tests/klipper/filament_rack_wrapper_gates.sh py|compiled [--perf]
set -euo pipefail
cd "$(dirname "$0")/../.."
FORM=$1
M=filament_rack_wrapper
REF=tests/recorded/$M
GCC='GCC compiler not found. Skipping compilation.'
OUT=$(mktemp -d)
if [ "${K2_KEEP_TMP:-}" = 1 ]; then
  echo "keeping $OUT"
else  # a failing step ends the run through set -e: print what the probes wrote to stderr before $OUT goes
  trap 'status=$?; [ "$status" = 0 ] || cat -- "$OUT/stderr" >&2 2>/dev/null; rm -rf -- "$OUT"; exit "$status"' EXIT
fi
OURS=(tests/harness/ours.py)
SWAP=klipper/modules/$M.py
if [ "$FORM" = compiled ]; then
  OURS=(tests/harness/ours.py --compiled)
  SWAP=${K2_CACHE:-$HOME/.cache/k2-open}/cython/$M.cpython-39.so
fi
run() { tests/harness/run.sh "$@" 2>>"$OUT/stderr" | { grep -vxF "$GCC" || true; }; }

echo "== surface ($FORM)"
run "${OURS[@]}" tests/harness/surface.py $M > "$OUT/surface.txt"
if [ "$FORM" = py ]; then  # klipper/deviations.md 4
  diff <(grep -vxF 'import builtins as __builtins__' $REF.surface.txt) "$OUT/surface.txt"
else
  diff $REF.surface.txt "$OUT/surface.txt"
fi
echo "== init ($FORM)"
run "${OURS[@]}" tests/harness/init_probe.py $M filament_rack > "$OUT/init.txt"
diff $REF.init.txt "$OUT/init.txt"
run "${OURS[@]}" tests/harness/init_probe.py $M filament_rack 'not_pin=!PA5' > "$OUT/init.not_pin-set.txt"
diff $REF.init.not_pin-set.txt "$OUT/init.not_pin-set.txt"
run "${OURS[@]}" tests/harness/init_probe.py $M filament_rack '[motor_control]switch=1' > "$OUT/init.switch-1.txt"
diff $REF.init.motor_control.switch-1.txt "$OUT/init.switch-1.txt"
echo "== differential ($FORM)"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py > "$OUT/drive.txt"
ALLOW=()
if [ "$FORM" = py ]; then  # klipper/deviations.md 1: Cython's wording of these errors
  for s in check_rfid_valid/rfid_None send_data/reply_int get_material_target_temp/type_int \
           get_material_target_speed/type_int get_material_type/type_int get_status/no_eventtime; do
    ALLOW+=(--runtime-error FilamentRackWrapper.$s)
  done
fi
python3 tests/harness/drive_diff.py $REF.drive.txt "$OUT/drive.txt" "${ALLOW[@]}"
echo "== box consumers ($FORM)"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_box_scenarios.py > "$OUT/box.txt"
python3 tests/harness/drive_diff.py $REF.box.drive.txt "$OUT/box.txt"
echo "== boot drop-in ($FORM)"
MASK=()
[ "$FORM" = py ] && MASK=(--mask-caller)  # klipper/deviations.md 3
for gcode in tests/emulator/gcode/empty.gcode tests/klipper/${M}_boot.gcode; do
  name=$(basename "$gcode" .gcode)
  tests/emulator/run.sh "$OUT/boot_stock_$name" "$gcode" >>"$OUT/stderr" 2>&1
  tests/emulator/run.sh "$OUT/boot_ours_$name" "$gcode" "$SWAP" >>"$OUT/stderr" 2>&1
  python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/boot_stock_$name" "$OUT/boot_ours_$name"
done
echo "== all gates pass ($FORM)"

[ "${2:-}" = --perf ] || exit 0
for i in $(seq 10); do
  tests/harness/run.sh tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py 2>"$OUT/drive_stock_$i" >/dev/null
  tests/harness/run.sh "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py 2>"$OUT/drive_ours_$i" >/dev/null
done
python3 - "$OUT" <<'EOF'
import glob, statistics, sys
def typical(pattern):
    out = {}
    for path in glob.glob(f'{sys.argv[1]}/{pattern}'):
        for line in open(path):
            if line.startswith('cpu\t'):
                _, name, t = line.split('\t')
                out.setdefault(name, []).append(float(t))
    return {name: statistics.median(times) for name, times in out.items()}
stock, ours = typical('drive_stock_*'), typical('drive_ours_*')
for label, prefix in (('all', ''), ('get_status', 'FilamentRackWrapper.get_status/'),
                      ('material getters', 'FilamentRackWrapper.get_material_')):
    names = [n for n in stock if n.startswith(prefix)]
    ratios = sorted(ours[n] / stock[n] for n in names)
    s, o = sum(stock[n] for n in names), sum(ours[n] for n in names)
    print(f'{label}: {len(names)} scenarios, stock {s * 1e3:.1f} ms, ours {o * 1e3:.1f} ms, total ratio '
          f'{o / s:.2f}, median {statistics.median(ratios):.2f}, max {ratios[-1]:.2f}')
EOF
