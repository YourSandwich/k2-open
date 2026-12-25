"""Verdicts of the material model's replay (tests/master_server/cfs_model_diff.sh) over its OUT_DIR.

usage: python3 -I tests/master_server/cfs_model_check.py OUT_DIR
(b) our trace equals stock's line for line; (a) stock's trace holds, in order, exactly the model's lines in the
logs and what it published. Exit 0 when every check that runs holds,
1 otherwise. Values printed come only from the corpus and the traces, which hold masked sn/uuid only.
"""
import json
import sys
from pathlib import Path

P2_FILES = ('box.cpp:', 'boxList.cpp:', 'slot.cpp:', 'filament.cpp:', 'rfidMaterial.cpp:', 'rackMaterial.cpp:')


def observed(lines):
    out = []
    for line in lines:
        if line.startswith('PUBLISH '):
            out.append({'publish': json.loads(line[len('PUBLISH '):])})
        elif line.startswith('LOG '):
            parts = line.split(' ', 3)
            where = parts[2].rsplit('/', 1)[-1] if len(parts) > 2 else ''
            text = parts[3] if len(parts) > 3 else ''
            if where.startswith(P2_FILES):
                brace = text.find('{')
                out.append({'where': where, 'json': json.loads(text[brace:]), 'text': text[:brace]}
                           if brace >= 0 else {'where': where, 'text': text})
    return out


def same(expected, got):
    if expected.get('damaged'):
        return got.get('where') == expected['where']
    return expected == got


def main(argv):
    if len(argv) != 2:
        raise SystemExit(__doc__)
    out, failed, files = Path(argv[1]), 0, 0
    for corpus in sorted((out / 'corpus').glob('*.json')):
        files += 1
        name = corpus.stem
        stock = (out / 'run' / f'{name}_stock' / 'trace.txt').read_text().splitlines()
        ours = (out / 'run' / f'{name}_ours' / 'trace.txt').read_text().splitlines()
        first = next((i for i, (s, o) in enumerate(zip(stock, ours)) if s != o), None)
        if first is None and len(stock) != len(ours):
            first = min(len(stock), len(ours))
        if first is not None:
            failed += 1
            print(f'{name} (b) MISMATCH at line {first} of {len(stock)}/{len(ours)}:\n  stock {stock[first:first + 1]}'
                  f'\n  ours  {ours[first:first + 1]}')
        data = json.loads(corpus.read_text())
        expected, bad = data['expected'], None
        got = observed(stock)
        if data.get('modify_lost'):
            print(f'{name} (a) not checkable: the log lost its loadModifyFile line, the previous boot\'s file is used')
        else:
            bad = next((i for i, (e, g) in enumerate(zip(expected, got)) if not same(e, g)), None)
            if bad is None and len(expected) != len(got):
                bad = min(len(expected), len(got))
        if bad is not None:
            failed += 1
            print(f'{name} (a) MISMATCH at entry {bad} of {len(expected)} expected / {len(got)} observed:\n'
                  f'  expected {json.dumps(expected[bad:bad + 1])[:600]}\n  observed {json.dumps(got[bad:bad + 1])[:600]}')
        if first is None and bad is None:
            damaged = [f"{i} {e['where']}" for i, e in enumerate(expected) if e.get('damaged')]
            print(f'{name} OK: {len(stock)} trace lines, {len(expected)} recorded entries, '
                  f'{len(damaged)} damaged by the logger race{": " if damaged else ""}{", ".join(damaged)}')
    print(f'TOTAL {files} MISMATCH {failed}')
    return 1 if failed or not files else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
