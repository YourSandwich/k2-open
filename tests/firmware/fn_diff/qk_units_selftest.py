"""Check qk_units.py on synthetic qk_diff outputs, stock listings and runs: each case must end with its unit verdicts
and exit code.

usage: python3 -I tests/firmware/fn_diff/qk_units_selftest.py [TOOL]   (exit 0 every check holds, 1 one fails). TOOL is
         qk_units.py beside this file unless given (a mutant's copy); scratch under $TMPDIR.
"""
import hashlib
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
BNE, ENTRY = 'bne at 0x40010', 'entry'
MILLI = ['--millicode', '0x3220-0x3280']
# f at 0x100: a millicode save, a direct call (ra 0x108), an indirect call (ra 0x10a), a jump inside, a tail call
# to 0x300, a millicode restore tail, ret. Only the lengths, mnemonics and operands are read.
CALLS = ['     100: 120000ef     \tjal\tt0, 0x3220 <.text+0x220>', '     104: 0fc000ef     \tjal\t0x200 <.text+0x200>',
         '     108: 9782         \tjalr\ta5', '     10a: 0040006f     \tj\t0x10e <.text+0x10e>',
         '     10e: 3f20006f     \tj\t0x300 <.text+0x300>', '     112: 1500006f     \tj\t0x3260 <.text+0x260>',
         '     116: 8082         \tret']
LEAF = ['     100: 8082         \tret']
STUBS = "[{'at': [512], 'args': []}, {'at': [768], 'args': []}, {'at': [4026663168], 'args': []}]"
ALL = '0@108,1@f0020000,2@10a'


def row(key, verdict, mutants):
    """qk_diff's lines for one row: its mutants as (label, survived 0/1 or 'skip:f#r', skipped as killed in f#r),
    then its ROW line."""
    lines = [f'IDENTITY {key}: stock twice equal over 16 cases',
             f'{"MISMATCH" if verdict == "MISMATCH" else "EQUAL"} {key} stock 0x100 ours 0x40000: 16 cases']
    lines += [f'MUTANT {key} {label}: ' + (f'SKIPPED killed in {s[5:]}' if isinstance(s, str) else 'SURVIVED' if s
                                           else f'KILLED case {key}.0: ram at 20006000:00:01') for label, s in mutants]
    return lines + [f'ROW {key} {verdict} ({len(mutants)} mutants, {sum(s == 1 for _, s in mutants)} survived)']


def run(rows, stubs='[]', tables=()):
    """A qk_diff run dir as (plan.txt, results.txt, tables.txt) lines: rows as (key, sites field or None), one case
    each; no tables.txt when tables is empty."""
    return ([f'ROW {key} {stubs}' for key, _ in rows],
            [f'R stock {key}.0 PC=f0020004 n=9' + ('' if sites is None else f' sites={sites}') for key, sites in rows],
            list(tables))


def rowonly(files):
    """For the cases about rows only: a leaf listing per function and one run with no stub called in any row."""
    keys = list(dict.fromkeys(line.split()[1] for lines in files for line in lines if line.startswith('ROW ')))
    return {'listings': {key.split('#')[0]: LEAF for key in keys}, 'runs': [run([(key, '-') for key in keys])]}


F1 = row('f#1', 'PROVEN', [(ENTRY, 0)])
TA, TB = 'a' * 64, 'b' * 64
# (what it shows, files, extra: None for rowonly or {'opts', 'listings', 'runs'}, exit, UNIT verdicts, a text)
CASES = [
    ('a label surviving one row only is PROVEN', [row('f#1', 'SURVIVOR', [(ENTRY, 0), (BNE, 1)])
                                                  + row('f#2', 'PROVEN', [(ENTRY, 0), (BNE, 0)])],
     None, 0, ['PROVEN'], 'SURVIVED in every row 0'),
    ('a label surviving every row is SURVIVOR', [row('f#1', 'SURVIVOR', [(ENTRY, 0), (BNE, 1)])
                                                 + row('f#2', 'SURVIVOR', [(ENTRY, 0), (BNE, 1)])],
     None, 1, ['SURVIVOR'], f'SURVIVED in every row 1 ({BNE})'),
    ('a label skipped as killed in an earlier row counts killed once', [row('f#1', 'SURVIVOR', [(ENTRY, 0), (BNE, 1)])
                                                                      + row('f#2', 'PROVEN',
                                                                            [(ENTRY, 'skip:f#1'), (BNE, 0)])],
     None, 0, ['PROVEN'], 'labels 2, SURVIVED in every row 0'),
    ('a SKIPPED label whose named row did not kill it is refused', [row('f#1', 'SURVIVOR', [(ENTRY, 1), (BNE, 0)])
                                                                    + row('f#2', 'PROVEN',
                                                                          [(ENTRY, 'skip:f#1'), (BNE, 0)])],
     None, 2, [], 'which is not an earlier row of the unit that killed it'),
    ('a SKIPPED label naming a later row is refused', [row('f#1', 'PROVEN', [(ENTRY, 'skip:f#2'), (BNE, 0)])
                                                       + row('f#2', 'PROVEN', [(ENTRY, 0), (BNE, 0)])],
     None, 2, [], 'which is not an earlier row of the unit that killed it'),
    ('a label a row did not run counts as SURVIVED there', [row('f#1', 'SURVIVOR', [(BNE, 1)])
                                                            + row('f#2', 'PROVEN', [])],
     None, 1, ['SURVIVOR'], f'SURVIVED in every row 1 ({BNE})'),
    ('a MISMATCH row makes the unit MISMATCH over a survivor', [row('f#1', 'MISMATCH', [(BNE, 1)])
                                                                + row('f#2', 'SURVIVOR', [(BNE, 1)])],
     None, 1, ['MISMATCH'], 'MISMATCH rows 1'),
    ('a NOTRUN row makes the unit NOTRUN', [row('f#1', 'PROVEN', [(ENTRY, 0)]) + ['ROW f#2 NOTRUN (ret n)']],
     None, 2, ['NOTRUN'], 'NOTRUN rows 1'),
    ('a REFUSED row makes the unit REFUSED, never PROVEN', [row('f#1', 'PROVEN', [(ENTRY, 0)])
                                                            + row('f#2', 'REFUSED', [(ENTRY, 0)])],
     None, 2, ['REFUSED'], 'NOTRUN rows 0, REFUSED rows 1, labels 1'),
    ('a label surviving every row is SURVIVOR over a REFUSED row', [row('f#1', 'REFUSED', [(BNE, 1)])
                                                                    + row('f#2', 'SURVIVOR', [(BNE, 1)])],
     None, 1, ['SURVIVOR'], 'REFUSED rows 1'),
    ('units print in order and the worst decides the exit', [row('g#1', 'PROVEN', [(ENTRY, 0)])
                                                             + row('h#1', 'SURVIVOR', [(ENTRY, 1)])],
     None, 1, ['PROVEN', 'SURVIVOR'], 'UNIT h SURVIVOR'),
    ('rows of one unit join across files', [row('f#1', 'SURVIVOR', [(BNE, 1)]), row('f#2', 'PROVEN', [(BNE, 0)])],
     None, 0, ['PROVEN'], 'rows 2'),
    ('rows of runs that named no TABLE keep their keys, each named with -', [row('f#1', 'SURVIVOR', [(BNE, 1)]),
                                                                           row('f#2', 'PROVEN', [(BNE, 0)])],
     None, 0, ['PROVEN'], 'ROWS f: -:f#1 -:f#2'),
    ('one key from two distinct tables joins, each row named by its table sum',
     [[f'TABLE {TA} f#1'] + row('f#1', 'SURVIVOR', [(ENTRY, 0), (BNE, 1)]),
      [f'TABLE {TB} f#1'] + row('f#1', 'PROVEN', [(ENTRY, 0), (BNE, 0)])],
     {'listings': {'f': LEAF}, 'runs': [run([('f#1', '-')], tables=[f'TABLE {TA} f#1']),
                                        run([('f#1', '-')], tables=[f'TABLE {TB} f#1'])]},
     0, ['PROVEN'], f'ROWS f: {TA[:8]}:f#1 {TB[:8]}:f#1'),
    ('one table in two files is a duplicate and refused', [[f'TABLE {TA} f#1'] + F1, [f'TABLE {TA} f#1'] + F1],
     {'listings': {'f': LEAF}, 'runs': [run([('f#1', '-')], tables=[f'TABLE {TA} f#1'])]},
     2, [], f'{TA[:8]}:f#1 is in an earlier file too'),
    ('a row its TABLE lines do not name is refused', [[f'TABLE {TA} f#2'] + F1],
     None, 2, [], 'f#1 is in none of its TABLE lines'),
    ('a key two TABLE lines name is refused', [[f'TABLE {TA} f#1', f'TABLE {TB} f#1'] + F1],
     None, 2, [], 'f#1 named twice in TABLE lines'),
    ('a row cut short is refused', [F1 + row('f#2', 'PROVEN', [(ENTRY, 0)])[:-1]],
     None, 2, [], 'no ROW line for -:f#2 (cut short)'),
    ('counts that disagree are refused', [F1[:-1] + ['ROW f#1 PROVEN (2 mutants, 0 survived)']],
     None, 2, [], 'counts 2 mutants'),
    ('a row in two files is refused', [row('f#1', 'PROVEN', []), row('f#1', 'PROVEN', [])],
     None, 2, [], 'in an earlier file too'),
    ("a ROW line qk_diff does not write is refused", [["ROW f#1 [{'at': [256]}]"]],
     None, 2, [], 'a ROW line qk_diff does not write'),
    ('a file without a ROW line is refused', [[]], None, 2, [], 'no ROW line'),
    ('every call site under its stub is PROVEN', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', ALL)], STUBS)]},
     0, ['PROVEN'], 'call sites 3, stubbed 3'),
    ('a plan row of (stubs, seqs) reads its stubs', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', ALL)], f'({STUBS}, [(1073807360, [1, 0])])')]},
     0, ['PROVEN'], 'call sites 3, stubbed 3'),
    ('a site never reached is NOT_ALL_SITES_STUBBED', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '1@f0020000,2@10a')], STUBS)]},
     1, ['NOT_ALL_SITES_STUBBED'], 'missing 0x104 call 0x200)'),
    ('a direct site whose return another stub saw is not stubbed', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '1@f0020000,2@108,2@10a')], STUBS)]},
     1, ['NOT_ALL_SITES_STUBBED'], 'missing 0x104 call 0x200)'),
    ('a stub inside an unstubbed callee covers no site', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '0@2004,1@f0020000,2@10a')], STUBS)]},
     1, ['NOT_ALL_SITES_STUBBED'], 'missing 0x104 call 0x200)'),
    ('without --millicode the restore tail is a site', [F1],
     {'opts': [], 'listings': {'f': CALLS}, 'runs': [run([('f#1', ALL)], STUBS)]},
     1, ['NOT_ALL_SITES_STUBBED'], 'missing 0x112 tail 0x3260)'),
    ('a tail call seen only inside the range is not stubbed', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '0@108,2@10a')], STUBS)]},
     1, ['NOT_ALL_SITES_STUBBED'], 'missing 0x10e tail 0x300)'),
    ('sites join over the rows', [F1 + row('f#2', 'PROVEN', [(ENTRY, 0)])],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '0@108'), ('f#2', '1@f0020000,2@10a')], STUBS)]},
     0, ['PROVEN'], 'call sites 3, stubbed 3'),
    ('a leaf with no stub called is PROVEN', [F1], {'opts': [], 'listings': {'f': LEAF}, 'runs': [run([('f#1', '-')])]},
     0, ['PROVEN'], 'call sites 0, stubbed 0'),
    ('a SURVIVOR needs no listing', [row('f#1', 'SURVIVOR', [(BNE, 1)])], {'opts': [], 'listings': {}, 'runs': []},
     1, ['SURVIVOR'], 'UNIT f SURVIVOR'),
    ('a PROVEN unit without a listing is refused', [F1], {'opts': [], 'listings': {}, 'runs': [run([('f#1', '-')])]},
     2, [], 'no --listing gives its call sites'),
    ('a PROVEN row whose runs carry no sites is refused', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', None)], STUBS)]},
     2, [], 'no --reach run holds its stock sites'),
    ('a return inside the range after no call is refused', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '0@106')], STUBS)]},
     2, [], 'after no call of it'),
    ('a stub index past the row\'s stubs is refused', [F1],
     {'opts': MILLI, 'listings': {'f': CALLS}, 'runs': [run([('f#1', '3@108')], STUBS)]},
     2, [], 'names no stub of f#1'),
    ('a stock R line for a row the plan lacks is refused', [F1],
     {'opts': [], 'listings': {'f': LEAF}, 'runs': [([], ['R stock f#1.0 PC=f0020004 sites=-'])]},
     2, [], 'for no row of its plan.txt'),
    ('an unknown option is refused', [F1], {'opts': ['--sites', 'x'], 'listings': {}, 'runs': []},
     2, [], 'not an option of this tool'),
]


def write(path, lines):
    """Write lines to path, one per line."""
    path.write_text(''.join(f'{line}\n' for line in lines))
    return str(path)


def fixture(d):
    """Two landed ELFs (riscv32 objects of one global each) and a header-only table: the paths, the sums, and the MAP
    line of a run by the first one's defsyms, by the second one's (stale) and in other shapes."""
    table = write(d / 'named.tsv', ['name\taddress\tstatus'])
    defsyms = {}
    for name in ('landed', 'stale'):
        (d / f'{name}.s').write_text(f'.globl {name}_only\n{name}_only:\n  nop\n')
        subprocess.run(['llvm-mc', '-triple=riscv32', '-filetype=obj', str(d / f'{name}.s'), '-o',
                        str(d / f'{name}.o')], check=True, timeout=60)
        out = subprocess.run(['bash', str(HERE / 'qk_defsyms.sh'), str(d / f'{name}.o'), table], capture_output=True,
                             check=True, timeout=60).stdout
        defsyms[name] = hashlib.sha256(out).hexdigest()
    good = defsyms['landed']
    stamp = (f', defsyms {good[:8]} = elf {hashlib.sha256((d / "landed.o").read_bytes()).hexdigest()[:8]} + table '
             f'{hashlib.sha256(Path(table).read_bytes()).hexdigest()[:8]}')
    return {'elf': str(d / 'landed.o'), 'table': table, 'stamp': stamp,
            'lines': {'good': f'MAP {good}', 'stale': f'MAP {defsyms["stale"]}', 'none': 'MAP none', 'absent': None,
                      'seam': f'MAP: {good}', 'bad': 'MAP 1234'}}


def sec(name, kind='globl'):
    """Assembly of one function name in its own text section, bound globl or weak."""
    return f'.section .text.{name},"ax",@progbits\n.{kind} {name}\n{name}:\n  nop\n'


# The unit objects beside the landed one: an entry and a data global; two functions in one section, in two sections,
# a T and a W; a lone W; a lone T at value 4; a 022-only unit.
UNITS = {'fn_0d93a': '.globl moved_fn\nmoved_fn:\n  nop\n.data\n.globl moved_data\nmoved_data:\n  .word 0\n',
         'fn_0e100': '.globl two_a\ntwo_a:\n  nop\n.globl two_b\ntwo_b:\n  nop\n',
         'fn_0e200': sec('sec_a') + sec('sec_b'), 'fn_0e300': sec('weak_t') + sec('weak_w', 'weak'),
         'fn_0e400': '.weak late_w\nlate_w:\n  nop\n', 'fn_0e500': 'local_l:\n  nop\n.globl late_t\nlate_t:\n  nop\n',
         'fn22_0e600': '.globl only22_fn\nonly22_fn:\n  nop\n'}
MOVES = {'A': ('moved_fn', 0xd93a), 'B': ('other_fn', 0xd93a), 'C': ('moved_fn', 0xd93c), 'H': ('moved_data', 0xd93a),
         'I': ('two_a', 0xe100), 'J': ('sec_a', 0xe200), 'K': ('weak_t', 0xe300), 'L': ('late_w', 0xe400),
         'M': ('late_t', 0xe500), 'N': ('moved_fn', 0xd966), 'R': ('only22_fn', 0xe600)}


def moved_fixture(d):
    """For --moved: a landed object of every name with the unit objects of UNITS beside it, relocate tables moving each
    unit for 23 and for 22 only and one growing fn_0d93a only, function tables (f23 at the names' addresses, f22 at
    another, f_none without fn_0d93a, f_two with it twice), the maps of MOVES and their MAP lines, and the stamp."""
    m = d / 'moved'
    m.mkdir()
    table = write(m / 'named.tsv', ['name\taddress\tstatus'])
    names = ['moved_fn', 'other_fn', 'moved_data', 'two_a', 'two_b', 'sec_a', 'sec_b', 'weak_t', 'weak_w', 'late_w',
             'late_t', 'only22_fn']
    for name, text in dict(UNITS, landed=''.join(f'.globl {s}\n{s}:\n  nop\n' for s in names)).items():
        (m / f'{name}.s').write_text(text)
        subprocess.run(['llvm-mc', '-triple=riscv32', '-filetype=obj', str(m / f'{name}.s'), '-o',
                        str(m / f'{name}.o')], check=True, timeout=60)
    landed = subprocess.run(['bash', str(HERE / 'qk_defsyms.sh'), str(m / 'landed.o'), table], capture_output=True,
                            check=True, timeout=60).stdout
    maps, lines = {}, {}
    for key, (name, addr) in MOVES.items():
        text = ''.join(f'{name}=0x{addr:08x}\n' if line.split('=')[0] == name else f'{line}\n'
                       for line in landed.decode().splitlines())
        maps[key] = write(m / f'map{key}.txt', text.splitlines())
        lines[key] = f'MAP {hashlib.sha256(text.encode()).hexdigest()}'
    header = ['# test', 'unit\tvariant\ttarget\tsize\thost\tcovers']
    stamp = (f', defsyms {hashlib.sha256(landed).hexdigest()[:8]} = elf '
             f'{hashlib.sha256((m / "landed.o").read_bytes()).hexdigest()[:8]} + table '
             f'{hashlib.sha256(Path(table).read_bytes()).hexdigest()[:8]}')
    both = [u for u in UNITS if u.startswith('fn_')]
    f23 = [f'{u}\t0x{u[-5:]}\t0x4\tx' for u in both]
    f22 = [f'{u}\t0x{int(u[-5:], 16) + (0x2c if u in both else 0):05x}\t0x4\tx' for u in UNITS]
    head = ['unit\taddress\tsize\tobject']
    return {'elf': str(m / 'landed.o'), 'table': table, 'lines': lines, 'maps': maps, 'stamp': stamp,
            '23': write(m / 'relocate23.tsv', header + [f'{u}\t23\ttail\t4\t-\t-' for u in both]),
            '22': write(m / 'relocate22.tsv', header + [f'{u}\t22\ttail\t4\t-\t-' for u in UNITS]),
            'grow': write(m / 'relocate_grow.tsv', header + ['fn_0d93a\t23\tgrow\t780\t-\tfn_0dc40']),
            'f23': write(m / 'f23.tsv', head + f23), 'f22': write(m / 'f22.tsv', head + f22),
            'f_none': write(m / 'f_none.tsv', head + f23[1:]),
            'f_two': write(m / 'f_two.tsv', head + f23 + ['fn_0d93a\t0x0d93a\t0x4\tx'])}


def argv_of(d, n, files, extra, fix, mapped='good', land=True):
    """The tool's arguments for case n: its options, the landed ELF and table, listings and run dirs, then its qk_diff
    outputs, each opening with the MAP line named by mapped."""
    extra = extra or rowonly(files)
    args = list(extra.get('opts', [])) + (['--landed', fix['elf'], fix['table']] if land else [])
    for name, lines in extra['listings'].items():
        args += ['--listing', f'{name}={write(d / f"case{n}_{name}.dis", lines)}']
    for k, (plan, results, *tables) in enumerate(extra['runs']):
        rd = d / f'case{n}_run{k}'
        rd.mkdir()
        write(rd / 'plan.txt', plan)
        write(rd / 'results.txt', results)
        if tables and tables[0]:
            write(rd / 'tables.txt', tables[0])
        args += ['--reach', str(rd)]
    head = [] if fix['lines'][mapped] is None else [fix['lines'][mapped]]
    return args + [write(d / f'case{n}_{k}.txt', head + lines) for k, lines in enumerate(files)]


def check(tool, what, args, want_rc, want, text):
    """Run the tool on args; PASS when its exit, UNIT verdicts and output text are the wanted ones."""
    r = subprocess.run([sys.executable, '-I', str(tool)] + args, capture_output=True, text=True, timeout=60)
    got = [line.split(':', 1)[0].split()[2] for line in r.stdout.splitlines() if line.startswith('UNIT ')]
    ok = r.returncode == want_rc and got == want and text in r.stdout + r.stderr
    print(f'{"PASS" if ok else "FAIL"} {what}: want exit {want_rc} {want}, got exit {r.returncode} {got}'
          + ('' if ok else f': {(r.stdout + r.stderr).strip()[-300:]}'))
    return ok


def main():
    """Exit 0 every check holds, 1 one fails."""
    tool = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / 'qk_units.py'
    failed = 0
    with tempfile.TemporaryDirectory(prefix='qk_units_selftest.') as name:
        d = Path(name)
        fix = fixture(d)
        for n, (what, files, extra, want_rc, want, text) in enumerate(CASES):
            failed += not check(tool, what, argv_of(d, n, files, extra, fix), want_rc, want, text)
        refused = 'PROVEN by its rows but REFUSED'
        survivor = [row('f#1', 'SURVIVOR', [(ENTRY, 1)])]
        for n, (what, files, mapped, land, want_rc, want, text) in enumerate([
                ('a PROVEN unit names its defsyms, ELF and table', [F1], 'good', True, 0, ['PROVEN'], fix['stamp']),
                ('a run mapped by a stale defsyms is refused', [F1], 'stale', True, 2, [], f'{refused}: '),
                ('a PROVEN without --landed is refused', [F1], 'good', False, 2, [], f'{refused}: no --landed'),
                ('a run with no MAP line is refused', [F1], 'absent', True, 2, [], 'mapped by no MAP line'),
                ('a run mapped by no defsyms is refused', [F1], 'none', True, 2, [], 'mapped by none'),
                ('a MAP line in another shape is refused, never PROVEN', [F1], 'seam', True, 2, [], refused),
                ('a MAP line with no sum is refused', [F1], 'bad', True, 2, [], 'a MAP line qk_diff does not write'),
                ('a stale defsyms does not touch a SURVIVOR', survivor, 'stale', True, 1, ['SURVIVOR'],
                 'SURVIVED in every row 1')], len(CASES)):
            failed += not check(tool, what, argv_of(d, n, files, None, fix, mapped, land), want_rc, want, text)
        mv = moved_fixture(d)
        for n, (what, given, mapped, rel, land, want_rc, want, text, *vf) in enumerate([
                ('(A) a moved callee at its unit\'s stock address is PROVEN and named', 'A', 'A', '23', True, 0,
                 ['PROVEN'], mv['stamp'] + ', moved callees at stock: moved_fn=0x0d93a (fn_0d93a)'),
                ('(B) a name no moved unit defines is refused', 'B', 'B', '23', True, 2, [],
                 'other_fn differs from the landed defsyms, and no unit'),
                ('(C) a moved callee elsewhere than its unit\'s stock address is refused', 'C', 'C', '23', True, 2, [],
                 'moved_fn at 0xd93c in'),
                ('(D) a --moved map that is not the one the run names is refused', 'A', 'B', '23', True, 2, [],
                 'not by the defsyms'),
                ('(E) a unit moved for the other variant only is refused', 'A', 'A', '22', True, 2, [],
                 'moved_fn differs from the landed defsyms, and no unit'),
                ('(F) --moved without --landed is a usage error', 'A', 'A', '23', False, 2, [],
                 '--moved only beside --landed'),
                ('(G) a grow unit is not moved', 'A', 'A', 'grow', True, 2, [],
                 'moved_fn differs from the landed defsyms, and no unit'),
                ('(H) a data global is no entry', 'H', 'H', '23', True, 2, [],
                 'moved_data differs from the landed defsyms, and is not its unit fn_0d93a\'s entry moved_fn'),
                ('(I) an object of two functions in one section has no entry', 'I', 'I', '23', True, 2, [],
                 'two_a differs from the landed defsyms, and its unit fn_0e100\'s object has no entry: 2 global text '
                 'symbols (two_a, two_b)'),
                ('(J) an object of two functions in two sections has no entry', 'J', 'J', '23', True, 2, [],
                 'sec_a differs from the landed defsyms, and its unit fn_0e200\'s object has no entry: 2 global text '
                 'symbols (sec_a, sec_b)'),
                ('(K) an object of a T and a W has no entry', 'K', 'K', '23', True, 2, [],
                 'weak_t differs from the landed defsyms, and its unit fn_0e300\'s object has no entry: 2 global text '
                 'symbols (weak_t, weak_w)'),
                ('(L) a lone W is no entry', 'L', 'L', '23', True, 2, [],
                 'late_w differs from the landed defsyms, and its unit fn_0e400\'s only global text symbol late_w is W '
                 'at value 0x0'),
                ('(M) a lone T at value 4 is no entry', 'M', 'M', '23', True, 2, [],
                 'late_t differs from the landed defsyms, and its unit fn_0e500\'s only global text symbol late_t is T '
                 'at value 0x4'),
                ('(N) a 22 unit at its table address, not its name\'s, is PROVEN', 'N', 'N', '22', True, 0, ['PROVEN'],
                 mv['stamp'] + ', moved callees at stock: moved_fn=0x0d966 (fn_0d93a)', '22', 'f22'),
                ('(O) a 22 unit at its name\'s address is refused', 'A', 'A', '22', True, 2, [],
                 'not at its unit fn_0d93a\'s stock address 0x0d966', '22', 'f22'),
                ('(P) a unit with no row in the function table is refused', 'A', 'A', '23', True, 2, [],
                 'moved_fn differs from the landed defsyms, and its unit fn_0d93a has no row in', '23', 'f_none'),
                ('(Q) a unit with two rows in the function table is refused', 'A', 'A', '23', True, 2, [],
                 'moved_fn differs from the landed defsyms, and its unit fn_0d93a has 2 rows in', '23', 'f_two'),
                ('(R) a 022-only unit at its table address is PROVEN', 'R', 'R', '22', True, 0, ['PROVEN'],
                 mv['stamp'] + ', moved callees at stock: only22_fn=0x0e600 (fn22_0e600)', '22', 'f22')]):
            var, fn = vf or ('23', 'f23')
            extra = dict(rowonly([F1]), opts=['--moved', mv['maps'][given], mv[rel], var, mv[fn]])
            failed += not check(tool, what, argv_of(d, f'moved{n}', [F1], extra, mv, mapped, land), want_rc, want,
                                text)
        failed += not check(tool, 'a missing landed table is refused',
                            argv_of(d, 'none', [F1], None, dict(fix, table=str(d / 'none.tsv'))), 2, [], 'No such file')
        failed += not check(tool, 'a directory is refused as not a regular file', [name], 2, [], 'not a regular file')
        fifo = d / 'listing.fifo'
        os.mkfifo(fifo)
        failed += not check(tool, 'a FIFO listing is refused as not a regular file',
                            ['--listing', f'f={fifo}', write(d / 'fifo_out.txt', F1)], 2, [], 'not a regular file')
    print(f'{"FAIL" if failed else "PASS"} qk_units_selftest: {failed} checks failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
