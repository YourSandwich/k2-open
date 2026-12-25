"""Self-test for devices.py's RS485 bus, offline only: stock's discovery run (mcu_util_485.cli.txt:117) gets the
answer of every modeled board, the same run with data bc bc gets none, and each mutant of devices_mutants.json
fails its named case.

usage: python3 -I tests/flash/devices_selftest.py                 (exit 0: all cases pass, all mutants killed)
       python3 -I tests/flash/devices_selftest.py <dir> <case>    (one case on devices.py in dir, as a mutant runs)
"""
import importlib.util
import json
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
RECORD = HERE.parents[1] / 'tests' / 'recorded' / 'mcu_util_485.cli.txt'
RUN, RX = '=== mcu_util_485 -i /dev/ttyS5 -d /usr/share/klipper/fw/F008', '--- ttyS5 rx '
MUTANTS = HERE / 'devices_mutants.json'
SCRATCH = Path.home() / '.cache' / 'k2-open' / 'devices_selftest'  # never /tmp
NODES = [dict(type=t, uniid=f'{t:024x}', version='x') for t in (1, 2, 3, 4, 10)]
CLASS = {0xfd: [2], 0xfc: [3], 0xfb: [4], 0xfe: [1, 10]}
OTHER = {0xfd: 0xfc, 0xfc: 0xfb, 0xfb: 0xfe, 0xfe: 0xfd}
OTHER_FORM = bytes.fromhex('f7fb0500a1bcbc40')  # A1 with other data than stock's fb fb
USAGE = 'usage: devices_selftest.py [<dir> <case>]'


class Failed(Exception):
    """A case's check failed."""


def check(condition, what):
    if not condition:
        raise Failed(what)


def load(directory):
    spec = importlib.util.spec_from_file_location('devices', directory / 'devices.py')
    if spec is None or spec.loader is None:
        raise Failed(f'no devices.py in {directory}')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def frames(stream):
    """The RS485 frames in stream, F7 to CRC; Failed on bytes that do not frame."""
    out, at = [], 0
    while at < len(stream):
        check(stream[at] == 0xf7 and at + 3 <= len(stream), f'no frame at byte {at} of {stream.hex()}')
        end = at + stream[at + 2] + 3
        check(end <= len(stream), f'the frame at byte {at} runs past the end of {stream.hex()}')
        out.append(stream[at:end])
        at = end
    return out


def discovery():
    """The A1 frames stock's tool wrote to ttyS5 in its run RUN, as the record holds them."""
    lines = RECORD.read_text().splitlines()
    check(RUN in lines, f'no run {RUN!r} in {RECORD}')
    run = lines[lines.index(RUN) + 1:]
    run = run[:next((i for i, line in enumerate(run) if line.startswith('=== ')), len(run))]
    rx = [line[len(RX):] for line in run if line.startswith(RX)]
    check(len(rx) == 1, f'{len(rx)} rx lines in the run {RUN!r}, want 1')
    sent = frames(bytes.fromhex(rx[0]))
    check(sorted({f[1] for f in sent}) == sorted(CLASS) and all(f[4] == 0xa1 for f in sent),
          f'the run sent {[f.hex() for f in sent]}, not A1 to the four class addresses')
    return sent


def stock_form(m):
    sent = discovery()
    check(all(f[5:-1] == bytes([f[1], f[1]]) for f in sent), 'the record has an A1 without its address twice')
    bus = m.Rs485Bus(NODES, gap=0)
    for frame in sent:
        types = sorted(reply[5] for reply in frames(bus(frame)))
        check(types == CLASS[frame[1]], f'{frame.hex()} answered by types {types}, want {CLASS[frame[1]]}')


def bc_bc(m):
    check(m.frame485(0xfb, 0xa1, b'\xbc\xbc') == OTHER_FORM, 'frame485 does not build the frame')
    bus = m.Rs485Bus(NODES, gap=0)
    for frame in discovery():
        for data in (b'\xbc\xbc', bytes([OTHER[frame[1]]] * 2)):
            got = bus(m.frame485(frame[1], 0xa1, data))
            check(got == b'', f'A1 to {frame[1]:02x} with data {data.hex()} answered: {got.hex()}')


def relay(m):
    outer, inner = 'noz0_130_G30-noz0_021_000', 'mot2_022_C30-mot2_002_081'

    def line(**script):
        return m.Relay(m.UartBoot(version=outer), m.UartBoot(version=inner, script=script))

    def version(text):
        return text.encode() + bytes([m.csum(text.encode())])

    silent = m.Relay(m.UartBoot(version=outer), None)
    check(silent(b'\x04\xfb') == b'\x1f\xe0', 'a silent device was not refused with 1f e0')
    check(silent(b'\x00\xff') == version(outer), 'after a refused 04 fb the host did not reach noz0')
    check(line(sector=['0000'])(b'\x04\xfb') == b'\x1f\xe0', 'a device whose 03 fc answer sums to 00 was taken')
    kept = line(exit=['1fe0'])
    check(kept(b'\x04\xfb') == b'\x75\x8a', 'the handshake with a device that answers was refused')
    check(kept(b'\x00\xff') == version(inner), 'the host did not reach the device')
    check(kept(b'\x05\xfa') == b'\x1f\xe0', "the device's 1f e0 to 05 fa did not come back as it was")
    check(kept(b'\x00\xff') == version(inner), 'a reply without 05 ended the relay')
    ended = line(exit=['05fa'])
    ended(b'\x04\xfb')
    check(ended(b'\x05\xfa') == b'\x75\x8a', "the device's 05 did not end the relay with 75 8a")
    check(ended(b'\x00\xff') == version(outer), 'after the relay ended the host did not reach noz0')
    early = line(version=[(b'mot2_022_C30-\x05' + bytes(11) + b'\x00').hex()])
    early(b'\x04\xfb')
    check(early(b'\x00\xff') == b'mot2_022_C30-\x75\x8a', 'a 05 inside a reply did not end the relay there')
    check(early(b'\x00\xff') == version(outer), 'after an early end the host did not reach noz0')


CASES = {'stock_form': stock_form, 'bc_bc': bc_bc, 'relay': relay}


def one(directory, name):
    """A case on devices.py in directory: 0 pass, 1 its check failed, 3 it crashed."""
    try:
        CASES[name](load(directory))
    except Failed as failed:
        print(f'FAIL {name}: {failed}')
        return 1
    except Exception as error:
        print(f'CRASH {name}: {error!r}')
        return 3
    print(f'ok   {name}')
    return 0


def child(directory, name):
    try:
        done = subprocess.run([sys.executable, '-I', '-B', __file__, str(directory), name], capture_output=True,
                              text=True, timeout=60)
    except subprocess.TimeoutExpired:
        return None, 'no end within 60 s\n'
    return done.returncode, done.stdout + done.stderr


def main(args):
    if len(args) == 2 and args[1] in CASES:
        return one(Path(args[0]), args[1])
    if args:
        print(USAGE, file=sys.stderr)
        return 2
    failed = 0
    for name in CASES:
        status, output = child(HERE, name)
        failed += status != 0
        print(output if status == 0 else f'FAIL {name}: exit {status}: {output}', end='')
    print(f'cases: {len(CASES)}, failed {failed}')
    mutants = json.loads(MUTANTS.read_text())
    killed = 0
    SCRATCH.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=SCRATCH) as scratch:
        for i, mutant in enumerate(mutants, 1):
            text = (HERE / 'devices.py').read_text()
            if text.count(mutant['old']) != 1:
                print(f'FAIL mutant {i} ({mutant["breaks"]}): old text occurs {text.count(mutant["old"])} times')
                continue
            copy = Path(scratch) / str(i)
            copy.mkdir()
            (copy / 'devices.py').write_text(text.replace(mutant['old'], mutant['new']))
            status, output = child(copy, mutant['case'])
            killed += status == 1
            verdict = 'killed' if status == 1 else f'exit {status}, not a failed case: {output.strip()}'
            print(f'{"ok  " if status == 1 else "FAIL"} mutant {i} ({mutant["breaks"]}) by {mutant["case"]}: {verdict}')
    print(f'mutants: {len(mutants)}, killed by their case {killed}')
    return 0 if failed == 0 and killed == len(mutants) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
