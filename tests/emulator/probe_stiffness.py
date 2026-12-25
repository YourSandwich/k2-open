"""The nozzle strain gauge's contact stiffness, from the probe dumps a klippy.log keeps (prtouch_v3's probe_finish,
[PRES_*] and [STEP_*]): the source of scenarios/probe_bed.resc's CountsPerStep.

usage: probe_stiffness.py <klippy.log>[:<first line>-<last line>] ...   (pooled; prints aggregates only)

Per probe: the raw samples from the knee (PRES_BEST_CH0 best_indx) to the trigger, least-squares counts per second
against PRES_TIME_CH0_SRC, over the nozzle's speed, least squares of STEP_DATA against STEP_TIME, both absolute, in
counts per stepper_z step (400 steps/mm, printer.cfg [stepper_z]). Then the knee per stiffness band.
"""
import re, statistics, sys

DUMP = re.compile(r'\[probe:_handle_homing_move_end:\d+\] \[(PRES_TIME_CH0_SRC|PRES_DATA_CH0_SRC_WAVE|STEP_TIME|STEP_DATA)\] '
                  r'\[([^\]]*)\]')
BEST = re.compile(r'\[probe:_handle_homing_move_end:\d+\] \[PRES_BEST_CH0\] best_indx=(\d+)')
STEPS_PER_MM = 400
BANDS = ((0, 400), (400, 600), (600, 800), (800, 1000), (1000, 1400), (1400, float('inf')))


def slope(xs, ys):
    mx, my = statistics.fmean(xs), statistics.fmean(ys)
    return sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sum((x - mx) ** 2 for x in xs)


def probes(lines):
    dump, rows = {}, []
    for line in lines:
        if (m := DUMP.search(line)):
            dump[m[1]] = [float(v) for v in m[2].split(',')]
        elif (m := BEST.search(line)):
            dump['best'] = int(m[1])
        if len(dump) == 5:
            best, times, raw = dump['best'], dump['PRES_TIME_CH0_SRC'], dump['PRES_DATA_CH0_SRC_WAVE']
            counts_per_s = abs(slope(times[best:], raw[best:]))
            mm_per_s = abs(slope(dump['STEP_TIME'], dump['STEP_DATA']))
            period = (times[-1] - times[0]) / (len(times) - 1)
            rows.append((counts_per_s / mm_per_s / STEPS_PER_MM, best, mm_per_s, 1 / period, counts_per_s * period))
            dump = {}
    return rows


rows = []
for arg in sys.argv[1:]:
    path, _, span = arg.partition(':')
    lines = open(path, errors='replace').read().splitlines()
    first, last = map(int, span.split('-')) if span else (1, len(lines))
    rows += probes(lines[first - 1:last])
if len(rows) < 2:
    sys.exit(f'{len(rows)} probes: too few to aggregate')
stiffness = sorted(r[0] for r in rows)
q1, median, q3 = statistics.quantiles(stiffness, n=4, method='inclusive')
print(f'{len(rows)} probes: counts/step min {stiffness[0]:.0f} q1 {q1:.0f} median {median:.0f} q3 {q3:.0f} '
      f'max {stiffness[-1]:.0f}; speed median {statistics.median(r[2] for r in rows):.2f} mm/s; sample rate median '
      f'{statistics.median(r[3] for r in rows):.0f} Hz; counts/sample median {statistics.median(r[4] for r in rows):.0f}; '
      f'knee median {statistics.median(r[1] for r in rows)}')
for low, high in BANDS:
    knees = [r[1] for r in rows if low <= r[0] < high]
    if knees:
        print(f'  {low}-{high} counts/step: {len(knees)} probes, knee median {statistics.median(knees)}, '
              f'>= 55 {sum(k >= 55 for k in knees)}')
