# Probe replay scenarios for prtouch_v3_wrapper (tests/harness/drive.py documents the format): every probe window recorded in
# a live G28 run (tests/klipper/prtouch_v3_wrapper_replay.json, tests/klipper/prtouch_v3_wrapper_replay_extract.py) goes through
# PRTouchEndstopWrapper.probe_finish on the stock board's config, the two query commands answering with the recorded
# replies in their recorded order, so _handle_resault and unzip_data run on them unchanged.
# Run against stock: tests/harness/run.sh tests/harness/drive.py prtouch_v3_wrapper stock tests/klipper/prtouch_v3_wrapper_replay.py
exec(open('/repo/tests/klipper/prtouch_v3_wrapper_scenarios.py').read())
import json

REPLAY = json.load(open('/repo/tests/klipper/prtouch_v3_wrapper_replay.json'))
ROTATION_DIST, STEPS_PER_ROTATION = stepper.parse_step_distance(configfile.ConfigWrapper(None, BOARD_FILE, {}, 'stepper_z'))
STEP_DIST = ROTATION_DIST / STEPS_PER_ROTATION


def replies(reads):
    return seq(*[{key: bytes.fromhex(value) if key in ('ticks', 'datas') else value for key, value in read['reply'].items()}
                 for read in reads])


def unwrapped():
    """clock32_to_clock64 for one MCU: each clock taken nearest the one before. Only times relative to a buffer's last
    sample reach the probe math, so the 64-bit epoch is free; a buffer spanning a 32-bit wrap stays continuous."""
    last = []

    def clock64(clock):
        if last:
            clock += (last[0] - clock + (1 << 31)) // (1 << 32) << 32
        last[:] = [clock]
        return clock
    return clock64


SCENARIOS = [
    dict(BOARD, name=f"PRTouchEndstopWrapper.probe_finish/replay_{w['run']}_window{w['window']}",
         call=('probe_finish', (stub('hmove'),)),
         state={**CONNECTED, 'print_msg': wrap('print_msg'),
                'pres.cmd_stop': stub('stop_prtouch_pres'), 'step.cmd_stop': stub('stop_prtouch_step'),
                'pres.cmd_read': stub('read_prtouch_pres'), 'step.cmd_read': stub('read_prtouch_step'),
                'step.steppers': [None, None, stub('stepper_z')]},
         script={**CONNECTED_SCRIPT, 'toolhead.get_position': w['pos'] + [0.],
                 'mcu.clock32_to_clock64': unwrapped(), 'mcu nozzle_mcu.clock32_to_clock64': unwrapped(),
                 'stepper_z.mcu_to_commanded_position': lambda steps: steps * STEP_DIST,
                 'read_prtouch_pres.send': replies(w['pres']), 'read_prtouch_step.send': replies(w['step'])})
    for w in REPLAY['windows']]
