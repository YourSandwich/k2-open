import enum, importlib, inspect, sys

sys.path.insert(0, '/usr/share/klipper/klippy')
mod = importlib.import_module(sys.argv[1] if '.' in sys.argv[1] else 'extras.' + sys.argv[1])
# Cython cdef classes carry the compile-time module name (mymodule.mymovie -> mymovie).
own_modules = (mod.__name__, mod.__name__.rpartition('.')[2])


def sig(f):
    try:
        return str(inspect.signature(f))
    except (TypeError, ValueError):
        return '(?)'


def own(obj, qualname):
    return inspect.isclass(obj) and obj.__module__ in own_modules and obj.__qualname__ == qualname


def show_class(cls, indent):
    print(f'{indent}class {cls.__name__}({", ".join(b.__name__ for b in cls.__bases__)})')
    indent += '    '
    if issubclass(cls, enum.Enum):
        for k, member in cls.__members__.items():
            print(f'{indent}{k} = {member.value!r}')
        return
    for k, v in vars(cls).items():
        if own(v, f'{cls.__qualname__}.{k}'):
            show_class(v, indent)
        elif inspect.isroutine(v):
            if isinstance(v, (staticmethod, classmethod)):
                print(f'{indent}@{type(v).__name__}')
            print(f'{indent}def {k}{sig(getattr(cls, k))}')
        elif not k.startswith('__'):
            print(f'{indent}{k} = {v!r}')


for name, obj in vars(mod).items():
    if inspect.ismodule(obj):
        print(f'import {obj.__name__} as {name}')
    elif own(obj, name):
        show_class(obj, '')
    elif inspect.isroutine(obj):
        print(f'def {name}{sig(obj)}  # from {getattr(obj, "__module__", "?")}')
    elif not name.startswith('__'):
        print(f'{name} = {obj!r}')
