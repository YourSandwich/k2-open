"""Self-test for rack_corpus.py, replay_check.py and tests/klipper/filament_rack_wrapper_replay.sh, no podman: synthetic run
dirs and drive.py records, one change per case with the exit status and output it must give; then each rule's mutant
must fail its case. The tools run under tests/harness/counted_run.py, so a FIFO wait or a run past its line bound ends in an
exit of its own; the script cases run bash without it, so a hang there shows as a selftest that does not end.
usage: python3 tests/harness/replay_selftest.py   (Python 3.12 or later, which tests/harness/counted_run.py needs)
"""
import json, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
CORPUS_TOOL, CHECK_TOOL, RUNNER = HERE / 'rack_corpus.py', HERE / 'replay_check.py', HERE / 'counted_run.py'
SCRIPT = HERE.parents[1] / 'tests' / 'klipper' / 'filament_rack_wrapper_replay.sh'
ROOTFS_DB = 'etc/sysConfig/defData/material/F008_material_database.json'
STAMP = '2026-11-12 18:12:38,131'
LAMBDA, CONNECT, RESPOND = 'gcode:<lambda>:186', 'klippy:_connect:258', 'gcode:respond_info:453'
UNKNOWN = 'failed to obtain consumable type'
DB_TEXT = '{"result": {"list": []}}'


def line(level, logger, text):
    return f'[{level}] {STAMP} [root] [{logger}] {text}'


def info(text):
    return line('INFO', LAMBDA, text)


def warn(text, logger=LAMBDA):
    return line('WARNING', logger, text)


def respond(text):
    return line('INFO', RESPOND, text)


DUMP = [line('INFO', 'klippy:set_rollover_info:294', '===== Config file ====='), '[filament_rack]', 'not_pin = !PA5', '',
        '[motor_control]', 'switch = 1', '=======================']
HEAD = [*DUMP, line('INFO', 'filament_rack:load_config:3', '[filament rack] not_pin: !PA5'), warn(UNKNOWN, CONNECT),
        info('box: ready')]
S2 = [*HEAD, respond('max_volumetric_speed: 16'), info('get material extrusion speed: 6'), info('flush_velocity: 6.67'),
      info('save: color: 0ff1e1e, type: 000003'), respond('max_volumetric_speed: 16'),
      info('get material extrusion speed: 6'), info('[box] cut sensor detected'),
      info('save: color: 0000000, type: 006002'), respond('max_volumetric_speed: 23'),
      info('get material extrusion speed: 9'), info('box: end')]
RACK_DATA = "{'vender': '-1', 'color_value': '-1', 'material_type': '-1'}"
HYS = (f'hys: remain_material.color: -1, remain_material.type: -1, filament_rack_data: {RACK_DATA}, remain_max_temp = '
       '220, remain_temp = 220, current_max_temp = 220, current_temp = 220, ')
REPLY = 'hys: flush_length: 140, length_list: [90, 70], temp: 220, max_temp: 220'
BOX_FLUSH = [info(t) for t in (
    'set target max temp', 'restore velocity_factor=1.2', 'restore velocity=360', 'check_and_extrude extrude: 18.0, '
    'velocity: 360', 'restore velocity=432.0', 'check_and_extrude extrude: 72.0, velocity: 432.0', 'restore target temp',
    'restore velocity_factor=1', 'restore velocity=360', 'check_and_extrude extrude: 14.0, velocity: 360',
    'restore velocity=360', 'check_and_extrude extrude: 56.0, velocity: 360')]


def s1_log(box=BOX_FLUSH):
    return [*HEAD, info('save: color: -1, type: -1'), warn(UNKNOWN), info('box: between'), *[warn(UNKNOWN)] * 7,
            info(HYS), respond(REPLY), *box, info('save: color: -1, type: -1'), warn(UNKNOWN), info('box: end')]


S1 = s1_log()
NOT_PIN = line('INFO', 'filament_rack:load_config:3', '[filament rack] not_pin: !PA5')


def status(color, type_, velocity):
    return {'color_value': '-1', 'material_type': '-1', 'remain_material_color': color,
            'remain_material_type': type_, 'remain_material_velocity': velocity, 'vender': '-1'}


def frame(addr, body=b'\x00\x0a\x5c'):
    return bytes([0xf7, addr, len(body)]) + body


def make_run(root, name, log, ready, disconnect, end, db=None, client=(), bus=b'', rx=b''):
    run = root / name
    (run / 'userdata/box').mkdir(parents=True)
    (run / 'userland').mkdir()
    (run / 'klippy.log').write_text('\n'.join(log) + '\n')
    (run / 'status-1-ready.json').write_text(json.dumps({'filament_rack': ready}))
    (run / 'status-2-disconnect.json').write_text(json.dumps({'filament_rack': disconnect}))
    (run / 'userdata/box/remain_material_data.json').write_text(
        json.dumps({'remain_material': {'color': end[0], 'type': end[1]}}))
    if db is not None:
        (run / 'userdata/box/material_database.json').write_text(db)
    (run / 'userland/gcode.jsonl').write_text(''.join(
        json.dumps({'t': 1.0, 'method': 'gcode/script', 'params': {'script': s}}) + '\n' for s in client))
    (run / 'rs485.bin').write_bytes(bus)
    (run / 'rs485.rx').write_bytes(rx)
    return run


def s2(root, name='s2', log=S2, db=DB_TEXT, end=('0000000', '006002'), **kw):
    return make_run(root, name, log, status(None, None, 360), status('0000000', '006002', 575.0), end, db=db, **kw)


def s1(root, name='s1', log=S1, **kw):
    kw.setdefault('client', ('FILAMENT_RACK_FLUSH',))
    return make_run(root, name, log, status(None, None, 360), status('-1', '-1', 360), ('-1', '-1'), **kw)


def stage(root, seed, *runs):
    rootfs = root / 'rootfs'
    (rootfs / ROOTFS_DB).parent.mkdir(parents=True, exist_ok=True)
    (rootfs / ROOTFS_DB).write_text(DB_TEXT)
    return ['--rootfs', str(rootfs), '--stage', 'st', seed, *map(str, runs)]


def swap(log, old, new):
    return [new if text == old else text for text in log]


def row(corpus, kind):
    return next(r for r in corpus['stages'][0]['counts'] if r['kind'].startswith(kind))


def check_s2(c):
    st = c['stages'][0]
    ev = st['events']
    return [
        ('kinds', [e['kind'] for e in ev] == ['init', 'find_objs', 'save', 'save']),
        ('name', ev[2]['name'] == 'RemainMaterial.save/st_3'),
        ('save lines', ev[2]['expect_lines'] == [['INFO', 'save: color: 0ff1e1e, type: 000003'],
                                                 ['RESPOND', 'max_volumetric_speed: 16'],
                                                 ['INFO', 'get material extrusion speed: 6']]),
        ('ready lines', ev[1]['expect_lines'] == [['WARNING', UNKNOWN]]),
        ('save inputs', ev[3]['inputs'] == {'remain': ['0ff1e1e', '000003'], 'db': 'rootfs',
                                            'args': ['0000000', '006002']}),
        ('init inputs', ev[0]['inputs'] == {'remain': None, 'db': 'rootfs'}),
        ('config', st['config'] == {'not_pin': '!PA5'} and st['sections'] == {'motor_control': {'switch': '1'}}),
        ('statuses', [e['expect_status'] for e in ev] == [None, status(None, None, 360), None,
                                                          status('0000000', '006002', 575.0)]),
        ('source', list(ev[0]['source'].values()) == [[8]]),
        ('box getter lines', row(c, 'getter lines')['found'] == 2),
        ('mutants', len(st['mutants']) == 3 and all(m['inputs'] != e['inputs'] for m, e in zip(st['mutants'], ev))
         and st['mutants'][0]['inputs']['config'] == {'not_pin': 'PA0'}),
    ]


def check_s1(c):
    ev = c['stages'][0]['events']
    flush = ev[-1]
    return [
        ('kinds', [e['kind'] for e in ev] == ['init', 'find_objs', 'save', 'flush']),
        ('flush lines', flush['expect_lines'] == [*[['WARNING', UNKNOWN]] * 7, ['INFO', HYS], ['RESPOND', REPLY],
                                                  ['INFO', 'save: color: -1, type: -1'], ['WARNING', UNKNOWN]]),
        ('flush inputs', flush['inputs'] == {'remain': ['-1', '-1'], 'db': None, 'lengths': [90, 70],
                                             'rack_data': {'vender': '-1', 'color_value': '-1', 'material_type': '-1'}}),
        ('flush status', flush['expect_status'] == status('-1', '-1', 360)),
        ('box calls', flush['expect_box_calls'] == [{'length': 90.0, 'velocity': 360.0, 'first': True},
                                                    {'length': 70.0, 'velocity': 360.0, 'first': False}]),
        ('mutants', [m['name'].split('/')[1] for m in c['stages'][0]['mutants']]
         == ['st_1_mutant', 'st_2_mutant', 'st_3_mutant', 'st_4_mutant', 'st_4_rack_data_mutant']
         and c['stages'][0]['mutants'][-1]['inputs']['rack_data']['material_type'] == '006002'),
        ('client', row(c, 'FILAMENT_RACK_FLUSH (1 sent')['found'] == 1),
        ('box getter lines', row(c, 'getter lines')['found'] == 0),
    ]


def after(log, anchor, *new):
    k = log.index(anchor)
    return log[:k + 1] + list(new) + log[k + 1:]


def without(log, *texts):
    return [x for x in log if x not in texts]


def edited(run, name, text):
    (run / name).write_text(text)
    return run


def link_inside(run):
    (run / 'userdata').rename(run / 'userdata_real')
    (run / 'userdata').symlink_to(run / 'userdata_real')
    return run


LONG = "{'vender': '-1', 'color_value': '-1', 'material_type': '-1', 'pad': '" + 'x' * 5000 + "'}"
SECOND_DUMP = [DUMP[0], '[filament_rack]', 'not_pin = !PA6', DUMP[-1]]


CORPUS_CASES = {
    'stage 2 shape': (lambda r: stage(r, 'rootfs-db', s2(r)), 0, check_s2),
    'stage 1 shape': (lambda r: stage(r, 'none', s1(r)), 0, check_s1),
    'two equal runs': (lambda r: stage(r, 'none', s1(r), s1(r, 'b')), 0,
                       lambda c: [('sources', all(len(e['source']) == 2 for e in c['stages'][0]['events']))]),
    'frames to and from 0x11': (lambda r: stage(r, 'rootfs-db', s2(r, bus=b'\x00' + frame(1) + frame(0x11) + frame(2)
                                                                      + b'\xf7\x11\x05\x00',
                                                                  rx=frame(0x11) + frame(0x11))), 0,
                                lambda c: [('to', row(c, 'bus frames to')['found'] == 1),
                                           ('from', row(c, 'bus frames from')['found'] == 2)]),
    'runs differ': (lambda r: stage(r, 'none', s1(r), s1(r, 'b', log=[*S1, warn(UNKNOWN)])), 2, 'differ from'),
    'seeded database changed': (lambda r: stage(r, 'rootfs-db', s2(r, db='{}')), 2, "is not the rootfs's"),
    'database without a seed': (lambda r: stage(r, 'none', s1(r, db=DB_TEXT)), 2, 'when it appeared is not recorded'),
    'flush from another state': (lambda r: stage(r, 'none', s1(r, log=swap(S1, info(HYS), info(HYS.replace(
        'color: -1,', 'color: 5,', 1))))), 2, 'does not start from the state'),
    'unbuilt kind': (lambda r: stage(r, 'none', s1(r, log=[*S1, info('[filament rack] data_send: 0x11')])), 2,
                     'which this corpus does not build'),
    'two places at ready': (lambda r: stage(r, 'none', s1(r, log=[*HEAD, warn(UNKNOWN, CONNECT), *S1[len(HEAD):]])), 2,
                            'two places at klippy:ready'),
    'flush closed with other values': (lambda r: stage(r, 'none', s1(r, log=S1[:-3] + [
        info('save: color: 9, type: -1'), warn(UNKNOWN), info('box: end')])), 2, 'closed with a save of other values'),
    'disconnect status differs': (lambda r: stage(r, 'none', make_run(r, 's1', S1, status(None, None, 360),
                                                                      status('-1', '5', 360), ('-1', '-1'),
                                                                      client=('FILAMENT_RACK_FLUSH',))), 2,
                                  'disconnect status does not hold'),
    'end file differs': (lambda r: stage(r, 'rootfs-db', s2(r, end=('0000000', '5'))), 2,
                         'remain_material_data.json at the end'),
    'no complete config dump': (lambda r: stage(r, 'none', s1(r, log=[t for t in S1 if t != DUMP[0]])), 2,
                                'no complete config dump'),
    'record over the cap': (lambda r: stage(r, 'none', s1(r)), 2, 'over 1000 bytes'),
    'client FLUSH without its line': (lambda r: stage(r, 'none', s1(r, client=('G28', 'FILAMENT_RACK_FLUSH\nM400',
                                                                                'filament_rack_flush'))), 2,
                                      'more FILAMENT_RACK_FLUSH sent'),
    'gcode.jsonl not JSON': (lambda r: stage(r, 'none', s1(r, client=())), 2, 'gcode.jsonl:1: not JSON'),
    'save line split two ways': (lambda r: stage(r, 'rootfs-db', s2(r, log=swap(
        S2, info('save: color: 0ff1e1e, type: 000003'), info('save: color: a, type: b, type: c')))), 2,
        'not split in one way'),
    'save of None': (lambda r: stage(r, 'rootfs-db', s2(r, log=swap(S2, info('save: color: 0ff1e1e, type: 000003'),
                                                                    info('save: color: None, type: 000003')))), 2,
                     'cannot tell None'),
    'logged dict with a call': (lambda r: stage(r, 'none', s1(r, log=swap(S1, info(HYS), info(HYS.replace(
        RACK_DATA, "{'a': print(1)}"))))), 2, 'logged dict unreadable'),
    'klippy.log a FIFO': (lambda r: stage(r, 'none', fifo(s1(r))), 2, 'not a regular file'),
    'klippy.log a link': (lambda r: stage(r, 'none', link(s1(r), s1(r, 'b'))), 2, 'symbolic links'),
    'an event before ready': (lambda r: stage(r, 'none', s1(r, log=after(S1, NOT_PIN, info('save: color: -1, type: -1')))),
                              2, 'before klippy:ready'),
    'a FLUSH before the last closed': (lambda r: stage(r, 'none', s1(r, log=after(S1, respond(REPLY), info(HYS),
                                                                                    respond(REPLY)))), 2,
                                       'before the last one closed'),
    'no event, statuses differ': (lambda r: stage(r, 'none', make_run(r, 's1', HEAD, status(None, None, 360),
                                                                      status(None, None, 575.0), (None, None))), 2,
                                  'statuses differ with no rack event'),
    'a logged dict over the cap': (lambda r: stage(r, 'none', s1(r, log=swap(S1, info(HYS), info(HYS.replace(
        RACK_DATA, LONG))))), 2, 'over 4096 characters'),
    'a SET_TEMP line': (lambda r: stage(r, 'none', s1(r, log=[*S1, info('temp = 220')])), 2, 'FILAMENT_RACK_SET_TEMP'),
    'a MODIFY line': (lambda r: stage(r, 'none', s1(r, log=[*S1, info('vender: x, color_value: y, material_type: z')])),
                      2, 'FILAMENT_RACK_MODIFY'),
    'no reply after the FLUSH line': (lambda r: stage(r, 'none', s1(r, log=swap(S1, respond(REPLY), info(REPLY)))), 2,
                                      'no flush_length reply'),
    'a FLUSH without its closing save': (lambda r: stage(r, 'none', s1(r, log=S1[:-3] + [info('box: end')])), 2,
                                         'without its closing save'),
    'two construction lines': (lambda r: stage(r, 'none', s1(r, log=after(S1, NOT_PIN, NOT_PIN))), 2,
                               '2 construction lines'),
    'no getter line at ready': (lambda r: stage(r, 'none', s1(r, log=without(S1, warn(UNKNOWN, CONNECT)))), 2,
                                'no getter line of find_objs'),
    'a config dump unreadable': (lambda r: stage(r, 'none', s1(r, log=after(S1, DUMP[0], 'stray = 1'))), 2,
                                 'config dump unreadable'),
    'a dump without the rack': (lambda r: stage(r, 'none', s1(r, log=without(S1, '[filament_rack]', 'not_pin = !PA5'))),
                                2, 'without [filament_rack]'),
    'dumps that differ': (lambda r: stage(r, 'none', s1(r, log=[*S1, *SECOND_DUMP])), 2, 'config dumps differ'),
    'an unterminated dump': (lambda r: stage(r, 'none', s1(r, log=without(S1, DUMP[-1]))), 2, 'without its end line'),
    'two ready status files': (lambda r: stage(r, 'none', edited(s1(r), 'status-3-ready.json', '{}')), 2,
                               '2 files status-*-ready.json'),
    'a status file not JSON': (lambda r: stage(r, 'none', edited(s1(r), 'status-1-ready.json', '{')), 2,
                               'status-1-ready.json: not JSON'),
    'a status without the rack': (lambda r: stage(r, 'none', edited(s1(r), 'status-1-ready.json', '{"other": {}}')), 2,
                                  'no filament_rack entry'),
    'two stages, one name': (lambda r: [*stage(r, 'none', s1(r)), '--stage', 'st', 'none', str(s1(r, 'b'))], 2,
                             'share a name'),
    'a logged dict with a list key': (lambda r: stage(r, 'none', s1(r, log=swap(S1, info(HYS), info(HYS.replace(
        RACK_DATA, '{[1]: 2}'))))), 2, 'logged dict unreadable'),
    'statuses equal only as numbers': (lambda r: stage(r, 'none', s1(r), make_run(
        r, 'b', S1, status(None, None, 360), status('-1', '-1', 360.0), ('-1', '-1'), client=('FILAMENT_RACK_FLUSH',))),
        2, 'differ from'),
    'a link inside the run': (lambda r: stage(r, 'none', link_inside(s1(r))), 2, 'a symbolic link on the way'),
    'box lines not two portions': (lambda r: stage(r, 'none', s1(r, log=without(
        S1, info('check_and_extrude extrude: 72.0, velocity: 432.0')))), 2, 'not two portions'),
    'box calls other than one per length': (lambda r: stage(r, 'none', s1(r, log=s1_log(BOX_FLUSH[:6]))), 2,
                                            'other than one call per flush length'),
    'a box number unreadable': (lambda r: stage(r, 'none', s1(r, log=swap(
        S1, info('check_and_extrude extrude: 18.0, velocity: 360'), info('check_and_extrude extrude: x, velocity: 360')))),
        2, 'is no number'),
    'a box number not finite': (lambda r: stage(r, 'none', s1(r, log=swap(
        S1, info('check_and_extrude extrude: 18.0, velocity: 360'),
        info('check_and_extrude extrude: nan, velocity: 360')))), 2, "'nan' is no finite number"),
    'a velocity line before any call': (lambda r: stage(r, 'none', s1(r, log=s1_log(
        [info('restore velocity=360'), *BOX_FLUSH]))), 2, 'a velocity line of box before'),
    'an extrusion line before any call': (lambda r: stage(r, 'none', s1(r, log=s1_log(
        [info('check_and_extrude extrude: 1.0, velocity: 1'), *BOX_FLUSH]))), 2, 'an extrusion line of box before'),
}
GARBAGE = {'gcode.jsonl not JSON': 'userland/gcode.jsonl'}
CAPPED = {'record over the cap': ('CAP = 64 << 20', 'CAP = 1000')}  # the tool's cap lowered for the case alone


def fifo(run):
    (run / 'klippy.log').unlink()
    os.mkfifo(run / 'klippy.log')
    return run


def link(run, target):
    (run / 'klippy.log').unlink()
    (run / 'klippy.log').symlink_to(target / 'klippy.log')
    return run


COUNTED = re.compile(r'counted_run: (\d+) lines of (\d+)\n\Z')
executed = []  # (lines, bound) per run of the real corpus or check tool that ended normally


def call(tool, args, runner=RUNNER):
    p = subprocess.run([sys.executable, '-I', str(runner), str(tool), *map(str, args)], capture_output=True, text=True,
                       stdin=subprocess.DEVNULL)
    m = COUNTED.search(p.stderr)
    if m and tool in (CORPUS_TOOL, CHECK_TOOL):
        executed.append((int(m[1]), int(m[2])))
    return p.returncode, p.stdout, p.stderr[:m.start()] if m else p.stderr


def corpus_case(name, tool, tmp):
    build, want, expect = CORPUS_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    args = build(root)
    if name in GARBAGE:
        (Path(args[-1]) / GARBAGE[name]).write_text('{"t": \n')
    if name in CAPPED:
        source = tool.read_text()
        if source.count(CAPPED[name][0]) != 1:
            return False, f'no single {CAPPED[name][0]!r} to lower'
        tool = root / 'capped.py'
        tool.write_text(source.replace(*CAPPED[name]))
    status, out, err = call(tool, args)
    if status != want:
        return False, f'exit {status}, want {want}: {err.strip()[-160:]}'
    if want != 0:
        return expect in err, err.strip()[-160:]
    try:
        failed = [label for label, ok in expect(json.loads(out)) if not ok]
    except (ValueError, KeyError, IndexError, StopIteration) as e:
        return False, f'output unreadable: {type(e).__name__}: {e}'
    return not failed, f'wrong: {failed}' if failed else 'as stated'


EVENT = {'name': 'E', 'expect_lines': [['INFO', 'a'], ['RESPOND', "b'c"]], 'expect_status': {'v': 360}}
CORPUS = {'format': 'rack-replay-corpus 1', 'stages': [{'events': [EVENT], 'mutants': [{'name': 'M', 'of': 'E'}]}]}
GOOD = ('== E\n  -> FilamentRackWrapper.find_objs()\n    logging.INFO: a\n'
        '    gcode.respond_info("b\'c") -> <gcode.respond_info()>\n  <- FilamentRackWrapper.find_objs => None\n'
        "  => {'v': 360}\n  -- attributes\n  ~ x: 1 -> 2\n== M\n    logging.INFO: z\n  => {'v': 360}\n")
TUPLE = {'format': 'rack-replay-corpus 1', 'stages': [{'events': [
    {'name': 'T', 'expect_lines': [], 'expect_status': {'v': [1]}}], 'mutants': []}]}


def calls(**change):
    """A corpus of one FLUSH event F with one box call, its values changed by change."""
    return {'format': 'rack-replay-corpus 1', 'stages': [{'events': [
        {'name': 'F', 'expect_lines': [], 'expect_status': None,
         'expect_box_calls': [{'length': 90.0, 'velocity': 360.0, 'first': True, **change}]}], 'mutants': []}]}


CALLS = calls()
BOX_CALL_LINE = '    box_action.check_flush_temp_and_extrude(90, 0, 220, 220, [360], max_temp_flush=True) -> None\n'
GOOD_CALLS = f'== F\n{BOX_CALL_LINE}  => {{}}\n'
CHECK_CASES = {
    'record holds': (CORPUS, GOOD, 0, 'all hold'),
    'a line differs': (CORPUS, GOOD.replace('logging.INFO: a', 'logging.INFO: x'), 1, 'DIFFER E: line 1'),
    'an extra line': (CORPUS, GOOD.replace('  <- Filament', '    logging.INFO: x\n  <- Filament'), 1, '3 lines logged'),
    'a reply missing': (CORPUS, GOOD.replace('    gcode.respond_info("b\'c") -> <gcode.respond_info()>\n', ''), 1,
                        '1 lines logged'),
    'status 360.0': (CORPUS, GOOD.replace("  => {'v': 360}\n  --", "  => {'v': 360.0}\n  --"), 1, 'status'),
    'raised': (CORPUS, GOOD.replace("  => {'v': 360}\n  --", '  !! KeyError: x\n  --'), 1, 'no return value'),
    'mutant holds': (CORPUS, GOOD.replace('logging.INFO: z', 'logging.INFO: a\n    gcode.respond_info("b\'c") -> 1'),
                     1, 'FAIL   M'),
    'mutant missing': (CORPUS, GOOD.split('== M')[0], 1, 'FAIL   M'),
    'event missing': (CORPUS, GOOD.replace('== E', '== F'), 1, 'no such scenario'),
    'lines after the attributes': (CORPUS, GOOD.replace('  ~ x: 1 -> 2', '  ~ x: 1 -> 2\n  logging.INFO: q'), 0,
                                   'all hold'),
    'not a corpus': ({**CORPUS, 'format': 'other'}, GOOD, 2, 'not a'),
    'mutant of nothing': ({**CORPUS, 'stages': [{'events': [EVENT], 'mutants': [{'name': 'M', 'of': 'X'}]}]}, GOOD, 2,
                          'KeyError'),
    'a mutant raised': (CORPUS, GOOD.replace("== M\n    logging.INFO: z\n  => {'v': 360}", '== M\n  !! KeyError: x'), 1,
                        'FAIL   M'),
    'an event named twice': ({**CORPUS, 'stages': [{'events': [EVENT, EVENT], 'mutants': []}]}, GOOD, 2, 'used twice'),
    'a status tuple': (TUPLE, "== T\n  => {'v': (1,)}\n", 1, 'status'),
    'box calls hold': (CALLS, GOOD_CALLS, 0, 'all hold'),
    'a box call of another length': (CALLS, GOOD_CALLS.replace('(90,', '(80,'), 1, 'box call 1: length'),
    'a box call of another velocity': (CALLS, GOOD_CALLS.replace('[360]', '[300]'), 1, 'box call 1: length'),
    'a box call at another index': (CALLS, GOOD_CALLS.replace('(90, 0,', '(90, 3,'), 1, 'box call 1: index'),
    'a box call without max_temp_flush': (CALLS, GOOD_CALLS.replace(', max_temp_flush=True', ''), 1, 'box call 1: index'),
    'a box call missing': (CALLS, GOOD_CALLS.replace(BOX_CALL_LINE, ''), 1, '0 box calls'),
    'a box call at index False': (CALLS, GOOD_CALLS.replace('(90, 0,', '(90, False,'), 1, 'box call 1: index False'),
    "a box call at index 'x'": (calls(first=False), GOOD_CALLS.replace('(90, 0,', "(90, 'x',"), 1,
                                "box call 1: index x"),
    'a box call unreadable': (CALLS, GOOD_CALLS.replace('(90, 0,', '(90 0,'), 1, 'arguments unreadable'),
    'a box length NaN in the corpus': (calls(length=float('nan')), GOOD_CALLS, 1,
                                       "box call 1: no finite number: box's length nan"),
    'a box length beyond a float': (CALLS, GOOD_CALLS.replace('(90, 0,', f'(1{"0" * 400}, 0,'), 1,
                                    'box call 1: no finite number: length 1000'),
    'a box velocity True': (calls(velocity=1.0), GOOD_CALLS.replace('[360]', '[True]'), 1,
                            'box call 1: no finite number: velocity True'),
    'a box length a string': (CALLS, GOOD_CALLS.replace('(90, 0,', "('90', 0,"), 1,
                              "box call 1: no finite number: length '90'"),
    'infinite velocities on both sides': (calls(velocity=float('inf')), GOOD_CALLS.replace('[360]', '[1e999]'), 1,
                                          "box call 1: no finite number: velocity inf, box's velocity inf"),
}


def check_case(name, tool, tmp):
    corpus, record, want, phrase = CHECK_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    (root / 'corpus.json').write_text(json.dumps(corpus))
    (root / 'drive.txt').write_text(record)
    status, out, err = call(tool, [str(root / 'corpus.json'), str(root / 'drive.txt')])
    return status == want and phrase in out + err, f'exit {status}: {(out + err).strip()[-160:]}'


STUB_RUN = ('#!/bin/bash\necho "stub run.sh: podman says no" >&2\n'
            'case $1 in *_mutant.py) cat "$STUB_DIR/mutant.txt" ;; *) cat "$STUB_DIR/stock.txt" ;; esac\n'
            'exit "${STUB_STATUS:-0}"\n')
FLUSH_NAME, SAVE_NAME = 'FilamentRackWrapper.cmd_filament_rack_flush/st_1', 'RemainMaterial.save/st_2'
FLUSH0_NAME = 'FilamentRackWrapper.cmd_filament_rack_flush/st_3'  # length_list: [], so no box call
STUB_CORPUS = {'format': 'rack-replay-corpus 1', 'stages': [{'events': [
    {'name': FLUSH_NAME, 'kind': 'flush', 'expect_status': None,
     'expect_lines': [['INFO', 'hys: x'], ['INFO', 'save: color: -1, type: -1'], ['WARNING', UNKNOWN]]},
    {'name': SAVE_NAME, 'kind': 'save', 'expect_status': None, 'expect_lines': [['INFO', 'save: color: a, type: b']]},
    {'name': FLUSH0_NAME, 'kind': 'flush', 'expect_status': None,
     'expect_lines': [['INFO', 'hys: z'], ['INFO', 'save: color: -1, type: -1']]}],
    'mutants': []}]}
STOCK_REST = (f'== {SAVE_NAME}\n    logging.INFO: save: color: a, type: b\n  => {{}}\n'
              f'== {FLUSH0_NAME}\n    logging.INFO: hys: z\n    logging.INFO: save: color: -1, type: -1\n  => {{}}\n')
FIRST_CALL = BOX_CALL_LINE
SECOND_CALL = BOX_CALL_LINE.replace('(90, 0,', '(70, 3,')
STOCK_RECORD = (f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}{SECOND_CALL}'
                f'    logging.INFO: save: color: -1, type: -1\n    logging.WARNING: {UNKNOWN}\n  => {{}}\n{STOCK_REST}')
MUTANT_RECORDS = {
    'right': f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}  => {{}}\n{STOCK_REST}',
    'same': STOCK_RECORD,
    'raises': f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}  !! RuntimeError: x\n{STOCK_REST}',
    'other': f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}  => {{}}\n'
             f'{STOCK_REST.replace("type: b", "type: c")}',
    'before_save': f'== {FLUSH_NAME}\n    logging.INFO: hys: y\n{FIRST_CALL}  => {{}}\n{STOCK_REST}',
    'elsewhere': f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}    logging.INFO: save: color: -1, type: -1\n'
                 f'  => {{}}\n{STOCK_REST}',
    'all_calls': f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}{SECOND_CALL}  => {{}}\n{STOCK_REST}',
    'other_call': (f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL.replace("(90,", "(80,")}  => {{}}\n'
                   f'{STOCK_REST}'),
    'loose_call': (f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n'
                   f'{FIRST_CALL.replace("(90, 0,", "(90.0, False,").replace("=True", "=1")}  => {{}}\n{STOCK_REST}'),
    'flush0_changed': f'== {FLUSH_NAME}\n    logging.INFO: hys: x\n{FIRST_CALL}  => {{}}\n'
                      f'{STOCK_REST.replace("hys: z", "hys: q")}'}
DIFF_EXIT_2 = 'import sys\nsys.exit(2 if sys.argv[2].endswith("mutant.txt") else 0)\n'


class ScriptCase(NamedTuple):
    stub_status: int
    mutant_record: str
    drive_diff_stub: str | None
    status: int
    phrase: str
    stub_line_shown: bool


SCRIPT_CASES = {
    'run.sh fails': ScriptCase(3, 'right', None, 3, '', True),
    'run.sh passes': ScriptCase(0, 'right', None, 0, 'differs from stock only where its flush stops', False),
    'the mutant holds': ScriptCase(0, 'same', None, 1, "the 'if not ret:' mutant holds as stock", True),
    'drive_diff errs': ScriptCase(0, 'right', DIFF_EXIT_2, 1, 'exited 2, not 1', True),
    'the mutant raises': ScriptCase(0, 'raises', None, 1, 'raised or gave no return value', True),
    'another scenario differs': ScriptCase(0, 'other', None, 1, 'differs where the changed test does not run', True),
    "the FLUSH's one box call differs": ScriptCase(0, 'other_call', None, 1, "not stock's first one only", True),
    "the FLUSH's call equal only as numbers": ScriptCase(0, 'loose_call', None, 1, "not stock's first one only", True),
    'a FLUSH without a box call differs': ScriptCase(
        0, 'flush0_changed', None, 1, f'{FLUSH0_NAME}: differs where the changed test does not run', True),
    'the FLUSH differs before its save': ScriptCase(0, 'before_save', None, 1, 'stops not where', True),
    'the FLUSH stops elsewhere': ScriptCase(0, 'elsewhere', None, 1, 'stops not where', True),
    'the FLUSH makes all its box calls': ScriptCase(0, 'all_calls', None, 1, "not stock's first one only", True)}


def script_case(name, tool, tmp):
    """The gate script in a tree with a stand-in run.sh printing a stock and a mutant record, the real replay_check.py
    and drive_diff.py (or the mutant copy given); its scratch, in a TMPDIR of the case's own, must be gone after."""
    case = SCRIPT_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    tree, scratch, stub_dir = root / 'tree', root / 'tmp', root / 'stub'
    for d in (tree / 'tests/harness', tree / 'tests/klipper', scratch, stub_dir):
        d.mkdir(parents=True)
    (tree / 'tests/harness/run.sh').write_text(STUB_RUN)
    (tree / 'tests/harness/run.sh').chmod(0o755)
    shutil.copy(tool if tool.name.endswith('replay_check.py') else CHECK_TOOL, tree / 'tests/harness/replay_check.py')
    if case.drive_diff_stub:
        (tree / 'tests/harness/drive_diff.py').write_text(case.drive_diff_stub)
    else:
        shutil.copy(HERE / 'drive_diff.py', tree / 'tests/harness/drive_diff.py')
    shutil.copy(tool if tool.name.endswith('.sh') else SCRIPT, tree / 'tests/klipper/filament_rack_wrapper_replay.sh')
    (tree / 'tests/klipper/filament_rack_wrapper_replay.json').write_text(json.dumps(STUB_CORPUS))
    (stub_dir / 'stock.txt').write_text(STOCK_RECORD)
    (stub_dir / 'mutant.txt').write_text(MUTANT_RECORDS[case.mutant_record])
    env = {**{k: v for k, v in os.environ.items() if k != 'K2_KEEP_TMP'}, 'TMPDIR': str(scratch),
           'STUB_STATUS': str(case.stub_status), 'STUB_DIR': str(stub_dir)}
    p = subprocess.run(['bash', str(tree / 'tests/klipper/filament_rack_wrapper_replay.sh'), 'py'], capture_output=True,
                       text=True, env=env, stdin=subprocess.DEVNULL)
    left = sorted(x.name for x in scratch.iterdir())
    ok = (p.returncode == case.status and ('stub run.sh: podman says no' in p.stderr) == case.stub_line_shown
          and not left and case.phrase in p.stdout + p.stderr)
    return ok, f'exit {p.returncode}, output {(p.stdout + p.stderr).strip()[-120:]!r}, left {left}'


class RunnerCase(NamedTuple):
    body: str
    status: int
    phrase: str


RUNNER_CASES = {
    'a FIFO opened': RunnerCase("open(sys.argv[1], 'rb').close()", 97, 'a FIFO opened without O_NONBLOCK'),
    'a FIFO os.open-ed': RunnerCase('os.close(os.open(sys.argv[1], os.O_RDONLY))', 97,
                                    'a FIFO opened without O_NONBLOCK'),
    'a FIFO os.open-ed with O_NONBLOCK': RunnerCase('os.close(os.open(sys.argv[1], os.O_RDONLY | os.O_NONBLOCK))', 0,
                                                    ''),
    'a FIFO opened through pathlib': RunnerCase("from pathlib import Path\nPath(sys.argv[1]).open('rb').close()", 97,
                                                'a FIFO opened without O_NONBLOCK'),
    'a link to a FIFO opened': RunnerCase(
        "link = sys.argv[1] + '.link'\nos.symlink(sys.argv[1], link)\nopen(link, 'rb').close()", 97,
        'a FIFO opened without O_NONBLOCK'),
    'a run just past the bound': RunnerCase('for _ in range(int(sys.argv[2]) // 2):\n    pass', 98,
                                            'lines executed, the bound'),
    'a run short of the bound': RunnerCase('for _ in range(int(sys.argv[2]) // 2 - 25_000):\n    pass', 0, ''),
}


def runner_case(name, runner, tmp):
    """A stand-in tool, given a FIFO the case holds open read-write and the runner's bound, under the runner given;
    the FIFO has a writer while it runs, so an open the runner lets through returns at once instead of waiting (Linux
    opens a FIFO read-write without waiting)."""
    case = RUNNER_CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    fifo, tool = root / 'fifo', root / 'standin.py'
    os.mkfifo(fifo)
    tool.write_text(f'import os, sys\n{case.body}\n')
    bound = re.search(r'^STEPS = ([0-9_]+)', RUNNER.read_text(), re.M)
    held = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
    try:
        status, _, err = call(tool, [fifo, int(bound[1]) if bound else 0], runner)
    finally:
        os.close(held)
    return status == case.status and case.phrase in err, f'exit {status}: {err.strip()[-160:]}'


def end_to_end(tmp):
    """A format round trip, not fidelity (only stock shows that): rack_corpus.py's corpus of both stages' runs against
    the record a faithful stock would print for it, built from the corpus itself, box calls included."""
    root = Path(tempfile.mkdtemp(dir=tmp))
    args = stage(root, 'rootfs-db', s2(root))
    status, out, err = call(CORPUS_TOOL, [*args, '--stage', 's1', 'none', str(s1(root))])
    if status != 0:
        return False, f'corpus exit {status}: {err.strip()[-160:]}'
    corpus = json.loads(out)
    parts = []
    for st in corpus['stages']:
        for e in st['events']:
            lines = [f'    logging.{k}: {t}' if k != 'RESPOND' else f'    gcode.respond_info({t!r}) -> <r>'
                     for k, t in e['expect_lines']]
            lines += [f"    box_action.check_flush_temp_and_extrude({c['length']}, {0 if c['first'] else 3}, 220, 220, "
                      f"[{c['velocity']}], max_temp_flush=True) -> None" for c in e.get('expect_box_calls') or ()]
            parts.append('\n'.join([f"== {e['name']}", *lines, f"  => {e['expect_status'] or {}!r}"]))
        parts += [f"== {m['name']}\n    logging.INFO: other\n  => {{}}" for m in st['mutants']]
    (root / 'corpus.json').write_text(out)
    (root / 'drive.txt').write_text('\n'.join(parts) + '\n')
    status, out, err = call(CHECK_TOOL, [str(root / 'corpus.json'), str(root / 'drive.txt')])
    return status == 0, (out + err).strip().split('\n')[-1]


class Mutant(NamedTuple):
    rule: str
    tool: Path
    text: str
    replacement: str
    case: str


MUTANTS = [
    Mutant('a FIFO does not block', CORPUS_TOOL, ' | os.O_NONBLOCK', '', 'klippy.log a FIFO'),
    Mutant('only a regular file', CORPUS_TOOL, 'if not stat.S_ISREG(os.fstat(fd).st_mode):', 'if False:',
           'klippy.log a FIFO'),
    Mutant('no link followed', CORPUS_TOOL, ' | os.O_NOFOLLOW', '', 'klippy.log a link'),
    Mutant('records over the cap refused', CORPUS_TOOL, 'if len(data) > CAP:', 'if False:', 'record over the cap'),
    Mutant('a config dump needed', CORPUS_TOOL, '    if not found:\n', '    if False:\n', 'no complete config dump'),
    Mutant('a database needs a seed', CORPUS_TOOL, "if seed == 'none' and os.path.lexists(run / db):", 'if False:',
           'database without a seed'),
    Mutant("the seed is the rootfs's", CORPUS_TOOL, 'record(db) != read(rootfs / ROOTFS_DB)', 'False',
           'seeded database changed'),
    Mutant("a stage's runs agree", CORPUS_TOOL, 'or not same(run_config, config)):',
           'or not same(run_config, config)) and False:', 'runs differ'),
    Mutant('a FLUSH starts from the state', CORPUS_TOOL, 'if not e.text.startswith(prefix) or end < 0:', 'if end < 0:',
           'flush from another state'),
    Mutant('unbuilt kinds refuse', CORPUS_TOOL, '        if hits:\n', '        if False:\n', 'unbuilt kind'),
    Mutant('one place at ready', CORPUS_TOOL, 'if not set(connect) <= set(at_ready):', 'if False:',
           'two places at ready'),
    Mutant('a FLUSH closes with its values', CORPUS_TOOL, 'if args != [str(v) for v in closing]:', 'if False:',
           'flush closed with other values'),
    Mutant('the disconnect status holds the state', CORPUS_TOOL,
           "if not same([disconnect.get('remain_material_color'), disconnect.get('remain_material_type')], remain):",
           'if False:', 'disconnect status differs'),
    Mutant('the end file holds the state', CORPUS_TOOL,
           "if not same(end_file, {'remain_material': {'color': remain[0], 'type': remain[1]}}):", 'if False:',
           'end file differs'),
    Mutant('a client FLUSH has its line', CORPUS_TOOL,
           "if client['FILAMENT_RACK_FLUSH'] > sum(e['kind'] == 'flush' for e in events):", 'if False:',
           'client FLUSH without its line'),
    Mutant('a save line splits one way', CORPUS_TOOL, "if rest.count(', type: ') != 1:", 'if False:',
           'save line split two ways'),
    Mutant('None is not guessed', CORPUS_TOOL, "if 'None' in (color, type_):", 'if False:', 'save of None'),
    Mutant('a logged dict is a dict', CORPUS_TOOL, 'if not isinstance(value, kind):', 'if False:',
           'logged dict with a call'),
    Mutant('frames for the address only', CORPUS_TOOL, 'count += data[i + 1] == addr', 'count += 1',
           'frames to and from 0x11'),
    Mutant('no truncated frame', CORPUS_TOOL, ' or i + 3 + data[i + 2] > len(data)', '', 'frames to and from 0x11'),
    Mutant("save takes get_velocity's lines", CORPUS_TOOL, '[i, *block(entries, i, 1, SPEED)]', '[i]', 'stage 2 shape'),
    Mutant("a FLUSH takes the getter lines before it", CORPUS_TOOL, '[*block(entries, i, -1, GETTERS), i, i + 1]',
           '[i, i + 1]', 'stage 1 shape'),
    Mutant('box lines are those outside events', CORPUS_TOOL, 'for i, e in enumerate(entries) if i not in used)',
           'for i, e in enumerate(entries))', 'stage 2 shape'),
    Mutant('a mutant changes an input', CORPUS_TOOL, 'lambda i: i[pair].__setitem__(1, other_type(i[pair][1]))',
           'lambda i: None', 'stage 2 shape'),
    Mutant('a FLUSH has a rack data mutant', CORPUS_TOOL, "    if event['kind'] == 'flush':\n        out.append(",
           '    if False:\n        out.append(', 'stage 1 shape'),
    Mutant('no event before ready', CORPUS_TOOL, 'if (is_hys or is_save) and i < at_ready[-1]:', 'if False:',
           'an event before ready'),
    Mutant('one FLUSH at a time', CORPUS_TOOL,
           "            if flush is not None:\n                raise Refused(f'klippy.log:{e.line}: a FLUSH before",
           "            if False:\n                raise Refused(f'klippy.log:{e.line}: a FLUSH before",
           'a FLUSH before the last closed'),
    Mutant('statuses differ only across an event', CORPUS_TOOL,
           "if events[-1]['expect_status'] is not None and not same(events[-1]['expect_status'], disconnect):",
           'if False:', 'no event, statuses differ'),
    Mutant('logged dicts capped', CORPUS_TOOL, 'if len(text) > LITERAL_CAP:', 'if False:',
           'a logged dict over the cap'),
    Mutant('SET_TEMP refused', CORPUS_TOOL, "           'FILAMENT_RACK_SET_TEMP': re.compile(r'temp = .*'),\n", '',
           'a SET_TEMP line'),
    Mutant('MODIFY refused', CORPUS_TOOL,
           "           'FILAMENT_RACK_MODIFY': re.compile(r'vender: .*, color_value: .*, material_type: .*')}", '}',
           'a MODIFY line'),
    Mutant('the reply is a RESPOND', CORPUS_TOOL, "if reply is None or entries[i + 1].kind != 'RESPOND':",
           'if reply is None:', 'no reply after the FLUSH line'),
    Mutant('a FLUSH needs its closing save', CORPUS_TOOL,
           "    if flush is not None:\n        raise Refused('a FLUSH without its closing save')",
           "    if False:\n        raise Refused('a FLUSH without its closing save')",
           'a FLUSH without its closing save'),
    Mutant('one construction', CORPUS_TOOL, 'if len(construct) != 1:', 'if False:', 'two construction lines'),
    Mutant('a getter line at ready', CORPUS_TOOL, '    if not connect:\n', '    if False:\n',
           'no getter line at ready'),
    Mutant('dumps read whole', CORPUS_TOOL, 'except configparser.Error as e:', 'except ZeroDivisionError as e:',
           'a config dump unreadable'),
    Mutant('a dump holds the rack', CORPUS_TOOL, "if not parser.has_section('filament_rack'):", 'if False:',
           'a dump without the rack'),
    Mutant('dumps agree', CORPUS_TOOL, 'if any(not same(f, found[0]) for f in found):', 'if False:',
           'dumps that differ'),
    Mutant('a dump ends', CORPUS_TOOL,
           "    if dump is not None:\n        raise Refused('klippy.log: a config dump without",
           "    if False:\n        raise Refused('klippy.log: a config dump without", 'an unterminated dump'),
    Mutant('one status file each', CORPUS_TOOL, 'if len(names) != 1:', 'if False:', 'two ready status files'),
    Mutant('status files read whole', CORPUS_TOOL,
           "    except (ValueError, RecursionError):\n        raise Refused(f'{name}: not",
           "    except ZeroDivisionError:\n        raise Refused(f'{name}: not", 'a status file not JSON'),
    Mutant('a status holds the rack', CORPUS_TOOL, 'if not isinstance(entry, dict):', 'if False:',
           'a status without the rack'),
    Mutant('stage names unique', CORPUS_TOOL, 'if len({s[0] for s in args.stage}) != len(args.stage):', 'if False:',
           'two stages, one name'),
    Mutant('odd literals refused', CORPUS_TOOL,
           'except (ValueError, SyntaxError, TypeError, MemoryError, RecursionError):',
           'except (ValueError, SyntaxError, MemoryError, RecursionError):', 'a logged dict with a list key'),
    Mutant("a stage's runs agree type for type", CORPUS_TOOL,
           "if (not same([{k: v for k, v in e.items() if k != 'lines'} for e in events], shape)",
           "if ([{k: v for k, v in e.items() if k != 'lines'} for e in events] != shape",
           'statuses equal only as numbers'),
    Mutant('no link inside the run', CORPUS_TOOL, 'if run.joinpath(*parts[:k]).is_symlink():', 'if False:',
           'a link inside the run'),
    Mutant('a box call is two portions', CORPUS_TOOL,
           "if any(len(c['velocity']) != 2 or len(c['extrude']) != 2 for c in calls):", 'if False:',
           'box lines not two portions'),
    Mutant('a box call per flush length', CORPUS_TOOL,
           "if len(flush['expect_box_calls']) != len(flush['inputs']['lengths']):", 'if False:',
           'box calls other than one per length'),
    Mutant('box numbers read, not guessed', CORPUS_TOOL,
           "    except ValueError:\n        raise Refused(f'{where}: {text!r} is no",
           "    except ZeroDivisionError:\n        raise Refused(f'{where}: {text!r} is no", 'a box number unreadable'),
    Mutant('velocity lines inside a call', CORPUS_TOOL,
           "            if call is None:\n                raise Refused(f'{where}: a velocity line",
           "            if False:\n                raise Refused(f'{where}: a velocity line",
           'a velocity line before any call'),
    Mutant('extrusion lines inside a call', CORPUS_TOOL,
           "            if call is None:\n                raise Refused(f'{where}: an extrusion line",
           "            if False:\n                raise Refused(f'{where}: an extrusion line",
           'an extrusion line before any call'),
    Mutant("box calls taken from box's lines", CORPUS_TOOL,
           "box_calls(entries, reply_at + 1, i, entries[reply_at - 1].logger)",
           "[{'length': 0, 'velocity': 0, 'first': True}] * len(flush['inputs']['lengths'])", 'stage 1 shape'),
    Mutant('lines compared', CHECK_TOOL, 'if want != got:', 'if False:', 'a line differs'),
    Mutant('line counts compared', CHECK_TOOL, "if len(logged) != len(event['expect_lines']):", 'if False:',
           'an extra line'),
    Mutant('statuses compared type for type', CHECK_TOOL, "if typed(got) != typed(event['expect_status']):",
           "if got != event['expect_status']:", 'status 360.0'),
    Mutant('tuples are not lists', CHECK_TOOL, 'return [type(value).__name__, [typed(v) for v in value]]',
           "return ['seq', [typed(v) for v in value]]", 'a status tuple'),
    Mutant('a mutant must return', CHECK_TOOL,
           "returned = section is not None and section[2] is not None and section[2][0] == '=>'",
           'returned = section is not None', 'a mutant raised'),
    Mutant('names used once', CHECK_TOOL, 'if len(set(names)) != len(names):', 'if False:', 'an event named twice'),
    Mutant('box call lengths compared', CHECK_TOOL, "if abs(args[0] - want['length']) > 1e-6 or args[4][0]",
           'if args[4][0]', 'a box call of another length'),
    Mutant('box call numbers finite', CHECK_TOOL, '    if bad:\n', '    if False:\n', 'a box length NaN in the corpus'),
    Mutant('box call numbers finite on both sides', CHECK_TOOL, '    if bad:\n', '    if False:\n',
           'infinite velocities on both sides'),
    Mutant("numbers beyond a float's range not finite", CHECK_TOOL, '    except OverflowError:\n        return False',
           '    except ZeroDivisionError:\n        return False', 'a box length beyond a float'),
    Mutant('opens of a FIFO stopped', RUNNER, 'def open_(file, *args, **kwargs):\n    guard(file)\n',
           'def open_(file, *args, **kwargs):\n', 'a FIFO opened'),
    Mutant('os.opens of a FIFO stopped', RUNNER, '    if not flags & os.O_NONBLOCK:\n        guard(path)\n', '',
           'a FIFO os.open-ed'),
    Mutant('O_NONBLOCK opens let through', RUNNER, '    if not flags & os.O_NONBLOCK:\n        guard(path)\n',
           '    guard(path)\n', 'a FIFO os.open-ed with O_NONBLOCK'),
    Mutant('runs stopped at the bound', RUNNER, '    if steps >= STEPS:\n', '    if False:\n',
           'a run just past the bound'),
    Mutant('the bound not above STEPS', RUNNER, '    if steps >= STEPS:\n', '    if steps >= 2 * STEPS:\n',
           'a run just past the bound'),
    Mutant('the bound not below STEPS', RUNNER, '    if steps >= STEPS:\n', '    if steps >= STEPS // 2:\n',
           'a run short of the bound'),
    Mutant("pathlib's opens stopped", RUNNER, 'os.open, builtins.open, io.open = os_open, open_, open_',
           'os.open, builtins.open = os_open, open_', 'a FIFO opened through pathlib'),
    Mutant('links followed to the FIFO', RUNNER, 'os.stat(path)', 'os.lstat(path)', 'a link to a FIFO opened'),
    Mutant('box numbers finite', CORPUS_TOOL, '    if not math.isfinite(value):\n', '    if False:\n',
           'a box number not finite'),
    Mutant('bools are no numbers', CHECK_TOOL, ' or isinstance(value, bool):\n        return False',
           ':\n        return False', 'a box velocity True'),
    Mutant('strings are no numbers', CHECK_TOOL, 'if not isinstance(value, (int, float)) or isinstance(value, bool):',
           'if isinstance(value, bool):', 'a box length a string'),
    Mutant('box call velocities compared', CHECK_TOOL, " or args[4][0] != want['velocity']:", ':',
           'a box call of another velocity'),
    Mutant('box call index compared', CHECK_TOOL, " or (index == 0) != want['first']", '',
           'a box call at another index'),
    Mutant('max_temp_flush compared', CHECK_TOOL, "\n            or kwargs.get('max_temp_flush') is not True)", ')',
           'a box call without max_temp_flush'),
    Mutant('box call counts compared', CHECK_TOOL, "if len(calls) != len(event['expect_box_calls']):", 'if False:',
           'a box call missing'),
    Mutant('unreadable calls differ', CHECK_TOOL, "    if got is None:\n        return 'arguments unreadable'",
           '    if got is None:\n        return None', 'a box call unreadable'),
    Mutant('a return value needed', CHECK_TOOL,
           "    if result is None or result[0] != '=>':\n        return f'no return value",
           "    if False:\n        return f'no return value", 'raised'),
    Mutant('a mutant must differ', CHECK_TOOL, 'failed += why is None', 'failed += 0', 'mutant holds'),
    Mutant('the attributes are not lines', CHECK_TOOL, "            if line in ('  -- attributes', '  -- files'):\n"
           '                break\n', '', 'lines after the attributes'),
    Mutant("run.sh's stderr shown on a failure", SCRIPT,
           '''  if [ "$status" != 0 ] && [ -s "$OUT/stderr" ]; then echo "== tests/harness/run.sh's stderr" >&2; '''
           'cat -- "$OUT/stderr" >&2; fi\n', '', 'run.sh fails'),
    Mutant('the scratch removed', SCRIPT, 'else rm -rf -- "$OUT"; fi', 'else true; fi', 'run.sh passes'),
    Mutant("the 'if not ret:' mutant must differ", SCRIPT, 'if [ "$diffed" = 0 ]; then', 'if false; then',
           'the mutant holds'),
    Mutant('drive_diff must say differs', SCRIPT, 'elif [ "$diffed" != 1 ]; then', 'elif false; then',
           'drive_diff errs'),
    Mutant('the difference checked', SCRIPT,
           'python3 tests/harness/replay_check.py --flush-mutant tests/klipper/${M}_replay.json "$OUT/stock.txt" "$OUT/mutant.txt"\n',
           '', 'the mutant raises'),
    Mutant('a FLUSH mutant must return', CHECK_TOOL,
           "        if result is None or result[0] != '=>':\n            return f'{name}: raised",
           "        if False:\n            return f'{name}: raised", 'the mutant raises'),
    Mutant('the other scenarios as stock', CHECK_TOOL, '            if mutant_raw[name] != stock_raw[name]:',
           '            if False:', 'another scenario differs'),
    Mutant("the FLUSH is stock's up to the cut", CHECK_TOOL, 'if got != want[:cut] or cut', 'if cut',
           'the FLUSH differs before its save'),
    Mutant('a FLUSH without a box call held as stock', CHECK_TOOL,
           '        if name not in flush or not stock[name][1]:\n', '        if name not in flush:\n', 'run.sh passes'),
    Mutant('a FLUSH without a box call held as stock, changed', CHECK_TOOL,
           '        if name not in flush or not stock[name][1]:\n', '        if name not in flush:\n',
           'a FLUSH without a box call differs'),
    Mutant('flush calls compared type for type', CHECK_TOOL, '        if typed(calls) != typed(want_calls[:1]):\n',
           '        if calls != want_calls[:1]:\n', "the FLUSH's call equal only as numbers"),
    Mutant('a box call index is no bool', CHECK_TOOL, ' or isinstance(index, bool) or', ' or',
           'a box call at index False'),
    Mutant('a box call index is an int', CHECK_TOOL, 'if (not isinstance(index, int) or isinstance', 'if (isinstance',
           "a box call at index 'x'"),
    Mutant("the FLUSH's call is stock's first", CHECK_TOOL, '        if typed(calls) != typed(want_calls[:1]):\n',
           '        if len(calls) != 1:\n', "the FLUSH's one box call differs"),
    Mutant('the FLUSH stops after its first box call', CHECK_TOOL,
           "        if typed(calls) != typed(want_calls[:1]):\n", '        if False:\n',
           'the FLUSH makes all its box calls'),
    Mutant('the cut is where the save comes', CHECK_TOOL,
           "or cut >= len(want) or want[cut][0] != 'INFO' or not want[cut][1].startswith('save: '):", ':',
           'the FLUSH stops elsewhere'),
]
RUNNERS = [(CORPUS_CASES, corpus_case, 'corpus', CORPUS_TOOL), (CHECK_CASES, check_case, 'check', CHECK_TOOL),
           (SCRIPT_CASES, script_case, 'script', SCRIPT), (RUNNER_CASES, runner_case, 'runner', RUNNER)]


def main():
    failed = 0
    with tempfile.TemporaryDirectory(prefix='replay_selftest.') as tmp:
        for cases, runner, label, tool in RUNNERS:
            for name in cases:
                ok, detail = runner(name, tool, tmp)
                failed += not ok
                print(f'{"ok  " if ok else "FAIL"} {label} {name}: {detail}')
        ok, detail = end_to_end(tmp)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} end to end: {detail}')
        most, bound = max(executed, default=(0, 0))
        print(f'lines executed by a good tool run: at most {most} of the bound {bound}')
        for m in MUTANTS:
            source = m.tool.read_text()
            copy = Path(tmp) / f'mutant_{m.tool.name}'
            copy.write_text(source.replace(m.text, m.replacement))
            run_case = next(runner for cases, runner, _, _ in RUNNERS if m.case in cases)
            held, detail = run_case(m.case, copy, tmp)
            ok = source.count(m.text) == 1 and not held
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} mutant {m.rule!r}: case {m.case!r} fails under it ({detail})')
    print(f'{failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
