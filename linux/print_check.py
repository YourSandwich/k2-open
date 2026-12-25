"""The first file on the emulated printer, for test_print.sh.
usage: print_check.py watch PORT RUN [--by-hand]   starts first.gcode through Moonraker, or waits until somebody starts it in
         Fluidd, follows it to its end and writes klippy's last position into RUN/print.json
       print_check.py end RUN    once the emulation has ended: is the modelled head where klippy believes it is
Prints ok or FAIL per claim."""
import json, os, pathlib, sys, time, urllib.request

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'tests/emulator_runs'))
from plant_end import plant_end

FILE = 'first.gcode'
TARGETS = {'heater_bed': 35, 'extruder': 60}  # what the file asks for, in degrees
START_LIMIT = 900  # s of the PC's time
PRINT_LIMIT = 190 / float(os.environ['K2_BOOT_PACE'])  # 190 s of the printer's time


def call(port, path, post=False):
    request = urllib.request.Request(f'http://127.0.0.1:{port}/{path}', method='POST' if post else 'GET')
    with urllib.request.urlopen(request, timeout=60) as reply:
        return json.load(reply)['result']


def status(port):
    return call(port, 'printer/objects/query?print_stats&toolhead&heater_bed&extruder')['status']


def watch(port, run, by_hand):
    if not by_hand:
        call(port, f'printer/print/start?filename={FILE}', post=True)
    hottest, seen = dict.fromkeys(TARGETS, 0.0), set()
    end = time.monotonic() + START_LIMIT
    while time.monotonic() < end:
        now = status(port)
        state = now['print_stats']['state']
        if state == 'printing' and state not in seen:
            print(f'     printing {now["print_stats"]["filename"]}', flush=True)
            end = time.monotonic() + PRINT_LIMIT
        seen.add(state)
        for heater in TARGETS:
            hottest[heater] = max(hottest[heater], now[heater]['temperature'])
        if 'printing' in seen and state != 'printing':
            break
        time.sleep(2)
    position = now['toolhead']['position']
    (run / 'print.json').write_text(json.dumps(position))
    yield 'the file is printed to its end', state == 'complete', f'{state}: {now["print_stats"]["message"]}'
    yield 'X and Y are homed', now['toolhead']['homed_axes'] == 'xy', now['toolhead']['homed_axes']
    for heater, target in TARGETS.items():
        yield f'{heater} reached {target} °C and went little over it', target - 1 <= hottest[heater] <= target + 8, hottest[heater]
        yield f'{heater} is switched off', now[heater]['target'] == 0, now[heater]['target']


def ended(run):
    x, y = json.loads((run / 'print.json').read_text())[:2]
    log = (run / 'mcu.renode.log').read_text(errors='replace')
    return plant_end(log, [{'output': f'X:{x} Y:{y}'}])


if __name__ == '__main__':
    if sys.argv[1] == 'watch':
        claims = watch(int(sys.argv[2]), pathlib.Path(sys.argv[3]), '--by-hand' in sys.argv)
    else:
        claims = ended(pathlib.Path(sys.argv[2]))
    failed = 0
    for name, good, seen in claims:
        failed += not good
        print('ok  ' if good else 'FAIL', name, f'({seen})', flush=True)
    sys.exit(failed != 0)
