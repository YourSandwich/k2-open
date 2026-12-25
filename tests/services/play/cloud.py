"""A made-up cloud for the scene of app-server, on the loopback of a container without a network: a name server that answers every
name with 127.0.0.1, HTTP with and without TLS, and MQTT. The ports come out of stock's library; no name of a server stands here."""
import json
import re
import socket
import ssl
import struct
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

LIBRARY = Path('/usr/lib/libcrealitycloud.so')
CHANGES = ('__CXY_REQUESTID_', 'Content-Length')  # headers that a clock or a random number is in, here or in the body
CONNECT, CONNACK, PUBLISH, SUBSCRIBE, SUBACK, PINGREQ, PINGRESP, DISCONNECT = 1, 2, 3, 8, 9, 12, 13, 14


def crc64(data):
    """The checksum that the object storage sends with a file: ECMA-182, the bits reversed."""
    crc = 0xffffffffffffffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = crc >> 1 ^ (0xc96c5795d7870f42 if crc & 1 else 0)
    return crc ^ 0xffffffffffffffff


class Cloud:
    """answers: path of a request to a text or to what becomes JSON. files: path to name and content.
    seen(channel, text) hears of every request and every MQTT packet, published(topic, text) of every value the printer sends."""

    def __init__(self, certificate, seen, published):
        self.answers, self.files, self.seen, self.published = {}, {}, seen, published
        self.client = None
        self.lock = threading.Lock()
        self.tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.tls.load_cert_chain(certificate)
        names = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        names.bind(('127.0.0.1', 53))
        Path('/etc/resolv.conf').write_text('nameserver 127.0.0.1\n')
        self.run(self.answer_names, names)
        for port, secure in ((80, False), (443, True)):
            self.serve_http(port, secure)
        for port in {int(port) for port in re.findall(rb'\0[\w.-]+:(\d{2,5})\0', LIBRARY.read_bytes())}:
            self.run(self.accept, socket.create_server(('127.0.0.1', port)))

    @staticmethod
    def run(function, *arguments):
        threading.Thread(target=function, args=arguments, daemon=True).start()

    @staticmethod
    def answer_names(names):
        while True:
            question, asker = names.recvfrom(512)
            end = question.index(0, 12) + 5
            is_address = question[end - 4:end - 2] == b'\0\1'
            head = question[:2] + struct.pack('>5H', 0x8180, 1, is_address, 0, 0)
            answer = struct.pack('>3HIH4B', 0xc00c, 1, 1, 60, 4, 127, 0, 0, 1) if is_address else b''
            names.sendto(head + question[12:end] + answer, asker)

    def serve_http(self, port, secure):
        cloud = self

        class Handler(BaseHTTPRequestHandler):
            def do_POST(self):
                cloud.answer(self, self.rfile.read(int(self.headers.get('Content-Length') or 0)))

            do_GET = do_POST

            def log_message(self, *_):
                pass

        server = ThreadingHTTPServer(('127.0.0.1', port), Handler)
        if secure:
            server.socket = self.tls.wrap_socket(server.socket, server_side=True)
        self.run(server.serve_forever)

    def answer(self, request, body):
        path = request.path.partition('?')[0]
        text = body.decode(errors='backslashreplace')
        if boundary := re.search('boundary=(.*)', request.headers.get('Content-Type') or ''):
            text = text.replace(boundary[1], '*')
        text = re.sub('"sign":"[0-9a-f]*"', '"sign":"*"', text)
        heads = ''.join(f'\n    {name}: {value.partition("boundary=")[0]}' for name, value in request.headers.items() if name not in CHANGES)
        self.seen('http', f'{request.command} {request.path}{heads}\n    {text}')
        answer, more = self.answers.get(path), {}
        if path in self.files:
            name, answer = self.files[path]
            more = {'Content-Disposition': f'attachment;filename="{name}"', 'x-oss-hash-crc64ecma': str(crc64(answer))}
        if isinstance(answer, dict):
            answer = json.dumps(answer)
        if isinstance(answer, str):
            answer = answer.encode()
        request.send_response(404 if answer is None else 200)
        for name, value in {**more, 'Content-Length': str(len(answer or b''))}.items():
            request.send_header(name, value)
        request.end_headers()
        request.wfile.write(answer or b'')

    def accept(self, server):
        while True:
            client = server.accept()[0]
            self.run(self.talk, client)

    def talk(self, client):
        """One MQTT connection, quality 0 alone: that is all the library uses."""
        stream = client.makefile('rb')
        try:
            while head := stream.read(1):
                length = shift = 0
                more = True
                while more:
                    byte = stream.read(1)[0]
                    length, shift, more = length | (byte & 127) << shift, shift + 7, byte & 128
                self.packet(client, head[0], stream.read(length))
        except OSError:
            pass
        self.seen('mqtt', 'closed')

    def packet(self, client, head, data):
        kind = head >> 4
        if kind == CONNECT:
            # Without the version: the library tries 3.1.1 and then 3.1, and after a broken connection either one comes through.
            self.seen('mqtt', f'connect {data[3 + struct.unpack_from(">H", data)[0]:]!r}')
            self.client = client
            self.send(CONNACK << 4, b'\0\0')
        elif kind == SUBSCRIBE:
            self.seen('mqtt', f'subscribe {data[2:]!r}')
            self.send(SUBACK << 4, data[:2] + b'\0')
        elif kind == PINGREQ:
            self.send(PINGRESP << 4, b'')
        elif kind == PUBLISH:
            end = 2 + struct.unpack_from('>H', data)[0]
            topic, text = data[2:end].decode(), data[end:].decode(errors='backslashreplace')
            if 'telemetry' in topic:  # the library sends the next ones only after these have come back
                self.publish(topic, text)
            self.published(topic, text)
        else:
            self.seen('mqtt', 'disconnect' if kind == DISCONNECT else f'packet {head:#x} {data!r}')

    def send(self, head, data):
        length, left = b'', len(data)
        while left > 127:
            length, left = length + bytes([left & 127 | 128]), left >> 7
        with self.lock:
            self.client.sendall(bytes([head]) + length + bytes([left]) + data)

    def publish(self, topic, text):
        self.send(PUBLISH << 4, struct.pack('>H', len(topic)) + topic.encode() + text.encode())
