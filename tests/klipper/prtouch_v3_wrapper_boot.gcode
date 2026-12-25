; Batch boot drop-in input for prtouch_v3_wrapper (tests/klipper/prtouch_v3_wrapper_gates.sh).
; Batch mode stops at the first MCU query, so only commands that send none are here; per the
; decode's motion table none of them moves, heats or sends MCU traffic:
;   NEXT_HOMEZ_NACCU             arms the next Z home's precise re-check (state only)
;   SET_TEMP_NOT_LINEAR ...      new non-linear coefficients; now_comp shifts later meshed moves
;   SET_CUMULATIVE_HEATING_TIME  the board config has no coefficient lists: a reply only
;   TEST_BED_MESH_CAL RUN=1/0    opens and closes bed_mesh_data/<temp>C_<date>bed_mesh_data.csv
;   BED_MESH_PROFILE LOAD=...    the taken-over command: stock ProfileManager (no profile on a
;                                fresh boot: "Unknown profile [default]"), no mesh, no callback
NEXT_HOMEZ_NACCU
SET_TEMP_NOT_LINEAR A=0.0000023 B=0.00013 C=0.0171
SET_CUMULATIVE_HEATING_TIME HEATING_TIME=200
TEST_BED_MESH_CAL RUN=1
TEST_BED_MESH_CAL RUN=0
BED_MESH_PROFILE LOAD=default
