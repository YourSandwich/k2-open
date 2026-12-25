"""Check what stock_data.py writes against stock: assemble it and compare every piece byte by byte, every pointer by
where it leads, and the order of the pieces.

    python3 tests/display_server/stock_data_check.py ROOTFS programs/display_server/stock_data.tsv     (needs arm-none-eabi-as)

Exit 0: all pieces equal; 1: some differ; 2: an input or the assembler failed.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path[:0] = [str(Path(__file__).parent), str(Path(__file__).parent.parent / 'master_server')]
import stock_data
from static_parity import Elf

SIZES = {'picture': 12, 'font': stock_data.FONT, 'texts': 4 * stock_data.LANGUAGES, 'long_texts': 4 * stock_data.LANGUAGES}


class Pieces:
    """The assembled object: symbols by name, the pointer at each place."""

    def __init__(self, path: Path) -> None:
        elf = Elf(path)
        home = dict(enumerate(elf.names))
        self.data = {name: elf.data[header[4]:header[4] + header[5]] for name, header in zip(elf.names, elf.secs, strict=True)
                     if name in ('.rodata', '.data')}
        self.symbols = {name: (home.get(section, ''), value) for name, value, _, _, section in elf.syms if name}
        self.pointers: dict[tuple[str, int], tuple[str, int]] = {}
        for section, places in elf.relocs.items():
            for at, (_, symbol) in places.items():
                _, value, _, _, target = elf.syms[symbol]
                self.pointers[home[section], at] = home.get(target, ''), value

    def word(self, section: str, at: int) -> int:
        return int.from_bytes(self.data[section][at:at + 4], 'little')


def differences(stock: stock_data.Stock, ours: Pieces, kind: str, addr: int, name: str) -> list[str]:
    """Follow the piece from its symbol: equal bytes, and behind each pointer again equal bytes."""
    bad = []
    todo = [(ours.symbols[name], addr, SIZES[kind])]
    seen = set()
    while todo:
        (section, start), place, size = todo.pop()
        for at in range(0, size - 3, 4):
            here = section, start + at
            want = stock.words(place + at, 1)[0]
            if here not in ours.pointers:
                if ours.word(*here) != want:
                    bad.append(f'{name}: {place + at:#x} is {want:#x}, ours {ours.word(*here):#x}')
                continue
            home, base = ours.pointers[here]
            if home not in ours.data:
                continue
            target = home, base + ours.word(*here)
            if (target, want) not in seen:
                seen.add((target, want))
                todo.append((target, want, reach(stock, kind, place + at, addr, want)))
        tail = size % 4
        end = stock.offset(place, size) + size
        if ours.data[section][start + size - tail:start + size] != stock.data[end - tail:end]:
            bad.append(f'{name}: the last bytes at {place + size - tail:#x}')
    return bad


def reach(stock: stock_data.Stock, kind: str, place: int, addr: int, target: int) -> int:
    """How much lies behind a pointer: a whole text, a picture's pixels, of a font all up to its end."""
    if kind in ('texts', 'long_texts'):
        return stock.text_size(target)
    return stock.words(addr + 4, 1)[0] if kind == 'picture' else addr + stock_data.FONT - target


def defined(stock: stock_data.Stock, header: str, kind: str, addr: int, name: str) -> bool:
    """Whether the texts of a #define are stock's."""
    line = re.search(rf'^#define {name} (.*)$', header, re.M)
    texts = [re.sub(r'\\(\d{3})', lambda byte: chr(int(byte[1], 8)), text).encode('latin-1')
             for text in re.findall(r'"([^"]*)"', line[1] if line else '')]
    places = stock.words(addr, stock_data.LANGUAGES) if kind == 'array' else [addr]
    return texts == [stock.data[stock.offset(place, 1):].split(b'\0', 1)[0] for place in places]


def out_of_order(stock: stock_data.Stock, ours: Pieces, rows: list[tuple[str, int, str]]) -> list[str]:
    """The pieces of a section that do not stand behind the one before them, as in stock."""
    last: dict[str, int] = {}
    bad = []
    for kind, addr, name in sorted(rows, key=lambda row: row[1]):
        if kind in SIZES:
            section, at = ours.symbols[name]
            if section != stock.section(addr) or at <= last.get(section, -1):
                bad.append(f'{name}: another place in {section}')
            last[section] = at
    return bad


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    path, _, objects = stock_data.read_table(Path(argv[1]))
    ours = {}
    with tempfile.TemporaryDirectory(dir=Path.home() / '.cache') as scratch:
        if stock_data.main([argv[0], argv[1], scratch]):
            return 2
        for part in objects:
            command = ['arm-none-eabi-as', '-o', f'{scratch}/{part}.o', f'{scratch}/{part}.S']
            if subprocess.run(command, check=False).returncode:
                return 2
            ours[part] = Pieces(Path(scratch, f'{part}.o'))
        header = Path(scratch, 'stock_data.h').read_text()
    stock = stock_data.Stock(Path(argv[0]).resolve() / path)
    bad = []
    for part, rows in objects.items():
        bad += out_of_order(stock, ours[part], rows)
        for row in rows:
            try:
                if row[0] in ('array', 'secret'):
                    bad += [] if defined(stock, header, *row) else [f'{row[2]}: another string']
                else:
                    bad += differences(stock, ours[part], *row)
            except stock_data.InputError as error:
                bad.append(f'{row[2]}: a pointer leads nowhere: {error}')
    for line in bad[:20]:
        print(line)
    pointers = sum(len(pieces.pointers) for pieces in ours.values())
    print(f'{sum(map(len, objects.values()))} pieces, {pointers} pointers, {len(bad)} differences')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
