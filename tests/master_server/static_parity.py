"""Static parity of master-server reference parts with a stock master-server binary, word by word.
usage: python3 -I tests/master_server/static_parity.py TABLE [--diff NAME (its listing diff)]; exit 0 match, 1 differ,
2 refused. TABLE: TAB-separated, '#' comments: 'stock <path below K2_ROOTFS> <sha256>' once, 'source <path>.c|.cpp',
'func <stock start> <end> <our demangled name>' ('X::~X() [deleting]' for that copy of a virtual one), 'extern <addr>
<name>', 'steps <stock start> <end>' (an extern function that same_steps.py compares), 'bss <addr>' (the one built .bss at
that address; every variable in it then lies where stock's does) once.
The stock file's name tells build.sh for which program it compiles. Unrelocated words equal stock's; relocated ones
name the same import, string, table entry, paired instance, .bss offset or C local static (<name>.<n> as <name>, one
function, two refused).
A function that starts on the other half of 8 bytes than stock's (the file is not whole yet) gets another filler word
before its 8-byte constants: where it differs, it is compared again in a build with each function on stock's half.
Of a template instance (a weak symbol) the linker keeps one object's copy: where that of an optimised source differs,
stock may have an unoptimised object's, so it is compared again in a build of the same source with -O0.
Position-independent code keeps distances to the place that adds the program counter: they are turned into addresses first.
'follow vtables' (TAB between) once in a table: the functions in each class's table of virtual functions that an extern row
names and ours defines, 'vtable for X', are paired and compared like instances, so also those that no code calls by name.
"""
import bisect
import difflib
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
ROOTFS = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs')
ADDRESS = re.compile(r'0x[0-9a-f]{1,8}')
COMMENT = re.compile(r'(?:^|(?<=\s))#')  # not the one in a C++ lambda's name, {lambda()#1}
SHA256 = re.compile(r'[0-9a-f]{64}')
LOCAL_STATIC = re.compile(r'([A-Za-z_]\w*)\.\d+')
LONG_TEXT = re.compile('[^\0-\x08\x0b\x0c\x0e-\x1a\x1c-\x1f\x7f\ufffd]{4,}')
SHF_WRITE, SHF_EXECINSTR, SHF_STRINGS = 1, 4, 0x20
ST_INFO_LOCAL_OBJECT = 1
ST_INFO_WEAK_FUNC = 0x22
R_ARM_NONE, R_ARM_ABS32, R_ARM_CALL, R_ARM_JUMP24, R_ARM_MOVW_ABS_NC, R_ARM_MOVT_ABS, R_ARM_TLS_LE32 = 0, 2, 28, 29, 43, 44, 108
R_ARM_REL32, R_ARM_GOTPC, R_ARM_GOT32 = 3, 25, 26          # position-independent code
R_ARM_COPY, R_ARM_GLOB_DAT = 20, 21                        # what the loader writes
THREAD_HEAD = 8  # the thread pointer lies this far before the program's first thread-local variable


class Elf:
    """The parts of an ELF32 little-endian file this check reads: sections, symbols, REL relocations."""

    def __init__(self, path):
        self.data = path.read_bytes()
        shoff, = struct.unpack_from('<I', self.data, 0x20)
        shentsize, shnum, shstrndx = struct.unpack_from('<HHH', self.data, 0x2e)
        self.secs = [struct.unpack_from('<IIIIIIIIII', self.data, shoff + i * shentsize) for i in range(shnum)]
        self.names = [self.cstr(self.secs[shstrndx][4] + s[0]) for s in self.secs]
        self.syms, self.relocs = [], {}
        for s in self.secs:
            if s[1] == 2:
                for off in range(s[4], s[4] + s[5], 16):
                    name, value, size, info, _, shndx = struct.unpack_from('<IIIBBH', self.data, off)
                    self.syms.append((self.cstr(self.secs[s[6]][4] + name), value, size, info, shndx))
            elif s[1] == 9:
                rel = self.relocs.setdefault(s[7], {})
                for off in range(s[4], s[4] + s[5], 8):
                    r_offset, r_info = struct.unpack_from('<II', self.data, off)
                    if r_info & 0xff != R_ARM_NONE:
                        rel[r_offset] = (r_info & 0xff, r_info >> 8)
        self.maps = {}
        for name, value, _, info, shndx in self.syms:
            if info & 0xf == 0 and name[:2] in ('$a', '$d', '$t'):
                self.maps.setdefault(shndx, []).append((value, name[1] == 'd'))
        for spans in self.maps.values():
            spans.sort()

    def cstr(self, off):
        return self.data[off:self.data.index(0, off)].decode('utf-8', 'replace')

    def word(self, shndx, off):
        return struct.unpack_from('<I', self.data, self.secs[shndx][4] + off)[0]

    def in_data(self, shndx, off):
        """Whether a section offset lies in data by the ARM mapping symbols ($d), such as a literal pool."""
        spans = self.maps.get(shndx, [])
        i = bisect.bisect_right(spans, (off, True)) - 1
        return i >= 0 and spans[i][1]


def demangle(names):
    """c++filt's text; a virtual destructor's deleting copy, which has the same text there, says so."""
    out = subprocess.run(['c++filt'], input='\n'.join(names), capture_output=True, text=True, check=True).stdout
    return {n: f'{p} [deleting]' if n.endswith('D0Ev') and '~' in p else p for n, p in zip(names, out.split('\n'))}


def loader_names(elf):
    """What the loader writes from other files: {address of a word: the name whose address it gets}, {address: variable copied there}."""
    words, copies = {}, {}
    for s in elf.secs:
        if s[1] != 9 or not s[2] & 2:
            continue
        symbols = elf.secs[s[6]]
        for off in range(s[4], s[4] + s[5], 8):
            place, info = struct.unpack_from('<II', elf.data, off)
            name = elf.cstr(elf.secs[symbols[6]][4] + struct.unpack_from('<I', elf.data, symbols[4] + 16 * (info >> 8))[0])
            if name and info & 0xff in (R_ARM_ABS32, R_ARM_GLOB_DAT):
                words[place] = name
            elif name and info & 0xff == R_ARM_COPY:
                copies[place] = name
    return words, copies


def stock_view(binary):
    elf = Elf(binary)
    plt = {}
    for line in subprocess.run(['arm-none-eabi-objdump', '-d', '-j', '.plt', str(binary)], capture_output=True,
                               text=True, check=True).stdout.splitlines():
        if line.endswith('@plt>:'):
            addr, name = line.split(' <', 1)
            plt[int(addr, 16)] = name[:-len('@plt>:')]
    return elf, plt


def stock_word(elf, va):
    for s in elf.secs:
        if s[1] == 1 and s[2] & 2 and s[3] <= va < s[3] + s[5]:
            return struct.unpack_from('<I', elf.data, s[4] + va - s[3])[0]
    raise ValueError(f'{va:#x} is in no loaded stock section with contents')


def in_stock(elf, start, end):
    """Whether stock start..end lies inside one loaded section with contents."""
    return any(s[1] == 1 and s[2] & 2 and s[3] <= start and end <= s[3] + s[5] for s in elf.secs)


def stock_byte(elf, va):
    return stock_word(elf, va & ~3) >> (8 * (va & 3)) & 0xff


def stock_target(elf, va):
    """What a stock address names: a string in .rodata, or the bare address."""
    for i, s in enumerate(elf.secs):
        if elf.names[i] == '.rodata' and s[3] <= va < s[3] + s[5]:
            return 'str:' + elf.cstr(s[4] + va - s[3])
    return f'{va:#x}'


def branch_target(word, va):
    imm = word & 0xffffff
    return va + 8 + ((imm - (1 << 24) if imm & 0x800000 else imm) << 2)


def movw_imm(word):
    return (word >> 4) & 0xf000 | word & 0xfff


def rel_addend(word):
    """A REL movw/movt pair's addend: the movw's immediate, signed (ARM ELF, R_ARM_MOVW_ABS_NC)."""
    imm = movw_imm(word)
    return imm - 0x10000 if imm & 0x8000 else imm


def anchor(elf, shndx, start, end, pool):
    """The program counter that code at start..end adds to the word at pool; None when it adds none."""
    for at in range(start, end, 4):
        load = elf.word(shndx, at)
        if load & 0x0f7f0000 != 0x051f0000 or at + 8 + (load & 0xfff if load >> 23 & 1 else -(load & 0xfff)) != pool:
            continue
        for add in range(at + 4, end, 4):
            word = elf.word(shndx, add)
            if word & 0x0fff0fff == 0x008f0000 | load >> 12 & 0xf:
                return add + 8
    return None


class Ours:
    def __init__(self, objs):
        self.objs = [Elf(o) for o in objs]
        self.defs = {}
        for oi, elf in enumerate(self.objs):
            for name, value, size, info, shndx in elf.syms:
                if name and info & 0xf == 2 and 0 < shndx < len(elf.secs):
                    self.defs.setdefault(name, (oi, shndx, value, size))
        self.bss = {name: value for elf in self.objs for name, value, _, info, shndx in elf.syms
                    if info & 0xf == 1 and 0 < shndx < len(elf.secs) and elf.names[shndx] == '.bss'}
        self.pretty = demangle(sorted(self.defs) + sorted(
            {n for e in self.objs for n, *_ in e.syms if n}))
        self.statics, self.users, self.offsets = {}, {}, {}
        for oi, elf in enumerate(self.objs):
            for name, _, _, info, shndx in elf.syms:
                m = LOCAL_STATIC.fullmatch(name)
                if m and info == ST_INFO_LOCAL_OBJECT and 0 < shndx < len(elf.secs):
                    self.statics[oi, name] = m[1]
            funcs = [(x, v, v + s, n) for n, v, s, i, x in elf.syms if i & 0xf == 2 and s > 0]
            for shndx, rel in elf.relocs.items():
                for off, (_, sym) in rel.items():
                    if (oi, elf.syms[sym][0]) in self.statics:
                        user = next((n for x, lo, hi, n in funcs if x == shndx and lo <= off < hi), None)
                        self.users.setdefault((oi, elf.syms[sym][0]), set()).add(user)

    def name(self, sym, within):
        """Our symbol as a table names it: demangled; a local static by its bare name, and only inside the one
        function that refers to it, where no other static has that name."""
        oi, func = within
        base = self.statics.get((oi, sym))
        if base is None:
            return self.pretty.get(sym, sym)
        if self.users.get((oi, sym)) != {func}:
            raise TableError(f'{sym}: a local static that {func} does not alone refer to; no table row can pair it')
        twins = [s for (o, s), b in self.statics.items() if o == oi and b == base and self.users.get((o, s)) == {func}]
        if len(twins) > 1:
            raise TableError(f'{sym}: {func} has {len(twins)} local statics named {base}; no table row can pair them')
        return base

    def target(self, oi, sym_index, addend):
        """What our relocation names: ('obj', bytes) for an initialised local data object (header constants such as
        std::piecewise_construct), ('sym', name, offset) for any other named object or function, 'str:text' for a
        string literal, ('sec', section, offset) for unnamed uninitialised data."""
        elf = self.objs[oi]
        name, value, size, info, shndx = elf.syms[sym_index]
        if not 0 < shndx < len(elf.secs):
            return ('sym', name, addend)
        sec, off = elf.secs[shndx], value + addend
        if info & 0xf == 3 or name.startswith('.L'):
            holder = next(((n, v, s) for n, v, s, i, x in elf.syms
                           if x == shndx and i & 0xf == 1 and v <= off < v + max(s, 1)), None)
            if holder is None:
                words, rel = 0, elf.relocs.get(shndx, {})
                while off + 4 * words in rel:    # what a local array of addresses starts with: a constant without a name
                    words += 1
                if words:
                    return ('obj', oi, shndx, off, 4 * words)
                if sec[2] & SHF_WRITE and sec[1] != 8:    # a local record's first values: a constant with addresses behind its numbers
                    last = min((a for a in rel if a > off), default=None)
                    while last is not None and last + 4 in rel:
                        last += 4
                    if last is not None:
                        return ('obj', oi, shndx, off, last + 4 - off)
                if sec[1] == 8:
                    return ('sec', elf.names[shndx], off)
                text = elf.cstr(sec[4] + off)
                if not sec[2] & SHF_STRINGS and not LONG_TEXT.fullmatch(text):    # perhaps numbers, up to the next thing that is used
                    return ('obj', oi, shndx, off, min((o for o in self.used(oi, shndx) if o > off), default=sec[5]) - off)
                return 'str:' + text
            name, value, size, info = holder[0], holder[1], holder[2], 1
            addend = off - value
        if info & 0xf == 1 and info >> 4 == 0 and sec[1] != 8:
            return ('obj', oi, shndx, value + addend, size - addend)
        return ('sym', name, addend)

    def used(self, oi, shndx):
        """The offsets of a section of constants where one begins: those with a name, and those that functions or data refer to."""
        if (oi, shndx) not in self.offsets:
            elf = self.objs[oi]
            found = {value for _, value, _, info, x in elf.syms if x == shndx and info & 0xf == 1}
            for x, rel in elf.relocs.items():
                if not elf.secs[x][2] & SHF_EXECINSTR:
                    found |= {elf.syms[sym][1] + elf.word(x, place) & 0xffffffff for place, (kind, sym) in rel.items()
                              if kind == R_ARM_ABS32 and elf.syms[sym][4] == shndx}
            for _, value, size, info, x in elf.syms:
                if info & 0xf != 2 or not 0 < x < len(elf.secs):
                    continue
                for place in range(value, value + size, 4):
                    kind, sym = elf.relocs.get(x, {}).get(place, (R_ARM_NONE, 0))
                    if kind not in (R_ARM_ABS32, R_ARM_MOVW_ABS_NC, R_ARM_REL32) or elf.syms[sym][4] != shndx:
                        continue
                    word = elf.word(x, place)
                    pc = anchor(elf, x, value, value + size, place) if kind == R_ARM_REL32 else None
                    offset = rel_addend(word) if kind == R_ARM_MOVW_ABS_NC else word if pc is None else word + pc - place
                    found.add(elf.syms[sym][1] + offset & 0xffffffff)
            self.offsets[oi, shndx] = found
        return self.offsets[oi, shndx]

    def at(self, oi, shndx, value):
        """The function symbol of an object file at a section offset (calls the assembler resolved itself)."""
        return next((n for n, v, _, i, x in self.objs[oi].syms if x == shndx and v == value and i & 0xf == 2), None)

    def is_weak(self, sym):
        """Whether sym is a function of which the linker keeps one copy out of all objects."""
        oi, shndx, value, _ = self.defs[sym]
        return any(n == sym and i == ST_INFO_WEAK_FUNC and x == shndx and v == value
                   for n, v, _, i, x in self.objs[oi].syms)

    def identity(self, sym):
        """Aliases (a constructor's C1/C2, a destructor's D1/D2) share one definition."""
        return self.defs.get(sym, sym)


class TableError(Exception):
    """A table, or a --diff name, this check cannot use (exit 2)."""


def stock_binary(table, rel, sha256):
    """The binary a stock line names: a regular file at a path inside the root filesystem, with the table's sha256."""
    if PurePosixPath(rel).is_absolute() or '..' in PurePosixPath(rel).parts:
        raise TableError(f'{table}: stock {rel}: not a path inside the root filesystem')
    path = ROOTFS / rel
    try:
        if not path.is_file():
            raise TableError(f'{table}: stock {rel}: not a regular file')
        with path.open('rb') as f:
            got = hashlib.file_digest(f, 'sha256').hexdigest()
    except OSError as e:
        raise TableError(f'{table}: stock {rel}: {e}') from e
    if got != sha256:
        raise TableError(f'{table}: stock {rel}: sha256 {got}, the table names {sha256}')
    return path


class Check:
    def __init__(self, table, show=None):
        self.sources, self.funcs, self.externs, self.steps, self.binary = [], [], {}, [], None
        self.bss, self.follow = None, False
        try:
            if not Path(table).is_file():
                raise TableError(f'{table}: not a regular file')
            text = Path(table).read_text()
        except (OSError, UnicodeDecodeError) as e:
            raise TableError(f'{table}: {e}') from e
        for n, line in enumerate(text.splitlines(), 1):
            f = COMMENT.split(line, 1)[0].rstrip().split('\t')
            if f == ['']:
                continue
            if f[0] == 'stock' and len(f) == 3 and SHA256.fullmatch(f[2]):
                if self.binary is not None:
                    raise TableError(f'{table}:{n}: a second stock line')
                self.binary = stock_binary(table, f[1], f[2])
            elif f[0] == 'source' and len(f) == 2:
                self.sources.append(f[1])
            elif (f[0] == 'func' and len(f) == 4 and ADDRESS.fullmatch(f[1]) and ADDRESS.fullmatch(f[2])
                  and int(f[1], 16) < int(f[2], 16)):
                self.funcs.append((int(f[1], 16), int(f[2], 16), f[3]))
            elif (f[0] == 'steps' and len(f) == 3 and ADDRESS.fullmatch(f[1]) and ADDRESS.fullmatch(f[2])
                  and int(f[1], 16) < int(f[2], 16)):
                self.steps.append((int(f[1], 16), int(f[2], 16)))
            elif f[0] == 'extern' and len(f) == 3 and ADDRESS.fullmatch(f[1]):
                self.externs[int(f[1], 16)] = f[2]
            elif f[0] == 'bss' and len(f) == 2 and ADDRESS.fullmatch(f[1]):
                if self.bss is not None:
                    raise TableError(f'{table}:{n}: a second bss line')
                self.bss = int(f[1], 16)
            elif f == ['follow', 'vtables'] and not self.follow:
                self.follow = True
            else:
                raise TableError(f'{table}:{n}: bad line')
        if self.binary is None:
            raise TableError(f'{table}: no stock line')
        self.byaddr = {a: name for a, _, name in self.funcs} | self.externs
        self.paired, self.queue, self.within = {}, [], None
        self.show = next((f for f in self.funcs if f[2] == show), None)
        if show is not None and self.show is None:
            raise TableError(f'--diff {show}: no func line of that name in {table}')

    def callee_ok(self, stock_va, our_sym):
        """A call or address on both sides names the same thing; pairs template instances on first sight."""
        pretty = self.ours.name(our_sym, self.within)
        if stock_va in self.plt:
            return self.plt[stock_va] == our_sym
        if stock_va in self.byaddr:
            return self.byaddr[stock_va] == pretty
        if our_sym not in self.ours.defs:
            return False
        if stock_va in self.paired:
            return self.ours.identity(self.paired[stock_va]) == self.ours.identity(our_sym)
        self.paired[stock_va] = our_sym
        self.queue.append((stock_va, our_sym))
        return True

    def compare(self, stock_va, our_sym, length=None):
        """First difference of our_sym against stock code at stock_va over length bytes (all of ours), or None."""
        oi, shndx, value, size = self.ours.defs[our_sym]
        elf = self.ours.objs[oi]
        rel = elf.relocs.get(shndx, {})
        movw, moved = {}, None
        self.within = (oi, our_sym)
        for off in range(0, size if length is None else length, 4):
            ours, stock = elf.word(shndx, value + off), stock_word(self.stock, stock_va + off)
            r = rel.get(value + off)
            if r is None and elf.in_data(shndx, value + off):
                pc = anchor(elf, shndx, value, value + size, value + off)
                callee = None if pc is None else self.ours.at(oi, shndx, (ours + pc) & 0xffffffff)
                if callee is not None and self.callee_ok((stock + stock_va + pc - value) & 0xffffffff, callee):
                    continue
                if ours != stock:
                    return off, f'data word {ours:08x} vs stock {stock:08x}'
                continue
            if r is None:
                if (ours >> 24) & 0xe == 0xa and ours >> 28 != 0xf:     # bl, and b as a tail call
                    target = branch_target(ours, value + off)
                    if not value <= target < value + size:
                        callee = self.ours.at(oi, shndx, target)
                        if (ours ^ stock) & 0xff000000 or callee is None or \
                                not self.callee_ok(branch_target(stock, stock_va + off), callee):
                            return off, f'local call {callee} vs stock ' \
                                        f'{stock_target(self.stock, branch_target(stock, stock_va + off))}'
                        continue
                if ours != stock and (ours ^ stock) & 0xff000000 == 0 and (ours >> 25) & 7 == 5:
                    moved = moved or (off, f'branch {ours:08x} vs stock {stock:08x} (target moved)')
                elif ours != stock:
                    return off, f'word {ours:08x} vs stock {stock:08x}'
                continue
            kind, sym = r
            got = self.ours.target(oi, sym, 0)
            if kind in (R_ARM_CALL, R_ARM_JUMP24):
                if (ours ^ stock) & 0xff000000:
                    return off, f'call {ours:08x} vs stock {stock:08x}'
                if not self.callee_ok(branch_target(stock, stock_va + off), got[1]):
                    return off, f'call {self.ours.pretty.get(got[1], got[1])} vs stock ' \
                                f'{stock_target(self.stock, branch_target(stock, stock_va + off))}'
            elif kind in (R_ARM_MOVW_ABS_NC, R_ARM_MOVT_ABS):
                if (ours ^ stock) & 0xfff0f000:
                    return off, f'movw/movt {ours:08x} vs stock {stock:08x}'
                reg = (stock >> 12) & 0xf
                if kind == R_ARM_MOVW_ABS_NC:
                    movw[reg] = (movw_imm(stock), rel_addend(ours))
                    continue
                if reg not in movw:
                    return off, 'movt without its movw'
                lo, addend = movw.pop(reg)
                va = lo | movw_imm(stock) << 16
                got = self.ours.target(oi, sym, addend)
                if not self.same_address(va, got):
                    return off, f'address {got} vs stock {stock_target(self.stock, va)}'
            elif kind == R_ARM_ABS32:
                _, svalue, _, sinfo, sshndx = elf.syms[sym]
                names_function = sinfo & 0xf == 2 and ours == 0 and svalue != value
                if sshndx == shndx and sinfo & 0xf in (2, 3) and not names_function:
                    if svalue + ours - value != stock - stock_va:
                        return off, f'table word to +{svalue + ours - value:#x} vs stock +{stock - stock_va:#x}'
                    continue
                got = self.ours.target(oi, sym, ours)
                if not self.same_address(stock, got):
                    return off, f'pool word {got} vs stock {stock_target(self.stock, stock)}'
            elif kind == R_ARM_TLS_LE32:    # stock has thread-local data in one file alone, so its offsets are that file's
                if stock != THREAD_HEAD + elf.syms[sym][1] + ours:
                    return off, f'thread-local offset {elf.syms[sym][1] + ours:#x} vs stock {stock - THREAD_HEAD:#x}'
            elif kind in (R_ARM_REL32, R_ARM_GOTPC):
                pc = anchor(elf, shndx, value, value + size, value + off)
                if pc is None:
                    return off, 'a distance that no instruction adds to the program counter'
                va = (stock + stock_va + pc - value) & 0xffffffff
                if kind == R_ARM_GOTPC:
                    if va != self.got:
                        return off, f'table of addresses vs stock {stock_target(self.stock, va)}'
                    continue
                got = self.ours.target(oi, sym, (ours + pc - value - off) & 0xffffffff)
                if not self.same_address(va, got):
                    return off, f'address {got} vs stock {stock_target(self.stock, va)}'
            elif kind == R_ARM_GOT32:
                if not self.same_entry(self.got + stock, elf.syms[sym][0]):
                    return off, f'address of {elf.syms[sym][0]} vs stock {self.words.get(self.got + stock) or hex(stock)}'
            else:
                return off, f'relocation type {kind} not handled'
        return moved

    def same_entry(self, va, our_sym):
        """Whether stock's table of addresses holds that of our_sym at va, written by the linker or by the loader."""
        if va in self.words:
            return self.words[va] == our_sym
        try:
            return self.same_address(stock_word(self.stock, va), ('sym', our_sym, 0))
        except ValueError:
            return False

    def context(self, stock_va, our_sym, off):
        """Three instructions each side around a difference, for the reader."""
        oi, shndx, value, _ = self.ours.defs[our_sym]
        lo = max(off - 8, 0)

        def dis(path, *args):
            lines = subprocess.run(['arm-none-eabi-objdump', '-dr', '--no-show-raw-insn', *args, str(path)],
                                   capture_output=True, text=True, check=True).stdout.splitlines()
            return [' '.join(x.split()) for x in lines if x.startswith((' ', '\t')) and ':' in x][:6]

        stock = dis(self.binary, f'--start-address={stock_va + lo:#x}', f'--stop-address={stock_va + off + 8:#x}')
        ours = dis(self.objpaths[oi], '-j', self.ours.objs[oi].names[shndx],
                   f'--start-address={value + lo:#x}', f'--stop-address={value + off + 8:#x}')
        return '\n      stock: ' + ' | '.join(stock) + '\n      ours:  ' + ' | '.join(ours)

    def same_address(self, va, got):
        if isinstance(got, str):
            stock = stock_target(self.stock, va)
            # The linker keeps one file's copy of an inline function; another file may have named the header "./x.h".
            return stock == got or self.ours.is_weak(self.within[1]) and stock.replace('str:./', 'str:') == got.replace('str:./', 'str:')
        if got[0] == 'obj':
            return self.same_object(va, *got[1:])
        if got[0] == 'sec':
            return self.bss is not None and got[1] == '.bss' and va == self.bss + got[2]
        _, name, addend = got
        if self.bss is not None and name in self.ours.bss:
            return va == self.bss + self.ours.bss[name] + addend
        if addend == 0:
            return self.callee_ok(va, name)
        pretty = self.ours.name(name, self.within)
        return any(a + addend == va for a, n in self.byaddr.items() if n == pretty)

    def same_object(self, va, oi, shndx, start, size):
        """Our initialised data object against stock's bytes at va; a relocated word must address the same thing."""
        elf = self.ours.objs[oi]
        rel, base, i = elf.relocs.get(shndx, {}), elf.secs[shndx][4], 0
        while i < size:
            r = rel.get(start + i)
            if r is not None and r[0] == R_ARM_ABS32:
                word = stock_word(self.stock, va + i)
                addend, = struct.unpack_from('<I', elf.data, base + start + i)
                if elf.syms[r[1]][0] not in (self.plt.get(word), self.words.get(va + i)) and \
                        not self.same_address(word, self.ours.target(oi, r[1], addend)):
                    return False
                i += 4
            elif stock_byte(self.stock, va + i) != elf.data[base + start + i]:
                return False
            else:
                i += 1
        return True

    def listing(self, va, end, sym):
        """Normalised listings of stock va..end and our sym: calls named, branch targets as function offsets."""
        oi, shndx, value, size = self.ours.defs[sym]
        sides = []
        for path, args, base in ((self.binary, [f'--start-address={va:#x}', f'--stop-address={end:#x}'], va),
                                 (self.objpaths[oi], ['-j', self.ours.objs[oi].names[shndx],
                                                      f'--start-address={value:#x}',
                                                      f'--stop-address={value + size:#x}'], value)):
            lines = []
            for line in subprocess.run(['arm-none-eabi-objdump', '-dr', '--no-show-raw-insn', *args, str(path)],
                                       capture_output=True, text=True, check=True).stdout.splitlines():
                f = line.strip().split('\t')
                if ' R_ARM_CALL' in f[0] or ' R_ARM_JUMP24' in f[0]:
                    lines[-1] = lines[-1].split(' ')[0] + ' ' + self.ours.pretty.get(f[-1], f[-1])
                    continue
                if len(f) < 2 or not f[0].endswith(':'):
                    continue
                op, arg = f[1], (f[2] if len(f) > 2 else '').split('@')[0].split(' <')[0].strip()
                if op.startswith(('movw', 'movt')):
                    arg = arg.split('#')[0] + '#K'
                elif op.startswith('b') and arg[:1].isdigit() or op.startswith('b') and arg[:1] in 'abcdef':
                    target = int(arg, 16)
                    name = self.plt.get(target) or self.byaddr.get(target) or self.paired.get(target)
                    arg = self.ours.pretty.get(name, name) if name else f'+{target - base:#x}'
                lines.append(f'{op} {arg}')
            sides.append(lines)
        return sides

    def read_stock(self):
        """Stock's program and the names its loader knows."""
        self.stock, self.plt = stock_view(self.binary)
        self.words, copies = loader_names(self.stock)
        self.byaddr = {va: name for va, name in zip(copies, demangle(list(copies.values())).values())} | self.byaddr
        self.got = next((s[3] for n, s in zip(self.stock.names, self.stock.secs) if n == '.got'), None)

    def run(self):
        self.read_stock()
        for start, end, name in self.funcs:
            if not in_stock(self.stock, start, end):
                raise TableError(f'func {name}: {start:#x}..{end:#x} is not inside one stock section')
        with tempfile.TemporaryDirectory(prefix='static_parity_') as tmp:
            if not self.build(tmp):
                return 1
            holders = [p.name for p, elf in zip(self.objpaths, self.ours.objs)
                       if any(n == '.bss' and s[5] > 0 for n, s in zip(elf.names, elf.secs))]
            if self.bss is not None and len(holders) > 1:
                raise TableError(f'a bss line, but {len(holders)} objects have a .bss: {", ".join(holders)}')
            return self.report()

    def build(self, out, second_half=None, unoptimised=False):
        """Compile the sources into out and read the objects. With a list of our symbols, those start on the second half
        of 8 bytes and the other functions on the first; without one, they follow each other as the compiler has it."""
        env = os.environ | {'K2_MS_PROGRAM': self.binary.name}
        if unoptimised:
            env['K2_MS_UNOPTIMISED'] = '1'
        if second_half is not None:
            env['K2_MS_SECOND_HALF'] = ' ' + ' '.join(second_half)
        build = subprocess.run([str(ROOT / 'tests/master_server/build.sh'), out, *self.sources], cwd=ROOT, env=env,
                               capture_output=True, text=True)
        if build.returncode != 0:
            print(build.stdout + build.stderr)
            return False
        self.objpaths = sorted(Path(out).glob('*.o'))
        self.ours = Ours(self.objpaths)
        return True

    def verdict(self, start, end, sym):
        """What the report says of one function: 'same', or where it differs first."""
        size = self.ours.defs[sym][3]
        diff = self.compare(start, sym, min(size, end - start))
        if diff is None and size != end - start:
            diff = (min(size, end - start), f'size {size} vs stock {end - start}')
        return 'same' if diff is None else f'DIFFERS at +{diff[0]:#x}: {diff[1]}' + self.context(start, sym, diff[0])

    def verdicts(self, named):
        """One verdict for each function of the table, those on the other half of 8 bytes from the second build."""
        said = {f: self.verdict(f[0], f[1], named[f[2]]) if f[2] in named else 'NOT BUILT' for f in self.funcs}
        again = [f for f in self.funcs if said[f].startswith('DIFFERS') and
                 (f[0] - self.ours.defs[named[f[2]]][2]) % 8 != 0]
        if again:
            first = self.objpaths, self.ours
            with tempfile.TemporaryDirectory(prefix='static_parity_') as tmp:
                if self.build(tmp, [named[f[2]] for f in self.funcs if f[2] in named and f[0] % 8]):
                    said |= {f: self.verdict(f[0], f[1], named[f[2]]) for f in again}
            self.objpaths, self.ours = first
        return said

    def instances(self, done):
        """Compare the queued instances and all they lead to, but those in done; all compared ones and what differs."""
        done, differing = set(done), {}
        while self.queue:
            va, sym = self.queue.pop(0)
            if (va, sym) in done:
                continue
            done.add((va, sym))
            diff = self.compare(va, sym)
            if diff is not None:
                differing[va, sym] = f'DIFFERS at +{diff[0]:#x}: {diff[1]}' + self.context(va, sym, diff[0])
        return done, differing

    def follow_vtables(self):
        """Queue the functions of the named tables of virtual functions, slot by slot; how many tables, and what is wrong in them."""
        tables, wrong = {}, []
        for oi, elf in enumerate(self.ours.objs):
            for name, value, size, info, shndx in elf.syms:
                if name.startswith('_ZTV') and info & 0xf == 1 and 0 < shndx < len(elf.secs):
                    tables[self.ours.pretty.get(name, name)] = oi, shndx, value, size
        followed = {va: name for va, name in self.externs.items() if name in tables}
        for va, table in sorted(followed.items()):
            oi, shndx, value, size = tables[table]
            elf = self.ours.objs[oi]
            self.within = oi, None
            for off in range(0, size, 4):
                stock, slot = stock_word(self.stock, va + off), elf.relocs.get(shndx, {}).get(value + off)
                if slot is None:
                    same, sym = stock == elf.word(shndx, value + off), 'a plain word'
                else:
                    sym = elf.syms[slot[1]][0]
                    same = sym.startswith('_ZTI') or sym in (self.plt.get(stock), self.words.get(va + off)) or self.callee_ok(stock, sym)
                if not same:
                    wrong.append(f'{table} +{off:#x}: {self.ours.pretty.get(sym, sym)} vs stock {self.byaddr.get(stock, hex(stock))}')
        return len(followed), wrong

    def report(self):
        named = {self.ours.pretty.get(n, n): n for n in self.ours.defs}
        said = self.verdicts(named)
        for (start, _, name), verdict in said.items():
            print(f'{start:#x} {name}: {verdict}')
        failed = sum(v != 'same' for v in said.values())
        if self.follow:
            tables, wrong = self.follow_vtables()
            if not tables:
                raise TableError('a follow line, but no extern row names a table of virtual functions that ours defines')
            print(f'{tables} tables of virtual functions followed', *(f'  {w}: DIFFERS' for w in wrong), sep='\n')
            failed += len(wrong)
        done, differing = self.instances(set())
        weak = [(va, sym) for va, sym in differing if self.ours.is_weak(sym)]
        if weak:
            first = self.objpaths, self.ours
            with tempfile.TemporaryDirectory(prefix='static_parity_') as tmp:
                if self.build(tmp, unoptimised=True):
                    differing = {pair: text for pair, text in differing.items() if pair not in weak}
                    differing |= {pair: 'NOT BUILT with -O0' for pair in weak if pair[1] not in self.ours.defs}
                    self.queue = [pair for pair in weak if pair[1] in self.ours.defs]
                    done, again = self.instances(done - set(weak))
                    differing |= again
            self.objpaths, self.ours = first
        failed += len(differing)
        for (va, sym), text in differing.items():
            print(f'  instance {va:#x} {self.ours.pretty.get(sym, sym)}: {text}')
        print(f'{len(self.funcs)} functions, {len(done)} paired instances, {failed} differ')
        if self.show is not None and self.show[2] in named:
            start, end, name = self.show
            stock, ours = self.listing(start, end, named[name])
            print('\n'.join(difflib.unified_diff(stock, ours, 'stock', 'ours', lineterm='', n=2)))
        return 1 if failed else 0


if __name__ == '__main__':
    if len(sys.argv) not in (2, 4) or len(sys.argv) == 4 and sys.argv[2] != '--diff':
        print(__doc__, file=sys.stderr)
        sys.exit(2)
    try:
        sys.exit(Check(sys.argv[1], sys.argv[3] if len(sys.argv) == 4 else None).run())
    except TableError as e:
        print(e, file=sys.stderr)
        sys.exit(2)
