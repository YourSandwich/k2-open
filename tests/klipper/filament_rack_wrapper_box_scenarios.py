# Drive scenarios: stock box_wrapper reading the rack's remain_material, at the census sites of
# notes/filament_rack_wrapper.decode.md (cross-module contract), against the rack under test.
# Run: tests/harness/run.sh tests/harness/drive.py filament_rack_wrapper stock tests/klipper/filament_rack_wrapper_box_scenarios.py
#
# The box objects are partial: object.__new__ plus only the attributes box_action() and wrapper() set
# (and a scenario's attrs), never box_wrapper's __init__, so the record covers the access shapes, not
# box's construction. Each scenario binds remain_material through BoxAction.find_objs itself (census
# site 1293). Box's own methods a census line calls are recording stubs on the instance; where the
# method would go on into motion, the call that consumes the value read from remain_material raises
# STOP.
from extras import box_wrapper

STOP = RuntimeError('stop after the census read')
RM = '/mnt/UDISK/creality/userdata/box/rm.json'
# An empty material database beside RM keeps the box directory present, so save can write RM.
DB = '/mnt/UDISK/creality/userdata/box/material_database.json'


def rack_lookup(name, *default):
    return target() if name == 'filament_rack' else stub(name)


# BoxAction's own methods that census lines call, replaced by recording stubs on the instance.
BOX_METHODS = ('get_material_target_temp', 'get_material_target_max_temp', 'get_material_type',
               'get_material_max_extrusion_speed', 'quickly_wait_heating', 'go_to_extrude_pos',
               'move_to_safe_pos')


def box_action():
    box = object.__new__(box_wrapper.BoxAction)
    box.printer = stub('printer')
    box.reactor = stub('reactor')
    box.boxcfg = stub('boxcfg', filament_sensor='filament_sensor', Tn_extrude=50)
    box.gcode = stub('box.gcode')
    box.toolhead = stub('box.toolhead')
    box.box_save = stub('box_save', last_cmd='T1A')
    box.box_state = stub('box_state', Tn_data={'enable': 1})
    box.parse = stub('parse')
    for name in BOX_METHODS:
        setattr(box, name, stub(f'box_action.{name}'))
    return box


def wrapper(box):
    multi = object.__new__(box_wrapper.MultiColorMeterialBoxWrapper)
    multi.box_action = box
    multi.box_state = box.box_state
    multi.gcode = box.gcode
    return multi


def census(label, method, args=(), on='BoxAction', remain=('101001', '0FF0000'), script=None, attrs=None):
    """Bind a partial BoxAction to the rack through find_objs, then call method on it, or on a
    partial MultiColorMeterialBoxWrapper around it. attrs adds {'box_action.x' | 'wrapper.x': value}
    for this scenario only. For find_objs itself the result is whether box bound the rack's object."""
    def probe():
        box = box_action()
        box.find_objs()
        multi = wrapper(box)
        for path, value in (attrs or {}).items():
            owner, _, name = path.partition('.')
            setattr(box if owner == 'box_action' else multi, name, value)
        if method == 'find_objs':
            return box.remain_material is target().remain_material
        return getattr(box if on == 'BoxAction' else multi, method)(*args)
    return dict(cls='FilamentRackWrapper', section='filament_rack', name=f'{on}.{method}/{label}',
                call=('probe', ()), files={RM: None, DB: '{}'},
                state={'probe': probe, 'remain_material.path': RM, 'remain_material.type': remain[0],
                       'remain_material.color': remain[1]},
                script={'printer.lookup_object': rack_lookup, **(script or {})})


# Helpers material_change_flush calls before its save, stubbed for that scenario only: two are
# census methods with scenarios of their own.
MATERIAL_CHANGE_STUBS = (('wrapper', 'get_flush_len'), ('box_action', 'get_flush_velocity'),
                         ('box_action', 'get_flush_temp'), ('box_action', 'get_flush_max_temp'),
                         ('box_action', 'material_flush'))

# box_state's per-slot content and data as the census lines index them.
TN = {'box_state.get_Tnn_content': {'addr': 1, 'num': 0},
      'box_state.get_Tn_data': lambda addr, key, num: {'color_value': '000FF00', 'material_type': '106002'}[key]}

SCENARIOS = [
    census('binds', 'find_objs'),
    census('reads_type', 'get_flush_temp', ('T1A', 'T1B'), script={'box_action.get_material_target_temp': seq(215, 250)}),
    census('reads_type', 'get_flush_max_temp', ('T1A', 'T1B'),
           script={'box_action.get_material_target_max_temp': seq(240, 270)}),
    census('reads_type', 'set_temp', script={'box_action.quickly_wait_heating': raises(STOP)}),
    census('reads_type', 'cut_material', script={'box_action.get_material_target_temp': 215,
                                                 'box.gcode.run_script_from_command': raises(STOP)}),
    census('reads_type', 'move_to_cut', script={'box_action.get_material_max_extrusion_speed': raises(STOP)}),
    census('reads_type', 'is_different_type_material', ('T1A', 'T1B'), on='MultiColorMeterialBoxWrapper',
           script={'box_action.get_material_type': seq('PLA', 'PLA'),
                   'box_action.get_material_target_temp': seq(215, 250)}),
    census('color_None', 'get_flush_len', (None, 'T1B'), on='MultiColorMeterialBoxWrapper', remain=('101001', None)),
    census('color_set', 'get_flush_len', (None, 'T1B'), on='MultiColorMeterialBoxWrapper', script=TN),
    census('calls_save', 'material_change_flush', ('T1A', 'T1B'), on='MultiColorMeterialBoxWrapper',
           attrs={f'{owner}.{name}': stub(f'{owner}.{name}') for owner, name in MATERIAL_CHANGE_STUBS},
           script={'wrapper.get_flush_len': 140, 'box_action.get_flush_velocity': (300, 300),
                   'box_action.get_flush_temp': (215, 250, 250), 'box_action.get_flush_max_temp': (240, 270, 270),
                   **TN}),
    census('truthy', 'flush_material', on='MultiColorMeterialBoxWrapper',
           script={'box_action.get_material_max_extrusion_speed': raises(STOP), **TN}),
    census('reads_type', 'box_end', on='MultiColorMeterialBoxWrapper',
           script={'box_action.get_filament_sensor_detect': True, 'box_action.get_material_target_temp': raises(STOP)},
           attrs={'box_action.is_use_ending_material': False,
                  'box_action.get_filament_sensor_detect': stub('box_action.get_filament_sensor_detect')}),
]
