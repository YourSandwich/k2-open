"""Diff two boot runs on their deterministic artifacts, wall-clock fields masked, each run's swaps.txt printed as
provenance; live runs (both with mcu.tx) as live: pollers as aggregates, sequences up to the common cut. A collision
recorded on the RS485 bus or the extruder link (*.collisions) in either run fails the comparison.
usage: diff.py [--mask-caller] <run_a> <run_b>   (exit 1 when they differ, 2 when one is batch and one live)
--mask-caller: for a run with swapped .py modules, compare klippy.log with the [module:func:line] caller field masked
(klipper/deviations.md 3) and list every line whose only difference was the caller.
"""
import ast, collections, difflib, json, re, sys
from pathlib import Path

PLAIN = ['command.txt', 'exit_code', 'mcu.txt', 'nozzle_mcu.txt', 'rpi.txt']
LOG_MASKS = [(re.compile(r'^\[(\w+)\] \S+ \S+ ', re.M), r'[\1] '),
             (re.compile(r'Start printer at .*'), 'Start printer at <wall clock>'),
             # SAVE_CONFIG's backup is named from the wall clock (configfile.py:529,536)
             (re.compile(r"(\(backup in '[^']*)-\d{8}_\d{6}(\.cfg'\))"), r'\1-<wall clock>\2'),
             # an API client's id is a CPython object address (webhooks.py:181,212,266,398)
             (re.compile(r'(webhooks client |connection id: )\d+'), r'\1<id>'),
             # an object's repr carries its CPython address (serial_485_wrapper's SERIAL_SEND_STR logs its GCodeCommand)
             (re.compile(r'( object at )0x[0-9a-f]+'), r'\1<addr>')]
STATUS_MASKS = [('idle_timeout', 'printing_time'), ('system_stats', 'monotonic')]
# an API subscription's reply status (webhooks.py:590-592), masked like the snapshots; by regex, since it holds
# namedtuple reprs (Coord(...)), each mask scoped to its object's flat dict: a key behind a nested dict stays unmasked
SUBSCRIPTION = re.compile(r'(_handle_query after complete\.wait:)(.*)$', re.M)
# API mode: each request is its own reactor callback, run when its bytes arrive (webhooks.py:236-268), so the
# session's lines interleave with reactor timers by the client's timing
API_SESSION = re.compile(r'^\[\w+\] \[root\] \[webhooks:')
THREAD_LINE = re.compile(r'^\[\w+\] \[root\] \[(threading:run|serialhdl:_bg_thread):\d+\] ')
CALLER = re.compile(r'^(\[\w+\] \[root\] )\[([^\]]*)\] ')
# a run across UTC midnight carries the log handler's rollover record (queuelogger.py:48-56): copies of the
# config, versions and MCU info written at a wall-clock moment
ROLLOVER = re.compile(r'^\[Level None\] .*?^=============== Log rollover at [^\n]*\n', re.M | re.S)

# Live mode: what follows wall time, each with its reason
LIVE_STREAMS = [f'{mcu}{part}.txt' for mcu in ('mcu', 'nozzle_mcu', 'rpi') for part in ('', '.rx')]
LIVE_STATUS_MASKS = STATUS_MASKS + [
    (mcu, 'last_stats') for mcu in ('mcu', 'mcu nozzle_mcu', 'mcu rpi')] + [  # link and load counters
    ('system_stats', 'cputime'), ('system_stats', 'memavail'), ('system_stats', 'sysload'),  # the host
    ('toolhead', 'print_time'), ('toolhead', 'estimated_print_time')]  # MCU time at the snapshot
# a sensor's fields before its first reading (temperature_sensor.py:22-24, heaters.py:44); whether the deferred
# ready snapshot comes before or after the first ADC report is processed is a wall-clock race
UNREAD = {'temperature': 0.0, 'measured_min_temp': 99999999.0, 'measured_max_temp': 0.0}
# uptime's high word is how long the MCU ran before klippy connected: harness start order and wall time; the probe's
# step counters as far as the retract has run at each poll (cont_prtouch_step below). count is the pollers' (stats,
# buttons_ack): a queue_step's step count stays compared
LIVE_FIELDS = re.compile(r'\b(clock|next_clock|count|sum|sumsq|high|cnt_x|cnt_y|cnt_z)=-?\d+')
# a move's first step after a dwell is timed from klippy's host-time estimate of the MCU clock (toolhead.py:258-265),
# so its interval from the previous step follows host time: masked from 0.1 s of MCU clock up, its other fields kept.
# In homing runs the largest motion interval is 254,272 ticks and the smallest dwell gap 90,648,111
DWELL_GAP = re.compile(r'^(queue_step oid=\d+ interval=)(\d+)')
DWELL_TICKS = 12_000_000
# endstop_home's rest_ticks is the difference of two truncated products (mcu.py:186-187, clocksync.py:147-148). A print time
# made from an integer clock puts them within float noise of an integer, so they land a tick either way: 14999 or 15000.
# Masked in the compared line, compared within REST_TOLERANCE.
REST_TICKS = re.compile(r'^(endstop_home oid=\d+ .*\brest_ticks=)(\d+)')
REST_TOLERANCE = 1
# Probing windows: the samples, the steps and the trsync traffic around a trigger, timed by when the host starts the move.
# Per stream: the line that opens one, the line it must follow, the line whose run closes it. The next moves' directions
# follow the probed heights, so queue_step and set_next_step_dir stay out until the next window or ZDOWN.
PROBE_WINDOWS = {'mcu.txt': ('start_prtouch_step', None, 'read_prtouch_step'),
                 'nozzle_mcu.txt': ('start_prtouch_pres', None, 'read_prtouch_pres'),
                 'mcu.rx.txt': ('trsync_state', 'ack_prtouch', 'resault_prtouch_step'),
                 'nozzle_mcu.rx.txt': ('resault_prtouch_pres', None, 'resault_prtouch_pres')}
# once the switches trigger, cmd_ZDOWN sets Z to a fixed height (z_align.py:241-261): later Z moves no longer depend
# on a trigger step
ZDOWN = 'query_z_align'
PROBE_WINDOW_REASON = ("each probing move's samples and read-back, timed by when the host starts the move; the probe's "
                       'requests and samples are left to the offline replay of the recorded streams')
# the probe's result logs, computed from those samples (probe:_handle_homing_move_end and their echoes); left to the
# offline replay of the recorded sample streams
PROBE_RESULT = re.compile(r'\] \[(?:PRES|STEP|PROBE)_[A-Z0-9_]+\]')
# after a probe, stepper_z stands on the trigger step: get_step (homing.py:215-226) logs it at :273, so its start_pos
# is masked from the first probe_prepare on (the windows' longer-flow limit applies); its call at :239, before any
# probe, and the line's other fields stay compared
PROBE_PREPARE = re.compile(r'\[DEBUG\] probe_prepare$')
GET_STEP = re.compile(r'\[homing:get_step:\d+\] start_pos:')
START_POS = re.compile(r'(start_pos:)-?\d+')
# the flow's result (homing.py:420, :437), compared within 0.005 mm: two steps, twice the run-to-run spread of nine
# runs (one step, 24.0225-24.025 at 885 counts per step); the probe math itself is for the offline replay to check
# exactly
ZA_LINE = re.compile(r'(\] (?:save config )?za1:\S+ za2:)(\S+)( z_max:)(\S+)$')
ZA_TOLERANCE = 0.005
# z_align's button handler logs the switches (z_align.py:67-74, :72, :74) whenever cmd_ZDOWN, which logs its host-timed
# usetime (:182-202), yields: they are compared as their own sequence
SWITCH_LINE = re.compile(r'\] z\d Photoelectric switch (?:not )?triggered$')
# The two bed switches share mcu's buttons oid, sampled every rest_ticks: crossings that straddle a sample arrive as two
# reports. Which side they fall is up to the host's timing, so a split that matches the other run's one is merged and counted.
ZES_PIN = re.compile(r'^config_z_align_add .*\bzes_pin=(\w+)')
BUTTONS_ADD = re.compile(r'^buttons_add oid=(\d+) pos=(\d+) pin=(\w+)')
BUTTONS_QUERY = re.compile(r'^buttons_query oid=(\d+) .*\brest_ticks=(\d+)')
BUTTONS_STATE = re.compile(r'^buttons_state oid=(\d+) ack_count=(\d+) state=(.*)$')
CLOCK_FREQ = re.compile(r"^MCU 'mcu' config: .*\bCLOCK_FREQ=(\d+)", re.M)
LOG_STAMP = re.compile(r'^\[\w+\] \S+ (\d\d):(\d\d):(\d\d),(\d{3}) ')
STAMP_RESOLUTION = 0.001
# MCU_trsync.stop() drops trsync_state's handler before its query (mcu.py:117-123): the reply to trdispatch's
# trsync_trigger (can_trigger 0, clock 0) lands in handle_default (serialhdl.py:315-316) when it reaches klippy in that
# gap, by host and link timing. Counted, not compared; mcu.rx.txt still carries every trsync_state.
TRSYNC_STOP_RACE = re.compile(r"\[serialhdl:handle_default:\d+\] mcu '\w+': got \{'oid': \d+, 'can_trigger': 0, "
                              r"'trigger_reason': \d+, 'clock': 0, '#name': 'trsync_state', ")
# the lis2dw stream follows the host-paced API poll and stop (lis2dw.py:74-75, :151-152, :227-228): on its lines the
# sequence numbers and FIFO levels are masked too, and a data block, whose length follows when the stop reaches the
# MCU (the last block is partial), is compared as the distinct 6-byte sample sets it carries (lis2dw.py:127-128)
LIS2DW_FIELDS = re.compile(r'\b(sequence|next_sequence|query_ticks|buffered|fifo)=-?\d+')
LIS2DW_DATA = re.compile(r'^(lis2dw_data .* data=)(b.*)$')
TIMER_TOO_CLOSE = ('MCU output after its config is sent, both runs on the scaled clock: a timer missed in operation, '
                   'compared with its presence')
# while an MCU's config is sent (before its `config is_config=1` reply, or klippy's "Configured MCU" line) its count
# follows timing, 10 or 4 per unscaled run and 0, 2 or 10 per scaled one; after it, in a pair not both on the scaled
# clock (FAKETIME in command.txt), presence follows timing too: both only reported
TIMER_TOO_CLOSE_CONFIG = ('MCU output while its config is sent, 10 or 4 per unscaled run and 0, 2 or 10 under the '
                          'scaled clock; mechanism not decoded')
TIMER_TOO_CLOSE_UNSCALED = ('MCU output after its config is sent, a run not on the scaled clock: klippy\'s clock drifts '
                            'against the MCU\'s, and the misses come at random between runs of one setup')
LIVE_POLLERS = {
    '#output Timer too close': TIMER_TOO_CLOSE,
    '#output Timer too close (config)': TIMER_TOO_CLOSE_CONFIG,
    '#output Timer too close (unscaled)': TIMER_TOO_CLOSE_UNSCALED,
    'get_clock': 'clock sync polls each MCU once a second',
    'clock': 'reply to get_clock',
    'analog_in_state': 'ADC report every sample period',
    'stats': 'MCU load report',
    'query_fancheck': 'fan feedback poll',
    'fan_status': 'reply to query_fancheck',
    'buttons_state': 'button inputs report whenever they change',
    'buttons_ack': 'host acknowledges buttons_state',
    'query_lis2dw_status': "lis2dw.py's API poll every 0.1 host s while measuring (lis2dw.py:74-75, :151-152)",
    'lis2dw_status': 'reply to query_lis2dw_status, landing among the data blocks at host-paced points',
    'lis2dw_data': 'accelerometer blocks; their count follows when the host-paced stop reaches the MCU (lis2dw.py:228)',
    'cont_prtouch_step': "probe_prepare polls the probe's step counters every 0.025 host s until they read 0 "
                         '(notes/protocol/prtouch_v3_wrapper.md:233-234)',
    'resault_prtouch_step_cnt': 'reply to cont_prtouch_step',
}
API_POLLERS = {'query_fancheck': 'fan feedback poll every 2 s through the API window'}
INPUT_END = re.compile(r'\[gcode:request_restart:\d+\] Exiting ')
LIVE_LOG_TIMES = re.compile(r"('#(?:sent|receive)_time': )[0-9.]+|(print time )[0-9.]+|(usetime:)[0-9.]+")
LIVE_LOG_POLLERS = {  # name: (message pattern, reason)
    'Stats': (r'\] Stats ', 'statistics every second'),
    'clock sync reset': (r'\] Resetting prediction variance', 'clock sync estimate resets'),
    'dispatch loop nice': (r'\] _dispatch_loop current nice', 'logged on each reactor loop entry'),
    'not_pin trigger': (r'\] \[filament rack\] not_pin trigger', 'button input event'),
    'maintenance item': (r"maintenance_item\.json'$", 'periodic timer, its file absent on a fresh unit'),
    'serial_485 receive check': (r'\[__init__:logging_callback:\d+\] b\'', 'logs each wait for more bytes with the bytes '
                                 'buffered so far, so its lines follow how a reply splits across reads '
                                 '(notes/protocol/msgblock_485.md, Log output); replies are compared in recv_result'),
    'early stats': (r"\[serialhdl:handle_default:\d+\] mcu '[^']+': got \{.*'#name': 'stats'",
                    "an MCU's periodic stats report arriving before klippy registers its handler, during identify"),
    'Timer too close': (r"\] mcu '[^']+': #output: Timer too close$", TIMER_TOO_CLOSE),
    'Timer too close at config': (r"\] mcu '[^']+': #output: Timer too close \(config\)$", TIMER_TOO_CLOSE_CONFIG),
    'Timer too close unscaled': (r"\] mcu '[^']+': #output: Timer too close \(unscaled\)$", TIMER_TOO_CLOSE_UNSCALED),
}
# pollers whose lines carry nothing beyond their count
COUNT_ONLY = {'serial_485 receive check'}
# pollers whose presence itself follows timing (early stats: how long identify takes): reported, never compared
REPORTED = {'early stats', '#output Timer too close (config)', 'Timer too close at config',
            '#output Timer too close (unscaled)', 'Timer too close unscaled'}
SET_PIN_IO = ("set_pin_io's read-back of the main MCU's own pins, which no board drives: it varies between two runs of "
              'one image; the sets stay compared')
# live_differs' alone, reported, never compared: diff.py's importers keep the poller tables above without them
PIN_IO_POLLERS = dict.fromkeys(('query_gpio_status', 'gpio_status', 'set_pin_io resend'), SET_PIN_IO)
PIN_IO_LOG_POLLERS = {'set_pin_io readback': (r'\] (?:resend )?pin:!?P[A-Z]\d+ value:[01]\b', SET_PIN_IO)}
CONFIGURED = re.compile(r"\] Configured MCU '([^']+)'")
TOO_CLOSE = re.compile(r"\] mcu '([^']+)': #output: Timer too close$")
# serial_485's queue serves independent timers, so their order follows the timers' phases. Each one's lines and frames
# are a sequence of their own: the rack's question to 0x11, auto_addr's search (state 00, A0 to A3, 0B), and the box
# module's commands (state FF), which go out through reactor callbacks.
RACK_ADDR = 0x11
RACK_LINE = re.compile(r"\[filament rack\]|cmd = 0x11 |cmd\[0x11 |b'\\x11|\[reactor:invoke:\d+\] cmd_485_send_data_with_response timeout")
AUTO_FUNCTIONS = {0xA0, 0xA1, 0xA2, 0xA3, 0x0B}
SOURCES = [  # (name, log line pattern, frame predicate on f7 addr len status function ...)
    ('filament rack', RACK_LINE, lambda f: f[1] == RACK_ADDR),
    ('auto_addr', re.compile(r'\[auto_addr_wrapper:|cmd(?: = |\[)(?:0xfe |0x[1-4] 0x[0-9a-f]+ 0x0 )'),
     lambda f: f[1] == 0xFE or 1 <= f[1] <= 4 and f[4] in AUTO_FUNCTIONS),
    ('box queue', re.compile(r'cmd(?: = |\[)0x[1-4] 0x[0-9a-f]+ 0xff '), lambda _: False),
    ('box', re.compile(r'\[reactor:invoke:\d+\] '), lambda f: 1 <= f[1] <= 4),
]
GOT = re.compile(r"Serial_485: got \{.*'#msg': (b'(?:[^'\\]|\\.)*'|b\"(?:[^\"\\]|\\.)*\")")
# master-server queues LOAD_AI_SET_AI_CONTROL_PREFER and FILAMENT_RACK_MODIFY from two threads at the same instant
# (its log: AppPrint.c:2121, boxList.cpp:258, 0.1-0.4 ms apart), so in API mode the two commands' lines come in either
# order; next to each other, they are compared load_ai's first
LOAD_AI_LINE = re.compile(r'\[load_ai:cmd_LOAD_AI_SET_AI_CONTROL_PREFER:\d+\] ')
RACK_MODIFY_LINE = re.compile(r'\] (?:(?:color_value|material_type|vender) get failed|vender: .*, color_value: .*, '
                              r'material_type: .*)$')


def load_ai_first(entries):
    """The keys of (key, line) entries with each run of FILAMENT_RACK_MODIFY lines that directly precedes a run of
    load_ai's moved after it, and the number of runs moved; matched on the line, as the key may mask the caller."""
    entries, moved, i = list(entries), 0, 0
    while i < len(entries):
        j = i
        while j < len(entries) and RACK_MODIFY_LINE.search(entries[j][1]):
            j += 1
        k = j
        while k < len(entries) and LOAD_AI_LINE.search(entries[k][1]):
            k += 1
        if i < j < k:
            entries[i:k] = entries[j:k] + entries[i:j]
            moved += 1
            i = k
        else:
            i = j if j > i else i + 1
    return [key for key, _ in entries], moved


def read(run, name, status_masks=STATUS_MASKS, places=None):
    """places: a status snapshot's floats rounded to that many decimals."""
    path = run / name
    if not path.exists():
        return ''
    if name == 'rs485.bin':
        data = path.read_bytes()
        return '\n'.join(data[i:i + 16].hex(' ') for i in range(0, len(data), 16))
    text = path.read_text()
    if name == 'command.txt':
        text = re.sub(r'nice -n -?\d+', 'nice -n <to 0>', text)
        # the host CPU klippy is pinned to: stock's taskset 0x2, or a second slot's (options.md, "Your PC")
        text = re.sub(r'\btaskset 0x[0-9a-f]+ ', 'taskset <klippy CPU> ', text)
    elif name == 'klippy.log':
        text = ROLLOVER.sub('', text)
        for pattern, repl in LOG_MASKS:
            text = pattern.sub(repl, text)
        text = SUBSCRIPTION.sub(lambda line: line[1] + mask_subscription(line[2], status_masks), text)
    elif name.startswith('status-'):
        status = json.loads(text, parse_float=lambda value: round(float(value), places) if places else float(value))
        for obj, key in status_masks:
            if key in status.get(obj, {}):
                status[obj][key] = '<masked>'
        text = json.dumps(status, indent=1, sort_keys=True)
    return text


def mask_subscription(payload, masks):
    payload = re.sub(r"^(\{'eventtime': )[0-9.]+", r"\1'<masked>'", payload)
    for obj, key in masks:
        payload = re.sub(r"('%s': \{[^{}]*?'%s': )[^,}]+" % (obj, key), r"\1'<masked>'", payload)
    return payload


def mask_caller(line):
    return CALLER.sub(r'\1[<caller>] ', line, count=1)


def log_entries(lines, key, is_thread):
    """(compared, original) pairs of the main sequence and of the background-thread lines."""
    # background-thread lines interleave with the main thread by scheduling: compare them as a set
    main = [(key(line), line) for line in lines if not is_thread(line)]
    return main, sorted((key(line), line) for line in lines if is_thread(line))


def compare_logs(lines_a, lines_b, mask):
    if mask:
        thread_texts = {mask_caller(line) for line in lines_a + lines_b if THREAD_LINE.match(line)}
        key, is_thread = mask_caller, lambda line: mask_caller(line) in thread_texts
    else:
        key, is_thread = (lambda line: line), THREAD_LINE.match
    (main_a, threaded_a), (main_b, threaded_b) = log_entries(lines_a, key, is_thread), log_entries(lines_b, key, is_thread)
    entries_a = main_a + [('-- background threads', '')] + threaded_a
    entries_b = main_b + [('-- background threads', '')] + threaded_b
    keys_a, keys_b = [k for k, _ in entries_a], [k for k, _ in entries_b]
    matcher = difflib.SequenceMatcher(None, keys_a, keys_b, autojunk=False)
    caller_only = [(entries_a[i + n][1], entries_b[j + n][1]) for i, j, size in matcher.get_matching_blocks()
                   for n in range(size) if entries_a[i + n][1] != entries_b[j + n][1]]
    moved = [(run, line) for run, threaded in (('a', threaded_a), ('b', threaded_b))
             for _, line in threaded if not THREAD_LINE.match(line)]
    return entries_a, entries_b, caller_only, moved


def split_pollers(items, poller_of, shape, key):
    """The sequence without pollers, and per poller a count of each payload shape."""
    sequence, pollers = [], collections.defaultdict(collections.Counter)
    for item in items:
        poller = poller_of(item)
        if poller:
            pollers[poller][poller if poller in COUNT_ONLY else shape(item)] += 1
        else:
            sequence.append(key(item))
    return sequence, pollers


def compare_live(name, items_a, items_b, poller_of, shape, reasons, key=lambda item: item, whole=False,
                 reported=REPORTED):
    """Sequences up to the common cut (whole: entire); pollers by their set of payload shapes (`reported`: only
    reported), counts reported."""
    (seq_a, polls_a), (seq_b, polls_b) = (split_pollers(items, poller_of, shape, key) for items in (items_a, items_b))
    if whole:
        differs = report(name, seq_a, seq_b, f'same {name}')
    else:
        cut = min(len(seq_a), len(seq_b))
        differs = report(name, seq_a[:cut], seq_b[:cut], f'same {name} up to the cut: {cut} of {len(seq_a)}/{len(seq_b)} lines')
    for poller in sorted(set(polls_a) | set(polls_b)):
        shapes_a, shapes_b = set(polls_a[poller]), set(polls_b[poller])
        compared = poller not in reported
        print(f'  poller {poller} ({reasons[poller]}): a={sum(polls_a[poller].values())} '
              f'b={sum(polls_b[poller].values())}'
              f'{"" if shapes_a == shapes_b else " SHAPES DIFFER" if compared else " (reported, not compared)"}')
        for run, shapes in (('a', shapes_a - shapes_b), ('b', shapes_b - shapes_a)):
            for shape in sorted(shapes):
                print(f'    only {run}: {shape}')
        differs |= compared and shapes_a != shapes_b
    return differs


def frames(data):
    """RS485 traffic as frames (F7, then len + 3 bytes, notes/protocol/msgblock_485.md), stray bytes alone."""
    out, i = [], 0
    while i < len(data):
        size = data[i + 2] + 3 if data[i] == 0xF7 and i + 2 < len(data) else 1
        out.append(data[i:i + size])
        i += size
    return out


def frame_source(frame):
    return next((name for name, _, belongs in SOURCES if len(frame) > 4 and belongs(frame)), '')


def line_source(line):
    """A log line's source; a serial thread's reply line by the frame it carries."""
    got = GOT.search(line)
    if got:
        return frame_source(ast.literal_eval(got[1]))
    return next((name for name, pattern, _ in SOURCES if pattern.search(line)), '')


def bus_record(run, name, source=None):
    """A bus record's bytes; with source, only that source's frames ('' for the frames of none)."""
    path = run / name
    data = path.read_bytes() if path.exists() else b''
    return data if source is None else b''.join(f for f in frames(data) if frame_source(f) == source)


def report(name, lines_a, lines_b, same):
    diff = list(difflib.unified_diff(lines_a, lines_b, f'{a.name}/{name}', f'{b.name}/{name}', lineterm=''))
    if diff:
        print(*diff, sep='\n')
    else:
        print(same)
    return bool(diff)


def stream_poller(line, pollers=LIVE_POLLERS):
    name = line if line in pollers else line.split(' ', 1)[0]
    return name if name in pollers else None


def resends_marked(lines):
    """An MCU stream with set_pin_io's resends marked: a queue_digital_out of the pin (config_digital_out) that the
    query_gpio_status right before it asked for, pollers aside, repeating the on_ticks last queued for that oid."""
    pins, queued, asked, marked = {}, {}, None, []
    for line in lines:
        name, *fields = line.split(' ')
        args = {key: value for key, equals, value in (field.partition('=') for field in fields) if equals}
        oid = args.get('oid')
        if name == 'config_digital_out':
            pins[oid] = args.get('pin')
        elif name == 'queue_digital_out':
            resend = asked is not None and pins.get(oid) == asked and queued.get(oid) == args.get('on_ticks')
            queued[oid] = args.get('on_ticks')
            if resend:
                marked.append('set_pin_io resend')
                asked = None
                continue
        if name == 'query_gpio_status':
            asked = args.get('gpio_pin')
        elif not stream_poller(line):
            asked = None
        marked.append(line)
    return marked


def config_marked(lines, scaled):
    """An MCU stream with its Timer too close lines marked: before the `config is_config=1` reply as config time,
    after it as unscaled unless both runs are scaled."""
    end = next((i for i, line in enumerate(lines) if line.startswith('config is_config=1')), len(lines))
    after = '' if scaled else ' (unscaled)'
    return [line + (' (config)' if i < end else after) if line == '#output Timer too close' else line
            for i, line in enumerate(lines)]


def log_config_marked(entries, scaled):
    """klippy.log entries with each MCU's Timer too close lines marked, as config_marked's, its end that MCU's
    "Configured MCU" line."""
    configured, marked = set(), []
    for key, line in entries:
        if done := CONFIGURED.search(line):
            configured.add(done[1])
        elif close := TOO_CLOSE.search(line):
            line += ' (config)' if close[1] not in configured else '' if scaled else ' (unscaled)'
        marked.append((key, line))
    return marked


def scaled_pair(a, b):
    """Both runs on the scaled host clock: entry.sh puts FAKETIME in klippy's command line."""
    return all('FAKETIME=' in read(run, 'command.txt') for run in (a, b))


def log_poller(line, pollers=LIVE_LOG_POLLERS):
    return next((name for name, (pattern, _) in pollers.items() if re.search(pattern, line)), None)


def live_line(line):
    """A live stream line in its compared form: clocks and a dwell gap's interval masked, and on a lis2dw line its
    counters too and a data block as its distinct sample sets."""
    step = line.startswith('queue_step ')
    line = LIVE_FIELDS.sub(lambda field: field[0] if step and field[1] == 'count' else field[1] + '=<t>', line)
    gap = DWELL_GAP.match(line)
    if gap and int(gap[2]) >= DWELL_TICKS:
        line = gap[1] + '<dwell>' + line[gap.end():]
    if 'lis2dw' not in line.split(' ', 1)[0]:
        return line
    line = LIS2DW_FIELDS.sub(r'\1=<t>', line)
    block = LIS2DW_DATA.match(line)
    if block:
        data = ast.literal_eval(block[2])
        line = block[1] + repr(sorted({data[i:i + 6] for i in range(0, len(data), 6)}))
    return line


def rest_masked(lines):
    """The lines with endstop_home's rest_ticks masked, and those rest_ticks in order."""
    rests = [int(m[2]) for m in map(REST_TICKS.match, lines) if m]
    return [REST_TICKS.sub(r'\1<rest>', line) for line in lines], rests


def probe_windows(lines, opener, after, closer):
    """The lines outside probing windows, each window's line count, and the count of its stop-on-trigger steppers'
    queue_step and set_next_step_dir lines after it, up to the next ZDOWN; pollers pass through. A window opens at `opener` (directly after
    `after`, if given) and closes at the first line after a run of `closer` lines."""
    kept, windows, held, inside, closing, previous, stopped = [], [], 0, False, False, None, set()
    for line in lines:
        if stream_poller(line):
            kept.append(line)
            continue
        name, oid = (line.split(' ', 2) + [''])[:2]
        if closing and name != closer:
            inside = closing = False
        if not inside and name == opener and after in (None, previous):
            inside, stopped = True, set()
            windows.append(0)
        if inside:
            windows[-1] += 1
            closing = name == closer
            if name == 'stepper_stop_on_trigger':
                stopped.add(oid)
        elif name in ('queue_step', 'set_next_step_dir') and oid in stopped:
            held += 1
        else:
            kept.append(line)
            if name == ZDOWN:
                stopped = set()
        previous = name
    return kept, windows, held


def trigger_masked(log):
    """(key, line) entries with get_step's start_pos masked after the first probe_prepare."""
    probed = next((i for i, (_, line) in enumerate(log) if PROBE_PREPARE.search(line)), len(log))
    return [(START_POS.sub(r'\1<trigger>', key) if i > probed and GET_STEP.search(line) else key, line)
            for i, (key, line) in enumerate(log)]


def switch_buttons(run):
    """mcu's buttons oid holding z_align's switch pins: (oid, the pins' bits, rest_ticks in s, the reports as
    [(mcu.rx.txt index, state)], z_align's switch lines as [(s of day, text)]); None unless every report carries one
    state, numbered 0, 1, ..."""
    tx = read(run, 'mcu.txt').splitlines()
    zes = [m[1] for m in map(ZES_PIN.match, tx) if m]
    pins = collections.defaultdict(dict)
    for m in filter(None, map(BUTTONS_ADD.match, tx)):
        pins[m[1]][m[3]] = int(m[2])
    oid = next((oid for oid, held in pins.items() if zes and all(pin in held for pin in zes)), None)
    rest = next((int(m[2]) for m in map(BUTTONS_QUERY.match, tx) if m and m[1] == oid), None)
    log = (run / 'klippy.log').read_text(errors='replace') if (run / 'klippy.log').exists() else ''
    freq = CLOCK_FREQ.search(log)
    if not (oid and rest and freq):
        return None
    reports = []
    for i, line in enumerate(read(run, 'mcu.rx.txt').splitlines()):
        if (m := BUTTONS_STATE.match(line)) and m[1] == oid:
            state = ast.literal_eval(m[3])
            if len(state) != 1 or int(m[2]) != len(reports):
                return None
            reports.append((i, state[0]))
    lines = [(int(t[1]) * 3600 + int(t[2]) * 60 + int(t[3]) + int(t[4]) / 1000, line[s.start() + 2:])
             for line in log.splitlines() if (s := SWITCH_LINE.search(line)) and (t := LOG_STAMP.match(line))]
    return oid, sum(1 << pins[oid][pin] for pin in zes), rest / int(freq[1]), reports, lines


def switch_split(x, y):
    """(index of M, n) if x's switch reports split y's one transition one button sample apart, else None: x's states
    run P, M, Q where y's run P, Q, alike around them; M takes P to Q on z_align pins only, part of each step's change;
    switch lines n, n+1 (n by each run's switch-pin changes) match either way, each pair within a sample period."""
    sx, sy = [state for _, state in x[3]], [state for _, state in y[3]]
    i = next((k for k, (p, q) in enumerate(zip(sx, sy)) if p != q), None)
    if not i or len(sx) != len(sy) + 1 or sx[i + 1:] != sy[i:]:
        return None
    p, m, q = sx[i - 1], sx[i], sx[i + 1]
    if m in (p, q) or (p ^ m) & (m ^ q) or (p ^ q) & ~x[1]:
        return None
    pairs = []
    for states, lines in ((sx, x[4]), (sy, y[4])):
        changes = [bin((s ^ t) & x[1]).count('1') for s, t in zip(states, states[1:])]
        n = len(lines) - sum(changes) + sum(changes[:i - 1])
        pair = lines[n:n + 2]
        if n < 0 or len(pair) < 2 or abs(pair[1][0] - pair[0][0]) > x[2] + STAMP_RESOLUTION:
            return None
        pairs.append((n, sorted(text for _, text in pair)))
    return (i, pairs[0][0]) if pairs[0] == pairs[1] else None


def merged_reports(lines, held, split):
    """mcu.rx.txt's lines with a split's intermediate report left out and the oid's later reports numbered one lower."""
    later = {index: k for k, (index, _) in enumerate(held[3]) if k > split[0]}
    return [line.replace(f' ack_count={later[n]} ', f' ack_count={later[n] - 1} ', 1) if n in later else line
            for n, line in enumerate(lines) if n != held[3][split[0]][0]]


def live_differs(a, b, entries_a, entries_b):
    """entries: compare_logs' (compared, original) pairs; lines are classified by the original and
    compared by the compared form, which --mask-caller strips of the caller field the patterns use."""
    differs, scaled, pin_io = False, scaled_pair(a, b), [0, 0]
    stream_pollers, log_pollers = LIVE_POLLERS | PIN_IO_POLLERS, PIN_IO_LOG_POLLERS | LIVE_LOG_POLLERS
    reported = REPORTED.union(PIN_IO_POLLERS, PIN_IO_LOG_POLLERS)
    buttons = [switch_buttons(run) for run in (a, b)]
    splits = ([switch_split(*buttons), switch_split(*buttons[::-1])]
              if None not in buttons and buttons[0][:3] == buttons[1][:3] else [None, None])
    if any(splits):
        print(f"  z_align switch reports one button sample apart, merged as the other run's one transition "
              f"(host-phased: the crossings straddled a sample): a={int(bool(splits[0]))} b={int(bool(splits[1]))}")
    for name in LIVE_STREAMS:
        lines_a, lines_b = ([live_line(line) for line in (merged_reports(read(run, name).splitlines(), held, split)
                                                           if split and name == 'mcu.rx.txt' else
                                                           read(run, name).splitlines())]
                            for run, held, split in zip((a, b), buttons, splits))
        gaps = [sum('interval=<dwell>' in line for line in lines) for lines in (lines_a, lines_b)]
        if any(gaps):
            print(f'  {name} dwell gaps masked (first step after a dwell, host-timed): a={gaps[0]} b={gaps[1]}')
        if name in PROBE_WINDOWS:
            (lines_a, windows_a, held_a), (lines_b, windows_b, held_b) = (probe_windows(lines, *PROBE_WINDOWS[name])
                                                                          for lines in (lines_a, lines_b))
            if windows_a or windows_b:
                print(f'  {name} probe windows, not compared ({PROBE_WINDOW_REASON}): a={len(windows_a)} of '
                      f'{sum(windows_a)} lines b={len(windows_b)} of {sum(windows_b)} lines; the triggered steppers\' '
                      f'later queue_step and set_next_step_dir lines: a={held_a} b={held_b}')
        (lines_a, rest_a), (lines_b, rest_b) = rest_masked(lines_a), rest_masked(lines_b)
        if rest_a or rest_b:
            within = len(rest_a) == len(rest_b) and all(abs(x - y) <= REST_TOLERANCE for x, y in zip(rest_a, rest_b))
            print(f'  {name} endstop_home rest_ticks (two truncated conversions at a print time from an integer clock, '
                  f'within {REST_TOLERANCE}): a={rest_a} b={rest_b}{"" if within else " DIFFER"}')
            differs |= not within
        marked_a, marked_b = resends_marked(lines_a), resends_marked(lines_b)
        pin_io = [n + sum(bool(stream_poller(line, PIN_IO_POLLERS)) for line in marked)
                  for n, marked in zip(pin_io, (marked_a, marked_b))]
        differs |= compare_live(name, config_marked(marked_a, scaled), config_marked(marked_b, scaled),
                                lambda line: stream_poller(line, stream_pollers), lambda line: line, stream_pollers,
                                reported=reported)
    entries_a, entries_b = log_config_marked(entries_a, scaled), log_config_marked(entries_b, scaled)
    # the background set closes each log and is compared whole; the main sequence is cut
    marker = ('-- background threads', '')
    (main_a, threads_a), (main_b, threads_b) = (
        (log[:log.index(marker)], log[log.index(marker):]) for log in (entries_a, entries_b))
    # the input ends with the idle window, at a varying point of what runs alongside: cut there
    main_a, main_b = (log[:next((i for i, (_, line) in enumerate(log) if INPUT_END.search(line)), len(log))]
                      for log in (main_a, main_b))
    main_a, main_b = ([(LIVE_LOG_TIMES.sub(lambda m: (m[1] or m[2] or m[3]) + '<t>', key), line) for key, line in log]
                      for log in (main_a, main_b))
    main_a, main_b = map(trigger_masked, (main_a, main_b))
    results = [sum(bool(PROBE_RESULT.search(line)) for _, line in log) for log in (main_a, main_b)]
    if any(results):
        print(f'  klippy.log probe result lines, not compared (computed from the probe windows; left to the offline '
              f'replay of the recorded sample streams): a={results[0]} b={results[1]}')
    races = [sum(bool(TRSYNC_STOP_RACE.search(line)) for _, line in log) for log in (main_a, main_b)]
    if any(races):
        print(f'  klippy.log trsync_state replies after stop() dropped their handler, not compared (host and link '
              f'timing, mcu.py:117-123): a={races[0]} b={races[1]}')
    za_a, za_b = ([tuple(float(v) for v in za.group(2, 4)) for _, line in log if (za := ZA_LINE.search(line))]
                  for log in (main_a, main_b))
    if za_a or za_b:
        within = len(za_a) == len(za_b) and all(round(abs(x - y), 9) <= ZA_TOLERANCE for pa, pb in zip(za_a, za_b)
                                                for x, y in zip(pa, pb))
        print(f'  za2/z_max (the flow\'s result, within {ZA_TOLERANCE} mm): a={za_a} b={za_b}{"" if within else " DIFFER"}')
        differs |= not within
    switches_a, switches_b = ([key for key, line in log if SWITCH_LINE.search(line)] for log in (main_a, main_b))
    for switches, other, split in ((switches_a, switches_b, splits[0]), (switches_b, switches_a, splits[1])):
        if split and switches[split[1]:split[1] + 2] == other[split[1]:split[1] + 2][::-1]:
            switches[split[1]:split[1] + 2] = other[split[1]:split[1] + 2]
    if switches_a or switches_b:
        differs |= report('klippy.log z_align switches', switches_a, switches_b, 'same klippy.log z_align switches')
    main_a, main_b = ([(ZA_LINE.sub(r'\1<za2>\3<z_max>', key), line) for key, line in log
                       if not PROBE_RESULT.search(line) and not SWITCH_LINE.search(line)
                       and not TRSYNC_STOP_RACE.search(line)] for log in (main_a, main_b))
    pin_io = [n + sum(bool(log_poller(line, PIN_IO_LOG_POLLERS)) for _, line in log)
              for n, log in zip(pin_io, (main_a, main_b))]
    print(f'  set_pin_io read-back lines reported, not compared: a={pin_io[0]} b={pin_io[1]}')
    reasons = {name: reason for name, (_, reason) in log_pollers.items()}
    parts = [''] + [name for name, _, _ in SOURCES]
    tagged_a, tagged_b = ([(line_source(line), (key, line)) for key, line in log] for log in (main_a, main_b))
    for part in parts:
        part_a, part_b = ([entry for source, entry in tagged if source == part] for tagged in (tagged_a, tagged_b))
        differs |= compare_live(f'klippy.log {part}'.strip(), part_a, part_b,
                                lambda entry: log_poller(entry[1], log_pollers),
                                lambda entry: re.sub(r'-?\d+(\.\d+)?', 'N', entry[0]), reasons,
                                key=lambda entry: entry[0], reported=reported)
    # a source's replies, read by the serial thread, follow that source's timer: their distinct lines must match
    split_a, split_b = ({part: [key for key, line in log if line_source(line) == part] for part in parts}
                        for log in (threads_a, threads_b))
    differs |= report('klippy.log background threads', split_a[''], split_b[''], 'same klippy.log background threads')
    for part in parts[1:]:
        got_a, got_b = split_a[part], split_b[part]
        if got_a or got_b:
            print(f'  background {part}: a={len(got_a)} b={len(got_b)}{"" if set(got_a) == set(got_b) else " LINES DIFFER"}')
        differs |= set(got_a) != set(got_b)
    # each device answers its own requests, in their order: the reply records split like the requests
    records = [(f'{file} {part}'.strip(), file, part) for file in ('rs485.bin', 'rs485.rx') for part in parts]
    for name, file, source in records + [('extruder.rx', 'extruder.rx', None)]:
        rs_a, rs_b = (bus_record(run, file, source) for run in (a, b))
        cut = min(len(rs_a), len(rs_b))
        if rs_a[:cut] == rs_b[:cut]:
            print(f'same {name} up to the cut: {cut} of {len(rs_a)}/{len(rs_b)} bytes')
        else:
            differs = True
            print(f'{name} differs at byte {next(i for i in range(cut) if rs_a[i] != rs_b[i])}')
    for name in ['command.txt', 'exit_code'] + sorted({p.name for run in (a, b) for p in run.glob('status-*.json')}):
        masks = LIVE_STATUS_MASKS
        if name.endswith('-ready.json'):
            once = sorted(unread(a / name) ^ unread(b / name))
            masks = masks + [(obj, key) for obj in once for key in UNREAD]
            if once:
                print(f'  {name}: read in one run only, not compared: {", ".join(once)}')
        # a live snapshot's floats carry rounding noise from positions the probe set (5.000000000000001 against 5.0)
        differs |= report(name, read(a, name, masks, 9).splitlines(), read(b, name, masks, 9).splitlines(), f'same {name}')
    return differs


def unread(path):
    """The snapshot's sensors still at their fields' initial values."""
    status = json.loads(path.read_text()) if path.exists() else {}
    return {obj for obj, fields in status.items() if isinstance(fields, dict) and 'temperature' in fields
            and all(fields[key] == value for key, value in UNREAD.items() if key in fields)}


def main():
    global a, b  # report() names the runs
    args = sys.argv[1:]
    mask = args[0] == '--mask-caller'
    a, b = map(Path, args[1:] if mask else args)
    live = [(run / 'mcu.tx').exists() for run in (a, b)]
    if live[0] != live[1]:
        kinds = ['a live run' if is_live else 'a batch run' for is_live in live]
        print(f'cannot compare: {a} is {kinds[0]} and {b} is {kinds[1]}')
        sys.exit(2)
    entries_a, entries_b, caller_only, moved = compare_logs(read(a, 'klippy.log').splitlines(),
                                                    read(b, 'klippy.log').splitlines(), mask)
    for run in (a, b):
        # the swaps are what a comparison varies on purpose: reported, never compared
        print(f'swaps {run.name}:', read(run, 'swaps.txt').strip() or 'none')
    collided = False
    for run in (a, b):
        # overlapping transmissions would garble a real bus; the relay only interleaves them
        for record in sorted(run.glob('*.collisions')):
            for line in record.read_text().splitlines():
                collided = True
                print(f'{record.stem} collision in {run.name}: {line}')
    if live[0]:
        differs = live_differs(a, b, entries_a, entries_b)
    else:
        differs = False
        # API mode holds klippy through its window, so the fan poll runs as often as the window allows
        api = all('K2_BOOT_API=' in read(run, 'command.txt') for run in (a, b))
        names = PLAIN + ['rs485.bin', 'klippy.log'] + sorted({p.name for run in (a, b)
                                                               for p in run.glob('status-*.json')})
        for name in names:
            if name == 'klippy.log':
                session = API_SESSION.match if api else lambda _: None
                (lines_a, session_a), (lines_b, session_b) = (
                    ([key for key, line in entries if not session(line)],
                     [key for key, line in entries if session(line)])
                    for entries in (entries_a, entries_b))
                if api:
                    differs |= report('klippy.log API session', session_a, session_b, 'same klippy.log API session')
                    (lines_a, moved_a), (lines_b, moved_b) = (
                        load_ai_first((key, line) for key, line in entries if not session(line)) for entries in (entries_a, entries_b))
                    print(f'  FILAMENT_RACK_MODIFY logged before LOAD_AI_SET_AI_CONTROL_PREFER: a={moved_a} '
                          f'b={moved_b}')
            else:
                lines_a, lines_b = read(a, name).splitlines(), read(b, name).splitlines()
            if api and name in ('mcu.txt', 'nozzle_mcu.txt', 'rpi.txt'):
                differs |= compare_live(name, lines_a, lines_b, lambda line: line.split(' ', 1)[0] if line.startswith(
                    'query_fancheck ') else None, lambda line: line, API_POLLERS, whole=True)
            else:
                differs |= report(name, lines_a, lines_b, f'same {name}')
    if mask:
        print(f'caller-only klippy.log: {len(caller_only)}')
        for line_a, line_b in caller_only:
            print(f'  a=[{CALLER.match(line_a)[2]}] b=[{CALLER.match(line_b)[2]}]: {mask_caller(line_a)}')
        print(f'moved to the background set without a background-thread caller: {len(moved)}')
        for run, line in moved:
            print(f'  {run}: {line}')
    sys.exit(differs or collided)


if __name__ == '__main__':
    main()
