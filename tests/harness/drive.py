"""Differential method driver: run scenarios against stock extras.<module> or our klipper/modules/<module>.py.

    tests/harness/run.sh tests/harness/drive.py <module> stock|ours <scenario file, repo-relative> [name ...]

Prints one deterministic record per scenario on stdout; diffing the stock and ours records is the
differential gate. CPU time per scenario goes to stderr, outside the record. Ours is loaded under
the stock module name so qualnames and reprs match.

A scenario file is Python, exec'd with the helpers below in scope, defining SCENARIOS: a list of
dicts with these keys:

    name     unique label, '<Class>.<method>/<case>'
    cls      module class to construct through its real __init__, with the stock module globals
             and of the scenario's scripts only init_script; parameters named config, printer and
             reactor get recording stubs (config is stock ConfigWrapper behaviour, and so are the
             sections it hands out, traced as config[<section>], or config for its own section)
    section  config section name, when cls takes config
    config   {option: value} overrides in that section
    sections {other section: {option: value}} in the same config file, for config.getsection
    args     {parameter: value} for other or overridden __init__ parameters
    globals  {module global: value} swapped in after construction, restored after the call
    state    {'dotted.attr.path': value} set on the object after construction
    call     ('dotted.method.path', (args...)[, {kwargs...}]) on the object
    files    {path: text | bytes | None} written, or removed for None, before construction; every
             path any scenario names is removed first, so no file outlives its scenario
    script   {'stub.call.name': behaviour} for calls on stubs, where behaviour is a value,
             seq(v1, v2, ...) for successive calls, raises(exc), or a callable taking the call's
             arguments; unscripted calls return a child stub named '<name>()'
    init_script  as script, but in force from construction on; script is added after construction
    timeout  seconds the scenario may run; it then runs in a forked child, killed on expiry, and the
             record is `!! timeout after N s`. Off by default; for a call that can hang in compiled
             code, which no signal interrupts

Helpers: stub(name, **attrs) a recording stub; wrap(name) as a state value wraps the current
attribute in a recording proxy that delegates unscripted calls to it; seq, raises; target() the
object under test; config(section, **options) a config stub like the constructor's; NOW, NEVER
the stock reactor constants. The file is exec'd afresh for every scenario, so stubs and lists
defined at its top level are never shared between scenarios. A config a scenario file builds
itself from configfile.ConfigWrapper (to run __init__ again) hands out untraced sections; the
init gate traces those reads. Moving such helpers to a traced config is a later cleanup that
changes their records.

The record, in order: every stub call with its arguments and result, attribute writes on stubs,
with-block entry and exit on stubs, logging (format and args kept apart), entry and exit of the
module's own methods (nesting
is indentation), then the call's return value or exception, then the attribute diff of the object
(recursing into instances of module classes), then, for a scenario with files, how each of its
paths differs from what was written. When construction raises, the record holds what the
construction traced, then `!! <Type>: <msg>`, no attribute diff, and the files part as above.
Named scenarios run in the order given.
"""
import configparser, functools, importlib, importlib.util, inspect, logging, os, re, signal, sys, time

KLIPPY = '/usr/share/klipper/klippy'
sys.path.insert(0, KLIPPY)
import configfile, reactor as stock_reactor

ADDR = re.compile(r' (?:at )?0x[0-9a-f]+(?=>)')
trace = []
depth = 0
script = {}


class DriverError(BaseException):
    """A scenario defect; BaseException so the target's own except clauses cannot swallow it."""


def fmt(v):
    return ADDR.sub('', repr(v))


def fmt_args(args, kwargs):
    return ', '.join([*map(fmt, args), *(f'{k}={fmt(v)}' for k, v in kwargs.items())])


def put(line):
    trace.append('  ' * depth + line)
    return len(trace) - 1


class Named(float):
    def __new__(cls, value, name):
        self = super().__new__(cls, value)
        self.name = name
        return self

    def __repr__(self):
        return self.name


class Stub:
    def __init__(self, name, real=None, **attrs):
        object.__setattr__(self, '_name', name)
        object.__setattr__(self, '_real', real)
        vars(self).update(attrs)

    def __repr__(self):
        return f'<{self._name}>'

    def __getattr__(self, attr):
        if attr.startswith('__'):
            raise AttributeError(attr)
        if self._real is None:
            return Stub(f'{self._name}.{attr}')
        value = getattr(self._real, attr)
        return Stub(f'{self._name}.{attr}', value) if callable(value) else value

    def __setattr__(self, attr, value):
        put(f'{self._name}.{attr} = {fmt(value)}')
        object.__setattr__(self, attr, value)

    def __call__(self, *args, **kwargs):
        global depth
        line = put(f'{self._name}({fmt_args(args, kwargs)})')
        depth += 1
        try:
            if self._name in script:
                behaviour = script[self._name]
                ret = behaviour if isinstance(behaviour, Stub) or not callable(behaviour) else behaviour(*args, **kwargs)
            elif self._real is not None:
                ret = self._real(*args, **kwargs)
            else:
                ret = None if self._name.endswith('.__exit__') else Stub(f'{self._name}()')
        except Exception as e:
            trace[line] += f' !! {type(e).__name__}: {e}'
            raise
        finally:
            depth -= 1
        trace[line] += f' -> {fmt(ret)}'
        return ret

    def __enter__(self):
        return Stub(f'{self._name}.__enter__')()

    def __exit__(self, *exc):
        return Stub(f'{self._name}.__exit__')(*exc)


class Wrap:
    def __init__(self, name):
        self.name = name


def seq(*values):
    it = iter(values)

    def next_value(*args, **kwargs):
        for v in it:
            return v(*args, **kwargs) if callable(v) and not isinstance(v, Stub) else v
        raise DriverError('seq exhausted')
    return next_value


def raises(exc):
    def throw(*args, **kwargs):
        raise exc
    return throw


class TraceHandler(logging.Handler):
    """Keeps the call's shape: format args apart from the format, a non-str message by type."""
    def emit(self, record):
        if record.args:
            text = f'{record.msg!r} % {fmt(record.args)}'
        else:
            text = record.msg if isinstance(record.msg, str) else f'{type(record.msg).__name__}: {record.msg}'
        exc = f' [{record.exc_info[0].__name__}: {record.exc_info[1]}]' if record.exc_info else ''
        put(f'logging.{record.levelname}: {text}{exc}')


def traced(fn):
    @functools.wraps(fn)
    def method(self, *args, **kwargs):
        global depth
        put(f'-> {fn.__qualname__}({fmt_args(args, kwargs)})')
        depth += 1
        try:
            ret = fn(self, *args, **kwargs)
        except BaseException as e:
            depth -= 1
            put(f'<- {fn.__qualname__} !! {type(e).__name__}: {e}')
            raise
        depth -= 1
        put(f'<- {fn.__qualname__} => {fmt(ret)}')
        return ret
    return method


def snapshot(obj, prefix='', out=None, seen=None):
    out, seen = ({}, {id(obj)}) if out is None else (out, seen)
    for k, v in vars(obj).items():
        out[prefix + k] = fmt(v)
        if type(v).__module__ == mod.__name__ and hasattr(v, '__dict__') and id(v) not in seen:
            seen.add(id(v))
            snapshot(v, f'{prefix}{k}.', out, seen)
    return out


def resolve(obj, path):
    for attr in path.split('.'):
        obj = getattr(obj, attr)
    return obj


def file_bytes(path):
    try:
        with open(path, 'rb') as f:
            return f.read()
    except FileNotFoundError:
        return None


def show(data):
    try:
        return fmt(data.decode())
    except UnicodeDecodeError:
        return fmt(data)


class TracedConfig(configfile.ConfigWrapper):
    """Stock ConfigWrapper whose getsection results, and so get_prefix_sections' (configfile.py
    120-122), are recording stubs too, named as tests/harness/init_probe.py names them."""
    def __init__(self, printer, fileconfig, access_tracking, section, top):
        super().__init__(printer, fileconfig, access_tracking, section)
        self.top = top

    def getsection(self, section):
        return Stub('config' if section == self.top else f'config[{section}]',
                    TracedConfig(self.printer, self.fileconfig, self.access_tracking, section, self.top),
                    error=configfile.ConfigWrapper.error)


def make_config(section, options, sections):
    fileconfig = configparser.RawConfigParser()
    fileconfig.read_dict({**sections, section: options})
    return Stub('config', TracedConfig(printer, fileconfig, {}, section, section),
                error=configfile.ConfigWrapper.error)


def load():
    namespace = {'stub': Stub, 'wrap': Wrap, 'seq': seq, 'raises': raises, 'target': lambda: obj,
                 'config': lambda section, **options: make_config(section, options, {}),
                 'NOW': reactor.NOW, 'NEVER': reactor.NEVER}
    exec(code, namespace)
    return namespace['SCENARIOS']


def run(s):
    global obj
    for path in FILES:
        if os.path.exists(path):
            os.remove(path)
    written = {path: data.encode() if isinstance(data, str) else data
               for path, data in s.get('files', {}).items()}
    for path, data in written.items():
        if data is not None:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(data)
    script.clear()
    script.update(DEFAULTS)
    script.update(s.get('init_script', {}))
    stubs = {'printer': printer, 'reactor': reactor}
    if 'section' in s:
        stubs['config'] = make_config(s['section'], s.get('config', {}), s.get('sections', {}))
    cls = getattr(mod, s['cls'])
    params = list(inspect.signature(cls.__init__).parameters)[1:]
    trace.clear()
    cpu = time.process_time()
    try:
        obj = cls(**{**{p: stubs[p] for p in params if p in stubs}, **s.get('args', {})})
    except DriverError:
        raise
    except Exception as e:
        report(s, list(trace), f'!! {type(e).__name__}: {e}', written, time.process_time() - cpu)
        return
    saved = {k: getattr(mod, k) for k in s.get('globals', {})}
    for k, v in s.get('globals', {}).items():
        setattr(mod, k, v)
    script.update(s.get('script', {}))
    try:
        for path, value in s.get('state', {}).items():
            owner, _, attr = path.rpartition('.')
            holder = resolve(obj, owner) if owner else obj
            setattr(holder, attr, Stub(value.name, getattr(holder, attr)) if isinstance(value, Wrap) else value)
        before = snapshot(obj)
        trace.clear()
        path, args, kwargs = (*s['call'], {})[:3]
        cpu = time.process_time()
        try:
            ret = resolve(obj, path)(*args, **kwargs)
            result = f'=> {fmt(ret)}'
        except DriverError:
            raise
        except Exception as e:
            result = f'!! {type(e).__name__}: {e}'
        cpu = time.process_time() - cpu
        lines = list(trace)  # before the snapshot, whose repr() may run a traced module __repr__
        after = snapshot(obj)
    finally:
        for k, v in saved.items():
            setattr(mod, k, v)
    report(s, lines, result, written, cpu, before, after)


def report(s, lines, result, written, cpu, before=None, after=None):
    print(f'== {s["name"]}')
    for line in lines:
        print(f'  {line}')
    print(f'  {result}')
    if after is not None:
        print('  -- attributes')
        for k in [*before, *(k for k in after if k not in before)]:
            if k not in after:
                print(f'  - {k}')
            elif k not in before:
                print(f'  + {k}: {after[k]}')
            elif before[k] != after[k]:
                print(f'  ~ {k}: {before[k]} -> {after[k]}')
    if written:
        print('  -- files')
    for path, data in written.items():
        now = file_bytes(path)
        if now is None and data is not None:
            print(f'  - {path}')
        elif now != data:
            print(f'  {"+" if data is None else "~"} {path}: {show(now)}')
    print(f'cpu\t{s["name"]}\t{cpu:.6f}', file=sys.stderr)


mod_name, impl, scenario_file, *names = sys.argv[1:]
if impl == 'stock':
    mod = importlib.import_module('extras.' + mod_name)
else:
    import extras
    spec = importlib.util.spec_from_file_location('extras.' + mod_name, f'/repo/klipper/modules/{mod_name}.py')
    mod = sys.modules[spec.name] = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
logging.getLogger().handlers = [TraceHandler()]
logging.getLogger().setLevel(logging.DEBUG)
for cls in [c for c in vars(mod).values() if inspect.isclass(c) and c.__module__ == mod.__name__]:
    for k, v in list(vars(cls).items()):
        if inspect.isroutine(v) and not isinstance(v, (staticmethod, classmethod)):
            setattr(cls, k, traced(v))

reactor = Stub('reactor', NOW=Named(stock_reactor.SelectReactor.NOW, 'NOW'),
               NEVER=Named(stock_reactor.SelectReactor.NEVER, 'NEVER'))
printer = Stub('printer')
DEFAULTS = {'printer.get_reactor': lambda: reactor, 'printer.lookup_object': lambda name, *a, **k: Stub(name)}
obj = None
code = compile(open('/repo/' + scenario_file).read(), scenario_file, 'exec')
scenarios = load()
FILES = {path for s in scenarios for path in s.get('files', {})}
index = {s['name']: i for i, s in enumerate(scenarios)}


def run_one(i):
    try:
        run(load()[i])  # a fresh exec per scenario, so no stub or list is shared between runs
    except DriverError as e:
        print(f'== {scenarios[i]["name"]}\n  !! DRIVER: {e}')
        return True
    return False


def run_bounded(i, seconds):
    sys.stdout.flush()
    sys.stderr.flush()
    pid = os.fork()
    if pid == 0:
        failed = run_one(i)
        sys.stdout.flush()
        sys.stderr.flush()
        os._exit(failed)
    deadline = time.monotonic() + seconds
    while True:
        done, status = os.waitpid(pid, os.WNOHANG)
        if done:
            return os.waitstatus_to_exitcode(status) != 0
        if time.monotonic() > deadline:
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
            print(f'== {scenarios[i]["name"]}\n  !! timeout after {seconds} s')
            return False
        time.sleep(0.05)


failed = False
for i in [index[n] for n in names] if names else range(len(scenarios)):
    failed |= run_bounded(i, scenarios[i]['timeout']) if 'timeout' in scenarios[i] else run_one(i)
sys.exit(failed)
