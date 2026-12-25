"""Self-test for pace_class.py on synthetic multi-party pacer logs, in pacer_lag_selftest.py's shape: each case states
the class it must print last, a line it must print besides, and pace_class.py's exit status, which must also agree with
pacer_lag.py's on the same run (0 valid, 1 invalid). One more case runs a copy of pacer_lag.py that calls every run
invalid, which must class as unexplained.

usage: python3 tests/emulator/pace_class_selftest.py
"""
import datetime, os, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).parent
R, START = 0.33, datetime.datetime(2026, 10, 9, 12, 0)
LINKS = ('mcu', 'nozzle_mcu', 'rpi')


def pacer_log(run, party, seconds, shifts, offset, final):
    """party's .renode.log: `seconds` pacer lines paced at R from START plus `offset` s, line i moved by shifts[i] s
    (second i then R x that behind), and the final ratio line or not; its mtime 1 s after the last line."""
    times = [START + datetime.timedelta(seconds=offset + i / R + shifts.get(i, 0)) for i in range(seconds)]
    lines = [f'[{t:%H:%M:%S}.{t.microsecond // 100:04d}]  [INFO] {party}/gpioPortB.pacer: virtual {i + 1}.0 s, '
             f'host {i / R:.1f} s: 0 of 10000 syncs behind' for i, t in enumerate(times)]
    if final and times:
        lines.append(f'[{times[-1]:%H:%M:%S}.0000]  [INFO] {party}/gpioPortB.pacer: ratio {R}: 1 syncs')
    log = run / f'{party}.renode.log'
    log.write_text('\n'.join(lines) + '\n')
    written = (times[-1] if times else START).timestamp() + 1
    os.utime(log, (written, written))


def relay_logs(run, silence):
    """mcu, nozzle_mcu and rpi relay logs over 60 wall s from START, reading in turn every 0.05 s, every other read a
    host write; none for `silence` s from 30 s on, then all three reading again within 0.01 s (pacer_lag.py's shared
    relay stall from 2.5 s)."""
    for i, link in enumerate(LINKS):
        reads = sorted([n / 20 for n in range(i, 1200, 3) if n <= 600 or n / 20 > 30 + silence + 0.01]
                       + [30 + silence + i * 0.005])
        log = run / f'{link}.log'
        log.write_text(''.join(f'{t:.6f} {">" if k % 2 == 0 else "<"} {"00" * 8}\n' for k, t in enumerate(reads)))
        written = START.timestamp() + reads[-1]
        os.utime(log, (written, written))


def block(seq):
    """A msgblock with seq byte 0x10 | seq and no payload, its CRC bytes zero (pacer_lag.py does not check them)."""
    return bytes([5, 0x10 | seq, 0, 0, 0x7e])


# the MCU acks blocks 0 and 1, then waits for block 2 while the host resends it 3 times: pacer_lag.py's lost link
LOST = [(1.0, '>', block(0)), (1.01, '<', block(1)), (1.02, '>', block(1)), (1.03, '>', block(2)),
        (1.04, '<', block(2)), (1.4, '>', b'\x7e' + block(2)), (2.2, '>', b'\x7e' + block(2)),
        (3.8, '>', b'\x7e' + block(2))]


def run_dir(root, name, parties=None, seconds=40, klippy=10, final=True, command=True, relays=None, link=(),
            ends=None):
    """A run of `parties` {party: (shifts, wall offset s)} (mcu and mot83 unmoved by default), klippy starting just
    after line `klippy`; relay logs silent `relays` s together if given; an mcu relay log of `link`'s reads if given;
    relays.txt with each relay's origin and the exit statuses `ends` if given."""
    run = Path(root) / name
    run.mkdir()
    for party, (shifts, offset) in (parties if parties is not None else {'mcu': ({}, 0), 'mot83': ({}, 0)}).items():
        pacer_log(run, party, seconds, shifts, offset, final)
    if command:
        (run / 'command.txt').write_text('')
        started = (START + datetime.timedelta(seconds=klippy / R)).timestamp() + 0.5
        os.utime(run / 'command.txt', (started, started))
    if relays is not None:
        relay_logs(run, relays)
    if link:
        (run / 'mcu.log').write_text(''.join(f'{t:.6f} {way} {data.hex()}\n' for t, way, data in link))
    if ends is not None:
        (run / 'relays.txt').write_text(''.join(f'{link} origin {START.timestamp():.6f}\n' for link in LINKS)
                                        + ''.join(f'{link} exit {status}\n' for link, status in ends.items()))
    return run


BEHIND_132 = 0.04  # s a line moves for its second to fall 1.32 % behind at R
BEHIND_066, BEHIND_040 = 0.02, 0.0121  # 0.66 % and 0.40 %: over and under the shared spans' 0.5 %
CASES = [
    # (name, run_dir arguments, --partial, exit status, class, a line besides)
    # by hand: the last line at 39 / R s, klippy at 10 / R + 0.5 s, so 87.38 wall s, 0.0243 h
    ('paced exactly: valid, its exposure printed', {}, False, 0, 'valid',
     "exposure: 0.0243 wall h from klippy's start"),
    # by hand: mot83's last line at (3 + 39) / R s, so 96.47 wall s after klippy's start, 0.0268 h
    ("mot83 paced 3 virtual s after mcu: valid, the exposure to the last party's end",
     {'parties': {'mcu': ({}, 0), 'mot83': ({}, 3 / R)}}, False, 0, 'valid',
     "exposure: 0.0268 wall h from klippy's start"),
    ('mcu 1.32 % and mot83 0.66 % behind in the same wall second, under --partial: shared, its span printed',
     {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({20: BEHIND_066}, 0)}}, True, 1, 'shared',
     'shared spans: 1, 26.8-29.8'),
    ('mcu 0.66 % and mot83 0.66 % behind together, under 1 %: valid, its span still printed',
     {'parties': {'mcu': ({20: BEHIND_066}, 0), 'mot83': ({20: BEHIND_066}, 0)}}, False, 0, 'valid',
     'shared spans: 1, 26.8-29.8'),
    ('mcu one second 1.32 % behind, alone: pacing', {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({}, 0)}},
     False, 1, 'pacing', "mcu: 1.32% behind in the second to virtual 21.0 s, 26.8-29.8 wall s from klippy's start, "
     'single'),
    ('mcu 1.32 % and mot83 0.66 % behind in the same wall second: shared',
     {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({20: BEHIND_066}, 0)}}, False, 1, 'shared',
     'shared spans: 1, 26.8-29.8'),
    ('mcu 1.32 % with mot83 only 0.40 % behind beside it: pacing',
     {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({20: BEHIND_040}, 0)}}, False, 1, 'pacing',
     'shared spans: 0'),
    ('mot83 0.66 % behind ten seconds after mcu: pacing',
     {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({30: BEHIND_066}, 0)}}, False, 1, 'pacing',
     'shared spans: 0'),
    # mot83's lines start 3 virtual s later in wall time, so its line 17 ends when mcu's line 20 does: shared by wall
    # time, three virtual seconds apart
    ('mot83 slow in the same wall second, three virtual seconds apart: shared',
     {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({17: BEHIND_066}, 3 / R)}}, False, 1, 'shared',
     'shared spans: 1, 26.8-29.8'),
    ('two over 1 %, one shared and one alone: pacing',
     {'parties': {'mcu': ({20: BEHIND_132, 30: BEHIND_132}, 0), 'mot83': ({20: BEHIND_066}, 0)}}, False, 1, 'pacing',
     "mcu: 1.32% behind in the second to virtual 31.0 s, 57.1-60.1 wall s from klippy's start, single"),
    ('relays silent 3 s together, every party paced: shared', {'relays': 3}, False, 1, 'shared', 'shared spans: 0'),
    ("relays silent together and mcu 1.32 % behind before klippy's start: shared, the start-up second not counted",
     {'parties': {'mcu': ({5: BEHIND_132}, 0), 'mot83': ({}, 0)}, 'relays': 3}, False, 1, 'shared', 'shared spans: 0'),
    ('relays silent 2 s together, under the 2.5 s: valid', {'relays': 2}, False, 0, 'valid', ''),
    ('mcu link lost, and mcu 1.32 % behind alone: link_lost',
     {'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({}, 0)}, 'link': LOST}, False, 1, 'link_lost', ''),
    ('nozzle_mcu capture ended 3: capture_incomplete', {'ends': {'mcu': 0, 'nozzle_mcu': 3, 'rpi': 0}}, False, 1,
     'capture_incomplete', ''),
    ('no final ratio line: incomplete', {'final': False}, False, 1, 'incomplete',
     "mcu: no second after klippy's start or no final ratio line"),
    ('no final ratio line, judged --partial with mcu 1.32 % behind alone: pacing',
     {'final': False, 'parties': {'mcu': ({20: BEHIND_132}, 0), 'mot83': ({}, 0)}}, True, 1, 'pacing', ''),
    ('no final ratio line, judged --partial: valid', {'final': False}, True, 0, 'valid', ''),
    ('a party without pacer lines: incomplete', {'parties': {'mcu': ({}, 0), 'mot83': ({}, 0)}, 'seconds': 0}, False,
     1, 'incomplete', 'mcu: no pacer lines'),
    ('no command.txt: incomplete, pacer_lag.py not run', {'command': False}, False, 1, 'incomplete',
     'klippy not started: no command.txt'),
    ('no command.txt under --partial: incomplete, pacer_lag.py not run', {'command': False}, True, 1, 'incomplete',
     'klippy not started: no command.txt'),
    ('no party: incomplete, pacer_lag.py not run', {'parties': {}}, False, 1, 'incomplete', 'no party: no .renode.log'),
]
NOT_RUN = ('no command.txt', 'no party')


def last_line(done):
    lines = done.stdout.splitlines()
    return lines[-1] if lines else '', lines


failed = 0
with tempfile.TemporaryDirectory() as tmp:
    for number, (name, arguments, partial, status, wanted, line) in enumerate(CASES):
        run = run_dir(tmp, str(number), **arguments)
        flag = ['--partial'] if partial else []
        done = subprocess.run([sys.executable, HERE / 'pace_class.py', *flag, str(run), str(R)], capture_output=True,
                              text=True)
        lag = subprocess.run([sys.executable, HERE / 'pacer_lag.py', *flag, str(run), str(R)], capture_output=True,
                             text=True)
        got, lines = last_line(done)
        agrees = name.startswith(NOT_RUN) or lag.returncode == done.returncode
        ok = (done.returncode == status and got == f'class: {wanted}' and (not line or line in lines) and agrees
              and not done.stderr)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {done.returncode} (want {status}, pacer_lag.py '
              f'{lag.returncode}), {got!r} (want class {wanted})'
              + (f', {line!r} {"printed" if line in lines else "missing"}' if line else '')
              + (f', stderr {done.stderr.strip()!r}' if done.stderr else ''))
    # a reason to call a run invalid that pace_class.py does not know: pacer_lag.py's copy calls every run invalid
    copies = Path(tmp) / 'copies'
    copies.mkdir()
    shutil.copy(HERE / 'pace_class.py', copies)
    source = (HERE / 'pacer_lag.py').read_text()
    forced = source.replace('    invalid = False\n', '    invalid = True\n', 1)
    (copies / 'pacer_lag.py').write_text(forced)
    done = subprocess.run([sys.executable, copies / 'pace_class.py', str(run_dir(tmp, 'forced')), str(R)],
                          capture_output=True, text=True)
    got, _ = last_line(done)
    ok = forced != source and done.returncode == 1 and got == 'class: unexplained'
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} pacer_lag.py invalid for a reason pace_class.py does not know: exit '
          f'{done.returncode} (want 1), {got!r} (want class unexplained)')
    for args in ([], ['--partial'], ['run'], ['run', 'x'], ['run', '0.1', 'extra'], ['--cpu-max', 'run', '0.1']):
        done = subprocess.run([sys.executable, HERE / 'pace_class.py', *args], capture_output=True, text=True)
        ok = done.returncode == 2 and done.stderr.startswith('usage: pace_class.py ')
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} arguments {args}: exit {done.returncode} (want 2 with the usage)')
sys.exit(failed > 0)
