# Programs beside Klipper

The programs of `/usr/bin` that Creality ships without source, written again in C and C++. Below each folder the files have
Creality's own names and folders, read from the log lines and assertions in the binaries.

| Folder | What it does |
|---|---|
| [`master_server/`](master_server/README.md) | starts, pauses and ends prints, assigns CFS slots, keeps settings, talks to the screen and the apps |
| [`display_server/`](display_server/README.md) | the touch screen, 71 pages on LVGL. [The list by file](../notes/protocol/display_server/INVENTORY.md) |
| [`services/`](services/README.md) | ten small programs: Wi-Fi, sounds, updates, factory reset, network name, vibration test, start picture, and more |
| [`web_server/`](web_server/README.md) | [control from the local network](../docs/lan.md): files, values, commands |
| [`app_server/`](app_server/README.md) | [the phone app](../docs/cloud.md): answers its questions, carries out its orders |
| [`cloud/`](cloud/README.md) | the library that keeps [the connection to Creality's cloud](../docs/cloud.md) |
| [`camera/`](camera/README.md) | [live picture, time lapse, pictures for the AI checks](../docs/cameras.md) |
| [`ai/`](ai/README.md) | [the checks with the camera](../docs/ai_checks.md), the tests of flow and pressure advance |
| [`texts/`](texts/README.md) | what the touch screen says, and the app's page for the detectors, in 11 languages. Three long legal texts are not in it |
| [`touch-drivers/`](touch-drivers/README.md) | the kernel drivers of the two touch panels, from the published ones |
| [`vendor-tools/`](vendor-tools/README.md) | the Wi-Fi manager, the player, the boot writers and three more of the chip maker's files, put together from the published sources |
| [`fmtlog/`](fmtlog/README.md) | the logger of most of them |
| [`mcu_util/`, `mcu_util_485/`](flash_tools.md) | the tools that flash the boards |
| [`keybox/`](flash_tools.md) | reads and writes serial number, model and MAC address |

**Do not run the flashing tools, `keybox` or `wipe_data` on a printer to try them.** They can leave a board without firmware,
overwrite the printer's identity, or delete your files.

[docs/building.md](../docs/building.md#one-program-beside-klipper) builds them,
[docs/testing.md](../docs/testing.md#compare-a-program) compares them with Creality's.
