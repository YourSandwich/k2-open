; G6 for mymovie: motion through stock's toolhead, lookahead, bed mesh split and trapq, for
; tests/emulator/run.sh with mymovie swapped in (tests/klipper/mymovie_boot.sh). G28 is refused in batch
; mode (motor_control's initialisation gate), so SET_KINEMATIC_POSITION sets the position and the
; homed axes. Batch mode lets the heaters extrude (extras/heaters.py:39), so extruding moves run
; through the extruder checks and junctions. No move errors: any respond_error ends a batch run
; with error_exit (gcode.py:471-472); the error statuses are covered by tests/klipper/mymovie_drive.py.
; BED_MESH_PROFILE answers "Unknown profile" on a fresh unit and loads the saved mesh in the
; used unit's state.
SET_KINEMATIC_POSITION X=100 Y=100 Z=10
BED_MESH_PROFILE LOAD=default
G90
; travel square at two speeds, then corners closer than the junction deviation
G1 X150 Y100 F6000
G1 X150 Y150 F12000
G1 X100 Y150
G1 X100 Y100
G1 X101 Y100.5 F9000
G1 X101.5 Y101.5
G1 X103 Y101.7
; short arcs, cut into 0.012 mm segments by gcode_arcs
G2 X105 Y103.7 I0 J2 F3000
G3 X107 Y101.7 I2 J0
; Z: under 0.5 mm, over 0.5 mm, short XYZ (Creality's z_ratio curve), long XYZ
G1 Z10.2 F600
G1 Z12 F600
G1 X108 Y102.2 Z12.2 F6000
G1 X200 Y250 Z15 F18000
; slower limits, then relative segments
SET_VELOCITY_LIMIT ACCEL=5000 SQUARE_CORNER_VELOCITY=5
G91
G1 X1 Y0.5 F3000
G1 X1 Y0.5
G1 X1 Y-0.5
G1 X-3 Y0
G90
; extrusion: extrude only, with XY, retract
M83
G1 E1 F300
G1 X190 Y240 E0.5 F3000
G1 E-0.8 F2400
; back across the bed
G90
G1 X100 Y100 Z10 F12000
G4 P100
