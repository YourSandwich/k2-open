#!/bin/bash
# The gates for serial_485_wrapper on one form of ours: py (the source run directly) or compiled
# (klipper/toolchain/cython_build.sh). Surface, init trace, differential and PTY are compared with the committed stock references;
# --perf adds the CPU-time ratio of ours to stock (ten interleaved runs of each, median per scenario: a scenario takes
# about 1 ms and varies by tens of percent between runs under qemu). --rust reruns the PTY gate with that c_helper.so
# mounted over stock's (klipper/chelper/build.sh). K2_KEEP_TMP=1 keeps the run's temporary directory.
#   [K2_KEEP_TMP=1] tests/klipper/serial_485_wrapper_gates.sh py|compiled [--perf] [--dropin] [--rust <c_helper.so>]
set -euo pipefail
cd "$(dirname "$0")/../.."
FORM=$1
shift
PERF= DROPIN= RUST=
while [ $# -gt 0 ]; do
  case $1 in
    --perf) PERF=1;;
    --dropin) DROPIN=1;;
    --rust) RUST=$(realpath "$2"); shift;;
    *) echo "unknown option: $1" >&2; exit 2;;
  esac
  shift
done
M=serial_485_wrapper
REF=tests/recorded/$M
GCC='GCC compiler not found. Skipping compilation.'
OUT=$(mktemp -d)
if [ "${K2_KEEP_TMP:-}" = 1 ]; then
  echo "keeping $OUT"
else  # a failing step ends the run through set -e: print what the probes wrote to stderr before $OUT goes
  trap 'status=$?; [ "$status" = 0 ] || cat -- "$OUT/stderr" >&2 2>/dev/null; rm -rf -- "$OUT"; exit "$status"' EXIT
fi
OURS=(tests/harness/ours.py)
[ "$FORM" = compiled ] && OURS=(tests/harness/ours.py --compiled)
run() { tests/harness/run.sh "$@" 2>>"$OUT/stderr" | { grep -vxF "$GCC" || true; }; }

echo "== surface ($FORM)"
run "${OURS[@]}" tests/harness/surface.py $M > "$OUT/surface.txt"
if [ "$FORM" = py ]; then  # klipper/deviations.md 4
  diff <(grep -vxF 'import builtins as __builtins__' $REF.surface.txt) "$OUT/surface.txt"
else
  diff $REF.surface.txt "$OUT/surface.txt"
fi
echo "== init ($FORM)"
run "${OURS[@]}" tests/harness/init_probe.py $M 'serial_485 serial485' serial=/dev/ttyS5 > "$OUT/init.txt"
diff $REF.init.txt "$OUT/init.txt"
echo "== differential ($FORM)"
run "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py > "$OUT/drive.txt"
ALLOW=()
[ "$FORM" = py ] && ALLOW=(--runtime-error 'Serialhdl_485.__init__/get_ffi_short')  # DEVIATIONS 1
python3 tests/harness/drive_diff.py $REF.drive.txt "$OUT/drive.txt" "${ALLOW[@]}"
echo "== pty ($FORM)"
{ run "${OURS[@]}" tests/klipper/${M}_pty.py $M; run "${OURS[@]}" tests/klipper/${M}_pty.py $M shutdown_in_flight; } > "$OUT/pty.txt"
diff $REF.pty.txt "$OUT/pty.txt"
if [ -n "$RUST" ]; then
  echo "== pty on $RUST ($FORM)"
  { K2_CHELPER=$RUST run "${OURS[@]}" tests/klipper/${M}_pty.py $M
    K2_CHELPER=$RUST run "${OURS[@]}" tests/klipper/${M}_pty.py $M shutdown_in_flight; } > "$OUT/pty_rust.txt"
  diff $REF.pty.txt "$OUT/pty_rust.txt"
fi
if [ -n "$DROPIN" ]; then
  echo "== drop-in ($FORM)"
  SWAP=klipper/modules/$M.py MASK=--mask-caller
  [ "$FORM" = compiled ] && SWAP=${K2_CACHE:-$HOME/.cache/k2-open}/cython/$M.cpython-39.so MASK=
  tests/emulator/run.sh "$OUT/boot_stock" tests/emulator/gcode/empty.gcode >>"$OUT/stderr" 2>&1
  tests/emulator/run.sh "$OUT/boot_ours" tests/emulator/gcode/empty.gcode "$SWAP" >>"$OUT/stderr" 2>&1
  python3 tests/emulator/diff.py $MASK "$OUT/boot_stock" "$OUT/boot_ours"
fi
echo "== all gates pass ($FORM)"

[ -n "$PERF" ] || exit 0
for i in $(seq 10); do
  tests/harness/run.sh tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py 2>"$OUT/drive_stock_$i" >/dev/null
  tests/harness/run.sh "${OURS[@]}" tests/harness/drive.py $M stock tests/klipper/${M}_scenarios.py 2>"$OUT/drive_ours_$i" >/dev/null
  tests/harness/run.sh tests/klipper/${M}_pty.py $M burst 2>"$OUT/pty_stock_$i" >/dev/null
  tests/harness/run.sh "${OURS[@]}" tests/klipper/${M}_pty.py $M burst 2>"$OUT/pty_ours_$i" >/dev/null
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
for kind in 'drive', 'pty':
    stock, ours = typical(f'{kind}_stock_*'), typical(f'{kind}_ours_*')
    ratios = sorted(ours[n] / stock[n] for n in stock)
    print(f'{kind}: {len(ratios)} scenarios, stock {sum(stock.values()) * 1e3:.1f} ms, ours '
          f'{sum(ours.values()) * 1e3:.1f} ms, total ratio {sum(ours.values()) / sum(stock.values()):.2f}, '
          f'median {statistics.median(ratios):.2f}, max {ratios[-1]:.2f}')
EOF
