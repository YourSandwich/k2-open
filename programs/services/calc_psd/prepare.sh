# Sourced by tests/master_server/build.sh. NumCpp's errors name their file, with its place on stock's build machine.
need_headers "$HEADERS" tests/master_server/headers.sh:calc_psd
built_in=$(command grep -aom1 '/[[:graph:]]*/include/NumCpp/Functions/mean.hpp' "$ROOTFS/usr/bin/calc_psd")
built_in=${built_in%/NumCpp/Functions/mean.hpp}
