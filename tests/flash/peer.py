"""Hold one PTY per device named in <spec.py> and play each device's side of the line.

usage: peer.py <spec.py> <out_dir>

<spec.py> defines DEVICES = {'/dev/ttyS2': handler, ...}. A handler is None (silent) or a
callable taking the bytes one read returned and returning the reply bytes (b'' for none), or a
list of replies, each written separately after sleeping the handler's `gap` seconds.
Per device, <out_dir>/<name>.rx is every byte the tool wrote (deterministic) and <name>.log
holds the timed rx/tx stream plus the slave's termios at the first read and at exit (diagnostic).
"""
import os, pty, select, signal, sys, termios, time

spec, out = sys.argv[1:]
ns = {}
exec(compile(open(spec).read(), spec, 'exec'), ns)
start = time.monotonic()
ports = {}
for path, handler in ns['DEVICES'].items():
    master, slave = pty.openpty()
    os.symlink(os.ttyname(slave), path)
    name = os.path.basename(path)
    ports[master] = (slave, handler, open(f'{out}/{name}.rx', 'wb', 0), open(f'{out}/{name}.log', 'w', 1))
signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
open(f'{out}/peer.ready', 'w').close()
try:
    while True:
        for master in select.select(list(ports), [], [])[0]:
            slave, handler, rx, log = ports[master]
            data = os.read(master, 4096)
            if not rx.tell():
                log.write(f'termios {termios.tcgetattr(slave)}\n')
            log.write(f'{time.monotonic() - start:.6f} rx {data.hex()}\n')
            rx.write(data)
            reply = handler(data) if handler else b''
            for chunk in [reply] if isinstance(reply, bytes) else reply:
                if isinstance(reply, list):
                    time.sleep(handler.gap)
                if chunk:
                    os.write(master, chunk)
                    log.write(f'{time.monotonic() - start:.6f} tx {chunk.hex()}\n')
finally:
    for slave, _, _, log in ports.values():
        log.write(f'termios-exit {termios.tcgetattr(slave)}\n')
