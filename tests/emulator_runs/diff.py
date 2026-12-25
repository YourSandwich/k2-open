"""Diff two userland runs (start.sh under tests/emulator's API mode) on what the services exchanged with klippy and what
they kept, with wall-clock values masked and wall-clock counts reported. Two scripted-G-code runs (gcode/start.sh) are
compared on their record alone, without its wall times and the MCU host clock its output prints.

usage: diff.py <run_a> <run_b>   (exit 1 when they differ, 2 when they are not two userland runs of one kind)
master-server.log is reported, never compared: its logger crosses records between threads (notes/issues/master_server.md).
"""
import base64, collections, difflib, importlib.util, json, re, struct, sys, tarfile
from pathlib import Path

CLOCK = '<clock>'
# klippy's reactor clock in replies and pushes, and the status fields tests/emulator/diff.py masks too
CLOCK_KEYS = {'curtime', 'eventtime'}
CLOCK_STATUS = {('idle_timeout', 'printing_time'), ('system_stats', 'monotonic')}
# master-server's files: epoch ms and s, the host's uptime (the container shares its kernel) and the UTC date
FILE_TIMES = re.compile(r'("(?:reqId|boot_timestamp|create_time|cTime|total_runtime(?:_ms)?|last_uptime_sec|'
                        r'(?:leveling|total_preparation|first_layer)_duration)":\s*"?)\d+|'
                        r'("(?:(?:last_)?report_date|dateTime)":\s*")\d{4}-\d\d-\d\d(?: \d\d:\d\d:\d\d)?')
# a print's number, its times and its pictures' names are the epoch at its start, in s or ms
EPOCH = re.compile(r'(?<=[ :_/])1[789]\d{8}(?:\d{3})?(?![\d.]*\d)')
DATED_NAME = re.compile(r'-\d{8}\.json$')  # gui/config/pipe-<UTC date>.json
# the usage record of a camera picture is written when the picture is done, some layers later on a busy PC
PICTURE, PICTURE_LAYER = '"code":"key610"', re.compile(r'("current_layer_height":)\d+')
RECORD_END = '\x03'
# the flow of a print: filament per whole second of the wall clock, so 1503 or 3007 as the seconds fall
FLOW_SHM, FLOW = 'device_state_shm', slice(0x57dc, 0x57e0)
LOG = 'mnt/UDISK/creality/userdata/log/'
DEVICE_LOG_TIME = re.compile(r'^\[[\d/:-]+\]-', re.M)
MASTER_LOG_NOISE = re.compile(r'^\[[\d: .-]+\]-(\[\w+\]-)\[\w+\]-|0x[0-9a-f]+', re.M)  # time, thread id, pointers
# encrypted; stock pads the text with leftover memory, so its last block is another one in every run
LEFTOVER_BLOCK = ('mnt/UDISK/creality/userdata/config/user_data_not_deleted.json', 16)
CORES = re.compile(r'^\d+ core ')  # klippy tells the cores of the PC the emulator runs on
PLAIN = ['instances.txt', 'start_service.txt', 'ubusd.console', 'device_manager.console', 'master-server.console']
SHARED = 'master-server.console'  # its threads' commands print there, so the lines are compared without their order
# queues by key: msqid is the creation order, which two of master-server's queues swapped between identical runs;
# pids and times are not compared; messages waiting are counted, as queues to satellites start.sh does not run
# fill at the pace of master-server's timers
QUEUE_COMPARED = ['key', 'perms', 'uid', 'gid', 'cuid', 'cgid']
# threads of their own ask these, the CFS model, the updater and, at a print's start, the G-code manager: runs of stock
# differ in their place among the other requests, so they are compared as a list of their own
ASIDE = ('FILAMENT_RACK_MODIFY', 'SET_PRESSURE_ADVANCE', 'getBootLoaderVersion')
# G-code output that prints an MCU message prints the host clock it carries (live mode, motor_control's
# transparent_response results), masked as tests/emulator/diff.py masks it in klippy.log (LIVE_LOG_TIMES)
OUTPUT_TIMES = re.compile(r"('#(?:sent|receive)_time': )[0-9.]+")
# z_align's two switch lines come from one button report, or from two a sample apart, which tests/emulator/diff.py merges.
# There the two records' first differing switch outputs, the same pair in opposite order and within a sample period plus
# 1 ms, are compared in the other record's order.
SWITCH_OUTPUT = re.compile(r'^// (z\d Photoelectric switch (?:not )?triggered)$')
spec = importlib.util.spec_from_file_location('boot_diff', Path(__file__).resolve().parent.parent / 'emulator/diff.py')
boot_diff = importlib.util.module_from_spec(spec)
spec.loader.exec_module(boot_diff)


def report(name, lines_a, lines_b):
    diff = list(difflib.unified_diff(lines_a, lines_b, f'{a.name}/{name}', f'{b.name}/{name}', lineterm=''))
    if diff:
        print(*diff, sep='\n')
    else:
        print(f'same {name}')
    return bool(diff)


def mask_clock(value, parent=None):
    if isinstance(value, dict):
        return {k: CLOCK if k in CLOCK_KEYS or (parent, k) in CLOCK_STATUS else mask_clock(v, k) for k, v in value.items()}
    if isinstance(value, list):
        return [mask_clock(v, parent) for v in value]
    return CORES.sub('<n> core ', value) if parent == 'cpu_info' and isinstance(value, str) else value


def leaves(value):
    return [leaf for v in value.values() for leaf in leaves(v)] if isinstance(value, dict) else [value]


def rendered(prefix, message):
    return [f'{prefix} {line}' for line in json.dumps(message, indent=1, sort_keys=True).splitlines()]


def conversation(run):
    """Each request in order followed by its reply (paired by id; ids are master-server's clock), the connection
    events, klippy's pushes by masked body, and the counts that follow the wall clock: shakehands retries
    (master-server re-sends it every second until klippy, still starting, answers), the subscription's
    periodic pushes that carry only the clock. The ASIDE requests are a list of their own, with their places."""
    requests, replies, events, pushes, ticks = [], {}, [], collections.Counter(), 0
    for line in (run / 'userland/uds.jsonl').read_text().splitlines():
        event = json.loads(line)
        conn = event['conn']
        if 'event' in event:
            events.append(f"{conn} {event['event']}")
        elif 'partial' in event:
            events.append(f"{conn} {event['dir']} partial {event['partial']}")
        elif event['dir'] == '>':
            requests.append((conn, json.loads(event['msg'])))
        else:
            message = json.loads(event['msg'])
            if 'id' in message:
                replies[conn, message.pop('id')] = message
                continue
            message = mask_clock(message)
            if message['method'] == 'process_status_update' and all(leaf == CLOCK for leaf in leaves(message['params'])):
                ticks += 1
            else:
                pushes[json.dumps(message, sort_keys=True)] += 1
    exchanges, aside, places, last, retries = [], [], [], None, 0
    for conn, request in requests:
        request_id = request.pop('id')
        reply = replies.get((conn, request_id))
        exchange = rendered(f'{conn} >', request)
        if reply is None:
            exchange.append(f'{conn} < no reply in the window')
        else:
            reply = mask_clock(reply)
            if request['method'] == 'shakehands' and reply.get('result', {}).get('shakehands_id') == request_id:
                reply['result']['shakehands_id'] = '<request id>'
            exchange += rendered(f'{conn} <', reply)
        if request['method'] == 'shakehands' and exchange == last:
            retries += 1
        elif (name := request.get('params', {}).get('script', request['method']).split(' ', 1)[0]) in ASIDE:
            aside.append((name, exchange))
            places.append(f'{name} {len(exchanges)}')
        else:
            exchanges.append(exchange)
        last = exchange
    asides = [line for _, exchange in sorted(aside, key=lambda item: item[0]) for line in exchange]
    return [line for exchange in exchanges for line in exchange], asides, places, events, pushes, ticks, retries


def files(run):
    """The archived files by name (the UTC date and the epoch in a name masked), directories as None."""
    with tarfile.open(run / 'userland/files.tar') as tar:
        return {EPOCH.sub(CLOCK, DATED_NAME.sub('-<date>.json', m.name)): tar.extractfile(m).read() if m.isfile() else None for m in tar}


def shared(run, name):
    """A shared memory's bytes; of a print's flow only whether there is one."""
    data = bytearray((run / 'userland/shm' / name).read_bytes())
    if name == FLOW_SHM and any(data[FLOW]):
        data[FLOW] = b'flow'
    return data


def masked(name, data):
    if name == LOG + 'device_manager.log':
        return DEVICE_LOG_TIME.sub('', data.decode())
    if name == LEFTOVER_BLOCK[0]:
        block = base64.b64decode(data)
        return f'{len(block)} bytes, {block[:-LEFTOVER_BLOCK[1]].hex()}'
    if name.endswith('.json'):
        text = EPOCH.sub(CLOCK, FILE_TIMES.sub(lambda m: (m[1] or m[2]) + CLOCK, data.decode()))
        records = text.split(RECORD_END)
        pictures = [PICTURE_LAYER.sub(r'\1<layer>', record) for record in records if PICTURE in record]
        return RECORD_END.join([record for record in records if PICTURE not in record] + pictures)
    return data


def queues(run):
    rows = [line.split() for line in (run / 'userland/sysvipc_msg.txt').read_text().splitlines()]
    return {row[0]: dict(zip(rows[0], row)) for row in rows[1:]}


def varint(data, at):
    """A protobuf number and where the next field begins; None where the data ends in it."""
    value = shift = 0
    while at < len(data):
        value |= (data[at] & 0x7f) << shift
        shift += 7
        at += 1
        if data[at - 1] < 0x80:
            return value, at
    return None, at


def fields(data, path=''):
    """A protobuf message as lines 'field.field = value', without its .proto: bytes show as text where they are printable,
    as a message where they are one, else as hex. None when data is no message."""
    lines, at = [], 0
    while at < len(data):
        tag, at = varint(data, at)
        if not tag or not tag >> 3:
            return None
        name, kind = f'{path}{tag >> 3}', tag & 7
        if kind == 0:
            value, at = varint(data, at)
        elif kind in (1, 5):
            size = 8 if kind == 1 else 4
            raw, at = data[at:at + size], at + size
            value = struct.unpack('<d' if kind == 1 else '<f', raw)[0] if len(raw) == size else None
        elif kind == 2:
            size, at = varint(data, at)
            if size is None or at + size > len(data):
                return None
            raw, at = data[at:at + size], at + size
            text = raw.decode('utf-8', 'replace')
            inner = None if text.isprintable() else fields(raw, name + '.')
            if inner is not None:
                lines += [f'{name}:', *inner]
                continue
            value = json.dumps(text) if text.isprintable() and '\ufffd' not in text else raw.hex()
        else:
            return None
        if value is None:
            return None
        lines.append(f'{name} = {value}')
    return lines


def answers(run):
    """What master-server sent to ask.py: the questions in order, each followed by its answer (the next message with the
    question's number + 1, which a busy PC may delay past the next question), and all other messages, which it sends at
    its own pace, with their count."""
    questions, pushes, waiting = [], collections.Counter(), {}
    for line in (run / 'userland/answers.jsonl').read_text().splitlines():
        event = json.loads(line)
        if 'ask' in event:
            questions.append([f'{event["ask"]} >', f'{event["ask"]} < no answer'])
            waiting[event['ask'] + 1] = questions[-1]
            continue
        data = bytes.fromhex(event['data'])
        body = fields(data)
        body = [data.hex()] if body is None else body
        if event['number'] in waiting:
            waiting.pop(event['number'])[1:] = [f'{event["number"]} <', *(f'{event["number"]} < {field}' for field in body)]
        else:
            pushes[f'{event["number"]} ' + EPOCH.sub(CLOCK, ', '.join(body))] += 1
    return [line for question in questions for line in question], pushes


def script_record(run):
    """The record's events without their times, and its switch outputs as [(event index, t, text)]."""
    events, switches = [], []
    for line in (run / 'userland/gcode.jsonl').read_text().splitlines():
        event = json.loads(line)
        t = event.pop('t', None)
        if 'output' in event:
            event['output'] = OUTPUT_TIMES.sub(r'\1<t>', event['output'])
            if m := SWITCH_OUTPUT.match(event['output']):
                switches.append((len(events), t, m[1]))
        events.append(json.dumps(event, sort_keys=True))
    return events, switches


def switch_reordered(runs, records):
    """Per run, 1 where its switch outputs were put in the other record's order (SWITCH_OUTPUT), else 0. The split
    run's two outputs follow its two reports, so they lie a sample period plus 1 ms apart at most by t; the other
    run's come from one report, back to back in its record however long the host takes to print them (seen: 5.0 ms)."""
    held = [boot_diff.switch_buttons(run) for run in runs]
    if None in held or held[0][:3] != held[1][:3]:
        return [0, 0]
    moved = []
    for (events, sx), (_, sy), x, y in ((*records, *held), (*records[::-1], *held[::-1])):
        k = next((k for k, (p, q) in enumerate(zip(sx, sy)) if p[2] != q[2]), None)
        pair_x, pair_y = (sx[k:k + 2], sy[k:k + 2]) if k is not None else ([], [])
        swap = (boot_diff.switch_split(x, y) and len(pair_x) == len(pair_y) == 2
                and pair_x[1][1] - pair_x[0][1] <= x[2] + boot_diff.STAMP_RESOLUTION
                and pair_y[1][0] == pair_y[0][0] + 1
                and [e[2] for e in pair_x] == [e[2] for e in pair_y][::-1])
        if swap:
            (i, _, _), (j, _, _) = pair_x
            events[i], events[j] = events[j], events[i]
        moved.append(int(bool(swap)))
    return moved


def kind(run):
    """What a run recorded: the script hook's record (gcode/start.sh), the services' UDS exchange (start.sh), or
    neither (a run without userland, tests/emulator's alone)."""
    userland = run / 'userland'
    return ('a scripted run' if (userland / 'gcode.jsonl').exists() else
            'a services run' if (userland / 'uds.jsonl').exists() else 'not a userland run')


a, b = map(Path, sys.argv[1:])
kinds = [kind(a), kind(b)]
if kinds[0] != kinds[1] or 'not a userland run' in kinds:
    print(f'cannot compare: {a} is {kinds[0]} and {b} is {kinds[1]}')
    sys.exit(2)
if kinds[0] == 'a scripted run':
    records = [script_record(a), script_record(b)]
    moved = switch_reordered((a, b), records)
    if any(moved):
        print(f"  z_align switch outputs one button sample apart, compared in the other record's order: a={moved[0]} "
              f"b={moved[1]}")
    sys.exit(report('gcode.jsonl', records[0][0], records[1][0]))
differs = False

(seq_a, aside_a, places_a, events_a, pushes_a, ticks_a, retries_a), (seq_b, aside_b, places_b, events_b, pushes_b, ticks_b,
                                                                     retries_b) = map(conversation, (a, b))
differs |= report('uds.jsonl exchanges', seq_a, seq_b)
differs |= report('uds.jsonl exchanges of other threads', aside_a, aside_b)
differs |= report('uds.jsonl connections', events_a, events_b)
differs |= report('uds.jsonl pushes', [f'{n} {body}' for body, n in sorted(pushes_a.items())],
                  [f'{n} {body}' for body, n in sorted(pushes_b.items())])
print(f'  shakehands retries before klippy answered: a={retries_a} b={retries_b}')
print(f'  clock-only status pushes: a={ticks_a} b={ticks_b}')
print(f'  requests before those of other threads: a={", ".join(places_a)} b={", ".join(places_b)}')

asked = [(run / 'userland/answers.jsonl').exists() for run in (a, b)]
if asked[0] != asked[1]:
    print(f'cannot compare: K2_BOOT_ASK was set for {a if asked[0] else b} alone')
    sys.exit(2)
if asked[0]:
    (answers_a, sent_a), (answers_b, sent_b) = answers(a), answers(b)
    differs |= report('answers.jsonl answers', answers_a, answers_b)
    differs |= report('answers.jsonl other messages', sorted(sent_a), sorted(sent_b))

for name in PLAIN:
    consoles = [(run / 'userland' / name).read_text().splitlines() for run in (a, b)]
    differs |= report(name, *(map(sorted, consoles) if name == SHARED else consoles))

queues_a, queues_b = queues(a), queues(b)
differs |= report('sysvipc_msg.txt', *([' '.join(q[k] for k in QUEUE_COMPARED) + (' read' if q['lrpid'] != '0' else '')
                                        for _, q in sorted(qs.items())] for qs in (queues_a, queues_b)))
for key in sorted(queues_a.keys() & queues_b.keys()):
    qa, qb = queues_a[key], queues_b[key]
    if (qa['qnum'], qa['cbytes']) != (qb['qnum'], qb['cbytes']):
        print(f'  queue {key} waiting: a={qa["qnum"]} msgs/{qa["cbytes"]} B b={qb["qnum"]} msgs/{qb["cbytes"]} B')

shm_a, shm_b = (sorted(p.name for p in (run / 'userland/shm').iterdir()) for run in (a, b))
differs |= report('shm', shm_a, shm_b)
for name in sorted(set(shm_a) & set(shm_b)):
    data_a, data_b = shared(a, name), shared(b, name)
    if data_a == data_b:
        print(f'same shm/{name}')
        continue
    differs = True
    offsets = [i for i, (x, y) in enumerate(zip(data_a, data_b)) if x != y]
    print(f'shm/{name} differs: {len(offsets)} bytes from 0x{offsets[0]:x} (sizes {len(data_a)}/{len(data_b)})'
          if offsets else f'shm/{name} differs in size: {len(data_a)}/{len(data_b)}')

files_a, files_b = files(a), files(b)
differs |= report('files.tar names', sorted(files_a), sorted(files_b))
for name in sorted(files_a.keys() & files_b.keys()):
    if name == LOG + 'master-server.log' or files_a[name] is None or files_b[name] is None:
        continue
    text_a, text_b = masked(name, files_a[name]), masked(name, files_b[name])
    if text_a == text_b:
        continue
    differs = True
    if isinstance(text_a, bytes):
        print(f'{name} differs (binary, {len(text_a)}/{len(text_b)} bytes)')
    else:
        report(name, text_a.splitlines(), text_b.splitlines())

name = LOG + 'master-server.log'
logs = [collections.Counter(MASTER_LOG_NOISE.sub(lambda m: m[1] or '0x?', f.get(name, b'').decode(errors='backslashreplace'))
                            .splitlines()) for f in (files_a, files_b)]
print(f'master-server.log (reported, not compared): {sum((logs[0] - logs[1]).values())} lines only in a, '
      f'{sum((logs[1] - logs[0]).values())} only in b')
for run, only in (('a', logs[0] - logs[1]), ('b', logs[1] - logs[0])):
    for line, n in sorted(only.items()):
        print(f'  only {run}: {n} {line}')
sys.exit(differs)
