"""Judge what the motor boards do when stock's updater calls them into their bootloader, from runs with K2_BOOT_485C
(options.md). An arm is one such run: MODE its cold, warm or cold_ext, MAP the link map of its image, REF the arm it is
held against ('-' for none). Each row is PASS, FAIL or UNDECIDED, and the exit is 0 only when every row is PASS:
- IMAGE: the program each board loaded is the one its sum names;
- FRAME: the call is stock's mcu_util_485's own frame and the last one on the link;
- STORE: the board put the bootloader's key 0x8567 into boot_key, and no other frame could have set it;
- RESET: after the frame it started its watchdog, did not feed it again, and the watchdog ran out;
- QUIET: a board that the frame does not reach did neither;
- WRITES: every peripheral write that the models log equals the REF arm's, in order;
- FLASH: the flash holds the board's image, and around it what the REF arm's holds;
- BESIDE: the same image does as stock's in an ordinary start (--idle, diff.py) and in homing (--moves, racing_pair.py
  at pace R);
- BUS: in the --idle runs both directions of the bus are alike, but for how many polls auto_addr sent last.
usage: run_c_check.py [--idle=STOCK,OURS[,OURS_AGAIN]] [--moves=STOCK,OURS,R] [--ours=MOTOR,MOTE --stock=MOTOR,MOTE]
                      ARM=RUN_DIR,MODE,MOTOR_SHA256,MOTE_SHA256,MAP,REF ...
"""
import hashlib, re, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
USAGE = ('usage: run_c_check.py [--idle=STOCK,OURS[,OURS_AGAIN]] [--moves=STOCK,OURS,R] '
         '[--ours=MOTOR,MOTE --stock=MOTOR,MOTE] ARM=RUN_DIR,MODE,MOTOR_SHA256,MOTE_SHA256,MAP,REF ...')
IMAGE_KNOBS = ('K2_BOOT_MOTOR_IMAGE', 'K2_BOOT_MOTE_IMAGE')
# diff.py's output: a unified diff's hunk (its stock side), a poller's line and a payload shape one run alone has
HUNK = re.compile(r'^@@ (-\d+(?:,\d+)?) \+')
POLLER, ONLY = re.compile(r'^  poller (\S+) '), re.compile(r'^    only (a|b): (.*)$')
MOTORS = ('mot81', 'mot82', 'mot83', 'mot84')
BOARDS = (*MOTORS, 'mote')
BOOT_KEY, DEFAULT_KEY = 0x8567, 0x4286
W = 0.1  # virtual s past the frame's end after which a board without a watchdog start has failed to start it
STARTUP_ROWS, ENABLE_ROW = ('IWDG_WriteAccessCmd', 'IWDG_ReloadCounter'), 'IWDG_Enable'
LINE = re.compile(r'\] (\w+)/(?:iwdg: (?:write 0x([0-9a-f]{2}) value 0x([0-9A-F]+) at ([0-9.]+) s pc (0x[0-9a-f]+|none)'
                  r'|expired at ([0-9.]+) s|(core halted) at the reset)|usart3: IDLE after (\d+) bytes at ([0-9.]+) s)'
                  r'.*?(?: \((\d+)\))?$')
MAP_ROW = re.compile(r'^ \.text\.(IWDG_\w+)\n +0x([0-9a-f]+) +0x([0-9a-f]+) ', re.M)
# a peripheral write a board's model logs (MT6826S.cs, ch32v30x.repl's flashInterface); Renode 1.17 logs a streak of
# equal messages as the first one plain, then lines with ' (N)', each for N more (repeats()). The IWDG's writes
# count by offset and value: their time and PC vary by run
PERIPHERAL_WRITE = re.compile(r'\] (\w+)/(spi1\.encoder: '
                              r'(?:register 0x[0-9A-F]+ written with 0x[0-9A-F]+|EEPROM program)'
                              r'|flashInterface: .*?)(?: \((\d+)\))?$')
IWDG_WRITE = re.compile(r'\] (\w+)/(iwdg: write 0x[0-9a-f]{2} value 0x[0-9A-F]+) at .*?(?: \((\d+)\))?$')
REPEATS = 0x2710  # Renode 1.17 writes a repeat count out once it reaches this (ActualLogger.LoggingThreadBody)
FLASH_SIZE, APP = 0x78000, 0x3000  # ch32v30x.repl's flash; bus_board.resc loads the image at its offset 0x3000
FILL = bytes([0x39, 0xE3])  # bus_board.resc's fill of the flash before the load, repeating from its offset 0


def crc8(data):
    """CRC-8, polynomial 0x07 from 0, over a frame's len through its last data byte (notes/protocol/msgblock_485.md)."""
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc << 1 ^ 0x07 if crc & 0x80 else crc << 1) & 0xFF
    return crc


BOOT_BODY = bytes([4, 0, 0x0B, 0])  # mcu_util_485 -c: 0B to FF with data 00 (notes/protocol/flashing.md, "The RS485 protocol")
BOOT_FRAME = bytes([0xF7, 0xFF]) + BOOT_BODY + bytes([crc8(BOOT_BODY)])
POLL = bytes.fromhex('f7fe0500a1fefef8')  # auto_addr's discovery broadcast to FE (diff.py's SOURCES), while klippy runs


class Refused(Exception):
    """A record or input this checker cannot read as its format says."""


def repeats(count, line):
    """How many times a log line stands for: 1 plain, N with ' (N)'; a count past Renode's flush bound is refused."""
    n = int(count or 1)
    if n > REPEATS:
        raise Refused(f'a repeat count {n} over Renode\'s {REPEATS}: {line[:120]!r}')
    return n


def frames(data):
    """rs485_bus.py's framing: F7, a frame of its third byte + 3 bytes; returns the frames and an unfinished tail."""
    found, at = [], 0
    while at < len(data):
        if data[at] != 0xF7:
            at += 1
            continue
        if at + 3 > len(data) or at + data[at + 2] + 3 > len(data):
            return found, data[at:]
        found.append(data[at:at + data[at + 2] + 3])
        at += data[at + 2] + 3
    return found, b''


def frame_starts(data):
    """Each whole frame's start by a strict walk from byte 0 (F7, its third byte + 3 bytes long), up to a byte other
    than F7 where a frame must start or a frame past the end."""
    starts, at = [], 0
    while at + 2 < len(data) and data[at] == 0xF7 and at + data[at + 2] + 3 <= len(data):
        starts.append(at)
        at += data[at + 2] + 3
    return starts


def poll_tail(tail):
    """(N, None) when tail is N auto_addr polls, then the tool's frame and nothing else; else (N, where it departs)."""
    n = 0
    while tail[n * len(POLL):(n + 1) * len(POLL)] == POLL:
        n += 1
    rest = tail[n * len(POLL):]
    if rest == BOOT_FRAME:
        return n, None
    want = POLL if rest[:2] == POLL[:2] else BOOT_FRAME
    return n, n * len(POLL) + next((i for i, (x, y) in enumerate(zip(rest, want)) if x != y), min(len(rest), len(want)))


def rows(map_path):
    """Each IWDG function's [start, end) in a GNU ld map, placed rows only (a discarded section sits at 0)."""
    placed = {}
    for name, start, size in MAP_ROW.findall(Path(map_path).read_text(errors='replace')):
        if int(start, 16):
            if name in placed:
                raise Refused(f'{map_path}: {name} placed twice')
            placed[name] = (int(start, 16), int(start, 16) + int(size, 16))
    missing = [n for n in (*STARTUP_ROWS, ENABLE_ROW) if n not in placed]
    if missing:
        raise Refused(f'{map_path}: no placed row for {", ".join(missing)}')
    return (placed[STARTUP_ROWS[0]][0], placed[STARTUP_ROWS[1]][1]), placed[ENABLE_ROW]


def records(run, name):
    path = run / name
    if not path.is_file():
        raise Refused(f'{path}: missing or not a regular file')
    return path.read_bytes()


def cut_log(run, size):
    """The boards' shared log up to its size at the read, as whole lines: nothing logged after the read counts, nor a
    line the read cut."""
    data = records(run, 'bus.renode.log')[:size]
    return data[:data.rfind(b'\n') + 1].decode(errors='replace').splitlines()


def events(run, machine, size):
    """The board's iwdg and frame-end lines in the shared log's first `size` bytes, in log order, repeats expanded."""
    found = []
    for line in cut_log(run, size):
        m = LINE.search(line)
        if not m or m[1] != machine:
            continue
        if m[2]:
            event = ('write', int(m[2], 16), int(m[3], 16), float(m[4]), None if m[5] == 'none' else int(m[5], 16))
        elif m[6]:
            event = ('expired', float(m[6]))
        elif m[7]:
            event = ('halt',)
        else:
            event = ('idle', int(m[8]), float(m[9]))
        found += [event] * repeats(m[10], line)
    return found


def peripheral_writes(run, size):
    """Each board's logged peripheral writes in the shared log's first `size` bytes, in log order, repeats expanded."""
    found = {board: [] for board in BOARDS}
    for line in cut_log(run, size):
        m = PERIPHERAL_WRITE.search(line) or IWDG_WRITE.search(line)
        if m and m[1] in found:
            found[m[1]] += [m[2]] * repeats(m[3], line)
    return found


def boot_keys(run):
    """boot_key.txt: machine -> (value or None, log bytes at the read or None, virtual s at the read or None)."""
    keys = {}
    for line in records(run, 'boot_key.txt').decode(errors='replace').splitlines():
        fields = line.split()
        if len(fields) != 4 or not re.fullmatch(r'(0x[0-9a-f]+|none) (\d+|none) ([0-9.]+|none)', ' '.join(fields[1:])):
            raise Refused(f'{run}/boot_key.txt: not <machine> <value> <bytes> <s>: {line!r}')
        value, size, at = fields[1:]
        keys[fields[0]] = (None if value == 'none' else int(value, 16), None if size == 'none' else int(size),
                           None if at == 'none' else float(at))
    return keys


def is_cold(run, mode):
    """The arm's mode as given, once its records agree: klippy's exit_code exists in a warm arm only."""
    if mode not in ('cold', 'warm', 'cold_ext'):
        raise Refused(f'mode {mode!r} is not cold, warm or cold_ext')
    if (run / 'exit_code').exists() != (mode == 'warm'):
        raise Refused(f'{run}: a {mode} arm {"without" if mode == "warm" else "with"} klippy\'s exit_code')
    return mode != 'warm'


def image_lines(arm, run, pins):
    loaded = {}
    for line in records(run, 'images.txt').decode(errors='replace').splitlines():
        machine, path, digest = line.split(' ')
        loaded[machine] = (path, digest)
    for machine in (*MOTORS, 'mote'):
        pin = pins['mote' if machine == 'mote' else 'motor']
        if machine not in loaded:
            yield f'IMAGE {arm} {machine} none', 'FAIL', 'not in images.txt'
            continue
        path, digest = loaded[machine]
        copy = run / 'images' / Path(path).name
        now = hashlib.sha256(copy.read_bytes()).hexdigest() if copy.is_file() else 'none'
        word = 'PASS' if digest == pin and now == pin else 'FAIL'
        yield f'IMAGE {arm} {machine} {digest}', word, '' if word == 'PASS' else f'pin {pin}, the copy now {now}'


def wire(run, cold):
    """(FRAME's word and its frame's hex, the reason no frame but the tool's could have set boot_key, or None)."""
    sent, received = records(run, 'rs485.bin'), records(run, 'rs485.rx')
    found, tail = frames(sent)
    last = found[-1].hex() if found else 'none'
    if tail or not found or found[-1] != BOOT_FRAME:
        frame = 'FAIL', last, 'the last frame is not the tool\'s 0B 00 to FF'
    elif cold and sent != BOOT_FRAME:
        frame = 'FAIL', last, 'a cold arm\'s link sent more than the tool\'s frame'
    elif any(f[4:5] == b'\x0b' for f in found[:-1]):
        frame = 'FAIL', last, 'another frame with func 0B'
    else:
        frame = 'PASS', last, ''
    if cold:
        return frame, 'rs485.rx is not empty' if received else None
    for f in found + frames(received)[0]:
        data = f[5:-1]
        if f[4:5] in (b'\x06', b'\x07') and (b'\x85\x67' in data or b'\x67\x85' in data):
            return frame, f'a func {f[4]:02x} frame holds 85 67 or 67 85: {f.hex()}'
    return frame, None


def wire_ext(run):
    """cold_ext: (FRAME's word, the bytes entry.sh wrote to the extruder board's link, why); the bus silent both
    ways."""
    sent = records(run, 'mote_frame.bin')
    if sent != BOOT_FRAME:
        return 'FAIL', sent.hex() or 'none', 'mote_frame.bin is not the 0B 00 to FF'
    if records(run, 'rs485.bin') or records(run, 'rs485.rx'):
        return 'FAIL', sent.hex(), 'the bus carried bytes in a cold_ext arm'
    return 'PASS', sent.hex(), ''


def frame_ended(evs):
    """Whether the board's UART took the tool's frame: its last IDLE ends the frame's bytes, the Tf RESET reads. In a
    cold arm nothing else reaches the boards; in a warm one a klippy frame of the same length may end last, and there
    STORE (0x8567 comes only from the tool's frame) and RESET still hold the arm."""
    idles = [e for e in evs if e[0] == 'idle']
    return bool(idles) and idles[-1][1] == len(BOOT_FRAME)


def store(evs, value, frame_ok, dirty):
    if not frame_ok:
        return 'UNDECIDED', 'FRAME failed'
    if not any(e[0] == 'expired' for e in evs):
        return 'UNDECIDED', 'no expiry by the read'
    if dirty:
        return 'UNDECIDED', dirty
    if value is None:
        return 'UNDECIDED', 'no value read'
    return ('PASS', '') if value == BOOT_KEY else ('FAIL', f'0x{value:x} at the expiry')


def reset(evs, at, frame_ok, startup, enable):
    if not frame_ok:
        return 'UNDECIDED', 'FRAME failed'
    idles = [i for i, e in enumerate(evs) if e[0] == 'idle']
    if not idles:
        return 'UNDECIDED', 'no frame end (Tf) in the log'
    tf_at, tf = idles[-1], evs[idles[-1]][2]
    if evs[tf_at][1] != len(BOOT_FRAME):
        return 'UNDECIDED', f'the last IDLE after {evs[tf_at][1]} bytes, not the frame\'s {len(BOOT_FRAME)}: no Tf'
    writes = [(i, e) for i, e in enumerate(evs) if e[0] == 'write']
    starts = [(i, e) for i, e in writes if e[1] == 0 and e[2] == 0xCCCC]
    others = [e for _, e in writes if not (e[1] == 0 and e[2] == 0xCCCC)]
    if any(e[4] is None or not startup[0] <= e[4] < startup[1] for e in others):
        return 'UNDECIDED', 'a start-up write outside the IWDG rows: the rows do not fit this image'
    if any(i < tf_at for i, _ in starts):
        return 'FAIL', '0xCCCC before Tf'
    if len(starts) > 1:
        return 'FAIL', 'two or more 0xCCCC after Tf'
    if not starts:
        if at is not None and at >= tf + W:
            return 'FAIL', f'no 0xCCCC at {at - tf:.6f} s past Tf'
        return 'UNDECIDED', 'no 0xCCCC, the read under W past Tf'
    i, start = starts[0]
    if start[4] is None or not enable[0] <= start[4] < enable[1]:
        return 'FAIL', f'0xCCCC from pc {start[4] and hex(start[4])}, outside IWDG_Enable'
    if any(e[1] == 0 and e[2] == 0xAAAA for j, e in writes if j > i):
        return 'FAIL', '0xAAAA after the start'
    expiry = next((j for j, e in enumerate(evs) if j > i and e[0] == 'expired'), None)
    if expiry is None:
        return 'UNDECIDED', 'one 0xCCCC and no expiry by the read'
    if not any(e[0] == 'halt' for e in evs[expiry + 1:]):
        return 'FAIL', 'an expiry with no halt after it'
    return 'PASS', f'0xCCCC {start[3] - tf:.6f} s past Tf, expired {evs[expiry][1] - tf:.6f} s past Tf'


def arm_writes(spec):
    """The arm's boards' logged peripheral writes up to the read, from the shared log's size in boot_key.txt."""
    run = Path(spec.split(',')[0])
    sizes = {size for _, size, _ in boot_keys(run).values()}
    if len(sizes) != 1 or None in sizes:
        raise Refused(f'{run}/boot_key.txt: not one log size at the read')
    return peripheral_writes(run, sizes.pop())


def writes_lines(arm, ref, specs):
    """WRITES per board: the arm's logged peripheral writes equal to the reference arm's on the same board."""
    try:
        if ref not in specs:
            raise Refused(f'no arm {ref} in this call')
        ours, theirs = arm_writes(specs[arm]), arm_writes(specs[ref])
    except (Refused, OSError, ValueError) as e:
        for board in BOARDS:
            yield f'WRITES {arm} {board} against {ref}', 'UNDECIDED', f'records refused: {e}'
        return
    for board in BOARDS:
        a, b = ours[board], theirs[board]
        text = f'WRITES {arm} {board} {len(a)} against {ref} {len(b)}'
        if a == b:
            yield text, 'PASS', ''
            continue
        at = next(i for i in range(len(a) + len(b)) if i >= len(a) or i >= len(b) or a[i] != b[i])
        yield text, 'FAIL', (f'write {at + 1}: {a[at] if at < len(a) else "none"!r} against '
                             f'{b[at] if at < len(b) else "none"!r}')


def load_departs(dump, image, end):
    """Where a flash dump departs from its load in [0x3000, end): its image at 0x3000, then the fill; '' nowhere."""
    got = dump[APP:end]
    want = image + (FILL * (end // len(FILL) + 1))[APP + len(image):end]
    if got == want:
        return ''
    at = next((i for i, (x, y) in enumerate(zip(got, want)) if x != y), min(len(got), len(want)))
    return f'0x{APP + at:x}: {got[at:at + 1].hex() or "end"} against its load\'s {want[at:at + 1].hex() or "end"}'


def flash_lines(arm, ref, specs):
    """FLASH per board: each of the two arms' whole flash at the read (flash_<board>.bin) holding its load over the
    image span, which runs from 0x3000 over the longer of their images for that board, and equal outside it."""
    for board in BOARDS:
        text = f'FLASH {arm} {board} against {ref}'
        try:
            if ref not in specs:
                raise Refused(f'no arm {ref} in this call')
            runs = [Path(specs[name].split(',')[0]) for name in (arm, ref)]
            copy = f'images/{"mote" if board == "mote" else "motor"}.bin'
            images = [records(run, copy) for run in runs]
            dumps = [records(run, f'flash_{board}.bin') for run in runs]
            if any(len(dump) != FLASH_SIZE for dump in dumps):
                raise Refused(f'a flash_{board}.bin is not {FLASH_SIZE} bytes')
        except (Refused, OSError) as e:
            yield text, 'UNDECIDED', f'records refused: {e}'
            continue
        end = APP + max(map(len, images))
        departs = [f'{name} {d}' for name, dump, image in zip((arm, ref), dumps, images)
                   if (d := load_departs(dump, image, end))]
        if departs:
            yield text, 'FAIL', '; '.join(departs)
            continue
        a, b = (dump[:APP] + dump[end:] for dump in dumps)
        if a == b:
            yield text, 'PASS', ''
            continue
        at = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
        yield text, 'FAIL', (f'0x{at if at < APP else at - APP + end:x}: {a[at:at + 1].hex() or "end"} against '
                             f'{b[at:at + 1].hex() or "end"}')


def tool(name, *args):
    """(exit status, output) of a harness tool beside this one."""
    done = subprocess.run([sys.executable, str(HERE / name), *args], capture_output=True, text=True, timeout=3600,
                          stdin=subprocess.DEVNULL)
    return done.returncode, done.stdout + done.stderr


def differences(output):
    """The places diff.py's output names a difference at: its 'differs at byte' lines, each changed line of a unified
    diff with its record and its hunk's stock lines, and each payload shape one run's poller alone has, of the pollers
    diff.py compares."""
    places, record, hunk, poller = set(), '', '', ''
    lines = output.splitlines()
    for at, line in enumerate(lines):
        if line.startswith('--- ') and lines[at + 1:at + 2] and lines[at + 1].startswith('+++ '):
            record, hunk = line[4:].split('/', 1)[-1], ''
        elif line.startswith('+++ ') and at and lines[at - 1].startswith('--- '):
            continue
        elif m := HUNK.match(line):
            hunk = m[1]
        elif hunk and line[:1] in ('-', '+'):
            places.add(f'{record} {hunk} {line}')
        elif ' differs at byte ' in line and not line.startswith(' '):
            places.add(line)
        elif m := POLLER.match(line):
            poller = None if line.endswith(' (reported, not compared)') else m[1]
        elif (m := ONLY.match(line)) and poller is not None:
            places.add(f'poller {poller} only {m[1]}: {m[2]}')
    return places


def idle_verdict(first, again):
    """BESIDE idle from diff.py's (exit, output) on stock against ours, and on stock against ours again or None."""
    if first[0] == 0:
        return 'PASS', ''
    if first[0] != 1:
        return 'UNDECIDED', f'diff.py exit {first[0]}'
    if again is None:
        return 'UNDECIDED', 'ours differs once: run ours again'
    shared = sorted(differences(first[1]) & differences(again[1])) if again[0] == 1 else []
    if shared:
        return 'FAIL', f'both runs of ours differ at {len(shared)} line(s), first: {shared[0].strip()}'
    return 'UNDECIDED', f'the second run of ours (diff.py exit {again[0]}) differs elsewhere or not at all'


def moves_verdict(race, lag_stock, lag_ours):
    """BESIDE moves from racing_pair.py's exit and pacer_lag.py's exit on each run."""
    if lag_stock != 0 or lag_ours != 0:
        return 'UNDECIDED', f'pacer_lag.py exit {lag_stock} on stock, {lag_ours} on ours'
    return ('PASS', '') if race == 0 else ('FAIL', f'racing_pair.py exit {race}')


def beside_images(stock, ours, pins):
    """IMAGE for beside runs, as an arm's where images.txt exists (stock's at pins['stock'], ours' at pins['ours']); a
    stock run without one by run.sh's env.txt, naming no image knob and no K2_ROOTFS (another rootfs's images)."""
    for run, side in [(Path(r), 'stock') for r in stock] + [(Path(r), 'ours') for r in ours]:
        try:
            if side == 'ours' or (run / 'images.txt').exists():
                yield from image_lines(run.name, run, pins[side])
                continue
            names = records(run, 'env.txt').decode(errors='replace').split()
            knobs = [k for k in (*IMAGE_KNOBS, 'K2_ROOTFS') if k in names]
            yield f'IMAGE {run.name} stock', *(('FAIL', f'env.txt names {", ".join(knobs)}') if knobs else ('PASS', ''))
        except (Refused, OSError, ValueError) as e:
            yield f'IMAGE {run.name}', 'UNDECIDED', f'records refused: {e}'


def klippy_ran(run):
    """Whether a run holds klippy's exit_code and a non-empty klippy.log: diff.py reads a missing record as empty."""
    log = run / 'klippy.log'
    return (run / 'exit_code').is_file() and log.is_file() and log.stat().st_size > 0


def bus_lines(stock, ours):
    """BUS for a BESIDE idle pair: rs485.rx equal whole; rs485.bin, from the last frame start both share at or before
    their first difference, N auto_addr polls on each side, then the tool's frame, then nothing."""
    for name in ('rs485.rx', 'rs485.bin'):
        text = f'BUS {name} {stock.name} {ours.name}'
        try:
            data = [records(run, name) for run in (stock, ours)]
        except (Refused, OSError) as e:
            yield text, 'UNDECIDED', f'records refused: {e}'
            continue
        same = next((i for i, (x, y) in enumerate(zip(*data)) if x != y), min(map(len, data)))
        text += f' {len(data[0])}/{len(data[1])} B, equal {same}'
        sums = 'sha256 ' + ' '.join(hashlib.sha256(d).hexdigest() for d in data)
        if name == 'rs485.rx':
            word = 'PASS' if data[0] == data[1] else 'FAIL'
            yield f'{text}, {sums}', word, '' if word == 'PASS' else f'differs at byte {same}'
            continue
        start = max((at for at in set(frame_starts(data[0])) & set(frame_starts(data[1])) if at <= same), default=None)
        if start is None:
            yield f'{text}, {sums}', 'FAIL', f'no frame start both share at or before byte {same}'
            continue
        tails = [poll_tail(d[start:]) for d in data]
        departs = [f'{run.name} departs at byte {start + at}: {d[start + at:][:1].hex() or "end"} after {n} polls'
                   for run, d, (n, at) in zip((stock, ours), data, tails) if at is not None]
        yield (f'{text}, polls from byte {start} {tails[0][0]}/{tails[1][0]}, {sums}',
               *(('FAIL', '; '.join(departs)) if departs else ('PASS', '')))


def beside_lines(idle, moves, pins):
    if idle:
        runs = idle.split(',')
        yield from beside_images(runs[:1], runs[1:], pins)
        name = f'BESIDE idle {" ".join(Path(r).name for r in runs)}'
        bare = [Path(r).name for r in runs if not klippy_ran(Path(r))]
        if bare:
            yield name, 'UNDECIDED', f'no klippy exit_code or klippy.log in {", ".join(bare)}'
        else:
            first = tool('diff.py', runs[0], runs[1])
            again = tool('diff.py', runs[0], runs[2]) if len(runs) > 2 else None
            yield name, *idle_verdict(first, again)
        for ours in runs[1:]:
            yield from bus_lines(Path(runs[0]), Path(ours))
    if moves:
        stock, ours, r = moves.split(',')
        yield from beside_images([stock], [ours], pins)
        verdict = moves_verdict(tool('racing_pair.py', stock, ours)[0], tool('pacer_lag.py', stock, r)[0],
                                tool('pacer_lag.py', ours, r)[0])
        yield (f'BESIDE moves {Path(stock).name} {Path(ours).name}', *verdict)


def judge(arm, spec):
    """Every chain line of one arm: (text, word, reason)."""
    path, mode, motor_pin, mote_pin, map_path, _ = spec.split(',')
    run = Path(path)
    cold, ext = is_cold(run, mode), mode == 'cold_ext'
    startup, enable = rows(map_path)
    keys = boot_keys(run)
    yield from image_lines(arm, run, {'motor': motor_pin, 'mote': mote_pin})
    (word, last, why), dirty = (wire_ext(run), None) if ext else wire(run, cold)
    frame_ok = word == 'PASS'
    read = {m: keys.get(m, (None, None, None)) for m in (('mote',) if ext else MOTORS)}
    evs = {m: events(run, m, size) if size is not None else [] for m, (_, size, _) in read.items()}
    # the bytes are the host's copy taken before the device: PASS only once every board shows them received
    unread = [m for m, (_, size, _) in read.items() if size is None]
    unseen = [m for m in read if m not in unread and not frame_ended(evs[m])]
    if frame_ok and unread:
        word, why = 'UNDECIDED', f'not shown delivered: no read of {", ".join(unread)}'
    elif frame_ok and unseen:
        word, why = 'UNDECIDED', f'not shown delivered: no frame end (Tf) on {", ".join(unseen)}'
    yield f'FRAME {arm} {last} as written by the host', word, why
    for machine, (value, size, at) in read.items():
        shown = 'none' if value is None else f'0x{value:x}'
        yield (f'STORE {arm} {machine} 0x20001ec0 {shown}', *store(evs[machine], value, frame_ok, dirty))
        yield (f'RESET {arm} {machine}', *(reset(evs[machine], at, frame_ok, startup, enable) if size is not None
                                           else ('UNDECIDED', 'no read')))
    for machine in MOTORS if ext else ('mote',) if cold else ():
        value, size, _ = keys.get(machine, (None, None, None))
        if value is None or size is None:
            yield f'QUIET {arm} {machine}', 'UNDECIDED', 'no read'
        else:
            started = any(e[0] == 'write' and e[1] == 0 and e[2] == 0xCCCC for e in events(run, machine, size))
            word = 'PASS' if value == DEFAULT_KEY and not started else 'FAIL'
            yield f'QUIET {arm} {machine}', word, '' if word == 'PASS' else f'boot_key 0x{value:x}, 0xCCCC {started}'


def main(args):
    flags = [a for a in args if a.startswith('--')]
    options = dict(a[2:].split('=', 1) for a in flags if '=' in a)
    args = [a for a in args if not a.startswith('--')]
    names = [a.split('=', 1)[0] for a in args]
    beside = 'idle' in options or 'moves' in options
    if (not args and not options) or len(options) != len(flags) or set(options) - {'idle', 'moves', 'ours', 'stock'} \
            or len(set(names)) != len(names) or any('=' not in a or a.split('=', 1)[1].count(',') != 5 for a in args) \
            or options.get('idle', 'a,b').count(',') not in (1, 2) or options.get('moves', 'a,b,c').count(',') != 2 \
            or any((side in options) != beside or options.get(side, 'a,b').count(',') != 1
                   for side in ('ours', 'stock')):
        print(USAGE)
        return 2
    pins = {side: dict(zip(('motor', 'mote'), options.get(side, ',').split(','))) for side in ('ours', 'stock')}
    specs = dict(arg.split('=', 1) for arg in args)
    words = []

    def show(text, word, why):
        words.append(word)
        print(f'{text} {word}{"  (" + why + ")" if why else ""}')
    for arm, spec in specs.items():
        try:
            for line in judge(arm, spec):
                show(*line)
        except (Refused, OSError, ValueError) as e:
            show(f'ARM {arm}', 'UNDECIDED', f'records refused: {e}')
    for arm, spec in specs.items():
        if spec.rsplit(',', 1)[1] != '-':
            for line in writes_lines(arm, spec.rsplit(',', 1)[1], specs):
                show(*line)
            for line in flash_lines(arm, spec.rsplit(',', 1)[1], specs):
                show(*line)
    try:
        for line in beside_lines(options.get('idle'), options.get('moves'), pins):
            show(*line)
    except subprocess.TimeoutExpired as e:
        show('BESIDE', 'UNDECIDED', f'a tool ran past its bound: {e}')
    counts = {w: words.count(w) for w in ('PASS', 'FAIL', 'UNDECIDED')}
    status = 0 if words and counts['PASS'] == len(words) else 1
    print(f'run_c_check: lines {len(words)}, PASS {counts["PASS"]}, FAIL {counts["FAIL"]}, '
          f'UNDECIDED {counts["UNDECIDED"]}')
    print(f'run_c_check exit {status}')
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
