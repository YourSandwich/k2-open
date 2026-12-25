# Drop-in check, run on the stock interpreter with our c_helper.so mounted over stock's: klippy's own
# chelper.get_ffi() must load it and resolve every function the stock cdef declares.
#
# This file may be distributed under the terms of the GNU GPLv3 license.

import hashlib, os, sys

sys.path.insert(0, '/usr/share/klipper/klippy')
import chelper

ffi_main, ffi_lib = chelper.get_ffi()
names = sorted(k.split(' ', 1)[1] for k in ffi_main._parser._declarations if k.startswith('function '))
missing = []
for name in names:
    try:
        getattr(ffi_lib, name)
    except AttributeError:
        missing.append(name)
path = os.path.join(os.path.dirname(os.path.realpath(chelper.__file__)), chelper.DEST_LIB)
print(f'loaded {path} sha256 {hashlib.sha256(open(path, "rb").read()).hexdigest()}')
print(f'{len(names) - len(missing)}/{len(names)} cdef functions resolved' + (f'; missing {missing}' if missing else ''))
sys.exit(1 if missing else 0)
