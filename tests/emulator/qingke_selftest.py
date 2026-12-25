"""Check renode/QingKeCore.cs in Renode against LLVM's decode of a QingKe image, and its HPE.

usage: llvm-objdump -d -M no-aliases --triple=riscv32 --mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc <elf> \
         | K2_SLOT_HELD=1 python3 tests/emulator/qingke_selftest.py [renode_dir]   (exit 2 outside
           the slot)
1. Every 16-bit instruction LLVM decodes as qk.c.* matches exactly one handler pattern, any other none.
2. Every qk.c.* site runs once in Renode on ch32v30x.repl from renode_dir (default: renode/ here) against
   patterned SRAM: a load's register, a store's bytes read back, must be what LLVM's operands say.
3. An interrupt through a vector table off the 64-byte grid reaches its handler, the 16 caller-saved
   registers it clobbers are back after mret (HPE), and gintenr reads back MIE/MPIE.
4. Nesting: interrupt 39 preempts 41's handler once it re-enables MIE, and 41's mret still returns to main in
   Machine mode (main reads mstatus, which traps in User mode).
Needs llvm-mc and Renode (K2_RENODE, default ~/opt/renode-1.17.0/renode).
"""
import os, re, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from renode_stdin import held_stdin

if 'K2_SLOT_HELD' not in os.environ:
    print(f'{Path(__file__).name}: starts Renode; set K2_SLOT_HELD=1 when no other Renode run is on this machine', file=sys.stderr)
    sys.exit(2)

ABI = 'zero ra sp gp tp t0 t1 t2 s0 s1 a0 a1 a2 a3 a4 a5 a6 a7 s2 s3 s4 s5 s6 s7 s8 s9 s10 s11 t3 t4 t5 t6'.split()
SLOTS, RESULTS = 0x20000000, 0x2001A000
FILL = [(7 * i + 3) & 0xFF for i in range(251)]  # sram FillWithRepeatingData period, prime so slots differ
RENODE = os.environ.get('K2_RENODE', os.path.expanduser('~/opt/renode-1.17.0/renode'))
CPU = "monitor.Machine['sysbus.cpu']"
renode_dir = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).with_name('renode')).resolve()


def memory(address):
    return FILL[(address - SLOTS) % len(FILL)]


def assemble(source, tmp, name):
    (tmp / f'{name}.s').write_text(source)
    subprocess.run(['llvm-mc', '-triple=riscv32', '-mattr=+c,+zicsr,+xwchc', '-filetype=obj',
                    str(tmp / f'{name}.s'), '-o', str(tmp / f'{name}.o')], check=True)
    subprocess.run(['llvm-objcopy', '-O', 'binary', '-j', '.text', str(tmp / f'{name}.o'), str(tmp / f'{name}.bin')],
                   check=True)
    return tmp / f'{name}.bin'


def read(tmp, value):
    """A monitor line that appends `value`, an IronPython 2.7 expression, to tmp/reads.txt."""
    return f'python "with open(\'{tmp / "reads.txt"}\', \'a\') as f: print >>f, {value}"\n'


def word(address):
    return f'monitor.Machine.SystemBus.ReadDoubleWord(0x{address:08X})'


def renode(script, tmp):
    """The values `script`'s read() lines appended, in order, and Renode's console output. The console output is not
    parsed: the logger's lines can land inside a printed value (gd32_exti_selftest.py)."""
    (tmp / 'test.resc').write_text(f'path add @{renode_dir}\nmach create "t"\n'
                                    'machine LoadPlatformDescription @ch32v30x.repl\n' + script + 'quit\n')
    with held_stdin(b'quit\n') as (r, _):
        out = subprocess.run([RENODE, '--disable-gui', '--console', '-e', f'include @{tmp / "test.resc"}'],
                             stdin=r, capture_output=True, text=True, timeout=600).stdout
    reads = tmp / 'reads.txt'
    values = [int(v) for v in re.findall(r'^(\d+)$', reads.read_text(), re.M)] if reads.exists() else []
    reads.unlink(missing_ok=True)
    return values, out


sites, patterns, others, failed = [], [], [], 0
source = renode_dir.joinpath('QingKeCore.cs').read_text()
for p in re.findall(r'InstallCustomInstruction\("([01x]{16})"', source):
    patterns.append((int(p.replace('0', '1').replace('x', '0'), 2), int(p.replace('x', '0'), 2)))
for line in sys.stdin:
    m = re.match(r'\s*([0-9a-f]+):\s+([0-9a-f]{4})\s+\t(\S+)\t?(.*)', line)
    if m:
        halfword, mnemonic = int(m[2], 16), m[3]
        claimed = sum(halfword & mask == value for mask, value in patterns)
        if mnemonic.startswith('qk.c.'):
            sites.append((halfword, mnemonic, m[4].strip()))
        else:
            others.append(halfword)
        if claimed != mnemonic.startswith('qk.c.'):
            failed += 1
            print(f'FAIL {m[1]}: {halfword:04x} {mnemonic} claimed by {claimed} patterns')
print(f'{len(sites)} qk.c.* sites and {len(others)} other 16-bit instructions checked against {len(patterns)} patterns')

with tempfile.TemporaryDirectory() as tmpdir:
    tmp = Path(tmpdir)
    blocks, expected = [], []
    for i, (halfword, mnemonic, operands) in enumerate(sites):
        data, imm, base = re.fullmatch(r'(\w+), (\w+)\((\w+)\)', operands).groups()
        size, slot, imm = {'b': 1, 'h': 2}[mnemonic[6]], SLOTS + 0x40 * i, int(imm, 0)
        value = slot if data == base else 0xA5000000 | i
        block = [f'li {base}, {slot}', f'li {data}, {value}' if mnemonic[5] == 's' and data != base else '',
                 f'.half 0x{halfword:04x}']
        if mnemonic[5] == 's':
            block.append(f'{"lbu" if size == 1 else "lhu"} t1, {imm}({base})')
            expected.append(value & (1 << 8 * size) - 1)
            data = 't1'
        else:
            expected.append(sum(memory(slot + imm + k) << 8 * k for k in range(size)))
        block += [f'li t0, {RESULTS + 4 * i}', f'sw {data}, 0(t0)']
        blocks.append('\n'.join(b for b in block if b))
    program = assemble('\n'.join(blocks) + '\nend:\n  j end\n', tmp, 'xw')
    script = (f'sram FillWithRepeatingData [{", ".join(map(str, FILL))}]\n'
              f'sysbus LoadBinary @{program} 0x08000000\ncpu PC 0x0\nemulation RunFor "0.01"\n'
              + ''.join(read(tmp, word(RESULTS + 4 * i)) for i in range(len(sites))))
    results, out = renode(script, tmp)
    wrong = [i for i, (got, want) in enumerate(zip(results, expected)) if got != want]
    if len(results) != len(expected) or wrong:
        failed += 1
        print(f'FAIL XW execution: {len(results)} results for {len(expected)} sites, {len(wrong)} wrong')
        for i in wrong[:10]:
            print(f'  {sites[i][1]} {sites[i][2]} ({sites[i][0]:04x}): got 0x{results[i]:x}, want 0x{expected[i]:x}')
        print(out[-2000:])
    else:
        print(f'ok   XW execution: {len(sites)} sites')

    caller_saved = [1, 5, 6, 7, 10, 11, 12, 13, 14, 15, 16, 17, 28, 29, 30, 31]
    table, handler, flag = 0x238, 0x400, RESULTS - 4  # table off the 64-byte grid, as the motor image's 0x3038
    hpe = assemble(f'''
  .org 0x100
  li t0, {table | 3}
  csrw mtvec, t0
  li t0, 0x3
  csrw 0x804, t0
  li t0, 0xE000E104
  li t1, 0x200
  sw t1, 0(t0)
  li t0, 0x88
  csrw 0x800, t0
  csrr s1, 0x800
''' + ''.join(f'  li {ABI[r]}, {0x1000 + r}\n' for r in caller_saved) + f'''
loop:
  j loop
  .org {table + 4 * 41}
  .word {handler}
  .org {handler}
''' + ''.join(f'  li {ABI[r]}, 0\n' for r in caller_saved) + f'''
  li t0, {flag}
  li t1, 1
  sw t1, 0(t0)
  mret
''', tmp, 'hpe')
    script = (f'sysbus LoadBinary @{hpe} 0x08000000\n'
              'cpu AssembleBlock 0xF0020000 "lui t1, 0xF0010; csrw 0x307, t1; jr t0"\n'
              'cpu SetRegister 5 0x100\ncpu PC 0xF0020000\nemulation RunFor "0.001"\n'
              'clic OnGPIO 41 true\ncpu Step 4\nclic OnGPIO 41 false\ncpu Step 40\n'
              + read(tmp, word(flag))
              + ''.join(read(tmp, f'{CPU}.GetRegister({r}).RawValue') for r in [9] + caller_saved))
    values, out = renode(script, tmp)
    restored = values[2:] == [0x1000 + r for r in caller_saved]
    if values[:2] != [1, 0x88] or not restored:
        failed += 1
        print(f'FAIL HPE: handler ran {values[:1]}, gintenr {values[1:2]}, registers {[hex(v) for v in values[2:]]}')
        print(out[-2000:])
    else:
        print('ok   HPE: handler reached through mtvec 0x23b, 16 caller-saved registers restored, gintenr 0x88')

    inner_flag, outer_in, outer_out = RESULTS - 8, RESULTS - 12, RESULTS - 16
    nested = assemble(f'''
  .org 0x100
  li t0, {table | 3}
  csrw mtvec, t0
  li t0, 0xB
  csrw 0x804, t0
  li t0, {0xE000E400 + 41}
  li t1, 0xC0
  sb t1, 0(t0)
  li t0, 0xE000E104
  li t1, 0x280
  sw t1, 0(t0)
  li t0, 0x88
  csrw 0x800, t0
  j main
  .org 0x180
main:
  csrr t2, mstatus
  addi s2, s2, 1
  j main
  .org {table + 4 * 39}
  .word {handler + 0x100}
  .org {table + 4 * 41}
  .word {handler}
  .org {handler}
  li t0, 0x88
  csrw 0x800, t0
  li t0, {outer_in}
  li t1, 1
  sw t1, 0(t0)
spin:
  li t0, {inner_flag}
  lw t1, 0(t0)
  beqz t1, spin
  li t0, {outer_out}
  li t1, 1
  sw t1, 0(t0)
  mret
  .org {handler + 0x100}
  li t0, {inner_flag}
  li t1, 1
  sw t1, 0(t0)
  mret
''', tmp, 'nested')
    script = (f'sysbus LoadBinary @{nested} 0x08000000\n'
              'cpu AssembleBlock 0xF0020000 "lui t1, 0xF0010; csrw 0x307, t1; jr t0"\n'
              'cpu SetRegister 5 0x100\ncpu PC 0xF0020000\nemulation RunFor "0.001"\n'
              'clic OnGPIO 41 true\ncpu Step 20\nclic OnGPIO 41 false\ncpu Step 20\n'
              'clic OnGPIO 39 true\ncpu Step 10\nclic OnGPIO 39 false\ncpu Step 100\n'
              + ''.join(read(tmp, word(a)) for a in (outer_in, inner_flag, outer_out))
              + read(tmp, f'{CPU}.PC.RawValue') + read(tmp, f'{CPU}.GetRegister(18).RawValue'))
    values, out = renode(script, tmp)
    if values[:3] != [1, 1, 1] or len(values) < 5 or not 0x180 <= values[3] < 0x190 or values[4] == 0:
        failed += 1
        print(f'FAIL nesting: outer in/inner/outer out {values[:3]}, PC {[hex(v) for v in values[3:4]]}, main loops {values[4:5]}')
        print(out[-2000:])
    else:
        print(f'ok   nesting: 39 inside 41, then 41\'s mret back to main in Machine mode at PC 0x{values[3]:x}')
print(f'{failed} failed')
sys.exit(failed > 0)
