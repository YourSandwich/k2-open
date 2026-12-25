"""The scene of wipe_data: a made-up tree and clients on its socket. rm and find are stock's own and work on that tree alone; what
would stop a service or restart the printer is a stand-in."""
import os
import shutil
import signal
import socket
from pathlib import Path

from stage import Program, note, stand_in, until

SOCKET = '/var/run/wipe.sock'
TREE = ('/mnt/UDISK/ai_image/a.jpg', '/mnt/UDISK/timelapse/t.mp4', '/mnt/UDISK/lost+found/#12', '/mnt/UDISK/.hidden', '/mnt/UDISK/a name.gcode',
        '/mnt/UDISK/printer_data/gcodes/x.gcode', '/mnt/UDISK/creality/userdata/config/system_config.json',
        '/mnt/UDISK/creality/userdata/log/x.log', '/mnt/UDISK/machine_production_info/serial', '/mnt/UDISK/deep/creality/x',
        '/overlay/upper/etc/passwd', '/overlay/upper/.dot', '/overlay/upper/usr/bin/x', '/overlay/work/x')


def make_tree():
    for name in TREE:
        Path(name).parent.mkdir(parents=True, exist_ok=True)
        Path(name).write_text(name)


def left():
    return [str(path) for top in ('/mnt/UDISK', '/overlay') for path in sorted(Path(top).rglob('*'))]


def client(data, *shut):
    with socket.socket(socket.AF_UNIX) as peer:
        peer.connect(SOCKET)
        for how in shut:
            peer.shutdown(how)
        if data:
            peer.sendall(data)
        answer = b''
        while socket.SHUT_RD not in shut and (more := peer.recv(1024)):  # it closes when all is done
            answer += more
    note(f'{data!r}: {answer!r}')


stand_in('/usr/bin/mcu_reset.sh', '/usr/bin/auto_uvc.sh', '/sbin/reboot', '/sbin/swapoff', '/bin/sync', '/etc/init.d/rcK',
         *(f'/etc/init.d/{name}' for name in ('klipper', 'app', 'app3_0', 'cx_ai_middleware', 'device_manager', 'mdns')))
for folder in ('/mnt/UDISK', '/overlay'):  # the container's own, empty in stock's image
    if left():
        raise SystemExit(f'{folder} is not empty: this is not the container it should be')
make_tree()
Path(SOCKET).parent.mkdir(parents=True, exist_ok=True)
Path(SOCKET).write_text('left from the last start')
program = Program('/usr/bin/wipe_data')
until(lambda: Path(SOCKET).is_socket(), 'socket')
until(lambda: os.system('grep -q "wipe.sock" /proc/net/unix') == 0, 'listen')
client(b'', socket.SHUT_WR)
client(b'hello')
client(b'\0part')
program.process.send_signal(signal.SIGTERM)
note(f'after three clients that ask for nothing: {sum(Path(name).exists() for name in TREE)} of {len(TREE)} files')
for word in (b'counterpart', b'all'):
    client(word)
    note('\n  '.join(['left:', *left()]))
    for folder in ('/mnt/UDISK', '/overlay'):
        for path in Path(folder).iterdir():
            shutil.rmtree(path) if path.is_dir() else path.unlink()
    make_tree()
client(b'bye', socket.SHUT_RD)
status, text = program.end()
note(f'ended with {status}, printed:\n{text}')
