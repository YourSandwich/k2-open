"""Self-test for ms_func_match.py on two real stock builds: the self-match, a moved function with a switch table read as
moved_equal, then mutants of the new build that must flip one row to changed and leave every other row as it was, then
copies of the tool with one guard broken, each of which must fail its case.

usage: python3 tools/decompile/ms_func_match_selftest.py <old elf> <old functions.tsv> <new elf> <new functions.tsv>
Exit 0: every case passed; 1: a case failed; 2: input it cannot read.
"""
import sys
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path
from types import ModuleType

sys.path.insert(0, str(Path(__file__).parent))
import ms_func_match as tool

Changes = list[tuple[int, int]]
TOOL_MUTANTS = [
    ('raw words', "            item = f'{word:08x}'\n", "            item = 'w'\n", 'byte'),
    ('pool tokens', "self.classify(int.from_bytes(data, 'little'), calls)", "'D:pool'", 'pool'),
    ('movw/movt tokens', 'self.classify(pair[2] << 16 | low[2], calls)', "'D:pair'", 'movw'),
    ('callee check', "if pairs.get(x, (None, ''))[0] != y]", 'if False]', 'callee'),
    ('switch tables', 'table_size(words[i - 1], word)', 'None', 'moved_table'),
]


@dataclass(frozen=True)
class Context:
    mod: ModuleType
    old: tool.Side
    new: tool.Side
    new_data: bytes
    new_functions: str
    image: tool.Image
    rows: list[tool.Row]
    candidates: list[tuple[int, int]]
    strings: dict[int, str]


def anchored(rows: list[tool.Row], old: tool.Side, new: tool.Side) -> list[tuple[int, int]]:
    """moved_equal code pairs whose neighbours on both sides are each other's partners, in old entry order."""
    partner = {r.old: r.new for r in rows if r.old is not None and r.new is not None}
    by_old = {r.old: r for r in rows if r.old is not None}
    old_order, new_order = sorted(old.code), sorted(new.code)
    new_index = {entry: i for i, entry in enumerate(new_order)}
    result: list[tuple[int, int]] = []
    for i in range(1, len(old_order) - 1):
        row = by_old[old_order[i]]
        if row.status != 'moved_equal' or row.method != 'hash' or row.new is None:
            continue
        j = new_index[row.new]
        if 0 < j < len(new_order) - 1 and partner.get(old_order[i - 1]) == new_order[j - 1] \
                and partner.get(old_order[i + 1]) == new_order[j + 1]:
            result.append((old_order[i], row.new))
    return result


def pool_strings(mod: ModuleType, image: tool.Image, side: tool.Side) -> dict[int, str]:
    """Every .rodata string a pc-relative load of the build points at: address -> text as hex."""
    found: dict[int, str] = {}
    for entry in sorted(side.code):
        for j, word in enumerate(image.words(entry, side.sizes[entry])):
            load = mod.pc_load(entry + 4 * j, word)
            if load is not None and load[2]:
                value = int.from_bytes(image.read(load[0], 4), 'little')
                section = image.section_at(value)
                text = image.string_at(value, section) if section is not None and section.name == '.rodata' else None
                if text is not None:
                    found[value] = text
    return found


def other_string(ctx: Context, value: int) -> int | None:
    """Address of a pool string with other text than the .rodata string at value, or None when value is none."""
    section = ctx.image.section_at(value)
    text = ctx.image.string_at(value, section) if section is not None and section.name == '.rodata' else None
    return None if text is None else next((a for a, t in sorted(ctx.strings.items()) if t != text), None)


def encode_mov(word: int, imm16: int) -> int:
    return (word & 0xFFF0F000) | (imm16 >> 12 & 0xF) << 16 | (imm16 & 0xFFF)


def flips_one_row(ctx: Context, buffer: bytearray, o: int, method: str | None) -> str | None:
    rows = ctx.mod.match(ctx.old, ctx.mod.load_side(bytes(buffer), ctx.new_functions, 'mutant'))
    differing = [b for a, b in zip(ctx.rows, rows) if a != b]
    if len(rows) != len(ctx.rows) or len(differing) != 1:
        return f'{len(differing)} rows differ, {len(rows)} rows against {len(ctx.rows)}'
    row = differing[0]
    if row.old != o or row.status != 'changed' or (method is not None and row.method != method):
        return f'row {row.old} reads {row.status} by {row.method}'
    return None


def mutate(ctx: Context, name: str, find: Callable[[int, tuple[int, ...]], Changes | None],
           method: str | None = None) -> str | None:
    """Applies find's word changes to the first anchored candidate it accepts; that row alone must flip."""
    for o, n in ctx.candidates:
        changes = find(n, ctx.image.words(n, ctx.new.sizes[n]))
        if changes is None:
            continue
        buffer = bytearray(ctx.new_data)
        for addr, value in changes:
            section = ctx.image.section_at(addr)
            assert section is not None
            offset = section.offset + addr - section.addr
            buffer[offset:offset + 4] = value.to_bytes(4, 'little')
        return flips_one_row(ctx, buffer, o, method)
    return f'no anchored moved_equal function with {name}'


def plain(mod: ModuleType, addr: int, word: int, previous: int) -> bool:
    return not (mod.is_branch(word) or mod.pc_load(addr, word) or mod.movw_movt(word) or mod.adr_target(addr, word)
                or mod.table_size(previous, word) is not None)


def case_self(ctx: Context) -> str | None:
    rows = ctx.mod.match(ctx.old, ctx.old)
    wrong = [r for r in rows if r.status != 'equal']
    return f'{len(wrong)} of {len(rows)} rows not equal' if wrong else None


def case_moved_table(ctx: Context) -> str | None:
    for row in ctx.rows:
        if row.status == 'moved_equal' and row.new in ctx.new.code:
            words = ctx.image.words(row.new, ctx.new.sizes[row.new])
            if any(ctx.mod.table_size(a, b) is not None for a, b in zip(words, words[1:])):
                return None
    return 'no moved_equal function holds a switch table'


def case_byte(ctx: Context) -> str | None:
    def find(n: int, words: tuple[int, ...]) -> Changes | None:
        return [(n, words[0] ^ 0x01)] if plain(ctx.mod, n, words[0], 0) else None
    return mutate(ctx, 'a plain first word', find)


def case_pool(ctx: Context) -> str | None:
    def find(n: int, words: tuple[int, ...]) -> Changes | None:
        for j, word in enumerate(words):
            load = ctx.mod.pc_load(n + 4 * j, word)
            if load is not None and load[2] and n <= load[0] < n + ctx.new.sizes[n]:
                other = other_string(ctx, int.from_bytes(ctx.image.read(load[0], 4), 'little'))
                if other is not None:
                    return [(load[0], other)]
        return None
    return mutate(ctx, 'a pool string pointer', find)


def case_movw(ctx: Context) -> str | None:
    def find(n: int, words: tuple[int, ...]) -> Changes | None:
        for j in range(1, len(words)):
            low, high = ctx.mod.movw_movt(words[j - 1]), ctx.mod.movw_movt(words[j])
            if low is None or high is None or (low[0], high[0]) != ('movw', 'movt') or low[1] != high[1]:
                continue
            other = other_string(ctx, high[2] << 16 | low[2])
            if other is not None:
                return [(n + 4 * (j - 1), encode_mov(words[j - 1], other & 0xFFFF)),
                        (n + 4 * j, encode_mov(words[j], other >> 16))]
        return None
    return mutate(ctx, 'a movw/movt string pointer', find)


def case_callee(ctx: Context) -> str | None:
    paired = {r.new for r in ctx.rows if r.old in ctx.old.code and r.new is not None}

    def find(n: int, words: tuple[int, ...]) -> Changes | None:
        for j, word in enumerate(words):
            addr = n + 4 * j
            if ctx.mod.is_branch(word) and word & 0x01000000 and word >> 28 != 0xF:
                target = ctx.mod.branch_target(addr, word)
                other = min((e for e in paired if e not in (target, n)), default=None)
                if target in paired and other is not None:
                    return [(addr, (word & 0xFF000000) | ((other - addr - 8) >> 2 & 0xFFFFFF))]
        return None
    return mutate(ctx, 'a bl to a paired function', find, 'callee')


def case_table(ctx: Context) -> str | None:
    def find(n: int, words: tuple[int, ...]) -> Changes | None:
        for j in range(1, len(words)):
            count = ctx.mod.table_size(words[j - 1], words[j])
            if count is not None:
                table = range(j + 2, min(j + 2 + count, len(words)) - 1)
                k = next((k for k in table if words[k] != words[k + 1]), None)
                if k is not None:
                    return [(n + 4 * k, words[k + 1])]
        return None
    return mutate(ctx, 'a switch table word one entry off', find)


CASES: dict[str, Callable[[Context], str | None]] = {
    'self': case_self, 'moved_table': case_moved_table, 'byte': case_byte, 'pool': case_pool, 'movw': case_movw,
    'callee': case_callee, 'table': case_table,
}


def context(mod: ModuleType, files: list[bytes], texts: list[str]) -> Context:
    old = mod.load_side(files[0], texts[0], 'old')
    new = mod.load_side(files[2], texts[1], 'new')
    rows = mod.match(old, new)
    image = mod.Image(files[2], 'new')
    return Context(mod, old, new, files[2], texts[1], image, rows, anchored(rows, old, new),
                   pool_strings(mod, image, new))


def mutant_module(name: str, old: str, new: str) -> ModuleType | str:
    """A copy of the tool with one text replaced, built in memory; the text must occur exactly once."""
    source = Path(tool.__file__).read_text()
    if source.count(old) != 1:
        return f'the mutant text occurs {source.count(old)} times'
    module = ModuleType(f'ms_func_match_mutant_{len(sys.modules)}')
    sys.modules[module.__name__] = module
    try:
        exec(compile(source.replace(old, new), f'<mutant {name}>', 'exec'), module.__dict__)
    finally:
        del sys.modules[module.__name__]
    return module


def main(argv: list[str]) -> int:
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        files = [tool.read_input(argv[0], tool.MAX_ELF), tool.read_input(argv[1], tool.MAX_TSV),
                 tool.read_input(argv[2], tool.MAX_ELF), tool.read_input(argv[3], tool.MAX_TSV)]
        texts = [files[1].decode(), files[3].decode()]
        ctx = context(tool, files, texts)
    except (tool.InputError, UnicodeDecodeError) as error:
        print(f'ms_func_match_selftest: {error}', file=sys.stderr)
        return 2
    print(f'baseline: {len(ctx.rows)} rows, {len(ctx.candidates)} anchored moved_equal candidates, '
          f'{len(ctx.strings)} pool strings')
    failed = 0
    for name, case in CASES.items():
        result = case(ctx)
        failed += result is not None
        print(f'ok {name}' if result is None else f'FAIL {name}: {result}')
    for name, old, new, case_name in TOOL_MUTANTS:
        module = mutant_module(name, old, new)
        if isinstance(module, str):
            failed += 1
            print(f'FAIL mutant {name}: {module}')
            continue
        result = CASES[case_name](context(module, files, texts))
        failed += result is None
        print(f'ok mutant {name}: case {case_name} fails: {result}' if result is not None
              else f'FAIL mutant {name}: case {case_name} passes')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
