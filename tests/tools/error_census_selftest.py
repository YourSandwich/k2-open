"""Self-test of tools/error_census.py: each way to raise a code is found by a code that only this way raises, a page that lacks one is
named, a number from an unknown place is refused, and what has no source here is named and passed over. Needs Creality's image, as the
census does.

usage: python3 -I tests/tools/error_census_selftest.py
"""
import contextlib
import io
import json
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import error_census as census

failed = 0


def check(name, good, seen=''):
    global failed
    failed += not good
    print(f'{"ok  " if good else "FAIL"} {name}{"" if good else f": {seen}"}')


counted, absent = census.censuses()
kinds = {found.kind: found for found in counted}
absent_here = {'firmware/cfs_pro', 'programs/display_server', 'programs/services', 'programs/app_server', 'programs/mcu_util_485'}
check('what is not counted has no folder', absent == sorted(name for name in absent_here if not (ROOT / name).is_dir()), absent)
screen, message, stop, cfs, pro, state, motor, page, line, joined, shown, app, word, answer, result = (kinds.get(kind) for kind in (
    'number on the screen', 'message of Klipper without a number', 'text of a stopped board', 'result byte of the CFS', 'result byte of the CFS Pro',
    'state byte of the belt board and the tag reader', 'fault bit of a motor board', 'errcode of the page in the local network', 'line of the self-check',
    'result of joining a Wi-Fi network', 'state of an update', 'state of an update for the app', 'word for a board in an update', 'answer of a bootloader',
    'result of the update tool'))
for name, found, code in (
        ("a key of Creality's open Python", screen, 2090), ('a key of a module written here', screen, 2831), ('a key filled in at run time', screen, 2344),
        ("master-server's own number", screen, 503), ('one written in hexadecimal', screen, 126), ("a fan's number, handed on", screen, 502),
        ('a number put in the place of another', screen, 2536), ('a text of the main board', stop, 'mcu0 ADC out of range'),
        ('a text of the nozzle board', stop, 'noz0 ADC out of range'), ("one of the process on the printer's computer", stop, 'Unable write i2c device'), ('a result by its enum', cfs, 0x05), ('one by a #define in the source', cfs, 0x51),
        ('a result of the CFS Pro by its enum', pro, 0x14), ('one given as a number', pro, 0x52), ('a fault bit of a motor', motor, 0),
        ('one that the board checks all the time', motor, 8), ('a warning of a motor', motor, 'warning 1'), ('a class', page, 211), ('the class for all others', page, 500),
        ('a message that stops a command', message, 'Unknown heater \'%s\''), ('one that stops Klipper', message, 'Shutdown due to webhooks request'),
        ('one from the background', message, "MCU '%s' spontaneous restart"), ('one put together out of a list', message, 'MCU Protocol error'),
        ('one that is added to', message, 'e motor ID:%s setting failed, Read null value, resending parameters for re verification'),
        ('one kept in a variable', message, 'Unable to parse existing config on SAVE_CONFIG'), ('one of the kinematics', message, 'Must home axis first'),
        ('an answer of the tag reader', state, 'tag reader 02'), ('a line of the self-check', line, '7'), ('a result of joining a Wi-Fi network', joined, '6'), ('a state of an update', shown, '9'),
        ("an update's number for the app", app, '6'), ('the word for a board', word, 'ok'), ('an answer of a bootloader', answer, '1F'),
        ('a result of the update tool', result, '2')):
    if found:
        check(f'finds {name}', found.raised.get(code), code)
check('a number that only a lamp knows is not raised', 0x22 not in cfs.raised)
check('a sensor that the K2 Plus does not have is left out', 'DS18B20 out of range' not in stop.raised)
check("a board's sentence is not looked for in Klipper", 'Move queue overflow' in stop.explained - message.explained)
check("a motor's fault that the board's mask holds back is not raised", 11 in motor.named and 11 not in motor.raised)
check('a fault that the board never checks is not raised', 1 in motor.named and 1 not in motor.raised)
check('a number that only stands in for keys that nothing raises is not raised', 2537 not in screen.raised)
check('a sample record is no error', 2609 not in screen.raised)
check('a message with a number is not counted twice', not any('key' in text for text in message.raised))
check('a module that the configuration does not load is left out', 'Not all measurements provided' not in message.raised)
check('a state that only has a text is not raised', not shown or set(shown.named) == {'4', '5', '6'}, shown)
check('a result that only has a text on the screen is not raised', not joined or set(joined.named) == {'4'}, joined)
check('a word that is never printed is not raised', not word or set(word.named) == {'unknown'}, word)
check('two texts for one number', len(screen.texts[2503]) == 2, screen.texts[2503])
check('a probe of older printers is named as such', 'older printers' in ' '.join(screen.named[2521]), screen.named[2521])

with tempfile.TemporaryDirectory() as scratch:
    kept, census.MASTER = census.MASTER, Path(scratch)
    for source, wanted in (('    AppPrintSetFault(777, "made up", NULL, 0);\n', {777: {'made up'}}), ('    AppPrintSetFault(other, "", NULL, 0);\n', None)):
        (census.MASTER / 'x.c').write_text(source)
        raised, texts = census.defaultdict(list), census.defaultdict(set)
        census.ROOT, root = Path(scratch), census.ROOT
        try:
            census.master_faults(raised, texts)
            seen = dict(texts)
        except census.SourceError:
            seen = None
        census.ROOT = root
        check('a new number is found' if wanted else 'a number from an unknown place is refused', seen == wanted, seen)
    census.MASTER = kept
    module, modules = Path(scratch) / 'x.py', census.loaded_modules
    census.loaded_modules = lambda: [module]
    for source, wanted in (("raise error('made up %d' % 1)", {'made up %s' % '%d'}), ("raise error(other())", None), ("raise error('{\"code\":\"key7\"}')", set())):
        module.write_text(f'def f():\n    {source}\n')
        try:
            seen = set(census.messages().raised)
        except census.SourceError:
            seen = None
        check(f'{source}: {"refused" if wanted is None else sorted(wanted)}', seen == wanted, seen)
    census.loaded_modules = modules
    for folder, name, source in (('firmware/belt', 'x.c', 'Proto_Hdr.state = 3;'), ('firmware/rfid', 'x.c', 'reply_send(cmd, 0, data, 1);'), ('docs', 'rs485.md', '| tag reader | `00` | x |\n')):
        (Path(scratch) / folder).mkdir(parents=True, exist_ok=True)
        (Path(scratch) / folder / name).write_text(source)
    census.ROOT, root = Path(scratch), census.ROOT
    seen = census.states()
    census.ROOT = root
    check('a belt board that reports an error has no page', set(seen.raised) - seen.explained == {'belt board 03'}, seen.raised)
    # a number of master-server's in a repository without its source: the place in the table counts
    rows = {'keys': [], 'printer': [{'number': 777, 'at': 'closed:master-server:x.c'}, {'number': 778, 'at': 'programs/master_server/x.c:1'}], 'never': []}
    (Path(scratch) / 'docs/error_keys.json').write_text(json.dumps(rows))
    (Path(scratch) / 'notes/protocol/display_server').mkdir(parents=True)
    (Path(scratch) / 'notes/protocol/display_server/dialogs.md').write_text('')
    kept, census.MASTER, census.ROOT = census.MASTER, Path(scratch) / 'nothing', Path(scratch)
    seen, gone = census.screen(), []
    for kind in census.cfs_pro, census.checks, census.wifi, census.update_on_screen, census.update_in_app, census.update_words, census.update_answers:
        try:
            kind()
        except census.NoSourceError as error:
            gone.append(str(error))
    census.MASTER, census.ROOT = kept, root
    check('a number whose program is not here counts by its place in the table', 777 in seen.raised and 778 not in seen.raised)
    check('a kind without source is refused by its folder', set(gone) == absent_here and len(gone) == 7, gone)
for name, row, status, wanted in (
        ('a code without a page', ({7: ['x.c:1']}, {}, {}, set(), 'no.md'), 1, '1 raised, 1 without a page'),
        ('a list that is right', ({7: ['x.c:1']}, {}, {8: ['x']}, {7}, 'no.md', {8}), 0, '1 that nobody raises'),
        ('a listed number that is raised', ({7: ['x.c:1']}, {}, {}, {7}, 'no.md', {7}), 1, '7: raised, and in the list'),
        ('a number that the list lacks', ({7: ['x.c:1']}, {}, {8: ['x']}, {7}, 'no.md', set()), 1, '8: raised by nobody, and not in the list'),
        ('a listed number that nothing names', ({7: ['x.c:1']}, {}, {}, {7}, 'no.md', {8}), 1, '8: in the list, and no source names it')):
    census.censuses = lambda row=row: ([census.Census('made up', *row)], ['programs/x'])
    said = io.StringIO()
    with contextlib.redirect_stdout(said):
        got = census.main()
    check(f'{name} gives {status}', got == status and wanted in said.getvalue() and said.getvalue().endswith(': programs/x\n'), said.getvalue())
print(f'{failed} failed')
sys.exit(bool(failed))
