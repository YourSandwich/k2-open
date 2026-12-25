"""Make the data of a program for a build: its texts out of programs/texts/, its pictures, own fonts, passwords and long legal texts out of
the user's own stock image.

    python3 -I tests/display_server/stock_data.py ROOTFS programs/display_server/stock_data.tsv OUT_DIR

The repository holds no picture, font or password of stock, only this table: a line 'stock <path> <sha256>', then
'picture|font|texts|array|long_texts|secret <address of its descriptor, of the first language's pointer, or of the string> <name>'.
'texts' and 'array' are written from the line of that name in programs/texts/<folder of the table>.tsv; without the folder programs/texts
they come out of the image, as 'long_texts' always do. It writes OUT_DIR/stock_data.S, whose .incbin lines
read the image while it is assembled, and OUT_DIR/stock_data.h with the declarations. An array (for a program that keeps its texts among
its other strings) or a secret is a #define there, so that folder is never committed. The pieces stand in the table's order;
those behind a line 'object <name>' go to OUT_DIR/<name>.S instead, for a link that has other files between them.
Exit 0: written; 2: input it cannot read.
"""
import hashlib
import re
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

LANGUAGES = 11
MAX_IMAGE = 64 << 20
ROW = re.compile(r'(picture|font|texts|array|long_texts|secret)\t(0x[0-9a-f]{1,8})\t([A-Za-z_]\w*)')
OBJECT = re.compile(r'object\t([a-z]\w*)')
STOCK = re.compile(r'stock\t([\w./-]+)\t([0-9a-f]{64})')
PLAIN = re.compile(rb'[ -~]+')
ESCAPE = re.compile(r'\\(?:([nt\\])|u([0-9a-f]{4}))')
ESCAPED = {'n': '\n', 't': '\t', '\\': '\\'}
SECTIONS = {'.rodata', '.data', '.bss'}
FONT_CALLS = ('lv_font_get_glyph_dsc_fmt_txt', 'lv_font_get_bitmap_fmt_txt')
FONT, CMAP, CACHE = 32, 20, 8  # bytes of lv_font_t, a map of characters and a font's cache, with LV_USE_LARGE_COORD


class InputError(Exception):
    """An input the tool cannot use: what it is and what is wrong with it."""


class Stock:
    """The three data sections of the program, by address."""

    def __init__(self, path: Path) -> None:
        self.path = path
        try:
            with path.open('rb') as file:
                self.data = file.read(MAX_IMAGE + 1)
            table, count, names = (struct.unpack_from(form, self.data, at)[0]
                                   for form, at in (('<I', 0x20), ('<H', 0x30), ('<H', 0x32)))
            headers = [struct.unpack_from('<10I', self.data, table + 40 * i) for i in range(count)]
            strings = headers[names][4]
        except (OSError, struct.error, IndexError) as error:
            raise InputError(f'{path}: {error}') from error
        self.sections = {}
        for header in headers:
            name = self.data[strings + header[0]:][:16].split(b'\0')[0].decode('latin-1')
            if name in SECTIONS:
                self.sections[name] = (header[3], header[5], header[4])
        if self.sections.keys() != SECTIONS or len(self.data) > MAX_IMAGE:
            raise InputError(f'{path}: not a program with .rodata, .data and .bss')

    def section(self, addr: int) -> str:
        for name, (start, size, _) in self.sections.items():
            if start <= addr < start + size:
                return name
        raise InputError(f'{self.path}: {addr:#x} lies in no data section')

    def offset(self, addr: int, size: int) -> int:
        """Where size bytes at addr lie in the file."""
        name = self.section(addr)
        start, length, offset = self.sections[name]
        if name == '.bss' or size < 0 or addr + size > start + length or offset + addr - start + size > len(self.data):
            raise InputError(f'{self.path}: no {size} bytes at {addr:#x}')
        return offset + addr - start

    def words(self, addr: int, count: int) -> tuple[int, ...]:
        return struct.unpack_from(f'<{count}I', self.data, self.offset(addr, 4 * count))

    def text_size(self, addr: int) -> int:
        """Bytes of the text at addr with its end mark."""
        start = self.offset(addr, 1)
        end = self.data.find(b'\0', start)
        if end < 0:
            raise InputError(f'{self.path}: the text at {addr:#x} has no end')
        return end + 1 - start


def quoted(value: bytes) -> str:
    return '"' + ''.join(chr(byte) if 32 <= byte < 127 and byte not in b'"\\' else f'\\{byte:03o}' for byte in value) + '"'


@dataclass
class Output:
    stock: Stock
    lines: list[str] = field(default_factory=list)
    declarations: list[str] = field(default_factory=list)
    source: dict[str, list[bytes]] = field(default_factory=dict)  # the texts of programs/texts by name, empty without that folder
    labels: dict[bytes, str] = field(default_factory=dict)

    def start(self, section: str, name: str, public: bool = True) -> None:
        self.lines += [f'\t.section {section}', '\t.balign 4', *([f'\t.global {name}'] if public else []), f'{name}:']

    def copy(self, addr: int, size: int) -> None:
        if size:
            self.lines.append(f'\t.incbin "{self.stock.path}", {self.stock.offset(addr, size)}, {size}')

    def picture(self, addr: int, name: str) -> None:
        """lv_img_dsc_t: header, size, pointer to the pixels."""
        _, size, pixels = self.stock.words(addr, 3)
        self.start('.rodata', f'{name}_map', public=False)
        self.copy(pixels, size)
        self.start(self.stock.section(addr), name)
        self.copy(addr, 8)
        self.lines.append(f'\t.word {name}_map')
        const = 'const ' if self.stock.section(addr) == '.rodata' else ''
        self.declarations.append(f'extern {const}lv_img_dsc_t {name};')

    def font(self, addr: int, name: str) -> None:
        """A font as LVGL's converter writes it: one run of arrays that ends with the lv_font_t; its pointers are named."""
        font = self.stock.words(addr, FONT // 4)
        dsc = font[5]
        bitmap, glyphs, cmaps, kern, scale = self.stock.words(dsc, 5)
        pointers = {addr: FONT_CALLS[0], addr + 4: FONT_CALLS[1], addr + 20: dsc,
                    dsc: bitmap, dsc + 4: glyphs, dsc + 8: cmaps, dsc + 20: f'{name}_cache'}
        count, by_class = scale >> 16 & 0x1FF, scale >> 29 & 1
        for at in range(cmaps, cmaps + CMAP * count, CMAP):
            pointers |= {at + 8: self.stock.words(at + 8, 1)[0], at + 12: self.stock.words(at + 12, 1)[0]}
        if kern:
            pointers[dsc + 12] = kern
            pointers |= {kern + 4 * i: self.stock.words(kern + 4 * i, 1)[0] for i in range(3 if by_class else 2)}
        self.lines += [f'\t.local {name}_cache', f'\t.comm {name}_cache, {CACHE}, 4']
        self.start('.rodata', f'{name}_arrays', public=False)
        at = bitmap
        for place, target in sorted(pointers.items()):
            if target == 0:
                continue
            if not bitmap <= place < addr + FONT or isinstance(target, int) and not bitmap <= target < addr + FONT:
                raise InputError(f'{self.stock.path}: the font at {addr:#x} is not one run of arrays')
            self.copy(at, place - at)
            if place == addr:
                self.lines += [f'\t.global {name}', f'{name}:']
            named = target if isinstance(target, str) else f'{name}_arrays + {target - bitmap}'
            self.lines.append(f'\t.word {named}')
            at = place + 4
        self.copy(at, addr + FONT - at)
        self.declarations.append(f'extern const lv_font_t {name};')

    def language_texts(self, addr: int, name: str) -> None:
        """One text in every language: a pointer for each."""
        self.pointers(name, self.source[name] if self.source else self.image_texts(addr))

    def long_texts(self, addr: int, name: str) -> None:
        """The same, always out of the image."""
        self.pointers(name, self.image_texts(addr))

    def image_texts(self, addr: int) -> list[bytes]:
        return [self.string(text) for text in self.stock.words(addr, LANGUAGES)]

    def pointers(self, name: str, texts: list[bytes]) -> None:
        """A pointer for each language. Equal texts are one, as in stock."""
        for text in texts:
            if text not in self.labels:
                self.labels[text] = f'stock_text_{len(self.labels)}'
                self.start('.rodata', self.labels[text], public=False)
                self.lines.append(f'\t.asciz {quoted(text)}')
        self.start('.data', name)
        self.lines += [f'\t.word {self.labels[text]}' for text in texts]
        self.declarations.append(f'extern const char *{name}[LANGUAGES];')

    def array(self, addr: int, name: str) -> None:
        """One text in every language as the initialiser of an array in the code."""
        texts = self.source[name] if self.source else self.image_texts(addr)
        self.declarations.append(f'#define {name} {{{", ".join(map(quoted, texts))}}}')

    def secret(self, addr: int, name: str) -> None:
        """A password or key in the code: the string itself, for the one build."""
        if not PLAIN.fullmatch(self.string(addr)):
            raise InputError(f'{self.stock.path}: no plain string at {addr:#x}')
        self.declarations.append(f'#define {name} {quoted(self.string(addr))}')

    def string(self, addr: int) -> bytes:
        size = self.stock.text_size(addr) - 1
        return self.stock.data[self.stock.offset(addr, size):][:size]


def read_table(path: Path) -> tuple[str, str, dict[str, list[tuple[str, int, str]]]]:
    """The program's path in the image, its sum, and the rows of each object."""
    try:
        lines = [line for line in path.read_text(encoding='ascii').split('\n') if line and not line.startswith('#')]
    except (OSError, UnicodeDecodeError) as error:
        raise InputError(f'{path}: {error}') from error
    stock = STOCK.fullmatch(lines[0]) if lines else None
    if stock is None:
        raise InputError(f'{path}: does not begin with a stock line')
    rows = []
    objects = {'stock_data': rows}
    for line in lines[1:]:
        if found := OBJECT.fullmatch(line):
            rows = objects.setdefault(found[1], [])
        elif found := ROW.fullmatch(line):
            rows.append((found[1], int(found[2], 16), found[3]))
        else:
            raise InputError(f'{path}: not a row: {line!r}')
    every = [row for rows in objects.values() for row in rows]
    if len({name for *_, name in every}) != len(every) or len({addr for _, addr, _ in every}) != len(every):
        raise InputError(f'{path}: a name or an address stands twice')
    return stock[1], stock[2], objects


def read_texts(path: Path, names: set[str]) -> dict[str, list[bytes]]:
    """Each named text in every language; none without the folder. The file holds exactly these names."""
    if not names or not path.parent.exists():
        return {}
    try:
        lines = path.read_text(encoding='utf-8').split('\n')
    except (OSError, UnicodeDecodeError) as error:
        raise InputError(f'{path}: {error}') from error
    _, *rows = [line.split('\t') for line in lines if line and not line.startswith('#')] or [[]]
    texts = {}
    for name, *languages in rows:
        if len(languages) != LANGUAGES or name in texts:
            raise InputError(f'{path}: {name} stands twice or not in {LANGUAGES} languages')
        texts[name] = [unescaped(path, name, text) for text in languages]
    if texts.keys() != names:
        raise InputError(f'{path}: these names are only here or only in the table: {", ".join(sorted(texts.keys() ^ names))}')
    return texts


def unescaped(path: Path, name: str, text: str) -> bytes:
    """A text as the program holds it."""
    value = ESCAPE.sub(lambda found: ESCAPED[found[1]] if found[1] else chr(int(found[2], 16)), text)
    if '\\' in ESCAPE.sub('', text) or '\0' in value:
        raise InputError(f'{path}: {name}: a backslash stands only in \\n, \\t, \\\\ and \\uXXXX, and never for the end mark')
    try:
        return value.encode()
    except UnicodeEncodeError as error:
        raise InputError(f'{path}: {name}: {error}') from error


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    rootfs, table, out = map(Path, argv)
    try:
        path, digest, objects = read_table(table)
        stock = Stock(rootfs.resolve() / path)
        if hashlib.sha256(stock.data).hexdigest() != digest:
            raise InputError(f'{stock.path}: another version than the table is for')
        every = [row for rows in objects.values() for row in rows]
        source = read_texts(table.resolve().parents[1] / 'texts' / f'{table.resolve().parent.name}.tsv', {name for kind, _, name in every if kind in ('texts', 'array')})
        out.mkdir(parents=True, exist_ok=True)
        declarations = []
        for part, rows in objects.items():
            output = Output(stock, declarations=declarations, source=source)
            write = {'picture': output.picture, 'font': output.font, 'texts': output.language_texts,
                     'long_texts': output.long_texts, 'array': output.array, 'secret': output.secret}
            for kind, addr, name in rows:
                write[kind](addr, name)
            (out / f'{part}.S').write_text('\n'.join(output.lines) + '\n', encoding='utf-8')
        kinds = {kind for kind, *_ in every}
        (out / 'stock_data.h').write_text('\n'.join([
            "/* Texts, and pieces of the user's own stock image, made by tests/display_server/stock_data.py for one build: never commit it. */",
            '#ifndef STOCK_DATA_H', '#define STOCK_DATA_H', '',
            *(['#include "lvgl/lvgl.h"', ''] if kinds & {'picture', 'font'} else []),
            *([f'#define LANGUAGES {LANGUAGES}', ''] if kinds - {'secret'} else []),
            *declarations, '', '#endif', '']), encoding='ascii')
    except (InputError, OSError, struct.error) as error:
        print(f'stock_data: {error}', file=sys.stderr)
        return 2
    print(f'{len(every)} pieces of {path} in {out}, {len(source)} of them from programs/texts')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
