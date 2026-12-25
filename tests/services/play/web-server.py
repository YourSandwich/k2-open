"""web-server's scene: a page that asks and orders everything, and stand-ins for master-server and the video program.

Nothing waits for the clock. Each step ends with a mark that the program itself sends back: behind the page's message a
ModeCode, behind master-server's a print id, which comes to the page at once. All that came before the mark belongs to
the step: texts to the page (<), messages to master-server (master) and to the video program (video).
The questions and commands are those of notes/protocol/web_server/contract.md.
Left out are two sample addresses of the library: one asks a server on the internet, the other never ends.
"""
import base64
import ctypes
import hashlib
import http.client
import json
import os
import re
import signal
import socket
import ssl
import struct
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, '/harness/play')
from stage import Program, note, stand_in, until  # noqa: E402

DISK = Path('/mnt/UDISK')
USER, GCODES = DISK / 'creality/userdata', DISK / 'printer_data/gcodes'
MASTER, PAGE, VIDEO = 0x010540ed, 0x01054116, 0x01054118  # queues: to master-server, to web-server, to the video program
ORIGIN, UPLOAD, IPC_NOWAIT, FLAGS = 18, 1845, 0o4000, 0o1666
SHARED = 0x20000  # longer than the picture that master-server shares
MODEL_AT, GCODES_AT = 0x1a4, 0x68dc  # in it: ShareStatePicture.h
libc, buffer = ctypes.CDLL(None, use_errno=True), ctypes.create_string_buffer(0x2014)


class Queue:
    def __init__(self, key, name):
        self.id, self.name = libc.msgget(key, FLAGS), name

    def send(self, number, data=b'', origin=ORIGIN):
        frame = struct.pack('<4i', 1, origin, number, len(data)) + data
        if libc.msgsnd(self.id, frame, len(frame), 0) != 0:
            raise OSError(ctypes.get_errno(), f'message {number} not sent')

    def receive(self):
        size = libc.msgrcv(self.id, buffer, len(buffer) - 4, 0, IPC_NOWAIT)
        if size < 0:
            return None
        _, origin, number, length = struct.unpack_from('<4i', buffer)
        return origin, number, buffer.raw[16:16 + length]

    def drain(self):
        before = None
        while found := self.receive():
            line = f'{self.name} {found[0]} {found[1]} {found[2].hex()}'
            if found[1] == UPLOAD:  # its percent comes as the pieces arrive: the state alone, once
                line = line[:-2]
            if line != before or found[1] != UPLOAD:
                note(line)
            before = line


class Page:
    """A WebSocket of its own: one text per message, and what it gets is a list."""

    def __init__(self, port, tls=False):
        self.socket = connect(port, tls)
        self.socket.sendall(b'GET / HTTP/1.1\r\nHost: printer\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
                            b'Sec-WebSocket-Key: ' + base64.b64encode(b'0123456789abcdef') + b'\r\nSec-WebSocket-Version: 13\r\n\r\n')
        self.data = b''
        while b'\r\n\r\n' not in self.data:
            self.data += self.socket.recv(4096)
        head, self.data = self.data.split(b'\r\n\r\n', 1)
        note('page ' + ' | '.join(line for line in head.decode().split('\r\n') if not line.startswith('Date')))

    def take(self, count):
        while len(self.data) < count:
            if not (more := self.socket.recv(65536)):
                raise ConnectionError('the program closed the live connection')
            self.data += more
        part, self.data = self.data[:count], self.data[count:]
        return part

    def receive(self):
        first, length = self.take(2)
        if length == 126:
            length, = struct.unpack('>H', self.take(2))
        elif length == 127:
            length, = struct.unpack('>Q', self.take(8))
        text = self.take(length)
        return text.decode(errors='backslashreplace') if first & 15 == 1 else f'({first:#x})'

    def send(self, text):
        data, mask = text.encode(), b'\x01\x02\x03\x04'
        size = bytes([0x80 | len(data)]) if len(data) < 126 else b'\xfe' + struct.pack('>H', len(data))
        self.socket.sendall(b'\x81' + size + mask + bytes(byte ^ mask[i & 3] for i, byte in enumerate(data)))

    def until(self, mark):
        while (text := self.receive()) != mark:
            note('< ' + plain(text))


def plain(text):
    """Without what differs from one start to the next: the token's times and signature, and the PC's disk."""
    if found := re.search(r'"videoToken": *"([^"]*)"', text):
        parts = [base64.urlsafe_b64decode(part + '==').decode() for part in found[1].split('.')[:2]]
        return 'videoToken ' + re.sub(r'\d{10}', '<time>', ' '.join(parts))
    text = re.sub(r'("disk(?:Total|Used)Size": *)-?[\d.]+', r'\1<size>', text)
    return re.sub(r'\d{4}(-\d\d){2}_\d\d(-\d\d){2}', '<date>', text)


def connect(port, tls=False):
    stream = socket.create_connection(('127.0.0.1', port), 90)
    if not tls:
        return stream
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.check_hostname, context.verify_mode = False, ssl.CERT_NONE
    return context.wrap_socket(stream)


def request(method, path, body=b'', headers=(), tls=False):
    client = http.client.HTTPConnection('127.0.0.1')
    client.sock = connect(443 if tls else 80, tls)
    try:
        client.request(method, path, body, dict(headers))
        answer = client.getresponse()
        content = answer.read()
    except (ConnectionError, http.client.HTTPException) as error:
        note(f'{method} {path}: {type(error).__name__}')
        return None, b''
    finally:
        client.close()
    heads = sorted(f'{name}: {value}' for name, value in answer.getheaders()
                   if name.lower() not in ('date', 'last-modified', 'etag', 'x-response-tid'))
    shown = content.decode(errors='replace') if len(content) < 3000 else hashlib.sha256(content).hexdigest()
    shown = re.sub(r'("?(?:start_ms|end_ms|cost_ms)"?\s*:\s*)\d+', r'\1<time>', shown)
    shown = re.sub(r'\d{4}-\d\d-\d\d \d\d:\d\d:\d\d', '<date>', shown)
    note(f'{method} {path}{" (TLS)" if tls else ""}: {answer.status} {" | ".join(heads)} | {len(content)} | {shown!r}')
    return answer.status, content


# --- messages of master-server with every field filled

TYPES, WIRE = {}, dict(float=5, fixed32=5, sfixed32=5, double=1, fixed64=1, sfixed64=1, string=2, bytes=2)


def read_types(path):
    name = None
    for line in path.read_text().splitlines():
        if found := re.match(r'message (\w+)', line):
            name = found[1]
            TYPES[name] = []
        elif name and (found := re.match(r'\s*(required|optional|repeated)\s+([\w.]+)\s+\w+\s*=\s*(\d+)', line)):
            TYPES[name].append((found[1], found[2], int(found[3])))


def varint(value):
    out = b''
    while value > 127:
        out, value = out + bytes([value & 127 | 128]), value >> 7
    return out + bytes([value])


def message(name, shift=0, **given):
    """Each number is its field's own plus shift, each text says its field; given: by number, as f3=... ."""
    out = b''
    for label, kind, field in TYPES[name]:
        for turn in range(2 if label == 'repeated' else 1):
            value = given.get(f'f{field}', field + shift + turn)
            if kind in TYPES:
                kind_of, value = 2, value if isinstance(value, bytes) else message(kind, shift + turn)
            elif (kind_of := WIRE.get(kind, 0)) == 2:
                value = value if isinstance(value, bytes) else f'text{value}'.encode()
            out += varint(field << 3 | kind_of)
            if kind_of == 2:
                out += varint(len(value)) + value
            elif kind_of == 5:
                out += struct.pack('<f' if kind == 'float' else '<I', value)
            elif kind_of == 1:
                out += struct.pack('<d' if kind == 'double' else '<Q', value)
            else:
                out += varint(1 if kind == 'bool' else value)
    return out


# --- what the program finds: files and shared memories

SLOT = dict(filamentId='101001', rfid=2, scrap=0, editStatus=1, materialType='PLA', color='0ff8800', brand='Generic', name='One',
            pressure='0.04', diameter='1.75', minTemp=190, maxTemp=240, remainLen='150', filamentLen='330', selected=True)
BIN = dict(num=1, target_temp=50, temperature=31, dry_and_humidity=22, total_time=480, left_time=100, mode=1, auto_dry_enable=1,
           auto_humidity_enable=0, progress=7, materialType=['PLA'])


def boxes(percent, scrap):
    slots = [dict(SLOT, materialId=letter, scrap=scrap, remainLen=str(percent)) for letter in 'ABCD']
    box = dict(boxID='T1', type='CFS', ac=1, dry_and_humidity='33', sn='SN1', temperature='28', state='connect', filament='None',
               material_bin_status=[dict(BIN, progress=scrap)], list=slots)
    return json.dumps(dict(rackMaterial=dict(SLOT, rfid=1), Material=dict(
        type='CFS', enable=1, same_material=[['101001', '0ff8800', ['T1A', 'T1B'], 'PLA']], tnn_map={'T1A': 'T1B'}, info=[box])))


FILES = {
    USER / 'config/system_config.json': dict(device_info=dict(model_str='CR-K2 Plus', device_mac='020000000001', device_sn='SN0')),
    USER / 'history/print_history_record.json': dict(list=[dict(id=n, filename=f'{n}.gcode', usagetime=60 * n, usagematerial=n) for n in (1, 2, 3)]),
    USER / 'delay_image/delay_image_info.json': dict(list=[dict(id=1, videoname='one.mp4', printid='p1')]),
    USER / 'box/material_database.json': dict(result=dict(list=[dict(base=dict(id='01001', brand='Generic', name='One', meterialType='PLA'))])),
    DISK / 'creality/local_gcode/local_gcode_file_info.json': [dict(name='one.gcode', path=str(GCODES / 'one.gcode'), size=7)],
}
CONFIG = '''[stepper_x]
homing_speed: 50
position_max: 351
[printer]
max_velocity: 800
max_accel: 30000
[extruder]
pressure_advance: 0.04
''' + ''.join(f'#*# {line}\n' for line in (  # as Klipper saves a mesh
    '<---------------------- SAVE_CONFIG ---------------------->', '[bed_mesh default]', 'points =', '\t  0.1, 0.2', '\t  0.3, 0.4',
    'x_count = 2', 'y_count = 2', 'min_x = 5.0', 'max_x = 345.0', 'min_y = 5.0', 'max_y = 345.0'))


def share(name, data):
    libc.sem_open(f'/{name}_sem'.encode(), os.O_CREAT, 0o777, 1)
    with open(f'/dev/shm/{name}_shm', 'r+b' if os.path.exists(f'/dev/shm/{name}_shm') else 'w+b') as shared:
        shared.write(data)


def picture(kind):
    """The state as master-server shares it, once for each way to read a word of it."""
    words = {'empty': lambda n: bytes(4), 'numbers': lambda n: struct.pack('<i', n % 90 + 1), 'floats': lambda n: struct.pack('<f', n % 50 + 1.5),
             'texts': lambda n: b'%03d\0' % (n % 1000)}[kind]
    data = bytearray(b''.join(words(n) for n in range(SHARED // 4)))
    if kind == 'numbers':  # a K2 Plus, and the folder in which files may be renamed and deleted
        data[MODEL_AT:MODEL_AT + 4] = struct.pack('<i', 1013)
        data[GCODES_AT:GCODES_AT + 32] = str(GCODES).encode().ljust(32, b'\0')
    share('device_state', data)


def prepare():
    read_types(Path('/proto/SystemServer.proto'))
    for path, content in FILES.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(content))
    (DISK / 'printer_data/config').mkdir(parents=True)
    (DISK / 'printer_data/config/printer.cfg').write_text(CONFIG)
    GCODES.mkdir(parents=True)
    for name in ('one.gcode', 'two.gcode'):
        (GCODES / name).write_text('G28\nM84')
    (USER / 'delay_image/video').mkdir()
    (USER / 'delay_image/video/one.mp4').write_bytes(bytes(range(256)) * 40)
    (DISK / 'creality/local_gcode/humbnail').mkdir()
    (DISK / 'creality/local_gcode/humbnail/one.png').write_bytes(b'\x89PNG\r\n')
    pages = Path('/usr/share/frontend/downloads')  # /etc/init.d/app makes it
    pages.mkdir(parents=True)
    (pages / 'defData').mkdir()
    picture('empty')
    share('materail_box', b''.ljust(0x100000, b'\0'))
    share('print_object', b''.ljust(0x100000, b'\0'))


# --- the steps

QUESTIONS = [('ReqPrinterPara', 0), ('ReqPrinterPara', 1), ('reqGcodeFile', 1), ('reqHistory', 1), ('reqElapseVideoList', 1), ('reqOtaInfo', 1),
             ('reqPrinterCfg', 1), ('reqProbedMatrix', 1), ('reqPrintObjects', 1), ('reqMaterials', 1), ('diskTotalSize', 1), ('diskUsedSize', 1),
             ('boxsInfo', 1), ('colorMatch', str(GCODES / 'one.gcode')), ('boxConfig', 1), ('getToken', 1), ('materialBinStatus', {'addr': -1}),
             ('materialBinStatus', {'addr': 1}), ('materialBinStatus', {}), ('unknown', 1)]
NUMBERS = '''fan fanCase fanAuxiliary nozzleTempControl boxTempControl stop pause repoPlrStatus setFeedratePct setFlowratePct enableSelfTest
    motorLock heatersOff velocityLimits accelerationLimits cornerVelocityLimits accelToDecelLimits videoElapse nozzleMoveSnapshot videoElapseFrame
    videoElapseInterval bedTempAutoPid nozzleTempAutoPid startAutoPid materialDetect powerLossSw autoLevel restartKlipper restartFirmware
    resetSystem lightSw savePara aiSw aiDetection aiPausePrint aiFirstFloor cleanErr speedMode errorHandling'''.split()
TEXTS = 'gcodeCmd setPosition autohome setZOffset pressureAdvance smoothTime resonanceTest manualLevel linuxUpgrade mcuUpgrade hostname'.split()
DRY = dict(addr=1, num=1, dryMode=1, targetTemp=50, totalTime=60, materialType=['PLA'])
COMMANDS = [
    *((name, value) for name in NUMBERS for value in (1, 0, 57, 200.5, 'x')), *((name, value) for name in TEXTS for value in ('0.25', '', 7)),
    ('bedTempControl', dict(num=0, val=60)), ('bedTempControl', dict(num=2, val=61)), ('bedTempControl', 60),
    ('opGcodeFile', f'printprt:{GCODES}/one.gcode'), ('opGcodeFile', f'renameprt:{GCODES}/two.gcode:{GCODES}/three.gcode'),
    ('opGcodeFile', f'deleteprt:{GCODES}/three.gcode'), ('opGcodeFile', 'deleteprt:/etc/passwd'), ('opGcodeFile', 'else'),
    ('multiColorPrint', dict(gcode=f'{GCODES}/one.gcode', printId='p7', enableSelfTest=1)), ('excludeObjects', ['one', 'two', 3]),
    ('setPrinterCfg', dict(stepper_x=dict(homing_speed='55', position_max=''), printer=dict(max_velocity='700'))), ('rmProbedMatrix', 1),
    ('exportLog', 1), ('ctrlVideoFiles', dict(cmd='rename', printId='p1', file='one.mp4', targetname='two.mp4')),
    ('ctrlVideoFiles', dict(cmd='remove', printId='p1', file='two.mp4')),
    ('colorMatch', dict(path=f'{GCODES}/one.gcode', list=[dict(id='T1A', boxId=1, materialId=0)])),
    ('boxConfig', dict(autoRefill=1, cAutoFeed=1, cSelfTest=2, cAutoUpdateFilament=1)), ('modifyMaterial', dict(boxId=1, id=0, type='PLA', vendor='Generic', name='One', color='#ff8800',
                                                                      minTemp=190, maxTemp=240, pressure=0.04)),
    ('feedInOrOut', dict(boxId=1, materialId=1, isFeed=1)), ('dryBox', DRY), ('dryBox', dict(addr=1)),
    ('autoDry', dict(addr=1, keepDryBinChoice=1, enable=1)), ('autoHum', dict(addr=1, keepHumidityBinChoice=1, enable=1)),
    ('dryPause', dict(addr=1, num=1, dryPauseContinue=0)), ('dryPause', {}), ('unknown', 1)]
LISTS = [USER / 'history/print_history_record.json', USER / 'delay_image/delay_image_info.json', DISK / 'creality/local_gcode/local_gcode_file_info.json']


def scene(program, to_page, master, video):
    until(lambda: 'start listening path' in log(), 'the start')
    page = Page(9999)
    for _ in range(2):  # every value, and the number of pages: another thread sends them
        note('< ' + plain(page.receive()))
    marks = iter(range(1000))

    def from_master(number, data=b'', origin=ORIGIN):
        mark = f'mark{next(marks)}'
        note(f'\n# message {number} {data[:200].hex()}')
        to_page.send(number, data, origin)
        to_page.send(1843, mark.encode())
        page.until(f'{{ "printId": "{mark}" }}')
        master.drain()

    def from_page(text):
        note('\n> ' + text)
        page.send(text)
        page.send('{"ModeCode": "heart_beat"}')
        page.until('ok')
        master.drain()

    def say(method, name, value):
        from_page(json.dumps(dict(method=method, params={name: value})))

    from_master(5000, b'\x0a\x05hello')
    from_master(1800, message('ServerTest'))
    for kind in ('numbers', 'floats', 'texts', 'empty', 'numbers'):
        note(f'\n# the state: {kind}')
        picture(kind)
        for number in (1805, 1807, 1819):
            from_master(number)
    for shift in (0, 1, 0):  # without 1811, a position: it ends the program, notes/issues/web_server.md
        for number, name in ((1703, 'PrintWorkInfo'), (1822, 'DelayImagePrefer'), (1824, 'TempAutoPidPreferList'),
                             (1825, 'ReportAutoLevelRes'), (1827, 'PowerLossPrefer'), (1831, 'AiControlPrefer'), (1837, 'GeneralRes'),
                             (1842, 'MaterialBoxConfig'), (1803, 'WebControlPrint')):
            from_master(number, message(name, shift))
    from_master(1809, message('SendString', f1=str(GCODES / 'one.gcode').encode() + b'\0'))
    from_master(1829, message('LocalGcodeInfo', f3=str(LISTS[2]).encode()))
    for content in (boxes(100, 1), boxes(90, 1), boxes(90, 5), '{', boxes(100, 1)):
        share('materail_box', content.encode() + b'\0')
        from_master(1839)
    from_master(1840, message('MutableTypeData', f4=json.dumps(dict(SLOT, boxID='T1', materialId='B', name='Two')).encode()))
    for content, excludable in ((dict(objects=[dict(name='a')], excluded_objects=['a'], current_object='a'), b''), ({}, b'0\0'), ({}, b'')):
        share('print_object', json.dumps(content).encode() + b'\0')
        from_master(1833, excludable)
    for data in (b'2570\tone text\0', b'0\0', b'x\0'):
        from_master(1847, data)
    from_master(1844)
    for number in (1701, 1703, 1800, 1803, 1809, 1811, 1813, 1822, 1824, 1825, 1827, 1829, 1831, 1837, 1840, 1842, 5000):
        from_master(number, b'\xff')  # not a message at all
    from_master(1999)

    for name, value in QUESTIONS:
        say('get', name, value)
    for name, value in COMMANDS:
        say('set', name, value)
    for fault in (b'101\tone text\0', b'2570\0'):  # what the page's answer to an error does depends on the error
        from_master(1847, fault)
        for value in (0, 1, 2):
            say('set', 'errorHandling', value)
    for _ in range(2):  # the second while the first one runs
        say('set', 'refreshBox', dict(boxId=1, materialId=0))
    from_master(1803, message('WebControlPrint'))
    note('\n# deleteHistory: the answer comes when the file is written')
    page.send(json.dumps(dict(method='set', params=dict(deleteHistory=[2, 'x']))))
    note('< ' + plain(page.receive()))
    for text in ('', 'x', '[]', '{"method": "get"}', '{"method": "else", "params": {}}', '{"method": 1, "params": {}}'):
        from_page(text)
    for name, value in QUESTIONS:
        say('get', name, value)

    for path in LISTS:  # another program writes a list
        note(f'\n# {path.name} is written')
        content = json.loads(path.read_text())
        path.write_text(json.dumps(content))
        note('< ' + plain(page.receive()))

    http_steps(page, video, to_page, master)
    note('\n# the live connection with TLS')
    try:
        Page(9998, True)
    except ssl.SSLError as error:  # stock has no certificate there: notes/issues/web_server.md
        note(error.reason)
    for port, tls in ((443, True), (80, False)):  # the ports for files take it as well; /info names 443 for it
        note(f'\n# the live connection on port {port}')
        second = Page(port, tls)
        second.receive()  # every value, or the number of pages: two threads send them
        second.send('{"ModeCode": "heart_beat"}')
        while second.receive() != 'ok':
            pass
        note('< ok')
        note('< ' + page.receive())  # the first page hears of each that comes and goes
        second.socket.close()
        note('< ' + page.receive())

    forced = message('UpgradeInfo', f1=0, f2=1)
    for number in (1813, 1701):
        from_master(number, message('UpgradeInfoList'))
        from_master(number, message('UpgradeInfoList', f1=forced, f2=forced))
    say('get', 'reqOtaInfo', 1)
    say('set', 'fan', 1)  # an update that is forced lets nothing through

    note('\n# signals')
    program.process.send_signal(signal.SIGHUP)
    until(lambda: 'ignore signal' in log(), 'SIGHUP')
    program.process.send_signal(signal.SIGTERM)
    status, text = program.end()
    # the signal may catch the logger in the middle of a line, which then throws
    note(f'status {status}, ' + repr(re.sub(r'terminate called.*\n +what.*\n', '', text)))


def form(content, boundary='XX'):
    return (f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="f"\r\nContent-Type: application/octet-stream\r\n\r\n'.encode()
            + content + f'\r\n--{boundary}--\r\n'.encode())


def http_steps(page, video, to_page, master):
    note('\n# HTTP')
    kind = {'Content-Type': 'multipart/form-data; boundary=XX'}
    small, large = b'G28\nM104 S0\n', b''.join(b'G1 X%d\n' % n for n in range(200000))
    for name, content in (('small%20one.gcode', small), ('large.gcode', large)):
        for given in ({}, {'MD5': hashlib.md5(content).hexdigest()}, {'MD5': '0' * 32}):
            request('POST', f'/upload/{name}', form(content), {**kind, **given})
            master.drain()
            request('GET', f'/downloads/gcode/{name}')
    request('POST', '/upload/..%2F..%2Fup.gcode', form(small), kind)
    master.drain()
    for path in ('/info', '/ping', '/data', '/html/index.html', '/paths', '/service', '/get?a=1&b=two', '/wildcard-one', '/async', '/sleep?t=10',
                 '/setTimeout?t=10', '/query?x=1&y=2', '/', '/downloads/', '/downloads/defData/', '/downloads/gcode/one.gcode', '/downloads/gcode/none',
                 '/downloads/video/one.mp4', '/downloads/video/none.mp4', '/downloads/humbnail/one.png', '/downloads/humbnail/none.png',
                 f'/downloads/thumbnail/{GCODES}/one.gcode', f'/downloads/thumbnail/{GCODES}/one.gcode'.replace('/mnt', '%2Fmnt').replace('/UDISK/printer_data/gcodes/', '%2FUDISK%2Fprinter_data%2Fgcodes%2F'), '/downloads/thumbnail/%2Fetc%2Fpasswd', '/none', '/../etc/passwd'):
        request('GET', path)
    request('GET', '/downloads/gcode/large.gcode', headers={'Range': 'bytes=5-20'})
    request('OPTIONS', '/upload/x', headers={'Origin': 'http://a', 'Access-Control-Request-Method': 'POST'})
    request('HEAD', '/ping')
    request('DELETE', '/group/one/user/2')
    for path, kind, body in (('/echo', 'text/plain', b'hello'), ('/kv', 'application/x-www-form-urlencoded', b'a=1&b=2'), ('/json', 'application/json', b'{"a": 1}'),
                             ('/json', 'text/plain', b'x'), ('/form', 'multipart/form-data; boundary=XX', form(b'one')), ('/test', 'application/json', b'{"a": 1}'),
                             ('/login', 'application/json', b'{"username": "a", "password": "b"}'), ('/login', 'application/json', b'{'), ('/grpc', 'application/grpc', b'x')):
        request('POST', path, body, {'Content-Type': kind})
    request('GET', '/info', tls=True)

    note('\n# the call for the live picture')
    page.send('{"method": "get", "params": {"getToken": 1}}')
    token = json.loads(page.receive())['videoToken']
    for body in (b'', b'!', base64.b64encode(b'{}'), base64.b64encode(b'{"token": "x"}')):
        request('POST', '/call/webrtc_local', body)
    call = threading.Thread(target=request, args=('POST', '/call/webrtc_local', base64.b64encode(json.dumps(dict(token=token, sdp='offer')).encode())))
    call.start()
    origin, number, _ = until(video.receive, 'the call')
    note(f'video {origin} {number}')
    to_page.send(1099, b'{"sdp": "answer"}', origin)
    call.join()


def log():
    folder = USER / 'log'
    return ''.join(path.read_text(errors='replace') for path in sorted(folder.glob('web-server*'))) if folder.is_dir() else ''


stand_in('/usr/bin/webrtc_local')
Path('/usr/bin/7z').write_text("#!/bin/sh\nprintf ' 50%%\\r100%%\\n'\n")  # says nothing of its command line: a password is in it
prepare()
queues = Queue(PAGE, 'page'), Queue(MASTER, 'master'), Queue(VIDEO, 'video')
running = Program('/usr/bin/web-server')
try:
    scene(running, *queues)
finally:
    running.process.kill()
    for trace in Path('/out/trace').iterdir():
        trace.write_bytes(re.sub(rb"-p'[^']*'", b'-p<password>', trace.read_bytes()))
    Path('/out/raw.program').write_text(re.sub(r"-p'[^']*'", '-p<password>', log()))
    time.sleep(0.1)
note('\n# files')
for path in sorted(DISK.rglob('*')):
    if path.is_file() and 'log/' not in str(path):
        note(f'{path} {path.stat().st_size} {hashlib.sha256(path.read_bytes()).hexdigest()}')
