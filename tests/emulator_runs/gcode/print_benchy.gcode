; harness input: a multi-filament print, the Benchy cut placed by K2_BOOT_PRINT as benchy_cut.gcode
; (tests/emulator_runs/print_cut.sh). Of the lines a unit's master-server sends before a print (format strings in
; usr/bin/master-server) it sends BOX_ENABLE_CFS_PRINT ENABLE=1 and SDCARD_PRINT_FILE; BOX_MODIFY_TN,
; BOX_MODIFY_TN_DATA, BOX_UPDATE_SAME_MATERIAL_LIST and the order are open, and the defaults map T0-T15 to T1A-T4D
; (notes/protocol/box_wrapper.md:1287-1288).
; start once motor_control's bring-up has finished: SDCARD_PRINT_FILE refuses until its is_ready
; (virtual_sdcard.py:540-543)
;@sleep 60
;@timeout 60
BOX_ENABLE_CFS_PRINT ENABLE=1
SDCARD_PRINT_FILE FILENAME='benchy_cut.gcode'
; looked at every 10 s of Klipper's time, 4000 s at most, about twice what it should take
;@wait_print 10 4000
; klippy's position at BOX_END's safe position, X 225 Y 345, clear of every wall: print_check.py's plant end
M114
