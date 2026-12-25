#!/bin/bash
# Compile a module the way Creality built its closed extras (notes/cython_build.md):
# Cython 0.29.21 at language_level=2 with the default directives, gcc 8.3.0 with the stock
# interpreter's extension flags, for the stock armhf python 3.9.12. buster's gcc-8 8.3.0 stands
# in for stock's OpenWrt/CodeSourcery GCC 8.3.0 (2021.08): the documented approximation.
#   klipper/toolchain/cython_build.sh <source.py>             ->  ~/.cache/k2-open/cython/<name>.cpython-39.so
#   klipper/toolchain/cython_build.sh <dir/file.pyx> <module> ->  ~/.cache/k2-open/cython/<module>.cpython-39.so
# A .py source is laid out as klippy/extras/<name>.py next to an extras/__init__.py, so the module
# is named extras.<name> and its tracebacks name klippy/extras/<name>.py, as stock's do.
# A .pyx source is laid out as klippy/<dir>/<file>.pyx, compiled as C++ under the module name
# given (stock's mymodule/move.pyx is module mymovie), and its tracebacks name that path.
set -euo pipefail
REPO=$(realpath "$(dirname "$0")/../..")
SRC=$(realpath "$1")
CACHE=${K2_CACHE:-$HOME/.cache/k2-open}/cython
. "$REPO/tests/harness/rootfs.sh"
IMAGE=localhost/k2-cython-buster
# stock's extension CFLAGS, plus the arch its .ARM.attributes record (Tag_CPU_name 7VE, NEON, ARM code)
CFLAGS='-Wno-unused-result -Wsign-compare -DNDEBUG -Os -pipe -fno-caller-saves -fno-plt -mfloat-abi=hard -Wformat -Werror=format-security -D_FORTIFY_SOURCE=2 -fno-inline -fPIC -marm -march=armv7ve -mfpu=neon'

cd "$CACHE/src"
sha256sum -c --quiet <<'EOF'
e57acb89bd55943c8d8bf813763d20b9099cc7165c0f16b707631a7654be9cad  Cython-0.29.21.tar.gz
2cd94b20670e4159c6d9ab57f91dbf255b97d8c1a1451d1c35f4ec1968adf971  Python-3.9.12.tar.xz
EOF
[ -d Cython-0.29.21 ] || tar xzf Cython-0.29.21.tar.gz
[ -d Python-3.9.12 ] || tar xJf Python-3.9.12.tar.xz Python-3.9.12/Include Python-3.9.12/pyconfig.h.in
[ -f pyconfig.h ] || "$REPO/tests/harness/run.sh" "$REPO/klipper/toolchain/cython/pyconfig.py" \
  /cache/cython/src/Python-3.9.12/pyconfig.h.in > pyconfig.h
podman image exists $IMAGE || podman build --arch arm -t $IMAGE "$REPO/klipper/toolchain/cython"

case "$SRC" in
*.py)
  NAME=$(basename "$SRC" .py)
  podman run --rm --network none -v "$CACHE":/cache -v "$SRC":/src.py:ro -v "$ROOTFS":/rootfs:ro $IMAGE \
    sh -euc "mkdir -p /build/klippy/extras && cd /build && touch klippy/extras/__init__.py
      cp /src.py klippy/extras/$NAME.py
      python3 /cache/src/Cython-0.29.21/cython.py -2 klippy/extras/$NAME.py -o /cache/$NAME.c
      gcc-8 $CFLAGS -I/cache/src -I/cache/src/Python-3.9.12/Include -c /cache/$NAME.c -o $NAME.o
      gcc-8 -shared -Wl,-z,now -Wl,-z,relro $NAME.o -L/rootfs/usr/lib -lrt -lpthread \
        -l:libpython3.9.so.1.0 -o /cache/$NAME.cpython-39.so
      glibc=\$(objdump -T /cache/$NAME.cpython-39.so | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
      test \"\$(printf '%s\\n' \$glibc GLIBC_2.28 | sort -V | tail -1)\" = GLIBC_2.28
      echo /cache/$NAME.cpython-39.so needs \$glibc"
  ;;
*.pyx)
  MODULE=$2
  PKG=$(basename "$(dirname "$SRC")")
  FILE=$(basename "$SRC" .pyx)
  # Cython 0.29's command line cannot set the module name; compile_single's full_module_name can,
  # and it keeps the given source path for tracebacks (Cython/Compiler/Main.py, run_pipeline).
  podman run --rm --network none -v "$CACHE":/cache -v "$SRC":/src.pyx:ro -v "$ROOTFS":/rootfs:ro $IMAGE \
    sh -euc "mkdir -p /build/klippy/$PKG && cd /build && cp /src.pyx klippy/$PKG/$FILE.pyx
      python3 -c \"import sys; sys.path.insert(0, '/cache/src/Cython-0.29.21')
from Cython.Compiler.Main import CompilationOptions, compile_single, default_options
r = compile_single('klippy/$PKG/$FILE.pyx', CompilationOptions(default_options, language_level=2, cplus=1), full_module_name='$MODULE')
sys.exit(r.num_errors != 0)\"
      cp klippy/$PKG/$FILE.cpp /cache/$MODULE.cpp
      g++-8 $CFLAGS -I/cache/src -I/cache/src/Python-3.9.12/Include -c klippy/$PKG/$FILE.cpp -o $FILE.o
      # the rootfs libm, so pow and its kin bind the GLIBC_2.29 versions stock's module imports
      g++-8 -shared -Wl,-z,now -Wl,-z,relro $FILE.o /rootfs/lib/libm.so.6 -L/rootfs/usr/lib -lrt -lpthread \
        -l:libpython3.9.so.1.0 -o /cache/$MODULE.cpython-39.so
      glibc=\$(objdump -T /cache/$MODULE.cpython-39.so | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
      test \"\$(printf '%s\\n' \$glibc GLIBC_2.29 | sort -V | tail -1)\" = GLIBC_2.29
      echo /cache/$MODULE.cpython-39.so needs \$glibc"
  ;;
*)
  echo "unsupported source: $SRC" >&2
  exit 1
  ;;
esac
