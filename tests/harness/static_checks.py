"""Static checks of a port against its stock Cython module: function names and string constants.

    python3 tests/harness/static_checks.py <module> [our source, default klipper/modules/<module>.py]

1. Per function, the names our source binds, set(co_varnames) | set(co_cellvars) with co_argcount,
   against stock's code object, co_varnames without Cython's genexpr entries. Stock's are read in
   the stock rootfs (tests/harness/run.sh runs this file with --probe). Order differs between Cython and
   CPython; the set may not. Functions stock lacks (nested ones, which stock's class tables do not
   reach) are not compared. A host Python 3.12+ counts set and dict comprehension variables as the
   function's own (PEP 709) where Cython keeps them in their scope, so a finding naming only such
   a variable is not a deviation.
2. Every str and bytes constant of our source occurs in the stock .so.
A name gap a decode documents as unrecoverable is listed in DOCUMENTED and printed as documented
while it stays exactly that gap. Prints each finding and a summary; exits 1 on any finding.
"""
import ast, importlib, inspect, os, subprocess, sys, types

KLIPPY = '/usr/share/klipper/klippy'
# (module, function, the names only stock binds, citation)
DOCUMENTED = [
    ('motor_control_wrapper', 'Motor_Control.set_motor_pin', {'start_time', 'end_time', 'motor_params_init'},
     'notes/motor_control_wrapper.decode.md:1975-1977, never assigned in the compiled code'),
]


def probe(module):
    sys.path.insert(0, KLIPPY)
    mod = importlib.import_module('extras.' + module)
    stack, seen = [mod], set()
    while stack:
        owner = stack.pop()
        for value in vars(owner).values():
            if inspect.isclass(value) and value.__module__ == mod.__name__:
                if value not in seen:
                    seen.add(value)
                    stack.append(value)
                continue
            code = getattr(getattr(value, '__func__', value), '__code__', None)
            if code is not None and getattr(value, '__module__', None) == mod.__name__:
                print(f'{value.__qualname__}\t{code.co_argcount}\t{" ".join(code.co_varnames)}')


def stock_names(module):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = subprocess.run([os.path.join(root, 'run.sh'), __file__, '--probe', module], capture_output=True,
                         text=True, check=True).stdout
    names = {}
    for line in out.splitlines():
        if line.count('\t') == 2:
            qual, args, varnames = line.split('\t')
            names[qual] = (int(args), set(varnames.split()) - {'genexpr'})
    return names


def our_functions(code):
    for const in code.co_consts:
        if isinstance(const, types.CodeType):
            yield const.co_qualname, const
            yield from our_functions(const)


def main(module, source):
    tree = ast.parse(open(source).read())
    stock = stock_names(module)
    documented = {q: (names, cite) for m, q, names, cite in DOCUMENTED if m == module}
    findings, compared = [], 0
    for qual, code in our_functions(compile(tree, source, 'exec')):
        if qual in stock:
            compared += 1
            ours = (code.co_argcount, set(code.co_varnames) | set(code.co_cellvars))
            only_stock, only_ours = stock[qual][1] - ours[1], ours[1] - stock[qual][1]
            if ours == stock[qual]:
                continue
            gap = documented.get(qual)
            if gap and ours[0] == stock[qual][0] and not only_ours and only_stock == gap[0]:
                print(f'documented {qual}: only stock {sorted(only_stock)} ({gap[1]})')
                continue
            findings.append(f'names {qual}: argcount stock {stock[qual][0]} ours {ours[0]}; only stock '
                            f'{sorted(only_stock)}; only ours {sorted(only_ours)}')
    rootfs = os.environ.get('K2_ROOTFS', os.path.expanduser('~/k2-firmware/1.1.8.0/rootfs'))
    blob = open(f'{rootfs}{KLIPPY}/extras/{module}.cpython-39.so', 'rb').read()
    strings = {n.value for n in ast.walk(tree) if isinstance(n, ast.Constant) and isinstance(n.value, (str, bytes))}
    for s in sorted(strings, key=repr):
        if (s if isinstance(s, bytes) else s.encode()) not in blob:
            findings.append(f'string not in stock: {s!r}')
    for line in findings:
        print(line)
    print(f'{module}: {compared} of {len(stock)} stock functions compared, {len(strings)} strings: '
          f'{len(findings)} findings')
    return bool(findings)


if __name__ == '__main__':
    if sys.argv[1] == '--probe':
        probe(sys.argv[2])
    else:
        module = sys.argv[1]
        sys.exit(main(module, sys.argv[2] if len(sys.argv) > 2 else f'klipper/modules/{module}.py'))
