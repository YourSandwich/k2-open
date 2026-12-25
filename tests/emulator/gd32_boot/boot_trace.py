"""Renode-side probes for q1.py, run by Renode's IronPython 2.7: USART bytes, CPU state samples and read counts.

start() opens the observation file. tx() is a write hook on a USART (offset 0x04 is its data register); rd() and wr()
are read and write hooks on rcu and the GPIO ports, counted only while the PC is in the bootloader; sample() names the
CPU's state (`crc` in the app check); marker() tells whether a RAM word still holds the value q1.py wrote there.
Lines are '<virtual s> <text>'.
"""
BOOT_END = 0x08003000
MARK = 0x4B324B32
state = {}
counts = {}


def start(path, m, wait, callees, reg, crc, app_end):
    state.update(out=open(path, 'a'), machine=m, wait=wait, callees=callees, reg=reg, crc=crc, app_end=app_end)


def note(text):
    seconds = state['machine'].LocalTimeSource.ElapsedVirtualTime.TotalSeconds
    state['out'].write('%.6f %s\n' % (seconds, text))
    state['out'].flush()


def pc():
    return state['machine']['sysbus.cpu'].PC.RawValue


def inside(addr, ranges):
    return any(lo <= addr < hi for lo, hi in ranges)


def tx(uart, offset, value):
    if offset == 0x04:
        note('tx %s %02x %s' % (uart, value & 0xFF, 'bl' if pc() < BOOT_END else 'app'))


def count(key):
    if pc() < BOOT_END:
        counts[key] = counts.get(key, 0) + 1


def rd(name, offset, value):
    count('%s r%02x' % (name, offset))
    return value


def wr(name, offset):
    count('%s w%02x' % (name, offset))


def sample():
    """The wait loop is the wait function, or a leaf it calls (LR in the wait function); its timeout register tells
    the bounded window (15000) from the unbounded wait (0xFFFFFFFF)."""
    cpu = state['machine']['sysbus.cpu']
    p = cpu.PC.RawValue
    if inside(p, state['wait']) or (inside(p, state['callees']) and
                                    inside(cpu.GetRegister(14).RawValue & ~1, state['wait'])):
        r = cpu.GetRegister(state['reg']).RawValue
        name = 'window' if r == 15000 else 'forever' if r == 0xFFFFFFFF else 'wait'
    elif inside(p, state['crc']):
        name = 'crc'
    elif 0x08000000 <= p < BOOT_END:
        name = 'bl'
    elif BOOT_END <= p < state['app_end']:
        name = 'app'
    else:
        name = 'other'
    note('state %s %08x' % (name, p))


def marker(addr):
    kept = state['machine'].SystemBus.ReadDoubleWord(addr) == MARK
    note('marker %s' % ('kept' if kept else 'cleared'))


def dump_counts():
    for key in sorted(counts):
        note('count %s %d' % (key, counts[key]))
