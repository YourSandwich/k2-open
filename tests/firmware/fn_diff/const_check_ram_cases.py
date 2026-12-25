"""const_check.py's RAM data rows on hand-built bytes: the packed-stream decoder (literals, zero runs, copies, count
bytes, and each refusal), the region table reader (a table found through __scatterload, a missing name, a wrong
start, an unknown handler, overlapping and oversized regions), the per-row verdict, the dump compare, and rows whose
initial bytes hold relocations, on hand-built objects (each word resolved, not judged, refused, the learned map put
back). Prints each case that does not give its result; exit 0 when none, 1 otherwise.
"""
import struct
import sys
from pathlib import Path
from typing import NamedTuple

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tests.firmware.fn_diff import const_check
from tests.firmware import rfd0_compare as rfd0

RAM, DEC, ZERO = 0x20000000, 0x08000100, 0x08000140
HALF = const_check.REGION_MAX // 2 + 4
REFUSED = "refused"

UNPACK_CASES = (
    ("two literals, two zeros", bytes([0x03, 0x02, 0xAA, 0xBB]), 4, b"\xaa\xbb\x00\x00"),
    ("three zeros", bytes([0x31]), 3, bytes(3)),
    ("a copy of run + 2 bytes from 2 back, overlapping", bytes([0x03, 0x00, 0xAA, 0xBB, 0x19, 0x02]), 5,
     b"\xaa\xbb\xaa\xbb\xaa"),
    ("count bytes for literals and run", bytes([0x00, 0x03, 0x02, 0xCC, 0xDD]), 4, b"\xcc\xdd\x00\x00"),
    ("a zero literal count", bytes([0x00, 0x00, 0x01]), 1, REFUSED),
    ("a copy from before the start", bytes([0x19, 0x01]), 3, REFUSED),
    ("a stream past the image", bytes([0x05]), 4, REFUSED),
    ("three zeros for a two-byte region", bytes([0x31]), 2, REFUSED),
)


def image(head=b"\x01\xa0\x90\xe8\x00\x0c", entries=((0x40, RAM, 4, DEC), (0, RAM + 0x10, 0x10, ZERO))):
    """At base 0x08000000: __scatterload's head (adr r0 to +8; ldmia.w r0, {r10, r11}), at +8 the two words naming the
    table at +0x20 relative to +8, the table, and at +0x40 a stream of 0xaa 0xbb and two zeros."""
    table = b"".join(struct.pack("<4I", load and 0x08000000 + load, run, size, h) for load, run, size, h in entries)
    body = head + bytes(2) + struct.pack("<2I", 0x18, 0x18 + len(table)) + bytes(16) + table
    return body.ljust(0x40, b"\x00") + bytes([0x03, 0x02, 0xAA, 0xBB])


ROWS = {"__scatterload": (0x08000000, 0x34, "p"), "clib_decompress": (DEC, 0x5A, "p"),
        "clib_zeroinit": (ZERO, 0x1C, "p")}
REGIONS = (const_check.Region(RAM, RAM + 4, "RW", b"\xaa\xbb\x00\x00"),
           const_check.Region(RAM + 0x10, RAM + 0x20, "ZI", bytes(0x10)))
TABLE_CASES = (
    ("an RW and a ZI entry", image(), ROWS, REGIONS),
    ("a ZI size's low two bits ignored, as clib_zeroinit ignores them",
     image(entries=((0x40, RAM, 4, DEC), (0, RAM + 0x10, 0x13, ZERO))), ROWS, REGIONS),
    ("no clib_zeroinit row", image(), {n: v for n, v in ROWS.items() if n != "clib_zeroinit"}, None),
    ("no adr r0 at __scatterload", image(head=b"\x01\xa1\x90\xe8\x00\x0c"), ROWS, REFUSED),
    ("an unknown handler", image(entries=((0x40, RAM, 4, 0x08000180),)), ROWS, REFUSED),
    ("overlapping regions", image(entries=((0x40, RAM, 4, DEC), (0, RAM, 0x10, ZERO))), ROWS, REFUSED),
    ("a region over REGION_MAX", image(entries=((0, RAM, const_check.REGION_MAX + 4, ZERO),)), ROWS, REFUSED),
    ("regions summing over REGION_MAX",
     image(entries=((0, RAM, HALF, ZERO), (0, RAM + const_check.REGION_MAX, HALF, ZERO))), ROWS, REFUSED),
)

VERDICT_CASES = (
    ("equal .data", (RAM, 2, "RW", b"\xaa\xbb"), None),
    ("a differing byte", (RAM, 2, "RW", b"\xaa\xbc"), "+0x1: ours 0xbc, stock 0xbb"),
    ("equal .bss", (RAM + 0x10, 4, "ZI", bytes(4)), None),
    ("ours .bss where stock unpacks zeros", (RAM + 2, 2, "ZI", bytes(2)),
     "ours .bss, stock's 0x20000000-0x20000004 is .data"),
    ("ours .bss, stock's .data with other bytes", (RAM, 2, "ZI", bytes(2)),
     "ours .bss, stock's 0x20000000-0x20000004 is .data; +0x0: ours 0x00, stock 0xaa"),
    ("ours .data with stock's zeroed bytes", (RAM + 0x10, 2, "RW", bytes(2)),
     "ours .data, stock's 0x20000010-0x20000020 is .bss"),
    ("ours a byte short", (RAM, 2, "RW", b"\xaa"), "0x1 bytes, stock 0x2"),
    ("across two regions", (RAM, 0x14, "RW", bytes(0x14)),
     "0x20000000+0x14 lies in no one region of stock's region table"),
)

DUMP = b"\xaa\xbb" + bytes(0x1E)
DUMP_CASES = (
    ("equal", DUMP, ("RAM image: equal, 2 regions 0x20000000-0x20000020 against the dump", False)),
    ("a differing byte", DUMP[:0x11] + b"\x01" + DUMP[0x12:],
     ("RAM image: DIFF at 0x20000011 (.bss): decoded 0x00, dump 0x01", True)),
    ("a short dump", DUMP[:0x18], ("RAM image: DIFF the dump's 0x18 bytes end before 0x20000020", True)),
)


def refused(f, *args):
    """f's result, or REFUSED when it raises const_check's bad-input error."""
    try:
        return f(*args)
    except rfd0.InputError:
        return REFUSED


class Obj(NamedTuple):
    """rfd0_compare.Object's parsed form, built by hand: what Check and Comparer read of an object."""
    path: str
    stem: str
    sections: list
    symbols: list
    relocs: dict


IMG, ABS32, REL32 = rfd0.BASE, rfd0.R_ARM_ABS32, 3
ALLOC, NOTYPE, PROGBITS, NOBITS = 0x2, 0, rfd0.SHT_PROGBITS, rfd0.SHT_NOBITS
OBJECT, SECTION, WRITE, STRINGS = rfd0.STT_OBJECT, rfd0.STT_SECTION, rfd0.SHF_WRITE, rfd0.SHF_STRINGS
RAM_ROWS = {"g_a": (RAM, 8, "data"), "g_b": (RAM + 8, 8, "data"), "g_z": (RAM + 0x20, 4, "data"),
            "buf": (RAM + 0x30, 4, "data"), "handler": (IMG + 0x100, 0x20, "p")}
TARGETS = (
    (".rodata.str1.1", PROGBITS, ALLOC | STRINGS, b"get_uniid\0get_uniie\0"),
    (".rodata.tbl", PROGBITS, ALLOC, b"\x11\x22\x33\x44"),
    (".rodata.tbl2", PROGBITS, ALLOC, bytes(4)),
    (".rodata.tbl3", PROGBITS, ALLOC, bytes(4)),
    (".bss.sbuf", NOBITS, ALLOC | WRITE, b""),
    (".data.wbuf", PROGBITS, ALLOC | WRITE, bytes(4)),
    (".rodata.nonul", PROGBITS, ALLOC | STRINGS, b"abc"),
)
# The name a case points at: (symbol name, its section or None when undefined, kind, local).
SYMBOLS = {
    "buf": ("buf", None, NOTYPE, False), "handler": ("handler", None, NOTYPE, False),
    "rowless": ("rowless", None, NOTYPE, False), "rowless_fn": ("rowless_fn", None, NOTYPE, False),
    "str": ("", ".rodata.str1.1", SECTION, True), "tbl": ("tbl", ".rodata.tbl", OBJECT, True),
    "tbl2": ("tbl2", ".rodata.tbl2", OBJECT, True), "tbl3": ("tbl3", ".rodata.tbl3", OBJECT, True),
    "sbuf": ("sbuf", ".bss.sbuf", OBJECT, True), "sbuf_sec": ("", ".bss.sbuf", SECTION, True),
    "wbuf": ("wbuf", ".data.wbuf", OBJECT, True), "nonul": ("", ".rodata.nonul", SECTION, True),
}
NESTED = {".rodata.tbl2": "rowless_fn", ".rodata.tbl3": "sbuf_sec"}
SEED = {"seed": [(1, "f")]}


def words(*values):
    """The values as little-endian 32-bit words."""
    return struct.pack(f"<{len(values)}I", *values)


def stock_image():
    """At rfd0.BASE: the string get_uniid at +0, the bytes 11 22 33 44 at +0x20, and the words tbl2 and tbl3 hold in
    stock at +0x30 and +0x40."""
    data = bytearray(0x200)
    data[0:10] = b"get_uniid\0"
    data[0x20:0x24] = b"\x11\x22\x33\x44"
    struct.pack_into("<I", data, 0x30, IMG + 0x201)
    struct.pack_into("<I", data, 0x40, RAM + 0x38)
    return bytes(data)


def ram_object(rows):
    """Object ram.o: each row (name, body, relocations as (section offset, type, target), then its symbol's size and
    offset in the section when they are not the body's whole) in .data.NAME, beside TARGETS, and word 0 of each NESTED
    table relocated; an addend sits in its word, as REL keeps it."""
    secs = [rfd0.Section("", 0, 0, b"")] + [rfd0.Section(f".data.{r[0]}", PROGBITS, ALLOC | WRITE, r[1]) for r in rows]
    secs += [rfd0.Section(*t) for t in TARGETS]
    k = {s.name: i for i, s in enumerate(secs)}
    syms = {n: rfd0.Symbol(name, 0, 4 if kind == OBJECT else 0, kind, local, False, k[sec] if sec else 0)
            for n, (name, sec, kind, local) in SYMBOLS.items()}
    for row in rows:
        size, value = row[3] if len(row) > 3 else len(row[1]), row[4] if len(row) > 4 else 0
        syms[row[0]] = rfd0.Symbol(row[0], value, size, OBJECT, False, False, k[f".data.{row[0]}"])
    relocs = {k[f".data.{r[0]}"]: {off: (rtype, syms[t]) for off, rtype, t in r[2]} for r in rows}
    relocs.update({k[sec]: {0: (ABS32, syms[t])} for sec, t in NESTED.items()})
    return Obj("ram.o", "ram", secs, list(syms.values()), relocs)


def ram_lines(cc, rows, stock):
    """ram_rows' lines over ram_object(rows), or REFUSED, with stock's RW bytes from RAM (g_a's, then g_b's) and
    cmp.learned seeded; and whether the seeded map came back as the same object, unchanged."""
    check = cc.Check(stock_image(), IMG, RAM_ROWS, [ram_object(rows)], {}, {})
    seed = {key: list(sites) for key, sites in SEED.items()}
    check.cmp.learned = seed
    regions = (cc.Region(RAM, RAM + 0x10, "RW", stock.ljust(0x10, b"\0")),
               cc.Region(RAM + 0x20, RAM + 0x40, "ZI", bytes(0x20)))
    got = refused(check.ram_rows, regions)
    return (got if got == REFUSED else tuple(got)), check.cmp.learned is seed and seed == SEED


NO_ROW = ", which no row or pin names"
RELOC_CASES = (
    ("a row's own address", (("g_a", words(0, 0), ((0, ABS32, "g_a"),)),), words(RAM, 0), ("RAM data g_a: equal",)),
    ("a row's address off by 4", (("g_a", words(4, 0), ((0, ABS32, "g_a"),)),), words(RAM, 0),
     ("RAM data g_a: DIFF +0x0: pointer to g_a is 0x20000000 in stock, not 0x20000004",)),
    ("an undefined untyped handler on a function row, bit 0 set", (("g_a", words(0, 0), ((0, ABS32, "handler"),)),),
     words(IMG + 0x101, 0), ("RAM data g_a: equal",)),
    ("an undefined untyped handler on a function row, stock's word without bit 0",
     (("g_a", words(0, 0), ((0, ABS32, "handler"),)),), words(IMG + 0x100, 0),
     ("RAM data g_a: DIFF +0x0: pointer to handler is 0x8003100 in stock, not 0x8003101",)),
    ("an undefined target on a data row, bit 0 clear", (("g_a", words(0, 0), ((0, ABS32, "buf"),)),),
     words(RAM + 0x30, 0), ("RAM data g_a: equal",)),
    ("a string by its text", (("g_a", words(0, 0), ((0, ABS32, "str"),)),), words(IMG, 0), ("RAM data g_a: equal",)),
    ("a string a letter off", (("g_a", words(10, 0), ((0, ABS32, "str"),)),), words(IMG, 0),
     ("RAM data g_a: DIFF +0x0: string b'get_uniie' is not at 0x8003000 in stock",)),
    ("read-only bytes", (("g_a", words(0, 0), ((0, ABS32, "tbl"),)),), words(IMG + 0x20, 0), ("RAM data g_a: equal",)),
    ("a relocated row in ZI", (("g_z", words(0), ((0, ABS32, "g_z"),)),), b"",
     ("RAM data g_z: DIFF ours .data, stock's 0x20000020-0x20000040 is .bss; +0x0: pointer to g_z is 0x0 in stock, "
      "not 0x20000020",)),
    ("a writable target with no row", (("g_a", words(0, 0), ((0, ABS32, "wbuf"),)),), words(RAM + 0x38, 0),
     ("RAM data g_a: not judged: +0x0 reaches ram:wbuf" + NO_ROW,)),
    ("an undefined target with no row", (("g_a", words(0, 0), ((0, ABS32, "rowless"),)),), words(0, 0),
     ("RAM data g_a: not judged: +0x0 reaches rowless" + NO_ROW,)),
    ("a .bss target", (("g_a", words(0, 0), ((0, ABS32, "sbuf"),)),), words(RAM + 0x38, 0),
     ("RAM data g_a: not judged: +0x0 reaches ram:sbuf" + NO_ROW,)),
    ("a rowless function one level down in a read-only table", (("g_a", words(0, 0), ((0, ABS32, "tbl2"),)),),
     words(IMG + 0x30, 0), ("RAM data g_a: not judged: +0x0 reaches rowless_fn" + NO_ROW,)),
    ("a section symbol, named by its section", (("g_a", words(0, 0), ((0, ABS32, "sbuf_sec"),)),),
     words(RAM + 0x38, 0), ("RAM data g_a: not judged: +0x0 reaches .bss.sbuf" + NO_ROW,)),
    ("a section symbol below a read-only table", (("g_a", words(0, 0), ((0, ABS32, "tbl3"),)),), words(IMG + 0x40, 0),
     ("RAM data g_a: not judged: +0x0 reaches tbl3 (a section symbol of ram below it)" + NO_ROW,)),
    ("a rowless target the row sorting before it learned too",
     (("g_a", words(0, 0), ((0, ABS32, "rowless"),)), ("g_b", words(0, 0), ((0, ABS32, "rowless"),))), words(0, 0),
     ("RAM data g_a: not judged: +0x0 reaches rowless" + NO_ROW,
      "RAM data g_b: not judged: +0x0 reaches rowless" + NO_ROW)),
    ("a learned word, then a failing one", (("g_a", words(0, 4), ((0, ABS32, "rowless"), (4, ABS32, "g_a"))),),
     words(0, RAM + 8), ("RAM data g_a: DIFF +0x4: pointer to g_a is 0x20000008 in stock, not 0x20000004; "
                         "not judged: +0x0 reaches rowless" + NO_ROW,)),
    ("a failing word, then a learned one", (("g_a", words(4, 0), ((0, ABS32, "g_a"), (4, ABS32, "rowless"))),),
     words(RAM + 8, 0), ("RAM data g_a: DIFF +0x0: pointer to g_a is 0x20000008 in stock, not 0x20000004; "
                         "not judged: +0x4 reaches rowless" + NO_ROW,)),
    ("a differing byte before a learned word", (("g_a", b"\x01\x02\x03\x04" + words(0), ((4, ABS32, "rowless"),)),),
     b"\x01\x09\x03\x04" + words(0),
     ("RAM data g_a: DIFF +0x1: ours 0x02, stock 0x09; not judged: +0x4 reaches rowless" + NO_ROW,)),
    ("a failing word before a differing byte", (("g_a", words(4) + b"\x01\x02\x03\x04", ((0, ABS32, "g_a"),)),),
     words(RAM) + b"\x01\x09\x03\x04",
     ("RAM data g_a: DIFF +0x0: pointer to g_a is 0x20000000 in stock, not 0x20000004",)),
    ("a relocation of another type", (("g_a", words(0, 0), ((0, REL32, "g_a"),)),), words(RAM, 0), REFUSED),
    ("a word across the row's end, inside its section", (("g_a", words(0, 0, 0), ((6, ABS32, "g_a"),), 8),),
     words(RAM, 0), REFUSED),
    ("a relocation inside the word at +0", (("g_a", words(0, 0), ((0, ABS32, "g_a"), (2, ABS32, "g_a"))),),
     words(RAM, 0), REFUSED),
    ("a relocation starting before the row", (("g_a", words(0, 0, 0), ((2, ABS32, "g_a"),), 8, 4),), words(RAM, 0),
     REFUSED),
    ("a bad relocation in a row of another size", (("g_a", words(0, 0, 0), ((0, REL32, "g_a"),)),), words(RAM, 0),
     REFUSED),
    ("a bad relocation after a differing byte", (("g_a", b"\x01\x02\x03\x04" + words(0), ((4, REL32, "rowless"),)),),
     b"\x01\x09\x03\x04" + words(0), REFUSED),
    ("a learning row, then a DIFF row",
     (("g_a", words(0, 0), ((0, ABS32, "rowless"),)), ("g_b", words(4, 0), ((0, ABS32, "g_b"),))),
     words(0, 0, RAM + 8, 0), ("RAM data g_a: not judged: +0x0 reaches rowless" + NO_ROW,
                               "RAM data g_b: DIFF +0x0: pointer to g_b is 0x20000008 in stock, not 0x2000000c")),
    ("a learned word, then a string with no NUL", (("g_a", words(0, 0), ((0, ABS32, "rowless"), (4, ABS32, "nonul"))),),
     words(0, IMG), REFUSED),
    ("an equal row after a not-judged row",
     (("g_a", words(0, 0), ((0, ABS32, "rowless"),)), ("g_b", words(0, 0), ((0, ABS32, "g_b"),))),
     words(0, 0, RAM + 8, 0), ("RAM data g_a: not judged: +0x0 reaches rowless" + NO_ROW, "RAM data g_b: equal")),
)


def failures(cc):
    """A line per case whose result differs from the one it names."""
    lines = [f"FAIL unpack: {what}: {got!r}" for what, stream, size, want in UNPACK_CASES
             if (got := refused(cc.unpack, stream, 0, size)) != want]
    lines += [f"FAIL table: {what}: {got!r}" for what, img, rows, want in TABLE_CASES
              if (got := refused(cc.scatter_regions, img, 0x08000000, rows)) != want]
    lines += [f"FAIL verdict: {what}: {got!r}" for what, args, want in VERDICT_CASES
              if (got := cc.ram_verdict(*args, REGIONS)) != want]
    lines += [f"FAIL dump: {what}: {got!r}" for what, dump, want in DUMP_CASES
              if (got := cc.dump_verdict(REGIONS, dump)) != want]
    for what, rows, stock, want in RELOC_CASES:
        try:
            got, restored = ram_lines(cc, rows, stock)
        except Exception as e:  # a crash of the judge under test is this case's failure, not the run's end
            lines.append(f"FAIL reloc: {what}: raised {type(e).__name__}: {e}")
            continue
        if got != want:
            lines.append(f"FAIL reloc: {what}: {got!r}")
        if not restored:
            lines.append(f"FAIL reloc: {what}: the seeded learned map did not come back unchanged")
    return lines


if __name__ == "__main__":
    bad = failures(const_check)
    n = len(UNPACK_CASES) + len(TABLE_CASES) + len(VERDICT_CASES) + len(DUMP_CASES) + len(RELOC_CASES)
    print("\n".join(bad + [f"const_check_ram_cases: {n} cases, {len(bad)} failed"]))
    sys.exit(1 if bad else 0)
