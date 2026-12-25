"""Self-test for plant_end.py on synthetic plant lines: conservation with and without the skipped field, its sign, and
the frame offset.

usage: python3 tests/emulator_runs/plant_end_selftest.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from plant_end import plant_end

AT_OFFSET = [{'output': 'X:200.000 Y:200.000 Z:0.000 E:0.000'}]  # a stock run's M114


def plant(edges_x, counts_x, carriage='200.650 199.350', skipped=None):
    line = (f'[INFO] mcu/gpioPortB.plant: edges x {edges_x} y -2000, TIM3 counts x {counts_x} y -2000, '
            f'carriage {carriage} mm')
    return line + (f', skipped x {skipped[0]} y {skipped[1]}' if skipped else '')


CASES = [  # (name, mcu.renode.log text, records, expected (conservation, offset), text the conservation detail holds)
    ('old line, exact', plant(2104, 2104), AT_OFFSET, (True, True), 'no skip information, so exact'),
    ('old line, off by one: no skip information to excuse it', plant(2104, 2105, '200.656 199.344'), AT_OFFSET,
     (False, True), 'no skip information, so exact'),
    ('new line, one edge lost in negative motion',
     plant(2104, 2105, '200.656 199.344', (-1, 0)), AT_OFFSET, (True, True),
     'x -1 edge lost while TIM3 stopped, a stock step loss'),
    ('new line, nothing skipped', plant(2104, 2104, skipped=(0, 0)), AT_OFFSET, (True, True), 'skipped x 0 y 0'),
    ('new line, a skip of the wrong sign', plant(2104, 2105, skipped=(1, 0)), AT_OFFSET, (False, True), 'x +1 edge'),
    ('new line, a skip that does not cover the difference', plant(2104, 2106, skipped=(-1, 0)), AT_OFFSET,
     (False, True), 'x -1 edge'),
    ('no plant line', '', AT_OFFSET, (False, False), 'no plant end'),
    ('no M114', plant(2104, 2104), [], (True, False), 'no skip information'),
    ('false stalls: offset far off', plant(-1452, -1452, '163.088 206.238'),
     [{'output': 'X:342.500 Y:3.800 Z:0.000 E:0.000'}], (True, False), 'no skip information'),
    ('offset 3 steps off in X', plant(2104, 2104, '200.6875 199.350'), AT_OFFSET, (True, False), ''),
]
failed = 0
for name, renode, records, expected, text in CASES:
    checks = plant_end(renode, records)
    ok = tuple(c[1] for c in checks) == expected and text in checks[0][2]
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}' + ('' if ok else f': {checks}'))
sys.exit(failed > 0)
