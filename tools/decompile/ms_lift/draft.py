"""Draft C for functions of a stock program, from its machine code.

    python3 draft.py NOTES ADDR...            print these functions
    python3 draft.py NOTES LO HI OUT.c        write every function that starts in LO..HI, after NOTES/head.c

NOTES is a folder with *.txt (names and types, see README.md), head.c (the file's opening; without it opening.py makes one)
and over/ADDR.c (a function of your own, used in place of the draft). Exit 0: written; 2: input it cannot read.
"""
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import opening
import paths


def structs(lift, notes, public):
    """The structs the notes describe and no header does, as C; what no field covers has a name of its own."""
    out = []
    for note in sorted(notes.glob('*.txt')):
        for line in note.read_text().splitlines():
            word = line.split(None, 2)
            if word and word[0] == 's' and not re.search(rf'\b{word[1]};', public):
                record, lines, end = lift.TY.named[word[1]], [], 0
                for offset, name, t in [*record.fields, (record.size, '', None)]:
                    if offset - end >= (min(t.size, 4) if t else 4) or t and t.size == 1 and offset > end:
                        lines.append(f'    char unknown{end:x}[{offset - end}];\n')
                    if t:
                        lines.append(f'    {t.decl(name)};\n')
                        end = offset + t.size
                out.append(f'typedef struct {word[1]} {{\n' + ''.join(lines) + f'}} {word[1]};\n')
    return '\n'.join(out)


def whole_file(lift, notes, lo, hi, out):
    public = '\n'.join(text for _, _, text in paths.headers())
    declared = set(re.findall(r'\b(\w+)\(', public))
    inline = set(re.findall(r'^static [^;{}]*?\b(\w+)\([^;{}]*\)\s*\{', public.replace('__attribute__((unused)) ', ''), flags=re.M))
    functions = []
    for a in lift.STARTS:
        if not lo <= a < hi or lift.SYM.names.get(a) in inline:
            continue
        by_hand = notes / 'over' / f'{a:x}.c'
        name = lift.SYM.names.get(a, f'Fn{a:x}')
        functions.append((name, by_hand.read_text().rstrip('\n') if by_hand.exists() else lift.Lift(a).render()))
    forward, text = [], []
    for i, (name, body) in enumerate(functions):
        users = [j for j, (_, other) in enumerate(functions) if j != i and re.search(rf'\b{name}\b', other)]
        if name not in declared and users:
            if users[0] < i:
                forward.append(f'static {body.split(chr(10) + "{")[0]};')
            body = 'static ' + body
        text.append(lift.ring_records(body))
    own = notes / 'head.c'
    head = own.read_text() if own.exists() else opening.write(lift, notes, out, lo, hi, '\n'.join([*forward, *text]))
    parts = [head.replace('@STRUCTS@\n', structs(lift, notes, public)), '\n'.join(forward), '\n\n'.join(text)]
    out.write_text('\n'.join(p + '\n' for p in parts if p))
    subprocess.run(['clang-format', '-i', f'--style=file:{paths.TOOL / "style.yaml"}', str(out)], check=True)
    print(f'{out}: {len(functions)} functions, {len(out.read_text().splitlines())} lines')


def main():
    args = sys.argv[1:]
    if len(args) < 2 or not (notes := Path(args[0])).is_dir():
        print(__doc__, file=sys.stderr)
        return 2
    paths.notes = notes
    import lift
    if args[-1].endswith('.c'):
        whole_file(lift, notes, int(args[1], 16), int(args[2], 16), Path(args[3]))
    else:
        for a in args[1:]:
            print(f'/* {a} */\n{lift.ring_records(lift.Lift(int(a, 16)).render())}\n')
    return 0


if __name__ == '__main__':
    sys.exit(main())
