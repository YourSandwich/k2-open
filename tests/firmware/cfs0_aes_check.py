"""Check the CFS board's AES (firmware/cfs/src/aes/aes.c) against FIPS-197: a reference AES here, pinned to the
standard's Appendix C.1 vector, against the C (host build, ctypes) on that vector and seeded random cases; each
transform with its flag values; the RFID functions over a made-up key table (bytes 1-48: words 0 and 1 differ); the
committed tables against gen_aes_tables.py's output. Given the stock image, also the tables against stock's, and
gen_aes_keys.py on a copy with the key object zeroed (never on the image as it is) giving the all-zero table.
usage: cfs0_aes_check.py [stock image]; exit 0 pass, 1 a check fails, 2 bad input.
"""
import ctypes
import hashlib
import importlib.util
import pathlib
import random
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
BOARD = ROOT / 'firmware' / 'cfs'
IMAGE_SHA256 = '5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea'
BASE = 0x08003000
KEYS, KEYS_SIZE = 0x0802BD59, 48
STOCK_TABLES = {'aes_sbox': 0x0802BD89, 'aes_inv_sbox': 0x0802BE89}
# FIPS-197 (NIST, 2001-11-26), Appendix C.1, AES-128
C1_KEY = bytes(range(16))
C1_PLAIN = bytes.fromhex('00112233445566778899aabbccddeeff')
C1_CIPHER = bytes.fromhex('69c4e0d86a7b0430d8cdb78070b4c55a')
FLAGS = (0, 1, 2, 0x100, -1)
MADE_UP_KEYS = bytes(range(1, KEYS_SIZE + 1))
DERIVE_KEY = b''.join(MADE_UP_KEYS[12 * i:12 * i + 4] for i in range(4))
BLOCK_KEY = b''.join(MADE_UP_KEYS[12 * i + 4:12 * i + 8] for i in range(4))

spec = importlib.util.spec_from_file_location('gen_aes_tables', BOARD / 'gen_aes_tables.py')
if spec is None or spec.loader is None:
    sys.exit('cfs0_aes_check: cannot load firmware/cfs/gen_aes_tables.py')
gen = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gen)
SBOX = gen.sbox()
INV_SBOX = gen.inv_sbox(SBOX)


def expand(key):
    w = [list(key[4 * i:4 * i + 4]) for i in range(4)]
    rcon = 1
    for i in range(4, 44):
        t = list(w[i - 1])
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = gen.xtime(rcon)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return bytes(b for word in w for b in word)


def sub_bytes(s, inverse):
    return bytes((INV_SBOX if inverse else SBOX)[b] for b in s)


def shift_rows(s, inverse):
    d = -1 if inverse else 1
    return bytes(s[r + 4 * ((c + d * r) % 4)] for c in range(4) for r in range(4))


def mix_columns(s, inverse):
    m = (14, 11, 13, 9) if inverse else (2, 3, 1, 1)
    out = []
    for c in range(4):
        col = s[4 * c:4 * c + 4]
        out += [gen.mul(m[0], col[r]) ^ gen.mul(m[1], col[(r + 1) % 4]) ^ gen.mul(m[2], col[(r + 2) % 4])
                ^ gen.mul(m[3], col[(r + 3) % 4]) for r in range(4)]
    return bytes(out)


def add(s, k):
    return bytes(a ^ b for a, b in zip(s, k))


def encrypt(block, key):
    rk, s = expand(key), add(block, key)
    for r in range(1, 10):
        s = add(mix_columns(shift_rows(sub_bytes(s, 0), 0), 0), rk[16 * r:16 * r + 16])
    return add(shift_rows(sub_bytes(s, 0), 0), rk[160:])


def decrypt(block, key):
    rk = expand(key)
    s = add(block, rk[160:])
    for r in range(10, 1, -1):
        s = mix_columns(add(sub_bytes(shift_rows(s, 1), 1), rk[16 * r - 16:16 * r]), 1)
    return add(sub_bytes(shift_rows(s, 1), 1), rk[:16])


def build(tmp, keys_c):
    aeabi = tmp / 'aeabi_host.c'
    aeabi.write_text('#include <string.h>\nvoid __aeabi_memcpy(void *dest, const void *src, size_t n);\n'
                     'void __aeabi_memcpy(void *dest, const void *src, size_t n) { memcpy(dest, src, n); }\n')
    lib = tmp / 'libaes.so'
    src = BOARD / 'src' / 'aes'
    subprocess.run(['clang', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared',
                    '-I', str(BOARD / 'include'), str(src / 'aes.c'), str(src / 'aes_tables.c'),
                    str(src / 'aes_data.c'), str(keys_c), str(aeabi), '-o', str(lib)], check=True)
    c = ctypes.CDLL(str(lib))
    u8p = ctypes.POINTER(ctypes.c_uint8)
    for name in ('aes_shift_rows', 'aes_mix_columns', 'aes_sub_bytes'):
        getattr(c, name).argtypes = [u8p, ctypes.c_int]
    c.xtime.argtypes, c.xtime.restype = [ctypes.c_uint8], ctypes.c_uint8
    c.aes_xor_bytes.argtypes = [u8p, u8p, ctypes.c_uint8]
    return c


def buf(data):
    return (ctypes.c_uint8 * len(data)).from_buffer_copy(data)


def masked_keys(image, tmp):
    """gen_aes_keys.py on a copy of the image with its key object zeroed: True when it writes the all-zero table and
    refuses an image of neither sum."""
    masked = bytearray(image)
    masked[KEYS - BASE:KEYS - BASE + KEYS_SIZE] = bytes(KEYS_SIZE)
    (tmp / 'masked.bin').write_bytes(masked)
    (tmp / 'short.bin').write_bytes(masked[:-1])
    tool = [sys.executable, '-I', str(BOARD / 'gen_aes_keys.py')]
    out = tmp / 'aes_keys.c'
    if subprocess.run(tool + [str(tmp / 'short.bin'), str(tmp / 'refused.c')], capture_output=True).returncode != 2:
        print('FAIL gen_aes_keys.py accepted an image of neither sum')
        return False
    if subprocess.run(tool + [str(tmp / 'masked.bin'), str(out)]).returncode != 0:
        print('FAIL gen_aes_keys.py refused the masked image')
        return False
    hexes = [w for w in out.read_text().replace(',', ' ').replace('{', ' ').replace('}', ' ').split()
             if w.startswith('0x')]
    if hexes != ['0x00'] * KEYS_SIZE:
        print(f'FAIL gen_aes_keys.py on the masked image: {len(hexes)} bytes, not 48 zero bytes')
        return False
    return True


def main(argv):
    if len(argv) > 2:
        print(__doc__, file=sys.stderr)
        return 2
    fails = []
    check = fails.append
    if encrypt(C1_PLAIN, C1_KEY) != C1_CIPHER or decrypt(C1_CIPHER, C1_KEY) != C1_PLAIN:
        print('FAIL the reference AES does not give FIPS-197 C.1')
        return 1
    with tempfile.TemporaryDirectory() as t:
        tmp = pathlib.Path(t)
        subprocess.run([sys.executable, '-I', str(BOARD / 'gen_aes_tables.py'), str(tmp / 'tables.c')], check=True)
        if (tmp / 'tables.c').read_bytes() != (BOARD / 'src' / 'aes' / 'aes_tables.c').read_bytes():
            check('src/aes/aes_tables.c is not gen_aes_tables.py\'s output')
        if len(argv) == 2:
            try:
                image = open(argv[1], 'rb').read()
            except OSError as e:
                print(f'cfs0_aes_check: {e}', file=sys.stderr)
                return 2
            if hashlib.sha256(image).hexdigest() != IMAGE_SHA256:
                print(f'cfs0_aes_check: {argv[1]} is not cfs0_050_G32-cfs0_000_153.bin of 1.1.7.0', file=sys.stderr)
                return 2
            for name, at in STOCK_TABLES.items():
                if image[at - BASE:at - BASE + 256] != bytes(SBOX if name == 'aes_sbox' else INV_SBOX):
                    check(f'{name} differs from stock at {at:#010x}')
            if not masked_keys(image, tmp):
                return 1
        keys_c = tmp / 'made_up_keys.c'
        rows = ',\n'.join('    {' + ', '.join(f'{b:#04x}' for b in MADE_UP_KEYS[12 * r:12 * r + 12]) + '}'
                          for r in range(4))
        keys_c.write_text(f'#include <stdint.h>\nconst uint8_t rfid_aes_keys[4][12] = {{\n{rows},\n}};\n')
        c = build(tmp, keys_c)
        state = buf(C1_PLAIN)
        c.aes_encrypt_block(state, buf(C1_KEY))
        if bytes(state) != C1_CIPHER:
            check('aes_encrypt_block on FIPS-197 C.1')
        c.aes_decrypt_block(state, buf(C1_KEY))
        if bytes(state) != C1_PLAIN:
            check('aes_decrypt_block on FIPS-197 C.1')
        rounds = (ctypes.c_uint8 * 176).in_dll(c, 'aes_round_keys')
        for x in range(256):
            if c.xtime(x) != gen.xtime(x):
                check(f'xtime({x:#04x})')
        rng = random.Random(197)
        for case in range(200):
            key, block = bytes(rng.randrange(256) for _ in range(16)), bytes(rng.randrange(256) for _ in range(16))
            s = buf(block)
            c.aes_encrypt_block(s, buf(key))
            if bytes(s) != encrypt(block, key) or bytes(rounds) != expand(key):
                check(f'case {case}: aes_encrypt_block or the round keys')
            c.aes_decrypt_block(s, buf(key))
            if bytes(s) != block:
                check(f'case {case}: aes_decrypt_block')
            for flag in FLAGS:
                for name, model, inverse in (('aes_shift_rows', shift_rows, flag != 0),
                                             ('aes_sub_bytes', sub_bytes, flag != 0),
                                             ('aes_mix_columns', mix_columns, flag == 1)):
                    s = buf(block)
                    getattr(c, name)(s, flag)
                    if bytes(s) != model(block, inverse):
                        check(f'case {case}: {name} with flag {flag}')
            n = rng.randrange(17)
            d = buf(block)
            c.aes_xor_bytes(d, buf(key), n)
            if bytes(d) != add(block[:n], key[:n]) + block[n:]:
                check(f'case {case}: aes_xor_bytes n={n}')
            uid, out, key6 = block[:4], buf(bytes(16)), key[:6]
            c.rfid_sector_trailer(buf(key6), out)
            if bytes(out) != key6 + bytes.fromhex('ff078069') + key6:
                check(f'case {case}: rfid_sector_trailer')
            c.rfid_derive_key(buf(uid), out)
            if bytes(out)[:6] != encrypt(uid * 4, DERIVE_KEY)[:6]:
                check(f'case {case}: rfid_derive_key')
            c.rfid_block_encrypt(buf(block), out)
            if bytes(out) != encrypt(block, BLOCK_KEY):
                check(f'case {case}: rfid_block_encrypt')
            c.rfid_block_decrypt(buf(encrypt(block, BLOCK_KEY)), out)
            if bytes(out) != block:
                check(f'case {case}: rfid_block_decrypt')
    for f in fails[:10]:
        print(f'FAIL {f}')
    print(f'{len(fails)} failures')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
