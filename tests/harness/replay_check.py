"""Hold stock's drive record of a replay corpus to what the recorded runs logged: the corpus's fidelity check.

    python3 tests/harness/replay_check.py <corpus.json> <stock drive.txt>
    python3 tests/harness/replay_check.py --flush-mutant <corpus.json> <stock drive.txt> <mutant drive.txt>

For each event of tests/harness/rack_corpus.py's corpus, the scenario's logging lines and gcode.respond_info calls in
tests/harness/drive.py's record, in order, must equal the event's expect_lines; its result must be a return value equal to
the event's expect_status where it has one, type for type (360 is not 360.0, a tuple not a list); and where the event
has expect_box_calls, the scripted box_action.check_flush_temp_and_extrude calls must carry the length, velocity[0],
index 0 or not (an int, not a bool), and max_temp_flush box's own lines in the run show; what else a call carries
(more velocity entries, more arguments) no run shows, and drive_diff.py holds ours' calls to stock's in full. Each
mutant, the event with one input changed, must return a value and fail that test, which shows the check sees the
inputs. drive_diff.py compares stock's record with ours; this compares stock's with the runs. One line per event and
mutant; exit 0 when all hold, 1 when one does not, 2 when an input is unreadable or names an event twice.
--flush-mutant holds the record of our rack with its flush testing box's check `if not ret:`
(tests/klipper/filament_rack_wrapper_replay_mutant.py) to the one difference that test makes: every scenario as stock's but
the FLUSH ones that make a box call (with an empty length list stock's loop runs no call and no test, so such a FLUSH
is held as stock's too), and each of those returning, its lines stock's cut where stock's closing 'save:' line comes,
its box calls stock's first one only, since the scripted call returns None and the changed test stops there. A FLUSH's
attribute diff and files are not held: the early stop skips the closing save, so they differ from stock's legitimately.
Its calls are held type for type; its other stub calls (box_state.clear_e_err, blow) and where its box call sits among
its lines are not: the gate script holds ours without the changed test to stock byte for byte (drive_diff.py) first,
so this rule shows only that the replay sees that test's outcome. An extra, repeated or missing scenario does not reach
it there either: drive.py prints each scenario of one scenario file once, and the main check runs on stock's first.
"""
import ast, json, math, re, sys

FORMAT = 'rack-replay-corpus 1'
CAP = 64 << 20  # bytes read of either input
LOG = re.compile(r'logging\.([A-Z]+): (.*)')
RESPOND = re.compile(r'''gcode\.respond_info\(('(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*")\) -> .*''')
BOX_CALL = re.compile(r'box_action\.check_flush_temp_and_extrude\((.*)\) -> .*')
RESULT = re.compile(r'  (=>|!!) (.*)')


def text_of(path):
    with open(path, 'rb') as f:
        data = f.read(CAP + 1)
    if len(data) > CAP:
        raise ValueError(f'{path}: over {CAP} bytes')
    return data.decode('utf-8', 'replace')


def call_args(text):
    """A stub call's arguments as drive.py printed them, read back as literals, or None."""
    try:
        call = ast.parse(f'f({text})', mode='eval').body
        if not isinstance(call, ast.Call):
            return None
        return ([ast.literal_eval(a) for a in call.args],
                {k.arg: ast.literal_eval(k.value) for k in call.keywords})
    except (ValueError, SyntaxError, TypeError, MemoryError, RecursionError):
        return None


def raw_sections(record):
    """drive.py's record by scenario name, each section's text as printed."""
    out = {}
    for part in re.split(r'(?m)^(?=== )', record):
        if part.startswith('== '):
            head, _, body = part.partition('\n')
            out[head[3:]] = body
    return out


def sections(record):
    """drive.py's record by scenario name: the logged lines in order, the box calls, and the result or None."""
    out = {}
    for name, body in raw_sections(record).items():
        logged, calls, result = [], [], None
        for line in body.split('\n'):
            if line in ('  -- attributes', '  -- files'):
                break
            item = line.lstrip(' ')
            if m := RESULT.fullmatch(line):
                result = (m[1], m[2])
            elif m := LOG.fullmatch(item):
                logged.append([m[1], m[2]])
            elif m := RESPOND.fullmatch(item):
                logged.append(['RESPOND', unquoted(m[1])])
            elif m := BOX_CALL.fullmatch(item):
                calls.append(call_args(m[1]))
        out[name] = (logged, calls, result)
    return out


def flush_mutant(corpus, stock_text, mutant_text):
    """Why the 'if not ret:' mutant's record is not the one difference that test makes from stock's, or None."""
    flush = {e['name'] for st in corpus['stages'] for e in [*st['events'], *st['mutants']] if e.get('kind') == 'flush'}
    stock_raw, mutant_raw = raw_sections(stock_text), raw_sections(mutant_text)
    stock, mutant = sections(stock_text), sections(mutant_text)
    if not flush:
        return 'the corpus has no FLUSH scenario'
    for name in stock_raw:
        if name not in mutant_raw:
            return f'{name}: missing'
        if name not in flush or not stock[name][1]:
            if mutant_raw[name] != stock_raw[name]:
                return f'{name}: differs where the changed test does not run'
            continue
        (got, calls, result), (want, want_calls, _) = mutant[name], stock[name]
        if result is None or result[0] != '=>':
            return f'{name}: raised or gave no return value: {result}'
        cut = len(got)
        if got != want[:cut] or cut >= len(want) or want[cut][0] != 'INFO' or not want[cut][1].startswith('save: '):
            return f"{name}: stops not where stock's closing save comes"
        if typed(calls) != typed(want_calls[:1]):
            return f"{name}: box calls {calls}, not stock's first one only"
    return None


def unquoted(literal):
    """A quoted string as drive.py's repr wrote it; one that does not read back stays as written, so it differs."""
    try:
        return ast.literal_eval(literal)
    except (ValueError, SyntaxError):
        return literal


def typed(value):
    """A value with its types kept, so a tuple is not a list and 360 is not 360.0."""
    if isinstance(value, dict):
        return ['dict', sorted([str(k), typed(v)] for k, v in value.items())]
    if isinstance(value, (list, tuple)):
        return [type(value).__name__, [typed(v) for v in value]]
    return [type(value).__name__, value]


def finite(value):
    """A number, not a bool, NaN or an infinity, and within a float's range."""
    if not isinstance(value, (int, float)) or isinstance(value, bool):
        return False
    try:
        return math.isfinite(value)
    except OverflowError:
        return False


def call_differs(want, got):
    """How a scripted check_flush_temp_and_extrude call departs from what box's lines show, or None."""
    if got is None:
        return 'arguments unreadable'
    args, kwargs = got
    if len(args) < 5 or not isinstance(args[4], list) or not args[4]:
        return f'arguments {args}'
    numbers = {'length': args[0], 'velocity': args[4][0], "box's length": want['length'],
               "box's velocity": want['velocity']}
    bad = [f'{k} {v!r}' for k, v in numbers.items() if not finite(v)]
    if bad:
        return 'no finite number: ' + ', '.join(bad)
    if abs(args[0] - want['length']) > 1e-6 or args[4][0] != want['velocity']:
        return f"length {args[0]}, velocity {args[4]}; box's lines {want['length']}, [{want['velocity']}]"
    index = args[1]
    if (not isinstance(index, int) or isinstance(index, bool) or (index == 0) != want['first']
            or kwargs.get('max_temp_flush') is not True):
        return f"index {args[1]}, max_temp_flush {kwargs.get('max_temp_flush')}; box's lines first {want['first']}"
    return None


def differs(event, section):
    """The first way the scenario's record departs from the event's expectations, or None."""
    if section is None:
        return 'no such scenario in the record'
    logged, calls, result = section
    for k, (want, got) in enumerate(zip(event['expect_lines'], logged)):
        if want != got:
            return f'line {k + 1}: logged {got}, the runs {want}'
    if len(logged) != len(event['expect_lines']):
        return f"{len(logged)} lines logged, the runs {len(event['expect_lines'])}"
    if result is None or result[0] != '=>':
        return f'no return value: {result}'
    if event['expect_status'] is not None:
        try:
            got = ast.literal_eval(result[1])
        except (ValueError, SyntaxError, TypeError, MemoryError, RecursionError):
            return f'return value unreadable: {result[1][:80]}'
        if typed(got) != typed(event['expect_status']):
            return f"status {got}, the runs {event['expect_status']}"
    if event['expect_box_calls'] is not None:
        if len(calls) != len(event['expect_box_calls']):
            return f"{len(calls)} box calls, box's lines {len(event['expect_box_calls'])}"
        for k, (want, got) in enumerate(zip(event['expect_box_calls'], calls)):
            if why := call_differs(want, got):
                return f'box call {k + 1}: {why}'
    return None


def main(argv):
    if argv[:1] == ['--flush-mutant'] and len(argv) == 4:
        try:
            corpus = json.loads(text_of(argv[1]))
            why = flush_mutant(corpus, text_of(argv[2]), text_of(argv[3]))
        except (OSError, ValueError, RecursionError, KeyError, TypeError, AttributeError) as e:
            print(f'unreadable: {type(e).__name__}: {e}', file=sys.stderr)
            return 2
        print(f"the 'if not ret:' mutant: {why or 'differs from stock only where its flush stops before the save'}")
        return 1 if why else 0
    if len(argv) != 2:
        print('usage: replay_check.py [--flush-mutant] <corpus.json> <stock drive.txt> [<mutant drive.txt>]',
              file=sys.stderr)
        return 2
    try:
        corpus = json.loads(text_of(argv[0]))
        if not isinstance(corpus, dict) or corpus.get('format') != FORMAT:
            raise ValueError(f'{argv[0]}: not a {FORMAT!r} corpus')
        listed = [e for stage in corpus['stages'] for e in stage['events']]
        events = {e['name']: {'expect_lines': list(e['expect_lines']), 'expect_status': e['expect_status'],
                              'expect_box_calls': e.get('expect_box_calls')} for e in listed}
        mutants = [(m['name'], m['of'], events[m['of']]) for stage in corpus['stages'] for m in stage['mutants']]
        names = [e['name'] for e in listed] + [m[0] for m in mutants]
        if len(set(names)) != len(names):
            raise ValueError(f'{argv[0]}: an event or mutant name used twice')
        record = sections(text_of(argv[1]))
    except (OSError, ValueError, RecursionError, KeyError, TypeError) as e:
        print(f'unreadable: {type(e).__name__}: {e}', file=sys.stderr)
        return 2
    failed = 0
    for name, event in events.items():
        why = differs(event, record.get(name))
        failed += why is not None
        print(f'ok     {name}' if why is None else f'DIFFER {name}: {why}')
    for name, of, event in mutants:
        section = record.get(name)
        returned = section is not None and section[2] is not None and section[2][0] == '=>'
        why = differs(event, section) if returned else None
        failed += why is None
        print(f'ok     {name}: {why}' if why else f'FAIL   {name}: missing, raised, or it holds as {of}')
    print(f'{len(events)} events, {len(mutants)} mutants: ' + ('all hold' if not failed else f'{failed} fail'))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
