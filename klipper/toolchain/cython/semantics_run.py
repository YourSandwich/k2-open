"""Run klipper/toolchain/cython/semantics.py on the stock interpreter, compiled or as plain source.

    klipper/toolchain/cython_build.sh klipper/toolchain/cython/semantics.py
    tests/harness/run.sh klipper/toolchain/cython/semantics_run.py compiled|source

Puts the module in the throwaway overlay's extras/ (the build from /cache/cython, or the
source), next to an empty extras/shadowmod.py and a top-level shadowmod.py so the import level
shows, then calls every probe function and prints its result or its exception.
"""
import importlib, inspect, io, shutil, sys

KLIPPY = '/usr/share/klipper/klippy'
sys.path.insert(0, KLIPPY)
if sys.argv[1] == 'compiled':
    shutil.copy('/cache/cython/semantics.cpython-39.so', f'{KLIPPY}/extras/')
else:
    shutil.copy('/repo/klipper/toolchain/cython/semantics.py', f'{KLIPPY}/extras/')
for path in (f'{KLIPPY}/extras/shadowmod.py', f'{KLIPPY}/shadowmod.py'):
    open(path, 'w').close()
mod = importlib.import_module('extras.semantics')
for name, fn in vars(mod).items():
    if inspect.isroutine(fn) and getattr(fn, '__module__', None) == mod.__name__ and name[0] != '_':
        try:
            result = repr(fn(io.StringIO()) if name == 'print_call' else fn())
        except Exception as e:
            result = f'{type(e).__name__}: {e}'
        print(f'{name}: {result}')
