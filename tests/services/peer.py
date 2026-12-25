"""master-server's side of one small service: sends it messages, writes down what comes back, and ends it with a signal.

usage: peer.py PROGRAM PID OUT      inside.sh starts it in stock's root filesystem, with stock's Python
After each message goes a greeting, and the next one waits for its answer: so nothing depends on the clock. The numbers
and keys are those of notes/protocol/master_server/contracts/sockets.md and docs/services.md.
"""
import ctypes, os, signal, struct, sys, time

MASTER, HELLO = 18, b'\x0a\x05hello'  # the origin of master-server; a message with one text
FLAGS, IPC_NOWAIT = 0o1666, 0o4000
PATIENCE = 90  # seconds for one answer: the emulation on a busy PC
RUN_NOW = '/tmp/creality/monitor_execute_run'
NETWORK = b'\x1a\x05no-ap'  # NetworksInfo with a name alone
SERVICES = {  # queue to the service, queue from it, number of its greeting, line of its log call for an emptied queue, messages
    'audio-server': (0x01054110, 0x010540e8, 800, 237, [
        (5000, HELLO), (802, b''.join(b'\x15' + struct.pack('<f', seconds) for seconds in (0.1, 0.05, 0.2))),
        (802, b'\x0a\x10/tmp/no-such.wav'), (802, b'\xff'), (999, b'')]),
    'wifi-server': (0x0105410f, 0x010540e7, 100, 350, [(5000, HELLO), (108, b''), (102, b''), (112, NETWORK), (110, b''), (102, b'\xff'), (999, b'')]),
    'burn-server': (0x01054112, 0x010540ea, 1500, 117, [(5000, HELLO), (5000, b'\xff'), (1500, b'\xff'), (999, b'')]),
    'upgrade-server': (0x01054113, 0x010540ec, 1600, 816, [(5000, HELLO), (1605, b''), (1602, b''), (1602, b'\xff'), (999, b'')]),
}
libc = ctypes.CDLL(None, use_errno=True)
buffer = ctypes.create_string_buffer(0x2014)


def ended(pid):
    """Whether the program is gone: for a moment as a zombie, then its parent, the shell of inside.sh, has asked for it."""
    try:
        with open(f'/proc/{pid}/stat') as stat:
            return stat.read().rpartition(')')[2].split()[0] == 'Z'
    except (FileNotFoundError, ProcessLookupError):
        return True


def until(condition, what, pid):
    end = time.monotonic() + PATIENCE
    while not condition():
        if ended(pid) or time.monotonic() > end:
            sys.exit(f'{what}: ' + ('the program has ended' if ended(pid) else f'nothing in {PATIENCE} s'))
        time.sleep(0.02)


def talk(program, pid, record):
    key_in, key_out, greeting, emptied, messages = SERVICES[program]
    to_service, from_service = (libc.msgget(key, FLAGS) for key in (key_in, key_out))

    def send(number, data):
        record.write(f'> {number} {data.hex()}\n')
        frame = struct.pack('<4i', 1, MASTER, number, len(data)) + data
        if libc.msgsnd(to_service, frame, len(frame), 0) != 0:
            sys.exit(f'message {number} not sent: errno {ctypes.get_errno()}')

    def answered():
        size = libc.msgrcv(from_service, buffer, len(buffer) - 4, 0, IPC_NOWAIT)
        if size < 0:
            return False
        _, origin, number, length = struct.unpack_from('<4i', buffer)
        record.write(f'< {origin} {number} {size} {buffer.raw[16:16 + length].hex()}\n')
        return number == greeting + 1

    # The service empties its queue when it starts: only a greeting sent after that is answered.
    until(lambda: f'ServerMessage.c:{emptied}]' in log(program), 'start', pid)
    for number, data in [(greeting, HELLO), *messages]:
        send(number, data)
        if (number, data) != (greeting, HELLO):
            send(greeting, HELLO)
        until(answered, f'message {number}', pid)
    os.kill(pid, signal.SIGHUP)
    until(lambda: 'ignore signal' in log(program), 'SIGHUP', pid)


def log(program):
    folder = '/mnt/UDISK/creality/userdata/log/'
    names = [name for name in os.listdir(folder) if name.startswith(program)] if os.path.isdir(folder) else []
    return ''.join(open(folder + name, errors='replace').read() for name in names)


def rounds(pid, record):
    """Monitor has no queue: it looks at once when this file is there, and removes it first. The stand-in for webrtc's start
    script starts nothing, so every round logs it, and the logger writes only once a second."""
    for turn in range(4):
        until(lambda: os.path.isdir('/tmp/creality'), 'start', pid)
        open(RUN_NOW, 'w').close()
        until(lambda: not os.path.exists(RUN_NOW), f'round {turn}', pid)
        until(lambda: log('Monitor').count('/etc/init.d/webrtc restart') > turn, f'end of round {turn}', pid)
        record.write(f'round {turn}\n')


program, pid = sys.argv[1], int(sys.argv[2])
with open(sys.argv[3], 'w', 1) as record:
    if program == 'Monitor':
        rounds(pid, record)
    else:
        talk(program, pid, record)
    os.kill(pid, signal.SIGTERM)
    until_end = time.monotonic() + PATIENCE
    while not ended(pid) and time.monotonic() < until_end:
        time.sleep(0.02)
    record.write('ended by SIGTERM\n' if ended(pid) else 'still there after SIGTERM\n')
