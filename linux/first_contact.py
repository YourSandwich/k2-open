"""First contact with the printer's boards, reading only: what the main and the nozzle board say they are, and which boards
answer on the RS485 bus. It configures nothing, moves nothing and heats nothing. klippy must not run: the ports are its own.
The boards on the bus have an address only after a klippy has run since they were switched on.
usage: first_contact.py [klippy folder]      exit 0 when every board answered"""
import os, sys, time

import serial

BOARDS = {'main board': '/dev/ttyS2', 'nozzle board': '/dev/ttyS3'}
BUS, BAUD = '/dev/ttyS5', 230400
# a question on the bus: address, state, function, data, as klippy asks it (notes/protocol/motor_control_wrapper.md, box_wrapper.md)
QUESTIONS = {f'motor board {name}': (address, 0x00, 0x0e, b'\x02') for name, address in (('x', 0x81), ('y', 0x82), ('z', 0x83), ('z1', 0x84))}
QUESTIONS['CFS box 1'] = (0x01, 0xff, 0x14, b'')
ANSWER_TIME = 0.5  # s; klippy waits 0.05 s for a motor board and 2 s for this answer of the box


def crc8(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc << 1 ^ 0x07) & 0xff if crc & 0x80 else crc << 1
    return crc


def question(address, state, function, data):
    body = bytes([len(data) + 3, state, function]) + data
    return bytes([0xf7, address]) + body + bytes([crc8(body)])


def answer(received, address, function):
    """the data of the first whole frame from this address to this question in the bytes received, else None"""
    for start in range(len(received)):
        frame = received[start:]
        if len(frame) < 6 or frame[0] != 0xf7 or frame[1] != address or frame[2] < 3 or len(frame) < frame[2] + 3:
            continue
        frame = frame[:frame[2] + 3]
        if frame[4] == function and crc8(frame[2:-1]) == frame[-1]:
            return frame[5:-1]
    return None


def ask_bus(port):
    """per board on the bus whether it answered, and a word on it"""
    for name, (address, state, function, data) in QUESTIONS.items():
        port.reset_input_buffer()
        port.write(question(address, state, function, data))
        received, end = b'', time.monotonic() + ANSWER_TIME
        got = None
        while got is None and time.monotonic() < end:
            received += port.read(256)
            got = answer(received, address, function)
        if got is None:
            yield name, False, 'no answer'
        elif function == 0x14:  # the version, then the box's serial number, which is nobody's business
            yield name, True, f'answers, version {got[:3].decode("ascii", "replace")}'
        else:
            yield name, True, f'answers as {got.hex()}'


def ask_board(klippy, path):
    """what a board running Klipper says of itself, asked as klippy does at its start"""
    sys.path.insert(0, klippy)
    import reactor, serialhdl
    main, said = reactor.Reactor(), []

    def ask(_):
        port = serialhdl.SerialReader(main)
        try:
            port.connect_uart(path, BAUD)
            facts = port.get_msgparser()
            state = port.send_with_response('get_config', 'config')
            said.append(f'{facts.get_constants().get("MCU")}, version {facts.get_version_info()[0]}, '
                        f'{"configured" if state["is_config"] else "not configured"}'
                        f'{", stopped" if state["is_shutdown"] else ""}')
        except Exception as error:  # klippy's own class for a board that does not answer; its text is the finding
            said.append(error)
        finally:
            port.disconnect()
            main.end()

    main.register_callback(ask)
    main.run()
    return not isinstance(said[0], Exception), str(said[0])


def main(klippy):
    if os.path.exists('/tmp/klippy_uds'):
        import socket
        with socket.socket(socket.AF_UNIX) as s:
            if s.connect_ex('/tmp/klippy_uds') == 0:
                print('klippy is running: stop it first')
                return 2
    good = []

    def say(name, answered, words):  # at once: a silent board takes a minute or more
        good.append(answered)
        print(f'{"ok  " if answered else "FAIL"} {name}: {words}', flush=True)

    for name, path in BOARDS.items():
        say(name, *ask_board(klippy, path))
    try:
        with serial.Serial(BUS, BAUD, timeout=0.05, exclusive=True) as port:
            for result in ask_bus(port):
                say(*result)
    except serial.SerialException as reason:
        say('boards on the bus', False, reason)
    return 0 if all(good) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else '/usr/share/klipper/klippy'))
