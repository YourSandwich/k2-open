"""Write or check the header of a board's image (firmware/README.md, "Image header"): at 0x200 the version, the CRC-16/UMTS
of the file with CRC and size taken as zero, the file's size, then 14 zero bytes. LIMIT is the longest image the board has
room for. GPLv3.

usage: app_header.py write LINKED OUT LIMIT [VERSION]   fills CRC and size, and puts VERSION in place of the linked one
       app_header.py check IMAGE LIMIT VERSION
exit 0 written or in order, 1 the header is wrong, 2 bad input"""
import os
import stat
import struct
import sys

AT, CRC_AT, END = 0x200, 0x20C, 0x220
ZEROS_AT = CRC_AT + 6


class BadInput(Exception):
    """An argument or a file this tool cannot use, and why."""


def crc16(data):
    """CRC-16/UMTS: polynomial 0x8005, MSB first, init 0, no final XOR."""
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = (crc << 1 ^ 0x8005 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def filled(image, version):
    """The linked image with CRC and size filled in, under version if one is given."""
    linked = image[AT:CRC_AT]
    if any(image[CRC_AT:ZEROS_AT]) or not all(0x21 <= byte < 0x7F for byte in linked):
        raise BadInput(f"no header at {AT:#x}: 12 printable characters, then CRC and size as zero")
    image = image[:AT] + (version or linked) + image[CRC_AT:]
    return image[:CRC_AT] + struct.pack("<HI", crc16(image), len(image)) + image[ZEROS_AT:]


def problems(image, version):
    """The header's faults against version, one text each."""
    crc, size = struct.unpack_from("<HI", image, CRC_AT)
    found = []
    if image[AT:CRC_AT] != version:
        found.append(f"version {image[AT:CRC_AT]!r}")
    if crc != crc16(image[:CRC_AT] + bytes(6) + image[ZEROS_AT:]):
        found.append(f"crc {crc:#06x}")
    if size != len(image):
        found.append(f"size {size}, the file {len(image)}")
    if any(image[ZEROS_AT:END]):
        found.append("reserved bytes not zero")
    return found


def read_image(path, limit):
    """A regular file of a header's length up to limit; a FIFO is refused before a read could wait on it for ever."""
    with open(os.open(path, os.O_RDONLY | os.O_NONBLOCK), "rb") as f:
        if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
            raise BadInput(f"{path}: not a regular file")
        image = f.read(limit + 1)
    if not END <= len(image) <= limit or len(image) % 4:
        raise BadInput(f"{path}: its length is not a multiple of 4 from {END} to {limit}")
    return image


def version_of(text):
    if len(text) != CRC_AT - AT or not all("!" <= c <= "~" for c in text):
        raise BadInput(f"version {text!r} is not 12 printable characters")
    return text.encode()


def limit_of(text):
    try:
        limit = int(text, 0)
    except ValueError:
        limit = 0
    if not END <= limit <= 1 << 24:
        raise BadInput(f"limit {text!r} is no image size")
    return limit


def main(argv):
    try:
        match argv[1:]:
            case ["write", linked, out, limit, *tag] if len(tag) < 2:
                image = filled(read_image(linked, limit_of(limit)), version_of(tag[0]) if tag else None)
                with open(out, "wb") as f:
                    f.write(image)
                return 0
            case ["check", path, limit, version]:
                found = problems(read_image(path, limit_of(limit)), version_of(version))
                print(f"{path}: {'; '.join(found) or 'header ok'}")
                return 1 if found else 0
            case _:
                raise BadInput(f"usage\n{__doc__}")
    except (OSError, BadInput) as error:
        print(f"app_header.py: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
