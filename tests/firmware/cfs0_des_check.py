"""Check the CFS board's DES (firmware/cfs/src/des_fm15/des.c) against FIPS 46-3: its tables against ones derived from
the standard's, its functions against a bit-by-bit DES of the standard on seeded random cases (host build, ctypes).
Given the stock image, also its tables against stock's and stock's self-test vectors against the bit-by-bit DES.
usage: cfs0_des_check.py [stock image]; exit 0 pass, 1 a check fails, 2 bad input.
"""
import ctypes
import hashlib
import os
import pathlib
import random
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
BOARD = ROOT / 'firmware' / 'cfs'
IMAGE_SHA256 = '5b076563f474da1e8741ee88a9b019c2dcb1b7de6c1c651f201f1be61c345dea'
BASE = 0x08003000
STOCK_TABLES = {'des_sb': (0x08029DA4, 2048), 'des_lhs': (0x0802A5A4, 64), 'des_rhs': (0x0802A5E4, 64),
                'des_weak_keys': (0x0802A624, 128)}
STOCK_VECTORS = {'plain': (0x0801431C, 32), 'key': (0x0801433C, 16), 'cipher': (0x0801434C, 32)}
MASK32 = 0xFFFFFFFF

# FIPS 46-3 (NIST, 1999-10-25), pages 10-21: bit 1 is the most significant bit of each block.
IP = [
    58, 50, 42, 34, 26, 18, 10, 2,
    60, 52, 44, 36, 28, 20, 12, 4,
    62, 54, 46, 38, 30, 22, 14, 6,
    64, 56, 48, 40, 32, 24, 16, 8,
    57, 49, 41, 33, 25, 17, 9, 1,
    59, 51, 43, 35, 27, 19, 11, 3,
    61, 53, 45, 37, 29, 21, 13, 5,
    63, 55, 47, 39, 31, 23, 15, 7,
]
IP_INV = [
    40, 8, 48, 16, 56, 24, 64, 32,
    39, 7, 47, 15, 55, 23, 63, 31,
    38, 6, 46, 14, 54, 22, 62, 30,
    37, 5, 45, 13, 53, 21, 61, 29,
    36, 4, 44, 12, 52, 20, 60, 28,
    35, 3, 43, 11, 51, 19, 59, 27,
    34, 2, 42, 10, 50, 18, 58, 26,
    33, 1, 41, 9, 49, 17, 57, 25,
]
E = [
    32, 1, 2, 3, 4, 5,
    4, 5, 6, 7, 8, 9,
    8, 9, 10, 11, 12, 13,
    12, 13, 14, 15, 16, 17,
    16, 17, 18, 19, 20, 21,
    20, 21, 22, 23, 24, 25,
    24, 25, 26, 27, 28, 29,
    28, 29, 30, 31, 32, 1,
]
P = [
    16, 7, 20, 21,
    29, 12, 28, 17,
    1, 15, 23, 26,
    5, 18, 31, 10,
    2, 8, 24, 14,
    32, 27, 3, 9,
    19, 13, 30, 6,
    22, 11, 4, 25,
]
S = [
    14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7,
    0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8,
    4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0,
    15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13,
    15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10,
    3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5,
    0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15,
    13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9,
    10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8,
    13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1,
    13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7,
    1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12,
    7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15,
    13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9,
    10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4,
    3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14,
    2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9,
    14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6,
    4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14,
    11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3,
    12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11,
    10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8,
    9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6,
    4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13,
    4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1,
    13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6,
    1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2,
    6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12,
    13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7,
    1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2,
    7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8,
    2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11,
]
PC1 = [
    57, 49, 41, 33, 25, 17, 9,
    1, 58, 50, 42, 34, 26, 18,
    10, 2, 59, 51, 43, 35, 27,
    19, 11, 3, 60, 52, 44, 36,
    63, 55, 47, 39, 31, 23, 15,
    7, 62, 54, 46, 38, 30, 22,
    14, 6, 61, 53, 45, 37, 29,
    21, 13, 5, 28, 20, 12, 4,
]
SHIFTS = [
    1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1,
]
PC2 = [
    14, 17, 11, 24, 1, 5,
    3, 28, 15, 6, 21, 10,
    23, 19, 12, 4, 26, 8,
    16, 7, 27, 20, 13, 2,
    41, 52, 31, 37, 47, 55,
    30, 40, 51, 45, 33, 48,
    44, 49, 39, 56, 34, 53,
    46, 42, 50, 36, 29, 32,
]


class InputError(Exception):
    pass


def permute(value, table, width):
    out = 0
    for pos in table:
        out = out << 1 | (value >> (width - pos)) & 1
    return out


def rol(value, n, width):
    mask = (1 << width) - 1
    return (value << n | value >> (width - n)) & mask


def subkeys(key):
    """The 16 round keys K1-K16 of FIPS 46-3's key schedule, 48 bits each."""
    cd = permute(int.from_bytes(key, 'big'), PC1, 64)
    c, d = cd >> 28, cd & 0xFFFFFFF
    keys = []
    for shift in SHIFTS:
        c, d = rol(c, shift, 28), rol(d, shift, 28)
        keys.append(permute(c << 28 | d, PC2, 56))
    return keys


def sbox(box, six):
    return S[box * 64 + ((six >> 4) & 2 | six & 1) * 16 + (six >> 1 & 15)]


def cipher_f(r, k):
    e = permute(r, E, 32) ^ k
    out = 0
    for box in range(8):
        out = out << 4 | sbox(box, e >> (42 - 6 * box) & 63)
    return permute(out, P, 32)


def des_block(key, block, decrypt=False):
    keys = subkeys(key)
    v = permute(int.from_bytes(block, 'big'), IP, 64)
    left, right = v >> 32, v & MASK32
    for k in reversed(keys) if decrypt else keys:
        left, right = right, left ^ cipher_f(right, k)
    return permute(right << 32 | left, IP_INV, 64).to_bytes(8, 'big')


def des3_block(key, block, decrypt=False):
    """Triple DES as encrypt-decrypt-encrypt; a 16-byte key uses its first half as the third key."""
    k1, k2, k3 = key[:8], key[8:16], key[16:24] or key[:8]
    if decrypt:
        return des_block(k1, des_block(k2, des_block(k3, block, True)), True)
    return des_block(k3, des_block(k2, des_block(k1, block), True))


def cbc(block_fn, key, iv, data, decrypt):
    out, prev = bytearray(), bytes(iv)
    for i in range(0, len(data), 8):
        chunk = bytes(data[i:i + 8])
        if decrypt:
            out += bytes(a ^ b for a, b in zip(block_fn(key, chunk, True), prev))
            prev = chunk
        else:
            prev = block_fn(key, bytes(a ^ b for a, b in zip(chunk, prev)))
            out += prev
    return bytes(out), prev


def derived_sb():
    """Each S-box through P, rotated left by one: the round's lookup for a 6-bit group with its first bit high."""
    return [[rol(permute(sbox(box, six) << (28 - 4 * box), P, 32), 1, 32) for six in range(64)] for box in range(8)]


def derived_nibbles(reverse):
    """Bit b of a nibble spread to the low bit of byte b (des_lhs) or of byte 3 - b (des_rhs)."""
    return [sum(1 << 8 * (3 - b if reverse else b) for b in range(4) if n >> b & 1) for n in range(16)]


def odd_parity(byte):
    return byte & 0xFE | (bin(byte >> 1).count('1') + 1) & 1


def derived_weak_keys():
    """Keys whose C and D halves are each all zeros, all ones or alternating: 4 weak and 12 semi-weak keys."""
    keys = set()
    for c in (0, 0xFFFFFFF, 0x5555555, 0xAAAAAAA):
        for d in (0, 0xFFFFFFF, 0x5555555, 0xAAAAAAA):
            cd, key = c << 28 | d, 0
            for j, pos in enumerate(PC1):
                key |= (cd >> (55 - j) & 1) << (64 - pos)
            keys.add(bytes(odd_parity(b) for b in key.to_bytes(8, 'big')))
    return keys


def stock_bytes(image, at, size):
    off = at - BASE
    if off < 0 or off + size > len(image):
        raise InputError(f'read of {size} bytes at {at:#x} past the image end')
    return image[off:off + size]


def read_image(path):
    try:
        data = pathlib.Path(path).read_bytes()
    except OSError as e:
        raise InputError(f'{path}: {e.strerror}') from e
    if hashlib.sha256(data).hexdigest() != IMAGE_SHA256:
        raise InputError(f'{path}: not cfs0_050_G32-cfs0_000_153.bin of 1.1.7.0 (sha256)')
    return data


def c_bytes(name, data):
    return f'const uint8_t {name}[{len(data)}] = {{{", ".join(f"0x{b:02x}" for b in data)}}};\n'


def build(tmp, image_path):
    vectors = pathlib.Path(tmp) / 'vectors.c'
    if image_path:
        subprocess.run([sys.executable, '-I', str(BOARD / 'gen_des_fm15_data.py'), image_path, str(vectors)],
                       check=True)
    else:
        rng = random.Random(1999)
        plain, key = rng.randbytes(32), rng.randbytes(16)
        cipher = b''.join(des3_block(key, plain[i:i + 8]) for i in range(0, 32, 8))
        vectors.write_text('#include <stdint.h>\n' + c_bytes('des_test_plain', plain) + c_bytes('des_test_key', key)
                           + c_bytes('des_test_cipher', cipher))
    aeabi = pathlib.Path(tmp) / 'aeabi_host.c'
    helpers = {'memcpy(void *dest, const void *src, size_t n)': 'memcpy(dest, src, n)',
               'memcpy4(void *dest, const void *src, size_t n)': 'memcpy(dest, src, n)',
               'memclr4(void *dest, size_t n)': 'memset(dest, 0, n)'}
    aeabi.write_text('#include <string.h>\n' + ''.join(
        f'void __aeabi_{head};\nvoid __aeabi_{head} {{ {call}; }}\n' for head, call in helpers.items()))
    lib = pathlib.Path(tmp) / 'des.so'
    subprocess.run(['clang', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared',
                    '-I', str(BOARD / 'include'), str(BOARD / 'src' / 'des_fm15' / 'des.c'), str(vectors),
                    str(aeabi), '-o', str(lib)], check=True)
    return ctypes.CDLL(str(lib))


class Checks:
    def __init__(self, lib):
        self.lib, self.failures, self.count = lib, [], 0
        for name in ('des_ecb_encrypt', 'des_cbc_encrypt', 'des3_ecb_encrypt', 'des3_cbc_encrypt'):
            getattr(lib, name).restype = ctypes.c_uint32

    def expect(self, what, got, want):
        self.count += 1
        if got != want:
            self.failures.append(f'{what}: got {got!r}, want {want!r}')

    def table(self, name, words):
        return list((ctypes.c_uint32 * words).in_dll(self.lib, name))

    def call(self, name, *args):
        return getattr(self.lib, name)(*args)


def buf(data):
    """A C buffer holding data's bytes, or that many zero bytes for an int."""
    raw = bytes(data)
    return ctypes.create_string_buffer(raw, len(raw))


def check_tables(ck):
    ck.expect('des_sb', ck.table('des_sb', 512), [w for box in derived_sb() for w in box])
    ck.expect('des_lhs', ck.table('des_lhs', 16), derived_nibbles(False))
    ck.expect('des_rhs', ck.table('des_rhs', 16), derived_nibbles(True))
    weak = bytes((ctypes.c_uint8 * 128).in_dll(ck.lib, 'des_weak_keys'))
    rows = [weak[i:i + 8] for i in range(0, 128, 8)]
    ck.expect('des_weak_keys: the 16 derived keys', sorted(rows), sorted(derived_weak_keys()))


def check_blocks(ck, rng):
    for _ in range(200):
        key, block = rng.randbytes(8), rng.randbytes(8)
        for setkey, decrypt in (('des_setkey_enc', False), ('des_setkey_dec', True)):
            ctx, out = (ctypes.c_uint32 * 32)(), buf(8)
            ck.expect(f'{setkey} return', ck.call(setkey, ctx, key), 0)
            ck.expect('des_crypt_ecb return', ck.call('des_crypt_ecb', ctx, block, out), 0)
            ck.expect(f'des_crypt_ecb {setkey} {key.hex()} {block.hex()}', out.raw, des_block(key, block, decrypt))
    for keylen in (16, 24):
        for _ in range(100):
            key, block = rng.randbytes(keylen), rng.randbytes(8)
            for mode, decrypt in (('enc', False), ('dec', True)):
                ctx, out = (ctypes.c_uint32 * 96)(), buf(8)
                setkey = f'des3_set{keylen // 8}key_{mode}'
                ck.expect(f'{setkey} return', ck.call(setkey, ctx, key), 0)
                ck.expect('des3_crypt_ecb return', ck.call('des3_crypt_ecb', ctx, block, out), 0)
                ck.expect(f'des3_crypt_ecb {setkey} {key.hex()}', out.raw, des3_block(key, block, decrypt))


def check_cbc(ck, rng):
    for name, words, keylen, block_fn, setkeys in (
            ('des', 32, 8, des_block, ('des_setkey_enc', 'des_setkey_dec')),
            ('des3', 96, 16, des3_block, ('des3_set2key_enc', 'des3_set2key_dec')),
            ('des3', 96, 24, des3_block, ('des3_set3key_enc', 'des3_set3key_dec'))):
        for _ in range(50):
            key, iv, data = rng.randbytes(keylen), rng.randbytes(8), rng.randbytes(8 * rng.randrange(1, 6))
            for mode, setkey in ((1, setkeys[0]), (0, setkeys[1])):
                ctx, out, ivb = (ctypes.c_uint32 * words)(), buf(len(data)), buf(iv)
                ck.call(setkey, ctx, key)
                ret = ck.call(f'{name}_crypt_cbc', ctx, mode, len(data), ivb, data, out)
                want, next_iv = cbc(block_fn, key, iv, data, mode == 0)
                ck.expect(f'{name}_crypt_cbc mode {mode} return', ret, 0)
                ck.expect(f'{name}_crypt_cbc mode {mode} {keylen}', (out.raw, ivb.raw), (want, next_iv))
            ctx, out, ivb = (ctypes.c_uint32 * words)(), buf(16), buf(iv)
            ck.expect(f'{name}_crypt_cbc length 9', (ck.call(f'{name}_crypt_cbc', ctx, 1, 9, ivb, data, out),
                                                      out.raw, ivb.raw), (-2, bytes(16), iv))


def check_wrappers(ck, rng):
    for _ in range(40):
        n = 8 * rng.randrange(1, 5)
        key8, key, data, iv = rng.randbytes(8), rng.randbytes(rng.choice((16, 24))), rng.randbytes(n), rng.randbytes(8)
        ecb1 = b''.join(des_block(key8, data[i:i + 8]) for i in range(0, n, 8))
        ecb3 = b''.join(des3_block(key, data[i:i + 8]) for i in range(0, n, 8))
        for name, args, want_ret, want in (
                ('des_ecb_encrypt', (key8,), n, ecb1),
                ('des_ecb_decrypt', (key8,), 0, b''.join(des_block(key8, data[i:i + 8], True) for i in range(0, n, 8))),
                ('des3_ecb_encrypt', (key, len(key)), n, ecb3),
                ('des3_ecb_decrypt', (key, len(key)), 0,
                 b''.join(des3_block(key, data[i:i + 8], True) for i in range(0, n, 8)))):
            out = buf(n)
            ck.expect(f'{name} n {n}', (ck.call(name, out, data, n, *args), out.raw), (want_ret, want))
        for name, args, block_fn, k in (('des_cbc', (key8,), des_block, key8),
                                        ('des3_cbc', (key, len(key)), des3_block, key)):
            for mode, want_ret in (('encrypt', n), ('decrypt', 0)):
                out, ivb = buf(n), buf(iv)
                ret = ck.call(f'{name}_{mode}', out, data, n, *args, ivb)
                want, next_iv = cbc(block_fn, k, iv, data, mode == 'decrypt')
                ck.expect(f'{name}_{mode} n {n}', (ret, out.raw, ivb.raw), (want_ret, want, next_iv))
            out = buf(n)
            ret = ck.call(f'{name}_encrypt', out, data, n, *args, None)
            ck.expect(f'{name}_encrypt NULL iv', (ret, out.raw), (n, cbc(block_fn, k, bytes(8), data, False)[0]))
    data, key, key8 = rng.randbytes(16), rng.randbytes(16), rng.randbytes(8)
    for name, args, want_ret in (('des_ecb_encrypt', (key8,), 0), ('des_ecb_decrypt', (key8,), 1),
                                 ('des3_ecb_encrypt', (key, 16), 0), ('des3_ecb_decrypt', (key, 16), 1),
                                 ('des_cbc_encrypt', (key8, None), 13), ('des3_cbc_decrypt', (key, 16, None), 1)):
        out = buf(16)
        ck.expect(f'{name} length 13', (ck.call(name, out, data, 13, *args), out.raw), (want_ret, bytes(16)))
    out, ivb = buf(32), buf(bytes(8))
    padded = cbc(des3_block, key, bytes(8), data[:13] + bytes(3), False)[0]
    ck.expect('des3_cbc_encrypt length 13 pads with zeros to 16, no byte past',
              (ck.call('des3_cbc_encrypt', out, data, 13, key, 16, ivb), out.raw), (13, padded + bytes(16)))


def check_keys_and_contexts(ck, rng):
    for key in derived_weak_keys():
        ck.expect(f'des_key_check_weak {key.hex()}', ck.call('des_key_check_weak', key), 1)
        ck.expect(f'des_key_check_weak {key.hex()} parity flipped',
                  ck.call('des_key_check_weak', bytes([key[0] ^ 1]) + key[1:]), 0)
    for _ in range(50):
        ck.expect('des_key_check_weak random', ck.call('des_key_check_weak', rng.randbytes(8)), 0)
    for name, words in (('des', 32), ('des3', 96)):
        ctx = (ctypes.c_uint32 * words)(*range(1, words + 1))
        ck.call(f'{name}_init', ctx)
        ck.expect(f'{name}_init', list(ctx), [0] * words)
        ctx = (ctypes.c_uint32 * words)(*range(1, words + 1))
        ck.call(f'{name}_free', ctx)
        ck.expect(f'{name}_free', list(ctx), [0] * words)
        ck.call(f'{name}_free', None)
    data = buf(b'\xff' * 12)
    ck.call('des_zeroize', data, 7)
    ck.expect('des_zeroize 7 of 12', data.raw, bytes(7) + b'\xff' * 5)


def check_self_test(ck):
    libc = ctypes.CDLL(None)
    saved = os.dup(1)
    with tempfile.TemporaryFile() as f:
        os.dup2(f.fileno(), 1)
        try:
            ck.call('des_self_test')
            libc.fflush(None)
        finally:
            os.dup2(saved, 1)
            os.close(saved)
        f.seek(0)
        ck.expect('des_self_test output', f.read(),
                  b'DES Algorithm Test\necb enc model passed\necb enc model passed\n')


def check_stock(ck, image):
    for name, (at, size) in STOCK_TABLES.items():
        ours = bytes((ctypes.c_uint8 * size).in_dll(ck.lib, name))
        ck.expect(f'{name} against stock {at:#x}', ours, stock_bytes(image, at, size))
    plain, key, cipher = (stock_bytes(image, at, size) for at, size in STOCK_VECTORS.values())
    ck.expect('stock self-test vectors are triple DES of FIPS 46-3',
              b''.join(des3_block(key, plain[i:i + 8]) for i in range(0, 32, 8)), cipher)


def main(argv):
    if len(argv) > 2:
        print(__doc__, file=sys.stderr)
        return 2
    image_path = argv[1] if len(argv) == 2 else None
    try:
        image = read_image(image_path) if image_path else None
    except InputError as e:
        print(f'cfs0_des_check: {e}', file=sys.stderr)
        return 2
    rng = random.Random(4603)
    with tempfile.TemporaryDirectory(prefix='cfs0_des_') as tmp:
        ck = Checks(build(tmp, image_path))
        check_tables(ck)
        check_blocks(ck, rng)
        check_cbc(ck, rng)
        check_wrappers(ck, rng)
        check_keys_and_contexts(ck, rng)
        check_self_test(ck)
        if image is not None:
            check_stock(ck, image)
    for failure in ck.failures[:20]:
        print(f'FAIL {failure}')
    print(f'cfs0_des_check: {ck.count - len(ck.failures)}/{ck.count} checks pass'
          f'{", with the stock image" if image is not None else ""}')
    return 1 if ck.failures else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
