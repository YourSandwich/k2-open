; The stall of c3_retry.gcode alone, run by tests/emulator/c3_live.py and judged by c3_check.py, with a printer.cfg
; (K2_BOOT_CONFIG) that says forced_leveling: false, so that the print starts without probe and mesh. Nothing homes Z,
; it is only set.
; The nozzle heats while the motors come up, then cools to 200: c3_live.py waits for 'within range of 220' after
; 'Starting SD card print', and verify_heater writes that only when it comes from below 215.
M104 S220
;@sleep 30
SET_KINEMATIC_POSITION X=175 Y=200 Z=335
M109 S220
FILAMENT_RACK_MODIFY MATERIAL_TYPE=000003
;@timeout 300
LOAD_MATERIAL_HEATING
FILAMENT_RACK_FLUSH
LOAD_MATERIAL_END
M109 S200
;@timeout 60
SDCARD_PRINT_FILE FILENAME='c3_print.gcode'
; the print, polled every 2 klippy s for up to 600: its M109, the 30 s dwell with the injection, the retry (a 30 s
; dwell of its own) and the moves; hot to 'Finished SD card print' takes 54 klippy s without the retry
;@wait_print 2 600
M114
