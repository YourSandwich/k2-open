"""Reading aid: strip refcounting, NULL resets and declarations from a CythonDecompile .c file.

Usage: python3 tools/decompile/cython_condense.py <file.c> [function-name-substring]

Keeps calls, conditions, py-line annotations, stores and the labels legend; with a substring,
only the functions whose header line contains it, plus the legend. Never cite the condensed
form: citations always point at the original decompile file and function address.
"""
import re, sys

DROP = re.compile(r'^\s*(?:Py_X?(?:IN|DE)CREF\(.*\);'
                  r'|\w+ = \([\w ]+\*\)0x0;'
                  r'|\w+ = \w+;'
                  r'|[{}]|else \{|\} else \{'
                  r'|(?:undefined\d?|void|int|uint|code|char|bool|float|double)\s*\**\s*\w+(?:\s*\[\d+\])?;'
                  r'|goto LAB_\w+;|LAB_\w+:'
                  r'|iVar\d+ = 0x[0-9a-f]+;'
                  r'|local_\w+ = 0x[0-9a-f]+;'
                  r'|a2 = 0x[0-9a-f]+;)\s*$')

text = open(sys.argv[1]).read()
if len(sys.argv) > 2:
    parts = re.split(r'(?m)^(?=// \S+ @ [0-9a-f]{8}|// labels)', text)
    text = ''.join(p for p in parts if sys.argv[2] in p.split('\n', 1)[0] or p.startswith('// labels'))
for line in text.splitlines():
    if line.strip() and not DROP.match(line):
        print(line.rstrip())
