"""The scene of app-server: master-server's queue and shared memory on one side, a made-up cloud (cloud.py) on the other. First without
the user's consent, then with it: every message, every order and question of the phone app, downloads, uploads and an update at night.

Nothing depends on the clock: after each step a message and a question with a known answer show that all before them is done."""
import ctypes
import hashlib
import itertools
import json
import os
import re
import select
import signal
import socket
import struct
import time
from pathlib import Path

import app_data as data
from app_data import DATA, DISK, GCODES, STICK, WEB, pack
from cloud import Cloud
from stage import Program, note, stand_in, until

FLAGS, IPC_NOWAIT = 0o1666, 0o4000
MASTER = 15  # the origin that master-server's App part writes
UPLOAD_STATE = 1008
TEXT = 0x20000  # size of a shared text
AT_ONCE = {'state', 'printId', 'machineStatus', 'hostname', 'led_state', 'upgradeStatus'}  # values that go up when they change
LOG_TIME = re.compile(r'^[\d:.]+ |\[\d+ *\]')
DISK_SIZES = re.compile(r'("(?:totalSize|other|usedSize|canUseSize)": )[-\d.]+')
CLOCK = re.compile(r'\b(1[789]\d{8})\b(?=")|\d{4}-\d\d-\d\d__\d\d-\d\d-\d\d')
REQUEST = 'v1/devices/me/rpc/request/'
CHANNELS = ('manager', 'webrtc', 'http', 'mqtt')
libc = ctypes.CDLL(None, use_errno=True)
pthread = ctypes.CDLL('libpthread.so.0')
buffer = ctypes.create_string_buffer(0x2014)
to_manager, to_program, to_webrtc = (libc.msgget(key, FLAGS) for key in (0x010540eb, 0x01054115, 0x01054117))
events = {channel: [] for channel in CHANNELS}
latest = {}  # the values that wait for a round of the cloud's thread: the last one of each
timed = set()  # their names
answered = set()  # the questions that only mark a place
full = set()  # after a connection the first message of each kind holds every value
shown = {}  # what stands in master-server's block
numbers = itertools.count(1)  # of the orders
marks = itertools.count(1)
programs = []  # the last one is running


def seen(channel, text):
    events[channel].append(CLOCK.sub('*', text))


def published(topic, text):
    kind = 'telemetry' if 'telemetry' in topic else topic.rpartition('/')[2]
    if topic.startswith('v1/devices/me/rpc/response/'):
        if int(kind) in answered:
            answered.remove(int(kind))
        else:
            seen('mqtt', 'answer ' + DISK_SIZES.sub(r'\1*', text))
        return
    try:
        values = json.loads(text)
    except ValueError:  # what a message of master-server says is handed on as it is
        values = {}
    if kind not in full:
        full.add(kind)
        timed.update(set(values) - AT_ONCE)
        seen('mqtt', f'all {kind}: {text}')
    elif values and set(values) <= timed:
        latest.update(values)
    else:
        seen('mqtt', f'{kind}: {text}')


def drain():
    """Takes what the program has put into its two queues. The queue is small, and the program does not wait when it is full."""
    for queue, channel in ((to_manager, 'manager'), (to_webrtc, 'webrtc')):
        while libc.msgrcv(queue, buffer, len(buffer) - 4, 0, IPC_NOWAIT) >= 0:
            _, origin, command, length = struct.unpack_from('<4i', buffer)
            text = CLOCK.sub('*', f'{origin} {command} {buffer.raw[16:16 + length]!r}')
            if command != UPLOAD_STATE or text not in events[channel][-1:]:  # an upload tells its percent as often as it likes
                events[channel].append(text)


def wait(channel, text, count=1):
    until(lambda: drain() or sum(text in event for event in events[channel]) >= count, f'{channel}: {text}')


def send(command, message=b''):
    frame = struct.pack('<4i', 1, MASTER, command, len(message)) + message
    if libc.msgsnd(to_program, frame, len(frame), 0) != 0:
        raise OSError(ctypes.get_errno(), f'message {command}')


def order(params, method='set', mark=False):
    number = next(numbers)
    if mark:
        answered.add(number)
    cloud.publish(f'{REQUEST}{number}', json.dumps({'method': method, 'params': params}))
    return number


def mark_queue():
    """1118 stops a download of an update, and there is none: it is answered with 1119 when all before it is done."""
    send(1118)
    wait('manager', '57 1119')
    events['manager'] = [event for event in events['manager'] if not event.startswith('57 1119')]


def mark_cloud():
    if full:
        mark = order({'cfsInfo': 1}, 'get', mark=True)
        until(lambda: drain() or mark not in answered, 'answer of the cloud thread')


def step(title, threads=1):
    """Waits until the program has done all it was told and writes down what came of it. Two threads send in either order, and when
    both change a value, one change may hide the other: only the last one counts."""
    mark_cloud()
    mark_queue()
    mark_cloud()
    drain()
    note(f'== {title}')
    for channel in CHANNELS:
        found = events[channel]
        if threads > 1:
            changes = [event for event in found if event.startswith('attributes: ')]
            found = sorted([event for event in found if event not in changes] + changes[-1:])
        for event in found:
            note(f'{channel}: {event}')
        events[channel].clear()


def settle(title):
    """Waits until the last round of the slow values is out: two of them get a value never seen before."""
    mark = next(marks)
    show(zOffset=mark)
    send(1107)
    send(1113, pack((1, mark * 100), (2, 0), (3, 0), (4, 0)))
    until(lambda: drain() or (latest.get('zOffset'), latest.get('curPosition')) == (f'{mark / 1000:.3f}', f'X{mark}.00 Y0.00 Z0.00'), 'values')
    step(title)
    note('values: ' + CLOCK.sub('*', json.dumps(latest, sort_keys=True)))
    latest.clear()


def share(name, content, size):
    """Shared memory with its semaphore as master-server makes it. The place stays the same when it is written again."""
    path = Path('/dev/shm', f'{name}_shm')
    fresh = not path.exists()
    with open(path, 'wb' if fresh else 'r+b') as memory:
        memory.write(content.ljust(size, b'\0'))
    if fresh:
        pthread.sem_open(f'/{name}_sem'.encode(), os.O_CREAT, 0o777, 1)


def show(**values):
    shown.update(values)
    share('device_state', data.picture(shown), data.PICTURE)


def logs():
    return ''.join(path.read_text(errors='replace') for path in sorted(Path(DATA, 'log').glob('app-server*')))


def logged(text, count=1):
    until(lambda: drain() or time.sleep(0.3) or logs().count(text) >= count, f'log: {text}')


def save(path, content):
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_text(content if isinstance(content, str) else json.dumps(content))


def start(hour):
    """Starts the program where it is this hour of the day; the minutes stay as they are."""
    os.environ['TZ'] = f'XYZ{(time.gmtime().tm_hour - hour + 12) % 24 - 12}'
    program = Program('/usr/bin/app-server')
    programs.append(program)
    wait('webrtc', 'ping')
    logged('init param server')  # its first try, still without settings
    step('start')
    return program


def end(program):
    program.process.send_signal(signal.SIGTERM)
    status, text = program.end()
    printed = sorted({LOG_TIME.sub('*', line) for line in text.splitlines()})
    note(f'ended with {status}, printed {printed}')
    full.clear()


def all_messages():
    for command, message in data.MESSAGES:
        send(command, message)
        step(f'message {command} {message!r}')
    for command in sorted({command for command, _ in data.MESSAGES} | {1004, 1114, 1116, 1131, 1133}):
        send(command, b'\xff')
        step(f'message {command} with a wrong content')


def threads():
    return len(os.listdir(f'/proc/{programs[-1].process.pid}/task'))


def run_to_end(act, done):
    """Waits until the threads that act has started are gone too. The library reports the end of a download before it clears up
    behind it: the next one, if it starts too early, loses its file."""
    before = threads()
    act()
    done()
    until(lambda: drain() or threads() <= before, 'end of the threads')


def order_and_wait(params, text):
    run_to_end(lambda: order(params), lambda: wait('manager', text))
    step(f'set {params}', threads=2)


def ask_for_update(*devices):
    send(1114, pack(*((1, pack((1, device))) for device in devices)))
    wait('manager', '57 1115')
    step(f'question for an update of {devices}')


def upload_log():
    send(1131, pack((1, b'')))
    wait('manager', f'57 {UPLOAD_STATE} {pack((1, 12), (2, 0))!r}')
    step('the screen sends the log')


def loads():
    for params, state in data.LOADS:
        order_and_wait(params, f'57 1007 {pack((1, state))!r}')
    run_to_end(lambda: order({'sendFile': f'{WEB}/part.gz'}), lambda: logged('sendFile Name'))
    step('a file for later')
    run_to_end(lambda: order({'parseGCode': f'{WEB}/plain', 'isOnlySend': 1}), lambda: logged('cloudGcode.h:53', 2))
    step('a file for later, with its colours')
    for params in ({'queryParseGCode': f'{WEB}/part.gz'}, {'queryParseGCode': f'{WEB}/plain'}):
        order(params, 'get')
        step(f'get {params}')
    order({**data.LOADS[0][0], 'print': f'{WEB}/plain'})
    step('print of a file that is there')


def uploads():
    order_and_wait({'exportLog': 1, 'token': 'made-up'}, f'57 {UPLOAD_STATE} {pack((1, 12), (2, 0))!r}')
    video = data.VIDEOS['list'][1]['video']
    failed = pack((1, 4), (2, video.encode()), (4, b'0'))
    order_and_wait({'ctrlVideoFiles': {'cmd': 'upload', 'printId': 'print-1', 'file': video, 'token': 't'}}, f'57 1139 {failed!r}')
    send(1133, pack((1, video.encode())))
    wait('manager', '57 1134')
    step('the screen sends a video')
    order({'livestream': 1, 'pullclient': 'x'})
    until(Path('/tmp/uvc_fifo').is_fifo, 'fifo')
    pipe = os.open('/tmp/uvc_fifo', os.O_RDONLY | os.O_NONBLOCK)
    seen('manager', f'fifo {until(lambda: select.select([pipe], [], [], 0)[0] and os.read(pipe, 4096), "fifo")!r}')
    step('live picture')


def account():
    order_and_wait({'jwtToken': 'made-up-jwt'}, '57 1152')
    order({'updateUserInfo': 1})
    step('the same user again')
    send(1004, data.work(6, 1))
    step('a print from the screen')
    for number, (way, name) in enumerate(((1, b''), (1, b'print-30'), (4, b'print-31'), (3, b'')), 7):
        order({'opGcodeFile': f'{GCODES}/a.gcode'})
        mark_cloud()  # the order first: another thread takes it than the message
        send(1004, data.work(number, way, name))
        step(f'a print begins, way {way}, {name!r}')


def updates():
    for name in ('box.bin', 'system.img'):
        order_and_wait({'upgrade': f'{WEB}/{name}', 'version': '1.2.0.0', 'force': 0}, '16 1005')
    order({'upgrade': '', 'version': '1.2.0.0'})
    step('stop of an update')
    cloud.answers.update(data.FORCED)
    ask_for_update(0, 4)
    order({'led': 1})
    step('an order while an update is forced')
    show(darkUpgradeSw=1)
    run_to_end(lambda: send(1105), lambda: wait('manager', '16 1005'))
    step('update at night', threads=2)
    for _ in range(3):
        run_to_end(lambda: send(1001, data.update(0, progress=0, state=9)), lambda: wait('manager', '16 1005'))
        step('it fails and starts again', threads=2)
    order({'led': 1})
    step('an order after three failed updates')
    send(1001, data.update(0, progress=100, state=7))
    show(darkUpgradeSw=0)
    send(1105)
    step('it is done')


def connect_again(title, act):
    full.clear()
    act()
    wait('mqtt', 'all attributes')
    wait('manager', '57 1152')
    step(title, threads=2)


def without_consent():
    show(**data.CONFIG, **data.IDLE)
    program = start(15)
    send(1105)
    logged('The user has not agreed')
    step('settings')
    all_messages()
    ask_for_update(0, 4)
    send(1154)
    wait('manager', '57 1152')
    step('list of filaments')
    run_to_end(lambda: send(1116, data.update(0, url=f'{WEB}/system.img'.encode())), lambda: wait('manager', '16 1005'))
    step('load an update', threads=2)
    send(1135)
    step('account')
    send(1131, pack((1, b'stop')))
    step('stop of an upload that does not run')
    upload_log()
    send(1004, data.work(5, 1))
    step('a print begins')
    send(1141)
    wait('mqtt', 'all attributes')
    step('reset of the account, still without consent')
    os.kill(program.process.pid, signal.SIGHUP)
    logged('ignore signal')
    end(program)


def with_consent():
    show(agreePrivacy=1)
    program = start(2)
    send(1105)
    wait('mqtt', 'all attributes')
    wait('manager', '57 1152')
    step('settings with consent', threads=2)
    all_messages()
    settle('all messages')
    for state in data.STATES:
        show(**{**data.IDLE, **state})
        send(1109)
        settle(f'state {state}')
    for command, message, cable in data.NETWORK:
        show(ethernet=cable)
        send(command, message)
        step(f'network: message {command} {message!r}, cable {cable}')
    for params in data.SET:
        order(params)
        step(f'set {params}')
    for command, message in data.CHECKED:
        send(command, message)
        step(f'self-test: message {command} {message!r}')
    settle('all orders')
    share('print_object', json.dumps(data.OBJECTS).encode(), TEXT)
    send(1144)
    for params in data.GET:
        order(params, 'get')
        step(f'get {params}')
    settle('all questions')
    loads()
    settle('loads')
    uploads()
    settle('uploads')
    account()
    settle('account')
    updates()
    settle('updates')
    connect_again('the connection breaks', lambda: cloud.client.shutdown(socket.SHUT_RDWR))
    connect_again('reset of the account', lambda: send(1141))
    settle('connected again')
    Path('/out/raw.lines').write_text(logs())
    for space in (2, 1):
        order({'cleanSpace': space})
        step(f'clean {space}')
    end(program)


FILES = {
    f'{DISK}/machine_production_info': {'productionSn': 'made-up-sn'}, f'{DATA}/box/material_database.json': data.DATABASE,
    f'{DATA}/delay_image/delay_image_info.json': data.VIDEOS, f'{DATA}/photo.png': 'a photo', f'{STICK}/s.gcode': data.PART,
    f'{DISK}/creality/local_gcode/local_gcode_file_info.json': data.FILES,
    f'{DISK}/creality/udisk_gcode/udisk_gcode_file_info.json': data.FILES[:1],
    **{f'{GCODES}/{name}.gcode': data.PART for name in ('old', 'first', 'x')}}
for path, content in FILES.items():
    save(path, content)
stand_in('/sbin/udhcpc')
stand_in('/usr/bin/7z', then=r"""echo packed > "$7"; printf ' 3%% 1\b\b\b 47%% 5 + /a/file\b\b\b\b 99%% 7 '""")
share('materail_box', json.dumps(data.BOXES).encode(), TEXT)
cloud = Cloud('/cloud.pem', seen, published)
cloud.answers.update(data.ANSWERS)
cloud.files.update(data.DOWNLOADS)
try:
    without_consent()
    with_consent()
except TimeoutError:
    Path('/out/raw.lines').write_text(logs())
    raise
for folder in (f'{DISK}/creality', '/tmp/creality', GCODES, STICK):
    for path in sorted(Path(folder).rglob('*')):
        if path.is_file() and path.parent.name != 'log':
            text = CLOCK.sub('*', path.read_text(errors='backslashreplace'))
            if path.name == 'tb_info.json':  # encrypted, and what lies behind the text in memory with it: that is in the last block
                text = text.rstrip('\0')[:-24]
            note(f'{path}: {len(text)} {hashlib.md5(text.encode()).hexdigest()}')
