"""Hold stock's output of the bus replay probe (tests/klipper/serial_485_wrapper_replay.py) to the corpus's runs and mutants,
or with --diff ours' to stock's less c_helper's buffer dumps (NOISE), counted, held per item by presence; docs/building.md.
    python3 tests/harness/bus_replay_check.py <corpus.json> <stock probe output>
    python3 tests/harness/bus_replay_check.py --diff <stock probe output> <ours probe output>
Exit 0 when all hold, 1 when one does not, 2 when an input is unreadable or names an item twice.
"""
import difflib, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bus_corpus import DONE, FORMAT, NEXT, RESULT, TIMEOUT_MAX, TRY, hexbytes, line_kind
from run_records import Refused, read

C_HEX = '0x(?:0|[1-9a-f][0-9a-f]*)'  # as C's '0x%x' prints a number
DUMP = rf'buf\[(?:0|[1-9][0-9]*)\] = {C_HEX}|buf_len = {C_HEX}(?:, msglen = {C_HEX})?'
NOISE = re.compile(rf"  chelper ERROR b'(?:{DUMP})'".encode())
USAGE = ('usage: bus_replay_check.py <corpus.json> <stock probe output>\n'
         '       bus_replay_check.py --diff <stock probe output> <ours probe output>')


def text_of(path):
    return read(path).decode('utf-8', 'replace')


def outputs(text):
    """The probe's items by name: wire frames, log lines as [level, text], returns."""
    out, item = {}, None
    for line in text.split('\n'):
        if line.startswith('== '):
            item = out[line[3:]] = {'wire': [], 'log': [], 'returns': []}
        elif item is not None and line.startswith('  wire '):
            item['wire'].append(line[7:])
        elif item is not None and line.startswith('  log '):
            level, _, message = line[6:].partition(' ')
            item['log'].append([level, message])
        elif item is not None and line.startswith('  return '):
            item['returns'].append(line[9:].partition(' ')[2])
    return out


def split(lines):
    """Log lines as the module's try lines and its result lines, other lines left out."""
    tries, results = [], []
    for level, text in lines:
        kind = line_kind(level, text)
        if kind is not None:
            (results if kind[0] is RESULT else tries).append([level, text])
    return tries, results


def expected(run, n=None):
    """What stock must print for the first n requests of a run (all for None)."""
    reqs = run['requests'][:n]
    texts = run['texts']
    results = [texts[q['result']] for q in reqs]
    returns = []
    for level, text in results:
        kind = line_kind(level, text)
        returns.append(hexbytes(kind[1][1]).hex() if kind and kind[1][1] else 'None')
    return {'wire': run['wire'][:sum(len(q['reads']) for q in reqs)],
            'tries': [texts[i] for q in reqs for i in q['lines']], 'results': results, 'returns': returns}


def differs(want, got):
    """The first way an item's output departs from what its run recorded, or None."""
    if got is None:
        return 'no such item in the output'
    tries, results = split(got['log'])
    for part, have in (('wire', got['wire']), ('tries', tries), ('results', results), ('returns', got['returns'])):
        for k, (w, h) in enumerate(zip(want[part], have)):
            if w != h:
                return f'{part} {k}: printed {h}, the run {w}'
        if len(have) != len(want[part]):
            return f'{part}: {len(have)} printed, the run {len(want[part])}'
    return None


def unanswered(q):
    """The try lines of a request no try of which takes an answer, as (pattern, groups): get_response's five tries
    from retries = 4 with retries_en under TIMEOUT_MAX, else one, a retry notice after each try but the last."""
    data = ' '.join(hex(b) for b in bytes.fromhex(q['data']))
    out, retries = [], range(4, -1, -1) if q['retries_en'] and q['timeout'] < TIMEOUT_MAX else [0]
    for n in retries:
        out += [(TRY, (str(n), data)), (DONE, (data,))] + ([(NEXT, (str(n),))] if n else [])
    return out


def mutant_differs(m, run, got):
    """Why a mutant's output is not the one difference its changed last request makes, or None."""
    if got is None:
        return 'no such item in the output'
    n = m['prefix']
    head = expected(run, n - 1)
    tries, results = split(got['log'])
    have = {'wire': got['wire'], 'tries': tries, 'results': results, 'returns': got['returns']}
    for part, want in head.items():
        if have[part][:len(want)] != want:
            return f'{part}: the requests before the changed one do not print as their run'
    if len(have['returns']) != n or len(have['results']) != n:
        return f"{len(have['returns'])} returns and {len(have['results'])} results for {n} requests"
    q = m['requests'][-1]
    shapes = unanswered(q)
    count = sum(pattern is TRY for pattern, _ in shapes)
    last_wire = have['wire'][len(head['wire']):]
    if len(last_wire) != count:
        return f'the changed request on the wire {len(last_wire)} times, not {count}'
    if any(frame[2:-2] != q['data'] for frame in last_wire):
        return f"the changed request on the wire as {last_wire}, not as its data {q['data']}"
    printed = [(k[0], k[1].groups()) for t in have['tries'][len(head['tries']):] if (k := line_kind(*t))]
    if printed != shapes:
        return f'the changed request logged {printed}, not {count} unanswered tries'
    result = line_kind(*have['results'][-1])
    if result is None or result[1][1] is not None:
        return f"the changed request's result {have['results'][-1]}, not a timeout"
    if have['returns'][-1] != 'None':
        return f"the changed request returned {have['returns'][-1]}, not None"
    return None


def without_noise(path):
    """A probe output's lines as bytes, split at newlines only, less c_helper's buffer dumps; the dumps per item
    ('== <name>' opens one) and the line numbers of those before the first item. ValueError: an item named twice."""
    lines = read(path).split(b'\n')
    kept, items, strays, name = [], {}, [], None
    for number, line in enumerate(lines, 1):
        if not NOISE.fullmatch(line):
            kept.append(line)
            if line.startswith(b'== '):
                name = line[3:]
                if name in items:
                    raise ValueError(f'{path}: item {name!r} named twice')
                items[name] = 0
        elif name is None:
            strays.append(number)
        else:
            items[name] += 1
    return kept, items, strays


def diff(stock_path, ours_path):
    """Ours' output against stock's, less c_helper's buffer dumps: prints their counts, whether each item has them on
    both sides or neither, any before the first item, and every other difference."""
    try:
        stock, stock_items, stock_strays = without_noise(stock_path)
        ours, ours_items, ours_strays = without_noise(ours_path)
    except (Refused, ValueError) as e:
        print(f'unreadable: {e}', file=sys.stderr)
        return 2
    stock_dumps, ours_dumps = sum(stock_items.values()) + len(stock_strays), sum(ours_items.values()) + len(ours_strays)
    print(f"c_helper's buffer dumps left out: stock {stock_dumps}, ours {ours_dumps}")
    failed = 0
    for side, strays in (('stock', stock_strays), ('ours', ours_strays)):
        for number in strays:
            print(f'DIFFER {side} line {number}: a buffer dump before the first item')
            failed += 1
    for name in [n for n in stock_items if n in ours_items]:
        s, o, shown = stock_items[name], ours_items[name], name.decode('utf-8', 'backslashreplace')
        if s and not o:
            why = 'buffer dumps in stock, none in ours'
        elif o and not s:
            why = 'buffer dumps in ours, none in stock'
        else:
            print(f'ok     {shown}: ' + ('buffer dumps on both sides' if s else 'no buffer dumps'))
            continue
        print(f'DIFFER {shown}: {why}')
        failed += 1
    if stock == ours:
        print('ours equals stock on every other line')
    else:
        for line in difflib.diff_bytes(difflib.unified_diff, stock, ours, b'stock', b'ours', n=1, lineterm=b''):
            print(line.decode('utf-8', 'backslashreplace'))
        print('DIFFER: ours is not stock on the other lines')
        failed += 1
    return 1 if failed else 0


def main(argv):
    if argv[:1] == ['--diff'] and len(argv) == 3:
        return diff(argv[1], argv[2])
    if len(argv) != 2 or argv[0] == '--diff':
        print(USAGE, file=sys.stderr)
        return 2
    try:
        corpus = json.loads(text_of(argv[0]))
        if not isinstance(corpus, dict) or corpus.get('format') != FORMAT:
            raise ValueError(f'{argv[0]}: not a {FORMAT!r} corpus')
        runs = {r['run']: r for r in corpus['runs']}
        names = [r['run'] for r in corpus['runs']] + [m['name'] for m in corpus['mutants']]
        if len(set(names)) != len(names):
            raise ValueError(f'{argv[0]}: a run or mutant name used twice')
        checks = [(r['run'], lambda got, r=r: differs(expected(r), got)) for r in corpus['runs']]
        checks += [(m['name'], lambda got, m=m: mutant_differs(m, runs[m['of']], got)) for m in corpus['mutants']]
        for m in corpus['mutants']:
            last = m['requests'][-1]
            if (m['kind'] not in ('answer_dropped', 'command_changed', 'retries_enabled') or m['of'] not in runs
                    or not isinstance(m['prefix'], int) or m['prefix'] < 1 or not isinstance(last['data'], str)
                    or not isinstance(last['retries_en'], bool) or not isinstance(last['timeout'], (int, float))):
                raise ValueError(f"{argv[0]}: mutant {m['name']} of kind {m['kind']!r} of {m['of']!r}")
            bytes.fromhex(last['data'])
        printed = outputs(text_of(argv[1]))
    except (Refused, ValueError, RecursionError, KeyError, TypeError, IndexError) as e:
        print(f'unreadable: {type(e).__name__}: {e}', file=sys.stderr)
        return 2
    failed = 0
    for name, check in checks:
        why = check(printed.get(name))
        failed += why is not None
        print(f'ok     {name}' if why is None else f'DIFFER {name}: {why}')
    print(f"{len(corpus['runs'])} runs, {len(corpus['mutants'])} mutants: " + ('all hold' if not failed else f'{failed} fail'))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
