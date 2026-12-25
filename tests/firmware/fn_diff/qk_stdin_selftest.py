"""Check qk_diff.py's Renode start, renode_console(): Renode idling 30 s may grow its peak working set at most LIMIT
over the reading at 3 s, and a script that fails must still end Renode. Mutants on copies of qk_diff.py: a DEVNULL stdin
must grow past LIMIT, and a stdin without the 'quit' must leave the failed script's Renode running to the timeout.
usage: K2_SLOT_HELD=1 python3 tests/firmware/fn_diff/qk_stdin_selftest.py   (exit 0 all hold, 1 one fails, 2
         outside the slot); scratch under $TMPDIR. Prints each growth in bytes.
"""
import importlib.util
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = HERE / 'qk_diff.py'
HELD, DEVNULL = 'stdin=r,', 'stdin=subprocess.DEVNULL,'
QUIT = "        os.write(w, b'quit\\n')\n"
LIMIT = 64 << 20  # bytes; a DEVNULL stdin grew about 36 MB/s, near 1 GB over the idle
IDLE = ("python \"import clr, time; clr.AddReference('System.Diagnostics.Process'); import System; "
        "p = System.Diagnostics.Process.GetCurrentProcess(); time.sleep(3); p.Refresh(); a = p.WorkingSet64; "
        "time.sleep(30); p.Refresh(); f = open(r'{out}', 'w'); f.write('%d %d' % (a, p.PeakWorkingSet64)); f.close()\""
        '\nquit\n')
FAILING = 'no_such_command\n'  # an error stops the script at the prompt, so no quit of its own runs


def load(source, tmp, name):
    """renode_console() of that qk_diff source, or None when it does not load."""
    tool = tmp / f'{name}.py'
    tool.write_text(source)
    spec = importlib.util.spec_from_file_location(f'qk_diff_{name}', tool)
    if spec is None or spec.loader is None:
        return None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.renode_console


def growth(console, tmp, name):
    """(bytes the peak working set grew over the idle, '') for Renode started by console, or (None, why)."""
    script, out = tmp / f'{name}.resc', tmp / f'{name}.txt'
    script.write_text(IDLE.format(out=out))
    text = console(script, 120)
    words = out.read_text().split() if out.exists() else []
    if len(words) != 2 or not all(w.isdigit() for w in words):
        return None, f'no reading in {out}; console tail: {text[-300:]!r}'
    return int(words[1]) - int(words[0]), ''


def ends(console, tmp, name):
    """Whether Renode started by console ends within 60 s on a script that fails."""
    script = tmp / f'{name}.resc'
    script.write_text(FAILING)
    try:
        console(script, 60)
    except subprocess.TimeoutExpired:
        return False
    return True


if 'K2_SLOT_HELD' not in os.environ:
    print('qk_stdin_selftest.py: starts Renode; set K2_SLOT_HELD=1 when nothing else that is timed runs', file=sys.stderr)
    sys.exit(2)
source, results = TOOL.read_text(), []
with tempfile.TemporaryDirectory() as d:
    tmp = Path(d)
    held = load(source, tmp, 'held')
    grew, why = growth(held, tmp, 'held') if held else (None, 'qk_diff.py does not load')
    results.append((grew is not None and grew <= LIMIT, f'held stdin: peak grew {grew} bytes over the idle '
                                                        f'(at most {LIMIT}) {why}'))
    results.append((held is not None and ends(held, tmp, 'held_failing'), 'held stdin: a failed script ends Renode'))
    devnull = load(source.replace(HELD, DEVNULL), tmp, 'devnull') if source.count(HELD) == 1 else None
    grew, why = growth(devnull, tmp, 'devnull') if devnull else (None, f'{HELD!r} is not in qk_diff.py once')
    results.append((grew is not None and grew > LIMIT, f'mutant {DEVNULL!r}: peak grew {grew} bytes '
                                                       f'(more than {LIMIT}) {why}'))
    no_quit = load(source.replace(QUIT, ''), tmp, 'no_quit') if source.count(QUIT) == 1 else None
    results.append((no_quit is not None and not ends(no_quit, tmp, 'no_quit_failing'),
                    "mutant without the 'quit': a failed script leaves Renode running to the 60 s timeout"))
for ok, line in results:
    print(f'{"ok  " if ok else "FAIL"} {line}', flush=True)
sys.exit(0 if all(ok for ok, _ in results) else 1)
