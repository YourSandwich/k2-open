; harness input: the belt tension boards' gate (notes/belt_mdl_firmware.md), live with K2_BOOT_RS485 and
; K2_BOOT_BELT: codes 0, 2 and 6 through BELT_MDL_INFO, 8 and 4 through BELT_MDL_MOVE, the slider's steps in the
; second reading
; start once motor_control's ready handler has finished, so the API session logs each request the same way every run
;@sleep 60
BELT_MDL_INFO MDL_NAME=mdlx
BELT_MDL_INFO MDL_NAME=mdly
BELT_MDL_MOVE MDL_NAME=mdlx POS=1100
; at the emulation's speed (about 0.38x real time) the board's move outlasts belt_mdl's own wait after it
;@sleep 10
BELT_MDL_INFO MDL_NAME=mdlx
