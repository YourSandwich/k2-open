"""Self-test for bus_corpus.py, run_records.py, bus_replay_check.py and tests/klipper/serial_485_wrapper_replay.sh, no podman:
synthetic run dirs and probe outputs, one change per case with the exit status and output it must give; then each rule's
mutant must fail its case. The tools run under tests/harness/counted_run.py, so a FIFO wait or a run past its line bound ends
in an exit of its own; the script cases run bash without it, so a hang there shows as a selftest that does not end.
usage: python3 tests/harness/bus_replay_selftest.py   (Python 3.12 or later, which tests/harness/counted_run.py needs)
"""
import datetime, json, os, re, shutil, subprocess, sys, tempfile
from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
CORPUS_TOOL, READER, CHECK_TOOL = HERE / 'bus_corpus.py', HERE / 'run_records.py', HERE / 'bus_replay_check.py'
RUNNER = HERE / 'counted_run.py'
SCRIPT = HERE.parents[1] / 'tests' / 'klipper' / 'serial_485_wrapper_replay.sh'
START = datetime.datetime(2026, 11, 12, 12, 0, 0)
RATE = 0.05
GOT = "Serial_485: got {'#msgid': 4, '#msg': b'\\xf7', '#name': '#unknown'}"


def hexlist(data):
    return ' '.join(hex(b) for b in bytes.fromhex(data))


def tried(n, delay_ms, reads=(), got=None):
    """A try: its retries value, ms until its end on klippy's clock (None: cut off), the device reads (offset in s on
    klippy's clock, hex), and whether the module took an answer (by default, whether reads came)."""
    return {'n': n, 'delay': delay_ms, 'reads': list(reads), 'got': bool(reads) if got is None else got}


# The base run: unanswered, answered, an a0 broadcast answered from 01 twice, a slow answer, a retried request.
BASE = [
    {'data': 'ff04000e01', 'tries': [tried(0, 50)], 'result': None},
    {'data': '8104000e02', 'tries': [tried(0, 2, [(0.001, 'f78104000e8100')])], 'result': 'f78104000e8100'},
    {'data': 'fe0300a0', 'tries': [tried(0, 3, [(0.001, 'f701'), (0.0012, '0400a00155'), (0.002, 'f7010400a00155')])],
     'result': 'f7010400a00155'},
    {'data': '0103ff0a', 'tries': [tried(4, 3000, [(2.999, 'f70104000a0166')])], 'result': 'f70104000a0166'},
    {'data': '0103ff0b', 'tries': [tried(4, 500, got=False), tried(3, 200, [(0.1, 'f70104000b0177')])],
     'result': 'f70104000b0177'},
]
CUT = {'data': '0103ff0c', 'tries': [tried(0, None)], 'result': None}


def entry(level, text, ms, logger='reactor:_check_timers:168'):
    when = START + datetime.timedelta(milliseconds=ms)
    return f'[{level}] {when:%Y-%m-%d %H:%M:%S},{when.microsecond // 1000:03d} [root] [{logger}] {text}'


def make_run(root, name='run', reqs=BASE, cut=CUT, edit=None):
    """A run dir; edit(parts) may change its klippy.log lines, rs485.log lines and rs485.bin frames first."""
    log, bus, wire = [entry('INFO', 'serial_485: self.name: serial485', 1000)], ['termios [0]'], []
    ms, wall = 10000, 500.0
    for spec in reqs + ([cut] if cut else []):
        data = spec['data']
        for tr in spec['tries']:
            log.append(entry('INFO', f"retries = {tr['n']}, cmd = {hexlist(data)}", ms))
            bus.append(f'{wall:.6f} klippy f7{data}cc')
            wire.append(f'f7{data}cc')
            bus += [f'{wall + offset / RATE:.6f} cfs1 {h}' for offset, h in tr['reads']]
            if tr['delay'] is None:
                break
            if tr['got']:
                log.append(entry('WARNING', GOT, ms + tr['delay'], 'threading:run:910'))
            log.append(entry('INFO', f'cmd[{hexlist(data)}] get response or timeout', ms + tr['delay']))
            if not tr['got'] and tr['n'] > 0:
                log.append(entry('WARNING', f"do not get response, retries = {tr['n']}, cmd = b'x'", ms + tr['delay']))
            ms, wall = ms + tr['delay'] + 10, wall + (tr['delay'] + 10) / 1000 / RATE + 1
        if spec['tries'][-1]['delay'] is not None:
            result = 'timeout' if spec['result'] is None else f"params: {hexlist(spec['result'])}"
            log.append(entry('INFO', f'cmd_485_send_data_with_response {result}', ms, 'gcode:<lambda>:186'))
    parts = {'log': log, 'bus': bus, 'wire': wire,
             'command': [f'env -i FAKETIME=+0.0x{RATE} nice -n 4 python klippy.py']}
    if edit:
        edit(parts)
    run = root / name
    run.mkdir(parents=True)
    (run / 'klippy.log').write_text('\n'.join(parts['log']) + '\n')
    (run / 'rs485.log').write_text('\n'.join(parts['bus']) + '\n')
    (run / 'rs485.bin').write_bytes(bytes.fromhex(''.join(parts['wire'])))
    (run / 'command.txt').write_text('\n'.join(parts['command']) + '\n')
    return run


def drop(key, text):
    def edit(parts):
        parts[key] = [x for x in parts[key] if text not in x]
    return edit


def swap(key, old, new):
    """The first line of parts[key] holding old, with old replaced by new."""
    def edit(parts):
        k = next(i for i, x in enumerate(parts[key]) if old in x)
        parts[key][k] = parts[key][k].replace(old, new)
    return edit


def put(key, index, *new):
    """Lines inserted at index of parts[key] (negative: from the end)."""
    def edit(parts):
        k = index if index >= 0 else len(parts[key]) + index + 1
        parts[key][k:k] = list(new)
    return edit


def other_frame(parts):
    parts['wire'][0] = 'f7fe04000e01cc'
    parts['bus'][1] = parts['bus'][1].replace('f7ff04000e01cc', 'f7fe04000e01cc')


def split_frame(parts):
    parts['bus'][1:2] = ['500.000000 klippy f7ff04', '500.100000 cfs1 f701', '500.200000 klippy 000e01cc']


def two_named(root):
    return [make_run(root), make_run(root / 'x')]


def fifo(run):
    (run / 'klippy.log').unlink()
    os.mkfifo(run / 'klippy.log')
    return run


def link(run, target):
    (run / 'klippy.log').unlink()
    (run / 'klippy.log').symlink_to(target / 'klippy.log')
    return run


def row(c, key):
    return c['runs'][0]['counts'][key]


def check_base(c):
    run = c['runs'][0]
    reqs = run['requests']
    return [
        ('requests', len(reqs) == 5 and row(c, 'cut_by_the_end') == 1 and row(c, 'answered') == 4),
        ('wire', run['wire'] == [f'f7{s["data"]}cc' for s in BASE for _ in s['tries']]),
        ('timeouts', [(q['timeout'], q['by_choice'], q['retries_en']) for q in reqs]
         == [(0.05, False, False), (1.0, True, False), (1.0, True, False), (6.0, True, True), (0.5, False, True)]),
        ('reads', reqs[2]['reads'] == [[[0.001, 'f701'], [0.0012, '0400a00155'], [0.002, 'f7010400a00155']]]),
        ('retried', reqs[4]['reads'] == [[], [[0.1, 'f70104000b0177']]]
         and [run['texts'][i][1] for i in reqs[4]['lines']] == [
             'retries = 4, cmd = 0x1 0x3 0xff 0xb', 'cmd[0x1 0x3 0xff 0xb] get response or timeout',
             "do not get response, retries = 4, cmd = b'x'", 'retries = 3, cmd = 0x1 0x3 0xff 0xb', GOT,
             'cmd[0x1 0x3 0xff 0xb] get response or timeout']),
        ('texts shared', len(run['texts']) == len({tuple(t) for t in run['texts']})
         and reqs[1]['result'] != reqs[2]['result']),
        ('mutants', [(m['name'], m['kind'], m['prefix']) for m in c['mutants']]
         == [('run_answer_dropped', 'answer_dropped', 2), ('run_command_changed', 'command_changed', 1),
             ('run_retries_enabled', 'retries_enabled', 1)]
         and c['mutants'][0]['requests'][1]['reads'] == [[]] and c['mutants'][1]['requests'][0]['data'] == 'ff04000f01'
         and c['mutants'][2]['requests'] == [{**{k: reqs[0][k] for k in ('data', 'timeout', 'reads')},
                                              'retries_en': True}]),
        ('retried', row(c, 'retried') == 1),
        ('rate', row(c, 'rate') == RATE),
        ('set by choice named', len(c['set_by_choice']) == 3 and len(c['cannot_show']) == 4),
    ]


CORPUS_CASES = {
    'base shape': (lambda r: [make_run(r)], 0, check_base),
    'an unterminated dump': (lambda r: [make_run(r, edit=put('log', 1, entry(
        'INFO', '===== Config file =====', 900, 'klippy:set_rollover_info:294')))], 2, 'without its end line'),
    'no cut request': (lambda r: [make_run(r, cut=None)], 0, lambda c: [('cut', row(c, 'cut_by_the_end') == 0)]),
    'device read inside a klippy frame': (lambda r: [make_run(r, edit=split_frame)], 2, 'inside a klippy frame'),
    "device read before klippy's first frame": (lambda r: [make_run(r, edit=put('bus', 1, '499.000000 cfs1 f701'))],
                                                2, "before klippy's first frame"),
    'rs485.log line unreadable': (lambda r: [make_run(r, edit=put('bus', 2, '500.5 cfs1 f7z1'))], 2, 'unreadable'),
    'bin and log disagree': (lambda r: [make_run(r, edit=lambda p: p['wire'].__setitem__(0, 'f7ff04000e02cc'))], 2,
                             'disagree'),
    'more frames than tries': (lambda r: [make_run(r, edit=lambda p: (p['wire'].append('f7ff04000e01cc'),
                                                                      p['bus'].append('900.0 klippy f7ff04000e01cc')))],
                               2, 'frames on the bus'),
    'frame of other data': (lambda r: [make_run(r, edit=other_frame)], 2, 'holds other data'),
    'first try with retries = 2': (lambda r: [make_run(r, reqs=[{**BASE[0], 'tries': [tried(2, 50)]}], cut=None)], 2,
                                   'a first try with retries = 2'),
    'a try before the last ended': (lambda r: [make_run(r, edit=drop('log', 'cmd[0xff 0x4 0x0 0xe 0x1] get'))], 2,
                                    'before the last one ended'),
    'an answer outside a try': (lambda r: [make_run(r, edit=put('log', 1, entry('WARNING', GOT, 2000)))], 2,
                                'outside a try'),
    'a retry notice out of place': (lambda r: [make_run(r, edit=put('log', 3, entry(
        'WARNING', "do not get response, retries = 0, cmd = b'x'", 10050)))], 2, 'retry notice'),
    'a result that does not fit': (lambda r: [make_run(r, reqs=[BASE[0], {**BASE[1], 'result': None}], cut=None)], 2,
                                   'does not fit'),
    'a result of another key': (lambda r: [make_run(r, reqs=[BASE[0], {**BASE[1], 'tries': [
        tried(0, 2, [(0.001, 'f78204000e8100')])], 'result': 'f78204000e8100'}], cut=None)], 2, "request's key"),
    'unequal waits': (lambda r: [make_run(r, reqs=[BASE[0], BASE[1], {'data': '0103ff0b', 'tries': [
        tried(4, 500, got=False), tried(3, 700, got=False), tried(2, 100, [(0.05, 'f70104000b0177')])],
        'result': 'f70104000b0177'}], cut=None)], 2, 'waited unequally'),
    'an answer later than the wait': (lambda r: [make_run(r, reqs=[BASE[0], BASE[1], {'data': '0103ff0b', 'tries': [
        tried(4, 500, got=False), tried(3, 600, [(0.55, 'f70104000b0177')])], 'result': 'f70104000b0177'}], cut=None)],
        2, 'later than the observed wait'),
    'a result too many': (lambda r: [make_run(r, cut=None, edit=put('log', -1, entry(
        'INFO', 'cmd_485_send_data_with_response timeout', 99000)))], 2, 'results logged'),
    'cut request with an answer as result': (lambda r: [make_run(r, edit=put('log', -1, entry(
        'INFO', 'cmd_485_send_data_with_response params: 0xf7 0x1', 99000)))], 2, 'other than a timeout'),
    'no answered request': (lambda r: [make_run(r, reqs=[BASE[0]], cut=None)], 2, 'no answered request'),
    'no request to enable retries on': (lambda r: [make_run(r, reqs=[
        {'data': 'ff04000e01', 'tries': [tried(0, 50, [(0.01, 'f701')], got=False)], 'result': None},
        {'data': 'fe04000e01', 'tries': [tried(n, 100, got=False) for n in (4, 3, 2, 1, 0)], 'result': None}, BASE[1]],
        cut=None)], 2, 'to enable retries on'),
    'rs485.bin not whole frames': (lambda r: [make_run(r, edit=lambda p: p['wire'].append('f7ff'))], 2,
                                   'not whole frames'),
    'klippy bytes outside a frame': (lambda r: [make_run(r, edit=put('bus', 2, '500.000500 klippy 00'))], 2,
                                     'klippy bytes outside a frame'),
    'rs485.log ends inside a frame': (lambda r: [make_run(r, edit=put('bus', -1, '999.000000 klippy f7ff'))], 2,
                                      'ends inside a klippy frame'),
    'a retry of other data': (lambda r: [make_run(r, edit=swap('log', 'retries = 3, cmd = 0x1 0x3 0xff 0xb',
                                                               'retries = 3, cmd = 0x1 0x3 0xff 0xc'))], 2,
                              'does not go on with the retried request'),
    'a retry that skips a count': (lambda r: [make_run(r, edit=swap('log', 'retries = 3, cmd = 0x1 0x3 0xff 0xb',
                                                                    'retries = 2, cmd = 0x1 0x3 0xff 0xb'))], 2,
                                   'does not go on with the retried request'),
    'a try ending of other data': (lambda r: [make_run(r, edit=swap('log', 'cmd[0xff 0x4 0x0 0xe 0x1] get',
                                                                    'cmd[0xff 0x4 0x0 0xe 0x2] get'))], 2,
                                   'a try ending that no try started'),
    'a request shorter than its command byte': (lambda r: [make_run(r, reqs=[
        {'data': 'ff0200', 'tries': [tried(0, 50)], 'result': None}, BASE[1]], cut=None)], 2,
        'shorter than its command byte'),
    'a quoted FAKETIME rate': (lambda r: [make_run(r, edit=swap('command', f'FAKETIME=+0.0x{RATE}',
                                                                f'FAKETIME="+0.0x{RATE}"'))], 2, 'no FAKETIME rate'),
    'an unanswered try that did not wait': (lambda r: [make_run(r, reqs=[
        {'data': 'ff04000e01', 'tries': [tried(0, 0)], 'result': None}, BASE[1]], cut=None)], 2, 'did not wait'),
    'a stamp no calendar has': (lambda r: [make_run(r, edit=put('log', -1, '[INFO] 2026-13-12 12:00:00,000 [root] '
                                                                           '[x:y:1] z'))], 2, 'unreadable'),
    'two runs, one name': (two_named, 2, 'share a name'),
    'klippy.log a FIFO': (lambda r: [fifo(make_run(r))], 2, 'not a regular file'),
    'klippy.log a link': (lambda r: [link(make_run(r), make_run(r, 'b'))], 2, 'symbolic links'),
    'record over the cap': (lambda r: [make_run(r)], 2, 'over 1000 bytes'),
}
CAPPED = {'record over the cap': (READER, 'CAP = 64 << 20', 'CAP = 1000')}  # the reader's cap lowered for the case


def tools(tmp, edits):
    """A directory holding the three tools, with edits (path, text, replacement) applied in order."""
    where = Path(tempfile.mkdtemp(dir=tmp))
    for path in (CORPUS_TOOL, READER, CHECK_TOOL):
        source = path.read_text()
        for target, old, new in edits:
            if target == path:
                source = source.replace(old, new)
        (where / path.name).write_text(source)
    return where


COUNTED = re.compile(r'counted_run: (\d+) lines of (\d+)\n\Z')
executed = []  # (lines, bound) per run of the corpus or check tool that ended normally


def call(tool, args, runner=RUNNER):
    p = subprocess.run([sys.executable, '-I', str(runner), str(tool), *map(str, args)], capture_output=True, text=True,
                       stdin=subprocess.DEVNULL)
    m = COUNTED.search(p.stderr)
    if m and tool.name in (CORPUS_TOOL.name, CHECK_TOOL.name):
        executed.append((int(m[1]), int(m[2])))
    return p.returncode, p.stdout, p.stderr[:m.start()] if m else p.stderr


def corpus_case(name, mutate, tmp):
    build, want, expect = CORPUS_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    where = tools(tmp, [e for e in (CAPPED.get(name), mutate) if e])
    status, out, err = call(where / CORPUS_TOOL.name, build(root))
    if status != want:
        return False, f'exit {status}, want {want}: {err.strip()[-200:]}'
    if want != 0:
        return expect in err, err.strip()[-160:]
    try:
        failed = [label for label, ok in expect(json.loads(out)) if not ok]
    except (ValueError, KeyError, IndexError, TypeError) as e:
        return False, f'output unreadable: {type(e).__name__}: {e}'
    return not failed, f'wrong: {failed}' if failed else 'as stated'


def item_parts(run, n=None):
    """What a faithful stock prints for the first n requests of a run: wire frames, log lines, returns."""
    reqs, texts = run['requests'][:n], run['texts']
    wire = run['wire'][:sum(len(q['reads']) for q in reqs)]
    logs = [texts[i] for q in reqs for i in [*q['lines'], q['result']]]
    returns = []
    for q in reqs:
        text = texts[q['result']][1]
        returns.append(bytes(int(x, 16) for x in text.split('params: ')[1].split()).hex() if 'params: ' in text
                       else 'None')
    return wire, logs, returns


def item_lines(name, parts):
    wire, logs, returns = parts
    return [f'== {name}', *(f'  wire {w}' for w in wire), *(f'  log {level} {text}' for level, text in logs),
            *(f'  return {k} {r}' for k, r in enumerate(returns))]


def mutant_parts(m, run):
    """What stock prints for a mutant: its run's requests before the changed one, then that one unanswered on every
    try, with its own data, five tries with retries and one without."""
    wire, logs, returns = item_parts(run, m['prefix'] - 1)
    q = m['requests'][-1]
    for n in (4, 3, 2, 1, 0) if q['retries_en'] else (0,):
        wire.append(f"f7{q['data']}cc")
        logs += [['INFO', f"retries = {n}, cmd = {hexlist(q['data'])}"],
                 ['INFO', f"cmd[{hexlist(q['data'])}] get response or timeout"]]
        logs += [['WARNING', f"do not get response, retries = {n}, cmd = b'x'"]] if n else []
    return wire, logs + [['INFO', 'cmd_485_send_data_with_response timeout']], returns + ['None']


def probe_output(corpus, mutants_as_runs=False):
    runs = {r['run']: r for r in corpus['runs']}
    lines = [x for r in corpus['runs'] for x in item_lines(r['run'], item_parts(r))]
    for m in corpus['mutants']:
        parts = item_parts(runs[m['of']], m['prefix']) if mutants_as_runs else mutant_parts(m, runs[m['of']])
        lines += item_lines(m['name'], parts)
    return lines


def in_section(name, text, new):
    """Lines with the first line holding text after section name's header replaced by new (or removed for None)."""
    def edit(lines):
        start = lines.index(f'== {name}')
        k = next(i for i in range(start, len(lines)) if text in lines[i])
        return lines[:k] + ([new] if new is not None else []) + lines[k + 1:]
    return edit


def replace_first(text, *new):
    def edit(lines):
        k = next(i for i, x in enumerate(lines) if text in x)
        return lines[:k] + list(new) + lines[k + 1:]
    return edit


def after_last(name, text, new):
    """Lines with new after the last line holding text in section name."""
    def edit(lines):
        start = lines.index(f'== {name}')
        end = next((i for i in range(start + 1, len(lines)) if lines[i].startswith('== ')), len(lines))
        k = max(i for i in range(start, end) if text in lines[i])
        return lines[:k + 1] + [new] + lines[k + 1:]
    return edit


def twice(c):
    c['mutants'].append(dict(c['mutants'][0]))


def unknown_kind(c):
    c['mutants'][0]['kind'] = 'other'


def mutant_input(key, value):
    def edit(c):
        c['mutants'][0]['requests'][-1][key] = value
    return edit


class CheckCase(NamedTuple):
    output_edit: Callable[[list[str]], list[str]] | None
    mutants_as_runs: bool
    status: int
    phrase: str
    corpus_edit: Callable[[dict], None] | None = None


CHECK_CASES = {
    'output holds': CheckCase(None, False, 0, 'all hold'),
    'a dropped answer taken': CheckCase(
        in_section('run_answer_dropped', 'cmd[0x81 0x4 0x0 0xe 0x2] get response or timeout',
                   f'  log WARNING {GOT}\n  log INFO cmd[0x81 0x4 0x0 0xe 0x2] get response or timeout'),
        False, 1, 'DIFFER run_answer_dropped: the changed request logged'),
    'a changed command logged as the run': CheckCase(
        in_section('run_command_changed', 'retries = 0, cmd = 0xff 0x4 0x0 0xf 0x1',
                   '  log INFO retries = 0, cmd = 0xff 0x4 0x0 0xe 0x1'),
        False, 1, 'DIFFER run_command_changed: the changed request logged'),
    'a retried request a frame short': CheckCase(
        in_section('run_retries_enabled', '  wire ', None), False, 1,
        'DIFFER run_retries_enabled: the changed request on the wire 4 times, not 5'),
    'a changed command answered': CheckCase(
        in_section('run_command_changed', 'send_data_with_response timeout',
                   '  log INFO cmd_485_send_data_with_response params: 0xf7 0xff'),
        False, 1, "DIFFER run_command_changed: the changed request's result"),
    'a changed command returns a frame': CheckCase(
        in_section('run_command_changed', '  return 0 ', '  return 0 f7ff'), False, 1,
        'DIFFER run_command_changed: the changed request returned f7ff'),
    'a mutant whose data is not hex': CheckCase(None, False, 2, 'unreadable', mutant_input('data', 'zz')),
    'a mutant whose class is no bool': CheckCase(None, False, 2, 'unreadable', mutant_input('retries_en', 'yes')),
    'a mutant whose timeout is no number': CheckCase(None, False, 2, 'unreadable', mutant_input('timeout', 'x')),
    'a changed command not on the wire': CheckCase(
        in_section('run_command_changed', '  wire ', '  wire f7ff04000e01cc'), False, 1, 'not as its data ff04000f01'),
    'a mutant breaks an earlier request': CheckCase(
        in_section('run_answer_dropped', '  wire ', '  wire f7ff04000e09cc'), False, 1,
        'wire: the requests before the changed one'),
    'a mutant short of returns': CheckCase(
        in_section('run_answer_dropped', '  return 1 ', None), False, 1, '1 returns and 2 results for 2 requests'),
    'a name used twice': CheckCase(None, False, 2, 'used twice', twice),
    'a mutant of an unknown kind': CheckCase(None, False, 2, "of kind 'other'", unknown_kind),
    'a wire frame differs': CheckCase(replace_first('  wire f7ff', '  wire f7ff04000e01cd'), False, 1,
                                      'DIFFER run: wire 0'),
    'an extra wire frame': CheckCase(after_last('run', '  wire f7', '  wire 00'), False, 1,
                                     'DIFFER run: wire: 7 printed'),
    'a try line differs': CheckCase(
        replace_first('get response or timeout', '  log INFO cmd[0x1] get response or timeout'), False, 1,
        'DIFFER run: tries 1'),
    'a result line missing': CheckCase(replace_first('send_data_with_response timeout'), False, 1,
                                       'DIFFER run: results'),
    'a return differs': CheckCase(replace_first('  return 1 ', '  return 1 00'), False, 1, 'DIFFER run: returns 1'),
    'other log lines left out': CheckCase(
        replace_first('  return 0 ', '  log INFO reactor noise', '  return 0 None'), False, 0, 'all hold'),
    'mutant holds': CheckCase(None, True, 1, 'DIFFER run_command_changed'),
    'mutant missing': CheckCase(lambda lines: lines[:lines.index('== run_answer_dropped')], False, 1,
                                'DIFFER run_answer_dropped: no such item'),
    'run missing': CheckCase(lambda lines: ['== other' if x == '== run' else x for x in lines], False, 1,
                             'no such item'),
}


def check_case(name, mutate, tmp):
    case = CHECK_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    where = tools(tmp, [mutate] if mutate else [])
    status, out, err = call(where / CORPUS_TOOL.name, [make_run(root)])
    if status != 0:
        return False, f'corpus exit {status}: {err.strip()[-160:]}'
    corpus = json.loads(out)
    lines = probe_output(corpus, case.mutants_as_runs)
    if case.corpus_edit:
        case.corpus_edit(corpus)
        out = json.dumps(corpus)
    (root / 'corpus.json').write_text(out)
    (root / 'probe.txt').write_text('\n'.join(case.output_edit(lines) if case.output_edit else lines) + '\n')
    status, out, err = call(where / CHECK_TOOL.name, [root / 'corpus.json', root / 'probe.txt'])
    return status == case.status and case.phrase in out + err, f'exit {status}: {(out + err).strip()[-200:]}'


DUMP_LINE = b"  chelper ERROR b'buf_len = 0x0'\n"
STOCK_OUT = (b'== run\n  wire f7ff04000e01cc\n  log INFO cmd[0xff 0x4 0x0 0xe 0x1] get response or timeout\n'
             + DUMP_LINE + b'  return 0 None\n')


def with_line(line):
    """STOCK_OUT with line after its c_helper dump."""
    return STOCK_OUT.replace(DUMP_LINE, DUMP_LINE + line + b'\n')


class DiffCase(NamedTuple):
    stock: bytes
    ours: bytes | None
    status: int
    phrase: str
    paths: int = 2


DIFF_CASES = {
    'dumps left out and counted': DiffCase(
        STOCK_OUT, STOCK_OUT.replace(DUMP_LINE, b"  chelper ERROR b'buf[12] = 0x6e'\n" + DUMP_LINE
                                     + b"  chelper ERROR b'buf_len = 0x13, msglen = 0x7'\n"),
        0, "c_helper's buffer dumps left out: stock 1, ours 3"),
    'dumps taken out of an item': DiffCase(STOCK_OUT, STOCK_OUT.replace(DUMP_LINE, b''), 1,
                                           'DIFFER run: buffer dumps in stock, none in ours'),
    'dumps added to an item that has none': DiffCase(STOCK_OUT.replace(DUMP_LINE, b''), STOCK_OUT, 1,
                                                     'DIFFER run: buffer dumps in ours, none in stock'),
    'dumps moved to another item': DiffCase(b'== a\n' + DUMP_LINE + b'== b\n' + DUMP_LINE,
                                            b'== a\n' + DUMP_LINE + DUMP_LINE + b'== b\n', 1,
                                            'DIFFER b: buffer dumps in stock, none in ours'),
    'a dump before the first item': DiffCase(STOCK_OUT, DUMP_LINE + STOCK_OUT, 1,
                                             'DIFFER ours line 1: a buffer dump before the first item'),
    "a dump before stock's first item": DiffCase(DUMP_LINE + STOCK_OUT, STOCK_OUT, 1,
                                                 'DIFFER stock line 1: a buffer dump before the first item'),
    'an item named twice': DiffCase(STOCK_OUT * 2, STOCK_OUT * 2, 2, "item b'run' named twice"),
    'a line next to a dump differs': DiffCase(STOCK_OUT, STOCK_OUT.replace(b'  return 0 None', b'  return 0 f7'), 1,
                                              '+  return 0 f7'),
    'a dump at another level': DiffCase(STOCK_OUT, with_line(b"  chelper WARNING b'buf_len = 0x0'"), 1,
                                        "+  chelper WARNING b'buf_len = 0x0'"),
    "a dump as the module's line": DiffCase(STOCK_OUT, with_line(b"  log ERROR b'buf_len = 0x0'"), 1,
                                            "+  log ERROR b'buf_len = 0x0'"),
    'a dump inside another line': DiffCase(STOCK_OUT, with_line(b"  log INFO x  chelper ERROR b'buf_len = 0x0'"), 1,
                                           "+  log INFO x  chelper ERROR b'buf_len = 0x0'"),
    'a dump with more after it': DiffCase(STOCK_OUT, with_line(b"  chelper ERROR b'buf_len = 0x0' x"), 1,
                                          "+  chelper ERROR b'buf_len = 0x0' x"),
    "another of c_helper's lines": DiffCase(
        STOCK_OUT, with_line(b"  chelper ERROR b'crc = 0x1, msgcrc8 = 0x2, buf_len = 0x0'"), 1,
        "+  chelper ERROR b'crc = 0x1, msgcrc8 = 0x2, buf_len = 0x0'"),
    'a padded number': DiffCase(STOCK_OUT, with_line(b"  chelper ERROR b'buf_len = 0x00'"), 1,
                                "+  chelper ERROR b'buf_len = 0x00'"),
    'a padded index': DiffCase(STOCK_OUT, with_line(b"  chelper ERROR b'buf[012] = 0x6e'"), 1,
                               "+  chelper ERROR b'buf[012] = 0x6e'"),
    'another indent': DiffCase(STOCK_OUT, with_line(b" chelper ERROR b'buf_len = 0x0'"), 1,
                               "+ chelper ERROR b'buf_len = 0x0'"),
    'an upper-case hex digit': DiffCase(STOCK_OUT, with_line(b"  chelper ERROR b'buf[12] = 0x6E'"), 1,
                                        "+  chelper ERROR b'buf[12] = 0x6E'"),
    '--diff with a path short': DiffCase(STOCK_OUT, STOCK_OUT, 2, 'usage: bus_replay_check.py', 1),
    '--diff with a path too many': DiffCase(STOCK_OUT, STOCK_OUT, 2, 'usage: bus_replay_check.py', 3),
    'bytes no text holds': DiffCase(STOCK_OUT + b'  log INFO \xff\n', STOCK_OUT + b'  log INFO \xfe\n', 1,
                                    '+  log INFO \\xfe'),
    'a carriage return': DiffCase(STOCK_OUT, STOCK_OUT.replace(b'None\n', b'None\r\n'), 1,
                                  'DIFFER: ours is not stock'),
    'an output missing': DiffCase(STOCK_OUT, None, 2, 'unreadable'),
}


def diff_case(name, mutate, tmp):
    case = DIFF_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    where = tools(tmp, [mutate] if mutate else [])
    (root / 'stock.txt').write_bytes(case.stock)
    if case.ours is not None:
        (root / 'ours.txt').write_bytes(case.ours)
    paths = [root / 'stock.txt', root / 'ours.txt', root / 'ours.txt'][:case.paths]
    status, out, err = call(where / CHECK_TOOL.name, ['--diff', *paths])
    return status == case.status and case.phrase in out + err, f'exit {status}: {(out + err).strip()[-200:]}'


STUB_RUN = ('#!/bin/bash\necho "stub run.sh: podman says no" >&2\n'
            'echo "== run"; echo "  chelper ERROR b\'buf_len = 0x0\'"\n'
            '[ "$1" != tests/harness/ours.py ] || echo "  chelper ERROR b\'buf_len = 0x1\'"\n'
            '[ -z "${K2_CHELPER:-}" ] || [ "${K2_CHELPER##*/}" = dumps.so ] || echo "chelper ${K2_CHELPER##*/}"\n'
            'exit "${STUB_STATUS:-0}"\n')
EMPTY_CORPUS = {'format': 'bus-replay-corpus 1', 'runs': [], 'mutants': []}


class ScriptCase(NamedTuple):
    args: list[str]
    stub_status: int
    status: int
    phrase: str
    stub_line_shown: bool


SCRIPT_CASES = {'run.sh fails': ScriptCase([], 3, 3, '', True),
                'run.sh passes': ScriptCase([], 0, 0, 'bus replay passes', False),
                '--rust adds a leg': ScriptCase(['--rust', 'x.so'], 0, 1, 'chelper x.so', True),
                '--rust passes on dumps alone': ScriptCase(['--rust', 'dumps.so'], 0, 0, 'left out: stock 1, ours 2',
                                                           False),
                'an unknown option': ScriptCase(['--other'], 0, 2, 'usage:', False)}


def script_case(name, mutate, tmp):
    case = SCRIPT_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    tree, scratch = root / 'tree', root / 'tmp'
    for d in (tree / 'tests/harness', tree / 'tests/klipper', scratch):
        d.mkdir(parents=True)
    (tree / 'tests/harness/run.sh').write_text(STUB_RUN)
    (tree / 'tests/harness/run.sh').chmod(0o755)
    for tool in (CHECK_TOOL, CORPUS_TOOL, READER):
        shutil.copy(tool, tree / 'tests/harness' / tool.name)
    (tree / 'tests/klipper/serial_485_wrapper_replay.json').write_text(json.dumps(EMPTY_CORPUS))
    source = SCRIPT.read_text()
    (tree / 'tests/klipper' / SCRIPT.name).write_text(source.replace(mutate[1], mutate[2]) if mutate else source)
    env = {**{k: v for k, v in os.environ.items() if k not in ('K2_KEEP_TMP', 'K2_CHELPER')}, 'TMPDIR': str(scratch),
           'STUB_STATUS': str(case.stub_status)}
    p = subprocess.run(['bash', str(tree / 'tests/klipper' / SCRIPT.name), 'py', *case.args], capture_output=True, text=True,
                       env=env, stdin=subprocess.DEVNULL)
    left = sorted(x.name for x in scratch.iterdir())
    both = p.stdout + p.stderr
    ok = (p.returncode == case.status and ('stub run.sh: podman says no' in p.stderr) == case.stub_line_shown
          and not left and case.phrase in both)
    return ok, f'exit {p.returncode}, output {both.strip()[-100:]!r}, left {left}'


class RunnerCase(NamedTuple):
    body: str
    status: int
    phrase: str


RUNNER_CASES = {
    'a FIFO opened': RunnerCase("open(sys.argv[1], 'rb').close()", 97, 'a FIFO opened without O_NONBLOCK'),
    'a run past the bound': RunnerCase('for _ in range(int(sys.argv[2]) // 2):\n    pass', 98,
                                       'lines executed, the bound'),
}


def runner_case(name, mutate, tmp):
    """A stand-in tool, given a FIFO and the bound, under the runner or its mutant; the FIFO has a writer while it
    runs, so an open the runner lets through returns at once instead of waiting."""
    case = RUNNER_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    fifo, tool, runner = root / 'fifo', root / 'standin.py', root / RUNNER.name
    os.mkfifo(fifo)
    tool.write_text(f'import os, sys\n{case.body}\n')
    source = RUNNER.read_text()
    runner.write_text(source.replace(mutate[1], mutate[2]) if mutate else source)
    bound = re.search(r'^STEPS = ([0-9_]+)', source, re.M)
    held = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
    try:
        status, _, err = call(tool, [fifo, int(bound[1]) if bound else 0], runner)
    finally:
        os.close(held)
    return status == case.status and case.phrase in err, f'exit {status}: {err.strip()[-160:]}'


class Mutant(NamedTuple):
    rule: str
    path: Path
    text: str
    replacement: str
    case: str


MUTANTS = [
    Mutant('a FIFO does not block', READER, ' | os.O_NONBLOCK', '', 'klippy.log a FIFO'),
    Mutant('only a regular file', READER, 'if not stat.S_ISREG(os.fstat(fd).st_mode):', 'if False:',
           'klippy.log a FIFO'),
    Mutant('no link followed', READER, ' | os.O_NOFOLLOW', '', 'klippy.log a link'),
    Mutant('records over the cap refused', READER, 'if len(data) > cap:', 'if False:', 'record over the cap'),
    Mutant('stamps read, not guessed', READER,
           "raise Refused(f'klippy.log:{number}: stamp {when!r} unreadable') from None", 'continue',
           'a stamp no calendar has'),
    Mutant('no device read inside a frame', CORPUS_TOOL, '        elif pending:\n', '        elif False:\n',
           'device read inside a klippy frame'),
    Mutant("no device read before klippy's first", CORPUS_TOOL, '        elif not frames:\n', '        elif False:\n',
           "device read before klippy's first frame"),
    Mutant('rs485.log lines read whole', CORPUS_TOOL, "        if m is None:\n            raise Refused(f'rs485.log",
           "        if False:\n            raise Refused(f'rs485.log", 'rs485.log line unreadable'),
    Mutant('bin and log agree', CORPUS_TOOL, "if [f['frame'] for f in frames] != wire:", 'if False:',
           'bin and log disagree'),
    Mutant('a frame per try', CORPUS_TOOL, 'if len(tries) != len(frames):', 'if False:', 'more frames than tries'),
    Mutant('each frame holds its data', CORPUS_TOOL, "if f['frame'][1:-1] != r['data']:", 'if False:',
           'frame of other data'),
    Mutant('first tries are 0 or 4', CORPUS_TOOL, 'elif n not in (0, 4):', 'elif False:', 'first try with retries = 2'),
    Mutant('one try at a time', CORPUS_TOOL, "            elif state != 'idle':\n", '            elif False:\n',
           'a try before the last ended'),
    Mutant('answers inside a try', CORPUS_TOOL, "if state != 'in_try' or current['tries'][-1]['got'] is not None:",
           'if False:', 'an answer outside a try'),
    Mutant('retry notices after an unanswered try', CORPUS_TOOL,
           "if state != 'wait_next' or int(m[1]) != current['tries'][-1]['n']:", 'if False:',
           'a retry notice out of place'),
    Mutant('results fit their last try', CORPUS_TOOL, "if (returned is None) != (r['tries'][-1]['got'] is None):",
           'if False:', 'a result that does not fit'),
    Mutant("results are frames of the request's key", CORPUS_TOOL,
           "or reply_key(returned) != request_key(r['data'])):", '):', 'a result of another key'),
    Mutant('equal waits', CORPUS_TOOL, 'if waits and max(waits) - min(waits) > WAIT_SPREAD:', 'if False:',
           'unequal waits'),
    Mutant('answers before the observed wait', CORPUS_TOOL, 'if any(d >= timeout for d in delays):', 'if False:',
           'an answer later than the wait'),
    Mutant('a result per request', CORPUS_TOOL, 'if not len(reqs) <= len(results) <= len(reqs) + (cut is not None):',
           'if False:', 'a result too many'),
    Mutant("a cut request's result is a timeout", CORPUS_TOOL,
           'if len(results) > len(reqs) and results[-1][1][1] is not None:', 'if False:',
           'cut request with an answer as result'),
    Mutant('an answered request needed', CORPUS_TOOL, 'if first_answered is None:', 'if False:', 'no answered request'),
    Mutant('a request to enable retries on needed', CORPUS_TOOL, 'if first_bare is None:', 'if False:',
           'no request to enable retries on'),
    Mutant('retries enabled where they were off', CORPUS_TOOL, "if not q['retries_en'] and not any(q['reads'])",
           "if not any(q['reads'])", 'no request to enable retries on'),
    Mutant('retries enabled where no device bytes came', CORPUS_TOOL,
           "if not q['retries_en'] and not any(q['reads'])", "if not q['retries_en']",
           'no request to enable retries on'),
    Mutant('rs485.bin read as whole frames', CORPUS_TOOL,
           'if data[i] != 0xf7 or i + 3 > len(data) or i + 3 + data[i + 2] > len(data):', 'if False:',
           'rs485.bin not whole frames'),
    Mutant('klippy bytes start frames', CORPUS_TOOL, '            if pending and pending[0] != 0xf7:\n',
           '            if False:\n', 'klippy bytes outside a frame'),
    Mutant('rs485.log ends between frames', CORPUS_TOOL, "    if pending:\n        raise Refused('rs485.log ends",
           "    if False:\n        raise Refused('rs485.log ends", 'rs485.log ends inside a frame'),
    Mutant('retries go on with their data', CORPUS_TOOL,
           "if data != current['data'] or n != current['tries'][-1]['n'] - 1:",
           "if n != current['tries'][-1]['n'] - 1:", 'a retry of other data'),
    Mutant('retries count down by one', CORPUS_TOOL,
           "if data != current['data'] or n != current['tries'][-1]['n'] - 1:", "if data != current['data']:",
           'a retry that skips a count'),
    Mutant('try endings carry their data', CORPUS_TOOL, "if state != 'in_try' or hexbytes(m[1]) != current['data']:",
           "if state != 'in_try':", 'a try ending of other data'),
    Mutant('requests reach their command byte', CORPUS_TOOL, 'if len(data) <= CMD:', 'if False:',
           'a request shorter than its command byte'),
    Mutant('a rate above 0 read', CORPUS_TOOL, 'if rate <= 0:', 'if False:', 'a quoted FAKETIME rate'),
    Mutant('unanswered tries wait', CORPUS_TOOL, 'if any(w <= 0 for w in waits):', 'if False:',
           'an unanswered try that did not wait'),
    Mutant('run names unique', CORPUS_TOOL, "if len({r['run'] for r in runs}) != len(runs):", 'if False:',
           'two runs, one name'),
    Mutant('a0 keys without the address', CORPUS_TOOL, 'return (None if frame[4] == 0xa0 else frame[1]), frame[4]',
           'return frame[1], frame[4]', 'base shape'),
    Mutant("offsets on klippy's clock", CORPUS_TOOL, "round((stamp - frames[-1]['at']) * rate, 6)",
           "round(stamp - frames[-1]['at'], 6)", 'base shape'),
    Mutant('slow answers get room', CORPUS_TOOL, 'max(ANSWERED_TIMEOUT, round(ANSWER_MARGIN * max(delays), 3))',
           'ANSWERED_TIMEOUT', 'base shape'),
    Mutant('the cut request left out', CORPUS_TOOL, "return out, (out.pop() if state != 'idle' else None)",
           'return out, None', 'base shape'),
    Mutant('mutants change an input', CORPUS_TOOL, '    data[CMD] ^= 1\n', '', 'base shape'),
    Mutant('wire compared', CHECK_TOOL, "(('wire', got['wire']), ", '(', 'a wire frame differs'),
    Mutant('counts compared', CHECK_TOOL, '        if len(have) != len(want[part]):\n', '        if False:\n',
           'an extra wire frame'),
    Mutant('try lines compared', CHECK_TOOL, "('tries', tries), ", '', 'a try line differs'),
    Mutant('results compared', CHECK_TOOL, "('results', results), ", '', 'a result line missing'),
    Mutant('returns compared', CHECK_TOOL, ", ('returns', got['returns'])", '', 'a return differs'),
    Mutant('only module lines compared', CHECK_TOOL, '        if kind is not None:\n', '        if True:\n',
           'other log lines left out'),
    Mutant('a missing mutant fails', CHECK_TOOL,
           "    if got is None:\n        return 'no such item in the output'\n    n = m['prefix']",
           "    if got is None:\n        return None\n    n = m['prefix']", 'mutant missing'),
    Mutant('mutant heads compared', CHECK_TOOL, '        if have[part][:len(want)] != want:\n', '        if False:\n',
           'a mutant breaks an earlier request'),
    Mutant('mutant return counts', CHECK_TOOL, "    if len(have['returns']) != n or len(have['results']) != n:\n",
           '    if False:\n', 'a mutant short of returns'),
    Mutant('the change on the wire', CHECK_TOOL, "    if any(frame[2:-2] != q['data'] for frame in last_wire):\n",
           '    if False:\n', 'a changed command not on the wire'),
    Mutant('a frame per changed try', CHECK_TOOL, '    if len(last_wire) != count:\n', '    if False:\n',
           'a retried request a frame short'),
    Mutant('changed tries logged unanswered', CHECK_TOOL, '    if printed != shapes:\n', '    if False:\n',
           'a dropped answer taken'),
    Mutant('changed tries logged with their data', CHECK_TOOL, '    if printed != shapes:\n', '    if False:\n',
           'a changed command logged as the run'),
    Mutant('a changed request ends in a timeout', CHECK_TOOL, '    if result is None or result[1][1] is not None:\n',
           '    if False:\n', 'a changed command answered'),
    Mutant('a changed request returns None', CHECK_TOOL, "    if have['returns'][-1] != 'None':\n", '    if False:\n',
           'a changed command returns a frame'),
    Mutant('mutant data read as hex', CHECK_TOOL, "            bytes.fromhex(last['data'])\n", '',
           'a mutant whose data is not hex'),
    Mutant('mutant classes are bools', CHECK_TOOL, " or not isinstance(last['retries_en'], bool)", '',
           'a mutant whose class is no bool'),
    Mutant('mutant timeouts are numbers', CHECK_TOOL, " or not isinstance(last['timeout'], (int, float))", '',
           'a mutant whose timeout is no number'),
    Mutant('names used once', CHECK_TOOL, '        if len(set(names)) != len(names):\n', '        if False:\n',
           'a name used twice'),
    Mutant('mutant kinds known', CHECK_TOOL,
           "            if (m['kind'] not in ('answer_dropped', 'command_changed', 'retries_enabled') or m['of']",
           "            if (m['of']", 'a mutant of an unknown kind'),
    Mutant('a dump ends', READER, "    if dump is not None:\n        raise Refused('klippy.log: a config dump without",
           "    if False:\n        raise Refused('klippy.log: a config dump without", 'an unterminated dump'),
    Mutant("run.sh's stderr shown on a failure", SCRIPT,
           '''  if [ "$status" != 0 ] && [ -s "$OUT/stderr" ]; then echo "== tests/harness/run.sh's stderr" >&2; '''
           'cat -- "$OUT/stderr" >&2; fi\n', '', 'run.sh fails'),
    Mutant('the scratch removed', SCRIPT, 'else rm -rf -- "$OUT"; fi', 'else true; fi', 'run.sh passes'),
    Mutant('--rust runs its leg', SCRIPT, 'if [ -n "$RUST" ]; then', 'if false; then', '--rust adds a leg'),
    Mutant('opens of a FIFO stopped', RUNNER, 'def open_(file, *args, **kwargs):\n    guard(file)\n',
           'def open_(file, *args, **kwargs):\n', 'a FIFO opened'),
    Mutant('runs stopped at the bound', RUNNER, '    if steps >= STEPS:\n', '    if False:\n', 'a run past the bound'),
    Mutant('ours held less the dumps', SCRIPT,
           'python3 tests/harness/bus_replay_check.py --diff "$OUT/stock.txt" "$OUT/ours.txt"',
           'diff "$OUT/stock.txt" "$OUT/ours.txt"', 'run.sh passes'),
    Mutant('the --rust leg held less the dumps', SCRIPT,
           'python3 tests/harness/bus_replay_check.py --diff "$OUT/stock.txt" "$OUT/ours_rust.txt"',
           'diff "$OUT/stock.txt" "$OUT/ours_rust.txt"', '--rust passes on dumps alone'),
    Mutant('dumps left out', CHECK_TOOL, '        if not NOISE.fullmatch(line):\n', '        if True:\n',
           'dumps left out and counted'),
    Mutant('dumps held where stock has them', CHECK_TOOL, '        if s and not o:\n', '        if False:\n',
           'dumps taken out of an item'),
    Mutant('dumps held where stock has none', CHECK_TOOL, '        elif o and not s:\n', '        elif False:\n',
           'dumps added to an item that has none'),
    Mutant('dumps counted in their own item', CHECK_TOOL, 'items[name] += 1', 'items[next(iter(items))] += 1',
           'dumps moved to another item'),
    Mutant('presence held per item, not per output', CHECK_TOOL, 'stock_items[name], ours_items[name], ',
           'sum(stock_items.values()), sum(ours_items.values()), ', 'dumps moved to another item'),
    Mutant('a dump before the first item fails', CHECK_TOOL, 'strays.append(number)', 'pass',
           'a dump before the first item'),
    Mutant("stock's dumps before the first item fail", CHECK_TOOL, "(('stock', stock_strays), ('ours', ours_strays))",
           "(('ours', ours_strays),)", "a dump before stock's first item"),
    Mutant('items named once', CHECK_TOOL, '                if name in items:\n', '                if False:\n',
           'an item named twice'),
    Mutant('dumps counted per side', CHECK_TOOL, 'stock {stock_dumps}, ours {ours_dumps}',
           'stock {stock_dumps}, ours {stock_dumps}', 'dumps left out and counted'),
    Mutant('the other lines compared', CHECK_TOOL, '    if stock == ours:\n', '    if len(stock) == len(ours):\n',
           'a line next to a dump differs'),
    Mutant('every other difference printed', CHECK_TOOL,
           "            print(line.decode('utf-8', 'backslashreplace'))\n", '            pass\n',
           'a line next to a dump differs'),
    Mutant('dumps at ERROR only', CHECK_TOOL, '  chelper ERROR b', '  chelper [A-Z]+ b', 'a dump at another level'),
    Mutant("dumps on c_helper's lines only", CHECK_TOOL, '  chelper ERROR b', '  [a-z]+ ERROR b',
           "a dump as the module's line"),
    Mutant("dumps matched from the line's start", CHECK_TOOL, 'NOISE.fullmatch(line)', 'NOISE.search(line)',
           'a dump inside another line'),
    Mutant("dumps matched to the line's end", CHECK_TOOL, 'NOISE.fullmatch(line)', 'NOISE.match(line)',
           'a dump with more after it'),
    Mutant('only the dump shapes left out', CHECK_TOOL, "b'(?:{DUMP})'", "b'.*'", "another of c_helper's lines"),
    Mutant('numbers as C prints them', CHECK_TOOL, "C_HEX = '0x(?:0|[1-9a-f][0-9a-f]*)'", "C_HEX = '0x[0-9a-f]+'",
           'a padded number'),
    Mutant('indexes as C prints them', CHECK_TOOL, r'buf\[(?:0|[1-9][0-9]*)\]', r'buf\[[0-9]+\]', 'a padded index'),
    Mutant("c_helper's indent exact", CHECK_TOOL, '"  chelper', r'"\s*chelper', 'another indent'),
    Mutant('hex digits in lower case', CHECK_TOOL, '[1-9a-f][0-9a-f]*', '[1-9a-fA-F][0-9a-fA-F]*',
           'an upper-case hex digit'),
    Mutant('--diff takes two paths', CHECK_TOOL, ' and len(argv) == 3:', ':', '--diff with a path too many'),
    Mutant('--diff never read as a corpus', CHECK_TOOL, " or argv[0] == '--diff':", ':', '--diff with a path short'),
    Mutant('bytes compared, not text', CHECK_TOOL, "    lines = read(path).split(b'\\n')\n",
           "    lines = read(path).decode('utf-8', 'replace').encode().split(b'\\n')\n", 'bytes no text holds'),
    Mutant('lines split at newlines only', CHECK_TOOL, "    lines = read(path).split(b'\\n')\n",
           '    lines = read(path).splitlines()\n', 'a carriage return'),
    Mutant('unreadable outputs refused', CHECK_TOOL,
           "    except (Refused, ValueError) as e:\n        print(f'unreadable: {e}'",
           "    except ZeroDivisionError as e:\n        print(f'unreadable: {e}'", 'an output missing'),
    Mutant('unknown options refused', SCRIPT, 'elif [ $# != 1 ]; then', 'elif false; then', 'an unknown option'),
]
RUNNERS = [(CORPUS_CASES, corpus_case, 'corpus'), (CHECK_CASES, check_case, 'check'), (DIFF_CASES, diff_case, 'diff'),
           (SCRIPT_CASES, script_case, 'script'), (RUNNER_CASES, runner_case, 'runner')]


def main():
    failed = 0
    with tempfile.TemporaryDirectory(prefix='bus_replay_selftest.') as tmp:
        for cases, runner, label in RUNNERS:
            for name in cases:
                ok, detail = runner(name, None, tmp)
                failed += not ok
                print(f'{"ok  " if ok else "FAIL"} {label} {name}: {detail}')
        most, bound = max(executed, default=(0, 0))
        print(f'lines executed by a good tool run: at most {most} of the bound {bound}')
        for m in MUTANTS:
            count = m.path.read_text().count(m.text)
            run_case = next(runner for cases, runner, _ in RUNNERS if m.case in cases)
            held, detail = run_case(m.case, (m.path, m.text, m.replacement), tmp)
            ok = count == 1 and not held
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} mutant {m.rule!r}: case {m.case!r} fails under it '
                  f'({detail if count == 1 else f"its text found {count} times"})')
    print(f'{failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
