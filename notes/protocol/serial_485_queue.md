# Host RS485 transport (`serial_485_queue`)

You need this page when you replace the object that writes to and reads from the RS485 bus. In plain words that is on [RS485
bus](../../docs/rs485.md).

How the stock K2 Plus host (firmware `1.1.8.0`) sends and receives RS485 frames for
`serial_485_wrapper`: the closed `serial_485_queue` object inside the stock `c_helper.so`.
Frame layout and the receive check are in `notes/protocol/msgblock_485.md`.

Everything here is confirmed off-hardware. "decode" refers to `notes/serial_485_queue.decode.md`;
a "step" is a named step of the differential test `tests/klipper/serial_485_queue_diff.sh`, which
drives stock `c_helper.so` over a pty pair exactly as `Serialhdl_485` does.

The code of this object is the same in `1.1.7.0` and `1.1.8.0`; the two files differ only in debug and link-time data.

## Sending

The caller hands over the message without head and CRC: `addr, len, state,
func, data`. The queue writes `0xF7`, the message, then a CRC-8
(`notes/protocol/msgblock_485.md`) computed over `len` bytes starting at the
message's own `len` byte, and placed right after the message. With a consistent
`len` byte (message length minus one) that is the standard frame:
`01 03 10 20` goes out as `f7 01 03 10 20 0a` (step "send 4 bytes").

The queue does not check the `len` byte. With an inconsistent one the CRC covers
whatever the buffer holds, zero-filled: `04 0a 01 02` goes out as
`f7 04 0a 01 02 c6`, and an empty message as `f7 00` (steps "send 4 bytes",
"send 0 bytes").

Only one message waits to be sent: a second send before the first is written
replaces it (decode, `serial_485_queue_send`). Each frame is one `write()` on the
background thread; a short write is not retried (decode, `command_event`).

## Receiving

Received bytes collect in a 4096-byte buffer, and after every read the buffer is
run through the receive check of `notes/protocol/msgblock_485.md` until it asks
for more data. A valid frame is handed to the caller whole, head and CRC
included (step "whole frame"). Frames split across reads, or preceded by
garbage, arrive the same way (steps "frame in two chunks", "garbage before a
frame").

Only one received frame waits for the caller: if two frames are handed over
before the caller takes one, the first is lost (step "two frames handled before
a pull", where only `f7 04 03 00 02 b3` is delivered).

When a discard leaves the receiver out of sync and the next read starts with a
head byte, that frame is handed over only after the following read arrives
(steps "frame while need_sync" and "next byte").

The caller's `serial_485_queue_pull` blocks until a frame arrives or the queue
shuts down; there is no timeout at this layer. Timeouts and retries belong to
`serial_485_wrapper` (decode, timing table).

## Logging

The receive check logs at ERROR level through klippy's logging, and the queue
runs it once more on an empty buffer after every read that ends on a frame
boundary. So every such read adds a `buf_len = 0x0` ERROR line to
`klippy.log`; reads that end inside a frame, and discards, add one line per
buffered byte (decode, `input_event`; all steps).

## Statistics and shutdown

`serial_485_queue_get_stats` reports `bytes_write=<n> bytes_read=<n>
bytes_invalid=<n>`: bytes handed to `write()` (counted even if the write fails),
bytes of valid frames received, and bytes discarded (after the receive steps:
`bytes_write=539 bytes_read=84 bytes_invalid=18`).

`serial_485_queue_exit` stops the background thread and a waiting pull returns
with length -1 (step "exit"). End of file on the port (`Got EOF when reading from
device`, step "device closed") or any read error stops the queue for good in the
same way.

## Needs live confirmation

- How reads split frames at 230400 baud on the printer's UART, which decides how
  many ERROR lines a frame costs beyond the `buf_len = 0x0` one.
- The effect of the background thread's `nice(-20)` (it fails in the test
  container for stock and ours alike).
- Device-side timing and behaviour on the bus.
