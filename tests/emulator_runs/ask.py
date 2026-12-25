"""Ask master-server what the LAN page asks, over the page's own message queues, and record every message that comes back.

usage: ask.py <out> [print file]   start.sh starts it when K2_BOOT_ASK is set; it ends by itself after the last message
With a print file it has that file printed instead of asking; print_play.py plays klippy's side of it.
The numbers are those of notes/protocol/master_server/contracts/sockets.md. <out> holds one JSON line per message:
{"t", "ask": number} for a question, {"t", "number", "data": payload as hex} for what master-server sends. The
questions only read: nothing moves, heats or saves.
"""
import ctypes, json, struct, sys, time
from pathlib import Path

TO_MASTER, FROM_MASTER = 0x010540ed, 0x01054116
PAGE = 58  # the origin of the page's own program
QUESTIONS = [1804, 1806, 1818, 1808, 1810, 1812, 1821, 1823, 1826, 1830, 1832, 1834, 1838, 1841]
STARTED, PATIENCE = 'pause_resume/check_continue_print_state', 300  # its last request to klippy at the start; seconds
SETTLE, WAIT = 40, 2  # seconds: from the start to the first question, after each
CONTROL, PRINT_FIELD = 1802, 0x12  # WebControlPrint; its field 2, bytes: the file to print
PRINT_SETTLE, PRINTING = 20, 60  # seconds: from the start to the print, for all of it
IPC_NOWAIT, FLAGS = 0o4000, 0o1666  # IPC_CREAT | 0666, as master-server makes them

libc = ctypes.CDLL(None, use_errno=True)
start = time.monotonic()
queues = [libc.msgget(key, FLAGS) for key in (TO_MASTER, FROM_MASTER)]
if -1 in queues:
    sys.exit('no message queue')
buffer = ctypes.create_string_buffer(0x2014)


def write(**event):
    record.write(json.dumps({'t': round(time.monotonic() - start, 3), **event}) + '\n')


def receive(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        size = libc.msgrcv(queues[1], buffer, len(buffer) - 4, 0, IPC_NOWAIT)
        if size < 0:
            time.sleep(0.05)
            continue
        _, _, number, length = struct.unpack_from('<iiii', buffer)
        write(number=number, data=buffer.raw[16:16 + min(length, max(size - 12, 0))].hex())


def ask(number, payload=b''):
    write(ask=number)
    frame = struct.pack('<iiii', 1, PAGE, number, len(payload)) + payload + bytes(4)
    if libc.msgsnd(queues[0], frame, len(frame) - 4, 0) != 0:
        sys.exit(f'question {number} not sent: errno {ctypes.get_errno()}')


def wait_for_start():
    """By what uds_proxy.py records beside <out>, not by the clock: on a busy PC klippy answers late."""
    requests, end = Path(sys.argv[1]).with_name('uds.jsonl'), time.monotonic() + PATIENCE
    while STARTED not in requests.read_text() and time.monotonic() < end:
        receive(1)


with open(sys.argv[1], 'w', 1) as record:
    wait_for_start()
    if len(sys.argv) > 2:
        name = sys.argv[2].encode()
        receive(PRINT_SETTLE)
        ask(CONTROL, bytes([PRINT_FIELD, len(name)]) + name)
        receive(PRINTING)
        sys.exit()
    receive(SETTLE)
    for number in QUESTIONS:
        ask(number)
        receive(WAIT)
