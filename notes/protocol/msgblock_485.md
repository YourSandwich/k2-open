# RS485 frame format and receive check (`msgblock_485`)

You need this page when you write a program that talks on the RS485 bus. In short it is on [RS485 bus](../../docs/rs485.md).

How the stock K2 Plus host (firmware `1.1.8.0`) frames RS485 messages on the CFS/motor bus and decides whether
received bytes form a valid frame. Source of truth: the closed `msgblock_485` object inside the stock `c_helper.so`.

Everything here is confirmed off-hardware. "decode" refers to
`notes/msgblock_485.decode.md`. A "case" is a numbered case of the differential test
(`tests/klipper/msgblock_485_diff.sh`), where stock `c_helper.so` produced the cited result.

Scope: the frame layout, the CRC and the host's receive check. How the host
builds and sends frames (`serial_485_queue`) and what the payload bytes mean
for each device are documented with those modules.

The code of this object is the same in `1.1.7.0` and `1.1.8.0`; the two files differ only
in debug and link-time data.

## Frame layout

| Offset | Field | Notes |
|--------|-------|-------|
| 0 | head | always `0xF7` |
| 1 | addr | device address; not covered by the CRC |
| 2 | len | number of bytes after this one, CRC included; at least 3 |
| 3 | state | |
| 4 | func | also called cmd |
| 5 .. len + 1 | data | may be empty |
| len + 2 | crc | CRC-8 over offsets 2 .. len + 1 |

A frame is `len + 3` bytes: 6 at minimum, 258 at most (`len` is one byte).
Evidence: decode, table rows 3-7 and the frame note; cases 273 (6-byte frame)
and 276 (258-byte frame). The receive check interprets only head, len and crc. The
names `state` and `func` (cmd) for offsets 3 and 4 come from the stock header
`msgblock_485.h` and from `serial_485_wrapper`'s constants `STATE_POS = 3`,
`CMD_POS = 4`, `DATA_POS = 5` (`tests/recorded/serial_485_wrapper.surface.txt`).

## CRC-8

| Parameter | Value |
|-----------|-------|
| Width | 8 |
| Polynomial | `0x07` |
| Initial value | `0x00` |
| Reflect in / out | no / no |
| Final XOR | `0x00` |
| Check (`"123456789"`) | `0xF4` |

This is the CRC-8/SMBUS parameter set. It covers the `len` byte through the last
data byte; head and addr are not covered. Evidence: decode, `msgblock_485_crc8`;
the check value is case 0.

Bit-by-bit, for each covered byte: `crc ^= byte`, then 8 times: if the top bit is
set, `crc = (crc << 1) ^ 0x07`, otherwise `crc = crc << 1`, keeping 8 bits.

Example: `F7 01 03 00 0A 8B` is a valid 6-byte frame for addr `0x01`. Its CRC
`0x8B` covers `03 00 0A`; stock accepts it as one 6-byte frame (case 273).

## Receive check

The check takes the bytes received so far and a `need_sync` flag; the host's
receive queue holds both (`notes/serial_485_queue.surface.md`). It
answers in one of three ways: a frame of `n` bytes starts at the buffer start,
wait for more bytes, or discard `n` bytes. What the queue then does with the
answer is documented with `serial_485_queue`. Evidence for every rule below:
decode, the path table; cases as noted.

1. Fewer than 6 bytes buffered: wait. Nothing is discarded, even with
   `need_sync` set.
2. `need_sync` set: resynchronise (rule 6), searching from the first byte.
3. First byte not `0xF7`: resynchronise, searching from the first byte.
4. `len` below 3: resynchronise, searching from the second byte.
5. Fewer than `len + 3` bytes buffered: wait (case 277, one byte short).
   Otherwise, if the CRC matches, the answer is a frame of `len + 3` bytes;
   bytes after it are not part of the answer (case 274: 9 bytes buffered, frame
   of 6). If the CRC does not match: resynchronise, searching from the second
   byte (case 303).
6. Resynchronise: find the first `0xF7` from the search start. If found, the
   answer is to discard everything before it, and `need_sync` is cleared (case
   304: discard 7). If none is found, the answer is to discard the whole buffer,
   and `need_sync` is set (case 303: discard 7).

The discard count is always measured from the start of the buffer. Because the
search after a bad `len` or a bad CRC starts at the second byte, an `0xF7` in the
addr field becomes the next candidate head (case 305: addr `0xF7`, discard 1).
`need_sync` set while the buffer already starts with `0xF7` discards nothing and
clears the flag (decode, path 2).

Example of a rejected frame: `F7 03 04 00 01 02 42` carries CRC `0x42` where
`0x43` is correct. Stock logs `crc = 0x43, msgcrc8 = 0x42, buf_len = 0x7`,
discards all 7 bytes and sets `need_sync` (case 303).

## Log output

Every rejection and every wait is logged at `ERROR` level in `klippy.log`
through stock's `klippy/chelper/__init__.py:311-312`, together with `buf[i] = 0x..` lines
for the buffered bytes; an accepted frame logs nothing. The exact message texts are listed in the decode. Seeing
them in a log does not necessarily mean a fault: a short or incomplete buffer
also logs (`notes/issues/serial_485_queue.md`).

## Needs live confirmation

Nothing. The check is a pure function of its inputs, confirmed against stock on
706 cases.
