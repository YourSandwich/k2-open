; harness input: c3_retry.gcode's print, placed by K2_BOOT_PRINT. Stock klippy's print start sets the nozzle to 140,
; under stock's min_extrude_temp of 170 (heaters.py:34-35), where an extrusion pauses the print
; (kinematics/extruder.py:279-291), so it heats to 220 first; c3_live.py injects once that is done. The dwell keeps the
; print in its printing state while e's encoder jumps, e's error latches and klippy reads it; the retry klippy then
; queues runs after the dwell, before the moves.
M109 S220
G4 P30000
G91
G1 X10 E1 F600
G1 X-10 E1 F600
G90
