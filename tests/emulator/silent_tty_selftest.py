"""Self-test for K2_BOOT_TTYS4's device: entry.sh's own K2_BOOT_TTYS4 line runs in a container on the extracted 1.1.8.0
rootfs (an overlay, the unit's busybox and Python 3.9 under qemu-user, no Renode), with the knob and without it. A probe
there opens /dev/ttyS4 as a writer would and prints what it finds: whether the device is there and is a tty (stock's `[
-e ]` port test, /etc/init.d/mcu_update:287), whether anything comes back after a short write, how much of a 256 KiB
write gets through; the shell then TERMs the device's process and prints its exit status. Every wait counts the work and
ends a hang only: the probe's at POLLS, the container's at CAP. Then each mutant: a copy of
silent_tty.py or entry.sh with one rule taken out must fail the check named for the rule, read from that check's own
line when this test runs on the copy ('ok   mutant ...' lines).

usage: python3 -I tests/emulator/silent_tty_selftest.py   (prints "SKIP: <reason>" and exits 0 without the rootfs or
                                                         podman)
       (--tool <dir>: the checks alone, on the silent_tty.py and entry.sh in that dir; the mutant runs use it)
"""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = Path(sys.argv[2]) if sys.argv[1:2] == ['--tool'] and len(sys.argv) == 3 else HERE
ROOTFS = Path.home() / 'k2-firmware/1.1.8.0/rootfs'
CAP = 180  # s for one container run: ends a hang only
SHORT = b'k2 silent ttyS4.'
LONG = bytes(range(256)) * 1024  # 256 KiB, more than a PTY holds with nobody reading; the probe builds the same
PROBE = r'''
import os, select, sys, time
POLLS = 600  # 0.05 s each, without progress: ends a hang only


def wait(cond):
    for _ in range(POLLS):
        if cond():
            return
        time.sleep(0.05)


def recorded():
    return os.path.getsize('/out/ttyS4.tx') if os.path.exists('/out/ttyS4.tx') else 0


def write_all(fd, data):
    sent, polls = 0, POLLS
    while sent < len(data) and polls:
        polls -= 1
        if select.select([], [fd], [], 0.05)[1]:
            try:
                sent += os.write(fd, data[sent:])
                polls = POLLS
            except BlockingIOError:
                pass
    return sent


if not os.path.exists('/dev/ttyS4'):
    print('device none')
    sys.exit()
fd = os.open('/dev/ttyS4', os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
print('device', 'tty' if os.isatty(fd) else 'other')
short = write_all(fd, %r)
wait(lambda: recorded() >= short)
try:
    print('back', len(os.read(fd, 4096)))
except BlockingIOError:
    print('back 0')
long = write_all(fd, bytes(range(256)) * 1024)
print('wrote', long, flush=True)
wait(lambda: recorded() >= short + long)
''' % (SHORT,)
failed = 0


def check(name, ok, detail=''):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}' + (f': {detail}' if detail and not ok else ''))


def entry_line(tool):
    """entry.sh's K2_BOOT_TTYS4 lines, its comments left out."""
    return [line for line in (tool / 'entry.sh').read_text().splitlines()
            if 'K2_BOOT_TTYS4' in line and not line.lstrip().startswith('#')]


def run(tool, line, knob, scratch):
    """(the lines the container printed, ttyS4.tx's bytes or None) for one run of entry.sh's line."""
    out, probe = scratch / f'out{knob}', scratch / f'probe{knob}'
    out.mkdir()
    probe.mkdir()
    (probe / 'probe.py').write_text(PROBE)
    script = f'{line}\necho "entry $?"\n/usr/bin/python3 /probe/probe.py\n' \
             '[ -z "${tty4:-}" ] || { kill -TERM $tty4; wait $tty4; echo "term $?"; }\n'
    name = f'k2tty_{os.getpid()}_{knob or "off"}'
    try:
        done = subprocess.run(['podman', 'run', '--rm', '--name', name, '--network', 'none', '--memory', '1g',
                               '-e', f'K2_BOOT_TTYS4={knob}', '-v', f'{tool}:/harness:ro', '-v', f'{probe}:/probe:ro',
                               '-v', f'{out}:/out', '--rootfs', f'{ROOTFS}:O', '/bin/sh', '-c', script],
                              capture_output=True, text=True, errors='replace', timeout=CAP)
        printed = done.stdout
    except subprocess.TimeoutExpired as hung:  # its stdout is what came before the limit, as bytes
        partial = hung.stdout or b''
        printed = (partial.decode(errors='replace') if isinstance(partial, bytes) else partial) + f'\nhung past {CAP} s'
    finally:
        left = subprocess.run(['podman', 'rm', '-f', '-t', '0', '--ignore', name], capture_output=True, text=True)
        if left.returncode:
            check(f'{name} is gone after its run', False, left.stderr.strip()[-200:])
    tx = out / 'ttyS4.tx'
    return printed.splitlines(), tx.read_bytes() if tx.exists() else None


def main(scratch):
    lines = entry_line(TOOL)
    check('entry.sh holds one K2_BOOT_TTYS4 line', len(lines) == 1, ' | '.join(lines))
    if len(lines) != 1:
        return
    printed, tx = run(TOOL, lines[0], '1', scratch)
    check("K2_BOOT_TTYS4=1: /dev/ttyS4 is a tty, so stock's [ -e ] port test passes",
          'entry 0' in printed and 'device tty' in printed, ' | '.join(printed))
    check('nobody answers: nothing comes back after a write', 'back 0' in printed, ' | '.join(printed))
    check('a writer never blocks: 256 KiB written in full', f'wrote {len(LONG)}' in printed, ' | '.join(printed))
    check('ttyS4.tx holds exactly what was written', tx == SHORT + LONG,
          'no ttyS4.tx' if tx is None else f'{len(tx)} B against {len(SHORT + LONG)} B written')
    check('a TERM ends it, exit 0', 'term 0' in printed, ' | '.join(printed[-3:]))
    printed, tx = run(TOOL, lines[0], '', scratch)
    check('without K2_BOOT_TTYS4: no /dev/ttyS4', 'device none' in printed and tx is None, ' | '.join(printed))


# (the rule, the file, its text there, the text with the rule taken out, the check that must then fail)
MUTANTS = [
    ('the link is made', 'silent_tty.py', '    os.symlink(os.ttyname(slave), link)\n', '    pass\n',
     "K2_BOOT_TTYS4=1: /dev/ttyS4 is a tty, so stock's [ -e ] port test passes"),
    ('the port is raw', 'silent_tty.py', 'tty.setraw(slave)', 'pass', 'ttyS4.tx holds exactly what was written'),
    ('it drains what is written', 'silent_tty.py', 'select.select([master, stop], [], [])',
     'select.select([stop], [], [])', 'a writer never blocks: 256 KiB written in full'),
    ('it records what it reads', 'silent_tty.py', '        tx.write(data)', '        pass',
     'ttyS4.tx holds exactly what was written'),
    ('nobody answers', 'silent_tty.py', '        tx.write(data)', '        os.write(master, data)\n        tx.write(data)',
     'nobody answers: nothing comes back after a write'),
    ('a TERM ends it', 'silent_tty.py', 'signal.set_wakeup_fd(wake)', 'pass', 'a TERM ends it, exit 0'),
    ('the knob is off by default', 'entry.sh', '[ -z "$K2_BOOT_TTYS4" ] ||', '[ -n "$K2_BOOT_TTYS4" ] ||',
     'without K2_BOOT_TTYS4: no /dev/ttyS4'),
]


def mutants():
    for rule, file, text, without, name in MUTANTS:
        source = (HERE / file).read_text()
        with tempfile.TemporaryDirectory() as tmp:
            for each in ('silent_tty.py', 'entry.sh'):
                shutil.copy(HERE / each, Path(tmp) / each)
            (Path(tmp) / file).write_text(source.replace(text, without))
            done = subprocess.run([sys.executable, '-I', __file__, '--tool', tmp], capture_output=True, text=True)
            lines = done.stdout.splitlines()
        named = any(seen == f'FAIL {name}' or seen.startswith(f'FAIL {name}: ') for seen in lines)
        verdict = ('killed by the named check' if named else 'killed by another check'
                   if any(seen.startswith('FAIL ') for seen in lines) else 'survived')
        check(f'mutant {rule!r}: {name!r} fails under it ({verdict})', source.count(text) == 1 and named)


if __name__ == '__main__':
    if not ROOTFS.is_dir() or not shutil.which('podman'):
        print(f'SKIP: needs {ROOTFS} and podman')
        sys.exit(0)
    with tempfile.TemporaryDirectory() as root:
        main(Path(root))
    if TOOL == HERE:
        if failed:
            print('the mutants run only once the checks pass')
        else:
            mutants()
    print('FAILED' if failed else 'all passed')
    sys.exit(failed > 0)
