#!/bin/bash
# How the boards get their addresses, checked over two live runs made one at a time on one revision, both in API mode
# with the five motor boards and a healthy box (K2_BOOT_LIVE=1 K2_BOOT_RS485=1 K2_BOOT_CFS=healthy K2_BOOT_USERDATA=1
# K2_BOOT_API=1 K2_BOOT_USERLAND=tests/emulator_runs/gcode, the script tests/emulator/gcode/auto_addr_table.gcode, host load
# checked first): <stock>, and <ours> with every ported module swapped in. It passes when tests/emulator/diff.py
# (--mask-caller for a .py swap set) and tests/emulator_runs/diff.py pass on copies of the pair with the difference named
# in NAMED masked, and both runs send address 01 to the box, save the same uniid list and print the same, non-empty
# address table (alike once masked). It prints those from both runs.
#   tests/emulator/auto_addr_gate.sh [--mask-caller] <stock> <ours>
set -euo pipefail
cd "$(dirname "$0")/../.."
MASK=()
[ "$1" != --mask-caller ] || { MASK=(--mask-caller); shift; }
STOCK=$1 OURS=$2
OUT=$(mktemp -d)
trap 'rm -rf -- "$OUT"' EXIT
fail=0

python3 - "$STOCK" "$OURS" "$OUT" <<'EOF'
import os, re, shutil, sys
from pathlib import Path

# NAMED: an address-table entry's lost_cnt of 0 or 1. online_check adds 1 when it asks and the answer resets it, so
# PRINT_ADDR_TABLE shows 1 while a question is out, by the phase of the script's sleep. 2 or more is not masked.
LOST = re.compile(r'(0x[0-9A-F]{2}, 1, \d+, \d+, )[01](, mode:\d+)')


def skipped(folder, names):
    """The run's FIFOs and PTY links: neither is an artifact, and reading a FIFO blocks."""
    paths = [os.path.join(folder, name) for name in names]
    return [name for name, path in zip(names, paths) if os.path.islink(path) or not (os.path.isdir(path) or os.path.isfile(path))]


for run, name in zip(sys.argv[1:3], ('stock', 'ours')):
    dst = Path(sys.argv[3], name)
    shutil.copytree(run, dst, ignore=skipped)
    for path, masked in ((dst / 'klippy.log', lambda line: 'respond_info' in line),
                         (dst / 'userland/gcode.jsonl', lambda line: '"output"' in line)):
        lines = path.read_text().split('\n')
        path.write_text('\n'.join(LOST.sub(r'\1<0|1>\2', line) if masked(line) else line for line in lines))
EOF

echo "== boot artifacts: tests/emulator/diff.py ${MASK[*]}, NAMED masked"
python3 tests/emulator/diff.py "${MASK[@]}" "$OUT/stock" "$OUT/ours" || fail=1

echo "== the script's record: tests/emulator_runs/diff.py, NAMED masked"
python3 tests/emulator_runs/diff.py "$OUT/stock" "$OUT/ours" || fail=1

echo "== address assignment, saved uniid list, address table (as recorded; compared with NAMED masked)"
python3 - "$STOCK" "$OURS" "$OUT/stock" "$OUT/ours" <<'EOF' || fail=1
import json, re, sys
from pathlib import Path


def facts(run):
    log = (Path(run) / 'klippy.log').read_text()
    events = [json.loads(line) for line in (Path(run) / 'userland/gcode.jsonl').read_text().splitlines()]
    sent = next(i for i, e in enumerate(events) if e.get('params', {}).get('script') == 'PRINT_ADDR_TABLE')
    end = next(i for i in range(sent, len(events)) if 'result' in events[i] or 'error' in events[i])
    return {
        # auto_addr's SET_SLAVE_ADDR broadcast (address, then the box's uniid) and the box's reply
        'SET_SLAVE_ADDR sent': re.findall(r'cmd = (0xfe 0x10 0x0 0xa0 .*)$', log, re.M),
        'SET_SLAVE_ADDR reply': re.findall(r'cmd_485_send_data_with_response params: (0xf7 \S+ 0x11 0x0 0xa0 .*)$', log, re.M),
        'uniid list saved': re.findall(r'save_config: set \[auto_addr\] mb_addr_table_uniids = \n((?:  .*\n)+)', log),
        'CXSAVE_CONFIG runs': len(re.findall(r'cmd_CXSAVE_CONFIG:\d+\] SAVE_CONFIG to ', log)),
        'PRINT_ADDR_TABLE output': [e['output'] for e in events[sent:end] if 'output' in e],
    }


a, b = facts(sys.argv[1]), facts(sys.argv[2])
for key in a:
    print(f'{key}:\n  stock {a[key]!r}\n  ours  {b[key]!r}')
checks = (('both runs alike, NAMED masked', facts(sys.argv[3]) == facts(sys.argv[4])),
          ('address 01 sent', bool(a['SET_SLAVE_ADDR sent']) and a['SET_SLAVE_ADDR sent'][0].startswith('0xfe 0x10 0x0 0xa0 0x1 ')),
          ('table printed', bool(a['PRINT_ADDR_TABLE output'])))
for name, passed in checks:
    print(f'{"ok  " if passed else "FAIL"} {name}')
sys.exit(not all(passed for _, passed in checks))
EOF
[ "$fail" = 0 ] && echo "== auto-addressing gate passes" || echo "== auto-addressing gate FAILS"
exit $fail
