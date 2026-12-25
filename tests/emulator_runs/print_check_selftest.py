"""Self-test for print_check.py's print checks on synthetic logs: the print's end, the regional mesh lines, the Z
homings' ZDOWN and za lines, the box flow by slot with its replies, the flush lengths and the cuts.

usage: python3 tests/emulator_runs/print_check_selftest.py
"""
import json, sys, tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import print_check
from print_check import FLUSHES, SEED, box_checks, bridge_checks, cut_checks, print_end, regional_checks, seed_checks, \
    toolhead_checks, za_checks

C, A, D = 0x04, 0x01, 0x08
FLOW = [(0x11, [0, 0])] + [step for slot in (C, A, D)
                           for step in ((0x10, [slot, 0, 0]), (0x10, [slot, 4, 0]), (0x04, [slot, 0]),
                                        (0x11, [slot, 0]), (0x11, [slot, 1]))]
REGIONAL_LOG = ('[INFO] [prtouch_v3_wrapper:print_msg:1249] [GCODE_FILE] [MINX, MINY, MAXX, MAXY] = [145.00, 159.50, '
                '205.00, 231.63], [START_X, START_Y, END_X, END_Y] = [3, 3, 5, 6], RE_CNT=12, PB_CNT=3\n'
                '[INFO] [prtouch_v3_wrapper:cmd_BED_MESH_CALIBRATE:1893] Region Levelling is over !!!\n')
CUT = '[box] cut to return OK'
GOOD_TEXTS = ['exist_points[81], config_points[81]', CUT, FLUSHES[0], CUT, FLUSHES[1], CUT]


def frame(func, data, state=0xff):
    body = bytes([state, func, *data])
    return (bytes([0xF7, 0x01, len(body) + 1]) + body + b'\x00').hex()


def rs485(flow, bad=None, unanswered=None):
    """klippy's requests, each answered by cfs1 with state 0, or state 1 at index bad, or not at index unanswered."""
    lines = []
    for i, (func, data) in enumerate(flow):
        lines.append(f'{i}.0 klippy {frame(func, data)}')
        if i != unanswered:
            lines.append(f'{i}.5 cfs1 {frame(func, data, 1 if i == bad else 0)}')
    return '\n'.join(lines) + '\n'


checks = []
with tempfile.TemporaryDirectory() as tmp:
    run = Path(tmp)

    def box(flow, texts=GOOD_TEXTS, **kw):
        (run / 'rs485.log').write_text(rs485(flow, **kw))
        return [ok for _, ok, _ in box_checks(run, texts)]

    swapped = FLOW[:1] + FLOW[6:11] + FLOW[1:6] + FLOW[11:]
    checks += [
        ('box: the whole flow, a slot-unknown unload first', box(FLOW) == [True] * 5),
        ('box: a load reply not OK', box(FLOW, bad=2)[0] is False),
        ('box: a request with no reply', box(FLOW, unanswered=8)[0] is False),
        ('box: D never unloaded', box(FLOW[:-2])[0] is False),
        ('box: A loaded before C', box(swapped)[0] is False),
        ('box: a flush line missing', box(FLOW, GOOD_TEXTS[:4] + GOOD_TEXTS[5:]) == [True, False, True, True, True]),
        ('box: the first load answered a flush line', box(FLOW, GOOD_TEXTS[:1] + FLUSHES[:1] + GOOD_TEXTS[1:])
         == [True, False, True, False, True]),
        ("box: BOX_END's cut logs no OK line", box(FLOW, GOOD_TEXTS[:-1]) == [True, True, False, True, False]),
    ]
ZA = 'za1:306.0 za2:24.0225 z_max:330.0225'
COLD, HOMED, SWITCHED = (f'is_already_zodwn:{done} zdown_switch_enable:{flag}' for done, flag in
                         (('False', 0), ('True', 0), ('True', 1)))
DUMP = '[z_align]\nendstop_pin_z = PA15, PA8\n\n'


def za(said, dump=DUMP):
    """za_checks' verdicts, the cold G28's and the za count's, and the first's detail, on a klippy.log saying these."""
    klippy = dump + ''.join(f'[INFO] [gcode:respond_info:453] {text}\n' for text in said)
    got = za_checks(klippy, said)
    return [ok for _, ok, _ in got], got[0][2]


for name, said, dump, want in (
        ('the print: the cold G28 owes a za line, the G28 Z none', [COLD, ZA, HOMED], DUMP, [True, True]),
        ('the G28 Z switched to ZDOWN owes a second', [COLD, ZA, SWITCHED, ZA], DUMP, [True, True]),
        ('a second za line the plain G28 Z does not owe', [COLD, ZA, HOMED, ZA], DUMP, [True, False]),
        ('the switched G28 Z without its za line', [COLD, ZA, SWITCHED], DUMP, [True, False]),
        ('no Z homing state line, and no za line', [], DUMP, [False, True]),
        ('the cold G28 without ZDOWN', [HOMED], DUMP, [False, True]),
        ('one Z endstop pin: the cold G28 homes plainly', [COLD], DUMP.replace(', PA8', ''), [False, True]),
        ('no endstop_pin_z to read the state lines with', [COLD, ZA], '', [False, False])):
    oks, detail = za(said, dump)
    checks.append((f'za: {name}: {oks}, {detail}', oks == want))
texts = GOOD_TEXTS
checks += [
    ('regional: all three lines', [ok for _, ok, _ in regional_checks(REGIONAL_LOG, texts)] == [True, True, True]),
    ('regional: the full mesh instead (81 points, no region done)',
     [ok for _, ok, _ in regional_checks(REGIONAL_LOG.replace('RE_CNT=12', 'RE_CNT=81').split('\n')[0], texts)]
     == [True, False, False]),
    ('regional: no mesh loaded (no exist_points line)', not regional_checks(REGIONAL_LOG, [])[0][1]),
    ('end: complete', print_end([{'wait_print': [10.0, 4000.0]}, {'print_state': 'complete'}])[0][1]),
    ('end: error', not print_end([{'print_state': 'error'}])[0][1]),
    ('end: stopped, no state', not print_end([{'stopped': True}])[0][1]),
]
for name, steps, ok, says in (('toolhead: equal', (5000, 5000), True, ''),
                              ('toolhead: no report', (None, 5000), False, 'hooked None'),
                              ('toolhead: the hook behind (a capture cut mid-move)', (4900, 5000), False, 'behind'),
                              ('toolhead: the hook ahead', (5100, 5000), False, '')):
    print_check.extruder_steps = lambda run, steps=steps: steps
    check = toolhead_checks(None)[0]
    checks.append((name, check[1] is ok and says in check[2]))


def logs(run, head, model):
    """filament_toolhead.log and filament_path.log as (virtual time, event) lines."""
    for name, lines in (('filament_toolhead.log', head), ('filament_path.log', model)):
        (run / name).write_text(''.join(f'{t:.6f} {e}\n' for t, e in lines))


LINK = 'link sent 1 got 0 n 15 p50 {mid} min {low} max {high} gaps {gaps} drops {drops}'
HEAD = [(1.0, 'pa11 1'), (2.0, LINK.format(mid=-2.30, low=-2.41, high=-2.18, gaps=0, drops=0)),
        (2.5, LINK.format(mid=-2.30, low=-2.41, high=-2.18, gaps=0, drops=0)), (3.0, 'blade crossed: cut 1'),
        (4.0, 'blade crossed: cut 2'), (5.0, 'blade crossed: cut 3')]
MODEL = [(1.0, 'pa11 1'), (2.0, LINK.format(mid=-1.16, low=-1.20, high=-1.10, gaps=0, drops=0)),
         (2.5, LINK.format(mid=-1.16, low=-1.20, high=-1.10, gaps=0, drops=0)),
         (3.0, 'cut 1, from the cutter\'s lever at step 10'), (4.0, 'cut 2, from the cutter\'s lever at step 20'),
         (5.0, 'cut 3, from the cutter\'s lever at step 30')]
LEVER = '[INFO] nozzle_mcu/gpioPortB.cutter: 9 presses, 3 cuts\n'
with tempfile.TemporaryDirectory() as tmp:
    run = Path(tmp)
    for party in ('cfs1', 'mcu'):  # both processes paced exactly over the reports' virtual seconds
        (run / f'{party}.renode.log').write_text(''.join(
            f'[12:00:{v:02d}.0000]  [INFO] gpioPortA.pacer: virtual {v}.0 s, host {v}.0 s: 0 of 10000 syncs behind\n'
            for v in range(1, 10)))
    snapshot = run / 'status-2-disconnect.json'
    snapshot.write_text(json.dumps({'box': {'T1': {**SEED, 'remain_len': ['1', '0', '1', '1']}}}))
    checks.append(('seed: in the box', all(ok for _, ok, _ in seed_checks(run))))
    snapshot.write_text(json.dumps({'box': {'T1': {**SEED, 'material_type': ['-1'] * 4}}}))
    checks.append(('seed: material types never synced', [ok for _, ok, _ in seed_checks(run)] == [False, True, True]))
    for name, head, model, lever, ok in (
            ('cuts: three, on every side', HEAD, MODEL, LEVER, [True, True]),
            ('cuts: one lost on the bridge', HEAD, MODEL[:-1], LEVER, [False, True]),
            ('cuts: a stand-in cut', HEAD, MODEL + [(6.0, 'cut, standing in for the lever')], LEVER, [True, False]),
            ('cuts: no lever counts', HEAD, MODEL, '', [False, True]),
            ('cuts: the lever never cut (all 0) while the box logged its three OK lines',
             HEAD[:2], MODEL[:2], '[INFO] nozzle_mcu/gpioPortB.cutter: 0 presses, 0 cuts\n', [False, True])):
        logs(run, head, model)
        checks.append((name, [c[1] for c in cut_checks(run, lever)] == ok))
    for name, head, model, ok in (
            ('bridge: both sides clean', HEAD, MODEL, True),
            ('bridge: a dropped message', HEAD[:2] + [(2.5, LINK.format(mid=-2.30, low=-2.41, high=-2.18, gaps=0,
                                                                         drops=1))] + HEAD[3:], MODEL, False),
            ('bridge: a report 1.26 s off the line', HEAD, MODEL[:1] + [(2.0, LINK.format(
                mid=-1.16, low=-1.20, high=0.10, gaps=0, drops=0))] + MODEL[2:], False),
            ('bridge: the toolhead side never reported', [e for e in HEAD if not e[1].startswith('link')], MODEL,
             False)):
        logs(run, head, model)
        checks.append((name, bridge_checks(run)[0][1] is ok))
    (run / 'filament_toolhead.log').unlink()
    _, ok, detail = bridge_checks(run)[0]
    checks.append(('bridge: no toolhead log, a named fault', ok is False and 'no log: filament_toolhead.log' in detail))
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
