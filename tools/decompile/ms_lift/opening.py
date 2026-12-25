"""The opening of a draft when its notes have no head.c: what the file is, its includes, its variables with stock's values."""
import re

import ctypes_db as C
import paths

SYSTEM = {
    'dirent.h': r'opendir|readdir|closedir', 'errno.h': r'__errno_location', 'fcntl.h': r'open|fcntl',
    'math.h': r'fabsf?|sqrtf?|powf?|sinf?|cosf?|roundf?|floorf?|ceilf?', 'pthread.h': r'pthread_\w+',
    'stdio.h': r'\w*printf|f(?:open|close|gets|puts|read|write|seek|tell|flush|eof)|popen|pclose|sscanf|rename|remove|perror',
    'stdlib.h': r'malloc|calloc|realloc|free|ato[ilf]|strto\w+|system|exit|s?rand|abs|getenv|qsort',
    'string.h': r'mem(?:set|cpy|cmp|move)|str(?!to)\w+', 'sys/msg.h': r'msg(?:get|snd|rcv|ctl)', 'sys/stat.h': r'stat|mkdir', 'sys/time.h': r'gettimeofday',
    'time.h': r'time|localtime(?:_r)?|gmtime(?:_r)?|mktime|strftime|clock_gettime', 'unistd.h': r'u?sleep|access|unlink|close|read|write|sync|rmdir|getpid'}
DECLARES = re.compile(r'#define (\w+)|^\} (\w+);|^\w[\w *]*?(\w+)\([^;{}()]*(?:\([^()]*\)[^;{}()]*)*\);|^extern [^;(]*?(\w+)(?:\[\w*\])*;|^typedef [^;{}]*?(\w+)(?:\[\w*\])*;', re.M)


def value(lift, a, t):
    """What stock's image holds at a, as C."""
    section = next(s for s in lift.SECS if s[1] == 1 and s[2] & 2 and s[3] <= a < s[3] + s[5])
    raw = lift.RAW[section[4] + a - section[3]:][:t.size]
    if t.kind == 'arr' and t.to.size == 1 and t.to.kind == 'int':
        text = raw.rstrip(b'\0')
        if raw.endswith(b'\0') and (text.isascii() and text.decode().isprintable()):
            return lift.cquote(text.decode())
    if t.kind == 'arr':
        return '{' + ', '.join(value(lift, a + n * t.to.size, t.to) for n in range(t.count)) + '}'
    if t.kind == 'struct':
        return '{' + ', '.join(value(lift, a + offset, field) for offset, _, field in t.fields) + '}'
    if t.kind == 'float':
        return repr(lift.struct.unpack('<f' if t.size == 4 else '<d', raw)[0]) + 'f' * (t.size == 4)
    number = int.from_bytes(raw, 'little', signed=t.signed)
    if t.kind != 'ptr':
        return str(number)
    if number == 0:
        return 'NULL'
    text = lift.cstring(number)
    return lift.cquote(text) if text is not None else lift.SYM.names.get(number, f'(void *){number:#x}')


def variables(lift, notes, header):
    """The file's own variables: those its header gives to others, then the notes'."""
    out = []
    parsed = [(int(a, 16), *lift.TY.parse(text), '') for text, a in re.findall(r'^extern ([^;()]+);\s*/\* (0x[0-9a-f]+)', header, re.M)]
    for note in sorted(notes.glob('*.txt')):
        parsed += [(int(a, 16), *lift.TY.parse(text), 'static ') for a, text in re.findall(r'^g (0x[0-9a-f]+) (.*?)(?: *//.*)?$', note.read_text(), re.M)]
    initialised = next(s for s in lift.SECS if lift.secname(s) == '.data')
    for a, name, t, static in parsed:
        given = f' = {value(lift, a, t)}' if initialised[3] <= a < initialised[3] + initialised[5] else ''
        out.append(f'{static}{t.decl(name)}{given};')
    return '\n'.join(out)


def write(lift, notes, out, lo, hi, body):
    own = paths.INCLUDE / f'{out.stem}.h'
    header = own.read_text() if own.exists() else ''
    declared = variables(lift, notes, header)
    used = set(re.findall(r'\b[A-Za-z_]\w*', re.sub(r'"(?:[^"\\]|\\.)*"', '', declared + body)))
    ours = []
    for path, _, text in paths.headers():
        if path != own and paths.LVGL not in path.parents and used & {n for m in DECLARES.finditer(text) for n in m.groups() if n}:
            ours.append(path.name)
    if 'DisplayServer.pb-c.h' in ours and 'MasterServer.pb-c.h' in ours: ours.remove('MasterServer.pb-c.h')    # each has a ManagerTest
    if used & {g[1] for g in lift.SYM.globs if re.match(r'ui_img_|ui_font_|text[A-Z]', g[1])} | set(lift.SYM.secrets.values()):
        ours.append('stock_data.h')
    called = set(re.findall(r'\b(\w+)\(', body))
    system = [h for h, names in SYSTEM.items() if any(re.fullmatch(names, c) for c in called)]
    if any(word.startswith('json_') for word in used):
        system.append('json-c/json.h')
    hollow = [name for name in lift.HOLLOW if (mine := re.search(rf'^[^\n;]*\b{name}\([^;{{]*\)\n\{{\n(.*?)^\}}', body, re.M | re.S)) and not mine[1].rstrip().endswith('RETURN_NOTHING;')]
    purpose = re.match(r'/\* ([^:]*):', header)
    stock = out.resolve().relative_to(paths.ROOT / 'programs' / paths.FOLDER) if out.resolve().is_relative_to(paths.ROOT) else out.name
    return '\n'.join([
        f'/* {purpose[1] if purpose else out.stem}.', f' * {paths.PROGRAM} 1.1.8.0\'s {stock} ({lo:#x}-{hi:#x}), 1:1 reference. GPLv3. */',
        *([f'#include "{own.name}"', ''] if header else []), *(f'#include <{h}>' for h in system), '',
        *(f'#include "{h}"' for h in sorted(ours, key=str.lower)), '',
        *(['/* Stock has functions with a result that end without one. */', '#pragma GCC diagnostic ignored "-Wreturn-type"', ''] if hollow else []),
        '@STRUCTS@', declared, ''])
