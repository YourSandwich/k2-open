"""Checks stock_files.py on a small root filesystem: what passes, and that each planted vendor file is found."""
import hashlib, io, pathlib, subprocess, sys, tarfile, tempfile

HERE = pathlib.Path(__file__).parent
STOCK = {'usr/bin/server': b'vendor program', 'lib/open.so': b'debian library', 'etc/conf': b'debian setting', 'klippy/mcu.py': b'open file',
         'config/printer.cfg': b'open setting'}
md5 = lambda data: hashlib.md5(data).hexdigest()
SYSTEM = {
    'usr/lib/open.so': STOCK['lib/open.so'], 'etc/conf': STOCK['etc/conf'], 'usr/share/klipper/klippy/mcu.py': STOCK['klippy/mcu.py'],
    'usr/share/k2-config/printer.cfg': STOCK['config/printer.cfg'],
    'usr/bin/own': b'built here', 'var/lib/dpkg/info/x.md5sums': f"{md5(STOCK['lib/open.so'])}  lib/open.so\n".encode(),
    'var/lib/dpkg/status': f"Package: x\nConffiles:\n /etc/conf {md5(STOCK['etc/conf'])}\n".encode()}
VENDOR = STOCK['usr/bin/server']
CASES = [  # name, files planted over SYSTEM, the paths that must be reported
    ('a clean system', {}, []),
    ('a vendor program', {'usr/bin/tool': VENDOR}, ['usr/bin/tool']),
    ('a compiled vendor file in klippy', {'usr/share/klipper/klippy/extras/box.so': VENDOR}, ['usr/share/klipper/klippy/extras/box.so']),
    ('a vendor file under a package\'s name', {'usr/lib/open.so': VENDOR}, ['usr/lib/open.so']),
]


def run(files):
    with tempfile.TemporaryDirectory() as folder:
        for name, data in STOCK.items():
            path = pathlib.Path(folder, name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        stream = io.BytesIO()
        with tarfile.open(fileobj=stream, mode='w') as tar:
            for name, data in files.items():
                member = tarfile.TarInfo(name)
                member.size = len(data)
                tar.addfile(member, io.BytesIO(data))
        done = subprocess.run([sys.executable, HERE / 'stock_files.py', folder, HERE / 'open_files.txt'], input=stream.getvalue(),
                              check=False, capture_output=True)
        return [line.split()[2] for line in done.stdout.decode().splitlines() if line.startswith('vendor file: ')], done.returncode


failed = 0
for name, planted, reported in CASES:
    good = run({**SYSTEM, **planted}) == (reported, int(bool(reported)))
    failed += not good
    print('ok  ' if good else 'FAIL', name)
sys.exit(failed != 0)
