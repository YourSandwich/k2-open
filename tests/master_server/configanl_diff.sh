#!/bin/bash
# Replay of ConfigAnl.c: the two configfile replies klippy sent stock master-server in one recorded boot
# (extracted from its userland/uds.jsonl, refused unless their sha256 sums match the pins below) and variants, through
# stock's 0x28e9c and ours (configanl_diff.c); exit 0 only when every case matches, 3 when the input or a mutant is
# wrong. --mutant NAME breaks one kind of read in our copy (see usage); each must fail. Usage:
# tests/master_server/configanl_diff.sh OUT_DIR <run>/userland/uds.jsonl... [--mutant NAME]
set -euo pipefail
cd "$(dirname "$0")/../.."
usage="usage: $0 OUT_DIR <run>/userland/uds.jsonl... "
usage+="[--mutant true|atof|atoi|macro|regex|tilde|walk|share|getter|release]"
[ $# -ge 2 ] || { echo "$usage" >&2; exit 2; }
OUT=$(realpath -m "$1")
shift
mutant=
recorded=()
while [ $# -gt 0 ]; do
  case $1 in
    --mutant) [ $# -ge 2 ] || { echo "$usage" >&2; exit 2; }; mutant=$2; shift 2 ;;
    *) recorded+=("$(realpath "$1")"); shift ;;
  esac
done
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
mkdir -p "$OUT/src" "$OUT/corpus"
cp programs/master_server/Base/KlipperConfig/ConfigAnl.c programs/master_server/include/*.h tests/master_server/configanl_diff.c \
  "$OUT/src/"
mutate() {
  sed -i "$1" "$OUT/src/ConfigAnl.c"
  [ "$(grep -cF "$2" "$OUT/src/ConfigAnl.c")" = "${3:-1}" ] || { echo "mutant not applied" >&2; exit 3; }
}
case $mutant in
  "") ;;
  true) mutate 's/(value), "true") != NULL;/(value), "True") != NULL;/' \
    'forcedLeveling = strstr(json_object_get_string(value), "True")' ;;
  atof) mutate 's/laserOffset.x = atof(/laserOffset.x = atoi(/' 'laserOffset.x = atoi(' ;;
  atoi) mutate 's/HeaterTemp = atoi(\(.*\));$/HeaterTemp = atoi(\1) + 1;/' 'atoi(json_object_get_string(value)) + 1;' ;;
  macro) mutate 's/strstr(token, "G1 ")/strstr(token, "G2 ")/' 'strstr(token, "G2 ")' ;;
  regex) mutate 's/"\[0-9\]{1,4}"/"[0-9]{1,3}"/' '"[0-9]{1,3}"' ;;
  tilde) mutate "s/\*configured == '~'/*configured == '#'/" "*configured == '#'" ;;
  walk) mutate 's/(configfile, "config")/(configfile, "configs")/' '(configfile, "configs")' ;;
  share) mutate 's/ShareStateSetConfigReady(1);/ShareStateSetConfigReady(0);/' 'ShareStateSetConfigReady(0);' ;;
  getter) mutate 's/return &bedMaxTemp;/return \&extruder.maxTemp;/' 'return &extruder.maxTemp;' ;;
  release) mutate \
    '/^int ConfigAnlRelease/,/^}/s/json_object_put(printCalibrationGcode)/json_object_put(boxQuitMaterialGcode)/' \
    'json_object_put(boxQuitMaterialGcode)' 2 ;;
  *) echo "$usage" >&2; exit 2 ;;
esac
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -I /headers -I . -o /w/configanl_diff.so configanl_diff.c ConfigAnl.c'
python3 -I - "$OUT/corpus" "${recorded[@]}" <<'EOF'
import copy, hashlib, json, sys
PINNED = {
    'reply_1': '055faebf4640d25fa4235bdbee53d87bf15f53e6ee91ad93c13c9a4c2e653792',
    'reply_2': '82ce8b429ad4bb6f4db4fc83af2519edbb406225b393cb1894e64a054cbf2841',
}
out, recorded = sys.argv[1], sys.argv[2:]
cases = []
for path in recorded:
    for line in open(path):
        rec = json.loads(line)
        if rec.get('dir') == '<' and '"configfile":{"config"' in rec.get('msg', ''):
            cases.append((f'reply_{len(cases) + 1}', json.loads(rec['msg'])['result']))
found = {name: hashlib.sha256(json.dumps(res, separators=(',', ':')).encode()).hexdigest() for name, res in cases}
if found != PINNED:
    print('input refused: configfile replies found', json.dumps(found), 'pinned', json.dumps(PINNED), file=sys.stderr)
    sys.exit(3)
base = cases[0][1]
def variant(name, edit):
    res = copy.deepcopy(base)
    edit(res['status']['configfile']['config'])
    cases.append((name, res))
def tilde(c): c['virtual_sdcard'] = {'path': '~/printer_data/gcodes', 'forced_leveling': 'false'}
def no_sdcard(c):
    del c['virtual_sdcard']; del c['mcu nozzle_mcu']; c['mcu leveling_mcu'] = {'serial': '/dev/serial/by-id/leveling'}
def prtouch(c):
    c['prtouch_v2'] = {}
    c['prtouch_v3'].update(cumulative_heating_time='12, 34, 5678, 99999', elevated_chamber_temp='True')
def numbers(c):
    c['laser'] = {'x_offset': '1.5', 'y_offset': '-2.25', 'z_offset': '0.1'}
    c['heater_fan hotend_fan']['heater_temp'] = '50'
    c['stepper_x'].update(position_min='-0.004', position_max='350.126')
    c['stepper_y']['position_min'] = '0'
    c['stepper_z']['position_min'] = 'nan'
    c['heater_generic chamber_heater']['max_temp'] = '-5'
    c['heater_bed']['max_temp'] = '1e10'
    c['extruder']['max_temp'] = 'abc'
def missing(c):
    for k in ('fan_feedback', 'gcode_macro product_param', 'box'): c.pop(k, None)
def macros(c):
    c['gcode_macro LOAD_MATERIAL']['gcode'] = 'G0 X1\n\nM104 S200\nG1 Y2 F600\nG10\n'
    c['gcode_macro QUIT_MATERIAL']['gcode'] = ''
def types(c):
    c['virtual_sdcard']['path'] = 5; c['extruder']['max_temp'] = 300; c['box'] = []
for name, edit in (('tilde_path', tilde), ('no_sdcard_leveling_mcu', no_sdcard), ('prtouch', prtouch),
                   ('numbers', numbers), ('missing_sections', missing), ('macros', macros), ('wrong_types', types)):
    variant(name, edit)
cases.append(('no_status', {'eventtime': 1.0}))
cases.append(('no_config', {'status': {'configfile': {'settings': {}}}}))
cases.append((cases[0][0] + '_again', base))
with open(out + '/../list', 'w') as lst:
    for name, res in cases:
        p = f'{out}/{name}.json'
        json.dump(res, open(p, 'w'), separators=(',', ':'))
        lst.write(p + '\n')
EOF
echo "b54803954b106ccf8aa0ced0b6fbee8b995bd7d0da07b64f4a145d9569f3c36e  $ROOTFS/usr/bin/master-server" |
  sha256sum -c --quiet - || { echo "$ROOTFS/usr/bin/master-server is not stock's 1.1.8.0" >&2; exit 3; }
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 300 qemu-arm-static -L "$ROOTFS" -E HOME=/home/k2 -E LD_PRELOAD="$OUT/configanl_diff.so" -E K2_CA_LIST="$OUT/list" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
expected=$(( $(wc -l < "$OUT/list") + 18 ))
tail -1 "$OUT/result.txt"
[ "$rc" = 0 ] && grep -qx "TOTAL $expected MISMATCH 0" "$OUT/result.txt"
