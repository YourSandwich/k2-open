"""Self-test for belt_diff.py --before-off on synthetic run copies: what it removes, what two copies differing only in
mdlx's off-target readings come to, and alterations it must leave for the diffs to find.

usage: python3 tests/emulator_runs/belt_diff_selftest.py
"""
import filecmp, json, subprocess, sys, tempfile
from pathlib import Path

DIFF = Path(__file__).with_name('belt_diff.py')


def frame(address, function, data=b''):
    return bytes([0xF7, address, len(data) + 3, 0, function]) + bytes(data) + b'\x00'


def be(*values):
    return b''.join(v.to_bytes(4, 'big') for v in values)


def write_copy(root, name, off=True, word=980262, info_word=980000, y_word=1015000, shake=2, names=3):
    """A run copy's rs485.bin, rs485.rx, klippy.log and record: BELT_TENSION with mdlx two rounds below the band (the
    first reading word), the shake's MOTOR_CONTROL, mdly above it, then both pages read back; names, how many
    MDL_NAME: mdlx lines."""
    copy = Path(root) / name
    (copy / 'userland').mkdir(parents=True)
    sent, got, log, record = [], [], [], [{'method': 'gcode/script', 'params': {'script': 'BELT_TENSION'}}]

    def exchange(address, function, data=b'', reply=None):
        q = frame(address, function, data)
        a = None if address in (0x81, 0x82) else frame(address, function, data if reply is None else reply)
        sent.append(q)
        got.extend([a] if a else [])
        cmd = ' '.join(hex(b) for b in q[1:-1])
        log.extend([f'[INFO] [root] [reactor:_check_timers:168] retries = 4, cmd = {cmd}',
                    "[ERROR] [root] [__init__:logging_callback:312] b'buf_len = 0x0'"]
                   + ([f"[WARNING] [root] [threading:run:910] Serial_485: got {{'#msgid': 7, '#msg': {a!r}}}"]
                      if a else [])
                   + [f'[INFO] [root] [reactor:_check_timers:168] cmd[{cmd}] get response or timeout']
                   + ([f'[INFO] [root] [belt_mdl:send_data:592] cmd_485_send_data_with_response params: '
                       f'{" ".join(hex(b) for b in a)}'] if a else []))

    def say(*texts):
        log.extend(f'[INFO] [root] [gcode:respond_info:453] {t}' for t in texts)
        record.extend({'output': f'// {t}'} for t in texts)

    def info(address, place, reading, name):
        exchange(address, 0, reply=b'\x01\x02\x03\x04')
        exchange(address, 2, b'\x03', b'\x03' + be(place, 1000000, 1100000))
        exchange(address, 6, reply=be(reading))
        say('ACK_mdl_info', f'current_place:{place}', 'slope:0.0002', f'adc_num:{reading}', f'MDL_NAME: {name}')

    info(0x21, 1000, info_word, 'mdlx')
    exchange(0x21, 6, reply=be(info_word))
    say(f'adc_num:{info_word}', 'times:1')
    for units, reading in ((4, word), (3, word + 196)):
        exchange(0x21, 8, b'\x01' + be(units))
        exchange(0x21, 6, reply=be(reading))
        say(f'move_num:{units}', f'adc_num:{reading}', 'times:2')
    for data in (shake, 1):
        exchange(0x81, 5, bytes([data]))
        say(f"data_send:b'\\x81\\x04\\x00\\x05\\x0{data}' recv_result:None")
    log.append('[INFO] [root] [force_move:cmd_FORCE_MOVE:126] FORCE_MOVE stepper_x distance=-200.000 velocity=60.000')
    exchange(0x21, 4, b'\x03' + be(1007, 1000000, 1100000))
    say('flash_data:b\'\\x03\'', 'MDL_NAME: mdlx' if names > 1 else 'MDL_NAME: other')
    info(0x22, 1200, y_word, 'mdly')
    for _ in range(4):
        exchange(0x22, 6, reply=be(y_word))
        say(f'adc_num:{y_word}')
    exchange(0x22, 4, b'\x03' + be(1200, 1000000, 1100000))
    say('MDL_NAME: mdly')
    record.append({'method': 'gcode/script', 'params': {'script': 'BELT_MDL_INFO MDL_NAME=mdlx'}})
    info(0x21, 1007, word + 196, 'mdlx' if names > 2 else 'other')
    info(0x22, 1200, y_word, 'mdly')
    (copy / 'rs485.bin').write_bytes(b''.join(sent))
    (copy / 'rs485.rx').write_bytes(b'belt_mdl start!\n' + b''.join(got))
    (copy / 'klippy.log').write_text('\n'.join(log) + '\n')
    (copy / 'userland/gcode.jsonl').write_text(''.join(json.dumps(e) + '\n' for e in record))
    if off:
        (copy / 'belt_scenarios.txt').write_text('belt21 belt_21_low\nbelt22 belt_22_high\n')
    return copy


def before_off(copy):
    return subprocess.run([sys.executable, DIFF, '--before-off', str(copy)], capture_output=True, text=True)


FILES = ('rs485.bin', 'rs485.rx', 'klippy.log', 'userland/gcode.jsonl')


def differing(a, b):
    return [f for f in FILES if not filecmp.cmp(a / f, b / f, shallow=False)]


failed = 0


def check(name, ok, detail):
    global failed
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}: {detail}')


with tempfile.TemporaryDirectory() as tmp:
    base = write_copy(tmp, 'base')
    sizes = {f: len((base / f).read_bytes()) for f in FILES}
    done = before_off(base)
    # 9 mdlx frames each way after BELT_MDL_INFO's reading (5 in BELT_MDL_SET, write_flash, the page read back); the
    # rx's 16 banner bytes are frames() of one byte; 5 log lines per exchange and 13 belt_mdl lines in the windows
    check('removed', done.returncode == 0 and 'rs485.bin: 16 frames kept' in done.stdout
          and 'rs485.rx: 30 frames kept' in done.stdout
          and 'klippy.log 58 lines removed, the record 13 outputs removed' in done.stdout, done.stdout.strip())
    for name, args, want in [
        ("mdlx's off-target readings and the page they wrote", {'word': 980300}, []),
        ("mdly's readings", {'y_word': 1015001}, ['rs485.rx', 'klippy.log', 'userland/gcode.jsonl']),
        ("the shake's MOTOR_CONTROL", {'shake': 3}, ['rs485.bin', 'klippy.log', 'userland/gcode.jsonl']),
        ("mdlx's first reading, BELT_MDL_INFO's, outside the windows", {'info_word': 980001},
         ['rs485.rx', 'klippy.log', 'userland/gcode.jsonl']),
    ]:
        other = write_copy(tmp, name.replace(' ', '_').replace("'", ''), **args)
        before_off(other)
        got = differing(base, other)
        check(f'{name} changed: {"identical" if not want else "still differ"} after --before-off', got == want,
              f'differing {got}')
    inband = write_copy(tmp, 'in_band', off=False)
    reference = write_copy(tmp, 'in_band_reference', off=False)
    done = before_off(inband)
    check('in band: nothing removed', done.returncode == 0 and not differing(inband, reference), done.stdout.strip())
    for names in (1, 2):
        done = before_off(write_copy(tmp, f'names_{names}', names=names))
        check(f'{names} MDL_NAME: mdlx line(s): exit 2', done.returncode == 2 and 'not the windows' in done.stderr,
              done.stderr.strip())
sys.exit(failed > 0)
