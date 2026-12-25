#!/bin/bash
# Replay of DataTracking: builds datatracking_diff.so (the driver includes our DataTracking.c) with stock's compiler
# line, runs stock master-server 1.1.8.0 under qemu-arm-static with it preloaded (main never runs); exit 0 only when
# every step matches. --mutant ENTRY breaks our function of that stock 1.1.8.0 entry (the cases below); the run must
# then fail with MISMATCH lines. Usage: tests/master_server/datatracking_diff.sh OUT_DIR [--mutant ENTRY]
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/json-c/json.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src"
cp programs/master_server/Control/DataTracking.c tests/master_server/datatracking_diff.c "$OUT/src/"
if [ "${2:-}" = --mutant ]; then
  case "${3:-}" in
    0xe1528) edit='s|dst\[i\] = tolower((unsigned char)src\[i\]);|dst[i] = src[i];|' ;;
    0xe1620) edit='/^static void ClearMotorMergeCache/,/^}/ s|if (uuidMap != NULL) {|if (uuidMap == NULL) {|' ;;
    0xe16b8) edit='s|upper ? "%02X" : "%02x"|upper ? "%02x" : "%02x"|' ;;
    0xe1880) edit='s|"motor_uuid", json_object_new_string(uuidText)|"motor_uuid", json_object_new_string(stepper)|' ;;
    0xe1d60) edit='s|return "userActionPhoto";|return "samplePhoto";|' ;;
    0xe1dd0) edit='/^static void DataTrackingUpdateLayer/,/^}/ s|printLayer = layer;|printLayer = layer + 1;|' ;;
    0xe1e80) edit='s/(kind == 6 || kind == 4 || kind == 3)/(kind == 6 || kind == 4)/' ;;
    0xe1f48) edit='/^static int DataTrackingCaptureStage/,/^}/ s|return 4;|return 5;|' ;;
    0xe1fd4) edit='s|"trigger_reason", json_object_new_int(2)|"trigger_reason", json_object_new_int(3)|' ;;
    0xe23c4) edit='s|DataTrackingPut(610, "key610"|DataTrackingPut(611, "key610"|' ;;
    0xe24e4) edit="s/\* 4 + colorId\[2\] - 'A'/* 3 + colorId[2] - 'A'/" ;;
    0xe261c) edit='s|found = true;|found = false;|' ;;
    0xe27bc) edit='/^static json_object \*DataTrackingBoxMaterials/,/^}/ s|rfid = 1;|rfid = 2;|' ;;
    0xe2c48) edit='s|"materialType", DataTrackingFieldOrEmpty(rack, "materialType")|"materialType", DataTrackingFieldOrEmpty(rack, "color")|' ;;
    0xe2d60) edit='s|"tnn_map"|"tnn_mapx"|' ;;
    0xe2e98) edit='s|\*printType = enable;|*printType = enable + 1;|' ;;
    0xe3044) edit='s|json_object_new_string("web")|json_object_new_string("webx")|' ;;
    0xe313c) edit='/^static json_object \*DataTrackingKey608Data/,/^}/ s|"%s_%d"|"%s-%d"|' ;;
    0xe31d4) edit='s|"dn", json_object_new_string(config.dn)|"dn", json_object_new_string("")|' ;;
    0xe387c) edit='s|"hum", |"humx", |' ;;
    0xe38f4) edit='s|value / 100.0f|value / 10.0f|' ;;
    0xe3930) edit='s|fanPercentage\[4\]|fanPercentage[3]|' ;;
    0xe4080) edit='s|json_object_new_int(MaterialDetectGetBoxEnable())|json_object_new_int(!MaterialDetectGetBoxEnable())|' ;;
    0xe4140) edit='s|json_object_new_string(fault.msg)|json_object_new_string(fault.msg + 1)|' ;;
    0xe4244) edit='s|editable = 0;|editable = 2;|' ;;
    0xe46d0) edit='s|if (enable == 1 && state != NULL|if (enable == 0 \&\& state != NULL|' ;;
    0xe48c0) edit='s|job = key701Job;|job = NULL;|' ;;
    0xe4930) edit='s|F_OK) != 0|F_OK) == 0|' ;;
    0xe49d8) edit='s|key701Job = json_object_get(job);|key701Job = json_object_new_object();|' ;;
    0xe4a74) edit='s|DataTrackingPutFile(record, "print_list");|DataTrackingPutFile(record, "pipe");|' ;;
    0xe4b1c) edit='s|if (fault.code != 0)|if (fault.code != 1)|' ;;
    0xe4c2c) edit='/^void DataTrackingPrintStart/,/^}/ s|lastCaptureTime = 0;|lastCaptureTime = 1;|' ;;
    0xe4cbc) edit='s|> 60000|> 6000|' ;;
    0xe4e50) edit='s|"key705"|"key706"|' ;;
    0xe4ed0) edit='s|"key709"|"key708"|' ;;
    0xe4f68) edit='s|BuildUuidHexFromIntArray(unpacked, uuid, sizeof(uuid), false);|BuildUuidHexFromIntArray(unpacked, uuid, sizeof(uuid), true);|' ;;
    0xe5094) edit='s|num = 4;|num = 6;|' ;;
    0xe52e4) edit='/^void DataTrackingClearMotorCache/,/^}/ s|    ClearMotorMergeCache();|    (void)0;|' ;;
    0xe5310) edit='s|0x7f9|0x7f8|' ;;
    0xe5360) edit='s|0x7fa|0x7fb|' ;;
    0xe53b0) edit='s|BuildUuidHexFromIntArray(bytes, uuid, sizeof(uuid), true);|BuildUuidHexFromIntArray(bytes, uuid, sizeof(uuid), false);|' ;;
    0xe56a4) edit='s|DataTrackingPutFile(record, "statistic");|DataTrackingPutFile(record, "pipe");|' ;;
    0xe57bc) edit='s|"key707"|"key706"|' ;;
    0xe584c) edit='s|now - last < 300|now - last < 200|' ;;
    0xe59d4) edit='s|json_object_array_get_idx(jobs, 0)|json_object_array_get_idx(jobs, 1)|' ;;
    0xe5a60) edit='/^void DataTrackingFromFile/,/^}/ s|        DataTrackingPrintEnd();|        (void)0;|' ;;
    0xe5ac4) edit='s|json_object_new_int(status != 0)|json_object_new_int(status)|' ;;
    0xe5bac) edit='s|DataTrackingPut(714,|DataTrackingPut(715,|' ;;
    *) echo "unknown mutant entry: ${3:-none}" >&2; exit 2 ;;
  esac
  sed -i "$edit" "$OUT/src/DataTracking.c"
  if cmp -s programs/master_server/Control/DataTracking.c "$OUT/src/DataTracking.c"; then
    echo "mutant $3 not applied" >&2
    exit 3
  fi
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$PWD/programs/master_server/include":/inc:ro \
  -v "$HEADERS":/headers:ro -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -I /inc -I /headers -o /w/datatracking_diff.so datatracking_diff.c'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 300 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/datatracking_diff.so" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -2 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qE '^TOTAL [0-9]+ MISMATCH 0$' "$OUT/result.txt"
