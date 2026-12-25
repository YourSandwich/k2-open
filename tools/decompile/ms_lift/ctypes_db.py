"""C types for the lifter: from the debug data of the compiled headers, and from single declarations as text."""
import re

from elftools.elf.elffile import ELFFile


class T:
    def __init__(self, kind, name='', size=0, signed=True, to=None, fields=None, count=0):
        self.kind, self.name, self.size, self.signed = kind, name, size, signed
        self.to, self.fields, self.count, self.const = to, fields or [], count, False

    def __repr__(self):
        return f'<{self.kind} {self.decl("")}>'

    def decl(self, name):
        if self.kind == 'ptr':
            if self.to.kind == 'arr':
                return self.to.decl(f'(*{name})')
            if self.to.kind == 'func':
                arguments = self.to.name or ', '.join(a.decl('') for a in self.to.args) or 'void'
                return f'{self.to.to.decl("")} (*{name})({arguments})'
            return ('const ' if self.const else '') + self.to.decl('*' + name)
        if self.kind == 'arr':
            return self.to.decl(f'{name}[{self.count}]')
        return (self.name + ' ' + name).strip() if name[:1] != '*' else self.name + ' ' + name


VOID = T('void', 'void')
INT = T('int', 'int', 4)
UINT = T('int', 'unsigned int', 4, False)
CHAR = T('int', 'char', 1, False)
SCHAR = T('int', 'signed char', 1, True)
UCHAR = T('int', 'unsigned char', 1, False)
SHORT = T('int', 'short', 2)
USHORT = T('int', 'unsigned short', 2, False)
LL = T('int', 'long long', 8)
ULL = T('int', 'unsigned long long', 8, False)
FLOAT = T('float', 'float', 4)
DOUBLE = T('float', 'double', 8)


def ptr(t, const=False):
    p = T('ptr', size=4, signed=False, to=t)
    p.const = const
    return p


def arr(t, n):
    return T('arr', size=t.size * n, to=t, count=n)


BUILTIN = {t.name: t for t in (VOID, INT, UINT, CHAR, SCHAR, UCHAR, SHORT, USHORT, LL, ULL, FLOAT, DOUBLE)}
BUILTIN |= {'long': T('int', 'long', 4), 'unsigned long': T('int', 'unsigned long', 4, False), 'unsigned': UINT,
            'size_t': T('int', 'size_t', 4, False), 'ssize_t': T('int', 'ssize_t', 4),
            'bool': T('int', 'bool', 1, False), 'uint8_t': T('int', 'uint8_t', 1, False),
            'uint32_t': T('int', 'uint32_t', 4, False), 'int32_t': T('int', 'int32_t', 4),
            'pthread_t': T('int', 'pthread_t', 4, False), 'time_t': T('int', 'time_t', 4),
            'int64_t': T('int', 'int64_t', 8), 'uint64_t': T('int', 'uint64_t', 8, False),
            'uint16_t': T('int', 'uint16_t', 2, False), 'int16_t': T('int', 'int16_t', 2)}


class Types:
    def __init__(self, obj=None):
        self.named = dict(BUILTIN)
        self.cache = {}
        if obj:
            with open(obj, 'rb') as f:
                dw = ELFFile(f).get_dwarf_info()
                for cu in dw.iter_CUs():
                    for die in cu.iter_DIEs():
                        if die.tag in ('DW_TAG_structure_type', 'DW_TAG_union_type', 'DW_TAG_typedef',
                                       'DW_TAG_enumeration_type') and 'DW_AT_name' in die.attributes:
                            name = die.attributes['DW_AT_name'].value.decode()
                            t = self.die(die)
                            if die.tag == 'DW_TAG_typedef':
                                if name not in BUILTIN:
                                    self.named[name] = t
                            elif t.size or 'struct ' + name not in self.named:
                                self.named['struct ' + name] = t

    def die(self, die):
        key = (die.cu.cu_offset, die.offset)
        if key in self.cache:
            return self.cache[key]
        at = die.attributes
        name = at['DW_AT_name'].value.decode() if 'DW_AT_name' in at else ''
        size = at['DW_AT_byte_size'].value if 'DW_AT_byte_size' in at else 0

        def sub():
            return self.die(die.get_DIE_from_attribute('DW_AT_type')) if 'DW_AT_type' in at else VOID
        if die.tag == 'DW_TAG_base_type':
            enc = at['DW_AT_encoding'].value
            t = T('float', name, size) if enc == 4 else T('int', {'_Bool': 'bool', 'long int': 'long',
                  'short int': 'short', 'short unsigned int': 'unsigned short', 'long long int': 'long long',
                  'long unsigned int': 'unsigned long'}.get(name, name), size, enc in (5, 6))
            if name == 'char':
                t.signed = False
            self.cache[key] = t
        elif die.tag == 'DW_TAG_pointer_type':
            t = self.cache[key] = T('ptr', size=4, signed=False)
            t.to = sub()
        elif die.tag in ('DW_TAG_structure_type', 'DW_TAG_union_type'):
            t = self.cache[key] = T('struct', ('struct ' if die.tag[7] == 's' else 'union ') + name, size)
            for c in die.iter_children():
                if c.tag == 'DW_TAG_member':
                    off = c.attributes['DW_AT_data_member_location'].value \
                        if 'DW_AT_data_member_location' in c.attributes else 0
                    fname = c.attributes['DW_AT_name'].value.decode() if 'DW_AT_name' in c.attributes else ''
                    t.fields.append((off, fname, self.die(c.get_DIE_from_attribute('DW_AT_type'))))
        elif die.tag == 'DW_TAG_typedef':
            base = sub()
            if base.kind in ('int', 'float'):
                t = T(base.kind, name, base.size, base.signed)
            elif base.kind == 'struct':
                t = T('struct', name, base.size)
                t.fields = base.fields
                if base.name.startswith('struct _lv_'): base.name = name    # LVGL's callbacks name the tag, everybody else the type
                if not base.size:
                    t.base = base
            else:
                t = base
            self.cache[key] = t
        elif die.tag == 'DW_TAG_array_type':
            t = sub()
            dims = []
            for c in die.iter_children():
                if c.tag == 'DW_TAG_subrange_type':
                    if 'DW_AT_upper_bound' in c.attributes:
                        dims.append(c.attributes['DW_AT_upper_bound'].value + 1)
                    elif 'DW_AT_count' in c.attributes:
                        dims.append(c.attributes['DW_AT_count'].value)
                    else:
                        dims.append(0)
            for d in reversed(dims):
                t = arr(t, d)
            self.cache[key] = t
        elif die.tag == 'DW_TAG_enumeration_type':
            t = self.cache[key] = T('int', name and 'enum ' + name or 'int', size or 4, False)
        elif die.tag in ('DW_TAG_const_type', 'DW_TAG_volatile_type', 'DW_TAG_restrict_type'):
            t = self.cache[key] = sub()
        elif die.tag == 'DW_TAG_subroutine_type':
            t = self.cache[key] = T('func')
            t.to = sub()
            t.args = [self.die(c.get_DIE_from_attribute('DW_AT_type')) for c in die.iter_children()
                      if c.tag == 'DW_TAG_formal_parameter']
        else:
            t = self.cache[key] = T('int', die.tag, size or 4)
        return t

    def parse(self, text):
        """'char *name[3]' -> (name, T). Function pointers: 'ret (*name)(args)'."""
        text = ' '.join(text.replace('const ', '').split())
        m = re.fullmatch(r'(.+?)\(\*(\w*)(?:\[(\d+)\])?\)\((.*)\)', text)
        if m:
            f = T('func', m[4])
            f.to = self.parse(m[1] + ' x')[1]
            f.args = [] if m[4] in ('', 'void') else [self.parse(a)[1] for a in m[4].split(',')]
            return m[2], arr(ptr(f), int(m[3])) if m[3] else ptr(f)
        m = re.fullmatch(r'((?:struct |union |enum |unsigned |signed |long )*\w+)\s*(\**)\s*(\w*)\s*((?:\[\w*\])*)', text)
        if not m:
            raise ValueError(f'cannot parse {text!r}')
        base, stars, name, dims = m.groups()
        if not stars and not name and base not in self.named:
            words = base.rsplit(' ', 1)
            if len(words) == 2 and words[0] in self.named:
                base, name = words
        base = {'long int': 'long', 'unsigned char': 'unsigned char'}.get(base, base)
        if base not in self.named:
            if base in ('unsigned', 'long', 'signed') or base.startswith(('unsigned', 'signed')):
                raise ValueError(base)
            self.named[base] = T('struct', base, 0)
        t = self.named[base]
        for _ in stars:
            t = ptr(t)
        for d in reversed(re.findall(r'\[(\w*)\]', dims)):
            t = arr(t, int(d, 0) if d else 0)
        return name, t

    def proto(self, text):
        """'int name(char *a, int b, ...)' -> (name, ret, [(argname, T)], variadic)."""
        text = ' '.join(text.split())
        text = re.sub(r'(\w) \(', r'\1(', text)
        m = re.fullmatch(r'(.+?)\b(\w+)\((.*)\)', text)
        if not m:
            raise ValueError(f'cannot parse prototype {text!r}')
        ret = self.parse(m[1].strip() + ' x' if not m[1].rstrip().endswith('*') else m[1].strip() + 'x')[1]
        if m[1].startswith('const ') and ret.kind == 'ptr':
            ret = ptr(ret.to, const=True)
        args, var, depth, cur = [], False, 0, ''
        parts = []
        for ch in m[3]:
            depth += (ch == '(') - (ch == ')')
            if ch == ',' and depth == 0:
                parts.append(cur)
                cur = ''
            else:
                cur += ch
        if cur.strip():
            parts.append(cur)
        for p in parts:
            p = p.strip()
            if p == '...':
                var = True
            elif p != 'void':
                name, t = self.parse(p)
                args.append((name, ptr(t.to, const=True) if p.startswith('const ') and t.kind == 'ptr' else t))
        return m[2], ret, args, var
