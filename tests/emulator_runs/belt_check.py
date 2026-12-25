"""Check one live run of the belt tension calibration (gcode/belt_tension.gcode). First whether a belt board's stock
receive defect fired (notes/issues/belt_mdl.md): a burst over 32 bytes, or a request the board dropped.

- The bus replay: the traffic as rs485_bus.py forwarded it to the board, through its USART1 handler (0x2fc2-0x2fd4)
  and idle judge (0x2ee4-0x2f52) with the gaps in its virtual time. The pacer holds a board to at most r and never
  catches up (renode/Pacer.cs), so at r the replay sees the longest gaps a board can have: a burst it finds happened.
  A clean replay proves nothing: a host stall inside a second that pacer_lag.py passes freezes a board while frames
  queue, and it then receives them back to back.
- A dropped request: serial_485 sends it again unchanged after no reply; exact, whatever the timing.
- Not seen by either: an overrun the replay misses whose stored bytes and final memset stay below p_ms (buffer offset
  44, 0x20000224) changes the queue indices or the TX counter but not the delays.

Then BELT_TENSION's criteria: every script line answered, no error key, no shutdown; the belt shake's MOTOR_CONTROL
frames and FORCE_MOVEs (belt_mdl.py:231-258); the plant's end against klippy's (plant_end.py); and per board its belt
window, by the scenario run.sh recorded for it (belt_scenarios.txt; a run from before that record had belt_21 and
belt_22): in band (belt_21, belt_22), below the band (belt_21_low) or above it (belt_22_high). The first reading must
agree with the scenario. BELT_MDL_SET's codes and code-8 distances are stock run_tension's (:193-229) replayed on the
words the board answered, with the run's own printed fit, so each band decision is stock's to the last float; every
word lies between the one before and the most the steps commanded so far can add; write_flash writes the page's place
plus the distances moved; and off target, a BELT_MDL_INFO after BELT_TENSION (gcode/belt_tension_off.gcode) reads that
page back, since nothing in BELT_TENSION does (notes/issues/belt_mdl.md). With the board's conversion log (CS1237.cs
LogConversions, which the off-target scenarios turn on) every reading must be the sample the board stored last when it
took the request: the sample of its last 27-clock read, since its configuration read consumes a conversion and stores
nothing (notes/belt_mdl_firmware.md, Strain sensor). From a log without CS1237.cs's transaction lines a
reading equal to the conversion before the one latched cannot be told from that and is undecided.

usage: tests/emulator_runs/belt_check.py [--speed s] <run dir>   (a script-mode run: its userland/gcode.jsonl is read too)
--speed: the boards' virtual s per host s, by default the run's K2_BOOT_SCALE ratio, to which every party is paced; for
an unpaced run, a board's measured speed. Exit 3 when a defect fired: the run is not judged; else 1 when a check fails,
4 when one is undecided.
"""
import bisect, datetime, json, re, sys
from pathlib import Path
from plant_end import plant_end

HEAD = 0xF7
BYTE = 10 / 230400  # s per byte at the boards' 230400 Bd
IDLE = 0.003  # the idle judge ends a burst after more than 60 TIM2 ticks at 20 kHz without a byte
P_MS = 44  # Delay_Ms's u16 p_ms (gp-0x60c) less the receive buffer (gp-0x638)
BOARDS = {'belt21': 0x21, 'belt22': 0x22}
NAMES = {'belt21': 'mdlx', 'belt22': 'mdly'}  # belt_mdl's MDL_NAME per board (:541-542)
SCENARIOS = {'belt_21': 'in band', 'belt_22': 'in band', 'belt_21_low': 'below the band',
             'belt_22_high': 'above the band'}
INFO = [0, 2, 6]  # BELT_MDL_INFO: version, page, ADC
REPLY = {2: 19, 4: 19, 6: 10}  # the sizes of the replies that carry data: the page (count, three words), the ADC word
TARGET, MISTAKE = 140, 0.02  # BELT_TENSION's MDL_N (gcode_macro.cfg:823-846), mdl.mistake (belt_mdl.py:79)
# virtual s either side of when a board took a request: its host-stamped log lines and the paced emulation tie host
# time to its virtual time only this closely; a reading that matches only within it is counted
ALLOW = 0.001
CONVERSION = re.compile(r'^\[(\d\d):(\d\d):(\d\d\.\d+)\][^\n]*cs1237: conversion \d+ at '
                        r'(\d\d):(\d\d):(\d\d\.\d+): (-?\d+)$', re.M)
TRANSACTION = re.compile(r'cs1237: transaction \d+ at (\d\d):(\d\d):(\d\d\.\d+): (-?\d+), (\d+) clocks$', re.M)
CONTROL = [(0x81, 2), (0x82, 2), (0x81, 1), (0x82, 1)] * 4  # MOTOR_CONTROL NUM=1/2 DATA=2, then DATA=1
SHAKE = [('stepper_x', -200.0), ('stepper_y', 200.0), ('stepper_x', 200.0), ('stepper_y', -200.0)] * 4


def forwarded(run):
    """(host time, sender, bytes) as rs485_bus.py forwards them: a frame once complete, bytes outside a frame at once
    (its advance() and pending logic)."""
    state, pending, out = {}, {}, []
    for t, party, data in re.findall(r'^([\d.]+) (\S+) ([0-9a-f]+)$', (run / 'rs485.log').read_text(), re.M):
        data = bytes.fromhex(data)
        seen, total = state.get(party, (0, 0))
        for b in data:
            if not seen:
                seen, total = (1, 0) if b == HEAD else (0, 0)
                continue
            seen += 1
            if seen == 3:
                total = b + 3
            if total and seen == total:
                seen, total = 0, 0
        state[party] = seen, total
        data = pending.get(party, b'') + data
        ready = len(data) - seen
        if ready:
            out.append((float(t), party, data[:ready]))
        pending[party] = data[ready:]
    return out


def defects(pieces, board, speed):
    """The bursts the board received over 32 bytes, as (host time, bytes, index at the burst's end, p_ms after), and
    the host times of klippy's requests to it that did not start their burst, so the board discarded them."""
    bursts, lost, end = [], [], None
    for t, sender, data in pieces:
        if sender == board:
            continue
        if end is None or (t - end) * speed > IDLE:
            bursts.append((t, bytearray()))
        elif sender == 'klippy' and data[:2] == bytes([HEAD, BOARDS[board]]):
            lost.append(t)
        bursts[-1][1].extend(data)
        end = t + len(data) * BYTE / speed
    mem = bytearray(256)
    mem[P_MS:P_MS + 2] = (6000).to_bytes(2, 'little')  # Delay_Init at 48 MHz (0x3768-0x3798)
    overruns = []
    for t, data in bursts:
        index = 0
        for b in data:
            at, index = index, (index + 1) & 0xFF  # the incremented index is stored before the byte
            if at == 32:
                index = b  # buf[32] is the index itself
            else:
                mem[at] = b
        mem[:index] = bytes(index)
        if len(data) > 32:
            overruns.append((t, len(data), index, int.from_bytes(mem[P_MS:P_MS + 2], 'little')))
    return overruns, lost


def frames(pieces):
    """(host time, sender, frame) of every whole frame among the pieces."""
    for t, sender, data in pieces:
        while len(data) >= 3 and data[0] == HEAD and len(data) >= data[2] + 3:
            yield t, sender, data[:data[2] + 3]
            data = data[data[2] + 3:]


def requested(pieces, address):
    """The host time of each of klippy's frames to this address, in exchanges()'s order."""
    return [t for t, sender, frame in frames(pieces) if sender == 'klippy' and frame[1] == address]


def conversions(log):
    """(wall s of day, virtual s, value) of each conversion CS1237.cs logged in a board's log (LogConversions)."""
    out, day = [], 0
    for h, m, s, vh, vm, vs, value in CONVERSION.findall(log):
        wall = int(h) * 3600 + int(m) * 60 + float(s) + day
        if out and wall < out[-1][0] - 43200:  # past midnight
            day, wall = day + 86400, wall + 86400
        out.append((wall, int(vh) * 3600 + int(vm) * 60 + float(vs), int(value)))
    return out


def sample_reads(log):
    """(virtual s of its first clock, sample) of each 27-clock transaction CS1237.cs logged, the reads that store a
    sample; None for a log without transaction lines."""
    found = TRANSACTION.findall(log)
    return [(int(h) * 3600 + int(m) * 60 + float(s), int(value)) for h, m, s, value, clocks in found
            if clocks == '27'] if found else None


def bus_start(run):
    """rs485_bus.py stamps its reads from its own start, in s of local day: its origin in relays.txt, or in a run from
    before relays.txt the log's mtime less its last stamp (a capture thread may write the log after its last read)."""
    record, log = run / 'relays.txt', run / 'rs485.log'
    origins = [float(e[2]) for e in map(str.split, record.read_text().splitlines() if record.exists() else [])
               if len(e) == 3 and e[:2] == ['rs485', 'origin']]
    origin = origins[0] if origins else (log.stat().st_mtime
                                         - float(re.findall(r'^([\d.]+) ', log.read_text(), re.M)[-1]))
    start = datetime.datetime.fromtimestamp(origin)
    return start.hour * 3600 + start.minute * 60 + start.second + start.microsecond / 1e6


def latched_checks(board, window, times, convs, reads, start):
    """Each reading against the sample the board had stored when it took the request: the request's bus time as wall
    time, as the board's virtual time between its own conversion lines, plus the frame's link time and the idle judge's
    3 ms before its main loop takes it. With the transaction log (reads) that sample is the last 27-clock read's; a
    read is run whole by the main loop that also takes the request (0x2abc-0x2adc), so one whose first clock comes
    before then has stored its sample by then. Without the log, it is the conversion latched then, and a reading equal
    to the conversion before it is undecided, since a configuration read may have consumed the latched one
    (notes/belt_mdl_firmware.md, Strain sensor). The belt scenarios have no noise, so at rest equal values
    match whatever the allowance lands on."""
    walls, virtual = [w for w, _, _ in convs], [v for _, v, _ in convs]
    if reads is None:
        keys, samples = virtual, [c for _, _, c in convs]
    else:
        keys, samples = [t for t, _ in reads], [c for _, c in reads]

    def stored(at, back=1):
        i = bisect.bisect(keys, at)
        return samples[i - back] if i >= back else None

    exact, allowed, undecided, missed = 0, 0, [], []
    for (q, a), t in zip(window, times):
        if q[4] != 6:
            continue
        wall = start + t + (86400 if start + t < walls[0] - 43200 else 0)
        i = bisect.bisect(walls, wall)
        if not 0 < i < len(walls):
            missed.append(f'{t:.3f} host s, outside the log')
            continue
        (w1, v1, _), (w2, v2, _) = convs[i - 1], convs[i]
        took = v1 + (wall - w1) * (v2 - v1) / (w2 - w1) + len(q) * BYTE + IDLE
        word = words(a[5:-1])[0]
        if word == stored(took):
            exact += 1
        elif word in (stored(took - ALLOW), stored(took + ALLOW)):
            allowed += 1
        elif reads is None and word == stored(took, 2):
            undecided.append(f'{word} at {took:.4f} virtual s, latched {stored(took)}')
        else:
            missed.append(f'{word} at {took:.4f} virtual s, {"latched" if reads is None else "stored"} {stored(took)}')
    kind = 'the conversion latched when' if reads is None else 'the sample of the last read before'
    ok = None if undecided and not missed else not missed
    return [(f'{board} each reading {kind} the board took the request', ok,
             f'{exact} exact, {allowed} within the {ALLOW * 1000:.0f} ms allowance'
             + (f', {len(undecided)} undecided, the conversion before: {undecided}' if reads is None else '')
             + f'; not matching {missed}')]


def exchanges(pieces, addresses):
    """[request, reply or None] of klippy's frames to these addresses; serial_485 waits for each reply, so the next
    device frame with the request's address and function, before klippy's next frame, answers it."""
    out, last = [], None
    for _, sender, frame in frames(pieces):
        if sender == 'klippy':
            last = [frame, None] if frame[1] in addresses else None
            if last:
                out.append(last)
        elif last and last[1] is None and frame[1] == last[0][1] and frame[4] == last[0][4]:
            last[1] = frame
    return out


def words(data):
    return [int.from_bytes(data[i:i + 4], 'big') for i in range(0, len(data), 4)]


def scenarios(run):
    path = run / 'belt_scenarios.txt'
    return dict(line.split() for line in path.read_text().splitlines()) if path.exists() else \
        {'belt21': 'belt_21', 'belt22': 'belt_22'}


def band(tension):
    """Where stock run_tension puts a tension (:217, :223)."""
    if TARGET * (1 + MISTAKE) < tension:
        return 'above the band'
    return 'below the band' if TARGET * (1 - MISTAKE) > tension else 'in band'


def fits(record):
    """Each board's slope and intercept as init_adc_to_num printed them (np.polyfit's floats, :505-517), from the
    first BELT_MDL_* command naming it."""
    out, fit = {}, {}
    for e in record:
        text = str(e.get('output', ''))
        if text.startswith(('// slope:', '// intercept:')):
            fit[text[3:text.index(':')]] = float(text.split(':', 1)[1])
        elif text.startswith('// MDL_NAME: '):
            out.setdefault(text.split()[-1], (fit.get('slope'), fit.get('intercept')))
    return out


def replay(words, slope, intercept):
    """BELT_MDL_SET's codes and code-8 distances as set_tension (:231-257) makes them when its reads return these words
    in turn: three run_tension calls (:193-229), each restarting its round count; None where the words run out. Only
    the third call's 200-round timeout counts (:250-255): it raises key718/719 before write_flash."""
    words = iter(words)
    tension = next(words) * slope + intercept
    codes, moves = [6], []
    for call in range(3):
        movetimes = 0
        while True:
            movetimes += 1
            if movetimes > 200:
                if call == 2:
                    return codes, moves
                break
            aimmove = int(min(abs(TARGET - tension), 10)) + 2
            if aimmove > movetimes:
                aimmove -= movetimes
            elif movetimes > 110:
                aimmove = 1
            elif movetimes > 70:
                aimmove = 2
            elif movetimes > 50:
                aimmove = 3
            elif movetimes > 40:
                aimmove = 4
            elif movetimes > 20 and aimmove > movetimes - 20:
                aimmove += 20 - movetimes
            where = band(tension)
            if where == 'in band':
                break
            if where == 'below the band':
                codes.append(8)
                moves.append(aimmove)
            codes.append(6)
            word = next(words, None)
            if word is None:
                return codes + [None], moves
            tension = word * slope + intercept
            if where == 'above the band':
                break
    return codes + [4], moves


def window_checks(board, window, times, scenario, fit, convs, reads, start):
    """The board's belt window against its scenario: BELT_MDL_INFO, BELT_MDL_SET, off target the page read back, and
    with a conversion log each reading against it."""
    mode = SCENARIOS.get(scenario)
    info, rest = window[:3], window[3:]
    end = next((i + 1 for i, (q, _) in enumerate(rest) if q[4] == 4), len(rest))
    sets, back = rest[:end], rest[end:]
    replied = all(a is not None and a[3] == 0 and len(a) == REPLY.get(q[4], len(a)) for q, a in window)
    page = words(info[1][1][6:-1]) if replied and len(info) == 3 else None
    first = words(info[2][1][5:-1])[0] if replied and len(info) == 3 else None
    slope, intercept = fit.get(NAMES[board], (None, None))
    where = band(first * slope + intercept) if None not in (first, slope) else None
    checks = [(f'{board} scenario {scenario}: the first reading {first} is {where}', mode is not None and where == mode
               and [q[4] for q, _ in info] == INFO and replied,
               f'all answered with status 0 and their data {replied}')]
    if not checks[0][1] or page is None:
        return checks
    adc = [words(a[5:-1])[0] for q, a in sets if q[4] == 6]
    distances = [(q[5], words(q[6:-1])[0], a == q) for q, a in sets if q[4] == 8]
    codes, moves = replay(adc, slope, intercept) if adc else ([], [])
    checks.append((f'{board} BELT_MDL_SET as stock run_tension makes it from the words read',
                   [q[4] for q, _ in sets] == codes and [d for _, d, _ in distances] == moves
                   and all(up == 1 and echo for up, _, echo in distances),
                   f'codes {[q[4] for q, _ in sets]}, replayed {codes}; distances {[d for _, d, _ in distances]}, '
                   f'replayed {moves}'))
    low, high, bounds = first, first, []
    for q, a in sets + back:
        if q[4] == 8:
            half = (words(q[6:-1])[0] << 16) // 500
            high += -(-half // 2)
        elif q[4] == 6:
            word = words(a[5:-1])[0]
            bounds.append(low <= word <= high)
            low = word
    written = [(words(q[6:-1]), words(a[6:-1])) for q, a in sets if q[4] == 4]
    moved = sum(d for _, d, _ in distances)
    place = [page[0] + moved] + page[1:]
    checks.append((f'{board} every word between the one before and what the steps so far can add', all(bounds),
                   f'{len(bounds)} words, out of bounds {bounds.count(False)}'))
    checks.append((f'{board} write_flash: place {page[0]} + {moved}, read back', written == [(place, place)],
                   f'written and read back {written}'))
    final = band(adc[-1] * slope + intercept) if adc else None
    checks.append((f'{board} the last reading {adc[-1] if adc else None} is {final}',
                   final == ('above the band' if mode == 'above the band' else 'in band'), f'{len(adc)} readings'))
    if mode == 'in band':
        checks.append((f'{board} nothing after write_flash', not back, f'codes {[q[4] for q, _ in back]}'))
    else:
        page_back = words(back[1][1][6:-1]) if len(back) == 3 else None
        checks.append((f'{board} BELT_MDL_INFO after BELT_TENSION reads the page back',
                       [q[4] for q, _ in back] == INFO and page_back == place, f'codes {[q[4] for q, _ in back]}, '
                       f'page {page_back}'))
    if convs:
        checks += latched_checks(board, window, times, convs, reads, start)
    elif mode != 'in band':
        checks.append((f'{board} conversion log', False, f'none in {board}.renode.log, which {scenario} turns on'))
    return checks


def main(run, speed):
    """Prints each check; returns the exit status."""
    pieces = forwarded(run)
    belt = exchanges(pieces, set(BOARDS.values()))
    # run.sh's '<board> <p_ms>' per line, read at the run's end; the word is absent when the board's console held none
    read = run / 'belt_p_ms.txt'
    p_ms = dict((line.split() + [None])[:2] for line in read.read_text().splitlines()) if read.exists() else {}
    fired = False
    for board, address in BOARDS.items():
        overruns, lost = defects(pieces, board, speed)
        retried = [i for i, (q, a) in enumerate(belt[:-1]) if q[1] == address and a is None and belt[i + 1][0] == q]
        word = p_ms.get(board)
        bad = bool(overruns or lost or retried) or (word is not None and int(word) != 6000)
        fired |= bad
        changed = next((o for o in overruns if o[3] != 6000), None)
        first = (f', the first at {overruns[0][0]:.3f} s ({overruns[0][1]} bytes, index {overruns[0][2]}), p_ms '
                 + (f'{changed[3]} from {changed[0]:.3f} s' if changed else 'kept') if overruns else '')
        print(f'{"DEFECT" if bad else "ok    "} {board}: replay at {speed} virtual s per host s, '
              f'{len(overruns)} bursts over 32 bytes{first}, requests inside another burst {lost}; '
              f'unanswered and retried {len(retried)}; p_ms at the end '
              + (word or 'not read: judged on the replay and the retries alone'))

    klippy = (run / 'klippy.log').read_text(errors='replace')
    record = [json.loads(line) for line in (run / 'userland/gcode.jsonl').read_text().splitlines()]
    asked = sum(1 for e in record if e.get('method') == 'gcode/script')
    answered = sum(1 for e in record if 'result' in e) - 1  # the subscribe_output request's result
    failed = [e for e in record if {'error', 'timeout', 'closed'} & e.keys()]
    keys = sorted(set(re.findall(r'"code":\s*"(key\d+)"', klippy)))
    status = (run / 'exit_code').read_text().strip()
    checks = [('every script line answered', not failed and answered == asked, f'{answered}/{asked}'),
              ('no error key, no shutdown, exit 0', not keys and 'Transition to shutdown' not in klippy
               and status == '0', f'keys {keys}, exit {status}')]

    recorded, fit, start = scenarios(run), fits(record), bus_start(run)
    for board, address in BOARDS.items():
        path = run / f'{board}.renode.log'
        log = path.read_text(errors='replace') if path.exists() else ''
        checks += window_checks(board, [(q, a) for q, a in belt if q[1] == address], requested(pieces, address),
                                recorded.get(board), fit, conversions(log), sample_reads(log), start)

    # the x and y image answers no DATA 1 or 2 (notes/sensorless_homing.md, Motor control); diff.py
    # compares any reply between runs
    control = [(q[1], q[5], a is not None) for q, a in exchanges(pieces, {0x81, 0x82}) if q[4] == 0x05]
    checks.append(('MOTOR_CONTROL frames', [c[:2] for c in control] == CONTROL,
                   f'{" ".join(f"{a:x}:{d}" for a, d, _ in control)}, {len(control)} of {len(CONTROL)}, answered '
                   f'{sum(c[2] for c in control)}'))
    moves = [(s, float(d)) for s, d in re.findall(r'FORCE_MOVE (\S+) distance=(-?[\d.]+) velocity=60\.000', klippy)]
    checks.append(('FORCE_MOVEs at 60 mm/s', moves == SHAKE, f'{len(moves)} of {len(SHAKE)}'))
    checks += plant_end((run / 'mcu.renode.log').read_text(errors='replace'), record)

    for name, ok, detail in checks:
        print(f'{"UNDECIDED" if ok is None else "ok  " if ok else "FAIL"} {name}: {detail}')
    if fired:
        print('not judged: a belt board\'s receive defect fired')
        return 3
    oks = [ok for _, ok, _ in checks]
    return 1 if any(ok is not None and not ok for ok in oks) else 4 if None in oks else 0


if __name__ == '__main__':
    args = sys.argv[1:]
    if len(args) not in (1, 3):
        sys.exit(__doc__)
    speed = float(args[1]) if args[0] == '--speed' else None
    run = Path(args[-1])
    if speed is None:
        ratio = re.search(r'FAKETIME=\+0\.0x([0-9.]+)', (run / 'command.txt').read_text())
        if not ratio:
            sys.exit(f'{run}: no K2_BOOT_SCALE ratio in command.txt; give --speed')
        speed = float(ratio[1])
    sys.exit(main(run, speed))
