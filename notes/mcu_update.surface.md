# mcu_update: surface

You need this page when you change or replace the script that updates the boards at every start. In plain words that is on
[Updates](../docs/updates.md).

The open half of the stock `1.1.7.0` flash chain: the init script that runs the closed
tools, the MCU power script, and how the rest of the system starts and reads them.

| File | Size | sha256 |
|------|------|--------|
| `/etc/init.d/mcu_update` | 495 lines, 14178 B | `fe2b542886c22d345e5f83dfcb9248749415647b4dfdf2fa57deae0fc9a2501e` |
| `/usr/bin/mcu_reset.sh` | 67 lines, 1021 B | `1c436606d7bcc7b3a8811c623dbc9be7dbe128ee21df00ec177ecc6ee1408d3c` |

Evidence:

- **script**: `etc/init.d/mcu_update:<line>` and the other open files, cited by line.
- **calls**: `tests/recorded/mcu_update.calls.txt`, from `python3
  tests/flash/capture.py mcu_update <dir>`. Each case runs the genuine
  `/etc/init.d/mcu_update start` in the flash harness. The harness swaps `mcu_util` and
  `mcu_util_485` for a recording stub that answers from a declared table in
  `tests/flash/stubs/<scenario>.tsv`. The stub records every call as `<mode> <argv>`,
  where mode is `t` between a successful `-t` and a successful `-e`, and `-` otherwise.
  Two full runs were byte-identical. The stub outputs are inputs chosen to drive each
  branch, not observations. In particular, the tags the device behind noz0's
  transparent mode reports (`mot2_022_C30-...`, `ext0_000_X00-...`) are synthetic.
- **silent**: `tests/flash/run.sh <dir> tests/flash/specs/silent.py
  /etc/init.d/mcu_update start` with the stock tools against silent PTYs at
  `/dev/ttyS2..5` (33 s; two runs identical with the timestamps masked).
- **strings**: `strings` over the closed daemons. A string shows that a
  binary can run a command, not when or in what order.

## How it runs

- **At boot**: `/etc/rc.d/S13mcu_update`, `START=13`, `DEPEND=boot`,
  `USE_PROCD=1` (`script :3-6`). rc.d order: `S10boot`, `S13fstab`,
  `S13mcu_update`, `S20board_init`, `S54klipper_mcu`, `S55klipper`, `S99app`
  (`ls etc/rc.d`). `DEPEND=fstab,mcu_update` is declared by `app:6`,
  `dropbear:12`, `klipper:5`, `klipper_mcu:5` and `moonraker:5` (all in
  `etc/init.d/`).
- **Entry**: rc.common `start` runs `rc_procd start_service`:
  `procd_lock`, `procd_open_service` (`json_init`), the script's
  `start_service`, then `procd_close_service`, which calls `ubus call service
  set` (`etc/rc.common`, `lib/functions/procd.sh:48-108`). `start_service`
  exits 1 if `/usr/bin/mcu_util` is not executable (`script :486-495`),
  otherwise it runs `auto_update`. `auto_update` sources `jshn.sh` and calls
  `json_init` again, which discards procd's half-built service object
  (`script :246`, `:322`). In the harness the final `ubus` call fails with
  `Failed to connect to ubus` on stderr, after `start_service` has returned
  (silent, calls).
- **Re-runs from the closed daemons** (strings): `master-server` holds
  `FORCE=mcu0 /etc/init.d/mcu_update start`, `FORCE=noz0 ...` and `FORCE=bed0
  ...`. `upgrade-server` holds `CFS=1 /etc/init.d/mcu_update start` and
  `/tmp/cfs_update.json`. No binary holds `FORCE=extruder`, which the script
  checks for (`script :357`). In both daemons the strings
  `/etc/init.d/klipper stop` and `/usr/bin/mcu_reset.sh` sit next to these
  commands. *Inference*: stop klippy, power-cycle the MCUs, then update. The
  order is not decoded.

## Inputs

| Input | Read by | Values that matter |
|-------|---------|--------------------|
| `get_sn_mac.sh model` | `script :248` | `F008`, `GS-03`, `F028`, `F012`, `F021` -> `fw_dir=F008`, `skip_bed0`, `need_extruder`; `CR-K1`, `CR-K1 Max` -> `fw_dir=K1`; else none (`:289-303`) |
| `get_sn_mac.sh board` | `:249` | `CR0CN240110C10`, `CR0CN240319C13`, `CR0CN240319C14`; else none (`:280-310`) |
| `get_sn_mac.sh structure_version` | `:250`, `:178` | `1` on `F008` skips the full RS485 run (`:189`) |
| `FORCE` | `:333`, `:347`, `:357`, `:381` | `mcu0`, `bed0`, `noz0`, `extruder` |
| `CFS` | `:252`, `:316` | `1` adds `-j /tmp/cfs_update.json` |
| `/dev/ttyS2`, `S3`, `S4`, `S5` | `:287` | all four must exist, else `fw_dir` stays empty |
| `$FW_ROOT_DIR/$fw_dir` | `:312` | must be a directory |

For a known board the device map is fixed (`:282-285`): mcu0 `/dev/ttyS2`,
noz0 `/dev/ttyS3`, bed0 `/dev/ttyS4`, RS485 `/dev/ttyS5`. With no `fw_dir`
or no directory the script runs `exit 1` before `json_init`. Nothing is
logged, nothing is called and no version file is written (calls `K2_MODEL=X`,
`K2_BOARD=X`). `fw/F012`, `fw/F038` and `fw/K1` ship in the rootfs. This
script never selects `F012` or `F038`, and no other rootfs file names them
except the opkg list `usr/lib/opkg/info/klipper.list` (`command grep -a -r`).

## Call graph

Order for a known F008 board, from `script :320-481` and calls `current`:

1. `fw_dir: F008` on stdout (`:320`), then `json_init`.
2. `mcu_util -i /dev/ttyS2 -c`: mcu0 handshake. Then, on K1 only,
   `mcu_util -i /dev/ttyS4 -c` for bed0.
3. `mcu_util -i /dev/ttyS3 -c`: noz0 handshake.
   - **Handshake ok, F008** (`extruder_update`, `:170-241`):
     1. `mcu_util -i /dev/ttyS3 -t` enters transparent mode.
     2. If it succeeded: `mcu_util_485 -i /dev/ttyS5 -d <fw> -b 230400 -c`
        (output discarded), then, unless F008 with `structure_version` 1,
        `mcu_util_485 -i /dev/ttyS5 -d <fw> -b 230400 [-j
        /tmp/cfs_update.json]` (output logged).
     3. `mcu_util -i /dev/ttyS3 -g`, now answered by the device behind noz0
        (the script calls it `extruder`), and the version compare. If an
        update is due: `mcu_util -i /dev/ttyS3 -u -f <image> -n`.
     4. `mcu_util -i /dev/ttyS3 -e`, whatever the outcome of the steps
        before.
     5. If `-t` failed: both `mcu_util_485` runs anyway, with no
        transparent mode and no `-e` (calls `transparent_fail`).
   - **Handshake failed**: both `mcu_util_485` runs (calls `noz0_down`;
     silent).
4. mcu0, if its handshake succeeded: `-g`. If the version is not `unknown`,
   either `-u -f <image>`, when an update is due, or `-s`. Then bed0 (K1) and
   noz0 the same way (`:386-464`).
5. `json_dump > /tmp/.mcu_version` (`:481`).

Branch behaviour, each shown by the calls case in brackets:

- An update with auto start: `-u -f`, no `-s` (`outdated`). The extruder
  update passes `-n` and leaves the start to the device (`outdated`).
- Version read failed (`-g` exit non-zero): neither `-u` nor `-s` is sent, so
  that board is never told to start its app (`version_fail`).
- No unique image for the tag: `-s` (`nomatch`).
- `FORCE=mcu0`, `noz0` or `extruder`: that board is updated even when its
  version matches. `FORCE=bed0` changes nothing on F008, where bed0 is
  skipped (`FORCE=...` cases).
- `CFS=1`: the second `mcu_util_485` run gets `-j /tmp/cfs_update.json`.
- `structure_version` 1 on F008: only the `-c` run is made, and `struct
  version: 1` is logged (`K2_STRUCT_VER=1`). The full runs at `:191-194`,
  `:230-233` and `:370-373` are commented out.
- `GS-03` and `F012` behave as `F008`. `CR-K1` selects `K1`: bed0 on
  `/dev/ttyS4` is handled, with no transparent mode, no RS485 and no
  `extruder` entry.

## Image selection (`compare_version`, `script :77-115`)

- The tag splits at the first `-` (`awk FS="-"`): the hardware part
  (`mcu0_140_G32`) and the app part (`mcu0_022_000`).
- The tag is invalid if the app part has no `_` at 0-based offsets 4 and 8
  (`${fw_version:4:1}`, `${fw_version:8:1}`, `:63-75`). An invalid tag logs
  `get invalid fw version` and forces an update (`invalid_version`).
  `mcu_util_485` checks the same offsets of the whole version instead, which
  fall in the hardware part (`notes/mcu_util_485.decode.md`).
- The image is `ls "<hardware part>"*.bin` in the fw dir, a prefix match,
  and exactly one file must match. Otherwise the script logs `we should keep
  only one firmware file for <hw> board!` and no update happens. With no
  match, `ls` writes its error to the script's stderr (`nomatch`).
- Versions are compared as strings: 0-based offsets 18-24 of the reported
  tag (`${version:18:7}`) against the same offsets of the image name without
  `.bin`. That is the `NNN_NNN` of a 25-character tag like
  `mcu0_140_G32-mcu0_022_000`. Any difference triggers the update, so a
  downgrade happens too.
- So the hardware part the board reports picks the image: a 130 main board
  gets `mcu0_130_G32-mcu0_020_000.bin` and is never moved to 140
  (`mcu0_130`).

## Log, `/tmp/mcu_update.log`

`write_log` appends `[%Y-%m-%d %H:%M:%S] <message>` (`date`), creating the
file if needed (`:23-27`). Tool output is logged as one `write_log` argument,
so a multi-line output gets one timestamp on its first line (silent). The
output of the `mcu_util_485 ... -c` run is never logged. The message texts
are the script's `write_log` arguments with the device names and tags filled
in (calls).

## `/tmp/.mcu_version`

Written with `json_dump >` (truncate) on every run that gets past the board
and model check (`:481`). jshn's one-line form, ending in `\n`, with `/`
escaped as `\/`. The keys appear in the order `mcu0`, `bed0` (K1 only),
`noz0`, `extruder` (when `need_extruder`). Each value is `{ "serial":
"<tty>", "version": "<v>" }`:

```
{ "mcu0": { "serial": "\/dev\/ttyS2", "version": "mcu0_140_G32-mcu0_022_000" }, "noz0": { "serial": "\/dev\/ttyS3", "version": "noz0_130_G30-noz0_021_000" }, "extruder": { "serial": "\/dev\/ttyS3", "version": "mot2_022_C30-mot2_002_081" } }
```

| `version` | When |
|-----------|------|
| the reported tag | handshake and `-g` ok, no update (`current`) |
| the image name without `.bin` | update exit 0 (`outdated`) |
| `""` | handshake failed (`noz0_down`), or update failed (`update_fail`) |
| `"unknown"` | handshake ok, `-g` failed (`version_fail`) |
| `extruder`: `""` | transparent mode not entered or `-g` failed (`transparent_fail`, `version_fail`) |
| `extruder`: the image name | after `-u -n`, **whether or not the update succeeded** (`update_fail`) |

The `extruder` row is a stock bug: `ret=$?` after `output=$(fw_update_with_no_startup
...)` is the status of that function's last command, an `echo`, so it is
always 0 (`:207-208`, `:167`). `mcu0` and `noz0` use `ret=$(fw_update ...)`,
which captures the echoed code, and are right. The mcu0 and noz0 entries are
always present, because `mcu0_ready` and `noz0_ready` are `true` or `false`,
never empty (`:408`, `:466`).

The consumers are `app-server`, `audio-server`, `burn-server`,
`display-server`, `master-server`, `Monitor`, `upgrade-server`,
`web-server` and `wifi-server` (strings). They also read
`/tmp/.485_mcu_version`, and `app-server`, `display-server` and `web-server`
also read `/tmp/mcu_update.log`.

## Exit status

`exit 1` from `auto_update` for an unknown board or model, a missing tty or
a missing fw dir (`:312-314`; calls `K2_MODEL=X`). Otherwise 0 in every
captured case, including failed updates (calls; silent).

## `mcu_reset.sh`

The MCU power switch: GPIO 140 (comment `SOC: PE12 --> PIN: 140`), where `0`
is power on and `1` is power off (`mcu_reset.sh:3-36`).

| Call | Action |
|------|--------|
| `enable` | export GPIO 140 if not exported, `direction` out, value 0 (power on) |
| `disable` | value 1 (power off), unexport |
| no argument | `pwr_rst`: value 1, `sleep 2`, value 0. It assumes GPIO 140 is already exported |
| another single argument | `unsupport operation!` and the usage, exit 0 |
| two or more arguments | the usage, exit 1 |

- `board_init` (`S20`) runs `enable` at start and `disable` at stop
  (`etc/init.d/board_init:9-29`). It waits for `device_manager` and not for
  `mcu_update` (`S13`), so that `enable` can come while boards are written. It
  sets the level that is there already.
- `device_manager`, `display-server`, `master-server`, `upgrade-server` and
  `wipe_data` hold `/usr/bin/mcu_reset.sh` with no argument (strings), which
  is the 2 s power cycle.
- `/etc/init.d/klipper`'s `mcu_reset()` is unrelated: it restarts
  `klipper_mcu` (`etc/init.d/klipper:22-25`).
- It needs `/sys/class/gpio`, so it is read, not run, in the harness.

## `fwtool` (not in this chain)

`/usr/bin/fwtool` is the upstream OpenWrt `fwtool` package, version
`2019-11-12-8f7fe925-1`, GPL-2.0, maintainer Felix Fietkau
(`usr/lib/opkg/info/fwtool.control`). It appends and extracts sysupgrade
metadata and signature trailers. Its only callers are `lib/upgrade/fwtool.sh`
and `usr/libexec/validate_firmware_image`, the sysupgrade image checks
(`command grep -a -r` over the rootfs). It has no part in flashing the MCUs
and is not reimplemented here, since its source is public.

## Needs live confirmation

- Whether the MCUs are powered at `S13`, before `board_init` runs
  `mcu_reset.sh enable` at `S20`, which depends on GPIO 140's state from
  reset, and how long each bootloader waits for the handshake after power-on.
- What a board does when no handshake comes at `S13` (the script does not
  retry it: one `-c` per board per run).
- What the `0B 00` broadcast of `mcu_util_485 -c`, which every path sends
  before the full RS485 run, does to the belt and CFS apps, and whether a
  board already in its bootloader stays there. It sends the motor and RFID
  apps into their bootloader (`notes/issues/flashing.md`). The case in
  `tests/recorded/mcu_update.peer.txt` whose bus nodes obey `0B` by leaving
  the bootloader models the opposite and shows only what the tool does then.
- The tag the device behind noz0's transparent mode reports, and so which
  image the `extruder` path selects.
- The real `keybox` output, and procd's environment for init scripts.
- When and in what order `master-server` and `upgrade-server` run the
  commands above.
