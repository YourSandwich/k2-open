"""Self-test of what tools/error_keys_page.py checks about the numbers of the printer's own programs: each wrong row has to be
named, the rows of docs/error_keys.json must not be. usage: python3 -I tests/tools/error_keys_page_selftest.py
"""
import json
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import error_keys_page

SOURCE = 'programs/master_server/Control/AppPrint.c'
GOOD = {'number': 101, 'screen': 'AC0101', 'says': 'A fault', 'cause': 'x', 'at': SOURCE}
DIALOGS = '| 101 | AC0101 | A fault | error | OK |\n| 110 | BM0110 | No board | warning | OK |\n'
FILTER = """
    case 3120:
    case 3123:
    case 3137:
        if (fault->code != 3137) {
            fault->code = 3137;
            fault->error = 0;
        }
        break;
    case 3020:
        fault->code = 3181;
        fault->error = 0;
        break;
    default:
        if (fault->code >= 3045 && fault->code < 3047) {
            fault->code = 3155;
        }
        break;
"""
CASES = [
    ('a right row', GOOD, 0),
    ('a number without a text on the screen', GOOD | {'number': 522, 'screen': '0522', 'says': 'Unknown exception',
                                                    'at': 'programs/master_server/Control/PrintfManager.c'}, 0),
    ('another text', GOOD | {'says': 'Another fault'}, 1),
    ('other letters', GOOD | {'screen': 'XD0101'}, 1),
    ('a text for a number that has none', GOOD | {'number': 100, 'screen': 'XD0100', 'at': 'programs/master_server/Control/Controller.c'}, 1),
    ('a source without the number', GOOD | {'at': 'programs/master_server/Control/EmptyPrintDetect.c'}, 1),
    ('a number that is only the beginning of one in the source', GOOD | {'number': 52, 'screen': '0052', 'says': 'Unknown exception',
                                                                        'at': 'programs/master_server/Control/PrintfManager.c'}, 1),
    ('a source that is not there', GOOD | {'at': SOURCE.replace('AppPrint', 'Nothing')}, 1),
]
if not (ROOT / SOURCE).is_file():  # a repository without the source of the programs
    CASES = [(name, row | {'at': 'closed:master-server:'}, wanted) for name, row, wanted in CASES if 'source' not in name]


def main():
    bad = [name for name, row, wanted in CASES if len(list(error_keys_page.check_printer([row], DIALOGS))) != wanted]
    table = json.loads(error_keys_page.TABLE.read_text('utf-8'))
    bad += error_keys_page.check_printer(table['printer'], error_keys_page.DIALOGS.read_text('utf-8'))
    if '|' in error_keys_page.in_table('a|b <c>').replace('\\|', ''):
        bad.append('a line of the page with a bar in a cell')
    row = {'key': 5, 'screen': 'AB2005', 'says': 'It <broke>', 'group': 'g', 'cause': 'Bit 3: a <c>', 'also': 'b', 'then': 'It x. It y. It z.', 'heat': '-', 'dont': 'y', 'do': 'Do x. Do y. Do z.', 'sure': 'read'}
    text = error_keys_page.entry(row, {2005: [{'key': 6}]})
    if text != ('\n### <a name="2005"></a>AB2005 "It &lt;broke>"\n\n- **What happened:** A &lt;c>\n  - **Or:** b The screen shows it for [key6](#2006) too.\n'
                '- **Do:**\n  1. Do x.\n  2. Do y.\n  3. Do z.\n- **Do not:** y\n- **What the printer does:** It x. It y. It z.\n'):
        bad.append('one number with its heading, and the advice before the explanation')
    if error_keys_page.by_case('**Now:** look. **A print from X:** press. **No** more. **No print:** wait.') != '\n  - **Now:** look.\n  - **A print from X:** press. **No** more.\n  - **No print:** wait.':
        bad.append('a line of its own for each case')
    for name, advice, wanted in (('three steps', 'Look at 1.1.8.0. Then press <a>! Is it back?', '\n  1. Look at 1.1.8.0.\n  2. Press &lt;a>!\n  3. Is it back?'),
                                 ('two sentences', 'Look. Then press it.', ' Look. Then press it.'),
                                 ('three sentences and a case', 'Look. Then wait. **No print:** go.', ' Look. Then wait.\n  - **No print:** go.')):
        if (made := error_keys_page.in_steps(advice)) != wanted:
            bad.append(f'{name}: {made!r}')
    headings = [error_keys_page.entry(row | {'shown': shown}, {}).split('\n')[1] for shown in ('log', 2455, [2573, 2577, 2581])]
    if headings != [f'### <a name="2005"></a>key5, {text}' for text in ('only in the log', 'on the screen 2455', 'on the screen 2573, 2577 or 2581')]:
        bad.append('the heading of a key that the screen shows otherwise')
    if error_keys_page.index([row, GOOD, row | {'key': 7, 'shown': 'log'}, row | {'key': 8, 'shown': 101}]).split('\n\n')[:3] != [
            '[AC0101](#101)', '[AB2005](#2005)', error_keys_page.LOG_ONLY + '[key7](#2007)']:
        bad.append('the list of all numbers')
    if error_keys_page.dead_links('## A b\n<a name="7-a"></a>[x](#7-a) [y](#a-b) [z](#8) [w](cfs.md#9)') != ['8']:
        bad.append('a link that leads nowhere')
    group = {'name': 'g', 'then': 'of the group', 'heat': 'hot', 'do': 'press'}
    small = {'groups': [group], 'keys': [], 'printer': []}
    if error_keys_page.full({'group': 'g', 'do': '-'}, small) != {'group': 'g', 'then': 'of the group', 'heat': 'hot', 'do': '-'}:
        bad.append('what a row takes from its group')
    for name, own, wanted in (('a row that has all', {'sure': 'read'}, 0), ('no word on how sure', {}, 1), ('a wrong word', {'sure': 'maybe'}, 1),
                              ('another thing that the printer does, without its heat', {'sure': 'read', 'then': 'y'}, 1),
                              ('the same with its heat', {'sure': 'read', 'then': 'y', 'heat': '-'}, 0), ('a number without a group', {'sure': 'read', 'group': 'none'}, 1)):
        if len(list(error_keys_page.check_words(small | {'keys': [{'key': 1, 'group': 'g', 'cause': 'x'} | own]}))) != wanted:
            bad.append(name)
    pressed = small | {'keys': [{'key': 1, 'group': 'g', 'do': 'Then press Retry.'}], 'printer': [{'number': 101, 'do': 'Press Retry.'}, {'number': 119, 'do': 'Press Retry.'}, {'number': 110, 'do': 'press OK'}]}
    if [text.partition(':')[0] for text in error_keys_page.check_buttons(pressed, DIALOGS + '| 119 | AC0119 | x | error | OK, Retry |\n')] != ['2001', '101']:
        bad.append('a button that the screen does not have')
    if error_keys_page.changed_numbers(FILTER) != {3120: 3137, 3123: 3137, 3020: 3181, 3045: 3155, 3046: 3155}:
        bad.append('the numbers that master-server changes')
    never = error_keys_page.never_part({'why': 'Why:', 'rows': [GOOD, GOOD | {'number': 7}, GOOD | {'number': 8, 'screen': '0008', 'says': 'Unknown exception'}]}, {})
    if '| 7, 101 | **AC0101** "A fault" |' not in never or '8: no sentence.' not in never:
        bad.append('the numbers with one sentence in one row, the others below')
    with tempfile.NamedTemporaryFile('w', suffix='.py') as source:
        source.write('    key = 344\nkey = 12\nraise error("key13")\n')
        source.flush()
        if dict(error_keys_page.raised_keys(Path(source.name))) != {344: [1], 13: [3]}:
            bad.append('a number that is filled into the message later')
    listed = error_keys_page.never_part({'why': 'Why:', 'keys': [1, 2, 3], 'numbers': [7]},
                                        {2001: {'screen': 'CM2001', 'says': 'x'}, 2002: {'screen': 'CM2002', 'says': 'x'}, 2003: {'screen': '2003'}, 7: {'screen': 'AB0007', 'says': 'x'}})
    if '| 7, 2001, 2002 | "x" |' not in listed or '2003: no sentence.' not in listed:
        bad.append('keys that are never sent, by their rows')
    with tempfile.NamedTemporaryFile('w', suffix='.py') as source:
        source.write('a("""{"code":"key1": "msg":"%s"}""" % x)\na("""{"code":"key2", "msg":"%s"}""" % x)\na("""{"code":"key3", "values": [%.3f]}""")\n'
                     'a("""{"code":"key4": ""}""")\na("""{"code":"key4", "msg":"b\nc"}""")\n')
        source.flush()
        if error_keys_page.unreadable(Path(source.name)) != {1, 3}:
            bad.append('the messages that master-server cannot read')
    with tempfile.TemporaryDirectory() as folder:
        error_keys_page.KLIPPY = Path(folder)
        (Path(folder) / 'there.py').write_text('a("""{"code":"key70": 1}""")\na("""{"code":"key71": 1}""")\na("""{"code":"key349"}""")\n')
        for number, more, wanted in ((3, {'shown': 'log'}, 0), (61, {}, 1), (20, {'shown': 2060}, 0), (349, {'shown': 2536}, 0), (349, {}, 1), (560, {'shown': 7}, 1), (22, {'shown': 2573}, 4), (179, {'shown': 'answer'}, 0),
                                     (763, {'shown': 2571}, 1), (70, {'shown': 3002}, 0), (71, {}, 1), (350, {'shown': 'log', 'at': ['klippy/nothing.py:1']}, 0),
                                     (350, {'at': ['klippy/nothing.py:1']}, 0)):
            rows = {'keys': [{'key': number, 'at': ['klippy/there.py:1']} | more], 'printer': [{'number': 2536}, {'number': 2060}, {'number': 110}, {'number': 3002}]}
            if number in (349, 560, 763) and not error_keys_page.FILTER.is_file():
                continue  # only the source of master-server tells these
            if len(found := list(error_keys_page.check_shown(rows))) != wanted:
                bad.append(f'what the screen shows for key{number} {more}: {found}')
    print(*(f'FAIL {name}' for name in bad), sep='\n', end='\n' if bad else '')
    print(f'error_keys_page_selftest: {len(CASES) + 35} cases and {len(table["printer"])} rows, {len(bad)} failed')
    return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
