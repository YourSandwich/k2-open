"""Check one live homing run from cold (gcode/g28.gcode under K2_BOOT_SENSORLESS); exit 1 when a check fails.
usage: cold_g28_check.py <run dir> <r> [<board>...]   (r: its K2_BOOT_PACE; boards motor_x motor_y unless named)
Judged: pacer_lag.py over the whole run; G28 and M114 answered; in klippy.log no PR_ERR (key76x, 'Shutdown due to'),
key21-23, 'Homing failed', MCU shutdown, lost communication or 'Timer too close' after the last 'Configured MCU';
ZDOWN ret:0; one za line; each PRES_CHECK_INFO dif >= pres_chk_hold with its SUCCESS; one M114; plant_end.py;
each board started once (two IWDG key writes, no illegal instruction). Each check group returns (name, ok, detail)."""
import json, re, subprocess, sys
from pathlib import Path
from plant_end import plant_end

PACER_LAG = Path(__file__).resolve().parent.parent / 'emulator' / 'pacer_lag.py'
PRES_CHECK_INFO = re.compile(r'\[PRES_CHECK_INFO_CH(\d+)\]min=(-?\d+), max=(-?\d+), avg=(-?\d+), dif=(-?\d+), '
                             r'len=(\d+)$')
ZDOWN_STATE = re.compile(r'\[gcode:respond_info:\d+\] is_already_zodwn:([^\n]*)')
STATE = re.compile(r'(True|False) zdown_switch_enable:(-?\d{1,9})')
# the [z_align] section of a config dump (configfile.py log_config, ConfigParser's 'key = value' lines, a value's
# further lines tab-indented) and its endstop_pin_z
Z_ALIGN = re.compile(r'^\[z_align\]\n((?:[^\n]+\n)*)', re.M)
PINS = re.compile(r'^endstop_pin_z = ([^\n]*(?:\n\t[^\n]*)*)', re.M)
G29_TWIN = 'ZDOWN G29_flag is True'  # cmd_ZDOWN's log line when G29_flag is set (z_align.py:261)
BOARDS = ('motor_x', 'motor_y')


def said(klippy):
    """klippy.log's respond_info texts, in order."""
    return re.findall(r'\[gcode:respond_info:\d+\] ([^\n]*)', klippy)


def answered(records, scripts=('G28', 'M114')):
    replies, sent = {}, None
    for record in records:
        if record.get('method') == 'gcode/script':
            sent = record['params']['script']
        elif sent and {'result', 'error', 'timeout', 'closed', 'not_ready'} & record.keys():
            replies[sent], sent = record, None
    return [(f'{script} answered', 'result' in replies.get(script, {}), json.dumps(replies.get(script))[:200])
            for script in scripts]


def log_checks(klippy):
    checks = []
    for pattern in (r'key76\d|Shutdown due to', r'key2[123]', r'Homing failed', r"MCU '\w+' shutdown",
                    r'Lost communication'):
        hits = re.findall(rf'[^\n]*(?:{pattern})[^\n]*', klippy)
        checks.append((f'no {pattern!r}', not hits, hits[0][:200] if hits else ''))
    after_config = klippy[klippy.rfind('Configured MCU'):].count('Timer too close')
    return checks + [("no 'Timer too close' after config", after_config == 0,
                      f'{after_config} after, {klippy.count("Timer too close") - after_config} before')]


def zdown_check(texts):
    return [('ZDOWN ret:0', 'ZDOWN ret:0' in texts,
             next((s for s in texts if s.startswith('ZDOWN ret')), 'no ZDOWN ret line'))]


def pres_checks(run, texts):
    hold = re.search(r'^pres_chk_hold\s*[:=]\s*(\d+)', (run / 'config/printer.cfg').read_text(errors='replace'), re.M)
    hold = int(hold[1]) if hold else 15000  # stock's default, prtouch_v3_wrapper.py:65
    info = [m for s in texts for m in [PRES_CHECK_INFO.match(s)] if m]
    checks = [('PRES_CHECK_INFO present', bool(info), f'{len(info)} lines')]
    for m in info:
        checks += [(f'CH{m[1]} dif >= pres_chk_hold {hold}', int(m[5]) >= hold, m[0]),
                   (f'CH{m[1]} SUCCESS',
                    f'[PRES_CHECK_STA_CH{m[1]}]SUCCESS: Strain gauge dynamic detection passed.' in texts, '')]
    return checks


def zdown_homings(klippy):
    """Each Z homing's ZDOWN as stock's cmd_G28 decides it (homing.py:411-440; z_align.py:53-63, :110-111) and the za
    lines it owes (2 with G29_flag True, homing.py:421, 438; 1 for another ZDOWN; 0 plain): [(state, ZDOWN, owed)]
    and None, or [] and the fault: a malformed state line, no endstop_pin_z, or config dumps that disagree on it."""
    states = list(ZDOWN_STATE.finditer(klippy))
    if not states:
        return [], None
    pins = {min(len(m[1].replace('\n\t', '\n').split(',')), 8)
            for section in Z_ALIGN.finditer(klippy) for m in [PINS.search(section[1])] if m}
    if not pins:
        return [], 'Z homing state lines, and no [z_align] endstop_pin_z in a config dump'
    if len(pins) > 1:
        return [], f'the config dumps disagree on [z_align] endstop_pin_z: {sorted(pins)} pins'
    pin_len, = pins
    homings = []
    for state, end in zip(states, [s.start() for s in states[1:]] + [len(klippy)]):
        m = STATE.fullmatch(state[1])
        if not m:
            return [], f'a malformed Z homing state line: is_already_zodwn:{state[1][:80]}'
        zdown = (m[1] == 'False' and pin_len != 1) or int(m[2]) == 1
        owed = (2 if G29_TWIN in klippy[state.end():end] else 1) if zdown else 0
        homings.append((f'is_already_zodwn:{state[1]}', zdown, owed))
    return homings, None


def za_check(texts, count=1):
    """count za lines: as many as the Z homings owe (zdown_homings), one for a cold G28 alone."""
    za = [s for s in texts if re.match(r'(?:save config )?za1:\S+ za2:\S+ z_max:\S+$', s)]
    return [('probe result (za line)', len(za) == count, '; '.join(za))]


def m114_check(records):
    m114 = [record['output'] for record in records if str(record.get('output', '')).startswith('X:')]
    return [('M114', len(m114) == 1, '; '.join(m114))]


def board_checks(renode, boards=BOARDS):
    checks = []
    for board in boards:
        iwdg = len(re.findall(rf'{re.escape(board)}/sysbus[^\n]*0x40003000, value 0x5555', renode))
        illegal = len(re.findall(rf'{re.escape(board)}/[^\n]*Illegal instruction', renode))
        checks.append((f'{board} started once', iwdg == 2 and illegal == 0,
                       f'{iwdg} start-up IWDG key writes, {illegal} illegal'))
    return checks


def main():
    run, r, boards = Path(sys.argv[1]), sys.argv[2], tuple(sys.argv[3:]) or BOARDS
    klippy = (run / 'klippy.log').read_text(errors='replace')
    renode = (run / 'mcu.renode.log').read_text(errors='replace')
    texts = said(klippy)
    records = [json.loads(line) for line in (run / 'userland/gcode.jsonl').read_text().splitlines()]
    failed = []

    def check(name, ok, detail=''):
        print(f'{"ok  " if ok else "FAIL"} {name}{": " + detail if detail else ""}')
        if not ok:
            failed.append(name)

    p = subprocess.run([sys.executable, PACER_LAG, run, r], capture_output=True, text=True)
    print(p.stdout.strip())
    check('pacer_lag', p.returncode == 0, p.stdout.strip().splitlines()[-1] if p.stdout.strip() else p.stderr.strip())
    for c in answered(records) + log_checks(klippy) + zdown_check(texts) + pres_checks(run, texts):
        check(*c)
    print('     temp_pos:', [s for s in texts if s.startswith('temp_pos:')])
    for line in re.findall(r'plant: (wiper (?:on|off): [^\n]*)', renode):
        print('     ', line)
    for c in za_check(texts):
        check(*c)
    print('     knees:', [s for s in texts if s.startswith('[PRES_BEST_CH')])
    print('     overtravel:', [z for s in texts if s.startswith('[PROBE_STEP_INFO]')
                                  for z in re.findall(r'bst_zoft=\S+', s)])
    for c in m114_check(records) + plant_end(renode, records) + board_checks(renode, boards):
        check(*c)
    print('FAIL: ' + ', '.join(failed) if failed else 'all checks pass')
    sys.exit(bool(failed))


if __name__ == '__main__':
    main()
