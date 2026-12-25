"""Renode's stdin for tests/emulator's starts: a pipe held open until the start ends, since at EOF Renode's console thread
queues reads until .NET runs out of memory ; a start whose script ends Renode
writes 'quit' first, read at the prompt a failed script leaves, so that script still ends.
"""
import contextlib, os


@contextlib.contextmanager
def held_stdin(prefill=b''):
    """(r, w): r for Renode's stdin, w open until the block ends; prefill (under PIPE_BUF bytes) is written first."""
    r, w = os.pipe()
    try:
        os.write(w, prefill)
        yield r, w
    finally:
        os.close(r)
        os.close(w)
