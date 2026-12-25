"""Run stock klippy.py as `python klippy.py ...` would, adding get_status snapshots and SIGTERM as a requested exit.
With .py swaps, a log record's caller is the one a compiled run logs.

usage: launch.py /usr/share/klipper/klippy/klippy.py <klippy args>
"""
import importlib.abc, importlib.util, io, json, logging, os, re, runpy, signal, sys, traceback

ADDR = re.compile(r' at 0x[0-9a-f]+')
taken = 0


def encode(value):
    return json.dumps(value, sort_keys=True, default=lambda v: ADDR.sub('', repr(v)))


def snapshot(printer, label, eventtime):
    global taken
    status = {}
    for name, obj in printer.lookup_objects():
        if hasattr(obj, 'get_status'):
            try:
                status[name] = json.loads(encode(obj.get_status(eventtime)))
            except Exception as e:
                status[name] = {'__error__': ADDR.sub('', repr(e))}
    taken += 1
    with open(f'/out/status-{taken}-{label}.json', 'w') as f:
        json.dump(status, f, indent=1, sort_keys=True)


def add_snapshots(add_early_printer_objects):
    def wrapper(printer):
        add_early_printer_objects(printer)
        reactor = printer.get_reactor()
        # deferred: runs when the ready handlers finish or one of them pauses, before the first gcode is read
        printer.register_event_handler('klippy:ready', lambda: reactor.register_callback(
            lambda eventtime: snapshot(printer, 'ready', eventtime)))
        printer.register_event_handler('klippy:disconnect',
                                       lambda: snapshot(printer, 'disconnect', reactor.monotonic()))
        # SIGTERM, the API window's end or a stopped container (entry.sh), is made a requested exit, so klippy still
        # disconnects and its log is complete
        signal.signal(signal.SIGTERM, lambda *_: reactor.register_async_callback(
            lambda eventtime: printer.request_exit('exit')))
    return wrapper


class GcodeHook(importlib.abc.MetaPathFinder):
    """Wraps gcode.add_early_printer_objects once klippy itself imports gcode, keeping stock import order."""

    def find_spec(self, name, path, target=None):
        if name != 'gcode':
            return None
        sys.meta_path.remove(self)
        spec = importlib.util.find_spec(name)
        exec_module = spec.loader.exec_module

        def exec_and_wrap(module):
            exec_module(module)
            module.add_early_printer_objects = add_snapshots(module.add_early_printer_objects)
        spec.loader.exec_module = exec_and_wrap
        return spec


def swapped_files(record):
    """The installed path of each .py swap entry.sh recorded ('<name>.py replaces <dir>/<name>.cpython-39.so'), and
    its realpath."""
    files = set()
    if os.path.exists(record):
        with open(record) as f:
            for line in f:
                name, _, stock = line.rstrip('\n').partition(' replaces ')
                if name.endswith('.py'):
                    path = os.path.join(os.path.dirname(stock), name)
                    files |= {os.path.normcase(path), os.path.normcase(os.path.realpath(path))}
    return files


def caller_finder(skipped):
    """Python 3.9.12's Logger.findCaller (the rootfs's logging .pyc, read with dis) that also skips the frames of the
    skipped files: their stock form is Cython, which pushes no frames, so stock's caller is the frame below them."""
    def find_caller(self, stack_info=False, stacklevel=1):
        f = logging.currentframe()
        if f is not None:
            f = f.f_back
        orig_f = f
        while f and stacklevel > 1:
            f = f.f_back
            stacklevel -= 1
        if not f:
            f = orig_f
        rv = '(unknown file)', 0, '(unknown function)', None
        while hasattr(f, 'f_code'):
            co = f.f_code
            filename = os.path.normcase(co.co_filename)
            if filename == logging._srcfile or filename in skipped:
                f = f.f_back
                continue
            sinfo = None
            if stack_info:
                sio = io.StringIO()
                sio.write('Stack (most recent call last):\n')
                traceback.print_stack(f, file=sio)
                sinfo = sio.getvalue()
                if sinfo[-1] == '\n':
                    sinfo = sinfo[:-1]
                sio.close()
            rv = (co.co_filename, f.f_lineno, co.co_name, sinfo)
            break
        return rv
    return find_caller


if __name__ == '__main__':
    klippy = sys.argv[1]
    sys.argv = sys.argv[1:]
    sys.path[0] = os.path.dirname(os.path.realpath(klippy))
    skipped = swapped_files('/out/swaps.txt')
    if skipped:
        logging.Logger.findCaller = caller_finder(skipped)
    sys.meta_path.insert(0, GcodeHook())
    runpy.run_path(klippy, run_name='__main__')
