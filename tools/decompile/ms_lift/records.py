"""Structures nobody has described yet: which offsets the code uses behind one pointer, or behind one address with a step.

A place is ('p', function, frame offset), ('n', function name, n-th argument), ('g', address) for a pointer kept there, or
('s', address) for the records themselves. Places that hand their pointer on to each other hold the same structure.
"""
from collections import Counter, defaultdict

import ctypes_db as C

ALLOCATES = {'malloc': 0, 'lv_mem_alloc': 0}    # which argument is the size


class Records:
    def __init__(self, one):
        self.one = one    # the same object for equal types
        self.parent, self.fields, self.sizes, self.known = {}, defaultdict(dict), defaultdict(set), {}

    def top(self, place):
        while self.parent.setdefault(place, place) != place:
            place = self.parent[place]
        return place

    def join(self, a, b):
        self.parent[self.top(a)] = self.top(b)

    def use(self, place, offset, size, kind, hint, step=0):
        """The code reads or writes size bytes at offset behind place; step: the size of one record of an array."""
        if offset >= 0x10000:    # an address: the place holds an index into that array
            return
        self.top(place)
        if step:
            self.sizes[place].add(step)
            offset %= step
        _, votes = self.fields[place].setdefault((offset, size), (kind, Counter()))
        if hint is not None and hint.size == size:
            votes[self.one(hint)] += 1

    def described(self):
        """place -> the structure a header describes, for every place that hands its pointer on to a known one."""
        types = {self.top(place): t for place, t in self.known.items()}
        return {place: types[self.top(place)].to for place in list(self.parent) if self.top(place) in types}

    def found(self, plain):
        """[(places, structure)] of every group whose offsets say it is one; what a header describes is left alone."""
        groups = defaultdict(list)
        for place in list(self.parent):
            groups[self.top(place)].append(place)
        out = []
        for places in groups.values():
            merged = {}
            for place in places:
                for at, (kind, votes) in self.fields.get(place, {}).items():
                    merged.setdefault(at, (kind, Counter()))[1].update(votes)
            if any(place in self.known for place in places) or not any(offset for offset, _ in merged):
                continue
            size = max((s for place in places for s in self.sizes.get(place, ())), default=0)
            record, end = C.T('struct', '', 0), 0
            for (offset, width), (kind, votes) in sorted(merged.items()):
                if offset < end or offset < 0:
                    continue    # a part of the field before it
                best = [t for t, _ in votes.most_common() if t.kind != 'void']
                t = next((t for t in best if t.kind == 'ptr' and t.to.kind != 'void'), None) or next(iter(best), None) or plain(width, kind)
                record.fields.append((offset, '', t))
                end = offset + width
            record.size = max(size, end + 3 & ~3)
            out.append((sorted(places, key=str), record))
        return sorted(self.merged(out), key=lambda x: str(x[0]))

    def merged(self, found):
        """A function often touches a few fields of a record alone: such a part goes to the one other record that has the same
        types there, all of its fields or at least three."""
        def fields(record):
            return {(offset, t.size): t.decl('') for offset, _, t in record.fields}
        def fits(part, whole):
            a, b = fields(part), fields(whole)
            shared = a.keys() & b.keys()
            return all(a[at] == b[at] for at in shared) and (len(shared) == len(a) or len(shared) >= 3) \
                and not any(x < y + n and y < x + m for x, m in a.keys() - shared for y, n in b)
        out = sorted(found, key=lambda x: -len(x[1].fields))
        for n in range(len(out) - 1, 0, -1):
            places, part = out[n]
            whole = [m for m in range(n) if fits(part, out[m][1])]
            if len(whole) == 1:
                others, record = out[whole[0]]
                have = fields(record)
                record.fields = sorted([*record.fields, *(f for f in part.fields if (f[0], f[2].size) not in have)], key=lambda f: f[0])
                record.size = max(record.size, part.size)
                out[whole[0]] = (sorted([*others, *places], key=str), record)
                del out[n]
        return out


def name_fields(record):
    """obj, text, number, flag ... with the offset behind it: a first name, which the reader of the code changes."""
    for n, (offset, _, t) in enumerate(record.fields):
        word = 'text' if t.kind == 'ptr' and t.to.name == 'char' else 'obj' if t.kind == 'ptr' and t.to.name == 'lv_obj_t' else \
            'pointer' if t.kind == 'ptr' else 'flag' if t.name == 'bool' else 'value'
        record.fields[n] = (offset, f'{word}{offset:x}', t)
