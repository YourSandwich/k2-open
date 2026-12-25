# mcu_util: behaviour

You need this page when you write a tool of your own that flashes the main or nozzle board. The tool itself is on [Flashing
tools](../programs/flash_tools.md).

How stock `1.1.7.0` `/usr/bin/mcu_util` talks to a board's bootloader over a UART:
every byte it sends, what it accepts back, its retries, timeouts and exit codes.

Evidence:

- **peer**: recorded runs of stock `mcu_util` in the stock root filesystem against a model of the
  board's bootloader on `/dev/ttyS2` (the harness and the recordings are not published). The device's
  replies are declared inputs: the normal reply is the one the decode below says the tool accepts, and
  `K2_FLASH_PEER` replaces chosen replies (`script`), or sets the version, the sector byte or the
  last-block status. A case is cited by its argv and `K2_FLASH_PEER`. Two full runs were byte-identical.
- **cli**: the same against silent peers.
- **static**: `analyzeHeadless <proj> mcu_util -import <copy of
  /usr/bin/mcu_util> -scriptPath tools/decompile -postScript DecompileAll.java
  mcu_util.c`, then `python3 tools/decompile/elf_pool_annotate.py <elf>
  mcu_util.c`, plus `arm-none-eabi-objdump -d` / r2 for the instructions cited.
  Functions: `0x10aa0` main, `0x10e84` checksum, `0x10eb0`
  `usart_send_Process`, `0x11234` `usart_rec_Process`.

Runtime and static agree on every point below. Where only one of them shows
something, that is stated.

## Checksum

`0x10e84`: an 8-bit sum of the bytes, inverted: `~(sum & 0xff) & 0xff`
(`ldrb`/`add`/`uxtb` loop, then `mvn`/`uxtb`). Written `~sum8` below. A single
byte `b` has checksum `~b`, so most commands and replies are a byte plus its
complement: `75 8a`, `00 ff`, `20 df`.

## Protocol

One operation per process (surface). The send thread writes the command for
the current state once and then waits for the receive thread to change the
state. All values are hex.

| State | Step name | Host sends | Accepted reply | Next on success |
|-------|-----------|------------|----------------|-----------------|
| 1 -> 2 | identify | `75` | at least 1 byte, the first `75` | done |
| 3 -> 4 | transparent_confirm | `04 fb` | at least 2 bytes, the first `75` | done |
| 5 -> 6 | exit_transparent | `05 fa` | at least 2 bytes, the first `75` | done |
| 7 -> 8 | version_confirm | `00 ff` | at least 26 bytes, `~sum8(r[0:25]) == r[25]` | print the version, done |
| 9 -> 10 | sector_size_confirm | `03 fc` | at least 2 bytes, `r[1] == ~r[0]`; `r[0]` is the sector byte | update request |
| 11 -> 12 | update_start | `01 fe` | `75 8a` | app_len |
| 13 -> 14 | app_len_confirm | file size as 4 bytes LE, `~sum8` of them | `75 8a` | first data block |
| 15 -> 16 | app_data_confirm | a data block, `~sum8` of it | `r[1] == ~r[0]`, see below | next block, or start app / done |
| 17 -> 18 | start_app | `02 fd` | `75 8a` | `app_run`, exit 0 |

Evidence: peer cases `-c`, `-t`, `-e`, `-g`, `-s`, `-u -f <image>`, with
their `rx` bytes; static `0x10eb0` (commands) and `0x11234` (checks).

- Only the bytes the table names are checked. Extra bytes in a reply are
  ignored (peer `handshake=['758a']` with `-c`: exit 0).
- Replies are accumulated until 2 bytes have arrived (26 for the version);
  short of that the tool prints `need more data, get <n>, need len <m>` and
  keeps reading. The handshake is checked on whatever one read returned
  (static `0x11234`).
- **The version** is the first 25 reply bytes. Each byte outside
  `[0-9A-Za-z_-]` is printed as `0`, then a newline (peer `version` with a
  trailing `!`: `mcu0_140_G32-mcu0_022_000`). This line is all `mcu_update`
  reads (`get_version`).
- **app_len** is the image file's size (`lseek(SEEK_END)`), e.g. `88 13 00 00
  64` for the 5000-byte synthetic image
  (peer `-u -f /tmp/fw.bin`). The peer cases never flash a stock image. A
  device stream over 512 bytes is recorded as its length, sha256 and first 16
  bytes.

## Data transfer

- The image is sent as-is from file offset 0: no header, no padding, no
  address. The block size comes from the signed sector byte `s` (static
  `0x11110-0x11134`):

  | `s` | Block | Evidence |
  |-----|-------|----------|
  | 1..17 | `s * 1024` bytes | peer `sector` 1, 17, and the default 2 |
  | 18..127 | `s * 1024` exceeds the 17408-byte (`0x4400`) read buffer: `__read_chk` aborts | peer `sector` 18 |
  | -128..-1 (`0x80`-`0xff`) | `-4 * s` bytes (512 down to 4) | peer `sector` 128, `0xff` (`/tmp/small.bin`: 4-byte blocks plus checksum, in full in the capture) |
  | 0 | `invalid sector size!`, then a read of 0 bytes: no data is sent | peer `sector` 0 (`rx 03fc01fe8813000064`) |

- Each block goes out as one `write` of `n + 1` bytes: the block and its
  `~sum8`. The last block is the remainder of the file. When the next read
  returns 0 (end of file), nothing is sent and the tool keeps waiting for a
  status (verbose: `usart_send_Process: wait for mcu update done`).
- The status reply after each block: `r[1]` must be `~r[0]`.

  | `r[0]` | Meaning to the tool | Next |
  |--------|--------------------|------|
  | `20` | update done | with `-n`: exit 0; else start app |
  | `1f` | no ack | data retry (below) |
  | `21` | flash fail | `usart_rec_Process: app_data_confirm, flash fail`, exit 2 |
  | anything else | block accepted | next block |

  So a device that acks its last block with anything but `20` leaves the tool
  at end of file waiting for a `20`. Without it the run times out, exit 1
  (peer `last` `0x75`).
- **Data retry.** A `1f` or a bad reply checksum restarts the whole transfer:
  back to the update request, with `lseek(file, 0)` and `usart_send_Process:
  retry update, so lseek fw bin`. The messages are `usart_rec_Process:
  app_data_confirm, no ack, retry...` and `..., checksum fail, retry...` (peer
  `data=['1fe0']`, `data=['2000']`). The counter is never reset during the
  run: the third failure, on any block, ends it with `usart_rec_Process:
  retry_cnt 3, no ack` (or `..., checksum fail`, static only), exit 2 (peer
  `data=['1fe0', 'normal', '1fe0', 'normal', 'normal', '1fe0']`).
- The size of the transfer is fixed by the image. There is no
  verify-after-write, no CRC of the whole image and no read-back anywhere in
  the protocol.

## Failures and retries

`err_cnt` is one counter, reset by each step's success (static `0x11234`).
Each mismatch prints the step name and counts:

| Step | On a bad reply | Evidence |
|------|----------------|----------|
| identify | `usart_rec_Process: identify fail`, exit 2, no retry | peer `handshake=['00']` |
| transparent_confirm | `usart_rec_Process: transparent_confirm, err_cnt <n>`; the receive thread sleeps 500 ms (`usleep(0x7a120)`) and the command is re-sent; the 3rd failure adds `transparent_confirm fail`, exit 2 | peer `enter=['0000']`, x3 |
| exit_transparent | the state falls to the receive thread's last next-state value, 0 in a `-e` run: nothing is re-sent and the run ends in a timeout, exit 1 | peer `exit=['0000']` |
| version_confirm, sector_size_confirm, app_len_confirm, start_app | re-sent; the 3rd failure prints `usart_rec_Process: <step> fail`, exit 2 | peer `version`, `sector`, `len`, `start` with one and three bad replies |
| update_start | `usart_rec_Process: update_start fail`, exit 2, no retry | peer `request=['7500']` |
| app_data_confirm | see Data transfer | |

Every exit 2 also prints `usart_rec_Process: error`.

**Timeouts.** The receive thread waits for each read with `select`, 1 s at a
time. Each timeout prints `usart_rec_Process: select time out, state = <n>`.
Three in a row print `usart_rec_Process: timeout` and end the run, exit 1. Any
read resets the count (static `0x11234`; peer `request=[None]`, `data=[None]`,
`start` silent).

## The first timeout counts as a failed reply

After a `select` timeout with fewer than three in a row, the receive thread
tests `r9` (`cmp sb, 0` at `0x113f4`). If it is non-zero, it goes on to check
the receive buffer as if a reply had come. `r9` holds the last read's
length, set only on the read path (`0x11368`) and zeroed after each handled
reply. Before the thread has read anything, `r9` is still the value it had at
thread entry. So the first timeout before any read is judged against the
buffer, which is still zero on a fresh thread stack, and fails the step's
check:

- `-c`: `identify fail`, exit 2, after one second (cli `-c`).
- `-g`, `-t`, `-s`, `-u` (sector size first): the command is re-sent once,
  then the normal timeout count runs (cli: `00ff00ff`, `04fb04fb`,
  `02fd02fd`, `03fc03fc`).
- `-e`: the state falls to 0 (cli `-e`: `state = 6`, then `state = 0`).
- A short version reply that arrived before that first timeout is accepted.
  `abc` plus its checksum (4 bytes), padded with zeros to 26, satisfies
  `~sum8`. The tool prints `abc0000000000000000000000` and exits 0 (peer
  `version` `abc`).
- Once anything has been read, `r9` is 0 and timeouts only count (peer
  `request=[None]`: three timeouts, exit 1).

Why `r9` is not zero at thread entry, on the printer as well as in the
harness:

1. glibc 2.29's `__clone` (`/lib/libc-2.29.so` `0xb7340`) never writes `r9`.
   The child path loads the function and argument from its new stack and
   calls it (`0xb738c-0xb7394`).
2. The ARM kernel's `copy_thread` (Linux 5.4, the stock kernel is `5.4.61`,
   `lib/modules/5.4.61`) copies the parent's whole user register frame into
   the child, then sets `r0` to 0 and `sp` to the new stack. Every other
   register, `r9` included, is the parent's at the `svc`
   (`arch/arm/kernel/process.c`, `copy_thread`).
3. `create_thread` (`/lib/libpthread-2.29.so` `0x508c`) pushes `r0-r8, lr`
   and never writes `r9` before `bl __clone` (`0x5128`).
4. `pthread_create` loads `r9` with the stack size (`ldr r9, [r3, #20]`,
   `0x6834`, from `__default_pthread_attr` when the attribute is NULL, as
   here). Rounded and with the guard page added, it is the new thread's
   stack-block size (`str r9, [r4, #676]` into the thread descriptor). Nothing
   writes `r9` between there and `create_thread`.
5. `start_thread` (`0x6150`) saves only `r7, fp, lr`, and its calls
   (`__ctype_init`, `_setjmp`) preserve `r9` as the ABI requires, so the
   thread function starts with that size in `r9`.

Observed under qemu (`QEMU_LOG=cpu` filtered to `0x10eb0` and `0x11234`):
`R09=01001000` at both thread entries, 16 MiB plus a 4 KiB guard. The
harness's `RLIMIT_STACK` is 16 MiB. A stack size is at least
`PTHREAD_STACK_MIN` and never 0, so on the printer `r9` is non-zero as well,
whatever its `RLIMIT_STACK`. *Inference*: the one remaining assumption is
that Allwinner's 5.4 kernel did not change ARM `copy_thread`.

### A second inherited register in the send thread

The send thread writes the pending command when `r4 > 0` (`cmp r4, #0; ble`,
`0x10f70`), and only the command states set `r4`. On the first loop with
start state 0 (`-f` without any operation, `-f` alone in the cli), `r4` is
still what the thread inherited: `&pd->tid`, the `ctid` argument `__clone`
loads into `r4` (`ldr r4, [sp, #16]`, `0xb736c`), the same address the join
waits on. Under qemu that is `0x4219f4c8`, so stock calls `write(port, buf,
0x4219f4c8)`, which fails with `EFAULT` (strace: `write(3,0x4219aa50,
1108997320) = -1 errno=14`). Nothing reaches the port. *Inference* for the
printer: thread stacks sit above `0x80000000` in a top-down 32-bit ARM mmap
layout, so `r4` is negative as a signed int and the write is skipped.
Either way no byte is sent. With a bottom-up layout the kernel's tty write
would copy stack memory to the port instead. `mcu_update` never uses this
invocation.

## Timing

| What | Value | Evidence |
|------|-------|----------|
| line | 115200 8N1, raw | surface |
| send-thread loop | `usleep(100000)`: a command goes out up to 100 ms after its state is set, so at most one data block per 100 ms | static `0x111e4`; peer `-u` timeline in `peer/ttyS2.log` |
| per-byte delay | `-d <us>`: one `write` per byte with `usleep(us)` between | static `0x111c0`; peer `-d 100 -g` |
| reply wait | `select` 1 s, 3 in a row end the run | static, cli |
| enter-transparent retry | 500 ms | static `0x11500` area, peer `enter` |

A 2049-byte block takes about 178 ms at 115200 baud. With the 100 ms send
cadence and the device's flash time on top, the real per-block time was
not measured on a printer.

## Exit codes and output, per outcome

| Outcome | Exit | Last lines |
|---------|------|------------|
| operation done (`-c`, `-g`, `-t`, `-e`, `-u -n`) | 0 | `-g` prints the version |
| start app ok (`-s`, `-u`) | 0 | `usart_rec_Process: app_run` |
| a step failed | 2 | `usart_rec_Process: <step> fail` (or the data messages), `usart_rec_Process: error` |
| no reply | 1 | `usart_rec_Process: timeout` |
| sector byte 18..127 | 134 (SIGABRT) | stderr `*** buffer overflow detected ***: mcu_util terminated` |

With `-v` the tool also prints `usart_send_Process: <step>` for each sent
command except the handshake, data blocks and start app, `rec: 0x.., ` per
received chunk, and `usart_sent_retval: <a>, usart_rec_retval: <b>` (peer
`-v` cases).

## Needs live confirmation

- What each real bootloader (mcu0, noz0, the device behind noz0's transparent
  mode) replies, including its sector byte, its per-block status byte and
  whether it sends `20` for the last block. The tool tolerates either, but
  the run's outcome depends on it.
- Per-block flash time and real transfer duration at 115200 baud.
- That Allwinner's kernel keeps upstream ARM `copy_thread` (the `r9` chain).
