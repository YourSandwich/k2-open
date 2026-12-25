"""Static parity of the keybox C reference (programs/keybox/) with stock /usr/bin/keybox 1.1.7.0, function by function.

usage: python3 -I tests/keybox/keybox_code.py STOCK OURS   (OURS: programs/keybox/build.sh's keybox, symbols kept)
Each function of FUNCTIONS has stock's size and words; branches compare by target (an offset in the function, a
function of the table, a PLT import's name), literal-pool words by what they address. main is not compared: 548 B
against stock's 544 (register assignment). Exit 0 all equal, 1 a difference, 2 a bad input.
"""
import struct
import sys
from pathlib import Path
from typing import NamedTuple

FUNCTIONS = (
    (0x10cdc, 'usage'), (0x10d14, 'map_dirty_set'), (0x10d40, 'map_dirty_clear'), (0x10d6c, 'map_dirty_get'),
    (0x10d94, 'split_key_value'), (0x10e28, 'cmdline_value'), (0x11010, 'get_storage_type'),
    (0x1123c, 'check_secure_object'), (0x112f0, 'check_map'), (0x11398, 'nand_secblk_read'),
    (0x115c8, 'nand_secblk_write'), (0x11808, 'emmc_read_copy0'), (0x11a40, 'emmc_read_copy1'),
    (0x11c80, 'emmc_write'), (0x11f98, 'read_item'), (0x120dc, 'read_map'), (0x12320, 'storage_read'),
    (0x1242c, 'storage_write'), (0x12544, 'sst_read'), (0x12580, 'sst_write'), (0x125bc, 'probe_sst_device'),
    (0x12624, 'map_find'), (0x128cc, 'map_find_or_add'), (0x12a68, 'unwrap_secure_object'),
    (0x12b88, 'wrap_secure_object'), (0x12d28, 'sunxi_secure_storage_read'), (0x12ef4, 'sunxi_secure_storage_write'),
    (0x1301c, 'sunxi_secure_storage_probe'), (0x130dc, 'sunxi_secure_object_erase'),
    (0x13198, 'sunxi_secure_object_list'), (0x13558, 'sunxi_secure_object_read'),
    (0x13658, 'sunxi_secure_object_write'), (0x13858, 'sunxi_secure_storage_init'),
    (0x139ac, 'sunxi_secure_storage_exit'), (0x13b10, 'sunxi_secure_storage_support'), (0x13b58, 'sst_nand_read'),
    (0x13d38, 'sst_nand_write'), (0x13f18, 'sst_emmc_read_copy0'), (0x140e8, 'sst_emmc_read_copy1'),
    (0x142c0, 'sst_emmc_write'), (0x14524, 'secure_data_write'), (0x14708, 'secure_data_read'),
    (0x147e8, 'crc32_no_comp'), (0x14a50, 'crc32'),
)
STOCK_END = 0x14a94
STRING_MAX = 512
SHT_NOBITS = 8
STT_FUNC = 2


class BadInput(Exception):
    """An input that is not the ELF32 little-endian ARM executable this check reads."""


class Section(NamedTuple):
    """One section header's fields this check uses."""

    type: int
    addr: int
    offset: int
    size: int


class Elf:
    """Sections, function symbols and PLT import names of an ELF32 little-endian executable."""

    def __init__(self, path):
        self.path = path
        self.data = Path(path).read_bytes()
        if self.data[:6] != b'\x7fELF\x01\x01':
            raise BadInput(f'{path}: not an ELF32 little-endian file')
        shoff, = self.unpack('<I', 32)
        shentsize, shnum, shstrndx = self.unpack('<HHH', 46)
        if shentsize < 24 or shstrndx >= shnum:
            raise BadInput(f'{path}: no section header string table')
        heads = [self.unpack('<IIIIII', shoff + i * shentsize) for i in range(shnum)]
        names = heads[shstrndx][4]
        self.sections = {self.cstr(names + h[0], 64).decode('ascii', 'replace'): Section(h[1], h[3], h[4], h[5])
                         for h in heads}
        self.functions = {}
        if '.symtab' in self.sections and '.strtab' in self.sections:
            self.functions = {name: value & ~1 for value, info, name in self.symbols('.symtab', '.strtab')
                              if info & 0xf == STT_FUNC}
        self.plt = self.plt_names()

    def unpack(self, fmt, offset):
        """struct.unpack_from that names the file when the bytes run out."""
        if offset < 0 or offset + struct.calcsize(fmt) > len(self.data):
            raise BadInput(f'{self.path}: truncated at 0x{offset:x}')
        return struct.unpack_from(fmt, self.data, offset)

    def cstr(self, offset, limit):
        """The NUL-terminated bytes at a file offset, at most limit of them."""
        end = self.data.find(b'\0', offset, offset + limit)
        return self.data[offset:end if end >= 0 else offset + limit]

    def symbols(self, table, strings):
        """(value, info, name) of each entry of a symbol table."""
        tab, text = self.sections[table], self.sections[strings]
        for at in range(tab.offset, tab.offset + tab.size - tab.size % 16, 16):
            name, value, _, info = self.unpack('<IIIB', at)
            yield value, info, self.cstr(text.offset + name, 256).decode('ascii', 'replace')

    def plt_names(self):
        """PLT entry address -> imported name, in .rel.plt's order (a 20-byte header, then equal entries)."""
        for need in ('.rel.plt', '.plt', '.dynsym', '.dynstr'):
            if need not in self.sections:
                raise BadInput(f'{self.path}: no {need}')
        dyn = [name for _, _, name in self.symbols('.dynsym', '.dynstr')]
        rel, plt = self.sections['.rel.plt'], self.sections['.plt']
        slots = [self.unpack('<II', at)[1] >> 8 for at in range(rel.offset, rel.offset + rel.size - rel.size % 8, 8)]
        entry = (plt.size - 20) // len(slots) if slots else 0
        if entry not in (12, 16) or 20 + entry * len(slots) != plt.size or max(slots) >= len(dyn):
            raise BadInput(f'{self.path}: a PLT layout this check does not know')
        return {plt.addr + 20 + i * entry: dyn[s] for i, s in enumerate(slots)}

    def section_at(self, addr):
        """(name, section) of the allocated section holding addr, else None."""
        return next(((n, s) for n, s in self.sections.items() if s.addr and s.addr <= addr < s.addr + s.size), None)

    def word(self, addr):
        """The little-endian word at a loaded address, from a section with file contents."""
        found = self.section_at(addr)
        if found is None or found[1].type == SHT_NOBITS or addr + 4 > found[1].addr + found[1].size:
            raise BadInput(f'{self.path}: no file contents at 0x{addr:x}')
        return self.unpack('<I', found[1].offset + addr - found[1].addr)[0]

    def data_at(self, addr, through_got=True):
        """What an address names: a .rodata string, a .got slot's target, else section and offset."""
        found = self.section_at(addr)
        if found is None:
            return ('outside', addr)
        name, sec = found
        if name == '.rodata':
            return ('string', self.cstr(sec.offset + addr - sec.addr, min(STRING_MAX, sec.addr + sec.size - addr)))
        if name == '.got' and through_got:
            return ('got', self.data_at(self.word(addr), False))
        return (name, addr - sec.addr)


def listing(elf, start, end, names):
    """Each word of [start, end) as what it means: an instruction, a branch target or an addressed object."""
    words = [elf.word(a) for a in range(start, end, 4)]
    loads = {}
    for i, w in enumerate(words):
        if w & 0x0f7f0000 == 0x051f0000:  # ldr rT, [pc, #+-imm]
            at = start + 4 * i + 8 + (w & 0xfff if w & 0x800000 else -(w & 0xfff))
            if start <= at < end and at % 4 == 0:
                loads[i] = (at - start) // 4
    pool = set(loads.values())
    meaning: list[tuple[object, ...]] = [('word', w) for w in words]
    base = {}
    for i, w in enumerate(words):
        if i in loads and i + 1 < len(words):
            lit, nxt, rt = loads[i], words[i + 1], (w >> 12) & 15
            if nxt & 0x0fff0ff0 == 0x008f0000 and nxt & 15 == rt:  # add rD, pc, rT: a pc-relative address
                target = (words[lit] + start + 4 * (i + 1) + 8) & 0xffffffff
                meaning[lit] = ('addr', elf.data_at(target))
                base[(nxt >> 12) & 15] = target
            elif nxt & 0x0ff00ff0 == 0x07900000 and nxt & 15 == rt and (nxt >> 16) & 15 in base:  # ldr rD, [rB, rT]
                meaning[lit] = ('slot', elf.data_at((base[(nxt >> 16) & 15] + words[lit]) & 0xffffffff))
        elif w & 0x0e000000 == 0x0a000000 and w >> 28 != 15 and i not in pool:  # b/bl
            target = (start + 4 * i + 8 + ((w & 0xffffff) ^ 0x800000) * 4 - 0x2000000) & 0xffffffff
            where = (('local', target - start) if start <= target < end else
                     ('plt', elf.plt[target]) if target in elf.plt else ('function', names.get(target, target)))
            meaning[i] = ('branch', w & 0xff000000, where)
    for lit in pool:  # the non-PIC unit (usage) loads absolute addresses
        if meaning[lit][0] == 'word' and elf.section_at(words[lit]) is not None:
            meaning[lit] = ('absolute', elf.data_at(words[lit]))
    return meaning


def compare(stock, ours):
    """Prints each function's verdict and returns the number of differing functions."""
    order = sorted((a, n) for n, a in ours.functions.items())
    names = [n for _, n in order]
    first = names.index(FUNCTIONS[0][1]) if FUNCTIONS[0][1] in names else len(names)
    span = order[first:first + len(FUNCTIONS) + 1]
    if [n for _, n in span[:-1]] != [n for _, n in FUNCTIONS] or len(span) != len(FUNCTIONS) + 1:
        raise BadInput(f'{ours.path}: its functions are not in stock order from usage to crc32, then one more')
    stock_start = [a for a, _ in FUNCTIONS] + [STOCK_END]
    ours_start = [a for a, _ in span]
    stock_names = dict(FUNCTIONS)
    ours_names = dict(span[:-1])
    bad = 0
    for i, (_, name) in enumerate(FUNCTIONS):
        size, ours_size = stock_start[i + 1] - stock_start[i], ours_start[i + 1] - ours_start[i]
        if size != ours_size:
            print(f'DIFF {name}: size stock {size} ours {ours_size}')
            bad += 1
            continue
        a = listing(stock, stock_start[i], stock_start[i + 1], stock_names)
        b = listing(ours, ours_start[i], ours_start[i + 1], ours_names)
        at = next((k for k in range(len(a)) if a[k] != b[k]), None)
        if at is None:
            print(f'ok   {name} {size} B')
        else:
            print(f'DIFF {name} +{4 * at}: stock {a[at]!r:.160} ours {b[at]!r:.160}')
            bad += 1
    if 'main' in names and names.index('main') + 1 < len(order):
        at = names.index('main')
        print(f'main not compared: stock 544 B, ours {order[at + 1][0] - order[at][0]} B')
    print(f'functions {len(FUNCTIONS)}, differ {bad}')
    return bad


def main(argv):
    """Exit status as the module docstring states."""
    if len(argv) != 3:
        print('usage: python3 -I tests/keybox/keybox_code.py STOCK OURS', file=sys.stderr)
        return 2
    try:
        return 1 if compare(Elf(argv[1]), Elf(argv[2])) else 0
    except (OSError, BadInput) as e:
        print(f'keybox_code: {e}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
