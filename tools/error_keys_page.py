"""Check docs/error_keys.json against the code that raises the keys, and docs/errors.md against the JSON.

Fails when a module raises a key the table lacks, when a row names a line that does not hold its key, when a named scenario
is not recorded or does not report the key, when a number of the printer's own programs stands in no source (a place
closed:PROGRAM:FILE is a program whose source is not in this repository, nothing is looked up there), when the screen shows
another number or another text, when a link of the page goes nowhere, or when the page is not what the table gives.
Creality's Python files are read from $K2_ROOTFS (default ~/k2-firmware/1.1.8.0/rootfs); without them their rows are reported as skipped.
Whether the numbers under "never" are the right ones is checked by tools/error_census.py.

A row takes from its group what it does not say itself; "-" leaves the line out.
usage: python3 tools/error_keys_page.py [--write]     --write makes docs/errors.md from the JSON
"""
import ast
import collections
import json
import os
import re
import sys
import warnings
from pathlib import Path

from explain_log import LINES

ROOT = Path(__file__).resolve().parent.parent
TABLE = ROOT / 'docs' / 'error_keys.json'
PAGE = ROOT / 'docs' / 'errors.md'
DIALOGS = ROOT / 'notes/protocol/display_server/dialogs.md'
FILTER = ROOT / 'programs/master_server/Control/FaultCodeFilterManager.c'
PRINTER = "From the printer's own programs"
MESSAGES = 'Messages without a number'
CHECK = 'Self-check'
WIFI = 'Joining a Wi-Fi network'
NEVER = 'Numbers this printer never shows'
SURE = {'seen', 'played', 'read'}  # on a printer, on a PC with Creality's programs, in the code
UNKNOWN = 'Unknown exception'  # what the screen says for a number without a sentence
ROOTFS = Path(os.environ.get('K2_ROOTFS', Path.home() / 'k2-firmware/1.1.8.0/rootfs'))
KLIPPY = ROOTFS / 'usr/share/klipper/klippy'
KEY = re.compile(r'\bkey(\d{1,4})\b')
CODED = re.compile(r'\{"code"\s*:\s*"key(\d{1,4})"')
CONSTANT = re.compile(r'^(\w+) = .*\bkey(\d{1,4})\b')
FILLED_IN = re.compile(r'^\s+key = (\d{1,4})$')  # in serialhdl.py, for a message with "key%s"
NOT_ERRORS = {609: 'a sample record in load_ai.py', 701: 'a record for Creality\'s cloud in tool.py'}
NOT_SHOWN = {3: 'left out by AppPrintAutoHandleError', 61: 'left out by GcodeCmdResAnlClassifyFault', 298: 'answered with a restart of the firmware',
             343: 'answered with writing a board', 344: 'the same', 345: 'the same',
             178: 'written into the log by webhooks.py', 185: 'the same, by gcode_macro.py', 186: 'the same'}
ANSWERS = {179, 180, 183, 184, 187}  # webhooks.py gives them to the program that asked
SILENT = {'log': 'only in the log', 'answer': 'only in the answer to a program'}
# homing.py (20) and klippy.py (26 to 28, 164) cannot read their own message again: it holds another one or the end of a line.
# toolhead.py catches 76 and says that the kinematics cannot be loaded.
ELSEWHERE = {20: 2060} | dict.fromkeys((26, 27, 28, 76, 164), 3002)
BROKEN = 'log', 2060, 3002  # a message that master-server cannot read: nothing, or the number for a stop or a failed start without a reason
BY_AXIS = {22: [2573, 2577, 2581], 23: [2573, 2577]}  # ui_Screen_Widgets.c takes the axis out of the value; 23 never comes from Z
SOMETIMES = {2564}  # shown as 2060 after a command that has nothing to do with the nozzle
FAULT_DICT = re.compile(r"'\d+': \['key(\d+)'")
CASE = re.compile(r' ?(\*\*[^*]+:\*\*)')  # as in **No print:**
NEXT = re.compile(r'(?<=[.?!]) (?:Then (\w))?')  # between two sentences
LINKS = {'Filament box (CFS): load, cut, flush, unload': 'More about these, with causes and the bugs around Retry: [CFS](cfs/README.md).',
         'Motors': 'More: [motors](motors.md).', 'Levelling sensor in the nozzle': 'More: [nozzle probe](probe.md).',
         'Heaters, temperature sensors and fans': 'More: [why the boards do not switch off by themselves](bugs.md#an-overheated-sensor-does-not-stop-the-board).'}
INTRO = """# Errors on the screen

Tap the [number](#the-numbers), or search this page for the sentence on the screen. Many errors show nothing but a number and
"Unknown exception": they are here too. Everything is for firmware `1.1.8.0`.

"""
STOPPED = """## My print stopped

**Keep your hands out of a printer that prepares a print or has just failed to home,** also when nothing moves and when it says paused:
head and bed start again by themselves, after seconds or minutes. Hands in only when it is switched off, or when you have pressed Stop
and nothing has moved for a while.

**Look at the temperature of the nozzle.** In a pause it goes to 140 °C as a rule, but not always, and bed and
chamber stay hot for as long as nobody comes. If you give the print up, set all of them to 0.

| What you see | What to do |
|---|---|
| A number, or "Unknown exception" | tap the number [below](#the-numbers). [The buttons](#the-buttons) says which one to press |
| "Paused", and no message | the box may be loading the next spool of the same filament: that takes a minute or two, and the print goes on by itself, so keep your hands out until then. Otherwise perhaps you hid the message: a touch beside it does that. The reason stands at the end of [the log](#the-log) |
| 0 %, and nothing moves | did you start it in Fluidd? Then the homing or the measuring of the bed has failed, or the file has an apostrophe in its name or a [flush volume with a decimal point](../notes/issues/klipper.md#a-flush-volume-with-a-decimal-point-the-file-never-prints). Press the emergency stop in Fluidd, then switch the printer off and on |
| The head stands at the back in a change of filament, for more than five minutes | is a spool stuck? Free it. If nothing moves then either, switch the printer off and on |
| It goes on, but nothing comes out of the nozzle | press Pause and look at the spool and the tube. With the CFS the printer notices it by itself after about 40 seconds, but only once in a print. From the spool holder it notices only that the filament has run out, not that the nozzle is blocked |
| You pressed Retry, and nothing happens | free the filament first. Then type `BOX_TNN_RETRY_PROCESS` into the console of Fluidd (the head moves), or switch the printer off and on |
| Stop does nothing | press the emergency stop in Fluidd, or switch the printer off |
| The screen is dark or does not react | look in Fluidd whether it still prints. If not, switch the printer off and on |
| You have switched it off and on | press ["Resume printing"](#resume-printing) when the printer asks, but only when the cause is gone and filament reaches the head |

Fluidd is the printer's own web page: open `http://ADDRESS:4408`, with the address of your printer.

## The numbers

"""
BUTTONS = """## The buttons

- **Retry** does the step that failed once more and then goes on with the print by itself.
- **OK** closes the message. A touch beside it only hides it. A paused print stays paused. After a motor error OK also clears the
  error. After some numbers it also hides the next error: [which ones](#when-an-error-comes-back).
- **Resume** goes on with a paused print. After an error in a change of filament it loads the new filament only when the head is
  empty. If filament is still in the head, the printer leaves the change out and says nothing. Only when no filament comes, it pauses
  after about 40 seconds with [FO0528](#528), once in a print.
- <a name="resume-printing"></a>**Resume printing** is what the printer offers when you switch it on after a print was cut off. The
  print goes back to the start of the layer. Look first whether the part still sticks to the plate. Below 1 mm of height, or with the
  setting for power loss off, the printer does not offer it and the print is lost.

**After a message of the CFS,** once you have removed the cause:

| What happened | Press | The other way |
|---|---|---|
| You are printing, and a change of filament or the feed failed | Retry | OK and Resume can leave the change or the rest of the flush out |
| The same, but [2846](#2846) or [2847](#2847) came during a change of filament | OK, load the slot of the new colour on the screen, then Resume | Retry leaves out the rest of the flush |
| You paused, and a load by hand failed | OK, then load again | Retry [starts the print again](../notes/issues/box_wrapper.md#retry-after-a-failed-load-by-hand-starts-the-print-again) |
| The part is finished, only the filament could not be put away | OK, then Stop | Retry or Resume [leaves the nozzle at full heat](../notes/issues/box_wrapper.md#retry-at-the-end-of-a-print-leaves-the-nozzle-at-full-heat) |
| You have already stopped the print, or nothing prints | OK, and only then load or unload | Retry after a Stop, or a load before the OK, [leaves the nozzle hot](../notes/issues/box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot): set it to 0 °C. After a Retry on 2846 or 2847 also switch the printer off and on before the next print, once the nozzle is below 50 °C. Without that the next tangled spool can bring no message |

**Close these messages on the printer's screen,** not in the app or in Creality Print: the message goes away there too, but the box
can keep its error. If one is gone without an OK on the screen, also because a later message took its place, type `BOX_ERROR_CLEAR`
into the console of Fluidd before you load or print again. When nothing prints, switching the printer off and on does it too.

If the nozzle is hot and nothing prints, set it to 0 °C yourself. [2831](#2831), [2834](#2834), [2840](#2840) and [2852](#2852) have no
Retry: do what stands there.

<a name="after-retry"></a>**After Retry in a change of filament** the nozzle can still have the temperature of the old filament. Look at
it when the print goes on, and set the right one on the screen.

"""
LOG = """## The log

`klippy.log` has the details of an error: open `http://ADDRESS:4408` in a browser, with the address of your printer, or read
`/mnt/UDISK/printer_data/logs/klippy.log` on the printer. There an error has the number minus 2000: `FS2831` is `key831`. For a whole log use

```bash
python3 tools/explain_log.py klippy.log
```

It prints every error in the log with the same explanation.

"""
LOG_ONLY = "The screen says nothing at these. They stand in `klippy.log`, in the console of a web page or in the answer to a program: "
OUTRO = """
## When an error comes back

Some errors stay away after you close them until the printer has something to do:

| On the screen | Comes back when |
|---|---|
| 109 | the nozzle heats or the print resumes |
| 2509, 2515 | the nozzle heats |
| 2511 | the chamber heats |
| 110, 111, 2000, 2001, 2060, 2092 to 2094, 2294, 2353 to 2355, 2564, 2571, 2798, 3000 to 3002 | anything is started |

**After OK on one of these the printer does not show the next error, whichever it is.** Only 110, 111, 2353 and 2354 do not do this. A
print can then stand still without a message: the end of `klippy.log` has the error. Switch the printer off and on before the next print.

**The same CFS error twice** is shown once. The log then has a line `the same err, last_err`.

## For your own tools

[`error_keys.json`](error_keys.json) has all of this as data, and for each error the lines that raise it and a recorded run where there is one.
`python3 tools/error_keys_page.py` compares it with the source and with your copy of the firmware. `--write` makes this page from it.
The screen's own texts are in
[dialogs.md](../notes/protocol/display_server/dialogs.md).
"""
PRINTER_INTRO = """These do not come from Klipper but from `master-server`, the program behind the screen. They are not in `klippy.log`, but in
`master-server`'s own log in `/mnt/UDISK/creality/userdata/log/`.
"""

MESSAGES_INTRO = """Klipper has messages without a number. They stand in `klippy.log` and in the console of a web page. Here `..` is a name or a
value. A message that has no number and is not here comes from a module that the configuration of the K2 Plus does not load.
"""
CHECKS = """
The first start and the page for calibration run these checks one after the other. A check that failed gets a red cross. The page
names no reason: **look for a number on the screen or in `klippy.log` first.** The log of `display-server` has `start singlecheck` and the
number of the check.

| Number | Check | A cross means |
|---|---|---|
| 0 | Nozzle heating | there is no cross: the check waits until the nozzle is 10 °C warmer, without a limit. Mostly [2564](#2564) comes before. After five minutes switch the printer off and check the cables of the nozzle |
| 1 | Heated-bed heating | there is no cross: the check waits until the bed is 5 °C warmer, without a limit. Mostly [2565](#2565) comes before. After five minutes switch the printer off and check the cables of the bed |
| 2 | Hotend cooling fan | the fan did not turn 5 s after the start. Look for something in the fan, then check its cable |
| 3 | Model fan | the same for the fan that cools the print |
| 4 | Cutter calibration | the command failed, with a number of its own: [cutter calibration](#cutter-calibration) |
| 5 | Input shaping | the command failed: [vibration measurement](#vibration-measurement) |
| 6 | Auto leveling, in the first start Z offset calibration | the command failed: [homing and levelling](#homing-moves-and-bed-levelling) |
| 7 | Belt tension | the command failed: [belt tension](#belt-tension) |
"""
WIFI_RESULTS = """
`wifi-server` writes the result into its log as `wifi connect response;  cur =` and a number.

| Number | On the screen | Meaning |
|---|---|---|
| 0 | "Connection failed" | the network could not be joined. A password has 8 to 63 characters, a name at most 32 |
| 1 | | joined, and the printer has an address |
| 2 | | it tries |
| 3 | "Incorrect password" | |
| 4 | "Connection timeout" | no program sends it |
| 5 | "Can't find the hotspot" | the network is not in range, or hides its name |
| 6 | nothing | the network refused the printer. Look into the router: a list of allowed devices, or too many of them |
"""
NEVER_INTRO = """Creality's files name these numbers too, but a K2 Plus with firmware `1.1.8.0` does not send them.
"""


def without_comment(line):
    """A source line up to a # that begins a comment line; a # inside a message stays."""
    return '' if line.lstrip().startswith('#') else line


def raised_keys(path):
    """key -> [line numbers] of a source file, comment lines left out."""
    found = collections.defaultdict(list)
    for number, line in enumerate(path.read_text('utf-8', 'replace').splitlines(), 1):
        for key in KEY.findall(without_comment(line)):
            found[int(key)].append(number)
        if match := FILLED_IN.match(line):
            found[int(match[1])].append(number)
    return found


def constants(path):
    """name -> key of the messages a module defines at its top; plus the fault dictionaries' keys under ''."""
    names, faults = {}, set()
    for line in path.read_text('utf-8').splitlines():
        match = CONSTANT.match(line)
        if match:
            names[match.group(1)] = int(match.group(2))
        faults.update(int(k) for k in FAULT_DICT.findall(line))
    return names, faults


def line_holds(key, line, names, faults):
    """Whether a source line raises the key: by number, by the name of its message, or out of a fault dictionary."""
    if key in (int(k) for k in KEY.findall(line) + FILLED_IN.findall(line)):
        return True
    if any(names[name] == key for name in re.findall(r'\w+', line) if name in names):
        return True
    return key in faults and ('motor_error_dict.get' in line or 'motor_warning_dict.get' in line)


def recorded_scenarios():
    """scenario name -> keys reported in its recording."""
    found = collections.defaultdict(set)
    name = ''
    for path in sorted((ROOT / 'tests/recorded').glob('*drive*.txt')):
        with open(path, encoding='utf-8', errors='replace') as recording:
            for line in recording:
                if line.startswith('== '):
                    name = line[3:].strip()
                elif 'key' in line:
                    found[name].update(int(k) for k in KEY.findall(line))
    return found


def check_rows(table):
    """Every complaint about the rows, and how many of stock's lines could not be read."""
    faults_found, skipped = [], 0
    groups = {g['name'] for g in table['groups']}
    counts = collections.Counter(row['key'] for row in table['keys'])
    faults_found += [f'key{key} has {n} rows' for key, n in counts.items() if n > 1]
    scenarios = recorded_scenarios()
    sources = {}
    for row in table['keys']:
        key = row['key']
        if row['group'] not in groups:
            faults_found.append(f'key{key}: unknown group {row["group"]!r}')
        if not re.fullmatch(rf'(?:[A-Z]{{2}})?{key + 2000:04d}', row['screen']):
            faults_found.append(f'key{key}: screen {row["screen"]!r}')
        if row.get('scenario') and key not in scenarios.get(row['scenario'], ()):
            faults_found.append(f'key{key}: scenario {row["scenario"]} does not report it')
        for place in row['at']:
            name, number = place.rsplit(':', 1)
            path = ROOT / name if name.startswith('klipper/modules/') else KLIPPY / name.removeprefix('klippy/')
            if path not in sources:
                sources[path] = (path.read_text('utf-8', 'replace').splitlines(), *constants(path)) \
                    if path.is_file() else None
            if sources[path] is None:
                skipped += 1
                continue
            text, names, faults = sources[path]
            line = text[int(number) - 1] if 0 < int(number) <= len(text) else ''
            if not line_holds(key, without_comment(line), names, faults):
                faults_found.append(f'key{key}: {place} does not raise it')
    return faults_found, skipped


def check_words(table):
    """Every row that leaves out what a reader in front of the printer needs."""
    for row in (full(row, table) | {'own': row} for row in [*table['keys'], *table['printer']]):
        number, own = number_of(row), row['own']
        if silent := [LINES[field] for field in ('cause', 'do', 'then', 'heat') if field not in row]:
            yield f'{number}: nothing about {", ".join(silent)}'
        if row.get('sure') not in SURE:
            yield f'{number}: how sure {row.get("sure")!r}'
        if 'then' in own and 'heat' not in own and 'group' in own:
            yield f'{number}: what the printer does is its own, and what stays hot comes from the group'


def unreadable(path):
    """The keys of a Python file whose message is never JSON: master-server cannot read it, and the screen shows nothing."""
    good = collections.defaultdict(list)
    with warnings.catch_warnings():
        warnings.simplefilter('ignore', SyntaxWarning)  # escapes that a newer Python does not like
        tree = ast.parse(path.read_text('utf-8', 'replace'))
    filled = {id(node.left) for node in ast.walk(tree) if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Mod)}
    for node in ast.walk(tree):
        if isinstance(node, ast.Constant) and isinstance(node.value, str) and (match := CODED.match(node.value)):
            text = re.sub(r'%(?:\.\d+)?[dfrsx]', '1', node.value) if id(node) in filled else node.value
            try:
                json.loads(text, strict=False)
            except ValueError:
                good[int(match[1])].append(False)
            else:
                good[int(match[1])].append(True)
    return {key for key, found in good.items() if not any(found)}


def changed_numbers(source):
    """number -> the one that master-server shows in its place, from the text of FaultCodeFilterManager.c."""
    changed = {}
    for numbers, body in re.findall(r'((?:    case \d+:\n)+)(.*?\n        break;)', source, re.DOTALL):
        if new := re.search(r'fault->code = (\d+);\s*fault->error = 0;', body):
            changed.update({int(number): int(new[1]) for number in re.findall(r'\d+', numbers)})
    for first, end, new in re.findall(r'fault->code >= (\d+) && fault->code < (\d+)\) \{.*?fault->code = (\d+);', source, re.DOTALL):
        changed.update({number: int(new) for number in range(int(first), int(end))})
    return {number: new for number, new in changed.items() if number != new and number not in SOMETIMES}


def check_shown(table):
    """Every key that the screen shows otherwise than its row says."""
    changed = changed_numbers(FILTER.read_text('utf-8')) if FILTER.is_file() else None
    numbers = {number_of(row) for row in [*table['keys'], *table['printer']]}
    broken = {}
    for row in table['keys']:
        key, number = row['key'], number_of(row)
        files = {KLIPPY / place.rsplit(':', 1)[0].removeprefix('klippy/') for place in row['at'] if place.startswith('klippy/')}
        for path in files - set(broken):
            broken[path] = unreadable(path) if path.is_file() else None
        found = [broken[path] for path in files]
        if key in NOT_SHOWN:
            shown = 'log'
        elif key in BY_AXIS:
            shown = BY_AXIS[key]
        elif key in ANSWERS:
            shown = 'answer'
        elif key in ELSEWHERE:
            shown = ELSEWHERE[key]
        elif None in found and row.get('shown') in BROKEN:
            continue  # Creality's file is not here to tell
        elif found and None not in found and all(key in keys for keys in found):
            shown = row['shown'] if row.get('shown') in BROKEN else 'log'
        elif changed is None:
            continue  # the source that changes the numbers is not here to tell
        else:
            shown = changed.get(number)
        if row.get('shown') != shown:
            yield f'key{key}: the screen shows {shown or number}, the row says {row.get("shown", number)}'
        for other in screen_numbers(shown):
            if other not in numbers:
                yield f'key{key}: no row for {other}, which the screen shows'


def check_complete(table):
    """The keys the code raises and the table lacks, and the reverse."""
    known = {row['key'] for row in table['keys']}
    raised = set()
    modules = sorted((ROOT / 'klipper' / 'modules').glob('*.py'))
    stock = sorted(KLIPPY.rglob('*.py'))
    for path in modules + stock:
        keys = {k for k in raised_keys(path) if k not in NOT_ERRORS}
        raised |= keys
        for key in sorted(keys - known):
            yield f'{path.name} raises key{key}, the table lacks it'
    if stock:
        for key in sorted(known - raised):
            yield f'key{key} is in the table, no module raises it'


def dialog_rows(dialogs):
    """number -> (code, sentence, class, buttons) out of the text of the screen's list."""
    lines = ([cell.strip() for cell in line.strip('|').split('|')] for line in dialogs.splitlines())
    return {int(cells[0]): tuple(cells[1:]) for cells in lines if len(cells) == 5 and cells[0].isdigit()}


def check_sentences(rows, dialogs):
    """Every row that says something else than the screen."""
    known = dialog_rows(dialogs)
    for row in rows:
        number = row['number']
        said = known.get(number, (f'{number:04d}', UNKNOWN))[:2]
        if (row['screen'], row['says']) != said:
            yield f'{number}: the screen shows {said}'


def check_buttons(table, dialogs):
    """Every number whose advice is to press Retry although its dialog has OK alone."""
    known = dialog_rows(dialogs)
    for row in (full(row, table) for row in [*table['keys'], *table['printer']]):
        if re.search('[Pp]ress Retry', row.get('do', '')) and 'Retry' not in known.get(number_of(row), ('OK',))[-1]:
            yield f'{number_of(row)}: the screen has no Retry there'


def check_printer(rows, dialogs):
    """Every complaint about the numbers of the printer's own programs."""
    yield from check_sentences(rows, dialogs)
    for row in rows:
        number = row['number']
        if row['at'].startswith('closed:'):
            continue
        source = ROOT / row['at']
        if not source.is_file() or not re.search(rf'\b{number}\b', source.read_text('utf-8')):
            yield f'{number}: {row["at"]} does not hold it'


def number_of(row):
    return row['number'] if 'number' in row else row['key'] + 2000


def screen_numbers(shown):
    """The numbers that the screen shows in the place of a key's own."""
    return shown if isinstance(shown, list) else [shown] if isinstance(shown, int) else []


def full(row, table):
    """A row with what its group says for all of its numbers."""
    group = next((group for group in table['groups'] if group['name'] == row.get('group')), {})
    return {name: group[name] for name in [*LINES, 'sure'] if name in group} | row


def page(table):
    """The text of docs/errors.md: a heading for each number, so that a link or a search lands on it."""
    never = {number for group in table['never'] for number in never_numbers(group)}
    rows = [full(row, table) for row in [*table['keys'], *table['printer']] if number_of(row) not in never]
    names = [*(group['name'] for group in table['groups']), PRINTER, MESSAGES, CHECK, WIFI, NEVER]
    out = [INTRO, STOPPED, index(rows), BUTTONS, LOG, '## All errors by part\n\n', *(f'- [{name}](#{anchor(name)})\n' for name in names)]
    behind = collections.defaultdict(list)
    for row in rows:
        for number in screen_numbers(row.get('shown')):
            behind[number].append(row)
    for group in table['groups']:
        out.append(f'\n## {group["name"]}\n')
        out += [f'\n{text}\n' for text in (group['intro'], LINKS.get(group['name'])) if text]
        out += [entry(row, behind) for row in sorted(rows, key=number_of) if row.get('group') == group['name']]
    out.append(f'\n## {PRINTER}\n\n{PRINTER_INTRO}')
    out += [entry(row, behind) for row in rows if 'group' not in row]
    out.append(f'\n## {MESSAGES}\n\n{MESSAGES_INTRO}')
    out += [messages_part(group) for group in table['messages']]
    out.append(f'\n## {CHECK}\n{CHECKS}\n## {WIFI}\n{WIFI_RESULTS}')
    out.append(f'\n## {NEVER}\n\n{NEVER_INTRO}')
    known = {number_of(row): row for row in [*table['keys'], *table['printer']]}
    out += [never_part(group, known) for group in table['never']]
    return ''.join([*out, OUTRO])


def index(rows):
    """Links to all numbers in their order, a paragraph for each hundred; last the keys that the screen does not show."""
    hundreds, log = collections.defaultdict(list), []
    for row in sorted(rows, key=number_of):
        number = number_of(row)
        if not screen_numbers(row.get('shown')) and 'shown' in row:
            log.append(f'[key{row["key"]}](#{number})')
        elif 'shown' not in row:
            hundreds[number // 100].append(f'[{row["screen"]}](#{number})')
    return ''.join(' · '.join(links) + '\n\n' for links in [*hundreds.values()]) + LOG_ONLY + ' · '.join(log) + '\n\n'


def entry(row, behind):
    """One number: its heading, and a line for each thing there is to say; behind is shown number -> the rows shown as it."""
    number, shown = number_of(row), row.get('shown')
    if shown:
        *others, last = map(str, screen_numbers(shown) or [SILENT.get(shown)])
        name = f'key{row["key"]}, ' + ('on the screen ' if screen_numbers(shown) else '') + (', '.join(others) + ' or ' if others else '') + last
    else:
        name = row['screen'] + (f' "{row["says"]}"' if row.get('says', UNKNOWN) != UNKNOWN else '')
    said = {title: row[field] for field, title in LINES.items() if row.get(field, '-') != '-'}
    said['What happened'] = ' **Or:** '.join(said.pop(title) for title in ('What happened', 'Or') if title in said)
    said['What happened'] = re.sub(r'^(?:Warning b|B)it \d+: (.)', lambda first: first[1].upper(), said['What happened'])
    if number in behind:
        others = ', '.join(f'[key{other["key"]}](#{number_of(other)})' for other in behind[number])
        said['What happened'] += f' The screen shows it for {others} too.' if 'key' in row else f' In `klippy.log` it can be {others}.'
    lines = ''.join(f'- **{title}:**{(in_steps if title == LINES["do"] else by_case)(said[title])}\n' for title in LINES.values() if title in said)
    return f'\n### <a name="{number}"></a>{in_text(name)}\n\n{lines}'


def by_case(text):
    """A text with a line of its own for each case it begins with a bold word and a colon."""
    return CASE.sub(r'\n  - \1', ' ' + in_text(text))


def in_steps(text):
    """An advice of three sentences and more as numbered steps."""
    steps = NEXT.sub(lambda between: '\n' + (between[1] or '').upper(), text).split('\n')
    if CASE.search(text) or len(steps) < 3:
        return by_case(text)
    return ''.join(f'\n  {number}. {in_text(step)}' for number, step in enumerate(steps, 1))


def anchor(name):
    """The place of a heading, as GitHub makes it."""
    return re.sub(r'[^\w\- ]', '', name.lower()).replace(' ', '-')


def dead_links(text):
    """The links inside a page that lead to no heading and no name in it."""
    places = {*re.findall(r'<a name="([\w-]+)">', text), *(anchor(name) for name in re.findall(r'^#+ (.+)$', text, re.MULTILINE))}
    return sorted(set(re.findall(r'\]\(#([^)]+)\)', text)) - places)


def in_text(text):
    return text.replace('<', '&lt;')


def in_table(cell):
    return in_text(cell).replace('|', '\\|')


def messages_part(group):
    """The messages of one group, those with the same cause in one row."""
    rows = ''.join(f'| {"<br>".join(map(readable, row["texts"]))} | {in_table(row["cause"])} | {in_table(row.get("do", ""))} |\n' for row in group['rows'])
    return (f'\n### {group["name"]}\n\n{group["intro"]} **Unless the table says otherwise:** {group["do"]}\n\n'
            f'| Message | What happened | What to do |\n|---|---|---|\n{rows}')


def readable(text):
    """A message with .. in the place of each value."""
    return f'`{re.sub(r"(?:0x)?%[-.0-9]*[a-z]", "..", text).replace("`", "")}`'


def never_numbers(group):
    return [*group.get('numbers', ()), *(key + 2000 for key in group.get('keys', ()))]


def never_part(group, known):
    """The numbers of one group, those with the same sentence in one row; without a sentence in one line."""
    same = collections.defaultdict(list)
    for row in sorted(group.get('rows') or [{'says': UNKNOWN} | known[number] | {'number': number, 'screen': ''} for number in never_numbers(group)], key=number_of):
        said = row['says'] != UNKNOWN
        code = row['screen'] if said else ''  # one sentence of several keys goes without their letters
        same[said, code, row['says']].append(str(row['number']))
    rows = [f'| {", ".join(numbers)} | {f"**{code}** " if code else ""}"{in_table(says)}" |\n' for (said, code, says), numbers in same.items() if said]
    out = f'\n{group["why"]}'
    if rows:
        out += '\n\n| Number | On the screen |\n|---|---|\n' + ''.join(rows)
    if bare := same.get((False, '', UNKNOWN)):
        out += f'\n{", ".join(bare)}: no sentence.\n' if rows else f' {", ".join(bare)}.\n'
    return out


def main():
    table = json.loads(TABLE.read_text('utf-8'))
    text = page(table)
    if sys.argv[1:] == ['--write']:
        PAGE.write_text(text, 'utf-8')
        print(f'wrote {PAGE.relative_to(ROOT)}')
        return
    complaints, skipped = check_rows(table)
    complaints += [*check_words(table), *check_shown(table), *check_complete(table)]
    complaints += [f'docs/errors.md: a link to #{place}, which is not there' for place in dead_links(text)]
    dialogs = DIALOGS.read_text('utf-8')
    complaints += [*check_printer(table['printer'], dialogs), *check_buttons(table, dialogs)]
    complaints += check_sentences([row for group in table['never'] for row in group.get('rows', ())], dialogs)
    if not PAGE.is_file() or PAGE.read_text('utf-8') != text:
        complaints.append('docs/errors.md is not what the table gives: run this test with --write')
    for complaint in complaints:
        print('FAIL', complaint)
    if skipped:
        print(f'skipped: {skipped} lines of stock files, {KLIPPY} is not there')
    print(f'{len(table["keys"])} keys and {len(table["printer"])} other numbers checked, {len(complaints)} complaints')
    sys.exit(bool(complaints))


if __name__ == '__main__':
    main()
