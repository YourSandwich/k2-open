# How Creality built the closed extras, and what that means for our modules

You need this page when you compile a Klipper module and it has to come out as Creality's. How to build them all is on
[Building](../docs/building.md).

Stock `1.1.7.0`. The closed `extras/*.cpython-39.so` are Cython modules. Our `klipper/modules/<module>.py` is the documented source; where it makes
behaviour on the hardware identical, it is also compiled the way stock was (`CONTRIBUTING.md`). This file holds the build facts every module
shares, the build tool, and what `language_level=2` means at runtime, so the other notes can cite it. Claims marked *inference* are not established.

## Stock build

| Item | Value | Evidence |
|------|-------|----------|
| Cython | 0.29.21 | `_cython_0_29_21` in all seven blobs (`command grep -a -o '_cython_[0-9_]*'`) |
| Compiler | `GCC: (OpenWrt/CodeSourcery GCC 8.3.0 2021.08) 8.3.0` | `.comment` of all seven blobs (`readelf -p .comment`) |
| Interpreter | CPython 3.9.12, built by Creality's OpenWrt SDK for the T113 (`--enable-shared --without-pymalloc --with-lto --enable-optimizations`) | the stock interpreter's `sys.version` and `sysconfig` (`CONFIG_ARGS`), through `tests/harness/run.sh` |
| `language_level` | 2 | `serial_485_wrapper`: the import helper module init uses for every `import` tries a package-relative import first and level 0 on `ImportError`, Cython's `level == -1` path, emitted only without `absolute_import` (`serial_485_wrapper.decode.md`, "Stock build"). All seven blobs: unprefixed string literals are `str`, not `unicode`, which rules out level 3 (below) |
| Directives | the 0.29 defaults: methods are `cython_function_or_method`, `embedsignature` off, `autotestdict` on, `always_allow_keywords` off, no profiling or line tracing, `wraparound` on | `serial_485_wrapper` on the stock runtime (`serial_485_wrapper.decode.md`, "Stock build") |
| C flags | `-Os -pipe -fno-caller-saves -fno-plt -mfloat-abi=hard -Wformat -Werror=format-security -D_FORTIFY_SOURCE=2 -DNDEBUG -fno-inline -fPIC`, linked `-shared -z now -z relro -lrt -lpthread` and libpython | *inference*: the stock interpreter's own extension `CFLAGS`/`LDSHARED`; the blob agrees on `-fno-inline` (`Py_INCREF`/`Py_DECREF` out of line, 67 and 59 callers) and on the link (`NEEDED librt libpthread libpython3.9.so.1.0 libc`, `BIND_NOW`) |
| Target | ARM code, `Tag_CPU_name 7VE`, VFPv3 + NEON, hard float; only `GLIBC_2.4` symbols | `readelf -A`, `objdump -T` of `serial_485_wrapper` |

Unprefixed literals per blob (string table, `is_str` against `is_unicode`):

| Blob | `str` | `unicode` | `bytes` |
|------|-------|-----------|---------|
| `box_wrapper` | 728 | 92 | 26 |
| `filament_rack_wrapper` | 83 | 0 | 4 |
| `motor_control_wrapper` | 336 | 33 | 30 |
| `prtouch_v1_wrapper` | 284 | 0 | 0 |
| `prtouch_v2_wrapper` | 289 | 0 | 0 |
| `prtouch_v3_wrapper` | 316 | 1 | 0 |
| `serial_485_wrapper` | 56 | 0 | 1 |

At level 3 every unprefixed literal would be `unicode`. The `unicode` entries are, by
*inference*, `u''` or non-ASCII literals. Levels 2 and `3str` both give `str`; the import helper settles
level 2 for `serial_485_wrapper`, and each module's decode confirms it for its own blob.

## Our build

`klipper/toolchain/cython_build.sh <source.py>` writes `~/.cache/k2-open/cython/<name>.cpython-39.so`:

- Cython 0.29.21 runs uncompiled from its sdist (SHA256 checked against PyPI) at
  `language_level=2` with no other directive.
- The source is laid out as `klippy/extras/<name>.py` next to an `extras/__init__.py`, so the
  module is named `extras.<name>` and records `klippy/extras/<name>.py` for tracebacks, as
  stock's do.
- gcc compiles with stock's flags plus the arch stock's attributes record (`-marm
  -march=armv7ve -mfpu=neon`), against CPython 3.9.12's headers (tarball MD5 checked against
  python.org) and a `pyconfig.h` filled from the stock interpreter's own configuration
  (`klipper/toolchain/cython/pyconfig.py`), and links stock's libraries.
- **Approximation**: buster's gcc-8 8.3.0 and binutils 2.31.1 (`klipper/toolchain/cython/Containerfile`,
  the pinned image of `klipper/toolchain/chelper/`) stand in for stock's OpenWrt/CodeSourcery GCC 8.3.0.
  The build fails unless the result needs at most `GLIBC_2.28`.

Checked on `serial_485_wrapper`: identical `NEEDED`, `BIND_NOW`/`NOW`, `GLIBC_2.4` only,
`PyInit_serial_485_wrapper`, `_cython_0_29_21`, qualified names and the recorded filename.
Different: `Tag_CPU_name` reads `7-A` (buster's binutils name `-march=armv7ve` that way),
`BIND_NOW` comes as `DT_FLAGS`, and the file is larger (192448 against 143704 bytes) only
because stock's is stripped: `.text` is 107464 against 107660 bytes, with the same
instruction mix (`serial_485_wrapper.decode.md`, Stock build).

`klipper/toolchain/cython_build.sh <dir/file.pyx> <module>` builds a .pyx module (mymovie):

- Cython's `compile_single` with `full_module_name=<module>`, because 0.29's command line has
  no module-name option. The source is laid out as `klippy/<dir>/<file>.pyx`, the path
  tracebacks name.
- C++ output (`cplus`), compiled by g++-8 8.3.0-6 from the same pinned snapshot with the same
  flags. The generated file sits at `klippy/<dir>/<file>.cpp`, the name stock's mymovie records
  as `__pyx_cfilenm`.
- Linked against the stock rootfs's own `libm.so.6`, so `pow` binds `GLIBC_2.29` as in stock.
  This branch fails above `GLIBC_2.29`; the .py branch keeps its 2.28 ceiling.

Checked on mymovie: imports with versions and `NEEDED` identical to stock
(`tests/klipper/mymovie_form.sh`).

A `cdef cppclass` defined in a .pyx gets `virtual` methods and a virtual destructor, and a
prefixed C++ name: `cdef cppclass Foo` in module `probe` becomes `struct __pyx_t_5probe_Foo`
(the pinned 0.29.21, `compile_single` with `cplus`). So a class Cython defines cannot reproduce
a hand-written C++ class's layout or its symbol names.

## What `language_level=2` means on Python 3.9

`klipper/toolchain/cython/semantics.py` holds one function per construct. Run on the stock
interpreter, compiled at level 2 and as plain source:

```bash
klipper/toolchain/cython_build.sh klipper/toolchain/cython/semantics.py
tests/harness/run.sh klipper/toolchain/cython/semantics_run.py compiled
tests/harness/run.sh klipper/toolchain/cython/semantics_run.py source
```

| Construct | Compiled at level 2 (stock) | Plain source on CPython 3.9 |
|-----------|-----------------------------|-----------------------------|
| `a / b`, ints in variables | `3.5`, `-3.5` (true division) | same |
| `7 / 2`, `-7 / 2` as constants | `3`, `-4`: folded at compile time with Python 2 floor division | `3.5`, `-3.5` |
| `7.0 / 2`, `7 // 2`, `a // b`, `a % b` | `3.5`, `3`, `-4`, `1` | same |
| `'a'`, `b'a'`, `u'a'` | `str`, `bytes`, `str` | same |
| `str(b'ab')`, `b'ab'[0]` | `"b'ab'"`, `97` | same |
| `isinstance(b'a', str)`, `isinstance(u'a', str)` | `False`, `True` | same |
| `unicode`, `basestring`, `long`, `xrange` | work (`unicode('x') == 'x'`, `basestring` matches `str` but not `bytes`, `long` is `int`, `xrange` is `range`) | `NameError` |
| `round(2.5)`, `round(3.5)`, `round(-2.5)`, `round(2.675, 2)` | `2`, `4`, `-2`, `2.67` (Python 3 rounding, an `int` without ndigits) | same |
| `map`, `zip`, `filter`, `range` | iterators / `range` objects | same |
| `d.keys()`, `.values()`, `.items()` | views | same |
| `d.iteritems()`, `d.has_key(k)` | work (`iteritems` returns the items view) | `AttributeError` |
| `1 < 'a'` as constants | `True`: folded with Python 2 ordering | `TypeError` |
| `a < b`, int against str in variables; `None < 1` | `TypeError` | same |
| name bound by `except E as err` after the block | still bound | `UnboundLocalError` |
| list comprehension variable after the comprehension | leaks (last value) | `NameError` |
| `print('a', 'b')` | prints `('a', 'b')` (a tuple, the print statement) | prints `a b` |
| `exec('x = 1', ns)` | works | same |
| generator expression's outermost iterable | evaluated at the first `next()` | evaluated when the generator is created |
| zero-argument `super()` in a class | works | same |
| keyword-only arguments, f-strings, `nonlocal` | compile and work | same |
| `import x` inside package `extras` | `extras.x` first, then `x` | `x` |
| `max(a(), b())`, `min(a(), b())`: the order the arguments are evaluated | `b`, then `a` | `a`, then `b` |
| `max(a(), b(), c())`, `min(..)` with three arguments | `b`, `c`, then `a`: every argument after the first, in order, then the first | `a`, `b`, `c` |
| `max([a(), b()])`, `max((a(), b()))`: one list or tuple display | `b`, then `a`, as if the elements were arguments | `a`, then `b` |
| `max(a(), b(), key=abs)` | `a`, then `b` (not inlined) | same |
| ties between runtime values: `max(x, y)`, `min(x, y)` with `x == y`, 2 or 3 arguments or a list | the first extreme argument (`max(1.0, 1)` is `1.0`, `max(1, 1.0)` is `1`) | same |
| ties between constants: `max(1, 1.0)`, `min(1, 1.0)` | `1.0`: folded to a C double | `1` |
| `max(1.0, 1, True)`, `min(1.0, 1, True)`: three constants of mixed type | does not build: gcc rejects the generated C (`cannot convert to a pointer type`); not in `semantics.py`, as it stops the build | `1.0` |

The `max`/`min` rows come from Cython inlining those builtins, not from the language level;
they are here because our modules compile at level 2 (other levels were not tried).

Differences besides these, found in `serial_485_wrapper` and recorded in
`klipper/deviations.md`, are not about the language level but about the runtime: Cython's own
error messages (1), traceback frames (2), log caller fields (3), the module `__builtins__` (4),
`except` tuple validation (5) and keyword arguments on self-only methods (7). Entry 6 is the
import row above.

## Rules that follow

- **Our sources** run both ways: directly under CPython and compiled at level 2, and the
  gates compare both forms with stock. So `klipper/modules/<module>.py` uses only constructs whose
  rows read "same": no integer `/` on constants, no constant comparisons of mixed types, no
  Python 2 builtins or dict methods, no reuse of an `except` name or a comprehension variable
  after its block, and `print` (if ever needed) with one argument.
- **`max` and `min`**: Cython evaluates the arguments after the first, then the first. Where
  stock passes calls with side effects (a collaborator call, a log line), the decompile shows
  that order; a port evaluates them into locals in that order and passes the locals, so both
  forms make the calls as stock does. Constant arguments of mixed type are avoided.
- **Decoding a blob**: the decompile shows what stock's source compiled to. A constant
  expression appears already folded with Python 2 rules (a `/` between integer constants has
  floored); a Python 2 builtin or dict method appears as Cython's replacement; a `print` with
  several arguments prints a tuple. Port the behaviour, written with constructs from the
  "same" rows, and note the stock source form as *inference*.

## Cython runtime helpers in the decompile

`tools/decompile/CythonDecompile.java` names the Cython 0.29.21 utility functions a blob calls,
so a decompile reads `PyUnicode_Equals(x, k_.., 2)` rather than `FUN_00031748(..)`; each
decompile's `_helpers.txt` lists what it named. The first 41 rules came from
`serial_485_wrapper`. The rules below came from `box_wrapper`'s most-called unnamed functions
(1243 of its 1346 `FUN_` call sites). Each body was read in Ghidra's decompiler at the box
address given, and the tool matches it by its own criteria: the exact set of named callees, a
referenced string, or, where neither separates two helpers, the exact instruction mnemonics.
In box, GOT `+0x2ac`/`+0x294` are `_Py_TrueStruct`/`_Py_FalseStruct` and the fallback slots are
named by `readelf -r` (`DT_PLTGOT` `0x234cf0`).

Before the rules were fixed, a replay of the tool's naming over every function of box,
serial_485 and motor_control checked that no earlier match changes, and that every new match
outside box is either instruction-identical to the box helper or a GCC clone with its own rule.
Three kinds of variant have their own rules:

- `PyInt_AddObjC` and `PyInt_AndObjC` end in one shared block. Ghidra gives it to either one,
  run by run (three seeded runs of box, only these two functions differed), so each has a rule
  with and without `PyLong_FromLongLong` among its callees.
- serial_485's `GetItemInt_Fast` and `PyObject_GetSlice` are clones with constants folded in:
  the wraparound check fixed (2 parameters, box's has 3) and the slice fixed to `o[0:stop]`
  (2 parameters, box's has 8). Each is pinned by its mnemonics with its own signature.
- serial_485's `Contains` is a clone with `in` folded in: 2 parameters, box's has 3, the
  operator. It is named `ContainsIn`, so a 2-argument call never reads as the generic helper
  with its operator hidden. Each of the seven blobs has exactly one `PySequence_Contains`
  wrapper: serial_485 the clone (`1533c`), the other six the generic one (box `30278`,
  filament_rack `85e8`, motor_control `186f0`, prtouch_v1 `117a4`, prtouch_v2 `1190c`,
  prtouch_v3 `16b50`; disassembly).

| Name | Python it implements | Matched by | Body evidence | Where (box, serial_485, motor_control) |
|------|----------------------|------------|---------------|----------------------------------------|
| `Pyx_PyDict_GetItem` | `d[key]` on a dict: `KeyError(key)`, a tuple key wrapped | callees | `PyDict_GetItemWithError`; `PyErr_SetObject(PyExc_KeyError, ..)`; `PyTuple_Pack(1, key)` | `33850`, `954c`, `1bdfc` |
| `PyUnicode_Equals` | `a == b` (op 2), `a != b` (op 3), str fast path | callees | `PyUnicode_Type` checks, `memcmp`, `PyObject_RichCompare` fallback | `31748`, -, `19760` |
| `GetItemInt_Fast` | `o[i]` with a constant integer index | callees + mnemonics | list and tuple fast paths, `sq_item`, else `PyObject_GetItem(o, PyLong_FromSsize_t(i))` | `3b4a0`, `b4a8` (clone), - |
| `GetItemInt_List_Fast` | `L[i]`, `L` known to be a list | callees + mnemonics | list fast path, else `PyObject_GetItem` | `39f44`, -, - |
| `PyInt_AddObjC` | `x + N`, `x += N` | callees (2 variants) | int and float fast paths; fallback `PyNumber_Add`/`PyNumber_InPlaceAdd` (GOT `+0x264`/`+0x260`) | `34964`, -, `1cd38` |
| `PyInt_SubtractObjC` (box's shape) | `x - N`, `x -= N` | callees | fallback `PyNumber_Subtract`/`PyNumber_InPlaceSubtract` (GOT `+0x2fc`/`+0x304`) | `34728`, -, - |
| `PyInt_AndObjC` | `x & N` | callees (2 variants) | int path only; fallback `PyNumber_And`/`PyNumber_InPlaceAnd` (GOT `+0x290`/`+0x284`) | `3453c`, -, - |
| `PyInt_EqObjC` | `x == N` | callees + mnemonics | `RichCompare(.., 2)` fallback; returns GOT `+0x2ac`/`+0x294` | `34324`, -, - |
| `PyInt_NeObjC` | `x != N` | callees + mnemonics | `RichCompare(.., 3)` fallback | `34444`, -, - |
| `PyFloat_AddObjC` (box's shape) | `x + c`, `c` a float constant | callees | `PyLong_AsDouble`; `PyFloat_FromDouble(.. + c)`; fallback `PyNumber_Add`/`PyNumber_InPlaceAdd` | `35068`, -, - |
| `RaiseClosureNameError` | a closure variable read before assignment | string | `NameError`: `free variable '%s' referenced before assignment in enclosing scope` | `2fd2c`, `7b74`, `18214` |
| `Pyx_PyUnicode_Join` | an f-string or other string Cython builds from parts | string | `PyUnicode_New`, `_PyUnicode_FastCopyCharacters`; `join() result is too long for a Python string` | `30340`, -, `18794` |
| `PyObject_GetSlice` | `o[a:b]` | string + mnemonics | `PySlice_New`; `'%.200s' object is unsliceable` | `354d4`, `b3d4` (clone), `1d4bc` |
| `PyObject_Append` | `L.append(x)` on an untyped `L` | callees | list fast path (`Pyx_PyList_Append`), else `CallMethod1(L, 'append', x)` | `44140`, -, `27558` |
| `Pyx_PyList_Append` | `L.append(x)`, `L` known to be a list | callees + mnemonics | in-place store while `allocated/2 < len < allocated`, else `PyList_Append` | `32984`, -, `1a828` |
| `ListComp_Append` | the append inside a list comprehension | callees + mnemonics | in-place store while `len < allocated`, else `PyList_Append` | `329e4`, -, `1a888` |
| `PyDict_ContainsTF` | `x in d` (op 2), `x not in d` (op 3) | callees + mnemonics | `PyDict_Contains` | `3023c`, -, - |
| `Contains` | `x in s` (op 2), `x not in s` (op 3) | callees + mnemonics | `PySequence_Contains(s, x)`; the result compared with `op == 2` (`sub r4, r4, #2; clz; lsr` on `r2`) | `30278`, -, `186f0` |
| `ContainsIn` | `x in s` | callees + mnemonics | `PySequence_Contains(s, x)`; `result == 1` (`subge; clzge; lsrge`); `r2` never read, no caller loads it | -, `1533c`, - |
| `dict_iter_next` | one step of a `for` over a dict or its views | string | `PyDict_Next`, tuple, list and `PyIter_Next` paths; `dictionary changed size during iteration` | `3a354`, -, `1f924` |
| `PyUnicode_From_int` | decimal text of a C integer inside a built string | callees + string | the `"000102..99"` digit table, `PyUnicode_FromOrdinal` | `3908c`, -, `1f13c` |
| `CyFunction_New` | creating a function object (`def`, nested `def`) | callees + mnemonics | `_PyObject_GC_New(<type>)`, an init call, `PyObject_GC_Track`; 296 references in box, one per method (290) and nested function (6) | `3a768`, -, - |
| `Generator_New` | creating a generator (a genexpr) | callees + mnemonics | `_PyObject_GC_New`; stores body, closure, name, qualname and module name; `PyObject_GC_Track`; 8 references in box, its 8 genexprs | `3975c`, `af84`, `1ec90` |
| `Coroutine_clear` | generator teardown | callees | clears the generator's fields, then `Coroutine_ExceptionClear` | `31068`, `8324`, `19244` |
| `Coroutine_ExceptionClear` | a generator's saved exception | callees + mnemonics | clears three fields | `31030`, `82ec`, `1920c` |
| `copy_spec_to_module` | module creation | callees | `PyObject_GetAttrString` then `PyDict_SetItemString` | `1a0b8`, `4a58`, `dec0` |

`Pyx_` marks a name whose plain form is a CPython API function (`PyList_Append` and
`PyUnicode_Join` are imported by these blobs, `PyDict_GetItem` is not but could be), so a
decompile never shows a helper and an API function under one name.
