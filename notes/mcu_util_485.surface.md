# mcu_util_485: surface

You need this page when you call `mcu_util_485` from a script or replace it: its options, texts and exit codes. The tool
itself is on [Flashing tools](../programs/flash_tools.md).

Stock `1.1.7.0` `/usr/bin/mcu_util_485`: 42540 B, sha256 `1b85c732a594729b68cfd569d990661979a29d4d84820de0e9622ca92d6bb9ef`,
ARM EABI5 ELF, stripped. Package `mcu_update` version `6665a6e` (`usr/lib/opkg/info/mcu_update.control`). Built with `GCC:
(OpenWrt/CodeSourcery GCC 8.3.0 2021.08) 8.3.0`. NEEDED: `librt.so.1`, `libpthread.so.0`, `libm.so.6`, `libCrLog.so`,
`libjson-c.so.5`, `libc.so.6`. No symbol is imported from `libCrLog.so` (`rabin2 -i` against its exports), so it is loaded
but unused. The `json_object_*` imports come from json-c (`JSONC_0.14`).

Evidence:

- **cli**: `tests/recorded/mcu_util_485.cli.txt`, from `python3
  tests/flash/capture.py mcu_util_485 <dir>` against silent PTY peers.
  Two full runs were byte-identical, with the wall-clock timestamps masked as
  `[<time>]`. A case is cited by its argv. The `-j` cases with
  `K2_FLASH_TMP=inputs/<name>` get `tests/flash/inputs/<name>/cfs_update.json`
  in `/tmp`.
- **strace**: `K2_FLASH_STRACE=1 tests/flash/run.sh <dir>
  tests/flash/specs/silent.py mcu_util_485 -i /dev/ttyS5 -d
  /usr/share/klipper/fw/F008 -b 230400`.
- **static**: Ghidra 12.1.2 headless decompile with literal-pool words
  resolved: `0x11678` main, `0x15c6c` option parser, `0x12f2c` directory
  check, `0x14a08` the update thread, `0x13f0c` the version-file writer,
  `0x16f4c` the queue allocation. Runtime wins over static.

This note covers the outside of the tool. The bus protocol, device
discovery, image selection, retries and timing are in the decode.

## Command line

`getopt_long` with optstring `qvhcfb:d:i:j:` and the long-option table at
`.data` `0x2a028` (static):

| Short | Long | Arg | Effect |
|-------|------|-----|--------|
| `-i` | `--port` | path | serial port |
| `-d` | `--dir` | path | firmware base dir, e.g. `/usr/share/klipper/fw/F008`; required |
| `-b` | `--baud` | int | line speed, see below |
| `-j` | `--json` | path | CFS update JSON |
| `-c` | `--broadcast` | - | broadcast only (below) |
| `-f` | `--force` | - | force update of every device |
| `-q` | `--quiet` | - | quieter |
| `-v` | `--verbose` | - | more verbose |
| `-h` | `--help` | - | usage to stdout, exit 0 |

- Usage text, the basename of `argv[0]`, unknown options and missing
  arguments behave exactly as in `mcu_util`: getopt's message on stderr,
  `Unknown parameter.` on stdout, exit 1 (cli `-h`, `/usr/bin/mcu_util_485
  -h`, `-x`, `-i`).
- `-b`: 115200, 460800, 1000000 and 9600 select that speed. Any other value,
  `atoi` 0 for text included, selects 230400. With no `-b` the default is
  460800 (static `0x11678`; cli `-b 230400`, `460800`, `115200`, `9600`,
  `1000000`, `abc`, and no `-b`: the `termios-exit` speed fields `4099`,
  `4100`, `4098`, `13`, `4104`, `4099`, `4100`). `mcu_update` always passes
  `-b 230400`.
- `-f`, `-q` and `-v` change nothing visible against silent peers (cli).

## Order of checks and exit codes

From static `0x11678`, each step confirmed by a cli case:

1. Parse. Unknown option or missing argument: exit 1.
2. No `-i`: exit 255, nothing printed (cli `mcu_util_485`).
3. `open(port, O_RDWR)`. Failure: `Fail to Open <port> device`, exit 255
   (cli `-i /dev/ttyS9`).
4. Configure the port (below). `tcgetattr error!` and `tcsetattr error!` are
   printed on failure, but the run carries on.
5. Check `-d`. Null: `Dir path is null!`. Not openable as a directory: `Fail
   to Open <dir>!`. Either one: exit 255 (cli `-i /dev/ttyS5`, `-i
   /dev/ttyS5 -c`, `-d /nonexistent`). `-c` also needs `-d`.
6. Check `dirname(<dir>)/cfs` the same way. With `-d
   /usr/share/klipper/fw/F008` that is `/usr/share/klipper/fw/cfs` (strace).
7. With `-j`: `json_object_from_file`. It fails for a missing file or a
   non-JSON file with `open json file failed!`, and for a document without a
   `CFSs` key with `find json object CFSs failed!`. Either one: exit 255,
   before anything is sent (cli `-j` without a file, `cfs_garbage`,
   `cfs_nokey`). `{"CFSs":[]}` is accepted (cli `cfs_empty`).
8. Allocate the RS485 queue. On failure it prints `serial_485_queue_alloc
   fail!`, and the exit status of that path is not established: main returns
   a register it never set on that path. Otherwise it starts the update thread
   and joins it, discarding its return value. Exit 0 from
   here on whatever happened on the bus: the exit status is
   `pthread_create`'s result (static `0x11678`; cli: every full run against a
   silent bus exits 0).

So a nonzero exit means a setup failure, never a failed update. `mcu_update`
does not check this tool's exit status in any case
(`notes/mcu_update.surface.md`).

## Output

Everything goes to stdout, except getopt's messages on stderr. Every line the
tool itself prints, the usage excepted, begins with a local-time stamp
`[%d-%02d-%02d %02d:%02d:%02d.%06ld] ` from `gettimeofday` and `localtime`
(static: every format string in `.rodata` carries it; cli). Against a silent
bus a full run prints, per device class, `send ADDR_MOTOR` /
`send ADDR_BELT` / `send ADDR_RFID` / `send ADDR_CFS` followed by `send msg
timeout`: three times for motors, belts and CFS, once for RFID (cli `-d
<fw>`). `-c` prints one `send msg timeout` (cli `-b 230400 -c`).

## Port

From strace and static `0x11678`:

1. `open(port, O_RDWR)`: no `O_NOCTTY`.
2. `TCGETS`. Then one `TCSETS` with: `c_cflag` cleared of
   `CSIZE|CSTOPB|PARODD` and set to `CS8` (the same mask as `mcu_util`,
   `PARENB` left alone), `c_lflag` cleared of `ISIG|ICANON|ECHO|ECHOE`,
   `c_iflag` cleared of `INPCK|INLCR|IGNCR|ICRNL|IXON|IXOFF`, `c_oflag` cleared
   of `OPOST|ONLCR|OCRNL|OFILL|OFDEL|NLDLY`, `VTIME` 0, `VMIN` 0, and the
   speed set.
3. `TCFLSH(TCIOFLUSH)`.
4. After the checks, the queue allocation sets `O_NONBLOCK` on the port and on
   both ends of a new pipe (strace `fcntl64(3, F_SETFL, ...|O_NONBLOCK)`).

Resulting termios on the PTY with `-b 230400`: `c_iflag` 0, `c_oflag` 0,
`c_cflag` `B230400|CS8|CREAD`, `c_lflag` `ECHOK|ECHOCTL|ECHOKE|IEXTEN`.
Unlike `mcu_util`, `OPOST` is cleared.

## Threads

Main starts one update thread (`0x14a08`) and joins it. The queue allocation
starts its own background thread, which `poll`s the port and a wake pipe with
a 1000 ms cap (strace: three `clone`s in total, `poll(..., 2, 1000)`). The
tool carries its own copy of the RS485 queue and the frame check: the
`msgblock_485_check` messages (`buf_len = 0x%x`, `msghead = 0x%x, ...`,
`crc = 0x%x, msgcrc8 = 0x%x, ...`) and the queue's `bytes_write=%u
bytes_read=%u bytes_invalid=%u`, here with the timestamp prefix
(static `0x16374`, `0x172f4`). How it compares with `c_helper.so`'s
`serial_485_queue` (`notes/serial_485_queue.decode.md`) does
not show here.

## Files

From strace and cli:

- the port, as above;
- `opendir` on `<dir>` and on `dirname(<dir>)/cfs`;
- `/dev/urandom` once (`O_RDONLY`): *inference*, json-c's hash seed
  (`json_c_get_random_seed`), since nothing else in the tool needs it;
- `/tmp/.485_mcu_version`: `O_WRONLY|O_CREAT|O_TRUNC`, mode 0644, written at
  the end of every full run, also when no device answered. Not written by
  `-c`, nor by a run that stops in steps 1-7 (cli);
- with `-j`, the JSON file;
- nothing else (strace).

## `/tmp/.485_mcu_version`

json-c pretty output with two-space indentation, no space after `:`, and no
trailing newline. From a silent bus (cli, 70 bytes):

```
{
  "Motors":[
  ],
  "Belts":[
  ],
  "RFIDs":[
  ],
  "CFSs":[
  ]
}
```

The entry format for found devices is in the decode. The writer (`0x13f0c`) uses
the strings `Motors`, `Belts`, `RFIDs`, `CFSs`, `uuid`, `version`, `update`,
`%02x` and `/tmp/.485_mcu_version`.

## First bytes on the bus (silent peer)

From the cli `rx` lines, in the RS485 frame format of
`notes/protocol/msgblock_485.md` (`F7`, addr, len, state, func, data, CRC-8):

| Run | Frames |
|-----|--------|
| `-c` | `F7 FF 04 00 0B 00 CF` once |
| full | `F7 FD 05 00 A1 FD FD CE` x3, `F7 FC 05 00 A1 FC FC DC` x3, `F7 FB 05 00 A1 FB FB A2` x1, `F7 FE 05 00 A1 FE FE F8` x3 |

`0x0B` and `0xA1` are the function codes `auto_addr_wrapper.py:33,37` names
`CMD_GET_SLAVE_INFO` and `CMD_LOADER_TO_APP`. `0xFD`, `0xFC` and `0xFE` are
the broadcast addresses it names `BROADCAST_ADDR_CLM`, `BROADCAST_ADDR_BTM`
and `BROADCAST_ADDR_MB` / `BROADCAST_ADDR_CFS_PRO` (`:28-31`), and `0xFF` is
`BROADCAST_ADDR` (`:27`). `0xFB` has no name there. What the device classes are and
what the payload bytes mean is in the decode.
