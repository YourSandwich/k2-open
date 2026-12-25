#!/bin/bash
# The healthy box (tests/emulator/models.md) checked over three live runs made one at a time on one revision with the five
# motor boards (K2_BOOT_LIVE=1 K2_BOOT_RS485=1 K2_BOOT_IDLE=180, tests/emulator/gcode/empty.gcode, host load checked
# first): <base> with K2_BOOT_CFS=1, <healthy> and <again> with K2_BOOT_CFS=healthy. It passes when the healthy runs
# report none of key853 and key858-key862; when <base> and <healthy>, with the differences named in NAMED masked in
# copies of both, pass diff.py; and when <healthy> and <again> pass diff.py as they are. It prints each run's CFS reply
# latency per command and the CFS machine's time-source load.
#   tests/emulator/cfs_peripherals_gate.sh <base> <healthy> <again>
set -euo pipefail
cd "$(dirname "$0")/../.."
BASE=$1 HEALTHY=$2 AGAIN=$3
OUT=$(mktemp -d)
trap 'rm -rf -- "$OUT"' EXIT
fail=0

echo "== self-check errors in the healthy runs"
for run in "$HEALTHY" "$AGAIN"; do
  if grep -E '"code":"key8(5[389]|6[0-2])"' "$run/klippy.log"; then fail=1; else echo "none in $run"; fi
done

python3 - "$BASE" "$HEALTHY" "$OUT" <<'EOF'
import ast, json, re, shutil, sys
from pathlib import Path

# NAMED: what a healthy box changes, and nothing else may differ: the self-check's errors, the answers to
# GET_BOX_STATE, GET_VERSION_SN and GET_HARDWARE_STATUS in log and bus record, the logged serial, and the box's sn,
# temperature and dry_and_humidity in the status.
ERRORS = re.compile(r'.*"code":"key8(?:5[389]|6[0-2])".*\n')
REPLIES = (0x0A, 0x14, 0x15)
SERIAL = re.compile(r'(version: \S+, sn: ).*')
HEX = re.compile(r'((?:params|msg): )(0x[0-9a-f]+(?: 0x[0-9a-f]+)*)')
GOT = re.compile(r"('#msg': )(b(?:'(?:[^'\\]|\\.)*'|\"(?:[^\"\\]|\\.)*\"))")


def masked(frame):
    """A box reply (F7, address 01, its len, 00, the command) keeps its header and length, its payload zeroed."""
    reply = len(frame) > 4 and frame[0] == 0xF7 and frame[1] == 0x01 and frame[3] == 0x00 and frame[4] in REPLIES
    return frame[:5] + bytes(len(frame) - 5) if reply else frame


def frames(data):
    """As tests/emulator/diff.py splits a bus record: F7 frames by their length byte, stray bytes alone."""
    out, i = [], 0
    while i < len(data):
        size = data[i + 2] + 3 if data[i] == 0xF7 and i + 2 < len(data) else 1
        out.append(data[i:i + size])
        i += size
    return out


def log(text):
    text = SERIAL.sub(r'\1<serial>', ERRORS.sub('', text))
    text = HEX.sub(lambda m: m[1] + ' '.join('0x%x' % b for b in masked(bytes(int(x, 16) for x in m[2].split()))), text)
    return GOT.sub(lambda m: m[1] + repr(masked(ast.literal_eval(m[2]))), text)


def snapshot(text):
    status = json.loads(text)
    for key in ('sn', 'temperature', 'dry_and_humidity'):
        if key in status.get('box', {}).get('T1', {}):
            status['box']['T1'][key] = '<named>'
    return json.dumps(status)


for run, name in zip(sys.argv[1:3], ('base', 'healthy')):
    dst = Path(sys.argv[3], name)
    dst.mkdir()
    for path in Path(run).iterdir():
        if not path.is_file() or path.is_symlink():
            continue
        if path.name == 'klippy.log':
            (dst / path.name).write_text(log(path.read_text()))
        elif path.name == 'rs485.rx':
            (dst / path.name).write_bytes(b''.join(masked(f) for f in frames(path.read_bytes())))
        elif path.name.startswith('status-'):
            (dst / path.name).write_text(snapshot(path.read_text()))
        else:
            shutil.copyfile(path, dst / path.name)
EOF

echo "== base against healthy, the named differences masked"
python3 tests/emulator/diff.py "$OUT/base" "$OUT/healthy" || fail=1
echo "== healthy against healthy"
python3 tests/emulator/diff.py "$HEALTHY" "$AGAIN" || fail=1

echo "== CFS reply latency per command (rs485.log, request to the box's first byte) and time-source load"
python3 - "$BASE" "$HEALTHY" "$AGAIN" <<'EOF'
import collections, re, statistics, sys
from pathlib import Path
for run in sys.argv[1:]:
    waits, pending = collections.defaultdict(list), None
    for line in Path(run, 'rs485.log').read_text().splitlines()[1:]:
        t, who, data = line.split()
        data = bytes.fromhex(data)
        if who == 'klippy':
            box = len(data) > 4 and data[0] == 0xF7 and data[1] in (0x01, 0xFE)
            pending = (float(t), data[4]) if box else None
        elif who == 'cfs1' and pending:
            waits[pending[1]].append((float(t) - pending[0]) * 1000)
            pending = None
    load = re.findall(r'Cumulative load: (\S+)', Path(run, 'cfs1.renode.console').read_text())
    print(f'{run}: CFS cumulative load {load[-1] if load else "?"}')
    for command, ms in sorted(waits.items()):
        print(f'  0x{command:02x}: {len(ms)} replies, {min(ms):.1f} / {statistics.median(ms):.1f} / {max(ms):.1f} ms')
EOF
[ "$fail" = 0 ] && echo "== cfs peripherals gate passes" || echo "== cfs peripherals gate FAILS"
exit $fail
