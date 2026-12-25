"""Pair every function of two stock master-server builds by normalised A32 instruction words into one table.

    python3 tools/decompile/ms_func_match.py <old elf> <old functions.tsv> <new elf> <new functions.tsv> <out.tsv>
        --old-label <text> --new-label <text>

The functions.tsv files are K2ExportAll.java exports, both from one Ghidra version. A function's words, from its entry
to the next entry, are compared with every absolute reference replaced by what it points at: a branch leaving the
function by its callee (a PLT stub by its dynamic symbol), a switch table word by its offset from the entry, a
pc-relative load, ADR or movw/movt pair by the value's class (a .rodata string by its bytes, a function entry, another
section by its name, a value in no section as itself). Pairing: PLT stubs by symbol, then equal normal forms, then one
unique set of referenced strings, then position between two pairs. A pair whose calls reach other partners than the
pairing gives is changed. Blind spots: which global a D:<section> token names, and a constant inside a section's
address range, which reads as an address.
Exit 0: table written; 2: input it cannot read or an output it cannot write.
"""
import argparse
import bisect
import hashlib
import os
import re
import stat
import struct
import sys
from collections import Counter
from dataclasses import dataclass

MAX_ELF = 64 << 20
MAX_TSV = 16 << 20
MAX_STRING = 4096
EM_ARM = 40
SHF_ALLOC = 0x2
SHF_EXECINSTR = 0x4
SHF_TLS = 0x400
SHT_NOBITS = 8
ELF_HEADER = struct.Struct('<16sHHIIIIIHHHHHH')
SECTION_HEADER = struct.Struct('<IIIIIIIIII')
FUNCS_COLUMNS = ['entry', 'name', 'body_bytes', 'thunk']
ENTRY = re.compile(r'0x[0-9a-f]{1,8}')
COUNT = re.compile(r'[0-9]{1,9}')
SYMBOL = re.compile(r'[!-~]{1,512}')
RAW = re.compile(r'[0-9a-f]{8}')
LOCATION = re.compile(rb'(.*):[0-9]+', re.DOTALL)
LABEL = re.compile(r'[ -~]{1,200}')
NOT_TEXT = bytes(b for b in range(256) if b < 32 and b not in (9, 10, 13) or b == 127)
STATUSES = ('equal', 'moved_equal', 'changed', 'new', 'gone')


class InputError(Exception):
    """An input the tool cannot read: the file or address and what failed on it."""


@dataclass(frozen=True)
class Section:
    name: str
    addr: int
    size: int
    offset: int
    nobits: bool
    code: bool


@dataclass(frozen=True)
class Norm:
    digest: str
    items: tuple[str, ...]
    calls: tuple[int, ...]
    strings: tuple[str, ...]
    tables: int


@dataclass(frozen=True)
class Side:
    code: dict[int, Norm]
    stubs: dict[int, str]
    sizes: dict[int, int]
    bodies: dict[int, int]
    externals: int


@dataclass(frozen=True)
class Row:
    status: str
    old: int | None
    new: int | None
    old_size: int | None
    new_size: int | None
    method: str
    detail: str


def expand_imm(imm12: int) -> int:
    rot = (imm12 >> 8) * 2
    value = imm12 & 0xFF
    return ((value >> rot) | (value << (32 - rot))) & 0xFFFFFFFF if rot else value


def branch_target(addr: int, word: int) -> int:
    offset = ((word & 0xFFFFFF) ^ 0x800000) - 0x800000
    thumb_half = (word >> 23) & 2 if word >> 28 == 0xF else 0
    return (addr + 8 + offset * 4 + thumb_half) & 0xFFFFFFFF


def is_branch(word: int) -> bool:
    return word & 0x0E000000 == 0x0A000000


def pc_load(addr: int, word: int) -> tuple[int, int, bool] | None:
    """Address, byte count and 'may hold a pointer' of a pc-relative load, or None."""
    if word >> 28 == 0xF:
        return None
    base = (addr + 8) & ~3
    if word & 0x0E1F0000 == 0x041F0000:
        offset, size, pointer = word & 0xFFF, 1 if word & 0x400000 else 4, not word & 0x400000
    elif word & 0x0E4F0090 == 0x004F0090:
        kind = (word >> 20 & 1, word >> 5 & 3)
        sizes = {(1, 1): 2, (1, 2): 1, (1, 3): 2, (0, 2): 8}
        if kind not in sizes:
            return None
        offset, size, pointer = (word >> 4 & 0xF0) | (word & 0xF), sizes[kind], False
    elif word & 0x0F3F0E00 == 0x0D1F0A00:
        offset, size, pointer = (word & 0xFF) * 4, 8 if word & 0x100 else 4, False
    else:
        return None
    return (base + offset if word & 0x800000 else base - offset) & 0xFFFFFFFF, size, pointer


def adr_target(addr: int, word: int) -> int | None:
    if word >> 28 == 0xF or word & 0x0FFF0000 not in (0x028F0000, 0x024F0000):
        return None
    imm = expand_imm(word & 0xFFF)
    base = (addr + 8) & ~3
    return (base + imm if word & 0x00800000 else base - imm) & 0xFFFFFFFF


def table_size(previous: int, word: int) -> int | None:
    """Entry count of the switch table after exactly cmp rM, #n; ldrls pc, [pc, rM, lsl #2], or None."""
    if previous & 0xFFF0F000 != 0xE3500000 or word & 0xFFFFFFF0 != 0x979FF100 or previous >> 16 & 0xF != word & 0xF:
        return None
    return expand_imm(previous & 0xFFF) + 1


def movw_movt(word: int) -> tuple[str, int, int] | None:
    """('movw' or 'movt', Rd, imm16) of a MOVW/MOVT, or None."""
    if word >> 28 == 0xF or word & 0x0FB00000 != 0x03000000:
        return None
    return 'movt' if word & 0x00400000 else 'movw', word >> 12 & 0xF, (word >> 4 & 0xF000) | (word & 0xFFF)


class Image:
    """One ARM ELF's allocated sections, read with every offset and length checked."""

    def __init__(self, data: bytes, what: str) -> None:
        self.data = data
        self.what = what
        self.entries: frozenset[int] = frozenset()
        self.stub_cache: dict[int, str | None] = {}
        if len(data) < ELF_HEADER.size or data[:6] != b'\x7fELF\x01\x01':
            raise InputError(f'{what}: not a 32-bit little-endian ELF')
        header = ELF_HEADER.unpack_from(data)
        machine, shoff, shentsize, shnum, shstrndx = header[2], header[6], header[11], header[12], header[13]
        if machine != EM_ARM or shentsize != SECTION_HEADER.size or shstrndx >= shnum:
            raise InputError(f'{what}: not an ARM ELF with a readable section table')
        if shoff + shnum * shentsize > len(data):
            raise InputError(f'{what}: section table past the end of the file')
        raw = [SECTION_HEADER.unpack_from(data, shoff + i * shentsize) for i in range(shnum)]
        names = raw[shstrndx]
        named = [(self.cut_string(names[4], names[5], h[0], 'section name'), h) for h in raw]
        self.by_name = {name: h for name, h in named}
        sections = [Section(name, h[3], h[5], h[4], h[1] == SHT_NOBITS, bool(h[2] & SHF_EXECINSTR))
                    for name, h in named if h[2] & SHF_ALLOC and not h[2] & SHF_TLS and h[5]]
        sections.sort(key=lambda s: s.addr)
        for a, b in zip(sections, sections[1:]):
            if a.addr + a.size > b.addr:
                raise InputError(f'{what}: sections {a.name} and {b.name} overlap')
        for s in sections:
            if not s.nobits and s.offset + s.size > len(data):
                raise InputError(f'{what}: section {s.name} past the end of the file')
        self.sections = tuple(sections)
        self.starts = [s.addr for s in sections]
        self.got_symbols = self.plt_relocations()

    def cut_string(self, offset: int, size: int, index: int, kind: str) -> str:
        if index >= size or offset + size > len(self.data):
            raise InputError(f'{self.what}: {kind} at {index:#x} outside its table')
        end = self.data.find(b'\0', offset + index, offset + size)
        if end < 0:
            raise InputError(f'{self.what}: {kind} at {index:#x} not terminated')
        return self.data[offset + index:end].decode('latin-1')

    def plt_relocations(self) -> dict[int, str]:
        if not {'.rel.plt', '.dynsym', '.dynstr'} <= self.by_name.keys():
            raise InputError(f'{self.what}: no .rel.plt, .dynsym or .dynstr')
        rel, dynsym, dynstr = self.by_name['.rel.plt'], self.by_name['.dynsym'], self.by_name['.dynstr']
        if rel[4] + rel[5] > len(self.data) or dynsym[4] + dynsym[5] > len(self.data):
            raise InputError(f'{self.what}: .rel.plt or .dynsym past the end of the file')
        symbols: dict[int, str] = {}
        for slot, info in struct.iter_unpack('<II', self.data[rel[4]:rel[4] + rel[5] // 8 * 8]):
            index = info >> 8
            if (index + 1) * 16 > dynsym[5]:
                raise InputError(f'{self.what}: .rel.plt symbol {index} outside .dynsym')
            name_offset = int.from_bytes(self.data[dynsym[4] + index * 16:dynsym[4] + index * 16 + 4], 'little')
            name = self.cut_string(dynstr[4], dynstr[5], name_offset, 'symbol name')
            if not SYMBOL.fullmatch(name):
                raise InputError(f'{self.what}: unprintable symbol name for GOT slot {slot:#x}')
            symbols[slot] = name
        return symbols

    def section_at(self, addr: int) -> Section | None:
        i = bisect.bisect_right(self.starts, addr) - 1
        if i < 0 or addr >= self.sections[i].addr + self.sections[i].size:
            return None
        return self.sections[i]

    def read(self, addr: int, size: int) -> bytes:
        section = self.section_at(addr)
        if section is None or section.nobits or addr + size > section.addr + section.size:
            raise InputError(f'{self.what}: {size} B at {addr:#x} outside the file-backed sections')
        offset = section.offset + addr - section.addr
        return self.data[offset:offset + size]

    def words(self, entry: int, size: int) -> tuple[int, ...]:
        section = self.section_at(entry)
        if section is None or not section.code or size % 4 or entry % 4:
            raise InputError(f'{self.what}: function {entry:#x} ({size} B) is no A32 body in a code section')
        return struct.unpack(f'<{size // 4}I', self.read(entry, size))

    def stub_symbol(self, entry: int) -> str | None:
        """Symbol of the PLT stub at entry: add ip, pc, #a; add ip, ip, #b; ldr pc, [ip, #c]!."""
        if entry not in self.stub_cache:
            first, second, third = struct.unpack('<3I', self.read(entry, 12))
            symbol = None
            if (first & 0xFFFFF000, second & 0xFFFFF000, third & 0xFFFFF000) == (0xE28FC000, 0xE28CC000, 0xE5BCF000):
                slot = (entry + 8 + expand_imm(first & 0xFFF) + expand_imm(second & 0xFFF) + (third & 0xFFF))
                symbol = self.got_symbols.get(slot & 0xFFFFFFFF)
            self.stub_cache[entry] = symbol
        return self.stub_cache[entry]

    def string_at(self, addr: int, section: Section) -> str | None:
        offset = section.offset + addr - section.addr
        end = self.data.find(b'\0', offset, min(section.offset + section.size, offset + MAX_STRING))
        text = self.data[offset:end]
        if end < 0 or text.translate(None, NOT_TEXT) != text:
            return None
        try:
            text.decode('utf-8')
        except UnicodeDecodeError:
            return None
        return text.hex()

    def code_token(self, target: int, calls: list[int]) -> str:
        section = self.section_at(target)
        if section is None:
            return f'K:{target:08x}'
        if section.name == '.plt':
            symbol = self.stub_symbol(target) if target % 4 == 0 else None
            return f'I:{symbol}' if symbol else 'T:.plt'
        if target in self.entries:
            calls.append(target)
            return 'F'
        return f'T:{section.name}'

    def classify(self, value: int, calls: list[int]) -> str:
        section = self.section_at(value)
        if section is None:
            return f'K:{value:08x}'
        if section.code:
            return self.code_token(value, calls)
        if section.name == '.rodata':
            text = self.string_at(value, section)
            return f'S:{text}' if text is not None else 'D:.rodata'
        return f'D:{section.name}'

    def normal_form(self, entry: int, size: int) -> Norm:
        words = self.words(entry, size)
        end = entry + size
        items: list[str] = []
        calls: list[int] = []
        pool: list[tuple[int, int]] = []
        table = range(0)
        tables = 0
        for i, word in enumerate(words):
            addr = entry + 4 * i
            item = f'{word:08x}'
            if i in table:
                item = f'J:{word - entry:x}' if entry <= word < end else f'J {self.classify(word, calls)}'
            elif i and (entries := table_size(words[i - 1], word)) is not None:
                table = range(i + 2, min(i + 2 + entries, len(words)))
                tables += 1
            elif is_branch(word):
                target = branch_target(addr, word)
                if not entry <= target < end:
                    item = f'{word >> 24:02x} {self.code_token(target, calls)}'
            elif (load := pc_load(addr, word)) is not None:
                target, count, pointer = load
                data = self.read(target, count)
                token = self.classify(int.from_bytes(data, 'little'), calls) if pointer else data.hex()
                item = f'{word:08x} {token}'
                pool.append((target, count))
            elif (pair := movw_movt(word)) is not None and pair[0] == 'movt' and i:
                low = movw_movt(words[i - 1])
                if low is not None and low[0] == 'movw' and low[1] == pair[1]:
                    token = self.classify(pair[2] << 16 | low[2], calls)
                    if not token.startswith('K:'):
                        items[i - 1] = f'{words[i - 1] & 0xFFF0F000:08x}'
                        item = f'{word & 0xFFF0F000:08x} {token}'
            elif (adr := adr_target(addr, word)) is not None:
                item = f'{word & 0xFFFFF000:08x} {self.classify(adr, calls)}'
            items.append(item)
        for target, count in pool:
            for addr in range(target & ~3, target + count, 4):
                if entry <= addr < end:
                    items[(addr - entry) // 4] = 'P'
        strings = tuple(sorted(item.split(' ', 1)[1] for item in items if ' S:' in item and not item.endswith(' S:')))
        digest = hashlib.sha256('\n'.join(items).encode()).hexdigest()
        return Norm(digest, tuple(items), tuple(calls), strings, tables)


def read_functions(text: str, what: str) -> list[tuple[int, int, bool]]:
    lines = text.split('\n')
    if lines[0].split('\t')[:4] != FUNCS_COLUMNS:
        raise InputError(f'{what}: header is not {" ".join(FUNCS_COLUMNS)} ...')
    rows: dict[int, tuple[int, int, bool]] = {}
    for number, line in enumerate(lines[1:], 2):
        if not line:
            continue
        fields = line.split('\t')
        if len(fields) < 4 or not ENTRY.fullmatch(fields[0]) or not COUNT.fullmatch(fields[2]) \
                or fields[3] not in ('true', 'false'):
            raise InputError(f'{what}:{number}: not an entry, name, body_bytes, thunk row')
        entry = int(fields[0], 16)
        if entry in rows:
            raise InputError(f'{what}:{number}: entry {entry:#x} listed twice')
        rows[entry] = (entry, int(fields[2]), fields[3] == 'true')
    return sorted(rows.values())


def load_side(data: bytes, functions: str, what: str) -> Side:
    """A function spans from its entry to the next entry or its section's end: Ghidra's body_bytes is no length."""
    image = Image(data, what)
    placed: list[tuple[int, int, Section]] = []
    externals = 0
    for entry, body, thunk in read_functions(functions, what):
        section = image.section_at(entry)
        if section is None and thunk:
            externals += 1
        elif section is None or not section.code:
            raise InputError(f'{what}: function {entry:#x} outside every code section')
        else:
            placed.append((entry, body, section))
    spans: dict[int, int] = {}
    for (entry, _, section), (following, _, _) in zip(placed, [*placed[1:], (1 << 32, 0, None)]):
        spans[entry] = min(following, section.addr + section.size) - entry
    image.entries = frozenset(entry for entry, _, section in placed if section.name != '.plt')
    stubs: dict[int, str] = {}
    code: dict[int, Norm] = {}
    for entry, _, section in placed:
        if section.name != '.plt':
            code[entry] = image.normal_form(entry, spans[entry])
        elif (symbol := image.stub_symbol(entry)) is not None:
            stubs[entry] = symbol
        else:
            raise InputError(f'{what}: {entry:#x} in .plt is no PLT stub')
    bodies = {entry: body for entry, body, section in placed if section.name != '.plt'}
    return Side(code, stubs, spans, bodies, externals)


def longer_than_body(side: Side, entry: int | None) -> bool:
    return entry in side.bodies and side.sizes[entry] > side.bodies[entry]


def grouped(old: dict[int, str], new: dict[int, str]) -> dict[str, tuple[list[int], list[int]]]:
    groups: dict[str, tuple[list[int], list[int]]] = {}
    for entry, key in sorted(old.items()):
        groups.setdefault(key, ([], []))[0].append(entry)
    for entry, key in sorted(new.items()):
        groups.setdefault(key, ([], []))[1].append(entry)
    return groups


def increasing_chain(anchors: list[tuple[int, int]]) -> list[tuple[int, int]]:
    """Longest run of anchors (sorted by old entry) whose new entries also rise."""
    tails: list[int] = []
    tail_index: list[int] = []
    previous: list[int] = []
    for i, (_, new) in enumerate(anchors):
        k = bisect.bisect_left(tails, new)
        previous.append(tail_index[k - 1] if k else -1)
        if k == len(tails):
            tails.append(new)
            tail_index.append(i)
        else:
            tails[k] = new
            tail_index[k] = i
    chain: list[tuple[int, int]] = []
    i = tail_index[-1] if tail_index else -1
    while i >= 0:
        chain.append(anchors[i])
        i = previous[i]
    return chain[::-1]


def pair_functions(old: Side, new: Side) -> dict[int, tuple[int, str]]:
    pairs: dict[int, tuple[int, str]] = {}
    for olds, news in grouped(old.stubs, new.stubs).values():
        if len(olds) == len(news) == 1:
            pairs[olds[0]] = (news[0], 'import')
    digests = grouped({e: n.digest for e, n in old.code.items()}, {e: n.digest for e, n in new.code.items()})
    for olds, news in digests.values():
        if len(olds) == len(news):
            for o, n in zip(olds, news):
                pairs[o] = (n, 'hash' if len(olds) == 1 else 'hash_order')
    taken = {n for n, _ in pairs.values()}
    strings = grouped({e: repr(n.strings) for e, n in old.code.items() if n.strings and e not in pairs},
                      {e: repr(n.strings) for e, n in new.code.items() if n.strings and e not in taken})
    for olds, news in strings.values():
        if len(olds) == len(news) == 1:
            pairs[olds[0]] = (news[0], 'strings')
            taken.add(news[0])
    chain = increasing_chain(sorted((o, n) for o, (n, _) in pairs.items() if o in old.code))
    free_old = sorted(e for e in old.code if e not in pairs)
    free_new = sorted(e for e in new.code if e not in taken)
    bounds = [(-1, -1), *chain, (1 << 32, 1 << 32)]
    for (o1, n1), (o2, n2) in zip(bounds, bounds[1:]):
        olds = free_old[bisect.bisect_right(free_old, o1):bisect.bisect_left(free_old, o2)]
        news = free_new[bisect.bisect_right(free_new, n1):bisect.bisect_left(free_new, n2)]
        if len(olds) == len(news):
            for o, n in zip(olds, news):
                pairs[o] = (n, 'order')
    return pairs


def immediate_pair(a: str, b: str) -> tuple[int, int] | None:
    if not RAW.fullmatch(a) or not RAW.fullmatch(b):
        return None
    x, y = int(a, 16), int(b, 16)
    mx, my = movw_movt(x), movw_movt(y)
    if mx is not None and my is not None and x & 0xFFF0F000 == y & 0xFFF0F000:
        return mx[2], my[2]
    if x & 0x0E000000 == 0x02000000 and x & 0xFFFFF000 == y & 0xFFFFF000:
        return expand_imm(x & 0xFFF), expand_imm(y & 0xFFF)
    return None


def location_shift(a: str, b: str) -> bool:
    """Both string tokens are log locations 'file:line' of one file with other lines."""
    x, y = (LOCATION.fullmatch(bytes.fromhex(item.split(' S:', 1)[1])) for item in (a, b))
    return x is not None and y is not None and x[1] == y[1]


def change_detail(a: tuple[str, ...], b: tuple[str, ...]) -> str:
    detail = f'words {len(a)}/{len(b)}'
    if len(a) != len(b):
        return detail
    differing = [(x, y) for x, y in zip(a, b) if x != y]
    values = [v for x, y in differing if (v := immediate_pair(x, y)) is not None]
    texts = [(x, y) for x, y in differing if ' S:' in x and ' S:' in y]
    locations = sum(location_shift(x, y) for x, y in texts)
    detail += f' diff {len(differing)} imm {len(values)} str {len(texts)} loc {locations}'
    if values:
        detail += ' ' + ','.join(f'{p}>{q}' for p, q in values[:4]) + (',...' if len(values) > 4 else '')
    return detail


def match(old: Side, new: Side) -> list[Row]:
    pairs = pair_functions(old, new)
    rows: list[Row] = []
    for o in sorted([*old.code, *old.stubs]):
        if o not in pairs:
            rows.append(Row('gone', o, None, old.sizes[o], None, '-', old.stubs.get(o, '-')))
            continue
        n, method = pairs[o]
        moved = 'equal' if o == n else 'moved_equal'
        if o in old.stubs:
            rows.append(Row(moved, o, n, old.sizes[o], new.sizes[n], method, old.stubs[o]))
            continue
        a, b = old.code[o], new.code[n]
        if a.digest != b.digest:
            rows.append(Row('changed', o, n, old.sizes[o], new.sizes[n], method, change_detail(a.items, b.items)))
            continue
        wrong = [(x, y) for x, y in zip(a.calls, b.calls) if pairs.get(x, (None, ''))[0] != y]
        if wrong:
            detail = f'callee {wrong[0][0]:#x}>{wrong[0][1]:#x}'
            rows.append(Row('changed', o, n, old.sizes[o], new.sizes[n], 'callee', detail))
        else:
            rows.append(Row(moved, o, n, old.sizes[o], new.sizes[n], method, '-'))
    taken = {n for n, _ in pairs.values()}
    for n in sorted([*new.code, *new.stubs]):
        if n not in taken:
            rows.append(Row('new', None, n, None, new.sizes[n], '-', new.stubs.get(n, '-')))
    return rows


def render(rows: list[Row], header: list[str]) -> str:
    def cell(value: int | None, hexa: bool) -> str:
        return '-' if value is None else f'{value:#x}' if hexa else str(value)
    counts = Counter(row.status for row in rows)
    lines = [*header, '# ' + ' '.join(f'{s} {counts[s]}' for s in STATUSES),
             'status\told_entry\tnew_entry\told_span\tnew_span\tmethod\tdetail']
    lines += ['\t'.join([r.status, cell(r.old, True), cell(r.new, True), cell(r.old_size, False),
                         cell(r.new_size, False), r.method, r.detail]) for r in rows]
    return '\n'.join(lines) + '\n'


def read_input(path: str, limit: int) -> bytes:
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        try:
            info = os.fstat(fd)
            if not stat.S_ISREG(info.st_mode) or info.st_size > limit:
                raise InputError(f'{path}: not a regular file of at most {limit} B')
            data = os.read(fd, limit + 1)
        finally:
            os.close(fd)
    except OSError as error:
        raise InputError(f'{path}: {error.strerror or error}') from error
    if len(data) != info.st_size:
        raise InputError(f'{path}: read {len(data)} B of {info.st_size}')
    return data


def side_header(role: str, label: str, elf: bytes, functions: bytes, side: Side) -> str:
    longer = sum(longer_than_body(side, entry) for entry in side.bodies)
    tables = sum(norm.tables for norm in side.code.values())
    return (f'# {role} {label}: elf sha256 {hashlib.sha256(elf).hexdigest()}, functions.tsv sha256 '
            f'{hashlib.sha256(functions).hexdigest()}, external thunks skipped {side.externals}, '
            f"spans longer than Ghidra's body {longer}, switch tables {tables}")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description='Pair master-server functions of two builds.')
    for name in ('old_elf', 'old_functions', 'new_elf', 'new_functions', 'out'):
        parser.add_argument(name)
    parser.add_argument('--old-label', required=True)
    parser.add_argument('--new-label', required=True)
    args = parser.parse_args(argv)
    try:
        for label in (args.old_label, args.new_label):
            if not LABEL.fullmatch(label):
                raise InputError(f'label {label!r}: printable ASCII only')
        files = [read_input(args.old_elf, MAX_ELF), read_input(args.old_functions, MAX_TSV),
                 read_input(args.new_elf, MAX_ELF), read_input(args.new_functions, MAX_TSV)]
        try:
            texts = [files[1].decode(), files[3].decode()]
        except UnicodeDecodeError as error:
            raise InputError(f'functions.tsv: not UTF-8 ({error.reason})') from error
        old = load_side(files[0], texts[0], args.old_elf)
        new = load_side(files[2], texts[1], args.new_elf)
    except InputError as error:
        print(f'ms_func_match: {error}', file=sys.stderr)
        return 2
    header = [f'# master-server functions, {args.old_label} against {args.new_label} (tools/decompile/ms_func_match.py)',
              side_header('old', args.old_label, files[0], files[1], old),
              side_header('new', args.new_label, files[2], files[3], new)]
    rows = match(old, new)
    padded = sum(r.status == 'changed' and (longer_than_body(old, r.old) or longer_than_body(new, r.new))
                 for r in rows)
    header.append(f"# changed rows whose span is longer than Ghidra's body on either side {padded}")
    text = render(rows, header)
    try:
        with open(args.out, 'w', encoding='ascii', newline='\n') as out:
            out.write(text)
    except OSError as error:
        print(f'ms_func_match: {args.out}: {error.strerror or error}', file=sys.stderr)
        return 2
    print('\n'.join(line for line in text.split('\n') if line.startswith('# ')))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
