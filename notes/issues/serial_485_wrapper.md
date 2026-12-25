# The cable to CFS and motors: known issues

The CFS, the motors, the belt boards and the spool holder hang on one cable, the RS485 bus. One speaks at a time. This is
what goes wrong on it in Creality's printer.

**Worth knowing first:**

<!-- first: serial_485_wrapper-1 auto_addr_wrapper-4 -->
1. [One error can silence CFS, motors and spool holder
   together](#one-error-can-silence-cfs-motors-and-spool-holder-together). Switch the printer off and on when CFS and spool
   holder no longer answer, or when a change stands still for minutes.
2. [A fifth box, or a replaced one, can get the number of another](#auto_addr_wrapper-4). Switch printer and boxes off,
   connect four boxes at most, and switch them on again.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: serial_485_wrapper auto_addr_wrapper -->

## These can cost you a print after a fault

Something else has to go wrong first, such as a clog, a loose cable or a power cut.

### One error can silence CFS, motors and spool holder together

- **What you see:** One internal error while a message is sent stops the whole cable that they share, until the printer is
  switched off. A restart in Fluidd can do nothing then. The command that asked never ends, so a filament change stands
  still, and nothing says why.
- **When:** After a fault: Klipper or a board stops while a question waits, in a change of filament or while the printer
  homes.
- **What to do:** Switch the printer off and on when CFS and spool holder no longer answer, or when a change stands still for
  minutes.

<details><summary>For programmers: serial_485_wrapper-1, serial_485_wrapper-2</summary>

- **Where:** [`serial_485_wrapper.py:254`](../../klipper/modules/serial_485_wrapper.py#L254)
- **How to mend it:** Catch the error for each message and answer its sender with "no reply" (6 lines).
- **In a program of your own:** One owner of the bus. An error ends one request, never the bus, and every request has a
  deadline.

<!-- text: serial_485_wrapper-1 -->

**One exception stops the send queue for good (medium)**

**How likely:** after a fault: Klipper shuts down or restarts while a request waits. **You notice:** nothing on the RS485 bus
answers any more, and the command that asked never ends, until Klipper starts anew.

`send_queue_process` (279-285) runs `get_response(*args)` with no `try`. If that raises, the stock reactor catches it, logs
`[reactor timer traceback]: <e>`, and leaves the timer's `waketime` at `NEVER` (stock `reactor.py:163-172`), so the timer
never runs again. The entry stays queued (S `send_queue_process/get_response_raises`), and every later
`cmd_send_data_with_response` caller waits forever, because its `completion.wait()` has no timeout (268). `get_response`
raises after a good response when the pending entry is missing or empty (S `get_response/no_pending`, `/pending_empty_list`),
or when the wait itself raises (S `raw_send_wait_ack/wait_raises`). The normal flow always creates the pending entry first (S
`cmd_send_data_with_response/full_round_trip`). A confirmed trigger on the real stack is `klippy:shutdown` (or a firmware
restart) while a request waits for its reply: `disconnect` sets `serialqueue = None` and completes the attempt with `None`,
the next attempt calls `serial_485_queue_send(None, ...)`, cffi raises `TypeError: initializer for ctype 'struct
serial_485_queue *' must be a cdata pointer, not NoneType`, the timer dies with that traceback line, and the caller stays
blocked (`tests/recorded/serial_485_wrapper.pty.txt`, case `shutdown_in_flight`).

**Tried on a PC** with Creality's Klipper: a board stops while the printer homes, and in that moment homing asks a motor on
this cable. The question never ended, homing kept the lock for all commands, and `RESTART` had no effect in the minutes of
the run. The motors gave no answers at all in it, so the question stood open for longer than on a printer. How often the two
meet there is not known.

<!-- end of the text -->

**Whoever asks a board waits without a limit** (serial_485_wrapper-2)

- **What you see:** If the cable to CFS and motors stands still, a filament change or a motor check hangs, and only off and
  on helps.
- **When:** After a fault: the program part that sends has stopped.
- **Where:** [`serial_485_wrapper.py:240`](../../klipper/modules/serial_485_wrapper.py#L240)
- **How to mend it:** Give the wait a limit from the number of tries and their time (3 lines).
- **In a program of your own:** A request ends with an answer or an error after a known time, and the screen says which board
  is silent.

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="auto_addr_wrapper-4"></a>**A fifth box, or a replaced one, can get the number of another.** Switch printer and
  boxes off, connect four boxes at most, and switch them on again.
- <a name="auto_addr_wrapper-3"></a>**One error ends the search for boxes for good.** Switch the printer off and on when a
  box is not found.
- <a name="auto_addr_wrapper-1"></a>**The search for more boxes slows every answer of the box.**
- <a name="serial_485_wrapper-3"></a>**A late answer is taken for the answer to the next question.**
- <a name="serial_485_wrapper-4"></a>**One silent board makes all others wait.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A fifth box, or a replaced one, can get the number of another (auto_addr_wrapper-4)</summary>

- **What you see:** When all four numbers are taken, a new box gets none, or that of a box which is switched off just then.
  Its slots then stand for other filament.
- **When:** By hand: more than four different boxes on one printer.
- **Where:** `auto_addr_wrapper.py:277` in Creality's image, `auto_addr_wrapper.py:289` in Creality's image
- **How to mend it:** Say it on the screen and let the user choose the number (10 lines).
- **In a program of your own:** Boxes keep a name, slots belong to the box and not to its number.

</details>

<details><summary>One error ends the search for boxes for good (auto_addr_wrapper-3)</summary>

- **What you see:** No box is found or missed any more until the printer is switched off.
- **When:** After a fault: the configuration cannot be saved when a new box shows up, or an answer comes without data.
- **Where:** `auto_addr_wrapper.py:229` in Creality's image, `auto_addr_wrapper.py:699` in Creality's image
- **How to mend it:** Catch an error for each round (4 lines).
- **In a program of your own:** A background task that fails is started again and shows in the status.

</details>

<details><summary>The search for more boxes slows every answer of the box (auto_addr_wrapper-1)</summary>

- **What you see:** Each search blocks the cable to CFS and motors for a second: every two seconds while idle or paused,
  every ten seconds during a print. Questions to the box and the motors wait that long.
- **When:** Always, with one to three boxes.
- **Where:** `auto_addr_wrapper.py:583` in Creality's image, `auto_addr_wrapper.py:75` in Creality's image
- **How to mend it:** Search only after the start and on request, or answer other messages meanwhile (4 lines).
- **In a program of your own:** New boxes are found by a short question that does not hold the bus.

**The search is meant to be slower during a pause** (auto_addr_wrapper-2)

- **What you see:** It runs as often as when the printer is idle, because the word compared is wrong.
- **When:** Always, during a pause.
- **Where:** `auto_addr_wrapper.py:702` in Creality's image
- **How to mend it:** Compare with "paused" (1 line).
- **In a program of your own:** States are a fixed list that the compiler checks, not texts.

</details>

<details><summary>A late answer is taken for the answer to the next question (serial_485_wrapper-3)</summary>

- **What you see:** Only the board's address and the number of the command are compared. The state that is shown can be one
  question old.
- **When:** At times: a box or motor answers just after its time is over.
- **Where:** [`serial_485_wrapper.py:66`](../../klipper/modules/serial_485_wrapper.py#L66)
- **How to mend it:** Throw away what arrives between two tries, before the next one is sent (4 lines).
- **In a program of your own:** Number every request in the frame, so that an old answer is known as old.

</details>

<details><summary>One silent board makes all others wait (serial_485_wrapper-4)</summary>

- **What you see:** Everything on the cable to CFS and motors waits in one line. While one board does not answer, up to five
  tries long, no other board is asked.
- **When:** At times: a CFS that is switched off or slow.
- **Where:** [`serial_485_wrapper.py:252`](../../klipper/modules/serial_485_wrapper.py#L252),
  [`serial_485_wrapper.py:150`](../../klipper/modules/serial_485_wrapper.py#L150)
- **How to mend it:** Put urgent commands (stop, motor state) before questions about the state (15 lines).
- **In a program of your own:** Priorities on the bus: stop and motion first, state questions fill the gaps.

</details>

</details>

## Annoying, but the print goes on

- <a name="auto_addr_wrapper-5"></a>**Errors in the search for boxes are written nowhere.**
- <a name="serial_485_wrapper-5"></a>**The log is full of normal messages marked as warnings.** Export the log right after a
  fault, before it is overwritten.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Errors in the search for boxes are written nowhere (auto_addr_wrapper-5)</summary>

- **What you see:** Only a hidden switch in the configuration makes them visible.
- **When:** Always, after an error in the search.
- **Where:** `auto_addr_wrapper.py:442` in Creality's image
- **How to mend it:** Write errors always (2 lines).
- **In a program of your own:** Every error goes to the log once, with its place and what follows from it.

</details>

<details><summary>The log is full of normal messages marked as warnings (serial_485_wrapper-5)</summary>

- **What you see:** It gets several lines for each message to CFS and motors. Real warnings drown, and an older print is soon
  gone from the log.
- **When:** Always.
- **Where:** [`serial_485_wrapper.py:155`](../../klipper/modules/serial_485_wrapper.py#L155),
  [`serial_485_wrapper.py:179`](../../klipper/modules/serial_485_wrapper.py#L179)
- **How to mend it:** Write only errors, and count the rest (5 lines).
- **In a program of your own:** Counters for sent, repeated and lost messages in the status; a line in the log only for what
  went wrong.

<!-- text: serial_485_wrapper-5 -->

**Every normal response is logged as a WARNING (low)**

**How likely:** always. **You notice:** hundreds of WARNING lines in `klippy.log` that mean nothing.

With no handler registered, every awaited frame goes to `handle_default`, which logs `%sgot %s` at WARNING on the receive
thread (191; S `_bg_thread/awaited_frame`). The logs of a printer on an older firmware carry hundreds of these lines per
start.

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="serial_485_wrapper-6"></a>**At a stop only every other waiting message is thrown away.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>At a stop only every other waiting message is thrown away (serial_485_wrapper-6)</summary>

- **What you see:** The rest stays in the line.
- **When:** After a fault: a stop of the printer with several messages waiting.
- **Where:** [`serial_485_wrapper.py:210`](../../klipper/modules/serial_485_wrapper.py#L210)
- **How to mend it:** Empty the list at once (1 line).

<!-- text: serial_485_wrapper-6 -->

**`_shutdown` drops only every other queued request (low)**

**How likely:** after a fault: at a shutdown with requests in the queue. **You notice:** nothing.

Line 235 removes from `self.send_list` while line 234 iterates it, so `[a, b, c]` keeps `b` and `[a, b, c, d]` keeps `b` and
`d` (S `_shutdown/three_items`, `/four_items`).

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

`serial_485_wrapper` sends and waits, `auto_addr_wrapper` looks for boxes. What happens below them, at the port itself, is on
[the page about the queue](serial_485_queue.md). Creality ships both without source. Their copies here do the same on
purpose. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version. Line numbers are in Creality's
`serial_485_wrapper.py`; S and a name is a scenario in `tests/recorded/serial_485_wrapper.drive.txt`, D is
`notes/serial_485_wrapper.decode.md`.

<details><summary>More that was found, without a line in the list</summary>

**`disconnect` never completes the waiting consumers (medium)**

**How likely:** after a fault: Klipper shuts down or restarts while a request waits. **You notice:** a command that was
waiting never ends.

Line 126 clears `send_notifications`, then line 127 iterates `send_notifications.items()` again, so lines 127-129 never run;
line 132 then clears `pending_notifications` without completing the completions in it (D `Serialhdl_485_disconnect@00013924`
py 126-132, S `disconnect/all_set`). Consumers blocked in `cmd_send_data_with_response` (268) stay blocked. The `(key, list)`
shape of the dead loop matches `pending_notifications`, which is presumably what it was meant to walk.

**Broadcast replies keyed differently by sender and receiver (low, latent)**

**How likely:** not known. **You notice:** a request that gets no answer although the board sent one.

The sender uses the key `'' + '#cmd_160'` only for addresses `0xfc..0xfe` with command `0xa0` (254); the receive thread uses
it for any address with command `0xa0` (55). A request to another address with command `0xa0` never matches its reply and
runs out its retries (S `cmd_send_data_with_response/addr_fb_a0`, `_bg_thread/broadcast_a0`). Whether any consumer sends such
a request is not known.

**`is_exist_in_send_list` can never match a queued request (low, unused)**

**How likely:** never in stock. **You notice:** nothing.

It looks for a 4-tuple `(data, timeout, addr, cmd)` (294), but `cmd_send_data_with_response` queues 5-tuples with
`retries_en` (267), and it lacks the broadcast key case (S `is_exist_in_send_list/five_tuple_only`, `/broadcast`). No caller
in the stock tree.

**Registered handlers only see awaited frames (low, latent)**

**How likely:** never in stock. **You notice:** nothing.

Handler dispatch (70-72) sits inside `if notifications in self.send_notifications:` (65), so a frame nobody waits for is
dropped and never reaches a handler registered with `register_response` (S `_bg_thread/not_awaited`). No stock caller
registers a handler.

**`TIMEOUT_MAX` turns a long timeout into one 1 s attempt (low, possibly intended)**

**How likely:** always, for the requests to the CFS that ask for 3600 s. **You notice:** the request gives up after 1 s.

A `timeout` of 3600 or more gives one attempt (160) that waits 1 s (167) (S `get_response/timeout_max`, `/timeout_over_max`).
If 3600 was meant as "wait as long as it takes", it does the opposite.

</details>

<details><summary>Small improvements</summary>

- **Give the consumer wait a deadline.** `cmd_send_data_with_response` (268) waits with no timeout; with serial_485_wrapper-1
  and a disconnect it hangs for good. A deadline bounded by the request's retry budget would turn a hang into an error.
- **Guard the timer.** A `try` around each `get_response` in `send_queue_process`, removing the entry and completing its
  waiter with `None` on failure, keeps one bad request from stopping the bus.
- **Complete the pending waiters on disconnect** (walk `pending_notifications` at 127) and clear `send_list` there, so
  nothing is left for the timer after a reconnect.
- **Parse inside the `try` and check the frame** before handing it to `msgparser` - or skip `msgproto` for RS485 frames
  entirely (see the overhaul ideas).
- **Log normal responses at DEBUG**, or not at all, instead of a WARNING per frame on the receive thread (191).
- **Drop the dead or unused surface**: `stats` (no caller), `handle_callback` (never registered), both `register_response`
  methods (no caller), `is_exist_in_send_list` (cannot match). Kept here for parity only.
- **Delete empty `pending_notifications` lists** after the last pop (172); they stay forever today (S
  `cmd_send_data_with_response/full_round_trip`).
- **One key-building function.** The `'#addr_'`/`'#cmd_'` key is built three times (55-60, 254-260, 292-293) with different
  broadcast rules; one shared function fixes the broadcast mismatch.
- **`SERIAL_SEND_STR`** sends the parameter text as UTF-8 (247), not decoded hex, and a missing `STR` raises `AttributeError`
  (S `cmd_485_send_data/missing_str`); a clear G-code error and a hex form would make it usable for bus debugging.
- **Cosmetic log text**: `%s Starting serial connect` with the `'Serial_485: '` prefix prints two spaces (S
  `connect_uart/prefixed`); line 180 logs the raw `cmd` bytes while 166 and 168 log the hex string.
- **Redundant `add_object` in `__init__`**: `Serial_485_Wrapper.__init__` calls `printer.add_object('serial_485 serial485',
  self)` (`init.txt`), then klippy stores the same object under the same key once `load_config_prefix` returns
  (`klippy.py:127`). The only effect is that the object is reachable through `lookup_object` during the rest of its own
  `__init__`.
- **Stock line numbers in compiled tracebacks.** Compiled from `klipper/modules/serial_485_wrapper.py`, tracebacks name
  stock's frames and file but our line numbers (`klipper/deviations.md` 2). A build-time step that writes a generated copy
  with each statement on its stock line (from the `py_line` map in the decode) and compiles that copy would match the numbers
  too, while the source stays readable.

</details>

<details><summary>Ideas for a part of your own</summary>

Each idea names its target: native Klipper (upstreamable) or Rust (performance).

- **One request record instead of four structures** (native Klipper). Today a request lives in `send_list`,
  `pending_notifications` (consumer completion), `send_notifications` (attempt completion) and two completions, kept in step
  by key strings. One queue of request objects, each with its own completion, deadline and retry policy, completed directly
  by the receive path, removes the key strings, the leak and the disconnect bug.
- **Event-driven sending** (native Klipper). Replace the 10 ms polling timer (285) with a wake-up when a request is queued;
  idle CPU drops to zero and the first-byte latency loses up to 10 ms.
- **Parse and validate frames below Python** (Rust). Let the receive queue in `c_helper.so` hand up `(addr, cmd, status,
  payload)` after its CRC check, so Python never runs `msgproto` on RS485 frames and no frame shape can kill the receive
  thread.
- **A receive thread that survives any frame** (native Klipper). Latent stock bug: the receive thread runs `msgparser.parse`
  (67) outside every `try`, so an exception there ends it (S `_bg_thread/parse_raises`). Stock's `MessageParser.parse` takes
  frame byte 2 (LEN) as a one-byte msgid (`msgproto.py:284-291`): LEN 0 hits the `'#addr'` format and returns no `'#msg'` (S
  `/real_msgparser_len0`; the consumer then raises `KeyError: '#msg'`, S `cmd_send_data_with_response/no_msg_key`), and LEN 1
  hits `identify` and raises `Extra data at end of message` (S `/real_msgparser_len1`). Every other LEN gives `#unknown` with
  the whole frame, and `UnknownFormat.parse` cannot raise (`msgproto.py:219-223`; S `/real_msgparser`,
  `/real_msgparser_len80`, `/real_msgparser_lenff`). Stock's receive queue rejects a LEN below 3
  (`notes/protocol/msgblock_485.md`, receive check rule 4), so this is unreachable there; another program below it could
  reach it. Guard the parse and key the dispatch on the frame fields, not on msgproto's message table.
- **Subscriptions for unsolicited frames** (native Klipper). Deliver frames nobody waits for to handlers keyed by `(addr,
  cmd)`; the CFS and rack could then push state changes to the display software instead of being polled.
- **Typed results** (native Klipper). Return the payload or raise a typed error (timeout, bus down, bad frame) instead of
  `None` or the whole frame in `'#msg'`.
- **Priorities on the bus** (native Klipper). Motor frames from `box_wrapper` share the queue with RFID and status polls; a
  priority per request bounds the latency of motion-related frames.
- **One owner thread** (Rust). One IO thread owns the port, the queue and the retries, and completes requests through the
  reactor's async path; Python needs no lock and no cross-thread dict.
- **Counters instead of log lines** (native Klipper). Sent, retried, timed-out and malformed frames as counters in
  `get_status`, replacing the per-request INFO lines (166, 168) and the per-frame WARNING (191).

</details>
