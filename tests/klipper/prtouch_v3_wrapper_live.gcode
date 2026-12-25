; Live boot drop-in input for prtouch_v3_wrapper (tests/klipper/prtouch_v3_wrapper_gates.sh with K2_BOOT_LIVE=1):
; the commands that reach the genuine probe firmware without a probe model. Per the decode's motion
; table neither moves nor heats; both only stop the probe front ends:
;   TEST_SWAP          stop_prtouch_pres sta_swap=0, stop_prtouch_step, sta_swap=1, stop_prtouch_step
;   SAFE_MOVE_Z STA=0  stop_prtouch_pres sta_swap=0, 0.2 s pause, sta_swap=1
TEST_SWAP
SAFE_MOVE_Z STA=0
TEST_SWAP
