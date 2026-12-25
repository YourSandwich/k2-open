#!/bin/bash
# Replay of printer_config_loader.cpp: builds printerconfig_diff.so with stock's C++ line (ours and Creality's mINI
# fork, -Bsymbolic so ours never runs stock's template copies), checks stock imports nothing the .so defines but
# logcImpl, then runs stock master-server under qemu-arm-static with the shim preloaded (main never runs) over every
# Klipper config of the rootfs and the shim's edge cases; exit 0 only when every file's outcome matches and the
# coverage holds. --mutant ENTRY breaks our function of that stock entry (the cases below); the run must then fail.
# Usage: tests/master_server/printerconfig_diff.sh OUT_DIR [--mutant ENTRY]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/mini/ini.h" ] || { echo "no mini/ini.h in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src/mini" "$OUT/cases"
cp programs/master_server/Control/CppModule/printer_config_loader.cpp programs/master_server/include/{printer_config_loader,logc}.h \
  tests/master_server/printerconfig_diff.cpp "$OUT/src/"
cp "$HEADERS/mini/ini.h" "$OUT/src/mini/"
if [ "${2:-}" = --mutant ]; then
  file=printer_config_loader.cpp
  case "${3:-}" in
    0x13fe14) edit='s|section.get("nozzle_diameter")|section.get("filament_diameter")|' ;;
    0x141130) edit='s|"  control: %s\\n"|"  control:%s\\n"|' ;;
    0x14379c) edit='s|    T value = 0;|    T value = 1;|' ;;
    0x1419f4) file=mini/ini.h edit="s|if (firstCharacter == '#')|if (firstCharacter == ';')|" ;;
    0x142748) file=mini/ini.h edit='s|+= "\\n" + line;|+= line;|' ;;
    0x142d88) file=mini/ini.h edit='s|return reader >> data;|reader >> data; return true;|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  cp "$OUT/src/$file" "$OUT/original"
  sed -i "$edit" "$OUT/src/$file"
  if cmp -s "$OUT/original" "$OUT/src/$file"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
find "$ROOTFS/usr/share/klipper/config" -name '*.cfg' | LC_ALL=C sort > "$OUT/cases.txt"
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -w /w/src localhost/k2-chelper-buster sh -ec '
g++-8 -shared -fPIC -std=gnu++14 -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall \
  -Wextra -Werror -I . -Wl,-Bsymbolic -o /w/printerconfig_diff.so printerconfig_diff.cpp printer_config_loader.cpp'
dynsyms() { readelf --dyn-syms -W "$1" | awk -v want="$2" '($7 == "UND") == (want == "imports") && $8 != "" {
  sub(/@.*/, "", $8); print $8 }' | sort -u; }
shared=$(comm -12 <(dynsyms "$ROOTFS/usr/bin/master-server" imports) <(dynsyms "$OUT/printerconfig_diff.so" defines))
[ "$shared" = logcImpl ] || { echo "stock imports symbols the shim defines: $shared" >&2; exit 3; }
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 900 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/printerconfig_diff.so" -E PCL_OUT="$OUT" \
  -E PCL_CASES="$OUT/cases.txt" ${PCL_SHOW:+-E PCL_SHOW=1} "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
