"""world.py PLACE COMMAND...: runs COMMAND beside what answers on the printer's own ports: Moonraker, Fluidd and the web pages.
PLACE/world.json says how the printer is: {"print": "standby", "busy": "Idle", "targets": [0, 0], "klipper": "ready", "closed": [80]}."""
import fcntl
import http.server
import json
import pathlib
import socket
import struct
import subprocess
import sys
import threading

SIOCSIFFLAGS, IFF_UP = 0x8914, 1
place = pathlib.Path(sys.argv[1])
world = {'print': 'standby', 'busy': 'Idle', 'targets': [0, 0], 'klipper': 'ready', 'closed': []}
if (place / 'world.json').exists():
    world.update(json.loads((place / 'world.json').read_text()))


class Page(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = {'text': 'a page'}
        if self.path.startswith('/printer/objects/query'):
            nozzle, bed = world['targets']
            body = {'result': {'status': {'print_stats': {'state': world['print']}, 'idle_timeout': {'state': world['busy']},
                                          'webhooks': {'state': world['klipper']},
                                          'extruder': {'target': nozzle}, 'heater_bed': {'target': bed}}}}
        elif self.path == '/printer/info':
            body = {'result': {'state': world['klipper']}}
        elif self.server.server_port == 80 and self.path != '/info':
            self.send_error(404)
            return
        data = json.dumps(body).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *_):
        pass


with socket.socket() as control:
    fcntl.ioctl(control, SIOCSIFFLAGS, struct.pack('16sH14x', b'lo', IFF_UP))
for port in {80, 4408, 7125, 9999} - set(world['closed']):
    threading.Thread(target=http.server.HTTPServer(('127.0.0.1', port), Page).serve_forever, daemon=True).start()
sys.exit(subprocess.run(sys.argv[2:]).returncode)
