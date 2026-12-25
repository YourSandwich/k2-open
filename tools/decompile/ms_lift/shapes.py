"""Find how a function was branched when it differs from stock only in its jumps.

    python3 shapes.py SOURCE.c [FUNCTION...]     all functions of the file that differ, without names

C has several ways to write one thing: if or switch, break or return, an else or an early end, a default or none. At -O0 gcc gives
each its own jumps and nops. Every round changes the best forms of a function in one place, compiles all of them and keeps the ones
nearest to stock. A form that is stock's own code goes into the source; the nearest of the others are printed.
The file needs its parity table (check.sh) and has to compile. A function further than FAR from stock needs a hand first.

Exit 0: no function is left that differs; 1: some are; 2: input it cannot use.
"""
import os
import re
import subprocess
import sys
import tempfile
from collections.abc import Iterator
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import paths
import symbols

ROUNDS, BEAM, FAR = 8, 6, 250
FORMS_PER_FILE, COMPILERS = 400, 4
FUNCTION = re.compile(r'^(?:static )?[\w ]+[ *](\w+)\([^;{}]*\)\n\{\n', re.M)
ENDS = ('break;', 'return;', 'continue;')
OPPOSITE = {'==': '!=', '!=': '==', '<=': '>', '>=': '<', '<': '>=', '>': '<='}
IF = re.compile(r'if \((.*)\) \{')
QUOTED = re.compile(r'"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)\'')
Code = list[str]


class ShapesError(Exception):
    """The source, its table or the lifter's listing cannot be used."""


# stock's code and ours, one normalised line per instruction

def normal(base: int, op: str, arg: str) -> str:
    """An instruction without what only moves it: addresses of data, distances to constants."""
    if op.startswith('vmov.f') and (value := re.search(r'@ 0x[0-9a-f]+\s+(-?[\d.e+-]+)$', arg)):
        arg = re.sub(r'#.*', '#' + value[1], arg)
    arg = re.sub(r'\s*[@;<].*', '', arg).strip()
    if op == 'bl':
        arg = ''
    elif op.startswith('b') and op not in ('bic', 'bfi', 'bfc', 'bx', 'blx') and re.match('[0-9a-f]+$', arg):
        arg = f'+{int(arg, 16) - base:x}'
    elif op in ('movw', 'movt'):
        arg = arg.split(',')[0]
    return f'{op} {re.sub(r"#[0-9]+", "#", arg) if "[pc" in arg else arg}'


def without_constants(code: Code) -> Code:
    code = [line for line in code if not line.startswith(('.word', 'andeq'))]
    while code and code[-1].startswith('nop'):    # it aligns the constants behind the code
        code.pop()
    return code


def stock_code(listing: dict[int, tuple[str, str]], start: int, end: int) -> Code:
    """The instructions of start..end without the jump tables and constants among them."""
    data: set[int] = set()
    for at in range(start, end, 4):
        op, arg = listing.get(at, ('', ''))
        if op == 'ldrls' and arg.startswith('pc, [pc') and (last := re.match(r'r\d+, #(\d+)', listing[at - 4][1])):
            data.update(range(at + 8, at + 12 + 4 * int(last[1]), 4))
        elif at not in data and (constant := re.match(r'\w+, \[pc, #(-?\d+)\]', arg)):
            place = at + 8 + int(constant[1])
            data.update((place, place + 4) if op == 'vldr' and arg.startswith('d') else (place,))
    return without_constants([normal(start, *listing[at]) for at in range(start, end, 4) if at in listing and at not in data])


def common(a: Code, b: Code) -> int:
    """Length of the longest common subsequence, with one bit for each line of a (Hyyro's way)."""
    at: dict[str, int] = {}
    for bit, line in enumerate(a):
        at[line] = at.get(line, 0) | 1 << bit
    every = row = (1 << len(a)) - 1
    for line in b:
        hit = row & at.get(line, 0)
        row = (row + hit | row - hit) & every
    return len(a) - row.bit_count()


def distance(stock: Code, ours: Code) -> int:
    """0 when equal; else 3 for each instruction that differs and 1 for each jump with another aim."""
    plain = [[re.sub(r'^(b\w*) \+.*', r'\1', line) for line in code] for code in (stock, ours)]
    return 3 * (len(stock) + len(ours)) - 4 * common(*plain) - 2 * common(stock, ours)


# the source

def split(text: str) -> tuple[str, list[tuple[str, str]]]:
    """What stands before the first function, then name and text of each."""
    starts = [(m.start(), m[1]) for m in FUNCTION.finditer(text)]
    if not starts:
        raise ShapesError('no function in the source')
    ends = [at for at, _ in starts[1:]] + [len(text)]
    return text[:starts[0][0]], [(name, text[at:end]) for (at, name), end in zip(starts, ends)]


def objects(source: Path, head: str, forms: list[tuple[str, str]], place: int, out: Path) -> dict[int, Code]:
    """Compile forms (name, text) as one file beside the source; {number of the form: its code}, without those that do not compile."""
    trial = source.with_name(f'shapes{os.getpid()}_{place}.c')
    built, left = out / f'{trial.stem}.o', dict(enumerate(forms))
    environment = os.environ | {'K2_MS_PROGRAM': paths.PROGRAM, 'K2_MS_WERROR': ''}
    try:
        while left:
            lines, owner = head.split('\n')[:-1], {}
            for number, (name, text) in left.items():
                text = re.sub(rf'\b{name}\(', f'{name}_form{number}(', re.sub(r'^static ', '', text), count=1)
                owner |= {len(lines) + k: number for k in range(1, text.count('\n') + 2)}
                lines += ['__attribute__((used)) ' + text.rstrip('\n').split('\n')[0], *text.rstrip('\n').split('\n')[1:]]
            trial.write_text('\n'.join(lines) + '\n')
            run = subprocess.run([paths.ROOT / 'tests/master_server/build.sh', out, trial.relative_to(paths.ROOT)], cwd=paths.ROOT, env=environment,
                                 capture_output=True, text=True, check=False)
            if run.returncode == 0:
                return read_object(built)
            broken = {owner.get(int(line)) for line in re.findall(rf'{trial.stem}\.c:(\d+):\d+: error', run.stderr)}
            if None in broken or not broken:
                raise ShapesError(f'{source.name} does not compile: {run.stderr.strip()[-600:]}')
            left = {number: form for number, form in left.items() if number not in broken}
        return {}
    finally:
        trial.unlink(missing_ok=True)
        built.unlink(missing_ok=True)


def read_object(built: Path) -> dict[int, Code]:
    dump = subprocess.run(['arm-none-eabi-objdump', '-d', '--no-show-raw-insn', built], capture_output=True, text=True, check=True).stdout
    code = {}
    for function in re.finditer(r'(?m)^([0-9a-f]+) <\w+_form(\d+)>:\n((?:.+\n)*)', dump):
        base, lines = int(function[1], 16), re.finditer(r'(?m)^\s*[0-9a-f]+:\t(\S+)\t?(.*)$', function[3])
        code[int(function[2])] = without_constants([normal(base, m[1], m[2]) for m in lines])
    return code


def compiled(source: Path, head: str, forms: list[tuple[str, str]]) -> dict[int, Code]:
    parts = [forms[k:k + FORMS_PER_FILE] for k in range(0, len(forms), FORMS_PER_FILE)]
    with tempfile.TemporaryDirectory(prefix='shapes_', dir=paths.WORK) as out, ThreadPoolExecutor(COMPILERS) as pool:
        done = pool.map(lambda job: objects(source, head, job[1], job[0], Path(out)), enumerate(parts))
        return {place * FORMS_PER_FILE + number: code for place, part in enumerate(done) for number, code in part.items()}


# the changes

def indent(line: str) -> int:
    return len(line) - len(line.lstrip())


def shift(lines: Code, by: int) -> Code:
    return [line if not line.strip() else ' ' * by + line if by > 0 else line[-by:] for line in lines]


def block_end(lines: Code, start: int) -> int:
    """The line that closes the block opened at line start."""
    depth, at = 1, start
    while depth:
        at += 1
        for c in QUOTED.sub('', lines[at]):
            depth += (c == '{') - (c == '}')
            if not depth:
                break
    return at


def negated(condition: str) -> str | None:
    """The opposite of a condition, or None when it is not made of plain comparisons joined by one kind of && or ||."""
    parts = re.split(r' (&&|\|\|) ', condition)
    joints = set(parts[1::2])
    if len(joints) > 1:
        return None
    turned = []
    for part in parts[::2]:
        signs = re.findall(r'==|!=|<=|>=|<|>', re.sub(r'<<|>>|->', '', part))
        if re.fullmatch(r'!?\w+(\([^()]*\))?', part):
            turned.append(part[1:] if part[0] == '!' else '!' + part)
        elif len(signs) == 1 and part.count('(') == part.count(')'):
            turned.append(re.sub(r' (==|!=|<=|>=|<|>) ', lambda m: f' {OPPOSITE[m[1]]} ', part, count=1))
        else:
            return None
    return (' || ' if joints == {'&&'} else ' && ').join(turned)


def end_changes(lines: Code, at: int) -> Iterator[Code]:
    """Another end of the block, or none."""
    word, pad = lines[at].strip(), ' ' * indent(lines[at])
    if word in ENDS:
        yield lines[:at] + lines[at + 1:]
        yield from (lines[:at] + [pad + other] + lines[at + 1:] for other in ENDS if other != word)
        if lines[at - 1].strip() == 'default:':
            yield lines[:at - 1] + lines[at + 1:]
    elif word.startswith('} else') and lines[at - 1].strip() not in ENDS:
        yield lines[:at] + [pad + '    return;'] + lines[at:]


def switch_changes(lines: Code, at: int) -> Iterator[Code]:
    """A default, the end of a case, an if in place of a switch with one case."""
    found = re.fullmatch(r'switch \((\w+)\) \{', lines[at].strip())
    if not found:
        return
    end, depth = block_end(lines, at), indent(lines[at])
    pad = ' ' * depth
    cases = [k for k in range(at + 1, end) if indent(lines[k]) == depth and lines[k].lstrip().startswith(('case ', 'default:'))]
    real = [k for k in cases if 'default:' not in lines[k]]
    if real == cases:
        yield from (lines[:end] + [pad + 'default:', pad + '    ' + word] + lines[end:] for word in ('break;', 'return;'))
    for stop in [*cases[1:], end]:
        if lines[stop - 1].strip() == '}' or (indent(lines[stop - 1]) == depth + 4 and lines[stop - 1].strip() not in ENDS):
            yield from (lines[:stop] + [pad + '    ' + word] + lines[stop:] for word in ('break;', 'return;'))
    if len(real) == 1:
        stop = next((k for k in cases if k > real[0]), end)
        inner = lines[real[0] + 1:stop]
        if inner and inner[-1] == pad + '    break;':
            inner.pop()
        if pad + '    break;' not in inner:
            yield lines[:at] + [f'{pad}if ({found[1]} == {lines[real[0]].strip()[5:-1]}) {{', *inner, pad + '}'] + lines[end + 1:]


def if_changes(lines: Code, at: int) -> Iterator[Code]:
    """An else or an early end, the condition turned round, two conditions in one or apart, a switch in place of an if."""
    found = IF.fullmatch(lines[at].strip())
    if not found:
        return
    condition, turned, end = found[1], negated(found[1]), block_end(lines, at)
    pad, inner = ' ' * indent(lines[at]), lines[at + 1:end]
    if lines[end].strip() == '} else {':
        end2 = block_end(lines, end)
        other = lines[end + 1:end2]
        yield from (lines[:end] + [pad + '    ' + word, pad + '}'] + shift(other, -4) + lines[end2 + 1:] for word in ENDS)
        if turned:
            yield lines[:at] + [f'{pad}if ({turned}) {{', *other, pad + '} else {', *inner] + lines[end2:]
        if other and other[-1].strip() in ENDS:
            yield lines[:end2 - 1] + lines[end2:]
    if lines[end].strip() != '}':
        return
    behind = next((k for k in range(end + 1, len(lines)) if lines[k].strip() and indent(lines[k]) < len(pad)), len(lines))
    tail = lines[end + 1:behind]
    last = inner[-1].strip() if inner else ''
    if last in ENDS and len(inner) > 1 and tail:
        yield lines[:end - 1] + [pad + '} else {', *shift(tail, 4), pad + '}'] + lines[behind:]
    if turned and last in ENDS and len(inner) == 1 and tail:
        yield lines[:at] + [f'{pad}if ({turned}) {{', *shift(tail, 4), pad + '}'] + lines[behind:]
        yield lines[:at] + [f'{pad}if ({turned}) {{', *shift(tail, 4), pad + '} else {', *inner, pad + '}'] + lines[behind:]
    if turned and len(inner) > 1 and (not tail or tail[0].strip() in ENDS):
        yield from (lines[:at] + [f'{pad}if ({turned}) {{', pad + '    ' + word, pad + '}'] + shift(inner, -4) + lines[end + 1:] for word in ENDS)
    if len(tail) <= 1:
        for word in ENDS:
            yield lines[:end] + [pad + '} else {', pad + '    ' + word, pad + '}'] + lines[end + 1:]
            yield lines[:end] + [pad + '    ' + word] + lines[end:]
    if ' && ' in condition and ' || ' not in condition:
        first, rest = condition.split(' && ', 1)
        yield lines[:at] + [f'{pad}if ({first}) {{', f'{pad}    if ({rest}) {{', *shift(inner, 4), pad + '    }', pad + '}'] + lines[end + 1:]
    second = IF.fullmatch(inner[0].strip()) if inner else None
    if second and block_end(lines, at + 1) == end - 1 and '||' not in condition + second[1]:
        yield lines[:at] + [f'{pad}if ({condition} && {second[1]}) {{'] + shift(inner[1:-1], -4) + lines[end:]
    if one := re.fullmatch(r"(\w+) == (\w+|'.')", condition):
        case = [f'{pad}switch ({one[1]}) {{', f'{pad}case {one[2]}:', *inner, pad + '    break;']
        yield lines[:at] + [*case, pad + '}'] + lines[end + 1:]
        yield lines[:at] + [*case, pad + 'default:', pad + '    break;', pad + '}'] + lines[end + 1:]


def changes(text: str) -> set[str]:
    """Every form of the function that is one change away."""
    lines = text.rstrip().split('\n')
    out = {'\n'.join(form) + '\n' for at in range(lines.index('{') + 1, len(lines)) for change in (end_changes, switch_changes, if_changes)
           for form in change(lines, at)}
    if lines[-2] == '    return;':
        out.add('\n'.join(lines[:-2] + lines[-1:]) + '\n')
    elif re.match(r'(static )?void ', text):
        out.add('\n'.join([*lines[:-1], '    return;', '}']) + '\n')
    return out


def search(source: Path, head: str, functions: dict[str, str], stock: dict[str, Code]) -> tuple[dict[str, str], dict[str, tuple[int, str]]]:
    """({name: the form equal to stock}, {name: distance and text of the nearest form})"""
    beam: dict[str, list[tuple[int, str]]] = {name: [] for name in functions}
    seen, new, found = {name: {text} for name, text in functions.items()}, list(functions.items()), {}
    for turn in range(ROUNDS + 1):
        for number, code in compiled(source, head, new).items():
            name, text = new[number]
            beam[name].append((distance(stock[name], code), text))
        for name in list(beam):
            beam[name] = sorted(beam[name], key=lambda form: (form[0], len(form[1]), form[1]))[:BEAM]
            if beam[name] and beam[name][0][0] == 0:
                found[name] = beam.pop(name)[0][1]
            elif not beam[name] or (turn == 0 and beam[name][0][0] > FAR):
                print(f'{name}: {beam[name][0][0] if beam[name] else "does not compile"}, left to the hand')
                del beam[name]
        new = [(name, text) for name, forms in beam.items() for _, form in forms for text in sorted(changes(form) - seen[name])]
        if turn == ROUNDS or not new:
            break
        for name, text in new:
            seen[name].add(text)
        print(f'round {turn + 1}: {len(new)} forms;', *(f'{name} {forms[0][0]}' for name, forms in beam.items()), flush=True)
    return found, {name: forms[0] for name, forms in beam.items()}


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__, file=sys.stderr)
        return 2
    source, wanted = Path(sys.argv[1]).resolve(), sys.argv[2:]
    try:
        text = source.read_text()
        head, functions = split(text)
        table = (paths.TABLES / source.stem / 'parity.tsv').read_text()
        ranges = {f[3]: (int(f[1], 16), int(f[2], 16)) for f in (line.split('\t') for line in table.splitlines()) if f[0] == 'func'}
        if unknown := set(wanted) - ranges.keys() | set(wanted) - dict(functions).keys():
            raise ShapesError(f'not in the source and its table: {" ".join(sorted(unknown))}')
        listing = symbols.listing()
        chosen = {name: body.rstrip() + '\n' for name, body in functions if name in ranges and (not wanted or name in wanted)}
        stock = {name: stock_code(listing, *ranges[name]) for name in chosen}
        declared = head + ''.join(re.sub(r'\n\{\n(?:.*\n)*', ';\n', body, count=1) for _, body in functions)
        found, near = search(source, declared, chosen, stock)
    except (OSError, ShapesError, subprocess.CalledProcessError) as error:
        print(f'{source.name}: {error}', file=sys.stderr)
        return 2
    changed = {name: form for name, form in found.items() if form != chosen[name]}
    for name, form in changed.items():
        text = text.replace(chosen[name], form, 1)
    if changed:
        source.write_text(text)
        print('written:', *changed)
    for name, (left, form) in near.items():
        print(f'/* {name}: {left} from stock */\n{form}')
    return 1 if len(found) < len(chosen) else 0


if __name__ == '__main__':
    sys.exit(main())
