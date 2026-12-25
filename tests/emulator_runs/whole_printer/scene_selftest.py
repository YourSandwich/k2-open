"""Self-test for the pages of scene.py on a made-up panel: a page that opens passes, at the first touch or the second; a button that
only looks pressed, a panel that stays as it is and an empty page fail.

usage: python3 -I tests/emulator_runs/whole_printer/scene_selftest.py
"""
import contextlib, importlib.util, io, sys, tempfile
from pathlib import Path

SCENE = Path(__file__).resolve().with_name('scene.py')
POINTS = 480 * 800


def picture(shift, points=POINTS):
    """The home page, with this many points moved on by shift."""
    return b''.join(((at % 200 + (shift if at < points else 0)) % 256).to_bytes(4, 'little') for at in range(POINTS))


HOME = picture(0)
PRESSED, SMALLEST, OTHER, EMPTY = picture(9, 716), picture(9, 79_476), picture(9), bytes([7]) * (4 * POINTS)
CASES = [('a page that opens', [OTHER], True, 1), ('the page that changes least', [SMALLEST], True, 1),
         ('a page that opens at the second touch', [PRESSED, OTHER], True, 2), ('a button that only looks pressed', [PRESSED, PRESSED], False, 2),
         ('a touch that does nothing', [HOME, HOME], False, 2), ('a page of one colour', [EMPTY], False, 1)]


def run(scene, after_touch):
    """What show says of a panel that turns to the next picture at each touch, and the touches it made."""
    now, touches, clock = HOME, 0, 0.0

    def touch(*_):
        nonlocal now, touches
        now, touches = after_touch[min(touches, len(after_touch) - 1)], touches + 1

    def sleep(seconds):
        nonlocal clock
        clock += seconds

    scene.panel, scene.touch, scene.time.sleep, scene.time.monotonic = lambda: now, touch, sleep, lambda: clock
    with contextlib.redirect_stdout(io.StringIO()):
        scene.show('page', (40, 40))
    return (scene.OUT / 'checks.tsv').read_text().splitlines()[-1].split('\t')[1] == 'PASS', touches


def main():
    failed = 0
    with tempfile.TemporaryDirectory() as folder:
        sys.argv = ['scene.py', folder]
        spec = importlib.util.spec_from_file_location('scene', SCENE)
        scene = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(scene)
        for title, after_touch, passes, touches in CASES:
            got = run(scene, after_touch)
            failed += got != (passes, touches)
            print('ok  ' if got == (passes, touches) else 'FAIL', title, '' if got == (passes, touches) else got)
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
