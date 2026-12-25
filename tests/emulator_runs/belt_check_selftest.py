"""Self-test for belt_check.py on synthetic runs at r 0.09: BELT_TENSION in band (scenarios/belt_21, belt_22) and off
target (belt_21_low, belt_22_high, with gcode/belt_tension_off.gcode's page read back), then alterations, each with the
exit status and the line it must print.

usage: python3 tests/emulator_runs/belt_check_selftest.py
"""
import datetime, json, os, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
from belt_check import BYTE, IDLE

CHECK = Path(__file__).with_name('belt_check.py')
R = 0.09
START = datetime.datetime(2026, 10, 11, 12, 0, 0)  # the fixture bus's start, local time
PAGES = {0x21: [1000, 1000000, 1100000], 0x22: [1200, 1000000, 1100000]}
SLOPE, INTERCEPT = '0.00019999999999999958', '-59.99999999999944'  # as np.polyfit prints them for these pages
SHAKE = ['stepper_x distance=-200.000', 'stepper_y distance=200.000', 'stepper_x distance=200.000',
         'stepper_y distance=-200.000'] * 4
# belt_21_low's rounds as stock run_tension makes them from 980000 with immediate reads, worked out apart from
# belt_check.py (the run's floats: 136.00000000000014 N first, so int(aimpull) is 3), each word the rest plus half the
# half-steps so far, rounded down
LOW_MOVES = [4, 3, 2, 1] + [5] * 14 + [4, 4, 3, 2]
LOW_WORDS = [980262, 980458, 980589, 980655, 980982, 981310, 981637, 981965, 982292, 982620, 982947, 983275, 983602,
             983930, 984257, 984585, 984912, 985240, 985502, 985764, 985960, 986091]


def frame(address, function, data=b''):
    return bytes([0xF7, address, len(data) + 3, 0, function]) + bytes(data) + b'\x00'


def be(*values):
    return b''.join(v.to_bytes(4, 'big') for v in values)


def exchange(address, function, data=b'', reply=None):
    party = f'mot{address:x}' if address in (0x81, 0x82) else f'belt{address:x}'
    return frame(address, function, data), party, frame(address, function, data if reply is None else reply)


def info(address, place, word):
    return [exchange(address, 0, reply=b'\x01\x02\x03\x04'),
            exchange(address, 2, b'\x03', b'\x03' + be(place, *PAGES[address][1:])),
            exchange(address, 6, reply=be(word))]


def shake():
    return [exchange(motor, 5, bytes([data])) for data in (2, 1) for motor in (0x81, 0x82)]


def exchanges(off=False):
    """BELT_TENSION's exchanges per board in order, then off target the page read back."""
    out = []
    for address, place in ((0x21, 1000), (0x22, 1200)):
        rest = (980000 if address == 0x21 else 1015000) if off else 1000000
        out += info(address, place, rest) + [exchange(address, 6, reply=be(rest))]
        if off and address == 0x21:
            for units, word in zip(LOW_MOVES, LOW_WORDS):
                out += [exchange(address, 8, b'\x01' + be(units)), exchange(address, 6, reply=be(word))]
            out += shake() + shake()
            place += sum(LOW_MOVES)
        elif off:
            out += [exchange(address, 6, reply=be(rest))] + shake() + [exchange(address, 6, reply=be(rest))] + shake() \
                + [exchange(address, 6, reply=be(rest))]
        else:
            out += shake() + shake()
        out += [exchange(address, 4, b'\x03' + be(place, *PAGES[address][1:]))]
    if off:
        out += info(0x21, 1000 + sum(LOW_MOVES), LOW_WORDS[-1]) + info(0x22, 1200, 1015000)
    return out


def lines_of(xs):
    """rs485.log's lines (host time, party, bytes): an exchange every 0.2 s, each reply 60 ms (5.4 virtual ms) after
    its request, past the idle judge's 3 ms after a 19-byte request as a board's reply always is."""
    return [l for i, (q, party, a) in enumerate(xs)
            for l in ((100 + 0.2 * i, 'klippy', q), (100.06 + 0.2 * i, party, a))]


def commands(off):
    """The record's BELT_MDL_* commands as their outputs end: the fit, then MDL_NAME."""
    names = ['mdlx', 'mdlx', 'mdly', 'mdly'] + (['mdlx', 'mdly'] if off else [])
    return [{'output': text} for name in names for text in (f'// slope:{SLOPE}', f'// intercept:{INTERCEPT}',
                                                              f'// MDL_NAME: {name}')]


def record_of(off, m114='X:225.000 Y:345.000 Z:0.000 E:0.000', error=False):
    script = ['BELT_TENSION'] + (['BELT_MDL_INFO MDL_NAME=mdlx', 'BELT_MDL_INFO MDL_NAME=mdly'] if off else [])
    record = [{'method': 'gcode/subscribe_output'}, {'result': {}}]
    for i, line in enumerate(script):
        record.append({'method': 'gcode/script', 'params': {'script': line}})
        if i == 0:
            record += commands(off)[:12]
        elif off:
            record += commands(off)[9 + 3 * i:12 + 3 * i]
        record.append({'error': 'WebRequestError'} if error and i == 0 else {'result': {}})
    return record + [{'method': 'gcode/script', 'params': {'script': 'M114'}}, {'output': m114}, {'result': {}}]


def conversion_log(lines, address, shift=None, extra=None, clocks=None):
    """A board's renode.log as CS1237.cs's LogConversions writes it: one conversion 5 ms (virtual) before the board
    takes each code-6 request (its bus time x R, plus the frame's link time and the idle judge), with that request's
    reply word, between one at boot and one after; wall stamps from START, paced at R. shift (n, s) moves the n-th of
    those by s; extra (n, d) adds a conversion 2 ms after the n-th, its value d more. clocks adds the transaction
    lines: a read 0.1 ms after each conversion, 27 clocks, and clocks for the added one's."""
    convs = [(t * R + len(q) * BYTE + IDLE - 0.005, int.from_bytes(lines[k + 1][2][5:9], 'big'))
             for k, (t, party, q) in enumerate(lines) if party == 'klippy' and q[1] == address and q[4] == 6]
    if shift:
        convs[shift[0]] = (convs[shift[0]][0] + shift[1], convs[shift[0]][1])
    convs = [(0.302, convs[0][1])] + convs + [(convs[-1][0] + 0.1, convs[-1][1])]
    if extra:
        convs.insert(extra[0] + 2, (convs[extra[0] + 1][0] + 0.002, convs[extra[0] + 1][1] + extra[1]))
    out = []
    for n, (v, value) in enumerate(convs, 1):
        wall = START + datetime.timedelta(seconds=v / R)
        out.append(f'[{wall:%H:%M:%S}.{wall.microsecond // 100:04d}]  [INFO] gpioPortC.cs1237: conversion {n} at '
                   f'00:{int(v // 60):02d}:{v % 60:012.9f}: {value}\n')
        if clocks:
            out.append(f'[{wall:%H:%M:%S}.{wall.microsecond // 100:04d}]  [INFO] gpioPortC.cs1237: transaction {n} at '
                       f'00:{int(v // 60):02d}:{v % 60 + 0.0001:012.9f}: {value}, '
                       f'{clocks if extra and n == extra[0] + 3 else 27} clocks\n')
    return ''.join(out)


def write_run(root, name, off=False, lines=None, klippy=None, record=None, p_ms=None, scenarios=None, convs=True,
              shift=None, origin=False, lag=0, extra=None, clocks=None):
    """A run dir with the files of a passing run, each replaced where given."""
    run = Path(root) / name
    (run / 'userland').mkdir(parents=True)
    lines = lines_of(exchanges(off)) if lines is None else lines
    (run / 'rs485.log').write_text(''.join(f'{t:.6f} {p} {d.hex()}\n' for t, p, d in lines))
    os.utime(run / 'rs485.log', (START.timestamp() + lines[-1][0] + lag,) * 2)
    if origin:
        (run / 'relays.txt').write_text(f'mcu origin {START.timestamp() - 3:.6f}\n'
                                        f'rs485 origin {START.timestamp():.6f}\n')
    for board, address in (('belt21', 0x21), ('belt22', 0x22)):
        if off and convs:
            (run / f'{board}.renode.log').write_text(conversion_log(lines, address, *(
                (shift, extra) if address == 0x21 else (None, None)), clocks))
    (run / 'klippy.log').write_text(klippy if klippy is not None else ''.join(
        f'FORCE_MOVE {m} velocity=60.000 accel=0.000\n' for m in SHAKE))
    record = record_of(off) if record is None else record
    (run / 'userland/gcode.jsonl').write_text(''.join(json.dumps(e) + '\n' for e in record))
    (run / 'mcu.renode.log').write_text('plant: edges x 0 y 0, TIM3 counts x 0 y 0, carriage 225.650 344.363 mm\n')
    (run / 'command.txt').write_text(f'FAKETIME=+0.0x{R} FAKETIME_DISABLE_SHM=1\n')
    (run / 'exit_code').write_text('0\n')
    scenarios = (['belt_21_low', 'belt_22_high'] if off else None) if scenarios is None else scenarios
    if scenarios:
        (run / 'belt_scenarios.txt').write_text(f'belt21 {scenarios[0]}\nbelt22 {scenarios[1]}\n')
    if p_ms is not None:
        (run / 'belt_p_ms.txt').write_text(''.join(f'{b} {w}\n' for b, w in p_ms.items()))
    return run


def altered(change, off=False):
    """The passing run's rs485.log lines with change(lines) applied; line 2i is exchange i's request, 2i + 1 its
    reply."""
    lines = lines_of(exchanges(off))
    change(lines)
    return lines


def set_line(lines, i, data):
    lines[i] = (lines[i][0], lines[i][1], data)


def splice(lines, i, j, new):
    lines[i:j] = new


def at(off, address, function, nth=0):
    """The index of the nth exchange to this address with this function."""
    found = [i for i, (q, _, _) in enumerate(exchanges(off)) if q[1] == address and q[4] == function]
    return found[nth]


def insert_exchange(lines, k, request, party, reply=None):
    """An exchange (its reply the request's echo unless given) in the 0.14 s before line k's request: 95 and 50 ms
    before it, so every gap is past the boards' 3 ms idle window at r 0.09."""
    t = lines[k][0]
    lines[k:k] = [(t - 0.095, 'klippy', request), (t - 0.05, party, request if reply is None else reply)]


def move_one_more(lines):
    i = at(True, 0x21, 8, 5)
    set_line(lines, 2 * i, frame(0x21, 8, b'\x01' + be(LOW_MOVES[5] + 1)))
    set_line(lines, 2 * i + 1, frame(0x21, 8, b'\x01' + be(LOW_MOVES[5] + 1)))


burst = [(99.0 + k * 0.002, p, frame(0x83, 6, b'\x02\x09' * 4)) for k, p in enumerate(['klippy', 'mot83'] * 2)]
LOW_LAST = 1000 + sum(LOW_MOVES)
CASES = [
    # (name, write_run arguments, exit status, a line the output must contain)
    ('in band', {}, 0, 'ok   belt21 BELT_MDL_SET as stock run_tension makes it from the words read'),
    ('in band, p_ms read 6000 on both boards', {'p_ms': {'belt21': 6000, 'belt22': 6000}}, 0, 'p_ms at the end 6000'),
    ("in band, belt21's console held no value", {'p_ms': {'belt21': '', 'belt22': 6000}}, 0,
     'p_ms at the end not read'),
    ('in band, the first word 0, no burst: a failure, not a skip',
     {'lines': altered(lambda l: set_line(l, 5, frame(0x21, 6, bytes(4))))}, 1, 'FAIL belt21 scenario belt_21'),
    ('in band, a 56-byte burst before BELT_TENSION', {'lines': altered(lambda l: splice(l, 0, 0, burst))}, 3,
     'DEFECT belt21'),
    ('in band, a belt request dropped and retried', {'lines': altered(lambda l: splice(
        l, 1, 2, [(100.08, 'klippy', l[0][2]), (100.14, 'belt21', l[1][2])]))}, 3, 'unanswered and retried 1'),
    ('in band, a belt request 5 ms after a motor reply', {'lines': altered(lambda l: splice(
        l, 0, 0, [(99.995, 'mot81', frame(0x81, 5, b'\x02'))]))}, 3, 'requests inside another burst [100.0]'),
    ('in band, p_ms read 0 on belt22', {'p_ms': {'belt21': 6000, 'belt22': 0}}, 3, 'DEFECT belt22'),
    ('in band, a written page word +1', {'lines': altered(lambda l: set_line(l, 2 * at(False, 0x21, 4), frame(
        0x21, 4, b'\x03' + be(1001, 1000000, 1100000))))}, 1, 'FAIL belt21 write_flash'),
    ('in band, a belt exchange after write_flash', {'lines': altered(lambda l: insert_exchange(
        l, 2 * at(False, 0x22, 0), frame(0x21, 6), 'belt21', frame(0x21, 6, be(1000000))))}, 1,
     'FAIL belt21 nothing after write_flash'),
    ('in band, a reading without its word', {'lines': altered(lambda l: set_line(l, 5, frame(0x21, 6)))}, 1,
     'FAIL belt21 scenario belt_21'),
    ('in band, MOTOR_CONTROL DATA=2 sent as 1', {'lines': altered(lambda l: set_line(
        l, 2 * at(False, 0x81, 5), frame(0x81, 5, b'\x01')))}, 1, 'FAIL MOTOR_CONTROL frames'),
    ('a FORCE_MOVE missing', {'klippy': ''.join(f'FORCE_MOVE {m} velocity=60.000 accel=0.000\n'
                                                for m in SHAKE[1:])}, 1, 'FAIL FORCE_MOVEs'),
    ('a FORCE_MOVE reversed', {'klippy': ''.join(f'FORCE_MOVE {m} velocity=60.000 accel=0.000\n'
                                                 for m in ['stepper_x distance=200.000'] + SHAKE[1:])}, 1,
     'FAIL FORCE_MOVEs'),
    ('an error key', {'klippy': ''.join(f'FORCE_MOVE {m} velocity=60.000 accel=0.000\n' for m in SHAKE)
                      + '{"code":"key718", "msg":"Belt tensioning timeout"}\n'}, 1, 'FAIL no error key'),
    ('BELT_TENSION answered with an error', {'record': record_of(False, error=True)}, 1,
     'FAIL every script line answered'),
    ('M114 1 mm off the plant', {'record': record_of(False, 'X:226.000 Y:345.000 Z:0.000 E:0.000')}, 1,
     'FAIL plant end'),
    ('off target', {'off': True}, 0, 'ok   belt21 BELT_MDL_INFO after BELT_TENSION reads the page back'),
    ('off target, 0x22 re-read three times', {'off': True}, 0,
     'ok   belt22 BELT_MDL_SET as stock run_tension makes it from the words read: codes [6, 6, 6, 6, 4]'),
    ('belt_21_low recorded, the board in band', {'scenarios': ['belt_21_low', 'belt_22']}, 1,
     'FAIL belt21 scenario belt_21_low: the first reading 1000000 is in band'),
    ('off target, a move one unit more than stock run_tension asks', {'off': True, 'lines': altered(
        move_one_more, True)}, 1, 'FAIL belt21 BELT_MDL_SET'),
    ('off target, a word past what the steps so far can add', {'off': True, 'lines': altered(lambda l: set_line(
        l, 2 * at(True, 0x21, 6, 3) + 1, frame(0x21, 6, be(LOW_WORDS[1] + 400))), True)}, 1, 'FAIL belt21 every word'),
    ('off target, a round missing', {'off': True, 'lines': altered(lambda l: splice(
        l, 2 * at(True, 0x21, 8, 7), 2 * at(True, 0x21, 8, 8), []), True)}, 1, 'FAIL belt21 BELT_MDL_SET'),
    ('off target, a 0x22 re-read missing', {'off': True, 'lines': altered(lambda l: splice(
        l, 2 * at(True, 0x22, 6, 2), 2 * at(True, 0x22, 6, 2) + 2, []), True)}, 1, 'FAIL belt22 BELT_MDL_SET'),
    ('off target, a code 8 to 0x22', {'off': True, 'lines': altered(lambda l: insert_exchange(
        l, 2 * at(True, 0x22, 6, 2), frame(0x22, 8, b'\x01' + be(1)), 'belt22'), True)}, 1, 'FAIL belt22 BELT_MDL_SET'),
    ('off target, write_flash place +1', {'off': True, 'lines': altered(lambda l: set_line(
        l, 2 * at(True, 0x21, 4), frame(0x21, 4, b'\x03' + be(LOW_LAST + 1, 1000000, 1100000))), True)}, 1,
     'FAIL belt21 write_flash'),
    ('off target, the page read back with place +1', {'off': True, 'lines': altered(lambda l: set_line(
        l, 2 * at(True, 0x21, 2, 1) + 1, frame(0x21, 2, b'\x03' + be(LOW_LAST + 1, 1000000, 1100000))), True)}, 1,
     'FAIL belt21 BELT_MDL_INFO after BELT_TENSION'),
    ('off target, no conversion log', {'off': True, 'convs': False}, 1, 'FAIL belt21 conversion log'),
    ('off target, a reading one conversion early', {'off': True, 'shift': (5, 0.010)}, 1,
     'FAIL belt21 each reading the conversion latched'),
    ('off target, a conversion 0.5 ms after the board took its request', {'off': True, 'shift': (5, 0.0055)}, 0,
     '24 exact, 1 within the 1 ms allowance'),
    ('off target, the bus origin in relays.txt, the log written 5 s after its last read', {'off': True, 'origin': True,
     'lag': 5}, 0, '25 exact, 0 within'),
    ('off target, the log written 5 s late and no relays.txt: the mtime rule misplaces every read', {'off': True,
     'lag': 5}, 1, 'FAIL belt21 each reading the conversion latched'),
    ('off target, no transaction log, a conversion 3 ms before the board took its request and the reading the one '
     'before it', {'off': True, 'extra': (5, 7)}, 4, 'UNDECIDED belt21 each reading the conversion latched'),
    ('off target, that conversion taken by a configuration read (46 clocks)', {'off': True, 'extra': (5, 7),
     'clocks': 46}, 0, 'ok   belt21 each reading the sample of the last read before the board took the request: 25 '
     'exact'),
    ('off target, that conversion taken by a read (27 clocks)', {'off': True, 'extra': (5, 7), 'clocks': 27}, 1,
     'FAIL belt21 each reading the sample of the last read'),
    ('off target, no page read back', {'off': True, 'lines': altered(lambda l: splice(
        l, 2 * at(True, 0x21, 0, 1), len(l), []), True)}, 1, 'FAIL belt21 BELT_MDL_INFO after BELT_TENSION'),
]

failed = 0
with tempfile.TemporaryDirectory() as tmp:
    for number, (name, arguments, status, line) in enumerate(CASES):
        run = write_run(tmp, str(number), **arguments)
        done = subprocess.run([sys.executable, CHECK, str(run)], capture_output=True, text=True)
        ok = done.returncode == status and line in done.stdout
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {done.returncode} (want {status}), {line!r} '
              f'{"printed" if line in done.stdout else "missing"}')
        if not ok:
            print(done.stdout + done.stderr)
sys.exit(failed > 0)
