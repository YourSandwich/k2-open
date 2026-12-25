# Sourced by tests/master_server/build.sh: pictures, fonts, texts and passwords come out of the user's image.
need_headers "$HEADERS" tests/display_server/headers.sh
python3 -I tests/display_server/stock_data.py "$ROOTFS" programs/display_server/stock_data.tsv "$OUT" > /dev/null
