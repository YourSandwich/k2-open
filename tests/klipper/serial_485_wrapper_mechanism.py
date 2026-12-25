"""Mechanism probe for klipper/deviations.md 1-7 on serial_485_wrapper.

    tests/harness/run.sh tests/klipper/serial_485_wrapper_mechanism.py serial_485_wrapper
    tests/harness/run.sh tests/harness/ours.py [--compiled] tests/klipper/serial_485_wrapper_mechanism.py serial_485_wrapper

Prints one line per entry, each driving its mechanism with inputs no real collaborator produces,
so this is a probe, not a scenario. The compiled form prints what stock prints (entry 2 with our
line numbers), the .py form differs on every line. An empty extras/os.py in the throwaway
overlay makes the import level visible.
"""
import importlib, logging, sys, traceback, types

KLIPPY = '/usr/share/klipper/klippy'
sys.path.insert(0, KLIPPY)
open(f'{KLIPPY}/extras/os.py', 'w').close()
mod = importlib.import_module('extras.' + sys.argv[1])
records = []

class Recorder(logging.Handler):
    def emit(self, record):
        records.append(record)

logging.getLogger().addHandler(Recorder())


def runtime_error_text():
    setattr(mod, 'chelper', types.SimpleNamespace(get_ffi=lambda: (1,)))
    mod.Serialhdl_485.__init__(types.SimpleNamespace(), None)

def traceback_frames():
    try:
        mod.Serial_485_Wrapper.cmd_send_data_with_response(None, b'\x01', 1)
    except IndexError as e:
        frames = traceback.extract_tb(e.__traceback__)[1:]
        return [f'{f.filename}:{f.lineno} in {f.name}' for f in frames]

def log_caller():
    mod.Serialhdl_485.handle_default(types.SimpleNamespace(warn_prefix=''), {})
    return records[-1].funcName, records[-1].lineno

def builtins_type():
    return type(vars(mod)['__builtins__']).__name__

def except_tuple():
    def refuse():
        raise OSError(2, 'no port')
    setattr(mod, 'serial', types.SimpleNamespace(
        Serial=lambda **options: types.SimpleNamespace(open=refuse), SerialException=42))
    reactor = types.SimpleNamespace(monotonic=iter([0., 1., 2., 100.]).__next__,
                                    pause=lambda waketime: None)
    mod.Serialhdl_485.connect_uart(types.SimpleNamespace(reactor=reactor, warn_prefix=''),
                                   '/dev/null', 230400)

def import_level():
    return mod.os.__name__

def keyword_self():
    mod.Serialhdl_485.disconnect(self=types.SimpleNamespace(
        serialqueue=None, serial_dev=None, send_notifications={}, pending_notifications={}))


for number, probe in enumerate((runtime_error_text, traceback_frames, log_caller, builtins_type,
                                except_tuple, import_level, keyword_self), 1):
    try:
        result = repr(probe())
    except Exception as e:
        result = f'{type(e).__name__}: {e}'
    print(f'{number} {probe.__name__}: {result}')
