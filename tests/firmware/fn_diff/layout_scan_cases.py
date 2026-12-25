"""layout_scan.py's rules on built inputs: clean, a word in each range and in each margin, one past a margin, a word at
an odd offset only, an edge and a table value inside, and the inputs it must refuse to read.

usage: layout_scan_cases.py OUT_DIR (a new directory for the inputs). Prints each case that does not give its exit and
'cases given G judged J, as pinned P'; exit 0 only when all three are equal.
"""
import os
import struct
import subprocess
import sys

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "layout_scan.py")
LOAD, LOAD_END, REGION, REC_TOP, MIB = 0x9E830000, 0x9E8C3000, 0xC6980000, 0xC6994000, 0x100000
C_TEXT = """#define REGION %#x
#define REC_TOP %#x
static uint32_t word_value(uint32_t *s)
{
    static const uint32_t edges[] = {0, 1, 0x10000, 0xffffffff%s};
}
static uint64_t double_value(uint32_t *s)
{
    static const uint64_t edges[] = {0, 0x3ff0000000000000ull};
}
"""
HEADER = "function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs\n"


def elf(loads):
    """A little-endian ELF32 file with one PT_LOAD header per (vaddr, memsz)."""
    head = b"\x7fELF\x01\x01\x01" + bytes(9) + struct.pack("<HHIIIIIHHHHHH", 2, 40, 1, 0, 52, 0, 0, 52, 32,
                                                           len(loads), 40, 0, 0)
    return head + b"".join(struct.pack("<8I", 1, 0, v, v, 0, m, 5, 0x1000) for v, m in loads)


def write(path, data):
    """Write bytes or text to path."""
    with open(path, "wb") as f:
        f.write(data if isinstance(data, bytes) else data.encode())


def image(words, odd=None):
    """A 64-byte image of 4-aligned little-endian words, with one word written at offset 1 when odd is given."""
    data = bytearray(64)
    for i, w in enumerate(words):
        struct.pack_into("<I", data, 4 * i, w)
    if odd is not None:
        struct.pack_into("<I", data, 41, odd)
    return bytes(data)


def main(argv):
    """Run every case in a new OUT_DIR."""
    if len(argv) != 2 or os.path.exists(argv[1]):
        print("usage: layout_scan_cases.py OUT_DIR (must not exist)", file=sys.stderr)
        return 2
    out = argv[1]
    os.makedirs(out)
    path = {n: os.path.join(out, n) for n in ("c", "c_edge", "c_noregion", "elf", "elf_short", "tsv", "tsv_hit")}
    write(path["c"], C_TEXT % (REGION, REC_TOP, ""))
    write(path["c_edge"], C_TEXT % (REGION, REC_TOP, ", %#x" % (LOAD + 8)))
    write(path["c_noregion"], (C_TEXT % (REGION, REC_TOP, "")).replace("#define REGION", "#define REGION_"))
    write(path["elf"], elf([(LOAD, 0x5D000), (LOAD + 0x6D000, LOAD_END - LOAD - 0x6D000)]))
    write(path["elf_short"], elf([(LOAD, 0x1000)])[:60])
    write(path["tsv"], HEADER + "f\t0x08000100\t0x4\tours\t-\ti(0x2fffffe0)\ti\tword@0x20000000=7\t-\n")
    write(path["tsv_hit"], HEADER + "f\t0x08000100\t0x4\tours\t-\ti\ti\tword@0x20000000=%#x\t-\n" % (REC_TOP + 4))
    imgs = {
        "clean": image([0x08003000, LOAD - MIB - 4, REC_TOP + MIB, 0x30000000]),
        "load": image([LOAD]),
        "load_margin_below": image([LOAD - MIB]),
        "load_margin_above": image([LOAD_END + MIB - 4]),
        "region": image([REGION + 0x2000]),
        "region_margin_below": image([REGION - MIB]),
        "region_margin_above": image([REC_TOP + MIB - 4]),
        "odd_only": image([0], odd=LOAD + 0x100),
    }
    for name, data in imgs.items():
        write(os.path.join(out, name + ".bin"), data)
    std = [path["c"], path["elf"], path["tsv"], "--"]
    cases = [("clean", std + [os.path.join(out, "clean.bin")], 0)]
    cases += [(n, std + [os.path.join(out, n + ".bin")], 1) for n in imgs if n not in ("clean", "odd_only")]
    cases += [
        ("odd offset only informs", std + [os.path.join(out, "odd_only.bin")], 0),
        ("edge value inside", [path["c_edge"], path["elf"], path["tsv"], "--", os.path.join(out, "clean.bin")], 1),
        ("table value inside", [path["c"], path["elf"], path["tsv_hit"], "--", os.path.join(out, "clean.bin")], 1),
        ("no REGION", [path["c_noregion"], path["elf"], path["tsv"], "--", os.path.join(out, "clean.bin")], 2),
        ("short ELF", [path["c"], path["elf_short"], path["tsv"], "--", os.path.join(out, "clean.bin")], 2),
        ("no image", std, 2),
        ("missing image", std + [os.path.join(out, "absent.bin")], 2),
    ]
    judged = pinned = 0
    for name, args, want in cases:
        run = subprocess.run([sys.executable, "-I", TOOL] + args, capture_output=True, text=True, check=False)
        judged += 1
        if run.returncode == want:
            pinned += 1
        else:
            print("case %s: exit %d, want %d: %s" % (name, run.returncode, want, (run.stdout + run.stderr)[-300:]))
    print("cases given %d judged %d, as pinned %d" % (len(cases), judged, pinned))
    return 0 if judged == pinned == len(cases) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
