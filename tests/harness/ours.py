"""Run a harness probe against our reimplementation instead of the stock blob.

    tests/harness/run.sh tests/harness/ours.py [--compiled] [--also <module> ...] <probe, repo-relative> <module> [probe args ...]

In the run's throwaway overlay it puts /repo/klipper/modules/<module>.py, or with --compiled our built
/cache/cython/<module>.cpython-39.so (klipper/toolchain/cython_build.sh), in place of the stock extras/<module>.cpython-39.so,
and each --also <module> the same way, so the probe imports ours under the stock name and path. Then it runs the
probe as __main__ with <module> and the remaining arguments. The real tree is never touched. Example:

    tests/harness/run.sh tests/harness/ours.py tests/harness/surface.py serial_485_wrapper
"""
import os, re, runpy, shutil, sys

KLIPPY, REPO, CACHE = '/usr/share/klipper/klippy', '/repo', '/cache'
USAGE = 'usage: ours.py [--compiled] [--also <module> ...] <probe> <module> [probe args ...]'


def refuse(message):
    print(message, file=sys.stderr)
    sys.exit(2)


args = sys.argv[1:]
compiled = args[:1] == ['--compiled']
args = args[compiled:]
also = []
while args[:1] == ['--also'] and len(args) > 1:
    also.append(args[1])
    args = args[2:]
if len(args) < 2 or args[0].startswith('--'):
    refuse(USAGE)
probe, module, *rest = args
swaps = []
for name in dict.fromkeys((module, *also)):
    if not re.fullmatch(r'[a-z0-9_]+', name):
        refuse(f'ours.py: {name!r} is no module name (an extras name: a-z, 0-9, _)')
    stock = f'{KLIPPY}/extras/{name}.cpython-39.so'
    source = f'{CACHE}/cython/{name}.cpython-39.so' if compiled else f'{REPO}/klipper/modules/{name}.py'
    for path, what in ((stock, 'stock'), (source, 'ours')):
        if not os.path.isfile(path):
            refuse(f'ours.py: no {what} {path} to swap')
    swaps.append((stock, source))
for stock, source in swaps:
    os.remove(stock)
    shutil.copy(source, f'{KLIPPY}/extras/')
sys.argv = [f'{REPO}/{probe}', module, *rest]
runpy.run_path(sys.argv[0], run_name='__main__')
