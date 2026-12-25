"""Self-test for runtime_parity.py: synthetic ARM objects, archives and a stock image per rule, each refusal, and each
mutant (a copy of the tool with one change) failing the case named for it. No toolchain and no subprocess; the real
run against stock and the pinned libraries is the proof.
usage: python3 firmware/cfs_pro/runtime_parity_selftest.py
Prints a line per failure and a last line; exit 0 pass, 1 fail.
"""
import importlib.util
import os
import pathlib
import shutil
import struct
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("runtime_parity.py")
BASE = 0x1000
BLOCK = ((0x1000, 0x1024),)
BX_LR = b"\x70\x47\x00\xbf"
OBJECT, FUNC, COMMON = 1, 2, 0xFFF2
LOCAL, GLOBAL, WEAK = 0, 1, 2
ABS32, THM_CALL = 2, 10
HEADER = "function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs\n"
OURS_ROW = "\t0x1000\t0x4\tours\tx\t-\t-\t-\t-\n"
ROWS = [
    "foo\t0x1000\t0x16\tlinked\tliba.a(a.o)\t-\t-\t-\t-",
    "bar\t0x1018\t0x4\tlinked\tliba.a(b.o)\t-\t-\t-\t-",
    "bar2\t0x101c\t0x4\tlinked\tliba.a(c.o)\t-\t-\t-\t-",
    "helper\t0x1020\t0x4\tours\tstock's own helper\t-\t-\t-\t-",
    "baz\t0x20000000\t0x4\tlinked\tliba.a(b.o)\tdata\t-\t-\t-",
]
MUTANTS = {
    "byte compare": ("(sec.body[k] ^ theirs[k]) & mask[k]", "0", "flipped byte"),
    "branch mask": ("BRANCH_MASK = (0x07FF, 0x2FFF)", "BRANCH_MASK = (0xFFFF, 0xFFFF)", "branch opcode"),
    "branch want": ("want = None if s is None else (s + a - p) & ~1", "want = None if s is None else got",
                    "branch target"),
    "abs want": ("want = None if s is None else (s + a) & 0xFFFFFFFF", "want = None if s is None else got",
                 "abs target"),
    "thumb bit": ("row.address | (0 if row.data else 1)", "row.address", "equal"),
    "twin": ("return None if row is None or row.linked and not row.data else", "return None if True else", "equal"),
    "pad zero": ("any(stock[at - base:start - base])", "False", "nonzero pad"),
    "pad align": ("start - at >= align", "False", "wide pad"),
    "overlap": ("if start < at:", "if False:", "overlap"),
    "uncovered": ("if at < hi:", "if False:", "uncovered"),
    "outside": ("if len(theirs) != sec.size or not any(", "if len(theirs) != sec.size and not any(", "outside"),
    "align": ("if at % sec.align:", "if False:", "align"),
    "size": ("if end - row.address != row.size:", "if False:", "size"),
    "unlisted": ("and at + (s.value & ~1) not in starts:", "and False:", "unlisted"),
    "conflict": ("if placed.setdefault(key, at) != at:", "if placed.setdefault(key, at) != placed[key]:", "conflict"),
    "size-less": ("    if sym.size:\n        return sym.size\n", "    return sym.size\n", "pieces"),
    "piece align": ("at = (end + align - 1) // align * align", "at = end + align", "pieces"),
    "data definition": ("return s.section != 0", "return True", "data missing"),
    "nobits": (" and obj.sections[s.section].kind != SHT_NOBITS", "", "func in nobits"),
    "reloc type": ("if kind not in (ABS32, THM_CALL, THM_JUMP24) or offset", "if offset", "unhandled reloc"),
    "symbol index": ("if info >> 8 >= len(symbols):", "if False:", "elf symbol index"),
    "rela": ("if any(h[1] == SHT_RELA for h in heads):", "if False:", "elf rela"),
    "long names": ("name = longnames[int(name[1:]):].split(b\"/\\n\", 1)[0]", "name = name", "ar long names"),
    "member cut": ("if len(body) != int(size):", "if False:", "ar cut"),
    "pin": ("if hashlib.sha256(data).hexdigest() != pin:", "if False:", "pin"),
    "stock sum": ("if hashlib.sha256(stock).hexdigest() != STOCK_SHA:", "if False:", "stock sum"),
    "fifo": ("if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):", "if False:", "fifo"),
    "name": ('NAME = re.compile(r"^[A-Za-z_][\\w.]*$")', 'NAME = re.compile(r".")', "table name"),
    "note": ('f[4].split("; ", 1)[0] if linked else ""', 'f[4] if linked else ""', "table note"),
    "weak call": ("if kind == THM_CALL and sym.weak and s in (0, None):", "if False:", "weak"),
    "weak binding": ("i >> 4 == 2, x)", "False, x)", "weak"),
    "ours placed": ("return [m[1]] if m and m[1] in objects else []", "return []", "ours object"),
    "ours span": ("if not r.data and not members_of(r, objects)]", "if not r.data]", "ours object"),
    "ours named": ("if path.name not in named or path.name in LIBS", "if path.name in LIBS", "ours refused"),
}


def load(path):
    """Import a copy of the tool from path."""
    spec = importlib.util.spec_from_file_location(f"runtime_parity_{abs(hash(path))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def elf(sections, symbols, relocs=()):
    """An ARM relocatable object: sections (name, bytes or a NOBITS size, align) from index 1, symbols (name, value,
    size, type, binding, section) from index 1, relocs (section, offset, symbol, type)."""
    shstr, strs = bytearray(b"\0"), bytearray(b"\0")

    def name(blob, text):
        blob += text.encode() + b"\0"
        return len(blob) - len(text) - 1

    entries = [(0, 0, 0, 0, 0, b"", 0)]
    for sec, body, align in sections:
        nobits = isinstance(body, int)
        entries.append((name(shstr, sec), 8 if nobits else 1, 0, 0, align, b"" if nobits else body,
                        body if nobits else len(body)))
    targets = sorted({r[0] for r in relocs})
    symtab = 1 + len(sections) + len(targets)
    for t in targets:
        body = b"".join(struct.pack("<II", off, sym << 8 | kind) for sec, off, sym, kind in relocs if sec == t)
        entries.append((name(shstr, ".rel" + sections[t - 1][0]), 9, symtab, t, 4, body, len(body)))
    syms = bytes(16) + b"".join(struct.pack("<IIIBBH", name(strs, n), v, z, bind << 4 | kind, 0, x)
                                for n, v, z, kind, bind, x in symbols)
    entries.append((name(shstr, ".symtab"), 2, symtab + 1, 0, 4, syms, len(syms)))
    entries.append((name(shstr, ".strtab"), 3, 0, 0, 1, bytes(strs), len(strs)))
    entries.append((name(shstr, ".shstrtab"), 3, 0, 0, 1, b"", 0))
    entries[-1] = entries[-1][:5] + (bytes(shstr), len(shstr))
    out, heads = bytearray(52), b""
    for n, kind, link, info, align, body, size in entries:
        heads += struct.pack("<10I", n, kind, 0, 0, len(out), size, link, info, align, 16 if kind == 2 else 0)
        out += body
    shoff = len(out)
    out += heads
    out[0:6] = b"\x7fELF\x01\x01"
    struct.pack_into("<HHI", out, 16, 1, 40, 1)
    struct.pack_into("<I", out, 32, shoff)
    struct.pack_into("<HHH", out, 46, 40, len(entries), len(entries) - 1)
    return bytes(out)


def ar(entries):
    """A GNU ar archive of (raw member name, bytes)."""
    out = b"!<arch>\n"
    for name, body in entries:
        out += f"{name:<16}{0:<12}{0:<6}{0:<6}{644:<8}{len(body):<10}`\n".encode() + body + b"\n" * (len(body) % 2)
    return out


def bl(offset, link=True):
    """A Thumb-2 BL, or B.W when not link, holding offset."""
    v = offset & 0x1FFFFFF
    s = (v >> 24) & 1
    j1, j2 = (((v >> 23) & 1) ^ 1) ^ s, (((v >> 22) & 1) ^ 1) ^ s
    return struct.pack("<HH", 0xF000 | (s << 10) | ((v >> 12) & 0x3FF),
                       (0xD000 if link else 0x9000) | (j1 << 13) | (j2 << 11) | ((v >> 1) & 0x7FF))


def foo_object(extra=(), first=THM_CALL):
    """foo: BL bar, BL helper (a static the table holds as ours), the words &baz, &ext and &helper, then bx lr."""
    symbols = [("foo", 1, 22, FUNC, GLOBAL, 1), ("bar", 0, 0, 0, GLOBAL, 0), ("helper", 1, 4, FUNC, LOCAL, 2),
               ("baz", 0, 0, 0, GLOBAL, 0), ("ext", 0, 0, 0, GLOBAL, 0), *extra]
    relocs = [(1, 0, 2, first), (1, 4, 3, THM_CALL), (1, 8, 4, ABS32), (1, 12, 5, ABS32), (1, 16, 3, ABS32)]
    body = bl(-4) + bl(-4) + bytes(12) + b"\x70\x47"
    return elf([(".text.foo", body, 2), (".text.helper", BX_LR, 2)], symbols, relocs)


def objects(bar_align=4, b_extra=(), bar2: bytes | int = BX_LR, extra=()):
    return {"liba.a(a.o)": foo_object(extra),
            "liba.a(b.o)": elf([(".text.bar", BX_LR, bar_align)],
                               [("bar", 1, 4, FUNC, GLOBAL, 1), ("baz", 0, 4, OBJECT, GLOBAL, COMMON), *b_extra]),
            "liba.a(c.o)": elf([(".text.bar2", bar2, 2)], [("bar2", 1, 4, FUNC, GLOBAL, 1)])}


def stock_image(*edits):
    """Stock for ROWS: foo, two zero bytes of pad, bar, bar2, helper; each edit (address, bytes) written over it."""
    img = bytearray(0x24)
    img[0:4], img[4:8] = bl(0x1018 - 0x1004), bl(0x1020 - 0x1008)
    struct.pack_into("<III", img, 8, 0x20000000, 0x08001234, 0x1021)
    img[20:22], img[0x18:0x1C], img[0x1C:0x20], img[0x20:0x24] = b"\x70\x47", BX_LR, BX_LR, b"\x01\x02\x03\x04"
    for at, data in edits:
        img[at - BASE:at - BASE + len(data)] = data
    return bytes(img)


def edit(rows, index, column, value):
    fields = rows[index].split("\t")
    fields[column] = value
    return rows[:index] + ["\t".join(fields)] + rows[index + 1:]


def checks(tool, scratch):
    """name -> a callable that is true when the tool passes the case."""

    def verdict(stock=None, rows=ROWS, objs=None, block=BLOCK):
        parsed = {label: tool.parse(label, data) for label, data in (objs or objects()).items()}
        table = tool.table((HEADER + "".join(r + "\n" for r in rows)).encode())
        return tool.judge(stock or stock_image(), BASE, block, table, parsed)

    def fails(tag, **k):
        return any(f.startswith(tag) for f in verdict(**k)[1])

    def refuses(fn, *args, text=""):
        try:
            fn(*args)
        except tool.Refused as e:
            return text in str(e)
        return False

    def equal():
        lines, failures = verdict()
        return (failures == [] and "UNJUDGED ext: stock 0x8001234" in lines
                and sum(line.startswith("EQUAL") for line in lines) == 3
                and any(line.startswith("EQUAL 0x00001000") and line.endswith("fields 4") for line in lines))

    def pieces():
        init = elf([(".init", b"\x00\xb5\x00\xbf", 4)], [("_init", 1, 0, FUNC, GLOBAL, 1)])
        fini = elf([(".init", b"\x00\xbd\x00\xbf", 2)], [])
        rows = ["_init\t0x1000\t0x8\tlinked\tx.o + y.o\t-\t-\t-\t-"]
        stock = b"\x00\xb5\x00\xbf\x00\xbd\x00\xbf"
        return verdict(stock=stock, rows=rows, objs={"x.o": init, "y.o": fini}, block=((0x1000, 0x1008),))[1] == []

    def pin():
        path = scratch / "root" / tool.LIBS["libgcc.a"][0]
        path.parent.mkdir(parents=True)
        path.write_bytes(ar([("a.o/", foo_object())]))
        rows = tool.table((HEADER + "foo\t0x1000\t0x16\tlinked\tlibgcc.a(a.o)\t-\t-\t-\t-\n").encode())
        return refuses(tool.load, scratch / "root", rows, text="is not 9-2019-q4-major's")

    def fifo():
        os.mkfifo(scratch / "fifo")
        return refuses(tool.read, scratch / "fifo", text="is not a regular file")

    def stock_sum():
        (scratch / "image").write_bytes(b"not stock")
        return refuses(tool.run, scratch / "image", scratch, [], text="is not stock")

    helper_object = elf([(".text.helper", b"\x01\x02\x03\x04", 2)], [("helper", 1, 4, FUNC, GLOBAL, 1)])
    helper_rows = edit(ROWS, 3, 4, "h.o; stock's own helper")

    def ours_object():
        objs = {**objects(), "h.o": helper_object}
        lines, failures = verdict(rows=helper_rows, objs=objs)
        flipped = verdict(stock=stock_image((0x1022, b"\x09")), rows=helper_rows, objs=objs)[1]
        return (failures == [] and any(line.startswith("EQUAL 0x00001020") for line in lines)
                and any(f.startswith("BYTES 0x00001020") for f in flipped))

    def ours_refused():
        (scratch / "h.o").write_bytes(helper_object)
        (scratch / "free_r.o").write_bytes(helper_object)
        rows = tool.table((HEADER + "".join(r + "\n" for r in helper_rows)).encode())
        return (list(tool.ours_objects([scratch / "h.o"], rows)) == ["h.o"]
                and refuses(tool.ours_objects, [scratch / "free_r.o"], rows, text="is not an ours object"))

    def weak_call(stock, at_zero=True):
        """w: BL pf and the word &pf, pf undefined weak; at_zero adds the table's data row holding pf at 0."""
        obj = elf([(".text.w", bl(-4) + bytes(4), 2)], [("w", 1, 8, FUNC, GLOBAL, 1), ("pf", 0, 0, 0, WEAK, 0)],
                  [(1, 0, 2, THM_CALL), (1, 4, 2, ABS32)])
        rows = ["w\t0x1000\t0x8\tlinked\tw.o\t-\t-\t-\t-"] + ["pf\t0x0\t0x0\tours\tundefined\tdata\t-\t-\t-"] * at_zero
        return verdict(stock=stock, rows=rows, objs={"w.o": obj}, block=((0x1000, 0x1008),))

    def weak():
        nop = b"\xaf\xf3\x00\x80" + bytes(4)
        lines, failures = weak_call(nop)
        kept = weak_call(bl(0) + bytes(4))[1]
        free_lines, free_failures = weak_call(nop, at_zero=False)
        return (failures == [] and lines[0].endswith("fields 2") and any(f.startswith("TARGET") for f in kept)
                and free_failures == [] and "UNJUDGED pf: stock 0x0 0x8000f3af" in free_lines)

    def rela():
        data = bytearray(foo_object())
        struct.pack_into("<I", data, struct.unpack_from("<I", data, 32)[0] + 40 + 4, 4)
        return refuses(tool.parse, "x", bytes(data), text="RELA")

    swapped = edit(edit(ROWS, 1, 1, "0x101c"), 2, 1, "0x1018")
    data_row = "qux\t0x20000010\t0x4\tlinked\tliba.a(b.o)\tdata\t-\t-\t-"
    return {
        "equal": equal,
        "flipped byte": lambda: fails("BYTES", stock=stock_image((0x1014, b"\x71"))),
        "branch target": lambda: fails("TARGET", stock=stock_image((0x1000, bl(0x101A - 0x1004)))),
        "branch opcode": lambda: fails("BYTES", stock=stock_image((0x1000, bl(0x1018 - 0x1004, link=False)))),
        "abs target": lambda: fails("TARGET", stock=stock_image((0x1008, struct.pack("<I", 0x20000004)))),
        "moved row": lambda: fails("BYTES", rows=edit(ROWS, 0, 1, "0x1002")),
        "swapped names": lambda: fails("TARGET", rows=swapped),
        "uncovered": lambda: fails("GAP", rows=ROWS[:3] + ROWS[4:]),
        "nonzero pad": lambda: fails("GAP", stock=stock_image((0x1016, b"\x01"))),
        "wide pad": lambda: fails("GAP", objs=objects(bar_align=2)),
        "overlap": lambda: fails("OVERLAP", rows=edit(ROWS, 3, 1, "0x101e")),
        "outside": lambda: fails("OUTSIDE", block=((0x1004, 0x1024),)),
        "align": lambda: fails("ALIGN", objs=objects(bar_align=16)),
        "size": lambda: fails("SIZE", rows=edit(ROWS, 0, 2, "0x18")),
        "unlisted": lambda: fails("UNLISTED", objs=objects(extra=[("mid", 9, 0, FUNC, GLOBAL, 1)])),
        "conflict": lambda: fails("CONFLICT", objs=objects(extra=[("mid", 9, 0, FUNC, GLOBAL, 1)]),
                                  rows=ROWS + ["mid\t0x100a\t0xe\tlinked\tliba.a(a.o)\t-\t-\t-\t-"]),
        "pieces": pieces,
        "data missing": lambda: fails("MISSING", rows=ROWS + [data_row],
                                      objs=objects(b_extra=[("qux", 0, 0, 0, GLOBAL, 0)])),
        "func in nobits": lambda: fails("MISSING", objs=objects(bar2=4)),
        "unhandled reloc": lambda: refuses(verdict, None, ROWS, {**objects(), "liba.a(a.o)": foo_object(first=3)},
                                           text="unhandled relocation"),
        "table header": lambda: refuses(tool.table, b"function\n"),
        "table row": lambda: refuses(tool.table, (HEADER + "foo\t0x10g0\t0x4\tours\tx\t-\t-\t-\t-\n").encode()),
        "table note": lambda: tool.table(
            (HEADER + ROWS[0].replace("(a.o)", "(a.o); same as b") + "\n").encode())[0].known == "liba.a(a.o)",
        "table name": lambda: (len(tool.table((HEADER + "_strtol_l.isra.0" + OURS_ROW).encode())) == 1
                               and refuses(tool.table, (HEADER + "1x" + OURS_ROW).encode())),
        "table duplicate": lambda: refuses(tool.table, (HEADER + ROWS[3] + "\n" + ROWS[3] + "\n").encode()),
        "table known": lambda: refuses(tool.table, (HEADER + "foo\t0x1000\t0x4\tlinked\tlibx\t-\t-\t-\t-\n").encode()),
        "elf cut": lambda: refuses(tool.parse, "x", foo_object()[:60], text="cut short"),
        "elf rela": rela,
        "elf symbol index": lambda: refuses(tool.parse, "x", elf([(".text", BX_LR, 2)], [], [(1, 0, 99, THM_CALL)])),
        "ar long names": lambda: "lib_a-a-long-member-name.o" in tool.members(
            "x", ar([("/", b"\0\0\0\0"), ("//", b"lib_a-a-long-member-name.o/\n"), ("/0", b"body")])),
        "ar not": lambda: refuses(tool.members, "x", b"junk"),
        "ar cut": lambda: refuses(tool.members, "x", ar([("a.o/", b"1234")])[:-2], text="cut short"),
        "member count": lambda: (refuses(tool.member, {"a.o": [b"1", b"2"]}, "a.o", "x")
                                 and refuses(tool.member, {}, "a.o", "x")),
        "pin": pin,
        "fifo": fifo,
        "stock sum": stock_sum,
        "weak": weak,
        "ours object": ours_object,
        "ours refused": ours_refused,
    }


def cases(tool, scratch):
    """The names of the cases tool fails; a case that raises fails."""
    failed = []
    for name, passes in checks(tool, scratch).items():
        try:
            if not passes():
                failed.append(name)
        except Exception:
            failed.append(name)
    return failed


def main():
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-cfs6-runtime-parity-selftest-", dir=base))
    problems = []
    try:
        (scratch / "tool").mkdir()
        problems += [f"tool fails {name}" for name in cases(load(str(TOOL)), scratch / "tool")]
        source = TOOL.read_text()
        for k, (name, (old, new, case)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            copy = scratch / f"mutant_{k}.py"
            copy.write_text(source.replace(old, new))
            work = scratch / copy.stem
            work.mkdir()
            if case not in cases(load(str(copy)), work):
                problems.append(f"mutant {name} passes {case}")
    finally:
        shutil.rmtree(scratch)
    for problem in problems:
        print(problem)
    print("selftest", "FAIL" if problems else "pass", f"({len(MUTANTS)} mutants)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
