# Strain-gauge Z probe (`prtouch_v3_wrapper`)

You need this page when you replace `prtouch_v3_wrapper` or write a host of your own that measures with the nozzle. Begin
with [Nozzle probe](../../docs/probe.md).

How the stock K2 Plus host (firmware `1.1.8.0`) uses the nozzle's strain gauge: as the Z endstop for `G28
Z`, as the probe for `PROBE` and the bed mesh, for the nozzle wipe and the platform-board check, and for
pressure-advance calibration. Source of truth: the closed `extras/prtouch_v3_wrapper.cpython-39.so`.

Everything here is confirmed off-hardware unless it is listed under "needs live confirmation". "decode" refers to
`notes/prtouch_v3_wrapper.decode.md` (cited by method and stock line); "S `<name>`" to a scenario of
`tests/klipper/prtouch_v3_wrapper_scenarios.py` whose stock record is in `tests/recorded/prtouch_v3_wrapper.drive.txt` (a leading
`/name` repeats the method of the citation before it; methods of the main class are named without `PRTouchEndstopWrapper.`).
Stock defects are listed in `notes/issues/prtouch_v3_wrapper.md`; the ones a caller can hit are summarised below. What the
firmware does with the probe commands is the firmware's decode; this document describes the host side only.

The file is byte-identical in `1.1.7.0` and `1.1.8.0`, so what was recorded on either holds for both.

## Objects

`extras/prtouch_v3.py:14-18` builds one `PRTouchEndstopWrapper` from `[prtouch_v3]` and registers
it as `prtouch_v3`, as `axis_twist_compensation` and inside the stock `probe` object
(`PrinterProbe(config, prtouch)`). The wrapper is a stock `mcu.MCU_endstop` on `step_swap_pin`
and owns three helpers:

| Helper | Board | What it does |
|--------|-------|--------------|
| `PrtouchPres` (`.pres`) | `nozzle_mcu` | the strain gauge: a CS1237 (or an ADC or HX711), its trigger and its sample buffer |
| `PrtouchStep` (`.step`) | `mcu` | captures the stepper positions around a trigger |
| `PrtouchApax` (`.apax`) | `nozzle_mcu`, the pressure helper's oid | reads the gauge while extruding: pressure advance and the strain-gauge check |

Evidence: decode, the four `__init__`s; S `__init__/*`.

## Configuration

The board's section (`config/F008_CR0CN240319C13/printer.cfg:324-355`), comments dropped:

```
[prtouch_v3]
z_offset: 0
speed: 5
quick_lift_speed:100
samples: 1
samples_result: average
samples_tolerance_retries: 5
samples_tolerance: 0.5
prth_clr_probe_pos:150,355
step_swap_pin: !PC7
pres_swap_pin: nozzle_mcu:PA15
prth_msg_show: True
pres_cs0_pin: nozzle_mcu:PB13, nozzle_mcu:PB14
pres_tri_hold:4000, 10000, 500
enable_not_linear_comp:True
pres_cfg_regs:60
prth_max_chps:8
prth_tri_zacc:1000
prth_min_fans:0.6
high_low_temp_leveling:True
bed_mesh_fall_comp_diagonal: -0.045, -0.045, -0.025, -0.025, -0.02
bed_mesh_fall_comp_axis:-0.055, -0.055, -0.035, 0, 0, 0, -0.025, -0.025, -0.035
need_steady_regional:0.8
```

`speed`, `lift_speed`, `z_offset`, `samples*` are also stock `PrinterProbe`'s
(`prtouch_v3_wrapper.surface.md`, "The probe and endstop interface"). Every other key, in the
order construction reads them (`tests/recorded/prtouch_v3_wrapper.init.txt`; decode, the
`__init__`s), with its compiled default and bounds:

**Pins and the pressure front end**

| Key | Default, bounds | Used for |
|-----|-----------------|----------|
| `step_swap_pin` | required | the endstop and the step capture, on `mcu` (`!PC7` on the board) |
| `pres_adc0_pin` .. `pres_adc3_pin` | none | ADC sensors; any one set makes the front end ADC |
| `pres_cs0_pin` .. `pres_cs3_pin` | none, two pins (clock, data) | CS1237 sensors; without any ADC or CS pin construction fails (defects) |
| `pres_swap_pin` | required | the pressure board's trigger line (`nozzle_mcu:PA15`) |
| `pres_use_hx711` | `False` | changes the defaults of `pres_acq_tkms` (12.0) and `pres_ded_tkms` (12.0) |
| `pres_cfg_regs` | `60` | sent as `cfg_regs`; `pres_acq_tkms` defaults to 0.78125 only when `cfg_regs & 48 == 48`, else 1.5625 (S `__init__/pres_cfg_regs_*`) |
| `pres_acq_tkms` | 1.0 (ADC), 12.0 (HX711), 0.78125 or 1.5625; 0.1-1000 | sample period in ms |
| `pres_tri_hold` | `(2000, 20000, 1000)`; ADC `(3, 3072, 0)` | `min_hold`, `max_hold`, `add_hold` |
| `pres_tri_fter` | `(5, 1, 0.8)` | `ned_tftr`, `ned_hftr`, `ned_lftr` |
| `pres_cal_fter` | `(5, 1, 0)` | the host-side filter of `get_bst_time` |
| `pres_ded_tkms` | 128.0 (HX711 12.0); 0-2000 | `lmt_dead` |
| `pres_chk_hold` | `15000`, >= 0 | `PRES_CHECK`'s minimum spread |
| `TEST_PRES_AMPLITUDE_CNT`, `_THRESHLD`, `_SCALE`, `_READ_CNT` | `20`, `3000`, `60`, `128` | `TEST_PRES_AMPLITUDE` |
| `step_stp_base` | 2 with a `[tmc2209 stepper_z]` section, else 1 | step capture scale |
| `step_acq_tkms` | `pres_acq_tkms / 2`; 0.01-1000 (read at connect) | step sample period in ms |

**Pressure advance** (`PrtouchApax`)

| Key | Default, bounds | Used for |
|-----|-----------------|----------|
| `apax_run_limt` | `[5000, 5000, 500, 5]` | velocity limits while calibrating |
| `apax_apa_limt` | `[20, 180]` | the two extrusion speeds |
| `apax_run_cont` | `51`, 3-100 | runs per calibration (`CUT_CONT`) |
| `apax_pos_star` | `[10.8, 20, 0.28, 180]` | start position of `RUN_TYPE=2` |
| `apax_run_frdo` | `1.0`, 1.0-5.0 | extrusion factor |
| `apax_max_pavl` | `[0.1, 0.16]` | analysis window |
| `apax_ned_hold` | `50000`, 6000-100000 | minimum signal for "filament extruded" |
| `apax_oft_rest` | `0.0`, -0.1-0.1 | offset added to the result |
| `apax_stp_base` | 2 with `[tmc2209 extruder]`, else 1 | extruder step scale |
| `apax_spx_cont` | `3`, 3-10 | read, never used |
| `apax_cal_fter` | `(1, 0)` | analysis filter |
| `apax_acq_tkms` | as `pres_acq_tkms`; 0.1-1000 | sample period |
| `apax_sys_pavl` | `0.04`, read from a second `[prtouch ...]` section only | the saved PA; never matches what `IS_SAVE` writes (defects) |

The APAX commands exist only when `[extruder] step_pin` is on the pressure board's MCU (the
board: both on `nozzle_mcu`; decode, `PrtouchApax.__init__` 402-410).

**Probing, G28 and the mesh**

| Key | Default, bounds | Used for |
|-----|-----------------|----------|
| `z_offset` | `0.0`, -2-2 | `get_position_endstop()`, the endstop position of `stepper_z` |
| `enable_bedmesh_offset` | `False` | mesh made relative to its centre point, then the G28 re-check |
| `enable_accu_g28` | `True` | allows the precise G28 re-check |
| `prth_msg_show` | `False` | echoes every message to the console; extra pressure reads and APAX debug files |
| `prth_dbg_ippt` | none | UDP debug target host |
| `prth_tri_zacc` | `25.0`, 1-1000 | Z acceleration while meshing and in `TEST_REPROBE` |
| `prth_tmp_comp` | `(26, 300, 0, 0.135)` | the linear temperature model |
| `prth_nag_zend` | none | builds three endstops on that pin, never used afterwards |
| `prth_nag_zspd` | `10`, 1-50 | read, never used |
| `prth_min_fans` | none, 0.01-1.0 | heater-fan speed while probing |
| `prth_gas_calr` | none, 0.001-10 | enables the mesh smoothing filter (defects) |
| `prth_err_trys` | `8`, 0-99999 | outlier re-probe passes after a mesh |
| `prth_err_rhld` | `1`, 1.0-5.0 | trigger-hold factor of those passes |
| `prth_err_dead`, `prth_err_vari` | `0.2`, `3` | outlier band |
| `prth_max_chps` | none, 3-999 | a probe counts as good below this index; required in practice (defects) |
| `prth_g28_ahig` | `1`, 0.1-5.0 | lift after a probe, Z rail retract distance |
| `prth_g28_prec` | `0.006`, 0.001-0.1 | tolerance of the G28 re-check |
| `accu_g28_retry_times` | `3`, 1-10 | rounds of the G28 re-check |
| `g28_retry_times`, `g28_retry_zthr`, `g28_retry_okthr` | `20`, `0.1`, `0` | the Z-home recovery |
| `prth_clr_brush_pos`, `prth_clr_probe_pos`, `prth_clr_pose` | `[162, 378]`, `[185, 345]`, `[185, 355.5, 10]` | `NOZZLE_CLEAR` positions (board probe pad `150,355`) |
| `prth_clr_tnoz` | `[140, 180]` | `NOZZLE_CLEAR` temperatures |
| `prth_clr_zpre`, `prth_clr_rhld` | `-0.6`, `2` | wipe depth below the probed pad, trigger-hold factor |
| `prtouch_clr_sped`, `prtouch_clr_cnt` | `200`, `14` | wipe speed; wipe and brush passes |
| `horizontal_move_z_quick` | `5` | lift between mesh points |
| `regional_prtouch_switch` | `True` | allows the regional mesh |
| `regional_prtouch_percentage` | `-1`, 0.0-1.0 | full mesh when the region is at least that share of the points |
| `need_steady_regional` | `0.0`, 0.0-1.0 | read, never used |
| `high_low_temp_leveling` | `False` | regional point order with the bed below 80 |
| `quick_lift_speed` | `5.0`, 1-100 | lift speed between mesh points |
| `bed_mesh_fall_comp_diagonal`, `bed_mesh_fall_comp_axis` | none | regional-mesh compensation with the bed above 80 |

**Temperature, chamber and platform**

| Key | Default, bounds | Used for |
|-----|-----------------|----------|
| `temp_non_linaer_a`, `_b`, `_c` | `5.1e-06`, `0.0`, `0.017316` | the non-linear temperature model |
| `enable_not_linear_comp` | `True` | non-linear (else linear) model |
| `cumulative_heating_time`, `temp_non_linaer_a_list`, `_b_list`, `_c_list` | none | coefficient sets for `SET_CUMULATIVE_HEATING_TIME` |
| `slot_height_range`, `platform_det_retry`, `slot_depth`, `slot_left_pos`, `slot_mid_pos` | `(0.55, 2.2)`, `3`, `2.5`, `225`, `190` | `PRTOUCH_PLATFORM_DET` |
| `elevated_chamber_temp` | `False` | read, never used |
| `chamber_temp_comp_status`, `chamber_temp_max`, `chamber_comp_value` | `False`, `35.0`, `0.005` | the chamber Z compensation timer |
| `chamber_comp_inc` | read from the key `chamber_temp_max` again, 0.0-5.0 | so `chamber_temp_max` above 5 stops klippy (defects) |

Other sections read: `[bed_mesh]` `speed` (default 100), `horizontal_move_z` (5) and, when
meshing, `probe_count`; `[printer]` `max_z_accel` at construction and the velocity limits when
meshing; `[extruder]` `step_pin` (`init.txt`; decode, `cmd_BED_MESH_CALIBRATE` 1835).

## Construction and connect

- Construction parses the pins, takes an oid on `mcu` for the endstop and the step capture and
  one on `nozzle_mcu` for the gauge, registers the handlers of `homing:homing_move_begin`,
  `homing:homing_move_end`, `homing:home_rails_begin`, `homing:home_rails_end`,
  `stepper_enable:motor_off` and `klippy:ready`, the webhook `platform_board_state_get` and the
  G-code commands below (decode, `__init__` 772-882; `init.txt`).
- At connect each helper sends its config command (MCU protocol, below). The wrapper then looks up
  `toolhead`, `bed_mesh`, `print_stats`, `probe`, `extruder`'s heater, every `heater_fan *`,
  `heater_bed`, `virtual_sdcard` and `temperature_sensor chamber_temp`, and takes over
  `BED_MESH_CALIBRATE` and `BED_MESH_PROFILE` from stock `bed_mesh`: `register_command(name,
  None)`, then its own handler (S `_build_config/board`, `/no_fans_no_chamber_temp`).
- At `klippy:ready` a 1 s reactor timer starts, the chamber compensation below.

## Status and webhook

`get_status` returns a copy of `{'on_turb', 'pres_state', 'pres_data', 'g28_nacc'}`: the probing
fan state, the result and per-round spreads of `TEST_PRES_AMPLITUDE`, and the
`NEXT_HOMEZ_NACCU` flag (S `get_status/*`).

Webhook `platform_board_state_get`: runs `PRTOUCH_PLATFORM_DET` (moves and probes) and answers
`{'platform_det_status', 'platform_board_status'}` (S `platform_board_state_get/request`).

## G-code

| Command | Parameters (default) | Effect |
|---------|----------------------|--------|
| `BED_MESH_CALIBRATE` | `GCODE_FILE`, `PROFILE` (`default`), stock mesh parameters | the mesh, below |
| `BED_MESH_PROFILE` | stock | stock `ProfileManager`, then this module's temperature callback on the loaded mesh (S `cmd_BED_MESH_PROFILE/*`) |
| `NOZZLE_CLEAR` | `HOT_MIN_TEMP` (140), `HOT_MAX_TEMP` (180), `COUNT` (only logged) | the nozzle wipe, below |
| `NEXT_HOMEZ_NACCU` | - | the next Z home runs the precise re-check; replies `OK, the next Z-axis reset, using coarse detection mode.` (S `cmd_NEXT_HOMEZ_NACCU/set`) |
| `SAFE_MOVE_Z` | `STA` (0), `DIS` (10), `SPD` (5.0), `RDO` (1.0) | `STA=0`: a 0.2 s swap-line pulse; `STA=1`: a Z move that the probe can stop, below |
| `PRTOUCH_PLATFORM_DET` | - | the platform-board check, below |
| `TEST_SWAP` | - | the swap-line test (MCU protocol) and `PY_VER=78, PRES_VER=.., STEP_VER=..` with `---Swap Test Success---` or `!!!Swap Test ERROR!!!` (S `cmd_TEST_SWAP/*`) |
| `TEST_REPROBE` | `C` (1), `XY` (1), `Z` (1), `RDIST` (5) | `G28`, then `C` rounds of `PROBE_ACCURACY` (10 samples) with corner and Z moves in between, a CSV per run (S `cmd_TEST_REPROBE/*`) |
| `TEST_PRTOUCH` | - | 20 moves of +1 mm in X (S `cmd_TEST_PRTOUCH/moves`) |
| `TEST_BED_MESH_CAL` | `RUN` (0) | opens (1) or closes (0) the mesh test CSV (S `cmd_TEST_BED_MESH_CAL/*`) |
| `BED_MESH_CAL_LOOP` | `RUN` (1), `EXT_TEMP` (140), `BED_TEMP` (50), `MOTOR_ENABLE` (1) | repeated meshes with a before/after log (S `cmd_BED_MESH_CAL_LOOP/two_passes`) |
| `SET_TEMP_NOT_LINEAR` | `A`, `B`, `C` (the model's), `COMP_Z` (0) | new coefficients, or a fixed Z compensation (S `cmd_SET_TEMP_NOT_LINEAR/*`) |
| `SET_CUMULATIVE_HEATING_TIME` | `HEATING_TIME` | picks a coefficient set from the config lists (S `cmd_SET_CUMULATIVE_HEATING_TIME/*`) |
| `TEST_PRES` | - | arms the trigger, waits for it (no timeout), reads (S `PrtouchPres.cmd_TEST_PRES/triggered_second_poll`) |
| `READ_PRES` | `C` (128) | acquisition until `C` samples (no timeout), prints the waves and statistics (S `PrtouchPres.cmd_READ_PRES/two_frames`) |
| `TEST_PRES_AMPLITUDE` | - | the production amplitude test, below |
| `PRES_CHECK` | `RUN` (1) | the strain-gauge check, below |
| `WAVE_APAX` | `RUN` (1) | APAX acquisition on or off (S `PrtouchApax.cmd_WAVE_APAX/*`) |
| `AUTO_APAX` | `RUN_TYPE` (0), `NOZ_DLEN` (0.4), `FIL_DLEN` (1.75), `IDX_FILA`, `CUT_CONT` (`apax_run_cont`), `NOZ_TEMP` (target, else current), `IS_SAVE` (0) | pressure advance, below |
| `TEST_APAX` | `RUN_TYPE` (0), `RUN_CONT` (1), `CUT_CONT` | `AUTO_APAX RUN_TYPE=.. CUT_CONT=..` `RUN_CONT` times (S `PrtouchApax.cmd_TEST_APAX/*`) |

Every `print_msg` message is logged; it is echoed to the console only with `prth_msg_show` or
when forced, and never for titles containing `CHART` (S `print_msg/*`).

## MCU protocol

### Config commands, at connect

```
mcu:        config_endstop oid=<E> pin=PC7 pull_up=0                      (stock MCU_endstop)
mcu:        config_prtouch_step oid=<S> oid_xstp=<..> oid_ystp=<..> oid_zstp=<..> swp_pin=PC7
nozzle_mcu: config_prtouch_pres oid=<P> idx=0 swp_pin=PA15 clk_pin=PB13 sdo_pin=PB14
nozzle_mcu: config_prtouch_apax oid=<P> oid_estp=<extruder stepper>
```

- Pins are sent bare: `!` and `^` are parsed off.
- Each step slot holds the last kinematic stepper active on that axis: on the corexy board
  `stepper_y` for both X and Y, `stepper_z1` for Z (S `PrtouchStep.build_config/board`; defects).
- An ADC pin is sent as both `clk_pin` and `sdo_pin`; with ADC and CS pins both configured, both
  lines are sent with `idx=0` (S `PrtouchPres._build_config/*`).

Evidence: decode, the `_build_config`s and "MCU probe protocol".

### One probing move

Every homing or probing move with this endstop (`G28 Z`, `PROBE`, mesh points, the re-checks):

1. `probe_prepare`: after 0.1 s, `cont_prtouch_step` every 0.025 s until the three step counters
   read 0 (no timeout).
2. `start_prtouch_pres oid cfg_regs acq_tick ned_tftr ned_hftr ned_lftr min_hold max_hold
   add_hold lmt_dead`: on the board `60 93750 5 1000 800 4000 10000 500 128`
   (`acq_tick = seconds_to_clock(pres_acq_tkms / 1000)`, `ned_hftr = int(pres_tri_fter[1] *
   1000)`, `ned_lftr = int(pres_tri_fter[2] * 1000)`).
3. `start_prtouch_step oid aqc_tick`: `46875` on the board.
4. Stock `MCU_endstop.home_start` on `PC7` (`pin_value=0` for `!PC7`) and the move.
5. `probe_finish`: `stop_prtouch_step`, `stop_prtouch_pres sta_swap=1`.
6. `read_prtouch_pres is_src=2 ch=0 idx=0 len=0`: `buf_len` and the triggered-channel mask
   `tri_chxs`; with `prth_msg_show` a filtered pass (`is_src=0`), then the source pass
   (`is_src=1`), each in chunks `idx`, `len = buf_len - idx`, advanced by each reply's `len`.
7. `read_prtouch_step idx=0 len=0`, then chunks the same way.

The acks of 2, 3 and 5 are not read. Evidence: S `probe_prepare/board`, `probe_finish/triggered`;
decode, "One probing move".

### Reply data

`ticks`, `datas` (and APAX's `espds`) are packed streams: `data[0]` is the count `n`; 2-bit
length codes (byte length - 1), four per byte, in the bytes counted back from `data[ceil(n/4)]`;
then each value little-endian, as the difference to the one before. Ticks are decoded unsigned
(32 bits) and turned into print time; pressure values are signed raw readings; step values are Z
positions in steps (S `unzip_data/*`, `PrtouchPres._handle_resault/*`).

From the samples the host computes:

- `get_bst_time`: times relative to the last sample; the curve made positive-going, filtered
  (`pres_cal_fter`), normalised and rotated by its end-to-end slope; the contact is the minimum.
  The result is the contact time in seconds before the last sample, averaged over the triggered
  channels, or `-1` when none triggered (S `PrtouchPres.get_bst_time/*`).
- `get_bst_zoft`: the step sample nearest that time; `bst_zoft = abs(z_last - z_contact)`, how far
  the axis ran past the contact (S `PrtouchStep.get_bst_zoft/*`).
- `probe_finish` keeps `g28_adjz = -bst_zoft` and `g29_adjz = bst_zoft` (S
  `probe_finish/triggered`).

### Other traffic

- The swap-line test (every Z home, and `TEST_SWAP`): `stop_prtouch_pres sta_swap=0`,
  `stop_prtouch_step` (reply `expar0` must be 0), `stop_prtouch_pres sta_swap=1`,
  `stop_prtouch_step` (`expar0` must be 1); `expar1` of the two replies are the firmware versions
  printed by `TEST_SWAP` (S `cmd_TEST_SWAP/*`, `_handle_home_rails_begin/z_swap_fails`).
- APAX: `start_prtouch_apax oid cfg_regs acq_tick`, `stop_prtouch_apax oid`; samples arrive
  unsolicited as `resault_prtouch_apax` (`ch len ticks datas espds`; `espds` are the extruder's
  speed terms, which the firmware sends signed by direction and the host decodes unsigned, turned
  into mm/s with the extruder step distance) (S `PrtouchApax._handle_resault/*`;
  `notes/prtouch_mcu_firmware.md`, "Pressure during extrusion (apax)").
- `READ_PRES` and `TEST_PRES_AMPLITUDE` start the gauge with zero filters and holds
  `128, 128, 0`, the firmware's streaming mode; samples arrive unsolicited as
  `resault_prtouch_pres` (S `PrtouchPres.cmd_READ_PRES/two_frames`;
  `notes/prtouch_mcu_firmware.md`, "The trigger").
- `TEST_PRES` arms with `ned_hftr = int(pres_tri_fter[1])` (1, not 1000) and polls `is_src=2`
  every 0.1 s until a channel triggers (S `PrtouchPres.cmd_TEST_PRES/triggered_second_poll`); the
  firmware uses `ned_hftr` only as a switch, so both arm alike
  (`notes/prtouch_mcu_firmware.md`, "The trigger").

## Z homing (`G28` with `stepper_z: probe:z_virtual_endstop`)

On every homing event this module's handler runs before stock `PrinterProbe`'s
(`extras/prtouch_v3.py:15-17` builds it first; `klippy.py:318-321` calls handlers in registration
order). The order, decode "Z homing":

0. The board's `[homing_override]` (`sensorless.cfg:138-212`), with Z not homed:
   `BOX_GO_TO_EXTRUDE_POS`, `PRES_CHECK RUN=1`, `BOX_NOZZLE_CLEAN`, `PRES_CHECK RUN=0`,
   `SET_PIN PIN=extruder_fan VALUE=0`, then `_HOME_Z` (`:99-136`: XY to the mesh centre, the
   native `G28 Z`, `G1 Z5 F600`); after homing, `BED_MESH_PROFILE LOAD="default"`. This is stock
   config, not this module.
1. `homing:home_rails_begin` with `stepper_z`: `BED_MESH_CLEAR`; the Z rail's homing speed raised
   to at least the probe speed, second homing speed = probe speed, retract speed = probe lift
   speed, retract distance = `prth_g28_ahig` (left changed); `M106 S0`, `M106 P2 S0`; heater fan
   to `prth_min_fans` and 2 s; the swap-line test, key761 on failure (S
   `_handle_home_rails_begin/*`).
2. The probing move as above.
3. `homing:homing_move_end`, only when Creality's `homing.py` set `z_full_movement_flag` (the Z
   move ran its whole travel without a trigger, or the second move did not move): up to
   `g28_retry_times` tries of Z set to `position_max`, `PROBE`, Z set to 0; when the mean of the
   last (up to three) results is below `g28_retry_zthr` and at least `g28_retry_okthr` probes were
   good, Z is set to the last result, otherwise the head lifts `prth_g28_ahig` and tries again;
   key768 after the last try (S
   `_handle_homing_move_end/*`).
4. `homing:home_rails_end` with `stepper_z`: `adjust_pos['stepper_z'] = g28_adjz`, which stock
   `homing.py` adds to `stepper_z`'s homed position (not `stepper_z1`'s); `pos_home` = the XY at
   that moment; the per-filament PA table emptied (S `_handle_home_rails_end/z`).
5. `multi_probe_end` (from `PrinterProbe`): with `NEXT_HOMEZ_NACCU` set, the precise re-check
   below; the heater fan restored; `BED_MESH_PROFILE LOAD="default"` when no mesh is active and a
   `default` profile exists (S `multi_probe_end/g28_*`).

The precise re-check (`prec_get_zeor_z`, guarded by `enable_accu_g28`): lift to
`horizontal_move_z`, XY to `pos_home`; per try three probes (all at `pos_home`: the planned
±0.25 mm offsets are not applied), Z redefined by the try's value (the mean or median of the
probes whose trigger index is below `prth_max_chps`); a try within `prth_g28_prec` ends it;
after a round without one, `NOZZLE_CLEAR HOT_MIN_TEMP=<temp at G28>` and a new round; key768 in
the last of `accu_g28_retry_times` rounds. A success on a round's last try is treated as a failure
(S `prec_get_zeor_z/*`; defects).

## Probing outside G28

- `PROBE` and other probes: heater fan to `prth_min_fans` with a 2 s pause before
  (`multi_probe_begin`), restored after (`multi_probe_end`), except during this module's mesh
  calibration (S `multi_probe_begin/*`, `multi_probe_end/plain_probe`, `/during_calibration`).
- Every probe result gets `g29_adjz` added by stock `probe.py:142-148`
  (`axis_twist_compensation.get_z_compensation_value`).

## Bed mesh (`BED_MESH_CALIBRATE`)

Common to both paths: the `[printer]` velocity limits, Z acceleration `prth_tri_zacc` and the
`[printer]` Z velocity are set first and restored at the end; the heater fan is lowered; the
first run prints `BED_MESH_OUTPUT`, later runs the before/after difference; the toolhead ends at
Z 10 over `pos_home`; `virtual_sdcard.bed_mesh_calibate_state` becomes `True`; with a chamber
sensor, `start_print_temp` = the median chamber temperature (S `cmd_BED_MESH_CALIBRATE/*`).

**Full mesh** (no `GCODE_FILE`, or no mesh loaded, or the regional path not allowed):

- `[bed_mesh] probe_count` must be square and odd, else the command fails (in Chinese) after the
  limits and the fan were changed; an empty `PROFILE` fails the same way (S `/full_even_count`,
  `/full_empty_profile`; defects).
- The points are visited in a spiral from the centre (S `/full_3x3`: (175,175), (175,345),
  (345,345), (345,175), (345,5), (175,5), (5,5), (5,175), (5,345)), each with a move at
  `horizontal_move_z_quick` and up to five probes, ±0.25 mm apart, until one triggers with an
  index of at most `prth_max_chps`; the point takes the probe with the lowest index. The results
  go to stock `bed_mesh`'s finalize (mesh built, profile saved, `bed_mesh.py:797-798`), then this
  module's G29 tail (`multi_probe_end`): the outlier check, `build_mesh`, `set_mesh`,
  `save_profile('default')` (S `multi_probe_end/g29_checked_mesh`).
- With `enable_bedmesh_offset` the mesh is made relative to its centre and the precise G28
  re-check runs (decode, `cmd_BED_MESH_CALIBRATE` 1933-1943).

**Regional mesh** (`GCODE_FILE` given, a mesh loaded, point counts unchanged,
`regional_prtouch_switch`, and the region smaller than `regional_prtouch_percentage` of the
points when that is set; decode, `cmd_BED_MESH_CALIBRATE` 1834-1840):

- The print file's `; MINX/MINY/MAXX/MAXY` header is read up to the first `G0`/`G1`; a missing
  file raises key763 (S `/regional_missing_file`).
- The region's points, from one point before the region to the first point at or past its end
  (S `/regional`: X 150.5-200, Y 120-220.25 on the 5/175/345 grid give columns and rows 0-2), are
  probed in zig-zag order (X outer with `high_low_temp_leveling` and the bed target below 80);
  then row 0 points with X <= 150 and column 0 points with Y <= 150 are probed again.
- The outlier check, then with the bed target above 80 the two fall compensations; the old mesh
  object is rebuilt with the new values and applied. No profile is saved (S `/regional`).

**Outlier check** (`probe_outlier_check`, `prth_err_trys` passes): the mesh is extrapolated by one
point on each side and median-filtered (3 x 3); points whose difference to the filtered value lies
outside the mean ± `prth_err_vari` standard deviations, widened to at least ± `prth_err_dead`, are
re-probed (up to five probes with ±0.25 mm offsets until three are good) and replaced; with
`prth_gas_calr` the mesh is then replaced by its kernel-filtered version (S
`probe_outlier_check/*`).

**Fall compensation**: `bed_mesh_fall_comp_axis` adds value `j` to column `j` (padded with 0,
truncated to the columns); `bed_mesh_fall_comp_diagonal` adds value `d` to every point on
anti-diagonal `d`, counted from row 0's last column (S `bed_mesh_fall_comp_*`).

## Pressure advance and the strain-gauge check

- `PRES_CHECK RUN=1` starts APAX acquisition with counting on; `RUN=0` stops it, logs
  `min/max/avg/dif/len` per channel, and raises key762 when the spread is below `pres_chk_hold`
  (S `PrtouchApax.cmd_PRES_CHECK/*`). The board's `[homing_override]` runs both around
  `BOX_NOZZLE_CLEAN` on every G28 with Z unhomed.
- `AUTO_APAX` (S `PrtouchApax.cmd_AUTO_APAX/*`):
  - `IDX_FILA` with a stored value: `SET_PRESSURE_ADVANCE` with it and return; `IDX_FILA=0` is
    never looked up.
  - `RUN_TYPE=0`: stop acquisition. `RUN_TYPE=3`: start only. Below `min_extrude_temp`: an error
    message.
  - Otherwise: `M104`, `TEMPERATURE_WAIT` within ±5, PA 0, the `apax_run_limt` velocity limits;
    `RUN_TYPE=1` extrudes in place, `RUN_TYPE=2` prints Y lines from `apax_pos_star` (X and Y must
    be homed); limits, PA and the E position restored; the analysis; `SET_PRESSURE_ADVANCE` with
    the result, stored per `IDX_FILA`; `IS_SAVE=1` writes `[prtouch default] sys_pavl` and runs
    `SAVE_CONFIG`.
  - At the compiled defaults the analysis never has enough samples and ends in
    `Run Error!! No data was received ...` (defects).
- `TEST_PRES_AMPLITUDE`: `M104 S50`, fan lowered, 10 s, acquisition; per round of
  `TEST_PRES_AMPLITUDE_READ_CNT` samples the spread is counted as good below
  `TEST_PRES_AMPLITUDE_THRESHLD`; after `TEST_PRES_AMPLITUDE_CNT` rounds (timeout 0.05 s x 20 per
  round) it reports `PASS` at `TEST_PRES_AMPLITUDE_SCALE` percent good rounds, writes
  `/mnt/UDISK/creality/userdata/pres_test/test_pres_amplitude.csv`, `M104 S0`, fan back. On any
  error: `ERROR`, stop, `M104 S0`, fan back, the error logged (S
  `PrtouchPres.cmd_TEST_PRES_AMPLITUDE/*`).

## Nozzle wipe, platform check, safe Z move

- `NOZZLE_CLEAR` (S `cmd_NOZZLE_CLEAR/*`): key766 if any axis is unhomed; `BED_MESH_CLEAR` when a
  mesh is active; fans full if the nozzle is at or above `HOT_MAX_TEMP`, else off;
  `BOX_GO_TO_EXTRUDE_POS`; heat to `HOT_MAX_TEMP` and wait within ±5; fans off;
  `BOX_NOZZLE_CLEAN`; `SET_LIMITS`; trigger holds x `prth_clr_rhld`; three probes on the pad
  (`prth_clr_probe_pos` plus a random X offset, 3 mm apart); Z to the probes' mean +
  `prth_clr_zpre` (below the surface); wipe passes; fans on, `M109` at `HOT_MAX_TEMP - 10`; the
  brush zig-zag; back into the pad diagonally at the wipe depth; `M109 S<HOT_MIN_TEMP>`; fans off;
  lift; limits restored; `BOX_GO_TO_EXTRUDE_POS`, `BOX_NOZZLE_CLEAN`, `RESTORE_LIMITS`;
  `BED_MESH_PROFILE LOAD="default"` when a mesh was active.
- `PRTOUCH_PLATFORM_DET` (S `cmd_PRTOUCH_PLATFORM_DET/*`): `G28 Z`, `BED_MESH_CLEAR`,
  `BOX_GO_TO_EXTRUDE_POS`, fans off, `BOX_NOZZLE_CLEAN`, `G28 Z`, `SET_LIMITS`; per try three
  probes on the bed beside the slot (`slot_left_pos`) and three in it (`slot_mid_pos`); a
  bed-minus-slot difference below `slot_height_range[0]` means the platform board is present,
  above `slot_height_range[1]` that it is absent, and either ends the tries; in between, the next
  of `platform_det_retry` tries; limits restored and `M104 S0`. The mesh is not reloaded.
- `SAFE_MOVE_Z STA=1` (S `cmd_SAFE_MOVE_Z/*`): fans off; on the reactor, under the G-code lock:
  X and Y must be homed (else an error message, no move); with Z unhomed,
  `SET_KINEMATIC_POSITION Z=<position_max>`; trigger holds x `RDO` for one probing move of `DIS`
  mm at `SPD`, clamped to the Z range; `virtual_sdcard.run_dis` = the distance travelled.

## Temperature and chamber compensation

- The meshed Z gets `now_comp` added through the mesh's callback (`get_z_now_comp`), recomputed
  when the nozzle target changes (0 while a print is neither running nor paused): non-linear
  `a*d^2 + b*d + c` over the temperature rise `d` since G28, clamped to 0-0.181, or linear
  (`prth_tmp_comp`), clamped to 0-0.2 overall (S `get_z_now_comp/*`, `get_temp_compensate/*`,
  `get_temperature_compensate/*`).
- With `chamber_temp_comp_status` and a chamber sensor, each second while printing with the
  chamber at or above `chamber_temp_max`, risen by `chamber_comp_inc` since the last step and
  that step at 27 or more:
  `SET_GCODE_OFFSET Z_ADJUST=<chamber_comp_value> MOVE=1` (S
  `_handle_check_chamber_temp_comp/*`).

## Motion and safety

Every motion, heater, fan and MCU emission of the module, with its guard and scenario, is the
table "G28 and motion emitted by this module" in the decode. All of it is driven against stubs
only and needs live confirmation. The module moves only through G-code (`G1` via its
`gcode_move`, run through the dispatcher in whatever `G90`/`G91`/`M82`/`M83` state holds, stock
`gcode_move.py:288-318`), `toolhead.manual_move` (Z-home recovery), `toolhead.set_position`
(redefines Z without moving) and probing moves (`PrinterProbe.run_probe`, `PROBE_ACCURACY`, a
`HomingMove` in `SAFE_MOVE_Z`).

## Files

| Path | Written by |
|------|-----------|
| `/mnt/UDISK/creality/userdata/pres_test/test_pres_amplitude.csv` | `TEST_PRES_AMPLITUDE` (the directory is created when missing) |
| `/mnt/UDISK/creality/userdata/bed_mesh_cal_loop` | `BED_MESH_CAL_LOOP` (appended) |
| `home_probedata/<temp>C_[XY_][Z_]<date>probedata.csv` | `TEST_REPROBE`, under klippy's working directory |
| `bed_mesh_data/<temp>C_<date>bed_mesh_data.csv` | `TEST_BED_MESH_CAL RUN=1`, rows from the outlier check |
| `apax_data/<date>_CH<n>.txt` | `WAVE_APAX RUN=1` with `prth_msg_show` |

`[prtouch default] sys_pavl` in `printer.cfg`'s SAVE_CONFIG block: `AUTO_APAX IS_SAVE=1`.

## Events, threads and timing

- The two handlers of unsolicited frames, `PrtouchPres._handle_resault` (`READ_PRES`,
  `TEST_PRES_AMPLITUDE`) and `PrtouchApax._handle_resault` (`AUTO_APAX`, `PRES_CHECK`,
  `WAVE_APAX`), run on `nozzle_mcu`'s serial thread, as stock `serialhdl.py` calls response
  handlers: once per frame, about 140-320 frames/s while sampling (decode, "Concurrency and budget
  summary").
- Everything else runs on the reactor; waits are `reactor.pause` steps of 0.025 s (step counters),
  0.05 s (pressure acquisition), 0.1 s (`TEST_PRES`), 2 s (fan settle), 10 s (amplitude test).
  The waits for the MCU have no timeout except the amplitude test's (decode, `wait_moves`,
  `cmd_READ_PRES`, `cmd_TEST_PRES`).
- `SAFE_MOVE_Z STA=1` runs its move from `reactor.register_callback`, under the G-code mutex
  (S `cmd_SAFE_MOVE_Z/probe_up`).
- With `prth_dbg_ippt`, every echoed message also goes out as a UDP datagram
  `<title>$<HH:MM:SS>$<msg>\n` to that host, port 21021 (S `print_msg/udp_*`).

## Stock defects a caller can hit

- `AUTO_APAX` cannot compute at the compiled defaults, and a saved PA is not read back.
- A failed `BED_MESH_CALIBRATE` (non-square or even `probe_count`, empty `PROFILE`) leaves the
  raised limits, the lowered fan and the calibration flag; later plain probes then keep the fan
  lowered.
- `AUTO_APAX RUN_TYPE=2` on unhomed X/Y leaves PA 0, the reduced limits and the nozzle heated.
- APAX reads the extruder speed of one direction, not decoded which, as 0; if it is forward,
  `AUTO_APAX` finds no speed step and sets the old PA plus `oft_rest` without an error.
- `PRTOUCH_PLATFORM_DET` (also via the webhook) drops the active mesh and turns the nozzle
  heater off.
- The precise G28 re-check fails a round whose last try succeeded, and probes one spot three times.
- Repeated failures of the same kind print `Shutdown due to Shutdown due to ...`.
- `chamber_temp_max` above 5 stops klippy; without pressure pins construction fails with an
  `AttributeError`; `prth_max_chps` unset makes the first good-probe test raise `TypeError`.
- `TEST_PRES` and `READ_PRES` wait forever on a sensor that does not answer.
- `TEST_PRTOUCH` sends the extruder position as `E`.

Details and evidence: `notes/issues/prtouch_v3_wrapper.md`.

## Needs live confirmation

1. Every row of the motion table (decode, "G28 and motion emitted by this module"): the commands
   run and their physical effect, including the below-surface wipe moves of `NOZZLE_CLEAR` and
   the platform check.
2. The firmware side of the probe protocol: decoded from the stock images in
   `notes/prtouch_mcu_firmware.md` (switches, thresholds, `is_src`, `sta_swap`, the
   64-sample buffers, the acks); open are that file's "Uncertainties" and the trigger on real
   CS1237 data.
3. The step slots on corexy: what the main board counts and whether `wait_moves` can return while
   a motor still moves.
4. The Z-home recovery's nested probing inside the outer probe session.
5. The regional mesh's per-probe `multi_probe_begin`/`end` and fan changes.
6. Real CS1237 data: rate, noise, the curves `get_bst_time` sees, and APAX's sample needs against
   what the ring keeps.
7. The commands this module runs but does not define: `SET_LIMITS`, `RESTORE_LIMITS`,
   `BOX_GO_TO_EXTRUDE_POS`, `BOX_NOZZLE_CLEAN`, `BOX_MOVE_TO_SAFE_POS`,
   `BED_MESH_CALIBRATE_START_PRINT`.
8. The files on the printer: `/mnt/UDISK/creality/userdata/` and klippy's working directory.
9. The UDP debug datagrams on the printer's network.
10. `master-server`'s use of `platform_board_state_get` and the status keys.
11. Absolute timing on the T113: the frame handlers on `nozzle_mcu`'s serial thread and the time
    per probe.
