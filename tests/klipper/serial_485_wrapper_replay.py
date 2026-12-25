"""serial_485_wrapper replaying recorded stock boots' bus traffic (tests/klipper/serial_485_wrapper_replay.json) on the real
stock reactor, threads and C queue over a PTY: per item its wire frames, log lines, c_helper's lines sorted and returns,
no timing; CPU time per item to stderr. tests/harness/bus_replay_check.py holds the output; the rules are in docs/building.md.
    tests/harness/run.sh tests/klipper/serial_485_wrapper_replay.py serial_485_wrapper [name ...]
    tests/harness/run.sh tests/harness/ours.py [--compiled] tests/klipper/serial_485_wrapper_replay.py serial_485_wrapper [name ...]
"""
import configparser, heapq, importlib, itertools, json, logging, os, pty, sys, threading, time

sys.path.insert(0, '/usr/share/klipper/klippy')
import configfile, reactor as reactor_mod

CORPUS = '/repo/tests/klipper/serial_485_wrapper_replay.json'
SETTLE = 0.2  # s after an item's last request and last device read, so nothing of it reaches the next item
module = importlib.import_module('extras.' + sys.argv[1])


class Bus(threading.Thread):
    """The PTY's master side: reads klippy's frames, and schedules each try's device reads at their offsets."""
    def __init__(self, fd):
        super().__init__(daemon=True)
        self.fd, self.cond, self.order = fd, threading.Condition(), itertools.count()
        self.tries, self.next, self.wire, self.due = [], 0, [], []
        threading.Thread(target=self.write_reads, daemon=True).start()

    def expect(self, tries):
        with self.cond:
            self.tries, self.next, self.wire = tries, 0, []

    def idle(self):
        with self.cond:
            return not self.due

    def run(self):
        buf = b''
        while True:
            try:
                buf += os.read(self.fd, 4096)
            except OSError:
                return
            while len(buf) >= 3 and len(buf) >= buf[2] + 3:
                frame, buf = buf[:buf[2] + 3], buf[buf[2] + 3:]
                now = time.monotonic()
                with self.cond:
                    self.wire.append(frame.hex())
                    for offset, data in self.tries[self.next] if self.next < len(self.tries) else ():
                        heapq.heappush(self.due, (now + offset, next(self.order), bytes.fromhex(data)))
                    self.next += 1
                    self.cond.notify()

    def write_reads(self):
        while True:
            with self.cond:
                while not self.due or self.due[0][0] > time.monotonic():
                    self.cond.wait(max(0.0, self.due[0][0] - time.monotonic()) if self.due else None)
                data = heapq.heappop(self.due)[2]
            os.write(self.fd, data)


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


class Capture(logging.Handler):
    """The log lines while an item replays, as klippy.log would hold their level and text, c_helper's apart."""
    def __init__(self):
        super().__init__()
        self.on, self.lines, self.chelper = False, [], []

    def emit(self, record):
        if self.on:
            into = self.chelper if record.funcName == 'logging_callback' else self.lines
            into.append(f'{record.levelname} {record.getMessage()}')


with open(CORPUS) as f:
    corpus = json.load(f)
if corpus['format'] != 'bus-replay-corpus 1':
    raise ValueError(f"{CORPUS}: format {corpus['format']!r}")
items = {**{r['run']: r['requests'] for r in corpus['runs']}, **{m['name']: m['requests'] for m in corpus['mutants']}}
capture = Capture()
logging.getLogger().addHandler(capture)
logging.getLogger().setLevel(logging.INFO)
master, slave = pty.openpty()
reactor = reactor_mod.Reactor()
printer = Printer(reactor)
fileconfig = configparser.RawConfigParser()
fileconfig.read_dict({'serial_485 serial485': {'serial': os.ttyname(slave), 'baud': '230400'}})  # the runs' baud
wrapper = module.Serial_485_Wrapper(configfile.ConfigWrapper(printer, fileconfig, {}, 'serial_485 serial485'))
bus = Bus(master)
bus.start()


def main(eventtime):
    printer.handlers['klippy:connect']()
    for name in sys.argv[2:] or list(items):
        requests, returns, cpu = items[name], [], time.process_time()
        bus.expect([reads for q in requests for reads in q['reads']])
        capture.lines, capture.chelper, capture.on = [], [], True
        for q in requests:
            ret = wrapper.cmd_send_data_with_response(bytes.fromhex(q['data']), q['timeout'], q['retries_en'])
            returns.append('None' if ret is None else bytes(ret).hex())
        while not bus.idle():
            reactor.pause(reactor.monotonic() + 0.05)
        reactor.pause(reactor.monotonic() + SETTLE)
        capture.on = False
        with bus.cond:
            wire = list(bus.wire)
        print(f'== {name}', *(f'wire {w}' for w in wire), *(f'log {x}' for x in capture.lines),
              *(f'chelper {x}' for x in sorted(capture.chelper)), *(f'return {k} {r}' for k, r in enumerate(returns)),
              sep='\n  ', flush=True)
        print(f'cpu\t{name}\t{time.process_time() - cpu:.6f}', file=sys.stderr, flush=True)
    printer.handlers['klippy:disconnect']()
    reactor.end()


reactor.register_callback(main)
reactor.run()
