"""Self-test for const_rows.py on the rfd0 build's objects: the kinds of a global read-only object, a const section, a
static table and a function; every row's known text as its table has it; --check passing on const_rows.tsv and failing
on a copy with one kind flipped or a row dropped; the bad inputs; and each mutant (a copy of the tool, or of
tests/firmware/rfd0_compare.py under it, with one change) failing its case. usage: const_rows_selftest.py <object>...
Prints a line per failure and a last line; exit 0 pass, 1 fail.
"""
import contextlib
import importlib.util
import io
import os
import pathlib
import shutil
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("const_rows.py")
COMPARE = pathlib.Path(__file__).resolve().parents[2] / "tests" / "firmware" / "rfd0_compare.py"
KINDS = {"__Vectors": "data", ".L__const.rfid_info_print.name": "data", "sbox": "data", "main": "fn"}
MUTANTS = {
    "kinds": (TOOL, "{'data' if fn in data else 'fn'}", "fn"),
    "known": (TOOL, "\\t-\\t{known}\\t", "\\t-\\t-\\t"),
    "flipped": (TOOL, "if committed == text:",
                "if [r.split('\\t')[0] for r in committed.splitlines()]"
                " == [r.split('\\t')[0] for r in text.splitlines()]:"),
    "check": (TOOL, '(HERE / "functions.tsv", HERE / "functions_printf.tsv")', '(HERE / "functions.tsv",)'),
    "data_of kinds": (COMPARE, "if not sym.local and sym.kind == STT_OBJECT", "if False and sym.kind == STT_OBJECT"),
}


def load(path, name):
    """Import a copy of a module from path, sys.path as it was afterwards (the tool adds the repo root to it)."""
    spec = importlib.util.spec_from_file_location(f"{name}_{abs(hash(str(path)))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    saved = sys.path[:]
    try:
        spec.loader.exec_module(module)
    finally:
        sys.path[:] = saved
    return module


def run(tool, argv, rows=None):
    """main()'s exit status, quiet, with --check reading rows in place of const_rows.tsv."""
    setattr(tool, "ROWS", rows or TOOL.with_name("const_rows.tsv"))
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        return tool.main(["const_rows.py", *argv])


def edited(scratch, name, keep):
    """A copy of const_rows.tsv with the lines keep() maps, None dropping one."""
    lines = [keep(line) for line in TOOL.with_name("const_rows.tsv").read_text(encoding="utf-8").splitlines()]
    path = scratch / name
    path.write_text("".join(f"{line}\n" for line in lines if line is not None), encoding="utf-8")
    return path


def table_known():
    """Each row's known text as the function tables write it, read without the tool."""
    known = {}
    for table in ("functions.tsv", "functions_printf.tsv"):
        for line in TOOL.with_name(table).read_text(encoding="utf-8").splitlines()[1:]:
            cols = line.split("\t")
            known[cols[0]] = cols[4]
    return known


def refused(tool, objects):
    """rows() refuses a name in two tables."""
    try:
        tool.rows(objects, (tool.TABLES[0], tool.TABLES[0]))
    except tool.rfd0.InputError:
        return True
    return False


def cases(tool, scratch, objects):
    """The names of the cases that fail; a case that raises fails."""
    fifo = scratch / "object.fifo"
    if not fifo.exists():
        os.mkfifo(fifo)
    flip = edited(scratch, "flipped.tsv", lambda line: line.replace("\tdata\t", "\tfn\t", 1)
                  if line.startswith("__Vectors\t") else line)
    drop = edited(scratch, "dropped.tsv", lambda line: None if line.startswith("main\t") else line)
    checks = {
        "kinds": lambda: {c[0]: c[5] for c in (line.split("\t") for line in tool.rows(objects)[1:])
                          if c[0] in KINDS} == KINDS,
        "known": lambda: {c[0]: c[4] for c in (line.split("\t") for line in tool.rows(objects)[1:])} == table_known(),
        "check": lambda: run(tool, ["--check", *objects]) == 0,
        "flipped": lambda: run(tool, ["--check", *objects], flip) == 1,
        "dropped": lambda: run(tool, ["--check", *objects], drop) == 1,
        "bad input": lambda: (run(tool, []) == 2 and run(tool, ["--check"]) == 2
                              and run(tool, [str(TOOL.with_name("const_rows.tsv"))]) == 2
                              and run(tool, [*objects, str(fifo)]) == 2 and refused(tool, objects)),
    }
    checks["data_of kinds"] = checks["kinds"]
    failed = []
    for name, check in checks.items():
        try:
            ok = check()
        except Exception:  # a mutant may crash the tool; that fails the case, it does not stop the test
            ok = False
        if not ok:
            failed.append(name)
    return failed


def main(argv):
    objects = argv[1:]
    if not objects:
        print("usage: const_rows_selftest.py <object>...", file=sys.stderr)
        return 2
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-rfd0-rows-", dir=base))
    problems = []
    try:
        for table in ("functions.tsv", "functions_printf.tsv"):  # a mutant copy reads the tables beside itself
            shutil.copy(TOOL.with_name(table), scratch / table)
        problems += [f"tool fails {name}" for name in cases(load(TOOL, "const_rows"), scratch, objects)]
        for k, (name, (path, old, new)) in enumerate(MUTANTS.items()):
            source = path.read_text(encoding="utf-8")
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in {path.name} once")
                continue
            copy = scratch / f"mutant_{k}.py"
            copy.write_text(source.replace(old, new), encoding="utf-8")
            tool = load(copy, "const_rows") if path == TOOL else load(TOOL, "const_rows")
            if path == COMPARE:
                setattr(tool, "rfd0", load(copy, "rfd0_compare"))
            if name not in cases(tool, scratch, objects):
                problems.append(f"mutant {name} passes its case")
    finally:
        shutil.rmtree(scratch)
    for problem in problems:
        print(problem)
    print("selftest", "FAIL" if problems else "pass", f"({len(MUTANTS)} mutants, {len(objects)} objects)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
