"""Startup and run cost of a flashing tool, inside the flash harness (stock or ours via K2_FLASH_OURS=1).

usage: python3 /harness/perf.py first <n> <tool> <args, {port} for the port>
           time from spawning the tool to its first byte on a fresh PTY; the tool is then killed
       python3 /harness/perf.py full <n> <tool> <args>
           a complete run against the harness peers: wall time and CPU time (user + system)
Prints min, median and max in ms.
"""
import os, pty, resource, select, statistics, subprocess, sys, time

mode, n, argv = sys.argv[1], int(sys.argv[2]), sys.argv[3:]


def cpu():
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def first():
    master, slave = pty.openpty()
    start = time.monotonic()
    proc = subprocess.Popen([a.replace('{port}', os.ttyname(slave)) for a in argv],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    select.select([master], [], [], 10)
    elapsed = time.monotonic() - start
    proc.kill()
    proc.wait()
    os.close(master)
    os.close(slave)
    return elapsed, None


def full():
    start, cpu_start = time.monotonic(), cpu()
    subprocess.run(argv, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return time.monotonic() - start, cpu() - cpu_start


runs = [first() if mode == 'first' else full() for _ in range(n)]
for label, values in (('wall', [r[0] for r in runs]), ('cpu', [r[1] for r in runs if r[1] is not None])):
    if values:
        print('%s %s ms: min %.1f median %.1f max %.1f' % (' '.join(argv), label, min(values) * 1000,
                                                          statistics.median(values) * 1000, max(values) * 1000))
