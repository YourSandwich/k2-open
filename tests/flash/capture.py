"""Capture a stock flashing tool's or /etc/init.d/mcu_update's surface: each case runs in the flash harness against
silent peers, printing exit code, stdout, stderr, stub calls, termios left, bytes sent per device, version files, log.

usage: capture.py <target> <new_out_dir>, a target being a key of CASES. Wall-clock timestamps and `update cost
time` are masked; mcu_update cases run the stubs in stubs/ as the tools. A device stream over 512 bytes prints as
length, sha256 and first 16 bytes; peer cases flash inputs/img and the synthetic trees, never a stock image.
"""
import concurrent.futures, hashlib, json, os, re, subprocess, sys

FW = '/usr/share/klipper/fw/F008'
IMG = f'{FW}/mcu0_140_G32-mcu0_022_000.bin'
UPD = '/etc/init.d/mcu_update', 'start'


def c(*argv, **env):
    return env, list(argv)


def u(stub, *pre, **env):
    return c(*pre, *UPD, K2_FLASH_STUB=f'stubs/{stub}.tsv', **env)


def p(peer, *args):
    return c('mcu_util', '-i', '/dev/ttyS2', *args, K2_FLASH_SPEC='specs/uart_boot.py', K2_FLASH_PEER=peer,
             K2_FLASH_TMP='inputs/img')


def s(**script):
    return repr({'script': script})


# glibc getopt_long edges, shared by both tools: abbreviation, ambiguity, '--x=y', missing arguments,
# clustering, attached arguments, permutation, '--', and an error before or after -h.
GETOPT_CASES = [['--hand'], ['--h'], ['--foo'], ['--foo=bar'], ['--port'], ['--help=x'], ['--port=/dev/ttyS9'],
                ['-qv', '--verbose'], ['-i/dev/ttyS9'], ['extra', '-i', '/dev/ttyS9'], ['-i', '/dev/ttyS9', '--', '-q'],
                ['-q', '-d'], ['-x', '-h'], ['-h', '-x'], ['-h', '--port']]
BAD_VERSION = '00' * 26
SHORT_VERSION = b'mcu0_140_G32-mcu0_022_000'.hex()
SYN = '/tmp/fw.bin'

# Synthetic firmware trees for mcu_util_485, mounted at /tmp (so -d /tmp/F008 scans /tmp/cfs too): stock
# file names, our own bytes. Each variant adds files to the base tree, or removes them (None).
FW_FILES = ['F008/motor/mot0_021_C30-mot2_002_081.bin', 'F008/motor/mot0_023_C30-mot2_002_081.bin',
            'F008/motor/mot1_023_C30-mot2_002_081.bin', 'F008/motor/mot2_023_C30-mot2_002_081.bin',
            'F008/belt/bet0_023_C03-bet0_000_001.bin', 'F008/rfid/rfd0_010_G21-rfd0_000_010.bin',
            'cfs/cfs0_050_G30-cfs0_000_150.bin', 'cfs/cfs0_050_G32-cfs0_000_153.bin',
            'cfs/cfs6_100_G31-cfs6_222_000.bin']
VERSION_JSON = {'CFSs': [{'boot_ver': 'cfs0_050_G30', 'app_ver': 'cfs0_000_150'},
                         {'boot_ver': 'cfs0_050_G32', 'app_ver': 'cfs0_000_153'},
                         {'boot_ver': 'cfs6_100_G31', 'app_ver': 'cfs6_222_000'}]}


def cfs_update(uniid):
    return json.dumps({'CFSs': [{'uuid': ' '.join(f'{uniid:024x}'[i:i + 2] for i in range(0, 24, 2)),
                                 'fw': '/tmp/cfs/cfs0_050_G30-cfs0_000_150.bin'}]}).encode()


# json-c reads non-standard JSON (comments, trailing commas and data, single quotes); stock's verdicts on these
# are part of its behaviour.
JSON_PROBES = {'standard': b'{"CFSs":[]}', 'trailing': b'{"CFSs":[]} trailing', 'comment': b'{"CFSs":[] /* c */}',
               'comma': b'{"CFSs":[],}', 'quote': b"{'CFSs':[]}", 'array_comma': b'{"CFSs":[1,]}',
               'two': b'{"CFSs":[]}{"x":1}', 'eof_comment': b'{"CFSs":[]} // c'}
TREES = {'base': {}, 'two_images': {'F008/motor/mot0_021_C30-mot2_002_082.bin': b'\x5a' * 300},
         'no_version_json': {'cfs/version.json': None}, 'json_one': {'cfs_update.json': cfs_update(8)},
         'json_none': {'cfs_update.json': cfs_update(99)},
         'vj_lenient': {'cfs/version.json': b'{"CFSs":[{"boot_ver":"cfs0_050_G30","app_ver":"cfs0_000_150",},] /* x */}'},
         'vj_eof_comment': {'cfs/version.json': b'{"CFSs":[{"boot_ver":"cfs0_050_G30","app_ver":"cfs0_000_150"}]} // x'},
         **{f'json_{name}': {'cfs_update.json': text} for name, text in JSON_PROBES.items()},
         'printer': {f'F008/{name}.bin': bytes((j * 7 + i) & 0xff for j in range(700 + 13 * i)) for i, name in
                     enumerate(('mcu0_140_G32-mcu0_022_000', 'noz0_130_G30-noz0_021_000', 'mot0_022_C30-mot2_002_081'))}}


def node(type, n, version, **k):
    return dict(type=type, uniid=f'{n:024x}', version=version, **k)


MOTORS = [node(2, 1, 'mot0_021_C30-mot2_002_081'), node(2, 2, 'mot0_023_C30-mot2_002_081'),
          node(2, 3, 'mot1_023_C30-mot2_002_081'), node(2, 4, 'mot2_023_C30-mot2_002_081')]
BELTS = [node(3, 5, 'bet0_023_C03-bet0_000_001'), node(3, 6, 'bet0_023_C03-bet0_000_001')]
RFID = node(4, 7, 'rfd0_010_G21-rfd0_000_010')
CFS = [node(1, 8 + i, 'cfs0_050_G30-cfs0_000_150') for i in range(4)]
ALL = [*MOTORS, *BELTS, RFID, *CFS]
OLD_MOTOR = {**MOTORS[0], 'version': 'mot0_021_C30-mot2_002_080'}


def e(peer, *pre):
    return c(*pre, *UPD, K2_FLASH_SPEC='specs/printer.py', K2_FLASH_PEER=repr(peer), K2_FLASH_FW='printer',
             K2_FLASH_FWROOT='1')


def stay_in_boot(nodes):
    # the bus model leaves the bootloader on 0B; whether real boards do on mcu_update's 0B 00 was not checked on a printer
    return [{**n, 'script': {**n.get('script', {}), 'loader': [None]}} for n in nodes]


PRINTER = {'mcu0': {'version': 'mcu0_140_G32-mcu0_022_000'}, 'noz0': {'version': 'noz0_130_G30-noz0_021_000'},
           'extruder': {'version': 'mot0_022_C30-mot2_002_081'}, 'bus': {'nodes': stay_in_boot(ALL)}}


def bus(*nodes, **k):
    return repr({'nodes': list(nodes), **k})


def r(peer, *args, fw='base'):
    return c('mcu_util_485', '-i', '/dev/ttyS5', '-d', '/tmp/F008', '-b', '230400', *args,
             K2_FLASH_SPEC='specs/rs485_bus.py', K2_FLASH_PEER=peer, K2_FLASH_FW=fw)


CASES = {
    'mcu_util': [
        c('mcu_util', '-h'), c('mcu_util', '--help'), c('/usr/bin/mcu_util', '-h'), c('mcu_util'),
        c('mcu_util', '-x'), c('mcu_util', '-i'), c('mcu_util', '-c'), c('mcu_util', '-i', '/dev/ttyS9', '-c'),
        c('mcu_util', '-i', '/dev/ttyS2'), c('mcu_util', '-i', '/dev/ttyS2', 'extra'),
        c('mcu_util', '-i', '/dev/ttyS2', '-c'), c('mcu_util', '-i', '/dev/ttyS2', '-g'),
        c('mcu_util', '-i', '/dev/ttyS2', '-t'), c('mcu_util', '-i', '/dev/ttyS2', '-e'),
        c('mcu_util', '-i', '/dev/ttyS2', '-s'), c('mcu_util', '-i', '/dev/ttyS2', '-u'),
        c('mcu_util', '-i', '/dev/ttyS2', '-u', '-f', '/nonexistent.bin'),
        c('mcu_util', '-i', '/dev/ttyS2', '-u', '-f', IMG), c('mcu_util', '-i', '/dev/ttyS2', '-u', '-f', IMG, '-n'),
        c('mcu_util', '-i', '/dev/ttyS2', '-f', IMG), c('mcu_util', '-i', '/dev/ttyS2', '-n'),
        c('mcu_util', '-i', '/dev/ttyS2', '-c', '-g'), c('mcu_util', '-i', '/dev/ttyS2', '-g', '-c'),
        c('mcu_util', '-i', '/dev/ttyS2', '-q', '-c'), c('mcu_util', '-i', '/dev/ttyS2', '-v', '-c'),
        c('mcu_util', '-i', '/dev/ttyS2', '-d', '100', '-c'), c('mcu_util', '-i', '/dev/ttyS2', '-d', 'abc', '-c'),
        c('mcu_util', '-i', '/dev/ttyS2', '-H', '-c'), c('mcu_util', '-i', '/dev/ttyS2', '-F', '-c'),
        c('mcu_util', '-i', '/dev/ttyS2', '--ignore-hw-ver', '-c'),
        c('mcu_util', '-i', '/dev/ttyS2', '--ignore-fw-ver', '-c'),
        *(c('mcu_util', *a) for a in GETOPT_CASES),
    ],
    'mcu_util_485': [
        c('mcu_util_485', '-h'), c('/usr/bin/mcu_util_485', '-h'), c('mcu_util_485'), c('mcu_util_485', '-x'),
        c('mcu_util_485', '-i'), c('mcu_util_485', '-i', '/dev/ttyS9'), c('mcu_util_485', '-i', '/dev/ttyS5'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-c'), c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-c'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '460800'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '115200'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', 'abc'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '9600'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '1000000'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', '/nonexistent', '-b', '230400'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-f'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-j', '/tmp/cfs_update.json'),
        *(c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-j', '/tmp/cfs_update.json',
            K2_FLASH_TMP=f'inputs/{name}') for name in ('cfs_garbage', 'cfs_nokey', 'cfs_empty')),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-q'),
        c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-v'),
        *(c('mcu_util_485', *a) for a in GETOPT_CASES),
        *(c('mcu_util_485', '-i', '/dev/ttyS5', '-d', FW, '-b', '230400', '-c', '-j', '/tmp/cfs_update.json',
            K2_FLASH_FW=f'json_{name}') for name in JSON_PROBES),
    ],
    'mcu_util_peer': [
        p('', '-c'), p('', '-g'), p('', '-t'), p('', '-e'), p('', '-s'),
        p('', '-u', '-f', SYN), p('', '-u', '-f', SYN, '-n'),
        p('', '-v', '-c'), p('', '-v', '-g'), p('', '-v', '-t'), p('', '-v', '-e'), p('', '-v', '-s'),
        p('', '-v', '-u', '-f', SYN), p('', '-d', '100', '-g'),
        p("{'version': 'mcu0_140_G32-mcu0_022_00!'}", '-g'), p("{'version': 'abc'}", '-g'),
        *(p(f"{{'sector': {n}}}", '-u', '-f', SYN) for n in (1, 0x80, 0, 17, 18)),
        p("{'sector': 0xff}", '-u', '-f', '/tmp/small.bin'),
        p("{'last': 0x75}", '-u', '-f', SYN),
        p(s(handshake=['00']), '-c'), p(s(handshake=['758a']), '-c'),
        p(s(version=[BAD_VERSION]), '-g'), p(s(version=[BAD_VERSION] * 3), '-g'),
        p(s(version=[None]), '-g'), p(s(version=[None] * 3), '-g'),
        p(s(sector=['02ff']), '-u', '-f', SYN), p(s(sector=['02ff'] * 3), '-u', '-f', SYN),
        p(s(request=['7500']), '-u', '-f', SYN), p(s(request=[None]), '-u', '-f', SYN),
        p(s(len=['7500']), '-u', '-f', SYN), p(s(len=['7500'] * 3), '-u', '-f', SYN),
        p(s(data=['1fe0']), '-u', '-f', SYN), p(s(data=['normal'] * 2 + ['1fe0']), '-u', '-f', SYN),
        p(s(data=['1fe0', 'normal', '1fe0', 'normal', 'normal', '1fe0']), '-u', '-f', SYN),
        p(s(data=['2000']), '-u', '-f', SYN), p(s(data=['21de']), '-u', '-f', SYN),
        p(s(data=[None]), '-u', '-f', SYN),
        p(s(start=['7500']), '-s'), p(s(start=['7500'] * 3), '-s'), p(s(start=[None]), '-s'),
        p(s(start=['7500']), '-u', '-f', SYN),
        p(s(enter=['0000']), '-t'), p(s(enter=['0000'] * 3), '-t'), p(s(enter=[None]), '-t'),
        p(s(exit=['0000']), '-e'), p(s(exit=[None]), '-e'),
        # a reply one byte short, then silence; a burst after a split version reply; a full sector-17 block;
        # a directory as the image; -c with -u, which leaves the image unopened
        p(s(data=['1f']), '-u', '-f', SYN), p(s(sector=['02']), '-u', '-f', SYN),
        p(s(request=['75']), '-u', '-f', SYN), p(s(version=[SHORT_VERSION]), '-g'),
        p(s(version=[SHORT_VERSION, 'aa' * 1024]), '-g'),
        p("{'sector': 17}", '-u', '-f', '/tmp/big.bin'), p('', '-u', '-f', '/tmp'), p('', '-c', '-u', '-f', SYN),
    ],
    'mcu_util_485_peer': [
        r(bus(*ALL)), r(bus(*ALL), '-v'), r(bus(*ALL), '-f'), r(bus(*[{**n, 'mode': 2} for n in ALL])),
        r(bus(*ALL), '-c'),
        r(bus(OLD_MOTOR, *MOTORS[1:], {**BELTS[0], 'version': 'bet0_023_C03-bet0_000_000'}, BELTS[1],
              {**RFID, 'version': 'rfd0_010_G21-rfd0_000_009'}, {**CFS[0], 'version': 'cfs0_050_G30-cfs0_000_148'},
              *CFS[1:])),
        r(bus({**MOTORS[0], 'addr': 0x81}, *MOTORS[1:], *BELTS, RFID, *CFS)),
        r(bus(*MOTORS[:2], CFS[0])),
        r(bus({**MOTORS[0], 'version': 'mot0x021_C30-mot2_002_081'})),
        r(bus({**MOTORS[0], 'version': 'mot9_021_C30-mot2_002_081'})),
        r(bus(OLD_MOTOR), fw='two_images'),
        *(r(bus({**CFS[0], 'version': v})) for v in ('cfs0_050_G30-', 'cfs0_050_G30-cfs0_000_000',
                                                       'cfs0_050_G30-cfs0_000_152', 'cfs0_050_G32-cfs0_000_150')),
        *(r(bus({**CFS[0], 'version': 'cfs0_050_G30-cfs0_000_148'}), fw=t)
          for t in ('no_version_json', 'vj_lenient', 'vj_eof_comment')),
        r(bus(*CFS[:2]), '-j', '/tmp/cfs_update.json', fw='json_one'),
        r(bus(*CFS[:2]), '-j', '/tmp/cfs_update.json', fw='json_none'),
        *(r(bus({**OLD_MOTOR, 'sector': n})) for n in (0xc1, 0xc0, 0x02, 0)),
        r(bus({**OLD_MOTOR, 'last': 0x75})),
        r(bus({**OLD_MOTOR, 'script': {'request': ['1f']}})),
        r(bus({**OLD_MOTOR, 'script': {'len': [None]}})),
        r(bus({**OLD_MOTOR, 'script': {'data': [None] * 3}})),
        r(bus({**OLD_MOTOR, 'script': {'data': ['21']}})),
        r(bus({**OLD_MOTOR, 'script': {'start': [None] * 3}})),
        r(bus({**MOTORS[0], 'script': {'version': [None] * 3}})),
        r(bus({**MOTORS[0], 'script': {'version': ['!' + MOTORS[0]['version'].encode().hex()]}})),
        *(r(bus({**MOTORS[0], 'split': {'version': n}})) for n in (3, 4)),
        r(bus({**CFS[0], 'script': {'addr': [None]}}, CFS[1])),
        r(bus({**CFS[0], 'script': {'addr': [None] * 2}}, CFS[1])),
        r(bus({**MOTORS[0], 'script': {'addr': [None]}})),
    ],
    'mcu_update_peer': [
        e(PRINTER),
        e({**PRINTER, 'bus': {'nodes': ALL}}),
        e({'mcu0': {'version': 'mcu0_140_G32-mcu0_021_000'}, 'noz0': {'version': 'noz0_130_G30-noz0_020_000'},
           'extruder': {'version': 'mot0_022_C30-mot2_002_080'},
           'bus': {'nodes': stay_in_boot([OLD_MOTOR, *MOTORS[1:], *BELTS, RFID, *CFS])}}),
        e({**PRINTER, 'noz0': None}),
        e({**PRINTER, 'mcu0': {'version': 'mcu0_140_G32-mcu0_022_000', 'script': {'version': [None] * 3}}}),
        e(PRINTER, 'FORCE=mcu0'),
        e({**PRINTER, 'noz0': {'version': 'noz0_130_G30-noz0_021_000', 'script': {'exit': ['0000']}}}),
    ],
    'mcu_update': [
        u('current'), u('outdated'), u('update_fail'), u('noz0_down'), u('transparent_fail'),
        u('version_fail'), u('invalid_version'), u('mcu0_130'), u('nomatch'),
        u('current', 'FORCE=mcu0'), u('current', 'FORCE=noz0'), u('current', 'FORCE=extruder'),
        u('current', 'FORCE=bed0'), u('current', 'CFS=1'), u('current', K2_STRUCT_VER='1'),
        u('current', K2_MODEL='GS-03'), u('current', K2_MODEL='F012'), u('current', K2_MODEL='CR-K1'),
        u('current', K2_MODEL='X'), u('current', K2_BOARD='CR0CN240319C13'), u('current', K2_BOARD='X'),
    ],
}
TIME = re.compile(rb'\[\d{4}-\d\d-\d\d \d\d:\d\d:\d\d(\.\d{6})?\]')
COST = re.compile(rb'update cost time: \d+ ms')
here = os.path.dirname(os.path.realpath(__file__))
target, base = sys.argv[1:]
os.mkdir(base)
for name, change in TREES.items() if any('K2_FLASH_FW' in env for env, _ in CASES[target]) else ():
    files = {f: bytes((j * 13 + i) & 0xff for j in range(600 + 37 * i)) for i, f in enumerate(FW_FILES)}
    files['cfs/version.json'] = json.dumps(VERSION_JSON, indent=2).encode()
    for f, data in {**files, **change}.items():
        if data is not None:
            os.makedirs(os.path.dirname(f'{base}/fw/{name}/{f}'), exist_ok=True)
            with open(f'{base}/fw/{name}/{f}', 'wb') as dst:
                dst.write(data)


def run(n, case):
    env, argv = case
    out = f'{base}/{n:02d}'
    full = {k: os.path.join(here, v) if k in ('K2_FLASH_STUB', 'K2_FLASH_TMP') else v for k, v in env.items()}
    if 'K2_FLASH_FW' in env:
        full['K2_FLASH_TMP'] = f'{base}/fw/{env["K2_FLASH_FW"]}'
    spec = os.path.join(here, env.get('K2_FLASH_SPEC', 'specs/silent.py'))
    subprocess.run([f'{here}/run.sh', out, spec, *argv], env={**os.environ, **full}, check=True)
    return out


def text(path):
    with open(path, 'rb') as f:
        return COST.sub(b'update cost time: <ms> ms', TIME.sub(b'[<time>]', f.read())).decode()


def termios_exit(out, tty):
    return text(f'{out}/peer/{tty}.log').splitlines()[-1]


with concurrent.futures.ThreadPoolExecutor(8) as pool:
    outs = list(pool.map(run, range(len(CASES[target])), CASES[target]))
default = termios_exit(outs[0], 'ttyS4')
for (env, argv), out in zip(CASES[target], outs):
    print(f'=== {" ".join([*(f"{k}={v}" for k, v in env.items()), *argv])}')
    print(f'exit {text(f"{out}/exit_code").strip()}')
    print(f'--- stdout\n{text(f"{out}/stdout")}--- stderr\n{text(f"{out}/stderr")}', end='')
    for name in ('calls', 'tmp/mcu_update.log', 'tmp/.mcu_version', 'tmp/.485_mcu_version'):
        if os.path.exists(f'{out}/{name}'):
            body = text(f'{out}/{name}')
            print(f'--- {name}\n{body}', end='' if body.endswith('\n') else '\n\\ No newline at end of file\n')
    for tty in ('ttyS2', 'ttyS3', 'ttyS4', 'ttyS5'):
        with open(f'{out}/peer/{tty}.rx', 'rb') as f:
            data = f.read()
        rx = data.hex() if len(data) <= 512 else \
            f'{len(data)} bytes sha256 {hashlib.sha256(data).hexdigest()} head {data[:16].hex()}'
        if rx or termios_exit(out, tty) != default:
            print(f'--- {tty} {termios_exit(out, tty)}\n--- {tty} rx {rx}')
    print()
