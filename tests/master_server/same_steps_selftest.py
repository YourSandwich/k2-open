"""Selftest of same_steps.py: a small function against copies of it with one change each.

    python3 -I tests/master_server/same_steps_selftest.py SCRATCH     exit 0: every change that does the same is let through,
                                                                      every other one is refused for its own reason
It needs arm-none-eabi-as, -ld and -objdump, and nothing of Creality's.
"""
import contextlib
import hashlib
import io
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).parent
SOURCE = '''
    .syntax unified
    .cpu cortex-a7
    .section .plt, "ax"
    nop
    .text
    .global Work
    .type Log, %function
    .type Store, %function
    .type Work, %function
Log:
    bx lr
Store:
    bx lr
Work:
    push {r4, r5, r6, lr}
    mov r4, r0
    mov r5, #0
loop:
    cmp r5, r4
    bcs end
    ldr r6, =list
    ldr r0, [r6, r5, lsl #2]
    cmp r0, #0
    beq next
    ldr r1, =one
    mov r2, r5
    bl Log
    str r5, [r6, #64]
    ldr r3, [r6, #68]
    add r0, r3, #7
    cmp r0, r5
    movhi r1, #1
    movls r1, #0
    str r1, [r6, #60]
    cmp r5, #2
    ldrls pc, [pc, r5, lsl #2]
    b next
    .word first, next, second
first:
    bl Store
    b next
second:
    bl Log
next:
    add r5, r5, #1
    b loop
end:
    cmp r4, #0
    beq last
    ldr r1, =two
    mov r0, #5
    bl Log
last:
    pop {r4, r5, r6, pc}
    .ltorg
    .size Work, . - Work
    .section .rodata
one: .asciz "one"
two: .asciz "two"
    .bss
    .type list, %object
list: .space 72
    .type other, %object
other: .space 72
'''
TURNED = '    cmp r4, r5\n    bls end\n'
CHOICE = '    cmp r0, r5\n    movhi r1, #1\n    movls r1, #0\n'
NEXT = 'next:\n    add r5, r5, #1\n    b loop\n'
POOL = '    .ltorg\n'
# What changes: (what it is called, [(old, new)...], None when it does the same, else a part of the refusal)
CASES = [
    ('nothing', [], None),
    ('a block behind the end of the function', [(NEXT, '    b next\n'), (POOL, NEXT + POOL)], None),
    ('a branch turned round', [('    beq next\n', '    bne on\n    b next\non:\n')], None),
    ('the sides of a comparison and its condition', [('    cmp r5, r4\n    bcs end\n', TURNED)], None),
    ('the sides of a comparison and the conditions of two numbers',
     [(CHOICE, '    cmp r5, r0\n    movcc r1, #1\n    movcs r1, #0\n')], None),
    ('a constant loaded later', [('    ldr r1, =one\n    mov r2, r5\n', '    mov r2, r5\n    ldr r1, =one\n')], None),
    ('a constant loaded under the condition of the branch behind it',
     [('    beq last\n    ldr r1, =two\n', '    ldrne r1, =two\n    beq last\n')], None),
    ('a jump to another block', [('    beq next\n', '    beq end\n')], 'another instruction'),
    ('a jump past a call', [('    beq last\n    ldr r1, =two\n    mov r0, #5\n    bl Log\n',
                             '    beq last\n    ldr r1, =two\n    mov r0, #5\n    b last\n    bl Log\n')], 'another instruction'),
    ('a load moved over a store', [('    str r5, [r6, #64]\n    ldr r3, [r6, #68]\n',
                                   '    ldr r3, [r6, #68]\n    str r5, [r6, #64]\n')], 'another instruction'),
    ('another text', [('ldr r1, =one', 'ldr r1, =two')], "has loaded r1 with 'one'"),
    ('another number', [('mov r0, #5', 'mov r0, #6')], 'has loaded r0'),
    ('another variable', [('ldr r6, =list', 'ldr r6, =other')], 'has loaded r6'),
    ('another function', [('    bl Store\n', '    bl Log\n')], 'another function'),
    ('another register', [('mov r2, r5', 'mov r2, r4')], 'another instruction'),
    ('another condition', [('bcs end', 'bhi end')], 'another condition'),
    ('swapped sides under the old condition', [('cmp r5, r4', 'cmp r4, r5')], 'another condition'),
    ('a turned condition under the old sides', [('bcs end', 'bls end')], 'another condition'),
    ('a turned condition behind the next comparison',
     [('    cmp r5, r4\n    bcs end\n', TURNED), ('ldrls pc', 'ldrcs pc')], 'another condition'),
    ('a constant loaded behind its use',
     [('    mov r5, #0\nloop:\n    cmp r5, r4\n', 'loop:\n    cmp r5, r4\n    mov r5, #0\n')], 'has loaded r5'),
    ('a constant loaded under the opposite condition',
     [('    beq last\n    ldr r1, =two\n', '    ldreq r1, =two\n    beq last\n')], 'only one side has loaded r1'),
    ('swapped sides and only one of two conditions turned',
     [(CHOICE, '    cmp r5, r0\n    movcc r1, #1\n    movls r1, #0\n')], 'only one side has loaded r1'),
    ('another result', [('last:\n', 'last:\n    mov r0, #1\n')], 'only one side has loaded r0'),
    ('two places of a jump table exchanged', [('first, next, second', 'second, next, first')], 'another function'),
    ('another limit of a jump table', [('cmp r5, #2', 'cmp r5, #1')], 'another instruction'),
    ('code that nothing reaches', [(POOL, '    bl Store\n' + POOL)], 'which no step reaches'),
]


def build(source, program):
    """Assembles and links, with the function at the same address every time."""
    text, made = program.with_suffix('.s'), program.with_suffix('.o')
    text.write_text(source)
    subprocess.run(['arm-none-eabi-as', '-o', made, text], check=True)
    subprocess.run(['arm-none-eabi-ld', '-e', 'Work', '-Ttext=0x10000', '-o', program, made], check=True)


def main(argv):
    if len(argv) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    scratch = Path(argv[0]).resolve()
    scratch.mkdir(parents=True, exist_ok=True)
    stock, changed, table = scratch / 'stock', scratch / 'changed', scratch / 'table.tsv'
    build(SOURCE, stock)
    os.environ['K2_ROOTFS'] = str(scratch)
    sys.path.insert(0, str(HERE))
    import same_steps
    symbols = {name: (value, size) for name, value, size, *_ in same_steps.Side(stock, {}).elf.syms}
    start, size = symbols['Work']
    rows = [('stock', 'stock', hashlib.sha256(stock.read_bytes()).hexdigest()), ('steps', f'{start:#x}', f'{start + size:#x}'),
            *(('extern', f'{symbols[name][0]:#x}', name) for name in ('Work', 'Log', 'Store', 'list', 'other'))]
    table.write_text(''.join('\t'.join(row) + '\n' for row in rows))
    bad = 0
    for what, changes, refusal in CASES:
        source = SOURCE
        for old, new in changes:
            if source.count(old) != 1:
                raise ValueError(f'{what}: {old!r} is there {source.count(old)} times')
            source = source.replace(old, new)
        build(source, changed)
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            result = same_steps.main([str(changed), str(table)])
        right = result == 0 if refusal is None else result == 1 and refusal in said.getvalue()
        print(f'{"ok  " if right else "BAD "} {what}: {said.getvalue().strip()}')
        bad |= not right
    return bad


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
