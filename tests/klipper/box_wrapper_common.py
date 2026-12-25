# Shared bases for the box_wrapper drive scenarios (tests/harness/drive.py documents the format); each
# tests/klipper/box_wrapper_scenarios_<group>.py starts with exec(open('/repo/tests/klipper/box_wrapper_common.py').read()).

# The stock board config F008_CR0CN240319C13 values stock refuses to construct without
# (notes/box_wrapper.surface.md, Commands).
BOX = dict(cls='MultiColorMeterialBoxWrapper', section='box', config={'bus': 'serial485'},
           sections={'stepper_x': {'position_min': '-10', 'position_max': '352.5'},
                     'stepper_y': {'position_min': '-6.2', 'position_max': '400'},
                     'extruder': {'max_temp': '390'}, 'printer': {'max_velocity': '800'}})

USERDATA = '/mnt/UDISK/creality/userdata/box/'
TN_DATA = USERDATA + 'tn_data.json'
MATERIAL_DATABASE = USERDATA + 'material_database.json'
BOX_HEATER = USERDATA + 'box_heater.json'
FLUSHING_SIGN = '/mnt/UDISK/creality/userdata/config/flushing_sign'
KEEP = USERDATA + '.keep'  # makes the userdata directory exist, as on a printer
FILE_STATE = {KEEP: '', TN_DATA: None, MATERIAL_DATABASE: None, BOX_HEATER: None, FLUSHING_SIGN: None}



def put_items(data, items):
    """data with 'T1__vender__0'-style paths replaced (integer segments index lists)."""
    for path, value in items.items():
        *keys, last = [int(k) if k.isdigit() else k for k in path.split('__')]
        node = data
        for k in keys:
            node = node[k]
        node[last] = value
    return data


SLOTS = ('vender', 'remain_len', 'color_value', 'material_type')


def bin_status(num):
    return {'num': num, 'target_temp': 0, 'temperature': 0, 'dry_and_humidity': 0, 'total_time': 0,
            'left_time': 0, 'mode': 0, 'auto_dry_enable': 1, 'auto_humidity_enable': 1, 'progress': 0, 'reason': 0,
            'humidity_fan_on': 0}


def tn_data(**items):
    """BoxState.Tn_data as init.txt shows it after construction, with put_items paths replaced."""
    data = {'filament': 1, 'state': 'None', 'auto_refill': 1, 'enable': 1, 'filament_useup': 1, 'same_material': [],
            'map': {f'T{b}{s}': f'T{b}{s}' for b in range(1, 5) for s in 'ABCD'}}
    for b in range(1, 5):
        data[f'T{b}'] = {'state': 'None', 'filament': 'None', 'temperature': 'None', 'dry_and_humidity': 'None',
                         'filament_detected': 'None', 'measuring_wheel': 'None', 'version': '-1', 'sn': '-1',
                         'mode': '-1', **{p: ['-1'] * 4 for p in SLOTS}, 'uuid': 'None',
                         'change_color_num': ['-1'] * 4, 'type': 'None',
                         'material_bin_status': [bin_status(1), bin_status(2)], 'ac': 0, 'slot_rfid_scrap': 'None'}
    return put_items(data, items)


def tn_save_data(**items):
    return put_items({f'T{b}': {p: ['-1'] * 4 for p in (*SLOTS, 'change_color_num')} for b in range(1, 5)}, items)


def tn_inner_data(**items):
    return put_items({'buffer': None, **{f'T{b}': {'filament_sensor': {'material': 0, 'connections': 0}}
                                         for b in range(1, 5)}}, items)


class PrinterExtruder:
    """Stands in for stock kinematics/extruder.py's class, whose nozzle diameter is name-mangled."""
    def __init__(self, nozzle_diameter):
        self.__nozzle_diameter = nozzle_diameter


def extruder_lookup(name, *default):
    """printer.lookup_object with a 0.4 mm extruder; every other name a stub."""
    return PrinterExtruder(0.4) if name == 'extruder' else stub(name)


# pause_resume as error.__init__ looks it up, no pause in progress
PAUSE = {'gcode.printer.lookup_object': stub('pause_resume', pause_start=False)}


def gcmd(line):
    """A stock GCodeCommand for an extended command line, parsed as gcode.py:494-499 does, traced as gcmd."""
    import gcode, shlex
    command, _, args = line.partition(' ')
    params = {k.upper(): v for k, v in (arg.split('=', 1) for arg in shlex.split(args))}
    return stub('gcmd', gcode.GCodeCommand(stub('gcode'), command, line, params, False))

def shipped_material_database(name='material_database.json'):
    """A material database the stock rootfs ships; which one a printer installs is a live item."""
    with open('/etc/sysConfig/defData/material/' + name, 'rb') as f:
        return f.read()
