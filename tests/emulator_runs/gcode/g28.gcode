; harness input: a cold G28 (no axis homed) through the stock [homing_override]: G28 X Y on the genuine x/y motor
; boards, the box's extrude position and nozzle wipe between PRES_CHECK RUN=1 and RUN=0 (the wiper in
; scenarios/sensorless_walls.resc), then G28 Z on the probe; live with K2_BOOT_PROBE, K2_BOOT_RS485 and
; K2_BOOT_SENSORLESS (tests/emulator/renode/sensorless.resc; notes/motor_sensorless_model.md)
; start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
G28
M114
; the tail, after the compared segment: g5_diff.py's motion rules stop at M114, and each command here has a rule of its
; own (flush_checks, extruder_checks). If the extruder board does not answer, its transparent send waits 8000 ms, about
; 100 s of host time at r 0.08, inside the client's default wait
BOX_GET_FLUSH_LEN SCV=FF0000 TCV=00FF00
MOTOR_SYS_PARAM EXTRUDER=1 NUM=1 DATA=1 ID=179 PARAMS=999 PARAMS_TYPE=float
