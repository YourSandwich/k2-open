"""Check our linked RFID app image against stock's at the image level: the header (version, size, CRC-16/UMTS with
both fields zero; notes/mcu_update.images.md, "Layout"), the 51 vectors (each reaches the function of the
same name as stock's, by functions.tsv), the stack top, every RAM object at ram.tsv's stock address, and the size.
usage: rfd0_image_check.py [--tagged <tagged image>] <stock image> <our image> <our elf> <tsv>..., the tsv files
functions.tsv or ram.tsv. --tagged: link.sh's build with TAG, which may differ from our image only in 0x200-0x211.
Exit 0 pass, 1 fail, 2 bad input.
"""
import hashlib
import struct
import sys

BASE = 0x08003000
IMAGE_SHA256 = "23eeaa282f70afebfe1a1f88d990276e324fad0c4fdc29fe082c6a6809dd43ca"
TAG = b"rfd0_901_010"  # the version a --tagged build carries, so that a board can be told from one with stock's
VECTORS = 51
VERSION_AT, CRC_AT, SIZE_AT, HEADER_END = 0x200, 0x20C, 0x20E, 0x212
APP_AREA = 0xD000
RAM_TOP = 0x20000990
POLY = 0x8005
SHT_SYMTAB, STT_OBJECT, STT_FUNC = 2, 1, 2
RAM = range(0x20000000, RAM_TOP + 1)


class InputError(Exception):
    pass


def crc16(data):
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ POLY if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def unpack(fmt, data, off):
    if off < 0 or off + struct.calcsize(fmt) > len(data):
        raise InputError(f"read of {fmt} at {off:#x} past the end ({len(data):#x})")
    return struct.unpack_from(fmt, data, off)


def symbols_of_elf(data):
    """(name, value, type) of every named symbol of a little-endian ELF32 ARM file."""
    if data[:6] != b"\x7fELF\x01\x01" or unpack("<H", data, 0x12)[0] != 40:
        raise InputError("not a little-endian ELF32 ARM file")
    shoff, = unpack("<I", data, 0x20)
    shentsize, shnum = unpack("<HH", data, 0x2E)
    if shentsize != 40:
        raise InputError(f"section header entry size {shentsize}")
    headers = [unpack("<10I", data, shoff + k * shentsize) for k in range(shnum)]
    found = []
    for sh in headers:
        if sh[1] != SHT_SYMTAB:
            continue
        if sh[6] >= shnum:
            raise InputError("symbol table without a string table")
        strtab = headers[sh[6]]
        for off in range(sh[4], sh[4] + sh[5] - sh[5] % 16, 16):
            name, value, _, info = unpack("<IIIB", data, off)
            start = strtab[4] + name
            end = data.find(b"\0", start, strtab[4] + strtab[5])
            if end < 0:
                raise InputError(f"symbol name at {start:#x} not terminated")
            if end > start:
                found.append((data[start:end].decode("ascii", "replace"), value, info & 0xF))
    return found


def ram_problems(symbols, ram):
    """Every RAM object of ours and the stack top sit at the stock address ram.tsv gives, and ram.tsv names no other."""
    ours = {name: value for name, value, kind in symbols
            if value in RAM and (kind == STT_OBJECT or name == "__initial_sp")}
    problems = [f"{name} at {ours[name]:#x}, stock {addr:#x}" for name, addr in ram.items() if ours.get(name) != addr]
    problems += [f"{name} at {value:#x} is not in ram.tsv" for name, value in ours.items() if name not in ram]
    return problems


def rows_of(paths):
    """Address to function name from the function tables (`<object>:<name>` rows give the name), and name to address
    from the RAM table (header `name`, `address`)."""
    names, ram = {}, {}
    for path in paths:
        lines = open(path).read().splitlines()
        kind = lines[0].split("\t")[:2] if lines else []
        if kind not in (["function", "address"], ["name", "address"]):
            raise InputError(f"{path}: neither a function nor a RAM table")
        for n, line in enumerate(lines[1:], 2):
            cols = line.split("\t")
            try:
                if kind[0] == "name":
                    ram[cols[0]] = int(cols[1], 16)
                else:
                    names[int(cols[1], 16)] = cols[0].rpartition(":")[2]
            except (IndexError, ValueError):
                raise InputError(f"{path}:{n}: no hex address") from None
    return names, ram


def header_problems(image, version):
    if len(image) % 4 or len(image) < HEADER_END:
        return [f"size {len(image)} is not a multiple of 4 of at least {HEADER_END:#x}"]
    crc, size = unpack("<HI", image, CRC_AT)
    problems = []
    if image[VERSION_AT:CRC_AT] != version:
        problems.append(f"version {image[VERSION_AT:CRC_AT]!r}, want {version!r}")
    if size != len(image):
        problems.append(f"size field {size}, file {len(image)}")
    zeroed = image[:CRC_AT] + bytes(HEADER_END - CRC_AT) + image[HEADER_END:]
    if crc != crc16(zeroed):
        problems.append(f"CRC field {crc:#06x}, computed {crc16(zeroed):#06x}")
    return problems


def tagged_problems(tagged, image):
    """The build with our tag beside the default one: its header holds TAG, and no byte differs outside the header."""
    problems = header_problems(tagged, TAG)
    if len(tagged) != len(image):
        return problems + [f"tagged {len(tagged)} bytes, ours {len(image)}"]
    outside = [i for i, (a, b) in enumerate(zip(image, tagged)) if a != b and not VERSION_AT <= i < HEADER_END]
    if outside:
        problems.append(f"{len(outside)} bytes differ outside {VERSION_AT:#x}-{HEADER_END - 1:#x}, "
                        f"first {outside[0]:#x}")
    return problems


def vector_problems(image, stock, ours, names):
    """Each of our vectors reaches the function stock's vector reaches, by name; reserved ones stay 0."""
    problems = []
    sp, = unpack("<I", image, 0)
    if sp != RAM_TOP:
        problems.append(f"initial SP {sp:#x}, stock's RAM top {RAM_TOP:#x}")
    for k in range(1, VECTORS):
        mine, = unpack("<I", image, 4 * k)
        theirs, = unpack("<I", stock, 4 * k)
        if theirs == 0 or mine == 0:
            if mine != theirs:
                problems.append(f"vector {k}: {mine:#x}, stock {theirs:#x}")
            continue
        want = names.get(theirs & ~1)
        got = ours.get(mine & ~1) if mine & 1 else None
        if want is None:
            raise InputError(f"vector {k}: stock's {theirs:#x} is in no table")
        if got != want:
            problems.append(f"vector {k}: {mine:#x} reaches {got}, stock's {want}")
    return problems


def main(argv):
    tagged_path = None
    if len(argv) > 2 and argv[1] == "--tagged":
        tagged_path, argv = argv[2], [argv[0], *argv[3:]]
    if len(argv) < 5:
        print("usage: rfd0_image_check.py [--tagged <tagged image>] <stock image> <our image> <our elf> "
              "<functions.tsv or ram.tsv>...", file=sys.stderr)
        return 2
    try:
        stock = open(argv[1], "rb").read()
        if hashlib.sha256(stock).hexdigest() != IMAGE_SHA256:
            raise InputError(f"{argv[1]} is not rfd0_010_G21-rfd0_000_010.bin of 1.1.7.0")
        image = open(argv[2], "rb").read(APP_AREA + 1)
        symbols = symbols_of_elf(open(argv[3], "rb").read())
        ours = {}
        for name, value, kind in symbols:
            if kind == STT_FUNC:
                ours.setdefault(value & ~1, name)
        names, ram = rows_of(argv[4:])
        if not ram:
            raise InputError("no RAM table (ram.tsv) given")
        checks = {
            "header": header_problems(image, stock[VERSION_AT:CRC_AT]),
            "vectors": vector_problems(image, stock, ours, names),
            "ram": ram_problems(symbols, ram),
            "size": [] if len(image) <= APP_AREA else [f"{len(image)} bytes exceed the app area {APP_AREA:#x}"],
        }
        if tagged_path is not None:
            checks["tagged"] = tagged_problems(open(tagged_path, "rb").read(APP_AREA + 1), image)
    except (InputError, OSError) as e:
        print(f"rfd0_image_check: {e}", file=sys.stderr)
        return 2
    for name, problems in checks.items():
        print(f"{name}: {'; '.join(problems) if problems else 'ok'}")
    print(f"image {len(image)} bytes, stock {len(stock)}, app area {APP_AREA:#x}; last flash byte "
          f"{BASE + len(image) - 1:#010x}, stock's {BASE + len(stock) - 1:#010x}")
    return 1 if any(checks.values()) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
