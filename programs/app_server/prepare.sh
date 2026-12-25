# Sourced by tests/master_server/build.sh: a header with the texts of the AI settings, out of programs/texts/.
python3 -I tests/display_server/stock_data.py "$ROOTFS" programs/app_server/stock_data.tsv "$OUT" > /dev/null
