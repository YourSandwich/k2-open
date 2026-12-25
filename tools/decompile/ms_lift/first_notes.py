"""The first notes for a file: its functions and variables with type and name, from how its code uses them.

    python3 first_notes.py NOTES LO HI     adds 'fn' lines to NOTES/functions.txt and 'g' lines to NOTES/variables.txt

What the notes or a header name already stays as it is, so a line is corrected in place and the command run again. Where
the use says too little, the address stands in the name. Functions the lifter cannot walk are listed at the end.
"""
import bisect
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import ctypes_db as C
import lvgl
import paths
import records

FILLS = {'memset': 2, '__builtin_memset': 2, 'snprintf': 1, 'strncpy': 2, 'fgets': 1, 'vsnprintf': 1}    # which argument is the size
MOST = 128    # bytes of arguments on the stack that can still be single values
ARGUMENTS = {'lv_event_t': 'e', 'lv_timer_t': 'timer', 'lv_obj_t': 'obj', 'char': 'text', 'void': 'arg'}
RETURNED = {None: C.VOID, 'll': C.LL, 'float': C.FLOAT, 'double': C.DOUBLE}


def writable(lift):
    """Where the program's variables begin and end."""
    return next(s[3] for s in lift.SECS if lift.secname(s) == '.data'), max(s[3] + s[5] for s in lift.SECS if s[2] & 2)


class Uses:
    """What the functions of the file do with each address of the writable data, and with their arguments."""

    def __init__(self, lift):
        self.lift = lift
        self.low, self.high = writable(lift)
        self.types, self.sizes, self.lengths = defaultdict(Counter), defaultdict(set), defaultdict(set)
        self.strides, self.values = defaultdict(set), defaultdict(set)
        self.kinds, self.texts, self.children = {}, {}, defaultdict(list)
        self.composed = {}    # the text a buffer was last filled with
        self.callbacks, self.params, self.returns = {}, defaultdict(Counter), defaultdict(list)
        self.unlike, self.stack = defaultdict(set), {}    # types an argument cannot have; how a function reads each argument
        self.known = {}
        self.records = records.Records(self.one)
        self.given, self.refused = defaultdict(Counter), defaultdict(set)    # what the callers hand to (function, n-th argument)
        self.signed = set()    # narrow arguments the code reads with their sign
        self.own, self.inside = set(), []    # names of the file's functions; (address, offset, step, size, function) of uses in one variable
        self.wide = set()    # functions that read far more of the stack than single values take
        self.flags, self.numbers = set(), set()    # bytes negated as a bool is, and bytes held against 0
        self.answers = {}    # functions whose result is negated as a bool is: True; made a bool: False
        self.other, self.alike = defaultdict(set), defaultdict(set)    # types a variable cannot have; (function, local) of its type

    def one(self, t):
        """The same object for the same type: each prototype brings its own."""
        return self.known.setdefault(t.decl('x'), t)

    def local(self, name):
        """Whether the file's own function has that name; a structure is followed through these."""
        return name in self.own

    def unnamed(self, a):
        return self.low <= a < self.high and not self.lift.SYM.glob(a)

    @staticmethod
    def loaded(e):
        """The address of the variable this value was loaded from."""
        while e[0] == 'cv':
            e = e[2]
        return e[1][1] if e[0] == 'ld' and e[1][0] == 'c' else None

    def variable(self, e):
        a = self.loaded(e)
        return a if a is not None and self.unnamed(a) else None

    def watcher(self):
        uses = self

        class Watch(self.lift.Lift):
            def run(self):
                self.body = super().run()
                return self.body

            def render(self):
                out = super().render()
                self.returned(self.body)
                self.tested()
                return out

            def holder(self, e):
                """The place of a pointer: the variable or argument this value was loaded from."""
                while e[0] == 'cv':
                    e = e[2]
                if e[0] != 'ld' or e[2] != 4 or e[1][0] not in ('fp', 'c') or e[1][0] == 'c' and not uses.low <= e[1][1] < uses.high:
                    return None
                return ('p', self.start, e[1][1]) if e[1][0] == 'fp' else ('g', e[1][1])

            @staticmethod
            def of_header(t):
                return t.kind == 'ptr' and t.to.kind == 'struct' and t.to.size and t.to.name not in uses.lift.SYM.noted

            def behind(self, addr, size, kind, hint):
                """A use of what lies behind a pointer without a structure, alone or in an array."""
                k, terms = self.terms(addr)
                for n, (x, f) in enumerate(terms):
                    place = self.holder(x) if f == 1 else None
                    if place is None:
                        continue
                    t = self.typeof(x)
                    if self.of_header(t):
                        uses.records.known[place] = t
                        uses.records.top(place)
                    elif t.kind == 'int' or t.kind == 'ptr' and (t.to.kind in ('void', 'struct') or t.to.kind == 'ptr'):
                        uses.records.use(place, k, size, kind, hint, max((abs(g) for m, (_, g) in enumerate(terms) if m != n), default=0))
                    return

            def mem(self, s, a):
                m = re.match(r'\[(\w+)(?:, #(-?\d+))?', s)
                if m and m[1] not in ('pc', 'sp', 'fp'):
                    k, terms = self.terms(self.reg(m[1]))
                    k &= 0xffffffff
                    if uses.unnamed(k) and (terms or m[2]):
                        size = {'ldrb': 1, 'strb': 1, 'ldrsb': 1, 'ldrh': 2, 'strh': 2, 'ldrsh': 2, 'ldrd': 8, 'strd': 8}.get(uses.lift.INS[a][0], 4)
                        uses.inside.append((k, int(m[2] or 0), max((abs(f) for _, f in terms), default=0), size, self.start))
                return super().mem(s, a)

            def tested(self):
                for (kind, a, *_), straight in self.bools.items():
                    if kind == 'c' and uses.unnamed(a):
                        (uses.flags if straight == {True} else uses.numbers).add(a)

            def returned(self, body):
                for s in body:
                    if s[0] == 'ret' and s[1]:
                        uses.returns[self.start].append(s[1][1] if s[1][0] == 'c' else C.BUILTIN['bool'] if self.negated(s[1]) else self.typeof(s[1]))
                    if s[0] == 'switch' and s[3:] == (True,) and s[1][0] == 'ld' and s[1][1][0] == 'fp':
                        uses.unlike[self.start, s[1][1][1]].add(C.INT)
                    for block in self.blocks(s):
                        self.returned(block)

            def place(self, addr, size, kind, hint=None):
                if size:
                    self.behind(addr, size, kind, hint)
                k, terms = self.terms(addr)
                if terms == [(('fp', 0), 1)] and k in self.params and kind == 's':
                    uses.signed.add((self.start, k))
                if addr[0] == 'ld' and addr[1][0] == 'fp' and hint is not None and hint.size == size:    # *argument
                    uses.params[self.start, addr[1][1]][uses.one(C.ptr(hint))] += 1
                k &= 0xffffffff
                if size and uses.unnamed(k):
                    uses.sizes[k].add((size, kind))
                    if hint is not None and hint.size == size:
                        uses.types[k][uses.one(hint)] += 1
                    if terms:
                        uses.strides[k].add(max(abs(f) for _, f in terms))
                return super().place(addr, size, kind, hint)

            def assign(self, s):
                _, addr, size, _, value = s
                if size == 4 and (to := self.holder(('ld', addr, 4, 'u'))):
                    if value[0] == 'call' and isinstance(self.calls[value[1]][0], str):
                        name, _, args, _ = self.calls[value[1]]
                        uses.records.join(to, ('n', name, 'result'))
                        if self.of_header(t := self.typeof(value)):
                            uses.records.known['n', name, 'result'] = t
                        if name in records.ALLOCATES and args[0][0] == 'c':
                            uses.records.parent[to] = to    # each allocation is a record of its own
                            uses.records.sizes[to].add(args[0][1])
                    elif (source := self.holder(value)):
                        uses.records.join(to, source)
                if addr[0] == 'c' and uses.unnamed(addr[1]):
                    t = self.typeof(value)
                    if value[0] == 'c':
                        uses.values[addr[1]].add(value[1])
                    else:
                        uses.values[addr[1]].add(None)
                        if t.size == size:
                            uses.types[addr[1]][uses.one(t)] += 2
                    if value[0] == 'call':
                        uses.made(addr[1], *self.calls[value[1]][:3:2])
                return super().assign(s)

            def step(self, i):
                """A narrow value goes from a local into a variable: gcc loads it before the address only where the types differ."""
                a, op, arg = self.code[i]
                if op in ('strb', 'strh') and (m := re.fullmatch(r'(r\d), \[(r\d)\]', arg)):
                    value, addr = self.reg(m[1]), self.reg(m[2])
                    if value[0] == 'ld' and value[1][0] == 'fp' and addr[0] == 'c' and uses.unnamed(addr[1]):
                        t = self.typeof(value)
                        if self.code[i - 1][1] == 'movt' and t.size == value[2]:
                            uses.other[addr[1]].add(uses.one(t))
                        elif self.code[i - 1][1].startswith('ldr'):
                            uses.alike[addr[1]].add((self.start, value[1][1]))
                            if t.name == 'bool':
                                uses.flags.add(addr[1])
                return super().step(i)

            def text_(self, e, hint=None):
                if e[0] == 'u' and e[1] == '!' and e[2][0] == 'call' and isinstance(self.calls[e[2][1]][0], str):
                    uses.answers[self.calls[e[2][1]][0]] = True
                if self.negated(e):    # of a bool, for a bool
                    x = self.truth(e[2][2][2]) or e[2][2][2]
                    if x[0] == 'call' and isinstance(self.calls[x[1]][0], str):
                        uses.answers[self.calls[x[1]][0]] = True
                    elif uses.variable(x) is not None:
                        uses.flags.add(uses.variable(x))
                elif (made := self.truth(e)) is not None:
                    if made[0] == 'call' and isinstance(self.calls[made[1]][0], str):
                        uses.answers.setdefault(self.calls[made[1]][0], False)
                    elif uses.variable(made) is not None:
                        uses.numbers.add(uses.variable(made))
                if e[0] == 'ld' and e[1][0] == 'fp' and (e[1][1] in self.params or e[1][1] > 0):
                    uses.stack[self.start, e[1][1]] = e[2:]
                    if hint is not None and hint.size == e[2]:
                        uses.params[self.start, e[1][1]][uses.one(hint)] += 1
                if e[0] == 'u' and e[1] == '!' and uses.variable(e[2]) is not None:
                    uses.flags.add(uses.variable(e[2]))
                if e[0] == 'cmp' and e[4] == 1 and e[2][0] == 'call' and e[3][0] == 'ld' and e[3][1][0] == 'fp' and not (t := self.typeof(e[2])).signed:
                    uses.unlike[self.start, e[3][1][1]].add(uses.one(t))    # of the result's own type it would stand on the other side
                if e[0] == 'cmp' and e[1] == '==' and e[3] == ('c', 0) and e[2][0] == 'ld' and uses.variable(e[2]) is not None:
                    uses.numbers.add(uses.variable(e[2]))
                if e[0] == 'call':
                    name, _, args, sig = self.calls[e[1]]
                    converted = {k for n, k in self.converted if n == e[1]}
                    uses.call(name, args, sig or [], self, converted)
                    for k, a in enumerate(args) if args and args[0][0] != 'sret' else ():
                        if isinstance(name, str) and uses.local(name) and (place := self.holder(a)):
                            uses.records.join(place, ('n', name, k))
                        elif sig and k < len(sig) and self.of_header(sig[k][1]) and (place := self.holder(a)):
                            uses.records.known.setdefault(uses.records.top(place), sig[k][1])
                        if self.truth(a) is not None or self.negated(a):
                            uses.given[name, k][C.BUILTIN['bool']] += 10
                        elif a[0] == 'ld' and a[1][0] == 'fp' and k in converted and a[1][1] in self.exact:
                            uses.refused[name, k].add(uses.one(self.exact[a[1][1]]))
                        elif a[0] not in ('c', 'byval') and k not in converted and (t := self.typeof(a)).kind == 'ptr' and t.to.kind != 'void':
                            uses.given[name, k][uses.one(t)] += 1
                return super().text_(e, hint)
        return Watch

    def made(self, a, name, args):
        """The variable keeps what this function made."""
        if isinstance(name, str) and (kind := lvgl.local_name(name)):
            self.kinds.setdefault(a, kind)
            if args and (parent := self.variable(args[0])) is not None:
                self.children[parent].append(a)

    def call(self, name, args, sig, function, converted):
        if not isinstance(name, str):
            if (a := self.variable(name[1])) is not None:
                handler = C.T('func', ', '.join(function.typeof(x).decl('') for x in args) or 'void')
                handler.to, handler.args = C.VOID, [function.typeof(x) for x in args]
                self.types[a][self.one(C.ptr(handler))] += 3
            return
        for k, a in enumerate(args):
            t = sig[k][1] if k < len(sig) else None
            if a[0] == 'byval' and a[1][0] == 'ld' and a[1][1][0] == 'fp':
                self.params[function.start, a[1][1][1]][self.one(a[2])] += 1
                self.stack[function.start, a[1][1][1]] = a[1][2:]
            if k in converted and t is not None:    # not of this type, or gcc had loaded it straight
                self.unlike[function.start, a[1][1]].add(self.one(t))
            if a[0] != 'c' or t is None or t.kind != 'ptr':
                continue
            if a[1] in self.lift.INS and t.to.kind == 'func':
                self.callbacks.setdefault(a[1], (t.to, self.loaded(args[0]) if name == 'lv_obj_add_event_cb' else None))
            elif self.unnamed(a[1]):
                if t.to.kind != 'void' and t.to.name != 'char':
                    self.types[a[1]][self.one(t.to)] += 3
                size = args[FILLS[name]] if k == 0 and name in FILLS else None
                self.lengths[a[1]].add(size[1] if size and size[0] == 'c' else 0)
        if name == 'snprintf':
            self.composed[args[0]] = next(filter(None, (self.shown(a, function) for a in args[3:])), None)
        if name in ('lv_label_set_text', 'lv_textarea_set_placeholder_text') and (a := self.variable(args[0])) is not None:
            if shown := self.composed.get(args[1]) or self.shown(args[1], function):
                self.texts.setdefault(a, shown)

    @staticmethod
    def shown(e, function):
        """The name of the text this value is, one of the tables in eleven languages."""
        found = re.match(r'text([A-Z]\w*)\[', function.text(e)[0])
        return found and found[1]


def data_addresses(lift):
    """Every address of the writable data the program names anywhere: the next one ends an array."""
    low, high = writable(lift)
    found, half = set(), {}
    for op, arg in lift.INS.values():
        if op in ('movw', 'movt') and (m := re.fullmatch(r'(\w+), #(\d+)', arg)):
            if op == 'movw':
                half[m[1]] = int(m[2])
            else:
                found.add(half.get(m[1], 0) | int(m[2]) << 16)
    return sorted(a for a in found if low <= a < high)


def decide(uses, a, room):
    """The variable's type, an array where its uses say so."""
    known = [t for t, _ in uses.types[a].most_common() if t.kind != 'void' and t not in uses.other[a]]
    size, kind = max(uses.sizes[a], default=(0, 'u'))
    if (size, 's') in uses.sizes[a] and size < 4:
        kind, known = 's', [t for t in known if t.signed]
    if uses.strides[a]:
        stride = max(uses.strides[a])
        t = next((t for t in known if t.size == size), plain(size, kind))
        return C.arr(t, room // size) if stride == size else C.arr(C.arr(C.CHAR, stride), room // stride)
    if uses.lengths[a]:
        struct = next((t for t in known if t.kind == 'struct' and t.size), None)
        if struct:
            return struct
        if size <= 1:
            return C.arr(C.CHAR, max(uses.lengths[a]) or room)
    pointer = next((t for t in known if t.kind == 'ptr' and t.to.kind != 'void'), None)
    if pointer and size == 4:
        return pointer
    if size == 1:
        other = {t.name == 'bool' for t in uses.other[a]}
        if a in uses.flags or other == {False} and a not in uses.numbers or not other and 1 in uses.values[a] and uses.values[a] <= {0, 1} and a not in uses.numbers:
            return C.BUILTIN['bool']
        known = [t for t in known if t.name != 'bool'] if other or a in uses.numbers else known
    return next((t for t in known if t.size == size), None) or plain(size, kind)


def plain(size, kind):
    if kind == 'f':
        return C.FLOAT if size == 4 else C.DOUBLE
    return {1: C.SCHAR if kind == 's' else C.CHAR, 2: C.SHORT if kind == 's' else C.USHORT, 8: C.LL}.get(size, C.INT)


def named(uses, variables, taken):
    """address -> a name: what was made, then the English text it or the label on it shows; else a number."""
    out, count = {}, Counter()
    for a, t in variables.items():
        kind = uses.kinds.get(a) or ('style' if t.name == 'lv_style_t' else None)
        if not kind:
            out[a] = f'data{a:x}'
            continue
        shown = uses.texts.get(a) or next((uses.texts[c] for c in uses.children[a] if c in uses.texts), None) if kind != 'panel' else None
        base = kind + (re.sub(r'_\d+$', '', shown) if shown else '')
        while True:
            count[base] += 1
            name = f'{base}{count[base]}' if count[base] > 1 or not shown else base
            if name not in taken:
                break
        taken.add(name)
        out[a] = name
    return out


def returned(function, values, answer=None):
    if function.hollow:
        return C.INT
    if function.retkind in RETURNED:
        return RETURNED[function.retkind]
    if answer is not None:
        return C.BUILTIN['bool'] if answer else C.CHAR
    types = [v for v in values if isinstance(v, C.T)]
    if any(t is C.BUILTIN['bool'] for t in types):
        return C.BUILTIN['bool']
    if values and not types and set(values) <= {0, 1}:
        return C.BUILTIN['bool']
    return next((t for t in types if t.kind in ('ptr', 'struct') and t.size == 4), C.INT)


def signature(uses, function, variables, held):
    """(name, return type, arguments, False) of a function no note and no header describes."""
    a = function.start
    own = uses.lift.SYM.names.get(a) or f'Fn{a:x}'
    if a in uses.callbacks:
        t, owner = uses.callbacks[a]
        glob = uses.lift.SYM.glob(owner) if owner else None
        shown = variables.get(owner) or glob and glob[1]
        name, back, kinds = f'ui_event_{shown.removeprefix("ui_")}' if shown else f'Fn{a:x}', C.INT if function.hollow else t.to, t.args
    else:
        name, back, kinds = f'Fn{a:x}', returned(function, uses.returns[a], uses.answers.get(own)), []
        arrive = uses.lift.symbols.ordered(function.params)
        if sum(p[0][0] == 'r' for _, p in arrive) == 4:    # the others lie on the stack
            top = max((off for f, off in uses.stack if f == a), default=0)
            if top > MOST:
                uses.wide.add(a)
                top = 0
            arrive += [(off, ('r', uses.stack.get((a, off), (4, 'u'))[0])) for off in range(4, top + 1, 4)]
        for n, (offset, (register, size)) in enumerate(arrive):
            unlike = uses.unlike[a, offset] | uses.refused[own, n]
            votes = uses.params[a, offset] + uses.given[own, n]
            known = [t for t, _ in votes.most_common() if t not in unlike and t.size == size]
            if any(t.kind == 'int' and t.signed for t in unlike) and not any(t.kind == 'int' and not t.signed for t in known):
                known = [C.UINT]
            if size == 1 and any((a, offset) in places and v in uses.flags for v, places in uses.alike.items()):
                known = [C.BUILTIN['bool']]
            pointer = next((t for t in known if t.kind == 'struct' or t.kind == 'ptr' and t.to.kind != 'void'), None)
            record = held.get((a, offset))
            kinds.append(record and C.ptr(record) or pointer or next(iter(known), None) or plain(size, 'f' if register[0] in 'sd' else 's' if (a, offset) in uses.signed else 'u'))
    names, count = [], Counter()
    for t in kinds:
        base = 'value' if t.kind != 'ptr' else 'callback' if t.to.kind == 'func' else ARGUMENTS.get(t.to.name, 'arg')
        count[base] += 1
        names.append(f'{base}{count[base]}' if count[base] > 1 else base)
    return name, back, list(zip(names, kinds)), False


def walk(lift, functions):
    """What all functions of the file do with its variables and arguments; those that cannot be walked."""
    uses, lifted, failed = Uses(lift), [], []
    uses.own = {lift.SYM.names.get(a, f'Fn{a:x}') for a in functions}
    watch = uses.watcher()
    for a in functions:
        try:
            f = watch(a)
            f.render()
            lifted.append(f)
        except Exception as e:    # one function the lifter cannot walk must not hide the others' notes
            failed.append(f'{a:#x}: {type(e).__name__}: {e}')
    return uses, lifted, failed


def layout(uses, ends):
    """address -> type of the variables without a name, none inside another one."""
    out, covered = {}, 0
    for a in sorted({*uses.sizes, *uses.lengths, *uses.kinds}):
        if a >= covered:
            after = bisect.bisect_right(ends, a)
            out[a] = decide(uses, a, (ends[after] if after < len(ends) else uses.high) - a)
            covered = a + out[a].size
    return out


def structures(lift, uses, lifted, count):
    """Describes the records the file's functions share: (place of an argument or local -> record, the same for a header's)."""
    arguments = {}
    for f in lifted:
        name = lift.SYM.names.get(f.start, f'Fn{f.start:x}')
        for n, (offset, _) in enumerate(lift.symbols.ordered(f.params)):
            arguments[name, n] = f.start, offset
            uses.records.join(('n', name, n), ('p', f.start, offset))
    out = {}
    for places, record in uses.records.found(plain):
        old = next((t.name for p in places if (t := count.get(p))), None)
        record.name = old or f'Record{len({t.name for t in count.values()}) + 1}'
        records.name_fields(record)
        lift.TY.named[record.name] = record
        lift.SYM.noted.add(record.name)
        for place in places:
            count[place] = record
            if place[0] == 'p':
                out[place[1:]] = record
    return out, {place[1:]: t for place, t in uses.records.described().items() if place[0] == 'p'}


def describe(lift, functions, ends):
    """The 'fn' and 'g' lines for what has no name yet. Each walk knows what the one before it found."""
    unknown = {a for a in functions if (name := lift.SYM.names.get(a)) not in lift.SYM.protos or a not in lift.SYM.funcs and a in lift.symbols.TABLE_NAMES and not name.startswith('lv_')}
    others = dict(lift.SYM.protos)    # a static function of this file can have the name of another file's
    tabled = {a: lift.SYM.names[a] for a in unknown if a in lift.SYM.names}    # by the file's own table, which has no types
    protos, given = {}, {}
    for turn in range(3):
        uses, lifted, failed = walk(lift, functions)
        held, described = structures(lift, uses, lifted, given)
        variables = layout(uses, ends)
        for (kind, *place), record in given.items():
            if kind == 'g' and place[0] in variables:
                variables[place[0]] = C.ptr(record)
        ours = {name for name, *_ in protos.values()}
        names = named(uses, variables, {g[1] for g in lift.SYM.globs} | set(lift.SYM.names.values()) - ours)
        for name in ours:
            del lift.SYM.protos[name]
            if name in others:
                lift.SYM.protos[name] = others[name]
        protos, count = {}, Counter()
        for f in lifted:
            if f.start in unknown:
                name, *rest = signature(uses, f, names, described | held)
                name = tabled.get(f.start, name)
                count[name] += 1
                protos[f.start] = (f'{name}_{count[name]}' if count[name] > 1 else name, *rest)
        for a, proto in protos.items():
            lift.SYM.names[a], lift.SYM.protos[proto[0]] = proto[0], proto
            lift.SYM.funcs[a] = lift.symbols.Function(a, proto)
        for f in lifted:
            if f.start in lift.SYM.funcs:
                taken = {offset for offset, _ in lift.symbols.ordered(f.params)}
                lift.SYM.funcs[f.start].locals = [(offset, 'record' if n == 0 else f'record{n + 1}', C.ptr(record)) for n, ((a, offset), record)
                                                  in enumerate(sorted((p, r) for p, r in held.items() if p[0] == f.start and p[1] < 0 and p[1] not in taken))]
        failed += [f'{a:#x} takes a structure by value: its prototype comes by hand' for a in sorted(uses.wide)]
        if turn and not held:
            break
    notes = []
    for a in functions:
        proto = protos.get(a)
        locals_ = lift.SYM.funcs[a].locals if a in lift.SYM.funcs else []
        if proto:
            notes.append(f'fn {a:#x} {proto[1].decl(proto[0])}({", ".join(t.decl(n) for n, t in proto[2]) or "void"})')
        elif locals_:
            notes.append(f'fn {a:#x}')
        notes += [f'v {-offset:x} {t.decl(name)}' for offset, name, t in locals_]
    records_ = {r.name: r for r in given.values()}
    return ([f's {r.name} ' + '; '.join(f'{offset:x} {t.decl(name)}' for offset, name, t in r.fields) + f'; {r.size:x} end' for r in records_.values()], notes,
            [f'g {a:#x} {t.decl(names[a])}' for a, t in variables.items()], failed)


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    paths.notes, lo, hi = Path(sys.argv[1]), int(sys.argv[2], 16), int(sys.argv[3], 16)
    import lift
    structs, functions, variables, failed = describe(lift, [a for a in lift.STARTS if lo <= a < hi], data_addresses(lift))
    for name, lines in (('aggregates.txt', structs), ('functions.txt', functions), ('variables.txt', variables)):    # read in this order
        with open(paths.notes / name, 'a') as f:
            f.writelines(line + '\n' for line in lines)
        print(f'{paths.notes / name}: {len(lines)} added')
    print(*failed, sep='\n', end='\n' if failed else '')
    return 0


if __name__ == '__main__':
    sys.exit(main())
