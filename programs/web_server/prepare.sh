# Sourced by tests/master_server/build.sh. Assertions in the open headers name their place on stock's build machine.
built_in=$(LC_ALL=C command grep -aoE '/[!-~]+/include/hvnew/json\.hpp' "$ROOTFS/usr/bin/web-server" | sed -n '1s|hvnew/json\.hpp$||p')
[ -n "$built_in" ] || { echo "$ROOTFS/usr/bin/web-server names no json.hpp" >&2; exit 2; }
python3 -I tests/display_server/stock_data.py "$ROOTFS" programs/web_server/stock_data.tsv "$OUT" > /dev/null
