"""Self-test for pbc_proto.py on a synthetic ELF: the dump and proto output against goldens, compare on changed
descriptors, the refusals and hostile files; then each mutant, a copy of the tool with one change, must fail the
case named for it. Given stock master-server and our build, also the real pair: compare exits 0 and proto
reproduces the committed .proto files byte for byte.

usage: python3 -I tools/decompile/pbc_proto_selftest.py [<stock master-server> <our pbc_check>]
"""
import contextlib
import importlib.util
import io
import os
import struct
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import pbc_proto

BASE = 0x10000
MAGIC, ENUM_MAGIC = 0x28aaeef9, 0x114315af
# default values live in the header's padding: an int32 at BASE + 0x80, a string at BASE + 0x90
RAW = {0x80: struct.pack('<i', -7), 0x90: b'hi\0'}
TYPE = {'int32': 0, 'uint32': 6, 'bool': 12, 'string': 14, 'message': 16}
LABEL = {'required': 0, 'optional': 1, 'repeated': 2}
# name, sizeof, fields (name, number, label, type, quantifier offset, offset, referenced message)
MESSAGES = [
    ('Inner', 20, [('a', 1, 'required', 'int32', 0, 12, None), ('s', 2, 'optional', 'string', 0, 16, None)]),
    ('Outer', 32, [('items', 1, 'repeated', 'message', 12, 16, 'Inner'), ('code', 2, 'required', 'uint32', 0, 28, None),
                   ('flag', 3, 'optional', 'bool', 20, 24, None)]),
    ('Other', 20, [('v', 1, 'optional', 'uint32', 12, 16, None)]),
]
DUMP = '''message Inner c_name=Inner short=Inner package= sizeof=20 fields=2 init=True ranges=[1:0 0:2] by_name=[0, 1] reserved=[0, 0, 0]
  field a number=1 label=required type=int32 qoff=0 off=12 ref=0 default=- flags=0x0 reserved=[0, 0, 0]
  field s number=2 label=optional type=string qoff=0 off=16 ref=0 default=- flags=0x0 reserved=[0, 0, 0]
message Outer c_name=Outer short=Outer package= sizeof=32 fields=3 init=True ranges=[1:0 0:3] by_name=[1, 2, 0] reserved=[0, 0, 0]
  field items number=1 label=repeated type=message qoff=12 off=16 ref=Inner default=- flags=0x0 reserved=[0, 0, 0]
  field code number=2 label=required type=uint32 qoff=0 off=28 ref=0 default=- flags=0x0 reserved=[0, 0, 0]
  field flag number=3 label=optional type=bool qoff=20 off=24 ref=0 default=- flags=0x0 reserved=[0, 0, 0]
message Other c_name=Other short=Other package= sizeof=20 fields=1 init=True ranges=[1:0 0:1] by_name=[0] reserved=[0, 0, 0]
  field v number=1 label=optional type=uint32 qoff=12 off=16 ref=0 default=- flags=0x0 reserved=[0, 0, 0]
'''
PROTO_1 = '''syntax = "proto2";

message Inner {
  required int32 a = 1;
  optional string s = 2;
}

message Outer {
  repeated Inner items = 1;
  optional bool flag = 3;
  required uint32 code = 2;
}
'''
PROTO_2 = '''syntax = "proto2";

message Other {
  optional uint32 v = 1;
}
'''


class Blob:
    def __init__(self):
        self.b = bytearray(0x100)

    def put(self, data, align=4):
        self.b += bytes(-len(self.b) % align)
        va = BASE + len(self.b)
        self.b += data
        return va

    def words(self, *w):
        return self.put(struct.pack(f'<{len(w)}I', *w))

    def cstr(self, s):
        return self.put(s.encode() + b'\0', 1)

    def elf(self, phnum=1, filesz=None):
        n = len(self.b)
        head = (b'\x7fELF\x01\x01\x01' + bytes(9)
                + struct.pack('<HHIIIIIHHHHHH', 2, 40, 1, 0, 52, 0, 0, 52, 32, phnum, 40, 0, 0)
                + struct.pack('<8I', 1, 0, BASE, BASE, n if filesz is None else filesz, n, 5, 0x1000))
        return head + bytes(self.b[len(head):])


def build(messages=MESSAGES, tweak=None, extra=None, **elf):
    """ELF bytes with the messages' descriptors in order; tweak {(message, field): {word index: value}}."""
    blob, desc = Blob(), {}
    for at, data in RAW.items():
        blob.b[at:at + len(data)] = data
    for name, size, fields in messages:
        words = []
        for fname, number, label, ftype, qoff, off, ref in fields:
            w = [blob.cstr(fname), number, LABEL[label], TYPE[ftype], qoff, off, desc[ref] if ref else 0, 0, 0, 0, 0, 0]
            for i, v in (tweak or {}).get((name, fname), {}).items():
                w[i] = v
            words += w
        fields_va = blob.words(*words)
        by_name = blob.words(*sorted(range(len(fields)), key=lambda i: fields[i][0]))
        ranges = blob.words(1, 0, 0, len(fields))
        n = blob.cstr(name)
        desc[name] = blob.words(MAGIC, n, n, n, 0, size, len(fields), fields_va, by_name, 1, ranges, BASE, 0, 0, 0)
    if extra:
        extra(blob)
    return blob.elf(**elf)


def run(mod, *args):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        try:
            rc = mod.main(['pbc_proto.py', *args])
        except mod.BadElf as e:
            print(e, file=sys.stderr)
            rc = 2
    return rc, out.getvalue(), err.getvalue()


def file(tmp, name, data):
    p = os.path.join(tmp, name)
    with open(p, 'wb') as f:
        f.write(data)
    return p


def expect(cond, what):
    return None if cond else what


def dump_golden(mod, tmp):
    rc, out, _ = run(mod, 'dump', file(tmp, 'a', build()))
    return expect(rc == 0 and out == DUMP, f'dump differs from the golden: rc {rc}\n{out}')


def dump_defaults(mod, tmp):
    data = build(tweak={('Inner', 'a'): {7: BASE + 0x80}, ('Inner', 's'): {7: BASE + 0x90}})
    rc, out, _ = run(mod, 'dump', file(tmp, 'a', data))
    want = ("off=12 ref=0 default=-7 flags", "off=16 ref=0 default='hi' flags")
    return expect(rc == 0 and all(w in out for w in want), f'defaults: rc {rc} {out!r}')


def compare_same(mod, tmp):
    p = file(tmp, 'a', build())
    rc, out, _ = run(mod, 'compare', p, p)
    return expect(rc == 0 and 'identical: 9 lines' in out, f'same file: rc {rc} {out!r}')


def compare_number(mod, tmp):
    rc, out, _ = run(mod, 'compare', file(tmp, 'a', build()), file(tmp, 'b', build(tweak={('Inner', 'a'): {1: 5}})))
    return expect(rc == 1 and '+  field a number=5' in out, f'field number change: rc {rc} {out!r}')


def compare_offset(mod, tmp):
    rc, out, _ = run(mod, 'compare', file(tmp, 'a', build()), file(tmp, 'b', build(tweak={('Inner', 's'): {5: 18}})))
    return expect(rc == 1 and 'off=18' in out, f'field offset change: rc {rc} {out!r}')


def proto_golden(mod, tmp):
    out_dir = os.path.join(tmp, 'out')
    rc, _, err = run(mod, 'proto', file(tmp, 'a', build()), out_dir, 'U1.proto=Inner', 'sub/U2.proto=Other')
    got = [Path(out_dir, n).read_text() if Path(out_dir, n).exists() else None for n in ('U1.proto', 'sub/U2.proto')]
    return expect(rc == 0 and got == [PROTO_1, PROTO_2], f'proto: rc {rc} {err!r} {got!r}')


def refused(mod, tmp, data, units, text):
    rc, _, err = run(mod, 'proto', file(tmp, 'a', data), os.path.join(tmp, 'out'), *units)
    return expect(rc == 2 and text in err, f'expected refusal {text!r}: rc {rc} {err!r}')


def proto_default(mod, tmp):
    return refused(mod, tmp, build(tweak={('Inner', 'a'): {7: BASE + 0x100}}), ['U.proto=Inner'], 'defaults and field')


def proto_flags(mod, tmp):
    return refused(mod, tmp, build(tweak={('Inner', 'a'): {8: 1}}), ['U.proto=Inner'], 'defaults and field')


def proto_cross_unit(mod, tmp):
    msgs = MESSAGES[:2] + [('Other', 20, [('v', 1, 'optional', 'message', 12, 16, 'Inner')])]
    return refused(mod, tmp, build(msgs), ['U1.proto=Inner', 'U2.proto=Other'], 'is not a message of this unit')


def proto_bad_spec(mod, tmp):
    for spec in ('x.txt=Inner', '../x.proto=Inner', '/abs.proto=Inner', 'x.proto=Missing'):
        bad = refused(mod, tmp, build(), [spec], 'needs <relative path>')
        if bad:
            return f'{spec}: {bad}'
    return None


def proto_first_unit(mod, tmp):
    return refused(mod, tmp, build(), ['U.proto=Outer'], 'belongs to no unit')


def proto_shared_unit(mod, tmp):
    for units in (['A.proto=Inner', 'B.proto=Inner'], ['A.proto=Inner', 'A.proto=Other']):
        bad = refused(mod, tmp, build(), units, 'two units share')
        if bad:
            return f'{units}: {bad}'
    msgs = MESSAGES + [('Inner', 20, [('w', 1, 'optional', 'uint32', 12, 16, None)])]
    return refused(mod, tmp, build(msgs), ['A.proto=Inner'], 'two message descriptors share a name')


def outside_candidate(blob):
    blob.words(MAGIC, 0xdeadbeef, *[0] * 13)


def proto_skipped(mod, tmp):
    return refused(mod, tmp, build(extra=outside_candidate), ['U.proto=Inner'], 'skipped candidates')


def skipped(mod, tmp, extra, text):
    rc, out, _ = run(mod, 'dump', file(tmp, 'a', build(extra=extra)))
    return expect(rc == 0 and out.startswith(DUMP) and text in out[len(DUMP):], f'expected skip {text!r}: rc {rc} {out!r}')


def hostile_outside(mod, tmp):
    return skipped(mod, tmp, outside_candidate, 'is outside the loaded file')


def hostile_count(mod, tmp):
    return skipped(mod, tmp, lambda b: b.words(MAGIC, b.cstr('Huge'), 0, 0, 0, 0, 0xffffffff, *[0] * 8),
                   'count 4294967295 over 4096')


def hostile_no_nul(mod, tmp):
    def extra(b):
        b.words(MAGIC, BASE + len(b.b) + 60, *[0] * 13)
        b.put(b'A' * 5000 + b'\0')
    return skipped(mod, tmp, extra, 'has no NUL within 4096 bytes')


def hostile_unaligned(mod, tmp):
    rc, out, _ = run(mod, 'dump', file(tmp, 'a', build(extra=lambda b: b.put(b'\0\0' + struct.pack('<I', MAGIC) + bytes(60)))))
    return expect(rc == 0 and out == DUMP, f'unaligned magic word read as a candidate: rc {rc} {out!r}')


def refused_file(mod, path, text):
    rc, _, err = run(mod, 'dump', path)
    return expect(rc == 2 and text in err, f'expected {text!r}: rc {rc} {err!r}')


def hostile_truncated(mod, tmp):
    return refused_file(mod, file(tmp, 'a', build()[:40]), 'not a 32-bit little-endian ELF')


def hostile_phnum(mod, tmp):
    return refused_file(mod, file(tmp, 'a', build(phnum=200)), 'program headers outside the file')


def hostile_filesz(mod, tmp):
    return refused_file(mod, file(tmp, 'a', build(filesz=1 << 20)), 'runs past the file')


def hostile_fifo(mod, tmp):
    p = os.path.join(tmp, 'fifo')
    os.mkfifo(p)
    return refused_file(mod, p, 'not a regular file')


def hostile_label(mod, tmp):
    return refused_file(mod, file(tmp, 'a', build(tweak={('Inner', 'a'): {2: 7}})), 'label 7 or type')


def hostile_default_type(mod, tmp):
    data = build(tweak={('Outer', 'items'): {7: BASE + 0x80}})
    return refused_file(mod, file(tmp, 'a', data), 'message default at 0x10080: not decoded')


def hostile_enum(mod, tmp):
    data = build(extra=lambda b: b.words(ENUM_MAGIC, *[0] * 14))
    return refused_file(mod, file(tmp, 'a', data), 'enum descriptor candidate at')


CASES = [dump_golden, dump_defaults, compare_same, compare_number, compare_offset, proto_golden, proto_default,
         proto_flags, proto_cross_unit, proto_bad_spec, proto_first_unit, proto_shared_unit, proto_skipped,
         hostile_outside,
         hostile_count, hostile_no_nul, hostile_unaligned, hostile_truncated, hostile_phnum, hostile_filesz,
         hostile_fifo, hostile_label, hostile_default_type, hostile_enum]
# (text in pbc_proto.py, its replacement, the case that must fail)
MUTANTS = [
    ("key=lambda f: f[5]", "key=lambda f: f[1]", proto_golden),
    ("return 1 if diff else 0", "return 0", compare_number),
    ("off={off} ", "off=- ", compare_offset),
    ("if n > MAX_ITEMS:", "if False:", hostile_count),
    ("if not stat.S_ISREG(st.st_mode):", "if False:", hostile_fifo),
    (" or descs[ref]['name'] not in names", "", proto_cross_unit),
    ("if dflt or flags:", "if False:", proto_default),
    ("o + MAX_STR", "o + (1 << 30)", hostile_no_nul),
    ("if (vaddr + i - offset) % 4 == 0:", "if True:", hostile_unaligned),
    ("'..' in parts", "False", proto_bad_spec),
    ("return repr(img.cstr(va))", "return '-'", dump_defaults),
    ("raise BadElf(f'{ftype} default at {va:#x}: not decoded by this tool')", "return '?'", hostile_default_type),
    ("if kind != 'message':", "if False:", hostile_enum),
    ("len({rel for _, rel in units}) != len(units)", "False", proto_shared_unit),
]


def check(mod, case):
    with tempfile.TemporaryDirectory() as tmp:
        try:
            return case(mod, tmp)
        except Exception as e:  # a case that crashes has failed; it must never pass a mutant by crashing the run
            return f'{type(e).__name__}: {e}'


def mutant(n, old, new):
    src = (HERE / 'pbc_proto.py').read_text()
    if src.count(old) != 1:
        raise SystemExit(f'mutant {n}: {old!r} occurs {src.count(old)} times in pbc_proto.py')
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp, f'pbc_mutant_{n}.py')
        path.write_text(src.replace(old, new))
        spec = importlib.util.spec_from_file_location(path.stem, path)
        if spec is None or spec.loader is None:
            raise SystemExit(f'mutant {n}: {path} does not load as a module')
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
    return mod


def real(stock, ours):
    rc, out, err = run(pbc_proto, 'compare', stock, ours)
    bad = [] if rc == 0 else [f'real compare: rc {rc}\n{out}{err}']
    units = ['Base/Proto/MasterServer.proto=ManagerTest', 'SystemProto/SystemServer.proto=ServerTest']
    with tempfile.TemporaryDirectory() as tmp:
        rc, _, err = run(pbc_proto, 'proto', stock, tmp, *units)
        for u in units:
            rel = u.split('=')[0]
            committed = (HERE.parents[1] / 'programs' / 'master_server' / rel).read_bytes()
            if rc != 0 or Path(tmp, rel).read_bytes() != committed:
                bad.append(f'real proto: {rel} differs from programs/master_server/{rel} (rc {rc} {err!r})')
    return bad


def main(argv):
    failed = 0
    for case in CASES:
        why = check(pbc_proto, case)
        print(f"{'ok  ' if why is None else 'FAIL'} {case.__name__}" + (f': {why}' if why else ''))
        failed += why is not None
    for n, (old, new, case) in enumerate(MUTANTS):
        killed = check(mutant(n, old, new), case) is not None
        print(f"{'ok  ' if killed else 'FAIL'} mutant {n} ({old!r} -> {new!r}) {'fails' if killed else 'passes'} {case.__name__}")
        failed += not killed
    if len(argv) == 3:
        for why in real(argv[1], argv[2]) or [None]:
            print('ok   real pair' if why is None else f'FAIL {why}')
            failed += why is not None
    print(f'{failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
