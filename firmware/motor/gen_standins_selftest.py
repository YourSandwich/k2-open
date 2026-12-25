"""Self-test for gen_standins.py: table rows that must load and each refusal, the labels, the placed objects (a C file
holding the rows after its own; refused when they do not follow it), relocate_v2.tsv's acting and inert rows, each
refusal (a cover forced onto a stand-in, a second list), the moved rows left out, the three .ld fragments, a wrong image
refused with nothing written, each mutant failing its case. Given stock's images (mot_023's, mot_022's or both), also
the real runs: stand-ins include their rows' ranges, app_text.bin the code and no data range, app_place.ld places each
row, nothing moved. usage: python3 firmware/motor/gen_standins_selftest.py [<stock image>...]; exit 0 pass, 1 fail.
"""
import contextlib
import hashlib
import importlib.util
import io
import pathlib
import re
import shutil
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("gen_standins.py")
SHA_023 = "92ff31301827406519ccad899125aa7895eeaefef240713b5543011bb7675826"
SHA_022 = "67b364a627c1609727a8add8237ed8e602326997af1866b34f88c7412198b3f7"
HEAD = "unit\taddress\tsize\tobject"
GOOD = f"{HEAD}\nfn_037f2\t0x037f2\t0x10\tmcu\nfn_03802\t0x03802\t0xd58c\t-\n"
RENAMED = GOOD.replace("fn_03802\t", "fn22_0554a\t")
GOOD_022 = f"{HEAD}\nfn_037f2\t0x037f2\t0x10\tmcu\nfn22_0554a\t0x03802\t0xd5b8\t-\n"
ZERO = f"{HEAD}\nfn_037f2\t0x037f2\t0x0\tmcu\nfn22_037f2\t0x037f2\t0xd59c\tmcu\n"
REFUSED = {
    "header": GOOD.replace(HEAD, "unit\taddress\tsize"),
    "fields": GOOD.replace("\tmcu\n", "\n"),
    "gap": GOOD.replace("fn_03802\t0x03802\t0xd58c", "fn_03804\t0x03804\t0xd58a"),
    "overlap": GOOD.replace("fn_03802\t0x03802\t0xd58c", "fn_03800\t0x03800\t0xd58e"),
    "short": GOOD.replace("0xd58c", "0xd58a"),
    "name": GOOD.replace("fn_03802\t", "fn_3802\t"),
    "hex": GOOD.replace("\t0x03802\t", "\t0x3802\t"),
    "empty object": GOOD.replace("\tmcu\n", "\t\n"),
    "not hex": GOOD.replace("0xd58c", "0xd5zz"),
    "identity": RENAMED,
}
MUTANTS = {
    "gap": ("address != at", "address < at"),
    "zero size": ("size <= 0", "size < 0"),
    "short": ("if at != lay.app[1]:", "if at > lay.app[1]:"),
    "header": ("not lines or lines[0] != HEADER", "not lines"),
    "hex": ('fields[1] != f"{address:#07x}" or ', ""),
    "empty object": (" or not fields[3]", ""),
    "identity": ('(lay.identity and fields[0] != f"fn_{address:05x}")', "False"),
    "duplicate": ("fields[0] in seen or ", ""),
    "label": ('lay.names.get(fields[0], f"f{m[1]}_{int(m[2], 16):x}")', 'f"f{m[1]}_{int(m[2], 16):x}"'),
    "wrong image": ("LAYOUTS.get(hashlib.sha256(image).hexdigest())", "next(iter(LAYOUTS.values()))"),
    "ranges": ("image[start - BASE:end - BASE]", "image[start - BASE + 2:end - BASE + 2]"),
    "group": ("held[fields[0]] = fields", "pass"),
    "group C": (' and (src / f"{fields[0]}.c").is_file()', ""),
    "group span": ("sum(row.size for row in part)", "part[0].size"),
    "group order": ("if tuple(row.name for row in part) != names:", "if False:"),
    "fragment": ("{p.name}.o(.text.*)", "*{p.name}.o(.text.*)"),
    "fragment max": ('f". = MAX(., ABSOLUTE({p.address:#07x}));', 'f". = ABSOLUTE({p.address:#07x});'),
    "fragment end": ('f". = MAX(., ABSOLUTE({end:#07x}));\\n"', '""'),
    "moved": ("rows = [row for row in rows if row.name not in away]", "rows = list(rows)"),
    "moved variant": ("if m[2] != variant:", "if False:"),
    "moved grow": ('grown = frozenset(u for u in grows if (src / f"{u}.c").is_file())', "grown = frozenset()"),
    "moved row": ("m[1] not in known or ", ""),
    "moved twice": (" or m[1] in grows or m[1] in tails", ""),
    "moved group": ('if m[1] in members or m[3] == "tail" and m[1] in heads:', "if False:"),
    "forced": ("elif by is not None:", "elif False:"),
    "inert grow": ('grown = frozenset(u for u in grows if (src / f"{u}.c").is_file())', "grown = frozenset(grows)"),
    "inert by": ("if by is not None and by not in grown:", "if False:"),
    "inert tail": ('inert.append(f"{unit} tail")', "away.add(unit)"),
    "cover": ("if cover not in tails or cover in grower:", "if False:"),
    "second list": ("if os.path.lexists(src / old):", "if False:"),
    "relocate version": ("not lines[0].startswith(RELOCATE_VERSION) or ", ""),
    "relocate shape": ('if not m or (m[3] == "tail") != (m[4] == "-"):', "if not m:"),
    "sdk": ("EXCLUDE_FILE(", "KEEP("),
    "sdk plain": ('if names else "*(.text.*)\\n"', 'if names else ""'),
    "tail": ('return "".join(f"{name}.o(.text.*)\\n" for name in names)', 'return ""'),
    "moved files": ('(out / "app_moved.ld").write_text(tail(away))', "pass"),
    "data pieces": ('start, end = lay.ranges["app_text"]\n        (out / "app_text.bin").write_bytes(',
                    'for file, (start, end) in lay.ranges.items():\n            (out / f"{file}.bin").write_bytes('),
}
IMAGE_ONLY = ("ranges", "moved files", "data pieces")
# moving()'s tree: fn_037f2 and fn_03842 have C files and no group line; fn_03832 has none (a stand-in); fn_03802's C
# file holds fn_03812. Each relocate_v2.tsv below has one cause; '22' rows are another variant's.
RELOCATE = "# relocate v2 fixture\nunit\tvariant\ttarget\tsize\thost\tcovers\n"
TAIL_42 = "fn_03842\t23\ttail\t16\t-\t-\n"
MOVING = {
    "moved": RELOCATE + TAIL_42,
    "moved variant": RELOCATE + TAIL_42.replace("\t23\t", "\t22\t"),
    "moved grow": RELOCATE + "fn_037f2\t23\tgrow\t40\t-\tfn_03842\n" + TAIL_42,
    "inert grow": RELOCATE + "fn_03832\t23\tgrow\t40\t-\tfn_03842\n" + TAIL_42,
    "inert tail": RELOCATE + "fn_03832\t23\ttail\t16\t-\t-\n",
}
# name: (the plan, as (grown, moved, inert), the case must give)
MOVING_WANT = {
    "moved": (frozenset(), ("fn_03842",), ()),
    "moved variant": (frozenset(), (), ()),
    "moved grow": (frozenset({"fn_037f2"}), ("fn_03842",), ()),
    "inert grow": (frozenset(), (), ("fn_03832 grow", "fn_03842 tail by fn_03832")),
    "inert tail": (frozenset(), (), ("fn_03832 tail",)),
}
MOVED_REFUSED = {
    "forced": RELOCATE + "fn_037f2\t23\tgrow\t40\t-\tfn_03832\nfn_03832\t23\ttail\t16\t-\t-\n",
    "moved row": RELOCATE + "fn_09999\t23\ttail\t16\t-\t-\n",
    "moved twice": RELOCATE + TAIL_42 + TAIL_42,
    "moved group": RELOCATE + "fn_03812\t23\ttail\t32\t-\t-\n",
    "cover": RELOCATE + "fn_037f2\t23\tgrow\t40\t-\tfn_03802\n" + TAIL_42,
    "relocate version": RELOCATE.replace("v2", "v3") + TAIL_42,
    "relocate shape": RELOCATE + TAIL_42.replace("\t-\t-\n", "\t-\tfn_037f2\n"),
}
# fn_03802's C file holds fn_03812 (one object over both rows); fn_03832 has no C file, so its group line is idle.
PLACED = (f"{HEAD}\nfn_037f2\t0x037f2\t0x10\tmcu\nfn_03802\t0x03802\t0x10\t-\nfn_03812\t0x03812\t0x20\t-\n"
          "fn_03832\t0x03832\t0x10\t-\nfn_03842\t0x03842\t0x10\t-\n")
PLACED_END = 0x3852
PLACES = [("fn_037f2", "f_37f2", 0x37F2, 0x10, ("fn_037f2",)),
          ("fn_03802", "f_3802", 0x3802, 0x30, ("fn_03802", "fn_03812")),
          ("fn_03832", "f_3832", 0x3832, 0x10, ("fn_03832",)), ("fn_03842", "f_3842", 0x3842, 0x10, ("fn_03842",))]
FRAGMENT = "".join(f". = MAX(., ABSOLUTE({a:#07x}));\n{n}.o(.text.*)\n" for n, a in (
    ("fn_037f2", 0x37F2), ("fn_03802", 0x3802), ("fn_03832", 0x3832), ("fn_03842", 0x3842))) \
    + f". = MAX(., ABSOLUTE({PLACED_END:#07x}));\n"


def load(path):
    """Import a copy of the tool from path."""
    spec = importlib.util.spec_from_file_location(f"gen_standins_{abs(hash(path))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def cases(tool, scratch, images):
    """The names of the cases tool fails."""
    lay23, lay22 = tool.LAYOUTS[SHA_023], tool.LAYOUTS[SHA_022]
    failed = []
    try:
        if tool.units(GOOD, lay23) != [("fn_037f2", "f_37f2", 0x37F2, 0x10), ("fn_03802", "f_3802", 0x3802, 0xD58C)]:
            failed.append("good")
    except ValueError:
        failed.append("good")
    for name, text in REFUSED.items():
        try:
            tool.units(text, lay23)
            failed.append(name)
        except ValueError:
            pass
    try:
        if [r.name for r in tool.units(RENAMED, lay23._replace(identity=False))] != ["fn_037f2", "fn22_0554a"]:
            failed.append("identity")
        if [r.label for r in tool.units(GOOD_022, lay22)] != ["f_37f2", "hal_rs485_send_dbuf"] \
                or [r.label for r in tool.units(GOOD_022, lay22._replace(names={}))] != ["f_37f2", "f22_554a"]:
            failed.append("label")
    except ValueError:
        failed += ["identity", "label"]
    for name, text, lay in (("duplicate", GOOD_022.replace("fn22_0554a\t", "fn_037f2\t"), lay22),
                            ("zero size", ZERO, lay23._replace(identity=False))):
        try:
            tool.units(text, lay)
            failed.append(name)
        except ValueError:
            pass
    wrong = scratch / "wrong"
    wrong.mkdir()
    (wrong / "image.bin").write_bytes(bytes(0x1C6AC))
    out = wrong / "out"
    out.mkdir()
    with contextlib.redirect_stderr(io.StringIO()), contextlib.redirect_stdout(io.StringIO()):
        rc = tool.main(["gen_standins.py", str(wrong / "image.bin"), str(out)])
    if rc != 2 or any(out.iterdir()):
        failed.append("wrong image")
    failed += placing(tool, scratch, lay23._replace(app=(0x37F2, PLACED_END)))
    for image in images:
        failed += real(tool, scratch, image)
    return failed


def placing(tool, scratch, lay):
    """The names of the group and fragment cases tool fails; a crash fails them."""
    failed = []
    src, order = scratch / "src", scratch / "order"
    src.mkdir()
    order.mkdir()
    (src / "groups.txt").write_text("fn_03802 fn_03812\n\nfn_03832 fn_03842\n")
    (src / "fn_03802.c").write_text("")
    (order / "groups.txt").write_text("fn_037f2 fn_03812\n")
    (order / "fn_037f2.c").write_text("")
    try:
        if tool.placed(tool.units(PLACED, lay), src, ()) != PLACES:
            failed += ["group", "group C", "group span"]
    except Exception:  # a mutant's crash fails its case
        failed += ["group", "group C", "group span"]
    try:
        tool.placed(tool.units(PLACED, lay), order, ())
        failed.append("group order")
    except ValueError:
        pass
    except Exception:  # a mutant's crash fails its case
        failed.append("group order")
    try:
        if tool.fragment([tool.Place(*p) for p in PLACES], PLACED_END) != FRAGMENT:
            failed += ["fragment", "fragment max", "fragment end"]
    except Exception:  # a mutant's crash fails its case
        failed += ["fragment", "fragment max", "fragment end"]
    return failed + moving(tool, scratch / "moving", lay)


def moving(tool, src, lay):
    """The names of the relocate_v2.tsv, second-list and fragment cases tool fails; a crash fails them."""
    failed = []
    src.mkdir()
    (src / "groups.txt").write_text("fn_03802 fn_03812\n")
    for name in ("fn_037f2", "fn_03802", "fn_03812", "fn_03842", "fn_09999"):
        (src / f"{name}.c").write_text("")
    rows = tool.units(PLACED, lay)
    for name, text in MOVING.items():
        (src / "relocate_v2.tsv").write_text(text)
        try:
            got = tool.plan(rows, src, "23")
            if (got.grown, got.moved, got.inert) != MOVING_WANT[name] \
                    or tool.placed(rows, src, got.moved) != [p for p in PLACES if p[0] not in got.moved]:
                failed += [name, "inert by"] if name == "inert grow" else [name]
        except Exception:  # a mutant's crash fails its case
            failed += [name, "inert by"] if name == "inert grow" else [name]
    for name, text in MOVED_REFUSED.items():
        (src / "relocate_v2.tsv").write_text(text)
        try:
            tool.plan(rows, src, "23")
            failed.append(name)
        except ValueError:
            pass
        except Exception:  # a mutant's crash fails its case
            failed.append(name)
    (src / "relocate_v2.tsv").write_text(MOVING["moved"])
    for old in ("relocate.txt", "grown.txt"):
        (src / old).write_text("")
        try:
            tool.plan(rows, src, "23")
            failed.append("second list")
        except ValueError:
            pass
        except Exception:  # a mutant's crash fails its case
            failed.append("second list")
        (src / old).unlink()
    (src / "relocate_v2.tsv").unlink()
    try:
        if tool.sdk(["fn_03842", "fn_03802"]) != "*(EXCLUDE_FILE(fn_03842.o fn_03802.o) .text.*)\n":
            failed.append("sdk")
        if tool.sdk([]) != "*(.text.*)\n":
            failed.append("sdk plain")
        if tool.tail(["fn_03842"]) != "fn_03842.o(.text.*)\n" or tool.tail([]) != "":
            failed.append("tail")
    except Exception:  # a mutant's crash fails its case
        failed += ["sdk", "sdk plain", "tail"]
    return failed


def real(tool, scratch, image):
    """The real run over one of stock's images and its table; ['ranges'] when it is wrong."""
    data = pathlib.Path(image).read_bytes()
    lay = tool.LAYOUTS.get(hashlib.sha256(data).hexdigest())
    out = scratch / f"real_{lay.variant if lay else 'unknown'}"
    out.mkdir()
    with contextlib.redirect_stdout(io.StringIO()):
        rc = tool.main(["gen_standins.py", str(image), str(out)]) if lay else 2
    if rc != 0:
        return ["ranges"]
    start, end = lay.ranges["app_text"]
    if (out / "app_text.bin").read_bytes() != data[start - 0x3000:end - 0x3000]:
        return ["ranges"]
    if sorted(path.name for path in out.glob("*.bin")) != ["app_text.bin"]:
        return ["data pieces"]
    rows = tool.units(TOOL.with_name(lay.table).read_text(), lay)
    for row in rows:
        text = (out / f"{row.name}.S").read_text()
        if not re.search(rf'\.incbin "app_text\.bin", {row.address - lay.app[0]}, {row.size}\n\Z', text):
            return ["ranges"]
    if (out / "variant.txt").read_text() != f"{lay.variant}\n":
        return ["ranges"]
    want = [f". = MAX(., ABSOLUTE({row.address:#07x}));\n{row.name}.o(.text.*)\n" for row in rows]
    if (out / "app_place.ld").read_text() != "".join(want) + f". = MAX(., ABSOLUTE({lay.app[1]:#07x}));\n":
        return ["fragment"]
    files = [out / "app_sdk.ld", out / "app_moved.ld"]
    if not all(f.is_file() for f in files) or [f.read_text() for f in files] != ["*(.text.*)\n", ""]:
        return ["moved files"]
    return []


def main(argv):
    images = argv[1:]
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-mot-selftest-", dir=base))
    problems = []
    try:
        (scratch / "tool").mkdir()
        problems += [f"tool fails {name}" for name in cases(load(str(TOOL)), scratch / "tool", images)]
        source = TOOL.read_text()
        for table in ("functions.tsv", "functions_022.tsv"):
            shutil.copy(TOOL.with_name(table), scratch / table)
        for k, (name, (old, new)) in enumerate(MUTANTS.items()):
            if name in IMAGE_ONLY and not images:
                continue
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            copy = scratch / f"mutant_{k}.py"
            copy.write_text(source.replace(old, new))
            work = scratch / copy.stem
            work.mkdir()
            if name not in cases(load(str(copy)), work, images):
                problems.append(f"mutant {name} passes its case")
    finally:
        shutil.rmtree(scratch)
    for problem in problems:
        print(problem)
    print("selftest", "FAIL" if problems else "pass", f"({len(MUTANTS) - (0 if images else len(IMAGE_ONLY))} mutants)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
