"""Self-test of tools/explain_log.py on small invented logs: jobs, swaps, errors, waits, and input that is no log.

Every line form is the one stock 1.1.8.0 writes; no text comes from a real log. MUTANTS break one spot of the tool each
and must turn at least one check red. Nothing is written outside a temporary directory.
usage: python3 tests/tools/explain_log_selftest.py [--mutants]
"""
import concurrent.futures
import contextlib
import io
import json
import os
import random
import subprocess
import sys
import tempfile
import tracemalloc
import types
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOL = ROOT / 'tools' / 'explain_log.py'
SOURCE = TOOL.read_text('utf-8')


def load(source):
    """The tool as a module, from its source text or a mutant of it."""
    module = types.ModuleType('explain_log')
    module.__file__ = str(TOOL)
    sys.modules['explain_log'] = module         # dataclasses look their module up by name
    exec(compile(source, str(TOOL), 'exec'), module.__dict__)
    return module


class Log:
    """Builds a log second by second, with a statistics line every 3 s as klippy writes it."""

    def __init__(self, wall=8 * 3600, day='2020-01-01'):
        self.wall, self.day, self.uptime = float(wall), day, 100.0
        self.state, self.position = 'standby', 0
        self.nozzle, self.bed, self.chamber = (0, 25.0), (0, 25.0), (0, 30.0)
        self.lines = []

    def say(self, text, level='INFO', source='gcode:_process_commands:319'):
        whole = int(self.wall)
        stamp = f'{whole // 3600:02d}:{whole % 3600 // 60:02d}:{whole % 60:02d},{int(self.wall % 1 * 1000):03d}'
        self.lines.append(f'[{level}] {self.day} {stamp} [root] [{source}] {text}')
        return self

    def wait(self, seconds):
        for _ in range(int(seconds) // 3):
            self.wall += 3
            self.uptime += 3
            self.stats()
        self.wall += seconds % 3
        self.uptime += seconds % 3
        return self

    def stats(self):
        self.say(f'Stats {self.uptime:.1f}: gcodein=0  mcu: mcu_awake=0.005 print_stats: {self.state}   '
                 f'sd_pos={self.position} mcu_temp: temp=43.5 heater_bed: target={self.bed[0]} temp={self.bed[1]} '
                 f'pwm=0.086 chamber_temp: temp=32.5 chamber_heater: target={self.chamber[0]} temp={self.chamber[1]} '
                 f'pwm=0.000 sysload=1.56 extruder: target={self.nozzle[0]} temp={self.nozzle[1]} pwm=0.143',
                 source='statistics_ext:generate_stats:69')

    def start(self, name='cube.gcode', position=0):
        self.say(f'work_handler start print, filename:/mnt/UDISK/printer_data/gcodes/{name}')
        self.say(f'Starting SD card print (position {position})')
        self.state, self.position = 'printing', position + 1
        return self.wait(3)

    def print_for(self, seconds):
        for _ in range(int(seconds) // 3):
            self.position += 1000
            self.wait(3)
        return self

    def finish(self):
        self.say('Finished SD card print').say(f'Exiting SD card print (position {self.position})')
        self.state = 'complete'
        return self.wait(6)

    def pause(self):
        self.say(f'Exiting SD card print (position {self.position})')
        self.state = 'paused'
        return self

    def cancel(self):
        self.say('CANCEL_PRINT success')
        self.state = 'cancelled'
        return self.wait(6)

    def target(self, degrees):
        self.nozzle = (degrees, float(degrees))
        return self.say(f'dynamically_modify_pid target_temp:{degrees}.0 pid: Kp=0.05 Ki=0.004 Kd=0.15')

    def unload(self, last):
        self.say('Tn_data[T1][mode]: 2').say('SET_GCODE_VARIABLE variable:z_safe_pause literal:0.5').wait(3)
        self.say('filament_sensor true').say('[box] cut sensor detected').wait(3).say('[box] cut to return OK')
        for _ in range(3):
            self.say(f'extrude = -10.0, velocity: [360.0], temp: {last}, percent: None, tnn: None').wait(3)
        return self

    def swap(self, last, new, wheel=-75.0, first=False):
        """A whole swap of 90 s: 12 s of unload unless first, loading at 235, flushing 160 mm at 250."""
        begin = self.uptime
        self.say('Tn_data[T1][mode]: 2') if first else self.unload(220)
        self.say(f"part: last_cmd, enable: None, tnn_map: None, last_cmd: {new}, data: {{'base_data': 0}}")
        self.target(235).wait(6).say('cmd: EXTRUDE_PROCESS').wait(12)
        if not first:
            self.say(f'flush; last_tnn: {last}, current_tnn: {new}')
        reading = -1000.0
        self.target(250).wait(6).say(f'Tn_data[T1][measuring_wheel]: {reading}')
        for length in (90.0, 70.0):
            self.say(f'check_and_extrude extrude: {length * 0.2:.1f}, velocity: 360.0')
            self.say(f'check_and_extrude extrude: {length * 0.8:.1f}, velocity: 432.0').wait(15)
            reading += wheel
            self.say(f'Tn_data[T1][measuring_wheel]: {reading}')
        if wheel:
            self.say(f'Tn_data[T1][measuring_wheel]: {reading - 40}')       # the box refills its buffer
            self.target(220).wait(90 - (self.uptime - begin))
            self.say('SET_GCODE_VARIABLE variable:z_safe_pause literal:0')
        return self

    def error(self, key, text, values=''):
        return self.say(f'!! {{"code":"key{key}", "msg":"{text}", "values": [{values}]}}')

    def bytes(self):
        return ('\n'.join(self.lines) + '\n').encode()


def jobs(tool, data):
    found = []
    tool.explain(io.BytesIO(data), found.append)
    return found


def shown(tool, data, full=False):
    """What the tool prints for a log, with the real table."""
    table = tool.load_table(tool.TABLE)
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        tool.explain(io.BytesIO(data), lambda job: tool.print_job(job, table, full))
    return out.getvalue()


def check_finished(tool):
    job, = jobs(tool, Log().wait(30).start().print_for(600).finish().bytes())
    return (job.file, job.ended, round(job.seconds), job.clock[11:], job.swaps, job.errors, job.waits) == (
        'cube.gcode', 'finished', 603, '08:00:30', [], [], [])


def check_swap(tool):
    log = Log().start()
    log.chamber = (0, 41.0)
    job, = jobs(tool, log.target(220).print_for(60).swap('T1B', 'T1C').print_for(60).finish().bytes())
    swap, = job.swaps
    nozzle = [(t.target, t.measured) for t in (swap.cut, swap.load, swap.flush, swap.end)]
    return (swap.from_slot, swap.to_slot, swap.pushed_mm, swap.wheel_mm, swap.seconds, swap.chamber, swap.failed) == (
        '1B', '1C', 160.0, 150.0, 90.0, 41.0, None) and nozzle == [(220, 220), (235, 235), (250, 250), (220, 220)]


def check_new_target(tool):
    log = Log().start().target(220).print_for(30).say('Tn_data[T1][mode]: 2').wait(3)
    log.say('dynamically_modify_pid target_temp:231.0 pid: Kp=0.05').say('[box] cut sensor detected')
    job, = jobs(tool, log.wait(9).finish().bytes())
    cut = job.swaps[0].cut
    return (cut.target, cut.measured, cut.age) == (231, 220, 0)


def check_first_load(tool):
    job, = jobs(tool, Log().start().swap('None', 'T1C', first=True).print_for(60).finish().bytes())
    return [(s.from_slot, s.to_slot, s.cut, s.flush is not None) for s in job.swaps] == [('empty', '1C', None, True)]


def check_same_slot(tool):
    log = Log().start().say('Tn_data[T1][mode]: 2').say('last_tnn[T1C] is the same with tnn[T1C]').print_for(60)
    job, = jobs(tool, log.finish().bytes())
    return job.swaps == []


def failed_unload():
    log = Log().start().target(220).print_for(300).unload(220).say('state: RETRUDE_ERR6[0x19]').wait(2)
    log.say('{"code":"key784", "msg":"error_code", "values":["e"]}', 'ERROR').say('state: RETRUDE_ERR6[0x19]').wait(24)
    log.say('filament_sensor true').error(865, 'retrude error, failed to exit connections', '1, "B"')
    log.say('error: retrude_err, last_tnn: T1B, tnn: T1C, addr: None').pause().wait(60)
    return log.cancel()


def check_failed_unload(tool):
    job, = jobs(tool, failed_unload().bytes())
    swap, = job.swaps
    motor, unload = job.errors
    return (swap.from_slot, swap.to_slot, swap.failed) == ('1B', '1C', 'unload') and \
        (motor.key, motor.values, unload.key, unload.values) == (784, 'e', 865, '1, B') and \
        job.ended == 'cancelled while paused after key865' and job.waits == [] and \
        any('pulled 10 mm back at 220 C' in text for text in unload.before) and \
        any('RETRUDE_ERR6' in text for text in unload.before) and any('key784' in text for text in unload.before)


def check_what_stays_hot(tool):
    """A row takes from its group what it does not say itself."""
    table = tool.load_table(tool.TABLE)
    return 'stay hot' in table[784]['heat'] and table[798]['heat'] == 'nothing.' and table[784]['dont'].startswith('press Resume')


def check_history_is_a_minute(tool):
    log = Log().start().target(231).print_for(90).target(232).print_for(30).error(845, 'the nozzle is blocked')
    job, = jobs(tool, log.finish().bytes())
    return [text[9:] for text in job.errors[0].before] == ['nozzle target 232 C']


def check_clog(tool):
    log = Log().start().target(220).print_for(60).swap('T1D', 'T1C', wheel=0.0)
    log.error(845, 'the nozzle is blocked').say('error: flush_err, last_tnn: T1D, tnn: T1C, addr: None')
    job, = jobs(tool, log.pause().wait(180).cancel().bytes())
    swap, = job.swaps
    return (swap.failed, swap.pushed_mm, swap.wheel_mm, [e.key for e in job.errors]) == ('flush', 160.0, 0.0, [845]) \
        and [(round(w.seconds), w.cause) for w in job.waits] == [(180, 'paused after key845')] \
        and job.errors[0].before[-1].endswith("the extruder pushed 70 mm, the box's wheel turned 0.0 mm")


def check_same_report_twice(tool):
    log = Log().start().error(841, 'cut error').error(841, 'cut error').wait(30)
    log.say('the same err, last_err: !! {"code":"key841", "msg":"cut error", "values": []}', 'WARNING').wait(30)
    job, = jobs(tool, log.error(841, 'cut error').finish().bytes())
    return [e.key for e in job.errors] == [841, 841]


def check_key_forms(tool):
    log = Log().start().say("{'code': 'key768', 'msg': 'Shutdown due to G28 Z', 'values': ['5 times']}", 'ERROR')
    log.wait(9).say('fault detected, addr: 1, side: R, mode: AUTO, bitmask: 0x10, fault_val: 0x10').wait(9)
    job, = jobs(tool, log.say('{"code": "key7", "msg": "pid_calibrate interrupted"}', 'ERROR').finish().bytes())
    return [(e.key, e.values) for e in job.errors] == [(768, '5 times'), (871, 'R'), (7, '')]


def check_shutdown(tool):
    plain = Log().start().print_for(30).say("Transition to shutdown state: MCU 'mcu' spontaneous restart", 'ERROR')
    keyed = Log().start().say('Transition to shutdown state: {"code":"key561","msg":"Lost communication"}', 'ERROR')
    first, = jobs(tool, plain.wait(9).bytes())
    second, = jobs(tool, keyed.say('{"code":"key561","msg":"Lost communication"}', 'ERROR').wait(9).bytes())
    return first.ended == second.ended == 'the firmware stopped' and \
        [(e.key, e.values) for e in first.errors] == [(1, "MCU 'mcu' spontaneous restart")] and \
        [e.key for e in second.errors] == [561]


def check_waits(tool):
    log = Log().start().print_for(30)
    log.bed = (75, 40.0)
    log.wait(300)
    log.bed = (75, 75.0)
    log.print_for(30).wait(180).print_for(30).wait(100).print_for(30).pause().wait(240)
    job, = jobs(tool, log.start(position=50000).print_for(30).finish().bytes())
    causes = [(round(w.seconds / 10) * 10, w.cause.split(',')[0]) for w in job.waits]
    return causes == [(300, 'heating the bed'), (180, 'the print file stood still'), (240, 'paused')] \
        and job.ended == 'finished'


def check_swap_is_no_wait(tool):
    log = Log().start().print_for(30).swap('T1A', 'T1B').wait(60).swap('T1B', 'T1A').print_for(30)
    job, = jobs(tool, log.finish().bytes())
    return len(job.swaps) == 2 and job.waits == []


def check_clock_is_set(tool):
    log = Log().start().print_for(300)
    log.wall, log.day = 15 * 3600.0, '2026-05-04'
    log.print_for(300)
    log.wall -= 1800
    log.print_for(300)
    log.wall += 900
    job, = jobs(tool, log.finish().bytes())
    return abs(job.seconds - 903) < 1


def check_silent_log(tool):
    log = Log().start().print_for(30)
    log.wall += 1500
    log.uptime += 1500
    job, = jobs(tool, log.wait(3).print_for(30).finish().bytes())
    return [round(w.seconds / 10) * 10 for w in job.waits] == [1510] and abs(job.seconds - 1566) < 1


def check_cut_log(tool):
    data = Log().start().print_for(300).swap('T1A', 'T1B').print_for(300).bytes().splitlines(keepends=True)
    job, = jobs(tool, b''.join(data[100:]))
    return job.note == 'it began before this log' and len(job.swaps) == 1 and \
        job.ended == 'the log ends here, the print was still running'


def check_restart(tool):
    log = Log().start().print_for(60).say('Start printer at Wed Jan  1 08:00:41 2020 (1577836841.3 40.8)')
    log.uptime, log.state = 40.0, 'standby'
    first, second = jobs(tool, log.wait(60).start('second.gcode').print_for(60).finish().bytes())
    return first.ended == 'the printer or its firmware restarted' and (second.file, round(second.seconds)) == (
        'second.gcode', 63)


def check_new_print_ends_old(tool):
    log = Log().start('one.gcode').print_for(60).pause().wait(30).start('two.gcode').print_for(60).finish()
    return [(j.file, j.ended) for j in jobs(tool, log.bytes())] == [
        ('one.gcode', 'a new print was started'), ('two.gcode', 'finished')]


def check_between(tool):
    log = Log().start().print_for(30).cancel().error(856, 'no cutter').wait(30).start().print_for(30).finish()
    return [(j.is_print, [e.key for e in j.errors]) for j in jobs(tool, log.bytes())] == [
        (True, []), (False, [856]), (True, [])]


def check_text(tool):
    data = failed_unload().bytes()
    short, full = (' '.join(shown(tool, data, full=full).split()) for full in (False, True))
    good = Log().start().swap('T1A', 'T1B').swap('T1B', 'T1A').error(9999, 'unheard of').finish().bytes()
    return all(part in short for part in (
        'FAILED at the unload', 'key865, on the screen FR2865, values: 1, B', 'What happened: ', 'Do: ', 'the minute before:',
        'cancelled while paused after key865', '1 filament swap: 0 good, 1 failed', 'Still hot: X, Y or Z: nothing after a print.', 'Do not: press Resume',
        'Retry does nothing (docs/cfs/README.md#retry-does-nothing)')) and '**' not in short and 'How sure' not in short and 'press it a second time' not in short and \
        shown(tool, good).count(' -> ') == 0 and shown(tool, good, full=True).count(' -> ') == 2 and \
        '2 filament swaps: 2 good (90 to 90 s, median 90 s), 0 failed' in shown(tool, good) and \
        'on the screen 11999' in shown(tool, good) and 'not in the table' in shown(tool, good) and \
        len(full) >= len(short)


def check_shown_as(tool):
    """What the screen shows in the place of the number, and a link inside the page."""
    text = ' '.join(shown(tool, Log().start().error(252, 'too small').wait(9).error(61, 'unknown').wait(9).error(23, 'pressed').wait(9).error(0, 'stopped').finish().bytes()).split())
    return all(part in text for part in ('key252, on the screen 2455', 'key61, nothing on the screen', 'key23, on the screen 2573 or 2577', 'stops (docs/errors.md#a-board-stops)'))


def check_explained_once(tool):
    log = Log().start().error(841, 'cut error').wait(30).error(841, 'cut error').finish()
    text = shown(tool, log.bytes())
    return text.count('What happened: ') == 1 and text.count('explained above') == 1


def check_escapes(tool):
    log = Log().start('a\x1b[2J\u202eb\x07.gcode').say('Transition to shutdown state: \x1b]0;x\x07', 'ERROR')
    text = shown(tool, log.wait(3).bytes())
    return all(c.isprintable() or c == '\n' for c in text) and '\\x1b[2J\\u202eb\\x07.gcode' in text


def check_json(tool):
    table = tool.load_table(tool.TABLE)
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        jobs_found = jobs(tool, failed_unload().start().swap('T1A', 'T1B').finish().bytes())
        for job in jobs_found:
            tool.json_job(job, table)
    first, second = (json.loads(line) for line in out.getvalue().splitlines())
    return (first['errors'][1]['key'], first['errors'][1]['screen'], first['swaps'][0]['failed']) == (
        865, 'FR2865', 'unload') and second['swaps'][0]['wheel_mm'] == 150.0 and 'begin' not in second['swaps'][0]


def check_no_log(tool):
    noise = random.Random(1).randbytes(200_000)
    return all(jobs(tool, data) == [] for data in (
        b'', b'\n', b'\x00' * 10_000, noise, 'Stats 1.0: x\n'.encode('utf-16'),
        b'[INFO] 2020-13-45 08:00:00,000 [root] [a] x'))


def check_hostile(tool):
    """Every cut of a log, and random damage to it, ends cleanly; so do numbers beyond any sense."""
    data = failed_unload().start().swap('T1A', 'T1B').finish().bytes()
    for end in range(0, len(data), 211):
        jobs(tool, data[:end])
        jobs(tool, data[end:])
    chance = random.Random(2)
    for _ in range(150):
        damaged = bytearray(data)
        for _ in range(40):
            place = chance.randrange(len(damaged))
            damaged[place:place + chance.randrange(1, 6)] = chance.randbytes(chance.randrange(6))
        for job in jobs(tool, bytes(damaged)):
            json.dumps(dataclass_dict(tool, job), allow_nan=False)
    huge = data.replace(b'Stats 1', b'Stats ' + b'9' * 400).replace(b'target=220', b'target=1.2.3').replace(
        b'position 0', b'position ' + b'9' * 5000)
    jobs(tool, huge)
    return True


def dataclass_dict(tool, job):
    return tool.dataclasses.asdict(job)


class Endless(io.RawIOBase):
    """100 MB in one line, then a good log: what the reader keeps of it is measured, not assumed."""

    def __init__(self, tail):
        self.left, self.tail = 100_000_000, io.BytesIO(b'\n' + tail)

    def readline(self, size: int | None = -1):
        if self.left <= 0:
            return self.tail.readline(size)
        if size is None or size < 0:
            raise AssertionError('a line is read without a limit')
        size = min(size, self.left)
        self.left -= size
        return b'x' * size


def check_endless_line(tool):
    found = []
    tail = Log().start().print_for(30).finish().bytes()
    tracemalloc.start()
    tool.explain(Endless(tail), found.append)
    peak = tracemalloc.get_traced_memory()[1]
    tracemalloc.stop()
    return [(job.line, job.ended) for job in found] == [(3, 'finished')] and peak < 2_000_000


def check_flood(tool):
    """A log of errors only: what is kept is bounded, what is dropped is counted."""
    line = '[INFO] 2020-01-01 08:{:02d}:{:02d},{:03d} [root] [a:b:1] !! {{"code":"key{}", "msg":"x", "values": []}}\n'
    flood = ''.join(line.format(i // 60000 % 60, i // 1000 % 60, i % 1000, 800 + i % 2) for i in range(12_000))
    job, = jobs(tool, Log().start().bytes() + flood.encode())
    return len(job.errors) == tool.KEEP and job.dropped == 12_000 - tool.KEEP and \
        max(len(e.before) for e in job.errors) <= tool.HISTORY and f'{job.dropped} more' in shown(
            tool, Log().start().bytes() + flood.encode())


def check_command(_tool):
    """The command itself: a good log, a missing file, a directory, a pipe nobody writes to, a closed output."""
    with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as scratch:
        good, pipe = Path(scratch, 'klippy.log'), Path(scratch, 'pipe')
        good.write_bytes(failed_unload().bytes())
        os.mkfifo(pipe)

        def run(*arguments, **more):
            return subprocess.run([sys.executable, '-I', TOOL, *arguments], stderr=subprocess.PIPE, timeout=20,
                                  **{'stdout': subprocess.PIPE, **more})

        plain, wrong = run(good), [run(path) for path in (Path(scratch, 'none'), scratch, pipe)]
        ascii_only = run(good, env={**os.environ, 'PYTHONIOENCODING': 'ascii', 'LC_ALL': 'C'})
        read, write = os.pipe()
        os.close(read)
        closed = run(good, stdout=write)
        os.close(write)
    return plain.returncode == ascii_only.returncode == 0 and b'FR2865' in plain.stdout and \
        all(r.returncode == 1 and r.stderr.startswith(b'explain_log: ') and r.stderr.count(b'\n') == 1 for r in wrong) \
        and closed.stderr == b''


CHECKS = {name[6:]: value for name, value in list(globals().items()) if name.startswith('check_')}
SLOW = ('command',)                 # it runs the file on disk, so a mutant in memory cannot reach it
MUTANTS = [
    ("if self.wall is not None and 0 < wall - self.wall < CLOCK_JUMP:", "if self.wall is not None:"),
    ("            self.now = self.mark + step\n", "            pass\n"),
    ("            rest = stream.readline(LINE_LIMIT)\n", "            rest = b''\n"),
    ("while raw := stream.readline(LINE_LIMIT):", "while raw := stream.readline():"),
    ("c if c.isprintable() else", "c if True else"),
    ("return slot.removeprefix('T')", "return slot"),
    ("        if len(kept) < KEEP:\n", "        if True:\n"),
    ("maxlen=HISTORY", "maxlen=None"),
    ("if self.clock.now - now <= BEFORE]", "if True]"),
    ("self.clock.now - last[1] < REPEAT", "False"),
    ("    ('repeat', r'the same err, last_err: '),\n", ""),
    ("""["']code["']: ?["']key""", '''"code": ?"key'''),
    ("16: 871", "16: 870"),
    ("groups[row['group']] | row", "row"),
    ("'nothing on the screen' if shown in ('log', 'answer') else ", ""),
    ("row.get('shown', row['screen'])", "row['screen']"),
    ("' or '.join(map(str, shown))", "str(shown)"),
    (".replace('](#', '](errors.md#')", ""),
    ("if code else 1, ''", "if code else 0, ''"),
    ("            rest -= end - max(swap.begin, begin)\n", "            pass\n"),
    ("rest = min(self.swap.begin, now) - begin if self.swap else now - begin", "rest = 0.0"),
    ("if heating > rest / 2:", "if heating > rest * 2:"),
    ("LONG_WAIT = 120.0", "LONG_WAIT = 90.0"),
    ("cause += f' after key{self.last_error[0]}'", "pass"),
    ("            self.end_pause()\n            self.note('the print went on')\n            return\n",
     "            self.end_pause()\n            self.note('the print went on')\n"),
    ("        self.close_job('a new print was started')\n", ""),
    ("        self.close_job('the printer or its firmware restarted')\n", ""),
    ("        if self.fresh and state in ('printing', 'paused'):\n", "        if False:\n"),
    ("    def on_same(self):\n        self.swap = None\n", "    def on_same(self):\n        self.working_swap()\n"),
    ("        if self.swap and self.swap.cut is None:\n            self.swap.began_work = True\n"
     "            self.swap.cut = self.temperature()\n", "        pass\n"),
    ("self.swap.flush = self.swap.flush or self.temperature()", "pass"),
    ("moved = abs(self.wheel - last)", "moved = abs(self.wheel)"),
    ("        if last is None or not pushed:\n", "        if last is None:\n"),
    ("self.target if self.target is not None else target", "target"),
    ("'retrude_err': 'unload'", "'retrude_err': 'load'"),
    ("        if full or swap.failed:\n", "        if True:\n"),
    ("error.key not in explained", "True"),
    ("str(error.key + 2000), 'cause'", "str(error.key), 'cause'"),
    ("        del swap['begin'], swap['began_work']\n", "        del swap['began_work']\n"),
    ("            except ValueError:\n                return False\n",
     "            except KeyError:\n                return False\n"),
]


def failing(tool, names):
    """Yield (check, reason) for every check that does not hold; an exception is a failure and is named."""
    for name in names:
        try:
            if not CHECKS[name](tool):
                yield name, 'wrong result'
        except Exception as error:
            yield name, f'{type(error).__name__}: {error}'


def killer(mutant):
    """The first check a mutant fails, or None when it survives all of them."""
    old, new = mutant
    return next(failing(load(SOURCE.replace(old, new)), [n for n in CHECKS if n not in SLOW]), None)


def run_mutants():
    for old, _ in MUTANTS:
        if SOURCE.count(old) != 1:
            sys.exit(f'a mutant\'s text occurs {SOURCE.count(old)} times: {old!r}')
    alive = 0
    with concurrent.futures.ProcessPoolExecutor(4) as pool:
        for (old, _), found in zip(MUTANTS, pool.map(killer, MUTANTS)):
            alive += found is None
            print(f'{"killed  " if found else "SURVIVED"} {old.strip()[:70]!r}' + (f' by {found[0]}' if found else ''))
    print(f'{len(MUTANTS)} mutants, {alive} survived')
    sys.exit(bool(alive))


def main():
    if sys.argv[1:] == ['--mutants']:
        run_mutants()
    bad = dict(failing(load(SOURCE), CHECKS))
    for name in CHECKS:
        print(f'{"FAIL" if name in bad else "ok  "} {name}' + (f': {bad[name]}' if name in bad else ''))
    print(f'{len(CHECKS)} checks, {len(bad)} failed')
    sys.exit(bool(bad))


if __name__ == '__main__':
    main()
