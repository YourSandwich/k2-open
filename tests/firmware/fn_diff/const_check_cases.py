"""const_check.py's acceptance rules on hand-assembled Thumb: edge cases (a register left stale by a write the
trace missed, a return through pc, a movw/movt pair, R-neg's sources, the per-function limit), R-mask's shift pairs,
R-table's branch tables and, for each row of WRITES16 and WRITES32, a write to the tracked register that ends its track
and one elsewhere that keeps it, or a no-write that keeps it. Prints each case that does not give its rule; exit 0
when none, 1 otherwise.
"""
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tests.firmware.fn_diff import const_check

BASE, B, C = 0x08000000, 0x20000100, 0x40000000
V = B + 0x40


def stock(*halfwords):
    """Thumb code at BASE padded with nops to 16 bytes, then B at +16 and C at +20: ldr r0, [pc, #12] at +0 (0x4803)
    loads B, ldr rN, [pc, #16] at +2 (0x4N04) loads C."""
    code = struct.pack(f"<{len(halfwords)}H", *halfwords)
    assert len(code) <= 16
    return code + b"\x00\xbf" * ((16 - len(code)) // 2) + struct.pack("<2I", B, C)


def pool(halfwords, words):
    """probe 5: code, a nop to align, then a pool whose words read as Thumb if the trace runs on."""
    return struct.pack(f"<{len(halfwords)}H", *halfwords) + b"\x00\xbf" + struct.pack(f"<{len(words)}I", *words)


def table(compare, skip, index, entries, *before):
    """before; ldr r0, =B; compare; skip; tbb or tbh; its four table bytes; then ldr r1, [r0, #4], [r0, #8] and
    [r0, #12], each before a bx lr."""
    code = struct.pack(f"<{len(before) + 5}H", *before, 0x4806, compare, skip, 0xE8DF, index) + entries
    return code + struct.pack("<7HI", 0x6841, 0x4770, 0x6881, 0x4770, 0x68C1, 0x4770, 0xBF00, B)


def around(*mid):
    """ldr r0, =B; mid; ldr r1, [r0, #0x40]; bx lr: B + 0x40 is formed unless mid ends r0's track."""
    return stock(0x4803, *mid, 0x6C01, 0x4770)


def thumb(*halfwords):
    return struct.pack(f"<{len(halfwords)}H", *halfwords)


ENDS, KEEPS = None, "R-a"
LOW9 = "R-mask (lsrs #9 at 0x08000002)"
CASES = (
    ("template", "ldr r0, =B; ldr r1, [r0, #0x40]", around(), V, KEEPS),
    ("shift/add/sub", "probe 1: lsls r0, r3, #2", around(0x0098), V, ENDS),
    ("shift/add/sub", "lsls r2, r3, #2", around(0x009A), V, KEEPS),
    ("mov/add/sub imm", "probe 1: movs r0, #0", around(0x2000), V, ENDS),
    ("mov/add/sub imm", "movs r2, #0", around(0x2200), V, KEEPS),
    ("cmp imm", "cmp r0, #1", around(0x2801), V, KEEPS),
    ("tst", "tst r0, r1", around(0x4208), V, KEEPS),
    ("cmp/cmn reg", "cmp r0, r1", around(0x4288), V, KEEPS),
    ("alu", "eors r0, r1", around(0x4048), V, ENDS),
    ("alu", "eors r2, r1", around(0x404A), V, KEEPS),
    ("cmp high", "cmp r0, r8", around(0x4540), V, KEEPS),
    ("add/mov high", "add r0, r8", around(0x4440), V, ENDS),
    ("add/mov high", "add r2, r8", around(0x4442), V, KEEPS),
    ("blx reg", "ldr.w lr, =B; blx r3; ldr.w r1, [lr, #0x40]",
     stock(0xF8DF, 0xE00C, 0x4798, 0xF8DE, 0x1040, 0x4710), V, ENDS),
    ("blx reg", "ldr r4, =B; blx r3; ldr r1, [r4, #0x40]", stock(0x4C03, 0x4798, 0x6C21, 0x4770), V, KEEPS),
    ("ldr literal", "probe 1: ldr r0, =C", around(0x4804), V, ENDS),
    ("ldr literal", "ldr r2, =C", around(0x4A04), V, KEEPS),
    ("ldr/str reg", "ldr r0, [r1, r2]", around(0x5888), V, ENDS),
    ("ldr/str reg", "ldr r2, [r1, r3]", around(0x58CA), V, KEEPS),
    ("ldr/str reg", "str r1, [r2, r3]", around(0x50D1), V, KEEPS),
    ("ldr/str imm", "ldr r0, [r1]", around(0x6808), V, ENDS),
    ("ldr/str imm", "ldr r2, [r1]", around(0x680A), V, KEEPS),
    ("ldr/str imm", "str r1, [r2]", around(0x6011), V, KEEPS),
    ("ldrh/strh imm", "ldrh r0, [r1]", around(0x8808), V, ENDS),
    ("ldrh/strh imm", "strh r1, [r2]", around(0x8011), V, KEEPS),
    ("ldr/str sp", "probe 1: ldr r0, [sp]", around(0x9800), V, ENDS),
    ("ldr/str sp", "ldr r2, [sp]", around(0x9A00), V, KEEPS),
    ("ldr/str sp", "str r1, [sp]", around(0x9100), V, KEEPS),
    ("adr/add sp", "add r0, sp, #0", around(0xA800), V, ENDS),
    ("adr/add sp", "add r2, sp, #0", around(0xAA00), V, KEEPS),
    ("add/sub sp", "mov sp, r0; add sp, #8; mov r3, sp; ldr r1, [r3, #0x40]",
     stock(0x4803, 0x4685, 0xB002, 0x466B, 0x6C19, 0x4770), V, ENDS),
    ("add/sub sp", "add sp, #8", around(0xB002), V, KEEPS),
    ("cbz/cbnz", "cbz r1, +0", around(0xB101), V, KEEPS),
    ("extend", "uxtb r0, r1", around(0xB2C8), V, ENDS),
    ("extend", "uxtb r2, r1", around(0xB2CA), V, KEEPS),
    ("push", "mov sp, r0; push {r4}; mov r3, sp; ldr r1, [r3, #0x40]",
     stock(0x4803, 0x4685, 0xB410, 0x466B, 0x6C19, 0x4770), V, ENDS),
    ("push", "push {r4}", around(0xB410), V, KEEPS),
    ("cps", "cpsid i", around(0xB672), V, KEEPS),
    ("rev", "rev r0, r1", around(0xBA08), V, ENDS),
    ("rev", "rev r2, r1", around(0xBA0A), V, KEEPS),
    ("pop", "pop {r0}", around(0xBC01), V, ENDS),
    ("pop", "pop {r2}", around(0xBC04), V, KEEPS),
    ("pop", "pop {r4, pc} returns", around(0xBD10), V, ENDS),
    ("add/mov high", "mov pc, r0 returns", around(0x4687), V, ENDS),
    ("ldm/stm", "pop.w {r4, pc} returns", around(0xE8BD, 0x8010), V, ENDS),
    ("ldm/stm", "ldmia.w r1, {r2, pc} returns", around(0xE891, 0x8004), V, ENDS),
    ("ldr/str", "ldr.w pc, [sp], #4 returns", around(0xF85D, 0xFB04), V, ENDS),
    ("ldm/stm", "probe 5a: ldr r0, =0x40010804; pop.w {r4-r8, pc}; a pool read as ldr r0, [r0, #0x40]",
     pool((0x4801, 0xE8BD, 0x81F0), (0x40010804, 0x40006C00)), 0x40010844, None),
    ("ldr/str", "probe 5b: the same with ldr.w pc, [sp], #4",
     pool((0x4801, 0xF85D, 0xFB04), (0x40010804, 0x40006C00)), 0x40010844, None),
    ("bkpt", "bkpt 0", around(0xBE00), V, KEEPS),
    ("it/hint", "it eq", around(0xBF08), V, KEEPS),
    ("stm", "stm r0!, {r1}", around(0xC002), V, ENDS),
    ("stm", "stm r2!, {r1}", around(0xC202), V, KEEPS),
    ("ldm", "ldm r1!, {r0}", around(0xC901), V, ENDS),
    ("ldm", "ldm r2!, {r3}", around(0xCA08), V, KEEPS),
    ("b cond/svc", "beq +0", around(0xD000), V, KEEPS),
    ("bl", "ldr.w lr, =B; bl; ldr.w r1, [lr, #0x40]",
     stock(0xF8DF, 0xE00C, 0xF000, 0xF800, 0xF8DE, 0x1040, 0x4710), V, ENDS),
    ("bl", "ldr r4, =B; bl; ldr r1, [r4, #0x40]", stock(0x4C03, 0xF000, 0xF800, 0x6C21, 0x4770), V, KEEPS),
    ("mrs", "mrs r0, primask", around(0xF3EF, 0x8010), V, ENDS),
    ("mrs", "mrs r2, primask", around(0xF3EF, 0x8210), V, KEEPS),
    ("branch/hint/barrier", "dmb sy", around(0xF3BF, 0x8F5F), V, KEEPS),
    ("data-processing imm", "mov.w r0, #8", around(0xF04F, 0x0008), V, ENDS),
    ("data-processing imm", "mov.w r2, #8", around(0xF04F, 0x0208), V, KEEPS),
    ("data-processing imm", "cmp.w r0, #1", around(0xF1B0, 0x0F01), V, KEEPS),
    ("data-processing imm", "cmn.w r0, #0x40 forms no value", stock(0x4803, 0xF110, 0x0F40, 0x4770), V, ENDS),
    ("plain binary imm", "ubfx r0, r1, #0, #8", around(0xF3C1, 0x0007), V, ENDS),
    ("plain binary imm", "ubfx r2, r1, #0, #8", around(0xF3C1, 0x0207), V, KEEPS),
    ("data-processing reg", "add.w r0, r3, r3", around(0xEB03, 0x0003), V, ENDS),
    ("data-processing reg", "add.w r2, r3, r3", around(0xEB03, 0x0203), V, KEEPS),
    ("data-processing reg", "tst.w r0, r1", around(0xEA10, 0x0F01), V, KEEPS),
    ("shift/extend/misc reg", "lsl.w r0, r1, r2", around(0xFA01, 0xF002), V, ENDS),
    ("shift/extend/misc reg", "lsl.w r3, r1, r2", around(0xFA01, 0xF302), V, KEEPS),
    ("mul", "mul r0, r1, r2", around(0xFB01, 0xF002), V, ENDS),
    ("mul", "mul r3, r1, r2", around(0xFB01, 0xF302), V, KEEPS),
    ("long mul/div", "umull r0, r3, r1, r2", around(0xFBA1, 0x0302), V, ENDS),
    ("long mul/div", "umull r3, r0, r1, r2", around(0xFBA1, 0x3002), V, ENDS),
    ("long mul/div", "umull r2, r3, r1, r2", around(0xFBA1, 0x2302), V, KEEPS),
    ("long mul/div", "sdiv r0, r1, r2", around(0xFB91, 0xF0F2), V, ENDS),
    ("long mul/div", "sdiv r2, r1, r3", around(0xFB91, 0xF2F3), V, KEEPS),
    ("long mul/div", "udiv r2, r1, r3", around(0xFBB1, 0xF2F3), V, KEEPS),
    ("ldr/str", "ldr.w r0, [r1, #4]", around(0xF8D1, 0x0004), V, ENDS),
    ("ldr/str", "ldr.w r2, [r1, #4]", around(0xF8D1, 0x2004), V, KEEPS),
    ("ldr/str", "str.w r1, [r2, #4]", around(0xF8C2, 0x1004), V, KEEPS),
    ("ldr/str", "ldr r1, [r0, #4]!", around(0xF850, 0x1F04), V, ENDS),
    ("ldr/str", "ldr r1, [r2, #4]!", around(0xF852, 0x1F04), V, KEEPS),
    ("ldr/str", "str r1, [r0], #4", around(0xF840, 0x1B04), V, ENDS),
    ("ldr/str", "ldr.w r0, =C", around(0xF8DF, 0x0010), V, ENDS),
    ("ldm/stm", "ldmia.w r1, {r0, r2}", around(0xE891, 0x0005), V, ENDS),
    ("ldm/stm", "stmia.w r0!, {r1, r2}", around(0xE8A0, 0x0006), V, ENDS),
    ("ldm/stm", "stmia.w r1!, {r2, r3}", around(0xE8A1, 0x000C), V, KEEPS),
    ("ldm/stm", "push.w {r4, r5}", around(0xE92D, 0x0030), V, KEEPS),
    ("ldrd/strd", "ldrd r0, r1, [r2]", around(0xE9D2, 0x0100), V, ENDS),
    ("ldrd/strd", "strd r1, r2, [r0, #8]!", around(0xE9E0, 0x1202), V, ENDS),
    ("ldrd/strd", "ldrd r2, r3, [r1]", around(0xE9D1, 0x2300), V, KEEPS),
    ("ldrd/strd", "ldrex r2, [r1] ends every track", around(0xE851, 0x2F00), V, ENDS),
    ("vldr/vstr", "vldr s0, [r1]", around(0xED91, 0x0A00), V, KEEPS),
    ("vldm/vstm down", "vpush {d8}", around(0xED2D, 0x8B02), V, KEEPS),
    ("vldm/vstm down", "vstmdb r0!, {s0}", around(0xED20, 0x0A01), V, ENDS),
    ("vldm/vstm up", "vldmia r0, {s0-s2}", around(0xEC90, 0x0A03), V, KEEPS),
    ("vldm/vstm up", "vldmia r0!, {s0}", around(0xECB0, 0x0A01), V, ENDS),
    ("vmov core pair", "vmov r0, r1, d1", around(0xEC51, 0x0B11), V, ENDS),
    ("vmov core pair", "vmov r1, r0, d1", around(0xEC50, 0x1B11), V, ENDS),
    ("vmov core pair", "vmov r2, r3, d1", around(0xEC53, 0x2B11), V, KEEPS),
    ("vmov core pair", "vmov d1, r0, r1", around(0xEC41, 0x0B11), V, KEEPS),
    ("vfp data-processing", "vadd.f32 s0, s1, s2", around(0xEE30, 0x0A81), V, KEEPS),
    ("vmov/vmrs to core", "vmov r0, s0", around(0xEE10, 0x0A10), V, ENDS),
    ("vmov/vmrs to core", "vmov r2, s0", around(0xEE10, 0x2A10), V, KEEPS),
    ("vmov/vmsr from core", "vmov s0, r0", around(0xEE00, 0x0A10), V, KEEPS),
    ("no row", "mrc p15, 0, r2, c1, c0, 0 ends every track", around(0xEE11, 0x2F10), V, ENDS),
    ("movw/movt", "probe 2a: movw r0, #0x1234; movt r0, #0x4001; ldr r1, [r0, #4]: not the low half + 4",
     stock(0xF241, 0x2034, 0xF2C4, 0x0001, 0x6841, 0x4770), 0x1238, None),
    ("movw/movt", "probe 2b: the pair + 4", stock(0xF241, 0x2034, 0xF2C4, 0x0001, 0x6841, 0x4770),
     0x40011238, "R-a"),
    ("movw/movt", "a lone movw r0, #0x1234; ldr r1, [r0, #4]", stock(0xF241, 0x2034, 0x6841, 0x4770), 0x1238, "R-a"),
    ("movw/movt", "probe 6: adds r0, #1 between movw and movt: no pair to form",
     stock(0xF241, 0x2034, 0x3001, 0xF2C4, 0x0001, 0x6841, 0x4770), 0x40011238, None),
    ("movw/movt", "adds r0, #1 between movw and movt: no pair loaded",
     stock(0xF241, 0x2034, 0x3001, 0xF2C4, 0x0001, 0x4770), 0x40011234, None),
    ("movw/movt", "a bl between movw and movt: no pair",
     stock(0xF241, 0x2034, 0xF000, 0xF800, 0xF2C4, 0x0001, 0x6841, 0x4770), 0x40011238, None),
    ("movw/movt", "cmp r1, #0 between movw and movt keeps the pair",
     stock(0xF241, 0x2034, 0x2900, 0xF2C4, 0x0001, 0x6841, 0x4770), 0x40011238, "R-a"),
    ("R-neg", "probe 3a: mov.w r0, #8", stock(0xF04F, 0x0008, 0x4770), 0xFFFFFFF8, None),
    ("R-neg", "probe 3b: a bl target", stock(0xF000, 0xF87E, 0x4770), -0x08000101 & 0xFFFFFFFF, None),
    ("R-neg", "probe 3c: a lone movw", stock(0xF241, 0x2034, 0x4770), -0x1234 & 0xFFFFFFFF, None),
    ("R-neg", "a loaded literal's negation", stock(0x4804, 0x4770), -C & 0xFFFFFFFF, "R-neg"),
    ("per function", "probe 4: B + 0x30 where a site uses B + 0x10, accepted (the stated limit)",
     stock(0x4803, 0x6901, 0x6B02, 0x4770), B + 0x30, "R-a"),
    ("R-mask", "lsls r0, r0, #9; lsrs r0, r0, #9", thumb(0x0240, 0x0A40, 0x4770), 0x007FFFFF, LOW9),
    ("R-mask", "lsrs r0, r0, #16; lsls r0, r0, #16", thumb(0x0C00, 0x0400, 0x4770), 0xFFFF0000,
     "R-mask (lsls #16 at 0x08000002)"),
    ("R-mask", "stock fmul: lsls #1; lsls #8; lsrs #9", thumb(0x0040, 0x0200, 0x0A40, 0x4770), 0x007FFFFF,
     "R-mask (lsrs #9 at 0x08000004)"),
    ("R-mask", "lsls #1; lsls #8; lsrs #8: the last lsls alone", thumb(0x0040, 0x0200, 0x0A00, 0x4770), 0x00FFFFFF,
     "R-mask (lsrs #8 at 0x08000004)"),
    ("R-mask", "stock dadd: lsrs #20; lsls #21; lsrs #21", thumb(0x0D00, 0x0540, 0x0D40, 0x4770), 0x000007FF,
     "R-mask (lsrs #21 at 0x08000004)"),
    ("R-mask", "stock fmul's sign: lsrs r3, r2, #31; lsls r3, r3, #31, ours adds r0, r2, #2 onto 0x7ffffffe",
     thumb(0x0FD3, 0x07DB, 0x4770), 0x7FFFFFFE, "R-mask (lsls #31 at 0x08000002)", (0x1C90,)),
    ("R-mask", "the wrong amount: lsls #9; lsrs #8 forms no 0x00ffffff", thumb(0x0240, 0x0A00, 0x4770), 0x00FFFFFF,
     None),
    ("R-mask", "adds r0, #1 between", thumb(0x0240, 0x3001, 0x0A40, 0x4770), 0x007FFFFF, None),
    ("R-mask", "b.n to the lsrs between", thumb(0x0240, 0xE7FF, 0x0A40, 0x4770), 0x007FFFFF, None),
    ("R-mask", "a bl between", thumb(0x0240, 0xF000, 0xF800, 0x0A40, 0x4770), 0x007FFFFF, None),
    ("R-mask", "beq between keeps the pair", thumb(0x0240, 0xD000, 0x0A40, 0x4770), 0x007FFFFF,
     "R-mask (lsrs #9 at 0x08000004)"),
    ("R-mask", "lsrs #9; lsls #9 forms no low mask", thumb(0x0A40, 0x0240, 0x4770), 0x007FFFFF, None),
    ("R-mask", "the pair in the next function only", thumb(0x4770, 0x0240, 0x0A40, 0x4770), 0x007FFFFF, None, (),
     2),
    ("R-mask", "ldrb r1, [r2, #31] reaches the mask by an offset only", thumb(0x0240, 0x0A40, 0x4770), 0x007FFFE0,
     None, (0x7FD1,)),
)


TABLE = (0x0081, 0xA001, 0x1840, 0x4687, 0xF000, 0xB802, 0xF000, 0xB801, 0x4770, 0x4770)
NO_TABLE = "takes the address +0x8 in its own section (adr), a 2-entry branch table stock's function has at no adr"
TABLE_CASES = (
    ("equal two-entry tables: lsls; adr r0, #4; adds; mov pc, r0; b.w; b.w", thumb(*TABLE), None, thumb(*TABLE), 8,
     BASE + 8),
    ("the second entry differs", thumb(*TABLE), None, thumb(*TABLE[:7], 0xB800, *TABLE[8:]), 8, NO_TABLE),
    ("stock's run one entry longer", thumb(*TABLE[:8], 0xF000, 0xB800, 0x4770, 0x4770), None, thumb(*TABLE), 8,
     NO_TABLE),
    ("the equal table in the next function only", thumb(0x4770, 0xBF00, *TABLE), 4, thumb(*TABLE), 8, NO_TABLE),
    ("the run ends at the first other instruction", thumb(*TABLE[:6], 0x9800, 0xBF00, 0xF000, 0xB802, 0x4770),
     None, thumb(*TABLE[:6], 0x9800, 0xBF00, 0xF000, 0xB801, 0x4770), 8, BASE + 8),
    ("an adr to code that is no table", thumb(*TABLE), None, thumb(*TABLE[:4], 0x4770, 0x4770), 8,
     "takes the address +0x8 in its own section (adr), which this check cannot pair"),
    ("an adr.w before the section start, ours one b.w long", thumb(*TABLE[:6], 0x4770), None, thumb(0xF000, 0xB802),
     -4, "takes the address +-0x4 in its own section (adr), which this check cannot pair"),
)


RESET = b"\x1b[0m\n"


def reset_form(cc):
    """slot_state_request's shape: ldr r0, =BASE; adds r0, #0x38; bl, the string at BASE + 0x38: what stock's
    addressed set holds there that its loaded words do not."""
    code = thumb(0x4802, 0x3038, 0xF000, 0xF800, 0x4770, 0xBF00) + struct.pack("<I", BASE)
    code = code.ljust(0x38, b"\x00") + RESET + b"\x00"
    loaded, _ = cc.stock_constants(code, BASE, BASE, 16)
    claims = {}
    cc.stock_forms(code, BASE, BASE, 16, None, claims)
    found = cc.addressed_set(loaded, claims) - loaded
    return sorted(a for a in found if cc.rfd0.cstring(code, a - BASE) == RESET)


def stock_claims(cc, code):
    """The words stock's function at BASE loads and the addresses its walks use."""
    loaded, _ = cc.stock_constants(code, BASE, BASE, len(code))
    claims = {}
    cc.stock_forms(code, BASE, BASE, len(code), None, claims)
    return set(loaded) | set(claims)


def offset_apart(cc):
    """Stock ldr r0, =B; ldrb r1, [r0, #2], ours ldr r2, =B; ldrb r1, [r2, #3]: what ours reaches and stock does not."""
    body = struct.pack("<3HI", 0x4A00, 0x78D1, 0x4770, B)
    return cc.followed(B, cc.trace(body, 0, len(body), 2)[3], stock_claims(cc, stock(0x4803, 0x7881, 0x4770)))


def stride(cc):
    """Stock ldr r2, =B; movs r0, #0; add.w r1, r2, r0, lsl #2; ldr r3, [r1, #8] against ours' stepped ldr r2, =B;
    adds r2, #8 then: [r2, #0]; a call argument; str r2, [sp]; a return in r0; a relocated tail b.w; [r2, r1]; no
    use; a return in r0 from a row with no result. Each result: what ours uses and whether stock does."""
    claimed = stock_claims(cc, stock(0x4A03, 0x2000, 0xEB02, 0x0180, 0x688B, 0x4770))
    uses = (((0x6813, 0x4770), (), True), ((0x4610, 0xF000, 0xF800, 0x4770), (), True), ((0x9200, 0x4770), (), True),
            ((0x4610, 0x4770), (), True), ((0x4610, 0xF7FF, 0xBFFE), (6,), True), ((0x5853, 0x4770), (), True),
            ((0x4770,), (), True), ((0x4610, 0x4770), (), False))
    return tuple(cc.followed(B, cc.trace(thumb(0x4A00, 0x3208, *u), 0, 4 + 2 * len(u), 2, 0, (), c, r)[3], claimed)
                 for u, c, r in uses)


def known_index(cc):
    """A register offset whose index K knows is exact on either side: stock ldr r2, =B; adds r2, #8; movs r0, #0;
    ldr r3, [r2, r0] against ours' [r2, #0], and stock's [r2, #8] against ours' movs r1, #0; ldr r3, [r2, r1]; then
    each with the movs before the ldr of B (slot_actions_take's order), the constant seeded from the entry."""
    pairs = (((0x4A03, 0x3208, 0x2000, 0x5813, 0x4770), (0x4A00, 0x3208, 0x6813, 0x4770)),
             ((0x4A03, 0x6893, 0x4770), (0x4A00, 0x3208, 0x2100, 0x5853, 0x4770)),
             ((0x2000, 0x4A03, 0x3208, 0x5813, 0x4770), (0x4A00, 0x3208, 0x6813, 0x4770)),
             ((0x4A03, 0x6893, 0x4770), (0x2100, 0x4A00, 0x3208, 0x5853, 0x4770)))
    out = []
    for theirs, ours in pairs:
        body, at = thumb(*ours), 2 * (ours[0] != 0x4A00)
        used = cc.trace(body, at, len(body), 2, 0, (), (), False, cc.consts_at(body, 0, len(body))[0].get(at))[3]
        out.append(cc.followed(B, used, stock_claims(cc, stock(*theirs))))
    return tuple(out)


def reverse_index(cc):
    """Stock ldr r1, =B; movs r0, #0; rsb r2, r0, #15; ldrb r2, [r1, r2] against ours ldr r1, =B; movs r0, #15; ldrb
    r2, [r1, r0]: both claim B + 15."""
    body = thumb(0x4900, 0x200F, 0x5C0A, 0x4770)
    claimed = stock_claims(cc, stock(0x4903, 0x2000, 0xF1C0, 0x020F, 0x5C8A, 0x4770))
    return cc.followed(B, cc.trace(body, 0, len(body), 1)[3], claimed)


def formed(cc, code):
    return sorted(w for w in cc.stock_forms(code, BASE, BASE, len(code)) if B <= w < B + 0x100)


def row_pointer(cc):
    """pair's pointer through an undefined symbol of kind 0 (STT_NOTYPE), as stock loads each: to a function row with
    bit 0, to a data row without."""
    check = cc.Check(b"", BASE, {"handler": (BASE + 0x100, 0x20, "p"), "buf": (B, 4, "data")}, [], {}, {})
    return [check.pair(None, ("sym", 0, cc.rfd0.Symbol(name, 0, 0, 0, False, False, 0), 0, 0), "f", set(), {v})[0]
            for name, v in (("handler", BASE + 0x101), ("buf", B))]


def budget_end(cc):
    """The walk over four instructions with a budget of two: where it ends."""
    saved, cc.WALK = cc.WALK, 2
    try:
        return cc.trace(stock(0x4803, 0x6841, 0x6881, 0x68C1, 0x4770), 0, 16, 0)[2]
    finally:
        cc.WALK = saved


FOLLOW_CASES = (
    ("F1 slot_state_request: adds 0x38 onto the reset string", reset_form, [BASE + 0x38]),
    ("F2 buffer_command: ldr r4, =B; b.n over a return; ldr r0, [r4, #12]",
     lambda cc: result(cc, stock(0x4C03, 0xE001, 0x2000, 0x4770, 0x68E0, 0x4770), B + 12), "R-a"),
    ("F3 one base, stock at +2, ours at +3", offset_apart, [(B + 3, 3, False)]),
    ("FORK cbz to adds r0, #8, else adds r0, #4; both reported",
     lambda cc: formed(cc, stock(0x4803, 0xB109, 0x3004, 0xE000, 0x3008, 0x4770)), [B, B + 4, B + 8]),
    ("CLOBBER ldr r0, =B; bl; ldr r1, [r0, #4]: nothing followed",
     lambda cc: formed(cc, stock(0x4803, 0xF000, 0xF800, 0x6841, 0x4770)), [B]),
    ("LOOP ldr r0, =B; 1: ldr r1, [r0, #4]; subs r2, #1; bne 1b: ends by its visited set",
     lambda cc: cc.trace(stock(0x4803, 0x6841, 0x3A01, 0xD1FC, 0x4770), 0, 16, 0)[:3], ({4}, {0}, None)),
    ("QUEUE a branch out of a loop's first round, where the index is known, before the next round",
     lambda cc: cc.trace(stock(0x4B03, 0x2100, 0x1858, 0xB112, 0x4611, 0xD1FB, 0x4770, 0x6881), 0, 16, 3)[3], {8}),
    ("TBB ldr r0, =B; cmp r1, #2; bcs; tbb [pc, r1]: r0 used past each of the two entries, not past the third byte",
     lambda cc: cc.trace(table(0x2902, 0xD208, 0xF001, b"\x02\x04\x06\x06"), 0, 28, 0)[3], {4, 8}),
    ("TBB cmp r1, #2; bhi: three entries",
     lambda cc: cc.trace(table(0x2902, 0xD808, 0xF001, b"\x02\x04\x06\x06"), 0, 28, 0)[3], {4, 8, 12}),
    ("TBH ldr r0, =B; cmp r1, #2; bcs; tbh [pc, r1, lsl #1]",
     lambda cc: cc.trace(table(0x2902, 0xD208, 0xF011, b"\x02\x00\x06\x00"), 0, 28, 0)[3], {4, 12}),
    ("TBB a compare of another register: nothing followed",
     lambda cc: cc.trace(table(0x2A02, 0xD208, 0xF001, b"\x02\x04\x06\x06"), 0, 28, 0)[3], set()),
    ("TBB K holds in the cases of a table",
     lambda cc: cc.consts_at(table(0x2902, 0xD208, 0xF001, b"\x02\x04\x06\x06", 0x2307), 0, 26)[0].get(16), {3: 7}),
    ("ORDER objects sorted whatever order they come in",
     lambda cc: cc.followed(B, [8, 4], {B + 4}), [(B + 4, 4, True), (B + 8, 8, False)]),
    ("BUDGET a walk past its budget names where it ended", budget_end, 6),
    ("STRIDE ours' stepped pointer against stock's base + stride*index, equal only where a use names it", stride,
     ([(B + 8, 8, True)],) * 5 + ([], [], [])),
    ("KREG a register offset whose index K knows is exact on either side", known_index, ([(B + 8, 8, True)],) * 4),
    ("RSB K folds rsb from a known constant: stock's 15 - 0 is ours' 15", reverse_index, [(B + 15, 15, True)]),
    ("PTR a row's pointer through an undefined untyped symbol: bit 0 for a function row, none for a data row",
     row_pointer, [BASE + 0x101, B]),
)


def result(cc, code, v, ours=(), size=None):
    """The rule const_check accepts v by: stock's function code[:size] at BASE, ours ldr r2, =v; ours; bx lr."""
    size = len(code) if size is None else size
    loaded, _ = cc.stock_constants(code, BASE, BASE, size)
    forms = cc.stock_forms(code, BASE, BASE, size)
    body = struct.pack(f"<{len(ours) + 2}HI", 0x4A00, *ours, 0x4770, v)
    got = cc.Check.accept(v, ("value", v, None, 0, 2), body, loaded, forms)
    return got[0] if got else None


def failures(cc):
    """A line per case of CASES whose rule differs, and per row of cc's tables no case names."""
    lines = [f"FAIL {row}: {what}: {got}, want {want}" for row, what, code, v, want, *ours in CASES
             if (got := result(cc, code, v, *ours)) != want]
    for what, code, size, ours, target, want in TABLE_CASES:
        tables = cc.stock_tables(code, BASE, BASE, len(code) if size is None else size)
        found, why = cc.pair_table(ours, target, tables)
        if (found if why is None else why) != want:
            lines.append(f"FAIL R-table: {what}: {found if why is None else why}, want {want}")
    lines += [f"FAIL follow: {what}: {got}, want {want}" for what, fn, want in FOLLOW_CASES if (got := fn(cc)) != want]
    named = {case[0] for case in CASES}
    lines += [f"FAIL {r[0]}: no case" for r in cc.WRITES16 + cc.WRITES32 if r[0] not in named]
    return lines


if __name__ == "__main__":
    bad = failures(const_check)
    total = len(CASES) + len(TABLE_CASES) + len(FOLLOW_CASES)
    print("\n".join(bad + [f"const_check_cases: {total} cases, {len(bad)} failed"]))
    sys.exit(1 if bad else 0)
