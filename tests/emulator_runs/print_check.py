"""Check one live flow-1 print run: print_run.sh with gcode/print_benchy.gcode, the Benchy
cut on the seeded config. Exit 1 when a check fails.

usage: print_check.py <run dir> <r>   (r: the run's K2_BOOT_PACE)
Judged: tests/emulator/pacer_lag.py valid over the whole run; the script's lines answered and the print ended complete;
cold_g28_check's log checks and no error key at all; the forced leveling before the file (virtual_sdcard.py:544,
gcode_macro.cfg:1053-1111): ZDOWN ret:0, PRES_CHECK passed, a Z homing state line with the cold G28 taking ZDOWN (as
stock's always does at start: is_already_zodwn starts False, z_align.py:56, and pin_len, :63, is 2 here), the za lines
the Z homings owe by their state lines (cold_g28_check.zdown_homings: homing.py:411-440, z_align.py:53, 110; one here,
the G28 Z homing plainly with no ZDOWN_SWITCH before it), the regional
mesh on the seeded profile (prtouch_v3_wrapper decode 1757, 1829, 1893); the box's flow in order with every reply OK
(box doc, Commands; slot masks, decode g3 2254 and :880), the flush lengths the file's matrix gives, three cuts; the
toolhead hook's extruder steps equal to klippy's; the slot seed in klippy's box at the end; every lever cut reaching the
filament model with no stand-in cut; the filament bridge without gaps, drops, a lag or a drift its pacers do not give
(filament_live_check.bridge); one M114; plant_end.py; each
motor board started once. Reported only: the box flow's phases.
Each check group is a function returning (name, ok, detail) tuples, as cold_g28_check's are.
"""
import json, re, subprocess, sys
from pathlib import Path
from cold_g28_check import (PACER_LAG, answered, board_checks, log_checks, m114_check, pres_checks, said, za_check,
                            zdown_check, zdown_homings)
from plant_end import plant_end

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'emulator'))
from filament_live_check import bridge, bridge_verdict, exchanges, extruder_steps, lever_cuts

SCRIPT = ('BOX_ENABLE_CFS_PRINT ENABLE=1', "SDCARD_PRINT_FILE FILENAME='benchy_cut.gcode'", 'M114')
# the cut's T2, T0 and T3 by the default Tn_map (box doc:1287-1288): slots C, A and D, as the frames' slot mask
SLOTS = (0x04, 0x01, 0x08)
# the changes T2 to T0 and T0 to T3: the footer's matrix volume (724, 414) over 2.4 (box doc:1495-1496 and its
# get_flush_len cases); the first load, from nothing, takes Tn_extrude and answers no such line (box doc:1443)
FLUSHES = ['flush_volume: 724.000000, flush_len: 301.666667', 'flush_volume: 414.000000, flush_len: 172.500000']
CUT_OK = '[box] cut to return OK'  # move_to_cut's line once its strokes return (decode g4 2603)
CUTS = 3  # T0's and T3's cut_material, and END_PRINT's BOX_END (box doc:1695-1698)
# Benchy's MINX/MINY/MAXX/MAXY 145/159.5/205/231.63 on the 9x9 grid: columns 3-5, rows 3-6
REGIONAL = ('exist_points[81], config_points[81]', r'\[GCODE_FILE\] [^\n]*\[3, 3, 5, 6\], RE_CNT=12, ',
            'Region Levelling is over !!!')
NAMES = {0x10: 'load', 0x11: 'unload', 0x04: 'mode'}
# The CFS slots (A, B empty, C, D) as klippy's box holds them at disconnect, after sync_tn_data; the ready snapshot is older. 00003
# and 06002 are both PETG at 250, so C to A counts as one material and its flush is not doubled.
SEED = {'material_type': ['000003', '-1', '006002', '000003'], 'color_value': ['0ff1e1e', '-1', '0000000', '0ffffff'],
        'vender': ['unknown', 'none', 'unknown', 'unknown']}
STAND_IN = 'cut, standing in for the lever'


def print_end(records):
    states = [r['print_state'] for r in records if 'print_state' in r]
    return [('print ended complete', states == ['complete'], f'print_state {states}')]


def za_checks(klippy, texts):
    """A Z homing state line with the cold G28, the first, taking ZDOWN, and the za lines the homings owe."""
    homings, fault = zdown_homings(klippy)
    detail = homings[0][0] if homings else fault or 'no Z homing state line'
    return ([('the cold G28 takes ZDOWN', bool(homings) and homings[0][1], detail)]
            + za_check(texts, sum(owed for _, _, owed in homings)))


def regional_checks(klippy, texts):
    return [('regional mesh: stored and configured points equal', REGIONAL[0] in texts, REGIONAL[0]),
            ('regional mesh: the print region, 12 points', bool(re.search(REGIONAL[1], klippy)),
             next(iter(re.findall(r'\[GCODE_FILE\] [^\n]*', klippy)), 'no GCODE_FILE line')),
            ('regional mesh: done', REGIONAL[2] in klippy, '')]


def phases(run):
    """The box's load, unload and mode frames as (command, slot mask) runs, in order, and whether every one of them
    had an OK reply (state 0)."""
    runs, ok = [], True
    for request, reply in exchanges(run):
        if request[4] in NAMES:
            ok = ok and reply is not None and reply[3] == 0
            phase = (NAMES[request[4]] if request[4] != 0x04 else 'idle' if request[6] else 'print', request[5])
            if not runs or runs[-1] != phase:
                runs.append(phase)
    return runs, ok


def box_checks(run, texts):
    runs, ok = phases(run)
    wanted = [phase for slot in SLOTS for phase in (('load', slot), ('print', slot), ('unload', slot))]
    found = iter(runs)
    events = [s for s in texts if s == CUT_OK or s.startswith('flush_volume: ')]
    flushes = [s for s in events if s != CUT_OK]
    order = ', '.join('cut' if s == CUT_OK else s.split(', ')[1] for s in events)
    return [('box flow: load, PRINT and unload of C, A and D in order, every reply OK',
             ok and all(phase in found for phase in wanted),
             ', '.join(f'{name} {slot:02x}' for name, slot in runs)),
            ('flush lengths from the file', flushes == FLUSHES, '; '.join(flushes)),
            (f'{CUTS} cuts', events.count(CUT_OK) == CUTS, order),
            # two expectations the first stock run confirms or falsifies:
            # on a fresh userdata the first load's last_tnn and remain_material.color are None, so get_flush_len takes
            # Tn_extrude without a flush line (box doc:1443): nothing of the kind comes before T0's cut
            ('the first load (T2) answers no flush line', events[:1] == [CUT_OK], order),
            # box_end runs move_to_cut (box doc:1695-1698), which logs its OK line: the last of them follows T3's flush
            ("END_PRINT's BOX_END cut logs the OK line", events[-1:] == [CUT_OK], order)]


def toolhead_checks(run):
    hooked, commanded = extruder_steps(run)
    # the hook's count runs from the start and its last report, once a second, must come after the last extruder step:
    # here BOX_END's unload, then move_to_safe_pos, the rest of END_PRINT, up to 10 klippy s of ;@wait_print, M114 and
    # the 1 s API window; a capture cut while the extruder still moved leaves the hook behind
    behind = hooked is not None and hooked < commanded
    return [('toolhead steps: the hook counted what klippy commanded', hooked == commanded,
             f'hooked {hooked}, commanded {commanded}' + ('; the hook is behind: its last report came before the last'
                                                          ' extruder step, or it missed steps' if behind else ''))]


def seed_checks(run):
    t1 = json.loads((run / 'status-2-disconnect.json').read_text()).get('box', {}).get('T1', {})
    return [(f"the slot seed in klippy's box: T1 {key}", t1.get(key) == value, t1.get(key))
            for key, value in SEED.items()]


def cut_checks(run, renode):
    """The lever's cuts (CutterLever's count), the toolhead's crossings and the model's lever cuts, each CUTS."""
    crossings, model = lever_cuts(run)
    stand_in = sum(e == STAND_IN for _, e in model)
    lever = re.search(r'cutter: \d+ presses, (\d+) cuts', renode)
    counts = (int(lever[1]) if lever else None, len(crossings), len(model) - stand_in)
    return [(f"{CUTS} lever cuts reached the model: the lever's, the toolhead's crossings, the model's",
             counts == (CUTS,) * 3, counts),
            ('no stand-in cut', not stand_in, f'{stand_in} "{STAND_IN}"')]


def bridge_checks(run):
    line, whole = bridge_verdict(bridge(run))
    return [("bridge: both sides within 1 s of a line drifting as the pacers give, no gaps or drops", whole, line)]


def main():
    run, r = Path(sys.argv[1]), sys.argv[2]
    klippy = (run / 'klippy.log').read_text(errors='replace')
    renode = (run / 'mcu.renode.log').read_text(errors='replace')
    texts = said(klippy)
    records = [json.loads(line) for line in (run / 'userland/gcode.jsonl').read_text().splitlines()]
    p = subprocess.run([sys.executable, PACER_LAG, run, r], capture_output=True, text=True)
    print(p.stdout.strip())
    keys = sorted(set(re.findall(r'"code":\s*"(key\d+)"', klippy)))
    checks = [('pacer_lag', p.returncode == 0, p.stdout.strip().splitlines()[-1] if p.stdout.strip() else p.stderr)]
    checks += answered(records, SCRIPT) + print_end(records) + log_checks(klippy) + [('no error key', not keys, keys)]
    checks += zdown_check(texts) + pres_checks(run, texts) + za_checks(klippy, texts) + regional_checks(klippy, texts)
    checks += box_checks(run, texts) + toolhead_checks(run) + seed_checks(run) + cut_checks(run, renode)
    checks += bridge_checks(run) + m114_check(records) + plant_end(renode, records) + board_checks(renode)
    for name, ok, detail in checks:
        print(f'{"ok  " if ok else "FAIL"} {name}{": " + str(detail) if detail else ""}')
    failed = [name for name, ok, _ in checks if not ok]
    print('FAIL: ' + ', '.join(failed) if failed else 'all checks pass')
    sys.exit(bool(failed))


if __name__ == '__main__':
    main()
