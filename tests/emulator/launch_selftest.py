"""Self-test for launch.py's caller_finder, with the rootfs's own Python, whose logging it copies:

usage: podman run --rm --network none -v "$PWD/tests/emulator":/harness:ro --rootfs <rootfs>:O \
           /usr/share/klippy-env/bin/python /harness/launch_selftest.py
"""
import logging, logging.handlers, os, queue, sys, tempfile, threading

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from launch import caller_finder, swapped_files

SOURCES = {
    'swap_a': '''import logging, threading
import helper, swap_b
def direct():
    logging.info('direct')
def genexpr():
    list(logging.info('genexpr') for _ in range(1))
def via_lambda():
    (lambda: logging.info('lambda'))()
def closure():
    def inner():
        logging.info('closure')
    inner()
def chain():
    swap_b.log()
def to_helper():
    helper.log()
def in_thread():
    worker = threading.Thread(target=direct)
    worker.start()
    worker.join()
''',
    'swap_b': "import logging\ndef log():\n    logging.info('chain')\n",
    'helper': "import logging\ndef log():\n    logging.info('helper')\n",
}


class Capture(logging.Handler):
    def __init__(self):
        super().__init__()
        self.records = []

    def emit(self, record):
        self.records.append(record)


def call(fn):
    return fn()


def probe(**kwargs):
    logging.info('probe', **kwargs)


tmp = tempfile.mkdtemp()
for name, source in SOURCES.items():
    with open(os.path.join(tmp, name + '.py'), 'w') as f:
        f.write(source)
with open(os.path.join(tmp, 'swaps.txt'), 'w') as f:
    f.write(''.join(f'{name}.py replaces {tmp}/{name}.cpython-39.so\n' for name in ('swap_a', 'swap_b')))
sys.path.insert(0, tmp)
import swap_a

capture = Capture()
logging.getLogger().addHandler(capture)
logging.getLogger().setLevel(logging.INFO)
original = logging.Logger.findCaller
replacement = caller_finder(swapped_files(os.path.join(tmp, 'swaps.txt')))
CALL = ('launch_selftest', 'call', call.__code__.co_firstlineno + 1)
cases = []


def last():
    record = capture.records[-1]
    return record.module, record.funcName, record.lineno


def check(name, got, want):
    cases.append(got == want)
    print(f'{"ok  " if got == want else "FAIL"} {name}' + ('' if got == want else f': got {got}, want {want}'))


logging.Logger.findCaller = replacement
for fn in (swap_a.direct, swap_a.genexpr, swap_a.via_lambda, swap_a.closure, swap_a.chain):
    call(fn)
    check(f'{fn.__name__}: the frame below the skipped files', last(), CALL)
call(swap_a.to_helper)
check('a stock helper called from a skipped file keeps its own frame', last(), ('helper', 'log', 3))
call(swap_a.in_thread)
module, func, line = last()
check("a skipped thread target reports threading's run", (module, func, line > threading.Thread.run.__code__.co_firstlineno),
      ('threading', 'run', True))
listener_records = queue.Queue()
logging.getLogger().removeHandler(capture)
logging.getLogger().addHandler(logging.handlers.QueueHandler(listener_records))
listener = logging.handlers.QueueListener(listener_records, capture)
listener.start()
call(swap_a.direct)
listener.stop()
check("through a queue handler, the calling thread's caller", last(), CALL)
for name, kwargs in (('no skipped frame', {}), ('stacklevel 2', {'stacklevel': 2}), ('stack_info', {'stack_info': True})):
    seen = []
    for finder in (original, replacement):
        logging.Logger.findCaller = finder
        probe(**kwargs)
        seen.append(last() + (capture.records[-1].stack_info,))
    check(f'{name}: as stock findCaller', seen[1], seen[0])
logging.Logger.findCaller = original
print(f'{sum(cases)}/{len(cases)} passed')
sys.exit(not all(cases))
