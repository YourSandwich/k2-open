# Sourced by tests/master_server/build.sh. Assertions in Allwinner's header name its place on stock's build machine.
built_in=$(LC_ALL=C command grep -aoE '/[!-~]+/sc_interface\.h' "$ROOTFS/usr/bin/ai_capture" | sed -n '1s|sc_interface\.h$||p')
[ -n "$built_in" ] || { echo "$ROOTFS/usr/bin/ai_capture names no sc_interface.h" >&2; exit 2; }
if [[ $program == webrtc* ]]; then # their libpeer was built by full paths
  need_headers "$HEADERS" programs/camera/headers.sh
  built_in=$(LC_ALL=C command grep -aoE '/[!-~]+/src/peer_connection\.c' "$ROOTFS/usr/bin/$program" | sed -n '1s|peer_connection\.c$||p')
  [ -n "$built_in" ] || { echo "$ROOTFS/usr/bin/$program names no peer_connection.c" >&2; exit 2; }
  [ "$program" != webrtc ] || python3 -I tests/display_server/stock_data.py "$ROOTFS" programs/camera/webrtc/stock_data.tsv "$OUT" > /dev/null
fi
