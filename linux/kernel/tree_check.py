#!/usr/bin/env python3
"""Holds the printer's device tree for a current kernel against the one in Creality's own kernel: the same address, interrupt
and pins for each device, the same pins and polarity for each switch, the same speeds, and voltages that are never lower.
usage: linux/kernel/tree_check.py IMAGE ROOTFS OURS.dtb      IMAGE: Creality's update image, or the file `kernel` out of it
ROOTFS: the root file system from the same image (tools/stock_image.sh); two of its scripts switch pins that no tree names.
Prints ok or FAIL for each claim; exit 0 all ok, 1 something differs, 2 no comparison."""
import math
import re
import struct
import sys

# what, Creality's node, ours, and what has to be equal
DEVICES = [
    ('console', 'uart@2500000', 'serial@2500000', 'address interrupt pins'),
    ('serial port of the main board', 'uart@2500800', 'serial@2500800', 'address interrupt pins'),
    ('serial port of the nozzle board', 'uart@2500c00', 'serial@2500c00', 'address interrupt pins'),
    ('spare serial port', 'uart@2501000', 'serial@2501000', 'address interrupt pins'),
    ('RS485 port', 'uart@2501400', 'serial@2501400', 'address interrupt pins'),
    ('I2C bus of the EEPROM', 'twi@2502400', 'i2c@2502400', 'address interrupt pins'),
    ('I2C bus of the touch panel', 'twi@2502c00', 'i2c@2502c00', 'address interrupt pins'),
    ('eMMC', 'sdmmc@4022000', 'mmc@4022000', 'address interrupt pins bus-width'),
    ('Wi-Fi card', 'sdmmc@4021000', 'mmc@4021000', 'address interrupt pins bus-width'),
    ('network cable', 'eth@4500000', 'ethernet@4500000', 'address interrupt pins'),
    ('USB port 0', 'ehci0-controller@0x04101000', 'usb@4101000', 'address interrupt'),
    ('USB port 0, slow devices', 'ohci0-controller@0x04101400', 'usb@4101400', 'address interrupt'),
    ('USB port 1', 'ehci1-controller@0x04200000', 'usb@4200000', 'address interrupt'),
    ('USB port 1, slow devices', 'ohci1-controller@0x04200400', 'usb@4200400', 'address interrupt'),
    ('temperature sensor', 'ths@02009400', 'thermal-sensor@2009400', 'address'),
    ('clock', 'rtc@7090000', 'rtc@7090000', 'address interrupt'),
    ('watchdog', 'watchdog@20500A0', 'watchdog@20500a0', 'address interrupt'),
    ('Goodix touch panel', 'ctp@14', 'touchscreen@14', 'address'),
]
PORTS = {'serial0': 'serial0', 'serial2': 'serial2', 'serial3': 'serial3', 'serial4': 'serial4', 'serial5': 'serial5',
         'twi1': 'i2c1', 'twi3': 'i2c3'}  # Creality's alias, ours: the number in /dev
# what, Creality's node and property, ours, and whether both name the same level "on"
SWITCHES = [
    ('reset of the network chip', 'eth@4500000', 'phy-rst', 'ethernet-phy@1', 'reset-gpios', False),
    ('interrupt of the touch panel', 'ctp@14', 'ctp_int_port', 'touchscreen@14', 'irq-gpios', True),
    ('reset of the touch panel', 'ctp@14', 'ctp_wakeup', 'touchscreen@14', 'reset-gpios', True),
    ('reset of the other touch panel', 'tlsc6x@2E', 'reset-gpio', 'touchscreen@2e', 'reset-gpios', False),
    ('Wi-Fi chip on', 'rfkill@0/wlan@0', 'wlan_regon', 'wifi-pwrseq', 'reset-gpios', False),
    ('power of the Wi-Fi chip', 'rfkill@0', 'power_en', 'regulator-wifi-pwr', 'gpio', True),
    ('backlight on', 'lcd0@5461000', 'lcd_bl_en', 'backlight', 'enable-gpios', True),
    ('power of the chamber camera', 'usb0-vbus', 'gpio', 'regulator-usb0-vbus', 'gpio', True),
    ('light on the board', 'leds/sys_led', 'gpios', 'leds/sys-led', 'gpios', True),
]


class Node:
    def __init__(self, name, parent):
        self.name, self.parent, self.properties, self.children = name, parent, {}, []

    def walk(self):
        yield self
        for child in self.children:
            yield from child.walk()

    def find(self, path):
        """the one node whose path ends so"""
        wanted = path.split('/')
        found = [node for node in self.walk() if node.path()[-len(wanted):] == wanted]
        if len(found) != 1:
            raise LookupError(f'{len(found)} nodes {path}')
        return found[0]

    def path(self):
        return [*(self.parent.path() if self.parent else []), self.name]

    def cells(self, name):
        value = self.properties.get(name)
        if value is None or len(value) % 4:
            raise LookupError(f'{self.name} has no numbers in {name}')
        return struct.unpack(f'>{len(value) // 4}I', value)

    def texts(self, name):
        return self.properties.get(name, b'').decode('ascii', 'replace').rstrip('\0').split('\0')


def read(blob):
    """the largest device tree in the blob: the update image holds the boot loader's own as well"""
    found, start = [], blob.find(b'\xd0\x0d\xfe\xed')
    while start >= 0:
        try:
            _, total, at, texts, _, version = struct.unpack_from('>6I', blob, start)
            if version == 17 and start + total <= len(blob):
                found.append((total, parse(blob[start:start + total], at, texts)))
        except (struct.error, LookupError, ValueError):
            pass  # the four bytes stood there by chance
        start = blob.find(b'\xd0\x0d\xfe\xed', start + 4)
    if not found:
        raise LookupError('no device tree in it')
    return max(found, key=lambda tree: tree[0])[1]


def parse(blob, at, texts):
    root = node = None
    depth = 0
    while True:
        token, = struct.unpack_from('>I', blob, at)
        at += 4
        if token == 1:
            end = blob.index(b'\0', at)
            child = Node(blob[at:end].decode('ascii', 'replace'), node)
            if node:
                node.children.append(child)
            root, node, depth = root or child, child, depth + 1
            if depth > 64:
                raise LookupError('nodes too deep')
            at = (end + 4) & ~3
        elif token == 2:
            if node is None:
                raise LookupError('a node ends that never began')
            node, depth = node.parent, depth - 1
        elif token == 3:
            length, name = struct.unpack_from('>2I', blob, at)
            if node is None or at + 8 + length > len(blob):
                raise LookupError('a property outside the tree')
            node.properties[blob[texts + name:blob.index(b'\0', texts + name)].decode('ascii', 'replace')] = blob[at + 8:at + 8 + length]
            at = (at + 8 + length + 3) & ~3
        elif token == 9:
            if root is None or node is not None:
                raise LookupError('the tree is cut off')
            return root
        elif token != 4:
            raise LookupError(f'unknown token {token}')


class Tree:
    def __init__(self, blob):
        self.root = read(blob)
        self.find = self.root.find
        self.by_handle = {node.cells('phandle')[0]: node for node in self.root.walk() if 'phandle' in node.properties}

    def address(self, node):
        wide = node.parent.cells('#address-cells')[0]
        value = 0
        for cell in node.cells('reg')[:wide]:
            value = value << 32 | cell
        return value

    def pins(self, node):
        groups = [self.by_handle[handle] for handle in node.cells('pinctrl-0')]
        return sorted(pin for group in groups for pin in group.texts('allwinner,pins' if 'allwinner,pins' in group.properties else 'pins'))

    def aliased(self, name):
        path = self.find('aliases').texts(name)[0]
        if not path:
            raise LookupError(f'no alias {name}')
        return self.address(self.find(path.lstrip('/')))

    def switch(self, node, name):
        _, bank, pin, flags = self.find(node).cells(name)[:4]
        return pin_name(32 * bank + pin), not flags & 1  # the pin, and whether high is on


FACTS = {
    'address': lambda tree, node: hex(tree.address(node)),
    'interrupt': lambda tree, node: node.cells('interrupts')[:2],  # its kind and number; the edge is the driver's matter
    'pins': Tree.pins,
    'bus-width': lambda tree, node: node.cells('bus-width'),
}


def pin_name(number):
    return f'P{chr(65 + number // 32)}{number % 32}'


def claims(stock, ours, script):
    """what, whether it holds, what was seen"""
    def same(what, one, other):
        return what, one == other, f'Creality {one}, ours {other}'

    for what, one, other, facts in DEVICES:
        a, b = stock.find(one), ours.find(other)
        yield f'{what}: switched on', b.texts('status')[0] in ('', 'okay'), b.texts('status')
        for fact in facts.split():
            yield same(f'{what}: {fact}', FACTS[fact](stock, a), FACTS[fact](ours, b))
    for one, other in PORTS.items():
        yield same(f'number of the port {other}', hex(stock.aliased(one)), hex(ours.aliased(other)))
    for what, one, name, other, our_name, level in SWITCHES:
        (pin, high), (our_pin, our_high) = stock.switch(one, name), ours.switch(other, our_name)
        yield same(f'{what}: pin', pin, our_pin)
        yield f'{what}: level', (high == our_high) == level, f'Creality high={high}, ours high={our_high}'

    wake = ours.find('wifi@1').cells('interrupts')
    yield same('Wi-Fi chip wakes the processor: pin', stock.switch('rfkill@0/wlan@0', 'wlan_hostwake')[0], pin_name(32 * wake[0] + wake[1]))
    yield same('Wi-Fi chip gets its clock: pins', stock.pins(stock.find('rfkill@0')), ours.pins(ours.find('wifi-pwrseq')))

    screen, panel, touch = ours.find('chosen/framebuffer@5c91f000'), stock.find('lcd0@5461000'), ours.find('touchscreen@14')
    size = panel.cells('lcd_x') + panel.cells('lcd_y')
    yield same('picture: width and height', size, screen.cells('width') + screen.cells('height'))
    yield same('touch panel: width and height', size, touch.cells('touchscreen-size-x') + touch.cells('touchscreen-size-y'))
    other, ours_other = stock.find('tlsc6x@2E'), ours.find('touchscreen@2e')
    yield same('other touch panel: address', other.cells('reg'), ours_other.cells('reg'))
    bank, pin = ours_other.cells('interrupts')[:2]
    yield same('other touch panel: interrupt', stock.switch('tlsc6x@2E', 'irq-gpio')[0], pin_name(32 * bank + pin))
    yield same('other touch panel: width and height', other.cells('TP_MAX_X') + other.cells('TP_MAX_Y'),
               ours_other.cells('touchscreen-size-x') + ours_other.cells('touchscreen-size-y'))
    _, channel, period, inverted = ours.find('backlight').cells('pwms')
    yield same('backlight: PWM, period in ns, inverted', (*panel.cells('lcd_pwm_ch'), 10**9 // panel.cells('lcd_pwm_freq')[0], *panel.cells('lcd_pwm_pol')),
               (channel, period, inverted))
    pin, high = ours.switch('buzzer', 'gpios')
    yield same('buzzer: pin', stock.pins(stock.find('pwm6@2000c16')), [pin])
    yield 'buzzer: off is low', high, 'off is high'
    numbers = dict(re.findall(r'^(USB_\w+)=(\d+)$', script, re.MULTILINE))  # in usb_host_5v.sh, which sets both to 0 at each start
    bank, pin, _ = (hub := ours.find('usb-hub-reset-hog')).cells('gpios')
    yield same('reset of the USB hub: pin', pin_name(int(numbers.get('USB_HUB_RST', 0))), pin_name(32 * bank + pin))
    yield 'reset of the USB hub: low', 'output-low' in hub.properties, 'not output-low'
    for what, name, regulator in (('USB stick', 'USB_P_EN1', 'regulator-usb1-vbus'), ('nozzle camera', 'USB_P_EN3', 'regulator-nozzle-camera')):
        pin, high = ours.switch(regulator, 'gpio')
        yield same(f'power of the {what}: pin', pin_name(int(numbers.get(name, 0))), pin)
        yield f'power of the {what}: low is on', not high, 'high is on'

    clock = ours.find('clock-controller@2001000').cells('assigned-clock-rates')[0]
    speed = clock / 16 / round(clock / 16 / 230400)
    yield 'serial ports: 230400 baud within 2 %', math.isclose(speed, 230400, rel_tol=0.02), f'{speed:.0f}'

    yield same('voltage of the processor: PWM, period in ns, inverted', stock.find('vdd-cpu').cells('pwms')[1:], ours.find('regulator-vdd-cpu').cells('pwms')[1:])
    limit = stock.find('vdd-cpu').cells('regulator-max-microvolt')[0]
    yield same('voltage of the processor: highest', limit, ours.find('regulator-vdd-cpu').cells('regulator-max-microvolt')[0])
    steps = {step.cells('opp-hz')[1]: step for step in stock.find('cpu-opp-table').children}
    every_grade = max(step.cells('opp-supported-hw')[0] for step in steps.values())
    for step in ours.find('opp-table-cpu').children:
        rate, voltage = step.cells('opp-hz')[1], step.cells('opp-microvolt')[0]
        needed = max((theirs for name in steps[rate].properties if name.startswith('opp-microvolt') for theirs in steps[rate].cells(name)),
                     default=0) if rate in steps else 0
        yield (f'processor at {rate // 10**6} MHz: allowed for every grade of the chip',
               rate in steps and steps[rate].cells('opp-supported-hw')[0] == every_grade, 'one grade alone, or not at all, in Creality\'s table')
        yield f'processor at {rate // 10**6} MHz: enough voltage', needed <= voltage <= limit, f'Creality up to {needed}, ours {voltage}'

    kept = [node.cells('reg') for node in ours.find('reserved-memory').children]
    for node in stock.find('reserved-memory').children:
        _, first, _, size = node.cells('reg')
        if first >= 0x40000000:  # the rest is memory inside the DSP
            yield (f'memory kept free: {node.name}', any(begin <= first and first + size <= begin + length for begin, length in kept),
                   f'{first:#x} is Linux\'s in ours')


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        with open(sys.argv[1], 'rb') as image, open(f'{sys.argv[2]}/usr/bin/usb_host_5v.sh') as script, open(sys.argv[3], 'rb') as tree:
            compared = claims(Tree(image.read()), Tree(tree.read()), script.read())
        failed = 0
        for what, good, seen in compared:
            print(f'ok   {what}' if good else f'FAIL {what}: {seen}')
            failed += not good
    except (OSError, LookupError, ValueError, ArithmeticError) as reason:
        print(f'tree_check.py: {reason}', file=sys.stderr)
        return 2
    return int(failed > 0)


if __name__ == '__main__':
    sys.exit(main())
