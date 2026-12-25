#!/bin/bash
# install.sh ADDRESS look|put|check|back: puts what ./build.sh built onto a K2 Plus with firmware 1.1.8.0, and takes it off again.
#   look [WHAT...]   changes nothing: is the printer idle, does the build fit it, is anybody else's file in the way?
#   put [WHAT...]    looks again, sends the files and exchanges them; then you switch the printer off and on
#   check            after switching on: whose files, does everything run, what is in the logs
#   back             Creality's files again; then you switch the printer off and on. Do this before every system update
# WHAT: klipper, or names such as box_wrapper; a wrong name shows all there are. Without it all that was built and ran on a printer before.
# --replace NAME   with look and put: go over this file although somebody else put it there. It is saved on this PC first
# ADDRESS is what ssh takes; without a user it is root. The build is taken from build/ or from the folder in K2_BUILD.
set -uo pipefail
HERE=$(dirname "$(realpath -- "$0")")
BUILD=$(realpath -m -- "${K2_BUILD:-$HERE/../build}")
PLACE=/mnt/UDISK/k2-own.new
PYTHON=/usr/share/klippy-env/bin/python
STARTED='device_manager webrtc_local cam_app master-server audio-server wifi-server app-server display-server upgrade-server web-server
	Monitor webrtc mdns wipe_data'
SUM='[0-9a-f]{64}'
. "$HERE/line.sh"

usage() {
	sed -n '2,10s/^# \{0,1\}//p' "$0" >&2
	exit 2
}
name_of() {
	local name=${1##*/}
	name=${name%.so}
	echo "${name%.cpython-39}"
}

ask() { printer "$PYTHON -B - $1" < "$HERE/ask.py" | printable; }
script() { # script ROWS OVER ROOM: k2-own with this list in it
	awk -v rows="$1" -v over="$2" -v room="$3" '
		function put(file, end, line, text) {
			while ((getline line < file) > 0) { text = text end line; end = "\n" }
			return text
		}
		$0 == "ROOM=@ROOM@" { print "ROOM=" room; next }
		index($0, "@LIST@") { sub(/@LIST@/, ""); print substr($0, 1, length($0) - 1) put(rows) "\047"; next }
		index($0, "@OVER@") { sub(/@OVER@/, ""); print substr($0, 1, length($0) - 1) put(over) "\047"; next }
		{ print }' "$HERE/k2-own.in"
}

chosen() { # the wanted files into $WORK/rows: path, Creality's sum, ours, and "changed" for one that the user changed
	local list=$BUILD/list.tsv names want name path stock own how use found group untried=()
	[ -f "$list" ] || stop "no $list: run ./build.sh first"
	: > "$WORK/rows"
	declare -A seen=()
	while IFS=$'\t' read -r path stock own _ how use; do
		[ "$use" = install ] || continue
		found=$(awk -F'\t' -v path="$path" '$2 == path { print $1, $3 }' "$HERE/files.tsv")
		[ -n "$found" ] || continue
		group=${found% *} want=''
		[ ${#WHAT[@]} != 0 ] || want=all
		for name in "${WHAT[@]}"; do
			case $name in
			untried) continue ;;
			"$group") [ -n "$want" ] || want=all ;;
			"$(name_of "$path")") want=named ;;
			*) continue ;;
			esac
			seen[$name]=1
		done
		if [ "$group" = untried ]; then
			[ "$want" = named ] || { untried+=("$(name_of "$path")"); continue; }
			say "$(name_of "$path"): never ran on a printer from this source"
		fi
		[ -n "$want" ] || continue
		[ "$stock" = "${found#* }" ] || stop "$list was not made from Creality's 1.1.8.0: $path"
		[ "$(sha256sum < "$BUILD$path" | cut -d' ' -f1)" = "$own" ] || stop "$BUILD$path is not the file in list.tsv: build it again"
		if [ "$how" = changed ]; then
			say "$(name_of "$path"): your own version, not compared with Creality's"
			own+=" changed"
		fi
		echo "$path $stock $own" >> "$WORK/rows"
	done < "$list"
	[ ${#untried[@]} = 0 ] || [[ " ${WHAT[*]:-programs} " != *" programs "* ]] ||
		say "left out, because they never ran on a printer from this source: ${untried[*]}. Name them to put them in"
	for name in "${WHAT[@]}"; do [ -n "${seen[$name]:-}" ] || stop "nothing named $name in $BUILD. There is: $(offered)"; done
	[ -s "$WORK/rows" ] || stop "nothing to install in $BUILD"
	names=$(while read -r path _; do name_of "$path"; done < "$WORK/rows")
	for name in "${REPLACE[@]}"; do grep -qxF -- "$name" <<< "$names" || stop "--replace $name: that is not among what goes in"; done
}
offered() { # what the build has: the groups, then the files
	local group path groups=() names=()
	while read -r group path; do
		[[ " ${groups[*]} untried " == *" $group "* ]] || groups+=("$group")
		names+=("$(name_of "$path")")
	done < <(awk -F'\t' 'NR == FNR { if ($6 == "install") here[$1]; next } $2 in here { print $1, $2 }' "$BUILD/list.tsv" "$HERE/files.tsv")
	echo "${groups[*]} ${names[*]}"
}

compare() { # what lies on the printer against $WORK/rows: $WORK/list for k2-own, $WORK/over for what it may go over
	local path stock own word now old name foreign=0
	printer 'cat /usr/bin/k2-own 2> /dev/null' < /dev/null | sed "s/^LIST='//; s/'\$//" |
		grep -E "^/usr/[A-Za-z0-9_./-]+ $SUM $SUM( changed)?\$" | awk 'NR == FNR { ours[$2]; next } $1 in ours' "$HERE/files.tsv" - > "$WORK/before"
	awk 'NR == FNR { new[$1]; next } !($1 in new)' "$WORK/rows" "$WORK/before" | cat - "$WORK/rows" > "$WORK/all"
	script "$WORK/all" /dev/null 0 | printer 'sh -s whose' > "$WORK/whose" || stop "the printer's files could not be read; nothing was done"
	: > "$WORK/list"
	: > "$WORK/over"
	: > "$WORK/save"
	while read -r path stock own; do
		read -r word now < <(awk -v path="$path" '$1 == path { print $2, $3 }' "$WORK/whose")
		[[ $word =~ ^(ours|creality|copy|other)$ && $now =~ ^($SUM|none)$ ]] || stop "the printer's files could not be read; nothing was done"
		name=$(name_of "$path")
		if ! grep -q "^$path " "$WORK/rows"; then # put by an earlier run: it stays on the list of what `back` takes off
			if [ "$word" = ours ]; then
				echo "$path $stock $own" >> "$WORK/list"
			else
				say "$name was changed since it was put in: it stays as it is, also at the way back"
			fi
			continue
		fi
		echo "$path $stock $own" >> "$WORK/list"
		old=$(awk -v path="$path" '$1 == path { print $3 }' "$WORK/before")
		case $word in
		ours | creality) continue ;;
		esac
		if [ "$now" = "$old" ]; then
			say "$name: an earlier build of ours, it is replaced"
		elif [[ " ${REPLACE[*]} " == *" $name "* ]]; then
			say "$name: somebody else's file, it is replaced as you say and saved on this PC first"
			echo "$path $now" >> "$WORK/save"
		else
			case $word in
			copy) say "$name: a copy of Creality's own, put there by somebody: $path" ;;
			*) say "$name: neither Creality's nor from this build: $path" ;;
			esac
			foreign=1
			continue
		fi
		echo "$path $now" >> "$WORK/over"
	done < "$WORK/all"
	[ "$foreign" = 0 ] || stop "somebody put the files above there. To go over them name each: --replace NAME. Nothing was done"
	# last the library that the tool for the boards loads at every start
	{ grep -v libCrLog "$WORK/list"; grep libCrLog "$WORK/list"; } > "$WORK/sorted"
	mv "$WORK/sorted" "$WORK/list"
}

look() {
	local kb=0 path word n told
	chosen
	open_line || stop "no connection; nothing was done"
	told=$(ask idle) || stop "$told: the printer is not idle; nothing was done"
	say "$told"
	compare
	while read -r path _; do
		word=$(awk -v path="$path" '$1 == path { print $2 }' "$WORK/whose")
		[ "$word" = ours ] || { echo "$path" >> "$WORK/new"; kb=$((kb + $(stat -c %s "$BUILD$path") / 1024 + 1)); }
	done < "$WORK/rows"
	script "$WORK/list" "$WORK/over" $((2 * kb + 30000)) > "$WORK/k2-own"
	printer 'sh -s look' < "$WORK/k2-own" | printable
	[ "${PIPESTATUS[0]}" = 0 ] || stop "the printer is not as expected; nothing was done"
	printer 'cat /tmp/mcu_update.log' < /dev/null > "$WORK/mcu_update" || stop "no log of the boards to compare with; nothing was done"
	printer 'ps w' < /dev/null > "$WORK/ps"
	n=$(for name in $STARTED; do grep -E " /usr/bin/$name( |\$)" "$WORK/ps"; done | wc -l)
	[ "$n" -ge 10 ] || stop "only $n of Creality's programs seen in the list of what runs; nothing was done"
	told=$(printer 'cat /mnt/UDISK/creality/userdata/config/system_config.json 2> /dev/null' < /dev/null)
	if [[ $told =~ \"dark_upgrade_sw\":\ *[1-9] ]]; then
		say 'NOTE: "Nighttime automatic upgrade" is on. Switch it off on the printer: an update would leave the files of this build in place'
	fi
	n=$(wc -l < "$WORK/rows")
	if [ ! -f "$WORK/new" ]; then
		say "$VERB: nothing to do, $n of $n files are in place"
	elif [ "$VERB" = look ]; then
		say "look: yes. The printer is idle and the files fit it: $(wc -l < "$WORK/new") of $n files go in. Nothing was changed. Next: $0 $TO put${GIVEN:+ $GIVEN}"
	else
		say "put: $(wc -l < "$WORK/new") of $n files go in, $((kb / 1024 + 1)) MB. They are sent, tried and then exchanged. This can take some minutes: leave the printer on"
	fi
}

save() { # the files of somebody else, onto this PC
	local path sum to
	while read -r path sum; do
		[ "$sum" != none ] || continue
		to=$KEEP/replaced/$(name_of "$path").${sum:0:12}
		mkdir -p "$KEEP/replaced"
		printer "cat $path" < /dev/null > "$to"
		[ "$(sha256sum < "$to" | cut -d' ' -f1)" = "$sum" ] || stop "$path could not be saved; nothing was done"
		say "saved: $to"
	done < "$WORK/save"
}

put() {
	look
	[ -f "$WORK/new" ] || return 0
	save
	local path rc
	while read -r path; do install -D -m755 -- "$BUILD$path" "$WORK/package/files$path"; done < "$WORK/new"
	install -m755 "$WORK/k2-own" "$HERE/k2-stock" "$WORK/package"
	tar -C "$WORK/package" --owner=0 --group=0 -czf "$WORK/package.tgz" files k2-own k2-stock || stop "the package could not be made; nothing was done"
	if ! printer "rm -rf $PLACE && mkdir $PLACE && tar -xzf - -C $PLACE" < "$WORK/package.tgz"; then
		printer "rm -rf $PLACE" < /dev/null
		stop "the package did not go over whole; no program was changed"
	fi
	printer "sh $PLACE/k2-own put $PLACE" < /dev/null | printable
	rc=${PIPESTATUS[0]}
	printer "rm -rf $PLACE; sync" < /dev/null
	[ "$rc" = 0 ] || stop "read the line above. If it does not say 'No program was changed', run: $0 $TO back"
	mkdir -p "$KEEP"
	mv -- "$WORK/mcu_update" "$WORK/ps" "$KEEP"
	cycle put
}

cycle() {
	printer 'cat /proc/sys/kernel/random/boot_id' < /dev/null > "$KEEP/boot_id"
	say "$1: done. Now switch the printer off at its switch, wait ten seconds and switch it on. Then: $0 $TO check"
}

running() { # every program that a start brings up and that ran before runs
	local name bad=0 now
	now=$(printer 'ps w' < /dev/null)
	for name in $STARTED; do
		[ ! -f "$KEEP/ps" ] || grep -qE " /usr/bin/$name( |\$)" "$KEEP/ps" || continue
		grep -qE " /usr/bin/$name( |\$)" <<< "$now" || { say "NOT RUNNING: $name"; bad=1; }
	done
	return "$bad"
}
state_without_own() { # whose files are there when k2-own is not: all that this repository offers; exit as k2-own state
	awk -F'\t' '{ print $2, $3, "-" }' "$HERE/files.tsv" > "$WORK/all"
	script "$WORK/all" /dev/null 0 | printer 'sh -s state' | printable
	return "${PIPESTATUS[1]}"
}
timeless() { sed -E 's/\[? *[0-9]+\.[0-9]+\]?//g; s/[0-9]{2}:[0-9]{2}:[0-9]{2}//g; s/20[0-9]{2}-[0-9]{2}-[0-9]{2}//g' "$1"; }

check() {
	local tries=${TRIES:-24} pause=${PAUSE:-10} state now
	until open_line; do
		grep -qiE 'refused|timed out|route|unreachable|reset|closed' "$WORK/ssh" || stop "ssh does not get in"
		[ "$((tries -= 1))" -gt 0 ] || stop "the printer cannot be reached"
		sleep "$pause"
	done
	now=$(printer 'cat /proc/sys/kernel/random/boot_id' < /dev/null)
	[ ! -f "$KEEP/boot_id" ] || [ "$now" != "$(cat "$KEEP/boot_id")" ] ||
		stop "the printer was not switched off since the last step: what runs is still what ran before it"
	until state=$(ask ready); do
		[ "$((tries -= 1))" -gt 0 ] || stop "$state: read its log before anything else, or go $0 $TO back"
		sleep "$pause"
	done
	say "$state"
	if printer '[ -x /usr/bin/k2-own ]' < /dev/null; then
		printer 'k2-own state' < /dev/null | printable
		case ${PIPESTATUS[0]} in
		0) ;;
		3) say "Creality's files run, but k2-own is still there: run $0 $TO back" ;;
		*) stop "mixed: put again, or $0 $TO back" ;;
		esac
	else
		state_without_own
	fi
	running || stop "what is named above does not run"
	sleep "$pause"
	running || stop "what is named above has ended again"
	ask pages || stop "a page above does not answer"
	if [ -f "$KEEP/mcu_update" ]; then
		printer 'cat /tmp/mcu_update.log' < /dev/null > "$WORK/mcu_update"
		diff <(timeless "$KEEP/mcu_update") <(timeless "$WORK/mcu_update") | printable
		[ "${PIPESTATUS[0]}" = 0 ] || say "LOOK: at this start the boards' log differs from the one before, in the lines above"
	fi
	ask errors || say "LOOK: Klipper's log says the lines above since its start (key3 before it is ready does no harm)"
	say "check: Klipper is ready, and the programs that ran before run"
}

back() {
	open_line || stop "no connection. A USB stick with an empty file named k2-stock does the same, see README.md"
	local told
	printer "rm -rf $PLACE; [ -x /usr/bin/k2-own ] || { rm -f /etc/k2-own.new; exit 3; }" < /dev/null
	case $? in
	0) ;;
	3)
		state_without_own
		case $? in
		3) say "back: nothing to do, Creality's files are in place"; return 0 ;;
		1) stop "k2-own, which takes the files off, is not on the printer. Nothing was done; the unknown files stay" ;;
		*) stop "the connection was lost; nothing was done" ;;
		esac ;;
	*) stop "the connection was lost; nothing was done" ;;
	esac
	told=$(ask idle)
	case $? in
	0) ;;
	1) stop "$told: a print is on; nothing was done" ;;
	*) say "$told: going on, what runs keeps its files until the printer is switched off" ;;
	esac
	printer 'k2-own stock' < /dev/null | printable
	[ "${PIPESTATUS[0]}" = 0 ] || stop "Creality's files are not all back: read the line above and run this again"
	mkdir -p "$KEEP"
	cycle back
	[ ! -d "$KEEP/replaced" ] || say "files of somebody else that were replaced here lie in $KEEP/replaced"
}

[ $# -ge 2 ] || usage
TO=$1 VERB=$2
shift 2
GIVEN=$*
name_printer "$TO" || usage
WHAT=() REPLACE=()
while [ $# -gt 0 ]; do
	case $1 in
	--replace) [ -n "${2:-}" ] || usage; REPLACE+=("$2"); shift ;;
	-*) usage ;;
	*) WHAT+=("$1") ;;
	esac
	shift
done
case $VERB in
look | put) ;;
check | back) [ $((${#WHAT[@]} + ${#REPLACE[@]})) = 0 ] || usage ;;
*) usage ;;
esac
KEEP=${XDG_STATE_HOME:-$HOME/.local/state}/k2-open/$TO
WORK=$(mktemp -d "${TMPDIR:-/tmp}/k2-install.XXXXXX") || exit 1
trap clean_up EXIT
"$VERB"
