"""Self-test for cython_method_diff.py: one synthetic method under each change that must or must not be a finding,
then DOCUMENTED (pending entries included) and the refusals. Given three of stock's decompile directories of one
blob (two from one tool state, the third after the Contains operator was added), also the real cases; given the
rack's and the bus's gate decompiles too, edits on copies of ours: a flipped None test, a deleted goto,
a flipped `is not None` and one helper called for another must give a finding, and swapped RichCompare operands are
shown as not seen. Then each mutant, a copy of the tool with one change, must fail the synthetic case named for it
(--cases-only runs the cases alone, as each mutant's copy does).

usage: python3 tools/decompile/cython_method_diff_selftest.py [--cases-only]
           [<decomp> <decomp, same tool> <decomp, operator added> [<rack stock> <rack ours> <bus stock> <bus ours>]]
"""
import contextlib
import errno
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import cython_method_diff as diff

BASE = '''// pw_Klass_meth @ 0001ae00 py_line []

undefined * pw_Klass_meth(void *param_1)

{
  undefined *puVar1;

  puVar1 = Klass_meth(param_1,param_1);
  return puVar1;
}
// Klass_meth @ 0001aef8 py_line [10, 11]

undefined * Klass_meth(undefined4 param_1,void *param_2)

{
  void *pvVar1;
  int iVar2;

  pvVar1 = GetAttrStr(param_2,n_alpha);
  if (pvVar1 == (void *)0x0) {
    iVar2 = 0x21cf; /* py 10 */
    goto LAB_0001af40;
  }
  Py_INCREF(n_alpha);
  iVar2 = Contains(pvVar1,tuple_0004239c,2);
  local_30 = CallOneArg(DAT_000429f0,int_1);
  (**(code **)(*(int *)(pvVar1 + 4) + 0x30))(pvVar1);
  local_44 = PyObject_GetSlice(param_2,0xc,0x7fffffff,(void *)0x0,(void *)0x0,0x42374,1);
  DAT_000423e0 = PyCode_New(2,0,2,0,3,DAT_000423d0,DAT_000423d4,DAT_000423d4,iVar2,DAT_000423d4,DAT_000423d4,
                            k_file,n_alpha,9,DAT_000423d0);
  if (iVar2 < 0) {
    iVar2 = 0x21d5; /* py 11 */
LAB_0001af40:
    AddTraceback("extras.m.Klass.meth",iVar2,0xb,"klippy/extras/m.py");
  }
  FUN_0000bf64(&_Py_NoneStruct,"text");
  return pvVar1;
}


// labels
//   int_1 = PyLong_FromLong(1)
//   k_file = 'klippy/extras/m.py'
//   n_alpha = alpha
//   tuple_0004239c = PyTuple_Pack(1,n_alpha)
'''
CONTAINS = '  iVar2 = Contains(pvVar1,tuple_0004239c,2);\n'
CALL = '  local_30 = CallOneArg(DAT_000429f0,int_1);\n'
INDIRECT = '  (**(code **)(*(int *)(pvVar1 + 4) + 0x30))(pvVar1);\n'
NOISE = [('0001ae00', '00020000'), ('0001aef8', '00020100'), ('0001af40', '00021234'), ('000429f0', '00050000'),
         ('0000bf64', '0000cccc'), ('0x21cf', '0x2301'), ('0x21d5', '0x2400'), ('pvVar1', 'pvVar7'),
         ('iVar2', 'iVar5'), ('0x42374', '0x4238c'),
         ('  Py_INCREF(n_alpha);\n', '  Py_DECREF(n_alpha);\n  Py_XDECREF(pvVar7);\n'),
         ('tuple_0004239c', 'tuple_00042500'), ('n_alpha', 'n_alpha_2'), ('int_1', 'int_1_2')]
W = 'Klass.meth Klass_meth'
TUPLE = 'ref PyTuple_Pack(1,alpha)'
UNNAMED = '''// FUN_0000a000 @ 0000a000 py_line []

void * FUN_0000a000(void *param_1)

{
  %s
}
// FUN_0000b000 @ 0000b000 py_line []

void * FUN_0000b000(void *param_1)

{
  %s
}


// labels
'''
RAISE, IMPORT = 'PyErr_SetString(PyExc_TypeError,"x");', 'PyImport_ImportModule("y");\n  PyErr_Clear();'


def edited(text, *pairs):
    for old, new in pairs:
        assert old in text, old
        text = text.replace(old, new)
    return text


def findings(ours, stock=BASE, name='Klass.meth.c', ours_name=None, table=None):
    with tempfile.TemporaryDirectory() as root:
        a, b = Path(root, 'a'), Path(root, 'b')
        a.mkdir()
        b.mkdir()
        (a / name).write_text(stock)
        (b / (ours_name or name)).write_text(ours)
        return diff.compare(a, b, table)


def refused(stock, ours):
    """main's status and stderr on two directories, each holding Klass.meth.c with those bytes or nothing."""
    with tempfile.TemporaryDirectory() as root, contextlib.redirect_stderr(io.StringIO()) as err:
        for side, data in (('a', stock), ('b', ours)):
            Path(root, side).mkdir()
            if data is not None:
                Path(root, side, 'Klass.meth.c').write_bytes(data)
        status = diff.main(['cython_method_diff.py', 'm', f'{root}/a', f'{root}/b'])
        return status, err.getvalue().replace(root, '<root>')


def refused_made(make):
    """main's status and stderr with stock's Klass.meth.c and ours made by make(path)."""
    with tempfile.TemporaryDirectory() as root, contextlib.redirect_stderr(io.StringIO()) as err:
        for side in 'ab':
            Path(root, side).mkdir()
        Path(root, 'a', 'Klass.meth.c').write_text(BASE)
        make(Path(root, 'b', 'Klass.meth.c'))
        status = diff.main(['cython_method_diff.py', 'm', f'{root}/a', f'{root}/b'])
        return status, err.getvalue().replace(root, '<root>')


def link(path):
    (path.parent / 'real').write_text(BASE)
    path.symlink_to('real')


def unreadable(path):
    path.write_text(BASE)
    path.chmod(0)


def capped(cap):
    """refused() on BASE both sides with the byte cap set to cap."""
    kept, diff.MAX_FILE = diff.MAX_FILE, cap
    try:
        with contextlib.redirect_stdout(io.StringIO()):
            return refused(BASE.encode(), BASE.encode())
    finally:
        diff.MAX_FILE = kept


def flat(found):
    return [f for method in found.values() for f in method]


def changed(*pairs):
    return flat(findings(edited(BASE, *pairs)))


def base_events():
    with tempfile.TemporaryDirectory() as root:
        (Path(root) / 'Klass.meth.c').write_text(BASE)
        methods, legend, top, _ = diff.read_side(root)
    return diff.events(methods['Klass.meth'][1][2], legend, top)


def layout(text):
    with tempfile.TemporaryDirectory() as root:
        (Path(root) / 'Klass.meth.c').write_text(text)
        return diff.read_side(root)[3]


def changed_or_error(*pairs):
    try:
        return changed(*pairs)
    except ValueError as e:
        return f'ValueError: {e}'


def error(text, table=None):
    try:
        findings(text, table=table)
    except diff.FormatError as e:
        return re.sub(r'^.*/b/', '', str(e))
    return 'no error'


noise = edited(BASE, *NOISE)
swapped = BASE.replace(CONTAINS + CALL, CALL + CONTAINS)
SWAP = [f'{W}: after py 10: stock [] ours [call CallOneArg; sym DAT; ref PyLong_FromLong(1)]',
        f'{W}: after py 10: stock [call CallOneArg; sym DAT; ref PyLong_FromLong(1)] ours []']
cases = [
    ('a method against itself: same', findings(BASE), {'Klass.meth': []}),
    ('addresses, locals, refcounting, c_line values, label suffixes and a data address changed: same',
     findings(noise), {'Klass.meth': []}),
    ('the events of the base method, in text order', base_events(),
     ['call GetAttrStr', 'ref alpha', 'py 10', 'call Contains', TUPLE, 'lit 2', 'call CallOneArg', 'sym DAT',
      'ref PyLong_FromLong(1)', 'call *', 'call PyObject_GetSlice', 'lit 12', 'lit 2147483647', 'lit ADDR', 'lit 1',
      'sym DAT', 'call PyCode_New', 'lit 2', 'lit 0', 'lit 2', 'lit 0', 'lit 3'] + ['sym DAT'] * 5
     + ["ref 'klippy/extras/m.py'", 'ref alpha', 'py 9', 'sym DAT', 'py 11', 'py 11', 'call FUN@0000bf64',
        'sym _Py_NoneStruct', 'str "text"']),
    ('two calls swapped: the moved call, once each side', flat(findings(swapped)), SWAP),
    ('a name changed: every reference to it', changed(('n_alpha = alpha', 'n_alpha = beta')),
     [f'{W}: after py none: stock [ref alpha] ours [ref beta]',
      f'{W}: after py 10: stock [{TUPLE}] ours [ref PyTuple_Pack(1,beta)]',
      f'{W}: after py 10: stock [ref alpha] ours [ref beta]']),
    ('a constant changed', changed(('PyLong_FromLong(1)', 'PyLong_FromLong(2)')),
     [f'{W}: after py 10: stock [ref PyLong_FromLong(1)] ours [ref PyLong_FromLong(2)]']),
    ("a code object's argument count changed", changed(('PyCode_New(2,', 'PyCode_New(3,')),
     [f'{W}: after py 10: stock [lit 2] ours [lit 3]']),
    ('a literal above the named addresses changed: a value, not an address', changed(('0x7fffffff', '0x10')),
     [f'{W}: after py 10: stock [lit 2147483647] ours [lit 16]']),
    ('lines renumbered consistently (DEVIATIONS 2): same',
     changed(('py 10 */', 'py 20 */'), ('py 11 */', 'py 21 */'), (',0xb,', ',0x15,'), ('n_alpha,9,', 'n_alpha,19,'),
             ('[10, 11]', '[20, 21]')), []),
    ('a statement wrapped over two of our lines: same', changed(('/* py 11 */', '/* py 12 */'),
                                                               ('[10, 11]', '[10, 11, 12]')), []),
    ('a line argument that is no integer: a literal, not a line', changed_or_error(('n_alpha,9,', 'n_alpha,9.5,')),
     [f'{W}: after py 10: stock [py 9] ours [lit 9.5]']),
    ("two statements' lines in the other order", changed(('/* py 10 */', '/* py 12 */'), ('[10, 11]', '[11, 12]')),
     [f'{W}: line order: stock 10 with ours 12, then stock 11 with ours 11']),
    ('an error branch added', changed((CALL, CALL + '  iVar2 = 0x21d9; /* py 12 */\n'), ('[10, 11]', '[10, 11, 12]')),
     [f'{W}: after py 10: stock [] ours [py 12]']),
    ('a Contains operator flipped', changed((',2);', ',3);')), [f'{W}: after py 10: stock [lit 2] ours [lit 3]']),
    ("AddTraceback's py_line argument out of order", changed((',0xb,', ',0x9,')),
     [f'{W}: line order: stock 10 with ours 10, then stock 11 with ours 9']),
    ('an indirect call left out', changed((INDIRECT, '')), [f'{W}: after py 10: stock [call *] ours []']),
    ("Ghidra's code_r0x<address> jump labels, at other addresses: same",
     flat(findings(edited(BASE, ('LAB_0001af40', 'code_r0x00021234')),
                   edited(BASE, ('LAB_0001af40', 'code_r0x0001af40')))), []),
    ("a call to Ghidra's func_0x<address>, at another address: same",
     flat(findings(edited(BASE, ('FUN_0000bf64', 'func_0x00009000')),
                   edited(BASE, ('FUN_0000bf64', 'func_0x00008fa0')))), []),
    ('a tuple element Ghidra left unlabelled, at another address: same',
     flat(findings(edited(BASE, ('PyTuple_Pack(1,n_alpha)', 'PyTuple_Pack(2,n_alpha,DAT_000433a4)')),
                   edited(BASE, ('PyTuple_Pack(1,n_alpha)', 'PyTuple_Pack(2,n_alpha,DAT_0004238c)')))), []),
    ("a tuple's contents changed", changed(('PyTuple_Pack(1,n_alpha)', 'PyTuple_Pack(1,int_1)')),
     [f'{W}: after py 10: stock [{TUPLE}] ours [ref PyTuple_Pack(1,PyLong_FromLong(1))]']),
    ('unnamed functions in the other order: same',
     flat(findings(UNNAMED % (IMPORT, RAISE), UNNAMED % (RAISE, IMPORT), '_m.c')), []),
    ("an unnamed function's string changed: named with its partner",
     flat(findings(UNNAMED % (IMPORT, RAISE.replace('"x"', '"z"')), UNNAMED % (RAISE, IMPORT), '_m.c')),
     ['_m FUN (ours FUN#2): after py none: stock [str "x"] ours [str "z"]']),
    ('the base method: its condition operators and its gotos', diff.conditions(BASE.split('// Klass_meth @')[1]),
     (['==', '<'], 1)),
    ('the operators of conditions, without arrows, shifts or quoted text',
     diff.conditions('{ if (a == 0 && !b) goto L; while (c->d < e << 1) {} if (x) {} if (y) "if (z == 1)"; }'),
     (['== && !', '<', 'truth', 'truth'], 1)),
    ('a condition operator flipped: a conditions finding', changed(('pvVar1 == (void *)0x0', 'pvVar1 != (void *)0x0')),
     [f'{W}: conditions: at #0: stock [==] ours [!=]']),
    ('a goto deleted: a gotos finding', changed(('    goto LAB_0001af40;\n', '')), [f'{W}: gotos: stock 1 ours 0']),
    ('a truth test for a comparison: a conditions finding', changed(('if (iVar2 < 0)', 'if (iVar2)')),
     [f'{W}: conditions: at #1: stock [<] ours [truth]']),
    ('a shift inside a condition is no comparison: same', changed(('if (iVar2 < 0)', 'if ((iVar2 << 1) < 0)')), []),
    ('a method only in stock, another only in ours', flat(findings(BASE, ours_name='Other.meth.c')),
     ['Klass.meth: only in stock', 'Other.meth: only in ours']),
    ('an empty stock directory: refused, status 2', refused(None, BASE.encode()),
     (2, '<root>/a: no decompile files (*.c)\n')),
    ('an empty directory of ours: refused, status 2', refused(BASE.encode(), None),
     (2, '<root>/b: no decompile files (*.c)\n')),
    ('a byte that is not UTF-8: refused, status 2, not read as U+FFFD',
     refused(BASE.encode(), BASE.encode().replace(b'"text"', b'"t\xffxt"')),
     (2, f'<root>/b/Klass.meth.c: not UTF-8 at byte {BASE.encode().index(b"text") + 1}\n')),
    ('a *.c that is a symbolic link: refused, status 2, the link not followed', refused_made(link),
     (2, f'<root>/b/Klass.meth.c: cannot read: {os.strerror(errno.ELOOP)}\n')),
    ('a *.c that is a FIFO: refused, status 2, not waited on', refused_made(os.mkfifo),
     (2, '<root>/b/Klass.meth.c: not a regular file\n')),
    ('a *.c it may not open: refused, status 2', refused_made(unreadable),
     (2, f'<root>/b/Klass.meth.c: cannot read: {os.strerror(errno.EACCES)}\n')),
    ('a *.c one byte over the cap: refused, status 2; at the cap: read',
     (capped(len(BASE.encode()) - 1), capped(len(BASE.encode()))),
     ((2, f'<root>/a/Klass.meth.c: larger than {len(BASE.encode()) - 1} bytes\n'), (0, ''))),
    ('a failed decompile',
     flat(findings(BASE.split('// Klass_meth')[0] + '// Klass_meth @ 0001aef8 DECOMPILE FAILED: timeout\n')),
     [f'{W}: stock decompiled, ours DECOMPILE FAILED: timeout']),
    ('a legend line it cannot read', error(BASE + 'garbage\n'),
     f"Klass.meth.c:{len(BASE.split(chr(10)))}: not a legend line, or a label with two values: 'garbage'"),
]
ONE = '  FUN_0000bf64(&_Py_NoneStruct,"text");\n'
TWO = ONE.replace('bf64', 'c000')
L = layout(BASE)
NAMED = ((L, L), [('Add', 0xbf64, 0xbf64), ('Sub', 0xc000, 0xc000)])
in_order, out_of_order = BASE.replace(ONE, ONE + TWO), BASE.replace(ONE, TWO + ONE)
cases += [
    ('one unnamed callee of stock paired with two of ours: a callees finding',
     findings(BASE.replace(ONE, ONE + TWO), BASE.replace(ONE, ONE * 2)),
     {'Klass.meth': [], '(callees)': ['(callees): stock FUN@0000bf64 pairs with ours FUN@0000bf64, FUN@0000c000']}),
    ('two unnamed callees swapped, without a table: one to one, so not seen',
     flat(findings(out_of_order, in_order)), []),
    ('the same swap with a table naming both: the moved call', flat(findings(out_of_order, in_order, table=NAMED)),
     [f'{W}: after py 11: stock [] ours [call Sub; sym _Py_NoneStruct; str "text"]',
      f'{W}: after py 11: stock [call Sub; sym _Py_NoneStruct; str "text"] ours []']),
    ('an unnamed callee the table leaves out: a callees finding and its event',
     findings(BASE, table=((L, L), [('Add', 0xbf64, None)])),
     {'Klass.meth': [f'{W}: after py 11: stock [call Add] ours [call FUN@0000bf64]'],
      '(callees)': ['(callees): ours FUN@0000bf64 is not in the table']}),
    ('a string holding @ changed: a finding, not an unnamed callee',
     flat(findings(BASE.replace('"text"', '"x@b"'), BASE.replace('"text"', '"x@c"'))),
     [f'{W}: after py 11: stock [str "x@c"] ours [str "x@b"]']),
    ('a table for another layout: refused', error(BASE, (('0' * 16, L), [])),
     f"the callee table is for the layouts ('{'0' * 16}', '{L}'), the decompiles have ('{L}', '{L}')"),
    ('the layout follows the function addresses, not the bodies',
     (layout(noise) != L, layout(BASE.replace(CALL, '')) == L), (True, True)),
    ('callee findings: not counted as a method', diff.report('m', {'X': [], '(callees)': ['(callees): c']}),
     (['same: X', 'FINDING (callees): c', 'm: 1 methods, 1 same, 1 differences, 0 documented, 0 pending, 1 findings'],
      1)),
]
found = findings(swapped)
diff.DOCUMENTED = [('m', SWAP[0], 'not a defect', 'cite a'), ('m', SWAP[1], 'not a defect', 'cite b')]
listed = diff.report('m', found)
diff.DOCUMENTED.append(('m', f'{W}: after py 11: stock [] ours []', 'not a defect', 'cite c'))
stale = diff.report('m', found)
diff.DOCUMENTED = []
cases += [
    ('DOCUMENTED lists both: printed as documented, status 0', listed,
     ([f'documented: {SWAP[0]} (not a defect; cite a)', f'documented: {SWAP[1]} (not a defect; cite b)',
       'm: 1 methods, 0 same, 2 differences, 2 documented, 0 pending, 0 findings'], 0)),
    ('an entry no longer found: a finding, status 1', stale[0][-2:] + [stale[1]],
     [f'FINDING documented but not found: {W}: after py 11: stock [] ours []',
      'm: 1 methods, 0 same, 2 differences, 2 documented, 0 pending, 1 findings', 1]),
    ('no difference: the method printed as same, status 0', diff.report('m', findings(noise)),
     (['same: Klass.meth', 'm: 1 methods, 1 same, 0 differences, 0 documented, 0 pending, 0 findings'], 0)),
]
diff.DOCUMENTED = [('m', 'X f: a', 'v', 'c')]
twice = diff.report('m', {'X': ['X f: a', 'X f: a']})
diff.DOCUMENTED = [('m', 'X f: a', 'v', 'c')] * 2
once = diff.report('m', {'X': ['X f: a']})
diff.DOCUMENTED = [('m', 'X f: a', 'v', 'c', 'a record')]
pending = diff.report('m', {'X': ['X f: a']})
diff.DOCUMENTED = [('m', 'X f: a', 'v', 'c', 'a record'), ('m', 'X f: b', 'v', 'c')]
mixed = diff.report('m', {'X': ['X f: a', 'X f: b']})
diff.DOCUMENTED = [('m', 'X f: a', 'v', 'c', 'a record')]
pending_gone = diff.report('m', {'X': []})
diff.DOCUMENTED = []
cases += [
    ('a finding twice, documented once: the second occurrence a finding', twice,
     (['documented: X f: a (v; c)', 'FINDING X f: a',
       'm: 1 methods, 0 same, 2 differences, 1 documented, 0 pending, 1 findings'],
      1)),
    ('a pending entry: printed as pending with what it waits for, status 1', pending,
     (['PENDING X f: a (v; c) until a record',
       'm: 1 methods, 0 same, 1 differences, 0 documented, 1 pending, 0 findings'], 1)),
    ('a pending entry beside a plain one: each counted as itself, status 1', mixed,
     (['PENDING X f: a (v; c) until a record', 'documented: X f: b (v; c)',
       'm: 1 methods, 0 same, 2 differences, 1 documented, 1 pending, 0 findings'], 1)),
    ('a pending entry whose finding is gone: documented but not found', pending_gone,
     (['same: X', 'FINDING documented but not found: X f: a', 'm: 1 methods, 1 same, 0 differences, 0 documented, '
       '0 pending, 1 findings'], 1)),
    ('documented twice, found once: the second entry not found', once,
     (['documented: X f: a (v; c)', 'FINDING documented but not found: X f: a',
       'm: 1 methods, 0 same, 1 differences, 1 documented, 0 pending, 1 findings'], 1)),
]
CASES_ONLY = sys.argv[1:2] == ['--cases-only']
ARGS = sys.argv[1 + CASES_ONLY:]
if len(ARGS) in (3, 7):
    first, same, operator = ARGS[:3]
    methods = len(list(Path(first).glob('*.c')))
    added = flat(diff.compare(first, operator))
    cases += [
        (f'{first} against {same}: {methods} methods, no finding', diff.compare(first, same),
         {m: [] for m in sorted(p.stem for p in Path(first).glob('*.c'))}),
        (f'{first} against {operator}: exactly the added Contains operators',
         [re.sub(r' \S+: after py \d+:', ':', f) for f in added],
         ['FilamentRackWrapper.cmd_filament_rack_flush: stock [] ours [lit 2]'] * 2
         + ['FilamentRackWrapper.is_different_type_material: stock [] ours [lit 3]'] * 2
         + ['RemainMaterial.init: stock [] ours [lit 2]']),
    ]
if len(ARGS) == 7:
    rack_stock, rack_ours, bus_stock, bus_ours = ARGS[3:]

    def edit_findings(stock, ours, table, name, line, old, new):
        """The findings a one-line edit of a copy of ours adds (+) or takes away (-). With every finding of the
        unedited pair recorded exactly in DOCUMENTED, either one fails the gate."""
        before = set(flat(diff.compare(stock, ours, table)))
        with tempfile.TemporaryDirectory() as root:
            copy = Path(root, 'ours')
            shutil.copytree(ours, copy)
            lines = (copy / name).read_text().split('\n')
            assert old in lines[line - 1], (name, line, old)
            lines[line - 1] = lines[line - 1].replace(old, new, 1)
            (copy / name).write_text('\n'.join(lines))
            after = set(flat(diff.compare(stock, copy, table)))
            return sorted(['+ ' + f for f in after - before] + ['- ' + f for f in before - after])

    rack, bus = diff.CALLEES[diff.RACK], diff.CALLEES[diff.S485]
    e1 = edit_findings(rack_stock, rack_ours, rack, 'FilamentRackWrapper.cmd_save_fan.c', 88, '== &_Py_NoneStruct',
                       '!= &_Py_NoneStruct')
    e2 = edit_findings(rack_stock, rack_ours, rack, 'FilamentRackWrapper.cmd_save_fan.c', 134, 'goto LAB_0000c69c;',
                       '')
    e3 = edit_findings(bus_stock, bus_ours, bus, 'Serialhdl_485.get_response.c', 548, '!= &_Py_NoneStruct',
                       '== &_Py_NoneStruct')
    e4 = edit_findings(bus_stock, bus_ours, bus, 'Serialhdl_485.get_response.c', 362,
                       'PyObject_RichCompare(param_3,local_4c,0)', 'PyObject_RichCompare(local_4c,param_3,0)')
    e5, e5_bare = (edit_findings(rack_stock, rack_ours, table, 'FilamentRackWrapper.quickly_wait_heating.c', 314,
                                 'FUN_000256e4(', 'FUN_000254bc(') for table in (rack, None))
    cases += [
        ('E1, rack cmd_save_fan.c:88 == to !=: a conditions finding', any(': conditions: ' in f for f in e1), True),
        ('E2, rack cmd_save_fan.c:134 a goto deleted: the recorded gotos difference changes (here gone: 5 and 5)',
         [f for f in e2 if ': gotos: ' in f],
         ['- FilamentRackWrapper.cmd_save_fan FilamentRackWrapper_cmd_save_fan: gotos: stock 5 ours 6']),
        ('E3, bus get_response.c:548 the is-not-None test flipped: a conditions finding',
         any(': conditions: ' in f for f in e3), True),
        ('E4, bus get_response.c:362 RichCompare operands swapped: NOT seen, the known limit', e4, []),
        ('E5, rack quickly_wait_heating.c:314 SubtractObjC called for AddObjC: the swapped call',
         [f for f in e5 if f.endswith('stock [call PyInt_AddObjC] ours [call PyInt_SubtractObjC]')],
         ['+ FilamentRackWrapper.quickly_wait_heating FilamentRackWrapper_quickly_wait_heating: after py 348: '
          'stock [call PyInt_AddObjC] ours [call PyInt_SubtractObjC]']),
        ('E5 without a table: the one-to-one check', [f for f in e5_bare if '(callees)' in f],
         ['+ (callees): ours FUN@000254bc pairs with stock FUN@000258a4, FUN@00025acc',
          '+ (callees): stock FUN@00025acc pairs with ours FUN@000254bc, FUN@000256e4']),
    ]
# (rule, text taken out of the tool, what replaces it, the synthetic case that must fail under it)
MUTANTS = [
    ('links followed',
     'os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK',
     'os.O_RDONLY | os.O_NONBLOCK',
     'a *.c that is a symbolic link: refused, status 2, the link not followed'),
    ('any file type read',
     'if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):',
     'if False:',
     'a *.c that is a FIFO: refused, status 2, not waited on'),
    ('an OSError left as a traceback',
     'except OSError as e:',
     'except ArithmeticError as e:',
     'a *.c it may not open: refused, status 2'),
    ('no byte cap',
     'if len(data) > MAX_FILE:',
     'if False:',
     'a *.c one byte over the cap: refused, status 2; at the cap: read'),
    ('the cap one byte short',
     'if len(data) > MAX_FILE:',
     'if len(data) >= MAX_FILE:',
     'a *.c one byte over the cap: refused, status 2; at the cap: read'),
    ('no address normalisation',
     "ADDRESS = re.compile(r'_(?:0x)?[0-9a-f]{8}(?![0-9A-Za-z])')",
     "ADDRESS = re.compile(r'(?!x)x')",
     'addresses, locals, refcounting, c_line values, label suffixes and a data address changed: same'),
    ("Ghidra's func_0x names not normalised",
     "ADDRESS = re.compile(r'_(?:0x)?[0-9a-f]{8}(?![0-9A-Za-z])')",
     "ADDRESS = re.compile(r'_[0-9a-f]{8}(?![0-9A-Za-z])')",
     "a call to Ghidra's func_0x<address>, at another address: same"),
    ('sets instead of sequences',
     'ea, eb = all_a[function], all_b[other]',
     'ea, eb = sorted(set(all_a[function])), sorted(set(all_b[other]))',
     'two calls swapped: the moved call, once each side'),
    ('names ignored',
     "out.append('ref ' + resolve(label, legend))",
     "out.append('ref')",
     'a name changed: every reference to it'),
    ('tuples by label, not contents',
     "out.append('ref ' + resolve(label, legend))",
     "out.append('ref ' + label)",
     "a tuple's contents changed"),
    ('literal call arguments (the Contains op) dropped',
     "out.append(f'lit {value}')",
     'pass',
     'a Contains operator flipped'),
    ('missing method ignored',
     'found.append(f\'{method}: only in {"stock" if method in stock else "ours"}\')',
     'pass',
     'a method only in stock, another only in ours'),
    ('py tags dropped',
     "out.append(f'py {py}')",
     'pass',
     'an error branch added'),
    ("AddTraceback's py_line dropped",
     "out.append(f'py {value}')",
     'pass',
     "AddTraceback's py_line argument out of order"),
    ('line order not checked',
     'for (a1, b1), (a2, b2) in zip(ordered, ordered[1:]) if b2 < b1]',
     'for (a1, b1), (a2, b2) in zip(ordered, ordered[1:]) if False]',
     "two statements' lines in the other order"),
    ('py events aligned by their numbers',
     "        return 'py'\n",
     '        return event\n',
     'lines renumbered consistently (DEVIATIONS 2): same'),
    ('unnamed callees aligned by their addresses',
     "return event.split('@')[0] if unnamed_call(event) else event",
     'return event',
     'addresses, locals, refcounting, c_line values, label suffixes and a data address changed: same'),
    ('callee names ignored',
     "call = (names or {}).get(int(address.group(1), 16), f'{call}@{address.group(1)}')",
     "call = f'{call}@{address.group(1)}'",
     'the same swap with a table naming both: the moved call'),
    ('one-to-one check dropped',
     'for c, m in partners_of.items() if len(m) > 1]',
     'for c, m in partners_of.items() if False]',
     'one unnamed callee of stock paired with two of ours: a callees finding'),
    ('callees the table leaves out not reported',
     "module_wide += [f'(callees): {side} {c} is not in the table' for c in sorted(unnamed[index])]",
     'pass',
     'an unnamed callee the table leaves out: a callees finding and its event'),
    ('a table for other layouts accepted',
     'if layouts != (stock_layout, our_layout):',
     'if False:',
     'a table for another layout: refused'),
    ('layout blind to function addresses',
     'addresses.add(header.group(2))',
     "addresses.add('')",
     'the layout follows the function addresses, not the bodies'),
    ('callee findings counted as a method',
     '{sum(m != "(callees)" for m in findings)} methods',
     '{len(findings)} methods',
     'callee findings: not counted as a method'),
    ('a string holding @ taken for an unnamed call',
     "return event.startswith('call ') and '@' in event",
     "return '@' in event",
     'a string holding @ changed: a finding, not an unnamed callee'),
    ('addresses kept in resolved values',
     "else ADDRESS.sub('', m.group()), value)",
     'else m.group(), value)',
     'a tuple element Ghidra left unlabelled, at another address: same'),
    ('indirect calls dropped',
     "call = '*'",
     'call = None',
     'an indirect call left out'),
    ('unnamed functions paired by name',
     'out = {f: f for f in a if f in b and not UNNAMED.fullmatch(f)}',
     'out = {f: f for f in a if f in b}',
     'unnamed functions in the other order: same'),
    ('a line argument taken as a line whatever it holds',
     "if LINE_ARGUMENT.get(frames[-1][0]) == frames[-1][2] and value.lstrip('-').isdigit():",
     'if LINE_ARGUMENT.get(frames[-1][0]) == frames[-1][2]:',
     'a line argument that is no integer: a literal, not a line'),
    ("a code object's first line kept as a literal",
     "LINE_ARGUMENT = {'AddTraceback': 2, 'PyCode_New': 13}",
     "LINE_ARGUMENT = {'AddTraceback': 2}",
     'lines renumbered consistently (DEVIATIONS 2): same'),
    ('data addresses kept as numbers',
     "return 'ADDR' if 0x10000 <= value <= top else str(value)",
     'return str(value)',
     'addresses, locals, refcounting, c_line values, label suffixes and a data address changed: same'),
    ('every large literal taken for an address',
     "return 'ADDR' if 0x10000 <= value <= top else str(value)",
     "return 'ADDR' if 0x10000 <= value else str(value)",
     'a literal above the named addresses changed: a value, not an address'),
    ('refcounting not left out',
     "SILENT = {'Py_INCREF', 'Py_DECREF', 'Py_XINCREF', 'Py_XDECREF', 'AddTraceback'}",
     "SILENT = {'AddTraceback'}",
     'addresses, locals, refcounting, c_line values, label suffixes and a data address changed: same'),
    ('a pending entry counted as documented',
     'return lines, int(failed + pending > 0)',
     'return lines, int(failed > 0)',
     'a pending entry: printed as pending with what it waits for, status 1'),
    ('pending text dropped',
     "f'PENDING {finding} ({verdict}; {cite}) until {pending[0]}' if pending\n",
     "f'PENDING' if False\n",
     'a pending entry beside a plain one: each counted as itself, status 1'),
    ('condition operators not compared',
     "                      if tag != 'equal']",
     '                      if False]',
     'a condition operator flipped: a conditions finding'),
    ('goto counts not compared',
     'if ga != gb:',
     'if False:',
     'a goto deleted: a gotos finding'),
    ('shifts counted as comparisons',
     "if op not in ('->', '<<', '>>')",
     "if op not in ('->',)",
     'a shift inside a condition is no comparison: same'),
    ('quoted text read as code',
     "text = QUOTED.sub('', body)",
     'text = body',
     'the operators of conditions, without arrows, shifts or quoted text'),
    ('truth tests not recorded',
     "out.append(' '.join(ops) or 'truth')",
     "out.append(' '.join(ops))",
     'a truth test for a comparison: a conditions finding'),
    ('stale DOCUMENTED entries ignored',
     "lines += [f'FINDING documented but not found: {f}' for f, left in entries.items() for _ in left]",
     'pass',
     'an entry no longer found: a finding, status 1'),
    ('DOCUMENTED matched as a set, not by count',
     'entries[f].pop(0)',
     'entries[f][0]',
     'a finding twice, documented once: the second occurrence a finding'),
    ('bytes that are not UTF-8 replaced',
     'text = read_file(path).decode()',
     "text = read_file(path).decode(errors='replace')",
     'a byte that is not UTF-8: refused, status 2, not read as U+FFFD'),
    ("Ghidra's code_r0x labels kept as names",
     "JUMP = re.compile(r'(?:LAB|switchD|caseD)(?:_\\w*)?|code_r0x[0-9a-f]+')",
     "JUMP = re.compile(r'(?:LAB|switchD|caseD)(?:_\\w*)?')",
     "Ghidra's code_r0x<address> jump labels, at other addresses: same"),
    ('an empty side accepted',
     "    if not methods:\n        raise FormatError(f'{root}: no decompile files (*.c)')\n",
     '',
     'an empty stock directory: refused, status 2'),
]


def mutant_runs():
    """A case per mutant: 'fails' when its copy of the tool, run with --cases-only, does not print its case as ok."""
    tool, test, names = Path(diff.__file__).read_text(), Path(__file__).read_text(), {name for name, _, _ in cases}
    out = []
    with tempfile.TemporaryDirectory() as root:
        for n, (rule, text, replacement, case) in enumerate(MUTANTS):
            copy = Path(root, f'm{n:02d}')
            copy.mkdir()
            (copy / 'cython_method_diff.py').write_text(tool.replace(text, replacement))
            (copy / 'cython_method_diff_selftest.py').write_text(test)
            try:
                lines = subprocess.run([sys.executable, '-I', str(copy / 'cython_method_diff_selftest.py'),
                                        '--cases-only'], capture_output=True, text=True, timeout=60).stdout.split('\n')
                got = 'held' if f'ok   {case}' in lines else 'fails'
            except subprocess.TimeoutExpired:
                got = 'fails (after 60 s)'
            if tool.count(text) != 1 or case not in names:
                got = f'its text found {tool.count(text)} times' if case in names else 'no such case'
            out.append((f'mutant {rule}: case {case!r} fails under it', got, 'fails'))
    return out


if not CASES_ONLY:
    cases += mutant_runs()
failed = 0
for name, got, want in cases:
    failed += got != want
    print(f'{"ok  " if got == want else "FAIL"} {name}' + ('' if got == want else f': {got!r}, want {want!r}'))
sys.exit(failed > 0)
