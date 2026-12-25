"""Run a G-code script through klippy's API socket, one gcode/script request per line, recording what comes back.

usage: client.py <socket> <ready_glob> <script> <out>
It connects only once a file matches <ready_glob> (tests/emulator's ready snapshot, taken after klippy:ready), so it
asks nothing of klippy while the API session's log would follow its timing. A connection opened after klippy:ready
logs no line per request (webhooks.py:193,198-199,265) unless a ready handler that had paused resumes after it
(klippy.py:255-258). It subscribes to G-code output, then sends the script's lines in order, each once the previous
one's reply has come.
Script: one G-code line per request; blank and ';' lines are skipped; ';@timeout <s>' bounds the wait for each reply
after it (default 600 s), ';@sleep <s>' pauses before the next line, ';@wait_print <interval s> <limit s>' polls
print_stats through objects/query until the print has left standby and printing (a SDCARD_PRINT_FILE before it), or
until a file 'stop' appears beside <out> (a run's watchdog or operator ends it so, and klippy then exits as usual).
<out> holds one JSON line per event, each with "t" (wall seconds since the start, diagnostic):
{"method", "params"} sent (a script line's with its "line" number), {"output"} G-code output, {"result"} or
{"error"} the reply, {"sleep"}, {"wait_print": [interval, limit]} then {"print_state"} (the polls themselves are not
recorded: their count follows timing); the script ends early at {"timeout"}, {"stopped": true} (the stop file),
{"closed": true} (klippy closed the socket) or {"not_ready"} (no ready snapshot within 600 s).
"""
import glob, json, os, socket, sys, time

TIMEOUT = 600.
sock_path, ready_glob, script, out = sys.argv[1:]
start = time.monotonic()
record = open(out, 'w', 1)


def write(**event):
    record.write(json.dumps({'t': round(time.monotonic() - start, 6), **event}) + '\n')


class Klippy:
    def __init__(self):
        self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.sock.connect(sock_path)
        self.rest = b''
        self.last_id = 0

    def read(self, deadline):
        """The next message, or None once the deadline has passed; EOFError when klippy closes the socket."""
        while b'\x03' not in self.rest:
            self.sock.settimeout(max(deadline - time.monotonic(), 0.001))
            try:
                data = self.sock.recv(65536)
            except socket.timeout:
                return None
            if not data:
                raise EOFError
            self.rest += data
        message, self.rest = self.rest.split(b'\x03', 1)
        return json.loads(message)

    def request(self, method, params, timeout, quiet=False, **context):
        """Send one request and record each message up to its reply, the request and its reply too unless quiet; the
        reply, or None when the script has to end."""
        try:
            # output that came while nothing was in flight goes before this request in the record
            while (message := self.read(0)) is not None:
                write(output=message['params']['response'])
            self.last_id += 1
            if not quiet:
                write(**context, method=method, params=params)
            self.sock.sendall(json.dumps({'id': self.last_id, 'method': method, 'params': params}).encode() + b'\x03')
            deadline = time.monotonic() + timeout
            while (message := self.read(deadline)) is not None:
                if 'id' not in message:
                    write(output=message['params']['response'])
                    continue
                message.pop('id')
                if not quiet:
                    write(**message)
                return message
        except EOFError:
            write(closed=True)
            return None
        write(timeout=timeout)
        return None


def wait_print(interval, limit):
    """Poll print_stats until its state is neither standby nor printing; None when the script has to end."""
    write(wait_print=[interval, limit])
    deadline = time.monotonic() + limit
    while time.monotonic() < deadline:
        if os.path.exists(os.path.join(os.path.dirname(out), 'stop')):
            write(stopped=True)
            return None
        reply = klippy.request('objects/query', {'objects': {'print_stats': ['state']}}, timeout, quiet=True)
        if reply is None:
            return None
        state = reply.get('result', {}).get('status', {}).get('print_stats', {}).get('state')
        if state not in ('standby', 'printing'):
            write(print_state=state)
            return True
        time.sleep(interval)
    write(timeout=limit)
    return None


while not glob.glob(ready_glob):
    if time.monotonic() - start > TIMEOUT:
        write(not_ready=TIMEOUT)
        sys.exit()
    time.sleep(0.2)
klippy = Klippy()
timeout = TIMEOUT
ok = klippy.request('gcode/subscribe_output', {}, timeout)
with open(script) as lines:
    for number, line in enumerate(lines, 1):
        if not ok:
            break
        line = line.strip()
        if line.startswith(';@timeout '):
            timeout = float(line.split()[1])
        elif line.startswith(';@sleep '):
            seconds = float(line.split()[1])
            write(sleep=seconds)
            time.sleep(seconds)
        elif line.startswith(';@wait_print '):
            ok = wait_print(*map(float, line.split()[1:3]))
        elif line and not line.startswith(';'):
            ok = klippy.request('gcode/script', {'script': line}, timeout, line=number)
klippy.sock.close()
