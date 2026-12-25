# The chip maker's small tools

Nine files of Creality's system that Allwinner, the maker of the processor, wrote. Their sources are public, but most of them
carry no open licence. So this folder holds no line of them: it says where each file is published, which lines of it the
printer's version has, brings the few lines that are new, and builds the nine files on your PC. They are the same as the printer's, every byte that is loaded.

| File on the printer | What it does | Used by |
|---|---|---|
| `lib/libwifimg-v2.0.so` | the Wi-Fi manager: searches, joins, forgets and lists networks, opens an access point; all through `wpa_supplicant` and `hostapd` | `wifi-server` |
| `lib/libwirelesscom.so` | threads, locks, queues and log lines for it | the Wi-Fi manager |
| `usr/lib/libuapi.so` | shows video pictures on the display and holds the memory for them | `ai_capture`, `boot-play` |
| `bin/tinyplayer`, `lib/libtinymp3.so` | plays an MP3, WAV or PCM file | the start sound |
| `lib/libsetlbf.so` | makes a program write its output at once | `procd`, for services with a log |
| `sbin/ota-burnboot0`, `sbin/ota-burnuboot`, `lib/libota-burnboot.so` | write the first and the second start program into the storage | `swupdate`, in a system update |

**Do not try the two boot writers on a printer.** They replace what the printer starts from. After a mistake it does not start
at all, and only a cable to the board and the chip maker's own tool bring it back.

## Build and compare

`./build.sh --all` leaves them out. `./build.sh --all --vendor` downloads the sources, builds the nine files and compares them
with all the others. If a source cannot be downloaded, it says which, leaves the file out and goes on. No other program needs
them from you, and `install/` puts none of the nine on a printer.

For one part alone you need the firmware image once: `tools/stock_image.sh` fetches it.

```bash
programs/vendor-tools/build.sh libwifimg OUT       # one part; the parts: head of the file
tests/vendor-tools/parity.sh OUT                   # all parts, each compared with the printer's file
```

`fetch.sh` downloads each source at a fixed commit, checks its sha256 and keeps it in `~/.cache/k2-open/vendor-tools`. Two
finished pieces of Creality's files have no source beside them and are taken as they are published or written anew:

- `wpa_ctrl.o` and `os_unix.o` in the Wi-Fi manager: hostap's files of these names, compiled by the chip maker. They come out
  of the library in its kit.
- the volume in `libtinymp3.so`: no source is published. `audio_gain.c` is written from the machine code.

## How the versions were made

| Part | Published | What was changed |
|---|---|---|
| `ota-burnboot`, `tinymp3` | by Creality itself, for its Sonic Pad | `ota-burnboot.parts`; the player as it is |
| `libuapi` | in the chip maker's kit for this processor | `libuapi.parts` |
| `libwirelesscom` | in the same kit | `libwirelesscom.parts` |
| `libsetlbf` | by OpenWrt, in procd | nothing |
| `libwifimg` | only older and newer versions; the printer has 2.0.7 | `libwifimg.parts` |

A `.parts` list makes the printer's version of a file: it names the lines to take from the published files by their numbers,
and holds the lines that none of them has. These were written here from the machine code. After `fetch.sh libwifimg DIR` the whole source lies in
`DIR/src` and `DIR/include`.

The settings of the Wi-Fi manager in `/etc/wifi` are text files and not repeated here. What goes wrong in these files is in
[their list of issues](../../notes/issues/vendor_tools.md). Where each source comes from and what its head says is in
[docs/origins.md](../../docs/origins.md).
