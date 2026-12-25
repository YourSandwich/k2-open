# mcu_util_485: behaviour

You need this page when you write a tool of your own that flashes a board on the RS485 bus. The tool itself is on [Flashing
tools](../programs/flash_tools.md).

How stock `1.1.7.0` `/usr/bin/mcu_util_485` finds, addresses and flashes the boards on the RS485 bus (motors,
belt tensioners, RFID, CFS): every frame, the update sequence, its retries and how it decides success.

Evidence:

- **peer**: recorded runs of stock `mcu_util_485 -i /dev/ttyS5 -d /tmp/F008 -b
  230400 [...]` in the stock root filesystem against a model of the bus on
  `/dev/ttyS5` (the harness and the recordings are not published). The bus's
  nodes and their replies are declared inputs (`K2_FLASH_PEER`), written from the
  decode below. The firmware tree mounted at `/tmp` is synthetic (`K2_FLASH_FW`):
  the stock file names, our own bytes, our own `version.json`. Two full runs were
  byte-identical, with the wall-clock stamps and `update cost time` masked. A
  case is cited by what its nodes declare. The model's own rules, also declared:
  a node replies only when addressed by its class broadcast or its own address;
  versions are sent as a 25-byte field, NUL-padded; an idle bootloader ignores
  `F0` frames longer than one byte; a scripted reply (`script`) means the node
  did not act on that frame; replies go out one frame per write, 20 ms apart.
- **cli**: the same against a silent bus.
- **static**: `DecompileAll.java` with the reply handlers seeded (`0x11eac
  0x12894 0x125b4 0x12ad4`), annotated with `elf_pool_annotate.py`, plus r2
  for the instructions cited. Functions: `0x11678` main, `0x14a08` the update
  thread, `0x148a4` send-and-wait, `0x14744` the wait, `0x12414` the receive
  thread, `0x11eac`/`0x12ad4`/`0x12894`/`0x125b4` the `0xF0`/`0xA1`/`0xA0`/
  `0xA2` reply handlers, `0x13bac` image selection, `0x1312c` directory scan,
  `0x1380c` version compare, `0x134ec` the `-j` lookup, `0x13f0c` the
  version-file writer, `0x16374` the frame check, `0x16c08` the queue's
  input, `0x171e8` its pull.

Runtime and static agree on every point below unless stated.

## Frames

The RS485 frame of `notes/protocol/msgblock_485.md`: `F7`, addr, len, state,
func, data, CRC-8 (poly `0x07`) over len..data. The tool always sends state
0. `0x148a4` builds `[addr, n + 3, 0, func, data]` and hands it to the tool's
own copy of the RS485 queue, which adds `F7` and the CRC (peer: every `rx`
frame; `devices.frame485` rebuilds them byte for byte).

| Func | To | Host data | Reply data | Use |
|------|----|-----------|------------|-----|
| `0B` | `FF` | `00` | none expected | `-c`: a board in its app goes into its bootloader (seen on a unit's warm motor boards); the rest is open (`notes/protocol/flashing.md`, "Needs live confirmation") |
| `A1` | the class broadcast | the broadcast twice: `FD FD`, `FC FC`, `FB FB` or `FE FE` | `type, mode, uniid[12]` | discovery |
| `A0` | the class broadcast | `addr, uniid[12]` | `type, mode, uniid[12]`, from the new address | addressing |
| `F0` | the device | subcommand, or a length, or a data block | see below | bootloader commands |

- Device types (`.rodata` `0x178c0`): 1 `cfs`, 2 `motor`, 3 `belt`, 4
  `rfid`, 10 `cfs_pro`. Modes (`0x178f0`): 0 `unknown`, 1 `boot`, 2 `app`;
  3 or more prints `(null)`. Class broadcasts: CFS and CFS-Pro `FE`, motor `FD`, belt `FC`,
  RFID `FB`. klippy's `auto_addr_wrapper.py:27-48` names the same broadcasts
  and types 1, 2, 3, 10, but has no RFID, calls mode 0 `app` and 1 `loader`,
  and sends `0B` with data `01` (`:500`), not `00`.
- `F0` subcommands while the device is idle: `00` version (reply: 25
  bytes), `03` sector size (reply: 1 byte), `06` erase private flash, CFS
  only (reply: a status byte), `01` update request (reply `75`), `02` start
  app (reply `75`). After the request, the next `F0` frame carries the image
  length as 4 bytes LE, and the ones after it carry raw image data, each
  answered by a status byte: `75` (ACK) for a block, `20` (DONE) for the
  last.
- Reply status names (`0x11e48`): `75` ACK, `20` DONE, `1F` NACK, `21` FAIL,
  `FF` NONE.

## The update run

`0x14a08` runs these phases in order. The phase number (`.rodata`
`0x17848`, names in brackets) also tells the receive thread how to read a
reply.

1. **Discovery** (`get_salve_info`). For each class, `send ADDR_<class>`,
   `A1` to its broadcast, wait 1000 ms, sleep 1 s, then count that class's
   devices in the list:

   | Class | Broadcast | Tries | Stop when |
   |-------|-----------|-------|-----------|
   | motor | `FD` | 3 | 4 motors, `found all motors` |
   | belt | `FC` | 3 | 2 belts, `found all belts` |
   | RFID | `FB` | 1, wait then 0.5 s | - |
   | CFS | `FE` | 3 | 4 of type 1 or 10, `found all CFS` |

   Every `A1` reply is added to the device list (address, type, mode,
   uniid), except a repeat of a known `(type, uniid)`, which prints
   `duplicate uuid, skip!`. In this phase the wait is never released, so
   `send msg timeout` follows every discovery send even when devices answer
   (peer: every case).
2. **Addressing** (`set_salve_addr`). Walking the list in discovery order:
   CFS and CFS-Pro always get the next address from `01`, RFID from `11`.
   Belts from `23` only while still at `FC`, motors from `85` only while
   still at `FD`. A motor or belt elsewhere keeps the address it answered
   from. A device of any other type gets address 0 and drops out of every
   later phase (`0x14fb4`-`0x14fc4`, `0x150ec`-`0x150f4`). `A0`
   waits 1500 ms; CFS get two tries, the others one. Success prints `addr:
   [..], dev: .., mode: ..` (whatever the verbosity) and `set slave address
   [..] success!`. Failure prints `set slave address [..] failed, retry
   remain:..` before a second try, or `... failed` at the end, and sets the
   device's address to 0, which drops it from every later phase. The
   `retry remain:%d` count is never passed to `printf`, so it prints a stale
   stack word: `1090881175` in the recording. Another run of the same
   cases printed `0`, so the value is not stable even under qemu (peer: CFS
   `addr=[None]`, `[None, None]`; klipper/deviations.md 8).
   A device that failed both tries does not consume an address: the next one
   gets it.
3. **Version** (`get_version`): `F0 00` to every device with address
   `01`-`F0`, 500 ms, three tries (`get version from slave [..] failed, <n>,
   retry...`). The reply's 25 bytes become the device's current version
   (`slave [..], fw.cur_ver: ..`).
4. **Sector size** (`get_sector_size`): `F0 03`, the same way.
5. **Erase** (`erase_flash`): `F0 06` to CFS and CFS-Pro only. The reply is
   logged as `state: erase_flash, get <status>`.
6. **Selection** (`0x13bac`), per device in boot mode with address
   `01`-`EF`; see below. Prints `slave [..], force: <0|1>, update:
   <none|need>`.
7. **Update**, per device marked `need`: `slave [..] old version: ..,
   will update: ..`, then `F0 01`, the length, the data blocks, three tries
   each on silence. Afterwards the phase must be `update_end` (the device
   sent `20`). Otherwise the tool prints `update fw bin fail!` and the
   device's status is `fail`. Then `update cost time: <ms> ms`.
8. **Start** (`start_app`): `F0 02` to every device with address `01`-`F0`
   whose status is not `fail`, three tries. On `75` the status becomes `ok`
   if it was `need`, else `done`, and an updated device's current version
   is overwritten with the new one. Prints `addr [..] dev [..], update: ..`.
   Without a `75`: `startup app failed!`, status `fail`.
9. Write `/tmp/.485_mcu_version`.

With `-c` the run is only `0B` to `FF` with data `00`, a 100 ms wait (always
`send msg timeout`, as `0B` has no reply handler) and a 1 s sleep.

## What counts as an answer

- The receive thread (`0x12414`) pulls one frame at a time and calls the
  handler for its func (`.data` `0x2a008`: `A1`, `A0`, `A2`, `F0`). Then,
  except in discovery, it posts the one semaphore the sender waits on
  (`0x14744`: `sem_trywait` every 1 ms against `CLOCK_MONOTONIC_RAW`).
- So any frame with a handled func ends the current wait: a NAK, a reply
  from another device, or a late reply to an earlier command. The sender
  re-sends only on silence. Whether a step worked is judged once, at the
  end, from the phase the `F0` handler reached.
- The `F0` handler (`0x11eac`) finds the device by the reply's address and,
  by phase: stores the version or the sector byte; logs the erase status;
  moves `update_request` to `app_len` and `app_len` to `app_data` on `75`;
  moves `app_data` to `update_end` on `20`; moves `start_app` to `app_run` on
  `75`. Any other byte is logged (`get <status>, state: <phase>`, `get
  <status>`, `get start_app <status>`) and changes nothing.
- The semaphore is never drained, so a post nobody waited for releases the
  next wait at once. *Static only*: the bus model never answers late.
- In practice: a NACK (`1F`) to the update request is logged as `get NACK,
  state: update_request`, and the tool sends the length and the data anyway.
  It gives up on each only after three silences, then reports `update fw bin
  fail!` (peer `request=['1f']`, the node ignoring what follows). A `21`
  (FAIL) to a data block is logged as `get FAIL`, and the next block goes out
  as if it were acked. The update fails only because the device never sends
  `20` (peer `data=['21']`).

## Block size

The device's sector byte `s`, signed (`ldrsb`, `0x15560`), gives the data
block. Negative `s`: `252 * s` truncated to 8 bits, which is `-4 * s & 0xff`
(`rsb r1, r1, r1, lsl #6`, `lsl #2`, `uxtb`, `0x15858-0x15860`). Positive
`s`: 0 (`mov r5, #0`, `0x1556c`), consistent with `s * 1024` stored in a
byte. Zero: `invalid sector size!`. The read is `__read_chk(fd, buf, size,
0xff)`:

| `s` | Block | Outcome | Evidence |
|-----|-------|---------|----------|
| `E0` (-32) | 128 bytes | ok | peer default |
| `C1` (-63) | 252 bytes, the largest | ok | peer `sector` `0xc1` |
| `C0` (-64) | 256 & `FF` = 0: nothing is sent | `update fw bin fail!` | peer `sector` `0xc0` |
| `01`-`7F` | 0: nothing is sent | `update fw bin fail!` | peer `sector` `0x02` |
| `00` | `invalid sector size!`, the data phase is skipped, the status stays `need` | the start marks it **`ok`**, with the new version | peer `sector` 0 |

## Image selection (`0x13bac`)

Only devices in **boot mode** with an address of `01`-`EF` are considered.
Devices running their app are never flashed, and are left out of
`/tmp/.485_mcu_version`.

1. The current version needs `_` at 0-based offsets 4 and 8, or the tool prints
   `invalid version: ..` and marks the device `none` (peer: motor
   `mot0x021_C30-...`).
2. The scan directory is `dirname(<dir>)/cfs` for CFS and CFS-Pro, and
   `<dir>/<type name>` for the others (`motor`, `belt`, `rfid`). The filter
   is the first 12 characters of the current version: a file matches if its
   name starts with them and not with `.` (`0x123b8`). The scan uses
   `versionsort`. Exactly one match is required, or the tool prints `we
   should keep only one firmware file for <filter> board!` plus `file
   list[<i>]: <name>` for each match, and marks the device `none` (peer:
   motor `mot9_...`; tree `two_images`).
3. The new version is the matching file name, first 25 characters.
4. Unless `-f`: should it update (`0x1380c`)?
   - motor, belt, RFID: when offsets 18-24 of the two versions differ, as
     strings. A downgrade updates too.
   - CFS and CFS-Pro: when the current version is 13 characters (no app), or
     its app part is `000_000`. Otherwise it reads `dirname(<dir>)/cfs/version.json`
     and, for the entry whose `boot_ver` the version starts with (12
     characters), compares `atoi(app +5) * 1000 + atoi(app +9)`, printing
     `cur_ver[<n>] - ..` and `req_ver[<n>] - ..`, and updates only if the
     current number is lower. If `version.json` is missing, it never updates.
5. `-j <file>`: instead of steps 1-4, a CFS or CFS-Pro device whose uniid,
   printed as `xx xx ... xx`, appears as a `uuid` in the file's `CFSs`
   list gets that entry's `fw` path, whatever the versions. Every other
   device, every motor, belt and RFID included, is marked `none` (peer trees
   `json_one`, `json_none`). The new version is the first 25 characters of
   the path's basename, taken only if the basename is longer than 25. With a
   shorter name it stays empty, so after the start the device shows `ok` with
   its old version (static `0x134ec`).
6. The file is opened (`open file .. failed!` marks it `none`) and the device
   marked `need`.

Both JSON files are read with json-c 0.14's `json_object_from_file`, which is
lenient. It accepts trailing data after the first value, `/* */` comments,
trailing commas in objects and arrays, single-quoted strings and concatenated
values (the first wins). It rejects a `//` comment that runs to end of file
without a newline. Evidence: cli `-c -j` with `K2_FLASH_FW=json_<form>`
(accepted forms reach the broadcast, rejected ones print `open json file
failed!`); peer CFS at 148 with tree `vj_lenient` (updated) and
`vj_eof_comment` (not updated).

## `/tmp/.485_mcu_version`

`json_object_to_file_ext(..., JSON_C_TO_STRING_PRETTY)`: two-space
indentation, `"key":value` with no space, no trailing newline. Four arrays in
this order, `Motors`, `Belts`, `RFIDs`, `CFSs` (types 1 and 10), each entry
`{"uuid": "xx xx ...", "version": <current version>, "update":
<status>, "addr": "<hex>"}`, for boot-mode devices with address `01`-`EF`
only. The status is one of `unknown`, `none`, `need`, `done`, `ok`,
`fail` (`.rodata` `0x17908`).

## The receive path

The tool links its own copy of the RS485 queue and frame check, not
`c_helper.so`'s. Two differences matter:

- **One receive slot.** As in `c_helper.so`
  (`notes/serial_485_queue.decode.md`), a frame handed to the
  queue replaces the one waiting there, unfreed (`0x16c08`). Frames that
  arrive in the same read leave only the last. Observed outside the
  recording, since the outcome depends on how the reads fall: four motors
  answering one broadcast in a single write (`gap` 0) left one motor found
  in one run and two in another. The other motors were never addressed or
  updated.
- **The frame check waits too little.** `0x167d0` (`cmp r5, r2; ble`) runs
  the CRC as soon as the buffer holds `len` bytes, where
  `msgblock_485_check` waits for `len + 3`. A 31-byte version reply whose
  last 3 bytes come in a second write is checked at 28 bytes against a stale
  byte (`crc = 0x4d, msgcrc8 = 0x0, buf_len = 0x1c`) and discarded. The tail
  is then dropped as garbage, so the read fails on every try. With the last
  4 bytes held back instead, the tool waits and accepts the frame (peer
  `split` 3, 4).

Its log lines are those of `msgblock_485_check`
(`notes/protocol/msgblock_485.md`), printed with the timestamp prefix, except
that the discard line prints the raw pointers `next_head = %p, head = %p,
buf = %p` instead of `Discard bytes until next HEAD found`. The pointer
values are stable under qemu (heap `0x2c1e4`) but not on hardware. A bad CRC
is logged with the whole buffer, the frame is dropped, and the wait runs
out (peer: motor `version` reply with a corrupted CRC). The background thread
does not `nice(-20)`.

## Timing

| What | Value | Evidence |
|------|-------|----------|
| discovery wait | 1000 ms reply window, then `usleep(1000000)` (RFID 500000) | static `0x14a08`; cli |
| `A0` | 1500 ms | static |
| `F0` | 500 ms, 3 tries on silence | static; peer |
| `-c` | 100 ms window, then 1 s | static; cli |
| wait poll | 1 ms, `CLOCK_MONOTONIC_RAW` | static `0x14744` |
| queue poll cap | 1000 ms | strace |

At 230400 baud a 252-byte block frame takes about 11 ms on the wire. The
device's flash time per block was not measured on a printer.

## Exit status

0 whenever the update thread ran, whatever happened on the bus (surface).

## Needs live confirmation

- What each real device replies: its sector byte, its per-block status, its
  `20` on the last block, its erase reply, whether it answers `F0` in app
  mode, how fast boards answer a broadcast, and in what order.
- How often the single receive slot and the short frame wait lose replies
  on the real bus.
- Whether a device that got a request and a length but no data, then a
  start, keeps its old app (the sector-0 case reports `ok`).
