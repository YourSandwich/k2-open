#!/bin/bash
# Run a probe inside the stock 1.1.8.0 rootfs (armhf via binfmt) on a throwaway overlay, with
# the interpreter stock launches klippy with (/etc/init.d/klipper), this repo read-only at /repo
# and the build cache (klipper/toolchain/cython_build.sh output) read-only at /cache.
# K2_CHELPER=<c_helper.so> mounts that library over stock's (klipper/chelper/build.sh output).
. "$(dirname "$0")/rootfs.sh"
cache=${K2_CACHE:-$HOME/.cache/k2-open}
mkdir -p -- "$cache" || exit  # podman does not start on a mount whose folder is missing, and on a first run nothing is built
mounts=()
[ -z "$K2_CHELPER" ] || mounts+=(-v "$(realpath "$K2_CHELPER")":/usr/share/klipper/klippy/chelper/c_helper.so:ro)
# K2_PODMAN_NAME=<prefix> names the container <prefix>_<pid of this shell, which exec makes podman's client>, a new name
# each call, so a leftover is found by `podman ps -a --filter name=^<prefix>_`, never by the next call;
# K2_PODMAN_MEMORY=<n>[kmg] caps it with --memory. Unset, the command line is as before.
limits=()
if [ -n "$K2_PODMAN_NAME" ]; then
  [[ $K2_PODMAN_NAME =~ ^[a-z0-9][a-z0-9_.-]{0,40}$ ]] || { echo "K2_PODMAN_NAME is [a-z0-9][a-z0-9_.-]{0,40}" >&2; exit 2; }
  limits+=(--name "${K2_PODMAN_NAME}_$$")
fi
if [ -n "$K2_PODMAN_MEMORY" ]; then
  [[ $K2_PODMAN_MEMORY =~ ^[1-9][0-9]*[kmg]$ ]] || { echo "K2_PODMAN_MEMORY is <n>[kmg]" >&2; exit 2; }
  limits+=(--memory "$K2_PODMAN_MEMORY")
fi
exec podman run --rm "${limits[@]}" --network none -e PYTHONHASHSEED="${K2_HASHSEED:-0}" -v "$(realpath "$1")":/probe.py:ro \
  -v "$(realpath "$(dirname "$0")/../..")":/repo:ro -v "$cache":/cache:ro \
  -w /usr/share/klipper/klippy "${mounts[@]}" \
  --rootfs "$ROOTFS:O" /usr/share/klippy-env/bin/python -B /probe.py "${@:2}"
