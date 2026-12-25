#!/bin/bash
# The gates for motor_control_wrapper on one form of ours: py (the source run directly) or compiled
# (klipper/toolchain/cython_build.sh). Surface, the three init captures, the differential and the motion-safety check are compared
# with the committed stock references, then stock and ours boot with empty.gcode (K2_BOOT_LIVE=1 boots against the
# genuine MCU firmware instead). --perf adds the CPU-time ratio of ours to stock (ten interleaved runs of each, median
# per scenario). K2_KEEP_TMP=1 keeps the run's temporary directory.
#   [K2_BOOT_LIVE=1] [K2_KEEP_TMP=1] tests/klipper/motor_control_wrapper_gates.sh py|compiled [--perf]
set -euo pipefail
cd "$(dirname "$0")/../.."
FORM=$1
M=motor_control_wrapper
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
DEV=(--deviation 16)  # klipper/deviations.md 16: <function Q> in the .py form, <cyfunction Q> in stock
if [ "$FORM" = compiled ]; then
  OURS=(tests/harness/ours.py --compiled)
  SWAP=${K2_CACHE:-$HOME/.cache/k2-open}/cython/$M.cpython-39.so
  DEV=()
fi
run() { tests/harness/run.sh "$@" 2>>"$OUT/stderr" | { grep -vxF "$GCC" || true; }; }
reprs() { if [ "$FORM" = py ]; then sed 's/<cyfunction /<function /' "$1"; else cat "$1"; fi; }

echo "== surface ($FORM)"
run "${OURS[@]}" tests/harness/surface.py $M > "$OUT/surface.txt"
if [ "$FORM" = py ]; then  # klipper/deviations.md 4
  diff <(grep -vxF 'import builtins as __builtins__' $REF.surface.txt) "$OUT/surface.txt"
else
  diff $REF.surface.txt "$OUT/surface.txt"
fi

echo "== init ($FORM)"
REQ=('[stepper_x]position_min=-10' '[stepper_y]position_min=-6.2')
BOX=(--load=box '[box]bus=serial485' '[stepper_x]position_max=352.5' '[stepper_y]position_max=400'
     '[extruder]max_temp=390' '[printer]max_velocity=800')
CL=(motor_closed_loop=x,y,z,z1,e motor_x_dir=PB9,0 motor_x_step=PB10,0 motor_x_stall=PB11
    'motor_y_dir=!PB7,0' motor_y_step=PB8,0 motor_y_stall=PB12 motor_z_dir=PB5,0 motor_z_step=PB6,1
    motor_z_stall=PB13 motor_z1_dir=PA1,1 motor_z1_step=PB15,1 motor_z1_stall=PA10
    motor_e_stall=nozzle_mcu:PB12)
run "${OURS[@]}" tests/harness/init_probe.py $M motor_control switch=1 "${REQ[@]}" "${BOX[@]}" > "$OUT/init.txt"
diff <(reprs $REF.init.txt) <(reprs "$OUT/init.txt")
run "${OURS[@]}" tests/harness/init_probe.py $M motor_control switch=0 "${REQ[@]}" "${BOX[@]}" > "$OUT/init.switch-0.txt"
diff <(reprs $REF.init.switch-0.txt) <(reprs "$OUT/init.switch-0.txt")
run "${OURS[@]}" tests/harness/init_probe.py $M motor_control switch=1 "${REQ[@]}" "${CL[@]}" "${BOX[@]}" > "$OUT/init.cl.txt"
diff <(reprs "$REF.init.motor_closed_loop-x,y,z,z1,e.txt") <(reprs "$OUT/init.cl.txt")

echo "== differential ($FORM)"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py > "$OUT/drive.txt"
SKIP=()
if [ "$FORM" = py ]; then
  for s in value_type_int value_type_bytes value_type_str_subclass tolerance_int tolerance_bool \
           tolerance_none tolerance_str tolerance_float_subclass; do  # klipper/deviations.md 14
    SKIP+=("Motor_Control.motor_init.MotorFlashParam.__init__/$s")
  done
  SKIP+=(Motor_Control.motor_init/eval_closure_self Motor_Control.motor_init/eval_closure_config)  # 15
fi
drop() {
  awk 'BEGIN { for (i = 2; i < ARGC; i++) skip[ARGV[i]] = 1; ARGC = 2 }
       /^== / { keep = !(substr($0, 4) in skip) } keep' "$@"
}
drop $REF.drive.txt "${SKIP[@]}" > "$OUT/stock.drive.txt"
drop "$OUT/drive.txt" "${SKIP[@]}" > "$OUT/ours.drive.txt"
python3 tests/harness/drive_diff.py "$OUT/stock.drive.txt" "$OUT/ours.drive.txt" "${DEV[@]}"

echo "== motion safety ($FORM)"
python3 tests/klipper/${M}_motion.py "$OUT/stock.drive.txt" "$OUT/ours.drive.txt" klipper/modules/$M.py "${DEV[@]}"

echo "== boot drop-in ($FORM)"
MASK=()
[ "$FORM" = py ] && MASK=(--mask-caller)  # klipper/deviations.md 3
tests/emulator/run.sh "$OUT/boot_stock" tests/emulator/gcode/empty.gcode >>"$OUT/stderr" 2>&1
tests/emulator/run.sh "$OUT/boot_ours" tests/emulator/gcode/empty.gcode "$SWAP" >>"$OUT/stderr" 2>&1
python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/boot_stock" "$OUT/boot_ours"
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
for label, prefix in (('all', ''), ('bring-up', 'Motor_Control.set_motor_pin/'),
                      ('verification', 'Motor_Control.verify_sys_param/'),
                      ('stall inputs', 'Motor_Control.check_protection_code/'), ('status', 'Motor_Control.get_status/')):
    names = [n for n in stock if n.startswith(prefix)]
    ratios = sorted(ours[n] / stock[n] for n in names)
    s, o = sum(stock[n] for n in names), sum(ours[n] for n in names)
    print(f'{label}: {len(names)} scenarios, stock {s * 1e3:.1f} ms, ours {o * 1e3:.1f} ms, total ratio '
          f'{o / s:.2f}, median {statistics.median(ratios):.2f}, max {ratios[-1]:.2f}')
EOF
