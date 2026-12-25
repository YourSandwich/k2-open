# Flash harness

You need this page when you change one of the flashing tools and want to see what it does to a board, without a board. The
tools and the comparison with Creality's are on [Flashing tools](../../programs/flash_tools.md).

Runs one command, a stock flashing tool, `/etc/init.d/mcu_update start` or a reimplemented tool, inside the genuine stock
rootfs, `1.1.8.0` unless `K2_ROOTFS` names another (podman `:O` overlay, armhf through binfmt `qemu-arm-static`), with a
PTY peer at every device path the chain opens. It records every byte the command writes to each device, the peer's
replies, stdout, stderr, the exit code and `/tmp` afterwards.

Nothing here touches hardware. The container runs with `--network none` and no `--device`. Its `/dev` holds
only `null`, `zero`, `full`, `random`, `urandom`, `tty` and the container's own `pts` (checked with `ls -la
/dev` and a `find / -xdev` for device nodes). Never run a stock or reimplemented tool on the host, not even
with `--help`: the host may have USB-serial adapters attached, and binfmt would run the ARM binary there.

## Usage

From the repo root, bash:

```bash
tests/flash/run.sh <new_out_dir> <spec.py> <command> [args ...]
```

- `<spec.py>` defines `DEVICES = {'/dev/ttyS2': handler, ...}`. A handler is
  `None` for a silent device, or a callable that takes the bytes of one read
  and returns the reply bytes, or a list of replies that `peer.py` writes one
  at a time, each after the handler's `gap` seconds.
  - `specs/silent.py`: `/dev/ttyS2..5` all silent.
  - `specs/uart_boot.py`: `devices.UartBoot` on `/dev/ttyS2`, the bootloader
    side of `mcu_util`'s UART protocol.
  - `specs/rs485_bus.py`: `devices.Rs485Bus` on `/dev/ttyS5`, a bus of
    `devices.Node`s answering `mcu_util_485`.
  - `specs/printer.py`: the whole printer for `/etc/init.d/mcu_update`.
    `UartBoot` for mcu0 on `/dev/ttyS2`, `devices.Transparent` on
    `/dev/ttyS3` (noz0, which after an acked `04 FB` passes every chunk to
    the device behind it until a chunk that is exactly `05 FA`), and
    `Rs485Bus` on `/dev/ttyS5`. A board given as `None` is silent.

  Both models take their settings from `K2_FLASH_PEER`, a Python literal.
  Every reply they give is a declared input, written from the decode, not an
  observation of hardware.

  - `UartBoot`: `version`, the 25-character tag; `sector`, the sector-size
    byte; `last`, the status for the last data block (`0x20` done, or `0x75`
    to make the tool read EOF and wait); `script`, `{step: [reply, ...]}`,
    answers a step's first occurrences in order, a reply being hex, `None`
    for no reply, or `'normal'`. A replaced reply does not advance the
    device, except that a replaced data reply returns it to idle.
  - `Node`: `type`, 1 cfs, 2 motor, 3 belt, 4 rfid, 10 cfs_pro; `mode`, 1
    boot, 2 app; `uniid`, 12 bytes hex; `addr`, its address, by default the
    type's broadcast address (unaddressed); `sector`, the sector byte;
    `last`, the status for the last data block. Only a boot-mode node
    answers `F0`, and an idle one takes only 1-byte commands. `script`, as
    for `UartBoot`, for the steps `info`, `addr`, `loader`, `version`,
    `sector`, `erase`, `request`, `len`, `data`, `start`, a reply being the
    payload hex, prefixed with `!` to send it with a corrupted CRC; a
    scripted reply means the node did not act on that frame. `split`,
    `{step: n}`, sends the last n bytes of that step's reply frames as a
    separate write.

  A node answers `A1` only with its class address twice as data, as stock
  sends it (`tests/recorded/mcu_util_485.cli.txt:117`); `devices_selftest.py`
  checks that offline, with the mutants of `devices_mutants.json`.
- `<command>` runs under `env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin TZ=UTC`.
  Leading `NAME=value` arguments go to `env`, as in `FORCE=mcu0
  /etc/init.d/mcu_update start`.
- Environment: `K2_MODEL` (default `F008`), `K2_BOARD` (default
  `CR0CN240110C10`), `K2_STRUCT_VER` (default unset: stock `get_sn_mac.sh`
  then prints `0`), `K2_FLASH_TMP` (a directory copied into `/tmp` before the
  run, such as a `cfs_update.json`), `K2_FLASH_STUB` (a stub table, below),
  `K2_FLASH_PEER` (the device model's settings), `K2_FLASH_OURS=1` (install
  `programs/mcu_util/mcu_util.py` and `programs/mcu_util_485/mcu_util_485.py`, where present, as
  `/usr/bin/mcu_util` and `/usr/bin/mcu_util_485` in the overlay),
  `K2_FLASH_FWROOT=1` (replace `/usr/share/klipper/fw` in the overlay with
  the `K2_FLASH_TMP` directory, so `mcu_update` flashes a synthetic tree),
  `K2_FLASH_STRACE=1` (qemu's syscall log, one file per process in
  `strace/`), `K2_ROOTFS`, `K2_FLASH_SYSTEM` (an image of
  `linux/build.sh`, whose own two tools then run on its Debian in place of
  the stock rootfs).

### Stubs

With `K2_FLASH_STUB=<table.tsv>`, `/usr/bin/mcu_util` and
`/usr/bin/mcu_util_485` are replaced in the overlay by a recorder. Each call
appends `<mode> <tool> <args>` to `calls`, where mode is `t` between a
successful `-t` and a successful `-e`, and `-` otherwise. The call is then
answered from the first table row whose shell glob matches that line:
`<glob>` TAB `<exit code>` TAB `<stdout>`, with `printf %b` escapes allowed. No
match exits 99. The tables in `stubs/` are declared inputs that drive each
branch of `/etc/init.d/mcu_update`, not observations.

### Captures

`python3 tests/flash/capture.py <target> <new_out_dir>` runs that target's
case list eight at a time and prints one deterministic record per case: the
case's settings, exit code, stdout, stderr, `calls`, the log and version
files, and per device the termios left behind and the bytes received. A
device stream over 512 bytes is printed as its length, sha256 and first 16
bytes. Targets and their committed recordings:

| Target | Peers | Recording |
|--------|-------|-----------|
| `mcu_util` | silent | `tests/recorded/mcu_util.cli.txt` |
| `mcu_util_485` | silent, `inputs/cfs_*` for `-j` | `tests/recorded/mcu_util_485.cli.txt` |
| `mcu_update` | silent, `stubs/` | `tests/recorded/mcu_update.calls.txt` |
| `mcu_util_peer` | `specs/uart_boot.py` | `tests/recorded/mcu_util.peer.txt` |
| `mcu_util_485_peer` | `specs/rs485_bus.py`, a synthetic tree per `K2_FLASH_FW` | `tests/recorded/mcu_util_485.peer.txt` |
| `mcu_update_peer` | `specs/printer.py`, the `printer` tree as `/usr/share/klipper/fw` | `tests/recorded/mcu_update.peer.txt` |

`tests/flash/flash_diff.py` reruns every target but `mcu_update` (stubs) with our
tools installed and diffs each case against these recordings.

`perf.py` measures a tool inside the harness: `first` mode gives the time
from spawn to its first byte on a fresh PTY, and `full` mode gives the wall
and CPU time of whole runs (see `tests/flash/flash_perf.md`).

Peer cases flash only synthetic images, never a stock one, so no recording
holds Creality's bytes. `mcu_util` gets `inputs/img` (`fw.bin`, 5000 bytes,
`small.bin`, its first 100, and `big.bin`, 20480 bytes for a full sector-17
block, all the pattern `(i * 31 + 7) & 0xff`).
`mcu_util_485` gets a firmware tree that `capture.py` builds per run (`TREES`):
the stock file names under `F008/{motor,belt,rfid}` and `cfs`, our own bytes,
and our own `version.json`. It is mounted at `/tmp` and passed as `-d
/tmp/F008`, so that `dirname(-d)/cfs` is `/tmp/cfs`.

## Outputs

| File | Holds | Deterministic |
|------|-------|---------------|
| `exit_code`, `stdout`, `stderr` | the command's | yes, except the wall-clock timestamps `mcu_util_485` prints |
| `peer/<tty>.rx` | every byte the command wrote to the device | yes |
| `peer/<tty>.log` | timed `rx`/`tx` stream, the slave's termios at the first read and at exit | no (diagnostic) |
| `tmp/` | `/tmp` after the run: `mcu_update.log`, `.mcu_version`, `.485_mcu_version` | yes, with the timestamps masked |
| `strace/<pid>` | qemu syscall log | no (diagnostic) |

Two silent runs of `/etc/init.d/mcu_update start` (33 s each) are identical
in every deterministic artifact, with the log timestamps masked. Every
capture was run twice and the outputs were byte-identical.

Masks: the wall-clock stamps `mcu_util_485` prints
(`[YYYY-MM-DD HH:MM:SS.uuuuuu]`) and `write_log` writes
(`[YYYY-MM-DD HH:MM:SS]`) become `[<time>]`, and `mcu_util_485`'s measured
`update cost time: <n> ms` becomes `<ms>`. Nothing else is masked.

Not deterministic even in stock: `mcu_util_485`'s `retry remain:%d` value
(a stale stack word, `programs/flash_tools.md`, "Differences"). Its two passes agree only with
that value masked, as the gate masks it. Not deterministic, so not
recorded: replies that several devices write at once (`gap` 0). How the tool's reads fall decides which frames survive its
one receive slot.

## Harness-only deviations

| Deviation | Why | Effect on stock |
|-----------|-----|-----------------|
| `/var/{lock,log,run,state,tmp}` created first | stock S10boot creates them (`/etc/init.d/boot:157-162`); `/var` links to `/tmp` | `procd_lock` can open `/var/lock/procd_mcu_update.lock` |
| `/usr/bin/keybox` stand-in | no keybox | it prints `key = value` for `model`, `board`, `struct_ver`, which stock `get_sn_mac.sh` reads unmodified; the real keybox output format is unconfirmed |
| `/usr/share/klipper/fw` replaced (`K2_FLASH_FWROOT`, `mcu_update_peer` only) | no stock image may reach a recording | `mcu_update` selects and flashes synthetic files with stock names |
| no `ubusd` | no procd | rc.common's `procd_close_service` fails after `start_service` with `Failed to connect to ubus` on stderr |
| devices are PTYs | no hardware | termios calls succeed and baud is stored but not applied; modem-control ioctls and RS485 driver settings are not exercised |
| `env -i` with `PATH`, `TZ=UTC` | podman sets other variables | procd's environment for init scripts is unconfirmed; `TZ` only changes the rendering of the masked timestamps (glibc looks for `/share/zoneinfo/UTC`, which is absent, and falls back to UTC) |
| qemu-user | armhf on x86 | instruction timing differs; tool timeouts are wall-clock and stay as stock set them |
| `Node`'s `A1` rule is the host's form: its class address twice (`tests/recorded/mcu_util_485.cli.txt:117`), answered at any own address and in any mode | the host's frame is recorded for every class; the model does not hold each board's own check | the model can answer where a board would not: the CFS box app answers `A1` only while its own address is `FE`, then to any payload with `p[0] <= FE` and `p[1] >= FE` (`notes/boards/cfs0_153.md:241-242`) |
