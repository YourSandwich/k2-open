"""Extract the probe windows of recorded live runs as the input of the offline probe replay
(tests/klipper/prtouch_v3_wrapper_replay.py), printed as JSON:

    python3 tests/klipper/prtouch_v3_wrapper_replay_extract.py '<provenance>' <run dir> ... > tests/klipper/prtouch_v3_wrapper_replay.json

Each read_prtouch_pres request on nozzle_mcu (nozzle_mcu.txt) is paired with the next resault_prtouch_pres reply
(nozzle_mcu.rx.txt), each read_prtouch_step request on mcu with the next resault_prtouch_step reply. A window's
pressure reads start at the header read (is_src=2), its step reads at the header read (idx=0 len=0), as
get_bst_time and get_bst_zoft issue them; the window's toolhead position is the POS its [PROBE_STEP_INFO] line
printed. Bytes are hex. The provenance (source runs, run.sh, flags) is the caller's text, which the runs do not record.
"""
import ast, json, re, sys
from pathlib import Path

FIELD = re.compile(r'''(\w+)=(b'(?:[^'\\]|\\.)*'|b"(?:[^"\\]|\\.)*"|-?\d+)''')


def messages(path, name):
    for line in Path(path).read_text().splitlines():
        if line.split(' ', 1)[0] == name:
            yield {key: value.hex() if isinstance(value, bytes) else value
                   for key, value in ((k, ast.literal_eval(v)) for k, v in FIELD.findall(line))}


def windows(requests, replies, starts):
    out = []
    for request, reply in zip(requests, replies, strict=True):
        if starts(request):
            out.append([])
        out[-1].append({'request': request, 'reply': reply})
    return out


def run(path):
    path = Path(path)
    pres = windows(list(messages(path / 'nozzle_mcu.txt', 'read_prtouch_pres')),
                   list(messages(path / 'nozzle_mcu.rx.txt', 'resault_prtouch_pres')), lambda r: r['is_src'] == 2)
    step = windows(list(messages(path / 'mcu.txt', 'read_prtouch_step')),
                   list(messages(path / 'mcu.rx.txt', 'resault_prtouch_step')), lambda r: r['idx'] == r['len'] == 0)
    pos = [[float(v) for v in m[1].split(',')] for m in re.finditer(r'\] \[PROBE_STEP_INFO\] .* POS=\[([^\]]*)\]',
                                                                    (path / 'klippy.log').read_text())]
    assert len(pres) == len(step) == len(pos), (path, len(pres), len(step), len(pos))
    return [{'run': path.name, 'window': i, 'pos': p, 'pres': a, 'step': b}
            for i, (a, b, p) in enumerate(zip(pres, step, pos), 1)]


print(json.dumps({'provenance': sys.argv[1], 'windows': [w for path in sys.argv[2:] for w in run(path)]}, indent=1))
