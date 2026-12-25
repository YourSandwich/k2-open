"""Checks port_relay.py: a page behind two relays (port, socket file, port) arrives whole, a closed end closes the other."""
import http.server, os, pathlib, socket, subprocess, sys, tempfile, threading, time, urllib.request

TOOL = pathlib.Path(__file__).with_name('port_relay.py')
PAGE = os.urandom(3_000_000)


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Length', str(len(PAGE)))
        self.end_headers()
        self.wfile.write(PAGE)

    def log_message(self, *args):
        pass


def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def attempt(call, limit=10):
    end = time.monotonic() + limit
    while True:
        try:
            return call()
        except OSError:
            if time.monotonic() > end:
                raise
            time.sleep(0.05)


with tempfile.TemporaryDirectory() as folder:
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    link, port = f'{folder}/web.sock', free_port()
    relays = [subprocess.Popen([sys.executable, TOOL, *pair])
              for pair in ((link, str(server.server_port)), (str(port), link))]
    try:
        got = attempt(lambda: urllib.request.urlopen(f'http://127.0.0.1:{port}/', timeout=10).read())
        results = [('a page of 3 MB arrives whole', got == PAGE)]
        relays[0].terminate()
        relays[0].wait()
        with socket.create_connection(('127.0.0.1', port), timeout=10) as client:
            results.append(('with nobody behind it a connection is closed', client.recv(1) == b''))
    finally:
        for relay in relays:
            relay.terminate()
            relay.wait()
for name, good in results:
    print('ok  ' if good else 'FAIL', name)
sys.exit(not all(good for _, good in results))
