#!/bin/bash
# The gates for prtouch_v3_wrapper on one form of ours: py (the source run directly) or compiled
# (klipper/toolchain/cython_build.sh). Surface, the six init captures, the differential, the probe replay and the motion-safety
# check are compared with the committed stock references, then stock and ours boot with empty.gcode and
# tests/klipper/prtouch_v3_wrapper_boot.gcode. --perf adds the CPU-time ratio of ours to stock (ten interleaved runs of each,
# median per scenario). K2_KEEP_TMP=1 keeps the run's temporary directory.
#   [K2_BOOT_LIVE=1, the host load checked first] [K2_KEEP_TMP=1] tests/klipper/prtouch_v3_wrapper_gates.sh py|compiled [--perf]
set -euo pipefail
cd "$(dirname "$0")/../.."
FORM=$1
M=prtouch_v3_wrapper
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
reprs() {  # klipper/deviations.md 16, the repr and the attribute listing's type name
  if [ "$FORM" = py ]; then sed 's/<cyfunction /<function /; s/: cython_function_or_method = /: function = /' "$1"; else cat "$1"; fi
}

echo "== surface ($FORM)"
run "${OURS[@]}" tests/harness/surface.py $M > "$OUT/surface.txt"
if [ "$FORM" = py ]; then  # klipper/deviations.md 4
  diff <(grep -vxF 'import builtins as __builtins__' $REF.surface.txt) "$OUT/surface.txt"
else
  diff $REF.surface.txt "$OUT/surface.txt"
fi

echo "== init ($FORM)"
REQ=('step_swap_pin=!PC7' 'pres_cs0_pin=nozzle_mcu:PB13, nozzle_mcu:PB14' 'pres_swap_pin=nozzle_mcu:PA15'
     '[extruder]step_pin=nozzle_mcu:PB5')
init() {
  local name=$1; shift
  run "${OURS[@]}" tests/harness/init_probe.py $M prtouch_v3 "${REQ[@]}" "$@" > "$OUT/init.$name.txt"
  diff <(reprs $REF.init$name.txt) <(reprs "$OUT/init.$name.txt")
}
init ''
init .pres_use_hx711-True pres_use_hx711=True
init .pres_adc0_pin-set pres_adc0_pin=nozzle_mcu:PA0
init .tmc2209_stepper_z-section '[tmc2209 stepper_z]uart_pin=PA0'
init .tmc2209_extruder-section '[tmc2209 extruder]uart_pin=PA0'
init .prth_nag_zend-set prth_nag_zend=PA0

echo "== differential ($FORM)"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py > "$OUT/drive.txt"
SKIP=()
if [ "$FORM" = py ]; then
  for s in title_int title_int_not_raised title_str_subclass err_code_tuple err_code_dict_subclass vals_tuple \
           vals_list_subclass; do  # klipper/deviations.md 17
    SKIP+=("PRTouchEndstopWrapper.check_reise/$s")
  done
fi
drop() {
  awk 'BEGIN { for (i = 2; i < ARGC; i++) skip[ARGV[i]] = 1; ARGC = 2 }
       /^== / { keep = !(substr($0, 4) in skip) } keep' "$@"
}
drop $REF.drive.txt "${SKIP[@]}" > "$OUT/stock.drive.txt"
drop "$OUT/drive.txt" "${SKIP[@]}" > "$OUT/ours.drive.txt"
python3 tests/harness/drive_diff.py "$OUT/stock.drive.txt" "$OUT/ours.drive.txt" "${DEV[@]}"

echo "== probe replay ($FORM)"
# recorded live G28 probe windows through probe_finish (tests/klipper/${M}_replay.py), exact in both forms
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_replay.py > "$OUT/replay.txt"
python3 tests/harness/drive_diff.py $REF.replay.txt "$OUT/replay.txt"

echo "== motion safety ($FORM)"
python3 tests/klipper/${M}_motion.py "$OUT/stock.drive.txt" "$OUT/ours.drive.txt" klipper/modules/$M.py "${DEV[@]}"

echo "== boot drop-in ($FORM)"
MASK=()
[ "$FORM" = py ] && MASK=(--mask-caller)  # klipper/deviations.md 3
GCODES=(tests/emulator/gcode/empty.gcode tests/klipper/${M}_boot.gcode)
if [ -n "${K2_BOOT_LIVE:-}" ]; then
  GCODES=(tests/klipper/${M}_live.gcode)
  export K2_BOOT_RS485=1 K2_BOOT_IDLE=180
fi
for gcode in "${GCODES[@]}"; do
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
P = 'PRTouchEndstopWrapper.'
groups = (('all', ('',)),
          ('probe session', ('PrtouchPres.get_bst_time/', 'PrtouchStep.get_bst_zoft/', 'PrtouchPres._handle_resault/',
                             P + 'probe_prepare/', P + 'probe_finish/', P + 'unzip_data/', P + 'wait_moves/')),
          ('homing', (P + '_handle_homing_move', P + '_handle_home_rails', P + 'prec_get_zeor_z/', P + 'multi_probe_')),
          ('mesh', (P + 'probe_outlier_check/', P + 'cmd_BED_MESH_', P + 'bed_mesh_fall_comp_', P + 'cmd_PRTOUCH_PLATFORM_DET/')),
          ('apax analysis', ('PrtouchApax.cmd_AUTO_APAX/analysis', 'PrtouchApax._handle_resault/')))
for label, prefixes in groups:
    names = [n for n in stock if n.startswith(prefixes)]
    ratios = sorted(ours[n] / stock[n] for n in names)
    s, o = sum(stock[n] for n in names), sum(ours[n] for n in names)
    print(f'{label}: {len(names)} scenarios, stock {s * 1e3:.1f} ms, ours {o * 1e3:.1f} ms, total ratio '
          f'{o / s:.2f}, median {statistics.median(ratios):.2f}, max {ratios[-1]:.2f}')
EOF
