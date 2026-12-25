"""Check renode/CH32IWDG.cs in Renode against CH32 RM V2.5 chapter 7 in virtual time, a machine per case spinning on a
jump while the monitor writes its IWDG: start-up writes alone never expire; a start expires (RLDR + 1) x 4 << PR / 40
kHz after it or its last feed (PR 7 as 6, RLDR 12 bits), from 0xFFF before any 0xAAAA; a key other than 0x5555
relocks; an expired core is halted. ch32v30x.repl's flash interface logs each erase and PG set. Each time within one
100 us quantum; a model dir runs its copy, and a mutant is killed by a failed check with the model's writes logged.
usage: K2_SLOT_HELD=1 python3 tests/emulator/iwdg_selftest.py [renode_dir]   (exit 2 without K2_SLOT_HELD)
"""
import os, re, subprocess, sys, tempfile
from pathlib import Path

if 'K2_SLOT_HELD' not in os.environ:
    print(f'{Path(__file__).name}: starts Renode; set K2_SLOT_HELD=1 when no other Renode run is on this machine', file=sys.stderr)
    sys.exit(2)

RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
renode_dir = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).with_name('renode')).resolve()
CTLR, PSCR, RLDR = 0x40003000, 0x40003004, 0x40003008
QUANTUM = 0.0001
STARTUP = [(CTLR, 0x5555), (PSCR, 0), (RLDR, 10), (CTLR, 0xAAAA)]  # the motor image's, as a stock run logs them
# each further case's writes before its start at 1 ms, and its one expiry in virtual s
CASES = {
    'locked': ([(CTLR, 0x5555), (RLDR, 10), (CTLR, 0x1234), (RLDR, 20), (CTLR, 0xAAAA)], 0.0021),
    'pr7': ([(CTLR, 0x5555), (PSCR, 7), (RLDR, 1), (CTLR, 0xAAAA)], 0.0138),
    'masked': ([(CTLR, 0x5555), (RLDR, 0x100A), (CTLR, 0xAAAA)], 0.0021),
    'unloaded': ([(CTLR, 0x5555), (RLDR, 10)], 0.4106),
}
# machine 'flash': FLASH_KEYR's two keys, FLASH_ADDR, PER then PER with STRT (a page erase), then PG (RM 32.4, 32.5)
FLASH = [(0x40022004, 0x45670123), (0x40022004, 0xCDEF89AB), (0x40022014, 0x08022010), (0x40022010, 0x2),
         (0x40022010, 0x42), (0x40022010, 0x1)]
FLASH_LINES = ['flash/flashInterface: erase 0x8022000 size 0x1000', 'flash/flashInterface: program mode on']


def writes(machine, pairs):
    return f'mach set "{machine}"\n' + ''.join(f'sysbus WriteDoubleWord 0x{a:X} 0x{v:X}\n' for a, v in pairs)


def script(log):
    """At t = 0 every case's start-up writes, starts at 1 ms, feeds of 'fed' every 0.5 ms to 5 ms, then a 0.42 s run."""
    lines = [f'logFile @{log}', f'path add @{renode_dir}']
    for machine in ('quiet', 'fed', 'unfed', 'slow', *CASES, 'flash'):
        lines += [f'mach create "{machine}"', 'machine LoadPlatformDescription @ch32v30x.repl',
                  'machine LoadPlatformDescription @iwdg.repl',
                  'sysbus WriteDoubleWord 0xF0020000 0x6F', 'cpu PC 0xF0020000']  # jal zero, 0: spin
    text = '\n'.join(lines) + '\n'
    text += ''.join(writes(m, STARTUP) for m in ('quiet', 'fed', 'unfed'))
    text += writes('slow', [(CTLR, 0x5555), (PSCR, 2), (RLDR, 10), (CTLR, 0xAAAA)])
    text += ''.join(writes(m, pairs) for m, (pairs, _) in CASES.items()) + writes('flash', FLASH)
    text += 'emulation RunFor "0.001"\n'
    text += ''.join(writes(m, [(CTLR, 0xCCCC)]) for m in ('fed', 'unfed', 'slow', *CASES))
    for _ in range(8):
        text += 'emulation RunFor "0.0005"\n' + writes('fed', [(CTLR, 0xAAAA)])
    text += 'emulation RunFor "0.42"\n'
    text += 'mach set "unfed"\ncpu IsHalted\nmach set "quiet"\ncpu IsHalted\nquit\n'
    return text


MUTANTS = [  # (what breaks, old text of CH32IWDG.cs or the file named last, new text[, file])
    ('expiry', 'machine.ScheduleAction(TimeInterval.FromMicroseconds', 'if(armed == 0) machine.ScheduleAction('
     'TimeInterval.FromMicroseconds'),
    ('feed', '                    counter = reload;\n                    Arm();\n', ''),
    ('prescaler', '(4UL << (int)Math.Min(prescaler, 6u))', '4UL'),
    ('halt', '            cpu.IsHalted = true;\n', ''),
    ('lock', 'unlocked = value == UnlockKey;', 'unlocked = unlocked || value == UnlockKey;'),
    ('pr7', 'Math.Min(prescaler, 6u)', 'prescaler'),
    ('mask', 'reload = value & 0xFFF;', 'reload = value;'),
    ('unloaded', '                    running = true;\n',
     '                    running = true;\n                    counter = reload;\n'),
    ('erase log', "            self.Log(LogLevel.Info, 'erase 0x%x size 0x%x' % (start, size))\n", '', 'ch32v30x.repl'),
    ('program log', "            self.Log(LogLevel.Info, 'program mode on (FLASH_CTLR 0x%x)' % value)\n",
     '            pass\n', 'ch32v30x.repl'),
]


def kills(file, text):
    """Whether a copy of the renode folder with `file` holding `text`, run as a child, fails a check with the model's
    writes in its log: a copy whose model does not load kills nothing."""
    with tempfile.TemporaryDirectory() as tmp:
        copy = Path(tmp) / 'renode'
        subprocess.run(['cp', '-r', str(renode_dir), str(copy)], check=True)
        (copy / file).write_text(text)
        child = subprocess.run([sys.executable, str(Path(__file__).resolve()), str(copy)], capture_output=True,
                               text=True, timeout=600, stdin=subprocess.DEVNULL)
    logged = re.search(r'^model writes (\d+)$', child.stdout, re.M)
    return child.returncode == 1 and 'FAIL ' in child.stdout and logged is not None and int(logged[1]) > 0


def mutants():
    """Each mutant's copy of the renode folder; killed when it fails a check with its model loaded."""
    killed = 0
    for name, old, new, *named in MUTANTS:
        file = named[0] if named else 'CH32IWDG.cs'
        source = (renode_dir / file).read_text()
        if source.count(old) != 1:
            print(f'FAIL mutant {name}: its old text occurs {source.count(old)} times')
            continue
        verdict = 'killed' if kills(file, source.replace(old, new)) else 'survived'
        killed += verdict == 'killed'
        print(f'{"ok  " if verdict == "killed" else "FAIL"} mutant {name}: {verdict}')
    control = kills('CH32IWDG.cs', (renode_dir / 'CH32IWDG.cs').read_text() + '\n}\n')
    print(f'{"FAIL" if control else "ok  "} a model that does not compile kills nothing')
    print(f'mutants: {len(MUTANTS)}, killed {killed}')
    return killed == len(MUTANTS) and not control


def main():
    with tempfile.TemporaryDirectory() as tmp:
        log = Path(tmp) / 'renode.log'
        (Path(tmp) / 'test.resc').write_text(script(log))
        result = subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{tmp}/test.resc'],
                                capture_output=True, text=True, timeout=300, stdin=subprocess.DEVNULL)
        text = log.read_text(errors='replace') if log.is_file() else ''
    expired = {m: [float(t) for t in re.findall(rf'\] {m}/iwdg: expired at ([0-9.]+) s', text)]
               for m in ('quiet', 'fed', 'unfed', 'slow', *CASES)}
    halts = {m: text.count(f'] {m}/iwdg: core halted at the reset') for m in expired}
    console = re.sub(r'\x1b\[[0-9;]*m', '', result.stdout)
    states = re.findall(r'^(True|False)\s*$', console, re.M)
    checks = [
        ('start-up writes alone: no expiry', expired['quiet'] == [] and halts['quiet'] == 0),
        ('fed every 0.5 ms to 5 ms: one expiry 1.1 ms after the last feed, one halt',
         len(expired['fed']) == 1 and 0.0061 <= expired['fed'][0] <= 0.0061 + QUANTUM and halts['fed'] == 1),
        ('unfed: one expiry 1.1 ms after the start, then the halt',
         len(expired['unfed']) == 1 and 0.0021 <= expired['unfed'][0] <= 0.0021 + QUANTUM and halts['unfed'] == 1),
        ('prescaler /16: one expiry 4.4 ms after the start',
         len(expired['slow']) == 1 and 0.0054 <= expired['slow'][0] <= 0.0054 + QUANTUM),
        ('the expired core reads halted, the quiet one not', states == ['True', 'False']),
        *((f'{name}: one expiry at {at} s', len(expired[name]) == 1 and at <= expired[name][0] <= at + QUANTUM)
          for name, (_, at) in CASES.items()),
        *((f'the flash interface logs {line.split(": ", 1)[1]!r}', f'] {line}' in text) for line in FLASH_LINES),
    ]
    for name, ok in checks:
        print(f'{"ok  " if ok else "FAIL"} {name}')
    print(f'expiries {expired}, halts {halts}, IsHalted {states}')
    print(f'model writes {text.count("/iwdg: write ")}')
    return 0 if all(ok for _, ok in checks) else 1


if __name__ == '__main__':
    status = main()
    if len(sys.argv) == 1:
        status = status or (0 if mutants() else 1)
    sys.exit(status)
