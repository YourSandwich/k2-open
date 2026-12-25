"""The words of LVGL and of the program's own headers for the lifter: the names of enum values by the type of a value."""
import re

import paths

ENUM = re.compile(r'enum\s*\w*\s*\{([^{}]*)\}\s*(\w*)\s*;(?:\s*typedef\s+\w+\s+(\w+)\s*;)?')
NUMBER = re.compile(r'^#define (\w+)\s+\(?((?:0x[0-9a-fA-F]+|\d+)(?:\s*<<\s*\d+)?)\)?\s*$', re.M)
SIZE_CONTENT = 0x200007D1    # LV_SIZE_CONTENT with LV_USE_LARGE_COORD


def enums():
    """type -> {value: name}; the first name of a value counts."""
    out, values = {}, {}
    for header, addressed, text in paths.headers():
        if paths.LVGL not in header.parents and not addressed:
            continue
        text = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', text, flags=re.S)
        values |= {name: eval(number, {'__builtins__': {}}) for name, number in NUMBER.findall(text)}
        text = re.sub(r'^\s*#[^\n]*', ' ', text, flags=re.M)
        for body, name, later in ENUM.findall(text):
            following, names = 0, {}
            for item in filter(None, map(str.strip, body.split(','))):
                word, _, value = map(str.strip, item.partition('='))
                try:
                    following = eval(re.sub(r'\b(0x[0-9a-fA-F]+|\d+)[UL]+\b', r'\1', value), {'__builtins__': {}}, values) if value else following
                except (NameError, SyntaxError, TypeError):
                    break    # an enum built by a macro
                values[word] = following
                names.setdefault(following, word)
                following += 1
            if names and (name or later):
                out[name or later] = names
    return out


WORDS = {'img': 'image', 'btn': 'button', 'obj': 'panel', 'btnmatrix': 'buttons', 'textarea': 'input', 'imgbtn': 'button'}


def local_name(function):
    """A name for the variable that keeps what one of LVGL's functions returns, or None."""
    if m := re.fullmatch(r'lv_(\w+)_create', function):
        word = WORDS.get(m[1], m[1])
    elif m := re.fullmatch(r'lv_(?:\w+?_)?get_(\w+)', function):
        word = m[1]
    else:
        return None
    first, *more = word.split('_')
    return first + ''.join(w.capitalize() for w in more)


def shape(ins, a, end):
    """A function's instructions, with jumps counted from its start."""
    out = []
    for x in range(a, end, 4):
        op, arg = ins.get(x, ('', ''))
        out.append((op, f'{int(arg, 16) - a:+x}' if op != 'bl' and op[:1] == 'b' and re.fullmatch('[0-9a-f]+', arg) else arg))
    while out and out[-1][0].startswith('andeq'):    # the zero word that fills an object up to 8 bytes
        out.pop()
    return tuple(out)


def name_inline(symbols, starts, end):
    """Every object holds its own copy of the inline functions it uses: name those that equal a copy with a name."""
    text = '\n'.join(text for header, _, text in paths.headers() if paths.LVGL in header.parents)
    inline = set(re.findall(r'static inline [^;{}()]*?\b(\w+)\(', text))
    known = {}
    for a in starts:
        if symbols.names.get(a) in inline:
            known.setdefault(shape(symbols.ins, a, end(a)), set()).add(symbols.names[a])
    for a in starts:
        names = known.get(shape(symbols.ins, a, end(a)), ()) if a not in symbols.names else ()
        if len(names) == 1:
            symbols.names[a], = names


ENUMS = enums() if paths.PROGRAM == 'display-server' else {}


def flags(names, value):
    """The names of a value's bits, joined; None if a bit has none."""
    bits = [names.get(1 << n) for n in range(32) if value >> n & 1]
    return ' | '.join(bits) if bits and None not in bits else None


def word(kind, value):
    """LVGL's word for a constant handed to a parameter of this type, or None."""
    if kind == 'lv_style_selector_t':
        part, state = ENUMS['lv_part_t'].get(value & 0xFF0000), value & 0xFFFF
        state = ENUMS['lv_state_t'].get(state) or flags(ENUMS['lv_state_t'], state)
        return part and state and f'{part} | {state}'
    if kind == 'lv_coord_t':
        return 'LV_SIZE_CONTENT' if value == SIZE_CONTENT else None
    names = ENUMS.get(kind)
    return names and (names.get(value) or flags(names, value))
