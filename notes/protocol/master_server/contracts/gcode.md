# Contract: the gcode master-server sends

You need this page when you want the exact G-code behind a button of the screen or the app. Begin with
[master-server](../../../../docs/master_server.md).

Every gcode text that `master-server` 1.1.8.0 builds in `Control/PrintfManager.c` and `Control/AppFuncModule.c`, to the last character. What it sends when a print
starts, pauses or ends is in [print.md](print.md) and [pause_resume.md](pause_resume.md); how the CFS lines are used and what their errors do is in [cfs.md](cfs.md).

`\n` is a line break inside one script: klippy runs the lines one after another. `<text>` is the text the client sent.
`%d`, `%.2f` and the like are C formats, so the number of digits is stock's.

## Commands from the screen, the app and the LAN page

Each message is one command on the controller queue. The gcode goes out as `gcode/script` unless the row says otherwise.
**reply** is the number under which klippy's answer comes back; the client gets it as message number plus one.

### Moves, homing, motors

| message | gcode | reply | handler |
|---|---|---|---|
| 6012 | `G28 <text>` | 1012 | `0x53f34` |
| 6014 | `SAVE_GCODE_STATE NAME=myMoveState\n G91\n G0 <text>\n M400\n RESTORE_GCODE_STATE NAME=myMoveState` | 1015 | `0x5409c` |
| 6016 | `G0 Z10 F7800\n G0 <text> F7800\n G0 Z0 F7800`; when an axis is not homed, `G28\n ` before it in the same script | 1016 | `0x541f0` |
| 6032 | `M84` | 1021 | `0x549a8` |
| 6042 | `SET_GCODE_OFFSET Z_ADJUST=<text> MOVE=%d\n Z_OFFSET_APPLY_PROBE`; `MOVE` is 1 when Z is homed. Homed and outside a print, `G0 Z0 F600\n M400\n ` before it | 1017 | `0x5442c` |
| 6026 | `G29 BED_TEMP%d`, the bed's target in whole degrees. There is no `=` in stock's text | 1028 | `0x554ec` |
| 6153 | `Z_AXIS_CALIBRATION` | 2039 | `0x57dac` |
| 6112 | method `update_mesh` with the client's JSON text as parameters | 2028 | `0x5c1c4` |

### Temperatures, fans, light

| message | gcode | reply | handler |
|---|---|---|---|
| 6044 | `M104 S%d` | 1022 | `0x54ab4` |
| 6046 | `M140 S%d`, or for one zone `SET_HEATER_TEMPERATURE HEATER=heater_bed_0 TARGET=%d`, `HEATER=heater_bed_1`, `HEATER=heater_bed_2` | 1023 | `0x54c04` |
| 6114 | `M141 S%d` | 1054 | `0x54dfc` |
| 6024 | `TURN_OFF_HEATERS` | 1027 | `0x55310` |
| 6018 | `M106 P0 S%d F1` (model fan), `M106 P1 S%d F1` (case fan) or `M106 P2 S%d F1` (auxiliary fan), the percent as 0 to 255 | 1024 | `0x54f4c` |
| 6022 | `SET_PIN PIN=LED VALUE=%.2f`, percent divided by 100, sent as `gcode/fast_script` | 1026 | `0x551e4` |

### Print settings

| message | gcode | reply | handler |
|---|---|---|---|
| 6052 | `M220 <text> SAVE1` | 1043 | `0x56abc` |
| 6054 | `M221 <text> SAVE1` | 1044 | `0x56c1c` |
| 6058 | `SET_VELOCITY_LIMIT ACCEL=<text>` | 1034 | `0x55e14` |
| 6060 | `SET_VELOCITY_LIMIT VELOCITY=<text>` | 1035 | `0x55f88` |
| 6062 | `SET_VELOCITY_LIMIT ACCEL_TO_DECEL=<text>` | 1036 | `0x560fc` |
| 6064 | `SET_VELOCITY_LIMIT SQUARE_CORNER_VELOCITY=<text>` | 1037 | `0x56270` |
| 6066 | `SET_PRESSURE_ADVANCE ADVANCE=<text>` | 1038 | `0x563e4` |
| 6068 | `SET_PRESSURE_ADVANCE SMOOTH_TIME=<text>` | 1039 | `0x567d4` |
| 6070 | `ENABLE_PRESSURE_ADVANCE VALUE=<text>` | 1040 | `0x56948` |
| 6094 | `Qmode` for 1, `Qmode_exit` for 0, an empty script for any other value | 2020 | `0x582e8` |
| 6104 | `EXCLUDE_OBJECT NAME=<text>`, only for an object that may be left out (`0x5bb6c`) | 2025 | `0x5bd2c` |
| 6102 | `END_PRINT` | 2022 | `0x5baf0` |
| 6132 | `LOAD_AI_SET_AI_CONTROL_PREFER`, then ` SWITCH=%d` and ` WASTE_SWITCH=%d`, each when the client gave it | 2033 | `0x5dbb0` |

### The CFS and filament

| message | gcode | reply | handler |
|---|---|---|---|
| 6096, 6098 | load and unload at the extruder: klippy's own step list, see [cfs.md](cfs.md) | 5001 | `0x58534`, `0x59018` |
| 6116, 6118 | load and unload through the CFS: klippy's own step list. `BOX_LOAD_MATERIAL_EXTRUDE_MATERIAL TNN=<text>` and `BOX_LOAD_MATERIAL_MATERIAL_FLUSH TNN=<text>` take the place of the two steps with these names | 5001 | `0x59c4c`, `0x5a854` |
| 8500 | `BOX_MODIFY_TN <text>` | 2029 | `0x56558` |
| 8511 | `BOX_ENABLE_CFS_PRINT ENABLE=1` or `BOX_ENABLE_CFS_PRINT ENABLE=0` | 2032 | `0x5d9e8` |
| 6120 | `BOX_INFO_REFRESH ADDR=%d NUM=%d`, `NUM` 1, 2, 4 or 8 for slot A to D; all slots: `BOX_INFO_REFRESH ADDR=%d NUM=15` | 2030 | `0x5b2bc` |
| 6126 | `BOX_TNN_RETRY_PROCESS` | 2016 | `0x57eb4` |
| 6128 | `BOX_ERROR_CLEAR` | 2017 | `0x58010` |
| 6134 | `BOX_MOVE_TO_SAFE_POS\nM400` | 2037 | `0x5de3c` |
| 6110, mode 0 to 3 | `BOX_SET_DRY_MODE ADDR=%d MODE=%d NUM=%d TARGET_TEMP=%d TOTAL_TIME=%d` | 2043 | `0x5e228` |
| 6110, mode 5 | `BOX_AUTO_SET_DRY_MODE ADDR=%d ENABLE=%d KEEP_DRY_BIN_CHOICE=%d` | 2043 | `0x5e228` |
| 6110, mode 6 | `BOX_SET_AUTO_HUMIDITY_MODE ADDR=%d ENABLE=%d KEEP_DRY_BIN_CHOICE=%d` | 2043 | `0x5e228` |
| 6110, mode 7 | `BOX_PAUSE_DRY ADDR=%d NUM=%d` | 2043 | `0x5e228` |
| 6110, mode 8 | `BOX_CONTINUE_DRY ADDR=%d NUM=%d` | 2043 | `0x5e228` |
| 6147 | method `filament_state_get` | 2024 | `0x5d5f4` |

### Service

| message | gcode | reply | handler |
|---|---|---|---|
| 6080 | `CXSAVE_CONFIG` | 1048 | `0x547b0` |
| 6084 | `<text>` alone: a macro by name | 1050 | `0x57680` |
| 6086 | `<text>` alone: the console | 1051 | `0x577a8` |
| 6088 | method `gcode/restart` | 2011 | `0x578d0` |
| 6090 | method `gcode/firmware_restart` | 2012 | `0x57928` |
| 6092 | `INPUTSHAPER <text>` | 2013 | `0x57980` |
| 6122 | `BELT_TENSION <text>` | 2014 | `0x57ae4` |
| 6124 | `CALIBRATE_CUT_POS <text>` | 2015 | `0x57c48` |
| 6130 | `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5` | 2018 | `0x58194` |
| 6106 | `SET_MAINTENANCE_ITEM_VARIABLE NAME=<text> VARIABLE=<text> VALUE=%d` | 2026 | `0x5beac` |
| 6108 | `SET_NOZZLE_DIAMETER VALUE=%.3f` | 2038 | `0x5c044` |
| 6145 | method `getAdxl345Status`, `getAdxl345Status_x` or `getAdxl345Status_y` | 2023 | `0x5d6f4` |
| 6518 | method `getBootLoaderVersion` | 2019 | `0x5d69c` |

### Commands klippy never gets

These handlers put their text on the queue of an older printer on a serial line (`PrintControlQueueGcode`, `0xa3a60`).
Nothing empties that queue: the function that would start its threads (`0xa4600`) is never called. A new client should not
use these commands.

`M108` (6040, 6082), `M107` (6020), `G90` (6034), `G91` (6036), `M502` (6038), `M17 <text>` (6030), `M206 <text>` (6078),
`M301 <text>` (6048), `M304 <text>` (6050), `M92 <text>` (6056), `M412 <text>` (6072), `M413 <text>` (6074),
`M280 <text>` (6076), `M114 <text>` (6142).

## Jobs of the laser and the nozzle camera

`Control/AppFuncModule.c` runs these. One job runs at a time; each line goes out as `gcode/script` under reply number 5001,
and the job waits for klippy's answer without a limit.

### Pieces the jobs share

| gcode | what for | function |
|---|---|---|
| `G0 X%0.2f Y%0.2f F%0.2f\nM400` | a move in the plane | `DetectMoveXy` |
| `G0 Z%0.2f F%0.2f\nM400` | a move of the bed | `DetectMoveZ` |
| `BOX_MOVE_TO_SAFE_POS\nM400` | to the safe place | `MoveToSafePos` |
| `BOX_GO_TO_EXTRUDE_POS\nM400` | over the waste chute | `MoveToExtrudePos` |
| `BOX_MATERIAL_FLUSH LEN=140 VELOCITY=360 TEMP=%d`, then `BOX_NOZZLE_CLEAN` | flush and wipe | `FlushAndCleanNozzle` |
| `M106 P0 S255`, `M106 P2 S255`; off: `M106 P0 S0`, `M106 P2 S0` | model and auxiliary fan | `FansControl` |
| `M104 S%d`, `M140 S%d`, then it watches the measured temperatures | heat without waiting in klippy | `RapidToTargetTemp` |
| `CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60`, `CX_NOZZLE_CLEAR`, `ACCURATE_G28` | home for a laser test when an axis is not homed | every laser test |
| the lines of a gcode file, one after another | print the test pattern | `SendDrawFlowLineGcode`, `SendGcodeLine` |

### The jobs, in the order they send

Moves are left out. "Home" means the line is sent when X, Y or Z is not homed.

| job | started by | gcode |
|---|---|---|
| pressure advance by the nozzle camera, `0xca730` | a print start, mode 0 | home: `G28`; `M104 S%d`, `M140 S%d`; `T%d`; flush and wipe; the test pattern; `BOX_NOZZLE_CLEAN`; both fans on; `M109 S%0.1lf` with 140; both fans off; `BOX_NOZZLE_CLEAN`; `BOX_MOVE_TO_SAFE_POS\nM400` |
| the same with collected pictures, `0xc8828` | a print start, mode 1 | home: `G28`; `M109 S%0.1lf` with the file's nozzle temperature; `T%d`; the test pattern |
| pressure advance by the laser, `0xc0530` | a print start, mode 2 | home: `G28`; `M109 S%0.1lf`; `T%d`; `M190 S%0.1lf`; the test pattern; both fans on; `FIRST_FLOOR_PAUSE_POSITION`; both fans off |
| flow ratio by the nozzle camera, `0xc6800` | a print start | as mode 0 |
| laser calibration, `0xccb60` | message 6100, and the step `LASER_CALIBRATION` of a macro list | home: `G28` |
| scan of the bed, `0xcd22c` | a print start | home: `G28` |
| first layer check, `0xce7f4` | a print start, but in this version nothing sets the variable that asks for it | `FIRST_FLOOR_PAUSE_POSITION` |
| laser test 1, the board, `0xd81e8` | message 6149, step 1 | the three homing lines; at the end `M104 S0`, `M140 S0` |
| laser test 2, the offset and the bed, `0xd2850`, `0xd7444` | message 6149, step 2 | the three homing lines; `M190 S%0.1f` with 60; the test pattern; `M104 S0`, `M140 S0` |
| laser test 5, flow lines by photo, `0xc3370`, `0xc3648` | message 6149, step 5 | the three homing lines; the test pattern; at the end `M104 S0`, `M140 S0`, `M84` |
| laser test 7, the pressure on the bed, `0xd90fc` | message 6149, step 7 | the three homing lines; at the end `M104 S0`, `M140 S0` |
| camera test 1, pressure advance, `0xda750`, `0xc4c10`, `0xc4fe8` | message 6151, step 1 | the lines of the next section; then the test pattern, `BOX_NOZZLE_CLEAN`, both fans on, `M109 S%d` with 170, both fans off, `BOX_NOZZLE_CLEAN`; at the end `M104 S0`, `M140 S0`, `M84` |
| camera test 2, flow ratio, `0xdaf44` | message 6151, step 2 | at the end `M104 S0`, `M140 S0`, `M84`; its two steps are empty functions in this version |

Between two lines a job looks whether it was canceled, and then leaves without the rest of its lines. The tests of messages
6149 and 6151 send their last lines (`M104 S0`, `M140 S0`, `M84`) all the same.

### Before camera test 1

`0xda750` sends, in this order: `WAIT_TEMP_END`; `SET_GCODE_OFFSET Z_ADJUST=%.3f MOVE=0\n Z_OFFSET_APPLY_PROBE` when a Z offset is
set; `M220 S100 SAVE1`; `M221 S100 SAVE1`. With `prtouch_v3` it goes on with `PRINT_TEMP_SET EXTRUDER_TEMP=%f BED_TEMP=%f ` (220
and 50); `G28 Z`; `NOZZLE_CLEAR`; the same `PRINT_TEMP_SET` line with `WAIT_TEMP=1 ` behind it; `NEXT_HOMEZ_NACCU`; `G28 Z`;
`BED_MESH_CALIBRATE`. The last line is `CXSAVE_CONFIG` on every machine.

### The test pattern of camera test 1

`0xc2b74` copies the pattern to `/tmp/Auto_pressure_advance_mode.gcode.tmp` first. A line that contains the left text is
replaced by the right one with `\r\n` behind it; every other line stays.

| in the pattern | sent instead |
|---|---|
| `M109 S` | `M109 S%0.1lf`, 220 |
| `M190 S` | `M190 S%0.1lf`, 50 |
| `M140 S` | `M140 S%0.1lf`, 50 |
| `SET_VELOCITY_LIMIT ACCEL=` | `SET_VELOCITY_LIMIT ACCEL=%0.0lf`, 5000 |
| `SET_VELOCITY_LIMIT ACCEL_TO_DECEL=` | `SET_VELOCITY_LIMIT ACCEL_TO_DECEL=%0.0lf`, 5000 |
| `;TNumber` | `T%d`, the tool |
| `;G0 originX originY F30000` | `G0 X%.1f Y%.1f F30000`, the place of the pattern |
| `;G92 originX originY` | `G92 X%.1f Y%.1f`, the same place |
| `F10800` | the line up to it, then `F%d`, 12000 |
| `; Flow Detection Photo Start x = `, `; Flow Detection Photo Start y = `, `; Flow Detection End y = ` | the same comment with the place added, `%.1f` |

### Texts nothing in the program uses

`SET_PIN PIN=LED VALUE=%.2f` (`SetLight`), `G0 X%0.2f Y%0.2f Z%0.2f F%0.2f\nM400` (`DetectMoveXyz`),
`ENABLE_PRESSURE_ADVANCE VALUE=%d`, `BED_MESH_PROFILE LOAD=default` and `BED_MESH_CLEAR`, and the older tests at `0xbe6b8`,
`0xbf548`, `0xcfdb0`, `0xd0ad4`, `0xd18c8`, `0xd48a0`, `0xd5b10` and `0xd66c8`. Besides lines from the tables above those
send `M190 S%f `, `M109 S%f ` (`0xd48a0`) and `M104 S170` (`0xbe6b8`).
