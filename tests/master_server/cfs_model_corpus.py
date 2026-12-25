"""Corpus of the material model's replay (tests/master_server/cfs_model_diff.sh) from stock master-server logs.

usage: python3 -I tests/master_server/cfs_model_corpus.py OUT_DIR LOG...
Writes OUT_DIR/<log index>_<boot index>.json (version 1) per boot: the modify file, the tasks, the expected lines;
every sn and uuid masked by construction, no value printed.
"""
import json
import re
import sys
from collections import deque
from pathlib import Path

MAX_LINE = 1 << 20
LINE = re.compile(r'^\[[^]]*\]-\[([A-Z]+)\]-\[([^]]+)\]-\[([^]]+)\] ?(.*)$')
P2_FILES = ('box.cpp:', 'boxList.cpp:', 'slot.cpp:', 'filament.cpp:', 'rfidMaterial.cpp:', 'rackMaterial.cpp:')
MASKED = ('sn', 'uuid')
RACE_WINDOW = 8
SLOT = re.compile(r'T([1-9][0-9]?)([A-D])')


class Masker:
    def __init__(self):
        self.seen = {}

    def placeholder(self, value):
        key = json.dumps(value, sort_keys=True)
        k = self.seen.setdefault(key, len(self.seen) + 1)
        if isinstance(value, str):
            return str(k).rjust(len(value), '0')[-len(value):] if value else value
        if isinstance(value, list):
            return [k & 0xff if i == len(value) - 1 else 0 for i in range(len(value))]
        return k

    def walk(self, obj):
        if isinstance(obj, dict):
            return {k: (self.placeholder(v) if k in MASKED else self.walk(v)) for k, v in obj.items()}
        if isinstance(obj, list):
            return [self.walk(v) for v in obj]
        return obj


def json_tail(text):
    start = text.find('{')
    return None if start < 0 else json.loads(text[start:])


def filter_for(tnn_map):
    """The smallest filter filterMap keeps exactly these keys with: entry i is slotName(i) for a key, else empty."""
    index = {}
    for key in tnn_map:
        m = SLOT.fullmatch(key)
        if m is None:
            raise ValueError(f'tnn_map key {key!r} is no slot name')
        index[(int(m[1]) - 1) * 4 + ord(m[2]) - ord('A')] = key
    return ';'.join(index.get(i, '') for i in range(max(index) + 1)) if index else ''


def boots(path):
    if not Path(path).is_file():
        raise ValueError('not a regular file')
    current = None
    with open(path, 'rb') as f:
        while raw := f.readline(MAX_LINE + 1):
            if len(raw) > MAX_LINE:
                raise ValueError('line over MAX_LINE')
            m = LINE.match(raw.decode('utf-8', 'replace').rstrip('\n'))
            if m is None:
                continue
            where, text = m[3], m[4]
            if where == 'Main.c:161':
                if current is not None:
                    yield current
                current = []
            elif current is not None:
                current.append((m[2], where, text))
    if current is not None:
        yield current


def corpus(lines, mask, previous_modify):
    tasks, expected, modify, last_box = [], [], None, None
    racks, selects, last_output, lost = [], [], 0, False
    recent = deque(maxlen=RACE_WINDOW)
    for thread, where, text in lines:
        racy = text == '' or any(t != thread and x == text for t, x in recent)
        recent.append((thread, text))
        if where == 'GcodeCmdResAnl.c:5763' and 'boxParam' in text:
            last_box = mask.walk(json_tail(text))
        elif where == 'multiColor.cpp:21':
            name = text.split()[-1] if text.split() else ''
            if name == 'box':
                tasks.append({'op': 'box', 'json': last_box, 'after': len(expected)})
            elif name in ('rack', 'getRackInfo', 'updateTnnMap'):
                tasks.append({'op': name, 'after': len(expected)})
        elif where == 'multiColor.cpp:41':
            tasks.append({'op': 'setSelected', 'after': len(expected)})
        elif where == 'materialManager.cpp:82':
            expected.append({'publish': mask.walk(json_tail(text))})
            last_output = len(tasks)
        elif where.startswith(P2_FILES):
            if where == 'boxList.cpp:222' and not text.startswith('loadModifyFile'):
                lost = True
                continue
            if where == 'boxList.cpp:222':
                modify = mask.walk(json_tail(text))
            if where == 'rackMaterial.cpp:7':
                racks.append(mask.walk(json_tail(text)))
            if where == 'boxList.cpp:290':
                selects.append(int(text.split()[-1]))
            body = json_tail(text) if '{' in text else None
            expected.append({'where': where, 'json': mask.walk(body), 'text': text[:text.find('{')]}
                            if body is not None else {'where': where, 'text': text, 'damaged': True}
                            if racy else {'where': where, 'text': text})
            last_output = len(tasks)
    dropped = len(tasks) - last_output
    tasks = tasks[:last_output]
    rack_tasks = [t for t in tasks if t['op'] == 'rack']
    select_tasks = [t for t in tasks if t['op'] == 'setSelected']
    if len(rack_tasks) != len(racks) or len(select_tasks) != len(selects):
        raise ValueError('rack or setSelected tasks do not match their processing lines')
    for t, j in zip(rack_tasks, racks):
        t['json'] = j
    for t, v in zip(select_tasks, selects):
        t['value'] = v
    if any(t['op'] == 'box' and t['json'] is None for t in tasks):
        raise ValueError('a box push without a boxParam line before it')
    for t in tasks:
        after = t.pop('after')
        if t['op'] == 'updateTnnMap' or t['op'] == 'box' and 'map' in t['json']:
            shown = next((e['publish'] for e in expected[after:] if 'publish' in e), None)
            if shown is None:
                raise ValueError('a tnn_map rebuild without a publish after it')
            t['filter'] = filter_for(shown['Material']['tnn_map'])
    if lost:
        modify = previous_modify
    return {'version': 1, 'modify': modify, 'modify_lost': lost, 'tasks': tasks, 'expected': expected}, dropped


def main(argv):
    if len(argv) < 3:
        raise SystemExit(__doc__)
    out = Path(argv[1])
    out.mkdir(parents=True, exist_ok=True)
    mask, failed = Masker(), 0
    for li, log in enumerate(argv[2:]):
        previous = None
        try:
            for bi, lines in enumerate(boots(log)):
                try:
                    data, dropped = corpus(lines, mask, previous)
                except (ValueError, KeyError, IndexError, TypeError, RecursionError) as e:
                    print(f'log {li} boot {bi}: REFUSED ({type(e).__name__}: {e})')
                    failed += 1
                    continue
                previous = data['modify']
                path = out / f'{li}_{bi}.json'
                path.write_text(json.dumps(data, separators=(',', ':')))
                path.chmod(0o600)
                print(f'log {li} boot {bi}: {len(data["tasks"])} tasks, {len(data["expected"])} expected, modify '
                      f'{"LOST (previous boot used)" if data["modify_lost"] else "yes" if data["modify"] else "no"}, '
                      f'{dropped} dropped at the end')
        except (OSError, ValueError) as e:
            print(f'log {li}: REFUSED ({type(e).__name__}: {e})')
            failed += 1
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
