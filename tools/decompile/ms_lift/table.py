"""The parity table of a source file: every function in LO..HI, and the address of everything else its text names.

    python3 table.py NOTES SOURCE.c LO HI     writes tests/<program's folder>/<File>/parity.tsv
"""
import hashlib
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import paths

DATA = {'master-server': 0x23e4f8, 'display-server': 0x12e2b24}    # below it code and constants, above it variables


def externs(lift, source, lo, hi):
    text = source.read_text()
    text += ''.join(f' {message}__pack(' for message in re.findall(r'(?:MSG_FRAME_PACK|PANEL_MESSAGE)\([^,;]+,[^,;]+, (\w+),', text))
    text += ''.join(f' {name}(' for name in re.findall(r'__asm__\("(\w+)"\)', text))    # called without its prototype, as stock does
    sends = 'MSG_REPLY' in text or 'MSG_SEND' in text    # those macros name every module's handle
    headers = ''.join([*(text for _, _, text in paths.headers()), *(p.read_text() for p in source.parent.glob('*.h'))])
    public = set(re.findall(r'^extern [^;(]*?(\w+)(?:\[\w*\])*;', headers, re.M))
    own = {name for a, name in lift.SYM.names.items() if lo <= a < hi}
    words = set(re.findall(r'\w+', text))    # a set first: a search per name takes minutes over a large file

    data = DATA.get(paths.PROGRAM) or min(s[3] for s in lift.SECS if s[2] & 3 == 3)

    def named(a, name):
        """Named by the source: a function it calls or hands on, a variable some header declares."""
        if name in own or name not in words and not (sends and a >= DATA):
            return False
        if a >= data:
            return name in public and re.search(rf'\b{re.escape(name)}\b', text) or sends and re.fullmatch(r'main\w+Handle', name)
        return re.search(rf'(?<!struct )(?<![.>"])\b{re.escape(name)}(\(|\b(?=[,);]))', text)
    out = {a: name for a, name in lift.SYM.names.items() if not lo <= a < hi and named(a, name)}
    for a, (_, c_name, _, _) in lift.PB.items():
        message = re.sub(r'(?<=[a-z0-9])(?=[A-Z])', '_', c_name).lower()
        if re.search(rf'\b{message}__(init|pack)\b', text, re.I):
            out[a] = f'{message}__descriptor'
    # the compiler's own helpers, which no source names: an import in one program, a function in another
    called = {int(arg, 16) for a in range(lo, hi, 4) for op, arg in [lift.INS.get(a, ('', ''))] if op == 'bl'}
    out |= {a: name for a, name in lift.SYM.names.items() if a in called and name.startswith('__aeabi_')}
    for a, name, _ in lift.SYM.globs:
        if name in words:
            out[a] = name
    for a in lift.STARTS:    # a header's inline function names what it calls there, not in this source
        if lo <= a < hi and not re.search(rf'\b{re.escape(lift.SYM.names.get(a, ""))}\([^;]*\)\n\{{', text):
            calls = [int(arg.split()[0], 16) for x in range(a, lift.fend(a), 4) for op, arg in [lift.INS.get(x, ('', ''))] if op == 'bl']
            out |= {c: lift.SYM.names[c] for c in calls if c in lift.SYM.names and not lo <= c < hi}
    return sorted(out.items())


def end(lift, a, hi):
    """Where the function ends: the file's last one without the zero word that fills the object up to 8 bytes."""
    stop = lift.fend(a)
    return stop - 4 if stop == hi and stop % 8 == 0 and lift.INS.get(stop - 4, ('',))[0].startswith('andeq') else stop


def main():
    if len(sys.argv) != 5:
        print(__doc__, file=sys.stderr)
        return 2
    paths.notes, source, lo, hi = Path(sys.argv[1]), sys.argv[2], int(sys.argv[3], 16), int(sys.argv[4], 16)
    import lift
    table = paths.table(Path(source).stem)
    functions = [(a, lift.SYM.names.get(a, f'Fn{a:x}')) for a in lift.STARTS if lo <= a < hi]
    others = externs(lift, paths.ROOT / source, lo, hi)
    table.parent.mkdir(parents=True, exist_ok=True)
    table.write_text('\n'.join([
        f'# {source} against stock {paths.PROGRAM} 1.1.8.0, {lo:#x}-{hi:#x}.',
        f'# Run: python3 -I tests/master_server/static_parity.py {table.relative_to(paths.ROOT)}',
        f'stock\t{"/".join(paths.STOCK.parts[-3:])}\t{hashlib.sha256(paths.STOCK.read_bytes()).hexdigest()}', f'source\t{source}',
        *(f'func\t{a:#x}\t{end(lift, a, hi):#x}\t{name}' for a, name in functions),
        *(f'extern\t{a:#x}\t{name}' for a, name in others)]) + '\n')
    print(f'{table.relative_to(paths.ROOT)}: {len(functions)} functions, {len(others)} other names')
    return 0


if __name__ == '__main__':
    sys.exit(main())
