"""A relay's capture files, written by a thread of their own so the relay's forwarding never waits on the disk.

A write to the run dir can block for seconds while the host's disk stalls; a relay that writes in its forwarding loop
stops forwarding for that long. put() only queues. Past BOUND bytes held, capture stops for the rest of the run, so
every file stays a clean prefix of what passed, and close() reports the loss and returns exit status 3.
"""
import queue, sys, threading

BOUND = 16 << 20  # bytes held; the largest capture of a whole run (mcu's tx, rx, log, 76 min of bed mesh) is 1.6 MB


class Capture:
    def __init__(self, files):
        """files: {key: (path, mode, buffering)}, opened by the writer, so a path that blocks on open holds only it."""
        self.queue = queue.SimpleQueue()
        self.queued = self.written = 0  # each counted by one thread alone
        self.lost_reads = self.lost_bytes = 0
        self.writer = threading.Thread(target=self.write, args=(files,), daemon=True)
        self.writer.start()

    def put(self, *items):
        """One read's writes, (key, data) each, in order; never blocks."""
        size = sum(len(data) for _, data in items)
        if self.lost_reads or self.queued - self.written + size > BOUND:
            self.lost_reads += 1
            self.lost_bytes += size
            return
        self.queued += size
        self.queue.put(items)

    def write(self, files):
        opened = {key: open(*spec) for key, spec in files.items()}
        while (items := self.queue.get()) is not None:
            for key, data in items:
                opened[key].write(data)
            self.written += sum(len(data) for _, data in items)
        for f in opened.values():
            f.close()

    def close(self):
        """Write out everything queued; the exit status, 3 when capture stopped."""
        self.queue.put(None)
        self.writer.join()
        if self.lost_reads:
            print(f'lost {self.lost_reads} reads ({self.lost_bytes} bytes) of capture past {BOUND} bytes held',
                  file=sys.stderr)
        return 3 if self.lost_reads else 0
