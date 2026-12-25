# shellcheck shell=bash
# For the build scripts of this folder: what they fetch from other projects lies in one cache, each file by its sha256. Not in
# `system`, the folder that the pages give the finished system: a kernel built first would leave it there, half full.
downloads=${K2_CACHE:-$HOME/.cache/k2-open}/downloads
fail() { echo "$0: $*" >&2; exit 2; }
# address, sha256, name in the cache
download() {
  if [ ! -f "$downloads/$3" ]; then
    mkdir -p -- "$downloads"
    curl -fsSL -o "$downloads/$3.part" "$1" || fail "cannot fetch $1"
    mv -- "$downloads/$3.part" "$downloads/$3"
  fi
  [ "$(sha256sum < "$downloads/$3")" = "$2  -" ] || fail "$downloads/$3: wrong checksum"
}
# a .tar.* from the cache into a new folder, without its own top folder
unpack() { mkdir -p -- "$2" && tar -xf "$downloads/$1" -C "$2" --no-same-owner --strip-components=1; }
