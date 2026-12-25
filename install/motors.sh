#!/bin/bash
# motors.sh ADDRESS look|put FILE|state|keep|back: the motor program built here onto the four axis motors of a K2 Plus with firmware 1.1.8.0.
#   look       changes nothing: may it go in?
#   put FILE   looks again, then lays FILE beside Creality's on the printer. The next start writes it into the motors, and it stays.
#              FILE is mot2_023_C30-mot2_900_081.bin, as firmware/motor/build.sh makes it with mot2_900_081 as its last word
#   state      whose program is on the motors, and whose the next start brings
#   keep       after a put, and only when Klipper has heard it on all four: it stays, and nothing brings Creality's back by itself any
#              more, the switch neither. Only `back`, the USB stick or a factory reset does. Make the stick first
#   back       the next start writes Creality's again. Also while a print runs: nothing changes before the printer is switched off
# ADDRESS is what ssh takes; without a user it is root. Read docs/flashing.md first: what can go wrong, and the ways back without a PC.
set -uo pipefail
HERE=$(dirname "$(realpath -- "$0")")
MOTORS=$HERE/motors
IMAGE=mot2_023_C30-mot2_900_081.bin
. "$HERE/line.sh"

usage() {
	sed -n '2,11s/^# \{0,1\}//p' "$0" >&2
	exit 2
}
by_the_switch() {
	echo "Creality's program comes back with the switch alone: off, ten seconds; on, count slowly to thirty, off; ten seconds, on, and leave it
alone for five minutes. One long beep: it is on all four motors. The USB stick with the empty file k2-stock does the same."
}
without_this_pc() {
	echo "Without this PC: the USB stick with the empty file k2-stock. Put it in while the printer is on, wait for the beep, off, stick out, ten
seconds, on. Only when \`keep\` was never given, the switch does it too: off, ten seconds; on, count slowly to thirty, off; ten seconds, on."
}
over() { # VERB FILE...: k2-motors runs on the printer from a folder of its own, FILEs beside it; false when it did not go through
	local verb=$1
	shift
	install -m644 -- "$@" "$WORK/package" || stop "the package could not be made; nothing was done"
	(cd "$WORK/package" && sha256sum -- *) > "$WORK/sums" && mv "$WORK/sums" "$WORK/package/SHA256SUMS"
	tar -C "$WORK/package" --owner=0 --group=0 -czf "$WORK/package.tgz" . || stop "the package could not be made; nothing was done"
	printer "d=\$(mktemp -d /tmp/k2-motors.XXXXXX) && tar -xzf - -C \$d && sh \$d/k2-motors $verb \$d; c=\$?; rm -rf \$d; exit \$c" \
		< "$WORK/package.tgz" | printable | tee "$WORK/said"
	[ "$(tail -n 1 "$WORK/said")" = 'end 0' ]
}
refused() { grep -q '^NOT  ' "$WORK/said" && [ "$(tail -n 1 "$WORK/said")" = 'end 1' ]; }

look() {
	open_line || stop "no connection; nothing was done"
	if ! over look "$MOTORS/k2-motors"; then
		refused && stop "it does not fit: the line with NOT says why. Nothing was changed"
		stop "the connection was lost. Nothing was changed"
	fi
	say "look: yes. Nothing was changed. Next: $0 $TO put FILE"
}

put() {
	local want
	want=$(sed -n 's/^ours_sum=//p' "$MOTORS/k2-motors")
	[ -f "$FILE" ] || stop "there is no file $FILE"
	cp -- "$FILE" "$WORK/$IMAGE" || stop "$FILE could not be read"
	[ "$(sha256sum < "$WORK/$IMAGE" | cut -d' ' -f1)" = "$want" ] ||
		stop "$FILE is not the image this was tried with, and no other goes in: a changed one may not let Creality's back onto the motors"
	open_line || stop "no connection; nothing was done"
	if ! over put "$MOTORS/k2-motors" "$MOTORS/start.sh" "$MOTORS/stick.sh" "$WORK/$IMAGE"; then
		refused && stop "it did not go in: the line with NOT says why. Nothing was changed"
		stop "the connection was lost, so it may have gone in. Look: $0 $TO state"
	fi
	say "put: done. Now switch the printer off at its switch, wait ten seconds, switch it on and leave it on for five minutes: that start"
	echo "writes the motors. Then: $0 $TO state"
	by_the_switch
	echo "Switched off in the first three minutes after switching on, the printer goes back to Creality's by itself."
}

state() {
	open_line || stop "no connection"
	over state "$MOTORS/k2-motors" || stop "the printer did not answer to the end"
}

keep() {
	open_line || stop "no connection; nothing was done"
	if ! over keep "$MOTORS/k2-motors" "$MOTORS/start.sh" "$MOTORS/stick.sh"; then
		refused && stop "it does not stay yet: the line with NOT says why. The way back is the one from before"
		stop "the connection was lost, so it may have gone through. Look: $0 $TO state"
	fi
	say "keep: done. The program from here stays, and the switch does not bring Creality's back any more. What does: $0 $TO back,"
	echo "or the USB stick with the empty file k2-stock. Do one of them before every update from Creality."
}

back() {
	if ! open_line; then
		without_this_pc
		stop "no connection; nothing was done"
	fi
	if ! over stock "$MOTORS/k2-motors"; then
		without_this_pc
		stop "it is not sure that the order arrived. Run this again, or do as the lines above say"
	fi
	if grep -qx 'the program from here was in' "$WORK/said"; then
		say "back: done. Now switch the printer off at its switch, wait ten seconds, switch it on and leave it on for five minutes. One long beep:"
		echo "Creality's program is on all four motors. Then: $0 $TO state"
	else
		say "back: nothing to do, the program from here was not in"
	fi
}

[ $# -ge 2 ] || usage
VERB=$2 FILE=${3:-}
name_printer "$1" || usage
case $VERB$# in
look2 | state2 | keep2 | back2 | put3) ;;
*) usage ;;
esac
WORK=$(mktemp -d "${TMPDIR:-/tmp}/k2-motors.XXXXXX") || exit 1
trap clean_up EXIT
mkdir "$WORK/package"
"$VERB"
