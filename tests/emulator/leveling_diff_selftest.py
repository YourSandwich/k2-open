"""Self-test for leveling_diff.py on synthetic runs: without_taken on a klippy.log, the probe-derived entries (TAKEN)
left out with their continuation lines, every other entry kept with its own, into another directory and in place; and
status_checks on snapshots whose mesh klippy saved, and one without (profiles {} and no pending item, a run shut down
mid-mesh): each missing item a failure naming its run, every other check still made; and mesh_time on runs recorded on
the old link at r 0.07, which stage 1's bands hold, at 0.065, and on the fixed link at 0.07, which no stock pair has
set: a failure naming those there are; heater_tolerance on the old link's runs, COLD_HEATER_TOL empty and then with an
entry at r 0.07 alone.

usage: python3 tests/emulator/leveling_diff_selftest.py
"""
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import leveling_diff

P = '[INFO] 2026-10-11 23:47:37,940 [root] '
# (line, kept): an entry's first line starts '[<level>] ', the lines after it without that prefix continue it
LOG = [(P + "[klippy:main:413] Args: ['/usr/share/klipper/klippy/klippy.py']", True),
       ("Git version: '09faed31-dirty'", True),
       (P + '[toolhead:record_z_pos:406] record_z_pos:335.0', False),
       (P + '[gcode:respond_info:453] probe at 5.000,175.000 is z=-0.022000', False),
       (P + '[gcode:respond_info:453] Making the following Z adjustments:', False),
       ('stepper_z = 0.000089', False),
       ('stepper_z1 = -0.001643', False),
       (P + '[gcode:respond_info:453] Mesh Leveling Probed Z positions:', False),
       (' 0.004000 0.004000 -0.001000', False),
       (P + '[klippy:run:266] Start printer at Sun Oct 11 23:46:09 2026', True),
       ('', True)]  # the file's last newline, continuing the last entry
TEXT = '\n'.join(line for line, _ in LOG)
EXPECTED = '\n'.join(line for line, kept in LOG if kept)
MESH = [[0.003, 0.002], [0.001, 0.004]]


def snapshot(saved):
    """status-2-disconnect.json's fields status_checks reads, the mesh saved or not."""
    return {'bed_mesh': {'probed_matrix': MESH, 'mesh_matrix': MESH,
                         'profiles': {'default': {'points': MESH}} if saved else {}},
            'configfile': {'save_config_pending_items': {'bed_mesh default': {
                'points': '\n  0.003000, 0.002000\n  0.001000, 0.004000'}} if saved else {}},
            'toolhead': {'position': [175.0, 175.0, 5.0, 0.0]},
            'motion_report': {'live_position': [175.0, 175.0, 5.0, 0.0]}, 'print_stats': {'z_pos': 5.0}}


with tempfile.TemporaryDirectory() as root:
    src, dst = Path(root, 'src'), Path(root, 'dst')
    for path in (src, dst):
        path.mkdir()
        (path / 'klippy.log').write_text(TEXT)
    leveling_diff.without_taken(src, Path(root))
    leveling_diff.without_taken(dst, dst)
    saved, saved2, unsaved = (Path(root, name) for name in ('saved', 'saved2', 'unsaved'))
    for run in (saved, saved2, unsaved):
        run.mkdir()
        (run / 'klippy.log').write_text(P + '[toolhead:record_z_pos:406] record_z_pos:5.0\n')
        (run / 'status-2-disconnect.json').write_text(json.dumps(snapshot(run != unsaved)))
    both, missing = leveling_diff.status_checks(saved, saved2), leveling_diff.status_checks(saved, unsaved)
    timed = {}
    for name, rate, r in (('at_007', 30769, 0.07), ('at_0065', 30769, 0.065), ('fixed_007', 230769, 0.07)):
        run = Path(root, name)
        run.mkdir()
        (run / 'command.txt').write_text(f'env -i FAKETIME=+0.0x{r} klippy.py\n')
        (run / 'links.txt').write_text(f'mcu usart2 {rate}\nnozzle_mcu usart2 {rate}\n')
        timed[name] = leveling_diff.mesh_time(run, [], leveling_diff.STOCK_PHASES, leveling_diff.MESH_TIME_MAX)
    at_007, at_0065 = Path(root, 'at_007'), Path(root, 'at_0065')
    no_table = leveling_diff.heater_tolerance(at_007, at_007)
    leveling_diff.COLD_HEATER_TOL = {(30769, 0.07): 12}
    found, other_r = leveling_diff.heater_tolerance(at_007, at_007), leveling_diff.heater_tolerance(at_0065, at_0065)
    leveling_diff.COLD_HEATER_TOL = {}
    named = [("unsaved: no bed_mesh profile 'default' in the snapshot", False),
             ("unsaved: no pending item 'bed_mesh default' in the snapshot", False)]
    cases = [('into another directory: TAKEN entries left out with their continuation lines, the rest kept',
              Path(root, 'klippy.log').read_text(), EXPECTED),
             ('the source left as it was', (src / 'klippy.log').read_text(), TEXT),
             ('in place, dst being src', (dst / 'klippy.log').read_text(), EXPECTED),
             ('status_checks, saved in both: 11 checks, every one passing', (len(both), all(ok for _, ok in both)),
              (11, True)),
             ('status_checks, not saved in b: a failure naming each missing item, first', missing[:2], named),
             ('status_checks, not saved in a: the same', leveling_diff.status_checks(unsaved, saved)[:2], named),
             ('status_checks, not saved in b: every other check made, failing on the profile and pending points',
              [(name.split(':')[0], ok) for name, ok in missing[2:]],
              [('snapshot probed_matrix', True)] * 2 + [('snapshot mesh_matrix', True)] * 2
              + [('snapshot profile points', False)] * 2
              + [('snapshot pending points', False), ('snapshot toolhead position z', True),
                 ('snapshot motion_report live_position z', True), ('saved', True), ('unsaved', True)]),
             ('mesh_time, 30769 Bd at r 0.07: the bands found, the total checked first',
              [name.startswith('at_007: G29_TIME total ') for name, _ in timed['at_007'][:1]], [True]),
             ('mesh_time, 30769 Bd at r 0.065: no bands, a failure naming those there are', timed['at_0065'],
              [('at_0065: no G29_TIME bands for the 30769 Bd link at r 0.065 (bands for: 30769 Bd at r 0.07)', False)]),
             ("mesh_time, 230769 Bd at r 0.07: none until a stock pair sets them", timed['fixed_007'],
              [('fixed_007: no G29_TIME bands for the 230769 Bd link at r 0.07 (bands for: 30769 Bd at r 0.07)',
                False)]),
             ('heater_tolerance, COLD_HEATER_TOL empty: none, the key named', no_table,
              (None, 'no tolerance for the 30769 Bd link at r 0.07; COLD_HEATER_TOL has none')),
             ('heater_tolerance, an entry at 30769 Bd at r 0.07: it', found, (12, 'within 12')),
             ('heater_tolerance, at r 0.065: none, the entry named', other_r,
              (None, 'no tolerance for the 30769 Bd link at r 0.065; COLD_HEATER_TOL has 30769 Bd at r 0.07'))]
    failed = 0
    for name, got, want in cases:
        failed += got != want
        print(f'{"ok  " if got == want else "FAIL"} {name}' + ('' if got == want else f': {got!r}, want {want!r}'))
sys.exit(failed > 0)
