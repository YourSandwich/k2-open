"""serial_485_wrapper on the real stock reactor, threads and C queue, over a PTY.

    tests/harness/run.sh tests/klipper/serial_485_wrapper_pty.py serial_485_wrapper [case ...]
    tests/harness/run.sh tests/harness/ours.py tests/klipper/serial_485_wrapper_pty.py serial_485_wrapper [case ...]

A PTY stands in for the bus tty. A device thread on its master side reads every frame the C
queue writes and answers it, or not, as the case's device says, with a valid frame (CRC from
the stock msgblock_485_crc8). Per case it prints the frames on the wire, in order, then what
each request returned, by request (the two come from different threads). Timing is not printed; CPU time per case goes to stderr. The output of
stock and of ours is diffed.
"""
import configparser, importlib, os, pty, sys, threading, time

sys.path.insert(0, '/usr/share/klipper/klippy')
import configfile, reactor as reactor_mod, chelper

ffi_main, ffi_lib = chelper.get_ffi()
module = importlib.import_module('extras.' + sys.argv[1])
events, events_lock = [], threading.Lock()


def event(text):
    with events_lock:
        events.append(text)


def frame(msg):
    return bytes([0xF7, *msg, ffi_lib.msgblock_485_crc8(bytes(msg[1:]), len(msg) - 1)])


class Device(threading.Thread):
    def __init__(self, fd):
        super().__init__(daemon=True)
        self.fd, self.answer, self.seen = fd, lambda frame, n: None, {}

    def run(self):
        buf = b''
        while True:
            try:
                buf += os.read(self.fd, 4096)
            except OSError:
                return
            while len(buf) >= 3 and len(buf) >= buf[2] + 3:
                got, buf = buf[:buf[2] + 3], buf[buf[2] + 3:]
                n = self.seen[got] = self.seen.get(got, 0) + 1
                event(f'wire {got.hex(" ")}')
                reply = self.answer(got, n)
                if reply is not None:
                    os.write(self.fd, frame(reply))


def echo(addr=None, func=None):
    return lambda got, n: [got[1] if addr is None else addr, 4, 0, got[4] if func is None else func, 0x55]


def from_attempt(k, reply):
    return lambda got, n: reply(got, n) if n >= k else None


class Printer:
    def __init__(self, reactor):
        self.reactor, self.handlers = reactor, {}

    def get_reactor(self):
        return self.reactor

    def add_object(self, name, obj):
        pass

    def register_event_handler(self, name, callback):
        self.handlers[name] = callback

    def lookup_object(self, name, default=None):
        return self

    def register_command(self, *args, **kwargs):
        pass


# case: (device answer, [(data, timeout, retries_en), ...] sent from parallel greenlets)
CASES = {
    'answered': (echo(), [([1, 3, 0, 0x0a], 2.0, True)]),
    'unanswered': (lambda got, n: None, [([1, 3, 0, 0x0a], 0.3, True)]),
    'second_try': (from_attempt(2, echo()), [([2, 3, 0, 0x0b], 0.5, True)]),
    'no_retries': (lambda got, n: None, [([3, 3, 0, 0x0c], 0.3, False)]),
    'timeout_max': (lambda got, n: None, [([4, 3, 0, 0x0d], 3600, True)]),
    'two_queued': (echo(), [([5, 3, 0, 0x0a], 2.0, True), ([6, 4, 0, 0x0b, 0x01], 2.0, True)]),
    'broadcast': (echo(addr=0x01), [([0xfe, 3, 0, 0xa0], 2.0, True)]),
    'other_addr_a0': (echo(), [([0x07, 3, 0, 0xa0], 0.3, True)]),
    'wrong_reply_key': (echo(func=0x0e), [([8, 3, 0, 0x0a], 0.3, True)]),
    'burst': (echo(), [([0x10 + i, 3, 0, 0x0a], 2.0, True) for i in range(20)]),
    'shutdown_in_flight': (lambda got, n: None, [([9, 3, 0, 0x0a], 0.5, True)]),
}

master, slave = pty.openpty()
reactor = reactor_mod.Reactor()
printer = Printer(reactor)
fileconfig = configparser.RawConfigParser()
fileconfig.read_dict({'serial_485 serial485': {'serial': os.ttyname(slave), 'baud': '230400'}})
wrapper = module.Serial_485_Wrapper(configfile.ConfigWrapper(printer, fileconfig, {}, 'serial_485 serial485'))
device = Device(master)
device.start()


def request(results, i, data, timeout, retries_en):
    def run(eventtime):
        ret = wrapper.cmd_send_data_with_response(bytes(data), timeout, retries_en)
        results[i] = ret.hex(' ') if isinstance(ret, bytes) else repr(ret)
    return run


def main(eventtime):
    printer.handlers['klippy:connect']()
    for name in sys.argv[2:] or [n for n in CASES if n != 'shutdown_in_flight']:
        device.answer, device.seen = CASES[name][0], {}
        results, cpu = {}, time.process_time()
        for i, (data, timeout, retries_en) in enumerate(CASES[name][1]):
            reactor.register_callback(request(results, i, data, timeout, retries_en))
        if name == 'shutdown_in_flight':
            reactor.pause(reactor.monotonic() + 0.2)
            printer.handlers['klippy:shutdown']()
        deadline = reactor.monotonic() + 15.
        while len(results) < len(CASES[name][1]) and reactor.monotonic() < deadline:
            reactor.pause(reactor.monotonic() + 0.05)
        with events_lock:
            print(f'== {name}', *events, *(f'request {i} -> {results.get(i, "still waiting")}'
                                          for i in range(len(CASES[name][1]))), sep='\n  ', flush=True)
            events.clear()
        print(f'cpu\t{name}\t{time.process_time() - cpu:.6f}', file=sys.stderr, flush=True)
    printer.handlers['klippy:disconnect']()
    reactor.end()


reactor.register_callback(main)
reactor.run()
