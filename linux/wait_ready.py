"""Waits until klippy is ready with its motors and its CFS box, and still is HOLD seconds later: what klippy starts when it
is ready can stop it again. In that time the box has to answer on the bus, whose record is BUS_LOG (tests/emulator/rs485_bus.py).
Any other final state is printed as klippy words it, exit 1.
usage: wait_ready.py SOCKET BUS_LOG SECONDS HOLD"""
import json, socket, sys, time


def ask(path, method, params):
    """klippy's result for one request; an OSError while it is not answering"""
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(10)
        s.connect(path)
        s.sendall(json.dumps({'id': 1, 'method': method, 'params': params}).encode() + b'\x03')
        reply = b''
        while not reply.endswith(b'\x03'):
            part = s.recv(4096)
            if not part:
                raise ConnectionError('closed without an answer')
            reply += part
    return json.loads(reply[:-1]).get('result', {})


def missing(path):
    """what a ready klippy still waits for"""
    status = ask(path, 'objects/query', {'objects': {'motor_control': ['motor_ready'], 'box': ['T1']}}).get('status', {})
    parts = []
    if not status.get('motor_control', {}).get('motor_ready'):
        parts.append('its motors')
    if status.get('box', {}).get('T1', {}).get('state') != 'connect':
        parts.append('its CFS box')
    return parts


def answers(bus_log):
    """the frames the CFS box has sent so far"""
    with open(bus_log) as log:
        return sum(' cfs1 f7' in line or ' played_rs485 f701' in line for line in log)  # the box has address 01


def main(path, bus_log, seconds, hold):
    deadline = time.monotonic() + seconds
    was_ready = False
    whole_since = None
    last = 'no answer on its socket'
    while time.monotonic() < deadline:
        try:
            info = ask(path, 'info', {})
            state = info.get('state')
            lacking = missing(path) if state == 'ready' else []
        except OSError:
            time.sleep(1)
            continue
        last = f'{state}: {" ".join(info.get("state_message", "").split())}'
        if state != 'ready' and (state != 'startup' or was_ready):
            print(f'ready, then {last}' if was_ready else last)
            return 1
        was_ready = state == 'ready'
        if lacking:
            last = f'ready without {" and ".join(lacking)}'
        if not was_ready or lacking:
            whole_since = None
        elif whole_since is None:
            whole_since, before = time.monotonic(), answers(bus_log)
        elif time.monotonic() - whole_since >= hold:
            count = answers(bus_log) - before
            print(f'ready with its motors, its CFS box answered {count} times in {hold} s')
            return 0 if count >= hold / 2 else 1
        time.sleep(1)
    print(f'not ready after {seconds} s, {last}')
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])))
