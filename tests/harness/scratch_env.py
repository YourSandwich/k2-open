"""The kit's tests under a scratch home: prepare() builds the one environment the gate and the mutant runners give each
test, held() checks it, bounded() runs a mutant in a session of its own to its bound, exit_on_term() lets a TERM end a
test through its finally blocks.

usage: scratch_env.py <test script> [args]   (its exit the test's, 128 + a signal's when one ended it, 2 when the root
cannot be made or removed, 3 when a passing test started the host's ssh or scp, which the trap stopped)"""
import contextlib, os, select, shlex, shutil, signal, subprocess, sys, tempfile, threading
from pathlib import Path

INPUTS = {'K2_ROOTFS': 'k2-firmware/1.1.8.0/rootfs', 'K2_SETS': '.cache/k2-open/surface/rack_rev'}
STORE = ('K2_PODMAN_GRAPHROOT', 'K2_PODMAN_RUNROOT')
PASSED = ('PATH', 'XDG_RUNTIME_DIR')
ROOTS = {'XDG_CONFIG_HOME': '.config', 'XDG_DATA_HOME': '.local/share', 'XDG_CACHE_HOME': '.cache',
         'XDG_STATE_HOME': '.local/state'}
USAGE = 'usage: scratch_env.py <test script> [args]'
MARK = 'k2-scratch-root'  # a file at the root: held() finds the root through it
TRAP, TRAPPED = 'trap', 'trap.log'  # the dir first on a test's PATH, and the log of what reached its ssh or scp
TRAP_LOG_CAP = 64 << 10  # bytes of the trap's log read back
# the trap's ssh and scp: each start logged and stopped, so no test, mutated or not, reaches the host's own
TRAP_TOOL = """#!/bin/sh
printf '%s\\n' "$0 $*" >> {log}
echo "$0: scratch_env's trap: a test may start no ssh or scp of the host" >&2
exit 255
"""
GRACE = 10  # s a TERMed group has to end before its KILL
# bounded()'s child unblocks SIGINT, then execs the run: the mask held for the start is inherited across exec
UNMASKED = ('import os, signal, sys; signal.pthread_sigmask(signal.SIG_UNBLOCK, {signal.SIGINT}); '
            'os.execvp(sys.argv[1], sys.argv[1:])')
STORAGE = '''[storage]
driver = "overlay"
graphroot = "{}"
runroot = "{}"
[storage.options.overlay]
mountopt = "nodev"
'''  # /usr/share/containers/storage.conf's one option on this host, which a user file replaces whole


def store(base):
    """(graphroot, runroot) of the podman store base's environment uses, or None when podman gives none."""
    if all(base.get(name) for name in STORE):
        return base[STORE[0]], base[STORE[1]]
    try:
        done = subprocess.run(['podman', 'info', '--format', '{{.Store.GraphRoot}}\n{{.Store.RunRoot}}'], env=base,
                              capture_output=True, text=True, timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        return None
    found = done.stdout.split('\n')
    return (found[0], found[1]) if done.returncode == 0 and len(found) >= 2 and found[0] and found[1] else None


def prepare(root, base):
    """The environment of a test under root, an empty dir made for it; base is the caller's environment, the real one
    or itself a scratch one, whose inputs and store carry over."""
    home = root / 'home'
    env = {name: base[name] for name in PASSED if name in base}
    for name, below in INPUTS.items():
        env[name] = base.get(name) or str(Path(base.get('HOME', '/nonexistent')) / below)
    env['HOME'], env['TMPDIR'] = str(home), str(root / 'tmp')
    for name, below in ROOTS.items():
        env[name] = str(home / below)
        (home / below).mkdir(parents=True)
    (root / 'tmp').mkdir()
    (root / MARK).touch()
    (root / TRAP).mkdir()
    for name in ('ssh', 'scp'):
        (root / TRAP / name).write_text(TRAP_TOOL.format(log=shlex.quote(str(root / TRAPPED))))
        (root / TRAP / name).chmod(0o755)
    env['PATH'] = ':'.join([str(root / TRAP), *([base['PATH']] if base.get('PATH') else [])])
    found = store(base)
    if found:
        env.update(zip(STORE, found))
        (home / '.config/containers').mkdir()
        (home / '.config/containers/storage.conf').write_text(STORAGE.format(*found))
    return env


def held(environ):
    """What breaks the scratch environment: HOME is <root>/home beside the mark, every XDG root and TMPDIR under that
    root (XDG_RUNTIME_DIR alone excepted), the trap first on PATH, its ssh and scp executable. An empty list when it
    holds."""
    home = environ.get('HOME', '')
    root = Path(home).parent
    scratch = home and Path(home).name == 'home' and (root / MARK).is_file()
    faults = [] if scratch else [f'HOME {home!r} is no scratch home']
    for name in [*ROOTS, 'TMPDIR']:
        path = environ.get(name)
        if not path or not Path(path).resolve().is_relative_to(root.resolve()):
            faults.append(f'{name} {path!r} is outside {str(root)!r}')
    faults += [f'{name} {environ[name]!r} is set' for name in environ
               if name.startswith('XDG_') and name not in ROOTS and name != 'XDG_RUNTIME_DIR']
    first = environ.get('PATH', '').split(':')[0]
    if Path(first) != root / TRAP or not all((root / TRAP / name).is_file() for name in ('ssh', 'scp')):
        faults.append(f'PATH starts with {first!r}, not the trap {str(root / TRAP)!r}')
    faults += [f"the trap's {name} cannot be executed" for name in ('ssh', 'scp')
               if not os.access(root / TRAP / name, os.X_OK)]
    return faults


def trapped(root):
    """The starts the trap stopped under root, one line each, as its log holds them."""
    try:
        with open(root / TRAPPED, 'rb') as log:
            return log.read(TRAP_LOG_CAP).decode(errors='replace').splitlines()
    except FileNotFoundError:
        return []


@contextlib.contextmanager
def interrupts_held():
    """SIGINT blocked in this thread (and any thread started inside) while the block runs; one that came is raised
    after it, so a Ctrl-C cannot strand a run's group half started or half stopped."""
    old = signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGINT})
    try:
        yield
    finally:
        signal.pthread_sigmask(signal.SIG_SETMASK, old)


def ended(pid, timeout):
    """Whether pid ended within timeout s, left unreaped: its pidfd turns readable at its exit, and it stays a zombie
    until wait()."""
    fd = os.pidfd_open(pid)
    try:
        return bool(select.select([fd], [], [], timeout)[0])
    finally:
        os.close(fd)


def signalled(killpg, pgid, sig):
    try:
        killpg(pgid, sig)
    except ProcessLookupError:  # every process of the group has ended
        pass


def drained(pipe, chunks):
    for chunk in iter(lambda: pipe.read1(1 << 16), b''):
        chunks.append(chunk)


def bounded(argv, bound, spawn=None, killpg=None, exited=None):
    """(exit status, stdout) of argv in a session of its own, stderr dropped; (None, its output) past bound s. Then,
    or on an interrupt (raised after), its group gets a TERM, GRACE s, then always a KILL before its leader is reaped; a
    pipe held outside the group is left after GRACE s. spawn, killpg, exited: Popen, killpg, ended() but in a test."""
    spawn, killpg, exited = spawn or subprocess.Popen, killpg or os.killpg, exited or ended
    chunks = []
    with interrupts_held():
        proc = spawn([sys.executable, '-I', '-c', UNMASKED, *argv], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                     start_new_session=True)
        reader = threading.Thread(target=drained, args=(proc.stdout, chunks), daemon=True)
        reader.start()
    done = False
    try:
        done = exited(proc.pid, bound)
    finally:
        with interrupts_held():
            if not done:
                signalled(killpg, proc.pid, signal.SIGTERM)
                exited(proc.pid, GRACE)
            # the leader is not reaped, a zombie at worst, so its pgid cannot have been reused
            signalled(killpg, proc.pid, signal.SIGKILL)
            code = proc.wait()
            reader.join(GRACE)
    return (code if done else None), b''.join(chunks).decode(errors='replace')


def exit_on_term():
    """A selftest's first call: a TERM to it becomes SystemExit(143), so its finally blocks (a fake unit's close among
    them) run; a second TERM while they do is ignored."""
    def end(_signum, _frame):
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        raise SystemExit(128 + signal.SIGTERM)
    signal.signal(signal.SIGTERM, end)


def term_checked():
    """(whether this process's TERM handler ends it through its finally blocks, exit 143, a second TERM ignored; what
    it saw), the handler called in process with no signal sent, and put back after."""
    handler, ran, code = signal.getsignal(signal.SIGTERM), [], None
    try:
        try:
            if callable(handler):
                handler(signal.SIGTERM, None)
        finally:
            ran.append('finally')
    except SystemExit as end:
        code = end.code
    second = signal.getsignal(signal.SIGTERM)
    signal.signal(signal.SIGTERM, handler)
    return code == 128 + signal.SIGTERM and ran == ['finally'] and second == signal.SIG_IGN, f'exit {code}, {second}'


def removed(root):
    """Whether root is gone; a failure is named on stderr, so a traceback never takes the test's status's place."""
    try:
        shutil.rmtree(root)
    except OSError as error:
        print(f'scratch_env: {root} not removed: {error.strerror or error}', file=sys.stderr)
        return False
    return True


def main(args, spawn=None):
    spawn = spawn or subprocess.Popen
    if not args:
        print(USAGE, file=sys.stderr)
        return 2
    base = Path.home() / '.cache/k2-live-tests'  # not /tmp, RAM on this host
    root = child = None
    code = 2

    def forward(_signum, _frame):
        if child is None:
            raise SystemExit(128 + signal.SIGTERM)
        child.send_signal(signal.SIGTERM)

    signal.signal(signal.SIGTERM, forward)
    try:
        try:
            base.mkdir(parents=True, exist_ok=True)
            root = Path(tempfile.mkdtemp(dir=base))
        except OSError as error:
            print(f'scratch_env: {base}: {error.strerror or error}', file=sys.stderr)
            return 2
        child = spawn([sys.executable, '-I', *args], env=prepare(root, dict(os.environ)))
        status = child.wait()
        code = 128 - status if status < 0 else status
        starts = trapped(root)
        if starts:
            print(f"scratch_env: the test started the host's ssh or scp {len(starts)} times, each stopped by the trap: "
                  + '; '.join(starts[:5]), file=sys.stderr)
            code = code or 3
    finally:
        if root is not None and not removed(root):
            code = code or 2
    return code


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
