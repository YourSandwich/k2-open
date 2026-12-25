"""Self-test for print_diff.py on synthetic runs shaped like a print's: klippy.log's markers, the record's outputs, the
four MCU streams' probing windows (three before the mesh's end, one after), the box and motor boards' frames on rs485
and the extruder link's, before and after the leveling. A run that lines up: each part's copy holds its stream's lines
between its edges, the record cut at a repeated text's right occurrence; the leveling's copy holds the MCU streams up to
the third window's end, rs485's records up to the first box or motor frame after the leveling and the extruder link's up
to the first transparent_send after it, and the run's start; leveling_diff.without_taken, heating.mask and g5_diff.copy
each drop or mask exactly their lines, which the ledger counts per step and file. counted() on a mask equal to another
line and on a file both dropped from and masked; a frame starting inside a chunk cut there, the frame before it whole.
Exit 2, the stream named, where a marker is missing, extra or out of order, a stream's windows do not count klippy.log's
probe_prepare lines, the record lacks an output, the box or motor frames or the transparent_sends are not their logs'
sequence, or a record is not its relay log's bytes. The checks on the copies and the runs, stubbed: each tool gets the
right copies or runs, and its failure fails the verdict. The tool changes against filament_flow_diff's own comparisons:
alike runs pass, a box reply or a flush line apart fails its part alone, filament_flow_diff's tolerances taken at the
key given, here a synthetic print entry. print_key: input 'print' at the pair's mcu link and r (runs at two r refused),
so on filament_flow_diff's own tables, which hold no print entry, every part's N2 and N3 fail naming it and every other
check is made; main likewise, naming the key, its open line naming what is missing.

usage: python3 tests/emulator_runs/print_diff_selftest.py
"""
import contextlib, io, json, subprocess, sys, tempfile
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parent))
import print_diff
from print_check import CUT_OK, FLUSHES, REGIONAL
from print_diff import PARTS, RECORD

TOOL = Path(__file__).with_name('print_diff.py')
LOG = '[INFO] 2026-11-07 00:00:00,000 [root] '
ZA = 'za1:306.0 za2:24.0225 z_max:330.0225'
# cmd_G28's Z homing state lines: the cold G28 takes ZDOWN, a G28 Z after it homes plainly, or takes ZDOWN again after a
# ZDOWN_SWITCH ENABLE=1; and klippy.log's config dump with the two Z endstop pins they are read with
COLD, HOMED, SWITCHED = (f'is_already_zodwn:{done} zdown_switch_enable:{flag}' for done, flag in
                         (('False', 0), ('True', 0), ('True', 1)))
DUMP = ['[z_align]', 'endstop_pin_z = PA15, PA8', '']
OFFSET = 'temp_pos:1.5'
BOX = (b'\x01\x04\x00\x10\x04', b'\x01\x03\x00\x10')  # a box request and its reply, each less f7 and the CRC
MOTOR = (b'\x81\x04\x00\x0c\x01', b'\x81\x03\x00\x0c')  # the x board's
WRITE = b'\xf7\xff\x04\x00\x0e\x01\x89'  # a transparent_send to the extruder board, split in two chunks on the link
CFG = ('[stepper_x]\nstep_pin: PE2\nmicrosteps: 16\nrotation_distance: 40\nendstop_pin: PB11\n\n'
       '[stepper_y]\nstep_pin: PE5\nmicrosteps: 16\nrotation_distance: 40\nendstop_pin: PB12\n\n'
       '[stepper_z]\nstep_pin: PB6\n\n[stepper_z1]\nstep_pin: PB15\n\n'
       '[extruder]\nstep_pin: nozzle_mcu:PB5\nheater_pin: nozzle_mcu:PB8\nsensor_pin: nozzle_mcu:PA0\n\n'
       '[heater_bed]\nheater_pin: PC8\nsensor_pin: PC4\n')
# per stream its lines as (written, in the leveling's final copy, the masking step it took): None where a step drops
# the line
CONFIG = {'mcu.txt': ['config_stepper oid=5 step_pin=PE2 dir_pin=PE1', 'config_stepper oid=8 step_pin=PE5 dir_pin=PE4',
                      'config_stepper oid=11 step_pin=PB6 dir_pin=PB7',
                      'config_stepper oid=12 step_pin=PB15 dir_pin=PB14',
                      'config_digital_out oid=7 pin=PC8 value=0', 'config_digital_out oid=9 pin=PA2 value=0',
                      'config_analog_in oid=8 pin=PC4', 'finalize_config crc=1',
                      'buttons_add oid=13 pos=0 pin=PB11 pull_up=0', 'buttons_add oid=13 pos=1 pin=PB12 pull_up=0'],
          'nozzle_mcu.txt': ['config_stepper oid=5 step_pin=PB5 dir_pin=PB4',
                             'config_digital_out oid=3 pin=PB8 value=0', 'config_analog_in oid=4 pin=PA0',
                             'finalize_config crc=2'],
          'mcu.rx.txt': [], 'nozzle_mcu.rx.txt': []}
HOME = {'mcu.txt': [('stepper_get_position oid=5', None, 'g5_diff.copy'),
                    ('stepper_get_position oid=8', None, 'g5_diff.copy'),
                    ('queue_step oid=11 interval=100 count=7 add=0',) * 2 + (None,)],  # Z homing, before the cut
        'nozzle_mcu.txt': [('queue_step oid=5 interval=50 count=2 add=0',) * 2 + (None,)],  # E, before the cut
        'mcu.rx.txt': [('stepper_position oid=5 pos=100', None, 'g5_diff.copy'),
                       ('stepper_position oid=8 pos=200', None, 'g5_diff.copy'),
                       ("buttons_state oid=13 ack_count=0 state=b'\\x01'", None, 'g5_diff.copy')],
        'nozzle_mcu.rx.txt': [('resault_prtouch_apax oid=4 a=1', None, 'g5_diff.copy')]}
# a probing window per stream, each closed by a run of two closers, with the lines before and after it
WINDOW = {'mcu.txt': ['start_prtouch_step oid=1', 'queue_step oid=5 interval=100 count=2 add=0',
                      'read_prtouch_step oid=1', 'read_prtouch_step oid=1'],
          'nozzle_mcu.txt': ['start_prtouch_pres oid=2', 'read_prtouch_pres oid=2', 'read_prtouch_pres oid=2'],
          'mcu.rx.txt': ['trsync_state oid=9 can_trigger=1', 'resault_prtouch_step oid=1 a=1',
                         'resault_prtouch_step oid=1 a=2'],
          'nozzle_mcu.rx.txt': ['resault_prtouch_pres oid=2 a=1', 'resault_prtouch_pres oid=2 a=2']}
OPENING = {'mcu.rx.txt': ['ack_prtouch oid=1']}
CLOSING = {'mcu.txt': ['queue_step oid=6 interval=200 count=3 add=0'],
           'nozzle_mcu.txt': ['queue_step oid=6 interval=200 count=3 add=0'],
           'mcu.rx.txt': ['endstop_state oid=9 homing=0'], 'nozzle_mcu.rx.txt': ['endstop_state oid=2 homing=0']}
# the heat-up: the heaters' PWM dropped, their readings masked, the fan's PWM and another reading kept
HEAT = {'mcu.txt': [('queue_digital_out oid=7 clock=1 on_ticks=1', None, 'heating.mask'),
                    ('queue_digital_out oid=9 clock=1 on_ticks=1',) * 2 + (None,)],
        'nozzle_mcu.txt': [('queue_digital_out oid=3 clock=1 on_ticks=1', None, 'heating.mask')],
        'mcu.rx.txt': [('analog_in_state oid=8 next_clock=1 value=100', 'analog_in_state oid=8 next_clock=1 value=<N3>',
                        'heating.mask'), ('analog_in_state oid=10 next_clock=1 value=300',) * 2 + (None,)],
        'nozzle_mcu.rx.txt': [('analog_in_state oid=4 next_clock=1 value=200',
                               'analog_in_state oid=4 next_clock=1 value=<N3>', 'heating.mask')]}
# the print's stepping after the leveling: stepper_z up 4 and down 1, stepper_z1 up 4, the extruder 3 steps before its
# stream's first direction and then 10 forward
PRINT = {'mcu.txt': ['set_next_step_dir oid=11 dir=1', 'queue_step oid=11 interval=100 count=4 add=0',
                     'set_next_step_dir oid=11 dir=0', 'queue_step oid=11 interval=100 count=1 add=0',
                     'set_next_step_dir oid=12 dir=1', 'queue_step oid=12 interval=100 count=4 add=0'],
         'nozzle_mcu.txt': ['queue_step oid=5 interval=50 count=3 add=0', 'set_next_step_dir oid=5 dir=1',
                            'queue_step oid=5 interval=50 count=10 add=0']}
REPORT = ('E and Z after the leveling, reported only: stepper_z 2 direction runs, 4 steps dir 1, 1 dir 0; stepper_z1 1 '
          'direction runs, 4 steps dir 1, 0 dir 0; extruder 2 direction runs, 10 steps dir 1, 0 dir 0, 3 before a '
          'direction')
TAKEN = [('[z_tilt:adjust:1] Making the following Z adjustments:', 'stepper_z = 0.100000', 'stepper_z1 = -0.100000'),
         ('[bed_mesh:show:1] kept heading:', ' a kept row')]  # leveling_diff's ADJUSTING with its rows, and one kept
BASE = [('dump',), ('webhooks',), ('ask', "SDCARD_PRINT_FILE FILENAME='benchy_cut.gcode'"), ('extrude',), ('home',),
        ('heat',), ('say', COLD), ('probe',), ('say', ZA), ('send',), ('motor',), ('say', HOMED), ('probe',),
        ('say', OFFSET), ('entries',),
        ('say', REGIONAL[0]), ('probe',), ('log', REGIONAL[2]), ('print',), ('heat',), ('say', OFFSET), ('m114',),
        ('motor',), ('send',), ('poll',), ('say', CUT_OK), ('send',), ('extrude',), ('poll',), ('poll',),
        ('say', FLUSHES[0]), ('probe',), ('say', OFFSET), ('say', CUT_OK), ('say', FLUSHES[1]), ('say', CUT_OK),
        ('wait', 'complete')]
POLLS = [1, 2, 0, 0]  # the API session's lines per tool change
# the box sends' klippy.log lines per tool change, which log_groups leaves out: diff.SOURCES takes 'cmd = 0x1 0x4 0x0 '
# for auto_addr's
SENT_LINES = [1, 1, 0, 0]
STEPS = ('leveling_diff.without_taken', 'heating.mask', 'g5_diff.copy')


def frame(data):
    return (b'\xf7' + data + b'\x00').hex()


def records(run):
    """rs485.bin, rs485.rx and extruder.rx as the relays write them: their logs' chunks, klippy's and the others'."""
    for name, log, mine in (('rs485.bin', 'rs485.log', lambda party: party == 'klippy'),
                            ('rs485.rx', 'rs485.log', lambda party: party != 'klippy'),
                            ('extruder.rx', 'extruder.log', lambda party: True)):
        chunks = [line.split() for line in (run / log).read_text().splitlines()]
        (run / name).write_bytes(b''.join(bytes.fromhex(c[2]) for c in chunks if len(c) == 3 and mine(c[1])))


def build(root, name, spec=BASE):
    """A synthetic run from spec, and what print_diff's copies must hold: per content stream its lines per part, as
    written; the leveling's copy as its last step leaves it, per file; per step and file the lines it drops and
    masks; the leveling copy's kept spans and byte counts as the ledger gives them."""
    run = root / name
    (run / 'userland').mkdir(parents=True)
    (run / 'config').mkdir()
    (run / 'config/printer.cfg').write_text(CFG)
    for whole, text in (('command.txt', 'K2_BOOT_API=1 klippy\n'), ('exit_code', '0\n'), ('status-1-ready.json', '{}'),
                        ('rpi.txt', 'get_clock\n'), ('rpi.rx.txt', 'clock clock=1\n'), ('rs485.collisions', '')):
        (run / whole).write_text(text)
    (run / 'mcu.tx').write_bytes(b'\x00\x01')
    content = {name: [[] for _ in PARTS] for name in ('klippy.log', RECORD)}
    taken = [[] for _ in PARTS]  # klippy.log's lines per part, with the step that takes each
    mcu = {name: [(line, line, None) for line in lines] for name, lines in CONFIG.items()}
    rs485, extruder, part, probes, cuts, ends = [], [], 0, 0, {}, {}

    def log(line, step=None):
        content['klippy.log'][part].append(LOG + line)
        taken[part].append((LOG + line, step))

    def record(**event):
        content[RECORD][part].append(json.dumps({'t': float(sum(map(len, content[RECORD])))} | event))

    def say(text):
        log(f'[gcode:respond_info:453] {text}')
        record(output='// ' + text)
    for kind, *arg in spec:
        if kind == 'say' and arg[0] == CUT_OK:
            part += 1
        if kind == 'webhooks':
            log('[webhooks:process_received:1] ')
        elif kind == 'poll':
            log('[webhooks:_process_request:1] objects/query print_stats')
        elif kind == 'ask':
            record(method='gcode/script', params={'script': arg[0]})
        elif kind == 'say':
            say(arg[0])
        elif kind == 'dump':
            content['klippy.log'][part] += DUMP
            taken[part] += [(line, None) for line in DUMP]
        elif kind == 'log':
            log(f'[prtouch_v3_wrapper:run:1613] {arg[0]}')
            cuts = {'mcu': {name: found[-1] if found else 0 for name, found in ends.items()} if probes else {},
                    'rs485': len(rs485), 'extruder': len(extruder)}
            part += 1
        elif kind == 'entries':
            for entry in TAKEN:
                step = 'leveling_diff.without_taken' if 'adjustments' in entry[0] else None
                log(entry[0], step)
                content['klippy.log'][part] += list(entry[1:])
                taken[part] += [(line, step) for line in entry[1:]]
        elif kind == 'm114':
            record(output='X:1.000 Y:2.000 Z:3.000 E:0.000')
        elif kind == 'send':  # with arg, the reply's state
            log(f"[serial_485:send:1] retries = 0, cmd = {' '.join(hex(b) for b in BOX[0])}")
            reply = BOX[1][:2] + bytes(arg[:1] or BOX[1][2:3]) + BOX[1][3:]
            rs485 += [f'{len(rs485)}.0 klippy {frame(BOX[0])}', f'{len(rs485)}.5 cfs1 {frame(reply)}']
        elif kind == 'motor':
            say(f"data_send:{MOTOR[0]!r} recv_result:{MOTOR[1]!r}")
            rs485 += [f'{len(rs485)}.0 klippy {frame(MOTOR[0])}', f'{len(rs485)}.5 mot81 {frame(MOTOR[1])}']
        elif kind == 'extrude':
            mcu['nozzle_mcu.txt'].append((f'transparent_send oid=1 write={WRITE!r} timeout_ms=2000',) * 2 + (None,))
            extruder += [f'{len(extruder)}.0 nozzle_transparent {WRITE[:3].hex()}',
                         f'{len(extruder)}.1 nozzle_transparent {WRITE[3:].hex()}', f'{len(extruder)}.5 mote f7ff0300']
        elif kind == 'home':
            for name, lines in HOME.items():
                mcu[name] += lines
        elif kind == 'print':
            for name, lines in PRINT.items():
                mcu[name] += [(line, line, None) for line in lines]
        elif kind == 'heat':
            for name, lines in HEAT.items():
                mcu[name] += lines
        elif kind == 'probe':
            probes += 1
            log('[prtouch_v3_wrapper:probe_prepare:1] [DEBUG] probe_prepare')
            mcu['mcu.txt'].append((f'trsync_start oid=2 report_clock={100 * probes}', 'trsync_start oid=2 '
                                   'report_clock=<t>', 'g5_diff.copy'))
            for name, lines in mcu.items():
                lines += [(line, line, None) for line in OPENING.get(name, []) + WINDOW[name]]
                if name == 'mcu.txt':
                    lines[-3] = (lines[-3][0], None, 'g5_diff.copy')  # stepper_x's queue_step in the window
                ends.setdefault(name, []).append(len(lines))
                lines += [(line, line, None) for line in CLOSING[name]]
        elif kind == 'wait':
            record(wait_print=[10, 600])
            record(print_state=arg[0])
    for name, parts in content.items():
        (run / name).write_text(''.join(line + '\n' for lines in parts for line in lines))
    (run / 'rs485.log').write_text(''.join(line + '\n' for line in rs485))
    (run / 'extruder.log').write_text(''.join(line + '\n' for line in extruder))
    records(run)
    for name, lines in mcu.items():
        (run / name).write_text(''.join(line + '\n' for line, _, _ in lines))
    final, counts = {}, {}
    for name, lines in mcu.items():
        kept = lines[:cuts['mcu'].get(name, 0)]
        final[name] = [last for _, last, _ in kept if last is not None]
        for step in STEPS:
            mine = [last for _, last, s in kept if s == step]
            counts[(step, name)] = (mine.count(None), len(mine) - mine.count(None))
    level_log = [(line, step) for line, step in taken[0]]
    final['klippy.log'] = [line.replace(f'temp_pos:{OFFSET.split(":")[1]}', 'temp_pos:<offset>')
                           for line, step in level_log if step is None]
    counts[('leveling_diff.without_taken', 'klippy.log')] = (sum(step is not None for _, step in level_log), 0)
    counts[('g5_diff.copy', 'klippy.log')] = (0, sum(OFFSET in line for line, step in level_log if step is None))
    final[RECORD] = content[RECORD][0]
    bus = {'rs485.bin': b''.join(bytes.fromhex(line.split()[2]) for line in rs485[:cuts['rs485']]
                                 if line.split()[1] == 'klippy'),
           'rs485.rx': b''.join(bytes.fromhex(line.split()[2]) for line in rs485[:cuts['rs485']]
                                if line.split()[1] != 'klippy'),
           'extruder.rx': b''.join(bytes.fromhex(line.split()[2]) for line in extruder[:cuts['extruder']])}
    spans = [print_diff.span(name, 0, cuts['mcu'].get(name, 0), len(lines)) for name, lines in mcu.items()]
    spans += [f'{name} {len(data)} of {(run / name).stat().st_size} bytes' for name, data in bus.items()]
    return run, content, final, bus, counts, spans


def part_spans(parts, i):
    lo, hi = sum(map(len, parts[:i])), sum(map(len, parts[:i + 1]))
    return print_diff.span('', lo, hi, sum(map(len, parts))).strip()


def lined_up(tmp):
    run, content, final, bus, counts, spans = build(tmp, 'run')
    axes, button, _ = print_diff.g5_diff.layout(run)
    dst = tmp / 'copies'
    ledger = print_diff.write(run, print_diff.parts(run), dst, axes, button)
    checks = [(f"{name}: each part's copy its lines", [print_diff.stream(dst / (part + '.cut' if part == 'leveling'
                                                                                  else part) / name)
                                                       for part in PARTS[1:]] == parts[1:])
              for name, parts in content.items()]
    leveling = dst / 'leveling'
    checks += [(f"{name}: the leveling's final copy, up to the third window's end of four, each step's lines dropped "
                'or masked and the rest kept', print_diff.stream(leveling / name) == lines)
               for name, lines in final.items() if name not in ('klippy.log', RECORD)]
    checks.append(("klippy.log: the leveling's final copy without the TAKEN entry and its rows, the kept entry's row "
                   'kept, temp_pos masked', print_diff.stream(leveling / 'klippy.log') == final['klippy.log']))
    checks.append((f"{RECORD}: the leveling's final copy, its lines", print_diff.stream(leveling / RECORD)
                   == final[RECORD]))
    checks += [(f"{name}: the leveling's copy up to the first box or motor frame after it, or transparent_send",
                (leveling / name).read_bytes() == data) for name, data in bus.items()]
    checks.append(("the run's start in the leveling's copy, whole", all(
        (leveling / name).exists() and (leveling / name).read_bytes() == (run / name).read_bytes() for name in
        ('command.txt', 'exit_code', 'status-1-ready.json', 'mcu.tx', 'rpi.txt', 'rpi.rx.txt', 'rs485.collisions'))))
    sends = [[1], [1], [1], [], []]  # the box sends per part: one in the leveling, one in T2 and one in T0
    want = []
    for i, part in enumerate(PARTS):
        kept = [f'{name} {part_spans(parts, i)}' for name, parts in content.items()]
        kept += [f'box sends {part_spans(sends, i)}'] + (spans if part == 'leveling' else [])
        want.append(f'{part}: ' + '; '.join(kept))
    for step in STEPS:
        rows = [f'{name} {d} dropped, {m} masked' for name in sorted({n for s, n in counts if s == step})
                for d, m in [counts[(step, name)]] if d or m]
        want.append(f'leveling, {step}: ' + '; '.join(rows))
    checks.append(('the ledger: per part each stream\'s lines and bytes, per step each file\'s drops and masks',
                   ledger[:len(want)] == want))
    checks.append(('the ledger: one motor frame after the leveling', ledger[len(want)].startswith(
        'motor frames after the leveling: 1,')))
    checks.append((f'the ledger: E and Z after the leveling, reported: {ledger[-1]}', ledger[-1] == REPORT))
    return checks


def multisets():
    """counted() where a mask's output equals a line already there, and where one file is both dropped from and
    masked."""
    cases = [('a mask equal to a line already there', ['x=<t>', 'x=5', 'y'], ['x=<t>', 'x=<t>', 'y'], (0, 1)),
             ('two masks to one text', ['x=1', 'x=2'], ['x=<t>', 'x=<t>'], (0, 2)),
             ('one file both dropped from and masked', ['a', 'x=1', 'b', 'a'], ['x=<t>', 'b', 'a'], (1, 1)),
             ('a drop of a repeated line', ['a', 'a', 'b'], ['a', 'b'], (1, 0))]
    return [(f'counted: {name} {print_diff.counted(before, after)}', print_diff.counted(before, after) == want)
            for name, before, after, want in cases]


def framing():
    """frame_starts and bytes_before where one chunk ends one frame and starts the next: the second frame starts inside
    it, and the bytes before it keep the first frame whole and none of the second."""
    first, second = bytes.fromhex(frame(BOX[0])), bytes.fromhex(frame(MOTOR[0]))
    chunks = [('klippy', first + second[:2]), ('cfs1', b'\xf7\x01'), ('klippy', second[2:])]
    starts = print_diff.frame_starts(chunks, 'klippy')
    cut = starts[1][0] if len(starts) == 2 else None
    kept = print_diff.bytes_before(chunks, cut, {'klippy'})
    return [(f'frame_starts across chunks: {[(at, f.hex()) for at, f in starts]}, the bytes before the second '
             f'{kept.hex()}', [(at, f) for at, f in starts] == [((0, 0), first), ((0, len(first)), second)]
             and kept == first and print_diff.bytes_before(chunks, cut, {'cfs1'}) == b'')]


def refused(tmp, name, spec=BASE, edit=None):
    """print_diff.parts' refusal of a run built from spec and then edited, or None."""
    run = build(tmp, name, spec)[0]
    if edit:
        edit(run)
    try:
        print_diff.parts(run)
    except print_diff.flow.Mismatch as error:
        return str(error)


def without_output(run, output):
    """The record without its last event with this output."""
    path = run / RECORD
    lines = print_diff.stream(path)
    del lines[max(i for i, line in enumerate(lines) if json.loads(line).get('output') == output)]
    path.write_text(''.join(line + '\n' for line in lines))


def drop_window(run):
    path = run / 'nozzle_mcu.txt'
    path.write_text(path.read_text().replace('\n'.join(WINDOW['nozzle_mcu.txt']) + '\n', '', 1))


def edit_log(name, old, new):
    """An edit of one text file, the binary records rebuilt from the relay logs after it."""
    def edit(run):
        path = run / name
        path.write_text(path.read_text().replace(old, new, 1))
        records(run)
    return edit


def with_bytes(name, extra):
    def edit(run):
        (run / name).write_bytes((run / name).read_bytes() + extra)
    return edit


CUTS = [i for i, (kind, *arg) in enumerate(BASE) if kind == 'say' and arg[0] == CUT_OK]
ZAS = [i for i, (kind, *arg) in enumerate(BASE) if kind == 'say' and arg[0] == ZA]
POINTS, LEVELED = BASE.index(('say', REGIONAL[0])), BASE.index(('log', REGIONAL[2]))
G28_Z = BASE.index(('say', HOMED))
# the G28 Z taking ZDOWN after a ZDOWN_SWITCH ENABLE=1: a second za line, after its probe
TWO_ZA = BASE[:G28_Z] + [('say', SWITCHED), ('probe',), ('say', ZA)] + BASE[G28_Z + 2:]
REFUSALS = [  # (name, the spec, an edit, the refusal's start)
    ('a missing cut', BASE[:CUTS[1]] + BASE[CUTS[1] + 1:], None, "klippy.log's markers missing cut (2 of 3): "),
    ('a za line the G28 Z does not owe', BASE[:G28_Z + 2] + [('say', ZA)] + BASE[G28_Z + 2:], None,
     "klippy.log's markers extra za (2 of 1): "),
    ('no za line where the switched G28 Z owes one', TWO_ZA[:G28_Z + 2] + TWO_ZA[G28_Z + 3:], None,
     "klippy.log's markers missing za (1 of 2): "),
    ('the points line before the za line', BASE[:ZAS[0]] + [BASE[POINTS]] + BASE[ZAS[0]:POINTS] + BASE[POINTS + 1:],
     None, "klippy.log's markers out of order: "),
    ('no Z homing state line', [event for event in BASE if event not in (('say', COLD), ('say', HOMED))], None,
     'klippy.log: no Z homing state line'),
    ('a malformed Z homing state line', [('say', COLD.replace('False', 'Maybe')) if event == ('say', COLD) else event
                                         for event in BASE], None,
     'klippy.log: a malformed Z homing state line: is_already_zodwn:Maybe zdown_switch_enable:0'),
    ('no endstop_pin_z in the config dump', BASE[1:], None,
     'klippy.log: Z homing state lines, and no [z_align] endstop_pin_z in a config dump'),
    ('a stream short of a window', BASE, drop_window, 'nozzle_mcu.txt holds 3 probing windows, klippy.log 4 '
                                                      'probe_prepare lines'),
    ("no probe before the mesh's end", [event for i, event in enumerate(BASE) if event != ('probe',) or i > LEVELED],
     None, "klippy.log has no probe_prepare line before the mesh's end"),
    ('the record short of the last cut', BASE, lambda run: without_output(run, '// ' + CUT_OK),
     f"{RECORD} holds 2 outputs '{CUT_OK}', which klippy.log responds 3 times up to a part's edge"),
    ('a box frame missing from rs485.log', BASE, edit_log('rs485.log', f'0.0 klippy {frame(BOX[0])}\n', ''),
     'klippy.log logs 3 sends to the boxes, rs485.log carries 2 frames, not the same sequence'),
    ("a motor send's bytes other than its frame's", BASE,
     edit_log(RECORD, json.dumps(repr(MOTOR[0]))[1:-1], json.dumps(repr(MOTOR[0][:-1] + b'\x02'))[1:-1]),
     'the record holds 2 sends to the motor boards, rs485.log 2 frames to them, not the same sequence'),
    ('a transparent_send missing from extruder.log', BASE, edit_log('extruder.log', 'nozzle_transparent f7ff04\n', ''),
     'nozzle_mcu.txt holds 2 transparent_sends, extruder.log 1 frames, not the same sequence'),
    ('rs485.rx not its log\'s bytes', BASE, with_bytes('rs485.rx', b'\x00'), "rs485.rx is not its relay log's bytes"),
]


MISSING = object()


class Stub:
    """Stands in for a module's functions while a test runs, recording the calls; a function the module lacks yet is
    added and then removed."""
    def __init__(self, module, **functions):
        self.module, self.functions, self.calls = module, functions, []

    def __enter__(self):
        self.saved = {name: getattr(self.module, name, MISSING) for name in self.functions}
        for name, function in self.functions.items():
            setattr(self.module, name, self.recording(name, function))
        return self

    def recording(self, name, function):
        def call(*args, **kwargs):
            self.calls.append((name, args))
            return function(*args, **kwargs)
        return call

    def __exit__(self, *_):
        for name, function in self.saved.items():
            if function is MISSING:
                delattr(self.module, name)
            else:
                setattr(self.module, name, function)


def ran(returncode):
    return lambda args, **_: subprocess.CompletedProcess(args, returncode, '', '')


def wired(tmp):
    """The checks on the copies and the runs, the tools stubbed."""
    checks, out = [], tmp / 'out'
    for codes, want in (((0, 0), [True, True]), ((1, 0), [False, True]), ((0, 1), [True, False])):
        returns = iter(codes)
        with Stub(print_diff.subprocess, run=lambda args, **kw: ran(next(returns))(args)) as stub:
            got = print_diff.leveling_checks(out, ['--mask-caller'])
        tools = [(Path(args[0][1]).parent.name, [str(a) for a in args[0][2:]]) for _, args in stub.calls]
        checks.append((f'leveling_checks with return codes {codes}: {[ok for _, ok in got]}', [ok for _, ok in got]
                       == want and tools == [('emulator', ['--mask-caller', str(out / 'a/leveling'),
                                                       str(out / 'b/leveling')]),
                                             ('emulator_runs', [str(out / 'a/leveling'), str(out / 'b/leveling')])]))
    cases = [('alike', {}, True),
             ('positions 2 steps apart', {'positions': [[(0, 0)], [(2, 0)]]}, True),
             ('positions 3 steps apart', {'positions': [[(0, 0)], [(3, 0)]]}, False),
             ('one position more', {'positions': [[(0, 0)], [(0, 0), (1, 1)]]}, False),
             ('motor frames apart', {'frames': [['f781'], ['f782']]}, False),
             ('buttons apart', {'buttons': [[1], [2]]}, False),
             ('motion failing', {'motion': ([('motion', False)], ['a note'])}, False),
             ('PRES_CHECK failing', {'pres': [('pres', False)]}, False)]
    for name, changed, want in cases:
        data = {'positions': [[(0, 0)], [(0, 0)]], 'frames': [['f781'], ['f781']], 'buttons': [[1], [1]],
                'motion': ([('motion', True)], ['a note']), 'pres': [('pres', True)]} | changed
        runs = {Path('a'): 0, Path('b'): 1}
        with Stub(print_diff.racing_pair, positions=lambda run: data['positions'][runs[run]],
                  frames=lambda run: data['frames'][runs[run]]), \
                Stub(print_diff.g5_diff, buttons=lambda run, button, mask: data['buttons'][runs[run]],
                     motion_checks=lambda a, b, axes: data['motion'], pres_checks=lambda a, b: data['pres']):
            got, notes = print_diff.run_checks(Path('a'), Path('b'), {}, '13', 3)
        checks.append((f'run_checks, {name}: {all(ok for _, ok in got)}, notes {notes}',
                       all(ok for _, ok in got) == want and notes == data['motion'][1]))
    return checks


KEY = ('print', 30769, 0.07)  # print_diff.print_key's, at the stocks' link and r


def changes(tmp):
    """part_checks on two runs' copies, filament_flow_diff's comparisons stubbed: box_window per tool change on its box
    sends, record_compare on its events less their 't', log_compare on its klippy.log per caller less the API session's
    lines; each check named by its part, a failing one failing alone; the ledger's API session counts per part."""
    out, runs, found, contents = tmp / 'out', [], [], []
    for side in 'ab':
        run, content = build(tmp, side)[:2]
        axes, button, _ = print_diff.g5_diff.layout(run)
        runs.append(run)
        contents.append(content)
        found.append(print_diff.parts(run))
        print_diff.write(run, found[-1], out / side, axes, button)
    events = [[{k: v for k, v in json.loads(line).items() if k != 't'} for line in lines]
              for lines in contents[0][RECORD][1:]]
    checks = []
    for failing in ('', 'T0'):
        calls, order = {'box_window': [], 'record_compare': [], 'log_compare': []}, iter(PARTS[1:])

        def box_window(run, sends=None):
            calls['box_window'].append((run.name, sends))
            return [run.name]

        def record_compare(ra, rb, wa, wb, key):
            calls['record_compare'].append((ra, rb, wa, wb, key))
            return [('record', True)], []

        def log_compare(ga, gb):
            calls['log_compare'].append((ga, gb))
            return [('log', True)]
        with Stub(print_diff.flow, box_window=box_window,
                  box_compare=lambda wa, wb, key: [('N1', next(order) != failing and key == KEY)],
                  record_compare=record_compare, log_compare=log_compare):
            got, ledger = print_diff.part_checks(runs[0], runs[1], found[0], found[1], out, KEY)
        sends = [(1, 2), (2, 3), (3, 3), (3, 3)]  # T2, T0, T3 and END_PRINT's box sends
        grouped = [line for ga, gb in calls['log_compare'] for g in (ga, gb) for lines in g.values() for line in lines]
        checks.append((f'part_checks, {failing or "none"} failing: {[name for name, ok in got if not ok]}', [
            (name, ok) for name, ok in got] == [(f'{part}: {name}', not (part == failing and name == 'N1'))
                                                for part in PARTS[1:] for name in ('N1', 'record', 'log')]
            and calls['box_window'] == [(side, s) for s in sends for side in 'ab']
            and calls['record_compare'] == [(e, e, e, e, KEY) for e in events]
            and grouped and not any('objects/query' in line for line in grouped)
            and [line.split(' more ')[0] for line in ledger] == [
                f'{part}: klippy.log less {n}/{n} API session lines (diff.API_SESSION); log_groups leaves out {m}/{m}'
                for part, n, m in zip(PARTS[1:], POLLS, SENT_LINES)]))
    return checks


def judged(tmp):
    """part_checks against filament_flow_diff's own box_window, box_compare, record_compare and log_compare, its tables
    given a synthetic print entry (stage 1's values; they hold none): two alike runs pass every tool change's check; a
    box reply's state apart in T0 fails T0's alone, a flush line apart in T3 T3's alone."""
    sends = [i for i, (kind, *_) in enumerate(BASE) if kind == 'send']
    flush = BASE.index(('say', FLUSHES[1]))
    checks = []
    for name, spec, failing in (('alike', BASE, set()),
                                ("T0's box reply state apart", BASE[:sends[2]] + [('send', 1)] + BASE[sends[2] + 1:],
                                 {'T0'}),
                                ("T3's flush line apart",
                                 BASE[:flush] + [('say', 'flush_volume: 415.000000, flush_len: 172.916667')]
                                 + BASE[flush + 1:], {'T3'})):
        root = tmp / name.replace("'", '').replace(' ', '_')
        runs = [build(root, 'a')[0], build(root, 'b', spec)[0]]
        found = [print_diff.parts(run) for run in runs]
        axes, button, _ = print_diff.g5_diff.layout(runs[0])
        for run, side, run_found in zip(runs, 'ab', found):
            print_diff.write(run, run_found, root / 'out' / side, axes, button)
        with mock.patch.dict(print_diff.flow.WHEEL_TOL, {KEY: 3.634}), \
                mock.patch.dict(print_diff.flow.REPORT_TOL, {KEY: 1}):
            got, _ = print_diff.part_checks(runs[0], runs[1], found[0], found[1], root / 'out', KEY)
        apart = {check.split(':')[0] for check, ok in got if not ok}
        checks.append((f'part_checks judged, {name}: {len(got)} checks, apart in {sorted(apart)}', apart == failing
                       and {check.split(':')[0] for check, _ in got} == set(PARTS[1:])))
    return checks


def cli(*args):
    return subprocess.run([sys.executable, TOOL, *args], capture_output=True, text=True)


def keyed(tmp):
    """print_key on runs at one r and at two: input 'print' at their mcu link and r, else Mismatch naming why; then
    part_checks at that key on filament_flow_diff's own tables, which hold no print entry: every part's N2 and N3 fail
    naming the key, every other check is made."""
    runs = [build(tmp, side)[0] for side in 'ab'] + [tmp / 'at_0065']
    runs[2].mkdir()
    for run, r in zip(runs, (0.07, 0.07, 0.065)):
        (run / 'command.txt').write_text(f'env -i FAKETIME=+0.0x{r} klippy.py\n')
        (run / 'links.txt').write_text('mcu usart2 30769\nnozzle_mcu usart2 30769\n')
    try:
        two = print_diff.print_key(runs[0], runs[2])
    except print_diff.flow.Mismatch as error:
        two = str(error)
    key = print_diff.print_key(runs[0], runs[1])
    found = [print_diff.parts(run) for run in runs[:2]]
    axes, button, _ = print_diff.g5_diff.layout(runs[0])
    for run, side, run_found in zip(runs, 'ab', found):
        print_diff.write(run, run_found, tmp / 'out' / side, axes, button)
    got, _ = print_diff.part_checks(runs[0], runs[1], found[0], found[1], tmp / 'out', key)
    missing = {name: f'(no {name} for print on the 30769 Bd link at r 0.07; {name} has stage 1 on 30769 Bd at r 0.07)'
               for name in ('WHEEL_TOL', 'REPORT_TOL')}
    failing = {(check.split(':')[0], name) for check, ok in got if not ok for name, text in missing.items()
               if check.endswith(text)}
    return [(f'print_key: {key} at one r, {two!r} at two', key == KEY and two == 'different r, 0.07 against 0.065'),
            (f'part_checks at the print key, not in the tables: {sum(not ok for _, ok in got)} of {len(got)} failing',
             failing == {(part, name) for part in PARTS[1:] for name in missing}
             and sum(not ok for _, ok in got) == len(failing))]


def mains(tmp):
    """main() in process, its checks and print_key stubbed: exit 0 when all pass, 1 when ;@wait_print ended otherwise, a
    leveling check fails, a check on the runs does or a tool change's, and the copies written; exit 1 at a link and r
    the tolerances have no entry for, the tool changes judged, only N2 and N3 failing and the open line naming what is
    missing; exit 2 from the CLI on a run it refuses."""
    a, short = (build(tmp / 'main', name, spec)[0] for name, spec in (('a', BASE), ('short', REFUSALS[0][1])))
    checks = []
    for name, spec, failing, code in (('alike', BASE, '', 0), ('otherwise', BASE[:-1] + [('wait', 'error')], '', 1),
                                      ('alike, a leveling check failing', BASE, 'leveling', 1),
                                      ('alike, a check on the runs failing', BASE, 'runs', 1),
                                      ("alike, a tool change's check failing", BASE, 'changes', 1)):
        b = build(tmp / 'main', name.replace(', ', '_').replace(' ', '_').replace("'", ''), spec)[0]
        out = tmp / 'main' / f'out_{b.name}'
        with Stub(print_diff, leveling_checks=lambda out, flags: [('leveling', failing != 'leveling')],
                  run_checks=lambda a, b, axes, button, mask: ([('runs', failing != 'runs')], []),
                  part_checks=lambda a, b, fa, fb, out, key: ([('changes', failing != 'changes')],
                                                               ['a ledger line'])), \
                Stub(print_diff, print_key=lambda a, b: KEY), contextlib.redirect_stdout(io.StringIO()):
            got = print_diff.main([str(a), str(b), str(out)])
        checks.append((f'main on runs whose ;@wait_print ended {name}: exit {got}, the leveling\'s copies written',
                       got == code and all((out / side / 'leveling/klippy.log').exists() for side in 'ab')))
    printed = io.StringIO()
    with Stub(print_diff, leveling_checks=lambda out, flags: [('leveling', True)],
              run_checks=lambda a, b, axes, button, mask: ([('runs', True)], [])), \
            Stub(print_diff, print_key=lambda a, b: ('print', 230769, 0.07)), contextlib.redirect_stdout(printed):
        got = print_diff.main([str(a), str(a), str(tmp / 'main' / 'out_key')])
    lines = printed.getvalue().splitlines()
    failing = [line for line in lines if line.startswith('FAIL')]
    missing = [f'no {name} for print on the 230769 Bd link at r 0.07; {name} has stage 1 on 30769 Bd at r 0.07'
               for name in ('WHEEL_TOL', 'REPORT_TOL')]
    opened = f"N2's WHEEL_TOL missing ({missing[0]}), N3's REPORT_TOL missing ({missing[1]})"
    checks.append((f"main at a link and r without tolerances: exit {got}, {len(failing)} failing",
                   got == 1 and all(any(f'({m})' in line for m in missing) for line in failing)
                   and all(any(m in line for line in failing) for m in missing)
                   and any(line.startswith('ok  ') and ': N1 ' in line for line in lines)
                   and any(line.startswith('open: ') and opened in line for line in lines)))
    got = cli(a, short, tmp / 'main' / 'out_short').returncode
    checks.append((f'the CLI on a run it refuses: exit {got}', got == 2))
    return checks


def za_counts(tmp):
    """main() in process, its other checks and print_key stubbed, on runs whose Z homings owe one za line or two: runs
    owing as many pass, one owing one against one owing two fails the za count's check alone."""
    one, two = (build(tmp / 'za', name, spec)[0] for name, spec in (('one', BASE), ('two', TWO_ZA)))
    checks = []
    for a, b, code, failing in ((one, one, 0, []), (two, two, 0, []),
                                (one, two, 1, ['FAIL the Z homings owe as many za lines: 1 against 2'])):
        printed = io.StringIO()
        with Stub(print_diff, leveling_checks=lambda out, flags: [('leveling', True)],
                  run_checks=lambda a, b, axes, button, mask: ([('runs', True)], []),
                  part_checks=lambda a, b, fa, fb, out, key: ([('changes', True)], [])), \
                Stub(print_diff, print_key=lambda a, b: KEY), contextlib.redirect_stdout(printed):
            got = print_diff.main([str(a), str(b), str(tmp / 'za' / f'out_{a.name}_{b.name}')])
        lines = [line for line in printed.getvalue().splitlines() if line.startswith('FAIL')]
        checks.append((f'main on runs owing {a.name} and {b.name} za lines: exit {got}, failing {lines}',
                       got == code and lines == failing))
    return checks


failed = 0
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    checks = lined_up(tmp / 'lined_up') + multisets() + framing()
    for i, (name, spec, edit, want) in enumerate(REFUSALS):
        got = refused(tmp / 'refused', f'r{i}', spec, edit)
        checks.append((f'exit 2 for {name}: {got}', got is not None and got.startswith(f'r{i}: {want}')))
    checks += wired(tmp) + changes(tmp / 'changes') + judged(tmp / 'judged') + keyed(tmp / 'keyed') + mains(tmp)
    checks += za_counts(tmp)
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
