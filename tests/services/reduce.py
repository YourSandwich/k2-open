"""What two starts of a service left, stock's and ours, without clocks and process numbers, for start_diff.sh to compare.

usage: python3 -I tests/services/reduce.py STOCK OURS      two folders, in each: reads raw.log or raw.lines, raw.commands, trace/;
writes log, commands, files
log: one thread after the other, since two of them may write in either order. Creality's logger mixes the lines of two threads
that write at the same moment (notes/issues/master_server.md): such a line only counts, on both sides.
raw.lines is the log of a program whose threads start in no fixed order: each different line of it once, sorted. What only one side
has is left out, and counted, where it always stood next to another thread's line.
files: every file, queue and program the service and its children asked the system for, each once, sorted. Of a shell's pipeline
the shell's command line stands for its parts: they write into one trace at the same time and tear each other's lines.
"""
import re
import sys
from datetime import datetime
from pathlib import Path

LINE = re.compile(r'^\[([^]]{26})[^]]*\]-\[([^]]*)\]-\[([^]]*)\]-(.*)$')  # [time]-[level]-[thread]-[place] text
SAME_MOMENT = 0.05  # seconds
# The result comes in a print of its own, behind what other processes have written meanwhile, and never for an execve.
PATH, LIST, WORD = r'"[^"\n]*"', r'\{(?:"[^"\n]*",)*NULL\}', r'(?:0x[0-9a-f]+|[A-Z0-9_|]+)'
CALL = re.compile(rf'(\d+) ((?:open|openat|execve|execveat|unlink|unlinkat|rename|mkdir|access|stat64|lstat64|readlink)'
                  rf'\((?:AT_FDCWD,|\d+,)?{PATH}(?:,(?:{PATH}|{LIST}|{WORD}))*\)|(?:msgget|connect)\(\d+(?:,{WORD})*\))')
KEY_AND_FLAGS = re.compile(r'msgget\((\d+,\d+).*')  # behind them the trace prints what lies in the registers
# the last three: a file number, which thread was first; an address in a name; a password
CHANGES = re.compile(r"0x[0-9a-f]{6,}|/proc/\d+|/dev/shm/\S*\.\d+|(?<=connect\()\d+|(?<=\.tmp)\d{6,}|-p'[^']*'")
TIMES = re.compile(r'\b1[789]\d{8}\b|\d{4}-\d\d-\d\d__?\d\d-\d\d-\d\d|Date: .* GMT')
OF_THE_RUN = re.compile(r'(matList:|memery usage: |"(?:canUseSize|usedSize|other)": )[-\w.]+'  # an address, sizes
                        r'|(print work (?:photo = \S*?\.png|printid = \d+:print-\d\d))(?s:.*)')  # it logs what lies behind these
VALUES = ('[cloudMqttServer.cpp:456]', '[cloudMqttServer.cpp:491]')  # the scene has the values; how many go up at once hangs on the clock
MIXED = '(at the same moment as another thread)'


def entries(path):
    """The lines of a log: thread, text, and whether another thread wrote at the same moment."""
    lines, thread = [], 'main_thread'
    for line in path.read_text(errors='replace').splitlines():
        if match := LINE.match(line):
            time, level, thread, text = match.groups()
            lines.append([thread, datetime.fromisoformat(time).timestamp(), f'[{level}]-{text}'])
        elif lines:
            lines[-1][2] += '\n' + line
    for before, line, after in zip([None, *lines], lines, [*lines[1:], None]):
        yield line[0], line[2], any(other and other[0] != line[0] and abs(other[1] - line[1]) < SAME_MOMENT for other in (before, after))


def threads(folder):
    """The log's lines for each thread, the threads in the order of their start."""
    found = {}
    for thread, text, near in entries(folder / 'raw.log'):
        found.setdefault(thread, []).append(MIXED if near else text)
    return [found[name] for name in sorted(found, key=lambda name: int(name) if name.isdigit() else 0)]


def different_lines(folder):
    """Each different line, and whether it always stood next to another thread's."""
    found = {}
    for _, text, near in entries(folder / 'raw.lines'):
        if not any(place in text for place in VALUES):
            text = OF_THE_RUN.sub(r'\1\2*', TIMES.sub('*', text)).rstrip('\n')
            found[text] = found.get(text, True) and near
    return found


def files(folder):
    """The calls, and the text of the service's own trace: its number is the lowest, the other traces are its children's. A scene may
    start the service again: then that trace has its queues in it too."""
    texts = {trace.name: trace.read_text(errors='replace') for trace in sorted((folder / 'trace').iterdir(), key=lambda trace: int(trace.name))}
    own = [name for name, text in texts.items() if name == next(iter(texts)) or 'msgget(' in text]
    calls = {call for name, text in texts.items() for number, call in CALL.findall(text) if name in own or number == name}
    return {KEY_AND_FLAGS.sub(r'msgget(\1)', CHANGES.sub('*', TIMES.sub('*', call))) for call in calls}, ''.join(texts[name] for name in own)


def torn(call, text):
    """Whether another thread's calls stand between the words of this execve, whose child shares the service's trace."""
    words = [re.escape(word) for word in re.findall(PATH, call)]
    return call.startswith('execve(') and re.search(r'execve\(' + ''.join('.{0,300}?' + word for word in words), text, re.S)


sides = [Path(arg) for arg in sys.argv[1:3]]
logs = [threads(side) if (side / 'raw.log').exists() else None for side in sides]
if all((side / 'raw.lines').exists() for side in sides):
    found = [different_lines(side) for side in sides]
    mixed = {text for one, other in (found, found[::-1]) for text, near in one.items() if near and text not in other}
    logs = [[sorted(lines.keys() - mixed)] for lines in found]
    print(f'log: {len(mixed)} lines of one side alone are left out: two threads wrote at the same moment')
for one, other in zip(*(log or [] for log in logs)):
    for n in range(min(len(one), len(other))):
        if MIXED in (one[n], other[n]):
            one[n] = other[n] = MIXED
(stock, stock_text), (ours, our_text) = (files(side) for side in sides)
calls = [stock | {call for call in ours - stock if torn(call, stock_text)}, ours | {call for call in stock - ours if torn(call, our_text)}]
for side, log, called in zip(sides, logs, calls):
    if log is not None:
        (side / 'log').write_text(''.join(f'{line}\n' for thread in log for line in thread))
    (side / 'commands').write_text(TIMES.sub('*', (side / 'raw.commands').read_text()))
    (side / 'files').write_text(''.join(f'{call}\n' for call in sorted(called)))
