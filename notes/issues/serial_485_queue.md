# The port of the cable: known issues

This is what goes wrong where messages from [the cable to CFS and motors](serial_485_wrapper.md) come into Klipper.

**Worth knowing first:**

<!-- first: serial_485_queue-1 serial_485_queue-4 -->
1. [Two messages that come close together: one gets lost](#serial_485_queue-1).
2. [Klipper's log is full of errors that are none](#serial_485_queue-4). Search `klippy.log` for "key" and "Traceback", and
   skip the lines with `buf_len`.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **`klippy.log`** is in the browser, too: `http://ADDRESS-OF-THE-PRINTER:4408`, among the log files. On the printer it is
  `/mnt/UDISK/printer_data/logs/klippy.log`.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: serial_485_queue -->

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="serial_485_queue-1"></a>**Two messages that come close together: one gets lost.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Two messages that come close together: one gets lost (serial_485_queue-1)</summary>

- **What you see:** The program that talks to CFS and motors has one place for what comes in and one for what goes out. A
  second message replaces the first. The question is then asked again, which costs time.
- **When:** At times.
- **Where:** [`serial_485_queue.rs:448`](../../klipper/chelper/src/serial_485_queue.rs#L448),
  [`serial_485_queue.rs:243`](../../klipper/chelper/src/serial_485_queue.rs#L243)
- **How to mend it:** Queues instead of single places (40 lines).
- **In a program of your own:** Every message waits in line until it is taken, and each has its own deadline.

<!-- text: serial_485_queue-1 -->

**Single-slot handoff drops and leaks messages (medium)**

**How likely:** at times: two messages close together. **You notice:** a request without an answer, which is then
repeated.

`handle_message` stores each received frame with `receive_queue =
message_fill(...)` without checking or freeing the slot, so a second frame that
arrives before `serial_485_queue_pull` takes the first replaces it: the first is
lost and its memory leaked (step "two frames handled before a pull": only the
second is delivered). `serial_485_queue_send` does the same with
`pending_queues`: a second send before `command_event` has written the first
drops it. *Inference*: rare in strict ask-and-answer use, real for unsolicited
frames or overlapping senders.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="serial_485_queue-3"></a>**After a disturbed message the next answer can hang.**
- <a name="serial_485_queue-4"></a>**Klipper's log is full of errors that are none.** Search `klippy.log` for "key" and
  "Traceback", and skip the lines with `buf_len`.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>After a disturbed message the next answer can hang (serial_485_queue-3)</summary>

- **What you see:** When a message was damaged, the next good one can stay in the memory until another one arrives.
- **When:** After a fault: a disturbed byte on the bus.
- **Where:** [`serial_485_queue.rs:272`](../../klipper/chelper/src/serial_485_queue.rs#L272),
  [`msgblock_485.rs:107`](../../klipper/chelper/src/msgblock_485.rs#L107)
- **How to mend it:** Look at the rest once more when the start of a message is found (2 lines).
- **In a program of your own:** A disturbed message never holds back the next one: the reader starts again at each beginning
  of a message.

<!-- text: serial_485_queue-3 -->

**Frame delayed after a resync (low)**

**How likely:** after a fault: a disturbed byte on the bus. **You notice:** an answer that comes late.

When a discard leaves `need_sync` set and the next read starts with a head byte,
the check returns 0 and the frame stays in the buffer until another read arrives
(step "frame while need_sync"). On a quiet bus a response can wait indefinitely.

<!-- end of the text -->

</details>

<details><summary>Klipper's log is full of errors that are none (serial_485_queue-4)</summary>

- **What you see:** Every normal read on the bus to CFS and motors writes lines marked as errors. Real errors drown in them,
  and the log grows.
- **When:** Always.
- **Where:** [`msgblock_485.rs:55`](../../klipper/chelper/src/msgblock_485.rs#L55)
- **How to mend it:** Do not log a normal wait (2 lines).
- **In a program of your own:** An error in the log is an error. What is normal is counted, not written.

<!-- text: serial_485_queue-4 -->

**Error-level logging on ordinary input (low)**

**How likely:** always. **You notice:** ERROR lines in `klippy.log` that mean nothing.

Every call with fewer than 6 bytes (path 1) and every incomplete frame (path 5)
logs one line plus one `buf[i]` line per buffered byte through `errorf`, which
stock's `klippy/chelper/__init__.py:311-312` forwards to `logging.error`; the error paths dump
the buffer twice (paths 3 and 4: once before the jump, once in the error path).
`serial_485_queue`'s `input_event` runs the check after every `read()` and once
more on an empty buffer, so every read that ends on a frame boundary logs an
ERROR `buf_len = 0x0` line, and a read that ends inside a frame logs a full dump
(`notes/serial_485_queue.decode.md`, `input_event`). Each line goes
through a cffi callback and takes the GIL, also from the queue's background
thread. How often reads end inside a frame on `1.1.7.0` needs a test on
a printer.

**ERROR noise on every read (low)**

**How likely:** always. **You notice:** ERROR lines `buf_len = 0x0` in `klippy.log` that mean nothing.

`input_event` loops back to `msgblock_485_check` without testing `input_pos`, so
every read that ends on a frame boundary finishes with a check on an empty
buffer, which logs `buf_len = 0x0` at ERROR level (lines 159-175; every receive
step). `klippy.log` fills with ERROR lines in normal operation, each one taking
the GIL from the background thread.

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="serial_485_queue-2"></a>**An error of the serial port ends the listening for good.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>An error of the serial port ends the listening for good (serial_485_queue-2)</summary>

- **What you see:** An error of the port itself while reading ends the program part that listens. Nothing on that cable
  answers until the printer is switched off and on. Noise on the cable does not do it: damaged bytes are thrown away, and the
  listening goes on.
- **When:** Never seen: the port lies inside the processor and cannot be pulled out.
- **Where:** [`serial_485_queue.rs:262`](../../klipper/chelper/src/serial_485_queue.rs#L262)
- **How to mend it:** Read on after a passing error, and open the port again after a lasting one (15 lines).
- **In a program of your own:** The bus recovers by itself and says for how long it was gone.

<!-- text: serial_485_queue-2 -->

**Any read error stops the queue (low)**

**How likely:** nobody has seen it. Noise on the cable gives damaged bytes and no read error, and those are counted and
thrown away (`serial_485_queue.rs:283`). **You notice:** nothing on the RS485 bus answers until Klipper starts anew.

`input_event` exits the reactor on every negative `read()` result, including
`EAGAIN`/`EINTR`, and on EOF, after which `pull` returns `len = -1` (step "device
closed"). Inherited unchanged from klipper's `serialqueue.c`.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`serial_485_queue.rs` and `msgblock_485.rs` in `klipper/chelper/src/` do the same as Creality's, on purpose. Line and path
numbers in the texts are those of `notes/serial_485_queue.decode.md` and `notes/msgblock_485.decode.md`; steps are those of
`tests/klipper/serial_485_queue_diff.sh`. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's
version.

<details><summary>More that was found, without a line in the list</summary>

**Message length is not bounded (low)**

**How likely:** never in stock. **You notice:** nothing.

`serial_485_queue_send` copies `len` bytes into a 512-byte message buffer, and
`command_event` copies the message into a 512-byte stack buffer at offset 1 and
writes the CRC after it, with no length check anywhere (lines 59-61, 203-213). A
message longer than 510 bytes overflows the stack buffer, one longer than 512
also the heap one. *Inference*: no stock caller sends more than a valid frame
allows (the `len` byte limits a frame to 258 bytes).

**Short or failed writes counted as sent (low)**

**How likely:** not known. **You notice:** a request without an answer.

`command_event` adds the full frame length to `bytes_write` whatever `write()`
returned, and a short write on the non-blocking serial fd is not retried; the
rest of the frame is dropped.

**`serial_485_queue_extract_old` dereferences NULL (low, unreachable)**

**How likely:** never in stock. **You notice:** nothing.

The list heads it reads (`old_sent`, `old_receive`) are never initialised by
`serial_485_queue_alloc`, so on any real queue the list test reads them as
non-empty and the join writes through a NULL pointer (*inference* from the
GIMPLE, not executed). Python cannot call it (not in the cdef), and nothing ever
adds to those lists.

**Leaks on free and on failed alloc (low)**

**How likely:** always, when Klipper ends. **You notice:** nothing.

`serial_485_queue_free` frees a pending send but not a received frame nobody
pulled. `serial_485_queue_alloc` returns NULL on failure without freeing the
queue (as klipper's `serialqueue_alloc` does).

**Discard message when nothing is discarded (low)**

**How likely:** after a fault: a disturbed byte on the bus. **You notice:** a log line that says bytes were thrown
away when none were.

With `need_sync` set and `buf[0] == 0xF7`, the check logs `Discard bytes until
next HEAD found` and a full dump, then returns 0 and clears `need_sync` (path 2;
`tests/klipper/serial_485_queue_diff.sh`, step "frame while need_sync").

**`ptrdiff_t` passed to `%d` (low, portability)**

**How likely:** never in stock. **You notice:** nothing.

`errorf("-(next_head - buf) = %d", -(next_head - buf))` passes a `ptrdiff_t` to
`%d`. Fine on 32-bit ARM, where both are 32 bits; undefined on a 64-bit build.

</details>

<details><summary>Small improvements</summary>

- Loop on `input_pos` as klipper's `serialqueue.c` does; removes the per-read
  ERROR line.
- Reject or clamp messages longer than the buffers allow.
- Count only the bytes `write()` accepted, and finish short writes.
- Re-run the check when `need_sync` clears on a head at the buffer start.
- Free an unpulled frame in `serial_485_queue_free`; free the queue on a failed
  alloc.
- Remove `serial_485_queue_extract_old` or initialise the lists it reads.

- Log the wait paths (1 and 5) at debug level or not at all, and dump a buffer
  once, only when bytes are actually discarded. Removes the per-read ERROR noise
  and its GIL cost without changing any return value.
- Print the discard offset as `int` (or with `%td`), which keeps the log text and
  makes a 64-bit build correct.
- A table-driven CRC-8 gives the same values as the bit loop (LLVM already
  compiles our port's loop into one); worth making explicit in a rewrite.

</details>

<details><summary>Ideas for a part of your own</summary>

- Replace the single pending and received slots and the always-blocking `pull`
  with real queues and per-request deadlines, as klipper's own `serialqueue.c`
  has (pending queue, retransmit, `pull` that returns on timeout). Target:
  native Klipper (upstreamable chelper work).
- Log off the GIL: collect log lines in C and hand them to Python in batches, or
  return status and let Python log. Target: native Klipper.
- Recover from read errors (reopen the port) instead of stopping for good.
  Target: native Klipper.
- Match responses to requests in the native queue (address and command), so the
  Python wrapper no longer needs a thread per queue to dispatch them. Target:
  Rust (performance).

- Return a status code instead of logging inside the check, and let the caller
  decide what to log and when; with the resync folded into one pass over the
  buffer instead of one check call per frame plus a final empty one. Target:
  native Klipper (upstreamable, next to klipper's own `msgblock_check`).

</details>
