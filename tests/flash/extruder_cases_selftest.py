"""Self-test for extruder_cases.py and held.py, offline: records shaped as extruder_expected.tsv says pass check (the
serial escaped as json_dump writes it or plain), each mutant in MUTANTS and a checker reading the version file raw fail
it; judge() fails each fault in FAULTS; held.py's cases run on stubs, no real signal, each HELD_MUTANTS rule failing its
case; run.sh's podman argv without K2_FLASH_CPUS is its argv with it, less exactly the knob's words.
usage: TMPDIR=<scratch> python3 -B tests/flash/extruder_cases_selftest.py      (exit 0 iff every check holds)
"""
import contextlib
import importlib.util
import io
import os
import shutil
import subprocess
import sys
import tempfile
import types
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import extruder_cases as ec  # noqa: E402
import held as hd  # noqa: E402

F = '/usr/share/klipper/fw/F008/mot2_022_C30-mot2_900_081.bin'
LOGS = {
    'E6_cut': ['mcu0 ready', 'noz0 ready', 'enter transparent mode success', 'update fw for all rs485 slave devices',
               'extruder_version: mot2_022_C30-mot2_002_081',
               f'old version: mot2_022_C30-mot2_002_081, will update: {F}', f'fw_update /dev/ttyS3 fail, {F}, ret=2',
               'exit transparent mode 1, output: x', 'startup app success', 'noz0_version: mot2_022_C30-000000000000',
               'get invalid fw version', f'old version: mot2_022_C30-000000000000, will update: {F}',
               'fw_update success'],
    'E7_silent': ['mcu0 ready', 'noz0 ready', 'enter transparent mode fail', 'update fw for all rs485 slave devices',
                  'startup app success', 'noz0_version: noz0_130_G30-noz0_021_000', 'startup app success'],
}
VERSIONS = {'E6_cut': ('mot2_022_C30-mot2_900_081', 'mot2_022_C30-mot2_900_081'),
            'E7_silent': ('noz0_130_G30-noz0_021_000', '')}
MUTANTS = {  # name: (case, what the change does to (held line, exit code, log lines, (noz0, extruder)))
    'exit 1': ('E6_cut', lambda h, c, log, v: (h, '1', log, v)),
    'log order swapped': ('E6_cut', lambda h, c, log, v: (h, c, log[:5] + [log[6], log[5]] + log[7:], v)),
    'noz0 started': ('E6_cut', lambda h, c, log, v: (h, c, log + ['startup app success'], v)),
    'extruder recorded': ('E7_silent', lambda h, c, log, v: (h, c, log, (v[0], 'mot2_022_C30-mot2_002_081'))),
    'no exit code': ('E7_silent', lambda h, c, log, v: (h, '', log, v)),
    'container not held': ('E7_silent', lambda h, c, log, v: ('HELD False', c, log, v)),
}
CID = 'ab' * 32
GOOD = dict(uid=1000, cid=CID, weight='1', max=str(hd.CAP), swap='0', tasks={7: hd.CPUS, 9: hd.CPUS},
            cgroup=f'/user.slice/user-1000.slice/user@1000.service/user.slice/libpod-{CID}.scope')
GOOD['inspect'] = GOOD['cgroup']
FAULTS = {
    'weight 100': dict(weight='100'),
    'no memory cap': dict(max='max'),
    'swap allowed': dict(swap='4294967296'),
    'a task on every cpu': dict(tasks={7: hd.CPUS, 9: '0-31'}),
    'no task': dict(tasks={}),
    'moved to k2emu.slice': dict(cgroup=f'/k2emu.slice/libpod-{CID}.scope'),
    'another container': dict(cid='cd' * 32),
    'inspect elsewhere': dict(inspect='/user.slice/other.scope'),
}
KNOB = [b'--cpu-shares', b'2', b'-m', b'4g', b'--memory-swap', b'4g', b'--cidfile']
STUB = '#!/bin/sh\nfor a in "$@"; do printf "%s\\0" "$a"; done > "$K2_ARGV"\n'
BOOT = ec.HERE.parent / 'emulator'
# held.py's CLI on tests/emulator/run.sh: run records its words and run.sh's pid, then waits for a stop or for a name asked
# that it does not carry (600 polls at most); exists matches run's --name; inspect fails; stop records its container
HELD_PODMAN = r'''#!/bin/bash
d=$K2_TEST_DIR
case $1 in
  run) echo "$PPID" > "$d/run.ppid"; printf '%s\n' "$*" > "$d/run.tmp"; mv "$d/run.tmp" "$d/run.args"
       for _ in $(seq 600); do { [ -e "$d/stopped" ] || [ -e "$d/unmatched" ]; } && exit 0; sleep 0.05; done ;;
  container) [ -e "$d/run.args" ] || exit 1
             [[ " $(cat "$d/run.args") " = *" --name $3 "* ]] && exit 0
             : > "$d/unmatched"; exit 1 ;;
  inspect) exit 1 ;;
  stop) echo "${@: -1}" >> "$d/stopped" ;;
esac
'''


ESCAPED, PLAIN = '\\/dev\\/ttyS3', '/dev/ttyS3'  # json_dump's form of the serial, and the same string unescaped


def write(out, change=None, serial=ESCAPED):
    for case in ec.CASES:
        held, code, log, version = 'HELD True', '0', LOGS[case], VERSIONS[case]
        if change and change[0] == case:
            held, code, log, version = change[1](held, code, log, version)
        tmp = out / case / 'tmp'
        tmp.mkdir(parents=True, exist_ok=True)
        (out / case / 'held.txt').write_text(f'ok   cpu.weight: 1\n{held}\n')
        (out / case / 'exit_code').write_text(code + '\n' if code else '')
        (tmp / 'mcu_update.log').write_text(''.join(f'[2000-01-01 00:00:00] {line}\n' for line in log))
        (tmp / '.mcu_version').write_text(
            '{ "noz0": { "serial": "%s", "version": "%s" }, '
            '"extruder": { "serial": "%s", "version": "%s" } }\n' % (serial, version[0], serial, version[1]))


def run_check(out):
    with contextlib.redirect_stdout(io.StringIO()) as printed:
        rc = ec.check(out, ec.HERE / 'extruder_expected.tsv')
    return rc, printed.getvalue()


def check_cases(scratch):
    failed = 0
    for name, change, serial in [('unmutated', None, ESCAPED), ('serial unescaped', None, PLAIN),
                                 *((n, c, ESCAPED) for n, c in MUTANTS.items())]:
        out = scratch / name.replace(' ', '_')
        write(out, change, serial)
        rc, printed = run_check(out)
        if rc != (0 if change is None else 1):
            print(f'FAIL {name}: check exit {rc}\n{printed}')
            failed += 1
    decode = ec.version_text
    ec.version_text = lambda raw: raw  # the checker's mutant: the version file read as raw text
    try:
        rc, _ = run_check(scratch / 'unmutated')
    finally:
        ec.version_text = decode
    if rc != 1:
        print(f'FAIL the raw-text checker passed the escaped serial (exit {rc})')
        failed += 1
    return failed


def judge_cases():
    failed = 0
    lines, held = hd.judge(GOOD)
    if not held or lines[-1] != 'HELD True':
        print('FAIL judge refused a container in the form:\n' + '\n'.join(lines))
        failed += 1
    for name, change in FAULTS.items():
        if hd.judge(dict(GOOD, **change))[1]:
            print(f'FAIL fault {name} was held')
            failed += 1
    return failed


def cmdline(*words):
    """A process's argv as /proc/<pid>/cmdline holds it."""
    return b''.join(word.encode() + b'\0' for word in words)


EXEC_FORMS = [  # (a first process's argv, entry.sh exec'd): flash run.sh:24's and boot run.sh:202's, before and after
    (cmdline('taskset', '-c', hd.CPUS, '/bin/sh', '/harness/entry.sh', '/etc/init.d/mcu_update', 'start'), False),
    (cmdline('/bin/sh', '/harness/entry.sh', '/etc/init.d/mcu_update', 'start'), True),
    (cmdline('/usr/bin/taskset', '0xff00ff02', '/bin/sh', '/harness/entry.sh'), False),
    (cmdline('/bin/sh', '/harness/entry.sh'), True),
    (b'', False),
]


class Run:
    """held()'s proc as a stub, ended or still running: terminate() is counted, never a signal."""
    pid = 4242

    def __init__(self, ended):
        self.ended, self.terminated = ended, 0

    def poll(self):
        return 0 if self.ended else None

    def terminate(self):
        self.terminated += 1


def load(path):
    """held.py at path as a module of its own."""
    spec = importlib.util.spec_from_file_location(f'held_{path.parent.name}', path)
    if spec is None or spec.loader is None:
        raise ImportError(f'no module at {path}')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def returned(call, *args, **kwargs):
    """call's return, or what it raised in its place: a check that reads it never raises under a mutant."""
    try:
        return call(*args, **kwargs)
    except Exception as error:
        return f'raised {error!r}'


def failures(checks):
    """How many (name, passed) checks failed, each failed one printed."""
    failed = [name for name, ok in checks if not ok]
    for name in failed:
        print(f'FAIL {name}')
    return len(failed)


def exec_case(path, _):
    """execed() on each run.sh's first process, before and after taskset's exec."""
    execed = load(path).execed
    return failures([(f'execed({argv!r}) is {want}', returned(execed, argv) == want) for argv, want in EXEC_FORMS])


def outcome(m, out, proc, reference, tries=1, **stubs):
    """(held()'s return or what it raised, held.txt's lines)."""
    ok = returned(m.held, out, proc, reference, tries, **stubs)
    return ok, out.read_text().splitlines() if out.exists() else []


def raising():
    raise subprocess.TimeoutExpired('podman', 60)


def raising_run(error):
    """A stand-in for held.py's subprocess whose run raises error, as a podman missing or past its timeout would."""
    def run(*_, **__):
        raise error
    return types.SimpleNamespace(run=run, TimeoutExpired=subprocess.TimeoutExpired)


def held_case(path, scratch):
    """held() on stubs: a container unnamed, unread or off the form, a stop that fails, a reference that raises; and
    gather, stop and named with no podman to run, or with one past its timeout."""
    m, checks, unread = load(path), [], 'FAIL the container (none) could not be read'
    run = Run(ended=True)
    ok, lines = outcome(m, scratch / 'ended.txt', run, lambda: '', 5)
    checks.append(('a run ended before its container: not held, unread, not terminated',
                   ok is False and lines == [unread] and run.terminated == 0))
    for name, reference in (('never named', lambda: ''), ('named by a reference that raises', raising)):
        run = Run(ended=False)
        ok, lines = outcome(m, scratch / 'unnamed.txt', run, reference)
        checks.append((f'a container {name} while the run goes on: unread, the run terminated once',
                       ok is False and lines == [unread, f'TERMINATED {Run.pid}'] and run.terminated == 1))
    for name, read, status, stops, want, terminated in (
            ('at weight 100: stopped by its id', lambda _: dict(GOOD, weight='100'), '0', [CID], [f'STOPPED {CID}'], 0),
            ('unread: stopped by its name', lambda _: None, '0', ['name_1'],
             ['FAIL the container name_1 could not be read', 'STOPPED name_1'], 0),
            ('at weight 100 whose stop fails: the run terminated once', lambda _: dict(GOOD, weight='100'), '125',
             [CID], [f'FAIL {CID} stop failed, rc 125', f'TERMINATED {Run.pid}'], 1)):
        stopped, run = [], Run(ended=False)
        ok, lines = outcome(m, scratch / 'stop.txt', run, lambda: 'name_1', read=read,
                            stopper=lambda cid: stopped.append(cid) or status)
        checks.append((f'a container {name}', ok is False and stopped == stops and lines[-len(want):] == want
                       and run.terminated == terminated))
    real = m.subprocess
    for name, error in (('no podman', FileNotFoundError('podman')),
                        ('podman past its timeout', subprocess.TimeoutExpired('podman', 60))):
        setattr(m, 'subprocess', raising_run(error))
        try:
            facts, status, run = returned(m.gather, 'name_1'), returned(m.stop, 'name_1'), Run(ended=False)
            ok, lines = outcome(m, scratch / 'raised.txt', run, m.named('name_1'))
        finally:
            setattr(m, 'subprocess', real)
        checks += [(f'{name}: gather reads no facts', facts is None),
                   (f'{name}: stop names the error', status == type(error).__name__),
                   (f"{name}: named's reference leaves it unread, the run terminated once",
                    ok is False and lines == [unread, f'TERMINATED {Run.pid}'] and run.terminated == 1)]
    return failures(checks)


def main_case(path, scratch):
    """held.py's CLI on tests/emulator/run.sh under a stub podman: it reads and stops the container by the name run.sh
    gives it, <prefix>_<run.sh's pid>; the stub's polls bound the run, so nothing is signalled."""
    (scratch / 'bin').mkdir()
    (scratch / 'bin/podman').write_text(HELD_PODMAN)
    (scratch / 'bin/podman').chmod(0o755)
    env = {k: os.environ[k] for k in ('HOME', 'LANG', 'TMPDIR') if k in os.environ}
    env.update(PATH=f'{scratch / "bin"}:{os.environ["PATH"]}', K2_TEST_DIR=str(scratch))
    done = subprocess.run([sys.executable, '-B', str(path), str(scratch / 'held.txt'), 'k2x1t', '--', 'bash',
                           str(BOOT / 'run.sh'), str(scratch / 'out'), str(BOOT / 'gcode/empty.gcode')],
                          env=env, capture_output=True, text=True)

    def lines(name):
        return (scratch / name).read_text().splitlines() if (scratch / name).exists() else []
    name = f'k2x1t_{lines("run.ppid")[0]}' if lines('run.ppid') else '(no podman run)'
    return failures([(f'held.py exits 1, not held (exit {done.returncode})', done.returncode == 1),
                     (f"held.txt reads and stops {name}, run.sh's <prefix>_<pid>",
                      lines('held.txt') == [f'FAIL the container {name} could not be read', f'STOPPED {name}']),
                     (f'podman stop got {name} alone', lines('stopped') == [name])])


HELD_CASES = {'exec': exec_case, 'held': held_case, 'main': main_case}
HELD_MUTANTS = [  # (the rule, its text in held.py, the text with the rule taken out, the case that must then fail)
    ("gather waits past taskset's own argv", " and b'taskset' not in argv", '', 'exec'),
    ("main names the container <prefix>_<CMD's pid>", "named(f'{argv[2]}_{proc.pid}')", "named(f'{argv[2]}')",
     'main'),
    ('gather reads a podman it cannot run as no facts',
     'except (subprocess.TimeoutExpired, OSError, ValueError, StopIteration):', 'except (ValueError, StopIteration):',
     'held'),
    ('gather reads a podman past its timeout as no facts',
     'except (subprocess.TimeoutExpired, OSError, ValueError, StopIteration):',
     'except (OSError, ValueError, StopIteration):', 'held'),
    ('stop names the error of a podman it cannot run', '    except (subprocess.TimeoutExpired, OSError) as error:',
     '    except ZeroDivisionError as error:', 'held'),
    ('stop names a podman past its timeout', '    except (subprocess.TimeoutExpired, OSError) as error:',
     '    except OSError as error:', 'held'),
    ('a reference past its timeout leaves the container unread',
     "    except (subprocess.TimeoutExpired, OSError):\n        ref = ''", "    except OSError:\n        ref = ''", 'held'),
    ('a reference that raises leaves the container unread',
     "    except (subprocess.TimeoutExpired, OSError):\n        ref = ''", "    except ZeroDivisionError:\n        ref = ''",
     'held'),
    ('STOPPED only after a stop that exits 0', "f'STOPPED {cid}' if status == '0' else",
     "f'STOPPED {cid}' if True else", 'held'),
    ('the run is terminated when its container is not stopped',
     "    if not ok and status != '0' and proc.poll() is None:\n        proc.terminate()\n"
     "        lines.append(f'TERMINATED {proc.pid}')\n", '', 'held'),
    ('TERMINATED only beside the terminate', '        proc.terminate()\n', '', 'held'),
    ('terminated only when the stop did not exit 0', " and status != '0' and proc.poll()", ' and proc.poll()', 'held'),
    ('terminated only while the run goes on', ' and proc.poll() is None:', ':', 'held'),
]


def held_cases(scratch):
    """Each of HELD_CASES on held.py, in a scratch dir of its own."""
    failed = 0
    for name, case in HELD_CASES.items():
        (scratch / name).mkdir(parents=True)
        failed += case(ec.HERE / 'held.py', scratch / name)
    return failed


def held_mutants(scratch):
    """How many HELD_MUTANTS rules, each taken out of a copy of held.py that still compiles, fail their case."""
    text, killed = (ec.HERE / 'held.py').read_text(), 0
    for i, (rule, old, new, case) in enumerate(HELD_MUTANTS, 1):
        copy, source = scratch / f'mutant{i}' / 'held.py', text.replace(old, new)
        copy.parent.mkdir(parents=True)
        copy.write_text(source)
        ready = text.count(old) == 1 and not isinstance(returned(compile, source, str(copy), 'exec'), str)
        with contextlib.redirect_stdout(io.StringIO()):
            failed = returned(HELD_CASES[case], copy, copy.parent) if ready else 0
        caught = isinstance(failed, int) and failed > 0
        killed += caught
        if not caught:
            print(f'FAIL held mutant {rule!r}: not once in held.py, not compiled, or case {case} passed ({failed})')
    return killed


def argv(scratch, cpus):
    """run.sh's podman words, from a stub podman first on PATH, with or without K2_FLASH_CPUS."""
    stub = scratch / 'bin'
    stub.mkdir(exist_ok=True)
    (stub / 'podman').write_text(STUB)
    (stub / 'podman').chmod(0o755)
    out = scratch / 'out'
    shutil.rmtree(out, ignore_errors=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith(('K2_FLASH_', 'K2_ROOTFS'))}
    env.update(PATH=f'{stub}:{os.environ["PATH"]}', K2_ARGV=str(scratch / 'argv'))
    if cpus:
        env['K2_FLASH_CPUS'] = cpus
    subprocess.run([str(ec.HERE / 'run.sh'), str(out), str(ec.HERE / 'specs' / 'printer.py'), 'cmd'], env=env,
                   check=True, timeout=60)
    return (scratch / 'argv').read_bytes().split(b'\0')[:-1], str(out).encode()


def argv_case(scratch):
    plain, out = argv(scratch, '')
    knob, _ = argv(scratch, hd.CPUS)
    rm, sh = plain.index(b'--rm') + 1, plain.index(b'/bin/sh')
    want = plain[:rm] + KNOB + [out + b'/cidfile'] + plain[rm:sh] + [b'taskset', b'-c', hd.CPUS.encode()] + plain[sh:]
    bad = [w for w in (b'--cpu-shares', b'--cidfile', b'taskset', b'--memory-swap') if w in plain]
    if bad or knob != want:
        print(f'FAIL run.sh argv: plain holds {bad}, or with the knob {knob} is not {want}')
        return 1
    return 0


def main():
    with tempfile.TemporaryDirectory() as tmp:
        scratch = Path(tmp)
        failed = check_cases(scratch) + judge_cases() + argv_case(scratch) + held_cases(scratch / 'held')
        killed = held_mutants(scratch / 'held_mutants')
    print(f'extruder_cases_selftest: {failed} failed, {len(MUTANTS)} mutants, {len(FAULTS)} faults, argv 1 case, '
          f'held cases {len(HELD_CASES)}; held mutants {len(HELD_MUTANTS)}, killed by their case {killed}')
    return 1 if failed or killed != len(HELD_MUTANTS) else 0


if __name__ == '__main__':
    sys.exit(main())
