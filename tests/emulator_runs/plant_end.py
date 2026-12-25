"""The CoreXY plant's end against klippy's, for any gate that moves X/Y (tests/emulator/renode/CoreXYPlant.cs): at exit
its edges equal its TIM3 counts plus the edges each TIM3 refused while stopped (CH32Timer.cs SkippedEdges, signed as
counted: a stock step loss, the 06 01 handler clears CEN around its CNT resets; a line without that field conserves
exactly), and its carriage is klippy's last M114 plus a valid G28 X Y's frame offset. klippy's own success proves
nothing (at a 100 us quantum it homes on false stalls), and the carriage must be clear of every wall at exit, since a
wall clamps the carriage alone (CoreXYPlant.cs:96-97)."""
import re

# Plant less M114 after a valid G28 X Y, with the walls of sensorless_walls.resc; X moves one for one with WallXMax. The cold
# G28's Z path and MOTOR_CHECK_CUT_POS keep it: they set no X or Y, and stepper.set_position keeps the step count. Within
# 2 steps of 0.0125 mm.
OFFSET, TOLERANCE = (0.650, -0.637), 0.025
END = re.compile(r'plant: edges x (-?\d+) y (-?\d+), TIM3 counts x (-?\d+) y (-?\d+), carriage (\S+) (\S+) mm'
                 r'(?:, skipped x (-?\d+) y (-?\d+))?')


def plant_end(renode, records):
    """Checks as (name, ok, detail) from mcu.renode.log's text and userland/gcode.jsonl's records."""
    end = END.search(renode)
    m114 = [r['output'] for r in records if r.get('output', '').startswith('X:')]
    xy = re.match(r'X:(\S+) Y:(\S+)', m114[-1]) if m114 else None
    checks = [conservation(end)]
    if not (end and xy):
        return checks + [('plant end = klippy + frame offset', False, 'no plant end or no M114')]
    off = (float(end[5]) - float(xy[1]), float(end[6]) - float(xy[2]))
    return checks + [('plant end = klippy + frame offset', all(abs(o - e) <= TOLERANCE for o, e in zip(off, OFFSET)),
                      f'plant {end[5]} {end[6]}, M114 {xy[1]} {xy[2]}, offset {off[0]:.3f} {off[1]:.3f} '
                      f'({OFFSET[0]:.3f} {OFFSET[1]:.3f} +- {TOLERANCE})')]


def conservation(end):
    """Per axis edges = TIM3 counts + skipped; each skipped edge reported as a stock step loss, not a failure."""
    name = 'conservation (edges = TIM3 counts + skipped)'
    if not end:
        return name, False, 'no plant end'
    edges, counts = (int(end[1]), int(end[2])), (int(end[3]), int(end[4]))
    if end[7] is None:
        skipped, notes = (0, 0), ['no skip information, so exact']
    else:
        skipped = (int(end[7]), int(end[8]))
        notes = [f'{axis} {s:+d} edge lost while TIM3 stopped, a stock step loss'
                 for axis, s in zip('xy', skipped) if s]
    return name, all(c + s == e for c, s, e in zip(counts, skipped, edges)), '; '.join([end[0]] + notes)
