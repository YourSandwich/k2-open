# Stand-ins, written for tests/check.py, for what the modules import and a PC does not have: the C library c_helper.so
# with the calls the scenarios make on it, pyserial, and what firmware 1.1.8.0 has beyond Creality's published Klipper.
import os  # prtouch_v3_wrapper never imports os: it gets it from 'from toolhead import *'
from functools import partial

from extras.auto_addr_wrapper import AutoAddrWrapper

base_dir = '/mnt/UDISK'


def key_exists(data, key):
    if isinstance(data, dict):
        return key in data or any(key_exists(value, key) for value in data.values())
    return isinstance(data, list) and any(key_exists(value, key) for value in data)


def load_config(config):  # extras/box.py
    from extras.box_wrapper import MultiColorMeterialBoxWrapper
    return MultiColorMeterialBoxWrapper(config)


class SelectReactor:
    NOW, NEVER = 0., 9999999999999999.


class SerialException(IOError):
    pass


class CArray(bytearray):
    """An array of C bytes, shown as cffi shows it."""
    shown = None

    def __repr__(self):
        return self.shown

    def __getitem__(self, index):
        if isinstance(index, slice):
            part = CArray(super().__getitem__(index))
            part.shown = f"<cdata 'uint8_t[]' sliced length {len(part)}>"
            return part
        if index >= len(self):
            raise IndexError(f"index too large for cdata 'uint8_t[{len(self)}]' (expected {index} < {len(self)})")
        return super().__getitem__(index)


class PullMessage:
    def __init__(self):
        self.len, self.msg = 0, CArray(512)

    def __repr__(self):
        return "<cdata 'struct pull_message *' owning 516 bytes>"


class Colour:
    """An rgb_t pointer: r, g and b take one byte each, [0] is the colour."""
    def __init__(self):
        self.r = self.g = self.b = 0

    def __setattr__(self, name, value):
        super().__setattr__(name, bytes([value])[0])

    def __getitem__(self, index):
        return self.r, self.g, self.b


class FFI:
    __module__ = 'cffi.api'

    def new(self, ctype):
        if ctype == 'rgb_t *':
            return Colour()
        if ctype == 'struct pull_message *':
            return PullMessage()
        stats = CArray(4096)
        stats.shown = "<cdata 'char[4096]' owning 4096 bytes>"
        return stats

    def gc(self, pointer, free):
        return pointer

    def string(self, array):
        return bytes(array).partition(b'\0')[0]


# What get_flushing_volume (klipper/chelper/src/filament_change.rs) answers for the colour changes in the scenarios.
FLUSHING_VOLUMES = {((0, 0, 0), (255, 255, 255)): 560, ((0, 255, 0), (255, 0, 0)): 242,
                    ((10, 20, 30), (10, 20, 30)): 60, ((240, 0, 0), (0, 255, 0)): 451,
                    ((255, 0, 0), (0, 0, 255)): 237, ((255, 0, 0), (0, 255, 0)): 443,
                    ((255, 0, 0), (15, 240, 0)): 435, ((255, 255, 255), (0, 0, 0)): 80}


class Library:
    def get_flushing_volume(self, source, target):
        return FLUSHING_VOLUMES[source, target]

    def msgblock_485_crc8(self, data, length):
        return AutoAddrWrapper().crc8_cal(data, length)

    def trdispatch_alloc(self):
        return None

    # Stepper kinematics are the axes the stepper moves (chelper/kin_corexy.c, kin_cartesian.c, kin_extruder.c).
    def corexy_stepper_alloc(self, sign):
        return b'xy'

    def cartesian_stepper_alloc(self, axis):
        return axis

    def extruder_stepper_alloc(self):
        return b'x'

    def itersolve_is_active_axis(self, axes, axis):
        return int(axis in axes)

    def free(self, pointer):
        pass


ffi_main, ffi_lib = FFI(), Library()


def get_ffi():
    return ffi_main, ffi_lib
