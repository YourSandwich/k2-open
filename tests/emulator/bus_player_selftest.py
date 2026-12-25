"""Self-test for bus_player.py: it plays a made-up bus log, and each question is asked over its port. Then each mutant, a copy with one
rule taken out, must fail the check named for the rule.

usage: python3 -I tests/emulator/bus_player_selftest.py     (--tool FILE: the checks alone, on that copy)
"""
import os, select, subprocess, sys, tempfile, tty
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOOL = Path(sys.argv[2]) if sys.argv[1:2] == ['--tool'] else HERE / 'bus_player.py'
PATIENCE = 5  # s: ends a hang only
LOG = '''termios [0, 0, 6323]
1.0 klippy f78104000e0280
1.1 mot81 f781
1.2 mot81 04000e8100
2.0 klippy f7010300a2da
2.1 cfs1 f7010300aaaa
3.0 klippy f7010300a2da
3.1 cfs1 f7010300bbbb
4.0 klippy f78204000e0280
5.0 klippy f78304000e0280
5.1 mot82 f78204000e8209
6.0 nozzle_transparent f78404
6.1 nozzle_transparent 000e0280
6.2 mote f78404000e841b
'''
CASES = [('an answer that came in two pieces', 'f78104000e0280', 'f78104000e8100'),
         ('the last answer of two', 'f7010300a2da', 'f7010300bbbb'),
         ('no answer then, none now', 'f78204000e0280', ''),
         ("another board's late frame is no answer", 'f78304000e0280', ''),
         ('a question that came in two pieces', 'f78404000e0280', 'f78404000e841b'),
         ('a question that never came', 'f78504000e0280', ''),
         ('two questions in one read', 'f78104000e0280f7010300a2da', 'f78104000e8100f7010300bbbb')]
MUTANTS = [("another board's late frame is no answer", 'asked and asked[1] == frame[1]', 'asked'),
           ('an answer that came in two pieces', "rest.get(sender, b'') + bytes", 'bytes'),
           ('the last answer of two', 'known[asked] = frame', 'known.setdefault(asked, frame)'),
           ('two questions in one read', 'found, data = [*found, data[:data[2] + 3]], data[data[2] + 3:]', "found, data = [*found, data[:data[2] + 3]], b''")]


def ask(port, question, length):
    os.write(port, bytes.fromhex(question))
    got = b''
    while len(got) < length and select.select([port], [], [], PATIENCE)[0]:
        got += os.read(port, 256)
    return got.hex()


def checks(folder):
    (folder / 'log').write_text(LOG)
    player = subprocess.Popen([sys.executable, '-I', TOOL, folder / 'port', folder / 'log'], stdout=subprocess.PIPE, text=True)
    failed = 0
    try:
        player.stdout.readline()
        port = os.open(folder / 'port', os.O_RDWR | os.O_NOCTTY)
        tty.setraw(port)
        for name, question, answer in CASES:
            # behind a question without an answer comes one with a known answer, so that nothing has to be waited for
            mark = '' if answer else 'f78104000e8100'
            got = ask(port, question + ('f78104000e0280' if mark else ''), len(answer + mark) // 2)
            failed += got != answer + mark
            print('ok  ' if got == answer + mark else 'FAIL', name, '' if got == answer + mark else f'{got} for {answer + mark}')
    finally:
        player.kill()
        player.wait()
    return failed


def main():
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        (folder / 'a').mkdir()
        failed = checks(folder / 'a')
        for number, (name, old, new) in enumerate(MUTANTS if TOOL.parent == HERE else []):
            text = TOOL.read_text()
            if text.count(old) != 1:
                sys.exit(f'mutant {name}: {text.count(old)} places')
            copy = folder / f'mutant{number}.py'
            copy.write_text(text.replace(old, new))
            run = subprocess.run([sys.executable, '-I', __file__, '--tool', copy], capture_output=True, text=True)
            found = any(line.startswith(f'FAIL {name}') for line in run.stdout.splitlines())
            failed += not found
            print('ok  ' if found else 'FAIL', 'mutant:', name)
    return failed > 0


if __name__ == '__main__':
    sys.exit(main())
