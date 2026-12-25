"""Self-test of tools/issue_pages.py on a made-up list and page, and on copies of the tool with one fault each.
usage: python3 -I tests/tools/issue_pages_selftest.py
"""
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOL = (ROOT / 'tools/issue_pages.py').read_text(encoding='utf-8')
HEAD = 'id part kind hurts what when do sure where mend reborn title with'.split()
ROWS = [
    ('cutter-1', 'cutter', 'bug', 'nuisance', 'It beeps.', 'always', 'close the lid, see docs/README.md', 'seen', 'src/cutter.c:7', 'one test', '', 'It beeps'),
    ('cutter-12', 'cutter', 'bug', 'print', 'It opens.', 'by hand', 'wait', 'read', 'src/cutter.c:4', 'a lock', '', 'It opens'),
    ('cutter-6', 'cutter', 'bug', 'trouble', 'It drips.', 'by hand', 'wipe it', 'read', 'src/cutter.c:5', 'a lip', '', 'It drips < 1 h', 'cutter-2'),
    ('cutter-10', 'cutter', 'bug', 'nothing', 'It drips more.', 'by hand', 'wipe it', 'read', 'src/cutter.c:5', 'a lip', '', 'It drips < 1 h', 'cutter-2'),
    ('cutter-2', 'cutter', 'bug', 'print', 'the blade sticks', 'at times: dust', 'clean it (FS2831), see the console', 'played', 'src/cutter.c:8 image:etc/a.cfg:3 a.md#b closed:lid:src/lid.c closed:fan:',
     'more force', 'measure it.', 'The blade sticks, "often"'),
    ('cutter-3', 'cutter', 'better', 'nothing', 'A word is wrong.', 'never seen', 'read it twice', 'read', 'src/cutter.c:9', 'mend it', '', 'A wrong word'),
    ('cutter-4', 'cutter', 'bug', 'nuisance', 'It is loud.', 'always', 'nothing. It ends by itself', 'read', 'src/cutter.c:1', 'oil', '', 'It is loud'),
    ('cutter-11', 'cutter', 'bug', 'nuisance', 'It ticks.', 'always', 'nothing', 'read', 'src/cutter.c:1', 'oil', '', 'It ticks'),
    ('cutter-5', 'cutter', 'bug', 'print', 'It cuts twice.', 'after a fault', 'nothing', 'read', 'src/cutter.c:2', 'a counter', '', 'It cuts twice'),
    ('cutter-7', 'cutter', 'bug', 'trouble', 'It smokes.', 'after a fault', 'air it (CM0012, CM2782), see klippy.log', 'read', 'src/cutter.c:6', 'a fan', '', 'It smokes & smells'),
    ('cutter-9', 'cutter', 'bug', 'danger', 'Security: the lid opens.', '', 'lock the door and switch the printer off and on', 'read', '', '', 'A lock.', 'Open'),
    ('fan-1', 'fan', 'bug', 'danger', 'It stops.', 'always', 'nothing', 'read', 'src/fan.c:1', 'mend it', '', 'The fan stops'),
    ('fan-2', 'fan', 'bug', 'nothing', 'It hums.', 'always', 'nothing', 'read', 'src/fan.c:2', 'glue it', '', 'The fan hums', 'cutter-2'),
]
FAN = '''<!-- issues: fan -->

## Dangerous

Somebody or the printer can come to harm.

### The fan stops

- **What you see:** It stops.
- **When:** Always.
- **What to do:** You can do nothing about it.

<details><summary>For programmers: fan-1</summary>

- **Where:** [`fan.c:1`](../../src/fan.c#L1)
- **How to mend it:** Mend it.

</details>

## Told on another page

- [The blade sticks, "often"](cutter.md#the-blade-sticks-often)

<!-- end of the issues -->
'''
FRONT = '''<!-- first: fan-1 cutter-2 -->
1. [The fan stops](fan.md#the-fan-stops).
2. [The blade sticks, "often"](cutter.md#the-blade-sticks-often). Clean it ([FS2831](../../docs/errors.md#2831)), see the
   console.
<!-- end of the first -->
'''
OLD = '<!-- text: fan-2 -->\nHumming.\n<!-- end of the text -->\n<!-- text: cutter-2 -->\n\nBy hand.\n\n<!-- end of the text -->\n<!-- text: cutter-3 -->\nMore of Stock.\n<!-- end of the text -->\n'
PAGE = 'Before.\n<!-- first: cutter-2 cutter-1 -->\nold\n<!-- end of the first -->\n<!-- words -->\n<!-- end of the words -->\n<!-- issues: cutter -->\n{}<!-- end of the issues -->\nBehind.\n'
WANTED = '''Before.
<!-- first: cutter-2 cutter-1 -->
1. [The blade sticks, "often"](#the-blade-sticks-often). Clean it ([FS2831](../../docs/errors.md#2831)), see [the
   console](#words-on-this-page).
2. [It beeps](#cutter-1). Close the lid, see [docs/README.md](../../docs/README.md).
<!-- end of the first -->
<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **`klippy.log`** is in the browser, too: `http://ADDRESS-OF-THE-PRINTER:4408`, among the log files. On the printer it is
  `/mnt/UDISK/printer_data/logs/klippy.log`.
- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->
<!-- issues: cutter -->

## Dangerous

Somebody or the printer can come to harm.

### Open

- **What you see:** The lid opens.
- **What to do:** Lock the door and switch the printer off and on.

<details><summary>For programmers: cutter-9</summary>

- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A lock.

</details>

## These can cost you a print

They happen without any fault.

### The blade sticks, "often"

- **What you see:** The blade sticks.
- **When:** At times: dust.
- **What to do:** Clean it ([FS2831](../../docs/errors.md#2831)), see the console.

<details><summary>For programmers: cutter-2, cutter-6, cutter-10, fan-2</summary>

- **Where:** [`cutter.c:8`](../../src/cutter.c#L8), `a.cfg:3` in Creality's image, [a.md](../../a.md#b), `src/lid.c` in
  `lid`, `fan`
- **How to mend it:** More force.
- **In a program of your own:** Measure it.

<!-- text: cutter-2 -->

By hand.

<!-- end of the text -->

**It drips < 1 h** (cutter-6)

- **What you see:** It drips.
- **When:** By hand.
- **Where:** [`cutter.c:5`](../../src/cutter.c#L5)
- **How to mend it:** A lip.

**It drips < 1 h** (cutter-10)

- **What you see:** It drips more.
- **When:** By hand.
- **Where:** [`cutter.c:5`](../../src/cutter.c#L5)
- **How to mend it:** A lip.

**The fan hums** (fan-2)

- **What you see:** It hums.
- **When:** Always.
- **Where:** [`fan.c:2`](../../src/fan.c#L2)
- **How to mend it:** Glue it.

<!-- text: fan-2 -->
Humming.
<!-- end of the text -->

</details>

### It opens

- **What you see:** It opens.
- **When:** By hand.
- **What to do:** Wait.

<details><summary>For programmers: cutter-12</summary>

- **Where:** [`cutter.c:4`](../../src/cutter.c#L4)
- **How to mend it:** A lock.

</details>

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### It cuts twice

- **What you see:** It cuts twice.
- **When:** After a fault.
- **What to do:** You can do nothing about it.

<details><summary>For programmers: cutter-5</summary>

- **Where:** [`cutter.c:2`](../../src/cutter.c#L2)
- **How to mend it:** A counter.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="cutter-7"></a>**It smokes & smells.** Air it ([CM0012](../../docs/errors.md#12), [CM2782](../../docs/errors.md)),
  see klippy.log.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>It smokes &amp; smells (cutter-7)</summary>

- **What you see:** It smokes.
- **When:** After a fault.
- **Where:** [`cutter.c:6`](../../src/cutter.c#L6)
- **How to mend it:** A fan.

</details>

</details>

## Annoying, but the print goes on

- <a name="cutter-1"></a>**It beeps.** Close the lid, see [docs/README.md](../../docs/README.md).
- <a name="cutter-4"></a>**It is loud.** It ends by itself.
- <a name="cutter-11"></a>**It ticks.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>It beeps (cutter-1)</summary>

- **What you see:** It beeps.
- **When:** Always.
- **Where:** [`cutter.c:7`](../../src/cutter.c#L7)
- **How to mend it:** One test.

</details>

<details><summary>It is loud (cutter-4)</summary>

- **What you see:** It is loud.
- **When:** Always.
- **Where:** [`cutter.c:1`](../../src/cutter.c#L1)
- **How to mend it:** Oil.

</details>

<details><summary>It ticks (cutter-11)</summary>

- **What you see:** It ticks.
- **When:** Always.
- **Where:** [`cutter.c:1`](../../src/cutter.c#L1)
- **How to mend it:** Oil.

</details>

</details>

## Harmless

- <a name="cutter-3"></a>**A wrong word.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A wrong word (cutter-3)</summary>

- **What you see:** A word is wrong.
- **When:** Never seen.
- **Where:** [`cutter.c:9`](../../src/cutter.c#L9)
- **How to mend it:** Mend it.

<!-- text: cutter-3 -->
More of Stock.
<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->
Behind.
'''
BETTER = '''By hand.

<!-- behind: cutter-2 cutter-6 fan-1 -->
<details><summary>3 issues behind it: 1 dangerous, 1 can cost a print</summary>

- [The blade sticks, "often"](cutter.md#the-blade-sticks-often)
- [It drips < 1 h](cutter.md#the-blade-sticks-often)
- [The fan stops](fan.md#the-fan-stops)

</details>
<!-- end of the behind -->

By hand too.

<!-- behind: cutter-1 -->
<details><summary>1 issue behind it</summary>

- [It beeps](cutter.md#cutter-1)

</details>
<!-- end of the behind -->
<!-- missed: cutter-3 cutter-2 -->
1. [A wrong word](cutter.md#cutter-3). *It takes:* Mend it.
2. [The blade sticks, "often"](cutter.md#the-blade-sticks-often). *Better:* Measure it. *It takes:* More force.
<!-- end of the missed -->
<!-- left out: cutter-9 -->
'''
MUTANTS = [
    ('if wrong := sorted(name for name, times in names.items() if times > 1 or name not in known):', 'if wrong := []:'),
    ('times > 1 or ', ''),
    ("if leaders[issue['with'] or issue['id']]['part'] in page_of}", '}'),
    ("        leader = leaders[issue['with'] or issue['id']]\n", '        leader = issue\n'),
    ("(number := sum(issue['hurts'] == hurts for issue in mine))", "(number := sum(issue['hurts'] == hurts for issue in mine)) or True"),
    ('{"s" * (len(mine) > 1)}', 's'),
    ("' *Better:* ' + sentence(issue['reborn']) if issue['reborn'] else ''", "' ' + sentence(issue['reborn'])"),
    ("for found in BEHIND.findall(text)], known) | left_out", 'for found in BEHIND.findall(text)], known)'),
    ("for found in MISSED.findall(text)], known) | left_out", 'for found in MISSED.findall(text)], known)'),
    ("if issue['reborn'] and issue['id'] not in ruled or", 'if'),
    (" or issue['kind'] in ('better', 'feature') and issue['id'] not in listed]", ']'),
    (' or loose)', ')'),
    ('if new != rules:', 'if True:'),
    ('    if loose:\n', '    if False:\n'),
    ('[issue for issue in issues if told_on(issue) == name]', 'issues'),
    ("if page_of.get(issue['part']) == name and told_on(issue) not in (name, None)}", 'if False}'),
    ('not in (name, None)}', '!= name}'),
    (" if issue['part'] in page_of}", '}'),
    ('(late or homeless or loose)', '(late or loose)'),
    ("if lost := [issue['id'] for issue in issues if issue['with'] and issue['with'] not in leaders]:", 'if lost := []:'),
    ("if homeless := sorted({issue['part'] for issue in issues} - page_of.keys()):", 'if homeless := []:'),
    ('if found.setdefault(part, name) != name:', 'if False:'),
    ("if issue['id'] in texts:", 'if False:'),
    ('if unknown := texts.keys() - titles.keys():', 'if unknown := set():'),
    ('if bare := [name for name, title in titles.items() if not title]:', 'if bare := []:'),
    ('if len(set(headings)) != len(headings):', 'if False:'),
    (' if issue in leaders]', ']'),
    ('if unknown := [other for other in names if other not in allowed]:', 'if unknown := []:'),
    ("if issue['do'] == 'nothing' else issue['do']}", "if False else issue['do']}"),
    ("groups['print'].sort(", 'sorted(groups[\'print\'], '),
    ('{"" if page == name else page}', ''),
    ('if page == name else advice(issue)', 'if True else advice(issue)'),
    ('if len(marks) != 1:', 'if False:'),
    ("if group(issue) == name and not issue['with']]", 'if group(issue) == name]'),
    ("and issue['when'].startswith(FAULT)", 'and False'),
    ("if issue['hurts'] == 'print' and", 'if'),
    ('if name != "nothing" else ""', ''),
    ('html.escape(summary, quote=False)', 'summary'),
    ('for column in columns if said[column]]', 'for column in columns]'),
    ("if issue['where'] else", 'if True else'),
    ('if group(issue) in SMALL else', 'if False else'),
    ("PATH.sub(r'[\\g<0>](../../\\g<0>)', text[:1].upper() + text[1:])", 'text[:1].upper() + text[1:]'),
    ('if word in advised]', ']'),
    ('*words] if words else []', '*words]'),
    (", *re.findall(rf'(?i)\\b{STOCK}\\b', by_hand)]", ']'),
    ("rf'(?i)\\b{STOCK}\\b'", "rf'(?i){STOCK}'"),
    ('<a name="{address(issue)}"></a>', ''),
    (".replace('the console', f'[the console](#{anchor(WORDS_HEADING)})')", ''),
    ('ERROR.sub(error_link, text)', 'text'),
    ('if number in explained_numbers() else', 'if True else'),
    (".lstrip('0')", ''),
    ('return 1 if (late or homeless or loose) and sys.argv[1:] else 0', 'return 0'),
    ("        if sys.argv[1:]:\n", '        if False:\n'),
    ("'' if issue['do'] == 'nothing' else", ''),
    ("re.sub('^nothing[.:] ', '', issue['do'])", "issue['do']"),
    (".removeprefix('Security: ')", ''),
    ("if issue['reborn']:", 'if True:'),
    ("if where.startswith('image:'):", 'if False:'),
    ("if where.startswith('closed:'):", 'if False:'),
    ("if '.md#' in where:", 'if False:'),
    ('text[:1].upper()', 'text[:1]'),
    ('!= old:', '!= 0:'),
]


def failures(tool: str) -> list[str]:
    """Names of the cases that do not come out as wanted for this text of the tool."""
    bad = []
    with tempfile.TemporaryDirectory() as scratch:

        def case(name: str, status: int, said: str, page: str, wanted: str | None = None, rows=ROWS, arguments: tuple[str, ...] = (), front: str = FRONT,
                 front_wanted: str = FRONT, rules: str = BETTER, rules_wanted: str | None = None) -> None:
            root = Path(scratch) / name.replace(' ', '_')
            (root / 'tools').mkdir(parents=True)
            pages = root / 'notes/issues'
            pages.mkdir(parents=True)
            (root / 'tools/issue_pages.py').write_text(tool, encoding='utf-8')
            (root / 'docs').mkdir()
            (root / 'docs/errors.md').write_text('### <a name="12"></a>CM0012\n### <a name="2831"></a>FS2831\n| 2782 |\n', encoding='utf-8')
            (pages / 'known.tsv').write_text('\n'.join('\t'.join((*row, *[''] * (len(HEAD) - len(row)))) for row in (HEAD, *rows)) + '\n', encoding='utf-8')
            (pages / 'other.md').write_text('No marks here.\n', encoding='utf-8')
            (pages / 'fan.md').write_text(FAN, encoding='utf-8')
            (pages / 'README.md').write_text(front, encoding='utf-8')
            (pages / 'better.md').write_text(rules, encoding='utf-8')
            path = pages / 'cutter.md'
            path.write_text(page, encoding='utf-8')
            done = subprocess.run([sys.executable, '-I', root / 'tools/issue_pages.py', *arguments], capture_output=True, text=True, timeout=30, check=False)
            if done.returncode != status or said not in done.stdout + done.stderr or (not said and done.stdout) \
                    or path.read_text(encoding='utf-8') != (page if wanted is None else wanted) \
                    or (pages / 'better.md').read_text(encoding='utf-8') != (rules if rules_wanted is None else rules_wanted) \
                    or (pages / 'fan.md').read_text(encoding='utf-8') != FAN or status == 0 and (pages / 'README.md').read_text(encoding='utf-8') != front_wanted:
                bad.append(name)

        page = PAGE.format(OLD)
        case('made', 0, 'cutter.md written', page, WANTED)
        case('a second run changes nothing', 0, '', WANTED)
        case('check finds it in order', 0, '', WANTED, arguments=('--check',))
        case('check finds it out of date', 1, 'cutter.md is not what', page, arguments=('--check',))
        case('a text of nobody', 2, 'belongs to no issue', page.replace('text: cutter-3', 'text: cutter-0'))
        case('no title', 2, 'no title', page, rows=[*ROWS, ('cutter-8', *ROWS[0][1:-1])])
        case('the same title', 2, 'the same title', page, rows=[*ROWS, ('cutter-8', *ROWS[0][1:])])
        case('the short list of the front page', 0, 'README.md written', WANTED, front='<!-- first: fan-1 cutter-2 -->\n<!-- end of the first -->\n')
        case('a front page with an unknown one', 2, 'README.md: no page has a heading for fan-2', WANTED, front='<!-- first: fan-2 -->\n<!-- end of the first -->\n')
        case('told with nobody', 2, 'no heading of its own: cutter-8', page, rows=[*ROWS, ('cutter-8', *ROWS[0][1:-1], 'Eight', 'fan-2')])
        pump = 'pump-1', 'pump', *ROWS[0][2:-1], 'Eight'
        case('a part without a page', 0, 'no page tells of pump', page, WANTED, rows=[*ROWS, pump, ('cutter-8', *ROWS[0][1:-1], 'Eight', 'pump-1')])
        case('check finds a part without a page', 1, 'no page tells of pump', WANTED, rows=[*ROWS, pump], arguments=('--check',))
        case('first of a part without a page', 2, 'no page has a heading for pump-1', WANTED, rows=[*ROWS, pump], front='<!-- first: pump-1 -->\n<!-- end of the first -->\n')
        case('a part on two pages', 2, 'fan stands on two pages: cutter.md and fan.md', page.replace('issues: cutter', 'issues: cutter fan'))
        case('first of a joined one', 2, 'no page has a heading for cutter-6', page.replace('first: cutter-2', 'first: cutter-6'))
        case('first of nobody', 2, 'no page has a heading for cutter-99', page.replace('first: cutter-2', 'first: cutter-99'))
        case('first of another page', 0, 'written', page.replace('first: cutter-2', 'first: fan-1'),
             WANTED.replace('first: cutter-2', 'first: fan-1').replace(WANTED.splitlines()[2] + '\n' + WANTED.splitlines()[3], '1. [The fan stops](fan.md#the-fan-stops).'))
        case('no console', 0, 'written', page, WANTED.replace(', see [the\n   console](#words-on-this-page)', '').replace(', see the console', '')
             .replace('- **The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.\n', ''),
             rows=[tuple(cell.replace(', see the console', '') for cell in row) for row in ROWS],
             front_wanted=FRONT.replace(', see the\n   console', ''))
        case('no stock', 0, 'written', page.replace('of Stock', 'of stocks'), WANTED.replace('of Stock', 'of stocks').replace(
            "- **Stock,** in the parts for programmers, is Creality's own file or program.\n", ''))
        words = WANTED.index('\n### Words on this page'), WANTED.index('<!-- end of the words -->')
        gone = (', see the console', ''), (', see klippy.log', ''), ('switch the printer off and on', 'wait')
        plain = (WANTED[:words[0]] + WANTED[words[1]:]).replace(', see [the\n   console](#words-on-this-page)', '').replace('of Stock', 'of stocks') \
            .replace(', [CM2782](../../docs/errors.md)),\n  see klippy.log', ', [CM2782](../../docs/errors.md))')
        for old, new in gone:
            plain = plain.replace(old, new)
        case('no words to explain', 0, 'written', page.replace('of Stock', 'of stocks'), plain, rows=[tuple(cell.replace(*gone[0]).replace(*gone[1]).replace(*gone[2]) for cell in row) for row in ROWS],
             front_wanted=FRONT.replace(', see the\n   console', ''))
        case('no end', 2, '0 times', page.replace('<!-- end of the issues -->', ''))
        empty = re.sub(r'(<!-- (?:behind|missed): .* -->\n)[^!]*(<!-- end)', r'\1\2', BETTER)
        case('the rules', 0, 'better.md written', WANTED, rules=empty, rules_wanted=BETTER)
        case('check finds the rules out of date', 1, 'better.md is not what', WANTED, rules=empty, arguments=('--check',))
        case('a rule from nobody', 2, 'better.md: no issue of a page, or named twice: cutter-99', WANTED, rules=BETTER.replace('behind: cutter-1 ', 'behind: cutter-99 '))
        case('behind two rules', 2, 'named twice: cutter-2', WANTED, rules=BETTER.replace('behind: cutter-1 ', 'behind: cutter-2 '))
        case('a rule from a part without a page', 2, 'no issue of a page, or named twice: pump-1', WANTED, rows=[*ROWS, pump],
             rules=BETTER.replace('behind: cutter-1 ', 'behind: pump-1 '))
        case('no rule', 0, 'better.md has no place for cutter-9', WANTED, rules=BETTER.replace('<!-- left out: cutter-9 -->', ''))
        case('check finds no rule', 1, 'better.md has no place for cutter-9', WANTED, rules=BETTER.replace('<!-- left out: cutter-9 -->', ''), arguments=('--check',))
        case('a wish left out', 0, '', WANTED, rules=BETTER.replace('missed: cutter-3 ', 'missed: ').replace('out: cutter-9', 'out: cutter-9 cutter-3')
             .replace('1. [A wrong word](cutter.md#cutter-3). *It takes:* Mend it.\n2.', '1.'), arguments=('--check',))
        case('a wish nowhere', 1, 'better.md has no place for cutter-3', WANTED, rules=BETTER.replace('missed: cutter-3 ', 'missed: ')
             .replace('1. [A wrong word](cutter.md#cutter-3). *It takes:* Mend it.\n2.', '1.'), arguments=('--check',))
        case('another word', 2, 'known.tsv', page, arguments=('--write',))
    return bad


def main() -> int:
    red = failures(TOOL)
    for name in red:
        print(f'red: {name}')
    with ThreadPoolExecutor(4) as pool:
        found = list(pool.map(lambda pair: TOOL.count(pair[0]) == 1 and failures(TOOL.replace(*pair)), MUTANTS))
    survived = found.count(False) + found.count([])
    for (old, new), names in zip(MUTANTS, found, strict=True):
        if not names:
            print(f'survived: {old} -> {new}' if TOOL.count(old) == 1 else f'the tool has this {TOOL.count(old)} times: {old}')
    print(f'21 cases, {len(red)} red; {len(MUTANTS)} mutants, {survived} survived')
    return 1 if red or survived else 0


if __name__ == '__main__':
    sys.exit(main())
