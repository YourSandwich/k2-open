"""Live half of the check of motor_control's extruder error retry: one run.sh run of <script> with K2_BOOT_PRINT=<print
file>, whose motor e's encoder jumps while the print runs. Motor e's protection (on, as on a unit) then latches its
encoder-jump error at once, bit 0 (mot0_022's case 0, 0xdeee: a sample step between sys+0x3fc and sys+0x3f8), and its
PB3, wired to nozzle_mcu's PB12 by K2_BOOT_E_STALL, raises klippy's motor_e_stall button. c3_check.py judges the run.

usage: c3_live.py <new run dir> <script> <print file> [swap ...]
       (with K2_SLOT_HELD=1 and run.sh's flags in the environment, K2_BOOT_E_STALL=1 among them; the
       swap files go to run.sh after the script; exit: run.sh's status, 2 on a bad argument or start height)

Before run.sh starts, every Z the script's SET_KINEMATIC_POSITION sets must be the bed contact of the probe scenario
(scenarios/probe_bed.resc's ContactSteps over printer.cfg's [stepper_z] steps per mm), since the print's stock start
probes down from it: from Z=10 the bed ends 126,000 steps short of the contact, the probe raises key22, and the run
holds the slot for hours. Only printer.cfg's own lines are read, not the files it includes
(entry.sh copies every *.cfg of a K2_BOOT_CONFIG seed), and a [stepper_z] with a gear_ratio, a factor on its steps
(stock stepper.py:260-266, :288-289), is refused.

Once klippy's live log has 'Starting SD card print' and, after it, the print's own M109 S220 done (HOT; stock klippy's
print start sets the nozzle to 140, under stock's min_extrude_temp of 170), so the injection falls in the print's dwell,
the driver arms a JUMP burst on motor e's encoder (MT6826S.cs's Jump: 16 angle reads alternating by JUMP) through the
monitor FIFO of the Renode process that holds motor e under K2_BOOT_E_STALL: the pair's (mcu.renode.*) under
K2_BOOT_PROBE, nozzle_mcu's own otherwise (renode/motor_e_stall.resc). Not one Offset step: e's protection pass compares
its last two samples once per four control steps, so it sees such a step about one time in four. The step goes to <run
dir>/c3_inject.txt as 'jump <epoch s> <virtual s>', its virtual time read back from that process's console
(GetTimeSourceInfo); a failed step as 'error <what failed>'. A klippy shutdown at any point (SHUTDOWN, stock
klippy.py:301, logged by every shutdown path), a probe that found no bed (PROBE_MISS, stock homing.py:138) or a
Traceback (TRACEBACK, which c3_check.py fails) ends the run: first an 'error' line naming it, with the klippy.log line
for the latter two, its control characters escaped, then a TERM to run.sh, which ends the run by its own stop path in
any state, not at the client's wait limit of 900 klippy s. Once klippy's live log has 'All motors are normal', klippy's
console pty /tmp/printer is drained into <run dir>.printer_console.txt by board_output_live's drain: nothing else reads
it, and once full its write fails and klippy logs a Traceback, which c3_check fails. The pty exists from klippy's start
(klippy.py:394) and fills by bytes written, some 4 klippy min after that line. Not the phase currents: inside
nozzle_mcu's process e's protection pass counts about half as fast per virtual s as alone, so bit 3's 6 s take about
12.5 virtual s there.
"""
import os, re, signal, subprocess, sys, threading, time
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE))
import board_output_live as live

USAGE = 'usage: c3_live.py <new run dir> <script> <print file> [swap ...]'
SCENARIO = HERE / 'scenarios' / 'probe_bed.resc'  # the bed run.sh hands Renode as $probe
CONTACT = re.compile(r'^sysbus\.\S+\.cs1237 ContactSteps (-?\d+)$', re.M)
STOCK_CFG = 'usr/share/klipper/config/F008_CR0CN240319C13/printer.cfg'
# the middle of case 0's window as bench e2 read it in RAM, 3276..16384 encoder counts (0.1 and 0.5 of a turn)
JUMP = 9830
# motor e's host process (run.sh: the pair under K2_BOOT_PROBE); motor_e_stall.resc leaves nozzle_mcu selected in both
PROCESS = 'mcu' if os.environ.get('K2_BOOT_PROBE') else 'nozzle_mcu'
MACHINE, SELECTED = 'motor_e', 'nozzle_mcu'
STARTED, HOT = 'Starting SD card print', 'Heater extruder within range of 220'
SHUTDOWN, PROBE_MISS = 'Transition to shutdown state', 'No trigger on probe after full movement'
TRACEBACK, READY = 'Traceback (most recent call last)', 'ready'
VIRTUAL = re.compile(r'Elapsed Virtual Time: (\d+):(\d+):([\d.]+)')
ANSWER = 120  # host s for the console to show a GetTimeSourceInfo answer


def printer_cfg():
    """The printer.cfg klippy reads: K2_BOOT_CONFIG's (entry.sh copies it over stock's), else stock's in run.sh's
    rootfs."""
    if seed := os.environ.get('K2_BOOT_CONFIG'):
        return Path(seed) / 'printer.cfg'
    return Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs') / STOCK_CFG


def steps_per_mm(cfg):
    """[stepper_z]'s steps per mm in klipper config cfg: full_steps_per_rotation (stock's default 200, stepper.py:283)
    x microsteps / rotation_distance; a later [stepper_z] line overrides an earlier one, as in klipper. cfg's own lines
    only, its includes not followed; a gear_ratio is refused, not applied."""
    options, inside = {}, False
    for line in cfg.read_text().splitlines():
        line = re.split('[#;]', line, maxsplit=1)[0].rstrip()
        if line.startswith('['):
            inside = line == '[stepper_z]'
        elif inside and (m := re.match(r'(\w+)\s*[:=]\s*(.*)', line)):
            options[m[1].lower()] = m[2]
    if 'gear_ratio' in options:
        raise ValueError(f'{cfg}: [stepper_z] has a gear_ratio, which this check does not apply')
    try:
        steps = (int(options.get('full_steps_per_rotation', 200)) * int(options['microsteps'])
                 / float(options['rotation_distance']))
    except (KeyError, ValueError, ZeroDivisionError):
        steps = 0
    if not steps > 0:
        raise ValueError(f'{cfg}: no positive steps per mm in [stepper_z]')
    return steps


def start_heights(script):
    """The Z of each SET_KINEMATIC_POSITION in the script, as text; comments left out, as klippy leaves them out."""
    heights = []
    for line in script.read_text().splitlines():
        words = line.split(';', 1)[0].split()
        if words and words[0].upper() == 'SET_KINEMATIC_POSITION':
            heights += [word[2:] for word in words[1:] if word[:2].upper() == 'Z=']
    return heights


def start_refusal(script):
    """Why the script's start height is not the probe scenario's bed contact, or None. The print's stock start probes
    down from there (c3_retry.gcode), so every Z the script sets lies within a step of the contact, and one is set."""
    cfg = printer_cfg()
    steps = steps_per_mm(cfg)
    contact = CONTACT.findall(SCENARIO.read_text())
    if len(contact) != 1:
        raise ValueError(f'{SCENARIO}: {len(contact)} cs1237 ContactSteps lines, not one')
    contact = int(contact[0])
    heights = [float(z) for z in start_heights(script)]
    wrong = [z for z in heights if not abs(z * steps + contact) < 1]
    if heights and not wrong:
        return None
    return (f"{script} sets the start height {', '.join(f'Z={z:g}' for z in wrong) or 'nowhere'}, not the bed contact "
            f'Z={-contact / steps:g} (ContactSteps {contact} in {SCENARIO} at {steps:g} steps/mm from {cfg})')


def virtual(run):
    """Motor e's process's virtual time in s: asked through its monitor FIFO, read back from its console."""
    console = run / f'{PROCESS}.renode.console'
    start = console.stat().st_size
    live.monitor(run, PROCESS, ['emulation GetTimeSourceInfo'])
    end = time.monotonic() + ANSWER
    while time.monotonic() < end:
        with open(console, 'rb') as text:
            text.seek(start)
            if m := VIRTUAL.search(text.read().decode(errors='replace')):
                return int(m[1]) * 3600 + int(m[2]) * 60 + float(m[3])
        time.sleep(0.2)
    raise OSError(f'no GetTimeSourceInfo answer on {console.name} in {ANSWER} s')


def inject(run, record):
    """A JUMP burst on motor e's encoder, nozzle_mcu selected again after; the step recorded."""
    live.monitor(run, PROCESS,
                 [f'mach set "{MACHINE}"', f'sysbus.spi1.encoder Jump {JUMP}', f'mach set "{SELECTED}"'])
    record.write(f'jump {time.time():.6f} {virtual(run):.6f}\n')
    record.flush()


def shell(cid, script):
    """script run by sh in container cid: its exit status and its output as bytes (text mode turns a CR into a
    newline)."""
    return subprocess.run(['podman', 'exec', cid, 'sh', '-c', script], capture_output=True)


def shown(text):
    """text with every character a terminal could act on escaped, as repr escapes it."""
    return ''.join(c if c.isprintable() else ascii(c)[1:-1] for c in text)


def until(cid, done, test):
    """READY once the shell test passes in container cid; once klippy's live log has SHUTDOWN, PROBE_MISS or TRACEBACK
    (looked for in that order), the text of the error line that names it, with the probe miss's line or the line
    before the Traceback, which names its logger, shown; None once done is set. Once a second, one podman exec each
    time."""
    log = live.KLIPPY_LOG
    script = (f"{test} && exit 0; grep -q '{SHUTDOWN}' {log} && exit 3; grep -m1 -F '{PROBE_MISS}' {log} && exit 4; "
              f"line=$(grep -m1 -B1 -F '{TRACEBACK}' {log}) && {{ echo \"$line\" | head -1; exit 5; }}; exit 1")
    while (seen := shell(cid, script)).returncode not in (0, 3, 4, 5):
        if done.wait(1):
            return None
    line = shown(seen.stdout.decode(errors='replace').rstrip('\n'))
    return {0: READY, 3: f'klippy shut down: {SHUTDOWN!r} in its live log', 4: f'the probe found no bed: {line}',
            5: f'klippy logged a Traceback: {line}'}[seen.returncode]


def once(action):
    """action on its first call only, from any thread or a signal handler: run.sh takes one TERM, whoever asks first."""
    first = threading.Lock()

    def call():
        if first.acquire(blocking=False):
            action()
    return call


def watch(run, done, end_run):
    """Inject once klippy's live log shows the print started and hot, then watch on until the run ends. Any failure goes
    to c3_inject.txt; a shutdown, a probe miss or a Traceback is written there first, then ends the run by end_run,
    run.sh's TERM."""
    with open(run / 'c3_inject.txt', 'w') as record:
        cid = live.container(run, done)
        hot = f"sed -n '/{STARTED}/,$p' {live.KLIPPY_LOG} | grep -q '{HOT}'"
        seen = None if cid is None else until(cid, done, hot)
        if seen == READY:
            try:
                inject(run, record)
            except OSError as error:  # motor e's Renode gone or silent: c3_check.py finds the steps missing
                record.write(f'error {error}\n')
            seen = until(cid, done, 'false')
        elif seen is None:
            record.write(f'error the run ended before {STARTED!r}, then {HOT!r}\n')
        if seen not in (None, READY):
            record.write(f'error {seen}\n')
            record.flush()
            end_run()


def main(argv):
    if len(argv) < 4 or not all(Path(a).is_file() for a in argv[2:]):
        print(USAGE, file=sys.stderr)
        return 2
    run = Path(argv[1]).resolve()  # podman names mounts by realpath
    if run.exists():
        print(f'{run} exists', file=sys.stderr)
        return 2
    try:
        refusal = start_refusal(Path(argv[2]))
    except (OSError, ValueError) as error:
        refusal = f'cannot check the start height: {error}'
    if refusal:
        print(f'c3_live.py: {refusal}', file=sys.stderr)
        return 2
    # run.sh in a session of its own, so its one TERM comes from here: a timeout around it TERMs its whole process
    # group, and this wrapper's TERM right behind that one ends bash before the first line of its EXIT trap, run.sh's
    # stop path
    with open(f'{run}.wrapper.log', 'w') as wrapper:
        runner = subprocess.Popen([HERE / 'run.sh', run, *argv[2:3], *argv[4:]], stdout=wrapper,
                                  stderr=subprocess.STDOUT, env={**os.environ, 'K2_BOOT_PRINT': argv[3]},
                                  start_new_session=True)
    end_run = once(runner.terminate)
    # a timeout around this script TERMs it at its bound: pass it on
    signal.signal(signal.SIGTERM, lambda signum, frame: end_run())
    done, drains = threading.Event(), []
    watcher = threading.Thread(target=watch, args=(run, done, end_run))
    drainer = threading.Thread(target=live.drain, args=(run, done, drains))
    while not run.is_dir() and runner.poll() is None:
        time.sleep(0.5)
    if not run.is_dir():  # run.sh refused before making it
        return runner.wait()
    watcher.start()
    drainer.start()
    status = live.finish(runner, done, drainer, drains)
    watcher.join()
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv))
