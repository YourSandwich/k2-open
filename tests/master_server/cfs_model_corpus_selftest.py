"""Selftest of tests/master_server/cfs_model_corpus.py: its rules on one small boot, then hostile logs.

usage: python3 -I tests/master_server/cfs_model_corpus_selftest.py; exit 0 when every case holds. A hostile log must
be refused with a printed reason and exit 1 within TIMEOUT seconds, never with a traceback or a hang.
"""
import json
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

CORPUS = Path(__file__).resolve().parent / 'cfs_model_corpus.py'
TIMEOUT = 30
SECRET = 'SECRET123456'


def line(thread, where, text):
    return f'[2020-01-01 08:00:00.000000000]-[INF]-[{thread}]-[{where}] {text}\n'


def boot(box='{"map":{"T1A":"T1C","T1B":"T1A"},"sn":"' + SECRET + '"}', publish='{"Material":{"tnn_map":'
         '{"T1A":"T1C","T1B":"T1A"}}}', selected='1'):
    return ''.join([
        line(1, 'Main.c:161', 'starting master...'),
        line(1, 'GcodeCmdResAnl.c:5763', 'boxParam ' + box),
        line(1, 'multiColor.cpp:21', 'multicolor_add_task box'),
        line(2, 'PrintfManager.c:514', 'Set light value'),
        line(3, 'boxList.cpp:258', 'Set light value'),
        line(3, 'boxList.cpp:94', ''),
        line(3, 'materialManager.cpp:82', 'publish ' + publish),
        line(1, 'multiColor.cpp:21', 'multicolor_add_task updateTnnMap'),
        line(3, 'materialManager.cpp:82', 'publish {"Material":{"tnn_map":{"T1B":"T1B"}}}'),
        line(1, 'multiColor.cpp:41', 'multicolor_add_point_task setSelected'),
        line(3, 'boxList.cpp:290', 'setSelected ' + selected),
    ])


def run(tmp, name, log):
    out = Path(tmp) / f'out_{name}'
    try:
        r = subprocess.run([sys.executable, '-I', str(CORPUS), str(out), str(log)], capture_output=True, text=True,
                           timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        return None, '', 'timeout', out
    return r.returncode, r.stdout, r.stderr, out


def good(tmp):
    log = Path(tmp) / 'good.log'
    log.write_text(boot())
    rc, stdout, stderr, out = run(tmp, 'good', log)
    if rc != 0:
        return f'rc {rc}: {stdout}{stderr}'
    text = (out / '0_0.json').read_text()
    data = json.loads(text)
    tasks, expected = data['tasks'], data['expected']
    checks = {
        'filters': [t.get('filter') for t in tasks] == ['T1A;T1B', ';T1B', None],
        'sn masked': SECRET not in text and len(tasks[0]['json']['sn']) == len(SECRET),
        'damaged': [bool(e.get('damaged')) for e in expected] == [True, True, False, False, False],
        'selected': tasks[2].get('value') == 1,
    }
    failed = [k for k, ok in checks.items() if not ok]
    return f'failed: {", ".join(failed)}' if failed else None


def hostile(tmp):
    d = Path(tmp)
    cut = boot()
    logs = {
        'missing': d / 'no_such.log',
        'long_line': boot() + 'x' * ((1 << 20) + 10) + '\n',
        'material_list': boot(publish='{"Material":[1]}'),
        'deep_json': boot(box='{"a":' + '[' * 100000 + ']' * 100000 + '}'),
        'bad_slot_key': boot(publish='{"Material":{"tnn_map":{"X9Z":"T1A"}}}'),
        'huge_int': boot(selected='9' * 5000),
        'cut_json': cut[:cut.index('{"T1B":"T1B"}') + 4],
    }
    os.mkfifo(d / 'fifo.log')
    logs['fifo'] = d / 'fifo.log'
    failed = []
    for name, content in logs.items():
        log = content if isinstance(content, Path) else d / f'{name}.log'
        if not isinstance(content, Path):
            log.write_text(content)
        rc, stdout, stderr, _ = run(tmp, name, log)
        if rc != 1 or 'REFUSED' not in stdout or 'Traceback' in stderr:
            failed.append(f'{name} (rc {rc}, {stderr.strip()[-120:] or stdout.strip()[-120:]})')
    noise = d / 'noise.log'
    noise.write_bytes(random.Random(1).randbytes(1 << 16))
    rc, _, stderr, _ = run(tmp, 'noise', noise)
    if rc not in (0, 1) or 'Traceback' in stderr:
        failed.append(f'noise (rc {rc})')
    return f'failed: {"; ".join(failed)}' if failed else None


def main():
    failed = 0
    with tempfile.TemporaryDirectory(prefix='cfs_corpus_selftest_') as tmp:
        for name, case in (('rules', good), ('hostile', hostile)):
            problem = case(tmp)
            print(f'{name}: {"ok" if problem is None else problem}')
            failed += problem is not None
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
