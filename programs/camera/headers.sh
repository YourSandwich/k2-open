#!/bin/bash
# Fetches what only webrtc needs, at the versions of stock's image, each pinned by sha256, into DIR/webrtc/: headers of glib, libnice, libsrtp,
# libwebsockets and cJSON, httpserver.h, the source of media-server's RTP library, and that of libpeer with Creality's changes.
# Usage: programs/camera/headers.sh [DIR] (default ~/.cache/k2-open/ms_headers, where tests/master_server/headers.sh puts the others)
set -euo pipefail
PATCH=$(realpath "$(dirname "$0")/../../tests/camera/libpeer_creality.patch")
DIR=$(realpath -m "${1:-$HOME/.cache/k2-open/ms_headers}")
TO=$DIR/webrtc
. "$(dirname "$0")/../../tests/harness/header_stamp.sh"
mkdir -p "$DIR/src" "$TO"
headers_start "$DIR" programs/camera/headers.sh
fetch() {
  local file=$DIR/src/$1
  if [ ! -f "$file" ]; then
    curl -fsSL -o "$file.part" "$2"
    mv "$file.part" "$file"
  fi
  echo "$3  $file" | sha256sum -c --quiet -
}
unpack() { # TARBALL FOLDER PATH...: these paths of a tarball below its first folder
  mkdir -p "$TO/$2"
  tar -xzf "$DIR/src/$1" -C "$TO/$2" --strip-components=1 --wildcards "${@:3}"
}
fetch libglib2.0-dev_2.66.4-1_armhf.deb \
  https://snapshot.debian.org/archive/debian/20210110T000000Z/pool/main/g/glib2.0/libglib2.0-dev_2.66.4-1_armhf.deb \
  64751317f76bcf1f5124af81479b36305b19d6b679c963219804d1823590e849
mkdir -p "$TO/glib"
(cd "$TO/glib" && ar x "$DIR/src/libglib2.0-dev_2.66.4-1_armhf.deb" data.tar.xz &&
  tar -xJf data.tar.xz --strip-components=4 ./usr/include/glib-2.0 && tar -xJf data.tar.xz --strip-components=6 --wildcards '*/glibconfig.h' && rm data.tar.xz)
fetch libnice-0.1.18.tar.gz https://github.com/libnice/libnice/archive/refs/tags/0.1.18.tar.gz \
  8bacba53e59ec6d72e9a398835c4df6446d5e0d71b2dabb7a19f6d6c5a72dcbe
unpack libnice-0.1.18.tar.gz libnice '*/agent/*.h'
fetch libsrtp-2.2.0.tar.gz https://github.com/cisco/libsrtp/archive/refs/tags/v2.2.0.tar.gz \
  44fd7497bce78767e96b54a11bca520adb2ad32effd515f04bce602b60a1a50b
unpack libsrtp-2.2.0.tar.gz libsrtp '*/include/srtp.h' '*/include/ekt.h' '*/crypto/include/*.h'
fetch libwebsockets-4.3.2.tar.gz https://github.com/warmcat/libwebsockets/archive/refs/tags/v4.3.2.tar.gz \
  6a85a1bccf25acc7e8e5383e4934c9b32a102880d1e4c37c70b27ae2a42406e1
unpack libwebsockets-4.3.2.tar.gz libwebsockets '*/include/*' '*/cmake/lws_config.h.in'
fetch cJSON-1.7.14.tar.gz https://github.com/DaveGamble/cJSON/archive/refs/tags/v1.7.14.tar.gz \
  fb50a663eefdc76bafa80c82bc045af13b1363e8f45cec8b442007aef6a41343
unpack cJSON-1.7.14.tar.gz cJSON '*/cJSON.h'
fetch httpserver-0b952cc6.tar.gz https://github.com/jeremycw/httpserver.h/archive/0b952cc6825bce2baaba1b4cc724ef2e94758032.tar.gz \
  0eda807f83694812e130c0144ed7b50423de238128b5f34e02ed6b438f312655
unpack httpserver-0b952cc6.tar.gz httpserver '*/httpserver.h'
fetch media-server-19d7d983.tar.gz https://github.com/ireader/media-server/archive/19d7d9831a7b8026434282630e76e87c585efbdb.tar.gz \
  f133df1c3dbe34d6386c0d4b0471d3902c40e4a4bf1f89b6199da174b46a1f86
unpack media-server-19d7d983.tar.gz media-server '*/librtp/include/*' '*/librtp/payload/*' '*/librtp/source/*'
sed -i "s/^static int s_max_packet_size = 1434;/static int s_max_packet_size = 576;/" "$TO/media-server/librtp/payload/rtp-payload.c" # Creality's size
fetch libpeer-7fe28068.tar.gz https://github.com/sepfy/libpeer/archive/7fe28068a71228cbb406b9f9c894208b803d248e.tar.gz \
  ab86809e7935bfdbe5ce1a8aa9cfc60ea1ef227f74965cb82eeb6b719dbffd6f
rm -rf -- "${TO:?}/libpeer"
unpack libpeer-7fe28068.tar.gz libpeer '*/src/*' '*/examples/video_on_demand/*'
sed -i '/^static const gchar \*STUN_ADDR = /d' "$TO/libpeer/src/peer_connection.c"
patch -s -d "$TO/libpeer" -p1 < "$PATCH"
headers_done "$DIR" programs/camera/headers.sh tests/camera/libpeer_creality.patch
echo "headers of webrtc in $TO"
