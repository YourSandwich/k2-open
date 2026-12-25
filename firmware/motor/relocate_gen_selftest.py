"""Self-test for relocate_gen.py: a fixture plan (a grown unit over a displaced follower, a moved unit with a part, a
mover to the tail) gives the expected file byte for byte; --verify passes a hole-free plan's file, fails it with one
byte changed, refuses a row in a hole; 0 hole targets pinned 0: not judged; acting rows counted, inert rows named;
one check per refusal (a count off, a target off its hole, a cover forced onto a stand-in, a row the build disobeys,
a cover moved under an idle grower, a bad line shape, scenario, FIFO, version or pin); each mutant fails its case;
counts given = judged. usage: python3 -I firmware/motor/relocate_gen_selftest.py; exit 0 pass, 1 fail."""
import contextlib
import hashlib
import importlib.util
import io
import os
import pathlib
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("relocate_gen.py")
SCENARIO = "CANDIDATE"
PLACE_HEAD = "unit\tlabel\taddress\tspan\tsize\tfill\tkind\tsource\tvariant\n"
SLOTS = [("fn_01000", 0x1000, 0x100, "standin"), ("fn_01100", 0x1100, 0x50, "C"), ("fn_01150", 0x1150, 0x70, "C"),
         ("fn_011c0", 0x11C0, 0x60, "standin"), ("fn_01220", 0x1220, 0xE0, "C"), ("fn_01300", 0x1300, 0x40, "standin"),
         ("fn_01340", 0x1340, 0x40, "standin"), ("fn_01380", 0x1380, 0x80, "C")]
OVER = ("  over-span 3: fn_01000 288/256 raw0=False [grow], fn_011c0 100/96 raw0=True [move], "
        "fn_01300 140/128 raw0=True [move]")
GROW = "  GROW fn_01000 at 0x01000 to 288 B over fn_01100"
TAIL1 = "  PLACE fn_01300 140 B -> tail +0"
TAIL2 = "  PLACE fn_011c0 100 B -> tail +140"
HOLE = "  PLACE fn_01100 80 B -> fn_01300 at 0x01300 (128 free, 48 left)"
END = "  END 1000 + tail 240 = 1240 B: under 118784 by 117544, stock 116396 -115156; moved 3 units, holes 2 (176 B)"
SUMMARY = ["  combinations 2; packing exact on the 10 best by BFD; this one BFD tail 240, packed tail 240",
           "  over-span units given 3, judged 3"]
ROWS = [("fn_01000", "grow", "288", "-", "fn_01100"), ("fn_01300", "tail", "140", "-", "-"),
        ("fn_011c0", "tail", "100", "-", "-"), ("fn_01100", "0x01300", "80", "fn_01300", "-")]
# The same plan with fn_01100 at the tail instead of in fn_01300's hole: the file --verify accepts.
NO_HOLE = [OVER, SUMMARY[0], GROW, TAIL1, TAIL2, "  PLACE fn_01100 80 B -> tail +240",
           END.replace("tail 240", "tail 320"), SUMMARY[1]]
TAIL_ROW = "fn_01100\t23\ttail\t80\t-\t-\n"
# The hole targets per variant of every plan but NO_HOLE: its HOLE line.
HOSTED = {"23": 1, "22": 1}
# case: (section lines, the refusal's words or None for the expected file)
CASES = {
    "good": ([OVER, SUMMARY[0], GROW, TAIL1, TAIL2, HOLE, END, SUMMARY[1]], None),
    "over-span unit without a row": ([OVER, GROW, TAIL1, HOLE, END.replace("tail 240", "tail 140")
                                      .replace("moved 3", "moved 2")], "over-span units given 3, judged 2"),
    "moved count off": ([OVER, GROW, TAIL1, TAIL2, HOLE, END.replace("moved 3", "moved 4")], "moved given 4, judged 3"),
    "tail count off": ([OVER, GROW, TAIL1, TAIL2, HOLE, END.replace("tail 240", "tail 250")], "tail rows sum to 240"),
    "target off its hole": ([OVER, GROW, TAIL1, TAIL2, HOLE.replace("at 0x01300", "at 0x01380"), END],
                            "is not inside its hole"),
    "another line shape": ([OVER, GROW, TAIL1, TAIL2, HOLE, "  C1 required: none", END],
                           "is not a GROW, PLACE or summary line"),
}
# name: (case it must fail, old text, new text) in the tool's source
MUTANTS = {
    "hole target shifted 2 B": ("good", 'f"{target:#07x}"', 'f"{target + 2:#07x}"'),
    "a moved unit's parts kept as staying": ("good", "released.update(parts(unit, over[unit][1], place))",
                                             "parts(unit, over[unit][1], place)"),
    "over-span count off": ("over-span unit without a row", "if len(judged) != len(over) or", "if False and"),
    "moved count off": ("moved count off", 'if end[1] != sum(1 for r in mine if r[2] != "grow"):', "if False:"),
    "tail count off": ("tail count off", 'if sum(r[3] for r in mine if r[2] == "tail") != end[0]:', "if False:"),
    "hole checks off": ("target off its hole", "in enumerate(taken):", "in enumerate([]):"),
    "other shapes taken": ("another line shape", "elif not INFO.match(body):", "elif False:"),
    "verify compare dropped": ("verify: one byte changed", "same = verify and unhosted(read(args[8])) == body",
                               "same = verify"),
    "verify takes a hosted row": ("verify: a hosted plan refused", "same = verify and unhosted(read(args[8])) == body",
                                  "same = verify and read(args[8]) == body"),
    "verify takes an address target": ("verify: an address target refused",
                                       'if target not in ("grow", "tail") or host != "-":', 'if host != "-":'),
    "verify takes a host": ("verify: a host refused", 'if target not in ("grow", "tail") or host != "-":',
                            'if target not in ("grow", "tail"):'),
    "hole pin compare dropped": ("pins: 0 hole targets pinned 1 refused", "if targets != pin:", "if False:"),
    "empty hole stage judged": ("pins: 0 hole targets pinned 0 not judged",
                                '"hole targets given 0 (no hosted row in this plan): not judged"',
                                '"hole targets given 0, judged 0"'),
    "hole loop judges nothing": ("good", "in enumerate(taken):", "in enumerate([]):"),
    "pin flag name unchecked": ("pins: a misspelled flag refused",
                                'if flag != "--hole-targets" or not m or m[1] in pins:', "if not m or m[1] in pins:"),
    "a variant pinned twice taken": ("pins: a variant twice refused",
                                     'if flag != "--hole-targets" or not m or m[1] in pins:',
                                     'if flag != "--hole-targets" or not m:'),
    "an unknown variant taken": ("pins: an unknown variant refused", "0(23|22):", "0(2[0-9]):"),
    "a short pin list taken": ("pins: one variant missing refused", "if len(args) != 9:",
                               "if len(args) not in (7, 9):"),
    "a variant without a pin taken": ("a variant without a pin", "pins.get(v)", "pins.get(v, 1)"),
    "acting rows miscounted": ("acting: rows judged", 'judged += 1\n        elif idle and kind != "relocated":',
                               'judged += 2\n        elif idle and kind != "relocated":'),
    "inert rows unnamed": ("acting: rows of units not in C named",
                           "named = f\" ({', '.join(inert)})\" if inert else \"\"", 'named = ""'),
    "an idle grower's cover counted": ("acting: rows of units not in C named",
                                       'idle = by is not None and place.get(by, (0, 0, "absent"))[2] != "grown"',
                                       "idle = False"),
    "a cover forced onto a stand-in taken": ("acting: a cover forced onto a stand-in refused",
                                             "bad.append(f\"0{variant}: {unit} moves for {by}'s growth, but the build "
                                             "keeps it a stand-in\")", "inert.append(unit)"),
    "a disobeyed row taken": ("acting: a row the build disobeys refused",
                              "bad.append(f\"0{variant}: {unit}'s {target} row, but the build places it as {kind}\")",
                              "pass"),
    "a cover moved under an idle grower taken": ("acting: a cover moved under an idle grower refused",
                                                 'bad.append(f"0{variant}: {unit} is moved, but {by} does not grow")',
                                                 "pass"),
}
# The hole-free plan's rows by the fixture's kinds: every row on a stand-in, or covered by one, is inert.
INERT_ALL = "rows acting 0; rows of units not in C 4 (fn_01000 grow, fn_01300 tail, fn_011c0 tail, fn_01100 tail by "\
    "fn_01000), not judged"
ACTING = {"fn_01000": ("grown", 0x1000), "fn_01100": ("relocated", 0x5000), "fn_01300": ("relocated", 0x5050)}


def load(path):
    """The tool at path as a fresh module."""
    spec = importlib.util.spec_from_file_location(f"relocate_gen_{abs(hash(str(path)))}", path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def places(d, changed=None):
    """Both variants' placement.tsv in d: SLOTS, with changed's {unit: (kind, linked address)} applied."""
    for v in ("23", "22"):
        rows = []
        for u, a, s, k in SLOTS:
            kind, at = (changed or {}).get(u, (k, a))
            rows.append(f"{u}\tf_{u[3:]}\t{at:#07x}\t{s:#x}\t{s:#x}\t0x0\t{kind}\t-\t{v}\n")
        (d / f"placement_{v}.tsv").write_text(PLACE_HEAD + "".join(rows))


def tree(d, source):
    """A folder with the tool's source, function tables of SLOTS and both variants' placement.tsv; the tool's path."""
    d.mkdir()
    (d / "relocate_gen.py").write_text(source)
    for name in ("functions.tsv", "functions_022.tsv"):
        (d / name).write_text("unit\taddress\tsize\tobject\n" + "".join(
            f"{u}\t{a:#07x}\t{s:#x}\tx\n" for u, a, s, _ in SLOTS))
    places(d)
    return d / "relocate_gen.py"


def plan(d, lines):
    """A plan file holding the lines under both variants' scenario titles, with a stray section and a preamble."""
    text = "Running as unit: x.scope\n== 023 stays\n  over-span 0: \n" + "".join(
        f"== 0{v} {SCENARIO}: fixture\n" + "".join(x + "\n" for x in lines) for v in ("23", "22"))
    (d / "plan.txt").write_text(text)
    return d / "plan.txt", hashlib.sha256(text.encode()).hexdigest()


def outcome(tool, d, lines):
    """('written', body, plan sum) or ('refused', reason, plan sum) of the tool on a plan of these lines."""
    path, digest = plan(d, lines)
    try:
        body, _ = tool.generate(path, SCENARIO, {v: d / f"placement_{v}.tsv" for v in ("23", "22")}, HOSTED)
    except tool.Refused as e:
        return "refused", str(e), digest
    return "written", body, digest


def holds(tool, d, name):
    """True when the tool gives the named case's outcome."""
    lines, words = CASES[name]
    kind, text, digest = outcome(tool, d, lines)
    if words is not None:
        return kind == "refused" and words in text
    want = (f"# relocate v2 from plan sha256 {digest}, scenario '{SCENARIO}'\n" + tool.HEADER + "\n"
            + "".join("\t".join((u, v, t, s, h, c)) + "\n" for v in ("23", "22") for u, t, s, h, c in ROWS))
    return kind == "written" and text == want


def refusals(tool, d):
    """The refusals no plan case reaches: no such scenario, a FIFO, a file of another version, a variant without a pin;
    True each."""
    path, _ = plan(d, CASES["good"][0])
    places = {v: d / f"placement_{v}.tsv" for v in ("23", "22")}
    out = {}
    try:
        tool.generate(path, "NONE", places, HOSTED)
        out["no such scenario"] = False
    except tool.Refused as e:
        out["no such scenario"] = "no 023 and 022 section" in str(e)
    try:
        tool.generate(path, SCENARIO, places, {"23": 1})
        out["a variant without a pin"] = False
    except tool.Refused as e:
        out["a variant without a pin"] = "022: hole targets given 1, pinned None" in str(e)
    fifo = d / "fifo"
    os.mkfifo(fifo)
    try:
        tool.generate(fifo, SCENARIO, places, HOSTED)
        out["a FIFO plan"] = False
    except tool.Refused as e:
        out["a FIFO plan"] = "not a regular file" in str(e)
    try:
        tool.render("# relocate v3 x\n" + tool.HEADER + "\n")
        out["a file of another version"] = False
    except tool.Refused:
        out["a file of another version"] = True
    return out


def verifies(tool, d):
    """--verify on a hole-free plan's written file (exit 0), with one byte changed (exit 1), with a row given an
    address target or a host (exit 2), on a hosted plan's written file (exit 2); the pins' lines and refusals; True
    each."""
    out = d / "out.tsv"
    args = [str(d / "plan.txt"), SCENARIO, str(d / "placement_23.tsv"), str(d / "placement_22.tsv"), str(out)]

    def run(pins, verify=True):
        """The tool's exit code and its output, both streams, with these pin words."""
        text = io.StringIO()
        with contextlib.redirect_stdout(text), contextlib.redirect_stderr(text):
            code = tool.main(["relocate_gen.py", *(["--verify"] if verify else []), *pins, *args])
        return code, text.getvalue()

    def pin_words(n23, n22):
        """The pin words for these hole-target counts."""
        return ["--hole-targets", f"023:{n23}", "--hole-targets", f"022:{n22}"]

    def printed(result, words):
        """True when the run exited 0 and printed both variants' line as words."""
        return result[0] == 0 and all(f"relocate_gen 0{v}: {words}\n" in result[1] for v in ("23", "22"))

    def refused(result, words):
        """True when the run exited 2 naming words."""
        return result[0] == 2 and words in result[1]

    plan(d, NO_HOLE)
    written, same = run(pin_words(0, 0), False), run(pin_words(0, 0))
    body = out.read_text() if out.is_file() else ""
    out.write_text(body.replace("\t288\t", "\t289\t", 1))
    changed = run(pin_words(0, 0))[0]
    out.write_text(body.replace(TAIL_ROW, TAIL_ROW.replace("\ttail\t", "\t0x01300\t"), 1))
    address = run(pin_words(0, 0))[0]
    out.write_text(body.replace(TAIL_ROW, TAIL_ROW.replace("\t-\t-", "\tfn_01300\t-"), 1))
    host = run(pin_words(0, 0))[0]
    free_off = run(pin_words(1, 0), False)
    misspelled = run(["--holes", "023:0", "--hole-targets", "022:0"], False)
    missing = run(["--hole-targets", "023:0"], False)
    twice = run(["--hole-targets", "023:0", "--hole-targets", "023:0"], False)
    unknown = run(["--hole-targets", "021:0", "--hole-targets", "022:0"], False)
    plan(d, CASES["good"][0])
    hosted_written, hosted = run(pin_words(1, 1), False), run(pin_words(1, 1))
    hosted_off = run(pin_words(1, 0), False)
    plan(d, NO_HOLE)
    inert_all = run(pin_words(0, 0), False)
    places(d, ACTING)
    acting = run(pin_words(0, 0), False)
    places(d, {"fn_01000": ("grown", 0x1000), "fn_01100": ("standin", 0x1100)})
    forced = run(pin_words(0, 0), False)
    places(d, {"fn_01300": ("C", 0x1300)})
    disobeyed = run(pin_words(0, 0), False)
    places(d, {"fn_01100": ("relocated", 0x5000)})
    idle = run(pin_words(0, 0), False)
    places(d)
    return {
            "acting: rows of units not in C named": printed(inert_all, INERT_ALL),
            "acting: rows judged": printed(
                acting, "rows acting 3; rows of units not in C 1 (fn_011c0 tail), not judged"),
            "acting: a cover forced onto a stand-in refused": refused(
                forced, "023: fn_01100 moves for fn_01000's growth, but the build keeps it a stand-in"),
            "acting: a row the build disobeys refused": refused(
                disobeyed, "023: fn_01300's tail row, but the build places it as C"),
            "acting: a cover moved under an idle grower refused": refused(
                idle, "023: fn_01100 is moved, but fn_01000 does not grow"),
            "verify: the written file": written[0] == 0 and same[0] == 0, "verify: one byte changed": changed == 1,
            "verify: an address target refused": address == 2, "verify: a host refused": host == 2,
            "verify: a hosted plan refused": hosted_written[0] == 0 and hosted[0] == 2,
            "pins: 0 hole targets pinned 0 not judged": printed(
                written, "hole targets given 0 (no hosted row in this plan): not judged"),
            "pins: 0 hole targets pinned 1 refused": refused(free_off, "023: hole targets given 0, pinned 1"),
            "pins: 1 hole target pinned 0 refused": refused(hosted_off, "022: hole targets given 1, pinned 0"),
            "pins: 1 hole target pinned 1 judged": printed(hosted_written, "hole targets given 1, judged 1"),
            "pins: a misspelled flag refused": refused(misspelled, "--holes 023:0: not one --hole-targets"),
            "pins: one variant missing refused": refused(missing, "usage: relocate_gen.py"),
            "pins: a variant twice refused": refused(twice, "--hole-targets 023:0: not one --hole-targets"),
            "pins: an unknown variant refused": refused(unknown, "--hole-targets 021:0: not one --hole-targets")}


def main():
    """Run every case and mutant; print one line each and the counts."""
    source = TOOL.read_text()
    problems, cases, mutants = [], 0, 0
    with tempfile.TemporaryDirectory(prefix="relocate_gen_selftest.", dir=pathlib.Path.home() / ".cache") as tmp:
        base = pathlib.Path(tmp)
        d = tree(base / "tool", source).parent
        tool = load(d / "relocate_gen.py")
        results = {name: holds(tool, d, name) for name in CASES} | refusals(tool, d) | verifies(tool, d)
        for name, ok in results.items():
            cases += 1
            print("PASS" if ok else "FAIL", name)
            if not ok:
                problems.append(f"case {name} failed")
        for k, (label, (case, old, new)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                problems.append(f"mutant {label}: its text is not in the tool once")
                print("VOID mutant", label)
                continue
            m = tree(base / f"m{k}", source.replace(old, new)).parent
            mutant = load(m / "relocate_gen.py")
            if case in CASES:
                killed = not holds(mutant, m, case)
            else:
                killed = not (refusals(mutant, m) | verifies(mutant, m))[case]
            mutants += 1
            print("KILLED" if killed else "SURVIVED", "mutant", label, "by", case)
            if not killed:
                problems.append(f"mutant {label} survived {case}")
    given = len(CASES) + 22
    print(f"CASES given {given}, judged {cases}; MUTANTS given {len(MUTANTS)}, judged {mutants}")
    if cases != given or mutants != len(MUTANTS) or not cases or not mutants:
        problems.append("a count is short, over or zero")
    print("selftest", "FAIL" if problems else "pass", f"({len(problems)} problems)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
