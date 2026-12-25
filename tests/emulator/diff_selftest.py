"""Self-test for diff.py on synthetic runs: each case states the exit status and report it must give.

usage: python3 tests/emulator/diff_selftest.py
"""
import hashlib, importlib.util, json, subprocess, sys, tempfile
from pathlib import Path

DIFF = Path(__file__).with_name('diff.py')
STOCK = [
    '[INFO] 2026-10-01 18:26:12,133 [root] [serial_485:load_config_prefix:3] serial_485: self.name: serial485',
    '[INFO] 2026-10-01 18:26:13,329 [root] [klippy:_connect:199] Serial_485:  Starting serial connect',
    '[INFO] 2026-10-01 18:26:13,381 [root] [threading:run:910] Serial_485: nice process failed',
    '[WARNING] 2026-10-01 18:26:13,409 [root] [klippy:_connect:258] failed to obtain consumable type',
    '[INFO] 2026-10-01 18:26:13,545 [root] [gcode:request_restart:572] Exiting (print time 0.250s)',
]
OURS_CONNECT = STOCK[1].replace('[klippy:_connect:199]', '[serial_485_wrapper:_connect:61]')
OURS_THREAD = STOCK[2].replace('[threading:run:910]', '[serial_485_wrapper:_bg_thread:42]')
SAME_TEXT = STOCK[2].replace('[threading:run:910]', '[reactor:_check_timers:168]')
ROLLOVER = ['[Level None] 2026-10-02 00:00:00,009 [None] [:None:0] ===== Config file =====', '[force_move]',
            '=======================', "Git version: '09faed31-dirty'",
            '=============== Log rollover at Fri Oct  2 00:00:00 2026 ===============']
SAVED = ("[INFO] 2026-10-02 04:40:48,312 [root] [configfile:cmd_CXSAVE_CONFIG:536] SAVE_CONFIG to "
         "'/mnt/UDISK//printer_data/config/printer.cfg' (backup in '/mnt/UDISK//printer_data/config/printer-{}.cfg')")


def untimed(line):
    level, _, _, rest = line.split(' ', 3)
    return f'{level} {rest}'


CASES = [
    # (name, run a's log, run b's log, flags, exit status, lines the report must contain)
    ('identical', STOCK, STOCK, ['--mask-caller'], 0, ['caller-only klippy.log: 0']),
    ('caller-only change', STOCK, [STOCK[0], OURS_CONNECT, *STOCK[2:]], ['--mask-caller'], 0,
     ['caller-only klippy.log: 1', '  a=[klippy:_connect:199] b=[serial_485_wrapper:_connect:61]: ']),
    ('caller-only change without the mask', STOCK, [STOCK[0], OURS_CONNECT, *STOCK[2:]], [], 1, []),
    ('message change under the mask', STOCK, [*STOCK[:3], STOCK[3].replace('type', 'kind'), STOCK[4]],
     ['--mask-caller'], 1, []),
    ('caller and message change on one line', STOCK, [STOCK[0], OURS_CONNECT.replace('Starting', 'Begin'), *STOCK[2:]],
     ['--mask-caller'], 1, []),
    ('thread line moved and own caller', STOCK, [STOCK[0], STOCK[1], *STOCK[3:], OURS_THREAD], ['--mask-caller'], 0,
     ['caller-only klippy.log: 1', 'moved to the background set without a background-thread caller: 1',
      f'  b: {untimed(OURS_THREAD)}']),
    ('line only in one run', STOCK, [*STOCK, STOCK[4]], ['--mask-caller'], 1, []),
    ('main line sharing a thread line text, moved in position', [*STOCK, SAME_TEXT], [STOCK[0], SAME_TEXT, *STOCK[1:]],
     ['--mask-caller'], 0, ['moved to the background set without a background-thread caller: 2',
                            f'  a: {untimed(SAME_TEXT)}', f'  b: {untimed(SAME_TEXT)}']),
    ('rollover record across midnight', STOCK, [*STOCK[:2], *ROLLOVER, *STOCK[2:]], [], 0, ['same klippy.log']),
    ('line after a rollover record', STOCK, [*STOCK[:2], *ROLLOVER, STOCK[0], *STOCK[2:]], [], 1,
     ['+' + untimed(STOCK[0])]),
    ('SAVE_CONFIG backup named at another wall clock', [*STOCK[:2], SAVED.format('20261002_044048'), *STOCK[2:]],
     [*STOCK[:2], SAVED.format('20261003_091502'), *STOCK[2:]], [], 0, ['same klippy.log']),
    ('SAVE_CONFIG to another file', [*STOCK[:2], SAVED.format('20261002_044048'), *STOCK[2:]],
     [*STOCK[:2], SAVED.format('20261002_044048').replace("'/mnt/UDISK//printer_data/config/printer.cfg'", "'/tmp/x.cfg'"),
      *STOCK[2:]], [], 1, []),
]


LIVE = {
    'mcu.tx': b'',
    'mcu.txt': ['config_buttons oid=13 button_count=7', 'get_clock', 'queue_digital_out oid=14 clock=12000 on_ticks=0',
                'get_clock', 'set_digital_out pin=PB9 value=0'],
    'mcu.rx.txt': ['clock clock=5', 'stats count=50 sum=1 sumsq=2', 'gpio_status oid=11 status=0',
                   'analog_in_state oid=24 next_clock=7 value=62576'],
    'rs485.bin': bytes.fromhex('f7ff04000e0189f78104000e0280'),
    'rs485.rx': bytes.fromhex('f78104000e8100'),
    'extruder.rx': bytes.fromhex('f78104000e0280f78104000e8100'),
    'klippy.log': [*STOCK[:4], '[INFO] 2026-10-01 18:26:14,000 [root] [klippy:_connect:258] data_send: x'],
}


def live(**changes):
    return {**LIVE, **changes}


RACK_SEND = '[INFO] 2026-10-01 23:46:47,160 [root] [reactor:_check_timers:168] retries = 4, cmd = 0x11 0x3 0xff 0x2'
RACK_FRAME = bytes.fromhex('f71103ff0264')
RECEIVE_CHECK = "[ERROR] 2026-10-01 23:46:30,937 [root] [__init__:logging_callback:312] b'buf_len = 0x0'"
UNHANDLED = ("[WARNING] 2026-10-02 04:50:11,512 [root] [serialhdl:handle_default:316] mcu 'nozzle_mcu': got {{{0}, "
             "'#sent_time': 41.5, '#receive_time': 41.6}}")
EARLY_STATS = UNHANDLED.format("'count': 134, 'sum': 412782, 'sumsq': 7756440, '#name': 'stats'")
EARLY_ACK = UNHANDLED.format("'oid': 4, 'err': 0, 'expar0': 0, 'expar1': 0, '#name': 'ack_prtouch'")
TRSYNC_RACE = UNHANDLED.format("'oid': 2, 'can_trigger': 0, 'trigger_reason': 1, 'clock': 0, '#name': 'trsync_state'")


def snapshot(extruder_temperature):
    return [json.dumps({'extruder': {'power': 0.0, 'target': 0.0, 'temperature': extruder_temperature},
                        'temperature_sensor mcu_temp': {'measured_max_temp': 25.02, 'measured_min_temp': 25.02,
                                                        'temperature': 25.02}})]


AUTO_CHECK = '[INFO] 2026-10-02 04:40:48,600 [root] [reactor:_check_timers:168] retries = 0, cmd = 0x1 0x3 0x0 0xa2'
BOX_SEND = '[INFO] 2026-10-02 04:40:48,610 [root] [reactor:invoke:53] data_send: 0x1 0x3 0xff 0xa'
BOX_QUEUE = '[INFO] 2026-10-02 04:40:48,611 [root] [reactor:_check_timers:168] retries = 0, cmd = 0x1 0x3 0xff 0xa'
BOX_STATE = '[INFO] 2026-10-02 04:40:48,612 [root] [reactor:invoke:53] Tn_data[T1][type]: CFS'
BOX_GOT = (r"[WARNING] 2026-10-02 04:40:48,613 [root] [threading:run:910] Serial_485: got {'#msgid': 9, '#msg': "
           r"b'\xf7\x01\t\x00\n\x00\x00\x00\x00\x0f\x00(', '#name': '#unknown'}")
BOX_REPLY = bytes.fromhex('f70103000d9e')
# a reply holding 0x27 prints double-quoted (humidity 39 %RH in a box state reply)
BOX_GOT_QUOTE = (r"[WARNING] 2026-10-02 04:40:48,613 [root] [threading:run:910] Serial_485: got {'#msgid': 9, '#msg': "
                 r'''b"\xf7\x01\t\x00\n\x19'", '#name': '#unknown'}''')


REST = b'\x00\x00\x00\x08\x00\x00'
LIS2DW_STATUS = 'lis2dw_status oid=3 clock=1762065684 query_ticks=2628 next_sequence=0 buffered=6 fifo=0 limit_count=0'


def lis2dw_data(sequence, sets, sample=REST):
    return f'lis2dw_data oid=3 sequence={sequence} data={sample * sets!r}'


def log_with(*lines):
    return [LIVE['klippy.log'][0], *lines, *LIVE['klippy.log'][1:]]


def probe_tx(steps, reads, after='queue_step oid=11 interval=30000 count=3 add=0', other=200000000, direction=1):
    """mcu.txt with one probing move of stepper oid 11; oid 12 steps after it (a dwell gap of `other` ticks)."""
    return [*LIVE['mcu.txt'], 'start_prtouch_step oid=3 aqc_tick=46875', 'set_next_step_dir oid=11 dir=0',
            'trsync_start oid=2 report_clock=670195524 report_ticks=12000000 expire_reason=2',
            'stepper_stop_on_trigger oid=11 trsync_oid=2',
            *['queue_step oid=11 interval=60000 count=10 add=0', 'trsync_set_timeout oid=2 clock=5'] * steps,
            'stop_prtouch_step oid=3', *[f'read_prtouch_step oid=3 idx={9 * i} len=9' for i in range(reads)],
            f'set_next_step_dir oid=11 dir={direction}', f'queue_step oid=12 interval={other} count=1 add=0', after]


def probe_rx(states, position=-136028, ack='ack_prtouch oid=3'):
    return [*LIVE['mcu.rx.txt'], ack, *['trsync_state oid=2 can_trigger=1 trigger_reason=0 clock=5'] * states,
            f'stepper_position oid=11 pos={position}', 'endstop_state oid=1 homing=0 next_clock=5 pin_value=0',
            'ack_prtouch oid=3', "resault_prtouch_step oid=3 buf_len=64 idx=0 len=9 ticks=b'' datas=b''",
            'gpio_status oid=11 status=1']


PROBE_RESULT_LINE = '[INFO] 2026-10-03 18:04:20,034 [root] [gcode:respond_info:453] [PROBE_STEP_INFO]step_bst_indx=28'
ZA = '[INFO] 2026-10-03 18:04:25,678 [root] [gcode:respond_info:453] za1:306.0 za2:24.07 z_max:330.07'
SWITCH = '[INFO] 2026-10-03 18:03:39,300 [root] [gcode:respond_info:453] z1 Photoelectric switch triggered'
USETIME = ('[INFO] 2026-10-03 18:03:39,310 [root] [gcode:respond_info:453] usetime:12.49 z_align_status :{}')
ZDOWN_END = '[INFO] 2026-10-03 18:03:39,320 [root] [gcode:respond_info:453] ZDOWN end'
ZDOWN = 'query_z_align oid=4 enable=1 quickSpeed=5000 slowSpeed=15000 risingDist=8000 filterCnt=10 safeDist=32000'
WINDOWS = "  mcu.txt probe windows, not compared (each probing move's samples and read-back, timed by when the host starts"
PRES_START = ('start_prtouch_pres oid=4 cfg_regs=60 acq_tick=93750 ned_tftr=5 ned_hftr=1000 ned_lftr=800 min_hold=4000 '
              'max_hold=10000 add_hold=500 lmt_dead=128')
PRES_AFTER = "transparent_send oid=1 write=b'\\xf7\\x81\\x04\\x00\\x0c\\x0b\\x95' timeout_ms=50"


def pres_reads(*ends):
    return [f'read_prtouch_pres oid=4 is_src=1 ch=0 idx={idx} len={64 - idx}' for idx in (0, 9, *ends)]


GET_STEP = '[INFO] 2026-10-03 18:04:25,673 [root] [homing:get_step:224] start_pos:{} trig_pos:None halt_step_dist:0.0025'
PREPARE = '[INFO] 2026-10-03 18:04:06,636 [root] [probe:_handle_homing_move_begin:81] [DEBUG] probe_prepare'


TOO_CLOSE = '#output Timer too close'
CONFIGURED_RX = 'config is_config=1 crc=1 is_shutdown=0 move_count=3'
TOO_CLOSE_LOG = "[INFO] 2026-10-08 12:31:02,727 [root] [serialhdl:handle_output:313] mcu 'mcu': #output: Timer too close"
CONFIGURED_LOG = "[INFO] 2026-10-08 12:31:02,728 [root] [mcu:_connect:907] Configured MCU 'mcu' (3 moves)"
CONFIG_REASON = ('MCU output while its config is sent, 10 or 4 per unscaled run and 0, 2 or 10 under the scaled clock; '
                 'mechanism not decoded')
AFTER_REASON = ('MCU output after its config is sent, both runs on the scaled clock: a timer missed in operation, '
                'compared with its presence')
UNSCALED_REASON = ("MCU output after its config is sent, a run not on the scaled clock: klippy's clock drifts against "
                   "the MCU's, and the misses come at random between runs of one setup")
SCALED = ['env -i PATH=/usr/bin LD_PRELOAD=/faketime/libfaketime.so.1 FAKETIME=+0.0x0.09 python klippy.py']
# klippy's launch line in slot 1 (stock's taskset 0x2) or a second slot (entry.sh's mask for its CPU)
SLOTTED = ('env -i PATH=/usr/bin HOME=/mnt/UDISK nice -n -10 taskset {} python /harness/launch.py klippy.py '
           '-l /mnt/UDISK/klippy.log')


def rx_with(*lines):
    return LIVE['mcu.rx.txt'][:1] + list(lines) + LIVE['mcu.rx.txt'][1:]


REST = '  mcu.txt endstop_home rest_ticks (two truncated conversions at a print time from an integer clock, within 1): '
# z_align's switches on buttons oid 13 at pos 5 and 6, sampled every 2 ms, as a run's mcu.txt has them
Z_TX = [*LIVE['mcu.txt'], 'config_z_align_add oid=4 z_indx=0 zs_pin=PB6 zd_pin=PB5 zd_up=0 zes_pin=PA15 zes_untrig=1',
        'config_z_align_add oid=4 z_indx=1 zs_pin=PB15 zd_pin=PA1 zd_up=0 zes_pin=PA8 zes_untrig=1',
        'buttons_add oid=13 pos=1 pin=PB11 pull_up=0', 'buttons_add oid=13 pos=5 pin=PA15 pull_up=0',
        'buttons_add oid=13 pos=6 pin=PA8 pull_up=0',
        'buttons_query oid=13 clock=2295600000 rest_ticks=240000 retransmit_count=50 invert=1']
Z1, Z2 = 'z1 Photoelectric switch triggered', 'z2 Photoelectric switch triggered'
SPLIT = ("  z_align switch reports one button sample apart, merged as the other run's one transition (host-phased: the "
         'crossings straddled a sample): ')
UNMERGED = '  poller buttons_state (button inputs report whenever they change): a=2 b={} SHAPES DIFFER'


def z_switches(states, lines, reports=None):
    """LIVE with mcu's z_align switches: its buttons reports, one state each (or `reports` as given), and klippy.log's
    switch lines as (ms, text)."""
    reports = reports or [f'buttons_state oid=13 ack_count={k} state={bytes([s])!r}' for k, s in enumerate(states)]
    log = log_with("MCU 'mcu' config: ADC_MAX=4095 CLOCK_FREQ=120000000 MCU=gd32f303xe",
                   *(f'[INFO] 2026-10-12 06:48:57,{ms:03d} [root] [gcode:respond_info:453] {text}'
                     for ms, text in lines))
    return live(**{'mcu.txt': Z_TX, 'mcu.rx.txt': [*LIVE['mcu.rx.txt'], *reports], 'klippy.log': log})


# both switches in one report, logged in pin order; and PA8's crossing a sample before PA15's
Z_ONE = z_switches([0x60, 0x00], [(802, Z1), (802, Z2)])
Z_SPLIT = z_switches([0x60, 0x20, 0x00], [(293, Z2), (295, Z1)])


def home(oid=9, clock=549230874, sample=1800, rest=15000):
    """LIVE with the Y fast approach's endstop_home as a cold homing sends it, a field changed."""
    return live(**{'mcu.txt': LIVE['mcu.txt'] + [f'endstop_home oid={oid} clock={clock} sample_ticks={sample} '
                                                 f'sample_count=4 rest_ticks={rest} pin_value=1 trsync_oid=10 '
                                                 f'trigger_reason=1']})


PIN_SET = ['config_digital_out oid=14 pin=PB9 value=0 default_value=0 max_duration=0',
           'config_digital_out oid=19 pin=PB6 value=0 default_value=0 max_duration=0',
           'queue_digital_out oid=19 clock=13000 on_ticks=1', 'get_clock', 'query_gpio_status oid=11 gpio_pin=PB6']
PIN_RESULT = ("[INFO] 2026-10-01 18:26:13,500 [root] [klippy:_connect:258] pin:PB6 value:1 {} result:{{'oid': 11, "
              "'status': {}, '#name': 'gpio_status', '#sent_time': 41.5, '#receive_time': 41.6}}")
PIN_RESEND = '[INFO] 2026-10-01 18:26:13,501 [root] [klippy:_connect:258] resend pin:PB6 value:1'
PIN_REASON = ("set_pin_io's read-back of the main MCU's own pins, which no board drives: it varies between two runs of "
              'one image; the sets stay compared')


def pin_set(*after_query, statuses=(1,), log=(PIN_RESULT.format('success', 1),)):
    """LIVE with set_pin_io setting PB6 and reading it back, then `after_query`, then a line both runs share."""
    return live(**{'mcu.txt': [*LIVE['mcu.txt'], *PIN_SET, *after_query, 'get_config'],
                   'mcu.rx.txt': [*LIVE['mcu.rx.txt'], *(f'gpio_status oid=11 status={s}' for s in statuses)],
                   'klippy.log': log_with(*log)})


LIVE_CASES = [
    # (name, run a's files, run b's files, exit status, lines the report must contain)
    ('live set_pin_io read-back differs', pin_set(),
     pin_set('get_clock', 'queue_digital_out oid=19 clock=14000 on_ticks=1', 'query_gpio_status oid=11 gpio_pin=PB6',
             statuses=(0, 1), log=(PIN_RESULT.format('fail', 0), PIN_RESEND, PIN_RESULT.format('resend success', 1))),
     0,
     [f'  poller set_pin_io resend ({PIN_REASON}): a=0 b=1 (reported, not compared)',
      f'  poller set_pin_io readback ({PIN_REASON}): a=1 b=3 (reported, not compared)',
      '  set_pin_io read-back lines reported, not compared: a=4 b=9', 'same mcu.txt up to the cut: 7 of 7/7 lines']),
    ('live set after a query, another pin', pin_set(), pin_set('queue_digital_out oid=14 clock=14000 on_ticks=0'), 1,
     ['+queue_digital_out oid=14']),
    ('live set of the queried pin after another line', pin_set('get_config'),
     pin_set('get_config', 'queue_digital_out oid=19 clock=14000 on_ticks=1'), 1, ['+queue_digital_out oid=19']),
    ('live set of the queried pin to another value', pin_set(),
     pin_set('queue_digital_out oid=19 clock=14000 on_ticks=0'), 1, ['+queue_digital_out oid=19']),
    ('live identical', LIVE, LIVE, 0, ['same mcu.txt up to the cut: 3 of 3/3 lines']),
    ('live poller count differs', LIVE, live(**{'mcu.txt': LIVE['mcu.txt'] + ['get_clock']}), 0,
     ['  poller get_clock (clock sync polls each MCU once a second): a=2 b=3']),
    ('live poller missing', LIVE, live(**{'mcu.rx.txt': LIVE['mcu.rx.txt'][:1] + LIVE['mcu.rx.txt'][2:]}), 1,
     ['  poller stats (MCU load report): a=1 b=0 SHAPES DIFFER']),
    ('live new poller shape', LIVE, live(**{'mcu.rx.txt': LIVE['mcu.rx.txt'][:3] + [
        'analog_in_state oid=24 next_clock=9 value=1']}), 1, ['    only b: analog_in_state oid=24 next_clock=<t> value=1']),
    ('live clock fields only', LIVE, live(**{'mcu.txt': [line.replace('12000', '99') for line in LIVE['mcu.txt']]}), 0, []),
    ('live endstop_home rest_ticks a tick apart', home(), home(rest=14999, clock=580315878), 0,
     [REST + 'a=[15000] b=[14999]']),
    ('live endstop_home rest_ticks two ticks apart', home(), home(rest=14998), 1,
     [REST + 'a=[15000] b=[14998] DIFFER']),
    ('live endstop_home oid changed', home(), home(oid=6), 1, [REST + 'a=[15000] b=[15000]']),
    ('live endstop_home sample_ticks changed', home(), home(sample=1801), 1, [REST + 'a=[15000] b=[15000]']),
    ('live endstop_home clock only, masked as every live clock', home(), home(clock=580315878), 0,
     [REST + 'a=[15000] b=[15000]']),
    ('live sequence payload change', LIVE, live(**{'mcu.txt': [line.replace('PB9', 'PB8') for line in LIVE['mcu.txt']]}), 1,
     []),
    ('live longer run', LIVE, live(**{'mcu.txt': LIVE['mcu.txt'] + ['get_config'], 'rs485.bin': LIVE['rs485.bin'] + b'\xf7'}),
     0, ['same mcu.txt up to the cut: 3 of 3/4 lines', 'same rs485.bin up to the cut: 14 of 14/15 bytes']),
    ('live rs485 byte change', LIVE, live(**{'rs485.bin': LIVE['rs485.bin'][:-1] + b'\x81'}), 1,
     ['rs485.bin differs at byte 13']),
    ('live log tail after the input ends', live(**{'klippy.log': LIVE['klippy.log'] + [STOCK[4], 'tail a']}),
     live(**{'klippy.log': LIVE['klippy.log'] + [STOCK[4], 'tail b']}), 0, []),
    ('live against batch: refused', LIVE, {'klippy.log': STOCK}, 2, ['cannot compare: ']),
    ('batch against live: refused', {'klippy.log': STOCK}, LIVE, 2, ['cannot compare: ']),
    ('rs485 collision recorded', LIVE, live(**{'rs485.collisions': ['1.000000 motor_y sent f782 while motor_x inside a frame']}),
     1, ['rs485 collision in b: 1.000000 motor_y sent f782 while motor_x inside a frame']),
    ('extruder link collision recorded', LIVE,
     live(**{'extruder.collisions': ['1.000000 mote sent f781 while nozzle_transparent inside a frame']}),
     1, ['extruder collision in b: 1.000000 mote sent f781 while nozzle_transparent inside a frame']),
    ('live rack lines interleaved differently', live(**{'klippy.log': [LIVE['klippy.log'][0], RACK_SEND, *LIVE['klippy.log'][1:]]}),
     live(**{'klippy.log': LIVE['klippy.log'] + [RACK_SEND]}), 0, ['same klippy.log filament rack up to the cut: 1 of 1/1 lines']),
    ('live rack line change', live(**{'klippy.log': LIVE['klippy.log'] + [RACK_SEND]}),
     live(**{'klippy.log': LIVE['klippy.log'] + [RACK_SEND.replace('0x3', '0x4')]}), 1, []),
    ('live receive checks by count', live(**{'klippy.log': LIVE['klippy.log'] + [RECEIVE_CHECK]}),
     live(**{'klippy.log': LIVE['klippy.log'] + [RECEIVE_CHECK, RECEIVE_CHECK.replace('0x0', '0x3')]}), 0,
     ['  poller serial_485 receive check (logs each wait for more bytes with the bytes buffered so far, so its lines '
      'follow how a reply splits across reads (notes/protocol/msgblock_485.md, Log output); replies are compared in '
      'recv_result): a=1 b=2']),
    ('live rack frames interleaved differently', live(**{'rs485.bin': RACK_FRAME + LIVE['rs485.bin']}),
     live(**{'rs485.bin': LIVE['rs485.bin'] + RACK_FRAME}), 0,
     ['same rs485.bin up to the cut: 14 of 14/14 bytes', 'same rs485.bin filament rack up to the cut: 6 of 6/6 bytes']),
    ('live rack frame change', live(**{'rs485.bin': LIVE['rs485.bin'] + RACK_FRAME}),
     live(**{'rs485.bin': LIVE['rs485.bin'] + RACK_FRAME[:-1] + b'\x65'}), 1, ['rs485.bin filament rack differs at byte 5']),
    ('live device reply change', LIVE, live(**{'rs485.rx': LIVE['rs485.rx'][:-1] + b'\x01'}), 1,
     ['rs485.rx differs at byte 6']),
    ('live extruder link change', LIVE, live(**{'extruder.rx': LIVE['extruder.rx'][:-1] + b'\x01'}), 1,
     ['extruder.rx differs at byte 13']),
    ('live early stats in one run', LIVE, live(**{'klippy.log': [LIVE['klippy.log'][0], EARLY_STATS, *LIVE['klippy.log'][1:]]}),
     0, ["  poller early stats (an MCU's periodic stats report arriving before klippy registers its handler, during "
         "identify): a=0 b=1 (reported, not compared)"]),
    ('live other unhandled message in one run', LIVE,
     live(**{'klippy.log': [LIVE['klippy.log'][0], EARLY_ACK, *LIVE['klippy.log'][1:]]}), 1, []),
    ('live trsync stop race lines at other places and counts', live(**{'klippy.log': log_with(TRSYNC_RACE)}),
     live(**{'klippy.log': LIVE['klippy.log'] + [TRSYNC_RACE, TRSYNC_RACE]}), 0,
     ['  klippy.log trsync_state replies after stop() dropped their handler, not compared (host and link timing, '
      'mcu.py:117-123): a=1 b=2']),
    ('live trsync stop race line in one run: no tail shifted past the cut', LIVE,
     live(**{'klippy.log': log_with(TRSYNC_RACE)}), 0, ['same klippy.log up to the cut: 4 of 4/4 lines']),
    ('live trsync_state with can_trigger 1 unhandled', LIVE,
     live(**{'klippy.log': log_with(TRSYNC_RACE.replace("'can_trigger': 0", "'can_trigger': 1"))}), 1, []),
    ('live trsync_state with a clock unhandled', LIVE,
     live(**{'klippy.log': log_with(TRSYNC_RACE.replace("'clock': 0", "'clock': 1806723"))}), 1, []),
    ('live other unhandled message beside a trsync stop race line', live(**{'klippy.log': log_with(TRSYNC_RACE)}),
     live(**{'klippy.log': log_with(TRSYNC_RACE, EARLY_ACK)}), 1, []),
    ('live line removed beside a trsync stop race line', live(**{'klippy.log': log_with(TRSYNC_RACE)}),
     live(**{'klippy.log': [*log_with(TRSYNC_RACE)[:-2], log_with(TRSYNC_RACE)[-1]]}), 1, []),
    ('live ready snapshot read in one run only', live(**{'status-1-ready.json': snapshot(0.0)}),
     live(**{'status-1-ready.json': snapshot(25.09)}), 0,
     ['  status-1-ready.json: read in one run only, not compared: extruder', 'same status-1-ready.json']),
    ('live ready snapshot read in both, values differ', live(**{'status-1-ready.json': snapshot(25.06)}),
     live(**{'status-1-ready.json': snapshot(25.09)}), 1, []),
    ('live disconnect snapshot unread in one run', live(**{'status-2-disconnect.json': snapshot(0.0)}),
     live(**{'status-2-disconnect.json': snapshot(25.09)}), 1, []),
    ('live uptime high word differs', live(**{'mcu.rx.txt': rx_with('uptime high=4 clock=5')}),
     live(**{'mcu.rx.txt': rx_with('uptime high=8 clock=9')}), 0, []),
    ('live Timer too close count differs while config is sent', live(**{'mcu.rx.txt': rx_with(*[TOO_CLOSE] * 10)}),
     live(**{'mcu.rx.txt': rx_with(*[TOO_CLOSE] * 4)}), 0, [f'  poller #output Timer too close (config) ({CONFIG_REASON}): a=10 b=4']),
    ('live auto_addr and box lines in another order', live(**{'klippy.log': log_with(AUTO_CHECK, BOX_SEND)}),
     live(**{'klippy.log': log_with(BOX_SEND, AUTO_CHECK)}), 0,
     ['same klippy.log auto_addr up to the cut: 1 of 1/1 lines', 'same klippy.log box up to the cut: 1 of 1/1 lines']),
    ("live box queue worker after more of the box's lines", live(**{'klippy.log': log_with(BOX_SEND, BOX_QUEUE, BOX_STATE)}),
     live(**{'klippy.log': log_with(BOX_SEND, BOX_STATE, BOX_QUEUE)}), 0, ['same klippy.log box queue up to the cut: 1 of 1/1 lines']),
    ('live box reply byte change', live(**{'rs485.rx': LIVE['rs485.rx'] + BOX_REPLY}),
     live(**{'rs485.rx': LIVE['rs485.rx'] + BOX_REPLY[:-1] + b'\x00'}), 1, ['rs485.rx box differs at byte 5']),
    ('live background box replies, another count', live(**{'klippy.log': log_with(BOX_GOT)}),
     live(**{'klippy.log': log_with(BOX_GOT, BOX_GOT)}), 0, ['  background box: a=1 b=2']),
    ('live background box reply with a quote byte, another count', live(**{'klippy.log': log_with(BOX_GOT_QUOTE)}),
     live(**{'klippy.log': log_with(BOX_GOT_QUOTE, BOX_GOT_QUOTE)}), 0, ['  background box: a=1 b=2']),
    ('live background box reply changed', live(**{'klippy.log': log_with(BOX_GOT)}),
     live(**{'klippy.log': log_with(BOX_GOT.replace(r'\x0f', r'\x0e'))}), 1, ['  background box: a=1 b=1 LINES DIFFER']),
    ('live lis2dw blocks split and statuses placed differently',
     live(**{'nozzle_mcu.rx.txt': [lis2dw_data(0, 8), LIS2DW_STATUS, lis2dw_data(1, 8), lis2dw_data(2, 5)]}),
     live(**{'nozzle_mcu.rx.txt': [lis2dw_data(0, 8), lis2dw_data(1, 8), LIS2DW_STATUS.replace('fifo=0', 'fifo=2'),
                                   lis2dw_data(2, 6)]}), 0,
     ["  poller lis2dw_data (accelerometer blocks; their count follows when the host-paced stop reaches the MCU "
      "(lis2dw.py:228)): a=3 b=3"]),
    ('live lis2dw sample changed', live(**{'nozzle_mcu.rx.txt': [lis2dw_data(0, 8), lis2dw_data(1, 8)]}),
     live(**{'nozzle_mcu.rx.txt': [lis2dw_data(0, 8), lis2dw_data(1, 7), lis2dw_data(2, 1, b'\x00\x00\x01\x08\x00\x00')]}),
     1, ['    only b: lis2dw_data oid=3 sequence=<t> data=']),
    ('live klippy pinned by another slot\'s taskset mask', live(**{'command.txt': [SLOTTED.format('0x2')]}),
     live(**{'command.txt': [SLOTTED.format('0x4')]}), 0, ['same command.txt']),
    ('live command line differing past the taskset mask', live(**{'command.txt': [SLOTTED.format('0x2')]}),
     live(**{'command.txt': [SLOTTED.format('0x4').replace('/klippy.log', '/other.log')]}), 1,
     ['+env -i PATH=/usr/bin HOME=/mnt/UDISK nice -n <to 0> taskset <klippy CPU> python']),
    ('live Timer too close in one run only while config is sent', live(**{'mcu.rx.txt': rx_with(*[TOO_CLOSE] * 4)}), LIVE, 0,
     [f'  poller #output Timer too close (config) ({CONFIG_REASON}): a=4 b=0 (reported, not compared)']),
    ('live Timer too close in one run only after config, both scaled',
     live(**{'mcu.rx.txt': rx_with(CONFIGURED_RX, *[TOO_CLOSE] * 2), 'command.txt': SCALED}),
     live(**{'mcu.rx.txt': rx_with(CONFIGURED_RX), 'command.txt': SCALED}), 1,
     [f'  poller #output Timer too close ({AFTER_REASON}): a=2 b=0 SHAPES DIFFER']),
    ('live Timer too close in one run only after config, unscaled', live(**{'mcu.rx.txt': rx_with(CONFIGURED_RX, *[TOO_CLOSE] * 2)}),
     live(**{'mcu.rx.txt': rx_with(CONFIGURED_RX)}), 0,
     [f'  poller #output Timer too close (unscaled) ({UNSCALED_REASON}): a=2 b=0 (reported, not compared)']),
    ('live klippy.log Timer too close in one run only while config is sent',
     live(**{'klippy.log': log_with(TOO_CLOSE_LOG, CONFIGURED_LOG)}), live(**{'klippy.log': log_with(CONFIGURED_LOG)}), 0,
     [f'  poller Timer too close at config ({CONFIG_REASON}): a=1 b=0 (reported, not compared)']),
    ('live klippy.log Timer too close in one run only after config, both scaled',
     live(**{'klippy.log': log_with(CONFIGURED_LOG, TOO_CLOSE_LOG), 'command.txt': SCALED}),
     live(**{'klippy.log': log_with(CONFIGURED_LOG), 'command.txt': SCALED}), 1,
     [f'  poller Timer too close ({AFTER_REASON}): a=1 b=0 SHAPES DIFFER']),
    ('live klippy.log Timer too close in one run only after config, unscaled',
     live(**{'klippy.log': log_with(CONFIGURED_LOG, TOO_CLOSE_LOG)}), live(**{'klippy.log': log_with(CONFIGURED_LOG)}), 0,
     [f'  poller Timer too close unscaled ({UNSCALED_REASON}): a=1 b=0 (reported, not compared)']),
    ('live probe windows of other lengths, the triggered stepper stepping on otherwise',
     live(**{'mcu.txt': probe_tx(3, 2)}), live(**{'mcu.txt': probe_tx(4, 3, 'queue_step oid=11 interval=30100 count=2 add=7')}),
     0, [WINDOWS + " the move; the probe's requests and samples are left to the offline replay of the recorded streams"
         "): a=1 of 13 lines b=1 of 16 lines; the triggered steppers' later queue_step and set_next_step_dir "
         "lines: a=2 b=2"]),
    ('live triggered stepper turning otherwise after a probe window', live(**{'mcu.txt': probe_tx(3, 2)}),
     live(**{'mcu.txt': probe_tx(3, 2, direction=0)}), 0, [WINDOWS]),
    ('live untriggered stepper turning otherwise after a probe window',
     live(**{'mcu.txt': [*probe_tx(3, 2), 'set_next_step_dir oid=12 dir=1']}),
     live(**{'mcu.txt': [*probe_tx(3, 2), 'set_next_step_dir oid=12 dir=0']}), 1, [WINDOWS]),
    ('live triggered stepper stepping otherwise only before the next ZDOWN',
     live(**{'mcu.txt': [*probe_tx(3, 2), ZDOWN, 'queue_step oid=11 interval=30000 count=3 add=0']}),
     live(**{'mcu.txt': [*probe_tx(3, 2, 'queue_step oid=11 interval=30100 count=2 add=7'), ZDOWN,
                         'queue_step oid=11 interval=30000 count=3 add=0']}),
     0, [WINDOWS + " the move; the probe's requests and samples are left to the offline replay of the recorded streams"
         "): a=1 of 13 lines b=1 of 13 lines; the triggered steppers' later queue_step and set_next_step_dir "
         "lines: a=2 b=2"]),
    ('live triggered stepper stepping otherwise after the next ZDOWN',
     live(**{'mcu.txt': [*probe_tx(3, 2), ZDOWN, 'queue_step oid=11 interval=30000 count=3 add=0']}),
     live(**{'mcu.txt': [*probe_tx(3, 2), ZDOWN, 'queue_step oid=11 interval=30000 count=4 add=0']}), 1, []),
    ('live untriggered stepper after a probe window, another step count', live(**{'mcu.txt': probe_tx(3, 2)}),
     live(**{'mcu.txt': [line.replace('oid=12 interval=200000000 count=1', 'oid=12 interval=200000000 count=2')
                         for line in probe_tx(3, 2)]}), 1, []),
    ('live dwell gap of another length', live(**{'mcu.txt': probe_tx(3, 2)}),
     live(**{'mcu.txt': probe_tx(3, 2, other=210000000)}), 0,
     ['  mcu.txt dwell gaps masked (first step after a dwell, host-timed): a=1 b=1']),
    ('live step interval below the dwell threshold changed', live(**{'mcu.txt': probe_tx(3, 2, other=11999999)}),
     live(**{'mcu.txt': probe_tx(3, 2, other=11999998)}), 1, []),
    ('live pressure read-back requests chunked otherwise',
     live(**{'nozzle_mcu.txt': [PRES_START, 'stop_prtouch_pres oid=4 sta_swap=1', *pres_reads(52, 59), PRES_AFTER]}),
     live(**{'nozzle_mcu.txt': [PRES_START, 'transparent_send oid=1 write=b"" timeout_ms=50', 'stop_prtouch_pres oid=4 sta_swap=1',
                                *pres_reads(53, 60), PRES_AFTER]}), 0,
     ["  nozzle_mcu.txt probe windows, not compared", 'same nozzle_mcu.txt up to the cut: 1 of 1/1 lines']),
    ('live line after a pressure read-back changed',
     live(**{'nozzle_mcu.txt': [PRES_START, *pres_reads(52, 59), PRES_AFTER]}),
     live(**{'nozzle_mcu.txt': [PRES_START, *pres_reads(52, 59), PRES_AFTER.replace('50', '51')]}), 1, []),
    ('live probe rx window of another length and trigger step',
     live(**{'mcu.rx.txt': probe_rx(52)}), live(**{'mcu.rx.txt': probe_rx(53, -136029)}), 0,
     ['  mcu.rx.txt probe windows, not compared']),
    ('live trsync states without a probe ack before them', live(**{'mcu.rx.txt': probe_rx(2, ack='gpio_status oid=11 status=0')}),
     live(**{'mcu.rx.txt': probe_rx(3, ack='gpio_status oid=11 status=0')}), 1, []),
    ('live pressure read-back data differs',
     live(**{'nozzle_mcu.rx.txt': ['ack_prtouch oid=4', "resault_prtouch_pres oid=4 tri_chxs=1 buf_len=64 ch=0 idx=0 "
                                   "len=4 ticks=b'\\x01' datas=b'\\x02'", 'transparent_response oid=1 read=b""']}),
     live(**{'nozzle_mcu.rx.txt': ['ack_prtouch oid=4', "resault_prtouch_pres oid=4 tri_chxs=1 buf_len=64 ch=0 idx=0 "
                                   "len=4 ticks=b'\\x03' datas=b'\\x04'", 'transparent_response oid=1 read=b""']}), 0,
     ['same nozzle_mcu.rx.txt up to the cut: 2 of 2/2 lines']),
    ('live step counter polls, another count and other counters',
     live(**{'mcu.txt': [*LIVE['mcu.txt'], *['cont_prtouch_step oid=3'] * 2],
             'mcu.rx.txt': [*LIVE['mcu.rx.txt'], 'resault_prtouch_step_cnt oid=3 cnt_x=0 cnt_y=0 cnt_z=718']}),
     live(**{'mcu.txt': [*LIVE['mcu.txt'], *['cont_prtouch_step oid=3'] * 3],
             'mcu.rx.txt': [*LIVE['mcu.rx.txt'], 'resault_prtouch_step_cnt oid=3 cnt_x=0 cnt_y=0 cnt_z=0']}), 0,
     ["  poller cont_prtouch_step (probe_prepare polls the probe's step counters every 0.025 host s until they read 0 "
      '(notes/protocol/prtouch_v3_wrapper.md:233-234)): a=2 b=3']),
    ('live probe result logs differ', live(**{'klippy.log': log_with(PROBE_RESULT_LINE, ZA)}),
     live(**{'klippy.log': log_with(PROBE_RESULT_LINE.replace('28', '27'), ZA.replace('24.07 z_max:330.07', '24.0725 z_max:330.0725'))}),
     0, ['  klippy.log probe result lines, not compared (computed from the probe windows; left to the offline replay '
         'of the recorded sample streams): a=1 b=1', "  za2/z_max (the flow's result, within 0.005 mm): "
         'a=[(24.07, 330.07)] b=[(24.0725, 330.0725)]']),
    ('live za at its tolerance, two steps apart', live(**{'klippy.log': log_with(ZA)}),
     live(**{'klippy.log': log_with(ZA.replace('24.07 z_max:330.07', '24.075 z_max:330.075'))}), 0,
     ["  za2/z_max (the flow's result, within 0.005 mm): a=[(24.07, 330.07)] b=[(24.075, 330.075)]"]),
    ('live za beyond its tolerance, three steps apart', live(**{'klippy.log': log_with(ZA)}),
     live(**{'klippy.log': log_with(ZA.replace('24.07 z_max:330.07', '24.0775 z_max:330.0775'))}), 1,
     ["  za2/z_max (the flow's result, within 0.005 mm): a=[(24.07, 330.07)] b=[(24.0775, 330.0775)] DIFFER"]),
    ('live ZDOWN switch lines elsewhere in its sequence, another usetime',
     live(**{'klippy.log': log_with(SWITCH, SWITCH.replace('z1', 'z2'), USETIME, ZDOWN_END)}),
     live(**{'klippy.log': log_with(USETIME.replace('12.49', '12.59'), ZDOWN_END, SWITCH, SWITCH.replace('z1', 'z2'))}), 0,
     ['same klippy.log z_align switches', 'same klippy.log up to the cut']),
    ('live ZDOWN switch lines in another order', live(**{'klippy.log': log_with(SWITCH, SWITCH.replace('z1', 'z2'), ZDOWN_END)}),
     live(**{'klippy.log': log_with(SWITCH.replace('z1', 'z2'), SWITCH, ZDOWN_END)}), 1, []),
    ('live z_align switch reports split one button sample apart', Z_ONE, Z_SPLIT, 0,
     [SPLIT + 'a=0 b=1', 'same klippy.log z_align switches']),
    ('live z_align switch reports split in the first run', Z_SPLIT, Z_ONE, 0,
     [SPLIT + 'a=1 b=0', 'same klippy.log z_align switches']),
    ('live z_align switch reports split, PA15 first: the lines in pin order already', Z_ONE,
     z_switches([0x60, 0x40, 0x00], [(293, Z1), (295, Z2)]), 0,
     [SPLIT + 'a=0 b=1', 'same klippy.log z_align switches']),
    ('live z_align switch reports split, the lines 5 ms apart: beyond one sample', Z_ONE,
     z_switches([0x60, 0x20, 0x00], [(293, Z2), (298, Z1)]), 1, [UNMERGED.format(3)]),
    ('live z_align switch reports split to another final state', Z_ONE,
     z_switches([0x60, 0x20, 0x02], [(293, Z2), (295, Z1)]), 1, [UNMERGED.format(3)]),
    ('live buttons reports split on a pin besides the switches', z_switches([0x62, 0x40], [(802, Z1)]),
     z_switches([0x62, 0x60, 0x40], [(295, Z1)]), 1, [UNMERGED.format(3)]),
    ('live z_align switch states both in one report', Z_ONE,
     z_switches(None, [(293, Z2), (295, Z1)], ["buttons_state oid=13 ack_count=0 state=b'`'",
                                               "buttons_state oid=13 ack_count=1 state=b' \\x00'"]), 1,
     [UNMERGED.format(2)]),
    ('live trigger step logged after a probe',
     live(**{'klippy.log': log_with(GET_STEP.format(-126400), PREPARE, GET_STEP.format(-136028))}),
     live(**{'klippy.log': log_with(GET_STEP.format(-126400), PREPARE, GET_STEP.format(-136029))}), 0,
     ['same klippy.log up to the cut']),
    ('live step position logged before any probe', live(**{'klippy.log': log_with(GET_STEP.format(-126400), PREPARE)}),
     live(**{'klippy.log': log_with(GET_STEP.format(-126401), PREPARE)}), 1, []),
    ('live snapshot float noise', live(**{'status-2-disconnect.json': [json.dumps({'toolhead': {'position': [5.000000000000001]}})]}),
     live(**{'status-2-disconnect.json': [json.dumps({'toolhead': {'position': [5.0]}})]}), 0,
     ['same status-2-disconnect.json']),
    ('live snapshot position differs', live(**{'status-2-disconnect.json': [json.dumps({'toolhead': {'position': [5.0]}})]}),
     live(**{'status-2-disconnect.json': [json.dumps({'toolhead': {'position': [5.0025]}})]}), 1, []),
]


def run_diff(files_a, files_b, flags, diff=DIFF):
    with tempfile.TemporaryDirectory() as tmp:
        for name, files in (('a', files_a), ('b', files_b)):
            (Path(tmp) / name).mkdir()
            for file, content in files.items():
                path = Path(tmp) / name / file
                if isinstance(content, bytes):
                    path.write_bytes(content)
                else:
                    path.write_text('\n'.join(content) + '\n')
        done = subprocess.run([sys.executable, diff, *flags, f'{tmp}/a', f'{tmp}/b'], capture_output=True, text=True)
        return done.returncode, done.stdout


ALL = [(name, {'klippy.log': log_a}, {'klippy.log': log_b}, flags, status, expected)
       for name, log_a, log_b, flags, status, expected in CASES]
ALL += [(name, files_a, files_b, [], status, expected) for name, files_a, files_b, status, expected in LIVE_CASES]
CLIENT = '[INFO] 2026-10-03 06:32:08,034 [root] [webhooks:set_client_info:212] webhooks client 18642608: New connection'
CONNECTION = ('[INFO] 2026-10-03 06:32:08,040 [root] [webhooks:_handle_subscribe:398] subscribed to objects/query '
              'for connection id: 140112233445')
GCMD = '[INFO] 2026-10-03 10:10:38,602 [root] [gcode:<lambda>:186] gcmd = <gcode.GCodeCommand object at 0xa6f2e0>'


def api_run(fancheck, api=True, log=STOCK):
    command = f'env -i PATH=/usr/bin {"K2_BOOT_API=20 " if api else ""}nice -n -10 python /harness/launch.py klippy.py'
    return {'command.txt': [command], 'mcu.txt': ['config_buttons oid=13 button_count=7', *fancheck], 'klippy.log': log}


FAN = 'query_fancheck oid=0 which_fan=1'
SUBSCRIBED = ("[INFO] 2026-10-03 06:54:33,737 [root] [webhooks:_handle_query:592] _handle_query after complete.wait:"
              "{'eventtime': 355412.245193261, 'status': {'idle_timeout': {'state': 'Idle', 'printing_time': 3.0283}, "
              "'toolhead': {'axis_minimum': Coord(x=-6.5, y=-6.2, z=-10.0, e=0.0)}, "
              "'system_stats': {'sysload': 0.5, 'monotonic': 355412.245193261}}}")
RECLOCKED = SUBSCRIBED.replace('355412.245193261', '355540.838446548').replace('3.0283', '2.9911')
INFO = ("[INFO] 2026-10-03 06:54:32,012 [root] [webhooks:set_client_info:212] webhooks client 20406632: "
        "Client info {'program': 'c440x', 'version': ''}")
POWERON = '[INFO] 2026-10-03 06:54:31,815 [root] [reactor:invoke:53] get preloading_poweron, False'
REGISTER = ("[INFO] 2026-10-03 06:54:32,212 [root] [webhooks:_handle_rpc_registration:397] webhooks: registering remote "
            "method 'shutdown_machine' for connection id: 20406632")
LOAD_AI = ("[INFO] 2026-10-03 10:38:45,983 [root] [load_ai:cmd_LOAD_AI_SET_AI_CONTROL_PREFER:337] gcmd: "
           "{'SWITCH': '0', 'WASTE_SWITCH': '0'}")
RACK_MODIFY = '[WARNING] 2026-10-03 10:40:55,366 [root] [gcode:<lambda>:186] color_value get failed'
RACED = '  FILAMENT_RACK_MODIFY logged before LOAD_AI_SET_AI_CONTROL_PREFER: a=0 b=1'
SESSION = [*STOCK[:2], CLIENT, POWERON, INFO, REGISTER, *STOCK[2:]]
SESSION_RACED = [*STOCK[:2], CLIENT, INFO, POWERON, REGISTER, *STOCK[2:]]
ALL += [
    ('webhooks client and connection ids differ', {'klippy.log': [*STOCK[:2], CLIENT, CONNECTION, *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], CLIENT.replace('18642608', '22113344'), CONNECTION.replace('140112233445', '1401'),
                     *STOCK[2:]]}, [], 0, ['same klippy.log']),
    ('webhooks client line with another message', {'klippy.log': [*STOCK[:2], CLIENT, *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], CLIENT.replace('New connection', 'Disconnected'), *STOCK[2:]]}, [], 1, []),
    ('object repr at another address', {'klippy.log': [*STOCK[:2], GCMD, *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], GCMD.replace('0xa6f2e0', '0xa70140'), *STOCK[2:]]}, [], 0, ['same klippy.log']),
    ('object repr of another class', {'klippy.log': [*STOCK[:2], GCMD, *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], GCMD.replace('GCodeCommand', 'GCodeDispatch'), *STOCK[2:]]}, [], 1, []),
    ('API mode, one more fan poll', api_run([FAN]), api_run([FAN, FAN]), [], 0,
     ['  poller query_fancheck (fan feedback poll every 2 s through the API window): a=1 b=2', 'same mcu.txt']),
    ('API mode, fan poll with another shape', api_run([FAN]), api_run([FAN.replace('fan=1', 'fan=2')]), [], 1, []),
    ('batch -i, one more fan poll', api_run([FAN], api=False), api_run([FAN, FAN], api=False), [], 1, []),
    ('subscription reply at other clocks', {'klippy.log': [*STOCK[:2], SUBSCRIBED, *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], RECLOCKED, *STOCK[2:]]}, [], 0, ['same klippy.log']),
    ('subscription reply with another state', {'klippy.log': [*STOCK[:2], SUBSCRIBED, *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], RECLOCKED.replace("'Idle'", "'Printing'"), *STOCK[2:]]}, [], 1, []),
    ('subscription reply, nested dict before a masked key',
     {'klippy.log': [*STOCK[:2], SUBSCRIBED.replace("{'sysload'", "{'disk': {'free': 1}, 'sysload'"), *STOCK[2:]]},
     {'klippy.log': [*STOCK[:2], RECLOCKED.replace("{'sysload'", "{'disk': {'free': 1}, 'sysload'"), *STOCK[2:]]},
     [], 1, []),
    ('API mode, client info and a reactor callback in another order', api_run([FAN], log=SESSION),
     api_run([FAN], log=SESSION_RACED), [], 0, ['same klippy.log API session', 'same klippy.log']),
    ('API mode under --mask-caller, the same', api_run([FAN], log=SESSION), api_run([FAN], log=SESSION_RACED),
     ['--mask-caller'], 0, ['same klippy.log API session', 'caller-only klippy.log: 0']),
    ('API mode, an API session line changed', api_run([FAN], log=SESSION),
     api_run([FAN], log=[line.replace('shutdown_machine', 'reboot_machine') for line in SESSION_RACED]), [], 1, []),
    ('API mode, API session lines in another order', api_run([FAN], log=SESSION),
     api_run([FAN], log=[*STOCK[:2], CLIENT, POWERON, REGISTER, INFO, *STOCK[2:]]), [], 1, []),
    ('batch -i, client info and a reactor callback in another order', api_run([FAN], api=False, log=SESSION),
     api_run([FAN], api=False, log=SESSION_RACED), [], 1, []),
    ('API mode, rack modify logged before load_ai', api_run([FAN], log=[*STOCK[:2], LOAD_AI, RACK_MODIFY, *STOCK[2:]]),
     api_run([FAN], log=[*STOCK[:2], RACK_MODIFY, LOAD_AI, *STOCK[2:]]), [], 0, [RACED, 'same klippy.log']),
    ('API mode under --mask-caller, rack modify logged before load_ai',
     api_run([FAN], log=[*STOCK[:2], LOAD_AI, RACK_MODIFY, *STOCK[2:]]),
     api_run([FAN], log=[*STOCK[:2], RACK_MODIFY, LOAD_AI, *STOCK[2:]]), ['--mask-caller'], 0, [RACED]),
    ('API mode, rack modify before load_ai and a line changed',
     api_run([FAN], log=[*STOCK[:2], LOAD_AI, RACK_MODIFY, *STOCK[2:]]),
     api_run([FAN], log=[*STOCK[:2], RACK_MODIFY, LOAD_AI.replace("'SWITCH': '0'", "'SWITCH': '1'"), *STOCK[2:]]),
     [], 1, [RACED]),
    ('API mode, rack modify and load_ai apart in the other order',
     api_run([FAN], log=[*STOCK[:3], LOAD_AI, STOCK[3], RACK_MODIFY, STOCK[4]]),
     api_run([FAN], log=[*STOCK[:3], RACK_MODIFY, STOCK[3], LOAD_AI, STOCK[4]]), [], 1, []),
]
# a .py swap compares under --mask-caller: lines are still classified by their caller field
PY_LOG = [STOCK[0], OURS_CONNECT, *LIVE['klippy.log'][2:]]
ALL += [
    ('live .py swap, receive checks split differently',
     live(**{'klippy.log': [*LIVE['klippy.log'][:4], RECEIVE_CHECK, LIVE['klippy.log'][4]]}),
     live(**{'klippy.log': [*PY_LOG[:4], RECEIVE_CHECK, RECEIVE_CHECK.replace('0x0', '0x3'), PY_LOG[4]]}), ['--mask-caller'], 0,
     ['  poller serial_485 receive check (logs each wait for more bytes with the bytes buffered so far, so its lines '
      'follow how a reply splits across reads (notes/protocol/msgblock_485.md, Log output); replies are compared in '
      'recv_result): a=1 b=2', 'caller-only klippy.log: 1']),
    ('live .py swap, a message changed', LIVE, live(**{'klippy.log': [*PY_LOG[:3], PY_LOG[3].replace('type', 'kind'), PY_LOG[4]]}),
     ['--mask-caller'], 1, []),
    ('live .py swap, z_align switch reports split one button sample apart', Z_ONE, Z_SPLIT, ['--mask-caller'], 0,
     [SPLIT + 'a=0 b=1', 'same klippy.log z_align switches', 'caller-only klippy.log: 0']),
]
# (what breaks, diff.py's text, its replacement, the case that must fail under it)
MUTANTS = [('a set of another pin taken for a resend', 'pins.get(oid) == asked', 'True',
            'live set after a query, another pin'),
           ('a set after another line taken for a resend',
            '        elif not stream_poller(line):\n            asked = None\n', '',
            'live set of the queried pin after another line'),
           ('a set of another value taken for a resend', " and queued.get(oid) == args.get('on_ticks')", '',
            'live set of the queried pin to another value')]
# what diff.py's importers (filament_flow_diff.py, racing_pair.py, tests/emulator_runs/print_diff.py, the tools on them)
# read; BASE_TABLES is the sha256 of these tables without set_pin_io's read-back
IMPORTERS = "importers see diff.py's poller tables without set_pin_io's"
BASE_TABLES = 'b06c0a4819752e671b2e242b3e9d657f645c57aabc5a6240d2b961d9f51f9e1f'
PIN_IO_LINES = ['query_gpio_status oid=11 gpio_pin=PB6', 'gpio_status oid=11 status=1', 'set_pin_io resend',
                PIN_RESULT.format('success', 1), PIN_RESEND]
IMPORTER_MUTANTS = [("REPORTED takes set_pin_io's names", "REPORTED = {'early stats',",
                     "REPORTED = {'gpio_status', 'early stats',"),
                    ("stream_poller takes set_pin_io's", 'def stream_poller(line, pollers=LIVE_POLLERS):',
                     'def stream_poller(line, pollers=LIVE_POLLERS | PIN_IO_POLLERS):'),
                    ("log_poller takes set_pin_io's", 'def log_poller(line, pollers=LIVE_LOG_POLLERS):',
                     'def log_poller(line, pollers=PIN_IO_LOG_POLLERS | LIVE_LOG_POLLERS):')]


def judged(files_a, files_b, flags, status, expected, diff=DIFF):
    """(whether the case holds, diff.py's exit, the wanted lines its report lacks)."""
    code, out = run_diff(files_a, files_b, flags, diff)
    missing = [e for e in expected if not any(line.startswith(e) for line in out.splitlines())]
    return code == status and not missing, code, missing


def importer_view(diff=DIFF):
    """What an importer of the diff.py at `diff` sees unlike before: 'tables' when its poller tables changed, and each
    set_pin_io line stream_poller or log_poller takes; [] when nothing."""
    spec = importlib.util.spec_from_file_location('boot_diff', diff)
    if spec is None or spec.loader is None:
        sys.exit(f'FAIL {diff} does not load')
    boot = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(boot)
    tables = repr((sorted(boot.LIVE_POLLERS.items()), sorted(boot.LIVE_LOG_POLLERS.items()), sorted(boot.REPORTED)))
    changed = [] if hashlib.sha256(tables.encode()).hexdigest() == BASE_TABLES else ['tables']
    return changed + [line for line in PIN_IO_LINES if boot.stream_poller(line) or boot.log_poller(line)]


failed = killed = 0
for name, files_a, files_b, flags, status, expected in ALL:
    ok, code, missing = judged(files_a, files_b, flags, status, expected)
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}: exit {code} (want {status}){" missing " + repr(missing) if missing else ""}')
seen = importer_view()
failed += bool(seen)
print(f'{"FAIL" if seen else "ok  "} {IMPORTERS}{": " + repr(seen) if seen else ""}')
source = DIFF.read_text()
for rule, text, without, case in MUTANTS:
    _, files_a, files_b, flags, status, expected = next(each for each in ALL if each[0] == case)
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp) / 'diff.py').write_text(source.replace(text, without))
        held, code, _ = judged(files_a, files_b, flags, status, expected, Path(tmp) / 'diff.py')
    ok = source.count(text) == 1 and not held
    killed += ok
    print(f'{"ok  " if ok else "FAIL"} mutant {rule}: {case!r} exit {code} under it (want {status} unmutated)')
for rule, text, without in IMPORTER_MUTANTS:
    with tempfile.TemporaryDirectory() as tmp:
        (Path(tmp) / 'diff.py').write_text(source.replace(text, without))
        seen = importer_view(Path(tmp) / 'diff.py')
    ok = source.count(text) == 1 and bool(seen)
    killed += ok
    print(f'{"ok  " if ok else "FAIL"} mutant {rule}: {IMPORTERS!r} sees {seen!r} under it (want [] unmutated)')
mutants = len(MUTANTS) + len(IMPORTER_MUTANTS)
print(f'cases: {len(ALL) + 1}, failed {failed}; mutants: {mutants}, killed {killed}')
sys.exit(failed > 0 or killed < mutants)
