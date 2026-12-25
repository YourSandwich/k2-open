"""The cutter calibration: two live runs of gcode/calibrate_g28xy.gcode compared apart from what the x and y boards'
stall race moves. cut_pos_gate.sh runs tests/emulator/diff.py and
diff.py on copies without that (--before), tests/emulator/racing_pair.py on the race itself, and this tool on what the
copies leave out where the race does not decide it: the calibration exactly (a hit one pass deeper is the race in
the pass's last 0.1375 mm, reported, never masked), X's and Y's direction runs, the intervals between the homing
approaches, and what the race sets against each run's own plant log (the x and y boards' stall flag after homing,
mcu's view of the stall lines between their lows at each homing approach).

From a cold start (cut_pos_cold_gate.sh) the cold G28 is g5_diff.py's: it compares --stall-flag copies, which carry
only the stall flag canonical, diff.py the same copies' records from the cold G28's probe result on (--record), and
--cold checks the calibration and what the race sets.

usage: cut_pos_diff.py <run_a> <run_b>                (exit 1 when they differ, 2 when their mcu links or r differ
                                                      or a link cannot be told, link.py, or the link and r have no
                                                      INTERVAL_TOL)
       cut_pos_diff.py --cold <run_a> <run_b>         (the calibration and what the race sets only; exit 2 as above
                                                      on the links and r)
       cut_pos_diff.py --before <run> <new_dir>       (the copy the diffs compare: the run without what the race moves)
       cut_pos_diff.py --stall-flag <run> <new_dir>   (the run with only its stall flag canonical)
       cut_pos_diff.py --record <copy>                (in place: the copy's record from the cold G28's za line on)
       (--before and --stall-flag exit 2 when the run's reply frames do not map across its records, --record when the
       record has no single za line before MOTOR_CHECK_CUT_POS)
"""
import ast, json, re, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'emulator'))
import filament_flow_diff as flow
import link
import racing_pair
from leveling_diff import xy_oids
from run_c_check import crc8

REPORT_CLOCK = re.compile(r'\breport_clock=\d+')
TRSYNC = re.compile(r'^trsync_start oid=\d+ report_clock=(\d+)', re.M)
STEP_TOL = 2  # steps per direction run: racing_pair.py's TOL, the trigger race
# ticks, twice the largest spread of three stock pairs (equal counts 5, 5 and 0 apart): a run's moving time with equal
# step counts; a run whose count the race moved also differs by the extra steps' time (one step in a first approach:
# 47420)
MOVING_TOL = 10
# Ticks between the clocks of consecutive homing approaches, per mcu link and r (link.py): twice the largest spread of two runs
# of Creality's. The interval holds host latency too, because print_time restarts at the host's now after each halt
# (toolhead.py:258-263). A link and r without a pair is refused.
INTERVAL_TOL = {
    # one stock pair, 1134098 apart on the second interval, from Y's last approach to X's first (another pair 187177)
    (30769, 0.08): 2268196,
}
CALIBRATION = (('the hit', 'klippy.log', re.compile(r'final pos:[^\n]*')),
               ('the saved cut_pos_x', 'klippy.log', re.compile(r'save_config: set \[box\] cut_pos_x = [^\n]*')),
               ("the lever's counts", 'mcu.renode.log', re.compile(r'cutter: \d+ presses, \d+ cuts')))
BYTES = r"""b'(?:[^'\\]|\\.)*'|b"(?:[^"\\]|\\.)*\""""
# klippy's texts of a reply frame, each with how to read and write it; the scripted record holds the G-code
# response too, as an output
SERIAL_THREAD = ('the serial thread', re.compile(rf"(Serial_485: got \{{'#msgid': \d+, '#msg': )({BYTES})"),
                 ast.literal_eval, repr)
REQUEST = ('the request', re.compile(r'(cmd_485_send_data_with_response params: )(0xf7(?: 0x[0-9a-f]+)+)'),
           lambda text: bytes(int(v, 16) for v in text.split()), lambda frame: ' '.join(map(hex, frame)))
RESPONSE = ('the G-code response', re.compile(rf'(recv_result:)({BYTES})'), ast.literal_eval, repr)
OID13_PINS = re.compile(r'^buttons_add oid=13 pos=(\d+) pin=PB1[12] ', re.M)
OID13_STATES = re.compile(r'^buttons_state oid=13 ack_count=(\d+) state=(b.*)$')
ZA = re.compile(r'^// (?:save config )?za1:\S+ za2:\S+ z_max:\S+$')  # cold_g28_check.za_check's, as an output
STALL_MODE_READ = re.compile(r"^// data_send:b'\\x81\\x04\\x00\\x11\\x04'")
# record_cut's anchors as (the name a refusal gives, the output): MOTOR_CHECK_CUT_POS's first request, its stall mode
# read; the cold input shaper run's first sweep (shaper_diff.py), 1.1.7.0 klippy/extras/resonance_tester.py:177's
# respond_info("Testing axis %s"), the whole line so that no other axis's matches
CUT_POS_READ = ("MOTOR_CHECK_CUT_POS's stall mode read", STALL_MODE_READ)
SWEEP_X = ('"Testing axis x"', re.compile(r'// Testing axis x\Z'))


def before(run, dst):
    """A copy of the run for the diffs without what the race moves: X's and Y's stepping on mcu, each homing
    approach's start clock (trsync_start's report_clock, set by when klippy issued it), the positions read back at
    the triggers (stepper_position, which racing_pair.py judges within 2 steps), and where the run's own plant log
    accounts for them, mcu's view of the stall lines between their lows at each homing approach (oid13_between_lows)
    and the stall flag the x and y boards' replies carry after homing (stall_flagged)."""
    copied(run, dst)
    condition = racing_pair.stall_flag_condition(run)
    xy = xy_oids(run)
    lines = (run / 'mcu.txt').read_text(errors='replace').split('\n')
    (dst / 'mcu.txt').write_text('\n'.join(REPORT_CLOCK.sub('report_clock=<t>', line) for line in lines if not (
        line.split(' ', 1)[0] in ('queue_step', 'set_next_step_dir') and flow.oid(line) in xy)))
    rx = (run / 'mcu.rx.txt').read_text(errors='replace').splitlines()  # the condition's line indices are these
    approaches = condition['oid13_approaches']
    rx, found = oid13_between_lows(rx, approaches, oid13_mask(run))
    for name, (seen, holds) in found.items():
        print(oid13_line(run, name, approaches[name], seen) + (': compared without them' if holds else ': kept raw'))
    (dst / 'mcu.rx.txt').write_text(''.join(line + '\n' for line in rx if line is not None and not (
        line.startswith('stepper_position ') and flow.oid(line) in xy)))
    stall_flagged(run, dst, condition)


def copied(run, dst):
    """The run's regular files: Renode's FIFOs and the PTY links are not copied."""
    for path in run.rglob('*'):
        if path.is_file() and not path.is_symlink():
            target = dst / path.relative_to(run)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(path.read_bytes())


def stall_flag_copy(run, dst):
    """A copy of the run with only its stall flag canonical (stall_flagged), for g5_diff.py, which judges the rest of
    what the race moves."""
    copied(run, dst)
    stall_flagged(run, dst, racing_pair.stall_flag_condition(run))


def record_cut(copy, *, anchor=CUT_POS_READ):
    """The copy's record from the cold G28's probe result on, for diff.py: the outputs before it, up to its za line,
    are klippy.log's respond_info lines, which g5_diff.py's diff.py judges under its probe-window, za and usetime rules
    (all but x_park, y_park and TEST_SWAP's two, which g5_diff.py leaves uncompared too). Exit 2 unless exactly one za
    line precedes the anchor's first output, so a re-probe or a skipped probe is not cut in the wrong place."""
    named, pattern = anchor
    path = copy / 'userland/gcode.jsonl'
    lines = path.read_text().splitlines()
    outputs = [str(json.loads(line).get('output', '')) for line in lines]
    start = next((i for i, output in enumerate(outputs) if pattern.match(output)), None)
    za = [i for i, output in enumerate(outputs[:start]) if ZA.match(output)]
    if start is None or len(za) != 1:
        refuse(f'{copy.name}: {len(za)} za lines before {named}'
               + ('' if start is not None else ', which the record lacks'))
    path.write_text(''.join(line + '\n' for i, (line, output) in enumerate(zip(lines, outputs))
                            if not (output and i <= za[0])))


def oid13_mask(run):
    """The stall lines' bits in mcu's buttons oid 13."""
    return sum(1 << int(pos) for pos in OID13_PINS.findall((run / 'mcu.txt').read_text(errors='replace')))


def oid13_between_lows(rx, approaches, mask):
    """mcu's buttons oid 13 between each homing approach's two stall lows (racing_pair.stall_flag_condition's
    oid13_approaches): per approach the states in its lines that hold one stall line low, and whether they are the
    stall bit of the line its plant log has falling second (absent only where both fell on the retract); and rx
    without the states of each approach that agrees, its oid 13 messages renumbered. A message's ack_count is the index
    of its first state (1.1.7.0 klippy/extras/buttons.py:57-66, handle_buttons_state), so a state left out moves every
    later message's down by one, as a run without it numbers them; a message left with none is None. The 8-bit
    ack_count is not unwrapped: these gates stay far below 256, and past a wrap the renumbering stops, so a pair whose
    runs left out different counts fails there rather than passes."""
    found, left_out = {}, set()
    for name, (bit, absent_ok, lines) in approaches.items():
        held = [(int(m[1]) + k, s) for i in lines for m in [OID13_STATES.match(rx[i])]
                for k, s in enumerate(ast.literal_eval(m[2])) if s & mask not in (0, mask)]
        seen = sorted({s & mask for _, s in held})
        found[name] = seen, seen == [bit] if lines else absent_ok
        if found[name][1]:
            left_out |= {index for index, _ in held}
    out = list(rx)
    for i, line in enumerate(rx):
        m = OID13_STATES.match(line)
        if m and left_out:
            kept = [(int(m[1]) + k, s) for k, s in enumerate(ast.literal_eval(m[2])) if int(m[1]) + k not in left_out]
            out[i] = (f'buttons_state oid=13 ack_count={kept[0][0] - sum(j < kept[0][0] for j in left_out)} '
                      f'state={bytes(s for _, s in kept)!r}') if kept else None
    return out, found


def oid13_line(run, name, approach, seen):
    bit, absent_ok, lines = approach
    return (f'{run.name}: oid 13 between the {name} stall lows {seen if lines else "absent"}, its plant log gives '
            f'0x{bit:02x}{" or absent" if absent_ok else ""}')


def xy_reply(frame):
    return len(frame) > 4 and frame[0] == 0xF7 and frame[1] in (0x81, 0x82)


def reply_flags(condition, frames):
    """Per x and y board: the flag its plant log gives, its window, its replies there and the flags they carry."""
    out = {}
    for addr in (0x81, 0x82):
        bit, window = condition[addr]
        own = [i for i in window if xy_reply(frames[i]) and frames[i][1] == addr]
        out[addr] = bit, window, own, sorted({frames[i][3] & 1 for i in own})
    return out


def flags_line(run, addr, bit, window, carried):
    return (f'{run.name}: 0x{addr:02x} replies in frames {window.start}-{window.stop - 1} carry stall flag {carried}, '
            f'its plant log gives {bit}')


def refuse(message):
    print(message, file=sys.stderr)
    sys.exit(2)


def rewritten(texts, kind, old, new, where):
    """texts with the k-th x or y board reply of this kind written as new[k], each read back as old[k] first, and
    as many as old; else exit 2, as the records would not map."""
    name, pattern, read, write = kind
    k = 0

    def one(m):
        nonlocal k
        frame = read(m[2])
        if not xy_reply(frame):
            return m[0]
        if k == len(old) or frame != old[k]:
            refuse(f'{where}, {name}: x or y board reply {k} reads {frame.hex()}, rs485.rx has '
                   f'{old[k].hex() if k < len(old) else "no more"}')
        k += 1
        return m[0] if new[k - 1] == frame else m[1] + write(new[k - 1])

    out = [pattern.sub(one, text) for text in texts]
    if k != len(old):
        refuse(f'{where}, {name}: {k} x or y board replies, rs485.rx has {len(old)}')
    return out


def stall_flagged(run, dst, condition):
    """The copy's x and y board replies with the stall flag (STATE bit 0) at 0 in each board's window after homing
    (racing_pair.stall_flag_condition) and the CRC recomputed, in rs485.rx, klippy.log and the record alike, where
    the board's replies there carry the flag the run's own plant log gives: 11 02 freezes the flag at whichever of
    the trigger and the X retract came first, a host-timed race (notes/sensorless_homing.md). A board whose
    replies disagree with its plant log keeps its raw bytes, and flag_checks fails it."""
    frames = flow.diff.frames((run / 'rs485.rx').read_bytes())
    new = list(frames)
    for addr, (bit, window, own, carried) in reply_flags(condition, frames).items():
        if carried == [bit]:
            for i in own:
                frame = bytearray(frames[i])
                frame[3] &= 0xFE
                frame[-1] = crc8(frame[2:-1])
                new[i] = bytes(frame)
        print(flags_line(run, addr, bit, window, carried) + (': compared as 0' if carried == [bit] else ': kept raw'))
    written_replies(run, dst, frames, new)


def written_replies(run, dst, frames, new):
    """dst's rs485.rx, klippy.log and record: the run's, with its frames written as new, each x and y board reply
    changed in klippy.log and the record as in rs485.rx."""
    replies = [i for i, frame in enumerate(frames) if xy_reply(frame)]
    old, new_replies = [frames[i] for i in replies], [new[i] for i in replies]
    log = (run / 'klippy.log').read_text()
    for kind in (SERIAL_THREAD, REQUEST, RESPONSE):
        log, = rewritten([log], kind, old, new_replies, f'{run.name}/klippy.log')
    records = (run / 'userland/gcode.jsonl').read_text().splitlines()
    events = [json.loads(line) for line in records]
    outputs = [i for i, event in enumerate(events) if 'output' in event]
    texts = rewritten([events[i]['output'] for i in outputs], RESPONSE, old, new_replies,
                      f'{run.name}/userland/gcode.jsonl')
    for i, text in zip(outputs, texts):
        if text != events[i]['output']:
            events[i]['output'] = text
            records[i] = json.dumps(events[i])
    (dst / 'rs485.rx').write_bytes(b''.join(new))
    (dst / 'klippy.log').write_text(log)
    (dst / 'userland/gcode.jsonl').write_text(''.join(record + '\n' for record in records))


def calibration_checks(a, b):
    checks = []
    for name, file, pattern in CALIBRATION:
        found = [pattern.findall((run / file).read_text(errors='replace')) for run in (a, b)]
        checks.append((f'{name} equal: {found[0]} / {found[1]}', bool(found[0]) and found[0] == found[1]))
    return checks


def largest_intervals(lines):
    """Per stepper oid, each direction run's largest step interval in ticks, the runs split as
    filament_flow_diff.stepper_runs splits them and a dwell's host-timed first gap left out as it leaves it out."""
    runs, direction = {}, {}
    for line in lines:
        name, fields = line.split(' ', 1)[0], dict(re.findall(r'(\w+)=(-?\d+)', line))
        if name == 'set_next_step_dir' and direction.get(fields['oid']) != fields['dir']:
            direction[fields['oid']] = fields['dir']
            runs.setdefault(fields['oid'], []).append(0)
        elif name == 'queue_step':
            interval, count, add = int(fields['interval']), int(fields['count']), int(fields['add'])
            first = 1 if interval >= flow.diff.DWELL_TICKS else 0  # the k-th step's interval is interval + k * add
            run = runs.setdefault(fields['oid'], [0])
            if first < count:
                run[-1] = max(run[-1], interval + first * add, interval + (count - 1) * add)
    return runs


def run_checks(a, b):
    """X's and Y's stepping on mcu as filament_flow_diff's direction runs [direction, steps, moving ticks]: the same
    directions, the counts within the race's STEP_TOL, the moving time within MOVING_TOL plus the extra steps' time,
    the count difference at that run's largest step interval."""
    lines = [flow.after_config(run, 'mcu.txt', 'finalize_config') for run in (a, b)]
    runs, largest = [flow.stepper_runs(ls) for ls in lines], [largest_intervals(ls) for ls in lines]
    checks = []
    for oid in sorted(xy_oids(a)):
        ra, rb = runs[0].get(oid, []), runs[1].get(oid, [])
        steps, equal, over = 0, 0, []
        for i, (p, q, la, lb) in enumerate(zip(ra, rb, largest[0].get(oid, []), largest[1].get(oid, []))):
            apart, extra = abs(p[2] - q[2]), abs(p[1] - q[1])
            steps = max(steps, extra)
            equal = max(equal, apart) if not extra else equal
            if apart > extra * max(la, lb) + MOVING_TOL:
                over.append((i, apart, extra * max(la, lb) + MOVING_TOL))
        checks += [(f'oid {oid}: {len(ra)}/{len(rb)} direction runs, the same directions',
                    [r[0] for r in ra] == [r[0] for r in rb]),
                   (f'oid {oid}: steps per run at most {steps} apart (<= {STEP_TOL})', steps <= STEP_TOL),
                   (f"oid {oid}: moving time per run within {MOVING_TOL} ticks plus the extra steps' time (equal "
                    f'counts at most {equal} apart); over it (run, ticks apart, allowed): {over}', not over)]
    return checks


def pair_link(a, b):
    """The mcu link and r both runs had (link.pair), else exit 2: host-timed rules compare runs on one link and one r
    only."""
    try:
        return link.pair(a, b)
    except link.Unknown as e:
        refuse(str(e))


def interval_checks(a, b, key):
    """The intervals between homing approaches within the tolerance of the pair's mcu link and r (pair_link), else
    exit 2 when they have none."""
    if key not in INTERVAL_TOL:
        refuse(f'no stock pair for {link.at(key)}: INTERVAL_TOL has {link.held(INTERVAL_TOL)}')
    clocks = [[int(v) for v in TRSYNC.findall((run / 'mcu.txt').read_text(errors='replace'))] for run in (a, b)]
    ia, ib = ([q - p for p, q in zip(c, c[1:])] for c in clocks)
    apart = max((abs(p - q) for p, q in zip(ia, ib)), default=0)
    return [(f'{len(ia)}/{len(ib)} intervals between homing approaches, at most {apart} ticks apart '
             f'(<= {INTERVAL_TOL[key]}, the {key[0]} Bd link)', len(ia) == len(ib) and apart <= INTERVAL_TOL[key])]


def flag_checks(run):
    """What the stall race sets, against the run's own plant log: each x and y board's replies in its window carry
    the flag it gives, and mcu's buttons oid 13 between the stall lows at each homing approach holds the stall bit it
    gives."""
    condition = racing_pair.stall_flag_condition(run)
    frames = flow.diff.frames((run / 'rs485.rx').read_bytes())
    checks = [(flags_line(run, addr, bit, window, carried), carried == [bit])
              for addr, (bit, window, _, carried) in reply_flags(condition, frames).items()]
    approaches = condition['oid13_approaches']
    _, found = oid13_between_lows((run / 'mcu.rx.txt').read_text(errors='replace').splitlines(), approaches,
                                  oid13_mask(run))
    return checks + [(oid13_line(run, name, approaches[name], seen), holds) for name, (seen, holds) in found.items()]


def main(a, b):
    key = pair_link(a, b)
    return flow.verdict(calibration_checks(a, b) + run_checks(a, b) + interval_checks(a, b, key)
                        + flag_checks(a) + flag_checks(b))


def cold(a, b):
    pair_link(a, b)
    return flow.verdict(calibration_checks(a, b) + flag_checks(a) + flag_checks(b))


if __name__ == '__main__':
    mode, *args = sys.argv[1:]
    paths = [Path(arg) for arg in args]
    if mode == '--before':
        before(*paths)
    elif mode == '--stall-flag':
        stall_flag_copy(*paths)
    elif mode == '--record':
        record_cut(*paths)
    elif mode == '--cold':
        sys.exit(cold(*paths))
    else:
        sys.exit(main(Path(mode), *paths))
