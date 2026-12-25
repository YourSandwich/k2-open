#!/usr/bin/env python3
"""USB devices for the emulated machine of linux/test_disk.sh. Linux's own drivers run them: this program is the device at the
other end of a socket, which Linux takes for one that is plugged into another computer (USB/IP, vhci_hcd).
usage: emulated_usb.py chamber FILM | nozzle FILM | bluetooth      runs until it is ended
chamber sends H.264 and nozzle JPEG, the pictures of FILM again and again: a file with 4 bytes of length before each."""
import select
import socket
import struct
import subprocess
import sys
import time

CONTROLLER = '/sys/devices/platform/vhci_hcd.0/attach'
HIGH_SPEED = 3
SUBMIT, UNLINK, SUBMITTED, UNLINKED = 1, 2, 3, 4  # USB/IP's four messages
STALL, ENDED = -32, -104
DEVICE, CONFIGURATION, STRING, INTERFACE, ENDPOINT, TOGETHER, CLASS_PART = 1, 2, 3, 4, 5, 11, 0x24
BULK, INTERRUPT = 2, 3
FROM_DEVICE = 0x80


def part(kind, form, *values):
    """one descriptor: its length, its kind, its fields"""
    return struct.pack(f'<BB{form}', 2 + struct.calcsize(f'<{form}'), kind, *values)


def endpoint(address, kind, size, interval=0):
    return part(ENDPOINT, 'BBHB', address, kind, size, interval)


class Device:
    """a device with one configuration; port is its place on the controller"""
    name, port, device_class, configuration = '', 0, (0, 0, 0), b''

    def descriptor(self, kind, index):
        if kind == DEVICE:  # 1209:0001 is free for tests
            return part(DEVICE, 'HBBBBHHHBBBB', 0x200, *self.device_class, 64, 0x1209, 1, 0x100, 0, 1, 0, 1)
        if kind == CONFIGURATION:
            return self.configuration
        if kind == STRING:
            return part(STRING, 'H', 0x409) if index == 0 else part(STRING, f'{2 * len(self.name)}s', self.name.encode('utf-16le'))
        return None

    def control(self, kind, request, value, index, data):
        """the answer to a request on endpoint 0, None when the device refuses it"""
        if (kind, request) == (FROM_DEVICE, 6):
            return self.descriptor(value >> 8, value & 0xff)
        return b'' if kind < 3 else None  # what Linux sets: configuration, interface, an endpoint's halt

    def send(self, number, length) -> bytes | None:
        """up to length bytes from an endpoint, None while there are none"""

    def configure(self, interfaces, *parts):
        body = b''.join(parts)
        self.configuration = struct.pack('<BBHBBBBB', 9, CONFIGURATION, 9 + len(body), interfaces, 1, 0, 0x80, 50) + body


class Camera(Device):
    """a camera by the USB Video Class 1.1 that sends each picture in pieces over a bulk endpoint"""
    device_class = 0xef, 2, 1
    PIECE, PICTURE = 16384, 500000  # the most of each that it announces

    def __init__(self, name, port, form, size, rate, film):
        self.name, self.port, self.pause, self.film = name, port, 1 / rate, film
        self.number = self.place = 0
        self.next = 0.0
        interval = 10000000 // rate
        self.settings = struct.pack('<HBBIHHHHHIIIBBBB', 1, 1, 1, interval, 0, 0, 0, 0, 0, self.PICTURE, self.PIECE, 1000000, 0, 0, 0, 0)
        if form == 'H264':
            guid = b'H264\x00\x00\x10\x00\x80\x00\x00\xaa\x00\x38\x9b\x71'
            pictures = (part(CLASS_PART, 'BBB16s7B', 0x10, 1, 1, guid, 16, 1, 16, 9, 0, 0, 1)
                        + part(CLASS_PART, 'BBBHHIIIBII', 0x11, 1, 0, *size, 1000000, 8000000, interval, 1, 0, interval))
        else:
            pictures = (part(CLASS_PART, '9B', 6, 1, 1, 1, 1, 0, 0, 0, 0)
                        + part(CLASS_PART, 'BBBHHIIIIBI', 7, 1, 0, *size, 1000000, 8000000, self.PICTURE, interval, 1, interval))
        pictures += part(CLASS_PART, '4B', 0x0d, 1, 1, 4)
        units = (part(CLASS_PART, 'BBHBBHHHB3s', 2, 1, 0x201, 0, 0, 0, 0, 0, 3, bytes(3)) + part(CLASS_PART, 'BBHBBB', 3, 2, 0x101, 0, 1, 0))
        self.configure(2, part(TOGETHER, '6B', 0, 2, 0x0e, 3, 0, 1),
                       part(INTERFACE, '7B', 0, 0, 0, 0x0e, 1, 0, 1), part(CLASS_PART, 'BHHIBB', 1, 0x110, 13 + len(units), 1000000, 1, 1), units,
                       part(INTERFACE, '7B', 1, 0, 1, 0x0e, 2, 0, 0),
                       part(CLASS_PART, 'BBHBBBBBBBB', 1, 1, 14 + len(pictures), 0x81, 0, 2, 0, 0, 0, 1, 0), pictures,
                       endpoint(0x81, BULK, 512))

    def control(self, kind, request, value, index, data):
        if kind == 0xa1 and value >> 8 in (1, 2):  # what the video is to be, and what it is
            return {0x85: struct.pack('<H', len(self.settings)), 0x86: b'\x03'}.get(request, self.settings)
        if kind == 0x21 and value >> 8 in (1, 2):
            self.number = self.place = 0
            return b''
        return super().control(kind, request, value, index, data)

    def send(self, number, length):
        if self.place == 0 and time.monotonic() < self.next:
            return None
        picture = self.film[self.number % len(self.film)]
        piece = picture[self.place:self.place + length - 2]
        self.place += len(piece)
        last = self.place == len(picture)
        head = bytes([2, 0x80 | last << 1 | self.number & 1])
        if last:
            self.number, self.place = self.number + 1, 0
            self.next = max(self.next + self.pause, time.monotonic())
        return head + piece


class Bluetooth(Device):
    """a stick of Bluetooth 4.0 that says yes to every command"""
    name, port, device_class = 'emulated Bluetooth stick', 2, (0xe0, 1, 1)
    ANSWERS = {0x1001: struct.pack('<BHBHH', 6, 0, 6, 0xffff, 0),  # its version
               0x1005: struct.pack('<HBHH', 1021, 64, 8, 8),  # its buffers
               0x1009: bytes.fromhex('0153005e0000')}  # its address, one that is kept for documents

    def __init__(self):
        self.events = b''
        self.configure(1, part(INTERFACE, '7B', 0, 0, 3, 0xe0, 1, 1, 0), endpoint(0x81, INTERRUPT, 16, 4), endpoint(0x82, BULK, 512), endpoint(0x02, BULK, 512))

    def control(self, kind, request, value, index, data):
        if kind != 0x20:
            return super().control(kind, request, value, index, data)
        command = int.from_bytes(data[:2], 'little')
        answer = bytes(1) + self.ANSWERS.get(command, b'').ljust(248, b'\0')
        self.events += struct.pack('<BBBH', 0x0e, 3 + len(answer), 1, command) + answer
        return b''

    def send(self, number, length):
        if number != 1 or not self.events:
            return None
        piece, self.events = self.events[:length], self.events[length:]
        return piece


def receive(link, length):
    data = b''
    while len(data) < length:
        piece = link.recv(length - len(data))
        if not piece:
            sys.exit('Linux has let the device go')
        data += piece
    return data


def serve(link, device):
    def answer(kind, transfer, status, data=b'', done=0):
        link.sendall(struct.pack('>5I5i8x', kind, transfer, 0, 0, 0, status, len(data) or done, 0, 0, 0) + data)

    waiting = []  # transfers from the device that it has no answer for so far
    while True:
        for transfer in list(waiting):
            number, place, length = transfer
            data = device.send(place, length)
            if data is not None:
                waiting.remove(transfer)
                answer(SUBMITTED, number, 0, data)
        if not select.select([link], [], [], 0.005 if waiting else None)[0]:
            continue
        kind, number, _, inward, place, first, length, _, _, _, setup = struct.unpack('>5I5i8s', receive(link, 48))
        if kind == UNLINK:
            found = [transfer for transfer in waiting if transfer[0] == first]
            waiting = [transfer for transfer in waiting if transfer[0] != first]
            answer(UNLINKED, number, ENDED if found else 0)
            continue
        data = b'' if inward else receive(link, length)
        if place == 0:
            asked, request, value, index, _ = struct.unpack('<BBHHH', setup)
            reply = device.control(asked, request, value, index, data)
            if reply is None:
                answer(SUBMITTED, number, STALL)
            else:
                answer(SUBMITTED, number, 0, reply[:length] if inward else b'', len(data))
        elif inward:
            waiting.append((number, place, length))
        else:
            answer(SUBMITTED, number, 0, done=len(data))


def pictures(path):
    with open(path, 'rb') as file:
        while head := file.read(4):
            yield file.read(int.from_bytes(head, 'little'))


def main():
    match sys.argv[1:]:
        case ['chamber', film]:
            device = Camera('emulated chamber camera', 0, 'H264', (1920, 1080), 15, list(pictures(film)))
        case ['nozzle', film]:
            device = Camera('emulated nozzle camera', 1, 'JPEG', (1600, 1200), 5, list(pictures(film)))
        case ['bluetooth']:
            device = Bluetooth()
        case _:
            sys.exit(__doc__)
    subprocess.run(['modprobe', 'vhci-hcd'], check=True)
    ours, linux = socket.socketpair()
    with open(CONTROLLER, 'w') as controller:
        controller.write(f'{device.port} {linux.fileno()} {device.port + 1} {HIGH_SPEED}')
    linux.close()
    serve(ours, device)


if __name__ == '__main__':
    main()
