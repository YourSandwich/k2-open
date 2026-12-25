; The commands of one tool change without a stroke of the cutter: the tool change to T1A, extrusion that the box
; follows, then the cut and the unload with the slot known. gcode/filament_gate.gcode carries the same commands with the
; cutter's lever, and is the one to use. SET_KINEMATIC_POSITION stands in for homing, so the run skips every G28 X Y
; site (box_wrapper's go_to_extrude_pos, move_to_cut); the board's sensorless.cfg enables force_move. The first E move
; draws at 9.58 mm/s, the fastest flow rate, about four buffer cycles of 28 mm; the nozzle is held at 220 C before the
; tool change and again for the moves and the cut.
SET_KINEMATIC_POSITION X=150 Y=150 Z=10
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
