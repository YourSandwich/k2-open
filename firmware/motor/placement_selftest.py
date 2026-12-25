"""Self-test for placement.py: a map read into each object's extent, the table it writes with a grown row and its
contract, a moved unit's row and the fill a grown object covers (which rows grow and move: gen_standins_selftest.py),
data rows read with their readers, main() writing them and refusing a RAM row off stock, each refusal made by the one
check for it, a FIFO and a variant with no layout refused, no bytecode beside the generator, each mutant failing its
case, given = judged. usage: python3 firmware/motor/placement_selftest.py; a line per failure, a JUDGED line, a last line;
exit 0 pass, 1 on a failure or a count of zero or short.
"""
import contextlib
import hashlib
import importlib.util
import io
import os
import pathlib
import shutil
import sys
import tempfile

TOOL = pathlib.Path(__file__).with_name("placement.py")
GEN = TOOL.with_name("gen_standins.py")
TABLE = ("unit\taddress\tsize\tobject\nfn_037f2\t0x037f2\t0x4\tmcu\nfn_037f6\t0x037f6\t0x10\t-\n"
         "fn_03806\t0x03806\t0x10\t-\nfn_03816\t0x03816\t0x10\t-\n")
APP = (0x37F2, 0x3826)
MAP = """\
 .text          0x0000000000003220       0x60 /tc/lib/libgcc.a(save-restore.o)
 .text.SystemInit
                0x0000000000003598       0xfa system_ch32v30x.o
 .text.f_37f2   0x00000000000037f2        0x4 fn_037f2.o
                0x00000000000037f2                f_37f2
 .text.motor_x
                0x00000000000037f6        0x8 fn_037f6.o
 .text.helper   0x00000000000037fe        0x4 fn_037f6.o
 .text.empty    0x0000000000003804        0x0 fn_037f6.o
 *fill*         0x0000000000003802        0x4
 .text.grp_b
                0x0000000000003816       0x10 fn_03806.o
 .text.grp_a
                0x0000000000003806       0x10 fn_03806.o
                                         0x14 (size before relaxing)
 .text.GPIO_Init
                0x0000000000003826       0x20 ch32v30x_gpio.o
"""
LINKED = {"fn_037f2.o": (0x37F2, 0x37F6), "fn_037f6.o": (0x37F6, 0x3802), "fn_03806.o": (0x3806, 0x3826)}
C_ONE, C_GROUP = b"/* one unit */\n", b"/* two units */\n"
REFUSED = {
    "address": {**LINKED, "fn_037f6.o": (0x37F8, 0x3802)},
    "span": {**LINKED, "fn_037f6.o": (0x37F6, 0x3808)},
    "missing": {k: v for k, v in LINKED.items() if k != "fn_037f6.o"},
    "extra": {**LINKED, "fn_09999.o": (0x3810, 0x3812)},
}
MUTANTS = {
    "map wrapped": ("SECTION.match(line) or (NAME.match(line) and WRAPPED.match(after))", "SECTION.match(line)"),
    "map empty": ("if size and lo <= start < hi:", "if lo <= start < hi:"),
    "map range": ("lo <= start < hi", "lo <= start <= hi"),
    "map start": ("min(a, start)", "start"),
    "map end": ("max(b, start + size)", "start + size"),
    "table kind": ('"group" if len(p.units) > 1', '"group" if len(p.units) > 2'),
    "table source": ('if kind != "standin" else "-"', 'if kind == "C" else "-"'),
    "table fill": ("else p.span - (end - start)", "else p.span"),
    "address": ("if start != p.address:", "if False:"),
    "span": ("if end - start > p.span:", "if False:"),
    "missing": ("if obj not in found:", "if False:"),
    "extra": ("if extra:", "if False:"),
    "fifo": ("if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):", "if False:"),
    "variant": ("if len(lays) != 1:", "if False:"),
    "bytecode": ("    sys.dont_write_bytecode = True\n", ""),
    "data header": ("if not lines or lines[0] != DATA_HEADER:", "if not lines:"),
    "data state": ('"|".join(STATES)', r'r"\w+"'),
    "data readers": (r"(-|[A-Za-z_]\w*(?:,[A-Za-z_]\w*)*)", r"(-|\S+)"),
    "data no readers": ('if m[5] != "-" else ()', 'if True else ()'),
    "data split": ('tuple(m[5].split(","))', "(m[5],)"),
    "data C only": ('if state != "C":', "if False:"),
    "data shape": ('        if not m:\n            raise Refused(f"data table line',
                   '        if False:\n            raise Refused(f"data table line'),
    "data repeated": ("if m[1] in seen or not size", "if not size"),
    "data empty": ("in seen or not size or address", "in seen or address"),
    "data overlap": (" or address < end:", ":"),
    "data twice last": ("names.setdefault(s[2], set()).add(int(s[1], 16))", "names[s[2]] = {int(s[1], 16)}"),
    "data rows": ("            edges.add(int(s[1], 16))\n", ""),
    "data wrapped": ("INPUT.match(line) or (INPUT_NAME.match(line) and WRAPPED.match(after))", "INPUT.match(line)"),
    "data section end": ("edges.update((start, start + int(m[2], 16)))", "edges.add(start)"),
    "data twice": ("if len(at) != 1:", "if not at:"),
    "data missing": ("if len(at) != 1:", "if len(at) > 1:"),
    "data moved": ("{at[0]:#07x}\\t{span:#x}", "{objects[0][1]:#07x}\\t{span:#x}"),
    "data ram moved": ("if address >= ram and at[0] != address:", "if False:"),
    "data end": ("if k == len(edges):", "if False:"),
    "data span": ("if size > span:", "if False:"),
    "data fill": ("{span - size:#x}\\tdata", "{span:#x}\\tdata"),
    "moved window": ('linked(text, lay.ranges["app_ro_b"][1], 1 << 32)', "linked(text, lay.app[1], 1 << 32)"),
    "moved missing": ("if obj not in after:", "if False:"),
    "moved fill": ("{row.size - covered:#x}", "{covered:#x}"),
    "moved address": ("{start:#07x}\\t{row.size:#x}", "{row.address:#07x}\\t{row.size:#x}"),
    "moved covered": ("{row.size - covered:#x}", "{row.size:#x}"),
    "moved covered whole": ("min(hi, row.address + row.size)", "hi"),
    "grown kind": ('kind = "grown" if p.name in grow else', 'kind = "C" if p.name in grow else'),
    "grown fill": ('fill = 0 if kind == "grown" else', "fill = 0 if False else"),
    "grown not over": ("if end - start <= p.span:", "if False:"),
    "grown cover": ("if kept:", "if False:"),
    "grown cover range": ("p.address + p.span <= row.address < end", "p.address + p.span < row.address < end"),
    "data provided one": ('if m[4] == "provided" and len(readers) != 1:', "if False:"),
    "inputs wrapped": ("w = INPUT_NAME.match(line) and WRAPPED.match(after)", "w = None"),
    "inputs one line": ("        m = INPUT_AT.match(line)\n", "        m = None\n"),
    "catch-all": ("        if top < k < end and size:\n", "        if False:\n"),
    "catch-all empty": ("if top < k < end and size:", "if top < k < end:"),
    "catch-all name": ('raise Refused(f"{obj}: {size:#x} bytes of', 'raise Refused(f"{size:#x} bytes of'),
    "catch-all once": ("if len(echoes) != 1:", "if not echoes:"),
    "catch-all missing": ("if len(echoes) != 1:", "if len(echoes) > 1:"),
    "catch-all end": (r'|^ (?!\*fill\*)[^ .]")', r'")'),
    "catch-all blank": (r'r"^$|^\S|', r'r"^\S|'),
    "catch-all section": (r'r"^$|^\S|', r'r"^$|'),
    "catch-all fill": (r"(?!\*fill\*)", ""),
    "provided state": ('if state == "provided":', 'if state != "C":'),
    "provided follow": ("if address != end:", "if False:"),
    "provided once": ("if len(found) != 1:", "if not found:"),
    "provided missing": ("if len(found) != 1:", "if len(found) > 1:"),
    "provided section": ('if section == ".rodata" and obj', "if obj"),
    "provided object": (' and obj == f"{unit}.o" and n]', " and n]"),
    "provided empty": ('obj == f"{unit}.o" and n]', 'obj == f"{unit}.o"]'),
    "provided address": ("if start != first:", "if False:"),
    "provided span": ("if n > span:", "if False:"),
    "provided fill": ("{span - n:#x}\\tdata", "{span:#x}\\tdata"),
    "provided size": ("\\t{n:#x}\\t{span - n:#x}", "\\t{span:#x}\\t{span - n:#x}"),
    "provided first": ('lines.append(f"{own[0][0]}\\t{unit}', 'lines.append(f"{own[-1][0]}\\t{unit}'),
    "main data rows": ("lines += data_rows(objects, *symbols(text), variant, gen.DATA_VMA) + own", "lines += own"),
    "main ram": ("variant, gen.DATA_VMA)", "variant, gen.DATA_VMA << 1)"),
}
# The selftest's own count's mutants: each text is split in two literals so that it occurs once in this file.
OWN_MUTANTS = {
    "count zero": ("not given or " "judged < given", "judged < given"),
    "count short": ("not given or " "judged < given", "not given"),
    "count exit": ("1 if problems or " "short else 0", "1 if problems else 0"),
}
# fn_037f2 in C grown over fn_037f6's slot (moved by relocate_v2.tsv) to 0x37fc, short of the group at 0x3806.
C_GROWN = b"/* grown unit */\n"
GROWN_LINKED = {"fn_037f2.o": (0x37F2, 0x37FC), "fn_03806.o": (0x3806, 0x3826)}
# fn_037f6 moved: linked at 0x5000, after stock's read-only data, which the layout below ends at 0x4800.
RO_B = (0x4000, 0x4800)
MOVE_MAP = """\
 .text.GPIO_Init
                0x0000000000003826       0x20 ch32v30x_gpio.o
 .rodata.pool   0x0000000000004810        0x8 fn_037f2.o
 .text.load_x   0x0000000000005000        0xc fn_037f6.o
"""
MOVE_REFUSED = {"moved window": MOVE_MAP.replace("0x0000000000005000", "0x0000000000004000"),
                "moved missing": MOVE_MAP.replace("fn_037f6.o", "fn_09999.o")}
DATA_MAP = """\
 .rodata.app_standin_b
                0x0000000000004000       0x10 app.o
                0x0000000000004000                tab_a
                0x0000000000004008                tab_b
 .rodata.pool   0x0000000000004014        0x8 fn_037f6.o
 .data.user1    0x0000000020000000        0x8 app.o
                0x0000000020000000                obj_c
                0x0000000020000000                user1_data
                0x0000000020000006                . = ALIGN (0x2)
 .sdata.twice   0x0000000020000008        0x4 app.o
                0x0000000020000008                twice
                0x000000002000000a                twice
                0x0000000030000000                last
"""
DATA_TABLE = ("object\taddress\tsize\tstate\treaders\ntab_a\t0x4000\t0x8\tC\t-\ntab_b\t0x4008\t0xa\tC\t-\n"
              "raw_d\t0x4012\t0x2\tlive\tfn_037f6,fn_03806\nobj_c\t0x20000000\t0x8\tC\t-\n")
DATA_ROWS = [("tab_a", 0x4000, 8, "C", ()), ("tab_b", 0x4008, 10, "C", ()),
             ("raw_d", 0x4012, 2, "live", ("fn_037f6", "fn_03806")), ("obj_c", 0x20000000, 8, "C", ())]
DATA_LINES = ["tab_a\ttab_a\t0x04000\t0x8\t0x8\t0x0\tdata\t-\t23", "tab_b\ttab_b\t0x04008\t0xa\t0x8\t0x2\tdata\t-\t23",
              "obj_c\tobj_c\t0x20000000\t0x8\t0x8\t0x0\tdata\t-\t23"]
TABLE_REFUSED = {
    "data header": DATA_TABLE.replace("object", "objekt", 1),
    "data shape": DATA_TABLE.replace("\t0x4000\t", "\t4000\t"),
    "data repeated": DATA_TABLE + "tab_a\t0x30000000\t0x2\tC\t-\n",
    "data empty": DATA_TABLE + "tab_z\t0x30000000\t0x0\tC\t-\n",
    "data overlap": DATA_TABLE + "tab_z\t0x20000004\t0x2\tC\t-\n",
    "data state": DATA_TABLE + "tab_z\t0x30000000\t0x2\tgone\t-\n",
    "data readers": DATA_TABLE + "tab_z\t0x30000000\t0x2\tlive\tfn_037f6,\n",
}
ROWS_REFUSED = {
    "data missing": [("nope", 0x5000, 4, "C", ())],
    "data twice": [("twice", 0x20000008, 2, "C", ())],
    "data twice last": [("twice", 0x2000000A, 2, "C", ())],
    "data span": [("tab_b", 0x4008, 6, "C", ())],
    "data end": [("last", 0x30000000, 4, "C", ())],
    "data ram moved": [("obj_c", 0x20000004, 8, "C", ())],
}
RAM = 0x20000000
# fn_037f6's .rodata provides the rows pa and pb, linked by name before mot.ld's catch-all, whose block holds one empty
# section; a section with bytes after the next statement lies outside that block.
PROV_ENTRY = " .rodata        0x0000000000004000        0x8 fn_037f6.o\n"
EMPTY_ENTRY = " .rodata        0x0000000000004008        0x0 fn_03806.o\n"
PROV_MAP = (" fn_037f6.o(.rodata)\n" + PROV_ENTRY + " *(.rodata)\n" + EMPTY_ENTRY + " app.o(.rodata.app_standin_b)\n"
            " .rodata.app_standin_b\n                0x0000000000004008       0x10 app.o\n"
            " .rodata        0x0000000000004018        0x4 fn_03806.o\n")
PROV_ROWS = [("pa", 0x4000, 4, "provided", ("fn_037f6",)), ("pb", 0x4004, 4, "provided", ("fn_037f6",)),
             ("tb", 0x4008, 0x10, "live", ("fn_03806",))]
PROV_LINE = "pa\tfn_037f6\t0x04000\t0x8\t0x8\t0x0\tdata\t-\t23"
PROV_REFUSED = {
    "provided once": PROV_MAP + " .rodata        0x0000000000005000        0x8 fn_037f6.o\n",
    "provided missing": PROV_MAP.replace(PROV_ENTRY, ""),
    "provided section": PROV_MAP.replace(PROV_ENTRY, PROV_ENTRY.replace(".rodata    ", ".rodata.cst4")),
    "provided object": PROV_ENTRY.replace("fn_037f6.o", "fn_03806.o"),
    "provided address": PROV_MAP.replace(PROV_ENTRY, PROV_ENTRY.replace("4000 ", "4002 ")),
    "provided span": PROV_MAP.replace(PROV_ENTRY, PROV_ENTRY.replace("0x8 ", "0xa ")),
}
CATCH_REFUSED = {
    "catch-all once": PROV_MAP + " *(.rodata)\n",
    "catch-all missing": PROV_MAP.replace(" *(.rodata)\n", ""),
    "catch-all fill": PROV_MAP.replace(EMPTY_ENTRY, " *fill*         0x0000000000004008        0x4 00\n"
                                       + EMPTY_ENTRY.replace("4008        0x0", "400c        0x4")),
    "catch-all wrapped": PROV_MAP.replace(EMPTY_ENTRY, " .rodata.long_constant_name\n"
                                          "                0x0000000000004008        0x4 fn_03806.o\n"),
}
CATCH_KEPT = {
    "catch-all empty": PROV_MAP,
    "catch-all end": PROV_MAP,
    "catch-all blank": " *(.rodata)\n\n .rodata        0x0000000000005000        0x4 fn_037f6.o\n",
    "catch-all section": (" *(.rodata)\n.data           0x0000000020000000        0x8\n"
                          " .data          0x0000000020000000        0x8 app.o\n"),
}


def load(path):
    """Import a copy of the tool from path."""
    spec = importlib.util.spec_from_file_location(f"placement_{abs(hash(path))}", path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sha(data):
    return hashlib.sha256(data).hexdigest()


def table_lines(tool):
    return [tool.HEADER, "fn_037f2\tf_37f2\t0x037f2\t0x4\t0x4\t0x0\tstandin\t-\t23",
            f"fn_037f6\tf_37f6\t0x037f6\t0x10\t0xc\t0x4\tC\t{sha(C_ONE)}\t23",
            f"fn_03806\tf_3806\t0x03806\t0x20\t0x20\t0x0\tgroup\t{sha(C_GROUP)}\t23"]


def grown_lines(tool):
    return [tool.HEADER, f"fn_037f2\tf_37f2\t0x037f2\t0x4\t0xa\t0x0\tgrown\t{sha(C_GROWN)}\t23",
            f"fn_03806\tf_3806\t0x03806\t0x20\t0x20\t0x0\tgroup\t{sha(C_GROUP)}\t23"]


def moved_line(fill):
    return [f"fn_037f6\tf_37f6\t0x05000\t0x10\t0xc\t{fill}\trelocated\t{sha(C_ONE)}\t23"]


def refuses(tool, call):
    """Whether call raises the tool's Refused (any other exception counts as not refused)."""
    try:
        call()
    except tool.Refused:
        return True
    except Exception:  # a mutant's crash is a failed case, not a refusal
        return False
    return False


def refusal(tool, call):
    """The message of the tool's Refused that call raises, or "" when it raises none (another exception propagates)."""
    try:
        call()
    except tool.Refused as e:
        return str(e)
    return ""


def tree(path, files):
    """A src directory at path holding files (name: bytes), returned."""
    path.mkdir()
    for name, data in files.items():
        (path / name).write_bytes(data)
    return path


def checks(tool, scratch):
    """Each case by name: a callable true when the tool passes it, run in this order."""
    src = tree(scratch / "src", {"fn_037f6.c": C_ONE, "fn_03806.c": C_GROUP, "groups.txt": b"fn_03806 fn_03816\n"})
    grown_src = tree(scratch / "grown_src", {"fn_037f2.c": C_GROWN, "fn_037f6.c": C_ONE, "fn_03806.c": C_GROUP,
                                             "groups.txt": b"fn_03806 fn_03816\n"})
    try:
        gen = tool.generator()
        lay = next(lay for lay in gen.LAYOUTS.values() if lay.variant == "23")._replace(app=APP)
        rows = gen.units(TABLE, lay)
        places, grown_places = gen.placed(rows, src, ()), gen.placed(rows, grown_src, ("fn_037f6",))
    except Exception:  # without the generator no case runs
        return {"generator": lambda: False}
    move_lay = lay._replace(ranges={**lay.ranges, "app_ro_b": RO_B})
    moves = [gen.Row("fn_037f6", "f_37f6", 0x37F6, 0x10)]

    def main_refuses_variant():
        """main() on a variant with no layout: exit 2 and no placement.tsv written."""
        staged, out = scratch / "tree", scratch / "out"
        staged.mkdir()
        out.mkdir()
        (staged / "variant.txt").write_text("24\n")
        (out / "mot.map").write_text(MAP)
        with contextlib.redirect_stderr(io.StringIO()):
            rc = tool.main(["placement.py", str(staged), str(out)])
        return rc == 2 and not (out / "placement.tsv").exists()

    def main_rows(ram_row):
        """main() over a staged tree and MAP with DATA_MAP after mot.ld's '*(.rodata)' line, generator() replaced by one
        whose only layout reads TABLE and DATA_TABLE with obj_c's stock address ram_row: its exit and placement.tsv's
        lines, None when it writes none. generator is put back."""
        staged, out = scratch / f"main_{ram_row:x}", scratch / f"main_{ram_row:x}_out"
        tree(staged, {"variant.txt": b"23\n"})
        shutil.copytree(src, staged / "src")
        out.mkdir()
        (out / "mot.map").write_text(MAP + " *(.rodata)\n\n" + DATA_MAP)
        (scratch / "main_table.tsv").write_text(TABLE)
        (scratch / f"main_data_{ram_row:x}.tsv").write_text(DATA_TABLE.replace("obj_c\t0x20000000",
                                                                                f"obj_c\t{ram_row:#x}"))
        fake = tool.generator()
        fake.LAYOUTS = {"main": lay._replace(table="main_table.tsv", data=f"main_data_{ram_row:x}.tsv")}
        taken, tool.generator = tool.generator, lambda: fake
        try:
            with contextlib.redirect_stderr(io.StringIO()):
                rc = tool.main(["placement.py", str(staged), str(out)])
        finally:
            tool.generator = taken
        placed = out / "placement.tsv"
        return rc, placed.read_text().splitlines() if placed.exists() else None

    def no_bytecode():
        """generator() with bytecode allowed by the caller still leaves no __pycache__ beside the generator."""
        flag, sys.dont_write_bytecode = sys.dont_write_bytecode, False
        try:
            tool.generator()
        finally:
            sys.dont_write_bytecode = flag
        return not any((scratch / "__pycache__").glob("gen_standins*"))

    def fifo_refused():
        fifo = scratch / "fifo"
        os.mkfifo(fifo)
        return refuses(tool, lambda: tool.read(fifo))

    table = {name: lambda: tool.linked(MAP, *APP) == LINKED
             for name in ("map wrapped", "map empty", "map range", "map start", "map end")}
    table.update({name: lambda: tool.table(places, LINKED, src, "23", set(), rows, set()) == table_lines(tool)
                  for name in ("table kind", "table source", "table fill")})
    table.update({name: lambda found=found: refuses(tool, lambda: tool.table(places, found, src, "23", set(), rows,
                                                                             set()))
                  for name, found in REFUSED.items()})
    table.update({name: lambda: tool.table(grown_places, GROWN_LINKED, grown_src, "23", {"fn_037f2"}, rows,
                                           {"fn_037f6"}) == grown_lines(tool)
                  for name in ("grown kind", "grown fill")})
    table["grown not over"] = lambda: refuses(tool, lambda: tool.table(places, LINKED, src, "23", {"fn_037f6"}, rows,
                                                                       set()))
    table.update({name: lambda: refuses(tool, lambda: tool.table(grown_places, GROWN_LINKED, grown_src, "23",
                                                                 {"fn_037f2"}, rows, set()))
                  for name in ("grown cover", "grown cover range")})
    table.update({name: lambda: tool.relocated(moves, MOVE_MAP, move_lay, src, "23", []) == moved_line("0x10")
                  for name in ("moved fill", "moved address")})
    table["moved covered"] = lambda: tool.relocated(moves, MOVE_MAP, move_lay, src, "23",
                                                    [(0x37F2, 0x37FC)]) == moved_line("0xa")
    table["moved covered whole"] = lambda: tool.relocated(moves, MOVE_MAP, move_lay, src, "23",
                                                          [(0x37F2, 0x3810)]) == moved_line("0x0")
    table.update({name: lambda text=text: refuses(tool, lambda: tool.relocated(moves, text, move_lay, src, "23", []))
                  for name, text in MOVE_REFUSED.items()})
    table.update({name: lambda: tool.data_rows(tool.data_table(DATA_TABLE), *tool.symbols(DATA_MAP), "23", RAM)
                  == DATA_LINES for name in ("data rows", "data wrapped", "data section end", "data fill",
                                             "data C only")})
    table.update({name: lambda: tool.data_table(DATA_TABLE) == DATA_ROWS for name in ("data no readers", "data split")})
    table.update({name: lambda text=text: refuses(tool, lambda: tool.data_table(text))
                  for name, text in TABLE_REFUSED.items()})
    table.update({name: lambda objects=objects: refuses(tool, lambda: tool.data_rows(objects, *tool.symbols(DATA_MAP),
                                                                                     "23", RAM))
                  for name, objects in ROWS_REFUSED.items()})
    table["data moved"] = lambda: tool.data_rows([("tab_b", 0x400A, 8, "C", ())], *tool.symbols(DATA_MAP), "23",
                                                 RAM) == ["tab_b\ttab_b\t0x04008\t0x8\t0x8\t0x0\tdata\t-\t23"]
    def prov(text, rows=PROV_ROWS):
        return tool.provided(rows, tool.inputs(text.splitlines()), "23")

    def caught(text):
        return tool.catch_all(text.splitlines(), tool.inputs(text.splitlines()))

    table["data provided one"] = lambda: tool.data_table(DATA_TABLE + "pz\t0x30000000\t0x2\tprovided\tfn_037f6\n")[
        -1] == ("pz", 0x30000000, 2, "provided", ("fn_037f6",)) and all(
        refuses(tool, lambda r=r: tool.data_table(DATA_TABLE + f"pz\t0x30000000\t0x2\tprovided\t{r}\n"))
        for r in ("fn_037f6,fn_03806", "-"))
    table.update({name: lambda: prov(PROV_MAP) == [PROV_LINE]
                  for name in ("provided", "provided state", "provided first", "inputs one line")})
    table["inputs wrapped"] = lambda: prov(PROV_MAP) == [PROV_LINE] and refuses(tool, lambda: caught(
        CATCH_REFUSED["catch-all wrapped"]))
    table.update({name: lambda: prov(PROV_MAP.replace(PROV_ENTRY, PROV_ENTRY.replace("0x8 ", "0x6 "))) == [
        PROV_LINE.replace("\t0x8\t0x0\tdata", "\t0x6\t0x2\tdata")] for name in ("provided fill", "provided size")})
    table["provided empty"] = lambda: prov(PROV_MAP + PROV_ENTRY.replace("4000        0x8", "5000        0x0")) == [
        PROV_LINE]
    table["provided follow"] = lambda: refuses(tool, lambda: prov(PROV_MAP, rows=[
        PROV_ROWS[0], ("pb", 0x4006, 2, "provided", ("fn_037f6",)), PROV_ROWS[2]]))
    table.update({name: lambda text=text: refuses(tool, lambda: prov(text)) for name, text in PROV_REFUSED.items()})
    table.update({name: lambda text=text: refuses(tool, lambda: caught(text)) for name, text in CATCH_REFUSED.items()})
    table.update({name: lambda text=text: caught(text) is None for name, text in CATCH_KEPT.items()})
    table.update({name: lambda: refusal(tool, lambda: caught(PROV_MAP.replace(EMPTY_ENTRY, EMPTY_ENTRY.replace(
        "0x0 ", "0x4 ")))) == "fn_03806.o: 0x4 bytes of .rodata at 0x4008 in mot.ld's '*(.rodata)'"
        for name in ("catch-all", "catch-all name")})
    table["fifo"] = fifo_refused
    table["variant"] = main_refuses_variant
    table["main data rows"] = lambda: main_rows(0x20000000) == (0, table_lines(tool) + DATA_LINES)
    table["main ram"] = lambda: main_rows(0x20000004) == (2, None)
    table["bytecode"] = no_bytecode
    return table


def cases(tool, scratch):
    """The names of the cases tool fails (a case that raises fails), the cases given and the cases judged."""
    table, failed, judged = checks(tool, scratch), [], 0
    for name, passes in table.items():
        try:
            if not passes():
                failed.append(name)
        except Exception:  # a mutant's crash fails its case
            failed.append(name)
        judged += 1
    return failed, len(table), judged


def tally(what, given, judged):
    """'<what> N given, N judged' and 1 when none was given or fewer were judged, else 0."""
    return f"{what} {given} given, {judged} judged", 1 if not given or judged < given else 0


def verdict(problems, counts):
    """The JUDGED line over counts and the exit: 1 on a problem or on a count of zero or short, else 0."""
    short = sum(bad for _, bad in counts)
    return "JUDGED " + "; ".join(text for text, _ in counts), 1 if problems or short else 0


def own_count(tally_of, verdict_of):
    """Whether verdict_of passes full counts and fails a problem, a count of zero and a short count."""
    full = tally_of("cases", 2, 2)
    return (full == ("cases 2 given, 2 judged", 0) and verdict_of([], [full]) == ("JUDGED cases 2 given, 2 judged", 0)
            and verdict_of(["x"], [full])[1] == 1 and verdict_of([], [full, tally_of("mutants", 0, 0)])[1] == 1
            and verdict_of([], [tally_of("mutants", 2, 1)])[1] == 1)


def own_problems(scratch):
    """The own case's and own mutants' problems and the own mutants run: the case passes this file's tally and
    verdict and fails each mutant's copy of this file."""
    problems, ran = ([] if own_count(tally, verdict) else ["selftest fails own count"]), 0
    own = pathlib.Path(__file__).read_text()
    for k, (name, (old, new)) in enumerate(OWN_MUTANTS.items()):
        if own.count(old) != 1:
            problems.append(f"own mutant {name}: {old!r} is not in the selftest once")
            continue
        ran += 1
        copy = scratch / f"own_{k}.py"
        copy.write_text(own.replace(old, new))
        module = load(str(copy))
        if own_count(module.tally, module.verdict):
            problems.append(f"own mutant {name} passes own count")
    return problems, ran


def main():
    base = pathlib.Path.home() / ".cache"
    base.mkdir(exist_ok=True)
    scratch = pathlib.Path(tempfile.mkdtemp(prefix="k2-mot-placement-selftest-", dir=base))
    problems, given, judged, ran, own_ran = [], 0, 0, 0, 0
    try:
        real = scratch / "tool"
        real.mkdir()
        shutil.copy(TOOL, real / "placement.py")
        shutil.copy(GEN, real / "gen_standins.py")
        failed, given, judged = cases(load(str(real / "placement.py")), real)
        problems += [f"tool fails {name}" for name in failed]
        source = TOOL.read_text()
        for k, (name, (old, new)) in enumerate(MUTANTS.items()):
            if source.count(old) != 1:
                problems.append(f"mutant {name}: {old!r} is not in the tool once")
                continue
            ran += 1
            work = scratch / f"mutant_{k}"
            work.mkdir()
            (work / "placement.py").write_text(source.replace(old, new))
            shutil.copy(GEN, work / "gen_standins.py")
            if name not in cases(load(str(work / "placement.py")), work)[0]:
                problems.append(f"mutant {name} passes its case")
        own, own_ran = own_problems(scratch)
        problems += own
    finally:
        shutil.rmtree(scratch)
    line, code = verdict(problems, [tally("cases", given, judged), tally("mutants", len(MUTANTS), ran),
                                    tally("own mutants", len(OWN_MUTANTS), own_ran)])
    for problem in problems:
        print(problem)
    print(line)
    print("selftest", "FAIL" if code else "pass", f"({len(MUTANTS)} mutants)")
    return code


if __name__ == "__main__":
    sys.exit(main())
