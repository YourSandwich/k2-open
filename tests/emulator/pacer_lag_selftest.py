"""Self-test for pacer_lag.py on synthetic pacer and relay logs and klippy.log Stats lines: each case states the exit
status, the last line it must print and a line it must print besides, then any options it passes.

usage: python3 tests/emulator/pacer_lag_selftest.py
"""
import datetime, os, subprocess, sys, tempfile
from pathlib import Path

LAG = Path(__file__).with_name('pacer_lag.py')
R, START = 0.33, datetime.datetime(2026, 10, 9, 12, 0)


def relay_logs(run, silence, spread=0.01, starts=(0, 0, 0), writes_end=float('inf'), lags=(0, 0, 0), origins=False,
               ends={}, closed=0):
    """mcu, nozzle_mcu and rpi relay logs over 60 wall s from START, the links reading in turn every 0.05 s, so quiet
    traffic resumes on one link; no read for `silence` wall s from 30 s on, then the links reading `spread` s apart;
    each relay stamping from START + its `starts` entry, its log's mtime `lags` s after its last read (a capture written
    behind); mcu's host writes ending at `writes_end` s; relays.txt with each relay's origin line if `origins`, and
    an exit line for each of `ends`; after nozzle_mcu's last read, `closed` s of reads with no data every 0.01 s (its
    MCU side gone), the log's mtime the last of them."""
    if origins or ends:
        with open(run / 'relays.txt', 'w') as record:
            for i, link in enumerate(('mcu', 'nozzle_mcu', 'rpi') if origins else ()):
                record.write(f'{link} origin {START.timestamp() + starts[i]:.6f}\n')
            record.writelines(f'{name} exit {status}\n' for name, status in ends.items())
    for i, link in enumerate(('mcu', 'nozzle_mcu', 'rpi')):
        reads = [n / 20 for n in range(i, 1200, 3) if n <= 600 or n / 20 > 30 + silence + spread]
        reads = sorted(reads + [30 + silence + i * spread / 2])
        start = START.timestamp() + starts[i]
        lines = []
        for k, t in enumerate(reads):
            host = k % 2 == 0 and (link != 'mcu' or t < writes_end)
            lines.append(f'{START.timestamp() + t - start:.6f} {">" if host else "<"} {"00" * 8}\n')
        last = reads[-1]
        for k in range(1, round(closed * 100) + 1 if link == 'nozzle_mcu' else 1):
            last = reads[-1] + k / 100
            lines.append(f'{START.timestamp() + last - start:.6f} < \n')
        log = run / f'{link}.log'
        log.write_text(''.join(lines))
        written = START.timestamp() + last + lags[i]
        os.utime(log, (written, written))


def block(seq, payload=b''):
    """A msgblock with seq byte 0x10 | seq, its CRC bytes zero (pacer_lag.py does not check them)."""
    return bytes([5 + len(payload), 0x10 | seq]) + payload + b'\0\0\x7e'


def run_dir(root, name, seconds=40, klippy=10, shifts={}, final=True, tail='', command=True, relays=None, stats=(),
            swaps=False, mcu_link=()):
    """A one-party run: `seconds` pacer lines paced exactly at R, klippy starting just after line `klippy`, a line's
    stamp moved by `shifts`, the final ratio line or not, a partly written last line `tail`, relay logs from
    relay_logs(`relays`) if given, klippy.log with a Stats line per (klippy s, cputime) of `stats` between other lines,
    a swaps.txt listing a swap if `swaps`, and an mcu relay log of `mcu_link`'s reads (relay s, way, data) alone."""
    run = Path(root) / name
    run.mkdir()
    times = [START + datetime.timedelta(seconds=i / R + shifts.get(i, 0)) for i in range(seconds)]
    lines = [f'[{t:%H:%M:%S}.{t.microsecond // 100:04d}]  [INFO] mcu/gpioPortB.pacer: virtual {i + 1}.0 s, '
             f'host {i / R:.1f} s: 0 of 10000 syncs behind' for i, t in enumerate(times)]
    if final:
        lines.append(f'[{times[-1]:%H:%M:%S}.0000]  [INFO] mcu/gpioPortB.pacer: ratio {R}: 1 syncs')
    log = run / 'mcu.renode.log'
    log.write_text('\n'.join(lines) + '\n' + tail)
    written = times[-1].timestamp() + 1
    os.utime(log, (written, written))
    if command:
        (run / 'command.txt').write_text('')
        started = times[klippy].timestamp() + 0.5
        os.utime(run / 'command.txt', (started, started))
    if relays:
        relay_logs(run, **relays)
    if stats:
        (run / 'klippy.log').write_text(''.join(
            '[INFO] 2026-10-09 12:00:00,000 [root] [toolhead:record_z_pos:406] record_z_pos:5.0\n'
            f'[INFO] 2026-10-09 12:00:00,000 [root] [statistics_ext:generate_stats:69] Stats {t:.1f}: gcodein=0  mcu: '
            f'mcu_awake=0.003 bytes_retransmit=0 sysload=21.85 cputime={c:.3f} memavail=1802444\n' for t, c in stats))
    if swaps:
        (run / 'swaps.txt').write_text('box_wrapper.py replaces /usr/share/klipper/klippy/extras/box_wrapper.so\n')
    if mcu_link:
        (run / 'mcu.log').write_text(''.join(f'{t:.6f} {way} {data.hex()}\n' for t, way, data in mcu_link))
    return run


IN_PROGRESS = '[12:02:00.0000]  [INFO] mcu/gpioPortB.pacer: virtual 41.0 s, host 121.'
# a line no Renode wrote, its hour past int()'s 4300 digits and its virtual second no number: not a pacer line
HOSTILE = (f'[{"1" * 5000}:00:00.0000]  [INFO] mcu/gpioPortB.pacer: virtual 4.1.1 s, host 1.0 s: 0 of 10000 syncs '
           'behind\n')
STALL_AT_30 = 'relays: largest silence released together 3.00 wall s at 12:00:30, 1 of at least 2.5 s'
ENDED_0 = {'mcu': 0, 'nozzle_mcu': 0, 'rpi': 0}
# by hand, in real CPU s per klippy s: 0.066 cputime over R 0.33 is 0.2 real CPU s, over 10 klippy s 0.0200 (0.0066
# with "/ r" dropped); the first line's cputime is klippy's start-up, outside the span
STATS = [(100.0, 1.0), (105.0, 1.033), (110.0, 1.066)]
CPU = 'klippy CPU: 0.2 s over 10.0 klippy s, 0.0200 per klippy s'
BOUND = (STATS[-1][1] - STATS[0][1]) / R / (STATS[-1][0] - STATS[0][0])  # the rate itself, as pacer_lag.py computes it
# the MCU acks block 0, then 1, so it waits for block 2, which the host sent before that ack
SYNCED = [(1.0, '>', block(0)), (1.01, '<', block(1)), (1.015, '>', block(1)), (1.02, '>', block(2)),
          (1.03, '<', block(2))]
# block 2 resent, each copy after a sync byte as klippy's retransmits are, the MCU reporting between them
RESENT = [(1.4, '>', b'\x7e' + block(2)), (1.5, '<', block(2, b'\x01')), (2.2, '>', b'\x7e' + block(2)),
          (3.8, '>', b'\x7e' + block(2))]
# block 2 acked after its 3 resends, then block 3 sent and its 4 resends read at once, acked 0.02 s after its first send
RECOVERED = SYNCED + RESENT + [(5.2, '<', block(3)), (5.3, '>', block(3)), (5.31, '>', (b'\x7e' + block(3)) * 4),
                               (5.32, '<', block(4))]
# blocks 0-15 each acked before the next, block 0 again, then block 1 nak'd, resent once and acked
WRAPPED = ([(1.0, '>', block(0)), (1.01, '<', block(1))]
           + [read for k in range(1, 17) for read in ((1 + k / 10, '>', block(k % 16)),
                                                     (1.05 + k / 10, '<', block((k + 1) % 16)))]
           + [(2.8, '>', block(1)), (2.81, '<', block(1)), (2.82, '>', b'\x7e' + block(1)), (2.85, '<', block(2))])
CASES = [
    # (name, run_dir arguments, --partial, exit status, last line, a line besides, options...)
    ('finished, paced, no relay logs', {}, False, 0, 'valid', 'relays: no relay logs'),
    ('finished, one second 1.32 % behind', {'shifts': {20: 0.04}}, False, 1, 'invalid', ''),
    ('finished, read as partial', {}, True, 0, 'valid so far', ''),
    ('finished, a hostile line after the last', {'tail': HOSTILE}, False, 0, 'valid', ''),
    ('in progress, no final line, a line half written', {'final': False, 'tail': IN_PROGRESS}, True, 0, 'valid so far',
     ''),
    ('in progress, one second 1.32 % behind', {'final': False, 'tail': IN_PROGRESS, 'shifts': {20: 0.04}}, True, 1,
     'invalid', ''),
    ('in progress, judged as finished', {'final': False, 'tail': IN_PROGRESS}, False, 1, 'invalid', ''),
    ('klippy just started, no second after it yet', {'final': False, 'klippy': 39}, True, 0, 'valid so far', ''),
    ('before klippy starts', {'final': False, 'command': False}, True, 0, 'klippy not started', ''),
    ('relays silent 3 s, released together', {'relays': {'silence': 3}}, False, 1, 'invalid', STALL_AT_30),
    ('relays silent 3 s, released 0.5 s apart', {'relays': {'silence': 3, 'spread': 0.5}}, False, 0, 'valid',
     'relays: no silence released together'),
    ('relays silent 2 s, released together', {'relays': {'silence': 2}}, False, 0, 'valid',
     'relays: largest silence released together 2.00 wall s at 12:00:30, 0 of at least 2.5 s'),
    ('relays started 0.7 and 1.3 s after mcu, silent 3 s together', {'relays': {'silence': 3, 'starts': (0, 0.7, 1.3)}},
     False, 1, 'invalid', STALL_AT_30),
    ("relays silent 3 s together after mcu's last host write", {'relays': {'silence': 3, 'writes_end': 20}}, False, 0,
     'valid', 'relays: no silence released together'),
    ('in progress, relays silent 3 s together so far', {'final': False, 'tail': IN_PROGRESS, 'relays': {'silence': 3}},
     True, 1, 'invalid', STALL_AT_30),
    ("relays.txt's origins, mcu's capture written 5 s behind, silent 3 s together",
     {'relays': {'silence': 3, 'lags': (5, 0, 0), 'origins': True, 'ends': ENDED_0}}, False, 1, 'invalid', STALL_AT_30),
    ('relays.txt: every relay ended 0', {'relays': {'silence': 2, 'origins': True, 'ends': ENDED_0}}, False, 0, 'valid',
     'relays: every capture complete'),
    ('relays.txt: nozzle_mcu ended 3',
     {'relays': {'silence': 2, 'origins': True, 'ends': {**ENDED_0, 'nozzle_mcu': 3}}}, False, 1, 'invalid',
     'relays: capture incomplete: nozzle_mcu exit 3'),
    ('relays.txt: rpi never ended', {'relays': {'silence': 2, 'origins': True, 'ends': {'mcu': 0, 'nozzle_mcu': 0}}},
     False, 1, 'invalid', 'relays: capture incomplete: rpi not finished'),
    ("nozzle_mcu's MCU side gone for its last 10 s, reads with no data, silent 3 s together",
     {'relays': {'silence': 3, 'closed': 10}}, False, 1, 'invalid', STALL_AT_30),
    ('in progress, relays.txt with no end yet',
     {'final': False, 'tail': IN_PROGRESS, 'relays': {'silence': 2, 'origins': True}}, True, 0, 'valid so far', ''),
    ('no klippy.log: no CPU figure, not judged', {}, False, 0, 'valid', 'klippy CPU: no Stats span'),
    ("klippy's CPU printed, not judged without --cpu-max", {'stats': STATS}, False, 0, 'valid', CPU),
    ('klippy CPU within --cpu-max', {'stats': STATS}, False, 0, 'valid', f'{CPU}, within 0.03', '--cpu-max', '0.03'),
    ('klippy CPU over --cpu-max', {'stats': STATS}, False, 1, 'invalid', f'{CPU}, over 0.01', '--cpu-max', '0.01'),
    ('klippy CPU exactly at --cpu-max: within', {'stats': STATS}, False, 0, 'valid', f'{CPU}, within {BOUND:g}',
     '--cpu-max', repr(BOUND)),
    ('a swapped run over --cpu-max: reported, still valid', {'stats': STATS, 'swaps': True}, False, 0, 'valid',
     f"{CPU}, over stock's bound 0.01, reported only (swaps.txt)", '--cpu-max', '0.01'),
    ('one Stats line under --cpu-max: no span, invalid', {'stats': STATS[:1]}, False, 1, 'invalid',
     'klippy CPU: no Stats span', '--cpu-max', '0.03'),
    ('a swapped run with one Stats line under --cpu-max: reported, still valid', {'stats': STATS[:1], 'swaps': True},
     False, 0, 'valid', 'klippy CPU: no Stats span', '--cpu-max', '0.03'),
    ('in progress, one Stats line under --cpu-max: not judged', {'final': False, 'tail': IN_PROGRESS,
     'stats': STATS[:1]}, True, 0, 'valid so far', 'klippy CPU: no Stats span', '--cpu-max', '0.03'),
    ('in progress, over --cpu-max so far: printed, not judged', {'final': False, 'tail': IN_PROGRESS, 'stats': STATS},
     True, 0, 'valid so far', CPU, '--cpu-max', '0.01'),
    ('--cpu-max before --partial, in progress: printed, not judged', {'final': False, 'tail': IN_PROGRESS,
     'stats': STATS}, False, 0, 'valid so far', CPU, '--cpu-max', '0.01', '--partial'),
    ('mcu link ends waiting through 3 resends of a block first sent before the wait: stalled',
     {'mcu_link': SYNCED + RESENT}, False, 1, 'invalid',
     'relays: mcu stalled: seq 0x12 first sent at 1.020 relay s, resent 3 times without an ack'),
    ('mcu link ends waiting through 2 resends: not stalled', {'mcu_link': SYNCED + RESENT[:3]}, False, 0, 'valid',
     'relays: no link stalled'),
    ('mcu link acks a block after 3 resends: valid, its wait printed as the longest after its first send',
     {'mcu_link': RECOVERED}, False, 0, 'valid',
     'relays: mcu largest recovered wait: seq 0x12 first sent at 1.020 relay s, 3 resends over 4.18 relay s'),
    ('in progress, mcu link waiting through 3 resends so far: not judged', {'mcu_link': SYNCED + RESENT}, True, 0,
     'valid so far', 'relays: mcu largest recovered wait: none'),
    ("mcu link's seqs wrapped: block 0 sent again is a new one, not a resend", {'mcu_link': WRAPPED}, False, 0, 'valid',
     'relays: mcu largest recovered wait: seq 0x11 first sent at 2.800 relay s, 1 resend over 0.05 relay s'),
    ('an unknown option: usage, exit 2', {'stats': STATS}, False, 2, '', '', '--cpu-maxx', '0.001'),
    ('--cpu-max without a value: usage, exit 2', {'stats': STATS}, False, 2, '', '', '--cpu-max'),
    ('--cpu-max not a number: usage, exit 2', {'stats': STATS}, False, 2, '', '', '--cpu-max', 'x'),
]

failed = 0
with tempfile.TemporaryDirectory() as tmp:
    for number, (name, arguments, partial, status, last, line, *options) in enumerate(CASES):
        run = run_dir(tmp, str(number), **arguments)
        done = subprocess.run([sys.executable, LAG, *(['--partial'] if partial else []), *options, str(run), str(R)],
                              capture_output=True, text=True)
        lines = done.stdout.splitlines()
        got = lines[-1] if lines else ''
        ok = (done.returncode == status and got == last and (not line or line in lines)
              and (status != 2 or done.stderr.startswith('usage: pacer_lag.py ')))
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {done.returncode} (want {status}), {got!r} (want {last!r})'
              + (f', {line!r} {"printed" if line in lines else "missing"}' if line else ''))
sys.exit(failed > 0)
