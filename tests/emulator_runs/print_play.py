"""Play klippy's side of one small print, because a klippy without boards cannot print.

usage: print_play.py <path>      start.sh starts it before uds_proxy.py when K2_BOOT_ASK is "print"
It takes klippy's socket <path> over as uds_proxy.py does and passes every message on. filament_conflict_check, the
first request of a print, begins the play: from then on klippy gets no request that moves, heats or ends a print, and
master-server gets klippy's empty result at once. SDCARD_PRINT_FILE starts the updates that klippy's virtual_sdcard.py
and print_stats.py send during a print, LAYERS of them, then the end. Their numbers are the same in every run.
"""
import json, os, re, socket, sys, threading, time

PLAYED = ('gcode/', 'fast/', 'pause_resume/', 'breakheater')
START = re.compile(r"SDCARD_PRINT_FILE FILENAME=['\"](.+?)['\"]")
GCODES = '/mnt/UDISK/printer_data/gcodes'  # klippy's virtual_sdcard folder
LAYERS, STEP = 10, 2  # updates of the print, seconds between them


class Play:
    def __init__(self, client, klippy):
        self.client, self.klippy, self.on, self.lock = client, klippy, False, threading.Lock()

    def tell(self, message):
        with self.lock:
            self.client.sendall(json.dumps(message, separators=(',', ':')).encode() + b'\x03')

    def status(self, **objects):
        now = time.clock_gettime(time.CLOCK_MONOTONIC_RAW)
        self.tell({'method': 'process_status_update', 'params': {'eventtime': now, 'status': objects}})

    def say(self, text):
        self.tell({'method': 'process_gcode_response', 'params': {'response': text}})

    def answered(self, request):
        """Whether the play answers this request of master-server's, so that klippy must not get it."""
        method = request.get('method', '')
        result = {}
        if method == 'filament_conflict_check':
            self.on = True
            result = {'conflict': False, 'extruder': False, 'five_way': False}
        elif not (self.on and method.startswith(PLAYED)):
            return False
        self.tell({'id': request['id'], 'result': result})
        script = request.get('params', {}).get('script', '')
        if re.search(r'\bG28\b', script):
            self.status(toolhead={'homed_axes': 'xyz'})
        started = START.search(script)
        if started:
            threading.Thread(target=self.printing, args=(started[1],), daemon=True).start()
        return True

    def printing(self, name):
        path = os.path.join(GCODES, name)
        size = os.path.getsize(path)
        self.say(f'File opened:{name} Size:{size}')
        self.say('File selected')
        for layer in range(1, LAYERS + 1):
            self.status(
                print_stats={'filename': name, 'state': 'printing', 'total_duration': 60.0 * layer, 'print_duration': 50.0 * layer,
                             'filament_used': 12.5 * layer},
                virtual_sdcard={'file_path': path, 'is_active': True, 'progress': layer / LAYERS, 'file_position': size * layer // LAYERS,
                                'file_size': size, 'layer': layer, 'layer_count': LAYERS})
            time.sleep(STEP)
        self.say('Done printing file')
        self.status(print_stats={'state': 'complete'}, virtual_sdcard={'file_path': None, 'is_active': False})


def messages(connection):
    rest = b''
    while data := connection.recv(65536):
        *whole, rest = (rest + data).split(b'\x03')
        yield from whole


def to_klippy(play):
    for message in messages(play.client):
        if not play.answered(json.loads(message)):
            play.klippy.sendall(message + b'\x03')
    play.klippy.shutdown(socket.SHUT_WR)


def to_client(play):
    for message in messages(play.klippy):
        with play.lock:
            try:
                play.client.sendall(message + b'\x03')
            except BrokenPipeError:  # master-server is stopped before klippy
                return
    play.client.shutdown(socket.SHUT_WR)


path = sys.argv[1]
while not os.path.exists(path):
    time.sleep(0.1)
os.rename(path, path + '.klippy')
server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
server.bind(path)
server.listen(8)
while True:
    client, _ = server.accept()
    klippy = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    klippy.connect(path + '.klippy')
    play = Play(client, klippy)
    for side in (to_klippy, to_client):
        threading.Thread(target=side, args=(play,), daemon=True).start()
