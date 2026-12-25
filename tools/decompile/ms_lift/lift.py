"""Turn ARM code that gcc -O0 made for a stock program into C: names, types, ifs, loops, switches, early returns.

gcc keeps every variable in its stack slot at -O0, so one walk over a function with a symbolic value per register gives
its statements back in stock's order. draft.py is the command; the notes it reads are described in README.md.
"""
import bisect
import re
import struct

import ctypes_db as C
import decls
import lvgl
import paths
import pic
import protobuf
import symbols

RAW = paths.STOCK.read_bytes()
SECS = []
shoff, = struct.unpack_from('<I', RAW, 0x20)
shentsize, shnum, shstrndx = struct.unpack_from('<HHH', RAW, 0x2e)
for i in range(shnum):
    SECS.append(struct.unpack_from('<IIIIIIIIII', RAW, shoff + i * shentsize))
SHSTR = SECS[shstrndx][4]
def secname(s):
    o = SHSTR + s[0]; return RAW[o:RAW.index(0, o)].decode()
RODATA = next(s for s in SECS if secname(s) == '.rodata')
LOADED = min(s[3] for s in SECS if s[2] & 2), max(s[3] + s[5] for s in SECS if s[2] & 2)    # the program's addresses
def word(va):
    for s in SECS:
        if s[1] == 1 and s[2] & 2 and s[3] <= va < s[3] + s[5]:
            return struct.unpack_from('<I', RAW, s[4] + va - s[3])[0]
    raise ValueError(hex(va))
def dword(va): return struct.pack('<II', word(va), word(va + 4))
def cstring(va):
    if RODATA[3] <= va < RODATA[3] + RODATA[5]:
        o = RODATA[4] + va - RODATA[3]
        try: s = RAW[o:RAW.index(0, o)].decode('utf-8')
        except UnicodeDecodeError: return None
        return s
    return None
def cquote(s):
    for at, name in SYM.secrets.items():  # a password of stock never gets into a draft: C joins the pieces again
        if (value := cstring(at)) and value in s:
            return ' '.join(part for piece in s.split(value) for part in (cquote(piece) if piece else '', name) if part).removesuffix(f' {name}')
    out = ''
    for ch in s:
        out += {'\n': '\\n', '\t': '\\t', '\r': '\\r', '"': '\\"', '\\': '\\\\'}.get(ch) or (ch if ch >= ' ' else f'\\{ord(ch):03o}')
    return f'"{out}"'

INS = symbols.listing()
IMPORTS = pic.imports(RAW, SECS) if paths.CAMERA else {}
if IMPORTS:
    INS = pic.absolute(INS, word, *next((s[3], s[5]) for s in SECS if secname(s) == '.got'), IMPORTS)


def is_prologue(a):
    """'push {..fp..}; add fp, sp', a leaf's 'str fp, [sp, #-4]!', or room for r0-r3 before the push: how each -O0 function begins."""
    op, arg = INS[a]
    if op == 'str' and arg == 'fp, [sp, #-4]!': return True
    if op == 'sub' and arg.startswith('sp, sp, #'):
        after = INS.get(a + 4, ('', ''))
        return after[0] == 'push' and 'fp' in after[1]
    before = INS.get(a - 4, ('', ''))
    return op == 'push' and 'fp' in arg and INS.get(a + 4, ('', ''))[0] == 'add' and INS[a + 4][1].startswith('fp, sp') \
        and not (before[0] == 'sub' and before[1].startswith('sp'))


SYM = symbols.Symbols(INS)
SYM.names = IMPORTS | SYM.names
TY = SYM.types
STARTS = sorted({a for a in INS if is_prologue(a)} | {a for a in SYM.called | set(symbols.TABLE_NAMES) if a in INS})


def fend(a):
    i = bisect.bisect_right(STARTS, a); return STARTS[i] if i < len(STARTS) else a + 0x1000
if paths.PROGRAM == 'display-server':
    lvgl.name_inline(SYM, STARTS, fend)
INV = {'==': '!=', '!=': '==', '<': '>=', '>=': '<', '>': '<=', '<=': '>'}
CC = {'eq': ('==', 0), 'ne': ('!=', 0), 'lt': ('<', 0), 'ge': ('>=', 0), 'gt': ('>', 0), 'le': ('<=', 0),
      'cc': ('<', 1), 'cs': ('>=', 1), 'hi': ('>', 1), 'ls': ('<=', 1), 'mi': ('<', 0), 'pl': ('>=', 0)}
FCC = {'eq': '==', 'ne': '!=', 'mi': '<', 'pl': '!<', 'ls': '<=', 'hi': '!<=', 'gt': '>', 'le': '!>', 'ge': '>=', 'lt': '!>='}
REGN = {'fp': 11, 'ip': 12, 'sp': 13, 'lr': 14, 'pc': 15, 'sl': 10}

def c(v): return ('c', v & 0xffffffff)
def sgn(v): return v - (1 << 32) if v & 0x80000000 else v
def add(a, b):
    if a[0] == 'c' and b[0] == 'c': return c(a[1] + b[1])
    for x, y in ((a, b), (b, a)):
        if x[0] in ('fp', 'sp') and y[0] == 'c': return (x[0], sgn((x[1] + y[1]) & 0xffffffff))
    if b[0] == 'c' and b[1] == 0: return a
    if b[0] == 'c' and a[0] == 'b' and a[1] == '+' and a[3][0] == 'c':
        return ('b', '+', a[2], c(a[3][1] + b[1]))
    if a[0] == 'mul' and b[0] != 'mul' and a[1] == b: return ('mul', b, a[2] + 1)
    if b[0] == 'mul' and a[0] != 'mul' and b[1] == a: return ('mul', a, b[2] + 1)
    if a[0] == 'mul' and b[0] == 'mul' and a[1] == b[1]: return ('mul', a[1], a[2] + b[2])
    if a == b and a[0] not in ('c', 'fp'): return ('mul', a, 2)
    return ('b', '+', a, b)
def mul(a, n):
    if a[0] == 'c': return c(a[1] * n)
    if a[0] == 'mul': return ('mul', a[1], a[2] * n)
    return ('mul', a, n)
def sub(a, b):
    if b[0] == 'c' and a[0] in ('fp', 'sp', 'c'): return add(a, c(-b[1]))
    if a[0] == 'mul' and a[1] == b: return ('mul', b, a[2] - 1)
    if a[0] == 'mul' and b[0] == 'mul' and a[1] == b[1]: return ('mul', a[1], a[2] - b[2])
    # signed division by a constant: (hi(x*M) >> s) - (x >> 31)
    if b[0] == 'b' and b[1] == '>>' and b[3] == c(31):
        x = b[2]; s = 0; h = a
        if h[0] == 'b' and h[1] == '>>' and h[3][0] == 'c': s = h[3][1]; h = h[2]
        if h[0] == 'b' and h[1] == '+' and h[2][0] == 'hi' and h[2][1] == x and h[3] == x: h = h[2]
        elif h[0] == 'b' and h[1] == '+' and h[3][0] == 'hi' and h[3][1] == x and h[2] == x: h = h[3]
        if h[0] == 'hi' and h[1] == x:
            return ('b', '/', x, c(round(2 ** (32 + s) / (h[2] & 0xffffffff))))
    if b[0] == 'mul' and b[1][0] == 'b' and b[1][1] == '/' and b[1][2] == a and b[1][3] == c(b[2]):
        return ('b', '%', a, c(b[2]))
    return ('b', '-', a, b)

PB = protobuf.descriptors(RAW, SECS, secname)


ENUMS = {('fseek', 2): {0: 'SEEK_SET', 2: 'SEEK_END'}, ('access', 1): {0: 'F_OK'}, ('SystemCmdJsonGet', 2): dict(enumerate(['json_type_null', 'json_type_boolean', 'json_type_double', 'json_type_int', 'json_type_object', 'json_type_array', 'json_type_string'])),
         ('ControllerSyncRecv', 2): {2048: 'IPC_NOWAIT'}}
ORIGIN = {11: 'WIFI', 12: 'AUDIO', 14: 'BURN', 15: 'APP', 16: 'UPGRADE', 17: 'WEB', 18: 'DISPLAY', 19: 'APPOINTMENT', 20: 'CONTROLLER', 21: 'SYSTRANSFER', 22: 'STATE',
          51: 'WIFI_SERVER', 56: 'DISPLAY_SERVER', 57: 'APP_SERVER', 58: 'WEB_SERVER'}
VAGUE = {'text', 'value', 'arg', 'obj', 'unused', 'data', 'a', 'b', 'e', 'parent', 's', 'n', 'x', 'y', 'src', 'dest', 'str', 'ptr', 'size', 'nptr', 'which', 'on', 'item', 'message', 'json', 'list', 'index', 'width', 'height'}
RESERVED = {'int', 'long', 'double', 'default', 'switch', 'char', 'short', 'float', 'register', 'static', 'auto', 'const', 'else', 'for', 'if', 'while', 'do', 'case', 'time', 'remove', 'system', 'language', 'error', 'printf'}
def logged(form):
    """For each value a log line prints the name it has there: 'file id = %d' -> fileId."""
    out, at = [], 0
    for m in re.finditer(r'%[-+ #0]*(?:\d+)?(?:\.\d+)?(?:hh|h|ll|l|z)?([a-zA-Z%])', form):
        before, at = form[at:m.start()], m.end()
        if m[1] == '%': continue
        said = re.search(r'([A-Za-z_][\w.\->\[\]]*(?: [A-Za-z_]\w*)?) *[:=]+ *$', before)
        words = [w for w in re.split(r'[^A-Za-z0-9]+', re.sub(r'.*(?:->|\.)', '', said[1])) if w] if said else []
        name = words[0][0].lower() + words[0][1:] + ''.join(w[0].upper() + w[1:] for w in words[1:]) if words else ''
        out.append(name if re.fullmatch(r'[a-z][A-Za-z0-9]{1,19}', name) and name not in VAGUE | RESERVED and name not in SYM.names.values() else None)
    return out
LARGE = {}
def large():
    """size -> (structure, a name) of the large ones: a buffer of that very size is one."""
    if not LARGE:
        for name, t in TY.named.items():
            if t.kind == 'struct' and t.size > 1024 and t.size % 1024 and ' ' not in name: LARGE[t.size] = None if LARGE.get(t.size, (t,)) is None or LARGE.get(t.size, (t,))[0] is not t else (t, name[0].lower() + name[1:])
        for size in [k for k, v in LARGE.items() if v is None]: del LARGE[size]
    return LARGE
CRLOG = re.compile(r'''if \(GetLogLevel\(\) <= \d\) \{\n *CrLogLock\(\);\n *(?:__builtin_memset\((\w+), 0, (?:2048|sizeof\(\1\))\)|bzero\((\w+), sizeof\(\2\)\));
 *snprintf\(\w+, (?:2048|sizeof\(\w+\)), "\[%s\]-\[%s\]\(%d\) ((?:[^"\\]|\\.)*)\\n", "([A-Z]+)", "[\w.]+", (\d+)(.*)\);
 *CrLogWrite\(\d, \w+, strlen\(\w+\)\);\n *CrLogUnLock\(\);\n *\}''')
def post(lines, recounted=()):
    t = '\n'.join(lines) + '\n'
    t = CRLOG.sub(r'LOG(\4, \5, "\3"\6);', t)
    t = re.sub(r'memset\(&(\w+), 0, 8208\);\n *\1\.mtype = 1;\n *\1\.origin = (\d+);\n *\1\.cmd = (\d+);\n *\1\.len = ([\w>.-]+);\n *memcpy\(\1\.data, ([^,]+), \4 >= 8192 \? 8192 : \4\);',
               lambda m: f'MSG_FRAME_FILL({m[1]}, MSG_ORIGIN_{ORIGIN.get(int(m[2]), m[2])}, {m[3]}, {m[5]}, {m[4]});', t)
    t = re.sub(r'memset\(&(\w+), 0, 8208\);\n *\1\.mtype = 1;\n *\1\.origin = (\d+);\n *\1\.cmd = (\d+);\n *\1\.len = (\d+);\n *memcpy\(\1\.data, (\w+), \4\);',
               lambda m: f'MSG_FRAME_FILL({m[1]}, MSG_ORIGIN_{ORIGIN.get(int(m[2]), m[2])}, {m[3]}, {m[5]}, {m[4]});', t)
    t = re.sub(r'memset\(&(\w+), 0, 8208\);\n *\1\.mtype = 1;\n *\1\.origin = (\d+);\n *\1\.cmd = (\d+);\n *\1\.len = 0;',
               lambda m: f'MSG_FRAME_FILL_EMPTY({m[1]}, MSG_ORIGIN_{ORIGIN.get(int(m[2]), m[2])}, {m[3]});', t)
    t = re.sub(r'memcpy\(RET, (\w+), sizeof\(\1\)\);|memcpy\(RET, &(\w+), \d+\);', lambda m: f'return {m[1] or m[2]};', t)
    t = re.sub(r'(?m)^ *(\S+)(\+\+|--);\n([^\n]*)OLD\(\1\)', r'\3\1\2', t)
    t = re.sub(r'if \(main(\w+)Handle != NULL\) \{\n *main\1Handle->send\(&(\w+), (\w+)\);\n *\}', lambda m: f'MSG_SEND(MSG_ORIGIN_{m[1].upper()}, {m[2]}, {m[3]});', t)
    t = re.sub(r'if \(main(\w+)Handle == NULL\) \{\n *goto L\w+;\n *\}\n *main\1Handle->send\(&(\w+), (\w+)\);', lambda m: f'MSG_SEND(MSG_ORIGIN_{m[1].upper()}, {m[2]}, {m[3]});', t)
    t = re.sub(r'switch \(([^\n]*)\) \{\n *case 11:\n *MSG_SEND\(MSG_ORIGIN_WIFI, (\w+), (\w+)\);(?:\n *(?:break;|case \d+:|MSG_SEND\(MSG_ORIGIN_\w+, \2, \3\);))+\n *default:\n *logcImpl\(2, ("[^"]*"), "Unable to find the source of the message! origin = \[%d\]", [^\n]*\);\n *break;\n *\}',
               r'MSG_REPLY(\1, \2, \3, \4);', t)
    t = re.sub(r'while \(appFuncBusy\) \{\n *(reply\d*) = AppFuncModuleSyncRecv\(\);\n *if \(\1\.mtype != 0\) \{\n *break;\n *\}\n *usleep\((\d+)\);\n *\}', r'APP_FUNC_WAIT_REPLY(\2);', t)
    t = re.sub(r'AppFuncModuleGcodeScript\(([^\n]*)\);\n *APP_FUNC_WAIT_REPLY\((\d+)\);', r'AppFuncModuleGcodeScript(\1);\n@@APP_FUNC_WAIT_REPLY(\2);', t)
    t = re.sub(r'(?m)^( *)(.*)\n@@', lambda m: f'{m[1]}{m[2]}\n{m[1]}', t)
    for name, size in re.findall(r'(?m)^ *char (\w+)\[(\D[^\n]*)\];$', t):    # a run-time array: its size is computed once
        t = re.sub(rf'memset\({name}, 0, (?!sizeof)[^\n]*\);', f'memset({name}, 0, sizeof({name}));', t) if name not in recounted else t
    return t.rstrip('\n').split('\n')

def read_at_once(lines):
    """One field of a result, read in the next statement and nowhere else, is read from the call: its copy lies above the variables."""
    t = '\n'.join(lines)
    for name in re.findall(r'(?m)^ *\w+ (\w+);$', t):
        if len(re.findall(rf'\b{name}\b', t)) == 3:
            t = re.sub(rf'(?s)\n *\w+ {name};(\n.*?)\n *{name} = (\w+\(\));\n([^;]*?)\b{name}\.(\w)', r'\1\n\3\2.\4', t)
    return t.split('\n')

HOLLOW = set()    # functions with a result type that end without one


# x * 1000 of 64 bits: ((x * 32 - x) * 4 + x) * 8; and an int made 64 bits wide by way of NEON
THOUSAND = re.compile(r'lsl r3, r3, #5;orr r3, r3, r2, lsr #27;lsl r2, r2, #5;subs r2, r2, (r\d);sbc r3, r3, (r\d);adds (r\d), r2, r2;adc (r\d), r3, r3;'
                      r'(?:adds r2, \3, \3;adc r3, \4, \4|vmov (d\d+), \3, \4;vadd.i64 \5, \5, \5;vmov r2, r3, \5);'
                      r'adds r2, r2, \1;adc r3, r3, \2;lsl r3, r3, #3;orr r3, r3, r2, lsr #29;lsl r2, r2, #3;')
WIDENED = re.compile(r'vdup.32 (d\d+), (r\d);vshr.s64 \1, \1, #32;vmov (r\d), (r\d), \1;')

class Last(list):
    """The labels of a switch's last arm that ends without a 'break;'."""

class Lift:
    def __init__(self, start, ann=None):
        self.start, self.end = start, fend(start)
        self.ann = ann or SYM.funcs.get(start)
        self.hints = self.ann.hints if self.ann else {}
        self.gotos = self.ann.gotos if self.ann else set()
        self.locals = {}     # start offset (negative) -> (name, T)
        self.order = []
        if self.ann:
            for off, name, t in self.ann.locals:
                self.locals[off] = (name, t); self.order.append(off)
        self.calls, self.pending, self.out = {}, [], []
        self.auto = {}
        self.stamps = C.LL
        self.labels = set()
        self.warn = []
        self.decode()

    # ---- decode
    def decode(self):
        a, data = self.start, set()
        code = []
        tables = {}
        addrs = list(range(self.start, self.end, 4))
        for a in addrs:
            op, arg = INS.get(a, ('?', ''))
            if a in data: continue
            m = re.search(r'\[pc, #(-?\d+)\]', arg)
            if m and (op.startswith('vldr') or op.startswith('ldr')):
                t = a + 8 + int(m[1]); n = 8 if op == 'ldrd' or arg.startswith('d') or op.startswith('ldrd') else 4
                data.update(range(t, t + n, 4))
            if op == 'ldrls' and arg.startswith('pc'):
                n = self.cmpconst + 1
                tables[a] = [pic.jump(INS, word, a + 8 + 4 * i) for i in range(n)]
                data.update(range(a + 8, a + 8 + 4 * n, 4))
            if op == 'cmp' and '#' in arg: self.cmpconst = int(arg.split('#')[1], 0)
        # pc-relative data can lie before a later load: second pass over every instruction not known as data
        for a in addrs:
            if a in data: continue
            op, arg = INS.get(a, ('?', ''))
            m = re.search(r'\[pc, #(-?\d+)\]', arg)
            if m and (op.startswith('vldr') or op.startswith('ldr')):
                t = a + 8 + int(m[1]); n = 8 if arg.startswith('d') else 4
                data.update(range(t, t + n, 4))
        for a in addrs:
            if a not in data: code.append((a,) + INS.get(a, ('?', '')))
        self.tables = tables
        self.code = code
        self.idx = {a: i for i, (a, _, _) in enumerate(code)}
        # epilogue: last pop {..pc} or bx lr
        ends = [i for i, (_, op, arg) in enumerate(code) if (op == 'pop' and 'pc' in arg) or (op == 'bx') or (op.startswith('ldm') and 'pc' in arg)]
        e = max(ends) if ends else len(code) - 1
        self.code = code = code[:e + 1] + ([] if ends else [(self.end, 'bx', 'lr')])
        j = len(code) - 1
        while j > 0 and (code[j][1] in ('pop', 'bx', 'vpop') or (code[j][1] in ('sub', 'add') and code[j][2].startswith('sp'))): j -= 1
        self.epi = j + 1
        self.retkind = None
        if code[j][1] == 'mov' and code[j][2] == 'r0, r3': self.retkind = 'int'; self.epi = j
        elif code[j][1] == 'mov' and code[j][2] == 'r1, r3' : self.retkind = 'll'; self.epi = j - 1
        elif code[j][1] == 'vmov.f32' and code[j][2].startswith('s0'): self.retkind = 'float'; self.epi = j
        elif code[j][1] == 'vmov.f32' and re.match(r's[1-3],', code[j][2]) and code[j - 1][1] == 'vmov.f32': self.retkind = 'float'; self.epi = j
        elif code[j][1] == 'vmov.f64' and code[j][2].startswith('d0'): self.retkind = 'double'; self.epi = j
        elif code[j][1] == 'ldr' and code[j][2].startswith('r0'): self.retkind = 'struct'; self.epi = j
        elif code[j][1] == 'mov' and code[j][2].startswith('r0, r'): self.retkind = 'int'; self.epi = j
        self.hfa = None
        if self.retkind == 'float' and code[self.epi - 1][1] == 'vmov.f32' and code[self.epi - 1][2].startswith('s'):
            q = self.epi
            while code[q - 1][1] in ('vmov.f32', 'vmov') and re.match(r's\d', code[q - 1][2]): q -= 1
            while code[q - 1][1] == 'ldr' and re.match(r'r[0-3], \[fp', code[q - 1][2]): q -= 1
            m = re.search(r'\[fp, #(-\d+)\]', code[q][2])
            if m: self.retkind, self.epi, self.hfa = 'hfa', q, int(m[1])
        if code[self.epi - 1][1] == 'mov' and code[self.epi - 1][2].startswith('sp, r'): self.epi -= 1
        for i, (a, op, arg) in enumerate(code[:self.epi]):    # where the epilogue is one pop, a jump to it is that pop itself
            if op.startswith('pop') and 'pc' in arg: code[i] = (a, 'b' + op[3:], f'{code[self.epi][0]:x}')
        self.hollow = False
        self.landed = set()    # where a 'break' landed on a nop: what stands before it is part of the loop
        self.restore_order()
        code = self.code
        writes = re.compile(r'r3\b(?!, \[fp)')
        if self.retkind == 'int' and code[self.epi - 1][1] == 'nop' and not any(op == 'b' and arg == f'{code[self.epi][0]:x}' and i and code[i - 1][1] not in ('bl', 'nop', 'b') and writes.match(code[i - 1][2]) for i, (_, op, arg) in enumerate(code)):
            self.retkind, self.hollow = None, True    # its result is what r3 happens to hold: 'return;' or no return at all
        n = self.epi - 1    # a jump to the very next place, where all branches meet: the last branch had a condition that is always true
        self.always = self.retkind is None and n > 2 and code[n][1] == 'nop' and code[n - 1][1:] == ('b', f'{code[n][0]:x}') and code[n - 2][1] != 'nop'
        if self.always: code[n - 1:n] = []; self.epi -= 1; self.idx = {a: i for i, (a, _, _) in enumerate(code)}
        self.guards()
        code = self.code
        # drop branches to the next instruction (jumps over pools)
        pools = set()
        for i, (a, op, arg) in enumerate(code):
            if op == 'b' and self.idx.get(int(arg, 16)) == i + 1: code[i] = (a, 'nop', ''); pools.add(a)
        self.target, self.returns, self.pools = {}, set(), pools
        raw = {}
        for i, (a, op, arg) in enumerate(code):
            if re.fullmatch(r'b(eq|ne|lt|ge|gt|le|cc|cs|hi|ls|mi|pl)?', op):
                t = int(arg, 16)
                if self.start <= t < self.end:
                    while t not in self.idx: t += 4
                    t = self.idx[t]
                    # with a nop before the epilogue the ends of ifs go there; what goes past it is a 'return;'
                    raw[i] = t
                    if t == self.epi and self.retkind is None and code[t - 1][1] == 'nop': self.returns.add(i)
                    while t < self.epi and code[t][1] == 'nop': t += 1
                    self.target[i] = t

        self.raw, self.sources = raw, None    # sources: who jumps there, see goto_behind_if()
        # a jump past the nop at the end of an if is a goto to the label behind it
        ends = {t for t in raw.values() if code[t][1] == 'nop'}
        self.hops = {i for i, t in raw.items() if i < t < self.epi and t - 1 in ends
                     and raw.get(i - 1, i) >= i}    # behind a loop's last branch it is the loop's own end
        # 'nop; b X' that nothing falls into: where gcc collects the jumps out of a block
        self.relays = {i for i in raw if code[i][1] == 'b' and code[i - 1][1] == 'nop' and code[i - 2][1] == 'b'}
        self.hops -= self.relays
        self.broke = set()
        # nops nothing jumps to: before a target of jumps back a label stood there ('retry:'), before a target of jumps on a last 'goto end;'
        self.retry, self.ending = set(), set()
        for n in range(1, self.epi - 1):
            if code[n][1] != 'nop': continue
            to = [q for q, t in raw.items() if t == n + 1]
            if n in raw.values():    # the ends of ifs in front of the label
                if to and min(to) > n and all(code[q][1] == 'b' for q in to) and not any(code[p][1] == 'blx' for q, t in raw.items() if t == n for p in range(q, n)): self.retry.add(n + 1)
                continue
            before = n - 1 - (code[n - 1][0] in pools)
            if code[before][1] in ('b', 'blx', 'nop') and before == n - 1: continue
            if (before < n - 1 or code[before][1][0] == 'b' and code[before][1] != 'bl') and any(q > n for q in to): self.retry.add(n + 1)
            elif len([q for q in to if q < n and code[q][1] == 'b']) > 1: self.ending.add(n)

    def guards(self):
        """if (!a) return; if (!b) return; char text[80]; ...: before such a buffer gcc collects the returns behind the function's
        end, 'b end; nop; b end; nop'. Send their jumps straight to the end again and remember which belong together."""
        self.stub, self.leaves_by_goto, self.says_return, code, epi = {}, False, False, self.code, self.epi
        if self.retkind is not None or code[epi - 1][1] != 'nop': return
        end = f'{code[epi][0]:x}' if epi < len(code) else ''
        jumps = {}
        for i, (_, op, arg) in enumerate(code):
            if op[:1] == 'b' and op != 'bl' and re.fullmatch('[0-9a-f]+', arg): jumps.setdefault(arg, []).append(i)
        last, before = f'{code[epi - 1][0]:x}', f'{code[epi - 2][0]:x}'
        if epi > 5 and code[epi - 2][1] == 'nop' and code[epi - 3][1:] == ('b', last):
            # a switch of one case and 'default: break;', or if (a) {...; goto out;} out:;  'b out' or, behind an inner if, 'b its own nop'
            pair = code[epi - 4][1] == 'nop' and code[epi - 5][1:] == ('b', before)
            first = epi - (5 if pair else 3)
            if (pair or all(code[q][1] != 'b' for q in jumps.get(before, []))) and jumps.get(f'{code[epi - (4 if pair else 2)][0]:x}'):
                for q in range(first, epi):
                    for i in jumps.get(f'{code[q][0]:x}', []): code[i] = (code[i][0], code[i][1], f'{code[first][0]:x}')
                code[first:epi] = [(code[first][0], 'nop', '')]
                self.epi = first + 1; self.idx = {a: i for i, (a, _, _) in enumerate(code)}; self.leaves_by_goto = True
                return
        q, stubs = epi - 3, []
        while q > 2 and code[q][1] == 'nop' and code[q + 1][1:] == ('b', end) and f'{code[q][0]:x}' in jumps: stubs.append(q); q -= 2
        if stubs and code[q][1] == 'nop' and code[q + 1][1:] == ('b', last):    # the body's own end is a 'return;', too
            for s in stubs:
                for i in jumps[f'{code[s][0]:x}']: code[i] = (code[i][0], code[i][1], end); self.stub[code[i][0]] = s
            for i in jumps.get(last, []): code[i] = (code[i][0], code[i][1], f'{code[q][0]:x}')
            code[q:epi] = [(code[q][0], 'nop', '')]
            self.epi = q + 1; self.idx = {a: i for i, (a, _, _) in enumerate(code)}; self.says_return = True
            return
        # 'nop; nop' where nothing jumps to the first: the body ends with a 'return;'
        if code[epi - 2][1] == 'nop' and last in jumps and before not in jumps and code[epi - 3][1] not in ('b', 'nop'):
            code[epi - 2:epi] = [code[epi - 1]]
            self.epi -= 1; self.idx = {a: i for i, (a, _, _) in enumerate(code)}; self.says_return = True
            return
        p, stubs = epi - 1, []
        while p > 1 and code[p][1] == 'nop' and code[p - 1][1] == 'b' and (users := jumps.get(f'{code[p][0]:x}')) and (p == epi - 1 or code[p + 1][1:] == ('b', end)):
            stubs.append((p, users)); p -= 2
        if not stubs: return
        first = stubs[-1][0] - (code[stubs[-1][0] - 1][1:] == ('b', end))
        if code[first][1] == 'b' and code[first - 1][1] == 'nop' and code[first - 2][1] != 'b': first -= 1; self.says_return = True    # so does this body
        straight = [q for q in jumps.get(end, []) if q < first]
        if len(stubs) == 1 and not straight and all(code[q][1] != 'b' for q in stubs[0][1]): return    # if (a) {...; return;} at the end
        for q in straight: code[q] = (code[q][0], code[q][1], f'{code[first][0]:x}')
        for q, users in stubs:
            for i in users: code[i] = (code[i][0], code[i][1], end); self.stub[code[i][0]] = q
        code[first:epi] = [(code[first][0], 'nop', '')]
        self.epi = first + 1; self.idx = {a: i for i, (a, _, _) in enumerate(code)}
    def restore_order(self):
        """gcc lays the test that follows a loop behind the loop's 'break' and ends it with 'bcc L1; b L2': put such a
        block back behind the loop, and leave a jump to it where it was. A loop entered by the branch before it gets its
        entry jump back."""
        cond = re.compile(r'b(eq|ne|lt|ge|gt|le|cc|cs|hi|ls|mi|pl)')
        jump = re.compile(r'b(eq|ne|lt|ge|gt|le|cc|cs|hi|ls|mi|pl)?')
        inverse = dict(zip('eq ne lt ge gt le cc cs hi ls mi pl'.split(), 'ne eq ge lt le gt cs cc ls hi pl mi'.split()))
        def at(i):
            if not jump.fullmatch(self.code[i][1]): return None
            t = int(self.code[i][2], 16)
            while t < self.end and t not in self.idx and t % 4 == 0: t += 4
            return self.idx.get(t)
        def index(): self.idx = {a: i for i, (a, _, _) in enumerate(self.code)}
        for n in range(self.epi - 2, 1, -1):
            # a nop that nothing jumps to, behind a statement: the 'break' landed here, and what follows the loop with it
            if self.code[n][1] != 'nop' or self.code[n - 1][1] in ('b', 'blx', 'nop'): continue
            jumps = {q: at(q) for q in range(self.epi) if at(q) is not None}
            if n in jumps.values(): continue
            last = next((q for q in range(n + 1, self.epi) if jumps.get(q, n) < n), None)
            if last is None: continue
            head = jumps[last]
            ends = sorted(t for q, t in jumps.items() if head <= q < n and n + 1 < t <= last and self.code[t - 1][1] == 'b' and not head <= jumps[t - 1] <= last)
            if not ends or self.code[last][1] != 'b' and jumps.get(last + 1) != n + 1: continue
            place = last + 1 + (self.code[last][1] != 'b')
            block = self.code[n + 1:ends[0]]
            self.landed.add(self.code[n][0])
            self.code[n:place] = [(self.code[n][0], 'b', f'{block[0][0]:x}')] + self.code[ends[0]:place] + block
            index()
        for b in range(len(self.code) - 1, 0, -1):
            # the 'break' of an inner loop that ends the outer one's body went straight to the outer head
            h = at(b)
            if self.code[b][1] != 'b' or h is None or h >= b: continue
            ends = [q for q in range(b + 1, self.epi) if self.code[q][1] == 'b' and h < (at(q) or 0) <= b]
            if not ends: continue
            last = max(ends); a = self.code[last][0] + 3
            self.code.insert(last + 1, (a, 'b', self.code[b][2])); self.code[b] = (self.code[b][0], 'b', f'{a:x}')
            index(); self.epi += 1
        for p in range(len(self.code) - 2, 0, -1):
            if not cond.fullmatch(self.code[p][1]) or self.code[p + 1][1] != 'b': continue
            l1, l2 = at(p), at(p + 1)
            if l1 is None or l2 is None or not p + 2 < min(l1, l2) < self.epi: continue
            low = min(l1, l2)
            s = p
            while s > 0 and self.code[s][1] != 'nop' and not jump.fullmatch(self.code[s - 1][1]): s -= 1
            if self.code[low - 1][1] != 'b' or not (at(low - 1) or self.epi) <= s: continue
            block = self.code[s:p + 1]
            if low == l1: block[-1] = (block[-1][0], 'b' + inverse[block[-1][1][1:]], self.code[p + 1][2])
            self.code[s:low] = [(block[0][0] + 1, 'b', f'{block[0][0]:x}')] + self.code[p + 2:low] + block
            index()
        for b in range(len(self.code) - 1, 0, -1):
            h = at(b)
            if h is None or h >= b or h == 0 or not cond.fullmatch(self.code[b][1]) or self.code[h - 1][1] != 'b': continue
            entries = [q for q in range(h) if h < (at(q) or 0) <= b]
            if not entries or len({at(q) for q in entries}) != 1: continue
            c0 = self.code[at(entries[0])][0]
            if h - 1 in entries:
                for q in entries[:-1]: self.code[q] = (self.code[q][0], self.code[q][1], f'{self.code[h - 1][0]:x}')
                continue
            for q in entries: self.code[q] = (self.code[q][0], self.code[q][1], f'{self.code[h][0] + 2:x}')
            self.code.insert(h, (self.code[h][0] + 2, 'b', f'{c0:x}'))
            index()
            self.epi += 1
    def skipnop(self, t):
        while t < self.epi and self.code[t][1] == 'nop': t += 1
        return t
    def canon(self, t):
        for _ in range(50):
            while t < self.epi and self.code[t][1] == 'nop': t += 1
            if t < self.epi and self.code[t][1] == 'b' and t in self.target and self.target[t] > t: t = self.target[t]
            else: break
        return min(t, self.epi)
    # ---- operands
    def reg(self, r):
        if r not in self.r and r[0] == 'd' and r[1:].isdigit() and self.r.get('q' + str(int(r[1:]) // 2)) == ('zero',): return ('zero',)
        return self.r.get(r, ('undef', r))
    def setr(self, r, v):
        self.r[r] = v; self.fresh.add(r)
        if r[0] == 'd' and r[1:].isdigit() and int(r[1:]) < 16: self.r.pop(f's{2 * int(r[1:])}', None)
        if r[0] == 's' and r[1:].isdigit(): self.r.pop(f'd{int(r[1:]) // 2}', None)
    def opnd(self, s):
        s = s.strip()
        if s.startswith('#'):
            v = s[1:]
            return c(int(v, 0)) if re.fullmatch(r'-?\w+', v) else ('fc', float(v))
        m = re.fullmatch(r'(\w+), (lsl|asr|lsr) #(\d+)', s)
        if m: return self.shift(self.reg(m[1]), m[2], int(m[3]))
        return self.reg(s)
    def shift(self, v, k, n):
        if k == 'lsl':
            if v[0] == 'c': return c(v[1] << n)
            return mul(v, 1 << n)
        if k == 'lsr' and v[0] == 'uhi': return ('b', '/u', v[1], c(round(2 ** (32 + n) / v[2])))
        if k == 'asr' and v[0] == 'c': return c(sgn(v[1]) >> n)
        return ('b', '>>' if k == 'asr' else '>>u', v, c(n))
    def split(self, s):
        out, d, cur = [], 0, ''
        for ch in s:
            d += (ch in '[{') - (ch in ']}')
            if ch == ',' and d == 0: out.append(cur.strip()); cur = ''
            else: cur += ch
        out.append(cur.strip()); return out
    def mem(self, s, a):
        """'[r3, #4]' -> address expr; writeback ignored."""
        m = re.match(r'\[(\w+)(?:, (.*?))?(?: :\d+)?\](!?)(?:, #(-?\d+))?', s)
        base = m[1]
        if base == 'pc': return c(a + 8 + int(m[2][1:]))
        b = self.reg(base)
        off = m[2]
        if off is None: ad = b
        elif off.startswith('#'): ad = add(b, c(int(off[1:], 0)))
        elif off.startswith('-'): ad = sub(b, self.opnd(off[1:]))
        else: ad = add(b, self.opnd(off))
        if m[3]: self.r[base] = ad
        if m[4]: self.r[base] = add(b, c(int(m[4])))
        return ad

    # ---- statements
    def used_calls(self, e, acc):
        if isinstance(e, tuple):
            if e and e[0] == 'call':
                acc.add(e[1])
                for x in self.calls[e[1]][2]: self.used_calls(x, acc)
            else:
                for x in e[1:]: self.used_calls(x, acc)
        elif isinstance(e, list):
            for x in e: self.used_calls(x, acc)
        return acc
    def flush(self, *keep):
        acc = set()
        for k in keep: self.used_calls(k, acc)
        for n in list(self.pending):
            if n not in acc: self.out.append(('expr', ('call', n)))
        self.pending = []
    def store(self, addr, size, kind, val):
        if addr[0] == 'sp' and addr[1] >= 0 and addr[1] < 256:
            self.sp[addr[1]] = (val, size, kind); return
        if val[0] == 'zero':
            self.flush(addr)
            if self.out and self.out[-1][0] == 'zero' and (self.zend == addr or addr[0] == 'fp' == self.zend[0] and self.zend[1] - 16 < addr[1] < self.zend[1]):
                k = self.out.pop(); self.out.append(('zero', k[1], k[2] + size - (self.zend[1] - addr[1] if addr[0] == 'fp' else 0)))
            else: self.out.append(('zero', addr, size))
            self.zend = add(addr, c(size)); return
        if addr[0] == 'fp' and val[0] == 'call' and self.calls[val[1]][1].kind == 'ptr': self.early[addr[1]] = self.calls[val[1]][1]
        self.flush(addr, val)
        if val[0] == 'ld' and val[1][0] == 'c' and cstring(val[1][1]) is not None:
            if self.out and self.out[-1][0] == 'lit' and add(self.out[-1][1], c(self.out[-1][3])) == addr:
                k = self.out.pop(); self.out.append(('lit', k[1], k[2], k[3] + size)); return
            self.out.append(('lit', addr, val[1][1], size)); return
        self.out.append(('set', addr, size, kind, val))
        # registers that hold the old value of this place
        for r, v in list(self.r.items()):
            if v[0] == 'ld' and v[1] == addr: self.r[r] = ('old', v)

    # ---- calls
    def call(self, target, name, sig):
        ret, args, var = sig if sig else (C.INT, None, False)
        got, converted, straight = [], set(), set()
        if args is None:
            n = 0
            while n < 4 and f'r{n}' in self.fresh: n += 1
            got = [self.reg(f'r{k}') for k in range(n)]
            self.warn.append(f'args of {name} guessed: {n}')
        else:
            core, vfp, st = 0, 0, 0
            sret = ret.kind == 'struct' and ret.size > 4 and not (ret.fields and all(f[2].name == 'float' for f in ret.fields))
            hidden = None
            if sret: hidden = self.reg('r0'); core = 1
            def take(t):
                nonlocal core, vfp, st
                if t.kind == 'float' and not var:
                    if t.size == 8:
                        k = (vfp + 1) & ~1; vfp = k + 2
                        return self.r.get(f'd{k // 2}') or ('undef', f'd{k // 2}')
                    vfp += 1; v = self.r.get(f's{vfp - 1}')
                    return v or ('undef', f's{vfp - 1}')
                if t.kind == 'struct' and t.size > 8 or t.kind == 'struct':
                    w = (t.size + 3) // 4
                    al = 8 if any(f[2].size == 8 for f in t.fields) else 4
                    if al == 8: core = (core + 1) & ~1
                    v = self.reg(f'r{core}') if core < 4 else self.sp.get(st, (('undef', f'sp{st}'),))[0]
                    k = min(w, max(0, 4 - core)); core += k; st += 4 * (w - k)
                    return ('byval', v, t)
                if t.size == 8:
                    core2 = (core + 1) & ~1
                    if core2 <= 2:
                        core = core2 + 2
                        lo, hi = self.reg(f'r{core2}'), self.reg(f'r{core2 + 1}')
                        return self.pair(lo, hi, t)
                    core = 4; st = (st + 7) & ~7; v = self.sp.get(st);
                    if v and v[1] == 4 and st + 4 in self.sp: v = (self.pair(v[0], self.sp[st + 4][0], t),)
                    st += 8; return v[0] if v else ('undef', f'sp{st - 8}')
                if core < 4:
                    core += 1
                    if self.moved.get(f'r{core - 1}') == self.reg(f'r{core - 1}'): converted.add(len(got))    # gcc copies a variable of another type first
                    elif core < 4: straight.add(len(got))
                    return self.reg(f'r{core - 1}')
                v = self.sp.get(st); st += 4
                return v[0] if v else ('undef', f'sp{st - 4}')
            for _, t in args: got.append(take(t))
            if var:
                fmt = got[-1]; vargs = list(args)
                s = cstring(fmt[1]) if fmt[0] == 'c' else None
                if s is None: self.warn.append(f'format of {name} unknown')
                for m in re.finditer(r'%[-+ #0]*(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l|z|j)?([a-zA-Z%])', s or ''):
                    if m[4] == '%': continue
                    for k in (1, 2):
                        if m[k] == '*': got.append(take(C.INT))
                    vt = C.DOUBLE if m[4] in 'feEgGaA' and 'scanf' not in name else C.ptr(C.CHAR) if m[4] == 's' else C.INT
                    if len(vargs) < len(got): vargs += [('', C.INT)] * (len(got) - len(vargs))
                    vargs.append(('', vt))
                    got.append(take(C.DOUBLE if m[4] in 'feEgGaA' and 'scanf' not in name else C.LL if m[3] == 'll' and 'scanf' not in name else C.INT))
                if name == 'logcImpl' and core == 3:    # one more value than the format prints
                    q = next(q for q in range(self.calling, -1, -1) if self.code[q][2].startswith('r2,') and self.code[q][1] in ('movw', 'mov', 'ldr'))
                    if self.code[q - 1][1] == 'ldr' and self.code[q - 1][2].startswith('r3,'): vargs = vargs + [('', C.INT)]; got.append(take(C.INT))
            if hidden is not None: got.insert(0, ('sret', hidden))
        node = max(self.calls, default=-1) + 1
        self.calls[node] = (name, ret, got, vargs if args is not None and var else args)
        if name in ('memset', '__builtin_memset') and len(got) == 3 and got[2][0] == 'ld' and got[2][1][0] == 'fp':
            before = [x[1:] for x in self.code[max(self.calling - 5, 0):self.calling]]
            if any(op == 'ldr' and arg.endswith(f'[fp, #{got[2][1][1]}]') for op, arg in before): self.reloaded.add(node)
        elif name in ('memset', '__builtin_memset') and len(got) == 3 and self.used_calls(got[2], set()): self.reloaded.add(node)
        if args is not None and hidden is None: self.offsets(node, got)
        self.converted |= {(node, n + (hidden is not None if args is not None else False)) for n in converted}; self.moved = {}
        self.asis |= {(node, n + (hidden is not None if args is not None else False)) for n in straight}
        if name == 'fwrite' and got[0][0] == 'c' and got[1] == c(1) and (text := cstring(got[0][1])) and got[2] == c(len(text)):    # gcc's form of it
            self.calls[node] = ('fprintf', ret, [got[3], got[0]], [args[3], args[0]])
        acc = set()
        for g in got: self.used_calls(g, acc)
        self.pending = [p for p in self.pending if p not in acc] + [node]
        e = ('call', node)
        for r in ('r0', 'r1', 'r2', 'r3', 'ip'): self.r.pop(r, None)
        for k in range(16): self.r.pop(f's{k}', None); self.r.pop(f'd{k // 2}', None)
        if name == 'memcpy' and got[0][0] == 'sp' and got[2][0] == 'c': self.sp[got[0][1]] = ('ld', got[1], got[2][1], 'v'), got[2][1]    # a structure for the next call
        else: self.sp = {}
        self.fresh = set()
        if name in ('__aeabi_ul2f', '__aeabi_l2d', '__aeabi_l2f', '__aeabi_ul2d'):
            self.pending.remove(node); v = ('cv', ret, got[0]); self.r['r0'] = v if ret.size == 4 else ('dlo', v); self.r['r1'] = ('dhi', v); return
        if ret.kind == 'struct' and ret.fields and all(f[2].name == 'float' for f in ret.fields):
            for k in range(len(ret.fields)): self.r[f's{k}'] = ('hfa', e, k)
        elif ret.kind == 'float': self.r['s0' if ret.size == 4 else 'd0'] = e
        elif ret.kind == 'struct' and ret.size > 4 and got:
            self.pending.remove(node); self.flush(got[0]); self.out.append(('sretcall', got[0][1], e)); self.r['r0'] = got[0][1]
            if self.r.get('r4', ('arg',))[0] == 'c': self.direct.add(node)
        else:
            self.r['r0'] = e
            if ret.size == 8: self.r['r0'] = ('lo', e); self.r['r1'] = ('hiw', e)
            if name in ('__aeabi_uldivmod', '__aeabi_ldivmod'):
                if name == '__aeabi_uldivmod': self.stamps = C.ULL
                self.pending.remove(node)
                q, m = ('b', '/', *got), ('b', '%', *got)
                self.r.update({'r0': ('lo', q), 'r1': ('hiw', q), 'r2': ('lo', m), 'r3': ('hiw', m)})

    def apart_from(self, i, arg):
        """Whether the address 'rN]' was added up on its own before place i though its offset fits into the load: '&p->text[0]' as a pointer."""
        a, op, how = self.code[i - 1]
        m = re.fullmatch(r'(\w+), \1, #(\d+)', how)
        return op == 'add' and m is not None and arg == m[1] + ']' and self.code[i - 2][1] in ('ldr', 'add') and self.code[i - 2][2].startswith(m[1] + ', ') and self.reg(m[1])[0] == 'b'
    def offsets(self, node, got):
        """'text + 1' and '&text[1]' are the same place, but gcc works the first out in its turn and the second behind all loads."""
        a = self.calling - 1
        while a > 0 and self.code[a][1][0] != 'b' and a not in self.target.values() and not self.code[a][1].startswith('str'): a -= 1
        own = [(q, op, arg) for q, (_, op, arg) in enumerate(self.code[a + 1:self.calling], a + 1)]
        at = [q for q, op, arg in own if op in ('sub', 'add') and re.match(r'\w+, fp, ', arg)]
        loads = [q for q, op, arg in own if op in ('ldr', 'cmp') and not re.search(r'\[(fp|pc)', arg)]
        for k, g in enumerate(got[:3]):
            if g[0] == 'fp' and g[1] < 0 and len(at) == 1 and loads and at[0] < min(loads) - 1: self.plus.add((node, k))
    def holds(self, x, y):
        return x == y or isinstance(x, tuple) and any(self.holds(z, y) for z in x)
    def pair(self, lo, hi, t):
        if hi[0] == 'hiw' and hi[1] == lo: return lo
        if lo[0] == 'lo' and lo[1] and lo[1][0] == 'b' and lo[1][1] == '*' and hi[0] == 'b' and self.holds(hi, ('hiw', lo[1])):
            def widen(x):
                if x[0] == 'lo': return x[1]
                if x[0] == 'ld' and self.holds(hi, ('ldhi', x)): return ('ld', x[1], 8, 's')
                return ('cv', C.LL, x)
            return ('b', '*', widen(lo[1][2]), widen(lo[1][3]))
        if lo[0] == 'c' and hi[0] == 'c':
            if t.kind == 'float': return ('fc', struct.unpack('<d', struct.pack('<II', lo[1], hi[1]))[0])
            return ('c64', lo[1] | hi[1] << 32)
        if lo[0] == 'ld' and hi[0] == 'ldhi' and hi[1] == lo: return ('ld', lo[1], 8, 'f' if t.kind == 'float' else 's')
        if lo[0] == 'lo' and hi[0] == 'hiw' and lo[1] == hi[1]: return lo[1]
        if lo[0] == 'dlo' and hi[0] == 'dhi' and lo[1] == hi[1]: return lo[1]
        if hi == ('b', '>>', lo, c(31)): return ('cv', C.LL, lo)
        if hi == c(0): return ('cv', C.ULL, lo)
        return ('pair', lo, hi)

    # ---- one straight instruction; returns False if it is not one
    def step(self, i):
        a, op, arg = self.code[i]
        A = self.split(arg)
        R = self.r
        if op in ('nop', 'push', 'vpush') or i in self.taken: return
        if op == 'lsl' and arg == 'r3, r3, #5' or op == 'vdup.32':
            ahead = ''.join(f'{o} {x};' for _, o, x in self.code[i:i + 15])
            if m := THOUSAND.match(ahead):
                v = ('b', '*', self.pair(self.reg(m[1]), self.reg(m[2]), C.LL), c(1000))
                self.setr('r2', ('lo', v)); self.setr('r3', ('hiw', v))
            elif m := WIDENED.match(ahead):
                x = self.reg(m[2]); self.setr(m[3], x); self.setr(m[4], ('b', '>>', x, c(31)))
            if m: self.taken |= set(range(i + 1, i + m[0].count(';'))); return
        m = re.fullmatch(r'(mov|mvn|add|sub|ldr|rsb|and)(eq|ne|lt|ge|gt|le|cc|cs|hi|ls|mi|pl)', op)
        if m and self.cond is not None:
            if m[1] == 'mov' and A[0] == A[1]: return    # the other half of a minimum: the register keeps what it had
            rel = self.condexpr(m[2])
            old = self.reg(A[0])
            v = self.opnd(', '.join(A[1:])) if m[1] == 'mov' else None
            if m[1] == 'mvn': v = c(~self.opnd(A[1])[1])
            if m[1] == 'ldr': v = ('ld', self.mem(A[1], a), 4, 'u')
            if m[1] == 'and': v = ('b', '&', self.reg(A[1]), self.opnd(', '.join(A[2:])))
            if m[1] == 'rsb': v = sub(self.opnd(', '.join(A[2:])), self.reg(A[1]))
            if m[1] == 'add': v = add(self.reg(A[1]), self.opnd(', '.join(A[2:])))
            if m[1] == 'sub': v = sub(self.reg(A[1]), self.opnd(', '.join(A[2:])))
            if rel[:2] == ('cmp', '<') and rel[3] == c(0) and old == rel[2] and v[0] == 'b' and v[1] == '+' and v[2] == old and v[3][0] == 'c' and v[3][1] & v[3][1] + 1 == 0 and self.code[i + 2][1] == 'asr':
                self.setr(A[0], ('b', '/', old, c(v[3][1] + 1))); self.halved = i + 2
            elif m[1] == 'mov' and old == rel[3] and v == rel[2] and rel[1] in ('<', '>=') and rel[4] != 'f' and re.fullmatch(rf'mov\w\w', self.code[i + 1][1]) and self.code[i + 1][2] == f'{A[0]}, {A[0]}':
                self.setr(A[0], ('sel', ('cmp', '<' if rel[1] == '<' else '>', old, v, rel[4]), old, v))    # a minimum, a maximum: the first operand waits in the result's register
            elif old[0] == 'sel' and old[1] == self.neg(rel): self.setr(A[0], ('sel', rel, v, old[2]))
            else: self.setr(A[0], ('sel', rel, v, old))
            return
        if op == 'mov' and A[0] == 'sp': return
        if op in ('mov', 'add') and A[1] == 'sp' and self.code[i - 1][1:] == ('sub', f'sp, sp, {A[0]}'):    # the array lies above the arguments
            self.setr(A[0], ('alloca', a)); return
        if op == 'mov':
            self.setr(A[0], self.opnd(', '.join(A[1:])))
            if A[1] in ('r1', 'r2', 'r3') and A[0] in ('r0', 'r1', 'r2') and self.r[A[0]][0] == 'ld' and self.r[A[0]][1][0] == 'fp' and self.r[A[0]][2] == 4: self.moved[A[0]] = self.r[A[0]]
            return
        if op == 'movw': self.setr(A[0], self.opnd(A[1])); return
        if op == 'movt':
            self.setr(A[0], c(self.reg(A[0])[1] & 0xffff | int(A[1][1:], 0) << 16)); return
        if op == 'mvn':
            v = self.opnd(', '.join(A[1:])); self.setr(A[0], c(~v[1]) if v[0] == 'c' else ('u', '~', v)); return
        if op in ('add', 'adds'):
            b = self.opnd(', '.join(A[2:])) if len(A) > 2 else self.opnd(A[1])
            x = self.reg(A[1]) if len(A) > 2 else self.reg(A[0])
            self.crossed = op == 'adds' and b[0] == 'lo' and b[1] is not None and b[1][:2] == ('b', '*') and x[0] != 'c'
            if self.crossed: x, b = b, x    # the product was there first
            if op == 'adds': self.carry = ('b', '+', x, b); self.setr(A[0], ('lo', self.carry)); self.cl = (x, b); return
            e = add(x, b)
            if b[0] == 'c' and x[0] == 'b' and x[1] == '+' and x[3][0] == 'c' and x[2][0] == 'ld' and e[3][1] < 256: self.sums[e] = x[3][1]
            self.setr(A[0], e); return
        if op in ('sub', 'subs', 'rsb', 'rsbs'):
            b = self.opnd(', '.join(A[2:])) if len(A) > 2 else self.opnd(A[1])
            x = self.reg(A[1]) if len(A) > 2 else self.reg(A[0])
            if A[0] == 'sp':
                if b[0] != 'c':
                    self.flush(b); self.out.append(('alloca', b))
                return
            if op[0] == 'r': x, b = b, x
            if op == 'sub' and A == ['r2', 'r3', '#1'] and x[0] == 'ld' and x[1][0] == 'fp' and self.code[i - 1][1] == 'ldr': self.plain_lengths.add(x[1])
            if op == 'subs': self.cl = (x, b); self.setr(A[0], ('lo', None)); return
            if op == 'rsbs': self.cond = ('i', x, b);
            self.setr(A[0], sub(x, b)); return
        if op in ('adc', 'sbc'):
            x, b = self.reg(A[1]), self.opnd(', '.join(A[2:])) if len(A) > 2 else None
            lo = self.cl
            if op == 'adc' and self.crossed: x, b = b, x
            e = ('b', '+' if op == 'adc' else '-', self.pair(lo[0], x, C.LL), self.pair(lo[1], b, C.LL))
            for r in list(R):
                if R[r][0] == 'lo' and R[r][1] in (None, getattr(self, 'carry', 0)): R[r] = ('lo', e)
            self.setr(A[0], ('hiw', e)); return
        if op == 'ubfx' and A[2] == '#0': self.setr(A[0], ('b', '&', self.reg(A[1]), c((1 << int(A[3][1:])) - 1))); return
        if op == 'orrs' and A[0] == A[2]: self.cond = ('i', self.pair(self.reg(A[1]), self.reg(A[2]), C.LL), c(0)); return    # a 64-bit value against 0
        if op in ('and', 'orr', 'eor', 'bic'):
            b = self.opnd(', '.join(A[2:])) if len(A) > 2 else self.opnd(A[1])
            x = self.reg(A[1]) if len(A) > 2 else self.reg(A[0])
            if op == 'eor' and b == c(1) : self.setr(A[0], ('u', '!', x)); return
            if op == 'bic' and b[0] == 'c': self.setr(A[0], ('b', '&', x, ('mask', ~b[1] & 0xffffffff))); return
            self.setr(A[0], ('b', {'and': '&', 'orr': '|', 'eor': '^', 'bic': '&~'}[op], x, b)); return
        if op == 'asr' and self.halved == i: self.setr(A[0], self.reg(A[1])); return
        if op in ('lsl', 'asr', 'lsr'):
            x, n = (self.reg(A[1]), A[2]) if len(A) > 2 else (self.reg(A[0]), A[1])
            if n[0] == '#': self.setr(A[0], self.shift(x, op, int(n[1:], 0)))
            else: self.setr(A[0], ('b', {'lsl': '<<', 'asr': '>>', 'lsr': '>>u'}[op], x, self.reg(n)))
            return
        if op == 'mul':
            x, y = (self.reg(A[1]), self.reg(A[2])) if len(A) > 2 else (self.reg(A[0]), self.reg(A[1]))
            self.setr(A[0], mul(x, y[1]) if y[0] == 'c' else mul(y, x[1]) if x[0] == 'c' else ('b', '*', x, y)); return
        if op in ('smull', 'umull'):
            x, y = self.reg(A[2]), self.reg(A[3])
            if x[0] == 'c': x, y = y, x
            if y[0] == 'c':
                self.setr(A[0], ('undef', 'lo')); self.setr(A[1], ('hi' if op[0] == 's' else 'uhi', x, y[1])); return
            self.setr(A[0], ('lo', ('b', '*', x, y))); self.setr(A[1], ('hiw', ('b', '*', x, y))); return
        if op in ('sdiv', 'udiv'): self.setr(A[0], ('b', '/' if op[0] == 's' else '/u', self.reg(A[1]), self.reg(A[2]))); return
        if op in ('mla', 'mls'):
            p = ('b', '*', self.reg(A[1]), self.reg(A[2])); q = self.reg(A[3])
            self.setr(A[0], add(p, q) if op == 'mla' else sub(q, p)); return
        if op in ('uxtb', 'uxth', 'sxtb', 'sxth'):
            x = self.reg(A[1] if len(A) > 1 else A[0]); t = {'uxtb': C.UCHAR, 'uxth': C.USHORT, 'sxtb': C.SCHAR, 'sxth': C.SHORT}[op]
            if x[0] == 'sel' or x[0] == 'u' and x[1] == '!': self.setr(A[0], x); return
            if x[0] == 'c': self.setr(A[0], c(x[1] & ((1 << 8 * t.size) - 1))); return
            self.setr(A[0], ('cv', t, x)); return
        if op in ('cmp', 'cmn', 'tst', 'cmpeq'):
            y = self.opnd(', '.join(A[1:]))
            if op == 'cmn': y = c(-y[1])
            self.cond = ('i', self.reg(A[0]), y) if op != 'cmpeq' else ('i2', self.cond, self.reg(A[0]), y); return
        if op == 'sbcs': self.cond = ('i', self.pair(self.cond[1], self.reg(A[1]), C.LL), self.pair(self.cond[2], self.opnd(A[2]), C.LL)); return
        if op.startswith('vcmp'):
            self.cond = ('f', self.reg(A[0]), ('fc', 0.0) if A[1] == '#0.0' else self.reg(A[1])); return
        if op == 'vmrs': return
        if op in ('ldr', 'ldrb', 'ldrh', 'ldrsb', 'ldrsh'):
            ad = self.mem(', '.join(A[1:]), a)
            if ad[0] == 'c' and '[pc' in arg: self.setr(A[0], c(word(ad[1]))); return
            size, k = {'ldr': (4, 'u'), 'ldrb': (1, 'u'), 'ldrh': (2, 'u'), 'ldrsb': (1, 's'), 'ldrsh': (2, 's')}[op]
            if op == 'ldrsb' and self.code[i + 1][1] in ('mvn', 'and', 'orr', 'eor'): k = 'u'    # a narrow bit operation is done in the other signedness
            if op == 'ldrb' and ad[0] == 'fp' and '[fp' not in arg: self.setr(A[0], ('chr', ad)); return
            if op == 'ldrb' and self.apart_from(i, arg.split('[')[1]) and self.code[i + 1][1:] == ('cmp', f'{A[0]}, #0'): self.setr(A[0], ('chr', ad)); return
            self.setr(A[0], ('ld', ad, size, k)); return
        if op == 'ldrd':
            ad = self.mem(', '.join(A[2:]) if A[1][0] == 'r' else ', '.join(A[1:]), a)
            r = A[0]; r2 = f'r{int(r[1:]) + 1}' if r[1:].isdigit() else {'fp': 'ip', 'sl': 'fp'}[r]
            if '[pc' in arg: self.setr(r, c(word(ad[1]))); self.setr(r2, c(word(ad[1] + 4))); return
            e = ('ld', ad, 4, 'u'); self.setr(r, e); self.setr(r2, ('ldhi', e)); return
        if op in ('str', 'strb', 'strh'):
            v = self.reg(A[0]); ad = self.mem(', '.join(A[1:]), a)
            if v[0] == 'call' and A[0] == 'r3' and ad[0] == 'fp': self.copied.add((ad[1], v[1]))
            if v[0] == 'call' and ad[0] == 'fp' and (ad[1], v[1]) not in self.copied: self.exact.setdefault(ad[1], self.calls[v[1]][1])
            if op == 'strb' and v[0] in ('sel', 'u', 'cmp'): self.bools.setdefault(ad, set()).add(self.code[i - 1][1] != 'uxtb')    # only a bool takes the test as it is
            if op == 'strb' and v == c(0) and self.apart_from(i - 1, arg.split('[')[1]): self.flush(ad); self.out.append(('chars', ad, '', 1, True)); return
            self.store(ad, {'str': 4, 'strb': 1, 'strh': 2}[op], 'u', v); return
        if op == 'strd':
            ad = self.mem(', '.join(A[2:]) if A[1][0] == 'r' else ', '.join(A[1:]), a)
            r = A[0]; r2 = f'r{int(r[1:]) + 1}'
            v = self.pair(self.reg(r), self.reg(r2), C.LL)
            self.store(ad, 8, 's', v); return
        if op in ('vldr',):
            ad = self.mem(', '.join(A[1:]), a)
            if ad[0] == 'c' and '[pc' in arg:
                v = struct.unpack('<d', dword(ad[1]))[0] if A[0][0] == 'd' else struct.unpack('<f', struct.pack('<I', word(ad[1])))[0]
                self.setr(A[0], ('fc', v)); return
            self.setr(A[0], ('ld', ad, 8 if A[0][0] == 'd' else 4, 'f')); return
        if op == 'vstr':
            v = self.reg(A[0]); ad = self.mem(', '.join(A[1:]), a)
            if v[0] == 'hfa':
                if v[2] == 0: self.flush(v[1]); self.out.append(('sretcall', ad, v[1]))
                return
            self.store(ad, 8 if A[0][0] == 'd' else 4, 'f', v); return
        if op.startswith('vmov.f'):
            v = ('fc', float(A[1][1:])) if A[1][0] == '#' else self.opnd(A[1]); self.setr(A[0], v); return
        if op == 'vmov.i32' or op == 'vmov.i64':
            self.setr(A[0], ('zero',))
            if A[0][0] == 'q':
                for k in (0, 1): self.r.pop(f'd{2 * int(A[0][1:]) + k}', None)
            return
        if op == 'vorr':
            self.setr(A[0], self.reg(A[1])); return
        if op == 'vmov':
            if len(A) == 3 and A[2][0] == 'd':
                v = self.reg(A[2]); self.setr(A[0], ('dlo', v)); self.setr(A[1], ('dhi', v)); return
            if len(A) == 3: self.setr(A[0], self.pair(self.reg(A[1]), self.reg(A[2]), C.DOUBLE)); return
            if A[0][0] == 's' and A[0][1:].isdigit():
                v = self.reg(A[1]); self.setr(A[0], ('bits', v)); return
            v = self.reg(A[1]); self.setr(A[0], v); return
        if op.startswith('vcvt'):
            _, to, fr = op.split('.')
            v = self.reg(A[1])
            if v[0] == 'bits': v = v[1]
            if v[0] == 'ld' and fr in ('s32', 'u32') and v[3] == 'f': v = ('ld', v[1], v[2], 's')
            t = {'f64': C.DOUBLE, 'f32': C.FLOAT, 's32': C.INT, 'u32': C.UINT}[to]
            self.setr(A[0], ('cv', t, v) if fr != 'u32' else ('cv', t, ('cv', C.UINT, v))); return
        if op.split('.')[0] in ('vadd', 'vsub', 'vmul', 'vdiv', 'vnmul'):
            o = {'vadd': '+', 'vsub': '-', 'vmul': '*', 'vdiv': '/', 'vnmul': '-*'}[op.split('.')[0]]
            x, y = (self.reg(A[1]), self.reg(A[2])) if len(A) > 2 else (self.reg(A[0]), self.reg(A[1]))
            self.setr(A[0], ('b', o, x, y)); return
        if op.split('.')[0] in ('vneg', 'vabs', 'vsqrt'):
            self.setr(A[0], ('u', {'vneg': '-', 'vabs': 'fabs', 'vsqrt': 'sqrt'}[op.split('.')[0]], self.reg(A[1]))); return
        if op == 'vst1.8' or op.startswith('vst1'):
            m = re.match(r'\{(\w+)(?:-(\w+))?\}', A[0]); n = 8
            if m[2]: n = 8 * (int(m[2][1:]) - int(m[1][1:]) + 1)
            v = self.r.get(m[1]) or self.r.get('q' + str(int(m[1][1:]) // 2)) or ('undef', m[1])
            base = re.match(r'\[(\w+)', A[1])[1]; ad = self.reg(base)
            self.store(ad, n, 'v', v)
            if A[1].endswith('!'): self.setr(base, add(ad, c(n)))
            return
        if op.startswith('vld1'):
            m = re.match(r'\{(\w+)(?:-(\w+))?\}', A[0]); n = 8
            if m[2]: n = 8 * (int(m[2][1:]) - int(m[1][1:]) + 1)
            base = re.match(r'\[(\w+)', A[1])[1]; ad = self.reg(base)
            self.setr(m[1], ('ld', ad, n, 'v')); self.r['q' + str(int(m[1][1:]) // 2)] = ('ld', ad, n, 'v')
            if A[1].endswith('!'): self.setr(base, add(ad, c(n)))
            return
        if op.startswith('ldm'):
            b = A[0].rstrip('!'); regs = self.rlist(A[1]); ad = self.reg(b)
            for k, r in enumerate(regs):
                v = ('ld', add(ad, c(4 * k)), 4, 'u'); self.setr(r, v)
            if A[0].endswith('!'): self.setr(b, add(ad, c(4 * len(regs))))
            return
        if op.startswith('stm'):
            b = A[0].rstrip('!'); regs = self.rlist(A[1]); ad = self.reg(b)
            vals = [self.reg(r) for r in regs]
            n = len(regs)
            if ad[0] == 'sp':
                for k, v in enumerate(vals): self.sp[ad[1] + 4 * k] = (v, 4, 'u')
            elif all(v[0] == 'ld' for v in vals) and all(vals[k][1] == add(vals[0][1], c(4 * k)) for k in range(n)):
                self.copy(ad, vals[0][1], 4 * n)
            else:
                for k, v in enumerate(vals): self.store(add(ad, c(4 * k)), 4, 'u', v)
            if A[0].endswith('!'): self.setr(b, add(ad, c(4 * n)))
            return
        if op == 'bl':
            t = int(arg, 16)
            name, sig = SYM.callee(t, self)
            name = name.replace('__isoc99_', '')
            self.calling = i
            if name == 'memset':
                r0, r1 = (next(q for q in range(i - 1, -1, -1) if self.code[q][2].startswith(r)) for r in ('r0,', 'r1,'))
                if r0 < r1 and self.code[r0][1] == 'mov' or self.code[i - 1][1:] == ('mov', 'r0, r3') and self.code[r1 - 1][1:] == ('mov', 'r2, r1'):
                    name = '__builtin_memset'    # it loads its arguments from the left
            self.call(t, name, sig); return
        if op == 'blx':
            e = self.reg(A[0]); keep = dict(self.locals), list(self.order), dict(self.auto); t = self.typeof(e); self.locals, self.order, self.auto = keep
            sig = None
            if t.kind == 'ptr' and t.to.kind == 'func': sig = (t.to.to, [('', x) for x in t.to.args], False)
            self.call(None, ('ind', e), sig); return
        self.flush(); self.out.append(('asm', f'{a:x}: {op} {arg}'))
    def copy(self, dst, src, n):
        self.flush(dst, src)
        if src[0] == 'c' and cstring(src[1]) is not None:
            self.store(dst, n, 'v', ('ld', src, n, 'v')); return
        if self.out and self.out[-1][0] == 'copy':
            _, d, s, m = self.out[-1]
            if add(d, c(m)) == dst and add(s, c(m)) == src: self.out[-1] = ('copy', d, s, m + n); return
        self.out.append(('copy', dst, src, n))
    def dlist(self, s):
        m = re.match(r'\{d(\d+)(?:-d(\d+))?\}', s)
        return range(int(m[1]), int(m[2] or m[1]) + 1)
    def rlist(self, s):
        out = []
        for p in s.strip('{}^').split(','):
            p = p.strip()
            if '-' in p:
                x, y = p.split('-'); out += [f'r{k}' for k in range(int(x[1:]), int(y[1:]) + 1)]
            else: out.append(p)
        return out
    def neg(self, k):
        if k[0] == 'cmp':
            return ('cmp', INV[k[1]] if k[1] in INV else k[1][1:] if k[1][0] == '!' else '!' + k[1], k[2], k[3], k[4]) \
                if k[4] != 'f' or k[1] in ('==', '!=') else ('cmp', k[1][1:] if k[1][0] == '!' else '!' + k[1], k[2], k[3], 'f')
        if k[0] == 'and': return ('or', self.neg(k[1]), self.neg(k[2]))
        if k[0] == 'or': return ('and', self.neg(k[1]), self.neg(k[2]))
        return ('not', k)
    def condexpr(self, cc):
        k = self.cond
        if k is None: return ('undef', 'cond')
        if k[0] == 'f': return ('cmp', FCC[cc], k[1], k[2], 'f')
        if k[0] == 'i2':
            e = ('and', ('cmp', '==', k[1][1], k[1][2], 0), ('cmp', '==', k[2], k[3], 0))
            if cc == 'eq': return e
            if cc == 'ne': return self.neg(e)
            self.stamps = C.ULL
            return ('cmp', CC[cc][0], self.pair(k[2], k[1][1], C.LL), self.pair(k[3], k[1][2], C.LL), 0)
        o, u = CC[cc]
        return ('cmp', o, k[1], k[2], u)

    # ---- structure
    def run(self):
        self.marks, self.far, self.noinline, self.inl, self.known = set(), set(), set(), set(), set()
        self.straight = dict(self.target)
        clean = dict(self.locals), list(self.order)
        self.run1()
        refs = {}
        def scan(x):
            if isinstance(x, (tuple, list)):
                if len(x) == 2 and x[0] == 'fp': refs[x[1]] = 1; return
                if len(x) == 2 and x[0] == 'call' and x[1] in self.calls and x[1] not in done:
                    done.add(x[1]); scan(self.calls[x[1]][2])
                for y in x: scan(y)
        done = set(); scan(self.out)
        self.noinline = {o for o, z in self.inl if any(o < x < o + z for x in refs)}
        if self.noinline:
            self.locals, self.order, self.auto, self.labels = clean[0], clean[1], {}, set()
            self.calls, self.pending, self.out, self.warn = {}, [], [], []
            self.run1()
        known = self.known = {self.canon(self.target[i]) for i in self.hops - self.broke if self.code[i][1] == 'b'} - {self.epi}
        if self.labels or known:
            # some jumps are gotos: try each place that several jumps share as a label of stock's, keep what leaves least
            jumpers = {}
            for q, t in self.target.items():
                if self.code[q][1] == 'b' and t > q: jumpers[self.canon(t)] = jumpers.get(self.canon(t), 0) + 1
            shared = sorted((t for t, n in jumpers.items() if n >= 3 and self.epi // 3 < t < self.epi), key=lambda t: -jumpers[t])[:5]
            trials = [set()] + [{t} for t in shared] + [{t, u} for t in shared for u in shared if t < u]
            if known: trials += [known | t for t in trials]
            straight = self.straight
            threaded = {q: self.thread(t) for q, t in straight.items()}
            def attempt(far, target):
                self.target, self.far, self.marks, self.labels = target, far, set(far), set()
                self.calls, self.pending, self.out, self.warn = {}, [], [], []
                for o in list(self.auto): self.locals.pop(o, None); self.order.remove(o)
                self.auto = {}
                self.run1()
                first = set(self.labels)
                return 3 * len(first & far - known) - len(first & far & known) + 10 * len(first - far)
            best = None
            for target in (straight, threaded):
                for far in trials:
                    score = attempt(far, target)
                    if best is None or score < best[0]: best = score, far, target
                    if score == -len(known): break    # no other way can do better
                if best[0] == -len(known): break
            _, far, target = best
            attempt(far, target)
            marks = set(self.labels) | far
            if marks != far:
                self.marks = marks
                self.calls, self.pending, self.out, self.warn, self.labels = {}, [], [], [], set()
                for o in list(self.auto): self.locals.pop(o, None); self.order.remove(o)
                self.auto = {}
                self.run1()
        return self.out
    def thread(self, t):
        """Past a block that only jumps on and that nothing falls into: the join of an if whose branch returns."""
        for _ in range(9):
            s = t - 1
            while s > 0 and self.code[s][1] == 'nop': s -= 1
            if t in self.target and self.code[t][1] == 'b' and self.target[t] > t and self.code[s][1] == 'b': t = self.target[t]
            else: break
        return t
    def run1(self):
        self.r = {'fp': ('fp', 0), 'sp': ('sp', 0)}
        for k in range(4): self.r[f'r{k}'] = ('arg', f'r{k}')
        for k in range(16): self.r[f's{k}'] = ('arg', f's{k}')
        for k in range(8): self.r[f'd{k}'] = ('arg', f'd{k}')
        for k in range(4, 11): self.r[f'r{k}'] = ('arg', f'r{k}')
        self.env, self.vla, self.early, self.copied, self.apart = {}, set(), {}, set(), set()
        self.fresh, self.sp, self.cond, self.zend = set(), {}, None, None
        self.halved, self.taken = None, set()
        self.scoped = []    # arms of switches that can be blocks
        self.turned = set()    # gcc's places of the 'continue;' that stand in the text already
        self.plain_lengths, self.lengths_ = set(), set()    # int variables that are the length of an array: gcc takes 1 off without a copy
        self.reloaded = set()    # memset calls whose length was loaded for them alone
        self.direct, self.recounted, self.plus, self.sums = set(), set(), set(), {}    # see call(), fuse(), offsets(), added()
        self.exact, self.bools = {}, {}    # locals that took a call's result as it came; bytes that took a test, whether without uxtb
        self.moved, self.converted, self.asis = {}, set(), set()    # registers loaded by way of r3; (call, argument) that got its value so; the others
        i = 0
        code = self.code
        while code[i][1] in ('push', 'vpush') or re.match(r'(add|sub)$', code[i][1]) and re.match(r'(fp|sp),', code[i][2]) or code[i][1] == 'str' and code[i][2].startswith('fp, [sp'):
            i += 1
        # big frames: 'sub sp, sp, #x' only; parameter spills follow
        self.params = {}
        tg = set(self.target.values())
        while i not in tg:
            a, op, arg = code[i]
            m = re.fullmatch(r'(str|strb|strh|vstr|strd)', op)
            A = self.split(arg)
            if m:
                v = self.reg(A[0]);
                if v[0] != 'arg' or re.fullmatch(r'r([4-9]|10)', v[1]): break
                ad = self.mem(', '.join(A[1:]) if op != 'strd' or A[1][0] != 'r' else ', '.join(A[2:]), a)
                self.params[ad[1]] = (v[1], {'strb': 1, 'strh': 2, 'strd': 8}.get(op, 8 if A[0][0] == 'd' else 4))
                i += 1; continue
            if op == 'mov' and self.reg(A[1])[0] == 'arg': self.r[A[0]] = self.reg(A[1]); i += 1; continue
            if op == 'sub' and A[1] == 'fp' and code[i + 1][1] in ('str', 'strb', 'strh', 'strd', 'vstr', 'stm', 'sub') : self.step(i); i += 1; continue
            if op == 'sub' and self.reg(A[1])[0] == 'fp' and A[2][0] == '#': self.step(i); i += 1; continue
            if op == 'add' and A[0] == 'ip' and A[1] == 'fp': self.step(i); i += 1; continue
            if op == 'stm' and self.reg(A[0])[0] == 'fp':
                for k, r in enumerate(self.rlist(A[1])): self.params[self.reg(A[0])[1] + 4 * k] = (self.reg(r)[1], 4)
                i += 1; continue
            break
        self.fresh = set()
        if self.ann: self.bind_params()
        self.heads = {}
        for b, t in self.target.items():
            if t <= b and t not in self.retry: self.heads[t] = max(b, self.heads.get(t, 0))
        self.region(i, self.epi, [])
        if self.retkind is None and self.code[self.epi - 1][1] == 'cmp' and self.cond:    # a last test of which nothing depends
            self.flush(); self.out.append(('if', ('cmp', '==', self.cond[1], self.cond[2], 0), [('ret', None)], []))
        self.at = None
        if self.retkind and not (self.out and (self.out[-1][0] == 'ret' or self.out[-1][0] == 'while' and self.out[-1][1] == c(1) and not self.leaves_loop(self.out[-1][2]))) and self.retkind != 'struct': self.jump(self.epi, [])
        self.flush()
        body = self.out
        if self.retkind is None and self.code[self.epi - 1][1] != 'nop': self.tail(body)
        elif self.retkind is None and self.epi - 2 in self.returns and body[-1][0] == 'if' and body[-1][2] and not body[-1][3]:
            # what the last if skips over ends with a jump past that nop: the nop is an early 'return;'
            _, cond, rest, _ = body.pop()
            self.flatten(rest)
            if rest[-1] == ('ret', None): rest.pop()
            body += [('if', self.neg(cond), [('ret', None)], []), *rest]
        if self.leaves_by_goto:
            if body[-1][0] == 'if' and body[-1][2] and not body[-1][3]:
                then, terms = body[-1][2], [body[-1][1]]
                while terms[0][0] == 'and': terms[:1] = terms[0][1:]
                first, more = terms[0], None
                for x in terms[1:]: more = ('and', more, x) if more else x
                if first[:2] == ('cmp', '==') and first[4] != 'f' and first[3][0] == 'c':    # switch (code) { case A: ...; break; default: break; }
                    body[-1] = ('switch', first[2], [([first[3][1]], False, [*([('if', more, then, [])] if more else then), ('break',)]), ([], True, [('break',)])])
                else: then.append(('goto', self.epi - 1)); body.append(('label', self.epi - 1))
            else: self.warn.append("stock ends with 'goto out; out:' somewhere here")
        if self.says_return and not self.last_arm(body): body.append(('ret', None))
        if self.always:
            inner, held = body, None
            while inner and inner[-1][0] == 'if' and inner[-1][3]: held = inner; inner = inner[-1][3]
            if held: held[-1] = (*held[-1][:3], [('if', c(1), list(inner), [])])
            else: self.warn.append('the last branch jumps to the next place')
        self.absorb(body)
        self.behind_loops(body)
        self.flatten(body)
        self.join_exits(body)
        self.fuse(body)
        self.short_texts(body)
        self.useonce(body)
        self.arrays(body)
        return body
    def arrays(self, body):
        """Which large locals live in which block: gcc shares their stack between blocks that do not overlap."""
        self.hint, self.envs = {}, {}
        def fpoff(e): return e[1] if e[0] == 'fp' and e[1] < 0 else None
        for n in sorted(self.calls):
            name, ret, args, sig = self.calls[n]
            if not isinstance(name, str): continue
            a = [fpoff(x) for x in args]
            if name.endswith('__pack') and a[1] is not None: self.hint[a[1], 8192] = 'packed'
            if name == 'memcpy' and a[0] is not None and args[1][0] == 'ld' and args[2][0] == 'ld': self.hint.setdefault(a[0], 'text')
            if name == 'json_object_new_string' and a[0] is not None: self.hint[a[0]] = 'gcode'
            if name == 'json_object_set_string' and a[1] is not None: self.hint[a[1]] = 'step'
            if name in ('snprintf', 'sprintf', 'strcpy', 'strncpy') and a[0] is not None: self.hint.setdefault(a[0], 'text')
            if name == 'fgets' and a[0] is not None: self.hint.setdefault(a[0], 'line')
            if name == 'system' and a[0] is not None: self.hint[a[0]] = 'cmd'
            if name in ('access', 'fopen', 'remove', 'open', 'unlink', 'opendir') and a[0] is not None: self.hint[a[0]] = 'path'
            if name == 'SystemCmdGetOutput':
                if a[0] is not None: self.hint[a[0]] = 'cmd'
                if a[1] is not None: self.hint[a[1]] = 'output'
        self.shint = {}
        self.thint, self.nhint, self.cbuf = {off: C.INT for off in self.lengths_}, {}, {}
        def slot(x):
            while x[0] in ('cv', 'bits'): x = x[-1]
            return x[1][1] if x[0] == 'ld' and x[1][0] == 'fp' and x[1][1] < 0 else None
        def name_it(off, nm):
            if off is not None: self.nhint.setdefault(off, nm)
        def callname(v):
            return self.calls[v[1]][0] if v[0] == 'call' and isinstance(self.calls[v[1]][0], str) else ''
        def loads(x):
            if isinstance(x, (tuple, list)):
                if len(x) == 4 and x[0] == 'ld' and x[3] == 'f' and x[1][0] == 'fp' and x[1][1] < 0: self.thint[x[1][1]] = C.FLOAT if x[2] == 4 else C.DOUBLE
                if len(x) == 4 and x[0] == 'ld' and x[1][0] == 'fp' and x[1][1] < 0 and (narrow := {(1, 's'): C.SCHAR, (2, 's'): C.SHORT, (2, 'u'): C.USHORT}.get(x[2:])): self.thint.setdefault(x[1][1], narrow)
                if len(x) == 2 and x[0] == 'call' and x[1] in self.calls:
                    for y in self.calls[x[1]][2]: loads(y)
                for y in x: loads(y)
        def pre(b):
            for s in b:
                if s[0] == 'set' and s[1][0] == 'fp' and s[1][1] < 0:
                    if self.isfloat(s[4]) and s[3] in ('f', 'u', 's') and s[4][0] != 'cv' or s[4][0] == 'cv' and s[4][1].kind == 'float': self.thint[s[1][1]] = C.FLOAT if s[2] == 4 else C.DOUBLE
                    f = callname(s[4])
                    if f == 'AppFuncModuleConnectAiServer': name_it(s[1][1], 'fd')
                    if f.startswith('FileManagerGet'): name_it(s[1][1], 'path')
                    if f == 'fopen': name_it(s[1][1], 'file'); self.thint[s[1][1]] = self.calls[s[4][1]][1]
                    if f == 'TimeUtilsCreate': name_it(s[1][1], 'utils')
                    if f == 'FlowPa_ExtractAndSetGcodeParams': name_it(s[1][1], 'ret')
                    if nm := self.nameof(s[4]): name_it(s[1][1], nm)
                if s[0] == 'ret' and s[1]: name_it(slot(s[1]), 'ret')
                loads(s)
                for x in self.blocks(s): pre(x)
        keys = {}
        def fields(b):    # one variable for several fields of a JSON object
            for s in b:
                if s[0] == 'set' and s[1][0] == 'fp' and callname(s[4]) in ('json_object_object_get', 'SystemCmdJsonGet'): keys.setdefault(s[1][1], set()).add(self.nameof(s[4]))
                for x in self.blocks(s): fields(x)
        fields(body)
        for off, names in keys.items():
            if len(names) > 1: self.nhint[off] = 'field'
        for place, straight in self.bools.items():
            if place[0] == 'fp' and straight == {True}: self.thint[place[1]] = C.BUILTIN['bool']
        for off in self.as_bool(body): self.thint.setdefault(off, C.BUILTIN['bool'])
        def loops(b, depth):
            for q, s in enumerate(b):
                if s[0] == 'while' and s[2] and q and b[q - 1][0] == 'set' and s[2][-1][0] == 'set' and s[2][-1][1] == b[q - 1][1] and s[2][-1][1][0] == 'fp':
                    v = s[2][-1][4]
                    if v[0] == 'b' and v[1] in '+-' and v[2][0] == 'ld' and v[2][1] == s[2][-1][1]: name_it(s[2][-1][1][1], 'ijkmn'[min(depth, 4)]); loops(s[2], depth + 1); continue
                for x in self.blocks(s): loops(x, depth)
        loops(body, 0)
        stamps = []
        def find(b):
            for s in b:
                if s[0] == 'set' and s[1][0] == 'fp' and s[4][0] in ('cv', 'b'):
                    v = s[4][2] if s[4][0] == 'cv' else s[4]
                    if v[0] == 'b' and v[1] == '/' and v[3] == c(1000) and v[2][0] == 'b' and v[2][2][0] == 'mul' and v[2][2][2] == 1000000: stamps.append(s[1][1])
                conds = s[1:2] if s[0] in ('if', 'while', 'dowhile') else ()
                for e in conds:
                    if e[0] == 'cmp' and e[2][0] == 'b' and e[2][1] == '-' and slot(e[2][2]) is not None and slot(e[2][3]) is not None and slot(e[3]) is not None:
                        name_it(slot(e[2][2]), 'nowMs'); name_it(slot(e[2][3]), 'lastMs'); name_it(slot(e[3]), 'interval')
                for x in self.blocks(s): find(x)
        find(body)
        for q, off in enumerate(stamps): name_it(off, ('startMs', 'nowMs', 'readMs')[min(q, 2)] if len(stamps) >= 3 else ('startMs', 'nowMs')[min(q, 1)])
        pre(body)
        ordered = set()    # locals gcc orders as signed numbers
        def orders(x):
            if isinstance(x, (tuple, list)):
                if len(x) == 5 and x[0] == 'cmp' and x[1] in ('<', '<=', '>', '>=') and x[4] == 0: ordered.update((slot(x[2]), slot(x[3])))
                for y in x: orders(y)
        orders(body)
        for n in sorted(self.calls):
            name, ret, args, sig = self.calls[n]
            if not isinstance(name, str): continue
            a = [fpoff(x) for x in args]
            for k, (_, ty) in enumerate(sig or []):
                if k < len(a) and a[k] is not None and ty.kind == 'ptr' and ty.to.kind in ('int', 'float') and ty.to.size > 1: self.thint[a[k]] = ty.to
                if (n, k) in self.converted and ty.kind == 'int' and ty.size == 4 and slot(args[k]) not in self.exact: self.thint.setdefault(slot(args[k]), C.UINT if ty.signed else C.INT)
                if (n, k) in self.asis and ty.kind == 'int' and ty.size == 4 and not ty.signed and slot(args[k]) not in self.exact and slot(args[k]) not in ordered: self.thint.setdefault(slot(args[k]), ty)
            if name in ('msgrcv', 'msgsnd') and a[1] is not None and 'MsgFrame' in TY.named: self.cbuf[a[1]] = (TY.named['MsgFrame'], 'frame')
            if name == 'DetectMoveXy': name_it(slot(args[2]), 'speed')
            if name == 'json_object_set_int': name_it(slot(args[1]), 'value')
            if name in ('FlowPa_ExtractAndSetGcodeParams', 'FlowEm_ExtractAndSetGcodeParams'):
                q = len(args) - 9
                for o, nm in ((a[6], 'materialName'), (a[7], 'colorValue')):
                    if o is not None: self.cbuf[o] = (C.arr(C.CHAR, 50), nm)
                name_it(a[8], 'value'); name_it(a[5], 'index'); name_it(a[4] if name[4] == 'P' else a[3], 'bedTemp' if name[4] == 'P' else 'flowRatio')
                if name[4] == 'E': name_it(a[4], 'layers')
            if name == 'AiServerRecv' and a[1] is not None: self.hint[a[1]] = 'reply'
            if name == 'snprintf' and args[2][0] == 'c' and cstring(args[2][1]) in ('table%d', 'scan%d') and len(args) > 3: name_it(slot(args[3]), 'scans')
            if name == 'DetectMoveXy': name_it(slot(args[0]), 'x'); name_it(slot(args[1]), 'y')
            if name == 'DetectMoveZ': name_it(slot(args[0]), 'z')
            if name == 'AiServerGetPointCloud' and a[1] is not None: self.hint[a[1]] = 'points'
            if name == 'AppFuncModuleGcodeScript' and a[0] is not None: self.hint[a[0]] = 'gcode'
            if name == 'json_object_object_add' and a[1] is not None: self.hint[a[1]] = 'key'
        for n in sorted(self.calls):    # names from stock's own log lines, then from the parameters of what they go to
            name, _, args, _ = self.calls[n]
            form = {'logcImpl': 2, 'printf': 0}.get(name) if isinstance(name, str) else None
            if form is not None and form < len(args) and args[form][0] == 'c':
                for word, x in zip(logged(cstring(args[form][1]) or ''), args[form + 1:]):
                    if word: name_it(slot(x), word)
        for n in sorted(self.calls):
            name, _, args, sig = self.calls[n]
            if isinstance(name, str) and name in SYM.names.values() and args and args[0][0] != 'sret':
                for (word, ty), x in zip(sig or [], args):
                    if word and word not in VAGUE | RESERVED and not re.search(r'\d$', word) and (ty.kind != 'ptr' or ty.to.name != 'char'): name_it(slot(x), word)
        for n in sorted(self.calls):
            name, ret, args, sig = self.calls[n]
            for k, (_, ty) in enumerate(sig or []):
                if k < len(args) and args[0][0] != 'sret' and fpoff(args[k]) is not None:
                    if ty.kind == 'ptr' and ty.to.name in ('FlowDetectInfo', 'ScanInfo', 'LaserTestInfo'): self.shint[args[k][1]] = (ty.to, 'info'); continue
                    if ty.kind == 'ptr' and ty.to.name in ('struct timeval', 'ConfigAnlLaserOffset') or isinstance(name, str) and name.startswith('PrintControlQueueGcode') and k == 2:
                        self.shint[args[k][1]] = (TY.named['ProtobufCBinaryData'], 'data') if k == 2 and ty.to.name not in ('struct timeval',) else (ty.to, 'now')
        self.typed_later(body, slot)
        self.listed = {}; self.tables_(body)
        base = dict(self.locals)
        self.used = {n for n, _ in base.values()} | {n for _, n, _ in SYM.globs}    # a local never hides a variable of the file
        def put(env, off, t, name):
            if off is None or off >= 0: return
            if off in self.hints and self.hints[off][1].size == t.size: name, t = self.hints[off]
            for o, (_, u) in {**base, **env}.items():
                if o < off + t.size and off < o + max(u.size, 1):
                    if o != off and not o <= off < off + t.size <= o + u.size: self.warn.append(f'slot {-off:x} {t.name}[{t.size}] lies on {-o:x} {_}[{u.size}]')
                    return
            b, q = name, 2
            while name in self.used: name = f'{b}{q}'; q += 1
            self.used.add(name)
            env[off] = (name, t)
        def exprs(e, acc):
            if isinstance(e, (tuple, list)):
                if e and e[0] == 'call':
                    for x in self.calls[e[1]][2]: exprs(x, acc)
                    acc.append(e[1])
                else:
                    for x in e: exprs(x, acc)
            return acc
        def b_uses(s, o):
            hs = s[1:2] if s[0] in ('if', 'while', 'dowhile', 'switch') else () if s[0] == 'block' else s[1:]
            return any(fpoff(x) == o for n in exprs(list(hs), []) for x in self.calls[n][2])
        starts, whole = set(), []    # where something is first written; the zeroed buffers
        def filled(b):
            for s in b:
                if s[0] in ('zero', 'set', 'copy', 'lit', 'litinit', 'chars', 'sretcall') and s[1][0] == 'fp': starts.add(s[1][1])
                if s[0] == 'zero' and s[1][0] == 'fp' and s[2] >= 16: whole.append((s[1][1], s[2]))
                for x in self.blocks(s): filled(x)
        filled(body)
        for name, _, args, _ in self.calls.values():
            if name in ('memset', '__builtin_memset', 'snprintf', 'sprintf', 'strcpy', 'strncpy', 'strcat', 'memcpy', 'fgets', 'SystemCmdShmRead') and args[name == 'SystemCmdShmRead'][0] == 'fp':
                starts.add(args[name == 'SystemCmdShmRead'][1])
                if name in ('memset', '__builtin_memset') and args[2][0] == 'c' and args[2][1] >= 16: whole.append((args[0][1], args[2][1]))
        def part(off): return off not in starts and any(o < off < o + n for o, n in whole)    # of a zeroed buffer, no variable of its own
        def evidence(s, env):
            k = s[0]
            if k == 'zero' and s[1][0] == 'fp' and s[2] in large(): put(env, s[1][1], *large()[s[2]])
            if k == 'set' and s[1][0] == 'fp' and s[4][0] == 'c' and s[4][1] in PB:
                t = PB[s[4][1]][1]
                if t in TY.named: put(env, s[1][1], TY.named[t], {'GcodeCmdRes': 'res'}.get(t, t[0].lower() + t[1:]))
            if k == 'table': put(env, s[1][1], *self.listed[s[1][1]])
            if k == 'litinit': put(env, s[1][1], C.arr(C.CHAR, s[3]), self.hint.get(s[1][1]) or 'text')
            if k == 'zero' and s[1][0] == 'fp' and s[2] == 56 and 'FlowDetectInfo' in TY.named: put(env, s[1][1], TY.named['FlowDetectInfo'], 'info')
            if k == 'zero' and s[1][0] == 'fp' and s[1][1] in self.shint and self.shint[s[1][1]][0].size == s[2]: put(env, s[1][1], *self.shint[s[1][1]])
            if k == 'copy' and s[1][0] == 'fp' and s[3] in (8192,): pass
            if k == 'zero' and s[1][0] == 'fp' and s[2] > 8: self.zeros.append((env, s))
            elif k in ('zero', 'chars') and s[1][0] == 'fp' and s[1][1] in self.buffers: put(env, s[1][1], C.arr(C.CHAR, s[2] if k == 'zero' else s[3]), self.hint.get(s[1][1]) or 'text')
            if k == 'sretcall' and s[1][0] == 'fp':
                t = self.calls[s[2][1]][1]; put(env, s[1][1], t, {'FlowDetectInfo': 'info', 'ScanInfo': 'info', 'LaserTestInfo': 'info', 'LaserXy': 'delta', 'DeviceState': 'state', 'UpdataPara': 'para', 'CmdSyncRecv_t': 'reply', 'struct timespec': 'now', 'ConfigAnlLaserOffset': 'offset'}.get(t.name, t.name[:1].lower() + t.name[1:]))
            for o, (ct, nm) in self.cbuf.items():
                if b_uses(s, o): put(env, o, ct, nm)
            heads = {'if': s[1:2], 'while': s[1:2], 'dowhile': s[1:2], 'switch': s[1:2], 'block': ()}.get(k, s[1:])
            for n in sorted(exprs(list(heads), [])):
                name, ret, args, sig = self.calls[n]
                a = [fpoff(x) for x in args]
                if not isinstance(name, str): continue
                for k, (_, ty) in enumerate(sig or []):
                    if k < len(a) and a[k] is not None and args[0][0] != 'sret' and ty.kind == 'ptr' and ty.to.kind in ('struct', 'int', 'float') and ty.to.size and ty.to.name != 'char':
                        if ty.to.kind != 'struct' and self.written.get(a[k], self.block) != self.block: continue
                        put(env, a[k], ty.to, {'struct timeval': 'now', 'ConfigAnlLaserOffset': 'offset', 'FlowDetectInfo': 'info', 'ScanInfo': 'info', 'LaserTestInfo': 'info', 'LaserXy': 'delta', 'LaserConfidence': 'delta', 'struct tm': 'tm'}.get(ty.to.name) or self.nhint.get(a[k]) or f'v{-a[k]:x}')
                if name.startswith('PrintControlQueueGcode') and a[2] is not None: put(env, a[2], TY.named['ProtobufCBinaryData'], 'data')
                for k, off in enumerate(a):
                    if off in self.buffers and off not in self.sized and self.rooms[off] > 1 and not part(off): put(env, off, C.arr(C.CHAR, self.rooms[off]), self.hint.get(off) or 'text')
                if name in ('memset', '__builtin_memset', 'snprintf') and a[0] is not None:
                    z = args[1] if name == 'snprintf' else args[2]
                    if z[0] == 'c':
                        if z[1] == 0x2010: put(env, a[0], TY.named['MsgFrame'], 'frame')
                        elif z[1] in large(): put(env, a[0], *large()[z[1]])
                        else: put(env, a[0], C.arr(C.UCHAR if self.hint.get((a[0], z[1])) == 'packed' else C.CHAR, z[1]), self.hint.get((a[0], z[1])) or self.hint.get(a[0]) or 'text')
        def slots(b):
            """(start, size, statement) of the buffers and structs a block shows by itself."""
            keep = set(self.used), list(self.warn), self.zeros
            out = []
            for i, s in enumerate(b):
                env, self.zeros = {}, []
                evidence(s, env)
                out += [(o, t.size, i) for o, (_, t) in env.items() if t.size > 8] + [(z[1][1], z[2], i) for _, z in self.zeros if z[1][1] not in base]
            self.used, self.warn, self.zeros = keep
            return out
        def inside(s): return [x for b in self.blocks(s) for x in slots(b)] + [x for b in self.blocks(s) for q in b for x in inside(q)]
        reached = {}
        def offsets(s, out):
            if isinstance(s, (tuple, list)):
                if len(s) == 2 and s[0] == 'fp' and isinstance(s[1], int): out.add(s[1]); return
                if len(s) == 2 and s[0] == 'call' and s[1] in self.calls: offsets(self.calls[s[1]][2], out)
                for x in s: offsets(x, out)
        def touches(s, o, z):
            if id(s) not in reached: reached[id(s)] = s, set(); offsets(s, reached[id(s)][1])    # keeps s, and so its id
            return any(o <= x < o + z for x in reached[id(s)][1])
        def own_scope(b):
            """A buffer whose slot an earlier or later inner block uses for another one stood in a block of its own."""
            spans = []
            below = [inside(s) for s in b]
            for o, z, _ in slots(b):
                def other(x): return x[0] < o + z and o < x[0] + x[1] and x[:2] != (o, z) and not (o <= x[0] and x[0] + x[1] <= o + z and part(x[0]))
                taken = [i for i, xs in enumerate(below) if any(map(other, xs))]
                uses = [i for i, s in enumerate(b) if i not in taken and touches(s, o, z)]
                if taken and uses:
                    if any(uses[0] < i < uses[-1] for i in taken): self.warn.append(f'slot {-o:x}[{z}] is another one inside its own use')
                    else: spans.append((uses[0], uses[-1]))
            merged = []
            for lo, hi in sorted(spans):
                if merged and lo <= merged[-1][1]: merged[-1] = (merged[-1][0], max(hi, merged[-1][1]))
                else: merged.append((lo, hi))
            for lo, hi in reversed(merged):
                if (lo, hi) != (0, len(b) - 1): b[lo:hi + 1] = [('block', b[lo:hi + 1])]
        self.written, self.block = {}, None
        def written(b):
            for s in b:
                if s[0] in ('set', 'zero') and s[1][0] == 'fp': self.written.setdefault(s[1][1], id(b))
                for x in self.blocks(s): written(x)
        written(body)
        def walk(b, env):
            own_scope(b)
            self.envs[id(b)] = env
            self.zeros, self.block = [], id(b)
            for s in sorted(b, key=lambda s: not (s[0] == 'set' and s[4][0] == 'c' and s[4][1] in PB)):    # a message's descriptor says most
                evidence(s, env)
            z = self.zeros
            for e, s in z:
                if s[1][1] not in {**base, **e}: put(e, s[1][1], C.arr(C.CHAR, s[2]), self.hint.get(s[1][1]) or 'text')
            for s in b:
                for x in self.blocks(s): walk(x, dict(env))
        self.zeros = []
        walk(body, {})
    def useonce(self, body):
        count = {}
        def scan(x):
            for o in self.places(x): count[o] = count.get(o, 0) + 1
        def heads(b):
            for s in b:
                scan([s[1:2] if s[0] in ('if', 'while', 'dowhile', 'switch') else s[1:]])
                for x in self.blocks(s): heads(x)
        heads(body)
        for n, (name, ret, args, sig) in self.calls.items(): scan(list(args))
        def go(b):
            n = 0
            while n < len(b):
                s = b[n]
                for x in self.blocks(s): go(x)
                if s[0] not in ('sretcall', 'while', 'dowhile', 'zero', 'copy', 'label'):
                    q = n
                    while q and b[q - 1][0] == 'sretcall' and b[q - 1][1][0] == 'fp':
                        off, node = b[q - 1][1][1], b[q - 1][2]
                        z = self.calls[node[1]][1].size
                        if self.calls[node[1]][1].name == 'CmdSyncRecv_t': break    # stock gives an answer a name
                        if sum(c for o, c in count.items() if off <= o < off + z) > 2 + sum(1 for a in self.calls[node[1]][2] if a == ('sret', ('fp', off))) and self.read_later(b[n + 1:], off, z): break
                        done = [0]
                        def sub(x):
                            if isinstance(x, tuple) and x:
                                if x[0] == 'ld' and x[1][0] == 'fp' and off <= x[1][1] < off + z: done[0] += 1; return ('fld', node, x[1][1] - off, x[2], x[3])
                                if x[0] == 'ld' and x[1][0] == 'b':    # f().field[i]
                                    k, ts = self.terms(x[1])
                                    if len(ts) == 2 and (('fp', 0), 1) in ts and off <= k < off + z:
                                        ts.remove((('fp', 0), 1)); done[0] += 1; return ('fld', node, k - off, x[2], x[3], ts[0])
                                if x[0] == 'call' and x != node:
                                    c0 = self.calls[x[1]]; new = [sub(a) for a in c0[2]]
                                    if new != c0[2]: self.calls[x[1]] = (c0[0], c0[1], new, c0[3])
                                    return x
                                return tuple(sub(y) for y in x)
                            return x
                        t = (s[0], sub(s[1])) + tuple(s[2:]) if s[0] in ('if', 'switch') else tuple([s[0]] + [sub(y) for y in s[1:]])
                        if done[0] != 1: break
                        s = b[n] = t; del b[q - 1]; q -= 1; n -= 1
                n += 1
        go(body)
    def places(self, x, calls=False):
        """The frame offsets in an expression; with calls also those in the arguments of its calls."""
        if not isinstance(x, (tuple, list)): return
        if len(x) == 2 and x[0] == 'fp': yield x[1]; return
        if len(x) == 2 and x[0] == 'call' and x[1] in self.calls:
            if calls:
                for a in self.calls[x[1]][2]:
                    if a[0] != 'sret': yield from self.places(a, True)
            return
        if len(x) == 4 and x[0] == 'b' and x[1] in ('+', '-'):
            k, ts = self.terms(x)
            if (('fp', 0), 1) in ts:
                yield k
                for e, _ in ts:
                    if e != ('fp', 0): yield from self.places(e, calls)
                return
        for y in x: yield from self.places(y, calls)
    def read_later(self, b, off, z):
        """Whether the statements b read the frame place off before something fills it anew."""
        def hits(x): return any(off <= o < off + z for o in self.places(x, True))
        for s in b:
            if s[0] in ('sretcall', 'zero', 'copy', 'lit', 'litinit') and hits(s[1]): return hits(s[2:])
            if s[0] == 'expr' and self.calls[s[1][1]][0] in ('memset', '__builtin_memset') and hits(self.calls[s[1][1]][2][0]): return False
            if hits(s[1:2] if s[0] in ('if', 'while', 'dowhile', 'switch') else s[1:] if s[0] != 'block' else ()): return True
            for x in self.blocks(s):
                r = self.read_later(x, off, z)
                if r is not None: return r
        return None
    def leaves_loop(self, b):
        return any(s[0] == 'break' or s[0] == 'if' and (self.leaves_loop(s[2]) or self.leaves_loop(s[3])) for s in b)
    def tail(self, b):
        """if (error) {...} else {rest} at the end of a function is an early return in stock: no nop stands before the epilogue."""
        while b and b[-1][0] == 'if' and b[-1][3] and b[-1][2]:
            _, cond, then, rest = b.pop()
            b.append(('if', cond, then + [('ret', None)], [])); b.extend(rest)
        if b and b[-1][0] == 'if' and b[-1][2] and not b[-1][3] and b[-1][2][-1] != ('ret', None): self.tail(b[-1][2])
    def flatten(self, b):
        """if (a) {...; return;} else {rest}: the rest needs no else; behind a 'break;' it would give a nop more."""
        for n in range(len(b) - 1, -1, -1):
            s = b[n]
            chain = s[0] == 'if' and len(s[3]) == 1 and s[3][0][0] == 'if'
            for x in self.blocks(s): self.flatten(x)
            if s[0] == 'if' and s[2] and s[3] and (s[2][-1] == ('break',) or s[2][-1] == ('ret', None) and not chain):
                b[n:n + 1] = [('if', s[1], s[2], [])] + s[3]
    def absorb(self, b):
        """Moves what follows an if marked in branch() into its else part."""
        for n, s in enumerate(b):
            for x in self.blocks(s): self.absorb(x)
            if s[0] == 'if' and s[3] == [('rest',)]:    # of several such ifs in a row it is the last one that has the else
                same = [m for m in range(n + 1, len(b)) if b[m][0] == 'if' and len(b[m][2]) > 1 and b[m][2][-1] == s[2][-1] and not b[m][3]]
                if same: b[n] = s[:3] + ([],); b[same[-1]] = b[same[-1]][:3] + ([('rest',)],); continue
            if s[0] == 'if' and [('rest',)] in s[2:4]:
                rest = b[n + 1:]; self.absorb(rest)
                b[n:] = [('if', s[1], rest if s[2] == [('rest',)] else s[2], rest if s[3] == [('rest',)] else s[3])]; return
    def behind_loops(self, b):
        """while (1) {T reply = f(); if (a) {rest; break;} ...}: from a block with such a struct gcc joins what stands behind
        the loop to its only 'break', without the nop that marks one elsewhere."""
        def breaks(b):
            return [(b, n) for n, s in enumerate(b) if s[0] == 'break'] + [x for s in b if s[0] == 'if' for a in s[2:4] for x in breaks(a)] + \
                   [x for s in b if s[0] in ('switch', 'block') for a in self.blocks(s) if s[0] == 'block' for x in breaks(a)]
        for n in range(len(b) - 1, -1, -1):
            for x in self.blocks(b[n]): self.behind_loops(x)
            if b[n][0] != 'while' or b[n][1] != c(1) or not any(s[0] == 'sretcall' and self.calls[s[2][1]][1].name == 'CmdSyncRecv_t' for s in b[n][2]): continue
            out = breaks(b[n][2])
            if len(out) == 1 and out[0][0][-1] == ('break',) and out[0][1] == len(out[0][0]) - 1 > 0 and any(s[0] == 'if' and s[2] is out[0][0] for s in b[n][2]):
                rest = out[0][0][:-1]; del out[0][0][:-1]
                b[n + 1:n + 1] = rest
    def join_exits(self, b):
        """if (a) {break;} rest; break;  is  if (!a) {rest} break;"""
        for s in b:
            for x in self.blocks(s): self.join_exits(x)
        if len(b) > 2 and b[-1][0] in ('break', 'goto') and b[-3][0] == 'if' and b[-3][2:] == ([b[-1]], []):
            b[-3:-1] = [('if', self.neg(b[-3][1]), [b[-2]], [])]
    def fuse(self, b):
        n = 0
        while n < len(b):
            s = b[n]; nx = b[n + 1] if n + 1 < len(b) else ('', )
            if s[0] == 'lit' and s[1][0] == 'fp':
                if nx[0] == 'expr' and self.calls[nx[1][1]][0] in ('memset', '__builtin_memset') and self.calls[nx[1][1]][2][0] == add(s[1], c(s[3])):
                    b[n:n + 2] = [('litinit', s[1], s[2], s[3] + self.calls[nx[1][1]][2][2][1])]
                elif nx[0] == 'zero' and nx[1] == add(s[1], c(s[3])): b[n:n + 2] = [('litinit', s[1], s[2], s[3] + nx[2])]
            if s[0] == 'set' and nx[0] == 'alloca' and n + 2 < len(b) and b[n + 2][0] == 'set' and b[n + 2][4][0] == 'alloca' and b[n + 2][1][0] == 'fp':
                y = b[n + 2][1][1]; name = 'text' if 'text' not in self.vla else f'text{len(self.vla) + 1}'
                self.locals[y] = (name, C.ptr(C.CHAR)); self.vla.add(name)
                if s[4][0] == 'b' and s[4][1] == '-' and s[4][2][0] == 'ld' and s[4][2][1][0] == 'fp' and s[4][2][1] in self.plain_lengths: self.lengths_.add(s[4][2][1][1])
                if n + 3 < len(b) and b[n + 3][0] == 'expr' and b[n + 3][1][1] in self.reloaded:
                    to, _, size = self.calls[b[n + 3][1][1]][2]
                    if to[0] == 'ld' and to[1] == ('fp', y) and (size[0] == 'ld' or not self.used_calls(size, set()) & self.used_calls(s[4], set())): self.recounted.add(name)
                b[n:n + 3] = [('vla', y, s[4][2] if s[4][0] == 'b' and s[4][1] == '-' and s[4][3] == c(1) else add(s[4], c(1)))]
            if s[0] == 'expr' and nx[0] == 'set' and nx[4][0] == 'c' and nx[4][1] in PB and self.calls[s[1][1]][0] in ('memset', '__builtin_memset') and self.calls[s[1][1]][2][:2] == [nx[1], c(0)]:
                b[n] = ('zero', nx[1], self.calls[s[1][1]][2][2][1])    # MESSAGE__INIT of more than 64 bytes
            if s[0] == 'copy' and s[1][0] == 'fp' and s[2][0] == 'c' and RODATA[3] <= s[2][1] < RODATA[3] + RODATA[5] and s[3] % 4 == 0 and not SYM.glob(s[2][1]):
                b[n] = ('table', s[1], [c(word(s[2][1] + k)) for k in range(0, s[3], 4)])
            if s[0] == 'sretcall' and s[2][1] in self.direct and nx[0] == 'copy' and nx[2] == s[1]: b[n:n + 2] = [('sretcall', nx[1], s[2])]
            if s[0] == 'set' and n + 4 < len(b) and (each := self.foreach(b[n:n + 5])): b[n:n + 5] = [each]
            for x in self.blocks(b[n]): self.fuse(x)
            n += 1
    def foreach(self, b):
        """json_object_object_foreach(obj, key, val) {...}: key, val, the entry, the next one, and a loop that loads them in its condition."""
        if any(s[0] != 'set' or s[1][0] != 'fp' for s in b[:4]) or b[4][0] != 'while' or len(b[4]) < 4 or len(b[4][3]) != 3 or any(s[4] != c(0) for s in (b[0], b[1], b[3])): return None
        key, val, entry, after = (s[1] for s in b[:4])
        e, inner = b[2][4], list(b[4][2])
        if e[0] != 'ld' or [s[1] for s in b[4][3]] != [key, val, after] or not inner or inner[-1][0] != 'set' or inner[-1][1] != entry: return None
        k, ts = self.terms(e[1])
        if len(ts) != 1 or ts[0][0][0] != 'call' or self.calls[ts[0][0][1]][0] != 'json_object_get_object': return None
        inner.pop()
        if inner and inner[-1][0] == 'label': inner = self.swapped(inner[:-1], ('goto', inner[-1][1]), ('continue',))
        n = sum(x.startswith('key') for x in self.vla)
        for at, name, t in ((key, 'key', C.ptr(C.CHAR)), (val, 'val', C.ptr(C.T('struct', 'struct json_object', 0)))):
            name += str(n + 1) if n else ''
            self.locals[at[1]] = (name, t); self.vla.add(name)
        return 'foreach', self.calls[ts[0][0][1]][2][0], key, val, inner
    def swapped(self, body, old, new):
        out = []
        for s in body:
            if s == old: out.append(new); continue
            if s[0] == 'switch': s = (*s[:2], [(k, d, self.swapped(b, old, new)) for k, d, b in s[2]], *s[3:])
            elif self.blocks(s): s = tuple(self.swapped(x, old, new) if isinstance(x, list) else x for x in s)
            out.append(s)
        return out
    def short_texts(self, body):
        """A short text or its zeros in a char array are stored as numbers: 'char text[3] = "d0";' is a halfword and a byte."""
        self.buffers = {a[1] for name, _, args, sig in self.calls.values() for a, (_, t) in zip(args, sig or []) if a[0] == 'fp' and a[1] < 0 and t.kind == 'ptr' and (t.to.name == 'char' or t.to.kind == 'void')}
        used, seen = sorted({o for o in self.places([body, *(list(x[2]) for x in self.calls.values())]) if o < 0}), set()
        self.rooms = {o: next((u for u in used if u > o), -4) - o for o in self.buffers}
        self.sized = {args[0][1] for name, _, args, _ in self.calls.values() if name in ('memset', '__builtin_memset', 'snprintf') and args[0][0] == 'fp'}
        def filled(b):
            for s in b:
                if s[0] in ('zero', 'lit', 'litinit', 'set', 'copy', 'sretcall') and s[1][0] == 'fp': self.sized.add(s[1][1])
                for x in self.blocks(s): filled(x)
        filled(body)
        def number(s):
            v = s[4]
            return v[1].to_bytes(8, 'little')[:s[2]] if v[0] in ('c', 'c64') else None
        def walk(b):
            n = 0
            while n < len(b):
                s = b[n]
                for x in self.blocks(s): walk(x)
                if s[0] in ('set', 'zero', 'lit') and s[1][0] == 'fp' and s[1][1] in self.buffers and (s[0] != 'set' or s[2] > 1):
                    off, q = s[1][1], n + 1
                    raw = bytes(s[2]) if s[0] == 'zero' and s[2] <= 8 else number(s) if s[0] == 'set' else None
                    if s[0] == 'lit':
                        nx = b[q] if q < len(b) else ('',)
                        if nx[0] == 'set' and nx[1] == ('fp', off + s[3]) and nx[2] == 1 and nx[4][0] == 'b' and nx[4][1][:2] == '>>' and nx[4][2][0] == 'ld':
                            b[n:q + 1] = [('litinit' if off not in seen else 'lit', s[1], s[2], s[3] + 1)]
                        elif off not in seen and s[3] == len(cstring(s[2]).encode()) + 1 == self.rooms[off]: b[n] = ('litinit', *s[1:])
                    while raw and q < len(b) and b[q][0] == 'set' and b[q][1] == ('fp', off + len(raw)) and b[q][2] < 8 and (more := number(b[q])) is not None: raw += more; q += 1
                    text = raw and raw.rstrip(b'\0')
                    if raw and off not in seen and not text: b[n:q] = [('zero', s[1], len(raw))]
                    elif raw and text.isascii() and text.decode().isprintable() and len(text) < len(raw): b[n:q] = [('chars', s[1], text.decode(), len(raw), off in seen)]
                    seen.add(off)
                n += 1
        walk(body)
    def blocks(self, s):
        if s[0] == 'if': return [s[2], s[3]]
        if s[0] == 'while': return [s[2]]
        if s[0] == 'dowhile': return [s[2]]
        if s[0] == 'block': return [s[1]]
        if s[0] == 'switch': return [x[2] for x in s[2]]
        if s[0] == 'foreach': return [s[4]]
        return []
    def bind_params(self):
        pushed = fpadd = 0
        for _, op, arg in self.code[:6]:
            if op == 'sub' and arg.startswith('sp, sp, #') and not pushed: pushed = int(arg.split('#')[1], 0)    # a struct's place for r0-r3
            if op == 'push': pushed += 4 * len(self.rlist(arg))
            if op == 'vpush': pushed += 8 * len(self.dlist(arg))
            if op == 'add' and arg.startswith('fp, sp, #'): fpadd = int(arg.split('#')[1], 0); break
        core, vfp, st = 0, 0, pushed - fpadd
        if self.ann.ret.kind == 'struct' and self.ann.ret.size != 4:
            for off, (r, _) in self.params.items():
                if r == 'r0': self.locals[off] = ('RET', C.ptr(self.ann.ret))
            core = 1
        for name, t in self.ann.args:
            if t.kind == 'float':
                if t.size == 8: k = (vfp + 1) & ~1; vfp = k + 2; r = f'd{k // 2}'
                else: r = f's{vfp}'; vfp += 1
                for off, (x, _) in self.params.items():
                    if x == r or x == f's{vfp - 2}' and t.size == 8: self.locals[off] = (name, t); break
                continue
            w = (t.size + 3) // 4
            if t.size == 8 or t.kind == 'struct' and any(f[2].size == 8 for f in t.fields): core = (core + 1) & ~1
            if core < 4:
                r = f'r{core}'
                for off, (x, _) in self.params.items():
                    if x == r: self.locals[off] = (name, t); break
                k = min(w, 4 - core); core += k; st += 4 * (w - k)
            else:
                if t.size == 8: st = (st - 4 + 7 & ~7) + 4
                self.locals[st] = (name, t); st += 4 * w
    def pure(self, i, hi):
        """Run from i to the next conditional branch without emitting a statement: its index, or None (state undone)."""
        save = self.snap(); n = len(self.out)
        j = i
        while j < hi:
            if j in self.target or j != i and any(t == j for t in self.target.values()): break
            op = self.code[j][1]
            if op.startswith('ldrls') and 'pc' in self.code[j][2]: j = hi; break
            self.step(j)
            if len(self.out) != n and any(x[0] != 'sretcall' for x in self.out[n:]): break
            j += 1
        if j < hi and j in self.target and self.code[j][1] != 'b' and self.target[j] > j:
            if len(self.out) == n: return j
            if self.cond and self.cond[0] in ('i', 'f'):
                e = self.inlined(self.cond, n)
                if e is not None: self.cond = e; del self.out[n:]; return j
        self.restore(save); return None
    def snap(self): return (dict(self.r), set(self.fresh), dict(self.sp), self.cond, list(self.pending), len(self.out), dict(self.calls), self.zend)
    def restore(self, s):
        self.r, self.fresh, self.sp, self.cond, self.pending = dict(s[0]), set(s[1]), dict(s[2]), s[3], list(s[4])
        del self.out[s[5]:]; self.calls = dict(s[6]); self.zend = s[7]
    def region(self, i, hi, ctx, exit=None, case=False):
        if exit is None: exit = hi
        start = i
        """ctx: list of (kind, index) for break/continue targets, innermost last."""
        heads = {}
        for b, t in self.target.items():
            if t <= b and t not in self.retry: heads[t] = max(b, heads.get(t, 0))
        while i < hi:
            if i in self.ending: self.at = i; self.jump(i + 1, ctx); i += 1; continue
            if i in self.marks | self.retry and ('label', i) not in self.out: self.flush(); self.out.append(('label', i))
            if i in heads and not any(k == 'loop' and v == i for k, v in ctx):
                b = heads[i]
                op = self.code[b][1]
                self.flush()
                if op != 'b' and self.retkind:
                    outs = [self.target[q] for q in range(i, b) if q in self.target and self.target[q] > b + 1 and self.target[q] <= hi]
                    q = min(outs) - 1 if outs else 0
                    while q > b and self.code[q][1] == 'nop': q -= 1
                    if q > b and self.code[q][1] == 'b' and self.target.get(q, 0) >= self.epi:
                        self.looplift(i, q, 'forever', ctx, hi); i = q + 1; self.forget(); continue
                into = {self.target[q] for q in self.target if not i <= q <= b and i < self.target[q] <= b and ctx} if op != 'b' else set()
                if into:
                    self.looplift(i, b, 'while', ctx, hi, min(into)); i = b + 1; self.forget(); continue
                if op == 'b': kind = 'forever'
                else: kind = 'do'
                self.looplift(i, b, kind, ctx, hi); i = b + 1; self.forget(); continue
            a, op, arg = self.code[i]
            if op == 'ldrls' and arg.startswith('pc'): i = self.table_switch(i, hi, ctx); continue
            if op == 'nop' and i != start and i + 1 in self.relays and i not in self.marks and self.raw[i + 1] > i: i += 2; continue    # the place of a 'break;' shown where it stands
            if i not in self.target:
                if op == 'b': self.flush(); self.out.append(('tail', arg)); i += 1; continue
                self.step(i); i += 1; continue
            t = self.target[i]
            self.at = i
            if op == 'b':
                if (i - 1 in self.turned or i + 1 in self.turned) and self.canon(t) == self.canon(i + 1): self.flush(); i += 1; continue    # over the places of 'continue;'
                if i in self.returns: self.flush(); self.out.append(('ret', None)); i += 1; continue
                # entry jump of a while/for loop
                if t > i and i + 1 in heads and t <= heads[i + 1] and self.code[heads[i + 1]][1] != 'b':
                    self.flush()
                    self.looplift(i + 1, heads[i + 1], 'while', ctx, hi, t); i = heads[i + 1] + 1; self.forget(); continue
                if self.isfar(i) and (i in self.hops or self.canon(t) != self.canon(i + 1)): self.jump(t, ctx); i += 1; continue
                if case and all(self.code[q][1] == 'nop' for q in range(i + 1, hi)): self.jump(t, ctx); i += 1; continue
                if t > i and self.canon(t) == self.canon(i + 1) or t > i and exit >= 0 and self.canon(t) == self.canon(exit) and not case and not (self.canon(t) >= self.epi and self.retkind) and all(self.code[q][1] == 'nop' for q in range(i + 1, hi)):
                    self.flush(); i += 1; continue
                self.jump(t, ctx); i += 1; continue
            i = self.branch(i, hi, ctx, exit)
    def continues(self, n, ctx):
        """Where the loop goes on, if n is a nop only jumps lead to and that leads there: gcc's place for one 'continue;'."""
        if self.code[n][1] != 'nop' or self.code[n - 1][1] != 'b' or self.code[n - 1][0] in self.pools: return None
        x = self.canon(n)
        for k, v in reversed(ctx):
            if k == 'cont' and n < x < v <= x + 12 and not any(q in self.target for q in range(x, v)): return x
            if k == 'loop' or k == 'break' and self.canon(v) == x: return None
        return None
    def forget(self):
        for r in list(self.r):
            if r not in ('fp', 'sp'): self.r.pop(r)
        self.fresh = set()
    def jump(self, t, ctx):
        if t in self.retry and t <= self.at: self.flush(); self.out.append(('goto', t)); return
        for k, v in reversed(ctx) if not (self.retkind and t >= self.epi) else ():
            if k == 'break' and (t in (v, self.skipnop(v)) or t in self.relays and self.canon(v) == self.canon(t)):
                self.flush(); self.out.append(('break', 'here') if self.at is not None and self.code[self.at][0] in self.landed else ('break',)); self.broke.add(self.at); return
            if k == 'loop': break
        if self.isfar(self.at): self.flush(); t = self.canon(t); self.out.append(('goto', t)); self.labels.add(t); return
        if self.retkind is None:
            for k, v in reversed(ctx):
                if k == 'break' and v < self.epi + 1 and self.canon(v) == self.canon(t): self.flush(); self.out.append(('break',)); return
                if k == 'loop': break
        if t >= self.epi and self.retkind == 'hfa':
            self.flush()
            if self.out and self.out[-1][0] == 'copy' and self.out[-1][1] == ('fp', self.hfa): _, _, src, n = self.out.pop(); self.out.append(('ret', ('ld', src, n, 'v'))); return
            if self.out and self.out[-1][0] == 'sretcall' and self.out[-1][1] == ('fp', self.hfa): self.out.append(('ret', self.out.pop()[2])); return
        if t >= self.epi:
            v = None
            if self.retkind == 'int': v = self.r.get('r3')
            elif self.retkind == 'll': v = self.pair(self.reg('r2'), self.reg('r3'), C.LL)
            elif self.retkind == 'float': v = self.reg('s15')
            elif self.retkind == 'double': v = self.reg('d16')
            self.flush(v) if v else self.flush()
            self.out.append(('ret', v)); return
        self.flush()
        for k, v in reversed(ctx):
            if k == 'break' and (self.canon(v) == self.canon(t) or v < t <= self.heads.get(self.skipnop(v), 0)): self.out.append(('break',)); return
            if k == 'cont' and self.canon(v) == self.canon(t): self.out.append(('continue',)); return
            if k == 'loop': break
        self.out.append(('goto', t)); self.labels.add(t)
    def looplift(self, h, b, kind, ctx, hi, cond=None):
        out = self.out; self.out = []
        self.forget()
        if kind == 'while':
            # body [h, cond), condition [cond, b]; 'continue' goes to the increment or the condition
            self.region(h, cond, ctx + [('loop', h), ('break', b + 1), ('cont', cond)])
            self.flush()
            body = self.out; self.out = []
            self.forget()
            k = self.condchain(cond, b, h)
            pre = self.out
            self.out = out
            if pre: self.warn.append(f'loop condition at {self.code[cond][0]:x} has statements');
            # for-loop shape
            self.out.append(('while', k, body, pre))
        elif kind == 'do':
            self.region(h, b, ctx + [('loop', h), ('break', b + 1)])
            k = self.condexpr(self.code[b][1][1:]); self.flush(k)
            body = self.out; self.out = out
            self.out.append(('dowhile', k, body))
        else:
            self.region(h, b + 1 if self.target.get(b, 0) >= self.epi else b, ctx + [('loop', h), ('break', b + 1), ('cont', b), ('cont', h)], -1)
            self.flush()
            body = self.out; self.out = out
            self.out.append(('while', ('c', 1), body, []))
    def condchain(self, i, b, head):
        """The condition of a loop: conditional branches from i to b; b jumps back to head when it holds."""
        nodes = []
        j = i
        while True:
            while j not in self.target: self.step(j); j += 1
            k = self.condexpr(self.code[j][1][1:])
            nodes.append((k, self.target[j]))
            self.flush_keep(k)
            if j == b: break
            j += 1
        # last jumps to head when true; earlier: to b+1 -> false exit; to head -> or
        e = nodes[-1][0]
        for k, t in reversed(nodes[:-1]):
            e = ('or', k, e) if t == head else ('and', self.neg(k), e)
        return e
    def isfar(self, i):
        """Whether the jump at i is a goto: to a label whose jumps skip the nop before it, only those that do."""
        if i not in self.target: return False
        if self.code[i][0] in self.gotos: return True
        t = self.canon(self.target[i])
        return t in self.far and (t not in self.known or i in self.hops or self.straight[i] in self.relays)
    def flush_keep(self, e):
        acc = self.used_calls(e, set())
        for n in list(self.pending):
            if n not in acc: self.out.append(('expr', ('call', n)))
        self.pending = [n for n in self.pending if n in acc]
        self.pending = []
    def branch(self, i, hi, ctx, exit):
        """A forward conditional branch at i: an if with a compound condition, or a compare tree of a switch."""
        sw = self.switch_tree(i, hi, ctx)
        if sw is not None: return sw
        q = len(self.out)
        while q and self.out[q - 1][0] == 'sretcall' and self.out[q - 1][1][0] == 'fp' and self.cond and self.cond[0] in ('i', 'f') and self.inlined(self.cond, q - 1) is not None: q -= 1
        if q < len(self.out): self.cond = self.inlined(self.cond, q); del self.out[q:]
        jump = self.condexpr(self.code[i][1][1:])
        acc = self.used_calls(jump, set())
        for n in list(self.pending):
            if n not in acc: self.out.append(('expr', ('call', n)))
        self.pending = []
        chain, joined = [[self.neg(jump), self.target[i], i + 1]], [i]    # (fall condition, jump target, fall index)
        j = i + 1
        while True:
            base = self.snap()
            k = self.pure(j, hi)
            if k is None: break
            if any(self.target[q] == self.target[k] and self.raw.get(q) != self.raw.get(k) and self.code[k][0] not in self.stub for q in joined): self.restore(base); break    # another statement's place
            if self.stub.get(self.code[i][0]) != self.stub.get(self.code[k][0]) and min(self.target[i], self.target[k]) >= self.epi - 1: self.restore(base); break
            jc = self.condexpr(self.code[k][1][1:])
            node = [self.neg(jc), self.target[k], k + 1]
            acc = self.used_calls(jc, set())
            if [n for n in self.pending if n not in acc]: self.restore(base); break
            trial = [list(x) for x in chain] + [node]
            red = self.reduce(trial)
            # accept when it merges, or may merge later: an earlier jump lands just after this node's own later partner
            if len(red) == len(chain) or self.may_merge(red, k, hi):
                self.pending = []
                chain = red; j = k + 1; joined.append(k)
                continue
            self.restore(base); break
        if len(chain) > 1:
            # not reducible: keep the first node alone
            self.warn.append(f'condition at {self.code[i][0]:x} not reduced')
            chain = [[self.neg(jump), self.target[i], i + 1]]; j = i + 1
            self.r = {**base[0]}
        cond, t, body = chain[0]
        if (place := self.raw.get(j - 1)) is not None and place > j and (x := self.continues(place, ctx)):
            self.turned.add(place); self.labels.add(x); self.at = j - 1
            self.flush(); self.out.append(('if', self.neg(cond), [('goto', x)], [])); return j
        if t <= i and any(k == 'loop' and v == t for k, v in ctx[-6:]):
            save, self.out = self.out, []
            self.flush(); self.region(j, hi, ctx); self.flush()
            then, self.out = self.out, save
            self.out.append(('if', cond, then, [])); return hi
        if t in self.retry and t <= i:    # the jump back is the else part: a goto of its own would stand behind the branch
            self.flush(); self.out.append(('if', cond, [('rest',)], [('goto', t)])); return j
        if t <= i:
            self.flush(); self.out.append(('if', self.neg(cond), [('goto', t)], [])); self.labels |= {t} - self.retry; return j
        self.at = j - 1
        if self.isfar(j - 1) and t > hi: exit = -1
        own = self.stub.get(self.code[i][0])
        same = [q for q in range(j, hi) if own is not None and self.stub.get(self.code[q][0]) == own]
        if same and self.code[same[-1]][1] == 'b':    # if (a) {...} return;  one 'return;' behind both ways, so one place of gcc's for both
            last, r0 = same[-1], dict(self.r)
            for q in same: self.target[q] = last; self.returns.discard(q)
            save, self.out = self.out, []
            self.region(j, last, ctx); self.flush()
            then, self.out = self.out, save
            self.out.append(('if', cond, then, [])); self.r = r0; self.at = last; self.jump(self.epi, ctx); return last + 1
        if i in self.returns and len(chain) == 1 and (j == i + 1 or self.code[i][0] in self.stub):
            self.out.append(('if', self.neg(cond), [('ret', None)], [])); return j
        if t > hi and exit >= 0 and self.canon(t) == self.canon(exit) or t > hi and exit >= 0 and self.retkind is None and self.canon(t) == self.epi == self.canon(exit):
            last = hi - 1
            while last > j and self.code[last][1] == 'nop': last -= 1
            if last >= j and self.code[last][1] == 'b' and last in self.target and self.canon(self.target[last]) == self.canon(exit): t = last
            else: t = hi
        if t > hi:
            # jump out of the region: break, continue, return or goto
            save = self.out; self.out = []
            r0 = dict(self.r); self.jump(t, ctx); s = self.out; self.out = save; self.r = r0
            self.out.append(('if', self.neg(cond), s, [])); return j
        r0 = dict(self.r)
        save, self.out = self.out, []
        els = None
        end = t
        last = t - 1
        while last > j and self.code[last][1] == 'nop': last -= 1
        if last >= j and self.code[last][1] == 'b' and last in self.target:
            m = self.target[last]
            isbrk = any(k in ('break', 'cont') and m in (v, self.skipnop(v)) for k, v in ctx)
            if self.isfar(last) or last in self.returns: isbrk = True
            if t < m <= hi and not isbrk and not (m >= self.epi and self.retkind): els = m; end = last
            elif m > hi and exit >= 0 and not isbrk and t < hi and not (m >= self.epi and self.retkind) and self.canon(m) == self.canon(exit): els = hi; end = last
        if els is None and t < hi:
            inner = {self.target[q] for q in range(j, t) if q in self.target and t < self.target[q] <= hi and not (self.target[q] >= self.epi and self.retkind) and not self.isfar(q)}
            inner -= {v for k, v in ctx}
            if inner and self.leaves(j, t): els = max(inner)
            elif self.leaves(j, t) and exit >= 0 and any(self.target[q] > hi and self.canon(self.target[q]) == self.canon(exit) and self.canon(exit) not in self.far
                                                         for q in range(j, t) if q in self.target): els = hi
        end_goto = self.goto_behind_if(j, t, ctx)
        if end_goto is not None: els, end = None, t
        self.region(j, end, ctx, end_goto or els or (t if t != hi else exit))
        self.flush_soft()
        if end_goto is not None: self.out.append(('goto', end_goto)); self.labels.add(end_goto)
        then, rt = self.out, self.r
        self.out = []; self.r = dict(r0); self.fresh = set()
        if els:
            self.region(t, els, ctx, els if els != hi else exit); self.flush_soft()
        other, re_ = self.out, self.r
        self.out = save
        nt, ne = [s for s in then], [s for s in other]
        merged = {}
        for r in set(rt) & set(re_):
            merged[r] = rt[r] if rt[r] == re_[r] else ('sel', cond, rt[r], re_[r])
        if not nt and not ne:
            self.r = merged; self.fresh = set(merged)
            self.pending = []
            return els or t
        self.r = {k: v for k, v in merged.items()}
        self.fresh = set()
        if not other and last > j and self.isfar(last) and self.target[last] in self.relays and any(t == self.target[last] and self.code[q][1] != 'b' for q, t in self.target.items()):
            other = [('rest',)]    # its goto shares the collected jump with a later one: what follows is the else part
        r = self.raw.get(j - 1)
        if then and not other and els is None and r is not None and self.code[r][1] == 'nop' and self.raw.get(r - 1) == r + 1 and self.code[r - 1][1] == 'b' \
           and any(k == 'cont' and (self.canon(v) == self.canon(r + 1) or r < v < r + 6 and not any(q in self.raw for q in range(r + 1, v))) for k, v in ctx):
            if then[-1] == ('continue',): then.pop()    # 'if (!a) continue;' keeps a nop of its own
            self.out += [('if', self.neg(cond), [('continue',)], []), *then]
            return t
        own = other and self.ends_in_switch(other) and self.code[els - 2][1] != 'nop'    # the nop is that switch's
        self.out.append(els and then and other and not own and self.last_break(els, last) and self.one_case(cond, then, other) or ('if', cond, then, other))
        return els or t
    @staticmethod
    def one_case(cond, then, other):
        """The switch of one case that 'if (x == 1) {...} else {...}' also is, or None."""
        if cond[:2] != ('cmp', '==') or cond[3][0] != 'c' or cond[4] == 'f' or any(k in ('break', 'continue') for k, *_ in then + other): return None
        ends = [b if b[-1][0] in ('ret', 'goto') else [*b, ('break',)] for b in (then, other)]
        return 'switch', cond[2], [([cond[3][1]], False, ends[0]), ([], True, ends[1])]
    def last_arm(self, body):
        """Gives the 'break;' of the nop in front of the function's own to the switch the body ends with; False if there is none."""
        while body and body[-1][0] == 'if' and body[-1][3]:
            if (inner := body[-1][3][-1])[0] != 'switch' and not (inner[0] == 'if' and inner[3]):
                if made := self.one_case(*body[-1][1:]): body[-1] = made
                return made is not None
            body = body[-1][3]
        if not body or body[-1][0] != 'switch' or not isinstance(body[-1][2][-1][0], Last): return False
        arms = body[-1][2]
        arms[-1] = (list(arms[-1][0]), *arms[-1][1:])
        return True
    def last_break(self, els, last):
        """Whether the else part ends on a nop no jump leads to: 'default: ...; break;' of a switch with one case."""
        n = (self.raw[last] if last in self.raw and self.raw[last] <= els else els) - 1
        return self.code[n][1] == 'nop' and self.code[n][0] not in self.pools and n not in self.raw.values() and self.code[n - 1][1] not in ('b', 'nop')
    @staticmethod
    def ends_in_switch(b):
        """Whether the last code of a block is a switch, in an else part or not."""
        while b and b[-1][0] == 'if': b = b[-1][3] or b[-1][2]
        return bool(b) and b[-1][0] == 'switch'
    def goto_behind_if(self, j, t, ctx):
        """The label, when the block j..t ends with an if and a goto: only that if's jumps go to the nop before the label."""
        if self.sources is None:
            self.sources = {}
            for q, v in self.raw.items(): self.sources.setdefault(v, []).append(q)
            self.sends = [p for p, x in enumerate(self.code) if x[1] == 'blx']
        n = bisect.bisect_left(self.sends, t)
        send = self.sends[n - 1] if n else -1    # the last one before t
        for r in {self.raw[q] for q in range(j, t) if q in self.raw and self.raw[q] > t}:
            if self.code[r][1] != 'nop' or self.code[r - 1][1] != 'b' or r + 1 >= self.epi: continue
            users = self.sources[r]
            if any(j <= q <= send for q in users): continue    # MSG_SEND's own nop
            if not any(k == 'break' and self.canon(v) == r + 1 for k, v in ctx) and all(j <= q < t for q in users) \
               and sum(self.code[q][1] == 'b' for q in self.sources.get(r + 1, [])) > 1: return r + 1
        return None
    def leaves(self, j, t):
        q = t - 1
        while q > j and self.code[q][1] == 'nop': q -= 1
        return self.code[q][1] == 'b'
    def inlined(self, e, start):
        """e with the loads from struct results stored since out[start:] put in as call().field; None if something else is there."""
        new = self.out[start:]
        if not new or any(x[0] != 'sretcall' or x[1][0] != 'fp' for x in new): return None
        used = set()
        def sub(x):
            if isinstance(x, tuple) and x:
                if x[0] == 'ld' and x[1][0] == 'fp':
                    for q, n in enumerate(new):
                        z = self.calls[n[2][1]][1].size
                        if z <= 16 or n[1][1] in self.noinline or self.calls[n[2][1]][1].name == 'CmdSyncRecv_t': continue
                        if n[1][1] <= x[1][1] < n[1][1] + z: used.add(q); self.inl.add((n[1][1], z)); return ('fld', n[2], x[1][1] - n[1][1], x[2], x[3])
                return tuple(sub(y) for y in x)
            return x
        e = sub(e)
        return e if len(used) == len(new) else None
    def flush_soft(self):
        # calls held only in registers across a join are values (ternaries); keep them there
        held = set()
        for r in ('r3', 'r2', 's15', 'd16'):
            if r in self.r: self.used_calls(self.r[r], held)
        for n in list(self.pending):
            if n not in held: self.out.append(('expr', ('call', n)))
        self.pending = []
    def reduce(self, ch):
        again = True
        while again and len(ch) > 1:
            again = False
            for x in range(len(ch) - 1):
                (c1, j1, _), (c2, j2, f2) = ch[x], ch[x + 1]
                if j1 == j2: ch[x:x + 2] = [[('and', c1, c2), j1, f2]]; again = True; break
                if j1 == f2: ch[x:x + 2] = [[('or', self.neg(c1), c2), j2, f2]]; again = True; break
        return ch
    def may_merge(self, ch, k, hi):
        # an unmerged node must jump forward past the next node, close by
        return all(k < n[1] <= hi and n[1] - k < 40 for n in ch[:-1]) and any(n[1] != ch[-1][1] for n in ch[:-1]) and self.cond_follows(k + 1, max(n[1] for n in ch[:-1] if n[1] - k < 40))
    def cond_follows(self, j, until):
        n = 0
        while j < until and n < 30:
            if j in self.target: return self.code[j][1] != 'b'
            if self.code[j][1] in ('str', 'strb', 'strd'): return False
            j += 1; n += 1
        return False
    def switch_tree(self, i, hi, ctx):
        """cmp r,#k / bcc ... chains on one register without a reload: gcc's compare tree of a switch."""
        if not (self.cond and self.cond[0] == 'i' and self.cond[2][0] == 'c'): return None
        val = self.cond[1]
        j = i
        # find the extent: instructions are only cmp / b* / movw / movt on the same register
        same = set()
        q = i - 2
        while q >= 0 and i - q < 7 and self.code[q][1] in ('ldr', 'ldrb', 'ldrsb', 'sub', 'add', 'ldrh', 'movw') and q not in self.target:
            if self.code[q][1] != 'movw': same.add(self.code[q][1:])
            elif q != i - 2: break
            q -= 1
        def is_tree(j):
            op, arg = self.code[j][1], self.code[j][2]
            return (op, arg) in same or op in ('cmp', 'cmn', 'movw', 'movt', 'nop') or op == 'mov' and '#' in arg or j in self.target or nested and (less(j) or op == 'ldrls' and self.code[j][0] in self.tables)
        # a node of a tree can be a range ('sub; cmp; bhi') or a table of its own
        nested = same and all(op.startswith('ldr') for op, _ in same)
        def less(j): return self.code[j][1] == 'sub' and re.match(rf'{treg}, {treg}, #', self.code[j][2])
        cmps = 0
        treg = self.code[i - 1][2].split(',')[0] if self.code[i - 1][1] in ('cmp', 'cmn') else None
        j = i + 1
        while j < hi and is_tree(j):
            op, arg = self.code[j][1], self.code[j][2]
            if op in ('cmp', 'cmn'):
                if arg.split(',')[0] != treg: break
                cmps += 1
            if op in ('mov', 'movw', 'movt') and arg.split(',')[0] == treg and (op, arg) not in same: break
            j += 1
        # the tree must end with 'b default'
        last = j - 1
        while last > i and last not in self.target: last -= 1
        if last > i and self.code[last][1] == 'bne' and self.code[i][1] in ('beq', 'bgt', 'bhi') and any(self.code[q][1] == 'beq' and self.target[q] > last + 1 for q in range(i, last) if q in self.target): pass
        elif last > i and (self.code[last][1] != 'b' or self.code[last][0] % 4 or self.code[self.target[last]][0] % 4):
            return None    # restore_order made that jump
        if last <= i or cmps == 0 and self.code[i][1] != 'beq': return None
        # 'cmp; beq X; b D' is a switch with one case
        if cmps == 0 and not (self.code[last][1] == 'b' and last == i + 1 and self.target.get(i + 1, 0) > i): return None
        tree = range(i - 1, last + 1)
        def walk(v):
            pc = i - 1; regs = {}
            cur = None; held = v
            for _ in range(400):
                if pc > last or pc < i - 1: return pc
                op, arg = self.code[pc][1], self.code[pc][2]
                if op in ('cmp', 'cmn'):
                    x = arg.split(', ')[1]
                    k = int(x[1:], 0) if x[0] == '#' else regs.get(x, self.r.get(x, (0, 0))[1])
                    cur = k if op == 'cmp' else -k & 0xffffffff
                elif nested and (op, arg) in same: held = v
                elif nested and less(pc): held = held - int(arg.split('#')[1], 0) & 0xffffffff
                elif op == 'ldrls':
                    if held & 0xffffffff <= cur: pc = self.idx.get(self.tables[self.code[pc][0]][held & 0xffffffff], self.epi); continue
                elif op in ('mov', 'movw'): regs[arg.split(', ')[0]] = int(arg.split('#')[1], 0)
                elif op == 'movt': r = arg.split(', ')[0]; regs[r] = regs[r] & 0xffff | int(arg.split('#')[1], 0) << 16
                elif op == 'b': pc = self.target[pc]; continue
                elif pc in self.target:
                    o, u = CC[op[1:]]
                    x, y = (held & 0xffffffff, cur & 0xffffffff) if u else (sgn(held & 0xffffffff), sgn(cur & 0xffffffff))
                    if {'==': x == y, '!=': x != y, '<': x < y, '<=': x <= y, '>': x > y, '>=': x >= y}[o]: pc = self.target[pc]; continue
                pc += 1
            return None
        ks = set()
        regs = {}; off = 0
        for pc in tree:
            op, arg = self.code[pc][1], self.code[pc][2]
            if nested and (op, arg) in same: off = 0
            if nested and less(pc): off += int(arg.split('#')[1], 0); ks |= {off - 1, off}
            if op == 'ldrls': ks |= set(range(off, off + len(self.tables[self.code[pc][0]])))
            if op in ('mov', 'movw'): regs[arg.split(', ')[0]] = int(arg.split('#')[1], 0)
            if op == 'movt': r = arg.split(', ')[0]; regs[r] = regs[r] & 0xffff | int(arg.split('#')[1], 0) << 16
            if op in ('cmp', 'cmn'):
                x = arg.split(', ')[1]; k = int(x[1:], 0) if x[0] == '#' else regs.get(x, self.r.get(x, (0, 0))[1])
                k = (k if op == 'cmp' else -k) + off
                ks |= {k - 1, k, k + 1}
        extra = max(ks) + 1000
        default = walk(extra)
        cases = {k: walk(k) for k in ks}
        cases = {k: t for k, t in cases.items() if t != default}
        if not cases or any(t is None or t <= last for t in cases.values()): return None
        # ranges between compared keys
        ko = sorted(ks)
        for x, y in zip(ko, ko[1:]):
            if y - x > 1:
                t = walk(x + 1)
                if t != default:
                    if y - x < 64:
                        for q in range(x + 1, y): cases[q] = walk(q)
        self.flush(val); self.away, self.astray = self.raw.get(last), last
        res = self.switch(val, cases, last + 1 if default is None else default, last + 1, hi, ctx)    # none: it goes on right behind
        order = [k for q in tree if self.code[q][1] == 'cmp' and (k := re.search(r'#(\d+)$', self.code[q][2]))]
        first = [int(k[1]) for k in order]    # of 0, 1, 2 an unsigned value is held against 1, 0, 2, a signed one against 1, 2, 0
        self.out[-1] += (any(self.code[q][1] in ('bhi', 'bcc', 'bls', 'bcs') and not (nested and less(q - 2)) for q in tree) or first[:3] == [1, 0, 2],)
        return res
    def table_switch(self, i, hi, ctx):
        val = self.cond[1]
        a = self.code[i][0]
        base = 0
        while val[0] == 'b' and val[1] in '+-' and val[3][0] == 'c': base += val[3][1] if val[1] == '-' else -sgn(val[3][1]); val = val[2]
        default = self.target.get(i + 1, i + 2); self.away, self.astray = self.raw.get(i + 1), i + 1
        cases = {base + k: self.idx.get(t, self.epi) for k, t in enumerate(self.tables[a])}    # a 'break' of gcc's own behind the end
        kept = {k: t for k, t in cases.items() if self.skipnop(t) != default}
        # 'case 1002: break;': a place of its own, or no more to see of it than that the table begins or ends with it
        idle = [k for k, t in cases.items() if k not in kept and (t != self.raw.get(i + 1) or k in (min(cases), max(cases)))]
        if default < i:    # the switch ends its loop's body: what leaves it goes back to the head
            default = hi; self.away = None
        self.flush(val)
        out = self.switch(val, kept, default, i + 2, hi, ctx)
        arms = next(s for s in reversed(self.out) if s[0] == 'switch')[2]
        if idle and not kept: arms[:] = [(idle, False, [('break',)])]
        for t in sorted({cases[k] for k in idle} if kept else (), reverse=True):    # one statement for each place
            some = [k for k in idle if cases[k] == t]
            arms.insert(len(arms) - (not arms[-1][0]) if min(some) > max(kept) else 0, (some, False, [('break',)]))
        return out
    def switch(self, val, cases, default, first, hi, ctx):
        cases = cases or {0: default}
        starts = sorted(set(cases.values()) | {default})
        # the nop between the last case's jump and its goal is a 'default: break;'
        empty = self.away is not None and self.code[self.away][1] == 'nop' and self.code[self.away - 1][1] == 'b' and self.raw.get(self.away - 1) == self.away + 1
        place = self.stub.get(self.code[self.astray][0])    # or gcc's own place for that 'break' behind the function's end
        empty = empty or place is not None and sum(s == place for s in self.stub.values()) == 1
        lastcase = max(set(cases.values()))
        # the break target: where jumps from the case bodies meet
        votes = {}
        for s0 in starts[1:] + [hi]:
            q = s0 - 1
            while q > first and self.code[q][1] == 'nop': q -= 1
            if self.code[q][1] == 'b' and q in self.target and self.target[q] > lastcase and not (self.target[q] >= self.epi and self.retkind):
                votes[self.target[q]] = votes.get(self.target[q], 0) + (2 if s0 != hi else 1)
        brk = max(votes, key=lambda t: (votes[t], t)) if votes else default
        if default > brk: brk = default
        if brk < lastcase: brk = hi
        behind = brk
        brk = min(brk, hi)
        arms = []
        r0 = dict(self.r)
        save = self.out
        order = [s for s in starts if s < brk]
        for n, s in enumerate(order):
            e = order[n + 1] if n + 1 < len(order) else brk
            self.out = []; self.r = dict(r0); self.fresh = set(); self.pending = []
            self.region(s, e, ctx + [('break', brk)], brk, True)
            self.flush()
            z = e - 1
            while z > s and self.code[z][1] == 'nop': z -= 1
            if self.out and self.out[-1][0] == 'if' and self.code[z][1] == 'b' and self.target.get(z) == brk: self.out.append(('break',))    # behind both ways
            labels = sorted(k for k, t in cases.items() if t == s)
            z = brk - 1 - (brk == self.epi and self.code[brk - 1][1] == 'nop')
            if e == brk and self.code[z][1] in ('bl', 'str', 'strb', 'strh', 'strd', 'vstr', 'blx') and self.out and self.out[-1][0] not in ('break', 'ret', 'goto', 'continue'): labels = Last(labels)
            if self.code[z][1] != 'b' or self.code[z - 1][1] == 'nop' and z - 1 not in self.raw.values(): self.scoped.append(self.out)    # it can be a block with a buffer: gcc leaves one through a nop
            arms.append((labels, s == default, self.out))
        if empty and not any(d for _, d, _ in arms):
            if arms and (not arms[-1][2] or arms[-1][2][-1][0] not in ('break', 'ret', 'goto', 'continue')): arms[-1][2].append(('break',))
            arms.append(([], True, [('break',)]))
        for t in sorted({t for t in cases.values() if t >= brk and t != default}, reverse=True):    # 'case 1002: break;' with a place behind the switch
            some = sorted(k for k, to in cases.items() if to == t); shown = [k for ks, _, _ in arms for k in ks]
            arms.insert(len(arms) - (not arms[-1][0]) if shown and min(some) > max(shown) else 0, (some, False, [('break',)]))
        self.out = save
        self.r = {k: v for k, v in r0.items() if k in ('fp', 'sp')}
        self.fresh = set()
        self.out.append(('switch', val, arms))
        if behind > hi and self.canon(behind) != self.canon(hi) and any(k == 'break' and self.canon(v) == self.canon(behind) for k, v in ctx):
            self.out.append(('break',))    # the outer switch's own, behind this one
        return brk

    # ---- types and text
    def local(self, off):
        """The local that holds frame offset off: (start, name, T)."""
        for s, (n, t) in self.env.items():
            if s <= off < s + max(t.size, 1): return s, n, t
        for s, (n, t) in self.locals.items():
            if s <= off < s + max(t.size, 1): return s, n, t
        return None
    def autolocal(self, off, size, kind, hint=None):
        l = self.local(off)
        if l: return l
        th = getattr(self, 'thint', {}).get(off) or self.early.get(off)
        if th and th.size == size: hint = th
        if hint and hint.size == size and hint.kind in ('ptr', 'int', 'float'): t = hint
        elif kind == 'f': t = C.FLOAT if size == 4 else C.DOUBLE
        else: t = {1: C.CHAR, 2: C.SHORT, 4: C.INT, 8: self.stamps}.get(size) or C.arr(C.CHAR, size)
        name = getattr(self, 'nhint', {}).get(off) or (f'v{-off:x}' if off < 0 else f'arg{off:x}')
        if off in self.hints and self.hints[off][1].size == size: name, t = self.hints[off]
        used = {n for n, _ in self.locals.values()} | getattr(self, 'used', set())
        b, q = name, 2
        while name in used: name = f'{b}{q}'; q += 1
        if off in self.params: name = 'p_' + self.params[off][0]
        self.locals[off] = (name, t); self.order.append(off); self.auto[off] = 1
        return off, name, t
    def typeof(self, e):
        return self.text(e)[1]
    def terms(self, e):
        """e as (constant, [(expr, factor)])."""
        if e[0] == 'c': return sgn(e[1]), []
        if e[0] == 'mul':
            k, ts = self.terms(e[1])
            if (k or len(ts) > 1) and ts: return k * e[2], [(x, f * e[2]) for x, f in ts]
            return 0, [(e[1], e[2])]
        if e[0] == 'b' and e[1] == '+':
            a, x = self.terms(e[2]); b, y = self.terms(e[3]); return a + b, x + y
        if e[0] == 'b' and e[1] == '-' and e[3][0] == 'c': a, x = self.terms(e[2]); return a - sgn(e[3][1]), x
        if e[0] == 'fp': return e[1], [(('fp', 0), 1)]
        return 0, [(e, 1)]
    def place(self, addr, size, kind, hint=None):
        """addr -> (text of the lvalue there, T). size None: any (address-of)."""
        k, ts = self.terms(addr)
        if (('fp', 0), 1) in ts:
            ts = [t for t in ts if t != (('fp', 0), 1)]
            if ts and size is None: l = self.local(k)
            else: l = self.local(k) or (self.autolocal(k, size, kind, hint) if size else None)
            if l is None:
                l = self.autolocal(k, 1, 'u')
            return self.path(l[1], l[2], k - l[0], ts, size, 9)
        for n, (x, f) in enumerate(ts):
            if f != 1: continue
            tx, t = self.text(x)
            if t.kind == 'ptr' and (t.to.kind != 'void'):
                rest = ts[:n] + ts[n + 1:]
                return self.deref(x, t, k, rest, size)
        if not ts:
            g = SYM.glob(k & 0xffffffff)
            if g: return self.path(g[1], g[2], (k & 0xffffffff) - g[0], [], size, 9)
        # array of globals indexed
        if k and ts:
            g = SYM.glob(k & 0xffffffff)
            if g: return self.path(g[1], g[2], (k & 0xffffffff) - g[0], ts, size, 9)
        tn = {1: 'unsigned char', 2: 'unsigned short', 4: 'int', 8: 'long long', None: 'char'}.get(size, 'char')
        if kind == 'f': tn = 'float' if size == 4 else 'double'
        return f'*({tn} *)({self.text(addr)[0]})', TY.parse(tn + ' x')[1]
    def deref(self, x, t, k, rest, size):
        base = self.text(x, 9)[0]
        to = t.to
        if to.kind == 'struct' and to.size:
            i = [r for r in rest if r[1] % to.size == 0]
            if i:
                rest = [r for r in rest if r not in i]
                idx = ' + '.join(self.text(mul(e, f // to.size) if f != to.size else e)[0] for e, f in i)
                return self.path(f'{base}[{idx}]', to, k, rest, size, 9)
            if k >= to.size or k < 0:
                return self.path(f'{base}[{k // to.size}]', to, k % to.size, rest, size, 9)
            if not k and not rest and (size is None or size == to.size): return f'*{base}', to
            return self.path(base, to, k, rest, size, 9, '->')
        es = to.size or 1
        if to.kind == 'struct': return f'*(int *)((char *){base} + {k:#x})' + ''.join(f' + {self.text(e)[0]}*{f}' for e, f in rest), C.INT
        if k % es == 0 and all(f % es == 0 for _, f in rest):
            if size is not None and size != es and to.kind != 'arr':
                return f'*({ {1: "char", 2: "short", 4: "int", 8: "double"}.get(size, "?")} *)({base} + {k // es})', {1: C.CHAR, 2: C.SHORT, 4: C.INT, 8: C.DOUBLE}.get(size, C.INT)
            idx = [self.text(e, 5)[0] if f == es else self.text(mul(e, f // es))[0] for e, f in rest]
            if k or not idx: idx.append(str(k // es))
            s = ' + '.join(idx).replace('+ -', '- ')
            if s == '0' and to.kind != 'arr': return f'*{base}', to
            r = f'{base}[{s}]'
            return self.path(r, to, 0, [], size, 9) if to.kind == 'arr' else (r, to)
        return f'*(int *)((char *){base} + {k:#x})', C.INT
    def path(self, text, t, off, ts, size, prec, sep='.'):
        if t.kind == 'struct' and t.size and not (size == t.size and off == 0 and not ts and len(t.fields) != 1) and (off or ts or size is not None):
            for fo, fn, ft in t.fields:
                if fo <= off < fo + max(ft.size, 1):
                    if ts and ft.kind != 'arr' and not (ft.kind == 'struct' and ft.size):    # values[n - 1]
                        near = [f for f in t.fields if f[2].kind == 'arr' and off < f[0] <= off + 2 * f[2].to.size and (f[0] - off) % f[2].to.size == 0 and any(x[1] % f[2].to.size == 0 for x in ts)]
                        if near: return self.path(f'{text}{sep}{near[0][1]}', near[0][2], off - near[0][0], ts, size, 9)
                    if not fn: return self.path(text, ft, off - fo, ts, size, 9, sep)
                    return self.path(f'{text}{sep}{fn}', ft, off - fo, ts, size, 9)
            return f'{text}{sep}hole_{off:x}', C.INT
        if t.kind == 'struct': return (f'*{text}' if sep == '->' else text), t
        if t.kind == 'arr' and not (size is None and off == 0 and not ts):
            es = t.to.size
            i = [r for r in ts if es and r[1] % es == 0]
            rest = [r for r in ts if r not in i]
            idx = [self.text(e, 5)[0] if f == es else self.text(mul(e, f // es))[0] for e, f in i]
            q = off // es if es else 0
            if q or not idx: idx.append(str(q))
            return self.path(f"{text}[{' + '.join(idx).replace('+ -', '- ')}]", t.to, off - q * es, rest, size, 9)
        if ts or off: return f'{text}/*+{off:#x}{"".join(" +" + self.text(e)[0] + "*" + str(f) for e, f in ts)}*/', t
        return text, t
    def addrof(self, addr):
        p, t = self.place(addr, None, 'u')
        if t.kind == 'arr': return p, C.ptr(t.to)
        if p.endswith('[0]') and not p.endswith('->[0]') and t.kind != 'arr':
            return p[:-3], C.ptr(t)
        if p.startswith('*') and '(' not in p[:2]: return p[1:], C.ptr(t)
        return '&' + p, C.ptr(t)
    def paren(self, s, p, need): return f'({s})' if p < need else s
    PREC = {'*': 8, '/': 8, '%': 8, '/u': 8, '+': 7, '-': 7, '<<': 6, '>>': 6, '>>u': 6, '<': 5, '>': 5, '&': 3.5, '&~': 3.5, '^': 3.2, '|': 3, '-*': 8}
    def text(self, e, need=0, hint=None):
        """(C text, T) of a value."""
        s, t, p = self.text_(e, hint)
        return (f'({s})' if p < need else s), t
    def char_arguments(self, name, args):
        """Which arguments of a call are characters: what '%c' prints, what strchr looks for."""
        if name in ('strchr', 'strrchr'): return {1}
        form = {'printf': 0, 'sprintf': 1, 'fprintf': 1, 'snprintf': 2, 'logcImpl': 2}.get(name) if isinstance(name, str) else None
        if form is None or form >= len(args) or args[form][0] != 'c': return set()
        kinds = re.findall(r'%(?:%|[-+ #0]*(\*)?\d*(?:\.(?:\d+|(\*))?)?(?:hh|h|ll|l|z)?([a-zA-Z]))', cstring(args[form][1]) or '')
        flat = [k for *stars, k in kinds if k for k in [*filter(None, stars), k]]
        return {form + 1 + n for n, k in enumerate(flat) if k == 'c'}
    def coerce(self, e, t):
        if t is not None and t.kind == 'int' and t.size < 4: e = self.widened(e, t.size)
        s, f = self.text(e, 0, t)
        if t is not None and t.kind == f.kind == 'ptr' and t.to.name == 'char' and f.to.kind == 'struct' and f.to.fields and f.to.fields[0][2].kind == 'arr' and e[0] in ('ld', 'fp'):
            return f'{s[1:]}.{f.to.fields[0][1]}' if s[:1] == '&' else f'{s}->{f.to.fields[0][1]}'
        if t is not None and t.kind == f.kind == 'ptr' and f.to.kind == 'struct' and t.to.kind in ('int', 'float') and t.to.size > 1 and s[:1] == '&':
            return '&' + self.place(e, t.to.size, 'u')[0]
        if t is not None and t.kind == 'ptr' and f.kind == 'ptr' and t.to.size == 1 and f.to.size == 1 and t.to.kind == 'int' and f.to.kind == 'int' and s != 'NULL':
            if (t.to.name == 'char') != (f.to.name == 'char'): return f'({t.decl("").strip()})' + self.text(e, 9, t)[0]
        return s
    def text_(self, e, hint=None):
        k = e[0]
        if self.negated(e):    # !x of a bool, for a bool
            s, _, rank = self.text_(self.truth(e[2][2][2]) or e[2][2][2])
            return f'!{s if rank >= 9 else f"({s})"}', C.BUILTIN['bool'], 9
        if k == 'c':
            v = e[1]
            if hint is not None and (named := lvgl.word(hint.name, v)): return named, hint, 10
            if hint is not None and hint.kind == 'ptr' and v == 0: return 'NULL', hint, 10
            if hint is not None and hint.kind == 'float' and hint.size == 4: return repr(struct.unpack('<f', struct.pack('<I', v))[0]) + 'f', hint, 10
            if hint is not None and hint.kind == 'int' and RODATA[3] <= v < RODATA[3] + RODATA[5] and cstring(v) and cstring(v).isprintable() and v % 4 == 0 and len(cstring(v)) > 1: return cquote(cstring(v)), C.ptr(C.CHAR), 10
            if LOADED[0] <= v < LOADED[1] and not (hint is not None and hint.kind == 'int'):
                s, g = cstring(v), SYM.glob(v)
                if s is not None and g is None and (hint is None or hint.kind == 'ptr'): return cquote(s), C.ptr(C.CHAR), 10
                if v in SYM.plt: return SYM.plt[v], C.ptr(C.VOID), 10
                if g: s, t = self.addrof(e) if g[2].kind != 'func' else (g[1], C.ptr(g[2])); return s, t, 9
                if v in SYM.names:
                    cast = '(void *)' if v in SYM.funcs and SYM.funcs[v].ret.kind != 'void' and hint is not None and hint.kind == 'ptr' and hint.to.kind == 'func' and hint.to.to.kind == 'void' else ''
                    return cast + SYM.names[v], C.ptr(C.VOID), 10
                if v in STARTS: return f'Fn{v:x}', C.ptr(C.VOID), 10
            if hint is not None and hint.kind == 'int' and hint.name == 'char' and v in (10, 13): return {10: "'\\n'", 13: "'\\r'"}[v], hint, 10
            if hint is not None and hint.kind == 'int' and hint.name == 'char' and 32 <= v < 127: return f"'{chr(v)}'".replace("'''", "'\\''").replace("'\\'", "'\\\\'") if chr(v) != "'" else "'\\''", hint, 10
            if hint is not None and not hint.signed and hint.kind == 'int': return str(v), hint, 10
            return str(sgn(v)), C.INT, 10
        if k == 'mask': return f'{e[1]:#x}', C.UINT, 10
        if k == 'fc':
            v = e[1]; s = repr(v)
            if hint is not None and hint.size == 4:
                s = next(x for x in (f'{v:.{n}g}' for n in range(1, 12)) if struct.pack('<f', float(x)) == struct.pack('<f', v))
                if 'e' in s and 1e-3 <= abs(v) < 1e9: s = f'{float(s):.1f}' if float(s) == int(float(s)) else repr(float(s))
                if not re.search(r'[.e]', s): s += '.0'
                return s + 'f', C.FLOAT, 10
            return s, C.DOUBLE, 10
        if k == 'zero': return '0.0', C.DOUBLE, 10
        if k == 'c64':
            if hint is not None and hint.kind == 'float': return repr(struct.unpack('<d', struct.pack('<Q', e[1]))[0]), C.DOUBLE, 10
            v = e[1]; v = v - (1 << 64) if v >> 63 else v
            return str(v), C.LL, 10
        if k in ('fp',) : s, t = self.addrof(e); return s, t, 9
        if k == 'sp': return f'SP{e[1]}', C.INT, 10
        if k == 'ld':
            s, t = self.place(e[1], e[2], e[3], hint if e[1][0] != 'fp' else None)
            if t.kind == 'arr': s = f'*{s}'; t = t.to
            return s, t, 10 if s[0] != '*' else 9
        if k == 'old': s, t, p = self.text_(e[1]); return f'OLD({s})', t, 10
        if k == 'chr': return self.text_(('ld', e[1], 1, 'u'), hint)
        if k == 'fld':
            f, t = self.text(e[1])
            p, ft = self.path(f, t, e[2], list(e[5:]), e[3], 9)
            return p, ft, 10
        if k == 'call':
            name, ret, args, sig = self.calls[e[1]]
            if isinstance(name, tuple): name = self.text(name[1], 9)[0]
            parts, chars = [], self.char_arguments(name, args)
            for n, a in enumerate(args):
                if a[0] == 'c' and (name, n) in ENUMS and a[1] in ENUMS[name, n]: parts.append(ENUMS[name, n][a[1]]); continue
                if a[0] == 'sret': continue
                if name == 'json_object_is_type' and n == 1 and a[0] == 'c':
                    parts.append('json_type_' + ['null', 'boolean', 'double', 'int', 'object', 'array', 'string'][a[1]]); continue
                t = sig[n - (args[0][0] == 'sret')][1] if sig and n - (args[0][0] == 'sret') < len(sig) else None
                if a[0] == 'byval':
                    parts.append(self.place(a[1][1], a[2].size, 'u')[0] if a[1][0] == 'ld' else self.text(a[1])[0] if a[1][0] == 'call' else f'BYVAL({self.text(a[1])[0]})'); continue
                if a[0] == 'c' and (named := name == 'lv_color_hex' and f'0x{a[1]:06X}'):
                    parts.append(named); continue
                parts.append(self.coerce(a, C.CHAR if n in chars else t))
                if ((e[1], n) in self.plus or a in self.sums) and (m := re.fullmatch(r'(\(char \*\))?&(\w+|\w+->\w+)\[(\w+)\]', parts[-1])): parts[-1] = f'{m[1] or ""}{m[2]} + {m[3]}'
                if name.startswith('PrintControlQueueRequest') and n == 3 and a[0] == 'c' and a[1] in ORIGIN: parts[-1] = 'MSG_ORIGIN_' + ORIGIN[a[1]]
            return f"{name}({', '.join(parts)})", ret, 10
        if k == 'b':
            o = e[1]
            if o in ('+', '-') and not (self.isfloat(e[2]) or self.isfloat(e[3])):
                kk, ts = self.terms(e)
                for x, f in ts if ts != [(e, 1)] else []:
                    if f == 1:
                        t = self.text(x)[1] if x != ('fp', 0) else C.ptr(C.VOID)
                        if x == ('fp', 0) or t.kind == 'ptr' and t.to.kind != 'void' and o == '+':
                            if x == ('fp', 0) or t.to.kind == 'struct' or len(ts) > 1 or kk: s, t = self.addrof(e); return s, t, 9
                if len(ts) >= 1 and SYM.glob(kk & 0xffffffff) and kk > 0x18000: s, t = self.addrof(e); return s, t, 9
            if o in ('+', '-') and e[3][0] == 'c' and sgn(e[3][1]) < 0:
                o = '-' if o == '+' else '+'; e = ('b', o, e[2], c(-e[3][1]))
            p = self.PREC[o]
            h = C.FLOAT if any(self.isfloat(x) and self.typeof(x).size == 4 and x[0] != 'fc' for x in e[2:4]) else None
            x, y = e[2:4]
            if y[0] == 'cv' and y[1] is C.LL and self.typeof(x).size == 8: y = y[2]
            if x[0] == 'cv' and x[1] is C.LL and self.typeof(y).size == 8: x = x[2]
            a, ta = self.text(x, p, h); b, tb = self.text(y, p + 1, h)
            if o in ('>>u', '/u'):
                o = o[:-1]
                if ta.signed: a = '(unsigned int)' + self.text(e[2], 9)[0]
                return f'{a} {o} {b}', C.UINT, p
            t = ta if ta.kind == 'float' or ta.kind == 'ptr' else tb if tb.kind in ('float', 'ptr') else ta if ta.size == 8 else tb if tb.size == 8 else C.UINT if not (ta.signed and tb.signed) and ta.size == 4 and tb.size == 4 and 'c' not in (e[3][0],) else ta if ta.size == 4 else C.INT
            return f'{a} {o} {b}', t, p
        if k == 'mul':
            a, t = self.text(e[1], 8); return f'{a} * {e[2]}', t, 8
        if k == 'u':
            if e[1] in ('fabs', 'sqrt'): return f'{e[1]}({self.text(e[2])[0]})', self.typeof(e[2]), 10
            s, t = self.text(e[2], 9); return e[1] + s, (C.INT if e[1] == '!' else t), 9
        if k == 'cv':
            t = self.stamps if e[1] is C.LL else e[1]
            s, f = self.text(e[2], 9)
            if t.name == 'double' and f.name == 'float' or f.name == t.name: return s, t, 9 if s[0] in '*&(' else 10
            return f'({t.name}){s}', t, 9
        if k == 'cmp':
            o = e[1]
            if e[2][0] == 'chr' and e[3] == c(0) and (e[2][1][0] == 'fp' or self.place(e[2][1], None, 'u')[1].kind == 'arr'): return f'strlen({self.text(e[2][1])[0]}) {o} 0', C.INT, 5    # gcc looks at the first letter alone
            if e[4] == 'f':
                neg = o[0] == '!' and o != '!='
                x, tx = self.text(e[2], 5); y, ty = self.text(e[3], 6, tx)
                s = f'{x} {o[1:] if neg else o} {y}'
                return (f'!({s})', C.INT, 9) if neg else (s, C.INT, 5)

            if e[2][0] == 'u' and e[2][1] == '!' and e[3] == c(0): return self.text_(e[2] if o == '!=' else e[2][2])
            x, tx = self.text(e[2], 5); y, ty = self.text(e[3], 6, tx)
            if e[4] and tx.signed and ty.signed and tx.kind == 'int': x = '(unsigned int)' + self.text(e[2], 9)[0]
            if o not in ('==', '!=') and tx.kind == ty.kind == 'int' and tx.size == ty.size == 4 and tx.signed != ty.signed:
                a, b = (e[2], x), (e[3], y)
                if tx.signed and e[2][0] != 'c': x = ('(size_t)' + self.text(e[2], 9)[0]) if e[4] else x
                elif ty.signed and e[3][0] != 'c': y = ('(size_t)' + self.text(e[3], 9)[0]) if e[4] else y
                if not e[4]:
                    if not tx.signed: x = '(int)' + self.text(e[2], 9)[0]
                    if not ty.signed: y = '(int)' + self.text(e[3], 9)[0]
            if e[3] == c(0) and e[2][0] in ('sel',) : return (x, C.INT, 9) if o == '!=' else (f'!({x})', C.INT, 9)

            if e[3] == c(0) and o in ('==', '!=') and (tx.name == 'bool' or tx.name == 'protobuf_c_boolean' or e[2][0] == 'call' and self.calls[e[2][1]][0] in ('json_object_is_type',)): return ('' if o == '!=' else '!') + self.text(e[2], 9)[0], C.INT, 9
            return f'{x} {o} {y}', C.INT, 5
        if k == 'and': return f'{self.text(e[1], 2)[0]} && {self.text(e[2], 2)[0]}', C.INT, 2
        if k == 'or':
            x, y = (self.text(q, 1)[0] for q in e[1:3])
            x, y = (f'({w})' if q[0] == 'and' else w for w, q in zip((x, y), e[1:3]))
            return f'{x} || {y}', C.INT, 1
        if k == 'not': return f'!({self.text(e[1])[0]})', C.INT, 9
        if k == 'sel':
            if e[2] == c(1) and e[3] == c(0): s, t, p = self.text_(e[1]); return s, C.INT, p
            if e[2] == c(0) and e[3] == c(1): s, t, p = self.text_(self.neg(e[1])); return s, C.INT, p
            a, t = self.text(e[2], 1, hint); b, t2 = self.text(e[3], 0.5, hint if hint else t if t.kind == 'ptr' else None)
            return f'{self.text(e[1], 1)[0]} ? {a} : {b}', t if t.kind != 'int' else t2, 0.5
        if k == 'bits': return self.text_(e[1], hint)
        if k == 'arg': return e[1], C.INT, 10
        if k == 'alloca': return 'ALLOCA', C.ptr(C.CHAR), 10
        if k == 'hi': return f'HI({self.text(e[1])[0]}, {e[2]:#x})', C.INT, 10
        if k == 'uhi': return f'UHI({self.text(e[1])[0]}, {e[2]:#x})', C.INT, 10
        return f'<{" ".join(str(x) if not isinstance(x, tuple) else self.text(x)[0] for x in e)}>', C.INT, 10
    def isfloat(self, e):
        if e[0] == 'fc': return True
        if e[0] == 'ld': return e[3] == 'f'
        if e[0] == 'fld': return e[4] == 'f'
        if e[0] == 'cv': return e[1].kind == 'float'
        if e[0] == 'b': return self.isfloat(e[2]) or self.isfloat(e[3])
        if e[0] == 'call': return self.calls[e[1]][1].kind == 'float'
        if e[0] == 'u': return self.isfloat(e[2])
        return False
    def tables_(self, body):
        """'char *ids[2] = {"a", "b"};' is copied from the read-only data: its type is the argument's it goes to, or its values' own."""
        for s in body:
            if s[0] == 'table':
                to = next((t.to for _, _, args, sig in self.calls.values() for a, (_, t) in zip(args, sig or []) if a == s[1] and t.kind == 'ptr' and t.to.kind != 'void'), None)
                t = to if to is not None and to.size == 4 else C.ptr(C.CHAR) if all(LOADED[0] <= v[1] < LOADED[1] and cstring(v[1]) for v in s[2]) else C.INT
                self.listed[s[1][1]] = (C.arr(t, len(s[2])), 'items')
            for x in self.blocks(s): self.tables_(x)
    def typed_later(self, body, slot):
        """'T x = 0;': the type shows in what is stored there later, or in the argument it goes to as it is."""
        stored, taken = {}, {}
        def walk(b):
            for s in b:
                if s[0] == 'set' and s[1][0] == 'fp' and s[1][1] < 0 and s[2] == 4: stored.setdefault(s[1][1], []).append(s[4])
                for x in self.blocks(s): walk(x)
        walk(body)
        for n, k in sorted(self.asis):
            name, _, args, sig = self.calls.get(n, (None, None, (), None))
            if sig and k < len(args) and k < len(sig) and (off := slot(args[k])) is not None and sig[k][1].kind == 'ptr' and sig[k][1].to.kind != 'void': taken.setdefault(off, sig[k][1])
        given = {}
        for _, (_, _, args, sig) in sorted(self.calls.items()):
            for x, (_, ty) in zip(args, sig or []):
                if (off := slot(x)) is not None and ty.kind == 'ptr' and ty.to.kind == 'struct': given.setdefault(off, ty)
        for off, values in stored.items():    # what malloc gave: a pointer to what the function goes on to fill
            if off in given and off not in self.thint and self.local(off) is None and all(v[0] == 'call' and (r := self.calls[v[1]][1]).kind == 'ptr' and r.to.kind == 'void' or v == c(0) for v in values): self.thint[off] = given[off]
        open_ = [off for off, values in stored.items() if values[0][0] == 'c' and off not in self.thint and off not in self.hints and self.local(off) is None]
        for off in open_ * 2:
            if off in self.thint: continue
            keep = dict(self.locals), list(self.order), dict(self.auto)
            for v in stored[off]:
                if v[0] == 'c' and not SYM.glob(v[1]) or self.isfloat(v): continue
                t = self.typeof(v)
                if v[0] == 'call' and (off, v[1]) in self.copied: t = C.UINT if t.kind == 'int' and t.signed else C.INT
                if t.kind == 'ptr' and t.to.kind != 'void' or t.kind == 'int' and t.size == 4 and not t.signed: self.thint[off] = t; break
            self.locals, self.order, self.auto = keep
            if off in taken: self.thint.setdefault(off, taken[off])
    def as_bool(self, body):
        """Bytes of the stack that are negated as a bool is, or go to a bool argument or a bool result as they are."""
        found, seen = set(), set()
        def byte(e): return e[1][1] if e and e[0] == 'ld' and e[1][0] == 'fp' and e[2] == 1 and e[1][1] not in self.params else None
        def scan(x):
            if not isinstance(x, (tuple, list)): return
            if len(x) == 3 and x[:2] == ('u', '!'): found.add(byte(x[2]))
            if len(x) == 2 and x[0] == 'call' and x[1] in self.calls and x[1] not in seen:
                seen.add(x[1]); _, _, args, sig = self.calls[x[1]]
                for a, (_, t) in zip(args, sig or []):
                    if t.name == 'bool': found.add(byte(a))
                scan(args)
            if len(x) == 2 and x[0] == 'ret' and x[1] and self.ann and self.ann.ret.name == 'bool': found.add(byte(x[1]))
            for y in x: scan(y)
        scan(body)
        return found - {None}
    def emit(self, body, ind=1):
        save = self.env
        self.env = self.envs.get(id(body), save)
        try: return self.emit1(body, ind)
        finally:
            for off, v in self.env.items(): self.seen[v[0]] = v[1]; self.depth[v[0]] = -off
            self.env = save
    def replaced(self, body, old, new):
        """A copy of the statements with one jump put for another; the blocks keep their variables."""
        out = []
        for s in body:
            if s == old: out.append(new); continue
            if s[0] == 'switch': s = (*s[:2], [(k, d, self.replaced(b, old, new)) for k, d, b in s[2]], *s[3:])
            elif self.blocks(s): s = tuple(self.replaced(x, old, new) if isinstance(x, list) else x for x in s)
            out.append(s)
        self.parts.append(out); self.envs[id(out)] = self.envs.get(id(body), self.env)
        return out
    @staticmethod
    def truth(e):
        """What `!= 0` was made of: a value that is no bool where a bool belongs."""
        if e[0] == 'sel' and e[1][:2] == ('cmp', '==') and e[1][3] == ('c', 0) and e[2:] == (('c', 0), ('c', 1)): return e[1][2]
        return None
    @staticmethod
    def negated(e):
        """What 'return !flag;' of a bool function is: the flag against 1, cut down to one bit."""
        return e[0] == 'cv' and e[2][0] == 'b' and e[2][1] == '&' and e[2][3] == c(1) and e[2][2][0] == 'u' and e[2][2][1] == '!'
    def emit1(self, body, ind):
        pad = '    ' * ind
        L = []
        n = 0
        while n < len(body):
            s = body[n]; k = s[0]
            if k == 'set' and n + 1 < len(body) and body[n + 1][0] == 'while' and body[n + 1][2] and not body[n + 1][3]:
                w = body[n + 1]; la = w[2][-1]
                if la[0] == 'set' and la[1] == s[1] and w[1][0] in ('cmp', 'and') and s[1][0] == 'fp' and self.stepped(la)[0] == 'b' and self.stepped(la)[1] in '+-':
                    init = self.assign(s); inc = self.assign(la)
                    L.append(f'{pad}for ({init}; {self.text(w[1])[0]}; {inc}) {{')
                    part = w[2][:-1]
                    if part and part[-1][0] == 'label': part = self.replaced(part[:-1], ('goto', part[-1][1]), ('continue',))
                    self.parts.append(part); self.envs[id(part)] = self.envs.get(id(w[2]), self.env)
                    L += self.emit(part, ind + 1); L.append(pad + '}'); n += 2; continue
            if k in ('zero', 'set'):
                m = self.initrun(body, n)
                if m: L.append(pad + m[0]); n += m[1]; continue
            if k == 'set': L.append(f'{pad}{self.assign(s)};')
            elif k == 'expr' and self.calls[s[1][1]][0] == 'memcpy' and self.calls[s[1][1]][2][0][0] == 'sp': pass
            elif k == 'expr': L.append(f'{pad}{self.text(s[1])[0]};')
            elif k == 'sretcall':
                L.append(f'{pad}{self.place(s[1], None, "u")[0]} = {self.text(s[2])[0]};')
            elif k == 'zero':
                p, t = self.place(s[1], None if self.local(s[1][1] if s[1][0] == 'fp' else 1) else s[2], 'v')
                if p[0] == '*' and t.size == s[2]: L.append(f'{pad}__builtin_memset({p[1:]}, 0, sizeof({p}));'); n += 1; continue
                L.append(f'{pad}{p} = {"0" if t.kind in ("int", "float") else "{0}"};' + ('' if t.size == s[2] else f' /* size {t.size} zeroed {s[2]} */'))
            elif k == 'copy':
                a, b = self.place(s[1], s[3], 'v'), self.place(s[2], s[3], 'v')
                if a[1].size == b[1].size == 1 and s[3] > 1: L.append(f'{pad}memcpy({self.text(s[1])[0]}, {self.text(s[2])[0]}, {s[3]});'); n += 1; continue
                L.append(f'{pad}{a[0]} = {b[0]};' + (f' /* copy {s[3]} */' if a[1].size != s[3] or b[1].size != s[3] else ''))
            elif k == 'chars' and not s[2] and self.place(s[1], None, 'u')[1].kind != 'arr': L.append(f'{pad}{self.assign(("set", s[1], 1, "u", c(0)))};')
            elif k == 'chars': L.append(f'{pad}strcpy({self.place(s[1], None, "u")[0]}, {cquote(s[2])});' if s[4] else f'{pad}{self.place(s[1], None, "u")[0]} = {cquote(s[2])};')
            elif k == 'litinit': L.append(f'{pad}{self.place(s[1], None, "u")[0]} = {cquote(cstring(s[2]))};')
            elif k == 'foreach':
                L.append(f'{pad}json_object_object_foreach({self.text(s[1])[0]}, {self.locals[s[2][1]][0]}, {self.locals[s[3][1]][0]}) {{'); L += self.emit(s[4], ind + 1); L.append(pad + '}')
            elif k == 'table':
                name, t = self.place(s[1], None, 'u'); L.append(f'{pad}{name} = {{{", ".join(self.text(v, 0, t.to)[0] for v in s[2])}}};')
            elif k == 'vla': L.append(f'{pad}char {self.locals[s[1]][0]}[{self.text(s[2])[0]}];')
            elif k == 'lit':
                st = cstring(s[2]); full = s[3] == len(st.encode()) + 1
                ts = self.terms(s[1])[1]
                sl = [x for x, f in ts if x[0] == 'call' and self.calls[x[1]][0] == 'strlen']
                if sl: L.append(f'{pad}strcat({self.text(self.calls[sl[0][1]][2][0])[0]}, {cquote(st)});' + ('' if full else f' /* {s[3]} */'))
                else: L.append(f'{pad}{"strcpy" if full else "LITCOPY"}({self.text(s[1])[0]}, {cquote(st)});' + ('' if full else f' /* {s[3]} */'))
            elif k == 'ret':
                nothing = 'RETURN_NOTHING' if self.ann and self.ann.ret.kind != 'void' else 'return'
                if s[1] and self.negated(s[1]) and self.ann and self.ann.ret.name == 'bool': s = ('ret', s[1][2][2])
                L.append(f'{pad}return {self.text(s[1], 0, self.ann.ret if self.ann else None)[0]};' if s[1] else f'{pad}{nothing};')
            elif k == 'block': L.append(pad + '{'); L += self.emit(s[1], ind + 1); L.append(pad + '}')
            elif k == 'label': L.append(f'L{self.code[s[1]][0]:x}:;')
            elif k in ('break', 'continue'): L.append(f'{pad}{k};')
            elif k == 'goto': L.append(f'{pad}goto L{self.code[s[1]][0]:x};')
            elif k == 'if':
                then, els = s[2], s[3]
                cond = s[1]
                if not then and els: then, els, cond = els, [], self.neg(cond)
                L.append(f'{pad}if ({self.text(cond)[0]}) {{'); L += self.emit(then, ind + 1)
                while els:
                    if len(els) == 1 and els[0][0] == 'if':
                        q = els[0]; L.append(f'{pad}}} else if ({self.text(q[1])[0]}) {{'); L += self.emit(q[2], ind + 1); els = q[3]
                    else: L.append(f'{pad}}} else {{'); L += self.emit(els, ind + 1); break
                L.append(pad + '}')
            elif k == 'while':
                pre = self.emit(s[3], ind + 1)
                L.append(f'{pad}while ({self.text(s[1])[0]}) {{'); L += self.emit(s[2], ind + 1) + [f'/*COND*/{x}' for x in pre]; L.append(pad + '}')
            elif k == 'dowhile': L.append(f'{pad}do {{'); L += self.emit(s[2], ind + 1); L.append(f'{pad}}} while ({self.text(s[1])[0]});')
            elif k == 'switch':
                t = self.typeof(s[1])
                u = '(unsigned int)' if len(s) > 3 and s[3] and t.signed and t.kind == 'int' else '(int)' if t.kind == 'ptr' else ''
                L.append(f'{pad}switch ({u}{self.text(s[1], 9 if u else 0)[0]}) {{')
                arms = list(s[2])
                for q, (labels, d, b) in enumerate(arms):
                    scoped = any(b is x for x in self.scoped)
                    if (q == len(arms) - 1 and not isinstance(labels, Last) or not b) and not (b and b[-1][0] in ('break', 'ret', 'continue', 'goto')):
                        b = b + [('break',)]
                    for x in labels: L.append(f'{pad}case {self.text(c(x), 0, t if t.name == "char" or t.name in lvgl.ENUMS else None)[0]}:')
                    if d: L.append(f'{pad}default:')
                    inner = self.emit(b, ind + 1)
                    if scoped and inner: L[-1] += ' {'; inner.append(pad + '}')
                    L += inner
                L.append(pad + '}')
            elif k == 'asm': L.append(f'{pad}ASM {s[1]}')
            elif k == 'alloca': L.append(f'{pad}ALLOCA({self.text(s[1])[0]});')
            else: L.append(f'{pad}{s}')
            n += 1
        return L
    def initrun(self, body, n):
        s = body[n]; off = s[1][1] if s[1][0] == 'fp' else None
        l = off is not None and self.local(off)
        if not l or l[0] != off or l[2].kind != 'struct': return None
        t = l[2]; q = n
        if s[0] == 'zero':
            if s[2] < t.size: return None
            q += 1
            if q < len(body) and body[q][0] == 'set' and body[q][1] == s[1] and body[q][4][0] == 'c' and body[q][4][1] in PB:
                return f'{l[1]} = ({t.name}){self.initname(t)};', 2
            return f'{l[1]} = {{0}};', 1
        if not (s[4][0] == 'c' and s[4][1] in PB): return None
        last = off
        q += 1
        while q < len(body) and body[q][0] == 'set' and body[q][1][0] == 'fp' and last < body[q][1][1] < off + t.size and body[q][4] in (c(0), ('c64', 0)):
            last = body[q][1][1]; q += 1
        return f'{l[1]} = ({t.name}){self.initname(t)};', q - n
    def initname(self, t):
        return re.sub(r'(?<=[a-z0-9])(?=[A-Z])', '_', t.name).upper() + '__INIT'
    @staticmethod
    def stepped(s):
        """The value of 'x = x + 1' without the widening a narrow x goes through; any other value as it is."""
        _, addr, size, kind, val = s
        def bare(e):
            while e[0] == 'cv' and e[1].kind == 'int' and size < 4: e = e[2]
            return e
        v, own = bare(val), ('ld', addr, size)
        if v[0] == 'b' and v[1] in ('+', '-') and bare(v[2])[:3] == own: return ('b', v[1], (*own, kind), v[3])
        if size < 4 and v[0] == 'b' and v[1] in '+-' and v[3][0] == 'c' and (x := bare(v[2]))[0] == 'b' and x[1] == '+' and bare(x[3])[:3] == own:
            return ('b', '+', (*own, kind), ('b', v[1], bare(x[2]), v[3]))    # x += y + 1
        return val
    @classmethod
    def widened(cls, e, size):
        """A narrow result without the narrowing gcc puts behind each of its steps."""
        while e[0] == 'cv' and e[1].kind == 'int' and e[1].size == size: e = e[2]
        if e[0] == 'b' and e[1] in ('+', '-', '*', '&', '|', '^'): return ('b', e[1], cls.widened(e[2], size), cls.widened(e[3], size))
        if e[0] == 'mul': return ('mul', cls.widened(e[1], size), e[2])
        return e
    def assign(self, s):
        _, addr, size, kind, val = s
        if addr[0] == 'fp' and self.local(addr[1]) is None:
            t = self.typeof(val) if val[0] not in ('c',) or RODATA[3] <= val[1] < RODATA[3] + RODATA[5] and cstring(val[1]) and len(cstring(val[1])) > 3 else None
            nm = self.nameof(val)
            if val[0] == 'b' and val[1] == '+' and val[3] == c(16) and val[2][0] == 'ld' and val[2][1][0] == 'fp' and (self.local(val[2][1][1]) or ('', ''))[1].startswith('len'): nm = 'size'
            if val[0] == 'b' and val[1] == '+' and val[3] == c(16) and self.text(val[2])[0].endswith('->len'): nm = 'size'
            if t is not None and t.size < size and t.kind == 'int': t = None
            if t is not None and t.kind == 'ptr' and t.to.kind == 'void' and addr[1] in self.thint: t = self.thint[addr[1]]
            # 'T x = f();' stores r0 itself; a copy first means another signedness, or 'x = f();' behind the declaration
            copied = val[0] == 'call' and (addr[1], val[1]) in self.copied and t is not None and t.size == 4
            if copied and t.kind == 'int': t, copied = C.INT if not t.signed else C.UINT, False
            if copied and t.kind == 'ptr' and t.to.kind == 'void':    # 'int x = (int)f();'
                t, copied, val = C.INT, False, ('cv', C.INT, val); self.early.pop(addr[1], None)
            if nm == 'size': t = TY.named['size_t']
            l = self.autolocal(addr[1], size, 'f' if self.isfloat(val) else kind, t)
            nm = (self.hints[addr[1]][0] if addr[1] in self.hints and self.hints[addr[1]][1].size == size else None) or self.nhint.get(addr[1]) or nm
            if nm:
                used = {n for n, _ in self.locals.values()} | self.used
                b, q = nm, 2
                while nm in used: nm = f'{b}{q}'; q += 1
                self.locals[l[0]] = (nm, self.locals[l[0]][1])
            if copied: self.apart.add(self.locals[l[0]][0])
        p, t = self.place(addr, size, kind)
        val = self.stepped(s)
        cur = ('ld', addr, size, kind)
        if val[0] == 'b' and val[1] in '+-' and val[2][0] == 'ld' and val[2][1] == addr and val[3][0] == 'c' and t.kind in ('int', 'ptr'):
            k = sgn(val[3][1]) * (1 if val[1] == '+' else -1)
            k //= (t.to.size or 1) if t.kind == 'ptr' else 1
            q = f'({p})' if p[0] == '*' else p
            if k == 1: return f'{q}++'
            if k == -1: return f'{q}--'
            return f'{p} += {k}' if k > 0 else f'{p} -= {-k}'
        if val[0] == 'b' and val[1] in ('+', '-') and val[2] == cur: return f'{p} {val[1]}= {self.text(val[3], 0, t)[0]}'
        if val[0] == 'cv' and t.kind == 'int' and val[1].size == 8 and t.size == 8: val = val[2]
        return f'{p} = {self.coerce(val, t)}'
    def nameof(self, v):
        """A name for the variable a call result is kept in."""
        if v[0] != 'call': return None
        name, ret, args, _ = self.calls[v[1]]
        if name in ('json_object_get_int', 'json_object_get_double', 'json_object_get_boolean', 'json_object_get_string') and args[0][0] == 'call': return self.nameof(args[0])
        if name in ('json_object_object_get', 'SystemCmdJsonGet') and args[1][0] == 'c':
            s = cstring(args[1][1]) or ''
            w = [x for x in re.split(r'\W+|_', s) if x]
            if w:
                n = w[0][0].lower() + w[0][1:] + ''.join(x.capitalize() for x in w[1:])
                return n if re.fullmatch(r'[a-z]\w*', n) and n not in RESERVED else None
        if isinstance(name, str) and name.endswith('__unpack'): return 'request'
        if isinstance(name, str) and name.endswith('__pack'): return 'len'
        if name == 'AiServerRecv': return 'got'
        return {'json_object_get_string': 'text', 'json_tokener_parse': 'root', 'json_object_new_object': 'params', 'json_object_new_array': 'array',
                'fopen': 'file', 'json_object_array_length': 'count', 'json_object_from_file': 'root', 'strtok': 'part', 'opendir': 'dir', 'readdir': 'entry', 'time': 'now', 'localtime': 'tm', 'json_object_array_get_idx': 'item', 'strlen': 'len',
                'GetLanguage': 'language', 'strchr': 'found', 'strrchr': 'found', 'strstr': 'found'}.get(name) or lvgl.local_name(name) if isinstance(name, str) else None
    def render(self):
        body = self.run()
        if self.hollow and self.ann: HOLLOW.add(self.ann.name)
        self.seen, self.parts, self.depth = {}, [], {}
        L = self.emit(body)
        ann = self.ann
        if ann: head = ann.ret.decl(ann.name) + '(' + (', '.join(t.decl(n) for n, t in ann.args) or 'void') + ')'
        else: head = f'{ {None: "void", "int": "int", "ll": "long long", "float": "float", "double": "double", "struct": "STRUCT", "hfa": "HFA"}[self.retkind]} Fn{self.start:x}(' + ', '.join(f'{r}:{s}' for r, s in self.params.values()) + ')'
        params = {n for n, _ in ann.args} if ann else set()
        types = dict(self.seen)
        types |= {n: t for o, (n, t) in self.locals.items() if n not in params and o not in self.params and n != 'RET' and n not in self.vla}
        decls.PARAMS = params
        self.depth |= {n: -o for o, (n, _) in self.locals.items()}
        L = read_at_once(decls.place(post(L, self.recounted), types, self.apart, self.depth))
        for n, _ in reversed(ann.args if ann else []):
            if not any(re.search(rf'\b{n}\b', decls.bare(l)) for l in L): L.insert(0, f'    (void){n};')
        out = [head, '{'] + L + ['}']
        if ann and ann.ret.kind != 'void' and body and body[-1][0] == 'while' and body[-1][1] == c(1) and not self.leaves_loop(body[-1][2]):
            out.insert(-1, f'    return {"NULL" if ann.ret.kind == "ptr" else 0};')
        text = '\n'.join(decls.bare(l) for l in out)
        for n, t in types.items():
            if t.kind != 'func' and len(re.findall(rf'(?<![\w.>]){n}\b', text)) == 1:
                out = [re.sub(rf'^( +[\w ]+?[ *]{n}(?:\[\w+\])*)( = .*|;)$', r'\1 __attribute__((unused))\2', l) for l in out]
        if len(labels := set(re.findall(r'(?m)^ *(L[0-9a-f]+):;$', '\n'.join(out)))) == 1: out = [l.replace(*labels, 'out') if 'goto' in l or ':;' in l else l for l in out]
        gone = set(re.findall(r'(?m)^ *(L[0-9a-f]+):;$', '\n'.join(out))) - set(re.findall(r'goto (L[0-9a-f]+);', '\n'.join(out)))
        out = [l for l in out if l.strip(' :;') not in gone]
        return '\n'.join(out + [f'/* WARN {w} */' for w in self.warn])


def ring_records(text):
    """'x->next - 8' is the record whose ring link lies 8 bytes in, if the notes name such a struct."""
    for name, t in TY.named.items():
        for off, field, ft in t.fields if t.kind == 'struct' and name in SYM.noted else ():
            if off and ft.kind == 'struct' and ft.name == 'struct ring_link':
                text = re.sub(rf'([\w.>-]+(?:->|\.)next) - {off}\b', rf'RING_RECORD(\1, {name}, {field})', text)
    return text
