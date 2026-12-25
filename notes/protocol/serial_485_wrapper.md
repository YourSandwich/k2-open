# RS485 transport (`serial_485_wrapper`)

You need this page when you replace `serial_485_wrapper` or use the RS485 bus from a module of your own. Begin with [RS485
bus](../../docs/rs485.md).

How the stock K2 Plus host (firmware `1.1.8.0`) exposes the RS485 bus of the CFS, the motor boards and the
other bus devices to the rest of klippy: configuration, the request API the other modules call, threading
and timing, and what reaches the log. Source of truth: the closed `extras/serial_485_wrapper.cpython-39.so`.

Everything here is confirmed off-hardware. "decode" refers to `notes/serial_485_wrapper.decode.md`; "S
`<name>`" to a scenario of `tests/klipper/serial_485_wrapper_scenarios.py` whose stock record is in
`tests/recorded/serial_485_wrapper.drive.txt`. Wire framing and the receive check are documented in
`notes/protocol/msgblock_485.md`, the C queue below this module in `notes/serial_485_queue.decode.md`. Stock
defects are listed in `notes/issues/serial_485_wrapper.md`; the ones a caller can hit are summarised below.

The file is byte-identical in `1.1.7.0` and `1.1.8.0`, so what was recorded on either holds for both.

## Configuration

```
[serial_485 serial485]
serial: /dev/ttyS5
baud: 230400
```

| Key | Type | Default | Notes |
|-----|------|---------|-------|
| `serial` | string | required | the tty; stock refuses to load without it (`key335`) |
| `baud` | int | `460800` | minimum `2400` (`key252` below it) |

Evidence: `tests/recorded/serial_485_wrapper.init.txt`; S
`Serial_485_Wrapper.__init__/missing_serial`, `/baud_below_min`. The values above are
stock `config/F008_CR0CN240319C13/box.cfg:1-3`, the variant the K2 Plus loads
(`notes/serial_485_wrapper.surface.md`).

- The section is loaded through `extras/serial_485.py` (`load_config_prefix`). The object
  is registered as `serial_485 <rest of the section name>`, and its `name` attribute is the
  last word of the section name: `serial485` above, `bus2` for `[serial_485 bus2]` (decode,
  `Serial_485_Wrapper.__init__`; S `/baud_and_name`).
- Construction registers the G-code `SERIAL_SEND_STR`, handlers for `klippy:connect`,
  `klippy:disconnect`, `klippy:shutdown` and `klippy:firmware_restart`, and a reactor
  timer `send_queue_process` starting at `NOW`. No webhook and no `get_status`
  (`init.txt`).
- Consumers find it with `printer.lookup_object("serial_485 serial485")`
  (`auto_addr_wrapper.py:165`, `belt_mdl.py:105`). `box_wrapper` and
  `filament_rack_wrapper` build the same name in their `find_objs`, which also names
  `_serial`; whether that is this object's attribute is settled by their own decodes
  (`surface.md`, cross-module contract).

## Sending a request: `cmd_send_data_with_response(data, timeout, retries_en=True)`

This is the only method any stock module calls (`surface.md`, cross-module contract). It
returns the device's reply frame, or `None`.

### Arguments

- `data`: the message without the head byte and the CRC, i.e. `addr, len, state, func,
  data...`, as `bytes` or a list of ints (S `/list_data`). The queue adds `0xF7` in front
  and the CRC at the end (`serial_485_queue.decode.md`, `command_event`). The caller
  supplies the `len` byte, and the CRC covers `len` bytes from it
  (`notes/protocol/msgblock_485.md`), so a wrong `len` yields a frame devices reject.
- `timeout`: seconds to wait for each attempt.
- `retries_en`: whether to retry (below).

`data` must be at least 4 items long, or the call raises `IndexError` before anything is
queued (S `/short_data`).

### What happens

1. The request key is built from `data[0]` (addr) and `data[3]` (func): `'#addr_<addr>'`
   + `'#cmd_<func>'`, both in decimal, e.g. `#addr_1#cmd_10`. For a broadcast (`func ==
   0xa0` and `0xfc <= addr <= 0xfe`) the addr part is empty: `#cmd_160` (S `/response`,
   `/broadcast_fe_a0`, `/addr_fc_a0`, `/addr_fb_a0`, `/addr_ff_a0`).
2. The caller's completion is appended to a per-key FIFO, and the request is appended to
   the send queue (S `/response`, `/pending_exists`).
3. The calling greenlet blocks on that completion. There is no overall deadline: it waits
   until the request's last attempt has finished (S `/full_round_trip`).
4. The reactor timer `send_queue_process` serves the send queue every 10 ms, all queued
   requests in order in one run (S `Serial_485_Wrapper.send_queue_process/two`). Each
   request runs its attempts (below) and then completes the first completion in its key's
   FIFO with the reply, or with `None`.
5. The result is the whole reply frame as `bytes`, from `0xF7` through the CRC (S
   `/response`, `/full_round_trip`), or `None` after a timeout, logged as
   `cmd_485_send_data_with_response timeout` (S `/timeout`).

### Attempts and timeouts

| `retries_en` | `timeout` | Attempts | Wait per attempt |
|--------------|-----------|----------|------------------|
| true | below 3600 | 5 | `timeout` |
| true | 3600 or more | 1 | 1 s |
| false | below 3600 | 1 | `timeout` |
| false | 3600 or more | 1 | 1 s |

Each attempt sends the frame again and waits for a reply with the request's key; the next
attempt starts as soon as one times out, with no pause in between (decode, `get_response`;
S `get_response/retries_exhausted`, `/second_try`, `/no_retries`, `/timeout_max`,
`/timeout_over_max`). So a request with retries occupies the bus for up to 5 x `timeout`,
and every request queued behind it waits that long too. `TIMEOUT_MAX` is the module
constant `3600`.

### Matching replies

The receive thread builds the same kind of key from each frame the queue hands up: the
frame's addr and func bytes, with an empty addr part whenever `func == 0xa0`, at any
address (decode, `_bg_thread`; S `_bg_thread/broadcast_a0`). A frame whose key no
attempt is waiting for is dropped (S `_bg_thread/not_awaited`). A matching frame
completes the waiting attempt. Two requests with the same key are answered in the order
they were queued.

### Who stock calls it with

| Caller | `timeout` | `retries_en` |
|--------|-----------|--------------|
| `auto_addr_wrapper.py:468` | `0.05`, `0.1` or `1.0` s (`:70-78`) | `False` |
| `belt_mdl.py:592` | `1` s | default (`True`) |
| `filament_rack_wrapper` (`send_data`) | `0.5` s | default (`True`) |
| `box_wrapper` (`send_data`) | per command from `cmd_timeout`: `2`, `15`, `150` or `3600` s, and `2` or `popcount(mask) * 300` s for `SET_PRE_LOADING`; `BOX_SEND_DATA`'s `TIMEOUT` (1-120 s, default 5); `BOX_COMMUNICATION_TEST`'s `TIMEOUT` (0.0-1.0 s, default 0.1) | default (`True`) |
| `box_wrapper` (`motor_send_data`) | the caller's | the caller's: `motor_control_wrapper`, its only caller, passes `False` |

Evidence: `serial_485_queue.decode.md`, timing table; `surface.md`, cross-module contract;
`filament_rack_wrapper.decode.md`, RS485 request; `notes/protocol/box_wrapper.md`, "The box bus" and "G-code
commands"; `notes/protocol/motor_control_wrapper.md`, "Motors 1-4: through `box`".

### Finding the CFS boxes: `A0` to `A3`

Four commands do not belong to the CFS module. Klipper's open file `auto_addr_wrapper.py` sends them to give each CFS box an
address and to see whether it is still there. They go out all the time, also when no box is connected. `state` is `00` in
all of them, and each is sent once, without a second attempt (`retries_en=False`).

| `func` | Name | Goes to | Data | Waits |
|---|---|---|---|---|
| `A1` | GET_SLAVE_INFO | `FE`, all CFS boxes without an address | `FE FE` | 1.0 s |
| `A0` | SET_SLAVE_ADDR | `FE` | the new address, then the box's 12-byte number | 0.05 s |
| `A3` | GET_ADDR_TABLE | `01` to `04` | none | 0.05 s |
| `A2` | ONLINE_CHECK | an address that was given out | none | 0.1 s |

**The answer** has the same data for all four: one byte type (`01` CFS, `0A` CFS-Pro), one byte mode (`00` its program runs,
`01` it is in its bootloader), and the 12-byte number of its chip. A CFS answers `A0` three times, and already from the new address:
that is why a reply to `A0` is matched without its address (above). A box that has an address does not answer `A1`.

**At the start**, after `auto_addr:start` from the motor module, or at `klippy:ready` without `[motor_control] switch: 1`:

1. Boxes known from the last time, by their numbers in `[auto_addr] mb_addr_table_uniids` of `printer.cfg`, get their old address
   again with `A0`, in up to two rounds.
2. `A3` goes to each of the four addresses that is not taken, in two rounds. So a missing box costs two waits.

**Then, for as long as Klipper runs**, one round after another:

1. `A1`, unless all four addresses are taken. With fewer than four boxes nobody answers it, and the bus is held for a full second.
   A new box gets the next free address with `A0`.
2. `A2` to each address that was ever given out. After four unanswered ones in a row the box counts as gone; one answer brings it back.
3. If a box reported that it is in its bootloader: `0B` with data `01` to `FF`, which starts its program.
4. A pause of 1 s, or 10 s while a file prints. During a pause of the print it is 1 s: the code compares with `pause`, and Klipper's word
   is `paused`.

Examples: `F7 FE 05 00 A1 FE FE F8` looks for new boxes, `F7 01 03 00 A2 DA` asks box 1 whether it is there, `F7 01 03 00 A3 DD` asks
address `01` who it is.

Only CFS boxes are searched this way. The file has tables for motors and belt boards too, but they are commented out; the motor
module gives the motors their addresses itself ([motor_control_wrapper](motor_control_wrapper.md)).

Evidence: `auto_addr_wrapper.py:33-78`, `:163-183`, `:327-439`, `:479-500`, `:515-613`, `:650-659`, `:699-729`; the box's side:
`notes/boards/cfs0_153.md` and `cfs6_000.md`, "Addressing" and the table of commands (read from the firmware).

## Threads and timing

| Path | Runs on | When |
|------|---------|------|
| request call | the caller's greenlet | blocks until the request completes |
| `send_queue_process` | reactor timer, main greenlet | every 10 ms after its last run |
| attempt wait | reactor completion | up to `timeout` per attempt |
| receive | own OS thread, renices itself to `-20` | per frame the queue hands up |

The C queue holds one received frame at a time, and a second frame overwrites it, so the
receive thread has to pull each frame before the next one arrives
(`serial_485_queue.decode.md`, `handle_message`). Evidence for the rest: decode, concurrency
and budget summary.

## G-code

`SERIAL_SEND_STR STR=<text>` sends the UTF-8 bytes of `<text>` as the message: `STR=AB01`
puts `F7 41 42 30 31 <crc>` on the wire, not decoded hex (S
`Serial_485_Wrapper.cmd_485_send_data/str`, `/unicode`; framing in
`serial_485_queue.decode.md`). It does not wait for a reply. Without `STR` the command
fails with an internal error (`AttributeError`, S `/missing_str`).

## Lifecycle

- `klippy:connect`: logs `Serial_485:  Starting serial connect` (two spaces), opens the
  port with pyserial (`baudrate=<baud>`, `timeout=0`, `exclusive=True`, `rts=True`), starts
  the C queue (`serial_fd_type` `b'4'`, which the queue treats like the default) and the
  receive thread. If the port cannot be opened (`OSError`, `IOError`,
  `serial.SerialException`) it logs `Serial_485: Unable to open serial port: <error>` and
  retries every 5 s; more than 50 s after the first try it raises `Unable to connect
  serial_485` (decode, `connect_uart`; S `connect_uart/*`).
- `klippy:disconnect`: stops the C queue, joins the receive thread, closes the port, and
  completes every attempt in flight with `None`. Callers blocked in
  `cmd_send_data_with_response` are not woken (a stock defect, below) (S
  `disconnect/all_set`).
- `klippy:shutdown` and `klippy:firmware_restart`: removes queued requests from the send
  queue (every other one, a stock defect), then disconnects (S `_shutdown/three_items`).

## Log lines

| Level | Text | When |
|-------|------|------|
| INFO | `serial_485: self.name: <name>` | load |
| INFO | `Serial_485:  Starting serial connect` | connect |
| WARNING | `Serial_485: Unable to open serial port: <error>` | each failed open |
| INFO | `Serial_485: current nice = <n>` or `Serial_485: nice process failed` | receive thread start |
| INFO | `retries = <n>, cmd = <hex bytes>` | each attempt; `n` counts down from 4 (or 0) |
| INFO | `cmd[<hex bytes>] get response or timeout` | after each attempt |
| WARNING | `do not get response, retries = <n>, cmd = <bytes repr>` | each failed attempt but the last |
| WARNING | `Serial_485: got <params>` | every awaited reply (no stock caller registers a handler) |
| INFO | `cmd_485_send_data_with_response params: <hex bytes>` | each reply returned |
| INFO | `cmd_485_send_data_with_response timeout` | each request that ends in `None` |
| ERROR | `Serial_485: Exception in serial callback` + traceback | a handler raised |
| INFO | `gcmd = <command>` | each `SERIAL_SEND_STR` |

`<hex bytes>` is Python's `hex()` of each byte, space-separated (`0x1 0x3 0x0 0xa`).
Evidence: S records of the scenarios cited above. The caller field of these lines in
`klippy.log` shows the nearest Python frame, e.g. `[threading:run:910]` for the receive
thread (`klipper/deviations.md` 3).

## Other members (no stock caller)

`register_response(cb, addr_key, cmd_key)` registers a handler on the receive thread,
but handlers only ever see frames an attempt is waiting for (S
`_bg_thread/handler_registered`, `/not_awaited`). `handle_callback`, `stats`,
`add_send_data`, `remove_send_data` and `is_exist_in_send_list` exist with the
behaviour in the decode; `is_exist_in_send_list` never finds a request queued by
`cmd_send_data_with_response` (S `/five_tuple_only`). No stock module calls any of them
(`surface.md`, cross-module contract).

## Stock defects a caller can hit

From `notes/issues/serial_485_wrapper.md`:

- One exception while serving a request stops the send timer for good; every later
  request then blocks forever. `klippy:shutdown` while a request waits for its reply does
  exactly that (`tests/recorded/serial_485_wrapper.pty.txt`, case
  `shutdown_in_flight`).
- `klippy:disconnect` does not wake callers blocked in `cmd_send_data_with_response`.
- A request with `func == 0xa0` to an address outside `0xfc..0xfe` never matches its
  reply and runs out its attempts.
- Every reply logs a WARNING line on the receive thread.
- A `timeout` of 3600 or more means one 1 s attempt.

## Needs live confirmation

- The renice to `-20` on the printer (the `current nice` or `nice process failed` line).
- Absolute timing on the T113: the timer period, reply latency against the callers'
  timeouts, and the CPU cost per frame.
- Which address and func a device answers a broadcast with.
- That pyserial with `exclusive=True` and `rts=True` opens the real port.
