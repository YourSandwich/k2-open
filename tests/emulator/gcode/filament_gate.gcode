; One filament change for tests/emulator/filament_gate.sh (options in README.md): T1A, cut, unload, then the flush of
; the spool holder.
; SET_KINEMATIC_POSITION and MOTOR_STALL_MODE DATA=2 stand in for a homing and its end. The place is the CoreXY plant's
; start (scenarios/sensorless_walls.resc), so that each cut crosses the blade and stops short of the lever's end
; (cutter_lever.resc).
; The wait: the motors have to be up and the box needs its address, about 22 s after ready.
; LOAD_MATERIAL_MATERIAL_FLUSH is left out: it asks for filament in the head, and here the strand has been pulled back.
; The flush waits for its heat without a limit of its own, so ;@timeout 300 ends it.
;@sleep 60
SET_KINEMATIC_POSITION X=175 Y=200 Z=10
MOTOR_STALL_MODE DATA=2
M109 S220
T1A
M109 S220
G91
G1 E120 F575
G1 E60 F300
G90
M400
BOX_CUT_MATERIAL
BOX_RETRUDE_MATERIAL
M400
;@timeout 300
LOAD_MATERIAL_HEATING
FILAMENT_RACK_FLUSH
LOAD_MATERIAL_END
