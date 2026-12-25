; harness input: bed leveling, stock's G29 (gcode_macro.cfg:971-1028) unmodified from a cold boot, as a unit's
; master-server sends it from idle ("G29 BED_TEMP%d" beside its Control/PrintfManager.c:604; the BED_TEMP its UI passes
; is filled in at run time and not read, so the macro's own 50 C stands). With nothing homed it runs G28 X Y and a cold
; G28 Z through homing_override (sensorless.cfg:138), NOZZLE_CLEAR, the heat-up, ZDOWN, Z_TILT_ADJUST,
; BED_MESH_CALIBRATE and CXSAVE_CONFIG; live with g28.gcode's flags and K2_BOOT_THERMAL. Start once motor_control's
; bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
; the heat-ups, two wipes and the 9x9 mesh, about 650 klippy s (estimate)
;@timeout 1200
G29
M400
M114
