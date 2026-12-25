"""cfs0_names.py on tables with one thing wrong in each: it must name that thing, and only that.
usage: cfs0_names_selftest.py STOCK_BIN; exit 0 all seen."""
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TABLES = HERE.parents[1] / "firmware/cfs"

FM15_DUMP = "fm15_dump\t0x080143b0\t0x36\tours\t-\ti(0-40)p\t-\t-\t"  # its row up to the column stubs

# table, the text in it, what stands there instead, what the check must say
CASES = (
    (None, "", "", "every byte of the code has a name"),
    ("functions_rtthread.tsv", "rt_tick_get\t0x0801d4d2\t0x6\t", "", "0x0801d4d2: 6 bytes that no code uses"),
    ("functions_rtthread.tsv", "rt_tick_increase\t0x0801d4ec\t0x4a\t", "rt_tick_increase\t0x0801d4ec\t0x40\t",
     "0x0801d52c: 10 bytes of code in no table"),
    ("arm_library.tsv", "0x080264c8\t0xee\t_ll_udiv\tlludivv7m.o\tyes", "0x080264c8\t0xee\t_ll_udiv\tlludivv7m.o\tno",
     "arm_library.tsv says _ll_udiv runs: no"),
    ("arm_library.tsv", "0x080265b6\t0x1a\ttolower\ttolower.o\tno", "0x080265b6\t0x1a\ttolower\ttolower.o\tyes",
     "arm_library.tsv says tolower runs: yes"),
    ("functions_des_fm15.tsv", FM15_DUMP, FM15_DUMP + "rt_mutex_trytake:p:i ",
     "fm15_dump stubs rt_mutex_trytake: 6 bytes in the tables"),
    ("functions_des_fm15.tsv", FM15_DUMP, FM15_DUMP + "nobody:p:i ", "fm15_dump stubs nobody: no bytes in the tables"),
)


def main(argv):
    if len(argv) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    failed = 0
    for table, old, new, expected in CASES:
        with tempfile.TemporaryDirectory() as folder:
            for path in [*TABLES.glob("functions*.tsv"), TABLES / "arm_library.tsv"]:
                text = path.read_text(encoding="utf-8")
                if path.name == table:
                    lines = text.splitlines(keepends=True)
                    hit = [i for i, line in enumerate(lines) if line.startswith(old)]
                    if len(hit) != 1:
                        sys.exit(f"{table} has no single row {old!r}")
                    lines[hit[0]] = lines[hit[0]].replace(old, new) if new else ""
                    text = "".join(lines)
                (Path(folder) / path.name).write_text(text, encoding="utf-8")
            done = subprocess.run([sys.executable, "-I", str(HERE / "cfs0_names.py"), "-t", folder, argv[0]],
                                  check=False, capture_output=True, text=True)
        wrong = [line for line in done.stdout.splitlines() if line.startswith("0x")]
        good = expected in done.stdout and len(wrong) == (table is not None) == done.returncode
        print("ok  " if good else "FAIL", expected)
        failed += not good
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
