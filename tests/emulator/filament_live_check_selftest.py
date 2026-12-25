"""Self-test for filament_live_check.py's lever_cuts and bridge on synthetic filament logs and pacer lines: each fault
a caller judges from them (a crossing the model did not cut, a stand-in cut; each of the bridge's named faults) shows
in what they return, and a clean run shows none, a drift the pacers give included. Then main on synthetic runs, one
load with the stand-in and two (A, then C) with the cutter's lever: each fault fails exactly the checks named for it.

usage: python3 tests/emulator/filament_live_check_selftest.py
"""
import contextlib
import datetime
import io
import json
import statistics
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import filament_live_check as lc


def report(t, late=0.02, gaps=0, drops=0):
    return (f'{t:.6f} link sent 100/1 got 0 n 20 p50 {late:.4f} min {late - 0.002:.4f} max {late + 0.002:.4f} '
            f'gaps {gaps} drops {drops}')


def write(path, lines):
    path.write_text(''.join(line + '\n' for line in sorted(lines, key=lambda line: float(line.split()[0]))))


START, R = datetime.datetime(2026, 11, 8, 12, 0), 0.1


def pacer_log(path, seconds, lag=0.0, head=''):
    """A process's .renode.log: head, then a pacer line each virtual second to `seconds`, each `lag` behind R."""
    stamps = [START + datetime.timedelta(seconds=v * (1 + lag) / R) for v in range(1, seconds + 1)]
    path.write_text(head + ''.join(f'[{t:%H:%M:%S}.{t.microsecond // 100:04d}]  [INFO] gpioPortA.pacer: virtual '
                                   f'{v}.0 s, host {v / R:.1f} s: 0 of 10000 syncs behind\n'
                                   for v, t in enumerate(stamps, 1)))


def bridge_run(root, name, lag=0.0, drift=None, toolhead='mcu'):
    """Both sides' PA11 make at 10 s and 1000 link reports a second from 20 s, cfs1 paced exactly and the toolhead's
    process (mcu.renode.log, or nozzle_mcu.renode.log beside an exact mcu) `lag` behind it, each over 1100 virtual s;
    the CFS side's lateness drifting `drift` (by default the pacers', lag / (1 + lag)), the toolhead's mirroring it."""
    run = Path(root) / name
    run.mkdir()
    drift = lag / (1 + lag) if drift is None else drift
    for log, sign in (('filament_path.log', 1), ('filament_toolhead.log', -1)):
        write(run / log, ['10.000000 pa11 1'] + [report(t, 0.02 + sign * drift * (t - 20)) for t in range(20, 1020)])
    pacer_log(run / 'cfs1.renode.log', 1100)
    pacer_log(run / f'{toolhead}.renode.log', 1100, lag)
    if toolhead != 'mcu':
        pacer_log(run / 'mcu.renode.log', 1100)
    return run


def edited(run, log, old, new):
    """The run with the first `old` in `log` replaced by `new`."""
    text = (run / log).read_text()
    (run / log).write_text(text.replace(old, new, 1))
    return run


def run_dir(root, name, crossings=3, cuts=3, stand_in=False):
    """A run with `crossings` lever crossings at the toolhead and `cuts` lever cuts in the model, each side's PA11
    make at 10 s and link reports each second after it."""
    run = Path(root) / name
    run.mkdir()
    head = ['10.000000 pa11 1'] + [f'{20 + i}.000000 blade crossed at virtual {20 + i}.000000 s: cut {i + 1} at step 9'
                                   for i in range(crossings)]
    model = ['10.000000 pa11 1'] + [f"{21 + i}.000000 cut {i + 1}, from the cutter's lever at step 9"
                                    for i in range(cuts)]
    model += ['30.000000 cut, standing in for the lever'] if stand_in else []
    for side in (head, model):
        side += [report(11.0 + i) for i in range(10)]
    write(run / 'filament_toolhead.log', head)
    write(run / 'filament_path.log', model)
    return run


def lever_ok(run):
    """Every crossing a lever cut in the model, none standing in."""
    crossings, cuts = lc.lever_cuts(run)
    return len(crossings) == len(cuts) and all("the cutter's lever" in e for _, e in cuts)


def faults(run):
    """Each side's faults by name, the words before the first colon."""
    return [{fault.split(':')[0] for fault in side.faults} for side in lc.bridge(run).values()]


def median_band(run):
    """The rule the fitted line replaced: each side's farthest report from the median of its p50s."""
    out = []
    for log in ('filament_path.log', 'filament_toolhead.log'):
        rows = [r for _, r in lc.reports(lc.timed(run, log))]
        mid = statistics.median(float(r['p50']) for r in rows)
        out.append(max(max(float(r['max']) - mid, mid - float(r['min'])) for r in rows))
    return out


def frame(*body):
    """A box frame: f7, box 1, the length after it, then the body (state or 0, command, data) and a CRC byte the
    checker does not read."""
    return bytes([0xF7, 0x01, len(body) + 1, *body, 0]).hex()


def gate_run(root, name, masks=(0x01, 0x04), lever=True, stand_in=False, skip_cut=None, stage4=0, stuck=None,
             box=0):
    """A run that loads each slot in masks in turn, 200 virtual s apart: the box's frames for its load, PRINT, flush
    and unload, and the model's and the toolhead's events. skip_cut drops that load's cut from the model, stuck keeps
    PA11 made after that load's cut, stage4 and box are the last load's stage 4 and GET_BOX_STATE reply states."""
    run = Path(root) / name
    (run / 'userland').mkdir(parents=True)
    bus, model, head = [], [], ['1.000000 pa11 0']
    cuts = 0
    for k, mask in enumerate(masks):
        slot, base = lc.SLOT_MASKS[mask], 100.0 + 200 * k
        tail = k == len(masks) - 1
        replies = [(0x10, [mask, 0, 0], 0), (0x10, [mask, 4, 0], stage4 if tail else 0),
                   (0x10, [mask, 5, 0], 0), (0x10, [mask, 6, 0], 0), (0x10, [mask, 7, 3], 0), (0x04, [mask, 0], 0),
                   (0x0E, [1], 0), (0x0E, [1], 0), (0x0A, [], box if tail else 0)] + [(0x11, [mask, 0], 0)] * 4 + [
                   (0x11, [mask, 1], 0)]
        for i, (cmd, data, state) in enumerate(replies):
            bus += [f'{base + i:.6f} klippy {frame(0, cmd, *data)}', f'{base + i + 0.5:.6f} cfs1 {frame(state, cmd)}']
        model += [f'{base:.6f} feeder {slot} 1', f'{base + 1:.6f} PE{10 - slot} 0', f'{base + 14:.6f} pa11 1']
        model += [f'{base + 20 + 5 * j:.6f} PD9 0' for j in range(3)] + [f'{base + 21 + 5 * j:.6f} PD8 0'
                                                                             for j in range(3)]
        head.append(f'{base + 14:.6f} pa11 1')
        if lever:
            cuts += 1
            head.append(f'{base + 100:.6f} blade crossed at virtual {base + 100:.6f} s: cut {cuts} at step 9')
            if k != skip_cut:
                model.append(f"{base + 100:.6f} cut {cuts}, from the cutter's lever at step 9")
        elif k == 0:
            model += [f'{base + 100:.6f} hub forward 0 brake 0', f'{base + 100:.6f} cut, standing in for the lever']
        if k != stuck:
            model.append(f'{base + 101:.6f} pa11 0')
            head.append(f'{base + 101:.6f} pa11 0')
        model.append(f'{base + 140:.6f} PE{10 - slot} 1')
    model += ['500.000000 cut, standing in for the lever'] if stand_in else []
    sent = f'100/{cuts}' if lever else '100'
    for side in (head, model):
        side += [f'{t:.6f} link sent {sent} got 0 n 20 p50 0.0200 min 0.0200 max 0.0200 gaps 0 drops 0'
                 for t in range(120, 120 + 200 * len(masks), 20)]
    write(run / 'filament_path.log', model)
    write(run / 'filament_toolhead.log', head)
    (run / 'rs485.log').write_text(''.join(line + '\n' for line in bus))
    (run / 'klippy.log').write_text('[gcode:respond_info:453] [box] cut to return OK\n' * (cuts if lever else 1))
    (run / 'userland/gcode.jsonl').write_text(json.dumps({'method': 'gcode/script'}) + '\n' + json.dumps({'result': {}})
                                              + '\n')
    (run / 'exit_code').write_text('0\n')
    (run / 'nozzle_mcu.txt').write_text('config_stepper oid=3 step_pin=PB5 dir_pin=PB4 invert_step=0\n')
    seconds = 140 + 200 * len(masks)
    cutter = f'[INFO] nozzle_mcu/gpioPortB.cutter: {cuts} presses, {cuts} cuts\n'
    pacer_log(run / 'mcu.renode.log', seconds, head=cutter)
    pacer_log(run / 'cfs1.renode.log', seconds)
    return run


def failing(run):
    """The names (up to the first colon) of main's failed checks, and its printed lines."""
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        lc.main(run)
    lines = out.getvalue().splitlines()
    return {line[5:].split(':')[0] for line in lines if line.startswith('FAIL')}, lines


CFS, HEAD = 'filament_path.log', 'filament_toolhead.log'
with tempfile.TemporaryDirectory() as root:
    failed = 0
    for name, run, lever in (('every crossing cut', run_dir(root, 'clean'), True),
                             ('a crossing the model did not cut', run_dir(root, 'missing', cuts=2), False),
                             ('a stand-in cut beside the lever\'s', run_dir(root, 'stand_in', stand_in=True), False)):
        good = lever_ok(run) == lever
        failed += not good
        print(f'{"ok  " if good else "FAIL"} {name}: lever cuts {"pass" if lever_ok(run) else "fail"}')

    late = report(500, 0.02)
    drifting = bridge_run(root, 'drifting', lag=0.003)
    # (name, run, each side's faults by name)
    bridge_cases = [
        ('level clocks, no drift', bridge_run(root, 'level'), [set(), set()]),
        ('the pair 0.3 % behind, the drift its pacers give', drifting, [set(), set()]),
        ('a drift no pacer gives', bridge_run(root, 'unexplained', drift=0.003), [{'drift mismatch'}] * 2),
        ('the toolhead in nozzle_mcu\'s process, 0.3 % behind, the pair exact', bridge_run(root, 'nozzle', lag=0.003,
                                                                                          toolhead='nozzle_mcu'),
         [set(), set()]),
        ('a report 1.5 s off the line', edited(bridge_run(root, 'off'), CFS, late, report(500, 1.52)),
         [{'excursion'}, set()]),
        ('a gap', edited(bridge_run(root, 'gap'), CFS, report(1019, 0.02), report(1019, 0.02, gaps=1)),
         [{'gaps'}, set()]),
        ('a dropped send', edited(bridge_run(root, 'drop'), HEAD, report(1019, 0.02), report(1019, 0.02, drops=2)),
         [set(), {'drops'}]),
        ('no PA11 make on the toolhead', edited(bridge_run(root, 'no_make'), HEAD, '10.000000 pa11 1\n', ''),
         [set(), {'no make'}]),
        ('one report after the make', edited(bridge_run(root, 'one'), CFS, '10.000000 pa11 1', '1018.500000 pa11 1'),
         [{'no reports'}, set()]),
        ('two reports, both at one virtual time', edited(edited(bridge_run(root, 'once'), CFS, '10.000000 pa11 1',
                                                                '1019.000000 pa11 1'), CFS, report(1019, 0.02),
                                                         report(1019, 0.02) + '\n' + report(1019, 0.02)),
         [{'no reports'}, set()]),
        ("the pair's pacer lines ending 5 s before the last report, as at a run's end",
         bridge_run(root, 'pair_ends', lag=0.003), [set(), set()]),
        ('no cfs1.renode.log', bridge_run(root, 'no_cfs1'), [{'no pacer lines'}] * 2),
        ('no filament_toolhead.log', bridge_run(root, 'no_log'), [set(), {'no log'}]),
        ('an unreadable filament_path.log', bridge_run(root, 'unreadable'), [{'no log'}, set()]),
        ('pacer lines ending before the reports begin', bridge_run(root, 'short'), [{'no pacer lines'}] * 2),
        ('a malformed link report', edited(bridge_run(root, 'bad'), CFS, late, late.replace('p50 0.0200', 'p50 x')),
         [{'malformed'}, set()]),
        ('a link report with a 50-digit p50', edited(bridge_run(root, 'digits'), CFS, late,
                                                     late.replace('p50 0.0200', 'p50 ' + '1' * 50)),
         [{'malformed'}, set()]),
        ('a line cut short', edited(bridge_run(root, 'cut_short'), HEAD, report(1019, 0.02), '1019.0'),
         [set(), {'malformed'}]),
    ]
    pacer_log(Path(root) / 'pair_ends/mcu.renode.log', 1014, 0.003)
    (Path(root) / 'no_cfs1/cfs1.renode.log').unlink()
    (Path(root) / 'no_log/filament_toolhead.log').unlink()
    (Path(root) / 'unreadable/filament_path.log').chmod(0)
    pacer_log(Path(root) / 'short/cfs1.renode.log', 15)
    pacer_log(Path(root) / 'short/mcu.renode.log', 15)
    for name, run, want in bridge_cases:
        got = faults(run)
        failed += got != want
        print(f'{"ok  " if got == want else "FAIL"} bridge, {name}: faults {got} (want {want})')
    for name, side, want in (('no_log', 'toolhead (PA11)', 'no log: filament_toolhead.log'),
                             ('unreadable', 'CFS (counts)', 'no log: filament_path.log, Permission denied')):
        got = lc.bridge(Path(root) / name)[side].faults
        failed += got != [want]
        print(f'{"ok  " if got == [want] else "FAIL"} bridge, {name}: the {side} side says {got} (want {[want]})')
    spread = median_band(drifting)
    failed += min(spread) < 1.0
    print(f'{"ok  " if min(spread) >= 1.0 else "FAIL"} bridge, the drift the pacers give: the median band it replaced '
          f'fails it, {spread[0]:.3f} and {spread[1]:.3f} s from the median')

    # main: each run with the checks it must fail, and the first words of lines it must print
    runs = [('one load with the stand-in, as step 6', gate_run(root, 'one', masks=(0x01,), lever=False), set(),
             ['load: ', 'cut: "[box] cut to return OK" True; 1 stand-in cut']),
            ('A then C with the lever', gate_run(root, 'two'), set(), ['load A: ', 'load C: ', 'unload C, slot known',
                                                                      'cuts: "[box] cut to return OK"']),
            ("C's lever cut missing in the model", gate_run(root, 'no_cut', skip_cut=1),
             {'print follow C', 'cut C', 'cuts'}, []),
            ("a stand-in cut beside the lever's", gate_run(root, 'both', stand_in=True), {'cuts'}, []),
            ("C's stage 4 reply not OK", gate_run(root, 'stage4', stage4=1), {'load C'}, []),
            ("a box error state during C's follow only", gate_run(root, 'box', box=0x50), {'print follow C'}, []),
            ("PA11 still made after A's cut", gate_run(root, 'stuck', stuck=0), {'unload A, slot known'}, []),
            ('A then C with the stand-in, which cuts once', gate_run(root, 'stand_in2', lever=False),
             {'print follow C', 'cut C'}, []),
            ('A then C, cfs1 without pacer lines', gate_run(root, 'unpaced'), {'bridge'}, [])]
    pacer_log(Path(root) / 'unpaced/cfs1.renode.log', 0)
    for name, run, fails, prints in runs:
        got, lines = failing(run)
        good = got == fails and all(any(line[5:].startswith(p) for line in lines) for p in prints)
        failed += not good
        print(f'{"ok  " if good else "FAIL"} main, {name}: fails {sorted(got)}')
sys.exit(failed > 0)
