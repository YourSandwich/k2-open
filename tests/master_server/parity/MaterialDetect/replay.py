"""Replay of programs/master_server/Control/MaterialDetect.c against stock master-server's own logs, plus a golden case.

Usage: python3 -I tests/master_server/parity/MaterialDetect/replay.py [--source FILE.c] LOG...; exit 0 when every log and
golden_program.txt match. Each log is cut into boots at "starting master..."; the calls rebuilt from the part's lines
and its setSelected pushes (call_program) run on an ARM build under qemu (podman --arch arm; stock's flags, UBSan; ASan
hangs under qemu-user); the part's lines, pushes and values (boxList.cpp:290) must equal stock's, in order.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
IMAGE = 'localhost/k2-chelper-buster'
PODMAN = ['podman', 'run', '--rm', '-i', '--arch', 'arm', '--network', 'none', '--memory', '1g']
LINE = re.compile(r'^\[[^\]]*\]-\[(?P<lvl>[A-Z]+)\]-\[[^\]]+\]-\[(?P<tag>[^\]]+)\] ?(?P<msg>.*)$')
LEVELS = {'INF': 1, 'WRN': 2, 'ERR': 3}
BOOT = ('Main.c:161', 'starting master...')
PUSH = ('multiColor.cpp:41', 'multicolor_add_point_task setSelected')
S26, S27, S67, S82, S113, S149 = (f'MaterialDetect.c:{n}' for n in (26, 27, 67, 82, 113, 149))
STATE = re.compile(r'^MaterialDetect isprint: (\d+),boxenable (\d+),boxMaterialStatus:(-?\d+)$')
STATUS = re.compile(r'^MaterialDetect Set status: (-?\d+),DETECTOR (-?\d+)$')
BOX_STATUS = re.compile(r'^MaterialDetect Set box status: (-?\d+)$')
SELECTED = re.compile(r'^setSelected (-?\d+)$')


class ReplayError(Exception):
    pass


def read_boots(path):
    """Boots of one log: (events, selected values); an event is (lineno, level, tag, msg)."""
    boots = [([], [])]
    with open(path, encoding='utf-8', errors='replace') as f:
        for lineno, raw in enumerate(f, 1):
            m = LINE.match(raw.rstrip('\n'))
            if not m:
                continue
            tag, msg = m['tag'], m['msg']
            if (tag, msg) == BOOT:
                boots.append(([], []))
            elif tag.startswith('MaterialDetect.c:') or (tag, msg) == PUSH:
                boots[-1][0].append((lineno, LEVELS.get(m['lvl'], 0), tag, msg))
            elif tag == 'boxList.cpp:290':
                s = SELECTED.match(msg)
                if not s:
                    raise ReplayError(f'{path}:{lineno}: unexpected boxList.cpp:290 text: {msg!r}')
                boots[-1][1].append(int(s[1]))
    return [b for b in boots if b[0] or b[1]]


def call_program(events):
    """Rebuild the calls into the part from its own log lines and the state each call saw (stock's state line)."""
    tags = [e[2] for e in events]

    def state(j):
        m = STATE.match(events[j][3]) if j < len(events) and tags[j] == S26 else None
        if not m:
            raise ReplayError(f'line {events[min(j, len(events) - 1)][0]}: state line expected')
        return int(m[1]), int(m[2])

    calls, isprint, i = [], 0, 0
    while i < len(events):
        lineno, _, tag, msg = events[i]
        status = STATUS.match(msg) if tag == S82 else None
        box_status = BOX_STATUS.match(msg) if tag == S67 else None
        if status:
            first, boxenable = i + 1, state(i + 1)[1]
            call, size = 'SetStatus %s %s' % status.groups(), 4 if boxenable != 1 else 3
        elif box_status:
            first = i + 1
            if tags[i + 1:i + 6] == [S26, S27, PUSH[0], S26, S27] and state(i + 4)[1] == 1:
                call, size = 'SetBoxEnable 1', 6
            else:
                call, size = 'SetBoxStatus %s' % box_status[1], 3
        elif tag == PUSH[0] and tags[i + 1:i + 3] == [S26, S27]:
            first, call, size = i + 1, 'SetBoxEnable 0', 3
        elif tags[i:i + 3] == [S26, S27, S113]:
            first, call, size = i, 'PrintStart', 3
        elif tag == S149:
            first, call, size = None, 'IsNeedTcmd', 1
        else:
            raise ReplayError(f'line {lineno}: no call explains {tag} {msg!r}')
        if first is not None and state(first)[0] == 0 and isprint == 1:
            calls.append('PrintEnd')
            isprint = 0
        calls.append(call)
        if call == 'PrintStart':
            isprint = 1
        i += size
    return calls


def run_driver(driver, program):
    r = subprocess.run(PODMAN + ['-v', f'{driver.parent}:/out:ro', IMAGE, '/out/driver'],
                       input='\n'.join(program) + '\n', capture_output=True, text=True, timeout=60)
    if r.returncode != 0:
        raise ReplayError(f'driver exited {r.returncode}: {r.stderr.strip()}')
    return r.stdout.splitlines()


def check_boot(driver, events, values):
    program = ['Init'] + call_program(events)
    out = run_driver(driver, program)
    got = [line for line in out if line[:1].isdigit()]
    want = [f'{lvl} {tag} {msg}' for _, lvl, tag, msg in events]
    for k, (g, w) in enumerate(zip(got, want)):
        if g != w:
            raise ReplayError(f'line {events[k][0]}: stock {w!r}, ours {g!r}')
    if len(got) != len(want):
        raise ReplayError(f'{len(want)} stock lines, {len(got)} ours')
    pushed = [int(line.split()[3]) for line in out if line.startswith('TASK setSelected ')]
    if pushed != values:
        raise ReplayError(f'setSelected values: stock {values}, ours {pushed}')
    return len(program) - 1, len(want)


def build(source, out_dir):
    source = Path(source).resolve()
    subprocess.run(PODMAN + ['-v', f'{ROOT / "programs/master_server/include"}:/inc:ro', '-v', f'{source.parent}:/src:ro',
                             '-v', f'{HERE}:/drv:ro', '-v', f'{out_dir}:/out', IMAGE, 'gcc-8', '-std=gnu11', '-O0',
                             '-g', '-mcpu=cortex-a7', '-mfpu=neon', '-mfloat-abi=hard', '-marm', '-march=armv7ve+neon',
                             '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                             '-I', '/inc', '-o', '/out/driver', f'/src/{source.name}', '/drv/driver.c'], check=True)
    return Path(out_dir) / 'driver'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--source', default=str(ROOT / 'programs/master_server/Control/MaterialDetect.c'))
    ap.add_argument('logs', nargs='+')
    args = ap.parse_args()
    failed = 0
    with tempfile.TemporaryDirectory(prefix='md_replay_') as tmp:
        driver = build(args.source, tmp)
        golden = (HERE / 'golden_program.txt').read_text().splitlines()
        if run_driver(driver, golden) != (HERE / 'golden_expected.txt').read_text().splitlines():
            print('golden: FAIL')
            failed += 1
        else:
            print('golden: ok')
        for log in args.logs:
            for n, (events, values) in enumerate(read_boots(log), 1):
                try:
                    calls, lines = check_boot(driver, events, values)
                    print(f'{log} boot {n}: ok, {calls} calls, {lines} lines, {len(values)} setSelected values')
                except ReplayError as e:
                    print(f'{log} boot {n}: FAIL: {e}')
                    failed += 1
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
