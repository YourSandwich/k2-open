"""Class one paced live run for a batch's rerun rules: pacer_lag.py's verdict
and, for an invalid run, whether a shared host stall or the run's own load made it so.

usage: pace_class.py [--partial] <run dir> <r>   (prints pacer_lag.py's output, each second over 1 % with where it
                                                   lies, the shared spans, the exposure, then "class: <class>"; exit 0
                                                   valid, 1 invalid, 2 on any other argument or when pacer_lag.py
                                                   fails)

The shared spans and the exposure are printed for every run pacer_lag.py judged, valid or not, so that a shared-stall
rate (spans per wall hour) can be summed over runs. The exposure is rate_scan.py's: the wall hours from klippy's start
to the end of the last party's last second.

The classes, the first that applies:
- valid: pacer_lag.py exits 0;
- incomplete, pacer_lag.py not run: klippy never started (no command.txt), or the run has no party (no .renode.log);
- incomplete: a party has no pacer line, or, not under --partial, a party has no second after klippy's start or no
  final ratio line;
- link_lost: pacer_lag.py's "relays: <link> stalled" line;
- capture_incomplete: pacer_lag.py's "relays: capture incomplete" line;
- pacing: a second over 1 % outside every shared span, the run's own load;
- shared: every second over 1 % inside a shared span, or the relays silent together (pacer_lag.py's "<n> of at least
  2.5 s" with n over 0);
- unexplained: pacer_lag.py invalid for none of the above, as for a reason it gains later.
A shared span is where seconds of two different parties, each at least 0.5 % behind, overlap in wall time, overlaps
merged: over pacer_lag.py's own seconds
(party_seconds: the same anchor, command.txt's mtime, and the same r), those ending after klippy's start. rate_scan.py
anchors klippy's start at klippy.log's "Start printer at" instead.
"""
import datetime, re, subprocess, sys
from pathlib import Path

import pacer_lag

USAGE = 'usage: pace_class.py [--partial] <run dir> <r>'
SLOW = 0.005  # rate_scan.py's LIMIT
RELAY_STALLS = re.compile(r'^relays: largest silence released together .*, (\d+) of at least ', re.M)
LINK_LOST = re.compile(r'^relays: \S+ stalled: ', re.M)
CAPTURE = re.compile(r'^relays: capture incomplete: ', re.M)


def shared_spans(parties):
    """The shared spans, (begin, end) in wall s from klippy's start, merged, over {party: party_seconds' seconds}."""
    slow = sorted((begin, end, party) for party, seconds in parties.items()
                  for lag, end, _, begin in seconds if lag >= SLOW and end > 0)
    overlaps = []
    for i, (_, end, party) in enumerate(slow):
        # sorted by begin: a later second overlaps this one only while it begins before this one ends
        for j in range(i + 1, len(slow)):
            other_begin, other_end, other = slow[j]
            if other_begin >= end:
                break
            if other != party and other_begin < min(end, other_end):
                overlaps.append((other_begin, min(end, other_end)))
    spans = []
    for begin, end in sorted(overlaps):
        if spans and begin <= spans[-1][1]:
            spans[-1][1] = max(spans[-1][1], end)
        else:
            spans.append([begin, end])
    return spans


def read_parties(run, ratio, partial):
    """{party: party_seconds' seconds} for every party with pacer lines, and a line for each party that leaves the run
    incomplete."""
    start = datetime.datetime.fromtimestamp((run / 'command.txt').stat().st_mtime)
    parties, incomplete = {}, []
    for log in sorted(run.glob('*.renode.log')):
        party = log.name.removesuffix('.renode.log')
        text, seconds = pacer_lag.party_seconds(log, start, ratio)
        if seconds is None:
            incomplete.append(f'{party}: no pacer lines')
            continue
        if not partial and not (any(s[1] > 0 for s in seconds) and pacer_lag.FINAL.search(text)):
            incomplete.append(f"{party}: no second after klippy's start or no final ratio line")
        parties[party] = seconds
    return parties, incomplete


def classify(parties, incomplete, spans, lag_output):
    """The class of a run pacer_lag.py called invalid with lag_output, and the lines saying why."""
    if incomplete:
        return 'incomplete', incomplete
    if LINK_LOST.search(lag_output):
        return 'link_lost', []
    if CAPTURE.search(lag_output):
        return 'capture_incomplete', []
    over = sorted((begin, end, party, lag, virtual) for party, seconds in parties.items()
                  for lag, end, virtual, begin in seconds if lag > pacer_lag.LIMIT and end > 0)
    lines, single = [], 0
    for begin, end, party, lag, virtual in over:
        shared = any(a < end and b > begin for a, b in spans)
        single += not shared
        lines.append(f'{party}: {lag:.2%} behind in the second to virtual {virtual} s, {begin:.1f}-{end:.1f} wall s '
                     f"from klippy's start, {'shared' if shared else 'single'}")
    relay_stalls = RELAY_STALLS.search(lag_output)
    if single:
        return 'pacing', lines
    if over or relay_stalls and int(relay_stalls[1]):
        return 'shared', lines
    return 'unexplained', lines


def main(args):
    partial = args[:1] == ['--partial']
    args = args[partial:]
    try:
        run, ratio = Path(args[0]), float(args[1])
    except (IndexError, ValueError):
        print(USAGE, file=sys.stderr)
        return 2
    if len(args) != 2:
        print(USAGE, file=sys.stderr)
        return 2
    # pacer_lag.py says "klippy not started", valid so far, under --partial, fails on the missing file without it, and
    # finds nothing invalid without a party: neither run is a record
    missing = ('klippy not started: no command.txt' if not (run / 'command.txt').exists()
               else 'no party: no .renode.log' if not any(run.glob('*.renode.log')) else None)
    if missing:
        print(f'{missing}\nclass: incomplete')
        return 1
    lag = subprocess.run([sys.executable, Path(__file__).with_name('pacer_lag.py'), *(['--partial'] * partial),
                          str(run), args[1]], capture_output=True, text=True)
    print(lag.stdout, end='')
    if lag.returncode not in (0, 1) or lag.stderr:
        print(f'pacer_lag.py failed: exit {lag.returncode}, {lag.stderr.strip()!r}', file=sys.stderr)
        return 2
    parties, incomplete = read_parties(run, ratio, partial)
    spans = shared_spans(parties)
    name, lines = ('valid', []) if lag.returncode == 0 else classify(parties, incomplete, spans, lag.stdout)
    exposure = max([end for seconds in parties.values() for _, end, _, _ in seconds] + [0])
    for line in lines:
        print(line)
    print(f'shared spans: {len(spans)}' + ''.join(f', {a:.1f}-{b:.1f}' for a, b in spans))
    print(f"exposure: {exposure / 3600:.4f} wall h from klippy's start")
    print(f'class: {name}')
    return int(name != 'valid')


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
