# Filament rack (`filament_rack_wrapper`)

You need this page when you replace the module of the spool holder or write a host of your own. Begin with [Spool
holder](../../docs/spool_holder.md).

How the stock K2 Plus host (firmware `1.1.8.0`) drives the external filament rack: its configuration, the G-code
commands the load and unload macros call, the RFID query on the RS485 bus, the "remaining material" state it keeps on
disk, and the object other modules read. Source of truth: the closed `extras/filament_rack_wrapper.cpython-39.so`.

Everything here is confirmed off-hardware unless it is listed under "needs live confirmation". "decode" refers to
`notes/filament_rack_wrapper.decode.md`; "S `<name>`" to a scenario of `tests/klipper/filament_rack_wrapper_scenarios.py`
whose stock record is in `tests/recorded/filament_rack_wrapper.drive.txt` (a leading `/name` repeats the method of the
citation before it). The RS485 transport is `notes/protocol/serial_485_wrapper.md`. Stock defects are listed in
`notes/issues/filament_rack_wrapper.md`; the ones a caller can hit are summarised below.

The file is byte-identical in `1.1.7.0` and `1.1.8.0`, so what was recorded on either holds for both.

## Configuration

```
[filament_rack]
not_pin: !PA5
```

| Key | Type | Default | Notes |
|-----|------|---------|-------|
| `not_pin` | pin | none | the rack's button; unset logs `[filament rack] do not define not_pin` at WARNING |
| `addr` | int | `17` | read and stored, never used: the request address is the literal `0x11` |
| `extrude` | int | `140` | `0`-`300`; flush length (mm) when the material type is unchanged |
| `temp` | int | `220` | `140`-`350`; fallback nozzle temperature |
| `velocity` | int | `360` | `0`-`900`; fallback extrusion speed |
| `max_temp_flush_times` | - | `370` and `3` | read twice with incompatible bounds, so it cannot be set at all |
| `didi` | float list | `()` | beep pattern: seconds, beep on even entries |
| `need_clean_length` | int | `70` | `0`-`200`; stored, no method reads it |

Evidence: `tests/recorded/filament_rack_wrapper.init.txt`; decode, `FilamentRackWrapper.__init__`;
S `FilamentRackWrapper.__init__/*`. The section above is stock
`config/F008_CR0CN240319C13/box.cfg:7-8`.

- The two reads of `max_temp_flush_times` fill `diff_material_type_min_flush_len`
  (`getfloat`, default `370`, `300`-`1000`) and `max_temp_flush_times` (`getint`, default `3`,
  `0`-`10`). Any value fails one of them: `3` stops at `key252`, `370` at `key253` (S
  `__init__/max_temp_flush_times_3`, `/max_temp_flush_times_370`).
- A `[motor_control]` section with `switch: 1` (the stock board's `motor_control.cfg:9`) makes the
  rack wait for the `auto_addr:start` event before it queries the bus; without the section, or
  with any other value, it waits for `klippy:ready`. A `[motor_control]` section without `switch`
  stops klippy with `key335` from this module (S `__init__/motor_control_switch_1`, `_0`, `_2`,
  `/motor_control_without_switch`).
- The object is `filament_rack` (`extras/filament_rack.py:1-3`). Construction loads `buttons`,
  registers the eight commands below (none has a help text) and handlers for `klippy:ready`, and
  builds the remaining-material object, which reads or creates its file (below). No webhook.
- At `klippy:ready` it looks up `serial_485 serial485`, `toolhead`, `print_stats`,
  `output_pin fan0` and `box` without a default: a config without any of them fails at ready with
  `key122 Unknown config object` (S `find_objs/missing_*`).

## G-code

| Command | Parameters | Effect |
|---------|-----------|--------|
| `FILAMENT_RACK` | ignored | the RFID query below |
| `FILAMENT_RACK_MODIFY` | `COLOR_VALUE`, `MATERIAL_TYPE`, `VENDER` (raw strings) | stores them as the rack's current material; each missing one logs `<name> get failed` at WARNING and stores `'-1'` |
| `FILAMENT_RACK_SAVE_FAN` | ignored | remembers fan0's value (only if none is remembered) and switches fan0 off: `SET_PIN PIN=fan0 VALUE=0.0` |
| `FILAMENT_RACK_RESTORE_FAN` | ignored | `SET_PIN PIN=fan0 VALUE=<remembered, %.2f>` if one is remembered, then forgets it |
| `FILAMENT_RACK_PRE_FLUSH` | ignored | nothing |
| `FILAMENT_RACK_SET_TEMP` | ignored | heats to the higher of the two materials' temperatures and waits, then `M400` |
| `FILAMENT_RACK_FLUSH` | ignored | purges the old material, below |
| `SET_COOL_TEMP` | ignored | `paused`: saves the nozzle target into `PRINTER_PARAM.hotend_temp` if it is at least `min_extrude_temp`, then `M104 S140`; `printing`: WARNING `unknown action`; any other state: `M104 S0` |

Evidence: decode, each `cmd_*` method; S `cmd_filament_rack_modify/*`, `cmd_save_fan/*`,
`cmd_restore_fan/*`, `cmd_filament_rack_pre_flush/*`, `cmd_set_cool_temp/*`. The stock macros
call them in this order: load is `SAVE_FAN`, `PRE_FLUSH`, `SET_TEMP`, then `FLUSH`, then
`RESTORE_FAN` and `SET_COOL_TEMP`; unload is `SET_TEMP`, then `SET_COOL_TEMP`
(`config/F008_CR0CN240319C13/gcode_macro.cfg:76-130`). `FILAMENT_RACK` is not called by the F008
config; seven other model configs run it at boot from `[delayed_gcode
STARTUP_READ_FILAMENT_RACK_RFID]`.

- `FILAMENT_RACK_MODIFY` reads the raw parameters, so `COLOR_VALUE=` stores `''`. `master-server`
  sends only `COLOR_VALUE` and `MATERIAL_TYPE`, so every app-side change stores `vender = '-1'`
  (S `cmd_filament_rack_modify/app_form`, `/empty_value`).
- The fan value is `output_pin fan0`'s `last_value * scale`, so `0.5` of `255` is remembered as
  `127.5` and restored as `VALUE=127.50` (S `cmd_save_fan/stores`, `cmd_restore_fan/restores`).
  Before `klippy:ready` both commands do nothing.

### Heating: `FILAMENT_RACK_SET_TEMP`

The temperature is the larger of the remaining material's and the current material's nozzle
temperature (lookup below). Then `M104 S<int>`, and the command polls every 0.5 s until the
nozzle's smoothed temperature is within `target - 10 .. target + 10` (inclusive) and the
extruder can extrude, then runs `G91`, `G0 E0.01 F60`, `G90` and `M400`. The wait has no
timeout: only a printer shutdown ends it early, and then the three moves are skipped (decode,
`quickly_wait_heating`; S `quickly_wait_heating/*`, `cmd_filament_rack_set_temp/*`).

### Purging: `FILAMENT_RACK_FLUSH`

1. `M106 P0 S50`.
2. Temperatures: the nozzle and maximum temperatures of the remaining material and of the current
   one, and the current material's speed (lookup below).
3. Length: `diff_material_type_min_flush_len` (370) when the two materials differ, else `extrude`
   (140). If both colours are set and none is `-1`, `none` or `unknown`, the box's
   `get_flush_len(old_rgb, new_rgb)` may raise it. Colours are `'0RRGGBB'` strings, read in pairs
   from index 1.
4. The box splits the length into segments (`cal_flush_list`). For each segment the box's
   `check_flush_temp_and_extrude(length, index, temp, max_temp or temp, [speed],
   max_temp_flush=True)` runs, then a fan blow (`SET_PIN PIN=fan0 VALUE=255`, `G4 P3000`, `M400`,
   fan0 back to its value), then the box's `nozzle_clean(circle=False)`, or `nozzle_clean()` after
   the last segment. A segment that returns `False` clears the box error and ends the command with
   `False`: no further segment, nothing saved.
5. The current material becomes the remaining material (`save`, below).

Evidence: decode, `cmd_filament_rack_flush`; S `cmd_filament_rack_flush/*`. Two materials are
"different" when neither type name contains the other, or when their nozzle temperatures differ
by more than 10 (S `is_different_type_material/*`).

### Material lookup

The material code is characters 1 to 5 of the stored type string (`'101001'` -> `'01001'`),
matched against `base.id` in `/mnt/UDISK/creality/userdata/box/material_database.json`. The first
matching entry gives `kvParam.nozzle_temperature` (or `base.maxTemp`), `base.meterialType`, and
`kvParam.filament_max_volumetric_speed / 2.4 * 60` as the speed. A type of `None`, `'None'` or
`'-1'`, a missing file, no match, or any read or parse error gives the fallback: `temp` (220),
`velocity` (360) or `None` for the type name. Each lookup reads the whole file (decode, three
getters; S `get_material_target_temp/*`, `get_material_target_speed/*`, `get_material_type/*`).

## RFID query (`FILAMENT_RACK`, the rack button)

The button (`not_pin`) logs `[filament rack] not_pin trigger, state: <state>` and, when pressed,
schedules the query on the reactor (S `_button_handler/*`).

1. Before the bus is enabled (`klippy:ready` or `auto_addr:start`, above) the first query waits in
   1 s steps; a second one while the first waits is dropped (S `send_data/gate_*`).
2. A beep thread starts: `/usr/bin/beep.sh 0.2`, or the `didi` pattern; silent when
   `system_config.json` has `user_info.sound_sw` equal to `0` (S `beep/*`).
3. The request through `serial_485`'s `cmd_send_data_with_response(b'\x11\x03\xff\x02', 0.5)`:
   addr `0x11`, len `3`, state `0xff`, func `0x02`, no data; up to 5 attempts of 0.5 s. On the
   wire: `F7 11 03 FF 02 64`. The CRC `64` is stock `msgblock_485_crc8` over `03 FF 02`
   (decode, RS485 request).
4. No reply: WARNING `[filament rack] do not get respond`.
5. A reply carries the RFID as 40 data bytes (a 46-byte frame). Each byte becomes one character.
   With exactly 40 characters whose `[12:17]` is a `base.id` in the material database, the rack
   stores `vender = rfid`, `material_type = rfid[11:17]`, `color_value = rfid[17:24]`; otherwise
   WARNING `[filament rack] rfid[<rfid>] is error`. The reply's state byte is not checked
   (S `send_data/reply_*`, `check_rfid_valid/*`).

## Files

| File | Use | Format |
|------|-----|--------|
| `/mnt/UDISK/creality/userdata/box/remain_material_data.json` | the remaining material: read at load, rewritten by `save` | `{..., "remain_material": {"color": c, "type": t}}`, written with `json.dump` defaults (ASCII) |
| `/mnt/UDISK/creality/userdata/box/material_database.json` | material lookup | `{"result": {"list": [{"base": {"id", "meterialType", "maxTemp"}, "kvParam": {"nozzle_temperature", "filament_max_volumetric_speed"}}]}}`, as the shipped `/etc/sysConfig/defData/material/*_material_database.json` |
| `/mnt/UDISK/creality/userdata/config/system_config.json` | beep switch | `{"user_info": {"sound_sw": n}}` |

- At load a missing state file is created with `{"remain_material": {"color": null, "type":
  null}}` when its directory exists; when the directory is missing the write logs `[Errno 2] No
  such file or directory: ...` at ERROR (S `RemainMaterial.init/file_missing`, `/dir_missing`). A
  file that does not parse is overwritten with the defaults; a parsed file of the wrong shape
  stops klippy (S `RemainMaterial.init/corrupt`, `/material_*`, `/top_*`).
- `save(color, type)` reads the file, replaces `remain_material`, logs `save: color: <c>, type:
  <t>`, rewrites the file in place and refreshes the velocity. Other top-level keys survive unless
  the file did not parse (S `RemainMaterial.save/*`).

## Status: `printer['filament_rack']`

| Key | Value |
|-----|-------|
| `vender`, `color_value`, `material_type` | the rack's current material; `'-1'` until `FILAMENT_RACK_MODIFY` or an RFID read |
| `remain_material_color`, `remain_material_type` | the remaining material from the state file or the last flush; `None` when unknown |
| `remain_material_velocity` | `None` until `klippy:ready`; then the extrusion speed from the material lookup |

`remain_material_velocity` is computed with the remaining material's type; when that is `None` the
lookup uses the current material instead, which gives `360` on a fresh unit (S
`FilamentRackWrapper.find_objs/rack_is_self`). It is refreshed at `klippy:ready` and by every
`save`, and never returns to `None`, so `gcode_macro.cfg:914`'s `remain_material_velocity * 0.8`
works once klippy is ready. The returned dict is a deep copy of the current material plus the three
`remain_*` keys (S `get_status/*`).

## The `remain_material` object other modules use

`printer.lookup_object('filament_rack').remain_material` is shared with `box_wrapper` (bound in
`BoxAction.find_objs`) and read by `motor_control_wrapper`. They use (decode, cross-module
contract; verified in their decompiles):

- `.type` and `.color` (box: 9 methods read `.type`, `get_flush_len` reads `.color`; mcw: 3
  methods read `.type`);
- `.save(...)` (box `material_change_flush`);
- the object's truth value (box `flush_material` tests `if remain_material:`), so it must not
  define `__bool__` or `__len__`;
- `velocity` through the status above.

A replacement module has to keep that object, with these names, as `remain_material`.

## Events, threads and timing

- Handles `klippy:ready` (lookups, velocity, and the bus enable unless `[motor_control] switch:
  1`) and `auto_addr:start` (the bus enable, when `switch: 1`). Sends none.
- The commands and the RFID query run on reactor greenlets: the query blocks in the 1 s gate steps
  and in `serial_485`'s reply wait, `SET_TEMP` in 0.5 s heating polls.
- The beep runs on its own OS thread per query and only reads `system_config.json`, runs the beep
  script and sleeps.

## Log lines

| Level | Text | When |
|-------|------|------|
| INFO | `[filament rack] not_pin: <pin>` | load, `not_pin` set |
| WARNING | `[filament rack] do not define not_pin` | load, `not_pin` unset |
| WARNING | `failed to obtain consumable type` | a material lookup with no type (also at `klippy:ready` on a fresh unit) |
| INFO / WARNING | `get material temp: <n>` / `get material target temp fail` | temperature lookup |
| INFO / WARNING | `get material extrusion speed: <n>` / `get material extrusion speed fail` | speed lookup |
| INFO / WARNING | `get next material type: <t>` / `get material base type fail` | type lookup |
| ERROR | `material database get nozzle temp: <err>`, `material database get extrusion speed: <err>` | database read errors (the second text also for the type lookup and the RFID check) |
| INFO | `[filament rack] not_pin trigger, state: <state>` | button |
| INFO | `[filament rack] data_send: 0x11 0x3 0xff 0x2` | RFID query |
| INFO / WARNING | `[filament rack] rfid: <rfid>` / `[filament rack] rfid[<rfid>] is error`, `[filament rack] do not get respond` | RFID reply |
| INFO / ERROR | `beep`, the script output / `system config get sound switch: <err>`, the exception | beep thread |
| INFO | `save: color: <c>, type: <t>` | `save` |
| INFO | `temp = <t>` | `FILAMENT_RACK_SET_TEMP` |
| INFO | `hys: remain_material.color: ...` | `FILAMENT_RACK_FLUSH` |
| WARNING / INFO | `color_value get failed` (and `material_type`, `vender`) / `vender: <v>, color_value: <c>, material_type: <t>` | `FILAMENT_RACK_MODIFY` |

Console (`respond_info`): `material_type: <code>` (RFID match), `max_volumetric_speed: <v>`,
`meterialType: <t>` (lookups), and `hys: flush_length: <n>, length_list: [...], temp: <t>,
max_temp: <m>` (flush). Evidence: S records of the scenarios cited above.

## Stock defects a caller can hit

From `notes/issues/filament_rack_wrapper.md`:

- `max_temp_flush_times` cannot be set, and `addr` does nothing.
- A state file of the wrong shape stops klippy at load.
- `FILAMENT_RACK_SET_TEMP` never times out.
- A `NaN` or `Infinity` speed in the material database makes the speed lookup raise.
- Material families (`PLA` and `PLA-CF`, `PET` and `PETG`) count as the same type unless their
  temperatures differ by more than 10.
- One malformed database entry hides every later entry from the lookup.

## Needs live confirmation

- What every command above physically does on the printer: `M104`, `M106 P0 S50`, the fan0
  `SET_PIN` lines, `G0 E0.01 F60`, and the box's `check_flush_temp_and_extrude`, `nozzle_clean`,
  `get_flush_len` and `cal_flush_list`.
- The rack device's answer to func `0x02` at `0x11` (the 40-byte RFID layout), and that it
  actuates nothing.
- Which program creates `/mnt/UDISK/creality/userdata/box/`, and when; so whether the load-time
  ERROR appears on a real first boot.
- How `master-server`'s `mv` of `remain_material_data.json` through `/tmp` interleaves with
  `save`'s in-place rewrite.
- The printer's locale for reading the JSON files, and their real contents.
- `/usr/bin/beep.sh`.
- What `motor_control_wrapper` passes with `auto_addr:start` (the handler takes no argument).
