#!/usr/bin/env python3
"""Say in plain words what went wrong with a print, from the klippy.log of a K2 Plus.

usage: explain_log.py [--full] [--json] LOG

Prints per print job: start, end and how it ended, the filament swaps, each error key with its cause and the minute
before it, and every wait over two minutes. --full lists every swap, --json prints one JSON object per job and line.
The causes come from docs/error_keys.json. The log is read once as a stream; the tool never talks to a printer.
"""
import argparse
import collections
import dataclasses
import datetime
import io
import json
import os
import pathlib
import re
import stat
import statistics
import sys
import textwrap

TABLE = pathlib.Path(__file__).resolve().parent.parent / 'docs' / 'error_keys.json'
TABLE_VERSION = 2
LINES = {'cause': 'What happened', 'also': 'Or', 'do': 'Do', 'dont': 'Do not', 'then': 'What the printer does', 'heat': 'Still hot'}
LINE_LIMIT = 64 * 1024      # bytes of a line that are read; the longest real line has under 10 KB
KEEP = 5000                 # swaps, errors and waits kept per job; what comes after is only counted
LONG_WAIT = 120.0
BEFORE = 60.0               # seconds of history shown with an error
HISTORY = 40                # events of it that are kept
CLOCK_JUMP = 600.0          # a longer step of the wall clock between two lines is a set clock, not time
REPEAT = 2.0                # the same key again within this time is the same report, logged by a second function
COLD = 3.0                  # degrees under the target that count as still heating
WIDTH = 110

NUMBER = r'(-?\d{1,12}(?:\.\d{1,20})?)'
HEAD = re.compile(r'\[\w+\] (\d{4}-\d\d-\d\d) ([01]\d|2[0-3]):([0-5]\d):([0-5]\d),(\d{3}) '
                  r'\[[^\]]*\] \[[^\]]*\] ', re.ASCII)
# The levelling sensor's keys come as a Python dict, hence both quotes.
KEY = re.compile(r'''["']code["']: ?["']key(\d{1,4})["']''', re.ASCII)
VALUES = re.compile(r'''["']values["']: ?\[([^\]]{1,200})\]''')
PRINT_STATE = re.compile(r' print_stats: (\w+)', re.ASCII)
POSITION = re.compile(r' sd_pos=(\d{1,15})', re.ASCII)
HEATERS = {
    'bed': re.compile(r' heater_bed: target=' + NUMBER + ' temp=' + NUMBER, re.ASCII),
    'chamber': re.compile(r' chamber_heater: target=' + NUMBER + ' temp=' + NUMBER, re.ASCII),
    'nozzle': re.compile(r' extruder: target=' + NUMBER + ' temp=' + NUMBER, re.ASCII),
}
MARKS = [(kind, re.compile(pattern, re.ASCII)) for kind, pattern in (
    ('stats', r'Stats ' + NUMBER + '(:.*)'),
    ('file', r'work_handler start print, filename:(.+)'),
    ('start', r'Starting SD card print \(position (\d{1,15})\)'),
    ('finished', r'Finished SD card print'),
    ('exit', r'Exiting SD card print'),
    ('cancel', r'CANCEL_PRINT success'),
    ('boot', r'Start printer at '),
    ('shutdown', r'Transition to shutdown state: (.*)'),
    ('swap', r'Tn_data\[T\d\]\[mode\]: '),
    ('same', r'(?:is_continue_print, )?last_tnn\[\w+\] is the same with tnn'),
    ('cut', r'\[box\] cut sensor detected'),
    ('cut_ok', r'\[box\] cut to return(?!.*failed)'),
    ('cut_failed', r'cut to return failed index: '),
    ('move', r'extrude = ' + NUMBER + r', velocity: .*temp: ' + NUMBER),
    ('load', r'part: last_cmd, .{0,80}last_cmd: (T\d[A-D])'),
    ('feed', r'cmd: EXTRUDE_PROCESS'),
    ('target', r'dynamically_modify_pid target_temp:' + NUMBER),
    ('flush', r'flush; last_tnn: (\w+), current_tnn: (\w+)'),
    ('push', r'check_and_extrude extrude: ' + NUMBER),
    ('wheel', r'Tn_data\[T\d\]\[measuring_wheel\]: ' + NUMBER),
    ('swap_end', r'SET_GCODE_VARIABLE variable:z_safe_pause literal:0$'),
    ('swap_error', r'error: (\w+), last_tnn: (\w+), tnn: (\w+)'),
    ('retry', r'error: (\w+), error_tnn: '),
    ('box', r'state: ([A-Z]\w+)\[0x'),
    ('sensor', r'filament_sensor (true|false)'),
    ('repeat', r'the same err, last_err: '),
    ('dryer', r'fault detected, addr: \d+, side: ([LR]), mode: \w+, bitmask: 0x([0-9a-f]{1,2}),'),
)]
FAILED_STAGE = {'cut_err': 'cut', 'e_err_cut_err': 'cut', 'retrude_err': 'unload', 'box_extrude_err': 'load',
                'extruder_extrude_err': 'load', 'flush_err': 'flush'}
DRYER_KEYS = {1: 872, 2: 874, 4: 873, 8: 873, 16: 871, 32: 870}     # these reach the log as a bit only


class BadInput(Exception):
    """The log or the table cannot be used; the text says which file and why."""


@dataclasses.dataclass
class Temperature:
    """The nozzle at one moment of a swap; `age` is how old the measured value was, in seconds."""
    target: float | None
    measured: float | None
    age: float | None


@dataclasses.dataclass
class Swap:
    line: int
    clock: str
    begin: float
    from_slot: str = 'empty'
    to_slot: str = '?'
    chamber: float | None = None
    cut: Temperature | None = None
    load: Temperature | None = None
    flush: Temperature | None = None
    end: Temperature | None = None
    pushed_mm: float = 0.0
    wheel_mm: float | None = None
    seconds: float | None = None
    failed: str | None = None
    began_work: bool = False


@dataclasses.dataclass
class Error:
    line: int
    clock: str
    key: int
    values: str
    before: list[str]


@dataclasses.dataclass
class Wait:
    line: int
    clock: str
    seconds: float
    cause: str


@dataclasses.dataclass
class Job:
    """One print, or with `is_print` False the time between two prints."""
    line: int
    clock: str
    begin: float
    is_print: bool = True
    file: str = ''
    note: str = ''
    end_clock: str = ''
    seconds: float = 0.0
    ended: str = ''
    swaps: list[Swap] = dataclasses.field(default_factory=list)
    errors: list[Error] = dataclasses.field(default_factory=list)
    waits: list[Wait] = dataclasses.field(default_factory=list)
    dropped: int = 0

    def keep(self, kept, item):
        if len(kept) < KEEP:
            kept.append(item)
        else:
            self.dropped += 1


def printable(text, limit=160):
    """The text of a log made safe for a terminal: control and direction characters become escapes."""
    return ''.join(c if c.isprintable() else c.encode('unicode_escape').decode() for c in text[:limit])


def slot_name(slot):
    """T1B, the log's name of box 1 slot B, as the screen writes it: 1B. The log's None is an empty extruder."""
    return slot.removeprefix('T') if slot != 'None' else 'empty'


def lines(stream):
    """Yield (number, text). A line over LINE_LIMIT is cut and the rest of it skipped, so memory stays bounded."""
    number = 0
    while raw := stream.readline(LINE_LIMIT):
        number += 1
        rest = raw
        while rest and not rest.endswith(b'\n'):
            rest = stream.readline(LINE_LIMIT)
        yield number, raw.decode('utf-8', 'replace').rstrip('\r\n')


class Clock:
    """Seconds that run evenly although the printer's wall clock starts in 2020 and is set later.

    The statistics lines carry the time since boot; between two of them the steps of the wall clock count.
    """

    def __init__(self):
        self.now = 0.0
        self.wall = None
        self.day_text = ''
        self.day = 0
        self.uptime = None
        self.mark = 0.0

    def read(self, head):
        """Advance to a line's time stamp; False when it is no date."""
        date, hour, minute, second, milli = head.groups()
        if date != self.day_text:
            try:
                self.day = datetime.date.fromisoformat(date).toordinal()
            except ValueError:
                return False
            self.day_text = date
        wall = self.day * 86400 + int(hour) * 3600 + int(minute) * 60 + int(second) + int(milli) / 1000
        if self.wall is not None and 0 < wall - self.wall < CLOCK_JUMP:
            self.now += wall - self.wall
        self.wall = wall
        return True

    def anchor(self, uptime):
        """Take over a statistics line's time since boot; returns the seconds since the last one, 0 after a restart."""
        step = max(uptime - self.uptime, 0.0) if self.uptime is not None else 0.0
        if step:
            self.now = self.mark + step
        self.uptime, self.mark = uptime, self.now
        return step


class Reader:
    """Follows one log line by line and hands every finished job to `report`."""

    def __init__(self, report):
        self.report = report
        self.clock = Clock()
        self.stamp = ''
        self.line = 0
        self.job = None
        self.between = None
        self.file = 'with an unknown name'
        self.fresh = True               # no job mark seen: a running print began before this log
        self.heat = {}                  # heater -> (target, measured) of the last statistics line
        self.heat_at = None
        self.target = None              # the nozzle's, where it was set after that line
        self.goal = None                # the nozzle's last target in the history
        self.swap = None
        self.pushed = 0.0               # mm since the last reading of the box's wheel
        self.wheel = None
        self.history = collections.deque(maxlen=HISTORY)
        self.last_error = None          # (key, when)
        self.paused = None
        self.still = None

    # -- jobs ---------------------------------------------------------------------------------------------------------

    def current(self):
        """The running job, else the record of what happens between two prints."""
        if self.job:
            return self.job
        if self.between is None:
            self.between = Job(self.line, self.stamp, self.clock.now, is_print=False)
        return self.between

    def open_job(self, note=''):
        self.close_between()
        self.job = Job(self.line, self.stamp, self.clock.now, file=self.file, note=note)
        self.fresh = False
        self.paused = None
        self.still = None

    def close_job(self, ended):
        self.fresh = False
        self.close_swap()
        if self.job is None:
            return
        self.end_still()
        self.end_pause()
        self.job.ended = ended
        self.job.end_clock = self.stamp
        self.job.seconds = self.clock.now - self.job.begin
        self.report(self.job)
        self.job = None

    def close_between(self):
        self.close_swap()
        if self.between and (self.between.errors or any(s.failed for s in self.between.swaps)):
            self.between.end_clock = self.stamp
            self.between.seconds = self.clock.now - self.between.begin
            self.report(self.between)
        self.between = None

    def finish(self):
        self.close_job('the log ends here, the print was still ' + ('paused' if self.paused else 'running'))
        self.close_between()

    # -- waits --------------------------------------------------------------------------------------------------------

    def end_pause(self):
        if self.paused:
            line, stamp, begin, cause = self.paused
            self.add_wait(line, stamp, self.clock.now - begin, cause)
            self.paused = None

    def add_wait(self, line, stamp, seconds, cause):
        if self.job and seconds >= LONG_WAIT:
            self.job.keep(self.job.waits, Wait(line, stamp, round(seconds, 1), cause))

    def end_still(self):
        """The print file stood still since self.still; what a swap took of that time is told by the swap's own line."""
        if self.still is None or self.job is None:
            return
        _, line, stamp, begin, cold = self.still
        self.still = None
        now = self.clock.now
        if now - begin < LONG_WAIT:
            return
        rest = min(self.swap.begin, now) - begin if self.swap else now - begin
        for swap in reversed(self.job.swaps):
            end = swap.begin + (swap.seconds or 0.0)
            if end <= begin:
                break
            rest -= end - max(swap.begin, begin)
        heater, heating = max(cold.items(), key=lambda item: item[1], default=('', 0.0))
        if heating > rest / 2:
            cause = f'heating the {heater}'
        else:
            cause = 'the print file stood still, the heaters were warm; the log names no cause'
        self.add_wait(line, stamp, rest, cause)

    def watch_position(self, position, step):
        if self.job is None or self.paused:
            return
        if self.still is None or self.still[0] != position:
            self.end_still()
            self.still = (position, self.line, self.stamp, self.clock.now, collections.Counter())
        for heater, (target, measured) in self.heat.items():
            if measured < target - COLD:
                self.still[4][heater] += step

    # -- swaps --------------------------------------------------------------------------------------------------------

    def temperature(self):
        target, measured = self.heat.get('nozzle', (None, None))
        age = round(self.clock.now - self.heat_at, 1) if self.heat_at is not None else None
        return Temperature(self.target if self.target is not None else target, measured, age)

    def open_swap(self):
        self.close_swap()
        chamber = self.heat.get('chamber')
        self.swap = Swap(self.line, self.stamp, self.clock.now, chamber=chamber[1] if chamber else None)
        return self.swap

    def close_swap(self, failed=None):
        """End the running swap. One that never cut, loaded or flushed was a question to the box, not a swap."""
        swap, self.swap = self.swap, None
        if swap is None or not (swap.began_work or failed):
            return
        swap.seconds = round(max(self.clock.now - swap.begin, 0.0), 1)
        swap.end = self.temperature()
        swap.failed = failed
        job = self.current()
        job.keep(job.swaps, swap)

    def working_swap(self):
        """The running swap; a retry or a cut log starts in the middle of one."""
        swap = self.swap or self.open_swap()
        swap.began_work = True
        return swap

    # -- history and errors -------------------------------------------------------------------------------------------

    def note(self, text):
        """Remember an event for the errors that follow; a repeated one is counted, not listed again."""
        if self.history and self.history[-1][2] == text:
            self.history[-1][3] += 1
        else:
            self.history.append([self.clock.now, self.stamp, text, 1])

    def add_error(self, key, values=''):
        last, self.last_error = self.last_error, (key, self.clock.now)
        if last and last[0] == key and self.clock.now - last[1] < REPEAT:
            return
        job = self.current()
        before = [f'{stamp[11:19]} {text}' + (f' ({count} times)' if count > 1 else '')
                  for now, stamp, text, count in self.history if self.clock.now - now <= BEFORE]
        job.keep(job.errors, Error(self.line, self.stamp, key, values, before))
        self.note(f'error key{key}')

    # -- lines --------------------------------------------------------------------------------------------------------

    def feed(self, number, text):
        head = HEAD.match(text)
        if head is None or not self.clock.read(head):
            return
        self.line = number
        self.stamp = '{} {}:{}:{}'.format(*head.groups())
        rest = text[head.end():]
        for kind, pattern in MARKS:
            match = pattern.match(rest)
            if match:
                getattr(self, 'on_' + kind)(*match.groups())
                return
        if 'key' in rest:
            code = KEY.search(rest)
            if code:
                values = VALUES.search(rest)
                self.add_error(int(code.group(1)), printable(re.sub('["\']', '', values.group(1))) if values else '')

    def on_stats(self, uptime, text):
        step = self.clock.anchor(float(uptime))
        for heater, pattern in HEATERS.items():
            match = pattern.search(text)
            if match:
                self.heat[heater] = tuple(float(v) for v in match.groups())
                if heater == 'nozzle':
                    self.heat_at = self.clock.now
                    self.target = None
        match = PRINT_STATE.search(text)
        state = match.group(1) if match else ''
        if self.fresh and state in ('printing', 'paused'):
            self.open_job('it began before this log')
        elif self.fresh and state:
            self.fresh = False
        elif self.job and state in ('complete', 'cancelled', 'error'):
            self.close_job({'complete': 'finished', 'cancelled': 'cancelled', 'error': 'stopped by an error'}[state])
        match = POSITION.search(text)
        if match and state == 'printing':
            self.watch_position(int(match.group(1)), step)

    def on_file(self, name):
        self.file = printable(name.rsplit('/', 1)[-1])

    def on_start(self, position):
        if self.job and int(position):
            self.end_pause()
            self.note('the print went on')
            return
        self.close_job('a new print was started')
        self.open_job('' if int(position) == 0 else 'it goes on from the middle of the file')

    def on_finished(self):
        self.close_job('finished')

    def on_exit(self):
        if self.job and not self.paused:
            self.end_still()
            cause = 'paused'
            if self.last_error and self.clock.now - self.last_error[1] < BEFORE:
                cause += f' after key{self.last_error[0]}'
            self.paused = (self.line, self.stamp, self.clock.now, cause)
            self.note('the print paused')

    def on_cancel(self):
        self.close_job('cancelled' + (f' while {self.paused[3]}' if self.paused else ''))

    def on_boot(self):
        self.close_job('the printer or its firmware restarted')
        self.close_between()
        self.heat.clear()
        self.history.clear()
        self.clock.uptime = self.heat_at = self.target = self.goal = self.wheel = None

    def on_shutdown(self, message):
        code = KEY.search(message)
        self.add_error(int(code.group(1)) if code else 1, '' if code else printable(message))
        self.close_job('the firmware stopped')

    def on_swap(self):
        if self.swap is None or self.swap.began_work:
            self.open_swap()

    def on_same(self):
        self.swap = None

    def on_cut(self):
        if self.swap and self.swap.cut is None:
            self.swap.began_work = True
            self.swap.cut = self.temperature()

    def on_cut_ok(self):
        self.note('the cutter came back')

    def on_cut_failed(self):
        self.note('the cutter did not come back')

    def on_move(self, length, temperature):
        if float(length) < 0:
            self.note(f'the extruder pulled {-float(length):g} mm back at {float(temperature):g} C')

    def on_load(self, slot):
        self.working_swap().to_slot = slot_name(slot)
        self.note(f'loading {slot_name(slot)} began')

    def on_feed(self):
        if self.swap and self.swap.load is None:
            self.swap.load = self.temperature()

    def on_target(self, target):
        self.target = float(target)
        if self.target != self.goal:
            self.goal = self.target
            self.note(f'nozzle target {self.goal:g} C')

    def on_flush(self, last, current):
        swap = self.working_swap()
        swap.from_slot, swap.to_slot = slot_name(last), slot_name(current)
        self.note(f'flushing {swap.from_slot} out with {swap.to_slot} began')

    def on_push(self, length):
        self.pushed += float(length)
        if self.swap:
            self.swap.flush = self.swap.flush or self.temperature()
            self.swap.pushed_mm += float(length)

    def on_wheel(self, value):
        last, self.wheel = self.wheel, float(value)
        pushed, self.pushed = self.pushed, 0.0
        if last is None or not pushed:
            return
        moved = abs(self.wheel - last)
        if self.swap:
            self.swap.wheel_mm = (self.swap.wheel_mm or 0.0) + moved
        self.note(f"the extruder pushed {pushed:g} mm, the box's wheel turned {moved:.1f} mm")

    def on_swap_end(self):
        self.close_swap()

    def on_swap_error(self, name, last, current):
        stage = FAILED_STAGE.get(name)
        if stage is None:
            return
        swap = self.working_swap()
        swap.from_slot, swap.to_slot = slot_name(last), slot_name(current)
        self.close_swap(failed=stage)

    def on_retry(self, name):
        self.note(f'a retry after {name} was asked for')

    def on_box(self, state):
        if state != 'OK':
            self.note(f'the box answered {state}')

    def on_sensor(self, seen):
        self.note("the extruder's sensor saw " + ('filament' if seen == 'true' else 'no filament'))

    def on_repeat(self):
        self.note('the same error again, not shown on the screen')

    def on_dryer(self, side, bits):
        key = DRYER_KEYS.get(int(bits, 16))
        if key:
            self.add_error(key, side)


def duration(seconds):
    minutes, rest = divmod(int(seconds), 60)
    return f'{minutes // 60} h {minutes % 60:02d} min' if minutes >= 60 else f'{minutes} min {rest:02d} s'


def swap_line(swap):
    def nozzle(name, t):
        if t is None:
            return f'{name} -'
        old = f' ({t.age:.0f} s old)' if t.age is not None and t.age > 5 else ''
        target = '?' if t.target is None else f'{t.target:g}'
        measured = '?' if t.measured is None else f'{t.measured:.0f}'
        return f'{name} {target}/{measured}{old}'

    wheel = '-' if swap.wheel_mm is None else f'{swap.wheel_mm:.1f}'
    chamber = '-' if swap.chamber is None else f'{swap.chamber:.0f}'
    stages = ', '.join(nozzle(n, getattr(swap, n)) for n in ('cut', 'load', 'flush', 'end'))
    failed = f'  FAILED at the {swap.failed}' if swap.failed else ''
    return (f'{swap.clock[11:]}  {swap.from_slot} -> {swap.to_slot}  nozzle target/measured C: {stages};'
            f' pushed {swap.pushed_mm:g} mm, wheel {wheel} mm; {swap.seconds:.0f} s; chamber {chamber} C{failed}')


def swap_summary(swaps):
    times = [s.seconds for s in swaps if not s.failed]
    text = f'{len(swaps)} filament swap{"s" if len(swaps) != 1 else ""}: {len(times)} good'
    if len(times) == 1:
        text += f' ({times[0]:.0f} s)'
    elif times:
        text += f' ({min(times):.0f} to {max(times):.0f} s, median {statistics.median(times):.0f} s)'
    return text + f', {len(swaps) - len(times)} failed'


def plain(text):
    """A text of the page without its marks; a link gives its place."""
    return re.sub(r'\[([^\]]+)\]\(([^)]+)\)', r'\1 (docs/\2)', text.replace('](#', '](errors.md#')).replace('**', '')


def print_error(error, row, explain, full):
    values = f', values: {error.values}' if error.values else ''
    shown = row.get('shown', row['screen'])
    if isinstance(shown, list):
        shown = ' or '.join(map(str, shown))
    shown = 'nothing on the screen' if shown in ('log', 'answer') else f'on the screen {shown}'
    print(f'  ERROR {error.clock[11:]} key{error.key}, {shown}{values} (line {error.line})')
    if explain:
        for name, title in LINES.items():
            if row.get(name, '-') != '-':
                print(textwrap.fill(f'{title}: {plain(row[name])}', WIDTH, initial_indent=' ' * 4, subsequent_indent=' ' * 6))
    else:
        print('    explained above')
    if error.before:
        print('    the minute before:')
        for text in error.before if full else error.before[-12:]:
            print('      ' + text)


def print_job(job, table, full):
    if job.is_print:
        print(f'\nPrint {job.file}\n  start {job.clock} (line {job.line})' + (f', {job.note}' if job.note else ''))
        print(f'  end   {job.end_clock}, after {duration(job.seconds)}: {job.ended}')
    else:
        print(f'\nBetween two prints, {job.clock} to {job.end_clock}')
    if job.swaps:
        print('  ' + swap_summary(job.swaps))
    for swap in job.swaps:
        if full or swap.failed:
            print('    ' + swap_line(swap))
    explained = set()
    for error in job.errors:
        row = table.get(error.key, {'screen': str(error.key + 2000), 'cause': 'this key is not in the table'})
        print_error(error, row, error.key not in explained, full)
        explained.add(error.key)
    for wait in job.waits:
        print(f'  WAIT  {wait.clock[11:]} {duration(wait.seconds)}: {wait.cause} (line {wait.line})')
    if job.dropped:
        print(f'  {job.dropped} more swaps, errors or waits are not listed')


def json_job(job, table):
    record = dataclasses.asdict(job)
    del record['begin']
    for swap in record['swaps']:
        del swap['begin'], swap['began_work']
        swap['pushed_mm'] = round(swap['pushed_mm'], 1)
        swap['wheel_mm'] = round(swap['wheel_mm'], 1) if swap['wheel_mm'] is not None else None
    for error in record['errors']:
        row = table.get(error['key'])
        error['screen'] = row['screen'] if row else str(error['key'] + 2000)
        error['cause'] = row['cause'] if row else None
    print(json.dumps(record, ensure_ascii=True))


def load_table(path):
    """key number -> row of docs/error_keys.json."""
    try:
        data = json.loads(path.read_text('utf-8'))
    except (OSError, ValueError) as error:
        raise BadInput(f'the table of error keys, {path}: {error}') from error
    if data.get('version') != TABLE_VERSION:
        raise BadInput(f'the table of error keys, {path}: version {data.get("version")!r}, not {TABLE_VERSION}')
    groups = {group['name']: {name: group[name] for name in LINES if name in group} for group in data['groups']}
    return {row['key']: groups[row['group']] | row for row in data['keys']}


def open_log(path):
    """Open a regular file only: a pipe or a device could block or never end."""
    try:
        handle = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
    except OSError as error:
        raise BadInput(f'{path}: {error.strerror}') from error
    if not stat.S_ISREG(os.fstat(handle).st_mode):
        os.close(handle)
        raise BadInput(f'{path}: not a regular file')
    return os.fdopen(handle, 'rb')


def explain(stream, report):
    """Read a log and call `report` with every job in order; returns the number of lines read."""
    reader = Reader(report)
    number = 0
    for number, text in lines(stream):
        reader.feed(number, text)
    reader.finish()
    return number


def main():
    parser = argparse.ArgumentParser(description='Say in plain words what went wrong with a print.')
    parser.add_argument('log', help='a klippy.log of a K2 Plus')
    parser.add_argument('--full', action='store_true', help='list every filament swap and the whole minute before')
    parser.add_argument('--json', action='store_true', help='one JSON object per job and line')
    options = parser.parse_args()
    if isinstance(sys.stdout, io.TextIOWrapper):
        sys.stdout.reconfigure(errors='backslashreplace')
    found = 0

    def report(job):
        nonlocal found
        found += 1
        if options.json:
            json_job(job, table)
        else:
            print_job(job, table, options.full)

    try:
        table = load_table(TABLE)
        with open_log(options.log) as stream:
            count = explain(stream, report)
        if not found and not options.json:
            print(f'No print and no error key in the {count} lines of this log.')
        sys.stdout.flush()
    except BadInput as error:
        sys.exit(f'explain_log: {error}')
    except BrokenPipeError:     # the reader, such as head, has seen enough
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())


if __name__ == '__main__':
    main()
