; harness input: G28 X Y through the stock [homing_override] on the genuine x/y motor boards, live with
; K2_BOOT_PROBE and K2_BOOT_RS485 and the boards in the pair's emulation (tests/emulator/renode/sensorless.resc;
; notes/motor_sensorless_model.md)
; start once motor_control's bring-up has finished: homing_override refuses G28 until its is_ready
;@sleep 60
G28 X Y
M114
