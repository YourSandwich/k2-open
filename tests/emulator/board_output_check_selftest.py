"""Self-test for board_output_check.py and board_output_live.py's offline parts, no Renode: synthetic runs in the shape
bench a2 logged (each control step writes the four compares 0, TIM3 CTLR1 0x10 and toggles PA4; each task pulses
PB9 and clears PB3; a reply is one dma1 0x28 write; the arm switches TIM3 CTLR1 to 0x11 and the compares to 0x9D8).
Each judge case changes one board (or rewrites every board's lines) and states the judge's exit status and a line it
must print. Each driver case runs in a child process against a copy of the driver and states what it must print, so a
blocking open shows as 'hung' instead of hanging the test. Then every rule's mutant: a copy of the judge or the driver
with that one rule taken out must fail the case named for the rule ('ok   mutant ...' lines). Then the driver in this
process: the script it builds, its sleep count over a partial line, and its monitor steps through real FIFOs.

usage: python3 tests/emulator/board_output_check_selftest.py
"""
import datetime, os, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE))
import board_output_live as live

JUDGE, LIVE = HERE / 'board_output_check.py', HERE / 'board_output_live.py'
STEP = datetime.timedelta(microseconds=35)
START = datetime.datetime(2026, 11, 11, 3, 20)
BEFORE = {0x2000096C: 0, 0x20000004: 0, 0x2000263E: 1, 0x20001EDA: 1, 0x40012C00: 0, 0x40012C18: 0x6868,
          0x40012C1C: 0x6868, 0x40012C20: 0x1111, 0x40012C34: 0, 0x40012C38: 0, 0x40012C3C: 0, 0x40012C40: 0,
          0x40012C44: 0x8000, 0x40000400: 0x10, 0x200022C4: 0, 0x40010800: 0xB8B30003, 0x40010804: 0x3003BBBB,
          0x4001080C: 0x10, 0x40010C00: 0x883000, 0x40010C04: 0x338B38, 0x40010C0C: 0, 0x4001100C: 0x2000}


def access(at, peripheral, offset, value, write=True):
    return (f'[{at:%H:%M:%S}.{at.microsecond // 100:04d}]  [INFO] {peripheral}: [cpu: 0x439A] '
            f'{"Write" if write else "Read"}UInt16 {"to" if write else "from"} {offset:#X} (unknown), '
            f'{"value" if write else "returned"} {value:#X}').replace('0X', '0x')


def board_log(start, change=None, replies=2, silent=False, arm=('tim3', 'compares')):
    """(log lines, the arm's datetime): 3000 control steps of W, replies after steps 1000 and 1100 (at most 2), then
    500 steps of P, whose steps 100-299 change what arm names; change(i, at) may return extra lines for W's step i."""
    lines, at = [], start
    for i in range(3500):
        at += STEP
        in_p = i >= 3000
        on = {part for part in arm if 3100 <= i < 3300}
        lines += [access(at, 'timer1', 0x10, 0xFFFE), access(at, 'timer1', 0x0, 0, write=False)]
        lines += [access(at, 'timer1', 0x34 + 4 * c, 0x9D8 if 'compares' in on else 0) for c in range(4)]
        lines += [access(at, 'timer3', 0x0, 0x11 if 'tim3' in on else 0x10), access(at, 'gpioPortA', 0x14, 0x10),
                  access(at, 'gpioPortA', 0x10, 0x10)]
        if i % 4 == 0:
            lines += [access(at, 'gpioPortB', 0x10, 0x200), access(at, 'gpioPortB', 0x14, 0x200),
                      access(at, 'gpioPortB', 0x14, 0x8)]
        if i % 1500 == 7:
            lines += [access(at, 'gpioPortC', 0x10 if i % 3000 == 7 else 0x14, 0x2000)]
        if i in (1000, 1100)[:replies]:
            lines += [access(at, 'dma1', 0x28, 0x20002BE0)]
        if change and not in_p:
            lines += change(i, at)
    return ([] if silent else lines), start + 3000 * STEP + STEP / 2


def through_bshr(line):
    """PA4's and PB3's BCR writes as BSHR's reset half."""
    for port, bit in (('gpioPortA', 0x10), ('gpioPortB', 0x8)):
        bcr = f'{port}: [cpu: 0x439A] WriteUInt16 to 0x14 (unknown), value {bit:#x}'
        if line.endswith(bcr):
            return line[:-len(bcr)] + f'{port}: [cpu: 0x439A] WriteUInt16 to 0x10 (unknown), value {bit << 16:#x}'
    return line


def console(sets):
    """Each read as the monitor echoes it, with the prompt, colour codes and a log line after its value."""
    return ''.join(f'(mot8x) sysbus ReadWord {a:#x}\r\n\x1b[32m{v:#06x}\r\n[00:00:00.0000] [INFO] mot8x: a log line\r\n'
                   for s in sets for a, v in s.items())


def make_run(tmp, name, start=START, mutate=None, before=BEFORE, arm_mark=True, **kw):
    """A run dir: kw changes mot82's log, mutate(line) rewrites every board's lines."""
    run = Path(tmp) / name
    run.mkdir()
    record = ['mode high', 'script s1a.gcode 00']
    for board in ('mot81', 'mot82', 'mot83', 'mot84'):
        lines, arm = board_log(start, **(kw if board == 'mot82' else {}))
        if mutate:
            lines = [mutate(line) for line in lines]
        (run / f'{board}.renode.log').write_text('[00:00:00.0000]  [INFO] mot8x: Machine started.\n'
                                                 + '\n'.join(lines) + '\n')
        (run / f'{board}.renode.console').write_text(console([before, before]))
        record.append(f'{board} log_on {start.timestamp():.6f}')
        if arm_mark or board != 'mot82':
            record.append(f'{board} arm {arm.timestamp():.6f}')
    (run / 'board_output.txt').write_text('\n'.join(record) + '\n')
    return run


def judge(run, script=JUDGE):
    done = subprocess.run([sys.executable, '-I', script, str(run)], capture_output=True, text=True)
    return done.returncode, done.stdout + done.stderr


def driver(tmp, source, code):
    """code run in a child against a driver made from source, imported as live: what it prints, or 'hung' at 10 s."""
    folder = Path(tempfile.mkdtemp(dir=tmp))
    (folder / 'board_output_live.py').write_text(source)
    head = f'import sys\nsys.path.insert(0, {str(folder)!r})\nimport board_output_live as live\n'
    try:
        done = subprocess.run([sys.executable, '-I', '-c', head + code], capture_output=True, text=True, timeout=10)
    except subprocess.TimeoutExpired:
        return 'hung'
    return (done.stdout + done.stderr).strip()


def refuses(script):
    return (f'try:\n    live.check_script({script!r})\n    print("accepted")\n'
            'except live.ScriptError:\n    print("refused")\n')


CASES = [
    ('clean', {}, 0, 'PASS'),
    ('a compare changes in W', {'change': lambda i, at: [access(at, 'timer1', 0x34, 0x9D8)] if i == 1050 else []}, 1,
     'change in W: TIM1 CH1CVR'),
    ('TIM3 CTLR1 changes in W', {'change': lambda i, at: [access(at, 'timer3', 0x0, 0x11)] if i == 1050 else []}, 1,
     'change in W: TIM3 CTLR1'),
    ('TIM3 CNT written in W', {'change': lambda i, at: [access(at, 'timer3', 0x24, 0)] if i == 20 else []}, 1,
     'change in W: TIM3 CNT'),
    ('PA0 set in W', {'change': lambda i, at: [access(at, 'gpioPortA', 0x10, 0x1)] if i == 2000 else []}, 1,
     'change in W: PA0:'),
    ('PB3 set in W', {'change': lambda i, at: [access(at, 'gpioPortB', 0x10, 0x8)] if i == 2001 else []}, 1,
     'change in W: PB3:'),
    ('PB13 set through OUTDR in W', {'change': lambda i, at: [access(at, 'gpioPortB', 0x0C, 0x2000)] if i == 5 else []},
     1, 'change in W: PB13:'),
    ('PA8 leaves its alternate mode in W',
     {'change': lambda i, at: [access(at, 'gpioPortA', 0x04, 0x3003BBB3)] if i == 1080 else []}, 1,
     'change in W: PA8 mode'),
    ('PB3 cleared again and PB9 pulsing: no change', {'change': lambda i, at: [access(at, 'gpioPortB', 0x10, 0x80000)]
                                                       if i == 3 else []}, 0, 'PASS'),
    ("PA4 reset and PB3 cleared through BSHR's high half: counted as through BCR", {'mutate': through_bshr}, 0,
     'named: PA4 set or cleared by 6004 writes in W, PB3 cleared by 751 (BSHR and BCR)'),
    ('one reply in W', {'replies': 1}, 1, '1 replies (want 2)'),
    ("a reply's repeat line, ' (2)', skipped",
     {'change': lambda i, at: [access(at, 'dma1', 0x28, 0x20002BE0) + ' (2)'] if i == 1000 else []}, 0,
     '2 replies (want 2)'),
    ('no change in P', {'arm': ()}, 1, 'FAIL P'),
    ('P with the compares only', {'arm': ('compares',)}, 1, 'FAIL P'),
    ('P with TIM3 only', {'arm': ('tim3',)}, 1, 'FAIL P'),
    ('logging silent', {'silent': True}, 1, '0 logged access lines'),
    ('before read differs from the at-rest value', {'before': {**BEFORE, 0x40012C34: 0x9D8}}, 1, 'before read 0x9d8'),
    ('a board without its arm time', {'arm_mark': False}, 1, 'FAIL mot82 (y): no arm time'),
    ('across midnight', {'start': datetime.datetime(2026, 11, 11, 23, 59, 59, 950000)}, 0, 'PASS'),
]
# (the rule, its file, its text, the text with the rule taken out, the case that must then fail)
MUTANTS = [
    ('W: a watched register keeps its at-rest value', JUDGE, '                if value != at_rest[name]:\n',
     '                if False:\n', 'a compare changes in W'),
    ('W: the at-rest value equals the before read', JUDGE, '        if before.get(address) != value:\n',
     '        if False:\n', 'before read differs from the at-rest value'),
    ('W: no TIM3 CNT write', JUDGE, "changes_w.setdefault('TIM3 CNT', f'{stamp} written {value:#x}')", 'pass',
     'TIM3 CNT written in W'),
    ('W: no pin level changes', JUDGE, '                    if (old ^ new) >> pin & 1:\n',
     '                    if False:\n', 'PA0 set in W'),
    ('W: an OUTDR write changes levels too', JUDGE, 'offset in (OUTDR, BSHR, BCR)', 'offset in (BSHR, BCR)',
     'PB13 set through OUTDR in W'),
    ('W: no pin mode changes', JUDGE, 'if None in cfg[peripheral] or mode(*new, pin) != mode(*cfg[peripheral], pin):',
     'if False:', 'PA8 leaves its alternate mode in W'),
    ('W: exactly two replies', JUDGE, 'not changes_w and len(replies) == 2', 'not changes_w', 'one reply in W'),
    ("W: Renode's repeat lines are skipped", JUDGE, r"0x([0-9A-F]+)$')", r"0x([0-9A-F]+)(?: \(\d+\))?$')",
     "a reply's repeat line, ' (2)', skipped"),
    ('P: TIM3 CTLR1 changes', JUDGE, "passed_p = 'TIM3 CTLR1' in changes_p and ", 'passed_p = ',
     'P with the compares only'),
    ('P: a compare changes', JUDGE, "'TIM3 CTLR1' in changes_p and bool(COMPARES & changes_p.keys())",
     "'TIM3 CTLR1' in changes_p", 'P with TIM3 only'),
    ('stamps past midnight', JUDGE, '            at += 86400 if at < first - 43200 else 0  # past midnight\n', '',
     'across midnight'),
    ("named counts take BSHR's reset half", JUDGE, '{BSHR: 0x10000, BCR: 0x1}', '{BCR: 0x1}',
     "PA4 reset and PB3 cleared through BSHR's high half: counted as through BCR"),
    ('driver: a FIFO without its Renode fails the open', LIVE, 'os.O_WRONLY | os.O_NONBLOCK', 'os.O_WRONLY',
     'monitor on a FIFO without its Renode'),
    ("driver: no ';@' line between the gets", LIVE, "    if any(line.startswith(';@') for line in between):\n",
     '    if False:\n', "check_script refuses a ';@sleep' between the gets"),
    ('driver: no command between the gets', LIVE,
     "    if any(line and not line.startswith((';', 'MOTOR_GET')) for line in between):\n", '    if False:\n',
     'check_script refuses a command between the gets'),
]


failed = 0
with tempfile.TemporaryDirectory() as tmp:
    judged = {}
    for n, (name, kw, want, line) in enumerate(CASES):
        run = make_run(tmp, f'case{n}', **kw)
        judged[name] = run, want, line
        status, out = judge(run)
        ok = status == want and line in out
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {status} (want {want}), {line!r} '
              f'{"printed" if line in out else "missing"}')
    for args in ([], [str(Path(tmp) / 'nowhere')], ['a', 'b']):
        done = subprocess.run([sys.executable, '-I', JUDGE, *args], capture_output=True, text=True)
        ok = done.returncode == 2 and done.stderr.startswith('usage: board_output_check.py ')
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} judge arguments {args}: exit {done.returncode} (want 2 with the usage)')

    lonely = Path(tmp) / 'noreader'
    lonely.mkdir()
    os.mkfifo(lonely / 'mot81.renode.in')
    monitor = ('import errno\nfrom pathlib import Path\n'
               f'try:\n    live.monitor(Path({str(lonely)!r}), "mot81", ["help"])\n    print("written")\n'
               'except OSError as error:\n    print(errno.errorcode[error.errno])\n')
    drivers = {'monitor on a FIFO without its Renode': (monitor, 'ENXIO'),
               "check_script refuses a ';@sleep' between the gets":
               (refuses('MOTOR_GET NUM=1 DATA=7\n;@sleep 6\nMOTOR_GET NUM=1 DATA=8\n'), 'refused'),
               'check_script refuses a command between the gets':
               (refuses('MOTOR_GET NUM=1 DATA=7\nM115\nMOTOR_GET NUM=1 DATA=8\n'), 'refused'),
               'check_script refuses a script without MOTOR_GET': (refuses('M115\n'), 'refused')}
    for name, (code, want) in drivers.items():
        got = driver(tmp, LIVE.read_text(), code)
        failed += got != want
        print(f'{"ok  " if got == want else "FAIL"} {name}: {got!r} (want {want!r})')

    for rule, path, text, without, case in MUTANTS:
        source = path.read_text()
        if path == JUDGE:
            copy = Path(tmp) / 'mutant.py'
            copy.write_text(source.replace(text, without))
            run, want, line = judged[case]
            status, out = judge(run, copy)
            caught, seen = not (status == want and line in out), f'exit {status}'
        else:
            code, want = drivers[case]
            seen = driver(tmp, source.replace(text, without), code)
            caught = seen != want
        ok = source.count(text) == 1 and caught
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {case!r} fails under it ({seen})')

    emu = ';@sleep 30\nMOTOR_SYS_PARAM NUM=1\n; a note\nMOTOR_GET NUM=1 DATA=7\n\nMOTOR_GET NUM=1 DATA=8\n;@sleep 5\n'
    text, lead = live.check_script(emu)
    want = (';@sleep 30\nMOTOR_SYS_PARAM NUM=1\n; a note\n;@sleep 3\nMOTOR_GET NUM=1 DATA=7\n\nMOTOR_GET NUM=1 DATA=8\n'
            ';@sleep 6\n;@sleep 5\n')
    ok = text == want and lead == 2
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} check_script puts the sleeps around the gets, the LEAD sleep 2nd: lead {lead}')
    jsonl = Path(tmp) / 'gcode.jsonl'
    jsonl.write_text('{"t": 1, "sleep": 30.0}\n{"t": 2, "output": "x"}\nnot json\n{"t": 3, "sle')
    count, offset = live.sleeps(jsonl, 0)
    with open(jsonl, 'a') as f:
        f.write('ep": 3}\n')
    more, _ = live.sleeps(jsonl, offset)
    ok = (count, more) == (1, 1)
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} sleeps counts complete lines only: {count} then {more} (want 1 then 1)')
    run = Path(tmp) / 'fifos'
    run.mkdir()
    readers, sizes, write = {}, [], live.monitor
    for board in live.BOARDS:
        os.mkfifo(run / f'{board}.renode.in')
        readers[board] = os.open(run / f'{board}.renode.in', os.O_RDONLY | os.O_NONBLOCK)
    live.monitor = lambda run, board, commands: (sizes.append(len(('\n'.join(commands) + '\n').encode())),
                                                 write(run, board, commands))
    live.HOLD = 0
    with open(run / 'board_output.txt', 'w') as record:
        for phase in (-1, 0, 1):
            live.window(run, record, phase, 'high')
    sent = {board: os.read(fd, 65536).decode() for board, fd in readers.items()}
    marks = ('OnGPIO 5 true', 'sysbus ReadWord 0x2000096c', 'LogPeripheralAccess sysbus.timer1 true',
             'OnGPIO 5 false', 'LogPeripheralAccess sysbus.dma1 false')
    order = [sent['mot83'].find(m) for m in marks]
    steps = [line.split()[1] for line in (run / 'board_output.txt').read_text().splitlines()
             if line.startswith('mot83')]
    ok = (len(sizes) == 24 and max(sizes) < 4096 and -1 not in order and order == sorted(order)
          and all(text == sent['mot83'] for text in sent.values())
          and sent['mot83'].rfind('sysbus ReadWord 0x2000096c') > order[-1]
          and steps == ['pb5_high', 'log_on', 'arm', 'arm_low', 'arm_high', 'log_off'])
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} window: {len(sizes)} writes (want 24), the largest {max(sizes, default=0)} B '
          f'(under PIPE_BUF), in order PB5 high, reads, logging on, the arm, logging off, reads; steps {steps}')
sys.exit(failed > 0)
