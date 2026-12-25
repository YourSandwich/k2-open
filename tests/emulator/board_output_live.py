"""Live half of the board-output check: one run.sh run whose motor boards x, y, z and z1 (mot81-mot84, each in its own
Renode process) are watched through their monitor FIFOs around the script's block of MOTOR_GET reads;
board_output_check.py judges the run afterwards.

usage: board_output_live.py <new run dir> <script> high|undriven
       (with K2_SLOT_HELD=1 and run.sh's flags in the environment, K2_BOOT_API among them; exit:
       run.sh's status, 2 on a bad argument or a script without one block of MOTOR_GET lines)

The script's MOTOR_GET lines must stand together: plain comments and blank lines may stand between them, a client
directive (';@') may not, since a ';@sleep' there would fire the TAIL window inside the reads. run.sh gets
<run dir>.gcode: the script with ';@sleep LEAD' before the first and ';@sleep TAIL' after the last. The API client
records one {"sleep"} per ';@sleep' in <run dir>/userland/gcode.jsonl, live on the host, so the driver knows when the
reads are about to start and when the last one has been answered:
- at LEAD, per board: PB5 high under 'high' (the unit's resting EN level, klippy's idle !PA9, if the board is wired as
  the harness assumes; 'undriven' leaves it as the scenario has it), then the before reads, then LogPeripheralAccess
  on PERIPHERALS;
- at TAIL, per board: the arm, PB5 high, low and high, each held HOLD s (the image's EN handler switches the control
  off, on and off, notes/motor_board_outputs.md), then logging off and the after reads.
Monitor reads run only while logging is off, since log lines would split their output on the console. Each step's
wall time goes to <run dir>/board_output.txt as '<board> <step> <epoch s>'. Once klippy's live log in the container
has 'All motors are normal', klippy's console pty /tmp/printer is drained into <run dir>.printer_console.txt: nothing
reads it on a printer either, and once it is full its write fails with a Traceback.
"""
import hashlib, json, os, select, subprocess, sys, threading, time
from pathlib import Path

USAGE = 'usage: board_output_live.py <new run dir> <script> high|undriven'
HERE = Path(__file__).parent
BOARDS = ('mot81', 'mot82', 'mot83', 'mot84')
PERIPHERALS = ('timer1', 'timer3', 'gpioPortA', 'gpioPortB', 'gpioPortC', 'dma1')
LEAD, TAIL, HOLD = 3, 6, 0.5
KLIPPY_LOG = '/mnt/UDISK/printer_data/logs/klippy.log'
# drv+4, ctrl+4, sys+0x7a6, sys+0x42; TIM1 CTLR1, CHCTLR1/2, CCER, CH1-4CVR, BDTR and TIM3 CTLR1 (16-bit registers)
WORDS = (0x2000096C, 0x20000004, 0x2000263E, 0x20001EDA, 0x40012C00, 0x40012C18, 0x40012C1C, 0x40012C20, 0x40012C34,
         0x40012C38, 0x40012C3C, 0x40012C40, 0x40012C44, 0x40000400)
# sys+0x42c, GPIOA and GPIOB CFGLR/CFGHR/OUTDR, GPIOC OUTDR
DWORDS = (0x200022C4, 0x40010800, 0x40010804, 0x4001080C, 0x40010C00, 0x40010C04, 0x40010C0C, 0x4001100C)
READS = [f'sysbus ReadWord {a:#x}' for a in WORDS] + [f'sysbus ReadDoubleWord {a:#x}' for a in DWORDS] \
    + ['emulation GetTimeSourceInfo']


class ScriptError(Exception):
    """The script has no MOTOR_GET line, or a line other than a plain comment or a blank one stands between them."""


def check_script(text):
    """(the script with the two sleeps, the 1-based ordinal of the LEAD sleep among the script's ';@sleep' lines)."""
    lines = text.splitlines()
    gets = [i for i, line in enumerate(lines) if line.strip().startswith('MOTOR_GET')]
    if not gets:
        raise ScriptError('no MOTOR_GET line')
    between = [line.strip() for line in lines[gets[0]:gets[-1] + 1]]
    if any(line and not line.startswith((';', 'MOTOR_GET')) for line in between):
        raise ScriptError('another command stands between the MOTOR_GET lines')
    if any(line.startswith(';@') for line in between):
        raise ScriptError("a client directive (';@') stands between the MOTOR_GET lines")
    lead = sum(line.strip().startswith(';@sleep ') for line in lines[:gets[0]]) + 1
    first, last = gets[0], gets[-1] + 1
    out = lines[:first] + [f';@sleep {LEAD}'] + lines[first:last] + [f';@sleep {TAIL}'] + lines[last:]
    return '\n'.join(out) + '\n', lead


def monitor(run, board, commands):
    """Write commands to the board's monitor FIFO in one write() under PIPE_BUF, as gpio_level.sh does."""
    data = ('\n'.join(commands) + '\n').encode()
    if len(data) >= select.PIPE_BUF:
        raise ValueError(f'{len(data)} bytes for {board}: over PIPE_BUF')
    # Renode is the FIFO's only reader: without O_NONBLOCK, a board whose Renode is gone would block this open forever
    # instead of failing with ENXIO; the write then blocks again, behind a live reader
    fd = os.open(run / f'{board}.renode.in', os.O_WRONLY | os.O_NONBLOCK)
    try:
        os.set_blocking(fd, True)
        if os.write(fd, data) != len(data):
            raise OSError(f'short write to {board}.renode.in')
    finally:
        os.close(fd)


def step(run, record, name, commands):
    for board in BOARDS:
        monitor(run, board, commands)
        record.write(f'{board} {name} {time.time():.6f}\n')
    record.flush()


def window(run, record, phase, mode):
    """Phase 0 (the LEAD sleep): PB5 under mode, before reads, logging on. Phase 1 (TAIL): the arm, logging off, the
    after reads."""
    if phase == 0:
        if mode == 'high':
            step(run, record, 'pb5_high', ['sysbus.gpioPortB OnGPIO 5 true'])
            time.sleep(HOLD)
        step(run, record, 'log_on', READS + [f'sysbus LogPeripheralAccess sysbus.{p} true' for p in PERIPHERALS])
    elif phase == 1:
        for name, level in (('arm', 'true'), ('arm_low', 'false'), ('arm_high', 'true')):
            step(run, record, name, [f'sysbus.gpioPortB OnGPIO 5 {level}'])
            time.sleep(HOLD)
        step(run, record, 'log_off', [f'sysbus LogPeripheralAccess sysbus.{p} false' for p in PERIPHERALS] + READS)


def sleeps(jsonl, offset):
    """(the number of {"sleep"} events in the complete lines from offset on, the offset after them)."""
    if not jsonl.exists():
        return 0, offset
    with open(jsonl, 'rb') as f:
        f.seek(offset)
        chunk = f.read()
    complete = chunk[:chunk.rfind(b'\n') + 1]
    count = 0
    for line in complete.splitlines():
        try:
            count += 'sleep' in json.loads(line)
        except (ValueError, TypeError):
            continue
    return count, offset + len(complete)


def container(run, done):
    """The id of the podman container that mounts run, looked for once a second; None once done is set first."""
    while not done.wait(1):
        for c in subprocess.run(['podman', 'ps', '-q'], capture_output=True, text=True).stdout.split():
            mounts = subprocess.run(['podman', 'inspect', '--format', '{{range .Mounts}}{{.Source}} {{end}}', c],
                                    capture_output=True, text=True).stdout.split()
            if str(run) in mounts:
                return c
    return None


def logged(cid, text, done):
    """Whether text came into klippy's live log in container cid, looked for once a second, before done was set."""
    while subprocess.run(['podman', 'exec', cid, 'grep', '-q', text, KLIPPY_LOG], capture_output=True).returncode != 0:
        if done.wait(1):
            return False
    return True


def drain(run, done, drains):
    """Once klippy's live log has 'All motors are normal', drain the container's /tmp/printer."""
    cid = container(run, done)
    if cid is None or not logged(cid, 'All motors are normal', done):
        return
    with open(f'{run}.printer_console.txt', 'wb') as out:
        drains.append(subprocess.Popen(['podman', 'exec', '-i', cid, 'cat', '/tmp/printer'], stdout=out,
                                       stderr=subprocess.STDOUT))


def finish(runner, done, drainer, drains):
    """Wait for run.sh, then stop the drain by its PID; run.sh's status."""
    status = runner.wait()
    done.set()
    drainer.join()
    for pid in drains:
        pid.terminate()
        try:
            pid.wait(30)
        except subprocess.TimeoutExpired:
            pid.kill()
            pid.wait()
    return status


def main(argv):
    if len(argv) != 4 or argv[3] not in ('high', 'undriven') or not Path(argv[2]).is_file():
        print(USAGE, file=sys.stderr)
        return 2
    run, source, mode = Path(argv[1]).resolve(), Path(argv[2]), argv[3]  # podman names mounts by realpath
    script = Path(f'{run}.gcode')
    if run.exists() or script.exists():
        print(f'{run} or {script} exists', file=sys.stderr)
        return 2
    try:
        text, lead = check_script(source.read_text())
    except (ScriptError, UnicodeDecodeError) as error:
        print(f'{source}: {error}', file=sys.stderr)
        return 2
    script.write_text(text)
    with open(f'{run}.wrapper.log', 'w') as wrapper:
        runner = subprocess.Popen([HERE / 'run.sh', run, script], stdout=wrapper, stderr=subprocess.STDOUT)
    done, drains = threading.Event(), []
    drainer = threading.Thread(target=drain, args=(run, done, drains))
    drainer.start()
    while not (run / 'userland').is_dir() and runner.poll() is None:
        time.sleep(0.5)
    if not run.is_dir():  # run.sh refused before making it
        return finish(runner, done, drainer, drains)
    seen, offset = 0, 0
    with open(run / 'board_output.txt', 'w') as record:
        record.write(f'mode {mode}\nscript {source} {hashlib.sha256(source.read_bytes()).hexdigest()}\n')
        while runner.poll() is None and seen <= lead:
            time.sleep(0.1)
            count, offset = sleeps(run / 'userland' / 'gcode.jsonl', offset)
            for _ in range(count):
                seen += 1
                try:
                    window(run, record, seen - lead, mode)
                except OSError as error:  # a board's Renode gone: the judge finds its steps missing
                    record.write(f'error {error}\n')
                    seen = lead + 1
        status = finish(runner, done, drainer, drains)
        record.write(f'run.sh {status}\n')
    return status


if __name__ == '__main__':
    sys.exit(main(sys.argv))
