#!/usr/bin/env python3
"""A touch panel for the emulated machine of linux/test_disk.sh, in the form of the printer's: 480 x 800, one finger, made with
Linux's uinput. Prints its device, then taps at each `X Y` that it reads, 0 0 being the panel's own corner, until the input ends."""
import fcntl
import glob
import os
import struct
import subprocess
import sys
import time

SETUP, ABS_SETUP, CREATE = 0x405c5503, 0x401c5504, 0x5501
EVENT_BIT, KEY_BIT, PROPERTY_BIT = 0x40045564, 0x40045565, 0x4004556e
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
BTN_TOUCH, DIRECT = 0x14a, 1
X, Y, SLOT, MT_X, MT_Y, TRACKING = 0, 1, 0x2f, 0x35, 0x36, 0x39
NAME = 'emulated touch panel'


def main():
    subprocess.run(['modprobe', 'uinput'], check=True)
    with open('/dev/uinput', 'wb', buffering=0) as panel:
        for kind in (EV_KEY, EV_ABS):
            fcntl.ioctl(panel, EVENT_BIT, kind)
        fcntl.ioctl(panel, KEY_BIT, BTN_TOUCH)
        fcntl.ioctl(panel, PROPERTY_BIT, DIRECT)
        for axis, highest in ((X, 479), (Y, 799), (SLOT, 0), (MT_X, 479), (MT_Y, 799), (TRACKING, 65535)):
            fcntl.ioctl(panel, ABS_SETUP, struct.pack('<H2x6i', axis, 0, 0, highest, 0, 0, 0))
        fcntl.ioctl(panel, SETUP, struct.pack('<4H80sI', 0x18, 0, 0, 0, NAME.encode(), 0))
        fcntl.ioctl(panel, CREATE)
        time.sleep(1)  # udev makes the node
        print(next(f'/dev/input/{os.path.basename(path)}' for path in glob.glob('/sys/class/input/event*')
                   if open(f'{path}/device/name').read().strip() == NAME), flush=True)

        def send(*events):
            panel.write(b''.join(struct.pack('@2L2Hi', 0, 0, *event) for event in (*events, (EV_SYN, 0, 0))))

        for number, line in enumerate(sys.stdin):
            x, y = map(int, line.split())
            send((EV_ABS, SLOT, 0), (EV_ABS, TRACKING, number % 65536), (EV_ABS, MT_X, x), (EV_ABS, MT_Y, y), (EV_KEY, BTN_TOUCH, 1), (EV_ABS, X, x), (EV_ABS, Y, y))
            time.sleep(0.15)
            send((EV_ABS, TRACKING, -1), (EV_KEY, BTN_TOUCH, 0))
            time.sleep(0.15)


if __name__ == '__main__':
    main()
