"""Q1 of the mcu0/noz0 way-back proof in Renode: how each dumped bootloader is entered with a dead app.

usage: K2_SLOT_HELD=1 python3 tests/emulator/gd32_boot/q1.py run <out> <renode dir> <mcu0 boot>
           <noz0 boot> <mcu0 app> <noz0 app>                                          (exit 2 without K2_SLOT_HELD)
       python3 tests/emulator/gd32_boot/q1.py check <out> <mcu0 app> <noz0 app> [<expected dir>]
`run` starts one Renode per board and case on <renode dir> (gd32f303.repl, gd32_boot.resc): the 12 KB bootloader at
0x08000000 and the case's app region at 0x08003000 (the package image, erased, or the package image with a vector word
changed and its CRC word at 0x20c recomputed or not). Virtual time steps by 0.5 s with a state sample after each step
(boot_trace.py); bytes go to a USART at the case's times. <out>/<board>_<case>.obs keeps the samples, the bytes the
USARTs transmit and the bootloader's reads of rcu and the GPIO ports; .log is Renode's log. The dumps stay where they
are; <out> holds derived app regions and observations only. `run` exits 0 after the last case, 2 on an app image the CRC
does not reproduce, 4 when a TERM stopped it (the running Renode ended through terminate, no further case started).
`check` reads <out> against expected_<board>.tsv (written from the reading before any run) and exits 0 iff every row
agrees, 1 otherwise, 2 on a usage error.
"""
import dataclasses
import fnmatch
import os
import re
import signal
import subprocess
import sys
from pathlib import Path

USAGE = 'usage: q1.py run <out> <renode dir> <mcu0 boot> <noz0 boot> <mcu0 app> <noz0 app> | q1.py check <out> ' \
        '<mcu0 app> <noz0 app> [<expected dir>]'
HERE = Path(__file__).resolve().parent
RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
MARK, MARK_STEP, PROBE_STEP = 0x4B324B32, 20, 39  # half-second steps: write the .bss marker at 10 s, read it at 19.5 s


@dataclasses.dataclass(frozen=True)
class Board:
    """From the reading (notes/boards/<board>_boot.md): flash size, CRC polynomial, the wait function and
    the leaves it calls, its timeout register, the app check's functions, the reset handler, the USARTs as Renode
    names them, a .bss word."""
    flash: int
    poly: int
    wait: tuple
    callees: tuple
    reg: int
    crc: tuple
    reset: int
    host: str
    other: str
    mark: int


BOARDS = {
    'mcu0': Board(flash=512 << 10, poly=0x1021, wait=((0x0800099C, 0x08000A6C),),
                  callees=((0x080005B4, 0x0800060C), (0x08001384, 0x08001394)), reg=6,
                  crc=((0x08000980, 0x0800099C), (0x080003E8, 0x080004B8)), reset=0x080004B8,
                  host='usart2', other='usart1', mark=0x20000F00),
    'noz0': Board(flash=128 << 10, poly=0x8005, wait=((0x08000578, 0x08000620),),
                  callees=((0x0800043C, 0x080004B4), (0x08000198, 0x080001A4)), reg=4,
                  crc=((0x08000620, 0x080006C4),), reset=0x080003A8,
                  host='usart2', other='usart3', mark=0x20001700),
}
CASES = {  # name: (app region, [(half-second step, USART, bytes)], steps)
    'C1_valid_silent': ('pkg', [], 44),
    'C2_valid_u_host': ('pkg', [(2, 'host', b'\x75'), (40, 'host', b'\x00\xff')], 44),
    'C2b_valid_u_other': ('pkg', [(2, 'other', b'\x75')], 44),
    'C3_erased': ('erased', [(40, 'host', b'\x75'), (42, 'host', b'\x00\xff')], 46),
    'C4a_sp_zero_stale': ('sp_zero_stale', [(40, 'host', b'\x75'), (42, 'host', b'\x00\xff')], 46),
    'C4b_reset_bad_fixed': ('reset_bad_fixed', [], 44),
    'C4c_reset_boot_fixed': ('reset_boot_fixed', [(40, 'host', b'\x75')], 44),
    'C4d_sp_zero_fixed': ('sp_zero_fixed', [], 44),
}
PERIPHERALS = (('rcu', 'rcu'), ('gpioA', 'gpioPortA'), ('gpioB', 'gpioPortB'), ('gpioC', 'gpioPortC'))
LOG_RANGES = {'bkp': re.compile(r'0x40006c[0-9a-f]{2}\b', re.I), 'fmc': re.compile(r'0x400220[0-9a-f]{2}\b', re.I)}


def crc16(data, poly, crc=0):
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ poly if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def with_crc(image, poly):
    """The image with its word at 0x20c set as the bootloaders compute it: over the image's size (the word at 0x20e),
    the six bytes 0x20c-0x211 taken as zero."""
    image = bytearray(image)
    size = int.from_bytes(image[0x20E:0x212], 'little')
    crc = crc16(image[0x212:size], poly, crc16(bytes(6), poly, crc16(image[:0x20C], poly)))
    image[0x20C:0x20E] = crc.to_bytes(2, 'little')
    return bytes(image)


def region(board, kind, app):
    cfg = BOARDS[board]
    image = bytearray() if kind == 'erased' else bytearray(app)
    if kind.startswith('sp_zero'):
        image[0:4] = bytes(4)
    elif kind == 'reset_bad_fixed':
        image[4:8] = b'\xff' * 4
    elif kind == 'reset_boot_fixed':
        image[4:8] = (cfg.reset | 1).to_bytes(4, 'little')
    if kind.endswith('_fixed'):
        image = bytearray(with_crc(image, cfg.poly))
    return bytes(image) + b'\xff' * (cfg.flash - 0x3000 - len(image))


def script(board, case, stem, renode_dir, boot):
    cfg = BOARDS[board]
    _, sends, steps = CASES[case]
    port = {'host': cfg.host, 'other': cfg.other}

    def call(text):
        return f'python "import boot_trace; boot_trace.{text}"'

    lines = [f'path add @{renode_dir}',
             f'$name="{board}_{case}"; $boot=@{boot}; $app=@{stem}.app; $log=@{stem}.log',
             'include @gd32_boot.resc',
             f'python "import sys; sys.path.insert(0, \'{HERE}\'); import boot_trace; boot_trace.start(\'{stem}.obs\', '
             f'monitor.Machine, {cfg.wait}, {cfg.callees}, {cfg.reg}, {cfg.crc}, {0x08000000 + cfg.flash})"']
    lines += [f'sysbus SetHookBeforePeripheralWrite sysbus.{u} '
              f'"import boot_trace; boot_trace.tx(\'{u}\', offset, value)"' for u in ('usart1', 'usart2', 'usart3')]
    for name, periph in PERIPHERALS:
        lines += [f'sysbus SetHookAfterPeripheralRead sysbus.{periph} '
                  f'"import boot_trace; value = boot_trace.rd(\'{name}\', offset, value)"',
                  f'sysbus SetHookBeforePeripheralWrite sysbus.{periph} '
                  f'"import boot_trace; boot_trace.wr(\'{name}\', offset)"']
    for step in range(steps):
        lines += [f'sysbus.{port[p]} WriteChar {b:#04x}' for at, p, data in sends if at == step for b in data]
        if step == MARK_STEP:
            lines.append(f'sysbus WriteDoubleWord {cfg.mark:#x} {MARK:#x}')
        lines += ['emulation RunFor "0.5"', call('sample()')]
        if step + 1 == PROBE_STEP:
            lines.append(call(f'marker({cfg.mark:#x})'))
    return '\n'.join(lines + [call('dump_counts()'), 'quit']) + '\n'


def run(out, renode_dir, boots, apps, stop=subprocess.Popen.terminate):
    """Every case in turn; a TERM (the launcher's heat stop) ends the running Renode through `stop` and starts no
    further case: exit 4."""
    held, stopping = [], []

    def on_term(signum, _frame):
        stopping.append(signum)
        for proc in held:
            if proc.poll() is None:
                stop(proc)

    signal.signal(signal.SIGTERM, on_term)
    for board in BOARDS:
        app = Path(apps[board]).read_bytes()
        if with_crc(app, BOARDS[board].poly) != app:
            print(f'{board}: the CRC as read does not reproduce the word at 0x20c of {apps[board]}', file=sys.stderr)
            return 2
        for case, (kind, _, _) in CASES.items():
            if stopping:
                print(f'TERM: stopped before {board} {case}', flush=True)
                return 4
            stem = out / f'{board}_{case}'
            Path(f'{stem}.app').write_bytes(region(board, kind, app))
            Path(f'{stem}.obs').unlink(missing_ok=True)
            Path(f'{stem}.resc').write_text(script(board, case, stem, renode_dir, boots[board]))
            # inline, not tests/emulator/renode_stdin.py: pyright cannot resolve an import from the folder above
            r, w = os.pipe()  # 'quit', then a stdin held open
            try:
                os.write(w, b'quit\n')
                with open(f'{stem}.console', 'wb') as console:
                    proc = subprocess.Popen([RENODE, '--disable-gui', '--console', '-e', f'include @{stem}.resc'],
                                            stdin=r, stdout=console, stderr=subprocess.STDOUT)
                    held[:] = [proc]
                    if stopping:  # a TERM that came while Popen ran saw the previous process only
                        stop(proc)
                    try:
                        rc = proc.wait(timeout=900)
                    except subprocess.TimeoutExpired:
                        stop(proc)
                        rc = f'timeout after 900 s, then {proc.wait()}'
            finally:
                os.close(r)
                os.close(w)
            print(f'{board} {case}: renode rc {rc}', flush=True)
    return 4 if stopping else 0


@dataclasses.dataclass
class Obs:
    exists: bool
    samples: list = dataclasses.field(default_factory=list)  # (virtual s, state, PC hex)
    sent: list = dataclasses.field(default_factory=list)  # (uart, byte, 'bl' or 'app')
    counts: dict = dataclasses.field(default_factory=dict)
    logs: dict = dataclasses.field(default_factory=dict)
    marker: str = 'none'
    bad: int = 0


def observe(stem):
    obs = Path(f'{stem}.obs')
    o = Obs(exists=obs.exists())
    for line in (obs.read_text().splitlines() if o.exists else []):
        f = line.split()
        try:
            if len(f) == 4 and f[1] == 'state':
                o.samples.append((float(f[0]), f[2], f[3]))
            elif len(f) == 5 and f[1] == 'tx':
                o.sent.append((f[2], int(f[3], 16), f[4]))
            elif len(f) == 5 and f[1] == 'count':
                o.counts[f'{f[2]} {f[3]}'] = int(f[4])
            elif len(f) == 3 and f[1] == 'marker':
                o.marker = f[2]
            else:
                o.bad += 1
        except ValueError:
            o.bad += 1
    o.logs = {name: 0 for name in LOG_RANGES}
    log = Path(f'{stem}.log')
    for line in (log.read_text(errors='replace').splitlines() if log.exists() else []):
        repeat = re.search(r'\((\d+)\)\s*$', line)
        for name, pattern in LOG_RANGES.items():
            if pattern.search(line):
                o.logs[name] += int(repeat.group(1)) if repeat else 1
    return o


def version(data, app):
    """The 26-byte version reply after the first 0x75: 'pkg' when its app part is the package image's, 'zero' when
    blank."""
    rest = data[data.index(0x75) + 1:] if 0x75 in data else []
    if len(rest) != 26:
        return f'{len(rest)} bytes'
    if (~sum(rest[:25])) & 0xFF != rest[25] or rest[12] != ord('-'):
        return 'bad frame'
    part = bytes(rest[13:25])
    return 'pkg' if part == app[0x200:0x20C] else 'zero' if not any(part) else 'other app part'


def verdict(check, arg, want, o, cfg, app):
    """(observed, ok) for one expected row."""
    states = [s for _, s, _ in o.samples]
    sent = {u: [b for uu, b, origin in o.sent if uu == u and origin == 'bl'] for u in ('usart1', 'usart2', 'usart3')}
    if check == 'states':
        seen = ','.join(s for i, s in enumerate(states) if i == 0 or states[i - 1] != s)
        return seen, re.fullmatch(want, seen) is not None
    if check == 'window_end':
        t = next((t for t, s, _ in o.samples if s != 'window'), None)
        lo, hi = (float(v) for v in want.split('..'))
        return str(t), t is not None and lo <= t <= hi
    if check == 'pc_last':
        seen = o.samples[-1][2] if o.samples else 'none'
        return seen, re.fullmatch(want, seen) is not None
    if check == 'tx_first':
        data = sent[{'host': cfg.host, 'other': cfg.other}[arg]]
        seen = f'{data[0]:02x}' if data else 'none'
        return seen, seen == want
    if check == 'tx_none':
        data = sent[{'host': cfg.host, 'other': cfg.other}[arg]]
        return f'{len(data)} bytes', not data
    if check == 'version':
        seen = version(sent[cfg.host], app)
        return seen, seen == want
    if check == 'marker':
        return o.marker, o.marker == want
    if check in ('count', 'log'):
        if want not in ('=0', '>0') or (check == 'log' and arg not in o.logs):
            return f'unknown {check} row {arg} {want}', False
        n = sum(v for k, v in o.counts.items() if fnmatch.fnmatch(k, arg)) if check == 'count' else o.logs[arg]
        return str(n), n == 0 if want == '=0' else n > 0
    return f'unknown check {check}', False


def check(out, expected_dir, apps):
    failed = 0
    for board, cfg in BOARDS.items():
        app = Path(apps[board]).read_bytes()
        table = expected_dir / f'expected_{board}.tsv'
        if not table.exists():
            print(f'FAIL {board}: no {table}')
            failed += 1
            continue
        rows = [line.split('\t') for line in table.read_text().splitlines() if line and not line.startswith('#')]
        for row in rows:
            if len(row) != 4 or row[0] not in CASES:
                print(f'FAIL {board}: expected row {row} is not a known case, check, arg, want')
                failed += 1
        for case in CASES:
            o = observe(out / f'{board}_{case}')
            if not o.exists or o.bad:
                print(f'FAIL {board} {case}: observations missing or {o.bad} unparsed lines')
                failed += 1
                continue
            for row in (r for r in rows if len(r) == 4 and r[0] == case):
                seen, ok = verdict(row[1], row[2], row[3], o, cfg, app)
                failed += not ok
                print(f'{"ok  " if ok else "FAIL"} {board} {case} {row[1]} {row[2]}: {seen}'
                      + ('' if ok else f' (expected {row[3]})'))
    print(f'{failed} failed')
    return 1 if failed else 0


def main(argv):
    if len(argv) == 8 and argv[1] == 'run':
        if 'K2_SLOT_HELD' not in os.environ:
            print(f'{Path(argv[0]).name}: starts Renode; set K2_SLOT_HELD=1 when no other Renode run is on this machine', file=sys.stderr)
            return 2
        return run(Path(argv[2]).resolve(), Path(argv[3]).resolve(), dict(mcu0=argv[4], noz0=argv[5]),
                   dict(mcu0=argv[6], noz0=argv[7]))
    if len(argv) in (5, 6) and argv[1] == 'check':
        expected = Path(argv[5]) if len(argv) == 6 else HERE
        return check(Path(argv[2]), expected, dict(mcu0=argv[3], noz0=argv[4]))
    print(USAGE, file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
