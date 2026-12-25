# Sourced by tests/master_server/build.sh. OpenCV's error messages name its headers on stock's build machine; the description of a
# spaghetti picture names the network by its MD5.
need_headers "$HEADERS" tests/ai/headers.sh tests/ai/ncnn.sh
library=$ROOTFS/usr/lib/libncnn_yolov5.so
built_in=$(LC_ALL=C command grep -aoE '/[!-~]+/include/opencv4/' "$library" | sed -n '1s|opencv4/$||p')
[ -n "$built_in" ] || { echo "$library names no OpenCV header" >&2; exit 2; }
printf '#define SPAGHETTI_BIN_MD5 "%s"\n' "$(md5sum < "$ROOTFS/usr/lib/yolov5/spaghetti.bin" | cut -d' ' -f1)" > "$OUT/spaghetti_md5.h"
