"""Z6b per Z board under K2_BOOT_ZMOTION, from rs485.log ('<time> <source> <hex>' lines): each board's replies joined
into frames of LEN + 3 bytes, LEN at index 2, by these rules in this order: an open frame takes the next chunk first,
even one starting f7 (0xf7 can be a data or CRC byte at a split); with none open, a chunk starting f7 opens one; any
other chunk, bytes past a frame's end, a frame without its STATE byte and a frame open at the log's end are stray.
After the board's reply to 11 02, every reply's STATE byte (index 3) must be 0; a stray anywhere, or no 11 02 reply,
makes the row UNREAD. Exit 0 only with both rows PASS, 1 otherwise, 2 refused. usage: rs485_state.py RS485_LOG"""
import os, stat, sys

CAP = 64 << 20
BOARDS = {'mot83': 'z', 'mot84': 'z1'}


class Refused(Exception):
    pass


def text(path):
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    except OSError as e:
        raise Refused(f'{path}: {e.strerror}') from None
    with os.fdopen(fd, 'rb') as f:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise Refused(f'{path}: not a regular file')
        data = f.read(CAP + 1)
    if len(data) > CAP:
        raise Refused(f'{path}: over {CAP} bytes')
    return data.decode('utf-8', 'replace')


def join(chunks):
    """(frames, strays) from one board's chunks, (log line, bytes or None for a malformed line), in log order; each
    frame and stray with the log line it started on."""
    frames, strays, frame, opened = [], [], bytearray(), 0
    for number, data in chunks:
        if data is None:
            strays.append((number, 'no hex chunk'))
            continue
        if not frame:
            if data[:1] != b'\xf7':
                strays.append((number, f'{data.hex()} with no frame open'))
                continue
            opened = number
        frame += data
        if len(frame) >= 3 and len(frame) >= frame[2] + 3:
            size = frame[2] + 3
            if size < 4:
                strays.append((opened, f'{bytes(frame[:size]).hex()} without its STATE byte'))
            else:
                frames.append((opened, bytes(frame[:size])))
            if len(frame) > size:
                strays.append((number, f'{bytes(frame[size:]).hex()} past a frame'))
            frame = bytearray()
    if frame:
        strays.append((opened, f'{bytes(frame).hex()} open at the log end'))
    return frames, strays


def row(board, chunks):
    """('Z6b', board, verdict, detail) from the board's chunks."""
    frames, strays = join(chunks)
    anchor = next((i for i, (_, f) in enumerate(frames) if len(f) >= 6 and f[4] == 0x11 and f[5] == 0x02), None)
    if strays or anchor is None:
        named = '; '.join(f'line {n}: {what}' for n, what in strays[:5])
        return 'Z6b', board, 'UNREAD', f'{len(strays)} stray(s){": " + named if strays else ""}, ' + (
            'no 11 02 reply' if anchor is None else f'the 11 02 reply at line {frames[anchor][0]}')
    after = frames[anchor + 1:]
    raised = [(n, f) for n, f in after if f[3] != 0]
    first = f', first at line {raised[0][0]}: {raised[0][1].hex()}' if raised else ''
    return 'Z6b', board, 'PASS' if not raised else 'FAIL', (
        f'{len(after)} replies after the 11 02 reply at line {frames[anchor][0]}, STATE not 0 in {len(raised)}{first}')


def main(argv):
    if len(argv) != 1:
        print('usage: rs485_state.py RS485_LOG')
        return 2
    try:
        log = text(argv[0])
    except Refused as e:
        print(f'rs485_state: {e}')
        return 2
    chunks = {source: [] for source in BOARDS}
    for number, line in enumerate(log.splitlines(), 1):
        parts = line.split()
        if len(parts) < 2 or parts[1] not in BOARDS:
            continue
        try:
            data = bytes.fromhex(parts[2]) if len(parts) == 3 else None
        except ValueError:
            data = None
        chunks[parts[1]].append((number, data))
    rows = [row(board, chunks[source]) for source, board in BOARDS.items()]
    for name, board, verdict, detail in rows:
        print(f'{name} {board} {verdict}: {detail}')
    passed = sum(verdict == 'PASS' for _, _, verdict, _ in rows)
    unread = sum(verdict == 'UNREAD' for _, _, verdict, _ in rows)
    print(f'rs485_state: rows {len(rows)}, PASS {passed}, FAIL {len(rows) - passed - unread}, UNREAD {unread}')
    return 0 if passed == len(rows) == 2 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
