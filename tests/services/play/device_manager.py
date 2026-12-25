"""The scene of device_manager: states set and asked for over ubus, a listener for its notifications, made-up USB sticks with and
without the maker's files, and its two ways to end. What would erase, restart or stop something is a stand-in."""
import re
import signal
from pathlib import Path

from bus import ask, start
from stage import Program, note, stand_in, until

OBJECTS = ('camera', 'ethernet', 'laser', 'udisk', 'usb_keyboard')
CALLS = (('ethernet', '{"plugged": 7}'), ('laser', '{"laser_plugged": 1}'), ('usb_keyboard', '{"usb_keyboard_plugged": 1}'),
         ('ethernet', '{"plugged": 0}'), ('camera', '{"type": 0, "online": 1}'), ('camera', '{"type": 5, "online": -1}'),
         ('camera', '{"online": 0}'), ('camera', '{"type": 0, "online": 0}'), ('laser', '{}'), ('laser', '{"laser_plugged": "1"}'),
         ('ethernet', '{"status": 1}'), ('usb_keyboard', '{"plugged": 1}'), ('udisk', '{"mount": 1}'), ('udisk', '{"path": "/x"}'))
STICKS = {'plain': (), 'factory': ('wipe_all', 'factory_stress_test'), 'line': ('pcba_test', 'machine_test')}
LOG = Path('/mnt/UDISK/creality/userdata/log')


def stick(name, mount):
    ask('/bin/ubus', 'call', 'udisk', 'set_state', f'{{"mount": {mount}, "path": "/mnt/{name}"}}')
    ask('/bin/ubus', 'call', 'udisk', 'status')


def log():
    """Its log without the clock and the process number, which the logger puts in front of a line."""
    lines = ''.join(path.read_text(errors='replace') for path in sorted(LOG.glob('device_manager*'))).splitlines()
    return [re.sub(r'\d\d+[-/]\d+[-/]\d+[ T_]*|\d+:\d+:\d+([.:]\d+)?|\bp?t?id[ :=]*\d+', '*', line) for line in lines]


def listen():
    """The client that hears every notification; it waits for the first one when its trace shows it so."""
    trace = Path('/tmp/listener')
    trace.unlink(missing_ok=True)
    listener = Program('/bin/ubus', 'subscribe', *OBJECTS, trace=str(trace))
    until(lambda: trace.exists() and 'epoll_wait' in trace.read_text(errors='replace'), 'listener')
    return listener


stand_in('/usr/bin/clear_sn_mac.sh', '/usr/bin/mcu_reset.sh', '/sbin/reboot', '/bin/sync', '/etc/init.d/app')
stand_in('/usr/bin/nc', then='cat >> /out/raw.commands')
LOG.mkdir(parents=True)
Path('/tmp/creality').mkdir(parents=True, exist_ok=True)
for name, files in STICKS.items():
    folder = Path('/mnt', name)
    folder.mkdir()
    for file in files:
        (folder / file).touch()
note(f'without ubusd: {Program("/usr/bin/device_manager", "-c").end()}')
listed = start(*OBJECTS)
for end in (signal.SIGTERM, signal.SIGSEGV):
    program = Program('/usr/bin/device_manager', '-s', '/var/run/ubus/ubus.sock')
    listed()
    listener = listen()
    for name in OBJECTS:
        ask('/bin/ubus', 'call', name, 'status')
    for name, state in CALLS:
        ask('/bin/ubus', 'call', name, 'set_state', state)
        ask('/bin/ubus', 'call', name, 'status')
    for name, mount in (('plain', 1), ('factory', 1), ('line', 1), ('nowhere', 0), ('plain', 0), ('line', 1), ('line', 0), ('factory', 0)):
        stick(name, mount)
    program.process.send_signal(end)
    status, text = program.end()
    note(f'{end.name}: ended with {status}, printed {text!r}')
    listener.process.terminate()
    note('heard:\n' + listener.end()[1])
for name in STICKS:
    note(f'{name}: {sorted(path.name for path in Path("/mnt", name).iterdir())}')
note('log:\n' + '\n'.join(log()))
