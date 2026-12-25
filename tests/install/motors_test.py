#!/usr/bin/python3 -I
"""install/motors.sh against a stand-in of the printer (printer.sh): what goes in and when it refuses, what each start then lays in front of
Creality's updater, every way back, a power cut before each command that writes.
usage: motors_test.py WORK [CASE...|faults]    exit 1 when a line says FAIL. The motor program is Creality's with one byte more; IMAGE=FILE in the
environment: the one you built; CUTS=5-9: these power cuts alone. `faults` breaks the scripts one line at a time and wants the case that guards the line to fail."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
from concurrent import futures
from pathlib import Path

HERE = Path(__file__).resolve().parent
WORK = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else sys.exit(__doc__)
INSTALL = Path(os.environ.get('INSTALL', HERE.parents[1] / 'install'))
ROOT = Path(os.environ.get('K2_ROOTFS', Path.home() / 'k2-firmware/1.1.8.0/rootfs'))
FOLDER = '/usr/share/klipper/fw/F008/motor'
CREALITY, HERES = 'mot2_023_C30-mot2_002_081', 'mot2_023_C30-mot2_900_081'
BEFORE, BEHIND, MARK = '/etc/rc.d/S12k2-motors', '/etc/rc.d/S99k2-motors', '/usr/share/k2-motors/trying'
BY_ITSELF = 'the program from here, and nothing takes it back by itself'
SWITCH = 'count slowly to thirty'
FAULTS = (
    # file, a line of it, what stands there instead, the case that has to notice
    ('start.sh', '  [ ! -e "$trying" ] || out ', '  true || out ', 'switch'),
    ('start.sh', '  echo > "$trying"\n', '', 'switch'),
    ('start.sh', '  rm -f "$link"\n  say', '  say', 'switch'),
    ('start.sh', '  sums "$kit/motor" "$ours" "$ours_sum" |', '  true || sums "$kit/motor" "$ours" "$ours_sum" |', 'starts'),
    ('start.sh', '  sums "$fw" "$theirs" "$theirs_sum" |', '  true || sums "$fw" "$theirs" "$theirs_sum" |', 'starts'),
    ('start.sh', '  [ "$(names "$fw")" = "$others $theirs " ] ||', '  true ||', 'starts'),
    ('start.sh', '  echo "$system_sum  $r/etc/openwrt_release" |', '  true || echo "$system_sum  $r/etc/openwrt_release" |', 'starts'),
    ('start.sh', '  if [ ! -e "$began" ]; then\n    mount', '  if true; then\n    began=/none; mount', 'starts'),
    ('k2-motors', "    [ \"$(klipper)\" = 'has heard all motors' ] || exit 1\n", '', 'switch'),
    ('k2-motors', '      ! carry "$ours" || rm -f "$kit/trying"\n', '      rm -f "$kit/trying"\n', 'switch'),
    ('k2-motors', ' && carry "$(basename "$1" .bin)"; then', '; then', 'switch'),
    ('k2-motors', '      "$r/usr/bin/beep.sh" 3\n', '', 'whole'),
    ('k2-motors', "  if in_place; then need 'it is not in yet' false; fi\n", '', 'whole'),
    ('k2-motors', '  rm -f "$link"\n  sync\n  if in_place', '  sync\n  if in_place', 'whole'),
    ('k2-motors', '; then need "all four motors on', '; then : "all four motors on', 'refusals'),
    ('k2-motors', "  need 'four MB free on /overlay'", "  : 'four MB free on /overlay'", 'refusals'),
    ('k2-motors', "rests() { need 'Klipper", "rests() { : 'Klipper", 'refusals'),
    ('k2-motors', '  system\n  need "nobody has', '  system\n  : "nobody has', 'refusals'),
    ('stick.sh', '-e /mnt/exUDISK/k2-stock ', '-n here ', 'stick'),
    ('stick.sh', '[ -e ${here}_900_081.bin ] || [ -c ${here}_002_081.bin ]', 'false', 'stick'),
    ('stick.sh', '[ -c ${here}_002_081.bin ]', 'false', 'stick'),
    ('k2-motors', " && test ! -e '$kit/trying'", '', 'keep_refusals'),
    ('k2-motors', "  need 'it is on all four motors' carry", "  : 'it is on all four motors' carry", 'keep_refusals'),
    ('k2-motors', '  need "Creality\'s goes out of sight" rm', '  need "Creality\'s goes out of sight" true', 'keep'),
    ('k2-motors', '    ! hidden || rm -f "$upper/$theirs.bin"\n', '', 'keep'),
    ('k2-motors', 'bell() { [ -L "$after" ] || ln', 'bell() { true || ln', 'keep'),
    ('k2-motors', '    bell || echo', '    bell || end 1; echo', 'stick'),
    ('k2-motors', '  if in_place && two_files; then', '  if false; then', 'keep'),
    ('k2-motors', '    beside=$disk/usr/share/k2-motors/$ours.new\n', '    beside=$own/$ours.bin\n', 'cut_keep'),
    ('k2-motors', '  own=$disk$fw\n  if', '  rm -f "$link"; sync; own=$disk$fw\n  if', 'cut_keep'),
    ('k2-motors', '  own=$disk$fw\n', '  own=$r$fw\n', 'keep'),
)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def scripts():
    """The folder of motors.sh and the image it takes: with IMAGE as they are, else with the sum of a made-up image in them."""
    if os.environ.get('IMAGE'):
        return INSTALL, Path(os.environ['IMAGE']).resolve()
    folder, data = WORK / 'install', (ROOT / FOLDER[1:] / f'{CREALITY}.bin').read_bytes() + b'x'
    if not folder.exists():
        half = WORK / f'install.{os.getpid()}'
        shutil.copytree(INSTALL, half)
        (half / 'image.bin').write_bytes(data)
        for name in ('k2-motors', 'start.sh'):
            text = (half / 'motors' / name).read_text()
            old = next(line for line in text.splitlines() if line.startswith('ours_sum='))
            (half / 'motors' / name).write_text(text.replace(old, f'ours_sum={digest(data)}'))
        half.rename(folder)
    return folder, folder / 'image.bin'


def updater_log(was, wrote=None):
    """What Creality's updater leaves in its log about four motors that carry `was`, and get `wrote`."""
    rows = [f'[t] slave [{a}], fw.cur_ver: {was}' for a in range(85, 89)]
    rows += [f'[t] slave [{a}] old version: {was}, will update: {wrote}' for a in range(85, 89) if wrote]
    return '\n'.join(rows + [f'[t] addr [{a}] dev [motor], update: {"ok" if wrote else "done"}' for a in range(85, 89)]) + '\n'


class Printer:
    def __init__(self, name, root=ROOT):
        self.place, self.env = WORK / name, dict(os.environ, K2_ROOTFS=str(root))
        subprocess.run(['chmod', '-R', 'u+rwx', self.place], capture_output=True, check=False)
        shutil.rmtree(self.place, ignore_errors=True)
        # Klipper's Python keeps a cache from its first call, long before anybody puts a motor program in
        self.sh('mkdir -p /etc/wifi && echo net > /etc/wifi/own; /usr/share/klippy-env/bin/python -I -c "import json, urllib.request"')
        self.log = self.place / 'udisk/printer_data/logs/klippy.log'
        self.log.parent.mkdir(parents=True)
        self.log.write_text('[INFO] Start printer at x (0 5.0)\n[INFO] All motors are normal\n[INFO] Stats 90000000.0: x\n')
        self.updater(updater_log(CREALITY))
        self.first = self.upper()

    def sh(self, command):
        done = subprocess.run([HERE / 'printer.sh', self.place, command], capture_output=True, text=True, env=self.env, timeout=300, check=False)
        return done.returncode, done.stdout + done.stderr

    def motors(self, *words):
        folder, _ = scripts()
        env = dict(self.env, PATH=f'{HERE}:{os.environ["PATH"]}', K2_PRINTER=str(self.place), TMPDIR=str(self.place / 'tmp'))
        done = subprocess.run([folder / 'motors.sh', '192.0.2.1', *map(str, words)], capture_output=True, text=True, env=env, timeout=300,
                              check=False)
        return done.returncode, done.stdout + done.stderr

    def put(self):
        return self.motors('put', scripts()[1])

    def world(self, **how):
        (self.place / 'world.json').write_text(json.dumps(how))

    def updater(self, text):
        (self.place / 'tmp/mcu_update.log').write_text(text)

    def start(self, before='true', begun=False):
        """The power comes: what lies in front of Creality's updater when S13 begins, by the version in the names; then the power is gone."""
        for file in (self.place / 'tmp').iterdir():
            shutil.rmtree(file) if file.is_dir() else file.unlink()
        (self.place / 'laid').unlink(missing_ok=True)
        if begun:
            self.updater('the updater has begun\n')
        code, text = self.sh(f'{before}; [ ! -L {BEFORE} ] || {BEFORE} boot; cd {FOLDER} && ls mot2_023* 2> /dev/null | xargs -r sha256sum')
        rows = [line.split() for line in text.splitlines()]
        image = digest(scripts()[1].read_bytes())
        if rows == [[image, f'{HERES}.bin']]:
            if self.has(BEFORE):
                (self.place / 'laid').touch()
            return 'here'
        if [row[1] for row in rows if row[0] == image] == [row[1] for row in rows if row[1] == f'{HERES}.bin'] and len(rows) != 1:
            return 'none'  # none or two files for this board: the updater writes no motor. The one from here is whole or not there
        return 'creality' if rows == [[digest((ROOT / FOLDER[1:] / f'{CREALITY}.bin').read_bytes()), f'{CREALITY}.bin']] else (code, text)

    def heard(self, log, heard=True):
        """The updater has written log and Klipper runs, with all four motors or without: what start.sh asks for then."""
        self.updater(log)
        (self.place / 'tmp/klippy_uds').touch()
        up = float(Path('/proc/uptime').read_text().split()[0])
        self.log.write_text(f'[INFO] Start printer at x (0 {up - 60})\n' + '[INFO] All motors are normal\n' * heard + f'[INFO] Stats {up}: x\n')
        return self.sh('/usr/bin/k2-motors settle')

    def has(self, path):
        return path in self.upper()

    def beeps(self):
        file = self.place / 'tmp/beeps'
        return file.read_text() if file.exists() else ''

    def upper(self):
        """The writable layer: path -> sum, or where a link leads."""
        top = self.place / 'over/upper'
        return {'/' + str(p.relative_to(top)): os.readlink(p) if p.is_symlink() else digest(p.read_bytes()) if p.is_file() else '-'
                for p in top.rglob('*') if p.is_symlink() or not p.is_dir()}


def told(result, code, *words):
    return result[0] == code and all(word in result[1] for word in words)


def whole():
    """look, put, the start that writes, a later one, back, the start that brings Creality's."""
    p = Printer('whole')
    r = p.motors('look')
    yield 'look: yes, and it changes nothing', told(r, 0, 'look: yes. Nothing was changed') and p.upper() == p.first, r
    p.world(print='printing')
    r = p.motors('look')
    yield 'look during a print: no, with the reason', told(r, 1, 'NOT  Klipper is ready, no print', 'it does not fit: the line with NOT says why'), r
    p.world()
    r = p.motors('state')
    yield "state: Creality's now and at the next start", told(r, 0, "next start brings: Creality's", "now: Creality's program, on all four"), r
    r = p.put()
    yield 'put goes through, and says the way back with the switch', told(r, 0, 'put: done', SWITCH) and p.has(BEFORE), r
    yield "Creality's motor folder is untouched on the disk", not any(path.startswith(FOLDER) for path in p.upper()), r
    r = p.put()
    yield 'a second put does nothing', told(r, 1, 'NOT  it is not in yet', 'Nothing was changed'), r
    r = p.start()
    yield 'the next start lays the one from here in front of the updater, with its mark', r == 'here' and p.has(MARK), (0, str(r))
    r = p.heard(updater_log(CREALITY, HERES))
    yield 'the mark goes when Klipper hears all four', r[0] == 0 and not p.has(MARK) and p.has(BEFORE), r
    r = p.motors('state')
    yield 'state: the one from here now and at the next start', told(r, 0, 'next start brings: the program from here\n', 'now: the program from here'), r
    r = p.start()
    yield 'a later start does the same', r == 'here' and p.heard(updater_log(HERES))[0] == 0 and not p.has(MARK) and not p.beeps(), (0, str(r))
    r = p.motors('back')
    yield 'back goes through', told(r, 0, 'back: done') and not p.has(BEFORE), r
    r = p.motors('back')
    yield 'a second back does nothing', told(r, 0, 'back: nothing to do'), r
    r = p.start()
    yield "the start after it has Creality's", r == 'creality', (0, str(r))
    r = p.heard(updater_log(HERES, CREALITY))
    yield 'one long beep, and the writable layer is as before the put', p.beeps() == 'beep 3\n' and p.upper() == p.first, r


def switch():
    """The mark: a start that was switched off early, or in which Klipper did not hear all four, makes the next one Creality's."""
    mixed = updater_log(CREALITY, HERES).replace('[86] dev [motor], update: ok', '[86] dev [motor], update: fail')
    for name, log, heard in (('off_early', None, False), ('not_heard', updater_log(CREALITY, HERES), False), ('one_without', mixed, True)):
        p = Printer(f'switch_{name}')
        p.put()
        first = p.start()
        if log:
            p.heard(log, heard)
        yield f'{name}: the first start has the one from here, and the mark stays', first == 'here' and p.has(MARK), (0, str(first))
        r = p.start()
        yield f"{name}: the next one has Creality's, for good", r == 'creality' and not p.has(BEFORE), (0, str(r))
        p.heard(mixed.replace(CREALITY, 'x').replace(HERES, CREALITY).replace('x', HERES))
        yield f"{name}: while one motor is without Creality's nothing goes and nothing beeps", p.has(BEHIND) and not p.beeps(), (0, '')
        r = p.start()
        p.heard(updater_log(HERES, CREALITY))
        yield f'{name}: then the beep, and all is as before', r == 'creality' and p.beeps() == 'beep 3\n' and p.upper() == p.first, (0, str(r))


def starts():
    """Whatever is not as it was put: Creality's updater finds Creality's folder."""
    image, theirs = f'/usr/share/k2-motors/motor/{HERES}.bin', f'{FOLDER}/{CREALITY}.bin'
    for name, change, seen in (
            ('the image damaged', f'echo x >> {image}', 'creality'), ('the image gone', f'rm {image}', 'creality'),
            ('one more file beside it', f'echo x > {image}.bin', 'creality'),
            ('an update, the same name', f'echo x >> {theirs}', None), ('an update, a new name', f'mv {theirs} {FOLDER}/mot2_023_C30-mot2_002_082.bin', None),
            ('an update, a file more', f'echo x > {FOLDER}/mot3_023_C30-mot2_002_082.bin', 'creality'),
            ('an update, the same motor files', 'echo x >> /etc/openwrt_release', 'creality')):
        p = Printer('starts_' + name.replace(' ', '_').replace(',', ''))
        p.put()
        r = p.start(change)
        # an update brings a file of its own; else Creality's as it was, and the one from here is out after this one start
        good = r == seen if seen else r[0] == 0 and HERES not in str(r)
        yield f'{name}: nothing is laid over, now and later', good and not p.has(BEFORE) and p.start() != 'here', (0, str(r))
    p = Printer('starts_faster')
    p.put()
    r = p.start(begun=True)
    yield "the updater was faster: Creality's, once", r == 'creality' and p.has(BEFORE) and not p.has(MARK) and p.start() == 'here', (0, str(r))


def refusals():
    """Every reason not to begin; nothing is written then."""
    wrong = WORK / 'wrong.bin'
    wrong.write_bytes(b'x')
    p = Printer('refusals')
    for name, word, file in (('no file', 'there is no file', WORK / 'none'), ('another image', 'is not the image this was tried with', wrong)):
        r = p.motors('put', file)
        yield f'{name}: no connection is made', told(r, 1, 'STOP', word) and ' open' not in (p.place / 'calls').read_text(), r
    (p.place / 'no_line').touch()
    for verb in ('look', 'back'):
        r = p.motors(verb)
        yield f'no connection: {verb}', told(r, 1, 'no connection; nothing was done', *(['k2-stock', SWITCH] if verb == 'back' else [])), r
    log, folder = updater_log(CREALITY), "nobody has put a file into Creality's motor folder"
    motors = "all four motors on Creality's program or all four on the one from here"
    rest = 'Klipper is ready, no print, nothing heated'
    system = 'the system is the 1.1.8.0 this was made for'
    for name, line, how in (
            ('a print', rest, lambda p: p.world(print='printing')), ('a hot nozzle', rest, lambda p: p.world(targets=[200, 0])),
            ('a hot bed', rest, lambda p: p.world(targets=[0, 60])), ('Klipper stopped', rest, lambda p: p.world(klipper='shutdown')),
            ('Moonraker gone', rest, lambda p: p.world(closed=[7125])),
            ('another board revision', motors, lambda p: p.updater(log.replace('mot2_023_C30', 'mot2_021_C30'))),
            ('another motor program', motors, lambda p: p.updater(log.replace('002_081', '002_077'))),
            ('a motor without a program', motors, lambda p: p.updater(log.replace(f'[86], fw.cur_ver: {CREALITY}', '[86], fw.cur_ver: mot2_023_C30-'))),
            ('another system', system, lambda p: p.sh('echo x >> /etc/openwrt_release')),
            ('another updater', system, lambda p: p.sh('echo x >> /usr/bin/mcu_util_485')),
            ('a foreign motor file', folder, lambda p: p.sh(f'echo x > {FOLDER}/a.bin')),
            ('a full disk', 'four MB free on /overlay', lambda p: (p.place / 'tmp/full').touch())):
        p = Printer('refusals_' + name.replace(' ', '_'))
        how(p)
        before = p.upper()
        r = p.put()
        yield name, told(r, 1, f'NOT  {line}\nend 1', 'Nothing was changed') and p.upper() == before, r


def kept(name):
    """A printer on which the one from here was put, heard, and told to stay."""
    p = Printer(name)
    p.put()
    p.start()
    p.heard(updater_log(CREALITY, HERES))
    return p, p.motors('keep')


def keep():
    """keep: every start has the one from here, whatever happened in the one before; back brings Creality's on purpose."""
    p, r = kept('keep')
    yield 'keep goes through, and says what brings Creality\'s back now', told(r, 0, 'keep: done', 'the switch does not bring', 'k2-stock'), r
    ways = {'/usr/bin/k2-motors', '/etc/init.d/k2-motors', '/etc/hotplug.d/block/91-k2-motors'}
    files = {f'{FOLDER}/{HERES}.bin', f'{FOLDER}/{CREALITY}.bin'}
    yield 'no link at a start is left: its file, the mark that hides Creality\'s, and the ways back', set(p.upper()) - set(p.first) == ways | files, (0, str(p.upper()))
    r = p.motors('state')
    yield 'state says it', told(r, 0, BY_ITSELF, 'now: the program from here'), r
    ends = [p.start(), p.start(), p.start()]
    yield 'three starts, none of them to its end: the one from here each time', ends == ['here'] * 3, (0, str(ends))
    p.updater(updater_log(HERES))
    r = p.put()
    yield 'a put does nothing', told(r, 1, 'NOT  it is not in yet', 'Nothing was changed'), r
    r = p.motors('keep')
    yield 'a second keep changes nothing', told(r, 0, 'keep: done') and set(p.upper()) - set(p.first) == ways | files, r
    r = p.motors('back')
    yield 'back goes through, and sets the link for the beep', told(r, 0, 'back: done') and not files & set(p.upper()) and p.has(BEHIND), r
    r = p.motors('state')
    yield "state: Creality's at the next start", told(r, 0, "the next start brings: Creality's program\n"), r
    r = p.start()
    yield "the start after it has Creality's", r == 'creality', (0, str(r))
    p.heard(updater_log(HERES, CREALITY))
    yield 'one long beep, and the writable layer is as before the put', p.beeps() == 'beep 3\n' and p.upper() == p.first, (0, str(p.upper()))
    p = kept('keep_update_new')[0]
    p.sh(f'echo x > {FOLDER}/mot2_023_C30-mot2_002_082.bin')
    ends = p.start()
    p.updater(updater_log(HERES))
    r = p.motors('state')
    yield 'an update with a new name beside it: no motor is written, and state says so', ends == 'none' and told(r, 0, 'the next start writes no motor: two files'), r
    root = ROOT.parents[1] / '1.1.8.2/rootfs'
    if not root.exists():
        yield f"an update under it needs Creality's 1.1.8.2 image too, in {root}", None, (0, '')
        return
    p = kept('keep_update')[0]
    p.env['K2_ROOTFS'] = str(root)
    r = p.start()
    yield 'an update of Creality\'s leaves it in', r == 'here', (0, str(r))
    p.updater(updater_log(HERES))
    r = p.motors('back')
    yield "and back works under it too", told(r, 0, 'back: done') and p.start() == 'creality', r


def keep_refusals():
    """Every reason not to stay; nothing is written then."""
    mixed = updater_log(CREALITY, HERES).replace('[86] dev [motor], update: ok', '[86] dev [motor], update: fail')
    heard = 'Klipper has heard all four motors with it in this start'
    for name, line, started, how in (
            ('nothing was put', 'the program from here is in', None, None),
            ('no start since the put', heard, False, lambda p: p.updater(updater_log(HERES))),
            ('Klipper has not heard them', heard, True, lambda p: p.updater(updater_log(CREALITY, HERES))),
            ('one motor is without it', 'it is on all four motors', True,
             lambda p: (p.heard(updater_log(CREALITY, HERES)), p.updater(mixed))),
            ('a print', 'Klipper is ready, no print, nothing heated', True,
             lambda p: (p.heard(updater_log(CREALITY, HERES)), p.world(print='printing')))):
        p = Printer('keep_' + name.replace(' ', '_'))
        if started is not None:
            p.put()
        if started:
            p.start()
        if how:
            how(p)
        before = p.upper()
        r = p.motors('keep')
        yield name, told(r, 1, f'NOT  {line}\nend 1', 'it does not stay yet') and p.upper() == before, r


def stick():
    """The USB stick with the file k2-stock, through Creality's own hotplug scripts."""
    p = Printer('stick')
    p.put()
    call = 'ACTION=%s DEVNAME=sda1 DEVTYPE=partition /sbin/hotplug-call block'
    p.sh(call % 'add')
    yield 'a stick without the file does nothing', p.has(BEFORE) and not p.beeps(), (0, '')
    (p.place / 'stick/k2-stock').touch()
    p.sh(call % 'remove')
    yield 'taking a stick out does nothing', p.has(BEFORE) and not p.beeps(), (0, '')
    r = p.sh(call % 'add')
    yield 'a stick with k2-stock takes it out, with one long beep', not p.has(BEFORE) and p.beeps() == 'beep 3\n', r
    p.sh(call % 'add')
    yield 'and not a second time', p.beeps() == 'beep 3\n', r
    r = p.start()
    yield "the next start has Creality's", r == 'creality', (0, str(r))
    p = kept('stick_kept')[0]
    # the stick's other script, of install.sh, with a stand-in for what it calls
    shutil.copy(INSTALL / 'k2-stock', p.place / 'udisk/90')
    p.sh('cp /mnt/UDISK/90 /etc/hotplug.d/block/90-k2-own; echo "echo programs >> /tmp/programs" > /usr/bin/k2-own; chmod 755 /etc/hotplug.d/block/90-k2-own /usr/bin/k2-own')
    p.start()
    (p.place / 'stick/k2-stock').touch()
    r = p.sh(call % 'add')
    yield 'after keep too: one beep for the programs, one for the motors', p.beeps() == 'beep 3\n' * 2 and (p.place / 'tmp/programs').exists(), r
    r = p.start()
    yield "the next start has Creality's again", r == 'creality', (0, str(r))
    p.heard(updater_log(HERES, CREALITY))
    yield 'and says so', p.beeps() == 'beep 3\n' and not p.has('/usr/bin/k2-motors'), (0, '')
    for way in ('back', 'stick'):
        p = kept(f'stick_full_{way}')[0]
        p.sh('echo "exit 1" > /usr/bin/ln; chmod 755 /usr/bin/ln')
        (p.place / 'stick/k2-stock').touch()
        r = p.motors('back') if way == 'back' else p.sh(f"{call % 'add'}; cat /tmp/k2-motors.log")
        yield f'{way} on a full disk, where no link can be made: it goes through and says that no beep will come', \
            'no beep will come' in r[1] and p.start() == 'creality', r
    for name, gone in (('mark', HERES), ('file', CREALITY)):
        p = kept(f'stick_{name}')[0]
        (p.place / 'over/upper' / FOLDER[1:] / f'{gone}.bin').unlink()
        p.start()
        (p.place / 'stick/k2-stock').touch()
        r = p.sh(call % 'add')
        yield f'and when only the {name} is left', p.beeps() == 'beep 3\n' and p.start() == 'creality', r


def waiting():
    """S99k2-motors comes back at once and settles by itself behind Klipper; this case takes a quarter of a minute."""
    p = Printer('waiting')
    p.put()
    p.start()
    p.updater(updater_log(CREALITY, HERES))
    (p.place / 'tmp/klippy_uds').touch()
    up = float(Path('/proc/uptime').read_text().split()[0])
    p.log.write_text(f'[INFO] Start printer at x (0 {up - 60})\n[INFO] All motors are normal\n[INFO] Stats {up + 10}: x\n')
    began = time.monotonic()
    r = p.sh(f'{BEHIND} boot; [ -e {MARK} ] && echo at once; n=0; while [ -e {MARK} ] && [ $n -lt 25 ]; do sleep 1; n=$((n + 1)); done')
    yield 'the mark goes by itself', told(r, 0, 'at once') and not p.has(MARK) and time.monotonic() - began < 24, r


def newer():
    """A printer with 1.1.8.2, when that image is here too."""
    root = ROOT.parents[1] / '1.1.8.2/rootfs'
    if not root.exists():
        yield f"needs Creality's 1.1.8.2 image too, in {root}", None, (0, '')
        return
    p = Printer('newer', root)
    r = p.put()
    yield 'it does not go in', told(r, 1, 'NOT  the system is the 1.1.8.0 this was made for') and p.upper() == p.first, r


WRITES = ('cp', 'chmod', 'mv', 'rm', 'rmdir', 'mkdir', 'mktemp', 'ln', 'sync', 'mount', 'umount')


def cut_before(p, folder, script, words, number, synced=False):
    """script with words, killed before its write number `number`; true when it was. The disk is then as written, or as at the last sync."""
    head, body = (folder / 'motors' / script).read_text().split('\n', 1)
    counted = ''.join(f'{c}() {{ n=$((n + 1)); [ $n -ne {number} ] || kill -9 $$; command {c} "$@"; }}\n' for c in WRITES if c != 'sync')
    save = 'command rm -rf /mnt/UDISK/synced; command cp -a /overlay/upper /mnt/UDISK/synced'
    # the power goes in the middle of a copy: half a file is there
    counted += f'cp() {{ n=$((n + 1)); [ $n -ne {number} ] || {{ head -c 4096 "$1" > "$2"; kill -9 $$; }}; command cp "$@"; }}\n'
    counted += f'sync() {{ n=$((n + 1)); [ $n -ne {number} ] || kill -9 $$; {save}; }}\n'
    (p.place / 'udisk/S12k2-motors').write_text(f'{head}\nn=0\n{counted}{body}')
    killed = p.sh(f'{save}; chmod 755 /mnt/UDISK/S12k2-motors; exec /mnt/UDISK/S12k2-motors {words}')[0] != 0
    if killed and synced:
        p.sh('rm -rf /mnt/UDISK/late; mkdir /mnt/UDISK/late')
        (p.place / 'over/upper').rename(p.place / 'udisk/late/upper')
        (p.place / 'udisk/synced').rename(p.place / 'over/upper')
    return killed


def steps(most):
    """The numbers of the cuts to play: all, or those of CUTS; and whether that is all."""
    first, _, last = os.environ.get('CUTS', f'1-{most}').partition('-')
    return range(int(first), int(last) + 1), 'CUTS' not in os.environ


def cuts(what, most, least):
    """The power goes before each command that writes, of `what`: put, start, stock, or end, the start that takes everything away."""
    folder, image = scripts()

    def one(job):
        number, synced = job
        p = Printer(f'cut_{what}_{number}_{synced}')
        sent = p.place / 'udisk/sent'
        sent.mkdir()
        for name in ('k2-motors', 'start.sh', 'stick.sh'):
            shutil.copy(folder / 'motors' / name, sent)
        shutil.copy(image, sent / f'{HERES}.bin')
        (sent / 'SHA256SUMS').write_text(''.join(f'{digest(f.read_bytes())}  {f.name}\n' for f in sorted(sent.iterdir())))
        if what != 'put':
            p.put()
        if what in ('stock', 'end'):
            p.start()
            p.heard(updater_log(CREALITY, HERES))
        if what == 'end':
            p.motors('back')
            p.start()
            p.heard(updater_log(HERES, CREALITY), heard=False)
            up = float(Path('/proc/uptime').read_text().split()[0])
            p.log.write_text(f'[INFO] Start printer at x (0 {up - 60})\n[INFO] All motors are normal\n[INFO] Stats {up}: x\n')
        if what == 'start':
            for file in (p.place / 'tmp').iterdir():
                shutil.rmtree(file) if file.is_dir() else file.unlink()
        killed = cut_before(p, folder, *{'put': ('k2-motors', 'put /mnt/UDISK/sent'), 'start': ('start.sh', 'boot'), 'stock': ('k2-motors', 'stock'),
                          'end': ('k2-motors', 'settle')}[what], number, synced)
        had = p.has(BEFORE)
        first, second = p.start(), p.start()
        # a start that was cut leaves its mark or not; every other cut leaves the link or not
        good = first in ('here', 'creality') if what == 'start' else first == ('here' if had else 'creality')
        good = good and second == 'creality' and not p.has(BEFORE)
        p.updater(updater_log(CREALITY))
        good = good and p.put()[0] == 0 and p.start() == 'here'
        p.motors('back')
        p.start()
        p.heard(updater_log(HERES, CREALITY))
        good = good and p.upper() == p.first
        subprocess.run(['chmod', '-R', 'u+rwx', p.place], check=True)
        shutil.rmtree(p.place)
        return killed, good, first

    numbers, whole = steps(most)
    jobs = [(number, synced) for number in numbers for synced in (True, False)]
    with futures.ThreadPoolExecutor(6) as pool:
        ends = list(pool.map(one, jobs))
    hit = sum(end[0] for end in ends) // 2
    yield f"cut before each of its {hit} writes: a start has the one from here whole or Creality's, and put and back work from there", \
        (not whole or hit >= least and not ends[-1][0]) and all(end[1] for end in ends), (0, str([(*job, *end) for job, end in zip(jobs, ends, strict=True) if not end[1]]))


def cut_put():
    yield from cuts('put', 17, 15)


def cut_start():
    yield from cuts('start', 5, 3)


def cut_stock():
    yield from cuts('stock', 4, 2)


def cut_end():
    yield from cuts('end', 17, 15)


def cuts_kept(what, most, least):
    """The power goes before each command that writes, of keep or of back after it: every file is whole, and from there both keep and back work."""
    folder, _ = scripts()

    def one(job):
        number, then, synced = job
        p = Printer(f'cut_{what}_{number}_{then}_{synced}')
        sent = p.place / 'udisk/sent'
        sent.mkdir()
        for name in ('k2-motors', 'start.sh', 'stick.sh'):
            shutil.copy(folder / 'motors' / name, sent)
        (sent / 'SHA256SUMS').write_text(''.join(f'{digest(f.read_bytes())}  {f.name}\n' for f in sorted(sent.iterdir())))
        p.put()
        p.start()
        p.heard(updater_log(CREALITY, HERES))
        if what == 'back':
            p.motors('keep')
        killed = cut_before(p, folder, *{'keep': ('k2-motors', 'keep /mnt/UDISK/sent'), 'back': ('k2-motors', 'stock')}[what], number, synced)
        first = p.start()
        p.heard(updater_log(HERES))
        good = first in ('here', 'none', 'creality')[:3 if what == 'back' else 2]
        if then == 'keep' and first != 'creality':
            good = good and p.motors('keep')[0] == 0 and [p.start(), p.start()] == ['here', 'here']
            p.updater(updater_log(HERES))
        if then == 'stick':
            (p.place / 'stick/k2-stock').touch()
            p.sh('ACTION=add DEVNAME=sda1 DEVTYPE=partition /sbin/hotplug-call block')
            # it has nothing to do when the way back was through before the cut
            good = good and p.beeps() == ('' if first == 'creality' else 'beep 3\n')
        else:
            good = good and p.motors('back')[0] == 0
        good = good and p.start() == 'creality'
        p.heard(updater_log(HERES, CREALITY))
        good = good and p.upper() == p.first
        subprocess.run(['chmod', '-R', 'u+rwx', p.place], check=True)
        shutil.rmtree(p.place)
        return killed, good, first

    numbers, whole = steps(most)
    jobs = [(number, then, synced) for number in numbers for then in ('keep', 'stick') for synced in (True, False)]
    with futures.ThreadPoolExecutor(6) as pool:
        ends = list(pool.map(one, jobs))
    hit = sum(end[0] for end in ends) // 4
    yield f"cut before each of its {hit} writes: a start has a whole file or writes nothing (seen: {sorted({str(end[2]) for end in ends})}), and keep, back and the stick work from there", \
        (not whole or hit >= least and not ends[-1][0]) and all(end[1] for end in ends), (0, str([(*job, *end) for job, end in zip(jobs, ends, strict=True) if not end[1]]))


def cut_keep():
    yield from cuts_kept('keep', 39, 37)


def cut_back():
    yield from cuts_kept('back', 9, 7)


CASES = (whole, switch, starts, refusals, stick, waiting, newer, keep, keep_refusals, cut_put, cut_start, cut_stock, cut_end, cut_keep, cut_back)


def lines_of(case):
    """What a case says, each with True, False or None for one that cannot run here; one that breaks off has failed."""
    lines = []
    try:
        for line in case():
            lines.append(line)
    except Exception as error:
        lines.append(('broke off', False, (0, f'{type(error).__name__}: {error}')))
    return lines


def faults():
    """Each fault in a copy of install/: the case that guards the line has to say FAIL, and does not without it. FAULTS=5-9: these alone."""
    def one(number):
        name, old, new, case = FAULTS[number]
        copy = WORK / f'fault_{number}'
        shutil.rmtree(copy, ignore_errors=True)
        shutil.copytree(INSTALL, copy / 'install')
        file = copy / 'install/motors' / name
        text = file.read_text()
        if text.count(old) != 1:
            return False, f'{name}: {old.strip()!r} is there {text.count(old)} times'
        file.write_text(text.replace(old, new))
        done = subprocess.run([sys.executable, '-I', __file__, str(copy / 'work'), case], capture_output=True, text=True, check=False,
                              env={**{k: v for k, v in os.environ.items() if k != 'IMAGE'}, 'INSTALL': str(copy / 'install'),
                                   **({'CUTS': '15-18'} if case.startswith('cut_') else {})})
        failed = [line for line in done.stdout.splitlines() if line.startswith('FAIL') and 'broke off' not in line]
        subprocess.run(['chmod', '-R', 'u+rwx', copy], check=True)
        shutil.rmtree(copy)
        return bool(failed), f'{name}: {old.strip().splitlines()[0][:70]!r} by {case}: {(failed or done.stdout.splitlines() or ["nothing"])[0][:120]}'

    with futures.ThreadPoolExecutor(4) as pool:
        first, _, last = os.environ.get('FAULTS', f'1-{len(FAULTS)}').partition('-')
        ends = list(pool.map(one, range(int(first) - 1, int(last))))
    for good, text in ends:
        print('PASS' if good else 'FAIL', text)
    print(f'{sum(good for good, _ in ends)} of {len(ends)} faults noticed')
    return int(not all(good for good, _ in ends))


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    if sys.argv[2:] == ['faults']:
        return faults()
    wanted = [case for case in CASES if not sys.argv[2:] or case.__name__ in sys.argv[2:]]
    if not wanted:
        sys.exit(f'the cases: {" ".join(case.__name__ for case in CASES)} faults')
    shutil.rmtree(WORK / 'install', ignore_errors=True)
    scripts()
    ends = {True: 0, False: 0, None: 0}
    with futures.ThreadPoolExecutor(4) as pool:
        running = {pool.submit(lines_of, case): case.__name__ for case in wanted}
        for done in futures.as_completed(running):
            for text, good, result in done.result():
                end = good if good is None else bool(good)
                ends[end] += 1
                shown = '' if end is not False or not result[1] else '\n     ' + '\n     '.join(result[1].splitlines()[-6:])
                print({True: 'PASS', False: 'FAIL', None: 'NOT RUN'}[end], f'{running[done]}: {text}{shown}', flush=True)
    print(f'{ends[True]} checks passed, {ends[False]} failed, {ends[None]} not run')
    return 0 if ends[True] and not ends[False] else 1


sys.exit(main())
