#!/usr/bin/env python3
"""Check our five Klipper modules against what stock's own modules did, on any PC, in seconds.

    python3 tests/check.py

tests/harness/drive.py runs every scenario of tests/klipper/*_scenarios.py on klipper/modules/*.py, and tests/harness/init_probe.py constructs each
module's object. Every record is compared with the one stock's module left on stock's interpreter (*.drive*.txt and
*.init*.txt in tests/recorded/). Exit 0 when nothing differs but what tests/check_known.txt lists with its reason. It
needs Linux, Python 3.9 or newer and NumPy, and no network. The parts of Klipper the modules call are in
tests/check_klipper/, and every path of the printer leads into a temporary folder.
"""
import builtins, concurrent.futures, functools, importlib.util, io, os, platform, re, runpy, subprocess, sys, tempfile
import time, types

TRIED = 'Python 3.9 to 3.14 and NumPy 1.19 to 2.5'
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KLIPPY = '/usr/share/klipper/klippy'
RECORDS = {'serial_485_wrapper': ['init', 'drive'], 'filament_rack_wrapper': ['init', 'drive'],
           'motor_control_wrapper': ['init.motor_closed_loop-x,y,z,z1,e', 'drive'],
           'prtouch_v3_wrapper': ['init', 'drive'],
           'box_wrapper': ['init', 'drive.g1', 'drive.g2', 'drive.g3', 'drive.g4', 'drive.g5']}
# What each init record was made with: the section and its options, as tests/harness/init_probe.py takes them.
AXES = ('[stepper_x]position_min=-10', '[stepper_x]position_max=352.5', '[stepper_y]position_min=-6.2',
        '[stepper_y]position_max=400', '[extruder]max_temp=390', '[printer]max_velocity=800')
INIT = {'serial_485_wrapper': ('serial_485 serial485', 'serial=/dev/ttyS5'),
        'filament_rack_wrapper': ('filament_rack',),
        'motor_control_wrapper': ('motor_control', 'switch=1', *AXES, '--load=box', '[box]bus=serial485',
                                  'motor_closed_loop=x,y,z,z1,e', 'motor_x_dir=PB9,0', 'motor_x_step=PB10,0',
                                  'motor_x_stall=PB11', 'motor_y_dir=!PB7,0', 'motor_y_step=PB8,0',
                                  'motor_y_stall=PB12', 'motor_z_dir=PB5,0', 'motor_z_step=PB6,1',
                                  'motor_z_stall=PB13', 'motor_z1_dir=PA1,1', 'motor_z1_step=PB15,1',
                                  'motor_z1_stall=PA10', 'motor_e_stall=nozzle_mcu:PB12'),
        'prtouch_v3_wrapper': ('prtouch_v3', 'step_swap_pin=!PC7', 'pres_cs0_pin=nozzle_mcu:PB13, nozzle_mcu:PB14',
                               'pres_swap_pin=nozzle_mcu:PA15', '[extruder]step_pin=nozzle_mcu:PB5'),
        'box_wrapper': ('box', 'bus=serial485', *AXES)}
SCENARIOS_PER_RUN = 120
STAND_INS = ('chelper', 'reactor', 'serial', 'toolhead', 'util', 'extras.base_info', 'extras.box',
             'extras.heaters', 'extras.homing', 'extras.print_stats', 'extras.probe', 'extras.virtual_sdcard')
BOARD, MATERIALS = '/usr/share/klipper/config/F008_CR0CN240319C13', '/etc/sysConfig/defData/material'
# An exception's type and place, or the start of a log line: what can be compared where the interpreter words the rest.
PLACE = re.compile(r'.*!! [\w.]+:|\s*logging\.\w+: [^:]*:')
# Attributes that hold an object of the C library, which is a stand-in here.
C_OBJECT = re.compile(r'(?m)^ +(?:ffi_lib|scv|tcv|stats_buf|_trdispatch): \S+ = .*\n')


def read(path):
    with open(f'{REPO}/{path}', encoding='utf-8') as f:
        return f.read()


def records(record, text):
    """{scenario: its lines}, an init record is one; compiled functions read as Python's (klipper/deviations.md 16)."""
    text = text.replace('<cyfunction ', '<function ').replace(': cython_function_or_method = ', ': function = ')
    if record.startswith('init'):
        return {'constructor': C_OBJECT.sub('', text).rstrip('\n').split('\n')}
    parts = re.split(r'(?m)^== ', text)[1:]
    return {name: lines for name, *lines in (part.rstrip('\n').split('\n') for part in parts)}


def stock_records(module, record):
    return records(record, read(f'tests/recorded/{module}.{record}.txt'))


def redirect(scratch):
    """Lead the printer's paths into this repository or scratch; messages still name the printer's path."""
    places = {'/repo': REPO, '/mnt/UDISK': f'{scratch}/UDISK', KLIPPY: f'{scratch}/klippy',
              f'{BOARD}/printer.cfg': f'{REPO}/tests/check_board.cfg',
              f'{BOARD}/motor_control.cfg': f'{REPO}/tests/check_board.cfg',
              f'{MATERIALS}/material_database.json': f'{REPO}/tests/check_materials.json',
              f'{MATERIALS}/F008_material_database.json': f'{REPO}/tests/check_materials.json'}

    def real(path):
        for printer, here in places.items():
            if isinstance(path, str) and (path == printer or path.startswith(printer + '/')):
                return here + path[len(printer):]
        return path

    def redirected(function):
        @functools.wraps(function)
        def call(path, *args, **kwargs):
            try:
                return function(real(path), *args, **kwargs)
            except OSError as e:
                e.filename = path
                raise
        return call

    for name in ('open', 'stat', 'mkdir', 'remove'):
        setattr(os, name, redirected(getattr(os, name)))
    builtins.open = functools.partial(io.open, opener=lambda path, flags: os.open(path, flags, 0o666))
    os.getcwd = lambda: KLIPPY
    from_file = importlib.util.spec_from_file_location
    importlib.util.spec_from_file_location = lambda name, path: from_file(name, real(path))
    os.mkdir('/mnt/UDISK')
    os.mkdir(KLIPPY)


def run(module, record, part, parts):
    """In a process of its own: make one record of our module, or every parts-th scenario of it, on stdout."""
    sys.path.insert(0, f'{REPO}/tests/check_klipper')
    extras = sys.modules['extras'] = types.ModuleType('extras')
    extras.__path__ = [f'{REPO}/klipper/modules', f'{REPO}/tests/check_klipper/extras']
    stand_ins = importlib.import_module('standins')
    sys.modules.update({name: stand_ins for name in STAND_INS})
    if record.startswith('init'):
        probe, sys.argv = 'init_probe.py', ['', module, *INIT[module]]
        box = ['extras.box_wrapper'] if '--load=box' in INIT[module] else []
        for name in ('configfile', 'mcu', 'msgproto', 'pins', *box, f'extras.{module}'):
            importlib.import_module(name).__file__ = f'{KLIPPY}/{name}'  # the probe looks into objects from there
    else:
        scenarios = f'tests/klipper/{module}_scenarios{record[5:].replace(".", "_")}.py'
        probe, sys.argv = 'drive.py', ['', module, 'ours', scenarios, *list(stock_records(module, record))[part::parts]]
    with tempfile.TemporaryDirectory(prefix='k2-check-') as scratch:
        redirect(scratch)
        runpy.run_path(f'{REPO}/tests/harness/{probe}', run_name='__main__')


def start(module, record, part, parts):
    return subprocess.run([sys.executable, '-B', __file__, module, record, str(part), str(parts)], capture_output=True,
                          text=True, encoding='utf-8', env={**os.environ, 'PYTHONHASHSEED': '0'})


def known_differences():
    """{scenario: one list per way it may differ, holding our lines that stock's record has not}."""
    known = {}
    without_comments = re.sub(r'(?m)^#.*\n', '', read('tests/check_known.txt'))
    for entry in re.findall(r'(?m)^\S.*(?:\n  .*)*', without_comments):
        name, *lines = entry.split('\n')
        known.setdefault(name, []).append(lines)
    return known


def places(lines):
    return [(PLACE.match(line) or [line])[0] for line in lines]


def is_known(stock, ours, ways):
    """An empty way means that only the wording of an exception differs. No way may lose a line."""
    new_lines = places(line for line in ours if line not in stock)
    return len(ours) >= len(stock) and any(new_lines == places(way) if way else places(stock) == places(ours)
                                           for way in ways)


def show(name, stock, ours):
    print(f'  NEW DIFFERENCE: {name}')
    pairs = [(a, b) for a, b in zip(stock + [''] * len(ours), ours + [''] * len(stock)) if a != b]
    for a, b in pairs[:3]:
        print(f'    stock: {a.strip()}\n    ours:  {b.strip()}')


def compare(module, runs, known):
    """Print one line for the module, and what is wrong below it; true when nothing is."""
    stock, ours, errors = {}, {}, []
    for record, futures in runs.items():
        stock.update(stock_records(module, record))
        for done in (future.result() for future in futures):
            ours.update(records(record, done.stdout))
            errors += [done.stderr.strip().split('\n')[-1]] if done.returncode else []
    differ = [name for name in stock if ours.get(name) != stock[name]]
    new = [name for name in differ if not is_known(stock[name], ours.get(name, []), known.get(name, []))]
    print(f'{"FAIL" if new or errors else "ok":5}{module:23}{len(stock):5} checks: {len(stock) - len(differ):4} the same as Creality\'s, '
          f'{len(differ) - len(new):2} differ as listed in tests/check_known.txt'
          + (f', {len(new)} NEW' if new else ''))
    for error in dict.fromkeys(errors):
        print(f'  a run stopped: {error}')
    for name in new[:5]:
        show(name, stock[name], ours.get(name, ['(did not run)']))
    return not new and not errors


def main():
    if sys.version_info < (3, 9) or not hasattr(os, 'sched_getaffinity'):
        sys.exit(f'This check needs Linux and Python 3.9 or newer. This is Python {platform.python_version()} on '
                 f'{platform.system()}.')
    try:
        import numpy
    except ImportError as error:
        sys.exit(f'tests/check.py needs NumPy, and {sys.executable} cannot load it. Install the package python3-numpy, '
                 f'or run: python3 -m pip install numpy\n{error}')
    began, known = time.monotonic(), known_differences()
    with concurrent.futures.ThreadPoolExecutor(len(os.sched_getaffinity(0))) as pool:
        runs = {}
        for module, names in RECORDS.items():
            for record in names:
                parts = len(stock_records(module, record)) // SCENARIOS_PER_RUN + 1
                runs.setdefault(module, {})[record] = [pool.submit(start, module, record, part, parts)
                                                       for part in range(parts)]
        passed = [compare(module, futures, known) for module, futures in runs.items()]
    print(f'{"All is well" if all(passed) else "FAILED"} after {time.monotonic() - began:.0f} s on Python '
          f'{platform.python_version()} and NumPy {numpy.__version__} (tried with {TRIED}).')
    print("This is a check, not the proof: our source ran on your Python. The proof runs it on Creality's Python,\n"
          "beside Creality's own modules: tests/klipper/serial_485_wrapper_gates.sh py (docs/testing.md).")
    return 0 if all(passed) else 1


if __name__ == '__main__':
    if len(sys.argv) == 5:
        run(sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]))
    elif len(sys.argv) > 1:
        sys.exit('usage: python3 tests/check.py   (it takes no arguments and checks all five modules)')
    else:
        sys.exit(main())
