"""Unit verdicts over qk_diff's per-row results (qk_diff.md): MISMATCH, else NOTRUN when a row is, else SURVIVOR when a
label SURVIVED in every row, else REFUSED when a row is, else NOT_ALL_SITES_STUBBED when a call site of the unit's
stock listing never ran into its stubbed callee in any row, else PROVEN. usage: python3 -I qk_units.py [--millicode A-B]
[--listing FUNC=FILE]... [--reach RUNDIR]... [--landed ELF TABLE [--moved MAP RELOCATE VARIANT FUNCTIONS]] OUTPUT...
Exit 0 every unit PROVEN, 1 a MISMATCH, SURVIVOR or NOT_ALL_SITES_STUBBED, else 2: a NOTRUN or REFUSED unit, a
would-be PROVEN one without its listing, reach or landed defsyms, a usage error, or an input not written whole."""
import ast
import hashlib
import os
import re
import stat
import subprocess
import sys
from dataclasses import dataclass, field

USAGE = ('usage: python3 -I tests/firmware/fn_diff/qk_units.py [--millicode A-B] [--listing FUNC=FILE]... '
         '[--reach RUNDIR]... [--landed ELF TABLE [--moved MAP RELOCATE VARIANT FUNCTIONS]] OUTPUT...')
DEFSYMS = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'qk_defsyms.sh')
MAP = re.compile(r'MAP ([0-9a-f]{64}|none)')
TABLE = re.compile(r'TABLE ([0-9a-f]{64})((?: \S+#\d{1,9})*)')
CAP = 64 << 20
LINE_CAP = 1 << 20
TOP = 0xf0020000
ROW = re.compile(r'ROW (\S+)#(\d{1,9}) (PROVEN|MISMATCH|SURVIVOR|REFUSED) \((\d{1,9}) mutants, (\d{1,9}) survived\)')
NOTRUN = re.compile(r'ROW (\S+)#(\d{1,9}) NOTRUN \(.*\)')
MUTANT = re.compile(r'MUTANT (\S+)#(\d{1,9}) (.+?): (SURVIVED|KILLED .*|SKIPPED killed in (\S+)#(\d{1,9}))')
INSN = re.compile(r' *([0-9a-f]{1,8}):\s+([0-9a-f]{4}|[0-9a-f]{8})\s+([a-z][a-z0-9.]*)\s*(.*)')
TARGET = re.compile(r'(?:[a-z][a-z0-9]*, )?0x([0-9a-f]{1,8})\b')
PLAN = re.compile(r'ROW (\S+)#(\d{1,9}) (\[.*\]|\(\[.*\]\))')
STOCK = re.compile(r'R stock (\S+)#(\d{1,9})\.\d{1,9} .*')
SITES = re.compile(r' sites=(\S+)')
PAIR = re.compile(r'(\d{1,4})@([0-9a-f]{1,8})')
SPAN = re.compile(r'(?:0x)?([0-9a-f]{1,8})-(?:0x)?([0-9a-f]{1,8})')
DEF = re.compile(r'([^=\s]+)=0x([0-9a-f]{1,16})')
UNIT = re.compile(r'fn(?:22)?_([0-9a-f]{5})')
ADDR = re.compile(r'0x([0-9a-f]{1,8})')
SYM = re.compile(r'([0-9a-f]{8,16}) ([A-Za-z]) (\S+)')


class Bad(Exception):
    """An input that is not its writer's whole output, named by its file and line."""


class Usage(Bad):
    """Arguments this tool does not take."""


@dataclass
class Row:
    """One row's verdict ('' until its ROW line), its mutants (label to SURVIVED) and the labels qk_diff
    --skip-killed-across-rows skipped there (label to the identity of the earlier row named as their killer)."""
    verdict: str = ''
    mutants: dict[str, bool] = field(default_factory=dict)
    skipped: dict[str, tuple[str, str, int]] = field(default_factory=dict)


@dataclass
class Listing:
    """A unit's stock range [lo, hi) and its call sites: address to (length, direct callee or None, tail call)."""
    lo: int
    hi: int
    sites: dict[int, tuple[int, int | None, bool]]


@dataclass
class Reach:
    """One row's stubs in qk_diff's order (each its 'at' addresses) and the (stub, ra) pairs its stock runs left."""
    stubs: list[list[int]]
    pairs: set[tuple[int, int]] = field(default_factory=set)
    seen: bool = False


def opened(path):
    """A binary reader of a regular file; another kind (a FIFO, a directory) or an OS error is refused."""
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
    except OSError as e:
        raise Bad(f'{path}: {e.strerror}') from e
    try:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise Bad(f'{path}: not a regular file')
        return os.fdopen(os.dup(fd), 'rb')
    except OSError as e:
        raise Bad(f'{path}: {e.strerror}') from e
    finally:
        os.close(fd)


def blob(path):
    """The bytes of a regular file of at most CAP bytes."""
    with opened(path) as f:
        try:
            data = f.read(CAP + 1)
        except OSError as e:
            raise Bad(f'{path}: {e.strerror}') from e
    if len(data) > CAP:
        raise Bad(f'{path}: longer than {CAP} bytes')
    return data


def read(path):
    """The text of a regular file of at most CAP bytes, in UTF-8."""
    try:
        return blob(path).decode('utf-8')
    except UnicodeDecodeError as e:
        raise Bad(f'{path}: not UTF-8 at byte {e.start}') from e


def map_of(path, text):
    """The sha256 of the defsyms a qk_diff output says it mapped by (its MAP line), 'none', or None without one."""
    found = [line for line in text.splitlines() if line.startswith('MAP ')]
    if not found:
        return None
    m = MAP.fullmatch(found[0])
    if len(found) > 1 or not m:
        raise Bad(f'{path}: a MAP line qk_diff does not write, or more than one')
    return m[1]


def landed(elf, table):
    """(defsyms, ELF, table) sha256s and the defsyms text, qk_defsyms.sh's output over the landed ELF and its table."""
    sums = [hashlib.sha256(blob(path)).hexdigest() for path in (elf, table)]
    try:
        r = subprocess.run(['bash', DEFSYMS, elf, table], capture_output=True, timeout=300)
    except (OSError, subprocess.SubprocessError) as e:
        raise Bad(f'qk_defsyms.sh {elf} {table}: {e}') from e
    if r.returncode != 0:
        raise Bad(f'qk_defsyms.sh {elf} {table}: exit {r.returncode}: '
                  f'{r.stderr.decode("utf-8", "replace").strip()[-200:]!r}')
    return hashlib.sha256(r.stdout).hexdigest(), sums[0], sums[1], r.stdout.decode('utf-8', 'replace')


def defs(where, text):
    """NAME to address over a defsyms text (qk_defsyms.sh's NAME=0xADDR lines); another line or a name twice is
    refused."""
    out = {}
    for n, line in enumerate(text.splitlines(), 1):
        m = DEF.fullmatch(line)
        if not m or m[1] in out:
            raise Bad(f'{where}:{n}: not a defsyms line, or a name twice')
        out[m[1]] = int(m[2], 16)
    return out


def moved_units(path, variant):
    """The units a relocate table (unit, variant, target, ...; its header and '#' lines skipped) moves for variant: its
    rows whose target is not grow (a grown unit stays at its stock address)."""
    units = set()
    for n, line in enumerate(read(path).splitlines(), 1):
        if not line or line.startswith('#') or line.startswith('unit\t'):
            continue
        cols = line.split('\t')
        if len(cols) < 3 or not UNIT.fullmatch(cols[0]) or cols[1] not in ('23', '22'):
            raise Bad(f'{path}:{n}: not a relocate row')
        if cols[1] == variant and cols[2] != 'grow':
            units.add(cols[0])
    return units


def globals_of(obj):
    """(value, llvm-nm type, name) of each global symbol an object defines (llvm-nm --defined-only -g)."""
    blob(obj)
    try:
        r = subprocess.run(['llvm-nm', '--defined-only', '-g', obj], capture_output=True, timeout=60)
    except (OSError, subprocess.SubprocessError) as e:
        raise Bad(f'llvm-nm {obj}: {e}') from e
    if r.returncode != 0:
        raise Bad(f'llvm-nm {obj}: exit {r.returncode}')
    out = []
    for line in r.stdout.decode('utf-8', 'replace').splitlines():
        m = SYM.fullmatch(line)
        if not m:
            raise Bad(f'llvm-nm {obj}: {line[:80]!r} is not a symbol line')
        out.append((int(m[1], 16), m[2], m[3]))
    return out


def entry_of(syms):
    """(entry, '') when an object's only global text symbol (llvm-nm type T or W) is T at value 0, else (None, why)."""
    text = [s for s in syms if s[1] in ('T', 'W')]
    if len(text) != 1:
        return None, f'object has no entry: {len(text)} global text symbols ({", ".join(s[2] for s in text) or "none"})'
    v, t, n = text[0]
    if t != 'T' or v != 0:
        return None, f'only global text symbol {n} is {t} at value {v:#x}'
    return n, ''


def unit_rows(path):
    """Each unit's addresses in a function table (unit, address, ...; its header line first), read whole."""
    lines = read(path).splitlines()
    if not lines or not lines[0].startswith('unit\taddress'):
        raise Bad(f'{path}: not a function table (no unit<TAB>address header)')
    rows = {}
    for n, line in enumerate(lines[1:], 2):
        cols = line.split('\t')
        if len(cols) < 2 or not UNIT.fullmatch(cols[0]) or not ADDR.fullmatch(cols[1]):
            raise Bad(f'{path}:{n}: not a function row')
        rows.setdefault(cols[0], []).append(int(cols[1], 16))
    return rows


def stock_of(rows, unit, path):
    """(the unit's stock address, '') from its one row in the function table at path, else (None, why)."""
    addrs = rows.get(unit, [])
    if not addrs:
        return None, f'has no row in {path}'
    if len(addrs) > 1:
        return None, f'has {len(addrs)} rows in {path}'
    return addrs[0], ''


def moved_callees(elf, landed_text, moved):
    """(name, unit, stock address) of each name MAP puts elsewhere than the landed defsyms, every one the entry of the
    object beside the landed ELF of a unit RELOCATE moves for VARIANT, at that unit's address in FUNCTIONS, the
    variant's function table (never the hex in its name); any other difference is refused."""
    path, relocate, variant, functions = moved
    mine, theirs = defs(path, read(path)), defs('the landed defsyms', landed_text)
    rows = unit_rows(functions)
    owner, entries = {}, {}
    for unit in sorted(moved_units(relocate, variant)):
        syms = globals_of(os.path.join(os.path.dirname(elf), unit + '.o'))
        entries[unit] = entry_of(syms)
        for _, _, name in syms:
            owner.setdefault(name, unit)
    found = []
    for name in sorted(mine.keys() | theirs.keys()):
        if mine.get(name) == theirs.get(name):
            continue
        if name not in mine or name not in theirs:
            raise Bad(f'{name} is not in both {path} and the landed defsyms')
        unit = owner.get(name)
        if unit is None:
            raise Bad(f'{name} differs from the landed defsyms, and no unit {relocate} moves for {variant} defines it')
        entry, why = entries[unit]
        if entry is None:
            raise Bad(f'{name} differs from the landed defsyms, and its unit {unit}\'s {why}')
        if name != entry:
            raise Bad(f'{name} differs from the landed defsyms, and is not its unit {unit}\'s entry {entry}')
        stock, why = stock_of(rows, unit, functions)
        if stock is None:
            raise Bad(f'{name} differs from the landed defsyms, and its unit {unit} {why}')
        if mine[name] != stock:
            raise Bad(f'{name} at 0x{mine[name]:x} in {path}, not at its unit {unit}\'s stock address 0x{stock:05x}')
        found.append((name, unit, stock))
    return found


def provenance(unit, land, maps, moved):
    """The UNIT line's ', defsyms D = elf E + table T' when every output mapped by the landed defsyms, or by --moved's
    MAP when that differs only in moved callees (named: ', moved callees at stock: NAME=0xADDR (UNIT)'); a PROVEN unit
    is refused without --landed or with any other MAP."""
    if land is None:
        raise Bad(f'{unit}: PROVEN by its rows but REFUSED: no --landed names its variant\'s landed ELF and table')
    defsyms, elf, table, text = landed(*land)
    callees = None
    for path, m in maps.items():
        if m == defsyms:
            continue
        if moved and m == hashlib.sha256(blob(moved[0])).hexdigest():
            if callees is None:
                try:
                    callees = moved_callees(land[0], text, moved)
                except Bad as e:
                    raise Bad(f'{unit}: PROVEN by its rows but REFUSED: {path} mapped by {m}: {e}') from e
            continue
        raise Bad(f'{unit}: PROVEN by its rows but REFUSED: {path} mapped by {m or "no MAP line"}, not by the '
                  f'defsyms {defsyms[:8]} of {land[0]} ({elf[:8]}) and {land[1]} ({table[:8]})')
    stamp = f', defsyms {defsyms[:8]} = elf {elf[:8]} + table {table[:8]}'
    if callees:
        stamp += ', moved callees at stock: ' + ', '.join(f'{name}=0x{s:05x} ({u})' for name, u, s in callees)
    return stamp


def lines(path):
    """The lines of a regular file one by one, each at most LINE_CAP bytes, in UTF-8 (results files run long)."""
    with opened(path) as f:
        for n, raw in enumerate(iter(lambda: f.readline(LINE_CAP + 1), b''), 1):
            if len(raw) > LINE_CAP:
                raise Bad(f'{path}:{n}: a line longer than {LINE_CAP} bytes')
            try:
                yield n, raw.decode('utf-8').rstrip('\n')
            except UnicodeDecodeError as e:
                raise Bad(f'{path}:{n}: not UTF-8 at byte {e.start}') from e


def tag(key):
    """A row's identity as sum8:function#number, '-' for the sum of a run that named no TABLE."""
    return f'{key[0][:8]}:{key[1]}#{key[2]}'


def table_keys(where, numbered):
    """function#number to the sum of the row table it came from, by a run's TABLE lines (none before qk_diff wrote
    them: an empty map, every row's sum '-')."""
    keys = {}
    for n, line in numbered:
        if not line.startswith('TABLE '):
            continue
        if not (m := TABLE.fullmatch(line)):
            raise Bad(f'{where}:{n}: a TABLE line qk_diff does not write')
        for k in m[2].split():
            name, num = k.rsplit('#', 1)
            if (name, int(num)) in keys:
                raise Bad(f'{where}:{n}: {k} named twice in TABLE lines')
            keys[(name, int(num))] = m[1]
    return keys


def identity(tables, name, num, where):
    """The (table sum, function, number) of row name#num in a run with these TABLE keys; a row they miss is refused."""
    if tables and (name, int(num)) not in tables:
        raise Bad(f'{where}: {name}#{num} is in none of its TABLE lines')
    return tables.get((name, int(num)), '-'), name, int(num)


def row_of(rows, mine, key, where):
    """The open row of this file with that identity; one an earlier file holds, or one past its ROW line, is
    refused."""
    if key not in rows:
        rows[key] = Row()
        mine[key] = None
    elif key not in mine:
        raise Bad(f'{where}: {tag(key)} is in an earlier file too')
    if rows[key].verdict:
        raise Bad(f'{where}: {tag(key)} has a line after its ROW line')
    return rows[key]


def parse(path, text, rows):
    """Add the file's rows to rows, keyed (table sum, function, row number); qk_diff prints a row's MUTANT lines before
    its ROW."""
    numbered = list(enumerate(text.splitlines(), 1))
    mine, tables = {}, table_keys(path, numbered)
    for n, line in numbered:
        where = f'{path}:{n}'
        if line.startswith('MUTANT '):
            m = MUTANT.fullmatch(line)
            if not m:
                raise Bad(f'{where}: a MUTANT line qk_diff does not write')
            row = row_of(rows, mine, identity(tables, m[1], m[2], where), where)
            if m[3] in row.mutants or m[3] in row.skipped:
                raise Bad(f'{where}: {m[1]}#{m[2]} has mutant {m[3]!r} twice')
            if m[5]:
                row.skipped[m[3]] = (tables.get((m[5], int(m[6])), '-'), m[5], int(m[6]))
            else:
                row.mutants[m[3]] = m[4] == 'SURVIVED'
        elif line.startswith('ROW '):
            m = ROW.fullmatch(line) or NOTRUN.fullmatch(line)
            if not m:
                raise Bad(f'{where}: a ROW line qk_diff does not write')
            row = row_of(rows, mine, identity(tables, m[1], m[2], where), where)
            if m.re is NOTRUN:
                if row.mutants or row.skipped:
                    raise Bad(f'{where}: {m[1]}#{m[2]} is NOTRUN after MUTANT lines')
                row.verdict = 'NOTRUN'
                continue
            got = (len(row.mutants) + len(row.skipped), sum(row.mutants.values()))
            if (int(m[4]), int(m[5])) != got:
                raise Bad(f'{where}: {m[1]}#{m[2]} counts {m[4]} mutants, {m[5]} survived; its MUTANT lines {got[0]}, '
                          f'{got[1]}')
            row.verdict = m[3]
    if not mine:
        raise Bad(f'{path}: no ROW line')
    cut = [tag(key) for key in mine if not rows[key].verdict]
    if cut:
        raise Bad(f'{path}: no ROW line for {", ".join(cut)} (cut short)')


def listing(path, text, millicode):
    """The range and call sites of a unit's cut stock listing (llvm-objdump): every link call, and every direct jump
    out of the range into no millicode routine (a tail call)."""
    insns = [(int(m[1], 16), len(m[2]) // 2, m[3], m[4]) for m in map(INSN.fullmatch, text.splitlines()) if m]
    if not insns:
        raise Bad(f'{path}: no instruction line')
    lo, hi = insns[0][0], insns[-1][0] + insns[-1][1]
    sites = {}
    for at, size, op, args in insns:
        rd = args.split(', ')[0] if ', ' in args else 'ra'
        t = TARGET.match(args)
        if op == 'jalr' and rd == 'ra':
            sites[at] = (size, None, False)
        elif t and op == 'jal' and rd == 'ra':
            sites[at] = (size, int(t[1], 16), False)
        elif t and op == 'j' and not lo <= int(t[1], 16) < hi and not millicode[0] <= int(t[1], 16) < millicode[1]:
            sites[at] = (size, int(t[1], 16), True)
    return Listing(lo, hi, sites)


def stubs_of(where, text):
    """The 'at' address lists of a plan ROW line's stubs, in qk_diff's order: its list, or the first of the (stubs,
    seqs) pair qk_diff writes since its seq@ fills."""
    try:
        value = ast.literal_eval(text)
    except (ValueError, TypeError, SyntaxError, MemoryError, RecursionError) as e:
        raise Bad(f'{where}: a stub list qk_diff does not write ({type(e).__name__})') from e
    if isinstance(value, tuple) and len(value) == 2 and isinstance(value[1], list):
        value = value[0]
    if not isinstance(value, list) or not all(isinstance(s, dict) and isinstance(s.get('at'), list) and s['at']
                                              and all(type(a) is int for a in s['at']) for s in value):
        raise Bad(f'{where}: a stub list qk_diff does not write')
    return [s['at'] for s in value]


def read_reach(rundir, reach):
    """Add a qk_diff run's rows to reach: their stubs from plan.txt, the pairs of each stock R line from results.txt."""
    plan, results = os.path.join(rundir, 'plan.txt'), os.path.join(rundir, 'results.txt')
    named = os.path.join(rundir, 'tables.txt')
    tables = table_keys(named, lines(named)) if os.path.lexists(named) else {}
    mine = {}
    for n, line in lines(plan):
        if line.startswith('ROW ') and (m := PLAN.fullmatch(line)):
            key, stubs = identity(tables, m[1], m[2], f'{plan}:{n}'), stubs_of(f'{plan}:{n}', m[3])
            if key in reach and reach[key].stubs != stubs:
                raise Bad(f'{plan}:{n}: {tag(key)} with other stubs than its earlier ROW line')
            mine[(m[1], int(m[2]))] = reach.setdefault(key, Reach(stubs))
    for n, line in lines(results):
        if not line.startswith('R stock '):
            continue
        m, s = STOCK.fullmatch(line), SITES.search(line)
        if not m or (m[1], int(m[2])) not in mine:
            raise Bad(f'{results}:{n}: a stock R line for no row of its plan.txt')
        if not s:
            continue
        row = mine[(m[1], int(m[2]))]
        pairs = [] if s[1] == '-' else s[1].split(',')
        for p in pairs:
            q = PAIR.fullmatch(p)
            if not q or int(q[1]) >= len(row.stubs):
                raise Bad(f'{results}:{n}: {p!r} names no stub of {m[1]}#{m[2]}')
            row.pairs.add((int(q[1]), int(q[2], 16)))
        row.seen = True


def stubbed(name, lst, row):
    """The listing's sites this row ran into a stub: a link call whose return address the stub saw and whose callee
    it is (an indirect call's any), or a tail call to the stub's address seen with the top level's ra."""
    ends = {at + n: at for at, (n, _, tail) in lst.sites.items() if not tail}
    got = set()
    for si, ra in sorted(row.pairs):
        at = row.stubs[si]
        if ra == TOP:
            got.update(s for s, (_, to, tail) in lst.sites.items() if tail and to in at)
        elif lst.lo < ra <= lst.hi:
            if ra not in ends:
                raise Bad(f'{name}: a stub returns to {ra:#x}, inside the listing but after no call of it')
            callee = lst.sites[ends[ra]][1]
            if callee is None or callee in at:
                got.add(ends[ra])
    return got


def judge(rows, listings, reach):
    """Per function (name, verdict, counts, its rows by identity): MISMATCH, NOTRUN, SURVIVOR, REFUSED,
    NOT_ALL_SITES_STUBBED or PROVEN, first wins."""
    units = {}
    for key, row in rows.items():
        units.setdefault(key[1], []).append((key, row))
    out = []
    for name, group in units.items():
        for key, row in group:
            for label, by in row.skipped.items():
                killer = rows.get(by)
                if by[1] != name or by[2] >= key[2] or killer is None or killer.mutants.get(label) is not False:
                    raise Bad(f'{tag(key)}: {label!r} SKIPPED as killed in {tag(by)}, which is not an earlier row '
                              f'of the unit that killed it')
        labels = list(dict.fromkeys(label for _, row in group for label in row.mutants))
        # A row that did not run a label cannot have killed it: it counts as SURVIVED there (fail closed).
        every = [label for label in labels if all(row.mutants.get(label, True) for _, row in group)]
        mismatch = sum(row.verdict == 'MISMATCH' for _, row in group)
        notrun = sum(row.verdict == 'NOTRUN' for _, row in group)
        refused = sum(row.verdict == 'REFUSED' for _, row in group)
        verdict = ('MISMATCH' if mismatch else 'NOTRUN' if notrun else 'SURVIVOR' if every else 'REFUSED' if refused
                   else 'PROVEN')
        counts = (f'rows {len(group)}, MISMATCH rows {mismatch}, NOTRUN rows {notrun}, '
                  + (f'REFUSED rows {refused}, ' if refused else '')
                  + f'labels {len(labels)}, SURVIVED in every row {len(every)}'
                  + (f' ({"; ".join(every)})' if every else ''))
        if verdict == 'PROVEN':
            verdict, counts = sites_verdict(name, [key for key, _ in group], listings, reach, counts)
        out.append((name, verdict, counts, [key for key, _ in group]))
    return out


def sites_verdict(name, keys, listings, reach, counts):
    """PROVEN when every call site of the listing ran into its stub in some row, else NOT_ALL_SITES_STUBBED naming the
    missing ones; no listing, or a row without reach, is refused."""
    if name not in listings:
        raise Bad(f'{name}: PROVEN by its rows but no --listing gives its call sites')
    lst, got = listings[name], set()
    for key in keys:
        if not (row := reach.get(key)) or not row.seen:
            raise Bad(f'{tag(key)}: PROVEN by its rows but no --reach run holds its stock sites')
        got |= stubbed(name, lst, row)
    missing = sorted(set(lst.sites) - got)
    counts += f', call sites {len(lst.sites)}, stubbed {len(lst.sites) - len(missing)}'
    if not missing:
        return 'PROVEN', counts
    named = [f'{at:#x} {"tail" if lst.sites[at][2] else "call"} '
             + ('indirect' if lst.sites[at][1] is None else f'{lst.sites[at][1]:#x}') for at in missing]
    return 'NOT_ALL_SITES_STUBBED', counts + f' (missing {"; ".join(named)})'


def options(argv):
    """The millicode range, listings by function, reach dirs, the landed (ELF, table) and the moved (MAP, RELOCATE,
    VARIANT, FUNCTIONS) before the outputs, then the outputs."""
    millicode, listings, dirs, land, moved = (0, 0), {}, [], None, None
    while argv and argv[0].startswith('--'):
        if argv[0] == '--landed':
            if len(argv) < 3 or land:
                raise Usage('--landed takes one ELF and one TABLE, once')
            land, argv = (argv[1], argv[2]), argv[3:]
            continue
        if argv[0] == '--moved':
            if len(argv) < 5 or moved or argv[3] not in ('23', '22'):
                raise Usage('--moved takes one MAP, one RELOCATE, one VARIANT (23 or 22) and one FUNCTIONS, once')
            moved, argv = (argv[1], argv[2], argv[3], argv[4]), argv[5:]
            continue
        if len(argv) < 2:
            raise Usage(f'{argv[0]} without its value')
        opt, value, argv = argv[0], argv[1], argv[2:]
        if opt == '--millicode' and (m := SPAN.fullmatch(value)) and int(m[1], 16) <= int(m[2], 16):
            millicode = (int(m[1], 16), int(m[2], 16))
        elif opt == '--listing' and '=' in value and value.split('=', 1)[0] not in listings:
            listings[value.split('=', 1)[0]] = value.split('=', 1)[1]
        elif opt == '--reach':
            dirs.append(value)
        else:
            raise Usage(f'{opt} {value!r}: not an option of this tool, a bad range, or a function listed twice')
    if moved and not land:
        raise Usage('--moved only beside --landed')
    if not argv:
        raise Usage('no qk_diff output')
    return millicode, listings, dirs, land, moved, argv


def main(argv):
    """Exit 0 every unit PROVEN, 1 a MISMATCH, SURVIVOR or NOT_ALL_SITES_STUBBED, else 2 (qk_diff's sense)."""
    rows, reach, maps = {}, {}, {}
    try:
        millicode, paths, dirs, land, moved, outputs = options(argv)
        listings = {name: listing(path, read(path), millicode) for name, path in paths.items()}
        for d in dirs:
            read_reach(d, reach)
        for path in outputs:
            text = read(path)
            maps[path] = map_of(path, text)
            parse(path, text, rows)
        units = judge(rows, listings, reach)
        proven = [name for name, verdict, _, _ in units if verdict == 'PROVEN']
        stamp = provenance(proven[0], land, maps, moved) if proven else ''
    except Bad as e:
        print(f'qk_units.py: {e}', file=sys.stderr)
        if isinstance(e, Usage):
            print(USAGE, file=sys.stderr)
        return 2
    for name, verdict, counts, keys in units:
        print(f'UNIT {name} {verdict}: {counts}{stamp if verdict == "PROVEN" else ""}')
        print(f'ROWS {name}: {" ".join(tag(key) for key in keys)}')
    verdicts = {verdict for _, verdict, _, _ in units}
    if verdicts & {'MISMATCH', 'SURVIVOR', 'NOT_ALL_SITES_STUBBED'}:
        return 1
    return 2 if verdicts & {'NOTRUN', 'REFUSED'} else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
