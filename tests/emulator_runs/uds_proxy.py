"""Record klippy's API socket: take over <path> once klippy has bound it and relay every client to it.

usage: uds_proxy.py <path> <out>
klippy's socket is renamed to <path>.real (a bound Unix socket keeps working under a new name) and the
proxy listens at <path>, so clients connect to the stock path unchanged. Each client gets its own
connection to klippy, passed on byte for byte in both directions. <out> holds one JSON line per event:
{"t", "conn", "event": "open" | "close"}, or {"t", "conn", "dir": ">" (client to klippy) | "<",
"msg": one message without its 0x03 terminator}; bytes left unterminated when a side closes are
recorded as "partial" instead of "msg". "t" is seconds since the takeover (wall clock, diagnostic).
klippy re-binds <path> when it restarts (webhooks.py ServerSocket), which ends the recording.
"""
import json, os, socket, sys, threading, time

path, out = sys.argv[1:]
while not os.path.exists(path):
    time.sleep(0.1)
os.rename(path, path + '.real')
server = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
server.bind(path)
server.listen(8)
start = time.monotonic()
lock = threading.Lock()
record = open(out, 'w', 1)


def write(**event):
    with lock:
        record.write(json.dumps({'t': round(time.monotonic() - start, 6), **event}) + '\n')


def relay(conn, src, dst, direction, done):
    rest = b''
    while True:
        try:
            data = src.recv(65536)
        except OSError:
            data = b''
        if not data:
            break
        *messages, rest = (rest + data).split(b'\x03')
        for message in messages:
            write(conn=conn, dir=direction, msg=message.decode('utf-8', 'backslashreplace'))
        try:
            dst.sendall(data)
        except OSError:
            break
    if rest:
        write(conn=conn, dir=direction, partial=rest.decode('utf-8', 'backslashreplace'))
    try:
        dst.shutdown(socket.SHUT_WR)
    except OSError:
        pass
    if done.acquire(blocking=False):  # the second direction to finish closes the connection
        return
    src.close()
    dst.close()
    write(conn=conn, event='close')


conn = 0
while True:
    client, _ = server.accept()
    upstream = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    upstream.connect(path + '.real')
    conn += 1
    write(conn=conn, event='open')
    done = threading.Lock()
    threading.Thread(target=relay, args=(conn, client, upstream, '>', done), daemon=True).start()
    threading.Thread(target=relay, args=(conn, upstream, client, '<', done), daemon=True).start()
