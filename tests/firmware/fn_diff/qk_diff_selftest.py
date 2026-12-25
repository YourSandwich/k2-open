"""Check qk_diff.py on a synthetic board: each row of ROWS must end with its expected verdict and field.

usage: K2_SLOT_HELD=1 python3 tests/firmware/fn_diff/qk_diff_selftest.py [--e2e]   (exit 0 every check holds,
         1 one fails, 2 outside the slot, a tool missing or another argument); --e2e runs only the end-to-end row (a
         real qk_diff run read by qk_units --reach). Needs llvm-mc, ld.lld and llvm-objcopy; scratch under $TMPDIR,
         kept on a FAIL.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
MATTR = '-mattr=+m,+a,+f,+c,+zicsr'

CALLER = 'addi sp, sp, -32; sw ra, 28(sp); {body}; lw ra, 28(sp); addi sp, sp, 32; ret'
# {n} calls of callee with the arguments 1..{n}; LATE adds 100 to the argument of call {k} only
CALLS_LOOP = 'sw s0, 24(sp); li s0, 0; 1: addi s0, s0, 1; mv a0, s0; {late}call callee; li t0, {n}; blt s0, t0, 1b; ' \
    'lw s0, 24(sp)'
LATE = 'li t1, {k}; bne s0, t1, 2f; addi a0, a0, 100; 2: '
# two calls of callee on one stack byte: stock's turn returns whether the second answer is 7, ours' turn_one 1, so
# only answers taken in turn ([5,7]) keep them equal
TURN_CALLS = 'addi a0, sp, 16; call callee; addi a0, sp, 16; call callee'
# a third call: stock's turn_reset returns whether the third answer is 5, so [5,7] keeps it equal to ours only when
# each run counts from its first call (5, 7, 5); a count run on gives a case's second stock run (7, 5, 7)
TURN3_CALLS = TURN_CALLS + '; addi a0, sp, 16; call callee'
# callee2 first: stock's turn_own returns whether callee's second answer is 7, so [5,7] keeps it equal to ours only
# when callee counts its own calls; a count of every stub's calls starts callee at 1 (7, 5)
TURN_OWN_CALLS = 'call callee2; ' + TURN_CALLS
# A trap's QingKe level must not outlive its run: one left over makes the next run's mret restore the last run's mepc.
TRAP_MRET = 'mv a2, a0; li t0, 0x1800; csrs mstatus, t0; la t0, 1f; csrw mepc, t0; mret; 1: csrr a0, mepc; ' \
    'la t0, 1b; sub a0, a0, t0; csrw mepc, a2; .word 0'
STOCK = '''
  .option norelax
  .option push
  .option norvc
  auipc gp, 0x20000
  addi gp, gp, 0
  .option pop
  .org 0x100
  add a0, a0, a1
  ret
  .org 0x120
  fadd.s fa0, fa0, fa1
  ret
  .org 0x140
  sw a1, 0(a0)
  ret
  .org 0x160
  lui a5, 0x40011
  sw a0, 0(a5)
  ret
  .org 0x180
  bnez a0, 1f
  li a0, 5
  ret
1:
  li a0, 7
  ret
  .org 0x1a0
  lui a5, 0x20006
  lw a0, 0(a5)
  ret
  .org 0x200
  ''' + CALLER.format(body='addi a0, a0, 1; call callee; addi a0, a0, 1') + '''
  .org 0x240
  ''' + CALLER.format(body='sw a0, 8(sp); li t0, 0x11111111; sw t0, 12(sp); addi a0, sp, 8; call callee') + '''
  .org 0x280
  ''' + CALLER.format(body='li t0, 0x33333333; sw t0, 8(sp); addi a0, sp, 8; call callee; lw a0, 8(sp)') + '''
  .org 0x2c0
  ''' + CALLER.format(body='la a0, text; call callee') + '''
  .org 0x300
callee:
  li a0, 99
callee2:
  ret
  .org 0x340
  ''' + CALLER.format(body='lui a5, 0x20006; lw a5, 0(a5); jalr a5') + '''
  .org 0x380
text:
  .asciz "0123456789abcdefghij-stock"
  .org 0x3c0
  auipc a0, 0
  lui a5, 0x20006
  sw a0, 0(a5)
  ret
  .org 0x400
  lui t0, 0xcc000
  jr t0
  .org 0x440
  ''' + TRAP_MRET.replace('; ', '\n  ') + '''
  .org 0x480
  la a0, text
  lui a5, 0x20006
  sw a0, 0(a5)
  ret
  .org 0x4c0
  lbu a0, -1(sp)
  ret
  .org 0x500
  fmv.s fa0, fa0
  ret
  .org 0x540
  li s0, 0
1:
  addi s0, s0, 1
  mv a0, s0
  call callee
  j 1b
  .org 0x580
  lui a5, 0x40011
  lw a0, 0(a5)
  beqz a0, 1f
  lw a0, 0(a5)
  bnez a0, 1f
  li a0, 5
  ret
1:
  li a0, 7
  ret
  .org 0x5c0
  ''' + CALLER.format(body=CALLS_LOOP.format(n=70, late='')) + '''
  .org 0x600
  ''' + CALLER.format(body=CALLS_LOOP.format(n=64, late='')) + '''
  .org 0x680
  ''' + CALLER.format(body='la a0, longstr; call callee') + '''
  .org 0x6c0
  ''' + CALLER.format(body='la a0, fmtn; call callee') + '''
  .org 0x700
  la a0, longstr
  lui a5, 0x20006
  sw a0, 0(a5)
  ret
  .org 0x740
fmtn:
  .asciz "n=%n"
  .org 0x780
longstr:
  .fill 300, 1, 0x41
  .byte 0
  .org 0x8c0
  ''' + CALLER.format(body=TURN_CALLS + '; lbu a0, 16(sp); addi a0, a0, -7; seqz a0, a0') + '''
  .org 0x900
  ''' + CALLER.format(body=TURN3_CALLS + '; lbu a0, 16(sp); addi a0, a0, -5; seqz a0, a0') + '''
  .org 0x940
  ''' + CALLER.format(body=TURN_OWN_CALLS + '; lbu a0, 16(sp); addi a0, a0, -7; seqz a0, a0') + '''
'''

FUNCTIONS = {
    'add_same': 'add a0, a1, a0; ret',
    'add_sub': 'sub a0, a0, a1; ret',
    'fadd_same': 'fadd.s fa0, fa1, fa0; ret',
    'fadd_sub': 'fsub.s fa0, fa0, fa1; ret',
    'fadd_flags': 'fadd.s fa0, fa0, fa1; csrw fflags, zero; ret',
    'fpass_same': 'fmv.s fa0, fa0; ret',
    'store_same': 'sw a1, 0(a0); ret',
    'store_half': 'sh a1, 0(a0); ret',
    'periph_same': 'lui a5, 0x40011; sw a0, 0(a5); ret',
    'periph_other': 'lui a5, 0x40011; sw a0, 4(a5); ret',
    'branch_same': 'bnez a0, 1f; li a0, 5; ret; 1: li a0, 7; ret',
    'fill_five': 'li a0, 5; ret',
    'hang': '1: j 1b',
    'trap': '.word 0',
    'wild': 'lui t0, 0xcc000; jr t0',
    'wild_same': 'lui t0, 0xcc000; jr t0',
    'trap_mret': TRAP_MRET,
    'lit_same': 'la a0, same; lui a5, 0x20006; sw a0, 0(a5); ret',
    'lit_other': 'la a0, late; lui a5, 0x20006; sw a0, 0(a5); ret',
    'lit_table': 'la a0, table; lui a5, 0x20006; sw a0, 0(a5); ret',
    'call_same': CALLER.format(body='addi a0, a0, 1; call callee; addi a0, a0, 1'),
    'call_ret': CALLER.format(body='addi a0, a0, 1; call callee; addi a0, a0, 2'),
    'call_arg': CALLER.format(body='addi a0, a0, 2; call callee; addi a0, a0, 1'),
    'call_other': CALLER.format(body='addi a0, a0, 1; call callee2; addi a0, a0, 1'),
    'ptr_buf': CALLER.format(body='sw a0, 16(sp); li t0, 0x22222222; sw t0, 20(sp); addi a0, sp, 16; call callee'),
    'out_buf': CALLER.format(body='li t0, 0x44444444; sw t0, 16(sp); addi a0, sp, 16; call callee; lw a0, 16(sp)'),
    'frame_same': CALLER.format(body='li t0, 0x33333333; sw t0, 8(sp); addi a0, sp, 8; call callee; lw a0, 8(sp)'),
    'frame_next': CALLER.format(body='sw a0, 8(sp); li t0, 0x11111112; sw t0, 12(sp); addi a0, sp, 8; call callee'),
    'str_same': CALLER.format(body='la a0, same; call callee'),
    'str_late': CALLER.format(body='la a0, late; call callee'),
    'code_same': CALLER.format(body='lui a5, 0x20006; lw a5, 0(a5); jalr a5'),
    'code_arg': CALLER.format(body='addi a0, a0, 1; lui a5, 0x20006; lw a5, 0(a5); jalr a5'),
    'mie_set': 'csrsi mstatus, 8; add a0, a0, a1; ret',
    'self_store': 'auipc a0, 0; lui a5, 0x20006; sw a0, 0(a5); ret',
    'stack_init': 'sb zero, -1(sp); lbu a0, -1(sp); ret',
    'stack_same': 'lbu a0, -1(sp); ret',
    'loop_same': 'li s0, 0; 1: addi s0, s0, 1; mv a0, s0; call callee; j 1b',
    'loop_late': 'li s0, 0; 1: addi s0, s0, 1; mv a0, s0; li t0, 2; bne s0, t0, 2f; addi a0, a0, 8; 2: call callee; '
                 'j 1b',
    'seq_same': 'lui a5, 0x40011; lw a0, 0(a5); beqz a0, 1f; lw a0, 0(a5); bnez a0, 1f; li a0, 5; ret; '
                '1: li a0, 7; ret',
    'seq_late': 'lui a5, 0x40011; lw a0, 0(a5); beqz a0, 1f; lw a0, 0(a5); bnez a0, 1f; li a0, 6; ret; '
                '1: li a0, 7; ret',
    'calls70_same': CALLER.format(body=CALLS_LOOP.format(n=70, late='')),
    'calls70_late': CALLER.format(body=CALLS_LOOP.format(n=70, late=LATE.format(k=66))),
    'calls64_same': CALLER.format(body=CALLS_LOOP.format(n=64, late='')),
    'calls64_late': CALLER.format(body=CALLS_LOOP.format(n=64, late=LATE.format(k=64))),
    'str_long': CALLER.format(body='la a0, longstr; call callee'),
    'fmt_n': CALLER.format(body='la a0, fmtn; call callee'),
    'lit_long': 'la a0, longstr; lui a5, 0x20006; sw a0, 0(a5); ret',
    'frame_deep': CALLER.format(body='addi a0, sp, -0x600; call callee'),
    'turn_one': CALLER.format(body=TURN_CALLS + '; li a0, 1'),
    'turn_reset': CALLER.format(body=TURN3_CALLS + '; li a0, 1'),
    'turn_own': CALLER.format(body=TURN_OWN_CALLS + '; li a0, 1'),
}
OURS = '  .option norelax\n' + ''.join(
    f'  .globl {n}\n  .type {n}, @function\n{n}:\n  {body}\n  .size {n}, . - {n}\n' for n, body in FUNCTIONS.items()) \
    + '  .section .rodata.str1.1,"aMS",@progbits,1\nsame:\n  .asciz "0123456789abcdefghij-stock"\n' \
    + 'late:\n  .asciz "0123456789abcdefghij-ours!"\n' \
    + 'longstr:\n  .fill 300, 1, 0x41\n  .byte 0\nfmtn:\n  .asciz "n=%n"\n' \
    + '  .section .rodata\ntable:\n  .asciz "0123456789abcdefghij-stock"\n  .byte 0xff, 0xff, 0xff, 0xff\n'

# fmv.s is a sign injection: it keeps every pattern, sNaN payloads too, bit for bit (qk_diff's own mutants delete
# it unseen, so the row runs alone with --mutants none)
F_SPECIALS = (0x7fa00000, 0xffa00000, 0x80000000, 0xff800000, 0x00000001, 0x7f7fffff)
NFILL_CAP = 64
FPASS = ('fpass_same', 0x3500, 'f(' + ','.join(f'{v:#x}' for v in F_SPECIALS) + ')', 'f', '-', 'PROVEN', None)
# branch_same's a0 = 7 kills its bnez only, a0 = 0 kills both; add_same is a second function with its own m0 (entry)
KILL_ROWS = [('branch_same', 0x3180, 'i(7)', 'i', '-'), ('branch_same', 0x3180, 'i(0)', 'i', '-'),
             ('branch_same', 0x3180, 'i(0)', 'i', '-'), ('add_same', 0x3100, 'ii', 'i', '-')]
KILL_KEY = "dkey = row.rsplit('#', 1)[0] if ACROSS else row"
# ours name, stock entry, args, ret, fills, the ROW verdict, and for a MISMATCH the field its line must name
ROWS = [
    ('add_same', 0x3100, 'ii', 'i', '-', 'PROVEN', None),
    ('add_sub', 0x3100, 'ii', 'i', '-', 'MISMATCH', 'A0 '),
    ('fadd_same', 0x3120, 'ff', 'f', '-', 'PROVEN', None),
    ('fadd_sub', 0x3120, 'ff', 'f', '-', 'MISMATCH', 'F10 '),
    ('fadd_flags', 0x3120, 'ff', 'f', '-', 'MISMATCH', 'FFLAGS '),
    ('store_same', 0x3140, 'i(0x20006000,0x20006100)i', '-', '-', 'PROVEN', None),
    ('store_half', 0x3140, 'i(0x20006000,0x20006100)i', '-', '-', 'MISMATCH', 'ram at '),
    ('periph_same', 0x3160, 'i', '-', '-', 'PROVEN', None),
    ('periph_other', 0x3160, 'i', '-', '-', 'MISMATCH', 'periph at '),
    ('branch_same', 0x3180, 'i', 'i', '-', 'PROVEN', None),
    ('fill_five', 0x31a0, '-', 'i', 'word@0x20006000=5', 'PROVEN', None),
    ('hang', 0x3100, 'ii', 'i', '-', 'MISMATCH', 'outcome stock done ours hang'),
    ('trap', 0x3100, 'ii', 'i', '-', 'MISMATCH', 'outcome stock done ours trap'),
    ('wild', 0x3100, 'ii', 'i', '-', 'MISMATCH', 'outcome stock done ours wild cc000000'),
    ('wild_same', 0x3400, '-', '-', '-', 'PROVEN', None),
    ('lit_same', 0x3480, '-', '-', '-', 'PROVEN', None),
    ('lit_other', 0x3480, '-', '-', '-', 'MISMATCH', 'ram at 20006000'),
    ('lit_table', 0x3480, '-', '-', '-', 'MISMATCH', 'ram at 20006000'),
    ('call_same', 0x3200, 'i', 'i', '-', 'PROVEN', None, '0x3300:i:i'),
    ('call_ret', 0x3200, 'i', 'i', '-', 'MISMATCH', 'A0 ', '0x3300:i:i'),
    ('call_arg', 0x3200, 'i', 'i', '-', 'MISMATCH', 'log ', '0x3300:i:i'),
    ('call_other', 0x3200, 'i', 'i', '-', 'MISMATCH', 'log ', '0x3300:i:i 0x3304:i:i'),
    ('ptr_buf', 0x3240, 'i', '-', '-', 'PROVEN', None, '0x3300:p(4):-'),
    ('ptr_buf', 0x3240, 'i', '-', '-', 'MISMATCH', 'log ', '0x3300:p:-'),
    ('out_buf', 0x3280, '-', 'i', '-', 'PROVEN', None, '0x3300:p:->0:4=(5,7)'),
    ('out_buf', 0x3280, '-', 'i', '-', 'PROVEN', None, '0x3300:p:->0:4=h05000000'),
    ('out_buf', 0x3280, '-', 'i', '-', 'MISMATCH', 'log ', '0x3300:k:->0:4=(5,7)'),
    ('frame_same', 0x3280, '-', 'i', '-', 'PROVEN', None, '0x3300:k:->0:4=(5,7)'),
    ('turn_one', 0x38c0, '-', 'i', '-', 'PROVEN', None, '0x3300:p:->0:1=[5,7]'),
    ('turn_one', 0x38c0, '-', 'i', '-', 'MISMATCH', 'A0 ', '0x3300:p:->0:1=[7,5]'),
    ('turn_reset', 0x3900, '-', 'i', '-', 'PROVEN', None, '0x3300:p:->0:1=[5,7]'),
    ('turn_own', 0x3940, '-', 'i', '-', 'PROVEN', None, '0x3300:p:->0:1=[5,7] 0x3304:-:-'),
    ('frame_next', 0x3240, 'i', '-', '-', 'PROVEN', None, '0x3300:p(4):-'),
    ('frame_next', 0x3240, 'i', '-', '-', 'MISMATCH', 'log ', '0x3300:k:-'),
    ('str_same', 0x32c0, '-', '-', '-', 'PROVEN', None, '0x3300:s:-'),
    ('str_late', 0x32c0, '-', '-', '-', 'MISMATCH', 'log ', '0x3300:s:-'),
    ('code_same', 0x3340, 'i', 'i', 'code@0x20006000:i:i', 'PROVEN', None),
    ('code_arg', 0x3340, 'i', 'i', 'code@0x20006000:i:i', 'MISMATCH', 'log '),
    ('mie_set', 0x3100, 'ii', 'i', '-', 'MISMATCH', 'MSTATUS '),
    ('self_store', 0x33c0, '-', '-', '-', 'PROVEN', None),
    ('call_same', 0x3200, 'i', 'i', '-', 'PROVEN', None, '0x3300:i:i 0x3304:i:i'),
    ('call_same', 0x3200, 'i', 'i', '-', 'PROVEN', None, '0x3300:i:i=(1,0x7f-0x80)'),
    ('loop_same', 0x3540, '-', 'n', '-', 'PROVEN', None, '0x3300:i:!3'),
    ('loop_late', 0x3540, '-', 'n', '-', 'MISMATCH', 'log ', '0x3300:i:!3'),
    ('loop_late', 0x3540, '-', 'n', '-', 'PROVEN', None, '0x3300:i:!1'),
    ('seq_late', 0x3580, '-', 'i', 'word@0x40011000=1', 'SURVIVOR', None),
    ('seq_late', 0x3580, '-', 'i', 'seq@0x40011000=(1,0)', 'MISMATCH', 'A0 '),
    ('seq_same', 0x3580, '-', 'i', 'seq@0x40011000=(1,0)', 'PROVEN', None),
    ('calls70_same', 0x35c0, 'i', '-', '-', 'PROVEN', None, '0x3300:i:i'),
    ('calls70_late', 0x35c0, 'i', '-', '-', 'MISMATCH', 'log calls70/70,tail_past64:', '0x3300:i:i'),
    ('calls64_same', 0x3600, 'i', '-', '-', 'PROVEN', None, '0x3300:i:i'),
    ('calls64_late', 0x3600, 'i', '-', '-', 'MISMATCH', 'log calls64/64,call63:', '0x3300:i:i'),
    ('str_same', 0x32c0, '-', '-', '-', 'PROVEN', None, '0x3300:v:-'),
    ('str_long', 0x3680, '-', '-', '-', 'REFUSED', None, '0x3300:s:-'),
    ('str_long', 0x3680, '-', '-', '-', 'REFUSED', None, '0x3300:v:-'),
    ('fmt_n', 0x36c0, '-', '-', '-', 'REFUSED', None, '0x3300:v:-'),
    ('lit_long', 0x3700, '-', '-', '-', 'REFUSED', None),
]
# longstr's 300 bytes outrun the 256-byte read: the R line fields each strcap row's stock and ours runs must carry
CAPPED = {('stock', 'str_long#1'): {'unterm=1'}, ('ours', 'str_long#1'): {'unterm=1'},
          ('stock', 'str_long#2'): {'unterm=1', 'fmtref=1'}, ('ours', 'str_long#2'): {'unterm=1', 'fmtref=1'},
          ('stock', 'fmt_n#1'): {'fmtref=1'}, ('ours', 'fmt_n#1'): {'fmtref=1'},
          ('stock', 'lit_long#1'): set(), ('ours', 'lit_long#1'): {'unterm=1'},
          ('stock', 'str_same#1'): set(), ('ours', 'str_same#1'): set(),
          ('stock', 'str_same#2'): set(), ('ours', 'str_same#2'): set()}
STRCAP_FUNCS = [('str_same', 0x32c0), ('str_long', 0x3680), ('fmt_n', 0x36c0), ('lit_long', 0x3700)]
STRCAP_NAMED = {'UNTERMINATED str_long#1: 8 cases', 'UNTERMINATED str_long#2: 8 cases',
                'UNTERMINATED lit_long#1: 8 cases', 'FMT-REFUSED str_long#2: 8 cases', 'FMT-REFUSED fmt_n#1: 8 cases'}
STRCAP_UNITS = ['UNIT str_same PROVEN', 'UNIT str_long REFUSED', 'UNIT fmt_n REFUSED', 'UNIT lit_long REFUSED']
HEAD = 'function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs\n'
PLAN_NOW = r"PLAN = re.compile(r'ROW (\S+)#(\d{1,9}) (\[.*\]|\(\[.*\]\))')"
PLAN_OLD = r"PLAN = re.compile(r'ROW (\S+)#(\d{1,9}) (\[.*\])')"


def table(path, rows):
    path.write_text(HEAD + ''.join(f'{r[0]}\t{r[1]:#x}\t0x4\tours\tselftest\t{r[2]}\t{r[3]}\t{r[4]}\t'
                                   f'{r[7] if len(r) > 7 else "-"}\n' for r in rows))


def build(tmp):
    """The synthetic stock image (at 0x3000), ours (linked at 0x40000) and a boards table naming the image."""
    for name, source in (('stock', STOCK), ('ours', OURS)):
        (tmp / f'{name}.s').write_text(source)
        subprocess.run(['llvm-mc', '-triple=riscv32', MATTR, '-filetype=obj', str(tmp / f'{name}.s'), '-o',
                        str(tmp / f'{name}.o')], check=True)
    subprocess.run(['llvm-objcopy', '-O', 'binary', '-j', '.text', str(tmp / 'stock.o'), str(tmp / 'stock.bin')],
                   check=True)
    subprocess.run(['ld.lld', '-T', str(HERE / 'qk_ours.ld'), '-e', '0x40000', '--defsym=callee=0x3300',
                    '--defsym=callee2=0x3304', str(tmp / 'ours.o'), '-o', str(tmp / 'ours.elf')], check=True)
    sha = hashlib.sha256((tmp / 'stock.bin').read_bytes()).hexdigest()
    (tmp / 'boards.tsv').write_text('board\tvariant\timage_sha256\tbase\tgp\tgp_pair\n'
                                    f'selftest\t0\t{sha}\t0x3000\t0x20003000\t0x3000\n')
    # the landed ELF of the runs qk_units judges: its one global is no name of ours, so --map pairs nothing new
    (tmp / 'landed.s').write_text('.globl landed_only\nlanded_only:\n  nop\n')
    subprocess.run(['llvm-mc', '-triple=riscv32', '-filetype=obj', str(tmp / 'landed.s'), '-o', str(tmp / 'landed.o')],
                   check=True)
    (tmp / 'named.tsv').write_text('name\taddress\tstatus\n')
    defsyms = subprocess.run(['bash', str(HERE / 'qk_defsyms.sh'), str(tmp / 'landed.o'), str(tmp / 'named.tsv')],
                             capture_output=True, check=True)
    (tmp / 'landed.defsyms').write_bytes(defsyms.stdout)
    shutil.copy(HERE / 'qk_defsyms.sh', tmp / 'qk_defsyms.sh')


def qk_diff(tmp, name, tables, cases, *extra, tool=HERE / 'qk_diff.py'):
    cmd = [sys.executable, str(tool), '--cases', str(cases), *extra, '--boards',
           str(tmp / 'boards.tsv'), 'selftest', str(tmp / 'stock.bin'), str(tmp / 'ours.elf'), str(tmp / name)]
    r = subprocess.run(cmd + [str(t) for t in tables], capture_output=True, text=True, timeout=1800)
    return r.returncode, r.stdout + r.stderr


def fpass(tmp, name, tool=HERE / 'qk_diff.py'):
    """(exit, output, the F10 patterns of fpass_same's stock runs) for FPASS run alone by that qk_diff."""
    table(tmp / f'{name}.tsv', [FPASS])
    rc, out = qk_diff(tmp, name, [tmp / f'{name}.tsv'], 64, '--mutants', 'none', tool=tool)
    res = tmp / name / 'results.txt'
    lines = res.read_text().splitlines() if res.exists() else []
    return rc, out, {int(x[4:], 16) for line in lines if line.startswith('R stock fpass_same#1.')
                     for x in line.split() if x.startswith('F10=')}


def units_reach(tmp, names, funcs, tool=HERE / 'qk_units.py'):
    """qk_units' (exit, UNIT lines, stderr, ROWS lines) over the qk_diff runs names, --reach on their own plans and
    results, --landed on the landed ELF; funcs as (name, stock entry), each given a one-line leaf listing."""
    args = ['--landed', str(tmp / 'landed.o'), str(tmp / 'named.tsv')]
    for n, at in funcs:
        (tmp / f'{n}.dis').write_text(f'    {at:x}: 8082         \tret\n')
        args += ['--listing', f'{n}={tmp / f"{n}.dis"}']
    args += [x for name in names for x in ('--reach', str(tmp / name))] + [str(tmp / f'{n}.out') for n in names]
    r = subprocess.run([sys.executable, '-I', str(tool)] + args, capture_output=True, text=True, timeout=60)
    out = r.stdout.splitlines()
    return (r.returncode, [x for x in out if x.startswith('UNIT ')], r.stderr.strip(),
            [x for x in out if x.startswith('ROWS ')])


def landed_sum(tmp):
    """The sha256 of the landed ELF's defsyms, as a run mapped by them names it on its MAP line."""
    return hashlib.sha256((tmp / 'landed.defsyms').read_bytes()).hexdigest()


def mapped_run(tmp, name, table):
    """(exit, output) of qk_diff mapped by the landed defsyms over the row table table.tsv, the output kept as
    name.out."""
    rc, out = qk_diff(tmp, name, [tmp / f'{table}.tsv'], 8, '--map', str(tmp / 'landed.defsyms'))
    (tmp / f'{name}.out').write_text(out)
    return rc, out


def e2e(tmp):
    """The end-to-end rows, their failed checks: seq_same's (stubs, seqs) row mapped by the landed defsyms, PROVEN by
    qk_units --landed alone and joined with the same row from a second table (each row named by its table sum); the
    same table run twice, or given twice in one run, and qk_units' old plan pattern or MAP prefix must exit 2."""
    funcs, sums = [('seq_same', 0x3580)], []
    for name, known in (('e2e', 'selftest'), ('e2e2', 'selftest, a second table')):
        (tmp / f'{name}.tsv').write_text(HEAD + f'seq_same\t0x3580\t0x4\tours\t{known}\t-\ti\t'
                                         'seq@0x40011000=(1,0)\t-\n')
        sums.append(hashlib.sha256((tmp / f'{name}.tsv').read_bytes()).hexdigest())
    named = f'TABLE {sums[0]} seq_same#1'
    rc, out = mapped_run(tmp, 'e2e', 'e2e')
    urc, units, err, rows = units_reach(tmp, ['e2e'], funcs)
    ok = (rc == 0 and out.startswith(f'MAP {landed_sum(tmp)}\n{named}\n') and urc == 0 and len(units) == 1
          and (tmp / 'e2e' / 'tables.txt').read_text() == named + '\n' and units[0].startswith('UNIT seq_same PROVEN: ')
          and ', defsyms ' in units[0] and rows == [f'ROWS seq_same: {sums[0][:8]}:seq_same#1'])
    print(f'{"PASS" if ok else "FAIL"} end to end: qk_diff exit {rc}, qk_units --reach --landed exit {urc}: '
          f'{units or err[-200:]} {rows}')
    failed = not ok
    rc2, _ = mapped_run(tmp, 'e2e2', 'e2e2')
    urc, units, err, rows = units_reach(tmp, ['e2e', 'e2e2'], funcs)
    ok = (rc2 == 0 and urc == 0 and len(units) == 1 and units[0].startswith('UNIT seq_same PROVEN: rows 2, ')
          and rows == [f'ROWS seq_same: {sums[0][:8]}:seq_same#1 {sums[1][:8]}:seq_same#1'])
    print(f'{"PASS" if ok else "FAIL"} seq_same#1 of two tables joins: exit {urc}: {units or err[-200:]} {rows}')
    failed += not ok
    rc3, _ = mapped_run(tmp, 'e2e3', 'e2e')
    urc, units, err, _ = units_reach(tmp, ['e2e', 'e2e3'], funcs)
    ok = rc3 == 0 and urc == 2 and not units and f'{sums[0][:8]}:seq_same#1 is in an earlier file too' in err
    print(f'{"PASS" if ok else "FAIL"} one table run twice is refused: exit {urc}: {err[-160:]}')
    failed += not ok
    rc, out = qk_diff(tmp, 'e2e_dup', [tmp / 'e2e.tsv', tmp / 'e2e.tsv'], 8)
    ok = rc == 2 and 'a row table given twice' in out
    print(f'{"PASS" if ok else "FAIL"} one table given twice in one run is refused: exit {rc}: {out.strip()[-120:]}')
    failed += not ok
    source = (HERE / 'qk_units.py').read_text()
    for rule, now, then, want in (('the old list-only plan pattern', PLAN_NOW, PLAN_OLD, ''),
                                  ('the MAP line read under another prefix', "line.startswith('MAP ')",
                                   "line.startswith('DEFSYMS ')", 'REFUSED')):
        (tmp / 'qk_units_m.py').write_text(source.replace(now, then))
        mrc, munits, merr, _ = units_reach(tmp, ['e2e'], funcs, tool=tmp / 'qk_units_m.py')
        mok = source.count(now) == 1 and mrc == 2 and not munits and want in merr
        print(f'{"PASS" if mok else "FAIL"} mutant {rule!r} refuses the run: exit {mrc}: {merr[-120:]}')
        failed += not mok
    return failed


def kill_run(tmp, name, *extra, tool=HERE / 'qk_diff.py'):
    """(qk_diff's exit and output, qk_units' exit and UNIT lines) for KILL_ROWS run by that qk_diff."""
    rc, out = qk_diff(tmp, name, [tmp / 'kill.tsv'], 16, '--map', str(tmp / 'landed.defsyms'), *extra, tool=tool)
    (tmp / f'{name}.out').write_text(out)
    urc, units, _, _ = units_reach(tmp, [name], [('branch_same', 0x3180), ('add_same', 0x3100)])
    return rc, out, urc, units


def past64(rc, out, cases):
    """The calls rows' verdicts, their MISMATCH fields and CALLS lines: 70 calls give the digest 6 a case past the
    64 logged ones, 64 calls give it none and print no CALLS line."""
    lines = out.splitlines()
    want = {'calls70_same#1': 'PROVEN', 'calls70_late#1': 'MISMATCH', 'calls64_same#1': 'PROVEN',
            'calls64_late#1': 'MISMATCH'}
    got = {x.split()[1]: x.split()[2] for x in lines if x.startswith('ROW calls')}
    return (rc == 1 and got == want
            and any(x.startswith('MISMATCH calls70_late#1 ') and 'log calls70/70,tail_past64:' in x for x in lines)
            and any(x.startswith('MISMATCH calls64_late#1 ') and 'log calls64/64,call63:' in x for x in lines)
            and f'CALLS calls70_same#1: past 64 given {6 * cases}, compared {6 * cases} over {cases} cases' in lines
            and not any(x.startswith('CALLS calls64_') for x in lines))


def strcap_units(tmp, name, tool=HERE / 'qk_units.py'):
    """(holds, exit, UNIT lines or stderr) for that qk_units over the strcap run name: exit 2, str_same PROVEN and
    each unit with a REFUSED row REFUSED."""
    urc, units, err, _ = units_reach(tmp, [name], STRCAP_FUNCS, tool=tool)
    return urc == 2 and [u.split(':')[0] for u in units] == STRCAP_UNITS, urc, units or err[-200:]


def strcap(tmp, name, tool=HERE / 'qk_diff.py'):
    """(holds, exit, qk_units' exit and lines) for the strcap rows mapped at 8 cases by that qk_diff: the counts on
    the R lines as CAPPED, each only when N > 0, the judge's lines naming 8 cases, the counted rows REFUSED."""
    rc, out = qk_diff(tmp, name, [tmp / 'strcap.tsv'], 8, '--map', str(tmp / 'landed.defsyms'), tool=tool)
    (tmp / f'{name}.out').write_text(out)
    res = tmp / name / 'results.txt'
    results = res.read_text().splitlines() if res.exists() else []
    fields = {(tag, key): {x for line in results if line.startswith(f'R {tag} {key}.') for x in line.split()
                           if x.startswith(('unterm=', 'fmtref='))} for tag, key in CAPPED}
    lines = out.splitlines()
    named = {x for x in lines if x.startswith(('UNTERMINATED ', 'FMT-REFUSED '))}
    verdicts = {x.split()[1]: x.split()[2] for x in lines if x.startswith('ROW ')}
    units_ok, urc, units = strcap_units(tmp, name)
    ok = (rc == 2 and fields == CAPPED and named == STRCAP_NAMED and units_ok
          and verdicts == {key: 'PROVEN' if key.startswith('str_same') else 'REFUSED' for _, key in CAPPED})
    return ok, rc, urc, units


def dump_pair(tmp, name, tool=HERE / 'qk_diff.py'):
    """(holds, exits) for the calls rows at 8 cases by that qk_diff without and with --dump-calls: exit, results.txt and
    every stdout line but the RENODE peaks equal, no calls file without the flag, and with it each case's stock call
    count and its first 64 call texts ('0:1' to '0:40' for calls70_same#1 and calls64_same#1), 4 rows x 8 counts."""
    rc0, out0 = qk_diff(tmp, f'{name}_plain', [tmp / 'calls.tsv'], 8, tool=tool)
    rc1, out1 = qk_diff(tmp, f'{name}_dump', [tmp / 'calls.tsv'], 8, '--dump-calls', tool=tool)
    plain, dumped = tmp / f'{name}_plain', tmp / f'{name}_dump'
    calls = (dumped / 'calls.txt').read_text().splitlines() if (dumped / 'calls.txt').exists() else []
    want = [line for key, n in (('calls70_same#1', 70), ('calls64_same#1', 64)) for k in range(8)
            for line in [f'N {key}.{k} {n}'] + [f'C {key}.{k} {j} 0:{j + 1:x}' for j in range(64)]]
    got = [x for x in calls
           if x.split()[1:2] and x.split()[1].rsplit('.', 1)[0] in ('calls70_same#1', 'calls64_same#1')]
    same = [[x for x in out.splitlines() if not x.startswith('RENODE ')] for out in (out0, out1)]
    holds = (rc0 == rc1 == 1 and same[0] == same[1] and not list(plain.glob('calls.*'))
             and (plain / 'results.txt').read_bytes() == (dumped / 'results.txt').read_bytes()
             and calls[-1:] == ['END'] and got == want and sum(x.startswith('N ') for x in calls) == 32)
    return holds, (rc0, rc1)


def finish(d, failed):
    """Remove the scratch dir when every check held; keep it, named, when one failed (the evidence of its cause)."""
    if failed:
        print(f'kept {d}: a check failed, its scratch stays for the cause')
    else:
        shutil.rmtree(d)


def main():
    if sys.argv[1:] not in ([], ['--e2e']):
        print('qk_diff_selftest.py: the only argument is --e2e', file=sys.stderr)
        return 2
    if 'K2_SLOT_HELD' not in os.environ:
        print('qk_diff_selftest.py: starts Renode; set K2_SLOT_HELD=1 when nothing else that is timed runs', file=sys.stderr)
        return 2
    failed = 0
    with tempfile.TemporaryDirectory(prefix='qk_diff_selftest.', delete=False) as d:
        tmp = Path(d)
        try:
            build(tmp)
        except (OSError, subprocess.CalledProcessError) as e:
            print(f'qk_diff_selftest.py: building the synthetic board failed: {e}', file=sys.stderr)
            finish(d, 1)
            return 2
        failed += e2e(tmp)
        if sys.argv[1:] == ['--e2e']:
            print(f'{"FAIL" if failed else "PASS"} qk_diff_selftest --e2e: {failed} checks failed')
            finish(d, failed)
            return 1 if failed else 0
        table(tmp / 'all.tsv', ROWS)
        rc, out = qk_diff(tmp, 'all', [tmp / 'all.tsv'], 64)
        verdicts = {line.split()[1]: line.split()[2] for line in out.splitlines() if line.startswith('ROW ')}
        for i, r in enumerate(ROWS):
            name, want, field = r[0], r[5], r[6]
            key = f'{name}#{sum(x[0] == name for x in ROWS[:i + 1])}'
            got = verdicts.get(key)
            line = next((x for x in out.splitlines() if x.startswith(f'MISMATCH {key} ')), '')
            ok = got == want and (field is None or field in line)
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} {key}: want {want}{f" naming {field.strip()!r}" if field else ""}, '
                  f'got {got}{f": {line}" if line else ""}')
        ok = rc == 1
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a table with a MISMATCH exits 1: got {rc}')
        console = (tmp / 'all' / 'console.txt').read_text()
        ok = 'CPU abort' not in console and 'nests deeper' not in console
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} no fetch aborts Renode and no trap level outlives its run: '
              f'{console.count("CPU abort")} aborts, {console.count("nests deeper")} nested traps')
        results = (tmp / 'all' / 'results.txt').read_text()
        ok = 'ptrs=20006000:3380:' in results and '-2D-73-74-6F-63-6B-00' in results
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a stored literal pointer equal by its bytes is logged with them: '
              f'{results.count("ptrs=")} ptrs fields')
        seen = {key: {x for line in results.splitlines() if line.startswith(f'R stock {key}.') for x in line.split()
                      if x.startswith('sites=')} for key in ('call_same#1', 'ptr_buf#1')}
        ras = {key: int(next(iter(v))[len('sites=0@'):], 16) if len(v) == 1 and re.fullmatch(r'sites=0@[0-9a-f]+',
                                                                                              next(iter(v))) else 0
               for key, v in seen.items()}
        ok = 0x3200 < ras['call_same#1'] < 0x3240 and 0x3240 < ras['ptr_buf#1'] < 0x3280
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} the stock run names each stub call\'s site by its return address, two '
              f'callers of one stub apart: {seen}')
        tails = [x for line in results.splitlines() if line.startswith('R stock calls70_same#1.') for x in line.split()
                 if x.startswith('tail=')]
        ok = (past64(1, out, 64) and len(tails) == 64 and all(re.fullmatch(r'tail=6/6:[0-9a-f]{16}', x) for x in tails)
              and not any('tail=' in line for line in results.splitlines()
                          if line.startswith(('R stock calls64_same#1.', 'R stock calls64_late#1.'))))
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} calls past 64 enter the digest: CALLS for 70 calls, tail=6/6 on '
              f'{len(tails)} of 64 stock cases, none for 64 calls')
        table(tmp / 'proven.tsv', [r for r in ROWS if r[5] == 'PROVEN'])
        rc, out = qk_diff(tmp, 'proven', [tmp / 'proven.tsv'], 16)
        ok = rc == 0
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a table of PROVEN rows exits 0: got {rc}')
        (tmp / 'bad.tsv').write_text(HEAD + 'add_same\t0x3100\t0x4\tours\tselftest\tii\tx\t-\t-\n')
        rc, out = qk_diff(tmp, 'bad', [tmp / 'bad.tsv'], 16)
        ok = rc == 2 and "ret 'x'" in out
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a row with ret x exits 2 naming ret: got {rc}: {out.strip()[-160:]}')
        (tmp / 'mixed.tsv').write_text(HEAD + 'add_same\t0x3100\t0x4\tours\tselftest\tii\tn\t-\t-\n'
                                       'add_same\t0x3100\t0x4\tours\tselftest\tii\ti\t-\t-\n')
        rc, out = qk_diff(tmp, 'mixed', [tmp / 'mixed.tsv'], 16)
        ok = rc == 2 and 'ROW add_same#1 NOTRUN (ret n' in out and 'ROW add_same#2 PROVEN' in out
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a ret n row prints NOTRUN, the next row still runs, exit 2: got {rc}')
        table(tmp / 'leftover.tsv', [('trap_mret', 0x3440, 'i', 'i', '-', 'PROVEN', None)])
        rc, out = qk_diff(tmp, 'leftover', [tmp / 'leftover.tsv'], 16)
        ok = rc == 0 and 'ROW trap_mret#1 PROVEN' in out
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a run after a trap starts with no QingKe level left (trap_mret alone): '
              f'got {rc}')
        table(tmp / 'split.tsv', [next(r for r in ROWS if r[0] == 'call_same')])
        rc_one, one = qk_diff(tmp, 'one', [tmp / 'split.tsv'], 8)
        rc, out = qk_diff(tmp, 'split', [tmp / 'split.tsv'], 8, '--runs-per-renode', '10')
        merged = [(tmp / name / 'results.txt').read_bytes() if (tmp / name / 'results.txt').exists() else b''
                  for name in ('one', 'split')]
        verdicts = [[x for x in text.splitlines() if x.startswith(('ROW ', 'MUTANT '))] for text in (one, out)]
        restarts = next((int(x.split()[2]) for x in out.splitlines() if x.startswith('RENODE restarts ')), 0)
        peaks = [int(x.split()[-2]) for x in out.splitlines() if x.startswith('RENODE ') and ' peak ' in x]
        ok = (rc_one == rc == 0 and restarts >= 2 and len(peaks) == restarts + 1 and min(peaks) > 0
              and merged[0] == merged[1] and verdicts[0] == verdicts[1])
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} one row cut over {restarts + 1} Renode processes, each logging its peak, '
              f'gives one process\'s results and verdicts: exits {rc_one} {rc}, '
              f'results equal {merged[0] == merged[1]}, peak working sets {peaks} B')
        for i, (stub, ret, want) in enumerate((('0x3300:i:!0', 'n', 'N 1-64'), ('0x3300:i:!65', 'n', 'N 1-64'),
                                               ('0x3300:i:!3=5', 'n', 'no return values'),
                                               ('0x3300:i:!3', 'i', 'only in a ret n row'))):
            (tmp / f'end{i}.tsv').write_text(HEAD + f'loop_same\t0x3540\t0x4\tours\tselftest\t-\t{ret}\t-\t{stub}\n')
            rc, out = qk_diff(tmp, f'end{i}', [tmp / f'end{i}.tsv'], 4)
            ok = rc == 2 and want in out
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} stub {stub} in a ret {ret} row exits 2 naming {want!r}: got {rc}')
        for i, (stub, want) in enumerate((('0x3300:p:->0:1=[1,2,3,4,5,6,7,8,9]', '1 to 8 values'),
                                          ('0x3300:p:->0:1=[]', 'not a 32-bit number'),
                                          ('0x3300:p:->0:1=[1-3]', 'not a 32-bit number'))):
            (tmp / f'turn{i}.tsv').write_text(HEAD + f'turn_one\t0x38c0\t0x4\tours\tselftest\t-\ti\t-\t{stub}\n')
            rc, out = qk_diff(tmp, f'turn{i}', [tmp / f'turn{i}.tsv'], 4)
            ok = rc == 2 and want in out
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} in-turn stub {stub} exits 2 naming {want!r}: got {rc}')
        caps, cap_text = ('0x3300:p:->0:5=[1]', '0x3300:p:->0:5=(1)', '0x3300:p:->0:65=h' + '00' * 65), \
            'LEN 1-4 with values, 1-64 with hex'
        for i, stub in enumerate(caps):
            (tmp / f'cap{i}.tsv').write_text(HEAD + f'out_buf\t0x3280\t0x4\tours\tselftest\t-\ti\t-\t{stub}\n')
            rc, out = qk_diff(tmp, f'cap{i}', [tmp / f'cap{i}.tsv'], 4)
            ok = rc == 2 and cap_text in out
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} out-write stub {stub[:24]} exits 2 naming its LEN cap: got {rc}')
        for i, (fills, want) in enumerate((('seq@0x40011000=(1)', '2-8 words'),
                                           ('seq@0x40011000=(1,2,3,4,5,6,7,8,9)', '2-8 words'),
                                           ('seq@0x40011002=(1,0)', 'word-aligned'),
                                           ('seq@0x20006000=(1,0)', 'periph or core'),
                                           ('seq@0x40011000=(1,0) word@0x40011000=1', 'another fill'))):
            (tmp / f'seq{i}.tsv').write_text(HEAD + f'seq_same\t0x3580\t0x4\tours\tselftest\t-\ti\t{fills}\t-\n')
            rc, out = qk_diff(tmp, f'seq{i}', [tmp / f'seq{i}.tsv'], 4)
            ok = rc == 2 and want in out
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} fills {fills!r} exit 2 naming {want!r}: got {rc}')
        table(tmp / 'stack.tsv', [('stack_init', 0x34c0, '-', 'i', '-'), ('stack_same', 0x34c0, '-', 'i', '-')])
        rc_zero, zero = qk_diff(tmp, 'stack_zero', [tmp / 'stack.tsv'], 16, '--mutants', 'none')
        rc, out = qk_diff(tmp, 'stack_rand', [tmp / 'stack.tsv'], 16, '--stack-fill', 'rand')
        ok = (rc_zero == 0 and 'ROW stack_init#1 PROVEN' in zero and 'ROW stack_same#1 PROVEN' in zero and rc == 1
              and 'ROW stack_same#1 PROVEN' in out
              and any(x.startswith('MISMATCH stack_init#1 ') and 'A0 ' in x for x in out.splitlines()))
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a zero stack hides an uninitialised read (exit {rc_zero}); the rand fill, '
              f'nonzero and the same in every arm, shows it naming A0 and keeps an equal read PROVEN (exit {rc})')
        rc, out, seen_f = fpass(tmp, 'fpass')
        ok = rc == 0 and 'ROW fpass_same#1 PROVEN' in out and seen_f == set(F_SPECIALS)
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} an f value list reaches fa0 bit-exact, each item a case: exit {rc}, '
              f'patterns {sorted(f"{v:#x}" for v in seen_f)}')
        (tmp / 'wide.tsv').write_text(HEAD + 'fpass_same\t0x3500\t0x4\tours\tselftest\tf(0x100000000)\tf\t-\t-\n')
        rc, out = qk_diff(tmp, 'wide', [tmp / 'wide.tsv'], 4)
        ok = rc == 2 and "not a 32-bit number: '0x100000000'" in out
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} an f item over 0xFFFFFFFF exits 2 naming it: got {rc}: {out.strip()[-120:]}')
        mutant = tmp / 'mutant' / 'firmware'
        shutil.copytree(HERE, mutant / 'fn_diff')
        shutil.copytree(HERE.parents[1] / 'emulator' / 'renode', mutant.parent / 'emulator' / 'renode')
        source = (HERE / 'qk_diff.py').read_text()
        for rule, text, without in (("f takes a value list", "if choices and letter not in 'if':",
                                     "if choices and letter != 'i':"),
                                    ('an f list is drawn from', '    if choices:\n        lo, hi = r.choice(choices)',
                                     "    if choices and letter != 'f':\n        lo, hi = r.choice(choices)")):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            rc, out, seen_f = fpass(tmp, f'fpass_{len(text)}', mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and not (rc == 0 and seen_f == set(F_SPECIALS))
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} fails the value list check: exit {rc}, '
                  f'patterns {sorted(f"{v:#x}" for v in seen_f)}')
        for n, want in ((NFILL_CAP, 0), (NFILL_CAP + 1, 2)):
            fills = ' '.join(f'word@{0x20006000 + 4 * k:#x}={k}' for k in range(n))
            (tmp / f'fills{n}.tsv').write_text(HEAD + f'add_same\t0x3100\t0x4\tours\tselftest\tii\ti\t{fills}\t-\n')
            rc, out = qk_diff(tmp, f'fills{n}', [tmp / f'fills{n}.tsv'], 8, '--mutants', 'none')
            ok = rc == want and ('ROW add_same#1 PROVEN' in out if want == 0 else f'more than {NFILL_CAP} fills' in out)
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} a row of {n} fills '
                  f'{"runs PROVEN" if want == 0 else "exits 2 naming the cap"}: got {rc}')
        for rule, text, without in (('the cap is 64', 'NARG, NCHOICE, NFILL, NSTUB = 8, 8, 64, 32',
                                     'NARG, NCHOICE, NFILL, NSTUB = 8, 8, 24, 32'),
                                    ('the cap counts to 64', 'if len(row.fills) > NFILL:',
                                     'if len(row.fills) >= NFILL:')):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            rc, out = qk_diff(tmp, f'fills_m{len(without)}', [tmp / f'fills{NFILL_CAP}.tsv'], 8, '--mutants', 'none',
                              tool=mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and rc != 0
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} refuses the row at the cap: exit {rc}')
        table(tmp / 'late.tsv', [next(r for r in ROWS if r[0] == 'loop_late')])
        text, without = "if k + 1 == st['end']:", "if st['end']:"
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
        rc, out = qk_diff(tmp, 'late_m', [tmp / 'late.tsv'], 8, tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(text) == 1 and not (rc == 1 and 'ROW loop_late#1 MISMATCH' in out)
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'!N ends at the first call\' misses the second pass: exit {rc}')
        table(tmp / 'draw.tsv', [r for r in ROWS if r[0] == 'call_same' and '=(' in r[7]])
        text, without = "if nth and (st['rets'] or st['draw']):", "if st['rets'] or st['draw']:"
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
        rc, out = qk_diff(tmp, 'draw_m', [tmp / 'draw.tsv'], 8, tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(text) == 1 and rc == 2
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'no stub takes returns\' refuses a drawing stub: exit {rc}')
        table(tmp / 'turn.tsv', [r for r in ROWS if r[0] == 'seq_late' and r[5] == 'MISMATCH'])
        text, without = 'loads[0] += 1', 'loads[0] += 0'
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
        rc, out = qk_diff(tmp, 'turn_m', [tmp / 'turn.tsv'], 8, tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(text) == 1 and not (rc == 1 and 'ROW seq_late#1 MISMATCH' in out)
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'a seq never advances\' misses the second read: exit {rc}')
        table(tmp / 'out.tsv', [r for r in ROWS if r[0] == 'out_buf'])
        text, without = 'b.WriteBytes(data, p)', 'pass'
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
        rc, out = qk_diff(tmp, 'out_m', [tmp / 'out.tsv'], 8, '--mutants', 'none',
                          tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(text) == 1 and rc == 1 and all(f'ROW out_buf#{k} MISMATCH' in out for k in (1, 2))
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'an out-write writes nothing\' turns both out_buf rows MISMATCH: '
              f'exit {rc}')
        table(tmp / 'outturn.tsv', [r for r in ROWS if r[0] == 'turn_one' and r[5] == 'PROVEN'])
        text, without = 'turn[k % len(turn)] if turn', 'choice([(v, v) for v in turn]) if turn'
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
        rc, out = qk_diff(tmp, 'outturn_m', [tmp / 'outturn.tsv'], 64, '--mutants', 'none',
                          tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(text) == 1 and rc == 1 and 'ROW turn_one#1 MISMATCH' in out
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'in-turn out-writes drawn instead\' turns turn_one#1 MISMATCH: '
              f'exit {rc}')
        for name in ('reset', 'own'):
            table(tmp / f'{name}.tsv', [r for r in ROWS if r[0] == f'turn_{name}'])
        # the count run on: stock2 starts at 3 and reads (7, 5, 7), so stock's two runs differ, a harness fault
        for rule, text, without, name, want_rc, want in (
                ("each run counts a stub's calls from 0", "[0] * len(rec['stubs']), seed",
                 "rec['per'] or [0] * len(rec['stubs']), seed", 'reset', 2, 'IDENTITY turn_reset#1 differs'),
                ('a stub counts its own calls', "k = rec['per'][si]", "k = rec['n']", 'own', 1,
                 'ROW turn_own#1 MISMATCH')):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            rc, out = qk_diff(tmp, f'{name}_m', [tmp / f'{name}.tsv'], 8, '--mutants', 'none',
                              tool=mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and rc == want_rc and want in out
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} gives {want!r}: exit {rc}')
        text = '(OUTCAP if hexed is not None else 4)'
        for i, (rule, without) in enumerate((("an in-turn list takes the values' cap",
                                               '(4 if m[3] is not None else OUTCAP)'),
                                              ('values take at most 4 bytes', '(OUTCAP if hexed is not None else 5)'),
                                              ('hex takes at most 64 bytes', '(OUTCAP + 1 if hexed is not None else 4)'))):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            rc, out = qk_diff(tmp, f'cap_m{i}', [tmp / f'cap{i}.tsv'], 4, tool=mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and not (rc == 2 and cap_text in out)
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} lets out-write stub {caps[i][:24]} past its cap: '
                  f'exit {rc}')
        table(tmp / 'frame.tsv', [r for r in ROWS if r[0] == 'frame_next'])
        text, without = "return 'frame:' + hexof(b.ReadBytes(p, n), n)", "return 'frame:'"
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
        rc, out = qk_diff(tmp, 'frame_m', [tmp / 'frame.tsv'], 8, '--mutants', 'none',
                          tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(text) == 1 and rc == 0 and 'ROW frame_next#2 PROVEN' in out
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'a k argument logs no frame bytes\' turns frame_next#2 PROVEN: '
              f'exit {rc}')
        table(tmp / 'frame_off.tsv', [('str_same', 0x32c0, '-', '-', '-', 'PROVEN', None, '0x3300:k:-')])
        rc, out = qk_diff(tmp, 'frame_off', [tmp / 'frame_off.tsv'], 8, '--mutants', 'none')
        text = "    if where(p) != 'stack':\n        return 'frame-' + where(p)\n"
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, ''))
        mrc, mout = qk_diff(tmp, 'frame_off_m', [tmp / 'frame_off.tsv'], 8, '--mutants', 'none',
                            tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = (source.count(text) == 1 and rc == 0 and 'ROW str_same#1 PROVEN' in out and mrc != 0
              and 'ROW str_same#1 PROVEN' not in mout)
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a k pointer off the stack logs its class (frame-image) and the row is '
              f'PROVEN; mutant \'no class test\' reads it as a frame and the row is not: exits {rc} {mrc}')
        table(tmp / 'framecap.tsv', [('frame_deep', 0x3240, 'i', '-', '-', 'NOTRUN', None, '0x3300:k:-')])
        rc, out = qk_diff(tmp, 'framecap', [tmp / 'framecap.tsv'], 8, '--mutants', 'none')
        said = out + ''.join(p.read_text() for p in (tmp / 'framecap').glob('results*.txt'))
        cap = 'FRAMECAP = 0x400\n'
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(cap, 'FRAMECAP = 0x1000\n'))
        mrc, mout = qk_diff(tmp, 'framecap_m', [tmp / 'framecap.tsv'], 8, '--mutants', 'none',
                            tool=mutant / 'fn_diff' / 'qk_diff.py')
        msaid = mout + ''.join(p.read_text() for p in (tmp / 'framecap_m').glob('results*.txt'))
        ok = (source.count(cap) == 1 and rc == 2 and 'HOOK ERROR' in said and 'below the stack top, past 1024' in said
              and mrc != 2 and 'HOOK ERROR' not in msaid)
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} a k pointer 0x600 below the stack top is the FRAMECAP harness fault; '
              f'mutant \'FRAMECAP 0x1000\' runs it: exits {rc} {mrc}')
        table(tmp / 'kill.tsv', KILL_ROWS)
        off, on = kill_run(tmp, 'kill_off'), kill_run(tmp, 'kill_on', '--skip-killed-across-rows')
        skips = [(tmp / n / 'results.txt').read_text().count(' skip\n') for n in ('kill_off', 'kill_on')]
        ok = (off[2] == on[2] == 0 and off[3] == on[3] and len(on[3]) == 2
              and on[1].startswith(f'MAP {landed_sum(tmp)}\nOPTION --skip-killed-across-rows')
              and 'SKIPPED' not in off[1]
              and any(x.startswith('MUTANT branch_same#2 c.bnez') and x.endswith('SKIPPED killed in branch_same#1')
                      for x in on[1].splitlines()) and skips[1] > skips[0])
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} --skip-killed-across-rows gives the same UNIT lines (exits {off[2]} '
              f'{on[2]}, {on[3]}), names itself first, prints the row-2 bnez SKIPPED, skips {skips[0]} -> {skips[1]} '
              f'runs')
        (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(KILL_KEY, "dkey = '' if ACROSS else row"))
        bad = kill_run(tmp, 'kill_m', '--skip-killed-across-rows', tool=mutant / 'fn_diff' / 'qk_diff.py')
        ok = source.count(KILL_KEY) == 1 and not (bad[2] == on[2] and bad[3] == on[3])
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'key by tag only\' changes the units: qk_diff exit {bad[0]}, '
              f'qk_units exit {bad[2]} {bad[3]}')
        table(tmp / 'calls.tsv', [r for r in ROWS if r[0].startswith('calls')])
        rc, out = qk_diff(tmp, 'calls', [tmp / 'calls.tsv'], 8)
        ok = past64(rc, out, 8)
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} the calls rows alone at 8 cases: exit {rc}')
        for rule, text, without in (('every call past 64 enters the digest', 'tail.AppendData(', 'len('),
                                    ('the digested calls are counted', "rec['dn'] += 1", "rec['dn'] += 0"),
                                    ('the log keeps call 64', "if rec['n'] <= NCALL:", "if rec['n'] < NCALL:")):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            rc, out = qk_diff(tmp, f'calls_m{len(without)}', [tmp / 'calls.tsv'], 8,
                              tool=mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and not past64(rc, out, 8)
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} fails the past-64 check: exit {rc}')
        ok, exits = dump_pair(tmp, 'dump')
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} --dump-calls leaves every verdict output as without it and writes each '
              f'case\'s call count and first 64 call texts, off by default: exits {exits}')
        for i, (rule, text, without) in enumerate((
                ('the dump holds every logged call', "enumerate(rec['calls']):", "enumerate(rec['calls'][1:]):"),
                ('the dump is off by default', "{str(calls) if dump else None!r}", "{str(calls)!r}"))):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            mok, exits = dump_pair(tmp, f'dump_m{i}', mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and not mok
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} fails the dump check: exits {exits}')
        table(tmp / 'strcap.tsv', [r for r in ROWS if r[0] in dict(STRCAP_FUNCS)])
        ok, rc, urc, units = strcap(tmp, 'strcap')
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} strings the 256-byte read cuts (a stub argument, a format, a pointed pair) '
              f'and a refused format make their rows and units REFUSED, counted only when N > 0: exits {rc} {urc}, '
              f'{units}')
        for i, (rule, text, without) in enumerate((
                ('an unterminated argument is counted', "rec['unterm'] += 1\n        return 'unterminated:'",
                 "rec['unterm'] += 0\n        return 'unterminated:'"),
                ('an unterminated pointed pair is counted', "rec['unterm'] += 1\n    return hexof(xd, k)",
                 "rec['unterm'] += 0\n    return hexof(xd, k)"),
                ('a refused format is counted', "rec['fmtref'] += 1", "rec['fmtref'] += 0"),
                ('a counted row is REFUSED', "'REFUSED' if unterm or fmtref else ", ''))):
            (mutant / 'fn_diff' / 'qk_diff.py').write_text(source.replace(text, without))
            mok, rc, urc, units = strcap(tmp, f'strcap_m{i}', mutant / 'fn_diff' / 'qk_diff.py')
            ok = source.count(text) == 1 and not mok
            failed += not ok
            print(f'{"PASS" if ok else "FAIL"} mutant {rule!r} fails the strcap check: exits {rc} {urc}')
        units_source, text = (HERE / 'qk_units.py').read_text(), "'REFUSED' if refused"
        (tmp / 'qk_units_m.py').write_text(units_source.replace(text, "'PROVEN' if refused"))
        mok, urc, units = strcap_units(tmp, 'strcap', tmp / 'qk_units_m.py')
        ok = units_source.count(text) == 1 and not mok
        failed += not ok
        print(f'{"PASS" if ok else "FAIL"} mutant \'qk_units reads REFUSED as PROVEN\' fails the strcap units: exit '
              f'{urc} {units}')
        if failed:
            print(out[-3000:])
    finish(d, failed)
    print(f'{"FAIL" if failed else "PASS"} qk_diff_selftest: {failed} checks failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
