# Sourced by build.sh and the tests: read_board NAME DIR sets STOCK, STOCK_SHA, CC_EPOCH, DEFCONFIG, VERSION_TIME and
# MUTANT_BYTE from DIR/NAME.board, format version 1: the line "k2-board 1", then each key once as KEY=value. Any other
# content, a missing key or a value outside its pattern is refused with exit status 2; nothing in the file is run.
read_board() {
  local name=${1:-} dir=${2:-} file line key value pat seen=' '
  case $name in '' | *[!a-z0-9_]*) printf 'board: bad board name %q\n' "$name" >&2; return 2 ;; esac
  file=$dir/$name.board
  [ -f "$file" ] && [ ! -L "$file" ] || { printf 'board: %q is not a regular file\n' "$file" >&2; return 2; }
  [ "$(wc -c < "$file")" -le 4096 ] || { printf 'board: %q is larger than 4096 B\n' "$file" >&2; return 2; }
  {
    if ! IFS= read -r line || [ "$line" != 'k2-board 1' ]; then
      printf "board: %q: the first line is not 'k2-board 1'\n" "$file" >&2
      return 2
    fi
    while IFS= read -r line || [ -n "$line" ]; do
      key=${line%%=*}
      value=${line#*=}
      case $key in
        STOCK) pat='^fw/F[0-9]{3}/[A-Za-z0-9_.-]+\.bin$' ;;
        STOCK_SHA) pat='^[0-9a-f]{64}$' ;;
        CC_EPOCH) pat='^[0-9]{1,10}$' ;;
        DEFCONFIG) pat='^[A-Za-z0-9_]+_defconfig$' ;;
        VERSION_TIME) pat='^[0-9]{8}_[0-9]{6}$' ;;
        MUTANT_BYTE) pat='^[1-9][0-9]{0,8}$' ;;
        *) printf 'board: %q: unknown line %q\n' "$file" "$line" >&2; return 2 ;;
      esac
      if [ "$key" = "$line" ] || ! [[ $value =~ $pat ]]; then
        printf 'board: %q: %s is not %s\n' "$file" "$key" "$pat" >&2
        return 2
      fi
      case $seen in *" $key "*) printf 'board: %q: %s given twice\n' "$file" "$key" >&2; return 2 ;; esac
      seen="$seen$key "
      printf -v "$key" '%s' "$value"
    done
  } < "$file"
  for key in STOCK STOCK_SHA CC_EPOCH DEFCONFIG VERSION_TIME MUTANT_BYTE; do
    case $seen in *" $key "*) ;; *) printf 'board: %q: %s is missing\n' "$file" "$key" >&2; return 2 ;; esac
  done
}
