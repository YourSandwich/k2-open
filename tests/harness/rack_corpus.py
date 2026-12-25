"""Build filament_rack_wrapper's replay corpus from recorded stock boots (tests/emulator run dirs).

    python3 -I tests/harness/rack_corpus.py [--rootfs DIR] --stage NAME SEED RUN [RUN ...] [--stage ...] > corpus.json

klippy.log holds what stock's rack logged, not the calls it received. An event is anchored on a line only the rack
logs; its inputs come from that line, the run's config dump and the state the earlier events left, and its lines (the
anchor and the adjacent lines of the rack getters it calls) are what stock must log again (tests/harness/replay_check.py).
Sites, by notes/filament_rack_wrapper.decode.md's py lines:
- construction: '[filament rack] not_pin: P' (py 104), with the [filament_rack] and [motor_control] sections;
- find_objs at klippy:ready: get_velocity's getter lines under klippy:_connect (py 121), and the ready status;
- RemainMaterial.save from box: 'save: color: C, type: T' (py 46), then get_velocity's lines (py 52);
- FILAMENT_RACK_FLUSH: the getter lines before 'hys: remain_material.color: ...' (py 428), that line, the
  'hys: flush_length' reply after it, then the flush's closing save (py 455); box's own lines between them show the
  rack's calls to check_flush_temp_and_extrude, which replay_check.py holds the scripted calls to.
The last event carries the disconnect status. Getter lines outside these events are box's own getters', which log the
same strings (klipper/modules/box_wrapper.py:2336-2473); the decode's consumer table shows no other blob calls the rack's. SEED
is creality/userdata/box at the start beside K2_BOOT_USERDATA=1's empty directories: 'rootfs-db' for a gate with
K2_BOOT_CFS=filament_acd, which seeds the rootfs's material database (it must still match at the end), else 'none'. The
runs of one stage must give the same events. A rack line of a kind the corpus does not build (its bus request or button,
SET_TEMP, MODIFY) refuses the run.

Prints the corpus, format 'rack-replay-corpus 1', as JSON. Exit 2 with the reason on stderr when a run is refused.
"""
import argparse, ast, collections, configparser, hashlib, json, math, os, re, stat, sys
from pathlib import Path
from typing import NamedTuple

FORMAT = 'rack-replay-corpus 1'
CAP = 64 << 20  # bytes read of one record; the klippy.log of a run with one filament change is about 1 MB
LITERAL_CAP = 4096  # characters of a logged dict or list handed to ast.literal_eval
ROOTFS_DB = 'etc/sysConfig/defData/material/F008_material_database.json'
ENTRY = re.compile(r'\[([A-Z]+)\] \d{4}-\d\d-\d\d \d\d:\d\d:\d\d,\d{3} \[[^\]]*\] \[([^\]]*)\] (.*)')
DUMP_START, DUMP_END = '===== Config file =====', '======================='
QUALNAME = {'init': 'FilamentRackWrapper.__init__', 'find_objs': 'FilamentRackWrapper.find_objs',
            'save': 'RemainMaterial.save', 'flush': 'FilamentRackWrapper.cmd_filament_rack_flush'}
SILENT = ('FILAMENT_RACK_SAVE_FAN', 'FILAMENT_RACK_RESTORE_FAN', 'FILAMENT_RACK_PRE_FLUSH', 'SET_COOL_TEMP')
COMMANDS = ('FILAMENT_RACK', 'FILAMENT_RACK_FLUSH', 'FILAMENT_RACK_SET_TEMP', 'FILAMENT_RACK_MODIFY', *SILENT)


def patterns(*pairs):
    return [(kind, re.compile(text)) for kind, text in pairs]


UNKNOWN_TYPE = ('WARNING', 'failed to obtain consumable type')
SPEED = patterns(UNKNOWN_TYPE, ('RESPOND', 'max_volumetric_speed: .*'), ('INFO', r'get material extrusion speed: -?\d+'),
                 ('WARNING', 'get material extrusion speed fail'), ('ERROR', 'material database get extrusion speed: .*'))
GETTERS = SPEED + patterns(('ERROR', 'material database get nozzle temp: .*'), ('WARNING', 'get material target temp fail'),
                           ('INFO', r'get material temp: -?\d+'), ('RESPOND', 'meterialType: .*'),
                           ('WARNING', 'get material base type fail'), ('INFO', 'get next material type: .*'))
CONSTRUCT = re.compile(r'\[filament rack\] (?:not_pin: .*|do not define not_pin)')
SAVE = 'save: color: '
HYS = 'hys: remain_material.color: '
REPLY = re.compile(r'hys: flush_length: .*, length_list: (\[.*\]), temp: .*, max_temp: .*')
FACTOR = re.compile(r'restore velocity_factor=.*')
VELOCITY = re.compile(r'restore velocity=(.*)')
EXTRUDE = re.compile(r'check_and_extrude extrude: (.*), velocity: .*')
UNBUILT = {'the bus request or the button (send_data)':
           re.compile(r'\[filament rack\] (?:data_send|not_pin trigger|do not get respond|rfid).*'),
           'FILAMENT_RACK_SET_TEMP': re.compile(r'temp = .*'),
           'FILAMENT_RACK_MODIFY': re.compile(r'vender: .*, color_value: .*, material_type: .*')}


class Refused(Exception):
    """A record the corpus cannot be built from, with the reason."""


class Entry(NamedTuple):
    line: int
    kind: str  # the log level, or RESPOND for gcode.respond_info's lines
    logger: str
    text: str


def read(path):
    """A record's bytes: a regular file, not a link or a FIFO, of at most CAP bytes."""
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    except OSError as e:
        raise Refused(f'{path}: {e.strerror}') from None
    with os.fdopen(fd, 'rb') as f:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise Refused(f'{path}: not a regular file')
        data = f.read(CAP + 1)
    if len(data) > CAP:
        raise Refused(f'{path}: over {CAP} bytes')
    return data


def parse_log(text):
    """klippy.log's single-line entries and the texts of its config dumps."""
    entries, dumps, dump = [], [], None
    for number, line in enumerate(text.split('\n'), 1):
        if dump is not None:
            if line == DUMP_END:
                dumps.append('\n'.join(dump))
                dump = None
            else:
                dump.append(line)
            continue
        m = ENTRY.fullmatch(line)
        if m is None:
            continue
        level, logger, message = m.groups()
        if message == DUMP_START:
            dump = []
        else:
            entries.append(Entry(number, 'RESPOND' if logger.startswith('gcode:respond_info') else level, logger, message))
    if dump is not None:
        raise Refused('klippy.log: a config dump without its end line')
    return entries, dumps


def same(a, b):
    """Equal type for type, as JSON writes them (360 is not 360.0)."""
    return json.dumps(a, sort_keys=True) == json.dumps(b, sort_keys=True)


def rack_config(dumps):
    """The [filament_rack] options and the other sections the rack reads, equal in every dump."""
    found = []
    for dump in dumps:
        parser = configparser.RawConfigParser(strict=False)
        try:
            parser.read_string(dump)
        except configparser.Error as e:
            raise Refused(f'klippy.log: config dump unreadable: {e}') from None
        if not parser.has_section('filament_rack'):
            raise Refused('klippy.log: a config dump without [filament_rack]')
        found.append({'config': dict(parser['filament_rack']),
                      'sections': {s: dict(parser[s]) for s in ('motor_control',) if parser.has_section(s)}})
    if not found:
        raise Refused('klippy.log: no complete config dump')
    if any(not same(f, found[0]) for f in found):
        raise Refused('klippy.log: config dumps differ in [filament_rack] or [motor_control]')
    return found[0]


def literal(text, kind):
    """A dict or list as the rack logged it with %s, read without evaluating code."""
    if len(text) > LITERAL_CAP:
        raise Refused(f'logged {kind.__name__} over {LITERAL_CAP} characters')
    try:
        value = ast.literal_eval(text)
    except (ValueError, SyntaxError, TypeError, MemoryError, RecursionError):
        value = None
    if not isinstance(value, kind):
        raise Refused(f'logged {kind.__name__} unreadable: {text[:80]!r}')
    return value


def matches(entry, pats):
    return any(entry.kind == kind and p.fullmatch(entry.text) for kind, p in pats)


def block(entries, i, step, pats):
    """Indices of the run of entries next to i, going by step (1 or -1), that match pats, in log order."""
    out, j = [], i + step
    while 0 <= j < len(entries) and matches(entries[j], pats):
        out.append(j)
        j += step
    return out if step > 0 else out[::-1]


def save_args(text):
    rest = text[len(SAVE):]
    if rest.count(', type: ') != 1:
        raise Refused(f'save line not split in one way: {text!r}')
    color, _, type_ = rest.partition(', type: ')
    if 'None' in (color, type_):
        raise Refused(f'save line cannot tell None from the string: {text!r}')
    return [color, type_]  # box passes Tn_data's strings (box_wrapper.decode.g5.md, 4514)


def number(text, where):
    try:
        value = float(text)
    except ValueError:
        raise Refused(f'{where}: {text!r} is no number') from None
    if not math.isfinite(value):
        raise Refused(f'{where}: {text!r} is no finite number')
    return value


def box_calls(entries, start, end, frame):
    """The rack's calls to box_action.check_flush_temp_and_extrude as box's own lines in the FLUSH's frame show them
    (klipper/modules/box_wrapper.py:1087-1110): per call its length (its two portions' extrusion), velocity[0] (the first
    portion's velocity) and whether index was 0 (box logs 'set target max temp' only then)."""
    calls, call = [], None
    for e in entries[start:end]:
        if e.logger != frame or e.kind != 'INFO':
            continue
        where = f'klippy.log:{e.line}'
        if e.text in ('set target max temp', 'restore target temp') or FACTOR.fullmatch(e.text):
            if call is None or call['extrude']:
                call = {'first': False, 'velocity': [], 'extrude': []}
                calls.append(call)
            call['first'] |= e.text == 'set target max temp'
        elif m := VELOCITY.fullmatch(e.text):
            if call is None:
                raise Refused(f'{where}: a velocity line of box before any of its calls')
            call['velocity'].append(number(m[1], where))
        elif m := EXTRUDE.fullmatch(e.text):
            if call is None:
                raise Refused(f'{where}: an extrusion line of box before any of its calls')
            call['extrude'].append(number(m[1], where))
    if any(len(c['velocity']) != 2 or len(c['extrude']) != 2 for c in calls):
        raise Refused(f'klippy.log:{entries[start].line}: box lines of a FLUSH call that are not two portions')
    return [{'length': round(sum(c['extrude']), 6), 'velocity': c['velocity'][0], 'first': c['first']} for c in calls]


def events_of(entries, seed, ready, disconnect, end_file):
    """The run's rack events in log order, each with its inputs, its log indices and the status after it."""
    for name, pat in UNBUILT.items():
        hits = [e.line for e in entries if pat.fullmatch(e.text)]
        if hits:
            raise Refused(f'klippy.log:{hits[0]}: {name}, which this corpus does not build')
    construct = [i for i, e in enumerate(entries) if CONSTRUCT.fullmatch(e.text)]
    if len(construct) != 1:
        raise Refused(f'{len(construct)} construction lines of the rack')
    connect = [i for i, e in enumerate(entries)
               if i > construct[0] and e.logger.startswith('klippy:_connect') and matches(e, SPEED)]
    if not connect:
        raise Refused('no getter line of find_objs at klippy:ready')
    at_ready = [*block(entries, connect[0], -1, SPEED), connect[0], *block(entries, connect[0], 1, SPEED)]
    if not set(connect) <= set(at_ready):
        raise Refused(f'klippy.log:{entries[connect[-1]].line}: getter lines in two places at klippy:ready')

    def event(kind, remain, lines, **inputs):
        return {'kind': kind, 'inputs': {'remain': remain, 'db': seed, **inputs}, 'lines': lines,
                'expect_status': None}

    remain = [None, None]  # what RemainMaterial.init writes where no file is (py 29)
    events = [event('init', None, construct), event('find_objs', remain, at_ready)]
    flush = None
    for i, e in enumerate(entries):
        is_hys, is_save = e.kind == 'INFO' and e.text.startswith(HYS), e.kind == 'INFO' and e.text.startswith(SAVE)
        if (is_hys or is_save) and i < at_ready[-1]:
            raise Refused(f'klippy.log:{e.line}: a rack event before klippy:ready')
        if is_hys:
            if flush is not None:
                raise Refused(f'klippy.log:{e.line}: a FLUSH before the last one closed with its save')
            prefix = f'{HYS}{remain[0]}, remain_material.type: {remain[1]}, filament_rack_data: '
            end = e.text.find(', remain_max_temp = ', len(prefix))
            if not e.text.startswith(prefix) or end < 0:
                raise Refused(f'klippy.log:{e.line}: the FLUSH line does not start from the state {remain}')
            rack_data = literal(e.text[len(prefix):end], dict)
            reply = REPLY.fullmatch(entries[i + 1].text) if i + 1 < len(entries) else None
            if reply is None or entries[i + 1].kind != 'RESPOND':
                raise Refused(f'klippy.log:{e.line}: no flush_length reply after the FLUSH line')
            lengths = literal(reply[1], list)
            flush = event('flush', remain, [*block(entries, i, -1, GETTERS), i, i + 1], rack_data=rack_data,
                          lengths=lengths)
        elif is_save:
            args, lines = save_args(e.text), [i, *block(entries, i, 1, SPEED)]
            if flush is not None:
                rack = flush['inputs']['rack_data']
                closing = [rack.get('color_value'), rack.get('material_type')]
                if args != [str(v) for v in closing]:
                    raise Refused(f'klippy.log:{e.line}: the FLUSH closed with a save of other values')
                reply_at = flush['lines'][-1]
                flush['expect_box_calls'] = box_calls(entries, reply_at + 1, i, entries[reply_at - 1].logger)
                if len(flush['expect_box_calls']) != len(flush['inputs']['lengths']):
                    raise Refused(f'klippy.log:{e.line}: box logged other than one call per flush length')
                flush['lines'] += lines
                events.append(flush)
                flush, remain = None, closing
            else:
                events.append(event('save', remain, lines, args=args))
                remain = args
    if flush is not None:
        raise Refused('a FLUSH without its closing save')
    events[1]['expect_status'] = ready
    if events[-1]['expect_status'] is not None and not same(events[-1]['expect_status'], disconnect):
        raise Refused('the ready and disconnect statuses differ with no rack event between them')
    events[-1]['expect_status'] = disconnect
    if not same([disconnect.get('remain_material_color'), disconnect.get('remain_material_type')], remain):
        raise Refused(f'the disconnect status does not hold the last state {remain}')
    if not same(end_file, {'remain_material': {'color': remain[0], 'type': remain[1]}}):
        raise Refused(f'remain_material_data.json at the end does not hold the last state {remain}')
    return events


def frames(data, addr):
    """Frames f7 <addr> <len> <len bytes> for addr in a byte stream; bytes outside a frame are skipped."""
    count, i = 0, 0
    while True:
        i = data.find(0xf7, i)
        if i < 0 or i + 3 > len(data) or i + 3 + data[i + 2] > len(data):
            return count
        count += data[i + 1] == addr
        i += 3 + data[i + 2]


def client_commands(data):
    """How often the scripted client sent each of the rack's commands (userland/gcode.jsonl)."""
    counts = dict.fromkeys(COMMANDS, 0)
    for number, line in enumerate(data.decode('utf-8', 'replace').split('\n'), 1):
        if not line:
            continue
        try:
            item = json.loads(line)
        except (ValueError, RecursionError):
            raise Refused(f'gcode.jsonl:{number}: not JSON') from None
        params = item.get('params') if isinstance(item, dict) else None
        script = params.get('script') if isinstance(params, dict) else None
        for command in script.split('\n') if isinstance(script, str) else ():
            word = command.split(maxsplit=1)[0].upper() if command.strip() else ''
            if word in counts:
                counts[word] += 1
    return counts


def json_file(data, name):
    try:
        return json.loads(data)
    except (ValueError, RecursionError):
        raise Refused(f'{name}: not JSON') from None


def analyse(run, seed, rootfs):
    """One run's events, counts and the sha256 of each record read."""
    sha = {}

    def record(name):
        parts = Path(name).parts  # the run dir itself is the caller's argument; inside it no link is followed
        for k in range(1, len(parts)):
            if run.joinpath(*parts[:k]).is_symlink():
                raise Refused(f'{run.joinpath(*parts[:k])}: a symbolic link on the way to {name}')
        data = read(run / name)
        sha[name] = hashlib.sha256(data).hexdigest()
        return data

    def status(suffix):
        names = sorted(p.name for p in run.glob(f'status-*-{suffix}.json'))
        if len(names) != 1:
            raise Refused(f'{len(names)} files status-*-{suffix}.json')
        entry = json_file(record(names[0]), names[0])
        entry = entry.get('filament_rack') if isinstance(entry, dict) else None
        if not isinstance(entry, dict):
            raise Refused(f'{names[0]}: no filament_rack entry')
        return entry

    entries, dumps = parse_log(record('klippy.log').decode('utf-8', 'replace'))
    db = 'userdata/box/material_database.json'
    if seed == 'none' and os.path.lexists(run / db):
        raise Refused(f'{db} at the end, with SEED none: when it appeared is not recorded')
    if seed == 'rootfs-db' and record(db) != read(rootfs / ROOTFS_DB):
        raise Refused(f"{db} at the end is not the rootfs's {ROOTFS_DB}")
    end_file = json_file(record('userdata/box/remain_material_data.json'), 'remain_material_data.json')
    events = events_of(entries, 'rootfs' if seed == 'rootfs-db' else None, status('ready'), status('disconnect'),
                       end_file)
    used = {i for e in events for i in e['lines']}
    box_lines = sum(matches(e, GETTERS) for i, e in enumerate(entries) if i not in used)
    client = client_commands(record('userland/gcode.jsonl'))
    out_frames, in_frames = frames(record('rs485.bin'), 0x11), frames(record('rs485.rx'), 0x11)
    if client['FILAMENT_RACK_FLUSH'] > sum(e['kind'] == 'flush' for e in events):
        raise Refused('more FILAMENT_RACK_FLUSH sent by the client than FLUSH lines logged')
    for e in events:
        e['expect_lines'] = [[entries[i].kind, entries[i].text] for i in e['lines']]
        e['lines'] = [entries[i].line for i in e['lines']]
    return rack_config(dumps), events, counts(events, client, box_lines, out_frames, in_frames), sha


def counts(events, client, box_lines, out_frames, in_frames):
    """The report's rows: per kind of input, found, replayed and, where they differ, why."""
    n = collections.Counter(e['kind'] for e in events)

    def row(kind, found, replayed, reason=''):
        return {'kind': kind, 'found': found, 'replayed': replayed, 'reason': reason}
    bus = 'no rack is fitted, and the emulator answers no 0x11 frame'
    return [
        row('construction', n['init'], n['init']),
        row('find_objs at klippy:ready, with the ready status', n['find_objs'], n['find_objs']),
        row('RemainMaterial.save from box', n['save'], n['save']),
        row(f"FILAMENT_RACK_FLUSH ({client['FILAMENT_RACK_FLUSH']} sent by the client)", n['flush'], n['flush']),
        row('getter lines outside the rack events', box_lines, 0,
            "box's own getters log the same strings (klipper/modules/box_wrapper.py:2336-2473), and the decode's consumer "
            "table shows no other blob calls the rack's; the rack's own getter calls are replayed inside its events: "
            'get_velocity after each save and at find_objs (py 52, 121) and the getter lines before a FLUSH line'),
        row('bus frames to 0x11 (rs485.bin)', out_frames, 0, bus),
        row('bus frames from 0x11 (rs485.rx)', in_frames, 0, bus),
        *[row(name, 0, 0, 'none in the records; a run with one is refused, since this corpus does not build it')
          for name in UNBUILT],
        *[row(f'{c} sent by the client', client[c], 0, 'logs nothing, so neither a client call nor a macro call has '
              'a line to hold stock to') for c in SILENT if c != 'SET_COOL_TEMP'],
        row('SET_COOL_TEMP sent by the client', client['SET_COOL_TEMP'], 0, "logs only 'unknown action', and only "
            'while printing (klipper/modules/filament_rack_wrapper.py:236-237), a string box logs too; so neither a client call '
            'nor a macro call has a line of its own to hold stock to'),
        row('auto_addr:start (enable_get_filament)', None, 0, 'logs nothing; not observable in klippy.log'),
    ]


def other_type(value):
    return '006003' if value == '006002' else '006002'


def mutants(event, config):
    """The event with one input changed, which stock's record must then differ from (replay_check.py): not_pin for
    construction (which carries its own [filament_rack] options), a type otherwise, and for a FLUSH also the rack's
    own data."""
    def changed(suffix, edit):
        inputs = json.loads(json.dumps(event['inputs']))
        edit(inputs)
        return {'name': event['name'] + suffix, 'of': event['name'], 'kind': event['kind'], 'inputs': inputs}
    if event['kind'] == 'init':
        return [changed('_mutant', lambda i: i.update(config={**config, 'not_pin': 'PA1' if config.get(
            'not_pin') == 'PA0' else 'PA0'}))]
    pair = 'args' if event['kind'] == 'save' else 'remain'
    out = [changed('_mutant', lambda i: i[pair].__setitem__(1, other_type(i[pair][1])))]
    if event['kind'] == 'flush':
        out.append(changed('_rack_data_mutant', lambda i: i['rack_data'].update(
            material_type=other_type(i['rack_data'].get('material_type')))))
    return out


def home_relative(path):
    home = str(Path.home())
    return '~' + path[len(home):] if path.startswith(home + '/') else path


def stage(name, seed, runs, rootfs):
    results = []
    for run in runs:
        try:
            results.append((home_relative(str(run.resolve())), *analyse(run, seed, rootfs)))
        except Refused as e:
            raise Refused(f'{run}: {e}') from None
    first_label, config, first_events, first_counts, _ = results[0]
    shape = [{k: v for k, v in e.items() if k != 'lines'} for e in first_events]
    for label, run_config, events, rows, _ in results[1:]:
        if (not same([{k: v for k, v in e.items() if k != 'lines'} for e in events], shape)
                or not same(rows, first_counts) or not same(run_config, config)):
            raise Refused(f'{label}: its config, rack events or counts differ from {first_label}')
    events, firsts = [], {}
    for k, e in enumerate(shape, 1):
        events.append({'name': f"{QUALNAME[e['kind']]}/{name}_{k}", **e,
                       'source': {label: evs[k - 1]['lines'] for label, _, evs, _, _ in results}})
        firsts.setdefault(e['kind'], events[-1])
    return {'stage': name, 'seed': seed, **config,
            'runs': [{'run': label, 'sha256': sha} for label, _, _, _, sha in results], 'events': events,
            'mutants': [m for e in firsts.values() for m in mutants(e, config['config'])], 'counts': first_counts}


def main(argv):
    parser = argparse.ArgumentParser(description="Build filament_rack_wrapper's replay corpus from stock boots")
    parser.add_argument('--rootfs', default=os.environ.get('K2_ROOTFS', str(Path.home() / 'k2-firmware/1.1.8.0/rootfs')))
    parser.add_argument('--stage', action='append', nargs='+', required=True, metavar='NAME SEED RUN')
    args = parser.parse_args(argv)
    if any(len(s) < 3 or s[1] not in ('rootfs-db', 'none') for s in args.stage):
        parser.error('--stage takes NAME SEED RUN [RUN ...], SEED rootfs-db or none')
    if len({s[0] for s in args.stage}) != len(args.stage):
        parser.error('two --stage options share a name')
    stages = []
    try:
        for name, seed, *runs in args.stage:
            stages.append(stage(name, seed, [Path(r) for r in runs], Path(args.rootfs)))
    except Refused as e:
        print(f'refused: {e}', file=sys.stderr)
        return 2
    json.dump({'format': FORMAT, 'note': 'sources name run dirs on the host that built the corpus, '
               'outside the repository', 'stages': stages}, sys.stdout, indent=1)
    print()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
