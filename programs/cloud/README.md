# Cloud library

Source for `/usr/lib/libcrealitycloud.so` of firmware `1.1.8.0`, the library that talks to Creality's servers.
[`app-server`](../app_server/README.md) uses it for the phone app. What it sends, when, and what stops it is on
[Cloud](../../docs/cloud.md), with the protocol for a server or an app of your own.

| File | What it does |
|---|---|
| `include/crealityCloud.h`, `src/crealityCloud.cpp` | the functions that `app-server` calls |
| `src/cloudInfo/` | what the printer keeps: addresses, its key for the message server (`tbInfo.cpp`), the account (`userInfo.cpp`) |
| `src/cloudManager/cloudManager.cpp` | registers the printer and keeps the connection |
| `src/cloudManager/commondProc.cpp` | takes orders and questions from the app and hands them to the function that `app-server` named for them |
| `src/cloudManager/attributeProc.cpp` | collects changed values and sends them |
| `src/cloudManager/cloudUpgrade.cpp` | asks for a new firmware and downloads it |
| `src/cloudTools/` | single requests over HTTPS, the open connection over MQTT, downloads, and sending logs and videos |
| `stock_data.tsv` | the places of server names and keys in Creality's library, never their content |

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
programs/cloud/build.sh OUT                # OUT/libcrealitycloud.so. Never publish it, it has Creality's keys in it
python3 -I tests/master_server/static_parity.py tests/cloud/parity/httpServer.tsv
python3 -I tests/master_server/whole_parity.py OUT/libcrealitycloud.so usr/lib/libcrealitycloud.so
```

The last two compare with Creality's: one file function by function, and the whole library.
