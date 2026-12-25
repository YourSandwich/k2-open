"""The motor boards' per-function differential in Renode's QingKe model, by call_diff's row tables (qk_diff.md).

usage: K2_SLOT_HELD=1 python3 tests/firmware/fn_diff/qk_diff.py [--cases N] [--seed S] [--mutants auto|none]
         [--stack-fill zero|rand] [--runs-per-renode N] [--boards FILE] [--map DEFSYMS] [--dump-calls]
         <board> <stock image> <ours elf> <new out dir> <table>...
Exit 0 every row PROVEN, 1 a MISMATCH or SURVIVOR, else 2 a setup fault, a NOTRUN or REFUSED row (qk_diff.md, Verdicts).
"""
import argparse
import base64
import hashlib
import os
import random
import re
import struct
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

HERE = Path(__file__).resolve().parent
RENODE_DIR = HERE.parents[1] / 'emulator' / 'renode'
RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
# NFILL is qk_diff's own (call_diff.c keeps 24): each code@ fill takes one of the NSTUB recorders, so at most 32 of
# them, plus 32 state fills, above the 24 today's largest rows need
NARG, NCHOICE, NFILL, NSTUB = 8, 8, 64, 32
RAM, RAM_SIZE = 0x20000000, 0x10000
SCRATCH, BLOCK, NBLOCK = 0x20010000, 0x100, 16
STACK, STACK_TOP = 0x2001C000, 0x2001F000
DONE, TRAP = 0xF0020000, 0xF0020010
WINDOWS = (('ram', RAM, RAM_SIZE), ('scratch', SCRATCH, BLOCK * NBLOCK), ('periph', 0x40000000, 0x30000),
           ('core', 0xE000E000, 0x2000))
BUDGET = '0.01'
# Renode holds ~230-570 KB a run while the driver reads its windows (qk_diff.md, Running it): ~2.3 GB at most.
RUNS_PER_RENODE = 4000
SAVED = ['S0', 'S1'] + [f'S{i}' for i in range(2, 12)] + ['SP']
BRANCHES = {'beq', 'bne', 'blt', 'bge', 'bltu', 'bgeu', 'c.beqz', 'c.bnez'}
WFI, J_BACK = 0x10500073, 0xFFDFF06F
CODE, NCALL, STRCAP, NRET, OUTCAP, IMAGE_END = 0xF0020100, 64, 256, 8, 64, 0x78000
# A k argument logs the run stack from it to its top: the frames of the rows it serves span under 0x100 there.
FRAMECAP = 0x400
TAIL = re.compile(r'(\d{1,9})/(\d{1,9}):[0-9a-f]{16}')
# Renode keeps F registers 64 bits wide and NaN-boxes singles even on RV32F: an unboxed value reads as NaN.
BOX = 0xFFFFFFFF00000000
FLASH_ALIAS, SRAM_END, PRE = 0x08000000, 0x20020000, DONE + 0x800
# The fetch guard (qk_diff.md, Layout of a case), locked PMP entries as (pmpaddr, pmpcfg byte): code runs from flash,
# its alias, SRAM and the sentinel page only, loads and stores reach everything. Any other fetch traps as mcause 1;
# unguarded, Renode aborts the machine there and never returns from RunFor.
TOR_RW, TOR_RWX, NAPOT_RW = 0x8B, 0x8F, 0x9B
PMP = [(IMAGE_END >> 2, TOR_RWX), (FLASH_ALIAS >> 2, TOR_RW), ((FLASH_ALIAS + IMAGE_END) >> 2, TOR_RWX),
       (RAM >> 2, TOR_RW), (SRAM_END >> 2, TOR_RWX), (DONE >> 2, TOR_RW), ((DONE + 0x1000) >> 2, TOR_RWX),
       (0xFFFFFFFF, NAPOT_RW)]


class Setup(Exception):
    """A row, an image or Renode that the differential cannot run on: exit 2."""


@dataclass
class Row:
    name: str
    stock: int
    args: list = field(default_factory=list)
    ret: str = '-'
    fills: list = field(default_factory=list)
    key: str = ''
    notrun: str = ''
    stubs: list = field(default_factory=list)


def parse_callee(text, what):
    """call_diff's ':ARGS:RET[=V,...|=(V,A-B,...)][>N:LEN=(V,...)|>N:LEN=hHEX]...' after a callee's address, with
    qk_diff's p(N) (1-256 bytes logged at the pointer), RET !N (its Nth call ends the case, ! its first) and in-turn
    out-writes >N:LEN=[V,...]: a recorder spec for the driver, its addresses left empty."""
    m = re.fullmatch(r':([^:]*):([-ilfd]|![0-9]*)(.*)', text)
    if not m:
        raise Setup(f'{what}: :ARGS:RET...')
    letters, ret, rest = m.groups()
    nth = 0
    if ret.startswith('!'):
        nth = int(ret[1:] or 1) if len(ret) <= 3 else 0
        ret = '!'
        if not 0 < nth <= NCALL:
            raise Setup(f'{what}: RET !N ends the case at the stub\'s Nth call, N 1-{NCALL}')
    args = [] if letters == '-' else [(x, int(n) if n else 16) for x, n in re.findall(r'([ilfdpsvk])(?:\((\d+)\))?',
                                                                                      letters)]
    if letters != '-' and (re.sub(r'[ilfdpsvk](\(\d+\))?', '', letters) or not 0 < len(args) <= NARG
                           or re.search(r'[ilfdsvk]\(', letters) or any(not 0 < n <= STRCAP for _, n in args)):
        raise Setup(f'{what}: ARGS {letters!r}: letters i l f d p s v k, p(N) with N 1-{STRCAP}, at most {NARG}')
    names = [x for x, _ in args]
    if 'v' in names and (names[-1] != 'v' or names.count('v') > 1 or 'f' in names or 'd' in names):
        raise Setup(f'{what}: v is the last letter and goes with no f or d')
    st = {'at': [], 'args': args, 'ret': ret, 'rets': [], 'draw': [], 'outs': [], 'end': nth}
    if rest.startswith('=('):
        end = rest.index(')') if ')' in rest else -1
        st['draw'] = parse_choices(rest[2:end]) if end > 0 else []
        if end < 0:
            raise Setup(f'{what}: an unclosed =(')
        rest = rest[end + 1:]
    elif rest.startswith('='):
        m = re.match(r'=((?:0x[0-9a-fA-F]{1,16}|[0-9]{1,20})(?:,(?:0x[0-9a-fA-F]{1,16}|[0-9]{1,20}))*)', rest)
        if not m or len(m[1].split(',')) > NRET:
            raise Setup(f'{what}: returns =V,... at most {NRET}')
        st['rets'] = [int(v, 0) & 0xFFFFFFFFFFFFFFFF for v in m[1].split(',')]
        rest = rest[m.end():]
    if nth and (st['rets'] or st['draw']):
        raise Setup(f'{what}: a ! stub never returns, so it takes no return values')
    while rest:
        m = re.match(r'>(\d+):(\d+)=(?:\(([^)]*)\)|\[([^\]]*)\]|h([0-9a-fA-F]+))', rest)
        if not m:
            raise Setup(f'{what}: out-write {rest!r}: >N:LEN=(V,...), >N:LEN=[V,...] or >N:LEN=hHEX')
        arg, n, hexed = int(m[1]), int(m[2]), m[5]
        if arg >= len(args) or args[arg][0] in 'fd' or not 0 < n <= (OUTCAP if hexed is not None else 4) \
                or (hexed is not None and len(hexed) != 2 * n):
            raise Setup(f'{what}: out-write {m[0]!r}: an integer argument, LEN 1-4 with values, 1-{OUTCAP} with hex')
        st['outs'].append((arg, n, parse_choices(m[3]) if m[3] is not None else None, hexed,
                           parse_turn(m[4]) if m[4] is not None else None))
        rest = rest[m.end():]
    return st


def parse_stub(item, row):
    m = re.fullmatch(r'(0x[0-9a-fA-F]{1,8})(?:@(0x[0-9a-fA-F]{1,8}))?(:.*)', item)
    if not m:
        raise Setup(f'row {row.name}: stub {item!r}: ADDR[@OURS]:ARGS:RET...')
    st = parse_callee(m[3], f'row {row.name}: stub {item!r}')
    st['at'] = [num(m[1])] + ([num(m[2])] if m[2] else [])
    if st['at'][0] == row.stock:
        raise Setup(f'row {row.name}: stub {item!r} sits on the row\'s own entry')
    return st


def num(text):
    if not re.fullmatch(r'0x[0-9a-fA-F]{1,8}|[0-9]{1,10}', text) or int(text, 0) > 0xFFFFFFFF:
        raise Setup(f'not a 32-bit number: {text!r}')
    return int(text, 0)


def in_window(at, n):
    return any(base <= at and at + n <= base + size for _, base, size in WINDOWS)


def parse_choices(text):
    items = text.split(',')
    if not 0 < len(items) <= NCHOICE:
        raise Setup(f'value list {text!r}: 1 to {NCHOICE} items')
    out = []
    for item in items:
        lo, _, hi = item.partition('-')
        lo_v, hi_v = num(lo), num(hi) if hi else num(lo)
        if hi_v < lo_v:
            raise Setup(f'value range {item!r} runs backwards')
        out.append((lo_v, hi_v))
    return out


def parse_turn(text):
    """An in-turn out-write's 'V,...': 1 to NCHOICE plain values, its stub's k-th call in a case writing V[k % n]."""
    items = text.split(',')
    if not 0 < len(items) <= NCHOICE:
        raise Setup(f'in-turn list [{text}]: 1 to {NCHOICE} values')
    return [num(item) for item in items]


def parse_args(text):
    if text == '-':
        return []
    args = []
    for letter, choices in re.findall(r'([ilfdpc])(?:\(([^)]*)\))?', text):
        if choices and letter not in 'if':
            raise Setup(f'args {text!r}: only i and f take a value list')
        args.append((letter, parse_choices(choices) if choices else None))
    if re.sub(r'[ilfdpc](\([^)]*\))?', '', text) or not 0 < len(args) <= NARG:
        raise Setup(f'args {text!r}: letters i l f d p c, 1 to {NARG}')
    return args


def parse_fill(item):
    m = re.fullmatch(r'(rand|zero|float|word|ptr|code|seq)@(0x[0-9a-fA-F]+|[0-9]+)(.*)', item)
    if not m:
        raise Setup(f'fill {item!r}')
    op, at_text, rest = m.groups()
    at = num(at_text)
    if op == 'seq':
        values = re.fullmatch(r'=\(([^)]*)\)', rest)
        items = values[1].split(',') if values else []
        if not 2 <= len(items) <= NCHOICE or at % 4 or not any(
                name in ('periph', 'core') and base <= at and at + 4 <= base + size for name, base, size in WINDOWS):
            raise Setup(f'fill {item!r}: seq@A=(V,...), 2-{NCHOICE} words, A word-aligned in the periph or core window')
        return op, at, 4, [num(v) for v in items]
    if op == 'code':
        if at % 4 or not in_window(at, 4):
            raise Setup(f'fill {item!r}: code@A outside the windows or misaligned')
        return op, at, 4, parse_callee(rest, f'fill {item!r}')
    n, value = 4, 0
    if op in ('rand', 'zero', 'float'):
        if not rest.startswith('+'):
            raise Setup(f'fill {item!r}: {op}@A+N')
        n = num(rest[1:])
    elif op == 'word':
        if not rest.startswith('='):
            raise Setup(f'fill {item!r}: word@A=V')
        value = num(rest[1:])
    elif rest:
        raise Setup(f'fill {item!r}: ptr@A')
    if n == 0 or not in_window(at, n) or (op != 'rand' and op != 'zero' and at % 4):
        raise Setup(f'fill {item!r}: outside the windows, empty or misaligned')
    if op == 'float' and n % 4:
        raise Setup(f'fill {item!r}: float@A+N in whole words')
    return op, at, n, value


def table_sum(path):
    """The sha256 of a row table's bytes: the table half of each of its rows' identity (qk_units)."""
    try:
        return hashlib.sha256(Path(path).read_bytes()).hexdigest()
    except OSError as e:
        raise Setup(f'{path}: {e.strerror}') from e


def read_rows(path):
    lines = Path(path).read_text().splitlines()
    head = 'function address stock_size name_source known args ret fills stubs'.split()
    if not lines or lines[0].split('\t') != head:
        raise Setup(f'{path}: not a call_diff table (header {" ".join(head)})')
    rows = []
    for line in lines[1:]:
        cols = line.split('\t')
        if len(cols) != len(head):
            raise Setup(f'{path}: a row has {len(cols)} columns, not {len(head)}')
        name, address, _, _, _, args, ret, fills, stubs = cols
        if not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]{0,63}', name) or ret not in ('-', 'i', 'l', 'f', 'd', 'n'):
            raise Setup(f'{path}: row {name!r}: name, or ret {ret!r} not one of - i l f d n')
        row = Row(name, num(address))
        rows.append(row)
        row.args, row.ret = parse_args(args), ret
        row.fills = [] if fills == '-' else [parse_fill(item) for item in fills.split(' ')]
        row.stubs = [] if stubs == '-' else [parse_stub(item, row) for item in stubs.split(' ')]
        if len(row.fills) > NFILL:
            raise Setup(f'{path}: row {name}: more than {NFILL} fills')
        if any(sum(at < s + 4 and s < at + n for _, at, n, _ in row.fills) > 1
               for op, s, _, _ in row.fills if op == 'seq'):
            raise Setup(f'{path}: row {name}: a seq@ word shares its address with another fill')
        for i, (op, at, n, value) in enumerate(row.fills):
            if op == 'code':
                value['at'] = [CODE + 0x10 * len(row.stubs)]
                row.stubs.append(value)
                row.fills[i] = (op, at, n, value['at'][0])
        for i, (letter, _) in enumerate(row.args):
            if letter == 'c':
                at = CODE + 0x10 * len(row.stubs)
                row.stubs.append({'at': [at], 'args': [('p', 16)] * 4, 'ret': 'i', 'rets': [], 'draw': [], 'outs': [],
                                  'end': 0})
                row.args[i] = ('c', [(at, at)])
        ats = sorted(a for st in row.stubs for a in st['at'])
        if len(row.stubs) > NSTUB or any(a == b for a, b in zip(ats, ats[1:])):
            raise Setup(f'{path}: row {name}: more than {NSTUB} recorders, or two at one address')
        ends = any(st['end'] for st in row.stubs)
        if ends and ret != 'n':
            raise Setup(f'{path}: row {name}: a ! stub ends cases only in a ret n row')
        if ret == 'n' and not ends:
            row.notrun = 'ret n (a function that never returns) needs a ! stub to end its cases'
    return rows


def word_value(r):
    """call_diff's word_value: small, an edge of a type, a byte, or any value, a quarter each."""
    edges = (0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0x7fff, 0x8000, 0xffff, 0x10000, 0x7fffffff, 0x80000000,
             0xfffffffe, 0xffffffff)
    return (r.randrange(16), r.choice(edges), r.randrange(256), r.getrandbits(32))[r.randrange(4)]


def float_value(r):
    """call_diff's three float classes, its edges with sNaN, a negative NaN and subnormals added, and two more:
    a subnormal and an exponent of 250-254, a fifth each."""
    edges = (0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x40000000, 0x42c80000, 0x447a0000,
             0x3dcccccd, 0x00000001, 0x00800000, 0x7f7fffff, 0x7f800000, 0xff800000, 0x7fc00000, 0x7f800001,
             0xffc00000, 0x007fffff, 0x80000001, 0x807fffff)
    sign = r.getrandbits(1) << 31
    kind = r.randrange(5)
    if kind == 0:
        return r.choice(edges)
    if kind == 1:
        return struct.unpack('<I', struct.pack('<f', (r.randrange(2001) - 1000) / (1 << r.randrange(8))))[0]
    if kind == 2:
        return sign | (117 + r.randrange(21)) << 23 | r.getrandbits(23)
    if kind == 3:
        return sign | (r.getrandbits(23) or 1)
    return sign | (250 + r.randrange(5)) << 23 | r.getrandbits(23)


def double_value(r):
    """call_diff's double_value."""
    edges = (0, 0x8000000000000000, 0x3ff0000000000000, 0xbff0000000000000, 0x3fe0000000000000, 0x4059000000000000,
             0x7ff0000000000000, 0xfff0000000000000, 0x7ff8000000000000, 1, 0x7fefffffffffffff)
    kind = r.randrange(3)
    if kind == 0:
        return r.choice(edges)
    if kind == 1:
        return struct.unpack('<Q', struct.pack('<d', (r.randrange(2001) - 1000) / (1 << r.randrange(8))))[0]
    return r.getrandbits(1) << 63 | (1013 + r.randrange(21)) << 52 | r.getrandbits(52)


def draw_arg(r, letter, choices):
    if choices:
        lo, hi = r.choice(choices)
        return lo + r.randrange(hi - lo + 1)
    return {'i': lambda: word_value(r), 'f': lambda: float_value(r), 'l': lambda: r.getrandbits(64),
            'd': lambda: double_value(r)}[letter]()


def case_state(row, seed, k, out):
    """Case k's RAM and scratch files, its writes into the peripheral windows and its argument registers."""
    r = random.Random(f'{seed}:{k}')
    mem = {SCRATCH: bytearray(r.randbytes(BLOCK * NBLOCK)), RAM: bytearray(r.randbytes(RAM_SIZE))}
    writes, blocks = [], iter(range(SCRATCH, SCRATCH + BLOCK * NBLOCK, BLOCK))

    def put(at, data):
        for base, buf in mem.items():
            if base <= at < base + len(buf):
                buf[at - base:at - base + len(data)] = data
                return
        writes.append((at, bytes(data)))

    def block():
        b = next(blocks, None)
        if b is None:
            raise Setup(f'row {row.key}: more than {NBLOCK} scratch blocks')
        return b

    for op, at, n, value in row.fills:
        if op == 'rand':
            put(at, r.randbytes(n))
        elif op == 'zero':
            put(at, bytes(n))
        elif op == 'float':
            put(at, b''.join(struct.pack('<I', float_value(r)) for _ in range(n // 4)))
        elif op == 'seq':
            put(at, struct.pack('<I', value[0]))
        else:
            put(at, struct.pack('<I', value if op in ('word', 'code') else block()))
    regs, ni, nf = [], 0, 0
    for letter, choices in row.args:
        v = block() if letter == 'p' else draw_arg(r, letter, choices)
        if letter == 'f' and nf < 8:
            regs.append((f'F{10 + nf}', BOX | v))
            nf += 1
        elif letter in ('l', 'd'):
            if ni > 6:
                raise Setup(f'row {row.key}: a 64-bit argument past a6/a7 goes on the stack, not supported')
            regs += [(f'A{ni}', v & 0xFFFFFFFF), (f'A{ni + 1}', v >> 32)]
            ni += 2
        else:
            if ni > 7:
                raise Setup(f'row {row.key}: more than eight integer register arguments')
            regs.append((f'A{ni}', v))
            ni += 1
    (out / f'{k}.ram').write_bytes(mem[RAM])
    (out / f'{k}.scratch').write_bytes(mem[SCRATCH])
    return writes, regs, r.getrandbits(32) | 1


def tool(*cmd):
    try:
        return subprocess.run(cmd, check=True, capture_output=True, text=True, timeout=120).stdout
    except (OSError, subprocess.SubprocessError) as e:
        raise Setup(f'{cmd[0]}: {e}') from e


def string_ranges(elf):
    """Ours' sections of string literals (flags A and S), the only places the pointer rule reads ours' words at."""
    ranges = []
    for line in tool('llvm-readelf', '-S', '-W', str(elf)).splitlines():
        m = re.match(r'\s*\[\s*\d+\]\s+\S+\s+\S+\s+([0-9a-f]{8})\s+[0-9a-f]+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([A-Za-z]+)'
                     r'\s+\d+\s+\d+\s+\d+$', line)
        if m and 'A' in m[3] and 'S' in m[3]:
            ranges.append((int(m[1], 16), int(m[1], 16) + int(m[2], 16)))
    return ranges


def ours_symbols(elf):
    """Each defined function of ours: entry and size, from llvm-nm."""
    syms = {}
    for line in tool('llvm-nm', '--defined-only', '-S', str(elf)).splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[2] in ('T', 't'):
            syms[parts[3]] = (int(parts[0], 16), int(parts[1], 16))
    return syms


def mutants(elf, entry, size):
    """A return (c.jr ra) at the entry, then each branch with its condition inverted, as (address, width, value)."""
    out = [('entry', entry, 2, 0x8082)]
    listing = tool('llvm-objdump', '-d', '-M', 'no-aliases', '--triple=riscv32',
                   '--mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc', f'--start-address={entry:#x}',
                   f'--stop-address={entry + size:#x}', str(elf))
    for at, code, mnemonic in re.findall(r'^ *([0-9a-f]+): ([0-9a-f]{4}(?:[0-9a-f]{4})?) +\t(\S+)', listing, re.M):
        if mnemonic in BRANCHES:
            v, width, where = int(code, 16), len(code) // 2, int(at, 16)
            out.append((f'{mnemonic} at {where:#x}', where, width, v ^ (1 << 13 if width == 2 else 1 << 12)))
    return out


def board_row(boards, board, image):
    for line in Path(boards).read_text().splitlines()[1:]:
        name, _, sha, base, gp, pair = line.split('\t')
        if name == board:
            break
    else:
        raise Setup(f'no board {board} in {boards}')
    data = Path(image).read_bytes()
    if hashlib.sha256(data).hexdigest() != sha:
        raise Setup(f'{image} is not {board}\'s image {sha[:8]}')
    base, gp, pair = int(base, 16), int(gp, 16), int(pair, 16)
    auipc, addi = struct.unpack_from('<II', data, pair - base)
    if auipc & 0xFFF != 0x197 or addi & 0xFFFFF != 0x18193:
        raise Setup(f'{board}: no auipc gp / addi gp at {pair:#x}')
    derived = (pair + (auipc & 0xFFFFF000) + ((addi >> 20) - ((addi >> 31) << 12))) & 0xFFFFFFFF
    if derived != gp:
        raise Setup(f'{board}: the image sets gp {derived:#x}, {boards} says {gp:#x}')
    return base, gp


DRIVER = r'''
import clr
clr.AddReference('System.Security.Cryptography')
clr.AddReference('System.Diagnostics.Process')
clr.AddReference('Infrastructure')
import System
from Antmicro.Renode.Peripherals.Bus import Access, BusHookDelegate, SysbusAccessWidth
c = monitor.Machine['sysbus.cpu']
b = monitor.Machine.SystemBus
qingke = monitor.Machine['sysbus.qingke']
sha = System.Security.Cryptography.SHA1.Create()
tail = System.Security.Cryptography.IncrementalHash.CreateHash(System.Security.Cryptography.HashAlgorithmName.SHA256)
zero = dict((n, System.Array.CreateInstance(System.Byte, s)) for n, a, s in WINDOWS)
zstack = System.Array.CreateInstance(System.Byte, STACK_TOP - STACK)
out = open(RESULTS, 'w')
dump = open(DUMPS, 'w') if DUMPS else None
ref = {}
dead = set(DEAD)
def first_diff(x, y, start=0):
    for i in xrange(start, x.Length):
        if x[i] != y[i]:
            return i
def same_bytes(xv, yv):
    if not (STOCK_LO <= xv < STOCK_HI and any(lo <= yv < hi for lo, hi in STRINGS)):
        return None
    (n, xd), (m, yd) = cstring(xv), cstring(yv)
    k = STRCAP if n is None else n + 1
    if n != m or any(xd[j] != yd[j] for j in xrange(k)):
        return None
    if n is None:
        rec['unterm'] += 1
    return hexof(xd, k)
def real_diff(x, y, a, ptrs):
    i = first_diff(x, y)
    while i is not None:
        w = i - i % 4
        if w + 4 > x.Length:
            return i
        xv, yv = int(System.BitConverter.ToUInt32(x, w)), int(System.BitConverter.ToUInt32(y, w))
        if MAP.get(yv) != xv:
            pointed = same_bytes(xv, yv)
            if pointed is None:
                return i
            ptrs.append('%x:%x:%x:%s' % (a + w, xv, yv, pointed))
        i = first_diff(x, y, w + 4)
def outcome(regs):
    pc = regs['PC']
    if DONE <= pc < DONE + 8:
        return 'done'
    if TRAP <= pc < TRAP + 8:
        return 'wild %x' % regs['MEPC'] if regs['MCAUSE'] == 1 else 'trap'
    return 'hang'
EDGES = (0, 1, 2, 3, 0x7f, 0x80, 0xff, 0x100, 0x7fff, 0x8000, 0xffff, 0x10000, 0x7fffffff, 0x80000000,
         0xfffffffe, 0xffffffff)
rec = {'stubs': [], 'seqs': [], 'hooked': [], 'calls': [], 'n': 0, 'dn': 0, 'per': [], 'rng': 1, 'errors': [],
       'sites': set(), 'unterm': 0, 'fmtref': 0}
def xs():
    s = rec['rng']
    s ^= (s << 13) & 0xFFFFFFFF
    s ^= s >> 17
    s ^= (s << 5) & 0xFFFFFFFF
    rec['rng'] = s
    return s
def word_value():
    k = xs() % 4
    return xs() % 16 if k == 0 else EDGES[xs() % len(EDGES)] if k == 1 else xs() % 256 if k == 2 else xs()
def choice(ch):
    lo, hi = ch[xs() % len(ch)]
    return lo + xs() % (hi - lo + 1)
def where(p):
    for n, a, s in WINDOWS:
        if a <= p < a + s:
            return 'w'
    if STACK <= p < STACK_TOP:
        return 'stack'
    return 'image' if p < IMAGE_END or 0x08000000 <= p < 0x08000000 + IMAGE_END else 'x'
def hexof(data, n):
    return System.BitConverter.ToString(data, 0, n) if n else ''
def ptr_log(p, n, out_only):
    k = where(p)
    if out_only or k == 'x':
        return k if out_only else 'x%x' % p
    return ('w%x:' % p if k == 'w' else k + ':') + hexof(b.ReadBytes(p, n), n)
def frame_log(p):
    if where(p) != 'stack':
        return 'frame-' + where(p)
    n = STACK_TOP - p
    if n > FRAMECAP:
        raise Exception('a k argument %x lies %d bytes below the stack top, past %d' % (p, n, FRAMECAP))
    return 'frame:' + hexof(b.ReadBytes(p, n), n)
def cstring(p):
    data = b.ReadBytes(p, STRCAP)
    for i in xrange(data.Length):
        if data[i] == 0:
            return i, data
    return None, data
def str_log(p):
    n, data = cstring(p)
    if n is None:
        rec['unterm'] += 1
        return 'unterminated:' + hexof(data, STRCAP)
    return 's:' + hexof(data, n)
def fmt_kinds(text):
    i, kinds = 0, []
    while i < len(text):
        if text[i] != '%':
            i += 1
            continue
        i += 1
        if i < len(text) and text[i] == '%':
            i += 1
            continue
        while i < len(text) and text[i] in '-+ #0':
            i += 1
        for part in (0, 1):
            if part and (i >= len(text) or text[i] != '.'):
                break
            i += part
            if i < len(text) and text[i] == '*':
                kinds.append('i')
                i += 1
            while i < len(text) and text[i].isdigit():
                i += 1
        longs = 0
        while i < len(text) and text[i] in 'hlzjt':
            longs += text[i] == 'l'
            i += 1
        if i >= len(text):
            return None
        conv = text[i]
        i += 1
        kind = 'L' if conv in 'diuxXoc' and longs > 1 else 'i' if conv in 'diuxXoc' else 'D' if conv in 'feEgGaA' \
            else conv if conv in 'sp' else None
        if kind is None:
            return None
        kinds.append(kind)
    return kinds
def walk(cpu, st):
    regs = [cpu.GetRegisterUlong('A%d' % i) for i in range(8)]
    sp, at = cpu.GetRegisterUlong('SP'), {'a': 0, 'f': 0, 's': 0}
    def word():
        if at['a'] < 8:
            at['a'] += 1
            return regs[at['a'] - 1]
        at['s'] += 4
        return b.ReadDoubleWord(sp + at['s'] - 4)
    def pair(aligned):
        if aligned:
            at['a'] += at['a'] % 2 if at['a'] < 8 else 0
            at['s'] += at['s'] % 8 if at['a'] >= 8 else 0
        lo = word()
        return lo | word() << 32
    vals, logs = [], []
    outs = set(o[0] for o in st['outs'])
    for j, (letter, n) in enumerate(st['args']):
        if letter in 'ld':
            v = pair(False)
            logs.append('%x' % v)
        elif letter == 'f' and at['f'] < 8:
            at['f'] += 1
            v = cpu.GetRegisterUlong('F%d' % (9 + at['f'])) & 0xFFFFFFFF
            logs.append('%x' % v)
        else:
            v = word()
            logs.append(ptr_log(v, n, j in outs) if letter == 'p' else (where(v) if j in outs else str_log(v))
                        if letter in 'sv' else where(v) if letter == 'k' else '%x' % v)
            if letter == 'v':
                n, data = cstring(v)
                kinds = None if n is None else fmt_kinds(''.join(chr(data[i]) for i in xrange(n)))
                if kinds is None:
                    rec['fmtref'] += 1
                    logs.append('fmt-refused')
                for kind in kinds or []:
                    logs.append('%x' % pair(True) if kind in 'LD' else str_log(word()) if kind == 's'
                                else ptr_log(word(), 16, False) if kind == 'p' else '%x' % word())
        vals.append(v)
    return vals, logs
def recorder(si):
    def hook(cpu, addr):
        try:
            st = rec['stubs'][si]
            k = rec['per'][si]
            rec['per'][si] += 1
            vals, logs = walk(cpu, st)
            for arg, n, ch, hexbytes, turn in st['outs']:
                data = System.Convert.FromHexString(hexbytes) if hexbytes else \
                    System.BitConverter.GetBytes(System.UInt32(turn[k % len(turn)] if turn else choice(ch)))[:n]
                p = vals[arg]
                if where(p) in ('w', 'stack') and where(p + n - 1) == where(p):
                    b.WriteBytes(data, p)
                else:
                    logs.append('unwritten%d' % arg)
            for j, (letter, _) in enumerate(st['args']):
                if letter == 'k':
                    logs.append(frame_log(vals[j]))
            rec['n'] += 1
            rec['sites'].add((si, cpu.GetRegisterUlong('RA')))
            if rec['n'] <= NCALL:
                rec['calls'].append('%d:%s' % (si, ','.join(logs)))
            else:
                tail.AppendData(System.Text.Encoding.UTF8.GetBytes('%d:%s\n' % (si, ','.join(logs))))
                rec['dn'] += 1
            if k + 1 == st['end']:
                cpu.SetRegisterUlong('PC', DONE)
                return
            if st['draw']:
                lo, hi = choice(st['draw']), 0
            elif st['rets']:
                v = st['rets'][k % len(st['rets'])]
                lo, hi = v & 0xFFFFFFFF, v >> 32
            else:
                lo, hi = word_value(), 0
            if st['ret'] in 'ild':
                cpu.SetRegisterUlong('A0', lo)
            if st['ret'] in 'ld':
                cpu.SetRegisterUlong('A1', hi)
            if st['ret'] == 'f':
                cpu.SetRegisterUlong('F10', BOX | lo)
            cpu.SetRegisterUlong('PC', cpu.GetRegisterUlong('RA'))
        except Exception as e:
            rec['errors'].append('%s %s' % (type(e).__name__, e))
            cpu.SetRegisterUlong('PC', TRAP)
    return hook
def reads_in_turn(a, vals):
    # Renode calls a read watchpoint before the load, at its pc and with value 0, so the word the hook writes is the
    # one this load reads (measured: the selftest's seq rows)
    loads = [0]
    def hook(cpu, address, width, value):
        try:
            b.WriteDoubleWord(a, vals[min(loads[0], len(vals) - 1)])
            loads[0] += 1
        except Exception as e:
            rec['errors'].append('%s %s' % (type(e).__name__, e))
    return BusHookDelegate(hook)
def enter(cpu, addr):
    cpu.SetRegisterUlong('T0', 0)
    cpu.SetRegisterUlong('PC', rec['entry'])
c.AddHook(PRE_END, enter)
for line in open(PLAN):
    f = line.split()
    if f[0] == 'ROW':
        for a in rec['hooked']:
            c.RemoveHooksAt(a)
        (rec['stubs'], rec['seqs']), rec['hooked'] = eval(line.split(None, 2)[2]), []
        for si, st in enumerate(rec['stubs']):
            for a in st['at']:
                c.AddHook(a, recorder(si))
                rec['hooked'].append(a)
        continue
    if f[0] == 'CASE':
        k, seed = f[1], int(f[2], 16)
        row = k.rsplit('.', 1)[0]
        dkey = row.rsplit('#', 1)[0] if ACROSS else row
        load = [(RAM, System.IO.File.ReadAllBytes(f[3])), (SCRATCH, System.IO.File.ReadAllBytes(f[4]))]
        stack = zstack if f[5] == '-' else System.IO.File.ReadAllBytes(f[5])
        load += [(int(a, 16), System.Convert.FromBase64String(v)) for a, v in (x.split(':') for x in f[6:])]
        continue
    tag, entry = f[1], int(f[2], 16)
    cmp = f[4][4:].split(',')
    if (dkey, tag) in dead:
        out.write('R %s %s skip\n' % (tag, k))
        continue
    for n, a, s in WINDOWS:
        b.WriteBytes(zero[n], a)
    b.WriteBytes(stack, STACK)
    for a, data in load:
        b.WriteBytes(data, a)
    old = None
    if f[3] != '-':
        pa, pw, pv = [int(x, 16) for x in f[3].split(':')]
        old = [b.ReadWord(pa + 2 * i) for i in range(pw // 2)]
        for i in range(pw // 2):
            b.WriteWord(pa + 2 * i, (pv >> 16 * i) & 0xFFFF)
    c.Reset()
    qingke.Reset()
    for name in XREGS:
        c.SetRegisterUlong(name, 0)
    for i in range(32):
        c.SetRegisterUlong('F%d' % i, BOX)
    for name, value in INIT:
        c.SetRegisterUlong(name, value)
    for x in f[5:]:
        name, value = x.split('=')
        c.SetRegisterUlong(name, int(value, 16))
    rec['entry'] = entry
    c.SetRegisterUlong('PC', PRE)
    rec['calls'], rec['n'], rec['dn'], rec['per'], rec['rng'], rec['errors'] = [], 0, 0, [0] * len(rec['stubs']), seed, []
    rec['unterm'] = rec['fmtref'] = 0
    tail.GetHashAndReset()
    rec['sites'] = set()
    seqs = [(a, reads_in_turn(a, vals)) for a, vals in rec['seqs']]
    for a, hook in seqs:
        b.AddWatchpointHook(a, SysbusAccessWidth.DoubleWord, Access.Read, hook)
    n0 = c.ExecutedInstructions
    monitor.Parse('emulation RunFor "%s"' % BUDGET)
    for a, hook in seqs:
        b.RemoveWatchpointHook(a, hook)
    if rec['errors']:
        out.write('HOOK ERROR %s %s: %s\n' % (tag, k, rec['errors'][0]))
        out.close()
        raise Exception('a recorder failed: %s' % rec['errors'][0])
    got_regs = dict((name, c.GetRegisterUlong(name)) for name in OUT_REGS)
    got_regs['F10'] = got_regs['F10'] & 0xFFFFFFFF
    got_regs['MSTATUS'] = got_regs['MSTATUS'] & 0x88
    regs = ['%s=%x' % (name, got_regs[name]) for name in OUT_REGS]
    regs.append('n=%d' % (c.ExecutedInstructions - n0 - GUARD_STEPS))
    if old is not None:
        for i in range(pw // 2):
            b.WriteWord(pa + 2 * i, old[i])
    wins, ptrs = [], []
    same = True
    for n, a, s in WINDOWS:
        got = b.ReadBytes(a, s)
        d = System.Convert.ToBase64String(sha.ComputeHash(got))
        i = None if tag == 'stock' or d == ref[n][1] else real_diff(ref[n][0], got, a, ptrs)
        if tag == 'stock':
            ref[n] = (got, d)
            wins.append('%s=ref' % n)
        elif i is None:
            wins.append('%s==' % n)
        else:
            same = False
            wins.append('%s=%x:%s:%s' % (n, a + i, System.BitConverter.ToString(ref[n][0], i, min(8, s - i)),
                                         System.BitConverter.ToString(got, i, min(8, s - i))))
    if ptrs:
        wins.append('ptrs=' + ','.join(ptrs))
    digest = System.BitConverter.ToString(tail.GetHashAndReset()).replace('-', '').lower() if rec['n'] > NCALL else ''
    log = (rec['n'], rec['calls'], digest)
    if tag == 'stock':
        ref['log'] = log
        wins.append('log=ref')
        wins.append('sites=' + (','.join('%d@%x' % p for p in sorted(rec['sites'])) or '-'))
        if digest:
            wins.append('tail=%d/%d:%s' % (rec['n'] - NCALL, rec['dn'], digest[:16]))
        if dump:
            dump.write('N %s %d\n' % (k, rec['n']))
            for j, text in enumerate(rec['calls']):
                dump.write('C %s %d %s\n' % (k, j, text))
    elif log == ref['log']:
        wins.append('log==')
    else:
        same = False
        mine, theirs = log[1], ref['log'][1]
        if mine == theirs:
            wins.append('log=calls%d/%d,tail_past%d:%s|%s' % (ref['log'][0], log[0], NCALL, ref['log'][2][:16] or '-',
                                                             digest[:16] or '-'))
        else:
            i = next((j for j in range(min(len(mine), len(theirs))) if mine[j] != theirs[j]),
                     min(len(mine), len(theirs)))
            wins.append('log=calls%d/%d,call%d:%s|%s' % (ref['log'][0], log[0], i, (theirs[i:i + 1] or ['-'])[0][:160],
                                                         (mine[i:i + 1] or ['-'])[0][:160]))
    for name in ('unterm', 'fmtref'):
        if rec[name]:
            wins.append('%s=%d' % (name, rec[name]))
    if tag == 'stock':
        ref['regs'] = got_regs
    elif tag.startswith('m'):
        mine, theirs = outcome(got_regs), outcome(ref['regs'])
        if mine != theirs or (mine in ('done', 'trap')
                              and (not same or any(got_regs[x] != ref['regs'][x] for x in cmp))):
            dead.add((dkey, tag))
    out.write('R %s %s %s %s\n' % (tag, k, ' '.join(regs), ' '.join(wins)))
    out.flush()
state = open(STATE, 'w')
state.write('peak %d\n' % System.Diagnostics.Process.GetCurrentProcess().PeakWorkingSet64)
for row, tag in sorted(dead):
    state.write('dead %s %s\n' % (row, tag))
state.close()
if dump:
    dump.write('END\n')
    dump.close()
out.write('END\n')
out.close()
'''
OUT_REGS = ['PC', 'A0', 'A1', 'F10', 'FFLAGS', 'MSTATUS', 'MCAUSE', 'MEPC'] + SAVED
XREGS = 'RA SP GP TP T0 T1 T2 S0 S1 A0 A1 A2 A3 A4 A5 A6 A7 S2 S3 S4 S5 S6 S7 S8 S9 S10 S11 T3 T4 T5 T6'.split()


def write_plan(rows, syms, elf, args, out):
    """The rows' meta and the plan the driver runs: per row and case, stock, stock again, ours, then each mutant."""
    lines, meta = [], []
    for row in rows:
        if row.notrun:
            meta.append((row, 0, []))
            continue
        if row.name not in syms:
            raise Setup(f'row {row.key}: ours has no function of that name')
        entry, size = syms[row.name]
        if size == 0:
            raise Setup(f'row {row.key}: ours\' {row.name} has size 0 in the ELF, so its branches cannot be listed')
        muts = mutants(elf, entry, size) if args.mutants == 'auto' else []
        meta.append((row, entry, muts))
        seqs = [(at, value) for op, at, _, value in row.fills if op == 'seq']
        lines.append(f'ROW {row.key} {(row.stubs, seqs)!r}')
        for k in range(args.cases):
            key = f'{row.key}.{k}'
            writes, regs, seed = case_state(row, args.seed, key, out)
            stack = '-'
            if args.stack_fill == 'rand':
                stack = f'{out}/{key}.stack'
                Path(stack).write_bytes(stack_image(args.seed, key))
            lines.append(f'CASE {key} {seed:x} {out}/{key}.ram {out}/{key}.scratch {stack} '
                         + ' '.join(f'{a:x}:{base64.b64encode(d).decode()}' for a, d in writes))
            regs_text = f'cmp={",".join(compared(row))} ' + ' '.join(f'{n}={v:x}' for n, v in regs)
            lines += [f'RUN stock {row.stock:x} - {regs_text}', f'RUN stock2 {row.stock:x} - {regs_text}',
                      f'RUN ours {entry:x} - {regs_text}']
            lines += [f'RUN m{j} {entry:x} {a:x}:{w:x}:{v:x} {regs_text}' for j, (_, a, w, v) in enumerate(muts)]
    (out / 'plan.txt').write_text('\n'.join(lines) + '\n')
    return meta, lines


def stack_image(seed, key):
    """Case key's run stack under --stack-fill rand: random bytes from the case's own stream, none of them zero."""
    return random.Random(f'{seed}:{key}:stack').randbytes(STACK_TOP - STACK).replace(b'\0', b'\1')


def chunks(plan, limit):
    """The plan cut at a row or case once a part holds limit runs; a part cut inside a row opens with its ROW line."""
    parts, part, row, runs = [], [], '', 0
    for line in plan:
        kind = line.split(' ', 1)[0]
        if kind in ('ROW', 'CASE') and runs >= limit:
            parts.append(part)
            part, runs = ([] if kind == 'ROW' else [row]), 0
        if kind == 'ROW':
            row = line
        runs += kind == 'RUN'
        part.append(line)
    return parts + [part] if part else parts


def read_state(path):
    """A Renode process's peak working set and killed mutants, as its driver wrote them before END."""
    peak, dead = None, []
    try:
        text = path.read_text()
    except OSError as e:
        raise Setup(f'{path}: {e}') from e
    for line in text.splitlines():
        f = line.split()
        if len(f) == 2 and f[0] == 'peak' and f[1].isdigit():
            peak = int(f[1])
        elif len(f) == 3 and f[0] == 'dead':
            dead.append((f[1], f[2]))
        else:
            raise Setup(f'{path}: a line the driver does not write: {line[:80]!r}')
    if peak is None:
        raise Setup(f'{path}: no peak line')
    return peak, dead


def code_map(meta, syms, defsyms):
    """Ours' entry to stock's for every function the windows may hold the address of: each row's own, and with a
    defsyms list each function ours defines that the list places at a stock address (call_diff's --map)."""
    pairs = {entry: row.stock for row, entry, _ in meta if entry}
    if defsyms:
        stock = {}
        for line in Path(defsyms).read_text().splitlines():
            name, _, addr = line.partition('=')
            if re.fullmatch(r'0x[0-9a-fA-F]{1,8}', addr):
                stock[name] = int(addr, 16)
        pairs.update({entry: stock[name] for name, (entry, _) in syms.items() if name in stock})
    return pairs


def guard_words():
    """The fetch guard's preamble at PRE: each pmpaddr, then pmpcfg0 and pmpcfg1, through t0 (lui, addi, csrw); its
    last word is the nop where the driver's hook clears t0 and enters the function."""
    t0 = 5
    def li(v):
        hi = (v + 0x800) >> 12 & 0xFFFFF
        return [hi << 12 | t0 << 7 | 0x37, (v - (hi << 12)) % 4096 << 20 | t0 << 15 | t0 << 7 | 0x13]
    values = [(0x3B0 + i, a) for i, (a, _) in enumerate(PMP)] + \
        [(0x3A0 + i, sum(cfg << 8 * j for j, (_, cfg) in enumerate(PMP[4 * i:4 * i + 4]))) for i in (0, 1)]
    words = []
    for csr, v in values:
        words += li(v) + [csr << 20 | t0 << 15 | 1 << 12 | 0x73]
    return words + [0x13]


def renode_console(script, timeout):
    """Renode's console output for one script. Its stdin holds 'quit', read at the prompt a failed script leaves, then
    stays open: at EOF Renode's console thread queues reads until .NET runs out of memory (renode_stdin_check.py).
    Inline, not tests/emulator/renode_stdin.py: pyright cannot resolve an import from another folder."""
    r, w = os.pipe()
    try:
        os.write(w, b'quit\n')
        return subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{script}'], stdin=r,
                              capture_output=True, text=True, timeout=timeout).stdout
    finally:
        os.close(r)
        os.close(w)


def renode(stock, base, gp, elf, out, mapping, plan, limit, across, dump):
    guard = guard_words()
    try:
        stock_end = base + Path(stock).stat().st_size
    except OSError as e:
        raise Setup(f'stock image: {e}') from e
    init = [('RA', DONE), ('SP', STACK_TOP), ('GP', gp), ('MTVEC', TRAP), ('MSTATUS', 0x2000), ('FFLAGS', 0),
            ('FRM', 0)]
    header = (f'WINDOWS = {list(WINDOWS)!r}\nSTACK, STACK_TOP, RAM, SCRATCH = {STACK}, {STACK_TOP}, {RAM}, {SCRATCH}\n'
              f'DONE, TRAP = {DONE}, {TRAP}\nIMAGE_END, STRCAP, NCALL = {IMAGE_END}, {STRCAP}, {NCALL}\n'
              f'FRAMECAP = {FRAMECAP}\n'
              f'MAP = {mapping!r}\nPRE, PRE_END, GUARD_STEPS = {PRE}, {PRE + 4 * (len(guard) - 1)}, {len(guard) - 1}\n'
              f'STOCK_LO, STOCK_HI, STRINGS = {base}, {stock_end}, {string_ranges(elf)!r}\n'
              f'INIT = {init!r}\nOUT_REGS = {OUT_REGS!r}\nBUDGET = {BUDGET!r}\nXREGS = {XREGS!r}\nBOX = {BOX}\n'
              f'ACROSS = {across!r}\n')
    machine = (f'logLevel 3\npath add @{RENODE_DIR}\npath add @{HERE}\nmach create "qk"\n'
               'machine LoadPlatformDescription @qk_diff.repl\n'
               f'sysbus LoadBinary @{Path(stock).resolve()} {base:#x}\nsysbus LoadELF @{Path(elf).resolve()}\n'
               f'sysbus WriteDoubleWord {DONE:#x} {WFI:#x}\nsysbus WriteDoubleWord {DONE + 4:#x} {J_BACK:#x}\n'
               f'sysbus WriteDoubleWord {TRAP:#x} {WFI:#x}\nsysbus WriteDoubleWord {TRAP + 4:#x} {J_BACK:#x}\n'
               + ''.join(f'sysbus WriteDoubleWord {PRE + 4 * i:#x} {w:#x}\n' for i, w in enumerate(guard)))
    parts, dead, lines, dumped = chunks(plan, limit), [], [], []
    for i, part in enumerate(parts):
        part_plan, results, state = out / f'plan.{i}.txt', out / f'results.{i}.txt', out / f'state.{i}.txt'
        driver, resc, calls = out / f'driver.{i}.py', out / f'run.{i}.resc', out / f'calls.{i}.txt'
        part_plan.write_text('\n'.join(part) + '\n')
        driver.write_text(header + f'PLAN, RESULTS, STATE = {str(part_plan)!r}, {str(results)!r}, {str(state)!r}\n'
                          f'DUMPS = {str(calls) if dump else None!r}\nDEAD = {dead!r}\n' + DRIVER)
        resc.write_text(machine + f'include @{driver}\nquit\n')
        try:
            console = renode_console(resc, 3600)
        except (OSError, subprocess.SubprocessError) as e:
            raise Setup(f'Renode process {i}: {e}') from e
        with (out / 'console.txt').open('a') as log:
            log.write(f'== Renode process {i}\n{console}')
        got = results.read_text().splitlines() if results.exists() else []
        if got[-1:] != ['END']:
            raise Setup(f'Renode stopped before the plan ended (process {i}, {len(got)} results); console in '
                        f'{out}/console.txt')
        peak, dead = read_state(state)
        print(f'RENODE {i}: {len(got) - 1} results, peak working set {peak} bytes')
        lines += got[:-1]
        if dump:
            text = calls.read_text().splitlines() if calls.exists() else []
            if text[-1:] != ['END']:
                raise Setup(f'Renode process {i}: {calls} does not end with its END line')
            dumped += text[:-1]
    print(f'RENODE restarts {len(parts) - 1}')
    (out / 'results.txt').write_text('\n'.join(lines + ['END']) + '\n')
    if dump:
        (out / 'calls.txt').write_text('\n'.join(dumped + ['END']) + '\n')
    runs = {}
    for line in lines:
        parts = line.split()
        runs[(parts[1], parts[2])] = {'skip': ''} if parts[3:] == ['skip'] else dict(p.split('=', 1) for p in parts[3:])
    return runs


def outcome(run):
    pc = int(run['PC'], 16)
    if DONE <= pc < DONE + 8:
        return 'done'
    if not TRAP <= pc < TRAP + 8:
        return 'hang'
    return f'wild {run["MEPC"]}' if int(run['MCAUSE'], 16) == 1 else f'trap {run["MCAUSE"]}'


def compared(row):
    """The registers a run is judged by: the result by the row's ret letter, the FP flags, the callee-saved ones; a
    ret n row ends inside its function at a ! stub, where the callee-saved registers are still live: the flags only."""
    if row.ret == 'n':
        return ['FFLAGS', 'MSTATUS']
    return {'i': ['A0'], 'l': ['A0', 'A1'], 'd': ['A0', 'A1'], 'f': ['F10'], '-': []}[row.ret] + ['FFLAGS', 'MSTATUS'] \
        + SAVED


def differs(row, ref, got):
    """The first field where got departs from stock's run ref, or None; a mutant run the driver skipped, because
    an earlier case already killed it, is a setup error here, since the judge must have found that case first."""
    if 'skip' in got:
        raise Setup(f'row {row.key}: a run was skipped before any case differed (driver and judge disagree)')
    if outcome(ref) != outcome(got):
        return f'outcome stock {outcome(ref)} ours {outcome(got)} (pc {got["PC"]})'
    if outcome(ref).split()[0] in ('hang', 'wild'):
        return None
    for name in compared(row):
        a, b = int(ref[name], 16), int(got[name], 16)
        if a != b:
            return f'{name} stock {a:#x} ours {b:#x}'
    for name in [w[0] for w in WINDOWS]:
        if got[name] != '=':
            return f'{name} at {got[name]} (address:stock bytes:ours bytes)'
    if got['log'] != '=':
        return f'log {got["log"]} (calls stock/ours, the first differing call: stock | ours)'
    return None


def calls_line(row, stocks):
    """The count past NCALL from stock's tail fields: calls given (n - NCALL) against calls digested; None when no
    case passed NCALL calls; a count off or a field the driver does not write is a harness fault."""
    tails = [run['tail'] for run in stocks if 'tail' in run]
    if not tails:
        return None
    given = got = 0
    for text in tails:
        m = TAIL.fullmatch(text)
        if not m:
            raise Setup(f'row {row.key}: a tail field the driver does not write: {text[:40]!r}')
        given, got = given + int(m[1]), got + int(m[2])
    if given != got:
        raise Setup(f'CALLS {row.key}: past {NCALL} given {given}, compared {got}, a harness fault')
    return f'CALLS {row.key}: past {NCALL} given {given}, compared {got} over {len(tails)} cases'


def capped(row, keys, runs, field):
    """How many cases' stock or ours run counted field: unterm, a string compared over STRCAP bytes only; fmtref, a
    format whose variadic arguments went uncompared. A count the driver does not write is a harness fault."""
    cases = 0
    for k in keys:
        counts = [runs[(arm, k)].get(field, '') for arm in ('stock', 'ours')]
        if any(c and not re.fullmatch(r'[1-9]\d{0,8}', c) for c in counts):
            raise Setup(f'row {row.key}: a {field} field the driver does not write: {counts!r}')
        cases += any(counts)
    return cases


def judge(meta, runs, cases, across):
    """Exit 1 when a row differs or a mutant survives, else 2 when a row could not run yet or is REFUSED, else 0;
    across: a mutant an earlier row of the function killed was skipped by the driver and prints SKIPPED, neither
    SURVIVED nor KILLED."""
    failed = notrun = refused = False
    killed = {}
    for row, entry, muts in meta:
        if row.notrun:
            print(f'ROW {row.key} NOTRUN ({row.notrun})')
            notrun = True
            continue
        keys = [f'{row.key}.{k}' for k in range(cases)]
        ident = next((f'case {k}: {d or "instruction count"}' for k in keys
                      if (d := differs(row, runs[('stock', k)], runs[('stock2', k)]))
                      or runs[('stock', k)]['n'] != runs[('stock2', k)]['n']), None)
        if ident:
            raise Setup(f'IDENTITY {row.key} differs, a harness fault: {ident}')
        print(f'IDENTITY {row.key}: stock twice equal over {cases} cases')
        bad = next((f'case {k}: {d}' for k in keys if (d := differs(row, runs[('stock', k)], runs[('ours', k)]))), None)
        kinds = {}
        for k in keys:
            kinds[outcome(runs[('stock', k)])] = kinds.get(outcome(runs[('stock', k)]), 0) + 1
        steps = [sum(int(runs[(arm, k)]['n']) for k in keys) for arm in ('stock', 'ours')]
        tally = ', '.join(f'{v} {n}' for n, v in sorted(kinds.items()))
        print(f'{"MISMATCH" if bad else "EQUAL"} {row.key} stock {row.stock:#x} ours {entry:#x}: '
              f'{bad or f"{cases} cases"} ({tally}; instructions stock {steps[0]} ours {steps[1]})')
        calls = calls_line(row, [runs[('stock', k)] for k in keys])
        if calls:
            print(calls)
        unterm, fmtref = capped(row, keys, runs, 'unterm'), capped(row, keys, runs, 'fmtref')
        if unterm:
            print(f'UNTERMINATED {row.key}: {unterm} cases')
        if fmtref:
            print(f'FMT-REFUSED {row.key}: {fmtref} cases')
        survived = 0
        for j, (label, _, _, _) in enumerate(muts):
            earlier = killed.get((row.name, label)) if across else None
            if earlier and 'skip' in runs[(f'm{j}', keys[0])]:
                print(f'MUTANT {row.key} {label}: SKIPPED killed in {earlier}')
                continue
            kill = next((f'case {k}: {d}' for k in keys if (d := differs(row, runs[('stock', k)], runs[(f'm{j}', k)]))),
                        None)
            survived += kill is None
            if kill:
                killed.setdefault((row.name, label), row.key)
            print(f'MUTANT {row.key} {label}: {"KILLED " + kill if kill else "SURVIVED"}')
        verdict = 'MISMATCH' if bad else 'SURVIVOR' if survived else 'REFUSED' if unterm or fmtref else 'PROVEN'
        print(f'ROW {row.key} {verdict} ({len(muts)} mutants, {survived} survived)')
        failed |= verdict in ('MISMATCH', 'SURVIVOR')
        refused |= verdict == 'REFUSED'
    return 1 if failed else 2 if notrun or refused else 0


def main():
    p = argparse.ArgumentParser(description='The motor boards\' per-function differential in Renode\'s QingKe model')
    p.add_argument('--cases', type=int, default=256)
    p.add_argument('--seed', type=int, default=1)
    p.add_argument('--mutants', choices=('auto', 'none'), default='auto')
    p.add_argument('--stack-fill', choices=('zero', 'rand'), default='zero')
    p.add_argument('--runs-per-renode', type=int, default=RUNS_PER_RENODE)
    p.add_argument('--boards', default=str(HERE / 'qk_boards.tsv'))
    p.add_argument('--map', metavar='DEFSYMS', help='map ours\' functions to stock\'s by a defsyms list')
    p.add_argument('--skip-killed-across-rows', action='store_true',
                   help='skip a mutant in a function\'s later rows once one row killed it (SKIPPED there)')
    p.add_argument('--dump-calls', action='store_true',
                   help='write each case\'s stock call count and its logged call texts to calls.txt in the out dir')
    p.add_argument('board')
    p.add_argument('stock')
    p.add_argument('ours')
    p.add_argument('out')
    p.add_argument('tables', nargs='+')
    args = p.parse_args()
    if 'K2_SLOT_HELD' not in os.environ:
        print('qk_diff.py: starts Renode; set K2_SLOT_HELD=1 when nothing else that is timed runs', file=sys.stderr)
        return 2
    try:
        print(f'MAP {hashlib.sha256(Path(args.map).read_bytes()).hexdigest() if args.map else "none"}')
    except OSError as e:
        print(f'qk_diff.py: --map {args.map}: {e.strerror}', file=sys.stderr)
        return 2
    if args.skip_killed_across_rows:
        print('OPTION --skip-killed-across-rows: a mutant one row of a function killed is skipped in its later rows')
    try:
        if not 0 < args.cases <= 4096:
            raise Setup('--cases: 1 to 4096')
        if args.runs_per_renode < 1:
            raise Setup('--runs-per-renode: at least 1')
        out = Path(args.out).resolve()
        out.mkdir(parents=True, exist_ok=False)
        base, gp = board_row(args.boards, args.board, args.stock)
        tables = [(table_sum(table), read_rows(table)) for table in args.tables]
        if len({s for s, _ in tables}) < len(tables):
            raise Setup('a row table given twice (the same sha256)')
        rows = [row for _, table_rows in tables for row in table_rows]
        for i, row in enumerate(rows):
            row.key = f'{row.name}#{sum(r.name == row.name for r in rows[:i + 1])}'
        named = '\n'.join(' '.join([f'TABLE {s}'] + [r.key for r in table_rows]) for s, table_rows in tables)
        print(named)
        (out / 'tables.txt').write_text(named + '\n')
        syms = ours_symbols(args.ours)
        meta, plan = write_plan(rows, syms, args.ours, args, out)
        mapping = code_map(meta, syms, args.map)
        runs = (renode(args.stock, base, gp, args.ours, out, mapping, plan, args.runs_per_renode,
                       args.skip_killed_across_rows, args.dump_calls) if any(not r.notrun for r in rows) else {})
        return judge(meta, runs, args.cases, args.skip_killed_across_rows)
    except FileExistsError:
        print(f'qk_diff.py: {args.out} exists', file=sys.stderr)
        return 2
    except Setup as e:
        print(f'qk_diff.py: {e}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
