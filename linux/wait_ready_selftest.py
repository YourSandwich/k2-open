"""Checks what wait_ready.py says and returns for runs of klippy states, against a stand-in socket and bus record."""
import concurrent.futures, itertools, json, pathlib, socket, subprocess, sys, tempfile, threading

TOOL = pathlib.Path(__file__).with_name('wait_ready.py')
STARTUP, SHUTDOWN = ('startup', 'starting', ''), ('shutdown', 'key798', '')
ERROR = ('error', "No module named 'extras.box_wrapper'", '')
READY, NO_MOTORS, NO_BOX = ('ready', 'Printer is ready', 'mb'), ('ready', '', 'b'), ('ready', '', 'm')
CASES = [  # name, the states klippy answers with (the last one stays), the box answers, seconds to hold, output, exit status
    ('ready that holds', [STARTUP, READY], True, 2, 'ready with its motors, its CFS box answered', 0),
    ('ready, but the box is silent on the bus', [READY], False, 2, 'ready with its motors, its CFS box answered 0 times in 2 s', 1),
    ('ready that ends in a shutdown', [READY, SHUTDOWN], True, 3, 'ready, then shutdown: key798', 1),
    ('ready that starts over', [READY, STARTUP], True, 3, 'ready, then startup: starting', 1),
    ('motors that never come', [NO_MOTORS], True, 2, 'not ready after 5 s, ready without its motors', 1),
    ('motors that give up', [NO_MOTORS, NO_MOTORS, SHUTDOWN], True, 2, 'ready, then shutdown: key798', 1),
    ('a box that never comes', [NO_BOX], True, 2, 'not ready after 5 s, ready without its CFS box', 1),
    ('an error while starting', [STARTUP, ERROR], True, 2, "error: No module named 'extras.box_wrapper'", 1),
    ('a start without an end', [STARTUP], True, 1, 'not ready after 5 s, startup: starting', 1),
]


def serve(listener, states, bus_log):
    states = itertools.chain(states, itertools.repeat(states[-1]))
    parts = ''
    while True:
        try:
            client, _ = listener.accept()
        except OSError:
            return
        with client:
            if json.loads(client.recv(4096)[:-1])['method'] == 'info':
                state, message, parts = next(states)
                result = {'state': state, 'state_message': message}
            else:
                result = {'status': {'motor_control': {'motor_ready': 'm' in parts},
                                     'box': {'T1': {'state': 'connect' if 'b' in parts else 'None'}}}}
            if bus_log:
                with open(bus_log, 'a') as log:
                    log.write('1.0 klippy f7010800ff0a5e\n1.1 cfs1 f7010800ff0a5e\n')
            client.sendall(json.dumps({'id': 1, 'result': result}).encode() + b'\x03')


def run(states, answering, hold):
    with tempfile.TemporaryDirectory() as folder, socket.socket(socket.AF_UNIX) as listener:
        path, bus_log = f'{folder}/s', pathlib.Path(folder, 'rs485.log')
        bus_log.write_text('termios []\n')
        listener.bind(path)
        listener.listen()
        threading.Thread(target=serve, args=(listener, states, answering and bus_log), daemon=True).start()
        done = subprocess.run([sys.executable, TOOL, path, bus_log, '5', str(hold)], check=False, capture_output=True, text=True)
        return done.stdout.strip() + done.stderr, done.returncode


with concurrent.futures.ThreadPoolExecutor(len(CASES)) as pool:
    results = pool.map(run, *zip(*[(states, answering, hold) for _, states, answering, hold, _, _ in CASES]))
failed = 0
for (name, _, _, _, output, status), (said, returned) in zip(CASES, results):
    good = said.startswith(output) and returned == status
    failed += not good
    print('ok  ' if good else 'FAIL', name, '' if good else (said, returned))
sys.exit(failed != 0)
