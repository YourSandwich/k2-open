; harness input: the belt tension calibration one step per request, to localise a difference:
; stock BELT_TENSION's lines (gcode_macro.cfg:823-846) as the macro runs them unhomed and without AXES, then M114
; start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
G90
G28 X Y
BED_MESH_CLEAR
BOX_MOVE_TO_SAFE_POS
M400
M84
BELT_MDL_INFO MDL_NAME=mdlx
BELT_MDL_SET MDL_NAME=mdlx MDL_N=140
BELT_MDL_INFO MDL_NAME=mdly
BELT_MDL_SET MDL_NAME=mdly MDL_N=140
SET_MAINTENANCE_ITEM_VARIABLE NAME=calibrate VARIABLE=belt_tensioning VALUE=0
M114
