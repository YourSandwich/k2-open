# Loaded by install.sh and motors.sh: their words, and the one ssh connection to the printer. WORK is the caller's scratch folder.
say() { echo "$(date +%T) $*"; }
stop() {
	say "STOP: $*"
	exit 1
}
printable() { LC_ALL=C tr -cd '\11\12\40-\176'; } # what comes from the printer does not steer this terminal

name_printer() { # ADDRESS: TO is what ssh gets, root when no user is named
	[[ $1 =~ ^[A-Za-z0-9_][A-Za-z0-9_.@:%-]*$ ]] || return 1
	TO=$1
	[[ $TO == *@* ]] || TO=root@$TO
}

# one connection for everything: opened here, where ssh may ask for the password, and used by each call after it
SSH=(ssh -o ForwardAgent=no -o RequestTTY=no)
open_line() {
	"${SSH[@]}" -o ControlPath="$WORK/line" -O check "$TO" 2> /dev/null && return 0
	"${SSH[@]}" -o ControlPath="$WORK/line" -o ControlMaster=yes -o ConnectTimeout=10 -N -f "$TO" 2> "$WORK/ssh" && return 0
	printable < "$WORK/ssh" >&2
	return 1
}
printer() { "${SSH[@]}" -o ControlPath="$WORK/line" -o ControlMaster=no -o BatchMode=yes -o ProxyCommand=false "$TO" "$@"; }
clean_up() {
	"${SSH[@]}" -o ControlPath="$WORK/line" -O exit "$TO" 2> /dev/null
	rm -rf -- "${WORK:?}"
}
