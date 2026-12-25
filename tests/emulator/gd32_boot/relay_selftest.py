"""Self-test for relay.py and relay_peer.py without Renode: the device model's answers and the checker.

usage: TMPDIR=<scratch> python3 tests/emulator/gd32_boot/relay_selftest.py
The checker must pass observations shaped as expected_relay.tsv says, and fail each mutant named in MUTANTS. Exit 0
iff every check holds.
"""
import contextlib
import io
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import relay  # noqa: E402
import relay_peer  # noqa: E402

HW = b'test_000_G00'
SLOW, FAST = '0209', '0104'  # BAUD values: 60 MHz / 521 is 115163 Bd, / 260 is 230769 Bd
FRAME = [0xF7, 0xFF, 0x04, 0x00, 0x0B, 0x00, 0xCF]


def peer_checks():
    """relay_peer.answer: the handshake, a pair, a broken pair kept aligned, an unknown command."""
    table = relay.replies(relay.ZERO, relay.EXIT_OK)
    failed = 0
    for given, want in (([0x75], [0x75]), ([0x03, 0xFC], [0x02, 0xFD]), ([0x05, 0xFA], relay.EXIT_OK),
                        ([0x00, 0xFF], relay.device_version(relay.ZERO)), ([0x00, 0x00, 0xFF], table[0]),
                        ([0x07, 0xF8], []), ([0x03, 0xFB], [])):
        buf, got = [], []
        for b in given:
            got = relay_peer.answer(buf, b, table)
        if got != want:
            print(f'FAIL peer {given}: {got} (expected {want})')
            failed += 1
    return failed


def obs_lines(case, noz, dev):
    """Observations as the reading predicts them."""
    lines = [f'0.000001 brr usart3 {SLOW}']
    states = {'T4_device_75_in_window': ['window'] + ['bl'] * 43,
              'T5_device_01_in_window': ['window'] * 31 + ['crc', 'app'] + ['app'] * 11}.get(case)
    steps = relay.CASES[case][3]
    for i, s in enumerate(states or ['window', 'window'] + ['bl'] * (steps - 2)):
        lines.append(f'{(i + 1) * 0.5:.6f} state {s} 08000100')

    def host(t, data):
        lines.extend(f'{t:.6f} tx usart2 {b:02x} bl' for b in data)

    def device(t, data, rate=SLOW):
        lines.append(f'{t:.6f} brr usart3 {rate}')
        lines.extend(f'{t:.6f} tx usart3 {b:02x} bl' for b in data)

    if case == 'T4_device_75_in_window':
        device(0.5, [0x75])
        return lines
    if case == 'T5_device_01_in_window':
        return lines + ['16.000000 tx usart2 aa app']
    host(1.0, [0x75])
    device(2.0, FRAME, FAST)
    device(2.1, [0x75, 0x03, 0xFC])
    if case == 'T2_device_silent':
        host(2.5, [0x1F, 0xE0])
        host(4.0, noz)
        return lines
    host(2.2, [0x75, 0x8A])
    if case == 'T1_relay_exit_ok':
        device(3.0, [0x00, 0xFF])
        host(3.0, dev)
        device(4.0, [0x05, 0xFA])
        host(4.0, [0x75, 0x8A])
        host(5.0, noz)
    elif case == 'T3_exit_refused':
        device(3.0, [0x05, 0xFA])
        host(3.0, [0x1F, 0xE0])
        device(4.0, [0x00, 0xFF])
        host(4.0, dev)
    else:
        device(3.0, [0x00, 0xFF])
        host(3.0, dev[:13] + [0x75, 0x8A])
        host(4.0, noz)
    return lines + ['3.000000 peer usart3 75']


MUTANTS = {  # name: (case, change to its lines)
    'host byte flipped': ('T1_relay_exit_ok', lambda ls: [ls[0]] + [ln.replace('tx usart2 8a', 'tx usart2 8b', 1)
                                                                      for ln in ls[1:]]),
    'app started while held': ('T4_device_75_in_window', lambda ls: ls + ['22.500000 state app 08003100']),
    'late 1f': ('T2_device_silent', lambda ls: [ln.replace('2.500000 tx usart2 1f', '2.600000 tx usart2 1f')
                                                for ln in ls]),
    'frame at the slow rate': ('T1_relay_exit_ok', lambda ls: [ln.replace(f'brr usart3 {FAST}', f'brr usart3 {SLOW}')
                                                               for ln in ls]),
    'unparsed line': ('T3_exit_refused', lambda ls: ls + ['3.0 what']),
    'observations missing': ('T6_device_05_in_reply', lambda _: None),
    'run cut short': ('T4_device_75_in_window', lambda ls: [ln for i, ln in enumerate(ls) if ' state ' not in ln
                                                            or i < 3]),
}


def run_check(out, boot, app, change=None):
    noz = relay.frame(HW + b'-' + app[0x200:0x20C])
    dev = relay.device_version(relay.ZERO)
    for case in relay.CASES:
        obs = out / f'{case}.obs'
        obs.unlink(missing_ok=True)
        lines = obs_lines(case, noz, dev)
        if change and change[0] == case:
            lines = change[1](lines)
        if lines is not None:
            obs.write_text('\n'.join(lines) + '\n')
    with contextlib.redirect_stdout(io.StringIO()) as printed:
        rc = relay.check(out, relay.HERE / 'expected_relay.tsv', boot, app_path(out))
    return rc, printed.getvalue()


def app_path(out):
    return out / 'app.bin'


def main():
    failed = peer_checks()
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        boot = out / 'boot.bin'
        boot.write_bytes(bytes(relay.TAG_AT) + HW + bytes(12288 - relay.TAG_AT - len(HW)))
        app = bytearray(4096)
        app[0x200:0x20C] = b'test_000_001'
        app_path(out).write_bytes(app)
        rc, printed = run_check(out, boot, bytes(app))
        if rc != 0:
            print('FAIL unmutated observations:\n' + printed)
            failed += 1
        for name, change in MUTANTS.items():
            rc, _ = run_check(out, boot, bytes(app), change)
            if rc != 1:
                print(f'FAIL mutant {name} survived (rc {rc})')
                failed += 1
    print(f'relay_selftest: {failed} failed, {len(MUTANTS)} mutants')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
