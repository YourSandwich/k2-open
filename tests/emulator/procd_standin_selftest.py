"""Self-test for procd_standin.py on the host, its state and log in a temporary directory (K2_PROCD_STATE,
K2_PROCD_LOG): list, register, set (a start, a running instance kept, the instance's environment and pidfile, a command
that does not start), delete (TERM, KILL after 5 s for an instance that ignores TERM, a zombie as ended), the instance's
parent reaping it, the caller in the log, and what it refuses (another service, another method, bad JSON, no method).
Then each mutant: a copy of the stand-in with one rule taken out must fail the check named for the rule, read from
that check's own line when this test runs on the copy ('ok   mutant ...' lines). Every process it starts is ended by
its pid before it returns.

usage: python3 -I tests/emulator/procd_standin_selftest.py
       (--tool <copy>: the checks alone, on that copy of the stand-in; the mutant runs use it)
"""
import json, os, signal, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ORIGINAL = HERE / 'procd_standin.py'
TOOL = Path(sys.argv[2]) if sys.argv[1:2] == ['--tool'] and len(sys.argv) == 3 else ORIGINAL
CAP = 120  # s: ends a hang only; checks look at what happened, never at how long it took
failed = 0
started = []  # pids this test started or the stand-in started for it, ended at the end


def check(name, ok, detail=''):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}' + (f': {detail}' if detail and not ok else ''))


def call(root, *args, seed='3'):
    """(exit status, stdout, stderr) of one stand-in call; a call that hangs past CAP gives status None."""
    env = {'PATH': os.environ['PATH'], 'K2_PROCD_STATE': str(root / 'state'), 'K2_PROCD_LOG': str(root / 'procd.log'),
           'PYTHONHASHSEED': seed}
    try:
        done = subprocess.run([sys.executable, '-I', str(TOOL), *args], capture_output=True, text=True, env=env,
                              timeout=CAP)
    except subprocess.TimeoutExpired:
        return None, '', f'hung past {CAP} s'
    return done.returncode, done.stdout, done.stderr


def wait_for(condition):
    """Whether condition came to hold: polled until it does, CAP only ending a hang. No check reads how long it took,
    so a loaded host changes nothing but the wait."""
    deadline = time.monotonic() + CAP
    while not condition():
        if time.monotonic() > deadline:
            return False
        time.sleep(0.05)
    return True


def listed(root):
    status, out, _ = call(root, 'list')
    try:
        return status, json.loads(out)
    except ValueError:
        return status, out


def pid_of(services):
    try:
        return services['klipper']['instances']['instance1']['pid']
    except (KeyError, TypeError):
        return None


def zombie_or_gone(pid):
    try:
        with open(f'/proc/{pid}/stat') as f:
            return f.read().rsplit(')', 1)[1].split()[0] == 'Z'
    except OSError:
        return True


def message(root, command, name='klipper'):
    return json.dumps({'name': name, 'script': '/etc/init.d/' + name, 'instances': {'instance1': {
        'command': command, 'env': {'HOME': str(root)}, 'pidfile': str(root / 'klippy.pid')}}})


def log_text(root):
    return (root / 'procd.log').read_text() if (root / 'procd.log').exists() else ''


def main(root):
    status, services = listed(root)
    check('list with nothing registered: an empty object', status == 0 and services == {}, services)

    first = subprocess.Popen(['sleep', '60'])
    started.append(first.pid)
    (root / 'klippy.pid').write_text(f'{first.pid}\n')
    status, _, _ = call(root, 'register', 'klipper', str(first.pid), str(root / 'klippy.pid'))
    status2, services = listed(root)
    check("register, then list: the registered pid as klipper's instance",
          status == 0 and status2 == 0 and pid_of(services) == first.pid, services)

    status, _, _ = call(root, 'set', message(root, ['sleep', '60']))
    _, services = listed(root)
    check('set while the instance runs: kept, no second start',
          status == 0 and pid_of(services) == first.pid and 'runs, kept' in log_text(root), services)

    status, _, _ = call(root, 'delete', json.dumps({'name': 'klipper'}))
    wait_for(lambda: first.poll() is not None)  # its end, by whichever signal; the check reads which
    check('delete: TERM ends it, logged with its caller',
          status == 0 and first.returncode == -signal.SIGTERM
          and f'delete klipper: pid {first.pid} ended by TERM; caller ' in log_text(root)
          and 'procd_standin_selftest.py' in log_text(root), log_text(root)[-400:])
    check("an ended instance's pidfile goes, as procd's does", not (root / 'klippy.pid').exists())

    env_out = root / 'env.out'
    command = ['sh', '-c', f'echo "$HOME $TZ $PYTHONHASHSEED" > {env_out}; exec sleep 60']
    status, _, _ = call(root, 'set', message(root, command))
    _, services = listed(root)
    pid = pid_of(services)
    if pid:
        started.append(pid)
    wait_for(lambda: env_out.exists() and env_out.read_text().endswith('\n'))  # the instance writes it as it starts
    pidfile = (root / 'klippy.pid').read_text().strip() if (root / 'klippy.pid').exists() else ''
    check('set after it ended: started, its pidfile written, list shows it',
          status == 0 and pid is not None and pidfile == str(pid)
          and f'set klipper: started pid {pid}' in log_text(root),
          f'{status} {services} pidfile {pidfile!r}')
    check("the instance's environment: its own HOME, TZ=UTC, the registered PYTHONHASHSEED",
          env_out.exists() and env_out.read_text() == f'{root} UTC 3\n',
          env_out.read_text() if env_out.exists() else '')

    status, _, _ = call(root, 'delete', json.dumps({'name': 'klipper'}))
    wait_for(lambda: f'klipper: pid {pid} exited ' in log_text(root))  # its parent logs the exit once it has reaped it
    check("the instance's parent reaps it and logs how it ended",
          status == 0 and f'klipper: pid {pid} exited -15' in log_text(root) and zombie_or_gone(pid),
          log_text(root)[-300:])
    check("its parent removes its pidfile too", not (root / 'klippy.pid').exists())

    status, _, _ = call(root, 'set', message(root, ['sh', '-c', "trap '' TERM; exec sleep 60"]))
    _, services = listed(root)
    stubborn = pid_of(services)
    if stubborn:
        started.append(stubborn)
    status, _, _ = call(root, 'delete', json.dumps({'name': 'klipper'}))
    check('an instance that ignores TERM: KILL after 5 s',
          status == 0 and f'pid {stubborn} ended by TERM, KILL after 5 s' in log_text(root), log_text(root)[-300:])

    dead = subprocess.Popen(['true'])
    wait_for(lambda: zombie_or_gone(dead.pid))  # a zombie of this test until the wait below
    call(root, 'register', 'klipper', str(dead.pid))
    status, _, _ = call(root, 'delete', json.dumps({'name': 'klipper'}))
    dead.wait()
    check('delete of a zombie: it has ended, nothing to stop',
          status == 0 and 'delete klipper: nothing runs' in log_text(root).splitlines()[-1], log_text(root)[-200:])

    before = log_text(root)
    status, _, err = call(root, 'set', message(root, ['sleep', '60'], name='klipper_mcu'))
    _, services = listed(root)
    check('another service: "Command failed: Not found", exit 4, nothing started',
          status == 4 and 'Command failed: Not found' in err and pid_of(services) is None
          and 'set klipper_mcu' not in log_text(root)[len(before):], f'{status} {err!r}')
    status, _, err = call(root, 'signal', json.dumps({'name': 'klipper'}))
    check('another method: Not found, exit 4', status == 4 and 'Not found' in err, f'{status} {err!r}')
    status, _, err = call(root, 'set', 'not json')
    check('bad JSON: exit 2', status == 2 and 'Failed to parse message data' in err, f'{status} {err!r}')
    status, _, err = call(root, 'set', '[1]')
    check('JSON that is not an object: exit 2', status == 2 and 'Failed to parse message data' in err,
          f'{status} {err!r}')
    status, _, err = call(root)
    check('no method: exit 2 with the usage', status == 2 and 'usage:' in err, f'{status} {err!r}')
    status, _, err = call(root, 'set', message(root, [str(root / 'no-such-program')]))
    wait_for(lambda: 'no start' in log_text(root) or ' exited 127' in log_text(root))  # its parent logs it
    check('a command that does not start: set returns 0 as procd does, the failure in the log',
          status == 0 and ('no start' in log_text(root) or ' exited 127' in log_text(root)), f'{status} {err!r}')


# (the rule, its text in the stand-in, the text with the rule taken out, the check that must then fail)
MUTANTS = [
    ('TERM before KILL', 'os.kill(pid, signal.SIGTERM)', 'os.kill(pid, signal.SIGKILL)',
     'delete: TERM ends it, logged with its caller'),
    ('only klipper is served', "SERVED = ('klipper',)", "SERVED = ('klipper', 'klipper_mcu')",
     'another service: "Command failed: Not found", exit 4, nothing started'),
    ('a zombie has ended', "return f.read().rsplit(')', 1)[1].split()[0] == 'Z'",
     "return f.read().rsplit(')', 1)[1].split()[0] == 'X'", 'delete of a zombie: it has ended, nothing to stop'),
    ('procd writes the pidfile', "        with open(pidfile, 'w') as f:\n            f.write(f'{proc.pid}\\n')\n",
     '        pass\n', 'set after it ended: started, its pidfile written, list shows it'),
    ('a running instance is kept', "    if alive:\n        log(f'set {service}",
     "    if False:\n        log(f'set {service}", 'set while the instance runs: kept, no second start'),
    ('Not found is exit 4', 'NOT_FOUND = 4  #', 'NOT_FOUND = 1  #',
     'another service: "Command failed: Not found", exit 4, nothing started'),
    ("the instance's parent reaps it",
     "    status = proc.wait()\n    remove_pidfile(pidfile, proc.pid)\n"
     "    log(f'{service}: pid {proc.pid} exited {status}')",
     '    pass', "the instance's parent reaps it and logs how it ended"),
    ('list reports the pid', "'running': True, 'pid': alive['pid']", "'running': True, 'id': alive['pid']",
     "register, then list: the registered pid as klipper's instance"),
    ('the caller is logged', "    return ' < '.join(chain) or '?'", "    return '?'",
     'delete: TERM ends it, logged with its caller'),
    ("the harness's seed reaches the instance", 'env={**BASE_ENV, **env, **seed()}', 'env={**BASE_ENV, **env}',
     "the instance's environment: its own HOME, TZ=UTC, the registered PYTHONHASHSEED"),
    ('JSON must be an object', '    if not isinstance(message, dict):\n        raise Refused',
     '    if message is None:\n        raise Refused', 'JSON that is not an object: exit 2'),
    ("an ended instance's pidfile goes", '                os.unlink(path)', '                pass',
     "an ended instance's pidfile goes, as procd's does"),
]


def mutants():
    source = ORIGINAL.read_text()
    for rule, text, without, name in MUTANTS:
        with tempfile.TemporaryDirectory() as tmp:
            copy = Path(tmp) / ORIGINAL.name
            copy.write_text(source.replace(text, without))
            try:
                done = subprocess.run([sys.executable, '-I', __file__, '--tool', str(copy)], capture_output=True,
                                      text=True, timeout=300)
                lines = done.stdout.splitlines()
                named = any(seen == f'FAIL {name}' or seen.startswith(f'FAIL {name}: ') for seen in lines)
                verdict = ('killed by the named check' if named else 'killed by another check'
                           if any(seen.startswith('FAIL ') for seen in lines) else 'survived')
            except subprocess.TimeoutExpired:
                named, verdict = False, 'hung past 300 s'
        check(f'mutant {rule!r}: {name!r} fails under it ({verdict})', source.count(text) == 1 and named)


if __name__ == '__main__':
    try:
        with tempfile.TemporaryDirectory() as root:
            main(Path(root))
    finally:
        for pid in started:
            try:
                os.kill(pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
    if TOOL == ORIGINAL:
        if failed:
            print('the mutants run only once the checks pass')
        else:
            mutants()
    print('FAILED' if failed else 'all passed')
    sys.exit(failed > 0)
