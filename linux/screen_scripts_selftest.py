"""brightness.sh and screen.sh on a made-up light, held against Creality's brightness.sh when your unpacked firmware is there (K2_ROOTFS).

    python3 -I linux/screen_scripts_selftest.py     exit 0: every value sets and reads what Creality's script does
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

SERVICES = Path(__file__).resolve().parent / 'services'
STOCK = Path(os.environ.get('K2_ROOTFS') or Path.home() / 'k2-firmware/1.1.8.0/rootfs') / 'usr/bin/brightness.sh'
MOST = 255


def run(script, folder, *argument):
    """A script with the kernel's folder replaced by a made-up one: exit status and output."""
    text = script.read_text().replace('/sys/class/backlight', str(folder / 'backlight')).replace('/sys/kernel/debug/dispdbg/', f'{folder}/dispdbg')
    done = subprocess.run(['sh', '-c', text, 'script', *argument], capture_output=True, text=True, check=False)
    return done.returncode, done.stdout.strip()


def main():
    wrong = []

    def expect(what, seen, wanted):
        if seen != wanted:
            wrong.append(f'{what}: {seen}, wanted {wanted}')

    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        ours, stock = folder / 'backlight/backlight', folder / 'dispdbg'
        ours.mkdir(parents=True)
        stock.mkdir()
        (ours / 'max_brightness').write_text(f'{MOST}\n')
        (ours / 'brightness').write_text('0\n')
        (ours / 'bl_power').write_text('0\n')
        compare = STOCK.is_file()
        for percent in range(101):
            expect(f'brightness.sh {percent}', run(SERVICES / 'brightness.sh', folder, str(percent)), (0, ''))
            seen = (ours / 'brightness').read_text().strip()
            if compare:
                run(STOCK, folder, str(percent))
                expect(f'the light at {percent} %', seen, (stock / 'param').read_text().strip())
        expect('the light at 100 %', seen, str(MOST))
        for light in range(MOST + 1):
            (ours / 'brightness').write_text(f'{light}\n')
            (stock / 'info').write_text(f'{light}\n')
            seen = run(SERVICES / 'brightness.sh', folder)
            if compare:
                expect(f'percent of the light {light}', seen, run(STOCK, folder))
        for bad in ('101', '-1', 'x', ''):
            expect(f'brightness.sh {bad!r}', run(SERVICES / 'brightness.sh', folder, bad)[0], 1)
        expect('a refused value', (ours / 'brightness').read_text().strip(), str(MOST))
        for state, power in (('off', '4'), ('on', '0')):
            expect(f'screen.sh {state}', run(SERVICES / 'screen.sh', folder, state), (0, ''))
            expect(f'the light after {state}', (ours / 'bl_power').read_text().strip(), power)
        expect('screen.sh x', run(SERVICES / 'screen.sh', folder, 'x')[0], 1)
    print('\n'.join(wrong) or 'brightness.sh and screen.sh: every value is right' + (', the same as Creality sets and reads' if compare else ''))
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
