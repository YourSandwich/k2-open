# serial_485_wrapper: behaviour

You need this page when you check or change the source of `serial_485_wrapper`, with the evidence for it. What the module
does is on [RS485 bus](../docs/rs485.md).

Stock `1.1.7.0`, `extras/serial_485_wrapper.cpython-39.so` (Cython 0.29.21, string `_cython_0_29_21` in the blob). Inputs from the surface:
`serial_485_wrapper.surface.{txt,md}`, `serial_485_wrapper.init.txt`. Claims marked *inference* are not established and must not be cited as stock behaviour.

The decoded logic lives in `klipper/modules/serial_485_wrapper.py`, the one copy of it. This file keeps the evidence,
the branches and edges driven, the confidence and the `py_line` map that translates stock line numbers to ours.

## Evidence and commands

Run from the repo root, bash:

```bash
OUT=~/k2-notes/s485
GCC='GCC compiler not found. Skipping compilation.'
mkdir -p $OUT/decomp
python3 tools/decompile/cython_tables.py ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/serial_485_wrapper.cpython-39.so > $OUT/s485.tables
/opt/ghidra/support/analyzeHeadless $OUT ghidra \
  -import ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/serial_485_wrapper.cpython-39.so -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonDecompile.java $OUT/s485.tables $OUT/decomp extras.serial_485_wrapper -deleteProject
tests/harness/run.sh tests/harness/drive.py serial_485_wrapper stock tests/klipper/serial_485_wrapper_scenarios.py \
  2>$OUT/drive.stock.cpu | grep -vxF "$GCC" > tests/recorded/serial_485_wrapper.drive.txt
```

- **D** (static): `$OUT/decomp/<Class>.<method>.c`, one file per method, every
  function headed by its entry address and the Python lines its error branches report;
  each error branch is annotated `/* py N */`. Citations read `D <function>@<entry> py N`.
  The full output stays outside the repo; short excerpts are quoted here.
- **S** (runtime, wins over D): `serial_485_wrapper.drive.txt`, 103 scenarios from
  `tests/klipper/serial_485_wrapper_scenarios.py` run against the genuine blob. Citations read
  `S <scenario name>`.
- **P** (real stack): `serial_485_wrapper.pty.txt`, `tests/klipper/serial_485_wrapper_pty.py` run on
  the stock module with the stock reactor, threads and C queue over a PTY, a device
  thread answering valid frames: wire frames in order and each request's result. Generated
  with `{ tests/harness/run.sh tests/klipper/serial_485_wrapper_pty.py serial_485_wrapper;
  tests/harness/run.sh tests/klipper/serial_485_wrapper_pty.py serial_485_wrapper shutdown_in_flight; }
  | grep -vxF "$GCC"`; three runs byte-identical. It confirms on the real stack: the frame
  on the wire (`f7 01 03 00 0a 8b`, the valid example of `notes/protocol/msgblock_485.md`),
  5, 2, 1 and 1 sends for the retry cases, queue order, the broadcast match, the
  broadcast-key mismatch (`other_addr_a0`: 5 sends, `None`), and the shutdown hang
  (`shutdown_in_flight`, `notes/issues/serial_485_wrapper.md`). The same output, byte for
  byte, comes from the stock module, our `.py` and our compiled form on the Rust
  `c_helper.so` (`klipper/chelper/build.sh <dir>`, all three closed objects Rust, mounted over
  stock's with `K2_CHELPER=<dir>/c_helper.so tests/harness/run.sh ...`); the stock module's
  stderr log lines on stock's and on the Rust library are the same multiset.
- **V**: the stock code objects' `co_varnames` and `co_firstlineno` (exact local names,
  `def` lines), captured with a one-off probe through `tests/harness/run.sh` that prints
  `fn.__code__.co_varnames` for every method of both classes.
- Leads, never evidence: klipper's open `serialhdl.py` has the same skeleton
  (`SerialReader`); traces of an older firmware.

Stock line numbers come from `AddTraceback`'s `py_line` argument. A statement that
cannot fail (`else:`, `try:`, `break`, a constant assignment, `return`) reports none, so
its stock line is only bounded by its neighbours.

## The tools (proof of method)

- `tools/decompile/CythonDecompile.java`: verified pw/impl addresses equal to the
  `surface.md` entry map for all 26 entries; two runs byte-identical. It names 49 of
  this blob's Cython 0.29 runtime helpers by exact named-callee set, a unique string, or
  exact instruction mnemonics, each rule checked against the helper's decompile
  (`$OUT/decomp/_helpers.txt` lists them; the rules added for box are proved in
  `notes/cython_build.md`). It labels slots (`n_<name>`,
  `k_<text>`, `b_<bytes>`), the module's int/float/tuple constants and cached builtins
  from `module_exec` and its direct callees (`int_460800`, `float_0_01`,
  `builtin_hex`, ...). Two Ghidra settings matter: read-only memory must be respected or
  the PIC literal-pool loads stay unresolved, and constant-pointer inference must be off
  or `c_line` constants print as pointers into `.dynstr`. Generator bodies are found as
  the code pointer the genexpr constructor passes to the generator factory; their
  traceback name is plain `"genexpr"`.
- `tests/harness/drive.py` (format in its header): deterministic - on the committed scenario
  set, two runs with seed 0 and runs with `K2_HASHSEED=1` and `12345` are byte-identical,
  so no stock output in these scenarios depends on hash order. Stubbing module globals
  takes effect inside the blob (S `Serialhdl_485._start_session/default_fd_type` reaches the `threading` stub).
- The `ours` path and the diff gate, proven with a made-up module, laid for the run at `klipper/modules/serial_485_wrapper.py`, holding a `Serialhdl_485`
  with `__init__(self, reactor, warn_prefix='')` and `raw_send` exactly as decoded,
  run on `Serialhdl_485.raw_send/{bytes,empty,list}`:
  - matching body: `diff` against the stock record is empty;
  - one argument changed to `bytes(cmd)`: `diff` shows exactly one line, and only in the
    `list` edge scenario -
    `<     ffi_lib.serial_485_queue_send(<serialqueue>, [1, 2], 2) -> None` /
    `>     ffi_lib.serial_485_queue_send(<serialqueue>, b'\x01\x02', 2) -> None`.
    The bytes and empty scenarios pass, which is why the edges are driven.
- Limits: messages that the Cython runtime itself generates can differ from CPython's
  for the same error (S `Serialhdl_485.__init__/get_ffi_short`: stock
  `ValueError: need more than 1 value to unpack`; CPython 3.9 says
  `not enough values to unpack (expected 2, got 1)`). Exceptions stock raises itself,
  and errors from stock collaborators (`configfile`, `msgproto`, cffi), carry identical
  text. Generator loop-variable names are not in the binary (no genexpr code object
  exists; the method `co_varnames` list only `genexpr`), so `byte` in the module is our
  name.

## Stock build

How Creality built this blob, so our module can be compiled the same way (`CONTRIBUTING.md`);
the facts shared by every blob, and what `language_level=2` means at runtime, are in
`notes/cython_build.md`.

- **Cython 0.29.21**: the blob carries `_cython_0_29_21` (as do the six other stock
  blobs). **Compiler**: `.comment` reads `GCC: (OpenWrt/CodeSourcery GCC 8.3.0 2021.08)
  8.3.0`.
- **`language_level=2`**, two independent proofs. The import helper module init calls
  for every `import` (D `FUN_0000518c`) runs `PyImport_ImportModuleLevelObject(name, ..,
  1)` first and level 0 only on `ImportError`: Cython's implicit-relative `level == -1`
  path, emitted only without `absolute_import`, i.e. at level 2. And all 56 unprefixed
  string literals in the string table carry `is_str=1, is_unicode=0`; level 3 marks them
  unicode.
- **Directives at their 0.29 defaults**, observed on the stock runtime: methods are
  `cython_function_or_method`; every method `__doc__` is `None` (`embedsignature` off);
  the module has `__test__ = {}` (`autotestdict` on); self-only methods are METH_O and
  reject keywords (`always_allow_keywords` off: `Serialhdl_485.disconnect(self=obj)`
  raises `TypeError: disconnect() takes no keyword arguments`); method bodies start with
  no profiling or line-tracing hooks; `split()[-1]` works (`wraparound` on, S
  `Serial_485_Wrapper.__init__/baud_and_name`). `cdivision` and `boundscheck` have no
  C-typed code to act on here.
- **C flags** (*inference*): the stock interpreter's own extension flags (its
  `sysconfig`: CPython 3.9.12 built by Creality's OpenWrt T113 SDK with
  `--without-pymalloc --enable-shared --with-lto`) are `-Os -pipe -fno-caller-saves
  -fno-plt -mfloat-abi=hard -Wformat -Werror=format-security -D_FORTIFY_SOURCE=2 -DNDEBUG
  -fno-inline -fPIC`, linked `-shared -z now -z relro`. The blob agrees on `-fno-inline`:
  `Py_INCREF` and `Py_DECREF` are out-of-line functions with 67 and 59 callers
  (`$OUT/decomp/_helpers.txt`), which an inlining build does not produce.
- **Our compiled form** uses the same Cython version, `language_level=2`, the default
  directives and these flags, with buster's gcc-8 8.3.0 as the documented approximation of
  the OpenWrt/CodeSourcery 8.3.0 toolchain (`klipper/toolchain/cython_build.sh`,
  `notes/cython_build.md`). Against the stock blob it has the same 161 dynamic
  symbols, the same ELF attributes but for the `Tag_CPU_name` spelling (`7-A` for `7VE`),
  and `.text` of 107464 against 107660 bytes with the same instruction mix (`llvm-objdump
  -d`: within a handful per mnemonic, once stock's literal pools, disassembled because the
  blob is stripped, are set aside). Two builds of the same source are byte-identical
  (sha256 `5e0d5b43...1f719833`).

### The compiled form against `klipper/deviations.md`

Running the `.py` directly differs from stock only by the mechanisms in `klipper/deviations.md`
1-7. `tests/klipper/serial_485_wrapper_mechanism.py` drives each mechanism once, with inputs no real
collaborator produces:

```bash
tests/harness/run.sh tests/klipper/serial_485_wrapper_mechanism.py serial_485_wrapper
tests/harness/run.sh tests/harness/ours.py --compiled tests/klipper/serial_485_wrapper_mechanism.py serial_485_wrapper
tests/harness/run.sh tests/harness/ours.py tests/klipper/serial_485_wrapper_mechanism.py serial_485_wrapper
```

| Entry | Stock and compiled | `.py` |
|-------|--------------------|-------|
| 1 runtime error text: `get_ffi()` returns one value in `__init__` | `ValueError: need more than 1 value to unpack` | `ValueError: not enough values to unpack (expected 2, got 1)` |
| 2 traceback frame: `cmd_send_data_with_response(None, b'\x01', 1)` | `klippy/extras/serial_485_wrapper.py:251 in extras.serial_485_wrapper.Serial_485_Wrapper.cmd_send_data_with_response` (compiled: line 224) | `/usr/share/klipper/klippy/extras/serial_485_wrapper.py:224 in cmd_send_data_with_response` |
| 3 log caller fields of `handle_default`'s warning | the probe's function and line, `('log_caller', 38)` | `('handle_default', 179)` |
| 4 module `__builtins__` | `module` | `dict` |
| 5 `except (OSError, IOError, 42)` around a failing `open()` | `OSError` matches; retries until `error: Unable to connect serial_485` | `TypeError: catching classes that do not inherit from BaseException is not allowed` |
| 6 `import os` next to an empty `extras/os.py` | `extras.os` | `os` |
| 7 `disconnect(self=obj)` | `TypeError: disconnect() takes no keyword arguments` | returns `None` |

The compiled output equals stock's but for the line in entry 2: 224 for stock's 251, the
`py_line` map's pair. The compiled form names stock's file and qualified frame with our
line numbers, so `klipper/deviations.md` 2 stands for it too. `tests/klipper/serial_485_wrapper_gates.sh
compiled` passes the surface gate including the `__builtins__` line and the differential
with no runtime-error allowance.

In a whole boot (`tests/emulator/`, batch mode, `gcode/empty.gcode`), compared with
`tests/emulator/diff.py --mask-caller` against the stock baseline:

```bash
tests/emulator/run.sh <stock_out> tests/emulator/gcode/empty.gcode
tests/emulator/run.sh <py_out> tests/emulator/gcode/empty.gcode klipper/modules/serial_485_wrapper.py
tests/emulator/run.sh <compiled_out> tests/emulator/gcode/empty.gcode ~/.cache/k2-open/cython/serial_485_wrapper.cpython-39.so
```

- `.py`: passes with 0 caller-only and 0 moved lines. `tests/emulator/launch.py` gives the module's
  own three boot log calls (`self.name`, `Starting serial connect`, `nice process failed`) the
  callers that stock logs: `serial_485:load_config_prefix:3`, `klippy:_connect:199` and
  `threading:run:910`.
- compiled: passes with 0 caller-only and 0 moved lines, and also without
  `--mask-caller`: its boot equals stock's but for `swaps.txt`.

## Module level (D `_module.c` `module_exec`, V)

Logic: `klipper/modules/serial_485_wrapper.py` lines 8-23, 25, 181.

Evidence: `FUN_0000518c(n_logging)` ... `n_os` report py 1, `n_serial` ... `n_chelper`
py 2; `PyDict_SetItem(..., n_error, ...)` py 4; `PyDict_SetItem(pvVar2, k__addr, int_0)`
py 8 and the `DefaultMessages_485` store py 7; `TIMEOUT_MAX` py 10, `HEAD_POS`..`DATA_POS`
py 11-16 in order. Which imports share a line, and lines 3, 5-6, 9, are inferred from the
reported lines (a one-line `class error(Exception): pass` is equally consistent).

## Serialhdl_485

### `__init__(self, reactor, warn_prefix='')` - pw `0x15118`, impl `0x1451c`, lines 18-37

Logic: `klipper/modules/serial_485_wrapper.py` lines 26-40.

- D `Serialhdl_485___init__@0001451c`: `PyDict_SetItem(pvVar2,n_warn_prefix,param_3)` then
  `PyObject_Call(a0 /* MessageParser */,<empty tuple>,pvVar2)` py 23 (keyword call);
  `IternextUnpackEndCheck` / `RaiseNeedMoreValuesError` py 25 (tuple unpack);
  `GetAttrStr(param_2,n_mutex)` py 37 - `param_2` is the `reactor` argument, not
  `self.reactor`. Lines 21, 24, 28, 31, 33 report nothing (blank or comment).
- S `Serialhdl_485.__init__/stubbed_globals`, `/default_prefix` (`get_ffi` returning a
  list unpacks too), `/get_ffi_short`; `init.txt` for construction with the real
  collaborators.
- Edges: short `get_ffi` result raises `ValueError` before any attribute after line 23 is
  set. **Confidence: high.**
- Budget: once, at config load.

### `register_response(self, callback, notifications_addr, notifications_cmd)` - pw `0x10ab8`, impl `0x105cc`, lines 183-188

Logic: `klipper/modules/serial_485_wrapper.py` lines 171-177.

- D `@000105cc`: `LookupSpecial(..,n___exit__)`, `__enter__` py 184; `if (param_2 ==
  &_Py_NoneStruct)` -> `PyObject_DelItem(handlers, (addr, cmd))` py 186, else
  `PyObject_SetItem(handlers, (addr, cmd), callback)` py 188.
- S `/set`, `/delete`, `/delete_missing` (`KeyError` propagates after `lock.__exit__`
  sees it), `/real_lock`.
- No caller in the stock tree (surface sweep: no consumer names `register_response` on
  this object; `Serial_485_Wrapper.register_response` forwards here and has no caller
  either), so `handlers` stays `{}` in practice - *inference* from the sweep.
  **Confidence: high.**

### `handle_default(self, params)` - pw `0xc084`, impl `0xbd10`, lines 190-191

Logic: `klipper/modules/serial_485_wrapper.py` lines 178-179.

- S `Serialhdl_485.handle_default/params`; every `_bg_thread` scenario without a handler.
- Budget: runs on the background thread for every awaited response frame while
  `handlers` is empty, i.e. always in stock (above). Lead: the old-firmware logs carry
  hundreds of `Serial_485: got {...}` WARNING lines per session. **Confidence: high.**

### `raw_send(self, cmd)` - pw `0xbb60`, impl `0xb81c`, lines 142-143

Logic: `klipper/modules/serial_485_wrapper.py` lines 133-134.

- D `@0000b81c`: `GetAttrStr(param_1,n_ffi_lib)`, `n_serial_485_queue_send`,
  `n_serialqueue`, `PyObject_Size(param_2)`, all py 143.
- S `/bytes`, `/empty` (length 0 passed through), `/list` (no conversion of `cmd`).
- FFI boundary: `cmd` and `len(cmd)` exactly as given. Budget: only from
  `cmd_485_send_data` (G-code). **Confidence: high.**

### `raw_send_wait_ack(self, cmd, notifications, timeout)` - pw `0x11b5c`, impl `0x10fd4`, lines 145-155

Logic: `klipper/modules/serial_485_wrapper.py` lines 135-145.

- D `@00010fd4`: `PyNumber_Add(<monotonic()>, param_4)` py 149;
  `ExceptionMatches(..,PyExc_Exception)` then `GetException` py 153; `logging.warning` with
  one argument py 154. V: locals `completion, params, err`.
- S `/completed` (returns the wait result; the entry stays for the background thread to
  pop), `/timeout` (pops, returns `None`), `/timeout_key_gone` (`KeyError` logged as
  `logging.WARNING: KeyError: 'k'`), `/wait_raises` (propagates, entry left behind).
- Budget: blocks the calling greenlet up to `timeout` s. **Confidence: high.**

### `stats(self, eventtime)` - pw `0x124ac`, impl `0x11df0`, lines 134-139

Logic: `klipper/modules/serial_485_wrapper.py` lines 127-132.

- D `@00011df0`: `CallOneArg(&PyUnicode_Type, <decode()>)` py 139 (`str(...)`).
- S `/no_queue`, `/queue` (`get_stats(sq, stats_buf, 4096)`), `/text`.
- No caller found: `Serialhdl_485` is not a printer object and the wrapper has no
  `stats` (*inference*). **Confidence: high.**

### `disconnect(self)` - pw `0x13924` (METH_O, one function), lines 115-132

Logic: `klipper/modules/serial_485_wrapper.py` lines 110-126.

- D `@00013924`: line 120 sets `background_thread` then `serialqueue`; line 127 reads
  `GetAttrStr(param_2,n_send_notifications)` then `n_items` - the dict cleared on line
  126, so lines 127-129 never run. V: locals `pn, key, pn_list`.
- S `/all_set` (exit, join, close, `complete(None)` on each `send_notifications` value,
  `pending_notifications` cleared without completing its entries), `/nothing_set`,
  `/no_thread`.
- Issue recorded (dead loop; waiters in `pending_notifications` are never completed).
  **Confidence: high.**

### `_start_session(self, serial_dev, serial_fd_type=b'u')` - pw `0x142f8`, impl `0x1392c`, lines 84-90

Logic: `klipper/modules/serial_485_wrapper.py` lines 81-89.

- D `@0001392c`: `n_gc` py 86, `n_serial_485_queue_alloc` / `n_fileno` py 87,
  `n_serial_485_queue_free` py 88, `PyDict_SetItem(..,n_target,..)` py 89, `return
  &_Py_TrueStruct`. Settles the surface inference: `serial_485_queue_free` is the `gc`
  destructor, never called directly.
- S `/default_fd_type` (`alloc(7, b'u')`), `/fd_type_4`, `/fileno_raises` (`serial_dev`
  already stored when it raises). **Confidence: high.**

### `connect_uart(self, serialport, baud, rts=True)` - pw `0x19a04`, impl `0x18400`, lines 93-112

Logic: `klipper/modules/serial_485_wrapper.py` lines 90-109.

- D `@00018400`: `PyUnicode_Format(k__s_Starting_serial_connect, <warn_prefix>)` py 95
  (pre-formatted, not logging args); `PyFloat_AddObjC(<start_time>,float_50_0,50.0)` and
  `PyObject_RichCompare(..,4)` (`>`) py 98; `serial.Serial` kwargs `baudrate`, `timeout`
  (`int_0`), `exclusive` (`True`) py 101 (the call continues on 102); exception match
  order `builtin_OSError`, `builtin_IOError`, `serial.SerialException` py 106;
  `n__start_session` with `b_4` py 111. No `stk500v2_leave` (klipper has one here).
- S `/first_try`, `/rts_false`, `/open_fails_then_ok`, `/serial_exception`,
  `/other_exception` (not caught, propagates), `/deadline_exceeded` (stock `error`
  raised), `/deadline_boundary` (exactly 50 s later still tries), `/session_false_then_true`,
  `/prefixed` (`Serial_485:  Starting serial connect`, two spaces). That scenario first
  ran with a `serial` stub lacking `SerialException`, an input pyserial cannot produce;
  stock matched `OSError` first and never looked at it, while CPython rejects a non-class
  entry in an `except` tuple (`klipper/deviations.md` 5). It now uses
  `SerialException=ValueError` like its siblings; the stock record is byte-identical
  either way.
- Budget: once per `klippy:connect`; retries every 5 s, gives up after more than 50 s.
  **Confidence: high.**

### `_bg_thread(self)` - pw `0x182b0` (METH_O, one function), lines 39-80

Logic: `klipper/modules/serial_485_wrapper.py` lines 41-80.

- D `@000182b0`: no `ExceptionMatches` before the handlers at 44 and 73 (bare
  `except:`), `ExceptionMatches(..,PyExc_Exception)` at 62 and 79;
  `FUN_000156ec(<msg[CMD_POS]>,int_160)` (`== 0xa0`) py 55; `CallOneArg(&PyUnicode_Type,..)`
  (`str`) py 58/59; `PyTuple_New(2)` of the two keys py 61; `ContainsIn(<key>,
  send_notifications)` py 65, false branch back to the pull; the slice of `msg` up to
  `count` py 67, outside every `try`; `n_get` with `n_handle_default` py 71, the call py 72
  inside the `with` (its error goes through `__exit__`). V: locals `response, val, count,
  notifications_addr, notifications_cmd, notifications, hdl, err, params, completion`.
- *Inference* on form only: `if count > 0:` versus `if count <= 0: continue` and
  `while 1` versus `while True` compile alike.
- S `/awaited_frame`, `/handler_registered`, `/handler_raises`, `/prefixed`,
  `/two_frames`, `/not_awaited` (frame dropped, no handler call), `/broadcast_a0`
  (`#cmd_160`, any address), `/empty_then_stop`, `/nice_fails`, `/key_build_error`
  (warning, back to the pull), `/short_frame` (reads stale zeros past `count`, key not
  awaited), `/parse_raises` (the exception ends the thread), `/handler_pops_notification`
  (`KeyError` logged, no `async_complete`), `/real_msgparser` (stock `MessageParser` reads
  the LEN byte as a msgid: `{'#msgid': 3, '#msg': <whole frame>, '#name': '#unknown'}`),
  `/real_msgparser_len80` and `/real_msgparser_lenff` (msgid 128 and 255, `#unknown`),
  `/real_msgparser_len0` (`{'#name': '#addr'}`, no `'#msg'`), `/real_msgparser_len1`
  (msgproto `Extra data at end of message` raised - the thread ends). LEN 0 and 1 cannot
  arrive (answered).
- Handlers only ever see frames whose key is awaited; unsolicited frames are dropped.
- Budget: one OS thread at `nice -20` (when permitted); per received frame: parse,
  `self.lock`, the handler (in practice `handle_default`, a WARNING log line), then
  `async_complete`. `serial_485_queue_pull` blocks in C. *Inference*: cffi releases the
  GIL around that call (cffi's documented default, not checked here). The queue holds one
  received frame and a second one overwrites it (`serial_485_queue.decode.md`,
  `handle_message`), so each frame must be pulled before the next arrives.
  **Confidence: high.**

### `get_response(self, cmd, timeout, notifications_addr, notifications_cmd, retries_en=True)` - pw `0x1bda8`, impl `0x1a548`, lines 157-180

Logic: `klipper/modules/serial_485_wrapper.py` lines 146-170.

- D `@0001a548`: `PyUnicode_Join(k__ /* ' ' */, <genexpr>)` py 158 and the genexpr
  body `@00010d48` (`CallOneArg(builtin_hex, <item>)`); `PyObject_RichCompare(timeout,
  TIMEOUT_MAX, 5)` (`>=`) -> `int_1` else `int_5` py 160; `PyInt_SubtractObjC(retries,
  int_1, 1)` (in-place) reported as py 164; `RichCompare(timeout, TIMEOUT_MAX, 0)` (`<`),
  `int_1` otherwise py 167; `params != None` then `RichCompare(retries, int_0, 1)` (`<=`)
  py 169; `GetItem(pending_notifications, addr+cmd)` then `PopIndex(.., int_0)` py 172;
  the warning formats `cmd` itself (closure field), not `cmd_str`, py 180. The layout of
  lines 160-164 (the constant assignments and the loop head report no line) and 169-171
  is *inference*; the call and compare sequence is not.
- S `/first_try` (`retries = 4`), `/second_try`, `/retries_exhausted` (5 sends,
  `retries = 4..0`, the last completes the waiter with `None`), `/no_retries` (one send),
  `/timeout_max` (3600: one send, wait 1 s), `/timeout_over_max`, `/empty_cmd`,
  `/no_pending` (`KeyError` after a good response), `/pending_empty_list` (`IndexError`),
  `/async_complete_raises` (warning, still returns `params`).
- Budget: per queued request, from the `send_queue_process` timer: up to 5 attempts of
  `timeout` s each, or one attempt of 1 s when `timeout >= 3600`. **Confidence: high.**

## Serial_485_Wrapper

### `__init__(self, config)` - pw `0x1041c`, impl `0xe460`, lines 194-219

Logic: `klipper/modules/serial_485_wrapper.py` lines 182-201.

- D `@0000e460`: `n_split` then `GetItemInt_Fast(<list>, -1)` (index `-1`) py 196 - settles the
  surface inference; `PyUnicode_Format(k_serial_485__self_name___s, ..)` py 197;
  `GetAttrStr(param_1,n_printer)` at 198 and 214 (`self.gcode = self.printer.lookup_object('gcode')`)
  but the `get_printer()` result (local `printer`, V) at 199 and 207-213;
  `PyObject_Call(getint, tuple_00032cd8 /* ('baud', 460800) */,
  {minval: int_2400})` py 200. Lines 204-206, 208-210, 218 report nothing. The order of the
  chained assignment at 195 is unobservable (*inference* on form).
- S `/default` (same sequence as `init.txt`), `/baud_and_name` (`serial_485 bus2` ->
  `name == 'bus2'`), `/missing_serial` (stock `key335` error), `/baud_below_min`
  (`key252`). **Confidence: high.**

### `handle_callback(self, params)` - pw `0xa80c`, impl `0xa5b0`, lines 224-225

Logic: `klipper/modules/serial_485_wrapper.py` lines 202-203.

- S `/params`. No caller found (*inference*: nothing registers it). **Confidence: high.**

### `_connect`, `_disconnect`, `_firmware_restart` (METH_O, one function each) - `0xc53c` 227-228, `0xe458` 230-231, `0xde84` 238-239

Logic: `klipper/modules/serial_485_wrapper.py` lines 204-207, 213-214.

- S `_connect/stubbed_serial` (`connect_uart('/dev/ttyS5', 460800)`, `rts` default),
  `_disconnect/stubbed_serial`, `_firmware_restart/stubbed_serial`.
- Budget: once per klippy event. **Confidence: high.**

### `_shutdown(self)` - `0xe2f8` (METH_O, one function), lines 233-236

Logic: `klipper/modules/serial_485_wrapper.py` lines 208-212.

- D `@0000e2f8`: iterates `self.send_list` itself (no copy). S `/empty`, `/three_items`
  (`[a, b, c]` -> `[b]`), `/four_items` (-> `[b, d]`). Issue recorded.
  **Confidence: high.**

### `register_response(self, cb, notifications_addr, notifications_cmd)` - pw `0xc7fc`, impl `0xc544`, lines 241-242

Logic: `klipper/modules/serial_485_wrapper.py` lines 215-217.

- S `/forward`, `/real`. No caller (surface sweep). **Confidence: high.**

### `cmd_485_send_data(self, gcmd)` - pw `0xdba0`, impl `0xd5e8`, lines 244-247

Logic: `klipper/modules/serial_485_wrapper.py` lines 218-221.

- D `@0000d5e8`: `CallOneArg(<get>, n_STR)` py 246 (no default); `n_encode` called with no
  argument py 247.
- S `/str` (`STR=AB01` sends `b'AB01'`, the text, not hex-decoded), `/unicode` (UTF-8),
  `/missing_str` (`AttributeError` on `None.encode`).
- Budget: per `SERIAL_SEND_STR` G-code; fire and forget, no response wait.
  **Confidence: high.**

### `cmd_send_data_with_response(self, data, timeout, retries_en=True)` - pw `0x1d714`, impl `0x1c134`, lines 249-274

Logic: `klipper/modules/serial_485_wrapper.py` lines 222-247.

- D `@0001c134`: `PyInt_SubtractObjC(ADDR_POS, int_1, 0)` / `GetItem(data, ..)` py 250,
  same with `CMD_POS` py 251; `RichCompare(addr, int_252, 5)` (`>=`), `RichCompare(addr,
  int_254, 1)` (`<=`), `FUN_000156ec(cmd, int_160)` (`==`), `a0_00 = k_` py 254;
  `LookupSpecial(<_serial.mutex>, n___exit__)` py 262; `ContainsIn(..)` py 263;
  `PyList_New(1)` py 266; `completion.wait` with no argument py 268; the timeout branch
  returns the closure field `params` (`None`); the genexpr body `@0000d2f0` itself does
  `GetItem(<params>, k__msg)` and `builtin_hex` py 272; line 273 passes the format and
  `params_data` as a 2-tuple (logging args, not `%`); `GetItem(params, k__msg)` py 274.
  V: locals `addr, cmd, notifications_addr, notifications_cmd, notifications,
  completion, params, params_data`. The condition at 254 may be written as a chained
  comparison; the comparison sequence is the same (*inference* on form).
- S `/response`, `/full_round_trip` (wait drives a `send_queue_process` tick: the whole
  stock chain in one record), `/no_retries`, `/timeout` (returns `None`),
  `/pending_exists` (appends), `/broadcast_fe_a0` and `/addr_fc_a0` (`''` + `#cmd_160`),
  `/addr_fb_a0`, `/addr_ff_a0`, `/addr_fe_other_cmd` (normal keys), `/list_data`,
  `/short_data` (`IndexError` before anything is queued), `/no_msg_key` (`KeyError:
  '#msg'` after queueing).
- `data` is the frame without its head byte and CRC: the queue writes `0xF7`, the message,
  then the CRC (`serial_485_queue.decode.md`, `command_event`), so index `ADDR_POS - 1` is
  the address and `CMD_POS - 1` the func byte.
- Budget: per consumer request (`box_wrapper`, `filament_rack_wrapper`,
  `auto_addr_wrapper.py:468`, `belt_mdl.py:592`); blocks the calling greenlet with no
  timeout of its own until `get_response` completes it. **Confidence: high.**

### `add_send_data(self, *args)` - pw `0xd038`, impl `0xcf8c`, lines 276-277

Logic: `klipper/modules/serial_485_wrapper.py` lines 248-249.

- V: `co_flags 0x47` (`*args`). S `/four`, `/none` (appends `()`). **Confidence: high.**

### `send_queue_process(self, eventtime)` - pw `0x1a170`, impl `0x19ca0`, lines 279-285

Logic: `klipper/modules/serial_485_wrapper.py` lines 250-256.

- D `@00019ca0`: `PySequence_List(..)` py 281 (`list(...)`, no `copy` slot exists);
  `PySequence_Tuple` when an entry is not a tuple, then `PyObject_Call(get_response,
  <tuple>)` py 283; `PyFloat_AddObjC(..,float_0_01,0.01)` py 285, reached on both paths.
- S `/empty`, `/one`, `/two` (both entries served in one tick), `/list_args`,
  `/get_response_raises` (propagates; the entry stays queued).
- Budget: reactor timer registered at `NOW`, period 10 ms after each run; one run serves
  every queued request in turn, each blocking up to its `get_response` budget. A raise
  here stops the timer for good: stock `reactor.py:163-172` catches the exception, logs
  `[reactor timer traceback]: <e>`, and leaves `waketime = NEVER` (open stock code). Issue
  recorded. **Confidence: high.**

### `remove_send_data(self, args)` - pw `0x1553c`, impl `0x15364`, lines 287-289

Logic: `klipper/modules/serial_485_wrapper.py` lines 257-259.

- S `/present` (first match only), `/absent`. **Confidence: high.**

### `is_exist_in_send_list(self, data, timeout)` - pw `0x1ddb8`, impl `0x1d9b4`, lines 291-295

Logic: `klipper/modules/serial_485_wrapper.py` lines 260-265.

- D `@0001d9b4`: `PyTuple_New(4)` py 294, `ContainsIn(args, send_list)` py 295.
- S `/present` (true only for a 4-tuple), `/five_tuple_only` (false - the shape stock
  actually queues), `/absent`, `/broadcast` (no `''` special case). No caller in the stock
  tree. Issue recorded. **Confidence: high.**

### Generators

- `Serialhdl_485.get_response.genexpr` - constructor `0xafc4`, body `0x10d48`, line 158:
  `hex(byte) for byte in cmd`.
- `Serial_485_Wrapper.cmd_send_data_with_response.genexpr` - constructor `0xb0ac`, body
  `0xd2f0`, line 272: `hex(byte) for byte in params['#msg']`; the subscript is evaluated inside
  the generator body (D `@0000d2f0`: `GetItem(<params>, k__msg)`), so a missing `'#msg'`
  raises from the first `next()`.

## What the surface left open, answered

- `messages_by_id[0]` after `'#addr'` reuses msgid `0` holds the `'#addr'` format: S
  `_bg_thread/real_msgparser_len0` parses to `{'#name': '#addr'}`.
- FFI argument expressions: every call site is above (`raw_send`, `raw_send_wait_ack`,
  `stats`, `disconnect`, `_start_session`, `_bg_thread`).
- `name` is `config.get_name().split()[-1]` (D `Serial_485_Wrapper___init__` py 196).

## Concurrency and budget summary

| Path | Runs on | Rate | Deadline / blocking |
|------|---------|------|---------------------|
| `send_queue_process` | reactor timer (main greenlet) | every 10 ms after the last run | serves the whole queue; each request up to 5 x `timeout`, or 1 s when `timeout >= 3600` |
| `get_response` / `raw_send_wait_ack` | the timer, via `completion.wait` | per queued request / per attempt | `timeout` s per attempt |
| `cmd_send_data_with_response` | consumer greenlet | per consumer request | none of its own |
| `_bg_thread` | own OS thread, `nice -20` | per received frame | blocks in `serial_485_queue_pull`; must pull each frame before the next arrives (one-frame queue slot) |
| `connect_uart` | `klippy:connect` | once | 5 s retry, gives up after 50 s |
| `cmd_485_send_data` | G-code | per `SERIAL_SEND_STR` | none |

Locks: `self.lock` (`threading.Lock`) around handler dispatch on the background thread and
in `register_response`; `self.mutex` (`reactor.mutex()`, greenlet level) around
`pending_notifications` in `get_response` and `cmd_send_data_with_response`.
`send_notifications` is written by the main greenlet (`raw_send_wait_ack`) and popped by the
background thread under no common lock (*inference*: relies on single dict operations being
atomic under the GIL; a lost race is the `KeyError` warning path, S
`_bg_thread/handler_pops_notification` and `raw_send_wait_ack/timeout_key_gone`).
Absolute timing on the T113 is a live item. CPU time per scenario for the ratio:
the `cpu` lines on stderr (`$OUT/drive.stock.cpu`).

Measured with `tests/klipper/serial_485_wrapper_gates.sh py|compiled --perf`: process CPU time under
qemu-user on the x86 host, median of ten interleaved runs per scenario, so only the ratio
means anything. Our `.py` run directly costs 0.89 x stock's CPU over the 103 drive scenarios
(median 0.88, worst 1.33) and 0.86 x on the real reactor, threads and C queue (PTY `burst`, 20
answered requests: 4.90 ms against 5.67 ms per request). The compiled form costs 1.07 x
(median 1.03, worst 1.40) and 1.09 x (6.19 ms against 5.70 ms). Three measurements of the
same compiled/stock pair on this shared host read 1.20 (minimum of three runs), 1.07 and 1.01
(ten more drive rounds), so it cannot resolve a few percent; the compiled code matches
stock's in size and instruction mix (Stock build). Pure Python is no slower than stock's
`-Os -fno-inline` Cython, so both forms meet every budget stock meets. In the drive runs the
recording harness dominates the time, so those figures bound the module's own cost from
above.

## Callee table

`tools/decompile/cython_method_diff.py` names the helpers Ghidra leaves unnamed (`FUN_<address>`)
from `CALLEES[S485]`: one row per helper, with its name, stock's address and ours. The rows hold
for the static gate's decompiles only: stock's `.so`, and ours as the `arm-none-eabi-strip
--strip-all` copy of our build (sha256 `5e0d5b43`, "Stock build"). The table carries each side's
layout, a digest of the decompile's function addresses (`0b6b1029d6f1f53c` stock,
`21b60b58a8323928` ours). On any other decompile the tool stops with exit 2 and prints both
layouts. The table is built again as `filament_rack_wrapper.decode.md`, "Callee table", describes.

The rows that the best match does not settle alone, or that replace a judged difference:
- stock `0x3cf8`, ours `0x390c` `Pyx_InitCachedConstants`.
  - No match: the best is `RaiseTooManyValuesError`, 0.667.
  - Its first 1200 bytes call `PyCode_New` 7 times and `PyTuple_Pack` 13 times.
  - The alignment pairs it with ours.
- `0x55e0`, `0x5224` `Pyx_InitGlobals`.
  - The best is `pymod_exec`, 0.852, against `InitGlobals`, 0.811.
  - It calls stock's `InitStrings` (`0x5530`) once, `PyLong_FromLong` 13 times and
    `PyFloat_FromDouble` 3 times.
- `0x5268`, `0x4eac` `Pyx_Py3MetaclassPrepare`, ratio 0.962.
  - Its PLT calls include `PyDict_New`, two `PyObject_SetItem` and `PyObject_Call`.
  - Without the table the alignment paired it twice with our `CalculateMetaclass` `0x47dc`.
- `0x4b98`, `0x47dc` `Pyx_CalculateMetaclass`, ratio 0.988: `PyType_IsSubtype` and
  `PyErr_SetString`.
- `0xaec0`, `0xaa34` `Pyx_RaiseUnboundLocalError`. The ratios tie at 0.889.
  - Both are `PyErr_Format(*PyExc_UnboundLocalError, "local variable '%s' referenced before
    assignment", "completion")`: GOT `+0x264` is `PyExc_UnboundLocalError` on both sides.
  - The two strings are at stock `0x1f701` and `0x1f6f6`, ours `0x1f23d` and `0x1f232`.
- `0xce34`, `0xc8d4` `Pyx__PyObject_PopNewIndex`. The ratios tie at 0.900 with
  `GetItemInt_Generic`.
  - The same 10 instructions as a multiset, right before `Pyx__PyList_PopIndex` on both sides.
  - The aligned pair.
- `0x156ec`, `0x15230` `PyInt_EqObjC`.
  - The best is `_bg_thread`, 0.905, whose window runs into the next function, against
    `EqObjC`, 0.893.
  - With operands, they differ only in where three `str r3, [sp, #4]` stores sit, in the
    literal-pool offsets, in the branch and helper targets, and in one `nop` of alignment padding
    after ours' tail branch. The one PLT call is `PyObject_RichCompare`.
- `0x8d50`, `0x88c8`; `0x8dd0`, `0x8948`; `0x8e50`, `0x89c8`; `0x8ed0`, `0x8a48`: the scope-struct
  `tp_new`s. The same code, the ratios tie.
  - By site: `cmd_send_data_with_response`, its genexpr, `get_response`, its genexpr.
- `0xcf04` `PyObject_Append`, stock only. Ghidra names our `0xc9a4` `PyObject_Append` at the same
  sites (stock `bl 0xcf04` at `0xcfb8` and `0x1c854`, ours `bl 0xc9a4` at `0xca58` and `0x1c3b8`).
  - objdump: the same instructions but one swapped pair and one load displacement (`[r3,#968]` at
    `0xcf64` against `[r3,#984]` at `0xca04`).
- `0x8648` `Pyx_PyBool_FromLong`, ours only: stock inlines the bool of `in`.

In the other 15 rows the best match and the aligned pair agree.

## `py_line` map

Reported stock statement lines (from `AddTraceback`, all functions of each method) and
the line of `klipper/modules/serial_485_wrapper.py` holding the same statement:

| Method | `def` stock -> ours | Statement lines, stock -> ours |
|--------|------|------|
| module | - | 1->8, 2->9, 4->11, 7->14, 8->15, 10->17, 11->18, 12->19, 13->20, 14->21, 15->22, 16->23, 17->25, 193->181 |
| `Serialhdl_485.__init__` | 18 -> 26 | 19->27, 20->28, 22->29, 23->30, 25->31, 26->32, 27->33, 29->34, 30->35, 32->36, 34->37, 35->38, 36->39, 37->40 |
| `_bg_thread` | 39 -> 41 | 40->42, 42->44, 43->45, 44->46, 45->47, 48->49, 49->50, 50->51, 52->53, 55->55, 58->58, 59->60, 60->61, 61->62, 62->63, 63->64, 65->66, 67->67, 70->69, 71->70, 72->71, 73->72, 74->73, 75->74, 77->76, 78->78, 79->79, 80->80 |
| `_start_session` | 84 -> 81 | 85->82, 86->83, 87->84, 88->86, 89->87, 90->88 |
| `connect_uart` | 93 -> 90 | 95->91, 96->92, 98->94, 99->95, 101->97, 103->99, 104->100, 105->101, 106->102, 107->103, 108->104, 109->105, 111->107, 112->108 |
| `disconnect` | 115 -> 110 | 116->111, 117->112, 118->113, 119->114, 120->115, 121->116, 122->117, 123->118, 124->119, 125->120, 126->121, 127->123, 128->124, 129->125, 132->126 |
| `stats` | 134 -> 127 | 135->128, 137->130, 138->131, 139->132 |
| `raw_send` | 142 -> 133 | 143->134 |
| `raw_send_wait_ack` | 145 -> 135 | 146->136, 147->137, 148->138, 149->139, 152->142, 153->143, 154->144 |
| `get_response` (genexpr at 158) | 157 -> 146 | 158->148, 159->149, 160->150, 164->154, 166->155, 167->156, 168->159, 169->160, 171->161, 172->162, 175->165, 176->166, 177->167, 180->169 |
| `register_response` | 183 -> 171 | 184->173, 186->175, 188->177 |
| `handle_default` | 190 -> 178 | 191->179 |
| `Serial_485_Wrapper.__init__` | 194 -> 182 | 195->183, 196->184, 197->185, 198->186, 199->187, 200->188, 201->189, 202->190, 203->191, 207->192, 211->193, 212->194, 213->195, 214->197, 215->198, 216->199, 217->200, 219->201 |
| `handle_callback` | 224 -> 202 | 225->203 |
| `_connect` | 227 -> 204 | 228->205 |
| `_disconnect` | 230 -> 206 | 231->207 |
| `_shutdown` | 233 -> 208 | 234->210, 235->211, 236->212 |
| `_firmware_restart` | 238 -> 213 | 239->214 |
| `register_response` | 241 -> 215 | 242->216 |
| `cmd_485_send_data` | 244 -> 218 | 245->219, 246->220, 247->221 |
| `cmd_send_data_with_response` (genexpr at 272) | 249 -> 222 | 250->223, 251->224, 254->225, 257->228, 258->229, 260->230, 261->231, 262->232, 263->233, 264->234, 266->237, 267->238, 268->240, 270->242, 272->244, 273->245, 274->247 |
| `add_send_data` | 276 -> 248 | 277->249 |
| `send_queue_process` | 279 -> 250 | 280->251, 281->252, 283->254, 284->255, 285->256 |
| `remove_send_data` | 287 -> 257 | 288->258, 289->259 |
| `is_exist_in_send_list` | 291 -> 260 | 292->261, 293->262, 294->264, 295->265 |

`def` lines equal `co_firstlineno` (V). Stock tracebacks in `klippy.log` name
`klippy/extras/serial_485_wrapper.py` and these numbers.

## Confidence summary

| Entry | Grade | Basis |
|-------|-------|-------|
| `Serialhdl_485.__init__` | high | D + S + `init.txt` |
| `_bg_thread` | high | D + 18 scenarios; frame layout from the C library |
| `_start_session` | high | D + S |
| `connect_uart` | high | D + S, every branch driven |
| `disconnect` | high | D + S |
| `stats` | high | D + S |
| `raw_send` | high | D + S |
| `raw_send_wait_ack` | high | D + S |
| `get_response` + genexpr | high | D + S, every branch driven |
| `register_response` | high | D + S |
| `handle_default` | high | D + S |
| `Serial_485_Wrapper.__init__` | high | D + S + `init.txt` |
| `handle_callback` | high | D + S |
| `_connect`, `_disconnect`, `_firmware_restart` | high | D + S |
| `_shutdown` | high | D + S |
| `register_response` (wrapper) | high | D + S |
| `cmd_485_send_data` | high | D + S |
| `cmd_send_data_with_response` + genexpr | high | D + S, every branch driven |
| `add_send_data`, `send_queue_process`, `remove_send_data`, `is_exist_in_send_list` | high | D + S |

Not driven, and not needed: failures of attribute lookups and of the C-API calls that
cannot fail on these types (allocation failures), and `__exit__` returning true (no lock
or mutex in klippy does).

## Needs live confirmation

Answered from the notes on the C library (numbering kept):

1. Frame layout in `response.msg`: the whole checked frame `F7 addr len state func data..
   crc`, with `response.len` = len + 3. `input_event` hands `msgblock_485_check`'s frame
   length to `handle_message`, which stores the frame from the buffer start, and
   `serial_485_queue_pull` copies those bytes and that length
   (`serial_485_queue.decode.md`, API and background thread; frame table in
   `notes/protocol/msgblock_485.md`). So `msg[ADDR_POS]` is the address and `msg[CMD_POS]`
   the func byte.
2. LEN 0 and 1 cannot reach Python: the check rejects a LEN below 3
   (`notes/protocol/msgblock_485.md`, receive check rule 4). Stock's `MessageParser.parse`
   takes the LEN byte as a one-byte msgid (`msgproto.py:284-291`; not a VLQ), and
   `messages_by_id` holds only 0 and 1, so every frame that can arrive parses as
   `#unknown` with the whole frame in `'#msg'`, and `UnknownFormat.parse` cannot raise
   (`msgproto.py:219-223`; S `_bg_thread/real_msgparser`, `/real_msgparser_len80`,
   `/real_msgparser_lenff`). The thread-ending and missing-`'#msg'` paths are therefore
   unreachable with stock's C library.
6. `serial_fd_type`: `serial_485_queue_alloc` only tests `serial_fd_type == 'f'`
   (write-only), so `b'4'` and `b'u'` behave alike (`serial_485_queue.decode.md`, API,
   262-302).

Still live:

3. `os.nice(-20)` on the printer: the `Serial_485: current nice = N` or `nice process
   failed` line in `klippy.log`.
4. Absolute timing on the T113: the 10 ms timer, response latency against the
   consumers' `timeout`s, and CPU per frame (the per-frame WARNING log line).
5. Broadcast replies: which address and command a device answers a `0xa0` broadcast with,
   and whether it matches the sender's `#cmd_160` key (the sender keys `''` only for
   addresses `0xfc..0xfe`; the receiver for any address).
7. That `serial.Serial(..., exclusive=True)` with `rts=True` opens the real port.

## Resolved questions

1. Messages the Cython runtime generates itself compare by type only
   (`klipper/deviations.md` 1); traceback frames and log caller fields differ by mechanism
   (2, 3); the module `__builtins__` too (4). The compiled form shows none of them but our
   line numbers in 2 (Stock build).
2. The genexpr loop-variable names are not in the binary; ours is a placeholder
   (`byte`).
3. Items 1, 2 and 6, on the C library: answered above.
4. Source-form choices that compile alike (`while 1` vs `while True`, `if count > 0:` vs
   an early `continue`, chained comparison vs `and`, the chained assignment order at line
   195) take the decoded form.
