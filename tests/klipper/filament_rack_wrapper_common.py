# Shared by tests/klipper/filament_rack_wrapper_scenarios.py and tests/klipper/filament_rack_wrapper_replay.py, which exec it after
# their imports, with tests/harness/drive.py's helpers and configparser and configfile in scope.


def init_config(sections=None, **options):
    """A [filament_rack] config for re-running __init__, built as drive.py's make_config builds it."""
    fileconfig = configparser.RawConfigParser()
    fileconfig.read_dict({**(sections or {}), 'filament_rack': options})
    return stub('config', configfile.ConfigWrapper(stub('printer'), fileconfig, {}, 'filament_rack'))
