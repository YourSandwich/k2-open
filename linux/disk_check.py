"""Runs inside the emulated machine of linux/test_disk.sh: are the services up, in their order, and do they answer; the same
again with k2-printer, the start script for an init without service files; then the way back to the other slot, the picture,
the buzzer and Wi-Fi. Prints ok or FAIL per claim."""
import ctypes, errno, fcntl, glob, json, math, mmap, operator, os, ossaudiodev, random, select, socket, struct, subprocess, sys, tempfile, time, traceback, urllib.error, urllib.request, zlib

from PIL import Image  # Moonraker's

PROGRAMS = ['host-mcu', 'klippy', 'moonraker', 'web']
BEGIN = b'\0\0\0\1'  # before each part of an H.264 film
failed = []


def claim(name, good, seen: object = ''):
    print('ok  ' if good else 'FAIL', name, '' if good else seen, flush=True)
    if not good:
        failed.append(name)
    return good


def until(ask, limit=180):
    """ask's first true answer within the limit, or its last one"""
    end = time.monotonic() + limit
    while not (answer := ask()) and time.monotonic() < end:
        time.sleep(2)
    return answer


def get(address):
    try:
        with urllib.request.urlopen(f'http://127.0.0.1:{address}', timeout=10) as reply:
            return reply.read().decode()
    except (urllib.error.URLError, OSError):
        return ''


def unit(name):
    lines = subprocess.run(['systemctl', 'show', '-p', 'ActiveState,ExecMainStartTimestampMonotonic', f'k2-{name}'],
                           check=True, capture_output=True, text=True).stdout.splitlines()
    return dict(line.split('=', 1) for line in lines)


def running():
    """the programs that run, by the interpreter's or server's own command line"""
    words = {'host-mcu': 'klipper_mcu', 'klippy': 'klippy.py', 'moonraker': 'moonraker.py', 'web': 'nginx: master'}
    lines = []
    for path in glob.glob('/proc/[0-9]*/cmdline'):
        try:
            with open(path) as file:
                lines.append(file.read().replace('\0', ' '))
        except OSError:
            pass  # it has just ended
    return [name for name, word in words.items() if any(word in line for line in lines)]


def answers(how):
    claim(f'{how}: every program runs', until(lambda: running() == PROGRAMS), running())
    claim(f'{how}: nginx serves Fluidd', until(lambda: '<title>fluidd</title>' in get('4408/')), get('4408/')[:200])
    info = until(lambda: json.loads(get('4408/server/info') or 'null'))
    claim(f'{how}: Moonraker answers behind it and has loaded every component', bool(info) and not info['result']['failed_components'], info)
    said = until(lambda: json.loads(get('4408/printer/info') or 'null'))
    claim(f'{how}: klippy talks to Moonraker', bool(said), said)


def next_start(**texts):
    """boot_normal after k2-next-start, with two files in place of the printer's settings"""
    settings = ''.join(f'{name}={text}\0' for name, text in {'boot_normal': 'run boot_safe', **texts}.items()).encode().ljust(0x20000 - 5, b'\0')
    with tempfile.TemporaryDirectory() as folder:
        with open(f'{folder}/config', 'w') as config:
            for flag in (1, 2):
                with open(f'{folder}/{flag}', 'wb') as copy:
                    copy.write(struct.pack('<IB', zlib.crc32(settings), flag) + settings)
                config.write(f'{folder}/{flag} 0x0000 0x20000\n')
        steps = f'mount --bind {folder}/config /etc/fw_env.config && {{ /usr/lib/k2/next-start; fw_printenv boot_normal; }}'
        return subprocess.run(['unshare', '--mount', 'sh', '-c', steps], check=False, capture_output=True, text=True).stdout.strip()


def output(*command):
    return subprocess.run(command, check=False, capture_output=True, text=True).stdout


def contents(path):
    with open(path) as file:
        return file.read().strip()


def tap(device):
    """what a touch panel sends until the finger is up, or for 5 s without a word"""
    events = set()
    while (1, 0x14a, 0) not in events and select.select([device], [], [], 5)[0]:
        events |= {event[2:] for event in struct.iter_unpack('@2L2Hi', device.read(4096))}
    return events


def upright():
    """the picture as it lies before the user"""
    with open('/dev/fb0', 'rb') as shown:
        return Image.frombytes('RGB', (480, 800), shown.read(), 'raw', 'BGRX').rotate(90, expand=True)


def write(path, text):
    with open(path, 'w') as file:
        file.write(text)


def console_draws(on):
    for path in glob.glob('/sys/class/vtconsole/vtcon*'):
        if 'frame buffer' in contents(f'{path}/name'):
            write(f'{path}/bind', str(int(on)))


def typed():
    """the lines of text on the screen"""
    with open('/dev/vcs1', 'rb') as screen:
        said = screen.read().decode('latin-1')
    return [said[at:at + 100].rstrip() for at in range(0, len(said), 100)]


def console():
    """the text of a start on the printer's screen: what the kernel and systemd say, and which way it stands"""
    until(lambda: any('k2plus login:' in line for line in typed()), 60)
    lines = typed()
    claim('console: 30 lines on the picture', len(lines) == 30 and upright().getbbox(), len(lines))
    claim('console: the services and then the login', any('Started' in line for line in lines) and any('k2plus login:' in line for line in lines), lines)
    write('/dev/tty1', '\33[2J\33[H\33[?25l' + '\u2588' * 30)
    claim('console: a line stands upright at the top left', until(lambda: upright().getbbox() == (0, 0, 240, 16), 10), upright().getbbox())
    for level, words, comes in ((3, 'an error', True), (6, 'a word', False)):
        write('/dev/kmsg', f'<{level}>k2: {words} of the kernel\n')
        time.sleep(2)
        claim(f'console: beside systemd {words} of the kernel {"comes" if comes else "does not come"} there', any(f'k2: {words}' in line for line in typed()) == comes, typed())


def start_log():
    """what a start says, on the user partition, and the four starts before"""
    folder = '/media/user/k2-system/log'

    def on_disk():  # what Creality's system would find now, not what Linux still means to write
        return output('debugfs', '-D', '-R', 'cat /k2-system/log/start.1.txt', '/dev/mmcblk0p14')

    claim('log: it begins with the kernel', until(lambda: 'Linux version' in on_disk(), 10), os.listdir(folder))
    write('/dev/kmsg', '<6>k2: a word of the kernel for the log\n')
    claim('log: a word is on the disk at once', until(lambda: 'for the log' in on_disk(), 10), on_disk()[-500:])
    for _ in range(5):
        subprocess.run(['systemctl', 'restart', 'k2-start-log'], check=True)
        time.sleep(1)
    kept = sorted(os.listdir(folder))
    claim('log: five starts are kept', kept == [f'start.{age}.txt' for age in range(1, 6)], kept)


def picture():
    """the frame buffer is the memory that the printer's boot loader draws into, in its form"""
    form = [contents(f'/sys/class/graphics/fb0/{name}') for name in ('virtual_size', 'bits_per_pixel', 'stride')]
    claim('picture: 480 x 800, 32 bits, 1920 bytes a line', form == ['480,800', '32', '1920'], form)
    console_draws(False)
    drawn = random.Random(1).randbytes(480 * 800 * 4)
    with open('/dev/fb0', 'r+b', buffering=0) as screen:
        screen.write(drawn)
    with open('/dev/mem', 'rb', buffering=0) as memory, mmap.mmap(memory.fileno(), len(drawn), prot=mmap.PROT_READ, offset=0x5c91f000) as shown:
        claim('picture: what is drawn stands where the panel reads', shown[:] == drawn)
    console_draws(True)
    with subprocess.Popen(['python3', '/run/emulated_touch.py'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as panel:
        with open(panel.stdout.readline().strip(), 'rb', buffering=0) as device:
            panel.stdin.write('123 456\n')
            panel.stdin.flush()
            events = tap(device)
    claim('touch: a tap arrives with its place', {(3, 0x35, 123), (3, 0x36, 456), (1, 0x14a, 1), (1, 0x14a, 0)} <= events, events)


def shaper():
    """calc_psd finds the vibration of a made-up test, handed over as Klipper does it"""
    samples = [value for i in range(8000) for value in (i / 3200, 1000 * math.sin(2 * math.pi * 41 * i / 3200), 0.1 * (i % 7), 0.1 * (i % 5))]
    with open('/dev/shm/psm_samples', 'wb') as file:
        file.write(struct.pack(f'<I{len(samples)}d', 4 + 8 * len(samples), *samples))
    ended = subprocess.run(['calc_psd'], check=False, capture_output=True, text=True)
    rates, strengths = (open(f'/dev/shm/psm_{name}', 'rb').read() if ended.returncode == 0 else b'' for name in ('freq', 'px'))
    peak = max(zip(struct.iter_unpack('<d', strengths), struct.iter_unpack('<d', rates), strict=True), default=((0,), (0,)))[1][0]
    claim('calc_psd: finds the 41 Hz of a made-up vibration test', abs(peak - 41) < 1, (peak, ended.stderr[-300:]))


def other_touch():
    """the driver for the touch chip of other printers, on a made-up chip that ends a touch by its count alone"""
    subprocess.run(['modprobe', '-a', 'edt-ft5x06', 'emulated_tlsc6x'], check=True)
    subprocess.run(['udevadm', 'settle'], check=True)
    names = {contents(path): path.split('/')[4] for path in glob.glob('/sys/class/input/event*/device/name')}
    place = next((names[name] for name in names if name.startswith('generic ft5x06')), None)
    if not claim('the other touch chip: its driver finds it', place, names):
        return
    with open(f'/dev/input/{place}', 'rb', buffering=0) as device:
        for report in (bytes([0, 0, 1, 0, 123, 1, 200, 15, 0]).ljust(18, b'\xff'), bytes(3).ljust(18, b'\xff')):
            with open('/sys/module/emulated_tlsc6x/parameters/report', 'w') as answer:
                answer.write(report.hex())
            time.sleep(0.5)
        events = tap(device)
    claim('the other touch chip: a tap arrives with its place and ends', {(3, 0x35, 123), (3, 0x36, 456), (1, 0x14a, 1), (1, 0x14a, 0)} <= events, events)


def buzzer():
    def level():
        return next((line.split()[-1] for line in contents('/sys/kernel/debug/gpio').splitlines() if '|buzzer' in line), 'no pin')

    before = level()
    with subprocess.Popen(['beep.sh', '3']) as beep:
        seen = set()
        while beep.poll() is None:
            seen.add(level())
        claim('buzzer: beep.sh ends well', beep.returncode == 0, beep.returncode)
    claim('buzzer: the pin goes up and down during a beep', {'hi', 'lo'} <= seen, seen)
    claim('buzzer: low before and after', 'hi' not in (before, level()), (before, level()))


def hardware_address():
    """the printer's network port has none of its own under this kernel; a router takes a new one for a new printer"""
    def new_port():
        subprocess.run(['ip', 'tuntap', 'add', 'name', 'k2test', 'mode', 'tap'], check=True)
        subprocess.run(['udevadm', 'settle'], check=True)
        address = contents('/sys/class/net/k2test/address')
        subprocess.run(['ip', 'tuntap', 'del', 'name', 'k2test', 'mode', 'tap'], check=True)
        return address

    seen = {new_port(), new_port()}
    claim('network: a port without an address gets the same one every time', len(seen) == 1, seen)
    claim('network: what that address is made from is kept on the disk', len(contents('/etc/machine-id')) == 32 and not os.path.ismount('/etc/machine-id'))


def wifi():
    """k2-wifi with two radios that Linux makes up: wlan1 is the access point, with a made-up name and password"""
    network = 'ssid="made-up network"\n psk="made-up password"\n key_mgmt=WPA-PSK\n'
    os.makedirs('/run/systemd/network', exist_ok=True)
    with open('/run/access_point.conf', 'w') as file:
        file.write(f'network={{\n mode=2\n frequency=2437\n {network}}}\n')
    with open('/run/systemd/network/access_point.network', 'w') as file:
        file.write('[Match]\nName=wlan1\n[Network]\nAddress=192.0.2.1/24\nDHCPServer=yes\n')
    with open('/mnt/UDISK/wifi.conf', 'w') as file:  # as the vendor's system writes it
        file.write(f'ctrl_interface=/etc/wifi/wpa_supplicant/sockets\ndisable_scan_offload=1\nupdate_config=1\nwowlan_triggers=any\n\nnetwork={{\n {network}}}\n')
    subprocess.run(['systemctl', 'restart', 'systemd-networkd'], check=True)
    subprocess.run(['modprobe', 'mac80211_hwsim', 'radios=2'], check=True)
    subprocess.run(['wpa_supplicant', '-B', '-i', 'wlan1', '-D', 'nl80211', '-c', '/run/access_point.conf'], check=True, stdout=subprocess.DEVNULL)
    state = until(lambda: 'wpa_state=COMPLETED' in output('wpa_cli', '-i', 'wlan0', 'status'))
    claim('Wi-Fi: joins the network of /mnt/UDISK/wifi.conf by itself', state, output('systemctl', 'status', 'k2-wifi'))
    claim('Wi-Fi: gets an address', until(lambda: '192.0.2.' in output('ip', '-4', '-o', 'address', 'show', 'wlan0'), 60), output('journalctl', '-n', '20', '-u', 'systemd-networkd'))
    claim('Wi-Fi: the rules of each country are there', 'regulatory.db' not in output('dmesg'), output('dmesg')[-500:])
    wanted = '/usr/lib/firmware/brcm/brcmfmac43456-sdio'
    if os.path.exists(f'{wanted}.bin'):
        claim("Wi-Fi: the chip's own program has the name that the driver asks for",
              'brcm/brcmfmac43456-sdio.bin' in output('modinfo', '-F', 'firmware', 'brcmfmac').split() and os.path.exists(f'{wanted}.txt'))
    else:
        print("     no Wi-Fi on a printer: this disk was built without the chip's own program")


def film(name, pictures):
    with open(f'/run/{name}.film', 'wb') as file:
        file.writelines(len(picture).to_bytes(4, 'little') + picture for picture in pictures)
    return subprocess.Popen(['python3', '/run/emulated_usb.py', name, f'/run/{name}.film'])


def passed_on(count):
    """the next pictures that cam_app hands out, by docs/cameras.md, "Read the live picture\""""
    with socket.socket(socket.AF_UNIX) as station:
        station.settimeout(20)
        station.connect('/tmp/delivery_socket100')
        for topic, words in ((0x10000, (900,)), (0x10001, (900, 10000))):
            station.sendall(struct.pack(f'<iI{len(words)}i', 4 * len(words), topic, *words))
        with station.makefile('rb') as stream:
            for _ in range(count):
                yield stream.read(struct.unpack('<iI', stream.read(8))[0])


def whole_picture(noise):
    """an H.264 picture of 1920 x 1080, its headers and itself: grey, and 160 blocks of noise at its end make it as long as a real one"""
    def number(value):  # Exp-Golomb, as the standard writes numbers
        digits = f'{value + 1:b}'
        return '0' * (len(digits) - 1) + digits

    def packed(bits):
        return int(bits + '0' * (-len(bits) % 8), 2).to_bytes((len(bits) + 7) // 8, 'big')

    size = '1' + '1' + number(2) + number(1) + '0' + number(119) + number(67) + '111' + '111' + number(4) + '0' + '1'
    headers = BEGIN + b'\x67\x42\0\x28' + packed(size) + BEGIN + b'\x68' + packed('11' + '00' + '111' + '000' + '111' + '000' + '1')
    grey = number(3) + '111'
    start = number(0) + number(7) + number(0) + '0000' + number(0) + '00' + number(0) + grey * (120 * 68 - 160) + number(25)
    return headers, BEGIN + b'\x65' + packed(start) + b'\x0d\0'.join(noise(384) for _ in range(160)) + b'\x80'


def cameras():
    """both camera programs, each started by the name that udev gives to a camera on the printer's ports, with a made-up camera"""
    if not os.path.exists('/usr/bin/cam_app'):
        print('     no camera programs: this disk was built without --services')
        return
    os.makedirs('/run/udev/rules.d', exist_ok=True)
    with open('/run/udev/rules.d/65-emulated.rules', 'w') as rules:
        for port, place in ((1, 'platform-4101000.usb-usb-0:1:1.0'), (2, 'platform-4200000.usb-usb-0:1.1:1.0')):
            rules.write(f'SUBSYSTEM=="video4linux", ENV{{ID_PATH}}=="*vhci_hcd.0-usb-0:{port}:1.0", ENV{{ID_PATH}}="{place}"\n')
    subprocess.run(['udevadm', 'control', '--reload'], check=True)
    dice = random.Random(2)

    def noise(size):  # without a zero, so nothing in it looks like a beginning
        return bytes(dice.choices(range(1, 256), k=size))

    headers, first = whole_picture(noise)
    pictures = [headers + first, *(BEGIN + b'\x41' + noise(dice.randrange(2000, 30000)) for _ in range(14))]
    with film('chamber', pictures) as chamber:
        up = until(lambda: os.path.exists('/tmp/delivery_socket100') and output('systemctl', 'is-active', 'k2-chamber-camera').strip() == 'active', 60)
        claim('chamber camera: its program starts when it is plugged in', up, output('systemctl', 'status', 'k2-chamber-camera'))
        seen = [pictures.index(picture) if picture in pictures else -1 for picture in passed_on(45)] if up else []
        claim('chamber camera: every picture that is passed on is whole', bool(seen) and -1 not in seen, seen)
        steps = [(new - old) % 15 for old, new in zip(seen, seen[1:], strict=False)]
        print(f'     {len(seen)} pictures, {sum(steps) - len(steps)} left out between them')
        subprocess.run(['capture', '0'], check=False, timeout=30)
        stored = open('/mnt/UDISK/timelapse/main_output.h264', 'rb').read()
        claim('chamber camera: capture 0 stores the picture for the time lapse', stored.endswith(first), len(stored))
        made = subprocess.run(['ffmpeg', '-framerate', '15', '-i', '/mnt/UDISK/timelapse/main_output.h264', '-vcodec', 'copy', '-y', '-f', 'mp4', '/run/film.mp4'],
                              check=False, capture_output=True, text=True)
        with open('/run/film.mp4', 'rb') as file:
            claim('chamber camera: ffmpeg makes a film of it, as master-server does', made.returncode == 0 and b'avc1' in file.read(), made.stderr[-300:])
        chamber.terminate()
    claim('chamber camera: its program ends when it is pulled out', until(lambda: output('systemctl', 'is-active', 'k2-chamber-camera').strip() in ('inactive', 'failed'), 30),
          output('systemctl', 'status', 'k2-chamber-camera'))
    Image.linear_gradient('L').resize((1600, 1200)).convert('RGB').save('/run/nozzle.jpg', quality=95)
    with open('/run/nozzle.jpg', 'rb') as file:
        picture = file.read()
    with film('nozzle', [picture]) as nozzle:
        request = '/dev/shm/sub_ai_image'
        if claim('nozzle camera: its program starts when it is plugged in', until(lambda: os.path.exists(request), 60), output('systemctl', 'status', 'k2-nozzle-camera')):
            with open(request, 'r+b', buffering=0) as byte:
                byte.write(b'\1')
                until(lambda: os.pread(byte.fileno(), 1, 0) != b'\1', 20)
            stored = [open(path, 'rb').read() for path in glob.glob('/mnt/UDISK/ai_image/flowdetect_img/*.jpg')]
            claim('nozzle camera: a picture is stored when somebody asks for it', stored == [picture], [len(one) for one in stored])
        nozzle.terminate()


def wifi_page():
    """wifi-server on the network that wifi() has joined, asked over the queue of master-server, which passes the screen's wishes on"""
    if not os.path.exists('/usr/bin/wifi-server'):
        return
    libc = ctypes.CDLL(None)
    orders, replies = (libc.msgget(key, 0o1666) for key in (0x0105410f, 0x010540e7))
    frame = ctypes.create_string_buffer(0x2010)

    def answered(order, word):
        libc.msgsnd(orders, struct.pack('<iIII', 1, 20, order, 0), 12, 0)
        time.sleep(3)
        said = b''
        while (length := libc.msgrcv(replies, frame, 0x200c, 0, 0o4000)) > 0:  # IPC_NOWAIT
            said += frame.raw[16:4 + length]
        return word in said

    subprocess.run(['systemctl', 'start', 'k2-wifi-server'], check=True)
    log = '/mnt/UDISK/creality/userdata/log/wifi-server.log'
    claim("the screen's Wi-Fi page: the networks around are found", until(lambda: answered(102, b'made-up network'), 60), output('tail', log))
    claim("the screen's Wi-Fi page: it knows its address", until(lambda: answered(108, b'192.0.2.'), 60), output('tail', log))
    subprocess.run(['systemctl', 'stop', 'k2-wifi-server'], check=True)


def rested(before=b''):
    """the picture when it has not changed for 6 s and is not the one before, or nothing"""
    with open('/dev/fb0', 'rb', buffering=0) as screen:
        now = screen.read()
        for _ in range(3):
            time.sleep(2)
            screen.seek(0)
            if screen.read() != now:
                return b''
    if before:  # a button that is drawn as pressed changes some hundred points, another page at least 79,000
        return now if sum(map(operator.ne, memoryview(now).cast('I'), memoryview(before).cast('I'))) > 40000 else b''
    return now if len(set(struct.iter_unpack('<I', now))) > 16 else b''


def screen():
    """Creality's screen program with its servers on the picture and the touch panel of this machine: the first start of a new
    printer, which asks for the language"""
    if not os.path.exists('/usr/bin/display-server'):
        print('     no screen program: this disk was built without --services')
        return
    console_draws(True)  # the screen program has to take the picture from it
    with open('/dev/fb0', 'wb', buffering=0) as blank:  # what picture() drew would pass for a page
        blank.write(bytes(480 * 800 * 4))
    with subprocess.Popen(['python3', '/run/emulated_touch.py'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as panel:
        panel.stdout.readline()
        subprocess.run(['systemctl', 'start', 'k2-master-server', 'k2-wifi-server', 'k2-display-server'], check=True)
        language = until(rested, 300)
        claim('screen: the first page is there', bool(language), output('systemctl', 'status', 'k2-display-server'))
        for path in ('/dev/kmsg', '/dev/tty1'):
            write(path, '<0>k2: this must not come onto the page\n')
        claim('screen: the text of the consoles stays off the page', rested() == language)
        panel.stdin.write('49 400\n')  # Next, at the page's lower edge
        panel.stdin.flush()
        following = until(lambda: rested(language), 60)
        claim('screen: a touch opens the next page', bool(following), output('systemctl', 'status', 'k2-display-server'))
        used = output('sh', '-c', 'grep VmRSS /proc/$(systemctl show -P MainPID k2-display-server)/status').split()[1:]
        print(f'     memory of the screen program: {" ".join(used)}')
    pages = [Image.frombytes('RGB', (480, 800), seen, 'raw', 'BGRX').rotate(90, expand=True) for seen in (language, following) if seen]
    if pages:  # as they lie before the user, one below the other
        both = Image.new('RGB', (800, 480 * len(pages)))
        for number, page in enumerate(pages):
            both.paste(page, (0, 480 * number))
        both.save('/run/screen.png')
    subprocess.run(['systemctl', 'stop', 'k2-display-server', 'k2-wifi-server', 'k2-master-server'], check=True)


def sticks():
    """a USB stick for sound, which QEMU makes, and one for Bluetooth, which emulated_usb.py makes; both are found by udev"""
    subprocess.run(['modprobe', 'snd-pcm-oss'], check=True)
    if claim('USB stick for sound: its driver finds it', until(lambda: os.path.exists('/dev/dsp'), 60), output('lsmod')):
        noise = random.Random(3).randbytes(4 * 48000)  # linux/test_disk.sh looks for it in what the stick got
        with ossaudiodev.open('/dev/dsp', 'w') as sound:
            sound.setparameters(ossaudiodev.AFMT_S16_LE, 2, 48000, True)
            sound.writeall(noise)
            sound.sync()
    with subprocess.Popen(['python3', '/run/emulated_usb.py', 'bluetooth']) as stick, socket.socket(31, socket.SOCK_RAW, 1) as control:
        until(lambda: os.path.exists('/sys/class/bluetooth/hci0'), 60)
        try:
            fcntl.ioctl(control, 0x400448c9, 0)  # HCIDEVUP
            state = 'up'
        except OSError as reason:
            state = 'up' if reason.errno == errno.EALREADY else str(reason)
        claim('USB stick for Bluetooth: its driver starts it', state == 'up', state)
        stick.terminate()


with open('/proc/cmdline') as line:
    if 'root=/dev/vda' not in line.read().split():
        sys.exit('disk_check.py stops the printer services of the machine it runs in: start it with linux/test_disk.sh')
print(f'     Linux {os.uname().release} {os.uname().machine}')
slot = os.statvfs('/')
free = slot.f_bavail * slot.f_frsize >> 20
claim(f'the slot keeps 30 MiB free for changes: {free}', free >= 30)
mounted = output('findmnt', '-n', '-o', 'SOURCE', '/mnt/UDISK').strip()
claim("/etc/fstab: /mnt/UDISK is the guest's folder on the user partition", mounted == '/dev/mmcblk0p14[/k2-system/mnt/UDISK]', mounted)
until(lambda: all(unit(name)['ActiveState'] == 'active' for name in PROGRAMS))
units = {name: unit(name) for name in PROGRAMS}
claim('systemd: every service is active', all(u['ActiveState'] == 'active' for u in units.values()), units)
starts = [int(units[name]['ExecMainStartTimestampMonotonic']) for name in PROGRAMS]
claim('systemd: started in their order', starts == sorted(starts), starts)
broken = [line.split()[0] for line in output('systemctl', 'list-units', '--state=failed', '--plain', '--no-legend').splitlines()]
claim("systemd: nothing failed but the power of the boards, which this machine does not have", broken == ['k2-boards.service'], broken)
answers('systemd')
claim('systemd: klippy ends its start with key343, no main board', until(lambda: '"key343"' in get('4408/printer/info').replace('\\', '')), get('4408/printer/info'))
console()  # before k2-printer starts the screen program, which takes the picture
subprocess.run(['systemctl', 'stop', *(f'k2-{name}' for name in PROGRAMS)], check=True)
claim('systemd: stop ends them all', until(lambda: not running(), 60), running())
subprocess.run(['k2-printer', 'start'], check=True)
answers('k2-printer')
subprocess.run(['k2-printer', 'stop'], check=True)
claim('k2-printer: stop ends them all', not running(), running())
SAFE = 'sunxi_flash read 43000000 bootA;bootm 43000000'
START = 'sunxi_flash read 43000000 bootB;bootm 43000000'
ONCE = f'setenv boot_normal run boot_safe;saveenv;{START}'
for name, texts, left in (
        ('asks for one more start', {'boot_safe': SAFE, 'boot_once': ONCE}, ONCE),
        ('refuses a start without the way back', {'boot_safe': SAFE, 'boot_once': START}, 'run boot_safe'),
        ('refuses when no system is named to go back to', {'boot_once': ONCE}, 'run boot_safe'),
        ('refuses when that one is itself', {'boot_safe': START, 'boot_once': ONCE}, 'run boot_safe'),
        ('refuses when that one is misspelt', {'boot_safe': SAFE.replace('bootA', 'bootC'), 'boot_once': ONCE}, 'run boot_safe')):
    seen = next_start(**texts)
    claim(f'k2-next-start: {name}', seen == f'boot_normal={left}', seen)
timer = subprocess.run(['systemctl', 'is-enabled', 'k2-next-start.timer'], check=False, capture_output=True, text=True).stdout.strip()
claim('k2-next-start: off until its owner switches it on', timer == 'disabled', timer)
for check in (start_log, shaper, picture, other_touch, buzzer, hardware_address, wifi, wifi_page, screen, cameras, sticks):
    try:
        check()
    except Exception:  # one that breaks off is a failed claim, and the others still have their say
        claim(f'{check.__name__}: runs to its end', False, traceback.format_exc())
watched = output('systemctl', 'show', '-p', 'RuntimeWatchdogUSec').strip()
claim("systemd asks for the chip's watchdog", watched == 'RuntimeWatchdogUSec=16s', watched)
sys.exit(bool(failed))
