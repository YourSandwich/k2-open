"""The extruder's way back through noz0: stock's mcu_update start under tests/flash, noz0's relay as its dump reads.
usage: k2slot.sh WAIT_S python3 tests/flash/extruder_cases.py run <new out dir>
       python3 tests/flash/extruder_cases.py check <out dir> [<expected tsv>]
The extruder's answers are each case's declared input (CASES), never an observation; the tree is synthetic. run: exit
0 after the last case, 3 when run.sh did not start; check: exit 0 iff every row of extruder_expected.tsv agrees.
A case whose container is not made within held()'s 600 polls (about 60 s) ends TERMINATED, run.sh with it (held.py).
"""
import json
import os
import re
import subprocess
import sys
from pathlib import Path

from held import CPUS, held, stop

HERE = Path(__file__).resolve().parent
USAGE = 'usage: extruder_cases.py run <new out dir> | extruder_cases.py check <out dir> [<expected tsv>]'
OURS, OURS_SIZE = 'mot2_022_C30-mot2_900_081.bin', 118288  # motor_firmware.md (2), the frozen extruder image
TREE = ['F008/mcu0_130_G32-mcu0_020_000.bin', 'F008/mcu0_140_G32-mcu0_022_000.bin',
        'F008/mot0_022_C30-mot2_002_081.bin', 'F008/mot1_022_C30-mot2_002_081.bin', f'F008/{OURS}',
        'F008/noz0_130_G30-noz0_021_000.bin', 'F008/belt/bet0_023_C03-bet0_000_001.bin',
        'F008/motor/mot0_021_C30-mot2_002_081.bin', 'F008/motor/mot0_023_C30-mot2_002_081.bin',
        'F008/motor/mot1_023_C30-mot2_002_081.bin', 'F008/motor/mot2_023_C30-mot2_002_081.bin',
        'F008/rfid/rfd0_010_G21-rfd0_000_010.bin']
STOCK_TAG = 'mot2_022_C30-mot2_002_081'
EMPTY_APP = (b'mot2_022_C30-' + bytes(12) + bytes([~sum(b'mot2_022_C30-') & 0xFF])).hex()
BOARDS = {'mcu0': {'version': 'mcu0_140_G32-mcu0_022_000'}, 'noz0': {'version': 'noz0_130_G30-noz0_021_000'},
          'bus': {'nodes': []}, 'relay': True}
CASES = {  # name: the extruder's model, or None for a silent one
    'E6_cut': {'version': STOCK_TAG, 'script': {'data': ['normal'] * 29 + ['21de'], 'exit': ['1fe0'],
                                                'version': ['normal', EMPTY_APP]}},
    'E7_silent': None,
}


def tree(root):
    for name in TREE:
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        size = OURS_SIZE if name.endswith(OURS) else 64
        path.write_bytes(bytes((i * 31 + 7) & 0xFF for i in range(size)))


def run(out):
    out.mkdir()
    for case, extruder in CASES.items():
        root = out / f'{case}.tree'
        tree(root)
        env = dict(os.environ, K2_FLASH_PEER=repr(dict(BOARDS, extruder=extruder)), K2_FLASH_FWROOT='1',
                   K2_FLASH_TMP=str(root), K2_FLASH_CPUS=CPUS)
        proc = subprocess.Popen([str(HERE / 'run.sh'), str(out / case), str(HERE / 'specs' / 'printer.py'),
                                 '/etc/init.d/mcu_update', 'start'], env=env)
        cidfile = out / case / 'cidfile'
        ok = held(out / case / 'held.txt', proc, lambda: cidfile.read_text().strip() if cidfile.exists() else '', 600)
        try:
            rc = proc.wait(timeout=1800)
        except subprocess.TimeoutExpired:
            if cidfile.exists():
                stop(cidfile.read_text().strip())
            rc = f'timeout after 1800 s, then {proc.wait()}'
        print(f'{case}: held {ok}, run.sh exit {rc}', flush=True)
        if not (out / case / 'exit_code').exists():
            return 3
    return 0


def records(case_dir):
    """(exit code text, log lines, version file text, held.txt's last line), each '' or [] when absent."""
    def text(name):
        path = case_dir / name
        return path.read_text(errors='replace') if path.exists() else ''
    held_lines = text('held.txt').splitlines()
    return (text('exit_code').strip(), text('tmp/mcu_update.log').splitlines(), text('tmp/.mcu_version'),
            held_lines[-1] if held_lines else '')


def version_text(raw):
    """.mcu_version decoded and written again, so json_dump's escaped '\\/' and a plain '/' read as one value; None
    when it is not JSON."""
    try:
        return json.dumps(json.loads(raw))
    except ValueError:
        return None


def check(out, table):
    rows = [line.split('\t') for line in Path(table).read_text().splitlines() if line and not line.startswith('#')]
    failed = 0
    for row in rows:
        if len(row) != 3 or row[0] not in CASES or row[1] not in ('held', 'exit', 'log', 'count', 'version'):
            print(f'FAIL row {row} is not a known case, kind, want')
            failed += 1
    for case in CASES:
        code, log, version, held_line = records(out / case)
        at = 0
        case_rows = [r for r in rows if len(r) == 3 and r[0] == case]
        if not code or not case_rows:
            print(f'FAIL {case}: no exit code or no expected row')
            failed += 1
            continue
        for _, kind, want in case_rows:
            if kind == 'held':
                seen, ok = held_line, held_line == want
            elif kind == 'exit':
                seen, ok = code, code == want
            elif kind == 'log':
                hit = next((i for i in range(at, len(log)) if re.search(want, log[i])), None)
                seen, ok = ('none after line %d' % at if hit is None else log[hit]), hit is not None
                at = at if hit is None else hit + 1
            elif kind == 'count':
                pattern, n = want.rsplit('=', 1)
                count = sum(1 for line in log if re.search(pattern, line))
                seen, ok = str(count), str(count) == n
            else:
                text = version_text(version)
                seen, ok = ('not JSON', False) if text is None else (text, re.search(want, text) is not None)
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} {case} {kind}: {seen}' + ('' if ok else f' (expected {want})'))
    print(f'{failed} failed')
    return 1 if failed else 0


def main(argv):
    if len(argv) == 3 and argv[1] == 'run':
        return run(Path(argv[2]).resolve())
    if len(argv) in (3, 4) and argv[1] == 'check':
        return check(Path(argv[2]), argv[3] if len(argv) == 4 else HERE / 'extruder_expected.tsv')
    print(USAGE, file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
