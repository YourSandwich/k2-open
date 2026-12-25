# filament_rack_wrapper: surface

You need this page when you write a replacement for `filament_rack_wrapper`: its classes, options and commands, as the
compiled file shows them. What the module does is on [Spool holder](../docs/spool_holder.md).

Stock `1.1.7.0`, `extras/filament_rack_wrapper.cpython-39.so`. Claims marked *inference* are not established and must not be cited as stock behaviour.

## Artifacts

| File | Holds |
|------|-------|
| `filament_rack_wrapper.surface.txt` | classes, signatures, module constants, imports (`tests/harness/surface.py`) |
| `filament_rack_wrapper.init.txt` | `RemainMaterial` and `FilamentRackWrapper` built with the compiled defaults only: calls in order, attributes, both `get_status` (`tests/harness/init_probe.py`) |
| `filament_rack_wrapper.init.not_pin-set.txt` | same, `not_pin: !PA5` (named by branch, the value has `!`) |
| `filament_rack_wrapper.init.motor_control.switch-1.txt` | same, with a `[motor_control]` section holding `switch: 1` |
| this file | commands, gate tree, the double read of `max_temp_flush_times`, contract, entry map |

## Commands

Run from the repo root, bash:

```bash
GCC='GCC compiler not found. Skipping compilation.'
M=filament_rack_wrapper; D=tests/recorded
tests/harness/run.sh tests/harness/surface.py $M | grep -vxF "$GCC" > $D/$M.surface.txt
tests/harness/run.sh tests/harness/init_probe.py $M filament_rack | grep -vxF "$GCC" > $D/$M.init.txt
tests/harness/run.sh tests/harness/init_probe.py $M filament_rack 'not_pin=!PA5' | grep -vxF "$GCC" > $D/$M.init.not_pin-set.txt
tests/harness/run.sh tests/harness/init_probe.py $M filament_rack '[motor_control]switch=1' | grep -vxF "$GCC" > $D/$M.init.motor_control.switch-1.txt

OUT=~/k2-notes/surface; B=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/klippy/extras/$M.cpython-39.so; mkdir -p $OUT/ghidra
python3 tools/decompile/cython_tables.py $B > $OUT/rack.tables
/opt/ghidra/support/analyzeHeadless $OUT/ghidra rack -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonRefs.java $OUT/rack.tables $OUT/rack.refs -deleteProject
```

- Stderr was empty for every capture, and two consecutive runs of each were
  byte-identical. Ghidra logged no error.
- No override is required: stock constructs from the compiled defaults alone.
- Branch values come from the stock board config, the directory
  `/etc/init.d/klipper:108-110` selects (unconfirmed until live):
  - `not_pin: !PA5` is `config/F008_CR0CN240319C13/box.cfg:8`.
  - `switch: 1` is `motor_control.cfg:9`.
  - On that board both branches apply at once (see gate tree).

## `__init__` (evidence: `init.txt`)

`RemainMaterial(config)`:

- Checks `/mnt/UDISK/creality/userdata/box/remain_material_data.json` with
  `os.path.exists` and, when it is missing, writes the defaults instead of
  reading it. The harness has no `/mnt/UDISK/creality/userdata/box/`, so that
  write fails and logs `logging.ERROR: [Errno 2] No such file or directory:
  ...`; `color`, `type` and `velocity` stay `None` (D
  `RemainMaterial_init@000234b0` py 19, 31, 34; S
  `RemainMaterial.init/dir_missing`, `/file_missing` in
  `filament_rack_wrapper.drive.txt`).
- No collaborator call; attributes `path config color type velocity`.
- `get_status(self)` takes no `eventtime` and returns
  `remain_material_color`, `remain_material_type` and
  `remain_material_velocity` (all `None`).

`FilamentRackWrapper(config)`, in call order:

1. `config.get_printer()`, `printer.get_reactor()`, `lookup_object('gcode')`.
2. `config.get('not_pin', None)`, `getint('addr', default=17)`,
   `getint('extrude', default=140, minval=0, maxval=300)`,
   `getint('temp', default=220, minval=140, maxval=350)`,
   `getint('velocity', default=360, minval=0, maxval=900)`.
3. `getfloat('max_temp_flush_times', default=370, minval=300, maxval=1000)`,
   stored as `diff_material_type_min_flush_len`. Then
   `getint('max_temp_flush_times', default=3, minval=0, maxval=10)`, stored as
   `max_temp_flush_times`. The same key, read twice (next section).
4. `getfloatlist('didi', default=())` -> `beep_didi_param`,
   `getint('need_clean_length', default=70, minval=0, maxval=200)`.
5. `load_object(config, 'buttons')`.
6. `config.has_section('motor_control')`; only when it is present,
   `getsection('motor_control').getint('switch')` (gate tree).
7. `register_event_handler` `<event>` -> `enable_get_filament`, then
   `'klippy:ready'` -> `find_objs`.
8. 8 commands, none with `desc`: `FILAMENT_RACK` -> `cmd_filament_rack`,
   `FILAMENT_RACK_FLUSH` -> `cmd_filament_rack_flush`, `FILAMENT_RACK_SAVE_FAN`
   -> `cmd_save_fan`, `FILAMENT_RACK_RESTORE_FAN` -> `cmd_restore_fan`,
   `FILAMENT_RACK_SET_TEMP` -> `cmd_filament_rack_set_temp`,
   `FILAMENT_RACK_PRE_FLUSH` -> `cmd_filament_rack_pre_flush`,
   `FILAMENT_RACK_MODIFY` -> `cmd_filament_rack_modify`, `SET_COOL_TEMP` ->
   `cmd_set_cool_temp`.
9. `not_pin` unset: `logging.WARNING: [filament rack] do not define not_pin`.
   Set: `logging.INFO: [filament rack] not_pin: !PA5`, then
   `register_buttons(['!PA5'], self._button_handler)`.
10. `RemainMaterial(config)`, which logs the same `ERROR`.

No webhook: none is registered in any capture, and no function references
`register_endpoint` (Ghidra refs).

Attributes after `__init__`: `printer reactor gcode addr extrude temp velocity
diff_material_type_min_flush_len max_temp_flush_times beep_didi_param
need_clean_length material_database system_config _serial toolhead print_stats
output_pin_fan0 fan0_last_value can_get_filament_rack can_get_filament_rack_tmp
box filament_rack filament_rack_data remain_material`. `material_database` is
`/mnt/UDISK/creality/userdata/box/material_database.json` (the same file
`box_wrapper` uses); `system_config` is
`/mnt/UDISK/creality/userdata/config/system_config.json`.

## `get_status` (evidence: `init*.txt`)

`FilamentRackWrapper.get_status(self, eventtime)` right after `__init__`, no
collaborator call. Identical in all three captures:

| key | type | value |
|-----|------|-------|
| `vender` `color_value` `material_type` | `str` | `'-1'` (`filament_rack_data`) |
| `remain_material_color` `remain_material_type` `remain_material_velocity` | `NoneType` | `None` (`remain_material`) |

## Gate tree

Every read of the default capture was examined; single runs as stated.

- `not_pin` (`get`, default `None`): set (`init.not_pin-set.txt`) logs at `INFO`
  instead of `WARNING` and registers the button handler.
- `[motor_control]` section, with `switch` read from it:
  - absent (`init.txt`): `enable_get_filament` on `klippy:ready`.
  - present, `switch: 1` (`init.motor_control.switch-1.txt`): adds
    `getsection('motor_control').getint('switch') -> 1`, and
    `enable_get_filament` moves to `auto_addr:start`.
  - present, `switch: 0` (single run): reads `0`, stays on `klippy:ready`.
  - present without `switch` (single run, `[motor_control]retries=4`): stock
    stops with `key335 ... Option 'switch' in section 'motor_control' must be
    specified`, the required `getint`.
- `addr=18` (single run): only the value changes. `extrude`, `temp`,
  `velocity`, `need_clean_length` and `didi` are plain values in `__init__`.

## `max_temp_flush_times` is read twice with incompatible bounds

Evidence: `init.txt` (step 3 above), plus two single runs with the commands
above and an extra override. Error text word for word:

- `max_temp_flush_times=3` stops at the first read: `{"code":"key252",
  "msg":"Error on 'max_temp_flush_times': filament_rack must have minimum of
  300", ...}`.
- `max_temp_flush_times=370` passes the first read (`-> 370.0`), then stops at
  the second: `{"code":"key253", "msg":"Error on 'max_temp_flush_times':
  filament_rack must have maximumof 10", ...}`.

So no value can be set: both reads take their compiled defaults only when the
key is absent. *Inference*: the first read was meant to be
`diff_material_type_min_flush_len`, the name of the attribute it fills and the
key `box_wrapper` reads with the same `default=370, minval=300, maxval=1000`
(`box_wrapper.init.txt`). Recorded in `notes/issues/filament_rack_wrapper.md`.

## Cross-module contract

Objects it looks up (method slots intersected with the stock object names,
as in `motor_control_wrapper.surface.md`; *inference* except the traced
`gcode` and `buttons`):

| method | names |
|--------|-------|
| `__init__` | `gcode` (trace), `buttons` (`load_object`, trace); the strings `box filament_rack print_stats toolhead` are also attribute names here (all `None` after init) |
| `find_objs` (`klippy:ready`) | `box`, `output_pin fan0`, `print_stats`, `serial_485 ` + bus, `toolhead` |
| `RemainMaterial.get_velocity` | `filament_rack` |

Gcode it runs (strings in methods that reference `run_script_from_command`;
*inference*): `M104 S0` / `M104 S140` (`cmd_set_cool_temp`), `M400`
(`cmd_filament_rack_set_temp`, `blow`), `G4 P3000` (`blow`), `G0 E0.01 F60`
(`quickly_wait_heating`), `M106 P0 S50` (`cmd_filament_rack_flush`).

Events: it handles `auto_addr:start` (with `[motor_control] switch: 1`), which
`motor_control_wrapper.set_motor_pin` sends
(`motor_control_wrapper.surface.md`), and `klippy:ready`. It sends none (no
function references `send_event`).

Consumers:

| Consumer | Uses | Evidence |
|----------|------|----------|
| `extras/filament_rack.py:1-3` | `load_config` -> `FilamentRackWrapper(config)` | source |
| `F008_CR0CN240319C13/gcode_macro.cfg:80-95`, `:110`, `:130` | `FILAMENT_RACK_SAVE_FAN`, `_PRE_FLUSH`, `_SET_TEMP`, `_FLUSH`, `_RESTORE_FAN`, `SET_COOL_TEMP` | source |
| `F008_CR0CN240319C13/gcode_macro.cfg:914` | status: `printer['filament_rack'].remain_material_velocity * 0.8` | source |
| `box_wrapper` | `BoxAction.find_objs` looks up `filament_rack` | its `surface.md` |
| `motor_control_wrapper` | looks up `filament_rack` in `cmd_MOTOR_EXTRUDER_RETRY_PROCESS`, `extruder_motor_err_state_query`, `_button_handler_e` | its `surface.md` |
| `/usr/bin/master-server` | `FILAMENT_RACK_MODIFY` (6 strings), `filament_rack : %s`; moves the data file: `mv %s /tmp/remain_material_data.temp`, `mv /tmp/remain_material_data.temp %s`, `remain_material_data.json` | string hits |
| `display-server`, `app-server`, `web-server`, `audio-server`, `burn-server`, `upgrade-server`, `wifi-server`, `Monitor` | the file name `remain_material_data` only | string hits; *inference*: a shared list of synced file names, not a status consumer |

- `motor_control_wrapper`'s string hit `motor_control` in this blob (its
  `surface.md`, consumers) is the `[motor_control]` config read above, not an
  object lookup.
- Sweep: `command grep -rla` over the rootfs for `filament_rack`,
  `FILAMENT_RACK*`, `SET_COOL_TEMP`, `remain_material_*` and
  `remain_material_data`.

## Cross-blob names

Same method as `motor_control_wrapper.surface.md`:

| pair | distinctive shared names |
|------|--------------------------|
| rack x box | 43 names, listed in `box_wrapper.surface.md` |
| rack x mcw | `filament_rack remain_material` |
| rack x s485, prtouch, mymovie | none |

`remain_material` is an attribute of this module's wrapper (`init.txt`). It is
also `None`-initialised on `box_wrapper`'s `BoxAction` (`box_wrapper.init.txt`).
*Inference*: `box` and `motor_control` read the rack's `remain_material`; the
access sites are in the decode.

## Method entry points (Ghidra, image base 0)

Same derivation as `motor_control_wrapper.surface.md`. The four Cython
generator-runtime entries are left out. All 27 surface methods are in the map.

| Method | pw | impl |
|--------|----|------|
| `RemainMaterial.__init__` | `0x255ac` | `0x25018` |
| `RemainMaterial.init` | `0x25010` | `0x234b0` |
| `RemainMaterial.save` | `0x232a0` | `0x21c68` |
| `RemainMaterial.get_velocity` | `0x21c60` | |
| `RemainMaterial.get_status` | `0xb088` | |
| `FilamentRackWrapper.__init__` | `0x21760` | `0x1cff4` |
| `FilamentRackWrapper.find_objs` | `0x1cfec` | |
| `FilamentRackWrapper._button_handler` | `0xdca0` | `0xd924` |
| `FilamentRackWrapper.enable_get_filament` | `0xaf34` | `0xaea4` |
| `FilamentRackWrapper.check_rfid_valid` | `0x1c6fc` | `0x1af00` |
| `FilamentRackWrapper.send_data` | `0x27458` | `0x25cfc` |
| `FilamentRackWrapper.beep` | `0x1aef8` | |
| `FilamentRackWrapper.cmd_filament_rack` | `0x18868` | `0x18734` |
| `FilamentRackWrapper.cmd_set_cool_temp` | `0x1858c` | `0x17a34` |
| `FilamentRackWrapper.get_status` | `0x17890` | `0x174c0` |
| `FilamentRackWrapper.get_material_target_temp` | `0x172a8` | `0x14bec` |
| `FilamentRackWrapper.get_material_target_speed` | `0x14a38` | `0x12640` |
| `FilamentRackWrapper.get_material_type` | `0x1248c` | `0x101f0` |
| `FilamentRackWrapper.is_different_type_material` | `0x101e8` | |
| `FilamentRackWrapper.quickly_wait_heating` | `0x28520` | `0x275fc` |
| `FilamentRackWrapper.cmd_filament_rack_set_temp` | `0xf964` | `0xf280` |
| `FilamentRackWrapper.cmd_filament_rack_pre_flush` | `0xb960` | |
| `FilamentRackWrapper.blow` | `0xd478` | |
| `FilamentRackWrapper.cmd_save_fan` | `0xcd0c` | `0xca34` |
| `FilamentRackWrapper.cmd_restore_fan` | `0xc88c` | `0xc5e8` |
| `FilamentRackWrapper.cmd_filament_rack_flush` | `0x2ce60` | `0x286d0` |
| `FilamentRackWrapper.cmd_filament_rack_modify` | `0xf0d4` | `0xdfb4` |
| `FilamentRackWrapper.send_data.genexpr` (py 170) | | `0xbbc8` constructor, `0xd638` body |
| `FilamentRackWrapper.send_data.genexpr` (py 163) | | `0xbcb0` constructor, `0xd480` body |

## What the surface does not show

- `remain_material_data.json` and `system_config.json`: format, reads and
  writes, and `master-server`'s `mv` of the former (needs a live file).
- Who reads `remain_material` across the blobs.
- The RS485 frames `send_data` builds through `serial_485`. The address byte is
  the literal `0x11`; the `addr` option is read and stored but never used (D
  `n_addr` only in `__init__` and `module_exec`; S
  `FilamentRackWrapper.send_data/reply_valid`,
  `FilamentRackWrapper.__init__/addr_18`).
- Motion: `cmd_filament_rack_flush`, `quickly_wait_heating`
  (`G0 E0.01 F60`) and the pre-flush move the extruder. Wall rule.
