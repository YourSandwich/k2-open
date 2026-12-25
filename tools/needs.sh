# shellcheck shell=bash
# Sourced by build.sh: ends the build before it begins when this PC lacks something that the builds use.
need_tools() { # TOOL...: these besides what the Klipper part needs
  local missing=() tool target=armv7-unknown-linux-gnueabihf
  for tool in podman curl git cpio unsquashfs patch bzip2 xz cargo rustc "$@"; do
    command -v "$tool" > /dev/null || missing+=("$tool")
  done
  [ -e /proc/sys/fs/binfmt_misc/qemu-arm ] || missing+=("qemu-arm-static, registered for ARM programs")
  [ -d "$(rustc --print target-libdir --target $target 2> /dev/null)" ] || missing+=("the Rust target (rustup target add $target)")
  [ ${#missing[@]} = 0 ] || { printf 'build.sh needs %s\n' "${missing[@]}" >&2; exit 2; }
}
