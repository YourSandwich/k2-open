# Control from the local network

For anybody who wants to control the printer from a program or a script of their own: files, temperatures, movements, prints,
the CFS. The program behind it is `web-server`, Creality's own interface for programs in your network.

**There is no password, and these commands move, heat, start and stop.** Whoever reaches the printer in your network can send
them, and can read and replace files on it. Keep it in a network you trust, and never forward its ports.

- **It is not Fluidd,** which is on port 4408 and talks to Klipper directly. A print needs neither.
- **There is no web page behind it.** The program looks for one in `/usr/share/frontend`, and firmware `1.1.8.0` has only a
  folder for downloads there. What you can use is the connection a page would use.

## Ports

| Port | What it is |
|---|---|
| 80, 443 | files up and down, and a few questions, over HTTP. The live connection answers here too, on 443 encrypted |
| 9999 | the live connection, a WebSocket |
| 9998 | meant as the encrypted live connection. Creality's program has no certificate there, so nobody can connect. Use 443 |

## The live connection

After you connect, the printer sends all its values as one JSON object, then each one that changes. Among them: `nozzleTemp`,
`bedTemp0`, `boxTemp` (the chamber), `printProgress`, `printLeftTime`, `layer`, `curPosition`, `state`, `err` ([an
error](#errcode)).

A command or a question is a JSON object with a method:

```json
{"method": "get", "params": {"reqGcodeFile": 1}}
{"method": "set", "params": {"nozzleTempControl": 200}}
{"method": "set", "params": {"opGcodeFile": "printprt:/mnt/UDISK/printer_data/gcodes/part.gcode"}}
```

Several names can be in one `params`. Most commands get no answer: watch the values.

**Send whole numbers.** The printer reads `200.5` or `"200"` as 0 and switches the heater off.

**With `get`:** `reqGcodeFile`, `reqHistory` and `reqElapseVideoList` for the print files, the past prints and the films,
`boxsInfo` and `boxConfig` for the CFS, `reqPrinterCfg` for `printer.cfg`, `diskTotalSize`, `getToken`. The value is 1.

**With `set`:**

| To | Send |
|---|---|
| heat | `nozzleTempControl`, `boxTempControl` with a number, `bedTempControl` with `{"num": 0, "val": 60}` |
| move | `setPosition`, `autohome`, with the axes as text. `motorLock`, `heatersOff` |
| print | `opGcodeFile` with `printprt:PATH`, `renameprt:OLD:NEW` or `deleteprt:PATH`, the last two only in the folder of the print files; `pause`, `stop`, `excludeObjects` |
| send any G-code line | `gcodeCmd` |
| set speeds | `setFeedratePct`, `setFlowratePct`, `speedMode`, `fan`, `fanCase`, `fanAuxiliary`, `pressureAdvance`, `velocityLimits` |
| use the CFS | `refreshBox`, `modifyMaterial`, `feedInOrOut`, `multiColorPrint`, `colorMatch`, `boxConfig` |
| dry filament | `dryBox`, `autoDry`, `dryPause` |
| calibrate | `autoLevel`, `manualLevel`, `resonanceTest`, `startAutoPid` |
| change `printer.cfg` | `setPrinterCfg` |
| restart, update, reset | `restartKlipper`, `restartFirmware`, `linuxUpgrade`, `mcuUpgrade`, `resetSystem` |

`CommondProc.h` has the whole list, and `CommondProc.cpp` one function for each name with the form of its value.

## Files

| Request | What it does |
|---|---|
| `POST /upload/NAME.gcode` | stores a print file, sent as a form (`multipart/form-data`). With a header `MD5` the printer checks it and deletes a damaged one: then `code` in the answer is 400, while the HTTP status is 200 |
| `GET /downloads/gcode/NAME` | a print file |
| `GET /downloads/video/NAME` | a [time lapse](cameras.md) |
| `GET /downloads/humbnail/NAME` | the small picture of a print file. The missing `t` is Creality's |
| `GET /info` | model, serial number and MAC address of the printer |
| `POST /call/webrtc_local` | sets up the live picture. It needs the key you get with `{"method": "get", "params": {"getToken": 1}}` |

**An upload deletes a file of the same name before the new one has arrived.** If the connection breaks, the old one is gone.

## errcode

While an error is shown, `err` holds three values: `key` is the number on the screen, `value` the values of its text, and
`errcode` the class that Creality's list `error_code_map.json` gives it. `key` 0 means no error. Use `key`: it leads to the
row in [errors on the screen](errors.md), and the class says little.

<details><summary>The classes</summary>

| Class | Numbers | What they have in common | What to do |
|---|---|---|---|
| 1 | 2505 | a motor driver reports a fault | see the number |
| 2 | 2060, 2090 to 2094, 2295, 2298 to 2301, 3001, 3002 | Klipper or a board has stopped. After switching off and on the printer offers to go on with a print that was higher than 1 mm | switch the printer off and on, and read the end of `klippy.log` |
| 3 | 110 to 112, 2506, 2560 to 2563 | the connection to a board is lost, or the board does not answer after an update | switch the printer off and on. If it comes back, check the cable to that board |
| 4 | 2507, 2564, 2565 | nozzle or bed do not heat as they should | let it cool, then check heater, sensor and plugs |
| 7 | 2243 | a move was refused | see the number |
| 9 | 2056, 2119, 2312 to 2314 | the vibration measurement failed | measure again; the print is not in danger |
| 10 | 109 | the fan of the heat break stands still. The print pauses | check the fan before you go on |
| 11 | 113 | storage nearly full. Nothing in `1.1.8.0` raises it | |
| 12 | 2571 | the print file is damaged | send the file again |
| 100 | 2000, 2001 | Klipper has stopped for a reason without a number of its own | read the end of `klippy.log` |
| 101 | 101, 103, 104 | the camera found something. The print waits for you | look at the plate, then resume or stop |
| 201 | 2509 to 2512 | a temperature sensor gives no value. A heater that was heating up can stay at full power for up to two minutes | switch the printer off at once if it was heating, then check the plug |
| 204 | 501, 502 | a fan turns too slowly or not at all. The print goes on | check the fan |
| 206 | 500, 503, 504 | a note of the camera checks. The print goes on | look at the print |
| 207 | 2502, 2503 | from an older levelling module, not on a K2 Plus | |
| 208 | 100, 102, 114 | the print file could not be fetched or copied | send the file again, under a short name |
| 210 | 505 to 507 | the laser, not on a K2 Plus | |
| 211 | 2520 to 2535 | from the modules for older levelling sensors, not on a K2 Plus | |
| 212 | 508 | less than 1 GB of storage is free | delete print files and time lapses |
| 500 | the other numbers below 2000, such as 115, 116 and 119 to 126 | nothing: Creality's list does not have them | see the number |
| 800 | 2095, 2211, 2242 | a command that does not fit the moment, such as pause twice | nothing |
| 801 | 2003 | Klipper is still starting | wait |

The other numbers from 2000 on, all of the CFS among them, get the weight of the line in which Klipper reports them: 1001
(`!!`) stops the machine, 1002 (`## !`) and 1003 (`##`) pause or warn, 1004 (`//`) informs.

</details>

## How it works

```
 your program --> port 9999 --> web-server --> message queues --> master-server --> Klipper
                                    ^                                  |
                                    +------ shared memory, files <-----+
```

Most names become a message for [`master-server`](master_server.md), which checks and carries it out. Some things
`web-server` does itself: it writes `printer.cfg`, takes uploads, renames and deletes print files, deletes entries of the
history, and packs the logs. Lists of files and prints it reads from the JSON files of `master-server`.

Every name with its fields: [contract](../notes/protocol/web_server/contract.md). Creality's bugs:
[web_server.md](../notes/issues/web_server.md).

**On your own Linux** use Moonraker and Fluidd. This program needs `master-server`.

## What leaves the printer

Nothing outside your network. A part of the program reports prints to a server of Creality's factory, but it only runs when
the configuration names a factory test.

## Bugs in Creality's version

[What goes wrong with orders and files from the network](../notes/issues/web_server.md), the worst first, with what you can
do about it.

## Try it on a PC

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
python3 -I tests/master_server/static_parity.py tests/web_server/parity/CommondProc.tsv
```

This compiles a file with Creality's compiler and compares each function.
[`tests/web_server/parity/`](../tests/web_server/parity) has one table for each file. The source is in
[`programs/web_server/`](../programs/web_server/README.md), and `programs/web_server/build.sh OUT` builds the whole program.
It stands on the open library [`libhv`](https://github.com/ithewei/libhv).
