# Contract: what the LAN page can ask, and what it gets

You need this page when you control the printer from a program of your own and want every name with its fields, or replace
`web-server`. Begin with [Control from the local network](../../../docs/lan.md).

Read from `web-server` 1.1.8.0 and from the source in [`programs/web_server/`](../../../programs/web_server), which compiles to
the same machine code. With this page a replacement can be written without looking into the program. The user's page is
[Control from the local network](../../../docs/lan.md). Creality's bugs are in [the list](../../issues/web_server.md).

A message can move, heat, cut and print, and nothing asks who sends it.

## Ports

| Port | What |
|---|---|
| 80, 443 (TLS) | HTTP: files up and down, `/info`, the call for the live picture. The live connection answers on both too; `wssPort` in `/info` names 443 for it |
| 9999 | WebSocket, the live connection. `GET /ping` on the same port answers `pong` |
| 9998 (TLS) | the same, but [no client can connect](../../issues/web_server.md#for-programmers) |

Certificate and key for port 443 are two files of the image (`FileManagerGetCertServerCrtPath`, `FileManagerGetCertServerKeyPath`).

## HTTP

Every answer carries `Access-Control-Allow-Origin: *`. `OPTIONS` is answered for every address. The functions that are
Creality's report an error in the text, as JSON with `code` and `message`: the HTTP status is 200 all the same. A file that is not
there is a real 404.

| Request | Who answers, with what |
|---|---|
| `POST /upload/<name>` | a print file as a form (`multipart/form-data`). See below |
| `GET /downloads/gcode/<name>` | the file from `/mnt/UDISK/printer_data/gcodes/` |
| `GET /downloads/video/<name>` | a time lapse |
| `GET /downloads/humbnail/<name>` | the small picture of a print file. The spelling is Creality's |
| `GET /downloads/thumbnail/<path>` | a picture by its whole path, in the folder of the print files or on the USB stick |
| `GET /info` | `model`, `mac`, `sn` from `system_config.json`, `version` `1.0.0`, `wssPort` and `videoPort` 443 |
| `POST /call/webrtc_local` | the live picture: a Base64 text of a JSON object with `token`. With the right token the text goes to the video program on queue `0x01054118` and its answer comes back. `code` 400 without it, 404 after 10 s without an answer |
| any other `GET` | a file below `/usr/share/frontend`. The image has no page there: `/etc/init.d/app` makes a folder `downloads` with links to the pictures and videos, and a folder below `/downloads/` is answered with a list |

The example addresses of the library libhv are still in the program. A page does not need them, and a replacement should leave
them out.

**Upload.** The header `Content-Type` has to name a `boundary`. The name is URL-decoded, and only the part behind the last `/`
counts. In this order:

1. An older file of this name is deleted.
2. The data goes into `<name>.tmp<number>`: `.gcode` or `.3mf` is replaced.
3. At the end, with a header `MD5`: another sum means `code` 400, and the file is deleted.
4. The file gets its name, `sync` runs, the answer is 200.

A folder of the form's own around the data is cut off by searching for the `boundary` in the first and in the last piece.
`master-server` sees the new file by itself.

## The live connection

One text message is one JSON object. After the connection opens, the printer sends every value of the next table in one object.
Later it sends each value again when it changes, one or more in an object, to everybody who is connected.

The page sends:

| Message | Meaning |
|---|---|
| `{"ModeCode": "<any text>"}` | still there? The answer is the plain text `ok` |
| `{"method": "get", "params": {"<question>": <value>, ..}}` | questions |
| `{"method": "set", "params": {"<command>": <value>, ..}}` | commands, one after the other in the order of the object; `opGcodeFile` last |

Anything else is ignored, without an answer. An unknown name is one line in the log. **A number has to be a whole one:** `200.5` or
`"200"` counts as 0, so `{"nozzleTempControl": 200.5}` switches the heater off.

While an update is forced from outside, every command is answered with a sentence and does nothing, until the update has failed
three times.

### Values

A text means a JSON string, also where it holds a number.

| Name | Type | Meaning |
|---|---|---|
| `state` | number | 0 nothing, 1 prints, 2 finished, 3 failed, 4 stopped, 5 paused, 6 pausing, 7 stopping, 8 resuming, 9 start accepted |
| `deviceState` | number | what the printer does, 0 is nothing |
| `err` | object | `errcode`, `key`, `value` of the error on the screen; `key` 0 is none |
| `printProgress`, `layer`, `TotalLayer` | number | percent, layer, number of layers |
| `printStartTime`, `printJobTime`, `printLeftTime` | number | start as Unix time, seconds since, seconds left |
| `printFileName`, `printId` | text | file; the cloud's number of the print |
| `usedMaterialLength` | number | filament used |
| `nozzleTemp`, `bedTemp0`, `bedTemp1`, `bedTemp2` | text | °C, six decimals |
| `boxTemp` | number | chamber, °C |
| `targetNozzleTemp`, `targetBedTemp0` to `2`, `targetBoxTemp` | number | targets, °C |
| `maxNozzleTemp`, `maxBedTemp`, `maxBoxTemp` | number | limits, °C |
| `curPosition` | text | `X:<mm> Y:<mm> Z:<mm>`, two decimals |
| `autohome` | text | `X:<n> Y:<n> Z:<n>`, 1 where the axis is homed |
| `curFeedratePct`, `curFlowratePct` | number | percent |
| `realTimeSpeed`, `realTimeFlow` | text | speed and flow now |
| `speedMode` | number | the quiet mode |
| `fan`, `fanCase`, `fanAuxiliary` | number | 0 off, 1 on |
| `modelFanPct`, `caseFanPct`, `auxiliaryFanPct` | number | percent |
| `velocityLimits`, `accelerationLimits`, `cornerVelocityLimits`, `accelToDecelLimits` | number | Klipper's limits |
| `pressureAdvance`, `smoothTime` | text | six decimals |
| `materialDetect`, `materialDetector1`, `materialStatus` | number | filament sensors: 1 switched on; 0 they see filament; state |
| `feedState` | number | loading: 1 to 3, with the CFS 101 to 107; unloading: 11 to 14, with the CFS 111 to 113 |
| `cfsConnect` | number | 1 with a box |
| `lightSw`, `enableSelfTest`, `powerLoss` | number | settings, 0 or 1 |
| `withSelfTest` | number | step of the preparation, 100 at its end |
| `repoPlrStatus` | number | 1: asks whether a print goes on after a power cut |
| `bedTempAutoPid`, `nozzleTempAutoPid` | number | °C for the PID test |
| `autoLevelResult` | text | `<point>:<height>` while the bed is measured |
| `videoElapse`, `nozzleMoveSnapshot`, `videoElapseFrame`, `videoElapseInterval` | number | time lapse: on, nozzle moves away, pictures per second, layers between two |
| `aiSw`, `aiDetection`, `aiPausePrint`, `aiFirstFloor` | number | camera checks |
| `video`, `video1` | number | cameras found |
| `upgradeStatus`, `dProgress` | number | update: state, percent |
| `connect`, `tfCard` | number | 1: connected to Klipper; its settings are read |
| `connectionCount`, `webrtcSupport` | number | open connections; 1: the video program is installed |
| `hostname`, `deviceName`, `model`, `modelVersion` | text | names; versions as `printer hw ver:..;printer sw ver:..;DWIN hw ver:..;DWIN sw ver:..;` |
| `features`, `printFileType` | list, number | fixed, sent once |

### Questions

The value is 1 where nothing else is said. The answer goes to the one who asked.

| `params` | Answer |
|---|---|
| `ReqPrinterPara`: 0 | `curFeedratePct`, `curFlowratePct`, here as texts |
| `ReqPrinterPara`: 1 | `curPosition`, `autohome`, `curZOffset` in mm |
| `reqGcodeFile` | `retGcodeFileInfo2`: the list of print files as `master-server` keeps it |
| `reqHistory` | `totalJob`, `totalUsageTime`, `totalUsageMaterial`, `historyList` |
| `reqElapseVideoList` | `elapseVideoList` |
| `diskTotalSize`, `diskUsedSize`: anything | both, in MB |
| `reqPrinterCfg` | `printerCfgInfo`: 13 sections of `printer.cfg` with the keys the page can change |
| `reqProbedMatrix` | `probedMatrix`: `num`, and `val`, a list of `x`, `y`, `z` as texts; an empty text without a saved mesh |
| `reqPrintObjects` | to everybody: `objects`, `excluded_objects` and `current_object`, all as texts |
| `reqOtaInfo` | to everybody: `linuxOtaInfo`, `mcuOtaInfo`, each with `version`, `url`, `name`, `size`, `force` |
| `reqMaterials` | `retMaterials`: the material database |
| `boxsInfo` | `boxsInfo`, see [the CFS](#the-cfs) |
| `boxConfig`: anything | `boxConfig`: `autoRefill`, `cAutoFeed`, `cSelfTest`, `cAutoUpdateFilament` |
| `colorMatch`: path of a print file | `colorMatch`: `path`, `list` of `id`, `type`, `color`, `boxId`, `materialId` |
| `materialBinStatus`: `{"addr": <box>}`, -1 for all | `materialBinStatus`: the drying boxes |
| `getToken`: anything | `videoToken`, for `/call/webrtc_local` |

### Commands

Nearly all become one field of `WebControlPrint`, message 1802 to `master-server`, and get no answer. What `master-server` does with
the field is in [its table](../master_server/contracts/sockets.md). The last column names the field where it has another name.

| `params` | Value | Field |
|---|---|---|
| `nozzleTempControl`, `boxTempControl` | °C | `nozzleTemp`, `chamberTargetTemp` |
| `bedTempControl` | `{"num": 0, "val": <°C>}`; `num` 1 and 2 for beds the K2 Plus does not have | `bedTemp` |
| `heatersOff`, `motorLock` | 1 | |
| `fan`, `fanCase`, `fanAuxiliary` | 0 off, anything else 100 % | `fan` |
| `autohome` | text: the axes | |
| `setPosition` | text: the move | |
| `setZOffset` | text: mm | `axisrecoup` |
| `opGcodeFile` | `printprt:<path>`: print, with the spool holder. A second name `printId` in the same `params` is passed on | `enableCFS` 0, then `print` |
| `opGcodeFile` | `renameprt:<old>:<new>`, `deleteprt:<path>`: done here, only below the folder of the print files | - |
| `multiColorPrint` | `{"gcode": <path>, "printId": .., "enableSelfTest": ..}`: print, with the CFS | `enableSelfTest`, `enableCFS` 1, then `print` |
| `pause` | 1 pauses, 0 goes on | |
| `stop` | 1 | |
| `repoPlrStatus` | go on after a power cut, or give up | `offContinue` |
| `excludeObjects` | list of names | `excludeObject`, one message each |
| `gcodeCmd` | text: any line of G-code | |
| `setFeedratePct`, `setFlowratePct` | percent | as `S<percent>` |
| `speedMode` | number, not -1 | |
| `velocityLimits`, `accelerationLimits`, `cornerVelocityLimits`, `accelToDecelLimits` | number | |
| `pressureAdvance`, `smoothTime` | text | |
| `savePara` | 1: write the changed limits into `printer.cfg` | |
| `materialDetect`, `powerLossSw`, `lightSw`, `enableSelfTest` | 0, 1 | |
| `autoLevel` | 1: measure the bed | |
| `manualLevel` | text: the point | |
| `resonanceTest` | text | |
| `startAutoPid` | number | |
| `bedTempAutoPid`, `nozzleTempAutoPid` | °C | |
| `videoElapse`, `nozzleMoveSnapshot`, `videoElapseFrame`, `videoElapseInterval` | number | |
| `aiSw`, `aiDetection`, `aiPausePrint`, `aiFirstFloor` | 0, 1 | `aiPre` |
| `cleanErr` | not 0: the error goes from the screen | `clearFaultCode` |
| `errorHandling` | 0 try again, 1 give up, 2 clear the motor error. After errors 101, 103 and 104, 0 resumes the print | `clearFaultCode` with `retryMaterialBox`, `clearMaterialBox`, `retryMotor` or `pause` |
| `hostname` | text | `setDeviceName` |
| `linuxUpgrade`, `mcuUpgrade` | text: address of the update | `upgrade` |
| `restartKlipper`, `restartFirmware` | 1 | |
| `resetSystem` | number: factory reset | |
| `exportLog` | 1: packs the logs. Answer `exportLogInfo` with the name of the file | messages 1704 with the progress |
| `setPrinterCfg` | `printerCfgInfo`'s form: writes `printer.cfg` at once, keys that are there and texts that are not empty. The answer is the new `printerCfgInfo` | - |
| `rmProbedMatrix` | 1: removes the saved mesh from `printer.cfg` | - |
| `deleteHistory` | list of `id` | - |
| `ctrlVideoFiles` | `{"cmd": "remove" or "rename", "printId": .., "file": .., "targetname": ..}` | message 1836 |

### The CFS

| `params` | Value |
|---|---|
| `colorMatch` | `{"path": .., "list": [{"id": "T1A", "boxId": 1, "materialId": 0}, ..]}`: which slot prints which tool |
| `boxConfig` | `autoRefill`, `cAutoFeed`, `cSelfTest`, `cAutoUpdateFilament`; those that are there change |
| `refreshBox` | `{"boxId": .., "materialId": ..}` reads the tag of one slot again, without them of all. The answer comes at the end: `{"cmd": "refreshBox", "result": {"code": 0, "msg": ..}}`; `code` -1 while one runs |
| `modifyMaterial` | `boxId`, `id`, `type`, `vendor`, `name`, `color`, `minTemp`, `maxTemp`, `pressure`: what you put into the slot |
| `feedInOrOut` | `boxId`, `materialId`, `isFeed`: 1 loads, else unloads. **Moves, heats and cuts** |
| `dryBox` | `addr`, `num`, `dryMode`, `targetTemp`, `totalTime`, and a list `materialType`. **Heats** |
| `autoDry`, `autoHum` | `addr`, `keepDryBinChoice` or `keepHumidityBinChoice`, `enable`. **Heats** |
| `dryPause` | `addr`, `num`, `dryPauseContinue`: 0 pauses, 1 goes on |

`boxId` 1 to 4 is the box, 0 the spool holder; `materialId` 0 to 3 is slot A to D. The four commands for drying answer `param error`
as plain text when a field is missing.

**`boxsInfo`** has `materialBoxs`, `colorMatch`, `same_material`, `enable`. A box has `id`, `state` (1 connected), `type`, `materialBoxName`, `ac`,
`temp`, `humidity`, `sn` and `materials`; a slot has `id`, `vendor`, `type`, `name`, `rfid`, `color`, `diameter`, `minTemp`, `maxTemp`, `pressure`, `percent`,
`remaining_length`, `state` (what is known of the spool), `selected`, `editStatus`, `scrap`. The spool holder is a box with `id` 0 and `type` 1.

### Sent without a question

- `boxState` or `materialState`: one box or slot changed. The whole `boxsInfo`: more changed.
- `materialBinStatus`: a drying box changed.
- `retGcodeFileInfo2`, `historyList`, `elapseVideoList`: the file behind it was written.
- `probedMatrix`: the bed is measured.
- `retMaterials`: the material database changed.
- `{"code": <result>}`: a time lapse was removed or renamed.

## Behind it

| Way | What |
|---|---|
| queue `0x010540ed` to `master-server`, `0x01054116` from it | the frame of [the other queues](../master_server/contracts/sockets.md); origin 58 |
| queue `0x01054118` to the video program | origin is the number of the call. The answer is message 1099 on `0x01054116` |
| `/device_state_shm`, `/print_object_shm`, `/materail_box_shm` | state, objects of the print, CFS. A message without content says: read again |
| `local_gcode_file_info.json` and the lists of prints and videos | watched with inotify |
| `system_config.json`, `material_database.json`, `printer.cfg` | read when a question needs them |

At the start it empties its queue and asks 1804 settings, 1806 display parameters, 1818 device state, 1821 time lapse, 1826 power loss,
1830 camera checks, 1823 PID test, and 1841 settings of the CFS.

It takes in: 1701, 1703, 1803, 1805, 1807, 1809, 1811, 1813, 1819, 1822, 1824, 1825, 1827, 1829, 1831, 1833, 1837, 1839, 1840, 1842, 1843, 1844, 1847 and 1099. The
other numbers are ignored.

**The factory.** With a type of factory test in the settings, start, end and error of each print go to a server of Creality's factory:
serial number, file name, time, error. Its answer can stop or pause the print. Without that setting nothing leaves the network.

## What a replacement has to keep

- The names above with their types, also the texts that hold numbers: programs on the PC read them.
- All values after the connection opens, then only changes.
- An answer to `ModeCode`: programs use it to see whether the printer is there.
- `opGcodeFile` after everything else of the same message.
- `/upload/<name>` and `/info` on port 80.

It needs `master-server` behind it. With Klipper alone, Moonraker and Fluidd do the same job.
