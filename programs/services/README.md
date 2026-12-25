# Small services

Twelve programs and a library that run beside `master-server`, written again in C and C++ from firmware `1.1.8.0`. They do
what Creality's do, with the same log lines and [the same bugs](../../notes/issues/services.md). Nine of the twelve and the
library come out as the same bytes, see [below](#build-and-compare). What each of them does and talks to is in
[docs/services.md](../../docs/services.md), the drivers of the touch panels in
[`../touch-drivers/`](../touch-drivers/README.md).

Each folder has the name of its program. `libCrLog/CrLog.h` lists the calls of the older logger, [the newer
one](../fmtlog/README.md) has a folder of its own.

## The four servers

Most of each binary is code that `master-server` has as well: the table of paths, the shell helpers, base64 and the messages.
Those files are not here a second time. They stay in `../master_server/` (`ConfigFile/FileManager.c`,
`SystemCmd/SystemCmd.c`, `utils/base64.c`, `SystemProto/SystemServer.proto`). Creality's machine code of them is the same in
all six programs.

| Program | Own files |
|---|---|
| `Monitor` | `UserMain/monitor.c` |
| `audio-server` | `UserMain/Main.c`, `Message/ServerMessage.c`, `qlist/` |
| `wifi-server` | `UserMain/Main.c`, `Message/ServerMessage.c`, `Message/wifiServerWpa_T113.c` |
| `upgrade-server` | `UserMain/Main.c`, `Message/ServerMessage.c` |

`burn-server` was compared as a file and run in a container. **Neither Creality's nor this one was ever run here with a laser
head.** The comparison of `wipe_data` runs it in a container of its own, with a made-up tree, because it deletes files as
root.

## Build and compare

Each program is built and compared with Creality's as a whole: the libraries it links, the names, every byte that gets
loaded.

```sh
tests/master_server/headers.sh ~/.cache/k2-open/ms_headers calc_psd   # once; without the two words all but calc_psd, and no Boost
tests/services/parity.sh ~/.cache/k2-open/services             # all of them, or name some behind the folder
```

| Program | Result |
|---|---|
| `audio-server`, `burn-server`, `device_manager`, `device_query`, `ubus_call`, `mdns`, `wipe_data`, `calc_psd`, `boot-play`, `libCrLog.so` | the same bytes |
| `Monitor`, `wifi-server`, `upgrade-server` | five functions differ, as follows |

The five do the same: `same_steps.py` walks each beside Creality's from the first instruction through every branch, and both
do the same in every step. No form of the source that was tried made gcc put their instructions in Creality's order:

| Program | Function | What differs |
|---|---|---|
| `Monitor` | `Monitor`, `0x120ac` | the text for `report.sh` is loaded behind a jump, in Creality's in front of it |
| `wifi-server` | `PingCloud`, `0x12ba8` | the same instructions; the return of -1 has an end of its own |
| `wifi-server` | `ScanNetworks`, `0x13b34` | one comparison has its two sides swapped |
| `wifi-server` | `UserDisconnectNetworks`, `0x14684` | the block for a failure is in its place and not behind the end of the function |
| `upgrade-server` | `UpgradeThread`, `0x139a8` | the blocks of its loops are in another order, and one comparison has its two sides swapped |

One file can be compared word by word too. There is one table per file and program in
[`tests/services/parity/`](../../tests/services/parity), for the shared files too; the five functions have a `steps` line in
them, and the tables' heads say why:

```sh
python3 -I tests/master_server/static_parity.py tests/services/parity/Monitor/monitor/parity.tsv
python3 -I tests/master_server/same_steps.py OUT/Monitor/Monitor tests/services/parity/Monitor/monitor/parity.tsv
```

Then Creality's program and this one are started side by side, in Creality's root file system and without a network. They get
the same messages, and what they log, answer, open and run is compared:

```sh
tests/services/start_diff.sh mdns ~/.cache/k2-open/services/mdns/mdns ~/.cache/k2-open/services/mdns/start
```

Every program that would play, flash, delete or restart something is replaced by one that writes its command line down. The
scenes of the seven parts that run on their own are in [`tests/services/play/`](../../tests/services/play).

`wifi-server` pings a test server of Creality's on one setting. Its address is not in this repository:
`wifi-server/gen_address.py` reads it from the firmware image you downloaded.
