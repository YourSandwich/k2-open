"""What the scenes of the small parts share: stand-ins, the program under a trace with a terminal of its own, and the record.
Only for inside.sh, in the container that start_diff.sh throws away."""
import os
import subprocess
import threading
import time
from pathlib import Path

PATIENCE = 90  # seconds for one step: the emulation on a busy PC
RECORD = open('/out/messages', 'w', 1)


def note(text):
    RECORD.write(text + '\n')


def stand_in(*paths, then='exit 0'):
    """Puts a script in the place of each program that writes its command line down."""
    for path in map(Path, paths):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.unlink(missing_ok=True)
        path.write_text(f'#!/bin/sh\necho "${{ACTION:+ACTION=$ACTION }}$0 $*" >> /out/raw.commands\n{then}\n')
        path.chmod(0o755)


def until(condition, what):
    end = time.monotonic() + PATIENCE
    while not (found := condition()):
        if time.monotonic() > end:
            raise TimeoutError(f'{what}: nothing in {PATIENCE} s')
        time.sleep(0.02)
    return found


class Program:
    """A program whose output goes to a terminal, so that each line comes when it is printed."""

    def __init__(self, *words, trace='/out/trace/%d'):
        near, far = os.openpty()
        extra = {'QEMU_STRACE': '1', 'QEMU_LOG_FILENAME': trace} if trace else {}
        self.process = subprocess.Popen(words, stdin=subprocess.DEVNULL, stdout=far, stderr=far,
                                        env={**os.environ, **extra})
        os.close(far)
        self.text = b''
        self.reader = threading.Thread(target=self.read, args=(near,), daemon=True)
        self.reader.start()

    def read(self, terminal):
        try:
            while data := os.read(terminal, 4096):
                self.text += data
        except OSError:  # the last one that held the terminal is gone
            pass

    def end(self):
        """Waits until the program has ended and gives its status and all it printed."""
        status = self.process.wait(PATIENCE)
        self.reader.join(PATIENCE)
        return status, self.text.decode(errors='replace').replace('\r\n', '\n')
