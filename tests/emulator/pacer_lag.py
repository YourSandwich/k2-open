"""Check that every party of a paced live run kept its pacer's ratio from klippy's start, that its relays kept
forwarding, and that its MCUs kept taking klippy's blocks (tests/emulator/time.md).

usage: pacer_lag.py [--partial] [--cpu-max <rate>] <run dir> <r>   (exit 1 when the run is invalid, 2 on any other
                                                                    argument)

A party is a <name>.renode.log; its pacer logs a line once per virtual second (Pacer.cs). Between two such lines the
party ran one virtual second in the host time between their Renode log stamps (0.1 ms; the line's own host column is
rounded to 0.1 s), so it fell r x that time - 1 behind. The run is invalid when a second that ends after klippy's
start is more than 1 % behind, or a party has no pacer lines, no such second or no final `ratio` line. klippy's start
is command.txt's mtime: entry.sh writes it just before it launches klippy. Each party's start-up tail, its last second
over 1 % before klippy's start, is printed too, so a shrinking margin shows before it becomes a failure.

A relay (pty_relay.py, the mcu, nozzle_mcu and rpi links) that stops reading stops both directions, and pacing does not
see it. So the run is also invalid when all three relays read nothing for STALL wall s or more, between the latest
relay's first read and the earliest relay's last host write, and then read again within RELEASE of each other: three
processes resuming at one instant is a shared stall, while quiet traffic resumes on one link (plain quiet reached 3.81
wall s in runs without a stall). Each relay stamps from its own start: its origin in relays.txt, or in a run without
relays.txt its log's mtime less its last stamp, as klippy's start is command.txt's mtime (an mtime is the last read's
time only while the capture keeps up). The largest silence released together is printed either way. Not seen: a stall on
one or two relays, and a shared silence under STALL, which can still shift host-timed figures (1.8 s is 0.13 virtual s
at r 0.07). And every relay with an origin in relays.txt must have ended 0 there (entry.sh's exit line once it has
exited): 3 is a capture stopped past capture.py's bound, no line a run cut before the capture was written out. Not
judged under --partial, the relays still running, nor without relays.txt.

A link is lost too when its MCU stops taking klippy's blocks while pacing and the relays go on: klippy resends the block
the MCU waits for, the MCU keeps sending without acking it, and klippy shuts down with "Lost communication". Each MCU
block carries the host seq the MCU expects next, a change of it the ack of the block before. So the run is invalid when
a relay log (mcu, nozzle_mcu, rpi) ends with its MCU waiting for a block the host resent RESENDS times or more while it
waited, in a line naming the link, the seq, the block's first send in relay s (the log's stamps) and the resends. Not
judged under --partial: a wait has been acked after 4 resends. For each link the acked wait with a resend whose ack came
longest after the block's first send is printed either way, never judged: a valid run held a block 6.78 relay s, about
0.54 virtual s at r 0.08. Not seen: a stall that recovers, as a verdict; an MCU gone silent; a stale retransmit read
after the MCU's ack, which can count as the next block of that seq's first send (one extra resend at most; no case
known). Every change of the MCU's seq counts as an ack, a jump too (none in 1779 relay logs).

The pacers and relays do not see klippy itself. Its CPU is printed for every run as a rate in real CPU seconds per
klippy second: the cputime between its first Stats line and its last, over r, since libfaketime scales the process CPU
clocks by the rate as it scales time (libfaketime.c:4470-4477, 0.9.13), divided by the klippy seconds between them. At r
0.07 a klippy second is 14.3 wall s, so 0.18 is 1.3 % of a core. It can rise while the pacers keep up: four bed meshes
ran at 0.1673-0.1837, one at 0.7361, its host-timed phases slow. libfaketime's sem_timedwait and its
pthread_cond_timedwait on a CLOCK_MONOTONIC condvar such as the GIL's can spin under the rate, which
faketime_waits.patch cures. With --cpu-max, the bound from the gate's own stock runs on that host, a run over it is
invalid, and so is one without a Stats span; a run with module swaps (swaps.txt) is only reported, over stock's bound or
without a span, a port's CPU being its own cost, not the host's. klippy's start-up front-loads the rate (one run: 0.90
at 6 klippy s, 0.14 at 60, 0.091 at its end, 192), so a bound holds for one gate's input only, and --partial prints the
rate so far without judging it.

--partial judges a run still going, for a wrapper polling it: the seconds so far, up to each party's last complete
pacer line (a line still being written does not match), by the same rule; no final line or second after klippy's start
is needed yet, and before command.txt exists klippy has not started, which passes.
"""
import bisect, datetime, re, sys
from pathlib import Path

# a pacer line, its stamp's fields and its virtual second bounded so that a line no Renode wrote cannot overflow int()
# or fail float(): it is not a pacer line
SECOND = re.compile(r'^\[(\d{2}):(\d{2}):(\d{2}\.\d{1,9})\] .*\.pacer: virtual (\d{1,9}(?:\.\d{1,9})?) s, '
                    r'host [\d.]+ s: \d+ of \d+ syncs behind$')
FINAL = re.compile(r'\.pacer: ratio [\d.]+: ')
STATS = re.compile(r'\] Stats (\d+(?:\.\d+)?): .*\bcputime=(\d+(?:\.\d+)?)', re.M)
READ = re.compile(r'^(\d+\.\d+) ([<>]) ((?:[0-9a-f]{2})*)$', re.M)
USAGE = 'usage: pacer_lag.py [--partial] [--cpu-max <rate>] <run dir> <r>'
LIMIT = 0.01
# wall s; a thin margin: over 292 live runs, silences released together reached 1.89 s in runs without a stall
# (1.80 s in a valid one) and 3.20 s or more in every run with one (each with klippy's retransmits and the MCUs' reports
# waiting at the release)
STALL = 2.5
RELEASE = 0.05
# the MCUs that stopped taking blocks ended waiting through 9, 23 and 24 resends; no other of 1779 relay logs ended
# through more than 2 (an MCU gone silent)
RESENDS = 3


def msgblocks(data):
    """The msgblocks in data, framed as msgproto frames them less the CRC (length 5-64, seq byte 0x1_, last byte
    0x7e), and the incomplete tail; bytes that frame none are dropped up to the next 0x7e."""
    blocks, i = [], 0
    while i < len(data):
        n = data[i]
        if 5 <= n <= 64 and i + n > len(data):
            return blocks, data[i:]
        if 5 <= n <= 64 and data[i + 1] & 0xf0 == 0x10 and data[i + n - 1] == 0x7e:
            blocks.append(data[i:i + n])
            i += n
        else:
            sync = data.find(b'\x7e', i)
            i = len(data) if sync < 0 else sync + 1
    return blocks, b''


def waits(reads):
    """One link's waits from its relay reads (stamp, way, data): each MCU block carries the host seq the MCU expects
    next, so the MCU waits for that block until the seq changes, its ack. A resend is a host block with the seq waited
    for, sent while the MCU waits and after a send of the same block. Gives (seq, its first send, resends) of the last
    wait, and (ack - first send, first send, seq, resends) of the acked wait with a resend whose ack came longest after
    its first send, or None."""
    carry, sent, expect, resends, acked = {'<': b'', '>': b''}, {}, None, 0, []
    for t, way, data in reads:
        blocks, carry[way] = msgblocks(carry[way] + data)
        for seq in (block[1] for block in blocks):
            if way == '>':
                if seq == expect and seq in sent:
                    resends += 1
                sent.setdefault(seq, t)
            elif seq != expect:
                if resends:
                    acked.append((t - sent[expect], sent[expect], expect, resends))
                # klippy holds at most 12 blocks unacked (serialqueue.c MAX_PENDING_BLOCKS), so a seq outside the 12
                # from the one waited for is an acked block's, and its next send a new block
                sent = {s: first for s, first in sent.items() if (s - seq) % 16 < 12}
                expect, resends = seq, 0
    return (expect, sent.get(expect), resends), max(acked, default=None)


def pacer_seconds(text):
    """A .renode.log's pacer lines: the day offset its stamps carry, their stamps (Renode's log stamps, in seconds of
    the day, a day added each time they go back, as past midnight) and the virtual second each line ends."""
    day, stamps, virtual = 0, [], []
    for match in filter(None, map(SECOND.match, text.splitlines())):
        stamp = day + int(match[1]) * 3600 + int(match[2]) * 60 + float(match[3])
        if stamps and stamp < stamps[-1]:
            day, stamp = day + 86400, stamp + 86400
        stamps.append(stamp)
        virtual.append(match[4])
    return day, stamps, virtual


def party_seconds(log, start, ratio):
    """A party's .renode.log text and its pacer seconds against klippy's start (a datetime), each (how far behind r it
    fell, wall s from klippy's start to the second's end, the virtual second it ends, wall s from klippy's start to its
    beginning); the seconds None when the log has no pacer line."""
    text = log.read_text(errors='replace')
    day, stamps, virtual = pacer_seconds(text)
    if not stamps:
        return text, None
    # the stamps carry no date: the last one is the latest such time at or before the file's last write
    end = datetime.datetime.fromtimestamp(log.stat().st_mtime)
    last = datetime.datetime.combine(end.date(), datetime.time()) + datetime.timedelta(seconds=stamps[-1] - day)
    if last > end + datetime.timedelta(minutes=1):
        last -= datetime.timedelta(days=1)
    klippy_stamp = stamps[-1] + (start - last).total_seconds()
    return text, [(ratio * (b - a) - 1, b - klippy_stamp, v, a - klippy_stamp)
                  for a, b, v in zip(stamps, stamps[1:], virtual[1:])]


def main():
    args, partial, cpu_max = sys.argv[1:], False, None
    try:
        while len(args) > 2:
            flag, *args = args
            if flag == '--partial':
                partial = True
            elif flag == '--cpu-max':
                cpu_max, args = float(args[0]), args[1:]
            else:
                raise ValueError(flag)
        run, ratio = Path(args[0]), float(args[1])
    except (IndexError, ValueError):
        print(USAGE, file=sys.stderr)
        sys.exit(2)
    if partial and not (run / 'command.txt').exists():
        print('klippy not started')
        sys.exit(0)
    start = datetime.datetime.fromtimestamp((run / 'command.txt').stat().st_mtime)
    invalid = False
    for log in sorted(run.glob('*.renode.log')):
        party = log.name.removesuffix('.renode.log')
        text, seconds = party_seconds(log, start, ratio)
        if seconds is None:
            print(f'{party}: no pacer lines')
            invalid = True
            continue
        after = [s for s in seconds if s[1] > 0]
        over = [s for s in after if s[0] > LIMIT]
        tail = [s for s in seconds if s[1] <= 0 and s[0] > LIMIT]
        final = FINAL.search(text)
        report = [f"{len(after)} seconds from klippy's start, {len(over)} over {LIMIT:.0%}"]
        if after:
            lag, _, at, _ = max(after)
            report.append(f'max {lag:.2%} behind in the second to virtual {at} s')
        report.append(f"start-up slow until {-tail[-1][1]:.1f} s before klippy's start" if tail
                      else 'no slow start-up second')
        if over and over[0] is after[0]:
            report.append("slow from klippy's start on")
        if not final and not partial:
            report.append('no final ratio line')
        print(f'{party}: ' + ', '.join(report))
        invalid |= bool(over) or not partial and (not after or not final)
    record = run / 'relays.txt'
    entries = [line.split() for line in record.read_text().splitlines()] if record.exists() else []
    origins = {e[0]: float(e[2]) for e in entries if len(e) == 3 and e[1] == 'origin'}
    ends = {e[0]: e[2] for e in entries if len(e) == 3 and e[1] == 'exit'}
    links = ('mcu', 'nozzle_mcu', 'rpi')
    logs = [run / f'{link}.log' for link in links]
    # a read with no data, logged without hex, comes when one side has closed: in a burst once Renode is gone, and it
    # ends a log whose mtime the clock is then taken from
    reads = {link: [(float(t), way, bytes.fromhex(data))
                    for t, way, data in READ.findall(log.read_text(errors='replace'))]
             for link, log in zip(links, logs) if log.exists()}
    rows = list(reads.values())
    if not rows:
        print('relays: no relay logs')
    elif len(rows) < 3 or not all(any(d == '>' for _, d, _ in r) for r in rows):
        print('relays: not judged, a relay log missing or without a host write yet')
    else:
        if all(link in origins for link in links):
            starts = [origins[link] for link in links]
        else:
            starts = [log.stat().st_mtime - r[-1][0] for log, r in zip(logs, rows)]
        stamps = [[start + t for t, _, _ in r] for start, r in zip(starts, rows)]
        low = max(s[0] for s in stamps)
        high = min(start + max(t for t, d, _ in r if d == '>') for start, r in zip(starts, rows))
        merged = sorted(t for s in stamps for t in s if low <= t <= high)
        shared = []  # (wall s, start) released together, longest first, down to the first under STALL
        for length, a, b in sorted(((b - a, a, b) for a, b in zip(merged, merged[1:])), reverse=True):
            release = [s[bisect.bisect_left(s, b)] for s in stamps]
            if max(release) - min(release) <= RELEASE:
                shared.append((length, a))
                if length < STALL:
                    break
        stalls = [s for s in shared if s[0] >= STALL]
        if shared:
            print(f'relays: largest silence released together {shared[0][0]:.2f} wall s at '
                  f'{datetime.datetime.fromtimestamp(shared[0][1]):%H:%M:%S}, {len(stalls)} of at least {STALL} s')
        else:
            print('relays: no silence released together')
        invalid |= bool(stalls)
    lost = []
    for link, link_reads in reads.items():
        (seq, first, resends), acked = waits(link_reads)
        if acked:
            delay, sent_at, waited, count = acked
            print(f'relays: {link} largest recovered wait: seq {waited:#04x} first sent at {sent_at:.3f} relay s, '
                  f'{count} resend{"s" * (count > 1)} over {delay:.2f} relay s')
        else:
            print(f'relays: {link} largest recovered wait: none')
        if resends >= RESENDS:
            lost.append(f'{link} stalled: seq {seq:#04x} first sent at {first:.3f} relay s, resent {resends} times '
                        'without an ack')
    if reads and not partial:
        for line in lost or ['no link stalled']:
            print(f'relays: {line}')
        invalid |= bool(lost)
    if origins and not partial:
        unended = [f'{name} exit {ends[name]}' if name in ends else f'{name} not finished'
                   for name in origins if ends.get(name) != '0']
        print(f'relays: capture incomplete: {", ".join(unended)}' if unended else 'relays: every capture complete')
        invalid |= bool(unended)
    klippy_log, swaps = run / 'klippy.log', run / 'swaps.txt'
    klippy_text = klippy_log.read_text(errors='replace') if klippy_log.exists() else ''
    stats = [tuple(map(float, s)) for s in STATS.findall(klippy_text)]
    swapped = swaps.exists() and bool(swaps.read_text().strip())
    span = stats[-1][0] - stats[0][0] if stats else 0
    bound = None if partial else cpu_max
    if span <= 0:
        print('klippy CPU: no Stats span')
        invalid |= bound is not None and not swapped
    else:
        cpu = (stats[-1][1] - stats[0][1]) / ratio
        rate = cpu / span
        report = f'klippy CPU: {cpu:.1f} s over {span:.1f} klippy s, {rate:.4f} per klippy s'
        if bound is not None and rate <= bound:
            report += f', within {bound:g}'
        elif bound is not None:
            report += f", over stock's bound {bound:g}, reported only (swaps.txt)" if swapped else f', over {bound:g}'
            invalid |= not swapped
        print(report)
    print('invalid' if invalid else 'valid so far' if partial else 'valid')
    sys.exit(invalid)


if __name__ == '__main__':
    main()
