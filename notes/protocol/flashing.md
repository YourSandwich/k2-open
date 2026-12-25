# Flashing the K2 Plus boards

You need this page when you write an updater for the boards. How the printer updates itself, and what can break, is on
[Updates](../../docs/updates.md).

How the stock K2 Plus (`CR0CN240110C10`, internal `F008`) firmware updates every flashable board: the
main MCU, the nozzle MCU, the device behind the nozzle MCU, the closed-loop motor boards, the belt
tensioners, the RFID reader and the CFS boxes. It covers what an updater has to send, what it can rely
on, how stock fails, and how a board is recovered. It is written for anyone building their own updater.

The tools and the update script are the same in stock `1.1.7.0`, `1.1.8.0` and
`1.1.8.2`. Everything here was established from the stock tools' disassembly and
from running them in the stock root filesystem against emulated devices, except
the sections "Writing the main or nozzle board by hand" and "Seen live", which
come from one printer. What still needs a real printer is listed at the end.

**Evidence.** "decode" refers to `notes/mcu_util.decode.md` and
`mcu_util_485.decode.md`. "Recording" and "calls" are runs of the stock tools and of the
update script against device models, with the case's name. The recordings belong to
the rewritten tools and stand beside them, in `tests/flash/`.
**The models are not device specifications.** They show what
the stock *tool* sends and how it reacts to a given reply. What a real board
sends is listed under "Needs live confirmation".

## The boards and how each is flashed

| Board | Port | Tool | Line | Images |
|-------|------|------|------|--------|
| main MCU `mcu0` (GD32F303) | `/dev/ttyS2` | `mcu_util` | UART 115200 8N1 | `fw/F008/mcu0_<hw>_G32-*.bin` |
| nozzle MCU `noz0` (GD32F303) | `/dev/ttyS3` | `mcu_util` | UART 115200 8N1 | `fw/F008/noz0_<hw>_G30-*.bin` |
| the device behind `noz0` (stock calls it `extruder`) | `/dev/ttyS3`, through `noz0` | `mcu_util` | UART, via `noz0`'s transparent mode | `fw/F008/<tag>*.bin` |
| motor boards (closed-loop steppers) | `/dev/ttyS5` | `mcu_util_485` | RS485 230400 | `fw/F008/motor/` |
| belt tensioners | `/dev/ttyS5` | `mcu_util_485` | RS485 230400 | `fw/F008/belt/` |
| RFID reader | `/dev/ttyS5` | `mcu_util_485` | RS485 230400 | `fw/F008/rfid/` |
| CFS boxes | `/dev/ttyS5` | `mcu_util_485` | RS485 230400 | `fw/cfs/` |

Evidence: `/etc/init.d/mcu_update:280-310` (ports, directories),
`mcu_util_485.decode.md` "Image selection". A K1
`bed0` on `/dev/ttyS4` is handled the same way as `mcu0`; the K2 Plus skips
it.

### UART boards: `mcu0`, `noz0`, and the device behind `noz0`

Each step is a separate run of `mcu_util`, one command per run (decode
"Protocol"). The sequence stock uses at boot, per board (calls `current`,
`outdated`):

1. Handshake: send `75`. The bootloader answers `75`.
2. Read the version: send `00 FF`. The reply is 25 ASCII bytes and their
   checksum (`~sum8`, below), e.g. `mcu0_140_G32-mcu0_022_000`. The part
   before `-` is the **hardware tag**, the part after it the **app version**.
3. Pick the image whose file name starts with the hardware tag. Exactly one
   must match.
4. If the app version differs from the image's (any difference, older
   included), flash:
   1. sector size: send `03 FC`, reply `[s, ~s]`;
   2. update request: send `01 FE`, reply `75 8A`;
   3. length: the image size as 4 bytes LE, then `~sum8` of those 4; reply
      `75 8A`;
   4. data: the image from offset 0 in blocks of `s * 1024` bytes (for
      `s` 1-17), each block followed by its `~sum8`. Reply after each block:
      `[status, ~status]`, `20` when the whole image is written, anything
      else but `1F`/`21` to continue.
5. Start the app: send `02 FD`, reply `75 8A`. Stock skips this after an
   update of the device behind `noz0` (`-n`), and after a failed version read
   (a stock bug, below).

The device behind `noz0` is reached by first sending `04 FB` to `noz0` (a
2-byte reply starting `75`), which puts `noz0` into transparent mode. The
same `mcu_util` protocol then runs over `/dev/ttyS3`. Afterwards `05 FA`
(likewise) leaves transparent mode (`mcu_update:170-241`; recording `-t`,
`-e`).

### RS485 boards: motors, belts, RFID, CFS

One run of `mcu_util_485` does everything, in phases (decode "The update
run"). Frames are the RS485 frames of `notes/protocol/msgblock_485.md`:
`F7 addr len state func data crc8`, state always 0 from the host.

Before that run stock starts the tool once with `-c`. That run sends one broadcast, `0B 00` to `FF`, which sends a
board that is running its app **into** its bootloader, where the next run can flash it. The motors were seen to obey
it. The RFID reader's app resets on it, by its code. The belt boards and the CFS answered nothing after it ("Needs
live confirmation").

1. **Discovery.** `A1` to each class address with that address twice as
   data: `FD FD` motors, `FC FC` belts, `FB FB` RFID, `FE FE` CFS. Every board of that class answers from its
   current address with `[type, mode, uniid x12]`: type 1 CFS, 2 motor, 3
   belt, 4 RFID, 10 CFS-Pro; mode 1 bootloader. An app's mode differs by
   board: the CFS box app answers 0 (`notes/boards/cfs0_153.md`,
   `A1` handler, `0x0800aafe`).
2. **Addressing.** `A0` to the class address with `[new_addr, uniid x12]`.
   The board answers from the new address. Stock assigns CFS from `01`,
   RFID from `11`, belts from `23`, motors from `85`.
3. **Boot commands**, `F0` to the board's address, a 1-byte subcommand:
   `00` version (reply: 25 bytes), `03` sector size (reply: 1 byte), `06`
   erase private flash (CFS only), `01` update request (reply `75`).
4. **Data.** One `F0` frame with the image length (4 bytes LE, reply
   `75`), then `F0` frames of raw image bytes: blocks of `-4 * s` bytes for a
   negative sector byte `s` (252 at most), reply `75` per block and `20` on
   the last.
5. **Start**: `F0 02`, reply `75`.

Only boards that answered discovery **in bootloader mode** are flashed by
stock.

**A warm `-f` run is not safe while the belt apps run.** Stock runs this tool
at power-on (`S13`), with every board in its bootloader. Warm, with klipper
stopped, the belt boards stay in their app, whose receive buffer has no bound
(`notes/issues/belt_mdl.md`, "Belt boards that answer without being asked"). In one
such run the update drew frames from the belts' addresses `21` and `22`, and
the tool accepted no reply from any board after them.

## Recovery and bricking risk

Both protocols carry only the app image, with no flash address: the
bootloader decides where it goes, and nothing in the stock flow writes a
bootloader (decode "Protocol" / "Frames"). *Inference*: an interrupted or
failed app flash leaves the bootloader intact, so a board is recovered by
power-cycling it (stock: `/usr/bin/mcu_reset.sh` with no argument cuts MCU
power for 2 s) and flashing again. The four motors and the tag reader did so on
a printer ("Seen live"); for the belts and the CFS it is an inference.

### A board stock can never reflash

**RS485 motor, belt and RFID boards whose reported version is invalid.**
`mcu_util_485` builds the image search from the version the board reports
(its first 12 characters are the file filter) and requires `_` at offsets 4
and 8 of it. A board that reports an empty or malformed version gets
`invalid version:` and is skipped, before the force check, so `-f` does not
help either. A motor or tag reader whose write broke off still reports its
hardware part and is written again ("Seen live"; decode "Image selection";
recording: motor whose version read stays silent: `invalid version: `, status
`none`). CFS boxes can still be flashed through `-j <json>`, which names the
image by the board's uniid, and the UART boards get a forced update on an
invalid version (`mcu_update` `invalid_version`).

**What an updater must do instead.** Do not derive the image from the
version the board reports. Identify the board by its discovery reply (type
and uniid) and its address, and keep the board-to-image mapping in the
updater: a manifest of hardware tag per board, plus a saved record of the
last good tag per uniid. Then flash a board that answers in bootloader mode
even when its version is empty or invalid, with the image the manifest names
for it. The CFS `-j` path shows the protocol itself does not need the
reported version at all.

### Ways stock leaves a board stranded

| What happens | Result | Recovery | Evidence |
|--------------|--------|----------|----------|
| `mcu_util -g` fails after a good handshake | `mcu_update` sends neither update nor start-app: the board stays in its bootloader, version `"unknown"` | power cycle, re-run | calls `version_fail` |
| the 26 version bytes reach `mcu_util -g` in two reads | it prints `need more data, get 15, need len 26`, then the version, and exits 0. `mcu_update` takes both lines as the version, its test `[ $version != "unknown" ]` ends with `sh: more: unknown operand`, and it sends neither update nor start-app: the board stays in its bootloader, also with a good program | power cycle | the script (`mcu_update:51`, `:387-404`), its test run in stock's shell; seen in an emulator whose serial line hands over single bytes, in no log of a printer. Log line: `get_version need more data` |
| `noz0` refuses exit-transparent (`05 FA`) | `mcu_util` stops re-sending and times out; `noz0` may stay transparent | power cycle | recording `exit=['0000']` |
| `mcu_util` sector byte 18-127 | the tool aborts (SIGABRT) after the update request and length were accepted | power cycle, re-run | recording `sector` 18 |
| RS485 sector byte 0 | no data is sent, but the board is started and reported `ok` with the new version | none with stock while the board reports 0: every run repeats the same false `ok` | recording `sector` 0 |
| several RS485 boards answer discovery in the same instant | only the last reply survives the tool's single receive slot; the others are never addressed or flashed | re-run | decode "The receive path" |
| an RS485 reply arrives in two reads with its last 1-3 bytes late | the tool discards it; three such replies fail the step | re-run | recording `split` 3 |
| a noise burst that starts with `F7` comes on the RS485 line | the frame check takes the burst as a frame head with len `0xFC` and waits for 255 bytes, so every later reply sits unread; the tool's resends on silence reach boards that do answer, which take a repeated request as the length and the next frame as the data and report `20`; every board after the first fails, its app erased | full power cycle, then the boot-time run reflashes them | seen live, below |

An updater should end every path with start-app or a power cycle, retry the
handshake, version and exit-transparent steps, and check what it wrote
(`notes/issues/flashing.md`, "If you write an updater").

## The UART protocol (`mcu_util`)

**Line.** `open(port, O_RDWR)`; 115200 baud, `VTIME` 1, `VMIN` 0, flushed
before and after (decode). Only the bits stock names change:
`CS8` with `CSIZE`, `CSTOPB` and `PARODD` cleared; `ISIG`, `ICANON`, `ECHO`,
`ECHOE`; `INPCK`, `INLCR`, `IGNCR`, `ICRNL`, `IXON`, `IXOFF`; `ONLCR`, `OCRNL`,
`OFILL`, `OFDEL`, `NLDLY`. Every other bit stays as the port had it, among
them `PARENB`, `ISTRIP`, `IGNBRK`, `BRKINT`, `PARMRK`, `IEXTEN` and `OPOST`. A
port that another program left with parity or `ISTRIP` is flashed with them.

**Checksum.** `~sum8`: the 8-bit sum of the bytes, inverted. A single byte
`b` is followed by `~b`, so `75 8A`, `00 FF`, `20 DF` (decode "Checksum").

**Commands and replies.**

| Step | Host | Accepted reply |
|------|------|----------------|
| handshake | `75` | first byte `75` (1 byte is enough) |
| enter transparent | `04 FB` | 2 bytes, first `75` |
| exit transparent | `05 FA` | 2 bytes, first `75` |
| version | `00 FF` | 26 bytes, `~sum8` of the first 25 equals the 26th |
| sector size | `03 FC` | `[s, ~s]` |
| update request | `01 FE` | `75 8A` |
| length | size LE32, `~sum8` | `75 8A` |
| data block | block, `~sum8` | `[status, ~status]`: `20` done, `1F` no ack, `21` flash fail, anything else next block |
| start app | `02 FD` | `75 8A` |

The tool checks only those bytes; extra bytes are ignored. It prints the 25
version bytes with every byte outside `[0-9A-Za-z_-]` shown as `0`.

**Block size** from the sector byte `s` (signed): `s * 1024` for 1-17;
`-4 * s` for negative `s` (4-512 bytes); for 0 the tool prints `invalid
sector size!` and sends no data. For 18-127 it aborts (above).

**Retries and failures** (decode "Failures and retries", "Data transfer"):

- handshake and update request: no retry; a bad reply fails the run;
- enter transparent: 3 tries, 500 ms apart;
- version, sector size, length, start app: 3 tries;
- exit transparent: a bad reply makes the tool stop sending and time out;
- data: a `1F` or a bad reply checksum restarts the whole image from the
  update request; the third such error in one run, on any block, fails it;
- a `21` fails the run at once;
- silence: the tool waits 1 s at a time, and three silent seconds in a row
  end the run;
- a reply one byte short of its step (1 of 2 bytes, 25 of the version's 26)
  is kept. The next 1 s timeout judges the half-filled buffer as a failed
  reply, and the following reply lands after the kept bytes, judged out of
  line once. A version or sector step recovers on its retries (recorded: three
  sends, exit 0). A 1-byte request reply fails at once (exit 2). A 1-byte
  data ack restarts the image from the request, whose `75 8A` then fails
  (`update_start fail`, exit 2) with the board left mid-image.

**Timing.** The tool sends each command up to 100 ms after the previous
step finished: at most one data block per 100 ms (decode "Timing").

**Exit codes**: 0 done, 1 no reply, 2 a step failed, 134 the abort above,
255 a setup error (no port, port or image not openable). An unknown option
prints `Unknown parameter.` and exits 1, the same code as no reply; `-h`
prints the usage and exits 0. An image that opens but cannot be read, such as
a directory, ends in SIGSEGV, 139 from a shell (quirks below). One quirk is part
of stock behaviour on the printer: the first 1 s timeout before anything has
been read counts as a failed reply. A handshake with no answer fails after 1
s, and every other command is re-sent once (decode "The first timeout counts
as a failed reply", with the proof that this holds on the device).

## The RS485 protocol (`mcu_util_485`)

**Line.** `open(port, O_RDWR)`, raw, `-b` speed (stock passes 230400; the
tool defaults to 460800; 115200, 9600 and 1000000 are also accepted, any
other value means 230400). Frames as in `notes/protocol/msgblock_485.md`.

**Frames the host sends** (decode "Frames"):

| Func | Address | Data |
|------|---------|------|
| `0B` into the bootloader (a board in its app; "Needs live confirmation") | `FF` | `00` (`-c` only; klippy's `auto_addr` sends `01`) |
| `A1` get slave info | class address | the class address twice: `FD FD`, `FC FC`, `FB FB` or `FE FE` |
| `A0` set slave address | class address | `new_addr, uniid x12` |
| `F0` boot command | the board | a 1-byte subcommand, the 4-byte length, or a data block |

**Replies the tool reads**: `A1` and `A0`: `[type, mode, uniid x12]`, the
board identified by the frame's address (`A1`) or by the uniid (`A0`, which
then adopts the frame's address). `F0`: the version (25 bytes), the sector
byte, or a status: `75` ACK, `20` DONE, `1F` NACK, `21` FAIL, `FF` NONE.

**Sequence and timing**: discovery per class, 3 tries for motors (until 4
found), belts (until 2) and CFS (until 4), 1 for RFID. Each try waits 1 s
and then sleeps 1 s (RFID: 0.5 s). Addressing: `A0` waits 1.5 s, 2 tries for
CFS, 1 for the others. Boot commands wait 500 ms, 3 tries **on silence
only**. Any frame with a known function code ends a wait, a NACK or another
board's frame included. So a refused step is not retried: the tool carries
on and only judges, at the end of the data phase, whether the board sent
`20` (decode "What counts as an answer").

**Block size**: `-4 * s & 0xff` for a negative sector byte `s`, so 4-252
bytes. `C0`, and every positive `s`, give 0: nothing is sent and the update
fails. `00`: see "Recovery".

**Which boards and images** (decode "Image selection"): only bootloader-mode
boards with an address in `01`-`EF`. Images come from `<dir>/<motor|belt|rfid>`
or `dirname(<dir>)/cfs`, picked as the one file whose name starts with the
first 12 characters of the reported version, and opened as `<first 25
characters of the name>.bin`. Motors, belts and RFID update on any
difference at version offsets 18-24 (0-based). CFS update when the board has no
app, its app is `000_000`, or its app number is below the `app_ver` in
`fw/cfs/version.json`, and never without that file. `-f` forces the update;
`-j <json>` flashes only the CFS boards it lists by uniid.

## Images

Raw app binaries, sent byte for byte (`notes/mcu_update.images.md`).
At offset `0x200` each carries a 12-byte app version equal to the file name's
part after `-`, a CRC-16 of the whole file taken with the CRC and the size
zero (polynomial `0x1021` in the older GD32 images, `0x8005` in the newer
ones; `notes/mcu_update.images.md`, "Layout"), and the image size as
4 bytes LE. The hardware tag is only in the file name. The four
`fw/F008/motor` images are the same bytes under four hardware tags. `mcu0` and
`noz0` apps link at `0x08003000`,
behind the bootloader.

## When stock runs the update

- At every boot: `/etc/rc.d/S13mcu_update`, after `boot`. klippy (`S55`)
  waits for it, `board_init` (`S20`) does not (`DEPEND` lines).
- On demand: `master-server` runs `FORCE=mcu0|noz0|bed0
  /etc/init.d/mcu_update start`, and `upgrade-server` runs `CFS=1 ... start`
  and names `/tmp/cfs_update.json` (strings in those binaries; when and in
  what order they run them is not decoded).
- Order within a run: handshake `mcu0`, then `noz0`. If `noz0` answers:
  transparent mode, both `mcu_util_485` runs, the device behind `noz0` and
  exit transparent. If transparent mode fails, or `noz0` does not answer,
  only the `mcu_util_485` runs. Then `mcu0`'s and `noz0`'s versions, and their
  update or start.
- The results go to `/tmp/.mcu_version` (jshn, one line, `\/` escapes, ending
  in a newline) and `/tmp/.485_mcu_version` (json-c pretty print, no trailing
  newline), and the log to `/tmp/mcu_update.log`. Nine closed daemons read
  the version files.

`/usr/bin/fwtool` is OpenWrt's sysupgrade metadata tool (GPL-2.0, version
`2019-11-12-8f7fe925-1`) and plays no part in flashing the boards.

## How stock calls the tools

`/etc/init.d/mcu_update` and `/usr/bin/mcu_reset.sh` are open scripts and stay as they are. They call the tools
like this:

- `mcu_util -i /dev/ttyS2 -c`, then `-g`, then `-u -f <image>` or `-s` for mcu0;
- `mcu_util -i /dev/ttyS3 -c`, `-t`, `-g`, `-u -f <image> -n`, `-e` for noz0 and the device behind it;
- `mcu_util_485 -i /dev/ttyS5 -d <fw> -b 230400 -c`, then the same without `-c`, with
  `-j /tmp/cfs_update.json` when `CFS=1`.

`mcu_reset.sh` switches the MCUs' power on GPIO 140: `enable`, `disable`, and with no argument a 2 s power cycle.
The tools never call it.

## Writing the main or nozzle board by hand

Stock's own `mcu_util` writes the image it is given, without a version check. This was done four times on one printer:
first with stock's files, then with the byte-identical images `firmware/main_and_nozzle/build.sh` makes. Each time
the flash was read back afterwards and held the image, and the bootloader and the rest of the flash were unchanged.

**Before you do it.** It writes to a board of your printer. A wrong file does not start (the bootloader checks a CRC), and
the board can be written again, see `notes/protocol/boards_bootloader.md`. Nobody has tried this on another printer.
The steps, on the printer, with nothing printing and everything cold:

| Step | Command | Go on only if |
|---|---|---|
| stop Klipper | `/etc/init.d/klipper stop` | no `klippy.py` process is left |
| nothing else flashes | `pidof mcu_update mcu_util mcu_util_485` | it prints nothing |
| cut the boards' power for 2 s | `/usr/bin/mcu_reset.sh` | exit code 0 |
| handshake, 1 s later | `/usr/bin/mcu_util -i <tty> -c` | exit code 0 |
| write | `/usr/bin/mcu_util -i <tty> -u -f <image>` | exit code 0 and `app_run` in its output |

`<tty>` is `/dev/ttyS3` for the nozzle board and `/dev/ttyS2` for the main board. The image is the board's file in
`/usr/share/klipper/fw/F008/`. The handshake has to come within 15 s of the power cut. Run the write so that a lost
network connection cannot stop it. Then switch the printer off and on.

- **After any error send nothing more.** A second `-u` in the same session writes to the wrong place. Start again at
  `mcu_reset.sh`.
- One line `select time out, state = 16` during the write is normal on the main board. The tool gives up after three.
- Do not start Klipper while a board has no working app. `master-server` would answer the connection error by flashing on
  its own (`notes/protocol/master_server.md`, "What it does by itself").

## Seen live

One K2 Plus during its stock update from `1.1.4.11` to `1.1.7.0`,
from the update log, the version file and the kernel log of
each boot.

- **Flash times**, power-cycle boot, `update cost time`: motors 15295-15935 ms
  each for the 116396-byte `081` image; RFID 1603 ms (21040 bytes); CFS
  13777 ms, after `state: erase_flash, get ACK`; the device behind `noz0`
  (`mot2_022_C30-mot2_002_077` to `081`) about 47 s through transparent mode.
  Each RS485 board flashed ends `update: ok`, so each sent `20` on its last
  block.
- **A lost block**, measured: on the first boot two blocks to `0x85`, 0.8 s
  apart and the first 8.5 s into its transfer, got no `75` within the 500 ms
  `F0` wait. The answers to the repeats came 7.1, 25.5 and 7.0 ms after them,
  so the motor itself was not slow. On the power-cycle boot one block to
  `0x86`, 10.7 s in, got none, and the one repeat went through. Reasoned:
  blocks carry no number, so a motor that had taken one, its `75` late or lost,
  would have written the repeat as well. `0x86` had not taken its block: it
  ended `update: ok` and runs its program. Nor had `0x85` its second one: a
  `75` seems to take 25.5 and 7.1 ms in turn, the 302-304 ms since the answer
  to the first repeat fit 18 blocks (17 give 296, 19 give 330), so a slow one
  was due, and its repeat was slow. For the first block of `0x85` it cannot be
  told. That the motors' bootloader takes a repeat for a new block was not
  read, only in those of `mcu0` and `noz0`.
- **The jam** (the table above), measured: on the first boot two 5-byte bursts
  (`d9 71 ef fd ff`, `f7 b3 fc fd d5`) were read 2.4-4.2 and 4.4-6.2 ms after
  the start of those two sends to `0x85`, counted back from the end of the wait
  (500.3-502.1 ms in the same log, 36 of 38 at most 501.5). A block of 128
  bytes, 134 with its frame, is 5.8 ms on the line at 230400 baud, and the
  quickest answer to a block took 7.0 ms: the bursts came while the block was
  still going out, the second at the latest right behind it, so they are not
  the motor's answer. They are no clean piece of a block either: none of the
  910 holds one, at any bit, straight or inverted. The first was dropped with
  the next answer, and the transfer went on. After the second the log shows
  `msglen = 0xfc` to the end of the run and a buffer that grows to 103 bytes
  holding, in order, the burst, the `75`s of `0x85` to its two repeats and
  `75 75 20` from each of `0x86`-`0x88` and `0x11`: the answers to the tool's
  resent request, read as length and data. The run ended `update fw bin fail!`
  for all five. Not known: what sent the bursts, or whether it was the host's
  own line. Only the motors and the RFID board had answered that boot's search;
  neither `1.1.4.11` boot (no flashing) logged a burst, nor did the power-cycle
  boot, in which all boards answered it.
- **Recovery**: after a host-only reboot, with the boards still powered, no
  board answered discovery. After a full power cycle every board answered
  unaddressed in boot mode. The motors reported `mot2_023_C30-` and the RFID
  `rfd0_010_G21-`, the boot part with an empty app part; the tool marked them
  `need` and reflashed them. A full power cycle is the proven recovery.
- **How long they wait by themselves**, `1.1.8.0`, two starts after a power-off,
  `0B 00` left out. In one the updater asked from 14.7 s of the kernel's clock
  on: all four motors, both belts, the RFID board and the CFS box answered from
  their bootloader. In the other it asked first at 42.9 s: no motor and no belt
  answered, and the motors did after `0B 00`. Stock's own start asks at about
  14 s, so it finds the motors in their bootloader whatever app they carry.
- **A longer image**: the motors' bootloader took 118,248 bytes, 1,852 more
  than stock's, on all four boards each time, `update: ok`, and the app
  started from it. In the 16 writes of that image and back, one block to
  `0x86` got no answer, and the one repeat went through.
- **The MCUs at `S13`**: after each warm reboot (one on `1.1.4.11`, two on
  `1.1.7.0`) `mcu_update`'s handshake on `ttyS2` and `ttyS3` failed
  (`ret=2`); after the cold power-on it succeeded (`mcu0 ready`, `noz0
  ready`) and both started their app. Whether they are unpowered or in their
  app after a warm reboot is not known.
- **Belts**: they report `bet2_023_C03-bet2_000_001`; `1.1.7.0` ships only
  `belt/bet0_023_C03-bet0_000_001.bin`, so the 12-character filter matches no
  file, the tool prints `we should keep only one firmware file for
  bet2_023_C03 board!` and marks them `none`: stock never flashes them.
- **The device behind `noz0`** reports `mot2_022_C30-mot2_002_077` and gets
  `mot2_022_C30-mot2_002_081.bin`.

## Needs live confirmation

- Each real bootloader's replies: its sector byte, its per-block status as
  logged in a verbose run, whether it answers `F0` in app mode, and how long
  exactly it waits for a handshake after power-on ("Seen live" has two starts).
- What `mcu_util_485 -c`'s `0B 00` broadcast does, board by board. Boards in
  their app, seen on one printer: after the broadcast, discovery found the four
  motors in boot mode, so the motor app goes into its bootloader on it and the
  bootloader stays for the run (`notes/boards/mot_023.md`, "Reboot
  and update"). No belt and no CFS box answered its three discovery
  requests. Not known: whether a board already in its bootloader stays in it, and whether
  the belt and CFS apps answer at all after it.
- Whether the belt, CFS and `noz0`-side bootloaders survive an interrupted
  flash as the motors and RFID did.
- What sends the noise bursts, what else a block is lost to, and how often.
- The 16-bit value at image offset `0x20c`, and whether a bootloader checks it
  and the size.
- How often simultaneous discovery replies and split frames lose replies on
  the real bus.
- That the Allwinner kernel keeps upstream ARM `copy_thread` (the
  first-timeout quirk's proof).
