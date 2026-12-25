"""The scene of boot-play: no display, so it stops before the first picture; the sound's player is a stand-in."""
import re
import signal
from pathlib import Path

from stage import Program, note, stand_in, until

PROGRAM, RES = '/sbin/boot-play', Path('/usr/res/boot-play')
CLOCK = re.compile(r'\[\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\]')


def report(title, status, text):
    note(f'== {title}: ended with {status}, printed:\n{CLOCK.sub("[time]", text)}')


def run(title, *words):
    report(title, *Program(PROGRAM, *words).end())


stand_in('/sbin/music-play')
run('no word')
run('another word', 'reboot')
run('shutdown', 'shutdown')
run('boot, no display', 'boot')
(RES / 'desc.txt').rename(RES / 'desc.old')
run('boot, no list of pictures', 'boot')
for name in ('mask.png', 'shine.png'):
    (RES / name).write_bytes(b'\x89PNG')
run('boot, the two pictures of the other animation', 'boot')
(RES / 'boot.mp3').unlink()
run('boot, no sound', 'boot')
(RES / 'boot.mp3').write_text('')
stand_in('/sbin/music-play', then='exec sleep 600')
program = Program(PROGRAM, 'boot')
until(lambda: Path('/out/raw.commands').read_text().count('boot.mp3') == 4, 'sound')
until(lambda: b'fb_init failed' in program.text, 'end of the animation')
program.process.send_signal(signal.SIGTERM)
report('stopped while the sound plays', *program.end())
