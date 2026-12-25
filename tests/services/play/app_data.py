"""What the scene of app-server puts before it: the printer's state, its files, the cloud's answers and its orders, all made up."""
import gzip
import struct

DISK = '/mnt/UDISK'
DATA = f'{DISK}/creality/userdata'
GCODES = f'{DISK}/printer_data/gcodes'
STICK = '/mnt/exUDISK/sda1'
WEB = 'https://files.invalid'  # the name server of cloud.py gives every name the loopback's address

# Where the values lie in master-server's block (ShareStatePicture.h, SaveFile.h, ShareState.h), its size, and the start of the state.
PICTURE, STATE = 0x6fb8, 0x5740
PLACES = {
    'sysVersion': 0, 'fwVersion': 0x24, 'hwVersion': 0x44, 'hw1Version': 0x64, 'stVersion': 0x84, 'model': 0x1a4, 'modelStr': 0x1a8,
    'dn': 0x1d4, 'deviceMac': 0x1f4, 'deploySetting': 0x218, 'language': 0x220, 'lightSw': 0x230, 'totalTime': 0x25c,
    'enableSelfTest': 0x260, 'agreePrivacy': 0x294, 'deviceName': 0x2e0, 'totalMaterial': 0x320, 'darkUpgradeSw': 0x32c, 'zOffset': 0x3710,
    'ethernet': STATE + 0x10, 'deviceStatus': STATE + 0x24, 'printState': STATE + 0x2c, 'levelled': STATE + 0x13c,
    'faultCode': STATE + 0x148, 'faultValue': STATE + 0x550, 'homed': STATE + 0x1184, 'gcodePath': STATE + 0x119c,
    'udiskPath': STATE + 0x129c, 'prepareStage': STATE + 0x13a0, 'load': STATE + 0x1424, 'quit': STATE + 0x1428}
CONFIG = {'sysVersion': '1.1.8.0', 'fwVersion': 'fw 1', 'hwVersion': 'hw 2', 'hw1Version': 'hw 3', 'stVersion': '1', 'model': 1013,
          'modelStr': 'F008', 'dn': 'made-up-dn', 'deviceMac': '020000000007', 'deploySetting': 2, 'language': 1, 'lightSw': 1,
          'totalTime': 123456, 'enableSelfTest': 1, 'agreePrivacy': 0, 'deviceName': 'made-up printer', 'totalMaterial': 7654321,
          'darkUpgradeSw': 0, 'zOffset': 0}
IDLE = {'ethernet': 1, 'deviceStatus': 0, 'printState': 0, 'levelled': 0, 'faultCode': 0, 'faultValue': '', 'homed': 1, 'gcodePath': GCODES,
        'udiskPath': STICK, 'prepareStage': 0, 'load': 0, 'quit': 0}
STATES = (
    {'printState': 10, 'deviceStatus': 3, 'load': 11}, {'printState': 1, 'prepareStage': 50, 'load': 36, 'quit': 34, 'ethernet': 0},
    {'printState': 11, 'levelled': 100, 'load': 32}, {'printState': 2, 'faultCode': 2831, 'faultValue': 'sub 1', 'quit': 11},
    {'printState': 12, 'faultCode': 0, 'prepareStage': 100, 'quit': 31}, {'printState': 30, 'load': 7}, {'printState': 3},
    {'printState': 4}, {'printState': 13}, {'printState': 5}, {'printState': 6}, {'printState': 99}, {'printState': 0})


def picture(values):
    """master-server's block. Every word of the state holds a number of its own, so a value read from the wrong place shows."""
    block = bytearray(PICTURE)
    for at in range(STATE, PICTURE, 4):
        struct.pack_into('<i', block, at, (at - STATE) * 101)
    for name, value in values.items():
        data = struct.pack('<i', value) if isinstance(value, int) else value.encode() + b'\0'
        block[PLACES[name]:PLACES[name] + len(data)] = data
    return bytes(block)


def pack(*fields):
    """A protobuf message: pairs of number and value, a whole number or bytes."""
    message = b''
    for number, value in fields:
        if isinstance(value, bytes):
            message += varint(number << 3 | 2) + varint(len(value)) + value
        else:
            message += varint(number << 3) + varint(value & 0xffffffffffffffff)
    return message


def varint(value):
    data = b''
    while value > 127:
        data, value = data + bytes([value & 127 | 128]), value >> 7
    return data + bytes([value])


def slot(letter, rfid, colour, kind='PLA', **more):
    return {'materialId': letter, 'rfid': rfid, 'editStatus': 1, 'density': 1.27, 'diameter': '1.75', 'filamentId': f'10100{letter}', 'state': 2,
            'scrap': 1, 'remainLen': '40', 'filamentLen': '330', 'materialType': kind, 'color': colour, 'brand': 'Made-up', 'name': f'Hyper {kind}',
            'minTemp': 190, 'maxTemp': 240, 'pressure': '0.04', **more}


BOXES = {
    'Material': {
        'type': 'CFS', 'same_material': [['101001', '0ff0000', ['T1A', 'T2B'], 'PLA']], 'tnn_map': {'T1A': 'T1A', 'T1B': 'T2B', 'T1C': 'T1C'},
        'info': [
            {'boxID': 'T1', 'state': 'connect', 'dry_and_humidity': '35', 'version': '1.1.3', 'sn': 'made-up-box', 'type': 'CFS', 'filament': 'A',
             'ac': 1,
             'material_bin_status': [{'num': 1, 'target_temp': 55, 'temperature': 31, 'dry_and_humidity': 20, 'total_time': 60, 'left_time': 12,
                                      'mode': 1, 'auto_dry_enable': 1, 'auto_humidity_enable': 0, 'progress': 80, 'humidity_fan_on': 1,
                                      'materialType': ['PLA']}],
             'list': [slot('A', 2, '#0ff0000'), slot('B', 1, '#00ff00', 'PETG', remainLen='x'), slot('C', 2, '#00000ff', 'ABS', remainLen='0.01'),
                      slot('D', 0, 'None', 'None', brand='None', name='None', pressure='None')]},
            {'boxID': 'T2', 'state': 'connect', 'dry_and_humidity': 'None', 'version': '1.0.9', 'type': 'CFS-Pro', 'filament': '',
             'list': [slot('B', 3, '#0112233')]},
            {'boxID': 'T3', 'state': 'None', 'list': []}]},
    'rackMaterial': {**slot('A', 2, '#0abcdef', 'TPU'), 'attach': True, 'selected': False}}
OBJECTS = {'current_object': 'cube_0', 'excluded_objects': ['cube_1'],
           'objects': [{'name': f'cube_{n}', 'center': [10.5 + n, 20], 'polygon': [[n, 1.5], [n + 9, 1.5], [n + 9, 11]]} for n in range(90)]}

PART = 'G28\nG1 X10 Y10 F6000\n' * 20


def file(name, **more):
    return {'name': name, 'path': f'{GCODES}/{name}', 'type': 1, 'file_size': 1000, 'create_time': 1700000000, 'timeCost': 3600,
            'preview': f'/{name}.png', 'material': 'PLA;PETG', 'materialColors': '#0ff0000;#000ff00', 'filamentWeight': '12.5, 3.25',
            'materialUsed': '4000.5,900,50', 'match': 'T1A=T1A T1B=T2B', **more}


FILES = [file('a.gcode'), file('grey.gcode', materialColors='', material='', match=''), file('unread.gcode', match=''),
         {'type': 4, 'custom_types': 3, 'name': 'model.3mf', 'path': f'{GCODES}/model.3mf', 'file_size': 9, 'create_time': 1700000001,
          'file': [file('plate_1.gcode'), file('plate_2.gcode', materialColors='')]},
         {'type': 4, 'name': 'folder', 'path': f'{GCODES}/folder', 'file': [file(f'n{n}.gcode') for n in range(9)]}]
VIDEOS = {'list': [
    {'printId': f'print-{n}', 'name': f'{GCODES}/v{n}.gcode', 'gcodename': f'v{n}', 'starttime': 1700000000 + n, 'printtime': 600,
     'video': f'{DATA}/delay_image/video/v{n}.mp4', 'videoname': f'v{n}.mp4', 'duration': 9, 'size': 4096, 'upload': 0, 'videoid': n}
    for n in range(12)]}


def material(name, **more):
    return {'printerIntName': 'F008', 'nozzleDiameter': ['0.4'],
            'kvParam': {'filament_type': 'PLA', 'filament_density': '1.24', 'nozzle_temperature': '220'},
            'base': {'id': f'id-{name}', 'brand': 'Creality', 'name': name, 'meterialType': 'PLA', 'density': 1.24, 'diameter': '1.75',
                     'minTemp': 190, 'maxTemp': 240}, **more}


DATABASE = {'code': 0, 'result': {'version': '100', 'count': 2, 'list': [material('Hyper PLA'), material('Old', userMaterial='/gone.json')]}}
USER_MATERIAL = {
    'name': 'My PLA', 'inherits': 'Hyper PLA @Creality K2 Plus 0.4 nozzle', 'version': '1', 'filament_density': ['1.31'], 'filament_type': ['PLA+'],
    'filament_diameter': ['1.70'], 'nozzle_temperature': ['225'], 'nozzle_temperature_range_low': ['195'], 'nozzle_temperature_range_high': ['235']}
API = '/api/cxy/v2'


def newer(version, name, force=False):
    return {'code': 0, 'result': {'versionNumber': version, 'name': name, 'firmwareSize': 1234, 'downloadUrl': f'{WEB}/{name}', 'isForce': force,
                                  'updateDescription': ['one line', 'another']}}


ANSWERS = {
    f'{API}/device/registerDevice': {'code': 0, 'result': {'tbToken': 'made-up-token', 'tbId': 'made-up-id', 'deviceName': 'made-up-name'}},
    f'{API}/firmware/checkUpgrade': newer('1.1.9.0', 'system.img'),
    f'{API}/slice/profile/official/material/printerParameter':
        {'code': 0, 'result': {'version': '101', 'count': 130, 'list': [material('Hyper PLA'), material('CR-PETG')]}},
    f'{API}/slice/profile/user/listJwt':
        {'code': 0, 'result': {'count': 3, 'list': [
            {'printerIntName': 'F008', 'zipUrl': f'{WEB}/{name}.json', 'version': '1', 'type': 'materia'} for name in ('mine', 'odd', 'none')]}},
    f'{API}/device/printerTypeListNew':
        {'code': 0, 'result': {'list': [{'name': 'K2', 'internalName': 'F021'}, {'name': 'K2 Plus', 'internalName': 'F008'}]}},
    f'{API}/device/user/onwerInfo': {'code': 0, 'result': {'nickName': 'nobody', 'userId': 7, 'avatar': f'{WEB}/face.jpg'}},
    f'{API}/device/user/localPrint': {'code': 0, 'result': {'id': 'cloud-print-1'}},
    f'{API}/device/user/localGcodeSubmit': {'code': 0, 'result': {}},
    f'{API}/device/user/preCommitLog':
        {'code': 0, 'result': {'logFileId': 'log-7', 'uploadPolicy': {
            'Host': f'{WEB}/store', 'Key': 'logs/7', 'OSSAccessKeyId': 'made-up', 'Signature': 's', 'Policy': 'p', 'Callback': 'c'}}},
    f'{API}/device/preSubmitTimelapse': {'code': 0, 'msg': 'ok', 'result': {'enough': False}},
    '/mine.json': USER_MATERIAL, '/odd.json': {'inherits': 'nobody'}, '/none.json': {}, '/store': 'kept'}
FORCED = {f'{API}/firmware/checkUpgrade': newer('1.1.9.0', 'system.img', force=True)}
DOWNLOADS = {
    '/part.gz': ('part.gcode.gz', gzip.compress(PART.encode(), mtime=0)), '/plain': ('plain%20part.gcode', PART.encode()),
    '/system.img': ('system.img', b'an image'), '/box.bin': ('box.bin', b'a box'), '/face.jpg': ('face.jpg', b'a face')}

MATCH = [
    {'filamentId': 'T1A', 'filamentType': 'PLA', 'filamentsColor': '#FFFF0000', 'cId': 'T2B'},
    {'filamentType': 'PETG', 'filamentsColor': '#00ff00', 'cId': 'T1A'}]
LOADS = (  # an order that loads a file, and the state it ends in: 0 loaded, 2 failed
    ({'print': f'{WEB}/part.gz', 'printId': 'print-20', 'gcodeName': 'nice.gcode', 'enableCfs': 1, 'filamentsList': MATCH}, 0),
    ({'print': 'http://files.invalid/plain', 'enableSelfTest': 1}, 0), ({'print': f'{WEB}/missing'}, 2),
    ({'parseGCode': f'{WEB}/part.gz', 'gcodeName': 'x.gcode'}, 0), ({'parseGCode': f'{WEB}/missing'}, 2))
DRY = {'addr': 1, 'num': 2, 'dryMode': 1, 'targetTemp': 55, 'totalTime': 240, 'materialType': ['PLA', 'PETG', 3]}
PHONE = {
    'cId': 'T1B', 'filamentsColor': '#FF00FF00', 'filamentType': 'PLA', 'nozzleTempMin': '195', 'nozzleTempMax': '235', 'cPressureAdvance': '0.05',
    'cBrandName': 'Creality', 'name': 'Hyper PLA'}
SET = [
    {'printId': 'print-7'}, {'printId': ''}, {'printId': 'print-8', 'opGcodeFile': f'{GCODES}/a.gcode', 'enableCfs': 1, 'filamentsList': MATCH},
    {'opGcodeFile': f'{GCODES}/a.gcode', 'printId': 'print-9'}, {'opGcodeFile': f'{GCODES}/grey.gcode', 'enableCfs': 1, 'filamentsList': MATCH[:1]},
    {'opGcodeFile': 7}, {'enableCfs': 1, 'printId': 'print-10'}, {'hostname': 'another name'}, {'hostname': ''},
    {'speedMode': 2, 'setFeedratePct': 80, 'gcodeCmd': 'M117 x'}, {'speedMode': -1}, {'setFeedratePct': 120}, {'gcodeCmd': 'G28'},
    {'feed': 1, 'feedStateTemp2': 220}, {'feed': 1, 'cId': 'T1A', 'feedStateTemp2': 230}, {'feed': 0, 'cId': 'R1A'}, {'feed': 0, 'cId': 'T2B'},
    {'feed': 5}, {'feedStateTemp2': 210, 'feed': 0}, {'feedStateTemp2': 210}, {'deleteLocalFiles': [f'{GCODES}/old.gcode', '/etc/passwd', 5]},
    {'deleteLocalFiles': 'x'}, {'ctrlVideoFiles': {'cmd': 'remove', 'printId': 'print-1', 'file': '/v1.mp4'}},
    {'ctrlVideoFiles': {'cmd': 'rename', 'file': '/v1.mp4', 'targetname': 'w1.mp4'}}, {'ctrlVideoFiles': {'cmd': 'rename', 'file': '/v1.mp4'}},
    {'ctrlVideoFiles': {'cmd': 'play', 'file': '/v1.mp4'}},
    {'ctrlVideoFiles': {'cmd': 'upload', 'printId': 'nobody', 'file': '/v1.mp4', 'token': 't'}},
    {'reNameGcode': {'filePath': f'{GCODES}/first.gcode', 'type': 1, 'reName': 'second.gcode'}},
    {'reNameGcode': {'filePath': f'{STICK}/s.gcode', 'type': 2, 'reName': 't.gcode'}},
    {'reNameGcode': {'filePath': '/etc/passwd', 'type': 1, 'reName': 'p'}}, {'reNameGcode': {'filePath': f'{GCODES}/x', 'type': 1, 'reName': '../y'}},
    {'reNameGcode': {}}, {'chatteringOpt': 1}, {'autoLeveling': 1}, {'autoLeveling': 1}, {'led': 0}, {'led': 'on'}, {'firstFaultReminder': 1},
    {'firstLayer': 1}, {'enableFaultStop': 0}, {'enableAITest': 1, 'enableSelfTest': 0}, {'sensitivity': 'vocational'}, {'sensitivity': 'wild'},
    {'normal': 1}, {'vocational': 1}, {'flowCalibration': 1}, {'flowRateCalibration': 0}, {'nozzleMoveSnapshot': 1}, {'videoElapse': 0},
    {'version': '1.1.8.0'}, {'version': '1.0.0.1'}, {'force': 0}, {'exportLog': 0}, {'autohome': 7}, {'setPosition': 'X10 Y10'}, {'setPosition': ''},
    {'setFlowratePct': 95}, {'repoPlrStatus': 5}, {'repoPlrStatus': 6}, {'repoPlrStatus': 1}, {'pause': 1}, {'pause': 0}, {'stop': 1},
    {'enableSelfTest': 1}, {'bedTemp2': 60}, {'boxTemp2': 45}, {'nozzleTemp2': 215}, {'auxiliaryFanPct': 30}, {'caseFanPct': 40}, {'modelFanPct': 50},
    {'modelFanPct': None}, {'autoRefill': 1}, {'cAutoFeed': 1, 'cSelfTest': 0}, {'cSelfTest': 1}, {'cAutoUpdateFilament': 1},
    {'setPrinterPowerOff': 1}, {'times_left_toprint': 1}, {'ReqPrinterPara': 1}, {'formatTf': 1}, {'token': 'made-up'}, {'errorHandling': 0},
    {'errorHandling': 1}, {'errorHandling': 2}, {'errorHandling': 3}, {'cleanErr': 1}, {'excludeObjects': ['cube_2', 'cube_3', 4]},
    {'excludeObjects': 'x'}, {'logoutUserId': '7'}, {'parseLocalGCodeFile': f'{GCODES}/a.gcode'}, {'parseLocalGCodeFile': ''},
    {'cancelParseGCode': f'{WEB}/plain'}, PHONE, {**PHONE, 'cId': 'R1A', 'name': 'unknown'}, {'cId': 'T1'}, {'cId': 'T1A'},
    {'cId': 'T1C', 'cRFIDRefresh': 1}, {'cPressureAdvance': '0.03', 'cId': 'T1A'}, {'filamentType': 'ABS', 'cId': 'T1D'},
    {'cRFIDRefresh': 1, 'cId': 'T2B'}, {'cRFIDRefresh': 1}, {'webrtc': {'type': 'offer', 'sdp': 'x'}}, {'webrtc': 1}, {'darkUpgrade': 1},
    {'darkUpgrade': 'x'}, {'upgradeStatus': 3}, {'dryBox': DRY}, {'dryBox': {**DRY, 'materialType': []}}, {'dryBox': {'addr': 1}}, {'dryBox': 1},
    {'autoDry': {'addr': 1, 'keepDryBinChoice': 1, 'enable': 1}}, {'autoDry': {'addr': 1}},
    {'autoHum': {'addr': 2, 'keepHumidityBinChoice': 0, 'enable': 0}}, {'autoHum': {}}, {'dryPause': {'addr': 1, 'num': 1, 'dryPauseContinue': 0}},
    {'dryPause': {'addr': 1, 'num': 1, 'dryPauseContinue': 1}}, {'dryPause': {'addr': 1}}, {'nobody': 1}, {}]
GET = [
    {'allPrintTime': 1}, {'allPrintTime': 0}, {'spaceInfo': 1}, {'spaceInfo': 0}, {'pFileList': 1}, {'pFileList': 2, 'onePageNum': 3},
    {'pFileList': 9}, {'uFileList': 1}, {'getVideoFiles': 1}, {'getElapseInfor': 1, 'pageNo': 1}, {'pageNo': 2, 'getElapseInfor': 1},
    {'pageNo': 9, 'getElapseInfor': 1}, {'pageNo': 1}, {'getRecDetail': 1}, {'getRecOutline': 1}, {'printObjects': 1}, {'printObjects': 40},
    {'printObjects': 0}, {'cfsList': 1}, {'cfsList': 2}, {'cfsInfo': 1}, {'cId': 'T1A'}, {'cId': 'R1A'}, {'cId': 'T4A'}, {'cId': ''},
    {'queryParseGCode': f'{GCODES}/a.gcode'}, {'queryParseGCode': f'{GCODES}/grey.gcode'}, {'queryParseGCode': f'{GCODES}/unread.gcode'},
    {'queryParseGCode': f'{STICK}/s.gcode'}, {'queryParseGCode': f'{WEB}/never'}, {'lang': 'de', 'AISettingList': 1},
    {'AISettingList': 1, 'lang': 'zh'}, {'AISettingList': 1}, {'AISettingList': 0}, {'isOtaForce': 1}, {'nobody': 1}]

WORK = [
    (1, 41), (2, f'{GCODES}/a.gcode\0'.encode()), (3, 1000), (4, 1700000000), (5, 1700000100), (6, 3600), (7, 4000), (8, 1), (9, b'/t.png'),
    (10, f'{DATA}/photo.png'.encode()), (11, 0), (12, 0), (13, 0), (14, 0), (15, b'slicer'), (16, b'')]


def work(number, way, print_id=b''):
    """PrintWorkInfo: a print begins, from the screen, the app or after a power loss."""
    changed = {1: number, 8: way, 16: print_id}
    return pack(*((field, changed.get(field, value)) for field, value in WORK))


def update(device, **values):
    """UpgradeInfoList with one device in it."""
    numbers = {'version': 3, 'url': 7, 'progress': 8, 'state': 10}
    return pack((1, pack((1, device), *((numbers[name], value) for name, value in values.items()))))


# From master-server: number, name, payloads. Each number also gets an empty payload and one that is no message.
MESSAGES = [
    (1140, pack((1, 1))), (1129, pack((1, 0))), (1129, pack((1, 1))), (1129, pack((1, 2))), (1128, pack((1, 0), (2, 5))), (1128, pack((1, 9))),
    (1123, pack((1, 1))), (1103, pack((1, 0))), (1103, pack((38, b''))), (1113, pack((1, 1000), (2, -250), (3, 33), (4, 0))),
    (1111, pack((1, b'/a/path\0'))), (1003, pack((1, b'/video.mp4'))), (1121, pack((1, 1), (2, 3))),
    (1125, pack((1, 1), (3, 1), (4, 0), (5, 1), (12, 1), (14, 0), (17, 2))), (1125, pack((17, 1))),
    (1138, pack((1, 3), (2, b'192.0.2.9'), (3, b'a-net'))), (1138, pack((1, 0))), (1148, b''),
    (1149, pack((4, (b'{"Material": {"boxID": "T1", "materialId": "B", "filamentId": "0id", "color": "#0010203", '
                     b'"materialType": "PLA", "brand": "None"}}')))),
    (1149, pack((4, b'{"rackMaterial": {"filamentId": "1id", "color": "#0a0b0c0", "materialType": "ABS", "pressure": "0.1"}}'))),
    (1149, pack((4, b'no JSON'))), (1149, pack((2, 1))), (1151, pack((1, 1), (2, 1), (3, 0), (4, 1))), (1151, pack((4, 1))), (1144, b''),
    (1001, pack((1, pack((1, 0), (8, 40), (10, 8))))), (1001, pack((2, pack((1, 4), (8, 100), (10, 7))))), (1002, pack((1, 0), (2, b'1.1.7.0'))),
    (1002, pack((1, 1), (2, b'1.1.7.0'))), (1002, pack((1, 1), (2, b'1.1.9.0'))), (1099, b'ping'), (1099, b'{"webrtc": {"type": "answer"}}'),
    (1100, b''), (1116, update(0)), (4711, b'')]
# What comes after two self-tests were ordered: the first one is done, which starts the second, and that is done too.
CHECKED = ((1129, pack((1, 1))), (1128, pack((1, 0))))
# Wi-Fi comes, the cable goes and comes back, Wi-Fi goes: message, content, whether the cable is there.
NETWORK = ((1138, pack((1, 3), (2, b'192.0.2.9'), (3, b'a-net')), 1), (1109, b'', 0), (1109, b'', 1), (1138, pack((1, 0)), 1))
