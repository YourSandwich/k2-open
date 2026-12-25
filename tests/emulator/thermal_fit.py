"""Fit the first-order plant of renode/HeaterThermal.cs to a real unit's klippy logs (tests/emulator/models.md).

usage: python3 tests/emulator/thermal_fit.py <klippy.log> [...]

Stock statistics_ext logs a Stats line every few seconds with each heater's target, temp and pwm. For each heater,
consecutive lines at most MAX_GAP s apart give dT/dt = (T2 - T1) / (t2 - t1) against the mean pwm and temperature of
the pair; a least-squares fit of dT/dt = a * pwm - b * T + c over all pairs of all files gives a (K/s at full power),
b (1/s) and the fit's ambient c / b. A heater that was never driven in the files is reported and not fitted.
"""
import math
import re
import sys

HEATERS = ('extruder', 'heater_bed', 'chamber_heater')
MAX_GAP = 6.0
STATS = re.compile(r'Stats (\d+\.\d+):')
FIELD = re.compile(r'(\w+): target=([\d.]+) temp=([\d.]+) pwm=([\d.]+)')


def pairs(path, heater):
    """(first line, last line) of the Stats lines read and the (pwm, temp, slope) of each usable pair."""
    out, last, lines = [], None, []
    for number, line in enumerate(open(path, errors='replace'), 1):
        stats = STATS.search(line)
        fields = {name: (float(temp), float(pwm)) for name, _, temp, pwm in FIELD.findall(line)} if stats else {}
        if heater not in fields:
            continue
        lines.append(number)
        now, (temp, pwm) = float(stats[1]), fields[heater]
        if last and 0 < now - last[0] <= MAX_GAP:
            out.append(((pwm + last[2]) / 2, (temp + last[1]) / 2, (temp - last[1]) / (now - last[0])))
        last = (now, temp, pwm)
    return (lines[0], lines[-1]) if lines else (None, None), out


def solve(rows):
    """Least squares of slope = a * pwm - b * temp + c by the normal equations."""
    x = [(pwm, -temp, 1.0) for pwm, temp, _ in rows]
    m = [[sum(r[i] * r[j] for r in x) for j in range(3)] + [sum(r[i] * s for r, (_, _, s) in zip(x, rows))]
         for i in range(3)]
    for col in range(3):
        pivot = max(range(col, 3), key=lambda r: abs(m[r][col]))
        m[col], m[pivot] = m[pivot], m[col]
        for r in range(3):
            if r != col:
                f = m[r][col] / m[col][col]
                m[r] = [a - f * b for a, b in zip(m[r], m[col])]
    a, b, c = (m[i][3] / m[i][i] for i in range(3))
    sd = math.sqrt(sum((s - (a * p - b * t + c)) ** 2 for p, t, s in rows) / len(rows))
    return a, b, c / b, sd


for heater in HEATERS:
    rows = []
    for path in sys.argv[1:]:
        (first, last), got = pairs(path, heater)
        if any(pwm > 0 for pwm, _, _ in got):
            rows += got
            print(f'{heater}: {path} lines {first}-{last}, {len(got)} pairs')
    if not rows:
        print(f'{heater}: never driven in these files, not fitted')
        continue
    a, b, ambient, sd = solve(rows)
    print(f'{heater}: {len(rows)} pairs, a {a:.4f} K/s at full power, b {b:.6f} 1/s (time constant {1 / b:.0f} s), '
          f'fit ambient {ambient:.1f} C, residual {sd:.3f} K/s')
