"""Write what a reader sees first on the pages of notes/issues out of the list beside them, known.tsv.

    python3 -I tools/issue_pages.py [--check]

A page takes part when it has a line `<!-- issues: PART... -->`. From there to `<!-- end of the issues -->` all is made here, apart
from the kept texts: each stands between `<!-- text: ID -->` and `<!-- end of the text -->` in the folded part of its issue and stays
as it is. The ids in `<!-- first: ID... -->` make the short list up to `<!-- end of the first -->`, also on README.md. What the
advice needs to be understood is written from `<!-- words -->` to `<!-- end of the words -->`.
An issue that names another one in the column `with` is told together with it: that one has the heading and the advice, this one stands
in its folded part. When that one is of another page, this one's own page has a link to it.
better.md holds the rules for a program of one's own; this script does not write them. The ids in `<!-- behind: ID... -->` become the links under a rule, up to
`<!-- end of the behind -->`; those in `<!-- missed: ID... -->` the list of what owners miss, up to `<!-- end of the missed -->`. Each issue with
a text in `reborn` is behind one rule, each `better` or `feature` is on that list, or its id stands in a `<!-- left out: ID... -->`.
--check changes nothing. Exit 0: in order; 1, with --check: a page is not what the list gives, or a part or an issue has no place; 2: a fault in the list
or on a page.
"""
import collections
import functools
import html
import re
import sys
import textwrap
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIST = 'notes/issues/known.tsv'
ERRORS = 'docs/errors.md'
# the groups of a page, the worst first: heading and a word on it. An issue of these has a heading of its own, one of SMALL a line in a list
LARGE = {'danger': ('Dangerous', 'Somebody or the printer can come to harm.'),
         'print': ('These can cost you a print', 'They happen without any fault.'),
         'fault': ('These can cost you a print after a fault', 'Something else has to go wrong first, such as a clog, a loose cable or a power cut.')}
SMALL = {'trouble': ('These cost you time', 'The print can be saved, or the printer has to be switched off and on.'),
         'nuisance': ('Annoying, but the print goes on', ''),
         'nothing': ('Harmless', '')}
ELSEWHERE = 'Told on another page'
FAULT = 'after a fault', 'after a power cut'  # how the condition of such an issue begins
ERROR = re.compile(r'\b[A-Z]{2}\d{4}\b')  # a number as the screen shows it
PATH = re.compile(r'\b(?:docs|firmware|install|tools)/[\w./-]*\w')  # a page or a folder of this repository
WORDS_HEADING = 'Words on this page'
STOCK = 'stock'
WORDS = {'off and on': '**Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was higher than 1 mm. '
                       'Look first whether the part still sticks to the plate.',
         'klippy.log': '**`klippy.log`** is in the browser, too: `http://ADDRESS-OF-THE-PRINTER:4408`, among the log files. On the printer it is '
                       '`/mnt/UDISK/printer_data/logs/klippy.log`.',
         'the console': '**The console** is in your browser: `http://ADDRESS-OF-THE-PRINTER:4408`, page Console.',
         STOCK: "**Stock,** in the parts for programmers, is Creality's own file or program."}
ISSUES = re.compile(r'(<!-- issues: ([^\n>]+) -->\n)(.*?)(<!-- end of the issues -->)', re.DOTALL)
FIRST = re.compile(r'(<!-- first: ([^\n>]+) -->\n)(.*?)(<!-- end of the first -->)', re.DOTALL)
EXPLAINED = re.compile(r'(<!-- words -->\n)(.*?)(<!-- end of the words -->)', re.DOTALL)
TEXT = re.compile(r'<!-- text: (\S+) -->\n(.*?)<!-- end of the text -->', re.DOTALL)
RULES = 'better.md'
BEHIND = re.compile(r'(<!-- behind: ([^\n>]+) -->\n)(.*?)(<!-- end of the behind -->)', re.DOTALL)
MISSED = re.compile(r'(<!-- missed: ([^\n>]+) -->\n)(.*?)(<!-- end of the missed -->)', re.DOTALL)
LEFT_OUT = re.compile(r'<!-- left out: ([^\n>]+) -->')
Issue = dict[str, str]


class PageError(Exception):
    """The list or a page cannot be read as one."""


def anchor(heading: str) -> str:
    """The name GitHub gives a heading."""
    return re.sub(r'[^\w\- ]', '', heading.strip().lower()).replace(' ', '-')


@functools.cache
def explained_numbers() -> set[str]:
    """The numbers with a heading of their own on the page of the errors."""
    return set(re.findall(r'<a name="(\d+)">', (ROOT / ERRORS).read_text(encoding='utf-8')))


def error_link(shown: re.Match[str]) -> str:
    """The link from a number on the screen to its heading, or to the whole page when it has none."""
    number = shown[0][2:].lstrip('0')
    place = f'#{number}' if number in explained_numbers() else ''
    return f'[{shown[0]}](../../{ERRORS}{place})'


def sentence(text: str) -> str:
    """A cell of the list as a sentence of its own, with links to the page of the errors and to others that it names."""
    text = PATH.sub(r'[\g<0>](../../\g<0>)', text[:1].upper() + text[1:])
    return ERROR.sub(error_link, text) + ('' if text.endswith(('.', '?', '!')) else '.')


def advice(issue: Issue) -> str:
    """What one can do, for a list: empty when that is nothing."""
    return '' if issue['do'] == 'nothing' else ' ' + sentence(re.sub('^nothing[.:] ', '', issue['do']))


def group(issue: Issue) -> str:
    """The group of the page where an issue stands."""
    return 'fault' if issue['hurts'] == 'print' and issue['when'].startswith(FAULT) else issue['hurts']


def address(issue: Issue) -> str:
    """Where a link finds an issue: at its heading, or at the mark in its line of a list."""
    return anchor(issue['id'] if group(issue) in SMALL else issue['title'])


def bullet(text: str, mark: str = '- ') -> str:
    """A point of a list in lines of the usual length."""
    return textwrap.fill(mark + text, 125, subsequent_indent=' ' * len(mark), break_long_words=False, break_on_hyphens=False)


def place(where: str) -> str:
    """A place of the list as a link, or in words when it lies in Creality's image or in a program that is not here."""
    if where.startswith('closed:'):
        program, file = where.split(':')[1:]
        return f'`{file}` in `{program}`' if file else f'`{program}`'
    name, _, line = where.rpartition(':')
    if where.startswith('image:'):
        return f"`{name.removeprefix('image:').rpartition('/')[2]}:{line}` in Creality's image"
    if '.md#' in where:
        return f'[{where.partition("#")[0].rpartition("/")[2]}](../../{where})'
    return f'[`{name.rpartition("/")[2]}:{line}`](../../{name}#L{line})'


def seen(issue: Issue, *columns: str) -> list[str]:
    """The short lines of an issue, one for each of these columns."""
    names = {'what': 'What you see', 'when': 'When', 'do': 'What to do'}
    said = issue | {'what': issue['what'].removeprefix('Security: '),  # the title has the word
                    'do': 'you can do nothing about it' if issue['do'] == 'nothing' else issue['do']}
    return [bullet(f'**{names[column]}:** {sentence(said[column])}') for column in columns if said[column]]


def for_programmers(issue: Issue, texts: dict[str, str]) -> list[str]:
    """The folded lines of an issue, and the kept text under them."""
    lines = [bullet(f'**Where:** {", ".join(map(place, issue["where"].split(" ")))}'), bullet(f'**How to mend it:** {sentence(issue["mend"])}')] \
        if issue['where'] else ['- **Where:** not said here, because somebody could use it against a printer.']
    if issue['reborn']:
        lines.append(bullet(f'**In a program of your own:** {sentence(issue["reborn"])}'))
    if issue['id'] in texts:
        lines += ['', f'<!-- text: {issue["id"]} -->\n{texts[issue["id"]]}<!-- end of the text -->']
    return lines


def folded(summary: str, lines: list[str]) -> list[str]:
    """Lines that show when somebody opens them."""
    return [f'<details><summary>{html.escape(summary, quote=False)}</summary>', '', *lines, '', '</details>', '']


def made(issues: list[Issue], texts: dict[str, str]) -> str:
    """The issues of a page, in each group in the order of the list."""
    groups = {name: [issue for issue in issues if group(issue) == name and not issue['with']] for name in [*LARGE, *SMALL]}
    groups['print'].sort(key=lambda issue: issue['when'].startswith('by hand'))  # few people meet those
    out: list[str] = []

    def behind(issue: Issue) -> list[str]:
        """All that is folded for an issue, with those that are told together with it."""
        lines = for_programmers(issue, texts)
        for other in issues:
            if other['with'] == issue['id']:
                lines += ['', f'**{other["title"]}** ({other["id"]})', '', *seen(other, 'what', 'when'), *for_programmers(other, texts)]
        return lines

    for name, (heading, word) in LARGE.items():
        out += [f'## {heading}', '', word, ''] if groups[name] else []
        for issue in groups[name]:
            names = ', '.join([issue['id'], *(other['id'] for other in issues if other['with'] == issue['id'])])
            out += [f'### {issue["title"]}', '', *seen(issue, 'what', 'when', 'do'), '', *folded(f'For programmers: {names}', behind(issue))]
    for name, (heading, word) in SMALL.items():
        if not groups[name]:
            continue
        out += [f'## {heading}', '', *([word, ''] if word else [])]
        for issue in groups[name]:
            out.append(bullet(f'<a name="{address(issue)}"></a>**{sentence(issue["title"])}**{advice(issue) if name != "nothing" else ""}'))
        each = [line for issue in groups[name]
                for line in folded(f'{issue["title"]} ({issue["id"]})', [*seen(issue, 'what', 'when'), *behind(issue)])]
        out += ['', *folded('More about each of these, also for programmers', each[:-1])]
    return '\n'.join(out)


def explained(issues: list[Issue], by_hand: str) -> str:
    """What a reader has to know for the advice on this page, and for its kept texts."""
    advised = ' '.join([*(issue['do'] for issue in issues), *re.findall(rf'(?i)\b{STOCK}\b', by_hand)]).lower()
    words = [bullet(text) for word, text in WORDS.items() if word in advised]
    return '\n'.join([bullet('The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).', ''),
                      *(['', f'### {WORDS_HEADING}', '', *words] if words else []), ''])


def pages_of_parts(pages: dict[str, str]) -> dict[str, str]:
    """Which page tells of a part."""
    found: dict[str, str] = {}
    for name, text in pages.items():
        marks = ISSUES.findall(text)
        if len(marks) != 1:
            raise PageError(f'{name}: the marks around the issues stand here {len(marks)} times, not once')
        for part in marks[0][1].split():
            if found.setdefault(part, name) != name:
                raise PageError(f'{part} stands on two pages: {found[part]} and {name}')
    return found


def leaders_of(issues: list[Issue]) -> dict[str, Issue]:
    """The issues with a heading or a line of their own, by id."""
    leaders = {issue['id']: issue for issue in issues if not issue['with']}
    if lost := [issue['id'] for issue in issues if issue['with'] and issue['with'] not in leaders]:
        raise PageError(f'told together with an issue that has no heading of its own: {", ".join(lost)}')
    return leaders


def with_short_list(name: str, text: str, leaders: dict[str, Issue], page_of: dict[str, str]) -> str:
    """The text of a page with its short list: the title of each issue as a link to where it stands, and what one can do."""
    allowed = {found: issue for found, issue in leaders.items() if issue['part'] in page_of}

    def made_list(found: re.Match[str]) -> str:
        names = found[2].split()
        if unknown := [other for other in names if other not in allowed]:
            raise PageError(f'no page has a heading for {", ".join(unknown)}')
        lines = []
        for number, issue in enumerate(map(allowed.__getitem__, names), 1):
            page = page_of[issue['part']]
            do = advice(issue).replace('the console', f'[the console](#{anchor(WORDS_HEADING)})') if page == name else advice(issue)
            lines.append(bullet(f'[{issue["title"]}]({"" if page == name else page}#{address(issue)}).{do}', f'{number}. '))
        return found[1] + '\n'.join(lines) + '\n' + found[4]

    return FIRST.sub(made_list, text)


def page_with(name: str, text: str, issues: list[Issue], leaders: dict[str, Issue], page_of: dict[str, str]) -> str:
    """The page as it should be, out of the page as it is."""
    def told_on(issue: Issue) -> str | None:
        return page_of.get(leaders[issue['with'] or issue['id']]['part'])

    mine = [issue for issue in issues if told_on(issue) == name]
    others = {issue['with']: leaders[issue['with']] for issue in issues if page_of.get(issue['part']) == name and told_on(issue) not in (name, None)}
    texts = {found[1]: found[2] for found in TEXT.finditer(text)}
    titles = {issue['id']: issue['title'] for issue in mine}
    if unknown := texts.keys() - titles.keys():
        raise PageError(f'a kept text belongs to no issue of this page: {", ".join(sorted(unknown))}')
    if bare := [name for name, title in titles.items() if not title]:
        raise PageError(f'no title in {LIST}: {", ".join(bare)}')
    headings = [anchor(title) for issue, title in titles.items() if issue in leaders]
    if len(set(headings)) != len(headings):
        raise PageError('two issues have the same title')

    links = [bullet(f'[{issue["title"]}]({page_of[issue["part"]]}#{address(issue)})') for issue in others.values()]
    told = '\n'.join(['', f'## {ELSEWHERE}', '', *links, '', '']) if links else ''
    text = ISSUES.sub(lambda found: f'{found[1]}\n{made(mine, texts)}{told}{found[4]}', text)
    text = EXPLAINED.sub(lambda found: found[1] + explained(mine, ' '.join(texts.values())) + found[3], text)
    return with_short_list(name, text, leaders, page_of)


def named(marks: list[str], known: dict[str, Issue]) -> set[str]:
    """The ids in some marks: each is an issue with a page, and stands there once."""
    names = collections.Counter(' '.join(marks).split())
    if wrong := sorted(name for name, times in names.items() if times > 1 or name not in known):
        raise PageError(f'no issue of a page, or named twice: {", ".join(wrong)}')
    return set(names)


def rules_page(text: str, issues: list[Issue], leaders: dict[str, Issue], page_of: dict[str, str]) -> tuple[str, list[str]]:
    """The page of the rules as it should be, and the issues that have no place on it."""
    known = {issue['id']: issue for issue in issues if leaders[issue['with'] or issue['id']]['part'] in page_of}

    def link(issue: Issue) -> str:
        leader = leaders[issue['with'] or issue['id']]
        return f'[{issue["title"]}]({page_of[leader["part"]]}#{address(leader)})'

    def behind(found: re.Match[str]) -> str:
        mine = [known[name] for name in found[2].split()]
        grave = [f'{number} {word}' for hurts, word in (('danger', 'dangerous'), ('print', 'can cost a print'))
                 if (number := sum(issue['hurts'] == hurts for issue in mine))]
        count = f'{len(mine)} issue{"s" * (len(mine) > 1)} behind it{": " * bool(grave)}{", ".join(grave)}'
        return found[1] + '\n'.join(folded(count, [bullet(link(issue)) for issue in mine])[:-1]) + '\n' + found[4]

    def missed(found: re.Match[str]) -> str:
        lines = []
        for number, issue in enumerate(map(known.__getitem__, found[2].split()), 1):
            wish = ' *Better:* ' + sentence(issue['reborn']) if issue['reborn'] else ''
            lines.append(bullet(f'{link(issue)}.{wish} *It takes:* {sentence(issue["mend"])}', f'{number}. '))
        return found[1] + '\n'.join(lines) + '\n' + found[4]

    left_out = named(LEFT_OUT.findall(text), known)
    ruled = named([found[1] for found in BEHIND.findall(text)], known) | left_out
    listed = named([found[1] for found in MISSED.findall(text)], known) | left_out
    loose = [issue['id'] for issue in issues
             if issue['reborn'] and issue['id'] not in ruled or issue['kind'] in ('better', 'feature') and issue['id'] not in listed]
    return MISSED.sub(missed, BEHIND.sub(behind, text)), loose


def main() -> int:
    if sys.argv[1:] not in ([], ['--check']):
        print(__doc__, file=sys.stderr)
        return 2
    head, *rows = [row.split('\t') for row in (ROOT / LIST).read_text(encoding='utf-8').splitlines()]
    issues = [dict(zip(head, row, strict=True)) for row in rows]
    folder = (ROOT / LIST).parent
    texts = {path.name: path.read_text(encoding='utf-8') for path in sorted(folder.glob('*.md'))}
    front, rules = texts.pop('README.md'), texts.pop(RULES)
    texts = {name: text for name, text in texts.items() if '<!-- issues: ' in text}
    name = LIST
    try:
        page_of = pages_of_parts(texts)
        leaders = leaders_of(issues)
        late = {}
        for name, old in texts.items():
            if (new := page_with(name, old, issues, leaders, page_of)) != old:
                late[name] = new
        name = 'README.md'
        if (new := with_short_list(name, front, leaders, page_of)) != front:
            late[name] = new
        name = RULES
        new, loose = rules_page(rules, issues, leaders, page_of)
        if new != rules:
            late[name] = new
    except PageError as error:
        print(f'{name}: {error}', file=sys.stderr)
        return 2
    for name, new in late.items():
        if sys.argv[1:]:
            print(f'{name} is not what {LIST} gives: run tools/issue_pages.py')
        else:
            (folder / name).write_text(new, encoding='utf-8')
            print(f'{name} written')
    if homeless := sorted({issue['part'] for issue in issues} - page_of.keys()):
        print(f'no page tells of {", ".join(homeless)}')
    if loose:
        print(f'{RULES} has no place for {", ".join(loose)}: write each id into the mark "behind" of its rule, one of the kinds better and feature into "missed" as well, or into "left out"')
    return 1 if (late or homeless or loose) and sys.argv[1:] else 0


if __name__ == '__main__':
    sys.exit(main())
