#!/usr/bin/env python3
"""Runs probe.c with wifimg.c against a made-up wpa_supplicant that answers as the real one does, and as a broken one might.
usage: linux/wifimg/selftest.py PROBE      PROBE: probe.c and wifimg.c compiled together, best with -fsanitize=address,undefined"""
import os
import random
import socket
import subprocess
import sys
import tempfile
import threading
from concurrent.futures import ThreadPoolExecutor

AT = '02:00:00:00:00'  # the made-up stations
SCAN = ('bssid / frequency / signal level / flags / ssid\n'
        f'{AT}:11\t2437\t-41\t[WPA2-PSK-CCMP][ESS]\tHome\n'
        f'{AT}:12\t5180\t-67\t[WPA2-SAE-CCMP][ESS]\t  two spaces\\tand \\"more\\"\\\\\n'
        f'{AT}:13\t2412\t-80\t[ESS]\tCaf\\xc3\\xa9\n'
        f'{AT}:14\t2412\t-81\t[WPS][ESS]\t\n'
        f'{AT}:15\t2412\t-82\t[WEP][ESS]\told\n'
        f'{AT}:16\t2412\t-83\t[ESS]\t{"y" * 200}\n')
SAVED = 'network id / ssid / bssid / flags\n0\tHome\tany\t\n1\tCaf\\xc3\\xa9\tany\t[CURRENT]\n2\tHome\tany\t[DISABLED]\n3\tx\tany\t[TEMP-DISABLED]\n'
STATUS = (f'bssid={AT}:13\nfreq=2412\nssid=Caf\\xc3\\xa9\nid=1\nmode=station\nkey_mgmt=WPA2-PSK\nwpa_state=COMPLETED\n'
          f'ip_address=192.0.2.9\naddress={AT}:99\n')


class Supplicant:
    """one unix socket, as wpa_supplicant's; `ends` is how a connection goes: in, wrong password or gone"""
    def __init__(self, folder, ends='in', dice=None):
        self.path, self.ends, self.dice, self.orders, self.listeners = f'{folder}/wlan0', ends, dice, [], set()
        self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
        self.socket.bind(self.path)
        threading.Thread(target=self.serve, daemon=True).start()

    def tell(self, event):
        for listener in self.listeners:
            self.socket.sendto(f'<3>{event}'.encode(), listener)

    def answer(self, order):
        if self.dice:
            return bytes(self.dice.choices(b'\t\n\\x=:0123abIDPSK[]\xff\x00 ', k=self.dice.randrange(300)))
        return {'PING': 'PONG\n', 'SCAN_RESULTS': SCAN, 'LIST_NETWORKS': SAVED, 'STATUS': STATUS, 'ADD_NETWORK': '4\n',
                'SIGNAL_POLL': 'RSSI=-55\nLINKSPEED=72\n'}.get(order, 'OK\n').encode()

    def serve(self):
        while True:
            data, sender = self.socket.recvfrom(4096)
            order = data.decode()
            if order == 'ATTACH':
                self.listeners.add(sender)
            if order not in ('PING', 'ATTACH', 'STATUS', 'SIGNAL_POLL'):
                self.orders.append(order)
            self.socket.sendto(b'OK\n' if order == 'ATTACH' else self.answer(order), sender)
            if order == 'SCAN':
                self.tell('CTRL-EVENT-SCAN-RESULTS ')
            if order.startswith('SELECT_NETWORK'):
                self.tell(f'CTRL-EVENT-DISCONNECTED bssid={AT}:13 reason=3')
                for event in {'in': [f'CTRL-EVENT-CONNECTED - Connection to {AT}:11 completed'],
                              'wrong': ['CTRL-EVENT-SSID-TEMP-DISABLED id=4 ssid="Home" auth_failures=1 duration=10 reason=WRONG_KEY'],
                              # when it turns up after the third miss, the answer has been given already
                              'gone': ['CTRL-EVENT-NETWORK-NOT-FOUND '] * 3 + ['CTRL-EVENT-CONNECTED - too late']}[self.ends]:
                    self.tell(event)


def run(probe, *order, **how):
    with tempfile.TemporaryDirectory() as folder:
        supplicant = Supplicant(folder, **how)
        done = subprocess.run([probe, *order], env={**os.environ, 'K2_WPA_SOCKET': supplicant.path}, check=False, capture_output=True, text=True,
                              errors='backslashreplace', timeout=60)
        return done.returncode, done.stdout.splitlines(), supplicant.orders, done.stderr


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    probe, wrong = os.path.realpath(sys.argv[1]), []

    def expect(what, seen, wanted):
        if seen != wanted:
            wrong.append(f'{what}:\n  wanted {wanted}\n  seen   {seen}')

    expect('scan', run(probe, 'scan')[1], [
        'scan [Home] security 3, 2437 MHz, 41 dBm, 02:11', 'scan [  two spaces\tand "more"\\] security 5, 5180 MHz, 67 dBm, 02:12',
        'scan [Café] security 0, 2412 MHz, 80 dBm, 02:13', 'scan [] security 0, 2412 MHz, 81 dBm, 02:14', 'scan [old] security 3, 2412 MHz, 82 dBm, 02:15',
        f'scan [{"y" * 32}] security 0, 2412 MHz, 83 dBm, 02:16', 'returns 0'])
    expect('list', run(probe, 'list')[1], ['4 saved', 'saved 0 [Home] ', 'saved 1 [Café] [CURRENT]', 'saved 2 [Home] [DISABLED]', 'returns 0'])
    expect('info', run(probe, 'info')[1], ['info [Café] security 3, 2412 MHz, -55 dBm, 02:13', 'state 4, network 1, address 192.0.2.9', 'returns 0'])
    set_up = ['ADD_NETWORK', 'SET_NETWORK 4 ssid 486f6d65', 'SET_NETWORK 4 scan_ssid 1', 'SET_NETWORK 4 key_mgmt WPA-PSK WPA-PSK-SHA256',
              'SET_NETWORK 4 psk "made "up" password"', 'SET_NETWORK 4 ieee80211w 1', 'SELECT_NETWORK 4']
    code, lines, orders, _ = run(probe, 'connect', 'Home', 'made "up" password')
    expect('connect', (code, lines), (0, ['event 0', 'event 14', 'event 19', 'returns 0']))
    expect('orders of connect', orders, [*set_up, 'ENABLE_NETWORK all', 'LIST_NETWORKS', 'REMOVE_NETWORK 0', 'REMOVE_NETWORK 2', 'SAVE_CONFIG'])
    for ends, event in (('wrong', ['event 5']), ('gone', ['event 4'] * 3)):
        code, lines, orders, _ = run(probe, 'connect', 'Home', 'made "up" password', ends=ends)
        expect(f'connect, {ends}', (code, [line for line in lines if line not in ('event 14', 'event 19')]), (1, ['event 0', *event, 'returns -1']))
        expect(f'orders of connect, {ends}: nothing saved', orders, [*set_up, 'REMOVE_NETWORK 4', 'ENABLE_NETWORK all'])
    expect('an open network', run(probe, 'connect', 'Home')[2][3:5], ['SET_NETWORK 4 key_mgmt NONE', 'SELECT_NETWORK 4'])
    expect('a WPA3 network', run(probe, 'connect', 'Home', '12345678', '5')[2][3:6:2], ['SET_NETWORK 4 key_mgmt SAE', 'SET_NETWORK 4 ieee80211w 2'])
    expect('a name that is too long', run(probe, 'connect', 'x' * 33, '12345678')[::2], (1, []))
    expect('again', run(probe, 'again', '1')[2], ['SELECT_NETWORK 1', 'ENABLE_NETWORK all'])
    expect('again, no number', run(probe, 'again', '1 all')[::2], (1, []))
    expect('remove', run(probe, 'remove', 'Home')[2], ['LIST_NETWORKS', 'REMOVE_NETWORK 0', 'REMOVE_NETWORK 2', 'SAVE_CONFIG'])
    expect('remove an unknown one', run(probe, 'remove', 'Hom')[::2], (1, ['LIST_NETWORKS']))
    jobs = [(order, seed) for seed in range(12) for order in ('list', 'info', 'scan')]
    with ThreadPoolExecutor(12) as pool:
        for (order, seed), (code, _, _, errors) in zip(jobs, pool.map(lambda job: run(probe, job[0], dice=random.Random(job[1])), jobs), strict=True):
            if code not in (0, 1) or errors:
                wrong.append(f'damaged answers, {order} {seed}: exit {code}\n{errors[:600]}')
    print('\n'.join(wrong) or f'17 cases and {len(jobs)} damaged answers, all as wanted')
    return int(bool(wrong))


if __name__ == '__main__':
    sys.exit(main())
