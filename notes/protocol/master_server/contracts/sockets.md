# Contract: the connections to klippy and to the screen

You need this page when you write a screen or an app that talks to `master-server`, or replace it. Begin with
[master-server](../../../../docs/master_server.md).

`master-server` 1.1.8.0. Addresses are functions in stock's binary; a file name is the source file that the binary's own log lines name.

## klippy: the socket

- A Unix stream socket. The client binds `/tmp/klippy_client` (removed first) and connects to `/tmp/klippy_uds`
  (`0x52448`, `SocketKlipper.c`).
- A message is one JSON object followed by the byte 0x03, in both directions. Slashes are not escaped.
- **Request**: `{"id": <int>, "method": <string>, "params": <object>}`. The id is `(seconds % 1000) * 1000000 +
  microseconds` (`0xa9e0c`, `PrintControl.c`).
- **Answer**: the same id with `result`, or with `error` holding `error` and `message`.
- **Notice**: no id, a `method` and `params` (`0x8f224`).

**Sending** (`0xaa37c`). At most 50 requests may be waiting for their turn or their answer; the next one is
refused. A thread sends one request every 100 ms. Its answer may take as long as it likes.

**Receiving** (`0xaa590`). Data is collected up to 2 MiB and read only when a piece ends on 0x03. An answer
is matched by id. If its reply code is 5001 to 5999, the text goes to the waiting thread over a private queue; otherwise
the code picks a handler (`0x8e74c`).

**Losing the connection.** No byte for 100 turns, about 10 s, closes it (`0xa37d4`). Then it tries again about
every second. A new connection throws away every waiting request, and nobody is told.

**Errors that are repeated.** `key21` and `key22` (faults 2021, 2022, homing) are sent once more. If that fails too, the
fault is shown and `M84` goes out (`0xaa590`, `0x70110`).

## klippy: the first messages

1. After connecting: `shakehands {}` about once a second until klippy is ready (`0xf2738`, `0xf82d8`).
2. Its answer empties the request queue and stops a running gcode list. If `result.state` is `ready`, the batch below
   follows (`0x7c470`). After a new connection it also asks `objects/query` for `configfile`.
3. The batch (`0xf9044`), in this order: box settings as gcode; the spool holder; `list_endpoints`; `info` with
   `client_info` `{"program": "c440x", "version": <its version>}`; `objects/list`; seven `register_remote_method`;
   `gcode/subscribe_output`; `get_mesh`; `LOAD_AI_SET_AI_CONTROL_PREFER SWITCH=<n> WASTE_SWITCH=<n>`.
4. The answer to `objects/list` leads to `objects/subscribe` for **every** object whose name does not contain `menu`,
   with all fields (`0x7c56c`, `GcodeCmdResAnl.c`). Notices then come as `process_status_update` and
   `process_gcode_response`.
5. The first full status may lead to `pause_resume/check_continue_print_state`, for a print cut off by a power loss
   (`0x8a690`).

## klippy: what the state words do

| `webhooks.state` | effect (`0x72f3c`) |
|---|---|
| `ready` | link is good; a shown fault from 2000 to 3002 is cleared |
| `startup` | shake hands again; mode 0; a running print becomes state 4 |
| `error`, `shutdown` | the same, and the message becomes a fault: its own `key` number, else 3002 or 3001 |

**It can flash boards.** `key343`, `key344` and `key345` (a board does not answer) start a thread (`0xf9d08`, `0xf97a4`)
that stops klipper, resets the boards, runs `FORCE=mcu0`, `noz0` or `bed0` `/etc/init.d/mcu_update start`, and starts
klipper again. `key93` (timer in the past) does the same in the first 60 s after power-on. It holds back only when
`/tmp/.mcu_version` exists and names no version for that board; then it shows fault 110, 111 or 112. A replacement
should not do this without asking. `key345` stands for `leveling_mcu`, which the shipped K2 Plus configuration has
commented out. `key298` makes it send a firmware restart.

## The screen: two message queues and four shared memories

`display-server` is a program of its own. They talk over System V queues, made by whoever starts first:

| key | direction |
|---|---|
| `0x010540ee` | to `master-server` (`0x1150d8`) |
| `0x01054114` | to the screen (`0x11535c`) |

**Frame**: four 32-bit numbers, then the payload: `mtype` (always 1), origin, message number, payload length. The
payload is at most 0x2000 bytes of protobuf or plain text. The size given to `msgsnd` is length + 16. The
screen's origin is 56; `master-server` answers with 18. The binary holds every
message's fields with their names, numbers and types:
`python3 tools/decompile/pbc_schema.py <rootfs>/usr/bin/master-server` prints them.

**Pattern**: a question has an even number on the screen's queue, its answer the next odd one. App and LAN page have numbers of
their own. In the table `306 → 307` is a question and its answer, `→ 201` comes from `master-server` alone, `369 →` goes to it and
gets no answer. The last column names the internal message after which the same answer is sent without a question. An empty
message says that shared memory holds new data. The message types stand in `programs/master_server/SystemProto/SystemServer.proto` and
`programs/master_server/Base/Proto/MasterServer.proto`.

| what | screen | app | LAN page | what the message holds | also sent after |
|---|---|---|---|---|---|
| settings | 302 → 303 | 1104 → 1105 | 1804 → 1805 | nothing | 5001 |
| display parameters | 304 → 305 | 1106 → 1107 | 1806 → 1807 | nothing | 5002 |
| device state | 306 → 307 | 1108 → 1109 | 1818 → 1819 | nothing | 5009 |
| objects of the print | 350 → 351 | 1143 → 1144 | 1832 → 1833 | nothing | 5023 |
| slots of the CFS | 352 → 353 | 1147 → 1148 | 1838 → 1839 | nothing | 8506 |
| maintenance counters | 354 → 355 | 1145 → 1146 | 1834 → 1835 | nothing | 5024 |
| settings of the CFS | 362 → 363 | 1150 → 1151 | 1841 → 1842 | `MaterialBoxConfig` | 8513 |
| **control** | 336 → 337 | 1102 → 1103 | 1802 → 1803 | `DisControlPrint`, `AppControlPrint`, `WebControlPrint`: next table | |
| file list | 308 → 309 | 1110 → 1111, of the USB stick 1126 → 1111 | 1808 → 1809 | question of the screen `GetGcodeFIleList`; answers `LocalGcodeInfo` with the number of files, `GetGcodeFIleList`, `SendString` with the list's path | |
| preview pictures | 310 → 311 | - | 1828 → 1829 | `LocalGcodeInfo` both ways, `optStart` to `optEnd` | |
| picture and heights of one file | 312 → 313 | - | - | `SendString`, the file; `LocalGcodeInfo` | |
| nozzle position | 314 → 315 | 1112 → 1113 | 1810 → 1811 | `AxisPositionInfo`, hundredths of a millimetre | |
| temperatures by material | 316 → 317 | - | - | `MaterialPreferList` both ways | 5017 |
| PID presets | 318 → 319 | - | 1823 → 1824 | `TempAutoPidPreferList` both ways | 5016 |
| time-lapse settings | 320 → 321 | 1120 → 1121 | 1821 → 1822 | `DelayImagePrefer` | 5015 |
| power loss recovery | 322 → 323 | 1122 → 1123 | 1826 → 1827 | `PowerLossPrefer` | 5018 |
| camera checks | 324 → 325 | 1124 → 1125 | 1830 → 1831 | `AiControlPrefer` | 5019 |
| Wi-Fi: state | 326 → 327 | 1137 → 1138 | - | `NetworksInfo` | 8107 |
| Wi-Fi: networks in reach | 328 → 329 | - | - | `NetworksInfo` | 8101 |
| updates to be had | 330 → 331 | - | 1812 → 1813 | `UpgradeInfoList` both ways; `ota` asks the app program, `local` the USB stick | |
| print that a power cut ended | 332 → 333 | - | - | `SendString`, the file | |
| record of the print | 334 → 335 | → 1004 | → 1703 | `PrintWorkInfo` | 5011 |
| cloud account | 342 → 343 | - | - | `GeneralRes`, through the app program | |
| accelerometers | 344 → 345 | - | - | `MultiGsensor` both ways | |
| sensors of the CFS | 346 → 347 | - | - | `MutableTypeData`, klippy's JSON text | |
| the last update | 348 → 349 | 1002 → 1002 | - | `UpgradeRebootSync`, once | |
| laser test, camera test | 356 → 357, 358 → 359 | - | - | text; the question is the step's number | |
| time-lapse videos: delete, rename | - | 1139 → 1140 | 1836 → 1837 | `FileControl`; `GeneralRes` | |
| bed zones | - | - | 1820 → | `MultipleBedTemp`; without effect in stock | |
| points while the bed is measured | → 201 | → 1128 | → 1825 | `ReportAutoLevelRes` | 5014; app and LAN page also 6027, the end |
| progress of an update | → 202 | → 1001 | → 1701 | `UpgradeInfoList` | 5010 |
| result of a PID test | → 203 | - | - | `AutoPidResult` | 5013 |
| progress of a factory reset | → 205 | - | - | `SendString` | 5020 |
| the log is uploaded | → 339 | - | - | `MutableTypeData` | 6523 |
| a slot was changed by hand | → 364 | → 1149 | → 1840 | `MutableTypeData`, JSON text | 8508 |
| download of a file | → 367 | 1007 → | 1845 → | `DownloadGcode` | 5021 |
| a fault from elsewhere | → 368 | - | 1846 → | `SendString` | 5025 |
| a fault of the screen's own | 369 → | - | → 1847 | text; new in 1.1.8.0 | 5026 |
| sound | 200 → | - | - | text, `1` or `2` | |
| export or upload of the log goes on | 206 → | 1008 → | 1704 → | `ExportLogState` | |
| a time-lapse video is ready | - | → 1003 | - | `SendString`, its path | 5012 |
| resonance test, belt tension: the end | - | → 1129, → 1130 | - | `GeneralRes` | 6093, 6123 |
| the material database changed | - | 1152 → | → 1844 | nothing | 8507 |
| the cloud's number of the print | - | 1155 → | → 1843 | text | 6533 |
| is the cloud connected | - | 1006 → | - | `MutableTypeData` | |
| an update is loaded | - | 1005 → | - | `UpgradeInfoList`, goes to `UpgradeManager.c` | |
| not known, no content | 366 →, → 365 | → 1154, 1153 → | - | 366 leads to 1154, 1153 to 365 | 6532, 6530 |
| first words after the start | 301 → | 1101 → | 1801 → | `ServerTest`, goes to the log | |

The app program is asked as well. It loads updates and talks to the cloud:

| what | question | answer | what they hold |
|---|---|---|---|
| updates to be had | 1114 | 1115 | `UpgradeInfoList` both ways |
| load an update, stop it | 1116, 1118 | 1117, 1119 | `UpgradeInfoList`; `GeneralRes` |
| upload the log | 1131 | 1132 | `SendString`; `MutableTypeData` |
| upload a video | 1133 | 1134 | `SendString`; `GeneralRes` |
| account data | 1135 | 1136 | nothing; `GeneralRes` |
| forget the account, at a factory reset | 1141 | 1142 | nothing; `GcodeCmdRes` |

**Control.** Each field of 336, 1102 or 1802 that is set becomes one command or one saved setting (`0x10a904`, `0x1e418`,
`0x11eff4`). The number after a field is the field's number in the message. What a command does stands in
[gcode.md](gcode.md). The answer has `result`; the screen's also has the field that was asked for.

| command | what | screen, 336 | app, 1102 | LAN page, 1802 |
|---|---|---|---|---|
| 6000 | start a print; `int_v` 1 with a self-test | `print` 6 | - | - |
| 6002 | start a print | - | `print` 2 | `print` 2 |
| 6010 | stop | `printCtr` 7 = 1 | `stop` 4 | `stop` 4 |
| 6006, 6008 | pause, go on | `printCtr` 7 = 2, 3 | `pause` 3 | `pause` 3 |
| 6500, 6502 | after a power cut: go on with the print, or give it up | `printCtr` 7 = 4, 5 | `powerLoss` 8 | `offContinue` 8 |
| 6528 | the same as 6502, and klippy is not told | `printCtr` 7 = 6 | - | - |
| 6012 | home | `returnHome` 8 | `autohome` 9 | `autohome` 9 |
| 6014 | move by | `axisMove` 9 | `setPosition` 11 | `setPosition` 11 |
| 6016 | move to a point, for levelling by hand | `manualLevel` 21 | - | `manualLevel` 36 |
| 6018 | fans | `fanControl` 11 | `fan` 7 | `fan` 7 |
| 6024 | all heaters off | `stopAllHeating` 33 | - | `heatersOff` 17 |
| 6026 | measure the bed | `autoLevel` 22 | `autoLeveling` 21 | `autoLevel` 37 |
| 6028 | points of the bed mesh | `autoLevelPoints` 23 | - | - |
| 6032 | motors off | `motorLock` 10 | - | `motorLock` 16 |
| 6042 | Z offset | `axisRecoup` 5 | - | `axisrecoup` 15 |
| 6044 | nozzle temperature | `nozzleTemp` 2 | `nozzleTemp` 5 | `nozzleTemp` 5 |
| 6046 | bed temperature | `bedTemp` 3 | `bedTemp` 6 | `bedTemp` 6 |
| 6048, 6050 | PID values of nozzle and bed | `hotendPid` 18, `bedPid` 19 | - | - |
| 6052, 6054 | speed and flow in percent | `speedMultiple` 4, `flowMultiple` 27 | `setFeedratePct` 12, `setFlowratePct` 13 | `setFeedratePct` 12, `setFlowratePct` 13 |
| 6056 | steps per mm | `stepValue` 14 | - | - |
| 6058, 6060 | highest acceleration, highest speed | `acceleration` 15, `maxSpeed` 17 | - | `accelerationlimits` 19, `velocitylimits` 18 |
| 6062, 6064 | acceleration to deceleration, corner speed | `maxJerk` 16, `maxCorner` 34 | - | `accelToDecelLimits` 29, `cornerVelocityLimits` 28 |
| 6066, 6068 | pressure advance, its smooth time | `pressureAdvance` 35, `smoothTime` 36 | - | `pressureAdvance` 30, `smoothTime` 31 |
| 6072 | filament sensor on or off | `materialDelect` 12 | - | `materialDetect` 26 |
| 6074 | power loss recovery on or off | `powerLossSw` 13 | - | - |
| 6076 | touch probe | `setCrTouch` 24 | - | - |
| 6078 | offsets of the axes | `axisOffset` 20 | - | - |
| 6080 | write the changed values to `printer.cfg` | `savePara` 25 | - | `savePara` 44 |
| 6082 | filament was put in | `insertFilament` 26 | - | - |
| 6084 | gcode as text | `gcodeMacro` 28 | `gcodeCmd` 14 | `gcodeCmd` 14 |
| 6086 | gcode from the console; the answer brings klippy's words | `consoleCtl` 29 | - | - |
| 6088, 6090 | restart klippy, restart the boards | `restartKlipper` 30, `firmwareRestart` 31 | - | `restartKlipper` 38, `restartFirmware` 39 |
| 6092 | resonance test | `resonanceTest` 32 | `chatteringOpt` 20 | `resonanceTest` 35 |
| 6094 | quiet mode | `quietMode` 104 | `speedMode` 28 | `speedMode` 70 |
| 6096, 6098 | load, unload filament | `loadMaterial` 105, `quitMaterial` 106 | `loadMaterial` 26, `quitMaterial` 27 | `loadMaterial` 66, `quitMaterial` 67 |
| 6100 | laser calibration | `laserCalibration` 110 | - | - |
| 6104 | leave out one object of the print | `excludeObject` 37 | `excludeObject` 30 | `excludeObject` 48 |
| 6106 | maintenance counters | `devMaintain` 44 | - | - |
| 6108 | hardware settings | `hwConfig` 45 | - | - |
| 6110 | drying in the CFS | `dryBoxProc` 120 | `dryBoxProc` 50 | `dryBoxProc` 75 |
| 6112 | change the bed mesh | `bedMeshInfo` 38 | - | - |
| 6114 | chamber temperature | `chamberTargetTemp` 112 | `chamberTargetTemp` 32 | `chamberTargetTemp` 55 |
| 6116, 6118 | CFS: load, unload a slot | `loadMultiColorMaterial` 115, `quitMultiColorMaterial` 116 | `loadMultiColorMaterial` 33, `quitMultiColorMaterial` 34 | `loadMultiColorMaterial` 58, `quitMultiColorMaterial` 59 |
| 6120 | CFS: read a spool's tag again | `refreshMaterial` 117 | `refreshMaterial` 38 | `refreshMaterial` 57 |
| 6122 | belt tension | `beltTension` 39 | `beltTension` 40 | `beltTension` 61 |
| 6124 | cutter calibration | `cutterCalibrate` 43 | `cutterCalibrate` 45 | `cutterCalibrate` 68 |
| 6126, 6128 | CFS: try again, clear the error | `retryMaterialBox` 40, `clearMaterialBox` 41 | `retryMaterialBox` 41, `clearMaterialBox` 42 | `retryMaterialBox` 62, `clearMaterialBox` 63 |
| 6130 | motor fault: clear it | `retryMotor` 42 | `retryMotor` 43 | `retryMotor` 64 |
| 6153 | calibrate the Z axis | `doubleZCalibrate` 56 | - | - |
| 6504 | preheat | `startWarmUp` 81 | - | - |
| 6506 | PID test | `startAutoPid` 83 | - | `startAutoPid` 34 |
| 6514 | factory reset | `SystemReset` 50 | - | `resetSystem` 41 |
| 8500 | CFS: match the colours of the file | `multiColorAutoMatch` 111 | `multiColorAutoMatch` 35 | `multiColorAutoMatch` 56 |
| 8509 | CFS: change what is known of a slot | `modifyMaterial` 114 | `modifyMaterial` 36 | `modifyMaterial` 52 |
| 8511 | CFS on or off for the next print | `enableCFS` 119 | `enableCFS` 44 | `enableCFS` 65 |
| 8514 | CFS settings | `materialBoxConfig` 118 | `materialBoxConfig` 39 | `materialBoxConfig` 60 |
| to `UpgradeManager.c`: 6510 | start an update from a USB stick | `startUpgrade` 52 with `local` | - | - |
| to the app program: 1116 | start an update from the internet | `startUpgrade` 52 with `ota` | - | `upgrade` 42 |
| to the app program: 1118 | cancel it | `cancelUpgrade` 53 with `ota` | - | - |
| to the app program: 1133, 1131 | upload a video, upload the log | `uploadLocalVideo` 107, `uploadLocalLog` 108 | - | - |
| to `WifiManager.c`: 8102, 8104 | connect; connect to a known network | `connectWifi` 100, `connectSaveWifi` 101 | - | - |
| to `WifiManager.c`: 8108, 8110 | disconnect; forget a network | `disconnectWifi` 102, `removeWifi` 103 | - | - |
| none: saved | system settings | `SysSetting` 51 | `lightSw` 19, `enableSelfTest` 23, `setHostname` 31, `setDeviceName` 46, `smartLightSw` 47, `hotbedWaitSw` 48, `darkUpgradeSw` 49 | `lightSw` 43, `enableSelfTest` 47, `setHostname` 49, `setDeviceName` 71, `smartLightSw` 72, `hotbedWaitSw` 73, `darkUpgradeSw` 74 |
| none: saved | time-lapse | `delayImagePre` 84 | `videoElapse` 15, `nozzleMoveSnapshot` 16 | `videoElapse` 22, `nozzleMoveSnapshot` 23, `videoElapseFrame` 24, `videoElapseInterval` 25 |
| none: saved | power loss recovery | `powerLossPre` 85 | `powerLossSwitch` 17 | `powerLossSw` 27 |
| none: saved | camera checks | `aiPre` 86 | `aiPre` 18 | `aiPre` 45 |
| none: saved | PID presets | `tempPidPre` 82 | - | `bedTempAutoPid` 32, `nozzleTempAutoPid` 33 |
| none: saved | temperatures by material | `materialPre` 80 | - | - |
| none | clear the shown fault | `clearFaultCode` 54 with `Popup_Fault_Code` 55 | `clearFaultCode` 29 | `clearFaultCode` 46 |
| none | link to the cloud account, shared state alone | `updateUserCxyInfo` 109 | - | - |
| none | delete, rename a gcode file | - | - | `delete` 20, `reName` 21 |

`selfTest` 0 in `SysSetting` also sends 6102. Some answers never reach the app or the LAN page, see
[the issues](../../../issues/master_server.md). For a print the screen sends three messages in this order: `enableCFS`,
`multiColorAutoMatch`, `print`. *Recorded*: all three within 22 ms.

**Shared memory.** 1 MiB each, with a named semaphore. Writing takes the semaphore, clears all of it, copies, and syncs
(`0x1a86c4`, `SystemCmd.c`). The names are spelled as stock spells them.

| name | content | the screen is told by |
|---|---|---|
| `/device_state_shm` | binary, 0x6fb8 bytes: settings (0x338), display parameters (0x5408), device state (0x1878) (`0x3e7b8`, `ShareState.c`) | 307 |
| `/print_object_shm` | JSON: the objects of the print | 351 |
| `/materail_box_shm` | JSON: CFS boxes and slots | 353 |
| `/dev_maintain_shm` | JSON: maintenance counters | 355 |

Reader and writer share the layout of the binary one byte for byte, so a new field breaks an old screen. These pages give
only the offsets they need; the whole layout is not written down here. The state is compared every 10 ms and pushed when it differs, and at least every 500 turns,
about 5 s (`0xf6fe0`).

## The other programs

App (`0x010540eb`, `0x01054115`) and LAN page (`0x010540ed`, `0x01054116`) use the same frames; their numbers stand in the
table above. Commands from all three meet on the controller queue `0x010540f0` (`0xee244`, `0xedbc4`). There the origin is 15 for the
app, 17 for the LAN page, 18 for the screen, 20 for `master-server` itself; answers go back by origin.

Three small programs have their own pair of queues with `master-server`, with the same frames. Their numbers stand in
[their page](../../../../docs/services.md):

| program | to it | to `master-server` | its origin |
|---|---|---|---|
| `wifi-server` | `0x0105410f` | `0x010540e7` | 51 |
| `audio-server` | `0x01054110` | `0x010540e8` | 52 |
| `upgrade-server` | `0x01054113` | `0x010540ec` | 55 |

Stock also has a test listener and a debug switch. Both are off as delivered. A replacement should leave them out.
