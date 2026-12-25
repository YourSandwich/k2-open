; A first file for the emulated printer, started from Fluidd: it warms the bed and the nozzle, homes X and Y against the
; frame and draws a square of 100 mm in the air. No filament and no Z. On a printer Klipper homes and measures the bed
; before it; without that it takes about a minute.
M140 S35
M104 S60
G28 X Y
G90
G1 X125 Y125 F6000
G1 X225 Y125 F3000
G1 X225 Y225
G1 X125 Y225
G1 X125 Y125
M109 S60
M190 S35
M104 S0
M140 S0
