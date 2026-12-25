#!/bin/bash
# Selftest of tests/master_server/static_parity.py on constant arrays without a name: each is compared to its end, whether its first
# number reads as an empty text, a short one or none. The program to compare with is linked here from the same source; then the last
# number of one array after another is changed, and that function alone has to differ.
# Usage: tests/master_server/constants_selftest.sh SCRATCH
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -eq 1 ] || { echo "usage: $0 SCRATCH" >&2; exit 2; }
S=$(realpath -m "$1")
T=$S/tree
source=$T/programs/selftest/numbers.c
mkdir -p "$T/klipper/toolchain" "$T/tests" "${source%/*}" "$S/root" "$S/obj"
cp -R klipper/toolchain/chelper "$T/klipper/toolchain/"
cp -R tests/master_server tests/harness "$T/tests/"
echo 'int sum(const int* values) { return values[0] + values[4]; }' > "${source%/*}/library.c"
cat > "$S/pristine.c" << 'END'
int sum(const int* values);
int empty_text(void);
int empty_text(void) { int values[] = {0, 3, 5, 7, 11}; return sum(values); }
int short_text(void);
int short_text(void) { int values[] = {65, 3, 5, 7, 12}; return sum(values); }
int no_text(void);
int no_text(void) { int values[] = {-1, 3, 5, 7, 13}; return sum(values); }
END
cp "$S/pristine.c" "$source"
"$T/tests/master_server/build.sh" "$S/obj" programs/selftest/{numbers,library}.c > "$S/build.log"
arm-none-eabi-ld -shared -o "$S/root/library" "$S/obj/library.o"
arm-none-eabi-ld -Ttext=0x10000 -e no_text --allow-shlib-undefined --defsym=__aeabi_unwind_cpp_pr1=0 -o "$S/root/numbers" "$S/obj/numbers.o" "$S/root/library"
{
  printf 'stock\tnumbers\t%s\nsource\tprograms/selftest/numbers.c\n' "$(sha256sum < "$S/root/numbers" | cut -d' ' -f1)"
  arm-none-eabi-nm -S "$S/root/numbers" | while read -r at size kind name; do
    [ "$kind" != T ] || printf 'func\t0x%x\t0x%x\t%s\n' "0x$at" $((0x$at + 0x$size)) "$name"
  done
} > "$S/numbers.tsv"
failed=0
run() { # NAME EDIT: the functions that differ
  sed -e "$2" "$S/pristine.c" > "$source"
  K2_ROOTFS=$S/root timeout 300 python3 -I "$T/tests/master_server/static_parity.py" "$S/numbers.tsv" > "$S/$1.log" 2>&1 || true
  grep -q '^3 functions, 0 paired instances' "$S/$1.log" && sed -nE 's/^0x[0-9a-f]+ (.*): DIFFERS.*/\1/p' "$S/$1.log"
}
for c in 'pristine:' 'empty_text:s/, 11}/, 10}/' 'short_text:s/, 12}/, 10}/' 'no_text:s/, 13}/, 10}/'; do
  name=${c%%:*} want=${c%%:*}
  [ "$name" != pristine ] || want=
  if got=$(run "$name" "${c#*:}") && [ "$got" = "$want" ]; then
    echo "$name: ${got:-nothing} differs as wanted"
  else
    echo "$name: '$got' differs, want '$want' ($(tail -1 "$S/$name.log"))"
    failed=1
  fi
done
exit $failed
