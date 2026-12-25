"""Self-test for the gate scripts' end on a failure (tests/klipper/*_gates.sh): each runs in a scratch tree beside a stand-in
tests/harness/run.sh that writes a known line to its stderr and fails, as podman or a probe would. set -e then
ends the script, and its EXIT trap must print what the probes wrote to stderr, keep the failing status and remove its
scratch, so a session's report holds the error's text. Nothing runs a container; the real tree is only read. Mutants:
MUTANTS, each the old trap back in one script's scratch copy (refused unless its text occurs once), judged by its check.
usage: python3 -I tests/harness/scratch_env.py tests/klipper/gates_selftest.py"""
import os, runpy, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
held = runpy.run_path(str(ROOT / 'tests/harness/scratch_env.py'))['held']
SCRIPTS = sorted(p.name for p in HERE.glob('*_gates.sh'))
LINE = 'k2 stand-in probe failed: no such image'
STAND_IN = f'#!/bin/bash\necho "{LINE}" >&2\nexit 3\n'
NEW = ('''  trap 'status=$?; [ "$status" = 0 ] || cat -- "$OUT/stderr" >&2 2>/dev/null; '''
       '''rm -rf -- "$OUT"; exit "$status"' EXIT''')
OLD = '''  trap 'rm -rf -- "$OUT"' EXIT'''
failed = 0


def check(name, ok, detail=''):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}' + (f': {detail}' if detail and not ok else ''), flush=True)


def ended(scratch, name, text):
    """The script's text run as tests/klipper/<name> in a scratch tree, tests/harness/run.sh a failing stand-in: (exit status,
    stderr, what its mktemp left in the tree's TMPDIR)."""
    tree = Path(tempfile.mkdtemp(dir=scratch))
    (tree / 'tests/klipper').mkdir(parents=True)
    (tree / 'tests/harness').mkdir()
    (tree / 'tmp').mkdir()
    (tree / 'tests/klipper' / name).write_text(text)
    (tree / 'tests/harness/run.sh').write_text(STAND_IN)
    (tree / 'tests/harness/run.sh').chmod(0o755)
    done = subprocess.run(['bash', tree / 'tests/klipper' / name, 'py'], capture_output=True, text=True, timeout=60,
                          env={**os.environ, 'TMPDIR': str(tree / 'tmp')})
    left = sorted(p.name for p in (tree / 'tmp').iterdir())
    shutil.rmtree(tree)
    return done.returncode, done.stderr, left


def name_of(script):
    return f'{script} failing at its first probe: the probes\' stderr printed, exit 3 kept, its scratch removed'


def script_cases(scratch):
    for script in SCRIPTS:
        status, err, left = ended(scratch, script, (HERE / script).read_text())
        check(name_of(script), status == 3 and LINE in err and not left, f'exit {status}, left {left}, {err[-300:]!r}')


MUTANTS = [(script, 'the failing run\'s stderr printed', NEW, OLD) for script in SCRIPTS]


def mutant_runs(scratch):
    for script, rule, text, broken in MUTANTS:
        source = (HERE / script).read_text()
        if source.count(text) != 1:
            check(f'mutant {script} {rule!r}: refused, its text occurs {source.count(text)} times', False)
            continue
        status, err, left = ended(scratch, script, source.replace(text, broken))
        killed = not (status == 3 and LINE in err and not left)
        check(f'mutant {script} {rule!r}: {name_of(script)!r} fails under it '
              f'({"killed by its check" if killed else "survived"})', killed)


def main():
    faults = held(os.environ)
    check('the environment holds: HOME, the XDG roots and TMPDIR in a scratch root', not faults, '; '.join(faults))
    if faults:
        return 1
    with tempfile.TemporaryDirectory() as tmp:
        check(f'the gate scripts found: {", ".join(SCRIPTS)}', len(SCRIPTS) == 5)
        script_cases(Path(tmp))
        if failed:
            print('the mutants run only once the checks pass')
        else:
            mutant_runs(Path(tmp))
    print('FAILED' if failed else 'all passed')
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
