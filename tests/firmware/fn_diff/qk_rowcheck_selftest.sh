#!/bin/bash
# qk_rowcheck.sh's selftest on qk_rowcheck/: a synthetic listing, one passing row file, one file per refusal, and the
# usage refusals; each case must give its exit and its line. A mutant of the checker must fail it.
# usage: tests/firmware/fn_diff/qk_rowcheck_selftest.sh [CHECKER]   (default the sibling qk_rowcheck.sh; exit 0 pass, 1 fail)
set -uo pipefail
checker=$(realpath -e -- "${1:-$(dirname "$0")/qk_rowcheck.sh}") || exit 1
cd "$(dirname "$0")/qk_rowcheck" || exit 1
fail=0 n=0

# expect EXIT PATTERN ARGS...: the checker on ARGS exits EXIT and prints a line matching PATTERN
expect() {
	local want=$1 pat=$2 out rc=0
	shift 2
	n=$((n + 1))
	out=$(bash "$checker" "$@" 2>&1) || rc=$?
	if [ "$rc" -ne "$want" ] || ! command grep -q -E -- "$pat" <<< "$out"; then
		echo "FAIL case $n ($*): exit $rc, want $want and /$pat/; got: $out"
		fail=1
	fi
}
expect 0 '^PASS pass\.tsv rows 2 ' pass.tsv listing.dis
expect 1 '^FAIL bad_header\.tsv: header$' bad_header.tsv listing.dis
expect 1 ': no row$' bad_norow.tsv listing.dis
expect 1 ': row 2 columns 8$' bad_columns.tsv listing.dis
expect 1 ': row 3 names another function$' bad_function.tsv listing.dis
expect 1 ': row 2 address/size$' bad_address.tsv listing.dis
expect 1 ': row 2 args x$' bad_args.tsv listing.dis
expect 1 ': row 2 ret p$' bad_ret.tsv listing.dis
expect 1 ': row 2 stub 0x16592:pq:i$' bad_stub.tsv listing.dis
expect 1 ': row 2 stub 0x12345 not called in listing\.dis$' bad_notcalled.tsv listing.dis
expect 0 '^PASS pass_ptr\.tsv rows 1 ' pass_ptr.tsv listing.dis
expect 0 '^PASS pass_end\.tsv rows 1 ' pass_end.tsv listing.dis
expect 1 ': row 2 stub 0x16700 not called in listing\.dis$' bad_ptr_stored.tsv listing.dis
expect 1 ': row 2 stub 0x16800 not called in listing\.dis$' bad_ptr_clobbered.tsv listing.dis
expect 1 ': row 2 stub 0x16592:psv:i: s before v logs a value as a format$' bad_sv.tsv listing.dis
expect 1 ': row 2 address vs listing\.dis$' bad_start.tsv listing.dis
expect 0 '^PASS pass_out\.tsv rows 3 ' pass_out.tsv listing.dis
bounds='an integer argument, LEN 1-4 with values, 1-64 with hex$'
expect 1 ': row 2 stub 0x16592:p\(15\)v:i>0:4\(0,1\): out-write >0:4\(0,1\): >N:LEN=\(V,\.\.\.\) or >N:LEN=hHEX$' \
	bad_out_eq.tsv listing.dis
expect 1 ": row 2 stub 0x16592:p\(15\)v:i>0:5=\(1\): out-write >0:5=\(1\): $bounds" bad_out_len.tsv listing.dis
expect 1 ": row 2 stub 0x16592:p\(15\)v:i>0:2=h0102ab: out-write >0:2=h0102ab: $bounds" bad_out_hex.tsv listing.dis
expect 1 ": row 2 stub 0x16592:p\(15\)v:i>2:4=\(1\): out-write >2:4=\(1\): $bounds" bad_out_n.tsv listing.dis
expect 1 ": row 2 stub 0x1643c:f:->0:4=\(1\): out-write >0:4=\(1\): $bounds" bad_out_float.tsv listing.dis
values='values V or A-B, 1 to 8, each 32-bit, A <= B$'
expect 1 ": row 2 stub 0x16592:p\(15\)v:i>0:4=\(5-1\): out-write >0:4=\(5-1\): $values" bad_out_vals.tsv listing.dis
expect 2 '^usage: ' pass.tsv
expect 2 '^usage: ' missing.tsv listing.dis
expect 2 '^usage: ' . listing.dis
[ "$fail" -ne 0 ] || echo "PASS qk_rowcheck_selftest: $n cases"
exit "$fail"
