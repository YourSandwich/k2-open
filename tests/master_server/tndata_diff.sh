#!/bin/bash
# Slot data parser differential: stock's slot data parser and material database (their 1.1.8.0 factories) and ours
# each run in a stock master-server process under qemu-arm (tndata_diff.cpp preloaded) on the same generated files;
# the traces, stdout and stderr must be equal. --mutant NAME breaks our copy and exits 0 only when they then differ.
# Usage: tests/master_server/tndata_diff.sh OUT_DIR [--cases N] [--seed S] [--mutant NAME]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--cases N] [--seed S] [--mutant NAME]" >&2; exit 2; }
OUT=$(realpath -m "$1")
shift
cases=200 seed=0x7d41 mutant=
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
LIMIT=${K2_TD_TIMEOUT:-600}
C=programs/master_server/Control/CppModule
rm -rf -- "${OUT:?}/src" "${OUT:?}/run"
mkdir -p "$OUT/src" "$OUT/run"
cp programs/master_server/include/*.h programs/master_server/include/*.hpp $C/tn_data_parser.* $C/materialDatabase.* $C/tnDataBridge.* \
  $C/open_contracts.hpp $C/gcode_parser.hpp tests/master_server/tndata_diff.cpp "$OUT/src/"
mutate() {
  local file=$1 from=$2 to=$3
  grep -qF -- "$from" "$OUT/src/$file" || { echo "mutant $mutant not applied" >&2; exit 3; }
  sed -i "s/$(printf '%s' "$from" | sed 's/[][\/.*^$]/\\&/g')/$(printf '%s' "$to" | sed 's/[\/&]/\\&/g')/" "$OUT/src/$file"
}
case $mutant in
  '') ;;
  colour) mutate tn_data_parser.cpp '"-1" : color.substr(1)' '"-1" : color.substr(0)' ;;
  number) mutate tn_data_parser.cpp 'number >= 0 && number < 16' 'number >= 0 && number < 15' ;;
  letter) mutate tn_data_parser.cpp "key[2] > 'D'" "key[2] > 'E'" ;;
  first) mutate materialDatabase.cpp 'materials.find(id) == materials.end()' 'materials.find(id) != materials.end()' ;;
  missing) mutate materialDatabase.cpp '    return -1;' '    return 0;' ;;
  field) mutate tnDataBridge.cpp 'strdup(slot.colorValue.c_str())' 'strdup(slot.vender.c_str())' ;;
  tnn) mutate tn_data_parser.cpp 'emplace_back(key, tnn[key].asString())' 'emplace_back(key, key)' ;;
  *) echo "unknown mutant $mutant" >&2; exit 2 ;;
esac
flags='-O0 -fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror'
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec "
g++-8 -std=gnu++14 -shared $flags -I /headers -I . -o /w/tndata_diff.so tndata_diff.cpp tn_data_parser.cpp \
  materialDatabase.cpp tnDataBridge.cpp"
for side in stock ours; do
  rm -rf -- "${OUT:?}/run/files"
  mkdir -p "$OUT/run/files"
  timeout "$LIMIT" qemu-arm-static -L "$ROOTFS" -E HOME=/home/k2 -E LD_PRELOAD="$OUT/tndata_diff.so" \
    -E K2_TD_SIDE="$side" -E K2_TD_DIR="$OUT/run/files" -E K2_TD_TRACE="$OUT/run/$side.txt" -E K2_TD_CASES="$cases" \
    -E K2_TD_SEED="$seed" "$ROOTFS/usr/bin/master-server" > "$OUT/run/$side.stdout" 2> "$OUT/run/$side.stderr" ||
    { echo "$side exited $? ($(head -c 300 "$OUT/run/$side.stderr"))" >&2; exit 4; }
done
T=$OUT/run/stock.txt
grep -qx "END $cases cases" "$T" || { echo "stock trace has no END line" >&2; exit 4; }
stats="SLOT $(grep -c '^SLOT ' "$T") FOUND $(grep -cE '^SLOT .* -> [^-]' "$T") MAPPED $(grep -c '^MAPPED .* -> .' "$T")"
stats="$stats TCMD $(grep -c '^TCMD .* -> T' "$T") PA $(grep -c '^PA ' "$T") THROW $(grep -c ' THROW ' "$T")"
stats="$stats WARN $(grep -c 'tn_data_parser.cpp:50' "$T") DUMP $(grep -c '^DUMP' "$T")"
stats="$stats STDOUT $(wc -l < "$OUT/run/stock.stdout") STDERR $(wc -l < "$OUT/run/stock.stderr")"
echo "$stats"
for n in $stats; do
  [[ $n =~ ^[A-Z]+$ ]] && continue
  [ "$n" -gt 0 ] || { echo "a category of the generated cases is empty: $stats" >&2; exit 4; }
done
same=1
for f in txt stdout stderr; do
  cmp -s "$OUT/run/stock.$f" "$OUT/run/ours.$f" || same=0
done
if [ $same -eq 1 ]; then
  echo "TOTAL $(wc -l < "$T") lines, MISMATCH 0"
  [ -z "$mutant" ] && exit 0
  echo "mutant $mutant NOT caught"
  exit 1
fi
for f in txt stdout stderr; do
  diff "$OUT/run/stock.$f" "$OUT/run/ours.$f" > "$OUT/run/diff.$f" || [ $? -eq 1 ] || { echo "diff failed" >&2; exit 4; }
done
echo "TOTAL $(wc -l < "$T") lines, MISMATCH in $(for f in txt stdout stderr; do [ -s "$OUT/run/diff.$f" ] && printf '%s ' "$f"; done)"
cat "$OUT/run/diff.txt" "$OUT/run/diff.stdout" "$OUT/run/diff.stderr" | head -6 | cut -c1-300
[ -n "$mutant" ] || exit 1
echo "mutant $mutant caught"
