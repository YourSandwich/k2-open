#!/bin/bash
# Build libi2c_shim.so for the stock rootfs: rustc for armv7, linked by gcc-8 against glibc 2.28
# in the pinned buster image (klipper/toolchain/chelper/Containerfile).
# usage: tests/emulator/i2c_shim/build.sh [out_dir]
set -e
here=$(dirname "$(realpath "$0")")
out=$(realpath -m "${1:-$HOME/.cache/k2-open/boot/i2c_shim}")
CARGO_TARGET_DIR=$out cargo build --release --locked --manifest-path "$here/Cargo.toml" --target armv7-unknown-linux-gnueabihf
podman run --rm --arch arm --network none -v "$out":/out localhost/k2-chelper-buster \
  gcc -shared -o /out/libi2c_shim.so -Wl,--whole-archive /out/armv7-unknown-linux-gnueabihf/release/libi2c_shim.a \
  -Wl,--no-whole-archive -lgcc_s -lutil -lrt -lpthread -lm -ldl -lc
