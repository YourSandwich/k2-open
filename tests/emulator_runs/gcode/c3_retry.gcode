; motor_control's retry after an extruder error: tests/emulator/c3_live.py makes the extruder's encoder jump once the
; print is hot.
; The spool holder's filament is loaded as in Creality's LOAD_MATERIAL, its material set first, because the retry runs
; only with it.
; Then c3_print.gcode, placed by K2_BOOT_PRINT, is printed. Needs K2_BOOT_PROBE.
; SET_KINEMATIC_POSITION stands in for homing X and Y and puts Z at 335, where the bed of scenarios/probe_bed.resc
; touches the nozzle.
; Z is homed here and not in the print: only the first Z home drives the bed to its switches, and from the print's Z 5
; that way would leave the range (key587). The wait: SDCARD_PRINT_FILE refuses until the motors are up.
;@sleep 60
SET_KINEMATIC_POSITION X=175 Y=200 Z=335
G28 Z
M109 S220
FILAMENT_RACK_MODIFY MATERIAL_TYPE=000003
;@timeout 300
LOAD_MATERIAL_HEATING
FILAMENT_RACK_FLUSH
LOAD_MATERIAL_END
;@timeout 60
SDCARD_PRINT_FILE FILENAME='c3_print.gcode'
; looked at every 2 s of Klipper's time, 3600 s at most; c3_live.py ends a dead run sooner
;@wait_print 2 3600
M114
