#!/bin/bash
# The defsyms for qk_build.sh: an in-place build's global symbols, plus each pending unit's C name from a named_diffs
# table where the ELF lacks it; NAME=0xADDR, sorted. Exit 2 on a name at two addresses (qk_diff.md, Ours).
set -euo pipefail
usage='usage: tests/firmware/fn_diff/qk_defsyms.sh <in-place elf> <named_diffs.tsv>'
elf=${1:?$usage} nd=${2:?$usage}
nm=$(llvm-nm --defined-only -g "$elf")
awk -F'\t' '
    FNR == NR { split($0, f, " "); if (f[3] != "" && f[3] != "__global_pointer$") at[f[3]] = "0x" f[1]; next }
    FNR == 1 || $3 !~ /^pending/ || $1 !~ /^[A-Za-z_][A-Za-z0-9_]*$/ { next }
    $2 !~ /^0x[0-9a-f]+( \(with its tail 0x[0-9a-f]+\))?$/ { print "skipped " $1 ": " $2 > "/dev/stderr"; next }
    {
        split($2, a, " ")
        v = sprintf("0x%08x", strtonum(a[1]))
        if (!($1 in at)) at[$1] = v
        else if (at[$1] != v) { print $1 " is " at[$1] " in the ELF, " v " in " FILENAME > "/dev/stderr"; bad = 1 }
    }
    END { if (bad) exit 2; for (n in at) print n "=" at[n] }
' <(printf '%s\n' "$nm") "$nd" | LC_ALL=C sort
