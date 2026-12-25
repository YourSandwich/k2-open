"""stock_variants.py's selftest: two synthetic variants (llvm-mc, ld.lld: .text at 0x3000, .data loaded after it, RAM
objects by symbol, a size-0 label): one unit per kind, the RAM map's and data rows' cases, the side and reader files, a
short image's refusal, the unit count (empty unit tables exit 3); tool and table mutants must fail them. --real adds the
stock images end to end, 022 copies with one addi or image row byte changed, and a row-dropping tool (its own count
refuses it; count off, UNITS fails it). Each part prints given/judged; zero or short fails. Exit 0 all hold, 1 not,
2 a tool missing. usage: python3 -I tests/firmware/fn_diff/stock_variants_selftest.py [--real IMG23 IMG22 ELF23 ELF22]"""
import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = HERE / 'stock_variants.py'
TABLES = HERE.parents[2] / 'firmware' / 'motor'
UNIT_TABLES = ('functions.tsv', 'functions_022.tsv')
GP = 0x20000800
TEXT_SIZE, DATA_SIZE = 0xb00, 0x1c
LINK = '''SECTIONS {
  .text 0x3000 : { *(.text) }
  .ram 0x20000000 (NOLOAD) : { *(.ram) }
  .data 0x20001000 : AT(LOADADDR(.text) + SIZEOF(.text)) { *(.data) }
}
'''
# Per unit: its 023 and 022 offsets from 0x3000, and its code on each variant.
UNITS = {
    'fn_eq': (0x000, 0x040, ['jal ra, fn_tgt', 'jal ra, lib_fn', 'lui a5, %hi(fn_tgt)', 'addi a5, a5, %lo(fn_tgt)',
                             'lui a4, %hi(obj_a)', 'sw a5, %lo(obj_a)(a4)', 'lui a3, %hi(const_a)',
                             'flw fa0, %lo(const_a)(a3)', 'sw a0, -0x10(gp)', 'ret'], None),
    'fn_insn': (0x100, 0x140, ['addi a0, a0, 1', 'ret'], ['addi a0, a0, 2', 'ret']),
    'fn_call': (0x180, 0x1c0, ['jal ra, fn_tgt', 'ret'], ['jal ra, fn_other', 'ret']),
    'fn_addr': (0x200, 0x240, ['lui a5, %hi(fn_tgt)', 'addi a5, a5, %lo(fn_tgt)', 'sw a5, 0(a0)', 'ret'],
                ['lui a5, %hi(fn_other)', 'addi a5, a5, %lo(fn_other)', 'sw a5, 0(a0)', 'ret']),
    'fn_pool': (0x280, 0x2c0, ['lui a3, %hi(const_b)', 'flw fa0, %lo(const_b)(a3)', 'ret'], None),
    'fn_ram': (0x300, 0x340, ['sw a0, -0x10(gp)', 'ret'], ['sw a0, -0xc(gp)', 'ret']),
    'fn_io': (0x380, 0x3c0, ['lui a5, 0x40000', 'lw a0, 0x424(a5)', 'ret'],
              ['lui a5, 0x40000', 'lw a0, 0x428(a5)', 'ret']),
    'fn_tgt': (0x400, 0x440, ['ret'], None),
    'fn_other': (0x480, 0x4c0, ['nop', 'ret'], None),
    'fn_size': (0x500, 0x540, ['nop', 'ret'], ['nop', 'nop', 'ret']),
    'fn_miss': (0x580, 0x5c0, ['ret'], None),
    'fn_ram_moved': (0x600, 0x640, ['lui a5, %hi(obj_a+8)', 'sw a0, %lo(obj_a+8)(a5)', 'ret'], None),
    'fn_ram_plus2': (0x620, 0x660, ['lui a5, %hi(obj_b+4)', 'lw a0, %lo(obj_b+4)(a5)', 'ret'], None),
    'fn_ram_object': (0x640, 0x680, ['lui a5, %hi(obj_a)', 'sw a0, %lo(obj_a)(a5)', 'ret'],
                      ['lui a5, %hi(obj_c)', 'sw a0, %lo(obj_c)(a5)', 'ret']),
    'fn_ram_offset': (0x660, 0x6a0, ['lui a5, %hi(obj_a+4)', 'sw a0, %lo(obj_a+4)(a5)', 'ret'],
                      ['lui a5, %hi(obj_a+8)', 'sw a0, %lo(obj_a+8)(a5)', 'ret']),
    'fn_ram_shift': (0x680, 0x6c0, ['lui a5, 0x20000', 'sw a0, 0x400(a5)', 'ret'], None),
    'fn_ram_none': (0x6a0, 0x6e0, ['lui a5, 0x20000', 'sw a0, 0x700(a5)', 'ret'], None),
    'fn_host': (0x6c0, 0x700, ['nop', 'nop', '.globl host_inner', '.type host_inner, @function', 'host_inner:', 'ret',
                               '.size host_inner, . - host_inner'], None),
    'fn_ptr_unit': (0x6e0, 0x720, ['lui a5, %hi(host_inner)', 'addi a5, a5, %lo(host_inner)', 'sw a5, 0(a0)', 'ret'],
                    None),
    'fn_spill': (0x700, 0x740, ['addi sp, sp, -16', 'lui a5, %hi(const_a)', 'sw a5, 0(sp)', 'jal ra, fn_tgt',
                                'lw a4, 0(sp)', 'flw fa0, %lo(const_a)(a4)', 'addi sp, sp, 16', 'ret'], None),
    'fn_row_eq': (0x760, 0x770, ['ret'], None),
    'fn_row_bytes': (0x770, 0x780, ['ret'], None),
    'fn_row_ptr': (0x780, 0x790, ['ret'], None),
    'fn_row_unlisted': (0x790, 0x7a0, ['lui a5, %hi(row_unlisted)', 'lw a0, %lo(row_unlisted)(a5)', 'ret'], None),
    'fn_label': (0x7a0, 0x7b0, ['lui a5, %hi(lab_row+4)', 'lw a0, %lo(lab_row+4)(a5)', 'ret'], None),
    'fn_row_init': (0x7b0, 0x7c0, ['ret'], None),
    'fn_row_mixed': (0x7c0, 0x7d0, ['ret'], None),
    'fn_row_c': (0x7d0, 0x7e0, ['lui a5, %hi(obj_crow)', 'sw a0, %lo(obj_crow)(a5)', 'ret'], None),
    'fn_index': (0x7e0, 0x7f0, ['lui a5, %hi(row_idx)', 'add a5, a5, a0', 'lw a0, %lo(row_idx)(a5)', 'ret'], None),
}
# Image data rows: 023 and 022 offsets, words on each (None: the same) and the readers column.
DATA = {'const_a': (0x800, 0x880, ['0x3f800000'], None, 'fn_eq,fn_spill'),
        'const_b': (0x810, 0x890, ['0x40000000'], ['0x40400000'], 'fn_pool'),
        'row_eq': (0x820, 0x8a0, ['0x12345678', '0x9abcdef0'], None, 'fn_row_eq'),
        'row_bytes': (0x830, 0x8b0, ['0x1'], ['0x2'], 'fn_row_bytes'),
        'row_ptr': (0x840, 0x8c0, ['fn_tgt', '0x7'], None, 'fn_row_ptr'),
        'row_unlisted': (0x850, 0x8d0, ['0x5'], ['0x6'], '-'),
        'row_idx': (0x860, 0x8e0, ['0x13', '0x24'], None, 'fn_index')}
# RAM rows: 023 and 022 addresses, size, state, readers; lab_row is a size-0 label, mix_row .bss on 023 only.
RAMROWS = {'lab_row': (0x20001000, 0x20001000, 0x10, 'unread', '-'),
           'dat_init': (0x20001010, 0x20001010, 0x8, 'live', 'fn_row_init'),
           'mix_row': (0x20000500, 0x20001018, 0x4, 'live', 'fn_row_mixed'),
           'obj_crow': (0x20000600, 0x20000608, 0x8, 'C', '-')}
# RAM objects: offsets from 0x20000000 on 023 and 022, and size; obj_s moves while fn_ram_shift's address stays.
RAMOBJ = {'obj_a': (0x100, 0x104, 0x10), 'obj_b': (0x200, 0x202, 0x8), 'obj_c': (0x300, 0x304, 0x8),
          'obj_s': (0x400, 0x404, 0x8), 'obj_crow': (0x600, 0x608, 0x8), 'obj_g': (0x7f0, 0x7f0, 0x10)}
LIB = (0x900, 0xa00)
WANT = {'fn_eq': ('equal', '-'), 'fn_insn': ('differ', 'insn'), 'fn_call': ('differ', 'call'),
        'fn_addr': ('differ', 'addr'), 'fn_pool': ('differ', 'data,pool'), 'fn_ram': ('differ', 'ram'),
        'fn_io': ('differ', 'io'), 'fn_size': ('differ', 'size'), 'fn_miss': ('differ', 'missing'),
        'fn_tgt': ('equal', '-'), 'fn_other': ('equal', '-'), 'fn_ram_moved': ('equal', '-'),
        'fn_ram_plus2': ('equal', '-'), 'fn_ram_object': ('differ', 'ram'), 'fn_ram_offset': ('differ', 'ram'),
        'fn_ram_shift': ('differ', 'ram'), 'fn_ram_none': ('differ', 'ram'), 'fn_host': ('equal', '-'),
        'fn_ptr_unit': ('equal', '-'), 'fn_spill': ('equal', '-'), 'fn_row_eq': ('equal', '-'),
        'fn_row_bytes': ('differ', 'data'), 'fn_row_ptr': ('equal', '-'), 'fn_row_unlisted': ('differ', 'data,pool'),
        'fn_label': ('equal', '-'), 'fn_row_init': ('differ', 'data'), 'fn_row_mixed': ('differ', 'data'),
        'fn_row_c': ('equal', '-'), 'fn_index': ('equal', '-')}
CHECKS = ('side file', 'readers file', 'short image', 'unit count')
SIDE = {('fn_row_unlisted', '023', 'row_unlisted', 'live'), ('fn_row_unlisted', '022', 'row_unlisted', 'live'),
        ('fn_label', '023', 'lab_row', 'unread'), ('fn_label', '022', 'lab_row', 'unread')}
READERS = {('const_a', '022'): {('fn_eq', 'both'), ('fn_spill', 'both')}, ('const_b', '023'): {('fn_pool', 'both')},
           ('row_eq', '022'): {('fn_row_eq', 'table')}, ('row_unlisted', '023'): {('fn_row_unlisted', 'code')},
           ('lab_row', '023'): {('fn_label', 'code')}, ('obj_crow', '022'): {('fn_row_c', 'code')},
           ('row_idx', '022'): {('fn_index', 'both')}}
# name: (case it must fail, old text, new text) in the tool's source
COUNT = '    if not 0 < len(rows) == len(given):'
MUTANTS = {
    'no unit map': ('fn_eq', "for cls, spans in (('fn', var.unit_spans), ('data', var.data), ('sym', var.syms)):",
                    "for cls, spans in (('data', var.data), ('sym', var.syms)):"),
    'no data bytes': ('fn_pool', '    return pair is not None and row_diff(*pair, v23, v22) is None',
                      '    return pair is not None'),
    'no library map': ('fn_eq', "if unit_spans.at(s.start) is None:", "if False:"),
    'no gp': ('fn_ram', "if x.mem and x.mem[2] == 'gp':", "if False:"),
    'ram by literal': ('fn_ram_moved', "f'{s.name}+{v - s.start:#x}' if s else f'?{v:#x}'", "f'{v:#x}'"),
    'ram offset ignored': ('fn_ram_offset', "f'{s.name}+{v - s.start:#x}' if s else", "s.name if s else"),
    'no unit-symbol pointers': ('fn_ptr_unit', " or v in var.code_starts:", ":"),
    'no stack slots': ('fn_spill', "                if slot in state:\n                    out[x.mem[0]] = state[slot]",
                       "                pass"),
    'rows check off': ('fn_row_bytes', '        diff += compare_rows(', '        diff += [] and compare_rows('),
    'labels off': ('fn_label', 'if d and (d.start, d.name) in var.labels else None', 'if False else None'),
    'C rows named': ('side file', 'var.states[r] not in NO_READERS', 'var.states[r] not in ()'),
    'short image allowed': ('short image', '    if size > image_size:', '    if False:'),
    'no word map': ('fn_row_ptr', "    if c23.cls in ('fn', 'sym'):\n        return c23.key == c22.key",
                    "    if c23.cls in ('fn', 'sym'):\n        return False"),
    'reached rows off': ('fn_row_unlisted', '        if row:\n            self.rows.add(row)',
                         '        if False:\n            self.rows.add(row)'),
    'no load offset': ('fn_label', '        lo = lma - BASE + row.start - vma', '        lo = row.start - vma'),
    'bss mix equal': ('fn_row_mixed', '    if b23 is None and b22 is None:', '    if b23 is None or b22 is None:'),
    'readers source': ('readers file', "'both' if u in table and u in code", "'both' if u in table or u in code"),
    'table readers off': ('fn_row_bytes', 'reached | {r for r, units in var.readers.items() if name in units}',
                          'reached | set()'),
    'count check off': ('unit count', COUNT, '    if False:'),
    'no add carry': ('fn_index', '            if len(bases) == 1:\n                out[x.parts[0]] = state[bases[0]]',
                     '            if False:\n                out[x.parts[0]] = state[bases[0]]'),
}
# name: (case it must fail, table file, old text, new text)
TABLE_MUTANTS = {
    'label row size': ('fn_label', 'data_022.tsv', 'lab_row\t0x20001000\t0x10', 'lab_row\t0x20001000\t0x14'),
    'label row address': ('fn_label', 'data_022.tsv', 'lab_row\t0x20001000', 'lab_row\t0x20001004'),
}
LMAS = [('023', '0x1cb7c'), ('022', '0x1cb8c')]
DROP = 'for name in sorted(given):'


def run(args, **kw):
    """A command's completed process, its output captured."""
    return subprocess.run(args, capture_output=True, text=True, timeout=600, check=False, **kw)


def build(d, v):
    """Variant v's ELF and raw image (.text, then .data's init bytes) from the unit and data plan."""
    items = []
    for name, (o23, o22, code23, code22) in UNITS.items():
        code = code23 if v == 23 or code22 is None else code22
        items.append((o23 if v == 23 else o22, [f'.globl {name}', f'.type {name}, @function', f'{name}:', *code,
                                                 f'.size {name}, . - {name}']))
    items.append((LIB[0 if v == 23 else 1], ['.globl lib_fn', '.type lib_fn, @function', 'lib_fn:', 'ret',
                                             '.size lib_fn, . - lib_fn']))
    for name, (o23, o22, w23, w22, _) in DATA.items():
        words = w23 if v == 23 or w22 is None else w22
        items.append((o23 if v == 23 else o22, [f'{name}:', f'.word {", ".join(words)}']))
    lines = ['.option norelax', '.text', '.globl _start', '_start:']
    for offset, code in sorted(items):
        lines += [f'.org {offset:#x}', *code]
    lines += [f'.org {TEXT_SIZE:#x}', '.section .ram,"aw",@nobits']
    for name, (o23, o22, size) in sorted(RAMOBJ.items(), key=lambda r: r[1][0 if v == 23 else 1]):
        lines += [f'.org {o23 if v == 23 else o22:#x}', f'.globl {name}', f'.type {name}, @object', f'{name}:',
                  f'.zero {size}', f'.size {name}, {size}']
    lines += ['.section .data,"aw",@progbits', '.globl lab_row', 'lab_row:', '.word 0x11, 0x22, 0x33, 0x44',
              '.globl dat_init', '.type dat_init, @object', 'dat_init:', f'.word 0xa, {0xb if v == 23 else 0xc:#x}',
              '.size dat_init, 8', '.word 0x99']
    s, o, elf, img, ld = (d / f'v{v}{x}' for x in ('.s', '.o', '.elf', '.bin', '.ld'))
    s.write_text('\n'.join(lines) + '\n')
    ld.write_text(LINK)
    for cmd in (['llvm-mc', '-triple=riscv32', '-mattr=+m,+a,+f,+c,-relax', '-filetype=obj', '-o', str(o), str(s)],
                ['ld.lld', '-m', 'elf32lriscv', '-T', str(ld), '--no-relax', '-e', '0', '-o', str(elf), str(o)],
                ['llvm-objcopy', '-O', 'binary', '-j', '.text', '-j', '.data', str(elf), str(img)]):
        r = run(cmd)
        if r.returncode:
            raise SystemExit(f'{cmd[0]} failed: {r.stderr.strip()[:300]}')
    if img.stat().st_size != TEXT_SIZE + DATA_SIZE:
        raise SystemExit(f'{img}: {img.stat().st_size:#x} B, not .text then .data ({TEXT_SIZE + DATA_SIZE:#x} B)')
    return elf, img


def sizes(elf):
    """The ELF's function symbols' sizes by name."""
    out = {}
    for line in run(['llvm-nm', '-S', str(elf)]).stdout.splitlines():
        cols = line.split()
        if len(cols) == 4:
            out[cols[3]] = int(cols[1], 16)
    return out


def tables(d, e23, e22):
    """The function and data tables of both variants (fn_miss listed on 023 only)."""
    t = d / 'tables'
    t.mkdir()
    for v, elf, f, dt in ((23, e23, 'functions.tsv', 'data.tsv'), (22, e22, 'functions_022.tsv', 'data_022.tsv')):
        sz = sizes(elf)
        rows = [f'{n}\t{0x3000 + (u[0] if v == 23 else u[1]):#x}\t{sz[n]:#x}\tsys' for n, u in sorted(UNITS.items())
                if not (n == 'fn_miss' and v == 22)]
        (t / f).write_text('unit\taddress\tsize\tobject\n' + ''.join(r + '\n' for r in rows))
        rows = [f'{n}\t{0x3000 + (x[0] if v == 23 else x[1]):#x}\t{4 * len(x[2]):#x}\tlive\t{x[4]}'
                for n, x in sorted(DATA.items())]
        rows += [f'{n}\t{x[0] if v == 23 else x[1]:#x}\t{x[2]:#x}\t{x[3]}\t{x[4]}' for n, x in sorted(RAMROWS.items())]
        (t / dt).write_text('object\taddress\tsize\tstate\treaders\n' + ''.join(r + '\n' for r in rows))
    return t


def boards(path, img23, img22, gp):
    """A boards table naming the two images by sum."""
    rows = [f'{b}\t{v}\t{hashlib.sha256(Path(i).read_bytes()).hexdigest()}\t0x3000\t{gp:#x}\t0x0'
            for b, v, i in (('mot_023', 23, img23), ('mot_022', 22, img22))]
    path.write_text('board\tvariant\timage_sha256\tbase\tgp\tgp_pair\n' + ''.join(r + '\n' for r in rows))
    return path


def rows(path):
    """A tab-separated file's rows: its lines split, after the '#' lines and the column header."""
    return [line.split('\t') for line in Path(path).read_text().splitlines() if not line.startswith('#')][1:]


def counted(label, given, judged):
    """Print the label's given/judged line; True when something was judged and nothing given went unjudged."""
    print(f'{label} given {given}, judged {judged}')
    return 0 < judged == given


def unit_names(tdir):
    """The unit names in a tables folder's UNIT_TABLES."""
    return {c[0] for f in UNIT_TABLES for c in rows(tdir / f)}


def verdicts(tool, bfile, tdir, img23, img22, elf23, elf22, out):
    """The tool's exit and its table as unit: (verdict, kinds); its lines, side and reader files go next to out."""
    args = [sys.executable, '-I', str(tool), '--boards', str(bfile)] + (['--tables', str(tdir)] if tdir else [])
    r = run(args + [str(img23), str(img22), str(elf23), str(elf22)]
            + [f'{out}{x}' for x in ('', '.lines', '.side', '.readers')])
    if r.returncode not in (0, 1):
        return r.returncode, {}, r.stderr.strip()[:300]
    return r.returncode, {c[0]: (c[5], c[6]) for c in rows(out)}, r.stdout.strip()


def synthetic(d, tool, edit=None):
    """The failing cases of the synthetic plan under tool, its tables first edited by (file, old, new): each unit's
    verdict and kinds, the side and reader files, the refusal of an image shorter than .data, the unit count line and
    the exit 3 of empty unit tables; and the number judged."""
    e23, i23 = build(d, 23)
    e22, i22 = build(d, 22)
    t = tables(d, e23, e22)
    if edit:
        text = (t / edit[0]).read_text()
        if text.count(edit[1]) != 1:
            return ['void'], 0
        (t / edit[0]).write_text(text.replace(edit[1], edit[2]))
    out = d / 'out.tsv'
    code, got, line = verdicts(tool, boards(d / 'boards.tsv', i23, i22, GP), t, i23, i22, e23, e22, out)
    if code not in (0, 1):
        return ['run'], 0
    bad = [n for n, w in WANT.items() if got.get(n) != w]
    if {(c[0], c[1], c[2], c[4]) for c in rows(f'{out}.side')} != SIDE:
        bad.append('side file')
    readers = rows(f'{out}.readers')
    if any({(c[3], c[4]) for c in readers if (c[0], c[2]) == key} != want for key, want in READERS.items()):
        bad.append('readers file')
    short = d / 'short.bin'
    short.write_bytes(i22.read_bytes()[:16])
    code, _, text = verdicts(tool, boards(d / 'short_boards.tsv', i23, short, GP), t, i23, short, e23, e22,
                             d / 'short.tsv')
    if code != 2 or 'is longer than the image' not in text:
        bad.append('short image')
    empty = d / 'empty'
    shutil.copytree(t, empty)
    for f in UNIT_TABLES:
        (empty / f).write_text((t / f).read_text().splitlines()[0] + '\n')
    code, _, text = verdicts(tool, d / 'boards.tsv', empty, i23, i22, e23, e22, d / 'empty.tsv')
    n = len(unit_names(t))
    if f'units given {n}, judged {n},' not in line or code != 3 or 'units given 0, judged 0:' not in text:
        bad.append('unit count')
    return bad, sum(n in got for n in WANT) + len(CHECKS)


def flip_addi(img, start, size):
    """The offset and new word of the first 32-bit addi with a nonzero rd in [start, start + size), its immediate's
    low bit flipped, else None. Instructions are walked by their length bits from the unit's start."""
    pc = start
    while pc < start + size:
        lo = img[pc - 0x3000] | img[pc - 0x2fff] << 8
        if lo & 3 != 3:
            pc += 2
            continue
        word = int.from_bytes(img[pc - 0x3000:pc - 0x2ffc], 'little')
        if word & 0x707f == 0x13 and (word >> 7) & 31:
            return pc - 0x3000, word ^ (1 << 20)
        pc += 4
    return None


def changed_by(d, imgs, image, base, tag, tool):
    """The units whose verdict differs from base when tool runs on the 022 image replaced by image, and its verdicts."""
    img23, _, elf23, elf22 = imgs
    mutated = d / f'mot0_022_{tag}.bin'
    mutated.write_bytes(image)
    b = boards(d / f'{tag}_boards.tsv', img23, mutated, 0x200032f8)
    _, got, _ = verdicts(tool, b, TABLES, img23, mutated, elf23, elf22, d / f'{tag}.tsv')
    return sorted(n for n in got if got[n][0] != base.get(n, ('', ''))[0]), got


def addi_mutant(d, imgs, image, base, units, tool):
    """The first equal unit with a 32-bit addi gets its immediate's low bit flipped in a 022 copy: only it differs."""
    for name in sorted(n for n, v in base.items() if v[0] == 'equal'):
        hit = flip_addi(image, int(units[name][3], 16), int(units[name][4], 16))
        if hit:
            off, word = hit
            mutated = bytearray(image)
            mutated[off:off + 4] = word.to_bytes(4, 'little')
            changed, got = changed_by(d, imgs, mutated, base, 'addi', tool)
            ok = changed == [name] and got[name][0] == 'differ'
            return ([] if ok else [f'addi mutant at {0x3000 + off:#x} in {name}: changed {changed}']), \
                f'; addi mutant at {0x3000 + off:#x} in {name} -> only {name} differs ({got.get(name, ("", "?"))[1]})'
    return ['no equal unit with a 32-bit addi'], ''


def row_mutant(d, imgs, image, base, out, tool):
    """A 022 copy with the first byte flipped of the first live or dead image row whose table readers are all equal
    and the code reaches only from them (no side line): exactly those readers must turn differ."""
    side = {int(c[3], 16) for c in rows(f'{out}.side') if c[1] == '022'}
    listed: dict[int, set[str]] = {}
    for c in rows(f'{out}.readers'):
        if c[2] == '022' and c[3] != '-':
            listed.setdefault(int(c[1], 16), set()).add(c[3])
    for c in sorted(rows(TABLES / 'data_022.tsv'), key=lambda c: int(c[1], 16)):
        addr, readers = int(c[1], 16), set(c[4].split(',')) - {'-'}
        if c[3] not in ('live', 'dead') or not 0x3000 <= addr < 0x3000 + len(image) or not readers or addr in side or \
                listed.get(addr) != readers or any(base.get(u, ('',))[0] != 'equal' for u in readers):
            continue
        mutated = bytearray(image)
        mutated[addr - 0x3000] ^= 1
        changed, got = changed_by(d, imgs, mutated, base, 'row', tool)
        ok = changed == sorted(readers) and all(got[u][0] == 'differ' for u in readers)
        return ([] if ok else [f'row mutant at {addr:#x} ({c[0]}): changed {changed}, readers {sorted(readers)}']), \
            f'; row mutant at {addr:#x} ({c[0]}) -> only its readers {",".join(sorted(readers))} differ'
    return ['no live or dead image row with equal readers'], ''


def real(d, imgs, tool):
    """tool on the real images end to end: stock's .data load addresses, every stock unit judged once, then the addi
    and the row byte mutants of the 022 image; failures as text, plus the e2e line."""
    img23, img22, elf23, elf22 = imgs
    out = d / 'real.tsv'
    b = boards(d / 'real_boards.tsv', img23, img22, 0x200032f8)
    code, base, line = verdicts(tool, b, TABLES, img23, img22, elf23, elf22, out)
    if code not in (0, 1):
        return [f'e2e exit {code}: {line}'], line
    load = next((x for x in out.read_text().splitlines() if x.startswith('# data_load ')), '')
    lmas = re.findall(r'(\d{3}) vma 0x[0-9a-f]+ lma (0x[0-9a-f]+)', load)
    bad = [] if lmas == LMAS else [f'.data load addresses {lmas}, not {LMAS}']
    line += f'; .data loads {" ".join(f"{v} {a}" for v, a in lmas)}'
    units = unit_names(TABLES)
    if not counted('UNITS', len(units), len(units & set(base))):
        bad.append(f'units {len(units & set(base))} of {len(units)}')
    image = Path(img22).read_bytes()
    for more, text in (addi_mutant(d, imgs, image, base, {c[0]: c for c in rows(out)}, tool),
                       row_mutant(d, imgs, image, base, out, tool)):
        bad += more
        line += text
    return bad, line


def dropped_run(d, imgs, source):
    """real()'s failures under a tool of that source, written into the new folder d."""
    d.mkdir(parents=True)
    tool = d / 'stock_variants.py'
    tool.write_text(source)
    return real(d, imgs, tool)[0]


def dropped_row(d, imgs, source):
    """The tool with its first unit's row dropped must be refused by its own count (exit 3, judged one short), and with
    that count off fail the real run by the UNITS count alone; 1 when either does not."""
    if source.count(DROP) != 1 or source.count(COUNT) != 1:
        print('VOID dropped-row tool (its text is not in the tool once)')
        return 1
    dropped = source.replace(DROP, DROP[:-1] + '[1:]:')
    n = len(unit_names(TABLES))
    bad = dropped_run(d / 'own', imgs, dropped)
    own = len(bad) == 1 and bad[0].startswith(f'e2e exit 3: stock_variants: units given {n}, judged {n - 1}:')
    print(f'{"KILLED" if own else "SURVIVED"} dropped-row tool by its own count ({"; ".join(bad) or "no failure"})')
    bad = dropped_run(d / 'off', imgs, dropped.replace(COUNT, '    if False:'))
    units = len(bad) == 1 and bad[0].startswith('units ')
    print(f'{"KILLED" if units else "SURVIVED"} dropped-row tool with its count off by the UNITS count alone '
          f'({"; ".join(bad) or "no failure"})')
    return int(not (own and units))


def main(argv):
    """Run every case and mutant; print one line each."""
    p = argparse.ArgumentParser(description='stock_variants.py selftest')
    p.add_argument('--real', nargs=4, metavar=('IMG23', 'IMG22', 'ELF23', 'ELF22'))
    a = p.parse_args(argv)
    for t in ('llvm-mc', 'ld.lld', 'llvm-objcopy', 'llvm-objdump', 'llvm-nm'):
        if run(['which', t]).returncode:
            print(f'missing {t}')
            return 2
    scratch = Path.home() / '.cache'
    scratch.mkdir(parents=True, exist_ok=True)
    rc = 0
    with tempfile.TemporaryDirectory(prefix='stock_variants_selftest.', dir=scratch) as tmp:
        d = Path(tmp)
        (d / 'base').mkdir()
        bad, judged = synthetic(d / 'base', TOOL)
        if 'run' in bad:
            print('FAIL run (the tool exited with neither 0 nor 1)')
        for n, (verdict, kind) in WANT.items():
            print(f'{"FAIL" if n in bad else "PASS"} {n} {verdict} {kind}')
        for n in CHECKS:
            print(f'{"FAIL" if n in bad else "PASS"} {n}')
        rc |= bool(bad)
        rc |= not counted('CASES', len(WANT) + len(CHECKS), judged)
        source = TOOL.read_text()
        mutants = 0
        for label, (case, old, new) in MUTANTS.items():
            m = d / f'mutant_{label.replace(" ", "_")}'
            m.mkdir()
            if source.count(old) != 1:
                print(f'VOID mutant {label} (its text is not in the tool once)')
                rc = 1
                continue
            (m / 'stock_variants.py').write_text(source.replace(old, new))
            hit = case in synthetic(m, m / 'stock_variants.py')[0]
            mutants += 1
            print(f'{"KILLED" if hit else "SURVIVED"} mutant {label} by {case}')
            rc |= not hit
        for label, (case, table, old, new) in TABLE_MUTANTS.items():
            m = d / f'table_{label.replace(" ", "_")}'
            m.mkdir()
            got = synthetic(m, TOOL, (table, old, new))[0]
            if 'void' in got:
                print(f'VOID table mutant {label} (its text is not in {table} once)')
                rc = 1
                continue
            mutants += 1
            print(f'{"KILLED" if case in got else "SURVIVED"} table mutant {label} by {case}')
            rc |= case not in got
        rc |= not counted('MUTANTS', len(MUTANTS) + len(TABLE_MUTANTS), mutants)
        if a.real:
            (d / 'real').mkdir()
            bad, line = real(d / 'real', a.real, TOOL)
            print(f'{"FAIL" if bad else "PASS"} real: {line}{"; " + "; ".join(bad) if bad else ""}')
            rc |= bool(bad)
            rc |= dropped_row(d / 'drop', a.real, source)
    print(f'selftest rc={int(rc)}')
    return int(rc)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
