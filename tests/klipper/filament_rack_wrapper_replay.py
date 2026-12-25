# Replay scenarios for filament_rack_wrapper: the events and mutants of tests/klipper/filament_rack_wrapper_replay.json,
# the corpus tests/harness/rack_corpus.py builds from recorded stock boots (tests/harness/drive.py documents the format).
# Run: tests/harness/run.sh tests/harness/drive.py filament_rack_wrapper stock tests/klipper/filament_rack_wrapper_replay.py
import configparser, json, os, types
import configfile, gcode

CORPUS = '/repo/tests/klipper/filament_rack_wrapper_replay.json'
BOX = '/mnt/UDISK/creality/userdata/box'
DATA, DB = f'{BOX}/remain_material_data.json', f'{BOX}/material_database.json'
STOCK_DB = '/etc/sysConfig/defData/material/F008_material_database.json'
# K2_BOOT_USERDATA=1 starts klippy with this directory present and empty; this file keeps it present.
KEEP = f'{BOX}/.replay'
# blow() reads fan0's value, which no record holds; it reaches only blow's SET_PIN lines, non-zero to show the product.
FAN0 = types.SimpleNamespace(last_value=0.5, scale=255.0)

with open(CORPUS) as f:
    corpus = json.load(f)
if corpus['format'] != 'rack-replay-corpus 1':
    raise ValueError(f"{CORPUS}: format {corpus['format']!r}")
with open(STOCK_DB) as f:
    ROOTFS_DB = f.read()


def rack_lookup(name, *default):
    """printer.lookup_object with 'filament_rack' resolving to the rack under test, as get_velocity looks it up."""
    return target() if name == 'filament_rack' else stub(name)


exec(open('/repo/tests/klipper/filament_rack_wrapper_common.py').read())


def replay(kind, inputs, options, sections):
    """The recorded call, then get_status: the state the event left, which the runs' status files hold."""
    def init():
        os.remove(DATA)  # drive.py's own construction wrote it; the recorded construction found none
        target().__init__(init_config(sections, **options))

    calls = {'init': init,
             'find_objs': lambda: target().find_objs(),
             'save': lambda: target().remain_material.save(color=inputs['args'][0], type=inputs['args'][1]),
             'flush': lambda: target().cmd_filament_rack_flush(
                 stub('gcmd', gcode.GCodeCommand(stub('gcode'), 'FILAMENT_RACK_FLUSH', 'FILAMENT_RACK_FLUSH', {}, False)))}

    def step():
        calls[kind]()
        return target().get_status(0.0)
    return step


def scenario(event, stage):
    inputs = event['inputs']
    options = inputs.get('config', stage['config'])
    remain = inputs['remain']
    state, script = {}, {'printer.lookup_object': rack_lookup}
    if event['kind'] == 'flush':
        def cal_flush_list(flush_len, length):
            length.extend(inputs['lengths'])
        state = {'box': stub('box', box_action=stub('box_action'), box_state=stub('box_state')),
                 'output_pin_fan0': FAN0, 'filament_rack_data': inputs['rack_data']}
        # Stock box's check returns None on the extrusion path (box_wrapper.consumers.drive.txt:297,311).
        script.update({'box_action.cal_flush_list': cal_flush_list, 'box_action.check_flush_temp_and_extrude': None})
    return dict(name=event['name'], cls='FilamentRackWrapper', section='filament_rack', config=options,
                sections=stage['sections'],
                files={KEEP: '', DB: ROOTFS_DB if inputs['db'] == 'rootfs' else None,
                       DATA: None if remain is None else json.dumps({'remain_material': {'color': remain[0],
                                                                                         'type': remain[1]}})},
                state={**state, 'replay': replay(event['kind'], inputs, options, stage['sections'])},
                script=script, call=('replay', ()))


SCENARIOS = [scenario(e, stage) for stage in corpus['stages'] for e in [*stage['events'], *stage['mutants']]]
