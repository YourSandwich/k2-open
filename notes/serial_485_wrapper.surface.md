# serial_485_wrapper: surface

You need this page when you write a replacement for `serial_485_wrapper`: its classes, options and commands, as the compiled
file shows them. What the module does is on [RS485 bus](../docs/rs485.md).

Stock `1.1.7.0`, `extras/serial_485_wrapper.cpython-39.so`. Claims marked *inference* are not established and must not be cited as stock behaviour.

## Artifacts

| File | Holds |
|------|-------|
| `serial_485_wrapper.surface.txt` | classes, bases, signatures, module constants, imports (`tests/harness/surface.py`) |
| `serial_485_wrapper.init.txt` | every call `__init__` makes on its collaborators, in order, plus the instance attributes after it returns (`tests/harness/init_probe.py`) |
| this file | how they were made, FFI usage, cross-module contract, open items |

## Commands

Run from the repo root, bash:

```bash
GCC='GCC compiler not found. Skipping compilation.'
tests/harness/run.sh tests/harness/surface.py serial_485_wrapper | grep -vxF "$GCC" > tests/recorded/serial_485_wrapper.surface.txt
tests/harness/run.sh tests/harness/init_probe.py serial_485_wrapper 'serial_485 serial485' serial=/dev/ttyS5 | grep -vxF "$GCC" > tests/recorded/serial_485_wrapper.init.txt

OUT=~/k2-notes/surface; mkdir -p $OUT/ghidra
python3 tools/decompile/cython_tables.py ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/serial_485_wrapper.cpython-39.so > $OUT/s485.tables
/opt/ghidra/support/analyzeHeadless $OUT/ghidra s485 \
  -import ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/serial_485_wrapper.cpython-39.so -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonRefs.java $OUT/s485.tables $OUT/s485.refs -deleteProject
```

The table and ref dumps stay outside the repo: bulk blob-derived content,
reproducible from these commands.

- The `GCC compiler not found` line is the first stdout line of both probes
  (`chelper` import, confirms the shipped `c_helper.so`); it is removed by exact
  full-line match. Stderr was empty for both probes; two consecutive runs of each
  were byte-identical.
- `init_probe.py` drives every module class that defines `__init__`, passing
  recording stubs by parameter name (`config`, `printer`, `reactor`). Config
  values come from stock `configfile.ConfigWrapper` over a parser holding only
  the `key=value` overrides, so types, `minval` checks and the missing-option
  error are stock's own. Every module class's `__init__` is wrapped to log nested
  construction (`->` / `<-`). `reactor.NOW` / `reactor.NEVER` carry the stock
  values and print by name.
- The only override is `serial=/dev/ttyS5`: without it the probe stops with
  stock error `key335 ... Option 'serial' ... must be specified`. The value is
  passed straight through to `serial_port`. Source:
  `config/F008_CR0CN240319C13/box.cfg:2`, the directory
  `/etc/init.d/klipper:108-110` selects for board `CR0CN240110C10` with
  `structure_version` 0. Plain `config/F008/box.cfg:2-3` says `/dev/ttyS6` and
  `baud: 460800` instead. A used unit's saved config
  holds the same section
  as `F008_CR0CN240319C13/box.cfg` (`/dev/ttyS5`, `baud: 230400`; `diff` of the
  section is empty; `F008_CR0CN240319C13_1/box.cfg` carries it too), so a
  K2 Plus with `structure_version` 0 runs that variant, not plain `F008`. Everything else in `init.txt` is the compiled default
  (`F008_CR0CN240319C13/box.cfg:3` sets `baud: 230400`; not applied on purpose).
- Ghidra (12.1.2) project paths reject a `.` path element, hence a cache directory.
- The same two commands were run for `box_wrapper`, `filament_rack_wrapper` and
  `motor_control_wrapper` for the contract below.

## `__init__` (evidence: `init.txt`)

`Serial_485_Wrapper(config)`, in call order:

1. `config.get_printer()`, `config.get_name()` -> `'serial_485 serial485'`.
2. `logging.info` `serial_485: self.name: serial485`; `self.name == 'serial485'`.
   *Inference*: last token of the section name (`split` is in the string table).
3. `printer.add_object('serial_485 serial485', self)`. Klippy itself stores the
   returned object under the same key afterwards (`klippy.py:127`), so this
   registers it early. *Inference*: no observable effect beyond that.
4. `printer.get_reactor()`.
5. `config.getint('baud', 460800, minval=2400)`.
6. `config.get('serial')` - required, no default.
7. `Serialhdl_485(reactor, 'Serial_485: ')`, both positional.
8. `printer.register_event_handler` for `klippy:connect` -> `_connect`,
   `klippy:disconnect` -> `_disconnect`, `klippy:shutdown` -> `_shutdown`,
   `klippy:firmware_restart` -> `_firmware_restart`.
9. `printer.lookup_object('gcode')`, then
   `gcode.register_command('SERIAL_SEND_STR', self.cmd_485_send_data)` - no `desc`.
10. `reactor.register_timer(self.send_queue_process, reactor.NOW)`.

No webhook: `webhooks` is never looked up and nothing else is registered.
Attributes after `__init__`: `printer name reactor baud serial_port warn_prefix
_serial gcode last_params send_list` (no `config`).

`Serialhdl_485(reactor, warn_prefix='')` calls `reactor.mutex()` and nothing else
on its collaborators. Attributes: `reactor warn_prefix serial_dev msgparser
ffi_main ffi_lib serialqueue stats_buf lock background_thread handlers
pending_notifications send_notifications mutex`. `msgparser` is a stock
`msgproto.MessageParser` with the same `warn_prefix` and `'#addr'` registered at
msgid `0` next to stock `identify_response` (`0`) and `identify` (`1`):
`messages` has 3 entries, `messages_by_id` 2. `stats_buf` is
`char[4096]`; `lock` is a `_thread.lock`.

## FFI usage (the C library)

Signatures are the stock cdef (`chelper/__init__.py` `defs_serial_485_queue`,
identical to `serial_485_queue.h`). The method column is static: the method
whose body references the interned name (Ghidra refs, see method map below).
Which argument expressions each call passes is in the decode.

| FFI name | C signature | referenced in |
|----------|-------------|---------------|
| `serial_485_queue_alloc` | `struct serial_485_queue *(int serial_fd, char serial_fd_type)` | `Serialhdl_485._start_session` |
| `serial_485_queue_free` | `void (struct serial_485_queue *sq)` | `Serialhdl_485._start_session` |
| `serial_485_queue_exit` | `void (struct serial_485_queue *sq)` | `Serialhdl_485.disconnect` |
| `serial_485_queue_get_stats` | `void (struct serial_485_queue *sq, char *buf, int len)` | `Serialhdl_485.stats` |
| `serial_485_queue_pull` | `void (struct serial_485_queue *sq, struct pull_message *pqm)` | `Serialhdl_485._bg_thread` |
| `serial_485_queue_send` | `void (struct serial_485_queue *sq, uint8_t *msg, int len)` | `Serialhdl_485.raw_send`, `Serialhdl_485.raw_send_wait_ack` |

`cffi` side, same method attribution:

- `Serialhdl_485.__init__`: `chelper.get_ffi`, `ffi_main.new('char[4096]')` ->
  `stats_buf` (also seen live in `init.txt`).
- `_start_session`: also `fileno`, `ffi_main.gc`. *Inference*:
  `ffi_main.gc(serial_485_queue_alloc(serial_dev.fileno(), serial_fd_type),
  serial_485_queue_free)`, i.e. `free` is the gc destructor, not called directly.
- `_bg_thread`: `new`, the type string `'struct pull_message *'`, attribute
  `len` (*inference*: the `pull_message.len` field).
- `stats`: `ffi_main.string`, `stats_buf`.
- `_start_session`'s `serial_fd_type` defaults to `b'u'` (surface; Cython
  `bytes` constant `b'u'` in the string table).

Not used by this module:

- `msgblock_485_crc8`: in the cdef, absent from this blob's strings. Used by
  `motor_control_wrapper` `Motor_Control.data_pack_extruder` (with `chelper`,
  `get_ffi`).
- `serial_485_queue_extract_old`: exported by `serial_485_queue.o` and
  `c_helper.so`, absent from the header and the cdef, so unreachable from Python.
- `msgblock_485_check`: exported, not in the cdef; `serial_485_queue.o` imports it
  (`nm`: `U msgblock_485_check`, `U msgblock_485_crc8`).
- Other user of the C library: `box_wrapper` `BoxAction.get_flush_len` references
  `get_flushing_volume`; `BoxAction.__init__` references `get_ffi`, `new` and the
  type string `'rgb_t *'`.

Closed objects (`nm`): `serial_485_queue.o` defines `serial_485_queue_{alloc,exit,
extract_old,free,get_stats,pull,send}` and imports `errorf fd_set_non_blocking
msgblock_485_check msgblock_485_crc8 nice pipe pollreactor_{add_fd,add_timer,
alloc,do_exit,free,is_exit,run,update_timer} pthread_{cond_init,cond_signal,
cond_wait,create,join,mutex_init,mutex_lock,mutex_unlock} read report_errno write`.
`msgblock_485.o` defines `msgblock_485_check msgblock_485_crc8`, imports `errorf`.
`filament_change.o` defines `get_flushing_volume main m_max_flush_volume`;
`c_helper.so` exports all three (`main` at `0x2460`, `m_max_flush_volume` as `R`).

## Cross-module contract

| Consumer | Gets the object | Uses | Evidence |
|----------|-----------------|------|----------|
| `extras/serial_485.py` | - | `load_config_prefix` -> `Serial_485_Wrapper(config)` | source |
| `extras/auto_addr_wrapper.py` | `lookup_object("serial_485 " + "serial485")` (`:165`) | `cmd_send_data_with_response(data_send, timeout, False)` (`:468`) | source |
| `extras/belt_mdl.py` | same (`:105`) | `cmd_send_data_with_response(hexsendbuf, 1)` (`:592`) | source |
| `box_wrapper` | `BoxAction.find_objs` (`'serial_485 '`, `'serial485'`, `_serial`) | `cmd_send_data_with_response` in `BoxAction.send_data`, `BoxAction.motor_send_data` | strings + Ghidra refs |
| `filament_rack_wrapper` | `FilamentRackWrapper.find_objs` (same strings) | `cmd_send_data_with_response` in `FilamentRackWrapper.send_data` | strings + Ghidra refs |

- `cmd_send_data_with_response` is the only member any consumer names. No consumer
  references another distinctive member (`send_list`, `last_params`,
  `serial_port`, `add_send_data`, `register_response` on this object, ...).
  Limitation: generic names (`printer`, `reactor`, `name`, `lock`, ...) cannot be
  tied to this object without decompiling the consumer methods. Same for
  `background_thread`, which `filament_rack_wrapper` interns but no named method
  references.
- `box_wrapper` `BoxCfg.__init__` holds the error text naming
  `[serial_485 serial485]` and `bus: serial485`. *Inference*: the bus name is a
  `box` config option.
- `TIMEOUT_MAX` and `HEAD_POS`..`DATA_POS` are redefined, same values, as module
  globals of `box_wrapper`; `TIMEOUT_MAX` also in `motor_control_wrapper`
  (surface probe of both). Neither blob's string table contains
  `serial_485_wrapper`, so they are not imported from here.
- `motor_control_wrapper` references no `serial_485` identifier.
- Name collisions, not consumers: `raw_send_wait_ack` / `register_response` in
  `mcu.py`, `serialhdl.py` and `prtouch_v1/v2/v3_wrapper` belong to klipper's
  `SerialReader`; `z_align.py`'s `_serial` is `mcu._serial`. The prtouch blobs
  hold no `serial_485` string at all.
- Outside `klippy/` the string `serial_485` appears only in `/usr/bin/mcu_util_485`
  (a separate binary, not examined), the stock `config/*/box.cfg` files (the
  `[serial_485 serial485]` section) and `usr/lib/opkg/info/klipper.list` (the
  package file list).
- The negative claims above (no consumer of a distinctive member, no
  `serial_485` in `motor_control_wrapper` or the prtouch blobs, no
  `serial_485_wrapper` in `box_wrapper` or `motor_control_wrapper`, the
  outside-`klippy/` list) were rechecked with real grep, which reads binaries and
  ignores `.gitignore` (a shell function in the name of `grep` may skip both):

  ```bash
  K=~/k2-firmware/1.1.7.0/rootfs/usr/share/klipper/klippy/
  command grep -a -c serial_485 $K/extras/{motor_control,prtouch_v1,prtouch_v2,prtouch_v3}_wrapper.cpython-39.so
  command grep -a -c serial_485_wrapper $K/extras/{box,motor_control}_wrapper.cpython-39.so
  command grep -a -rl serial_485 ~/k2-firmware/1.1.7.0/rootfs/ | command grep -v /klippy/
  for n in send_list last_params serial_port add_send_data remove_send_data is_exist_in_send_list \
      send_queue_process cmd_485_send_data cmd_send_data_with_response send_notifications; do
    echo "$n: $(command grep -a -rlw --include='*.py' --include='*.so' -- $n $K)"; done
  ```

  The member sweep finds `cmd_send_data_with_response` only in the four consumers
  above and `last_params` only in `serialhdl.py` (klipper's own); the others only
  in this module.
- Known limitation: Ghidra's `box_wrapper` analysis logs `VarnodeContext: out of
  address spaces at 001e7294` twice. Refs in the function containing that address
  may be incomplete; its attribution is cross-checked in `box_wrapper`'s surface.

## Method entry points (Ghidra, image base 0)

`pw` = PyMethodDef entry, `impl` = body. For `METH_O` methods the `pw` tail-branches
into the body and Ghidra holds both in one function.

| Method | pw | impl |
|--------|----|------|
| `Serialhdl_485.__init__` | `0x15118` | `0x1451c` |
| `Serialhdl_485._bg_thread` | `0x182b0` | |
| `Serialhdl_485._start_session` | `0x142f8` | `0x1392c` |
| `Serialhdl_485.connect_uart` | `0x19a04` | `0x18400` |
| `Serialhdl_485.disconnect` | `0x13924` | |
| `Serialhdl_485.stats` | `0x124ac` | `0x11df0` |
| `Serialhdl_485.raw_send` | `0xbb60` | `0xb81c` |
| `Serialhdl_485.raw_send_wait_ack` | `0x11b5c` | `0x10fd4` |
| `Serialhdl_485.get_response` | `0x1bda8` | `0x1a548` |
| `Serialhdl_485.get_response.genexpr` | | `0xafc4` |
| `Serialhdl_485.register_response` | `0x10ab8` | `0x105cc` |
| `Serialhdl_485.handle_default` | `0xc084` | `0xbd10` |
| `Serial_485_Wrapper.__init__` | `0x1041c` | `0xe460` |
| `Serial_485_Wrapper.handle_callback` | `0xa80c` | `0xa5b0` |
| `Serial_485_Wrapper._connect` | `0xc53c` | |
| `Serial_485_Wrapper._disconnect` | `0xe458` | |
| `Serial_485_Wrapper._shutdown` | `0xe2f8` | |
| `Serial_485_Wrapper._firmware_restart` | `0xde84` | |
| `Serial_485_Wrapper.register_response` | `0xc7fc` | `0xc544` |
| `Serial_485_Wrapper.cmd_485_send_data` | `0xdba0` | `0xd5e8` |
| `Serial_485_Wrapper.cmd_send_data_with_response` | `0x1d714` | `0x1c134` |
| `Serial_485_Wrapper.cmd_send_data_with_response.genexpr` | | `0xb0ac` |
| `Serial_485_Wrapper.add_send_data` | `0xd038` | `0xcf8c` |
| `Serial_485_Wrapper.send_queue_process` | `0x1a170` | `0x19ca0` |
| `Serial_485_Wrapper.remove_send_data` | `0x1553c` | `0x15364` |
| `Serial_485_Wrapper.is_exist_in_send_list` | `0x1ddb8` | `0x1d9b4` |

The four other PyMethodDef entries (`send`, `throw`, `close`, `__reduce__`) are
Cython's generator runtime.

## What the surface does not show

- Which `MessageFormat` `messages_by_id[0]` holds after `'#addr'` reuses msgid `0`.
- Argument expressions at every FFI call site (needs the method decompile).
- Whether `name` is derived by `split()[-1]` or another rule.
