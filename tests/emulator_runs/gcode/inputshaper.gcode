; harness input: input shaping, INPUTSHAPER entered at the sweep; live with K2_BOOT_PROBE, K2_BOOT_RS485,
; K2_BOOT_SENSORLESS and K2_BOOT_LIS2DW. SET_KINEMATIC_POSITION marks X, Y and Z homed (force_move.py:139) at the bed
; centre INPUTSHAPER moves to, so INPUTSHAPER skips G28; the four commands [homing_override] ends with
; (sensorless.cfg:208-211) then leave the boards as after a G28. Not a unit's sequence. Start once motor_control's
; bring-up has finished, as g28.gcode
;@sleep 60
SET_KINEMATIC_POSITION X=176.25 Y=200 Z=10
BED_MESH_PROFILE LOAD="default"
MOTOR_STALL_MODE DATA=2
MOTOR_CHECK_PROTECTION_AFTER_HOME DATA=11
MOTOR_SYS_PARAM NUM=1 DATA=1 ID=70 PARAMS=100 PARAMS_TYPE=float
; INPUTSHAPER's two sweeps take 98.5 klippy s each (resonance_tester.py:96-113, 20-120 Hz), a third of the default wait
;@timeout 1200
INPUTSHAPER
M114
