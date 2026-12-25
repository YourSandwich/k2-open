# Sourced by the scripts that need Creality's image: ROOTFS is its unpacked root filesystem, K2_ROOTFS if that is set.
ROOTFS=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}
[ -d "$ROOTFS" ] || { echo "no stock image in $ROOTFS: tools/stock_image.sh fetches it" >&2; exit 2; }
