"""Opens pages of a display-server by touch and keeps what then stands on the panel.

usage: pages.py PROGRAM PAGE[=X,Y]...    pages_diff.sh starts it in stock's root filesystem, with stock's Python
Stock's master-server runs beside it, as on a printer whose klippy is not there. X and Y count from the page's upper left
corner, 800 x 480. The first page is what is there after the start and needs no touch: PAGE alone. A name of SCENES needs none
either: it is a state of the printer, written where master-server keeps it.
Each picture goes to /out/PAGE.raw once nothing has moved for a while.
"""
import ctypes, json, operator, os, signal, struct, subprocess, sys, time

CONFIG, LOG = '/mnt/UDISK/creality/userdata/config', '/mnt/UDISK/creality/userdata/log/master-server.log'
FOLDERS = (CONFIG, os.path.dirname(LOG), '/mnt/UDISK/creality/local_gcode/humbnail', '/mnt/UDISK/printer_data/config',
           '/mnt/UDISK/creality/userdata/delay_image/video', '/tmp/creality/original', '/usr/share/frontend/downloads', '/var/run', '/var/lock')
SETTINGS = {'device_info': {'model': 1013, 'model_str': 'F008', 'ui_direction': 3},  # a K2 Plus past its first start
            'user_info': {'language': int(os.environ.get('LANGUAGE', 1)), 'self_test_sw': 0, 'theme_mode': 1, 'server_local': 2, 'agree_privacy': 1, 'upgrade_remind': 0, 'screensaver': 0}}
PANEL, TOUCH = '/out/panel', '/out/touch'
WIDTH = 480  # of the panel: the page lies on its side, its top is the panel's right edge
READY = 'Fault code filter manager initialized'  # the last line of master-server's start
BLOCK, STATE = '/dev/shm/device_state_shm', 0x5740  # DeviceState in ShareStatePicture.h
PRINTING = {0x2c: 1,  # prints
            0xa0: 4200, 0xa4: 12, 0xa8: 80, 0x130: 754, 0x134: 1260,  # percent by 100, layer, layers, seconds so far and to go
            0xac: 21900, 0xb8: 22000, 0xd4: 5900, 0xe8: 6000}  # nozzle and its target, bed and its target, degrees by 100
SCENES = {'print': PRINTING, 'fault': {**PRINTING, 0x148: 2111, 0x14c: 2111}}  # the nozzle is too cold
STATE_CHANGED = struct.pack('<4i', 1, 22, 307, 0) + bytes(4)  # type, sender, number, length: MsgFrame.h
QUEUE = 0x01054114  # from master-server to display-server
OPENED = 40_000  # another page changes at least 79,000 of the 384,000 points, a button drawn as pressed some hundred
STILL, PATIENCE = 4, 90  # seconds without a change; seconds until a page has to stand
EV_SYN, EV_KEY, EV_ABS, BTN_TOUCH, ABS_X, ABS_Y = 0, 1, 3, 0x14a, 0x35, 0x36  # multi touch positions


def event(*events):
    with open(TOUCH, 'wb', buffering=0) as pipe:
        pipe.write(b''.join(struct.pack('<iiHHi', 0, 0, *e) for e in events + ((EV_SYN, 0, 0),)))


def touch(x, y):
    event((EV_ABS, ABS_X, WIDTH - 1 - y), (EV_ABS, ABS_Y, x), (EV_KEY, BTN_TOUCH, 1))
    time.sleep(0.3)
    event((EV_KEY, BTN_TOUCH, 0))


def show(scene, master):
    """master-server is stopped at the first scene, while it holds nothing, so that it does not write over it."""
    libc, threads = ctypes.CDLL(None, use_errno=True), ctypes.CDLL('libpthread.so.0')
    threads.sem_open.restype = ctypes.c_void_p
    lock = ctypes.c_void_p(threads.sem_open(b'/device_state_sem', 0))
    threads.sem_wait(lock)
    master.send_signal(signal.SIGSTOP)
    with open(BLOCK, 'r+b') as block:
        for offset, value in SCENES[scene].items():
            block.seek(STATE + offset)
            block.write(struct.pack('<i', value))
    threads.sem_post(lock)
    if libc.msgsnd(libc.msgget(QUEUE, 0o666), STATE_CHANGED, len(STATE_CHANGED) - 4, 0) != 0:
        sys.exit(f'{scene} not sent: errno {ctypes.get_errno()}')


def wait_for_master(program):
    end = time.monotonic() + PATIENCE
    while time.monotonic() < end:
        if program.poll() is not None:
            sys.exit(f'master-server ended with {program.returncode}')
        if os.path.exists(LOG):
            with open(LOG, errors='replace') as f:
                if READY in f.read():
                    return
        time.sleep(0.5)
    sys.exit(f'master-server has not started in {PATIENCE} s')


def panel():
    try:
        with open(PANEL, 'rb') as f:
            return f.read()
    except FileNotFoundError:
        return b''


def opened(now, before):
    return not before or sum(map(operator.ne, memoryview(now).cast('I'), memoryview(before).cast('I'))) > OPENED


def still(program, page, before):
    """The picture of another page than the one before, once it has stood for a while."""
    end = time.monotonic() + PATIENCE
    last, since = panel(), time.monotonic()
    while time.monotonic() < end:
        if program.poll() is not None:
            sys.exit(f'display-server ended with {program.returncode}')
        time.sleep(0.5)
        now = panel()
        if now != last:
            last, since = now, time.monotonic()
        elif time.monotonic() - since > STILL and any(now) and opened(now, before):
            return now
    sys.exit(f'{page}: no other page has come to rest in {PATIENCE} s')


def main(program, pages):
    for folder in FOLDERS:
        os.makedirs(folder, exist_ok=True)
    with open(f'{CONFIG}/system_config.json', 'w') as f:
        json.dump(SETTINGS, f)
    os.mkfifo(TOUCH)
    environment = {'HOME': '/root', 'PATH': '/usr/sbin:/usr/bin:/sbin:/bin'}
    with open('/out/master-server.txt', 'wb') as log:
        master = subprocess.Popen(['/usr/bin/master-server'], env=environment, stdout=log, stderr=log)
    wait_for_master(master)
    with open('/out/display-server.txt', 'wb') as log:
        display = subprocess.Popen([program], env={**environment, 'LD_PRELOAD': '/harness/panel.so'}, stdout=log, stderr=log)
    picture = b''
    for page in pages:
        name, _, place = page.partition('=')
        if place:
            touch(*map(int, place.split(',')))
        elif name in SCENES:
            show(name, master)
        picture = still(display, name, picture)
        with open(f'/out/{name}.raw', 'wb') as f:
            f.write(picture)
        print(name, 'stands', flush=True)
    display.kill()
    master.kill()


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2:])
