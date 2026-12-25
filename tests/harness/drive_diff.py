"""Differential gate: compare our drive.py record with the committed stock record.

    python3 tests/harness/drive_diff.py <stock drive.txt> <ours drive.txt> \
        [--runtime-error <scenario> ...] [--deviation 16] [--deviation 18]

Passes (exit 0) when both files hold the same scenarios and every record is identical. In a
scenario named with --runtime-error, an exception line may differ in its message only, with
the same location and exception type: the interpreter's own wording of an error it raises
on the module's behalf (klipper/deviations.md 1). With --deviation 16, a function's repr may
read <cyfunction Q> in one record and <function Q> in the other, Q compared exactly
(klipper/deviations.md 16). With --deviation 18, the module of a class name may read '__main__'
in the stock record and 'extras.<module>' in ours, only as '<module>', '<Class>' or
<class '<module>.<Class>'> (klipper/deviations.md 18). Every difference is printed, allowed or not.
"""
import re, sys


def records(path):
    parts = re.split(r'(?m)^(?=== )', open(path).read())
    return {p.split('\n', 1)[0][3:]: p.splitlines() for p in parts if p.startswith('== ')}


def same_function_repr(a, b):
    return a.replace('<cyfunction ', '<function ') == b.replace('<cyfunction ', '<function ')


def class_module(module):
    return re.compile(rf"'{module}'(?=, '\w+')|(?<=<class '){module}(?=\.\w+'>)")


STOCK_CLASS_MODULE, OUR_CLASS_MODULE = class_module('__main__'), class_module(r'extras\.\w+')


def same_class_module(a, b):
    return STOCK_CLASS_MODULE.sub('', a) == OUR_CLASS_MODULE.sub('', b)


def same_error(a, b):
    head_a, _, tail_a = a.rpartition('!! ')
    head_b, _, tail_b = b.rpartition('!! ')
    return bool(head_a) and head_a == head_b and tail_a.split(':', 1)[0] == tail_b.split(':', 1)[0]


stock_path, ours_path, *rest = sys.argv[1:]
options = list(zip(rest[::2], rest[1::2]))
if len(rest) % 2 or any(flag not in ('--runtime-error', '--deviation')
                        or flag == '--deviation' and value not in ('16', '18') for flag, value in options):
    sys.exit(__doc__)
runtime_errors = {value for flag, value in options if flag == '--runtime-error'}
function_reprs = ('--deviation', '16') in options
class_modules = ('--deviation', '18') in options
stock, ours = records(stock_path), records(ours_path)
failed = False
for name in sorted(set(stock) ^ set(ours)):
    failed = True
    print(f'only in {"stock" if name in stock else "ours"}: {name}')
for name in [n for n in stock if n in ours and stock[n] != ours[n]]:
    a, b = stock[name], ours[name]
    pairs = list(zip(a, b))
    kinds = set()
    for x, y in pairs:
        if x != y and name in runtime_errors and same_error(x, y):
            kinds.add('runtime error text')
        elif x != y and function_reprs and same_function_repr(x, y):
            kinds.add('function repr')
        elif x != y and class_modules and same_class_module(x, y):
            kinds.add('class module')
        elif x != y:
            kinds.add(None)
    allowed = len(a) == len(b) and None not in kinds
    failed |= not allowed
    print(f'{"allowed (" + ", ".join(sorted(kinds)) + ")" if allowed else "DIFFERS"}: {name}')
    for x, y in pairs:
        if x != y:
            print(f'  stock: {x}\n  ours:  {y}')
    for line in a[len(b):]:
        print(f'  stock: {line}')
    for line in b[len(a):]:
        print(f'  ours:  {line}')
print(f'{len(stock)} stock records, {len(ours)} ours: {"FAIL" if failed else "PASS"}')
sys.exit(failed)
