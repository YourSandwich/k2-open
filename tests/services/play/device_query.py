"""The scene of device_query: without ubusd, before and after device_manager is there, and what it prints for each new state."""
import signal
from pathlib import Path

from bus import ask, start
from stage import Program, note, until

QUERY = '/usr/bin/device_query'
OBJECTS = ('udisk', 'ethernet', 'camera', 'laser', 'usb_keyboard')
STATES = (('ethernet', '{"plugged": 1}'), ('laser', '{"laser_plugged": 1}'), ('usb_keyboard', '{"usb_keyboard_plugged": 1}'),
          ('camera', '{"type": 0, "online": 1}'), ('udisk', '{"mount": 1, "path": "/mnt/none"}'), ('udisk', '{"mount": 0, "path": "/mnt/none"}'))


def watch(what, *states):
    """Its lines: one for each of the five, then one for each state that is set while it listens."""
    program = Program(QUERY, '-s', '/var/run/ubus/ubus.sock')
    until(lambda: program.text.count(b'\n') >= len(OBJECTS), what)
    for count, (name, state) in enumerate(states, len(OBJECTS) + 1):
        ask('/bin/ubus', 'call', name, 'set_state', state)
        until(lambda: program.text.count(b'\n') >= count, f'{name} {state}')
    program.process.send_signal(signal.SIGTERM)
    status, text = program.end()
    note(f'{what}:\n{text}= {status}')


Path('/mnt/UDISK/creality/userdata/log').mkdir(parents=True)
for words in ((), ('-x',), ('-s', '/no/such')):
    status, text = Program(QUERY, *words).end()
    note(f'without ubusd, {words}:\n{text}= {status}')
listed = start(*OBJECTS)
watch('nobody there')
Program('/usr/bin/device_manager', trace=None)
listed()
watch('all there', *STATES)
