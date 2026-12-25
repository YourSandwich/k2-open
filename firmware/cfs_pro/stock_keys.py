"""Write the keys of the stock CFS Pro image into a C header, and its digits and pictures into a file for the
assembler (src/screen/pictures.S), for one build; the bytes never enter the repository.

usage: stock_keys.py <cfs6_100_G31-cfs6_236_000.bin> <out .h> <out pictures .bin>
The default key, chip id and reader setting are constants of the image; the two AES keys of the filament tags are
followed through the instructions gcc made of them. Prints nothing; exit 0 written, 2 on bad input. GPLv3."""
import hashlib
import struct
import sys

IMAGE_SHA256 = "3964c5ce8cb1f2849d4ffe9eb8239ca5ec01fc62fd113543a5d1b8b3d957b7a0"
BASE = 0x08004000
ARRAYS = {"FM15_DEFAULT_KEY": (0x0801EA1A, 16), "FM15_DEFAULT_CHIP_ID": (0x0801EE1D, 8),
          "FM15_READER_CFG": (0x08022A02, 15)}
PICTURES = (0x0801F2D0, 10093)
KEY_CODE = {"TAG_KEY_A": (0x0801163C, 0x08011656, 0), "TAG_KEY_B": (0x08011666, 0x0801168C, 16)}


class Refused(Exception):
    """The image is not the one these addresses are for."""


def wide_immediate(first, second):
    """The value of a Thumb-2 modified immediate, or of a plain 12 bit one (ADDW, SUBW)."""
    imm12 = (first >> 10 & 1) << 11 | (second >> 12 & 7) << 8 | second & 0xFF
    if first & 0x0200:
        return imm12
    if imm12 >> 10 == 0:
        byte = imm12 & 0xFF
        return (byte, byte * 0x00010001, byte * 0x01000100, byte * 0x01010101)[imm12 >> 8 & 3]
    turn, byte = imm12 >> 7, 0x80 | imm12 & 0x7F
    return (byte >> turn | byte << 32 - turn) & 0xFFFFFFFF


def stored_words(image, start, end, offset):
    """The four words the code from start to end builds and stores, by place."""
    def half(address):
        return struct.unpack_from("<H", image, address - BASE)[0]

    register, stored, at = {}, {}, start
    while at < end:
        op, second = half(at), half(at + 2)
        if op >> 11 == 0b01001:                                 # ldr rd, [pc, #imm]
            literal = (at + 4 & ~3) + (op & 0xFF) * 4
            register[op >> 8 & 7] = struct.unpack_from("<I", image, literal - BASE)[0]
        elif op >> 11 == 0b00111:                               # subs rd, #imm
            register[op >> 8 & 7] = register[op >> 8 & 7] - (op & 0xFF) & 0xFFFFFFFF
        elif op >> 11 == 0b01100:                               # str rt, [rn, #imm]
            stored[(op >> 6 & 31) * 4] = register[op & 7]
        elif op >> 11 == 0b10010:                               # str rt, [sp, #imm]
            stored[(op & 0xFF) * 4] = register[op >> 8 & 7]
        elif op & 0xFFF0 == 0xE9C0:                             # strd rt, rt2, [rn, #imm]
            stored[(second & 0xFF) * 4] = register[second >> 12]
            stored[(second & 0xFF) * 4 + 4] = register[second >> 8 & 15]
        elif op & 0xF800 == 0xF000 and op >> 5 & 15 in (0b1000, 0b0000, 0b1101, 0b0101):
            sign = -1 if op >> 5 & 15 in (0b1101, 0b0101) else 1   # add, sub rd, rn, #imm
            register[second >> 8 & 15] = register[op & 15] + sign * wide_immediate(op, second) & 0xFFFFFFFF
        elif op & 0xFF80 != 0xB080 and op >> 8 != 0x46:         # sub sp and mov do not touch the key
            raise Refused(f"unknown instruction at {at:#x}")
        at += 4 if op >> 11 in (0b11101, 0b11110, 0b11111) else 2
    if sorted(stored) != [offset + 4 * i for i in range(4)]:
        raise Refused(f"no key at {start:#x}")
    return [stored[k] for k in sorted(stored)]


def header(image):
    if hashlib.sha256(image).hexdigest() != IMAGE_SHA256:
        raise Refused("not cfs6_100_G31-cfs6_236_000.bin of 1.1.8.0")
    values = {name: image[at - BASE:at - BASE + size] for name, (at, size) in ARRAYS.items()}
    lines = [f"#define {name} {{" + ", ".join(f"0x{b:02X}" for b in data) + "}" for name, data in values.items()]
    for name, place in KEY_CODE.items():
        lines.append(f"#define {name} {{" + ", ".join(f"0x{w:08X}" for w in stored_words(image, *place)) + "}")
    return "/* Made by stock_keys.py from the stock image for one build; never commit it. */\n" + "\n".join(lines) + "\n"


def main(argv):
    if len(argv) != 4:
        print("usage: stock_keys.py <stock image> <out .h> <out pictures .bin>", file=sys.stderr)
        return 2
    try:
        with open(argv[1], "rb") as file:
            image = file.read()
        text, start = header(image), PICTURES[0] - BASE
        with open(argv[2], "w", encoding="ascii") as out:
            out.write(text)
        with open(argv[3], "wb") as out:
            out.write(image[start:start + PICTURES[1]])
    except (OSError, Refused) as error:
        print(f"stock_keys.py: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
