#!/bin/bash
# Colour match differential: stock's colour match (its 1.1.8.0 entries) and ours each run in a stock master-server
# process under qemu-arm (colormatch_diff.cpp preloaded) through the same generated cases; the two traces must be
# equal. --mutant NAME breaks our copy first and exits 0 only when the traces then differ (a failed build or crash is
# no catch). Usage: tests/master_server/colormatch_diff.sh OUT_DIR [--cases N] [--seed S] [--mutant NAME]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--cases N] [--seed S] [--mutant NAME]" >&2; exit 2; }
OUT=$(realpath -m "$1")
shift
cases=200 seed=0x4b32 mutant=
while [ $# -gt 0 ]; do
  case $1 in
    --cases) cases=${2:?--cases needs a number}; shift 2 ;;
    --seed) seed=${2:?--seed needs a number}; shift 2 ;;
    --mutant) mutant=${2:?--mutant needs a name}; shift 2 ;;
    *) echo "unknown argument $1" >&2; exit 2 ;;
  esac
done
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
LIMIT=${K2_CM_TIMEOUT:-600}
rm -rf -- "${OUT:?}/src" "${OUT:?}/run"
mkdir -p "$OUT/src" "$OUT/run"
cp programs/master_server/include/*.h programs/master_server/include/*.hpp programs/master_server/Control/MultiColor/*.hpp \
  programs/master_server/Control/MultiColor/colorMatch.cpp programs/master_server/Control/MultiColor/colourDistance.[ch] \
  tests/master_server/colormatch_diff.cpp "$OUT/src/"
mutate() {
  local file=$1 from=$2 to=$3
  grep -qF -- "$from" "$OUT/src/$file" || { echo "mutant $mutant not applied" >&2; exit 3; }
  sed -i "s/$(printf '%s' "$from" | sed 's/[][\/.*^$]/\\&/g')/$(printf '%s' "$to" | sed 's/[\/&]/\\&/g')/" "$OUT/src/$file"
}
case $mutant in
  '') ;;
  weight) mutate colourDistance.c 'deltaE2000(lab1, lab2, 0.8, 0.6, 0.8)' 'deltaE2000(lab1, lab2, 0.8, 0.6, 0.7)' ;;
  hue) mutate colourDistance.c 'dh += h1 >= h2 ? 360 : -360;' 'dh += h1 >= h2 ? -360 : 360;' ;;
  cosf) mutate colourDistance.c '0.17 * cosf((hBar - 30)' '0.17 * cos((hBar - 30)' ;;
  used) mutate colorMatch.cpp 'material.second.isMatch = true;' 'material.second.isMatch = false;' ;;
  prefix) mutate colorMatch.cpp 'it->first.size() >= boxName.size()' 'it->first.size() > boxName.size()' ;;
  count) mutate colorMatch.cpp '*count = *count + 1;' '*count = *count + 2;' ;;
  udisk) mutate colorMatch.cpp 'udiskMounted[0] == 0' 'udiskMounted[0] != 0' ;;
  *) echo "unknown mutant $mutant" >&2; exit 2 ;;
esac
flags='-O0 -fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror'
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec "
gcc-8 -c $flags -I /headers -I . -o colourDistance.o colourDistance.c
g++-8 -std=gnu++14 -shared $flags -I /headers -I . -o /w/colormatch_diff.so colormatch_diff.cpp colorMatch.cpp \
  colourDistance.o"
for side in stock ours; do
  rm -rf -- "${OUT:?}/run/files"
  mkdir -p "$OUT/run/files"
  timeout "$LIMIT" qemu-arm-static -L "$ROOTFS" -E HOME=/home/k2 -E LD_PRELOAD="$OUT/colormatch_diff.so" \
    -E K2_CM_SIDE="$side" -E K2_CM_DIR="$OUT/run/files" -E K2_CM_TRACE="$OUT/run/$side.txt" -E K2_CM_CASES="$cases" \
    -E K2_CM_SEED="$seed" "$ROOTFS/usr/bin/master-server" > "$OUT/run/$side.stdout" 2> "$OUT/run/$side.stderr" ||
    { echo "$side exited $? ($(head -c 300 "$OUT/run/$side.stderr"))" >&2; exit 4; }
done
T=$OUT/run/stock.txt
grep -qx "END $cases cases" "$T" || { echo "stock trace has no END line" >&2; exit 4; }
stats="DIST $(grep -c '^DIST ' "$T") RESULT $(grep -c '^RESULT ' "$T") MATCHED $(grep -cE '^RESULT .* -> .*=T[0-9]' "$T")"
stats="$stats REQUEST $(grep -c '^REQUEST ' "$T") REMOVEBOX1 $(grep -c '^REMOVEBOX .* -> 1$' "$T")"
stats="$stats UDISK $(grep -c 'U disk connection interrupted' "$T") EXACT $(grep -c ' 0000000000000000$' "$T")"
echo "$stats"
for n in $stats; do
  [[ $n =~ ^[A-Z0-9]+$ ]] && continue
  [ "$n" -gt 0 ] || { echo "a category of the generated cases is empty: $stats" >&2; exit 4; }
done
if cmp -s "$T" "$OUT/run/ours.txt"; then
  echo "TOTAL $(wc -l < "$T") lines, MISMATCH 0"
  [ -z "$mutant" ] && exit 0
  echo "mutant $mutant NOT caught"
  exit 1
fi
echo "TOTAL $(wc -l < "$T") lines, MISMATCH at line $(cmp "$T" "$OUT/run/ours.txt" | sed -n 's/.* line \([0-9]*\)$/\1/p')"
diff "$T" "$OUT/run/ours.txt" > "$OUT/run/diff.txt" || [ $? -eq 1 ] || { echo "diff failed" >&2; exit 4; }
head -6 "$OUT/run/diff.txt" | cut -c1-300
[ -n "$mutant" ] || exit 1
echo "mutant $mutant caught"
