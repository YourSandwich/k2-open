"""The constants of cfs0/cfs6 C functions against stock's: each image data row ours defines byte for byte, and each
constant a compared function loads (literal words, movw/movt pairs) among those stock's function loads, pointers by
tests/firmware/rfd0_compare.py's rules; the pointers only stock's function loads are listed. Each RAM data row ours defines
against stock's RAM at start, which its region table unpacks and zeroes, and that RAM against an emulator's dump of
stock's own __scatterload (--ram-dump); no rows after -- compares the data rows alone. Exit 0 equal, 1 not, 2 bad input.
"""
import re
import struct
import sys
from pathlib import Path
from typing import NamedTuple

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tests.firmware import rfd0_compare as rfd0

USAGE = ("usage: const_check.py <image> <base> <rows.tsv> [--pins <pins.tsv>]... [--ram-dump <dump>] <object>... -- "
         "[<row>...]")
R_ARM_THM_MOVW_ABS_NC, R_ARM_THM_MOVT_ABS, R_ARM_THM_JUMP24 = 47, 48, 30
SECTION_OF = {"RW": ".data", "ZI": ".bss"}


class Event(NamedTuple):
    """An instruction at offset at: lit, a literal load of b bytes at address a; adr, the address a; movw or movt,
    register a set to the immediate b; bl, a call to a; imm, the value a a mov.w, mvn or vmov immediate makes; addimm,
    register a set to an index plus b, an add.w immediate over 16 bits."""
    kind: str
    at: int
    a: int
    b: int


def align4(pc):
    return (pc + 4) & ~3


def thumb_expand(imm12):
    """ThumbExpandImm (ARMv7-M ARM A5.3.2): a modified immediate's 32-bit value."""
    imm8 = imm12 & 0xFF
    if imm12 >> 10 == 0:
        return (imm8, imm8 * 0x00010001, imm8 * 0x01000100, imm8 * 0x01010101)[imm12 >> 8 & 3]
    value, rot = 0x80 | imm12 & 0x7F, imm12 >> 7
    return (value >> rot | value << (32 - rot)) & 0xFFFFFFFF


def vfp_expand(imm8, double):
    """VFPExpandImm (A6.4.1): a vmov immediate's bits, a double's as its two words, high word first."""
    a, b, rest = imm8 >> 7, imm8 >> 6 & 1, imm8 & 0x3F
    if not double:
        return (a << 31 | (b ^ 1) << 30 | (0x1F if b else 0) << 25 | rest << 19,)
    return (a << 31 | (b ^ 1) << 30 | (0xFF if b else 0) << 22 | rest << 16, 0)


def decode(code, start, end, pc0, skip=()):
    """The events of the Thumb code in code[start:end], code[0] at address pc0; halfwords inside a skip span (start,
    end) of addresses are data."""
    at = start
    while at + 2 <= end:
        span = next((s for s in skip if s[0] <= at + pc0 < s[1]), None)
        if span:
            at = span[1] - pc0
            continue
        hw, = struct.unpack_from("<H", code, at)
        pc = at + pc0
        if hw & 0xF800 not in (0xE800, 0xF000, 0xF800):
            if hw & 0xF800 == 0x4800:
                yield Event("lit", at, align4(pc) + (hw & 0xFF) * 4, 4)
            elif hw & 0xF800 == 0xA000:
                yield Event("adr", at, align4(pc) + (hw & 0xFF) * 4, 0)
            at += 2
            continue
        if at + 4 > end:
            return
        hw2, = struct.unpack_from("<H", code, at + 2)
        up = 1 if hw & 0x80 else -1
        imm12 = (hw >> 10 & 1) << 11 | (hw2 >> 12 & 7) << 8 | hw2 & 0xFF
        if rfd0.is_bl(code[at:at + 4]):
            yield Event("bl", at, rfd0.bl_target(code[at:at + 4], pc) | 1, 0)
        elif hw & 0xFF7F == 0xF85F:
            yield Event("lit", at, align4(pc) + up * (hw2 & 0xFFF), 4)
        elif hw & 0xFF7F == 0xE95F:
            yield Event("lit", at, align4(pc) + up * (hw2 & 0xFF) * 4, 8)
        elif hw & 0xFF3F == 0xED1F and hw2 & 0x0E00 == 0x0A00:
            yield Event("lit", at, align4(pc) + up * (hw2 & 0xFF) * 4, 8 if hw2 & 0x0100 else 4)
        elif hw & 0xFBFF in (0xF20F, 0xF2AF) and not hw2 & 0x8000:
            yield Event("adr", at, align4(pc) + (imm12 if hw & 0xFBFF == 0xF20F else -imm12), 0)
        elif hw & 0xFBF0 in (0xF240, 0xF2C0) and not hw2 & 0x8000:
            kind = "movw" if hw & 0xFBF0 == 0xF240 else "movt"
            yield Event(kind, at, hw2 >> 8 & 0xF, (hw & 0xF) << 12 | imm12)
        elif hw & 0xFBEF in (0xF04F, 0xF06F) and not hw2 & 0x8000:
            value = thumb_expand(imm12)
            yield Event("imm", at, value if hw & 0xFBEF == 0xF04F else ~value & 0xFFFFFFFF, 0)
        elif hw & 0xFFB0 == 0xEEB0 and hw2 & 0x0EF0 == 0x0A00:
            for word in vfp_expand((hw & 0xF) << 4 | hw2 & 0xF, bool(hw2 & 0x0100)):
                yield Event("imm", at, word, 0)
        elif hw & 0xFBE0 == 0xF100 and not hw2 & 0x8000 and hw & 0xF != 15 and thumb_expand(imm12) > 0xFFFF:
            yield Event("addimm", at, hw2 >> 8 & 0xF, thumb_expand(imm12))
        at += 4


def function_events(image, base, lo, hi):
    """The events of stock's code in image[lo:hi] and its literal slots: a second sweep skips the slots the first
    found, so pool words are not code."""
    slots = sorted({(e.a, e.a + e.b) for e in decode(image, lo, hi, base) if e.kind == "lit"})
    return list(decode(image, lo, hi, base, slots)), slots


def stock_constants(image, base, addr, size):
    """What stock's function loads (literal words, movw/movt pairs, adr targets), and apart from it what it calls or
    encodes as an immediate."""
    lo, hi = addr - base, addr - base + size
    if not 0 <= lo < hi <= len(image):
        raise rfd0.InputError(f"{addr:#x} + {size:#x} is outside the image")
    events, _ = function_events(image, base, lo, hi)
    movt_of = movt_pairs(image, events)
    loaded, other = set(), set()
    for e in events:
        if e.kind == "lit" and 0 <= e.a - base <= len(image) - e.b:
            loaded.update(struct.unpack_from(f"<{e.b // 4}I", image, e.a - base))
        elif e.kind == "adr":
            loaded.add(e.a)
        elif e.kind == "movw":
            other.add(e.b)
            if e.at in movt_of:
                loaded.add(movt_of[e.at].b << 16 | e.b)
        elif e.kind in ("bl", "imm"):
            other.add(e.a)
    return loaded, other


M32 = 0xFFFFFFFF
WALK = 4096


def insn(code, at):
    """(length, first halfword, second halfword or -1) of the Thumb instruction at at; length 0 past the code."""
    if at + 2 > len(code):
        return 0, 0, -1
    hw, = struct.unpack_from("<H", code, at)
    if hw & 0xF800 not in (0xE800, 0xF000, 0xF800):
        return 2, hw, -1
    return (4, hw, struct.unpack_from("<H", code, at + 2)[0]) if at + 4 <= len(code) else (0, 0, -1)


def step(hw, hw2):
    """One instruction as the trace sees it: its memory accesses (base, offset), an immediate add (rd, rn, k) or None,
    and its flow: '' on, 'call' or 'stop'. A register offset counts as offset 0."""
    if hw2 < 0:
        rn, imm5, rt = hw >> 3 & 7, hw >> 6 & 0x1F, hw & 7
        scale = {0x0C: 4, 0x0D: 4, 0x0E: 1, 0x0F: 1, 0x10: 2, 0x11: 2}.get(hw >> 11)
        if scale:
            return [(rn, imm5 * scale)], None, ""
        if hw & 0xF000 == 0x5000:
            return [(rn, 0)], None, ""
        if hw & 0xFC00 == 0x1C00:
            k = hw >> 6 & 7
            return [], (rt, rn, -k if hw & 0x0200 else k), ""
        if hw & 0xF000 == 0x3000:
            k = hw & 0xFF
            return [], (hw >> 8 & 7, hw >> 8 & 7, -k if hw & 0x0800 else k), ""
        if hw & 0xFF00 == 0x4600:
            return [], ((hw & 7) | (hw >> 4 & 8), hw >> 3 & 0xF, 0), ""
        if hw & 0xFF80 == 0x4780:
            return [], None, "call"
        stop = hw & 0xF800 == 0xE000 or hw & 0xFF80 == 0x4700 or hw & 0xFF00 == 0xBD00
        return [], None, "stop" if stop else ""
    if hw & 0xF800 == 0xF000 and hw2 & 0x8000:
        return [], None, "call" if hw2 & 0xD000 == 0xD000 else "stop" if hw2 & 0xD000 == 0x9000 else ""
    rn = hw & 0xF
    if rn != 15 and hw & 0xFE80 == 0xF880:
        return [(rn, hw2 & 0xFFF)], None, ""
    if rn != 15 and hw & 0xFE80 == 0xF800 and hw2 & 0x0800:
        off = (hw2 & 0xFF) * (1 if hw2 & 0x0200 else -1) if hw2 & 0x0400 else 0
        return [(rn, off)], None, ""
    if rn != 15 and hw & 0xFE80 == 0xF800 and not hw2 & 0x0FC0:
        return [(rn, 0)], None, ""
    if rn != 15 and hw & 0xFE40 == 0xE840:
        off = (hw2 & 0xFF) * 4 * (1 if hw & 0x0080 else -1) if hw & 0x0100 else 0
        return [(rn, off), (rn, off + 4)], None, ""
    if rn != 15 and hw & 0xFF20 == 0xED00:
        return [(rn, (hw2 & 0xFF) * 4 * (1 if hw & 0x0080 else -1))], None, ""
    imm12 = (hw >> 10 & 1) << 11 | (hw2 >> 12 & 7) << 8 | hw2 & 0xFF
    if rn != 15 and hw & 0xFBF0 in (0xF200, 0xF2A0):
        return [], (hw2 >> 8 & 0xF, rn, imm12 if hw & 0xFBF0 == 0xF200 else -imm12), ""
    if rn != 15 and hw & 0xFBE0 in (0xF100, 0xF1A0) and hw2 >> 8 & 0xF != 15:
        k = thumb_expand(imm12)
        return [], (hw2 >> 8 & 0xF, rn, k if hw & 0xFBE0 == 0xF100 else -k), ""
    return [], None, ""


def no_write(_hw, _hw2):
    return ()


def low3(hw, _hw2):
    return (hw & 7,)


def high3(hw, _hw2):
    return (hw >> 8 & 7,)


def load_low3(hw, _hw2):
    return (hw & 7,) if hw & 0x0800 else ()


def load_high3(hw, _hw2):
    return (hw >> 8 & 7,) if hw & 0x0800 else ()


def reg_load(hw, _hw2):
    return (hw & 7,) if hw >> 9 & 7 >= 3 else ()


def high_reg(hw, _hw2):
    return ((hw & 7) | (hw >> 4 & 8),)


def sp_only(_hw, _hw2):
    return (13,)


def lr_only(_hw, _hw2):
    return (14,)


def reg_list(bits, n):
    return tuple(r for r in range(n) if bits >> r & 1)


def pop16(hw, _hw2):
    return reg_list(hw, 8) + (13,)


def stm16(hw, _hw2):
    return (hw >> 8 & 7,)


def ldm16(hw, _hw2):
    return reg_list(hw, 8) + (hw >> 8 & 7,)


def rd32(_hw, hw2):
    return (hw2 >> 8 & 0xF,)


def rd32_or_test(_hw, hw2):
    """rd 15 is a flags-only test: tst, teq, cmn, cmp."""
    return () if hw2 >> 8 & 0xF == 15 else (hw2 >> 8 & 0xF,)


def rt32(_hw, hw2):
    return (hw2 >> 12,)


def rd_pair32(_hw, hw2):
    """A long multiply's two results; sdiv and udiv have one, their other field 15."""
    return tuple(r for r in (hw2 >> 12, hw2 >> 8 & 0xF) if r != 15)


def single(hw, hw2):
    """A 32-bit ldr or str: a load's rt, and rn when the imm8 form writes back (W)."""
    back = (hw & 0xF,) if not hw & 0x0080 and hw2 & 0x0900 == 0x0900 else ()
    return ((hw2 >> 12,) if hw & 0x0010 else ()) + back


def multiple(hw, hw2):
    """ldm or stm (pop.w, push.w): a load's list, and rn on writeback; None for the encodings ARMv7-M lacks."""
    if hw & 0x0180 not in (0x0080, 0x0100):
        return None
    return (reg_list(hw2, 16) if hw & 0x0010 else ()) + ((hw & 0xF,) if hw & 0x0020 else ())


def dual(hw, hw2):
    """ldrd or strd: a load's two registers, and rn on writeback; None for the exclusives and tbb/tbh beside them."""
    if not hw & 0x0120:
        return None
    return ((hw2 >> 12, hw2 >> 8 & 0xF) if hw & 0x0010 else ()) + ((hw & 0xF,) if hw & 0x0020 else ())


def base_back(hw, _hw2):
    """vldm or vstm (vpush, vpop): rn on writeback."""
    return (hw & 0xF,) if hw & 0x0020 else ()


def core_pair(hw, hw2):
    """vmov between two core registers and d or two s: the pair, when it goes to the core."""
    return (hw2 >> 12, hw & 0xF) if hw & 0x0010 else ()


WRITES16 = (
    ("tst", 0xFFC0, 0x4200, no_write),
    ("cmp/cmn reg", 0xFF80, 0x4280, no_write),
    ("alu", 0xFC00, 0x4000, low3),
    ("cmp high", 0xFF00, 0x4500, no_write),
    ("add/mov high", 0xFD00, 0x4400, high_reg),
    ("blx reg", 0xFF80, 0x4780, lr_only),
    ("cmp imm", 0xF800, 0x2800, no_write),
    ("shift/add/sub", 0xE000, 0x0000, low3),
    ("mov/add/sub imm", 0xE000, 0x2000, high3),
    ("ldr literal", 0xF800, 0x4800, high3),
    ("ldr/str reg", 0xF000, 0x5000, reg_load),
    ("ldr/str imm", 0xE000, 0x6000, load_low3),
    ("ldrh/strh imm", 0xF000, 0x8000, load_low3),
    ("ldr/str sp", 0xF000, 0x9000, load_high3),
    ("adr/add sp", 0xF000, 0xA000, high3),
    ("add/sub sp", 0xFF00, 0xB000, sp_only),
    ("cbz/cbnz", 0xF500, 0xB100, no_write),
    ("extend", 0xFF00, 0xB200, low3),
    ("push", 0xFE00, 0xB400, sp_only),
    ("cps", 0xFFE8, 0xB660, no_write),
    ("rev", 0xFF00, 0xBA00, low3),
    ("pop", 0xFE00, 0xBC00, pop16),
    ("bkpt", 0xFF00, 0xBE00, no_write),
    ("it/hint", 0xFF00, 0xBF00, no_write),
    ("stm", 0xF800, 0xC000, stm16),
    ("ldm", 0xF800, 0xC800, ldm16),
    ("b cond/svc", 0xF000, 0xD000, no_write),
)
WRITES32 = (
    ("bl", 0xF800, 0xF000, 0xD000, 0xD000, lr_only),
    ("mrs", 0xFFF0, 0xF3E0, 0xD000, 0x8000, rd32),
    ("branch/hint/barrier", 0xF800, 0xF000, 0x8000, 0x8000, no_write),
    ("data-processing imm", 0xFA00, 0xF000, 0x8000, 0x0000, rd32_or_test),
    ("plain binary imm", 0xFA00, 0xF200, 0x8000, 0x0000, rd32),
    ("data-processing reg", 0xFE00, 0xEA00, 0x0000, 0x0000, rd32_or_test),
    ("shift/extend/misc reg", 0xFF00, 0xFA00, 0x0000, 0x0000, rd32),
    ("mul", 0xFF80, 0xFB00, 0x0000, 0x0000, rd32),
    ("long mul/div", 0xFF80, 0xFB80, 0x0000, 0x0000, rd_pair32),
    ("ldr/str", 0xFE00, 0xF800, 0x0000, 0x0000, single),
    ("ldm/stm", 0xFE40, 0xE800, 0x0000, 0x0000, multiple),
    ("ldrd/strd", 0xFE40, 0xE840, 0x0000, 0x0000, dual),
    ("vldr/vstr", 0xFF20, 0xED00, 0x0E00, 0x0A00, no_write),
    ("vldm/vstm down", 0xFFA0, 0xED20, 0x0E00, 0x0A00, base_back),
    ("vldm/vstm up", 0xFF80, 0xEC80, 0x0E00, 0x0A00, base_back),
    ("vmov core pair", 0xFFE0, 0xEC40, 0x0E00, 0x0A00, core_pair),
    ("vfp data-processing", 0xFF00, 0xEE00, 0x0E10, 0x0A00, no_write),
    ("vmov/vmrs to core", 0xFF10, 0xEE10, 0x0E10, 0x0A10, rt32),
    ("vmov/vmsr from core", 0xFF10, 0xEE00, 0x0E10, 0x0A10, no_write),
)


def writes(hw, hw2):
    """The core registers an instruction writes, by the first row of WRITES16 or WRITES32 it matches (ARMv7-M ARM
    A5.2, A5.3); None, which ends every track, for an instruction outside them or an encoding its row does not know."""
    if hw2 < 0:
        fn = next((r[3] for r in WRITES16 if hw & r[1] == r[2]), None)
    else:
        fn = next((r[5] for r in WRITES32 if hw & r[1] == r[2] and hw2 & r[3] == r[4]), None)
    return fn(hw, hw2) if fn else None


def branch_target(hw, hw2, at):
    """The offset a b, b.w, b<cond>, b<cond>.w, cbz or cbnz at offset at branches to; None for any other."""
    if hw2 < 0:
        if hw & 0xF000 == 0xD000 and hw >> 8 & 0xF < 0xE:
            return at + 4 + ((hw & 0xFF) ^ 0x80) * 2 - 0x100
        if hw & 0xF800 == 0xE000:
            return at + 4 + ((hw & 0x7FF) ^ 0x400) * 2 - 0x800
        return at + 4 + ((hw >> 9 & 1) << 6 | (hw >> 3 & 0x1F) << 1) if hw & 0xF500 == 0xB100 else None
    if hw & 0xF800 != 0xF000 or hw2 & 0xC000 != 0x8000:
        return None
    s, j1, j2 = hw >> 10 & 1, hw2 >> 13 & 1, hw2 >> 11 & 1
    if hw2 & 0x1000:
        imm = s << 24 | (1 - (j1 ^ s)) << 23 | (1 - (j2 ^ s)) << 22 | (hw & 0x3FF) << 12 | (hw2 & 0x7FF) << 1
        return at + 4 + imm - (s << 25)
    if hw >> 6 & 0xF >= 0xE:
        return None
    return at + 4 + (s << 20 | j2 << 19 | j1 << 18 | (hw & 0x3F) << 12 | (hw2 & 0x7FF) << 1) - (s << 21)


def table_targets(code, at):
    """The offsets a tbb or tbh [pc, rm] at offset at branches to, as many as the compare before it lets through (cmp
    rm, #n; bcs or bhi past the table); none for any other instruction and without that compare."""
    n, hw, hw2 = insn(code, at)
    if n != 4 or hw != 0xE8DF or hw2 & 0xFFE0 != 0xF000 or at < 4:
        return []
    size = 2 if hw2 & 0x10 else 1
    skip, compare = (struct.unpack_from("<H", code, at - back)[0] for back in (2, 4))
    if compare & 0xFF00 != 0x2800 | (hw2 & 0xF) << 8 or skip & 0xFF00 not in (0xD200, 0xD800):
        return []
    count = (compare & 0xFF) + (skip & 0xFF00 == 0xD800)
    table = code[at + 4:at + 4 + count * size]
    if len(table) < count * size:
        return []
    return [at + 4 + 2 * e for e in struct.unpack(f"<{count}{'BH'[size - 1]}", table)]


def it_len(hw, hw2):
    """How many instructions the IT at hw makes conditional; 0 for any other instruction."""
    mask = hw & 0xF if hw2 < 0 and hw & 0xFF00 == 0xBF00 else 0
    return 5 - (mask & -mask).bit_length() if mask else 0


def reg_index(hw, hw2):
    """(rn, rm, shift) of a load or store through a register offset ('[rn, rm, lsl #s]'); None for any other."""
    if hw2 < 0:
        return (hw >> 3 & 7, hw >> 6 & 7, 0) if hw & 0xF000 == 0x5000 else None
    return (hw & 0xF, hw2 & 0xF, hw2 >> 4 & 3) if hw & 0xFE80 == 0xF800 and not hw2 & 0x0FC0 else None


def stored(hw, hw2):
    """The core registers a store writes to memory: str, strh, strb (16 and 32 bit), strd, stm and push."""
    if hw2 < 0:
        if hw & 0xF800 in (0x6000, 0x7000, 0x8000) or (hw & 0xF000 == 0x5000 and hw >> 9 & 7 < 3):
            return (hw & 7,)
        if hw & 0xF800 == 0x9000:
            return (hw >> 8 & 7,)
        return reg_list(hw, 8) if hw & 0xFE00 == 0xB400 or hw & 0xF800 == 0xC000 else ()
    if hw & 0xFE10 == 0xF800 and hw & 0x0060 != 0x0060:
        return (hw2 >> 12,)
    if hw & 0xFE50 == 0xE840 and hw & 0x0120:
        return (hw2 >> 12, hw2 >> 8 & 0xF)
    return reg_list(hw2, 16) if hw & 0xFE50 == 0xE800 and hw & 0x0180 in (0x0080, 0x0100) else ()


def fold(hw, hw2, regs):
    """K: the register a constant move, an rsb from a constant or a register add sets, and what it then holds, ('b',
    offset from the base) or ('c', a constant); None when its operands are not a base and a constant, or constants."""
    imm12 = (hw >> 10 & 1) << 11 | (hw2 >> 12 & 7) << 8 | hw2 & 0xFF if hw2 >= 0 else 0
    if hw2 < 0 and hw & 0xF800 == 0x2000:
        return hw >> 8 & 7, ("c", hw & 0xFF)
    if hw2 >= 0 and hw & 0xFBEF == 0xF04F and not hw2 & 0x8000:
        return hw2 >> 8 & 0xF, ("c", thumb_expand(imm12))
    if hw2 >= 0 and hw & 0xFBE0 == 0xF1C0 and not hw2 & 0x8000:
        a = regs.get(hw & 0xF)
        return (hw2 >> 8 & 0xF, ("c", (thumb_expand(imm12) - a[1]) & M32)) if a and a[0] == "c" else None
    if hw2 < 0 and hw & 0xFFC0 == 0x4240:
        a = regs.get(hw >> 3 & 7)
        return (hw & 7, ("c", -a[1] & M32)) if a and a[0] == "c" else None
    if hw2 < 0 and hw & 0xFE00 == 0x1800:
        rd, rn, rm, s = hw & 7, hw >> 3 & 7, hw >> 6 & 7, 0
    elif hw2 < 0 and hw & 0xFF00 == 0x4400:
        rd = rn = (hw & 7) | (hw >> 4 & 8)
        rm, s = hw >> 3 & 0xF, 0
    elif hw2 >= 0 and hw & 0xFFE0 == 0xEB00 and not hw2 & 0x8030 and hw2 >> 8 & 0xF != 15:
        rd, rn, rm, s = hw2 >> 8 & 0xF, hw & 0xF, hw2 & 0xF, (hw2 >> 12 & 7) << 2 | (hw2 >> 6 & 3)
    else:
        return None
    a, b = regs.get(rn), regs.get(rm)
    if a and b and a[0] == "b" and b[0] == "c":
        return rd, ("b", a[1] + (b[1] << s))
    if a and b and a[0] == "c" and b[0] == "b" and not s:
        return rd, ("b", b[1] + a[1])
    if a and b and a[0] == b[0] == "c":
        return rd, ("c", (a[1] + (b[1] << s)) & M32)
    return None


def meet(kept, pc, regs):
    """The registers to walk on from pc: those regs shares with what earlier paths brought there (kept, updated);
    None when that adds nothing."""
    if pc in kept:
        agreed = {r: x for r, x in regs.items() if kept[pc].get(r) == x}
        if agreed == kept[pc]:
            return None
        regs = agreed
    kept[pc] = dict(regs)
    return regs


def advance(regs, hw, hw2, add, flow, written, it):
    """One instruction on the tracked registers: what it writes dropped, what it moves, adds or folds set (none inside
    an IT block), r0-r3 and r12 dropped at a call; the register it set and its value, or None."""
    if add and add[1] in regs and not it:
        kind, k = regs[add[1]]
        moved = add[0], (kind, k + add[2] if kind == "b" else (k + add[2]) & M32)
    else:
        moved = None if it else fold(hw, hw2, regs)
    for r in written:
        regs.pop(r, None)
    if moved:
        regs[moved[0]] = moved[1]
    if flow == "call":
        for r in (0, 1, 2, 3, 12):
            regs.pop(r, None)
    return moved


def consts_at(code, start, end, data=()):
    """K from the function's entry: per offset, the constants every path walked to it agrees on, and the offset the
    WALK budget ended at or None. A path's constants are real on that path, so a seed from here claims nothing false."""
    todo, kept, steps, cut = [(start, {})], {}, 0, None
    while todo and cut is None:
        pc, regs = todo.pop()
        it = 0
        while (regs := meet(kept, pc, regs)) is not None:
            n, hw, hw2 = insn(code, pc)
            if not n or not start <= pc <= end - n or any(s <= pc < t for s, t in data):
                break
            if steps == WALK:
                cut = pc
                break
            steps += 1
            _, add, flow = step(hw, hw2)
            target = branch_target(hw, hw2, pc)
            todo += [(to, dict(regs)) for to in table_targets(code, pc)]
            written = () if target is not None else writes(hw, hw2)
            if written is None or 15 in written:
                break
            advance(regs, hw, hw2, add, flow, written, it)
            if target is not None and start <= target < end:
                todo.append((target, dict(regs)))
            if flow == "stop" and not it:
                break
            it = it_len(hw, hw2) or max(it - 1, 0)
            pc += n
    return {p: {r: c for r, (kind, c) in x.items() if kind == "c"} for p, x in kept.items()}, cut


def trace(code, at, end, reg, start=0, data=(), calls=(), returns=False, known=None):
    """From the instruction after at, along each branch inside [start, end) outside the data spans: the offsets reg's
    value is accessed at and the values it is moved or added to (R-a's forms), the offset the WALK budget ended at or
    None, and the offsets used as objects (E; r0 at a return only when returns); known seeds K's constants."""
    n, _, _ = insn(code, at)
    seed = {r: ("c", c) for r, c in (known or {}).items() if r != reg} | {reg: ("b", 0)}
    todo, kept, offs, vals, used, steps = [(at + n, seed)], {}, set(), {0}, set(), 0
    while todo:
        pc, regs = todo.pop(0)  # the first round of a loop with all its branches before the second
        it = 0
        while any(kind == "b" for kind, _ in regs.values()) and (regs := meet(kept, pc, regs)) is not None:
            n, hw, hw2 = insn(code, pc)
            if not n or not start <= pc <= end - n or any(s <= pc < t for s, t in data):
                break
            if steps == WALK:
                return offs, vals, pc, used
            steps += 1
            base = {r: k for r, (kind, k) in regs.items() if kind == "b"}
            accesses, add, flow = step(hw, hw2)
            target = branch_target(hw, hw2, pc)
            outside = pc in calls or (target is not None and not start <= target < end)
            todo += [(to, dict(regs)) for to in table_targets(code, pc)]
            written = () if target is not None else writes(hw, hw2)
            offs.update(base[rn] + off for rn, off in accesses if rn in base)
            index = reg_index(hw, hw2)
            if index is None:
                used.update(base[rn] + off for rn, off in accesses if rn in base)
            else:
                a, b = regs.get(index[0]), regs.get(index[1])
                if a and b and a[0] == "b" and b[0] == "c":
                    used.add(a[1] + (b[1] << index[2]))
                elif a and b and a[0] == "c" and b[0] == "b" and not index[2]:
                    used.add(b[1] + a[1])
            used.update(base[r] for r in stored(hw, hw2) if r in base)
            ret = hw2 < 0 and (hw & 0xFF87 == 0x4700 or hw & 0xFF00 == 0xBD00) or bool(written) and 15 in written
            if flow == "call" or outside:
                used.update(base[r] for r in (0, 1, 2, 3) if r in base)
            elif ret and returns and 0 in base:
                used.add(base[0])
            if written is None or 15 in written:
                break
            moved = advance(regs, hw, hw2, add, flow, written, it)
            if moved and moved[1][0] == "b":
                vals.add(moved[1][1])
            if target is not None and not outside and regs:
                todo.append((target, dict(regs)))
            if flow == "stop" and not it:
                break
            it = it_len(hw, hw2) or max(it - 1, 0)
            pc += n
    return offs, vals, None, used


def addressed_set(loaded, claims):
    """What stock's function addresses as objects: the words it loads and each address its walks use (E)."""
    return set(loaded) | set(claims)


def followed(v, used, addressed):
    """(object, ours' offset j, whether stock addresses it) for each object ours uses from v at an offset j other
    than 0, sorted by object."""
    return sorted(((v + j) & M32, j, (v + j) & M32 in addressed) for j in dict.fromkeys(used) if j)


def movt_pairs(code, events):
    """movw offset -> the movt event it pairs with: the next movt of its register, when no instruction between writes
    that register, calls or leaves unconditionally (a conditional branch keeps the pair: its fall-through path is
    straight); one writes() does not know counts as a write."""
    last, pairs = {}, {}
    for e in events:
        if e.kind == "movw":
            last[e.a] = e
        elif e.kind == "movt" and e.a in last:
            movw = last.pop(e.a)
            at = movw.at + 4
            while at < e.at:
                n, hw, hw2 = insn(code, at)
                written, flow = writes(hw, hw2), step(hw, hw2)[2]
                if not n or written is None or e.a in written or flow:
                    break
                at += n
            else:
                pairs[movw.at] = e
    return pairs


def literal_reg(code, at):
    """The core register a literal load at at writes; -1 for a VLDR."""
    n, hw, hw2 = insn(code, at)
    if n == 2:
        return hw >> 8 & 7
    return -1 if hw & 0xFF3F == 0xED1F else hw2 >> 12


def stock_masks(image, base, lo, hi, slots):
    """mask -> (shift, s, address) for each mask image[lo:hi] forms by 16-bit lsls/lsrs #s: lsls then lsrs by s gives
    M32 >> s, lsrs then lsls M32 << s, s also a sum of same-direction shifts in a row. A write ends its register's
    chain; a call, a branch away or an instruction writes() does not know ends every chain."""
    chains, masks, at = {}, {}, lo
    while at < hi:
        span = next((s for s in slots if s[0] <= at + base < s[1]), None)
        if span:
            at = span[1] - base
            continue
        n, hw, hw2 = insn(image, at)
        if not n or at + n > hi:
            break
        written = writes(hw, hw2)
        if hw2 < 0 and hw & 0xF000 == 0 and hw >> 6 & 0x1F:
            left, s, prior = not hw & 0x0800, hw >> 6 & 0x1F, chains.get(hw >> 3 & 7)
            if prior and prior[0] != left and s in prior[1]:
                masks.setdefault(M32 << s & M32 if left else M32 >> s, ("lsls" if left else "lsrs", s, base + at))
            same = {t + s for t in prior[1] if t + s < 32} if prior and prior[0] == left else set()
            chains[hw & 7] = (left, {s} | same)
        elif written is None or step(hw, hw2)[2]:
            chains.clear()
        else:
            for r in written:
                chains.pop(r, None)
        at += n
    return masks


def stock_forms(image, base, addr, size, walks=None, claims=None, returns=False, ends=None):
    """Value -> (rule cited, source) for each value stock's function forms through the trace from a literal, mov.w, mvn
    or movw immediate, movw/movt pair or add.w over 16 bits onto an index, and each stock_masks mask; walks gets (load,
    word, used offsets, budget end, formed offsets), claims used address -> source, ends the constants pass's end."""
    lo, hi = addr - base, addr - base + size
    events, slots = function_events(image, base, lo, hi)
    movt_of = movt_pairs(image, events)
    data = [(s - base, t - base) for s, t in slots]
    entry, cut = consts_at(image, lo, hi, data)
    if cut is not None and ends is not None:
        ends.append(f"{base + cut:#010x} (constants)")
    forms = {}
    for e in events:
        start = e.at
        if e.kind == "lit" and 0 <= e.a - base <= len(image) - 4:
            reg, q, rule = literal_reg(image, e.at), struct.unpack_from("<I", image, e.a - base)[0], "R-a"
        elif e.kind == "imm" and struct.unpack_from("<H", image, e.at)[0] & 0xFBEF in (0xF04F, 0xF06F):
            reg, q, rule = struct.unpack_from("<H", image, e.at + 2)[0] >> 8 & 0xF, e.a, "R-a"
        elif e.kind == "movw" and e.at in movt_of:
            reg, q, rule, start = e.a, movt_of[e.at].b << 16 | e.b, "R-a", movt_of[e.at].at
        elif e.kind == "movw":
            reg, q, rule = e.a, e.b, "R-a"
        elif e.kind == "addimm":
            reg, q, rule = e.a, e.b, "R-addimm"
        else:
            continue
        if reg < 0:
            continue
        offs, vals, stop, used = trace(image, start, hi, reg, lo, data, (), returns, entry.get(start))
        for k in sorted(offs | vals):
            forms.setdefault((q + k) & M32, (rule, q))
        if claims is not None:
            for k in sorted(used):
                claims.setdefault((q + k) & M32, q)
        if walks is not None and e.kind == "lit":
            walks.append((base + e.at, q, sorted(k for k in used if k), None if stop is None else base + stop,
                          sorted(k for k in offs | vals if k)))
    for mask, (shift, s, where) in stock_masks(image, base, lo, hi, slots).items():
        forms.setdefault(mask, (f"R-mask ({shift} #{s} at {where:#010x})", mask))
    return forms


def branch_run(code, at, end):
    """The bytes of the run of 32-bit b.w (T4) at code[at:end], up to the first other instruction."""
    stop = at
    while stop + 4 <= end:
        hw, hw2 = struct.unpack_from("<2H", code, stop)
        if hw & 0xF800 != 0xF000 or hw2 & 0xD000 != 0x9000:
            break
        stop += 4
    return code[at:stop]


def stock_tables(image, base, addr, size):
    """Each adr target of stock's function that starts a run of b.w inside it (a switch's branch table) -> the run."""
    lo = addr - base
    events, _ = function_events(image, base, lo, lo + size)
    runs = {e.a: branch_run(image, e.a - base, lo + size) for e in events if e.kind == "adr" and e.a - base >= lo}
    return {a: run for a, run in runs.items() if run}


def pair_table(body, target, tables):
    """(stock's table address, None) when the b.w run at ours' adr target is, byte for byte, one stock_tables found;
    else (None, why). A target before the section is no table."""
    run = branch_run(body, target, len(body)) if target >= 0 else b""
    found = next((a for a, theirs in sorted(tables.items()) if run and theirs == run), None)
    if found is not None:
        return found, None
    why = f"takes the address +{target:#x} in its own section (adr), "
    if not run:
        return None, why + "which this check cannot pair"
    return None, why + f"a {len(run) // 4}-entry branch table stock's function has at no adr"


class Check:
    def __init__(self, image, base, rows, objects, named, pins, returning=frozenset()):
        self.image, self.base, self.rows, self.objects, self.named = image, base, rows, objects, named
        self.returning = returning
        defined = {}
        for obj in objects:
            for sym in obj.symbols:
                if sym.local or sym.kind not in (rfd0.STT_OBJECT, rfd0.STT_FUNC):
                    continue
                if 0 < sym.shndx < len(obj.sections) and (sym.name not in defined or defined[sym.name][1].weak):
                    defined[sym.name] = (obj, sym)
        self.defined = defined
        self.cmp = rfd0.Comparer(image, [(n, a) for n, (a, _, _) in rows.items()], pins, defined)
        self.data_diff, self.ram_diff = {}, {}

    def in_image(self, v):
        return 0 <= v - self.base < len(self.image)

    def address_like(self, v):
        """An address an object may sit at: the image, ARMv7-M's SRAM and peripheral regions (0x20000000-0x5fffffff)
        or its system region (from 0xe0000000); a plain constant such as a loop count is none."""
        return self.in_image(v) or 0x20000000 <= v < 0x60000000 or v >= 0xE0000000

    def data_rows(self):
        """Each image data row ours defines, by rfd0_compare.py's match_data: (name, problem or None)."""
        constants = rfd0.constants_of(self.objects)
        for name, (addr, size, args) in sorted(self.rows.items()):
            if args != "data" or not self.in_image(addr):
                continue
            if name in self.defined and self.defined[name][1].kind == rfd0.STT_OBJECT:
                obj, sym = self.defined[name]
                k, start, length = sym.shndx, sym.value, sym.size
            elif name in constants:
                obj, k = constants[name]
                start, length = 0, len(obj.sections[k].body)
            else:
                continue
            try:
                if length != size:
                    raise rfd0.Mismatch(f"{length:#x} bytes, stock {size:#x}")
                self.cmp.match_data(obj, k, start, start + size, addr, name, 0)
                yield name, None
            except rfd0.Mismatch as e:
                self.data_diff[name] = str(e)
                yield name, str(e)

    def ram_defined(self):
        """Each RAM data row (outside the image) ours defines as an object: (name, address, size, object, symbol)."""
        for name, (addr, size, args) in sorted(self.rows.items()):
            if args == "data" and not self.in_image(addr) and name in self.defined:
                obj, sym = self.defined[name]
                if sym.kind == rfd0.STT_OBJECT:
                    yield name, addr, size, obj, sym

    def ram_rows(self, regions):
        """A line per RAM data row ours defines: equal, DIFF, or not judged when a relocated word reaches a target no
        row or pin names (appended to a DIFF); the rows not equal go to ram_diff."""
        lines = []
        for name, addr, size, obj, sym in self.ram_defined():
            sec, relocs = obj.sections[sym.shndx], self.ram_relocs(name, obj, sym)
            nobits = sec.type == rfd0.SHT_NOBITS
            body = bytes(sym.size) if nobits else sec.body[sym.value:sym.value + sym.size]
            region, stock = ram_stock(addr, size, regions)
            walk = relocs and region is not None and len(body) == size
            words, reached = self.ram_words(name, obj, relocs, stock) if walk else ({}, None)
            why = ram_verdict(addr, size, "ZI" if nobits else "RW", body, regions, words)
            parts = [f"DIFF {why}"] if why else []
            if reached:
                parts.append(f"not judged: +{reached[0]:#x} reaches {reached[1]}, which no row or pin names")
            verdict = "; ".join(parts) or "equal"
            if parts:
                self.ram_diff[name] = verdict
            lines.append(f"RAM data {name}: {verdict}")
        return lines

    @staticmethod
    def ram_relocs(row, obj, sym):
        """A RAM row's relocations by offset in the row, each (symbol, addend), checked before any compare: refused
        unless each is R_ARM_ABS32 with its word whole inside the row and apart from the others."""
        found, end = {}, 0
        for off, (rtype, target) in sorted(obj.relocs.get(sym.shndx, {}).items()):
            at = off - sym.value
            if at + 4 <= 0 or at >= sym.size:
                continue
            if rtype != rfd0.R_ARM_ABS32:
                raise rfd0.InputError(f"{obj.path}: relocation type {rtype} at {row}+{at:#x}")
            if at < end or at + 4 > sym.size:
                raise rfd0.InputError(f"{obj.path}: the relocation at {row}+{at:#x} is no word of its own in the row")
            found[at] = target, rfd0.unpack("<I", obj.sections[sym.shndx].body, off)[0]
            end = at + 4
        return found

    def ram_words(self, row, obj, relocs, stock):
        """What each relocated word of a RAM row reads against stock's word there (resolve's Mismatch, or None), and
        the first word whose resolving learned a site as (offset, name), or None. The sites, nested ones included, go
        to a map of the row's own, dropped after: a RAM word is their only site, so learning would check nothing."""
        words, reached = {}, None
        saved, self.cmp.learned = self.cmp.learned, {}
        try:
            for at, (sym, addend) in relocs.items():
                owner, target = self.defined[sym.name] if sym.shndx == 0 and sym.name in self.defined else (obj, sym)
                try:
                    self.ram_pointer(owner, target, addend, struct.unpack_from("<I", stock, at)[0], row)
                    words[at] = None
                except rfd0.Mismatch as e:
                    words[at] = str(e)
                if reached is None and self.cmp.learned:
                    reached = at, self.reached_name(owner, target)
        finally:
            self.cmp.learned = saved
        return words, reached

    def ram_pointer(self, obj, sym, addend, value, row):
        """resolve's check of stock's word value against ours' pointer to sym + addend, a table name's Thumb bit by
        pointer_to, so an undefined handler on a function row counts as that function."""
        name = self.cmp.key(obj, sym)
        if name not in self.cmp.addr:
            self.cmp.resolve(obj, sym, addend, value, row)
        elif value != (want := self.pointer_to(name, sym, addend)):
            raise rfd0.Mismatch(f"pointer to {name} is {value:#x} in stock, not {want:#x}")

    def reached_name(self, obj, sym):
        """The first learned key, but a section symbol's ('<stem>:', clang writing its st_name 0) by its section as
        key() names it: the word's own target, or one below the read-only data it points into."""
        first = next(iter(self.cmp.learned))
        if not first.endswith(":"):
            return first
        # resolve's branch into match_data: the learned site lies below sym. Naming only; the map is the verdict.
        sec = self.cmp.sections_of(obj, sym)
        below = (sec is not None and not sec.flags & (rfd0.SHF_WRITE | rfd0.SHF_STRINGS)
                 and not sec.name.startswith(".text"))
        name = self.cmp.key(obj, sym)
        return f"{name} (a section symbol of {first[:-1]} below it)" if below else name

    def pointer_to(self, name, sym, addend):
        """A pointer to a table name plus addend as stock holds it: bit 0 set for a row that is no data row, as cfs0.sh
        pins an undefined symbol, and by the symbol's kind for a pinned name."""
        thumb = self.rows[name][2] != "data" if name in self.rows else sym.kind == rfd0.STT_FUNC
        return (self.cmp.addr[name] + addend) | thumb

    def function_of(self, name):
        """ours' function for a row: the symbol whose table name is the row's (rfd0_compare's key: `<object>:<name>`
        for a static the rows name so): a strong global before a weak one (the linker's pick), a global before a
        static."""
        found = [(obj, s) for obj in self.objects for s in obj.symbols
                 if s.kind == rfd0.STT_FUNC and 0 < s.shndx < len(obj.sections) and self.cmp.key(obj, s) == name]
        pick = ([f for f in found if not f[1].local and not f[1].weak] or [f for f in found if not f[1].local]
                or found)
        if len(pick) != 1:
            raise rfd0.InputError(f"{name}: {len(pick)} definitions in ours' objects")
        return pick[0]

    def ours_items(self, obj, k):
        """What ours' function in section k loads, each with its offset: (kind, value or addend, symbol or None, the
        loading instruction's offset, the register it writes or -1), kind value, sym or adr."""
        code, islands, tail = obj.regions(k)
        body, relocs = obj.sections[k].body, obj.relocs.get(k, {})
        data = islands + [(tail, len(body))]
        low = {}
        for start, end in code:
            for e in decode(body, start, end, 0):
                if e.kind == "lit":
                    if not any(s <= e.a and e.a + e.b <= t for s, t in data):
                        raise rfd0.InputError(f"{obj.path}: literal at +{e.a:#x} is not in a data region")
                    for word in range(e.a, e.a + e.b, 4):
                        v, = struct.unpack_from("<I", body, word)
                        reg = literal_reg(body, e.at) if word == e.a else -1
                        if word not in relocs:
                            yield word, ("value", v, None, e.at, reg)
                        elif relocs[word][0] == rfd0.R_ARM_ABS32:
                            yield word, ("sym", v, relocs[word][1], e.at, reg)
                        else:
                            raise rfd0.InputError(f"{obj.path}: relocation type {relocs[word][0]} at +{word:#x}")
                elif e.kind == "adr":
                    yield e.at, ("adr", e.a, None, e.at, -1)
                elif e.kind == "movw":
                    low[e.a] = (e.at, e.b)
                elif e.kind == "movt" and e.a in low:
                    lo_at, lo = low.pop(e.a)
                    r_lo, r_hi = relocs.get(lo_at), relocs.get(e.at)
                    if r_lo is None and r_hi is None:
                        yield lo_at, ("value", e.b << 16 | lo, None, e.at, e.a)
                    elif (r_lo and r_lo[0] == R_ARM_THM_MOVW_ABS_NC and r_hi and r_hi[0] == R_ARM_THM_MOVT_ABS
                          and r_lo[1] == r_hi[1] and lo == e.b):
                        yield lo_at, ("sym", lo - (lo & 0x8000) * 2, r_lo[1], e.at, e.a)
                    else:
                        raise rfd0.InputError(f"{obj.path}: movw/movt pair at +{lo_at:#x} with other relocations")

    def pair(self, obj, item, fn, loaded, stock):
        """(the stock value item stands for, None, None) when stock's function has it (stock: what it loads, calls or
        encodes; loaded: the addresses read-only data pairs with); else (None, why, the value an acceptance rule may
        try: a plain value or a row's address, never data, an adr or a symbol no row names)."""
        kind, v, sym = item[:3]
        if kind == "value":
            return (v, None, None) if v in stock else (None, f"loads {v:#010x}, which stock's does not", v)
        if kind == "adr" or sym is None:
            return None, f"takes the address +{v:#x} in its own section (adr), which this check cannot pair", None
        addend = v
        if sym.shndx == 0 and sym.name in self.defined:
            obj, sym = self.defined[sym.name]
        name = self.cmp.key(obj, sym)
        if name in self.cmp.addr:
            if name in self.data_diff:
                return None, f"loads {name}, whose bytes differ from stock's: {self.data_diff[name]}", None
            want = self.pointer_to(name, sym, addend)
            if want in stock:
                return want, None, None
            return None, f"loads {name}+{addend:#x} = {want:#x}, which stock's does not", want
        sec = self.cmp.sections_of(obj, sym)
        if sec is None or sec.flags & rfd0.SHF_WRITE or sec.name.startswith(".text"):
            return None, f"loads {name}, which no row names and which is not read-only data", None
        start, candidates = sym.value + addend, sorted(v for v in loaded if self.in_image(v))
        if sec.flags & rfd0.SHF_STRINGS:
            text = rfd0.cstring(sec.body, start)
            if text is None:
                raise rfd0.InputError(f"{obj.path}: no string at {sec.name}+{start:#x}")
            found = next((v for v in candidates if rfd0.cstring(self.image, v - self.base) == text), None)
            if found is not None:
                return found, None, None
            return None, f"loads the string {text[:24]!r}, which stock's loads at no address", None
        end = sym.value + sym.size if sym.kind == rfd0.STT_OBJECT and sym.size else len(sec.body)
        for c in candidates:
            saved = {key: list(sites) for key, sites in self.cmp.learned.items()}
            try:
                self.cmp.match_data(obj, sym.shndx, start, end, c, fn, 1)
                return c, None, None
            except rfd0.Mismatch:
                self.cmp.learned = saved
        why = f"loads {name} ({end - start:#x} bytes of {sec.name}), whose bytes stock's loads at no address"
        return None, why, None

    def key_of(self, obj, item):
        """The name a row's known column may give an item by: its symbol's table name; None for a value or an adr."""
        kind, _, sym = item[:3]
        if kind != "sym" or sym is None:
            return None
        if sym.shndx == 0 and sym.name in self.defined:
            obj, sym = self.defined[sym.name]
        return self.cmp.key(obj, sym)

    @staticmethod
    def accept(v, item, body, loaded, forms):
        """A constant not among stock's, accepted only when stock's function forms what ours forms from it: (rule,
        stock value, stock source) or None. R-a, R-addimm and R-mask by forms (R-mask by ours' values only, R-a also
        stock's exact constant reached by an offset), R-neg the negation stock loads; each binds per function."""
        offs, vals, _, _ = trace(body, item[3], len(body), item[4]) if item[4] >= 0 else (set(), {0}, None, set())
        moved = {(v + k) & M32 for k in vals}
        ours = sorted(moved | {(v + k) & M32 for k in offs})
        for w in ours:
            if w in forms and (w in moved or not forms[w][0].startswith("R-mask")):
                return forms[w][0], w, forms[w][1]
        for w in ours:
            if w in loaded:
                return "R-a", w, w
        if -v & M32 in loaded:
            return "R-neg", -v & M32, -v & M32
        return None

    def stock_name(self, v):
        for name, (addr, _, args) in self.rows.items():
            if v == addr or (args != "data" and v == addr | 1):
                return name
        return "-"

    def function(self, row):
        """The lines for one compared row."""
        fn = row.split("#", 1)[0]
        if fn not in self.rows:
            raise rfd0.InputError(f"no row {fn}")
        addr, size, _ = self.rows[fn]
        loaded, other = stock_constants(self.image, self.base, addr, size)
        obj, sym = self.function_of(fn)
        body = obj.sections[sym.shndx].body
        _, islands, tail = obj.regions(sym.shndx)
        lines, accepted, used, n, tables, walks, claims, cuts = [], [], set(), 0, None, [], {}, []
        forms = stock_forms(self.image, self.base, addr, size, walks, claims, fn in self.returning, cuts)
        addressed = addressed_set(loaded, claims)
        calls = {off for off, (kind, _) in obj.relocs.get(sym.shndx, {}).items() if kind == R_ARM_THM_JUMP24}
        data = islands + [(tail, len(body))]
        entry, cut = consts_at(body, 0, len(body), data)
        cuts += [f"ours +{cut:#x} (constants)"] if cut is not None else []
        reached, objects, ours_walks = {}, set(), []
        named, hits = self.named.get(fn, {}), set()
        for at, item in self.ours_items(obj, sym.shndx):
            n += 1
            if item[0] == "adr":
                tables = stock_tables(self.image, self.base, addr, size) if tables is None else tables
                v, why = pair_table(body, item[1], tables)
                cand = None
            else:
                v, why, cand = self.pair(obj, item, row, addressed, loaded | other)
            if not why and item[0] != "adr" and self.address_like(v):
                reached.setdefault(v, (at, v, 0))
                if item[4] >= 0:
                    _, _, stop, ours_used = trace(body, item[3], len(body), item[4], 0, data, calls,
                                                  fn in self.returning, entry.get(item[3]))
                    ours_walks.append((item[3], sorted(k for k in ours_used if k), stop))
                    for a, j, ok in followed(v, ours_used, addressed):
                        if ok:
                            reached.setdefault(a, (at, v, j))
                        elif a in named:
                            accepted.append(f"CONST {row} named +{at:#x} {v:#010x}{j:+#x} = {a:#010x}: {named[a]}")
                            hits.add(a)
                        else:
                            lines.append(f"MISMATCH {row} const: +{at:#x} reaches {v:#010x}{j:+#x} = {a:#010x} after "
                                         "following, which stock's does not")
            if why and cand is not None:
                got = self.accept(cand, item, body, loaded, forms)
                if got:
                    rule, w, source = got
                    how = f"loads its negation {w:#010x}" if rule == "R-neg" else f"forms {w:#010x}"
                    accepted.append(f"CONST {row} accepted +{at:#x} {cand:#010x}: {rule}, stock {how} in the function")
                    used.add(source)
                    used.update(q for _, q, _, _, ks in walks if w in {(q + k) & M32 for k in (0, *ks)})
                    objects.add(cand)
                    continue
            hit = cand if cand in named else self.key_of(obj, item)
            if why and hit in named:
                shown = f"{hit:#010x}" if isinstance(hit, int) else hit
                accepted.append(f"CONST {row} named +{at:#x} {shown}: {named[hit]}")
                hits.add(hit)
            elif why:
                lines.append(f"MISMATCH {row} const: +{at:#x} {why}")
            else:
                used.add(v)
        for k in sorted(set(named) - hits, key=str):
            shown = f"{k:#010x}" if isinstance(k, int) else k
            lines.append(f"MISMATCH {row} const: named {shown} is no mismatch of this function's (a stale name)")
        if not lines:
            lines.append(f"CONST {row}: {n} constants, all among stock's")
        lines += accepted
        only = sorted(v for v in loaded - used if self.in_image(v) or self.stock_name(v) != "-")
        stock_walks = [w for w in walks if self.address_like(w[1])]
        lines += self.follow_lines(row, loaded, claims, reached, objects | set(reached), set(only), stock_walks,
                                   ours_walks, cuts)
        lines.append(f"CONST {row} stock-only pointers: " +
                     (" ".join(f"{self.stock_name(v)}@{v:#x}" for v in only) if only else "none"))
        return lines

    @staticmethod
    def follow_lines(row, loaded, claims, reached, objects, only, walks, ours_walks, cuts=()):
        """The lines following adds: each object one side uses only through an add or offset, equal on both sides, or
        used through a stock-only base and among none of ours' objects; each budget end; the count of loads."""
        equal, stock_only = {}, []
        for a, (at, v, j) in reached.items():
            p = a if a in loaded else claims.get(a)
            if p is not None and (j or p != a):
                equal[a] = f"+{at:#x}: stock {p:#010x}{a - p:+#x} = {a:#010x}, ours {v:#010x}{j:+#x}"
        for _, q, ks, _, _ in walks:
            for k in ks if q in only else ():
                a = (q + k) & M32
                if a in reached:
                    at, v, j = reached[a]
                    equal.setdefault(a, f"+{at:#x}: stock {q:#010x}{k:+#x} = {a:#010x}, ours {v:#010x}{j:+#x}")
                elif a not in objects:
                    stock_only.append(f"CONST {row} stock-only after following: {q:#010x}{k:+#x} = {a:#010x}")
        ends = sorted({f"{stop:#010x}" for _, _, _, stop, _ in walks if stop is not None} |
                      {f"ours +{stop:#x}" for _, _, stop in ours_walks if stop is not None} | set(cuts))
        all_walks = [(ks, stop) for _, _, ks, stop, _ in walks] + [(ks, stop) for _, ks, stop in ours_walks]
        out = [f"CONST {row} equal after following {equal[a]} = {a:#010x}" for a in sorted(equal)]
        out += sorted(set(stock_only)) + [f"CONST {row} not followed: budget at {pc}" for pc in ends]
        given, cut = len(all_walks), sum(stop is not None for _, stop in all_walks)
        moved = sum(bool(ks) and stop is None for ks, stop in all_walks)
        out.append(f"CONST {row} follow: loads given {given} = followed {moved} + plain {given - moved - cut} + "
                   f"not followed {cut}")
        return out

    def learned_diffs(self):
        for key, sites in sorted(self.cmp.learned.items()):
            values = sorted({v for v, _ in sites})
            if len(values) > 1:
                for fn in sorted({fn for _, fn in sites}):
                    yield f"MISMATCH {fn} const: {key} is at " + " and ".join(f"{v:#x}" for v in values)


NAMED = re.compile(r"\bconst (0x[0-9a-fA-F]+|[A-Za-z_.$][\w.$]*): ([^;]+)")


def read_rows(path):
    """The rows by name, what each row's known column names ('const 0xV: reason' or 'const SYMBOL: reason', entries
    apart by ';'), and the rows whose result is in r0 (result i or l)."""
    rows, named, returning = {}, {}, set()
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            cols = line.rstrip("\n").split("\t")
            if len(cols) != 9:
                raise rfd0.InputError(f"{path}:{n}: {len(cols)} columns, not 9")
            if "#" in cols[0]:
                continue
            try:
                rows[cols[0]] = (int(cols[1], 16), int(cols[2], 16), cols[5])
            except ValueError:
                raise rfd0.InputError(f"{path}:{n}: address or size {cols[1]!r} {cols[2]!r} is not hex") from None
            found = {int(t, 16) if t.startswith("0x") else t: why.strip() for t, why in NAMED.findall(cols[4])}
            if found:
                named[cols[0]] = found
            if cols[6] in ("i", "l"):
                returning.add(cols[0])
    return rows, named, frozenset(returning)


def read_pins(paths):
    """Names pinned to stock addresses by rfd0_compare's pin tables (header `name`, `address`, ...): name -> address."""
    pins = {}
    for path in paths:
        with open(path, encoding="utf-8") as f:
            header = f.readline().rstrip("\n").split("\t")
        if header[:2] != ["name", "address"]:
            raise rfd0.InputError(f"{path}: not a pin table, its header does not start name, address")
        for name, nums, _ in rfd0.read_rows(path, header, 1):
            if name in pins:
                raise rfd0.InputError(f"{name} pinned twice")
            pins[name] = nums[0]
    return pins


class Region(NamedTuple):
    """A region of stock's RAM at start: its first and end address, RW (unpacked .data) or ZI (zeroed), its bytes."""
    lo: int
    hi: int
    kind: str
    body: bytes


REGION_MAX = 0x100000


def unpack(image, at, size):
    """clib_decompress's stream at image offset at into size bytes: a token's low 3 bits count literals + 1, its high 4
    bits a run (0: a count byte follows); bit 3 copies run + 2 bytes from an offset byte back, else run zeros. A stream
    past the image or the size, a zero literal count or a copy from before the start is bad input."""
    out, pos = bytearray(), at

    def take(n):
        nonlocal pos
        if pos < 0 or pos + n > len(image):
            raise rfd0.InputError(f"the packed stream at offset {at:#x} runs past the image")
        pos += n
        return image[pos - n:pos]

    while len(out) < size:
        token = take(1)[0]
        literals = token & 7 or take(1)[0]
        run = token >> 4 or take(1)[0]
        if literals == 0:
            raise rfd0.InputError(f"the packed stream at offset {at:#x} holds a zero literal count")
        out += take(literals - 1)
        if token & 8:
            back = take(1)[0]
            if not 0 < back <= len(out):
                raise rfd0.InputError(f"the packed stream at offset {at:#x} copies from {back} back of {len(out)}")
            for _ in range(run + 2):
                out.append(out[-back])
        else:
            out += bytes(run)
    if len(out) != size:
        raise rfd0.InputError(f"the packed stream at offset {at:#x} unpacks {len(out):#x} bytes, not {size:#x}")
    return bytes(out)


def scatter_regions(image, base, rows):
    """Stock's RAM at start by its region table, found as AN241's __scatterload finds it (adr r0; two words relative to
    it: the table's start and end; entries of load, run address, size, handler), the handlers known by their rows.
    None when the rows name not all of __scatterload, clib_decompress and clib_zeroinit."""
    at = {n: rows[n][0] for n in ("__scatterload", "clib_decompress", "clib_zeroinit") if n in rows}
    if len(at) < 3:
        return None
    start = at["__scatterload"] - base
    head = image[start:start + 6] if start >= 0 else b""
    if len(head) != 6 or head[1] != 0xA0 or head[2:] != b"\x90\xe8\x00\x0c":
        raise rfd0.InputError(f"__scatterload {at['__scatterload']:#x} does not start adr r0; ldmia.w r0, {{r10, r11}}")
    words = align4(at["__scatterload"]) + 4 * head[0]
    if not 0 <= words - base <= len(image) - 8:
        raise rfd0.InputError(f"__scatterload's table words at {words:#x} lie outside the image")
    first, end = ((words + w) & 0xFFFFFFFF for w in struct.unpack_from("<2I", image, words - base))
    if not base <= first < end <= base + len(image) or (end - first) % 16:
        raise rfd0.InputError(f"region table {first:#x}-{end:#x} is not one or more 16-byte entries in the image")
    regions, total = [], 0
    for off in range(first - base, end - base, 16):
        load, run, size, handler = struct.unpack_from("<4I", image, off)
        total += size
        if total > REGION_MAX:
            raise rfd0.InputError(f"the region table's regions reach {total:#x} bytes, more than {REGION_MAX:#x}")
        if handler == at["clib_decompress"]:
            regions.append(Region(run, run + size, "RW", unpack(image, load - base, size)))
        elif handler == at["clib_zeroinit"]:
            regions.append(Region(run, run + (size & ~3), "ZI", bytes(size & ~3)))
        else:
            raise rfd0.InputError(f"the region at {run:#x} has handler {handler:#x}, no clib_decompress or zeroinit")
    regions.sort()
    if any(a.hi > b.lo for a, b in zip(regions, regions[1:])):
        raise rfd0.InputError("the region table's regions overlap")
    return tuple(regions)


def ram_stock(addr, size, regions):
    """Stock's region holding addr+size and its bytes there, or (None, b"") when no one region holds them."""
    region = next((r for r in regions if r.lo <= addr and addr + size <= r.hi), None)
    return (region, region.body[addr - region.lo:addr - region.lo + size]) if region else (None, b"")


def ram_verdict(addr, size, kind, body, regions, words=None):
    """None when ours' initial bytes of a RAM row (body; kind RW for .data, ZI for .bss) are stock's at addr and lie in
    a region of stock's of the same kind; else what differs. words maps each relocated word's offset to what it reads
    (None when it holds); its bytes are left to it, and the first failing byte or word is named."""
    if len(body) != size:
        return f"{len(body):#x} bytes, stock {size:#x}"
    region, stock = ram_stock(addr, size, regions)
    if region is None:
        return f"{addr:#x}+{size:#x} lies in no one region of stock's region table"
    words = words or {}
    inside = {at + i for at in words for i in range(4)}
    byte = next(((i, f"ours {a:#04x}, stock {b:#04x}") for i, (a, b) in enumerate(zip(body, stock))
                 if a != b and i not in inside), None)
    word = min(((at, why) for at, why in words.items() if why), default=None)
    first = min((f for f in (byte, word) if f), default=None)
    what = []
    if kind != region.kind:
        what.append(f"ours {SECTION_OF[kind]}, stock's {region.lo:#x}-{region.hi:#x} is {SECTION_OF[region.kind]}")
    if first is not None:
        what.append(f"+{first[0]:#x}: {first[1]}")
    return "; ".join(what) or None


def dump_verdict(regions, dump):
    """A line on the regions' bytes against an emulator's RAM dump that starts at the lowest region, and whether they
    differ."""
    lo = regions[0].lo
    for r in regions:
        part = dump[r.lo - lo:r.hi - lo]
        if len(part) != r.hi - r.lo:
            return f"RAM image: DIFF the dump's {len(dump):#x} bytes end before {r.hi:#x}", True
        first = next((i for i, (a, b) in enumerate(zip(r.body, part)) if a != b), None)
        if first is not None:
            return (f"RAM image: DIFF at {r.lo + first:#x} ({SECTION_OF[r.kind]}): decoded {r.body[first]:#04x}, "
                    f"dump {part[first]:#04x}"), True
    return f"RAM image: equal, {len(regions)} regions {lo:#x}-{regions[-1].hi:#x} against the dump", False


def main(argv):
    if len(argv) < 6 or "--" not in argv:
        raise rfd0.InputError(USAGE)
    split = argv.index("--")
    image_path, base_arg, rows_path, objects, wanted = argv[1], argv[2], argv[3], argv[4:split], argv[split + 1:]
    pin_paths, dump_path = [], None
    while objects[:1] in (["--pins"], ["--ram-dump"]):
        if len(objects) < 2:
            raise rfd0.InputError(USAGE)
        if objects[0] == "--pins":
            pin_paths.append(objects[1])
        elif dump_path is None:
            dump_path = objects[1]
        else:
            raise rfd0.InputError("--ram-dump given twice")
        objects = objects[2:]
    if not objects:
        raise rfd0.InputError("no objects")
    try:
        base = int(base_arg, 16)
    except ValueError:
        raise rfd0.InputError(f"base {base_arg!r} is not hex") from None
    if not hasattr(rfd0, "BASE"):
        raise rfd0.InputError("rfd0_compare.py has no BASE")
    # Comparer.stock_word and match_data read stock's offsets against the module's BASE, the rfd0 link base.
    rfd0.BASE = base
    with open(image_path, "rb") as f:
        image = f.read()
    rows, named, returning = read_rows(rows_path)
    check = Check(image, base, rows, [rfd0.Object(p) for p in objects], named, read_pins(pin_paths), returning)
    lines = [f"CONST data {name}: " + (f"DIFF {why}" if why else "equal") for name, why in check.data_rows()]
    dump_bad = False
    if dump_path is not None or any(check.ram_defined()):
        regions = scatter_regions(image, base, rows)
        if regions is None:
            raise rfd0.InputError("RAM data rows and --ram-dump need the rows __scatterload, clib_decompress and "
                                  "clib_zeroinit")
        lines += check.ram_rows(regions)
        if dump_path is not None:
            with open(dump_path, "rb") as f:
                dump = f.read(regions[-1].hi - regions[0].lo)
            line, dump_bad = dump_verdict(regions, dump)
            lines.append(line)
    for row in dict.fromkeys(wanted):
        lines += check.function(row)
    lines += check.learned_diffs()
    print("\n".join(lines))
    bad = check.data_diff or check.ram_diff or dump_bad or any(line.startswith("MISMATCH ") for line in lines)
    return 1 if bad else 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (rfd0.InputError, OSError) as e:
        print(f"const_check: {e}", file=sys.stderr)
        sys.exit(2)
