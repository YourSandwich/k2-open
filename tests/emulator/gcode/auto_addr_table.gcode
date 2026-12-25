; The script of tests/emulator/auto_addr_gate.sh, sent through klippy's API socket by tests/emulator_runs/gcode once the
; ready snapshot exists. auto_addr gives the box its address about 22 s after that snapshot and checks it every 2 s, so
; the table is printed after the assignment and about twenty online checks, and 20 s of checks follow it
;@sleep 60
PRINT_ADDR_TABLE
;@sleep 20
