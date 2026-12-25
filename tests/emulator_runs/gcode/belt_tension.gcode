; harness input: the belt tension calibration (tests/emulator_runs/belt_gate.sh), live with K2_BOOT_RS485,
; K2_BOOT_SENSORLESS and K2_BOOT_BELT: stock BELT_TENSION (gcode_macro.cfg:823-846) on both boards, then M114 for
; plant_end.py. Start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
BELT_TENSION
M114
