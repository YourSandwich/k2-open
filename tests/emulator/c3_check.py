"""Judge one run made by c3_live.py: did the retry after an extruder motor error run its whole path in klippy.log, from
motor e's injected encoder jump to the print's end, and, given a reference run (the stock pair's), did it log the same
path with the same messages?

usage: c3_check.py <run dir> [<reference run dir>]   (exit 0 when every check passes, 1 when one fails, 2 on a bad
                                                      argument or a run without klippy.log)

From <run dir>/c3_inject.txt (the driver's steps) and <run dir>/klippy.log:
- the injection: the driver's 'jump' step, and no 'error' line;
- PATH's messages in order, each after the one before (motor_control_wrapper.py:1254-1272, :1171-1205, :1502-1559);
- e's error word in the first 0c 0b reply after PB3 rose has bit 0, the encoder-jump error the injection raises
  (reply bytes 5-8, LSB first; motor_control_wrapper.py:1188-1194);
- no Traceback and no MCU shutdown.
With a reference, the messages of PATH and RETRY (the retry's own values) must equal the reference's, logger prefixes
and times set aside: a module that drops in for stock logs what stock logs.
"""
import ast, re, sys
from pathlib import Path

USAGE = 'usage: c3_check.py <run dir> [<reference run dir>]'
LINE = re.compile(r'^\[[A-Z]+\] \S+ \S+ \[\w+\] \[[^\]]*\] (.*)$')
PATH = [('the print started', 'Starting SD card print'),
        ("e's PB3 rose", 'extruder stall state:1'),
        ('klippy reads the error word', 'send_event motor_control:extruder_motor_err_state'),
        ('box takes the error', 'box:handle_motor_extruder_error start'),
        ("e's PB3 fell", 'extruder stall state:0'),
        ('the retry is queued', 'send_event motor_control:extruder_motor_retry'),
        ('the retry starts', 'hys: MOTOR_EXTRUDER_RETRY_PROCESS start'),
        ('the retry ends', 'hys: MOTOR_EXTRUDER_RETRY_PROCESS end'),
        ('the print finished', 'Finished SD card print')]
RETRY = ('velocity: ', 'hys: max_z = ')
QUERY = re.compile(r"data_send:b'\\xf7\\x81\\x04\\x00\\x0c\\x0b.*'read': (b'(?:[^'\\]|\\.)*')")
# a Traceback, and the faults tests/emulator_runs/cold_g28_check.py fails on (but its homing ones)
FAULTS = re.compile(r"Traceback|key76\d|Shutdown due to|MCU '\w+' shutdown|Lost communication")


def messages(log):
    """klippy.log's lines as their messages, logger prefix and time set aside (other lines kept whole)."""
    return [(m[1] if (m := LINE.match(line)) else line) for line in log.read_text(errors='replace').splitlines()]


def path(lines):
    """PATH's messages in order, each found after the one before: [(name, its line's index or None)]."""
    found, at = [], 0
    for name, text in PATH:
        hit = next((i for i in range(at, len(lines)) if text in lines[i]), None)
        found.append((name, hit))
        at = at if hit is None else hit + 1
    return found


def error_word(lines, rose):
    """Byte 0 of e's error word in the first 0c 0b reply after line rose, PB3's rise on the path, or None."""
    for line in lines[rose:] if rose is not None else []:
        if m := QUERY.search(line):
            try:
                read = ast.literal_eval(m[1])
            except (ValueError, SyntaxError):
                return None
            return read[5] if len(read) > 5 else None
    return None


def injected(run):
    """(ok, what): the driver's jump step, without an error line."""
    record = run / 'c3_inject.txt'
    lines = record.read_text(errors='replace').splitlines() if record.exists() else []
    errors = [line for line in lines if line.startswith('error')]
    if errors:
        return False, errors[0]
    jumps = [line for line in lines if line.split()[:1] == ['jump']]
    return bool(jumps), jumps[0] if jumps else 'no jump step'


def judge(run, reference):
    lines = messages(run / 'klippy.log')
    checks = [('the injection',) + injected(run)]
    found = path(lines)
    checks += [(f'path: {name}', hit is not None, 'missing, or out of order' if hit is None else lines[hit])
               for name, hit in found]
    word = error_word(lines, found[1][1])
    checks.append(("e's error word has bit 0", word is not None and bool(word & 0x1),
                   'no 0c 0b reply after PB3 rose' if word is None else f'byte 0 {word:#04x}'))
    faults = [line for line in lines if FAULTS.search(line)]
    checks.append(('no Traceback or shutdown', not faults, faults[0] if faults else 'none'))
    if reference is not None:
        theirs = messages(reference / 'klippy.log')
        ours = [None if hit is None else lines[hit] for _, hit in found]
        ours += [next((m for m in lines if m.startswith(r)), None) for r in RETRY]
        stock = [None if hit is None else theirs[hit] for _, hit in path(theirs)]
        stock += [next((m for m in theirs if m.startswith(r)), None) for r in RETRY]
        diff = [f'{a!r} against {b!r}' for a, b in zip(ours, stock) if a != b]
        checks.append(('the same messages as the reference', not diff, diff[0] if diff else f'{len(ours)} equal'))
    return checks


def main(argv):
    runs = [Path(a) for a in argv[1:]]
    if len(runs) not in (1, 2) or not all((run / 'klippy.log').is_file() for run in runs):
        print(USAGE, file=sys.stderr)
        return 2
    checks = judge(runs[0], runs[1] if len(runs) == 2 else None)
    for name, ok, what in checks:
        print(f'{"ok  " if ok else "FAIL"} {name}: {what}')
    failed = sum(not ok for _, ok, _ in checks)
    print('PASS' if not failed else f'FAIL: {failed} of {len(checks)} checks')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
