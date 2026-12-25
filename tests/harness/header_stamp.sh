# shellcheck shell=bash
# Sourced by the scripts that fetch the libraries' headers and by the builds that use them. Such a script leaves a stamp in the folder
# when it is through: the sums of its own text and of its patches, and the time. With headers of another text a build makes another
# program and does not say so; need_headers stops it.
# SCRIPT is the script's path in the repository, with ":calc_psd" behind it for what it fetches only with that word.
header_root=$(realpath -- "$(dirname -- "${BASH_SOURCE[0]}")/../..")

header_stamp() { # DIR SCRIPT: where the stamp lies
  echo "$1/stamps/${2//[\/:]/_}"
}

headers_start() { # DIR SCRIPT: before the first change in the folder, so that a run cut off leaves no stamp
  rm -f -- "$(header_stamp "$1" "$2")"
}

headers_done() { # DIR SCRIPT [PATCH...]
  local stamp
  stamp=$(header_stamp "$1" "$2")
  mkdir -p -- "$1/stamps"
  { date '+# %F %T.%N' && (cd -- "$header_root" && sha256sum -- "${2%:*}" "${@:3}"); } > "$stamp.part"
  mv -- "$stamp.part" "$stamp"
}

headers_fit() { # DIR SCRIPT: is the stamp there, and are the script and its patches still the same?
  (cd -- "$header_root" && sha256sum --check --status -- "$(header_stamp "$1" "$2")" 2> /dev/null)
}

need_headers() { # DIR SCRIPT...: ends the build, naming the script to run
  local script part
  for script in "${@:2}"; do
    part=${script#"${script%:*}"}
    headers_fit "$1" "$script" || { echo "the library headers in $1 do not come from today's ${script%:*}: run ${script%:*} $1${part:+ ${part#:}}" >&2; exit 2; }
  done
}

drop_old_objects() { # FOLDER DIR SCRIPT...: deletes the objects in FOLDER unless these very headers made them
  local folder=$1 dir=$2 script stamps=()
  for script in "${@:3}"; do stamps+=("$(header_stamp "$dir" "$script")"); done
  mkdir -p -- "$folder"
  ! cat -- "${stamps[@]}" | cmp -s - "$folder/headers" || return 0
  find "$folder" -name '*.o' -delete
  cat -- "${stamps[@]}" > "$folder/headers"
}
