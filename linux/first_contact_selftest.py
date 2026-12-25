"""Checks first_contact.py's frames and its reader of answers, against frames recorded in the emulated printer."""
import random, sys

import first_contact as tool

VERSION = bytes.fromhex('f7011900143135336861726e6573732d636673312d30303030303068')
CASES = [
    ('the questions are klippy\'s own frames', [tool.question(*q).hex() for q in tool.QUESTIONS.values()],
     ['f78104000e0280', 'f78204000e0280', 'f78304000e0280', 'f78404000e0280', 'f70103ff1406']),
    ('a motor board\'s answer', tool.answer(bytes.fromhex('f78204000e8209'), 0x82, 0x0e), b'\x82'),
    ('the box\'s answer behind other bytes', tool.answer(b'\x00\xf7\xf7' + VERSION, 0x01, 0x14), b'153harness-cfs1-000000'),
    ('a wrong check byte is no answer', tool.answer(bytes.fromhex('f78204000e8208'), 0x82, 0x0e), None),
    ('another board\'s answer is none', tool.answer(bytes.fromhex('f78304000e830e'), 0x82, 0x0e), None),
    ('the question itself, heard back, is no answer from board x', tool.answer(tool.question(0x81, 0, 0x0e, b'\x02'), 0x82, 0x0e), None),
    ('no cut frame is an answer', [tool.answer(VERSION[:n], 0x01, 0x14) for n in range(len(VERSION))], [None] * len(VERSION)),
]
noise = random.Random(485)
CASES.append(('any bytes are read without an error',
              [tool.answer(noise.randbytes(noise.randrange(300)), 0x01, 0x14) for _ in range(2000)].count(None), 2000))
failed = 0
for name, got, wanted in CASES:
    failed += got != wanted
    print('ok  ' if got == wanted else 'FAIL', name, '' if got == wanted else got)
sys.exit(failed != 0)
