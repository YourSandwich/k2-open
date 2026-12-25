"""Write stock's pyconfig.h: CPython 3.9.12's pyconfig.h.in filled from the stock interpreter.

    tests/harness/run.sh klipper/toolchain/cython/pyconfig.py /cache/cython/src/Python-3.9.12/pyconfig.h.in

Run on the stock interpreter, so every value is the one Creality's build configured. The
interpreter's config vars hold each pyconfig.h define (an undefined one reads 0), so a define
whose value is 0 is written as undefined; nothing in Include/ tests those with #ifdef.
"""
import re, sys, sysconfig

values = sysconfig.get_config_vars()
for line in open(sys.argv[1]):
    m = re.match(r'#undef (\w+)\s*$', line)
    if m and values.get(m.group(1)):
        line = f'#define {m.group(1)} {values[m.group(1)]}\n'
    elif m:
        line = f'/* #undef {m.group(1)} */\n'
    sys.stdout.write(line)
