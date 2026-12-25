# The settings of the motor boards

You need this page when you want to know what a line `x_controller_...` in `motor_control.cfg` sets. What the boards do is on
[Motors](../../docs/motors.md).

The 77 settings a K2 Plus motor board keeps, read from stock's image `mot2_002_081` (`mot_023` for x, y, z and z1,
`mot_022` for the extruder). The host reads and writes one by its id with command `06` and saves, checks or restores all of
them with `07` (`notes/boards/mot_023.md`, "Parameters"; the host's side is in `notes/protocol/motor_control_wrapper.md`).

The names are stock's, spelling included. What a setting does follows from its name and, where the map traced it, from
the code. None of them was changed on a real board for this table.

- 54 settings have 4 bytes, 23 have 2.
- `R` marks the four that take effect after a restart of the board.
- In flash they lie one after the other in the order of their ids, 262 bytes from the start of the 1 KB area at
  `0x08022C00`. How the board reads them back at its start stands [below](#what-the-board-does-with-them-at-power-on).
- The extruder's board registers the same 77.
- "In RAM" names the object that holds the value and the offset in it, as in the map.

| id | name | type | R | offset in flash | in RAM |
|---:|---|---|---|---|---|
| 0 | `flash_param_version` | `uint16_t` |  | `0x000` | `store+0xc4` |
| 1 | `boot_key` | `uint16_t` |  | `0x002` | `sys+0x28` |
| 2 | `flash_key_write_retries_num` | `uint16_t` |  | `0x004` | `sys+0x30` |
| 3 | `system_startup_delay_ms` | `uint16_t` |  | `0x006` | `sys+0x2a` |
| 4 | `pwm_period_s` | `float` | R | `0x008` | `sys+0x13c` |
| 5 | `task_period_s` | `float` | R | `0x00c` | `sys+0x148` |
| 6 | `use_default_param` | `uint16_t` |  | `0x010` | `sys+0x2c` |
| 7 | `singleturn_control_mode` | `uint16_t` |  | `0x012` | `sys+0x2e` |
| 8 | `elec_angle_calibration_standar_deg` | `float` |  | `0x014` | `sys+0xcc` |
| 9 | `elec_offset` | `float` |  | `0x018` | `sys+0x12c` |
| 10 | `phase_order_invert` | `int16_t` |  | `0x01c` | `sys+0x5a` |
| 11 | `emergency_pin_mode` | `uint16_t` |  | `0x01e` | `sys+0x32` |
| 12 | `stall_mode` | `uint16_t` |  | `0x020` | `sys+0x34` |
| 13 | `stall_cur_A` | `float` |  | `0x022` | `sys+0x130` |
| 14 | `stall_pos_err_rad` | `float` |  | `0x026` | `sys+0x134` |
| 20 | `ud_cal_set` | `float` |  | `0x02a` | `sys+0xc4` |
| 21 | `motion_dir` | `float` |  | `0x02e` | `sys+0xc0` |
| 23 | `encoder_calibtate_official_ud_cal_set` | `float` |  | `0x032` | `sys+0xc8` |
| 25 | `elec_offset_err_deg` | `float` |  | `0x036` | `sys+0xec` |
| 26 | `driver_board_power_supply_V` | `float` |  | `0x03a` | `drv+0x1c` |
| 28 | `driver_board_amp_gain` | `float` |  | `0x03e` | `drv+0x2c` |
| 30 | `driver_board_R_of_current_sample_ohm` | `float` |  | `0x042` | `drv+0x20` |
| 41 | `motor_R` | `float` |  | `0x046` | `motor+0x4` |
| 42 | `motor_L` | `float` |  | `0x04a` | `motor+0x8` |
| 43 | `motor_Ke` | `float` |  | `0x04e` | `motor+0xc` |
| 63 | `mcu_input_pulse_counter_trigger_mode` | `uint16_t` | R | `0x052` | `mcu+0x30` |
| 64 | `mcu_input_pulse_counter_filter_level` | `uint16_t` | R | `0x054` | `mcu+0x2e` |
| 66 | `en_ffd_idiq` | `uint16_t` |  | `0x056` | `ctrl+0x8` |
| 67 | `en_ffd_uduq` | `uint16_t` |  | `0x058` | `ctrl+0xa` |
| 70 | `pos.kp` | `float` |  | `0x05a` | `ctrl+0xfc` |
| 86 | `spd.kp` | `float` |  | `0x05e` | `ctrl+0x1c8` |
| 87 | `spd.ki` | `float` |  | `0x062` | `ctrl+0x1cc` |
| 89 | `spd.kc` | `float` |  | `0x066` | `ctrl+0x1d4` |
| 94 | `spd.fal.en` | `uint16_t` |  | `0x06a` | `ctrl+0x250` |
| 95 | `spd.fal.a` | `float` |  | `0x06c` | `ctrl+0x264` |
| 97 | `spd.fal.zoom` | `float` |  | `0x070` | `ctrl+0x26c` |
| 102 | `cur.kp` | `float` |  | `0x074` | `ctrl+0x294` |
| 103 | `cur.ki` | `float` |  | `0x078` | `ctrl+0x298` |
| 105 | `cur.kc` | `float` |  | `0x07c` | `ctrl+0x2a0` |
| 110 | `cur.fal.en` | `uint16_t` |  | `0x080` | `ctrl+0x31c` |
| 111 | `cur.fal.a` | `float` |  | `0x082` | `ctrl+0x330` |
| 113 | `cur.fal.zoom` | `float` |  | `0x086` | `ctrl+0x338` |
| 116 | `leso.b0k` | `float` |  | `0x08a` | `ctrl+0x484` |
| 117 | `leso.b0` | `float` |  | `0x08e` | `ctrl+0x488` |
| 118 | `leso.z3k` | `float` |  | `0x092` | `ctrl+0x48c` |
| 119 | `leso.wp` | `float` |  | `0x096` | `ctrl+0x490` |
| 120 | `leso.ws` | `float` |  | `0x09a` | `ctrl+0x494` |
| 121 | `leso.wd` | `float` |  | `0x09e` | `ctrl+0x498` |
| 122 | `fwc.en` | `uint16_t` |  | `0x0a2` | `ctrl+0x630` |
| 123 | `fwc.I_max` | `float` |  | `0x0a4` | `ctrl+0x648` |
| 125 | `fwc.phi_e` | `float` |  | `0x0a8` | `ctrl+0x64c` |
| 127 | `fwc.wm_base` | `float` |  | `0x0ac` | `ctrl+0x644` |
| 128 | `iaib_filter.en` | `uint16_t` |  | `0x0b0` | `ctrl+0x6a4` |
| 130 | `iaib_filter.fc` | `float` |  | `0x0b2` | `ctrl+0x6ac` |
| 168 | `flashmg_checksum_restore_en` | `uint16_t` |  | `0x0b6` | `store+0x8` |
| 173 | `protect_en` | `uint16_t` |  | `0x0b8` | `sys+0x3f4` |
| 179 | `protect_peak_overcurrent_A` | `float` |  | `0x0ba` | `sys+0x454` |
| 180 | `protect_continuous_overcurrent_A` | `float` |  | `0x0be` | `sys+0x458` |
| 181 | `protect_continuous_overcurrent_time_s` | `float` |  | `0x0c2` | `sys+0x45c` |
| 182 | `protect_speed_over_limit_rad_s` | `float` |  | `0x0c6` | `sys+0x464` |
| 183 | `protect_speed_over_limit_time_s` | `float` |  | `0x0ca` | `sys+0x468` |
| 187 | `protect_pos_tracking_error_maximum_rad` | `float` |  | `0x0ce` | `sys+0x478` |
| 188 | `protect_pos_tracking_error_time_s` | `float` |  | `0x0d2` | `sys+0x47c` |
| 189 | `protect_power_voltage_min` | `float` |  | `0x0d6` | `sys+0x480` |
| 190 | `protect_mcu_temp_max` | `float` |  | `0x0da` | `sys+0x484` |
| 191 | `protect_err_code_backup` | `uint32_t` |  | `0x0de` | `sys+0x434` |
| 192 | `protect_warning_code_backup` | `uint32_t` |  | `0x0e2` | `sys+0x444` |
| 200 | `step_subdivision` | `uint16_t` |  | `0x0e6` | `sys+0x798` |
| 217 | `zazen_en` | `uint16_t` |  | `0x0e8` | `sys+0x1fc` |
| 218 | `zazen_trigger_time_s` | `float` |  | `0x0ea` | `sys+0x20c` |
| 220 | `zazen_gain_spd_kp` | `float` |  | `0x0ee` | `sys+0x214` |
| 221 | `zazen_gain_spd_ki` | `float` |  | `0x0f2` | `sys+0x218` |
| 222 | `zazen_gain_cur_kp` | `float` |  | `0x0f6` | `sys+0x21c` |
| 223 | `zazen_gain_cur_ki` | `float` |  | `0x0fa` | `sys+0x220` |
| 224 | `flash_key` | `uint16_t` |  | `0x0fe` | `store+0x10` |
| 225 | `flash_checksum` | `uint16_t` |  | `0x100` | `store+0x1e` |
| 227 | `protect_continuous_overcurrent_clear_time_s` | `float` |  | `0x102` | `sys+0x460` |

## Defaults that differ on the extruder's board

| Setting | x, y, z, z1 | extruder |
|---|---|---|
| `stall_pos_err_rad` | 0.012 | 0.015 |
| `ud_cal_set`, `encoder_calibtate_official_ud_cal_set` | 0.15 | 0.06 |
| `zazen_gain_spd_kp` | 0.7 | 0.5 |
| `zazen_gain_spd_ki` | 1.0 | 0.5 |
| `protect_continuous_overcurrent_A` | 4.0 | 2.5 |
| `protect_continuous_overcurrent_time_s` | 1.0 | 6.0 |
| `protect_speed_over_limit_rad_s` | 314.15927 | 104.71976 |
| `protect_pos_tracking_error_maximum_rad` | 0.3 | 999.0 |
| `protect_pos_tracking_error_time_s` | 0.01 | 1.0 |

The extruder's current shunt is 0.02 ohm, the others' 0.05 ohm.

## What the board does with them at power-on

Read in the C written from the image (`0xd93a`), whose functions were compared with stock's, and held against the flash
that stock's program leaves in the emulated printer.

1. **Is anything saved?** It reads `flash_key` up to five times, 10 ms apart. If it is never `0x5b25`, as on an empty
   chip, the board saves all its defaults and goes on with them.
2. **From this version?** `flash_param_version` has to be `0x024b`. Another number resets everything to the defaults. If
   the upper byte is the same, the calibration (ids 9, 10 and 25) is kept.
3. **Reset asked for?** With `use_default_param` other than 0 the same reset follows. Command `07 01` sets it.
4. **Else all 77 values are loaded** from flash into RAM.
5. **The device record** lies in the page before, at `0x08022B00`: a mark (`0x5a5a`), the calibration once more, the board's
   id and a checksum, which is tested here. A good record supplies the id, and the calibration when the loaded one is
   not valid. When the record is missing or damaged and the calibration is valid, the board **writes a new record**, with interrupts off. So
   the first start of such a board is not read-only.

**The checksum of the settings is not tested at power-on.** The test hangs on `flashmg_checksum_restore_en`, which is
still 0 when it is asked, because the saved value is loaded later ([motor firmware](../issues/motor_control_wrapper.md)). Command
`07 02` tests it.

## What Klipper's writes change

Nothing for good. `06 01` changes the value in RAM and `06 03` applies it; neither writes flash. Only `07 01`, `07 03`,
the calibrations, `0c 01` to `0c 04` and `12 01` do, and Klipper's start sends none of them. So:

- After every power-on the board has its own values back, and Klipper finds and writes the same differences again.
- After a restart of Klipper alone the board still has what was written before.
- A value set in `printer.cfg` holds as long as Klipper sets it. A board in another machine has its saved values.

Shown in the emulated printer: the settings area of all five boards is the same before and after a whole start of
stock's Klipper. The logs of 26 starts of a printer agree.
