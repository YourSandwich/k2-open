# Stock klippy core: changes that alter closed-module behaviour

You need this page when a module of Creality's behaves otherwise than in the original Klipper. What an owner notices of the
changed files is on [Klipper's open files](../docs/klippy_files.md).

Stock `1.1.7.0` `klippy/` (`~/k2-firmware/1.1.7.0/rootfs/usr/share/klipper/klippy/`) against upstream Klipper `v0.11.0`
(`e02b725`) and `v0.12.0` (`0d67d9c`), fetched from `Klipper3d/klipper` for comparison.
Creality's base version is not recorded in the tree. Only differences that change how a
closed module behaves are listed; the other notes cite an entry here instead of repeating it.

## 1. `GCodeCommand.get` returns `None` on parse and range errors

- **Stock** (`gcode.py:97-117`): an unparsable value, a value below `minval` or above `maxval`
  gives `return self.warning(<JSON message>)`; `warning` is `CommandWarning.warn` (`:13-16`,
  `:55`), i.e. `warnings.warn(...)`, which returns `None`. A missing parameter without a default,
  `above` and `below` still raise `self.error`. `get_int` and `get_float` go through `get`.
- **Upstream** (`v0.12.0` `gcode.py:55-80`): all six cases raise `self.error`.
- **Inside a command** (`gcode.py:314-350`): the handler runs under
  `warnings.catch_warnings(record=True)` with `filterwarnings("error", message=".*!.*",
  category=CommandWarning)`. A message containing `!` (for example from a command line holding a pin like
  `!PA9`) raises and aborts the handler, answered by `_respond_warning`. Any other warning is recorded,
  the handler continues with `None`, and the recorded messages are answered with `_respond_warning` after
  the handler returns (`finally`, `:348-350`). The `G0`/`G1` fast path does the same (`:246-281`).
- **Consequence:** a closed module's `gcmd.get_int('X', None, minval=.., maxval=..)` sees
  `None` for a bad or out-of-range value, not an exception; its own `except` arms around such
  calls are unreachable from a G-code line. First seen in `motor_control_wrapper`
  (`motor_control_wrapper.decode.md`, the validators).

## 2. A reactor timer that raises is logged and left dead

- **Stock** (`reactor.py:166-172`): `t.waketime` is set to `NEVER` before the callback; the
  call is wrapped in `except self.error` and `except Exception`, both logging
  `[reactor timer traceback]: <e>` at `ERROR`. The timer keeps `waketime = NEVER` and never
  runs again; klippy continues.
- **Upstream** (`v0.12.0` `reactor.py:157-158`): no handler; the exception leaves the reactor.
- It shows in the decode of `serial_485_wrapper`.

## 3. Every batch of G-code input is profiled and printed

- **Stock** (`gcode.py:646-698`): `_process_data` runs the batch under `cProfile.Profile()`
  (`:649`) and prints the 20 top entries with `pstats` (`:698`) on every read.
- **Upstream** (`v0.12.0` `gcode.py`): no profiling.

## Upstream behaviour, not a Creality change

- `MessageParser.parse` reads the message id as the one byte `s[MESSAGE_HEADER_SIZE]`
  (`msgproto.py:284-285`), as upstream `v0.11.0` (`:287`) and `v0.12.0` (`:286`) do. Listed
  because `serial_485_wrapper` feeds it 485 frames, whose byte at that position is the frame's
  LEN byte (serial_485_wrapper decode).

## 4. `extruder_transparent` queries: one send, up to 60 s wait

- **Stock** (`mcu.py:493-524`, `:527-543`, `:1004-1007`): `lookup_query_command(...,
  extruder_transparent=True)` makes `CommandQueryWrapper` use `ExtruderRetryAsyncCommand`. It
  sends once (`raw_send_wait_ack`), never resends (`IS_RESEND = False`), waits for the
  response in 0.5 s steps up to `TIMEOUT_TIME = 60.0` s, then raises
  `printer.command_error` with `key294 "ExtruderRetryAsyncCommand Timeout on wait for '<oid>'
  response"`.
- **Upstream** (`v0.11.0`, `v0.12.0` `mcu.py`): no such keyword or class.
- **Consequence:** every `transparent_send` exchange of `motor_control_wrapper` with the
  extruder motor can block its caller for up to 60 s (`motor_control_wrapper.decode.md`,
  transport).
