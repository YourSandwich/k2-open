#!/bin/bash
# Material model replay: per boot of stock master-server logs (cfs_model_corpus.py), stock's boxList and ours each run
# in a stock master-server process under qemu-arm (cfs_model_diff.cpp preloaded), then cfs_model_check.py: (a) stock's
# trace equals the logs, (b) ours equals stock's. --mutant NAME breaks our copy first and exits 0 only when a verdict
# then reports a mismatch (a failed build or a crash is no catch). Usage: tests/master_server/cfs_model_diff.sh
# OUT_DIR LOG... [--mutant selected|scrap|sn|useup|split]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 2 ] || { echo "usage: $0 OUT_DIR LOG... [--mutant NAME]" >&2; exit 2; }
OUT=$(realpath -m "$1")
shift
mutant=
logs=()
while [ $# -gt 0 ]; do
  case $1 in
    --mutant) mutant=${2:?--mutant needs a name}; shift 2 ;;
    *) logs+=("$(realpath "$1")"); shift ;;
  esac
done
[ ${#logs[@]} -gt 0 ] || { echo "no log given" >&2; exit 2; }
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
DB=/etc/sysConfig/defData/material/F008_material_database.json
mkdir -p "$OUT/src" "$OUT/corpus" "$OUT/run"
cp programs/master_server/include/*.h programs/master_server/include/*.hpp programs/master_server/Control/MultiColor/*.cpp \
  programs/master_server/Control/MultiColor/*.hpp tests/master_server/cfs_model_diff.cpp "$OUT/src/"
mutate() {
  local file=$1 from=$2 to=$3
  grep -qF -- "$from" "$OUT/src/$file" || { echo "mutant $mutant not applied" >&2; exit 3; }
  sed -i "s/$(printf '%s' "$from" | sed 's/[][\/.*^$]/\\&/g')/$(printf '%s' "$to" | sed 's/[\/&]/\\&/g')/" "$OUT/src/$file"
}
case $mutant in
  '') ;;
  selected) mutate rackMaterial.cpp 'if (selected == value)' 'if (selected != value)' ;;
  scrap) mutate slot.cpp 'material.scrap = scrap ? 1 : 0;' 'material.scrap = scrap ? 0 : 1;' ;;
  sn) mutate box.cpp 'set_string(obj, "sn", sn);' 'set_string(obj, "sn", type);' ;;
  useup) mutate boxList.cpp 'EmptyPrintDetectSetUseUp(filamentUseup == 1);' 'EmptyPrintDetectSetUseUp(filamentUseup == 0);' ;;
  split) mutate boxList.cpp 'split(names, ";", false)' 'split(names, ",", false)' ;;
  *) echo "unknown mutant $mutant" >&2; exit 2 ;;
esac
python3 -I tests/master_server/cfs_model_corpus.py "$OUT/corpus" "${logs[@]}"
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
g++-8 -std=gnu++14 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall \
  -Wextra -Werror -I /headers -I . -o /w/cfs_model_diff.so cfs_model_diff.cpp filament.cpp \
  rfidMaterial.cpp binMaterial.cpp rackMaterial.cpp slot.cpp box.cpp boxList.cpp'
for corpus in "$OUT"/corpus/*.json; do
  name=$(basename "$corpus" .json)
  for side in stock ours; do
    run=$OUT/run/${name}_$side
    mkdir -p "$run"
    qemu-arm-static -L "$ROOTFS" -E HOME=/home/k2 -E LD_PRELOAD="$OUT/cfs_model_diff.so" -E K2_CFS_SIDE="$side" \
      -E K2_CFS_CORPUS="$corpus" -E K2_CFS_TRACE="$run/trace.txt" -E K2_CFS_DIR="$run" -E K2_CFS_DB="$DB" \
      "$ROOTFS/usr/bin/master-server" > "$run/stdout.txt" \
      2> "$run/stderr.txt" || { echo "$name $side exited $?" >&2; exit 4; }
  done
done
[ -n "$mutant" ] || exec python3 -I tests/master_server/cfs_model_check.py "$OUT"
rc=0
python3 -I tests/master_server/cfs_model_check.py "$OUT" > "$OUT/check.txt" || rc=$?
cat "$OUT/check.txt"
if [ $rc -eq 1 ] && grep -qE '^TOTAL [0-9]+ MISMATCH [1-9]' "$OUT/check.txt"; then
  echo "mutant $mutant caught"
else
  echo "mutant $mutant NOT caught (check rc $rc)"
  exit 1
fi
