#!/bin/bash
# Replay of UpgradeManager.c: builds upgrademanager_diff.so (UpgradeManager.c with stock's -O0 line), runs stock
# master-server under qemu-arm-static with the shim preloaded (main never runs) inside bwrap, the host read-only and
# only OUT/scratch writable (HOME, XDG and /tmp there); exit 0 only when every scenario's traces match. --mutant ENTRY
# breaks our function of that stock entry (the case below); the run must then fail with MISMATCH lines. --mutant
# harness-* breaks a harness step (write, cut, line, calloc, long); the run must then end on 2 with an ERROR line.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/json-c/json.h" ] && [ -f "$HEADERS/protobuf-c/protobuf-c.h" ] ||
  { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src" "$OUT/scratch/home" "$OUT/scratch/tmp"
cp programs/master_server/Upgrade/UpgradeManager.c programs/master_server/include/*.h tests/master_server/upgrademanager_diff.c \
  "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  file=UpgradeManager.c
  case "${3:-}" in
    0x117510) edit='s|c:53", "dialogue = %s\\n"|c:53", "dialogue = %s"|' ;;
    0x11759c) edit='s|c:71", "dialogue = %s\\n"|c:71", "dialogue = %s"|' ;;
    0x117628) edit='s|MSG_ORIGIN_UPGRADE, 0x645)|MSG_ORIGIN_UPGRADE, 0x646)|' ;;
    0x1176dc) edit='s|upgradeAskMcuVersion = false;|upgradeAskMcuVersion = true;|' ;;
    0x117820) edit='s|strstr(entry->d_name, ".img")|strstr(entry->d_name, ".imgx")|' ;;
    0x11787c) edit='s|strstr(entry->d_name, ".bin")|strstr(entry->d_name, ".binx")|' ;;
    0x1178d8) edit='s|base = "1.3.3.20";|base = "1.3.3.21";|' ;;
    0x117bd8) edit='/^static bool UpgradeFindSystemImage/,/^}/ s|strcat(next, tag + 9);|strcat(next, tag + 8);|' ;;
    0x118134) edit='/^static bool UpgradeFindBoardImage/,/^}/ s|strcat(next, tag + 9);|strcat(next, tag + 8);|' ;;
    0x118690) edit='s|strcat(boxId, "T1");|strcat(boxId, "T2");|' ;;
    0x118a7c) edit='s|\&text\[strlen(text) - 3\]|\&text[strlen(text) - 2]|' ;;
    0x118cc0) edit='s|text\[4\], text\[5\], text\[6\]|text[4], text[6], text[5]|' ;;
    0x118e08) edit='s|base = "1.0.8";|base = "1.0.9";|' ;;
    0x118efc) edit='s|UpgradeBoxVersionAllowed(dev, version) == 1|UpgradeBoxVersionAllowed(dev, name) == 1|' ;;
    0x1193b0) edit='s|SaveFileGetSystemConfig().hwVersion);|SaveFileGetSystemConfig().hw1Version);|' ;;
    0x119870) edit='s|MSG_ORIGIN_UPGRADE, 0x196d,|MSG_ORIGIN_UPGRADE, 0x196c,|' ;;
    0x11a030) edit='s|ShareStateGetDeviceState().devMode != 0|ShareStateGetDeviceState().klipperReady != 0|' ;;
    0x11a0d0) edit='s|ShareStateSetDeviceStatus(5);|ShareStateSetDeviceStatus(6);|' ;;
    0x11a22c) edit='/^static void UpgradeManagerMcuVersions/,/^}/ s|info->has_imagepath = 1;|info->has_imagepath = 0;|' ;;
    0x11a7a4) edit='s|method = "sd";|method = "ota";|' ;;
    0x11ad84) edit='s|"rm -rf %s/\*"|"rm -rf %s/"|' ;;
    0x11b258) edit='s|info->state != UPGRADE_STATE_DONE && info->state != UPGRADE_STATE_FAILED|info->state != UPGRADE_STATE_DONE|' ;;
    0x11b80c) edit='s|    case 0x1391:|    case 0x1392:|' ;;
    0x11baec) edit='/^static void UpgradeManagerClearQueue/,/^}/ s|IPC_NOWAIT|0|' ;;
    0x11bb60) edit='s|return atoi(text);|return 0;|' ;;
    0x11bc68) edit='s|ai.pauseprint = 1;|ai.pauseprint = 0;|' ;;
    0x11c7cc) edit='/^static void \*UpgradeManagerThread/,/^}/ s|usleep(10000);|usleep(10001);|' ;;
    0x11c904) edit='s|upgradeHandle.send = UpgradeManagerPost;|upgradeHandle.send = UpgradeManagerSendToServer;|' ;;
    0x11c9a0) edit='/^int UpgradeManagerPost/,/^}/ s|IPC_NOWAIT|0|' ;;
    0x11ca54) edit='/^int UpgradeManagerSendToServer/,/^}/ s|IPC_NOWAIT|0|' ;;
    harness-write) file=upgrademanager_diff.c; edit='s|write(traceFd, line, (size_t)n) != n|write(-1, line, (size_t)n) != n|' ;;
    harness-cut) file=upgrademanager_diff.c; edit='s|static char traces\[2\]\[1 << 20\];|static char traces[2][64];|' ;;
    harness-line) file=upgrademanager_diff.c; edit='s|    char line\[16384\];|    char line[24];|' ;;
    harness-calloc) file=upgrademanager_diff.c; edit='s|    if (entries == NULL)|    if (entries != NULL)|' ;;
    harness-long) file=upgrademanager_diff.c; edit='s|put(&garbage, junk, sizeof(junk));|put(\&garbage, junk, sizeof(garbage.data) + 1);|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/$file"
  if cmp -s "$(find programs/master_server tests/master_server -name "$file" | head -1)" "$OUT/src/$file"; then
    echo "mutant $3 not applied" >&2
    exit 3
  fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
flags="-fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror -I . -I /headers"
gcc-8 -c -O0 $flags -o UpgradeManager.o UpgradeManager.c
gcc-8 -c -O0 $flags -o upgrademanager_diff.o upgrademanager_diff.c
gcc-8 -shared -o /w/upgrademanager_diff.so upgrademanager_diff.o UpgradeManager.o -ldl \
  -Wl,--defsym=upgrade_info_list__descriptor=0x2056fc -Wl,--defsym=upgrade_reboot_sync__descriptor=0x206628 \
  -Wl,--defsym=system_config_proto__descriptor=0x204a8c -Wl,--defsym=ai_control_prefer__descriptor=0x204888 \
  -Wl,--defsym=mainUpgradeHandle=0x464728 -Wl,--defsym=mainControllerHandle=0x46472c \
  -Wl,--defsym=mainAppHandle=0x464730 -Wl,--defsym=mainWebHandle=0x464734 \
  -Wl,--defsym=mainSysTransferHandle=0x464738 -Wl,--defsym=mainWifiHandle=0x46473c \
  -Wl,--defsym=mainBurnHandle=0x464740 -Wl,--defsym=mainDisplayHandle=0x464744 \
  -Wl,--defsym=mainAppointmentHandle=0x464748 -Wl,--defsym=mainAudioHandle=0x46474c'
S=$OUT/scratch
bwrap --ro-bind / / --dev /dev --proc /proc --bind "$S" "$S" --bind "$S/tmp" /tmp --unshare-ipc --unshare-pid \
  --die-with-parent --chdir "$S" -- \
  timeout 180 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/upgrademanager_diff.so" -E HOME="$S/home" \
  -E XDG_CONFIG_HOME="$S/home/.config" -E XDG_CACHE_HOME="$S/home/.cache" -E XDG_DATA_HOME="$S/home/.local/share" \
  -E XDG_RUNTIME_DIR="$S/tmp" -E TMPDIR="$S/tmp" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] || exit "$rc"
grep -qx "TOTAL 28 MISMATCH 0" "$OUT/result.txt"
