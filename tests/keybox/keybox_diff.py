"""Differential test of the keybox C reference (programs/keybox/) against stock /usr/bin/keybox 1.1.7.0.

usage: python3 -I tests/keybox/keybox_diff.py ROOTFS OURS WORK   (ROOTFS: stock's; WORK must not exist)
Each case runs both binaries under qemu-arm-static, chrooted into a fresh root in their own user, mount, IPC and PID
namespaces, on a synthetic eMMC image (invented values only) and a /proc/cmdline file; stdout, stderr, exit code
and every /dev file's sha256 afterwards must be equal. Exit 0 all equal, 1 a difference, 2 a setup error.
"""
import hashlib
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

MAGIC = 0x17253948
WRITE_PROTECT = 0x8ad3820f
OBJECT_SIZE = 0xc68
IMAGE_SIZE = 0x642000
RUN_TIMEOUT_S = 30
ITEMS = ((b'model', b'K2TEST'), (b'board', b'SYNTH-BOARD'), (b'machine_sn', b'SN0000TEST'))
COMMANDS = ((), ('-h',), ('-x',), ('-r',), ('-r', 'model'), ('-r', 'nosuch'), ('-rfoo', 'model'), ('-w',),
            ('-w', 'model'), ('-w', 'nosuch', 'v'), ('-w', 'model', 'K2NEW'), ('-w', 'pcba_test', 'pass'),
            ('-w', 'board', 'B' * 200), ('-l',))
FEW = (('-l',), ('-r', 'model'), ('-w', 'model', 'K2NEW'), ('-w', 'pcba_test', 'pass'))
CMDLINES = ('boot_type=1', 'boot_type=0', 'boot_type=5', 'boot_type=3', 'boot_type=abc', 'root=/dev/mmcblk0p5',
            'root=/dev/nand0', 'root=/dev/ubi0_5', 'root=/dev/mtdblock4', 'root=/dev/mmcblk0p5_and_longer', '',
            'console=ttyS0 quiet', 'boot_type=2 root=/dev/nand0')
DEVICES = (('sst_storage', 'boot_type=2'), ('nand0', 'boot_type=0'), ('mtd2', 'boot_type=0'))
EXPECT = {
    'good -r model': b'[sst] model = K2TEST\n',
    'write_protect -w model K2NEW': b"Can't write a write_protect secure item\n",
    'map_full -w pcba_test pass': b'write secure storage block -1 name pcba_test overrage\n',
}
ISOLATED = '''root=$2
mount --bind "$1/lib" "$root/lib" && mount -o remount,bind,ro "$root/lib"
mount --bind "$3" "$root/qemu-arm-static"
shift 3
exec env -i chroot "$root" /qemu-arm-static /keybox "$@"'''


def copy0(item):
    """Image offset of an item's first copy (stock's (id + 0x300) * 0x2000); the second is 4 KiB on."""
    return (item + 0x300) * 0x2000


def sealed(body, magic=MAGIC, crc_delta=0):
    """body + magic + crc32 of both, as stock seals the map (body 0xff8 bytes)."""
    head = body + struct.pack('<I', magic)
    return head + struct.pack('<I', (zlib.crc32(head) + crc_delta) & 0xffffffff)


def map_block(entries, magic=MAGIC, crc_delta=0):
    """The map: NUL-terminated 'name:len' entries in 0xff8 bytes, then magic and crc32."""
    return sealed(b''.join(e + b'\0' for e in entries)[:0xff8].ljust(0xff8, b'\0'), magic, crc_delta)


def object_block(name, data, crc_delta=0):
    """One item as stock's wrap writes it (0xc68 bytes, crc32 last)."""
    body = struct.pack('<II64sIII12sI', MAGIC, 0, name, 0, 1, 0, b'', len(data)) + data.ljust(0xc00, b'\0')
    return body + struct.pack('<I', (zlib.crc32(body) + crc_delta) & 0xffffffff)


def images():
    """Case name -> (size, [(offset, bytes)]) of each synthetic image."""
    names = [b'%s:%d' % (n, OBJECT_SIZE) for n, _ in ITEMS]
    good_map = map_block(names)
    items = [(copy0(i + 1) + c, object_block(n, v)) for i, (n, v) in enumerate(ITEMS) for c in (0, 0x1000)]
    good = [(copy0(0), good_map), (copy0(0) + 0x1000, good_map)] + items
    bad_magic = map_block(names, magic=0x12345678)
    other_bad_magic = map_block(names[:1], magic=0x12345678)
    bad_crc = map_block(names, crc_delta=1)
    full = map_block(names + [b'k%02d:%d' % (i, OBJECT_SIZE) for i in range(len(names), 31)])
    protected = object_block(b'model', struct.pack('<I76xI', MAGIC, WRITE_PROTECT))

    def maps(m0, m1):
        """The good image's items under these two map copies."""
        return [(copy0(0), m0), (copy0(0) + 0x1000, m1)] + items

    return {
        'good': (IMAGE_SIZE, good),
        'empty': (IMAGE_SIZE, []),
        'map0_magic': (IMAGE_SIZE, maps(bad_magic, good_map)),
        'map0_crc': (IMAGE_SIZE, maps(bad_crc, good_map)),
        'map1_bad': (IMAGE_SIZE, maps(good_map, bad_crc)),
        'map_both_magic_same': (IMAGE_SIZE, maps(bad_magic, bad_magic)),
        'map_both_magic_differ': (IMAGE_SIZE, maps(bad_magic, other_bad_magic)),
        'map0_crc_map1_magic': (IMAGE_SIZE, maps(bad_crc, bad_magic)),
        'map_both_crc': (IMAGE_SIZE, maps(bad_crc, bad_crc)),
        'item0_bad': (IMAGE_SIZE, good + [(copy0(1), object_block(b'model', b'K2TEST', crc_delta=1))]),
        'item_both_bad': (IMAGE_SIZE, good + [(copy0(1) + c, object_block(b'model', b'K2', 1)) for c in (0, 0x1000)]),
        'map_no_colon': (IMAGE_SIZE, maps(map_block([b'model']), map_block([b'model']))),
        'map_long_name': (IMAGE_SIZE, maps(*[map_block([b'x' * 70 + b':3176'])] * 2)),
        'map_long_len': (IMAGE_SIZE, maps(*[map_block([b'model:' + b'9' * 40])] * 2)),
        'map_unterminated': (IMAGE_SIZE, maps(*[sealed(b'a' * 0xff8)] * 2)),
        'map_full': (IMAGE_SIZE, maps(full, full)),
        'write_protect': (IMAGE_SIZE, good + [(copy0(1) + c, protected) for c in (0, 0x1000)]),
        'truncated': (copy0(0) + 0x800, [(copy0(0), good_map[:0x800])]),
    }


def cases():
    """(name, image, cmdline, device file or None, args) of every case."""
    def shown(args):
        """args as a case name shows them."""
        return ' '.join(a if len(a) <= 20 else f'<{len(a)} chars>' for a in args) or '(none)'

    for image in images():
        for args in COMMANDS if image in ('good', 'empty') else FEW:
            yield f'{image} {shown(args)}', image, 'boot_type=2', None, args
    for cmdline in CMDLINES:
        for args in FEW:
            yield f'cmdline "{cmdline}" {shown(args)}', 'good', cmdline, None, args
    for device, cmdline in DEVICES:
        for args in FEW:
            yield f'{device} file {shown(args)}', 'good', cmdline, device, args


def run(tools, binary, root, image, cmdline, device, args):
    """One isolated run: (stdout, stderr, exit code, sha256 of each /dev file)."""
    if root.exists():
        shutil.rmtree(root)
    for d in ('dev', 'proc', 'lib'):
        (root / d).mkdir(parents=True)
    shutil.copyfile(binary, root / 'keybox')
    (root / 'keybox').chmod(0o755)
    (root / 'qemu-arm-static').touch()
    (root / 'proc' / 'cmdline').write_text(cmdline + '\n')
    size, blocks = image
    with open(root / 'dev' / 'mmcblk0', 'wb') as f:
        f.truncate(size)
        for offset, data in blocks:
            f.seek(offset)
            f.write(data)
    if device is not None:
        (root / 'dev' / device).touch()
    p = subprocess.run([tools['unshare'], '-U', '-r', '-m', '-i', '-p', '-f', '--kill-child', '--', 'sh', '-ec',
                        ISOLATED, 'sh', str(tools['rootfs']), str(root), tools['qemu'], *args],
                       capture_output=True, timeout=RUN_TIMEOUT_S, env={'PATH': '/usr/bin:/bin:/usr/sbin:/sbin'})
    devs = tuple((f.name, hashlib.sha256(f.read_bytes()).hexdigest()) for f in sorted((root / 'dev').iterdir()))
    return p.stdout, p.stderr, p.returncode, devs


def main(argv):
    """Exit status as the module docstring states."""
    if len(argv) != 4:
        print('usage: python3 -I tests/keybox/keybox_diff.py ROOTFS OURS WORK', file=sys.stderr)
        return 2
    rootfs, ours, work = Path(argv[1]).resolve(), Path(argv[2]).resolve(), Path(argv[3])
    tools = {'rootfs': rootfs, 'qemu': shutil.which('qemu-arm-static'), 'unshare': shutil.which('unshare')}
    stock = rootfs / 'usr/bin/keybox'
    if None in tools.values() or not stock.is_file() or not ours.is_file() or not (rootfs / 'lib').is_dir():
        print(f'keybox_diff: need qemu-arm-static, unshare, {stock}, {rootfs}/lib and {ours}', file=sys.stderr)
        return 2
    try:
        work.mkdir(parents=True)
    except OSError as e:
        print(f'keybox_diff: {e}', file=sys.stderr)
        return 2
    built = images()
    bad = total = 0
    for name, image, cmdline, device, args in cases():
        total += 1
        try:
            a = run(tools, stock, work / 'root', built[image], cmdline, device, args)
            b = run(tools, ours, work / 'root', built[image], cmdline, device, args)
        except subprocess.TimeoutExpired:
            print(f'DIFF {name}: a run took over {RUN_TIMEOUT_S} s')
            bad += 1
            continue
        except OSError as e:
            print(f'keybox_diff: {name}: {e}', file=sys.stderr)
            return 2
        want = EXPECT.get(name)
        if a == b and (want is None or want in a[0]):
            print(f'same {name}: rc {a[2]} out {hashlib.sha256(a[0]).hexdigest()[:8]} '
                  f'dev {hashlib.sha256(repr(a[3]).encode()).hexdigest()[:8]}')
            continue
        bad += 1
        print(f'DIFF {name}: stdout lacks {want!r}, its end {a[0][-400:]!r}' if a == b else f'DIFF {name}:')
        for label, x, y in zip(('stdout', 'stderr', 'rc', 'dev'), a, b):
            if x != y:
                print(f'  {label} stock {x!r:.300}\n  {label} ours  {y!r:.300}')
    shutil.rmtree(work / 'root')
    print(f'cases {total}, differ {bad}')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
