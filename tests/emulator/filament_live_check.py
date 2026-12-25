"""Checker for one live run with filament (tests/emulator/filament_path.md, "Checking a run"): each step's criteria
against the run's evidence, for each slot the run loads in turn (T1A, then T1C). Pass and fail come from the genuine CFS
image's replies (rs485.log) and stock klippy's lines (klippy.log); margins from the model's event log in the CFS
machine's virtual time (filament_path.log); the cuts from the cutter's lever where the toolhead counts them (its link
reports carry 'steps/cuts'), or a stand-in's in a run without the lever; the bridge from both ends' link reports against
the drift the two processes' pacer lines give their clocks; the extruder from the toolhead hook's count against klippy's
queue_step commands (nozzle_mcu.txt).

usage: python3 tests/emulator/filament_live_check.py <run_dir>
"""
import bisect
import collections
import json
import re
import statistics
import sys
from pathlib import Path

import pacer_lag

# a slot's mask in the box frames, and its index, which names its pins in the model's log: material sensor
# PD(7 - i), hub sensor PE(10 - i), feeder i (renode/filament_path.py, Cfs.publish and write_d)
SLOT_MASKS = {0x01: 0, 0x02: 1, 0x04: 2, 0x08: 3}
CUT_OK = '[box] cut to return OK'  # move_to_cut's line once a stroke returns (box_wrapper.py:2185-2187)
STAND_IN = 'cut, standing in for the lever'  # in a run without the lever
LEVER_CUT = re.compile(r"^cut \d+, from the cutter's lever at step -?\d+$")
LINE = re.compile(r'(\d{1,9}(?:\.\d{1,9})?) (.*)')  # a filament log line: virtual time, event
FIGURE, COUNT = re.compile(r'-?\d{1,9}(?:\.\d{1,9})?'), re.compile(r'\d{1,9}')
BAND = 1.0  # s, a link report's lateness from its side's fitted line
SIDES = (('CFS (counts)', 'filament_path.log'), ('toolhead (PA11)', 'filament_toolhead.log'))
# a side's report count and faults, each named first, then its figures, None where a fault stopped them
Side = collections.namedtuple('Side', 'reports faults span drift pacers excursion gaps drops', defaults=(None,) * 6)


class Malformed(ValueError):
    """A filament log line that is not '<virtual time> <event>'."""


def timed(run, name):
    """(virtual time, event) of each line of a filament log; Malformed names the first line that is neither."""
    events = []
    for number, line in enumerate((run / name).read_text(errors='replace').splitlines(), 1):
        m = LINE.fullmatch(line)
        if not m:
            raise Malformed(f'{name} line {number}: {line[:80]!r}')
        events.append((float(m[1]), m[2]))
    return events


def exchanges(run, boxes=(0x01,)):
    """[request, reply or None] of every frame to these boxes in rs485.log, each party's chunks joined into frames;
    serial_485 sends one request at a time, so a box reply answers the request before it."""
    buf, out = {}, []
    for party, data in re.findall(r'^[\d.]+ (\S+) ([0-9a-f]+)$', (run / 'rs485.log').read_text(), re.M):
        b = buf.get(party, b'') + bytes.fromhex(data)
        while True:
            b = b[b.find(0xF7):] if 0xF7 in b else b''
            if len(b) < 3 or len(b) < b[2] + 3:
                break
            frame, b = b[:b[2] + 3], b[b[2] + 3:]
            if party == 'klippy' and frame[1] in boxes:
                out.append([frame, None])
            elif party == 'cfs1' and out and out[-1][1] is None and out[-1][0][4] == frame[4]:
                out[-1][1] = frame
        buf[party] = b
    return out


def reports(events):
    """Each link report among (virtual time, event) as (its time, its fields by name)."""
    return [(t, dict(zip(*[iter(e.split()[1:])] * 2))) for t, e in events if e.startswith('link ')]


def extruder_steps(run):
    """The toolhead hook's running count of extruder steps in its last link report (None without one), and the steps
    klippy commanded on nozzle_mcu's PB5, both signed and counted from the run's start: over a whole run they match
    when the last report comes after the last step."""
    mcu = (run / 'nozzle_mcu.txt').read_text(errors='replace')
    oid = re.search(r'config_stepper oid=(\d+) step_pin=PB5 ', mcu).group(1)
    commanded, sign = 0, 1
    for line in re.findall(rf'^(?:set_next_step_dir|queue_step) oid={oid} .*$', mcu, re.M):
        if line.startswith('set_next_step_dir'):
            sign = 1 if line.endswith('dir=0') else -1  # dir_pin !PB4: klippy sends 0 for forward
        else:
            commanded += sign * int(re.search(r'count=(\d+)', line).group(1))
    sent = reports(timed(run, 'filament_toolhead.log'))
    hooked = int(sent[-1][1]['sent'].split('/')[0]) if sent else None  # 'steps/cuts' with the cutter's lever
    return hooked, commanded


def lever_cuts(run):
    """The blade's crossings as the toolhead logged them and the model's cuts, each (virtual time, line) on its own
    side's clock. A stand-in cut (STAND_IN) is among the model's, so a caller can require none."""
    head, model = timed(run, 'filament_toolhead.log'), timed(run, 'filament_path.log')
    return ([(t, e) for t, e in head if e.startswith('blade crossed')],
            [(t, e) for t, e in model if e.startswith('cut ') or e == STAND_IN])


def interpolate(xs, ys, x):
    """ys at x, linear between the two of the rising xs around it; None outside them or with fewer than two."""
    if len(xs) < 2 or not xs[0] <= x <= xs[-1]:
        return None
    i = max(bisect.bisect_left(xs, x), 1)
    width = xs[i] - xs[i - 1]
    return ys[i] if width <= 0 else ys[i - 1] + (ys[i] - ys[i - 1]) * (x - xs[i - 1]) / width


def clock(run, party):
    """A process's pacer lines (pacer_lag.pacer_seconds) as (their host stamps, their virtual seconds); None without
    its .renode.log or with fewer than two."""
    log = run / f'{party}.renode.log'
    if not log.is_file():
        return None
    _, stamps, virtual = pacer_lag.pacer_seconds(log.read_text(errors='replace'))
    return (stamps, [float(v) for v in virtual]) if len(stamps) > 1 else None


def pacers_drift(own, other, start, end):
    """The drift the pacers give a side's lateness over its reports' virtual [start, end]: 1 less the other process's
    virtual advance over its own across the host time both processes' pacer lines cover between the times its own clock
    reached start and end (a process's Renode ends before the other's, by up to a host second before the last
    report). That is the gap between their mean pacer lags there over 1 plus the other's, with no r. None where the
    lines leave no such host time."""
    first, last = (interpolate(own[1], own[0], min(max(t, own[1][0]), own[1][-1])) for t in (start, end))
    low, high = max(first, other[0][0]), min(last, other[0][-1])
    if high <= low:
        return None
    own_advance = interpolate(*own, high) - interpolate(*own, low)
    return 1 - (interpolate(*other, high) - interpolate(*other, low)) / own_advance if own_advance > 0 else None


def bridge_side(run, name, own, other, clocks):
    """One side's Side: its link reports from its first PA11 make, the line fitted to their p50 over its virtual time,
    the drift its own and the other process's pacer lines give, and its faults, each named first."""
    if not (run / name).is_file():  # missing, or a FIFO or directory in its place
        return Side(0, [f'no log: {name}'])
    try:
        events = timed(run, name)
    except OSError as error:
        return Side(0, [f'no log: {name}, {error.strerror}'])
    except Malformed as error:
        return Side(0, [f'malformed: {error}'])
    since = next((t for t, e in events if e == 'pa11 1'), None)
    if since is None:
        return Side(0, [f'no make: no PA11 make in {name}'])
    rows, bad = [], []
    for t, fields in reports((t, e) for t, e in events if t >= since):
        figures = [fields.get(key, '') for key in ('p50', 'min', 'max', 'gaps', 'drops')]
        if all(map(FIGURE.fullmatch, figures[:3])) and all(map(COUNT.fullmatch, figures[3:])):
            rows.append((t, *map(float, figures[:3]), *map(int, figures[3:])))
        else:
            bad.append(t)
    faults = [f'malformed: {len(bad)} link reports, the first at {bad[0]:.6f}'] if bad else []
    span = rows[-1][0] - rows[0][0] if rows else 0
    if span <= 0:
        return Side(len(rows), faults + [
            f'no reports: {len(rows)} after the make at {since:.6f}{" at one virtual time" if rows else ""}, no line'])
    fit = statistics.linear_regression([t for t, *_ in rows], [p50 for _, p50, *_ in rows])
    excursion = max(max(high - fit.intercept - fit.slope * t, fit.intercept + fit.slope * t - low)
                    for t, _, low, high, _, _ in rows)
    gaps, drops = rows[-1][4:]
    missing = [party for party in (own, other) if clocks[party] is None]
    pacers = None if missing else pacers_drift(clocks[own], clocks[other], rows[0][0], rows[-1][0])
    if pacers is None:
        faults.append('no pacer lines: ' + (', '.join(f'{party}.renode.log has fewer than two' for party in missing)
                                            or "they do not cover the reports' span"))
    elif abs(fit.slope - pacers) * span >= BAND:
        faults.append(f"drift mismatch: {(fit.slope - pacers) * span:+.3f} s over the reports' {span:.0f} s")
    if excursion >= BAND:
        faults.append(f'excursion: {excursion:.3f} s from the fitted line')
    faults += [f'{kind}: {count}' for kind, count in (('gaps', gaps), ('drops', drops)) if count]
    return Side(len(rows), faults, span, fit.slope, pacers, excursion, gaps, drops)


def bridge(run):
    """Each side's link reports from its own first PA11 make, where the first E move and the PA11 report ride the
    bridge, as a Side. A report's lateness is its arrivals' on this side's clock against the sender's stamps, the offset
    fixed by the first message: one that waited before its receiver polled biases a side by a constant (seen: -3.18 s).
    Each process keeps to its own pacer, and the one further behind its pacer falls behind the other in virtual time, so
    lateness follows a straight line, not a constant (seen: 1.56 to 5.49 s over 1300 virtual s, the pair 0.295 % behind
    against the box's 0.001 %). A lag is a report's excursion from the line fitted to the p50s, of BAND or more, and the
    line's drift must be the pacers' (pacers_drift; the toolhead's process is nozzle_mcu's, or the pair's, mcu, run.sh's
    layout): an unexplained drift the fit absorbs adds up over the reports' span to that much lateness, so it fails at
    BAND, over which a report off the line fails too. Over 27 runs' 54 sides it reached 0.138 s, and 0.657 s only under
    a host stall that also gave 1213 gaps and an excursion of 1.071 s. Gaps and drops are the last report's totals and
    fail too."""
    head = 'nozzle_mcu' if (run / 'nozzle_mcu.renode.log').is_file() else 'mcu'
    clocks = {party: clock(run, party) for party in ('cfs1', head)}
    return {side: bridge_side(run, name, own, other, clocks)
            for (side, name), own, other in zip(SIDES, ('cfs1', head), (head, 'cfs1'))}


def bridge_verdict(sides):
    """The bridge's line, each side's figures and faults, and whether it passes: neither side faulted."""
    texts = []
    for side, s in sides.items():
        text = f'{side} {s.reports} reports'
        if s.drift is not None:
            text += f' over {s.span:.0f} virtual s, drift {s.drift:.4%}'
            if s.pacers is not None:
                text += f" against the pacers' {s.pacers:.4%} ({(s.drift - s.pacers) * s.span:+.3f} s over the span)"
            text += f', largest excursion {s.excursion:.3f} s, gaps {s.gaps}, drops {s.drops}'
        texts.append(text + (f' [{"; ".join(s.faults)}]' if s.faults else ''))
    return '; '.join(texts), all(not s.faults for s in sides.values())


def main(run):
    """Prints each check and the step counts; returns the number of failed checks."""
    klippy = (run / 'klippy.log').read_text(errors='replace')


    model, head = timed(run, 'filament_path.log'), timed(run, 'filament_toolhead.log')


    x = exchanges(run)


    def find(cmd, data, start=0, stop=None):
        """Indices of the exchanges in [start, stop) whose request has this command and data prefix."""
        return [i for i in range(start or 0, len(x) if stop is None else stop)
                if x[i][0][4] == cmd and list(x[i][0][5:-1])[:len(data)] == data]


    def states(indices):
        return [x[i][1][3] if x[i][1] else None for i in indices]


    def first(text, after=-1.0):
        return next((t for t, e in model if e == text and t > after), None)


    checks = []
    recorded = re.findall(r'error: (\w+), last_tnn', klippy)
    keys = sorted(set(re.findall(r'"code":\s*"(key\d+)"', klippy)))
    record = run / 'userland/gcode.jsonl'
    # API mode: entry.sh stops klippy with SIGTERM once the script has run, so the record shows its end
    if record.exists():
        events = [json.loads(line) for line in record.read_text().splitlines()]
        requests, replies = sum('method' in e for e in events), sum('result' in e for e in events)
        ended = requests == replies and not any(k in e for e in events
                                                for k in ('error', 'timeout', 'closed', 'not_ready'))
        end = f'the script ran, {replies} of {requests} requests answered'
    else:
        ended, end = 'Exiting (print time' in klippy, 'klippy exits at EOF'
    checks.append((f'overall: {end}, no shutdown; recorded errors {recorded}, error keys {keys}',
                   (run / 'exit_code').read_text().strip() == '0' and ended
                   and 'Transition to shutdown' not in klippy and not recorded and not keys))
    checks.append((f'mode wait: {klippy.count("box mode = ")} passes of 60, no timeout',
                   'wait_times > 60' not in klippy))

    # the slots in the order of their first stage 0 request (data: slot mask, stage); a run with none is judged as
    # step 6's slot A, whose load then fails
    masks = list(dict.fromkeys(x[i][0][5] for i in find(0x10, []) if list(x[i][0][5:-1])[1:2] == [0]))
    odd = [m for m in masks if m not in SLOT_MASKS]
    if odd:
        checks.append((f'load: stage 0 requests for slot masks {odd}, none of them one slot', False))
    loads = [m for m in masks if m in SLOT_MASKS] or [0x01]
    starts = [next(iter(find(0x10, [m, 0])), None) for m in loads]
    s0 = starts[0]
    unknown = states(find(0x11, [], 0, s0))
    checks.append((f'unload, slot unknown, PA11 clear: retrude replies {unknown} before the load', s0 is not None
                   and all(s == 0 for s in unknown)))

    lever = any('/' in r.get('sent', '') for _, r in reports(head))
    pa11 = [e.split()[1] for _, e in model if e.startswith('pa11 ')]
    pa11_head = [e.split()[1] for _, e in head if e.startswith('pa11 ')]
    since = -1.0  # model time after which the next load's edges come: the run's start, then the last load's cut
    for k, (mask, s0) in enumerate(zip(loads, starts)):
        slot, last = SLOT_MASKS[mask], k == len(loads) - 1
        name, stop = '' if len(loads) == 1 else ' ' + 'ABCD'[slot], None if last else starts[k + 1]
        s4, s6 = next(iter(find(0x10, [mask, 4], s0)), None), next(iter(find(0x10, [mask, 6], s0)), None)
        printing = next(iter(find(0x04, [mask, 0], s6)), None) if s6 else None
        s5, s7 = find(0x10, [mask, 5], s4, s6), find(0x10, [mask, 7], s6, printing)
        t_hub, t_pa11 = first(f'PE{10 - slot} 0', since), first('pa11 1', since)
        # the image's GPIO set-up pulses every feeder at boot: stage 0's start is the last one before the hub sensor
        t_feed = max((t for t, e in model if e == f'feeder {slot} 1' and t_hub is not None and t < t_hub),
                     default=None)
        timing = (f'hub sensor {t_hub - t_feed:.2f} s of 7 after the feeder, PA11 {t_pa11 - t_hub:.2f} s after the '
                  f'hub sensor (virtual)' if t_feed is not None and t_pa11 is not None
                  else 'no hub sensor or PA11 edge')
        checks.append((f'load{name}: stage 0/4/6 replies {states([s0, s4, s6]) if s4 and s6 else None}, '
                       f'stage 5 {set(states(s5))}, '
                       f'stage 8 pushes {states(s7)}, PRINT {printing and states([printing])}; {timing}',
                       bool(s0 is not None and s4 and s6 and printing)
                       and states([s0, s4, s6, printing]) == [0, 0, 0, 0]
                       and set(states(s5)) <= {0} and 1 <= len(s7) <= 6 and set(states(s7)) == {0}))

        t_cut = (next((t for t, e in model if LEVER_CUT.match(e) and t_pa11 is not None and t > t_pa11), None)
                 if lever else first(STAND_IN))
        after = printing or len(x)
        wheel = states(find(0x0E, [1], after, stop))
        checks.append((f'flush{name}: {len(wheel)} MEASURING_WHEEL GET replies {set(wheel)}, no key845',
                       printing is not None and len(wheel) >= 2 and set(wheel) == {0} and 'key845' not in klippy))

        window = [(t, e) for t, e in model if t_pa11 is not None and t_cut is not None and t_pa11 < t < t_cut]
        empties = [t for t, e in window if e == 'PD9 0']
        refills = [next((u for u, f in window if u > t and f == 'PD8 0'), None) for t in empties]
        lost = [e for _, e in window if e in (f'PD{7 - slot} 1', f'PE{10 - slot} 1')]
        box = set(states(find(0x0A, [], after, stop)))
        judged = [(t, u) for t, u in zip(empties, refills) if t < t_cut - 10]  # IDLE ends the follow at the unload
        checks.append((f'print follow{name}: {len(empties)} "empty" makes, longest refill to "full" '
                       f'{max((u - t for t, u in judged if u), default=0):.2f} s of 10 (virtual); GET_BOX_STATE {box}; '
                       f'slot {"ABCD"[slot]} sensors lost {lost}',
                       len(empties) >= 3 and all(u is not None and u - t < 10 for t, u in judged)
                       and not box & {0x50, 0x51, 0x52} and not lost))

        if lever:
            checks.append((f'cut{name}: ' + (f"the cutter's lever cut the strand {t_cut - t_pa11:.1f} s after PA11 "
                                             '(virtual)' if t_cut is not None
                                             else "no cut from the cutter's lever after PA11"),
                           t_cut is not None))
        else:
            reverse = next((t for t, e in model if e == 'hub forward 0 brake 0' and t_pa11 is not None
                            and t > t_pa11), None)
            cuts = [t for t, e in model if e == STAND_IN]
            checks.append((f'cut{name}: "{CUT_OK}" {CUT_OK in klippy}; {len(cuts)} stand-in cut, at the first reverse '
                           f'after PA11 {cuts[:1] == [reverse]}', CUT_OK in klippy and cuts == [reverse]
                           and reverse is not None))

        buffer, material = states(find(0x11, [mask, 0], after, stop)), states(find(0x11, [mask, 1], after, stop))
        t_clear = first(f'PE{10 - slot} 1', t_cut or 0.0)
        clear = (f'{t_clear - t_cut:.1f} s after the cut (virtual)' if t_clear is not None and t_cut is not None
                 else 'never')
        # PA11 clear: at the run's end after the last unload, before the next load's make after any other
        cleared = pa11[-1:] == ['0'] if last else [e.split()[1] for t, e in model if e.startswith('pa11 ')
                                                    and t > (t_cut or 0.0)][:1] == ['0']
        checks.append((f'unload{name}, slot known: BUFFER {buffer}, MATERIAL {material}; hub sensor clear {clear}; '
                       f'PA11 model {pa11}, toolhead {pa11_head}', buffer == [0, 0, 0, 0] and material == [0]
                       and t_clear is not None and cleared and pa11_head[1:] == pa11))
        since = next((t for t in (t_cut, t_pa11) if t is not None), since)

    if lever:
        crossings, cut_lines = lever_cuts(run)
        stand_in = sum(e == STAND_IN for _, e in cut_lines)
        renode = run / 'mcu.renode.log'
        count = re.search(r'cutter: \d+ presses, (\d+) cuts', renode.read_text(errors='replace')
                          if renode.exists() else '')
        counts = (klippy.count(CUT_OK), int(count[1]) if count else None, len(crossings), len(cut_lines) - stand_in)
        checks.append((f'cuts: "{CUT_OK}", the lever\'s count, the toolhead\'s crossings and the model\'s lever cuts '
                       f'{counts}, one per load; {stand_in} stand-in', counts == (len(loads),) * 4 and not stand_in))

    line, whole = bridge_verdict(bridge(run))
    checks.append((f'bridge: {line}', whole))

    failed = 0
    for name, ok in checks:
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}')

    hooked, commanded = extruder_steps(run)
    print(f'info steps: the toolhead hook counted {hooked}, klippy commanded {commanded}')
    return failed


if __name__ == '__main__':
    sys.exit(main(Path(sys.argv[1])) > 0)
