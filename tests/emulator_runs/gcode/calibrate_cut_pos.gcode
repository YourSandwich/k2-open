; harness input: stock's cutter calibration from a cold boot, CALIBRATE_CUT_POS (gcode_macro.cfg:790-801) unmodified:
; with nothing homed it runs G28 through homing_override first, then MOTOR_CHECK_CUT_POS. The script of
; tests/emulator_runs/cut_pos_cold_gate.sh, with the toolhead empty. On a unit master-server sends the command
; (its name is in usr/bin/master-server), and it sends G-code with gcode/script as this
; client does; what makes it send this one is not read.
; start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
; a cold G28 and some thirty calibration passes
;@timeout 1800
CALIBRATE_CUT_POS
M400
; klippy's position for cut_pos_check.py's plant end (plant_end.py), the carriage at X 200, clear of every wall
M114
