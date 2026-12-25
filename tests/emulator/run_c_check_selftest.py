"""Self-test for run_c_check.py on planted arm records: every case states the lines it must print and the exit, and
each mutant of run_c_check_mutants.json, a clause of the checker dropped, must fail its named case.

usage: python3 tests/emulator/run_c_check_selftest.py              (exit 0: every case passes, every mutant killed)
       python3 tests/emulator/run_c_check_selftest.py <dir> <case>  (one case on the checker in dir, as a mutant runs)
"""
import hashlib, importlib.util, json, re, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
CHECK, MUTANTS = 'run_c_check.py', HERE / 'run_c_check_mutants.json'
sys.path.insert(0, str(HERE))
from run_c_check import APP, BOOT_FRAME, FLASH_SIZE, crc8  # noqa: E402
HOST = ' as written by the host'  # FRAME's label after its bytes: the host's copy, taken before the device

# the fill bus_board.resc writes over each board's flash before the load, as the bytes after its image in a dump
FILL = bytes(int(b, 16) for b in re.findall(r'^flash FillWithRepeatingData \[(.*)\]$',
                                            (HERE / 'renode/bus_board.resc').read_text(), re.M)[0].split(', '))
LOADED = 64  # bytes from 0x3000 a planted dump holds as loaded; past them both arms' dumps are zeros

EXT = 0x2c  # mot_022's IWDG rows above mot_023's (gate_b113m's tag022 mot.map)


def iwdg_map(shift):
    return ''.join(f' .text.{name}\n'
                   f'                0x{start and start + shift:016x}        0x{size:x} ch32v30x_iwdg.o\n'
                   f'                0x{start and start + shift:016x}                {name}\n'
                   for name, start, size in (('IWDG_GetFlagStatus', 0, 0xe), ('IWDG_WriteAccessCmd', 0x11b3a, 8),
                                             ('IWDG_SetPrescaler', 0x11b42, 8), ('IWDG_SetReload', 0x11b4a, 8),
                                             ('IWDG_ReloadCounter', 0x11b52, 0xe), ('IWDG_Enable', 0x11b60, 0xe)))


MAP = iwdg_map(0)
STARTUP = [(0, 0x5555, 0x11b3e), (4, 0, 0x11b46), (8, 0xA, 0x11b4e), (0, 0xAAAA, 0x11b5c)]
STARTUP_EXT = [(o, v, pc + EXT) for o, v, pc in STARTUP]
QUIET_BOARD = {'starts': 0, 'idle': False, 'expiry': False, 'halt': False}  # a board the frame does not reach
TF = 3.25
MOTOR_BIN, MOTE_BIN = b'motor image', b'mote image'
MOTOR_SUM = hashlib.sha256(MOTOR_BIN).hexdigest()
LONGER = MOTOR_BIN + b'+12'  # an image 3 bytes longer: an odd difference puts the fill's phase to the test


def frame(addr, func, data):
    body = bytes([len(data) + 3, 0, func]) + bytes(data)
    return bytes([0xF7, addr]) + body + bytes([crc8(body)])


def loaded(image):
    """A board's first LOADED flash bytes from 0x3000 as bus_board.resc loads them: the image, then the fill, which
    repeats from the flash's offset 0."""
    return bytes(image[i] if i < len(image) else FILL[(APP + i) % len(FILL)] for i in range(LOADED))


def board(machine, start_pc=0x11b6a, starts=1, before=False, feed=False, expiry=True, halt=True, idle=True,
          startup_pc=None, writes=(), startup=STARTUP, merged=False, collapsed=False):
    """One board's lines in the shared log: its start-up writes twice, its peripheral `writes` at boot, the frame's
    end (merged: with a frame before it, an earlier frame of the 0B frame's length before them), the start (collapsed:
    its `starts` in one ' (N)' line, which Renode writes only after a plain one), expiry and halt."""
    lines = [f'iwdg: write 0x{o:02x} value 0x{v:X} at {t:.6f} s pc 0x{startup_pc or pc:x}'
             for t in (0.000224, 2.690367) for o, v, pc in startup] + list(writes)
    cccc = [f'iwdg: write 0x00 value 0xCCCC at {TF + 0.0004:.6f} s pc 0x{start_pc:x}'] * starts
    cccc = [f'{cccc[0]} ({starts})'] if collapsed else cccc
    lines += [f'usart3: IDLE after {len(BOOT_FRAME)} bytes at {TF - 1:.6f} s'] if merged else []
    lines += cccc if before else []
    lines += [f'usart3: IDLE after {len(BOOT_FRAME) * (2 if merged else 1)} bytes at {TF:.6f} s'] if idle else []
    lines += [] if before else cccc
    lines += [f'iwdg: write 0x00 value 0xAAAA at {TF + 0.0005:.6f} s pc 0x11b5c'] if feed else []
    lines += [f'iwdg: expired at {TF + 0.0015:.6f} s, started by 0xCCCC at pc 0x{start_pc:x}'] if expiry else []
    lines += ['iwdg: core halted at the reset: the bootloader is not emulated'] if halt else []
    return [f'[03:07:09.6805]  [INFO] {machine}/{line}' for line in lines]


def arm(root, name='a', kind='cold', pins=None, sent=None, received=b'', keys=None, boards=None, mote=None,
        read_after=None, copy_changed=False, at=TF + 2, given=None, ref='-', env=('K2_BOOT_485C', 'K2_BOOT_LIVE'),
        read_mid=None, klippy_log=None, images=True, flash=None, motor_bin=MOTOR_BIN, mote_frame=BOOT_FRAME,
        map_shift=None, unread=False):
    """A planted arm of mode `kind` under root/name, its records as run.sh writes them; `read_after`/`read_mid` cut the
    log read (`unread`: no read), `flash` plants a byte in a board's dump (None: no dump), `given` the mode its argument
    names; cold_ext: the frame to mote alone (`mote_frame` its link's bytes), mot_022's map unless `map_shift`."""
    ext = kind == 'cold_ext'
    run = root / name
    (run / 'images').mkdir(parents=True)
    (run / 'images' / 'motor.bin').write_bytes(motor_bin + (b'!' if copy_changed else b''))
    (run / 'images' / 'mote.bin').write_bytes(MOTE_BIN)
    sums = {'motor': hashlib.sha256(motor_bin).hexdigest(), 'mote': hashlib.sha256(MOTE_BIN).hexdigest()}
    shown = dict(sums, **(pins or {}))
    if images:
        (run / 'images.txt').write_text(''.join(
            f'{m} /far/runs/{name}/images/{"mote" if m == "mote" else "motor"}.bin '
            f'{shown["mote" if m == "mote" else "motor"]}\n' for m in ('mot81', 'mot82', 'mot83', 'mot84', 'mote')))
    (run / 'env.txt').write_text(''.join(f'{n}\n' for n in env))
    if kind == 'warm':
        (run / 'exit_code').write_text('0\n')
    if klippy_log is not None:
        (run / 'klippy.log').write_text(klippy_log)
    (run / 'rs485.bin').write_bytes((b'' if ext else BOOT_FRAME) if sent is None else sent)
    (run / 'rs485.rx').write_bytes(received)
    if ext:
        (run / 'mote_frame.bin').write_bytes(mote_frame)
    lines = []
    for m in ('mot81', 'mot82', 'mot83', 'mot84'):
        lines += board(m, **{**(QUIET_BOARD if ext else {}), **(boards or {}).get(m, {})})
    if ext:
        lines += board('mote', start_pc=0x11b6a + EXT, startup=STARTUP_EXT, **(boards or {}).get('mote', {}))
    else:
        lines += [f'[03:07:09.6805]  [INFO] mote/iwdg: write 0x{o:02x} value 0x{v:X} at 0.000224 s pc 0x{pc:x}'
                  for o, v, pc in STARTUP]
    lines += mote or []
    log = ''.join(f'{line}\n' for line in lines).encode()
    (run / 'bus.renode.log').write_bytes(log)
    stored, quiet = ('0x4286', '0x8567') if ext else ('0x8567', '0x4286')
    values = {**{m: stored for m in ('mot81', 'mot82', 'mot83', 'mot84')}, 'mote': quiet, **(keys or {})}
    size = len(log) if read_after is None else log.index(b'\n', log.index(read_after.encode())) + 1
    if read_mid is not None:
        size = log.index(read_mid.encode()) + len(read_mid)
    (run / 'boot_key.txt').write_text(''.join(f'{m} {v} {"none" if unread else size} {at:.6f}\n'
                                              for m, v in values.items()))
    for machine in values:
        planted = (flash or {}).get(machine, ())
        if planted is None:
            continue
        with open(run / f'flash_{machine}.bin', 'wb') as dump:
            dump.truncate(FLASH_SIZE)  # sparse zeros: a whole flash per board costs no disk writes
            dump.seek(APP)
            dump.write(loaded(MOTE_BIN if machine == 'mote' else motor_bin))
            if planted:
                dump.seek(planted[0])
                dump.write(bytes([planted[1]]))
    (root / f'{name}.map').write_text(iwdg_map((EXT if ext else 0) if map_shift is None else map_shift))
    return f'{name}={run},{given or kind},{sums["motor"]},{sums["mote"]},{root / f"{name}.map"},{ref}'


WARM_TRAFFIC = frame(0x81, 0x0E, [2]) + frame(0xFF, 0x06, [1, 0x10, 0x20])
ENC = '[03:07:09.6805]  [WARNING] {}/spi1.encoder: '
EEPROM_WRITE = (ENC + 'register 0x008 written with 0x0C', ENC + 'EEPROM program')
FEED = '[03:07:09.6805]  [INFO] {}/iwdg: write 0x00 value 0xAAAA at 2.700000 s pc 0x11b5c'  # a feed before Tf


def wrote(machine, lines):
    """A board setting that plants `lines` (each with a {} for the machine) as its peripheral writes."""
    return {machine: {'writes': [line.format(machine) for line in lines]}}


POLL = bytes.fromhex('f7fe0500a1fefef8')  # auto_addr's poll to FE as the arms' rs485.bin carry it
BUS_STOCK, BUS_OURS = WARM_TRAFFIC + POLL + BOOT_FRAME, WARM_TRAFFIC + POLL * 3 + BOOT_FRAME
SHARED = len(WARM_TRAFFIC) + len(POLL)  # the last frame start the two share before their first difference


def sha(data):
    return hashlib.sha256(data).hexdigest()


def bus(ours, received=b''):
    """Beside runs s, sending BUS_STOCK, and o, sending `ours` and receiving `received`."""
    return {'beside': {'stock': {'sent': BUS_STOCK}, 'ours': {'sent': ours, 'received': received}}}
CASES = {
    # name: (arm settings, lines that must be printed, exit)
    'pass_cold': ({}, ['FRAME a ' + BOOT_FRAME.hex() + HOST + ' PASS', 'STORE a mot84 0x20001ec0 0x8567 PASS',
                       'RESET a mot81 PASS', 'QUIET a mote PASS', 'IMAGE a mote'], 0),
    'pass_warm': ({'kind': 'warm', 'sent': WARM_TRAFFIC + BOOT_FRAME, 'received': frame(0x81, 0x0E, [2, 0x85])},
                  ['FRAME a ' + BOOT_FRAME.hex() + HOST + ' PASS', 'STORE a mot81 0x20001ec0 0x8567 PASS',
                   'RESET a mot84 PASS', '!QUIET'], 0),
    'image_pin': ({'pins': {'motor': '0' * 64}}, ['IMAGE a mot81 ' + '0' * 64 + ' FAIL'], 1),
    'image_copy': ({'copy_changed': True}, ['IMAGE a mot83 ', ' FAIL  (pin '], 1),
    'frame_crc': ({'kind': 'warm', 'sent': WARM_TRAFFIC + BOOT_FRAME[:-1] + bytes([BOOT_FRAME[-1] ^ 1])},
                  [' PASS', 'FRAME a ', 'RESET a mot81 UNDECIDED  (FRAME failed)', 'STORE a mot82 0x20001ec0 0x8567 '
                   'UNDECIDED'], 1),
    'frame_cold_extra': ({'sent': frame(0x81, 0x0E, [2]) + BOOT_FRAME},
                         ['FRAME a ' + BOOT_FRAME.hex() + HOST + ' FAIL'], 1),
    'frame_warm_0b': ({'kind': 'warm', 'sent': frame(0x82, 0x0B, [0]) + BOOT_FRAME}, ['another frame with func 0B'], 1),
    'store_default': ({'keys': {'mot82': '0x4286'}}, ['STORE a mot82 0x20001ec0 0x4286 FAIL'], 1),
    'store_no_expiry': ({'boards': {'mot83': {'expiry': False, 'halt': False}}},
                        ['STORE a mot83 0x20001ec0 0x8567 UNDECIDED  (no expiry by the read)'], 1),
    'store_cold_rx': ({'received': b'\x00'}, ['STORE a mot81 0x20001ec0 0x8567 UNDECIDED  (rs485.rx is not empty)'], 1),
    'store_warm_06': ({'kind': 'warm', 'sent': frame(0x81, 0x06, [1, 1, 0x67, 0x85]) + BOOT_FRAME},
                      ['STORE a mot84 0x20001ec0 0x8567 UNDECIDED  (a func 06 frame holds'], 1),
    'store_warm_07_rx': ({'kind': 'warm', 'received': frame(0x83, 0x07, [5, 0x85, 0x67]),
                          'sent': WARM_TRAFFIC + BOOT_FRAME}, ['UNDECIDED  (a func 07 frame holds'], 1),
    'reset_before_tf': ({'boards': {'mot81': {'before': True}}}, ['RESET a mot81 FAIL  (0xCCCC before Tf)'], 1),
    'reset_two': ({'boards': {'mot82': {'starts': 2}}}, ['RESET a mot82 FAIL  (two or more 0xCCCC after Tf)'], 1),
    'reset_two_repeat': ({'boards': {'mot82': {'starts': 2, 'collapsed': True}}},
                         ['RESET a mot82 FAIL  (two or more 0xCCCC after Tf)', 'RESET a mot81 PASS'], 1),
    'reset_repeat_bound': ({'boards': wrote('mot83', [FEED + ' (10001)'])},
                           ['ARM a UNDECIDED  (records refused: a repeat count 10001 over'], 1),
    'reset_wrapper_pc': ({'boards': {'mot83': {'start_pc': 0x5506}}}, ['RESET a mot83 FAIL  (0xCCCC from pc 0x5506'], 1),
    'reset_row_end': ({'boards': {'mot84': {'start_pc': 0x11b6e}}}, ['RESET a mot84 FAIL  (0xCCCC from pc 0x11b6e'], 1),
    'reset_reload_pc': ({'boards': {'mot84': {'start_pc': 0x11b5c}}}, ['RESET a mot84 FAIL  (0xCCCC from pc 0x11b5c'], 1),
    'reset_feed': ({'boards': {'mot81': {'feed': True}}}, ['RESET a mot81 FAIL  (0xAAAA after the start)'], 1),
    'reset_no_halt': ({'boards': {'mot82': {'halt': False}}}, ['RESET a mot82 FAIL  (an expiry with no halt'], 1),
    'reset_none_past_w': ({'boards': {'mot83': {'starts': 0, 'expiry': False, 'halt': False}}},
                          ['RESET a mot83 FAIL  (no 0xCCCC at 2.000000 s past Tf)'], 1),
    'reset_none_under_w': ({'at': TF + 0.05, 'boards': {'mot83': {'starts': 0, 'expiry': False, 'halt': False}}},
                           ['RESET a mot83 UNDECIDED  (no 0xCCCC, the read under W past Tf)'], 1),
    'reset_no_tf': ({'boards': {'mot84': {'idle': False}}}, ['RESET a mot84 UNDECIDED  (no frame end (Tf)'], 1),
    'reset_tf_merged': ({'boards': {'mot82': {'merged': True}}},
                        ['RESET a mot82 UNDECIDED  (the last IDLE after 14 bytes', 'RESET a mot81 PASS',
                         'FRAME a ' + BOOT_FRAME.hex() + HOST
                         + ' UNDECIDED  (not shown delivered: no frame end (Tf) on mot82)'], 1),
    'reset_startup_outside': ({'boards': {'mot81': {'startup_pc': 0x5506}}},
                              ['RESET a mot81 UNDECIDED  (a start-up write outside the IWDG rows'], 1),
    'reset_no_expiry': ({'boards': {'mot84': {'expiry': False, 'halt': False}}},
                        ['RESET a mot84 UNDECIDED  (one 0xCCCC and no expiry by the read)'], 1),
    'log_cut': ({'read_after': 'mot84/iwdg: write 0x00 value 0xCCCC'},
                ['RESET a mot84 UNDECIDED  (one 0xCCCC and no expiry by the read)', 'RESET a mot83 PASS',
                               'STORE a mot84 0x20001ec0 0x8567 UNDECIDED  (no expiry by the read)'], 1),
    'log_cut_mid_line': ({'read_mid': 'mot84/iwdg: core halted at the reset'},
                         ['RESET a mot84 FAIL  (an expiry with no halt', 'RESET a mot83 PASS'], 1),
    'quiet_started': ({'mote': ['[03:07:09.6805]  [INFO] mote/iwdg: write 0x00 value 0xCCCC at 3.3 s pc 0x11b6a']},
                      ['QUIET a mote FAIL'], 1),
    'quiet_default': ({'keys': {'mote': '0x8567'}}, ['QUIET a mote FAIL  (boot_key 0x8567'], 1),
    'pass_cold_ext': ({'kind': 'cold_ext'},
                      ['FRAME a ' + BOOT_FRAME.hex() + HOST + ' PASS', 'STORE a mote 0x20001ec0 0x8567 PASS',
                       'RESET a mote PASS', 'QUIET a mot81 PASS', 'QUIET a mot84 PASS', '!STORE a mot81',
                       '!QUIET a mote'], 0),
    'ext_frame': ({'kind': 'cold_ext', 'mote_frame': BOOT_FRAME[:-1]},
                  ['FRAME a ' + BOOT_FRAME[:-1].hex() + HOST + ' FAIL  (mote_frame.bin is not',
                   'RESET a mote UNDECIDED  (FRAME failed)'], 1),
    'ext_unread': ({'kind': 'cold_ext', 'unread': True},
                   ['FRAME a ' + BOOT_FRAME.hex() + HOST + ' UNDECIDED  (not shown delivered: no read of mote)',
                    'RESET a mote UNDECIDED  (no read)'], 1),
    'ext_not_delivered': ({'kind': 'cold_ext', 'boards': {'mote': {'idle': False}}},
                          ['FRAME a ' + BOOT_FRAME.hex() + HOST + ' UNDECIDED  (not shown delivered: no frame end '
                           '(Tf) on mote)', 'RESET a mote UNDECIDED  (no frame end (Tf) in the log)'], 1),
    'ext_bus_sent': ({'kind': 'cold_ext', 'sent': POLL}, ['FAIL  (the bus carried bytes in a cold_ext arm)'], 1),
    'ext_bus_received': ({'kind': 'cold_ext', 'received': b'\x00'},
                         ['FAIL  (the bus carried bytes in a cold_ext arm)'], 1),
    'ext_quiet_started': ({'kind': 'cold_ext', 'boards': {'mot82': {'starts': 1}}},
                          ['QUIET a mot82 FAIL', 'QUIET a mot81 PASS'], 1),
    'ext_quiet_key': ({'kind': 'cold_ext', 'keys': {'mot83': '0x8567'}}, ['QUIET a mot83 FAIL  (boot_key 0x8567'], 1),
    'ext_store_default': ({'kind': 'cold_ext', 'keys': {'mote': '0x4286'}}, ['STORE a mote 0x20001ec0 0x4286 FAIL'], 1),
    'ext_map_023': ({'kind': 'cold_ext', 'map_shift': 0},
                    ['RESET a mote UNDECIDED  (a start-up write outside the IWDG rows'], 1),
    'ext_given_warm_records': ({'kind': 'warm', 'sent': WARM_TRAFFIC + BOOT_FRAME, 'given': 'cold_ext'},
                               ['ARM a UNDECIDED  (records refused:', 'a cold_ext arm with'], 1),
    'writes_equal': ({'boards': wrote('mot81', EEPROM_WRITE), 'reference': {'boards': wrote('mot81', EEPROM_WRITE)}},
                     ['WRITES a mot81 11 against r 11 PASS', 'WRITES a mote 4 against r 4 PASS',
                      'FLASH a mot81 against r PASS', 'FLASH a mote against r PASS'], 0),
    'flash_differ': ({'flash': {'mot83': (0x77000, 0x5A)}, 'reference': {}},
                     ['FLASH a mot83 against r FAIL  (0x77000: 5a against 00)', 'FLASH a mot84 against r PASS'], 1),
    'flash_boot_region': ({'flash': {'mote': (0x100, 0x5A)}, 'reference': {}},
                          ['FLASH a mote against r FAIL  (0x100: 5a against 00)'], 1),
    'flash_in_image': ({'flash': {'mot81': (APP + 5, 0x5A)}, 'reference': {}},
                       [f"FLASH a mot81 against r FAIL  (a 0x{APP + 5:x}: 5a against its load's {MOTOR_BIN[5]:02x})",
                        'FLASH a mot82 against r PASS'], 1),
    'flash_ref_image': ({'reference': {'flash': {'mot82': (APP, 0x5A)}}},
                        [f"FLASH a mot82 against r FAIL  (r 0x{APP:x}: 5a against its load's {MOTOR_BIN[0]:02x})"], 1),
    'flash_image_last': ({'flash': {'mot84': (APP + len(MOTOR_BIN) - 1, 0x5A)}, 'reference': {}},
                         [f'FLASH a mot84 against r FAIL  (a 0x{APP + len(MOTOR_BIN) - 1:x}: 5a against its '
                          f"load's {MOTOR_BIN[-1]:02x})"], 1),
    'flash_image_end': ({'flash': {'mot84': (APP + len(MOTOR_BIN), 0x5A)}, 'reference': {}},
                        [f'FLASH a mot84 against r FAIL  (0x{APP + len(MOTOR_BIN):x}: 5a against '
                         f'{loaded(MOTOR_BIN)[len(MOTOR_BIN)]:02x})'], 1),
    'flash_two_lengths': ({'motor_bin': LONGER, 'reference': {}},
                          ['FLASH a mot81 against r PASS', 'FLASH a mot84 against r PASS'], 0),
    'flash_short_fill': ({'motor_bin': LONGER, 'reference': {'flash': {'mot83': (APP + len(MOTOR_BIN) + 1, 0x5A)}}},
                         [f'FLASH a mot83 against r FAIL  (r 0x{APP + len(MOTOR_BIN) + 1:x}: 5a against its '
                          f"load's {loaded(MOTOR_BIN)[len(MOTOR_BIN) + 1]:02x})"], 1),
    'flash_past_longer': ({'motor_bin': LONGER, 'reference': {'flash': {'mot83': (APP + len(LONGER), 0x5A)}}},
                          [f'FLASH a mot83 against r FAIL  (0x{APP + len(LONGER):x}: '
                           f'{loaded(LONGER)[len(LONGER)]:02x} against 5a)'], 1),
    'flash_missing': ({'flash': {'mot82': None}, 'reference': {}},
                      ['FLASH a mot82 against r UNDECIDED  (records refused:', 'FLASH a mot81 against r PASS'], 1),
    'flash_long': ({'flash': {'mot84': (FLASH_SIZE, 1)}, 'reference': {}},
                   ['FLASH a mot84 against r UNDECIDED  (records refused: a flash_mot84.bin is not'], 1),
    'writes_differ': ({'boards': wrote('mot83', EEPROM_WRITE), 'reference': {}},
                      ['WRITES a mot83 11 against r 9 FAIL  (write 9:', 'WRITES a mot81 9 against r 9 PASS'], 1),
    'writes_other_value': ({'boards': wrote('mot82', [ENC + 'register 0x008 written with 0x0D']),
                            'reference': {'boards': wrote('mot82', [ENC + 'register 0x008 written with 0x0C'])}},
                           ['WRITES a mot82 10 against r 10 FAIL'], 1),
    'writes_repeat': ({'boards': wrote('mot84', [ENC + 'EEPROM program (2)']),
                       'reference': {'boards': wrote('mot84', [ENC + 'EEPROM program'] * 2)}},
                      ['WRITES a mot84 11 against r 11 PASS'], 0),
    'writes_flash': ({'mote': ['[03:07:09.6805]  [WARNING] mote/flashInterface: flash operation not modelled '
                               '(FLASH_CTLR 0x4)'], 'reference': {}}, ['WRITES a mote 5 against r 4 FAIL'], 1),
    'writes_iwdg_value': ({'boards': {'mot81': {'startup': [*STARTUP[:2], (8, 0xB, 0x11b4e), STARTUP[3]]}},
                           'reference': {}}, ['WRITES a mot81 9 against r 9 FAIL  (write 3:'], 1),
    'writes_iwdg_repeat': ({'boards': wrote('mot84', [FEED + ' (2)']),
                            'reference': {'boards': wrote('mot84', [FEED] * 2)}},
                           ['WRITES a mot84 11 against r 11 PASS', 'RESET a mot84 PASS'], 0),
    # Renode 1.17's own form of a streak of three: the line plain, then the line with ' (2)'
    'writes_renode_streak': ({'boards': wrote('mot84', [FEED, FEED + ' (2)']),
                              'reference': {'boards': wrote('mot84', [FEED] * 3)}},
                             ['WRITES a mot84 12 against r 12 PASS', 'RESET a mot84 PASS'], 0),
    'writes_repeat_bound': ({'boards': wrote('mot84', [ENC + 'EEPROM program (10001)']), 'reference': {}},
                            ['WRITES a mot84 against r UNDECIDED  (records refused: a repeat count 10001 over'], 1),
    'writes_no_reference': ({'ref': 'zz'}, ['WRITES a mot81 against zz UNDECIDED  (records refused: no arm zz'], 1),
    'mode_cold_given_warm': ({'given': 'warm'}, ['ARM a UNDECIDED  (records refused:', 'a warm arm without'], 1),
    'mode_warm_given_cold': ({'kind': 'warm', 'sent': WARM_TRAFFIC + BOOT_FRAME, 'given': 'cold'},
                             ['ARM a UNDECIDED  (records refused:', 'a cold arm with'], 1),
    'usage_bare_option': ({'extra': ['--idle']}, ['usage: run_c_check.py', '!run_c_check: lines'], 2),
    # beside runs s (stock) and o (ours, changed by 'ours') under --idle or --moves, klippy runs unless bare: diff.py
    # finds the two planted runs equal, the moves tools judge them UNDECIDED
    'beside_images': ({'beside': {}}, [f'IMAGE s mot81 {MOTOR_SUM} PASS', f'IMAGE o mot84 {MOTOR_SUM} PASS',
                                       'BESIDE idle s o PASS'], 0),
    'beside_no_klippy': ({'beside': {'bare': True}},
                         ['BESIDE idle s o UNDECIDED  (no klippy exit_code or klippy.log in s, o)'], 1),
    'beside_no_exit_code': ({'beside': {'ours': {'kind': 'cold'}}},
                            ['BESIDE idle s o UNDECIDED  (no klippy exit_code or klippy.log in o)'], 1),
    'beside_no_log': ({'beside': {'ours': {'klippy_log': None}}},
                      ['BESIDE idle s o UNDECIDED  (no klippy exit_code or klippy.log in o)'], 1),
    'beside_empty_log': ({'beside': {'ours': {'klippy_log': ''}}},
                         ['BESIDE idle s o UNDECIDED  (no klippy exit_code or klippy.log in o)'], 1),
    'beside_stock_env': ({'beside': {'stock': {'images': False}}}, ['IMAGE s stock PASS'], 0),
    'beside_stock_knob': ({'beside': {'stock': {'images': False, 'env': ('K2_BOOT_LIVE', 'K2_BOOT_MOTOR_IMAGE')}}},
                          ['IMAGE s stock FAIL  (env.txt names K2_BOOT_MOTOR_IMAGE)'], 1),
    'beside_stock_rootfs': ({'beside': {'stock': {'images': False, 'env': ('K2_BOOT_LIVE', 'K2_ROOTFS')}}},
                            ['IMAGE s stock FAIL  (env.txt names K2_ROOTFS)'], 1),
    'beside_stock_pin': ({'beside': {'stock_pins': {'motor': '0' * 64}}},
                         [f'IMAGE s mot83 {MOTOR_SUM} FAIL  (pin 000'], 1),
    'beside_ours_pin': ({'beside': {'ours_pins': {'motor': '0' * 64}}},
                        [f'IMAGE o mot81 {MOTOR_SUM} FAIL  (pin 000'], 1),
    'beside_moves_pin': ({'beside': {'option': 'moves', 'ours_pins': {'motor': '0' * 64}}},
                         [f'IMAGE o mot82 {MOTOR_SUM} FAIL  (pin 000', 'BESIDE moves s o '], 1),
    # BUS per idle pair: o two polls longer than s, then the tool's frame (diff.py passes it, per source up to the cut)
    'bus_poll_tail': (bus(BUS_OURS), ['BESIDE idle s o PASS',
                                      f'BUS rs485.rx s o 0/0 B, equal 0, sha256 {sha(b"")} {sha(b"")} PASS',
                                      f'BUS rs485.bin s o {len(BUS_STOCK)}/{len(BUS_OURS)} B, equal {SHARED + 1}, polls '
                                      f'from byte {SHARED} 0/2, sha256 {sha(BUS_STOCK)} {sha(BUS_OURS)} PASS'], 0),
    'bus_rx_longer': (bus(BUS_OURS, frame(0x81, 0x0E, [2, 0x85])),
                      ['BUS rs485.rx s o 0/8 B, equal 0, ', ' FAIL  (differs at byte 0)'], 1),
    'bus_poll_byte': (bus(WARM_TRAFFIC + POLL + POLL[:-1] + bytes([POLL[-1] ^ 1]) + BOOT_FRAME),
                      [f' FAIL  (o departs at byte {SHARED + 7}: {POLL[-1] ^ 1:02x} after 0 polls)'], 1),
    'bus_after_frame': (bus(BUS_OURS + b'\0'), [f' FAIL  (o departs at byte {len(BUS_OURS)}: 00 after 2 polls)'], 1),
    'bus_frame_cut': (bus(BUS_OURS[:-1]), [f' FAIL  (o departs at byte {len(BUS_OURS) - 1}: end after 2 polls)'], 1),
    'bus_frame_crc': (bus(BUS_OURS[:-1] + bytes([BOOT_FRAME[-1] ^ 1])),
                      [f' FAIL  (o departs at byte {len(BUS_OURS) - 1}: {BOOT_FRAME[-1] ^ 1:02x} after 2 polls)'], 1),
    'bus_frame_other': (bus(BUS_OURS[:-2] + b'\1' + BUS_OURS[-1:]),
                        [f' FAIL  (o departs at byte {len(BUS_OURS) - 2}: 01 after 2 polls)'], 1),
}


DIFF_AT = 'rs485.rx differs at byte 10'
SHARED = '\n  background mcu: a=3 b=3\n  poller stats (timer): a=4 b=4'  # lines both runs print, placing nothing
# a payload shape stock's poller alone has, under a poller diff.py compares and under one it only reports
POLLER_ONLY = '\n  poller stats (timer): a=4 b=4 SHAPES DIFFER\n    only a: x'
REPORTED_ONLY = '\n  poller early stats (identify): a=1 b=0 (reported, not compared)\n    only a: x'


def hunk(ours, line, old, new):
    """diff.py's unified diff of klippy.log, stock s against `ours`, one line changed at stock line `line`."""
    return f'--- s/klippy.log\n+++ {ours}/klippy.log\n@@ -{line},2 +{line},2 @@\n same\n-{old}\n+{new}'
VERDICTS = {
    # name: (the checker's verdict function, its arguments, the word it must give)
    'idle_equal': ('idle_verdict', ((0, 'swaps a: none\nsame rs485.rx'), None), 'PASS'),
    'idle_once': ('idle_verdict', ((1, DIFF_AT), None), 'UNDECIDED'),
    'idle_repeat': ('idle_verdict', ((1, f'swaps a: none\n{DIFF_AT}'), (1, f'swaps b: none\n{DIFF_AT}')), 'FAIL'),
    'idle_elsewhere': ('idle_verdict', ((1, DIFF_AT), (1, 'rs485.rx differs at byte 12')), 'UNDECIDED'),
    'idle_only_provenance_shared': ('idle_verdict', ((1, 'swaps a: none\nx'), (1, 'swaps a: none\ny')), 'UNDECIDED'),
    'idle_same_hunk': ('idle_verdict', ((1, hunk('o', 10, 'a', 'b')), (1, hunk('o2', 10, 'a', 'b'))), 'FAIL'),
    'idle_other_hunk': ('idle_verdict', ((1, hunk('o', 10, 'a', 'b')), (1, hunk('o2', 40, 'a', 'b'))), 'UNDECIDED'),
    'idle_headers_shared': ('idle_verdict', ((1, hunk('o', 10, 'a', 'b') + SHARED),
                                             (1, hunk('o', 10, 'c', 'd') + SHARED)), 'UNDECIDED'),
    'idle_poller_shared': ('idle_verdict', ((1, hunk('o', 10, 'a', 'b') + POLLER_ONLY),
                                            (1, hunk('o', 40, 'c', 'd') + POLLER_ONLY)), 'FAIL'),
    'idle_reported_shared': ('idle_verdict', ((1, hunk('o', 10, 'a', 'b') + REPORTED_ONLY),
                                              (1, hunk('o', 40, 'c', 'd') + REPORTED_ONLY)), 'UNDECIDED'),
    'idle_tool_error': ('idle_verdict', ((2, 'cannot compare'), None), 'UNDECIDED'),
    'moves_pass': ('moves_verdict', (0, 0, 0), 'PASS'),
    'moves_race': ('moves_verdict', (1, 0, 0), 'FAIL'),
    'moves_ours_invalid': ('moves_verdict', (0, 0, 1), 'UNDECIDED'),
}


def verdict_case(checker_dir, name):
    """One verdict function of the checker in checker_dir on planted tool results; 0 when it gives the wanted word."""
    function, args, word = VERDICTS[name]
    spec = importlib.util.spec_from_file_location('checker_under_test', Path(checker_dir) / CHECK)
    if spec is None or spec.loader is None:
        print(f'FAIL {name}: {checker_dir}/{CHECK} does not load')
        return 1
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    got = getattr(module, function)(*args)
    if got[0] != word:
        print(f'FAIL {name}: {got} (want {word})')
        return 1
    print(f'ok   {name}')
    return 0


def case(checker_dir, name):
    """Run one case on the checker in checker_dir; 0 when it prints every wanted line and exits as wanted."""
    if name in VERDICTS:
        return verdict_case(checker_dir, name)
    settings, wanted, status = CASES[name]
    settings = dict(settings)
    reference, beside, extra = settings.pop('reference', None), settings.pop('beside', None), settings.pop('extra', [])
    if reference is not None:
        settings['ref'] = 'r'
    with tempfile.TemporaryDirectory() as tmp:
        specs = [arm(Path(tmp), **settings)]
        if reference is not None:
            specs.append(arm(Path(tmp), name='r', **reference))
        if beside is not None:
            kind, log = ('cold', None) if beside.get('bare') else ('warm', '[INFO] [root] Start printer\n')
            arm(Path(tmp), name='s', kind=kind, klippy_log=log, **beside.get('stock', {}))
            ours = arm(Path(tmp), name='o', **{'kind': kind, 'klippy_log': log, **beside.get('ours', {})})
            for run in 's', 'o':
                (Path(tmp) / run / 'mcu.tx').write_bytes(b'')  # live runs, diff.py's mode for run (c)'s warm arms
            sums = {'motor': ours.split(',')[2], 'mote': ours.split(',')[3]}
            pins = {side: {**sums, **beside.get(f'{side}_pins', {})} for side in ('ours', 'stock')}
            runs = f'{Path(tmp) / "s"},{Path(tmp) / "o"}' + (',0.04' if beside.get('option') == 'moves' else '')
            specs += [f'--{beside.get("option", "idle")}={runs}',
                      *(f'--{side}={pins[side]["motor"]},{pins[side]["mote"]}' for side in ('ours', 'stock'))]
        result = subprocess.run([sys.executable, str(Path(checker_dir) / CHECK), *specs, *extra], capture_output=True,
                                text=True, timeout=60, stdin=subprocess.DEVNULL)
    out = result.stdout
    missing = [w for w in wanted if (w[1:] in out if w.startswith('!') else w not in out)]
    if missing or result.returncode != status:
        print(f'FAIL {name}: exit {result.returncode} (want {status}), missing {missing}')
        print(out + result.stderr)
        return 1
    print(f'ok   {name}')
    return 0


def kills(tmp, label, text, name):
    """Whether the checker `text` fails case `name` having run: a case on its own lines with the checker's summary
    printed, a verdict case on its own word; a checker that does not run kills nothing."""
    copy = Path(tmp) / label
    copy.mkdir()
    (copy / CHECK).write_text(text)
    result = subprocess.run([sys.executable, str(Path(__file__).resolve()), str(copy), name], capture_output=True,
                            text=True, timeout=120, stdin=subprocess.DEVNULL)
    return (result.returncode == 1 and f'FAIL {name}:' in result.stdout
            and (name in VERDICTS or 'run_c_check: lines ' in result.stdout))


def main(args):
    if len(args) == 2:
        return case(args[0], args[1])
    names = [*CASES, *VERDICTS]
    passed = {name for name in names if case(HERE, name) == 0}
    failed = len(names) - len(passed)
    mutants = json.loads(MUTANTS.read_text())
    killed = 0
    with tempfile.TemporaryDirectory() as tmp:
        text = (HERE / CHECK).read_text()
        for i, mutant in enumerate(mutants, 1):
            if text.count(mutant['old']) != 1 or mutant['case'] not in passed:
                print(f'FAIL mutant {i} ({mutant["breaks"]}): old text occurs {text.count(mutant["old"])} times '
                      f'or case {mutant["case"]} unknown')
                failed += 1
                continue
            verdict = 'killed' if kills(tmp, f'm{i}', text.replace(mutant['old'], mutant['new']),
                                        mutant['case']) else 'survived'
            killed += verdict == 'killed'
            print(f'{"ok  " if verdict == "killed" else "FAIL"} mutant {i} ({mutant["breaks"]}) by {mutant["case"]}: '
                  f'{verdict}')
        control = kills(tmp, 'control', text + '\n)\n', 'pass_cold')
        failed += control
        print(f'{"FAIL" if control else "ok  "} a checker that does not parse kills no case')
    print(f'cases: {len(names)}, failed {failed}; mutants: {len(mutants)}, killed by their case {killed}')
    return 0 if failed == 0 and killed == len(mutants) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
