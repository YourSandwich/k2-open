# Contract: what the screen sends

You need this page when you write a screen program of your own that works with Creality's `master-server`. Begin with [Touch
screen](../../../../docs/touch_screen.md).

`display-server` 1.1.8.0, read from the binary; addresses are functions in it. With this page and [state.md](state.md) a new screen program can be
written without looking into stock's. What `master-server` makes of each command stands in [its own page](../../master_server/contracts/sockets.md).

## The frame

The screen sends on the System V queue `0x010540ee` and receives on `0x01054114`. Both are made with
`msgget` by whoever starts first (`0x24ffc`). A message is four 32-bit numbers and the payload:

| offset | value |
|---|---|
| 0 | 1, the queue's own `mtype` |
| 4 | origin: 56 (`0x38`) for the screen |
| 8 | message number |
| 12 | length of the payload |
| 16 | payload, at most 0x2000 bytes: protobuf, or plain text |

`msgsnd` gets length + 16 and `IPC_NOWAIT`: when the queue is full the message is lost, with one line in the log
(`0x258f8`).

## Start-up

1. Empty the receiving queue, so that no answer to an older screen is taken for a new one.
2. Ask, without waiting: 302 settings, 304 display parameters, 306 device state, 334 record of the print, 350 objects,
   352 slots of the CFS, 362 settings of the CFS, 354 maintenance counters (`0x24ffc`).
3. Read the queue, one message every 10 ms at most.
4. With the first device state, ask 348 once, the result of the last update (`0x1423c`), and create `/tmp/load_done`.

## Control: message 336

A button that changes something sends one `DisControlPrint` with one field set, except where a line says otherwise. The number
after a field is its number in the message. "Present" means that the value does not matter.

### Print

| button | field | value |
|---|---|---|
| Print, on the preview page | `enableCFS` 119, then `multiColorAutoMatch` 111, then `print` 6: three messages | see below |
| Pause | `printCtr` 7 | 2 |
| Resume | `printCtr` 7 | 3 |
| Stop | `printCtr` 7 | 1 |
| after a power cut: Resume; Stop | `printCtr` 7 | 4; 5 |
| speed in percent | `speedMultiple` 4 | `S<percent>` |
| flow in percent | `flowMultiple` 27 | `S<percent>` |
| Z offset | `axisRecoup` 5 | the offset in mm, three decimals |
| keep the changed values | `savePara` 25 | 1 |
| quiet mode | `quietMode` 104 | 0 or 1 |
| leave out an object | `excludeObject` 37 | `bytes_v`: the object's name |

**Starting a print.**

- `enableCFS` is 1 when the slots of the CFS are to be used and 0 for the spool holder (`0x46190`).
- `multiColorAutoMatch` goes out for the CFS alone. It is a text of pairs with a space after each, slot of the file and
  slot of the CFS: `T1A=T1B T1B=T2A ` (`0x1c5f00`).
- `print` is a `MutableTypeData`: `bytes_v` 4 is the file's path, `int_v` 2 is 1 to calibrate first and 0 not to (`0x2d330`).
  The screen takes the path from the list files of [state.md](state.md).

The screen refuses by itself, and sends nothing, when the file or its USB stick is gone or a motor fault is not cleared. With no filament
at the sensor it asks whether to go on (`0x16e474`).

**Resume** is refused while filament moves in or out. With an empty filament sensor the screen asks first (`0x1133d4`, `0x180b74`).
**Pause** is refused while a calibration before the print runs (`0x18096c`).

### Moving

| button | field | value |
|---|---|---|
| home X and Y; Z; all; X; Y | `returnHome` 8 | `X Y`; `Z`; an empty text; `X`; `Y` |
| move | `axisMove` 9 | `X10.000 F6000`, `Y`, `Z` in the same way, with a minus for the other direction |
| extrude, retract | `axisMove` 9 | `E+5.000 F360`, `E-5.000 F360` |
| motors off | `motorLock` 10 | 0 |

- A distance is relative. The screen shortens a move that would leave the printer's range, and sends none at the end
  (`0x141ee0`). The range comes from the shared memory.
- Moving and homing are refused while a print runs, before homing is finished and while filament moves.
- Extruding needs a nozzle of at least 170 C (`0x12dca0`).

### Heating, fans, light

| button | field | value |
|---|---|---|
| nozzle | `nozzleTemp` 2, `extruder` 1 | degrees |
| bed | `bedTemp` 3, `heater_bed` 1 | degrees |
| chamber | `chamberTargetTemp` 112, `chamber` 1 | degrees |
| fan of the model; case fan; auxiliary fan | `fanControl` 11: `multi_fan_model` 1; `multi_fan_case` 2; `multi_fan_auxiliary` 3 | the slider's value, one fan per message |
| light | `SysSetting` 51, `lightSw` 12 | 0 or 1 |

More than 40 C in the chamber is refused for materials that need it cool (`0x1435c4`, `0x17e2ec`).

### Filament

| button | field | value |
|---|---|---|
| load, unload at the spool holder | `loadMaterial` 105, `quitMaterial` 106 | `targetTemp` 1: degrees, at least 180 |
| load a slot of the CFS | `loadMultiColorMaterial` 115 | `targetTemp` 1: the material's temperature + 10; `length` 2: 100; `speed` 4: 300; `loadMode` 6: 0; `materiaId` 5: the slot |
| unload a slot of the CFS | `quitMultiColorMaterial` 116 | `targetTemp` 1 as above; `length` 2: 60; `speed` 4: 300; `materiaId` 5 |
| edit a slot | `modifyMaterial` 114 | `bytes_v`: JSON text |
| read a spool's tag again | `refreshMaterial` 117 | `boxId` 1 with `MaterialId` 2, or with `allRefresh` for the whole box |
| CFS settings | `materialBoxConfig` 118 | one of `filament_detect` 1, `filament_check_on_start` 2, `filament_capacity_update` 3, `filament_auto_refill` 4 |
| Start Drying | `dryBoxProc` 120 | `boxId` 1, `mode` 3 = 1, `storeId` 2 the chamber, `temp` 6, `time` 7 |
| change a running drying | `dryBoxProc` 120 | the same with `mode` 3 = 3 |
| stop drying | `dryBoxProc` 120 | `boxId` 1, `mode` 3 = 0, `storeId` 2 |
| automatic drying | `dryBoxProc` 120 | `boxId` 1, `mode` 3 = 5; on: `autoSw` 4 = 1 and `storeId` 2 the chamber; off: `autoSw` 4 = 0 and `storeId` 2 = 3 |

### The buttons under a fault

| button | message | field |
|---|---|---|
| OK, Stop printing, Resume printing, Refill | after what the button does, two messages: 336 with both fields, 336 with the first alone | `clearFaultCode` 54, `Popup_Fault_Code` 55 = the fault's number |
| OK, faults 2831 to 2931 (CFS) | first | `clearMaterialBox` 41, present |
| OK, faults 2781 to 2830 (motors) | first | `retryMotor` 42, present |
| Retry | first the same two messages, then one of the next three | |
| Retry, faults 2831 to 2931 | then | `retryMaterialBox` 40, present |
| Retry, faults 2781 to 2830 | then | `retryMotor` 42, present; for 2784 also `printCtr` 7 = 3 |
| Retry, any other fault while a print is paused | then | `printCtr` 7 = 3 |

Which fault shows which buttons stands in [dialogs.md](../dialogs.md).

### Calibration and tests

| button | field | value |
|---|---|---|
| measure the bed | `autoLevel` 22 | the number of points in X, from the shared memory |
| resonance test | `resonanceTest` 32 | an empty text |
| belt tension | `beltTension` 39 | an empty text |
| cutter | `cutterCalibrate` 43 | an empty text |
| Z axis | `doubleZCalibrate` 56 | an empty text |
| laser and camera test pages | `laserCalibration` 110 | present |
| PID test of nozzle; of bed | `tempPidPre` 82, then `startAutoPid` 83 | `id` 1 = 1, `temp` 3, then 1; `id` 1 = 2, `temp` 3, then 2 |
| factory test pages | `consoleCtl` 29 | gcode as text |

### Settings

One `SystemSetting` in `SysSetting` 51 with one field: `selfTest` 2, `soundSw` 3, `screensaver` 4 (3, 5 or 120), `language` 6,
`screenValue` 7 (brightness), `soundSize` 9, `soundEffect` 10 (1 to 4), `lightSw` 12, `timeZone` 14, `serverConfig` 15,
`upgradeRemind` 16, `serverLocal` 17, `agreePrivacy` 18, `dataCollect` 20, `smartLightSw` 22, `hotbedWaitSw` 23,
`darkUpgradeSw` 24, `serverOpt` 25, `factoryTestType` 30.

| page | field | value |
|---|---|---|
| time-lapse | `delayImagePre` 84 | one of `sw` 1, `location` 2, `frame` 3, `interval` 4 |
| camera checks | `aiPre` 86 | one of `sw` 1, `waste_Switch` 2, `pausePrint` 4, `firstFloor` 5, `flowDetect` 12, `flow_Em_Detect` 14, `aiMode` 17 |
| a part was replaced or cleaned | `devMaintain` 44 | `title_1` 1, `title_2` 2, `value` 3 = 0 |
| nozzle size | `hwConfig` 45, `nozzleDiameter` 1 | mm |
| Wi-Fi: connect; to a known one; disconnect; forget | `connectWifi` 100; `connectSaveWifi` 101; `disconnectWifi` 102; `removeWifi` 103 | `ssid` 3; `pass` 4 for the first, empty for an open network |
| update from the internet; from the USB stick | `startUpgrade` 52 | `ota` 1 with `deviceType` 1 and `url` 7; `local` 2 with `deviceType` 1 and `imagePath` 9 |
| account: ask again | `updateUserCxyInfo` 109 | present |
| upload the log; a time-lapse video | `uploadLocalLog` 108; `uploadLocalVideo` 107 | empty; the video's path |
| factory reset | `SystemReset` 50 | bits 0 to 3, one per kind of data |

### Commands without a button

The sender knows them (`0x2d330`), and no page of the K2 Plus uses them: `printCtr` 6, `stopAllHeating` 33, `materialDelect` 12,
`insertFilament` 26, `powerLossSw` 13, `powerLossPre` 85, `materialPre` 80, `startWarmUp` 81, `manualLevel` 21, `autoLevelPoints` 23,
`setCrTouch` 24, `bedMeshInfo` 38, `stepValue` 14, `acceleration` 15, `maxJerk` 16, `maxSpeed` 17, `axisOffset` 20,
`hotendPid` 18, `bedPid` 19, `restartKlipper` 30, `firmwareRestart` 31, `detection` 3 of `aiPre`; of the settings `autoOff`, `themeMode`, `uiDirection`, `fullScreen`,
`lightValue` and `hostName`. Older printers with the same program had pages for them. A new screen can use them; their values
stand in [gcode.md](../../master_server/contracts/gcode.md).

## Questions

A question has an even number and its answer the next odd one. It has no payload unless the table names one.

| number | when | payload |
|---|---|---|
| 302, 304, 306, 334, 350, 352, 354, 362 | at the start | |
| 320, 324 | pages of time-lapse and camera checks | |
| 326; 328 | Wi-Fi state; networks in reach | |
| 330 | update page | `UpgradeInfoList`, `ota` for the internet, `local` for the USB stick; `deviceType` 0 system, 1 boards, 4 to 7 the four boxes |
| 342 | account page | |
| 346 | CFS test page | an empty `MutableTypeData` |
| 348 | once after the start | |
| 366 | opening the page with moves and temperatures, printer idle | |

Stock's screen never asks 308, 310, 312, 314, 316, 318, 322, 332 and 344, although it handles most of the answers. It reads file
lists from files and the position from the shared memory.

## Words without an answer

| number | payload | when |
|---|---|---|
| 200 | 64 bytes, text `1` | a key was touched; `2` in two places for a second sound |
| 206 | `ExportLogState`: `state`, `progress` | while the screen itself packs the log onto a USB stick |
| 301 | `ServerTest`, "I am display server!" | the answer to 300, a test text |
| 356 | 64 bytes, text: the step | laser test page |
| 358 | 64 bytes, text: the step | camera test page |
| 369 | text `<number>`, tab, the dialog's text | a fault is handed to the dialog (`0x3364c`); new in 1.1.8.0 |

## Where this page and the other side differ

Every number and field above is in [sockets.md](../../master_server/contracts/sockets.md) with the same meaning. The screen adds this:

- **366 and 365** have no content, but a purpose. 366 goes to the app program, and on 365 the screen asks for the account again (342).
  So 366 means: look whether the printer is still bound to its account.
- **301** is no first word: it answers 300. Stock's `master-server` does not send 300.
- **Nine questions** of its table are never asked by the screen, see above.
