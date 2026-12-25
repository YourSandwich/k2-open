#!/bin/bash
# Fetch the third-party headers master-server parts compile against, at the unit's library versions, into
# DIR/<library>/ from upstream tags pinned by sha256; the evidence for each version is in programs/master_server/README.md.
# Usage: tests/master_server/headers.sh [DIR [calc_psd]] (default ~/.cache/k2-open/ms_headers); calc_psd adds what only
# programs/services/calc_psd needs, of which Boost alone is a download of 117 MB
set -euo pipefail
. "$(dirname "$0")/../harness/header_stamp.sh"
DIR=$(realpath -m "${1:-$HOME/.cache/k2-open/ms_headers}")
mkdir -p "$DIR/src"
headers_start "$DIR" tests/master_server/headers.sh
fetch() {
  local tarball=$DIR/src/$1
  if [ ! -f "$tarball" ]; then
    curl -fsSL -o "$tarball.part" "$2"
    mv "$tarball.part" "$tarball"
  fi
  echo "$3  $tarball" | sha256sum -c --quiet -
}
tag=json-c-0.15-20200726
fetch "$tag.tar.gz" "https://github.com/json-c/json-c/archive/refs/tags/$tag.tar.gz" \
  4ba9a090a42cf1e12b84c64e4464bb6fb893666841d5843cc5bef90774028882
mkdir -p "$DIR/json-c"
for h in arraylist.h debug.h json.h json_c_version.h json_inttypes.h json_object.h json_object_iterator.h \
         json_pointer.h json_tokener.h json_types.h json_util.h json_visit.h linkhash.h printbuf.h; do
  tar -xzOf "$DIR/src/$tag.tar.gz" "json-c-$tag/$h" > "$DIR/json-c/$h"
done
printf '#ifndef JSON_C_HAVE_INTTYPES_H\n#define JSON_C_HAVE_INTTYPES_H 1\n#endif\n' > "$DIR/json-c/json_config.h"
fetch protobuf-c-v1.3.3.tar.gz https://github.com/protobuf-c/protobuf-c/archive/refs/tags/v1.3.3.tar.gz \
  8515da8b84ea36768ae69a52f9ede8d718936d6058077265b6e458cfc55f8bdb
mkdir -p "$DIR/protobuf-c"
tar -xzOf "$DIR/src/protobuf-c-v1.3.3.tar.gz" protobuf-c-1.3.3/protobuf-c/protobuf-c.h > "$DIR/protobuf-c/protobuf-c.h"
fetch libjpeg-turbo-2.1.1.tar.gz https://github.com/libjpeg-turbo/libjpeg-turbo/archive/refs/tags/2.1.1.tar.gz \
  20e9cd3e5f517950dfb7a300ad344543d88719c254407ffb5ad88d891bf701c4
mkdir -p "$DIR/libjpeg"
for h in jpeglib.h jmorecfg.h; do
  tar -xzOf "$DIR/src/libjpeg-turbo-2.1.1.tar.gz" "libjpeg-turbo-2.1.1/$h" > "$DIR/libjpeg/$h"
done
tar -xzOf "$DIR/src/libjpeg-turbo-2.1.1.tar.gz" libjpeg-turbo-2.1.1/jconfig.h.in |
  sed -e 's/@JPEG_LIB_VERSION@/62/' -e 's/@VERSION@/2.1.1/' -e 's/@LIBJPEG_TURBO_VERSION_NUMBER@/2001001/' \
    -e 's/@BITS_IN_JSAMPLE@/8/' \
    -e 's/^#cmakedefine \([CD]_ARITH_CODING_SUPPORTED\|MEM_SRCDST_SUPPORTED\|WITH_SIMD\|HAVE_[A-Z_]*\) 1$/#define \1 1/' \
    -e 's|^#cmakedefine \([A-Z_]*\) 1$|/* #undef \1 */|' > "$DIR/libjpeg/jconfig.h"
fetch libpng-v1.6.37.tar.gz https://github.com/glennrp/libpng/archive/refs/tags/v1.6.37.tar.gz \
  ca74a0dace179a8422187671aee97dd3892b53e168627145271cad5b5ac81307
mkdir -p "$DIR/libpng"
for h in png.h pngconf.h; do
  tar -xzOf "$DIR/src/libpng-v1.6.37.tar.gz" "libpng-1.6.37/$h" > "$DIR/libpng/$h"
done
tar -xzOf "$DIR/src/libpng-v1.6.37.tar.gz" libpng-1.6.37/scripts/pnglibconf.h.prebuilt > "$DIR/libpng/pnglibconf.h"
fetch openssl-OpenSSL_1_1_1n.tar.gz https://github.com/openssl/openssl/archive/refs/tags/OpenSSL_1_1_1n.tar.gz \
  6b2d2440ced8c802aaa61475919f0870ec556694c466ebea460e35ea2b14839e
mkdir -p "$DIR/openssl"
tar -xzf "$DIR/src/openssl-OpenSSL_1_1_1n.tar.gz" -C "$DIR/openssl" --strip-components=3 openssl-OpenSSL_1_1_1n/include/openssl
# what OpenSSL's Configure makes of the template for 32-bit ARM Linux: no option of its own, bn's words have 32 bits
sed -e '/^{- if (@{$config/,/^-}$/d' -e 's/{- join.*-}/written by headers.sh/' -e 's/{- $target{unistd} -}/<unistd.h>/' \
  -e 's/{- $config{\(b32\|bn_ll\)} *? "\(# *define\)".*-}/\2/' -e 's/{- $config{[a-z_0-9]*}.*"\(# *undef\)" -}/\1/' \
  -e 's/{- $config{rc4_int} -}/unsigned int/' "$DIR/openssl/opensslconf.h.in" > "$DIR/openssl/opensslconf.h"
fetch mINI-0.9.14.tar.gz https://github.com/metayeti/mINI/archive/refs/tags/0.9.14.tar.gz \
  e9cdba30e2c9f43d72dc3e3460507be439b5bcb35933e06f0969c775d4ff12ab
mkdir -p "$DIR/mini"
tar -xzOf "$DIR/src/mINI-0.9.14.tar.gz" mINI-0.9.14/src/mini/ini.h > "$DIR/src/mINI-0.9.14-ini.h"
patch -s -o "$DIR/mini/ini.h" "$DIR/src/mINI-0.9.14-ini.h" "$(dirname "$0")/mini_creality.patch"
fetch jsoncpp-1.9.4.tar.gz https://github.com/open-source-parsers/jsoncpp/archive/refs/tags/1.9.4.tar.gz \
  e34a628a8142643b976c7233ef381457efad79468c67cb1ae0b83a33d7493999
mkdir -p "$DIR/json"
for h in allocator.h assertions.h config.h forwards.h json.h json_features.h reader.h value.h version.h writer.h; do
  tar -xzOf "$DIR/src/jsoncpp-1.9.4.tar.gz" "jsoncpp-1.9.4/include/json/$h" > "$DIR/json/$h"
done
fetch libubox-b14c4688.tar.gz https://github.com/openwrt/libubox/archive/b14c4688612c05c78ce984d7bde633bce8703b1e.tar.gz \
  54512c69e860fc79b667f3d465c07562b3f7ca0cc7cc533b90cca5297129ccea
mkdir -p "$DIR/libubox"
for h in avl.h blob.h blobmsg.h blobmsg_json.h list.h uloop.h ulog.h utils.h; do
  tar -xzOf "$DIR/src/libubox-b14c4688.tar.gz" "libubox-b14c4688612c05c78ce984d7bde633bce8703b1e/$h" > "$DIR/libubox/$h"
done
fetch ubus-4fc532c8.tar.gz https://github.com/openwrt/ubus/archive/4fc532c8a55ba8217ad67d7fd47c5eb9a8aba044.tar.gz \
  ce2d9db189b3c1c52cf5afe4b424460afb63e00ae41f903fa0023b5009aedb4a
mkdir -p "$DIR/libubus"
for h in libubus.h ubus_common.h ubusmsg.h; do
  tar -xzOf "$DIR/src/ubus-4fc532c8.tar.gz" "ubus-4fc532c8a55ba8217ad67d7fd47c5eb9a8aba044/$h" > "$DIR/libubus/$h"
done
fetch mdns-1.4.2.tar.gz https://github.com/mjansson/mdns/archive/refs/tags/1.4.2.tar.gz \
  c69cfdebe28a489c85f33744f7811c40572a9769a81cd57ecc09ef95802347f2
mkdir -p "$DIR/mdns"
tar -xzOf "$DIR/src/mdns-1.4.2.tar.gz" mdns-1.4.2/mdns.h > "$DIR/mdns/mdns.h"
fetch curl-7_82_0.tar.gz https://github.com/curl/curl/archive/refs/tags/curl-7_82_0.tar.gz \
  a6a4485622871c2111ab9345e813935a230bd564eabe768be3950b39a66b44b3
mkdir -p "$DIR/curl"
tar -xzf "$DIR/src/curl-7_82_0.tar.gz" -C "$DIR/curl" --strip-components=3 --wildcards 'curl-curl-7_82_0/include/curl/*.h'
fetch paho.mqtt.c-1.3.1.tar.gz https://github.com/eclipse/paho.mqtt.c/archive/refs/tags/v1.3.1.tar.gz \
  7b4eed66ae3df3613629139c0df28b16abfa4e0927bd17360027d936784aa55e
mkdir -p "$DIR/paho"
tar -xzf "$DIR/src/paho.mqtt.c-1.3.1.tar.gz" -C "$DIR/paho" --strip-components=2 --wildcards 'paho.mqtt.c-1.3.1/src/MQTT*.h'
# GCC's 64-bit division and sums of doubles, which stock's boot-play and display-server have linked in; the empty files stand for headers of GCC's own build.
mkdir -p "$DIR/gcc"
while read -r file sum; do
  fetch "gcc-8.3.0-${file##*/}" "https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-8.3.0/$file" "$sum"
  cp "$DIR/src/gcc-8.3.0-${file##*/}" "$DIR/gcc/${file##*/}"
done <<'EOF'
libgcc/libgcc2.c 778a65e9c9a716868afb27c906859bb0cbe21e447ecb9fa15f044093c9f246c0
libgcc/libgcc2.h 4b23c9ee9630dac93172824910a183e43331429cf0b38db1a14cc9f2e8d174fb
include/longlong.h 01ae4e4e2e35b91cd979b0fd6bacf1bcaa3c440070fa21b666b5e3887165d688
libgcc/config/arm/lib1funcs.S 46ec4c074762ff7de01aad8718896cc65bb79014c660316581b36bbe1184b09a
libgcc/config/arm/bpabi.S 19867a92f00f3e20516ff1b3c9ed552795ace2990a6f0a53ce65691a0d8e0ad0
libgcc/config/arm/bpabi-lib.h f7c7c05a64021d259eea5882a558a3c6e5c57580f79d442e0ab3f4ea3c4968eb
libgcc/config/arm/ieee754-df.S e6b129697b5a05fd1a06efed2ad9fede01261622fc544a798daaaa9926c53697
EOF
for h in tconfig.h coretypes.h tm.h ieee754-sf.S; do : > "$DIR/gcc/$h"; done
echo '#include <stddef.h>' > "$DIR/gcc/tsystem.h"
echo '#include "bpabi-lib.h"' > "$DIR/gcc/libgcc_tm.h"
if [ "${2:-}" = calc_psd ]; then
  headers_start "$DIR" tests/master_server/headers.sh:calc_psd
  fetch NumCpp-2.8.0.tar.gz https://github.com/dpilger26/NumCpp/archive/refs/tags/Version_2.8.0.tar.gz \
    3868cf24b0981d5b5bfeaea65719f541f82d331ef7b79ba0d73cedb4dc7ddd47
  mkdir -p "$DIR/numcpp"
  tar -xzf "$DIR/src/NumCpp-2.8.0.tar.gz" -C "$DIR/numcpp" --strip-components=2 NumCpp-Version_2.8.0/include
  fetch kissfft-8f47a67f.tar.gz https://github.com/mborgerding/kissfft/archive/8f47a67f595a6641c566087bf5277034be64f24d.tar.gz \
    93cfa11a344ad552472f7d93c228d55969ac586275692d73d5e7ce73a69b047f
  mkdir -p "$DIR/kissfft"
  for h in kiss_fft.h kiss_fftr.h; do
    tar -xzOf "$DIR/src/kissfft-8f47a67f.tar.gz" "kissfft-8f47a67f595a6641c566087bf5277034be64f24d/$h" > "$DIR/kissfft/$h"
  done
  fetch boost_1_75_0.tar.bz2 https://archives.boost.io/release/1.75.0/source/boost_1_75_0.tar.bz2 \
    953db31e016db7bb207f11432bef7df100516eeb746843fa0486a222e3fd49cb
  tar -xjf "$DIR/src/boost_1_75_0.tar.bz2" -C "$DIR" boost_1_75_0/boost
  headers_done "$DIR" tests/master_server/headers.sh:calc_psd
fi
fetch libhv-1.3.3.tar.gz https://github.com/ithewei/libhv/archive/refs/tags/v1.3.3.tar.gz \
  dfeae857eb5d167820d0800161b6c4199d1f771c05a04e6dd0adc22ed3fd19ae
mkdir -p "$DIR/hvnew"
# the folder libhv's own "make install" fills, under the name stock's image gives it
tar -xzOf "$DIR/src/libhv-1.3.3.tar.gz" libhv-1.3.3/cmake/vars.cmake | sed -n 's|^ *\([a-z0-9]*/[A-Za-z0-9_/]*\.hp*\))*$|\1|p' |
  while IFS= read -r h; do tar -xzOf "$DIR/src/libhv-1.3.3.tar.gz" "libhv-1.3.3/$h" > "$DIR/hvnew/${h##*/}"; done
for h in hconfig.h hexport.h; do tar -xzOf "$DIR/src/libhv-1.3.3.tar.gz" "libhv-1.3.3/$h" > "$DIR/hvnew/$h"; done
fetch jwt-cpp-0.7.0-rc.0.tar.gz https://github.com/Thalhammer/jwt-cpp/archive/refs/tags/v0.7.0-rc.0.tar.gz \
  a7dcd470a7b5bd4f302f3b721c214e4b44d92eec5e0bd23f23b7b3bce8a9eece
tar -xzf "$DIR/src/jwt-cpp-0.7.0-rc.0.tar.gz" -C "$DIR" --strip-components=2 jwt-cpp-0.7.0-rc.0/include/jwt-cpp jwt-cpp-0.7.0-rc.0/include/picojson
# stock's _parse (web-server 0x7f1ec) has one nop less: no break behind the number's branch, where the switch ends anyway
sed -i '/return _parse_object(ctx, in);$/,/^  in.ungetc();$/{/^    break;$/d}' "$DIR/picojson/picojson.h"
fetch libqrencode-4.1.1.tar.gz https://github.com/fukuchi/libqrencode/archive/refs/tags/v4.1.1.tar.gz \
  5385bc1b8c2f20f3b91d258bf8ccc8cf62023935df2d2676b5b67049f31a049c
tar -xzOf "$DIR/src/libqrencode-4.1.1.tar.gz" libqrencode-4.1.1/qrencode.h > "$DIR/qrencode.h"
fetch libusb-1.0.24.tar.gz https://github.com/libusb/libusb/archive/refs/tags/v1.0.24.tar.gz \
  b7724c272dfc5713dce88ff717efd60f021ca5b7c8e30f08ebb2c42d2eea08ae
tar -xzOf "$DIR/src/libusb-1.0.24.tar.gz" libusb-1.0.24/libusb/libusb.h > "$DIR/libusb.h"
headers_done "$DIR" tests/master_server/headers.sh tests/master_server/mini_creality.patch
echo "headers in $DIR"
