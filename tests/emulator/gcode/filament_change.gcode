; Two filament changes for tests/emulator/filament_gate.sh (options in README.md): T1A, then T1C, which finds T1A's
; colour saved, so that the length of the flush comes from c_helper's get_flushing_volume. Then the second cut and the
; unload.
; Colours and types: scenarios/cfs_filament_acd.tn_data.json. Wait and stand-ins as in filament_gate.gcode; without
; MOTOR_STALL_MODE DATA=2 the x and y boards stay in the mode they start in and report each position error as a stall.
;@sleep 60
SET_KINEMATIC_POSITION X=175 Y=200 Z=10
MOTOR_STALL_MODE DATA=2
M109 S250
T1A
M109 S250
G91
G1 E120 F575
G1 E60 F300
G90
M400
T1C
M109 S250
G91
G1 E120 F575
G1 E60 F300
G90
M400
BOX_CUT_MATERIAL
BOX_RETRUDE_MATERIAL
M400
