"""Self-test for census.py: synthetic placement rows, listings, data words, map lines, defsyms and outside.txt per
rule, own words, literal addresses in the link's objects (code per register shape, data words of ELF objects built
here, stock's .bss), stock's readers per shape and the readers a row leaves out, run() over stubs, main's exit, each
refusal, each mutant (the tool with one change) failing its case; no build, no subprocess (the real run: the census
record). usage: python3 -I -B firmware/motor/census_selftest.py; a line per failure, JUDGED (cases, mutants, own mutants
given vs judged) and a last line; exit 0 pass, 1 on a failure or a count of zero or short."""
import contextlib
import hashlib
import importlib.util
import io
import os
import pathlib
import shutil
import struct
import tempfile
from collections.abc import Callable

TOOL = pathlib.Path(__file__).with_name("census.py")
SHARED = ("parity.py", "placement.py", "gen_standins.py")
TABLE = {"fn_05000": 0x5000, "fn_06000": 0x6000, "fn_06020": 0x6020, "fn_07000": 0x7000}
HEAD = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant"
UNITS = (("fn_05000", 0x5000, "standin"), ("fn_06000", 0x6000, "group"), ("fn_07000", 0x7000, "standin"))
ROWS = [f"{u}\tf\t{a:#07x}\t0x40\t0x40\t0x0\t{k}\t-\t23" for u, a, k in UNITS]
PLACE = "\n".join([HEAD] + ROWS)
# Each stand-in reference rule: (address, mnemonic, operands) in address order, then the (unit, target, class, source)
# the census must find; fn_06000 is no stand-in, so its own code is not read.
CODE = {
    "call": ([(0x5000, "jal", "0x6000")], [("fn_06000", 0x6000, "call", "fn_05000 0x5000")]),
    "jump": ([(0x5000, "j", "0x7004")], [("fn_07000", 0x7004, "jump", "fn_05000 0x5000")]),
    "branch": ([(0x5000, "beqz", "a0, 0x7000")], [("fn_07000", 0x7000, "branch", "fn_05000 0x5000")]),
    "register call": ([(0x5000, "auipc", "t1, 0x1"), (0x5004, "jalr", "0x20(t1)")],
                      [("fn_06000", 0x6020, "call", "fn_05000 0x5004")]),
    "formed": ([(0x5000, "lui", "a5, 0x7"), (0x5004, "addi", "a5, a5, 0x10")],
               [("fn_07000", 0x7010, "formed", "fn_05000 0x5004")]),
    "store keeps": ([(0x5000, "lui", "a4, 0x7"), (0x5004, "sw", "a4, 0x0(a0)"), (0x5008, "addi", "a4, a4, 0x8")],
                    [("fn_07000", 0x7008, "formed", "fn_05000 0x5008")]),
    "call clobbers": ([(0x5000, "lui", "a5, 0x7"), (0x5004, "jal", "0x9000"), (0x5008, "addi", "a5, a5, 0x10")], []),
    "self": ([(0x5000, "j", "0x5010")], []),
    "C units": ([(0x6000, "jal", "0x7000")], []),
}
# An entry word at 4-byte alignment, one inside a span, a 2-aligned entry word, and a word in no unit.
WORDS = (0x6000).to_bytes(4, "little") + (0x6010).to_bytes(4, "little") + bytes(2) \
    + (0x7000).to_bytes(4, "little") + bytes(2) + (0x9000).to_bytes(4, "little")
DATA = [("fn_06000", 0x6000, "data", ".rodata.x 0x20000"), ("fn_06000", 0x6010, "data", ".rodata.x 0x20004"),
        ("fn_07000", 0x7000, "unaligned", ".rodata.x 0x2000a")]
MAP = """.text           0x0000000000003220    0x1a4fc
 .rodata.app_standin
                0x0000000000019a7c        0x4 app.o
 .rodata.other  0x0000000000019a80        0x8 other.o
.data           0x0000000020000000     0x2b30 load address 0x000000000001d71c
 .data.user1_standin
                0x0000000020000010       0x20 app.o
 .sbss.x        0x0000000020002b30        0x2 app.o"""
RAW = [(".rodata.app_standin", 0x19A7C, 0x19A7C, 0x4), (".data.user1_standin", 0x20000010, 0x1D72C, 0x20)]
# MAP with user1's 16-byte slot in place of its .data section: left out of the raw sections when it reads all zero.
SLOT_MAP = MAP.replace(" .data.user1_standin\n                0x0000000020000010       0x20 app.o",
                      " .srodata.user1_standin\n                0x0000000020000010       0x10 app.o")
SLOT_RAW = (".srodata.user1_standin", 0x20000010, 0x1D72C, 0x10)
REPORT = ["REF fn_06000 data 0x6000 entry fn_06000 from s 0x1", "REF fn_06000 data 0x6010 inside from s 0x2",
          "REF fn_06000 own 0x6014 inside from s 0x4", "REF fn_06000 call 0x6020 entry fn_06020 from s 0x3",
          "UNIT fn_06000 group 0x6000 0x40 raw 3: call 1 jump 0 branch 0 formed 0 data 2 unaligned 0 outside 0, "
          "inside 1, own 1",
          "REF fn_07000 own 0x7008 inside from s 0x5",
          "UNIT fn_07000 standin 0x7000 0x40 raw 0: call 0 jump 0 branch 0 formed 0 data 0 unaligned 0 outside 0, "
          "inside 0, own 1",
          "CRAW fn_06000 0x19a90 ro_b from .text.f+0x4",
          "READER un_b fn_06000 from 0x6000",
          "TOTAL units 2, without raw references: C 0 of 0, group 0 of 1, standin 1 of 1, grown 0 of 0, "
          "relocated 0 of 0; references call 1 jump 0 branch 0 formed 0 data 2 unaligned 0 outside 0; own 2; C raw 1; "
          "readers missing 1"]
# Stock's readers: a table (its rows off 0x20000, which the shapes' lui holds; hi_e at a 4 KiB start), stock's gp, per
# register shape a listing with the {row: {unit: pc}} the scan finds (units as TABLE, the app ending at 0x8000), and
# per rule found readers with the misses they leave.
READ_TABLE = [("pool_a", 0x20010, 8, "live", ("fn_06000",)), ("un_b", 0x20018, 8, "unread", ()),
              ("dd_c", 0x20020, 8, "dead", ("fn_05000",)), ("c_d", 0x20028, 8, "C", ()),
              ("hi_e", 0x21000, 8, "live", ("fn_06000",))]
READ_GP = 0x20800
SHAPES = {
    "reader gp": ([(0x6000, "lw", "a0, -0x7e8(gp)")], {"un_b": {"fn_06000": 0x6000}}),
    "reader base offset": ([(0x6000, "lui", "a5, 0x20"), (0x6004, "lw", "a0, 0x1c(a5)")],
                           {"un_b": {"fn_06000": 0x6004}}),
    "reader saved across call": ([(0x6000, "lui", "s2, 0x20"), (0x6004, "jal", "0x9000"),
                                  (0x6008, "addi", "a0, s2, 0x18")], {"un_b": {"fn_06000": 0x6008}}),
    "reader dropped at jump": ([(0x6000, "lui", "a5, 0x20"), (0x6004, "j", "0x6010"),
                                (0x6008, "addi", "a0, a5, 0x18")], {}),
    "reader unit start": ([(0x601C, "lui", "s2, 0x20"), (0x6020, "addi", "a0, s2, 0x18")], {}),
    "reader library": ([(0x9000, "lw", "a0, -0x7e8(gp)")], {}),
    "reader index": ([(0x6000, "lui", "a5, 0x20"), (0x6004, "add", "a5, a5, a0"), (0x6008, "lhu", "a0, 0x18(a5)")],
                     {"un_b": {"fn_06000": 0x6008}}),
    "reader lui alone": ([(0x6000, "lui", "a0, 0x21"), (0x6004, "jal", "0x9000")], {"hi_e": {"fn_06000": 0x6004}}),
    "reader lui base": ([(0x6000, "lui", "a5, 0x21"), (0x6004, "lw", "a0, 0x800(a5)"), (0x6008, "jal", "0x9000")],
                        {}),
    "reader lui spilled": ([(0x6000, "lui", "a5, 0x21"), (0x6004, "sw", "a5, 0x0(sp)")], {}),
    "reader lui jumped": ([(0x6000, "lui", "a1, 0x21"), (0x6004, "j", "0x6010"), (0x6008, "jal", "0x9000")], {}),
    "reader lui unit start": ([(0x601C, "lui", "a0, 0x21"), (0x6020, "jal", "0x9000")], {}),
    "reader lui tail": ([(0x6000, "lui", "a0, 0x21"), (0x6004, "jr", "t1")], {"hi_e": {"fn_06000": 0x6004}}),
}
RULES = {
    "reader missing": ({"dd_c": {"fn_06000": 0x6004}}, [("dd_c", "fn_06000", 0x6004)]),
    "reader present": ({"pool_a": {"fn_06000": 0x6000}}, []),
    "reader unread row": ({"un_b": {"fn_07000": 0x7000}}, [("un_b", "fn_07000", 0x7000)]),
    "reader C row": ({"c_d": {"fn_06000": 0x6000}}, []),
}
READ_LINES = ["pool_a\tfn_05000,fn_06000", "un_b\t-", "dd_c\t-", "c_d\t-", "hi_e\t-"]
STOCK_GP = [(0x373C, "auipc", "gp, 0x20000"), (0x3740, "addi", "gp, gp, -0x444")]
# C's raw addresses: a data table, gp, and per rule a listing of fn_06000's object (one section, addresses from 0)
# with the (unit, address, row, where) it finds: past ro_b's end, below its start, a relocated pair's zero fields, a
# table base plus an index (add, c.add, a copy), a row start held in a lui alone, an auipc's pc-relative value.
CRAW_TABLE = [("ro_b", 0x19A80, 0x100, "dead", ("fn_05000",)), ("pool", 0x1B000, 0x10, "live", ()),
              ("slot", 0x20000010, 0x20, "C", ())]
GP = 0x20000800
CRAW = {
    "c raw formed": ([(0x0, "lui", "a5, 0x1a"), (0x4, "addi", "a5, a5, -0x570")],
                     [("fn_06000", 0x19A90, "ro_b", ".text.f+0x4")]),
    "c raw load": ([(0x0, "lui", "a5, 0x1a"), (0x4, "lw", "a0, -0x570(a5)")],
                   [("fn_06000", 0x19A90, "ro_b", ".text.f+0x4")]),
    "c raw store": ([(0x0, "lui", "a5, 0x20000"), (0x4, "sw", "a0, 0x14(a5)")],
                    [("fn_06000", 0x20000014, "slot", ".text.f+0x4")]),
    "c raw gp": ([(0x0, "lw", "a0, -0x7f0(gp)")], [("fn_06000", 0x20000010, "slot", ".text.f+0x0")]),
    "c raw outside": ([(0x0, "lui", "a5, 0x1a"), (0x4, "addi", "a5, a5, -0x400")], []),
    "c raw below": ([(0x0, "lui", "a5, 0x10"), (0x4, "addi", "a5, a5, 0x4")], []),
    "c raw relocation": ([(0x0, "lui", "a5, 0x0"), (0x4, "addi", "a5, a5, 0x0"), (0x8, "lw", "a0, 0x4(a5)")], []),
    "c raw call clobbers": ([(0x0, "lui", "a5, 0x1a"), (0x4, "jal", "0x9000"), (0x8, "addi", "a5, a5, -0x570")], []),
    "c raw index": ([(0x0, "lui", "a5, 0x1a"), (0x4, "add", "a5, a5, a0"), (0x8, "lh", "a0, -0x570(a5)")],
                    [("fn_06000", 0x19A90, "ro_b", ".text.f+0x8")]),
    "c raw c.add": ([(0x0, "lui", "a5, 0x1a"), (0x4, "c.add", "a5, a0"), (0x6, "lw", "a0, -0x570(a5)")],
                    [("fn_06000", 0x19A90, "ro_b", ".text.f+0x6")]),
    "c raw copy": ([(0x0, "lui", "a5, 0x1a"), (0x4, "mv", "a4, a5"), (0x6, "lw", "a0, -0x570(a4)")],
                   [("fn_06000", 0x19A90, "ro_b", ".text.f+0x6")]),
    "c raw two bases": ([(0x0, "lui", "a5, 0x1a"), (0x4, "lui", "a4, 0x1"), (0x8, "add", "a5, a5, a4"),
                         (0xC, "lw", "a0, -0x570(a5)")], []),
    "c raw add drops": ([(0x0, "lui", "a5, 0x1a"), (0x4, "add", "a5, a0, a1"), (0x8, "lw", "a0, -0x570(a5)")], []),
    "c raw lui alone": ([(0x0, "lui", "a0, 0x1b"), (0x4, "jal", "0x100")],
                        [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui stored": ([(0x0, "lui", "a5, 0x1b"), (0x4, "sw", "a5, 0x0(a0)")],
                         [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui spilled": ([(0x0, "lui", "a5, 0x1b"), (0x4, "sw", "a5, 0x4(sp)")],
                          [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui indexed": ([(0x0, "lui", "a0, 0x1b"), (0x4, "add", "a0, a0, a1"), (0x8, "jal", "0x100")],
                          [("fn_06000", 0x1B000, "pool", ".text.f+0x8")]),
    "c raw lui tail": ([(0x0, "lui", "a0, 0x1b"), (0x4, "jr", "t1")], [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui jumped": ([(0x0, "lui", "a0, 0x1b"), (0x4, "j", "0x10")],
                         [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui jumped t": ([(0x0, "lui", "t1, 0x1b"), (0x4, "j", "0x10"), (0x8, "lw", "a0, 0x10(t1)")],
                           [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui tail t": ([(0x0, "lui", "t2, 0x1b"), (0x4, "jr", "t1")], [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui returned": ([(0x0, "lui", "a0, 0x1b"), (0x4, "ret", "")],
                           [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui copied": ([(0x0, "lui", "a5, 0x1b"), (0x4, "mv", "a0, a5"), (0x6, "jal", "0x100")],
                         [("fn_06000", 0x1B000, "pool", ".text.f+0x6")]),
    "c raw lui base": ([(0x0, "lui", "a5, 0x1b"), (0x4, "lw", "a0, 0x20(a5)"), (0x8, "jal", "0x100")], []),
    "c raw lui call clobbers": ([(0x0, "lui", "a0, 0x1b"), (0x4, "jal", "0x100"), (0x8, "jal", "0x200")],
                                [("fn_06000", 0x1B000, "pool", ".text.f+0x4")]),
    "c raw lui rewritten": ([(0x0, "lui", "a0, 0x1b"), (0x4, "auipc", "a0, 0x1c"), (0x8, "jal", "0x100")], []),
    "c raw auipc": ([(0x0, "auipc", "a0, 0x1b"), (0x4, "jal", "0x100")], []),
}
# Stock's .bss as its start-up clears it, and an address there in fn_06000's code.
BSS_RANGE = (0x20002B30, 0x20002F20)
BSS_CODE = [(0x0, "lui", "a4, 0x20003"), (0x4, "lw", "a0, -0x4c0(a4)")]


def elf_object(sections):
    """A 32-bit little-endian ELF object: the null section, sections as (name, type, flags, bytes, info), then the
    name table; info is a RELA section's target index."""
    names, heads, body = b"\0", [bytes(40)], b""
    for name, kind, flags, data, info in sections:
        heads.append(struct.pack("<10I", len(names), kind, flags, 0, 0x34 + len(body), len(data), 0, info, 4,
                                 12 if kind == 4 else 0))
        names += name.encode() + b"\0"
        body += data
    heads.append(struct.pack("<10I", len(names), 3, 0, 0, 0x34 + len(body), len(names) + 10, 0, 0, 1, 0))
    body += names + b".shstrtab\0"
    head = b"\x7fELF\x01\x01\x01" + bytes(9) + struct.pack("<HHIIIIIHHHHHH", 1, 0xF3, 1, 0, 0, 0x34 + len(body), 0,
                                                           0x34, 0, 0, 40, len(heads), len(heads) - 1)
    return head + body + b"".join(heads)


def words(*values):
    return b"".join(v.to_bytes(4, "little") for v in values)


def patched(raw, at, fmt, value):
    """raw with value packed at at."""
    out = bytearray(raw)
    struct.pack_into(fmt, out, at, value)
    return bytes(out)


# A data section with a raw word at 0 and 0x10 and three a relocation reaches (one at 4, one at 0xa over 8 and 0xc),
# then code, strings, an empty .bss, a section not allocated, and a short .sdata whose raw word sits 2-aligned (as in
# sys.h's packed types); a 2-aligned window across two words reads as their halves.
DATA_OBJECT = elf_object([
    (".data.x", 1, 3, words(0x19A90, 0x19A84, 0x19A88, 0x19A8C, 0x19A90), 0),
    (".rela.data.x", 4, 0x40, struct.pack("<IIiIIi", 4, 1, 0, 0xA, 1, 0), 1),
    (".text.f", 1, 6, words(0x19A90), 0),
    (".rodata.str1.1", 1, 0x32, words(0x19A90), 0),
    (".bss.y", 8, 3, b"", 0),
    (".comment", 1, 0, words(0x19A90), 0),
    (".sdata.z", 1, 3, b"\x01\x00" + words(0x19A90), 0),
])
DATA_WORDS = [("fn_06000", ".data.x", [(0x0, 0x19A90), (0xE, 0x9A900001), (0x10, 0x19A90)]),
              ("fn_06000", ".sdata.z", [(0x0, 0x9A900001), (0x2, 0x19A90)])]
DATA_CRAW = [("fn_06000", 0x19A90, "ro_b", ".data.x+0x0"), ("fn_06000", 0x19A90, "ro_b", ".data.x+0x10"),
             ("fn_06000", 0x19A90, "ro_b", ".sdata.z+0x2")]
# A named C raw hit: the entry, the hit it names, a hit at its site with another value and one elsewhere.
KNOWN_ENTRY = {("sdk", ".text.g+0x12", 0x20000000): "a bit equal to ctrl's start by chance"}
KNOWN_HIT = ("sdk", 0x20000000, "ctrl", ".text.g+0x12")
KNOWN_OTHERS = [("sdk", 0x20000004, "ctrl", ".text.g+0x12"), ("sdk", 0x20000000, "ctrl", ".text.g+0x20")]
KNOWN_LINE = "KNOWN sdk 0x20000000 ctrl from .text.g+0x12: a bit equal to ctrl's start by chance"
KNOWN_STALE = "STALE sdk 0x20000000 from .text.g+0x12: no C raw hit of this build"
# DATA_OBJECT's section headers start at its end less 9 headers; .data.x is header 1.
DATA_HEADS = len(DATA_OBJECT) - 9 * 40
DATA_REFUSED = {
    "data not elf": (b"junk" * 16, "is no 32-bit little-endian ELF"),
    "data headers cut": (DATA_OBJECT[:-8], "leave the file"),
    "data section past": (patched(DATA_OBJECT, DATA_HEADS + 40 + 20, "<I", 0x10000), "reaches past the file"),
    "data name": (patched(DATA_OBJECT, DATA_OBJECT.index(b"\0.data.x\0") + 1, "<B", 1), "is not printable"),
    "data header size": (patched(DATA_OBJECT, 0x2E, "<H", 0x20), "section header size 32"),
}
LOAD_MAP = ["LOAD fn_06000.o", "LOAD /tc/lib/libgcc.a", "LOAD data.o", "LOAD fn_06000.o", " .text 0x0 0x4 x.o"]
# Stock's start-up: gp, a decoy pair storing no zero, then WCH's .bss clear.
STOCK_START = [(0x373C, "auipc", "gp, 0x20000"), (0x3740, "addi", "gp, gp, -0x444"),
               (0x3744, "addi", "a0, gp, -0x10"), (0x3748, "addi", "a1, gp, -0x8"), (0x374C, "bgeu", "a0, a1, 0x3758"),
               (0x3750, "sw", "a1, 0x0(a0)"),
               (0x37A0, "addi", "a0, gp, -0x7c8"), (0x37A4, "addi", "a1, gp, -0x3d8"),
               (0x37A8, "bgeu", "a0, a1, 0x37b6"), (0x37AC, "sw", "zero, 0x0(a0)")]
OBJ_LISTING = """
x.o:\tfile format elf32-littleriscv

Disassembly of section .text.f_a:

00000000 <f_a>:
       0: 000007b7     \tlui\ta5, 0x0
       4: 8082         \tret

Disassembly of section .text.f_b:

00000000 <f_b>:
       0: 6485         \tlui\ts1, 0x1
"""
OBJ_CODE = [("fn_06000", ".text.f_a", [(0x0, "lui"), (0x4, "ret")]), ("fn_06000", ".text.f_b", [(0x0, "lui")])]
GP_LINE = "                0x0000000020000800                PROVIDE (__global_pointer$ = (. + 0x800))"
# run() over stubs: the map's objects (an archive between them), fn_06000's code with a literal into ro_b and one into
# stock's .bss, and the CRAW lines from it and from data.o's words; empty.o has nothing to read.
RUN_MAP = "\n".join(["LOAD fn_06000.o", "LOAD /tc/lib/libgcc.a", "LOAD data.o", "LOAD empty.o", GP_LINE])
RUN_CODE = [(0x0, "lui", "a5, 0x1a"), (0x4, "addi", "a5, a5, -0x570")] + [(a + 8, m, o) for a, m, o in BSS_CODE]
RUN_CRAW = ["CRAW fn_06000 0x19a90 ro_b from .text.f+0x4", "CRAW fn_06000 0x20002b40 stock_bss from .text.f+0xc",
            "CRAW data 0x19a90 ro_b from .data.x+0x0", "CRAW data 0x19a90 ro_b from .data.x+0x10",
            "CRAW data 0x19a90 ro_b from .sdata.z+0x2"]
RUN_JUDGED = "JUDGED C units 1 of 1; objects 2 of 3; data rows 2 of 2 over "
RUN_BSS = "; stock .bss 0x20002b30-0x20002f20"


def listed(rows):
    """rows (address, mnemonic, operands) as llvm-objdump lists them."""
    return "".join(f"    {a:x}: 00000000     \t{m}\t{o}\n" for a, m, o in rows)


def elf_image(base, data):
    """A 32-bit little-endian ELF executable loading data at base in one segment."""
    head = b"\x7fELF\x01\x01\x01" + bytes(9) + struct.pack("<HHIIIIIHHHHHH", 2, 0xF3, 1, base, 0x34, 0, 0, 0x34, 0x20,
                                                           1, 0, 0, 0)
    return head + struct.pack("<8I", 1, 0x54, base, base, len(data), len(data), 5, 4) + data
# fn_08000 relocated: its stock slot 0x8000 (span 0x20), its code linked at 0x9000.
RELOC_TABLE = {**TABLE, "fn_08000": 0x8000}
RELOCATED = f"{PLACE}\nfn_08000\tf\t0x09000\t0x20\t0x24\t0x20\trelocated\t{'ab' * 32}\t23"
RELOC_REPORT = ["REF fn_08000 data 0x8004 inside from s 0x6",
                "UNIT fn_08000 relocated 0x8000 0x20 raw 1: call 0 jump 0 branch 0 formed 0 data 1 unaligned 0 "
                "outside 0, inside 1, own 0",
                "TOTAL units 1, without raw references: C 0 of 0, group 0 of 0, standin 0 of 0, grown 0 of 0, "
                "relocated 0 of 1; references call 0 jump 0 branch 0 formed 0 data 1 unaligned 0 outside 0; own 0; "
                "C raw 0; readers missing 0"]
# fn_08000 grown over its 0x20 slot to 0x30, covering the start of fn_08020, which is relocated to 0x9000.
GROWN_TABLE = {**TABLE, "fn_08000": 0x8000, "fn_08020": 0x8020}
GROWN_ROW = "fn_08000\tf\t0x08000\t0x20\t0x30\t0x0\tgrown\t-\t23"
GROWN = f"{PLACE}\n{GROWN_ROW}\nfn_08020\tf\t0x09000\t0x20\t0x10\t0x10\trelocated\t{'ab' * 32}\t23"
# Words from 0x2fffc: one before the first table row, one in a row read by its unit alone (own), one in that row
# pointing into another unit, one in a row with a second reader, one running past a row its unit reads alone.
OWN_WORDS = b"".join(v.to_bytes(4, "little") for v in (0x6010, 0x6004, 0x7004, 0x6008, 0x600C))
OWN_TABLE = [("r1", 0x30000, 8, "live", ("fn_06000",)), ("r2", 0x30008, 4, "live", ("fn_06000", "fn_07000")),
             ("r3", 0x3000C, 2, "live", ("fn_06000",))]
OWN_REFS = [("fn_06000", 0x6010, "data", ".rodata.t 0x2fffc"), ("fn_06000", 0x6004, "own", ".rodata.t 0x30000"),
            ("fn_07000", 0x7004, "data", ".rodata.t 0x30004"), ("fn_06000", 0x6008, "data", ".rodata.t 0x30008"),
            ("fn_06000", 0x600C, "data", ".rodata.t 0x3000c")]
# Per real data table: where fn_0f010's 16-word switch table sits and the unit's address (span 0x138 on both).
REAL_OWN = {"data.tsv": (0x1BC6C, 0xF010), "data_022.tsv": (0x1BC88, 0xF03C)}
DATA_PLACED = "sin_lut\tsin_lut\t0x1a388\t0x1000\t0x1000\t0x0\tdata\t-\t23"
OUTSIDE_HEAD = "address\tsize\twhat\tsource"

MUTANTS = {
    "call": ('CALLS = ("jal", "c.jal")', 'CALLS = ("c.jal",)', "call"),
    "jump": ('JUMPS = ("j", "c.j")', 'JUMPS = ("c.j",)', "jump"),
    "branch": ('if t is not None and t & parity.JUMP:\n        return ("call"',
               'if t is not None and t & parity.JUMP and x.mn[0] != "b":\n        return ("call"', "branch"),
    "register call": ("dest = held.get(base)", "dest = None", "register call"),
    "formed": ('if t is not None and x.mn == "addi":', "if False:", "formed"),
    "store keeps": ("if x.mn in parity.STORES:\n                continue", "if False:\n                continue",
                    "store keeps"),
    "call clobbers": ("hit = reach(held, x)\n            if x.mn in CALLS + REGISTER_CALLS:\n                for r in "
                      "parity.CLOBBERED:", "hit = reach(held, x)\n            if x.mn in CALLS + REGISTER_CALLS:\n"
                      "                for r in ():", "call clobbers"),
    "self": ("if row.address <= target < row.address + row.span:", "if False:", "self"),
    "C units": ('if row.kind != "standin":', "if False:", "C units"),
    "data": ('"data" if a % 4 == 0 else "unaligned"', '"unaligned"', "data"),
    "unaligned": ("address + size - 3, 2):", "address + size - 3, 4):", "unaligned"),
    "raw bytes": ("if raw is None:", "if False:", "raw bytes missing"),
    "raw object": ('if member != "app.o":', "if False:", "raw sections"),
    "raw load": ("lma = a if load is None else load + a - vma", "lma = a", "raw sections"),
    "zero check": (" and not any(data)", "", "raw zero slot"),
    "zero name": ("if sec == ZERO_SLOT and data", "if data", "raw zero slot"),
    "inside": ('(f"entry {entries[ref.target]}" if ref.target in entries else "inside")',
               '(f"entry {entries.get(ref.target)}")', "report"),
    "outside": ('refs += [Ref(r.unit, a, "outside", found[3]) for r in hits]', "refs += []", "outside"),
    "outside alone": ("if not hits:", "if False:", "outside alone"),
    "outside image": ("if not (lo <= a and size and a + size <= hi):", "if False:", "outside off image"),
    "outside twice": ("if a in seen:", "if False:", "outside twice"),
    "outside shape": (r'\t([ -~]+)\t([ -~]+)$")', r'\t([ -~]+)\t([ -~]+)")', "outside shape"),
    "outside header": ("if not lines or lines[0] != OUTSIDE_HEADER:", "if not lines:", "outside header"),
    "placement header": ("if not lines or lines[0] != parity.PLACE_HEADER:", "if not lines:", "placement header"),
    "placement shape": ('(?:23|22)$")', '(?:23|22)")', "placement shape"),
    "placement table": (' or m[5] != "relocated" and stock != linked:', ":", "placement off table"),
    "placement overlap": ("if a.address + a.span > b.address:", "if False:", "placement overlap"),
    "defsym number": ('if m[1].startswith("0x"):', "if False:", "numeric defsym"),
    "defsym shape": ('|0x[0-9a-f]+)$")', '|0x[0-9a-f]+)")', "defsym shape"),
    "stale map": ("parity.check_link(elf_time, map_time)", "elf_time = map_time", "stale map"),
    "unknown image": ("lay = parity.layout(stock)", "lay = next(iter(parity.LAYOUTS.values()))", "unknown image"),
    "own": ('kind = "own" if readers == (dest.unit,) else', 'kind = "data" if readers == (dest.unit,) else', "own"),
    "own other unit": ("readers == (dest.unit,)", "len(readers) == 1", "own other unit"),
    "own second reader": ("readers == (dest.unit,)", "dest.unit in readers", "own second reader"),
    "own edge": ("a + 4 <= lows[k] + table[k][2]", "a < lows[k] + table[k][2]", "own edge"),
    "own before": ("if k >= 0 and a + 4", "if a + 4", "own before"),
    "own raw": ('raw = [ref for ref in found if ref.kind != "own"]', "raw = found", "report"),
    "own without": ("without[row.kind] += not raw", "without[row.kind] += not found", "report"),
    "placement data rows": ("        if parity.DATA_PLACE_ROW.match(line):\n            continue\n", "",
                            "placement data rows"),
    "table refused": ("except place.Refused as e:", "except ValueError as e:", "table refused"),
    "data layout": ("if data_lay is None:", "if False:", "data layout"),
    "c raw kind": ('[row.unit for row in rows if row.kind != "standin"]', "[row.unit for row in rows]",
                   "c raw stand-in"),
    "c raw range": ("if k >= 0 and at < lows[k] + table[k][2] else None", "if k >= 0 else None", "c raw outside"),
    "c raw before": ("if k >= 0 and at < lows[k]", "if at < lows[k]", "c raw below"),
    "c raw domain": ('[*table, (BSS, lo, hi - lo, "bss", ())]', "table", "c raw bss"),
    "object sections": ("zip(parts[1::2], parts[2::2])", "zip(parts[1:2], parts[2:3])", "object sections"),
    "object copy": ('"--triple=riscv32", parity.MATTR, str(copy)))', '"--triple=riscv32", parity.MATTR, str(out)))',
                    "read objects"),
    "object newer": ("if made > elf_time:", "if False:", "read objects newer"),
    "object sum": ('lines.append(f"{hashlib.sha256(raw).hexdigest()}  {name}.o\\n")', 'lines.append(f"{name}.o\\n")',
                   "read objects"),
    "object words": ("words += object_data(name, raw)", "words += []", "read objects"),
    "c raw stores": ("m = parity.MEM.match(f[-1])\n        if not", "m = None\n        if not", "c raw store"),
    "c raw gp": ('held, bare = {"gp": gp}, {}', "held, bare = {}, {}", "c raw gp"),
    "c raw exit": ("return 1 if bad else 0", "return 0", "c raw exit"),
    "c raw clobbers": ("            hits = accessed(held, bare, x, False)\n            forget(held, x)\n",
                       "            hits = accessed(held, bare, x, False)\n", "c raw call clobbers"),
    "c raw stock": ("hits = accessed(held, bare, x, False)", "hits = accessed(held, bare, x, True)",
                    "c raw lui spilled"),
    "copy carry": ("            held[f[0]] = bases[0]\n", "            pass\n", "c raw index"),
    "copy mv": ('COPIES = ("add", "c.add", "mv", "c.mv")', 'COPIES = ("add", "c.add", "c.mv")', "c raw copy"),
    "copy c.add": ('(f if x.mn == "c.add" else f[1:])', "f[1:]", "c raw c.add"),
    "copy one base": ("if len(bases) == 1:", "if bases:", "c raw two bases"),
    "copy drops": ("        held.pop(f[0], None)\n        if len(bases)", "        if len(bases)", "c raw add drops"),
    "lui judged": ('or x.mn in ("lui", "c.lui", "auipc") else found', 'or x.mn == "auipc" else found',
                   "c raw lui base"),
    "auipc alone": ('or x.mn in ("lui", "c.lui", "auipc") else found', 'or x.mn in ("lui", "c.lui") else found',
                    "c raw auipc"),
    "passed call": ("return parity.ARGS if mn in CALLS + REGISTER_CALLS + REGISTER_JUMPS else ()", "return ()",
                    "c raw lui alone"),
    "passed tail": ("if not stock and mn in JUMPS + REGISTER_JUMPS:", "if not stock and mn in JUMPS:",
                    "c raw lui tail t"),
    "passed jump": ("if not stock and mn in JUMPS + REGISTER_JUMPS:", "if not stock and mn in REGISTER_JUMPS:",
                    "c raw lui jumped"),
    "passed clobbered": ("        return parity.CLOBBERED\n", "        return parity.ARGS\n", "c raw lui jumped t"),
    "passed store": ('return () if stock and f[-1].endswith("(sp)") else f[:1]', "return ()", "c raw lui stored"),
    "passed spill": ('return () if stock and f[-1].endswith("(sp)") else f[:1]',
                     'return () if f[-1].endswith("(sp)") else f[:1]', "c raw lui spilled"),
    "passed ret": ('    if mn == "ret":\n        return ("a0", "a1")\n', "", "c raw lui returned"),
    "bare lui": ("        bare[f[0]] = t\n", "        pass\n", "c raw lui alone"),
    "bare used": ("    if used:\n        bare.pop(used[0], None)\n", "", "c raw lui base"),
    "bare rewritten": ('    bare.pop(f[0], None)\n    if x.mn in ("lui"', '    if x.mn in ("lui"',
                       "c raw lui rewritten"),
    "bare copy": ("        if kept:\n            bare[f[0]] = kept[0]\n", "", "c raw lui copied"),
    "bare add": ("if len(sources) == 1 else []", 'if len(sources) == 1 and x.mn in ("mv", "c.mv") else []',
                 "c raw lui indexed"),
    "bare forget": ("            forget(bare, x)\n", "", "c raw lui call clobbers"),
    "reader lui judged": ('or x.mn in ("lui", "c.lui", "auipc") else found', 'or x.mn == "auipc" else found',
                          "reader lui base"),
    "reader lui passed": ("return parity.ARGS if mn in CALLS + REGISTER_CALLS + REGISTER_JUMPS else ()", "return ()",
                          "reader lui alone"),
    "reader passed tail": ("CALLS + REGISTER_CALLS + REGISTER_JUMPS else ()", "CALLS + REGISTER_CALLS else ()",
                           "reader lui tail"),
    "reader passed spill": ('return () if stock and f[-1].endswith("(sp)") else f[:1]', "return f[:1]",
                            "reader lui spilled"),
    "reader passed jump": ("if not stock and mn in JUMPS + REGISTER_JUMPS:", "if mn in JUMPS + REGISTER_JUMPS:",
                           "reader lui jumped"),
    "reader stock": ("hits = accessed(held, bare, x, True)", "hits = accessed(held, bare, x, False)",
                     "reader lui spilled"),
    "reader bare forget": ("        forget(held, x)\n        forget(bare, x)\n        j =",
                           "        forget(held, x)\n        j =", "reader lui jumped"),
    "reader bare reset": ("            held, bare = {}, {}\n", "            held = {}\n", "reader lui unit start"),
    "data elf": ('if raw[:6] != b"\\x7fELF\\x01\\x01":', "if False:", "data not elf"),
    "data header size": ("if size < 0x28 or strings >= count:", "if strings >= count:", "data header size"),
    "data extent": ("    if off + n > len(raw):\n", "    if False:\n", "data section past"),
    "data name": ("if not (label and label.isascii() and label.isprintable()):", "if not label:", "data name"),
    "data type": ("if kind != SHT_PROGBITS or not", "if not", "data words"),
    "data alloc": ("or not flags & SHF_ALLOC or", "or", "data words"),
    "data code": ("flags & (SHF_EXECINSTR | SHF_STRINGS)", "flags & SHF_STRINGS", "data words"),
    "data strings": ("flags & (SHF_EXECINSTR | SHF_STRINGS)", "flags & SHF_EXECINSTR", "data words"),
    "data relocations": ("            if kind == SHT_RELA:\n", "            if False:\n", "data words"),
    "data reach": ("range(a - 3, a + 4)", "range(a, a + 1)", "data words"),
    "data craw": ("if (row := row_of(lows, table, value)) is not None]", "if False]", "c raw data"),
    "linked loads": ("map(LOADED.fullmatch, loads) if m", "map(LOADED.fullmatch, loads[:1]) if m", "linked objects"),
    "linked odd": ('if odd := [f for f in loads if not (LOADED.fullmatch(f) or f.endswith(".a"))]:', "if odd := []:",
                   "linked odd"),
    "data step": ("for a in range(0, n - 3, 2)", "for a in range(0, n - 3, 4)", "data words"),
    "judged bss": ("; stock .bss 0x{bss[0]:x}-0x{bss[1]:x}\")", "\")", "run wiring"),
    "linked none": ("    if not found:\n        raise parity.Refused(\"mot.map loads no object\")\n", "",
                    "linked objects"),
    "bss zero": (' and d == "zero,0x0(a0)"', "", "stock bss"),
    "domain overlap": ("if lo >= hi or any(a < hi and lo < a + n for _, a, n, _, _ in table):", "if lo >= hi:",
                       "c raw domain refused"),
    "domain empty": ("if lo >= hi or any(", "if any(", "c raw domain refused"),
    "objects code": ("{name for name, _, ins in code if ins} | ", "", "judged objects"),
    "objects words": (" | {name for name, _, found in words if found}", "", "judged objects"),
    "run craw": ("found = c_refs(code, domain, global_pointer(map_lines)) + c_data_refs(words, domain)", "found = []",
                 "run wiring"),
    "run data words": (" + c_data_refs(words, domain)", "", "run wiring"),
    "run domain": ("found = c_refs(code, domain,", "found = c_refs(code, data_table,", "run wiring"),
    "run stale counted": ("+ len(stale) + bad", "+ bad", "run wiring"),
    "run stale printed": ("lines[-1:-1] = known + stale", "lines[-1:-1] = known", "run wiring"),
    "known off": ("why = known.get((o, w, a))", "why = None", "known craw"),
    "known value": ("why = known.get((o, w, a))", "why = known.get((o, w, next(iter(known))[2]))", "known other value"),
    "known seen": ("seen.add((o, w, a))", "pass", "known craw"),
    "known stale": ("for o, w, a in known if (o, w, a) not in seen]", "for o, w, a in known if False]", "known stale"),
    "run objects": ("names = linked_objects(map_lines)", "names = units", "run wiring"),
    "run stamp": (' objects {objects_sum} llvm-objdump', " llvm-objdump", "run wiring"),
    "run judged objects": ("+ shortfall(o_given, o_judged) ", "", "run wiring"),
    "run elf time": ("= read_objects(names, out, scratch, elf_time)", "= read_objects(names, out, scratch, 1e12)",
                     "run newer object"),
    "reader gp seed": ('        held.setdefault("gp", gp)\n', "", "reader gp"),
    "reader base offset": ("return found if t is None or x.mn in",
                           'return found if t is None or x.mn[0] == "l" or x.mn in',
                           "reader base offset"),
    "forget saved": ("        for r in parity.CLOBBERED:\n            held.pop(r, None)", "        held.clear()",
                     "reader saved across call"),
    "forget jumps": ('CALLS + REGISTER_CALLS + JUMPS + REGISTER_JUMPS + ("ret",)', "CALLS + REGISTER_CALLS",
                     "reader dropped at jump"),
    "reader unit start": ("        if x.addr in names:\n            held, bare = {}, {}\n", "", "reader unit start"),
    "reader library": (" and x.addr < app_end:", ":", "reader library"),
    "reader missing": ("if unit not in readers]", "if False]", "reader missing"),
    "reader present": ("if unit not in readers]", "if True]", "reader present"),
    "reader C row": ('if state != "C"\n', "if True\n", "reader C row"),
    "readers format": ("or '-'}", "or ''}", "readers format"),
    "stock gp addi": ('if x.mn == "addi" and x.ops.replace', 'if x.mn == "auipc" and x.ops.replace', "stock gp"),
    "judged units": ("if unit in listed)", "if True)", "judged units"),
    "judged listed": ("objects if ins}", "objects}", "judged units"),
    "shortfall zero": ("given == 0 or judged < given", "judged < given", "shortfall"),
    "shortfall less": ("given == 0 or judged < given", "given == 0", "shortfall"),
    "gp once": ("if len(found) != 1:\n        raise parity.Refused(f\"mot.map sets", "if not found:\n        raise "
                "parity.Refused(f\"mot.map sets", "gp line"),
    "relocated kind": ('"grown", "relocated")', '"grown")', "placement relocated"),
    "grown kind": ('"standin", "grown",', '"standin",', "placement grown"),
    "kind skipped": ("if m[5] not in KINDS:\n            raise", "if m[5] not in KINDS:\n            continue\n"
                     "            raise", "unknown kind"),
    "grown span": ('if m[5] != "relocated" and (m[5] == "grown") != (size > span):', "if False:", "grown span"),
    "grown inside": ("if inside := [r.unit", "if inside := [] and [r.unit", "grown inside"),
    "relocated slot": ("Row(m[1], stock,", "Row(m[1], linked,", "placement relocated"),
    "relocated table": ("if stock is None or ", "if ", "placement relocated"),
    "relocated total": ("for k in KINDS)", 'for k in KINDS if k != "relocated")', "relocated report"),
}
# The selftest's own count's mutants: each text is split in two literals so that it occurs once in this file.
OWN_MUTANTS = {
    "count zero": ("not given or " "judged < given", "judged < given"),
    "count short": ("not given or " "judged < given", "not given"),
    "count exit": ("1 if problems or " "short else 0", "1 if problems else 0"),
}


def load(path):
    """Import a copy of the tool from path (it loads the parity.py beside it)."""
    spec = importlib.util.spec_from_file_location(f"census_{abs(hash(str(path)))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def refused(tool, says, fn, *args):
    """Whether fn(*args) refuses, with says in its reason."""
    try:
        fn(*args)
    except tool.parity.Refused as e:
        return says in str(e)
    return False


def code(tool, listing):
    rows = tool.placement(PLACE, TABLE)
    ins = [tool.parity.Insn(a, "0000", m, o) for a, m, o in listing]
    return [tuple(r) for r in tool.code_refs(ins, rows, [r.address for r in rows])]


def outside(tool, body):
    return tool.outside("\n".join([OUTSIDE_HEAD] + body), 0x3000, 0x8000, tool.placement(PLACE, TABLE))


def craw(tool, listing):
    return tool.c_refs([("fn_06000", ".text.f", [tool.parity.Insn(a, "0000", m, o) for a, m, o in listing])],
                       CRAW_TABLE, GP)


def objects_case(tool, scratch, elf_time):
    """read_objects() over an out dir holding fn_06000.o (DATA_OBJECT, its mtime 1e9) with mot.elf's mtime elf_time,
    llvm-objdump's call replaced by OBJ_LISTING: its two sections listed from its copy in scratch, its data words, the
    sum of its line, and fn_07000 refused; or the Refused's text. The call is put back."""
    out, work, seen = scratch / f"objects_{elf_time}", scratch / f"objects_{elf_time}_scratch", []
    out.mkdir()
    work.mkdir()
    (out / "fn_06000.o").write_bytes(DATA_OBJECT)
    os.utime(out / "fn_06000.o", (1e9, 1e9))

    def listing(*args):
        seen.append(args[-1])
        return OBJ_LISTING
    taken, tool.parity.call = tool.parity.call, listing
    try:
        code, data, total = tool.read_objects(["fn_06000"], out, work, elf_time)
        line = f"{hashlib.sha256(DATA_OBJECT).hexdigest()}  fn_06000.o\n"
        return ([(u, s, [(x.addr, x.mn) for x in ins]) for u, s, ins in code] == OBJ_CODE and data == DATA_WORDS
                and total == hashlib.sha256(line.encode()).hexdigest()[:16] and seen == [str(work / "fn_06000.o")]
                and (work / "fn_06000.o").read_bytes() == DATA_OBJECT
                and refused(tool, "fn_07000.o", tool.read_objects, ["fn_07000"], out, work, elf_time))
    except tool.parity.Refused as e:
        return str(e)
    finally:
        tool.parity.call = taken


def run_wiring(tool, scratch, newer):
    """run() over an out dir holding fn_06000.o (RUN_CODE), data.o (DATA_OBJECT) and empty.o, with stock's tables (data
    table CRAW_TABLE), its listing (STOCK_START) and llvm-objdump stubbed: (lines, bad), or the Refused's text; newer:
    data.o written after mot.elf. What is stubbed is put back."""
    out = scratch / f"run_{newer}"
    out.mkdir()
    for name, raw in (("fn_06000", elf_object([(".text.f", 1, 6, bytes(16), 0)])), ("data", DATA_OBJECT),
                      ("empty", elf_object([]))):
        (out / f"{name}.o").write_bytes(raw)
        os.utime(out / f"{name}.o", (1e9, 1e9 + 20 if newer and name == "data" else 1e9))
    for name, raw in (("mot.elf", elf_image(0x3000, bytes(0x40))), ("mot.map", RUN_MAP.encode()),
                      ("placement.tsv", PLACE.encode()), ("outside.txt", OUTSIDE_HEAD.encode()), ("defsyms.txt", b""),
                      ("stock.bin", b"stock")):
        (out / name).write_bytes(raw)
    for name in ("mot.elf", "mot.map"):
        os.utime(out / name, (1e9, 1e9 + 10))

    def call(*args):
        if args[1:] == ("--version",):
            return "LLVM version 23.1.5"
        if args[-1].endswith("/fn_06000.o"):
            return f"\nDisassembly of section .text.f:\n\n{listed(RUN_CODE)}"
        return ""
    taken = (tool.stock_tables, tool.stock_listing, tool.OUTSIDE, tool.DEFSYMS, tool.parity.call)
    tool.stock_tables = lambda _: (b"data", CRAW_TABLE, TABLE, 0x8000)
    tool.stock_listing = lambda *_: listed(STOCK_START)
    tool.OUTSIDE, tool.DEFSYMS, tool.parity.call = out / "outside.txt", out / "defsyms.txt", call
    try:
        return tool.run(out / "stock.bin", out)
    except tool.parity.Refused as e:
        return str(e)
    finally:
        tool.stock_tables, tool.stock_listing, tool.OUTSIDE, tool.DEFSYMS, tool.parity.call = taken


def wiring_case(tool, scratch):
    """run_wiring()'s CRAW lines, a STALE line per KNOWN_CRAW entry (no stub holds one), the objects' sum in the stamp,
    the JUDGED line (empty.o not judged, stock's .bss span) and the count."""
    found = run_wiring(tool, scratch, False)
    if isinstance(found, str):
        return False
    lines, bad = found
    sums = "".join(f"{hashlib.sha256((scratch / 'run_False' / f'{n}.o').read_bytes()).hexdigest()}  {n}.o\n"
                   for n in ("fn_06000", "data", "empty"))
    stale = sum(1 for line in lines if line.startswith("STALE "))
    return ([line for line in lines if line.startswith("CRAW ")] == RUN_CRAW and stale == len(tool.KNOWN_CRAW) > 0
            and f" objects {hashlib.sha256(sums.encode()).hexdigest()[:16]} llvm-objdump " in lines[0]
            and sum(1 for line in lines if line.startswith(RUN_JUDGED) and line.endswith(RUN_BSS)) == 1
            and bad == len(RUN_CRAW) + 1 + stale)


def shape(tool, listing):
    ins = [tool.parity.Insn(a, "0000", m, o) for a, m, o in listing]
    return tool.stock_readers(ins, READ_TABLE, READ_GP, TABLE, 0x8000)


def exit_case(tool):
    """main's exit over a run that finds one C raw address and over one that finds none; run is put back."""
    taken, codes = tool.run, []
    try:
        for found in (1, 0):
            tool.run = lambda _stock, _out, found=found: (["x"], found)
            with contextlib.redirect_stdout(io.StringIO()):
                codes.append(tool.main(["census.py", "stock", "out"]))
    finally:
        tool.run = taken
    return codes == [1, 0]


def own_refs(tool):
    rows = tool.placement(PLACE, TABLE)
    at = tool.parity.reader([(0x2FFFC, OWN_WORDS)])
    return [tuple(r) for r in tool.data_refs([(".rodata.t", 0x2FFFC, 0x2FFFC, len(OWN_WORDS))], at, rows,
                                             [r.address for r in rows], OWN_TABLE)]


def real_own(tool, name):
    """Whether 16 words in fn_0f010's switch table row of a real data table, each pointing into fn_0f010, are own."""
    base, unit = REAL_OWN[name]
    rows = tool.placement(f"{HEAD}\nfn_0f010\tf\t{unit:#07x}\t0x138\t0x138\t0x0\tstandin\t-\t23", {"fn_0f010": unit})
    words = b"".join((unit + 4 * k).to_bytes(4, "little") for k in range(16))
    table = tool.table_rows(TOOL.with_name(name).read_text())
    refs = tool.data_refs([(".rodata.app_standin_b", base, base, len(words))], tool.parity.reader([(base, words)]),
                          rows, [unit], table)
    return [r.kind for r in refs] == ["own"] * 16


def run_case(tool, scratch, skew, says):
    """run() over an out dir whose mot.map lies skew seconds from mot.elf and a stock image of no layout."""
    out = scratch / f"out_{skew}"
    out.mkdir()
    for name in ("mot.elf", "mot.map"):
        (out / name).write_bytes(b"x")
    os.utime(out / "mot.map", (1e9, 1e9 + skew))
    os.utime(out / "mot.elf", (1e9, 1e9))
    (scratch / "stock.bin").write_bytes(b"not a stock image")
    return refused(tool, says, tool.run, scratch / "stock.bin", out)


def layout_case(tool, scratch):
    """run() refusing a stock image parity.py takes but gen_standins.py has no layout for; parity's check is put
    back."""
    taken = tool.parity.layout
    tool.parity.layout = lambda _: next(iter(tool.parity.LAYOUTS.values()))
    try:
        return run_case(tool, scratch, 1, "has no layout")
    finally:
        tool.parity.layout = taken


def checks(tool, scratch):
    """Each case by name: a function true when the tool passes it."""
    out: dict[str, Callable[[], object]] = {name: (lambda listing=listing, want=want: code(tool, listing) == want)
                                             for name, (listing, want) in CODE.items()}
    rows = tool.placement(PLACE, TABLE)
    starts = [r.address for r in rows]
    at = tool.parity.reader([(0x20000, WORDS)])
    refs = [tool.Ref("fn_06000", 0x6000, "data", "s 0x1"), tool.Ref("fn_06000", 0x6010, "data", "s 0x2"),
            tool.Ref("fn_06000", 0x6020, "call", "s 0x3"), tool.Ref("fn_06000", 0x6014, "own", "s 0x4"),
            tool.Ref("fn_07000", 0x7008, "own", "s 0x5")]
    out.update({
        "data": lambda: [tuple(r) for r in tool.data_refs([(".rodata.x", 0x20000, 0x20000, len(WORDS))], at, rows,
                                                          starts, [])] == DATA,
        "unaligned": lambda: ("fn_07000", 0x7000, "unaligned", ".rodata.x 0x2000a") in
        [tuple(r) for r in tool.data_refs([(".rodata.x", 0x20000, 0x20000, len(WORDS))], at, rows, starts, [])],
        "raw bytes missing": lambda: refused(tool, "is not in mot.elf's segments", tool.data_refs,
                                             [(".rodata.x", 0x20000, 0x20000, 0x40)], at, rows, starts, []),
        "own": lambda: own_refs(tool) == OWN_REFS,
        "own before": lambda: OWN_REFS[0] in own_refs(tool),
        "own other unit": lambda: OWN_REFS[2] in own_refs(tool),
        "own second reader": lambda: OWN_REFS[3] in own_refs(tool),
        "own edge": lambda: OWN_REFS[4] in own_refs(tool),
        "own real table": lambda: all(real_own(tool, name) for name in REAL_OWN),
        "table refused": lambda: refused(tool, "data table", tool.table_rows, "object\taddress\tsize\n"),
        "placement data rows": lambda: [r.unit for r in tool.placement(f"{PLACE}\n{DATA_PLACED}", TABLE)]
        == [u for u, _, _ in UNITS],
        "raw sections": lambda: tool.raw_sections(MAP.splitlines(), lambda _, n: bytes(n)) == RAW,
        "raw zero slot": lambda: tool.raw_sections(SLOT_MAP.splitlines(), lambda _, n: bytes(n)) == RAW[:1] and all(
            tool.raw_sections(SLOT_MAP.splitlines(), read) == RAW[:1] + [SLOT_RAW]
            for read in (lambda _, n: bytes(n - 1) + b"\x01", lambda _, n: None)),
        "report": lambda: tool.report(rows[1:], refs, [], [], TABLE, [("fn_06000", 0x19A90, "ro_b", ".text.f+0x4")],
                                      [("un_b", "fn_06000", 0x6000)]) == REPORT,
        **{name: (lambda listing=listing, want=want: shape(tool, listing) == want)
           for name, (listing, want) in SHAPES.items()},
        **{name: (lambda found=found, want=want: tool.missing_readers(READ_TABLE, found) == want)
           for name, (found, want) in RULES.items()},
        "readers format": lambda: tool.reader_lines(READ_TABLE, {"pool_a": {"fn_06000": 1, "fn_05000": 2}})
        == READ_LINES,
        "judged units": lambda: tool.judged_units([("fn_06000", ".text.f", [tool.parity.Insn(0, "0000", "nop", "")])],
                                                  ["fn_06000"]) == (1, 1)
        and tool.judged_units([("fn_06000", ".text.f", [])], ["fn_06000"]) == (1, 0),
        "shortfall": lambda: (tool.shortfall(0, 0), tool.shortfall(3, 2), tool.shortfall(3, 3)) == (1, 1, 0),
        "stock gp": lambda: tool.stock_gp([tool.parity.Insn(a, "0000", m, o) for a, m, o in STOCK_GP]) == 0x200032F8
        and refused(tool, "sets no gp", tool.stock_gp, []),
        **{name: (lambda listing=listing, want=want: craw(tool, listing) == want)
           for name, (listing, want) in CRAW.items()},
        "c raw exit": lambda: exit_case(tool),
        "c raw stand-in": lambda: tool.c_units(rows) == ["fn_06000"],
        "c raw bss": lambda: [r[1:] for r in tool.c_refs(
            [("fn_06000", ".text.f", [tool.parity.Insn(a, "0000", m, o) for a, m, o in BSS_CODE])],
            tool.c_domain(CRAW_TABLE, BSS_RANGE), GP)] == [(0x20002B40, "stock_bss", ".text.f+0x4")],
        "c raw domain refused": lambda: tool.c_domain(CRAW_TABLE, BSS_RANGE)[-1] == ("stock_bss", 0x20002B30, 0x3F0,
                                                                                     "bss", ())
        and refused(tool, "is empty or holds", tool.c_domain, CRAW_TABLE, (0x20000000, 0x20000020))
        and refused(tool, "is empty or holds", tool.c_domain, CRAW_TABLE, (0x20002B30, 0x20002B30)),
        "stock bss": lambda: tool.stock_bss([tool.parity.Insn(a, "0000", m, o) for a, m, o in STOCK_START],
                                            0x200032F8) == BSS_RANGE
        and refused(tool, "clears no .bss", tool.stock_bss,
                    [tool.parity.Insn(a, "0000", m, o) for a, m, o in STOCK_START[:-1]], 0x200032F8),
        "data words": lambda: tool.object_data("fn_06000", DATA_OBJECT) == DATA_WORDS,
        **{name: (lambda raw=raw, says=says: refused(tool, says, tool.object_data, "fn_06000", raw))
           for name, (raw, says) in DATA_REFUSED.items()},
        "c raw data": lambda: tool.c_data_refs(DATA_WORDS, CRAW_TABLE) == DATA_CRAW,
        "known craw": lambda: tool.known_craw([KNOWN_HIT, *KNOWN_OTHERS], KNOWN_ENTRY) == (KNOWN_OTHERS, [KNOWN_LINE],
                                                                                         []),
        "known other value": lambda: tool.known_craw(KNOWN_OTHERS, KNOWN_ENTRY) == (KNOWN_OTHERS, [], [KNOWN_STALE]),
        "known stale": lambda: tool.known_craw([], KNOWN_ENTRY) == ([], [], [KNOWN_STALE]),
        "linked objects": lambda: tool.linked_objects(LOAD_MAP) == ["fn_06000", "data"]
        and refused(tool, "loads no object", tool.linked_objects, LOAD_MAP[1:2]),
        "linked odd": lambda: refused(tool, "'/obj/fn_07000.o', neither an object", tool.linked_objects,
                                      [*LOAD_MAP, "LOAD /obj/fn_07000.o"]),
        "judged objects": lambda: tool.judged_objects(
            [("a", ".text", [tool.parity.Insn(0, "0000", "nop", "")]), ("c", ".text", [])],
            [("b", ".data", [(0, 1)]), ("c", ".data", [])], ["a", "b", "c"]) == (3, 2),
        "object sections": lambda: [(u, s, [(x.addr, x.mn) for x in ins])
                                    for u, s, ins in tool.object_code("fn_06000", OBJ_LISTING)] == OBJ_CODE,
        "read objects": lambda: objects_case(tool, scratch, 1e9 + 10) is True,
        "read objects newer": lambda: objects_case(tool, scratch, 1e9 - 1) == "fn_06000.o is newer than mot.elf: "
                                                                           "not the object its link read",
        "run wiring": lambda: wiring_case(tool, scratch),
        "run newer object": lambda: run_wiring(tool, scratch, True) == "data.o is newer than mot.elf: not the object "
                                                                       "its link read",
        "placement relocated": lambda: tool.placement(RELOCATED, RELOC_TABLE)[-1]
        == tool.Row("fn_08000", 0x8000, 0x20, 0x24, "relocated")
        and refused(tool, "fn_08000 is not at its table address", tool.placement, RELOCATED, TABLE),
        "relocated report": lambda: tool.report(tool.placement(RELOCATED, RELOC_TABLE)[-1:],
                                                [tool.Ref("fn_08000", 0x8004, "data", "s 0x6")], [], [], RELOC_TABLE,
                                                [], []) == RELOC_REPORT,
        "placement grown": lambda: tool.placement(GROWN, GROWN_TABLE)[-2:]
        == [tool.Row("fn_08000", 0x8000, 0x20, 0x30, "grown"), tool.Row("fn_08020", 0x8020, 0x20, 0x10, "relocated")],
        "grown span": lambda: refused(tool, "fn_08000 is grown within its span", tool.placement,
                                      GROWN.replace("0x20\t0x30\t0x0\tgrown", "0x20\t0x20\t0x0\tgrown"), GROWN_TABLE)
        and refused(tool, "fn_05000 is grown within its span, or standin over it", tool.placement,
                    PLACE.replace("0x05000\t0x40\t0x40", "0x05000\t0x40\t0x50"), TABLE),
        "grown inside": lambda: refused(tool, "fn_08020 starts inside fn_08000's grown code", tool.placement,
                                        f"{PLACE}\n{GROWN_ROW}\nfn_08020\tf\t0x08020\t0x20\t0x10\t0x10\tC\t-\t23",
                                        GROWN_TABLE),
        "unknown kind": lambda: refused(tool, "fn_08000's kind 'inert' is not one of C, group, standin, grown, "
                                        "relocated", tool.placement,
                                        f"{PLACE}\nfn_08000\tf\t0x08000\t0x20\t0x20\t0x0\tinert\t-\t23", GROWN_TABLE),
        "gp line": lambda: tool.global_pointer([GP_LINE]) == GP and refused(tool, "not once", tool.global_pointer, [])
        and refused(tool, "not once", tool.global_pointer, [GP_LINE, GP_LINE]),
        "outside": lambda: [tuple(r) for r in outside(tool, ["0x5000\t0x4\tentry\tdoc"])[0]]
        == [("fn_05000", 0x5000, "outside", "entry")],
        "outside alone": lambda: outside(tool, ["0x3000\t0x4\tentry\tdoc"])
        == ([], ["OUTSIDE 0x3000 0x4 entry: no unit (doc)"]),
        "outside off image": lambda: refused(tool, "is not inside the image", outside, tool, ["0x2000\t0x4\tx\ty"])
        and refused(tool, "is not inside the image", outside, tool, ["0x7ffe\t0x4\tx\ty"]),
        "outside twice": lambda: refused(tool, "is listed twice", outside, tool,
                                         ["0x5000\t0x4\tx\ty", "0x5000\t0x2\tx\ty"]),
        "outside shape": lambda: refused(tool, "is not address, size", outside, tool, ["0x5000\t0x4\tx\ty\textra"]),
        "outside header": lambda: refused(tool, "the first line", tool.outside, "address\tsize\n0x5000\t0x4\tx\ty",
                                          0x3000, 0x8000, rows),
        "placement header": lambda: refused(tool, "the first line", tool.placement, "x\n" + ROWS[0], TABLE),
        "placement shape": lambda: refused(tool, "is not unit, label", tool.placement,
                                           HEAD + "\n" + ROWS[0] + "\tjunk", TABLE),
        "placement off table": lambda: refused(tool, "is not at its table address", tool.placement, PLACE,
                                               {**TABLE, "fn_05000": 0x5002}),
        "placement overlap": lambda: refused(tool, "reaches into", tool.placement,
                                             PLACE.replace("0x05000\t0x40\t", "0x05000\t0x1010\t"), TABLE),
        "numeric defsym": lambda: refused(tool, "pins a stock address", tool.defsyms, "a=f_5000\nb=0x5000"),
        "defsym shape": lambda: refused(tool, "is not name=symbol", tool.defsyms, "a=f_5000 x"),
        "defsym names": lambda: tool.defsyms("hal_adc_read=f_5284\nfwc_step=f_918e") is None,
        "stale map": lambda: run_case(tool, scratch, 1000, "is not of the link"),
        "unknown image": lambda: run_case(tool, scratch, 0, "neither mot_023"),
        "data layout": lambda: layout_case(tool, scratch),
    })
    return out


def cases(tool, scratch):
    """The names of the cases tool fails (a case that raises fails), the cases given and the cases judged."""
    table, failed, judged = checks(tool, scratch), [], 0
    for name, passes in table.items():
        try:
            if not passes():
                failed.append(name)
        except Exception:
            failed.append(name)
        judged += 1
    return failed, len(table), judged


def tally(what, given, judged):
    """'<what> N given, N judged' and 1 when none was given or fewer were judged, else 0."""
    return f"{what} {given} given, {judged} judged", 1 if not given or judged < given else 0


def verdict(problems, counts):
    """The JUDGED line over counts and the exit: 1 on a problem or on a count of zero or short, else 0."""
    short = sum(bad for _, bad in counts)
    return "JUDGED " + "; ".join(text for text, _ in counts), 1 if problems or short else 0


def own_count(tally_of, verdict_of):
    """Whether verdict_of passes full counts and fails a problem, a count of zero and a short count."""
    full = tally_of("cases", 2, 2)
    return (full == ("cases 2 given, 2 judged", 0) and verdict_of([], [full]) == ("JUDGED cases 2 given, 2 judged", 0)
            and verdict_of(["x"], [full])[1] == 1 and verdict_of([], [full, tally_of("mutants", 0, 0)])[1] == 1
            and verdict_of([], [tally_of("mutants", 2, 1)])[1] == 1)


def own_problems(scratch):
    """The own case's and own mutants' problems and the own mutants run: the case passes this file's tally and
    verdict and fails each mutant's copy of this file."""
    problems, ran = ([] if own_count(tally, verdict) else ["selftest fails own count"]), 0
    own = pathlib.Path(__file__).read_text()
    for k, (name, (old, new)) in enumerate(OWN_MUTANTS.items()):
        if own.count(old) != 1:
            problems.append(f"own mutant {name}: {old!r} is not in the selftest once")
            continue
        ran += 1
        copy = scratch / f"own_{k}.py"
        copy.write_text(own.replace(old, new))
        module = load(copy)
        if own_count(module.tally, module.verdict):
            problems.append(f"own mutant {name} passes own count")
    return problems, ran


def main():
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-mot-census-selftest-", dir=base))
    problems, given, judged, ran, own_ran = [], 0, 0, 0, 0
    try:
        (scratch / "tool").mkdir()
        failed, given, judged = cases(load(TOOL), scratch / "tool")
        problems += [f"tool fails {name}" for name in failed]
        for name in SHARED:
            shutil.copy(TOOL.with_name(name), scratch / name)
        source = TOOL.read_text()
        for k, (name, (old, new, case)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            ran += 1
            copy = scratch / f"mutant_{k}.py"
            copy.write_text(source.replace(old, new))
            work = scratch / copy.stem
            work.mkdir()
            if case not in cases(load(copy), work)[0]:
                problems.append(f"mutant {name} passes {case}")
        own, own_ran = own_problems(scratch)
        problems += own
    finally:
        shutil.rmtree(scratch)
    line, rc = verdict(problems, [tally("cases", given, judged), tally("mutants", len(MUTANTS), ran),
                                  tally("own mutants", len(OWN_MUTANTS), own_ran)])
    for problem in problems:
        print(problem)
    print(line)
    print("selftest", "FAIL" if rc else "pass", f"({len(MUTANTS)} mutants)")
    return rc


if __name__ == "__main__":
    raise SystemExit(main())
