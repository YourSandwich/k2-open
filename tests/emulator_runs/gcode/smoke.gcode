; harness input: the scripted G-code hook's smallest run (tests/emulator_runs/README.md, "A list of commands")
M115
BOX_GET_BOX_STATE ADDR=1
SERIAL_SEND_STR STR=smoke
PRINT_ADDR_TABLE
; batch mode never sends auto_addr:start, so the rack's send waits for it until the timeout
;@timeout 5
FILAMENT_RACK
