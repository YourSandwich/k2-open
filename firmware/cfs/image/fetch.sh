#!/bin/bash
# Fetch what the cfs0 image takes from upstream into a cache, by pinned commit and checksum: RT-Thread 5.0.2 (kernel,
# drivers, shell and the GD32 BSP) and the few LLVM run-time files for double and 64-bit division. GPLv3.
# usage: firmware/cfs/image/fetch.sh CACHE_DIR; exit 0 with CACHE_DIR/rt-thread and CACHE_DIR/llvm checked, else not.
set -euo pipefail
export LC_ALL=C
RTT_URL=https://github.com/RT-Thread/rt-thread
RTT_COMMIT=4fc88fa894269c3eab3389697ff3810d3c786f32
RTT_SHA=05bf5805539ff798faea6314b0e67bbdbb2d1e5f9ec3ec2af8e260ad46482d04
RTT_PATHS=(/LICENSE /src/ /include/ /libcpu/arm/cortex-m4/ /libcpu/arm/common/ /components/finsh/
    /components/drivers/ /components/libc/compilers/common/ /bsp/gd32/arm/libraries/gd32_drivers/
    /bsp/gd32/arm/libraries/GD32F30x_Firmware_Library/CMSIS/
    /bsp/gd32/arm/libraries/GD32F30x_Firmware_Library/GD32F30x_standard_peripheral/Include/
    /bsp/gd32/arm/gd32303e-eval/board/)
LLVM_URL=https://raw.githubusercontent.com/llvm/llvm-project/llvmorg-23.1.5/compiler-rt/lib/builtins

[ $# -eq 1 ] || { echo "usage: $0 CACHE_DIR" >&2; exit 2; }
here=$(cd -- "$(dirname -- "$0")" && pwd)
mkdir -p -- "$1"
cache=$(cd -- "$1" && pwd)

tree_sha() {
    (cd -- "$1" && find . -path ./.git -prune -o -type f -print0 | sort -z | xargs -0 sha256sum) | sha256sum | cut -c1-64
}

rtt=$cache/rt-thread
if [ ! -d "$rtt" ]; then
    part=$(mktemp -d -- "$cache/rt-thread.XXXXXX")
    trap 'rm -rf -- "${part:?}"' EXIT
    git -C "$part" init -q
    git -C "$part" remote add origin "$RTT_URL"
    git -C "$part" config remote.origin.promisor true
    git -C "$part" config remote.origin.partialclonefilter blob:none
    git -C "$part" sparse-checkout set --no-cone "${RTT_PATHS[@]}"
    git -C "$part" fetch -q --depth 1 --filter=blob:none origin "$RTT_COMMIT"
    git -C "$part" checkout -q "$RTT_COMMIT"
    mv -- "$part" "$rtt"
    trap - EXIT
fi
got=$(tree_sha "$rtt")
[ "$got" = "$RTT_SHA" ] || { echo "$0: $rtt is not the pinned RT-Thread tree; remove it to fetch again" >&2; exit 3; }

mkdir -p -- "$cache/llvm/arm"
while read -r _ file; do
    [ -f "$cache/llvm/$file" ] || curl -fsSL --max-time 60 -o "$cache/llvm/$file" "$LLVM_URL/$file"
done < "$here/llvm/sources.sha256"
(cd -- "$cache/llvm" && sha256sum --quiet -c "$here/llvm/sources.sha256")
