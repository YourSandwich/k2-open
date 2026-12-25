"""Self-test for ours.py without podman: a copy of it with its three roots (KLIPPY, REPO, CACHE) moved into a scratch
tree holding stand-in stock blobs, our sources, our builds and a probe that prints its argv and what extras/ holds.
Each case states the exit status and what the probe must print; then every rule's mutant, a copy with that one rule
taken out, must fail the case named for it.

usage: python3 tests/harness/ours_selftest.py
"""
import subprocess, sys, tempfile
from pathlib import Path

OURS = Path(__file__).resolve().parent / 'ours.py'
ROOTS = "KLIPPY, REPO, CACHE = '/usr/share/klipper/klippy', '/repo', '/cache'"
PROBE = ('import os, sys\nextras = sys.argv[0].rsplit("/repo/", 1)[0] + "/klippy/extras"\nprint("argv", sys.argv[1:])\n'
         'for name in sorted(os.listdir(extras)):\n    print(name, open(os.path.join(extras, name)).read().strip())\n')

# case: (arguments, exit status, lines the output must hold, lines it must not[, extras/ left untouched])
CASES = {
    'one module': (['probe.py', 'a', 'x', 'y'], 0, ["argv ['a', 'x', 'y']", 'a.py ours a', 'b.cpython-39.so stock b'],
                   ['a.cpython-39.so stock a']),
    'two modules': (['--also', 'b', 'probe.py', 'a'], 0, ["argv ['a']", 'a.py ours a', 'b.py ours b'],
                    ['b.cpython-39.so stock b']),
    'compiled, two modules': (['--compiled', '--also', 'b', 'probe.py', 'a'], 0,
                              ['a.cpython-39.so ours a built', 'b.cpython-39.so ours b built'], ['a.py ours a']),
    'three modules': (['--also', 'b', '--also', 'c', 'probe.py', 'a'], 0, ['a.py ours a', 'b.py ours b', 'c.py ours c'],
                      []),
    'a module named twice': (['--also', 'a', 'probe.py', 'a'], 0, ['a.py ours a'], []),
    'no stock blob of that name': (['--also', 'z', 'probe.py', 'a'], 2, ['no stock'], ['argv'], True),
    'compiled, an --also module not built': (['--compiled', '--also', 'd', 'probe.py', 'a'], 2,
                                             ['no ours', 'cache/cython/d.cpython-39.so'], ['argv'], True),
    'a file name for a module': (['--also', 'b.py', 'probe.py', 'a'], 2, ['no module name'], ['argv'], True),
    '--also without a module': (['--also'], 2, ['usage:'], ['argv']),
    'no module': (['probe.py'], 2, ['usage:'], ['argv']),
    '--compiled after --also': (['--also', 'b', '--compiled', 'probe.py', 'a'], 2, ['usage:'], ['argv'], True),
}
STOCK = ['a.cpython-39.so stock a', 'b.cpython-39.so stock b', 'c.cpython-39.so stock c', 'd.cpython-39.so stock d']


def tree(root):
    for d in ('klippy/extras', 'repo/klipper/modules', 'cache/cython'):
        (root / d).mkdir(parents=True)
    for name in 'abcd':
        (root / f'klippy/extras/{name}.cpython-39.so').write_text(f'stock {name}')
        (root / f'repo/klipper/modules/{name}.py').write_text(f'ours {name}')
        if name != 'd':  # d has a source of ours but no build
            (root / f'cache/cython/{name}.cpython-39.so').write_text(f'ours {name} built')
    (root / 'repo/probe.py').write_text(PROBE)


def extras(root):
    return [f'{p.name} {p.read_text().strip()}' for p in sorted((root / 'klippy/extras').iterdir())]


def case(name, source, tmp):
    args, want, must, must_not, *untouched = CASES[name]
    root = Path(tempfile.mkdtemp(dir=tmp))
    tree(root)
    copy = root / 'ours.py'
    copy.write_text(source.replace(ROOTS, f"KLIPPY, REPO, CACHE = '{root}/klippy', '{root}/repo', '{root}/cache'"))
    try:
        p = subprocess.run([sys.executable, '-I', str(copy), *args], capture_output=True, text=True, timeout=20)
    except subprocess.TimeoutExpired:
        return False, 'timeout after 20 s'
    out = p.stdout + p.stderr
    lines = out.splitlines()
    left = extras(root)
    ok = (p.returncode == want and all(any(m in x for x in lines) for m in must)
          and not any(m in x for m in must_not for x in lines) and (not untouched or left == STOCK))
    return ok, f'exit {p.returncode}: {" | ".join(lines)[-200:]}' + ('' if left == STOCK else f'; extras {left}')


# (rule, text taken out, what replaces it, the case that must fail under it)
MUTANTS = [
    ('--also modules swapped too', 'for name in dict.fromkeys((module, *also)):', 'for name in (module,):',
     'two modules'),
    ('each --also read', "while args[:1] == ['--also'] and len(args) > 1:", "if args[:1] == ['--also'] and len(args) > 1:",
     'three modules'),
    ('a module swapped once', 'dict.fromkeys((module, *also))', '(module, *also)', 'a module named twice'),
    ('the compiled form for all', "if compiled else f'{REPO}/klipper/modules/{name}.py'",
     "if compiled and name == module else f'{REPO}/klipper/modules/{name}.py'", 'compiled, two modules'),
    ('a missing stock blob refused', "((stock, 'stock'), (source, 'ours'))", "((source, 'ours'),)",
     'no stock blob of that name'),
    ('a missing source of ours refused', "((stock, 'stock'), (source, 'ours'))", "((stock, 'stock'),)",
     'compiled, an --also module not built'),
    ('every module checked before any swap', '    swaps.append((stock, source))\nfor stock, source in swaps:\n'
     '    os.remove(stock)\n', '    os.remove(stock)\n    swaps.append((stock, source))\nfor stock, source in swaps:\n',
     'compiled, an --also module not built'),
    ('module names held', "    if not re.fullmatch(r'[a-z0-9_]+', name):\n", '    if False:\n',
     'a file name for a module'),
    ('usage refused', "if len(args) < 2 or args[0].startswith('--'):", 'if False:', '--also without a module'),
    ('an option where the probe goes refused', " or args[0].startswith('--'):", ':', '--compiled after --also'),
]


def main():
    source, failed = OURS.read_text(), 0
    if source.count(ROOTS) != 1:
        print(f'FAIL ours.py has no single line {ROOTS!r}')
        return 1
    with tempfile.TemporaryDirectory(prefix='ours_selftest.') as tmp:
        for name in CASES:
            ok, detail = case(name, source, tmp)
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} {name}: {detail}')
        for rule, text, without, name in MUTANTS:
            count = source.count(text)
            held, detail = case(name, source.replace(text, without), tmp)
            ok = count == 1 and not held
            failed += not ok
            print(f'{"ok  " if ok else "FAIL"} mutant {rule!r}: case {name!r} fails under it '
                  f'({detail if count == 1 else f"its text found {count} times"})')
    print(f'{failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
