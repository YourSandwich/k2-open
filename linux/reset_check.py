"""A factory reset, asked for as Creality's screen does it, inside the image of linux/build.sh --services: does the next start still
find the screen's font and a configuration for Klipper and Moonraker? Prints ok or FAIL per claim, exit 1 when one fails.

usage: podman run --rm --network none -v "$PWD/linux/reset_check.py":/reset_check.py:ro "$(cat WORK/image)" python3 /reset_check.py
"""
import ctypes
import os
import struct
import subprocess
import sys
import time

CREALITY, DATA = '/mnt/UDISK/creality', '/mnt/UDISK/printer_data'
CONFIG, LOG, KLIPPY = f'{DATA}/config', f'{CREALITY}/userdata/log/master-server.log', f'{DATA}/logs/klippy.log'
FONT = '/etc/sysConfig/defData/SourceHanSansCN-Normal.otf'
READY = 'Fault code filter manager initialized'  # the last line of master-server's start
CONTROLLER, SCREEN, RESET = 0x010540f0, 18, 6514  # queue, sender and number: Controller.c, MsgFrame.h
EVERYTHING = b'\x10\x0f'  # MutableTypeData with int_v = 15
failed = []


def claim(name, good, seen=''):
    print('ok  ' if good else 'FAIL', name, '' if good else seen, flush=True)
    if not good:
        failed.append(name)


def text(path):
    try:
        with open(path, errors='replace') as file:
            return file.read()
    except FileNotFoundError:
        return ''


def until(ask, limit=60):
    end = time.monotonic() + limit
    while not (seen := ask()) and time.monotonic() < end:
        time.sleep(0.3)
    return seen


def console(name):
    return open(f'/tmp/{name}.console', 'wb')


def main():
    old_place, print_file, before = f'{CREALITY}/font', f'{DATA}/gcodes/mine.gcode', set(os.listdir(CONFIG))
    os.makedirs(old_place)
    with open(print_file, 'w'), console('master-server') as log:
        master = subprocess.Popen(['/usr/lib/k2/master-server'], stdout=log, stderr=log)
    claim('master-server starts', until(lambda: READY in text(LOG)), text('/tmp/master-server.console')[-300:])
    libc = ctypes.CDLL(None, use_errno=True)
    order = struct.pack('<4i', 1, SCREEN, RESET, len(EVERYTHING)) + EVERYTHING + bytes(4)
    claim('it takes the order', libc.msgsnd(libc.msgget(CONTROLLER, 0o666), order, len(order) - 4, 0) == 0, os.strerror(ctypes.get_errno()))
    claim('the reset empties the configuration', until(lambda: not os.listdir(CONFIG)), os.listdir(CONFIG))
    time.sleep(3)
    claim(f'it deletes what else lies in {CREALITY}', not os.path.exists(old_place), os.listdir(CREALITY))
    claim('it leaves the print files', os.path.exists(print_file))
    claim("the screen's font is still there", os.access(FONT, os.R_OK), os.path.realpath(FONT))
    master.kill()
    for name in ('klippy', 'moonraker'):  # neither ends by itself
        with console(name) as log:
            subprocess.run(['timeout', '15', f'/usr/lib/k2/{name}'], stdout=log, stderr=log, check=False)
    missing = sorted(before - set(os.listdir(CONFIG)))
    claim('the start scripts put the configuration back', not missing, missing)
    claim('Klipper reads it', 'serial = /dev/ttyS2' in text(KLIPPY), text(KLIPPY)[-300:])
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
