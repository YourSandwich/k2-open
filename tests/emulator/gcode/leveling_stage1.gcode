; The bed mesh, stage 1 (tests/emulator/leveling_gate.sh): X and Y marked homed, then G28 Z, Z_TILT_ADJUST as stock's G29
; calls it (gcode_macro.cfg; probe.py:491-494 pauses WAITTIME after each move), and prtouch_v3's own 9x9
; BED_MESH_CALIBRATE; 3 s for the last moves and reports before the input ends
SET_KINEMATIC_POSITION X=175 Y=175 Z=335
G28 Z
M400
Z_TILT_ADJUST WAITTIME=5
M400
BED_MESH_CALIBRATE
M400
G4 P3000
M114
