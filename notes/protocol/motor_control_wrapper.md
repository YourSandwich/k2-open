# Closed-loop motor control (`motor_control_wrapper`)

You need this page when you replace `motor_control_wrapper` or write a host of your own for the motor boards. Begin with
[Motors](../../docs/motors.md).

How the stock K2 Plus host (firmware `1.1.8.0`) drives the closed-loop motor boards of the x, y, z,
z1 and extruder motors: configuration, the motor-bus protocol as this module uses it, the G-code
commands and webhooks, the bring-up on `klippy:ready`, motor errors, and the safety-relevant
behaviour. Source of truth: the closed `extras/motor_control_wrapper.cpython-39.so`.

Everything here is confirmed off-hardware unless it is listed under "Needs live confirmation". "decode" refers
to `notes/motor_control_wrapper.decode.md`; "S `<name>`" to a scenario of
`tests/klipper/motor_control_wrapper_scenarios.py` whose stock record is in
`tests/recorded/motor_control_wrapper.drive.txt`; "surface" to `notes/motor_control_wrapper.surface.md` and its
`init*.txt` captures. The RS485 transport below this module is `notes/protocol/serial_485_wrapper.md`. Stock
defects are listed in `notes/issues/motor_control_wrapper.md`; the ones a caller can hit are summarised below.

**Motion.** Every path that moves an axis, drives a step, dir or enable pin, or changes a motor board's state was
decoded and driven against recording stubs only. This document says what stock sends and when. Whether the hardware
then does what the names suggest needs live confirmation for every such path (section "Motion and safety").

The file is byte-identical in `1.1.7.0` and `1.1.8.0`, so what was recorded on either holds for both.

## Configuration

The stock board's values, from `config/F008_CR0CN240319C13/motor_control.cfg:8-25` (comments
left out; a printer in use had the same values):

```
[motor_control]
overcurrent_switch: 0
switch: 1
retries: 4
cut_pos_offset: 0.4
motor_closed_loop: x,y,z,z1,e
motor_x_dir: PB9,0
motor_x_step: PB10,0
motor_x_stall: PB11
motor_y_dir: !PB7,0
motor_y_step: PB8,0
motor_y_stall: PB12
motor_z_dir: PB5,0
motor_z_step: PB6,1
motor_z_stall: PB13
motor_z1_dir: PA1,1
motor_z1_step: PB15,1
motor_z1_stall: PA10
motor_e_stall: nozzle_mcu:PB12
x_controller_pos_loop_pid_param_kp: ...    # per-motor tuning values, lines 45-328
```

| Key | Type | Default | Notes |
|-----|------|---------|-------|
| `switch` | int | required | `1` runs the motor bring-up (below); any other value skips it and leaves `motor_ready` true |
| `motor_closed_loop` | list | `[]` | motor names, read in the order given; `x y z z1 e` are known; another name is ignored unless it matches a method (below) |
| `motor_<m>_dir`, `motor_<m>_step` | `pin,level` | required for each listed `x y z z1` | each pin claimed as a `digital_out`; the level is used by the bring-up |
| `motor_<m>_stall` | pin | required for each listed motor | registered as a button (stall input) |
| `overcurrent_switch` | int | `0` | non-zero enables the extruder overcurrent statistics |
| `retries` | int | `4` | bounds the bring-up's discovery loop |
| `cut_pos_offset` | float | `0.4` | added to the detected cutter position |
| `<m>_<parameter>` | Python expression | the compiled value | one per motor parameter (section "Motor parameters") |

Evidence: `init.txt`, `init.switch-0.txt`, `init.motor_closed_loop-x,y,z,z1,e.txt` and the gate
tree in the surface; decode, `__init__`, `motor_x_init`, `motor_e_init`, `button_stall_pin_init`.

- The section also needs `[stepper_x] position_min` and `[stepper_y] position_min`, read with
  `config.getsection(..).getfloat('position_min')` and no default (`key335` without them).
- `[box]` must be loaded first: construction calls `lookup_object('box')` with no default. On
  the stock board `printer.cfg:13` includes `box.cfg` before `motor_control.cfg` (surface).
- Each listed name `n` is set up by the method `motor_<n>_init` if one exists. A name such as
  `pin`, `config_params`, `sys_param` or `extruder_sys_param` therefore calls an unrelated method
  and fails construction with `TypeError` (decode, `motor_init`).
- `switch: 0` with a non-empty `motor_closed_loop` fails during construction with
  `AttributeError: 'Motor_Control' object has no attribute 'motor_x_stall'`, so klippy does not
  start (`notes/motor_control_wrapper.surface.md`, "Gate tree").
- The stall pins of the stock board are `PB11`, `PB12`, `PB13`, `PA10` on `mcu` and `PB12` on
  `nozzle_mcu` (S `button_stall_pin_init/stock_list`).
- The dir and step pins are the steppers' own, shared through `[duplicate_pin_override]`
  (`printer.cfg:231-232`), and crossed: motor x uses `[stepper_y]`'s `PB10`/`PB9`, motor y
  `[stepper_x]`'s `PB8`/`!PB7` (decode, `motor_x_init`).
- Other modules read the same section: `toolhead.py:207-208` registers `set_motor_pin` for
  `klippy:ready` when `switch` is `1`, and `auto_addr_wrapper.py:178-181`,
  `filament_rack_wrapper`, `force_move.py:117-118`, `homing_override.py:22-23` and
  `virtual_sdcard.py:540-541` branch on it (surface, consumers).

## Construction

`Motor_Control(config)` (decode, `__init__`; `init.txt` has every call in order):

- With `switch: 1`: the 13 pin attributes `motor_{x,y,z,z1}_{dir,step,stall}` and
  `motor_e_stall` are set to `None`, then each listed motor's pins are set up and its parameter
  table is built (`motor_init`). `motor_ready` starts `False`.
- Registers the 23 G-code commands (section "G-code commands"), `klippy:ready` -> `find_objs`
  (which looks up `toolhead`), and the events `motor_control:extruder_motor_err_state` and
  `motor_control:extruder_motor_err_clear` (both sent by the extruder stall handler, below).
- Loads `buttons` and registers each listed motor's stall pin (section "Motor errors").
- Claims `!PA9` as a `digital_out` with `setup_max_duration(0.0)`: `enable_pin_pa9`, the pin
  `force_stop` drives (below).
- Creates an oid on `nozzle_mcu` and adds `config_transparent oid=<oid>` to its configuration
  (S `_build_config/connect`).
- Registers five webhooks: `force_stop`, `motor_err_detail_data`, `motor_dev_uuid`,
  `motor_cut_detail_data`, `motor_param_modifi_data` (section "Webhooks").

Attributes other stock modules use: `is_ready` (read by `force_move`, `homing_override`,
`virtual_sdcard`), `is_homing` (written `False` by `homing.py:468-470`), `motor_error_code`
(read by `homing.py:511-512`) (surface, consumers).

## Status: `get_status(eventtime)`

| Key | Value |
|-----|-------|
| `motor_ready` | `is_ready`: with `switch: 1` `False` until the bring-up has run, then `True`, or `False` again when no motor answered (klippy then shuts down); `True` with `switch: 0` |
| `is_homing` | `is_homing`, set and cleared by `MOTOR_STALL_MODE` |
| `cut` | `{'state': bool(box.box_action.cut.cut_present), 'pos_x': box.box_action.boxcfg.cut_pos_x}`, read from `box` on every call |
| `dev_uuid` | `{'x': [], 'y': [], 'z': [], 'z1': [], 'e': []}`, each filled with an 8-byte tuple by the `motor_dev_uuid` webhook |

Evidence: decode, `get_status`; S `get_status/stock_default` (`'pos_x': -6.5`, box's compiled
default), `/owner_save_config` (`-7.4`), `/cut_present_stock_default`. `master-server` reads
`motor_ready` and `dev_uuid` (surface, consumers).

## The motor bus

### Addresses and commands

Motor addresses are `Motor_Addr`: `'0'`..`'8'` are `0x80`..`0x88`, `'9'` is `0xff`
(broadcast). Motor numbers 1-5 map to addresses `0x81`-`0x85` (`MOTOR_NUM_TO_IO_ADDR`) and to the
names `x y z z1 e` (`MOTOR_NUM_TO_NAME`). Command bytes are `Motor_cmd`:

| Name | Byte | Name | Byte |
|------|------|------|------|
| `reboot` | `01` | `protection` | `0c` |
| `encoder_calibrate_official` | `03` | `systemid` | `0d` |
| `elec_offset_calibrate` | `04` | `read485_addr`, `set485_addr` | `0e` |
| `control` | `05` | `version` | `0f` |
| `sys_param` | `06` | `stall_mode` | `11` |
| `flash_param` | `07` | `dev_uuid` | `12` |
| `get` | `08` | `err_detail_data` | `13` |
| `boot` | `0b` | `cut_detail_data` | `14` |
| `pos_data_sample` | `15` | `spd_data_sample` | `16` |

Evidence: `motor_control_wrapper.surface.txt:14-15`; decode, module level.

### Motors 1-4: through `box`

Every frame to x, y, z or z1 goes out as `box.box_action.motor_send_data(addr, cmd, timeout,
state=b'\x00', data=b'', retries_en=True)`, `box_wrapper`'s sender on its `serial_485` bus
(`/dev/ttyS5` on the stock board). That method (decode, transport, from `box_wrapper`'s blob):

- builds `ADDR LEN STATE CMD DATA..` with `LEN = len(cmd) + len(data) + 2`;
- hands it to `serial_485`'s `cmd_send_data_with_response`, which adds the head `0xF7` and the
  CRC and waits for the reply (`notes/protocol/serial_485_wrapper.md`);
- answers `data_send:<frame> recv_result:<reply>` on the G-code console for every exchange;
- returns the reply frame, from `0xF7` through the CRC, or `b''` when nothing answered.

This module reads the reply's data as `result[5:5 + LEN - 3]`. All its calls pass
`retries_en=False`: one send, then a wait of `timeout`, or 1 s when `timeout` is `TIMEOUT_MAX`
(3600, imported from `box_wrapper`). `box`'s bus object is set by `box`'s own `klippy:ready`
handler, so a motor frame before that raises `AttributeError` (decode, transport).

Example: `MOTOR_READ_ADDR NUM=1` calls `motor_send_data(b'\x81', b'\x0e', 0.05, data=b'\x02',
retries_en=False)`, which is `81 04 00 0e 02` on the bus, the frames the live boot shows to
`0x81`-`0x84` (decode, `motor_read485_addr`).

### The extruder (motor 5): through the nozzle MCU

Frames to the extruder board are built whole, head and CRC included, and passed through the
nozzle MCU:

- `data_pack(addr, cmd, data)` returns `f7 <addr> <len> 00 <cmd> <data..> <crc>` from
  `auto_addr_wrapper`'s `data_pack` (`auto_addr_wrapper.py:453-457`, `:298-313`). S
  `data_pack/reboot_e`: `f7 85 04 00 01 00 4d`.
- `data_pack_extruder(addr, cmd, data, id_params_type)` does the same for parameter writes: a
  `float` value goes out as 4 bytes `struct.pack('f')`; `uint16_t`/`int16_t` as 2 bytes
  little-endian and `uint32_t`/`int32_t` as 4 bytes big-endian, but only for values 0-255 (a
  larger value raises `ValueError`, a stock defect); the CRC is recomputed with
  `msgblock_485_crc8` (decode, `data_pack_extruder`; S `motor_sys_param/extruder_*`).
- The frame is sent as `transparent_send oid=%c write=%*s timeout_ms=%u` and answered by
  `transparent_response oid=%c read=%*s`. The command object is created with
  `extruder_transparent=True`, so stock klippy sends it once and waits up to 60 s for the
  response, then raises `key294` "ExtruderRetryAsyncCommand Timeout on wait for '<oid>'
  response" (`mcu.py:493-524`, `:539-540`; decode, transport). Every extruder exchange can
  therefore block its caller for up to 60 s.
- On this bus the extruder board is addressed as `0x81`: the protection queries and the stall
  mode use `Motor_Addr['1']`, and the `EXTRUDER=1` commands take the address from `NUM`, with a
  default of 0 (`0x80`) (decode, `extruder_motor_err_state_query`, `set_e_stall_mode`, the
  extruder twins). `MOTOR_READ_ADDR NUM=1 EXTRUDER=1` sends `f7 81 04 00 0e 02 80`, the frame a
  motor board image answers with `f7 81 04 00 0e 81 00` (board firmware, emulated;
  decode, `set_motor_pin`). Which firmware the extruder board runs is not established.
- The reply data is `read[:-1]`, parsed like the box reply.
- `cmd_transparent_send` is created only by the bring-up (`set_motor_pin`) and by
  `TRANSPARENT_SEND`. Until then it is `None`, and an extruder command fails with
  `AttributeError` (decode, `__init__`).

`timeout_ms` is the MCU's own wait: `TIMEOUT_SHORT_TIME_MS` (50), `TIMEOUT_LONG_TIME_MS` (2000)
or `TIMEOUT_LONGER_TIME_MS` (60000) by command (section "G-code commands").

## Motor parameters

### System and flash parameters

`MOTOR_SYS_PARAM` (command `06`) and `MOTOR_FLASH_PARAM` (command `07`) select the operation with
`DATA`, the parameter with `ID` (one byte) and the value with `PARAMS` / `PARAMS_TYPE`:

| `DATA` | flash (`07`) | sys (`06`) |
|--------|--------------|------------|
| 1 | `01` | write: `01 <id> <value>` |
| 2 | `02` | read: `02 <id>` |
| 3 | `03 00` | update: `03` |
| 4 | `04 00` | `04` |
| 5 | write: `05 <id> <value>` | `05` |
| 6 | read: `06 <id>` | `06` |
| 7-10 | `<DATA>` alone | `<DATA>` alone |

Value encodings: `float` `struct.pack('f')`, `uint16_t` `'<H'`, `int16_t` `'<h'`, `uint32_t` and
`int32_t` both `'>I'` (big-endian unsigned, so a negative `int32_t` raises `struct.error`). The
read reply's data is unpacked the same way; a one-byte reply is mishandled (it becomes a list,
then `TypeError` or a logged warning). Evidence: decode, `_motor_flash_param`,
`_motor_sys_param`, `result_to_value`; S `motor_flash_param/*`, `motor_sys_param/*`,
`result_to_value/*`. The meaning of the operations comes from stock's reply texts (`写入` write,
`读取` read, `更新` update); the meaning of the other values is not known.

### The parameter table

With `switch: 1`, construction builds `motor_params_table[<motor>][<key>]` for each listed motor:
227 entries per motor (1135 on the stock board), each a `MotorFlashParam` with `value_id`,
`value`, `value_type`, `tolerance` (`1e-06`), `configurable`, `min_value`, `max_value`, `scope`,
`reference_value` and `override` (decode, `motor_init`; the full table is the surface capture
`init.motor_closed_loop-x,y,z,z1,e.txt`).

- For each motor and key, the config option `<motor>_<key>` (for example
  `x_controller_pos_loop_pid_param_kp`) replaces the compiled value. The result goes through
  `eval(str(value))`: `2*3` gives `6`, `100` gives the `int` 100, `len(Motor_Addr)` gives `10`
  (a module-level name), and an undefined name stops construction with `NameError` (decode,
  `motor_init`; surface). The values are arbitrary Python expressions from the config file, a
  stock security defect.
- `override` is set when the option is present, and always for value ids 9, 10 and 25; those
  three get the value `None` when the config does not set them.
- `MotorFlashParam` checks two argument types: `value_type` must be `None` or exactly a `str`,
  and `tolerance` is converted to a `float` (S `motor_init.MotorFlashParam.__init__/*`;
  stock never passes either from the table).

### Boot-time verification: `verify_sys_param`

Run by the bring-up and by `MOTOR_VERIFY_SYS_PARAM` (decode, `verify_sys_param`):

1. For each motor whose `motor_<name>_stall` is set, in the order `x y z z1 e`, and each table
   entry that is both `configurable` and `override`: read it (`06 02 <id>`, `TIMEOUT_MAX`: one
   send, a 1 s wait), up to 3 times until a reply comes.
2. Value ids 9, 10 and 25 are only read and logged. Any other value outside `tolerance` of the
   configured value (`math.isclose(read, value, abs_tol=tolerance)`) is recorded in
   `_param_modifi_data[<motor>]` and written (`06 01 <id> <value>`), up to 3 times until a reply
   comes. The reply's value is logged, not compared with what was written.
3. After each motor: `06 03` ("Updata param" in the log), whether or not anything was read.

The board keeps what it is told in RAM only, so this repeats after every power-on
([what Klipper's writes change](motor_parameters.md#what-klippers-writes-change)). The extruder's board is asked at an address
where it does not sit, so it is never checked ([issues](../issues/motor_control_wrapper.md)).

Frames go to `0x81`-`0x85`, all on `box`'s bus, the extruder included. With the stock board's
config and no board answering, that is 200 frames (48 reads + 1 update for x and for y, 45 + 1 for
z and z1, 9 + 1 for e), about 49 s for x and 200 s in all, which matches the live boot (S
`verify_sys_param/stock_board_no_boards`). The records are what the
`motor_param_modifi_data` webhook returns (section "Webhooks").

## Bring-up on `klippy:ready`: `set_motor_pin`

With `switch: 1`, stock `toolhead.py:207-208` registers `set_motor_pin` for `klippy:ready`.
It runs once per start, in this order (decode, `set_motor_pin`; S
`set_motor_pin/stock_board_no_boards`, `/x_board_answers`):

1. Creates the extruder transport (`cmd_transparent_send`, above).
2. Strap levels: each listed motor's dir and step pins are set to the level in the config's
   second field (`set_motor_pin_dir`), through `toolhead.register_lookahead_callback`, then
   `M400`.
3. Pin check (`check_motor_pin_io`): each of those pins is read with the main MCU's
   `query_gpio_status`, on the oid of `stepper_z`'s first stepper. A non-inverted pin that reads
   wrong is set again up to 3 times (with `M400` and a 0.2 s pause each); after that, `key799`
   "Motor set pin init io status error", a 5 s pause and `RuntimeError`. An inverted pin (`!`)
   counts as correct whatever it reads. Then `initial set_pin_io done`.
4. Discovery, up to `retries` rounds (4 on the stock board), after a 0.2 s pause. Each round:
   - `MOTOR_SET_ADDR NUM=9` on box's bus (`ff 04 00 0e 01`, 0.05 s) and with `EXTRUDER` through
     the nozzle MCU (`f7 ff 04 00 0e 01 89`), `broadcast retries:<n>`, a 0.1 s pause;
   - `MOTOR_READ_ADDR` for each listed motor: x, y, z, z1 at `0x81`-`0x84` on box's bus (a 0.05 s
     pause and a 0.05 s wait each), e at `0x81` through the nozzle MCU;
   - if every listed motor answered: `All motors are normal`, stall mode 2 for z and z1
     (`11 02`, up to 3 tries; `key801` and `RuntimeError` when a board does not confirm) and for
     e (`key802`, no exception), `MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11`,
     `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`, and the rounds end;
   - otherwise a 1 s pause and the next round.
   An exception inside the rounds is logged and ends them.
5. Restore: `set_motor_pin_normal` three times, 0.1 s apart, drives every pin back to `0` (`1`
   for an inverted pin whose configured level is 0, so the physical level is low), `M400`, and
   the pin check again (`check_motor_pin_io_restore`, `key800` on failure; it compares with 0
   and resends only non-inverted pins). Then `restore set_pin_io done` and a 1 s pause.
6. `verify_sys_param` (above), whether or not the motors answered.
7. `motor_ready` becomes `True` and the event `auto_addr:start` is sent, which starts
   `auto_addr_wrapper` (`auto_addr_wrapper.py:178-181`).
8. If all `retries` rounds ran without every motor answering (an exception that ended the
   rounds early skips this step): `motor_ready` is `False` again, `_respond_error` with `key798`
   "Motor connection failed, exceeding maximum retry count" and the missing motors, a 5 s pause,
   `printer.invoke_shutdown(msg)` and a `command_error`.

An exception out of this handler (`key798`, or the `RuntimeError` of `key799`, `key800`,
`key801`) reaches stock `klippy.py:259-262`, which shuts klippy down. So a printer whose motor
boards do not answer shuts down about 5 s after `key798`, after the full verification (about
200 s on the stock board); a printer whose motors answer stays ready. The live boot without
motor boards shows the four rounds and the same `key798` (decode, `set_motor_pin`).

`key798` names the motors from a literal table `{'1': 'x', '2': 'y', '3': 'z1', '4': 'z2', '5':
'e'}`: motor z is reported as `z1` and motor z1 as `z2`. The list is formatted with `%s`, so the
message is not valid JSON: with no board answering, its values read `['x', 'y', 'z1', 'z2', 'e']`.

During the broadcast, `set_motor_pin_dir` holds x at dir 0 / step 0, y at 1 / 0 (`!PB7` at
level 0 is physically high), z at 0 / 1 and z1 at 1 / 1. A motor board takes its address as
`0x81 + (PB4 << 1 | PB8)` from two strap inputs when it receives `0e 01` (board firmware,
emulated; real strap wiring not checked on a printer). Which host pin reaches which strap input is
not established.

## G-code commands

Parameters are checked first by shared validators: `NUM` must be 0-9, `DATA` 0-15, `ID`
0-511, `PARAMS_TYPE` one of `float int16_t int32_t uint16_t uint32_t` (case-sensitive), and
`PARAMS` present; otherwise the command answers `NUM:<n> must be in [...]` (or the matching
text) and does nothing. Creality's `gcmd.get_int` returns `None` instead of raising on a parse
or range error (`notes/klippy_stock_core.md` 1), so `NUM=11` or `NUM=x` get the same
answer (decode, validators; S `validate_*/*`).

Most handlers then read `NUM` and `DATA` again with their own ranges. `NUM` is read with
`minval=1` (except by `MOTOR_CLEAR_ERR_WARN_CODE`), so `NUM=0` passes the validator and sends
nothing. A `DATA` the validator admits but the handler's range does not (`DATA=0`, or above the
handler's maximum) becomes `None` and raises `TypeError` out of the handler, which stock
`gcode.py:341-344` turns into a klippy shutdown; `MOTOR_SYS_PARAM` catches it and logs a warning
(decode, per command; `notes/issues/motor_control_wrapper.md`).

`EXTRUDER=<any non-empty value>`, `EXTRUDER=0` included, sends the extruder version of the
command through the nozzle MCU (section "The motor bus"), with `NUM` defaulting to 0 (`0x80`).
`MOTOR_FLASH_PARAM` and `MOTOR_SYS_PARAM` do so only when `motor_e_stall` is set.

| Command | Parameters | Motors 1-4: frame, wait | Extruder `timeout_ms` | Reply |
|---------|-----------|--------------------------|----------------------|-------|
| `MOTOR_READ_ADDR` | `NUM` | `0e 02`, 0.05 s | 2000 | `get motor addr:<data>` |
| `MOTOR_SET_ADDR` | `NUM` (9 is the broadcast `ff`) | `0e 01`, 0.05 s | 2000 | box's echo |
| `MOTOR_REBOOT` | `NUM` | `01 00`, 1 s | 50 | box's echo |
| `MOTOR_BOOT` | `NUM` | `0b 00`, 1 s | 50 | box's echo |
| `MOTOR_ENCODER_CALIBRATE_OFFICIAL` | `NUM` | `03 00`, 60 s | 60000 | status byte: 12 success, 0 not run, 4 running, 8 failed |
| `MOTOR_ELEC_OFFSET_CALIBRATE` | `NUM` | `04 00`, 60 s | 60000 | status byte 1 success / 0 failed, then two `'<f'` values (maximum deviation in degrees, mean in pulses) |
| `MOTOR_ELEC_OFFSET_CALIBRATE_ALL` | none | runs `MOTOR_ELEC_OFFSET_CALIBRATE NUM=1` .. `NUM=4` | | |
| `MOTOR_CONTROL` | `NUM`, `DATA` 1-12 | `05 <DATA>`, 0.05 s | 50 | `DATA=4`: three status bytes (EN pin, controller, PWM) |
| `MOTOR_GET` | `NUM`, `DATA` 1-12 | `08 <DATA>`, 1 s | 50 | the value, `'<f'` for `DATA` 1-10, `'<I'` for 11-12 |
| `MOTOR_VERSION` | `NUM`, `DATA` 0-10 | `0f 00`, 1 s | 50 | 12 bytes: firmware `a.b.c.d`, then command-system, protection, flash-parameter and logger versions; `DATA` 0 shows all, 1-5 one |
| `MOTOR_M_UUID` | `NUM`, `DATA` | `12 <DATA>`, 1 s | (a version query) | the UUID bytes, but the console line shows a literal `%s` |
| `MOTOR_FLASH_PARAM` | `NUM`, `DATA` 1-10, `ID`, `PARAMS`, `PARAMS_TYPE` | `07 ..`, 1 s | 8000 | section "Motor parameters" |
| `MOTOR_SYS_PARAM` | as above | `06 ..`, 1 s | 8000 | section "Motor parameters" |
| `MOTOR_VERIFY_SYS_PARAM` | none | the boot-time verification | | |
| `MOTOR_STALL_MODE` | `DATA` 1-10 | `11 <DATA>` to x and y only, 0.05 s | | `DATA=1` sets `is_homing`; `DATA=2` clears it after two 0.05 s pauses |
| `MOTOR_AUTO_CHECK_PROTECTION` | `NUM`, `DATA` 1-12 | `0c <DATA>`, 1 s, up to 3 tries | 50 | new error and warning codes (section "Motor errors"); no action |
| `MOTOR_CHECK_PROTECTION_AFTER_HOME` | `DATA` 1-12 | `0c <DATA>` to each listed motor, 0.05 s | 50 | on a new error: section "Motion and safety" |
| `MOTOR_CLEAR_ERR_WARN_CODE` | `NUM`, `DATA` 1-10 | `0c <DATA>` to each listed x, y, z, z1, 0.05 s and a 0.05 s pause | 50 (`0c 05`, with `NUM=0`) | forgets the stored codes |
| `MOTOR_CHECK_CUT_POS` | none | section "Motion and safety" | | |
| `MOTOR_READ_ALL_PIN_IO` | none | `query_gpio_status` of the 8 dir and step pins | | `get pin:<pin> status:<reply>` |
| `MOTOR_READ_PIN_IO` | `PIN` | one `query_gpio_status` | | the reply |
| `TRANSPARENT_SEND` | `DATA` (hex) | the bytes as given, through the nozzle MCU | 2000 | both replies |
| `MOTOR_EXTRUDER_RETRY_PROCESS` | none | section "Motion and safety" | | |

Evidence: decode, each handler and its `motor_extruder_*` twin; S `<handler>/*` and
`<handler>/extruder_*`; the extruder `timeout_ms` values are from S (decode, extruder twins).
Details a caller can hit:

- `MOTOR_CLEAR_ERR_WARN_CODE` always clears every listed x, y, z and z1; `NUM` only decides
  whether the extruder is cleared too (`NUM=0`). Stock sends `NUM=0 DATA=5` (S
  `motor_clear_err_warn_code/num_0`, `/num_2`).
- `MOTOR_STALL_MODE` switches the stall mode of x and y only. `homing.py:137` sends `DATA=2`;
  the board's `sensorless.cfg:144-145`, `:209-211` also run it (surface, consumers). With `DATA`
  missing the validator stops it, so its compiled default 2 never applies.
- `MOTOR_VERSION ... EXTRUDER=1` reports the full version whatever `DATA` says, and
  `MOTOR_M_UUID ... EXTRUDER=1` sends a version query (S `motor_version/extruder_reply`,
  `motor_uuid/extruder_version_query`).
- `MOTOR_GET ... EXTRUDER=1` stores the value in `_stats_motor_get_value` (statistics, below).
- `TRANSPARENT_SEND` without `DATA` sends an empty write; a `DATA` that is not hex raises
  `ValueError` outside the command's `try`, a klippy shutdown (S `transparent_send_gcmd/*`).
- A `key294` timeout on an extruder command is logged (S
  `motor_encoder_calibrate_official/extruder_timeout`, `transparent_send_gcmd/timeout`).

## Motor errors

### Reports

A protection reply (`0c 0b`) carries 32 error bits and then the warning bits, each byte read
lowest bit first. Error bit `i` is `motor_error_dict[str(i)]`, warning bit `i`
`motor_warning_dict[str(i)]`:

| Bit | Error | Bit | Warning |
|-----|-------|-----|---------|
| 0 | `key781` ENCODER_MUTATION | 0 | `key795` COMMUNICATION_ERR |
| 1 | `key782` ENCODER_READ_ERR | 1 | `key796` MOTOR_POWER_SUPPLY_TOO_LOW |
| 2 | `key783` SOFTWARE_PEAK_CURRENTOVER_LIMIT | 2 | `key797` MCU_OVER_HEATING |
| 3 | `key784` SOFTWARE_CONTINUE_CURRENT_OVER_LIMIT | | |
| 4 | `key785` HARDWARE_CURRENT_OVER_LIMIT | | |
| 5 | `key786` SPEED_FDB_CONTINUE_OVER_LIMIT | | |
| 6 | `key787` POS_FDB_OVER_LIMIT | | |
| 7 | `key788` POS_CMD_MUTATION | | |
| 8 | `key789` EXCESSIVE_POS_TRACKING_ERROR | | |
| 9 | `key790` MOTOR_CHECK_ValueAbnormal | | |
| 10 | `key791` MOTOR_CHECK_UnStable | | |
| 11 | `key792` MOTOR_CHECK_MotorPhaseNotConnected | | |
| 12 | `key793` MOTOR_CHECK_MotorPhaseResistanceDifferent | | |
| 13 | `key794` MOTOR_CHECK_OtherErr | | |

The names are `ERR_NUM_<name>` in `motor_control_wrapper.surface.txt:18-19`. Each set bit is
reported as `_respond_error('{"code":"<key>", "msg":"error_code <text>", "values":["<motor>"]}')`
(`warning_code` for warnings), with the motor named from the same literal table as `key798` (z
as `z1`, z1 as `z2`). A code string already stored in `motor_error_code[<num>]` or
`motor_warning_code[<num>]` is not reported again, until `MOTOR_CLEAR_ERR_WARN_CODE` forgets it.
An error bit above 13 has no entry and raises `TypeError` (decode, motor errors; S
`check_protection_code/x_error_bit_14`).

### Stall inputs of x, y, z, z1

Each listed motor's stall pin is a `buttons` input (decode, stall pins; S `_button_handler_*`).
On a press (`state` true) while `motor_ready`: x and y call `check_protection_code` unless
`is_homing`; z and z1 call it regardless of `is_homing`. A release does nothing.

`check_protection_code(<num>)` (decode; S `check_protection_code/*`):

- While a cutter check runs (`is_check_cut_pos_start`), it only sets `cut_state` and returns:
  that is how the check detects the cutter.
- Otherwise it queries the motor (`0c 0b`, 0.05 s) and reports new codes as above.
- On a new error it disables and stops the machine (section "Motion and safety").

`MOTOR_CHECK_PROTECTION_AFTER_HOME` (run by `homing.py:79-80` with `DATA=11`) queries every
listed motor the same way and reacts to a new error with a smaller sequence (same section).

### The extruder's stall input

(decode, `_button_handler_e`, `extruder_motor_err_state_query`, `extruder_motor_err_clear`,
`extruder_motor_retry`; S of the same names)

- Every edge answers `extruder stall state:<state>` on the console.
- Press while `motor_ready`: the event `motor_control:extruder_motor_err_state`, whose handler
  queries the extruder (`0c 0b` to `0x81` through the nozzle MCU, 50 ms). A new error sends
  `box:handle_motor_extruder_error` and is reported on the console, except when an auto-retry
  is possible (next item).
- Release while `motor_ready`: if `auto_retry` is set, a print is running, `box` is idle
  (`Tn_action_flag` is `False`) and `filament_rack` reports a spool type, the module schedules
  `MOTOR_EXTRUDER_RETRY_PROCESS` (section "Motion and safety") and clears `auto_retry` until that
  command ends. Otherwise it waits while a retry is still running (0.2 s steps, ended only by the
  retry finishing or a shutdown), then sends `motor_control:extruder_motor_err_clear`, whose
  handler pauses a running print (`PAUSE`, `M400`), disables the extruder stepper
  (`SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0`) and clears the codes
  (`MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5`).

## Webhooks

| Endpoint | Request | Motor frames | Response |
|----------|---------|--------------|----------|
| `force_stop` | none | none: drives `!PA9` (section "Motion and safety") | `{'result': 'success'}` |
| `motor_dev_uuid` | `num`: a list of motor numbers, default 1-4 | `12 02` per motor, 1 s | `{'dev_uuid': {...}}`; each answering motor's entry becomes an 8-byte tuple |
| `motor_err_detail_data` | `num`, `code` (default 0) | `13 02`, then `15 02` and `16 02` (position and speed samples), 1 s each | a 66-byte detail block decoded to named fields, the union for its `err_code` (`ERR_CODE_TO_UNION`), the samples, and `code` |
| `motor_cut_detail_data` | `num`, `code` | `14 02`, then `08` with 5, 6, 7, 8 (`pos_fdb`, `spd_fdb`, `id_fdb`, `iq_fdb`), 1 s each | a 70-byte detail block decoded to named fields, the four values, and `code` |
| `motor_param_modifi_data` | none | none | the out-of-tolerance records of the last verification, by motor; nothing when there are none |

Evidence: decode, `web_force_stop`, `motor_dev_uuid`, `motor_err_detail_data`,
`_motor_pos_spd_sample_data`, `motor_cut_detail_data`, `_motor_no_cut_detail_data`,
`__init__.<lambda>`; S of the same names. The field names and formats are in the decode.

- `motor_err_detail_data` sends nothing when `num` is missing, when the motor does not answer,
  or when the `err_code` has no union entry.
- A short detail block or union, or a sample query that gets no answer, raises out of the
  handler; stock `webhooks.py:276-281` then calls `invoke_shutdown`. So a malformed or missing
  motor reply to these requests shuts klippy down (S `motor_err_detail_data/short_reply`,
  `/union_short`, `/sample_no_answer`, `motor_cut_detail_data/short_reply`).
- Clients: `master-server` names the four `motor_*` endpoints (`notes/userland.md:102`).
  No binary in the rootfs names `force_stop`.

## Motion and safety

Every row needs live confirmation. Evidence: decode, "G28 and motion G-code emitted by this
module" and the **WALL** bullets; S as named.

| Emission | Trigger | S |
|----------|---------|---|
| `G28 X Y`, then `BED_MESH_CLEAR` | `MOTOR_CHECK_CUT_POS` when `homed_axes` lacks `xy` | `motor_check_cut_pos/not_homed` |
| `SET_VELOCITY_LIMIT ACCEL=25000 ACCEL_TO_DECEL=25000`, later the saved values | every cutter check past the filament and cutter tests | `motor_check_cut_pos/cutter_at_minus_7` |
| `manual_move`: Y to `pre_cut_pos_y` at 133.3 mm/s, X to `pre_cut_cal_pos_x` at 83.3 mm/s, X probes 0.1 mm further each (up to 99) at 100 mm/s with X 50 after each miss, X 200 on detection | same | `/cutter_at_minus_7`, `/cutter_not_reached` |
| `configfile.set('box', 'cut_pos_x', ..)` and `CXSAVE_CONFIG` | the X stall during a probe, in range or not | `/cutter_at_minus_7`, `/out_of_range` |
| `MOTOR_CONTROL NUM=1..4 DATA=1` and the extruder; `toolhead._handle_shutdown()`; `force_stop()` | a new error on a stall press of x, y, z or z1 | `check_protection_code/x_new_error_idle` |
| `ZDOWN_FORCE_STOP` (`z_align`) | same, on z or z1 | `/z_new_error_idle` |
| `MOTOR_CANCEL_PRINT` (a board macro) | same, while printing | `/x_new_error_printing` |
| `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84`, `M400` | same, whenever `motor_cancel_print_start` is false, which includes after the cancel macro has run | `/x_new_error_idle`, `/x_new_error_printing` |
| `M84`, `FORCE_MOVE STEPPER=stepper_y DISTANCE=0.01 VELOCITY=5`, `M84` | a new error on any motor in `MOTOR_CHECK_PROTECTION_AFTER_HOME` | `motor_check_protection_after_home/y_new_error` |
| `SET_STEPPER_ENABLE STEPPER=extruder ENABLE=0`; `PAUSE` and `M400` while printing | a new extruder error in `check_protection_code`; the extruder stall released | `check_protection_code/e_new_error_printing`, `extruder_motor_err_clear/printing` |
| the extruder retry: Z up 2 or 1 mm, `BOX_GO_TO_EXTRUDE_POS`, hotend to the material's maximum, `G4 P30000`, extrude 70 mm, `BOX_NOZZLE_CLEAN`, hotend back, X/Y back, Z down | `MOTOR_EXTRUDER_RETRY_PROCESS`, from any console or the auto-retry | `cmd_MOTOR_EXTRUDER_RETRY_PROCESS/*` |
| `!PA9` to its inactive level, 0.1 s ahead, outside the toolhead queue | `force_stop()`; the `force_stop` webhook | `force_stop/enable_pin`, `web_force_stop/request` |
| dir and step pins of x, y, z, z1 to fixed levels and back | the bring-up | `set_motor_pin/*` |
| `MOTOR_ELEC_OFFSET_CALIBRATE NUM=1..4` | `MOTOR_ELEC_OFFSET_CALIBRATE_ALL` | `motor_elec_offset_calibrate_all/all` |

Motor frames that change a board's state without G-code: reboot, boot, both calibrations,
`MOTOR_CONTROL`, stall modes, parameter writes and the update, address set, and error clear
(sections "G-code commands" and "Motor parameters").

- **New error on a stall press (x, y, z, z1).** In order: `MOTOR_CONTROL DATA=1` to motors 1-4
  and the extruder (an extruder failure is logged), `toolhead._handle_shutdown()`, a 0.2 s
  pause, `toolhead.can_pause = True`, `force_stop()`, `ZDOWN_FORCE_STOP` for z and z1,
  `MOTOR_CANCEL_PRINT` if printing, the `M84` / `FORCE_MOVE` / `M84` / `M400` block, and
  `MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5` (decode, `check_protection_code`).
- **`force_stop`.** Drives `enable_pin_pa9` to 0 at the MCU's estimated print time plus 0.1 s.
  On the stock board x, y, z and z1 use `enable_pin: !PA9` (`printer.cfg:61`, `:75`, `:88`,
  `:101`). The webhook has no parameters and no printer-state check.
- **The cutter check** (`MOTOR_CHECK_CUT_POS`, called by the board macro
  `gcode_macro.cfg:797`; decode, `motor_check_cut_pos`). It reads X's stall mode (`11 04`) and
  sets mode 3, then refuses with `key854` when filament is present and `key866` when no cutter
  is detected, after restoring the old mode (stock restores with an empty data byte: `11` alone).
  Otherwise it probes as in the table. On detection the position is `x + cut_pos_offset`. Outside
  `check_cut_pos_x_min`..`check_cut_pos_x_max` it reports `key855` and saves the position anyway.
  After the probing it sets mode 2, restores the saved acceleration and sends the event
  `v_sd:reset_cut_calibration_count`, whether or not the cutter was found. The saved
  `cut_pos_x` becomes `stepper_x.position_min` at the next start (`stepper.py:367-373`).
- **A failed cutter check disables motor error handling.** A missing answer to the stall-mode
  query raises `IndexError` with `is_check_cut_pos_start` still set. From then on every stall
  press only sets `cut_state`, so motor errors are neither reported nor acted on until klippy
  restarts (S `motor_check_cut_pos/stall_query_no_reply`, `check_protection_code/x_cut_pos_check`).
- **`MOTOR_EXTRUDER_RETRY_PROCESS`** moves the toolhead, extrudes and changes the hotend
  temperature without a temperature wait, and it can be run from any console (decode,
  `cmd_MOTOR_EXTRUDER_RETRY_PROCESS`).

## Threads and timing

The module has no thread or lock of its own. Everything runs on the reactor: G-code handlers on
the G-code greenlet, the stall inputs as `buttons` callbacks, `stats` on the statistics timer.
Ordering on the bus comes from box's `serial_485` queue and the MCU query helpers (decode,
concurrency and budget summary).

| Path | When | Blocking |
|------|------|----------|
| bring-up (`set_motor_pin`) | once per start | the pin checks, up to `retries` (4) discovery rounds 1 s apart, and the verification: about 200 s on the stock board with no motor board answering |
| stall-input callbacks | per stall-pin edge | one 0.05 s query; on a new error the stop sequence through `run_script_from_command`; the extruder release can wait in 0.2 s steps |
| G-code handlers | per command | motors 1-4: the wait in the command table per frame; extruder: up to 60 s per exchange |
| webhooks | per request | one or more 1 s waits |
| `stats` | every 3 s | default: two attribute tests; with `overcurrent_switch` two extruder `MOTOR_GET` scripts, each up to 60 s |
| `get_status` | per status query | attribute reads |

Every motor 1-4 exchange also echoes `data_send:.. recv_result:..` on the G-code console (box).

## Statistics

`stats(eventtime)` (called every 3 s by stock `extras/statistics_ext.py:59-70`) returns
`(True, '')`, which keeps klippy's `Stats` log line on even when the printer is idle. With
`overcurrent_switch` set and the parameters initialised (the bring-up found every motor), it
runs `MOTOR_GET NUM=1 DATA=7 EXTRUDER=1` and `DATA=8` and returns `(False, 'motor_control:
motor_e_id_fdb=<id>  motor_e_iq_fdb=<iq>  overcurrent=<hypot(id, iq)>')` (decode, `stats`; S
`stats/*`).

## Stock defects a caller can hit

From `notes/issues/motor_control_wrapper.md`:

- Motor tuning values in the config are evaluated as Python (`eval`).
- Many malformed inputs and replies end in a klippy shutdown: an admitted `DATA` outside a
  handler's range, a `TRANSPARENT_SEND` that is not hex, bad `MOTOR_FLASH_PARAM` input, a short
  or missing reply to a webhook or to some commands.
- Missing motor boards shut klippy down after the full verification (`key798`).
- A failed cutter check switches off motor error handling until restart, and an out-of-range
  cutter position is saved.
- `force_stop` cuts the stepper enable without checking what the printer is doing.
- After a motor error, `stepper_y` is moved with `FORCE_MOVE` even when the print was cancelled.
- The extruder auto-retry can wait until shutdown if the retry command never finishes.
- Extruder typed parameter writes accept only one-byte values; 32-bit parameters are packed
  big-endian unsigned.
- Error reports name z as `z1` and z1 as `z2`, and `key798`'s values are not JSON.
- `switch: 0` with a closed-loop list stops klippy at start.

## Needs live confirmation

1. Every row and item of "Motion and safety", and every motor frame that changes a board's
   state.
2. What the motor firmware does with each `DATA` sub-command of `06` and `07` (`03` update, the
   unnamed ones), the stall modes 1-4, and `MOTOR_CONTROL` `DATA` 1, 2 and 4.
3. The byte order the motor firmware expects for 32-bit parameters (stock packs `'>I'`).
4. The real reply lengths: protection status, version (12), UUID (8), the detail blocks (66 plus
   the union, 70), the samples.
5. The strap wiring that maps the dir/step levels to the addresses `0x81`-`0x84` (board
   firmware, emulated; real strap wiring not checked on a printer), and which firmware the extruder
   board runs.
6. Absolute timing on the T113: the 0.05 s reads, the 1 s waits, the 60 s extruder wait, the
   discovery and verification durations under load.
7. Whether `!PA9` at its inactive level de-energises all four drivers.
8. With motor boards answering: discovery, `verify_sys_param` reads and writes, and the
   `key799`, `key800`, `key801` paths, beyond the scripted boards of the scenarios.
