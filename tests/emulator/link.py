"""Tell which mcu link two live runs had, and refuse to compare runs on different links or at different r.

usage: link.py <run_a> <run_b>   (prints each run's link; exit 2 when the links or the r differ, or a run's link cannot
                                  be told)
       link.py <run>             (prints its link; exit 2 when it cannot be told)

Host-timed figures move with r too: libfaketime runs klippy's clock at r times the host's, so klippy's own work lands in
klippy s as its wall s times r. A pair's r is each run's command.txt FAKETIME rate; two unpaced runs agree, a paced run
and an unpaced one do not.

The link is the line rate of klippy's USARTs to mcu and nozzle_mcu, which Renode's STM32_UART takes as frequency / BRR
for both directions. The images write BRR 0x104: at the platform's default of 8 MHz that is 30769 Bd, at the APB1 60 MHz
gd32f303.repl gives usart2 and usart3, 230769. Host-timed figures move with it (a homing approach's intervals are 16-35
ms shorter on the faster link), so a gate with such rules compares runs on one link only. A run tells its link, in this
order:
- links.txt: run.sh's BaudRate reads at teardown, every non-zero one the same; an empty one, the teardown cut before
  any answer, is no record, and the result says so;
- gd32f303_cyccnt.repl: run.sh's copy of the platform under K2_BOOT_CYCCNT, usart2's frequency / 0x104, the 8 MHz
  default without a usart2 entry;
- measured, paced runs only, from the relay's per-read log of each link (<mcu>.log) and the run's r (command.txt's
  FAKETIME rate; an unpaced run has no virtual-to-wall ratio): STM32_UART takes received bytes from its queue one
  character time apart, so the MCU answers a host block only once all its bytes have entered. Per isolated single-block
  host write (no read in the 50 wall ms before it, the next read the MCU's, its length its first byte), the virtual time
  to that read per byte is the line's byte time plus the MCU's turnaround. A write of several blocks, as klippy sends
  while stepping, is answered once its first block is in, so dividing by all its bytes shortens the figure (in one run
  338 of 660 isolated mcu writes, a median of 15.6 us over all 660). The median over a link's single-block writes
  classifies it by WINDOWS; mcu and nozzle_mcu must agree.
A median in no window or mcu and nozzle_mcu apart contradict any record; a record stands when the measurement is
only missing (no log, too few writes) and must agree with it otherwise; a run with neither cannot be told.
"""
import re, statistics, sys
from pathlib import Path

BRR = 0x104
# virtual us per byte, median over a link's isolated single-block writes, for each line rate: the lines' byte times are
# 325.0 and 43.33 us (10 bits); thirteen runs on both links measured 327.1-353.9 and 45.2-60.8, each window about a
# quarter wider
WINDOWS = {30769: (325.0, 400.0), 230769: (43.3, 80.0)}
MIN_WRITES = 100  # the thirteen runs had 114 to 4418 per link
ISOLATED = 0.05  # wall s without a relay read before a host write


class Unknown(Exception):
    pass


def recorded(run):
    """The run's recorded line rate and where it was read, or None."""
    links = run / 'links.txt'
    if links.exists() and links.stat().st_size:
        fields = (line.split() for line in links.read_text().splitlines())
        rates = {int(f[2]) for f in fields if len(f) == 3 and f[2] != '0'}
        if len(rates) != 1:
            raise Unknown(f'links.txt holds {sorted(rates) or "no rate"}')
        return rates.pop(), 'links.txt'
    repl = run / 'gd32f303_cyccnt.repl'
    if repl.exists():
        m = re.search(r'^usart2:\s*\n\s+frequency:\s*(\d+)', repl.read_text(), re.M)
        return int(m.group(1)) // BRR if m else 8000000 // BRR, 'gd32f303_cyccnt.repl'
    return None


def byte_times(log, r):
    """Virtual s per byte from each isolated single-block host write to the MCU's next read."""
    rows = [(float(p[0]), p[1], p[2]) for p in (line.split() for line in open(log)) if len(p) == 3]
    return [(rows[i + 1][0] - t) * r / (len(h) // 2) for i, (t, d, h) in enumerate(rows)
            if d == '>' and len(h) == 2 * int(h[:2], 16) and i > 0 and t - rows[i - 1][0] >= ISOLATED
            and i + 1 < len(rows) and rows[i + 1][1] == '<']


def ratio(run):
    """The run's r, command.txt's FAKETIME rate, or None for an unpaced run."""
    command = run / 'command.txt'
    m = re.search(r'FAKETIME=\+0\.0x(\d+(?:\.\d+)?)', command.read_text(errors='replace')) if command.exists() else None
    return float(m.group(1)) if m else None


def measured(run):
    """The run's measured line rate, or (None, why) when there is too little to measure; Unknown when the logs
    contradict any line rate."""
    r = ratio(run)
    if r is None:
        return None, 'unpaced: no FAKETIME rate'
    rates = {}
    for link in ('mcu', 'nozzle_mcu'):
        if not (run / f'{link}.log').exists():
            return None, f'no {link}.log'
        times = byte_times(run / f'{link}.log', r)
        if len(times) < MIN_WRITES:
            return None, f'{link}: {len(times)} isolated writes, under {MIN_WRITES}'
        median = statistics.median(times) * 1e6
        rates[link] = next((rate for rate, (low, high) in WINDOWS.items() if low <= median <= high), None)
        if rates[link] is None:
            raise Unknown(f'{link}: median {median:.1f} us per byte, in no window')
    if rates['mcu'] != rates['nozzle_mcu']:
        raise Unknown(f"mcu measures {rates['mcu']}, nozzle_mcu {rates['nozzle_mcu']}")
    return rates['mcu'], 'measured'


def link(run):
    record = recorded(run)
    rate, how = measured(run)
    links = run / 'links.txt'
    cut = 'links.txt empty, teardown cut; ' if links.exists() and not links.stat().st_size else ''
    if record and rate and record[0] != rate:
        raise Unknown(f'{cut}{record[1]} gives {record[0]}, measured {rate}')
    if record:
        return record[0], cut + record[1] + (', measured alike' if rate else f'; not measured: {how}')
    if rate:
        return rate, cut + how
    raise Unknown(f'{cut}no record, and not measured: {how}')


def pair(a, b):
    """The (link, r) both runs had, the key of a host-timed tolerance table; Unknown naming why when a run's link
    cannot be told or the runs' links or r differ."""
    keys = []
    for run in (a, b):
        try:
            keys.append((link(run)[0], ratio(run)))
        except Unknown as e:
            raise Unknown(f'{run}: link unknown: {e}') from None
    (la, ra), (lb, rb) = keys
    if la != lb:
        raise Unknown(f'different links, {la} against {lb} Bd')
    if ra != rb:
        raise Unknown(f'different r, {" against ".join("unpaced" if r is None else f"{r:g}" for r in (ra, rb))}')
    return keys[0]


def at(key):
    """A table key as a refusal names it: 'the 230769 Bd link at r 0.065'."""
    rate, r = key
    return f'the {rate} Bd link ' + ('unpaced' if r is None else f'at r {r:g}')


def held(table):
    """A table's keys as a refusal lists them: '30769 Bd at r 0.08, 230769 Bd at r 0.08', or 'none'."""
    return ', '.join(f'{rate} Bd ' + ('unpaced' if r is None else f'at r {r:g}') for rate, r in sorted(table)) or 'none'


if __name__ == '__main__':
    links = []
    for arg in sys.argv[1:3]:
        try:
            rate, how = link(Path(arg))
        except Unknown as e:
            print(f'{arg}: link unknown: {e}')
            sys.exit(2)
        print(f'{arg}: {rate} Bd ({how})')
        links.append(rate)
    if len(links) == 2 and links[0] != links[1]:
        print(f'different links, {links[0]} against {links[1]} Bd: a gate with host-timed rules compares one link only')
        sys.exit(2)
    rs = [ratio(Path(arg)) for arg in sys.argv[1:3]]
    if len(rs) == 2 and rs[0] != rs[1]:
        print(f'different r, {" against ".join("unpaced" if r is None else f"{r:g}" for r in rs)}: a gate with '
              'host-timed rules compares one r only')
        sys.exit(2)
