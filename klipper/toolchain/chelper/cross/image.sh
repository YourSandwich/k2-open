# shellcheck shell=bash
# Sourced by the builds, at the repository's root: COMPILER is the image with the cross compiler, COMPILER_ARCH what it runs
# on; it is made at its first use. K2_EMULATED_COMPILER=1 takes the ARM image of klipper/toolchain/chelper, under emulation, instead.
COMPILER=localhost/k2-buster-cross COMPILER_ARCH=amd64 folder=klipper/toolchain/chelper/cross
[ "${K2_EMULATED_COMPILER:-}" != 1 ] || COMPILER=localhost/k2-chelper-buster COMPILER_ARCH=arm folder=klipper/toolchain/chelper
podman image exists "$COMPILER" || podman build --arch "$COMPILER_ARCH" -t "$COMPILER" "$folder" >&2
