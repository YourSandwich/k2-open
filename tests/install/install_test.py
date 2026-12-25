#!/usr/bin/python3 -I
"""install/install.sh against a stand-in of the printer (printer.sh): each step, each reason to stop, a cut after each write, the USB stick.
usage: install_test.py WORK [CASE...]    exit 1 when a line says FAIL. The files put in are Creality's with one byte more; each case has
a printer of its own under WORK. BUILD=DIR in the environment: the case `whole` puts that build instead."""
import concurrent.futures as futures
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
INSTALL = HERE.parents[1] / 'install'
WORK = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else sys.exit(__doc__)
ROOT = Path(os.environ.get('K2_ROOTFS', Path.home() / 'k2-firmware/1.1.8.0/rootfs'))
OFFERED = [line.split('\t') for line in (INSTALL / 'files.tsv').read_text().splitlines()]
STOCK = {path: stock for _, path, stock in OFFERED}
USUAL = [path for group, path, _ in OFFERED if group != 'untried'] # what goes in without a name
NONE_OF_OURS = f"in place: 0 of {len(STOCK)}, Creality's: {len(STOCK)}, unknown: 0"
EXTRAS = '/usr/share/klipper/klippy/extras/'
BOX, MDNS, CRLOG = EXTRAS + 'box_wrapper.cpython-39.so', '/usr/bin/mdns', '/usr/lib/libCrLog.so'
BACK = {'/usr/bin/k2-own', '/etc/hotplug.d/block/90-k2-own'}
PLACE = '/mnt/UDISK/k2-own.new'
RUNNING = ('device_manager webrtc_local cam_app master-server audio-server wifi-server app-server display-server upgrade-server web-server '
           'Monitor webrtc mdns wipe_data').split()
LOG = 'printer_data/logs/klippy.log'


def make_build(folder, paths, change=lambda path, data: data + b'x', use='install', changed=()):
    """A folder as ./build.sh --all leaves it, of changed copies of Creality's files."""
    shutil.rmtree(folder, ignore_errors=True)
    rows = []
    for path in paths:
        file = folder / path[1:]
        file.parent.mkdir(parents=True, exist_ok=True)
        data = change(path, (ROOT / path[1:]).read_bytes())
        file.write_bytes(data)
        rows.append('\t'.join((path, STOCK[path], hashlib.sha256(data).hexdigest(), str(len(data)), 'changed' if path in changed else 'same', use)))
    (folder / 'list.tsv').write_text('\n'.join(rows) + '\n')
    return folder


class Printer:
    def __init__(self, name, build, root=ROOT):
        self.place, self.build, self.env = WORK / name, build, dict(os.environ, K2_ROOTFS=str(root))
        subprocess.run(['chmod', '-R', 'u+rwx', self.place], capture_output=True)
        shutil.rmtree(self.place, ignore_errors=True)
        self.sh('mkdir -p /etc/wifi && echo net > /etc/wifi/own')
        (self.place / 'tmp/ps').write_text('\n'.join(f' {n} root 1000 S /usr/bin/{name}' for n, name in enumerate(RUNNING)) + '\n')
        (self.place / 'tmp/mcu_update.log').write_text('[1.0] 10:00:00 boards are fine\n')
        (self.place / 'udisk/printer_data/logs').mkdir(parents=True)
        self.log = self.place / 'udisk' / LOG
        self.log.write_text('Traceback of an old start\nINFO: Start printer at x\n')
        self.first = self.upper()

    def sh(self, command, given=None):
        done = subprocess.run([HERE / 'printer.sh', self.place, command], capture_output=True, text=True, input=given,
                              env=self.env, timeout=300)
        return done.returncode, done.stdout + done.stderr

    def install(self, *words):
        env = dict(self.env, PATH=f'{HERE}:{os.environ["PATH"]}', K2_PRINTER=str(self.place), K2_BUILD=str(self.build), TRIES='2', PAUSE='0',
                   XDG_STATE_HOME=str(self.place / 'state'), TMPDIR=str(self.place / 'tmp'))
        done = subprocess.run([INSTALL / 'install.sh', '192.0.2.1', *words], capture_output=True, text=True, env=env, timeout=600)
        return done.returncode, done.stdout + done.stderr

    def world(self, **how):
        (self.place / 'world.json').write_text(json.dumps(how))

    def restart(self):
        (self.place / 'boot_id').write_text('another\n')

    def upper(self):
        """The writable layer: path -> sum; '-' for what hides a file below."""
        top = self.place / 'over/upper'
        return {'/' + str(p.relative_to(top)): hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else '-'
                for p in top.rglob('*') if not p.is_dir()}

    def ours(self):
        return {path: own for path, _, own, *_ in (line.split('\t') for line in (self.build / 'list.tsv').read_text().splitlines())}

    def seen(self, paths):
        """path -> sum, as the next start sees it: the layers newly mounted; and all of them 755 and root's."""
        text = self.sh('for f in ' + ' '.join(paths) + '; do echo "$f $(sha256sum < $f) $(stat -c %a%u%g $f)"; done')[1]
        rows = [line.split() for line in text.splitlines()]
        return {row[0]: row[1] if row[-1] == '75500' else 'rights' for row in rows if len(row) == 4}

    def is_ours(self, paths=None):
        want = {p: s for p, s in self.ours().items() if paths is None or p in paths}
        return self.seen(want) == want

    def is_stock(self, paths):
        return self.seen(paths) == {p: STOCK[p] for p in paths}


def told(result, code, *words):
    return result[0] == code and all(word in result[1] for word in words)


def show(result):
    return '' if not result[1] else '\n     ' + '\n     '.join(result[1].splitlines()[-6:])


def whole():
    """All files: look, put, check, back, check."""
    build = Path(os.environ['BUILD']).resolve() if os.environ.get('BUILD') else make_build(WORK / 'build_whole', STOCK)
    p = Printer('whole', build)
    left_out = ['left out, because they never ran'] if (set(STOCK) - set(USUAL)) & set(p.ours()) else []
    usual = [path for path in USUAL if path in p.ours()] # a build of the Klipper part alone has fewer
    all_in = f"in place: {len(usual)} of {len(usual)}, Creality's: 0, unknown: 0"
    r = p.install('look')
    yield 'look: yes, all files go in, put is next, and it changes nothing', told(r, 0, 'look: yes.', f'{len(usual)} of {len(usual)} files go in', *left_out) and \
        r[1].endswith('install.sh root@192.0.2.1 put\n') and p.upper() == p.first, r
    r = p.install('put')
    steps = [r[1].find(word) for word in ('leave the printer on\n', 'step 1 of 3', 'step 2 of 3', 'step 3 of 3', all_in, 'put: done')]
    yield 'put says that it takes time, then each step, and goes through', told(r, 0, 'put: done') and -1 < min(steps) and steps == sorted(steps), r
    yield 'after a restart all are ours, 755 and root\'s', p.is_ours(usual), r
    now = p.upper()
    yield 'nothing else in the writable layer but the two ways back', set(now) - set(p.first) == set(usual) | BACK, r
    yield 'nothing left on the data partition', not (p.place / 'udisk/k2-own.new').exists(), r
    yield 'the stand-in for sync was used', (p.place / 'tmp/synced').exists(), r
    r = p.install('put')
    yield 'a second put does nothing', told(r, 0, 'nothing to do') and p.upper() == now, r
    r = p.install('check')
    yield 'check before switching off: says so', told(r, 1, 'not switched off'), r
    p.restart()
    r = p.install('check')
    yield 'check after the start', told(r, 0, all_in, 'check: Klipper is ready') and 'LOOK' not in r[1], r
    r = p.install('back')
    yield 'back goes through', told(r, 0, 'back: done'), r
    yield 'all are Creality\'s, the writable layer is as before the put', p.is_stock(STOCK) and p.upper() == p.first, r
    r = p.install('back')
    yield 'a second back does nothing', told(r, 0, NONE_OF_OURS, "back: nothing to do, Creality's files are in place") and p.upper() == p.first, r
    (p.place / 'boot_id').write_text('third\n')
    r = p.install('check')
    yield 'check after the way back', told(r, 0, NONE_OF_OURS, 'check: '), r
    calls = (p.place / 'calls').read_text().splitlines()
    yield 'ssh as root, one connection for each run', set(c.split()[0] for c in calls) == {'root@192.0.2.1'} and \
        sum(c.endswith(' open') for c in calls) == 8, (0, '\n'.join(sorted(set(calls))))


def checks():
    """What check has to notice."""
    p = Printer('checks', make_build(WORK / 'build_checks', [MDNS]))
    settings = p.place / 'udisk/creality/userdata/config/system_config.json'
    settings.parent.mkdir(parents=True)
    settings.write_text('{"user_info": {"dark_upgrade_sw": 0}}')
    r = p.install('look')
    yield 'the update at night is off: not a word', told(r, 0) and 'NOTE' not in r[1], r
    settings.write_text('{"user_info": {"dark_upgrade_sw": 1}}')
    r = p.install('put')
    yield 'the update at night is on: said, and put goes on', told(r, 0, 'NOTE: "Nighttime automatic upgrade" is on', 'put: done'), r
    p.restart()
    ps = (p.place / 'tmp/ps').read_text()
    (p.place / 'tmp/ps').write_text(ps.replace('/usr/bin/display-server', '/usr/bin/other'))
    r = p.install('check')
    yield 'a program that does not run: stop', told(r, 1, 'NOT RUNNING: display-server'), r
    (p.place / 'tmp/ps').write_text(ps)
    p.world(closed=[9999])
    r = p.install('check')
    yield 'a closed port: stop', told(r, 1, 'CLOSED', 'does not answer'), r
    p.world(klipper='shutdown')
    r = p.install('check')
    yield 'Klipper not ready: stop', told(r, 1, 'Klipper: shutdown'), r
    p.world()
    (p.place / 'tmp/mcu_update.log').write_text('[2.0] 11:00:00 board 3 written again\n')
    p.log.write_text('INFO: Start printer at x\nMCU nozzle_mcu shutdown: x\n')
    r = p.install('check')
    yield 'another log of the boards and an error in Klipper\'s: named', told(r, 0, 'board 3 written again', 'the boards\' log differs', 'MCU nozzle_mcu'), r
    p.sh(f'echo x >> {MDNS}')
    r = p.install('check')
    yield 'a file changed behind our back: stop', told(r, 1, "unknown, not Creality's: " + MDNS, 'mixed'), r
    (p.place / 'no_line').touch()
    r = p.install('check')
    yield 'a printer that does not answer: stop', told(r, 1, 'cannot be reached'), r


def parts():
    """Two puts add up; a newer build; a file changed since; names."""
    build = make_build(WORK / 'build_parts', [BOX, MDNS, CRLOG])
    p = Printer('parts', build)
    r = p.install('look', 'klipper')
    yield 'look klipper: the next command has the name too', told(r, 0, '1 of 1 files go in') and r[1].endswith(' put klipper\n'), r
    r = p.install('put', 'klipper')
    yield 'put klipper: the module alone', told(r, 0, 'in place: 1 of 1, ') and p.is_ours([BOX]) and p.is_stock([MDNS, CRLOG]), r
    r = p.install('put', 'mdns')
    yield 'put mdns: k2-own knows both', told(r, 0, 'in place: 2 of 2, ') and p.is_ours([BOX, MDNS]) and p.is_stock([CRLOG]), r
    make_build(build, [BOX, MDNS, CRLOG], lambda path, data: data + b'yy')
    r = p.install('put', 'mdns')
    yield 'a newer build goes over the earlier one', told(r, 0, 'mdns: an earlier build of ours') and p.is_ours([MDNS]), r
    p.sh(f'echo mine >> {BOX}')
    mine = p.seen([BOX])
    r = p.install('put', 'programs')
    yield 'a file changed since is named and left alone', told(r, 0, 'box_wrapper was changed since', 'in place: 2 of 2, ') and p.seen([BOX]) == mine, r
    p.world(print='paused')
    r = p.install('back')
    yield 'no way back while a print waits', told(r, 1, 'a print is on; nothing was done') and p.is_ours([MDNS]), r
    p.world()
    r = p.install('back')
    yield 'and the way back leaves it too', told(r, 0) and p.seen([BOX]) == mine and p.is_stock([MDNS, CRLOG]), r
    r = p.install('look', 'nonsense')
    yield 'a name that is not there: stop, and the names there are', told(r, 1, 'nothing named nonsense', 'There is: klipper programs box_wrapper mdns libCrLog\n'), r
    make_build(WORK / 'build_klipper', [BOX])
    p.build = WORK / 'build_klipper'
    r = p.install('look', 'programs')
    yield 'a build of the Klipper part alone has no programs', told(r, 1, 'nothing named programs', 'There is: klipper box_wrapper\n'), r
    p.build = build
    r = p.install('look', 'programs', '--replace', 'box_wrapper')
    yield '--replace of a file that does not go in: stop', told(r, 1, 'not among what goes in'), r
    for words in ((), ('put', '-x'), ('look', '--replace'), ('check', 'mdns'), ('stock',)):
        r = p.install(*words)
        yield f'wrong words {words}: usage, exit 2', told(r, 2, 'install.sh ADDRESS'), r


def untried():
    """A program that never ran on a printer from this source goes in by its name alone, with a word in front."""
    engine = '/usr/bin/ai_engine'
    p = Printer('untried', make_build(WORK / 'build_untried', [MDNS, engine]))
    word = 'left out, because they never ran on a printer from this source: ai_engine.'
    r = p.install('put')
    yield 'put without a name leaves it out and says so', told(r, 0, word, 'in place: 1 of 1, ') and p.is_ours([MDNS]) and p.is_stock([engine]), r
    r = p.install('look', 'programs')
    yield 'and with `programs`', told(r, 0, word, 'look: nothing to do, 1 of 1 files are in place'), r
    r = p.install('look', 'mdns')
    yield 'a single other name: not a word', told(r, 0) and 'never ran' not in r[1], r
    r = p.install('look', 'untried')
    yield 'the group has no name of its own', told(r, 1, 'nothing named untried'), r
    r = p.install('put', 'mdns', 'ai_engine')
    yield 'put ai_engine puts it in, the word in front', told(r, 0, 'ai_engine: never ran on a printer from this source', 'in place: 2 of 2, ') and p.is_ours(), r


def other_order(path, data):
    """The program with its first two libraries in the other order: a file that loads, but not like Creality's."""
    if path != MDNS:
        return data + b'x'
    data = bytearray(data)
    first, size, count = struct.unpack_from('<I', data, 28)[0], *struct.unpack_from('<HH', data, 42)
    segment = next(s for s in (struct.unpack_from('<8I', data, first + size * i) for i in range(count)) if s[0] == 2)
    needed = [at for at in range(segment[1], segment[1] + segment[4], 8) if struct.unpack_from('<I', data, at)[0] == 1][:2]
    one, two = (struct.unpack_from('<I', data, at + 4)[0] for at in needed)
    struct.pack_into('<I', data, needed[0] + 4, two)
    struct.pack_into('<I', data, needed[1] + 4, one)
    return bytes(data)


def changed():
    """A program that the user changed: said at every step, and it need not load the same libraries in the same order."""
    p = Printer('changed', make_build(WORK / 'build_changed', [MDNS, CRLOG], other_order, changed=[MDNS]))
    words = "mdns: your own version, not compared with Creality's"
    r = p.install('look')
    yield 'look names it, and only it', told(r, 0, words) and r[1].count('your own version') == 1, r
    r = p.install('put')
    yield 'put names it and goes through', told(r, 0, words, "your own version, not compared with Creality's: " + MDNS, 'in place: 2 of 2, ') and p.is_ours(), r
    p.restart()
    r = p.install('check')
    yield 'check names it', told(r, 0, "your own version, not compared with Creality's: " + MDNS) and CRLOG not in r[1], r
    make_build(p.build, [MDNS, CRLOG], lambda path, data: data + b'yy')
    r = p.install('put', 'libCrLog')
    yield 'a later put of another file still knows it', told(r, 0, "Creality's: " + MDNS, 'in place: 2 of 2, '), r
    r = p.install('put')
    yield 'a build without the change takes the word away', told(r, 0, 'mdns: an earlier build of ours', 'in place: 2 of 2, ') and 'your own' not in r[1], r
    r = p.install('back')
    yield 'and the way back', told(r, 0) and p.upper() == p.first, r


def foreign():
    """A module of somebody else: named, never gone over without a word, saved before it is."""
    p = Printer('foreign', make_build(WORK / 'build_foreign', [BOX, MDNS]))
    p.sh(f'echo hotfix >> {BOX}')
    before, theirs = p.upper(), p.seen([BOX])[BOX]
    r = p.install('back')
    yield 'a way back without a put: names it, does nothing', told(r, 1, "unknown, not Creality's: " + BOX, 'Nothing was done') and p.upper() == before, r
    r = p.install('put')
    yield 'it is named and nothing is done', told(r, 1, 'box_wrapper: neither Creality\'s nor from this build', '--replace NAME') and p.upper() == before, r
    r = p.install('put', 'programs')
    yield 'the programs go in beside it', told(r, 0, 'in place: 1 of 1, ') and p.seen([BOX])[BOX] == theirs and p.is_ours([MDNS]), r
    r = p.install('put', '--replace', 'box_wrapper')
    kept = p.place / f'state/k2-open/root@192.0.2.1/replaced/box_wrapper.{theirs[:12]}'
    yield '--replace box_wrapper: saved on the PC and replaced', told(r, 0, 'in place: 2 of 2, ', 'saved: ') and p.is_ours() and \
        hashlib.sha256(kept.read_bytes()).hexdigest() == theirs, r
    r = p.install('back')
    yield 'the way back brings Creality\'s and says where the saved file is', told(r, 0, str(kept.parent)) and p.is_stock([BOX, MDNS]), r
    p.sh(f'cp {MDNS} /tmp/m && mv /tmp/m {MDNS}')
    r = p.install('look')
    yield 'a copy of Creality\'s in the writable layer is somebody\'s too', told(r, 1, 'mdns: a copy of Creality\'s own'), r


def boards():
    """Firmware for the boards that is not Creality's: named by look, and no reason to stop."""
    p = Printer('boards', make_build(WORK / 'build_boards', [MDNS]))
    firmware = '/usr/share/klipper/fw/'
    names = [str(f.relative_to(ROOT)) for f in sorted((ROOT / firmware[1:]).rglob('*.bin'))]
    cfs = '/' + next(name for name in names if '/fw/cfs/' in name)
    main = '/' + next(name for name in names if '/fw/F008/mcu0' in name)
    r = p.install('look')
    yield 'all are Creality\'s: not a word', told(r, 0) and 'NOTE' not in r[1], r
    p.sh(f'cp {main} /tmp/m && mv /tmp/m {main}')
    r = p.install('look')
    yield 'a copy of the same bytes: not a word', told(r, 0) and 'NOTE' not in r[1], r
    p.sh(f'echo x >> {cfs}; rm {main}; echo new > {firmware}F008/other.bin')
    r = p.install('put')
    yield 'a changed, a missing and an added file: each is named, and put goes on', \
        told(r, 0, 'put: done', *(f"not Creality's: {f}." for f in (cfs, main, firmware + 'F008/other.bin'))) and r[1].count('NOTE') == 6, r


def refusals():
    """Each reason to stop, with nothing changed."""
    build = make_build(WORK / 'build_refusals', [BOX, MDNS])

    def one(name, word, build=build, verb='put', before=lambda p: None, **world):
        p = Printer('r_' + re.sub(r'\W', '_', name), build)
        p.world(**world)
        before(p)
        first = p.upper()
        r = p.install(verb)
        return name + ': stop, no file changed', told(r, 1, word) and p.upper() == first and not (p.place / 'udisk/k2-own.new').exists(), r

    pool = futures.ThreadPoolExecutor(5)
    ends = []

    def case(*words, **how):
        ends.append(pool.submit(one, *words, **how))

    def full(p):
        (p.place / 'tmp/full').touch()

    def no_line(p):
        (p.place / 'no_line').touch()

    def few(p):
        (p.place / 'tmp/ps').write_text(' 1 root 1000 S /usr/bin/mdns\n')

    def no_log(p):
        (p.place / 'tmp/mcu_update.log').unlink()

    def swap(old, new):
        def change(path, data):
            assert path != BOX or old in data
            return data.replace(old, new) + b'x'
        return change
    case('a print is on', 'printing', print='printing', targets=[220, 60])
    case('a paused print', 'paused', print='paused')
    case('a hot nozzle', 'not idle', targets=[140, 0])
    case('a calibration', 'not idle', busy='Printing')
    case('Klipper does not answer', 'does not answer', closed=[7125])
    case('no connection', 'no connection', before=no_line)
    case('no room', 'KB free for the files', before=full)
    case('hardly a program runs', 'only 1 of', before=few)
    case('no log of the boards', 'no log of the boards', before=no_log)
    case('a module that Python does not take', 'does not take', make_build(WORK / 'build_r1', [BOX], swap(b'PyInit_box_wrapper', b'PyInit_box_wrappeX')))
    case('a module that does not load', 'does not load here', make_build(WORK / 'build_r2', [BOX], swap(b'libc.so.6', b'libX.so.6')))
    wrong = make_build(WORK / 'build_r3', [MDNS])
    (wrong / MDNS[1:]).write_bytes(b'another')
    case('a file that is not the one in the list', 'build it again', wrong)
    wrong = make_build(WORK / 'build_r4', [MDNS])
    (wrong / 'list.tsv').write_text((wrong / 'list.tsv').read_text().replace(STOCK[MDNS], '0' * 64))
    case('a list from another version', "not made from Creality's 1.1.8.0", wrong)
    wrong = make_build(WORK / 'build_r6', [MDNS])
    (wrong / 'list.tsv').unlink()
    case('no list', 'run ./build.sh first', wrong)
    case('a list that offers nothing', 'nothing to install', make_build(WORK / 'build_r5', [MDNS], use='keep'))
    for end in ends:
        yield end.result()


def on_the_printer():
    """k2-own alone, as put left it: another system below, a package damaged on the way."""
    p = Printer('alone', make_build(WORK / 'build_alone', [MDNS, CRLOG]))
    p.install('put')
    text = (p.place / 'over/upper/usr/bin/k2-own').read_text()
    now = p.upper()
    r = p.sh('sh -s look', text.replace(STOCK[MDNS], '0' * 64))
    yield 'another version below /rom: stop', told(r, 1, 'another version than that of 1.1.8.0: /rom' + MDNS), r
    p.sh('sh -s stock', text)
    p.sh(f'mkdir -p {PLACE}/files/usr/bin {PLACE}/files/usr/lib && cp {MDNS} {PLACE}/files/usr/bin && cp {CRLOG} {PLACE}/files/usr/lib')
    r = p.sh(f'sh -s put {PLACE}', text)
    yield 'a package damaged on the way: stop', told(r, 1, 'damaged on the way') and p.upper() == p.first, r
    r = p.sh('sh -s wrong', text)
    yield 'a wrong word: exit 2', r[0] == 2, r
    yield 'and before that all was in place', BACK < set(now), r


def newer():
    """A printer with 1.1.8.2, when that image is here too: its Klipper files are those of 1.1.8.0, half of the programs are not."""
    root = ROOT.parents[1] / '1.1.8.2/rootfs'
    if not root.is_dir():
        yield f"needs Creality's 1.1.8.2 image too, in {root}", None, (0, '')
        return
    klipper = [path for group, path, _ in OFFERED if group == 'klipper']
    p = Printer('newer', make_build(WORK / 'build_newer', [*klipper, '/usr/bin/web-server', MDNS]), root)
    r = p.install('put')
    yield 'put alone: stop, every file that does not fit is named', told(r, 1, '1.1.8.0: /rom/usr/bin/web-server', 'put klipper') and p.upper() == p.first, r
    r = p.install('check')
    yield 'check without this build: all are Creality\'s', told(r, 0, NONE_OF_OURS), r
    r = p.install('put', 'klipper')
    yield 'put klipper goes through, all seven files', told(r, 0, 'in place: 7 of 7, ') and len(klipper) == 7 and p.is_ours(klipper), r


def cuts():
    """The power goes after each command that writes: a cp, chmod, mv, rm or sync that never returns."""
    paths = [EXTRAS.replace('extras/', 'chelper/c_helper.so'), MDNS, CRLOG]
    build = make_build(WORK / 'build_cuts', paths)
    model = Printer('cut_model', build)
    model.install('put')
    text = (model.place / 'over/upper/usr/bin/k2-own').read_text()
    ways = {path: model.upper()[path] for path in BACK}

    def one(verb, number):
        p = Printer(f'cut_{verb}_{number}', build)

        def cut():
            folder = p.place / 'udisk/k2-own.new'
            for path in paths:
                (folder / 'files' / path[1:]).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(build / path[1:], folder / 'files' / path[1:])
            (folder / 'k2-own').write_text(text)
            shutil.copy(INSTALL / 'k2-stock', folder)
            if verb == 'stock':
                p.sh(f'sh {PLACE}/k2-own put {PLACE}')
            counted = ''.join(f'{c}() {{ n=$((n + 1)); [ $n -le {number} ] || kill -9 $$; command {c} "$@"; }}\n'
                              for c in ('cp', 'chmod', 'mv', 'rm', 'sync'))
            head, body = text.split('\n', 1)
            return p.sh('sh -s ' + {'put': f'put {PLACE}', 'stock': 'stock'}[verb], f'{head}\nn=0\n{counted}{body}')[0]
        code = cut()
        seen, upper = p.seen(paths), p.upper()
        whole = all(seen.get(f) in (own, STOCK[f]) for f, own in p.ours().items())
        # what the printer runs by itself at a start is whole too, or not there
        whole = whole and all(upper[f] == ways.get(f) for f in upper if f.startswith('/etc/hotplug.d/'))
        r = p.install('back')
        back = r[0] == 0 and p.is_stock(paths) and p.upper() == p.first and \
            not (p.place / 'udisk/k2-own.new').exists()
        cut()
        again = p.install('put')[0] == 0 and p.is_ours() and set(p.upper()) - set(p.first) == set(paths) | BACK
        subprocess.run(['chmod', '-R', 'u+rwx', p.place], check=True)
        shutil.rmtree(p.place)
        return code != 0, whole, back, again, sum(seen.get(f) == own for f, own in p.ours().items())
    for verb, steps, least in (('put', 26, 20), ('stock', 8, 5)):
        with futures.ThreadPoolExecutor(6) as pool:
            ends = list(pool.map(lambda number: one(verb, number), range(steps)))
        cut = [e[0] for e in ends]
        yield (f'{verb}: cut at each of its {sum(cut)} steps: every file whole, ours or Creality\'s (ours then: {sorted({e[4] for e in ends})}); '
               'the way back and another put work from there'), \
            sum(cut) >= least and not cut[-1] and cut == sorted(cut, reverse=True) and all(e[1] and e[2] and e[3] for e in ends), (0, str(ends))


def stick():
    """A USB stick with the file k2-stock, through Creality's own hotplug scripts."""
    p = Printer('stick', make_build(WORK / 'build_stick', [MDNS, CRLOG]))
    p.install('put')
    call = 'ACTION=%s DEVNAME=sda1 DEVTYPE=partition /sbin/hotplug-call block'
    p.sh(call % 'add')
    yield 'a stick without the file does nothing', p.is_ours(), (0, '')
    (p.place / 'stick/k2-stock').touch()
    p.sh(call % 'remove')
    yield 'taking a stick out does nothing', p.is_ours(), (0, '')
    r = p.sh(call % 'add')
    yield 'a stick with k2-stock brings Creality\'s back', p.is_stock([MDNS, CRLOG]) and not BACK & set(p.upper()), r
    yield 'and beeps once', (p.place / 'tmp/beeps').read_text() == 'beep 3\n', r


CASES = (whole, checks, parts, untried, changed, foreign, boards, refusals, on_the_printer, stick, newer, cuts)


def lines_of(case):
    """What a case says, each with True, False or None for one that cannot run here; one that breaks off has failed."""
    print(f'---- {case.__name__} begins', flush=True)
    lines = []
    try:
        for line in case():
            lines.append(line)
    except Exception as error:
        lines.append(('broke off', False, (0, f'{type(error).__name__}: {error}')))
    return lines


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    wanted = [case for case in CASES if not sys.argv[2:] or case.__name__ in sys.argv[2:]]
    if not wanted:
        sys.exit(f'the cases: {" ".join(case.__name__ for case in CASES)}')
    print(f'{len(wanted)} cases, four at a time, a few minutes in all. A case says what it found when it is through', flush=True)
    ends = {True: 0, False: 0, None: 0}
    with futures.ThreadPoolExecutor(4) as pool:
        running = {pool.submit(lines_of, case): case.__name__ for case in wanted}
        for done in futures.as_completed(running):
            for text, good, result in done.result():
                end = good if good is None else bool(good)
                ends[end] += 1
                print({True: 'PASS', False: 'FAIL', None: 'NOT RUN'}[end], f'{running[done]}: {text}' + (show(result) if end is False else ''), flush=True)
    print(f'{ends[True]} checks passed, {ends[False]} failed, {ends[None]} not run')
    return 0 if ends[True] and not ends[False] else 1


sys.exit(main())
