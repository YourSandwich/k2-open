; harness input: the belt tension calibration with belts that are off, live with K2_BOOT_RS485, K2_BOOT_SENSORLESS and
; K2_BOOT_BELT=off (scenarios/belt_21_low.resc, belt_22_high.resc): stock BELT_TENSION (gcode_macro.cfg:823-846) on both
; boards, then each board's page read back by BELT_MDL_INFO's code 2, since nothing in BELT_TENSION reads what its
; write_flash wrote (notes/issues/belt_mdl.md), then M114 for plant_end.py. Start once motor_control's bring-up has
; finished: homing_override refuses G28 until its is_ready
;@sleep 60
BELT_TENSION
BELT_MDL_INFO MDL_NAME=mdlx
BELT_MDL_INFO MDL_NAME=mdly
M114
