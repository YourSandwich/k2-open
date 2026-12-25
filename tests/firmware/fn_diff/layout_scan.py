"""call_diff's layout row: no image word and no fill value may name call_diff's load or its run region, 1 MiB each side.

usage: layout_scan.py CALL_DIFF_C CALL_DIFF_ELF TABLE... -- IMAGE...
Ranges: the ELF's PT_LOAD span, call_diff.c's REGION..REC_TOP. Values: call_diff.c's edges[] tables, every number in
the tables' args and fills (the boards' row tables; the selftest's own rows aim there on purpose). A 4-aligned image
word or a value inside refuses (exit 1); words at other offsets are printed and decide nothing; 2: bad input.
"""
import re
import struct
import sys

MARGIN = 0x100000
PT_LOAD = 1


class Refused(Exception):
    """An input this scan cannot read, with what failed."""


def read(path):
    """The bytes of path, or Refused naming it."""
    try:
        with open(path, "rb") as f:
            return f.read()
    except OSError as e:
        raise Refused("%s: %s" % (path, e.strerror)) from e


def load_span(path):
    """[lowest vaddr, highest vaddr + memsz) over the ELF32 little-endian file's PT_LOAD headers with memsz > 0."""
    data = read(path)
    if len(data) < 52 or data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise Refused("%s: not a little-endian ELF32 file" % path)
    phoff, = struct.unpack_from("<I", data, 28)
    phentsize, phnum = struct.unpack_from("<HH", data, 42)
    if phentsize != 32 or phnum == 0 or phoff + 32 * phnum > len(data):
        raise Refused("%s: program headers out of the file (%d at %#x)" % (path, phnum, phoff))
    spans = []
    for i in range(phnum):
        ptype, _, vaddr, _, _, memsz, _, _ = struct.unpack_from("<8I", data, phoff + 32 * i)
        if ptype == PT_LOAD and memsz > 0:
            spans.append((vaddr, vaddr + memsz))
    if not spans or max(hi for _, hi in spans) > 1 << 32:
        raise Refused("%s: no PT_LOAD with memory, or one past 4 GiB" % path)
    return min(lo for lo, _ in spans), max(hi for _, hi in spans)


def defines(text, path):
    """call_diff.c's REGION and REC_TOP, each defined once as a hex number."""
    got = []
    for name in ("REGION", "REC_TOP"):
        found = re.findall(r"^#define %s (0x[0-9a-fA-F]+)$" % name, text, re.M)
        if len(found) != 1:
            raise Refused("%s: %d definitions of %s" % (path, len(found), name))
        got.append(int(found[0], 16))
    if got[0] >= got[1]:
        raise Refused("%s: REGION %#x not below REC_TOP %#x" % (path, got[0], got[1]))
    return got[0], got[1]


def edge_tables(text, path):
    """(table name, its 32-bit words) per 'X_value' function's edges[]; a 64-bit entry gives its two halves."""
    tables = re.findall(r"(\w+_value)\([^)]*\)\s*\{\s*static const uint(32|64)_t edges\[\]\s*=\s*\{([^}]*)\}", text)
    if not tables:
        raise Refused("%s: no edges[] table" % path)
    out = []
    for name, bits, body in tables:
        words = []
        for tok in re.findall(r"0x[0-9a-fA-F]+|\d+", body):
            v = int(tok, 16 if tok.startswith("0x") else 10)
            words += [v & 0xFFFFFFFF] + ([v >> 32] if bits == "64" else [])
        out.append((name, words))
    return out


def table_values(path):
    """(row, number) for every number in the args (6th) and fills (8th) columns of a row table."""
    try:
        text = read(path).decode("utf-8")
    except UnicodeDecodeError as e:
        raise Refused("%s: not UTF-8" % path) from e
    out = []
    for line in text.splitlines():
        cols = line.split("\t")
        if len(cols) < 8 or cols[0] == "function":
            continue
        for tok in re.findall(r"0x[0-9a-fA-F]+|\b\d+\b", cols[5] + " " + cols[7]):
            out.append((cols[0], int(tok, 16 if tok.startswith("0x") else 10) & 0xFFFFFFFF))
    return out


def scan(argv):
    """The report lines and the exit code (0 clean, 1 refused) for the parsed arguments."""
    if "--" not in argv or len(argv) < 5:
        raise Refused("usage: layout_scan.py CALL_DIFF_C CALL_DIFF_ELF TABLE... -- IMAGE...")
    cut = argv.index("--")
    c_path, elf_path, tables, images = argv[1], argv[2], argv[3:cut], argv[cut + 1:]
    if cut < 3 or not images:
        raise Refused("usage: layout_scan.py CALL_DIFF_C CALL_DIFF_ELF TABLE... -- IMAGE... (no image given)")
    try:
        text = read(c_path).decode("utf-8")
    except UnicodeDecodeError as e:
        raise Refused("%s: not UTF-8" % c_path) from e
    load, region = load_span(elf_path), defines(text, c_path)
    ranges = (("load", load[0] - MARGIN, load[1] + MARGIN), ("run region", region[0] - MARGIN, region[1] + MARGIN))
    lines = ["range %s %#010x-%#010x (%#x-%#x with 1 MiB each side)" % (n, lo + MARGIN, hi - MARGIN, lo, hi)
             for n, lo, hi in ranges]
    bad = 0
    for path in images:
        data = read(path)
        counts = []
        for name, lo, hi in ranges:
            aligned = anyoff = 0
            for shift in range(4):
                usable = (len(data) - shift) // 4 * 4
                for i, (v,) in enumerate(struct.iter_unpack("<I", data[shift:shift + usable])):
                    if lo <= v < hi:
                        anyoff += 1
                        if shift == 0:
                            aligned += 1
                            lines.append("  HIT %s word at +%#x = %#010x (%s)" % (path, 4 * i, v, name))
            bad += aligned
            counts.append("%s aligned %d, any offset %d" % (name, aligned, anyoff))
        lines.append("%s: %d bytes; %s" % (path, len(data), "; ".join(counts)))
    lines.append("images given %d judged %d" % (len(images), len(images)))
    values = [("%s edges" % name, words) for name, words in edge_tables(text, c_path)]
    values += [(t, [v for _, v in table_values(t)]) for t in tables]
    for name, words in values:
        inside = [v for v in words for _, lo, hi in ranges if lo <= v < hi]
        bad += len(inside)
        lines.append("values %s: %d, inside %d%s" % (name, len(words), len(inside),
                                                      "".join(" %#010x" % v for v in inside)))
    lines.append("LAYOUT %s" % ("clean" if bad == 0 else "REFUSED: %d aligned words or values inside" % bad))
    return lines, 0 if bad == 0 else 1


def main(argv):
    """Print the report; exit 0 clean, 1 refused, 2 on a usage or input error."""
    try:
        lines, rc = scan(argv)
    except Refused as e:
        print("layout_scan: %s" % e, file=sys.stderr)
        return 2
    print("\n".join(lines))
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv))
