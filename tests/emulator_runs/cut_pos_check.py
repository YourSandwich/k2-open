"""Check one live cutter-calibration run (gcode/calibrate_g28xy.gcode): MOTOR_CHECK_CUT_POS read the x board's stall
mode, set mode 3 and restored it, with kp 300 written before and 100 after; it saved a cut_pos_x inside the unit's own
results; no cutter or homing key and no shutdown; every script line answered; the plant's end matches klippy's
(plant_end.py). With --cold, for CALIBRATE_CUT_POS from a cold start, the cold G28 before it as well: the cold homing's
run checks (cold_g28_check.py). Prints the lever's counts. Exit 1 when a check fails.

usage: tests/emulator_runs/cut_pos_check.py [--cold] <run dir>   (a script-mode run: its userland/gcode.jsonl is read too)
"""
import json, re, sys
from pathlib import Path
from cold_g28_check import board_checks, log_checks, pres_checks, said, za_check, zdown_check
from plant_end import plant_end

UNIT = (-7.90, -7.40)  # one printer's own calibration results
KEYS = re.compile(r'"code":\s*"key(85[456]|866|2[123])"')

cold = sys.argv[1] == '--cold'
run = Path(sys.argv[1 + cold])
klippy = (run / 'klippy.log').read_text(errors='replace')
log = klippy.splitlines()


def first(pattern, start=0):
    """Index and match of the first line from start that matches pattern, else (None, None)."""
    for i in range(start, len(log)):
        m = re.search(pattern, log[i])
        if m:
            return i, m
    return None, None


checks = []
i_read, read = first(r"get_stall_mode motor_9:b'\\x0(\d)'")
checks.append(('stall mode read, 2', read is not None and read[1] == '2', read and read[0]))
kp = [m[1] for line in log[:i_read or 0] for m in [re.search(r"写入成功:b'F' value:([\d.]+)", line)] if m]
checks.append(('kp 300 the last acknowledged before the check', kp[-1:] == ['300.0'], kp[-1:]))
i_set, _ = first(r"set_stall_mode motor_8:1: send:b'\\x03' recv:b'\\x03'", i_read or 0)
checks.append(('mode 3 set', i_set is not None, i_set))
i_pos, pos = first(r'final pos:.* x:(-?[\d.]+) cut_pos_offset:([\d.]+) cut_pos:.*=(-?[\d.]+)$', i_set or 0)
cut = float(pos[3]) if pos else None
checks.append((f'cut_pos_x in {UNIT[0]}..{UNIT[1]}', cut is not None and UNIT[0] <= cut <= UNIT[1],
               pos and f'hit {pos[1]} + {pos[2]} = {cut}'))
i_save, save = first(r'save_config: set \[box\] cut_pos_x = (-?[\d.]+)$', i_pos or 0)
saved = save is not None and cut is not None and float(save[1]) == round(cut, 2)
i_written, _ = first(r'SAVE_CONFIG to ', i_save or 0)
checks.append(('cut_pos_x saved', saved and i_written is not None, save and save[1]))
i_back, _ = first(r"set_stall_mode motor_81: send:b'\\x02' recv:b'\\x02'", i_pos or 0)
checks.append(('mode 2 restored', i_back is not None, i_back))
i_kp100, _ = first(r"写入成功:b'F' value:100\.0", i_back or 0)
checks.append(('kp 100 acknowledged after the check', i_back is not None and i_kp100 is not None, i_kp100))
keys = sorted({m[0] for line in log for m in [KEYS.search(line)] if m})
checks.append(('no cutter or homing key', not keys, keys))
shutdown = [line for line in log if 'Transition to shutdown state' in line]
checks.append(('no shutdown', not shutdown, len(shutdown)))
record = [json.loads(line) for line in open(run / 'userland' / 'gcode.jsonl')]
asked = sum(1 for e in record if e.get('method') == 'gcode/script')
answered = sum(1 for e in record if 'result' in e) - 1  # the subscribe_output request's result
failed = [e for e in record if {'error', 'timeout', 'closed'} & e.keys()]
checks.append(('every script line answered', not failed and answered == asked, f'{answered}/{asked}'))
renode = (run / 'mcu.renode.log').read_text(errors='replace')
checks += plant_end(renode, record)
if cold:
    texts = said(klippy)
    checks += log_checks(klippy) + zdown_check(texts) + pres_checks(run, texts) + za_check(texts) + board_checks(renode)

counts = re.search(r'cutter: (\d+) presses, (\d+) cuts', renode)
for name, ok, detail in checks:
    print(f'{"ok  " if ok else "FAIL"} {name}: {detail}')
print('lever:', f'{counts[1]} presses, {counts[2]} cuts' if counts else 'no counts')
sys.exit(0 if all(ok for _, ok, _ in checks) else 1)
