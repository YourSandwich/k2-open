; The heating run of tests/emulator/thermal_gate.sh: modest targets, so the waits return within about two minutes of
; virtual time; both heaters off at the end, then 5 s for stock heaters.py:106-111 to send a duty change under 0.05 (the
; extruder's ~3 % hold to 0), which it holds back up to 0.75 * MAX_HEAT_TIME = 3.75 s
M104 S60
M140 S40
M109 S60
M190 S40
M104 S0
M140 S0
G4 P5000
