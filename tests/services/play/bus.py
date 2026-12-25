"""ubus for the scenes of ubus_call, device_query and device_manager: stock's ubusd, and stock's ubus as the client that asks and listens."""
import os
import subprocess

from stage import PATIENCE, note, until

SOCKET = '/var/run/ubus/ubus.sock'


def run(*words):
    done = subprocess.run(words, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=PATIENCE)
    return done.returncode, done.stdout, done.stderr


def ask(*words):
    status, out, err = run(*words)
    note(f'$ {" ".join(words)}\n{out}{err}= {status}')


def start(*objects):
    """Starts ubusd, then device_manager's place is free: gives a function that waits until these objects are on the bus."""
    os.makedirs(os.path.dirname(SOCKET), exist_ok=True)
    subprocess.Popen(['/sbin/ubusd'], stdin=subprocess.DEVNULL)
    until(lambda: run('/bin/ubus', 'list')[0] == 0, 'ubusd')
    return lambda: until(lambda: set(objects) <= set(run('/bin/ubus', 'list')[1].split()), 'objects')
