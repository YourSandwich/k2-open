#!/bin/bash
# The gates for box_wrapper on one form of ours: py (the source run directly) or compiled (klipper/toolchain/cython_build.sh).
# Surface, the three init captures, the differential over the five decode groups, the stock consumers and the
# motion-safety check are compared with the committed stock references, the Contains audit maps stock's `in` / `not in`
# sites onto our source, then stock and ours boot with empty.gcode. --perf adds the CPU-time ratio of ours to stock (ten
# interleaved runs of each, median per scenario). K2_KEEP_TMP=1 keeps the run's temporary directory.
#   [K2_BOOT_LIVE=1, the host load checked first] [K2_KEEP_TMP=1] tests/klipper/box_wrapper_gates.sh py|compiled [--perf]
set -euo pipefail
cd "$(dirname "$0")/../.."
FORM=$1
M=box_wrapper
REF=tests/recorded/$M
PARTS=(g1 g2 g3 g4 g5)
GCC='GCC compiler not found. Skipping compilation.'
OUT=$(mktemp -d)
if [ "${K2_KEEP_TMP:-}" = 1 ]; then
  echo "keeping $OUT"
else  # a failing step ends the run through set -e: print what the probes wrote to stderr before $OUT goes
  trap 'status=$?; [ "$status" = 0 ] || cat -- "$OUT/stderr" >&2 2>/dev/null; rm -rf -- "$OUT"; exit "$status"' EXIT
fi
OURS=(tests/harness/ours.py)
SWAP=klipper/modules/$M.py
DEV=(--deviation 16 --deviation 18)  # klipper/deviations.md 16 and 18
MDEV=(--deviation 16)
ALLOW=()
if [ "$FORM" = compiled ]; then
  OURS=(tests/harness/ours.py --compiled)
  SWAP=${K2_CACHE:-$HOME/.cache/k2-open}/cython/$M.cpython-39.so
  DEV=() MDEV=()
else
  for s in error.__init__/one_argument ParseData.__init__/extra_argument ParseData.__init__/keyword \
           ParseData.get_remain_len/msg_none ParseData.get_remain_len/msg_none_no_slots DryRunInfo.__init__/no_num \
           DryRunInfo.__init__/too_many BoxCfg.__init__/bus_missing BoxState.update_same_material_list/type_not_str \
           BoxAction.get_material_target_temp/type_int BoxAction.get_material_type/type_int \
           BoxAction.is_use_ending_material_flush/extrusion_false_no_keywords BoxAction.check_rfid_valid/none \
           BoxError.handle_event/as_registered MultiColorMeterialBoxWrapper.cmd_show_Tnn_data/colour_not_str \
           MultiColorMeterialBoxWrapper.load_dry_state/info_null; do  # klipper/deviations.md 1
    ALLOW+=(--runtime-error "$s")
  done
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
BOARD=(bus=serial485 '[stepper_x]position_min=-10' '[stepper_x]position_max=352.5' '[stepper_y]position_min=-6.2'
       '[stepper_y]position_max=400' '[extruder]max_temp=390' '[printer]max_velocity=800')
init() {
  local name=$1; shift
  run "${OURS[@]}" tests/harness/init_probe.py $M box "${BOARD[@]}" "$@" > "$OUT/init$name.txt"
  diff <(reprs $REF.init$name.txt) <(reprs "$OUT/init$name.txt")
}
init ''
init .has_extrude_pos-1 has_extrude_pos=1
init .switch_pin-set 'switch_pin=!nozzle_mcu:PB9'

echo "== differential ($FORM)"
for g in "${PARTS[@]}"; do
  cat $REF.drive.$g.txt
done > "$OUT/stock.drive.txt"
for g in "${PARTS[@]}"; do
  run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios_$g.py
done > "$OUT/ours.drive.txt"
python3 tests/harness/drive_diff.py "$OUT/stock.drive.txt" "$OUT/ours.drive.txt" "${ALLOW[@]}" "${DEV[@]}"

echo "== stock consumers ($FORM)"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_consumers.py > "$OUT/consumers.txt"
python3 tests/harness/drive_diff.py $REF.consumers.drive.txt "$OUT/consumers.txt" "${DEV[@]}"

echo "== motion safety ($FORM)"
cat "$OUT/stock.drive.txt" $REF.consumers.drive.txt > "$OUT/stock.all.txt"
cat "$OUT/ours.drive.txt" "$OUT/consumers.txt" > "$OUT/ours.all.txt"
python3 tests/klipper/${M}_motion.py "$OUT/stock.all.txt" "$OUT/ours.all.txt" klipper/modules/$M.py "${MDEV[@]}"

echo "== contains audit"
python3 tests/klipper/${M}_contains.py klipper/modules/$M.py | grep -v ' -> '

echo "== boot drop-in ($FORM)"
MASK=()
[ "$FORM" = py ] && MASK=(--mask-caller)  # klipper/deviations.md 3
[ -n "${K2_BOOT_LIVE:-}" ] && export K2_BOOT_RS485=1 K2_BOOT_CFS=1 K2_BOOT_IDLE=180
tests/emulator/run.sh "$OUT/boot_stock" tests/emulator/gcode/empty.gcode >>"$OUT/stderr" 2>&1
tests/emulator/run.sh "$OUT/boot_ours" tests/emulator/gcode/empty.gcode "$SWAP" >>"$OUT/stderr" 2>&1
python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/boot_stock" "$OUT/boot_ours"
echo "== all gates pass ($FORM)"

[ "${2:-}" = --perf ] || exit 0
for i in $(seq 10); do
  for g in "${PARTS[@]}"; do
    tests/harness/run.sh tests/harness/drive.py $M stock tests/klipper/${M}_scenarios_$g.py 2>>"$OUT/drive_stock_$i" >/dev/null
    tests/harness/run.sh "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios_$g.py 2>>"$OUT/drive_ours_$i" >/dev/null
  done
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
groups = (('all', ('',)), ('lower classes', ('error.', 'BoxError.', 'ParseData.', 'BoxCfg.', 'BoxState.', 'BoxSave.',
                                              'CutSensor.', 'DryRunInfo.')),
          ('BoxAction', ('BoxAction.',)), ('wrapper', ('MultiColorMeterialBoxWrapper.',)))
for label, prefixes in groups:
    names = [n for n in stock if n.startswith(prefixes)]
    ratios = sorted(ours[n] / stock[n] for n in names)
    s, o = sum(stock[n] for n in names), sum(ours[n] for n in names)
    print(f'{label}: {len(names)} scenarios, stock {s * 1e3:.1f} ms, ours {o * 1e3:.1f} ms, total ratio '
          f'{o / s:.2f}, median {statistics.median(ratios):.2f}, max {ratios[-1]:.2f}')
EOF
