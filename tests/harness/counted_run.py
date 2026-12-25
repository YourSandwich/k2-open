"""Run a Python tool as __main__ for a self-test that judges without a clock, with two ways a tool can run on without
end made exits of their own. An open of a path that is a FIFO, or a link to one, through open(), io.open (pathlib's)
or os.open without O_NONBLOCK exits BLOCKED before it is made, read-write too, though Linux does not wait on that one;
the STEPS-th line the interpreter executes exits OVERRUN. A good input meets neither, and the lines a run executed go
to stderr as its last 'counted_run:' line. Not seen: a wait inside C code, which executes no line (time.sleep, a
blocking read of a pipe or socket not opened through open(), one long C call such as a regex match); an open through
io.FileIO, or os.open with dir_fd (the name is checked from the working directory); a FIFO put in place between the
check and the open. Needs Python 3.12 or later, for sys.monitoring.

    python3 -I tests/harness/counted_run.py <tool.py> [arg ...]
"""
import builtins, io, os, runpy, stat, sys

STEPS = 2_000_000  # lines; the rack selftest's most per good run moves between runs: 193,264 to 193,672 seen (3.14.9)
BLOCKED, OVERRUN = 97, 98
MONITOR = sys.monitoring.PROFILER_ID
steps = 0


def stop(code, why):
    print(f'counted_run: {why}', file=sys.stderr, flush=True)
    os._exit(code)


def guard(path):
    """Stop before an open of path that can wait: path is a FIFO, or a link to one."""
    if isinstance(path, (str, bytes, os.PathLike)):
        try:
            fifo = stat.S_ISFIFO(os.stat(path).st_mode)
        except (OSError, ValueError):
            return
        if fifo:
            stop(BLOCKED, f'{os.fsdecode(path)}: a FIFO opened without O_NONBLOCK, which can wait for its other end')


def os_open(path, flags, *args, **kwargs):
    if not flags & os.O_NONBLOCK:
        guard(path)
    return real_os_open(path, flags, *args, **kwargs)


def open_(file, *args, **kwargs):
    guard(file)
    return real_open(file, *args, **kwargs)


def line(*_):
    """sys.monitoring's LINE callback, given the code object and the line number."""
    global steps
    steps += 1
    if steps >= STEPS:
        stop(OVERRUN, f'{steps} lines executed, the bound')


if len(sys.argv) < 2:
    print('usage: counted_run.py <tool.py> [arg ...]', file=sys.stderr)
    sys.exit(2)
real_os_open, real_open = os.open, builtins.open
os.open, builtins.open, io.open = os_open, open_, open_
sys.argv = sys.argv[1:]
sys.monitoring.use_tool_id(MONITOR, 'counted_run')
sys.monitoring.register_callback(MONITOR, sys.monitoring.events.LINE, line)
sys.monitoring.set_events(MONITOR, sys.monitoring.events.LINE)
try:
    runpy.run_path(sys.argv[0], run_name='__main__')
finally:
    sys.monitoring.set_events(MONITOR, 0)
    print(f'counted_run: {steps} lines of {STEPS}', file=sys.stderr, flush=True)
