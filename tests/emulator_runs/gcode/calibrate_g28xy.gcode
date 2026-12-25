; harness input: the script of tests/emulator_runs/cut_pos_gate.sh: stock CALIBRATE_CUT_POS's steps
; (gcode_macro.cfg:790-801) after G28 X Y, without the macro's own G28, which would home Z as well since xyz is not
; homed; the toolhead empty (K2_BOOT_TOOLHEAD=empty: MOTOR_CHECK_CUT_POS refuses with filament, key854)
; start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
G28 X Y
SET_LIMITS
MOTOR_SYS_PARAM NUM=1 DATA=1 ID=70 PARAMS=300 PARAMS_TYPE=float
MOTOR_CHECK_CUT_POS
M400
MOTOR_SYS_PARAM NUM=1 DATA=1 ID=70 PARAMS=100 PARAMS_TYPE=float
RESTORE_LIMITS
M114
