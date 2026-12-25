#!/bin/bash
# Replay of ShareState.c: builds sharestate_diff.so (the shim includes ShareState.c) with stock's compiler line, runs
# stock master-server under qemu-arm-static with the shim preloaded (main never runs), exit 0 only when every call
# matches. --mutant ENTRY breaks our function of that stock entry (the table below); the run must then fail.
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -ge 1 ] || { echo "usage: $0 OUT_DIR [--mutant ENTRY]" >&2; exit 2; }
OUT=$(realpath -m "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/protobuf-c/protobuf-c.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
mkdir -p "$OUT/src"
cp programs/master_server/Base/ShareState/ShareState.c programs/master_server/include/*.h tests/master_server/sharestate_diff.c "$OUT/src/"

# entry|function|text inside that function|its replacement
MUTANTS='0x3e578|ShareStateInit|ring_clear(&prepareStepList);|;
0x3e704|ShareStateShmCreate|!= 1|!= 0
0x3e798|ShareStateShmRelease|return 0;|return 1;
0x3e7b8|ShareStateShmWrite|FaultCodeFilterManagerUpdateStatus(&picture);|;
0x3e854|ShareStateGetPicture|return picture;|picture.updataPara.bedTemp++; return picture;
0x3e8f8|ShareStateInit|pthread_rwlock_init(&prepareStepListLock, NULL);|;
0x3e980|ShareStatePublish|frame.cmd = 5002;|frame.cmd = 5003;
0x3ead4|ShareStateSetUpdataPara|updataPara = para;|updataPara = para; updataPara.bedTemp++;
0x3eb34|ShareStateGetUpdataPara|para = updataPara;|para = updataPara; para.bedTemp++;
0x3ebd0|ShareStateGetNozzleDiameterReady|return nozzleDiameterReady;|return nozzleDiameterReady + 1;
0x3ebf8|ShareStateSetNozzleDiameterReady|= value;|= value + 1;
0x3ec2c|ShareStateGetDeviceState|state = deviceState;|state = deviceState; state.ethernetPlugged++;
0x3ecc4|ShareStateSetKlipperReady|= ready;|= ready + 1;
0x3ed08|ShareStateSetConfigReady|= ready;|= ready + 1;
0x3ed4c|ShareStateSetUdiskMounted|= value;|= value + 1;
0x3ed9c|ShareStateSetEthernetPlugged|= value;|= value + 1;
0x3ede0|ShareStateSetCameraIsExist|= value;|= value + 1;
0x3ee38|ShareStateSetLaserIsExist|= value;|= value + 1;
0x3ee7c|ShareStateSetScannerPlugged|= value;|= value + 1;
0x3eec0|ShareStateSetDeviceStatus|== 2|== 3
0x3ef38|ShareStateForceDeviceStatus|= status;|= status + 1;
0x3ef7c|ShareStateSetDevMode|= value;|= value + 1;
0x3efc0|ShareStateSetPrintState|= value;|= value + 1;
0x3f004|ShareStateSetNozzleTemp|= value;|= value + 1;
0x3f05c|ShareStateSetNozzleTarget|= value;|= value + 1;
0x3f0ac|ShareStateSetNozzlePower|= value;|= value + 1;
0x3f104|ShareStateSetExtruderTemperatureWait|= value;|= value + 1;
0x3f148|ShareStateSetBedTemp|= value;|= value + 1;
0x3f1a0|ShareStateSetBedTarget|= value;|= value + 1;
0x3f1f0|ShareStateSetBedPower|= value;|= value + 1;
0x3f248|ShareStateSetBedTemperatureWait|= value;|= value + 1;
0x3f28c|ShareStateSetChamberHeaterTemp|= value;|= value + 1;
0x3f2e4|ShareStateSetChamberTarget|= value;|= value + 1;
0x3f33c|ShareStateSetChamberPower|= value;|= value + 1;
0x3f394|ShareStateSetChamberTemp|= value;|= value + 1;
0x3f3ec|ShareStateSetFanState|= state;|= state + 1;
0x3f43c|ShareStateSetFanSpeed|= value;|= value + 1;
0x3f48c|ShareStateSetFanPercentage|= value;|= value + 1;
0x3f4dc|ShareStateSetMotorReady|= value;|= value + 1;
0x3f520|ShareStateSetUnused07c|= value;|= value + 1;
0x3f564|ShareStateSetWifiState|= value;|= value + 1;
0x3f5a8|ShareStateSetPauseStatus|= value;|= value + 1;
0x3f5ec|ShareStateSetMaterialDetector|= value;|= value + 1;
0x3f63c|ShareStateSetMaterialDetect|= detect;|= detect + 1;
0x3f688|ShareStateSetBestFlowPercentage|= percent;|= percent + 1;
0x3f6d8|ShareStateSetPrintSpeed|= speed;|= speed + 1;
0x3f71c|ShareStateSetPrintFlow|= value;|= value + 1;
0x3f760|ShareStateSetRealTimeSpeed|= value;|= value + 1;
0x3f7a4|ShareStateSetRealTimeFlow|= value;|= value + 1;
0x3f7e8|ShareStateSetPrintTime|= seconds;|= seconds + 1;
0x3f82c|ShareStateSetRemainTime|= seconds;|= seconds + 1;
0x3f870|ShareStateSetFilamentUsed|= value;|= value + 1;
0x3f8b4|ShareStateSetPrintProgress|= progress;|= progress + 1;
0x3f8f8|ShareStateSetCurrentLayer|= layer;|= layer + 1;
0x3f93c|ShareStateSetLayerCount|= value;|= value + 1;
0x3f980|ShareStateSetUnused144|= value;|= value + 1;
0x3f9c4|ShareStateSetFault|fault.code != 0|fault.code == 0
0x3fa3c|ShareStateSetFaultPopup|= popup;|= popup; deviceState.faultPopup.code++;
0x3fa9c|ShareStateGetFault|fault = deviceState.fault;|fault = deviceState.fault; fault.code++;
0x3fb18|ShareStateGetFaultPopup|popup = deviceState.faultPopup;|popup = deviceState.faultPopup; popup.code++;
0x3fb98|ShareStateSetRepoPlrStatus|= value;|= value + 1;
0x3fbe4|ShareStateSetLivePosition|= axes;|= axes; deviceState.livePosition.x++;
0x3fc38|ShareStateSetPosition|= axes;|= axes; deviceState.position.x++;
0x3fc8c|ShareStateSetHomed|= axes;|= axes; deviceState.homed.x++;
0x3fce0|ShareStateSetAutoLevelProgress|= value;|= value + 1;
0x3fd24|ShareStateSetAutoPidProgress|= value;|= value + 1;
0x3fd68|ShareStateSetKlipperStatus|= status;|= status + 1;
0x3fdb4|ShareStateSetKlipperPrint|= print;|= print + 1;
0x3fe00|ShareStateSetGcodePath|, path);|, path + (*path != 0));
0x3fe5c|ShareStateSetUdiskPath|, text);|, text + (*text != 0));
0x3feb8|ShareStateSetQmodeFlag|= value;|= value + 1;
0x3ff04|ShareStateSetPrepareStage|= stage;|= stage + 1;
0x3ff58|ShareStateSetLoadMaterial|= value;|= value + 1;
0x3ffa4|ShareStateSetQuitMaterial|= value;|= value + 1;
0x3fff0|ShareStateSetMqttState|= value;|= value + 1;
0x4003c|ShareStateSetExportLogProgress|= value;|= value + 1;
0x40088|ShareStateSetScanFileProgress|= value;|= value + 1;
0x400e4|ShareStateSetExportLogState|= value;|= value + 1;
0x40130|ShareStateSetBeltCurTension|= value;|= value + 1;
0x40180|ShareStateSetCutState|= value;|= value + 1;
0x401d0|ShareStateSetCutPosX|= value;|= value + 1;
0x40220|ShareStateSetPresState|= value;|= value + 1;
0x40270|ShareStateSetPresData|, text);|, text + (*text != 0));
0x402cc|ShareStateSetZEndstopPin|= value;|= value + 1;
0x40320|ShareStateSetBedSteadyRemainTime|= value;|= value + 1;
0x4036c|ShareStateSetPeripheralReady|= value;|= value + 1;'

if [ "${2:-}" = --mutant ]; then
  row=$(printf '%s\n' "$MUTANTS" | grep -F "${3:-none}|" || true)
  [ -n "$row" ] || { echo "unknown mutant entry: ${3:-none}" >&2; exit 2; }
  IFS='|' read -r _ fn from to <<<"$row"
  awk -v fn="$fn(" -v from="$from" -v to="$to" '
    !inside && index($0, " " fn) && $0 !~ /;$/ { inside = 1 }
    inside && !done && (i = index($0, from)) { $0 = substr($0, 1, i - 1) to substr($0, i + length(from)); done = 1 }
    inside && /^}/ { inside = 0 }
    { print }' "$OUT/src/ShareState.c" > "$OUT/src/ShareState.mutant.c"
  mv "$OUT/src/ShareState.mutant.c" "$OUT/src/ShareState.c"
  if cmp -s programs/master_server/Base/ShareState/ShareState.c "$OUT/src/ShareState.c"; then echo "mutant $3 not applied" >&2; exit 3; fi
fi
podman run --rm --arch arm --network none --memory 2g --cgroups=split -v "$OUT":/w -v "$HEADERS":/headers:ro \
  -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I . -I /headers -o /w/sharestate_diff.so sharestate_diff.c -lpthread \
  -Wl,--defsym=audio_num__descriptor=0x1b6238 -Wl,--defsym=mainAudioHandle=0x46474c'
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/sharestate_diff.so" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -q '^TOTAL [0-9]* MISMATCH 0$' "$OUT/result.txt"
