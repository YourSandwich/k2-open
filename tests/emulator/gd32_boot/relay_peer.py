"""Renode-side device behind noz0's transparent link (GD32 USART2, Renode usart3) for relay.py, run by IronPython 2.7.

write() is the write hook on usart3: it logs each BAUD write and each data byte noz0 sends. In mode 'bootloader' it
answers as relay.py's model of the device's bootloader (answer()), only to bytes sent at 115200 Bd; the replies go
straight into usart3's receive queue and are logged as 'peer' lines.
"""
import boot_trace

SLOW = 115200
peer = {}


def start(mode, frequency, replies):
    """mode 'bootloader' or 'silent'; replies maps 'hello' (a lone 0x75) and command bytes to the reply bytes."""
    peer.update(mode=mode, frequency=frequency, replies=replies, buf=[], brr=0)


def answer(buf, b, replies):
    """The reply to byte b after buf (changed in place): a lone 0x75 is the handshake, then [c, ~c] pairs."""
    buf.append(b)
    if buf == [0x75]:
        del buf[:]
        return replies.get('hello', [])
    if len(buf) < 2:
        return []
    c, check = buf
    del buf[:]
    if check == (~c) & 0xFF:
        return replies.get(c, [])
    buf.append(check)
    return []


def write(offset, value):
    if offset == 0x08:
        peer['brr'] = value & 0xFFFF
        boot_trace.note('brr usart3 %04x' % peer['brr'])
        return
    if offset != 0x04:
        return
    b = value & 0xFF
    boot_trace.note('tx usart3 %02x %s' % (b, 'bl' if boot_trace.pc() < boot_trace.BOOT_END else 'app'))
    slow = peer['brr'] and abs(peer['frequency'] / peer['brr'] - SLOW) < SLOW // 50
    if peer['mode'] != 'bootloader' or not slow:
        return
    usart = boot_trace.state['machine']['sysbus.usart3']
    for r in answer(peer['buf'], b, peer['replies']):
        usart.WriteChar(r)
        boot_trace.note('peer usart3 %02x' % r)
