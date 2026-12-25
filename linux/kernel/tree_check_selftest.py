#!/usr/bin/env python3
"""Breaks our device tree in one place at a time and requires tree_check.py to name that place; then feeds it trees that are cut
off or damaged. usage: linux/kernel/tree_check_selftest.py IMAGE ROOTFS OURS.dtb, as tree_check.py"""
import random
import struct
import sys

import tree_check


def numbers(node, name, *cells):
    return lambda tree: tree.find(node).properties.__setitem__(name, struct.pack(f'>{len(cells)}I', *cells))


def cell(node, name, index, value):
    def change(tree):
        cells = list(tree.find(node).cells(name))
        cells[index] = value
        numbers(node, name, *cells)(tree)
    return change


def text(node, name, value):
    return lambda tree: tree.find(node).properties.__setitem__(name, value.encode() + b'\0')


BREAKS = [
    ('serial port of the main board: switched on', text('serial@2500800', 'status', 'disabled')),
    ('RS485 port: address', cell('serial@2501400', 'reg', 0, 0x2501000)),
    ('RS485 port: interrupt', cell('serial@2501400', 'interrupts', 1, 6)),
    ('RS485 port: pins', text('pinctrl@2000000/uart5-pb4-pins', 'pins', 'PB4\0PB6')),
    ('eMMC: bus-width', cell('mmc@4022000', 'bus-width', 0, 8)),
    ('number of the port serial5', text('aliases', 'serial5', '/soc/serial@2501000')),
    ('number of the port i2c1', lambda tree: tree.find('aliases').properties.pop('i2c1')),
    ('reset of the network chip: pin', cell('ethernet-phy@1', 'reset-gpios', 2, 12)),
    ('backlight on: level', cell('backlight', 'enable-gpios', 3, 1)),
    ('Wi-Fi chip on: level', cell('wifi-pwrseq', 'reset-gpios', 3, 0)),
    ('Wi-Fi chip wakes the processor: pin', cell('wifi@1', 'interrupts', 1, 11)),
    ('picture: width and height', cell('chosen/framebuffer@5c91f000', 'height', 0, 480)),
    ('touch panel: width and height', cell('touchscreen@14', 'touchscreen-size-x', 0, 800)),
    ('other touch panel: interrupt', cell('touchscreen@2e', 'interrupts', 1, 14)),
    ('backlight: PWM', cell('backlight', 'pwms', 1, 6)),
    ('buzzer: pin', cell('buzzer', 'gpios', 2, 5)),
    ('buzzer: off is low', cell('buzzer', 'gpios', 3, 33)),
    ('reset of the USB hub: pin', cell('usb-hub-reset-hog', 'gpios', 1, 4)),
    ('reset of the USB hub: low', lambda tree: tree.find('usb-hub-reset-hog').properties.pop('output-low')),
    ('power of the USB stick: low is on', cell('regulator-usb1-vbus', 'gpio', 3, 0)),
    ('power of the nozzle camera: pin', cell('regulator-nozzle-camera', 'gpio', 2, 1)),
    ('serial ports: 230400 baud within 2 %', cell('clock-controller@2001000', 'assigned-clock-rates', 0, 24000000)),
    ('voltage of the processor: highest', cell('regulator-vdd-cpu', 'regulator-max-microvolt', 0, 1200000)),
    ('processor at 480 MHz: enough voltage', numbers('opp-480000000', 'opp-microvolt', 900000)),
    ('processor at 1104 MHz: enough voltage', numbers('opp-1104000000', 'opp-microvolt', 1160000)),
    ('processor at 1200 MHz: allowed for every grade', numbers('opp-1104000000', 'opp-hz', 0, 1200000000)),
    ('processor at 1300 MHz: allowed for every grade', numbers('opp-1104000000', 'opp-hz', 0, 1300000000)),
    ('memory kept free: dsp0ddr@42000000', cell('dsp@42000000', 'reg', 0, 0x42100000)),
]


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    with open(sys.argv[1], 'rb') as image, open(f'{sys.argv[2]}/usr/bin/usb_host_5v.sh') as file, open(sys.argv[3], 'rb') as tree:
        stock, script, blob = tree_check.Tree(image.read()), file.read(), tree.read()

    def failed(change):
        ours = tree_check.Tree(blob)
        change(ours)
        try:
            return [what for what, good, _ in tree_check.claims(stock, ours, script) if not good]
        except LookupError as reason:
            return [str(reason)]

    wrong = [f'unchanged: {failed(lambda tree: None)}'] if failed(lambda tree: None) else []
    for claim, change in BREAKS:
        seen = failed(change)
        if not any(what.startswith(claim) for what in seen) and not (claim.endswith('i2c1') and seen == ['no alias i2c1']):
            wrong.append(f'not seen: {claim}; seen: {seen}')

    dice, refused = random.Random(1), 0
    for _ in range(2000):
        damaged = bytearray(blob[:dice.randrange(len(blob))] if dice.random() < 0.3 else blob)
        for _ in range(dice.randrange(1, 9)):
            if damaged:
                damaged[dice.randrange(len(damaged))] = dice.randrange(256)
        try:
            list(tree_check.claims(stock, tree_check.Tree(bytes(damaged)), script))
        except (LookupError, ValueError, ArithmeticError):
            refused += 1
    print('\n'.join(wrong) or f'{len(BREAKS)} breaks seen, {refused} of 2000 damaged trees refused, none crashed it')
    return int(bool(wrong))


if __name__ == '__main__':
    sys.exit(main())
