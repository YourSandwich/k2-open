"""Self-test for diff.py on synthetic runs: each case states the exit status and report it must give.

usage: python3 tests/emulator_runs/diff_selftest.py
"""
import base64, io, json, subprocess, sys, tarfile, tempfile
from pathlib import Path

DIFF = Path(__file__).with_name('diff.py')
TAR = 'files.tar/'
LOG = TAR + 'mnt/UDISK/creality/userdata/log/'
SECRET = TAR + 'mnt/UDISK/creality/userdata/config/user_data_not_deleted.json'
DATES = [('20261003', '2026-10-03', '2026/10/03-06:31:19:654042', '2026-10-03 06:31:20.612592173'),
         ('20261004', '2026-10-04', '2026/10/04-00:02:41:000001', '2026-10-04 00:02:42.000000001')]
QUEUES = 'key msqid perms cbytes qnum lspid lrpid uid gid cuid cgid stime rtime ctime\n' \
         '17121511 0 666 0 0 {pid} {reader} 0 0 0 0 {epoch} {epoch} {epoch}\n' \
         '17121556 3 666 {size} {waiting} {pid} 0 0 0 0 0 {epoch} 0 {epoch}\n'


def uds(events):
    lines = []
    for t, (direction, message) in enumerate(events):
        event = {'event': direction} if direction in ('open', 'close') else {'dir': direction, 'msg': json.dumps(message)}
        lines.append(json.dumps({'t': t, 'conn': 1, **event}))
    return '\n'.join(lines) + '\n'


def make(variant=0, retries=0, ticks=3, waiting=79, racing='adjacent'):
    """A run: variant changes every wall-clock value, retries and ticks the wall-clock counts, racing the place
    of one of diff.py's ASIDE requests: adjacent to another request or swapped with it, or apart or apart_swapped."""
    ids, clock = 83515501 + variant * 1000, 354022.9 + variant * 150
    day, date, device_stamp, master_stamp = DATES[variant]
    hello = [('>', {'id': ids + k, 'method': 'shakehands', 'params': {}}) for k in range(retries + 1)]
    hello += [('<', {'id': ids + k, 'result': {'state': 'ready', 'shakehands_id': ids + k, 'curtime': clock + k}})
              for k in range(retries + 1)]
    load_ai, rack, mesh = ([('>', {'id': ids + k, 'method': method, 'params': params}), ('<', {'id': ids + k, 'result': result})]
                           for k, method, params, result in (
                               (20, 'gcode/script', {'script': 'LOAD_AI_SET_AI_CONTROL_PREFER SWITCH=0 WASTE_SWITCH=0'}, {}),
                               (21, 'gcode/script', {'script': 'FILAMENT_RACK_MODIFY'}, {}),
                               (22, 'get_mesh', {}, {'probed_matrix': [[]]})))
    pair = {'adjacent': load_ai + rack, 'swapped': rack + load_ai, 'apart': load_ai + mesh + rack,
            'apart_swapped': rack + mesh + load_ai}[racing]
    tick = [('<', {'method': 'process_status_update', 'params': {'eventtime': clock + k, 'status': {
        'idle_timeout': {'printing_time': k}, 'system_stats': {'monotonic': clock + k}}}}) for k in range(ticks)]
    info = [('>', {'id': ids + 13, 'method': 'info', 'params': {}}),
            ('<', {'id': ids + 13, 'result': {'cpu_info': f'{16 * (variant + 1)} core ARMv8 Processor'}})]
    events = [('open', None), *hello, *info,
              ('>', {'id': ids + 10, 'method': 'gcode/script', 'params': {'script': 'BOX_ENABLE_AUTO_REFILL ENABLE=1'}}),
              ('<', {'id': ids + 10, 'result': {}}), *pair,
              ('>', {'id': ids + 11, 'method': 'objects/subscribe', 'params': {'objects': {'box': None}}}),
              ('<', {'id': ids + 11, 'result': {'eventtime': clock, 'status': {
                  'box': {'state': 'idle'}, 'idle_timeout': {'printing_time': 0.5}}}}),
              ('<', {'method': 'process_gcode_response', 'params': {'response': '// box connected'}}), *tick,
              ('>', {'id': ids + 12, 'method': 'pause_resume/check_continue_print_state', 'params': {}}), ('close', None)]
    ms = 1791009080811 + variant * 86400000
    return {
        'uds.jsonl': uds(events),
        'instances.txt': 'master-server: env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin TZ=UTC  /usr/bin/master-server\n',
        'start_service.txt': '', 'ubusd.console': '', 'device_manager.console': '',
        'master-server.console': 'Error opening lock file /var/lock/fw_printenv.lock\n',
        'sysvipc_msg.txt': QUEUES.format(pid=186 - variant, reader=211 - variant, epoch=ms // 1000, waiting=waiting,
                                         size=waiting * 16),
        'shm/device_state_shm': b'UTC+08:00\0\0\0K2Plus-0001\0' + bytes(40),
        'shm/sem.device_state_sem': b'\x01' + bytes(15),
        TAR + 'mnt/UDISK/creality': None,
        TAR + f'mnt/UDISK/creality/gui/config/pipe-{day}.json':
            f'{{\n  "reqId":"{ms}",\n  "data":{{\n    "boot_timestamp":{ms}\n  }}\n}}'
            f'{{\n  "data":{{\n    "report_date":"{date}",\n    "total_runtime":{int(clock) * 1000}\n  }}\n}}',
        TAR + f'mnt/UDISK/creality/userdata/history/humbnail/{ms // 1000}.png': b'\x89PNG',
        TAR + 'mnt/UDISK/creality/userdata/history/print_history_record.json':
            f'{{"list":[{{"dateTime":"{date} 18:05:3{variant}","id":{ms // 1000},"starttime":{ms // 1000},"usagetime":500}}]}}',
        TAR + 'mnt/UDISK/creality/local_gcode/local_gcode_file_info.json': f'[{{"create_time": {ms // 1000}, "size": 7}}]',
        TAR + 'mnt/UDISK/creality/userdata/config/system_config.json': '{"host_name":"K2Plus-0001","agree_privacy":0}',
        SECRET: base64.b64encode(bytes(48) + bytes([variant] * 16)),
        TAR + 'tmp/creality/gcode_file_info.json': f'{{"fileId":1,"cTime":{ms // 1000},"fileSize":7}}\n',
        TAR + 'mnt/UDISK/creality/local_gcode/humbnail/a.png': b'\x89PNG\r\n\x1a\n\0\0',
        LOG + 'device_manager.log': f'[{device_stamp}]-[INFO]-[device_manager.c](246) add udisk object to ubus\n',
        LOG + 'master-server.log': f'[{master_stamp}]-[INF]-[{221 + variant}]-[GcodEmetadata.c:683] para 0x506f3a58\n',
    }


def planted(name, old, new, **run):
    files = make(**run)
    assert old in files[name], (name, old)
    files[name] = files[name].replace(old, new)
    return files


def without(name):
    return {k: v for k, v in make().items() if k != name}


def created_in_other_order(table):
    head, first, second = table.splitlines(keepends=True)
    return head + second.replace(' 3 666', ' 0 666', 1) + first.replace(' 0 666', ' 3 666', 1)


def records(*parts):
    """A run with these usage records in one file, as master-server writes them."""
    return make() | {TAR + 'mnt/UDISK/creality/gui/config/pipe-20261003.json': ''.join(part + '\3' for part in parts)}


def asked(*events, variant=0):
    """A run of the services with ask.py's record: a question as its number, a message as (number, payload)."""
    lines = [{'ask': e} if isinstance(e, int) else {'number': e[0], 'data': e[1].hex()} for e in events]
    return make(variant=variant) | {'answers.jsonl': ''.join(json.dumps({'t': k + variant, **e}) + '\n' for k, e in enumerate(lines))}


def script(variant=0):
    """A scripted-G-code run: variant changes every wall time."""
    clock = 374114.4198995272 + variant * 270
    events = [{'method': 'gcode/subscribe_output', 'params': {}}, {'result': {}},
              {'output': f"// data_send:b'\\xff' result:{{'oid': 1, 'read': b'', '#sent_time': {clock}, "
                         f"'#receive_time': {clock + 0.26}}}"},
              {'line': 1, 'method': 'gcode/script', 'params': {'script': 'M115'}},
              {'output': 'FIRMWARE_VERSION:v1'}, {'result': {}}]
    return {'gcode.jsonl': ''.join(json.dumps({'t': k * (1 + variant), **e}) + '\n' for k, e in enumerate(events))}


RUN = '../'  # a run-root file, beside userland/
Z_TX = ('config_z_align_add oid=4 z_indx=0 zs_pin=PB6 zd_pin=PB5 zd_up=0 zes_pin=PA15 zes_untrig=1\n'
        'config_z_align_add oid=4 z_indx=1 zs_pin=PB15 zd_pin=PA1 zd_up=0 zes_pin=PA8 zes_untrig=1\n'
        'buttons_add oid=13 pos=5 pin=PA15 pull_up=0\nbuttons_add oid=13 pos=6 pin=PA8 pull_up=0\n'
        'buttons_query oid=13 clock=2295600000 rest_ticks=240000 retransmit_count=50 invert=1\n')
Z1, Z2 = 'z1 Photoelectric switch triggered', 'z2 Photoelectric switch triggered'


def switches(states, lines, record_ms=None):
    """A script run whose INPUTSHAPER logs z_align's switch lines as (ms, text), the record's outputs at those ms or
    `record_ms`, with the buttons reports `states` and klippy.log beside it, as tests/emulator/diff.py reads them."""
    events = [{'line': 1, 'method': 'gcode/script', 'params': {'script': 'INPUTSHAPER'}},
              *({'output': f'// {text}'} for _, text in lines), {'result': {}}]
    ts = [62.0, *(63 + ms / 1000 for ms in record_ms or [ms for ms, _ in lines]), 64.0]
    return {'gcode.jsonl': ''.join(json.dumps({'t': t, **e}) + '\n' for t, e in zip(ts, events)), RUN + 'mcu.txt': Z_TX,
            RUN + 'mcu.rx.txt': ''.join(f'buttons_state oid=13 ack_count={k} state={bytes([s])!r}\n'
                                        for k, s in enumerate(states)),
            RUN + 'klippy.log': "MCU 'mcu' config: CLOCK_FREQ=120000000\n" + ''.join(
                f'[INFO] 2026-10-12 06:48:57,{ms:03d} [root] [gcode:respond_info:453] {text}\n' for ms, text in lines)}


def flow(value, after=10000):
    return STOCK | {'shm/device_state_shm': bytes(0x57dc) + value.to_bytes(4, 'little') + after.to_bytes(4, 'little')}


def advance(value, racing='adjacent'):
    return planted('uds.jsonl', 'FILAMENT_RACK_MODIFY', f'SET_PRESSURE_ADVANCE ADVANCE={value}', racing=racing)


PICTURE_2 = ('{"code":"key610","data":{"print_id":"F0080000000001_1797962737","current_layer_height":2,'
             '"file_name":"config\\/samplePhoto_1797962743854.jpg","print_stage":3}}')
PICTURE_4 = PICTURE_2.replace('_height":2', '_height":4').replace('_1797962743854', '_1797963087880').replace('_1797962737', '_1797963065')
STEP_1 = '{"code":"key705","data":{"type":1,"leveling_duration":602}}'
STEP_2 = '{"code":"key706","data":{"type":1}}'
STOCK = make()
SETTINGS = (1805, b'\x08\x01\x12\x05\x0a\x03\x12\x01a')
LIGHT = (5030, b'\x08\x00')
ASKED = asked(1804, SETTINGS)
SCRIPT = script()
# both switches in one report, in pin order; and PA8's crossing a sample before PA15's
Z_ONE = switches([0x60, 0x00], [(802, Z1), (802, Z2)])
Z_SPLIT = switches([0x60, 0x20, 0x00], [(293, Z2), (295, Z1)])
Z_MOVED = "  z_align switch outputs one button sample apart, compared in the other record's order: "
PUSH = next(line for line in STOCK['uds.jsonl'].splitlines(keepends=True) if 'box connected' in line)
CASES = [
    # (name, run a, run b, exit status, lines the report must contain)
    ('identical', STOCK, STOCK, 0, ['same uds.jsonl exchanges', 'same shm/device_state_shm', 'same files.tar names']),
    ('every wall-clock value differs', STOCK, make(variant=1), 0,
     ['same uds.jsonl exchanges', 'same uds.jsonl pushes', 'same sysvipc_msg.txt', 'same files.tar names']),
    ('shakehands retried before the answer', STOCK, make(retries=3), 0,
     ['same uds.jsonl exchanges', '  shakehands retries before klippy answered: a=0 b=3']),
    ('more clock-only pushes', STOCK, make(ticks=5), 0, ['same uds.jsonl pushes', '  clock-only status pushes: a=3 b=5']),
    ('more messages waiting in a queue', STOCK, make(waiting=78), 0,
     ['same sysvipc_msg.txt', '  queue 17121556 waiting: a=79 msgs/1264 B b=78 msgs/1248 B']),
    ('queues created in another order', STOCK, STOCK | {'sysvipc_msg.txt': created_in_other_order(STOCK['sysvipc_msg.txt'])},
     0, ['same sysvipc_msg.txt']),
    ('master-server.log differs', STOCK, planted(LOG + 'master-server.log', 'para', 'parb'), 0,
     ['master-server.log (reported, not compared): 1 lines only in a, 1 only in b']),
    ('a request changed', STOCK, planted('uds.jsonl', 'ENABLE=1', 'ENABLE=0'), 1, ['+1 >   "script": "BOX_ENABLE_AUTO_REFILL ENABLE=0"']),
    ('a reply field changed', STOCK, planted('uds.jsonl', 'idle', 'busy'), 1, ['+1 <     "state": "busy"']),
    ('a reply missing', STOCK, planted('uds.jsonl', r'\"id\": 83515511, \"result\"', r'\"id\": 1, \"result\"'), 1,
     ['+1 < no reply in the window']),
    ('a shakehands retry answered differently', make(retries=1),
     planted('uds.jsonl', r'\"state\": \"ready\", \"shakehands_id\": 83515502', r'\"state\": \"startup\", \"shakehands_id\": 83515502',
             retries=1), 1, ['  shakehands retries before klippy answered: a=1 b=0']),
    ('a push changed', STOCK, planted('uds.jsonl', 'box connected', 'box lost'), 1, []),
    ('a push repeated', STOCK, planted('uds.jsonl', PUSH, PUSH * 2), 1, ['+2 {"method": "process_gcode_response"']),
    ('a status value beside the clock in a push', STOCK, planted('uds.jsonl', r'{\"printing_time\": 1}', r'{\"printing_time\": 1, \"state\": \"Idle\"}'),
     1, ['  clock-only status pushes: a=3 b=2']),
    ('a file changed', STOCK, planted(TAR + 'mnt/UDISK/creality/userdata/config/system_config.json', '"agree_privacy":0',
                                      '"agree_privacy":1'), 1, ['+{"host_name":"K2Plus-0001","agree_privacy":1}']),
    ('a time-named field with another value', STOCK, planted(TAR + 'mnt/UDISK/creality/local_gcode/local_gcode_file_info.json',
                                                             '"size": 7', '"size": 8'), 1, []),
    ('the encrypted file changed before its last block', STOCK, STOCK | {SECRET: base64.b64encode(b'\1' + bytes(63))}, 1, []),
    ('the encrypted file of another length', STOCK, STOCK | {SECRET: base64.b64encode(bytes(80))}, 1, []),
    ('another processor', STOCK, planted('uds.jsonl', 'ARMv8 Processor', 'ARMv7 Processor'), 1, ['+1 <   "cpu_info": "<n> core ARMv7 Processor"']),
    ('a file missing', STOCK, without(TAR + 'mnt/UDISK/creality/userdata/config/system_config.json'), 1,
     ['-mnt/UDISK/creality/userdata/config/system_config.json']),
    ('a binary file changed', STOCK, planted(TAR + 'mnt/UDISK/creality/local_gcode/humbnail/a.png', b'\0\0', b'\0\1'), 1,
     ['mnt/UDISK/creality/local_gcode/humbnail/a.png differs (binary, 10/10 bytes)']),
    ('a device_manager.log message changed', STOCK, planted(LOG + 'device_manager.log', 'udisk', 'camera'), 1, []),
    ('a shm byte changed', STOCK, planted('shm/device_state_shm', b'K2Plus-0001', b'K2Plus-0002'), 1,
     ['shm/device_state_shm differs: 1 bytes from 0x16 (sizes 64/64)']),
    ("a print's flow over another number of seconds", flow(1503), flow(3007), 0, ['same shm/device_state_shm']),
    ("a print's flow missing", flow(1503), flow(0), 1, ['shm/device_state_shm differs: 4 bytes from 0x57dc (sizes 22500/22500)']),
    ("the value behind a print's flow changed", flow(1503), flow(3007, after=9999), 1,
     ['shm/device_state_shm differs: 1 bytes from 0x57e0 (sizes 22500/22500)']),
    ('a queue created with other permissions', STOCK, planted('sysvipc_msg.txt', '17121556 3 666', '17121556 3 600'), 1, []),
    ('a queue never read', STOCK, planted('sysvipc_msg.txt', '186 211', '186 0'), 1, []),
    ('a console changed', STOCK, planted('master-server.console', 'lock', 'state'), 1, []),
    ("master-server's console in another order", STOCK | {'master-server.console': 'one\ntwo\n'},
     STOCK | {'master-server.console': 'two\none\n'}, 0, ['same master-server.console']),
    ("another program's console in another order", STOCK | {'ubusd.console': 'one\ntwo\n'},
     STOCK | {'ubusd.console': 'two\none\n'}, 1, []),
    ("a print's history, another length of filament time", STOCK,
     planted(TAR + 'mnt/UDISK/creality/userdata/history/print_history_record.json', '500', '501'), 1, []),
    ("the usage record of a picture later, at another layer and time", records(PICTURE_2, STEP_1), records(STEP_1, PICTURE_4), 0, []),
    ("the usage record of a picture at another step of the print", records(PICTURE_2, STEP_1),
     records(PICTURE_2.replace('"print_stage":3', '"print_stage":4'), STEP_1), 1, []),
    ("two other usage records in another order", records(STEP_1, STEP_2), records(STEP_2, STEP_1), 1, []),
    ("another thread's request one place earlier", STOCK, make(racing='swapped'), 0,
     ['same uds.jsonl exchanges', '  requests before those of other threads: a=FILAMENT_RACK_MODIFY 4 b=FILAMENT_RACK_MODIFY 3']),
    ("another thread's request earlier and changed", STOCK,
     planted('uds.jsonl', 'FILAMENT_RACK_MODIFY', 'FILAMENT_RACK_MODIFY X=1', racing='swapped'), 1,
     ['+1 >   "script": "FILAMENT_RACK_MODIFY X=1"']),
    ("the pressure advance before a print's flow and behind it", advance('0.044'), advance('0.044', racing='swapped'), 0,
     ['same uds.jsonl exchanges of other threads']),
    ('the pressure advance changed', advance('0.044'), advance('0.04', racing='swapped'), 1, ['+1 >   "script": "SET_PRESSURE_ADVANCE ADVANCE=0.04"']),
    ('two requests of one thread in the other order', make(racing='apart'), make(racing='apart_swapped'), 1,
     ['same uds.jsonl exchanges of other threads']),
    ("another thread's request missing", STOCK, planted('uds.jsonl', 'FILAMENT_RACK_MODIFY', 'LOAD_AI'), 1,
     ['-1 >   "script": "FILAMENT_RACK_MODIFY"']),
    ('answers: the same, a push at another time and once more', asked(1804, LIGHT, SETTINGS), asked(LIGHT, 1804, SETTINGS, LIGHT, variant=1), 0,
     ['same answers.jsonl answers', 'same answers.jsonl other messages']),
    ('answers: a text in a message in a message changed', ASKED, asked(1804, (1805, b'\x08\x01\x12\x05\x0a\x03\x12\x01b')), 1,
     ['-1805 < 2.1.2 = "a"', '+1805 < 2.1.2 = "b"']),
    ('answers: a message that is no protobuf changed', asked(1804, (1805, b'\xff\xff')), asked(1804, (1805, b'\xff\xfe')), 1,
     ['-1805 < ffff', '+1805 < fffe']),
    ('answers: a question without an answer', ASKED, asked(1804), 1, ['+1804 < no answer']),
    ('answers: one after the next question', asked(1804, SETTINGS, 1806, (1807, b'\x08\x01')),
     asked(1804, 1806, (1807, b'\x08\x01'), SETTINGS), 0, ['same answers.jsonl answers']),
    ('answers: the answer to another question', ASKED, asked(1804, (1807, SETTINGS[1])), 1,
     ['+1804 < no answer', '+1807 1 = 1']),
    ('answers: a push with another print number', asked((1703, b'\x08\xf1\xf7\xaa\xd9\x06')), asked((1703, b'\x08\xf2\xf7\xaa\xd9\x06')), 0,
     ['same answers.jsonl other messages']),
    ('answers: a push changed', asked(LIGHT), asked((5030, b'\x08\x01')), 1, ['-5030 1 = 0', '+5030 1 = 1']),
    ('answers: one run was not asked, refused', ASKED, STOCK, 2, ['cannot compare: ']),
    ('a script run, every wall time differs', SCRIPT, script(variant=1), 0, ['same gcode.jsonl']),
    ('a script run, an output changed', SCRIPT, {'gcode.jsonl': SCRIPT['gcode.jsonl'].replace('v1', 'v2')}, 1,
     ['+{"output": "FIRMWARE_VERSION:v2"}']),
    ('a script run, a value beside the MCU clock changed', SCRIPT,
     {'gcode.jsonl': SCRIPT['gcode.jsonl'].replace("'oid': 1", "'oid': 2")}, 1, []),
    ('a script run, z_align switch outputs one button sample apart', Z_ONE, Z_SPLIT, 0,
     [Z_MOVED + 'a=0 b=1', 'same gcode.jsonl']),
    ('a script run, z_align switch outputs one button sample apart in the first run', Z_SPLIT, Z_ONE, 0,
     [Z_MOVED + 'a=1 b=0', 'same gcode.jsonl']),
    ('a script run, z_align switch lines 5 ms apart: beyond one sample', Z_ONE,
     switches([0x60, 0x20, 0x00], [(293, Z2), (298, Z1)]), 1, ['+{"output": "// z2 Photoelectric switch triggered"}']),
    ('a script run, z_align switch outputs in the other order 5 ms apart, the log lines one sample apart', Z_ONE,
     switches([0x60, 0x20, 0x00], [(293, Z2), (295, Z1)], [293, 298]), 1,
     ['+{"output": "// z2 Photoelectric switch triggered"}']),
    ('a script run, another switch line beside the split', Z_ONE,
     switches([0x60, 0x20, 0x00], [(293, Z2), (295, Z1.replace('triggered', 'not triggered'))]), 1, []),
    ('a script run, z_align switch outputs in the other order without a split report', Z_ONE,
     switches([0x60, 0x00], [(802, Z2), (802, Z1)]), 1, ['+{"output": "// z2 Photoelectric switch triggered"}']),
    ("a script run, the unsplit run's switch outputs 5 ms apart by t", Z_SPLIT,
     switches([0x60, 0x00], [(802, Z1), (802, Z2)], [802, 807]), 0, [Z_MOVED + 'a=1 b=0', 'same gcode.jsonl']),
    ("a script run, the unsplit run's switch outputs 5 ms apart, in the first run",
     switches([0x60, 0x00], [(802, Z1), (802, Z2)], [802, 807]), Z_SPLIT, 0, [Z_MOVED + 'a=0 b=1', 'same gcode.jsonl']),
    ("a script run, an output between the unsplit run's two switch outputs (and the split run's)",
     switches([0x60, 0x00], [(802, Z1), (802, 'z_align probing'), (802, Z2)]),
     switches([0x60, 0x20, 0x00], [(293, Z2), (294, 'z_align probing'), (295, Z1)]), 1,
     ['+{"output": "// z2 Photoelectric switch triggered"}']),
    ('a scripted run against a services run: different inputs, refused', SCRIPT, STOCK, 2, ['cannot compare: ']),
    ('a services run against a scripted run, refused', STOCK, SCRIPT, 2, ['cannot compare: ']),
    ('a scripted run against a run with neither record (tests/emulator alone), refused', SCRIPT, {}, 2,
     ['cannot compare: ']),
    ('two runs with neither record, refused', {}, {}, 2, ['cannot compare: ']),
]


def write(root, files):
    (root / 'userland/shm').mkdir(parents=True)
    with tarfile.open(root / 'userland/files.tar', 'w') as tar:
        for name, content in files.items():
            if not name.startswith(TAR):
                path = root / 'userland' / name
                path.write_bytes(content) if isinstance(content, bytes) else path.write_text(content)
                continue
            info = tarfile.TarInfo(name[len(TAR):])
            if content is None:
                info.type = tarfile.DIRTYPE
                tar.addfile(info)
            else:
                data = content if isinstance(content, bytes) else content.encode()
                info.size = len(data)
                tar.addfile(info, io.BytesIO(data))


def run_diff(files_a, files_b):
    with tempfile.TemporaryDirectory() as tmp:
        write(Path(tmp) / 'a', files_a)
        write(Path(tmp) / 'b', files_b)
        done = subprocess.run([sys.executable, DIFF, f'{tmp}/a', f'{tmp}/b'], capture_output=True, text=True)
        return done.returncode, done.stdout, done.stderr


failed = 0
for name, files_a, files_b, status, expected in CASES:
    code, out, err = run_diff(files_a, files_b)
    missing = [e for e in expected if not any(line.startswith(e) for line in out.splitlines())]
    ok = code == status and not missing and not err
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}: exit {code} (want {status}){" missing " + repr(missing) if missing else ""}{err}')
sys.exit(failed > 0)
