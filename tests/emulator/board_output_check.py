"""Judge the board-output check of one run made by board_output_live.py: did each motor board's own output state stay
unchanged while the MOTOR_GET reads ran, and did the same logging see the change the positive arm makes? It covers what
the image commands (TIM1's compares and set-up, its output pins' levels and modes, TIM3), not what a driver stage behind
the pins does.

usage: board_output_check.py <run dir>   (exit 0 when every board passes, 1 when one fails, 2 on a bad argument or a
                                          run without board_output.txt)

Per board (mot81 x, mot82 y, mot83 z, mot84 z1), from <run dir>/board_output.txt (the driver's wall times),
<board>.renode.log (LogPeripheralAccess lines, stamped with host time, in the board's own order) and
<board>.renode.console (the monitor reads, taken while logging was off; the first set is the before read):
- W, from the board's first logged access to the driver's first arm write, must hold:
  - every write to a watched TIM1 or TIM3 register writes its at-rest value, W's first written value, which must
    equal the before read;
  - no TIM3 CNT write (the control switch writes it, notes/motor_board_outputs.md);
  - no write changes the level or the mode of a watched pin, against the before read;
  - exactly two replies (dma1 channel 2 MADDR writes).
- P, from the first arm write on, must show a change in TIM3 CTLR1 and in one of the compares.
Values are compared, accesses never counted: the image rewrites the same values every control step. A line Renode
repeats with ' (N)' appended repeats the access before it, so it is skipped: the counts are of distinct lines.
PB9 and PC13 change at rest and are reported apart, as rising edges per 1000 TIM1 updates (INTFR writes, one per
update interrupt) in the lead-in, between the two replies and after them; PA4 and PB3 are named with their reasons.
"""
import datetime, re, sys
from pathlib import Path

USAGE = 'usage: board_output_check.py <run dir>'
BOARDS = {'mot81': 'x', 'mot82': 'y', 'mot83': 'z', 'mot84': 'z1'}
ACCESS = re.compile(r'^\[(\d\d:\d\d:\d\d\.\d+)\]\s+\[INFO\] (?:\w+/)?(timer1|timer3|gpioPort[ABC]|dma1): '
                    r'\[cpu: 0x[0-9A-F]+\] (Read|Write)\w+ (?:from|to) 0x([0-9A-F]+) \(\w*\), '
                    r'(?:returned|value) 0x([0-9A-F]+)$')
READ = re.compile(r'^sysbus Read(?:Word|DoubleWord) (0x[0-9a-fA-F]+)$')
VALUE = re.compile(r'^(0x[0-9A-Fa-f]+)$')
BASE = {'timer1': 0x40012C00, 'timer3': 0x40000400, 'gpioPortA': 0x40010800, 'gpioPortB': 0x40010C00,
        'gpioPortC': 0x40011000}
REGISTERS = {('timer1', 0x00): 'TIM1 CTLR1', ('timer1', 0x18): 'TIM1 CHCTLR1', ('timer1', 0x1C): 'TIM1 CHCTLR2',
             ('timer1', 0x20): 'TIM1 CCER', ('timer1', 0x34): 'TIM1 CH1CVR', ('timer1', 0x38): 'TIM1 CH2CVR',
             ('timer1', 0x3C): 'TIM1 CH3CVR', ('timer1', 0x40): 'TIM1 CH4CVR', ('timer1', 0x44): 'TIM1 BDTR',
             ('timer3', 0x00): 'TIM3 CTLR1'}
COMPARES = {'TIM1 CH1CVR', 'TIM1 CH2CVR', 'TIM1 CH3CVR', 'TIM1 CH4CVR'}
TIM3_CNT, INTFR, REPLY = ('timer3', 0x24), ('timer1', 0x10), ('dma1', 0x28)
OUTDR, BSHR, BCR, CFGLR, CFGHR = 0x0C, 0x10, 0x14, 0x00, 0x04
SETS, CLEARS = {BSHR: 0x1}, {BSHR: 0x10000, BCR: 0x1}  # a pin's bits in each register, shifted by the pin number
LEVELS = {'gpioPortA': (0, 12, 15), 'gpioPortB': (3, 12, 13)}
MODES = {'gpioPortA': (0, 8, 9, 10, 11, 12, 15), 'gpioPortB': (3, 12, 13)}  # PA8-PA11 are TIM1 CH1-CH4
APART = {('gpioPortB', 9): 'PB9', ('gpioPortC', 13): 'PC13'}
NAMED = ('PA4: SPI1 chip select, toggled at every encoder read (each control step), not a drive output',
         'PB3: stall and protection output, re-driven low every task in emergency_pin_mode 1, left alone in mode 2 '
         '(sensorless_homing.md); its level is held to the rule above',
         'not output state: TIM1 INTFR and the update interrupt\'s reads, TIM3 CNT reads, input reads, dma1 '
         'channels 2 and 3 (the RS485 replies and receives)')


def day_seconds(stamp):
    h, m, s = stamp.split(':')
    return int(h) * 3600 + int(m) * 60 + float(s)


def events(run):
    """{board: {event: seconds of the day}} from board_output.txt lines '<board> <event> <epoch s>'."""
    found = {}
    for line in (run / 'board_output.txt').read_text(errors='replace').splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[0] in BOARDS:
            try:
                at = datetime.datetime.fromtimestamp(float(parts[2]))
            except (ValueError, OverflowError, OSError):
                continue
            found.setdefault(parts[0], {}).setdefault(parts[1], day_seconds(f'{at:%H:%M:%S.%f}'))
    return found


def reads(console):
    """The monitor reads in console order as [{address: value}]; a repeated address opens the next set."""
    sets, address = [{}], None
    text = console.read_text(errors='replace') if console.exists() else ''
    for line in re.sub(r'\x1b\[[0-9;]*m|\r', '', text).splitlines():
        line = re.sub(r'^\(\w+\) ', '', line).strip()
        if m := READ.match(line):
            address = int(m[1], 16)
            if address in sets[-1]:
                sets.append({})
        elif address is not None and (m := VALUE.match(line)):
            sets[-1][address] = int(m[1], 16)
            address = None
    return [s for s in sets if s]


def mode(cfg_low, cfg_high, pin):
    return ((cfg_high if pin >= 8 else cfg_low) >> (4 * (pin % 8))) & 0xF


def judge(log, arm, before):
    """One board's W and P over its log, with the arm's time of day and the before read: (passed, report lines)."""
    at_rest, changes_w, changes_p = {}, {}, {}
    latch = {port: before.get(BASE[port] + OUTDR) for port in ('gpioPortA', 'gpioPortB', 'gpioPortC')}
    cfg = {port: (before.get(BASE[port] + CFGLR), before.get(BASE[port] + CFGHR)) for port in MODES}
    replies, updates, rises, pa4, pb3, accesses, first = [], 0, {name: [] for name in APART.values()}, 0, 0, 0, None
    with open(log, errors='replace') as source:
        for line in source:
            m = ACCESS.match(line.rstrip('\n'))
            if not m:
                continue
            stamp, peripheral, write, offset, value = m[1], m[2], m[3] == 'Write', int(m[4], 16), int(m[5], 16)
            at = day_seconds(stamp)
            if first is None:
                first = at
                arm += 86400 if arm < first - 43200 else 0
            at += 86400 if at < first - 43200 else 0  # past midnight
            accesses += 1
            key = (peripheral, offset)
            if not write:
                continue
            if at >= arm:
                if key in REGISTERS:
                    name = REGISTERS[key]
                    rest = at_rest.get(name, before.get(BASE[peripheral] + offset))
                    if value != rest:
                        changes_p.setdefault(name, f'{stamp} {rest if rest is None else hex(rest)} -> {value:#x}')
                continue
            if key == INTFR:
                updates += 1
            elif key == REPLY:
                replies.append(updates)
            elif key == TIM3_CNT:
                changes_w.setdefault('TIM3 CNT', f'{stamp} written {value:#x}')
            elif key in REGISTERS:
                name = REGISTERS[key]
                at_rest.setdefault(name, value)
                if value != at_rest[name]:
                    changes_w.setdefault(name, f'{stamp} {at_rest[name]:#x} -> {value:#x}')
            elif peripheral in MODES and offset in (CFGLR, CFGHR):
                new = (value, cfg[peripheral][1]) if offset == CFGLR else (cfg[peripheral][0], value)
                for pin in MODES[peripheral]:
                    if None in cfg[peripheral] or mode(*new, pin) != mode(*cfg[peripheral], pin):
                        changes_w.setdefault(f'P{peripheral[-1]}{pin} mode', f'{stamp} {value:#x}')
            elif peripheral in latch and offset in (OUTDR, BSHR, BCR):
                old = latch[peripheral]
                if old is None:
                    changes_w.setdefault(f'{peripheral} OUTDR', f'{stamp} no before read')
                    continue
                new = (value if offset == OUTDR else old & ~(value >> 16) | value if offset == BSHR
                       else old & ~value) & 0xFFFF
                pa4 += peripheral == 'gpioPortA' and bool(value & ((SETS.get(offset, 0) | CLEARS.get(offset, 0)) << 4))
                pb3 += peripheral == 'gpioPortB' and bool(value & (CLEARS.get(offset, 0) << 3))
                for pin in LEVELS.get(peripheral, ()):
                    if (old ^ new) >> pin & 1:
                        changes_w.setdefault(f'P{peripheral[-1]}{pin}', f'{stamp} {old >> pin & 1} -> {new >> pin & 1}')
                for (port, pin), name in APART.items():
                    if port == peripheral and not old >> pin & 1 and new >> pin & 1:
                        rises[name].append(updates)
                latch[peripheral] = new
    for name, value in at_rest.items():
        address = next(BASE[p] + o for (p, o), n in REGISTERS.items() if n == name)
        if before.get(address) != value:
            seen = before.get(address)
            changes_w.setdefault(name, f'at rest {value:#x} in W, before read {seen if seen is None else hex(seen)}')
    passed_w = not changes_w and len(replies) == 2
    passed_p = 'TIM3 CTLR1' in changes_p and bool(COMPARES & changes_p.keys())
    report = [f'{"ok  " if passed_w else "FAIL"} W: {accesses} logged access lines, {updates} TIM1 updates before the '
              f'arm, {len(replies)} replies (want 2); at rest: '
              + (', '.join(f'{n} {v:#x}' for n, v in sorted(at_rest.items())) or 'nothing written')]
    report += [f'  change in W: {name}: {what}' for name, what in sorted(changes_w.items())]
    report += [f'{"ok  " if passed_p else "FAIL"} P, a change in TIM3 CTLR1 and in a compare: '
               + ('; '.join(f'{n} {w}' for n, w in sorted(changes_p.items())) or 'no change')]
    spans = [(0, replies[0]), (replies[0], replies[1]), (replies[1], updates)] if len(replies) == 2 else []
    for name, edges in rises.items():
        counts = [(sum(a <= e < b for e in edges), b - a) for a, b in spans]
        report.append(f'apart: {name}, rising edges per 1000 TIM1 updates in the lead-in, between the replies and '
                      'after them: ' + (', '.join(f'{n * 1000 / u:.2f} ({n} in {u})' if u else f'- ({n} in 0)'
                                                 for n, u in counts) or f'- ({len(edges)} in W)')
                      + ' (its role is not decoded: inference)')
    report.append(f'named: PA4 set or cleared by {pa4} writes in W, PB3 cleared by {pb3} (BSHR and BCR)')
    report += [f'named: {text}' for text in NAMED]
    return passed_w and passed_p, report


def main(argv):
    if len(argv) != 2 or not (Path(argv[1]) / 'board_output.txt').is_file():
        print(USAGE, file=sys.stderr)
        return 2
    run = Path(argv[1])
    marks, failed = events(run), 0
    print('covers what each image commands (TIM1 compares and set-up, output pin levels and modes, TIM3), '
          'not what a driver stage behind the pins does')
    for board, axis in BOARDS.items():
        log, sets = run / f'{board}.renode.log', reads(run / f'{board}.renode.console')
        why = ('no driver events' if board not in marks else 'no arm time' if 'arm' not in marks[board]
               else 'no log' if not log.exists() else 'no monitor reads' if not sets else None)
        if why:
            print(f'FAIL {board} ({axis}): {why}')
            failed += 1
            continue
        passed, report = judge(log, marks[board]['arm'], sets[0])
        failed += not passed
        print(f'{"ok  " if passed else "FAIL"} {board} ({axis})')
        for label, values in (('before', sets[0]), ('after', sets[-1] if len(sets) > 1 else {})):
            print(f'  {label}: ' + (', '.join(f'{a:#x} {v:#x}' for a, v in sorted(values.items())) or 'none'))
        print('\n'.join(f'  {line}' for line in report))
    print('PASS' if not failed else f'FAIL: {failed} of {len(BOARDS)} boards')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
