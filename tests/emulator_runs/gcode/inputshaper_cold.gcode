; harness input: input shaping, INPUTSHAPER from a cold start: no axis homed, so the macro's own G28
; (gcode_macro.cfg:809-811) runs [homing_override]'s cold path as g28.gcode does (G28 X Y on the sensorless boards, the
; nozzle wipe, G28 Z on the probe), then the sweeps; live with K2_BOOT_PROBE, K2_BOOT_RS485, K2_BOOT_SENSORLESS and
; K2_BOOT_LIS2DW. Start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
; the cold G28 takes about 52 klippy s, each of the two sweeps 98.5 klippy s
;@timeout 1200
INPUTSHAPER
M114
