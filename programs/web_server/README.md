# web-server

Source for `/usr/bin/web-server` of firmware `1.1.8.0`: Creality's interface in the local network. It takes print files,
answers questions and passes commands on. What you can send it is on [Control from the local network](../../docs/lan.md),
every name and field in [the contract](../../notes/protocol/web_server/contract.md), Creality's bugs in [the
list](../../notes/issues/web_server.md).

All 24 source files are written, and the program they build is Creality's, byte for byte in every part that is loaded.
Started beside Creality's in a container it gives the same answers. It was in place [on a
printer](../../docs/testing.md#on-a-printer) during almost five hours of a print that then stopped because the nozzle
blocked, and both its ports answered there.

## Files

| File | What it does | Thread |
|---|---|---|
| `UserMain/Main.cpp` | start, signals, folders, watches the memory: it ends above 150 MB | main |
| `Message/ServerMessage.cpp` | the queues to `master-server` and to the video program, the shared memories, the watch on the lists of files | `messageThread`, `httpThread`, `watchThread` |
| `Server/WebSocket.cpp` | the live connection on ports 9999 and 9998 | those of libhv |
| `DataManager/DataParser.cpp` | takes a message apart and hands each name on | the connection's |
| `DataManager/CommondProc.cpp` | one function for each question and command. **They heat, move, print and write `printer.cfg`** | the connection's |
| `DataManager/multiColor/multiColor.cpp`, `materialInfo.h`, `idConversion.h` | the CFS: boxes, slots, colour match, drying | the connection's |
| `DataManager/AttributeProc.cpp` | the values that everybody gets when they change | `messageThread` |
| `DataManager/DataManager.cpp` | answers that take time: objects of the print, updates | `messageThread` |
| `DataManager/token.cpp` | the key for the live picture | the connection's |
| `Server/Httpd.cpp`, `Router.cpp`, `HttpdHandler.cpp` | HTTP on ports 80 and 443: the addresses, files up and down, the call for the live picture. Built on the example server of libhv | those of libhv |
| `Client/factoryData.cpp` | reports prints to a server of Creality's factory. Off without a type of factory test in the settings | one, only in the factory |
| `Base/Url/urlDecode.c` | decodes file names in addresses | - |
| from [`master_server`](../master_server/README.md) | `FileManager.c`, `DiskInfo.c`, `SystemCmd.c`, `common.c`, `memCheck.c`, `file_utils.cpp`, `base64.c`, `SystemServer.proto` | - |
| from `app_server` | `ConfigFile/compress_file.c` | - |

## Build

```bash
tests/master_server/headers.sh             # once: the headers of the open libraries
programs/web_server/build.sh ~/.cache/web_whole
```

It needs the unpacked firmware (`tools/stock_image.sh`), and the container of `tests/protobuf`. The libraries come from the
firmware, and so do seven texts that Creality keeps secret: addresses and the login of its factory's servers, the password of
the log archive, a test number and the key that signs the token ([`stock_data.tsv`](stock_data.tsv) names their places, never
their content). So never publish what the build writes.

## Compare

```bash
python3 -I tests/master_server/static_parity.py tests/web_server/parity/CommondProc.tsv
```

compiles one file and compares each function, instruction by instruction.
[`tests/web_server/parity/`](../../tests/web_server/parity) has a table for each file.

```bash
python3 -I tests/master_server/whole_parity.py ~/.cache/web_whole/web-server usr/bin/web-server
```

compares the linked program: libraries, names, every loaded byte. Only the names of functions and the like, which a linked
program carries for a debugger, are missing in Creality's.

The order of the `#include` lines matters: it decides in which order the compiler writes the library's functions and
constants.

Creality's copy of picojson lacks a `break;` that has no effect. `headers.sh` takes it out after the download.

## Start both

```bash
tests/services/start_diff.sh web-server ~/.cache/web_whole/web-server ~/.cache/web_start
```

starts Creality's program and this one, each in a container without a network, and compares all that comes out: answers to
the page, messages to `master-server`, files. The scene [`web-server.py`](../../tests/services/play/web-server.py) plays the
page and `master-server`: every question and command, uploads, the shared memories, an update that is forced, the signals. It
takes half a minute. All of it was the same.
