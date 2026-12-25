"""procd's `service` ubus object for the container, under K2_BOOT_PROCD=1 (options.md). The `ubus` that
entry.sh puts first on the rootfs's PATH (procd_ubus) sends `ubus call service <method> <json>` here and every other
call to /bin/ubus, so stock's rc.common, procd.sh and init scripts run unchanged and their start and stop reach the
harness's processes. It serves the klipper service alone:
- set starts its instance unless one runs (procd keeps a running instance), writes the instance's pidfile as procd
  does and removes it when the instance ends, and respawns nothing: stock sets no respawn (/etc/init.d/klipper:265-270);
- delete sends TERM, then KILL after procd's default 5 s, and returns once the process has ended;
- list reports the instance (stock's klipper_watcher.sh reads its pid).
Any other service or method answers as ubus does with no procd on the bus: "Command failed: Not found", exit 4. Every
call goes to the log with its time, its caller's process chain and what it did.

usage: procd_standin.py <method> [<json>]       (procd_ubus: set, delete, list)
       procd_standin.py register <service> <pid> [<pidfile>] (entry.sh: the instance it started itself)
       procd_standin.py run <service> <json>     (set's own child: the instance's parent, which reaps it)
"""
import json, os, signal, subprocess, sys, time
from datetime import datetime, timezone

USAGE = ('usage: procd_standin.py set|delete|list [<json>] | register <service> <pid> [<pidfile>] | '
         'run <service> <json>')
STATE = os.environ.get('K2_PROCD_STATE', '/tmp/procd_standin')  # the selftest's own directories; unset in the box
LOG = os.environ.get('K2_PROCD_LOG', '/out/procd.log')
SERVED = ('klipper',)
TERM_TIMEOUT = 5  # s, procd's instance default (no term_timeout in /etc/init.d/klipper)
NOT_FOUND = 4  # UBUS_STATUS_NOT_FOUND, what ubus returns for an object nobody serves
POLL = 0.1  # s between looks at a process that is to start or end
BASE_ENV = {'PATH': '/usr/sbin:/usr/bin:/sbin:/bin', 'TZ': 'UTC'}  # entry.sh's klippy environment, PYTHONHASHSEED aside


class Refused(Exception):
    """A call this stand-in does not serve: (message, exit status)."""


def log(text):
    now = datetime.now(timezone.utc).strftime('%Y-%m-%d %H:%M:%S.%f')
    with open(LOG, 'a') as f:
        f.write(f'{now} mono {time.monotonic():.3f} {text}\n')


def caller():
    """The calling process chain, parent first, as far as /proc shows it: who asked for the start or stop."""
    chain, pid = [], os.getppid()
    while pid > 0 and len(chain) < 6:
        try:
            with open(f'/proc/{pid}/cmdline', 'rb') as f:
                argv = f.read().split(b'\0')
            with open(f'/proc/{pid}/stat') as f:
                pid = int(f.read().rsplit(')', 1)[1].split()[1])
        except (OSError, ValueError, IndexError):
            break
        text = ' '.join(a.decode('utf-8', 'replace') for a in argv if a)[:160]
        chain.append(''.join(c if c.isprintable() else f'\\x{ord(c):02x}' for c in text))  # one log line per call
    return ' < '.join(chain) or '?'


def ended(pid):
    """Whether pid has ended: gone, or a zombie its parent has not reaped yet (entry.sh reaps its klippy late)."""
    try:
        with open(f'/proc/{pid}/stat') as f:
            return f.read().rsplit(')', 1)[1].split()[0] == 'Z'
    except (OSError, IndexError):
        return True


def state_path(service):
    return os.path.join(STATE, service + '.json')


def read_state(service):
    try:
        with open(state_path(service)) as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def write_state(service, state):
    os.makedirs(STATE, exist_ok=True)
    tmp = state_path(service) + '.tmp'
    with open(tmp, 'w') as f:
        json.dump(state, f)
    os.replace(tmp, state_path(service))


def running(service):
    state = read_state(service)
    return state if state and not ended(state['pid']) else None


def remove_pidfile(path, pid):
    """An ended instance's pidfile goes, as procd removes it ("Failed to remove pidfile", its unlink at 0xc71c in
    /sbin/procd), so klipper_watcher.sh waits for the next one; not once a newer instance has written its own."""
    try:
        with open(path) as f:
            if f.read().strip() == str(pid):
                os.unlink(path)
    except (OSError, TypeError):
        pass


def instance(message):
    """(service, command, env, pidfile) of a set message's one instance."""
    service = message.get('name')
    if service not in SERVED:
        raise Refused('Command failed: Not found', NOT_FOUND)
    instances = message.get('instances')
    if not isinstance(instances, dict) or len(instances) != 1:
        raise Refused('Command failed: Invalid argument', 2)
    (item,) = instances.values()
    command, env = item.get('command'), item.get('env', {})
    if not (isinstance(command, list) and command and all(isinstance(a, str) for a in command)
            and isinstance(env, dict) and all(isinstance(v, str) for v in env.values())):
        raise Refused('Command failed: Invalid argument', 2)
    return service, command, env, item.get('pidfile')


def nice_prefix():
    """entry.sh's start at nice 0 whatever the host gave the container (entry.sh, cmd)."""
    with open('/proc/self/stat') as f:
        nice = int(f.read().rsplit(')', 1)[1].split()[16])
    return ['nice', '-n', str(-nice)] if nice else []


def do_set(message, who):
    service, command, _, _ = instance(message)
    alive = running(service)
    if alive:
        log(f'set {service}: pid {alive["pid"]} runs, kept; caller {who}')
        return
    before = read_state(service)
    child = subprocess.Popen([sys.executable, os.path.abspath(__file__), 'run', service, json.dumps(message)],
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                             start_new_session=True)
    # the instance's parent records it as soon as it runs; procd's set returns 0 whatever the start does, and so does
    # this one: an instance that fails is in the log, by its parent's "no start" or "exited" line
    while child.poll() is None and read_state(service) == before:
        time.sleep(POLL)
    after = read_state(service)
    log(f'set {service}: ' + (f'started pid {after["pid"]}' if after is not None and after != before
                              else f'no start, exit {child.poll()}')
        + f', command {" ".join(command)}; caller {who}')


def do_run(message):
    """The instance's parent, as procd is: start it, record it, reap it, log how it ended."""
    service, command, env, pidfile = instance(message)
    try:
        proc = subprocess.Popen(nice_prefix() + command, env={**BASE_ENV, **env, **seed()}, stdin=subprocess.DEVNULL,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except OSError as error:
        log(f'{service}: no start: {error}')
        raise Refused('Command failed: Unknown error', 1) from None
    if pidfile:
        with open(pidfile, 'w') as f:
            f.write(f'{proc.pid}\n')
    write_state(service, {'pid': proc.pid, 'command': command, 'pidfile': pidfile})
    status = proc.wait()
    remove_pidfile(pidfile, proc.pid)
    log(f'{service}: pid {proc.pid} exited {status}')


def seed():
    """entry.sh's PYTHONHASHSEED for the harness's klippy, which register stored."""
    harness = read_state('harness') or {}
    return {'PYTHONHASHSEED': harness['seed']} if harness.get('seed') else {}


def do_delete(message, who):
    service = message.get('name')
    if service not in SERVED:
        raise Refused('Command failed: Not found', NOT_FOUND)
    alive = running(service)
    if not alive:
        log(f'delete {service}: nothing runs; caller {who}')
        return
    pid = alive['pid']
    os.kill(pid, signal.SIGTERM)
    how = 'TERM'
    deadline = time.monotonic() + TERM_TIMEOUT
    while not ended(pid) and time.monotonic() < deadline:
        time.sleep(POLL)
    if not ended(pid):
        os.kill(pid, signal.SIGKILL)
        how = f'TERM, KILL after {TERM_TIMEOUT} s'
        deadline = time.monotonic() + TERM_TIMEOUT
        while not ended(pid) and time.monotonic() < deadline:
            time.sleep(POLL)
        if not ended(pid):
            log(f'delete {service}: pid {pid} alive {TERM_TIMEOUT} s after KILL; caller {who}')
            raise Refused('Command failed: Unknown error', 1)
    remove_pidfile(alive.get('pidfile'), pid)  # an instance entry.sh started has no parent here to remove it
    log(f'delete {service}: pid {pid} ended by {how}; caller {who}')


def do_list(who):
    services = {}
    for service in SERVED:
        alive = running(service)
        if alive:
            services[service] = {'instances': {'instance1': {'running': True, 'pid': alive['pid'],
                                                             'command': alive['command']}}}
    log(f'list: {sorted(services)}; caller {who}')
    print(json.dumps(services))


def parsed(data):
    try:
        message = json.loads(data)
    except ValueError:
        message = None
    if not isinstance(message, dict):
        raise Refused('Failed to parse message data', 2)
    return message


def main(args):
    try:
        if args[:1] == ['register'] and len(args) in (3, 4) and args[1] in SERVED and args[2].isdigit():
            write_state(args[1], {'pid': int(args[2]), 'command': ['(started by entry.sh)'],
                                  'pidfile': args[3] if len(args) == 4 else None})
            write_state('harness', {'seed': os.environ.get('PYTHONHASHSEED', '')})
            log(f'register {args[1]}: pid {args[2]}')
            return 0
        if args[:1] == ['run'] and len(args) == 3:
            do_run(parsed(args[2]))
            return 0
        if not 1 <= len(args) <= 2:
            raise Refused(USAGE, 2)
        method, message = args[0], parsed(args[1] if len(args) == 2 else '{}')
        who = caller()
        if method == 'set':
            do_set(message, who)
        elif method == 'delete':
            do_delete(message, who)
        elif method == 'list':
            do_list(who)
        else:
            raise Refused('Command failed: Not found', NOT_FOUND)
        return 0
    except Refused as refused:
        text, status = refused.args
        log(f'refused {" ".join(args)[:200]}: {text}')
        print(text, file=sys.stderr)
        return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
