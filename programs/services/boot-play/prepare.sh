# Sourced by tests/master_server/build.sh. A message of jpeg_wrapper.c names its file, with its place on stock's build machine.
built_in=$(command grep -aom1 '/[[:graph:]]*/jpeg_wrapper.c' "$ROOTFS/sbin/boot-play")
