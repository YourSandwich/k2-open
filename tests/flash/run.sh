#!/bin/bash
# Run one command in the stock 1.1.8.0 rootfs with PTY peers at the device paths; see tests/flash/README.md.
# usage: tests/flash/run.sh <new_out_dir> <spec.py> <command> [args ...]
set -e
here=$(dirname "$(realpath "$0")")
# K2_FLASH_SYSTEM=<image>: the plain Linux of linux/ with its own two tools, in place of the stock rootfs
if [ -n "$K2_FLASH_SYSTEM" ]; then
  root=(--platform linux/arm/v7 "$K2_FLASH_SYSTEM")
else
  . "$here/../harness/rootfs.sh"
  root=(--rootfs "$ROOTFS:O")
fi
mkdir "$1" "$1/peer" "$1/strace"
mounts=()
[ -z "$K2_FLASH_TMP" ] || mounts+=(-v "$(realpath "$K2_FLASH_TMP")":/tmp_in:ro)
[ -z "$K2_FLASH_STUB" ] || mounts+=(-v "$(realpath "$K2_FLASH_STUB")":/stub.tsv:ro)
# K2_FLASH_OURS=1: tools/'s Python tools; K2_FLASH_OURS=<dir>: the C builds in <dir> (tools/<tool>/build.sh)
ours=$here/../../tools
[ "${K2_FLASH_OURS:-1}" = 1 ] || ours=$K2_FLASH_OURS
[ -z "$K2_FLASH_OURS" ] || mounts+=(-v "$(realpath "$ours")":/tools:ro)
# K2_FLASH_CPUS: weight 1 and 4 GiB without swap, pinned from inside: rootless podman here has no cpuset controller,
# and runc resets an affinity the container would inherit
limits=() pin=()
if [ -n "$K2_FLASH_CPUS" ]; then
  limits=(--cpu-shares 2 -m 4g --memory-swap 4g --cidfile "$1/cidfile")
  pin=(taskset -c "$K2_FLASH_CPUS")
fi
exec podman run --rm "${limits[@]}" --network none -e K2_MODEL -e K2_BOARD -e K2_STRUCT_VER -e K2_FLASH_STRACE \
  -e K2_FLASH_PEER -e K2_FLASH_FWROOT -v "$here":/harness:ro -v "$(realpath "$2")":/spec.py:ro \
  -v "$(realpath "$1")":/out "${mounts[@]}" \
  "${root[@]}" "${pin[@]}" /bin/sh /harness/entry.sh "${@:3}"
