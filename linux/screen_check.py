"""Inside the emulated printer of linux/run.sh: does the screen draw, and does a touch open a page? Prints one line; exit 0 when both.

usage: screen_check.py PID      of display-server. /out/screen.raw is the first page as it stood before the touch
       screen_check.py          prints master-server's settings for it
"""
import json
import os
import sys

sys.path.insert(0, '/screen')
import pages

SETTINGS = 40, 336  # the gear on the page's left edge


class Program:
    """What pages.still asks a program for, for one that is not our child."""

    def __init__(self, pid):
        self.pid = pid
        self.returncode = 'its end'

    def poll(self):
        return None if os.path.exists(f'/proc/{self.pid}') else self.returncode


def main(pid):
    program = Program(pid)
    home = pages.still(program, 'home', b'')
    with open('/out/screen.raw', 'wb') as file:
        file.write(home)
    pages.touch(*SETTINGS)
    pages.still(program, 'settings', home)
    print('its screen shows the first page and opens another one at a touch')


if __name__ == '__main__':
    if len(sys.argv) == 2:
        main(sys.argv[1])
    else:
        json.dump(pages.SETTINGS, sys.stdout)
