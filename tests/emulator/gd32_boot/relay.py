"""noz0's transparent mode (command 4) in Renode: the dumped noz0 bootloader, a scripted device on usart3 (GD32 USART2).
usage: k2slot.sh WAIT_S python3 tests/emulator/gd32_boot/relay.py run <out> <renode dir> <noz0 boot> <noz0 app>
       python3 tests/emulator/gd32_boot/relay.py check <out> <noz0 boot> <noz0 app> [<expected tsv>]
The device answers as relay_peer.py's model, not the extruder's, whose bootloader is not dumped. run: exit 0 after
the last case, 2 on an app its CRC fails, 4 on a TERM; check: exit 0 iff every row of expected_relay.tsv agrees.
"""
import os
import re
import signal
import subprocess
import sys
from pathlib import Path

from q1 import BOARDS, RENODE, with_crc

USAGE = 'usage: relay.py run <out> <renode dir> <noz0 boot> <noz0 app> | relay.py check <out> <noz0 boot> ' \
        '<noz0 app> [<expected tsv>]'
HERE = Path(__file__).resolve().parent
NOZ0 = BOARDS['noz0']
FREQUENCY = 60000000  # gd32f303.repl's usart2 and usart3: Renode paces them at frequency / BAUD
TAG, TAG_AT = b'mot2_022_C30-', 0x1398  # the tag this board reports; noz0's own at its offset
RATES = (230400, 115200)


def frame(body):
    return list(body) + [~sum(body) & 0xFF]


def device_version(part):
    """The device's 26-byte version reply with the app part given, framed as noz0's own (noz0_boot.md, cmd 0)."""
    return frame(TAG + part)


EXIT_OK, REFUSED = [0x05, 0xFA], [0x1F, 0xE0]
ZERO, FIVE = bytes(12), b'\x05' + bytes(11)


def replies(part, exit_reply):
    return {'hello': [0x75], 3: [0x02, 0xFD], 0: device_version(part), 5: exit_reply}


HELLO, ENTER, VERSION, EXIT = b'\x75', b'\x04\xfb', b'\x00\xff', b'\x05\xfa'
CASES = {  # name: (device mode, its replies, [(half-second step, side, bytes)], steps)
    'T1_relay_exit_ok': ('bootloader', replies(ZERO, EXIT_OK),
                         [(2, 'host', HELLO), (4, 'host', ENTER), (6, 'host', VERSION), (8, 'host', EXIT),
                          (10, 'host', VERSION)], 14),
    'T2_device_silent': ('silent', {}, [(2, 'host', HELLO), (4, 'host', ENTER), (8, 'host', VERSION)], 12),
    'T3_exit_refused': ('bootloader', replies(ZERO, REFUSED),
                        [(2, 'host', HELLO), (4, 'host', ENTER), (6, 'host', EXIT), (8, 'host', VERSION)], 12),
    'T4_device_75_in_window': ('silent', {}, [(1, 'device', HELLO), (2, 'host', HELLO), (4, 'host', VERSION)], 44),
    'T5_device_01_in_window': ('silent', {}, [(1, 'device', b'\x01')], 44),
    'T6_device_05_in_reply': ('bootloader', replies(FIVE, EXIT_OK),
                              [(2, 'host', HELLO), (4, 'host', ENTER), (6, 'host', VERSION), (8, 'host', VERSION)],
                              12),
}


def script(case, stem, renode_dir, boot):
    mode, answers, sends, steps = CASES[case]
    port = {'host': NOZ0.host, 'device': NOZ0.other}

    def call(text):
        return f'python "import boot_trace; boot_trace.{text}"'

    lines = [f'path add @{renode_dir}',
             f'$name="noz0_{case}"; $boot=@{boot}; $app=@{stem}.app; $log=@{stem}.log',
             'include @gd32_boot.resc',
             f'python "import sys; sys.path.insert(0, \'{HERE}\'); import boot_trace; boot_trace.start(\'{stem}.obs\', '
             f'monitor.Machine, {NOZ0.wait}, {NOZ0.callees}, {NOZ0.reg}, {NOZ0.crc}, {0x08000000 + NOZ0.flash})"',
             f'python "import relay_peer; relay_peer.start(\'{mode}\', {FREQUENCY}, {answers})"',
             'sysbus SetHookBeforePeripheralWrite sysbus.usart2 '
             '"import boot_trace; boot_trace.tx(\'usart2\', offset, value)"',
             'sysbus SetHookBeforePeripheralWrite sysbus.usart3 "import relay_peer; relay_peer.write(offset, value)"']
    for step in range(steps):
        lines += [f'sysbus.{port[side]} WriteChar {b:#04x}' for at, side, data in sends if at == step for b in data]
        lines += ['emulation RunFor "0.5"', call('sample()')]
    return '\n'.join(lines + ['quit']) + '\n'


def run(out, renode_dir, boot, app_path, stop=subprocess.Popen.terminate):
    """Every case in turn; a TERM ends the running Renode through `stop` and starts no further case: exit 4."""
    held, stopping = [], []

    def on_term(signum, _frame):
        stopping.append(signum)
        for proc in held:
            if proc.poll() is None:
                stop(proc)

    signal.signal(signal.SIGTERM, on_term)
    app = Path(app_path).read_bytes()
    if with_crc(app, NOZ0.poly) != app:
        print(f'the CRC as read does not reproduce the word at 0x20c of {app_path}', file=sys.stderr)
        return 2
    region = app + b'\xff' * (NOZ0.flash - 0x3000 - len(app))
    for case in CASES:
        if stopping:
            print(f'TERM: stopped before {case}', flush=True)
            return 4
        stem = out / case
        Path(f'{stem}.app').write_bytes(region)
        Path(f'{stem}.obs').unlink(missing_ok=True)
        Path(f'{stem}.resc').write_text(script(case, stem, renode_dir, boot))
        r, w = os.pipe()  # 'quit', then a stdin held open, as q1.py
        try:
            os.write(w, b'quit\n')
            with open(f'{stem}.console', 'wb') as console:
                proc = subprocess.Popen([RENODE, '--disable-gui', '--console', '-e', f'include @{stem}.resc'],
                                        stdin=r, stdout=console, stderr=subprocess.STDOUT)
                held[:] = [proc]
                if stopping:
                    stop(proc)
                try:
                    rc = proc.wait(timeout=900)
                except subprocess.TimeoutExpired:
                    stop(proc)
                    rc = f'timeout after 900 s, then {proc.wait()}'
        finally:
            os.close(r)
            os.close(w)
        print(f'{case}: renode rc {rc}', flush=True)
    return 4 if stopping else 0


def observe(stem):
    """(samples [(s, state)], sent {uart: [(s, byte, rate)]}, unparsed count) from <stem>.obs; None when absent."""
    obs = Path(f'{stem}.obs')
    if not obs.exists():
        return None
    samples, sent, bad, brr = [], {'usart2': [], 'usart3': []}, 0, 0
    for line in obs.read_text().splitlines():
        f = line.split()
        try:
            t = float(f[0])
            if len(f) == 4 and f[1] == 'state':
                samples.append((t, f[2]))
            elif len(f) == 4 and f[1] == 'brr' and f[2] == 'usart3':
                brr = int(f[3], 16)
            elif len(f) == 5 and f[1] == 'tx' and f[2] in sent and f[4] == 'bl':
                rate = rate_of(brr) if f[2] == 'usart3' else 115200
                sent[f[2]].append((t, int(f[3], 16), rate))
            elif not (len(f) == 5 and f[1] == 'tx' and f[4] == 'app') and not (len(f) == 4 and f[1] == 'peer'):
                bad += 1
        except (ValueError, IndexError):
            bad += 1
    return samples, sent, bad


def rate_of(brr):
    """The nominal rate within 2 % of frequency / BAUD, else the raw rate; 0 before any BAUD write."""
    raw = FREQUENCY // brr if brr else 0
    return next((r for r in RATES if abs(raw - r) < r // 50), raw)


def expand(want, tokens):
    """A row's byte list: hex bytes and named tokens, space-separated; '-' none."""
    out = []
    for word in want.split():
        out += tokens[word] if word in tokens else [] if word == '-' else [int(word, 16)]
    return out


def verdict(check, arg, want, observed, tokens):
    """(seen, ok) for one row."""
    samples, sent, _ = observed
    if check == 'states':
        states = [s for _, s in samples]
        seen = ','.join(s for i, s in enumerate(states) if i == 0 or states[i - 1] != s)
        return seen, re.fullmatch(want, seen) is not None
    if check == 'host':
        seen = [b for _, b, _ in sent['usart2']]
        return ' '.join(f'{b:02x}' for b in seen) or '-', seen == expand(want, tokens)
    if check == 'device':
        seen, rate = [], None
        for _, b, r in sent['usart3']:
            if r != rate:
                seen.append(f'@{r}')
                rate = r
            seen.append(f'{b:02x}')
        text = ' '.join(seen) or '-'
        return text, text == want
    if check == 'delay':
        byte_text, after_text = arg.split('@')
        byte, after = int(byte_text, 16), float(after_text)
        t = next((t for t, b, _ in sent['usart2'] if b == byte and t > after), None)
        lo, hi = (float(v) for v in want.split('..'))
        return str(None if t is None else round(t - after, 6)), t is not None and lo <= t - after <= hi
    return f'unknown check {check}', False


def check(out, table, boot, app):
    noz = frame(Path(boot).read_bytes()[TAG_AT:TAG_AT + 12] + b'-' + Path(app).read_bytes()[0x200:0x20C])
    dev = device_version(ZERO)
    tokens = {'NOZ': noz, 'DEV': dev, 'DEV13': device_version(FIVE)[:13]}
    rows = [line.split('\t') for line in Path(table).read_text().splitlines() if line and not line.startswith('#')]
    failed = 0
    for row in rows:
        if len(row) != 4 or row[0] not in CASES:
            print(f'FAIL expected row {row} is not a known case, check, arg, want')
            failed += 1
    for case in CASES:
        observed = observe(out / case)
        case_rows = [r for r in rows if len(r) == 4 and r[0] == case]
        if observed is None or observed[2] or not case_rows:
            print(f'FAIL {case}: observations missing, {observed and observed[2]} unparsed lines, '
                  f'or no expected row')
            failed += 1
            continue
        steps, samples = CASES[case][3], observed[0]
        whole = len(samples) == steps and round(samples[-1][0], 3) == steps * 0.5
        failed += not whole
        print(f'{"ok  " if whole else "FAIL"} {case} length: {len(samples)} samples to '
              f'{samples[-1][0] if samples else "none"} s'
              + ('' if whole else f' (expected {steps} to {steps * 0.5} s)'))
        for row in case_rows:
            seen, ok = verdict(row[1], row[2], row[3], observed, tokens)
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} {case} {row[1]} {row[2]}: {seen}'
                  + ('' if ok else f' (expected {row[3]})'))
    print(f'{failed} failed')
    return 1 if failed else 0


def main(argv):
    if len(argv) == 6 and argv[1] == 'run':
        return run(Path(argv[2]).resolve(), Path(argv[3]).resolve(), argv[4], argv[5])
    if len(argv) in (5, 6) and argv[1] == 'check':
        table = argv[5] if len(argv) == 6 else HERE / 'expected_relay.tsv'
        return check(Path(argv[2]), table, argv[3], argv[4])
    print(USAGE, file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
