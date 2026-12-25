"""Decode a recorded live MCU stream with stock msgproto, each message once and in order.

usage: decode.py <dict> <stream> {tx|rx}
tx (host to MCU) keeps only the block with the sequence number the MCU expects next, starting at 0 as
its first acks show, which drops serialqueue's retransmits and a stray block sent before the MCU synced.
Ack-only blocks carry no message and are skipped (stock parsedump.py misreads them).
A block that fails to decode is printed as hex with the error, and decoding continues.
"""
import sys

sys.path.insert(0, '/usr/share/klipper/klippy')
import msgproto

dict_path, stream, direction = sys.argv[1:]
parser = msgproto.MessageParser()
parser.process_identify(open(dict_path, 'rb').read(), decompress=False)
data = bytearray(open(stream, 'rb').read())
expected = 0
while data:
    size = parser.check_packet(data)
    if size == 0:
        break
    if size < 0:
        if data[:-size].strip(bytes([msgproto.MESSAGE_SYNC])):
            print(f'invalid {bytes(data[:-size]).hex()}')
        del data[:-size]
        continue
    block = data[:size]
    del data[:size]
    seq = block[msgproto.MESSAGE_POS_SEQ] & msgproto.MESSAGE_SEQ_MASK
    if direction == 'tx':
        if seq != expected:
            continue
        expected = (seq + 1) & msgproto.MESSAGE_SEQ_MASK
    if size == msgproto.MESSAGE_MIN:
        continue
    try:
        print(*parser.dump(block)[1:], sep='\n')
    except Exception as e:
        print(f'undecodable {bytes(block).hex()}: {e!r}')
