"""Place each local's declaration at its first use in the innermost block that holds all its uses; reuse names in blocks apart."""
import re
STR = re.compile(r'"(?:[^"\\]|\\.)*"')
PARAMS = set()
def bare(l): return STR.sub(lambda m: '"' + ' ' * (len(m[0]) - 2) + '"', l)
def indent(l): return len(l) - len(l.lstrip(' '))
def structure(lines):
    """For each line the tuple of open block ids (index of the line that opened it)."""
    stack, out = [], []
    for i, l in enumerate(lines):
        t = bare(l).strip()
        if t.startswith('}'): stack.pop()
        out.append(tuple(stack))
        if t.endswith('{'): stack.append(i)
    return out
def path_of(lines, S, use, n):
    """The innermost block that holds every use of n; a for loop's own variable lives in its header's block."""
    first, common = use[0], S[use[0]]
    if re.match(rf' *for \({re.escape(n)} = ', lines[first]) and all(first in S[i] for i in use[1:]):
        return common + (first,)
    for i in use[1:]:
        k = 0
        while k < len(common) and k < len(S[i]) and common[k] == S[i][k]: k += 1
        common = common[:k]
    # a switch body takes no declaration between its labels
    while common and bare(lines[common[-1]]).strip().startswith('switch'): common = common[:-1]
    return common


LABEL = re.compile(r'( *)(?:case .+|default):$')
DECLARED = re.compile(r' *(?:static )?(?:struct |unsigned |signed |long )*[A-Za-z_]\w*[ *]+\(?\**\w+(?:\[[^]]*\])*\)?(?:\([^=]*\))?(?: = .*|;|\))$')
def braced(lines):
    """(Each arm of a switch as a block, so that it can hold declarations; the lines of arms that are none in stock.)"""
    out, open_, soft = [], [], set()
    for i, l in enumerate(lines):
        while open_ and l.strip() and indent(l) <= open_[-1]: out.append(' ' * open_.pop() + '}')
        out.append(l)
        if LABEL.match(bare(l)) and i + 1 < len(lines) and indent(lines[i + 1]) > indent(l): soft.add(len(out) - 1); out[-1] += ' {'; open_.append(indent(l))
    return out, soft
def unbraced(lines):
    """Takes the braces off the arms that declare nothing."""
    out, keep = [], []
    for i, l in enumerate(lines):
        if LABEL.match(bare(l)[:-2]) and l.endswith(': {'):
            pad = indent(l)
            end = next(k for k in range(i + 1, len(lines)) if lines[k] == ' ' * pad + '}')
            keep.append((end, any(indent(x) == pad + 4 and DECLARED.match(bare(x)) and not x.strip().startswith(('return', 'goto')) for x in lines[i + 1:end])))
            out.append(l if keep[-1][1] else l[:-2])
        elif keep and keep[-1][0] == i:
            if keep.pop()[1]: out.append(l)
        else: out.append(l)
    return out


def place(lines, types, apart=(), depth={}):
    """types: name -> T; apart: names set after their declaration; depth: name -> how far below fp the slot lies.

    gcc's slots show the order of the declarations of what lies in memory: structs, arrays, variables whose address is
    taken, block by block from the outside, the large ones of inner blocks aside. Everything else follows its first use."""
    lines, soft = braced(lines)
    S = structure(lines)
    text = [bare(l) for l in lines]
    blocks, first, memory = {}, {}, []
    for n in types:
        pat = re.compile(rf'(?<![\w.>]){re.escape(n)}\b(?!\()')
        use = [i for i, l in enumerate(text) if pat.search(l)]
        if not use: continue
        blocks[n], first[n] = path_of(lines, S, use, n), use[0]
        if n not in depth: continue
        if types[n].kind in ('arr', 'struct') or any(re.search(rf'&{re.escape(n)}\b(?![\[.-])', text[i]) for i in use):
            while blocks[n] and blocks[n][-1] in soft: blocks[n] = blocks[n][:-2]
            if types[n].size < 32 or not blocks[n]: memory.append(n)
    memory.sort(key=depth.get)

    def in_header(i): return re.match(r' *switch', text[i]) is not None
    for n, after in reversed(list(zip(memory, memory[1:]))):
        limit = blocks[after][-1] if blocks[after] else -1
        while blocks[n] and (blocks[n][-1] > limit or in_header(blocks[n][-1])): blocks[n] = blocks[n][:-1]

    def line_in(block, i):
        """The line of the block that holds line i."""
        while S[i] != block and i != (block[-1] if block else -1): i -= 1
        while text[i].strip().startswith('}'):
            i -= 1
            while S[i] != block: i -= 1
        return i
    at = {n: line_in(blocks[n], first[n]) for n in blocks}
    for n, after in reversed(list(zip(memory, memory[1:]))):
        if blocks[n] == blocks[after]: at[n] = min(at[n], at[after])

    before = {}
    lines = list(lines)
    rank = {n: i for i, n in enumerate(memory)}
    for n in sorted(blocks, key=lambda n: rank.get(n, 1000)):
        block, i, t = blocks[n], at[n], types[n]
        if block and i == block[-1]:    # in the header of its for loop
            lines[i] = lines[i].replace(f'for ({n} = ', f'for ({t.decl(n)} = ', 1)
            continue
        pad = ' ' * (indent(lines[block[-1]]) + 4 if block else 4)
        eq = re.match(rf'{pad}{re.escape(n)} = (.*)$', lines[i])
        if i == first[n] and eq and n not in apart:
            lines[i] = f'{pad}{t.decl(n)} = ' + re.sub(r'^\(\w+\)(\w+__INIT)', r'\1', eq[1])
        else:
            before.setdefault(i, []).append(f'{pad}{t.decl(n)};')
    lines = [x for i, l in enumerate(lines) for x in before.get(i, []) + [l]]
    for n, t in types.items():
        if t.kind in ('arr', 'struct') and t.size > 4:
            a = n if t.kind == 'arr' else '&' + n
            lines = [l.replace(f'memset({a}, 0, {t.size})', f'memset({a}, 0, sizeof({n}))').replace(f'snprintf({a}, {t.size}, ', f'snprintf({a}, sizeof({n}), ').replace(f'], {t.size} - ', f'], sizeof({n}) - ' if f'(&{n}[' in l else f'], {t.size} - ').replace(f'{n}, {t.size})', f'{n}, sizeof({n}))') for l in lines]
    return rename(open_tails(unbraced(cleared(lines))), types)


def open_tails(lines):
    """A bare block that ends its parent needs no braces: its declarations stand behind the parent's other statements."""
    declared = re.compile(r'^ *(?:struct )?[A-Za-z_]\w*(?: \w+)*[ *]+(\w+)(?:\[\w+\])*(?: = .*|;)$')
    i = 0
    while i < len(lines):
        if lines[i].strip() != '{': i += 1; continue
        pad = lines[i][:indent(lines[i])]
        end = next(k for k in range(i + 1, len(lines)) if lines[k] == pad + '}')
        top = i
        while top > 0 and (indent(lines[top - 1]) >= len(pad) or not lines[top - 1].strip()): top -= 1
        def names(a, b, depth): return {m[1] for l in lines[a:b] if indent(l) == depth and not l.strip().startswith('return') for m in [declared.match(l)] if m}
        if (end + 1 == len(lines) or indent(lines[end + 1]) < len(pad)) and not names(i + 1, end, len(pad) + 4) & names(top, i, len(pad)):
            lines = lines[:i] + [l[4:] for l in lines[i + 1:end]] + lines[end + 1:]
        else: i += 1
    return lines


def cleared(lines):
    """A buffer cleared where it is declared is '= {0}': gcc splits a far slot's address in another way for a memset."""
    text = re.sub(r'(?m)^( *(?!MsgFrame )(?:\w+ )+(\w+));\n *memset\(&\2, 0, sizeof\(\2\)\);$', r'\1 = {0};', '\n'.join(lines))
    return re.sub(r'(?m)^( *(?:\w+ )+(\w+)(?:\[\d+\])+);\n *memset\(\2, 0, sizeof\(\2\)\);$', r'\1 = {0};', text).split('\n')


def rename(lines, types):
    """len2 becomes len where no other len is in reach."""
    for n in sorted(types):
        m = re.fullmatch(r'([A-Za-z]\w*?[A-Za-z]|[ijk])(\d)', n)
        if not m or m[1] in ('fan', 'point') or re.fullmatch(r'[vbz][0-9a-f]+', n): continue
        S = structure(lines)
        def decl(x):
            p = re.compile(rf'^ *(?:for \()?(?:struct )?[A-Za-z_][\w ]*[ *]+{x}(?:\[[^\]]*\])*(?: = .*|;)?$|^ *for \(\w+ {x} = ')
            return [i for i, l in enumerate(lines) if p.match(bare(l)) and not bare(l).strip().startswith('return')]
        d = decl(n)
        if len(d) != 1: continue
        def span(at):
            k = at + 1
            own = S[at] + ((at,) if bare(lines[at]).strip().startswith('for (') else ())
            while k < len(lines) and S[k][:len(own)] == own: k += 1
            return at, k
        a0, a1 = span(d[0])
        ok = all(b1 <= a0 or a1 <= b0 for b0, b1 in map(span, decl(m[1]))) and m[1] not in PARAMS
        if ok:
            word = re.compile(rf'({STR.pattern})|(?<![\w.>]){n}\b')    # a text that holds the name stays as it is
            lines = [word.sub(lambda w: w[1] or m[1], l) if a0 <= i < a1 else l for i, l in enumerate(lines)]
    return lines
