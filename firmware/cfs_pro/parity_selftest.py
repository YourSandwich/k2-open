"""Self-test for parity.py: a small stock image and the objects of its functions; each kind of difference must be
reported, and each mutant (a copy of the tool with one change) must fail the case named for it. No toolchain and no
subprocess; build.sh against Creality's image is the proof.
usage: python3 firmware/cfs_pro/parity_selftest.py
Prints a line per failure and a last line; exit 0 pass, 1 fail. GPLv3.
"""
import contextlib
import importlib.util
import io
import pathlib
import shutil
import struct
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
BASE = 0x08004000
HEADER = "function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs"
VAR, TEXT = 0x20000010, BASE + 0x20


def load(path):
    """Import a module from path."""
    spec = importlib.util.spec_from_file_location(f"{path.parent.name}_{path.stem}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


made = load(HERE / "runtime_parity_selftest.py")
elf, bl, BX_LR = made.elf, made.bl, made.BX_LR
FUNC, OBJECT, SECTION = made.FUNC, made.OBJECT, 3
LOCAL, GLOBAL, WEAK = made.LOCAL, made.GLOBAL, made.WEAK
ABS32, THM_CALL = made.ABS32, made.THM_CALL
NOP_BX = b"\x00\xbf\x70\x47"


def ours_a(call=THM_CALL):
    """foo: BL bar, the words &var and &text, bx lr. bar, a copy GCC made: the word &var, bx lr."""
    return elf([(".text.foo", bl(-4) + bytes(8) + BX_LR, 2), (".text.bar.constprop.0", bytes(4) + BX_LR, 2),
                (".bss.var", 4, 4), (".rodata.foo.str1.4", b"hi\0\0", 4)],
               [("foo", 1, 16, FUNC, GLOBAL, 1), ("bar.constprop.0", 1, 8, FUNC, LOCAL, 2),
                ("var", 0, 4, OBJECT, LOCAL, 3), ("", 0, 0, SECTION, LOCAL, 4)],
               [(1, 0, 2, call), (1, 4, 3, ABS32), (1, 8, 4, ABS32), (2, 0, 3, ABS32)])


def objects(**changes):
    """The objects by file name. The kernel has a weak function that stays, one that ours_b.o replaces, one that no row
    names, and two functions in one section."""
    made_of = {
        "ours_a.o": ours_a(),
        "ours_b.o": elf([(".text.irq", NOP_BX, 2)], [("irq", 1, 4, FUNC, GLOBAL, 1)]),
        "kernel_k.o": elf([(".text.hook", BX_LR, 2), (".text.irq", BX_LR, 2), (".text.unused", BX_LR, 2)],
                          [("hook", 1, 4, FUNC, WEAK, 1), ("irq", 1, 4, FUNC, WEAK, 2),
                           ("unused", 1, 4, FUNC, GLOBAL, 3)]),
        "kernel_s.o": elf([(".text", BX_LR, 2)], [("one", 1, 2, FUNC, GLOBAL, 1), ("two", 3, 2, FUNC, GLOBAL, 1)])}
    return {**made_of, **{name.replace("_o", ".o"): data for name, data in changes.items()}}


def stock(*edits):
    """Stock's image of those functions and the text; each edit (offset, bytes) written over it."""
    image = bytearray(bl(0x10 - 4) + struct.pack("<II", VAR, TEXT) + BX_LR + struct.pack("<I", VAR) + BX_LR
                      + BX_LR + NOP_BX + b"hi\0\0" + BX_LR)
    for at, data in edits:
        image[at:at + len(data)] = data
    return bytes(image)


ROWS = {"foo": (0x00, 16, "text"), "bar": (0x10, 8, "ours"), "hook": (0x18, 4, "RT-Thread nano"),
        "irq": (0x1C, 4, "ours"), "one": (0x24, 2, "linked"), "two": (0x26, 2, "linked")}


def checks(tool, scratch):
    """name -> a callable that is true when the tool passes the case."""

    def run(image=None, rows=None, order="ours_a.o .text.f* .bss.[!w]*", table=None, objs=None):
        """The tool's exit status and what it prints for a folder with these rows."""
        folder = pathlib.Path(tempfile.mkdtemp(dir=scratch))
        lines = [f"{name}\t{BASE + at:#x}\t{size:#x}\t{source}\t-\t-\t-\t-\t-"
                 for name, (at, size, source) in {**ROWS, **(rows or {})}.items() if source]
        (folder / "functions.tsv").write_text("\n".join([HEADER, *lines]) + "\n")
        (folder / "sources.txt").write_text("# origin file\nours a.c\nours b.c\nkernel k.c\n")
        (folder / "link_order.txt").write_text(f"# order\n{order}\n")
        paths = []
        for name, data in (objs or objects()).items():
            paths.append(folder / name)
            paths[-1].write_bytes(data)
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            status = tool.run(image or stock(), paths, folder, table)
        return status, said.getvalue()

    def says(text, **k):
        status, said = run(**k)
        return status == 1 and any(text in line for line in said.splitlines())

    def equal():
        status, said = run()
        return status == 0 and said == ("5 equal, 0 not equal; 0 functions of 0 bytes open\n"
                                        "Creality's own: 3 of 3 equal\n")

    def open_table():
        path = scratch / "open.tsv"
        run(image=stock((0x0C, b"\x71")), rows={"gone": (0x40, 6, "ours")}, table=path)
        return path.read_text() == ("address\tname\tsource\topen\n"
                                    "0x08004000\tfoo\ta.c\t1 bytes differ, the first at 0x800400c\n"
                                    "0x08004040\tgone\t-\tnot written\n")

    def refused():
        try:
            run(objs=objects(ours_a_o=ours_a(call=3)))
        except tool.rp.Refused as error:
            return "relocation of type 3" in str(error)
        return False

    def stock_sum():
        (scratch / "image").write_bytes(stock())
        said = io.StringIO()
        with contextlib.redirect_stderr(said):
            status = tool.main(["parity.py", str(scratch / "image"), str(scratch / "image")])
        return status == 2 and "is not stock's" in said.getvalue()

    return {
        "equal": equal,
        "byte": lambda: says("DIFFERS 0x8004000 foo (ours_a.o): 1 bytes differ", image=stock((0x0C, b"\x71"))),
        "branch target": lambda: says("bar.constprop.0 is at 0x8004010, stock goes to 0x8004018", image=stock((0, bl(0x18 - 4)))),
        "branch opcode": lambda: says("foo (ours_a.o): 1 bytes differ", image=stock((0, bl(0x10 - 4, link=False)))),
        "text": lambda: says("is not at 0x8004020", image=stock((0x21, b"o"))),
        "text end": lambda: says("is not at 0x8004020", image=stock((0x22, b"!"))),
        "variable": lambda: says("var is at 0x20000010 and at 0x20000014",
                                 image=stock((0x10, struct.pack("<I", VAR + 4)))),
        "weak": lambda: says("DIFFERS 0x8004018 hook (kernel_k.o)", image=stock((0x18, b"\x71"))),
        "no row": lambda: says("NO ROW bar (ours_a.o)", rows={"bar": (0, 0, "")}),
        "row place": lambda: says("two has the row 0x8004028, not 0x8004026", rows={"two": (0x28, 2, "linked")}),
        "outside": lambda: says("it does not fit into the image", rows={"hook": (0x26, 4, "RT-Thread nano")}),
        "not written": lambda: says("open 0x8004040 6 gone", rows={"gone": (0x40, 6, "ours")}),
        "order": lambda: says("NO SECTION ours_a.o .bss.v (link_order.txt)", order="ours_a.o .text.* .bss.v"),
        "order object": lambda: says("NO SECTION ours_c.o .text.* (link_order.txt)", order="ours_c.o .text.*"),
        "open table": open_table,
        "relocation": refused,
        "stock sum": stock_sum,
    }


MUTANTS = {
    "bytes": ("(section.body[k] ^ theirs[k]) & mask[k]", "0", "byte"),
    "branch mask": ("struct.pack_into(\"<H\", mask, offset + 2 * k, ~m & 0xFFFF)",
                    "struct.pack_into(\"<H\", mask, offset + 2 * k, 0)", "branch opcode"),
    "target": ("return None if (got - addend) & ~1 == want else", "return None if True else", "branch target"),
    "content": ("return bool(ours) and self.bytes_at(address, len(ours)) == ours", "return True", "text"),
    "content end": ('section.body.find(b"\\0", offset) + 1 if', 'section.body.find(b"\\0", offset) if', "text end"),
    "places": ("return None if place == got - addend else", "return None if True else", "variable"),
    "clone": ('return name if name in rows else CLONE.sub("", name)', "return name", "equal"),
    "all weak": ("if all(s.weak and s.name in strong for s in found):", "if all(s.weak for s in found):", "weak"),
    "no weak": ("if all(s.weak and s.name in strong for s in found):", "if False:", "equal"),
    "row place": ("for s in named if rows[s.name].address != address + (s.value & ~1)]", "for s in named if False]",
                  "row place"),
    "fit": ("if len(theirs) != section.size:", "if False:", "outside"),
    "called": ("called = {row_name(obj.symbols[number].name, rows)", "called = {obj.symbols[number].name", "no row"),
    "open": ("return 1 if failed or left or not equal else 0", "return 1 if failed or not equal else 0", "not written"),
    "order": ("for entry in idle_orders(folder, objects):", "for entry in ():", "order"),
    "own": ('LIBRARY = ("RT-Thread", ', 'LIBRARY = ("no library", ', "equal"),
    "kind": ("if kind not in (rp.ABS32, rp.THM_CALL, rp.THM_JUMP24) or offset", "if offset", "relocation"),
    "sum": ("if rp.hashlib.sha256(stock).hexdigest() != rp.STOCK_SHA:", "if False:", "stock sum"),
}


def cases(tool, scratch):
    """The names of the cases the tool fails; a case that raises fails."""
    failed = []
    for name, passes in checks(tool, scratch).items():
        try:
            if not passes():
                failed.append(name)
        except Exception as error:
            failed.append(name)
            print(f"{name}: {type(error).__name__}: {error}", file=sys.stderr)
    return failed


def main():
    """Run the cases on the tool and on each mutant."""
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-cfs-pro-parity-selftest-", dir=base))
    problems = []
    try:
        (scratch / "tool").mkdir()
        problems += [f"tool fails {name}" for name in cases(load(HERE / "parity.py"), scratch / "tool")]
        source = (HERE / "parity.py").read_text(encoding="utf-8")
        for k, (name, (old, new, case)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            folder = scratch / f"mutant_{k}"
            folder.mkdir()
            shutil.copy(HERE / "runtime_parity.py", folder)
            (folder / "parity.py").write_text(source.replace(old, new), encoding="utf-8")
            with contextlib.redirect_stderr(io.StringIO()):
                if case not in cases(load(folder / "parity.py"), folder):
                    problems.append(f"mutant {name} passes {case}")
    finally:
        shutil.rmtree(scratch)
    for problem in problems:
        print(problem)
    print("selftest", "FAIL" if problems else "pass", f"({len(MUTANTS)} mutants)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
