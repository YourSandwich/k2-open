"""Proves that a root filesystem holds no file of the vendor's image, two kinds apart: files Debian's package database there
records with this path and checksum, and the open ones LIST names (one shell pattern per line, "#" starts a comment).
usage: podman export CONTAINER | stock_files.py STOCK_ROOTFS LIST      exit 1 when a vendor file is left"""
import fnmatch, hashlib, pathlib, re, sys, tarfile

PACKAGE_RECORDS = re.compile(r'var/lib/dpkg/(info/[^/]+\.md5sums|status)')
MD5_LINE = re.compile(r'^([0-9a-f]{32}) +(\S.*)$|^ (/\S+) ([0-9a-f]{32})$', re.MULTILINE)


def stock_files(root):
    """sha256 of every file with content below root, each with one path that holds it"""
    found = {}
    for path in root.rglob('*'):
        if path.is_file() and not path.is_symlink() and path.stat().st_size:
            with path.open('rb') as f:
                found.setdefault(hashlib.file_digest(f, 'sha256').digest(), str(path.relative_to(root)))
    return found


def main(root, listed):
    stock = stock_files(pathlib.Path(root))
    if not stock:
        sys.exit(f'{root} holds no files')
    patterns = [line for line in pathlib.Path(listed).read_text().splitlines() if line and not line.startswith('#')]
    files, shared, packaged = 0, {}, set()
    with tarfile.open(fileobj=sys.stdin.buffer, mode='r|') as tar:
        for member in tar:
            if not member.isreg() or not member.size:
                continue
            files += 1
            name, data = member.name.removeprefix('./'), tar.extractfile(member).read()
            if PACKAGE_RECORDS.fullmatch(name):
                for md5, path, conffile, conf_md5 in MD5_LINE.findall(data.decode('utf-8', 'replace')):
                    packaged.add(((path or conffile[1:]).removeprefix('usr/'), md5 or conf_md5))
            twin = stock.get(hashlib.sha256(data).digest())
            if twin:
                shared[name] = twin, hashlib.md5(data).hexdigest()
    debian = {name for name, (_, md5) in shared.items() if (name.removeprefix('usr/'), md5) in packaged}
    named = {name for name in shared.keys() - debian if any(fnmatch.fnmatchcase(name, p) for p in patterns)}
    left = sorted(shared.keys() - debian - named)
    for name in left:
        print(f'vendor file: {name} is {shared[name][0]}')
    print(f'{files} files, {len(shared)} also in the vendor image: {len(debian)} from Debian\'s packages, {len(named)} open ones named in '
          f'{listed}, {len(left)} left')
    return 1 if left or not files else 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
