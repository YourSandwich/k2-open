"""Self-test for tests/harness/run.sh's K2_PODMAN_NAME and K2_PODMAN_MEMORY: a stand-in podman first on PATH records its argv
and its pid and runs nothing, so no container starts. run.sh execs podman, so the stand-in's pid is run.sh's $$ and the
name <prefix>_<pid> is new for each call: a leftover of a killed call never fails the next, and `podman ps -a --filter
name=^<prefix>_` after a run finds one. Unset, the command line is as before. MUTANTS:
each alone on a scratch copy of run.sh under scratch_env.py, its verdict read from its named check's own line.
usage: python3 -I tests/harness/scratch_env.py tests/harness/run_selftest.py [--tool <copy of run.sh> --only <case>]"""
import json, os, runpy, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ARGS = sys.argv[1:]
ONLY = ARGS[3] if len(ARGS) == 4 and ARGS[0] == '--tool' and ARGS[2] == '--only' else None
TOOL = Path(ARGS[1]).resolve() if ONLY else HERE / 'run.sh'
held = runpy.run_path(str(HERE / 'scratch_env.py'))['held']  # the kit's check of the scratch environment

MUTANT_BOUND = 300  # s one mutant run may take
STAND_IN = '''#!PYTHON
import json, os, sys
with open(os.environ['K2_TEST_PODMAN_LOG'], 'a') as log:
    log.write(json.dumps({'pid': os.getpid(), 'argv': sys.argv[1:]}) + '\\n')
'''
failed = 0


def check(name, ok, detail=''):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}' + (f': {detail}' if detail and not ok else ''), flush=True)


def call(scratch, **settings):
    """run.sh once with the stand-in podman and the given settings: (exit status, stderr, [records])."""
    bin_dir, log = scratch / 'bin', scratch / 'podman.log'
    if not bin_dir.exists():
        bin_dir.mkdir()
        (bin_dir / 'podman').write_text(STAND_IN.replace('PYTHON', sys.executable, 1))
        (bin_dir / 'podman').chmod(0o755)
    log.unlink(missing_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith('K2_PODMAN_') or k in ('K2_PODMAN_GRAPHROOT',
                                                                                         'K2_PODMAN_RUNROOT')}
    env.update({'PATH': f'{bin_dir}:{os.environ["PATH"]}', 'K2_TEST_PODMAN_LOG': str(log), **settings})
    done = subprocess.run(['bash', TOOL, HERE / 'ours.py', 'tests/harness/surface.py', 'filament_rack_wrapper'], env=env,
                          capture_output=True, text=True, timeout=60)
    records = [json.loads(line) for line in log.read_text().splitlines()] if log.exists() else []
    return done.returncode, done.stderr, records


def without(argv, *pairs):
    """argv with each (option, value) pair taken out where it stands."""
    out, skip = [], 0
    for index, item in enumerate(argv):
        if skip:
            skip -= 1
        elif any(item == option and argv[index + 1:index + 2] == [value] for option, value in pairs):
            skip = 1
        else:
            out.append(item)
    return out


def after(argv, option):
    """The value after option in argv, or None when option is not there."""
    return argv[argv.index(option) + 1] if option in argv[:-1] else None


def before(argv, first, second):
    """Whether first stands in argv before second, both there."""
    return first in argv and second in argv and argv.index(first) < argv.index(second)


def held_cases(_scratch):
    faults = held(os.environ)
    check('the environment holds: HOME, the XDG roots and TMPDIR in a scratch root', not faults, '; '.join(faults))


def argv_cases(scratch):
    status, err, unset = call(scratch)
    check('unset: podman called once, run --rm --network none, no --name and no --memory',
          status == 0 and len(unset) == 1 and unset[0]['argv'][:4] == ['run', '--rm', '--network', 'none']
          and '--name' not in unset[0]['argv'] and '--memory' not in unset[0]['argv'], f'{status} {err} {unset}')
    status, err, named = call(scratch, K2_PODMAN_NAME='k2gate_t', K2_PODMAN_MEMORY='2g')
    argv = named[0]['argv'] if named else []
    name = f'k2gate_t_{named[0]["pid"]}' if named else ''
    rest = without(argv, ('--name', name), ('--memory', '2g'))
    check("set: --name <prefix>_<pid of podman's client> and --memory before --rootfs, the rest as unset",
          status == 0 and len(named) == 1 and before(argv, '--name', '--rootfs') and after(argv, '--name') == name
          and before(argv, '--memory', '--rootfs') and after(argv, '--memory') == '2g'
          and bool(unset) and rest == unset[0]['argv'], f'{status} {err} {argv}')
    names = [call(scratch, K2_PODMAN_NAME='k2gate_t')[2] for _ in range(2)]
    given = [after(r[0]['argv'], '--name') if r else None for r in names]
    check('two calls with one prefix: two names, each its own call\'s pid', None not in given and given[0] != given[1]
          and all(g == f'k2gate_t_{r[0]["pid"]}' for g, r in zip(given, names)), str(given))
    for setting, value in (('K2_PODMAN_NAME', 'a' * 41), ('K2_PODMAN_NAME', 'k2gate_rack.py-1'),
                           ('K2_PODMAN_MEMORY', '1k'), ('K2_PODMAN_MEMORY', '2048m')):
        status, err, records = call(scratch, **{setting: value})
        check(f'accepted at its edge: {setting}={value}', status == 0 and len(records) == 1, f'{status} {err}')


def refusal_cases(scratch):
    for setting, value in (('K2_PODMAN_NAME', 'Bad'), ('K2_PODMAN_NAME', '_x'), ('K2_PODMAN_NAME', 'a b'),
                           ('K2_PODMAN_NAME', 'x;rm'), ('K2_PODMAN_NAME', 'a' * 42),
                           ('K2_PODMAN_MEMORY', '2G'), ('K2_PODMAN_MEMORY', '0g'), ('K2_PODMAN_MEMORY', '2'),
                           ('K2_PODMAN_MEMORY', '2gb'), ('K2_PODMAN_MEMORY', '-1g'), ('K2_PODMAN_MEMORY', '2 g')):
        status, err, records = call(scratch, **{setting: value})
        check(f'refused: {setting}={value!r}, exit 2, podman not called',
              status == 2 and not records and err.startswith(setting), f'{status} {err} {records}')


def cache_cases(scratch):
    cache = scratch / 'not yet/built'
    status, err, records = call(scratch, K2_CACHE=str(cache))
    check('first run: the build cache folder is made before podman mounts it',
          status == 0 and cache.is_dir() and bool(records) and f'{cache}:/cache:ro' in records[0]['argv'], f'{status} {err}')


CASES = {f.__name__: f for f in (held_cases, argv_cases, refusal_cases, cache_cases)}

# (what is broken, its text in run.sh, the text with it broken, the case, the check that must then fail)
SET = "set: --name <prefix>_<pid of podman's client> and --memory before --rootfs, the rest as unset"
MUTANTS = [
    ('the cache folder made', 'mkdir -p -- "$cache" || exit', ':', 'cache_cases',
     'first run: the build cache folder is made before podman mounts it'),
    ('the name passed', '  limits+=(--name "${K2_PODMAN_NAME}_$$")\n', '', 'argv_cases', SET),
    ("the call's pid in the name", '"${K2_PODMAN_NAME}_$$"', '"${K2_PODMAN_NAME}"', 'argv_cases',
     "two calls with one prefix: two names, each its own call's pid"),
    ('the memory passed', '  limits+=(--memory "$K2_PODMAN_MEMORY")\n', '', 'argv_cases', SET),
    ('the limits on the command line', 'exec podman run --rm "${limits[@]}" --network none',
     'exec podman run --rm --network none', 'argv_cases', SET),
    ("the name's check", '  [[ $K2_PODMAN_NAME =~ ^[a-z0-9][a-z0-9_.-]{0,40}$ ]] || '
     '{ echo "K2_PODMAN_NAME is [a-z0-9][a-z0-9_.-]{0,40}" >&2; exit 2; }\n', '', 'refusal_cases',
     "refused: K2_PODMAN_NAME='x;rm', exit 2, podman not called"),
    ("the name's length", '{0,40}$ ]]', '{0,41}$ ]]', 'refusal_cases',
     f"refused: K2_PODMAN_NAME={'a' * 42!r}, exit 2, podman not called"),
    ("the memory's check", '  [[ $K2_PODMAN_MEMORY =~ ^[1-9][0-9]*[kmg]$ ]] || '
     '{ echo "K2_PODMAN_MEMORY is <n>[kmg]" >&2; exit 2; }\n', '', 'refusal_cases',
     "refused: K2_PODMAN_MEMORY='2G', exit 2, podman not called"),
    ("the memory's zero", '^[1-9][0-9]*[kmg]$', '^[0-9][0-9]*[kmg]$', 'refusal_cases',
     "refused: K2_PODMAN_MEMORY='0g', exit 2, podman not called"),
]


def mutant_runs(scratch):
    source = (HERE / 'run.sh').read_text()
    for rule, text, broken, case, name in MUTANTS:
        if source.count(text) != 1:
            check(f'mutant {rule!r}: refused, its text occurs {source.count(text)} times in run.sh', False)
            continue
        copy = Path(tempfile.mkdtemp(dir=scratch)) / 'run.sh'
        copy.write_text(source.replace(text, broken))
        try:
            done = subprocess.run([sys.executable, '-I', HERE / 'scratch_env.py', __file__, '--tool', copy,
                                   '--only', case], capture_output=True, text=True, timeout=MUTANT_BOUND)
            lines = done.stdout.splitlines()
            line = next((seen for seen in lines if seen == f'FAIL {name}' or seen.startswith(f'FAIL {name}: ')), None)
            seen = any(x.startswith(('ok  ', 'FAIL ')) for x in lines)
            verdict = 'killed by its check' if line else 'survived' if seen else 'broken: no check ran'
        except subprocess.TimeoutExpired:
            verdict = f'hung past {MUTANT_BOUND} s'
        check(f'mutant {rule!r}: {name!r} fails under it ({verdict})', verdict == 'killed by its check')


def main():
    with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as tmp:
        for name, case in CASES.items():
            if ONLY in (None, name):
                (Path(tmp) / name).mkdir()
                try:
                    case(Path(tmp) / name)
                except Exception as error:  # a crash fails its case by name, so a mutant's verdict reads it
                    check(f'{name} ran to its end', False, repr(error))
                if name == 'held_cases' and failed:
                    break  # nothing runs outside a scratch environment
        if ONLY is None and failed:
            print('the mutants run only once the checks pass')
        elif ONLY is None:
            mutant_runs(Path(tmp))
    print('FAILED' if failed else 'all passed')
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
