"""Self-test for link.py on synthetic run dirs: each case states the exit status and a line it must print. Then its
helpers pair, at and held, called in-process: each row its value, or the message of the link.Unknown it raises.

usage: python3 tests/emulator/link_selftest.py
"""
import subprocess, sys, tempfile
from pathlib import Path

LINK = Path(__file__).with_name('link.py')
sys.path.insert(0, str(LINK.parent))
import link
R = 0.08
OLD, FIXED, BETWEEN = 325.0e-6, 43.33e-6, 150e-6  # virtual s per byte: the two lines' and one in no window
TURNAROUND = 10e-6  # virtual s the MCU takes before it answers


def relay_log(path, byte_time, writes, multi, r):
    """An MCU read, then `writes` isolated host writes of one 8- to 20-byte block 0.2 wall s apart, each answered after
    its bytes' line time and the turnaround (at most 81 wall ms on the old line at R); with `multi`, every other write
    carries a second block, answered once the first is in."""
    lines, t = ['0.000000 < 0110f17e'], 1.0
    for i in range(writes):
        n = 8 + i % 13
        block = f'{n:02x}' + '00' * (n - 1)
        lines += [f'{t:.6f} > {block * (2 if multi and i % 2 else 1)}',
                  f'{t + (n * byte_time + TURNAROUND) / r:.6f} < 0110f17e']
        t += 0.2
    path.write_text('\n'.join(lines) + '\n')


def run_dir(root, name, mcu=None, nozzle=None, writes=200, multi=False, links=None, repl=None, r=R):
    """A run at r (unpaced when None) with relay logs at the given byte times (none when None), and links.txt or a
    platform copy if given."""
    run = Path(root) / name
    run.mkdir()
    (run / 'command.txt').write_text(f'env -i {"" if r is None else f"FAKETIME=+0.0x{r} "}klippy.py\n')
    for link, byte_time in (('mcu', mcu), ('nozzle_mcu', nozzle)):
        if byte_time is not None:
            relay_log(run / f'{link}.log', byte_time, writes, multi, r or R)
    if links is not None:
        (run / 'links.txt').write_text(''.join(f'{m} {u} {v}\n' for m, u, v in links))
    if repl is not None:
        (run / 'gd32f303_cyccnt.repl').write_text('cpu:\n    cpuType: "cortex-m4f"\n\n' + repl)
    return run


FIXED_LINKS = [('mcu', 'usart2', 230769), ('nozzle_mcu', 'usart2', 230769), ('nozzle_mcu', 'usart3', 0)]
USARTS_60 = 'usart2:\n    frequency: 60000000\n\nusart3:\n    frequency: 60000000\n'
CASES = [  # (name, run a, run b (None: one run), exit status, a line printed)
    ('one run on the fixed link: its link', dict(mcu=FIXED, nozzle=FIXED), None, 0, ': 230769 Bd (measured)'),
    ('one run with a median between the windows: unknown', dict(mcu=BETWEEN, nozzle=BETWEEN), None, 2,
     'in no window'),
    ('both measured on the fixed link: one link',
     dict(mcu=FIXED, nozzle=FIXED), dict(mcu=FIXED, nozzle=FIXED), 0, ': 230769 Bd (measured)'),
    ('measured old against measured fixed: refused',
     dict(mcu=OLD, nozzle=OLD), dict(mcu=FIXED, nozzle=FIXED), 2, 'different links, 30769 against 230769 Bd'),
    ('a median between the windows: unknown',
     dict(mcu=BETWEEN, nozzle=BETWEEN), dict(mcu=FIXED, nozzle=FIXED), 2, 'in no window'),
    ('every other write two blocks, answered once the first is in: those left out, one link',
     dict(mcu=FIXED, nozzle=FIXED, writes=300, multi=True), dict(mcu=FIXED, nozzle=FIXED), 0, ': 230769 Bd (measured)'),
    ('too few isolated writes: unknown',
     dict(mcu=FIXED, nozzle=FIXED, writes=50), dict(mcu=FIXED, nozzle=FIXED), 2, '50 isolated writes, under 100'),
    ('mcu and nozzle_mcu disagreeing: unknown',
     dict(mcu=OLD, nozzle=FIXED), dict(mcu=OLD, nozzle=OLD), 2, 'mcu measures 30769, nozzle_mcu 230769'),
    ('links.txt with a median in no window: unknown',
     dict(mcu=BETWEEN, nozzle=BETWEEN, links=FIXED_LINKS), dict(mcu=FIXED, nozzle=FIXED), 2, 'in no window'),
    ('links.txt with mcu and nozzle_mcu apart: unknown',
     dict(mcu=FIXED, nozzle=OLD, links=FIXED_LINKS), dict(mcu=FIXED, nozzle=FIXED), 2,
     'mcu measures 230769, nozzle_mcu 30769'),
    ('links.txt against its own measurement: unknown',
     dict(mcu=OLD, nozzle=OLD, links=FIXED_LINKS), dict(mcu=FIXED, nozzle=FIXED), 2,
     'links.txt gives 230769, measured 30769'),
    ('a platform copy without usart lines against links.txt 230769: refused',
     dict(mcu=OLD, nozzle=OLD, repl=''), dict(mcu=FIXED, nozzle=FIXED, links=FIXED_LINKS), 2,
     'different links, 30769 against 230769 Bd'),
    ('two platform copies without usart lines: the old link',
     dict(mcu=OLD, nozzle=OLD, repl=''), dict(mcu=OLD, nozzle=OLD, repl=''), 0,
     ': 30769 Bd (gd32f303_cyccnt.repl, measured alike)'),
    ('a platform copy with the 60 MHz lines: the fixed link',
     dict(mcu=FIXED, nozzle=FIXED, repl=USARTS_60), dict(mcu=FIXED, nozzle=FIXED), 0,
     ': 230769 Bd (gd32f303_cyccnt.repl, measured alike)'),
    ('links.txt with no relay logs: the record stands',
     dict(links=FIXED_LINKS), dict(mcu=FIXED, nozzle=FIXED), 0, ': 230769 Bd (links.txt; not measured: no mcu.log)'),
    ('neither a record nor relay logs: unknown',
     dict(), dict(mcu=FIXED, nozzle=FIXED), 2, 'no record, and not measured: no mcu.log'),
    ('two unpaced runs with links.txt: the record stands, its wall times unread, one r',
     dict(mcu=FIXED, nozzle=FIXED, links=FIXED_LINKS, r=None), dict(links=FIXED_LINKS, r=None), 0,
     ': 230769 Bd (links.txt; not measured: unpaced: no FAKETIME rate)'),
    ('an unpaced run without a record: unknown',
     dict(mcu=FIXED, nozzle=FIXED, r=None), dict(mcu=FIXED, nozzle=FIXED), 2,
     'no record, and not measured: unpaced: no FAKETIME rate'),
    ('one link at different r: refused',
     dict(mcu=FIXED, nozzle=FIXED), dict(mcu=FIXED, nozzle=FIXED, r=0.065), 2, 'different r, 0.08 against 0.065'),
    ('one link, a paced run against an unpaced one: refused',
     dict(mcu=FIXED, nozzle=FIXED), dict(links=FIXED_LINKS, r=None), 2, 'different r, 0.08 against unpaced'),
    ('links.txt empty (teardown cut), a platform copy and a measurement alike: the platform copy',
     dict(mcu=FIXED, nozzle=FIXED, links=[], repl=USARTS_60), None, 0,
     ': 230769 Bd (links.txt empty, teardown cut; gd32f303_cyccnt.repl, measured alike)'),
    ('links.txt empty, a platform copy and a measurement apart: unknown',
     dict(mcu=FIXED, nozzle=FIXED, links=[], repl=''), None, 2,
     'links.txt empty, teardown cut; gd32f303_cyccnt.repl gives 30769, measured 230769'),
]

failed = 0
with tempfile.TemporaryDirectory() as root:
    for i, (name, a, b, status, line) in enumerate(CASES):
        runs = [str(run_dir(root, f'{i}{side}', **spec)) for side, spec in (('a', a), ('b', b)) if spec is not None]
        out = subprocess.run([sys.executable, '-I', str(LINK), *runs], capture_output=True, text=True)
        shown = next((l for l in out.stdout.splitlines() if line in l), out.stdout.strip())
        ok = out.returncode == status and line in out.stdout
        failed += not ok
        print(f'{"ok  " if ok else "FAIL"} {name}: exit {out.returncode} (want {status}), {shown!r}')
    fixed, fixed_065 = run_dir(root, 'fixed', links=FIXED_LINKS), run_dir(root, 'fixed_065', links=FIXED_LINKS, r=0.065)
    old, untold = run_dir(root, 'old', repl=''), run_dir(root, 'untold')
    HELPERS = [  # (name, the call, its value or 'Unknown: ' and its message)
        ('pair: one link at one r, its link and r', lambda: link.pair(fixed, fixed), (230769, R)),
        ('pair: different r', lambda: link.pair(fixed, fixed_065), 'Unknown: different r, 0.08 against 0.065'),
        ('pair: different links', lambda: link.pair(old, fixed), 'Unknown: different links, 30769 against 230769 Bd'),
        ('pair: a link that cannot be told, its run named', lambda: link.pair(fixed, untold),
         f'Unknown: {untold}: link unknown: no record, and not measured: no mcu.log'),
        ('at: a paced key', lambda: link.at((230769, 0.065)), 'the 230769 Bd link at r 0.065'),
        ('at: an unpaced key', lambda: link.at((230769, None)), 'the 230769 Bd link unpaced'),
        ('held: the keys in order', lambda: link.held({(230769, 0.08): 1, (30769, 0.08): 2}),
         '30769 Bd at r 0.08, 230769 Bd at r 0.08'),
        ('held: no keys', lambda: link.held({}), 'none'),
    ]
    for name, call, want in HELPERS:
        try:
            got = call()
        except link.Unknown as e:
            got = f'Unknown: {e}'
        failed += got != want
        print(f'{"ok  " if got == want else "FAIL"} {name}: {got!r}' + ('' if got == want else f', want {want!r}'))
sys.exit(failed > 0)
