"""Self-test for src/data.c's sin_lut: the written table parsed from the file's text, each of its 2048 entries equal to
floor(32767 * sin(i * pi / 4096) + 0.5) in double precision, and a mutant (entry 1 changed in a copy of the text)
refused. usage: python3 firmware/motor/data_selftest.py. Prints a line per failure and a last line; exit 0 pass, 1 fail.
"""
import math
import pathlib
import re
import sys

DATA = pathlib.Path(__file__).with_name("src") / "data.c"
TABLE = re.compile(r"const int16_t sin_lut\[2048\] = \{([^}]*)\};")
N = 2048


def formula(i):
    """Entry i of the quarter wave: N steps over [0, pi/2), scale 32767, rounded to nearest."""
    return math.floor(32767 * math.sin(i * math.pi / (2 * N)) + 0.5)


def problems(text):
    """What is wrong with sin_lut in a data.c text: missing, not N integer entries, or entries off the formula."""
    m = TABLE.search(text)
    if not m:
        return ["no 'const int16_t sin_lut[2048] = {...};' in data.c"]
    fields = [v.strip() for v in m[1].split(",") if v.strip()]
    if not all(re.fullmatch(r"-?\d+", v) for v in fields):
        return ["sin_lut holds an entry that is not an integer"]
    if len(fields) != N:
        return [f"sin_lut has {len(fields)} entries, not {N}"]
    return [f"sin_lut[{i}] = {v}, the formula gives {formula(i)}"
            for i, v in enumerate(map(int, fields)) if v != formula(i)]


def main():
    text = DATA.read_text()
    found = problems(text)
    m = TABLE.search(text)
    body = m[1] if m else ""
    mutant = body.replace(", 25,", ", 26,", 1)
    if mutant == body:
        found.append("mutant: entry 1 (', 25,') is not in sin_lut")
    elif problems(text.replace(body, mutant, 1)) != ["sin_lut[1] = 26, the formula gives 25"]:
        found.append("mutant: entry 1 changed is not refused as sin_lut[1]")
    for problem in found:
        print(problem)
    print("selftest", "FAIL" if found else "pass", "(sin_lut 2048 entries, 1 mutant)")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
