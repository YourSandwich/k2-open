"""Proves of a function whose instructions stand in another order than Creality's that it does the same.

    python3 -I tests/master_server/same_steps.py PROGRAM TABLE...     exit 0: the same steps, 1: other steps, 2: refused

PROGRAM is ours, linked, with its symbols; TABLE is a table of static_parity.py with 'steps <stock start> <end>' lines, and
its other lines name the functions and variables that the code reaches. Both functions are walked together from the first
instruction, both ways of every branch. Each step has to be the same instruction with the same registers and numbers, the
same function called, the same text, variable or number loaded. Four things may differ: where a block lies, which way of a
branch jumps, the two sides of a comparison when every condition behind it is turned with them, and where a constant is
loaded, as long as no instruction in between names its register.
"""
import re
import subprocess
import sys
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).parent))
from static_parity import LOCAL_STATIC, Check, TableError, branch_target, stock_view

EQ, NE, CS, CC, HI, LS, GE, LT, GT, LE, ALWAYS = 0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14   # a condition ^ 1 is its opposite
SIDES_SWAPPED = {EQ: EQ, NE: NE, CS: LS, LS: CS, CC: HI, HI: CC, GE: LE, LE: GE, GT: LT, LT: GT, ALWAYS: ALWAYS}
CHANGED_BY_CALLS = {'r0', 'r1', 'r2', 'r3', 'r12', 'lr'}
SHF_WRITE, SHF_ALLOC, SHT_NOBITS = 1, 2, 8
STT_OBJECT, STT_FUNC = 1, 2


class Different(Exception):
    """Where the two functions part."""


class Load(NamedTuple):
    """A constant that one side has loaded and the other has not yet."""
    register: str
    condition: int
    value: tuple

    def __str__(self):
        kind, value = self.value
        if kind == 'names':
            said = '/'.join(sorted(value))
        elif kind == 'text':
            said = repr(value.decode('utf-8', 'replace'))
        else:
            said = f'the {kind} {value & 0xfff if kind == "immediate" else value:#x}'
        return f'only one side has loaded {self.register} with {said}'


class State(NamedTuple):
    """Where both sides are, whether the last comparison has its sides swapped, and the open loads of each."""
    stock: int
    ours: int
    swapped: bool = False
    stock_loads: frozenset = frozenset()
    our_loads: frozenset = frozenset()


def is_branch(word):
    return word & 0x0f000000 == 0x0a000000


def is_call(word):
    return word & 0x0f000000 == 0x0b000000


def is_call_by_register(word):
    return word & 0x0ffffff0 == 0x012fff30


def is_return(word):
    """bx, pop or ldm with the program counter, mov pc, lr."""
    return word & 0x0ffffff0 == 0x012fff10 or word & 0x0e108000 == 0x08108000 or word & 0x0fffffff in (0x049df004, 0x01a0f00e)


def is_jump_table(word):
    """ldrls pc, [pc, rN, lsl #2]"""
    return word & 0xfffffff0 == 0x979ff100


def sets_flags(word):
    other_load = word & 0x0e000090 == 0x90 and word & 0x60
    return word & 0x0c100000 == 0x00100000 and not other_load or word & 0x0fffffff == 0x0ef1fa10  # vmrs APSR_nzcv, fpscr


def with_sides_swapped(word):
    """cmp rN, rM as cmp rM, rN; None for any other instruction."""
    return word & 0xfff0fff0 | (word & 15) << 16 | word >> 16 & 15 if word & 0xfff0fff0 == 0xe1500000 else None


class Side:
    """One program: its words, its disassembly, and the names of its addresses."""

    def __init__(self, path, names):
        self.path, self.names = path, names
        self.elf, self.plt = stock_view(path)
        self.sections = [s for s in self.elf.secs if s[2] & SHF_ALLOC]
        listing = subprocess.run(['arm-none-eabi-objdump', '-d', '-M', 'reg-names-std', '--no-show-raw-insn', str(path)],
                                 capture_output=True, text=True, check=True).stdout
        self.text = {int(m[1], 16): re.split('[@;<]', m[2])[0].strip().replace('\t', ' ')
                     for m in re.finditer(r'^ *([0-9a-f]+):\t(.*)$', listing, re.MULTILINE)}

    def choose(self, start, end):
        self.start, self.end, self.reached = start, end, set()

    def word(self, address):
        for _, kind, _, start, offset, size, *_ in self.sections:
            if kind != SHT_NOBITS and start <= address <= start + size - 4:
                return int.from_bytes(self.elf.data[offset + address - start:][:4], 'little')
        raise Different(f'{address:#x}, which is no word of {self.path.name}')

    def called(self, address):
        return frozenset({self.plt[address]} if address in self.plt else self.names.get(address, ()))

    def meaning(self, word):
        """What a loaded word is: the names of an address, a text, or a number that is no address."""
        if names := self.called(word):
            return 'names', names
        section = next((s for s in self.sections if s[3] <= word < s[3] + s[5]), None)
        if section is None:
            return 'number', word
        if section[1] != SHT_NOBITS and not section[2] & SHF_WRITE:
            at = section[4] + word - section[3]
            text = self.elf.data[at:self.elf.data.index(0, at)]
            if text and all(c >= 0x20 or c in b'\t\n\r\x1b' for c in text):
                return 'text', text
        raise Different(f'{word:#x}, an address without a name in {self.path.name}')

    def constant(self, address):
        """The constant loaded by the instruction there, from behind the code or as an immediate; None when it does something else."""
        word = self.word(address)
        register, condition = word >> 12 & 15, word >> 28
        if word & 0x0f7f0000 == 0x051f0000 and register != 15:
            place = address + 8 + (word & 0xfff if word >> 23 & 1 else -(word & 0xfff))
            self.reached.add(place)
            return Load(f'r{register}', condition, self.meaning(self.word(place)))
        if word & 0x0fff0000 in (0x03a00000, 0x03e00000) or word & 0x0ff00000 == 0x03000000:  # mov, mvn, movw
            return Load(f'r{register}', condition, ('immediate', word & 0x0fff0fff))
        return None

    def ahead(self, address, loads, swapped):
        """Follows plain jumps and collects constants up to the next other instruction: its address, {register: open load}.
        It also stops in front of a load under a condition into a register that has an open one."""
        loads = {x.register: x for x in loads}
        for _ in range(self.start, self.end, 4):
            if not self.start <= address < self.end:
                raise Different(f'{address:#x}, outside the function in {self.path.name}')
            word, load = self.word(address), self.constant(address)
            if load:
                condition = SIDES_SWAPPED.get(load.condition) if swapped else load.condition
                if condition != ALWAYS and load.register in loads:
                    break
                loads[load.register] = load._replace(condition=condition)
                following = address + 4
            elif is_branch(word) and word >> 28 == ALWAYS and self.start <= branch_target(word, address) < self.end:
                following = branch_target(word, address)
            else:
                break
            self.reached.add(address)
            address = following
        return address, loads

    def registers(self, address):
        """Every register the instruction names, and those that a call may change."""
        text, word = self.text[address], self.word(address)
        found = set(re.findall(r'\b(?:r\d+|sp|lr|pc)\b', text))
        if text.startswith(('ldrd', 'strd', 'ldrexd', 'strexd')):
            found |= {f'r{int(r[1:]) + 1}' for r in found if r[0] == 'r'}
        return found | CHANGED_BY_CALLS if is_call(word) or is_call_by_register(word) else found


def same_load(one, other):
    (kind, value), (other_kind, other_value) = one.value, other.value
    if (one.condition, kind) != (other.condition, other_kind):
        return False
    return bool(value & other_value) if kind == 'names' else value == other_value


def when(condition, loads):
    """The open loads once a condition holds: one under it is certain, one under its opposite never ran."""
    kept = [x for x in loads if x.condition != condition ^ 1]
    if any(x.condition not in (ALWAYS, condition) for x in kept):
        raise Different('an open load under another condition')
    return tuple(x._replace(condition=ALWAYS) for x in kept)


def step(stock, ours, state):
    """The next instruction of both sides; the states that can follow it."""
    a, b, _, stock_loads, our_loads = state
    alike = None
    while alike is None or alike:
        a, stock_loads = stock.ahead(a, stock_loads, False)
        b, our_loads = ours.ahead(b, our_loads, state.swapped)
        alike = [r for r in stock_loads.keys() & our_loads.keys() if same_load(stock_loads[r], our_loads[r])]
        stock_loads, our_loads = ([x for r, x in loads.items() if r not in alike] for loads in (stock_loads, our_loads))
    stock.reached.add(a)
    ours.reached.add(b)
    v, w = stock.word(a), ours.word(b)
    condition, our_condition = v >> 28, SIDES_SWAPPED.get(w >> 28) if state.swapped else w >> 28
    here = f'{a:#x} {stock.text.get(a)}, ours {b:#x} {ours.text.get(b)}'
    waiting = stock_loads + our_loads
    if stock.constant(a) or ours.constant(b):
        raise Different(f'{here}: cannot follow this load')
    if touched := [x for x in waiting if x.register in stock.registers(a) | ours.registers(b)]:
        raise Different(f'{here}: {touched[0]}')

    def after(x, y, swapped, known=None):
        loads = (x if known is None else when(known, x) for x in (stock_loads, our_loads))
        return State(x, y, swapped, *map(frozenset, loads))

    if is_branch(v) and is_branch(w) and condition != ALWAYS:
        jump, fall = branch_target(w, b), b + 4
        if our_condition == condition ^ 1:
            jump, fall = fall, jump
        elif our_condition != condition:
            raise Different(f'{here}: another condition')
        return [after(branch_target(v, a), jump, state.swapped, condition), after(a + 4, fall, state.swapped, condition ^ 1)]

    if condition != our_condition:
        raise Different(f'{here}: another condition')
    leaves = is_branch(v) and is_branch(w)
    if leaves or is_call(v) and is_call(w):
        if not stock.called(branch_target(v, a)) & ours.called(branch_target(w, b)):
            raise Different(f'{here}: another function')
    elif (v ^ w) & 0x0fffffff and w != with_sides_swapped(v):
        raise Different(f'{here}: another instruction')
    swapped = state.swapped
    if is_call(v) or is_call_by_register(v) or sets_flags(v):
        if swapped and condition != ALWAYS or any(x.condition != ALWAYS for x in waiting):
            raise Different(f'{here}: cannot follow the flags')
        swapped = v != w and w == with_sides_swapped(v)

    if is_jump_table(v):
        limit = stock.word(a - 4)
        if limit != ours.word(b - 4) or limit & 0xffffff00 != 0xe3500000 | (v & 15) << 16:  # cmp rN, #limit
            raise Different(f'{here}: a jump table without its limit')
        places = range(8, 4 * (limit & 0xff) + 12, 4)
        stock.reached.update(a + k for k in places)
        ours.reached.update(b + k for k in places)
        return [after(stock.word(a + k), ours.word(b + k), swapped, LS) for k in places] + [after(a + 4, b + 4, swapped, HI)]
    if leaves or is_return(v):
        if waiting:
            raise Different(f'{here}: {waiting[0]}')
        return [] if condition == ALWAYS else [after(a + 4, b + 4, swapped)]
    if 'pc' in stock.registers(a):
        raise Different(f'{here}: cannot follow the program counter')
    return [after(a + 4, b + 4, swapped)]


def walk(stock, ours):
    """How many steps the two functions have in common; Different says where they part."""
    todo, seen = [State(stock.start, ours.start)], set()
    while todo:
        state = todo.pop()
        if state not in seen:
            seen.add(state)
            todo += step(stock, ours, state)
    for side in (stock, ours):
        if left := set(range(side.start, side.end, 4)) - side.reached:
            raise Different(f'{min(left):#x} of {side.path.name}, which no step reaches')
    return len(seen)


def main(argv):
    if len(argv) < 2:
        print(__doc__, file=sys.stderr)
        return 2
    if not Path(argv[0]).is_file():
        raise TableError(f'{argv[0]}: not a regular file')
    ours, functions, result = Side(Path(argv[0]), {}), {}, 0
    for name, value, size, info, section in ours.elf.syms:
        if section and info & 15 in (STT_OBJECT, STT_FUNC):
            static = LOCAL_STATIC.fullmatch(name)
            ours.names.setdefault(value, set()).add(static[1] if static else name)
            functions[name] = value, value + size
    for table in argv[1:]:
        check = Check(table)
        if not check.steps:
            raise TableError(f'{table}: no steps line')
        stock = Side(check.binary, {address: {name} for address, name in check.byaddr.items()})
        for start, end in check.steps:
            name = check.byaddr.get(start)
            if name not in functions:
                raise TableError(f'{table}: {start:#x} has no name there, or {argv[0]} has no function {name}')
            stock.choose(start, end)
            ours.choose(*functions[name])
            try:
                print(f'{start:#x} {name}: the same in {walk(stock, ours)} steps')
            except Different as error:
                print(f'{start:#x} {name}: DIFFERS at {error}')
                result = 1
    return result


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except TableError as refused:
        print(refused, file=sys.stderr)
        sys.exit(2)
