"""A harness range leaves runs without its knobs as they were: this tree's run.sh gives, in each such layout, the
Renode -e strings and podman command lines a base tree's run.sh gives, on run_selftest.py's stub renode and podman,
scratch paths and the input masked, a bare -e NAME that podman's env lacks dropped (it passes nothing). A mutant of
this run.sh (an image path, the hostname, a set variable not passed) must differ in its layout. Nothing emulated.
usage: python3 tests/emulator/run_layouts_selftest.py BASE_BOOT_DIR   (the base tree's tests/emulator, from git archive)"""
import itertools, re, sys
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_selftest import EMPTY, RUN, SENSORLESS, STANDALONE, mutated, run

USAGE = 'usage: python3 tests/emulator/run_layouts_selftest.py BASE_BOOT_DIR'
CIDFILE = re.compile(r'k2boot\.[A-Za-z0-9]+\.cid')  # run.sh's mktemp name for podman's cidfile, new each run
BARE_ENV = re.compile(r' -e ([A-Za-z_][A-Za-z0-9_]*)(?= )')  # podman's -e NAME, its value taken from podman's env
# one layout per branch of run.sh's Renode and podman wiring; K2_FAKETIME a stand-in file, since only its path and its
# sum reach run.sh's output
LAYOUTS = {
    'live': {'K2_BOOT_LIVE': '1'},
    'live rs485': STANDALONE,
    'live rs485 e_stall': {**STANDALONE, 'K2_BOOT_E_STALL': '1'},
    'sensorless scale pace cyccnt': {**SENSORLESS, 'K2_BOOT_SCALE': '1', 'K2_BOOT_PACE': '0.08',
                                     'K2_BOOT_CYCCNT': 'fast', 'K2_FAKETIME': str(EMPTY)},
    'cfs': {**STANDALONE, 'K2_BOOT_CFS': '1'},
    'belt': {**STANDALONE, 'K2_BOOT_BELT': '1'},
}
# (what changes, run.sh's text, its replacement, the layout that must differ, the mark its difference shows)
MUTANTS = [
    ('an image path', 'mcu.resc "$fw/mcu0_140_G32-mcu0_022_000.bin"', 'mcu.resc "$fw/mcu0_140_G32-mcu0_022_001.bin"',
     'live', 'mcu0_022_001.bin'),
    ('the container hostname', '--hostname K2Plus-0001', '--hostname K2Plus-0002', 'live rs485', 'K2Plus-0002'),
    ('a set variable not passed', 'mounts+=(-e K2_BOOT_LIVE -v', 'mounts+=(-v', 'live', 'K2_BOOT_LIVE -v'),
]


class Seen(NamedTuple):
    """What one run of run.sh handed its stubs, its scratch dir and its own dir masked."""
    exit: int | str
    renode: dict[str, str]  # each Renode -e string, by machine
    podman: list[str]


def seen(script, env):
    result = run(env, script)
    here = str(Path(script).resolve().parent)

    def mask(text):
        text = text.replace(str(result.ran_from), '<RUN>').replace(str(EMPTY), '<INPUT>').replace(here, '<BOOT>')
        return CIDFILE.sub('k2boot.<random>.cid', text)
    names = result.podman_env or set()

    def passed(line):
        """The line less each -e NAME for a name podman's env lacks: it passes nothing (podman-run(1), --env)."""
        return BARE_ENV.sub(lambda m: m[0] if m[1] in names else '', line)
    return Seen(result.code if result.ended else 'no end', {k: mask(v) for k, v in result.machines.items()},
                [passed(mask(line)) for line in result.podman or []])


def difference(base, head):
    """The first place two runs' Seen differ, '' where they agree."""
    if base.exit != head.exit:
        return f'exit {base.exit} against {head.exit}'
    for name in sorted(base.renode.keys() | head.renode.keys()):
        if base.renode.get(name) != head.renode.get(name):
            return f'machine {name}: {base.renode.get(name)!r} against {head.renode.get(name)!r}'
    for at, (a, b) in enumerate(itertools.zip_longest(base.podman, head.podman)):
        if a != b:
            return f'podman line {at + 1}: {a!r} against {b!r}'
    return ''


def vacant(both):
    """Why two equal runs prove nothing, '' where they do: run.sh did not end, or reached no Renode or podman."""
    if both.exit == 'no end':
        return 'run.sh did not end within run_selftest.RUN_LIMIT'
    return '' if both.renode and both.podman else 'nothing recorded'


def main(args):
    if len(args) != 1 or not (Path(args[0]) / 'run.sh').is_file():
        print(USAGE)
        return 2
    base_run = Path(args[0]).resolve() / 'run.sh'
    equal = killed = 0
    for layout, env in LAYOUTS.items():
        base, head = seen(base_run, env), seen(RUN, env)
        why = difference(base, head) or vacant(base)
        equal += not why
        print(f'{"ok  " if not why else "FAIL"} {layout}: exit {head.exit}, {len(head.renode)} Renode strings, '
              f'{len(head.podman)} podman lines{f" ({why})" if why else " equal"}')
    for rule, text, without, layout, mark in MUTANTS:
        with mutated('run.sh', text, without) as script:
            why = difference(seen(RUN, LAYOUTS[layout]), seen(script, LAYOUTS[layout]))
        ok = RUN.read_text().count(text) == 1 and mark in why
        killed += ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule}: layout {layout!r} differs under it '
              f'({why or "no difference"})')
    print(f'layouts: {len(LAYOUTS)}, equal {equal}; mutants: {len(MUTANTS)}, killed {killed}')
    return 0 if equal == len(LAYOUTS) and killed == len(MUTANTS) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
