import configparser, functools, importlib, inspect, logging, re, sys

KLIPPY = '/usr/share/klipper/klippy'
sys.path.insert(0, KLIPPY)
import configfile, pins as stock_pins, reactor as stock_reactor

ADDR = re.compile(r' at 0x[0-9a-f]+| 0x[0-9a-f]+(?=>)')
CONFIG_METHODS = ('get', 'getint', 'getfloat', 'getboolean', 'getchoice', 'getlists', 'getlist',
                  'getintlist', 'getfloatlist', 'get_name', 'has_section', 'get_prefix_options',
                  'get_options', 'deprecate')
trace = []


def fmt(v):
    return ADDR.sub('', repr(v))


def fmt_args(args, kwargs):
    return ', '.join([*map(fmt, args), *(f'{k}={fmt(v)}' for k, v in kwargs.items())])


class Stub:
    def __init__(self, name, ret=None, rets=None, **values):
        self._name, self._ret, self._rets = name, ret, rets or {}
        vars(self).update(values)

    def __repr__(self):
        return f'<{self._name}>'

    def __getattr__(self, attr):
        if attr.startswith('__'):
            raise AttributeError(attr)
        return Stub(f'{self._name}.{attr}', self._rets.get(attr))

    def __call__(self, *args, **kwargs):
        ret = self._ret(*args, **kwargs) if self._ret else Stub(f'{self._name}()')
        trace.append(f'{self._name}({fmt_args(args, kwargs)}) -> {fmt(ret)}')
        return ret

    def __bool__(self):
        trace.append(f'bool({self._name}) -> True')
        return True

    def __eq__(self, other):
        trace.append(f'{self._name} == {fmt(other)} -> {self is other}')
        return self is other

    __hash__ = object.__hash__


class Named(float):
    def __new__(cls, value, name):
        self = super().__new__(cls, value)
        self.name = name
        return self

    def __repr__(self):
        return self.name


class TraceHandler(logging.Handler):
    def emit(self, record):
        trace.append(f'logging.{record.levelname}: {record.getMessage()}')


def make_config(name):
    real = configfile.ConfigWrapper(printer, fileconfig, {}, name)
    rets = {m: getattr(real, m) for m in CONFIG_METHODS}
    rets.update(get_printer=lambda: printer, getsection=make_config,
                get_prefix_sections=lambda prefix: [make_config(c.get_name())
                                                    for c in real.get_prefix_sections(prefix)])
    return Stub('config' if name == section else f'config[{name}]', rets=rets,
                error=configfile.ConfigWrapper.error)


def traced(init):
    @functools.wraps(init)
    def __init__(self, *args, **kwargs):
        trace.append(f'-> {init.__qualname__}({fmt_args(args, kwargs)})')
        init(self, *args, **kwargs)
        trace.append(f'<- {init.__qualname__}')
    return __init__


def attributes(obj):
    if hasattr(obj, '__dict__'):
        return vars(obj)
    return {k: getattr(obj, k) for k, v in vars(type(obj)).items() if inspect.isgetsetdescriptor(v)}


def contained(value, path=''):
    items = value.items() if isinstance(value, dict) else \
        enumerate(value) if isinstance(value, (list, tuple)) else ()
    for key, item in items:
        if type(item).__module__ in own_modules:
            yield f'{path}[{key!r}]', item
        else:
            yield from contained(item, f'{path}[{key!r}]')


def dump(obj, indent='    '):
    dumped.add(id(obj))
    for k, v in attributes(obj).items():
        print(f'{indent}{k}: {type(v).__name__} = {fmt(v)}')
        source = getattr(sys.modules.get(type(v).__module__), '__file__', None) or ''
        if source.startswith(KLIPPY) and id(v) not in dumped:
            dump(v, indent + '    ')
        for path, item in contained(v):
            print(f'{indent}    {k}{path}: {type(item).__name__} = {fmt(attributes(item))}')


mod_name, section = sys.argv[1:3]
overrides, options = {section: {}}, {'--setup': [], '--load': []}
for arg in sys.argv[3:]:
    key, value = arg.split('=', 1)
    if key in options:
        options[key].append(value)
        continue
    sec, key = key[1:].split(']', 1) if key.startswith('[') else (section, key)
    overrides.setdefault(sec, {})[key] = value
fileconfig = configparser.RawConfigParser()
fileconfig.read_dict(overrides)
mod = importlib.import_module(mod_name if '.' in mod_name else 'extras.' + mod_name)
own_modules = (mod.__name__, mod.__name__.rpartition('.')[2])
logging.getLogger().handlers = [TraceHandler()]
logging.getLogger().setLevel(logging.DEBUG)

reactor = Stub('reactor', rets={'monotonic': lambda: 1000.},
               NOW=Named(stock_reactor.SelectReactor.NOW, 'reactor.NOW'),
               NEVER=Named(stock_reactor.SelectReactor.NEVER, 'reactor.NEVER'))
# One object per name, as klippy's object table; stock pin parsing over the K2's two MCU chips.
objects = {'pins': stock_pins.PrinterPins(), 'mcu': Stub('mcu'), 'mcu nozzle_mcu': Stub('mcu nozzle_mcu')}
objects['pins'].register_chip('mcu', objects['mcu'])
objects['pins'].register_chip('nozzle_mcu', objects['mcu nozzle_mcu'])
printer = Stub('printer', rets={'get_reactor': lambda: reactor,
                                'lookup_object': lambda name, *_, **__: objects.setdefault(name, Stub(name))})
stubs = {'config': make_config(section), 'printer': printer, 'reactor': reactor}

# Sections klippy loads before this one (config file order), built by their stock loaders.
for name in options['--load']:
    objects[name] = importlib.import_module('extras.' + name).load_config(make_config(name))
# The setup replays the stock statements that must run before a class can be built.
setup_globals = {}
exec('\n'.join(options['--setup']), setup_globals)
built = {type(v): v for v in setup_globals.values()}

classes = {name: cls for name, cls in vars(mod).items()
           if inspect.isclass(cls) and cls.__module__ in own_modules
           and ('__init__' in vars(cls) or cls.__dictoffset__ == 0)}
for cls in classes.values():
    if '__init__' in vars(cls):
        cls.__init__ = traced(cls.__init__)

for name, cls in classes.items():
    print(f'== {name}')
    dumped = set()
    if '__init__' not in vars(cls):
        if cls not in built:
            print('    not driven, C-level constructor')
            continue
        obj = built[cls]
        print('    built by --setup')
    else:
        params = list(inspect.signature(cls.__init__).parameters.values())[1:]
        missing = [p.name for p in params if p.default is p.empty and p.name not in stubs]
        if missing:
            print(f'    not driven, needs {", ".join(missing)}')
            continue
        trace.clear()
        try:
            obj = cls(**{p.name: stubs[p.name] for p in params if p.default is p.empty})
        finally:
            print(*(f'    {line}' for line in trace), sep='\n')
    print('  -- attributes')
    dump(obj)
    if 'get_status' in vars(cls):
        args = [1000.] * len(inspect.signature(obj.get_status).parameters)
        trace.clear()
        status = obj.get_status(*args)
        print(f'  -- get_status({fmt_args(args, {})})')
        for line in trace:
            print(f'    {line}')
        for k, v in status.items():
            print(f'    {k}: {type(v).__name__} = {fmt(v)}')
