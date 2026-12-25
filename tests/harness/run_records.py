"""Read a recorded boot's records (tests/emulator run dirs) as outside input: regular files only, capped, and
klippy.log as its single-line entries and config dumps. Shared by the replay corpus tools."""
import datetime, os, re, stat
from typing import NamedTuple

CAP = 64 << 20  # bytes read of one record; the klippy.log of a run with one filament change is about 1 MB
ENTRY = re.compile(r'\[([A-Z]+)\] (\d{4}-\d\d-\d\d \d\d:\d\d:\d\d,\d{3}) \[[^\]]*\] \[([^\]]*)\] (.*)')
DUMP_START, DUMP_END = '===== Config file =====', '======================='


class Refused(Exception):
    """A record a corpus cannot be built from, with the reason."""


class Entry(NamedTuple):
    line: int
    level: str
    stamp: float  # s on klippy's clock (its log's own stamps), for differences only
    logger: str
    text: str


def read(path, cap=CAP):
    """A record's bytes: a regular file, not a link or a FIFO, of at most cap bytes."""
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    except OSError as e:
        raise Refused(f'{path}: {e.strerror}') from None
    with os.fdopen(fd, 'rb') as f:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise Refused(f'{path}: not a regular file')
        data = f.read(cap + 1)
    if len(data) > cap:
        raise Refused(f'{path}: over {cap} bytes')
    return data


def klippy_log(text):
    """klippy.log's single-line entries, and the texts of its config dumps."""
    entries, dumps, dump = [], [], None
    for number, line in enumerate(text.split('\n'), 1):
        if dump is not None:
            if line == DUMP_END:
                dumps.append('\n'.join(dump))
                dump = None
            else:
                dump.append(line)
            continue
        m = ENTRY.fullmatch(line)
        if m is None:
            continue
        level, when, logger, message = m.groups()
        if message == DUMP_START:
            dump = []
            continue
        try:
            stamp = datetime.datetime.strptime(when, '%Y-%m-%d %H:%M:%S,%f').replace(
                tzinfo=datetime.timezone.utc).timestamp()
        except ValueError:
            raise Refused(f'klippy.log:{number}: stamp {when!r} unreadable') from None
        entries.append(Entry(number, level, stamp, logger, message))
    if dump is not None:
        raise Refused('klippy.log: a config dump without its end line')
    return entries, dumps
