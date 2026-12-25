# mcu_util: surface

You need this page when you call `mcu_util` from a script or replace it: its options, texts and exit codes. The tool itself
is on [Flashing tools](../programs/flash_tools.md).

Stock `1.1.7.0` `/usr/bin/mcu_util`: 13928 B, sha256
`856d63a8fde31b764c59a2646987822e396aab807137dd345f4d2f685713665e`, ARM EABI5 ELF, stripped. Package `mcu_update`
version `6665a6e` (`usr/lib/opkg/info/mcu_update.control`; it also ships `mcu_util_485` and `/etc/init.d/mcu_update`).
Built with `GCC: (OpenWrt/CodeSourcery GCC 8.3.0 2021.08) 8.3.0`. NEEDED: `librt.so.1`, `libpthread.so.0`, `libc.so.6`.

Evidence:

- **cli**: `tests/recorded/mcu_util.cli.txt`, from `python3 tests/flash/capture.py
  mcu_util <dir>`, which runs each case in the flash harness against silent PTY
  peers. Two full runs were byte-identical. A case is cited by its argv.
- **strace**: `K2_FLASH_STRACE=1 tests/flash/run.sh <dir>
  tests/flash/specs/silent.py mcu_util -i /dev/ttyS2 -c`, and the same with
  `-u -f /usr/share/klipper/fw/F008/mcu0_140_G32-mcu0_022_000.bin`.
- **static**: Ghidra 12.1.2 headless auto-analysis and decompile, with
  literal-pool words resolved to their targets, and r2 disassembly. A
  function is cited by its entry address: `0x10aa0` main, `0x11930` option
  parser, `0x118fc` usage, `0x10e84` checksum, `0x10eb0` the send thread
  (`usart_send_Process`), `0x11234` the receive thread (`usart_rec_Process`).
  Runtime wins over static.

This note covers the outside of the tool. The protocol, retries and timing
are in the decode.

## Command line

`getopt_long` with optstring `cgtequvsnhi:f:HFd:` and the long-option table at
`.data` `0x23008` (static):

| Short | Long | Arg | Effect |
|-------|------|-----|--------|
| `-i` | `--port` | path | serial port, `strdup` |
| `-f` | `--file` | path | firmware image, `strdup` |
| `-c` | `--handshake` | - | operation: handshake |
| `-g` | `--get-version` | - | operation: get version |
| `-t` | `--enter-transparent` | - | operation: enter transparent mode |
| `-e` | `--exit-transparent` | - | operation: exit transparent mode |
| `-u` | `--update` | - | operation: update |
| `-n` | `--no-startup` | - | after an update, do not start the app |
| `-s` | `--startup` | - | operation: start the app |
| `-d` | `--delay` | int | `atoi`; microseconds between written bytes, 0 means one `write` per command |
| `-q` | `--quiet` | - | verbosity - 1 |
| `-v` | `--verbose` | - | verbosity + 1 |
| `-h` | `--help` | - | usage to stdout, exit 0 |
| `-H` | `--ignore-hw-ver` | - | accepted, no effect |
| `-F` | `--ignore-fw-ver` | - | accepted, no effect |

- `-H` and `-F` are missing from the help text. The parser's `H` and `F` cases
  store nothing (static `0x11930`). `-H -c`, `-F -c`, `--ignore-hw-ver -c` and
  `--ignore-fw-ver -c` behave exactly like `-c` (cli).
- **One operation per run, by fixed precedence.** After parsing, main assigns
  the start state in the order `-c`, `-g`, `-u`, `-s`, `-t`, `-e`, each later
  assignment overriding (static `0x10aa0`). The effective precedence is therefore
  `-e` > `-t` > `-s` > `-u` > `-g` > `-c`, whatever the argument order:
  `-c -g` and `-g -c` both run get-version (cli).
- `-u` starts at the sector-size request. It sends no handshake and reads no
  version in the same process (cli `-u -f`: first bytes `03 fc`).
  `/etc/init.d/mcu_update` runs `-c`, then `-g`, then `-u` as three processes
  (`notes/mcu_update.surface.md`).
- Without `-e` and without any of `-c`, `-g`, `-s`, `-t`, main opens the `-f`
  file. With no `-f`: exit 255, nothing printed (cli `-i /dev/ttyS2`, `-u`,
  `-n`). With `-f` but no `-u`: the start state stays 0, nothing is sent, and
  the run ends in a receive timeout, exit 1 (cli `-f`).
- `-h` takes effect only after the whole argument list has parsed. An unknown
  option or a missing argument stops parsing at once. getopt prints its own
  message on stderr (`mcu_util: invalid option -- 'x'`, `mcu_util: option
  requires an argument -- 'i'`), the tool prints `Unknown parameter.` on stdout,
  and it exits 1 (cli `-x`, `-i`; static `0x11930`).
- The usage text names the basename of `argv[0]` (`strrchr` on `/`), so
  `/usr/bin/mcu_util -h` prints `mcu_util` (cli).
- Positional arguments are ignored (cli `-i /dev/ttyS2 extra`).
- `-d abc` is `atoi` 0 (cli: same bytes as `-c`).
- Verbosity starts at 0. Debug lines print when it is above 0, so `-q` has no
  visible effect (cli `-q -c`).

## Exit codes

| Code | When | Evidence |
|------|------|----------|
| 0 | `-h`; the operation completed | cli `-h` |
| 1 | getopt error or unknown option; the receive thread timed out | cli `-x`, `-i`, `-g`, `-t`, `-s` |
| 2 | the protocol failed (`usart_rec_Process: error`) | cli `-c` |
| 255 | main returned -1: no `-i`, the port does not open, no operation and no file, the file does not open, `calloc` failed | cli `mcu_util`, `-c`, `-i /dev/ttyS9 -c`, `-u -f /nonexistent.bin` |

The exit status is the send thread's return value. Main joins both threads and
returns the send thread's (static `0x10aa0`). With `-v` both values are printed:
`usart_sent_retval: 2, usart_rec_retval: 2` (cli `-v -c`).

## Output

Everything goes to stdout through `printf`/`puts`/`putchar`, except getopt's
own messages on stderr (cli). Lines printed whatever the verbosity, from the
cli captures:

- `Fail to Open <port> device`, `Fail to Open <file>`, `calloc fail!`,
  `Unknown parameter.`, the usage text;
- `usart_rec_Process: select time out, state = <n>`,
  `usart_rec_Process: <step> fail`, `usart_rec_Process: transparent_confirm,
  err_cnt <n>`, `usart_rec_Process: error`, `usart_rec_Process: timeout`.

Debug lines (`usart_send_Process: <step>` per sent command, `fw_init: size is
<n>`, the `rec:` hex dump, `usart_send_Process: wait for mcu update done`) are
in the decode. The full string table is in `.rodata` `0x11b28`-`0x121b4`.

## Port

From strace and static `0x10aa0`. The port is opened and configured before the
operation is chosen, so even a run that does nothing leaves the port
configured (cli `-i /dev/ttyS2`, `termios-exit`).

1. `open(port, O_RDWR)`: no `O_NOCTTY`, no `O_NONBLOCK`.
2. `TCGETS`; `TCFLSH(TCIOFLUSH)`; `TCSETS` with only the speed changed to
   `B115200` (in and out).
3. `TCSETS` with: `c_cflag` cleared of `CSIZE|CSTOPB|PARODD` (mask
   `0xfffffd8f`; `PARENB` is left as it was) and set to `CS8`; `c_lflag` cleared of `ISIG|ICANON|ECHO|ECHOE`; `c_iflag` cleared of
   `INPCK|INLCR|IGNCR|ICRNL|IXON|IXOFF`; `c_oflag` cleared of
   `ONLCR|OCRNL|OFILL|OFDEL|NLDLY`; `VTIME` 1, `VMIN` 0.
4. `TCFLSH(TCIOFLUSH)`.

Resulting termios on the PTY: `c_iflag` 0, `c_oflag` `OPOST`, `c_cflag`
`B115200|CS8|CREAD`, `c_lflag` `ECHOK|ECHOCTL|ECHOKE|IEXTEN`. `CLOCAL` is
not set and `CRTSCTS` is not touched (strace).

## Threads

Two threads, created after the port and file are set up (strace `clone` x2,
static `0x10aa0`). `usart_send_Process` writes the command for the current
state once per state change and sleeps 100 ms per loop (`usleep(100000)`).
`usart_rec_Process` waits on the port with `select`, 1 s per wait. A
`pthread_mutex` guards the shared state.

## Files

- The port, as above.
- The `-f` image: `open(file, O_RDONLY)`, size by `lseek(SEEK_END)`, then
  `lseek(SEEK_SET)` (strace `-u -f`; static `0x10aa0`).
- At exit main closes the port fd and the image fd. When no image was
  opened, the image fd is the 0 left by `calloc`, so the tool closes fd 0, its
  stdin (strace `-c`: `close(3)`, then `close(0)`; static `0x10aa0`: `if (fd >=
  0) close(fd)`).
- Nothing else is opened or written (strace: the dynamic loader, the port,
  the image, `libgcc_s.so.1` at thread exit).

## First bytes per operation (silent peer)

From the cli `rx` lines. The repetition is a retry on the first `select`
timeout. Why the first timeout counts as a failed reply is in the decode.

| Operation | Bytes written |
|-----------|---------------|
| `-c` | `75` |
| `-g` | `00 ff`, `00 ff` |
| `-t` | `04 fb`, `04 fb` |
| `-e` | `05 fa` |
| `-s` | `02 fd`, `02 fd` |
| `-u -f <image>` | `03 fc`, `03 fc` |
| `-f <image>` without `-u` | nothing |
