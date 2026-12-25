"""One whole printer: starts what stock's start scripts start, beside the klippy of tests/emulator, and tries each part.

usage: scene.py OUT      start.sh starts it in the container once klippy's socket is open
The programs come from the root file system as it stands. OUT gets checks.tsv (name, PASS or FAIL, what was seen), programs.tsv,
ports.txt, what each program printed as *.console, *.tool, the screen's pages as *.raw, and the programs' own logs.
"""
import base64, json, operator, os, shutil, signal, socket, struct, subprocess, sys, time, traceback, urllib.error, urllib.request
from pathlib import Path

OUT = Path(sys.argv[1])
DISK = Path('/mnt/UDISK')
CONFIG, GCODES = DISK / 'creality/userdata/config', DISK / 'printer_data/gcodes'
FILE_LIST = DISK / 'creality/local_gcode/local_gcode_file_info.json'
LOGS = DISK / 'creality/userdata/log'
PATIENCE = 120  # seconds for one step
SETTINGS = {'device_info': {'model': 1013, 'model_str': 'F008', 'ui_direction': 3},  # a K2 Plus past its first start
            'user_info': {'language': 1, 'self_test_sw': 0, 'theme_mode': 1, 'server_local': 2, 'agree_privacy': 1, 'upgrade_remind': 0,
                          'screensaver': 0}}
FLASHING = '''/etc/init.d/mcu_update /usr/bin/mcu_reset.sh /usr/bin/mcu_util /usr/bin/mcu_util_485 /etc/ota_bin/local_ota_update.sh
    /sbin/ota-burnboot0 /sbin/ota-burnuboot /sbin/swupdate /sbin/swupdate_auto_update.sh /sbin/swupdate-client /sbin/swupdate_cmd.sh
    /sbin/swupdate-progress /sbin/sysupgrade /sbin/upgraded /usr/sbin/fw_setenv'''.split()
STAND_INS = [*FLASHING, *'''/sbin/reboot /sbin/poweroff /sbin/halt /usr/bin/nozzle_cam_power.sh /usr/bin/usb_host_5v.sh /usr/bin/beep.sh
    /usr/bin/aplay /bin/ping /usr/sbin/wpa_supplicant /sbin/udhcpc /usr/sbin/dropbear'''.split()]
READY = 'Fault code filter manager initialized'  # the last line of master-server's start
IDLE = 'enter app mode idle'  # master-server at the start and behind a print; until then it takes no other print
SCRIPTS = 'play device_manager refresh_device_status moonraker nginx webrtc app mdns'.split()  # as /etc/rc.d orders them, klippy runs
CAMERA = 'main-video9'  # no such camera: cam_app has to say so
TOOLS = 'cam_app cam_sub_app cam_util capture ai_capture detection calc_psd ubus_call'.split()  # run on demand: each once without arguments
WIDTH, BYTES = 480, 480 * 800 * 4  # the panel lies on its side
OPENED = 40_000  # another page changes at least 79,000 of the 384,000 points, a button drawn as pressed some hundred
PAGES = (('home', None), ('files', (40, 240)), ('usb', (329, 26)), ('settings', (40, 336)), ('home_again', (40, 48)), ('move', (40, 144)),
         ('filament', (329, 26)))
EV_SYN, EV_KEY, EV_ABS, BTN_TOUCH, ABS_X, ABS_Y = 0, 1, 3, 0x14a, 0x35, 0x36  # multi touch positions
ENVIRONMENT = {'PATH': '/usr/sbin:/usr/bin:/sbin:/bin', 'TZ': 'UTC'}

programs = {}  # name: Popen
begin = time.monotonic()


def check(name, passed, seen):
    line = f'{name}\t{"PASS" if passed else "FAIL"}\t{seen}'.replace('\n', ' ')
    with open(OUT / 'checks.tsv', 'a') as f:
        f.write(line + '\n')
    print(f'{time.monotonic() - begin:6.0f} s {line}', flush=True)
    return passed


def until(condition, seconds=PATIENCE, pause=0.5):
    """What condition gives as soon as it is true, else its last value."""
    end = time.monotonic() + seconds
    while not (found := condition()) and time.monotonic() < end:
        time.sleep(pause)
    return found


def stand_in(path):
    path = Path(path)
    if path.exists() or path.is_symlink():
        path.unlink()
        path.write_text('#!/bin/sh\necho "$0 $*" >> /out/scene/stand_ins.txt\nexit 0\n')
        path.chmod(0o755)


def start(words, **more):
    name = Path(words[0]).name
    if name == 'python':
        name = 'moonraker'
    with open(OUT / f'{name}.console', 'wb') as log:
        programs[name] = subprocess.Popen(words, env={**ENVIRONMENT, **more}, stdin=subprocess.DEVNULL, stdout=log, stderr=log)
    print(f'{time.monotonic() - begin:6.0f} s started {" ".join(words)}', flush=True)


def start_script(script):
    found = subprocess.run(['/bin/sh', '/userland/instances.sh', script], env=ENVIRONMENT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    with open(OUT / 'start_scripts.txt', 'ab') as f:
        f.write(b'## %s: %d\n%s' % (script.encode(), found.returncode, found.stdout))
    for line in found.stdout.decode(errors='replace').splitlines():
        if line.startswith('instance|'):
            _, environment, command = line.split('|', 2)
            more = dict(word.split('=', 1) for word in environment.split('\t') if '=' in word)
            words = command.split('\t')
            if words[0].endswith('/display-server'):
                more['LD_PRELOAD'] = '/userland/panel.so'
            elif '/usr/share/moonraker/moonraker.py' in words:
                more['LD_PRELOAD'] = '/userland/robust.so'
            start(words, **more)
            if words[0].endswith('/master-server'):  # display-server gives it 5 s to name the printer, and this is slower than a printer
                until(lambda: logged(READY), 60)


def logged(text):
    """How often master-server has written it into its log."""
    return sum(log.read_text(errors='replace').count(text) for log in LOGS.glob('master-server*'))


def get(url, data=None):
    """Status and body, 0 and the reason when there is no answer."""
    try:
        with urllib.request.urlopen(urllib.request.Request(url, data=data), timeout=20) as answer:
            return answer.status, answer.read()
    except urllib.error.HTTPError as error:
        return error.code, error.read()
    except (OSError, ValueError) as error:
        return 0, str(error).encode()


def klippy():
    """The printer's state as Fluidd gets it: through nginx and Moonraker."""
    status, body = get('http://127.0.0.1:4408/printer/objects/query?webhooks&print_stats&extruder&heater_bed')
    try:
        return json.loads(body)['result']['status'] if status == 200 else {}
    except (ValueError, KeyError):
        return {}


class Page:
    """The live connection of web-server's page on port 9999."""

    def __init__(self):
        self.socket = socket.create_connection(('127.0.0.1', 9999), 20)
        self.socket.sendall(b'GET / HTTP/1.1\r\nHost: printer\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
                            b'Sec-WebSocket-Key: ' + base64.b64encode(b'0123456789abcdef') + b'\r\nSec-WebSocket-Version: 13\r\n\r\n')
        self.data = b''
        while b'\r\n\r\n' not in self.data:
            self.data += self.socket.recv(4096)
        self.data = self.data.split(b'\r\n\r\n', 1)[1]

    def take(self, count):
        while len(self.data) < count:
            if not (more := self.socket.recv(65536)):
                raise ConnectionError('web-server closed the live connection')
            self.data += more
        part, self.data = self.data[:count], self.data[count:]
        return part

    def receive(self):
        _, length = self.take(2)
        if length == 126:
            length, = struct.unpack('>H', self.take(2))
        elif length == 127:
            length, = struct.unpack('>Q', self.take(8))
        return self.take(length).decode(errors='replace')

    def send(self, method, **params):
        data, mask = json.dumps({'method': method, 'params': params}).encode(), b'\x01\x02\x03\x04'
        size = bytes([0x80 | len(data)]) if len(data) < 126 else b'\xfe' + struct.pack('>H', len(data))
        self.socket.sendall(b'\x81' + size + mask + bytes(byte ^ mask[i & 3] for i, byte in enumerate(data)))

    def ask(self, wanted, seconds=20, **params):
        """The first message with the name wanted in it that comes after the question."""
        self.send('get', **params)
        end = time.monotonic() + seconds
        try:
            while time.monotonic() < end:
                if f'"{wanted}"' in (text := self.receive()):
                    return text
        except OSError as error:
            return f'no answer: {error}'
        return ''


def touch(x, y):
    def event(*events):
        pipe = os.open('/out/touch', os.O_WRONLY | os.O_NONBLOCK)  # an error when no display-server reads it
        os.write(pipe, b''.join(struct.pack('<iiHHi', 0, 0, *e) for e in events + ((EV_SYN, 0, 0),)))
        os.close(pipe)
    event((EV_ABS, ABS_X, WIDTH - 1 - y), (EV_ABS, ABS_Y, x), (EV_KEY, BTN_TOUCH, 1))
    time.sleep(0.3)
    event((EV_KEY, BTN_TOUCH, 0))


def panel():
    try:
        return Path('/out/panel').read_bytes()
    except FileNotFoundError:
        return b''


def files_settled():
    """display-server lists the local files again 5 s after a change, and does so on the page of the USB stick too."""
    try:
        return time.time() - FILE_LIST.stat().st_mtime > 6
    except FileNotFoundError:  # master-server is writing it
        return False


def changed(one, other):
    """The points in which two pictures differ."""
    return sum(map(operator.ne, memoryview(one).cast('I'), memoryview(other).cast('I')))


def settled(opened):
    """The panel once it has stood for 3 s on an opened page, or as it is after 40 s: temperatures and the clock go on."""
    last, since, end = panel(), time.monotonic(), time.monotonic() + 40
    while time.monotonic() < end:
        time.sleep(0.5)
        now = panel()
        if now != last:
            last, since = now, time.monotonic()
        elif time.monotonic() - since > 3 and len(now) == BYTES and any(now) and opened(now):
            break
    return last


def show(name, place=None):
    """Opens a page and keeps its picture. A busy PC can lose a touch, so a second one follows when no page has come."""
    before = panel()

    def opened(now):
        return not place or changed(now, before) > OPENED

    for _ in range(2 if place else 1):
        if place:
            touch(*place)
        last = settled(opened)
        if opened(last):
            break
    (OUT / f'{name}.raw').write_bytes(last)
    colours = len({last[at:at + 4] for at in range(0, len(last), 4)})
    check(f'screen {name}', colours > 8 and opened(last), f'{colours} colours' if opened(last) else f'{changed(last, before)} points changed, no other page')


def listening():
    """PROGRAM PORT for each one that listens."""
    owners = {}
    for link in Path('/proc').glob('[0-9]*/fd/*'):
        try:
            owners[os.readlink(link)] = link.parts[2]
        except OSError:
            pass
    found = set()
    for kind in ('tcp', 'tcp6', 'udp'):
        for line in Path(f'/proc/net/{kind}').read_text().splitlines()[1:]:
            words = line.split()
            if kind == 'udp' or words[3] == '0A':
                pid = owners.get(f'socket:[{words[9]}]')
                found.add(f'{name_of(pid)} {kind} {int(words[1].rsplit(":", 1)[1], 16)}')
    return sorted(found)


def name_of(pid):
    """The program's name; the processor's emulation stands before it in the command line."""
    try:
        words = Path(f'/proc/{pid}/cmdline').read_bytes().decode(errors='replace').split('\0')
    except OSError:
        return '?'
    return next((Path(word).name for word in words if word.startswith('/') and 'qemu' not in word), '?')


def running(name):
    return [int(p.name) for p in Path('/proc').glob('[0-9]*') if name_of(p.name) == name]


def prepare():
    for folder in (OUT, CONFIG, GCODES, LOGS, DISK / 'printer_data/database', DISK / 'printer_data/comms', Path('/var/run/ubus'), Path('/var/lock'),
                   Path('/var/log/nginx'), Path('/var/lib/nginx'), Path('/dev/v4l/by-id')):
        folder.mkdir(parents=True, exist_ok=True)
    shutil.copy('/harness/bin/get_sn_mac.sh', '/usr/bin/get_sn_mac.sh')
    for path in STAND_INS:
        stand_in(path)
    left = [path for path in FLASHING if Path(path).exists() and b'stand_ins.txt' not in Path(path).read_bytes()]
    check('nothing can flash', not left, 'every program that writes a board or the system is a stand-in' if not left else ' '.join(left))
    if left:
        sys.exit(1)
    (CONFIG / 'system_config.json').write_text(json.dumps(SETTINGS))
    shutil.copy('/userland/job.gcode', GCODES / 'job.gcode')
    os.mkfifo('/out/touch')


def prints(page):
    """Fluidd's way, where Moonraker hands the file to klippy at once, then the page's, where master-server prepares first."""
    get('http://127.0.0.1:4408/printer/print/start?filename=job.gcode', b'')
    seen = {}

    def heats():
        seen.update(klippy())
        return seen and seen['webhooks']['state'] != 'ready' or (seen.get('print_stats', {}).get('state') == 'printing'
                                                                and seen['extruder']['temperature'] > 40 and seen['heater_bed']['temperature'] > 26)
    until(heats)
    nozzle, bed = seen['extruder'], seen['heater_bed']
    check('print from Fluidd: klippy prints and heats', seen['webhooks']['state'] == 'ready' and heats(),
          f'{seen["print_stats"]["state"]}, nozzle {nozzle["temperature"]} of {nozzle["target"]}, bed {bed["temperature"]} of {bed["target"]}')
    follows = until(lambda: said(page, 'state') == 1, 20)
    check('master-server follows the print', follows, 'the page says it prints' if follows else 'the page does not say that it prints')
    idle = logged(IDLE)
    if not stop(page, 'stop from the page: heaters off, master-server idle', lambda: logged(IDLE) > idle):
        return
    show('stopped')
    page.send('set', opGcodeFile=f'printprt:{GCODES}/job.gcode')
    state = until(lambda: (now := klippy()) and (now['webhooks']['state'] != 'ready' or now['extruder']['target'] > 0 and now['heater_bed']['target'] > 0) and now)
    check('print from the page: master-server prepares and heats', state and state['extruder']['target'] > 0 and state['heater_bed']['target'] > 0,
          state and f'nozzle to {state["extruder"]["target"]}, bed to {state["heater_bed"]["target"]}')
    stop(page, 'stop while it prepares: heaters off')  # and no longer: it homes next, for which this is too fast


def stop(page, name, done=lambda: True):
    """Waits until the heaters are off and it is done; a klippy that has shut down ends the wait."""
    page.send('set', stop=1)
    state = until(lambda: (now := klippy()) and (now['webhooks']['state'] != 'ready' or now['extruder']['target'] == 0
                                                 and now['heater_bed']['target'] == 0 and done()) and now)
    ready = bool(state) and state['webhooks']['state'] == 'ready'
    return check(name, ready, state and (state['print_stats']['state'] if ready else state['webhooks']['state_message'].splitlines()[0]))


def said(page, name, seconds=30):
    """What the page is told next about one value."""
    text = page.ask(name, seconds, ReqPrinterPara=1)
    try:
        return json.loads(text).get(name)
    except ValueError:
        return None


def look_at_programs(pids):
    """Who is up, who listens, and what the tools say that run on demand."""
    (OUT / 'ports.txt').write_text('\n'.join(listening()) + '\n')
    with open(OUT / 'programs.tsv', 'w') as f:
        for name, program in programs.items():
            code = program.poll()
            f.write(f'{name}\t{"up" if code is None else f"ended with {code}"}\n')
            twice = [pid for pid in running(name) if pid not in (pids[name], *children(pids[name]))]
            check(f'{name} stays up', code is None and not twice, 'the same process all the time' if code is None and not twice else f'ended with {code}, others {twice}')
        for name in ('webrtc_local', 'cam_app'):  # auto_uvc.sh starts them away from us
            f.write(f'{name}\t{"up" if running(name) else "not there"}\n')
    for name in TOOLS:
        with open(OUT / f'{name}.tool', 'wb') as f:
            try:
                code = subprocess.run([f'/usr/bin/{name}'], env=ENVIRONMENT, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT, timeout=10).returncode
            except subprocess.TimeoutExpired:
                code = 'none in 10 s'
            f.seek(0, os.SEEK_END)
            f.write(f'\nexit {code}\n'.encode())


def main():
    prepare()
    start(['/sbin/ubusd'])
    until(lambda: Path('/var/run/ubus/ubus.sock').exists() or Path('/var/run/ubus.sock').exists())
    for script in SCRIPTS:
        start_script(script)
    Path(f'/dev/v4l/by-id/{CAMERA}').symlink_to('/dev/video9')
    subprocess.run(['/bin/sh', '/usr/bin/auto_uvc.sh'], env={**ENVIRONMENT, 'ACTION': 'add', 'MDEV': CAMERA}, stdout=open(OUT / 'auto_uvc.console', 'wb'),
                   stderr=subprocess.STDOUT)
    pids = {name: program.pid for name, program in programs.items()}

    ready = until(lambda: klippy().get('webhooks', {}).get('state') == 'ready')
    check('klippy ready', ready, klippy().get('webhooks', {}))
    status, body = get('http://127.0.0.1:4408/')
    check('Fluidd on 4408', status == 200 and b'<title>fluidd' in body.lower(), f'{status}, {len(body)} bytes')
    status, body = get('http://127.0.0.1:4408/server/info')
    check('Moonraker behind 4408', b'"klippy_state": "ready"' in body, f'{status} {body[:90].decode(errors="replace")}')
    until(lambda: 'web-server tcp6 9999' in (ports := listening()) or 'web-server tcp 9999' in ports, 60)
    page = Page()
    text = page.ask('nozzleTemp', ReqPrinterPara=1)
    check('page: temperatures', '"nozzleTemp"' in text and '"bedTemp0"' in text, f'{len(text)} bytes')
    for wanted, question in (('retGcodeFileInfo2', 'reqGcodeFile'), ('boxsInfo', 'boxsInfo'), ('boxConfig', 'boxConfig')):
        text = page.ask(wanted, **{question: 1})
        check(f'page: {question}', f'"{wanted}"' in text, f'{len(text)} bytes')
    status, body = get('http://127.0.0.1/info')
    check('web-server on 80', status == 200, f'{status}, {len(body)} bytes')

    for name, place in PAGES:
        if name == 'usb':
            until(files_settled)
        show(name, place)

    look_at_programs(pids)
    if not Path('/userland/no_boards').exists():
        prints(page)
        check('all programs outlast the prints', all(program.poll() is None for name, program in programs.items() if name != 'webrtc'),
              ' '.join(name for name, program in programs.items() if program.poll() is not None) or 'none has ended')


def children(pid):
    found = []
    for path in Path('/proc').glob('[0-9]*/stat'):
        try:
            words = path.read_text().rsplit(')', 1)[1].split()
        except OSError:
            continue
        if int(words[1]) == pid:
            found += [int(path.parts[2]), *children(int(path.parts[2]))]
    return found


if __name__ == '__main__':
    try:
        main()
    except BaseException as error:  # the rest of the run still has to end in order
        check('scene to its end', False, f'{type(error).__name__}: {error}')
        traceback.print_exc()
    else:
        check('scene to its end', True, f'{time.monotonic() - begin:.0f} s')
    finally:
        subprocess.run(['/bin/sh', '-c', f'cat /proc/sysvipc/msg > {OUT}/queues.txt; cp -r {LOGS} {OUT}/logs; cp {DISK}/printer_data/logs/moonraker.log* {OUT}/'])
        for program in programs.values():
            if program.poll() is None:
                program.send_signal(signal.SIGKILL)
