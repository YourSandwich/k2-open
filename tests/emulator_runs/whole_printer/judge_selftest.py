"""Self-test for judge.py: a made-up run held against its twin passes, and each break of it fails on the line named for it.

usage: python3 -I tests/emulator_runs/whole_printer/judge_selftest.py
"""
import shutil, subprocess, sys, tempfile
from pathlib import Path

JUDGE = Path(__file__).resolve().with_name('judge.py')
PAGE = bytes(range(256)) * (480 * 800 * 4 // 256)
RUN = {'checks.tsv': b'klippy ready\tPASS\tready\nweb-server stays up\tPASS\tthe same process\nscene to its end\tPASS\t90 s\n',
       'programs.tsv': b'web-server\tup\nwebrtc\tup\n', 'ports.txt': b'web-server tcp 80\n', 'capture.tool': b'usage\nexit 255\n',
       'home.raw': PAGE, 'stopped.raw': PAGE}
ONE_POINT = PAGE[:400] + b'\xff' + PAGE[401:]
BREAKS = [('a check that failed', 'checks.tsv', RUN['checks.tsv'].replace(b'klippy ready\tPASS', b'klippy ready\tFAIL'), 'klippy ready'),
          ('a run that was cut off', 'checks.tsv', RUN['checks.tsv'].rsplit(b'scene')[0], 'scene to its end'),
          ('one point of a page', 'home.raw', ONE_POINT, "page home like stock's"),
          ('a program that ended', 'programs.tsv', b'web-server\tended with 1\nwebrtc\tup\n', 'web-server as with stock'),
          ('a program that is missing', 'programs.tsv', b'webrtc\tup\n', 'web-server as with stock'),
          ('a crash of webrtc', 'programs.tsv', b'web-server\tup\nwebrtc\tended with -11\n', 'webrtc as with stock'),
          ('a port that is closed', 'ports.txt', b'', 'ports'),
          ('a tool that says something else', 'capture.tool', b'usage\nexit 127\n', 'capture without arguments'),
          ('a stand-in that stock does not call', 'stand_ins.txt', b'/usr/bin/mcu_reset.sh\n', 'stand-ins that were called')]
ALIKE = [('the page after a print', 'stopped.raw', ONE_POINT), ('webrtc without the cloud', 'programs.tsv', b'web-server\tup\nwebrtc\tended with 1\n')]


def judge(folder, stock, name=None, content=b''):
    out = folder / 'run'
    shutil.rmtree(out, ignore_errors=True)
    write(out, {**RUN, **({name: content} if name else {})})
    run = subprocess.run([sys.executable, '-I', JUDGE, out, stock], capture_output=True, text=True)
    return run.returncode, [line[6:].split(': ')[0] for line in run.stdout.splitlines() if line.startswith('FAIL')], run.stderr


def write(out, files):
    (out / 'run/scene').mkdir(parents=True)
    for name, content in files.items():
        (out / 'run/scene' / name).write_bytes(content)


def main():
    failed = 0
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        write(folder / 'stock', RUN)
        cases = [('the same run', None, b'', []), *((title, name, content, []) for title, name, content in ALIKE),
                 *((title, name, content, [line]) for title, name, content, line in BREAKS)]
        for title, name, content, lines in cases:
            got = judge(folder, folder / 'stock', name, content)
            good = got == (int(bool(lines)), lines, '')
            failed += not good
            print('ok  ' if good else 'FAIL', title, '' if good else got)
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
