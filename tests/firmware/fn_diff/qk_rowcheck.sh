#!/bin/bash
# A motor row file for qk_diff.py, statically: header, 9 columns, one function, letters, stub addresses the unit's stock
# listing calls (or stores by lui/addi into a field it calls through), its first line the row's address, no s right
# before v (v logs the format: s there logs a value as one, refuses a real (tag, fmt, ...) callee). exit 0 pass, 1 fail
set -euo pipefail
[ $# -eq 2 ] && [ -f "$1" ] && [ -f "$2" ] || { echo "usage: qk_rowcheck.sh ROWS LISTING (two regular files)" >&2; exit 2; }
f=$1 dis=$2
fail() { echo "FAIL $f: $*"; exit 1; }
mapfile -t ops < <(cut -s -f2 "$dis")
mapfile -t opr < <(cut -s -f3 "$dis")

# reaches_jalr K R: from listing line K on, a jalr R comes before any other call, jump, return or write of R
reaches_jalr() {
	local k
	for ((k = $1; k < ${#ops[@]}; k++)); do
		case ${ops[k]} in
		jalr) [ "${opr[k]}" = "$2" ]; return ;;
		jal | j | jr | ret | mret) return 1 ;;
		sb | sh | sw | fsw | beq | bne | blt | bge | bltu | bgeu | beqz | bnez | blez | bgez | bltz | bgtz) ;;
		*) [[ ${opr[k]} != "$2",* ]] || return 1 ;;
		esac
	done
	return 1
}

# stored_called A: lui rd,H + addi rd,rd,L forms A, sw rd,F stores it and a later lw rx,F reaches a jalr rx (a method a
# constructor stores into its object and the unit then calls through that field)
stored_called() {
	local i j rd hi field
	for ((i = 0; i + 2 < ${#ops[@]}; i++)); do
		[[ ${ops[i]} == lui && ${opr[i]} =~ ^([a-z0-9]+),\ (0x[0-9a-f]+)$ ]] || continue
		rd=${BASH_REMATCH[1]} hi=${BASH_REMATCH[2]}
		[[ ${ops[i + 1]} == addi && ${opr[i + 1]} =~ ^$rd,\ $rd,\ (-?0x[0-9a-f]+)$ ]] || continue
		(( (((hi << 12) + BASH_REMATCH[1]) & 0xffffffff) == $1 )) || continue
		[[ ${ops[i + 2]} == sw && ${opr[i + 2]} =~ ^$rd,\ (-?0x[0-9a-f]+\([a-z0-9]+\))$ ]] || continue
		field=${BASH_REMATCH[1]}
		for ((j = i + 3; j < ${#ops[@]}; j++)); do
			[[ ${ops[j]} == lw && ${opr[j]} =~ ^([a-z0-9]+),\ (.+)$ && ${BASH_REMATCH[2]} == "$field" ]] || continue
			reaches_jalr $((j + 1)) "${BASH_REMATCH[1]}" && return 0
		done
	done
	return 1
}
# out_fault LETTERS TAIL: why qk_diff.py would refuse TAIL, the out-writes of a stub with ARGS LETTERS
# ('>N:LEN=(V,...)' or '>N:LEN=hHEX' each, qk_diff.md's recorder grammar), empty when it takes them all
out_fault() {
	local -a args items
	local rest=$2 seg n len vals hex item lo hi vm='values V or A-B, 1 to 8, each 32-bit, A <= B'
	local re='^>([0-9]+):([0-9]+)=(\(([^)]*)\)|h([0-9a-fA-F]+))' v='(0x[0-9a-fA-F]{1,8}|0|[1-9][0-9]{0,9})'
	[ "$1" = - ] || mapfile -t args < <(command grep -o '[ilfdpsvk]' <<< "$1")
	while [ -n "$rest" ]; do
		[[ $rest =~ $re ]] || { echo "$rest: >N:LEN=(V,...) or >N:LEN=hHEX"; return; }
		seg=${BASH_REMATCH[0]} n=${BASH_REMATCH[1]} len=${BASH_REMATCH[2]} vals=${BASH_REMATCH[4]} hex=${BASH_REMATCH[5]}
		rest=${rest:${#seg}}
		if ! (( ${#n} <= 2 && 10#$n < ${#args[@]} )) || [[ ${args[10#$n]} == [fd] ]] ||
			! (( ${#len} <= 2 && 10#$len >= 1 && 10#$len <= (${#hex} ? 64 : 4) )) ||
			{ [ -n "$hex" ] && (( ${#hex} != 2 * 10#$len )); }; then
			echo "$seg: an integer argument, LEN 1-4 with values, 1-64 with hex"
			return
		fi
		[ -n "$hex" ] && continue
		[[ $vals =~ ^$v(-$v)?(,$v(-$v)?){0,7}$ ]] || { echo "$seg: $vm"; return; }
		IFS=, read -r -a items <<< "$vals"
		for item in "${items[@]}"; do
			lo=${item%%-*} hi=${item#*-}
			(( lo <= hi && hi <= 0xffffffff )) || { echo "$seg: $vm"; return; }
		done
	done
}
[ "$(head -1 "$f")" = $'function\taddress\tstock_size\tname_source\tknown\targs\tret\tfills\tstubs' ] || fail header
rows=$(($(wc -l < "$f") - 1))
[ "$rows" -ge 1 ] || fail "no row"
stub_ret='([-ilfd](=.*)?|![0-9]{0,2})'
for ((k = 2; k <= rows + 1; k++)); do
	IFS=$'\t' read -r -a c <<< "$(sed -n "${k}p" "$f")"
	[ "${#c[@]}" -eq 9 ] || fail "row $k columns ${#c[@]}"
	[ "${c[0]}" = "$(sed -n 2p "$f" | cut -f1)" ] || fail "row $k names another function"
	[[ ${c[1]} =~ ^0x[0-9a-f]+$ && ${c[2]} =~ ^0x[0-9a-f]+$ ]] || fail "row $k address/size"
	[[ ${c[5]} == - || ${c[5]} =~ ^([ilfdpc](\((0x[0-9a-f]+|[0-9]+)(-(0x[0-9a-f]+|[0-9]+))?(,(0x[0-9a-f]+|[0-9]+)(-(0x[0-9a-f]+|[0-9]+))?)*\))?)+$ ]] || fail "row $k args ${c[5]}"
	[[ ${c[6]} =~ ^[-ilfdn]$ ]] || fail "row $k ret ${c[6]}"
	if [ "${c[8]}" != - ]; then
		for s in ${c[8]}; do
			stub=${s%%>*}
			[[ $stub =~ ^0x([0-9a-f]+):(([ilfdsvk]|p(\([0-9]+\))?)+|-):$stub_ret$ ]] || fail "row $k stub $s"
			a=0x${BASH_REMATCH[1]}
			why=$(out_fault "${BASH_REMATCH[2]}" "${s:${#stub}}")
			[ -z "$why" ] || fail "row $k stub $s: out-write $why"
			command grep -a -q -E "jalr?\s+(ra, )?$a\b|\sj\s+$a\b" "$dis" || stored_called "$a" ||
				fail "row $k stub $a not called in $dis"
			[[ ! $s =~ ^0x[0-9a-f]+:[a-z0-9()]*sv: ]] || fail "row $k stub $s: s before v logs a value as a format"
		done
	fi
	[ "$(printf '%d' "${c[1]}")" -eq "$(printf '%d' "0x$(head -1 "$dis" | cut -d: -f1 | tr -d ' ')")" ] || fail "row $k address vs $dis"
done
echo "PASS $f rows $rows $(sha256sum "$f" | cut -c1-8)"
