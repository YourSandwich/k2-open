# box_wrapper: behaviour

You need this page when you check or change the source of `box_wrapper` and look for a method: it leads to five pages. What
the module does is on [CFS](../docs/cfs/README.md).

Stock `1.1.7.0`, `extras/box_wrapper.cpython-39.so` (Cython 0.29.21); the 1.1.8.0 changes are in "1.1.8.0 delta". Inputs from the surface:
`box_wrapper.surface.{txt,md}`, `box_wrapper.init*.txt`. Claims marked *inference* are not established and must not be cited as stock behaviour.

This file is the index and holds what cuts across the module: evidence and commands, the tools, the motion-emission table, the state-file
formats, the cross-module contracts, confidence, open points and the `py_line` data. Each group's per-method decode is in its own file:

| Group | Entries | Decode | Scenarios | Stock record |
|-------|---------|--------|-----------|--------------|
| G1 parsing and pure helpers | module level, `error`, `ParseData`, `DryRunInfo`, `BoxAction` `convert_scv`/`convert_tcv`/`material_volume_to_length`/`get_slot_mask` | `box_wrapper.decode.g1.md` | `tests/klipper/box_wrapper_scenarios_g1.py` | `box_wrapper.drive.g1.txt` |
| G2 config, state and files | `BoxCfg`, `BoxState`, `BoxSave`, `CutSensor`, the state files, the material-database readers | `box_wrapper.decode.g2.md` | `tests/klipper/box_wrapper_scenarios_g2.py` | `box_wrapper.drive.g2.txt` |
| G3 transport | `send_data`, `motor_send_data`, `process_msg`, the `communication_*` methods, heartbeat | `box_wrapper.decode.g3.md` | `tests/klipper/box_wrapper_scenarios_g3.py` | `box_wrapper.drive.g3.txt` |
| G4 CFS flows | the `BoxAction` extrude, retrude, cut, flush, refill and power-loss flows | `box_wrapper.decode.g4.md` | `tests/klipper/box_wrapper_scenarios_g4.py` | `box_wrapper.drive.g4.txt` |
| G5 gcode layer | `MultiColorMeterialBoxWrapper`, `BoxError` (120 methods and 2 closures) | `box_wrapper.decode.g5.md` | `tests/klipper/box_wrapper_scenarios_g5.py` | `box_wrapper.drive.g5.txt` |

Scenario names are unique across the groups. `tests/klipper/box_wrapper_common.py` holds the shared bases: every scenario that
needs a `BoxAction` builds the real `MultiColorMeterialBoxWrapper` with the stock board's required config values (surface,
Commands) and calls through it (`box_action.<method>`), so each method runs with its real collaborators inside the module.

## Evidence and commands

Run from the repo root, bash:

```bash
OUT=~/k2-notes/box
B=~/k2-firmware/1.1.7.0/rootfs/usr/share/klipper/klippy/extras/box_wrapper.cpython-39.so
GCC='GCC compiler not found. Skipping compilation.'
mkdir -p $OUT/final_c
python3 tools/decompile/cython_tables.py $B > $OUT/box.tables
GHIDRA_HEADLESS_MAXMEM=8G /opt/ghidra/support/analyzeHeadless $OUT ghidra -import $B -overwrite \
  -loader ElfLoader -loader-imagebase 0 -scriptPath tools/decompile \
  -postScript CythonDecompile.java $OUT/box.tables $OUT/final_c extras.box_wrapper 3600 -deleteProject
for g in g1 g2 g3 g4 g5; do
  tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_$g.py \
    2>$OUT/drive.$g.cpu | grep -vxF "$GCC" > tests/recorded/box_wrapper.drive.$g.txt
done
```

- **D** (static): `$OUT/final_c/<Class>.<method>.c`, one file per method, every function headed
  by its entry address and the Python lines its error branches report. Citations read
  `D <function>@<entry> py N`. The full output stays outside the repo.
- **S** (runtime, wins over D): the stock records `box_wrapper.drive.<group>.txt`. Citations
  read `S <scenario name>`.
- **V**: the stock code objects' `co_firstlineno`, `co_argcount` and `co_varnames` for all 290
  methods (`$OUT/codeinfo.txt`, a one-off probe through `tests/harness/run.sh`).
- Leads, never evidence: notes and traces of an older firmware.

## The tools (proof of method)

- `tools/decompile/CythonDecompile.java` with a retry of 3600 s: the default 120 s run leaves
  `module_exec` and `BoxAction.process_msg` timed out, `BoxAction.send_data` at its limit (timed
  out in two of three runs) and `FUN_0000e6c4` over the 50 MB response limit, so the module's
  int, float and builtin constants go unlabelled. With the retry (1024 MB limit, an 8 GB headless
  heap) all four decompile: 304 files, none `DECOMPILE FAILED`, 109 constant labels in
  `_module.c`. Retry times on this host, from `final_a`'s log timestamps and file times:
  `module_exec` at most 863 s in the constants pass and at most 1054 s, with the other module
  functions, when `_module.c` is written; `process_msg` 682 s; `send_data` 163 s; `FUN_0000e6c4`
  at most 75 s. By log timestamps, runs take 3837 s (`final_a`), 3657 s (`final_b`) and 3255 s
  (`final_c`, JVM peak 6385 MB). `final_a` and `final_b` are byte-identical; `final_c`, after the `Contains` fix,
  differs from them only in its 52 `Contains` calls, each gaining its operator (21 `in`,
  31 `not in`).
- Helpers: the 24 Cython runtime helpers box calls most are named by the tool's rules
  (`notes/cython_build.md`, "Cython runtime helpers in the decompile"); each run's
  `_helpers.txt` lists the 62 it names.
- `tests/harness/drive.py` gained a `files` key (state files seeded in the throwaway overlay before
  construction, their changes recorded), because Cython caches builtins at module init
  (`builtin_open`, `builtin_hex`, `builtin_range`, ... in `_module.c`'s legend), so a file
  read cannot be stubbed through module globals.

## Stock build

As `notes/cython_build.md` (the facts shared by every blob): `_cython_0_29_21`;
`language_level=2`, shown here by the module's import helper (`D _module.c FUN_000395e4`:
`PyImport_ImportModuleLevelObject(.., 1)` first, level 0 on `ImportError`) and by its 728
unprefixed literals that are `str` (the literal table there; the 92 `unicode` ones are, by
*inference*, `u''` or non-ASCII literals); the cached builtins `range chr zip open TypeError
ValueError hex enumerate`.

## Motion emission

Every path that commands motion or changes a motor's state, with its exact trigger. Every row
needs live confirmation (wall rule); the toolhead, G-code and RS485 objects are stubs in S, so
nothing moved.

| Where | Trigger | Emits | Evidence |
|-------|---------|-------|----------|
| `error.__init__` 142-146 | a box `error` constructed, raised or not (most call sites build and drop it; not a suppressed repeat, not `key843`/`853`/`858`-`862`) while `box_save.move_z` is set | `G91`, `G0 Z-<move_z %.2f> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`; then `move_z = 0.0` | g1, S `error.__init__/move_z` |
| `error.__init__` 150, 154, 158 | the same, with `box_save.max_velocity`, `max_accel`, `speed_factor` set | `G0 F<v %.2f>`, `M204 S<a %d>`, `M220 S<f %s>`; each then `None` | g1, S `/limits` |
| `error.__init__` 161-162 | the same, `stats == 'paused'` | `M104 S140`, `BOX_MOVE_TO_SAFE_POS` | g1, S `/paused` |
| `error.__init__` 165-166 | the same, `stats == 'printing'` | `PAUSE` if `pause_resume.pause_start == False`, then `M400` | g1, S `/printing` |
| `BoxAction.timeout_process` 1644 | a transport timeout (`send_data`, G3) while box `<addr>`'s `state` is `'connect'` and `Tn_data['enable'] == 1` (the default) | builds `error(key831)`, not early-returned: the `error.__init__` rows above | g3, S `BoxAction.timeout_process/connected_printing_saved` |
| `BoxAction.process_msg` 1443 | a GET_RFID reply to a request with a non-zero slot mask | queues `check_preloading_scrap_slot(addr, slots)` (`reactor.register_callback`), which builds `error(key890)`, not early-returned | g3, S `BoxAction.process_msg/GET_RFID_valid`; the callback's body G4 |
| `BoxAction.send_data` 2035 | every call (callers: the `communication_*` commands, G4, G5) | the RS485 request `[addr, LEN, state, cmd, data..]` (state `FF`); a feed-motor frame when `cmd` is a motor command (motion rows of the `communication_*` commands). The same frame is sent again after a reply with state `CRC_ERR`/`LENGTH_ERR` (7 sends in all, 3 when `timeout >= 3600`) and, inside the serial layer, after each missing reply (up to 5 attempts, `serial_485_wrapper.decode.md` `get_response`); whether the box acted on a frame it then rejected or answered too late is firmware behaviour | g3, S `BoxAction.send_data/crc_exhausted`, `/crc_exhausted_timeout_3600` |
| `BoxAction.send_data` 2056, 2068 | a reply with state `PARAMS_ERR` (1) or `STATE_ERR` (3, not EXTRUDE_PROCESS with `report_err`) to any request, the heartbeat's GET_BOX_STATE included | builds key834 / key840, not early-returned: with `move_z` set `G91`, `G0 Z-<move_z> F600`, `G90`, `BOX_MOVE_TO_SAFE_POS`, `M400`; while printing `PAUSE`, `M400` (the `error.__init__` rows) | g3, S `BoxAction.send_data/params_err_heartbeat_printing`, `/state_err_box_state` |
| `BoxAction.send_data` 2074-2191 | the other error states, each with its gate (decode.g3.md): EXTRUDE_ERR1/4/5/7, RETRUDE_ERR2/3/6/7 not for GET_BOX_STATE; RETRUDE_ERR4/5 with `last_cmd`, FILAMENT_ERR, SPEED_ERR, ENWIND_ERR, MOTOR_LOAD_ERR for any request | builds key835/838/839/844/846/847/849/850/857/865: the `error.__init__` rows | g3, S `BoxAction.send_data/*` |
| `BoxAction.send_data` 2148 | a FILAMENT_ERR reply with `Tn_action_flag` clear, `last_cmd` set and `box_filament_err is False` | queues `filament_err_tighten_up_event` (G4) | g3, S `/filament_err_printing_refill` |
| `BoxAction.send_data` 2163 | a FILAMENT_ERR reply to any request (the heartbeat's included) with `Tn_action_flag` clear, `last_cmd` set, and not (`auto_refill` with the print printing or paused) | `gcode.run_script('BOX_EXTRUSION_ALL_MATERIALS')` (G5 handler); inside a G-code command or the heartbeat's auto-dry it waits on the G-code mutex its own greenlet holds: G-code hangs | g3, S `/filament_err_standby`, `/filament_err_heartbeat`; the hang from stock `gcode.py:422-425`, `688-689`, `reactor.py:80-91` |
| `MultiColorMeterialBoxWrapper.get_connect_state` 5039, 5059-5063 | called by `heart_process` 5583 on every pass, outside its `with gcode_mutex`, for a box newly online in `addr_manager_table_mb` | IDLE frame, `SET_PRE_LOADING` open or close; on a new uuid with power-on preload set and the extruder sensor empty, `gcode.run_script('BOX_FIRST_POWER_ON_PRELOAD ADDRS=<mask>')` from the heartbeat greenlet: it waits for the G-code mutex (no hang there), holding up the heartbeat until G-code is idle, then runs the pre-load command, whose handler drives the pre-loading motors | D `MultiColorMeterialBoxWrapper.get_connect_state` py 5063 (`run_script`, `k_BOX_FIRST_POWER_ON_PRELOAD_ADDRS__d`); g5, S `MultiColorMeterialBoxWrapper.get_connect_state/box_1_preload_poweron` |
| `BoxAction.communication_extrude_process` 2264 | every call with valid keys (callers G4, G5) | EXTRUDE_PROCESS `0x10` for the slot: `[a] 05 FF 10 [slot] [trig]` (`version` 0) or `[a] 06 FF 10 [slot] [stage] [extrude]` (1) | g3, S `BoxAction.communication_extrude_process/v0`, `/v1`, `/wire` |
| `BoxAction.communication_retrude_process` 2273 | every call with valid keys | RETRUDE_PROCESS `0x11` for the slot (`'0'` gives `00`) | g3, S `/slot_0` |
| `BoxAction.communication_ctrl_connection_motor_action` 2280 | `act` `STOP`, `EXTRUDE`, `RETRUDE` | `0x07` with `00`/`01`/`02`: the connection motor | g3, S `/STOP`, `/EXTRUDE`, `/RETRUDE` |
| `BoxAction.communication_set_pre_loading` 2339, 2342 | not printing or paused, or `force` anything but the `False` object; 2342 also needs `action` other than 0/1 and no filament detected | SET_PRE_LOADING `0x0D` `[mask] [action]`, timeout 2 s or `popcount(mask) * 300` s | g3, S `/standby_action_0`, `/printing_force_0`, `/action_2_two_slots` |
| `BoxAction.communication_tighten_up_enable` 2355 | `ENABLE` or `DISABLE` | TIGHTEN_UP_ENABLE `0x0F` with `00` (`ENABLE`) or `01` (`DISABLE`) | g3, S `/enable`, `/disable` |
| `BoxAction.communication_extrude2_process` 2363 | every call with valid keys | EXTRUDE_PROCESS_MODEL2 `0x13` `[slot] [trig]` | g3, S `/plain` |
| `BoxAction.z_move` 2200-2203 | the toolhead below Z 50 (caller `move_to_cut`) | `move_z = 50 - z`, `G91`, `G0 Z<move_z %.2f> F600`, `G90`: Z rises to 50; no homing test, and `move_to_cut`'s `G28 X Y` homes only X and Y (stock `homing.py:379-384`; the K2 Plus board's `[homing_override]`, `F008_CR0CN240319C13/sensorless.cfg:138-212`, homes Z only for `G28` without X and Y or with Z) | g4, S `BoxAction.z_move/z_10`, `/g0_raises` |
| `BoxAction.z_down` 2514-2536 | every call (callers `Tn_action`, `CR_BOX_PRE_OPT_EXTRA`, G5); Z homed for everything after 2514 | `M204 S1000`; two extruder retracts through `check_and_extrude(-1, 180)`, `(-2, 360)` when the heater can extrude; when `position_max - z > 0.5`: `G91`, `SET_GCODE_VARIABLE MACRO=PRINTER_PARAM VARIABLE=z_safe_pause VALUE=0.5`, `G0 Z0.5 F600`, `G90`, `move_z = 0.5`; `M204 S<saved>`, `M400`. Z not homed: `M204 S1000` stays | g4, S `BoxAction.z_down/plain`, `/z_not_homed` |
| `BoxAction.z_restore` 2503-2510 | every call (callers `Tn_action`, `CR_BOX_END_OPT_EXTRA`, `flush_err_retry_process`, G5) | `M204 S1000`; with `move_z` set: `G91`, `SET_GCODE_VARIABLE .. z_safe_pause VALUE=0`, `G0 Z-<move_z %.2f> F600`, `G90`, `move_z = 0.0`; `M204 S<saved>`; no homing test | g4, S `BoxAction.z_restore/after_down`, `/after_move` |
| `BoxAction.box_retrude_material` 3358-3539 | unloading (callers G5); arm by `box_save.last_cmd` and the extruder filament sensor | heat to `Tn_extrude_temp`; IDLE and RETRUDE_PROCESS frames (BUFFER, then MATERIAL); three extruder retracts `Tn_Extrude(Tn_retrude, ..)` with a BUFFER retrude after each; `G91`, `G0 E-10 F60`, `G90`; `make_material_loose()` after a failed MATERIAL retrude; key848, key851, key852, key863 (not early-returned). With the slot unknown and filament stuck, the first BUFFER retrude takes the box's highest connection bit, which can be a slot without material | g4, S `BoxAction.box_retrude_material/*` |
| `BoxAction.box_retrude_material_filament_err_part` 3318-3322 | the last slot's material bit clear | SET_BOX_MODE PRINT, `filament_useup` 1, `extrusion_all_materials()`, `filament_useup` 0 | g4, S `/slot_empty` |
| `BoxAction.box_extrude_material` 3683-3745 | loading `tnn` (callers G5) | IDLE; TIGHTEN_UP DISABLE to connected boxes when not printing; `go_to_extrude_pos()` below `safe_pos_y`; re-heats; EXTRUDE_PROCESS stage 0; the part with the heartbeat off; PRINT; on a first load with `multicolor_method` 1: `M106 P0 S50`, `M400`, a 90 mm extrusion, `nozzle_clean(circle=False)`; TIGHTEN_UP ENABLE; key839 when the slot is empty | g4, S `BoxAction.box_extrude_material/*` |
| `BoxAction.material_auto_refill` 1749-1755 | queued by `check_material_refill` 1776, run from the runout G-code (`BOX_CHECK_MATERIAL_REFILL`, the board's `[filament_switch_sensor filament_sensor]` with `pause_on_runout`), after a FILAMENT_ERR with auto-refill; a slot of the same material and colour reports loaded | `BOX_MODIFY_TN <vtnn>=<next>`; `run_script_from_command('<vtnn>')`: a full tool change from a reactor callback, outside the runout handler's `try` and the G-code mutex; key839 when no such slot is loaded | g4, S `BoxAction.material_auto_refill/next_later_slot`, `/wrap_to_first` |
| `BoxAction.check_material_refill` 1770-1778 | `BOX_CHECK_MATERIAL_REFILL` | IDLE to the error's box with a recorded `filament_err`; `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0`; queues `material_auto_refill` | g4, S `BoxAction.check_material_refill/*` |
| `BoxAction.extrusion_all_materials` 1796-1824 | callers `is_use_ending_material_flush`, `box_retrude_material_filament_err_part`, G5 | heat when paused or cold; per pass `go_to_extrude_pos()`, an 80 mm extrusion, `M400`, `blow()`, `nozzle_clean(circle=False)`; until one pass after the extruder sensor clears, at most 38 passes (3040 mm), all 38 with no sensor object; `set_cool_temp()`; IDLE | g4, S `BoxAction.extrusion_all_materials/*` |
| `BoxAction.is_use_ending_material_flush` 3882-3888 | callers G5 (`Tn_action`, `box_end`, `CR_BOX_PRE_OPT`) | `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=0`, `M400`, `extrusion_all_materials()`; after a failed extrusion `recode_err` turns the sensor on again | g4, S `BoxAction.is_use_ending_material_flush/*` |
| `BoxAction.Tn_Extrude` 3052-3145 | every call (callers `material_flush`, `box_retrude_material`, G5) | `quickly_wait_heating(temp)`; `G91`, never a `G90` of its own; one extrusion (`check_and_extrude`), or per flush segment `check_flush_temp_and_extrude`, a wheel GET, `blow()` and a wipe, or per percent entry an extrusion, `blow()`, `nozzle_clean()`, `go_to_extrude_pos()`; key845 when the wheel moved less than `diff_length`. Returns with `G91` in force after a failed first wheel GET, an empty `percent`, `extrude_err` at entry, or an exception | g4, S `BoxAction.Tn_Extrude/*`, `/single_extrude_err_real_check` |
| `BoxAction.extrude_process_auto_retry_process` 3246-3294 | the part's retries | IDLE, RETRUDE MATERIAL, EXTRUDE stage 0 frames; `make_material_loose()`; the gear retry: `move_to_cut()`, `go_to_extrude_pos()`, `box_retrude_material()` with their results ignored, then stage 0 and the part again | g4, S `BoxAction.extrude_process_auto_retry_process/gear_cut_and_retrude_false` |
| `BoxAction.box_extrude_material_stage8` 3565-3587 | the part, after a stage-7 result that is not `False` | up to `extrude_material_times` (6) pushes of `G91`, `G0 E9.00 F180.00`, `G90` with a stage-7 frame (`extrude=3`) each; after EXTRUDE_ERR9 up to five `G91`, `G0 E6 F180`, `G90`, `M400` | g4, S `BoxAction.box_extrude_material_stage8/*` |
| `BoxAction.box_extrude_material_part` 3601-3668 | the load (`box_extrude_material` with the sensor gate set) | EXTRUDE_PROCESS stage 4, then a stage-5 frame every other second for up to 90 s; the stage-7 extrusions the sensor event sends meanwhile; stage 8; the retries; keys 836, 837, 844, 864 | g4, S `BoxAction.box_extrude_material_part/*` |
| `BoxAction.filament_err_tighten_up_event` 3928-3943 | queued by `send_data` on FILAMENT_ERR; the slot's connection bit clears and E then advances 120 mm | IDLE, TIGHTEN_UP ENABLE; while printing, TIGHTEN_UP DISABLE once new material shows with a vender | g4, S `/released_printing`, `/released_printing_loaded` |
| `BoxAction.break_box_extruder_retrude` 4011-4016 | callers G5 | IDLE, RETRUDE_PROCESS BUFFER, then `check_and_extrude(length, 300, wait=False)` | g4, S `/ok` |
| `BoxAction.move_to_cut` 2545-2547 (`G28` site 1 of 4) | `'x' not in toolhead.get_status(..)['homed_axes']`, tested before the filament test; Y and Z are not tested, no `try` | `G28 X Y`, `BED_MESH_CLEAR` (the board's `[homing_override]`: Y, X, `stepper_y` -3 mm, never Z) | g4, S `BoxAction.move_to_cut/x_unhomed_no_filament`, `/y_unhomed_no_filament` |
| `BoxAction.go_to_extrude_pos` 2711-2713 (`G28` site 2 of 4) | the same `'x'`-only test | `G28 X Y`, `BED_MESH_CLEAR` | g4, S `BoxAction.go_to_extrude_pos/x_unhomed`, `/y_unhomed` |
| `BoxAction.cut_hall_find_zero` 2689-2690 (`G28` site 3 of 4) | the same `'x'`-only test | `G28 X Y` (no `BED_MESH_CLEAR`) | g4, S `BoxAction.cut_hall_find_zero/x_unhomed_released_at_once`, `/y_unhomed_released_after_3` |
| `BoxAction.break_move_to_cut` 3952-3954 (`G28` site 4 of 4) | `M400`, then the same `'x'`-only test | `G28 X Y`, `BED_MESH_CLEAR` | g4, S `BoxAction.break_move_to_cut/x_unhomed_no_filament`, `/y_unhomed_no_filament` |
| `BoxAction.move_to_cut` 2552-2650 | filament at the extruder sensor | `z_move()` when `has_extrude_pos != 1`; travel to the pre-cut position; `SET_VELOCITY_LIMIT ACCEL=5000 ACCEL_TO_DECEL=25000`; `SET_LIMITS`; three cut strokes to `cut_pos_x` (with the cutter sensor: up to three strokes at 30 % speed and `ACCEL=3000`, then `RESTORE_LIMITS`, a 7 mm push and pull); without the sensor `G91`, `G0 E-2 F600`, `G90`; the saved velocity limit restored only on the success paths; key856, key841 | g4, S `BoxAction.move_to_cut/*` |
| `BoxAction.break_move_to_cut` 3957-4006 | filament at the extruder sensor | three `G0 X<cut_pos_x>`, `G0 X<cut_pos_x + cut_push_rod>` strokes with no `G90` and no feed rate; extruder moves; key856, key841 | g4, S `BoxAction.break_move_to_cut/*` |
| `BoxAction.cut_hall_find_zero` 2691-2705 | every call | `G1 Y20 F6000`, `G1 X-3 F6000`, then up to 50 steps `G91`, `G1 x-0.1 F600`, `G90`, `M400` while the cutter reads detected (X to -8 at most, past `cut_pos_x` -6.5) | g4, S `/never_released` |
| `BoxAction.cut_hall_find_test` 2656-2685 | every call (no homing test) | `SET_VELOCITY_LIMIT ACCEL=500 ACCEL_TO_DECEL=300`; with the cutter sensor: to the cut position, the pre-cut position and `X100`; the saved limit restored | g4, S `/present` |
| `BoxAction.go_to_extrude_pos` 2714-2731 | every call | `SET_LIMITS` (left in force); `G90`; Y to `safe_pos_y` and X 139 when Y <= 345; X to `clean_left_pos_x`, Y to 378, X to `extrude_pos_x` | g4, S `/homed_y_*` |
| `BoxAction.nozzle_clean` 3150-3182 | every call (no homing test) | with `circle`: `SET_LIMITS`; `G90`; `ACCEL=5000`; the wipe moves, with `circle` two `G2`/`G3` arcs offset by `monotonic() % 3`; three wipes; the limit restored; with `circle`: `RESTORE_LIMITS` | g4, S `BoxAction.nozzle_clean/*` |
| `BoxAction.extrude_process_stage7` 1241-1244 | every filament-present edge of `[filament_switch_sensor filament_sensor]` (`nozzle_mcu:PA11`; stock `filament_switch_sensor.py:118-121`, a reactor callback from `buttons.py`) while `filament_sensor_enable` is set: during `box_extrude_material`'s part, and after a part that raised | `G91`, `G0 E5 F60`, `G90` (a 5 mm extrusion from background context; with a cold heater the board's extruder warns, `PAUSE`s while printing and runs the move) and EXTRUDE_PROCESS stage 6 | g4, S `BoxAction.extrude_process_stage7/armed`, `/armed_g0_raises` |
| `BoxAction.check_preloading_scrap_slot` 1383 | 8 s after a GET_RFID reply to a request with a slot mask (G3 1443, a reactor callback), when the box's `slot_rfid_scrap` bits overlap the requested slots | builds key890, never suppressed as a repeat: the `error.__init__` rows, `PAUSE` while printing | g4, S `BoxAction.check_preloading_scrap_slot/via_callback`, `/scrap_hit_printing_lifted` |
| `BoxAction.check_speed_and_extrude` 1315-1318 | `box_state.extrude_err` clear (caller `check_flush_temp_and_extrude`) | one script `G91`, `G0 F<velocity>`, `M400`, `G0 E<extrude %.2f>`, `G90`; `M400` with `wait` | g4, S `BoxAction.check_speed_and_extrude/ok` |
| `BoxAction.check_and_extrude` 1326-1330 | `box_state.extrude_err` clear (callers G4, G5) | `G91`, `G0 E<extrude %.2f> F<velocity %.2f>`, `G90`; `M400` with `wait`; a bad argument raises after `G91` | g4, S `BoxAction.check_and_extrude/ok`, `/extrude_none` |
| `BoxAction.check_flush_temp_and_extrude` 1340-1359 | every call (caller `Tn_Extrude`) | with `max_temp_flush`: at index 0 `quickly_wait_heating(max_temp - 5)` and `M104 S<max_temp>`, at index `max_temp_flush_times` `M104 S<temp>`, then 20 % of the length at `velocity[0]` and 80 % at `velocity[0]` times the factor; otherwise one `check_and_extrude` | g4, S `BoxAction.check_flush_temp_and_extrude/*` |
| `BoxAction.blow` 2735-2738 | every call | `SET_PIN PIN=fan0 VALUE=255`, `G4 P5000`, `M400`, `SET_PIN PIN=fan0 VALUE=<saved>` | g4, S `BoxAction.blow/plain` |
| `BoxAction.quickly_wait_heating` 2761-2772 | every call (callers G4, G5) | `M104 S<set_temp %.2f>`; a 0.5 s pause per pass, with no bound, until the heater is within 10 °C of the target and `can_extrude` (a target below 160 °C never gets there; only shutdown ends it); then `G91`, `G0 E0.01 F60`, `G90` | g4, S `BoxAction.quickly_wait_heating/heating`, `/below_min_extrude_temp` |
| `BoxAction.move_to_safe_pos` 3188-3193 | `'xy'` in `homed_axes` | `G90`, `G0 Y<safe_pos_y>`, `G0 X<safe_pos_x>` at `clean_velocity`; `M400`, `RESTORE_LIMITS`, `M400` | g4, S `BoxAction.move_to_safe_pos/homed` |
| `BoxAction.cut_material` 3222-3229 | every call (callers G5) | fan off; `M104 S<target>`; `go_to_extrude_pos()` when `can_extrude is False`; `quickly_wait_heating`; `M400`; `move_to_cut()` | g4, S `BoxAction.cut_material/hot`, `/cold` |
| `BoxAction.material_flush` 3759-3770 | every call (callers G5) | `Tn_Extrude(..)`; unless it returned `False`, `move_to_safe_pos()` and the fan restored | g4, S `BoxAction.material_flush/*` |
| `BoxAction.make_material_loose` 3302-3307 | callers `box_retrude_material` 3530 and `extrude_process_auto_retry_process`; no homing test | `BOX_NOZZLE_CLEAN` (`nozzle_clean`, which sends `G90`); `G0 X<position_max - 10> Y<safe_pos_y - 10>`, then Y halved, then back, at `clean_velocity`; `BOX_GO_TO_EXTRUDE_POS`, whose `G28 X Y` guard comes after those moves; `M400` | g4, S `BoxAction.make_material_loose/board`, `/xy_unhomed` |
| `MultiColorMeterialBoxWrapper.heart_process` 5632 | five unanswered GET_BOX_STATE polls of a connected, enabled box | `timeout_process(num)` (its row above) | g3, S `MultiColorMeterialBoxWrapper.heart_process/timeouts` |
| `BoxAction.motor_send_data` 1673 | every call (callers: `motor_control_wrapper`, G3/G4) | the RS485 request `[addr, LEN, state, cmd, data..]` to the box bus | g3, S `BoxAction.motor_send_data/*` |
| `MultiColorMeterialBoxWrapper.Tn_action` 4609-4612 | a tool change that is not a same-slot shortcut (`T0`..`T15`, `T1A`..`T4D`) | `M220 S100`, `z_down` (G4), fan saved | g5, S `MultiColorMeterialBoxWrapper.Tn_action/change` |
| `MultiColorMeterialBoxWrapper.Tn_action` 4619-4631 | the same | `cut_material` (G4) when a slot was loaded or the sensor sees filament, then `go_to_extrude_pos` and `G91`, `G0 E8.00 F300.00`, `G90`, `M400`; else `go_to_extrude_pos` only | g5, S `MultiColorMeterialBoxWrapper.Tn_action/change`, `/first_load` |
| `MultiColorMeterialBoxWrapper.Tn_action` 4632-4646 | the same | box retrude and feed (G4), load_ai waste management when configured, `material_change_flush` | g5, S `MultiColorMeterialBoxWrapper.Tn_action/change`, `/load_ai` |
| `MultiColorMeterialBoxWrapper.Tn_action` 4650-4656 | the change succeeded | `z_restore` (G4), `G92 E0`, `G90`, `G0 F<v>`, `M204 S<a>`, `M220 S<f>`; `RESUME` with the refill flag | g5, S `MultiColorMeterialBoxWrapper.Tn_action/change`, `/auto_refill_resume` |
| `MultiColorMeterialBoxWrapper.material_change_flush` 4495-4516 | every flush of a change, `BOX_MATERIAL_CHANGE_FLUSH` | `M106 P0 S50`, `M400`, `material_flush` (G4 extrusion, `move_to_safe_pos`), `M104 S<next>` | g5, S `MultiColorMeterialBoxWrapper.material_change_flush/to_hotter` |
| `MultiColorMeterialBoxWrapper.flush_material` 4521-4539 | a power-loss resume onto the same slot with filament at both box sensors | `go_to_extrude_pos`, per segment `G91`, `G0 E<len> F<speed>`, `G90`, `M400`, `blow`, wipe; `move_to_safe_pos` | g5, S `MultiColorMeterialBoxWrapper.flush_material/remain_bound` |
| `MultiColorMeterialBoxWrapper.cmd_material_flush` 4329-4330 | `BOX_MATERIAL_FLUSH` | `material_flush` (G4), then `G91`, `G0 E-5.00 F360.00`, `G90`, `M400` | g5, S `MultiColorMeterialBoxWrapper.cmd_material_flush/defaults` |
| `MultiColorMeterialBoxWrapper.Tnn_retry_process` 4873, 4882-4913, 4919 | `BOX_TNN_RETRY_PROCESS` | `go_to_extrude_pos` (G4) on every call; `Tn_action` or the matching retry; `RESUME` when the error is gone and the print is paused | g5, S `MultiColorMeterialBoxWrapper.Tnn_retry_process/cut_err`, `/cleared_paused` |
| `MultiColorMeterialBoxWrapper` retrude, box-extrude, extruder-extrude and filament retry processes | dispatched by `Tnn_retry_process` | `SET_BOX_MODE` IDLE frame (RS485, G3), the retrude/feed chain (G4), `material_change_flush`, then `G92 E0`, `G90`, `M400` | g5, S `MultiColorMeterialBoxWrapper.retrude_err_retry_process/last_set` and siblings |
| `MultiColorMeterialBoxWrapper.flush_err_retry_process` 4753-4767 | `flush_err` | `go_to_extrude_pos`, IDLE and PRINT frames, `material_change_flush`, `z_restore` (G4), `G92 E0`, `G90`, the restore triple | g5, S `MultiColorMeterialBoxWrapper.flush_err_retry_process/plain` |
| `MultiColorMeterialBoxWrapper.empty_print_retry_process` 4807-4811 | `empty_print` | IDLE and PRINT frames, `quickly_wait_heating` (G4) | g5, S `MultiColorMeterialBoxWrapper.empty_print_retry_process/plain` |
| `MultiColorMeterialBoxWrapper.macro_err_retry_process` 4836-4837 | `macro_*` errors | every queued command line word for word, then `M400` | g5, S `MultiColorMeterialBoxWrapper.macro_err_retry_process/tnn` |
| `MultiColorMeterialBoxWrapper.print_end_err_retry_process` 4848 | `print_end_err` | `END_PRINT` (board macro) | g5, S `MultiColorMeterialBoxWrapper.print_end_err_retry_process/last_set` |
| `MultiColorMeterialBoxWrapper.print_end_move_to_cut_err_retry_process` 4859-4864 | `print_end_move_to_cut_err` | `go_to_extrude_pos`, `box_retrude_material`, `move_to_safe_pos` (G4) | g5, S `MultiColorMeterialBoxWrapper.print_end_move_to_cut_err_retry_process/plain` |
| `MultiColorMeterialBoxWrapper.error_clear` 4945-5000 | `BOX_ERROR_CLEAR` | `SET_BOX_MODE` IDLE (and PRINT for `empty_print`) to the error's box | g5, S `MultiColorMeterialBoxWrapper.error_clear/*` |
| `MultiColorMeterialBoxWrapper.box_connect_state_check` 5089-5097 | `heart_process` timer | `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1` while no box is connected, `ENABLE=0` when one connects (indirect: runout handling) | g5, S `MultiColorMeterialBoxWrapper.box_connect_state_check/*` |
| `MultiColorMeterialBoxWrapper.box_end` 5107-5133 | `BOX_END` (from `END_PRINT`) | `move_to_safe_pos`; with a slot loaded the ending-material flush, `go_to_extrude_pos`, heat and `move_to_cut` when the extruder sensor sees filament, box retrude (G4) | g5, S `MultiColorMeterialBoxWrapper.box_end/filament_cut` |
| `MultiColorMeterialBoxWrapper.error_resume_process` 5156-5176 | `BOX_ERROR_RESUME_PROCESS` (from `RESUME`) with a resume slot | `go_to_extrude_pos`, retrude, feed, `material_change_flush`; on failure `pause_resume.resume_err = True` (the resume is dropped), `move_to_safe_pos`, `M400` | g5, S `MultiColorMeterialBoxWrapper.error_resume_process/*` |
| `MultiColorMeterialBoxWrapper.test_error` 5662, `cmd_make_error` 5680 | test mode (`BOX_TEST_MAKE_ERROR`) | the `key847` constructor's block (G1 rows), from the timer for `test_error` | g5, S `MultiColorMeterialBoxWrapper.test_error/move_z_set` |
| `MultiColorMeterialBoxWrapper.cmd_hall_test` 4269, `cmd_hall_zero` 4267 | `BOX_CUT_HALL_TEST`, `BOX_CUT_HALL_ZERO` (registered with `switch_pin`) | the cutter calibration moves (G4) | g5, S `MultiColorMeterialBoxWrapper.cmd_hall_test/plain`, `MultiColorMeterialBoxWrapper.cmd_hall_zero/plain` |
| `MultiColorMeterialBoxWrapper.cmd_box_retrude_material`, `cmd_box_extrude_material`, `cmd_cut_material`, `cmd_move_to_cut` | the `BOX_*` commands of `box.cfg` macros | box retrude or feed, the cut sequence (G4) | g5, S `MultiColorMeterialBoxWrapper.cmd_box_retrude_material/plain`, `MultiColorMeterialBoxWrapper.cmd_box_extrude_material/tnn_known`, `MultiColorMeterialBoxWrapper.cmd_cut_material/plain`, `MultiColorMeterialBoxWrapper.cmd_move_to_cut/plain` |
| `MultiColorMeterialBoxWrapper.cmd_first_power_on_preload` 5076 | `BOX_FIRST_POWER_ON_PRELOAD` (from `get_connect_state`) | `SET_PRE_LOADING` RUN per selected box with material | g5, S `MultiColorMeterialBoxWrapper.cmd_first_power_on_preload/boxes_1_and_3` |
| `MultiColorMeterialBoxWrapper.cmd_send_data` 5207 | `BOX_SEND_DATA` | any RS485 command 0..32 to any box address | g5, S `MultiColorMeterialBoxWrapper.cmd_send_data/all_given` |
| `MultiColorMeterialBoxWrapper.cmd_retrude_process`, `cmd_ctrl_connection_motor_action`, `cmd_set_box_mode`, `cmd_extrude_process`, `cmd_extrude2_process`, `cmd_set_pre_loading`, `cmd_tighten_up_enable` | their `BOX_*` commands | the matching RS485 motor or mode request (G3) | g5, S `MultiColorMeterialBoxWrapper.cmd_retrude_process/plain`, `MultiColorMeterialBoxWrapper.cmd_ctrl_connection_motor_action/plain`, `MultiColorMeterialBoxWrapper.cmd_set_box_mode/num_given`, `MultiColorMeterialBoxWrapper.cmd_extrude_process/version_0`, `MultiColorMeterialBoxWrapper.cmd_extrude2_process/plain`, `MultiColorMeterialBoxWrapper.cmd_set_pre_loading/run`, `MultiColorMeterialBoxWrapper.cmd_tighten_up_enable/enable` |
| `MultiColorMeterialBoxWrapper.cmd_move_to_safe_pos`, `cmd_blow`, `cmd_go_to_extrude_pos`, `cmd_nozzle_clean` | their `BOX_*` commands; the last two also from `G28` (`[homing_override]`) | the toolhead moves (G4) | g5, S `MultiColorMeterialBoxWrapper.cmd_move_to_safe_pos/plain`, `MultiColorMeterialBoxWrapper.cmd_blow/plain`, `MultiColorMeterialBoxWrapper.cmd_go_to_extrude_pos/plain`, `MultiColorMeterialBoxWrapper.cmd_nozzle_clean/absent` |
| `MultiColorMeterialBoxWrapper.cmd_retrude_material_with_tnn` 5392-5418 | `BOX_RETRUDE_MATERIAL_WITH_TNN` | `go_to_extrude_pos`, with filament `Tn_Extrude(Tn_retrude, ..)` and `G91`, `G0 E-15 F120`, `G90`; IDLE, `STOP`, retrude frames | g5, S `MultiColorMeterialBoxWrapper.cmd_retrude_material_with_tnn/filament_detected` |
| `MultiColorMeterialBoxWrapper.cmd_box_start_print` 5470-5471, `cmd_box_end_print` 5480-5481 | `BOX_START_PRINT`, `BOX_END_PRINT` | per connected box pre-loading close/open (forced) and tighten-up disable/enable | g5, S `MultiColorMeterialBoxWrapper.cmd_box_start_print/box_1_preloading`, `MultiColorMeterialBoxWrapper.cmd_box_end_print/box_1_preloading` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT` 5760-5762 | `M8200 P` | G2's `SET_LIMITS`; the ending-material flush when on | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT/printing` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_CUT` 5768 | `M8200 C` | `break_move_to_cut` (G4) when a slot is loaded or filament is seen | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_CUT/last_set` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_FLUSH` 5845 | `M8200 F` | `material_change_flush` | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_FLUSH/plain` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_RETRUDE` 5781, 5786 | `M8200 R` | `break_box_extruder_retrude(LENGTH)` or the full box retrude | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_RETRUDE/length_loaded`, `MultiColorMeterialBoxWrapper.cmd_CR_BOX_RETRUDE/full` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_EXTRUDE` 5798 | `M8200 L` | box feed and extruder load (G4) when the sensor reads empty | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_EXTRUDE/plain` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_WASTE` 5823-5838 | `M8200 W`, every third call with waste detection on | `BOX_GO_TO_EXTRUDE_POS`, `G91`, `G1 X-2 F12000`, `G1 X9 F12000`, `G4 P2000`, `G1 X-7`, `G90` | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_WASTE/runs` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT_EXTRA` 5748-5749 | `CR_BOX_PRE_OPT_EXTRA` | `z_down` (G4), `G90`, then a shutdown | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_PRE_OPT_EXTRA/plain` |
| `MultiColorMeterialBoxWrapper.cmd_CR_BOX_END_OPT_EXTRA` 5858-5859, `cmd_CR_BOX_END_OPT` 5856 | their commands (`M8200 O` for the latter) | `z_restore`, `move_to_safe_pos` (G4); G2's `RESTORE_LIMITS` | g5, S `MultiColorMeterialBoxWrapper.cmd_CR_BOX_END_OPT_EXTRA/plain`, `MultiColorMeterialBoxWrapper.cmd_CR_BOX_END_OPT/printing` |
| `MultiColorMeterialBoxWrapper.cmd_BOX_SET_CURRENT_BOX_IDLE_MODE` 5528 | `BOX_SET_CURRENT_BOX_IDLE_MODE` with `last_cmd` set | `SET_BOX_MODE` IDLE frame to that slot's box (RS485, G3) | g5, S `MultiColorMeterialBoxWrapper.cmd_BOX_SET_CURRENT_BOX_IDLE_MODE/last_set` |
| `MultiColorMeterialBoxWrapper.cr_break_err_retry_process` 5724-5746 | `cr_break_*` errors | `CR_BOX_PRE_OPT`, `CR_BOX_CUT`, `CR_BOX_RETRUDE`, `CR_BOX_EXTRUDE TNN=<vtnn>`, `CR_BOX_FLUSH TNN=<vtnn>` (this module's commands) | g5, S `MultiColorMeterialBoxWrapper.cr_break_err_retry_process/*` |
| X travel limit, `BoxCfg.__init__` 487 | `[box]` loaded | `stepper_x.position_min = boxcfg.cut_pos_x` (`[box] cut_pos_x`, compiled `-6.5`, bounded by `[stepper_x]`'s config range; `stepper.py:332-333`, `367-377`); the stepper_x endstop range check is skipped (`:334-338`) and the homing direction is inferred from the new minimum (`:349-354`) | g2, S `BoxCfg.__init__/cut_pos_x_owner` |
| `BoxSave.save_printer_accel` 1046 | every call (caller `Tn_action`, G5) | `M220 S100` | g2, S `BoxSave.save_printer_accel/plain` |
| `BoxSave.restore_printer_accel` 1050-1052 | `max_velocity` and `max_accel` set | `G0 F<v %.2f>`, `M204 S<a %d>`, `M220 S<f %s>` (`M220 SNone` when no factor was saved) | g2, S `/saved`, `/speed_factor_none` |
| `BoxSave.recode_err` 1076 | a new `filament_err`, `filament_sensor_enable` true | `SET_FILAMENT_SENSOR SENSOR=filament_sensor ENABLE=1` (arms runout handling, indirect) | g2, S `BoxSave.recode_err/filament_err` |
| `BoxAction.set_flushing_sign` 1278 | every call (G4 callers) | `M400`, `SET_LIMITS` (X/Y limits from the config ranges, past `cut_pos_x`), `M400` | g2, S `/plain` |
| `BoxAction.reset_flushing_sign` 1283 | every call (G4 callers) | `M400`, `RESTORE_LIMITS`, `M400` | g2, S `/plain` |
| `BoxAction.has_flushing_sign` 1270-1271 | the `flushing_sign` file exists when `G28` runs (`homing.py:376-377`) | `G28` first runs `LEAVE_FLUSH_AREA` = `FORCE_MOVE STEPPER=stepper_y DISTANCE=100 VELOCITY=50` (`sensorless.cfg:134-136`) | g2, S `/present` |

## State files

All under `/mnt/UDISK/creality/userdata/` (`base_dir` from `extras.base_info`); per-method detail
in `box_wrapper.decode.g2.md`.

- `box/tn_data.json`: one JSON object, written by `json.dump(data, file)` with no keywords (one
  line, ASCII-escaped, no trailing newline) straight into `open(path, 'w')` (no temporary file,
  no `fsync`). Keys: `base_data` (`{"T1".."T4": {"vender", "remain_len", "color_value",
  "material_type", "change_color_num": [4 entries]}}`, generated as `"-1"`; slot letter `ABCD`
  is the list index), `last_cmd`, `enable`, `tnn_map`; any other key is carried over. Read once
  by `BoxState.state_init` at construction (missing, unreadable, corrupt, empty, lacking
  `base_data` or any `change_color_num`: rewritten with fresh `base_data`; valid JSON that is not
  an object: `[box]` fails to load) and by every `update_tn_save_data` (which, after a failed
  read, writes an object holding only its one key). The file's `enable` never reaches the
  in-memory `Tn_data['enable']` that `filament_switch_sensor.py:53` and `virtual_sdcard.py:1296`
  read; `gcode_move.py:626-634` and `virtual_sdcard.py:297-306` read the file itself.
- `box/material_database.json`: never written by box. Read on every call of the four material
  readers and `update_same_material_list`: `result.list[i]`, matched on `base.id ==
  type[1:6]`, then `kvParam.nozzle_temperature`, `base.maxTemp`, `base.meterialType` (sic) or
  `kvParam.filament_max_volumetric_speed`. The shipped `material_database.json` and
  `F008_material_database.json` give the same values for the ids driven.
- `box/box_heater.json`: `{"T1".."T4": <material_bin_status list>, "1".."4": <DryRunInfo.to_dict()>}`,
  written by `dump_dry_state`; `load_dry_state` restores only each bin's `auto_dry_enable` and
  `auto_humidity_enable` and rebuilds the four `DryRunInfo`s (dropping `is_running`).
- `config/flushing_sign`: never opened; `has_flushing_sign` tests and deletes it. No writer in
  the blob or the rootfs.

## Cross-module contracts

- `BoxAction.motor_send_data` (for `motor_control_wrapper`): frame layout, return value and
  side effects are in `box_wrapper.decode.g3.md`.
- Module imports (G1, module level): `partial` comes through klippy's `util`;
  `DEV_TYPE_MB`, `DEV_TYPE_CFS_PRO` and `addr_manager_table_mb` are `auto_addr_wrapper`'s, the
  list shared with it for the life of the process.
- `error` is built before it is raised, so its G-code runs even when the caller's `raise` is
  caught; `str(e)` of a positionally built `error` is the repr of its five arguments
  (S `error.__str__/positional`).

## Confidence summary

| Entry | Grade | Basis |
|-------|-------|-------|
| module level | high | D (complete call inventory) + V + runtime surface |
| `error.__init__` | high | D + S, every branch driven |
| `ParseData` (11 entries with the genexpr) | high | D + S, every branch and edge driven |
| `DryRunInfo` (3) | high | D + S |
| `BoxAction.get_slot_mask`, `convert_scv`, `convert_tcv`, `material_volume_to_length` | high | D + S |
| `BoxAction.motor_send_data` | high | D + S (G3, early) |
| `BoxCfg.__init__` | high | D + S (variants re-run on fresh configs) + `init*.txt` |
| `BoxSave` (13) | high | D + S |
| `CutSensor` (3) | high | D + S |
| `BoxState` (23) | high | D + S, every file state of `tn_data.json` driven |
| `BoxAction` material readers, flush temperature, velocity, length, `cal_flush_list`, `_get_nozzle_diameter`, flushing sign (13) | high | D + S, both shipped databases, stock `get_flushing_volume` |
| `MultiColorMeterialBoxWrapper.dump_dry_state`, `load_dry_state` | high | D + S |
| G3 transport (20 sections: `send_data`, `motor_send_data`, `process_msg`, the `communication_*` commands, the heartbeat and its helpers) | high | D + S, 287 scenarios; `process_msg` high for every arm S drives, the `0x08` reply's reachability depending on the request byte (`box_wrapper.decode.g3.md`) |
| G4 CFS flows (54 sections, every other `BoxAction` method) | high | D + S, 342 scenarios, every arm driven; medium only for the source form of unmarked lines in `box_retrude_material` and the loop forms of `filament_err_tighten_up_event` (*inference* from markers, behaviour from S); `cut_hall_find_zero`'s raise past the X limit rests on stock kinematics, not S |
| `MultiColorMeterialBoxWrapper.__init__` | high | D (line anchors) + S (`init*.txt`) |
| G5 flush chain and tool change (17 entries with the closures) | high | D + S, every branch driven; G4 callees as recorders |
| `BoxError.handle_event`, the 13 retry processes | high | D + S |
| G5 error state, lifecycle, connection (16) | high | D + S; two methods dead in `1.1.7.0` |
| G5 webhooks, status, dry mode (14) | high | D + S |
| G5 G-code handlers (60) | high | D + S; board `[box]` variants where a value changes the path |
| G5 recorder sets (G3/G4 return sets) | as G5's recorder table | read from D, or settled against S in G3/G4; `break_move_to_cut` settled in G4 as `{True, False}` (S `BoxAction.break_move_to_cut/results_not_false`) |

## Needs live confirmation

1. The motion rows above, each one.
2. Which process installs which material database variant
   (`/etc/sysConfig/defData/material/*_material_database.json`) as
   `/mnt/UDISK/creality/userdata/box/material_database.json` (G2 drives both the generic and
   the `F008_` file; they agree on the ids driven).
3. What a real RFID read stores as a slot's `material_type`: the database matches only one
   character followed by the 5-character `base.id` (G2).
4. Who creates `/mnt/UDISK/creality/userdata/config/flushing_sign`: nothing in `1.1.7.0`'s blob
   or rootfs does, but its presence makes `G28` run `LEAVE_FLUSH_AREA` (G2).
5. Which reply states the box firmware sends to which request (G3): whether a GET_BOX_STATE
   poll can be answered `PARAMS_ERR`, `STATE_ERR` or `FILAMENT_ERR` (each reaches motion or
   the G-code hang), and whether an auto-dry request can be answered `FILAMENT_ERR`.
6. Whether the box acts on a request before answering `CRC_ERR`/`LENGTH_ERR`, or before a
   reply that is lost (each makes `send_data` or the serial layer send the same frame again).
7. Whether box firmware ever answers shorter than a parser expects (GET_BOX_STATE,
   GET_VERSION_SN): a short GET_BOX_STATE reply ends the heartbeat (G3).
8. Whether a bin that auto-dry stopped reports completion in its next GET_DRY_MODE reply; if
   not, `is_running` stays set and blocks auto-dry on the other boxes (G3).
9. When the box reports a slot as RFID scrap (`slot_rfid_scrap`): that decides whether a GET_RFID
   reply moves the head and pauses the print from a background callback, key890 (G4).
10. What the RFID tags, `process_msg` and `master-server` (`FILAMENT_RACK_MODIFY COLOR_VALUE`)
    actually store as colour strings: `#RRGGBB`, a one-character prefix, a bare `RRGGBB`, or
    `'None'`/`'Unknown'` decide the two colour-string issues (G5).
11. Whether `SET_BOX_MODE` IDLE/PRINT, `SET_PRE_LOADING` RUN/TIGHT and `TIGHTEN_UP_ENABLE` start
    or stop a feed motor (box firmware, G5).
12. The dryer `MODE` values `0`, `1`, `3` and `GET_DRY_MODE`'s reply (G5).
13. Whether `test_error`'s timer can fire while a G-code flow waits between `z_down` and
    `z_restore`, and what the `key847` constructor's Z move then does mid-change (G5).
14. Whether a slicer emits `CR_BOX_PRE_OPT_EXTRA`, or an `M8200 F` without a preceding `L` (G5,
    both shut klippy down).

## Port contract between the halves

The port has two halves in one file (`klipper/modules/box_wrapper.py`): the lower classes and
`BoxAction`, and `MultiColorMeterialBoxWrapper`. The lower half never calls a
wrapper-only method (D: no lower-class function references one); it reaches the wrapper only
through G-code commands and events. The wrapper uses the lower half through the names below,
extracted from the pseudo-code of every wrapper method (G2 `box_heater.json`, G3
`heart_process`, G5); each is present in the wrapper's decompiled functions (D). The calls'
return sets are G5's recorder table, settled against S in G3/G4.

| Object | Methods called | Attributes read | Attributes written |
|--------|----------------|-----------------|--------------------|
| `self.box_action` | `Tn_Extrude`, `blow`, `box_extrude_material`, `box_retrude_material`, `break_box_extruder_retrude`, `break_move_to_cut`, `cal_flush_list`, `check_and_extrude`, `check_connect`, `check_material_refill`, `communication_auto_dry`, `communication_create_connect`, `communication_ctrl_connection_motor_action`, `communication_extrude2_process`, `communication_extrude_process`, `communication_get_box_mode`, `communication_get_box_state`, `communication_get_buffer_state`, `communication_get_dry_mode`, `communication_get_filament_sensor_state`, `communication_get_hardware_status`, `communication_get_remain_len`, `communication_get_rfid`, `communication_get_version_sn`, `communication_measuring_wheel`, `communication_retrude_process`, `communication_set_box_mode`, `communication_set_dry_mode`, `communication_set_pre_loading`, `communication_test`, `communication_tighten_up_enable`, `cut_hall_test`, `cut_hall_zero`, `cut_material`, `disable_heart_process`, `enable_heart_process`, `extruder_extrude`, `extrusion_all_materials`, `filament_conflict_check`, `find_objs`, `get_box_mode_and_wait`, `get_filament_sensor_detect`, `get_flush_len`, `get_flush_max_temp`, `get_flush_temp`, `get_flush_velocity`, `get_gcode_used_tnn`, `get_material_max_extrusion_speed`, `get_material_target_temp`, `get_material_type`, `go_to_extrude_pos`, `has_flushing_sign`, `is_use_ending_material_flush`, `material_flush`, `material_volume_to_length`, `move_to_cut`, `move_to_safe_pos`, `nozzle_clean`, `power_loss_clean`, `power_loss_restore`, `quickly_wait_heating`, `reset_flushing_sign`, `send_data`, `set_cool_temp`, `set_flushing_sign`, `set_temp`, `timeout_process`, `update_filament_pos`, `z_down`, `z_restore` | `Tn_action_flag`, `dry_record_file`, `dry_running_info`, `dry_status`, `gcode_move`, `heart_process_enable`, `is_use_ending_material`, `material_auto_refill`, `print_stats`, `remain_material`, `test`, `toolhead`, `update_same_material_list` | `Tn_action_flag`, `dry_running_info`, `test` |
| `self.box_action.box_state` | `get_Tn_data`, `modify_Tn_data` | `Tn_data`, `Tnn_map` | - |
| `self.box_state` (the same object) | `clear_e_err`, `get_Tn_data`, `get_Tn_inner_data`, `get_Tnn_content`, `get_tn_save_data`, `modify_Tn_data`, `modify_Tn_inner_data`, `sync_tn_data`, `update_same_material_list`, `update_tn_save_data` | `Tn_data`, `Tn_map`, `Tnn_map`, `clear_color_count`, `e_err_set`, `extrude_err`, `is_continue_print`, `need_update_power_loss_info`, `resume_flag` | `Tn_data`, `Tnn_map`, `is_continue_print`, `need_update_power_loss_info`, `resume_flag` |
| `self.box_action.box_save` | `clear_err`, `clear_resume_tnn`, `find_objs`, `recode_err`, `restore_fan`, `restore_printer_accel`, `save_fan`, `save_printer_accel` | `cr_break_err_list`, `error`, `error_list`, `error_next_macro`, `error_tnn`, `last_cmd`, `last_cmd_tmp`, `macro_error_list`, `material_auto_refill_flag`, `preloading_en`, `preloading_poweron`, `resume_tnn` | `box_filament_err`, `last_cmd`, `last_cmd_tmp`, `last_err`, `material_auto_refill_flag`, `preloading_en`, `preloading_poweron` |
| `self.box_action.boxcfg` | - | `Tn_extrude`, `Tn_extrude_percent`, `Tn_extrude_temp`, `Tn_extrude_velocity`, `Tn_retrude`, `Tn_retrude_velocity`, `box_first_clean_length`, `box_need_clean_length`, `cut_pos_x`, `diff_material_type_min_flush_len`, `pre_cut_cal_pos_x`, `version` | - |
| `self.box_action.cut` | `state` | `switch_pin` | - |
| `self.parse` | `parse_num_string_to_byte`, `parse_num_to_byte` | - | - |

Also used: `DryRunInfo.to_dict()` and `DryRunInfo(**value)` on `box_action.dry_running_info`
(`dump_dry_state`, `load_dry_state`), and the module globals and `key_*` constants the wrapper
names. `cmd_CR_BOX_PRE_OPT_EXTRA` 5750 reads `self.boxcfg`, which the wrapper does not have (a
stock bug, issues); the port keeps it absent. `BoxError.handle_event` reaches `box_save` through
`getattr(cls, 'box_action', cls)` (g5 89), so with the wrapper bound as `cls` it uses
`box_action.box_save`.

## Port constructs

Constructs whose meaning depends on how the source is compiled (`cython_build.md`), from the
pseudo-code of all five groups and D. The port follows the rules of `cython_build.md`, "Rules
that follow".

- **`in` / `not in`: 52 sites** (D `final_c`, `Contains(.., 2)` is `in`, `3` is `not in`; the
  `in`-only clone is `ContainsIn`). 37 are in the lower half and `BoxError`, 15 in the wrapper.
  The port's audit maps each to the operator below.

| Function | Sites (line, operator) |
|----------|------------------------|
| `BoxAction.break_move_to_cut` | 3952 `not in` |
| `BoxAction.cut_hall_find_zero` | 2689 `not in` |
| `BoxAction.go_to_extrude_pos` | 2711 `not in` |
| `BoxAction.move_to_cut` | 2545 `not in` |
| `BoxAction.move_to_safe_pos` | 3186 `not in` |
| `BoxAction.z_down` | 2517 `not in` |
| `BoxError.handle_event` | 95 `in` |
| `BoxSave.recode_err` | 1058 `not in`, 1058 `not in`, 1058 `not in`, 1071 `not in` |
| `BoxState.get_Tn_data` | 786 `in`, 791 `not in` |
| `BoxState.get_Tn_inner_data` | 844 `in`, 851 `not in`, 856 `not in` |
| `BoxState.get_tn_save_data` | 970 `not in` |
| `BoxState.modify_Tn_data` | 761 `in`, 768 `not in` |
| `BoxState.modify_Tn_inner_data` | 823 `in`, 831 `not in`, 836 `not in` |
| `BoxState.modify_tn_save_data` | 959 `not in` |
| `BoxState.state_init` | 746 `in` |
| `BoxState.update_same_material_list` | 880 `in`, 880 `in`, 887 `not in` |
| `BoxState.update_tn_save_data` | 925 `not in` |
| `MultiColorMeterialBoxWrapper.Tnn_retry_process` | 4908 `in`, 4910 `in` |
| `MultiColorMeterialBoxWrapper.cmd_box_extrude_material` | 4287 `not in` |
| `MultiColorMeterialBoxWrapper.cmd_extruder_extrude` | 4301 `not in` |
| `MultiColorMeterialBoxWrapper.cmd_material_change_flush` | 4343 `not in`, 4344 `not in` |
| `MultiColorMeterialBoxWrapper.cmd_modify_Tnn_map` | 5182 `in` |
| `MultiColorMeterialBoxWrapper.cmd_retrude_material_with_tnn` | 5400 `not in` |
| `MultiColorMeterialBoxWrapper.error_clear` | 4929 `in`, 4932 `not in`, 4933 `not in` |
| `MultiColorMeterialBoxWrapper.get_flush_len` | 4457 `in`, 4465 `in` |
| `MultiColorMeterialBoxWrapper.is_different_type_material` | 4414 `not in`, 4414 `not in` |
| `ParseData.get_rfid` | 427 `not in` |
| `error.__init__` | 128 `not in`, 136 `in`, 136 `in`, 137 `in`, 137 `in`, 138 `in`, 138 `in`, 139 `in` |

- **`max` argument order**: `communication_auto_dry` 2432 `max(get_temp('A'), get_temp('B'))`
  and `max(get_temp('C'), get_temp('D'))`. Compiled, `B` is evaluated before `A` and `D`
  before `C` (g3, D bullet), and `get_temp` logs and reads the database, so the order shows. The
  port evaluates them into locals in that order. The other `max`/`min` (`get_flush_temp` 2889,
  `get_flush_velocity` 2963) take values without side effects.
- **List comprehension variables**: leak at level 2. `BoxAction.__init__` 1209's variable is
  overwritten by 1233-1234 before any read; no other comprehension variable (G5 4316, 4325,
  4461-4469 included) is read after its comprehension. Same in both forms.
- **`except .. as` names**: none is read after its block (a later `except` rebinds). Same.
- **Generator expressions**: every one is consumed at once (`join`, an inlined `any`), so when
  the outermost iterable is evaluated does not show. Same.
- **Imports**: the module-level imports and `get_box_status`'s `from collections import
  namedtuple` try `extras.<name>` first when compiled (`klipper/deviations.md` 6); no `extras/`
  module shadows any of them (g1 module level), so both forms bind the same objects.
- **None found**: integer `/` on constants, mixed-type constant comparisons, Python 2 builtins
  or dict methods, `print`.

Runtime differences that apply to the `.py` form (existing entries, `klipper/deviations.md`):
1 (Cython's error messages, in each record, e.g. `takes exactly N positional arguments`,
`object is unsliceable`; the gates list the scenarios), 3 (log caller fields), 4 (`__builtins__` in the surface), 6, 7 (keyword
arguments to self-only methods), 13 (builtins cached at import: no box scenario patches one)
and 16 (`<cyfunction>` reprs: 125 in `init.txt`, 32 record lines in g3/g4). The
compiled form is
expected to need none.

## Open across groups

None: the three items that were open are settled below.

## Settled across groups

1. **Stock bug.** `error.__init__` left in relative mode: when the `G0 Z-..` after `G91` raises
   (S `error.__init__/script_raises`), nothing in the constructor sends `G90` and `move_z` keeps
   its value. A stock bug with motion impact unless a caller restores absolute mode: settled from
   the raisers and their callers (G2-G5), with what can make that `G0` raise. G3: the
   constructions that reach the `G91` arm are `timeout_process`'s key831 and `send_data`'s
   key834-865 (motion table), each built while `move_z` holds whatever a G4 flow left there;
   none of G3's own code sets `move_z`. G4: settled as a stock bug. `z_move`, `z_down` and
   `z_restore` share the shape (S `BoxAction.z_*/g0_raises`), and a Z move raises while Z is
   not homed or past its limits (`kinematics/corexy.py:158-166`); filed in
   `notes/issues/box_wrapper.md` with reachability. G5: no G5 method builds or raises an `error`
   except `test_error` 5662 and `cmd_make_error` 5680 (`key847`, built and dropped, test mode
   only: `BOX_TEST_MAKE_ERROR ERROR_INDEX=0`), whose constructor lowers Z by whatever an earlier
   flow left in `move_z` (S `MultiColorMeterialBoxWrapper.test_error/move_z_set`), from the
   `heart_process` timer. On `Tn_action`'s path `z_down` (4611) sets `move_z` (0.5, with Z homed
   and more than 0.5 mm below `position_max`) before the G4
   callees that build errors (`move_to_cut`, `box_extrude_material`, `box_retrude_material`), so
   their constructors run the `G91` arm. The only handler that sets `move_z` is
   `CR_BOX_PRE_OPT_EXTRA`, which then shuts klippy down; `CR_BOX_END_OPT_EXTRA` clears it.
   `BoxError.handle_event` 99-103 and `CR_BOX_WASTE` share the relative-mode shape (S
   `BoxError.handle_event/script_raises`, `MultiColorMeterialBoxWrapper.cmd_CR_BOX_WASTE/detect_raises`);
   the former never runs in `1.1.7.0`.
2. **Not reachable.** `G0 Z--<v>` (S `error.__init__/move_z_negative`): a bug only if a writer of
   `box_save.move_z` can store a negative value. G2: the box writers store `0.0`, `0.5`, or
   `50.0 - z` only when `z < 50.0` (`BoxAction.z_move`, *inference* until G4 drives it);
   `motor_control_wrapper` neither reads nor writes `box_save.move_z` (its `move_z`
   is a local of `cmd_MOTOR_EXTRUDER_RETRY_PROCESS`). G4: settled, not reachable. `z_move`
   stores `50 - z` only for `z < 50`, positive for every such `z` (S `BoxAction.z_move/z_negative`
   gives `55.0`); the other writers store `0.0` or `0.5` (`box_wrapper.decode.g4.md`).
3. **Not reachable.** `BoxAction.get_flush_temp` / `get_flush_max_temp` raise `AttributeError` while
   `remain_material` is `None` (its value after init, G2): reachable or not depends on when
   G4/G5's callers set it. G3: `BoxAction.find_objs` binds it once at `klippy:ready` to the
   rack's `remain_material` value then; it stays `None` only if that value is `None` (rack
   decode) or the ready handler failed, which shuts klippy down. G5: not reachable from G5.
   `material_change_flush` reads `remain_material` in `get_flush_len` first and raises there (S
   `MultiColorMeterialBoxWrapper.material_change_flush/remain_unbound`, `/before_ready`); after
   `klippy:ready` it is the rack's `RemainMaterial` (`BoxAction.find_objs` 1293, a one-argument
   `lookup_object('filament_rack')`), and `Tn_action` and `BOX_MATERIAL_CHANGE_FLUSH` are held
   back until ready (stock `gcode.py:173-189`, `220-222`). G4: settled, not reachable. The only
   other readers are `box_retrude_material` 3487 and `box_extrude_material` 3701. Every D caller
   of the two flows starts in a box G-code command: the `T<n>` and `T<b><s>` closures, the
   `cmd_*` handlers, `BOX_TNN_RETRY_PROCESS` (the retry processes), and `BOX_POWER_LOSS_RESTORE`
   (`gcode_move.py:636`). The one callback path is `material_auto_refill`'s T-command (G4), queued
   by `check_material_refill` (`BOX_CHECK_MATERIAL_REFILL`) or `power_loss_same_material_process`
   (inside `Tn_action`, G5 4576), so it too starts in a command. None of the 111 box
   `register_command` calls passes `when_not_ready` (`init.txt`), so those commands are
   dispatched only after gcode's `klippy:ready` handler swaps in the ready handlers
   (`gcode.py:187-189`, `220-222`), and `find_objs` binds `remain_material` in the same
   `klippy:ready` event (G3). This is a call-graph result from D; the G4 scenarios record the
   readers rather than run them.

## 1.1.8.0 delta

Stock `1.1.8.0`, `extras/box_wrapper.cpython-39.so` sha256 `5e66a143...` (`1.1.7.0`: `db391761...`). The method table
is equal (300 entries, same names, flags and order, `cython_tables.py`); six interned strings are new: `deque`,
`appendleft`, `loop_addr_queue`, `printing_addr`, `'An exception:'`, `' occurred'`. D118 is
`CythonDecompile.java` on the 1.1.8.0 blob at 120 s per function without the retry pass:
`_module`, `send_data` and `process_msg` read `DECOMPILE FAILED` there, so their verdicts rest on the disassembly.
Python lines are stock 1.1.8.0's. 32 lines are inserted (+2, +5, +9, +16), all in the four methods below; every
other function moves only by line numbers.

| Method | Change | Basis | Confidence |
|--------|--------|-------|------------|
| `BoxState.update_same_material_list` | after the `ignore_ops` skip, `if vender == 'unknown' and type == '' and color == '': continue` (882) | D118 three `PyUnicode_Equals` with `Py_EQ` | 95 % |
| `BoxAction.box_extrude_material` | in `if ret is False:` after `box_extrude_material_part`, before its `return False`: neither printing nor paused, `for addr in range(1, 5)`: `check_connect(addr)` then `communication_tighten_up_enable(addr, 'ENABLE')` (3730-3733) | D118 the block under the `_Py_FalseStruct` test (c:2987), every exit to the `return False` (c:3036); `Py_NE` on `printing` and `paused`, the 1..4 loop | 95 % |
| `MultiColorMeterialBoxWrapper.error_resume_process` | `resume_tnn is None`: a `try` that sets `last_cmd`'s box from `mode['IDLE']` back to `'PRINT'`; `except Exception as e: logging.warning(f'An exception:{e} occurred')` (5153-5161) | D118 `last_cmd`, `get_Tnn_content`, `get_box_mode`, `mode['IDLE']`, the `PyExc_Exception` match | 90 % |
| `MultiColorMeterialBoxWrapper.heart_process` | `from collections import deque` (5597), `loop_addr_queue = deque([1, 2, 3, 4])` (5598); each `while` pass reads `printer_state` and, `in ('printing', 'paused')` with a `last_cmd`, takes box `int(last_cmd[1])`, `remove`s it if the queue holds it and `appendleft`s it in any case (5600-5608), so a box outside 1-4 joins the queue; boxes are polled `for num in loop_addr_queue` (5612), replacing `num = (num & 3) + 1` (its line 5616 holds no code); the CFS-Pro auto-dry check takes the gcode mutex only when neither printing nor paused (5645) | D118 `int_1`..`int_4`, `GetItemInt_Fast(last_cmd, 1, 0)` + `PyNumber_Long`, `Contains` `Py_EQ` closing over `remove` only (c:800-833, `appendleft` c:834), `Py_NE` twice; the loop back-edges; 16 inserted lines by the line map | 95 % |

Unchanged, with the basis of each class: `process_msg` 90 % (2838 = 2838 calls in order; the differing loads are
the same objects at shifted anchor offsets), `send_data` 92 % (2141 = 2141 events; the one call difference is the
two `Contains` helpers swapping places), `module_exec` 95 % (4067 = 4067 events); the module init adds only the new
strings and the new locals of `heart_process` and `error_resume_process`. 72 functions with instruction hunks keep
their source (events equal, or equal after the `Contains` swap and stale-anchor names; six with moved blocks have
the same events in C-line order), 88-95 %. 414 functions differ only in line-number immediates (277 by their header
line lists, 94 with C lines shifted +54, 43 with unlisted lines shifted by their region's delta).

Our module follows 1.1.8.0. Its class bases `(object)` were dropped with
that: stock interns no `object`, and the import check compares both builds' surfaces.
