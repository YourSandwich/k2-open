#!/bin/bash
# The GCC runtime's parity in stock cfs6_100_G31 (runtime_parity.py) from the pinned gcc-arm-none-eabi-9-2019-q4-major
# tarball: its thumb/v7e-m/nofp libraries are extracted in podman without network into scratch, removed on exit.
# Usage: firmware/cfs_pro/runtime_parity.sh gcc-arm-none-eabi-9-2019-q4-major-x86_64-linux.tar.bz2 <stock image> [ours .o]...
# Exit: runtime_parity.py's (0 equal and covered, 1 a difference, 2 refused), 3 a step failed.
set -euo pipefail
export LC_ALL=C
TC_SHA=bcd840f839d5bf49279638e9f67890b2ef3a7c9c7a9b25271e83ec4ff41d177a
IMAGE=docker.io/library/ubuntu@sha256:cdb5fd928fced577cfecf12c8966e830fcdf42ee481fb0b91904eeddc2fe5eff

trap 'echo "$0: step failed at line $LINENO" >&2; exit 3' ERR
[ $# -ge 2 ] || { echo "usage: $0 TOOLCHAIN_TARBALL STOCK_IMAGE [OURS_OBJECT]..." >&2; exit 3; }
tarball=$(realpath -- "$1")
here=$(cd -- "$(dirname -- "$0")" && pwd)
echo "$TC_SHA  $tarball" | sha256sum -c --quiet -
mkdir -p "$HOME/.cache"
work=$(mktemp -d "$HOME/.cache/k2-cfs6-runtime-XXXXXX")
trap 'rm -rf -- "${work:?}"' EXIT
bzip2 -dc -- "$tarball" | podman run --rm -i --network none -v "$work:/w" "$IMAGE" \
    tar -x -C /w --wildcards '*/thumb/v7e-m/nofp/libgcc.a' '*/thumb/v7e-m/nofp/crt[in].o' \
    '*/thumb/v7e-m/nofp/libc_nano.a' '*/thumb/v7e-m/nofp/libnosys.a'
rc=0
python3 -I "$here/runtime_parity.py" "$2" "$work/gcc-arm-none-eabi-9-2019-q4-major" "${@:3}" || rc=$?
exit "$rc"
