"""Every byte of the CFS main board's code has a name: it lies in a function of firmware/cfs/functions*.tsv or
arm_library.tsv, or it is a constant, a jump table, a text or padding that this code uses. Follows the code of
Creality's image from the vectors, too, and holds arm_library.tsv's column "runs" against what that reaches. And a
function that a row's column "stubs" names has a row and room for the jump that fn_diff/cfs0.sh writes over it.
usage: cfs0_names.py [-t TABLES] STOCK_BIN   (TABLES: another folder with the tables)
Exit 0 all named, 1 something is not, 2 bad input.
"""
import csv
import hashlib
import struct
import sys
from bisect import bisect_right
from collections import defaultdict
from pathlib import Path

IMAGE_SHA256 = "5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea"
BASE = 0x08003000
VECTORS = range(0x08003000, 0x08003130)
HEADER = range(0x08003200, 0x08003220)  # the updater's, inside the code
CODE = range(0x08003130, 0x08029B38)
CONSTANTS = range(0x08029B38, 0x0802DA10)
REGIONS = 0x0802DA10  # {from, to, size, function} of the initial RAM, then of the zeroed part
MASKED_INDEX = {0x080295D0: 4, 0x0802990A: 4}  # jump tables whose index is masked, not compared
CS, HI = 2, 8  # the conditions of a branch past a jump table
PADDING = (b"\0\0", b"\0\xbf", b"\xc0\x46")
LIBRARY = "arm_library.tsv"
STUB_JUMP = 8  # bytes


def sign(value, bits):
    return value - (1 << bits) if value >> (bits - 1) & 1 else value


class Trace:
    """The Thumb-2 code reached from some entries: its instructions, constants and jump tables, and where it goes."""

    def __init__(self, data):
        self.data = data
        self.code, self.pool, self.tables = {}, {}, {}  # address -> size
        self.targets, self.addresses = set(), set()  # of branches with a link, and built from pc
        self.values = set()  # of the constants
        self.unknown = []

    def half(self, at):
        return struct.unpack_from("<H", self.data, at - BASE)[0]

    def word(self, at):
        return struct.unpack_from("<I", self.data, at - BASE)[0]

    def literal(self, at, size=4):
        if BASE <= at <= BASE + len(self.data) - size:
            self.pool[at] = max(size, self.pool.get(at, 0))
            self.values.update(self.word(at + k) for k in range(0, size, 4))

    def follow(self, starts):
        todo = list(starts)
        while todo:
            at, in_it, limit, entries = todo.pop(), 0, 0, None
            while at in range(BASE, BASE + len(self.data) - 3) and at not in self.code:
                h, g = self.half(at), self.half(at + 2)
                wide = h >> 11 in (0b11101, 0b11110, 0b11111)
                self.code[at] = 4 if wide else 2
                conditional = in_it > 0
                if wide:
                    to, stop = self.wide(at, h, g, entries, todo)
                else:
                    to, stop = self.narrow(at, h)
                    if h & 0xF800 == 0x2800:  # cmp r, #n
                        limit = h & 0xFF
                    elif h & 0xFF00 in (0xD000 | CS << 8, 0xD000 | HI << 8):
                        entries = limit + (h >> 8 & 0xF == HI)
                    if h & 0xFF00 == 0xBF00 and h & 0xF:  # it
                        in_it = 6 - (h & -h & 0xF).bit_length()
                if to is not None:
                    todo.append(to)
                in_it = max(0, in_it - 1)
                at += self.code[at]
                if stop and not conditional:
                    break

    def narrow(self, at, h):
        """Where a 16-bit instruction goes, and whether the code ends there."""
        pc = at + 4 & ~3
        if h & 0xF000 == 0xD000 and h >> 8 & 0xF < 14:  # b<cond>
            return at + 4 + sign(h & 0xFF, 8) * 2, False
        if h & 0xF800 == 0xE000:  # b
            return at + 4 + sign(h & 0x7FF, 11) * 2, True
        if h & 0xF500 == 0xB100:  # cbz, cbnz
            return at + 4 + ((h >> 9 & 1) << 6 | (h >> 3 & 31) << 1), False
        if h & 0xF800 == 0x4800:  # ldr r, [pc]
            self.literal(pc + (h & 0xFF) * 4)
        elif h & 0xF800 == 0xA000:  # adr
            self.addresses.add(pc + (h & 0xFF) * 4)
        # bx, pop {.., pc}, mov pc, udf
        return None, h & 0xFF80 == 0x4700 or h & 0xFF00 in (0xBD00, 0xDE00) or h & 0xFF87 == 0x4687

    def wide(self, at, h, g, entries, todo):
        """Where a 32-bit instruction goes, and whether the code ends there."""
        pc, up, far = at + 4 & ~3, h & 0x80, g & 0xFFF
        if h & 0xF800 == 0xF000 and g & 0x8000:
            s, j1, j2 = h >> 10 & 1, g >> 13 & 1, g >> 11 & 1
            low = (h & 0x3FF) << 12 | (g & 0x7FF) << 1
            to = at + 4 + sign(s << 24 | (~(j1 ^ s) & 1) << 23 | (~(j2 ^ s) & 1) << 22 | low, 25)
            if g & 0xD000 == 0xD000:  # bl
                self.targets.add(to)
                return None, False
            if g & 0xD000 == 0x9000:  # b.w
                return to, True
            if g & 0xD000 == 0x8000 and h >> 6 & 0xE != 0xE:  # b<cond>.w
                return at + 4 + sign(s << 20 | j2 << 19 | j1 << 18 | low & 0x3FFFF, 21), False
        elif h & 0xFFF0 == 0xE8D0 and g & 0xFFE0 == 0xF000:  # tbb, tbh
            self.jump_table(at, 2 if g & 0x10 else 1, entries, todo)
            return None, True
        elif h & 0xFFD0 == 0xE890 and g & 0x8000:  # ldm {.., pc}
            return None, True
        elif h & 0xFF7F == 0xF85F:  # ldr.w r, [pc]
            self.literal(pc + (far if up else -far))
            return None, far != g and g >> 12 == 15
        elif h & 0xFFF0 in (0xF850, 0xF8D0):  # ldr pc, [r]
            return None, g >> 12 == 15
        elif h & 0xFF7F in (0xF81F, 0xF83F, 0xF91F, 0xF93F):  # ldrb, ldrh from pc
            self.literal(pc + (far if up else -far))
        elif h & 0xFE5F == 0xE85F and h & 0x120:  # ldrd from pc
            self.literal(pc + (g & 0xFF) * (4 if up else -4), 8)
        elif h & 0xFF3F == 0xED1F and g & 0xE00 == 0xA00:  # vldr from pc
            self.literal(pc + (g & 0xFF) * (4 if up else -4), 8 if g & 0x100 else 4)
        elif h & 0xFBFF in (0xF2AF, 0xF20F) and not g & 0x8000:  # adr.w
            n = (h >> 10 & 1) << 11 | (g >> 12 & 7) << 8 | g & 0xFF
            self.addresses.add(pc + (n if h & 0xFBFF == 0xF20F else -n))
        return None, False

    def jump_table(self, at, size, entries, todo):
        n = MASKED_INDEX.get(at, entries)
        if self.half(at) & 0xF != 15 or n is None:
            self.unknown.append(at)
            return
        self.tables[at + 4] = n * size + 1 & ~1
        for k in range(n):
            jump = self.half(at + 4 + 2 * k) if size == 2 else self.data[at + 4 + k - BASE]
            todo.append(at + 4 + 2 * jump)


def initial_ram(data):
    """The RAM the C library unpacks at the start (__decompress)."""
    source, _, size, _ = struct.unpack_from("<4I", data, REGIONS - BASE)
    out, i = bytearray(), source - BASE
    while len(out) < size:
        token = data[i]
        i += 1
        plain, run = token & 7, token >> 4
        if plain == 0:
            plain = data[i]
            i += 1
        if run == 0:
            run = data[i]
            i += 1
        out += data[i : i + plain - 1]
        i += plain - 1
        if token & 8:
            back = data[i]
            i += 1
            for _ in range(run + 2):
                out.append(out[-back])
        else:
            out += bytes(run)
    return bytes(out[:size])


def reached(data):
    """The code the vectors reach, with every function whose address stands in a constant or in the initial RAM."""
    ram = initial_ram(data)
    trace = Trace(data)
    words = [trace.word(at) for at in VECTORS[4::4]]
    words += [trace.word(at) for at in CONSTANTS[::4]]
    words += [trace.word(REGIONS + 12) | 1, trace.word(REGIONS + 28) | 1]
    words += [struct.unpack_from("<I", ram, k)[0] for k in range(0, len(ram) - 3, 4)]
    seen, new = set(), {w for w in words if w & 1 and w - 1 in CODE}
    while new - seen:
        trace.follow(sorted(w - 1 for w in new - seen))
        seen |= new
        new = {t | 1 for t in trace.targets} | {w for w in trace.values | trace.addresses if w & 1 and w - 1 in CODE}
    return trace


def read_tables(folder):
    """{table: {address: (name, size, kind)}} of the code; a kind is "data", or for the library its column "runs"."""
    tables = {}
    for path in [*sorted(folder.glob("functions*.tsv")), folder / LIBRARY]:
        rows = {}
        with path.open(encoding="utf-8", newline="") as text:
            for row in csv.DictReader(text, delimiter="\t", quoting=csv.QUOTE_NONE):
                at = int(row["address"], 16)
                name = row["name"] if path.name == LIBRARY else row["function"]
                if at in CODE and "#" not in name:
                    size = int(row["size"] if path.name == LIBRARY else row["stock_size"], 16)
                    rows[at] = (name, size, row["runs"] if path.name == LIBRARY else row["args"])
        tables[path.name] = rows
    return tables


def short_stubs(folder):
    """The rows that fn_diff/cfs0.sh would refuse for a function they stub, one line each."""
    rows = []
    for path in sorted(folder.glob("functions*.tsv")):
        with path.open(encoding="utf-8", newline="") as text:
            rows += csv.DictReader(text, delimiter="\t", quoting=csv.QUOTE_NONE)
    sizes = {row["function"]: int(row["stock_size"], 16) for row in rows if row["args"] != "data"}
    for row in rows:
        for name in (stub.partition(":")[0] for stub in row["stubs"].split() if ":" in stub):
            if not name.startswith("0x") and sizes.get(name, 0) < STUB_JUMP:
                yield f"{row['address']}: {row['function']} stubs {name}: {sizes.get(name, 'no')} bytes in the tables"


def spans(flags):
    """The runs of set flags of CODE, as (first address, length)."""
    start = None
    for i, flag in enumerate([*flags, False]):
        if flag and start is None:
            start = i
        elif not flag and start is not None:
            yield CODE.start + start, i - start
            start = None


def mark(flags, at, size):
    for k in range(max(at, CODE.start), min(at + size, CODE.stop)):
        flags[k - CODE.start] = True


def constant_size(data, at, code, used):
    """A text ends with its NUL, any other constant where the next known thing begins."""
    text = data[at - BASE : data.index(b"\0", at - BASE)]
    if text and all(c in b"\t\n\r\x1b" or 32 <= c < 127 for c in text):
        return len(text) + 1
    known = (k for k in range(at - CODE.start, len(CODE)) if code[k] or used[k])
    return next(known, len(CODE)) - (at - CODE.start)


def check(data, folder):
    tables = read_tables(folder)
    rows = {at: row for table in tables.values() for at, row in table.items()}
    named, code, used = (bytearray(len(CODE)) for _ in range(3))
    mark(used, HEADER.start, len(HEADER))
    for table in tables.values():
        for at, (_, size, _) in table.items():
            mark(named, at, size)
    every = Trace(data)
    every.follow(sorted(at for at, row in rows.items() if row[2] != "data"))
    for at, size in every.code.items():
        mark(code, at, size)
    for at, size in [*every.pool.items(), *every.tables.items()]:
        mark(used, at, size)
    for at in every.addresses:
        if at in CODE and not used[at - CODE.start] and not code[at - CODE.start]:
            mark(used, at, constant_size(data, at, code, used))
    wrong = [f"{at:#010x}: a jump table of unknown length" for at in every.unknown]
    for at, size in spans(a and not b for a, b in zip(code, named)):
        wrong.append(f"{at:#010x}: {size} bytes of code in no table")
    for at, size in spans(not (a or b or c) for a, b, c in zip(code, named, used)):
        text = data[at - BASE : at - BASE + size]
        if any(text) and text not in PADDING:
            wrong.append(f"{at:#010x}: {size} bytes that no code uses")

    runs = reached(data)
    starts = sorted(at for at, row in rows.items() if row[2] != "data")
    size_run = defaultdict(int)
    for at, size in runs.code.items():
        if at in CODE:
            size_run[starts[bisect_right(starts, at) - 1]] += size
    for at, (name, _, kind) in tables[LIBRARY].items():
        if kind != ("yes" if at in runs.code else "no"):
            wrong.append(f"{at:#010x}: {LIBRARY} says {name} runs: {kind}")
    for table, own in tables.items():
        functions = {at: row for at, row in own.items() if row[2] != "data"}
        on = [at for at in functions if at in runs.code]
        print(f"{table}: {len(functions)} functions, {sum(r[1] for r in functions.values())} bytes; {len(on)} run")
    print(f"code: {sum(code)} bytes, {sum(size_run.values())} of them run")
    return wrong


def main(argv):
    folder = Path(__file__).resolve().parents[2] / "firmware/cfs"
    if argv[:1] == ["-t"] and len(argv) == 3:
        folder, argv = Path(argv[1]), argv[2:]
    if len(argv) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    data = Path(argv[0]).read_bytes()
    if hashlib.sha256(data).hexdigest() != IMAGE_SHA256:
        print(f"{argv[0]} is not firmware 1.1.8.0's cfs0 image", file=sys.stderr)
        return 2
    wrong = [*check(data, folder), *short_stubs(folder)]
    print(*wrong, sep="\n", end="\n" if wrong else "")
    print("every byte of the code has a name" if not wrong else f"{len(wrong)} places without a name or wrong")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
