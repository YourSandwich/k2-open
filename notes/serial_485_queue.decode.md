# serial_485_queue: behaviour

You need this page when you check or change the source of the RS485 queue in the C library. In plain words it is on [RS485
bus](../docs/rs485.md).

Stock `1.1.7.0`, `chelper/serial_485_queue.o` and its code in `c_helper.so`. Evidence: the GIMPLE recovered
from the object's GCC 8.3 bytecode (`python3 tools/decompile/lto_dump.py serial_485_queue.o`, dump
`088t.fixup_cfg4`; reader and method in `msgblock_485.decode.md`). Numbers in parentheses are the first and
last source lines with statements in the dump. Claims marked *inference* are not established.

Calibration: all 13 functions the shipped code keeps (`message_alloc`, `background_thread`,
`kick_event`, `command_event`, `kick_bg_thread.isra.4`, `input_event` and the seven
exports) were relinked from the bytecode and found in `c_helper.so` word for word outside
relocation sites. `command_event` matches except for one padding word before its 8-byte
aligned `double` literal, which depends on the function's address (stock `0x7ae4`);
disassembly shows the same instructions. The other statics in `serial_485_queue.surface.md`
are inlined into these, and their statements keep their own source lines.

The structure follows klipper's open `serialqueue.c` closely: one pollreactor
thread per queue, a self-pipe to wake it, `errorf`/`report_errno` from
`pyhelper.c`. The 485 differences: one pending and one received message instead
of queues, no sequence numbers, retransmits or clock handling, and frames
checked by `msgblock_485_check`.

## API

- `serial_485_queue_alloc(serial_fd, serial_fd_type)` (262-302): `malloc` +
  `memset` of the 4240-byte struct; stores both arguments; `pipe(pipe_fds)`;
  `pollreactor_alloc(2, 1, sq)`; fd 0 = `serial_fd` -> `input_event`,
  `write_only = (serial_fd_type == 'f')`; fd 1 = `pipe_fds[0]` ->
  `kick_event`; timer 0 -> `command_event`; `fd_set_non_blocking` on all three;
  `pthread_mutex_init`, `pthread_cond_init`; `pthread_create(&tid,
  background_thread)`. Any failing step: `fail:` (300), `report_errno("init",
  ret)`, return NULL without freeing `sq`. Lines 280-287 hold no statements, so
  `old_sent`/`old_receive` stay zeroed (*inference*: commented-out list setup).
- `serial_485_queue_send(sq, msg, len)` (338-341): lock;
  `pending_queues = message_fill(msg, len)`; unlock; `kick_bg_thread`. The
  previous pending message is overwritten without being freed or sent.
- `serial_485_queue_pull(sq, pqm)` (349-369): lock; while `receive_queue` is
  NULL: if `pollreactor_is_exit` -> `exit:` (367) `pqm->len = -1`, unlock,
  return; else `receive_waiting = 1`, `pthread_cond_wait` (error: `report_errno
  ("pthread_cond_wait")`). Then copy `len` bytes and `len` into `pqm`, free the
  message, clear `receive_queue`, unlock. No timeout: it blocks until a frame
  arrives or the reactor exits.
- `serial_485_queue_exit(sq)` (309-313): `pollreactor_do_exit`;
  `kick_bg_thread`; `pthread_join` (error: `report_errno("pthread_join")`).
- `serial_485_queue_free(sq)` (320-330): NULL returns; if the reactor has not
  exited, `serial_485_queue_exit`; lock; free `pending_queues`; unlock;
  `pollreactor_free`; `free(sq)`. A received message nobody pulled is not
  freed.
- `serial_485_queue_get_stats(sq, buf, len)` (377-381): copy the whole struct
  under the lock, then `snprintf(buf, len, "bytes_write=%u bytes_read=%u
  bytes_invalid=%u", ...)`.
- `serial_485_queue_extract_old(sq, sentq, q, max)` (391 on): klipper's
  `serialqueue_extract_old` with 100 replacement messages
  (`debug_queue_alloc`, inlined). Not in the header or the cdef. *Inference*
  from the GIMPLE, not executed: on a queue from `serial_485_queue_alloc` the
  zeroed list heads test as non-empty and `list_join_tail` writes through a NULL
  pointer.

## Background thread and events

- `background_thread(sq)` (248-255): `nice(-20)`; `pollreactor_run(sq->pr)`;
  after it returns: lock, `check_wake_receive`, unlock.
- `kick_bg_thread(sq)` (123-125): `write(pipe_fds[1], ".", 1)`; error:
  `report_errno("pipe write")`.
- `kick_event(sq, eventtime)` (184-187): `read(pipe_fds[0], dummy, 4096)`
  (error: `report_errno("pipe read")`); `pollreactor_update_timer(pr, 0,
  PR_NOW)`.
- `command_event(sq, eventtime)` (222-238), timer 0: lock; `memset(buf, 0,
  512)`; `build_and_send_command` (203-215, inlined): if there is no pending
  message, length 0; else `buf[0] = 0xF7`, the pending message copied to
  `buf + 1`, the message freed, `len = msg_len + 2`, and
  `buf[msg_len + 1] = msgblock_485_crc8(&buf[2], buf[2])`. If the length is
  non-zero: `do_write` (193-195, inlined) `write(serial_fd, buf, len)` (error:
  `report_errno("write")`), then `bytes_write += len` whether or not the write
  succeeded or was short; unlock. Returns `PR_NEVER`.
- `input_event(sq, eventtime)` (146-175): `read(serial_fd, &input_buf
  [input_pos], 4096 - input_pos)`. `<= 0`: `report_errno("read")` (negative) or
  `errorf("Got EOF when reading from device")` (zero), then
  `pollreactor_do_exit`, return. Else `input_pos += ret` and loop:
  `len = msgblock_485_check(&need_sync, input_buf, input_pos)`; 0 -> return;
  positive -> `handle_message` (132-139, inlined): lock, `bytes_read += len`,
  `receive_queue = message_fill(input_buf, len)`, `check_wake_receive`, unlock;
  negative -> lock, `bytes_invalid += -len`, unlock. Then `input_pos -= len`;
  if bytes remain, `memmove` them to the front; either way loop to the check.
  The loop has no `input_pos` test (klipper's `serialqueue.c` loops `while
  (sq->input_pos)`): in the dump, `input_pos -= len` (173) branches to the
  `memmove` (175) or straight back to the check (159). So once a read's bytes
  are used up, the check runs once more with 0 bytes, logs `buf_len = 0x0`
  (`msgblock_485.decode.md`, path 1) and returns 0.
- `check_wake_receive` (113-115, inlined): if `receive_waiting`, clear it and
  `pthread_cond_signal`.
- `handle_message` overwrites `receive_queue` without freeing or checking it, so
  a second frame arriving before `pull` drops (and leaks) the first.

The frame on the wire is `F7` followed by the caller's message (addr, len, state,
func, data) and the CRC. The CRC covers `buf[2]` (the message's len byte) bytes
from `buf[2]`, so the caller's len byte decides what the CRC covers
(`notes/protocol/msgblock_485.md` for the frame layout).

## Threads, locks and loading

- Two threads per queue: the caller's (Python: `Serialhdl_485`) and
  `background_thread`, which runs `pollreactor_run` at `nice(-20)`.
- One mutex (`lock`) guards `pending_queues`, `receive_queue`,
  `receive_waiting` and the byte counters; one cond (`cond`) wakes `pull`.
  `command_event` holds the lock across its `write()`. `input_event` takes it
  only per handled frame; `read()` and `msgblock_485_check` run unlocked.
- Wakeups: `send` -> pipe -> `kick_event` -> timer 0 at `PR_NOW` -> `command_event`
  on the next loop iteration. Serial data -> `input_event` on the poll return.
  Idle, `poll()` sleeps at most 1000 ms (`pollreactor.c`
  `pollreactor_check_timers`: timeout capped at 1000, here `PR_NEVER`).
- `errorf` runs `python_logging_callback`, which stock sets to the cffi callback
  `chelper.logging_callback` (`chelper/__init__.py:311-312`), so every log line
  from `msgblock_485_check` or this queue takes the GIL, also from the
  background thread.
- `c_helper.so` NEEDs only `libc.so.6`; its `pthread_create` and `pthread_join`
  references are unversioned and resolve from the process that loads it
  (python3.9, which links `libpthread.so.0`). On glibc 2.28 a loader that does
  not already have `libpthread` fails to resolve them; the differential driver
  needs `-lpthread` for that reason (`msgblock_485.decode.md`). Any replacement
  that is loaded the same way inherits this.

## Timing and load model

Every timing constant on this path, who sets it, and what a miss does:

| Constant | Value | Set by | On a miss |
|----------|-------|--------|-----------|
| poll idle timeout | 1000 ms | open `pollreactor.c` | nothing; housekeeping wake |
| `serial_485_queue_pull` | none, blocks | this queue | the caller waits until a frame or exit |
| response timeouts | `0.05 s` set-addr, addr table, loader-to-app; `0.1 s` online check; `1.0 s` slave info | `auto_addr_wrapper.py:70-78` | handled in the Python wrapper (`cmd_send_data_with_response`, retries disabled at `:468`); three missed online checks mark a device offline (file header comment) |
| response timeout | `1 s` | `belt_mdl.py:592` | the wrapper's default retries: 5 attempts of 1 s, each sent again with no pause, then `None` (`notes/protocol/serial_485_wrapper.md`, "Attempts and timeouts", "What happens") |
| `TIMEOUT_MAX` | 3600 | `serial_485_wrapper` (surface) | a `timeout` of 3600 or more is one attempt of 1 s, with retries or without (`notes/protocol/serial_485_wrapper.md`, "Attempts and timeouts") |
| device response time | unknown | device firmware | needs live |
| bus | 230400 baud: 43.4 us per byte (8N1), up to 11.2 ms for a 258-byte frame | `box.cfg` (`F008_CR0CN240319C13`) | - |

There is no retransmit, sequence number or timeout anywhere in this queue: all
recovery lives in the Python wrapper or the device.

Work per event (stock, C):

- per send: one lock, one `memcpy` of the message, one pipe write; then on the
  bg thread one pipe read, one CRC over the message, one `write()`.
- per read: one `read()`, then one `msgblock_485_check` per frame or partial
  frame buffered, plus the final check that ends the loop. A complete frame
  costs one CRC pass. A read that ends on a frame boundary ends with the 0-byte
  check, which logs one `buf_len = 0x0` line through the GIL; a read that ends
  inside a frame logs one line plus one line per buffered byte
  (`msgblock_485.decode.md`, paths 1 and 5). So the C bg thread takes the GIL at
  least once per read. How often reads end inside a frame on 1.1.7.0 was
  not measured on a printer; logs of an older firmware show mostly the
  `buf_len = 0x0` line and few incomplete-frame lines (leads only).
- per frame handed over: lock, `malloc` + `memcpy`, cond signal; the Python
  caller then needs the GIL to continue.

Runtime facts: klippy runs pinned to one core (`/etc/init.d/klipper:267-268`,
`taskset 0x2`); stock python 3.9.12 uses the default 5 ms switch interval
(`sys.getswitchinterval()` in the stock
rootfs; no stock file
changes it).

## Rust port and differential

`klipper/chelper/src/serial_485_queue.rs` mirrors every function by name, the inlined
statics and the `list.h` helpers included, in the statement order of the dump;
`goto fail`/`goto exit` become labelled blocks. The structs are `#[repr(C)]`
with their DWARF sizes and offsets asserted at compile time (4240, 524, 516);
the pthread mutex and cond are opaque storage of their sizes and alignments. The
stock bugs in `notes/issues/serial_485_queue.md` are mirrored as written. Linked
like stock (no `-lpthread`, no `-lm`), its `pthread_create` and `pthread_join`
stay unversioned and resolve from the loading process, which the differential
exercises (the background thread runs).

Differential (`tests/klipper/serial_485_queue_diff.sh`, 2026-10-01): stock `c_helper.so`
twice and ours (all three objects in Rust) once, on the stock interpreter. A pty
pair stands in for the bus: the slave is opened as `Serialhdl_485.connect_uart`
opens the port (`serial.Serial(..., baudrate=230400, timeout=0,
exclusive=True)`), the queue is allocated with `b'4'` and freed through
`ffi.gc`, and a Python thread pulls into `ffi.new('struct pull_message *')`
(gated, so the single-slot loss is reproducible). Steps: seven sends (consistent,
inconsistent and zero `len` bytes, empty, 254 and 255 bytes), stats, a whole
frame, frames split across reads, garbage before a frame, a bad CRC, the delayed
frame after `need_sync`, `msglen` below the minimum, two frames before a pull,
exit, and the device closing the port. Every log record is compared on its
message bytes and checked to come from `chelper.logging_callback`. Result: 20
steps, 160 lines, identical across the three runs. Three mutants were each
detected: looping on `input_pos` (12 lines differ), keeping the first of two
frames (2) and moving the CRC (12). `nice(-20)` fails in the container for stock
and ours alike (`RLIMIT_NICE`), a harness limit.

Not covered by the differential: a second send before the first is written (a
race with the background thread), short writes, read errors other than end of
file, `serial_485_queue_extract_old` (it would crash) and the alloc failure path.
