"""A podman container held to the short-job form right after its start: in its own libpod scope, weight 1, 4 GiB with
no swap, every task on 8-15,24-31. On any fault it is stopped by its id, or by the name or id it was found by when it
cannot be read; when not stopped, its run gets a TERM: tests/emulator/run.sh's stop trap takes it (run.sh:221-223);
tests/flash/run.sh has exec'd into podman's client, which gets it.
usage: held.py <held.txt> <name prefix> -- CMD ...   (CMD with K2_PODMAN_NAME=<prefix>, its container <prefix>_<CMD's
pid>, as tests/emulator/run.sh names it; exit CMD's status when held, 1 when not; held.txt the judged lines)
"""
import os
import subprocess
import sys
import time
from pathlib import Path

CPUS, CAP = '8-15,24-31', 4 << 30  # the short-job form's cores and its 4 GiB
USAGE = 'usage: held.py <held.txt> <name prefix> -- CMD ...'


def judge(facts):
    """(lines, held): the container's facts as gather() reads them against the short-job form."""
    parent = f'/user.slice/user-{facts["uid"]}.slice/user@{facts["uid"]}.service/user.slice'
    cgroup = facts['cgroup']
    own = f'{parent}/libpod-{facts["cid"]}.scope'
    rows = [('cgroup', cgroup, cgroup == facts['inspect'] == own),
            ('cpu.weight', facts['weight'], facts['weight'] == '1'),
            ('memory.max', facts['max'], facts['max'] == str(CAP)),
            ('memory.swap.max', facts['swap'], facts['swap'] == '0'),
            ('tasks', str(len(facts['tasks'])), bool(facts['tasks']))]
    rows += [(f'task {pid}', cpus, cpus == CPUS) for pid, cpus in sorted(facts['tasks'].items())]
    held = all(ok for _, _, ok in rows)
    return [f'{"ok  " if ok else "FAIL"} {name}: {value}' for name, value, ok in rows] + [f'HELD {held}'], held


def cpus_of(pid):
    status = Path(f'/proc/{pid}/status').read_text()
    return next(line.split('\t')[1] for line in status.splitlines() if line.startswith('Cpus_allowed_list:'))


def execed(argv):
    """Whether a container's first process, by its /proc cmdline bytes, has exec'd entry.sh: taskset's own argv names
    entry.sh too, before the pin."""
    return b'/harness/entry.sh' in argv and b'taskset' not in argv


def gather(ref):
    """The container's cgroup facts, `ref` its id or name, once its first process has exec'd entry.sh; None when it
    cannot be read."""
    try:
        for _ in range(300):
            got = subprocess.run(['podman', 'inspect', '--format', '{{.Id}} {{.State.Pid}} {{.State.CgroupPath}}',
                                  ref], capture_output=True, text=True, timeout=60)
            fields = got.stdout.split()
            if got.returncode or len(fields) != 3:
                return None
            cid, pid, inspect = fields
            if execed(Path(f'/proc/{pid}/cmdline').read_bytes() if pid != '0' else b''):
                break
            time.sleep(0.1)
        else:
            return None
        cgroup = Path(f'/proc/{pid}/cgroup').read_text().partition('0::')[2].strip()
        base = Path('/sys/fs/cgroup' + cgroup)
        tasks = {int(t): cpus_of(t) for t in (base / 'cgroup.procs').read_text().split()}
        return dict(uid=os.getuid(), cid=cid, cgroup=cgroup, inspect=inspect, tasks=tasks,
                    **{k: (base / f).read_text().strip()
                       for k, f in (('weight', 'cpu.weight'), ('max', 'memory.max'), ('swap', 'memory.swap.max'))})
    except (subprocess.TimeoutExpired, OSError, ValueError, StopIteration):
        return None


def stop(cid):
    """podman stop's exit status for the container `cid`, as text, or the error that left it without one."""
    try:
        return str(subprocess.run(['podman', 'stop', '-t', '0', cid], capture_output=True, timeout=120).returncode)
    except (subprocess.TimeoutExpired, OSError) as error:
        return type(error).__name__


def held(out, proc, reference, tries, read=gather, stopper=stop):
    """Once `reference()` names the container (polled every 0.1 s, at most `tries` times, while `proc` runs): its
    facts judged into `out`; on any fault it is stopped, and `proc`, while it runs, terminated when the stop failed or
    could not be tried; whether it was held."""
    ref = ''
    try:
        for _ in range(tries):
            ref = reference()
            if ref or proc.poll() is not None:
                break
            time.sleep(0.1)
    except (subprocess.TimeoutExpired, OSError):
        ref = ''
    facts = read(ref) if ref else None
    lines, ok = judge(facts) if facts else ([f'FAIL the container {ref or "(none)"} could not be read'], False)
    status = ''
    if ref and not ok:
        cid = str(facts['cid']) if facts else ref
        status = stopper(cid)
        lines.append(f'STOPPED {cid}' if status == '0' else f'FAIL {cid} stop failed, rc {status}')
    if not ok and status != '0' and proc.poll() is None:
        proc.terminate()
        lines.append(f'TERMINATED {proc.pid}')
    Path(out).write_text('\n'.join(lines) + '\n')
    return ok


def named(name):
    """A reference to the container `name`: its name once podman knows it, '' before."""
    def reference():
        return name if subprocess.run(['podman', 'container', 'exists', name], timeout=60).returncode == 0 else ''
    return reference


def main(argv):
    if len(argv) < 5 or argv[3] != '--':
        print(USAGE, file=sys.stderr)
        return 2
    proc = subprocess.Popen(argv[4:], env=dict(os.environ, K2_PODMAN_NAME=argv[2]))
    ok = held(argv[1], proc, named(f'{argv[2]}_{proc.pid}'), 36000)
    rc = proc.wait()
    return rc if ok else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
