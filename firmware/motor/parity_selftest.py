"""Self-test for parity.py: synthetic listings, link maps and instruction pairs per rule, each refusal, and each mutant
(a copy of the tool with one change) failing the case named for it. No build and no subprocess; the real run is the
proof against a parity record (firmware/README.md, "Compare with Creality's").
usage: python3 firmware/motor/parity_selftest.py; prints a line per failure, JUDGED (cases, mutants, own mutants given vs
judged) and a last line; exit 0 pass, 1 on a failure or a count of zero or short.
"""
import collections
import hashlib
import importlib.util
import os
import pathlib
import shutil
import struct
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("parity.py")
SHA_023 = "92ff31301827406519ccad899125aa7895eeaefef240713b5543011bb7675826"
SHA_022 = "67b364a627c1609727a8add8237ed8e602326997af1866b34f88c7412198b3f7"

ADDR_OURS = [(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
             (0x3808, "0047a503", "lw", "a0, 0x4(a5)"), (0x380C, "00016717", "auipc", "a4, 0x16"),
             (0x3810, "0f0000ef", "jal", "0x12700")]
ADDR_STOCK = [(0x3800, "0001b7b7", "lui", "a5, 0x1b"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
              (0x3808, "0087a503", "lw", "a0, 0x8(a5)"), (0x380C, "00016717", "auipc", "a4, 0x16"),
              (0x3810, "1f0000ef", "jal", "0x12800")]
# ADDR_OURS' moved numbers resolved: rows j and k named alike by our input sections, lib's code with stock's bytes.
LIB = bytes(range(16))
ADDR_SECS = ((0x12700, 0x10, ".text.lib", "lib_a-lib.o"), (0x1A010, 0x4, ".rodata.j", "tab.o"),
             (0x1A014, 0x4, ".rodata.k", "tab.o"))
ADDR_ROWS = ((0x1B010, 0x8, "j"), (0x1B018, 0x4, "k"))
# One formed value: ours 0x1a100, stock's 0x1b200 in its row r; the cases give the sections, bytes and objects.
VAL_OURS = [(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "10078793", "addi", "a5, a5, 0x100")]
VAL_STOCK = [(0x3800, "0001b7b7", "lui", "a5, 0x1b"), (0x3804, "20078793", "addi", "a5, a5, 0x200")]
VAL_ROW = ((0x1B200, 0x4, "r"),)
VAL_NOTE = "ours 0x3804 addi a5, a5, 0x100 | stock 0x3804 addi a5, a5, 0x200"
POOL_OTHER = ((0x1A100, 0x8, ".rodata.pool", "fn_04000.o"),)
CST4, STR1 = (True, False, 4), (True, True, 1)
DATA_TEXT = ("object\taddress\tsize\tstate\treaders\nsin_lut\t0x1a388\t0x1000\tC\t-\n"
             "const_19a7c\t0x19a7c\t0x4\tlive\tfn_06392\n")
# llvm-readelf -S -s -r --wide's form: the NULL row, an empty .text, a constant and a string pool, an unallocated
# section past the bytes (not refused); the pool's own symbol names nothing, .LC1 offset 1, a relocation offset 2.
READELF = """There are 5 section headers, starting at offset 0x0:
  [Nr] Name              Type            Address  Off    Size   ES Flg Lk Inf Al
  [ 0]                   NULL            00000000 000000 000000 00      0   0  0
  [ 1] .text             PROGBITS        00000000 000034 000000 00  AX  0   0  2
  [ 2] .rodata.f.cst4 PROGBITS 00000000 000034 000004 04  AM  0   0  4
  [ 3] .rodata.f.str1.1 PROGBITS 00000000 000038 000003 01 AMS  0   0  1
  [ 4] .comment          PROGBITS        00000000 00003b 000010 01  MS  0   0  1
Relocation section '.rela.text' at offset 0x0 contains 1 entries:
 Offset     Info    Type                Sym. Value  Symbol's Name + Addend
00000010  0000021a R_RISCV_HI20           00000000   .rodata.f.str1.1 + 2
Symbol table '.symtab' contains 2 entries:
   Num:    Value  Size Type    Bind   Vis       Ndx Name
     2: 00000000     0 SECTION LOCAL  DEFAULT     3 .rodata.f.str1.1
     3: 00000001     0 NOTYPE  LOCAL  DEFAULT     3 .LC1
"""
LISTING = "Disassembly of section .text:\n\n00003000 <.text>:\n    3000: 4501         \tc.li\ta0, 0x0\n"
LISTING_SUM = hashlib.sha256(LISTING.removeprefix("Disassembly of section").encode()).hexdigest()
OBJ_BYTES = bytes(0x34) + b"\1\2\3\4" + b"ab\0"
# A pc-relative address one page apart, completed by an addi: ours 0x19810, stock's 0x1a810.
AUIPC = ([(0x3800, "00016717", "auipc", "a4, 0x16"), (0x3804, "01070713", "addi", "a4, a4, 0x10")],
         [(0x3800, "00017717", "auipc", "a4, 0x17"), (0x3804, "01070713", "addi", "a4, a4, 0x10")])
# A register's upper part lost before any completion.
LEAVES = ([(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "4785", "li", "a5, 0x1")],
          [(0x3800, "0001b7b7", "lui", "a5, 0x1b"), (0x3804, "4785", "li", "a5, 0x1")])
# One register renaming (s0-s2 rotated, a rodata base renamed and moved) with a 4-byte form against a 2-byte one: the
# branch's target address moves, its instruction index stays.
RA_OURS = [(0x3800, "87018493", "addi", "s1, gp, -0x790"), (0x3804, "842a", "mv", "s0, a0"),
           (0x3806, "00049783", "lh", "a5, 0x0(s1)"), (0x380A, "c391", "beqz", "a5, 0x380e"),
           (0x380C, "3c7e", "lhu", "a5, 0x3e(s0)"), (0x380E, "00095683", "lhu", "a3, 0x0(s2)"),
           (0x3812, "0001d737", "lui", "a4, 0x1d"), (0x3816, "2a872787", "flw", "fa5, 0x2a8(a4)")]
RA_STOCK = [(0x3800, "87018413", "addi", "s0, gp, -0x790"), (0x3804, "892a", "mv", "s2, a0"),
            (0x3806, "00041783", "lh", "a5, 0x0(s0)"), (0x380A, "c399", "beqz", "a5, 0x3810"),
            (0x380C, "03e95783", "lhu", "a5, 0x3e(s2)"), (0x3810, "2096", "lhu", "a3, 0x0(s1)"),
            (0x3812, "0001cf37", "lui", "t5, 0x1c"), (0x3816, "9c8f2787", "flw", "fa5, -0x638(t5)")]
RA_ONTO = ([(0x3800, "842a", "mv", "s0, a0"), (0x3802, "84ae", "mv", "s1, a1")],
           [(0x3800, "892a", "mv", "s2, a0"), (0x3802, "892e", "mv", "s2, a1")])
RA_MNEMONIC = ([(0x3800, "842a", "mv", "s0, a0"), (0x3802, "00041783", "lh", "a5, 0x0(s0)")],
               [(0x3800, "892a", "mv", "s2, a0"), (0x3802, "00095783", "lhu", "a5, 0x0(s2)")])
RA_LINES = ["DIFF  ours 0x3800 stock 0x3800    8 insns fn_03800.o:init ours 0x3800 addi s1, gp, -0x790"
            " | stock 0x3800 addi s0, gp, -0x790", "RA    ours 0x3800 fn_03800.o:init map a4>t5 s0>s2 s1>s0 s2>s1"]
# A relaxed unit: ours' call takes 4 bytes, stock's 2, so stock's branch names its target 2 bytes lower, the same
# instruction.
RELAX_OURS = [(0x3800, "8cbff0ef", "jal", "0x5000"), (0x3804, "c119", "beqz", "a0, 0x3808"),
              (0x3806, "4505", "li", "a0, 0x1"), (0x3808, "8082", "ret", "")]
RELAX_STOCK = [(0x3800, "2001", "jal", "0x5000"), (0x3802, "c111", "beqz", "a0, 0x3806"),
               (0x3804, "4505", "li", "a0, 0x1"), (0x3806, "8082", "ret", "")]
PAIRS = {
    "bytes": ([(0x3800, "4505", "li", "a0, 0x1")], [(0x3800, "4505", "li", "a0, 0x1")], ("BYTES", "")),
    "relax in function": (RELAX_OURS, RELAX_STOCK, ("ADDR", "relax 1")),
    "relax immediate": (RELAX_OURS, RELAX_STOCK[:2] + [(0x3804, "4509", "li", "a0, 0x2")] + RELAX_STOCK[3:],
                        ("DIFF", "ours 0x3806 li a0, 0x1 | stock 0x3804 li a0, 0x2")),
    "relax store": (RELAX_OURS[:2] + [(0x3806, "c10c", "sw", "a1, 0x4(a0)")] + RELAX_OURS[3:],
                    RELAX_STOCK[:2] + [(0x3804, "c50c", "sw", "a1, 0x8(a0)")] + RELAX_STOCK[3:],
                    ("DIFF", "ours 0x3806 sw a1, 0x4(a0) | stock 0x3804 sw a1, 0x8(a0)")),
    "relax branch": (RELAX_OURS, RELAX_STOCK[:1] + [(0x3802, "c109", "beqz", "a0, 0x3804")] + RELAX_STOCK[2:],
                     ("DIFF", "ours 0x3804 beqz a0, 0x3808 | stock 0x3802 beqz a0, 0x3804")),
    "addr": (ADDR_OURS, ADDR_STOCK, ("ADDR", "")),
    "app address": ([(0x3800, "000057b7", "lui", "a5, 0x5")], [(0x3800, "000067b7", "lui", "a5, 0x6")],
                    ("DIFF", "ours 0x3800 lui a5, 0x5 | stock 0x3800 lui a5, 0x6")),
    "app call": ([(0x3800, "8cbff0ef", "jal", "0x5000")], [(0x3800, "8d3ff0ef", "jal", "0x5004")],
                 ("DIFF", "ours 0x3800 jal 0x5000 | stock 0x3800 jal 0x5004")),
    "store offset": ([(0x3800, "00f52223", "sw", "a5, 0x4(a0)")], [(0x3800, "00f52423", "sw", "a5, 0x8(a0)")],
                     ("DIFF", "ours 0x3800 sw a5, 0x4(a0) | stock 0x3800 sw a5, 0x8(a0)")),
    "relax": ([(0x3800, "8cbff0ef", "jal", "0x5000")], [(0x3800, "2001", "jal", "0x5000")], ("ADDR", "relax 1")),
    "compressed": ([(0x3800, "8cbff0ef", "jal", "0x5000")], [(0x3800, "2001", "c.jal", "0x5000")],
                   ("ADDR", "relax 1")),
    "mnemonic": ([(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "00b50533", "add", "a0, a0, a1")],
                 [(0x3800, "0001b7b7", "lui", "a5, 0x1b"), (0x3804, "40b50533", "sub", "a0, a0, a1")],
                 ("DIFF", "ours 0x3804 add a0, a0, a1 | stock 0x3804 sub a0, a0, a1")),
    "short stock": ([(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "8082", "ret", "")],
                    [(0x3800, "4505", "li", "a0, 0x1")], ("DIFF", "ours 0x3802 ret  | stock end")),
}
JUDGE_OURS = [(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "8082", "ret", ""),
              (0x3804, "00b50533", "add", "a0, a0, a1"), (0x3808, "8082", "ret", "")]
JUDGE_STOCK = [(0x3900, "4505", "li", "a0, 0x1"), (0x3902, "8082", "ret", ""),
               (0x3904, "40b50533", "sub", "a0, a0, a1"), (0x3908, "8082", "ret", ""), (0x390A, "8082", "ret", "")]
JUDGE_FUNCS = [(0x3800, 4, "fn_03800.o:alpha"), (0x3804, 4, "fn_03804.o:beta"), (0x3808, 2, "fn_03808.o:gamma"),
               (0x380A, 6, "fn_0380a.o:hole")]
JUDGE_LINES = [
    "BYTES ours 0x3800 stock 0x3900    2 insns fn_03800.o:alpha ",
    "DIFF  ours 0x3804 stock 0x3904    1 insns fn_03804.o:beta ours 0x3804 add a0, a0, a1 | stock 0x3904 sub a0, a0, a1",
    "BYTES ours 0x3808 stock 0x3908    1 insns fn_03808.o:gamma ",
]
PTR_FUNCS = [(0x3800, 0x16, "fn_03800.o:init")]
PTR_SWAP = ([(0x3800, "000047b7", "lui", "a5, 0x4"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
             (0x3808, "c51c", "sw", "a5, 0x8(a0)"), (0x380A, "000047b7", "lui", "a5, 0x4"),
             (0x380E, "02078793", "addi", "a5, a5, 0x20"), (0x3812, "c55c", "sw", "a5, 0xc(a0)"),
             (0x3814, "8082", "ret", "")],
            [(0x3800, "000047b7", "lui", "a5, 0x4"), (0x3804, "02078793", "addi", "a5, a5, 0x20"),
             (0x3808, "c51c", "sw", "a5, 0x8(a0)"), (0x380A, "000047b7", "lui", "a5, 0x4"),
             (0x380E, "01078793", "addi", "a5, a5, 0x10"), (0x3812, "c55c", "sw", "a5, 0xc(a0)"),
             (0x3814, "8082", "ret", "")])
PTR_RODATA = ([(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
               (0x3808, "c51c", "sw", "a5, 0x8(a0)"), (0x380A, "8082", "ret", "")],
              [(0x3800, "0001b7b7", "lui", "a5, 0x1b"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
               (0x3808, "c51c", "sw", "a5, 0x8(a0)"), (0x380A, "8082", "ret", "")])
PTR_ARG = ([(0x3800, "00004537", "lui", "a0, 0x4"), (0x3804, "01050513", "addi", "a0, a0, 0x10"),
            (0x3808, "000045b7", "lui", "a1, 0x4"), (0x380C, "02058593", "addi", "a1, a1, 0x20"),
            (0x3810, "8cbff0ef", "jal", "0x12650"), (0x3814, "8082", "ret", "")],
           [(0x3800, "00004537", "lui", "a0, 0x4"), (0x3804, "02050513", "addi", "a0, a0, 0x20"),
            (0x3808, "000045b7", "lui", "a1, 0x4"), (0x380C, "01058593", "addi", "a1, a1, 0x10"),
            (0x3810, "8cbff0ef", "jal", "0x12650"), (0x3814, "8082", "ret", "")])
PTR_ORDER = ([(0x3800, "00004537", "lui", "a0, 0x4"), (0x3804, "01050513", "addi", "a0, a0, 0x10"),
              (0x3808, "8cbff0ef", "jal", "0x12650"), (0x380C, "00004537", "lui", "a0, 0x4"),
              (0x3810, "02050513", "addi", "a0, a0, 0x20"), (0x3814, "8cbff0ef", "jal", "0x12650")],
             [(0x3800, "00004537", "lui", "a0, 0x4"), (0x3804, "02050513", "addi", "a0, a0, 0x20"),
              (0x3808, "8cbff0ef", "jal", "0x12650"), (0x380C, "00004537", "lui", "a0, 0x4"),
              (0x3810, "01050513", "addi", "a0, a0, 0x10"), (0x3814, "8cbff0ef", "jal", "0x12650")])
PTR_LINE = "PTR   ours 0x3800 stock 0x3800 {:4} insns fn_03800.o:init ours {} | stock {}"
JUDGE_TABLE = {"fn_03800": 0x3900, "fn_03804": 0x3904, "fn_03808": 0x3908, "fn_0380a": 0x390A}
PTR_TABLE = {"fn_03800": 0x3800}
# Stock's size, another instruction count (sys_adc_cal 0xbc72, 69 against 70): beta must pair at its own start.
MIX = ([(0x3800, 6, "fn_03800.o:alpha"), (0x3806, 2, "fn_03806.o:beta")],
       [(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "0001a7b7", "lui", "a5, 0x1a"), (0x3806, "8082", "ret", "")],
       [(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "4785", "li", "a5, 0x1"), (0x3804, "4789", "li", "a5, 0x2"),
        (0x3806, "8082", "ret", "")], {"fn_03800": 0x3800, "fn_03806": 0x3806})
# A compressed call plus one more stock instruction in the same bytes: counting ours would hide it as ADDR (relax).
TAIL = ([(0x3800, 4, "fn_03800.o:alpha"), (0x3804, 2, "fn_03804.o:beta")],
        [(0x3800, "8cbff0ef", "jal", "0x5000"), (0x3804, "8082", "ret", "")],
        [(0x3800, "2001", "c.jal", "0x5000"), (0x3802, "0001", "c.nop", ""), (0x3804, "8082", "ret", "")],
        {"fn_03800": 0x3800, "fn_03804": 0x3804})
# alpha shorter than stock's, its zero fill before beta (placement.tsv): beta pairs from its own start.
FILL_FUNCS = [(0x3800, 2, "fn_03800.o:alpha"), (0x3804, 2, "fn_03804.o:beta")]
FILL_OURS = [(0x3800, "8082", "ret", ""), (0x3802, "0000", "c.unimp", ""), (0x3804, "8082", "ret", "")]
FILL_STOCK = [(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "8082", "ret", ""), (0x3804, "8082", "ret", "")]
FILL_TABLE = {"fn_03800": 0x3800, "fn_03804": 0x3804}
PLACE = ("unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant\n"
         f"fn_03800\talpha\t0x03800\t0x4\t0x2\t0x2\tC\t{'ab' * 32}\t23\n"
         "fn_03804\tbeta\t0x03804\t0x2\t0x2\t0x0\tstandin\t-\t23\n")
FILL_ROW = ("fn_03800", 0x3800, 2, 2)
PLACE_DATA = "tab_a\ttab_a\t0x1a000\t0x8\t0x8\t0x0\tdata\t-\t23\n"
# fn_03806 relocated: linked at 0x5000, after the app (which these rows end at 0x5000), its 6-byte stock slot all fill.
PLACE_MOVED = f"fn_03806\tgamma\t0x05000\t0x6\t0x4\t0x6\trelocated\t{'ab' * 32}\t23\n"
MOVED_TABLE = {**FILL_TABLE, "fn_03806": 0x3806}
MOVED_ROW = ("fn_03806", 0x5000, 4, 6, 6)
GROWN_TABLE = {"fn_03800": 0x3800, "fn_03804": 0x3804, "fn_03808": 0x3808}
GROWN_HEAD = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant\n"
GROWN_ALPHA = f"fn_03800\talpha\t0x03800\t0x4\t0x6\t0x0\tgrown\t{'ab' * 32}\t23\n"
# alpha grows 2 bytes into beta's slot; beta, relocated to 0x5000, keeps the 2 bytes after alpha's code as its fill.
GROWN_PLACE = (GROWN_HEAD + GROWN_ALPHA + f"fn_03804\tbeta\t0x05000\t0x4\t0x4\t0x2\trelocated\t{'ab' * 32}\t23\n"
               f"fn_03808\tgamma\t0x03808\t0x4\t0x4\t0x0\tC\t{'ab' * 32}\t23\n")
GROWN_ROWS = ([], [("fn_03804", 0x5000, 4, 4, 2)], [("fn_03800", 0x3800, 4)])
GROWN_FUNCS = [(0x3800, 4, "fn_03800.o:alpha"), (0x3804, 2, "fn_03800.o:alpha_tail")]
# beta (fn_03802) moved to 0x5000: alpha's stock part ends at beta's start, gamma's starts at its own, beta pairs with
# its slot; ours has a c.nop more in alpha, so a stock part cut by count instead of by beta's start reads stock's li.
BOUND_TABLE = {"fn_03800": 0x3800, "fn_03802": 0x3802, "fn_03806": 0x3806}
BOUNDS = [0x3800, 0x3802, 0x3806]
BOUND_FUNCS = [(0x3800, 4, "fn_03800.o:alpha"), (0x3804, 2, "fn_03806.o:gamma")]
BOUND_OURS = [(0x3800, "8082", "ret", ""), (0x3802, "0001", "c.nop", ""), (0x3804, "8082", "ret", "")]
BOUND_STOCK = [(0x3800, "8082", "ret", ""), (0x3802, "4505", "li", "a0, 0x1"), (0x3804, "8082", "ret", ""),
               (0x3806, "8082", "ret", "")]
BOUND_MOVED = ([(0x5000, 4, "fn_03802.o:beta")], [(0x5000, "4505", "li", "a0, 0x1"), (0x5002, "8082", "ret", "")])
# init stores, passes and calls the moved beta: 0x5000 in ours, its stock address 0x3804 in stock's.
HOME = {0x5000: 0x3804}
HOME_OURS = [(0x3800, "00005537", "lui", "a0, 0x5"), (0x3804, "00050513", "addi", "a0, a0, 0x0"),
             (0x3808, "c588", "sw", "a0, 0x8(a1)"), (0x380a, "7f70106f", "jal", "0x5000"), (0x380e, "8082", "ret", "")]
HOME_STOCK = [(0x3800, "00004537", "lui", "a0, 0x4"), (0x3804, "80450513", "addi", "a0, a0, -0x7fc"),
              (0x3808, "c588", "sw", "a0, 0x8(a1)"), (0x380a, "ffbff06f", "jal", "0x3804"), (0x380e, "8082", "ret", "")]
# Two functions of one unit with an instruction between them: stock's part follows by count, so none is skipped.
MOVED_SPANS = ((0x5000, 8, 0x3A04), (0x5010, 8, 0x3B00))
SAME_FUNCS = [(0x3800, 2, "fn_03800.o:alpha"), (0x3804, 2, "fn_03800.o:beta")]
SAME = [(0x3800, "8082", "ret", ""), (0x3802, "0001", "c.nop", ""), (0x3804, "8082", "ret", "")]
# A pool address on a page start: ours forms it with addi 0, which llvm-objdump lists as mv; the 16-bit mv is c.mv.
MV_OURS = [(0x3800, "0001d537", "lui", "a0, 0x1d"), (0x3804, "00050513", "mv", "a0, a0"), (0x3808, "89b6", "mv", "s3, a3")]
MV_STOCK = [(0x3800, "0001c537", "lui", "a0, 0x1c"), (0x3804, "0b850513", "addi", "a0, a0, 0xb8"),
            (0x3808, "89b6", "mv", "s3, a3")]
TABLE_HEAD = "unit\taddress\tsize\tobject\n"


def extra_jump(to):
    """sys_adc_cal's shape: stock jumps out once more, to `to`, in a function the table ends at its own start."""
    return ([(0x3800, 6, "fn_03800.o:adc"), (0x3806, 2, "fn_03806.o:beta")],
            [(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "a73fb06f", "j", "0x3274"), (0x3806, "8082", "ret", "")],
            [(0x3800, "4505", "li", "a0, 0x1"), (0x3802, "a73fb06f", "j", "0x3274"),
             (0x3806, "a6ffb06f", "j", f"{to:#x}"), (0x380A, "8082", "ret", "")],
            {"fn_03800": 0x3800, "fn_03806": 0x380A})


FA, FB, FC = 0x4000, 0x4100, 0x4200
MERGED_HEAD = "unit\tvariant\tsite\ttarget\treason\n"
TWO_VARIANTS = MERGED_HEAD + "fn_03800\t23\t0x3808\t0x4000\tmerged tail\nfn_03800\t22\t0x3808\t0x4100\tmerged tail\n"
TAIL_ROWS = {0x3808: ("fn_03800", FA), 0x380C: ("fn_03800", FB)}
MERGE_LINE = "MERGE ours 0x3800 stock 0x3800    3 insns fn_03800.o:init merged tail 0x3808>0x4000 0x380c>0x4100"
POOL_HEAD = ([("0001a7b7", "lui", "a5, 0x1a"), ("0047a507", "flw", "fa0, 0x4(a5)")],
             [("0001b7b7", "lui", "a5, 0x1b"), ("0087a507", "flw", "fa0, 0x8(a5)")])


def site_case(ours, stock, head=((), ())):
    """init: head's 4-byte instructions (ours, stock), a jal or j per (mnemonic, target), a ret; then the next unit's
    ret."""
    def body(pre, sites):
        seq = [*pre, *((f"{t:06x}{'ef' if mn == 'jal' else '6f'}", mn, f"{t:#x}") for mn, t in sites)]
        end = 0x3800 + 4 * len(seq)
        return [(0x3800 + 4 * k, *insn) for k, insn in enumerate(seq)] + [(end, "8082", "ret", ""),
                                                                         (end + 2, "8082", "ret", "")]
    mine, theirs = body(head[0], ours), body(head[1], stock)
    return ([(0x3800, mine[-1][0] - 0x3800, "fn_03800.o:init"), (mine[-1][0], 2, "fn_03900.o:tail")], mine, theirs,
            {"fn_03800": 0x3800, "fn_03900": theirs[-1][0]})


def merge_case(ours, stock, head=((), ())):
    """site_case() calling each target."""
    return site_case([("jal", t) for t in ours], [("jal", t) for t in stock], head)


MERGE_CASE = merge_case([FA, FB], [FA, FB, FA, FB])
SUM_A, SUM_B = "a" * 64, "b" * 64
ORDERED_HEAD = "unit\tvariant\trecord\trecord_sum\tobject_sum\n"
TWO_ORDERS = (ORDERED_HEAD + f"fn_03800\t23\tproof/a.rec\t{SUM_B}\t{SUM_A}\n"
              f"fn_03900\t22\tproof/b.rec\t{SUM_B}\t{SUM_B}\n")
CALL_AB, CALL_BA = [("jal", FA), ("jal", FB)], [("jal", FB), ("jal", FA)]
SWAP = site_case(CALL_AB, CALL_BA)
ORDER_LINE = ("ORDER ours 0x3800 stock 0x3800 {:4} insns fn_03800.o:init sites 2 stores {} ours call 0x4000,"
              " call 0x4100 | stock call 0x4100, call 0x4000")
STORE_HEAD = ([("000044b7", "lui", "s1, 0x4"), ("01048493", "addi", "s1, s1, 0x10"), ("00952423", "sw", "s1, 0x8(a0)")],
              [("000044b7", "lui", "s1, 0x4"), ("02048493", "addi", "s1, s1, 0x20"), ("00952423", "sw", "s1, 0x8(a0)")])
ARITY_HEAD = "unit\tvariant\tours\tstock\tprototype\tname\tregisters\tobject_sum\n"
TWO_ARITIES = (ARITY_HEAD + f"fn_03800\t23\t0x3808\t0x3808\tsrc/ctrl.h:3\tconstruct\t1\t{SUM_A}\n"
               f"fn_03800\t22\t0x3808\t0x380a\tsrc/ctrl.h:3\tconstruct\t1\t{SUM_B}\n")
# fn_0b288's first register call: 0x10005, in the app range by value only, is in a1 in ours and in a6 in stock's.
CONSTRUCT = ([("000106b7", "lui", "a3, 0x10"), ("00568593", "addi", "a1, a3, 0x5")],
             [("000106b7", "lui", "a3, 0x10"), ("00568813", "addi", "a6, a3, 0x5")])
JALR = ("000700e7", "jalr", "a4")
CONSTRUCT_DIFF = ("DIFF  ours 0x3800 stock 0x3800    4 insns fn_03800.o:init ours 0x3804 addi a1, a3, 0x5 | stock"
                  " 0x3804 addi a6, a3, 0x5")
PROTOTYPES = ["typedef struct Motor Motor;", "struct Motor {", "    void (*construct)(Motor *self);",
              "    uint8_t (*init)(Motor *self, uint16_t pin);", "    void (*set)(Motor *self, float v);",
              "    void (*start)(void);", "    int (*log)(const char *fmt, ...);", "    void (*old)();",
              "    void (*apply)(Motor *self, Dq dq);", "    void (*stamp)(uint64_t t);", "};",
              "void motor_stop(Motor *self, uint8_t why);"]
# fn_0b288's memcpy call: ours forms 0x10001 in a5 after its last write of a5, stock's overwrites it first.
MEMCPY_CALL = ([("000107b7", "lui", "a5, 0x10"), ("00178793", "addi", "a5, a5, 0x1"), ("00400613", "li", "a2, 0x4")],
               [("000107b7", "lui", "a5, 0x10"), ("00178793", "addi", "a5, a5, 0x1"), ("01000793", "li", "a5, 0x10")])
MEMCPY_LINE = "void *\t memcpy (void *__restrict, const void *__restrict, size_t);"
CALLEE_FUNCS = [(0x5000, 0x4, "ch32v30x_it.o:inner"), (0x76E2, 0x3C, "fn_076e2.o:out_puts"),
                (0x771E, 0x2E, "fn_076e2.o:out_write"), (0x161C8, 0x8, "lib_a-memcpy.o:memcpy"),
                (0x161D0, 0x0, "lib_a-empty.o:empty")]
CALLEE_LABELS = {"inner": 0x5000, "out_puts": 0x76E2, "out_write": 0x771E, "memcpy": 0x161C8, "empty": 0x161D0}
MEMCPY_BYTES = bytes(range(8))
MEMCPY_SUM = hashlib.sha256(MEMCPY_BYTES).hexdigest()


def words(ours, stock):
    """(ours, stock) byte readers over {address: bytes}, as run() builds them from the images."""
    return (lambda a, _: ours.get(a), lambda a, _: stock.get(a))


def elf(filesz, data):
    """A 32-bit little-endian ELF with one PT_LOAD of filesz bytes at 0x3000 from file offset 84, then data."""
    head = b"\x7fELF\x01\x01" + bytes(0x16) + struct.pack("<I", 52) + bytes(10) + struct.pack("<HH", 32, 1)
    return head + bytes(52 - len(head)) + struct.pack("<8I", 1, 84, 0x3000, 0x3000, filesz, filesz, 5, 4) + data


ONE, TWO = b"\x01\x00\x00\x00", b"\x02\x00\x00\x00"
POOL_TOTAL = "TOTAL BYTES {} ADDR {} DIFF {} PTR 0 POOL {} unnamed DIFF 0 flash loads {} other-block {} table {}"
POOL_DIFF = ([(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "0047a507", "flw", "fa0, 0x4(a5)"),
              (0x3808, "00b50533", "add", "a0, a0, a1")],
             [(0x3800, "0001b7b7", "lui", "a5, 0x1b"), (0x3804, "0087a507", "flw", "fa0, 0x8(a5)"),
              (0x3808, "40b50533", "sub", "a0, a0, a1")])
# A DIFF that stores another app pointer and loads another flash value: its PTR line must show the pool as well.
POOL_PTR = ([(0x3800, "000047b7", "lui", "a5, 0x4"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
             (0x3808, "c51c", "sw", "a5, 0x8(a0)"), (0x380A, "0001a737", "lui", "a4, 0x1a"),
             (0x380E, "00472507", "flw", "fa0, 0x4(a4)"), (0x3812, "00b50533", "add", "a0, a0, a1"),
             (0x3816, "8082", "ret", "")],
            [(0x3800, "000047b7", "lui", "a5, 0x4"), (0x3804, "02078793", "addi", "a5, a5, 0x20"),
             (0x3808, "c51c", "sw", "a5, 0x8(a0)"), (0x380A, "0001a737", "lui", "a4, 0x1a"),
             (0x380E, "00472507", "flw", "fa0, 0x4(a4)"), (0x3812, "40b50533", "sub", "a0, a0, a1"),
             (0x3816, "8082", "ret", "")])
# Loads a block-local walk must not resolve (a branch target, a call between, a table base, RAM), and one it must.
REACH = {
    "block": [(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "c119", "beqz", "a0, 0x380a"),
              (0x3806, "4505", "li", "a0, 0x1"), (0x3808, "0001", "nop", ""), (0x380A, "43c8", "lw", "a0, 0x4(a5)")],
    "call": [(0x3800, "0001a537", "lui", "a0, 0x1a"), (0x3804, "8cbff0ef", "jal", "0x12650"),
             (0x3808, "4148", "lw", "a0, 0x4(a0)")],
    "table": [(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "01078793", "addi", "a5, a5, 0x10"),
              (0x3808, "97aa", "add", "a5, a5, a0"), (0x380A, "4388", "lw", "a0, 0x0(a5)")],
    "ram": [(0x3800, "200007b7", "lui", "a5, 0x20000"), (0x3804, "43c8", "lw", "a0, 0x4(a5)")],
    "order": [(0x3800, "0001a7b7", "lui", "a5, 0x1a"), (0x3804, "43c8", "lw", "a0, 0x4(a5)"),
              (0x3806, "478c", "lw", "a1, 0x8(a5)")],
}
DATA_MAP = [
    " .sdata.x       0x0000000020002af8        0x2 fn_03800.o",
    " .data.y",
    "                0x0000000020002b00        0x4 libc_nano.a(lib_a-y.o)",
    " .sdata.z       0x0000000020002b04        0x4 app.o",
    " *(.sdata .sdata.*)",
    ".data           0x0000000020000000      0x100",
]

MILLICODE = frozenset({0x3236, 0x3250, 0x326A, 0x3274})
MAP = [
    " .text.alpha    0x0000000000003800        0x8 fn_03800.o",
    " .text.beta",
    "                0x0000000000003808       0x10 libm.a(lib_a-beta.o)",
    " .text.gamma    0x0000000000003820        0x6 fn_03820.o",
    " .text.startup.main",
    "                0x0000000000003824        0x4 fn_03824.o",
    " .text          0x0000000000003830        0x0 empty.o",
    " .text.outside  0x0000000000004000        0x4 fn_04000.o",
]
MAP_FUNCS = [(0x3800, 0x8, "fn_03800.o:alpha"), (0x3808, 0xE, "lib_a-beta.o:beta"), (0x3816, 0x6, "fn_03820.o:gamma"),
             (0x381C, 0x4, "fn_03824.o:main")]
MUTANTS = {
    "lui": ("v = number(f[1], 16) << 12", "v = None", "addr"),
    "auipc": ("v = (pc + (number(f[1], 16) << 12)) & 0xFFFFFFFF", "v = None", "auipc moved"),
    "addi": ("return f[1], number(f[2], 0)", "return None", "addr"),
    "load": ('(mn[0] == "l" or mn in ("flw", "fld"))', "False", "addr"),
    "bytes kind": ("if whole and all(x.enc == y.enc", "if whole and all(x.mn == y.mn", "addr"),
    "library": ("if s < names.libs or", "if s < names.libs + 0x10000 or", "addr"),
    "library bytes": ("return None if ours is not None and ours == stock else \"\"", "return None", "library differs"),
    "upper alone": ('return out + [(ux, uy, "") for ux, uy, _, _, used in uppers.values() if not used]', "return out",
                    "app address"),
    "upper leaves": ('            if not used:\n                out.append((ux, uy, ""))',
                     '            if False:\n                out.append((ux, uy, ""))', "lui leaves"),
    "completion": ("            uppers[done[0][0], done[1][0]][4] += 1", "            pass", "addr"),
    "jump bit": ("    jump, o, s = bool(o & JUMP), o & ~JUMP, s & ~JUMP\n", "    jump, o, s = bool(o & JUMP), o, s\n",
                 "addr"),
    "movable pass": ("    jump, o, s = bool(o & JUMP), o & ~JUMP, s & ~JUMP\n",
                     "    jump, o, s = bool(o & JUMP), o & ~JUMP, s & ~JUMP\n"
                     "    if o >= names.libs and s >= names.libs:\n        return None\n",
                     "lui constant"),
    "named": ("if any(object_name(sec) == row[2] and start == lo for start, _, sec, _ in held):", "if False:",
              "named row"),
    "named offset": ("object_name(sec) == row[2] and start == lo", "object_name(sec) == row[2]", "named offset"),
    "row contents": ("    return contents(lo, row, names)\n\n\ndef failures(", "    return None\n\n\ndef failures(",
                     "row differs"),
    "row unit": ("    if obj != names.unit:\n", "    if False:\n", "row other unit"),
    "row extent": ("if lo < start or lo + row[1] > start + size:", "if False:", "row extent"),
    "flag from name": ("merged = [f for f in flags if f is not None and f.merge]",
                       'merged = [f for f, h in zip(flags, ro) if f is not None and ".cst" in h[2]]', "merged entry"),
    "own entry": ("    if stock in own:\n", "    if True:\n", "merged other object"),
    "cut entry": ("    if any(stock in e for e in own):\n", "    if False:\n", "merged cut"),
    "string compare": ("    if stock != text:\n", "    if False:\n", "string past cut"),
    "string own": ("    if text in own:\n", "    if True:\n", "string not own"),
    "string bound": ("end = max(start + size for start, size, _, _ in ro)",
                     "end = max(start + size for start, size, _, _ in ro) + 4", "string no NUL"),
    "store offset": ("(o is not None and o == s)", "o == s", "store offset"),
    "relax": ("len(x.enc) != len(y.enc)", "len(x.enc) == len(y.enc)", "relax"),
    "relax short-circuit": ("and found is None:", "and (relax or found is None):", "relax immediate"),
    "jump index": ("pair, upper = jump_index(index, o, s) or (None, None), False", "pair, upper = (None, None), False",
                   "relax in function"),
    "jump index equal": ('reason = None if pair[0] == pair[1] else ""', 'reason = None if pair[0] != pair[1] else ""',
                         "relax branch"),
    "compressed": ('{"c.jal": "jal", "c.j": "j"}.get(mn, mn)', "mn", "compressed"),
    "short stock": ("whole = len(theirs) == len(mine)", "whole = True", "short stock"),
    "symbols": ('re.sub(r"<[^>]*>", "", m.group(4)).strip()', "m.group(4).strip()", "listing"),
    "order": ("if any(x.addr >= y.addr", "if any(x.addr > y.addr + 0x10000", "order"),
    "continuation": ("if a is None and i + 1 < len(map_lines):", "if False:", "map"),
    "label": ("labels.get(fn, a)", "a", "map"),
    "startup": ('fn = sec[6:].rsplit(".", 1)[-1]', "fn = sec[6:]", "map"),
    "ptr": ("if p != q:", "if False:", "ptr swap"),
    "ptr slot": ("stores[(number(m.group(1), 0), value)] += 1", "stores[(0, value)] += 1", "ptr swap"),
    "ptr arg": ("args = tuple((i, stock(held[r])) for i, r in enumerate(ARGS) if BASE <= stock(held.get(r, 0)) < libs)",
                "args = ()", "ptr arg"),
    "ptr order": ("return stores, sites", "return stores, sorted(sites, key=repr)", "ptr order"),
    "ptr libs": ("and BASE <= value < libs:", "and BASE <= value:", "ptr rodata"),
    "moved kind": ('if m[6] == "relocated":', "if False:", "moved rows"),
    "moved after": (" or address < app_end", "", "moved rows"),
    "moved fill": ("        if fill != span - covered:", "        if False:", "moved rows"),
    "moved table": ("if m[1] not in table or ", "if ", "moved rows"),
    "moved zero": ("at(fill_at, fill) == bytes(fill) and ", "", "moved slot"),
    "moved code": (" and not any(fill_at <= a < fill_at + fill for a in starts)", "", "moved slot"),
    "moved anchor": ("                j = anchor(saddrs, table[units[k]])\n", "                pass\n", "moved bounds"),
    "moved stop": ("stop = anchor(saddrs, bounds[b]) if b < len(bounds) else j + end - i", "stop = j + end - i",
                   "moved bounds"),
    "moved home": ("return moved.get(v, v)", "return v", "moved home"),
    "moved site": ("code = stock(dest) if", "code = dest if", "moved home"),
    "moved arg": ("(i, stock(held[r]))", "(i, held[r])", "moved home"),
    "cut": ("min(n, b - a)", "n", "map"),
    "member": ('src.rsplit("(", 1)[-1].rstrip(")")', "src", "map"),
    "empty range": ("    if not found:\n", "    if False:\n", "empty range"),
    "printable": ("if not (name.isascii() and name.isprintable()):", "if False:", "printable"),
    "no instructions": ("        if not mine:\n            continue\n", "", "judge"),
    "named": ('name.split(":")[-1] not in named', 'name.split(":")[-1] in named', "judge"),
    "operand": ('raise Refused(f"{text!r} is not a number") from None', "return 0", "operand"),
    "named file": ("if not NAME.match(line):", "if False:", "named file"),
    "stock sum": ("LAYOUTS.get(hashlib.sha256(data).hexdigest())", "next(iter(LAYOUTS.values()))", "stock sum"),
    "022 libs": ("0x1266A", "0x1263E", "022"),
    "link": ("> MAP_SKEW_S", "> 10 * MAP_SKEW_S", "link"),
    "stock listing": ("hexdigest() != listing:", "hexdigest() == listing[1:]:", "stock listing"),
    "stock listing head": ('text.partition("Disassembly of section")[2]', "text", "stock listing"),
    "rows told": ("if rows != told:", "if rows > told:", "section table"),
    "rows left out": ("(SECTION, SYMBOL, RELOC, LEFT_OUT)", "(SECTION, SYMBOL, RELOC)", "section table"),
    "fifo": ("if not stat.S_ISREG(st.st_mode):", "if False:", "fifo"),
    "object end": ("stop = anchor(saddrs, table[nxt]) if nxt and nxt != units[k] else j + end - i", "stop = j + end - i",
                   "insn mix"),
    "object tail": ("stop = anchor(saddrs, table[nxt]) if nxt and nxt != units[k] else j + end - i", "stop = j + end - i",
                    "insn end"),
    "table row": ('        if not m:\n            raise Refused(f"function table line',
                  '        if False:\n            raise Refused(f"function table line', "table row"),
    "unit row": ("if m.group(1) not in table:", "if False:", "unit row"),
    "millicode skip": ("if (code is not None or args) and code not in millicode:", "if code is not None or args:",
                       "millicode"),
    "millicode range": ("if (code is not None or args) and code not in millicode:",
                        "if (code is not None or args) and not (code is not None and code < 0x3442):", "vector jump"),
    "millicode span": ("if (code is not None or args) and code not in millicode:",
                       "if (code is not None or args) and not (code is not None and millicode"
                       " and min(millicode) <= code <= max(millicode) + 2):", "past millicode"),
    "anchor": ("if k == len(saddrs) or saddrs[k] != address:", "if k == len(saddrs):", "anchor"),
    "pool": ('form, words) if words else ""', 'form, words) if False else ""', "pool word"),
    "pool fail": ('unnamed + tally["PTR"] + tally["POOL"]', 'unnamed + tally["PTR"]', "pool word"),
    "pool diff": ('if diff and kind in ("DIFF", "PTR", "MERGE", "ORDER"):', "if False:", "pool diff"),
    "pool under ptr": ('form, words) if words else ""', 'form, words) if words and kind != "PTR" else ""', "pool ptr"),
    "pool ptr line": ('kind in ("DIFF", "PTR", "MERGE", "ORDER"):', 'kind in ("DIFF", "MERGE", "ORDER"):', "pool ptr"),
    "pool ptr form": ('flash_loads(theirs)[0], form, words)', 'flash_loads(theirs)[0], kind, words)', "pool ptr"),
    "pool pair": ('    if kind != "DIFF":\n', "    if False:\n", "pool order"),
    "pool block": ("        if x.addr in marks:\n", "        if False:\n", "pool block"),
    "pool call": ("                hi.pop(r, None)\n", "                pass\n", "pool call"),
    "pool table": ("indexed += 1", "indexed += 0", "pool table"),
    "pool ram": ("and not t & JUMP and t < RAM:", "and not t & JUMP:", "pool ram"),
    "data": ("if unit(member, table):", "if True:", "data"),
    "elf bounds": ("if off + filesz > len(elf):", "if False:", "elf"),
    "fill skip": ("if units[k] and (k == 0 or units[k - 1] != units[k]):", "if False:", "fill skip"),
    "fill same unit": ("if units[k] and (k == 0 or units[k - 1] != units[k]):", "if True:", "fill same unit"),
    "fill zero": ("at(start, fill) == bytes(fill) and ", "", "fill byte"),
    "fill end": (' and ends.get(f"{unit_name}.o") == start', "", "fill end"),
    "fill header": ("if not lines or lines[0] != PLACE_HEADER:", "if not lines:", "fill rows"),
    "fill table": ("table.get(m[1]) != address or ", "", "fill rows"),
    "fill span": (" or fill != (0 if grows else span - size)", "", "fill rows"),
    "fill only": ("        if fill:\n", "        if True:\n", "fill rows"),
    "data rows": ("        if DATA_PLACE_ROW.match(line):\n            continue\n", "", "data rows"),
    "data row shape": ("\\tdata\\t-\\t", "\\tdata\\t\\S+\\t", "data rows"),
    "mv alias": ('if mn == "mv" and len(enc) == 8:', "if False:", "mv alias"),
    "mv width": ('if mn == "mv" and len(enc) == 8:', 'if mn == "mv":', "mv alias"),
    "ra bijective": (" or back.setdefault(q, r) != r", "", "ra not bijective"),
    "ra mnemonic": ('shape(x.mn, REG.sub("r", x.ops))', 'shape(y.mn, REG.sub("r", x.ops))', "ra mnemonic"),
    "ra sorted": ("sorted(to.items())", "to.items()", "ra"),
    "ra index": ("ok = inside[0] == inside[1]", 'ok = REG.sub("r", x.ops) == REG.sub("r", y.ops)', "ra"),
    "ra failures": ("ok = x.addr not in failed", "ok = True", "ra number"),
    "data header": ("if not lines or lines[0] != DATA_HEADER:", "if not lines:", "data table"),
    "data row": ('        if not m:\n            raise Refused(f"data table line {n}',
                 '        if False:\n            raise Refused(f"data table line {n}', "data table"),
    "merge flag": ('Section("M" in flags,', "Section(True,", "section table"),
    "section past": ('if "A" in flags and off + size > len(data):', "if False:", "section table"),
    "section symbol": ('m.group(2) != "SECTION" and ', "", "section table"),
    "symbol refs": ("refs.setdefault(names[m.group(3)], set()).add(int(m.group(1), 16))", "pass", "section table"),
    "reloc refs": ("refs.setdefault(m.group(2), set()).add(int(m.group(1), 16) + addend)", "pass", "section table"),
    "padding accepted": ('if any(sec.data[k:k + 1] == b"\\0" for sec in own_sections for k in sec.refs):',
                         'if any(b"\\0" in sec.data for sec in own_sections):', "empty padding"),
    "ra line": ('ra = renamed(mine, theirs, unit_names) if kind == "DIFF" else None', "ra = None", "ra line"),
    "merge exact": ("stock - ours != collections.Counter(at[x] for x in rows)", "False", "merge extra site"),
    "merge called": ("not set(rows.values()) <= {code for code, _ in mc}", "False", "merge target gone"),
    "merge stale": ("], len(lines)", "], 0", "merge stale"),
    "merge stale used": ("sorted(rows.keys() - used.keys())", "sorted(rows)", "merge"),
    "merge site target": (" or at[x][0] != t for", " for", "merge site target"),
    "merge no site": ("x not in at or ", "", "merge no site"),
    "merge ours only": ("if ours - stock or ", "if ", "merge ours only"),
    "merge stores": (" or ms != ts or any(", " or any(", "merge stores"),
    "merge rows": ("if not rows or ms != ts", "if ms != ts", "ptr order"),
    "merge unit": (" if u == units[k]}", "}", "merge unit"),
    "merge where": ("                where.append(x.addr)\n", "", "merge"),
    "merge kind": ("if sites is not None:", "if False:", "merge"),
    "merge used": ("used.update((x, name) for x, _ in sites)", "pass", "merge"),
    "merge named": ('kind in ("DIFF", "MERGE", "ORDER") and name', 'kind in ("DIFF", "ORDER") and name', "merge"),
    "merge pool": ('kind in ("DIFF", "PTR", "MERGE", "ORDER"):', 'kind in ("DIFF", "PTR", "ORDER"):', "merge pool"),
    "merge header": ("if not lines or lines[0] != MERGED_HEADER:", "if not lines:", "merge table"),
    "merge reason": (r"\tmerged tail$", r"\t.+$", "merge table"),
    "merge repeat": ("if key in seen:", "if False:", "merge table"),
    "merge variant": ("        if m[2] == variant:\n            rows[key[1]]",
                      "        if True:\n            rows[key[1]]", "merge variant"),
    "order multiset": ("collections.Counter(ours) != collections.Counter(stock)", "ours != stock", "order pass"),
    "order targets": ("collections.Counter(ours) != collections.Counter(stock)", "False", "order target"),
    "order kinds": ('kinds.append("call" if x.mn in LINKS else "jump")', 'kinds.append("call")', "order kind"),
    "order stores": ("if ms != ts or collections.Counter(ours)", "if collections.Counter(ours)", "order store"),
    "order form": ('if form == "DIFF" and units[k] in orders', "if units[k] in orders", "order addr"),
    "order listed": ('form == "DIFF" and units[k] in orders else', 'form == "DIFF" else', "order unlisted"),
    "order seen": ("seen.add(units[k])", "pass", "order pass"),
    "order tally": ('if kind not in ("MERGE", "ORDER"):', 'if kind != "MERGE":', "order pass"),
    "order named": ('kind in ("DIFF", "MERGE", "ORDER") and name', 'kind in ("DIFF", "MERGE") and name', "order pass"),
    "order pool": ('kind in ("DIFF", "PTR", "MERGE", "ORDER"):', 'kind in ("DIFF", "PTR", "MERGE"):', "order pool"),
    "order proven": ("if sums.get(u) == s)", ")", "order object"),
    "order unproven": ('ORDER {passed} UNPROVEN {len(unproven)}"\n' + 31 * " "
                       + 'f" STALE {len(stale)}"], len(unproven) +',
                       'ORDER {passed} UNPROVEN {len(unproven)}"\n' + 31 * " " + 'f" STALE {len(stale)}"], 0 +',
                       "order object"),
    "order stale": ("for u in sorted(good - seen)]", "for u in ()]", "order stale"),
    "order empty": ('    if not rows:\n        return [f"ORDERS', '    if False:\n        return [f"ORDERS',
                    "order empty"),
    "order header": ("if not lines or lines[0] != ORDERED_HEADER:", "if not lines:", "order table"),
    "order repeat": ("if (m[1], m[2]) in rows:", "if False:", "order table"),
    "order merged": ("if m[1] in merged_units:", "if False:", "order table"),
    "order variant": ("rows.items() if v == variant}", "rows.items()}", "order variant"),
    "arity cut": ("args = tuple(p for p in args if p[0] < count)", "args = args", "arity pass"),
    "arity kept": ("if p[0] < count)", "if p[0] < 0)", "arity arg"),
    "arity direct": ("if x.mn in REGISTER_CALLS or callee(x) is not None else None",
                     "if x.mn in REGISTER_CALLS else None", "arity call"),
    "arity mnemonic": ("count = arity.get(x.addr) if x.mn in REGISTER_CALLS or callee(x) is not None else None",
                       "count = arity.get(x.addr)", "arity tail"),
    "arity link": ('re.fullmatch(r"0x[0-9a-f]+", x.ops)', 're.search(r"0x[0-9a-f]+", x.ops)', "arity tail"),
    "arity size_t": ("|size_t)", ")", "arity size_t"),
    "arity dotdot": (r"(?:/[\w+-][\w.+-]*)+\.h", r"(?:/[\w.+-]+)+\.h", "arity path"),
    "arity roots": ('roots[r.path.split("/", 1)[0]]', 'roots["src"]', "arity path"),
    "callee ours": ("if labels.get(r.name) != t:", "if False:", "arity callee"),
    "callee kinds": ("        if t is None or s is None:\n", "        if False:\n", "arity callee"),
    "callee first": ("if t != first:", "if False:", "arity callee unit"),
    "callee unit address": ("if s != table[u]:", "if False:", "arity callee unit"),
    "callee no unit": ("entry[0] <= 0 or app[0] <= t < app[1]:", "entry[0] <= 0:", "arity callee outside"),
    "callee extent": ("entry is None or entry[0] <= 0 or", "entry is None or", "arity callee outside"),
    "callee address": ("if s != t or mine is None", "if mine is None", "arity callee outside"),
    "callee bytes": ("or mine is None or mine != theirs:", "or mine is None:", "arity callee outside"),
    "arity c.jalr": ('REGISTER_CALLS = ("jalr", "c.jalr")', 'REGISTER_CALLS = ("jalr",)', "arity pass"),
    "arity ours site": ("arity={r.ours: r.registers for r in declared}",
                        "arity={r.stock: r.registers for r in declared}", "arity unfound"),
    "arity stock site": ("arity={r.stock: r.registers for r in declared}",
                         "arity={r.ours: r.registers for r in declared}", "arity unfound"),
    "arity needed": ("and ours[r.ours] != stock[r.stock]]", "and (ours[r.ours] or stock[r.stock])]", "arity same"),
    "arity applied": ("applied.update(cut_rows)", "pass", "arity pass"),
    "arity note": (' {r.name}" for r in cut_rows)]))', ' {r.name}" for r in ())]))', "arity pass"),
    "arity proven": ("if sums.get(r.unit) == r.object_sum:", "if True:", "arity unproven"),
    "arity unproven": ("for r in rows if r not in good]", "for r in ()]", "arity unproven"),
    "arity stale": ("for r in rows if r in good and r not in applied]", "for r in ()]", "arity same"),
    "arity empty": ('    if not rows:\n        return [f"ARITY', '    if False:\n        return [f"ARITY',
                    "arity empty"),
    "arity header": ("if not lines or lines[0] != ARITY_HEADER:", "if not lines:", "arity table"),
    "arity registers": (r"\t([0-8])\t", r"\t(\d)\t", "arity table"),
    "arity twice": ("if (m[2], side, int(site, 16)) in seen:", "if False:", "arity table"),
    "arity variant": ("        if m[2] == variant:\n            rows.append(Arity",
                      "        if True:\n            rows.append(Arity", "arity variant"),
    "arity name": (r'rf"(?:\(\s*\*\s*{name}\s*\)|\b{name})\s*\(', r'r"(?:\(\s*\*\s*\w+\s*\)|\b\w+)\s*\(', "arity name"),
    "arity types": ("all(PARAMETER.match(p) for p in parameters)", "True", "arity uncountable"),
    "arity void": ('if parameters == ["void"]:', "if False:", "arity prototype"),
    "arity count": ("if count != r.registers:", "if count is None:", "arity prototype"),
    "formed rule": ("if not jump and any(s - home", "if False and any(s - home", "moved formed"),
    "formed offset": ("s - home == o - start for", "s == home for", "moved offset"),
    "formed any unit": ("any(s - home == o - start for start, _, home in holding(names.moved, o))",
                        "any(s == home for _, _, home in names.moved)", "moved other unit"),
    "formed span": ("in holding(names.moved, o))", "in names.moved)", "moved not relocated"),
    "formed jump": ("if not jump and any(", "if any(", "moved jump"),
    "grown kind": ("|group|grown|relocated)", "|group|relocated)", "grown row"),
    "grown size": ("grows and size <= span or ", "", "grown size"),
    "grown fill": ("(0 if grows else span - size)", "(fill if grows else span - size)", "grown fill"),
    "over span": (" or fill != (0 if grows else span - size):",
                  " or fill != (0 if grows else span - size) and size <= span:", "over span kind"),
    "relocated exempt": ('if m[6] == "relocated":', 'if m[6] == "relocated" and size <= span:', "relocated exempt"),
    "cover formula": ("min(hi, start + span) - start for lo, hi in code", "span for lo, hi in code", "covered fill"),
    "covered follower": ("if any(lo < address < hi for lo, hi in code):", "if False:", "covered follower"),
    "slot fill start": ("fill_at = table[unit_name] + span - fill", "fill_at = table[unit_name]", "covered slot"),
    "slot line fill": ("{fill} {'zero' if ok else 'BAD'} relocated", "{span} {'zero' if ok else 'BAD'} relocated",
                       "covered whole"),
    "slot function range": ("fill_at <= a < fill_at + fill for a in starts",
                            "table[unit_name] <= a < table[unit_name] + span for a in starts", "covered slot"),
    "spans stock": ("tuple((a, n, table[u]) for u, a, n, _, _ in moved)", "tuple((a, n, a) for u, a, n, _, _ in moved)",
                    "displaced follower formed"),
    "grown bound": ("return b < len(bounds) and bounds[b] == address + span", "return True", "grown count"),
    "grown unit": ("sum(u in units and ends_at_span", "sum(ends_at_span", "grown count"),
    "grown empty": ('    if not grown:\n        return "GROWN given 0', '    if False:\n        return "GROWN given 0',
                    "grown count"),
    "grown short": ("int(judged != len(grown))", "0", "grown count"),
    "022 variant": ('"functions_022.tsv", "22"', '"functions_022.tsv", "23"', "022"),
}
# The selftest's own count's mutants: each text is split in two literals so that it occurs once in this file.
OWN_MUTANTS = {
    "count zero": ("not given or " "judged != given", "judged != given"),
    "count short": ("not given or " "judged != given", "not given"),
    "count exit": ("1 if problems or " "short else 0", "1 if problems else 0"),
}


def load(path):
    """Import a copy of the tool from path."""
    spec = importlib.util.spec_from_file_location(f"parity_{abs(hash(path))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def listing(rows):
    return "\n".join(f"    {a:x}: {e:<12} \t{m}" + (f"\t{o}" if o else "") for a, e, m, o in rows)


def refuses(tool, fn, *args):
    try:
        fn(*args)
    except tool.Refused:
        return True
    return False


def checks(tool, scratch):
    """Each case's name and a function that tells whether tool passes it."""
    def ins(rows):
        return [tool.Insn(*row) for row in rows]

    def map_ins(case):
        funcs, mine, theirs, table = case
        return funcs, ins(mine), ins(theirs), set(), libs, table

    def judge(mine, theirs, named, readers):
        return tool.judge(PTR_FUNCS, ins(mine), ins(theirs), named, libs, PTR_TABLE, frozenset(), readers,
                          names=tool.Names(libs, ADDR_SECS, ADDR_ROWS, readers, "", tool.no_objects))

    def unit_names(secs=(), rows=(), ours=(), stock=(), objects=None):
        """fn_03800.o's Names: our input sections, stock's rows, byte chunks (address, bytes) per side and
        {object: {section: (flags, bytes[, named offsets])}}."""
        made = {obj: {sec: tool.Section(*spec[0], *spec[1:]) for sec, spec in secs_.items()}
                for obj, secs_ in (objects or {}).items()}
        return tool.Names(libs, secs, rows, (tool.reader(list(ours)), tool.reader(list(stock))), "fn_03800.o",
                          made.get)

    def value(secs=(), ours=(), stock=(), objects=None, rows=VAL_ROW):
        return tool.classify(ins(VAL_OURS), ins(VAL_STOCK), unit_names(secs, rows, ours, stock, objects))

    def reach(name):
        """The TOTAL line of REACH[name] against itself, the word at 0x1a004 differing between the images."""
        return judge(REACH[name], REACH[name], set(), words({0x1A004: ONE}, {0x1A004: TWO}))[0][-1]

    def bounded():
        """Whether alpha's stock part ends at the moved beta's start, gamma's starts at its own, beta pairs its slot."""
        placed = tool.judge(BOUND_FUNCS, ins(BOUND_OURS), ins(BOUND_STOCK), {"alpha"}, libs, BOUND_TABLE, frozenset(),
                            None, BOUNDS)[0]
        moved = tool.judge(BOUND_MOVED[0], ins(BOUND_MOVED[1]), ins(BOUND_STOCK), set(), libs, BOUND_TABLE,
                           frozenset(), None, BOUNDS)[0]
        return placed[0].endswith("| stock end") and placed[1][:5] == "BYTES" and moved[0][:5] == "BYTES"

    def merge(case, rows, named=None, readers=None, used=None):
        """judge() over a merge_case() with merged()'s rows, init named unless named is given."""
        funcs, mine, theirs, table = case
        return tool.judge(funcs, ins(mine), ins(theirs), {"init"} if named is None else named, libs, table,
                          frozenset(), readers, merges=rows, used=used)

    def merge_kind(case, rows):
        return merge(case, rows)[0][0][:5]

    def merged_tail():
        """Whether the merged tail reads MERGE, its rows used by init, unnamed off named.txt, and no row STALE."""
        used = {}
        tail = "BYTES ours 0x380a stock 0x3812    1 insns fn_03900.o:tail "
        total = "TOTAL BYTES 1 ADDR 0 DIFF 0 PTR 0 POOL 0 unnamed DIFF {} flash loads 0 other-block 0 table 0"
        return merge(MERGE_CASE, TAIL_ROWS, used=used) == ([MERGE_LINE, tail, total.format(0)], 0) \
            and used == dict.fromkeys(TAIL_ROWS, init) \
            and merge(MERGE_CASE, TAIL_ROWS, set()) == ([MERGE_LINE, tail, total.format(1)], 1) \
            and tool.stale(TAIL_ROWS, used, "23") == (["MERGES 1 functions 2 sites, STALE 0"], 0)

    def merge_stale():
        """Whether a row no MERGE used, here of an equal function, gives a STALE line and counts."""
        used = {}
        merge(merge_case([FA, FB], [FA, FB]), TAIL_ROWS, used=used)
        return used == {} and tool.stale(TAIL_ROWS, used, "23") == (
            ["STALE fn_03800 23 0x3808 0x4000 merged tail", "STALE fn_03800 23 0x380c 0x4100 merged tail",
             "MERGES 0 functions 0 sites, STALE 2"], 2)

    def formed(o, s, spans=MOVED_SPANS):
        """classify()'s kind of a value formed by lui and addi at o in ours and at s in stock's, spans as moved."""
        def pair(v):
            hi, lo = (v + 0x800) >> 12, ((v + 0x800) & 0xFFF) - 0x800
            return [(0x3800, f"{hi:05x}537", "lui", f"a0, {hi:#x}"),
                    (0x3804, f"{lo & 0xFFF:03x}50513", "addi", f"a0, a0, {'-' if lo < 0 else ''}{abs(lo):#x}"),
                    (0x3808, "8082", "ret", "")]
        return tool.classify(ins(pair(o)), ins(pair(s)), tool.Names(libs, (), (), None, "fn_03800.o", tool.no_objects,
                                                                    spans))[0]

    def jumped(spans=MOVED_SPANS):
        """classify()'s kind of a jal to moved unit A's linked entry in ours, to its stock address in stock's."""
        mine = [(0x3800, "000050ef", "jal", "0x5000"), (0x3804, "8082", "ret", "")]
        theirs = [(0x3800, "003a04ef", "jal", "0x3a04"), (0x3804, "8082", "ret", "")]
        return tool.classify(ins(mine), ins(theirs), tool.Names(libs, (), (), None, "fn_03800.o", tool.no_objects,
                                                                spans))[0]

    def order(case, orders=frozenset({"fn_03800"}), named=None, readers=None, seen=None):
        """judge() over a site_case() with orders as proven()'s units, init named unless named is given."""
        funcs, mine, theirs, table = case
        return tool.judge(funcs, ins(mine), ins(theirs), {"init"} if named is None else named, libs, table,
                          frozenset(), readers, orders=orders, seen=seen)

    def order_kind(case, orders=frozenset({"fn_03800"})):
        return order(case, orders)[0][0][:5]

    def order_pass():
        """Whether a proven listed unit calling stock's targets in another order reads ORDER with both sequences, is
        seen, counts unnamed off named.txt, and the ORDERS line counts its row."""
        seen = set()
        tail = "BYTES ours 0x380a stock 0x380a    1 insns fn_03900.o:tail "
        total = "TOTAL BYTES 1 ADDR 0 DIFF 0 PTR 0 POOL 0 unnamed DIFF {} flash loads 0 other-block 0 table 0"
        return order(SWAP, seen=seen) == ([ORDER_LINE.format(3, 0), tail, total.format(0)], 0) \
            and seen == {"fn_03800"} \
            and order(SWAP, named=set()) == ([ORDER_LINE.format(3, 0), tail, total.format(1)], 1) \
            and tool.ordering({"fn_03800": SUM_A}, {"fn_03800": SUM_A}, seen, "23") \
            == (["ORDERS given 1 judged 1: ORDER 1 UNPROVEN 0 STALE 0"], 0)

    def order_stale():
        """Whether a listed unit with no ORDER function, BYTES or a DIFF calling in stock's order, reads STALE."""
        seen = set()
        li = ([("00100513", "li", "a0, 0x1")], [("00200513", "li", "a0, 0x2")])
        kinds = [order(site_case(CALL_AB, CALL_AB, head), seen=seen)[0][0][:5] for head in (((), ()), li)]
        return kinds == ["BYTES", "DIFF "] and seen == set() \
            and tool.ordering({"fn_03800": SUM_A}, {"fn_03800": SUM_A}, seen, "23") \
            == (["STALE fn_03800 23 order", "ORDERS given 1 judged 1: ORDER 0 UNPROVEN 0 STALE 1"], 1)

    def order_object():
        """Whether a row whose built object has another sum, or none, keeps the function PTR and reads UNPROVEN."""
        rows, seen = {"fn_03800": SUM_A}, set()
        return tool.proven(rows, {"fn_03800": SUM_A}) == {"fn_03800"} \
            and tool.proven(rows, {"fn_03800": SUM_B}) == frozenset() \
            and order(SWAP, tool.proven(rows, {"fn_03800": SUM_B}), seen=seen)[0][0][:5] == "PTR  " \
            and tool.ordering(rows, {"fn_03800": SUM_B}, seen, "23") == (
                [f"UNPROVEN fn_03800 23 object {SUM_B} row {SUM_A}",
                 "ORDERS given 1 judged 1: ORDER 0 UNPROVEN 1 STALE 0"], 1) \
            and tool.ordering(rows, {"fn_03800": None}, seen, "23")[0][0] \
            == f"UNPROVEN fn_03800 23 object - row {SUM_A}"

    def order_addr():
        """Whether a listed unit's function stays PTR when classify() reads it ADDR: no real input pairs an ADDR form
        with app sites in another order, so classify() is swapped for the one call."""
        real = tool.classify
        tool.classify = lambda *_: ("ADDR", "")
        try:
            return order_kind(SWAP) == "PTR  "
        finally:
            tool.classify = real

    def call_case(call=JALR, pre=((), ()), head=CONSTRUCT):
        """site_case() of init: pre's instructions, head's, the call (ours, stock)."""
        return site_case([], [], tuple([*p, *h, call] for p, h in zip(pre, head)))

    def construct(ours=0x3808, stock=0x3808, registers=1, line=3, name="construct", path="src/ctrl.h"):
        return tool.Arity("fn_03800", ours, stock, path, line, name, registers, SUM_A)

    def arity(case, arities, applied=None):
        """judge() over a call_case() with arities as sited()'s, init named."""
        funcs, mine, theirs, table = case
        return tool.judge(funcs, ins(mine), ins(theirs), {"init"}, libs, table, frozenset(), None, arities=arities,
                          applied=applied)

    def arity_pass():
        """Whether fn_0b288's register call reads PTR without a row and, with its row, DIFF with the row's note, the
        row applied and passed by the ARITY line, under either mnemonic of the call."""
        row, good = construct(), []
        bare = PTR_LINE.format(4, "site 0 - a1=0x10005 a3=0x10000", "site 0 - a3=0x10000 a6=0x10005")
        for call in (JALR, ("9702", "c.jalr", "a4")):
            applied = set()
            lines, n = arity(call_case(call), {"fn_03800": [row]}, applied)
            good.append(arity(call_case(call), {})[0][0] == bare and n == 0 and applied == {row}
                        and lines[0] == f"{CONSTRUCT_DIFF} arity 0x3808/0x3808 1 src/ctrl.h:3 construct")
        return all(good) and tool.arity_lines([row], {"fn_03800": SUM_A}, {row}, "23") \
            == (["ARITY given 1 judged 1: PASS 1 UNPROVEN 0 STALE 0"], 0)

    def arity_arg():
        """Whether a register the prototype passes still compares: registers 2 keeps ours' a1, stock's has none."""
        row, applied = construct(registers=2), set()
        lines, n = arity(call_case(), {"fn_03800": [row]}, applied)
        return lines[0] == PTR_LINE.format(4, "site 0 - a1=0x10005", "site 0 -") \
            + " arity 0x3808/0x3808 2 src/ctrl.h:3 construct" and n == 1 and applied == {row}

    def arity_same():
        """Whether a row whose call leaves out equal pairs on both sides is not applied and reads STALE."""
        li = ([("00100513", "li", "a0, 0x1")], [("00200513", "li", "a0, 0x2")])
        row, applied = construct(0x380C, 0x380C), set()
        kind = arity(call_case(pre=li, head=(CONSTRUCT[0], CONSTRUCT[0])), {"fn_03800": [row]}, applied)[0][0][:5]
        return kind == "DIFF " and applied == set() and tool.arity_lines([row], {"fn_03800": SUM_A}, applied, "23") \
            == (["STALE fn_03800 23 arity 0x380c 0x380c", "ARITY given 1 judged 1: PASS 0 UNPROVEN 0 STALE 1"], 1)

    def arity_unfound():
        """Whether a row whose ours or stock address is no register call there leaves the function PTR, unapplied."""
        good = []
        for row in (construct(ours=0x3804), construct(stock=0x3804)):
            applied = set()
            good.append(arity(call_case(), {"fn_03800": [row]}, applied)[0][0][:5] == "PTR  " and applied == set())
        return all(good)

    def arity_unproven():
        """Whether a row whose built object has another sum, or none, is not applied and reads UNPROVEN."""
        row = construct()
        return tool.sited([row], {"fn_03800": SUM_A}) == {"fn_03800": [row]} \
            and tool.sited([row], {"fn_03800": SUM_B}) == {} \
            and arity(call_case(), tool.sited([row], {"fn_03800": SUM_B}))[0][0][:5] == "PTR  " \
            and tool.arity_lines([row], {"fn_03800": SUM_B}, set(), "23") \
            == ([f"UNPROVEN fn_03800 23 arity 0x3808 object {SUM_B} row {SUM_A}",
                 "ARITY given 1 judged 1: PASS 0 UNPROVEN 1 STALE 0"], 1) \
            and tool.arity_lines([row], {}, set(), "23")[0][0] \
            == f"UNPROVEN fn_03800 23 arity 0x3808 object - row {SUM_A}"

    def memcpy_row(ours=0x380C, stock=0x380C):
        return construct(ours, stock, 3, 1, "memcpy", "include/string.h")

    def arity_call():
        """Whether fn_0b288's memcpy call reads PTR without a row and, with its row at the jal, DIFF with the row's
        note, the row applied."""
        jal, row, applied = ("004000ef", "jal", "0x4000"), memcpy_row(), set()
        lines, n = arity(call_case(jal, head=MEMCPY_CALL), {"fn_03800": [row]}, applied)
        return arity(call_case(jal, head=MEMCPY_CALL), {})[0][0] \
            == PTR_LINE.format(5, "site 0 0x4000 a5=0x10001", "site 0 0x4000") and n == 0 and applied == {row} \
            and lines[0][:5] == "DIFF " and lines[0].endswith(" arity 0x380c/0x380c 3 include/string.h:1 memcpy")

    def arity_tail():
        """Whether a row at a tail jump (j) or a millicode call (jal t0) is not applied: the function stays PTR."""
        good = []
        for call in (("0040006f", "j", "0x4000"), ("004002ef", "jal", "t0, 0x4000")):
            applied = set()
            kind = arity(call_case(call, head=MEMCPY_CALL), {"fn_03800": [memcpy_row()]}, applied)[0][0][:5]
            good.append(kind == "PTR  " and applied == set())
        return all(good)

    def identify(name, target, stock_target, stock_call="jal", stock_bytes=MEMCPY_BYTES):
        """identified() of one row at 0x3808 naming name, ours calling target, stock's stock_target (CALLEE_FUNCS,
        fn_076e2 at its table address 0x76e2), stock's bytes at memcpy stock_bytes."""
        ours = {0x3808: tool.Insn(0x3808, "00000000", "jal", f"{target:#x}")}
        stock_ops = f"{stock_target:#x}" if stock_call == "jal" else "a5"
        stock = {0x3808: tool.Insn(0x3808, "00000000", stock_call, stock_ops)}
        readers = (tool.reader([(0x5000, bytes(4)), (0x161C8, MEMCPY_BYTES)]),
                   tool.reader([(0x5000, bytes(4)), (0x161C8, stock_bytes)]))
        return tool.identified([construct(name=name)], ours, stock, CALLEE_LABELS, CALLEE_FUNCS, {"fn_076e2": 0x76E2},
                               (0x37F2, 0x10D8E), readers, "23")

    def bad_row(*fields, base=ARITY_HEAD):
        """Whether arities() refuses base and a variant 23 row of fn_03800 with these fields and SUM_A."""
        return refuses(tool, tool.arities, base + "\t".join(("fn_03800", "23", *fields, SUM_A)) + "\n", "23")

    def declares(*rows):
        """Whether prototyped() passes each row against PROTOTYPES as src/ctrl.h and the trees under roots."""
        return all(not refuses(tool, tool.prototyped, [row], roots) for row in rows)

    at, init = "ours 0x3800 stock 0x3800", "fn_03800.o:init"

    libs, libs_022 = tool.LAYOUTS[SHA_023].libs, tool.LAYOUTS[SHA_022].libs
    base = tool.Names(libs, ADDR_SECS, ADDR_ROWS, words({0x12700: LIB}, {0x12800: LIB}), "fn_03800.o",
                      tool.no_objects)
    lib_names = tool.Names(libs, ((0x12650, 0x4, ".text.lib", "lib_a-lib.o"),), (),
                           words({0x12650: ONE}, {0x12654: ONE}), "fn_03800.o", tool.no_objects)
    ra_names = unit_names(((0x1D2A8, 0x4, ".srodata.c", "x.o"),), ((0x1B9C8, 0x4, "c"),))
    near = (ins([(0x3800, "8cbff0ef", "jal", "0x12650")]), ins([(0x3800, "8d3ff0ef", "jal", "0x12654")]))
    fifo, regular = scratch / "fifo", scratch / "regular"
    os.mkfifo(fifo)
    regular.write_bytes(b"motor")
    proto = scratch / "proto"
    (proto / "src").mkdir(parents=True)
    (proto / "src" / "ctrl.h").write_text("\n".join(PROTOTYPES) + "\n")
    tree = scratch / "tree"
    roots = {"src": proto, "sdk": tree, "include": tree / "tc" / "riscv-none-embed"}
    (tree / "sdk" / "EVT").mkdir(parents=True)
    (tree / "sdk" / "EVT" / "gpio.h").write_text("void GPIO_Init(GPIO_TypeDef* GPIOx, GPIO_InitTypeDef* init);\n")
    (roots["include"] / "include").mkdir(parents=True)
    (roots["include"] / "include" / "string.h").write_text(MEMCPY_LINE + "\n")
    out = {name: (lambda m=m, t=t, w=w: tool.classify(ins(m), ins(t), base) == w) for name, (m, t, w) in PAIRS.items()}
    out |= {
        "listing": lambda: tool.insns(listing([(0x37F0, "4505", "li", "a0, 0x1"),
                                               (0x37F2, "dbbff0ef", "jal", "0x3598 <.text+0x598>"),
                                               (0x37F6, "8082", "ret", ""), (0x37FA, "8082", "ret", "")])
                                      + "\n00003000 <_start>:", 0x37F2, 0x37FA)
        == ins([(0x37F2, "dbbff0ef", "jal", "0x3598"), (0x37F6, "8082", "ret", "")]),
        "order": lambda: refuses(tool, tool.insns, listing([(0x3802, "8082", "ret", ""), (0x3800, "8082", "ret", "")]),
                                 0x3800, 0x3900),
        "ra": lambda: tool.renamed(ins(RA_OURS), ins(RA_STOCK), ra_names) == "a4>t5 s0>s2 s1>s0 s2>s1",
        "ra number": lambda: tool.renamed(ins(RA_OURS), ins(RA_STOCK), unit_names()) is None,
        "ra not bijective": lambda: tool.renamed(ins(RA_ONTO[0]), ins(RA_ONTO[1]), ra_names) is None,
        "ra mnemonic": lambda: tool.renamed(ins(RA_MNEMONIC[0]), ins(RA_MNEMONIC[1]), ra_names) is None,
        "ra line": lambda: tool.judge([(0x3800, 0x1A, init)], ins(RA_OURS), ins(RA_STOCK), set(), libs, PTR_TABLE,
                                      names=ra_names)[0][:2] == RA_LINES,
        "row in unit": lambda: value(((0x1A100, 0x8, ".rodata.t", "fn_03800.o"),), [(0x1A100, ONE)],
                                     [(0x1B200, ONE)]) == ("ADDR", ""),
        "row differs": lambda: value(((0x1A100, 0x8, ".rodata.t", "fn_03800.o"),), [(0x1A100, ONE)], [(0x1B200, TWO)])
        == ("DIFF", f"{VAL_NOTE} (contents differ in r at +0x0: ours 01000000 stock 02000000)"),
        "row other unit": lambda: value(((0x1A100, 0x8, ".rodata.t", "fn_04000.o"),), [(0x1A100, ONE)],
                                        [(0x1B200, ONE)]) == ("DIFF", f"{VAL_NOTE} (other unit fn_04000.o)"),
        "row extent": lambda: value(((0x1A100, 0x2, ".rodata.t", "fn_03800.o"),), [(0x1A100, ONE)], [(0x1B200, ONE)])
        == ("DIFF", f"{VAL_NOTE} (extent: r 0x4 B from 0x1a100, section 0x1a100 + 0x2)"),
        "named row": lambda: value(((0x1A100, 0x4, ".rodata.r", "tab.o"),)) == ("ADDR", ""),
        "named offset": lambda: value(((0x1A0FC, 0x8, ".rodata.r", "tab.o"),))
        == ("DIFF", f"{VAL_NOTE} (other unit tab.o)"),
        "lui constant": lambda: value(rows=()) == ("DIFF", VAL_NOTE),
        "lui leaves": lambda: tool.classify(ins(LEAVES[0]), ins(LEAVES[1]), unit_names())
        == ("DIFF", "ours 0x3800 lui a5, 0x1a | stock 0x3800 lui a5, 0x1b"),
        "merged entry": lambda: value(POOL_OTHER, [(0x1A100, ONE)], [(0x1B200, ONE)],
                                      {"fn_04000.o": {".rodata.pool": (CST4, TWO)},
                                       "fn_03800.o": {".rodata.f.cst4": (CST4, ONE)}}) == ("ADDR", ""),
        "merged other object": lambda: value(POOL_OTHER, [(0x1A100, ONE)], [(0x1B200, ONE)],
                                             {"fn_04000.o": {".rodata.pool": (CST4, ONE)}})
        == ("DIFF", f"{VAL_NOTE} (other unit: no mergeable entry of fn_03800.o is r 01000000)"),
        "merged cut": lambda: value(POOL_OTHER, [(0x1A100, ONE)], [(0x1B200, ONE)],
                                    {"fn_04000.o": {".rodata.pool": (CST4, ONE)},
                                     "fn_03800.o": {".rodata.f.cst8": ((True, False, 8), ONE + TWO)}})
        == ("DIFF", f"{VAL_NOTE} (cut entry: r 01000000 lies inside a longer entry of fn_03800.o)"),
        "string own": lambda: value(POOL_OTHER, [(0x1A100, b"ab\0\0\0\0\0\0")], [(0x1B200, b"ab\0\0")],
                                    {"fn_04000.o": {".rodata.pool": (STR1, b"")},
                                     "fn_03800.o": {".rodata.f.str1.1": (STR1, b"ab\0")}}) == ("ADDR", ""),
        "string past cut": lambda: value(POOL_OTHER, [(0x1A100, b"abX\0\0\0\0\0")], [(0x1B200, b"abY\0")],
                                         {"fn_04000.o": {".rodata.pool": (STR1, b"")},
                                          "fn_03800.o": {".rodata.f.str1.1": (STR1, b"abX\0")}},
                                         ((0x1B200, 0x2, "r"),))
        == ("DIFF", f"{VAL_NOTE} (string differs: ours 61625800 stock 61625900)"),
        "string not own": lambda: value(POOL_OTHER, [(0x1A100, b"ab\0\0\0\0\0\0")], [(0x1B200, b"ab\0\0")],
                                        {"fn_04000.o": {".rodata.pool": (STR1, b"ab\0")},
                                         "fn_03800.o": {".rodata.f.str1.1": (STR1, b"zz\0")}})
        == ("DIFF", f"{VAL_NOTE} (other unit: no string entry of fn_03800.o is 616200)"),
        "empty literal": lambda: value(POOL_OTHER, [(0x1A100, bytes(8))], [(0x1B200, bytes(4))],
                                       {"fn_04000.o": {".rodata.pool": (STR1, b"")},
                                        "fn_03800.o": {".rodata.f.str1.1": (STR1, b"ab\0\0", frozenset({0, 3}))}})
        == ("ADDR", ""),
        "empty padding": lambda: value(POOL_OTHER, [(0x1A100, bytes(8))], [(0x1B200, bytes(4))],
                                       {"fn_04000.o": {".rodata.pool": (STR1, b"")},
                                        "fn_03800.o": {".rodata.f.str1.1": (STR1, b"ab\0\0", frozenset({0}))}})
        == ("DIFF", f"{VAL_NOTE} (empty string at 0x1a100: no literal of fn_03800.o names a 00)"),
        "string no NUL": lambda: value(((0x1A100, 0x4, ".rodata.pool", "fn_04000.o"),), [(0x1A100, b"abcd\0\0\0\0")],
                                       [(0x1B200, b"abcd\0")],
                                       {"fn_04000.o": {".rodata.pool": (STR1, b"")},
                                        "fn_03800.o": {".rodata.f.str1.1": (STR1, b"abcd\0")}})
        == ("DIFF", f"{VAL_NOTE} (string at 0x1a100: no NUL before 0x1a104)"),
        "map": lambda: tool.functions(MAP, {"gamma": 0x3816, "main": 0x381C}, 0x3800, 0x3900) == MAP_FUNCS,
        "empty range": lambda: refuses(tool, tool.functions, MAP, {}, 0x5000, 0x5100),
        "printable": lambda: refuses(tool, tool.functions, [" .text.a\x1bb  0x0000000000003800  0x8 x.o"], {},
                                     0x3800, 0x3900),
        "judge": lambda: tool.judge(JUDGE_FUNCS, ins(JUDGE_OURS), ins(JUDGE_STOCK), set(), libs, JUDGE_TABLE)
        == (JUDGE_LINES + ["TOTAL BYTES 2 ADDR 0 DIFF 1 PTR 0 POOL 0 unnamed DIFF 1 flash loads 0 other-block 0 table 0"], 1)
        and tool.judge(JUDGE_FUNCS, ins(JUDGE_OURS), ins(JUDGE_STOCK), {"beta"}, libs, JUDGE_TABLE)
        == (JUDGE_LINES + ["TOTAL BYTES 2 ADDR 0 DIFF 1 PTR 0 POOL 0 unnamed DIFF 0 flash loads 0 other-block 0 table 0"], 0),
        "insn mix": lambda: tool.judge(MIX[0], ins(MIX[1]), ins(MIX[2]), set(), libs, MIX[3])[0][1]
        == "BYTES ours 0x3806 stock 0x3806    1 insns fn_03806.o:beta ",
        "insn end": lambda: [r[:5] for r in tool.judge(TAIL[0], ins(TAIL[1]), ins(TAIL[2]), set(), libs, TAIL[3])[0][:2]]
        == ["DIFF ", "BYTES"],
        "millicode": lambda: [tool.judge(*map_ins(extra_jump(0x3274)), m)[0][0][:5] for m in (MILLICODE, frozenset())]
        == ["DIFF ", "PTR  "],
        "vector jump": lambda: tool.judge(*map_ins(extra_jump(0x3100)), MILLICODE)[0][0][:5] == "PTR  ",
        "past millicode": lambda: tool.judge(*map_ins(extra_jump(0x3276)), MILLICODE)[0][0][:5] == "PTR  ",
        "table row": lambda: tool.starts(TABLE_HEAD + "fn_03800\t0x03800\t0x4\tctrl\n") == {"fn_03800": 0x3800}
        and refuses(tool, tool.starts, TABLE_HEAD + "fn_03800\t0x03800\n"),
        "unit row": lambda: tool.unit("fn_03800.o:a", PTR_TABLE) == "fn_03800"
        and tool.unit("ch32v30x_it.o:NMI_Handler", PTR_TABLE) is None
        and refuses(tool, tool.unit, "fn_04000.o:x", PTR_TABLE),
        "anchor": lambda: tool.anchor([0x3800, 0x3804], 0x3804) == 1 and refuses(tool, tool.anchor, [0x3800, 0x3804], 0x3802),
        "ptr swap": lambda: tool.judge(PTR_FUNCS, ins(PTR_SWAP[0]), ins(PTR_SWAP[1]), {"init"}, libs, PTR_TABLE)
        == ([PTR_LINE.format(7, "store 0x8 0x4010", "store 0x8 0x4020"), "TOTAL BYTES 0 ADDR 0 DIFF 0 PTR 1 POOL 0 unnamed DIFF 0 flash loads 0 other-block 0 table 0"], 1),
        "ptr rodata": lambda: tool.judge(PTR_FUNCS, ins(PTR_RODATA[0]), ins(PTR_RODATA[1]), set(), libs, PTR_TABLE)
        == (["ADDR  ours 0x3800 stock 0x3800    4 insns fn_03800.o:init ", "TOTAL BYTES 0 ADDR 1 DIFF 0 PTR 0 POOL 0 unnamed DIFF 0 flash loads 0 other-block 0 table 0"], 0),
        "ptr arg": lambda: tool.judge(PTR_FUNCS, ins(PTR_ARG[0]), ins(PTR_ARG[1]), {"init"}, libs, PTR_TABLE)
        == ([PTR_LINE.format(6, "site 0 - a0=0x4010 a1=0x4020", "site 0 - a0=0x4020 a1=0x4010"),
             "TOTAL BYTES 0 ADDR 0 DIFF 0 PTR 1 POOL 0 unnamed DIFF 0 flash loads 0 other-block 0 table 0"], 1),
        "ptr order": lambda: tool.judge(PTR_FUNCS, ins(PTR_ORDER[0]), ins(PTR_ORDER[1]), {"init"}, libs, PTR_TABLE)
        == ([PTR_LINE.format(6, "site 0 - a0=0x4010", "site 0 - a0=0x4020"), "TOTAL BYTES 0 ADDR 0 DIFF 0 PTR 1 POOL 0 unnamed DIFF 0 flash loads 0 other-block 0 table 0"], 1),
        "operand": lambda: refuses(tool, tool.classify, ins([(0x3800, "0001a7b7", "lui", "a5, zz")]),
                                   ins([(0x3800, "0001b7b7", "lui", "a5, 0x1b")]), libs),
        "named file": lambda: tool.names("crc8\nhal_chip_uid\n") == {"crc8", "hal_chip_uid"}
        and refuses(tool, tool.names, "crc8\nnot a name\n"),
        "stock sum": lambda: refuses(tool, tool.layout, bytes(16)),
        "link": lambda: not refuses(tool, tool.check_link, 1000.0, 1120.0)
        and refuses(tool, tool.check_link, 1000.0, 1121.0),
        "data table": lambda: tool.data_rows(DATA_TEXT) == ((0x19A7C, 0x4, "const_19a7c"), (0x1A388, 0x1000, "sin_lut"))
        and refuses(tool, tool.data_rows, DATA_TEXT.replace("object", "objekt", 1))
        and refuses(tool, tool.data_rows, DATA_TEXT + "bad row\n"),
        "section table": lambda: tool.section_table(READELF, OBJ_BYTES, "x.o") == {
            ".text": tool.Section(False, False, 0, b""), ".rodata.f.cst4": tool.Section(True, False, 4, b"\1\2\3\4"),
            ".rodata.f.str1.1": tool.Section(True, True, 1, b"ab\0", frozenset({1, 2})),
            ".comment": tool.Section(True, True, 1, b"")}
        and refuses(tool, tool.section_table, READELF, OBJ_BYTES[:-1], "x.o")
        and refuses(tool, tool.section_table, READELF.replace(" NOTYPE  LOCAL ", " NOTYPE, LOCAL "), OBJ_BYTES, "x.o"),
        "stock listing": lambda: not refuses(tool, tool.check_listing, "\na.elf:\tfile format x\n\n" + LISTING, LISTING_SUM)
        and not refuses(tool, tool.check_listing, "\nb.elf:\tfile format x\n\n" + LISTING, LISTING_SUM)
        and refuses(tool, tool.check_listing, LISTING.replace("c.li", "li"), LISTING_SUM)
        and refuses(tool, tool.check_listing, "", LISTING_SUM),
        "fifo": lambda: refuses(tool, tool.read, fifo) and tool.read(regular)[0] == b"motor",
        "022": lambda: tool.classify(*near, lib_names) == ("ADDR", "")
        and tool.classify(*near, lib_names._replace(libs=libs_022))
        == ("DIFF", "ours 0x3800 jal 0x12650 | stock 0x3800 jal 0x12654")
        and (tool.LAYOUTS[SHA_023].variant, tool.LAYOUTS[SHA_022].variant) == ("23", "22"),
        "library differs": lambda: tool.classify(*near, lib_names._replace(words=words({0x12650: ONE}, {0x12654: TWO})))
        == ("DIFF", "ours 0x3800 jal 0x12650 | stock 0x3800 jal 0x12654"),
        "auipc moved": lambda: tool.classify(ins(AUIPC[0]), ins(AUIPC[1]),
                                             unit_names(((0x19810, 0x4, ".rodata.q", "x.o"),), ((0x1A810, 0x4, "q"),)))
        == ("ADDR", ""),
        "pool word": lambda: judge(ADDR_OURS, ADDR_STOCK, set(), words({0x1A014: ONE, 0x12700: LIB},
                                                                       {0x1B018: TWO, 0x12800: LIB}))
        == ([f"POOL  {at}    5 insns {init} ours 0x3808 [0x1a014] 0x1 | stock 0x3808 [0x1b018] 0x2",
             POOL_TOTAL.format(0, 0, 0, 1, 1, 0, 0)], 1)
        and judge(ADDR_OURS, ADDR_STOCK, set(), words({0x1A014: ONE, 0x12700: LIB}, {0x1B018: ONE, 0x12800: LIB}))
        == ([f"ADDR  {at}    5 insns {init} ", POOL_TOTAL.format(0, 1, 0, 0, 1, 0, 0)], 0),
        "pool diff": lambda: judge(*POOL_DIFF, {"init"}, words({0x1A004: ONE}, {0x1B008: TWO}))
        == ([f"DIFF  {at}    3 insns {init} ours 0x3808 add a0, a0, a1 | stock 0x3808 sub a0, a0, a1"
             " pool ours only 0x1 | stock only 0x2", POOL_TOTAL.format(0, 0, 1, 0, 1, 0, 0)], 0),
        "pool ptr": lambda: tool.judge([(0x3800, 0x18, init)], ins(POOL_PTR[0]), ins(POOL_PTR[1]), {"init"}, libs,
                                       PTR_TABLE, frozenset(), words({0x1A004: ONE}, {0x1A004: TWO}))
        == ([f"PTR   {at}    7 insns {init} ours store 0x8 0x4010 | stock store 0x8 0x4020"
             " pool ours only 0x1 | stock only 0x2",
             "TOTAL BYTES 0 ADDR 0 DIFF 0 PTR 1 POOL 0 unnamed DIFF 0 flash loads 1 other-block 0 table 0"], 1),
        "pool order": lambda: judge(REACH["order"], REACH["order"], set(),
                                    words({0x1A004: ONE, 0x1A008: TWO}, {0x1A004: TWO, 0x1A008: ONE}))[0][0]
        == f"POOL  {at}    3 insns {init} ours 0x3804 [0x1a004] 0x1 | stock 0x3804 [0x1a004] 0x2",
        "pool block": lambda: reach("block") == POOL_TOTAL.format(1, 0, 0, 0, 0, 1, 0),
        "pool call": lambda: reach("call") == POOL_TOTAL.format(1, 0, 0, 0, 0, 1, 0),
        "pool table": lambda: reach("table") == POOL_TOTAL.format(1, 0, 0, 0, 0, 0, 1),
        "pool ram": lambda: reach("ram") == POOL_TOTAL.format(1, 0, 0, 0, 0, 0, 0),
        "data": lambda: tool.unit_data(DATA_MAP, PTR_TABLE) == (1, 2),
        "elf": lambda: tool.segments(elf(4, b"abcd")) == [(0x3000, b"abcd")]
        and refuses(tool, tool.segments, elf(4, b"abc")) and refuses(tool, tool.segments, b"\x7fELF\x01\x01")
        and refuses(tool, tool.segments, b"MZ"),
        "fill skip": lambda: [r[:5] for r in tool.judge(FILL_FUNCS, ins(FILL_OURS), ins(FILL_STOCK), {"alpha"}, libs,
                                                         FILL_TABLE)[0][:2]] == ["DIFF ", "BYTES"],
        "fill same unit": lambda: [r[:5] for r in tool.judge(SAME_FUNCS, ins(SAME), ins(SAME), set(), libs,
                                                              {"fn_03800": 0x3800})[0][:2]] == ["BYTES", "BYTES"],
        "fill rows": lambda: tool.placement(PLACE, FILL_TABLE, 0x5000) == ([FILL_ROW], [], [])
        and refuses(tool, tool.placement, PLACE.replace("\tvariant\n", "\n", 1), FILL_TABLE, 0x5000)
        and refuses(tool, tool.placement, PLACE.replace("\t0x03804\t", "\t0x03806\t"), FILL_TABLE, 0x5000)
        and refuses(tool, tool.placement, PLACE.replace("\t0x4\t0x2\t0x2\t", "\t0x4\t0x2\t0x1\t"), FILL_TABLE, 0x5000)
        and refuses(tool, tool.placement, PLACE + "fn_03806\n", FILL_TABLE, 0x5000),
        "data rows": lambda: tool.placement(PLACE + PLACE_DATA, FILL_TABLE, 0x5000) == ([FILL_ROW], [], [])
        and refuses(tool, tool.placement, PLACE + PLACE_DATA.replace("\t-\t", f"\t{'ab' * 32}\t"), FILL_TABLE, 0x5000),
        "moved rows": lambda: tool.placement(PLACE + PLACE_MOVED, MOVED_TABLE, 0x5000) == ([FILL_ROW], [MOVED_ROW], [])
        and refuses(tool, tool.placement, PLACE + PLACE_MOVED, MOVED_TABLE, 0x5001)
        and refuses(tool, tool.placement, PLACE + PLACE_MOVED.replace("\t0x4\t0x6\t", "\t0x4\t0x2\t"), MOVED_TABLE,
                    0x5000)
        and refuses(tool, tool.placement, PLACE + PLACE_MOVED, FILL_TABLE, 0x5000),
        "moved slot": lambda: tool.slots([MOVED_ROW], MOVED_TABLE, FILL_FUNCS, tool.reader([(0x3806, bytes(6))]))
        == (["FILL  fn_03806 0x3806 6 zero relocated"], 0)
        and tool.slots([MOVED_ROW], MOVED_TABLE, FILL_FUNCS, tool.reader([(0x3806, bytes(5) + b"\x01")]))
        == (["FILL  fn_03806 0x3806 6 BAD relocated"], 1)
        and tool.slots([MOVED_ROW], MOVED_TABLE, [(0x3808, 2, "fn_03808.o:delta")],
                       tool.reader([(0x3806, bytes(6))]))[1] == 1,
        "moved bounds": bounded,
        "moved home": lambda: tool.judge([(0x3800, 0x10, init)], ins(HOME_OURS), ins(HOME_STOCK), {"init"}, libs,
                                         PTR_TABLE, frozenset(), None, None, HOME)[0][0][:5] == "DIFF "
        and tool.judge([(0x3800, 0x10, init)], ins(HOME_OURS), ins(HOME_STOCK), {"init"}, libs, PTR_TABLE)[0][0][:5]
        == "PTR  ",
        "fill byte": lambda: tool.fills([FILL_ROW], FILL_FUNCS, tool.reader([(0x3802, bytes(2))]))
        == (["FILL  fn_03800 0x3802 2 zero"], 0)
        and tool.fills([FILL_ROW], FILL_FUNCS, tool.reader([(0x3802, b"\x01\x00")]))
        == (["FILL  fn_03800 0x3802 2 BAD"], 1)
        and tool.fills([FILL_ROW], FILL_FUNCS, tool.reader([]))[1] == 1,
        "fill end": lambda: tool.fills([FILL_ROW], [(0x3800, 4, "fn_03800.o:alpha")],
                                      tool.reader([(0x3802, bytes(2))]))[1] == 1,
        "mv alias": lambda: tool.classify(tool.insns(listing(MV_OURS), 0x3800, 0x3900),
                                          tool.insns(listing(MV_STOCK), 0x3800, 0x3900),
                                          unit_names(((0x1D000, 0x4, ".rodata.m", "x.o"),), ((0x1C0B8, 0x4, "m"),)))[0]
        == "ADDR"
        and tool.insns(listing(MV_OURS), 0x3800, 0x3900)[1:] == ins([(0x3804, "00050513", "addi", "a0, a0, 0"),
                                                                     (0x3808, "89b6", "mv", "s3, a3")]),
        "merge": merged_tail,
        "merge extra site": lambda: merge_kind(MERGE_CASE, {0x3808: ("fn_03800", FA)}) == "PTR  ",
        "merge target gone": lambda: merge_kind(merge_case([FA], [FA, FB]), {0x3804: ("fn_03800", FB)}) == "PTR  ",
        "merge stale": merge_stale,
        "merge site target": lambda: merge_kind(MERGE_CASE, {0x3808: ("fn_03800", FB), 0x380C: ("fn_03800", FB)})
        == "PTR  ",
        "merge no site": lambda: merge_kind(MERGE_CASE, {0x3806: ("fn_03800", FA), 0x380C: ("fn_03800", FB)})
        == "PTR  ",
        "merge ours only": lambda: merge_kind(merge_case([FA, FB, FC], [FA, FB, FA, FB]), TAIL_ROWS) == "PTR  ",
        "merge stores": lambda: tool.tails((collections.Counter({(8, 0x4010): 1}), [(FA, ())]),
                                           (collections.Counter({(8, 0x4020): 1}), [(FA, ()), (FA, ())]),
                                           [0x3800, 0x3804], {0x3804: FA}) is None
        and tool.tails((collections.Counter({(8, 0x4010): 1}), [(FA, ())]),
                       (collections.Counter({(8, 0x4010): 1}), [(FA, ()), (FA, ())]),
                       [0x3800, 0x3804], {0x3804: FA}) == [(0x3804, FA)],
        "merge unit": lambda: merge_kind(MERGE_CASE, {0x3808: ("fn_03900", FA), 0x380C: ("fn_03900", FB)})
        == "PTR  ",
        "merge pool": lambda: merge(merge_case([FA, FB], [FA, FB, FA, FB], POOL_HEAD),
                                    {0x3810: ("fn_03800", FA), 0x3814: ("fn_03800", FB)},
                                    readers=words({0x1A004: ONE}, {0x1B008: TWO}))[0][0]
        == "MERGE ours 0x3800 stock 0x3800    5 insns fn_03800.o:init merged tail 0x3810>0x4000 0x3814>0x4100"
        " pool ours only 0x1 | stock only 0x2",
        "merge table": lambda: tool.merged(TWO_VARIANTS, "23") == {0x3808: ("fn_03800", FA)}
        and tool.merged(MERGED_HEAD, "23") == {}
        and refuses(tool, tool.merged, "", "23")
        and refuses(tool, tool.merged, MERGED_HEAD.replace("reason", "why"), "23")
        and refuses(tool, tool.merged, MERGED_HEAD + "fn_03800\t23\t0x3808\t0x4000\n", "23")
        and refuses(tool, tool.merged, MERGED_HEAD + "fn_03800\t23\t0x3808\t0x4000\tshared tail\n", "23")
        and refuses(tool, tool.merged, MERGED_HEAD + 2 * "fn_03800\t23\t0x3808\t0x4000\tmerged tail\n", "23"),
        "merge variant": lambda: tool.merged(TWO_VARIANTS, "22") == {0x3808: ("fn_03800", FB)}
        and tool.merged(TWO_VARIANTS, "23") == {0x3808: ("fn_03800", FA)},
        "order pass": order_pass,
        "order target": lambda: order_kind(site_case([("jal", FA), ("jal", FC)], CALL_BA)) == "PTR  ",
        "order unlisted": lambda: order_kind(SWAP, frozenset()) == "PTR  "
        and order_kind(SWAP, frozenset({"fn_03900"})) == "PTR  ",
        "order stale": order_stale,
        "order object": order_object,
        "order kind": lambda: order_kind(site_case([("jal", FA), ("j", FB)], [("j", FB), ("jal", FA)])) == "ORDER"
        and order_kind(site_case(CALL_AB, [("j", FB), ("jal", FA)])) == "PTR  ",
        "order store": lambda: order_kind(site_case(CALL_AB, CALL_BA, STORE_HEAD)) == "PTR  "
        and order(site_case(CALL_AB, CALL_BA, (STORE_HEAD[0], STORE_HEAD[0])))[0][0] == ORDER_LINE.format(6, 1),
        "order addr": order_addr,
        "order pool": lambda: order(site_case(CALL_AB, CALL_BA, POOL_HEAD),
                                    readers=words({0x1A004: ONE}, {0x1B008: TWO}))[0][0]
        == ORDER_LINE.format(5, 0) + " pool ours only 0x1 | stock only 0x2",
        "order empty": lambda: tool.ordering({}, {}, set(), "23")
        == (["ORDERS given 0 (order.tsv lists no unit for 23): not judged"], 0),
        "order table": lambda: tool.ordered(TWO_ORDERS, "23", set()) == {"fn_03800": SUM_A}
        and tool.ordered(ORDERED_HEAD, "23", set()) == {}
        and refuses(tool, tool.ordered, "", "23", set())
        and refuses(tool, tool.ordered, ORDERED_HEAD.replace("object_sum", "sum"), "23", set())
        and refuses(tool, tool.ordered, ORDERED_HEAD + f"fn_03800\t23\tproof/a.rec\t{SUM_B}\n", "23", set())
        and refuses(tool, tool.ordered, ORDERED_HEAD + f"fn_03800\t23\tproof/a.rec\t{SUM_B}\t{SUM_A[1:]}\n", "23",
                    set())
        and refuses(tool, tool.ordered, TWO_ORDERS + f"fn_03800\t23\tproof/c.rec\t{SUM_A}\t{SUM_B}\n", "23", set())
        and refuses(tool, tool.ordered, TWO_ORDERS, "23", {"fn_03900"}),
        "order variant": lambda: tool.ordered(TWO_ORDERS, "22", set()) == {"fn_03900": SUM_B}
        and tool.ordered(TWO_ORDERS, "23", set()) == {"fn_03800": SUM_A},
        "arity pass": arity_pass,
        "arity arg": arity_arg,
        "arity same": arity_same,
        "arity unfound": arity_unfound,
        "arity call": arity_call,
        "arity tail": arity_tail,
        "arity callee": lambda: identify("out_puts", 0x76E2, 0x76E2) == []
        and refuses(tool, identify, "memcpy", 0x76E2, 0x76E2)
        and refuses(tool, identify, "memcpy", 0x161C8, 0x161C8, "jalr"),
        "arity callee unit": lambda: identify("out_puts", 0x76E2, 0x76E2) == []
        and refuses(tool, identify, "out_puts", 0x76E2, 0x76E4)
        and refuses(tool, identify, "out_write", 0x771E, 0x76E2),
        "arity callee outside": lambda: identify("memcpy", 0x161C8, 0x161C8)
        == [f"CALLEE fn_03800 23 memcpy 0x161c8 extent 0x8 ours {MEMCPY_SUM} stock {MEMCPY_SUM}"]
        and refuses(tool, identify, "memcpy", 0x161C8, 0x161CC)
        and refuses(tool, identify, "memcpy", 0x161C8, 0x161C8, "jal", MEMCPY_BYTES[:7] + b"\xff")
        and refuses(tool, identify, "empty", 0x161D0, 0x161D0)
        and refuses(tool, identify, "inner", 0x5000, 0x5000),
        "arity path": lambda: declares(memcpy_row(),
                                       construct(registers=2, line=1, name="GPIO_Init", path="sdk/EVT/gpio.h"))
        and not bad_row("0x3808", "0x3808", "include/string.h:1", "memcpy", "3")
        and bad_row("0x3808", "0x3808", "include/../string.h:1", "memcpy", "3")
        and bad_row("0x3808", "0x3808", "sdk/EVT/gpio.c:1", "GPIO_Init", "2")
        and bad_row("0x3808", "0x3808", "lib/string.h:1", "memcpy", "3"),
        "arity size_t": lambda: tool.registers(MEMCPY_LINE, "memcpy") == 3
        and tool.registers("void *malloc(size_t n);", "malloc") == 1,
        "arity unproven": arity_unproven,
        "arity empty": lambda: tool.arity_lines([], {}, set(), "23")
        == (["ARITY given 0 (arity.tsv lists no site for 23): not judged"], 0),
        "arity table": lambda: tool.arities(ARITY_HEAD, "23") == [] and refuses(tool, tool.arities, "", "23")
        and refuses(tool, tool.arities, ARITY_HEAD.replace("name", "member"), "23")
        and bad_row("0x3808", "0x3808", "src/ctrl.h:3", "construct", "9")
        and bad_row("0x3808", "0x3808", "src/ctrl.h:3", "1")
        and bad_row("0x3808", "0x3808", "../ctrl.h:3", "construct", "1")
        and bad_row("0x3808", "0x3900", "src/ctrl.h:3", "construct", "1", base=TWO_ARITIES)
        and bad_row("0x3900", "0x3808", "src/ctrl.h:3", "construct", "1", base=TWO_ARITIES),
        "arity variant": lambda: tool.arities(TWO_ARITIES, "23") == [construct()]
        and tool.arities(TWO_ARITIES, "22") == [construct(stock=0x380A)._replace(object_sum=SUM_B)],
        "arity prototype": lambda: declares(construct(), construct(registers=2, line=4, name="init"),
                                            construct(registers=0, line=6, name="start"),
                                            construct(registers=2, line=12, name="motor_stop"))
        and refuses(tool, tool.prototyped, [construct(registers=2)], roots)
        and refuses(tool, tool.prototyped, [construct(line=99)], roots)
        and refuses(tool, tool.prototyped, [construct()], {"src": scratch}),
        "arity name": lambda: declares(construct())
        and refuses(tool, tool.prototyped, [construct(registers=2, line=4)], roots),
        "arity uncountable": lambda: all(
            refuses(tool, tool.prototyped, [construct(registers=n, line=k, name=name)], roots)
            for n, k, name in ((2, 5, "set"), (2, 7, "log"), (1, 8, "old"), (2, 9, "apply"), (1, 10, "stamp"))),
        "moved formed": lambda: formed(0x5000, 0x3A04) == "ADDR" and formed(0x5006, 0x3A0A) == "ADDR",
        "moved other unit": lambda: formed(0x5010, 0x3A04) == "DIFF",
        "moved offset": lambda: formed(0x5004, 0x3A04) == "DIFF",
        "moved not relocated": lambda: formed(0x5000, 0x3A04, ()) == "DIFF" and formed(0x4FF8, 0x39FC) == "DIFF",
        "moved jump": lambda: jumped() == "DIFF" and jumped(()) == "DIFF",
        "grown row": lambda: tool.placement(GROWN_PLACE, GROWN_TABLE, 0x5000) == GROWN_ROWS,
        "grown size": lambda: refuses(tool, tool.placement, GROWN_HEAD + GROWN_ALPHA.replace("\t0x6\t", "\t0x4\t"),
                                      GROWN_TABLE, 0x5000),
        "grown fill": lambda: refuses(tool, tool.placement, GROWN_PLACE.replace("\t0x0\tgrown\t", "\t0x2\tgrown\t"),
                                      GROWN_TABLE, 0x5000),
        "over span kind": lambda: refuses(tool, tool.placement, GROWN_HEAD + GROWN_ALPHA.replace("\tgrown\t", "\tC\t"),
                                          GROWN_TABLE, 0x5000),
        "relocated exempt": lambda: tool.placement(GROWN_PLACE.replace("\t0x4\t0x4\t0x2\t", "\t0x4\t0x6\t0x2\t"),
                                                   GROWN_TABLE, 0x5000)[1] == [("fn_03804", 0x5000, 6, 4, 2)],
        "covered follower": lambda: refuses(tool, tool.placement, GROWN_HEAD + GROWN_ALPHA
                                            + f"fn_03804\tbeta\t0x03804\t0x4\t0x4\t0x0\tC\t{'ab' * 32}\t23\n",
                                            GROWN_TABLE, 0x5000),
        "covered fill": lambda: all(refuses(tool, tool.placement, GROWN_PLACE.replace("\t0x4\t0x2\trelocated",
                                                                                     f"\t0x4\t{fill}\trelocated"),
                                            GROWN_TABLE, 0x5000) for fill in ("0x4", "0x0"))
        and tool.placement(GROWN_PLACE.replace("\t0x6\t0x0\tgrown", "\t0x8\t0x0\tgrown").replace("\t0x2\trelocated",
                                                                                                 "\t0x0\trelocated"),
                           GROWN_TABLE, 0x5000)[1] == [("fn_03804", 0x5000, 4, 4, 0)],
        "covered slot": lambda: tool.slots(GROWN_ROWS[1], GROWN_TABLE, GROWN_FUNCS,
                                           tool.reader([(0x3800, b"\x01" * 6 + bytes(2))]))
        == (["FILL  fn_03804 0x3806 2 zero relocated"], 0)
        and tool.slots(GROWN_ROWS[1], GROWN_TABLE, GROWN_FUNCS, tool.reader([(0x3800, b"\x01" * 7 + bytes(1))]))[1] == 1
        and tool.slots(GROWN_ROWS[1], GROWN_TABLE, GROWN_FUNCS + [(0x3806, 2, "fn_03808.o:x")],
                       tool.reader([(0x3800, b"\x01" * 6 + bytes(2))]))[1] == 1,
        "covered whole": lambda: tool.slots([("fn_03804", 0x5000, 4, 4, 0)], GROWN_TABLE, GROWN_FUNCS,
                                            tool.reader([(0x3800, b"\x01" * 8)]))
        == (["FILL  fn_03804 0x3808 0 zero relocated"], 0),
        "displaced follower formed": lambda: formed(0x5002, 0x3806, tool.spans(
            tool.placement(GROWN_PLACE, GROWN_TABLE, 0x5000)[1], GROWN_TABLE)) == "ADDR",
        "grown count": lambda: tool.growth([], [], set())
        == ("GROWN given 0 (no grown row in placement.tsv): not judged", 0)
        and tool.growth([("fn_03800", 0x3800, 4)], [0x3800, 0x3804, 0x3808], {"fn_03800"})
        == ("GROWN given 1 judged 1", 0)
        and tool.growth([("fn_03800", 0x3800, 4)], [0x3800, 0x3806], {"fn_03800"}) == ("GROWN given 1 judged 0", 1)
        and tool.growth([("fn_03800", 0x3800, 4)], [0x3800], {"fn_03800"}) == ("GROWN given 1 judged 0", 1)
        and tool.growth([("fn_03800", 0x3800, 4)], [0x3800, 0x3804], set()) == ("GROWN given 1 judged 0", 1),
    }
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
    return f"{what} {given} given, {judged} judged", 1 if not given or judged != given else 0


def verdict(problems, counts):
    """The JUDGED line over counts and the exit: 1 on a problem or on a count of zero or short, else 0."""
    short = sum(bad for _, bad in counts)
    return "JUDGED " + "; ".join(text for text, _ in counts), 1 if problems or short else 0


def own_count(tally_of, verdict_of):
    """Whether verdict_of passes full counts and fails a problem, a count of zero and a short count."""
    full = tally_of("cases", 2, 2)
    return (full == ("cases 2 given, 2 judged", 0) and verdict_of([], [full]) == ("JUDGED cases 2 given, 2 judged", 0)
            and verdict_of(["x"], [full])[1] == 1 and verdict_of([], [full, tally_of("mutants", 0, 0)])[1] == 1
            and verdict_of([], [tally_of("mutants", 2, 1)])[1] == 1
            and verdict_of([], [tally_of("mutants", 2, 3)])[1] == 1)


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
        module = load(str(copy))
        if own_count(module.tally, module.verdict):
            problems.append(f"own mutant {name} passes own count")
    return problems, ran


def main():
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-mot-parity-selftest-", dir=base))
    problems, given, judged, ran, own_ran = [], 0, 0, 0, 0
    try:
        (scratch / "tool").mkdir()
        failed, given, judged = cases(load(str(TOOL)), scratch / "tool")
        problems += [f"tool fails {name}" for name in failed]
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
            if case not in cases(load(str(copy)), work)[0]:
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
    sys.exit(main())
