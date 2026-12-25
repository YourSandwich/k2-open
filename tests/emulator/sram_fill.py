"""K2_BOOT_SRAM_FILL's file and its FILL check. make writes a fill of the bus boards' whole SRAM:
every byte B (--byte), or random.Random(N)'s bytes (--seed), and prints its kind, value and sha256. check judges each
arm: its copy images/sram.bin at the arm's pin and at fill.txt's sum, and not zero past the images' RAM (a zero fill
would pass without its load, Renode's SRAM assumed zero), then each board's SRAM dump at the read equal to the copy
past the images' RAM, where neither image writes; a line per item, PASS or FAIL, exit 0 only when all pass. usage:
see USAGE.
"""
import hashlib, os, random, re, stat, sys
from pathlib import Path

SIZE = 0x20000  # renode/ch32v30x.repl's sram at 0x20000000
# every image's start-up sets sp to 0x20005000 and no image names an SRAM address past it
RAM_END = 0x5000
BOARDS = ('mot81', 'mot82', 'mot83', 'mot84', 'mote')
FILL_TXT = re.compile(r'sram \S+/images/sram\.bin ([0-9a-f]{64})\n')
USAGE = 'usage: sram_fill.py make (--byte 0xNN | --seed N) OUT\n       sram_fill.py check ARM=RUN_DIR,FILL_SHA256 ...'


def regular(path, cap):
    """A regular file's first cap bytes, or None when it is missing, unreadable, a symlink or not a regular file; a FIFO
    is opened without blocking and refused."""
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    except OSError:
        return None
    with os.fdopen(fd, 'rb') as f:
        try:
            return f.read(cap) if stat.S_ISREG(os.fstat(fd).st_mode) else None
        except OSError:
            return None


def fill_lines(arm, run, pin):
    copy = regular(run / 'images/sram.bin', SIZE + 1)
    txt = regular(run / 'fill.txt', 4096)
    recorded = FILL_TXT.fullmatch(txt.decode(errors='replace')) if txt is not None else None
    if copy is None:
        yield f'FILL {arm} copy', 'FAIL', 'images/sram.bin missing or not a regular file'
        return
    got = hashlib.sha256(copy).hexdigest()
    if recorded is None:
        yield f'FILL {arm} copy', 'FAIL', "fill.txt missing or not one 'sram <copy> <sha256>' line"
        return
    if got != recorded.group(1):
        yield f'FILL {arm} copy', 'FAIL', f'the copy at {got}, fill.txt names {recorded.group(1)}'
        return
    if got != pin:
        yield f'FILL {arm} copy', 'FAIL', f'the copy at {got}, the pin {pin}'
        return
    if not any(copy[RAM_END:]):
        yield f'FILL {arm} copy', 'FAIL', "zero past 0x5000, as Renode's SRAM is assumed to start: no proof of the load"
        return
    yield f'FILL {arm} copy {got}', 'PASS', ''
    for board in BOARDS:
        dump = regular(run / f'sram_{board}.bin', SIZE + 1)
        if dump is None:
            yield f'FILL {arm} {board}', 'FAIL', f'sram_{board}.bin missing or not a regular file'
            continue
        past, want = dump[RAM_END:], copy[RAM_END:]
        if past == want:
            yield f'FILL {arm} {board}', 'PASS', ''
            continue
        at = next((i for i, (a, b) in enumerate(zip(past, want)) if a != b), min(len(past), len(want)))
        size = f'{len(dump)}' if len(dump) <= SIZE else f'over {SIZE}'
        yield f'FILL {arm} {board}', 'FAIL', f'{size} bytes, first difference at 0x{0x20000000 + RAM_END + at:08x}'


def make(args):
    if len(args) != 3 or args[0] not in ('--byte', '--seed') or not re.fullmatch(
            r'0x[0-9a-f]{2}' if args[0] == '--byte' else r'0|[1-9][0-9]{0,8}', args[1]):
        print(USAGE)
        return 2
    value = int(args[1], 0)
    data = bytes([value]) * SIZE if args[0] == '--byte' else random.Random(value).randbytes(SIZE)
    try:
        with open(args[2], 'xb') as f:
            f.write(data)
    except OSError as e:
        print(f'sram_fill: {args[2]} not written: {e}')
        return 1
    print(f'sram_fill {args[0][2:]} {args[1]} {hashlib.sha256(data).hexdigest()} {args[2]}')
    return 0


def check(args):
    specs = [a.split('=', 1) for a in args]
    if not specs or any(len(s) != 2 or not re.fullmatch(r'[^,]+,[0-9a-f]{64}', s[1]) for s in specs):
        print(USAGE)
        return 2
    words = []
    for arm, spec in specs:
        run, pin = spec.rsplit(',', 1)
        for text, word, why in fill_lines(arm, Path(run), pin):
            words.append(word)
            print(f'{text} {word}{"  (" + why + ")" if why else ""}')
    status = 0 if words.count('PASS') == len(words) else 1
    print(f'sram_fill: lines {len(words)}, PASS {words.count("PASS")}, FAIL {words.count("FAIL")}')
    print(f'sram_fill exit {status}')
    return status


def main(args):
    if args[:1] == ['make']:
        return make(args[1:])
    if args[:1] == ['check']:
        return check(args[1:])
    print(USAGE)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
