"""Read, dump and compare the protobuf-c 1.3 message descriptors of a 32-bit little-endian ELF.

The dump is canonical (no addresses), so stock master-server and a build of the reconstructed .proto files can be
compared line by line.

Usage (exit 0 done or identical, 1 dumps differ, 2 bad input or usage):
  python3 -I tools/decompile/pbc_proto.py dump <elf>
  python3 -I tools/decompile/pbc_proto.py proto <elf> <outdir> <path.proto>=<first message> ...
  python3 -I tools/decompile/pbc_proto.py compare <stock elf> <our elf>

compare prints the candidates that did not parse to stderr; the verdict covers the parsed descriptors.
proto writes one proto2 file per generated unit: a unit is the run of message descriptors from its first message
up to the next unit's, in address order (protoc-c's emission order), each message's fields in struct member order.
"""
import difflib
import os
import stat
import struct
import sys

MAX_FILE = 256 << 20
MAX_STR = 4096
MAX_ITEMS = 4096
MESSAGE_MAGIC, ENUM_MAGIC, SERVICE_MAGIC = 0x28aaeef9, 0x114315af, 0x14159bc3
TYPES = ('int32', 'sint32', 'sfixed32', 'int64', 'sint64', 'sfixed64', 'uint32', 'fixed32', 'uint64', 'fixed64',
         'float', 'double', 'bool', 'enum', 'string', 'bytes', 'message')
LABELS = ('required', 'optional', 'repeated', 'none')
SCALAR = {'int32': '<i', 'sint32': '<i', 'sfixed32': '<i', 'int64': '<q', 'sint64': '<q', 'sfixed64': '<q',
          'uint32': '<I', 'fixed32': '<I', 'uint64': '<Q', 'fixed64': '<Q', 'bool': '<i', 'enum': '<i'}


class BadElf(Exception):
    """The file is not a readable 32-bit little-endian ELF, or a descriptor in it points outside the file."""


def signed(v):
    return v - (1 << 32) if v >= 1 << 31 else v


class Image:
    def __init__(self, path):
        try:
            fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        except OSError as e:
            raise BadElf(f'{path}: {e.strerror}') from e
        with os.fdopen(fd, 'rb') as f:
            st = os.fstat(f.fileno())
            if not stat.S_ISREG(st.st_mode):
                raise BadElf(f'{path}: not a regular file')
            self.b = f.read(MAX_FILE + 1)
        if len(self.b) > MAX_FILE:
            raise BadElf(f'{path}: larger than {MAX_FILE} bytes')
        if len(self.b) < 52 or self.b[:6] != b'\x7fELF\x01\x01':
            raise BadElf(f'{path}: not a 32-bit little-endian ELF')
        phoff, = struct.unpack_from('<I', self.b, 0x1c)
        phentsize, phnum = struct.unpack_from('<HH', self.b, 0x2a)
        if phentsize != 32 or phoff + 32 * phnum > len(self.b):
            raise BadElf(f'{path}: program headers outside the file')
        self.loads = []
        for i in range(phnum):
            ptype, offset, vaddr, _, filesz, *_ = struct.unpack_from('<8I', self.b, phoff + 32 * i)
            if ptype != 1:
                continue
            if offset + filesz > len(self.b):
                raise BadElf(f'{path}: segment at {vaddr:#x} runs past the file')
            self.loads.append((vaddr, offset, filesz))

    def at(self, va, n):
        """File offset of n bytes at va, and the end of their segment."""
        for vaddr, offset, filesz in self.loads:
            if vaddr <= va and va + n <= vaddr + filesz:
                return offset + va - vaddr, offset + filesz
        raise BadElf(f'{va:#x}+{n} is outside the loaded file')

    def words(self, va, n):
        return struct.unpack_from(f'<{n}I', self.b, self.at(va, 4 * n)[0])

    def raw(self, va, n):
        o, _ = self.at(va, n)
        return self.b[o:o + n]

    def cstr(self, va):
        o, end = self.at(va, 1)
        z = self.b.find(b'\0', o, min(end, o + MAX_STR))
        if z < 0:
            raise BadElf(f'string at {va:#x} has no NUL within {MAX_STR} bytes')
        return self.b[o:z].decode('utf-8', 'backslashreplace')

    def cap(self, n, what, va):
        if n > MAX_ITEMS:
            raise BadElf(f'{what} at {va:#x}: count {n} over {MAX_ITEMS}')

    def ranges(self, va, n):
        w = self.words(va, 2 * (n + 1))
        return ' '.join(f'{signed(w[i])}:{w[i + 1]}' for i in range(0, len(w), 2))


def scan(img):
    """Descriptor candidates by address: every 4-aligned magic word in a loaded segment."""
    found = {}
    for vaddr, offset, filesz in img.loads:
        for magic, kind in ((MESSAGE_MAGIC, 'message'), (ENUM_MAGIC, 'enum'), (SERVICE_MAGIC, 'service')):
            pat = struct.pack('<I', magic)
            i = img.b.find(pat, offset, offset + filesz)
            while i >= 0:
                if (vaddr + i - offset) % 4 == 0:
                    found[vaddr + i - offset] = kind
                i = img.b.find(pat, i + 1, offset + filesz)
    return dict(sorted(found.items()))


def parse_message(img, va):
    (_, name, short, c_name, package, size, n_fields, fields, by_name, n_ranges, ranges, init,
     *reserved) = img.words(va, 15)
    img.cap(n_fields, 'message fields', va)
    img.cap(n_ranges, 'message ranges', va)
    return {'name': img.cstr(name), 'short': img.cstr(short), 'c_name': img.cstr(c_name),
            'package': img.cstr(package) if package else '', 'sizeof': size,
            'fields': [img.words(fields + 48 * i, 12) for i in range(n_fields)],
            'by_name': img.words(by_name, n_fields) if n_fields else (),
            'ranges': img.ranges(ranges, n_ranges), 'init': init != 0, 'reserved': reserved}


def read(path):
    """Message descriptors by address, and the candidates that did not parse (address, kind, reason).

    Enum and service descriptors are refused: master-server has none, and this tool does not decode them."""
    img = Image(path)
    descs, skipped = {}, []
    for va, kind in scan(img).items():
        if kind != 'message':
            raise BadElf(f'{kind} descriptor candidate at {va:#x}: not decoded by this tool')
        try:
            descs[va] = parse_message(img, va)
        except BadElf as e:
            skipped.append((va, kind, str(e)))
    return img, descs, skipped


def default_text(img, ftype, va):
    if not va:
        return '-'
    if ftype in SCALAR:
        v, = struct.unpack(SCALAR[ftype], img.raw(va, struct.calcsize(SCALAR[ftype])))
        return str(v)
    if ftype == 'string':
        return repr(img.cstr(va))
    raise BadElf(f'{ftype} default at {va:#x}: not decoded by this tool')


def ref_name(descs, ref):
    d = descs.get(ref)
    return d['name'] if d else (f'unresolved:{ref:#x}' if ref else '-')


def dump_lines(img, descs):
    out = []
    for d in descs.values():
        out.append(f"message {d['name']} c_name={d['c_name']} short={d['short']} package={d['package']} "
                   f"sizeof={d['sizeof']} fields={len(d['fields'])} init={d['init']} ranges=[{d['ranges']}] "
                   f"by_name={list(d['by_name'])} reserved={list(d['reserved'])}")
        for name, number, label, ftype, qoff, off, ref, dflt, flags, *reserved in d['fields']:
            if label >= len(LABELS) or ftype >= len(TYPES):
                raise BadElf(f"message {d['name']}: field label {label} or type {ftype} unknown")
            t = TYPES[ftype]
            out.append(f"  field {img.cstr(name)} number={signed(number)} label={LABELS[label]} type={t} "
                       f"qoff={qoff} off={off} ref={ref_name(descs, ref) if t in ('message', 'enum') else ref} "
                       f"default={default_text(img, t, dflt)} flags={flags:#x} reserved={reserved}")
    return out


def dump(path):
    img, descs, skipped = read(path)
    return dump_lines(img, descs), [f'skipped {kind} candidate at {va:#x}: {why}' for va, kind, why in skipped]


def proto_text(img, descs, unit):
    """proto2 text of the messages in unit; refuses what protoc-c output would need beyond them."""
    names = {descs[va]['name'] for va in unit}
    out = ['syntax = "proto2";']
    for va in unit:
        d = descs[va]
        out += ['', f"message {d['name']} {{"]
        for name, number, label, ftype, _, _, ref, dflt, flags, *_ in sorted(d['fields'], key=lambda f: f[5]):
            where = f"message {d['name']} field {img.cstr(name)}"
            if label > 2 or ftype >= len(TYPES):
                raise BadElf(f'{where}: label {label} or type {ftype} has no proto2 form here')
            if dflt or flags:
                raise BadElf(f'{where}: defaults and field flags are not rendered')
            t = TYPES[ftype]
            if t in ('message', 'enum'):
                if ref not in descs or descs[ref]['name'] not in names:
                    raise BadElf(f'{where}: type at {ref:#x} is not a message of this unit')
                t = descs[ref]['name']
            out.append(f'  {LABELS[label]} {t} {img.cstr(name)} = {signed(number)};')
        out.append('}')
    return '\n'.join(out) + '\n'


def write_protos(path, outdir, specs):
    img, descs, skipped = read(path)
    if skipped:
        raise BadElf(f'{path}: skipped candidates, which proto does not render')
    order = list(descs)
    first = {d['name']: i for i, d in enumerate(descs.values())}
    if len(first) != len(order):
        raise BadElf(f'{path}: two message descriptors share a name')
    units = []
    for spec in specs:
        rel, _, start = spec.partition('=')
        parts = rel.split('/')
        if not rel.endswith('.proto') or rel.startswith('/') or '..' in parts or start not in first:
            raise BadElf(f'unit {spec!r}: needs <relative path>.proto=<message name present in the file>')
        units.append((first[start], rel))
    units.sort()
    if len({i for i, _ in units}) != len(units) or len({rel for _, rel in units}) != len(units):
        raise BadElf('two units share a first message or a path')
    if not units or units[0][0] != 0:
        raise BadElf('the first message in address order belongs to no unit')
    for (i, rel), (j, _) in zip(units, units[1:] + [(len(order), '')]):
        dest = os.path.join(outdir, rel)
        os.makedirs(os.path.dirname(dest) or '.', exist_ok=True)
        with open(dest, 'w') as f:
            f.write(proto_text(img, descs, order[i:j]))
        print(f'{dest}: {j - i} messages')


def main(argv):
    if len(argv) == 3 and argv[1] == 'dump':
        lines, skipped = dump(argv[2])
        print('\n'.join(lines + skipped))
        return 0
    if len(argv) >= 5 and argv[1] == 'proto':
        write_protos(argv[2], argv[3], argv[4:])
        return 0
    if len(argv) == 4 and argv[1] == 'compare':
        (a, sa), (b, sb) = dump(argv[2]), dump(argv[3])
        for s in sa + sb:
            print(s, file=sys.stderr)
        diff = list(difflib.unified_diff(a, b, argv[2], argv[3], lineterm='', n=1))
        print('\n'.join(diff) if diff else f'identical: {len(a)} lines')
        return 1 if diff else 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv))
    except BadElf as e:
        print(f'pbc_proto: {e}', file=sys.stderr)
        sys.exit(2)
