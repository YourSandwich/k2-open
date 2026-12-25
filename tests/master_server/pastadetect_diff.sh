#!/bin/bash
# Replay of PastaDetectV2: builds pastadetect_diff.so (the driver includes our PastaDetectV2.c) with stock's compiler
# line, runs stock master-server 1.1.8.0 under qemu-arm-static with it preloaded (main never runs); exit 0 only when
# every step matches and stock reproduces the corpus's unit log. --mutant ENTRY breaks our function of that stock
# 1.1.8.0 entry (the cases below); the run must then fail with MISMATCH lines. Usage:
# tests/master_server/pastadetect_diff.sh OUT_DIR [--mutant ENTRY]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
mkdir -p "$OUT/src"
cp programs/master_server/Control/PastaDetectV2.c programs/master_server/include/{PastaDetectV2,AiMode,logc}.h \
  tests/master_server/pastadetect_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  file=PastaDetectV2.c
  case "${3:-}" in
    0x4fff8) file=AiMode.h edit='s|        return "unknown enum string.";|        return "unknown";|' ;;
    0x500c0) file=AiMode.h edit='s|        return 8;|        return 9;|' ;;
    0x50224) edit='s|    action.hits = hits;|    action.hits = hits + 1;|' ;;
    0x50288) edit='/^static void PastaDetectV2ClearState/,/^}/ s|s->paused = false;|s->paused = true;|' ;;
    0x50308) edit='s|return s->conditions.modeOn \&\& s->conditions.camera \&\& |return s->conditions.modeOn \&\& |' ;;
    0x5038c) edit='s|PastaDetectV2SessionValid(s) \&\& s->conditions.printing|PastaDetectV2SessionValid(s) \|\| s->conditions.printing|' ;;
    0x503e0) edit='s|if (s->consecutive < 2)|if (s->consecutive < 3)|' ;;
    0x50428) edit='/^static void PastaDetectV2EnterStep1/,/^}/ s|s->pending = false;|s->pending = true;|' ;;
    0x5047c) edit='/PastaDetectV2EnterQuiet(PastaDetectV2State/,/^}/ s|s->quietReview = 0;|s->quietReview = 1;|' ;;
    0x504dc) edit='s|elapsed = nowMs - s->lastMs;|elapsed = nowMs - s->lastMs + 1;|' ;;
    0x506a0) edit='/PastaDetectV2OnStep1Result(PastaDetectV2State/,/^}/ s|s->consecutive = 1;|s->consecutive = 2;|' ;;
    0x50868) edit='s|if (s->consecutive < 3) {|if (s->consecutive < 4) {|' ;;
    0x50b10) edit='s|if (s->consecutive > 2) {|if (s->consecutive > 3) {|' ;;
    0x50cc4) edit='s|s->thresholds.confirm = 0.7f;|s->thresholds.confirm = 0.75f;|' ;;
    0x50d68) edit='/^void PastaDetectV2Reset/,/^}/ s|PastaDetectV2ClearState(s);|(void)s;|' ;;
    0x50dd0) edit='/^void PastaDetectV2Deinit/,/^}/ s|s->inited = false;|(void)s;|' ;;
    0x50e54) edit='s|s->conditions = \*conditions;|(void)conditions;|' ;;
    0x50ee8) edit='s|s->thresholds = \*thresholds;|(void)thresholds;|' ;;
    0x50f70) edit='/^void PastaDetectV2SetPaused/,/^}/ s|s->paused = true;|s->paused = false;|' ;;
    0x50fdc) edit='s|paused = s->paused;|paused = !s->paused;|' ;;
    0x51054) edit='/^PastaDetectV2Action PastaDetectV2Tick/,/^}/ s|if (s->pending) {|if (false) {|' ;;
    0x517ac) edit='/^PastaDetectV2Action PastaDetectV2OnResult/,/^}/ s|s->pending = false;|(void)s;|' ;;
    0x51a9c) edit='s|s->state = PASTA_RESUME_EXTRA_CHECK;|s->state = PASTA_QUIET_PERIOD;|' ;;
    0x51c40) edit='/^PastaDetectV2Action PastaDetectV2PrintEnd/,/^}/ s|if (s->faultRaised)|if (!s->faultRaised)|' ;;
    0x51d14) edit='s|return PastaDetectV2PrintEnd();|PastaDetectV2PrintEnd(); return PastaDetectV2ActionMake(1, 0.0f, 0, false);|' ;;
    0x51d3c) edit='s|state = s->state;|state = s->state + 1;|' ;;
    0x51db4) edit='s|return "QuietPeriod";|return "Quiet";|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/$file"
  if cmp -s "$OUT/src/$file" "$(find programs/master_server -name "$file")"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -o /w/pastadetect_diff.so pastadetect_diff.c -lpthread'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 300 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/pastadetect_diff.so" \
  -E K2_PD_CORPUS="$PWD/tests/master_server/parity/PastaDetectV2/replay.tsv" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
