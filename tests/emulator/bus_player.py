"""The motor boards and the CFS box of an earlier run, played: each request on the line gets the answer it got then.

usage: bus_player.py LINK LOG      LOG: rs485.log or extruder.log of a run with K2_BOOT_RS485
Under K2_BOOT_BUS_RECORD (options.md) entry.sh starts one for each line in the place of the boards' Renode processes. A request
that had no answer then, or that did not come, stays without one, as from a board that is not there.
"""
import os, pty, sys, tty

HEAD = 0xF7
ASKERS = ('klippy', 'nozzle_transparent')


def frames(data):
    """Whole frames in front of data, and the rest: F7, address, length, then length bytes (notes/protocol/msgblock_485.md)."""
    found = []
    while data:
        if data[0] != HEAD:
            data = data[1:]
        elif len(data) < 3 or len(data) < data[2] + 3:
            break
        else:
            found, data = [*found, data[:data[2] + 3]], data[data[2] + 3:]
    return found, data


def answers(path):
    """Request: answer, the last one that a board gave."""
    known, asked, rest = {}, None, {}
    with open(path) as log:
        for line in log:
            words = line.split()
            if len(words) != 3 or words[0] == 'termios':
                continue
            sender = words[1]
            whole, rest[sender] = frames(rest.get(sender, b'') + bytes.fromhex(words[2]))
            for frame in whole:
                if sender in ASKERS:
                    asked = frame
                elif asked and asked[1] == frame[1]:
                    known[asked] = frame
    return known


def main(link, log):
    known = answers(log)
    master, slave = pty.openpty()
    tty.setraw(slave)
    os.symlink(os.ttyname(slave), link)
    print(f'{len(known)} requests have an answer', flush=True)
    rest = b''
    while data := os.read(master, 4096):
        whole, rest = frames(rest + data)
        for frame in whole:
            answer = known.get(frame)
            print(frame.hex(), answer.hex() if answer else '-', flush=True)
            if answer:
                os.write(master, answer)


if __name__ == '__main__':
    main(*sys.argv[1:])
