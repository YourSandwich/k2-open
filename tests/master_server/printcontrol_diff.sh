#!/bin/bash
# Replay of the klippy client: the klippy-to-master-server byte stream of the recorded runs (each run's
# userland/uds.jsonl, extracted here and refused unless it matches the pinned sum) re-chunked several ways, plus the
# synthetic scenarios of printcontrol_diff.c, through stock's code and ours; exit 0 only when every case matches, 3 on
# another input. --mutant N (1-18) breaks one function; the run must fail. --any-input skips the pin. Paths resolve
# against the caller. Usage: tests/master_server/printcontrol_diff.sh OUT_DIR <run>/userland/uds.jsonl... [--mutant
# N] [--any-input]
set -euo pipefail
usage="usage: $0 OUT_DIR <run>/userland/uds.jsonl... [--mutant N] [--any-input]"
[ $# -ge 2 ] || { echo "$usage" >&2; exit 2; }
OUT=$(realpath -m "$1")
shift
mutant=
anyInput=0
recorded=()
while [ $# -gt 0 ]; do
  case $1 in
    --mutant) mutant=${2:?--mutant needs a number}; shift 2 ;;
    --any-input) anyInput=1; shift ;;
    *) recorded+=("$(realpath "$1")"); shift ;;
  esac
done
cd "$(dirname "$0")/../.."
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
if [ -e "$OUT" ] && [ -n "$(ls -A "$OUT")" ] && [ ! -e "$OUT/.printcontrol_diff" ]; then
  echo "$OUT is not empty and was not made by this script" >&2
  exit 2
fi
mkdir -p "$OUT"
touch "$OUT/.printcontrol_diff"
rm -rf -- "${OUT:?}/src"
mkdir -p "$OUT/src/include" "$OUT/src/Control"
cp programs/master_server/include/*.h "$OUT/src/include/"
cp programs/master_server/Control/PrintControl.c "$OUT/src/Control/"
cp tests/master_server/printcontrol_diff.c "$OUT/src/"
if [ -n "$mutant" ]; then
  python3 -I - "$OUT/src" "$mutant" <<'EOF'
import sys
from pathlib import Path
src, n = Path(sys.argv[1]), sys.argv[2]
L, P = 'include/ring.h', 'Control/PrintControl.c'
mutants = {
    '1': (L, 'ring_clear leaves prev', '    ring->next = ring;\n    ring->prev = ring;\n', '    ring->next = ring;\n'),
    '2': (L, 'ring_put_between leaves link->prev', '    link->prev = before;\n', ''),
    '3': (L, 'ring_put_last adds at the front', 'ring_put_between(link, ring->prev, ring);', 'ring_put_between(link, ring, ring->next);'),
    '4': (L, 'ring_close_gap points after back at itself', '    after->prev = before;\n    before->next = after;',
          '    after->prev = after;\n    before->next = after;'),
    '5': (L, 'ring_take_clear unlinks one way', '    ring_close_gap(link->prev, link->next);\n    ring_clear(link);',
          '    link->prev->next = link->next;\n    ring_clear(link);'),
    '6': (L, 'ring_is_empty compares next with prev', 'return ring->next == ring;', 'return ring->next == ring->prev;'),
    '7': (P, 'reset sets 1', '    klipperRecvWatchdog = 0;\n}', '    klipperRecvWatchdog = 1;\n}'),
    '8': (P, 'expired after 101', 'if (klipperRecvWatchdog >= 100) {', 'if (klipperRecvWatchdog >= 101) {'),
    '9': (P, 'count by two', '        count++;', '        count += 2;'),
    '10': (P, 'queue starts with two resends', 'req->resends = 1;', 'req->resends = 2;'),
    '11': (P, 'delete removes the first other id', 'if (req->id == request.id) {', 'if (req->id != request.id) {'),
    '12': (P, 'flush logs line 2137', 'PrintControl.c:2136', 'PrintControl.c:2137'),
    '13': (P, 'KlipperCMD sends every waiting record', '                first = false;\n', ''),
    '14': (P, 'G28 retry keeps the resend count', '                            req->resends--;\n', ''),
    '15': (P, 'KlipperRecv keeps the watchdog', '        PrintControlRecvData(buf, n);\n        PrintControlResetRecvWatchdog();',
           '        PrintControlRecvData(buf, n);'),
    '16': (P, 'init clears the power-loss check', 'GcodeCmdResAnlSetPowerLossCheck(true);', 'GcodeCmdResAnlSetPowerLossCheck(false);'),
    '17': (P, 'G28 retry without a resend reads the copied record', 'ClassifyFault(message, 1, req->resends)',
           'ClassifyFault(message, 1, found.resends)'),
    '18': (P, 'an error reply reads the copied record', 'ClassifyFault(message, 0, req->resends)',
           'ClassifyFault(message, 0, found.resends)'),
}
if n not in mutants:
    sys.exit(f'no mutant {n}')
path, name, old, new = mutants[n]
text = (src / path).read_text()
if text.count(old) != 1:
    sys.exit(f'mutant {n} not applied')
(src / path).write_text(text.replace(old, new))
print(f'mutant {n}: {name}')
EOF
fi
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I include -I /headers -o /w/printcontrol_diff.so printcontrol_diff.c -ldl'
python3 -I - "$OUT" "$anyInput" "${recorded[@]}" <<'EOF'
import hashlib, json, sys
from pathlib import Path
PINNED = 'c6c3598bbd66cf27e1eab15e0f73868a2025cc18a638343ac7f3fdc1d508b41b'
CODES = {'shakehands': 2002, 'info': 2003, 'objects/list': 2004, 'objects/query': 2006, 'list_endpoints': 2007,
         'gcode/subscribe_output': 2008, 'objects/subscribe': 2009, 'register_remote_method': 2010,
         'pause_resume/check_continue_print_state': 1007, 'gcode/script': 5002, 'gcode/fast_script': 5003,
         'motor_param_modifi_data': 6085}
out, any_input, recorded = Path(sys.argv[1]), sys.argv[2] == '1', sys.argv[3:]
stream, requests = bytearray(), []
for path in recorded:
    for line in open(path):
        rec = json.loads(line)
        msg = rec.get('msg')
        if not isinstance(msg, str):
            continue
        if rec.get('dir') == '<':
            stream += msg.encode() + b'\x03'
        elif rec.get('dir') == '>':
            try:
                req = json.loads(msg)
            except ValueError:
                continue
            if isinstance(req, dict) and isinstance(req.get('id'), int):
                requests.append(f"{req['id']} {CODES.get(req.get('method'), 2099)}")
if not stream or not requests:
    sys.exit('no recorded stream in ' + ' '.join(recorded))
found = hashlib.sha256(bytes(stream) + '\n'.join(requests).encode()).hexdigest()
if found != PINNED and not any_input:
    print(f'input refused: stream and requests sum {found}, pinned {PINNED}', file=sys.stderr)
    sys.exit(3)
(out / 'stream.bin').write_bytes(bytes(stream))
(out / 'requests.txt').write_text('\n'.join(requests) + '\n')
print(f'{len(stream)} stream bytes, {len(requests)} requests')
EOF
systemd-run --user --scope --quiet --unit="${K2_REPLAY_UNIT:-printcontrol-diff-$$}" --expand-environment=no -p MemoryMax=2G \
  -p MemorySwapMax=0 -- timeout 600 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/printcontrol_diff.so" \
  -E K2_K1_STREAM="$OUT/stream.bin" -E K2_K1_REQUESTS="$OUT/requests.txt" "$ROOTFS/usr/bin/master-server" \
  > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qx "TOTAL [0-9]* MISMATCH 0" "$OUT/result.txt"
