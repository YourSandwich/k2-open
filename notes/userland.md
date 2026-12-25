# Creality userland on the K2 Plus - static integration map

You need this page when you replace one of Creality's services or the screen's program. Which programs there are is on [Every
program](../docs/programs.md).

Stock `1.1.7.0` rootfs. This map is written for whoever builds a replacement for the Creality display software or services:
what each stock service runs, how it talks to klippy and to the other services, which files it shares, and how stock updates
itself. Everything here comes from the rootfs statically (scripts, configs, binary strings, disassembly). Claims marked
*inference* are not established. Nothing here is live-confirmed; the live diff of this traffic is the FLOW "Userland" gate.

## Commands and evidence

Run from the repo root, bash. Bulk outputs stay outside the repository.

```bash
R=~/k2-firmware/1.1.7.0/rootfs; U=~/.cache/k2-open/surface/userland; mkdir -p $U
for b in master-server display-server app-server web-server Monitor audio-server wifi-server \
         upgrade-server burn-server device_manager webrtc cam_app; do
  strings -n 4 $R/usr/bin/$b > $U/$b.strings; done
readelf -dW $R/usr/bin/<binary> | grep NEEDED                    # linked libraries
readelf --dyn-syms -W $R/usr/bin/<binary> | grep -E ' (msgget|msgsnd|msgrcv|shm_open|sem_open|socket|bind|listen|connect)@'
python3 tools/decompile/pbc_schema.py $R/usr/bin/<binary> > $U/<binary>.proto.txt   # protobuf-c schema
r2 -q -e scr.color=0 -c 'aaa; axt @ sym.imp.msgget' $R/usr/bin/master-server     # call sites
command grep -rlaE '<pattern>' $R                                # sweeps; the shell's grep skips binaries
```

- `tools/decompile/pbc_schema.py` walks every protobuf-c
  `ProtobufCMessageDescriptor` (magic `0x28aaeef9`) through the ELF load
  segments and prints name, field names, ids, labels, types and nested message
  types.
- Addresses below are virtual addresses of non-PIE executables (`master-server`
  loads at `0x10000`). r2 `6.2.0` needs `aaa`; `aa` alone finds no call sites
  here.
- Source-file names come from the services' own log calls, which pass
  `"<file>.c:<line>"` strings (e.g. `Control/SocketKlipper.c:84`).

## Services and start order

From `/etc/rc.d/` (`S<nn>` start order; `procd` services respawn) and
`/etc/init.d/*`:

| start | service | binary / command | role | needs to start offline (static) |
|------:|---------|------------------|------|---------------------------------|
| 13 | `mcu_update` | `mcu_util`, `mcu_util_485` | compares and flashes MCU, nozzle, bed and CFS firmware (update paths) | MCU serial ports, `/usr/share/klipper/fw` |
| 15 | `device_manager` | `/usr/bin/device_manager` | ubus objects `camera ethernet laser udisk usb_keyboard` (`set_state`, notify) | `ubusd` |
| 16 | `refresh_device_status` | script | posts initial `udisk`/`laser`/`camera` state over ubus | `device_manager` |
| 54 | `klipper_mcu` | `klipper_mcu -r` | Linux host MCU (`[mcu rpi]`) | - |
| 55 | `klipper` | `taskset 0x2 /usr/share/klippy-env/bin/python klippy.py /mnt/UDISK/printer_data/config/printer.cfg -l .../logs/klippy.log -a /tmp/klippy_uds` (`init.d/klipper:268`) | klippy | MCU serial ports; copies the board config on version change (`init.d/klipper:67-245`) |
| 56 | `moonraker` | `moonraker-env/bin/python moonraker.py -c /usr/share/moonraker/moonraker.conf` | Moonraker on `0.0.0.0:7125`, via `/tmp/klippy_uds` | `/tmp/klippy_uds`; skipped during a test in the factory |
| 60 | `dbus` | `dbus-daemon` | no Creality service links libdbus (`readelf`) | - |
| 80 | `nginx` | `nginx` | Fluidd on `:4408`, proxies `/printer /api /access /machine /server /websocket` to `127.0.0.1:7125` and `/webcam*/` to `127.0.0.1:8080-8083` (`nginx.conf:16-114`) | - |
| 80 | `adbd` | `adbd` | Android debug bridge | - |
| 96 | `wipe_data` | `/usr/bin/wipe_data` | *inference*: serves the factory reset socket | - |
| 97 | `webrtc` | `/usr/bin/webrtc <SN> <env>` | camera streaming to the cloud; reads `system_config.json` `.user_info.deploy_setting` (`init.d/webrtc:12-85`) | a valid SN from `get_sn_mac.sh`, else it exits |
| 99 | `app` | `master-server audio-server wifi-server app-server display-server upgrade-server web-server Monitor` (`init.d/app:9-20`), one procd instance each | the Creality userland (below) | see per service |
| 99 | `S99swupdate_autorun` | `/sbin/swupdate_cmd.sh` | runs a pending `swupdate` (update paths) | U-Boot env |

Also: `klipper_watcher.sh` sets klippy's `oom_score_adj` to `-500` through
`ubus call service list` (`/usr/bin/klipper_watcher.sh:5-11`). No cron jobs:
`/etc/crontabs` is empty, so `crond` returns early (`init.d/cron`). Camera
helpers `cam_app` / `cam_sub_app` (`/dev/video0`, `/var/run/*_timelapse.pid`,
`*_ai_image.pid`) and `ai_capture` / `ai_engine` are started outside these
init scripts. *Inference*: by `master-server`, which creates `/tmp/camera_main`.

## The architecture in one paragraph

`master-server` is the hub. It is the only process that speaks klippy's API: it
is the only binary holding klippy JSON-RPC method names. Every other Creality
service carries `/tmp/klippy_uds` only as a string in a shared library and has
no method strings. The satellites (`display-server`, `app-server`,
`web-server`, `audio-server`, `wifi-server`, `upgrade-server`, `burn-server`)
talk to `master-server` over System V message queues, in protobuf-c messages.
They read its state from four POSIX shared-memory segments guarded by named
semaphores. A replacement display either speaks this queue protocol to
`master-server`, or replaces `master-server` too and talks to klippy
(or Moonraker) directly.

## Klippy API as `master-server` uses it

Socket: `/tmp/klippy_uds` (`init.d/klipper:268`). Client code:
`Control/SocketKlipper.c`. The client binds its own Unix socket (`bind` at
`0x51260`, `sockaddr_un` length `0x6e`, after `create klipper socket = %d`) and
connects at `0x512f0`. *Inference*: to `/tmp/klippy_client` and
`/tmp/klippy_uds` (both strings).

JSON-RPC methods it names: `info`, `list_endpoints`, `objects/list`,
`objects/query`, `objects/subscribe`, `register_remote_method`,
`gcode/script`, `gcode/fast_script`, `gcode/subscribe_output`, `gcode/restart`,
`gcode/firmware_restart`, `pause_resume/pause`, `pause_resume/resume`,
`pause_resume/cancel`, `breakheater`.

Of the 37 endpoints the stock tree registers (open `.py` plus the closed
modules' captures), `master-server` carries 31. Registrars:

| endpoint | registered by |
|----------|---------------|
| `info`, `objects/*`, `gcode/*`, `register_remote_method`, `emergency_stop`, `shakehands` | `webhooks.py` (`gcode/fast_script` at `:448`; `list_endpoints` built in at `:317`) |
| `pause_resume/pause`, `resume`, `cancel`, `cancel_continue_print`, `check_continue_print_state`, `set_print_first_layer`, `fast/response`, `fast/stop`, `getBootLoaderVersion` | `extras/pause_resume.py` |
| `breakheater` | `extras/heaters.py:481` |
| `filament_conflict_check`, `filament_state_get` | `box_wrapper` |
| `motor_err_detail_data`, `motor_dev_uuid`, `motor_cut_detail_data`, `motor_param_modifi_data` | `motor_control_wrapper` |
| `platform_board_state_get` | `prtouch_v3_wrapper` |
| `get_mesh`, `update_mesh` | `extras/bed_mesh.py` |
| `getAdxl345Status` | `extras/adxl345.py` |

Not named by `master-server`, nor by any other binary in the rootfs:
`force_stop` (`motor_control_wrapper`), `emergency_stop` (`webhooks.py`),
`gcode/help` (`webhooks.py`), `get_cx_fan_status` (`extras/fan_feedback.py`),
`get_maintenance_item` (`extras/virtual_sdcard.py`), `zdown_force_stop`
(`extras/z_align.py`). They are reachable through Moonraker as
`/printer/<endpoint>` (section Moonraker).

Status objects it names (its subscribe request is built at runtime by json-c,
so the per-object field lists are not literal strings): `print_stats toolhead
virtual_sdcard gcode_move motion_report display_status exclude_object
pause_resume webhooks configfile extruder heater_bed heater_fan hotend_fan
temperature_fan chamber_fan temperature_sensor chamber_temp output_pin
fan0/fan1/fan2 filament_switch_sensor filament_sensor load_ai motor_control
filament_rack prtouch_v3 belt_mdl mdlx belt_mdl mdly`, plus `gcode_macro`
`PRINTER_PARAM`, `MAINTENANCE_ITEM`, `PRINT_CALIBRATION`, `LOAD_MATERIAL`,
`QUIT_MATERIAL`, `BOX_LOAD_MATERIAL`, `BOX_QUIT_MATERIAL`. Status keys of the
closed modules it reads are listed in each module's `surface.md` (consumers).

Gcode it sends: 70 command names in its strings, among them `G28 G29 M104
M140 M190 M400 START_PRINT END_PRINT PRINT_PREPARED ACCURATE_G28 CX_ROUGH_G28
CX_NOZZLE_CLEAR CX_PRINT_LEVELING_CALIBRATION CXSAVE_CONFIG Z_AXIS_CALIBRATION
SET_PIN SET_POSITION SET_VELOCITY_LIMIT SET_PRESSURE_ADVANCE BELT_TENSION
INPUTSHAPER PID_CALIBRATE`, 22 `BOX_*`, `FILAMENT_RACK_MODIFY`,
`MOTOR_CONTROL`, `MOTOR_CLEAR_ERR_WARN_CODE`, `NOZZLE_CLEAR`,
`NEXT_HOMEZ_NACCU`, `SAFE_MOVE_Z`. All are defined in 1.1.7.0: a registered
command or a board macro. `display-server` carries 14 more names
(`BED_MANUAL_CAL BELT_MDL_CALI READ_HX711 TEST_PRES_AMPLITUDE ...`) and the one
undefined command, `BOX_SET_FACTORY_MODE MODE=` (`box_wrapper` issues).
*Inference*: the satellites' gcode reaches klippy through `master-server`.

## The inter-service bus (what a replacement display has to speak)

### Message queues

Every satellite imports `msgget msgsnd msgrcv` (`readelf`). `master-server`
creates one queue pair per peer with `msgget`;
keys from the `movw`/`movt` pairs before each call site, labelled by the log
file of the surrounding code:

| peer (`master-server` module) | key A | key B | site |
|-------------------------------|-------|-------|------|
| `Display/DisplayManager.c` | `0x010540ee` | `0x01054114` | `0x10eb0c`, `0x10eb88` |
| `App/AppManager.c` | `0x010540eb` | `0x01054115` | `0x24ed0`, `0x24f4c` |
| `Web/WebManager.c` | `0x010540ed` | `0x01054116` | `0x1212c4`, `0x121340` |
| `Upgrade/UpgradeManager.c` | `0x010540ec` | `0x01054113` | `0x1161d0`, `0x11624c` |
| `Burn/BurnManager.c` | `0x010540ea` | `0x01054112` | `0x4147c`, `0x414f8` |
| `Audio/AudioManager.c` | `0x010540e8` | `0x01054110` | `0x2677c`, `0x267f8` |
| `Wifi/WifiManager.c` | `0x010540e7` | `0x0105410f` | `0x122e98`, `0x122f14` |
| `Appointment/Appointment.c` | `0x010540ef` | - | `0x25ba8` |
| `SysTransfer/SysTransfer.c` | `0x010540f1` | - | `0x10f154` |
| (unlabelled) | `0x010540f0` | `0x0114d06a` | `0xeb598`, `0xeb614` |

- Cross-check from the other side, by scanning each binary for the
  `movw r0,#imm; movt r0,#0x105` pair: `display-server` uses exactly
  `0x010540ee` and `0x01054114`. `app-server` uses its pair plus `0x01054117`,
  and `web-server` its pair plus `0x01054118`. *Inference*: an app <-> web
  queue. The other satellites load their keys differently; their pairs come
  from `master-server` only.
- Direction for Display: `master-server` stores the two queue ids at
  `0x236634` (A) and `0x236638` (B). It sends on both (`0x10ed08` on A,
  `0x10edbc` on B, both `IPC_NOWAIT` `0x800`) and receives only on A
  (`msgrcv` at `0x10ddec`, `0x10ea9c`). So B is master -> display only, and A
  carries both directions. *Inference*: separated by `mtype`.
- The send wrapper for B (`fcn.0010ed5c`) has 47 callers; the one for A
  (`0x10eca8`) sits in a function table at `0x44eb64`. The callers build the frame; it is
  described in [the contract of the sockets](protocol/master_server/contracts/sockets.md).

### Shared memory and semaphores

`master-server` creates, and the satellites map, POSIX shared memory, each
with a named semaphore (`shm_open`, `sem_open`; strings):

| segment | semaphore | mapped by (strings) |
|---------|-----------|---------------------|
| `/device_state_shm` | `/device_state_sem` | `display-server app-server web-server upgrade-server` |
| `/print_object_shm` | `/print_object_sem` | `display-server app-server web-server` |
| `/materail_box_shm` (sic) | `/materail_box_sem` | `display-server app-server web-server` |
| `/dev_maintain_shm` | `/dev_maintain_sem` | `display-server` |

`Monitor` imports `shm_open`/`sem_open` but names no segment (*inference*:
reads by a shared helper). Code: `Base/ShareState/ShareState.c`,
`create device state shm fail` and the like (`master-server` strings). The layouts are in `programs/master_server/include/ShareState.h`.

### Message schema (protobuf-c)

Every service except `Monitor` links `libprotobuf-c.so`, with generated code
`Base/Proto/MasterServer.pb-c.c`, `DisplayServer.pb-c.c`, `WebServer.pb-c.c`,
`AudioServer.pb-c.c`, `appProtoBuff/app.pb-c.c` (strings). `pbc_schema.py`
recovers the full schema:

- `display-server`, `web-server` and `audio-server` hold the identical
  58-message schema (`cmp`).
- `master-server` holds 66 messages: those plus `AudioNum`, `AxisPara`,
  `ControlRange`, `CurMcuVersion`, `CurMcuVersionList`, `GcodeCmd`,
  `GcodeCmdRes`, `GcodePhotoInfoRes`.
- `app-server` holds 59: the 58 plus `ExclusionObject`.

It is one shared schema compiled in subsets. No package names, no enums, no
services. Examples:

- `AppControlPrint`: `print`, `pause`, `stop`, `gcodeCmd`, `setPosition`,
  `opGcodeFile`, nested `Extruder`, `HeaterBed`, `MultiFan`, `AiControlPrefer`.
- `WebControlPrint`, `SystemSetting`, `SystemConfigProto`.

The full dump is in `$U/master-server.proto.txt` (66 messages, 540 fields).

### Signals and other local channels

- Every satellite can restart the hub: `active restart master server` /
  `killall -9 master-server` (strings). `init.d/app` stops all of them with
  `killall -9` (`:60-65`).
- A Unix socket every service can write to starts a factory reset. *Inference*:
  served by `wipe_data`.
- `/tmp/ai_server_uds`, `/tmp/ai_clent_uds` (sic): the AI detection socket
  (`Control/AppFuncModule.c:231`, `Control/CppModule/ai_server.cpp:86`).
- `/tmp/uvc_fifo`: a camera FIFO, shared with `webrtc`.
- One more Unix socket of `master-server` belongs to `SysTransfer/SysTransfer.c`
  (*inference*, from the error text `SysTransfer.c:727`).
- ubus: `device_manager` owns `camera ethernet laser udisk usb_keyboard`
  (`set_state`, notify). Hotplug scripts set `udisk`, `ethernet`,
  `usb_keyboard` (`/etc/hotplug.d/*`), and `refresh_device_status` sets `laser`
  and `camera`. `master-server` subscribes (`ubus_subscribe`,
  `ubus_register_subscriber`).
- prtouch's debug UDP: `PRTouchEndstopWrapper.print_msg` references
  `socket`/`sendto`, and the blob interns `AF_INET SOCK_DGRAM` and the config
  key `prth_dbg_ippt` (attribute `dbg_ippt`, default `None`;
  `prtouch_v3_wrapper.init.txt`). No stock config sets it, so there is no
  default target. It is off unless configured. The value is an address
  alone, and the port is always 21021.

### Network listeners

| port | process | gate | evidence |
|------|---------|------|----------|
| 7125/tcp | Moonraker | always (except PCBA test) | `moonraker.conf:2-3` |
| 4408/tcp | nginx (Fluidd + proxy) | always | `nginx.conf:16` |
| 8080-8083/tcp | MJPEG streamers (nginx upstreams) | - | `nginx.conf:97-114` |
| web-server HTTP(S) | `web-server` (`Server/Httpd.cpp`, `WebSocket.cpp`) | always | 80 and 443, compiled in (`programs/web_server/Server/Httpd.cpp`); no config file sets `http_port` or `https_port` |
| cloud | `app-server` via `libcrealitycloud.so` | network plus cloud binding | MQTT (Paho, `cloudMqttServer`), HTTPS `api.crealitycloud.com` / `.cn`, Aliyun OSS |
| cloud | `webrtc` | valid SN | `libwebsockets`, `libnice`, `libsrtp2` |

A debug switch in `master-server` opens two more listeners without a login.
It is off by default.

## Moonraker

Stock runs upstream Moonraker (`API_VERSION = (1, 0, 5)`, `moonraker.py:48`;
no Creality-specific string anywhere in `/usr/share/moonraker`). Its config
(`/usr/share/moonraker/moonraker.conf`):

- `0.0.0.0:7125` and `klippy_uds_address: /tmp/klippy_uds`;
- `[authorization] force_logins: False`, `trusted_clients` covering every
  private range (`10.0.0.0/8`, `172.16.0.0/12`, `192.168.0.0/16`, ...);
- `[octoprint_compat]` and `[history]`;
- no `[update_manager]`, so that component is not loaded.

Its HTTP routes are upstream's (100 routes and remote methods in the source:
`/server/*`, `/machine/*` including `services/restart` and `reboot`,
`/access/*`, `/api/*` OctoPrint compatibility). At connect it calls klippy's
`list_endpoints` and registers every klippy endpoint except
`list_endpoints`, `gcode/subscribe_output` and `register_remote_method` as
`GET`/`POST /printer/<endpoint>`, and as websocket method
`printer.<endpoint>` with `/` turned into `.` (`klippy_connection.py:314-321`,
`app.py:60-63`, `:323-339`, `:432-443`). Clients on a private network need no
login. No Creality service names port 7125 or a Moonraker
route (sweep), so Moonraker serves Fluidd (`nginx :4408`), slicers and LAN
clients only. *Inference*: Creality Print reaches the printer through
`web-server`, not Moonraker.

## Remote control paths (how the phone app and the LAN web UI drive the printer)

- **Cloud**: `app-server` (`libcrealitycloud.so`, MQTT) applies 43 "property"
  writes (`property id: <name>` strings):
  - `print pause stop gcodeCmd opGcodeFile parseGCode sendFile download
    upgrade`
  - `autohome setPosition setFeedratePct setFlowratePct speedMode`
  - `nozzleTemp2 bedTemp2 chamberTemp modelFanPct caseFanPct auxiliaryFanPct
    led autoRefill feed cAutoFeed cAutoUpdateFilament cSelfTest enableSelfTest
    enableAITest enableFaultStop excludeObjects_proc nozzleMoveSnapshot
    videoElapse livestream hostname cId logoutUserId repoPlrStatus
    firstFaultReminder spaceInfo printId cancelParseGCode
    parseLocalGCodeFile feedStateTemp2`
- **LAN**: `web-server` (HTTP plus WebSocket) applies 67 properties. Among
  them:
  - `gcodeCmd restartKlipper restartFirmware linuxUpgrade mcuUpgrade
    resetSystem motorLock zOffset`;
  - `velocityLimits accelerationLimits accelToDecelLimits
    cornerVelocityLimits pressureAdvance smoothTime`;
  - `autoLevel manualLevel resonanceTest startAutoPid`, `pause stop opGcodeFile`;
  - the `req*` queries.

  It serves `/info`, `/login` and `/downloads/{gcode,thumbnail,video}/...`.
- Both reach klippy only through `master-server`: they hold no klippy method
  strings and send protobuf messages (`AppControlPrint`, `WebControlPrint`)
  over their queue pair. *Inference*: `master-server` maps `gcodeCmd` to
  `gcode/script`, `pause`/`stop` to `pause_resume/*`, and so on. The mapping of each property is in
  `programs/master_server/App/AppManager.c` and `Web/WebManager.c`.
- `gcodeCmd` exists on both paths: arbitrary gcode from the cloud and the LAN.

## Shared files

Paths are from the services' strings. The writer and reader are stated only
where code or a script shows them.

- `/mnt/UDISK/printer_data/{config,logs,gcodes}`: klippy config (copied from
  `/usr/share/klipper/config/<board dir>` by `init.d/klipper`), logs, gcode.
- `/mnt/UDISK/creality/userdata/config/system_config.json`: device settings.
  Read by `webrtc` (`jq .user_info.deploy_setting`, `init.d/webrtc:21`), and
  named in `filament_rack_wrapper` (`system_config` attribute) and
  `master-server`'s path table (`fcn.0019c57c`).
- `/mnt/UDISK/creality/userdata/box/*.json`:
  - `tn_data.json`, `material_database.json`, `box_heater.json` belong to
    `box_wrapper`;
  - `remain_material_data.json` belongs to `filament_rack_wrapper`;
    `master-server` moves it through `/tmp/remain_material_data.temp` with
    `mv` (strings);
  - `material_box_info.json`, `material_option.json`, `material_dry_info.json`,
    `material_modify_info.json` and others are named by `upgrade-server` and
    `master-server`.
- `/mnt/UDISK/creality/userdata/{cloud,log,delay_image,...}`: cloud
  credentials, logs, timelapse.
- `/mnt/UDISK/creality/userdata/stop_error`: a flag file (`master-server` path
  table).
- `/mnt/exUDISK`: the USB stick; `/mnt/SDCARD`: update staging
  (`local_ota_update.sh`).
- `/tmp/.mcu_version`, `/tmp/.485_mcu_version`, `/tmp/mcu_update.log`: written
  by `mcu_update` (`init.d/mcu_update:10-11`), read by the services.
- `/tmp/cfs_update.json`: CFS update parameters, written by `upgrade-server`
  (string), read by `mcu_update` with `CFS=1` (`init.d/mcu_update:316-317`).
- `/tmp/creality/*`, `/tmp/load_done` (touched by `display-server`),
  `/tmp/camera_main` (touched by `master-server`), `/tmp/.stress_test`
  (factory stress test gate in `init.d/app:70-74` and `init.d/klipper:251`).

## Update paths (every way stock can update itself or its boards)

Each path below says how it
triggers, what it uses and writes, and what blocks it, statically.

| path | trigger | fetches / watches | writes | block (static) |
|------|---------|-------------------|--------|----------------|
| Rootfs/system OTA, common tail | `local_ota_update.sh <image>` (`/etc/ota_bin/`, named by every service) | the image file | `swupdate_cmd.sh -i <image> -e stable,now_A_next_B` (or `now_B_next_A` / `upgrade_recovery`) -> `fw_setenv -s` of `swu_param swu_software swu_mode` (U-Boot env) -> `swupdate -v ...`; log `/mnt/UDISK/swupdate.log`; `boot_partition` flip and reboot via `swu_next` (`/sbin/swupdate_cmd.sh:23-140`) | every path below ends here. Without `/sbin/swupdate_cmd.sh` or `swupdate`, or with `local_ota_update.sh` absent, no image is applied |
| Boot-time replay | `S99swupdate_autorun` at every boot (`START=99`) | U-Boot env `swu_mode` | runs `swupdate` again if set, up to 3 retries | U-Boot env `swu_mode` empty (`fw_printenv -n swu_mode`); the script returns when empty (`swupdate_cmd.sh:44-47`) |
| Cloud OTA | MQTT command to `app-server` (`app upgrade cmd isstart %d, url = %s, version = %s, force = %d`, `check upgrade type:%d, force:%d ,url :%s`) | the URL from the cloud | download -> common tail | no cloud: `app-server` not started, no network, or not bound (`display-server` text: `You need to bind the Creality Cloud first`) |
| Nighttime auto-upgrade | `app-server` `Function/darkUpgrade.h`: hour check `getNowHour`, window 2:00-4:00 (`display-server` text), `darkUpgrade run mqtt = %d`, `failNum`, `isForce` | cloud | common tail | switch `darkUpgradeSw` / `dark_upgrade_sw` = 0 (fields of `SystemSetting` 24, `AppControlPrint` 49, `SystemConfigProto` 47, `WebControlPrint` 74); plus the cloud block above. *Inference*: `isForce` may bypass the switch |
| LAN (web) | `web-server` properties `linuxUpgrade`, `mcuUpgrade`, `reqOtaInfo` (`get ota info`) | an uploaded image | common tail or `mcu_update` (*inference*) | `web-server` not running, or the LAN UI not used |
| USB stick | `udisk` ubus event -> `master-server` scans `/mnt/exUDISK` for `.img` (`find the upgrade file with the largest version number`) -> `upgrade-server` checks size and CRC16 (`upgrade file size check fail`, `upgrade file crc16 check fail`) | `.img` on the stick | common tail | no update image on a stick. The name holds the hardware and `ota_img_V` with the version (`programs/master_server/Upgrade/UpgradeManager.c`) |
| MCU firmware at boot | `mcu_update` (`START=13`) every boot | `/usr/share/klipper/fw/<board>/` vs the version read from each MCU (`mcu_util -g`) | flashes on mismatch (`init.d/mcu_update:77-235`) | firmware in the rootfs matching the boards; or the script disabled. |
| MCU re-flash on demand | `master-server`: `FORCE=mcu0`, `FORCE=bed0`, `FORCE=noz0 /etc/init.d/mcu_update start` (strings); `FORCE=extruder` handled by the script (`:357`) | same | same | not triggered unless `master-server` decides (*inference*: from the UI or the cloud). |
| CFS firmware | `upgrade-server`: `CFS=1 /etc/init.d/mcu_update start` with `/tmp/cfs_update.json` (`init.d/mcu_update:252-317`) | the CFS image named in the JSON | flashes the CFS over RS485 (`mcu_util_485 ... -j /tmp/cfs_update.json`) | `upgrade-server` not started, or no `/tmp/cfs_update.json` |
| Moonraker `update_manager` | - | - | - | inactive: no `[update_manager]` in `moonraker.conf` |
| Boot-time version check | none found statically | - | - | no service string or script checks for updates at boot. The cloud and night paths need `app-server` and MQTT |

The narrowest single blocks, statically: an empty `swu_mode` in the U-Boot
environment stops every rootfs path from being applied at boot, and not
starting `app-server` (or no cloud) stops both cloud paths. Board firmware is
separate: `mcu_update` on every boot and its `FORCE`/`CFS` triggers.

## What each service needs to start offline (static)

For the "Userland" gate: what each service touches at start, from strings and
scripts. Not verified by running.

| service | needs |
|---------|-------|
| `master-server` | `ubusd` (`Failed to connect to ubus`), `/tmp/klippy_uds` (klippy), `/mnt/UDISK/creality/userdata/*`, the SysV message queues it creates, the shm segments it creates |
| `display-server` | `/dev/fb0`, `/dev/input/event0` (and `/dev/input/by-id/usb_keyboard`), `master-server`'s queues and shm; `defData` files (named 17 times in its strings; `/etc/sysConfig/defData` holds fonts, icons, gcode) |
| `app-server` | network and DNS for the cloud (MQTT, HTTPS), `libcrealitycloud.so`, `libpaho-mqtt3*`; queues and shm |
| `web-server` | its HTTP port; queues and shm |
| `audio-server`, `wifi-server`, `upgrade-server`, `burn-server`, `Monitor` | queues and shm; `wifi-server` the Wi-Fi device (`libwifimg-v2.0.so`) |
| `webrtc` | a valid SN from `/usr/bin/get_sn_mac.sh sn`, else it exits (`init.d/webrtc:67-70`) |
| `moonraker` | `/tmp/klippy_uds` |
| `device_manager` | `ubusd` |

## Open

- Message queue framing: `mtype` values, header and payload placement per
  message (callers of `fcn.0010ed5c`, 47 sites, and their `msgrcv` side in
  `display-server`).
- Shared-memory layouts of the four segments.
- `web-server`'s compiled-in HTTP port.
- The mapping from cloud and LAN properties to klippy calls in `master-server`.
- The USB update file-name rule.
- Who uses the socket of `SysTransfer.c`; the unlabelled queue pair
  `0x010540f0` / `0x0114d06a`.
