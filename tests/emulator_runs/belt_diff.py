"""The belt tension calibration: two live runs of gcode/belt_tension.gcode compared where the x and y boards' stall race
in G28 X Y decides it. belt_gate.sh runs tests/emulator/diff.py and diff.py on copies without what the race moves
(cut_pos_diff.py --before: X's and Y's stepping on mcu, the homing approaches' start clocks, the positions read back at
the triggers, the stall flag the boards' replies carry after homing). There every belt board exchange, MOTOR_CONTROL
frame and belt_mdl output line is compared exactly. This tool compares what the copies leave out, with cut_pos_diff.py's
rules for the same race: X's and Y's direction runs, which hold the homing approaches, the move to the safe position and
the belt shake's FORCE_MOVEs; the intervals between the homing approaches; and the stall flag each run's plant log
gives. The belt shake's own runs are compared exactly. It also compares the file SET_MAINTENANCE_ITEM_VARIABLE writes,
which the diffs do not read.

Off target (belt_21_low) mdlx's readings depend on which 10 Hz conversion each read catches, so after BELT_MDL_INFO
its exchanges and belt_mdl's lines are judged per run (belt_check.py) and removed from the copies the diffs compare
(--before-off), each kind by its own mark; 0x22's exchanges stay compared exactly.

usage: belt_diff.py <run_a> <run_b>   (exit 1 when they differ)
       belt_diff.py --before-off <copy>  (in place, after cut_pos_diff.py --before; exit 2 when its windows are missing)
"""
import itertools, json, re, sys
from pathlib import Path
import belt_check
import cut_pos_diff as cut

SHAKE_STEPS = 16000  # 200 mm at 80 steps per mm: printer.cfg microsteps 16, rotation_distance 40, 200 full steps
# belt_mdl's respond_info texts on its success paths (belt_mdl.py: mdl_info_cmd, get_flash_data, init_adc_to_num,
# get_adc, adc_to_num, run_tension, set_move, write_flash); MDL_NAME stays, the windows' edges
BELT_LINE = re.compile(r'^(?:ACK_mdl_info|halversion:|softversion:|current_place:|idl_adc:|full_adc:|slope:|intercept:'
                       r'|adc_buf:|adc_num:|pull_num:|times:|move_buf:|move_num:|flash_data:)')
# serial_485's lines that carry a 0x21 frame: the send, the reply on the serial thread, the end of the wait, the reply
# as belt_mdl got it
MDLX_FRAME = re.compile(r"cmd = 0x21 |cmd\[0x21 |params: 0xf7 0x21 |'#msg': b'\\xf7!")
RECEIVE_CHECK = re.compile(r"\[__init__:logging_callback:\d+\] b'")  # diff.py's serial_485 receive check, counted
RESPOND = re.compile(r'\[gcode:respond_info:\d+\] (.*)$')


def shake_checks(a, b):
    """The belt shake's FORCE_MOVEs (belt_mdl.py:231-258): per X and Y oid the trailing direction runs of exactly
    SHAKE_STEPS steps, non-empty and the same in both runs in direction, steps and moving ticks. manual_move sets the
    stepper to 0 before each (force_move.py:83), so where homing ended does not reach them. stepper_x's first shake move
    continues the move to the safe position in its direction and ends inside that run, which cut_pos_diff.py's rules
    judge."""
    runs = [cut.flow.stepper_runs(cut.flow.after_config(run, 'mcu.txt', 'finalize_config')) for run in (a, b)]
    checks = []
    for oid in sorted(cut.xy_oids(a)):
        shake = [list(itertools.takewhile(lambda r: r[1] == SHAKE_STEPS, reversed(r.get(oid, [])))) for r in runs]
        checks.append((f'oid {oid}: the shake, {len(shake[0])}/{len(shake[1])} trailing {SHAKE_STEPS}-step runs, '
                       'the same exactly', bool(shake[0]) and shake[0] == shake[1]))
    return checks


def maintenance_checks(a, b):
    """userdata/config/maintenance_item.json (virtual_sdcard.py:128) present in both runs and equal. Outside a print
    its timer adds nothing (:211-221), and belt_tensioning's default is the 0 the macro writes (:241-247), so equal
    files do not show the command ran: its answered script line does (belt_check.py)."""
    files = [run / 'userdata/config/maintenance_item.json' for run in (a, b)]
    items = [json.loads(f.read_text()) if f.exists() else None for f in files]
    tension = [item and item['calibrate']['belt_tensioning']['cur_value'] for item in items]
    return [(f'maintenance_item.json present in both and equal, belt_tensioning {tension[0]} / {tension[1]}',
             None not in items and items[0] == items[1])]


def windows(texts, where):
    """The two stretches of belt_mdl output that hold mdlx's off-target readings: its BELT_MDL_SET (between its first
    and second MDL_NAME) and the BELT_MDL_INFO after BELT_TENSION (between mdly's second MDL_NAME and mdlx's third),
    as (first, last) indices into texts, each None or a line's belt_mdl text."""
    x = [i for i, t in enumerate(texts) if t == 'MDL_NAME: mdlx']
    y = [i for i, t in enumerate(texts) if t == 'MDL_NAME: mdly']
    if len(x) < 3 or len(y) < 2:
        print(f'{where}: {len(x)} MDL_NAME: mdlx and {len(y)} MDL_NAME: mdly, not the windows of BELT_TENSION and its '
              'page read back', file=sys.stderr)
        sys.exit(2)
    return (x[0], x[1]), (y[1], x[2])


def inside(i, spans):
    return any(first < i < last for first, last in spans)


def before_off(copy):
    """The copy without mdlx's exchanges after BELT_MDL_INFO's reading, when belt21 ran belt_21_low."""
    if belt_check.scenarios(copy).get('belt21') != 'belt_21_low':
        print(f'{copy.name}: belt21 not off target, nothing removed')
        return
    for name in ('rs485.bin', 'rs485.rx'):
        kept, read = [], False
        for frame in cut.flow.diff.frames((copy / name).read_bytes()):
            mdlx = len(frame) > 4 and frame[0] == belt_check.HEAD and frame[1] == 0x21
            if not (mdlx and read):
                kept.append(frame)
            read |= mdlx and frame[4] == 6
        (copy / name).write_bytes(b''.join(kept))
        print(f'{copy.name}/{name}: {len(cut.flow.diff.frames((copy / name).read_bytes()))} frames kept')
    log = (copy / 'klippy.log').read_text(errors='replace').split('\n')
    texts = [m[1] if m else None for m in map(RESPOND.search, log)]
    spans = windows(texts, f'{copy.name}/klippy.log')
    kept, open_ = [], False
    for i, line in enumerate(log):
        drop = i > spans[0][0] and (MDLX_FRAME.search(line) or open_ and RECEIVE_CHECK.search(line)) \
            or inside(i, spans) and texts[i] is not None and BELT_LINE.match(texts[i])
        if i > spans[0][0] and MDLX_FRAME.search(line):
            open_ = 'cmd = 0x21 ' in line or open_ and 'cmd[0x21 ' not in line
        if not drop:
            kept.append(line)
    (copy / 'klippy.log').write_text('\n'.join(kept))
    path = copy / 'userland/gcode.jsonl'
    record = path.read_text().splitlines()
    texts = [str(json.loads(e).get('output', ''))[3:] or None for e in record]
    spans = windows(texts, f'{copy.name}/userland/gcode.jsonl')
    path.write_text(''.join(e + '\n' for i, e in enumerate(record)
                            if not (inside(i, spans) and texts[i] and BELT_LINE.match(texts[i]))))
    print(f'{copy.name}: klippy.log {len(log) - len(kept)} lines removed, the record '
          f'{len(record) - len(path.read_text().splitlines())} outputs removed')


def main(a, b):
    return cut.flow.verdict(cut.run_checks(a, b) + shake_checks(a, b) + cut.interval_checks(a, b, cut.pair_link(a, b))
                            + cut.flag_checks(a) + cut.flag_checks(b) + maintenance_checks(a, b))


if __name__ == '__main__':
    if sys.argv[1] == '--before-off':
        before_off(Path(sys.argv[2]))
    else:
        sys.exit(main(Path(sys.argv[1]), Path(sys.argv[2])))
