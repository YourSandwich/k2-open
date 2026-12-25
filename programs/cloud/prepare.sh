# Sourced by tests/master_server/build.sh: server names and keys come out of the user's image.
python3 -I tests/display_server/stock_data.py "$ROOTFS" programs/cloud/stock_data.tsv "$OUT" > /dev/null
