"""Names, prototypes and globals for the lifter: from the parity tables, the headers and the notes."""
import re

import ctypes_db as C
import paths

DECLARATION = re.compile(r'(?:^|;|\})\s*((?:extern )?(?:const )?(?:struct |(?:un)?signed |enum )?\w+[\s*]+\w+\s*\([^;{}]*\))\s*(?=;)')
VARIABLE = re.compile(r'^extern ([^;()]+);\s*/\* (0x[0-9a-f]{5,8})\b', re.M)
INLINE = re.compile(r'^(?:LV_\w+ )?static inline ([^;{}()]*?\w+\s*\([^;{}]*\))\s*\{', re.M)
ATTRIBUTE = re.compile(r'\bLV_(?:ATTRIBUTE_\w+|FORMAT_ATTRIBUTE\([^)]*\))')
ADDRESSED = re.compile(r'\b(\w+)\([^;{}]*\);\s*/\* (0x[0-9a-f]{5,6})\b')


def listing():
    """address -> (mnemonic, operands) of prepare.sh's listing of stock's program"""
    out = {}
    for line in open(paths.WORK / 'text.dis'):
        m = re.match(r' *([0-9a-f]+):\t(\S+)\t?(.*)', line)
        if not m:
            continue
        op, arg = m[2], m[3].split('@')[0].split(' <')[0].strip()
        # objdump prints a float immediate as its bits and the value behind '@'
        value = re.search(r'#\d+\s*@ 0x[0-9a-f]+\s+(-?[\d.e+-]+)$', line.rstrip()) if op.startswith('vmov.f') else None
        out[int(m[1], 16)] = (op, re.sub(r'#.*', '#' + value[1], arg) if value else arg)
    return out


def table_names():
    names = {}
    for table in sorted(paths.TABLES.glob(paths.table('*').relative_to(paths.TABLES).as_posix())):
        text = table.read_text()
        if paths.CAMERA and f'/{paths.STOCK.name}\t' not in text:    # one folder for several programs
            continue
        for line in text.splitlines():
            p = line.split('#')[0].rstrip().split('\t')
            if p[0] == 'func':
                names[int(p[1], 16)] = p[3]
            elif p[0] == 'extern':
                names.setdefault(int(p[1], 16), p[2])
    if paths.LIBRARY.exists():
        for line in paths.LIBRARY.read_text().splitlines():
            if line.startswith('0x'):
                address, name, *_ = line.split('\t')
                names.setdefault(int(address, 16), name)
    return names


def moved():
    """1.1.7.0 address -> 1.1.8.0 address of the functions both versions have; some headers still give the old ones."""
    out = {}
    if paths.PROGRAM != 'master-server':
        return out
    for line in (paths.ROOT / 'tests/master_server/function_match_1.1.7.0_1.1.8.0.tsv').read_text().splitlines():
        p = line.split('\t')
        if p[0].startswith('0x') and len(p) > 2 and p[1].startswith('0x'):
            out[int(p[0], 16)] = int(p[1], 16)
        elif p[0] in ('equal', 'moved_equal', 'changed') and p[2].startswith('0x'):
            out[int(p[1], 16)] = int(p[2], 16)
    return out


def ordered(params):
    """The arguments as the prototype has them: each register file counts up; where both are used their places on the stack go down."""
    core = sorted((p for p in params.items() if p[1][0][0] == 'r'), key=lambda p: int(p[1][0][1:]))
    floats = sorted((p for p in params.items() if p[1][0][0] != 'r'), key=lambda p: int(p[1][0][1:]) * (1 + (p[1][0][0] == 'd')))
    out = []
    while core and floats:
        out.append((core if core[0][0] > floats[0][0] else floats).pop(0))
    return out + core + floats


TABLE_NAMES = table_names()


class Function:
    def __init__(self, addr, proto):
        self.addr, self.locals, self.hints, self.gotos = addr, [], {}, set()
        self.name, self.ret, self.args, self.var = proto


class Symbols:
    def __init__(self, ins):
        self.ins = ins
        self.types = C.Types(paths.WORK / 'types.o')
        self.plt, self.names, self.protos, self.funcs, self.globs, self.secrets = {}, {}, {}, {}, [], {}
        self.noted, self.auto, self.asked = set(), {}, (0, {})
        for line in open(paths.WORK / 'text.dis'):
            if '@plt>' in line and (m := re.search(r'\tb[a-z]*\t([0-9a-f]+) <([^>+]*)@plt>', line)):
                self.plt[int(m[1], 16)] = m[2]
        self.called = {int(arg, 16) for op, arg in ins.values() if op == 'bl'} - set(self.plt)
        for line in (paths.TOOL / 'libc.txt').read_text().splitlines():
            if line.strip():
                self.add_prototype(line.strip().rstrip(';'))
        self.read_headers()
        self.read_stock_data()
        self.names |= TABLE_NAMES
        for line in (paths.WORK / 'pbnames.tsv').read_text().splitlines() if (paths.WORK / 'pbnames.tsv').exists() else ():
            address, name = line.split('\t')
            self.names[int(address, 16)] = name
        for note in sorted(paths.notes.glob('*.txt')) if paths.notes else ():
            self.read_notes(note)
        self.globs.sort(key=lambda g: g[0])

    def read_headers(self):
        old = moved()
        for _, addressed, raw in paths.headers():
            text = re.sub(r'/\*.*?\*/', ' ', raw, flags=re.S)
            text = ATTRIBUTE.sub('', re.sub(r'^\s*#.*?(?<!\\)$', '', text, flags=re.S | re.M))
            for m in [*DECLARATION.finditer(text), *INLINE.finditer(text)]:
                try:
                    self.add_prototype(m[1].replace('extern ', ''))
                except ValueError:
                    pass    # a declaration the small parser does not read: its calls get guessed arguments
            if not addressed:
                continue
            if paths.PROGRAM != 'master-server':
                self.globs += [(int(m[2], 16), *self.types.parse(m[1])) for m in VARIABLE.finditer(raw)]
            here = [(m[1], int(m[2], 16)) for m in ADDRESSED.finditer(raw)]
            stale = sum(a in old and a not in self.called for _, a in here) > sum(a in self.called and a not in old for _, a in here)
            for name, a in here:
                a = old.get(a, a) if stale else a
                self.names.setdefault(a, name)
                if name in self.protos:
                    self.funcs[a] = Function(a, self.protos[name])

    def read_stock_data(self):
        """Pictures, fonts, texts and passwords have their names and types from the table that a build reads."""
        if not paths.STOCK_DATA.exists():
            return
        kinds = {'picture': 'lv_img_dsc_t x', 'font': 'lv_font_t x', 'texts': 'char *x[11]', 'long_texts': 'char *x[11]'}
        for line in paths.STOCK_DATA.read_text().splitlines():
            fields = line.split('\t')
            if fields[0] == 'secret':
                self.secrets[int(fields[1], 16)] = fields[2]
            elif fields[0] in kinds:
                self.globs.append((int(fields[1], 16), fields[2], self.types.parse(kinds[fields[0]])[1]))

    def read_notes(self, note):
        """fn ADDR PROTOTYPE, v FRAMEOFFSET DECLARATION (of the last fn), h FRAMEOFFSET DECLARATION, j ADDR goto, p ADDR PROTOTYPE,
        g ADDR DECLARATION, s NAME OFFSET FIELD; OFFSET FIELD ..."""
        function = None
        for n, line in enumerate(note.read_text().splitlines(), 1):
            line = line.split('//')[0].strip()
            if not line:
                continue
            try:
                kind, where, text = (line.split(None, 2) + [''])[:3]
                if kind == 'fn':
                    proto = self.types.proto(text) if text else self.protos[self.names[int(where, 16)]]
                    function = self.funcs[int(where, 16)] = Function(int(where, 16), proto)
                    self.names[int(where, 16)] = proto[0]
                    self.protos[proto[0]] = proto
                elif kind == 'p':
                    self.names[int(where, 16)] = self.add_prototype(text)
                elif kind == 'v':
                    function.locals.append((-int(where, 16), *self.types.parse(text)))
                elif kind == 'h':
                    function.hints[-int(where, 16)] = self.types.parse(text)
                elif kind == 'j':
                    function.gotos.add(int(where, 16))
                elif kind == 'g':
                    self.globs.append((int(where, 16), *self.types.parse(text)))
                elif kind == 's':
                    t = C.T('struct', where, 0)
                    for field in filter(None, map(str.strip, text.split(';'))):
                        off, declaration = field.split(None, 1)
                        if declaration == 'end':    # the size, where more follows than the fields that are known
                            t.size = max(t.size, int(off, 16)); continue
                        name, ft = self.types.parse(declaration)
                        t.fields.append((int(off, 16), name, ft))
                        t.size = max(t.size, int(off, 16) + ft.size)
                    self.types.named[where] = t
                    self.noted.add(where)
                else:
                    raise ValueError('starts with none of fn, v, h, j, p, g, s')
            except (ValueError, AttributeError, KeyError) as e:
                raise SystemExit(f'{note}:{n}: {line}: {e}') from e

    def add_prototype(self, text):
        proto = self.types.proto(text)
        self.protos[proto[0]] = proto
        return proto[0]

    def glob(self, a):
        """The variable that holds address a; asked for the same few addresses over and over."""
        if self.asked[0] != len(self.globs):
            self.asked = len(self.globs), {}
        if a not in self.asked[1]:
            self.asked[1][a] = next((g for g in self.globs if g[0] <= a < g[0] + max(g[2].size, 1)), None)
        return self.asked[1][a]

    def callee(self, t, lifter):
        """(name, (return type, arguments, variadic) or None) of a call's target; an unknown one is lifted to count its arguments."""
        name = self.plt.get(t) or self.names.get(t)
        if name in self.protos:
            return name, self.protos[name][1:]
        if t in self.plt:
            return name, None
        if t not in self.auto:
            try:
                self.auto[t] = self.guess(t, type(lifter))
            except Exception:    # any function the lifter cannot walk: the call's fresh registers count instead
                self.auto[t] = None
        return name or f'Fn{t:x}', self.auto[t]

    def guess(self, t, lift):
        while self.ins[t][0] == 'b':
            t = int(self.ins[t][1], 16)
        f = lift(t)
        f.ann = None
        f.region = lambda *a: None
        f.run()
        sizes = {r: s for r, s in f.params.values()}
        core = max([int(r[1:]) + 1 for r in sizes if r[0] == 'r' and int(r[1:]) < 4] or [0])
        args = [('', C.CHAR if sizes.get(f'r{k}') == 1 else C.INT) for k in range(core)]
        floats = [r for _, (r, _) in ordered(f.params)] if any(r[0] in 'sd' for r in sizes) else []
        for n, r in enumerate(floats):    # where the stores show it, between the others
            if r[0] in 'sd':
                args.insert(n, ('', C.DOUBLE if r[0] == 'd' or sizes[r] == 8 else C.FLOAT))
        stack = max([int(m[1]) for _, _, arg in f.code if (m := re.search(r'\[fp, #(\d+)\]', arg))] or [0])
        if core == 4:
            args += [('', C.INT)] * (stack // 4)
        returned = {None: C.VOID, 'int': C.INT, 'll': C.LL, 'float': C.FLOAT, 'double': C.DOUBLE, 'struct': C.INT}[f.retkind]
        return returned, args, False
