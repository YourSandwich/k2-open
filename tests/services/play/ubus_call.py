"""The scene of ubus_call: its calls to stock's device_manager, right and wrong ones, with what it prints and returns."""
from stage import Program, note
from bus import start

CALLS = ('', '-x', '-s', 'udisk', 'udisk set_state 1', 'udisk status a b', '-S udisk status a b', 'udisk set_state 1 /mnt/a',
         'udisk set_state 1 /mnt/b more', 'udisk set_state 1 /mnt/c', '-S udisk status a b', 'udisk set_state x /mnt/a', 'udisk set_state 0 /mnt/none',
         '-S udisk status a b', 'udisk no_such a b', '-S udisk no_such a b', 'nobody set_state 1 /mnt/a', 'laser set_state 1 /mnt/a',
         '-s /no/such udisk status a b', '-S -s /no/such udisk status a b')

listed = start('udisk')
Program('/usr/bin/device_manager', trace=None)
listed()
for call in CALLS:
    status, text = Program('/usr/bin/ubus_call', *call.split()).end()
    note(f'$ ubus_call {call}\n{text}= {status}')
