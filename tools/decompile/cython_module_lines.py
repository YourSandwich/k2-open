"""Print the Python lines a Cython 0.29 function's error stubs report, from an r2 linear disassembly.

Usage: python3 tools/decompile/cython_module_lines.py <blob> <start address> <length> [register]

For a function whose Ghidra decompile stops early, e.g. a module_exec that runs into a literal
pool. Each error stub loads the C line and the Python line as an immediate into a fixed
register (r7 in module_exec, fp in motor_init) and branches to the shared handler, with no
call in between. Prints the scanned range, the first and last stub address, then the sorted lines.
"""
import re, subprocess, sys

blob, start, length = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3], 0)
reg = sys.argv[4] if len(sys.argv) > 4 else 'r7'
asm = subprocess.run(['r2', '-q', '-e', 'bin.baddr=0', '-e', 'scr.color=0', '-e', 'asm.bytes=false',
                      '-e', 'asm.comments=false', '-e', 'asm.lines=false', '-c', f'pD {length} @ {start}', blob],
                     capture_output=True, text=True, check=True).stdout.splitlines()

def next_transfer(i):
    """The first branch, call or return in the 16 instructions after asm[i], or None."""
    for line in asm[i + 1:i + 17]:
        m = re.search(r'\s(b|bl|bx|blx|b[a-z]{2}|pop)\s', line)
        if m:
            return m.group(1)


stubs = {}
for i, line in enumerate(asm):
    m = re.search(rf'0x([0-9a-f]+)\s+(?:mov|movw|movne|moveq)\s+{reg}, (0x[0-9a-f]+|\d+)$', line)
    if m and next_transfer(i) == 'b':
        stubs[int(m.group(1), 16)] = int(m.group(2), 0)
print(f'range {start:#x}-{start + length:#x} stubs {min(stubs):#x}-{max(stubs):#x}')
print(*sorted(set(stubs.values())))
