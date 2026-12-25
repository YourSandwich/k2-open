#!/bin/bash
# Build stock master-server's two protobuf-c units from master_server's reconstructed .proto files, for
# tools/decompile/pbc_proto.py compare. protoc-c 1.3.3 (Containerfile here) runs in each proto's own folder, as the
# header guards stock's units carry show; gcc 8.3.0 armhf links both units, like stock, into a non-PIE executable
# against the rootfs libprotobuf-c.so.
#   tests/protobuf/build.sh  ->  ~/.cache/k2-open/protobuf/{gen/<dir>/<name>.pb-c.{c,h},pbc_check}
set -euo pipefail
REPO=$(realpath "$(dirname "$0")/../..")
OUT=${K2_CACHE:-$HOME/.cache/k2-open}/protobuf
. "$REPO/tests/harness/rootfs.sh"
PROTOC=localhost/k2-protoc-c
CC=localhost/k2-chelper-buster
UNITS='Base/Proto/MasterServer SystemProto/SystemServer'
# stock's master-server code is -O0 (prologues spill every argument); ABI flags as stock's .ARM.attributes
CFLAGS='-O0 -marm -march=armv7ve -mfpu=neon -mfloat-abi=hard'

podman image exists $PROTOC || podman build --arch amd64 -t $PROTOC "$REPO/tests/protobuf"
# --cgroups=split: the containers live under the caller's cgroup, so a scope's MemoryMax and stop reach them
rm -rf -- "${OUT:?}/gen"
mkdir -p "$OUT/gen"
podman run --rm --network none --cgroups=split -v "$REPO/programs/master_server":/in:ro -v "$OUT":/out $PROTOC sh -euc "
  for u in $UNITS; do
    d=\$(dirname \$u); mkdir -p /out/gen/\$d
    cd /in/\$d && protoc-c --c_out=/out/gen/\$d \$(basename \$u).proto
  done
  cp -r /usr/local/include/protobuf-c /out/gen/"
podman run --rm --network none --cgroups=split -v "$OUT":/out -v "$ROOTFS":/rootfs:ro $CC sh -euc "
  cd /out/gen
  for u in $UNITS; do gcc-8 $CFLAGS -I. -c \$u.pb-c.c -o \$u.pb-c.o; done
  gcc-8 -no-pie -nostdlib -Wl,-e,0 -o /out/pbc_check \$(for u in $UNITS; do printf '%s.pb-c.o ' \$u; done) \
    /rootfs/usr/lib/libprotobuf-c.so /rootfs/lib/libc.so.6"
echo "$OUT/pbc_check"
