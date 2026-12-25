"""A serial port nobody answers, for a stock program that needs the port to exist (K2_BOOT_TTYS4): a raw PTY linked at
<link>. It reads everything written to it, so a writer never blocks on a full PTY, records it raw in <out>.tx, and
writes nothing back. A TERM ends it between two reads.

usage: silent_tty.py <link> <out>
"""
import os, pty, select, signal, sys, tty

link, out = sys.argv[1:]
master, slave = pty.openpty()  # the slave stays open here, so the master side never reads EIO between two writers
tty.setraw(slave)
stop, wake = os.pipe()
os.set_blocking(wake, False)
signal.set_wakeup_fd(wake)
signal.signal(signal.SIGTERM, lambda *_: None)
with open(out + '.tx', 'wb', buffering=0) as tx:
    os.symlink(os.ttyname(slave), link)
    while stop not in select.select([master, stop], [], [])[0]:
        data = os.read(master, 4096)
        tx.write(data)
