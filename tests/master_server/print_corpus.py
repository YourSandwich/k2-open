"""Cut one stock print out of a master-server log into the print-core replay corpus (JSONL, version 1); build a replay
plan from a corpus, and compare a replay's records with it (print_replay.sh).
Events in log order: inbound Controller messages with the screen's field dump, sync replies, klippy requests (ids
masked) and reply deletes, klippy print-state lines, state and mode changes, print-core log lines per thread, frames the
managers receive from origin 20. The first line is a header with counts and the thread roles. Total on any input:
undecodable bytes are replaced, unparsable lines counted, JSON that does not parse is kept as text.
usage: python3 -I print_corpus.py LOG FIRST_LINE LAST_LINE FROM_TIME TO_TIME OUT.jsonl
       python3 -I print_corpus.py --plan CORPUS.jsonl KLIPPY.log DUMP_LINE PLAN.txt [--mutant reply|state]
       python3 -I print_corpus.py --compare CORPUS.jsonl OUT.tsv BOOT_FIRST BOOT_LAST [--mutant request]
       python3 -I print_corpus.py --selftest
DUMP_LINE: the klippy.log line '===== Config file =====' of the session's klippy start; BOOT_FIRST..BOOT_LAST: the
lines of the corpus record holding the session's ConfigAnl.c lines."""
import bisect
import collections
import configparser
import hashlib
import json
import re
import sys
import tempfile
from pathlib import Path

VERSION = 1
MAX_TEXT = 65536
LINE = re.compile(r'^\[\d{4}-\d\d-\d\d (\d\d:\d\d:\d\d\.\d+)\]-\[(DBG|INF|WRN|ERR)\]-\[([^\]]*)\]-'
                  r'\[([A-Za-z_]\w*\.(?:c|cpp)):(\d+)\] ?(.*)$')
CORE = {'Controller.c', 'ControllerFsm.c', 'AppModeIdle.c', 'AppModeSdPrint.c', 'AppModeAutoPrint.c', 'AppPrint.c',
        'AppFuncModule.c'}
MANAGERS = {'DisplayManager.c': 2570, 'AppManager.c': 1700, 'WebManager.c': 1707}
KLIPPY_NOISE = {3126, 3386}
PACKAGE = re.compile(r'package len = (\d+), origin (\d+), cmd (\d+), message len (\d+)')
SYNC = re.compile(r'CmdSyncRecv_t; mtype = (\d+), buf = (.*)', re.S)
FIELD = re.compile(r'Field "([^"]+)": \(([^)]*)\) ?(.*)')

UNIT_MIDNIGHT_US = 1577808000 * 1000000  # 2020-01-01 00:00 at UTC+8: the unit's epoch is its log time - 8 h
SKIP_IN = {6126}  # B's box retry: its 2-byte payload is int_v 0 or an empty bytes_v, and the field dump cannot tell
CHECKED = 'checked print file name = '
POPEN_CMD = {'AppPrint.c:3114': 'ai engine cmd = ', 'AppPrint.c:4111': 'capture cmd = '}
POPEN_RES = {'AppPrint.c:3126': 'ai engine res = ', 'AppPrint.c:4119': 'capture cmd, res = '}
START_ROLES = {0xeb564: 'controlManager', 0x9d454: 'controlFsm', 0x926e4: 'PrintReady', 0x97a74: 'StopReady'}
# controlFsm logs on its 10 ms poll (1238 lines in A): compared are mode enter/exit and the state and mode changes
ROLE_TAGS = {'controlManager': re.compile(r'.*'), 'PrintReady': re.compile(r'.*'),
             'controlFsm': re.compile(r'AppModeIdle\.c:\d+|AppModeSdPrint\.c:(299[5-9]|3141|3151|3157)|'
                                      r'AppPrint\.c:(158|182)'),
             'KlipperRecv': re.compile(r'AppPrint\.c:(158|182)')}
RECEIVERS = {'DisplayManager.c': 'Display', 'AppManager.c': 'App', 'WebManager.c': 'Web'}
OUT_FIELDS = {'REQ': 8, 'NOREPLY': 8, 'LOG': 6, 'SHELL': 6, 'FRAME': 9, 'KLIPPY': 6, 'WINDOW': 6, 'DONE': 6,
              'STUCK': 6, 'INJECTFAIL': 6, 'PLANERROR': 6, 'OVERFLOW': 6, 'CUT': 6}
UNLOGGED_FRAMES = {5009}  # no manager logs it: A, B and C hold none, the replay sends 188 to every manager in A5
PROBLEMS = ('STUCK', 'NOREPLY', 'INJECTFAIL', 'PLANERROR', 'OVERFLOW')
DUMP_START = '===== Config file ====='
DUMP_END = '======================='
SERIAL_BY_ID = re.compile(r'/dev/serial/by-id/[^\s,]+')
BOOT_TAGS = re.compile(r'ConfigAnl\.c:\d+|SysTransfer\.c:291')
# the replay ends at the first status wait: 0x90010's safe-Z loop polls virtual_sdcard.run_dis, which only klippy's
# live stream sets. Its other named gaps, each taken out only on the side that shows it:
CUT_TAG = 'AppModeSdPrint.c:609'
BED_STEADY = re.compile(r'(bed_steady_size|bed_steady_temp\[\d+\])=-?[\d.]+')  # both: live status values
OLD_FILE_TAGS = {'AppPrint.c:2631', 'AppPrint.c:2645', 'AppPrint.c:2648'}  # corpus: the unit's old timelapse file
# stock klippy's idle status as it sent it in the emulated printer; master-server reads none of its keys (no such
# string in its binary)
IDLE_STATUS = ('{"method":"process_status_update","params":{"eventtime":354091.9865492,"status":{"idle_timeout":'
               '{"printing_time":69.24733944801847},"system_stats":{"monotonic":354091.9865492}}}}')
INPUT_ERRORS = (OSError, ValueError, KeyError, TypeError, AttributeError, IndexError, RecursionError)


class PlanError(Exception):
    """The corpus does not determine a replay input, or its records do not fit together."""


def parse_json(text):
    try:
        return json.loads(text)
    except (ValueError, RecursionError):
        return None


def classify(file, num, text):
    """Return (kind, data) for a kept line, or None for a line the corpus does not need."""
    if file == 'Controller.c' and num == 1840:
        m = PACKAGE.search(text)
        return ('in_cmd', {'origin': int(m[2]), 'cmd': int(m[3]), 'len': int(m[4])}) if m else ('log', {})
    if (file, num) in (('Controller.c', 115), ('AppModeSdPrint.c', 71)):
        m = SYNC.match(text)
        return ('sync_reply', {'mtype': int(m[1]), 'json': parse_json(m[2]), 'text': m[2]}) if m else ('log', {})
    if file in CORE:
        if file == 'AppPrint.c' and num in (158, 182):
            m = re.search(r'= (-?\d+)', text)
            return ('mode' if num == 158 else 'state', {'value': int(m[1]) if m else None})
        return ('log', {})
    if file == 'PrintControl.c' and num == 2207:
        body = text.split('send klipper cmd = ', 1)[-1]
        etx = body.endswith('\x03')
        req = parse_json(body[:-1] if etx else body)
        if isinstance(req, dict):
            req.pop('id', None)
            return ('request', {'request': req, 'etx': etx})
        return ('request', {'etx': etx})
    if file == 'PrintControl.c' and num == 2100:
        return ('reply_delete', {})
    if file == 'GcodeCmdResAnl.c' and num not in KLIPPY_NOISE:
        return ('klippy', {})
    if file in ('PrintfManager.c',):
        return ('k8', {})
    if MANAGERS.get(file) == num:
        m = PACKAGE.search(text)
        if m and int(m[2]) == 20:
            return ('frame_rx', {'receiver': file, 'cmd': int(m[3]), 'len': int(m[4])})
        return None
    if file == 'SystemCmd.c':
        m = FIELD.search(text)
        return ('field', {'name': m[1], 'type': m[2], 'value': m[3]}) if m else None
    if file == 'DisplayManager.c' and text.startswith('dis set'):
        return ('screen', {})
    return None


def cut(lines, first, last, t_from, t_to):
    """Return the window's events, the counts per kind and skip reason, and each thread's source files.
    lines: iterable of (number, bytes)."""
    counts = collections.Counter()
    events = []
    roles = collections.defaultdict(set)
    current = None
    for number, raw in lines:
        if number < first or number > last:
            continue
        text = raw.decode('utf-8', 'replace').rstrip('\r\n')
        m = LINE.match(text)
        if not m:
            if current is not None and text:
                if len(current['text']) + len(text) + 1 <= MAX_TEXT:
                    current['text'] += '\n' + text
                else:
                    counts['truncated'] += 1
            elif text:
                counts['unattached'] += 1
            continue
        current = None
        t, level, thread, file, num, body = m[1], m[2], m[3], m[4], int(m[5]), m[6]
        if not (t_from <= t <= t_to):
            continue
        if len(body) > MAX_TEXT:
            body = body[:MAX_TEXT]
            counts['truncated'] += 1
        kind_data = classify(file, num, body)
        if kind_data is None:
            continue
        kind, data = kind_data
        event = {'line': number, 't': t, 'level': level, 'thread': thread, 'tag': f'{file}:{num}', 'kind': kind,
                 'text': body, **data}
        events.append(event)
        counts[kind] += 1
        roles[thread].add(file)
        current = event
    for e in events:
        if e['kind'] == 'sync_reply' and e['json'] is None and '\n' in e['text']:
            e['json'] = parse_json(e['text'])
    return events, counts, {t: sorted(f) for t, f in sorted(roles.items())}


def write(path, header, events):
    with open(path, 'w', encoding='utf-8') as f:
        f.write(json.dumps(header, sort_keys=True, ensure_ascii=False) + '\n')
        for e in events:
            f.write(json.dumps(e, sort_keys=True, ensure_ascii=False) + '\n')


def numbered(path):
    with open(path, 'rb') as f:
        yield from enumerate(f, 1)


def main(argv):
    log, first, last, t_from, t_to, out = argv
    first, last = int(first), int(last)
    events, counts, roles = cut(numbered(log), first, last, t_from, t_to)
    sha = hashlib.sha256(Path(log).read_bytes()).hexdigest()[:16]
    header = {'kind': 'header', 'version': VERSION, 'record': log, 'record_sha256_16': sha, 'lines': [first, last],
              'from': t_from, 'to': t_to, 'counts': dict(sorted(counts.items())), 'thread_roles': roles}
    write(out, header, events)
    print(json.dumps(header['counts'], sort_keys=True))
    return 0


def load(path):
    """Return a corpus's header and its events."""
    with open(path, encoding='utf-8') as f:
        rows = [json.loads(line) for line in f]
    if not rows or rows[0].get('kind') != 'header' or rows[0].get('version') != VERSION:
        raise PlanError(f'{path}: not a version {VERSION} corpus')
    return rows[0], rows[1:]


def tagged(lines, first, last, tags):
    """The log lines first..last whose tag matches tags, as (tag, text), continuation lines joined."""
    out, current = [], False
    for number, raw in lines:
        if number > last:
            break
        if number < first:
            continue
        text = raw.decode('utf-8', 'replace').rstrip('\r\n')
        m = LINE.match(text)
        if m:
            current = bool(tags.fullmatch(f'{m[4]}:{m[5]}'))
            if current:
                out.append([f'{m[4]}:{m[5]}', m[6]])
        elif current and text:
            out[-1][1] += '\n' + text
    return [(tag, text) for tag, text in out]


def boot_config(lines, first, last):
    """The session's boot as stock logged parsing klippy's config and the camera state, lines first..last."""
    return [(tag, norm(text)) for tag, text in tagged(lines, first, last, BOOT_TAGS)]


def camera_text(lines, before):
    """The camera service's message SysTransfer last handed 0x10f96c before line `before` (SysTransfer.c:628 logs it
    whole after an empty first line)."""
    found = tagged(lines, 1, before - 1, re.compile(r'SysTransfer\.c:628'))
    if not found:
        raise PlanError(f'no camera message logged before line {before}')
    return found[-1][1].lstrip('\n')


def record_lines(header):
    """The corpus record's lines, refused when the file changed since the cut."""
    path = header['record']
    data = Path(path).read_bytes()
    if hashlib.sha256(data).hexdigest()[:16] != header['record_sha256_16']:
        raise PlanError(f'{path} changed since the corpus was cut')
    return enumerate(data.splitlines(keepends=True), 1)


def epoch_us(t):
    hms, _, frac = t.partition('.')
    h, m, s = (int(x) for x in hms.split(':'))
    return UNIT_MIDNIGHT_US + ((h * 60 + m) * 60 + s) * 1000000 + int((frac + '000000')[:6])


def varint_len(v):
    v &= (1 << 64) - 1
    n = 1
    while v >= 0x80:
        v >>= 7
        n += 1
    return n


def roles(events):
    """Map each replayed role to its corpus thread: thread ids differ per boot. PrintReady runs the preparation's sync
    steps; KlipperRecv logs klippy's replies and makes the print-state changes the replay's driver stands in for."""
    def only(role, threads):
        if len(threads) != 1:
            raise PlanError(f'{role}: threads {sorted(threads)}')
        return next(iter(threads))
    ctl = only('controlManager', {e['thread'] for e in events if e['kind'] == 'in_cmd'})
    fsm = only('controlFsm', {e['thread'] for e in events if e['tag'].startswith('AppModeIdle.c:')})
    syncs = collections.Counter(e['thread'] for e in events
                                if e['kind'] == 'sync_reply' and e['thread'] not in (ctl, fsm))
    klippy = collections.Counter(e['thread'] for e in events if e['kind'] == 'klippy')
    if not syncs or not klippy:
        raise PlanError('no PrintReady or KlipperRecv thread')
    return {'controlManager': ctl, 'controlFsm': fsm, 'PrintReady': syncs.most_common(1)[0][0],
            'KlipperRecv': klippy.most_common(1)[0][0]}


def script(e):
    req = e.get('request')
    params = req.get('params') if isinstance(req, dict) else None
    s = params.get('script') if isinstance(params, dict) else None
    return s if isinstance(s, str) else ''


def expect_bytes(fields, name, data, e):
    f = fields.get(name)
    m = re.fullmatch(r'bytes, len=(\d+)', f['type']) if f else None
    if not m or int(m[1]) != len(data):
        raise PlanError(f"line {e['line']}: field {name} ({f and f['type']}) does not hold {len(data)} bytes")


def inbound(events, i, dump):
    """Return (payload kind, int_v, bytes) of inbound command events[i]; dump: the screen's field events before it.
    8500's string is the colour match GcodeCmdResAnl.c sends on as BOX_MODIFY_TN; 6000's path is the one Controller.c:1369
    checks. Every payload must pack to the length the log gives."""
    e, later = events[i], events[i + 1:]
    cmd, fields = e['cmd'], {f['name']: f for f in dump}
    if cmd == 8511:
        ints = [int(f['value']) for f in dump if f['type'] == 'int32']
        if len(ints) != 1:
            raise PlanError(f"line {e['line']}: 8511 needs one int32 field, the dump has {len(ints)}")
        kind, int_v, data = 'M', ints[0], b''
    elif cmd == 8500:
        s = next((script(x) for x in later if x['kind'] == 'request' and script(x).startswith('BOX_MODIFY_TN ')), None)
        if s is None:
            raise PlanError(f"line {e['line']}: no BOX_MODIFY_TN request after 8500")
        kind, int_v, data = 'G', -1, s[len('BOX_MODIFY_TN '):].encode() + b'\0'
        expect_bytes(fields, 'multiColorAutoMatch', data, e)
    elif cmd == 6000:
        path = next((x['text'][len(CHECKED):] for x in later
                     if x['tag'] == 'Controller.c:1369' and x['text'].startswith(CHECKED)), None)
        if path is None or 'int_v' not in fields:
            raise PlanError(f"line {e['line']}: 6000 without its int_v field or its checked file name")
        kind, int_v, data = 'M', int(fields['int_v']['value']), path.encode() + b'\0'
        expect_bytes(fields, 'bytes_v', data, e)
    elif cmd == 6010:
        kind, int_v, data = 'N', -1, b''
    else:
        raise PlanError(f"line {e['line']}: no payload rule for inbound cmd {cmd}")
    size = (1 + varint_len(int_v) if kind == 'M' and int_v >= 0 else 0) + (
        1 + varint_len(len(data)) + len(data) if data else 0)
    if size != e['len']:
        raise PlanError(f"line {e['line']}: cmd {cmd} packs to {size} bytes, the log gives {e['len']}")
    return kind, int_v, data


def popens(events):
    """(command, output) of each shell call print core logs with its result on the same thread. Each output gets a
    final newline (the log cannot show one); empty lines the cutter dropped stay dropped."""
    pairs, open_cmd = [], {}
    for e in events:
        tag, text = e['tag'], e['text']
        if tag in POPEN_CMD and text.startswith(POPEN_CMD[tag]):
            open_cmd[e['thread']] = len(pairs)
            pairs.append([text[len(POPEN_CMD[tag]):], None])
        elif tag in POPEN_RES and e['thread'] in open_cmd and text.startswith(POPEN_RES[tag]):
            rest = text[len(POPEN_RES[tag]):]
            rest = rest[1:] if rest.startswith('\n') else rest
            pairs[open_cmd.pop(e['thread'])][1] = rest + '\n' if rest else ''
    return [(c, o) for c, o in pairs if o is not None]


def config_result(lines, start):
    """klippy's configfile reply result from the config dump a klippy.log holds after line start. The dump is
    fileconfig.write() of the main config (stock klippy configfile.py log_config); read back with the parser
    configfile.py:273 uses, its sections and raw values are status_raw_config (:324-330). Serial by-id names are
    device-unique and masked."""
    text, inside = [], False
    for number, raw in lines:
        line = raw.decode('utf-8', 'replace').rstrip('\r\n')
        if number == start:
            if not line.endswith(DUMP_START):
                raise PlanError(f'klippy.log line {start} does not open a config dump')
            inside = True
        elif inside and line == DUMP_END:
            parser = configparser.RawConfigParser(strict=False, inline_comment_prefixes=(';', '#'))
            parser.read_string(SERIAL_BY_ID.sub('/dev/serial/by-id/masked', '\n'.join(text)))
            config = {s: dict(parser.items(s)) for s in parser.sections()}
            return {'status': {'configfile': {'config': config}}}
        elif inside:
            text.append(line)
    raise PlanError(f'no config dump from klippy.log line {start} to its end marker')


def session_boot(lines, before):
    """The session's start time (epoch us) and klippy's state and state_message per shakehands reply, in order, as
    the session logged them before line `before` from its master-server start (Main.c:159; a capture log holds
    several runs): GcodeCmdResAnl.c:3734 and :3745, each JSON-encoded for the reply."""
    pairs, state, start = [], None, None
    for number, raw in lines:
        if number >= before:
            break
        m = LINE.match(raw.decode('utf-8', 'replace').rstrip('\r\n'))
        if not m:
            continue
        tag, text = f'{m[4]}:{m[5]}', m[6]
        if tag == 'Main.c:159':
            pairs, state, start = [], None, epoch_us(m[1])
        elif tag == 'GcodeCmdResAnl.c:3734' and text.startswith('klipper state = '):
            state = text[len('klipper state = '):]
        elif tag == 'GcodeCmdResAnl.c:3745' and text.startswith('klipper state_message = ') and state is not None:
            pairs.append((json.dumps(state), json.dumps(text[len('klipper state_message = '):])))
            state = None
    if not pairs or start is None:
        raise PlanError(f'no session start or no klippy state logged before line {before}')
    return start, pairs


def plan(events, config, boot, camera, mutant=None):
    """Return the plan's lines for print_replay.c: CONFIG, the configfile result stock parses before its window;
    HANDSHAKE, the state the listener answers shakehands with (ready); STREAM, the recorded status chunk the quiet
    klippy sends on the driver's wait tick; CAMERA, the camera service's message (camera); IN, STATE and MODE steps,
    each behind its
    barrier (the requests and sync replies logged before it); REPLY per sync reply with its corpus time; POPEN pairs;
    END with the totals. The state changes replayed are KlipperRecv's; the others follow from the replay itself."""
    klippy = roles(events)['KlipperRecv']
    events = before_cut(events)
    req_lines = [e['line'] for e in events if e['kind'] == 'request']
    sync = [e for e in events if e['kind'] == 'sync_reply']
    sync_lines = [e['line'] for e in sync]
    steps, dump = [], []
    for i, e in enumerate(events):
        if e['kind'] == 'field':
            dump.append(e)
        elif e['kind'] == 'in_cmd':
            if e['origin'] != 20 and e['cmd'] not in SKIP_IN:
                kind, int_v, data = inbound(events, i, dump)
                steps.append([e, 'IN', f"{e['origin']} {e['cmd']} {kind} {int_v} {data.hex() or '-'}"])
            dump = []
        elif e['kind'] in ('state', 'mode') and e['thread'] == klippy:
            if e['value'] is None:
                raise PlanError(f"line {e['line']}: {e['kind']} change without a value")
            steps.append([e, e['kind'].upper(), str(e['value'])])
    if mutant == 'state':
        changes = [s for s in steps if s[1] != 'IN'][:2]
        if len(changes) < 2:
            raise PlanError('the state mutant needs two state or mode changes')
        changes[0][1:], changes[1][1:] = changes[1][1:], changes[0][1:]
    texts = [e['text'] for e in sync]
    if mutant == 'reply':
        if not texts:
            raise PlanError('the reply mutant needs a sync reply')
        texts[0] = '{ "id": 0, "error": { "message": "mutant" } }'
    lines = [f"CONFIG {json.dumps(config, separators=(',', ':'), ensure_ascii=False).encode().hex()}"]
    lines += [f'START {boot[0]}'] + [f'HANDSHAKE {s.encode().hex()} {m.encode().hex()}' for s, m in boot[1]]
    lines += [f'STREAM {IDLE_STATUS.encode().hex()}', f'CAMERA {camera.encode().hex()}']
    lines += [f"{kind} {e['line']} {epoch_us(e['t'])} {bisect.bisect_left(req_lines, e['line'])} "
              f"{bisect.bisect_left(sync_lines, e['line'])} {rest}" for e, kind, rest in steps]
    lines += [f"REPLY {e['mtype']} {epoch_us(e['t'])} {t.encode().hex() or '-'}" for e, t in zip(sync, texts)]
    lines += [f"POPEN {c.encode().hex() or '-'} {o.encode().hex() or '-'}" for c, o in popens(events)]
    lines.append(f'CUT {CUT_TAG.encode().hex()}')
    lines.append(f'END {len(req_lines)} {len(sync_lines)}')
    return lines


def before_cut(events):
    """The events up to and with the first CUT_TAG line; all of them when the record has none."""
    cut = next((i for i, e in enumerate(events) if e['tag'] == CUT_TAG), len(events) - 1)
    return events[:cut + 1]


def parse_out(lines):
    """Return print_replay.c's records as (fields, text) and the count of malformed lines. lines: bytes."""
    rows, bad = [], 0
    for raw in lines:
        fields = raw.decode('utf-8', 'replace').rstrip('\n').split('\t')
        if len(fields) != OUT_FIELDS.get(fields[0]):
            bad += 1
            continue
        try:
            text = b'' if fields[-1] == '-' else bytes.fromhex(fields[-1])
        except ValueError:
            bad += 1
            continue
        rows.append((fields, text.decode('utf-8', 'replace')))
    return rows, bad


def norm(text):
    return '\n'.join(line for line in text.split('\n') if line)


def log_text(e):
    """The logged text; a sync reply event keeps only its buffer (cut())."""
    if e['kind'] == 'sync_reply':
        return f"CmdSyncRecv_t; mtype = {e['mtype']}, buf = {e['text']}"
    return e['text']


def replay_role(thread):
    """A replay thread's role from its start routine; the driver ('replay') makes KlipperRecv's state changes."""
    if thread == 'replay':
        return 'KlipperRecv'
    try:
        return START_ROLES.get(int(thread, 16), thread)
    except ValueError:
        return thread


def request_key(e):
    req = e.get('request')
    if not isinstance(req, dict):
        return ('<unparsed>', e['text'], ())
    return (req.get('method'), req.get('params'), tuple(sorted(set(req) - {'method', 'params'})))


def compare(events, rows, bad, boot, mutant=None):
    """Return (check, ok, detail) per check: the run's end, the boot config parse against the session's own (boot),
    the requests in order, each role's core log lines, the log levels, the frames per receiving manager; then one
    informational line."""
    problems = [f for f, _ in rows if f[0] in PROBLEMS]
    done = [f for f, _ in rows if f[0] == 'DONE']
    window = next((i for i, (f, _) in enumerate(rows) if f[0] == 'WINDOW'), None)
    boot_rows, rows = (rows, []) if window is None else (rows[:window], rows[window + 1:])
    cut = next((i for i, (f, _) in enumerate(rows) if f[0] == 'CUT'), None)
    rows = rows[:cut] if cut is not None else rows
    cut_due = any(e['tag'] == CUT_TAG for e in events)
    role_of = {t: r for r, t in roles(events).items()}
    events = before_cut(events)
    if mutant == 'request':
        first = next((i for i, (f, _) in enumerate(rows) if f[0] == 'REQ'), None)
        if first is not None:
            del rows[first]
    by_kind = collections.defaultdict(list)
    for f, text in rows:
        by_kind[f[0]].append((f, text))
    results = []

    def check(name, corpus, replay, verdict=True):
        i = next((i for i, (c, r) in enumerate(zip(corpus, replay)) if c != r), min(len(corpus), len(replay)))
        at = [repr(s[i])[:400] if i < len(s) else 'end' for s in (corpus, replay)]
        same = corpus == replay
        results.append((name, same or not verdict, f'{len(corpus)} items' if same else
                        f'first difference at {i} of {len(corpus)}/{len(replay)}: corpus {at[0]} | replay {at[1]}'))

    results.append(('end', window is not None and (cut is not None or not cut_due) and len(done) == 1 and
                    done[0][4] == 'ok' and not problems and bad == 0,
                    f"WINDOW {'found' if window is not None else 'missing'}, CUT "
                    f"{'found' if cut is not None else 'due, missing' if cut_due else 'not due'}, DONE "
                    f"{done[0][3:5] if done else 'missing'}, {len(problems)} problem records {problems[:3]}, "
                    f"{bad} malformed lines"))
    check('boot config', boot, [(tag, norm(text)) for tag, text in
                                ((f[4].rsplit('/', 1)[-1], text) for f, text in boot_rows
                                 if f[0] == 'LOG' and f[2] == 'replay')
                                if BOOT_TAGS.fullmatch(tag)])
    replay_req = []
    for f, text in by_kind['REQ']:
        params = parse_json(text)
        replay_req.append((f[6], params if params is not None or text == 'null' else text, ()))
    check('requests', [request_key(e) for e in events if e['kind'] == 'request'], replay_req)
    corpus_logs, replay_logs = collections.defaultdict(list), collections.defaultdict(list)
    for e in events:
        r = role_of.get(e['thread'])
        if r and e['tag'].split(':')[0] in CORE and ROLE_TAGS[r].fullmatch(e['tag']) and e['tag'] not in OLD_FILE_TAGS:
            corpus_logs[r].append((e['level'], e['tag'], BED_STEADY.sub(r'\1=*', norm(log_text(e)))))
    unmatched = collections.Counter()
    for f, text in by_kind['LOG']:
        r, tag = replay_role(f[2]), f[4].rsplit('/', 1)[-1]
        if r in ROLE_TAGS and tag.split(':')[0] in CORE and ROLE_TAGS[r].fullmatch(tag):
            replay_logs[r].append((f[3], tag, BED_STEADY.sub(r'\1=*', norm(text))))
        else:
            unmatched[r] += 1
    levels = set()
    for r in ROLE_TAGS:
        c, p = corpus_logs[r], replay_logs[r]
        check(f'log {r}', [x[1:] for x in c], [x[1:] for x in p])
        levels |= {(x[0], y[0]) for x, y in zip(c, p) if x[1:] == y[1:]}
    one_to_one = len({a for a, _ in levels}) == len(levels) == len({b for _, b in levels})
    results.append(('log levels', one_to_one, ' '.join(f'{a}={b}' for a, b in sorted(levels))))
    corpus_frames = {name: [] for name in RECEIVERS.values()}
    for e in events:
        if e['kind'] == 'frame_rx' and e['cmd'] not in UNLOGGED_FRAMES:
            corpus_frames[RECEIVERS[e['receiver']]].append((e['cmd'], e['len']))
    replay_frames = collections.defaultdict(list)
    for f, _ in by_kind['FRAME']:
        if f[4] == '20' and int(f[5]) not in UNLOGGED_FRAMES:
            replay_frames[f[3]].append((int(f[5]), int(f[6])))
    # not a verdict here: the screen frames follow klippy's replies to async requests, which the replay does not give
    for name, frames in corpus_frames.items():
        check(f'frames {name} (info)', frames, replay_frames.pop(name, []), verdict=False)
    results.append(('info', True, f"shell calls {len(by_kind['SHELL'])}, bytes written to klippy's socket directly "
                    f"{sum(len(text) for _, text in by_kind['KLIPPY'])}, frames to other managers "
                    f"{ {k: len(v) for k, v in sorted(replay_frames.items())} }, other log lines {dict(unmatched)}"))
    return results


def tool(args):
    mode, corpus, a, b, c = args[:5]
    mutant = args[6] if len(args) == 7 else None
    if mutant not in ({None, 'reply', 'state'} if mode == '--plan' else {None, 'request'}):
        print(__doc__, file=sys.stderr)
        return 2
    try:
        header, events = load(corpus)
        if mode == '--plan':
            record, first = list(record_lines(header)), events[0]['line'] if events else 0
            boot = session_boot(record, first)
            lines = plan(events, config_result(numbered(a), int(b)), boot, camera_text(record, first), mutant)
            Path(c).write_text('\n'.join(lines) + '\n', encoding='ascii')
            print(f'plan: {len(lines)} lines')
            return 0
        with open(a, 'rb') as f:
            rows, bad = parse_out(f)
        results = compare(events, rows, bad, boot_config(record_lines(header), int(b), int(c)), mutant)
    except (PlanError, *INPUT_ERRORS) as exc:
        print(f'{mode[2:]}: {type(exc).__name__}: {exc}', file=sys.stderr)
        return 2
    for name, ok, detail in results:
        print(f"{'ok' if ok else 'FAIL'} {name}: {detail}")
    return 0 if all(ok for _, ok, _ in results) else 1


SELF_LOG = [
    b'[2020-01-01 08:00:00.000000000]-[INF]-[9]-[SystemCmd.c:50] Field "enableCFS": (int32) 1\n',
    b'[2020-01-01 08:00:00.100000000]-[INF]-[10]-[Controller.c:1840] package len = 18, origin 18, cmd 8511, message len 2\n',
    b'[2020-01-01 08:00:00.150000000]-[INF]-[9]-[SystemCmd.c:50] Field "multiColorAutoMatch": (bytes, len=9) \n',
    b'[2020-01-01 08:00:00.200000000]-[INF]-[10]-[Controller.c:1840] package len = 27, origin 18, cmd 8500, message len 11\n',
    b'[2020-01-01 08:00:00.300000000]-[DBG]-[14]-[PrintControl.c:2207] send klipper cmd = {"id":1,"method":"gcode/script","params":{"script":"BOX_MODIFY_TN T1A=T1C "}}\x03\n',
    b'[2020-01-01 08:00:00.350000000]-[INF]-[9]-[SystemCmd.c:50] Field "int_v": (int32) 0\n',
    b'[2020-01-01 08:00:00.360000000]-[INF]-[9]-[SystemCmd.c:50] Field "bytes_v": (bytes, len=11) \n',
    b'[2020-01-01 08:00:00.400000000]-[INF]-[10]-[Controller.c:1840] package len = 31, origin 18, cmd 6000, message len 15\n',
    b'[2020-01-01 08:00:00.410000000]-[INF]-[10]-[Controller.c:1369] checked print file name = /mnt/a.gco\n',
    b'[2020-01-01 08:00:00.500000000]-[DBG]-[14]-[PrintControl.c:2207] send klipper cmd = {"id":2,"method":"filament_conflict_check","params":{}}\x03\n',
    b'[2020-01-01 08:00:01.000000000]-[INF]-[10]-[Controller.c:115] CmdSyncRecv_t; mtype = 5003, buf = { "id": 2, "result": { } }\n',
    b'[2020-01-01 08:00:01.100000000]-[INF]-[11]-[AppModeIdle.c:45] idle exit\n',
    b'[2020-01-01 08:00:01.200000000]-[INF]-[12]-[AppPrint.c:3114] ai engine cmd = ai_engine 0 4\n',
    b'[2020-01-01 08:00:01.300000000]-[INF]-[12]-[AppPrint.c:3126] ai engine res = \n',
    b'cam_type=0\n',
    b'[2020-01-01 08:00:01.400000000]-[DBG]-[14]-[PrintControl.c:2207] send klipper cmd = {"id":3,"method":"gcode/script","params":{"script":"G28"}}\x03\n',
    b'[2020-01-01 08:00:02.000000000]-[INF]-[12]-[AppModeSdPrint.c:71] CmdSyncRecv_t; mtype = 5002, buf = { "id": 3, "result": { } }\n',
    b'[2020-01-01 08:00:03.000000000]-[INF]-[13]-[GcodeCmdResAnl.c:100] print_stats complete\n',
    b'[2020-01-01 08:00:03.100000000]-[INF]-[13]-[AppPrint.c:158] user change dev mode = 0\n',
    b'[2020-01-01 08:00:03.100000100]-[INF]-[13]-[AppPrint.c:182] user change dev state = 3\n',
    b'[2020-01-01 08:00:04.000000000]-[INF]-[10]-[Controller.c:1840] package len = 16, origin 18, cmd 6010, message len 0\n',
    b'[2020-01-01 08:00:04.100000000]-[INF]-[11]-[AppModeSdPrint.c:3141] sdprint exit\n',
    b'[2020-01-01 08:00:04.200000000]-[INF]-[11]-[AppPrint.c:1665] fsm poll\n',
    b'[2020-01-01 08:00:04.300000000]-[INF]-[9]-[DisplayManager.c:2570] package len = 18, origin 20, cmd 8512, message len 2\n',
    b'[2020-01-01 08:00:04.400000000]-[INF]-[10]-[AppPrint.c:2631] delete old delay image h264 file\n',
    b'[2020-01-01 08:00:04.500000000]-[INF]-[12]-[AppPrint.c:2950] withSelfTest=0, bed_steady_size=4, bed_steady_temp[0]=29\n',
]


def self_out(drop_log=None):
    """A replay record that matches SELF_LOG; drop_log names a LOG text to leave out."""
    def row(kind, thread, a, b, text):
        return f"{kind}\t0\t{thread}\t{a}\t{b}\t{text.encode().hex() or '-'}\n".encode()
    ctl, fsm, ready = '0xeb564', '0x9d454', '0x926e4'
    logs = [(ctl, 'Control/Controller.c:1840', 'package len = 18, origin 18, cmd 8511, message len 2'),
            (ctl, 'Control/Controller.c:1840', 'package len = 27, origin 18, cmd 8500, message len 11'),
            (ctl, 'Control/Controller.c:1840', 'package len = 31, origin 18, cmd 6000, message len 15'),
            (ctl, 'Control/Controller.c:1369', 'checked print file name = /mnt/a.gco\n'),
            (ctl, 'Control/Controller.c:115', 'CmdSyncRecv_t; mtype = 5003, buf = { "id": 2, "result": { } }'),
            (fsm, 'Control/AppModeIdle.c:45', 'idle exit'),
            (ready, 'Control/AppPrint.c:3114', 'ai engine cmd = ai_engine 0 4\n'),
            (ready, 'Control/AppPrint.c:3126', 'ai engine res = \ncam_type=0\n\n'),
            (ready, 'Control/AppModeSdPrint.c:71', 'CmdSyncRecv_t; mtype = 5002, buf = { "id": 3, "result": { } }'),
            ('replay', 'Control/AppPrint.c:158', 'user change dev mode = 0'),
            ('replay', 'Control/AppPrint.c:182', 'user change dev state = 3'),
            (ctl, 'Control/Controller.c:1840', 'package len = 16, origin 18, cmd 6010, message len 0'),
            (fsm, 'Control/AppModeSdPrint.c:3141', 'sdprint exit'),
            (ready, 'Control/AppPrint.c:2950', 'withSelfTest=0, bed_steady_size=0, bed_steady_temp[0]=0'),
            (fsm, 'Control/AppPrint.c:1665', 'fsm poll'),
            (fsm, 'Control/AppPrint.c:1665', 'fsm poll')]
    out = [row('LOG', 'replay', '1', 'Base/KlipperConfig/ConfigAnl.c:113', 'updata sdcard path = /mnt\n'),
           row('REQ', fsm, '0xa0000', '-1\t20\tshakehands', '{}'), row('WINDOW', 'replay', '-', '-', ''),
           row('REQ', ctl, '0xa0000', '-1\t18\tgcode/script', '{"script":"BOX_MODIFY_TN T1A=T1C "}'),
           row('REQ', ctl, '0xa0000', '5003\t20\tfilament_conflict_check', '{}'),
           row('REQ', ready, '0xa0000', '5002\t20\tgcode/script', '{"script":"G28"}')]
    out += [row('LOG', t, '1', loc, text) for t, loc, text in logs if text != drop_log]
    out += [row('FRAME', ctl, 'Display', '20\t8512\t2\t18', ''), row('FRAME', ctl, 'Upgrade', '20\t9\t0\t16', ''),
            row('FRAME', ctl, 'Display', '20\t5009\t0\t16', ''),
            row('SHELL', ready, 'popen', '-', 'ai_engine 0 4'), row('DONE', 'replay', 'requests 3 sync 2', 'ok', ''),
            b'garbage line\n']
    return out


def selftest():
    """The cutter on its edge cases (a continuation line, undecodable bytes, unparsable JSON, a line outside the
    window, a non-log line before the first event, origin 20 and 56 frames, a masked request id); then the plan and
    the compare on SELF_LOG, each with its mutants."""
    log = [
        b'garbage before any event\n',
        b'[2020-01-01 08:00:00.000000001]-[INF]-[3801]-[Controller.c:1840] package len = 18, origin 18, cmd 8511, message len 2\n',
        b'[2020-01-01 08:00:00.100000000]-[INF]-[3801]-[Controller.c:115] CmdSyncRecv_t; mtype = 5003, buf = { "id": 1, "result": {} }\n',
        b'[2020-01-01 08:00:00.200000000]-[INF]-[4069]-[AppModeSdPrint.c:71] CmdSyncRecv_t; mtype = 5002, buf = {broken\n',
        b'[2020-01-01 08:00:00.300000000]-[DBG]-[4068]-[PrintControl.c:2207] send klipper cmd = {"id":7,"method":"gcode/script","params":{"script":"G28 Z"}}\x03\n',
        b'[2020-01-01 08:00:00.400000000]-[INF]-[4069]-[AppPrint.c:3126] ai engine res = \n',
        b'continued \xff line\n',
        b'[2020-01-01 08:00:00.500000000]-[INF]-[3793]-[DisplayManager.c:2570] package len = 18, origin 20, cmd 8512, message len 2\n',
        b'[2020-01-01 08:00:00.600000000]-[INF]-[3793]-[DisplayManager.c:2570] package len = 80, origin 56, cmd 200, message len 64\n',
        b'[2020-01-01 08:00:00.700000000]-[INF]-[4064]-[AppPrint.c:182] user change dev state = 2\n',
        b'[2020-01-01 09:00:00.000000000]-[INF]-[4069]-[AppPrint.c:182] user change dev state = 0\n',
    ]
    events, counts, roles_ = cut(enumerate(log, 1), 1, len(log), '08:00:00', '08:59:59')
    ev = events + [{}] * 8
    checks = {
        'kinds': [e['kind'] for e in events] == ['in_cmd', 'sync_reply', 'sync_reply', 'request', 'log', 'frame_rx',
                                                 'state'],
        'unattached': counts['unattached'] == 1,
        'continuation': ev[4].get('text') == 'ai engine res = \ncontinued \ufffd line',
        'bad_json_kept': ev[2].get('json', 0) is None and ev[2].get('text') == '{broken',
        'id_masked': ev[3].get('request') == {'method': 'gcode/script', 'params': {'script': 'G28 Z'}},
        'etx_stripped': ev[3].get('etx') is True and str(ev[3].get('text')).endswith('\x03'),
        'origin_filter': ev[5].get('cmd') == 8512,
        'window': all(e['t'] < '09' for e in events),
        'roles': roles_.get('4069') == ['AppModeSdPrint.c', 'AppPrint.c'],
    }
    with tempfile.TemporaryDirectory(dir=Path.home() / 'cache') as d:
        p = Path(d) / 'a.jsonl'
        write(p, {'kind': 'header', 'version': VERSION}, events)
        first_bytes = p.read_bytes()
        write(p, {'kind': 'header', 'version': VERSION}, events)
        checks['byte_stable'] = p.read_bytes() == first_bytes
    dump = [b'[INFO] 2020-01-01 08:00:44,413 [root] [klippy:set_rollover_info:294] ===== Config file =====\n',
            b'[mcu]\n', b'serial = /dev/serial/by-id/usb-Klipper_x-if00\n', b'\n', b'[gcode_macro X]\n', b'gcode = \n',
            b'\tG28\n', b'\tM400\n', b'Description = demo\n', b'\n', b'[virtual_sdcard]\n', b'path = /mnt\n',
            b'=======================\n', b'[mcu]\n', b'serial = after the dump\n']
    config = config_result(enumerate(dump, 1), 1)
    checks['config_dump'] = config == {'status': {'configfile': {'config': {
        'mcu': {'serial': '/dev/serial/by-id/masked'}, 'gcode_macro X': {'gcode': '\nG28\nM400', 'description': 'demo'},
        'virtual_sdcard': {'path': '/mnt'}}}}} and list(config['status']['configfile']['config'])[1] == 'gcode_macro X'
    try:
        config_result(enumerate(dump, 1), 2)
        checks['dump_start_refused'] = False
    except PlanError:
        checks['dump_start_refused'] = True
    boot_log = [b'[2020-01-01 08:00:38.8]-[INF]-[3804]-[SysTransfer.c:628] \n', b'{\n', b'\t"cameras": {\n',
                b'\t\t"camera_main": {"online": 1}\n', b'\t}\n', b'}\n',
                b'[2020-01-01 08:00:38.9]-[INF]-[3804]-[SysTransfer.c:291] camera_main online = 1\n',
                b'[2020-01-01 08:00:55.0]-[INF]-[4067]-[ConfigAnl.c:113] updata sdcard path = /mnt\n',
                b'[2020-01-01 08:00:55.1]-[INF]-[4067]-[ConfigAnl.c:69] gcode macro = \n', b'G28\n', b'\n',
                b'[2020-01-01 08:00:55.2]-[INF]-[4067]-[GcodeCmdResAnl.c:1] other\n', b'not attached\n',
                b'[2020-01-01 08:00:55.3]-[INF]-[4067]-[ConfigAnl.c:131] outside the range\n']
    boot = boot_config(enumerate(boot_log, 1), 1, 12)
    checks['boot_lines'] = boot == [('SysTransfer.c:291', 'camera_main online = 1'),
                                    ('ConfigAnl.c:113', 'updata sdcard path = /mnt'),
                                    ('ConfigAnl.c:69', 'gcode macro = \nG28')]
    camera = camera_text(enumerate(boot_log, 1), 7)
    checks['camera_text'] = json.loads(camera) == {'cameras': {'camera_main': {'online': 1}}} and \
        camera.startswith('{\n\t"cameras"')
    boot = boot[1:2]
    shake_log = [b'[2020-01-01 08:00:20.0]-[INF]-[4067]-[GcodeCmdResAnl.c:3734] klipper state = shutdown\n',
                 b'[2020-01-01 08:00:20.1]-[INF]-[4067]-[GcodeCmdResAnl.c:3745] klipper state_message = earlier run\n',
                 b'[2020-01-01 08:00:32.8]-[INF]-[main_thread]-[Main.c:159] master-server start\n',
                 b'[2020-01-01 08:00:55.1]-[INF]-[4067]-[GcodeCmdResAnl.c:3734] klipper state = startup\n',
                 b'[2020-01-01 08:00:55.2]-[INF]-[4067]-[GcodeCmdResAnl.c:3745] klipper state_message = {"msg":"not"}\n',
                 b'[2020-01-01 08:00:58.0]-[INF]-[3801]-[Controller.c:1840] package len = 18, origin 20, cmd 6022, message len 2\n',
                 b'[2020-01-01 08:00:58.1]-[INF]-[4067]-[GcodeCmdResAnl.c:3734] klipper state = ready\n',
                 b'[2020-01-01 08:00:58.2]-[INF]-[4067]-[GcodeCmdResAnl.c:3745] klipper state_message = Printer is ready\n',
                 b'[2020-01-01 08:00:58.5]-[INF]-[4067]-[GcodeCmdResAnl.c:3788] klipper ready\n',
                 b'[2020-01-01 08:00:58.6]-[INF]-[3801]-[Controller.c:1840] package len = 18, origin 22, cmd 6022, message len 2\n',
                 b'[2020-01-01 08:00:58.7]-[INF]-[3801]-[Controller.c:1840] package len = 18, origin 20, cmd 6022, message len 2\n',
                 b'[2020-01-01 08:06:04.8]-[INF]-[3801]-[Controller.c:1840] package len = 18, origin 18, cmd 8511, message len 2\n']
    ready = session_boot(enumerate(shake_log, 1), 12)
    checks['session_boot'] = ready[0] == epoch_us('08:00:32.8') and ready[1] == [('"startup"', '"{\\"msg\\":\\"not\\"}"'), ('"ready"', '"Printer is ready"')]
    events = cut(enumerate(SELF_LOG, 1), 1, len(SELF_LOG), '08:00:00', '08:59:59')[0]
    t0 = 1577836800000000
    reply1, reply2 = ('{ "id": %d, "result": { } }' % i for i in (2, 3))
    lines = plan(events, config, ready, camera)[6:]
    checks['plan_config'] = plan(events, config, ready, camera)[:6] == [
        'CONFIG ' + json.dumps(config, separators=(',', ':')).encode().hex(), f'START {ready[0]}',
        'HANDSHAKE ' + b'"startup"'.hex() + ' ' + '"{\\"msg\\":\\"not\\"}"'.encode().hex(),
        'HANDSHAKE ' + b'"ready"'.hex() + ' ' + b'"Printer is ready"'.hex(),
        'STREAM ' + IDLE_STATUS.encode().hex(), 'CAMERA ' + camera.encode().hex()] and \
        json.loads(IDLE_STATUS)['method'] == 'process_status_update'
    checks['unit_epoch'] = epoch_us('08:06:05.000000000') == 1577837165000000
    checks['plan'] = lines == [
        f'IN 2 {t0 + 100000} 0 0 18 8511 M 1 -',
        f'IN 4 {t0 + 200000} 0 0 18 8500 G -1 5431413d5431432000',
        f'IN 8 {t0 + 400000} 1 0 18 6000 M 0 2f6d6e742f612e67636f00',
        f'MODE 19 {t0 + 3100000} 3 2 0',
        f'STATE 20 {t0 + 3100000} 3 2 3',
        f'IN 21 {t0 + 4000000} 3 2 18 6010 N -1 -',
        f'REPLY 5003 {t0 + 1000000} {reply1.encode().hex()}',
        f'REPLY 5002 {t0 + 2000000} {reply2.encode().hex()}',
        f"POPEN {b'ai_engine 0 4'.hex()} {b'cam_type=0'.hex()}0a",
        f'CUT {CUT_TAG.encode().hex()}', 'END 3 2']
    mutated = plan(events, config, ready, camera, 'state')[6:]
    checks['mutant_state'] = mutated[3:5] == [f'STATE 19 {t0 + 3100000} 3 2 3', f'MODE 20 {t0 + 3100000} 3 2 0']
    mutated = plan(events, config, ready, camera, 'reply')[6:]
    checks['mutant_reply'] = mutated[6] != lines[6] and mutated[7] == lines[7]
    wrong = [dict(e, len=12) if e['line'] == 4 else e for e in events]
    try:
        plan(wrong, config, ready, camera)
        checks['size_refused'] = False
    except PlanError:
        checks['size_refused'] = True
    rows, bad = parse_out(self_out())
    results = compare(events, rows, bad, boot)
    by_name = {name: ok for name, ok, _ in results}
    checks['compare_end_counts_garbage'] = by_name['end'] is False and bad == 1
    rows, bad = parse_out(self_out()[:-1])
    results = compare(events, rows, bad, boot)
    checks['compare_all_ok'] = all(ok for _, ok, _ in results) and len(results) == 12
    rows, bad = parse_out(self_out()[:-1])
    checks['boot_mismatch'] = {n: ok for n, ok, _ in compare(events, rows, bad, boot + boot)}['boot config'] is False
    rows, bad = parse_out([r for r in self_out()[:-1] if not r.startswith(b'WINDOW')])
    checks['window_missing'] = {n: ok for n, ok, _ in compare(events, rows, bad, boot)}['end'] is False
    rows, bad = parse_out(self_out()[:-1])
    checks['mutant_request'] = {n: ok for n, ok, _ in compare(events, rows, bad, boot, 'request')}['requests'] is False
    rows, bad = parse_out(self_out('idle exit')[:-1])
    checks['dropped_log'] = {n: ok for n, ok, _ in compare(events, rows, bad, boot)}['log controlFsm'] is False
    rows, bad = parse_out([r.replace(b'LOG\t0\treplay\t1', b'LOG\t0\treplay\t2') for r in self_out()[:-1]])
    checks['levels_one_to_one'] = {n: ok for n, ok, _ in compare(events, rows, bad, boot)}['log levels'] is False
    for name, ok in checks.items():
        print(('ok ' if ok else 'FAIL ') + name)
    return 0 if all(checks.values()) else 1


if __name__ == '__main__':
    args = sys.argv[1:]
    if args == ['--selftest']:
        sys.exit(selftest())
    if args[:1] in (['--plan'], ['--compare']) and (len(args) == 5 or len(args) == 7 and args[5] == '--mutant'):
        sys.exit(tool(args))
    if len(args) != 6:
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    sys.exit(main(args))
