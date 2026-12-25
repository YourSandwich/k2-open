"""Two mutants of our motor image for run_c_check.py, each one instruction made a nop, found in the build's own ELF:
'store', cmd_boot's from-frame store of boot_key (the first halfword store to 0x28 of a0); 'reset', hal_iwdg_enable's
call of IWDG_Enable. Each is written as <out>/<name>.bin with its site, old and new bytes and sum.

usage: run_c_mutants.py ELF BIN OUT_DIR   (BIN the image linked from ELF at 0x3000; exit 0 both written)
"""
import hashlib, re, subprocess, sys
from pathlib import Path

BASE = 0x3000  # the image's link address: a run address is the image offset + 0x3000
NOP = {2: bytes.fromhex('0100'), 4: bytes.fromhex('13000000')}  # c.nop, addi zero, zero, 0
INSN = re.compile(r'^ *([0-9a-f]+): ([0-9a-f]{4}(?:[0-9a-f]{4})?) +\t?(\S+)\s*(.*)$')


class Refused(Exception):
    """An input this maker cannot place its site in."""


def listing(elf, symbol):
    """(address, encoding bytes, mnemonic, operands) of each instruction of `symbol`."""
    out = subprocess.run(['llvm-objdump', '-d', '-M', 'no-aliases', '--triple=riscv32',
                          '--mattr=+m,+a,+f,+c,+zicsr,+zifencei,+xwchc', f'--disassemble-symbols={symbol}', str(elf)],
                         capture_output=True, text=True, check=True, stdin=subprocess.DEVNULL).stdout
    found = []
    for line in out.splitlines():
        if m := INSN.match(line):
            word = int(m[2], 16)
            found.append((int(m[1], 16), word.to_bytes(len(m[2]) // 2, 'little'), m[3], m[4]))
    if not found:
        raise Refused(f'{elf}: no instructions of {symbol}')
    return found


def site(elf, symbol, wanted, what):
    hits = [insn for insn in listing(elf, symbol) if wanted(insn)]
    if not hits:
        raise Refused(f'{elf}: {symbol} holds no {what}')
    return hits[0]


def main(args):
    if len(args) != 3:
        print('usage: run_c_mutants.py ELF BIN OUT_DIR')
        return 2
    elf, image, out = Path(args[0]), Path(args[1]), Path(args[2])
    data = image.read_bytes()
    out.mkdir(parents=True, exist_ok=True)
    mutants = {
        'store': site(elf, 'cmd_boot', lambda i: i[2] in ('qk.c.sh', 'c.sh', 'sh') and i[3].endswith('0x28(a0)'),
                      'halfword store to 0x28(a0)'),
        'reset': site(elf, 'hal_iwdg_enable', lambda i: i[2] == 'jal' and i[3].endswith('<IWDG_Enable>'),
                      'call of IWDG_Enable'),
    }
    for name, (address, old, mnemonic, operands) in mutants.items():
        at = address - BASE
        if not 0 <= at <= len(data) - len(old) or data[at:at + len(old)] != old:
            raise Refused(f'{image}: the bytes at offset 0x{at:x} are not {old.hex()} ({mnemonic} {operands})')
        new = NOP[len(old)]
        mutant = data[:at] + new + data[at + len(old):]
        (out / f'{name}.bin').write_bytes(mutant)
        print(f'MUTANT {name}: 0x{address:x} {mnemonic} {operands} {old.hex()} -> {new.hex()}, '
              f'{out / name}.bin {hashlib.sha256(mutant).hexdigest()}')
    print(f'image {image} {hashlib.sha256(data).hexdigest()}')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except (Refused, OSError, subprocess.CalledProcessError) as e:
        print(f'run_c_mutants: refused: {e}')
        sys.exit(1)
