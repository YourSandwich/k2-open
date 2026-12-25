"""Self-test for gcode/client.py against a stand-in klippy socket: ready gating, order, errors, timeout, close, the
print wait.

usage: python3 tests/emulator_runs/gcode_selftest.py
"""
import json, runpy, socket, subprocess, sys, tempfile, threading, time
from pathlib import Path

CLIENT = Path(__file__).with_name('gcode') / 'client.py'
SCRIPT = '; a comment\n\n;@sleep 0.2\nM115\nBAD\n;@timeout 0.3\nHANG\nM400\n'
ERROR = {'error': 'WebRequestError', 'message': 'bad'}
STATES = []  # (print_stats state, output pushed with it) the stand-in answers objects/query with, the last repeated
STOP = []  # a path the stand-in creates as it answers the next objects/query: a stop file that comes mid-wait


def frame(*messages):
    return b''.join(json.dumps(m).encode() + b'\x03' for m in messages)


def answer(request):
    """The stand-in's bytes for a request, or None to close the connection."""
    if request['method'] == 'objects/query':
        state, output = STATES.pop(0) if len(STATES) > 1 else STATES[0]
        if STOP:
            Path(STOP.pop()).touch()
        return frame(*([{'params': {'response': output}}] if output else []),
                     {'id': request['id'], 'result': {'eventtime': 1., 'status': {'print_stats': {'state': state}}}})
    script, reply = request['params'].get('script'), {'id': request['id'], 'result': {}}
    if script == 'M115':  # output, the reply, then output while nothing is in flight
        return frame({'params': {'response': 'FIRMWARE_VERSION:v1'}}, reply, {'params': {'response': 'late'}})
    if script == 'BAD':
        return frame({'params': {'response': '!! bad'}}, {'id': request['id'], 'error': ERROR})
    if script == 'HANG':
        return b''
    if script == 'QUIT':
        return None
    return frame(reply)


def serve(server, seen):
    conn, _ = server.accept()
    seen.append(('accepted', time.monotonic()))
    rest = b''
    while data := conn.recv(65536):
        *messages, rest = (rest + data).split(b'\x03')
        for message in messages:
            request = json.loads(message)
            seen.append(request)
            reply = answer(request)
            if reply is None:
                conn.close()
                return
            conn.sendall(reply)


def run(tmp, script, ready_after=0.):
    """The client's record (t dropped), the times never going back, what the stand-in saw, and the ready time."""
    path, ready = f'{tmp}/klippy_uds', f'{tmp}/status-1-ready.json'
    Path(ready).unlink(missing_ok=True)
    Path(f'{tmp}/script.gcode').write_text(script)
    server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    server.bind(path)
    server.listen(1)
    seen = []
    thread = threading.Thread(target=serve, args=(server, seen), daemon=True)
    thread.start()
    client = subprocess.Popen([sys.executable, CLIENT, path, f'{tmp}/status-*-ready.json', f'{tmp}/script.gcode',
                               f'{tmp}/gcode.jsonl'])
    time.sleep(ready_after)
    ready_at = time.monotonic()
    Path(ready).touch()
    client.wait(10)
    thread.join(2)
    server.close()
    Path(path).unlink()
    events = [json.loads(line) for line in Path(f'{tmp}/gcode.jsonl').read_text().splitlines()]
    ordered = all(a['t'] <= b['t'] for a, b in zip(events, events[1:]))
    return [{k: v for k, v in e.items() if k != 't'} for e in events], ordered, seen, ready_at


def sent(line, script):
    return {'line': line, 'method': 'gcode/script', 'params': {'script': script}}


SUBSCRIBE = [{'method': 'gcode/subscribe_output', 'params': {}}, {'result': {}}]
checks = []
with tempfile.TemporaryDirectory() as tmp:
    record, ordered, seen, ready_at = run(tmp, SCRIPT, ready_after=0.5)
    checks += [
        ('no connection before the ready snapshot', seen[0][0] == 'accepted' and seen[0][1] >= ready_at),
        ('the record: sleep, output before and after a reply, an error, then the timeout ends the script',
         record == SUBSCRIBE + [{'sleep': 0.2}, sent(4, 'M115'), {'output': 'FIRMWARE_VERSION:v1'}, {'result': {}},
                                {'output': 'late'}, sent(5, 'BAD'), {'output': '!! bad'}, {'error': ERROR},
                                sent(7, 'HANG'), {'timeout': 0.3}]),
        ('ids count from 1 and nothing follows the timeout',
         [(r['id'], r['params'].get('script')) for r in seen[1:]] == [(1, None), (2, 'M115'), (3, 'BAD'), (4, 'HANG')]),
        ('times never go back', ordered),
    ]
    record, ordered, seen, _ = run(tmp, 'QUIT\nM115\n')
    checks += [('klippy closing the socket ends the script',
                record == SUBSCRIBE + [sent(1, 'QUIT'), {'closed': True}] and len(seen) == 3)]
    STATES[:] = [('standby', None), ('printing', 'layer 1'), ('printing', None), ('complete', None)]
    record, _, seen, _ = run(tmp, 'SDCARD_PRINT_FILE FILENAME=cut.gcode\n;@wait_print 0.05 5\nM400\n')
    checks += [('the print wait: polls unrecorded, their output kept, the end state, then the script goes on',
                record == SUBSCRIBE + [sent(1, 'SDCARD_PRINT_FILE FILENAME=cut.gcode'), {'result': {}},
                                       {'wait_print': [0.05, 5.0]}, {'output': 'layer 1'}, {'print_state': 'complete'},
                                       sent(3, 'M400'), {'result': {}}]
                and sum(r.get('method') == 'objects/query' for r in seen[1:]) == 4)]
    STATES[:] = [('printing', None)]
    record, _, seen, _ = run(tmp, ';@wait_print 0.05 0.3\nM400\n')
    checks += [('a print still running at the limit: the timeout ends the script',
                record == SUBSCRIBE + [{'wait_print': [0.05, 0.3]}, {'timeout': 0.3}]
                and all(r.get('method') == 'objects/query' for r in seen[2:]))]
    STOP[:] = [f'{tmp}/stop']
    record, _, seen, _ = run(tmp, ';@wait_print 0.05 5\nM400\n')
    Path(f'{tmp}/stop').unlink()
    checks += [('a stop file that comes mid-wait ends the script after that poll',
                record == SUBSCRIBE + [{'wait_print': [0.05, 5.0]}, {'stopped': True}]
                and [r.get('method') for r in seen[2:]] == ['objects/query'])]

    # no ready snapshot: the 600 s bound, on a stand-in clock that sleeping advances
    clock = [0.]
    monotonic, sleep = time.monotonic, time.sleep
    time.monotonic, time.sleep = (lambda: clock[0]), (lambda s: clock.__setitem__(0, clock[0] + s))
    sys.argv = [str(CLIENT), f'{tmp}/klippy_uds', f'{tmp}/never-*', f'{tmp}/script.gcode', f'{tmp}/not_ready.jsonl']
    try:
        runpy.run_path(str(CLIENT), run_name='__main__')
    except SystemExit:
        pass
    time.monotonic, time.sleep = monotonic, sleep
    events = [json.loads(line) for line in Path(f'{tmp}/not_ready.jsonl').read_text().splitlines()]
    checks += [('no ready snapshot within 600 s: recorded, no connection',
                [{k: v for k, v in e.items() if k != 't'} for e in events] == [{'not_ready': 600.0}])]
# ';@sleep' looks like a comment and is the only wait for the motors and the boxes' addresses
NO_WAIT = {'c3_print', 'empty', 'filament_step6', 'leveling_stage1', 'smoke', 'thermal_heat', 'toolhead_insert'}
SCRIPTS = [*CLIENT.parent.glob('*.gcode'), *CLIENT.parents[2].glob('emulator/gcode/*.gcode')]
checks += [('each script here that has to wait still has its wait',
            {s.stem for s in SCRIPTS if '\n;@sleep ' not in '\n' + s.read_text()} == NO_WAIT)]
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
