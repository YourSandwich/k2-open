"""Byte parity of stock cfs6_100_G31's GCC runtime with gcc-arm-none-eabi-9-2019-q4-major (cfs_pro_firmware.md,
"The GCC runtime"). Each linked row, and each ours row whose object is given, places its section at stock's address:
equal bytes with relocation fields masked, each field holding its symbol's address from a placed section or the table
(else UNJUDGED); every byte of the two blocks is a placed section, an ours row, or zero pad below the next alignment.
usage: python3 -I firmware/cfs_pro/runtime_parity.py <stock image> <toolchain root> [ours object]...
Exit 0 all equal and covered, 1 a difference or an uncovered byte, 2 refused.
"""
import hashlib
import os
import pathlib
import re
import stat
import struct
import sys
from typing import NamedTuple

STOCK_SHA = "3964c5ce8cb1f2849d4ffe9eb8239ca5ec01fc62fd113543a5d1b8b3d957b7a0"
BASE = 0x08004000
BLOCKS = ((0x08004364, 0x08004EF0), (0x08019418, 0x0801AB3C))
GCC = "lib/gcc/arm-none-eabi/9.2.1/thumb/v7e-m/nofp"
NEWLIB = "arm-none-eabi/lib/thumb/v7e-m/nofp"
LIBS = {
    "libgcc.a": (f"{GCC}/libgcc.a", "446df0c92e9c6a1bd4896e7e52745f8c80ab7135eeede6ba7ab8fecc15d94b18"),
    "crti.o": (f"{GCC}/crti.o", "672b1d289711e8b59dce3db70d7e29bc5057e2e100de699797cf865afdd4069b"),
    "crtn.o": (f"{GCC}/crtn.o", "0b02f878c4410767f54b8feea6ad12d69a9a68beb67be369ba277223828ef6fc"),
    "libc_nano.a": (f"{NEWLIB}/libc_nano.a", "96e3c114d963224bd33af3206dd0ae472c52ffb5153900339e9d304f8bf609f9"),
    "libnosys.a": (f"{NEWLIB}/libnosys.a", "cb8e94bcc157567904ac7f41c53f4ca7adf22c6c219d53767ec1ccdf6817b17a"),
}
TABLE = pathlib.Path(__file__).with_name("functions_runtime.tsv")
HEADER = "function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs"
MAX_FILE = 16 << 20
NAME = re.compile(r"^[A-Za-z_][\w.]*$")
HEX = re.compile(r"^0x[0-9a-f]{1,8}$")
KNOWN = re.compile(r"^(?:([\w.+-]+\.a)\(([\w.+-]+\.o)\)|([\w.+-]+\.o))$")
OURS_OBJECT = re.compile(r"^([\w.+-]+\.o)(?:; |$)")
SHT_RELA, SHT_SYMTAB, SHT_NOBITS, SHT_REL = 4, 2, 8, 9
STT_FUNC, STT_SECTION = 2, 3
ABS32, THM_CALL, THM_JUMP24 = 2, 10, 30
BRANCH_MASK = (0x07FF, 0x2FFF)
NOP_W = 0x8000F3AF


class Refused(Exception):
    """An input this tool does not judge, and why."""


class Row(NamedTuple):
    name: str
    address: int
    size: int
    linked: bool
    known: str
    data: bool


class Section(NamedTuple):
    name: str
    kind: int
    body: bytes
    size: int
    align: int


class Symbol(NamedTuple):
    name: str
    value: int
    size: int
    kind: int
    local: bool
    weak: bool
    section: int


class Object(NamedTuple):
    label: str
    sections: list[Section]
    symbols: list[Symbol]
    relocs: dict[int, list[tuple[int, int, int]]]


def read(path):
    """A regular file's bytes (at most MAX_FILE); a FIFO or other special file is refused unread."""
    try:
        with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK), "rb") as f:
            if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
                raise Refused(f"{path} is not a regular file")
            data = f.read(MAX_FILE + 1)
    except OSError as e:
        raise Refused(f"{path}: {e.strerror}") from None
    if len(data) > MAX_FILE:
        raise Refused(f"{path} is over {MAX_FILE} bytes")
    return data


def field(fmt, data, at, label):
    try:
        return struct.unpack_from(fmt, data, at)
    except struct.error:
        raise Refused(f"{label}: cut short at {at:#x}") from None


def ascii_name(raw, label):
    try:
        return raw.decode("ascii")
    except UnicodeDecodeError:
        raise Refused(f"{label}: a name that is not ASCII") from None


def text(blob, at, label):
    end = blob.find(b"\0", at)
    if at >= len(blob) or end < 0:
        raise Refused(f"{label}: name offset {at:#x} outside its string table")
    return ascii_name(blob[at:end], label)


def members(label, data):
    """Each member's bytes of a GNU ar archive, by name; a name may repeat."""
    if not data.startswith(b"!<arch>\n"):
        raise Refused(f"{label} is not an ar archive")
    found, longnames, at = {}, b"", 8
    while at < len(data):
        head = data[at:at + 60]
        size = head[48:58].strip()
        if len(head) < 60 or head[58:] != b"`\n" or not size.isdigit():
            raise Refused(f"{label}: bad member header at {at:#x}")
        body = data[at + 60:at + 60 + int(size)]
        if len(body) != int(size):
            raise Refused(f"{label}: member at {at:#x} cut short")
        name = head[:16].rstrip(b" ")
        if name == b"//":
            longnames = body
        elif name != b"/":
            if name[:1] == b"/" and name[1:].isdigit():
                name = longnames[int(name[1:]):].split(b"/\n", 1)[0]
            key = ascii_name(name.rstrip(b"/"), label)
            if not key:
                raise Refused(f"{label}: a member without a name at {at:#x}")
            found.setdefault(key, []).append(body)
        at += 60 + len(body) + len(body) % 2
    return found


def member(found, name, label):
    bodies = found.get(name, [])
    if len(bodies) != 1:
        raise Refused(f"{label} holds {len(bodies)} members named {name}")
    return bodies[0]


def parse(label, data):
    """The sections, symbols and REL relocations of a 32-bit little-endian ARM relocatable object."""
    if data[:6] != b"\x7fELF\x01\x01" or field("<HH", data, 16, label) != (1, 40):
        raise Refused(f"{label} is not a 32-bit little-endian ARM relocatable object")
    (shoff,) = field("<I", data, 32, label)
    entsize, count, names = field("<HHH", data, 46, label)
    if entsize != 40 or names >= count:
        raise Refused(f"{label}: bad section header table")
    heads = [field("<10I", data, shoff + 40 * i, label) for i in range(count)]
    bodies = [b"" if h[1] == SHT_NOBITS else data[h[4]:h[4] + h[5]] for h in heads]
    if any(len(b) != h[5] for h, b in zip(heads, bodies) if h[1] != SHT_NOBITS):
        raise Refused(f"{label}: a section runs past the file")
    if any(h[1] == SHT_RELA for h in heads):
        raise Refused(f"{label}: RELA relocations")
    if any(h[1] in (SHT_SYMTAB, SHT_REL) and h[6] >= count for h in heads) or \
            any(h[1] == SHT_REL and h[7] >= count for h in heads):
        raise Refused(f"{label}: a section links past the header table")
    sections = [Section(text(bodies[names], h[0], label), h[1], b, h[5], max(h[8], 1)) for h, b in zip(heads, bodies)]
    tables = [i for i, h in enumerate(heads) if h[1] == SHT_SYMTAB]
    if len(tables) != 1:
        raise Refused(f"{label} has {len(tables)} symbol tables")
    raw, strings = bodies[tables[0]], bodies[heads[tables[0]][6]]
    symbols = [Symbol(text(strings, n, label), v, z, i & 0xF, i >> 4 == 0, i >> 4 == 2, x)
               for n, v, z, i, _, x in struct.iter_unpack("<IIIBBH", raw[:len(raw) // 16 * 16])]
    relocs = {}
    for h, b in zip(heads, bodies):
        if h[1] == SHT_REL:
            for offset, info in struct.iter_unpack("<II", b[:len(b) // 8 * 8]):
                if info >> 8 >= len(symbols):
                    raise Refused(f"{label}: a relocation names symbol {info >> 8}")
                relocs.setdefault(h[7], []).append((offset, info >> 8, info & 0xFF))
    return Object(label, sections, symbols, relocs)


def table(data):
    """The rows of functions_runtime.tsv; a malformed or repeated row is refused. A linked row's known column holds
    its members, joined by " + ", and may go on after "; " with a note."""
    lines = ascii_name(data, "the table").split("\n")
    if lines[0] != HEADER or lines[-1] != "":
        raise Refused("the table's header or last newline is not functions.tsv's")
    rows, seen = [], set()
    for n, line in enumerate(lines[1:-1], 2):
        f = line.split("\t")
        linked = len(f) == 9 and f[3] == "linked"
        members = f[4].split("; ", 1)[0] if linked else ""
        if (len(f) != 9 or not NAME.match(f[0]) or f[0] in seen or not HEX.match(f[1]) or not HEX.match(f[2])
                or f[3] not in ("linked", "ours")
                or linked and not all(KNOWN.match(k) for k in members.split(" + "))):
            raise Refused(f"table line {n} is malformed")
        seen.add(f[0])
        rows.append(Row(f[0], int(f[1], 16), int(f[2], 16), linked, members if linked else f[4], f[5] == "data"))
    return rows


def load(root, rows):
    """Each object a linked row names, parsed, by its label; every library file is checked against its pin."""
    files, objects = {}, {}
    for label in sorted({k for r in rows if r.linked for k in r.known.split(" + ")}):
        m = KNOWN.match(label)
        if m is None or (m[1] or m[3]) not in LIBS:
            raise Refused(f"{label} is in none of the pinned files")
        file = m[1] or m[3]
        if file not in files:
            path, pin = LIBS[file]
            data = read(root / path)
            if hashlib.sha256(data).hexdigest() != pin:
                raise Refused(f"{root / path} is not 9-2019-q4-major's (sha256 {pin[:8]})")
            files[file] = members(file, data) if m[1] else data
        objects[label] = parse(label, member(files[file], m[2], file) if m[2] else files[file])
    return objects


def ours_objects(paths, rows):
    """Each ours object given, by file name; one that no ours row's known column names first is refused."""
    named = {m[1] for r in rows if not r.linked and (m := OURS_OBJECT.match(r.known))}
    objects = {}
    for path in paths:
        if path.name not in named or path.name in LIBS or path.name in objects:
            raise Refused(f"{path.name} is not an ours object a row of the table names")
        objects[path.name] = parse(path.name, read(path))
    return objects


def members_of(row, objects):
    """The objects a row places: a linked row's members, an ours row's object when it was given, else none."""
    if row.linked:
        return row.known.split(" + ")
    m = OURS_OBJECT.match(row.known)
    return [m[1]] if m and m[1] in objects else []


def defines(obj, s, row):
    """Whether s is row's symbol: any definition for a data row, a function in a section with bytes otherwise."""
    if s.name != row.name:
        return False
    if row.data:
        return s.section != 0
    return s.kind == STT_FUNC and 0 < s.section < len(obj.sections) and obj.sections[s.section].kind != SHT_NOBITS


def size_of(obj, sym):
    """A function's bytes: its symbol size, or up to the next function of its section when the size is 0."""
    if sym.size:
        return sym.size
    start = sym.value & ~1
    later = [(s.value & ~1) for s in obj.symbols
             if s.section == sym.section and s.kind == STT_FUNC and (s.value & ~1) > start]
    return min(later, default=obj.sections[sym.section].size) - start


def branch(hw1, hw2):
    """The byte offset a Thumb-2 BL or B.W holds: S:I1:I2:imm10:imm11:0, I = not (J xor S)."""
    s = (hw1 >> 10) & 1
    i1 = ~((hw2 >> 13) ^ s) & 1
    i2 = ~((hw2 >> 11) ^ s) & 1
    v = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1)
    return v - (1 << 25) if s else v


def place(rows, objects, fail):
    """{(label, section index): address} from the linked rows; each row's symbol and size are checked."""
    placed = {}

    def put(key, at, name):
        if placed.setdefault(key, at) != at:
            fail(f"CONFLICT {name}: {key[0]} {objects[key[0]].sections[key[1]].name} at {placed[key]:#x} and {at:#x}")

    for row in rows:
        labels = members_of(row, objects)
        if not labels:
            continue
        obj = objects[labels[0]]
        sym = next((s for s in obj.symbols if defines(obj, s, row)), None)
        if sym is None:
            fail(f"MISSING {row.name}: not defined in {labels[0]}")
            continue
        if row.data:
            continue
        put((labels[0], sym.section), row.address - (sym.value & ~1), row.name)
        end = row.address + size_of(obj, sym)
        for label in labels[1:]:
            piece = objects[label]
            index = next((i for i, s in enumerate(piece.sections) if s.name == obj.sections[sym.section].name), None)
            if index is None:
                fail(f"MISSING {row.name}: {label} has no {obj.sections[sym.section].name}")
                break
            align = piece.sections[index].align
            at = (end + align - 1) // align * align
            put((label, index), at, row.name)
            end = at + piece.sections[index].size
        if end - row.address != row.size:
            fail(f"SIZE {row.name}: the table says {row.size:#x}, the library {end - row.address:#x}")
    return placed


def judge(stock, base, blocks, rows, objects):
    """The verdict's lines, and its failures."""
    lines, failures, unjudged = [], [], {}
    placed = place(rows, objects, failures.append)
    by_name = {r.name: r for r in rows}
    names = {}
    for (label, index), at in placed.items():
        for s in objects[label].symbols:
            if s.section == index and not s.local and s.name:
                names.setdefault(s.name, at + s.value)

    def resolve(obj, s):
        if (obj.label, s.section) in placed:
            return placed[(obj.label, s.section)] + (0 if s.kind == STT_SECTION else s.value)
        if s.kind == STT_SECTION:
            return None
        if not s.local and s.name in names:
            return names[s.name]
        row = by_name.get(s.name)
        return None if row is None or row.linked and not row.data else row.address | (0 if row.data else 1)

    for (label, index), at in sorted(placed.items(), key=lambda kv: kv[1]):
        obj, sec = objects[label], objects[label].sections[index]
        theirs = stock[at - base:at - base + sec.size] if at >= base else b""
        where = f"{at:#010x} {sec.size:#06x} {label} {sec.name}"
        if len(theirs) != sec.size or not any(lo <= at and at + sec.size <= hi for lo, hi in blocks):
            failures.append(f"OUTSIDE {where}")
            continue
        mask, judged, bad = bytearray(b"\xff" * sec.size), 0, len(failures)
        if at % sec.align:
            failures.append(f"ALIGN {where}: not on {sec.align}")
        for offset, si, kind in obj.relocs.get(index, []):
            if kind not in (ABS32, THM_CALL, THM_JUMP24) or offset + 4 > sec.size:
                raise Refused(f"{label} {sec.name}: unhandled relocation (type {kind}) at {offset:#x}")
            sym = obj.symbols[si]
            p, s = at + offset, resolve(obj, sym)
            if kind == THM_CALL and sym.weak and s in (0, None):
                # GNU ld writes NOP.W over a BL to an undefined weak symbol, which the table holds at 0.
                mask[offset:offset + 4] = b"\0\0\0\0"
                (got,) = struct.unpack_from("<I", theirs, offset)
                seen, want = got, None if s is None else NOP_W
            elif kind == ABS32:
                mask[offset:offset + 4] = b"\0\0\0\0"
                (a,), (got,) = struct.unpack_from("<I", sec.body, offset), struct.unpack_from("<I", theirs, offset)
                seen = got
                want = None if s is None else (s + a) & 0xFFFFFFFF
            else:
                for k, m in enumerate(BRANCH_MASK):
                    mask[offset + 2 * k] &= ~m & 0xFF
                    mask[offset + 2 * k + 1] &= (~m >> 8) & 0xFF
                a = branch(*struct.unpack_from("<HH", sec.body, offset))
                got = branch(*struct.unpack_from("<HH", theirs, offset))
                seen = p + 4 + got
                want = None if s is None else (s + a - p) & ~1
            name = sym.name or obj.sections[sym.section].name
            if want is None:
                unjudged.setdefault(name, set()).add(seen)
            elif got != want:
                failures.append(f"TARGET {where}: {name} at {p:#x} holds {got:#x}, the link {want:#x}")
            else:
                judged += 1
        diff = next((k for k in range(sec.size) if (sec.body[k] ^ theirs[k]) & mask[k]), None)
        if diff is not None:
            failures.append(f"BYTES {where}: first difference at {at + diff:#x}")
        lines.append(f"{'EQUAL' if len(failures) == bad else 'DIFF '} {where} fields {judged}")

    starts = {r.address for r in rows if not r.data}
    for (label, index), at in placed.items():
        for s in objects[label].symbols:
            if s.section == index and s.kind == STT_FUNC and at + (s.value & ~1) not in starts:
                failures.append(f"UNLISTED {s.name}: {label} at {at + (s.value & ~1):#x} has no row")

    spans = sorted([(at, at + objects[l].sections[i].size, objects[l].sections[i].align)
                    for (l, i), at in placed.items()]
                   + [(r.address, r.address + r.size, 1) for r in rows if not r.data and not members_of(r, objects)])
    for lo, hi in blocks:
        at = lo
        for start, end, align in spans:
            if end <= lo or start >= hi:
                continue
            if start < at:
                failures.append(f"OVERLAP at {start:#x}: the span before ends at {at:#x}")
            elif start > at and (any(stock[at - base:start - base]) or start - at >= align):
                failures.append(f"GAP {at:#x}..{start:#x}: not zero pad below an alignment of {align}")
            at = max(at, end)
        if at < hi:
            failures.append(f"GAP {at:#x}..{hi:#x}: uncovered")
    for name in sorted(unjudged):
        lines.append(f"UNJUDGED {name}: stock {' '.join(f'{v:#x}' for v in sorted(unjudged[name]))}")
    return lines + failures, failures


def run(stock_path, root, ours_paths):
    stock = read(stock_path)
    if hashlib.sha256(stock).hexdigest() != STOCK_SHA:
        raise Refused(f"{stock_path} is not stock cfs6_100_G31 (sha256 {STOCK_SHA[:8]})")
    data = read(TABLE)
    rows = table(data)
    ours = ours_objects(ours_paths, rows)
    lines, failures = judge(stock, BASE, BLOCKS, rows, {**load(root, rows), **ours})
    head = (f"stock {STOCK_SHA[:8]}, table {hashlib.sha256(data).hexdigest()[:8]}, {len(rows)} rows, "
            f"ours objects: {' '.join(sorted(ours)) or 'none'}")
    tail = f"{sum(l.startswith('EQUAL') for l in lines)} sections equal, {len(failures)} failures"
    return [head] + lines + [tail], failures


def main(argv):
    if len(argv) < 3:
        print("usage: runtime_parity.py <stock image> <toolchain root> [ours object]...", file=sys.stderr)
        return 2
    try:
        lines, failures = run(pathlib.Path(argv[1]), pathlib.Path(argv[2]), [pathlib.Path(a) for a in argv[3:]])
    except Refused as e:
        print(f"REFUSED: {e}")
        return 2
    print("\n".join(lines))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
