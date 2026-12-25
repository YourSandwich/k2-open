"""Build serial_485_wrapper's replay corpus from recorded stock boots (tests/emulator run dirs with K2_BOOT_RS485): per
request its data, class, timeout and each try's device reads at their offsets, and three mutants per run. The rules
are in docs/building.md; SET_BY_CHOICE and CANNOT_SHOW, also in the corpus, name what is chosen and what it cannot show.
    python3 -I tests/harness/bus_corpus.py RUN [RUN ...] > corpus.json
Prints the corpus, format 'bus-replay-corpus 1', as JSON. Exit 2 with the reason on stderr when a run is refused.
"""
import argparse, hashlib, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_records import Refused, klippy_log, read

FORMAT = 'bus-replay-corpus 1'
TIMEOUT_MAX = 3600  # s, stock's: a timeout at or over it makes one try of 1 s
ANSWERED_TIMEOUT = 1.0  # s, the least timeout set by choice for an answered request; no record shows its own
ANSWER_MARGIN = 2  # an answered request's timeout over its slowest answer's delay, for the replay host's jitter
WAIT_SPREAD = 0.05  # s the unanswered tries of one request may differ in their observed wait
ADDR, CMD = 0, 3  # a request's address and command bytes (stock's ADDR_POS - 1, CMD_POS - 1)
HEX = r'0x[0-9a-f]{1,2}(?: 0x[0-9a-f]{1,2})*'
TRY = re.compile(rf'retries = (\d+), cmd = ({HEX})')
GOT = re.compile(r'Serial_485: got .*')
DONE = re.compile(rf'cmd\[({HEX})\] get response or timeout')
NEXT = re.compile(r'do not get response, retries = (\d+), cmd = .*')
RESULT = re.compile(rf'cmd_485_send_data_with_response (?:timeout|params: ({HEX}))')
LEVELS = {TRY: 'INFO', GOT: 'WARNING', DONE: 'INFO', NEXT: 'WARNING', RESULT: 'INFO'}
READ = re.compile(r'(\d+\.\d+) (\S+) ((?:[0-9a-f]{2})*)')
EXPANDED = 3  # JSON levels written one item per line: corpus, runs, a run, its lists
SET_BY_CHOICE = [
    "an answered request's timeout: ANSWER_MARGIN times its slowest answer's delay, at least ANSWERED_TIMEOUT; any "
    "value above the delay gives the same record, and none is recorded; a reactor stall longer than that margin (qemu "
    "under load) turns an answer into a timeout, which the check reports as DIFFER, not as a pass",
    "the device reads: written at their recorded offsets after the frame, on klippy's clock (the relay's wall time "
    "times command.txt's FAKETIME rate), so late, split and repeated answers come as on the run's bus",
    "c_helper's own log lines (chelper's logging_callback): printed per item apart from the module's and sorted, "
    "since they come from the C queue's thread and race the reactor's lines; the check holds only the module's lines "
    "to the run, and its --diff holds these in ours to stock's, less c_helper's buffer dumps, which it holds only per "
    "item (see cannot_show)"]
CANNOT_SHOW = [
    "the retry loop on the recorded requests: where no request took more than one try (counts' 'retried'), the class "
    "shows only in a first try's 'retries = N' line, and a port that never retries holds on them; the "
    "retries_enabled mutant runs the loop on one unanswered request per run, where ours must print as stock",
    "TIMEOUT_MAX's cap: a first try with 'retries = 0' is retries_en False or a timeout at or over TIMEOUT_MAX (one "
    "try of 1 s), and the replay takes the first, so the cap's path is not replayed",
    "how long a try waits: the probe prints no time, so a port that waits much longer or shorter holds while every "
    "answer comes inside its timeout; part (a)'s differential holds the waits",
    "c_helper's buffer dumps ('buf[N] = 0x..', 'buf_len = 0x..', 'buf_len = 0x.., msglen = 0x..' at ERROR): which "
    "and how many an item logs varies between two runs of stock on one corpus, so the check's --diff leaves them out "
    "of the lines it compares, counts them per side and holds only that ours has them in exactly the items where "
    "stock has them, and none before the first item; their content, their count and their place inside an item are "
    "not held, so a port whose C queue dumps other bytes, or more or fewer lines in the same items, holds; on the "
    "corpus's four runs these dumps are every line c_helper logs, so there --diff holds the text of none of them"]
RATE = re.compile(rb'FAKETIME=\+0\.0x([0-9]+(?:\.[0-9]+)?) ')


def line_kind(level, text):
    """The module line a log line is, as (pattern, match), or None."""
    for pattern, want in LEVELS.items():
        if level == want and (m := pattern.fullmatch(text)):
            return pattern, m
    return None


def hexbytes(text):
    return bytes(int(x, 16) for x in text.split())


def request_key(data):
    """The completion key cmd_send_data_with_response files a request under: no address for a0 to fc-fe."""
    return (None if 0xfc <= data[ADDR] <= 0xfe and data[CMD] == 0xa0 else data[ADDR]), data[CMD]


def reply_key(frame):
    """The key the background thread matches a frame by: no address for a0 (msg[ADDR_POS], msg[CMD_POS])."""
    return (None if frame[4] == 0xa0 else frame[1]), frame[4]


def wire_frames(data):
    """rs485.bin as whole frames f7 <addr> <len> <len bytes>, or refused."""
    out, i = [], 0
    while i < len(data):
        if data[i] != 0xf7 or i + 3 > len(data) or i + 3 + data[i + 2] > len(data):
            raise Refused(f'rs485.bin: bytes that are not whole frames at {i}')
        out.append(data[i:i + 3 + data[i + 2]])
        i += 3 + data[i + 2]
    return out


def bus(text, rate):
    """klippy's frames in bus order, each with the device reads before klippy's next frame, as
    [offset after the frame on klippy's clock, sender, hex]."""
    frames, pending = [], b''
    for number, line in enumerate(text.split('\n'), 1):
        if not line or (number == 1 and line.startswith('termios ')):
            continue
        m = READ.fullmatch(line)
        if m is None:
            raise Refused(f'rs485.log:{number}: unreadable')
        stamp, sender, data = float(m[1]), m[2], bytes.fromhex(m[3])
        if sender == 'klippy':
            pending += data
            while len(pending) >= 3 and pending[0] == 0xf7 and len(pending) >= pending[2] + 3:
                frames.append({'frame': pending[:pending[2] + 3], 'at': stamp, 'reads': []})
                pending = pending[pending[2] + 3:]
            if pending and pending[0] != 0xf7:
                raise Refused(f'rs485.log:{number}: klippy bytes outside a frame')
        elif pending:
            raise Refused(f'rs485.log:{number}: a device read inside a klippy frame')
        elif not frames:
            raise Refused(f"rs485.log:{number}: a device read before klippy's first frame")
        else:
            frames[-1]['reads'].append([round((stamp - frames[-1]['at']) * rate, 6), data.hex()])
    if pending:
        raise Refused('rs485.log ends inside a klippy frame')
    return frames


def requests_of(entries):
    """The requests in order from the module's try lines, and the last one if the run's end cut it off."""
    out, current, state = [], {'data': b'', 'tries': [], 'lines': []}, 'idle'
    for e in entries:  # state: idle, in_try, wait_next (an unanswered try with tries left), retrying
        kind = line_kind(e.level, e.text)
        if kind is None or kind[0] is RESULT:
            continue
        pattern, m = kind
        where = f'klippy.log:{e.line}'
        if pattern is TRY:
            n, data = int(m[1]), hexbytes(m[2])
            if len(data) <= CMD:
                raise Refused(f'{where}: a request of {len(data)} bytes, shorter than its command byte')
            if state == 'retrying':
                if data != current['data'] or n != current['tries'][-1]['n'] - 1:
                    raise Refused(f'{where}: a try that does not go on with the retried request')
            elif state != 'idle':
                raise Refused(f'{where}: a try before the last one ended')
            elif n not in (0, 4):
                raise Refused(f'{where}: a first try with retries = {n}')
            else:
                current = {'data': data, 'tries': [], 'lines': []}
                out.append(current)
            current['tries'].append({'n': n, 'start': e, 'got': None, 'end': None})
            state = 'in_try'
        elif pattern is GOT:
            if state != 'in_try' or current['tries'][-1]['got'] is not None:
                raise Refused(f'{where}: an answer taken outside a try')
            current['tries'][-1]['got'] = e
        elif pattern is DONE:
            if state != 'in_try' or hexbytes(m[1]) != current['data']:
                raise Refused(f'{where}: a try ending that no try started')
            last = current['tries'][-1]
            last['end'] = e
            state = 'idle' if last['got'] is not None or last['n'] == 0 else 'wait_next'
        else:
            if state != 'wait_next' or int(m[1]) != current['tries'][-1]['n']:
                raise Refused(f'{where}: a retry notice with no unanswered try before it')
            state = 'retrying'
        current['lines'].append([e.level, e.text])
    return out, (out.pop() if state != 'idle' else None)


def finish(r, result, frames, text_index):
    """A request's corpus entry: its inputs, the device reads per try, and what the run recorded for it, its lines
    as indices into the run's table of texts."""
    entry, m = result
    returned = hexbytes(m[1]) if m[1] else None
    where = f"klippy.log:{r['tries'][0]['start'].line}"
    waits, delays, untaken = [], [], 0
    for t, f in zip(r['tries'], frames):
        if t['got'] is None:
            waits.append(t['end'].stamp - t['start'].stamp)
            untaken += bool(f['reads'])
        else:
            delays.append(t['end'].stamp - t['start'].stamp)
    if (returned is None) != (r['tries'][-1]['got'] is None):
        raise Refused(f'klippy.log:{entry.line}: a result that does not fit how the last try ended')
    if returned is not None:
        carried = bytes.fromhex(''.join(h for _, h in frames[-1]['reads']))
        if (len(returned) < 5 or returned not in carried or returned[0] != 0xf7
                or reply_key(returned) != request_key(r['data'])):
            raise Refused(f"klippy.log:{entry.line}: a result that is no frame of the request's key in its try's reads")
    if any(w <= 0 for w in waits):
        raise Refused(f'{where}: an unanswered try that did not wait')
    if waits and max(waits) - min(waits) > WAIT_SPREAD:
        raise Refused(f'{where}: unanswered tries of one request waited unequally')
    timeout = round(waits[0], 3) if waits else max(ANSWERED_TIMEOUT, round(ANSWER_MARGIN * max(delays), 3))
    if any(d >= timeout for d in delays):
        raise Refused(f'{where}: an answer later than the observed wait of an unanswered try of the same request')
    return {'data': r['data'].hex(), 'retries_en': r['tries'][0]['n'] == 4, 'timeout': timeout,
            'by_choice': not waits, 'reads': [f['reads'] for f in frames],
            'lines': [text_index(level, text) for level, text in r['lines']],
            'result': text_index(entry.level, entry.text), 'source': [r['tries'][0]['start'].line, entry.line],
            'answered': returned is not None, 'untaken': untaken}


def analyse(run):
    """One run's corpus entry (counts, texts, wire, requests) and the sha256 of each record read."""
    sha = {}

    def record(name):
        data = read(run / name)
        sha[name] = hashlib.sha256(data).hexdigest()
        return data

    found = RATE.search(record('command.txt'))
    rate = float(found[1]) if found else 0.0
    if rate <= 0:
        raise Refused('command.txt: no FAKETIME rate above 0, as FAKETIME=+0.0x<rate> unquoted')
    entries, _ = klippy_log(record('klippy.log').decode('utf-8', 'replace'))
    reqs, cut = requests_of(entries)
    results = [(e, k[1]) for e in entries if (k := line_kind(e.level, e.text)) and k[0] is RESULT]
    wire = wire_frames(record('rs485.bin'))
    frames = bus(record('rs485.log').decode('ascii', 'replace'), rate)
    if [f['frame'] for f in frames] != wire:
        raise Refused("rs485.log and rs485.bin disagree on klippy's frames")
    tries = [(r, t) for r in reqs + ([cut] if cut else []) for t in r['tries']]
    if len(tries) != len(frames):
        raise Refused(f'{len(tries)} tries logged, {len(frames)} frames on the bus')
    for (r, t), f in zip(tries, frames):
        if f['frame'][1:-1] != r['data']:
            raise Refused(f"klippy.log:{t['start'].line}: its frame on the bus holds other data")
    if not len(reqs) <= len(results) <= len(reqs) + (cut is not None):
        raise Refused(f'{len(results)} results logged for {len(reqs)} requests')
    if len(results) > len(reqs) and results[-1][1][1] is not None:
        raise Refused('a result for the cut-off request other than a timeout')
    texts, index = [], {}

    def text_index(level, text):
        if (level, text) not in index:
            index[level, text] = len(texts)
            texts.append([level, text])
        return index[level, text]
    out, k = [], 0
    for r, result in zip(reqs, results):
        out.append(finish(r, result, frames[k:k + len(r['tries'])], text_index))
        k += len(r['tries'])
    answered = sum(q.pop('answered') for q in out)
    counts = {'requests': len(out), 'tries': k, 'answered': answered, 'unanswered': len(out) - answered,
              'retries_en': sum(q['retries_en'] for q in out), 'retried': sum(len(q['reads']) > 1 for q in out),
              'timeout_by_choice': sum(q['by_choice'] for q in out),
              'device_reads': sum(len(t) for q in out for t in q['reads']),
              'unanswered_tries_with_device_bytes': sum(q.pop('untaken') for q in out),
              'rate': rate, 'cut_by_the_end': 0 if cut is None else len(cut['tries'])}
    return {'counts': counts, 'texts': texts, 'wire': [f['frame'].hex() for f in frames[:k]], 'requests': out}, sha


def returned(run, q):
    """A request's return as its result line holds it: the answer frame, or None for a timeout."""
    level, text = run['texts'][q['result']]
    kind = line_kind(level, text)
    return hexbytes(kind[1][1]) if kind and kind[1][1] else None


def mutants(name, run):
    """Three short prefixes of the run with one input changed: an answer dropped, a command byte changed, retries
    enabled on a request whose try carried no device bytes, so it went unanswered and no late answer lands in a
    retry."""
    def inputs(q):
        return {k: q[k] for k in ('data', 'retries_en', 'timeout', 'reads')}
    reqs = run['requests']
    first_answered = next((i for i, q in enumerate(reqs) if returned(run, q) is not None), None)
    if first_answered is None:
        raise Refused('no answered request to drop an answer from')
    first_bare = next((i for i, q in enumerate(reqs) if not q['retries_en'] and not any(q['reads'])), None)
    if first_bare is None:
        raise Refused('no request without retries and device bytes to enable retries on')
    dropped = [inputs(q) for q in reqs[:first_answered + 1]]
    dropped[-1]['reads'] = [[] for _ in dropped[-1]['reads']]
    changed = inputs(reqs[0])
    data = bytearray.fromhex(changed['data'])
    data[CMD] ^= 1
    changed['data'] = data.hex()
    retried = [inputs(q) for q in reqs[:first_bare + 1]]
    retried[-1]['retries_en'] = True
    return [{'name': f'{name}_answer_dropped', 'kind': 'answer_dropped', 'of': name, 'prefix': len(dropped),
             'requests': dropped},
            {'name': f'{name}_command_changed', 'kind': 'command_changed', 'of': name, 'prefix': 1,
             'requests': [changed]},
            {'name': f'{name}_retries_enabled', 'kind': 'retries_enabled', 'of': name, 'prefix': len(retried),
             'requests': retried}]


def dumps(value, depth=0):
    """JSON with containers expanded down to EXPANDED levels and compact below: one text, frame, request or mutant
    request per line, so a rebuild diffs by line."""
    if depth > EXPANDED or not isinstance(value, (dict, list)) or not value:
        return json.dumps(value, separators=(',', ':'))
    pad = '\n' + ' ' * (depth + 1)
    if isinstance(value, dict):
        items = [f'{json.dumps(k)}:{dumps(v, depth + 1)}' for k, v in value.items()]
        return '{' + pad + (',' + pad).join(items) + '\n' + ' ' * depth + '}'
    return '[' + pad + (',' + pad).join(dumps(v, depth + 1) for v in value) + '\n' + ' ' * depth + ']'


def home_relative(path):
    home = str(Path.home())
    return '~' + path[len(home):] if path.startswith(home + '/') else path


def main(argv):
    parser = argparse.ArgumentParser(description="Build serial_485_wrapper's replay corpus from stock boots")
    parser.add_argument('runs', nargs='+', metavar='RUN')
    runs, all_mutants = [], []
    for run in map(Path, parser.parse_args(argv).runs):
        try:
            data, sha = analyse(run)
            all_mutants += mutants(run.name, data)
        except Refused as e:
            print(f'refused: {run}: {e}', file=sys.stderr)
            return 2
        runs.append({'run': run.name, 'path': home_relative(str(run.resolve())), 'sha256': sha, **data})
    if len({r['run'] for r in runs}) != len(runs):
        print('refused: two runs share a name', file=sys.stderr)
        return 2
    print(dumps({'format': FORMAT, 'note': 'paths and klippy.log lines name records on the host that built the '
                 'corpus, outside the repository', 'answered_timeout': ANSWERED_TIMEOUT,
                 'answer_margin': ANSWER_MARGIN, 'set_by_choice': SET_BY_CHOICE, 'cannot_show': CANNOT_SHOW,
                 'runs': runs, 'mutants': all_mutants}))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
