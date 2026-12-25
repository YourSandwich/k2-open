"""Check renode/MT6826S.cs in Renode, on ch32v30x.repl, which gives it to every motor board: each frame starts with
PA4 falling (GPIOA's output 4, the repl's connection), its bytes go to the encoder through the monitor's Transmit, and
the answers are read back from the console in order.
- The seven registers the images' configuration check reads answer its table, so the check passes without writing.
- The command and address bytes of every frame, a write's bytes and an unknown command's answer 0xFF: the datasheet
  keeps MISO Hi-Z there (Rev.1.1, 8.6.3-8.6.6) and the board reads it through PA6's pull-up.
- A write stores, a program acknowledges 0x55, the angle bytes follow Offset, a Jump alternates the next 16 angle
  reads, and PA4 falling restarts a frame.
Then the encoder against motor e's stock image (mot0_022 on motor.resc with scenarios/motor_e.resc, the rootfs as
run.sh's K2_ROOTFS), protection on, after klippy's discovery, address query and stall mode 2 frames: TRIALS trials of
each injection, each clearing e's error and warning words, running a seeded random 1-140 us (one protection pass is four
35 us control steps; the 10 us quantum sets the grain), injecting and reading the words 5 virtual ms later. A single
Offset step latches bit 0 about one time in four, since case 0 compares the last two samples once per pass a Jump burst
latches it every time, and nothing else (raw error word 0x1, warning words 0). Every input comes from the monitor with
the emulation stopped, so the counts repeat run to run. Then each mutant, a copy of the renode directory with one rule
of MT6826S.cs taken out, must fail its case ('ok mutant ...' lines); the burst cut to one read also against the image.

usage: K2_SLOT_HELD=1 python3 tests/emulator/mt6826s_selftest.py [renode_dir]   (exit 2 without K2_SLOT_HELD)
Needs Renode (K2_RENODE, default ~/opt/renode-1.17.0/renode) and the stock rootfs (K2_ROOTFS, default
~/k2-firmware/1.1.8.0/rootfs).
"""
import os, random, re, shutil, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from renode_stdin import held_stdin

if 'K2_SLOT_HELD' not in os.environ:
    print(f'{Path(__file__).name}: starts Renode; set K2_SLOT_HELD=1 when no other Renode run is on this machine', file=sys.stderr)
    sys.exit(2)

RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
renode_dir = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).with_name('renode')).resolve()
TABLE = {0x08: 0x0C, 0x0D: 0x01, 0x0E: 0x08, 0x11: 0x05, 0x12: 0xA0, 0xDA: 0x01, 0xEA: 0x01}
HIZ = 0xFF
FRAME = ['sysbus WriteDoubleWord 0x40010810 0x10', 'sysbus WriteDoubleWord 0x40010814 0x10']  # PA4 high, then low
JUMP = 9830  # c3_live.py's
ANGLE = [0x30, 0x03, 0x00, 0x00]
JUMPED, STILL = [HIZ, HIZ, JUMP >> 7, (JUMP & 0x7F) << 1], [HIZ, HIZ, 0x00, 0x00]
CONFIGURATION = "the configuration check's seven registers answer its table"
BURST = 'a Jump alternates the next 16 angle reads, then the angle is Offset again'
CASES = [  # (name, monitor commands before the frames, frames, the answers to each frame)
    (CONFIGURATION, [], [[0x30, r, 0] for r in TABLE], [[HIZ, HIZ, v] for v in TABLE.values()]),
    ('a write answers 0xFF and stores', [], [[0x60, 0x20, 0x5A], [0x30, 0x20, 0x00]],
     [[HIZ, HIZ, HIZ], [HIZ, HIZ, 0x5A]]),
    ('a program acknowledges 0x55 in its third byte', [], [[0xC0, 0x00, 0x00]], [[HIZ, HIZ, 0x55]]),
    ('an unknown command answers 0xFF', [], [[0xF0, 0x00, 0x00]], [[HIZ, HIZ, HIZ]]),
    ('the angle bytes follow Offset 0x1234', ['sysbus.spi1.encoder Offset 4660'], [ANGLE], [[HIZ, HIZ, 0x24, 0x68]]),
    (BURST, ['sysbus.spi1.encoder Offset 0', f'sysbus.spi1.encoder Jump {JUMP}'], [ANGLE] * 17,
     [JUMPED, STILL] * 8 + [STILL]),
    ('PA4 falling restarts a frame', [], [[0x30], [0x30, 0x0D, 0x00]], [[HIZ], [HIZ, HIZ, 0x01]]),
]
COMMAND = '                address = (data & 0xF) << 8;\n                return HiZ;\n'
ADDRESS = '                }\n                return HiZ;\n            }\n'
ONE_READ = 'a Jump lasts 16 reads'
MUTANTS = [  # (name, the rule's text, the text with the rule taken out, the case that must then fail)
    ('the command byte answers 0', COMMAND, COMMAND.replace('return HiZ;', 'return 0;'), CONFIGURATION),
    ('the address byte answers 0', ADDRESS, ADDRESS.replace('return HiZ;', 'return 0;'), CONFIGURATION),
    ('a Jump alternates its reads', '(BurstReads - burst) % 2 == 0 ? jump : 0', 'jump', BURST),
    (ONE_READ, 'private const int BurstReads = 16;', 'private const int BurstReads = 1;', BURST),
]

ROOTFS = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
IMAGE = ROOTFS / 'usr/share/klipper/fw/F008/mot0_022_C30-mot2_002_081.bin'
SCENARIO = Path(__file__).resolve().with_name('scenarios') / 'motor_e.resc'
SEED, TRIALS = 20261112, 200
SYS = 0x20001E98  # mot0_022's system object, its registry's base (0x6878-0x73c0)
READY, MODE, PROTECT = SYS + 0x42, SYS + 0x32, SYS + 0x3F4  # init done, stall mode (id 11), protect_en (id 173)
WORDS = SYS + 0x428, SYS + 0x42C, SYS + 0x438, SYS + 0x43C  # raw error, error, raw warning, warning
# klippy's first frames on e's link: the discovery broadcast, the address query, stall mode 2
FRAMES = ['f7ff04000e0189', 'f78104000e0280', 'f7810400110214']
INJECT = {'burst': [f'sysbus.spi1.encoder Jump {JUMP}'], 'step': [f'sysbus.spi1.encoder Offset {JUMP}']}
UNDO = {'burst': [], 'step': ['sysbus.spi1.encoder Offset 0']}


def answers(folder):
    """Every case's answers, frame by frame, with the encoder from folder: {case name: [[byte]]}."""
    # errors only: Renode prints a warning of the encoder's into the middle of an answer or an echoed command
    commands = ['logLevel 3', f'path add @{folder}', 'mach create "t"', 'machine LoadPlatformDescription @ch32v30x.repl',
                'sysbus WriteDoubleWord 0x40010800 0x44434444']  # PA4 a push-pull output, the rest as at reset
    for _, setup, frames, _ in CASES:
        commands += setup
        for frame in frames:
            commands += FRAME + [f'sysbus.spi1.encoder Transmit {byte:#04x}' for byte in frame]
    data = ('\n'.join(commands + ['quit']) + '\n').encode()
    with held_stdin() as (r, w):
        renode = subprocess.Popen([RENODE, '--disable-gui', '--console'], stdin=r, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, text=True)
        while data:
            data = data[os.write(w, data):]
        try:
            stdout = renode.communicate(timeout=300)[0]
        except subprocess.TimeoutExpired:
            renode.kill()
            raise
    text = re.sub(r'\x1b\[[0-9;]*m|\r', '', stdout)
    values = [int(m[1], 16) for m in re.finditer(r'^(?:\(\w+\) )?(0x[0-9A-Fa-f]{1,2})$', text, re.M)]
    got = {}
    for name, _, frames, _ in CASES:
        got[name] = []
        for frame in frames:
            got[name].append(values[:len(frame)])
            values = values[len(frame):]
    return got


def trials(folder, tmp, kinds):
    """The image with the encoder from folder, TRIALS trials of each kind in order, phases from SEED: (init done,
    stall mode, protect_en) once ready, and {kind: [(raw error, error, raw warning, warning, angle reads)]}; a short
    list when Renode gave fewer reads."""
    tmp.mkdir()
    reads = tmp / 'reads.txt'
    note = f"python \"with open('{reads}', 'a') as f: bus = monitor.Machine.SystemBus; print >>f, "
    script = [f'$name="e"; $image=@{IMAGE}; $pty=@{tmp / "e.pty"}; $log=@{tmp / "e.log"}; $scenario=@{SCENARIO}',
              f'include @{folder / "motor.resc"}', 'emulation RunFor "5"']
    for frame in FRAMES:
        script += [f'sysbus.usart3 WriteChar {byte:#04x}' for byte in bytes.fromhex(frame)] + ['emulation RunFor "0.5"']
    script += ['emulation SetGlobalQuantum "0.00001"',  # the PROBE pair's (sensorless.resc:49)
               note + f"'ready', bus.ReadWord({READY:#x}), bus.ReadWord({MODE:#x}), bus.ReadWord({PROTECT:#x})\""]
    rng = random.Random(SEED)
    for kind in kinds:
        for _ in range(TRIALS):
            script += [f'sysbus WriteDoubleWord {word:#x} 0' for word in WORDS]
            script += [f'emulation RunFor "{rng.randint(1, 140) / 1e6:.6f}"',
                       note + "'before', monitor.Machine['sysbus.spi1.encoder'].AngleReads\"",
                       *INJECT[kind], 'emulation RunFor "0.005"',
                       note + "'after', " + ', '.join(f'bus.ReadDoubleWord({word:#x})' for word in WORDS)
                       + ", monitor.Machine['sysbus.spi1.encoder'].AngleReads\"", *UNDO[kind],
                       'emulation RunFor "0.005"']
    (tmp / 'trials.resc').write_text('\n'.join(script + ['quit']) + '\n')
    with held_stdin(b'quit\n') as (r, _):
        subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{tmp / "trials.resc"}'],
                       stdin=r, capture_output=True, timeout=1800)
    rows = [line.split() for line in reads.read_text().splitlines()] if reads.exists() else []
    ready = tuple(int(v) for v in rows[0][1:]) if rows and rows[0][0] == 'ready' else ()
    outcomes, before = [], 0
    for row in rows[1:]:
        if row[0] == 'before':
            before = int(row[1])
        else:
            *words, after = (int(v) for v in row[1:])
            outcomes.append((*words, after - before))
    return ready, {kind: outcomes[n * TRIALS:(n + 1) * TRIALS] for n, kind in enumerate(kinds)}


def report(ok, text):
    print(f'{"ok  " if ok else "FAIL"} {text}')
    return not ok


failed = 0
for name, value in answers(renode_dir).items():
    want = next(w for n, _, _, w in CASES if n == name)
    failed += report(value == want, f'{name}: {value} (want {want})')
with tempfile.TemporaryDirectory() as tmp:
    ready, outcome = trials(renode_dir, Path(tmp) / 'image', ['burst', 'step'])
    failed += report(ready == (1, 2, 0x00FF), f'mot0_022 ready for the trials: init done, stall mode and protect_en '
                                             f'{ready} (want (1, 2, 255))')
    burst, step = outcome['burst'], outcome['step']
    hits = sum(raw & 1 for raw, *_ in burst)
    clean = all(tuple(words) == (1, 1, 0, 0) for *words, _ in burst)
    failed += report(len(burst) == TRIALS and hits == TRIALS and clean,
                     f'burst: {hits} of {len(burst)} (seed {SEED}); raw error, error, raw warning and warning words '
                     f'{sorted({tuple(words) for *words, _ in burst})} (want {TRIALS} of {TRIALS}, only (1, 1, 0, 0))')
    hits = sum(raw & 1 for raw, *_ in step)
    failed += report(len(step) == TRIALS and 0.15 <= hits / TRIALS <= 0.35,
                     f'single step: {hits} of {len(step)} (seed {SEED}) (want about 1 in 4, 0.15-0.35)')
    counts = [reads for *_, reads in burst + step]
    failed += report(len(counts) == 2 * TRIALS and min(counts) >= 100,
                     f'the encoder was read in every trial: {min(counts, default=0)} to {max(counts, default=0)} '
                     'angle reads in a trial (want at least 100: 5 ms at 28.57 kHz is 143)')
    source = (renode_dir / 'MT6826S.cs').read_text()
    for name, text, without, case in MUTANTS:
        copy = Path(tmp) / name.replace(' ', '_')
        shutil.copytree(renode_dir, copy)
        (copy / 'MT6826S.cs').write_text(source.replace(text, without, 1))
        want = next(w for n, _, _, w in CASES if n == case)
        got = answers(copy)[case]
        failed += report(source.count(text) == 1 and got != want, f'mutant {name!r}: case {case!r} fails under it: '
                                                                     f'{got}')
        if name == ONE_READ:
            _, outcome = trials(copy, Path(tmp) / 'one_read', ['burst'])
            hits = sum(raw & 1 for raw, *_ in outcome['burst'])
            failed += report(len(outcome['burst']) == TRIALS and hits < TRIALS,
                             f'mutant {name!r} against mot0_022: burst {hits} of {len(outcome["burst"])} (seed {SEED}) '
                             f'(want {TRIALS} trials, fewer than {TRIALS} hits)')
sys.exit(failed > 0)
