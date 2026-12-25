"""Compares a rebuilt object with the vendor's prebuilt one (notes/protocol/nozzle_firmware.md, "The closed parts").
usage: python3 -I firmware/main_and_nozzle/objcmp.py VENDOR.o OURS.o, both read as ELF32 little-endian relocatable files.
Every section is classified by name: code, strings and data must be byte-equal with equal relocations (a global
target by name, a local one by its section's place and offset), .bss by size; the excluded kinds are printed with
their reason; any other section is an error. The global symbols must be equal too. Exit 0 equal, 1 different, 2 an
input error (unreadable, not such an ELF, an unknown section).
"""
import re
import struct
import sys

MAX_FILE = 16 << 20
SHT_SYMTAB, SHT_NOBITS, SHT_REL, SHT_RELA = 2, 8, 9, 4
STB_LOCAL, STT_SECTION = 0, 3
SHN_UNDEF, SHN_LORESERVE = 0, 0xFF00
SPECIAL = {SHN_UNDEF: "UND", 0xFFF1: "ABS", 0xFFF2: "COMMON"}
UID = re.compile(r"^(\.(?:bss|data)\..+)\.\d+$")
BYTES = (re.compile(r"^\.(text|rodata|data)\..+$"), re.compile(r"^\.(compile_time_request|comment|ARM\.attributes)$"))
SIZE_ONLY = (re.compile(r"^\.bss\..+$"), re.compile(r"^\.(text|data|bss)$"))
EXCLUDED = (
    (re.compile(r"^\.debug_\w+$"), "DWARF: records the vendor's source text lines, file paths and build directory"),
    (re.compile(r"^\.gnu\.debuglto_\.debug_\w+$"), "early LTO DWARF: the same records, for the LTO link"),
    (re.compile(r"^\.gnu\.lto_.+$"), "LTO bytecode: GIMPLE with the vendor's source locations and declaration "
     "uids; the images linked from it are the end-to-end check"),
    (re.compile(r"^\.group$"), "COMDAT groups of the -ggdb3 macro tables, debug only"),
    (re.compile(r"^\.(symtab|strtab|shstrtab)$"), "symbol and name tables: checked through the global symbols and "
     "the relocations"),
)


class ElfError(Exception):
    """An object this tool cannot read, named with the file and what failed."""


def field(data, fmt, off, what):
    end = off + struct.calcsize(fmt)
    if off < 0 or end > len(data):
        raise ElfError("%s out of the file (offset %d)" % (what, off))
    return struct.unpack_from(fmt, data, off)


def cstr(data, off, what):
    end = data.find(b"\0", off) if 0 <= off < len(data) else -1
    if end < 0:
        raise ElfError("%s: no terminated string at %d" % (what, off))
    return data[off:end].decode("latin-1")


class Obj:
    def __init__(self, path):
        with open(path, "rb") as f:
            data = f.read(MAX_FILE + 1)
        if len(data) > MAX_FILE:
            raise ElfError("%s: larger than %d B" % (path, MAX_FILE))
        if data[:6] != b"\x7fELF\x01\x01":
            raise ElfError("%s: not an ELF32 little-endian file" % path)
        shoff, = field(data, "<I", 0x20, "e_shoff")
        shentsize, shnum, shstrndx = field(data, "<HHH", 0x2E, "e_shentsize")
        if shentsize != 40 or shnum == 0 or shstrndx >= shnum:
            raise ElfError("%s: bad section header table" % path)
        raw = [field(data, "<10I", shoff + i * 40, "section header %d" % i) for i in range(shnum)]
        names_off, names_size = raw[shstrndx][4], raw[shstrndx][5]
        self.secs = []
        for i, h in enumerate(raw):
            name = cstr(data, names_off + h[0], "%s section %d name" % (path, i)) if h[0] < names_size else None
            if name is None:
                raise ElfError("%s: section %d name outside .shstrtab" % (path, i))
            body = b"" if h[1] == SHT_NOBITS else data[h[4]:h[4] + h[5]]
            if h[1] != SHT_NOBITS and len(body) != h[5]:
                raise ElfError("%s: section %s runs past the file" % (path, name))
            self.secs.append({"name": name, "type": h[1], "size": h[5], "body": body, "link": h[6], "info": h[7],
                              "entsize": h[9]})
        self.path = path
        self.syms = self._symbols()

    def _symbols(self):
        tabs = [s for s in self.secs if s["type"] == SHT_SYMTAB]
        if len(tabs) != 1:
            raise ElfError("%s: %d symbol tables" % (self.path, len(tabs)))
        tab = tabs[0]
        if tab["link"] >= len(self.secs):
            raise ElfError("%s: symbol table string link out of range" % self.path)
        strs = self.secs[tab["link"]]["body"]
        syms = []
        for off in range(0, len(tab["body"]) - 15, 16):
            name, value, size, info, _, shndx = struct.unpack_from("<IIIBBH", tab["body"], off)
            syms.append({"name": cstr(strs, name, "%s symbol name" % self.path), "value": value, "size": size,
                         "bind": info >> 4, "type": info & 15, "shndx": shndx})
        return syms


def norm(name):
    m = UID.match(name)
    return m.group(1) if m else name


def kind(name):
    if any(p.match(name) for p in BYTES):
        return "bytes"
    if any(p.match(name) for p in SIZE_ONLY):
        return "size"
    for p, why in EXCLUDED:
        if p.match(name):
            return "excluded: " + why
    return None


def view(o):
    """The compared sections in file order, the excluded ones with their reason, and each kept section's place."""
    kept, excluded, place = [], [], {}
    for i, s in enumerate(o.secs):
        if i == 0:
            continue
        if s["type"] in (SHT_REL, SHT_RELA):
            target = o.secs[s["info"]]["name"] if s["info"] < len(o.secs) else None
            if s["type"] == SHT_RELA or target is None or kind(target) is None:
                raise ElfError("%s: unknown relocation section %s" % (o.path, s["name"]))
            continue
        k = kind(s["name"])
        if k is None:
            raise ElfError("%s: unknown section %s" % (o.path, s["name"]))
        if k.startswith("excluded"):
            excluded.append((s["name"], k))
        else:
            place[i] = len(kept)
            kept.append(i)
    return kept, excluded, place


def target(o, sym, place):
    if sym["bind"] != STB_LOCAL:
        return "global %s" % sym["name"]
    where = place.get(sym["shndx"], "outside %s" % o.secs[sym["shndx"]]["name"]
                      if 0 < sym["shndx"] < min(len(o.secs), SHN_LORESERVE) else "shndx %d" % sym["shndx"])
    return "local section #%s+%d" % (where, sym["value"]) if sym["type"] != STT_SECTION else "section #%s" % where


def relocs(o, idx, place):
    out = []
    for s in o.secs:
        if s["type"] == SHT_REL and s["info"] == idx:
            for off in range(0, len(s["body"]) - 7, 8):
                r_off, info = struct.unpack_from("<II", s["body"], off)
                if info >> 8 >= len(o.syms):
                    raise ElfError("%s: relocation symbol %d out of range" % (o.path, info >> 8))
                out.append((r_off, info & 0xFF, target(o, o.syms[info >> 8], place)))
    return sorted(out)


def globals_(o, place, excluded):
    """The global symbols, except those defined in an excluded section (their names go to EXCLUDED)."""
    out = []
    for s in o.syms:
        if s["bind"] == STB_LOCAL:
            continue
        if s["shndx"] in SPECIAL:
            sec = SPECIAL[s["shndx"]]
        elif s["shndx"] in place:
            sec = str(place[s["shndx"]])
        elif 0 < s["shndx"] < len(o.secs) and (kind(o.secs[s["shndx"]]["name"]) or "").startswith("excluded"):
            excluded.append(s["name"])
            continue
        else:
            raise ElfError("%s: global symbol %s in section %d" % (o.path, s["name"], s["shndx"]))
        out.append((s["name"], s["bind"], s["type"], s["size"], sec, s["value"]))
    return sorted(out)


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    try:
        a, b = Obj(sys.argv[1]), Obj(sys.argv[2])
        ka, xa, pa = view(a)
        kb, xb, pb = view(b)
        diffs = 0
        for name, why in sorted(set(xa) | set(xb)):
            print("excluded %-36s %s" % (name, why[len("excluded: "):]))
        if len(ka) != len(kb):
            print("DIFFER section count: vendor %d, ours %d" % (len(ka), len(kb)))
            diffs += 1
        for ia, ib in zip(ka, kb):
            sa, sb = a.secs[ia], b.secs[ib]
            label = "%s / %s" % (sa["name"], sb["name"]) if sa["name"] != sb["name"] else sa["name"]
            problems = []
            if norm(sa["name"]) != norm(sb["name"]):
                problems.append("name")
            if sa["size"] != sb["size"]:
                problems.append("size %d vs %d" % (sa["size"], sb["size"]))
            if kind(sa["name"]) == "bytes" and sa["body"] != sb["body"]:
                problems.append("bytes")
            ra, rb = relocs(a, ia, pa), relocs(b, ib, pb)
            if ra != rb:
                problems.append("relocations %d vs %d" % (len(ra), len(rb)))
            print("%s %-44s %s" % ("DIFFER" if problems else "equal ", label, ", ".join(problems)))
            diffs += bool(problems)
        xsym = []
        ga, gb = globals_(a, pa, xsym), globals_(b, pb, xsym)
        for name in xsym:
            print("excluded symbol %-29s defined in an excluded section (its name carries the source file name)" % name)
        if ga != gb:
            print("DIFFER global symbols: vendor only %s; ours only %s" % (sorted(set(ga) - set(gb)),
                                                                        sorted(set(gb) - set(ga))))
            diffs += 1
    except (OSError, ElfError) as e:
        print("objcmp: %s" % e)
        return 2
    print("compared %d sections, %d differ" % (len(ka), diffs))
    return 1 if diffs else 0


if __name__ == "__main__":
    sys.exit(main())
