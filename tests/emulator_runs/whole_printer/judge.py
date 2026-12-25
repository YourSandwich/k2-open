"""Prints what a run of whole_printer.sh found, one PASS or FAIL a line, and makes the pictures.

usage: judge.py OUT [STOCK_OUT]    exit 1 when a line says FAIL
With STOCK_OUT the programs, their ports, what the tools say and the pages are held against that run. OUT/PAGE.png shows the page, with
STOCK_OUT stock's, this one's and the points that differ. Every page has to be the same to the last point, but for MOVING.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'display_server'))
from pages_compare import GAP, points, png, upright

MOVING = ('stopped',)  # the page after a print: the temperatures on it are still falling
WITHOUT_CLOUD = {'up', 'ended with 1'}  # stock's webrtc does one or the other when it cannot reach the cloud, from run to run; Monitor starts it again
failed = False


def line(name, passed, seen):
    global failed
    failed |= not passed
    print(f'{"PASS" if passed else "FAIL"}  {name}: {seen}')


def same(name, ours, theirs):
    """Holds a file of this run against stock's; every line of one that the other lacks is named. No file is an empty one."""
    ours, theirs = (path.read_text(errors='replace').splitlines() if path.exists() else [] for path in (ours, theirs))
    gone, new = sorted(set(theirs) - set(ours)), sorted(set(ours) - set(theirs))
    line(name, not gone and not new, f'as with stock, {len(ours)} lines' if not gone and not new else f'missing {gone}, new {new}')


def table(path):
    return dict(row.split('\t') for row in path.read_text().splitlines()) if path.exists() else {}


def pages(out, scene, stock):
    for path in sorted(scene.glob('*.raw')):
        ours = upright(points(path))
        if not stock or not (stock / path.name).exists():
            png(out / f'{path.stem}.png', ours)
            continue
        theirs, between = upright(points(stock / path.name)), [b'\x80\x80\x80'] * GAP
        differ = [[a != b for a, b in zip(*rows)] for rows in zip(theirs, ours)]
        marks = [[b'\xff\xff\xff' if d else b'\0\0\0' for d in row] for row in differ]
        png(out / f'{path.stem}.png', [a + between + b + between + c for a, b, c in zip(theirs, ours, marks)])
        count = sum(map(sum, differ))
        line(f"page {path.stem} like stock's", not count or path.stem in MOVING, f'{count} points differ')


def main(out, stock):
    scene, stock = out / 'run/scene', stock and stock / 'run/scene'
    checks = [row.split('\t', 2) for row in (scene / 'checks.tsv').read_text().splitlines()]
    if checks[-1][0] != 'scene to its end':
        line('scene to its end', False, 'the run was cut off')
    for name, verdict, seen in checks:
        if not stock or not name.endswith(' stays up'):  # with stock's run its programs are the measure, below
            line(name, verdict == 'PASS', seen)
    pages(out, scene, stock)
    if stock:
        now = table(scene / 'programs.tsv')
        for name, state in table(stock / 'programs.tsv').items():
            alike = now.get(name) == state or name == 'webrtc' and {now.get(name), state} == WITHOUT_CLOUD
            line(f'{name} as with stock', alike, f'{now.get(name)}, with stock {state}')
        same('ports', scene / 'ports.txt', stock / 'ports.txt')
        same('stand-ins that were called', scene / 'stand_ins.txt', stock / 'stand_ins.txt')
        for path in sorted(stock.glob('*.tool')):
            same(f'{path.stem} without arguments', scene / path.name, path)
    return failed


if __name__ == '__main__':
    sys.exit(main(Path(sys.argv[1]), Path(sys.argv[2]) if len(sys.argv) > 2 else None))
