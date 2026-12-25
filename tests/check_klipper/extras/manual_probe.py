# Helper script for manual z height probing
#
# Copyright (C) 2019  Kevin O'Connor <kevin@koconnor.net>
#
# Cut on 2026-12-22 from klippy/extras/manual_probe.py of https://github.com/CrealityOfficial/K2_Series_Klipper at
# 2a6fb6d0d4c7985203d96a34beda3361c81df6b8: only what the modules and scenarios call, each line unchanged.
#
# This file may be distributed under the terms of the GNU GPLv3 license.


def verify_no_manual_probe(printer):
    gcode = printer.lookup_object('gcode')
    try:
        gcode.register_command('ACCEPT', 'dummy')
    except printer.config_error as e:
        raise gcode.error(
            "Already in a manual Z probe. Use ABORT to abort it.")
    gcode.register_command('ACCEPT', None)
