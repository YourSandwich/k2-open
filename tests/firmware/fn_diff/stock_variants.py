"""Stock-variant table: each motor unit's stock function on mot_023 against mot_022, equal apart from the address map
(functions.tsv / functions_022.tsv for units; the in-place ELFs' symbols for library code and RAM objects) and its
data rows (data.tsv / data_022.tsv: those naming it as a reader and those its operands reach, by stock bytes).
usage: python3 -I tests/firmware/fn_diff/stock_variants.py --boards FILE [--tables DIR] IMG23 IMG22 ELF23 ELF22 OUT LINES
SIDE READERS: OUT '# stock_variants v3', a row per unit; LINES its differing lines; SIDE rows reached, not named;
READERS each row's readers. Exit 0 all equal, 1 a unit differs, 2 bad input or llvm failure, 3 zero/short unit count."""
import argparse
import bisect
import difflib
import hashlib
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = 0x3000
RAM = (0x20000000, 0x20020000)
IO = ((0x40000000, 0x60000000), (0xE0000000, 0x100000000))
MASK = 0xFFFFFFFF
IMAGE_CAP = 4 << 20
TABLE_CAP = 1 << 20
FLAGS = ['-M', 'no-aliases', '--triple=riscv32', '--mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc']
CALLER = ('ra', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 'a0', 'a1', 'a2', 'a3', 'a4', 'a5', 'a6', 'a7')
BRANCHES = {'beq', 'bne', 'blt', 'bge', 'bltu', 'bgeu', 'c.beqz', 'c.bnez'}
JUMPS = {'jal', 'c.jal', 'c.j'}
KINDS = {'ram': 'ram', 'io': 'io', 'data': 'pool', 'pool': 'pool'}
NO_READERS = ('C', 'alignment')
INSN = re.compile(r' *([0-9a-f]{1,8}):\s+(?:[0-9a-f]{4}|[0-9a-f]{8})\s+([a-z][a-z0-9.]*)\s*(.*)')
MEM = re.compile(r'(\w+), (-?(?:0x)?[0-9a-f]+)\((\w+)\)')
NUM = re.compile(r'-?0x[0-9a-f]+|-?[0-9]+')
HEX = re.compile(r'0x[0-9a-f]{1,8}')
SYMBOL = re.compile(r'([0-9a-f]{8}) (?:([0-9a-f]{8}) )?(\S) (\S+)')
SECTION = re.compile(r'\s*\d+\s+(\S+)\s+([0-9a-f]{8})\s+([0-9a-f]{8})\s+([0-9a-f]{8})\s*(\S*)')
State = dict[str, tuple[int, frozenset[int]]]
HEADER = 'unit\taddress_023\tsize_023\taddress_022\tsize_022\tverdict\tkinds\tlines'


class Bad(Exception):
    """An input this tool refuses, or an llvm tool that failed, named by its file."""


@dataclass(frozen=True)
class Span:
    """A named address range: a unit, a library symbol or a data object."""
    name: str
    start: int
    size: int


class Spans:
    """Spans by start address, for the span holding an address."""

    def __init__(self, spans: list[Span]):
        """The spans, sorted by start."""
        self.spans = sorted(spans, key=lambda s: s.start)
        self.starts = [s.start for s in self.spans]

    def at(self, addr):
        """The last span starting at or below addr if it holds addr (a zero size holds its start), else None."""
        i = bisect.bisect_right(self.starts, addr) - 1
        if i >= 0 and addr < self.spans[i].start + max(self.spans[i].size, 1):
            return self.spans[i]
        return None


@dataclass(frozen=True)
class Ref:
    """An address an instruction uses: its class (fn, sym, ram, io, data, pool, lit), key, and whether a target."""
    cls: str
    key: str
    addr: int
    target: bool


@dataclass
class Line:
    """One instruction: its text with each address as {} and the addresses in order."""
    text: str
    refs: list[Ref] = field(default_factory=list)

    def render(self):
        """The text with each address written as class:key."""
        return self.text.format(*(f'{r.cls}:{r.key}' for r in self.refs))


@dataclass
class Variant:
    """One stock image with its gp, unit, library symbol, code symbol start and RAM object maps, the ELF's size-0 RAM
    labels as (address, name), its data rows with their table readers, states and stock bytes (None for a .bss row),
    and .data as (address, load address, size)."""
    image: bytes
    gp: int
    units: dict[str, Span]
    unit_spans: Spans
    syms: Spans
    code_starts: set[int]
    ram: Spans
    labels: set[tuple[int, str]]
    data: Spans
    readers: dict[Span, frozenset[str]]
    states: dict[Span, str]
    contents: dict[Span, bytes | None]
    load: tuple[int, int, int]


def read_capped(path, cap):
    """A regular file's bytes, at most cap of them."""
    p = Path(path)
    if not p.is_file():
        raise Bad(f'{path}: not a regular file')
    with p.open('rb') as f:
        data = f.read(cap + 1)
    if len(data) > cap:
        raise Bad(f'{path}: over {cap} bytes')
    return data


def read_table(path, head):
    """A tab-separated table whose header starts with head: each row as its name, address and size, and its columns
    (at least as many as head)."""
    try:
        lines = read_capped(path, TABLE_CAP).decode('ascii').splitlines()
    except UnicodeDecodeError as e:
        raise Bad(f'{path}: not ASCII') from e
    if not lines or lines[0].split('\t')[:len(head)] != head:
        raise Bad(f'{path}: header is not {" ".join(head)}')
    out = []
    for n, line in enumerate(lines[1:], 2):
        cols = line.split('\t')
        if len(cols) < len(head) or not HEX.fullmatch(cols[1]) or not HEX.fullmatch(cols[2]):
            raise Bad(f'{path}:{n}: not {len(head)} columns with name, 0x address, 0x size')
        out.append((Span(cols[0], int(cols[1], 16), int(cols[2], 16)), cols))
    return out


def tool(*args):
    """An llvm tool's standard output; a failed start or a non-zero exit is an error naming it."""
    try:
        run = subprocess.run(args, capture_output=True, text=True, timeout=120, check=False)
    except (OSError, subprocess.TimeoutExpired) as e:
        raise Bad(f'{args[0]}: {e}') from e
    if run.returncode:
        raise Bad(f'{args[0]} exit {run.returncode}: {run.stderr.strip()[:200]}')
    return run.stdout


def boards(path, img23, img22):
    """Each image is its board's in the boards table (board, variant, image sha256, base, gp): the two gp values."""
    rows = {}
    for line in read_capped(path, TABLE_CAP).decode('ascii', 'replace').splitlines()[1:]:
        cols = line.split('\t')
        if len(cols) > 4 and HEX.fullmatch(cols[4]):
            rows[cols[0]] = (cols[2], int(cols[4], 16))
    gps = []
    for board, img in (('mot_023', img23), ('mot_022', img22)):
        if board not in rows or hashlib.sha256(read_capped(img, IMAGE_CAP)).hexdigest() != rows[board][0]:
            raise Bad(f'{img} is not {board}\'s image in {path}')
        gps.append(rows[board][1])
    return gps


def data_layout(elf, image_size):
    """From the ELF's section table: .data as (address, load address, size) and the .bss spans; the load address is
    stock's copy layout, .data's init bytes as the image's last bytes."""
    data, bss = [], []
    for line in tool('llvm-objdump', '-h', str(elf)).splitlines():
        m = SECTION.fullmatch(line)
        if m and RAM[0] <= int(m[3], 16) < RAM[1] and m[5] in ('DATA', 'BSS'):
            (data if m[5] == 'DATA' else bss).append((int(m[3], 16), int(m[2], 16)))
    if len(data) != 1:
        raise Bad(f'{elf}: {len(data)} DATA sections in RAM, not one')
    vma, size = data[0]
    if size > image_size:
        raise Bad(f'{elf}: .data ({size:#x} B) is longer than the image ({image_size:#x} B)')
    return (vma, BASE + image_size - size, size), bss


def stock_bytes(row, image, load, bss, path):
    """A data row's stock bytes: in place for an image row, from .data's load address for a .data row, None for a
    .bss row; a row in none of them is refused."""
    vma, lma, size = load
    if BASE <= row.start and row.start + row.size <= BASE + len(image):
        return image[row.start - BASE:row.start - BASE + row.size]
    if vma <= row.start and row.start + row.size <= vma + size:
        lo = lma - BASE + row.start - vma
        return image[lo:lo + row.size]
    if any(lo <= row.start and row.start + row.size <= lo + n for lo, n in bss):
        return None
    raise Bad(f'{path}: {row.name} at {row.start:#x} lies in neither the image, .data nor .bss')


def variant(img, gp, elf, ftable, dtable):
    """A stock image with its gp, unit table and data table, and from the ELF: its code symbols outside the units,
    every code symbol's start, its sized symbols in RAM (the objects our build links against) and size-0 RAM labels."""
    units = [u for u, _ in read_table(ftable, ['unit', 'address', 'size'])]
    if len({u.name for u in units}) != len(units):
        raise Bad(f'{ftable}: a unit listed twice')
    unit_spans = Spans(units)
    syms, starts, ram, labels = [], set(), [], set()
    for line in tool('llvm-nm', '--defined-only', '-S', '-n', str(elf)).splitlines():
        m = SYMBOL.fullmatch(line)
        if not m:
            continue
        s = Span(m[4], int(m[1], 16), int(m[2], 16) if m[2] else 0)
        if m[3] in 'TtWw':
            starts.add(s.start)
            if unit_spans.at(s.start) is None:
                syms.append(s)
        elif RAM[0] <= s.start < RAM[1]:
            if s.size:
                ram.append(s)
            else:
                labels.add((s.start, s.name))
    image = read_capped(img, IMAGE_CAP)
    load, bss = data_layout(elf, len(image))
    rows = read_table(dtable, ['object', 'address', 'size', 'state', 'readers'])
    if len({r.start for r, _ in rows}) != len(rows):
        raise Bad(f'{dtable}: an address listed twice')
    return Variant(image, gp, {u.name: u for u in units}, unit_spans, Spans(syms), starts, Spans(ram), labels,
                   Spans([r for r, _ in rows]), {r: frozenset(c[4].split(',')) - {'-'} for r, c in rows},
                   {r: c[3] for r, c in rows}, {r: stock_bytes(r, image, load, bss, dtable) for r, _ in rows}, load)


def label(v, var):
    """The data row holding RAM address v, named label:<row>, when the ELF has a size-0 symbol of the row's name at
    its start, else None."""
    d = var.data.at(v)
    return Span(f'label:{d.name}', d.start, d.size) if d and (d.start, d.name) in var.labels else None


def classify(v, var, target):
    """The class of address v, checked in order: RAM (an ELF object, else a row the ELF labels), peripheral or core,
    unit, data object, library symbol (an in-place ELF symbol may span stock data), image, other."""
    if RAM[0] <= v < RAM[1]:
        s = var.ram.at(v) or label(v, var)
        return Ref('ram', f'{s.name}+{v - s.start:#x}' if s else f'?{v:#x}', v, target)
    if any(lo <= v < hi for lo, hi in IO):
        return Ref('io', f'{v:#x}', v, target)
    for cls, spans in (('fn', var.unit_spans), ('data', var.data), ('sym', var.syms)):
        s = spans.at(v)
        if s:
            return Ref(cls, f'{s.name}+{v - s.start:#x}', v, target)
    return Ref('pool' if BASE <= v < BASE + len(var.image) else 'lit', f'{v:#x}', v, target)


def is_address(v, var):
    """A formed value counts as an address when it is in RAM, a peripheral, a data object or a library symbol, or where
    a unit or one of the ELF's code symbols starts; any other value is a plain number."""
    if classify(v, var, False).cls in ('ram', 'io', 'data', 'sym') or v in var.code_starts:
        return True
    s = var.unit_spans.at(v)
    return s is not None and s.start == v


def disassemble(elf, span):
    """The unit's instructions as (address, mnemonic, operands without the <symbol> note)."""
    out = []
    for line in tool('llvm-objdump', '-d', *FLAGS, f'--start-address={span.start:#x}',
                     f'--stop-address={span.start + span.size:#x}', str(elf)).splitlines():
        m = INSN.fullmatch(line)
        if m:
            out.append((int(m[1], 16), m[2], re.sub(r' <[^>]*>', '', m[3]).strip()))
    return out


def meet(a: State, b: State) -> State:
    """The registers two states agree on, each with the producers of both."""
    return {r: (v[0], v[1] | a[r][1]) for r, v in b.items() if r in a and a[r][0] == v[0]}


@dataclass(frozen=True)
class Insn:
    """One decoded instruction: mnemonic without c., its operands, a memory operand and a branch or jump target."""
    pc: int
    mn: str
    ops: str
    base: str
    parts: tuple[str, ...]
    mem: tuple[str, int, str] | None
    target: int | None


def decode(pc, mn, ops):
    """An instruction's parts, its memory operand (reg, offset, base) and its target."""
    parts = tuple(ops.split(', ')) if ops else ()
    m = MEM.fullmatch(ops)
    mem = (m[1], int(m[2], 0), m[3]) if m else None
    target = int(parts[-1], 16) if mn in BRANCHES | JUMPS and parts and HEX.fullmatch(parts[-1]) else None
    return Insn(pc, mn, ops, mn.removeprefix('qk.').removeprefix('c.'), parts, mem, target)


class Normalizer:
    """One unit's instructions with each address in a stable form: own-range targets as offsets, the rest as Refs.
    A forward dataflow follows registers set by lui, auipc, addi, mv and an add of one held register (base plus index),
    kept at a join only where every path agrees; a formed value is an address where used as one or is_address holds."""

    def __init__(self, span, var, raw):
        """The unit, its variant and its raw instructions; nothing marked or reached yet."""
        self.span, self.var = span, var
        self.insns = [decode(*x) for x in raw]
        self.index = {x.pc: i for i, x in enumerate(self.insns)}
        self.marked = set()
        self.rows: set[Span] = set()

    def link(self, x):
        """The register a jump or call writes, 'zero' for a plain jump, None for neither."""
        if x.mn == 'c.jal' or x.mn == 'c.jalr':
            return 'ra'
        if x.mn == 'c.jr' or x.mn == 'c.j':
            return 'zero'
        if x.mn in ('jal', 'jalr'):
            return x.parts[0] if x.mn == 'jal' else (x.mem[0] if x.mem else None)
        return None

    def address(self, x, state):
        """The address an instruction uses (memory operand or register jump) with its producers, else None."""
        if x.mem and x.mem[2] == 'gp':
            return (self.var.gp + x.mem[1]) & MASK, frozenset()
        if x.mem and x.mem[2] in state:
            v, prod = state[x.mem[2]]
            return (v + x.mem[1]) & MASK, prod
        if x.mn in ('c.jalr', 'c.jr') and x.parts and x.parts[0] in state:
            return state[x.parts[0]]
        return None

    def effect(self, i, state):
        """The state after instruction i, given the state before it; marks the producers of each address used."""
        x, out = self.insns[i], dict(state)
        used = self.address(x, state)
        if used:
            self.marked |= used[1]
        link = self.link(x)
        if link is not None and link != 'zero':
            for r in CALLER + (link,):
                out.pop(r, None)
        elif x.base in ('lui', 'auipc') and len(x.parts) == 2 and NUM.fullmatch(x.parts[1]):
            v = (int(x.parts[1], 0) << 12) & MASK
            out[x.parts[0]] = ((v + x.pc) & MASK if x.base == 'auipc' else v, frozenset([i]))
        elif x.base == 'addi' and len(x.parts) in (2, 3) and NUM.fullmatch(x.parts[-1]):
            rs = x.parts[0] if len(x.parts) == 2 else x.parts[1]
            if rs == 'gp' or rs in state:
                v0, prod = (self.var.gp, frozenset()) if rs == 'gp' else state[rs]
                v = (v0 + int(x.parts[-1], 0)) & MASK
                out[x.parts[0]] = (v, prod | {i})
                if rs != 'gp' and is_address(v, self.var):
                    self.marked |= prod
            else:
                out.pop(x.parts[0], None)
        elif x.base == 'add' and len(x.parts) in (2, 3):
            bases = [r for r in x.parts[-2:] if r in state]
            if len(bases) == 1:
                out[x.parts[0]] = state[bases[0]]
            else:
                out.pop(x.parts[0], None)
        elif x.base == 'mv' and len(x.parts) == 2 and x.parts[1] in state:
            out[x.parts[0]] = state[x.parts[1]]
        elif x.mem:
            slot = f'@{x.mem[1]}' if x.mem[2] == 'sp' else None
            if x.base.startswith(('l', 'fl')):
                out.pop(x.mem[0], None)
                if slot in state:
                    out[x.mem[0]] = state[slot]
            elif slot and x.mem[0] in state:
                out[slot] = state[x.mem[0]]
            elif slot:
                out.pop(slot, None)
        elif x.parts and x.mn not in BRANCHES:
            out.pop(x.parts[0], None)
        if link == 't0' or (x.parts and x.parts[0] == 'sp' and not x.mem and x.mn not in BRANCHES):
            for slot in [r for r in out if r.startswith('@')]:
                del out[slot]
        return out

    def flow(self):
        """Each instruction's state before it, to the fixed point. Code no edge reaches (a jump table's cases, or code
        entered from outside the unit) starts from what the nearest register jump before it carries, else empty."""
        before: list[State | None] = [None] * len(self.insns)
        work = [0] if self.insns else []
        if work:
            before[0] = {}
        dispatch: dict[int, State] = {}
        while work:
            while work:
                i = work.pop()
                after = self.effect(i, before[i] or {})
                x, nxt = self.insns[i], []
                if self.link(x) != 'zero':
                    nxt.append(i + 1)
                if x.target is not None and x.target in self.index and self.link(x) in (None, 'zero'):
                    nxt.append(self.index[x.target])
                if x.target is None and self.link(x) == 'zero' and (x.mem[2] if x.mem else x.parts[0]) != 'ra':
                    dispatch[i] = after if i not in dispatch else meet(dispatch[i], after)
                for j in nxt:
                    if j < len(self.insns):
                        new = after if before[j] is None else meet(before[j], after)
                        if new != before[j]:
                            before[j] = new
                            work.append(j)
            unreached = [i for i, s in enumerate(before) if s is None]
            if unreached:
                k = unreached[0]
                jumps = [j for j in dispatch if j < k]
                before[k] = dispatch[max(jumps)] if jumps else {}
                work.append(k)
        return before

    def place(self, v, target):
        """An address as text and refs: an offset into the unit, else {} with its Ref, and the data row holding it
        counts as reached."""
        if self.span.start <= v < self.span.start + self.span.size:
            return f'+{v - self.span.start:#x}', []
        row = self.var.data.at(v)
        if row:
            self.rows.add(row)
        return '{}', [classify(v, self.var, target)]

    def run(self):
        """The unit's lines."""
        before = self.flow()
        self.marked = set()
        for i, s in enumerate(before):
            self.effect(i, s or {})
        lines = []
        for i, x in enumerate(self.insns):
            state = before[i] or {}
            used = self.address(x, state)
            if x.target is not None:
                text, refs = self.place(x.target, True)
                lines.append(Line(f'{x.mn} {", ".join(x.parts[:-1] + (text,))}', refs))
            elif used and x.mem:
                text, refs = self.place(used[0], self.link(x) is not None)
                lines.append(Line(f'{x.mn} {x.mem[0]}, {text}({x.mem[2]})', refs))
            elif used:
                text, refs = self.place(used[0], True)
                lines.append(Line(f'{x.mn} {text}({x.parts[0]})', refs))
            elif i in self.marked:
                lines.append(Line(f'{x.mn} {", ".join(x.parts[:-1])}, ?'))
            elif x.base == 'addi' and len(x.parts) == 3 and x.parts[1] == 'gp':
                text, refs = self.place((self.var.gp + int(x.parts[2], 0)) & MASK, False)
                lines.append(Line(f'{x.mn} {x.parts[0]}, gp, {text}', refs))
            elif x.base == 'addi' and len(x.parts) in (2, 3) and NUM.fullmatch(x.parts[-1]) and \
                    (x.parts[0] if len(x.parts) == 2 else x.parts[1]) in state:
                v = (state[x.parts[0] if len(x.parts) == 2 else x.parts[1]][0] + int(x.parts[-1], 0)) & MASK
                text, refs = self.place(v, False) if is_address(v, self.var) else (x.parts[-1], [])
                lines.append(Line(f'{x.mn} {", ".join(x.parts[:-1] + (text,))}', refs))
            else:
                lines.append(Line(f'{x.mn} {x.ops}'))
        return lines


def row_pair(a23, a22, v23, v22):
    """The data rows holding two addresses when they have one size and the addresses one offset into them, else None."""
    s23, s22 = v23.data.at(a23), v22.data.at(a22)
    if s23 is None or s22 is None or s23.size != s22.size or a23 - s23.start != a22 - s22.start:
        return None
    return s23, s22


def same_word(w23, w22, v23, v22):
    """Two differing words agree when both address one thing through the address map: a unit or library symbol and
    offset, a RAM object or labelled row and offset, a data row by offset and size; other words are plain values."""
    c23, c22 = classify(w23, v23, False), classify(w22, v22, False)
    if c23.cls != c22.cls:
        return False
    if c23.cls in ('fn', 'sym'):
        return c23.key == c22.key
    if c23.cls == 'ram':
        return same_ram(c23, c22, v23, v22)
    if c23.cls == 'data':
        return row_pair(w23, w22, v23, v22) is not None
    return False


def row_diff(s23, s22, v23, v22):
    """None when two data rows of one size hold the same stock bytes (both in .bss, or each word equal or agreeing
    through same_word), else the offset and both sides' bytes of the first difference."""
    b23, b22 = v23.contents[s23], v22.contents[s22]
    if b23 is None and b22 is None:
        return None
    if b23 is None or b22 is None:
        return 0, 'bss' if b23 is None else 'data', 'bss' if b22 is None else 'data'
    for off in range(0, len(b23), 4):
        x23, x22 = b23[off:off + 4], b22[off:off + 4]
        w23, w22 = int.from_bytes(x23, 'little'), int.from_bytes(x22, 'little')
        if x23 != x22 and (len(x23) < 4 or not same_word(w23, w22, v23, v22)):
            return off, x23.hex(), x22.hex()
    return None


def same_data(r23, r22, v23, v22):
    """Two data references agree: the same offset into rows of one size whose stock bytes agree (row_diff)."""
    pair = row_pair(r23.addr, r22.addr, v23, v22)
    return pair is not None and row_diff(*pair, v23, v22) is None


def same_ram(r23, r22, v23, v22):
    """Two RAM references agree: one ELF object (or labelled row) and one offset on both sides, and where a data table
    holds either address, both hold it in a row of one name at that offset, a labelled row at one address and size."""
    if r23.key.startswith('?') or r22.key.startswith('?') or r23.key != r22.key:
        return False
    d23, d22 = v23.data.at(r23.addr), v22.data.at(r22.addr)
    if d23 is None or d22 is None:
        return d23 is None and d22 is None
    if r23.key.startswith('label:') and (d23.start, d23.size) != (d22.start, d22.size):
        return False
    return d23.name == d22.name and r23.addr - d23.start == r22.addr - d22.start


def ref_kind(r23, r22, v23, v22):
    """None when two references agree, else their difference's kind (call, addr, ram, io or pool)."""
    if r23.cls == r22.cls == 'ram':
        return None if same_ram(r23, r22, v23, v22) else 'ram'
    if r23.cls == r22.cls == 'data':
        return None if same_data(r23, r22, v23, v22) else 'pool'
    if r23.cls == r22.cls == 'pool':
        return None if r23.addr == r22.addr else 'pool'
    if (r23.cls, r23.key) == (r22.cls, r22.key):
        return None
    if r23.target:
        return 'call'
    return KINDS.get(r23.cls if r23.cls == r22.cls else '', 'addr')


def compare(n23, n22, v23, v22):
    """The differing lines of two normalized units as (index, kind, text 023, text 022)."""
    if len(n23) != len(n22):
        out = []
        sm = difflib.SequenceMatcher(None, [x.render() for x in n23], [x.render() for x in n22], autojunk=False)
        for op, i1, i2, j1, j2 in sm.get_opcodes():
            for k in range(max(i2 - i1, j2 - j1) if op != 'equal' else 0):
                out.append((i1 + k, 'size', n23[i1 + k].render() if i1 + k < i2 else '-',
                            n22[j1 + k].render() if j1 + k < j2 else '-'))
        return out
    out = []
    for i, (a, b) in enumerate(zip(n23, n22)):
        if a.text != b.text or len(a.refs) != len(b.refs):
            out.append((i, 'insn', a.render(), b.render()))
            continue
        kinds = [k for k in (ref_kind(x, y, v23, v22) for x, y in zip(a.refs, b.refs)) if k]
        if kinds:
            out.append((i, kinds[0], a.render(), b.render()))
    return out


def wrap(img, out):
    """The raw image as an ELF whose .text starts at BASE, the way the stock listings were made."""
    tool('llvm-objcopy', '-I', 'binary', '-O', 'elf32-littleriscv', '--strip-all', '--change-section-address',
         f'.data={BASE:#x}', '--rename-section=.data=.text,alloc,load,contents,code', str(img), str(out))
    return out


def compare_rows(rows23, rows22, v23, v22):
    """The differing lines of a unit's read data rows on each side, paired by address: a count or a size that
    differs, else each pair whose stock bytes differ, at its first difference."""
    if len(rows23) != len(rows22):
        return [('rows', 'data', f'{len(rows23)} rows: ' + ','.join(s.name for s in rows23),
                 f'{len(rows22)} rows: ' + ','.join(s.name for s in rows22))]
    out = []
    for i, (s23, s22) in enumerate(zip(rows23, rows22)):
        if s23.size != s22.size:
            out.append((f'row{i}', 'data', f'{s23.name} {s23.size:#x} B', f'{s22.name} {s22.size:#x} B'))
            continue
        d = row_diff(s23, s22, v23, v22)
        if d:
            out.append((f'row{i}', 'data', f'{s23.name}+{d[0]:#x} {d[1]}', f'{s22.name}+{d[0]:#x} {d[2]}'))
    return out


def normalize(unit, var, elf):
    """A unit's lines and the data rows its operands reach; none for a unit its variant's table lacks."""
    if unit is None:
        return [], set()
    n = Normalizer(unit, var, disassemble(elf, unit))
    return n.run(), n.rows


def read_rows(name, var, reached):
    """The data rows a unit reads, by address: those whose readers name it and those its operands reach."""
    return sorted(reached | {r for r, units in var.readers.items() if name in units}, key=lambda s: s.start)


def unit_row(name, v23, v22, e23, e22):
    """One unit's table row, its differing lines, and the data rows its operands reach on 023 and on 022."""
    u23, u22 = v23.units.get(name), v22.units.get(name)
    (n23, c23), (n22, c22) = normalize(u23, v23, e23), normalize(u22, v22, e22)
    diff: list[tuple[int | str, str, str, str]]
    if u23 is None or u22 is None:
        diff = [(0, 'missing', '-' if u23 is None else 'listed', '-' if u22 is None else 'listed')]
    else:
        diff = list(compare(n23, n22, v23, v22))
        if u23.size != u22.size and all(k != 'size' for _, k, _, _ in diff):
            diff.insert(0, (0, 'size', f'{u23.size:#x} B', f'{u22.size:#x} B'))
        diff += compare_rows(read_rows(name, v23, c23), read_rows(name, v22, c22), v23, v22)
    cells = [f'{u.start:#x}\t{u.size:#x}' if u else '-\t-' for u in (u23, u22)]
    row = '\t'.join([name, *cells, 'differ' if diff else 'equal', ','.join(sorted({k for _, k, _, _ in diff})) or '-',
                     str(len(diff))])
    return row, [f'{name}\t{i}\t{k}\t{x}\t{y}' for i, k, x, y in diff], (c23, c22)


def side_lines(v23, v22, reached):
    """Per unit and variant, each row its operands reach that its readers column lacks, for rows whose state names
    readers (data_check's rule: C and alignment rows name none)."""
    out = []
    for i, (tag, var) in enumerate((('023', v23), ('022', v22))):
        for name in sorted(reached):
            for r in sorted(reached[name][i], key=lambda s: s.start):
                if name not in var.readers[r] and var.states[r] not in NO_READERS:
                    out.append(f'{name}\t{tag}\t{r.name}\t{r.start:#x}\t{var.states[r]}\treader not in table')
    return out


def reader_lines(v23, v22, reached):
    """Each data row's readers per variant with their source: table (its readers column), code (the unit's operands
    reach it) or both; a row with neither gets one line with unit and source '-'."""
    out = []
    for i, (tag, var) in enumerate((('023', v23), ('022', v22))):
        for r in var.data.spans:
            table, code = var.readers[r], {n for n, rows in reached.items() if r in rows[i]}
            for u in sorted(table | code):
                source = 'both' if u in table and u in code else 'table' if u in table else 'code'
                out.append(f'{r.name}\t{r.start:#x}\t{tag}\t{u}\t{source}')
            if not table | code:
                out.append(f'{r.name}\t{r.start:#x}\t{tag}\t-\t-')
    return out


def main(argv):
    """Write the table, the lines, the side lines and the readers; exit 0 all equal, 1 a unit differs, 2 refused, 3 a
    zero or short unit count (nothing written)."""
    p = argparse.ArgumentParser(description='stock-variant table of the motor units')
    p.add_argument('--boards', required=True, help='boards table: the images\' sums (mot_023, mot_022) and gp')
    p.add_argument('--tables', default=str(HERE.parents[2] / 'firmware' / 'motor'),
                   help='folder of functions.tsv, functions_022.tsv, data.tsv, data_022.tsv')
    for name in ('img23', 'img22', 'elf23', 'elf22', 'out', 'lines', 'side', 'readers'):
        p.add_argument(name)
    a = p.parse_args(argv)
    t = Path(a.tables)
    inputs = [('img23', a.img23), ('img22', a.img22), ('elf23', a.elf23), ('elf22', a.elf22),
              ('functions23', t / 'functions.tsv'), ('functions22', t / 'functions_022.tsv'),
              ('data23', t / 'data.tsv'), ('data22', t / 'data_022.tsv')]
    try:
        gp23, gp22 = boards(a.boards, a.img23, a.img22)
        v23 = variant(a.img23, gp23, a.elf23, t / 'functions.tsv', t / 'data.tsv')
        v22 = variant(a.img22, gp22, a.elf22, t / 'functions_022.tsv', t / 'data_022.tsv')
        sums = ' '.join(f'{n} {hashlib.sha256(read_capped(f, IMAGE_CAP)).hexdigest()[:16]}' for n, f in inputs)
        scratch = Path.home() / '.cache'
        scratch.mkdir(parents=True, exist_ok=True)
        rows, lines, reached = [], [], {}
        given = set(v23.units) | set(v22.units)
        with tempfile.TemporaryDirectory(prefix='stock_variants.', dir=scratch) as d:
            e23, e22 = wrap(a.img23, Path(d) / 'm23.elf'), wrap(a.img22, Path(d) / 'm22.elf')
            for name in sorted(given):
                row, more, reached[name] = unit_row(name, v23, v22, e23, e22)
                rows.append(row)
                lines += more
    except Bad as e:
        print(f'stock_variants: {e}', file=sys.stderr)
        return 2
    count = f'units given {len(given)}, judged {len(rows)}'
    if not 0 < len(rows) == len(given):
        print(f'stock_variants: {count}: a zero or short unit count, nothing written', file=sys.stderr)
        return 3
    side = side_lines(v23, v22, reached)
    loads = '; '.join(f'{t} vma {v.load[0]:#x} lma {v.load[1]:#x} size {v.load[2]:#x}'
                      for t, v in (('023', v23), ('022', v22)))
    Path(a.out).write_text(f'# stock_variants v3\n# {sums}\n# data_load {loads}\n{HEADER}\n'
                           + ''.join(r + '\n' for r in rows))
    Path(a.lines).write_text('# stock_variants_lines v3\nunit\tindex\tkind\tstock_023\tstock_022\n'
                             + ''.join(x + '\n' for x in lines))
    Path(a.side).write_text('# stock_variants_side v3\nunit\tvariant\tobject\taddress\tstate\tkind\n'
                            + ''.join(x + '\n' for x in side))
    Path(a.readers).write_text('# stock_variants_readers v3\nobject\taddress\tvariant\tunit\tsource\n'
                               + ''.join(x + '\n' for x in reader_lines(v23, v22, reached)))
    differ = sum(r.split('\t')[5] == 'differ' for r in rows)
    print(f'stock_variants: {count}, {len(rows) - differ} equal, {differ} differ, {len(side)} reader not in table')
    return 1 if differ else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
