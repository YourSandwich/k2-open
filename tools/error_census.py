"""Find every error code of the printer in the sources and in Creality's image, and hold each against the pages that explain it.

usage: python3 -I tools/error_census.py [--list]     --list prints each code of the three lists below, else only the counts

The codes: the numbers on the screen (Klipper's keys and master-server's own), Klipper's messages without a number, the texts with
which the main and the nozzle board stop, the result byte of a CFS box and of a CFS Pro, the state byte of the belt board and the tag
reader, the fault bits of a motor board, the class (`errcode`) that the page in the local network gets beside the number, the checks of
the self-check, the results of joining a Wi-Fi network, and what an update reports. For each kind:
  no page       raised, and no page says what it is
  nobody        a page or Creality's own table has it, and nothing found here raises it; docs/errors.md has a list of these numbers,
                and for a kind with a list a code that is missing in it, or wrongly there, is an error
  two texts     raised with texts that differ
A call that hands on a number or a text from elsewhere has to stand in HANDED_ON or TEXT_FROM, so that a new way to raise one is not missed.
Of Klipper's messages those in modules that the K2 Plus's configuration loads are counted.
Creality's files are read from K2_ROOTFS (default ~/k2-firmware/1.1.8.0/rootfs). A kind whose source is not in this repository is not counted,
and the last line says so; of master-server's own numbers those count then that docs/error_keys.json has.
Exit 0: no code without a page and the list is right; 1: not so, or a source that reads differently than expected; 2: no image.
"""
import ast
import json
import os
import re
import sys
import warnings
import zlib
from collections import defaultdict
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent
ROOTFS = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
KLIPPY = ROOTFS / 'usr/share/klipper/klippy'
MASTER = ROOT / 'programs/master_server'
BOARDS = 'mcu0_140', 'noz0_130'  # those of a K2 Plus as sold; the older main board is in the image too
HELPER = 'usr/bin/klipper_mcu'  # the same firmware as a process on the printer's computer
NOT_ERRORS = {609, 701}  # a sample record in load_ai.py, a record for Creality's cloud in tool.py
KEY = re.compile(r'\bkey(\d{1,4})\b')
MESSAGE = re.compile(r'''"code"\s*:\s*"key(\d{1,4})"\s*,\s*\\?"msg"\s*:\s*"((?:[^"\\]|\\.)*)"''')
SET_FAULT = re.compile(r'\bAppPrintSetFault\(\s*([^,]+?)\s*,\s*("(?:[^"\\]|\\.)*"|[^,]+?)\s*,')
FAN_FAULT = re.compile(r'\bhandleFanStatus\(&\w+, \d+, (\d+), ("[^"]*")')
FILLED_IN = re.compile(r'\bkey = (\d+)\b')  # in a file that has a message with "key%s"
OLDER = 'prtouch_v1_wrapper', 'prtouch_v2_wrapper'  # Creality's closed modules for the probes of older printers
HANDED_ON = {'int code': 'the function itself', 'code': 'handleFanStatus', 'print->popup_fault_code': 'shown again after a filter',
             'w': 'the clearing of a fault', 'fault.code': "Klipper's key + 2000"}
CONFIG = ROOTFS / 'usr/share/klipper/config/F008_CR0CN240319C13/printer.cfg'
SHOWN_BY = 'invoke_shutdown', 'invoke_async_shutdown', '_set_state', '_respond_error', 'respond_error'
KLIPPER_PAGES = 'https://github.com/Klipper3d/klipper/blob/master/docs/'
# Put together out of a list; and Python's own words for what klippy.py looks for.
BUILT = {'klippy.py': {'MCU Protocol error': 'MCU Protocol error', 'File contains parsing errors:': "Source contains parsing errors: '%s'"}}
TEXT_FROM = {'%s': 'a stopped homing move', 'str(e)': 'the error that was caught',
             'json.dumps(tmp_state)': 'the same with its number', 'self._build_protocol_error_message(e)': 'BUILT',
             'self.printer.get_state_message()[0]': 'the state', 'msg.rstrip()': 'the state', 'msg': 'the argument', 'val': 'a key of a dict',
             'self.enum_name': 'caught by mcu.py', 'self.warn_prefix': 'the argument', 'str(err_code)': 'a dict with a number',
             'self.check_move_out_of_range(newpos)': 'a text with a number'}


class Census(NamedTuple):
    """One kind of code: where each is raised, with which texts, where it only has a text, and what the pages explain."""

    kind: str
    raised: dict  # code -> places
    texts: dict  # code -> set of texts it is raised with
    named: dict  # code -> where it has a text or a rule
    explained: set
    page: str
    never: set | None = None  # the page's list of codes that nobody raises


class SourceError(Exception):
    """A source does not read as this file expects."""


class NoSourceError(Exception):
    """A program or a firmware whose source is not in this repository."""


def source(name):
    """A path below programs/NAME or firmware/NAME."""
    if not ROOT.joinpath(*Path(name).parts[:2]).is_dir():
        raise NoSourceError('/'.join(Path(name).parts[:2]))
    return ROOT / name


def read(path):
    try:
        return path.read_text('utf-8', 'replace')
    except OSError as error:
        raise SourceError(f'{path}: {error.strerror}') from error


def place(path, text, at):
    root = ROOT if path.is_relative_to(ROOT) else ROOTFS
    return f'{path.relative_to(root)}:{text.count(chr(10), 0, at) + 1}'


def without_comments(text):
    """A Python file with its comment lines emptied, the lines kept."""
    return '\n'.join('' if line.lstrip().startswith('#') else line for line in text.split('\n'))


def klipper_keys(raised, texts):
    for path in [*sorted((ROOT / 'klipper/modules').glob('*.py')), *sorted(KLIPPY.rglob('*.py'))]:
        text = without_comments(read(path))
        for match in KEY.finditer(text):
            if int(match[1]) not in NOT_ERRORS:
                raised[int(match[1]) + 2000].append(place(path, text, match.start()))
        for match in FILLED_IN.finditer(text) if '"key%s"' in text else ():
            raised[int(match[1]) + 2000].append(place(path, text, match.start()))
        for match in MESSAGE.finditer(text):
            if int(match[1]) not in NOT_ERRORS:
                texts[int(match[1]) + 2000].add(' '.join(match[2].split()))


def master_faults(raised, texts):
    """master-server's own numbers."""
    for path in sorted(MASTER.rglob('*.c')):
        text = read(path)
        calls = [*SET_FAULT.finditer(text), *FAN_FAULT.finditer(text)]
        for match in calls:
            if not re.fullmatch(r'0x[0-9a-fA-F]+|\d+', match[1]):
                if match[1] not in HANDED_ON:
                    raise SourceError(f'{place(path, text, match.start())}: a number from {match[1]!r}, which HANDED_ON does not name')
                continue
            if code := int(match[1], 0):
                raised[code].append(place(path, text, match.start()))
                if match[2].startswith('"') and match[2] != '""':
                    texts[code].add(match[2].strip('"'))


def screen():
    raised, texts, named = defaultdict(list), defaultdict(set), defaultdict(list)
    klipper_keys(raised, texts)
    master_faults(raised, texts)
    for line in read(ROOT / 'notes/protocol/display_server/dialogs.md').splitlines():
        if match := re.match(r'\|\s*(\d{1,4})\s*\|', line):
            named[int(match[1])].append('a text on the screen')
    for module in OLDER:
        for key in set(re.findall(rb'\bkey(\d{1,4})\b', (KLIPPY / f'extras/{module}.cpython-39.so').read_bytes())):
            named[int(key) + 2000].append(f'in {module}, for older printers')
    for row in json.loads(read(ROOTFS / 'etc/sysConfig/defData/error_code_map.json'))['code_to_error']:
        if 'fault_code' in row:
            named[row['fault_code']].append(f"class {row['error']} in error_code_map.json")
    table = json.loads(read(ROOT / 'docs/error_keys.json'))
    for row in table['printer']:
        if row['at'].startswith('closed:'):
            raised[row['number']].append(row['at'])
    explained = {row['key'] + 2000 for row in table['keys']} | {row['number'] for row in table['printer']}
    for row in table['keys']:
        shown = row.get('shown')  # tools/error_keys_page.py holds it against the source
        for number in shown if isinstance(shown, list) else [shown] if isinstance(shown, int) else []:
            raised[number].append(f"in the place of key{row['key']}")
    never = {row['number'] for group in table['never'] for row in group.get('rows', ())}
    return Census('number on the screen', raised, texts, named, explained, 'docs/errors.md', never)


def loaded_modules():
    """The Python files that Klipper loads for the configuration: a module for each section, and what these load and import."""
    def find(name):
        for folder in ROOT / 'klipper/modules', KLIPPY / 'extras', KLIPPY / 'kinematics', KLIPPY:
            if (folder / f'{name}.py').is_file():
                return folder / f'{name}.py'
        return None

    files, found = [CONFIG], {}
    names = ['klippy', 'gcode', 'configfile', 'pins', 'mcu', 'toolhead', 'webhooks']
    for path in files:
        text = read(path)
        files += [file for pattern in re.findall(r'^\[include (.+?)\]', text, re.MULTILINE) for file in sorted(path.parent.glob(pattern)) if file not in files]
        names += re.findall(r'^\[(\w+)', text, re.MULTILINE) + re.findall(r'^kinematics:\s*(\w+)', text, re.MULTILINE)
    for name in names:
        if name in found or not (path := find(name)):
            continue
        found[name] = path
        text = without_comments(read(path))
        names += re.findall(r'''load_object\(\s*\w+\s*,\s*['"](\w+)''', text)
        for imported in re.findall(r'^\s*(?:from\s+[\w.]+\s+)?import\s+([\w, .]+)', text, re.MULTILINE):
            names += re.findall(r'\w+', imported)
        names += re.findall(r'^\s*from\s+[\w.]*?(\w+)\s+import', text, re.MULTILINE)
    return sorted(found.values())


def texts_of(node, names):
    """The texts an expression can give, %s in the place of a value, and <expression> for a text from elsewhere."""
    match node:
        case ast.Constant(value=str(text)):
            return {text}
        case ast.Constant(value=None):
            return set()
        case ast.JoinedStr(values=parts):
            return {''.join(part.value if isinstance(part, ast.Constant) else '%s' for part in parts)}
        case (ast.BinOp(left=text, op=ast.Mod()) | ast.Call(func=ast.Attribute(value=text, attr='format'))
              | ast.Call(func=ast.Name(id='str'), args=[ast.Constant() as text])):
            return texts_of(text, names)
        case ast.BinOp(left=left, op=ast.Add(), right=right):
            return {a + b for a in texts_of(left, names) for b in texts_of(right, names)}
        case ast.IfExp(body=body, orelse=other):
            return texts_of(body, names) | texts_of(other, names)
        case ast.Name(id=name) if name in names:
            others = {other: values for other, values in names.items() if other != name}
            return {text for value in names[name] for text in texts_of(value, others)}
    return {f'<{ast.unparse(node)}>'}


def assigned(tree, known):
    """name -> the expressions it gets; a text that is added to goes with each of its additions."""
    names = defaultdict(list, {name: list(values) for name, values in known.items()})
    added = defaultdict(list)
    for node in ast.walk(tree):
        match node:
            case ast.Assign(targets=[ast.Name(id=name)], value=value):
                names[name].append(value)
            case ast.AugAssign(target=ast.Name(id=name), op=ast.Add(), value=value):
                added[name].append(value)
    for name, values in added.items():
        names[name] = [ast.BinOp(old, ast.Add(), value) for old in names[name] for value in values] or values
    return names


def messages():
    """Klipper's messages without a number: the first line of each text that is raised, shown, or stops it."""
    raised = defaultdict(list)
    warnings.filterwarnings('ignore', category=SyntaxWarning)  # escapes in Creality's files that a newer Python does not like
    for path in loaded_modules():
        tree, seen = ast.parse(read(path)), set()
        for looked_for, text in BUILT.get(path.name, {}).items():
            if f'"{looked_for}"' in read(path):
                raised[text].append(path.name)
        known = assigned(ast.Module([node for node in tree.body if isinstance(node, ast.Assign)], []), {})
        functions = [node for node in ast.walk(tree) if isinstance(node, ast.FunctionDef)]
        for function in sorted(functions, key=lambda node: -node.lineno):  # an inner function before the one around it
            names = assigned(function, known)
            for node in ast.walk(function):
                match node:
                    case ast.Raise(exc=ast.Call(func=ast.Attribute(attr=name) | ast.Name(id=name), args=[text, *_])) if re.search('rror|Exception', name):
                        pass
                    case ast.Call(func=ast.Attribute(attr=name), args=[text, *_]) if name in SHOWN_BY:
                        pass
                    case _:
                        continue
                if (node.lineno, name) in seen:
                    continue
                seen.add((node.lineno, name))
                for full in texts_of(text, names):
                    if re.search(r'\bkey(\d|%s)|"code"', full) or full == 'Printer is ready':
                        continue
                    line = (full.strip().splitlines() or [''])[0].strip().replace('refer to docs/', f'refer to {KLIPPER_PAGES}')
                    if line == '%s' or line.startswith('<'):
                        if line.removeprefix('<').partition('>')[0] not in TEXT_FROM:
                            raise SourceError(f'{path.name}:{node.lineno}: a message from {line!r}, which TEXT_FROM does not name')
                        continue
                    raised[line].append(f'{path.name}:{node.lineno}')
    table = json.loads(read(ROOT / 'docs/error_keys.json'))
    explained = {text for group in table['messages'] if not group.get('board') for row in group['rows'] for text in row['texts']}
    return Census('message of Klipper without a number', raised, {}, {}, explained, 'docs/errors.md, Messages without a number', set())


def dictionary_texts(image):
    """The texts in the dictionary that a board sends to Klipper; it is packed in its image."""
    try:
        data = image.read_bytes()
    except OSError as error:
        raise SourceError(f'{image}: {error.strerror}') from error
    for match in re.finditer(b'\x78[\xda\x9c\x01]', data):
        try:
            unpacked = zlib.decompressobj().decompress(data[match.start():], 1 << 20)
        except zlib.error:
            continue
        if unpacked.startswith(b'{') and b'"static_string_id"' in unpacked:
            return json.loads(unpacked)['enumerations']['static_string_id']
    raise SourceError(f'{image.name}: no dictionary in it')


def stop_texts():
    raised = defaultdict(list)
    for board in BOARDS:
        for image in sorted((ROOTFS / 'usr/share/klipper/fw/F008').glob(f'{board}_*.bin')):
            for text in dictionary_texts(image):
                raised[text].append(board)
    for text in dictionary_texts(ROOTFS / HELPER):
        if 'i2c' in text.lower():  # nothing but the memory chip hangs on it
            raised[text].append(HELPER)
    # a page explains a text when it quotes it, or quotes the beginning that Klipper looks for
    table = json.loads(read(ROOT / 'docs/error_keys.json'))
    quoted = [part for row in table['keys'] for part in re.findall(r'"([^"]{8,})"', row['cause'])]
    explained = {text for text in raised if any(text.startswith(part) or text.endswith(part) for part in quoted)}
    explained |= {text for group in table['messages'] if group.get('board') for row in group['rows'] for text in row['texts']}
    return Census('text of a stopped board', raised, {}, {}, explained, 'docs/errors.md, A board stops', set())


def enumerators(path, *names):
    """The names of an enum or a #define that begin with one of names, and their values, counted on as C does."""
    found, value = {}, -1
    text = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', read(path), flags=re.DOTALL)
    for match in re.finditer(r'#define\s+(\w+)\s+(0x[0-9A-Fa-f]+|\d+)|enum\s*\w*\s*\{([^}]*)\}', text):
        if match[1]:
            found[match[1]] = int(match[2], 0)
            continue
        value = -1
        for entry in match[3].split(','):
            name, _, given = (part.strip() for part in entry.partition('='))
            if name:
                try:
                    value = int(given, 0) if given else value + 1
                except ValueError:  # an expression of other names, none of those asked for
                    value += 1
                found[name] = value
    return {name: value for name, value in found.items() if name.startswith(names)}


def box_results(kind, sources, literal=None):
    raised = defaultdict(list)
    for folder, names in sources:
        code = ' '.join(read(path) for path in sorted(source(folder.split('/include')[0]).rglob('*.c')))
        for path in sorted(source(folder).rglob('*.[ch]')):
            for name, value in enumerators(path, *names).items():
                used = len(re.findall(rf'(?<!case )\b{name}\b', code)) > (path.suffix == '.c')  # a lamp's `case` sends nothing
                if value and used:
                    raised[value].append(f'{path.relative_to(ROOT)}: {name}')
            if literal:
                text = read(path)
                for match in literal.finditer(text):
                    if value := int(match[1], 0):
                        raised[value].append(place(path, text, match.start()))
    if not raised:
        raise SourceError(f'no result of the {kind} found')
    host = read(ROOT / 'klipper/modules/box_wrapper.py')
    known = ast.literal_eval(re.search(r'^state = (\{.*?\})', host, re.MULTILINE | re.DOTALL)[1])
    named = {value: [f'{name} in box_wrapper.py'] for name, value in known.items() if value}
    page = read(ROOT / 'docs/cfs/protocol.md').partition('## Result codes')[2].partition('\n## ')[0]
    rows = [re.findall(r'`([0-9A-F]{2})`', line.split('|')[1]) for line in page.splitlines() if line.startswith('| `')]
    explained = {int(code, 16) for row in rows for code in row}
    return Census(f'result byte of the {kind}', raised, {}, named, explained, 'docs/cfs/protocol.md, Result codes')


def motor_bits():
    """A fault counts when the board runs its check, and when the mask of one of the two boards lets it through."""
    raised, named = defaultdict(list), {}
    sources = {path: read(path) for path in sorted((ROOT / 'firmware/motor/src').glob('*.c'))}
    checks_run = {number for text in sources.values() for number in re.findall(r'\bself->protect_check\(self, (\d+)\)', text)}
    masks = [int(mask, 16) for text in sources.values() for mask in re.findall(r'\bprotect\.mask_14 = (0x[0-9a-f]+);', text)]
    for path, text in sources.items():
        for block in re.finditer(r'\n    case (\d+)(?: \.\.\. \d+)?:(.*?)(?=\n    case |\n    \}\n)', text, re.DOTALL) if 'protect_fault(' in text else ():
            for match in re.finditer(r'\b(?:protect_fault\(self,|alarm_raw \|=) (0x[0-9a-f]+)', block[2]):
                bit = int(match[1], 16)
                if block[1] in checks_run and any(bit & mask for mask in masks):
                    raised[bit.bit_length() - 1].append(place(path, text, block.start(2) + match.start()))
        for match in re.finditer(r'\berr_raw \|= (\d+);', text):
            raised[f'warning {int(match[1]).bit_length() - 1}'].append(place(path, text, match.start()))
    host = read(ROOT / 'klipper/modules/motor_control_wrapper.py')
    for table, rows in re.findall(r'^(motor_(?:error|warning)_dict) = \{(.*?)^\}', host, re.MULTILINE | re.DOTALL):
        for bit, key, name in re.findall(r"'(\d+)': \['key(\d+)', '(\w+)'", rows):
            named[int(bit) if 'error' in table else f'warning {bit}'] = [f'key{key} {name}']
    if not raised or not named:
        raise SourceError('no fault bit of the motor board found')
    rows = {row['key']: row for row in json.loads(read(ROOT / 'docs/error_keys.json'))['keys']}
    bits = {bit: rows.get(int(KEY.search(text)[1])) for bit, (text,) in named.items()}
    explained = {bit for bit, row in bits.items() if row}
    never = {bit for bit in explained if 'Cannot come from a board' in bits[bit]['cause']}
    return Census('fault bit of a motor board', raised, {}, named, explained, 'docs/errors.md, Motors', never)


def classes():
    table = json.loads(read(ROOTFS / 'etc/sysConfig/defData/error_code_map.json'))
    raised = defaultdict(list)
    for row in table['code_to_error']:
        if 'fault_code' in row:
            raised[row['error']].append(str(row['fault_code']))
    raised[table['unknown_error']].append('every number that is not in the table')
    page = read(ROOT / 'docs/lan.md').partition('## errcode')[2].partition('\n## ')[0]
    explained = {int(code) for code in re.findall(r'^\| (\d+) \|', page, re.MULTILINE)}
    return Census('errcode of the page in the local network', raised, {}, {}, explained, 'docs/lan.md, errcode')


def cfs():
    return box_results('CFS', [('firmware/cfs/include', ('ERR_',)), ('firmware/cfs/src/app_l3up', ('STATUS_', 'HUB_REPLY_UNKNOWN_OP', 'HUB_REPLY_STATE', 'ERROR_NO_MOVE',
                                                                                                'ERROR_NOT_FULL', 'BACK_TIMEOUT', 'SLOT_WAIT_PENDING'))])


def cfs_pro():
    return box_results('CFS Pro', [('firmware/cfs_pro', ('MOTOR_BAD', 'MOTOR_NOT_AT', 'MOTOR_HUB', 'MOTOR_NO_F', 'MOTOR_BLOCKED', 'MOTOR_TIMEOUT', 'MOTOR_STALLED',
                                                         'MOTOR_BUFFER_T', 'MOTOR_BACK_T', 'MOTOR_BACK_S', 'MOTOR_BACK_B', 'TAG_MOVED', 'WRONG_VALUE', 'BOX_BUSY',
                                                         'FEED_FAILED', 'HAS_FAULTS', 'PRELOAD_TIMEOUT'))], re.compile(r'\bbox_error_set\(.*?, (\d+)\);'))


def censuses():
    """Every kind that can be counted here, and the folders that are missing for the others."""
    found, absent = [], []
    for kind in (screen, messages, stop_texts, cfs, cfs_pro, states, motor_bits, classes, checks, wifi, update_on_screen, update_in_app, update_words, update_answers,
                 update_results):
        try:
            found.append(kind())
        except NoSourceError as error:
            absent.append(str(error))
    return found, sorted(set(absent))


def first_cells(page, heading):
    """The first cell of each line of the table under a heading, without backticks."""
    rows = read(ROOT / page).partition(f'# {heading}\n')[2].partition('\n#')[0].partition('\n|---')[2]
    return {line.split('|')[1].strip().strip('`') for line in rows.splitlines() if line.startswith('| ')}


def listed(kind, raised, page, heading, named=()):
    """A kind whose table has exactly the codes that are raised, and those that only have a text."""
    if not raised:
        raise SourceError(f'no {kind} found')
    rows = first_cells(page, heading)
    named = {code: ['a text on the screen'] for code in named if code not in raised}
    return Census(kind, raised, {}, named, rows & set(raised), f'{page}, {heading}', rows - set(raised))


def states():
    """The state bytes of the two boards that have no list of results."""
    raised = defaultdict(list)
    for board, folder, sent in ('belt board', 'belt', r'Proto_Hdr\.state = (\w+);'), ('tag reader', 'rfid', r'reply_send\([^,()]+, (\w+),'):
        found = [(path, match) for path in sorted((ROOT / 'firmware' / folder).rglob('*.c')) for match in re.finditer(sent, read(path))]
        if not found:
            raise SourceError(f'no state byte of the {board} found')
        for path, match in found:
            raised[f'{board} {int(match[1], 0):02X}'].append(place(path, read(path), match.start()))
    rows = re.findall(r'^\| ([a-z ]+) \| `([0-9A-F]{2})` \|', read(ROOT / 'docs/rs485.md'), re.MULTILINE)
    return Census('state byte of the belt board and the tag reader', raised, {}, {}, {' '.join(row) for row in rows}, 'docs/rs485.md, State', set())


def checks():
    """The lines of the screen's self-check, by the number that its log has."""
    header = 'programs/display_server/include/ui_Screen_SelftestAll.h'
    raised = {str(value): [f'{header}: {name}'] for name, value in enumerators(source(header), 'CHECK_').items() if name != 'CHECK_END'}
    return listed('line of the self-check', raised, 'docs/errors.md', 'Self-check')


def wifi():
    """What the screen hears after an order to join a network."""
    server = 'programs/services/wifi-server/Message/wifiServerWpa_T113.c'
    text = read(source(server))
    raised = {str(value): [f'{server}: {name}'] for name, value in enumerators(ROOT / server, 'CONNECT_').items() if f'ConnectReply({name})' in text}
    screen_part = read(source('programs/display_server/custom/commu_thread.c')).partition('case UI_SET_WIFI_OPERATE:')[2].partition('case UI_')[0]
    return listed('result of joining a Wi-Fi network', raised, 'docs/errors.md', 'Joining a Wi-Fi network', re.findall(r"\*text == '(\d)'", screen_part))


UPDATES, UPGRADE, BOARD_TOOL = 'docs/updates.md', 'programs/app_server/Function/upgrade.cpp', 'programs/mcu_util_485/mcu_util_485.c'


def update_on_screen():
    sent = {str(value): [f'{UPGRADE}: {name}'] for name, value in enumerators(source(UPGRADE), 'UPGRADE_').items() if value}
    screen_part = read(source('programs/display_server/k1_horizontal_ui/ui_Screen_Updateversion.c')).partition('\nvoid UpdateversionShowProgress')[2].partition('\n}\n')[0]
    shown = {str(int(case) + 1) for case in re.findall(r'\bcase (\d+):', screen_part)}  # the screen counts from 0
    return listed('state of an update', sent, UPDATES, 'On the screen', shown)


def update_in_app():
    app = {value: [UPGRADE] for value in re.findall(r'\bvalue = (\d+);', read(source(UPGRADE)))}
    return listed('state of an update for the app', app, UPDATES, 'In the app')


def update_words():
    """What an update writes into its files about each board."""
    tool = read(source(BOARD_TOOL))
    words = {word.lower(): ['mcu_util_485.c'] for word in re.findall(r'dev->status = STATUS_(\w+);', tool)}
    known = re.findall(r'"(\w+)"', tool.partition('status_names[] = {')[2].partition('}')[0])
    return listed('word for a board in an update', words, UPDATES, 'For each board', known)


def update_answers():
    answers = {code.upper(): ['mcu_util_485.c'] for code in re.findall(r'case 0x(\w\w): return "', read(source(BOARD_TOOL)))}
    return listed('answer of a bootloader', answers, UPDATES, 'Answers of a board')


def update_results():
    results = {value: ['etc/init.d/mcu_update'] for value in re.findall(r'^RET_\w+=(\d+)', read(ROOTFS / 'etc/init.d/mcu_update'), re.MULTILINE)}
    return listed('result of the update tool', results, UPDATES, '`ret=` in the log')


def show(code):
    return f'{code:02X}' if isinstance(code, int) and code < 256 else str(code)


def main():
    if not KLIPPY.is_dir():
        print(f'no image in {ROOTFS}', file=sys.stderr)
        return 2
    missing = 0
    try:
        found, absent = censuses()
    except (SourceError, KeyError, ValueError, TypeError) as error:
        print(f'error_census: {error}', file=sys.stderr)
        return 1
    for census in found:
        spell = show if census.kind.startswith('result byte') else str
        no_page = sorted(set(census.raised) - census.explained, key=str)
        nobody = sorted((set(census.named) | census.explained) - set(census.raised), key=str)
        two = sorted(code for code, texts in census.texts.items() if len(texts) > 1)
        wrong = [] if census.never is None else sorted(census.never.symmetric_difference(nobody), key=str)
        missing += len(no_page) + len(wrong)
        print(f'{census.kind}: {len(census.raised)} raised, {len(no_page)} without a page, {len(nobody)} that nobody raises, '
              f'{len(two)} with two texts ({census.page})')
        for code in wrong:
            print(f'  {code}: ' + ('raised, and in the list of those that nobody raises' if code in census.raised else
                                   'raised by nobody, and not in the list' if code in nobody else 'in the list, and no source names it'))
        if '--list' in sys.argv[1:]:
            for code in no_page:
                print(f'  no page\t{spell(code)}\t{"; ".join(sorted(census.texts.get(code, ())))}\t{", ".join(census.raised[code][:3])}')
            for code in nobody:
                print(f'  nobody\t{spell(code)}\t{", ".join(census.named.get(code, ["on the page"]))}')
            for code in two:
                print(f'  two texts\t{spell(code)}\t{" | ".join(sorted(census.texts[code]))}')
    if absent:
        print(f'not counted, because their source is not in this repository: {", ".join(absent)}')
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
