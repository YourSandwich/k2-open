"""Self-test for uds_proxy.py against a stand-in klippy socket: takeover, relay both ways, framing, records.

usage: python3 tests/emulator_runs/uds_proxy_selftest.py
"""
import json, os, socket, stat, subprocess, sys, tempfile, time
from pathlib import Path

PROXY = Path(__file__).with_name('uds_proxy.py')
REQUEST = b'{"id":174426905,"method":"list_endpoints","params":{}}\x03'  # master-server's (probe D)
INFO = b'{"id":174427422,"method":"info","params":{"client_info":{"program":"c440x","version":""}}}\x03'
REPLY = b'{"id":174426905,"result":{"endpoints":["list_endpoints","info"]}}\x03'
PUSH = b'{"params":[{"webhooks":{"state":"ready"}},352891.45],"method":"process_status_update"}\x03'


def receive(sock, size):
    data = b''
    sock.settimeout(2)
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            break
        data += chunk
    return data


def at_eof(sock):
    sock.settimeout(2)
    return sock.recv(1) == b''


def text(message):
    """A test message as the record holds it: no terminator, decoded."""
    return message[:-1].decode()


def connect(path):
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    sock.connect(path)
    return sock


checks = []
with tempfile.TemporaryDirectory() as tmp:
    path = f'{tmp}/klippy_uds'
    klippy = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    klippy.bind(path)
    klippy.listen(4)
    klippy.settimeout(2)
    proxy = subprocess.Popen([sys.executable, PROXY, path, f'{tmp}/uds.jsonl'])
    while not os.path.exists(path + '.real'):
        time.sleep(0.05)
    while not os.path.exists(path):  # the proxy binds the stock path right after the rename
        time.sleep(0.05)
    checks += [('klippy\'s socket moved to .real', stat.S_ISSOCK(os.stat(path + '.real').st_mode))]

    client1 = connect(path)
    server1, _ = klippy.accept()
    for piece in (REQUEST[:10], REQUEST[10:30], REQUEST[30:]):
        client1.sendall(piece)
        time.sleep(0.05)
    checks += [('a message written in pieces arrives whole', receive(server1, len(REQUEST)) == REQUEST)]
    client1.sendall(INFO + REQUEST)
    checks += [('two messages in one write arrive as written', receive(server1, len(INFO + REQUEST)) == INFO + REQUEST)]
    server1.sendall(REPLY[:7])
    time.sleep(0.05)
    server1.sendall(REPLY[7:] + PUSH)
    checks += [('replies reach the client as sent', receive(client1, len(REPLY + PUSH)) == REPLY + PUSH)]

    client2 = connect(path)
    server2, _ = klippy.accept()
    client2.sendall(b'\xff' + INFO)
    checks += [('a second client gets its own connection', receive(server2, len(INFO) + 1) == b'\xff' + INFO)]
    client2.sendall(b'{"id":1')
    client2.close()
    checks += [('a client\'s close reaches klippy after its bytes',
                receive(server2, 7) == b'{"id":1' and at_eof(server2))]
    server2.close()
    server1.close()
    checks += [('klippy\'s close reaches the client', at_eof(client1))]
    client1.close()
    time.sleep(0.3)
    proxy.terminate()
    proxy.wait()
    events = [json.loads(line) for line in Path(f'{tmp}/uds.jsonl').read_text().splitlines()]

messages = [(e['conn'], e['dir'], e.get('msg', e.get('partial'))) for e in events if 'dir' in e]
checks += [
    ('connection 1 recorded message by message', [m for m in messages if m[0] == 1] == [
        (1, '>', text(REQUEST)), (1, '>', text(INFO)), (1, '>', text(REQUEST)),
        (1, '<', text(REPLY)), (1, '<', text(PUSH))]),
    ('a non-UTF-8 byte is escaped, not dropped', (2, '>', '\\xff' + text(INFO)) in messages),
    ('an unterminated rest is recorded as partial',
     any(e.get('conn') == 2 and e.get('partial') == '{"id":1' for e in events)),
    # the two closes race: each is written by its connection's last relay thread to finish
    ('each connection recorded as opened, then closed',
     sorted(((e['conn'], e['event']) for e in events if 'event' in e), key=lambda e: e[0]) ==
     [(1, 'open'), (1, 'close'), (2, 'open'), (2, 'close')]),
    ('times never go back', all(a['t'] <= b['t'] for a, b in zip(events, events[1:]))),
]
failed = 0
for name, ok in checks:
    failed += not ok
    print(f'{"ok  " if ok else "FAIL"} {name}')
sys.exit(failed > 0)
