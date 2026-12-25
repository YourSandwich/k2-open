"""Selftest of tools/origins_check.py on a made-up page and made-up files: each kind of fault once, and none on a page in order."""
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / 'tools'))
import origins_check

LIST = '/'.join(('tools', 'release', 'tree.toml'))
PAGE = '''# Origins

- `kit/tree.c` and
  `kit/tree.h`: GPL-2 or later
- an own word with `no path`: nothing

| Part | Origin | Licence here |
|---|---|---|
| `kit/`, `docs/` | this project | GPL-3.0 |
| `kit/{list,queue}.c` | a library, copyright Somebody | BSD |
| what Creality has in `/usr/bin/kit` and `src/kit.c` | theirs | - |
| `LICENSE`, `kit/LICENSE.list` | texts | - |
'''
FILES = {'docs/origins.md': PAGE, 'LICENSE': 'GPL', 'kit/LICENSE.list': 'BSD', 'kit/own.c': '/* GPLv3. */', 'kit/tree.c': '/* GPL-2.0-or-later */', 'kit/tree.h': '',
         'kit/list.c': '/* Copyright (c) 2015 Somebody, BSD */', 'kit/queue.c': '', 'kit/notes.md': 'It is under the MIT licence.'}
CASES = [
    ('in order', {}, []),
    ('no row', {'other/new.c': ''}, ['other/new.c: docs/origins.md does not name it']),
    ('a row without a file', {'kit/queue.c': None}, ['docs/origins.md:10: kit/queue.c is not here']),
    ('a point of the list without a file', {'kit/tree.h': None}, ['docs/origins.md:3: kit/tree.h is not here']),
    ('a holder that no row names', {'kit/own.c': '/* line one\n * Copyright (C) 2001 Another */'},
     ['kit/own.c: its first lines say "Copyright (C) 2001", and no row for it names a holder']),
    ('a licence that no row names', {'kit/own.c': '// SPDX-License-Identifier: MIT'}, ['kit/own.c: its first lines say "MIT", and no row for it does']),
    ('a licence far down is no notice', {'kit/own.c': '\n' * 12 + '// MIT'}, []),
    ('a licence text that is not named', {'kit/LICENSE.tree': 'GPL 2'}, ['kit/LICENSE.tree: a licence text that docs/origins.md does not name']),
    ('a file the release leaves out', {'gone/plan.c': '', LIST: f'[[group]]\npart = "left out"\npaths = ["gone/", "{LIST}"]\n'}, []),
]


def main() -> int:
    failed = 0
    for name, change, wanted in CASES:
        with tempfile.TemporaryDirectory() as folder:
            for path, text in {**FILES, **change}.items():
                if text is not None:
                    (Path(folder) / path).parent.mkdir(parents=True, exist_ok=True)
                    (Path(folder) / path).write_text(text)
            said = origins_check.complaints(Path(folder))
        if said != wanted:
            failed += 1
            print(f'{name}: {said}, want {wanted}')
    print(f'{len(CASES)} cases, {failed} failed')
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
