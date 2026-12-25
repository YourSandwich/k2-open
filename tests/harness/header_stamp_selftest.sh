#!/bin/bash
# Selftest of header_stamp.sh in a made-up repository: fresh headers pass; without a stamp, with a changed script, a changed patch, a run
# cut off or a missing second part the build ends with exit 2 and names the script. Objects of other headers go, whatever their time.
# Then every build of this repository that takes library headers is started with a folder without stamps: each has to refuse before
# its first container.
# usage: tests/harness/header_stamp_selftest.sh SCRATCH
set -euo pipefail
[ $# = 1 ] || { sed -n '6s/^# //p' "$0" >&2; exit 2; }
S=$(realpath -m -- "$1")
[ -z "$(ls -A -- "$S" 2> /dev/null)" ] || { echo "$S is not empty" >&2; exit 2; }
cd "$(dirname -- "$0")/../.."
repo=$S/repo dir=$S/headers failed=0
mkdir -p "$repo/tests/harness" "$repo/tests/lib" "$dir" "$S/out"
cp tests/harness/header_stamp.sh "$repo/tests/harness/"
cat > "$repo/tests/lib/headers.sh" <<'H'
#!/bin/bash
set -euo pipefail
. "$(dirname "$0")/../harness/header_stamp.sh"
headers_start "$1" tests/lib/headers.sh
echo "int version;" > "$1/library.h"
[ "${2:-}" != stop ] || exit 1
if [ "${2:-}" = more ]; then headers_done "$1" tests/lib/headers.sh:more; fi
headers_done "$1" tests/lib/headers.sh tests/lib/creality.patch
H
chmod +x "$repo/tests/lib/headers.sh"
echo one > "$repo/tests/lib/creality.patch"
cat > "$repo/build.sh" <<'B'
#!/bin/bash
set -euo pipefail
. "$(dirname "$0")/tests/harness/header_stamp.sh"
need_headers "$1" "${@:3}"
drop_old_objects "$2" "$1" "${@:3}"
echo "kept: $(cd "$2" && echo *.o)"
B
told() { # NAME WANTED_EXIT WANTED_TEXT [SCRIPT...]: the build says so
  local name=$1 want=$2 text=$3 rc=0 said
  shift 3
  [ $# -gt 0 ] || set -- tests/lib/headers.sh
  said=$(bash "$repo/build.sh" "$dir" "$S/out" "$@" 2>&1) || rc=$?
  if [ "$rc" = "$want" ] && [[ $said == *"$text"* ]] && [ "$(wc -l <<< "$said")" = 1 ]; then
    echo "$name: as wanted ($said)"
  else
    echo "$name: exit $rc, want $want with '$text': $said"
    failed=1
  fi
}
fetch() { "$repo/tests/lib/headers.sh" "$dir" "$@"; }
run_it="run tests/lib/headers.sh $dir"

told missing 2 "$run_it"
fetch
touch "$S/out/first.o"
told objects_of_unknown_headers 0 'kept: *.o'
touch "$S/out/first.o"
told fresh 0 'kept: first.o'
fetch
touch -d '2037-01-01' "$S/out/first.o" # newer than the headers, and still made before them
told objects_of_an_earlier_run 0 'kept: *.o'
echo two > "$repo/tests/lib/creality.patch"
told changed_patch 2 "$run_it"
fetch
told patch_fetched 0 kept
echo '# another line' >> "$repo/tests/lib/headers.sh"
told changed_script 2 "$run_it"
fetch
! fetch stop || failed=1
told cut_off 2 "$run_it"
fetch
told second_part_missing 2 "$run_it more" tests/lib/headers.sh tests/lib/headers.sh:more
fetch more
told second_part 0 kept tests/lib/headers.sh tests/lib/headers.sh:more

# A podman that knows every image and starts nothing.
mkdir -p "$S/bin" "$S/none"
printf '#!/bin/sh\n[ "$1" = image ] || { echo "a container was started" >&2; exit 99; }\n' > "$S/bin/podman"
chmod +x "$S/bin/podman"
refuses() { # BUILD ARGUMENT...
  local rc=0 said
  said=$(PATH=$S/bin:$PATH K2_MS_HEADERS=$S/none "$@" 2>&1 > /dev/null) || rc=$?
  if [ "$rc" = 2 ] && [[ $said == *"$S/none do not come from today's "*headers.sh:\ run* ]]; then
    echo "$1: refuses"
  else
    echo "$*: exit $rc: $said"
    failed=1
  fi
}
known=()
while IFS= read -r build; do
  known+=("$build")
  case $build in
    tests/master_server/build.sh) refuses "$build" "$S/o" programs/master_server/utils/base64.c ;;
    programs/services/build.sh) refuses "$build" mdns "$S/o" ;;
    programs/camera/build.sh) refuses "$build" libshm "$S/o" ;;
    programs/ai/build.sh) refuses "$build" detection "$S/o" ;;
    *) refuses "$build" "$S/o" ;;
  esac
done < <(git ls-files -z 'programs/*build.sh' tests/master_server/build.sh | xargs -0 grep -lE 'K2_MS_HEADERS|tests/master_server/build\.sh')
[ ${#known[@]} -ge 9 ] || { echo "only ${#known[@]} builds found that take library headers"; failed=1; }

# The headers of a single program: the stamp of the others is there, its own is not.
. tests/harness/header_stamp.sh
own() { # SCRIPT SOURCE: with every stamp but SCRIPT's
  local script part=${1#"${1%:*}"} rc=0 said
  rm -rf -- "${S:?}/some"
  mkdir "$S/some"
  for script in tests/master_server/headers.sh{,:calc_psd} tests/{display_server,ai}/headers.sh tests/ai/ncnn.sh programs/camera/headers.sh; do
    [ "$script" = "$1" ] || headers_done "$S/some" "$script"
  done
  said=$(PATH=$S/bin:$PATH K2_MS_HEADERS=$S/some K2_MS_PROGRAM=${3:-} tests/master_server/build.sh "$S/o" "$2" 2>&1 > /dev/null) || rc=$?
  if [ "$rc" = 2 ] && [[ $said == *"run ${1%:*} $S/some${part:+ ${part#:}}" ]]; then echo "$2: refuses without $1"; else echo "$2 without $1: exit $rc: $said"; failed=1; fi
}
own tests/display_server/headers.sh programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c display-server
own tests/ai/headers.sh programs/ai/detection/detection.cpp detection
own tests/ai/ncnn.sh programs/ai/detection/detection.cpp detection
own programs/camera/headers.sh programs/camera/webrtc/webrtc_video.cpp webrtc
own tests/master_server/headers.sh:calc_psd "$(git ls-files 'programs/services/calc_psd/*.cpp' | head -n 1)" calc_psd

# A script that sources a prepare.sh gives it need_headers.
while IFS= read -r script; do
  grep -q '^\. tests/harness/header_stamp\.sh$' "$script" || { echo "$script sources a prepare.sh without header_stamp.sh"; failed=1; }
done < <(git ls-files -z '*.sh' | xargs -0 grep -lE '(^|[ ;])\. [^#]*prepare\.sh')

# Each patch that a headers script applies is in its stamp.
for script in tests/master_server/headers.sh tests/display_server/headers.sh tests/ai/headers.sh programs/camera/headers.sh; do
  while IFS= read -r patch; do
    command grep -qE "^ *headers_done .*[/ ]$patch( |\$)" "$script" || { echo "$script applies $patch and does not name it in its stamp"; failed=1; }
  done < <(command grep -v headers_done "$script" | command grep -oE '[A-Za-z0-9_]+\.patch' | sort -u)
done
exit "$failed"
