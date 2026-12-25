"""Self-test for pin_helpers.sh under sh, a stub taskset first on PATH, over two helper processes (threads on FIFOs) and
a pid that cannot exist; the stub keeps each thread's mask from $INIT, logs each set, and per case refuses one, takes it
at its second call, never, or after the thread ended. Each case states exit, stdout, stderr and sets, the mask from the
host's thread_siblings_list for CPU 1 or K2_SLOT_KLIPPY_CPU, within K2_SLOT_CPUS; each mutant fails its case. Then
entry.sh's wiring: the CPU 1 wait, the pin (exit 7), klippy's command line, the watcher's and feeder's pids after them.
usage: python3 tests/emulator/pin_helpers_selftest.py"""
import os, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).parent
PIN = HERE / 'pin_helpers.sh'
# taskset -p <pid> prints the mask, taskset -p <mask> <pid> sets it; VANISH is <tid>:<fifo>, a thread ended through its
# FIFO before the set fails as for a thread gone
STUB = r'''#!/bin/sh
[ "$1" = -p ] || exit 2
if [ $# = 2 ]; then
    [ -d "/proc/$2" ] || { echo "taskset: failed to get pid $2's affinity: No such process" >&2; exit 1; }
    echo "pid $2's current affinity mask: $(cat "$STATE/$2" 2>/dev/null || echo "$INIT")"
    exit 0
fi
echo "$2 $3" >> "$STATE/sets"
case " $REFUSE " in *" $3 "*) echo "taskset: failed to set pid $3's affinity: Invalid argument" >&2; exit 1 ;; esac
case $VANISH in "$3":*)
    echo x > "${VANISH#*:}"
    i=0
    while [ -d "/proc/$3" ] && [ $i -lt 100000 ]; do i=$((i + 1)); done
    echo "taskset: failed to set pid $3's affinity: No such process" >&2
    exit 1 ;;
esac
case " $FORGET " in *" $3 "*) [ -e "$STATE/forgot.$3" ] || { : > "$STATE/forgot.$3"; exit 0; } ;; esac
[ -n "$NEVER" ] || echo "$2" > "$STATE/$3"
'''
# a helper process: one thread per FIFO named, each ending at the first byte written to it; it prints the threads' ids,
# then waits for them. The FIFOs are open (read-write, so never blocking) before any thread starts, and stay open until
# the process exits, so a write to one never blocks or fails.
HELPER = '''import os, sys, threading
fds = [os.open(fifo, os.O_RDWR) for fifo in sys.argv[1:]]
threads = [threading.Thread(target=os.read, args=(fd, 1)) for fd in fds]
for t in threads:
    t.start()
print(' '.join(str(t.native_id) for t in threads), flush=True)
for t in threads:
    t.join()
'''


def cpus(text):
    """A cpu list ('1,17', '0-3') as a set of ints."""
    out = set()
    for part in text.strip().split(','):
        lo, _, hi = part.partition('-')
        out |= set(range(int(lo), int(hi or lo) + 1))
    return out


def core(cpu):
    """The mask of a CPU's core, from the host's thread_siblings_list."""
    siblings = cpus(Path(f'/sys/devices/system/cpu/cpu{cpu}/topology/thread_siblings_list').read_text())
    return sum(1 << c for c in siblings | {cpu})


CORE, CORE2 = core(1), core(2)  # klippy's core in slot 1 and, with K2_SLOT_KLIPPY_CPU=2, in slot 2
INIT = 'ffffffff'
HELPERS, HELPERS2 = f'{0xffffffff & ~CORE:x}', f'{0xffffffff & ~CORE2:x}'
HELPERS_SLOT = f'{0xf & ~CORE:x}'  # K2_SLOT_CPUS 0-3 less CPU 1's core
SLOT = "the slot's CPUs: every thread pinned within them, off CPU 1's core"
MISSING = int(Path('/proc/sys/kernel/pid_max').read_text())  # pids stay below pid_max


def run(tmp, env_extra, init=INIT, pin=PIN):
    """Two helpers (2 and 1 FIFO threads), the script over them and MISSING; (status, stdout, stderr, sets, tids)."""
    state = Path(tmp, 'state')
    state.mkdir()
    fifos, procs, tids = [], [], {}
    for n, count in (('a', 2), ('b', 1)):
        names = [Path(tmp, f'{n}{i}') for i in range(count)]
        for fifo in names:
            os.mkfifo(fifo)
        fifos += names
        proc = subprocess.Popen([sys.executable, '-I', '-c', HELPER, *map(str, names)], stdout=subprocess.PIPE,
                                text=True)
        assert proc.stdout
        threads = proc.stdout.readline().split()
        tids[n] = [str(proc.pid), *threads]
        procs.append(proc)
    env = dict(os.environ, PATH=f'{Path(tmp, "bin")}:{os.environ["PATH"]}', STATE=str(state), INIT=init, REFUSE='',
               FORGET='', NEVER='', VANISH='')
    env.pop('K2_SLOT_KLIPPY_CPU', None)
    env.pop('K2_SLOT_CPUS', None)
    env.update(env_extra(tids, fifos) if env_extra else {})
    try:
        done = subprocess.run(['sh', pin, tids['a'][0], tids['b'][0], str(MISSING)], capture_output=True, text=True,
                              env=env)
    finally:
        for fifo in fifos:
            fd = os.open(fifo, os.O_WRONLY | os.O_NONBLOCK)
            os.write(fd, b'x')
            os.close(fd)
        for proc in procs:
            proc.wait()
    sets = Path(state, 'sets').read_text().splitlines() if Path(state, 'sets').exists() else []
    return done.returncode, done.stdout, done.stderr, sets, tids


def each(tids, times=1, mask=HELPERS):
    return sorted(f'{mask} {t}' for t in tids['a'] + tids['b'] for _ in range(times))


CASES = [  # (name, env, init, expected given the tids: (status, stdout, stderr, sorted sets))
    ('every thread pinned', None, INIT,
     lambda t: (0, f'helpers 0x{HELPERS} passes 1\n', '', each(t))),
    ('already pinned: no set', None, HELPERS,
     lambda _: (0, f'helpers 0x{HELPERS} passes 0\n', '', [])),
    ('a thread started during a pass: a second pass', lambda t, _: {'FORGET': t['a'][1]}, INIT,
     lambda t: (0, f'helpers 0x{HELPERS} passes 2\n', '', sorted(each(t) + [f'{HELPERS} {t["a"][1]}']))),
    ('never settles: exit 1 at the third pass', lambda *_: {'NEVER': '1'}, INIT,
     lambda t: (1, '', 'threads still moving after 3 passes\n', each(t, 3))),
    ('a thread refuses: exit 1', lambda t, _: {'REFUSE': t['b'][1]}, INIT,
     lambda t: (1, '', f'thread {t["b"][1]} of {t["b"][0]} refuses mask {HELPERS}\n', None)),
    ('a thread gone before its set: skipped', lambda t, f: {'VANISH': f'{t["a"][2]}:{f[1]}'}, INIT,
     lambda t: (0, f'helpers 0x{HELPERS} passes 1\n', '', each(t))),
    ('no CPU but CPU 1\'s core: exit 1', None, f'{CORE:x}',
     lambda _: (1, '', f'no CPU but CPU 1\'s core: {CORE:x}\n', [])),
    ('slot 2: every thread pinned off CPU 2\'s core', lambda *_: {'K2_SLOT_KLIPPY_CPU': '2'}, INIT,
     lambda t: (0, f'helpers 0x{HELPERS2} passes 1\n', '', each(t, mask=HELPERS2))),
    ('slot 2: no CPU but CPU 2\'s core: exit 1', lambda *_: {'K2_SLOT_KLIPPY_CPU': '2'}, f'{CORE2:x}',
     lambda _: (1, '', f'no CPU but CPU 2\'s core: {CORE2:x}\n', [])),
    (SLOT, lambda *_: {'K2_SLOT_CPUS': '0-3'}, INIT,
     lambda t: (0, f'helpers 0x{HELPERS_SLOT} passes 1\n', '', each(t, mask=HELPERS_SLOT))),
    ('K2_SLOT_CPUS only CPU 1: exit 1', lambda *_: {'K2_SLOT_CPUS': '1'}, INIT,
     lambda _: (1, '', f'no CPU but CPU 1\'s core: {INIT} in 1\n', [])),
]
MUTANTS = [  # (the rule, its text in pin_helpers.sh, the text with the rule taken out, the case that must then fail)
    ("the slot's CPUs bound the mask", ' & slot & ', ' & ', SLOT),
    ('no K2_SLOT_CPUS, no bound', 'slot=-1\n', 'slot=0\n', 'every thread pinned'),
]


def judge(case, pin=PIN):
    """One case on the script at pin: (whether it gave what the case states, its line)."""
    name, env_extra, init, expect = case
    with tempfile.TemporaryDirectory() as tmp:
        Path(tmp, 'bin').mkdir()
        stub = Path(tmp, 'bin', 'taskset')
        stub.write_text(STUB)
        stub.chmod(0o755)
        code, out, err, sets, tids = run(tmp, env_extra, init, pin)
    status, stdout, stderr, want = expect(tids)
    ok = (code, out, err) == (status, stdout, stderr) and (want is None or sorted(sets) == want)
    said = (out or err).strip()
    return ok, f'{name}: exit {code}, {len(sets)} sets{", " + said if said else ""}'


failed = 0
for case in CASES:
    ok, line = judge(case)
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {line}')
text = PIN.read_text()
for rule, old, new, name in MUTANTS:
    with tempfile.TemporaryDirectory() as tmp:
        copy = Path(tmp, 'pin_helpers.sh')
        copy.write_text(text.replace(old, new))
        ok = text.count(old) == 1 and not judge(next(c for c in CASES if c[0] == name), copy)[0]
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} fails under it')
entry = (HERE / 'entry.sh').read_text().splitlines()
lines = [entry.index(line) if entry.count(line) == 1 else -1 for line in (
    'sh /harness/cpu1_wait.sh || exit 6',
    'sh /harness/pin_helpers.sh $$ $rec $watcher ${feeder:-} ${relays:-} ${host_mcu:-} > /out/helpers.txt || exit 7',
    'echo "env -i $envs $cmd" > /out/command.txt')]
ok = -1 not in lines and lines == list(range(lines[0], lines[0] + 3))
failed += not ok
print(f'{"ok  " if ok else "FAIL"} entry.sh: the wait, the pin (exit 7), then klippy\'s command line (lines {lines})')
for job, pid in (('start_service > /out/start_service.txt 2>&1', 'watcher=$!'),
                 ('    (sleep "$K2_BOOT_IDLE"; cat /input.gcode) > /tmp/input.gcode &', '    feeder=$!')):
    at = [i for i, line in enumerate(entry) if line == job]
    after = [line for line in entry[at[0] + 1:] if not line.lstrip().startswith('#')][:1] if len(at) == 1 else []
    ok = after == [pid]
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} entry.sh: {pid.strip()} taken right after its job (line {at}, {after})')
sys.exit(failed > 0)
