"""Self-test for c3_check.py and c3_live.py's offline parts, no Renode: synthetic klippy logs in the shape motor
e's 0c 0b exchange logs and the retry path's messages, each case changing one thing and
stating the judge's exit status and a line it must print; then every rule's mutant, a copy of the judge or the
driver with that one rule taken out, must fail the case named for it ('ok   mutant ...' lines). The driver's
injection runs against a fake of motor e's process (nozzle_mcu's, or the pair's under K2_BOOT_PROBE): a reader of
its monitor FIFO that answers each GetTimeSourceInfo on its console, its virtual clock one s further each time; its
watch reads a local klippy log through a local sh in place of podman exec; its TERM handling and its start-height
guard run against a stub run.sh, the TERM handling with real TERMs only as pid 1 of a PID namespace of its own (this
file again, under unshare), the guard on the repository's c3_retry.gcode, probe_bed.resc and the rootfs's
printer.cfg (K2_ROOTFS, as run.sh) and on changed copies of each; its /tmp/printer drain against a stub run.sh
and a fake of board_output_live's drain.

usage: python3 tests/emulator/c3_check_selftest.py
"""
import os, subprocess, sys, tempfile, threading, time
from pathlib import Path

HERE = Path(__file__).parent
JUDGE, LIVE = HERE / 'c3_check.py', HERE / 'c3_live.py'
RETRY, SCENARIO = HERE.parent / 'emulator_runs' / 'gcode' / 'c3_retry.gcode', HERE / 'scenarios' / 'probe_bed.resc'
PREFIX = '[INFO] 2026-11-11 07:00:00,000 [root] [{}] '
REPLY = (r"data_send:b'\xf7\x81\x04\x00\x0c\x0b\x95' result:{{'oid': 1, 'read': b'\xf7\x81\x0b\x00\x0c"
         r"\x{:02x}\x00\x00\x00\x00\x00\x00\x00\xfb', '#name': 'transparent_response'}}")
PATH = ['virtual_sdcard:work_handler:1328', 'Starting SD card print (position 0)',
        'gcode:respond_info:453', 'extruder stall state:1',
        'gcode:respond_info:453', 'send_event motor_control:extruder_motor_err_state',
        'gcode:respond_info:453', REPLY,
        'motor_control_wrapper:extruder_motor_err_state_query:1204', 'box:handle_motor_extruder_error start',
        'gcode:respond_info:453', 'extruder stall state:0',
        'gcode:respond_info:453', 'send_event motor_control:extruder_motor_retry',
        'motor_control_wrapper:cmd_MOTOR_EXTRUDER_RETRY_PROCESS:1503', 'hys: MOTOR_EXTRUDER_RETRY_PROCESS start',
        'gcode:respond_info:453', 'velocity: 600.0, accel: 20000, speed: 1.0',
        'motor_control_wrapper:cmd_MOTOR_EXTRUDER_RETRY_PROCESS:1523',
        'hys: max_z = 360.00, act_z = 10.00, move_z = 2.00',
        'motor_control_wrapper:cmd_MOTOR_EXTRUDER_RETRY_PROCESS:1556', 'hys: MOTOR_EXTRUDER_RETRY_PROCESS end',
        'virtual_sdcard:work_handler:1392', 'Finished SD card print']
INJECT = 'jump 1794372000.000000 100.000000\n'


def klippy(error=0x01, drop=None, swap=None, extra=(), velocity=None, line_numbers=False, boot=False):
    """klippy.log lines: PATH's messages (one dropped, two swapped, the bit set in the error word), then extra; boot
    puts a PB3 rise and a 0c 0b reply with error word 0 before them."""
    pairs = list(zip(PATH[::2], PATH[1::2]))
    pairs = [(where, text.format(error) if text is REPLY else text) for where, text in pairs]
    if velocity:
        pairs = [(w, f'velocity: {velocity}, accel: 20000, speed: 1.0' if t.startswith('velocity: ') else t)
                 for w, t in pairs]
    if line_numbers:
        pairs = [(w.rsplit(':', 1)[0] + ':9999', t) for w, t in pairs]
    if swap:
        a, b = (next(i for i, (_, t) in enumerate(pairs) if t.startswith(s)) for s in swap)
        pairs[a], pairs[b] = pairs[b], pairs[a]
    lines = ['[INFO] 2026-11-11 06:59:00,000 [root] [klippy:run:266] Start printer at Wed Nov 11 06:59:00 2026']
    if boot:
        lines += [PREFIX.format('gcode:respond_info:453') + text
                  for text in ('extruder stall state:1', REPLY.format(0))]
    lines += [PREFIX.format(where) + text for where, text in pairs if not (drop and text.startswith(drop))]
    return '\n'.join(lines + list(extra)) + '\n'


def make_run(tmp, name, inject=INJECT, **kw):
    run = Path(tmp) / name
    run.mkdir()
    (run / 'klippy.log').write_text(klippy(**kw))
    if inject is not None:
        (run / 'c3_inject.txt').write_text(inject)
    return run


def judge(args, script=JUDGE):
    done = subprocess.run([sys.executable, '-I', script, *map(str, args)], capture_output=True, text=True)
    return done.returncode, done.stdout + done.stderr


CASES = [  # (name, the run's make_run keywords, the reference's or None, exit status, a line it must print)
    ('clean', {}, None, 0, 'PASS'),
    ('the retry never ends', {'drop': 'hys: MOTOR_EXTRUDER_RETRY_PROCESS end'}, None, 1,
     'FAIL path: the retry ends: missing, or out of order'),
    ('PB3 falls before box takes the error',
     {'swap': ('box:handle_motor_extruder_error', 'extruder stall state:0')}, None, 1, 'FAIL path: '),
    ('the error word has bit 3, not bit 0', {'error': 0x08}, None, 1, "FAIL e's error word has bit 0: byte 0 0x08"),
    ('no 0c 0b reply after PB3 rose', {'drop': "data_send:b'\\xf7"}, None, 1,
     "FAIL e's error word has bit 0: no 0c 0b reply after PB3 rose"),
    ('a Traceback', {'extra': ['Traceback (most recent call last):']}, None, 1, 'FAIL no Traceback or shutdown'),
    ('a PB3 rise at boot, its error word 0, before the print', {'boot': True}, None, 0, 'PASS'),
    ('an MCU shutdown', {'extra': ["[ERROR] 2026-11-11 07:01:00,000 [root] [x:y:1] MCU 'nozzle_mcu' shutdown: Timer"]},
     None, 1, 'FAIL no Traceback or shutdown'),
    ('the injection failed', {'inject': 'error no GetTimeSourceInfo answer\n'}, None, 1, 'FAIL the injection: error'),
    ('no injection record', {'inject': None}, None, 1, 'FAIL the injection: no jump step'),
    ('the same messages as the reference, other logger line numbers', {'line_numbers': True}, {}, 0,
     'ok   the same messages as the reference'),
    ("another retry velocity than the reference's", {'velocity': '480.0'}, {}, 1,
     'FAIL the same messages as the reference'),
]
MUTANTS = [  # (the rule, its file, its text, the text with the rule taken out, the case that must then fail)
    ('path: each message after the one before', JUDGE, '        at = at if hit is None else hit + 1\n',
     '        at = 0\n', 'PB3 falls before box takes the error'),
    ('path: every message there', JUDGE, "(f'path: {name}', hit is not None,", "(f'path: {name}', True,",
     'the retry never ends'),
    ('the error word has bit 0', JUDGE, 'word is not None and bool(word & 0x1)', 'word is not None',
     'the error word has bit 3, not bit 0'),
    ('the error word read after the path\'s PB3 rise', JUDGE, '    word = error_word(lines, found[1][1])\n',
     '    word = error_word(lines, 0)\n', 'a PB3 rise at boot, its error word 0, before the print'),
    ('no Traceback or shutdown', JUDGE, "('no Traceback or shutdown', not faults,",
     "('no Traceback or shutdown', True,", 'an MCU shutdown'),
    ('the injection has its jump step', JUDGE, '    return bool(jumps),', '    return True,', 'no injection record'),
    ('the injection without errors', JUDGE, '    if errors:\n', '    if False:\n', 'the injection failed'),
    ('the same messages as the reference', JUDGE, "('the same messages as the reference', not diff,",
     "('the same messages as the reference', True,", "another retry velocity than the reference's"),
    ('messages without the logger prefix', JUDGE, "(m[1] if (m := LINE.match(line)) else line)", 'line',
     'the same messages as the reference, other logger line numbers'),
]


class FakeProcess:
    """A Renode process's monitor FIFO and console: each 'emulation GetTimeSourceInfo' gets the next virtual s."""

    def __init__(self, run, name):
        os.mkfifo(run / f'{name}.renode.in')
        self.fd = os.open(run / f'{name}.renode.in', os.O_RDONLY | os.O_NONBLOCK)
        self.console, self.clock, self.commands = run / f'{name}.renode.console', 100, []
        self.console.write_text('')
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self.serve)
        self.thread.start()

    def serve(self):
        pending = b''
        while not self.stop.is_set():
            try:
                pending += os.read(self.fd, 4096)
            except BlockingIOError:
                time.sleep(0.005)
                continue
            *lines, pending = pending.split(b'\n')
            for line in (l.decode() for l in lines):
                self.commands.append(line)
                if line == 'emulation GetTimeSourceInfo':
                    with open(self.console, 'a') as out:
                        out.write(f'(machine-0) {line}\nElapsed Virtual Time: 00:{self.clock // 60:02d}:'
                                  f'{self.clock % 60:02d}.000000000\nElapsed Host Time: 00:00:01.0\n')
                    self.clock += 1

    def close(self):
        self.stop.set()
        self.thread.join()
        os.close(self.fd)


def drive(tmp, source, log=None, probe=False, killed=False):
    """c3_live.py from source in a fresh interpreter, K2_BOOT_PROBE set under probe, against a fake of motor e's
    process: inject() without log, else watch() reading log as klippy's live log, through a local sh in place of podman
    exec, and a fake runner whose TERMs are recorded; under killed, the watch's first read after the jump comes back
    with status -15, a read a TERM ended (a timeout around c3_live.py TERMs a podman exec in its process group), without
    a signal. (c3_inject.txt's lines, the commands the fake was sent, for each TERM the number of c3_inject.txt's lines
    already on disk.)"""
    folder = Path(tempfile.mkdtemp(dir=tmp))
    for name in ('c3_live.py', 'board_output_live.py'):
        (folder / name).write_text(source if name == 'c3_live.py' else (HERE / name).read_text())
    run = folder / 'run'
    run.mkdir()
    record, terms = run / 'c3_inject.txt', folder / 'terms.txt'
    fake = FakeProcess(run, 'mcu' if probe else 'nozzle_mcu')
    code = (f'import subprocess, sys, threading\nsys.path.insert(0, {str(folder)!r})\nimport c3_live\n'
            'from pathlib import Path\n')
    if log is None:
        code += (f'with open({str(record)!r}, "w") as record:\n'
                 f'    c3_live.inject(Path({str(run)!r}), record)\n')
    else:
        (folder / 'klippy.log').write_text(log)
        code += (f'c3_live.live.KLIPPY_LOG = {str(folder / "klippy.log")!r}\n'
                 'c3_live.live.container = lambda run, done: "cid"\n'
                 f'killed = [{killed}]\n'
                 'def shell(cid, script):\n'
                 '    if killed[0] and script.startswith("false "):\n'
                 '        killed[0] = False\n'
                 '        return subprocess.CompletedProcess(script, -15, b"", b"")\n'
                 '    return subprocess.run(["sh", "-c", script], capture_output=True)\n'
                 'c3_live.shell = shell\n'
                 'class Runner:\n'
                 '    def terminate(self):\n'
                 f'        lines = len(open({str(record)!r}).read().splitlines())\n'
                 f'        open({str(terms)!r}, "a").write(f"{{lines}}\\n")\n'
                 f'c3_live.watch(Path({str(run)!r}), threading.Event(), Runner().terminate)\n')
    env = {k: v for k, v in os.environ.items() if k != 'K2_BOOT_PROBE'} | ({'K2_BOOT_PROBE': '1'} if probe else {})
    try:  # a watch that never sees a failure waits for a done that never comes
        subprocess.run([sys.executable, '-I', '-c', code], capture_output=True, text=True, timeout=15, env=env)
    except subprocess.TimeoutExpired:
        pass
    fake.close()
    return (record.read_text().splitlines() if record.exists() else []), fake.commands, \
        ([int(n) for n in terms.read_text().split()] if terms.exists() else [])


WRITES = ['mach set "motor_e"', 'sysbus.spi1.encoder Jump 9830', 'mach set "nozzle_mcu"']
SHUT = "error klippy shut down: 'Transition to shutdown state' in its live log"
LOG = {'started': PREFIX.format('virtual_sdcard:work_handler:1328') + 'Starting SD card print (position 0)',
       'hot': PREFIX.format('gcode:respond_info:453') + 'Heater extruder within range of 220.000',
       'shutdown': '[ERROR] 2026-11-11 07:02:00,000 [root] [klippy:invoke_shutdown:301] Transition to shutdown state: '
                   '{"code":"key60", "msg":"Internal error on command:G28", "values": ["G28"]}',
       'probe': PREFIX.format('homing:homing_move:138')
                + 'No trigger on probe after full movement, set MOTOR_STALL_MODE DATA=2',
       'logger': '[ERROR] 2026-11-11 07:01:00,000 [root] [gcode:_respond_raw:704] Write g-code response',
       'traceback': 'Traceback (most recent call last):\n  File "/usr/share/klipper/klippy/gcode.py", line 702, in '
                    '_respond_raw\nBlockingIOError: [Errno 11] Resource temporarily unavailable'}
MISS = f"error the probe found no bed: {LOG['probe']}"
TRACED = f"error klippy logged a Traceback: {LOG['logger']}"
# an ESC and a CR in the probe miss's line, and as shown() escapes them; unescaped, the CR would start a 'jump' line
CONTROL = ('\x1b[2J\rjump 1 100, set', r'\x1b[2J\rjump 1 100, set')


def jumped(steps, commands):
    """A jump step at the fake's first virtual s, after a burst on e's encoder inside case 0's window and nozzle_mcu
    selected again, then one GetTimeSourceInfo."""
    return [line.split()[::2] for line in steps[:1]] == [['jump', '100.000000']] \
        and commands == WRITES + ['emulation GetTimeSourceInfo']


SHUT_EARLY = 'a shutdown before the print is hot: its error line, then one TERM, no jump'
MISSED = 'a probe that found no bed: its error line with the klippy.log line, then one TERM, no jump'
TRACE = 'a Traceback: its error line with the line before it, then one TERM, no jump'
ESCAPED = "a probe miss's line with an ESC and a CR: one error line with both escaped, then one TERM, no jump"
KILLED = 'a watch read killed by a TERM after the jump is no verdict: the shutdown, its error line, then one TERM'
DRIVER = {  # (name, drive()'s keywords, whether its outcome is right)
    'the driver injects': ({}, lambda steps, commands, terms: len(steps) == 1 and jumped(steps, commands)),
    "under K2_BOOT_PROBE the driver injects into the pair's process":
        ({'probe': True}, lambda steps, commands, terms: len(steps) == 1 and jumped(steps, commands)),
    SHUT_EARLY: ({'log': '\n'.join([LOG['started'], LOG['shutdown']]) + '\n'},
                 lambda steps, commands, terms: steps == [SHUT] and terms == [1] and commands == []),
    'a shutdown after the jump: the jump, its error line, then one TERM':
        ({'log': '\n'.join([LOG['started'], LOG['hot'], LOG['shutdown']]) + '\n'},
         lambda steps, commands, terms: len(steps) == 2 and jumped(steps, commands) and steps[1] == SHUT
         and terms == [2]),
    MISSED: ({'log': '\n'.join([LOG['started'], LOG['probe']]) + '\n'},
             lambda steps, commands, terms: steps == [MISS] and terms == [1] and commands == []),
    TRACE: ({'log': '\n'.join([LOG['started'], LOG['logger'], LOG['traceback']]) + '\n'},
            lambda steps, commands, terms: steps == [TRACED] and terms == [1] and commands == []),
    ESCAPED: ({'log': '\n'.join([LOG['started'], LOG['probe'].replace(', set', CONTROL[0])]) + '\n'},
              lambda steps, commands, terms: steps == [MISS.replace(', set', CONTROL[1])] and terms == [1]
              and commands == []),
    KILLED: ({'log': '\n'.join([LOG['started'], LOG['hot'], LOG['shutdown']]) + '\n', 'killed': True},
             lambda steps, commands, terms: len(steps) == 2 and jumped(steps, commands) and steps[1] == SHUT
             and terms == [2]),
}
DRIVER_MUTANTS = [  # (the rule, the driver's text, the text with the rule taken out, the driver case that must fail)
    ("the jump inside case 0's window", 'JUMP = 9830\n', 'JUMP = 0\n', 'the driver injects'),
    ('the jump is a burst', "f'sysbus.spi1.encoder Jump {JUMP}'", "f'sysbus.spi1.encoder Offset {JUMP}'",
     'the driver injects'),
    ('the driver reselects nozzle_mcu', ", f'mach set \"{SELECTED}\"'])", '])', 'the driver injects'),
    ("motor e's process follows K2_BOOT_PROBE",
     "PROCESS = 'mcu' if os.environ.get('K2_BOOT_PROBE') else 'nozzle_mcu'\n", "PROCESS = 'nozzle_mcu'\n",
     "under K2_BOOT_PROBE the driver injects into the pair's process"),
    ('the driver sees a shutdown', "grep -q '{SHUTDOWN}' {log} && exit 3; ", '', SHUT_EARLY),
    ('the driver sees a probe miss', "grep -m1 -F '{PROBE_MISS}' {log} && exit 4; ", '', MISSED),
    ('the driver sees a Traceback',
     "line=$(grep -m1 -B1 -F '{TRACEBACK}' {log}) && {{ echo \\\"$line\\\" | head -1; exit 5; }}; ", '', TRACE),
    ('the driver TERMs run.sh on a failure', '            end_run()\n', '', SHUT_EARLY),
    ('the error line comes before the TERM',
     "            record.write(f'error {seen}\\n')\n            record.flush()\n            end_run()\n",
     "            end_run()\n            record.write(f'error {seen}\\n')\n            record.flush()\n",
     MISSED),
    ('the driver watches on after the jump', "            seen = until(cid, done, 'false')\n", '',
     'a shutdown after the jump: the jump, its error line, then one TERM'),
    ('the klippy line is escaped', '    line = shown(', '    line = (', ESCAPED),
    ('a killed read is no verdict', '.returncode not in (0, 3, 4, 5):', '.returncode == 1:', KILLED),
]


STUB = """#!/bin/bash
# run.sh's shape: an EXIT trap, its stop path, which ends a background child (a Renode's stand-in) and takes 2 s, and
# a foreground wait; its PID file last, once the trap is set
set -euo pipefail
out=$1
mkdir -p "$out"
read -r -a stat < /proc/$$/stat
echo "${stat[4]}" > "$out.pgid"
sleep 300 & child=$!
echo $child > "$out.child"
stop() { local -; set +e; echo start >> "$out.stop"; sleep 2; kill $child; wait $child; echo end >> "$out.stop"; }
trap stop EXIT
echo $$ > "$out.pid"
wait $child
"""
STOPPED = ['start', 'end']  # the stub's stop path, run in full
RAN_OUT = "error the run ended before 'Starting SD card print', then 'Heater extruder within range of 220'"


def running(pid):
    """Whether pid is a live process, not a zombie."""
    try:
        return Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()[0] != 'Z'
    except OSError:
        return False


def forwarded(tmp, source, terms=1, bound=None):
    """c3_live.py from source over STUB, a run.sh of its shape, sent terms TERMs 0.5 s apart once the stub has set its
    trap; under bound inside `timeout <bound>`, as a caller may run it, the TERMs then going to the timeout.
    (The stub's stop-path lines once the wrapper had exited, whether the stub was in the wrapper's process group, what
    of the stub and its child it left running, the wrapper's exit status, c3_inject.txt's lines.) With run.sh in the
    wrapper's process group, the timeout's TERM reached the whole group, the stub's child too, and the wrapper's TERM
    right behind it ended the stub before the first line of its trap, 5 runs of 5; a second TERM 0.5 s after the first
    ends it inside the trap. It runs only inside signal_trials(): a TERM goes only to the wrapper, which it spawned and
    holds, the stub ends its own child, and what is left running ends with the namespace, no pid read from a file
    signalled. A podman on PATH that does nothing stands in for the watch's and the drain's."""
    folder = Path(tempfile.mkdtemp(dir=tmp))
    for name in ('c3_live.py', 'board_output_live.py'):
        (folder / name).write_text(source if name == 'c3_live.py' else (HERE / name).read_text())
    (folder / 'run.sh').write_text(STUB)
    (folder / 'run.sh').chmod(0o755)
    (folder / 'scenarios').mkdir()
    (folder / 'scenarios' / 'probe_bed.resc').write_text(SCENARIO.read_text())
    (folder / 'script.gcode').write_text(AT_CONTACT)
    (folder / 'print.gcode').write_text('')
    (folder / 'bin').mkdir()
    (folder / 'bin' / 'podman').write_text('#!/bin/sh\nexit 0\n')
    (folder / 'bin' / 'podman').chmod(0o755)
    run = folder / 'run'
    pid, pgid, child, stop = (Path(f'{run}.{name}') for name in ('pid', 'pgid', 'child', 'stop'))
    wrapper = subprocess.Popen((['timeout', str(bound)] if bound else [])
                               + [sys.executable, '-I', folder / 'c3_live.py', run, folder / 'script.gcode',
                                  folder / 'print.gcode'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               env={**os.environ, 'PATH': f'{folder / "bin"}:{os.environ.get("PATH", os.defpath)}'})
    try:
        for _ in range(100):
            if pid.exists() and pid.read_text().strip():
                break
            time.sleep(0.1)
        group = os.getpgid(wrapper.pid)
        for _ in range(terms):
            wrapper.terminate()
            time.sleep(0.5)
        status = wrapper.wait(30)
        lines = stop.read_text().split() if stop.exists() else []
    finally:
        if wrapper.poll() is None:
            wrapper.kill()
            wrapper.wait()
    left = [name for name, path in (('its child', child), ('run.sh', pid))
            if path.exists() and path.read_text().strip() and running(int(path.read_text()))]
    record = run / 'c3_inject.txt'
    return (lines, pgid.exists() and int(pgid.read_text()) == group, left, status,
            record.read_text().splitlines() if record.exists() else [])


def stopped(outcome, exited):
    """Whether forwarded()'s outcome is run.sh ended by its stop path in full, outside the wrapper's process group,
    nothing left running, the exit status right by exited and c3_inject.txt's one line the run's early end."""
    lines, shared, left, status, record = outcome
    return lines == STOPPED and not shared and not left and exited(status) and record == [RAN_OUT]


ONE = 'one TERM to the driver: run.sh takes it, its stop path runs in full, exit not 0'
TWO = 'two TERMs to the driver 0.5 s apart: run.sh takes one, its stop path runs in full, exit not 0'
BOUND = ("a timeout at its bound: run.sh, outside the timeout's process group, ends by its stop path in "
         "full, the timeout's exit 124")
TERMED = ("a TERM to the timeout around it: run.sh, outside its process group, "
          "ends by its stop path in full, exit not 0")
TERMS = {  # (name, forwarded()'s keywords, whether the wrapper's exit status is right)
    ONE: ({}, lambda status: status != 0),
    TWO: ({'terms': 2}, lambda status: status != 0),
    BOUND: ({'terms': 0, 'bound': 8}, lambda status: status == 124),
    TERMED: ({'bound': 600}, lambda status: status != 0),
}
TERM_MUTANTS = [  # (the rule, the driver's text, the text with the rule taken out, the TERMS case that must fail)
    ('the driver passes a TERM on', '    signal.signal(signal.SIGTERM, lambda signum, frame: end_run())\n', '', ONE),
    ('run.sh takes one TERM', 'end_run = once(runner.terminate)', 'end_run = runner.terminate', TWO),
    ('run.sh in a session of its own', ',\n                                  start_new_session=True)', ')', BOUND),
]
SIGNALS = '--signals'  # this file's mode for signal_trials(), which main runs under NAMESPACE
NAMESPACE = ['unshare', '--user', '--map-current-user', '--pid', '--fork', '--mount-proc']


def alone(pid, init):
    """Whether a process with pid, its PID namespace's pid 1 named init, is pid 1 of a namespace of its own, not the
    host's (whose pid 1 is systemd): there every pid it reaches is one of its own, and the kernel kills whatever is
    left when it exits."""
    return pid == 1 and init != 'systemd'


def init_name():
    """This PID namespace's pid 1's name, empty when /proc cannot tell."""
    try:
        return Path('/proc/1/comm').read_text().strip()
    except OSError:
        return ''


def signal_trials():
    """The trials whose subject is the TERM's own way, through timeout, the stub's shell and its process group, which
    a recorder cannot show: only as pid 1 of a PID namespace of their own, refused anywhere else before any signal.
    The number that failed, the refusal one."""
    if not alone(os.getpid(), init_name()):
        print(f'FAIL the real-TERM trials refused here: pid {os.getpid()}, pid 1 {init_name()!r}')
        return 1
    failed = 0
    source = LIVE.read_text()
    with tempfile.TemporaryDirectory() as tmp:
        for name, (kw, exited) in TERMS.items():
            lines, shared, left, status, record = outcome = forwarded(tmp, source, **kw)
            ok = stopped(outcome, exited)
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} {name}: stop path {lines}, in the wrapper\'s group {shared}, left '
                  f'running {left}, exit {status}, c3_inject.txt {record}')
        for rule, text, without, case in TERM_MUTANTS:
            kw, exited = TERMS[case]
            lines, shared, left, status, record = outcome = forwarded(tmp, source.replace(text, without), **kw)
            ok = source.count(text) == 1 and not stopped(outcome, exited)
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {case!r} fails under it (stop path {lines}, in '
                  f'the wrapper\'s group {shared}, left running {left}, exit {status})')
    return failed


def drained(tmp, source):
    """c3_live.py's main from source over a stub run.sh that makes its run dir and exits, with board_output_live's
    drain replaced by a fake that records the run it was given and the end of the reader it left: the record's
    lines."""
    folder = Path(tempfile.mkdtemp(dir=tmp))
    for name in ('c3_live.py', 'board_output_live.py'):
        (folder / name).write_text(source if name == 'c3_live.py' else (HERE / name).read_text())
    (folder / 'run.sh').write_text('#!/bin/bash\nmkdir -p "$1"\nsleep 1\n')
    (folder / 'run.sh').chmod(0o755)
    (folder / 'scenarios').mkdir()
    (folder / 'scenarios' / 'probe_bed.resc').write_text(SCENARIO.read_text())
    (folder / 'script.gcode').write_text(AT_CONTACT)
    (folder / 'print.gcode').write_text('')
    run, record = folder / 'run', folder / 'drain.txt'
    code = (f'import sys\nsys.path.insert(0, {str(folder)!r})\nimport c3_live\n'
            f'def note(text):\n    with open({str(record)!r}, "a") as out:\n        out.write(text + "\\n")\n'
            'class Reader:\n    def terminate(self): note("ended")\n    def wait(self, timeout=None): return 0\n'
            'def drain(run, done, drains):\n    note(f"drain {run}")\n    drains.append(Reader())\n'
            'c3_live.live.drain = drain\n'
            'c3_live.live.container = lambda run, done: None\n'
            f'c3_live.main(["c3_live.py", {str(run)!r}, {str(folder / "script.gcode")!r}, '
            f'{str(folder / "print.gcode")!r}])\n')
    subprocess.run([sys.executable, '-I', '-c', code], capture_output=True, timeout=30)
    return record.read_text().splitlines() if record.exists() else [], run


def guarded(tmp, source, script, cfg=None, resc=None):
    """c3_live.py from source over a stub run.sh that only marks that it ran: (exit status, stderr, whether run.sh
    ran). cfg, when given, is K2_BOOT_CONFIG's printer.cfg, else the rootfs's is read; resc replaces probe_bed.resc."""
    folder = Path(tempfile.mkdtemp(dir=tmp))
    for name in ('c3_live.py', 'board_output_live.py'):
        (folder / name).write_text(source if name == 'c3_live.py' else (HERE / name).read_text())
    (folder / 'scenarios').mkdir()
    (folder / 'scenarios' / 'probe_bed.resc').write_text(resc or SCENARIO.read_text())
    (folder / 'run.sh').write_text('#!/bin/bash\ntouch "$1.ran"\n')
    (folder / 'run.sh').chmod(0o755)
    (folder / 'script.gcode').write_text(script)
    (folder / 'print.gcode').write_text('')
    env = {k: v for k, v in os.environ.items() if k != 'K2_BOOT_CONFIG'}
    if cfg is not None:
        (folder / 'seed').mkdir()
        (folder / 'seed' / 'printer.cfg').write_text(cfg)
        env['K2_BOOT_CONFIG'] = str(folder / 'seed')
    run = folder / 'run'
    done = subprocess.run([sys.executable, '-I', folder / 'c3_live.py', run, folder / 'script.gcode',
                           folder / 'print.gcode'], capture_output=True, text=True, timeout=30, env=env)
    return done.returncode, done.stderr, Path(f'{run}.ran').exists()


def refused(text):
    """Whether a guard outcome is a refusal before run.sh whose line has text."""
    return lambda status, err, ran: status == 2 and not ran and text in err


AT_CONTACT = 'SET_KINEMATIC_POSITION X=175 Y=200 Z=335\n'
STEPPER_Z = '[stepper_z]\n{}microsteps: 16\nrotation_distance: {}\n'
GUARD = {  # (name, guarded()'s keywords, whether its outcome is right)
    "the repository's c3_retry.gcode starts at the bed contact: run.sh starts":
        ({'script': RETRY.read_text()}, lambda status, err, ran: status == 0 and ran),
    'a start at Z=10 is refused before run.sh, naming 10 and 335':
        ({'script': AT_CONTACT.replace('Z=335', 'Z=10')}, refused('height Z=10, not the bed contact Z=335 (')),
    'a script that sets no start height is refused':
        ({'script': 'M115\n'}, refused('height nowhere, not the bed contact Z=335 (')),
    'steps per mm follow rotation_distance: at 4, Z=335 is refused':
        ({'script': AT_CONTACT, 'cfg': STEPPER_Z.format('', 4)}, refused('Z=167.5 (ContactSteps -134000 in')),
    'steps per mm follow full_steps_per_rotation: at 400, Z=335 is refused':
        ({'script': AT_CONTACT, 'cfg': STEPPER_Z.format('full_steps_per_rotation: 400\n', 8)},
         refused('at 800 steps/mm from')),
    "the contact is the scenario's: at ContactSteps -132000, Z=335 is refused":
        ({'script': AT_CONTACT, 'resc': SCENARIO.read_text().replace('ContactSteps -134000', 'ContactSteps -132000')},
         refused('Z=335, not the bed contact Z=330 (')),
    'a commented SET_KINEMATIC_POSITION Z=10 beside Z=335 is left out: run.sh starts':
        ({'script': '; SET_KINEMATIC_POSITION X=175 Y=200 Z=10\n' + AT_CONTACT},
         lambda status, err, ran: status == 0 and ran),
    'a [stepper_z] with a gear_ratio is refused, its line naming it':
        ({'script': AT_CONTACT, 'cfg': STEPPER_Z.format('gear_ratio: 2:1\n', 8)},
         lambda status, err, ran: refused('printer.cfg: [stepper_z] has a gear_ratio')(status, err, ran)
         and err.startswith('c3_live.py: cannot check the start height: ')),
}
GUARD_MUTANTS = [  # (the rule, the driver's text, the text with the rule taken out, the guard case that must fail)
    ('the start height is compared with the contact',
     'wrong = [z for z in heights if not abs(z * steps + contact) < 1]', 'wrong = []',
     'a start at Z=10 is refused before run.sh, naming 10 and 335'),
    ('a start height must be set', '    if heights and not wrong:\n', '    if not wrong:\n',
     'a script that sets no start height is refused'),
    ("steps per mm read rotation_distance", "/ float(options['rotation_distance']))", '/ 8)',
     'steps per mm follow rotation_distance: at 4, Z=335 is refused'),
    ('steps per mm read full_steps_per_rotation', "int(options.get('full_steps_per_rotation', 200))", '200',
     'steps per mm follow full_steps_per_rotation: at 400, Z=335 is refused'),
    ("the contact is read from the scenario", 'contact = int(contact[0])', 'contact = -134000',
     "the contact is the scenario's: at ContactSteps -132000, Z=335 is refused"),
    ('comments are left out', "words = line.split(';', 1)[0].split()", "words = line.lstrip('; ').split()",
     'a commented SET_KINEMATIC_POSITION Z=10 beside Z=335 is left out: run.sh starts'),
    ('a gear_ratio is refused', "if 'gear_ratio' in options:", 'if False:',
     'a [stepper_z] with a gear_ratio is refused, its line naming it'),
]


if sys.argv[1:] == [SIGNALS]:
    sys.exit(signal_trials() > 0)
failed = 0
with tempfile.TemporaryDirectory() as tmp:
    judged = {}
    for n, (name, kw, ref, want, line) in enumerate(CASES):
        run = make_run(tmp, f'case{n}', **kw)
        args = [run] if ref is None else [run, make_run(tmp, f'ref{n}', **ref)]
        judged[name] = args, want, line
        status, out = judge(args)
        ok = status == want and line in out
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {status} (want {want}), {line!r} '
              f'{"printed" if line in out else "missing"}')
    for args in ([], [Path(tmp) / 'nowhere'], ['a', 'b', 'c']):
        status, out = judge(args)
        ok = status == 2 and out.startswith('usage: c3_check.py ')
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} judge arguments {[str(a) for a in args]}: exit {status} '
              '(want 2 with the usage)')

    source = LIVE.read_text()
    for name, (kw, right) in DRIVER.items():
        steps, commands, terms = drive(tmp, source, **kw)
        ok = right(steps, commands, terms)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: steps {steps}, {len(commands)} commands, TERMs after lines {terms}')
    for rule, text, without, case in DRIVER_MUTANTS:
        kw, right = DRIVER[case]
        steps, commands, terms = drive(tmp, source.replace(text, without), **kw)
        ok = source.count(text) == 1 and not right(steps, commands, terms)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {case!r} fails under it (steps {steps})')
    host = init_name()
    ok = not alone(os.getpid(), host) and not alone(1, 'systemd') and alone(1, 'python3')
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} the real-TERM trials refuse outside a PID namespace of their own: here (pid '
          f'{os.getpid()}, pid 1 {host!r}) and as pid 1 under systemd; as pid 1 of its own namespace they run')
    trials = subprocess.run(NAMESPACE + [sys.executable, '-I', Path(__file__).resolve(), SIGNALS],
                            stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=600)
    print(trials.stdout, end='')
    failed += trials.returncode != 0
    if trials.returncode != 0:
        print(f'FAIL the real-TERM trials in their namespace: exit {trials.returncode}, '
              f'{trials.stderr.strip()[-300:]!r}')
    lines, run = drained(tmp, source)
    ok = lines == [f'drain {run}', 'ended']
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} the driver drains /tmp/printer for its run and ends the reader with it: {lines}')
    text = 'threading.Thread(target=live.drain, args=(run, done, drains))'
    lines, run = drained(tmp, source.replace(text, 'threading.Thread(target=lambda: None)'))
    ok = source.count(text) == 1 and lines != [f'drain {run}', 'ended']
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} mutant \'the driver drains /tmp/printer\': {lines}')
    for name, (kw, right) in GUARD.items():
        status, err, ran = guarded(tmp, source, **kw)
        ok = right(status, err, ran)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {status}, run.sh ran {ran}, {err.strip()!r}')
    for rule, text, without, case in GUARD_MUTANTS:
        kw, right = GUARD[case]
        status, err, ran = guarded(tmp, source.replace(text, without), **kw)
        ok = source.count(text) == 1 and not right(status, err, ran)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {case!r} fails under it (exit {status}, ran {ran})')
    for rule, path, text, without, case in MUTANTS:
        source = path.read_text()
        copy = Path(tmp) / 'mutant.py'
        copy.write_text(source.replace(text, without))
        args, want, line = judged[case]
        status, out = judge(args, copy)
        ok = source.count(text) == 1 and not (status == want and line in out)
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {case!r} fails under it (exit {status})')
sys.exit(failed > 0)
