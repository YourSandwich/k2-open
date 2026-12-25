"""Each function of the objects build.sh made against stock's bytes at the address its row names (functions*.tsv).
usage: parity.py [-o OPEN.tsv] <stock image> <object>...
Prints a line for each function that is not equal, for each row without C (open) and for each entry of link_order.txt
that names no section, which the link would pass over in silence; then the totals. -o writes the open functions of
Creality's own as a table. Exit 0 all equal, 1 one is not or has no C, 2 refused. GPLv3."""
# Equal means: the same bytes, and every address the linker filled in leads to the same thing: a function to its row, a
# variable to one address in all functions, a text or constant to equal bytes. Functions of the libraries that no row
# names, and functions of ours that nothing calls, are not in stock's image and are left out.
import fnmatch
import importlib.util
import pathlib
import re
import struct
import sys
from typing import NamedTuple

HERE = pathlib.Path(__file__).resolve().parent
BASE = 0x08004000
RAM = 0x20000000
CLONE = re.compile(r"\.(constprop|isra|part)\.\d+$")
LIBRARY = ("RT-Thread", "GD32F30x library", "SEGGER RTT", "linked")  # all other rows are Creality's own


def row_name(name, rows):
    """The name of a function's row: its own, or that of the function GCC made it a copy or a part of."""
    return name if name in rows else CLONE.sub("", name)


def runtime_parity():
    """runtime_parity.py, whose reader of ARM objects this check shares."""
    spec = importlib.util.spec_from_file_location("runtime_parity", HERE / "runtime_parity.py")
    if spec is None or spec.loader is None:
        raise ImportError("runtime_parity.py is not a module")
    module = importlib.util.module_from_spec(spec)
    sys.modules["runtime_parity"] = module
    spec.loader.exec_module(module)
    return module


rp = runtime_parity()


class Row(NamedTuple):
    name: str
    address: int
    size: int
    source: str


def read_rows(folder):
    """{name: Row} of the functions; case sets (NAME#SET), data and names for the link alone are none."""
    rows = {}
    for path in sorted(folder.glob("functions*.tsv")):
        for line in path.read_text(encoding="utf-8").splitlines()[1:]:
            field = line.split("\t")
            if "#" not in field[0] and field[5] != "data" and field[3] != "link-only":
                rows[field[0]] = Row(field[0], int(field[1], 16), int(field[2], 16), field[3])
    return rows


def functions(obj, rows):
    """(section index, section, its function symbols by place) of every section with code."""
    for index, section in enumerate(obj.sections):
        found = sorted((s._replace(name=row_name(s.name, rows)) for s in obj.symbols
                        if s.section == index and s.kind == rp.STT_FUNC), key=lambda s: s.value)
        if section.name.startswith(".text") and section.size and found:
            yield index, section, found


class Check:
    """What the functions judged so far have said about the addresses of variables."""

    def __init__(self, stock, rows):
        self.stock, self.rows, self.places = stock, rows, {}

    def bytes_at(self, address, size):
        at = address - BASE
        return self.stock[at:at + size] if at >= 0 else b""

    def content(self, section, offset, address):
        """Whether the constant at offset of a section stands at address in stock: a text to its end, else the rest."""
        end = section.body.find(b"\0", offset) + 1 if ".str" in section.name else section.size
        ours = section.body[offset:end]
        return bool(ours) and self.bytes_at(address, len(ours)) == ours

    def target(self, obj, symbol, addend, got):
        """What is wrong with an address stock has for symbol + addend, or None."""
        section = obj.sections[symbol.section] if 0 < symbol.section < len(obj.sections) else None
        name = symbol.name or (section.name if section else "?")
        row = self.rows.get(row_name(symbol.name, self.rows))
        if row:
            want = row.address
            return None if (got - addend) & ~1 == want else f"{name} is at {want:#x}, stock goes to {got:#x}"
        if section and section.name.startswith((".rodata", ".console_commands")):
            if obj.relocs.get(symbol.section):
                return None     # a table with addresses in it: the link checks it
            return None if self.content(section, symbol.value + addend, got) else f"{name} is not at {got:#x}"
        if symbol.kind == rp.STT_FUNC:
            return f"{name} has no row, stock goes to {got:#x}"
        key = name if not symbol.local else f"{obj.label}:{name}:{symbol.value}"
        place = self.places.setdefault(key, got - addend)
        return None if place == got - addend else f"{name} is at {place:#x} and at {got - addend:#x}"

    def section(self, obj, index, address):
        """What differs between a section of code and stock's bytes at address."""
        section = obj.sections[index]
        theirs, targets = self.bytes_at(address, section.size), []
        if len(theirs) != section.size:
            return ["it does not fit into the image"]
        mask = bytearray(b"\xff" * section.size)
        for offset, number, kind in obj.relocs.get(index, []):
            symbol = obj.symbols[number]
            if kind not in (rp.ABS32, rp.THM_CALL, rp.THM_JUMP24) or offset + 4 > section.size:
                raise rp.Refused(f"{obj.label} {section.name}: relocation of type {kind} at {offset:#x}")
            if kind == rp.ABS32:
                mask[offset:offset + 4] = bytes(4)
                (addend,), (got,) = struct.unpack_from("<I", section.body, offset), struct.unpack_from("<I", theirs, offset)
            else:
                for k, m in enumerate(rp.BRANCH_MASK):
                    struct.pack_into("<H", mask, offset + 2 * k, ~m & 0xFFFF)
                addend = rp.branch(*struct.unpack_from("<HH", section.body, offset)) + 4
                got = address + offset + 4 + rp.branch(*struct.unpack_from("<HH", theirs, offset))
            targets.append((offset, symbol, addend, got))
        differs = [k for k in range(section.size) if (section.body[k] ^ theirs[k]) & mask[k]]
        if differs:         # its addresses would name wrong places for the variables
            return [f"{len(differs)} bytes differ, the first at {address + differs[0]:#x}"]
        faults = ((offset, self.target(obj, *rest)) for offset, *rest in targets)
        return [f"+{offset:#x}: {fault}" for offset, fault in faults if fault]


def sources(folder):
    """{object name: source file} of our own files, as build.sh names them."""
    lines = (line.split() for line in (folder / "sources.txt").read_text(encoding="utf-8").splitlines())
    ours = [field[1] for field in lines if field and field[0] == "ours"]
    return {f"ours_{file.rsplit('.', 1)[0].replace('/', '_')}.o": file for file in ours}


def idle_orders(folder, objects):
    """The entries of link_order.txt that name no section of their object."""
    names = {obj.label: [section.name for section in obj.sections] for obj in objects}
    for line in (folder / "link_order.txt").read_text(encoding="utf-8").splitlines():
        field = line.split()
        if field and not field[0].startswith("#"):
            yield from (f"{field[0]} {pattern}" for pattern in field[1:]
                        if not fnmatch.filter(names.get(field[0], []), pattern))


def run(stock, paths, folder, table):
    rows, files = read_rows(folder), sources(folder)
    check, written, failed, equal, differ = Check(stock, rows), set(), 0, 0, {}
    objects = [rp.parse(path.name, rp.read(path)) for path in paths]
    called = {row_name(obj.symbols[number].name, rows)
              for obj in objects for relocs in obj.relocs.values() for _, number, _ in relocs}
    strong = {s.name for obj in objects for s in obj.symbols if s.section and not s.weak and not s.local}
    for path, obj in zip(paths, objects):
        for index, section, found in functions(obj, rows):
            if all(s.weak and s.name in strong for s in found):
                continue        # the board's own function took its place in the link
            named = [s for s in found if s.name in rows]
            if not named:
                if path.name.startswith("ours_") and any(s.name in called for s in found):
                    print(f"NO ROW {found[0].name} ({path.name})")
                    failed += 1
                continue
            address = rows[named[0].name].address - (named[0].value & ~1)
            wrong = [f"{s.name} has the row {rows[s.name].address:#x}, not {address + (s.value & ~1):#x}"
                     for s in named if rows[s.name].address != address + (s.value & ~1)]
            wrong += check.section(obj, index, address)
            written.update(s.name for s in named)
            equal += not wrong
            if wrong:
                failed += 1
                differ.update((s.name, (files.get(path.name, path.name), wrong[0])) for s in named)
                print(f"DIFFERS {address:#x} {named[0].name} ({path.name}): {'; '.join(wrong[:4])}")
    for entry in idle_orders(folder, objects):
        print(f"NO SECTION {entry} (link_order.txt)")
        failed += 1
    left = [r for r in rows.values() if r.name not in written and r.source != "linked"]
    for row in sorted(left, key=lambda r: r.address):
        print(f"open {row.address:#x} {row.size} {row.name}")
    print(f"{equal} equal, {failed} not equal; {len(left)} functions of {sum(r.size for r in left)} bytes open")
    differ.update((r.name, ("-", "not written")) for r in left)
    own = [r for r in rows.values() if not r.source.startswith(LIBRARY)]
    rest = sorted((r for r in own if r.name in differ), key=lambda r: r.address)
    print(f"Creality's own: {len(own) - len(rest)} of {len(own)} equal")
    if table:
        lines = ["address\tname\tsource\topen"] + [f"{r.address:#010x}\t{r.name}\t" + "\t".join(differ[r.name]) for r in rest]
        table.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return 1 if failed or left or not equal else 0


def main(argv):
    table = None
    if argv[1:2] == ["-o"] and len(argv) > 2:
        table, argv = pathlib.Path(argv[2]), argv[:1] + argv[3:]
    if len(argv) < 3:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        stock = rp.read(pathlib.Path(argv[1]))
        if rp.hashlib.sha256(stock).hexdigest() != rp.STOCK_SHA:
            raise rp.Refused(f"{argv[1]} is not stock's cfs6_236_000")
        return run(stock, [pathlib.Path(a) for a in argv[2:]], HERE, table)
    except (OSError, UnicodeError, rp.Refused) as error:
        print(f"parity.py: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
