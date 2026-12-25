"""Self-test for cold_g28_check.py on a synthetic run shaped like a stock one: the base passes, and each case breaks one
check, or leaves one alone that must not fail, and states the exit status it must give; each mutant, one rule out of
cold_g28_check.py in a scratch mirror of tests/, must change its named case's exit.
usage: python3 tests/emulator_runs/cold_g28_check_selftest.py
The za count is also checked through za_check() imported, as a print's gate takes it, and the count the Z homings owe
through zdown_homings() on synthetic klippy.log state lines.
"""
import contextlib, datetime, json, os, subprocess, sys, tempfile, time
from pathlib import Path

CHECK = Path(__file__).with_name('cold_g28_check.py')
R = 0.08
SAID = '[INFO] 2026-10-09 18:20:00,000 [root] [gcode:respond_info:453] '
CONFIGURED = "[INFO] 2026-10-09 18:00:00,000 [root] [mcu:_connect:907] Configured MCU 'mcu' (3325 moves)"
TOO_CLOSE = "[INFO] 2026-10-09 18:00:00,000 [root] [serialhdl:handle_output:313] mcu 'mcu': #output: Timer too close"
INFO = '[PRES_CHECK_INFO_CH0]min=119970, max=150030, avg=120609, dif=30060, len=14376'
ZA = 'za1:306.0 za2:24.0225 z_max:330.0225'
KLIPPY = [CONFIGURED, *[SAID + s for s in (
    'temp_pos:0.2595343589782715', INFO, '[PRES_CHECK_STA_CH0]SUCCESS: Strain gauge dynamic detection passed.',
    'ZDOWN ret:0', '[PRES_BEST_CH0]best_indx=58 best_time=-0.004 tri_time=0.000',
    '[PROBE_STEP_INFO]step_bst_indx=53 bst_zoft=0.018', ZA)]]
PLANT = 'mcu/gpioPortB.plant: edges x 2102 y 2000, TIM3 counts x 2102 y 2000, carriage 175.637 174.363 mm'
IWDG = '{}/sysbus: [cpu: 0x11B3E] WriteDoubleWord to non existing peripheral at 0x40003000, value 0x5555.'
RENODE = [*[IWDG.format(board) for board in ('motor_x', 'motor_y') for _ in range(2)],
          'mcu/gpioPortB.plant: wiper on: carriage 161.0001 374.3370 mm', PLANT]
M114 = 'X:175.000 Y:175.000 Z:5.000 E:0.000'
SCRIPT = [{'method': 'gcode/script', 'params': {'script': 'G28'}}, {'result': {}},
          {'method': 'gcode/script', 'params': {'script': 'M114'}}, {'output': M114}, {'result': {}}]


ZBOOT = [IWDG.format(board) for board in ('motor_z', 'motor_z1') for _ in range(2)]
ALL = ('motor_x', 'motor_y', 'motor_z', 'motor_z1')
ILLEGAL_Z1 = 'motor_z1/cpu: [cpu: 0x11B40] Illegal instruction'


def run(klippy=KLIPPY, renode=RENODE, script=SCRIPT, cfg='[prtouch_v3]\npres_cfg_regs: 60\n', behind=0.0, boards=()):
    return {'klippy': klippy, 'renode': renode, 'script': script, 'cfg': cfg, 'behind': behind, 'boards': boards}


def write(tmp, case):
    """The run dir: klippy's start (command.txt's mtime) 100 s ago, then five paced seconds of mcu.renode.log, each
    1/r host s long, the third `behind` slower, and the pacer's final line."""
    start = time.time() - 100
    (tmp / 'command.txt').write_text('klippy\n')
    os.utime(tmp / 'command.txt', (start, start))
    stamps = [start + 10 + i / R + (case['behind'] / R if i >= 3 else 0) for i in range(5)]
    pacer = [f'[{datetime.datetime.fromtimestamp(t):%H:%M:%S.%f}'[:-2] + f'] [INFO] mcu/gpioPortB.pacer: virtual '
             f'{i + 1}.0 s, host {i / R:.1f} s: 0 of 100 syncs behind' for i, t in enumerate(stamps)]
    (tmp / 'mcu.renode.log').write_text('\n'.join([*pacer, *case['renode'],
                                                   'mcu/gpioPortB.pacer: ratio 0.08: 500 syncs']) + '\n')
    os.utime(tmp / 'mcu.renode.log', (stamps[-1] + 1, stamps[-1] + 1))
    (tmp / 'klippy.log').write_text('\n'.join(case['klippy']) + '\n')
    (tmp / 'config').mkdir()
    (tmp / 'config/printer.cfg').write_text(case['cfg'])
    (tmp / 'userland').mkdir()
    (tmp / 'userland/gcode.jsonl').write_text(''.join(json.dumps(r) + '\n' for r in case['script']))


def said_replaced(old, new):
    """KLIPPY with one respond_info line replaced, asserting it is there so the case cannot be a no-op."""
    assert KLIPPY.count(SAID + old) == 1, old
    return [SAID + new if line == SAID + old else line for line in KLIPPY]


CASES = [
    # (name, run, exit status)
    ('base', run(), 0),
    ('PRES_CHECK dif under pres_chk_hold', run(klippy=said_replaced(INFO, INFO.replace('dif=30060', 'dif=14999'))), 1),
    ("pres_chk_hold from the run's printer.cfg", run(cfg='[prtouch_v3]\npres_chk_hold: 40000\n'), 1),
    ('no SUCCESS line', run(klippy=[line for line in KLIPPY if 'PRES_CHECK_STA' not in line]), 1),
    ('ZDOWN ret:0 missing', run(klippy=said_replaced('ZDOWN ret:0', 'ZDOWN ret:-1')), 1),
    ('two za lines', run(klippy=[*KLIPPY, SAID + ZA]), 1),
    ('Timer too close before config', run(klippy=[TOO_CLOSE, *KLIPPY]), 0),
    ('Timer too close after config', run(klippy=[*KLIPPY, TOO_CLOSE]), 1),
    ('a PR_ERR key', run(klippy=[*KLIPPY, SAID + '{"code":"key762", "msg":"Shutdown due to PR_ERR_CODE_PRES_NOT'
                                                 '_BE_SENSED", "values":[0]}']), 1),
    ('G28 answered with an error', run(script=[SCRIPT[0], {'error': {'message': 'Homing failed'}}, *SCRIPT[2:]]), 1),
    ('plant end off by 0.1 mm', run(renode=[*RENODE[:-1], PLANT.replace('175.637', '175.737')]), 1),
    ('plant edges against TIM3 counts', run(renode=[*RENODE[:-1], PLANT.replace('counts x 2102', 'counts x 2101')]), 1),
    ('a board started twice', run(renode=[IWDG.format('motor_x'), *RENODE]), 1),
    ('a pacer second 2 % behind', run(behind=0.02), 1),
    ('z and z1 named, each started once', run(renode=[*RENODE, *ZBOOT], boards=ALL), 0),
    ('z1 named, never started', run(renode=[*RENODE, *ZBOOT[:2]], boards=ALL), 1),
    ("z named alone, an illegal instruction on z1 is not z's",
     run(renode=[*RENODE, *ZBOOT, ILLEGAL_Z1], boards=('motor_z',)), 0),
]
MUTANTS = [  # (the rule, its text in cold_g28_check.py, the text with it taken out, the case that must then fail)
    ('the boards named are checked', 'tuple(sys.argv[3:]) or BOARDS', 'BOARDS', 'z1 named, never started'),
    ('the default stays x and y', "BOARDS = ('motor_x', 'motor_y')", "BOARDS = ('motor_y',)", 'a board started twice'),
    ("a board's lines are its own", r"{re.escape(board)}/[^\n]*Illegal", r"{re.escape(board)}[^\n]*Illegal",
     "z named alone, an illegal instruction on z1 is not z's"),
]


@contextlib.contextmanager
def mutated(old, new):
    """cold_g28_check.py with old replaced by new, in a scratch mirror of tests/: its siblings and emulator/ linked, as
    it imports plant_end beside it and finds pacer_lag.py by its own path."""
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / 'emulator').symlink_to(CHECK.resolve().parents[1] / 'emulator')
        (root / 'emulator_runs').mkdir()
        for path in CHECK.resolve().parent.iterdir():
            if path.name not in (CHECK.name, '__pycache__'):
                (root / 'emulator_runs' / path.name).symlink_to(path)
        (root / 'emulator_runs' / CHECK.name).write_text(CHECK.read_text().replace(old, new))
        yield root / 'emulator_runs' / CHECK.name


def status(case, check):
    with tempfile.TemporaryDirectory() as tmp:
        write(Path(tmp), case)
        return subprocess.run([sys.executable, check, tmp, str(R), *case['boards']], capture_output=True,
                              text=True).returncode

sys.path.insert(0, str(CHECK.parent))
import cold_g28_check

# imported, as a print's gate calls them: za_check at the count zdown_homings gives
STATE = '[INFO] [gcode:respond_info:453] is_already_zodwn:{} zdown_switch_enable:{}\n'
G29 = '[INFO] [z_align:cmd_ZDOWN:261] ZDOWN G29_flag is True, set zmax:[175.0, 175.0, 360.0, 0.0]\n'


def owed(*lines, pins='PA15, PA8', dumps=1):
    homings, fault = cold_g28_check.zdown_homings(f'[z_align]\nendstop_pin_z = {pins}\n\n' * dumps + ''.join(lines))
    return [h[2] for h in homings], fault


IMPORTED = [
    ('zdown_homings: a cold G28 under G29_flag owes its save config twin, the switched G28 Z too, the plain one none',
     owed(STATE.format('False', 0), G29, STATE.format('True', 1), G29, STATE.format('True', 0)), ([2, 2, 0], None)),
    ("zdown_homings: G29's line in the next homing's span is not this one's",
     owed(STATE.format('False', 0), STATE.format('True', 0), G29), ([1, 0], None)),
    ('zdown_homings: one pin, so the cold G28 homes plainly, unless ZDOWN_SWITCH set its flag',
     owed(STATE.format('False', 0), STATE.format('False', 1), pins='PA15'), ([0, 1], None)),
    ('zdown_homings: pins over continuation lines, counted as configfile splits them',
     owed(STATE.format('False', 0), pins='PA15,\n\tPA8'), ([1], None)),
    ('zdown_homings: two config dumps that agree', owed(STATE.format('False', 0), dumps=2), ([1], None)),
    ('zdown_homings: two that disagree',
     cold_g28_check.zdown_homings('[z_align]\nendstop_pin_z = PA15\n\n[z_align]\nendstop_pin_z = PA15, PA8\n\n'
                                  + STATE.format('False', 0)),
     ([], 'the config dumps disagree on [z_align] endstop_pin_z: [1, 2] pins')),
    ('zdown_homings: a state line cut short', owed(STATE.format('False', '')),
     ([], 'a malformed Z homing state line: is_already_zodwn:False zdown_switch_enable:')),
    ('zdown_homings: a flag of 5000 digits, past int()\'s limit, read as malformed',
     (owed(STATE.format('True', '1' * 5000))[1] or '').startswith('a malformed Z homing state line: '), True),
    ('zdown_homings: no state line, no fault', owed(), ([], None)),
    ('za_check: two za lines where two are due', cold_g28_check.za_check([ZA, ZA], 2)[0][1], True),
    ('za_check: two za lines where one is due', cold_g28_check.za_check([ZA, ZA])[0][1], False),
    ('za_check: one za line where two are due', cold_g28_check.za_check([ZA], 2)[0][1], False)]
failed = 0
for name, got, want in IMPORTED:
    failed += got != want
    print(f'{"ok  " if got == want else "FAIL"} {name}: {got} (want {want})')
for name, case, want in CASES:
    code = status(case, CHECK)
    failed += code != want
    print(f'{"ok  " if code == want else "FAIL"} {name}: exit {code} (want {want})')
text = CHECK.read_text()
for rule, old, new, name in MUTANTS:
    _, case, want = next(c for c in CASES if c[0] == name)
    with mutated(old, new) as mutant:
        code = status(case, mutant)
    ok = text.count(old) == 1 and code != want
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} exit {code} under it (want not {want})')
sys.exit(failed > 0)
