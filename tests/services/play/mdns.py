"""The scene of mdns: a network card of the container's own, clients that ask for every kind of record and send broken packets, both
signals, and the program's other modes against itself. Its addresses are those that are set aside for examples."""
import signal
import socket
import struct
import subprocess

from stage import Program, note, until

ADDRESS, GROUP, PORT = '192.0.2.7', '224.0.0.251', 5353
SERVICE, HOST = '_Creality-TEST._udp.local', 'K2Plus-TEST'
PTR, A, TXT, AAAA, SRV, ANY = 12, 1, 16, 28, 33, 255
UNICAST = 0x8000
KNOWN = f'{SERVICE}.'
NAMES = (('_services._dns-sd._udp.local.', PTR), (KNOWN, PTR), (f'{HOST}.{KNOWN}', SRV), (f'{HOST}.local.', A), (f'{HOST}.local.', AAAA),
         (f'{HOST}.{KNOWN}', TXT), (KNOWN, ANY), (f'{HOST}.{KNOWN}', ANY), (f'{HOST}.local.', ANY), (KNOWN.upper(), PTR), (KNOWN, A),
         ('nobody.local.', ANY), ('_services._dns-sd._udp.local.', ANY))


def ip(*words):
    subprocess.run(['/sbin/ip', *words], check=True)


def name(text):
    return b''.join(bytes([len(part)]) + part.encode() for part in text.rstrip('.').split('.')) + b'\0'


def query(text, kind, rclass=1, number=0):
    return struct.pack('>6H', number, 0, 1, 0, 0, 0) + name(text) + struct.pack('>2H', kind, rclass)


class Client:
    """A socket that hears the group, or with port 0 only what is sent to itself."""

    def __init__(self, port):
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.settimeout(60)
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
        self.socket.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(ADDRESS))
        self.socket.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_LOOP, 1)
        self.socket.bind((GROUP if port else ADDRESS, port))
        if port:
            self.socket.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton(GROUP) + socket.inet_aton(ADDRESS))

    def send(self, data):
        self.socket.sendto(data, (GROUP, PORT))

    def hear(self, last):
        """Writes down what comes until a packet that answers the question `last`."""
        while True:
            data, sender = self.socket.recvfrom(4096)
            if data[2:4] == b'\x84\0':  # an answer
                note(f'  < {"5353" if sender[1] == PORT else "other"} {data.hex()}')
                if last(data):
                    return


def serve(*options):
    program = Program('/usr/bin/mdns', '--service', SERVICE, '--port', '5353', '--hostname', HOST, *options)
    until(lambda: b'Sending announce' in program.text, 'announce')
    return program


def finish(program, end):
    if end:
        program.process.send_signal(end)
    status, text = program.end()
    note(f'{end.name if end else "by itself"}: ended with {status}, printed:\n{text}')


program = Program('/usr/bin/mdns', '--service', SERVICE, '--port', '5353', '--hostname', HOST)
until(lambda: b'no ip addr' in program.text, 'the wait for an address')
ip('link', 'add', 'eth0', 'address', '02:00:00:00:00:07', 'type', 'dummy')  # a made-up one, or each run prints another
ip('link', 'set', 'eth0', 'multicast', 'on', 'up')
ip('addr', 'add', '2001:db8::7/64', 'dev', 'eth0', 'nodad')
ip('addr', 'add', f'{ADDRESS}/24', 'dev', 'eth0')
ip('route', 'add', 'default', 'dev', 'eth0')
group = Client(PORT)
own = Client(0)
until(lambda: b'Sending announce' in program.text, 'announce')


def marked(number):  # each question is followed by a known one with a number of its own, answered to this socket alone
    own.send(query(KNOWN, PTR, 1 | UNICAST, number))
    own.hear(lambda data: data[:2] == struct.pack('>H', number))


for number, (text, kind) in enumerate(NAMES, 1):
    for rclass in (1, 1 | UNICAST):
        note(f'> {text} {kind} {rclass:#x}')
        own.send(query(text, kind, rclass, 0x100))
        marked(number)
good = query(KNOWN, PTR)
broken = (b'', b'\0' * 11, good[:20], good[:-1], struct.pack('>6H', 0, 0, 9, 0, 0, 0) + good[12:], struct.pack('>6H', 0, 0, 1, 0, 0, 0) + b'\xc0\x0c\0\x0c\0\1',
          struct.pack('>6H', 0, 0, 1, 0, 0, 0) + b'\x3f' * 40, good[:12] + b'\xff' * 30, struct.pack('>6H', 0, 0x8400, 0, 1, 0, 0) + good[12:])
for number, data in enumerate(broken, 0x200):
    note(f'> {data.hex()}')
    own.send(data)
    marked(number)
finish(program, signal.SIGINT)
group.socket.settimeout(2)
note('the group heard:')
try:
    group.hear(lambda data: False)
except socket.timeout:
    pass

server = serve()
finish(Program('/usr/bin/mdns', '--query', KNOWN), None)
finish(Program('/usr/bin/mdns', '--query', 'SRV', f'{HOST}.{KNOWN}', 'A', f'{HOST}.local.', 'TXT'), None)
finish(Program('/usr/bin/mdns', '--discovery'), None)
dump = Program('/usr/bin/mdns', '--dump')
until(lambda: b'for mDNS dump' in dump.text, 'dump')
for number, (text, kind) in enumerate(NAMES[:3], 1):
    group.send(query(text, kind))
    until(lambda: min(dump.text.count(b'Question'), dump.text.count(b'Answer')) == number, 'dump of a question and its answer')
finish(dump, signal.SIGINT)
finish(server, signal.SIGTERM)
