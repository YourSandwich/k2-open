# app-server

Source for `/usr/bin/app-server` of firmware `1.1.8.0`: Creality's program for the phone app. It connects to Creality's cloud
once you have agreed to the privacy terms, sends the printer's state up, takes the app's orders and passes them to
`master-server`. Which data leaves the printer is on [Cloud](../../docs/cloud.md), Creality's bugs in [the
list](../../notes/issues/app_server.md). The talking itself is done by a library, [`programs/cloud`](../cloud).

All 21 source files are written. The linked program equals Creality's in every byte that is loaded, and each of the 1,202
functions gives the same machine code. Started beside Creality's with a made-up cloud, it did the same. It was in place [on a
printer](../../docs/testing.md#on-a-printer) during almost five hours of a print that then stopped because the nozzle
blocked. The phone app was not looked at there.

## Files

| File | What it does | Thread |
|---|---|---|
| `Main/main.cpp` | start, signals, folders; waits for the settings and then for the user's consent before it connects | main |
| `Message/ServerMessage.cpp` | the queues to `master-server` and to the video program, the shared memory with the printer's state | one for the messages |
| `Method/setmethod.cpp` | one function for each order of the app. **They heat, move and print** | the library's |
| `Method/getmethod.cpp`, `objectsProto.cpp` | the answers to the app's questions: files, videos, space, objects of the print | the library's |
| `Information/deviceinfo.cpp`, `systemconfig.cpp`, `printinfo.cpp` | the values that go up: state, temperatures, versions, the print | that of the messages |
| `Function/multiColor/` | the CFS: boxes, slots, colour match, the list of filaments | both, and one for each list |
| `Function/upgrade.cpp`, `darkUpgrade.h` | asks for updates, loads them, and installs a newer version between two and four at night when the switch for it is on | one for the daily question, one at night |
| `Function/log.cpp`, `video.cpp` | send the logs and time-lapse videos up, asked for by the screen or the app | one for each upload |
| `Function/aiSetting.cpp` | the app's page for the camera's detectors, in eleven languages | the library's |
| `Function/CxySelfChecking.cpp`, `CxyQrCode.cpp` | bed levelling and vibration test one after the other; the QR code for the app | the caller's |
| `appProtoBuff/app.proto` | the message for a print with many objects | - |
| from [`master_server`](../master_server/README.md) | `FileManager.c`, `DiskInfo.c`, `SystemCmd.c`, `memCheck.c`, `base64.c`, `SystemServer.proto` | - |

## Build

```bash
tests/master_server/headers.sh             # once: the headers of the open libraries
programs/services/build.sh app-server ~/.cache/k2-open/services/app-server
```

It needs the unpacked firmware (`tools/stock_image.sh`) and the container of `tests/protobuf`. The libraries come from the
firmware. The texts of the page for the detectors are in [`../texts/app_server.tsv`](../texts/README.md), and
[`stock_data.tsv`](stock_data.tsv) says where Creality's program has them. **Never publish what the build writes:** it has
keys from your image in it.

## Compare

```bash
tests/services/parity.sh ~/.cache/k2-open/services app-server
python3 -I tests/master_server/static_parity.py tests/app_server/parity/setmethod.tsv
tests/services/start_diff.sh app-server ~/.cache/k2-open/services/app-server/app-server ~/.cache/k2-open/services/app-server/start
```

The first command builds the program and compares it as a whole. The second compiles one file and compares each function,
instruction by instruction; [`tests/app_server/parity/`](../../tests/app_server/parity) has a table for each file. The third
starts Creality's program and this one, each in a container without a network, with a made-up cloud inside it. Both get every
message, order and question, downloads, uploads and updates, and what they send, answer, log, open and run is compared.
