"""ram_cover.py on hand-built symbol tables, rows and const_check lines: which symbols are RAM objects (local ones,
COMMON, not read-only data, functions, sections or undefined ones), the rows and verdicts read, and the coverage verdict
with its counts (a missing row, a missing or 'not judged' verdict, verdicts of names not found, nothing found, nothing
judged, pinned rows). Prints each case that does not give its result; exit 0 when none, 1 otherwise.
"""
import sys
from pathlib import Path
from types import SimpleNamespace

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tests.firmware.fn_diff import ram_cover
from tests.firmware import rfd0_compare as rfd0

SECTIONS = [rfd0.Section("", 0, 0, b""), rfd0.Section(".data.a", 1, 0x3, b"\x01"),
            rfd0.Section(".bss.b", 8, 0x3, b""), rfd0.Section(".rodata.c", 1, 0x2, b"\x02"),
            rfd0.Section(".text.f", 1, 0x6, b"\x00\xbf")]


def sym(name, kind=rfd0.STT_OBJECT, local=False, shndx=1):
    """A 4-byte symbol at offset 0."""
    return rfd0.Symbol(name, 0, 4, kind, local, False, shndx)


OBJECT = SimpleNamespace(sections=SECTIONS, symbols=[
    sym("a"), sym("b", shndx=2), sym("s", local=True, shndx=2), sym("k", shndx=ram_cover.SHN_COMMON),
    sym("c", shndx=3), sym("f", kind=rfd0.STT_FUNC, shndx=4), sym(".data.a", kind=rfd0.STT_SECTION),
    sym("u", shndx=0), sym("w", kind=rfd0.STT_FUNC, shndx=1)])
OBJECT_WANT = ["a", "b", "s", "k"]

ROWS_TEXT = ("function\taddress\tsize\tstate\tsource\targs\n"
             "a\t0x20000000\t0x1\tours\t-\tdata\n"
             "pin\t0x20000100\t0x4\tours\tpinned to stock\tdata\n"
             "c\t0x08004000\t0x1\tours\t-\tdata\n"
             "f\t0x08003000\t0x2\tours\t-\tp\n"
             "f#set\t0x08003000\t0x2\tours\t-\tdata\n")
ROWS_WANT = {"a": 0x20000000, "pin": 0x20000100, "c": 0x08004000}

LINES_TEXT = ("RAM data a: equal\nRAM data b: DIFF ours .bss, stock's 0x20000000-0x20000bc4 is .data\n"
              "RAM data r: not judged: +0x0 reaches y, which no row or pin names\n"
              "RAM data x: DIFF +0x4: pointer to x is 0x20000008 in stock, not 0x20000004; not judged: +0x0 reaches y, "
              "which no row or pin names\nCONST data c: equal\n"
              "RAM image: equal, 2 regions 0x20000000-0x20006ee8 against the dump\n")
LINES_WANT = {"a": "equal", "b": "DIFF", "r": "not judged", "x": "DIFF"}

ROWS = {"a": 0x20000000, "b": 0x20000004, "pin": 0x20000100, "c": 0x08004000}
BOTH = {"a": "equal", "b": "DIFF"}


def counts(found, objs, total, rowed, judged, pinned):
    """ram_cover's counts line for these numbers."""
    return (f"RAM objects: {found} found in {objs} of {total} objects, {rowed} with a data row, {judged} judged; "
            f"outside ours' build: {pinned} RAM data rows pinned to stock (RT-Thread, library and app objects) and "
            "stock RAM with no row, not counted")


COVER_CASES = (
    ("every found object has a row and a verdict", [("x.o", "a"), ("x.o", "b")], ROWS, BOTH, 3,
     ([counts(2, 1, 3, 2, 2, 1)], True)),
    ("a static found with no row and no line", [("x.o", "a"), ("x.o", "b"), ("y.o", "s")], ROWS, BOTH, 2,
     (["RAM object s (y.o): no data row, no RAM data line", counts(3, 2, 2, 2, 2, 1)], False)),
    ("a row but 'not judged'", [("x.o", "a"), ("x.o", "b")], ROWS, {"a": "equal", "b": "not judged"}, 1,
     (["RAM object b (x.o): not judged", counts(2, 1, 1, 2, 1, 1)], False)),
    ("verdicts of names not found", [("x.o", "a")], ROWS, {"a": "equal", "z": "DIFF", "y": "not judged"}, 1,
     (["RAM data z: judged, not a RAM object of ours' build", "RAM data y: not judged, not a RAM object of ours' build",
       counts(1, 1, 1, 1, 1, 2)], False)),
    ("nothing found", [], ROWS, {}, 4, ([counts(0, 0, 4, 0, 0, 3)], False)),
    ("nothing judged", [("x.o", "a")], ROWS, {}, 1,
     (["RAM object a (x.o): no RAM data line", counts(1, 1, 1, 1, 0, 2)], False)),
)


def failures(rc):
    """A line per case whose result differs from the one it names."""
    lines = [f"FAIL ram_objects: {got!r}" for got in [rc.ram_objects(OBJECT)] if got != OBJECT_WANT]
    lines += [f"FAIL data_rows: {got!r}" for got in [rc.data_rows(ROWS_TEXT)] if got != ROWS_WANT]
    try:
        got = rc.data_rows("a\t0x2000zz\t0x1\tours\t-\tdata\n")
        lines.append(f"FAIL data_rows: a bad address read as {got!r}")
    except rfd0.InputError:
        pass
    lines += [f"FAIL verdicts: {got!r}" for got in [rc.verdicts(LINES_TEXT)] if got != LINES_WANT]
    lines += [f"FAIL cover: {what}: {got!r}" for what, found, rows, judged, total, want in COVER_CASES
              if (got := rc.cover(found, rows, judged, total)) != want]
    return lines


if __name__ == "__main__":
    bad = failures(ram_cover)
    n = 4 + len(COVER_CASES)
    print("\n".join(bad + [f"ram_cover_cases: {n} cases, {len(bad)} failed"]))
    sys.exit(1 if bad else 0)
