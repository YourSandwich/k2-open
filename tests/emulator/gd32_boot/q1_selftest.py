"""Self-test for q1.py without Renode: its CRC, the crafted app regions and the checker on synthetic observations.

usage: TMPDIR=<scratch> python3 tests/emulator/gd32_boot/q1_selftest.py
The checker must pass observations shaped as expected_<board>.tsv says, and fail each mutant: one expected row
flipped, one case's observations missing, one unparsed line. Exit 0 iff every check holds.
"""
import contextlib
import io
import random
import signal
import sys
import tempfile
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import q1  # noqa: E402

BL = {'mcu0': '080004cc', 'noz0': '080003a6'}  # the default handlers, for C4b's fault loop
WINDOW = {'mcu0': 16.5, 'noz0': 15.5}


def app_image():
    rng = random.Random(7)
    image = bytearray(rng.randbytes(4096))
    image[0x200:0x20C] = b'test_000_001'
    image[0x20E:0x212] = len(image).to_bytes(4, 'little')
    return image


def lines_for(board, case, app):
    """Observations as the reading predicts them, case by case."""
    host, other = q1.BOARDS[board].host, q1.BOARDS[board].other
    w = WINDOW[board]
    plan = {'C1_valid_silent': [('window', w), ('app', 22.0)], 'C2_valid_u_host': [('window', 1.5), ('bl', 22.0)],
            'C2b_valid_u_other': [('window', 1.5), ('bl', 22.0)],
            'C3_erased': [('window', w), ('forever', 20.5), ('bl', 23.0)],
            'C4a_sp_zero_stale': [('window', w), ('forever', 20.5), ('bl', 23.0)],
            'C4b_reset_bad_fixed': [('window', w), ('bl', 22.0)],
            'C4c_reset_boot_fixed': [('window', 20.5), ('bl', 22.0)],
            'C4d_sp_zero_fixed': [('window', w), ('other', 22.0)]}[case]
    out, t, last = [], 0.5, 0.0
    for state, until in plan:
        while t < until:
            pc = BL[board] if case == 'C4b_reset_bad_fixed' and state == 'bl' else '08000100'
            out.append(f'{t:.6f} state {state} {pc}')
            t += 0.5
        last = t
    reply = {'C2_valid_u_host': app[0x200:0x20C], 'C3_erased': bytes(12), 'C4a_sp_zero_stale': bytes(12)}
    if case in ('C2_valid_u_host', 'C3_erased', 'C4a_sp_zero_stale', 'C4c_reset_boot_fixed'):
        out.append(f'{last:.6f} tx {host} 75 bl')
    if case in reply:
        frame = b'tag0_000_G00-' + reply[case]
        for b in frame + bytes([~sum(frame) & 0xFF]):
            out.append(f'{last:.6f} tx {host} {b:02x} bl')
    if case == 'C2b_valid_u_other':
        out.append(f'{last:.6f} tx {other} 75 bl')
    marker = {'C2_valid_u_host': 'kept', 'C3_erased': 'kept', 'C4a_sp_zero_stale': 'kept',
              'C4c_reset_boot_fixed': 'cleared'}
    if case in marker:
        out.append(f'19.500000 marker {marker[case]}')
    out += ['23.000000 count rcu r00 12', '23.000000 count gpioB w04 3', '23.000000 count gpioB r04 3']
    return out


def write_obs(out, app):
    for board in q1.BOARDS:
        for case in q1.CASES:
            stem = out / f'{board}_{case}'
            Path(f'{stem}.obs').write_text('\n'.join(lines_for(board, case, app)) + '\n')
            Path(f'{stem}.log').write_text('sysbus: [cpu: 0x8000d9a] ReadDoubleWord from non existing peripheral '
                                           'at 0x40022000. (3)\n')


def term_trial(tmp, app):
    """run() under a TERM to this process's main thread: `stop` (a recorder here) sees the running case's process
    once, and no further case starts. The stub exits by itself; no other process is signalled."""
    spawned, stub, image = tmp / 'spawned', tmp / 'renode_stub', tmp / 'app.bin'
    stub.write_text(f'#!/bin/sh\necho x >> {spawned}\nsleep 1\n')
    stub.chmod(0o755)
    image.write_bytes(app)
    recorded, saved = [], q1.RENODE
    main_thread = threading.main_thread().ident or 0
    timer = threading.Timer(0.3, signal.pthread_kill, (main_thread, signal.SIGTERM))
    q1.RENODE = str(stub)
    try:
        timer.start()
        with contextlib.redirect_stdout(io.StringIO()):
            rc = q1.run(tmp, tmp, dict(mcu0=str(image), noz0=str(image)), dict(mcu0=str(image), noz0=str(image)),
                        stop=recorded.append)
    finally:
        timer.cancel()
        signal.signal(signal.SIGTERM, signal.SIG_DFL)
        q1.RENODE = saved
    return rc == 4 and len(recorded) == 1 and spawned.read_text().count('x') == 1


def quiet_check(out, expected, apps):
    with contextlib.redirect_stdout(io.StringIO()) as text:
        rc = q1.check(out, expected, apps)
    return rc, text.getvalue()


def main():
    results = []
    results.append(('crc16 poly 0x1021 of 123456789 is 0x31c3 (XMODEM)', q1.crc16(b'123456789', 0x1021) == 0x31C3))
    results.append(('crc16 poly 0x8005 of 123456789 is 0xfee8 (UMTS)', q1.crc16(b'123456789', 0x8005) == 0xFEE8))
    app = bytes(q1.with_crc(app_image(), 0x1021))
    results.append(('with_crc leaves a correct image unchanged', q1.with_crc(app, 0x1021) == app))
    for kind in ('erased', 'sp_zero_stale', 'sp_zero_fixed', 'reset_bad_fixed', 'reset_boot_fixed'):
        r = q1.region('mcu0', kind, app)
        body = r[:len(app)]
        crc_ok = q1.with_crc(body, 0x1021) == body
        want = {'erased': r == b'\xff' * len(r), 'sp_zero_stale': body[:4] == bytes(4) and not crc_ok,
                'sp_zero_fixed': body[:4] == bytes(4) and crc_ok,
                'reset_bad_fixed': body[4:8] == b'\xff' * 4 and crc_ok,
                'reset_boot_fixed': body[4:8] == (0x080004B9).to_bytes(4, 'little') and crc_ok}[kind]
        results.append((f'region {kind}: {512 - 12} KB, vector and CRC word as named', len(r) == (500 << 10) and want))
    with tempfile.TemporaryDirectory() as tmp:
        out, apps = Path(tmp), {}
        for board in q1.BOARDS:
            apps[board] = str(out / f'{board}.bin')
            Path(apps[board]).write_bytes(app)
        write_obs(out, app)
        rc, text = quiet_check(out, q1.HERE, apps)
        results.append(('the checker passes observations shaped as the tables say', rc == 0))
        if rc:
            print(text)
        run2 = q1.HERE / 'run2'
        results.append(('the run-2 tables pass the same observations', quiet_check(out, run2, apps)[0] == 0))
        c1 = out / 'noz0_C1_valid_silent.obs'
        kept = c1.read_text()
        c1.write_text(kept.replace('15.500000 state app ', '15.500000 state crc '))
        results.append(('a sampled app check passes run 2 and fails run 1',
                        quiet_check(out, run2, apps)[0] == 0 and quiet_check(out, q1.HERE, apps)[0] == 1))
        c1.write_text(kept)
        flipped = out / 'flipped'
        flipped.mkdir()
        for board in q1.BOARDS:
            table = (q1.HERE / f'expected_{board}.tsv').read_text()
            (flipped / f'expected_{board}.tsv').write_text(table.replace('C1_valid_silent\tstates\t-\t^window,app$',
                                                                         'C1_valid_silent\tstates\t-\t^window,forever,bl$'))
        results.append(('mutant: C1 expected to stay fails', quiet_check(out, flipped, apps)[0] == 1))
        for name, edit in (('a row for an unknown case', lambda t: t + 'C9_none\tstates\t-\t^window$\n'),
                           ('a count row with an unknown want',
                            lambda t: t.replace('C3_erased\tcount\trcu r24\t=0', 'C3_erased\tcount\trcu r24\t=1'))):
            typo = out / name.replace(' ', '_')
            typo.mkdir()
            for board in q1.BOARDS:
                (typo / f'expected_{board}.tsv').write_text(edit((q1.HERE / f'expected_{board}.tsv').read_text()))
            results.append((f'mutant: {name} fails', quiet_check(out, typo, apps)[0] == 1))
        Path(out / 'noz0_C3_erased.obs').write_text('0.5 state window\n')
        results.append(('mutant: an unparsed line fails', quiet_check(out, q1.HERE, apps)[0] == 1))
        Path(out / 'noz0_C3_erased.obs').unlink()
        results.append(('mutant: missing observations fail', quiet_check(out, q1.HERE, apps)[0] == 1))
        trial = out / 'term'
        trial.mkdir()
        results.append(('a TERM stops the running case through stop and starts no other (exit 4)',
                        term_trial(trial, app)))
    for name, ok in results:
        print(f'{"ok  " if ok else "FAIL"} {name}')
    return 0 if all(ok for _, ok in results) else 1


if __name__ == '__main__':
    sys.exit(main())
