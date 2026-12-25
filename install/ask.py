"""Runs on the printer, in Klipper's own Python; install.sh sends it over ssh and reads the exit code.
usage: ask.py idle    0 idle, 1 a print is on, 2 heating or moving, 3 no answer
       ask.py ready   0 Klipper is ready
       ask.py pages   0 every page answers
       ask.py errors  0 nothing in Klipper's log since its last start"""
import json
import re
import socket
import sys
import urllib.request

LOG = '/mnt/UDISK/printer_data/logs/klippy.log'
TAIL = 4 << 20
ERROR = re.compile(r'Traceback|MCU .* shutdown|"code": ?"key[0-9]+"')
PAGES = ((4408, '', 'Fluidd'), (80, 'info', "web-server's page"), (7125, 'printer/info', 'Moonraker'))


def fetch(port, path):
    with urllib.request.urlopen('http://127.0.0.1:%d/%s' % (port, path), timeout=8) as answer:
        return answer.read()


def idle():
    try:
        query = 'printer/objects/query?print_stats=state&idle_timeout=state&extruder=target&heater_bed=target'
        state = json.loads(fetch(7125, query).decode())['result']['status']
        printing, busy = state['print_stats']['state'], state['idle_timeout']['state']
        targets = state['extruder']['target'], state['heater_bed']['target']
    except (OSError, ValueError, KeyError, TypeError) as error:
        print('Klipper does not answer (%s)' % type(error).__name__)
        return 3
    print('Klipper: %s, %s, targets %s and %s' % (printing, busy, *targets))
    if printing in ('printing', 'paused'):
        return 1
    return 0 if printing in ('standby', 'complete', 'cancelled') and busy != 'Printing' and targets == (0, 0) else 2


def ready():
    try:
        state = json.loads(fetch(7125, 'printer/info').decode())['result']['state']
    except (OSError, ValueError, KeyError, TypeError) as error:
        state = 'no answer (%s)' % type(error).__name__
    print('Klipper: %s' % state)
    return 0 if state == 'ready' else 1


def pages():
    missing = 0
    for port, path, name in PAGES:
        try:
            print('%s on port %d: %d bytes' % (name, port, len(fetch(port, path))))
        except (OSError, ValueError) as error:
            missing = 1
            print('%s on port %d: NO ANSWER (%s)' % (name, port, error))
    try:
        socket.create_connection(('127.0.0.1', 9999), 8).close()
        print('web-server on port 9999: open')
    except OSError as error:
        missing = 1
        print('web-server on port 9999: CLOSED (%s)' % error)
    return missing


def errors():
    try:
        with open(LOG, 'rb') as log:
            log.seek(max(0, log.seek(0, 2) - TAIL))
            lines = log.read(TAIL).decode(errors='replace').splitlines()
    except OSError as error:
        print("Klipper's log cannot be read: %s" % error)
        return 1
    starts = [number for number, line in enumerate(lines) if 'Start printer at' in line]
    if not starts:
        print("no start in the last %d MB of Klipper's log" % (TAIL >> 20))
        return 1
    found = [line[:200] for line in lines[starts[-1]:] if ERROR.search(line)]
    print('\n'.join(found[:20]))
    return 1 if found else 0


if len(sys.argv) != 2 or sys.argv[1] not in ('idle', 'ready', 'pages', 'errors'):
    sys.exit(__doc__)
sys.exit(globals()[sys.argv[1]]())
